// Black Site as shipped: it loads, its starts are safe, its guards can walk their rounds, its
// supervisors miss a guard who is taken down, and it can be played through from every way in.
#include "core/angles.h"
#include "core/rng.h"
#include "game/session.h"
#include "mission_bot.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;
using namespace ns::test;

namespace {

world::Level blackSite(std::vector<std::string>& warnings) {
    const auto path = std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "missions" /
                      "mission_04.json";
    return world::parseLevel(core::loadJsonFile(path), "mission_04.json", warnings);
}

world::Level blackSite() {
    std::vector<std::string> warnings;
    return blackSite(warnings);
}

game::SessionSettings settingsFor(std::size_t entry) {
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    settings.entry = entry;
    settings.loadout = {game::Gadget::Jammer, game::Gadget::SmokeBomb, game::Gadget::Grapple,
                        game::Gadget::Lockpick};
    return settings;
}

bool isSupervisor(const world::GuardSpawn& guard) { return guard.type == "supervisor"; }

} // namespace

TEST_CASE("Black Site loads without warnings and holds what the design asks for") {
    std::vector<std::string> warnings;
    const world::Level level = blackSite(warnings);

    CHECK(warnings.empty());
    CHECK(level.id == "mission_04");
    CHECK(level.floors.size() == 3);
    CHECK(level.guards.size() == 12);
    CHECK(std::count_if(level.guards.begin(), level.guards.end(), isSupervisor) == 2);
    CHECK(level.reinforcements.size() == 2);
    CHECK(level.guards.size() + level.reinforcements.size() <= world::maxFlashlights);
    CHECK(level.lights.size() <= world::maxLights);
    CHECK(level.cameras.size() == 4);
    CHECK(level.lasers.size() == 4);
    CHECK(level.sensors.size() == 4);
    CHECK(level.entryPoints.size() == 4);
    CHECK(level.objectives.size() == 3);
    CHECK(level.optionals.size() == 3);
    CHECK(level.targetSeconds == doctest::Approx(1320.0f));
}

TEST_CASE("standing still at any way into Black Site is safe for a minute and a half") {
    const world::Level level = blackSite();
    for (std::size_t entry = 0; entry < level.entryPoints.size(); ++entry) {
        CAPTURE(level.entryPoints[entry].id);
        std::ostringstream logged;
        core::Logger log(&logged);
        game::Session session(level, settingsFor(entry), log);

        bool disturbed = false;
        float seconds = 0.0f;
        for (; seconds < 90.0f && !disturbed; seconds += tick) {
            session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
            disturbed = session.mission().everDetected() || session.health().value() < 100.0f;
        }
        CAPTURE(seconds);
        CHECK_FALSE(disturbed);
        CHECK(session.player().feet().y ==
              doctest::Approx(level.entryPoints[entry].position.y));
        CHECK_FALSE(session.complete());
    }
}

TEST_CASE("every guard in Black Site can walk its round") {
    const world::Level level = blackSite();
    std::ostringstream logged;
    core::Logger log(&logged);
    game::Session session(level, settingsFor(0), log);

    std::vector<std::set<std::size_t>> visited(level.guards.size());
    for (int i = 0; i < 5 * 60 * 60; ++i) {
        session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
        for (std::size_t g = 0; g < visited.size(); ++g) {
            visited[g].insert(session.guards().guards()[g].routeIndex());
        }
    }

    for (std::size_t g = 0; g < visited.size(); ++g) {
        const ai::Guard& guard = session.guards().guards()[g];
        CAPTURE(guard.id());
        CHECK(visited[g].size() == level.guards[g].route.size());
        CHECK(guard.capsule().feet.y == doctest::Approx(level.guards[g].position.y));
        CHECK(guard.state() == ai::AlertState::Calm);
    }
    CHECK(logged.str().find("no way") == std::string::npos);
    CHECK(logged.str().find("no room") == std::string::npos);
}

TEST_CASE("any guard taken down in Black Site is missed, and others go to look") {
    const world::Level level = blackSite();
    const ai::GuardSettings settings = shippedGuards();
    const world::Capsule nobody{{-22.0f, 8, 14.0f}, 0.3f, 1.8f}; // shut in the service tunnel

    for (std::size_t lost = 0; lost < level.guards.size(); ++lost) {
        CAPTURE(level.guards[lost].id);
        std::ostringstream logged;
        core::Logger log(&logged);
        world::World world(level, 0.5f);
        ai::GuardSystem guards(level, settings, world, log);
        guards.guard(lost).knockOut();

        int missing = 0;
        std::set<std::size_t> searched;
        for (int i = 0; i < 45 * 60; ++i) {
            const ai::GuardReport report = guards.update(world, nobody, 9.81f, tick);
            missing += report.missing;
            for (std::size_t g = 0; g < guards.guards().size(); ++g) {
                if (guards.guards()[g].state() == ai::AlertState::Searching) {
                    searched.insert(g);
                }
            }
        }
        CHECK(missing == 1);
        CHECK(searched.size() >= 3);
        CHECK(logged.str().find("no way") == std::string::npos);
        CHECK(logged.str().find("no room") == std::string::npos);
    }
}

// With the guards taken out, to show that the objectives, doors, traps, stairs and exits of
// the level fit together from every start. Two ways into containment are taken: the
// director's card with the jammer, and the consoles of the security room.
TEST_CASE("Black Site can be completed from every way in") {
    world::Level level = blackSite();
    level.guards.clear();
    level.reinforcements.clear();

    // The door of each entry's room: a point inside the room, its name and one in the
    // corridor.
    struct Way {
        glm::vec3 room;
        std::string door;
        glm::vec3 corridor;
    };
    const std::vector<Way> ways{
        {{-20, 8, 3.2f}, "d_tunnel", {-20, 8, 0}},
        {{-20, 8, -3.2f}, "d_vent", {-20, 8, 0}},
        {{-20, 0, 3.2f}, "d_outflow", {-20, 0, 0}},
        {{20, 8, 3.2f}, "d_staffdoor", {20, 8, 0}},
    };
    REQUIRE(ways.size() == level.entryPoints.size());

    for (std::size_t entry = 0; entry < level.entryPoints.size(); ++entry) {
        CAPTURE(level.entryPoints[entry].id);
        game::SessionSettings settings = settingsFor(entry);
        settings.guards.camera->vision.range = 0.01f; // the cameras see nothing
        Bot bot(level, settings);
        bot.crouch = true; // past the sensors and under the beams

        go(bot, ways[entry].room);
        unlock(bot, level, ways[entry].door);
        go(bot, ways[entry].corridor);

        // The labs' corridor has a blinking gate between the two stairs.
        const auto westward = [&] {
            go(bot, {-4.6f, 4, 0});
            crossWhenOff(bot, level, "gate_b2", {-7.4f, 4, 0});
        };
        const auto eastward = [&] {
            go(bot, {-7.4f, 4, 0});
            crossWhenOff(bot, level, "gate_b2", {-4.6f, 4, 0});
        };

        const world::Item& sample = level.items[indexOf(level.items, "sample_zero")];
        const bool deep = level.entryPoints[entry].position.y < 1.0f;
        const bool jamming = entry % 2 == 0;
        if (jamming) {
            const world::Item& card = level.items[indexOf(level.items, "key_director")];
            if (deep) {
                eastward();
            }
            go(bot, {0.6f, 4, 8.9f});
            REQUIRE(bot.use(card.position, game::Action::TakeItem));
            westward();
            go(bot, {0, 0, -0.8f});
            unlock(bot, level, "d_containment");
            go(bot, {0, 0, -3.5f});
            bot.fire(game::Gadget::Jammer);
            REQUIRE(bot.session.world().jamSecondsLeft() > 0.0f);
        } else {
            go(bot, {0, 8, 0.8f});
            unlock(bot, level, "d_security");
            for (const char* id : {"t_door", "t_outer", "t_inner", "t_camera"}) {
                CAPTURE(id);
                const world::Terminal& console =
                    level.terminals[indexOf(level.terminals, id)];
                const float side = console.position.x > 0.0f ? -1.1f : 1.1f;
                go(bot, {console.position.x + side, 8, console.position.z});
                REQUIRE(bot.hold(console.position, game::Action::HackTerminal,
                                 console.hackSeconds));
            }
            westward();
            go(bot, {0, 0, -0.8f});
        }
        go(bot, {0, 0, -12.2f});
        REQUIRE(bot.use(sample.position, game::Action::TakeItem));
        REQUIRE(bot.session.mission().primaryStates()[0].done);
        REQUIRE(bot.session.mission().primaryStates()[1].done);
        CHECK_FALSE(bot.session.complete());

        if (jamming) {
            go(bot, {0, 0, -7.6f});
            crossWhenOff(bot, level, "grid_outer", {0, 0, -5.0f});
        }
        go(bot, {0, 0, -0.8f});
        REQUIRE_FALSE(bot.session.security().ringing());

        // Back to where it came in.
        if (!deep) {
            eastward();
        }
        go(bot, ways[entry].corridor);
        go(bot, level.entryPoints[entry].position);
        CHECK(bot.session.complete());
        for (const game::ObjectiveState& state : bot.session.mission().optionalStates()) {
            CHECK(state.done);
        }
    }
}

// Not a player: it runs at the guards, the loot and the ways in, pressing things as it goes,
// to drive alerts, traps, gadgets and checkpoints for a long time on the shipped level.
TEST_CASE("five long noisy runs in Black Site, with everything there, stay sound") {
    const world::Level level = blackSite();
    core::Rng rng(20261229u);
    int caught = 0;

    for (std::size_t run = 0; run < 5; ++run) {
        CAPTURE(run);
        game::SessionSettings settings = settingsFor(run % level.entryPoints.size());
        if (run % 2 == 1) {
            settings.loadout = {game::Gadget::DartPistol, game::Gadget::Coin,
                                game::Gadget::Baton, game::Gadget::SmokeBomb};
        }
        Bot bot(level, settings);

        const auto pick = [&rng](std::size_t count) { return rng.next() % count; };
        int ticks = 0;
        while (ticks < 2 * 60 * 60 && !bot.session.complete()) {
            glm::vec3 goal;
            switch (pick(3)) {
            case 0: goal = bot.session.guards().guards()[pick(level.guards.size())].capsule().feet;
                break;
            case 1: goal = level.items[pick(level.items.size())].position; break;
            default: goal = level.entryPoints[pick(level.entryPoints.size())].position; break;
            }
            goal.y = level.floors[world::floorAt(level.floors, goal.y).value_or(0)].y;

            const std::vector<glm::vec3> path = bot.pathTo(goal);
            bot.session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
            ++ticks;
            bool retry = false;
            for (const glm::vec3& point : path) {
                for (int stuck = 0; stuck < 4 * 60 && !retry; ++stuck, ++ticks) {
                    const glm::vec3 to = point - bot.session.player().feet();
                    if (std::hypot(to.x, to.z) < 0.3f) {
                        break;
                    }
                    bot.turnTo(core::yawOf(to.x, to.z));
                    game::TickInput input;
                    input.move = game::PlayerInput{};
                    input.move->forward = 1.0f;
                    input.move->run = pick(4) == 0;
                    input.use = pick(20) == 0;
                    input.useHeld = input.use || pick(2) == 0;
                    input.fire = pick(90) == 0;
                    if (pick(200) == 0) {
                        input.select = static_cast<game::Gadget>(
                            pick(static_cast<std::size_t>(game::Gadget::Count)));
                    }
                    bot.session.tick(input, tick);
                    if (bot.session.failure() != game::Failure::None) {
                        bot.session.restart();
                        REQUIRE(bot.session.failure() == game::Failure::None);
                        ++caught;
                        retry = true;
                    }
                }
                if (retry) {
                    break;
                }
            }

            const glm::vec3 feet = bot.session.player().feet();
            REQUIRE(std::isfinite(feet.x + feet.y + feet.z));
            REQUIRE(feet.y > -1.0f);
            REQUIRE(bot.session.health().value() >= 0.0f);
        }
    }
    CHECK(caught > 0); // or the guards were never really met
}
