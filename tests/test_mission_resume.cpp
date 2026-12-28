// A mission left at a checkpoint and taken up again: what is written is the whole of it, on
// every shipped mission.
#include "core/json_reader.h"
#include "game/difficulty.h"
#include "game/session.h"
#include "game/suspended.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;
using namespace ns::test;

namespace {

constexpr std::array<const char*, 6> missions{"mission_01.json", "mission_02.json",
                                              "mission_03.json", "mission_04.json",
                                              "mission_05.json", "mission_06.json"};

// The mission on hard, with a checkpoint where the player starts: it is reached as soon as
// they can move.
world::Level shipped(const char* file) {
    std::vector<std::string> warnings;
    world::Level level = game::atDifficulty(
        world::parseLevel(core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) /
                                             "data" / "missions" / file),
                          file, warnings),
        game::Difficulty::Hard);
    level.checkpoints.insert(level.checkpoints.begin(),
                             {"here", level.entryPoints[0].position});
    return level;
}

game::SessionSettings settings() {
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    settings.loadout = {game::Gadget::Coin, game::Gadget::SmokeBomb,
                        game::Gadget::SleepGrenade, game::Gadget::Baton};
    return settings;
}

struct Played {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::Session session;

    explicit Played(const world::Level& level) : session(level, settings(), log) {}

    void tick(bool moves, std::optional<game::Gadget> select = std::nullopt, bool fire = false) {
        game::TickInput input;
        if (moves) {
            input.move = game::PlayerInput{};
        }
        input.select = select;
        input.fire = fire;
        session.tick(input, ns::test::tick);
    }
};

// Everything that shows of a game, to compare two of them by.
std::string told(const game::Session& session) {
    std::ostringstream out;
    out.precision(9);
    for (const ai::Guard& guard : session.guards().guards()) {
        const glm::vec3 feet = guard.capsule().feet;
        out << guard.id() << ' ' << feet.x << ' ' << feet.y << ' ' << feet.z << ' '
            << guard.yawDegrees() << ' ' << static_cast<int>(guard.state()) << ' '
            << guard.awareness() << ' ' << static_cast<int>(guard.condition()) << ' '
            << guard.pose().walkPhase << ' ' << guard.pose().walkAmount << ' '
            << guard.routeIndex() << '\n';
    }
    for (const ai::SecurityCamera& camera : session.guards().cameras()) {
        out << camera.yawDegrees() << ' ' << camera.awareness() << '\n';
    }
    for (const float level : session.world().lightLevels()) {
        out << level << ' ';
    }
    for (std::size_t i = 0; i < session.world().doorCount(); ++i) {
        out << static_cast<int>(session.world().doorState(i));
    }
    const glm::vec3 feet = session.player().feet();
    out << '\n'
        << feet.x << ' ' << feet.z << ' ' << session.health().value() << ' '
        << session.visibility() << ' ' << session.kit().coins.size() << ' '
        << session.kit().inventory.count(game::Gadget::Coin) << ' '
        << session.world().smoke().size() << ' ' << session.world().gas().size() << '\n';
    return out.str();
}

} // namespace

TEST_CASE("a mission taken up from its checkpoint goes on exactly as it would have") {
    for (const char* file : missions) {
        CAPTURE(file);
        const world::Level level = shipped(file);
        Played first(level);
        CHECK_FALSE(first.session.writeCheckpoint().has_value()); // none reached yet

        // Half a minute of rounds, doors and sweeping cameras while the player only watches.
        for (int i = 0; i < 30 * 60; ++i) {
            first.tick(false);
        }
        // A coin still in the air when the checkpoint is reached.
        first.tick(true, game::Gadget::Coin, true);
        REQUIRE(first.session.checkpoint() == std::size_t{0});
        const auto written = first.session.writeCheckpoint();
        REQUIRE(written.has_value());

        // Through text, as to disk and back.
        const nlohmann::json read = nlohmann::json::parse(written->dump());
        Played second(level);
        second.session.resume(read, 31.0f);
        first.session.restart();

        CHECK(second.session.missionSeconds() == doctest::Approx(31.0f));
        CHECK(second.session.checkpoint() == std::size_t{0});
        CHECK(*second.session.writeCheckpoint() == *written);
        CHECK(told(second.session) == told(first.session));
        for (int i = 1; i <= 60 * 60; ++i) {
            first.tick(true);
            second.tick(true);
            if (i % 600 == 0) {
                CAPTURE(i);
                REQUIRE(told(second.session) == told(first.session));
            }
        }
        // And back to the checkpoint again.
        second.session.restart();
        first.session.restart();
        CHECK(told(second.session) == told(first.session));
    }
}

// The rounds above never set a guard searching, which is when its random numbers are drawn on.
TEST_CASE("a guard read back searches the same places as the one that was written") {
    const auto search = [](Scene& scene) {
        for (int i = 0; i < 120; ++i) {
            scene.makeNoise({0, 0, -7}, 8.0f, world::NoiseSource::Walk);
            scene.step();
        }
        std::vector<glm::vec3> places;
        while (scene.guard().state() != ai::AlertState::Calm) {
            scene.step();
            places.push_back(scene.guard().capsule().feet);
            REQUIRE(places.size() < 60 * 60);
        }
        return places;
    };
    Scene first(openLevel());
    search(first);
    ai::GuardSystem::Saved saved = first.guards.save();
    core::Archive written;
    ai::GuardSystem::serialize(written, saved);

    Scene second(openLevel());
    ai::GuardSystem::Saved read = second.guards.save();
    core::Archive archive(written.values());
    ai::GuardSystem::serialize(archive, read);
    second.guards.restore(std::move(read));
    CHECK(search(second) == search(first));
}

TEST_CASE("a saved state that does not fit is refused and changes nothing") {
    const world::Level level = shipped("mission_01.json");
    Played first(level);
    first.tick(true);
    const nlohmann::json written = *first.session.writeCheckpoint();

    Played other(shipped("mission_02.json"));
    const std::string before = told(other.session);
    CHECK_THROWS_AS(other.session.resume(written, 1.0f), core::ConfigError);
    CHECK(told(other.session) == before);

    Played same(level);
    CHECK_THROWS_AS(same.session.resume(nlohmann::json::array(), 1.0f), core::ConfigError);
    nlohmann::json damaged = written;
    damaged[0] = "not a number";
    CHECK_THROWS_AS(same.session.resume(damaged, 1.0f), core::ConfigError);
    nlohmann::json longer = written;
    longer.push_back(1);
    CHECK_THROWS_AS(same.session.resume(longer, 1.0f), core::ConfigError);
    CHECK_FALSE(same.session.checkpoint().has_value());
}

TEST_CASE("the file of a suspended mission is read back as written") {
    const game::SuspendedMission mission{"meridian", 4000000000u,  "hard",   2,
                                         {"baton", "coin"},        125.5f,
                                         nlohmann::json::array({1, true, 2.5})};
    std::vector<std::string> warnings;
    const game::SuspendedMission read = game::parseSuspendedMission(
        nlohmann::json::parse(game::toJson(mission).dump()), "mission.json", warnings);
    CHECK(warnings.empty());
    CHECK(read.level == mission.level);
    CHECK(read.checksum == mission.checksum);
    CHECK(read.difficulty == mission.difficulty);
    CHECK(read.entry == mission.entry);
    CHECK(read.loadout == mission.loadout);
    CHECK(read.seconds == mission.seconds);
    CHECK(read.state == mission.state);

    nlohmann::json old = game::toJson(mission);
    old["version"] = 0;
    CHECK_THROWS_AS(game::parseSuspendedMission(old, "mission.json", warnings),
                    core::ConfigError);
}
