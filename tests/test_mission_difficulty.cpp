// Every shipped mission on easy and hard: who is there, that the starts stay safe, that the
// extra guards can walk their rounds and that the extra checkpoints can be got to.
#include "game/difficulty.h"
#include "game/session.h"
#include "mission_bot.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;
using namespace ns::test;
using game::Difficulty;

namespace {

struct Expected {
    const char* file;
    std::size_t fewerOnEasy;
    std::size_t moreOnHard;
};

// About a quarter of the guards of the design (GDD sections 10 and 12).
constexpr std::array<Expected, 6> missions{{{"mission_01.json", 2, 2},
                                            {"mission_02.json", 2, 2},
                                            {"mission_03.json", 3, 3},
                                            {"mission_04.json", 3, 3},
                                            {"mission_05.json", 4, 4},
                                            {"mission_06.json", 4, 4}}};

world::Level shipped(const char* file) {
    std::vector<std::string> warnings;
    world::Level level = world::parseLevel(
        core::loadJsonFile(std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "missions" /
                           file),
        file, warnings);
    CHECK(warnings.empty());
    return level;
}

game::SessionSettings settingsFor(Difficulty difficulty, std::size_t entry) {
    std::vector<std::string> warnings;
    const game::DifficultySettings modes = game::parseDifficultySettings(
        shippedJson("difficulty.json"), "difficulty.json", warnings);
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    settings.entry = entry;
    game::applyDifficulty(modes.of(difficulty), settings.guards);
    return settings;
}

} // namespace

TEST_CASE("easy has a quarter fewer guards and more checkpoints, hard the other way round") {
    for (const Expected& mission : missions) {
        CAPTURE(mission.file);
        const world::Level level = shipped(mission.file);
        const world::Level easy = game::atDifficulty(level, Difficulty::Easy);
        const world::Level normal = game::atDifficulty(level, Difficulty::Normal);
        const world::Level hard = game::atDifficulty(level, Difficulty::Hard);

        CHECK(easy.guards.size() == normal.guards.size() - mission.fewerOnEasy);
        CHECK(hard.guards.size() == normal.guards.size() + mission.moreOnHard);
        CHECK(easy.checkpoints.size() >= normal.checkpoints.size() + 3);
        CHECK(hard.checkpoints.size() >= 2);
        CHECK(hard.checkpoints.size() * 2 <= normal.checkpoints.size() + 1);
        CHECK(hard.guards.size() + hard.reinforcements.size() <= world::maxFlashlights);
    }
}

namespace {

void standStill(const Expected& mission, Difficulty difficulty) {
    const world::Level level = shipped(mission.file);
    const world::Level played = game::atDifficulty(level, difficulty);
    for (std::size_t entry = 0; entry < played.entryPoints.size(); ++entry) {
        CAPTURE(mission.file);
        CAPTURE(game::difficultyId(difficulty));
        CAPTURE(played.entryPoints[entry].id);
        std::ostringstream logged;
        core::Logger log(&logged);
        game::Session session(played, settingsFor(difficulty, entry), log);

        bool disturbed = false;
        float seconds = 0.0f;
        for (; seconds < 90.0f && !disturbed; seconds += tick) {
            session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
            disturbed = session.mission().everDetected() ||
                        session.health().value() < 100.0f;
        }
        CAPTURE(seconds);
        CHECK_FALSE(disturbed);
    }
}

void walkRounds(const Expected& mission) {
    CAPTURE(mission.file);
    const world::Level level = shipped(mission.file);
    const world::Level hard = game::atDifficulty(level, Difficulty::Hard);
    std::ostringstream logged;
    core::Logger log(&logged);
    game::Session session(hard, settingsFor(Difficulty::Hard, 0), log);

    std::vector<std::set<std::size_t>> visited(hard.guards.size());
    for (int i = 0; i < 3 * 60 * 60; ++i) {
        session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
        for (std::size_t g = 0; g < visited.size(); ++g) {
            visited[g].insert(session.guards().guards()[g].routeIndex());
        }
    }

    for (std::size_t g = hard.guards.size() - mission.moreOnHard; g < hard.guards.size(); ++g) {
        const ai::Guard& guard = session.guards().guards()[g];
        CAPTURE(guard.id());
        CHECK(visited[g].size() == hard.guards[g].route.size());
        CHECK(guard.capsule().feet.y == doctest::Approx(hard.guards[g].position.y));
    }
    CHECK(logged.str().find("no way") == std::string::npos);
    CHECK(logged.str().find("no room") == std::string::npos);
}

} // namespace

// A test for each mission, so that they can go side by side.
#define MISSION_CASES(number)                                                                 \
    TEST_CASE("standing still at any way in is safe on easy, mission " #number) {             \
        standStill(missions[number - 1], Difficulty::Easy);                                   \
    }                                                                                         \
    TEST_CASE("standing still at any way in is safe on hard, mission " #number) {             \
        standStill(missions[number - 1], Difficulty::Hard);                                   \
    }                                                                                         \
    TEST_CASE("the guards added on hard can walk their rounds, mission " #number) {           \
        walkRounds(missions[number - 1]);                                                     \
    }
MISSION_CASES(1)
MISSION_CASES(2)
MISSION_CASES(3)
MISSION_CASES(4)
MISSION_CASES(5)
MISSION_CASES(6)

TEST_CASE("every easy checkpoint is somewhere the player can walk to") {
    for (const Expected& mission : missions) {
        CAPTURE(mission.file);
        const world::Level level = shipped(mission.file);
        Bot bot(level, settingsFor(Difficulty::Normal, 0));
        for (const world::Checkpoint& checkpoint : level.easyCheckpoints) {
            CAPTURE(checkpoint.id);
            const auto path = bot.pathTo(checkpoint.position);
            REQUIRE_FALSE(path.empty());
            CHECK(std::abs(path.back().y - checkpoint.position.y) < 0.6f);
            CHECK(std::hypot(path.back().x - checkpoint.position.x,
                             path.back().z - checkpoint.position.z) < 0.6f);
        }
    }
}
