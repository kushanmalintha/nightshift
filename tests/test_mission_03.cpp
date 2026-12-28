// Glass Museum as shipped: it loads, its starts are safe, its guards can walk their rounds,
// its breakers and light grids work as puzzles, and it can be played through from every way in.
#include "core/angles.h"
#include "core/rng.h"
#include "game/grapple.h"
#include "game/session.h"
#include "mission_bot.h"
#include "scene.h"
#include "world/visibility.h"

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

world::Level museum(std::vector<std::string>& warnings) {
    const auto path = std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "missions" /
                      "mission_03.json";
    return world::parseLevel(core::loadJsonFile(path), "mission_03.json", warnings);
}

world::Level museum() {
    std::vector<std::string> warnings;
    return museum(warnings);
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

// The breakers that are thrown in a set, one bit for each, in the order of the level.
std::vector<std::size_t> breakersOf(const world::Level& level) {
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < level.switches.size(); ++i) {
        if (level.switches[i].breaker) {
            found.push_back(i);
        }
    }
    return found;
}

// Every set of breakers that leaves all the lamps they control dark.
std::vector<unsigned> darkeningSets(const world::Level& level) {
    const std::vector<std::size_t> breakers = breakersOf(level);
    std::set<std::size_t> hall;
    for (const std::size_t i : breakers) {
        hall.insert(level.switches[i].lights.begin(), level.switches[i].lights.end());
    }
    std::vector<unsigned> found;
    for (unsigned set = 1; set < (1u << breakers.size()); ++set) {
        world::World world(level, 0.5f);
        for (std::size_t b = 0; b < breakers.size(); ++b) {
            if ((set & (1u << b)) != 0) {
                world.useSwitch(breakers[b]);
            }
        }
        if (std::none_of(hall.begin(), hall.end(),
                         [&world](std::size_t lamp) { return world.lightOn(lamp); })) {
            found.push_back(set);
        }
    }
    return found;
}

} // namespace

TEST_CASE("Glass Museum loads without warnings and holds what the design asks for") {
    std::vector<std::string> warnings;
    const world::Level level = museum(warnings);

    CHECK(warnings.empty());
    CHECK(level.id == "mission_03");
    CHECK(level.floors.size() == 3);
    CHECK(level.guards.size() == 10);
    CHECK(level.reinforcements.size() == 2);
    CHECK(level.guards.size() + level.reinforcements.size() <= world::maxFlashlights);
    CHECK(level.lights.size() <= world::maxLights);
    CHECK(level.cameras.size() == 4);
    CHECK(level.lasers.size() == 5);
    CHECK(level.sensors.size() == 4);
    CHECK(level.anchors.size() == 3);
    CHECK(level.entryPoints.size() == 4);
    CHECK(level.objectives.size() == 3);
    CHECK(level.optionals.size() == 3);
    CHECK(breakersOf(level).size() == 4);
    CHECK(level.targetSeconds == doctest::Approx(1200.0f));
}

TEST_CASE("standing still at any way into the museum is safe for a minute and a half") {
    const world::Level level = museum();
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

TEST_CASE("every guard in the museum can walk its round") {
    const world::Level level = museum();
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

TEST_CASE("the hook reaches every ring of the museum and lands where a person can stand") {
    const world::Level level = museum();
    const world::World world(level, 0.5f);
    const game::PlayerConfig player = shippedPlayer();
    const std::vector<std::pair<std::string, glm::vec3>> from{
        {"a_south", {4, 0, -18}},
        {"a_balcony", {4.5f, 0, 8.6f}},
        {"a_gallery", {-5.5f, 0, 2}},
    };
    REQUIRE(from.size() == level.anchors.size());
    for (const auto& [id, feet] : from) {
        CAPTURE(id);
        const world::Anchor& anchor = level.anchors[indexOf(level.anchors, id)];
        const glm::vec3 eye = feet + glm::vec3(0, player.eyeHeightStanding, 0);
        const auto shot = game::grappleShot(
            world, level.anchors, eye, glm::normalize(anchor.position - eye),
            {feet, player.capsuleRadius, player.heightCrouched}, shippedGadgets().grapple);
        REQUIRE(shot.has_value());
        CHECK(level.anchors[shot->anchor].id == id);
        CHECK_FALSE(world::overlapsAny({anchor.land + glm::vec3(0, 0.02f, 0),
                                        player.capsuleRadius, player.heightStanding},
                                       world.solids()));
        CHECK(world.surfaceUnder(anchor.land).has_value());
    }
}

TEST_CASE("exactly one set of breakers darkens the great hall, and it is not all of them") {
    const world::Level level = museum();
    const std::vector<unsigned> sets = darkeningSets(level);
    REQUIRE(sets.size() == 1);
    const std::size_t all = (1u << breakersOf(level).size()) - 1u;
    CHECK(sets.front() != all);
    CHECK((sets.front() & (sets.front() - 1u)) != 0u); // more than one breaker

    // And it matters: the floor of the hall goes from lit to hiding the player.
    const game::PlayerConfig player = shippedPlayer();
    const auto seenAt = [&](const world::World& world, const glm::vec3& feet) {
        return world::visibility(world, {feet, player.heightStanding, false, false},
                                 player.visibility);
    };
    const std::vector<glm::vec3> spots{{-3.5f, 0, 5}, {3.5f, 0, 5}, {0, 0, 5.5f}, {0, 0, -3}};
    world::World world(level, 0.5f);
    std::vector<float> before;
    for (const glm::vec3& spot : spots) {
        before.push_back(seenAt(world, spot));
    }
    const std::vector<std::size_t> breakers = breakersOf(level);
    for (std::size_t b = 0; b < breakers.size(); ++b) {
        if ((sets.front() & (1u << b)) != 0) {
            world.useSwitch(breakers[b]);
        }
    }
    for (std::size_t i = 0; i < spots.size(); ++i) {
        CAPTURE(i);
        CAPTURE(before[i]);
        CAPTURE(seenAt(world, spots[i]));
        CHECK(before[i] >= 34.0f);
        CHECK(seenAt(world, spots[i]) <= 33.0f);
    }
}

TEST_CASE("every breaker can be thrown from the balcony") {
    world::Level level = museum();
    level.guards.clear();
    level.reinforcements.clear();
    game::SessionSettings settings = settingsFor(2); // from the roof
    settings.guards.camera->vision.range = 0.01f;
    Bot bot(level, settings);
    bot.crouch = true;
    go(bot, {16.9f, 8, 10.4f});
    go(bot, {0, 4, 11.3f});
    bot.crouch = false; // to see over the console

    for (const std::size_t index : breakersOf(level)) {
        const world::Switch& breaker = level.switches[index];
        CAPTURE(breaker.id);
        go(bot, {breaker.position.x, 4, 11.3f});
        const bool wasOn = bot.session.world().lightOn(breaker.lights.front());
        REQUIRE(bot.use(breaker.position, game::Action::ThrowBreaker));
        CHECK(bot.session.world().lightOn(breaker.lights.front()) != wasOn);
    }
}

TEST_CASE("the low beam upstairs can be jumped") {
    world::Level level = museum();
    level.guards.clear();
    level.reinforcements.clear();
    game::SessionSettings settings = settingsFor(2);
    settings.guards.camera->vision.range = 0.01f;
    Bot bot(level, settings);
    bot.crouch = true;
    go(bot, {16.9f, 8, 10.4f});
    go(bot, {-10, 4, -0.8f});

    bot.turnTo(180.0f); // south, at the beam
    bool jumped = false;
    for (int i = 0; i < 120; ++i) {
        game::TickInput input;
        input.move = game::PlayerInput{};
        input.move->forward = 1.0f;
        if (!jumped && bot.session.player().feet().z < -2.2f) {
            input.move->jump = true;
            jumped = true;
        }
        bot.session.tick(input, tick);
    }
    CHECK(jumped);
    CHECK(bot.session.player().feet().z < -4.0f);
    CHECK_FALSE(bot.session.security().ringing());
}

// With the guards taken out, to show that the objectives, doors, traps, stairs and exits of
// the level fit together from every start. Two ways into the treasure room are taken: the
// curator's card with the jammer, and the three consoles of the security room.
TEST_CASE("Glass Museum can be completed from every way in") {
    world::Level level = museum();
    level.guards.clear();
    level.reinforcements.clear();

    // The door each entry goes in by: a point outside it, its name and a point inside.
    struct Way {
        glm::vec3 outside;
        std::string door;
        glm::vec3 inside;
    };
    const std::vector<Way> ways{
        {{-19.4f, 0, 11}, "d_west", {-16.2f, 0, 11}},
        {{19.4f, 0, 11}, "d_east", {16.4f, 0, 11}},
        {{16.9f, 8, 10.4f}, "d_hatch", {16.9f, 8, 8.4f}},
        {{0, 0, 15.4f}, "d_front", {0, 0, 12.4f}},
    };

    for (std::size_t entry = 0; entry < level.entryPoints.size(); ++entry) {
        CAPTURE(level.entryPoints[entry].id);
        game::SessionSettings settings = settingsFor(entry);
        settings.guards.camera->vision.range = 0.01f; // the cameras see nothing
        Bot bot(level, settings);
        bot.crouch = true; // under the beams and past the sensors

        go(bot, ways[entry].outside);
        unlock(bot, level, ways[entry].door);
        go(bot, ways[entry].inside);

        const world::Item& sun = level.items[indexOf(level.items, "sun_of_aster")];
        const bool jamming = entry % 2 == 0;
        if (jamming) {
            const world::Item& card = level.items[indexOf(level.items, "key_curator")];
            go(bot, {9.5f, 4, -1.8f});
            crossWhenOff(bot, level, "laser_upper_e", {9.5f, 4, -4.3f});
            go(bot, {9.2f, 4, -10});
            unlock(bot, level, "d_office_e");
            go(bot, {1.7f, 4, -10});
            REQUIRE(bot.use(card.position, game::Action::TakeItem));
            go(bot, {9.5f, 4, -4.3f});
            crossWhenOff(bot, level, "laser_upper_e", {9.5f, 4, -1.8f});
            go(bot, {0, 0, -4.6f});
            unlock(bot, level, "d_treasure");
            go(bot, {0, 0, -6.9f});
            bot.fire(game::Gadget::Jammer);
            REQUIRE(bot.session.world().jamSecondsLeft() > 0.0f);
        } else {
            go(bot, {13, 0, -0.8f});
            unlock(bot, level, "d_security");
            for (const char* id : {"t_door", "t_outer", "t_inner"}) {
                CAPTURE(id);
                const world::Terminal& console =
                    level.terminals[indexOf(level.terminals, id)];
                go(bot, {15.4f, 0, console.position.z});
                REQUIRE(bot.hold(console.position, game::Action::HackTerminal,
                                 console.hackSeconds));
            }
            const world::Terminal& camera = level.terminals[indexOf(level.terminals, "t_camera")];
            go(bot, {9.8f, 0, -11.9f});
            REQUIRE(bot.hold(camera.position, game::Action::HackTerminal, camera.hackSeconds));
            CHECK(bot.session.guards().cameras()[camera.camera].disabled());
        }
        go(bot, {0, 0, -11.9f});
        REQUIRE(bot.use(sun.position, game::Action::TakeItem));
        REQUIRE(bot.session.mission().primaryStates()[0].done);
        REQUIRE(bot.session.mission().primaryStates()[1].done);
        CHECK_FALSE(bot.session.complete());
        go(bot, {0, 0, -4.6f});
        REQUIRE_FALSE(bot.session.security().ringing());

        // Back out the way it came in.
        go(bot, ways[entry].inside);
        go(bot, ways[entry].outside);
        go(bot, level.entryPoints[entry].position);
        CHECK(bot.session.complete());
        for (const game::ObjectiveState& state : bot.session.mission().optionalStates()) {
            CHECK(state.done);
        }
    }
}

// Not a player: it runs at the guards, the loot and the ways in, pressing things as it goes,
// to drive alerts, traps, gadgets and checkpoints for a long time on the shipped level.
TEST_CASE("five long noisy runs in the museum, with everything there, stay sound") {
    const world::Level level = museum();
    core::Rng rng(20261228u);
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
