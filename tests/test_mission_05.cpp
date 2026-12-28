// Skyline Estate as shipped: it loads, its starts are safe, its guards and dogs can walk their
// rounds, and it can be played through from every way in.
#include "core/rng.h"
#include "core/angles.h"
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

world::Level estate(std::vector<std::string>& warnings) {
    const auto path = std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "missions" /
                      "mission_05.json";
    return world::parseLevel(core::loadJsonFile(path), "mission_05.json", warnings);
}

world::Level estate() {
    std::vector<std::string> warnings;
    return estate(warnings);
}

game::SessionSettings settingsFor(std::size_t entry) {
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    settings.entry = entry;
    settings.loadout = {game::Gadget::SleepGrenade, game::Gadget::DartPistol,
                        game::Gadget::Grapple, game::Gadget::Lockpick};
    return settings;
}

bool isDog(const world::GuardSpawn& guard) { return guard.type == "dog"; }

} // namespace

TEST_CASE("Skyline Estate loads without warnings and holds what the design asks for") {
    std::vector<std::string> warnings;
    const world::Level level = estate(warnings);
    const auto dogs = std::count_if(level.guards.begin(), level.guards.end(), isDog);

    CHECK(warnings.empty());
    CHECK(level.id == "mission_05");
    CHECK(level.floors.size() == 2);
    CHECK(level.guards.size() - static_cast<std::size_t>(dogs) == 14);
    CHECK(dogs == 4);
    // Dogs carry no torch, so they do not count against the limit.
    CHECK(level.guards.size() - static_cast<std::size_t>(dogs) + level.reinforcements.size() <=
          world::maxFlashlights);
    CHECK(level.lights.size() <= world::maxLights);
    CHECK(level.entryPoints.size() == 4);
    CHECK(level.objectives.size() == 3);
    CHECK(level.optionals.size() == 3);
    CHECK(level.targetSeconds == doctest::Approx(1500.0f));
}

TEST_CASE("standing still at any way into Skyline Estate is safe for a minute and a half") {
    const world::Level level = estate();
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
        CHECK_FALSE(session.complete());
    }
}

TEST_CASE("every guard and dog in Skyline Estate can walk its round") {
    const world::Level level = estate();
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

TEST_CASE("reinforcements of Skyline Estate can get to any way in") {
    world::Level level = estate();
    level.guards = level.reinforcements; // set them walking from where they arrive
    level.reinforcements.clear();
    std::ostringstream logged;
    core::Logger log(&logged);
    game::Session session(level, settingsFor(0), log);
    std::vector<std::set<std::size_t>> visited(level.guards.size());
    for (int i = 0; i < 2 * 60 * 60; ++i) {
        session.tick({game::PlayerInput{}, false, false, false, std::nullopt}, tick);
        for (std::size_t g = 0; g < visited.size(); ++g) {
            visited[g].insert(session.guards().guards()[g].routeIndex());
        }
    }
    for (std::size_t g = 0; g < visited.size(); ++g) {
        CHECK(visited[g].size() == level.guards[g].route.size());
    }
    CHECK(logged.str().find("no way") == std::string::npos);
}

// With the guards and dogs taken out, to show that the objectives, doors, traps, stairs and
// exits of the level fit together from every start. Two ways past the study are taken: its
// key card, and the consoles of the security room.
TEST_CASE("Skyline Estate can be completed from every way in") {
    world::Level level = estate();
    level.guards.clear();
    level.reinforcements.clear();

    struct Way {
        std::string gate;    // the gate of the entry's enclosure
        glm::vec3 inside;    // by it, within
        glm::vec3 outside;   // and without
    };
    const std::vector<Way> ways{
        {"d_pen_wall", {-29.5f, 0, -24}, {-29.5f, 0, -22}},
        {"d_pen_service", {29.5f, 0, -24}, {29.5f, 0, -22}},
        {"d_pen_cliff", {28, 0, 25.5f}, {26, 0, 25.5f}},
        {"d_pen_gate", {0, 0, -25}, {0, 0, -23}},
    };
    REQUIRE(ways.size() == level.entryPoints.size());

    for (std::size_t entry = 0; entry < level.entryPoints.size(); ++entry) {
        CAPTURE(level.entryPoints[entry].id);
        game::SessionSettings settings = settingsFor(entry);
        settings.guards.camera->vision.range = 0.01f; // the cameras see nothing
        Bot bot(level, settings);
        bot.crouch = true;

        go(bot, ways[entry].inside);
        unlock(bot, level, ways[entry].gate);
        go(bot, ways[entry].outside);
        // Round the side of the house: the short way lies through its locked doors.
        const glm::vec3 side{ways[entry].outside.x > 1.0f ? 20.0f : -20.0f, 0, 14};
        go(bot, side);
        go(bot, {0, 0, 14}); // the terrace
        unlock(bot, level, "d_terrace");
        go(bot, {0, 0, 9});

        const world::Item& ledger = level.items[indexOf(level.items, "ledger")];
        const bool byConsole = entry % 2 == 1;
        if (byConsole) {
            go(bot, {2.8f, 0, 8});
            unlock(bot, level, "d_security");
            for (const char* id : {"t_door", "t_laser", "t_camera"}) {
                CAPTURE(id);
                const world::Terminal& console = level.terminals[indexOf(level.terminals, id)];
                go(bot, {13.6f, 0, console.position.z});
                REQUIRE(bot.hold(console.position, game::Action::HackTerminal,
                                 console.hackSeconds));
            }
            go(bot, {2.8f, 0, 8});
        }

        // Up the stair.
        go(bot, {-2.9f, 0, -2.8f});
        go(bot, {-2.9f, 4, 4.6f});
        go(bot, {0, 4, 4.8f});
        crossWhenOff(bot, level, "gate_gallery", {0, 4, 7.2f});

        if (!byConsole) {
            go(bot, {-2.8f, 4, 8});
            unlock(bot, level, "d_master");
            go(bot, {-12.6f, 4, 10.4f});
            const world::Item& card = level.items[indexOf(level.items, "key_study")];
            REQUIRE(bot.use(card.position, game::Action::TakeItem));
            go(bot, {-2.8f, 4, 8});
            go(bot, {2.8f, 4, 8});
            unlock(bot, level, "d_study");
            go(bot, {6.8f, 4, 8});
            crossWhenOff(bot, level, "grid_study", {9.5f, 4, 8});
        }
        go(bot, {13, 4, 7}); // under the upper beam, and crouched past the sensor
        REQUIRE(bot.use(ledger.position, game::Action::TakeItem));
        REQUIRE(bot.session.mission().primaryStates()[0].done);
        REQUIRE(bot.session.mission().primaryStates()[1].done);
        CHECK_FALSE(bot.session.complete());

        if (!byConsole) {
            go(bot, {9.5f, 4, 8});
            crossWhenOff(bot, level, "grid_study", {6.8f, 4, 8});
        }
        go(bot, {0, 4, 7.2f});
        crossWhenOff(bot, level, "gate_gallery", {0, 4, 4.8f});
        go(bot, {-2.9f, 4, 4.6f});
        go(bot, {-2.9f, 0, -2.8f});
        go(bot, {0, 0, 9});
        go(bot, {0, 0, 14});
        REQUIRE_FALSE(bot.session.security().ringing());

        go(bot, side);
        go(bot, ways[entry].outside);
        go(bot, level.entryPoints[entry].position);
        CHECK(bot.session.complete());
        for (const game::ObjectiveState& state : bot.session.mission().optionalStates()) {
            CHECK(state.done);
        }
    }
}

// Not a player: it runs at the guards, the dogs, the loot and the ways in, pressing things as it
// goes, to drive alerts, traps, gadgets and checkpoints for a long time on the shipped level.
TEST_CASE("five long noisy runs in Skyline Estate, with everything there, stay sound") {
    const world::Level level = estate();
    core::Rng rng(20261231u);
    int caught = 0;

    for (std::size_t run = 0; run < 5; ++run) {
        CAPTURE(run);
        game::SessionSettings settings = settingsFor(run % level.entryPoints.size());
        if (run % 2 == 1) {
            settings.loadout = {game::Gadget::SleepGrenade, game::Gadget::Coin,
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
