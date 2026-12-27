// Harbor Vault as shipped: it loads, its starts are safe, its guards can walk their rounds,
// the hook reaches its rings, and it can be played through from every way in.
#include "core/angles.h"
#include "core/rng.h"
#include "game/grapple.h"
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

world::Level harbor(std::vector<std::string>& warnings) {
    const auto path = std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "missions" /
                      "mission_02.json";
    return world::parseLevel(core::loadJsonFile(path), "mission_02.json", warnings);
}

world::Level harbor() {
    std::vector<std::string> warnings;
    return harbor(warnings);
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

template <class T> std::size_t indexOf(const std::vector<T>& list, const std::string& id) {
    const auto found = std::find_if(list.begin(), list.end(),
                                    [&id](const T& each) { return each.id == id; });
    REQUIRE(found != list.end());
    return static_cast<std::size_t>(found - list.begin());
}

// Gets a locked door open the way the player would: with its card, else by picking it.
void unlock(Bot& bot, const world::Level& level, const std::string& id) {
    const std::size_t door = indexOf(level.doors, id);
    if (bot.session.world().doorState(door) != world::DoorState::Closed) {
        return;
    }
    const glm::vec3 middle = level.doors[door].center;
    bot.lookAt(middle);
    CAPTURE(id);
    CAPTURE(bot.where());
    if (bot.session.interaction().action == game::Action::UseKeycard) {
        REQUIRE(bot.use(middle, game::Action::UseKeycard));
    } else {
        REQUIRE(bot.hold(middle, game::Action::PickLock, 9.0f));
    }
}

void go(Bot& bot, const glm::vec3& to) {
    const bool there = bot.walkTo(to);
    CAPTURE(bot.where());
    CAPTURE(to.x);
    CAPTURE(to.z);
    REQUIRE(there);
}

// Waits for a blinking gate to go dark, then goes through it.
void crossWhenOff(Bot& bot, const world::Level& level, const std::string& id,
                  const glm::vec3& to) {
    const std::size_t laser = indexOf(level.lasers, id);
    const auto on = [&] { return bot.session.security().laserOn(laser, bot.session.world()); };
    const auto wait = [&bot] {
        game::PlayerInput still;
        still.crouch = true;
        bot.session.tick({still, false, false, false, std::nullopt}, tick);
    };
    for (int i = 0; i < 600 && !on(); ++i) {
        wait();
    }
    for (int i = 0; i < 600 && on(); ++i) {
        wait();
    }
    go(bot, to);
    REQUIRE_FALSE(bot.session.security().ringing());
}

} // namespace

TEST_CASE("Harbor Vault loads without warnings and holds what the design asks for") {
    std::vector<std::string> warnings;
    const world::Level level = harbor(warnings);

    CHECK(warnings.empty());
    CHECK(level.id == "mission_02");
    CHECK(level.floors.size() == 3);
    CHECK(level.guards.size() == 8);
    CHECK(level.reinforcements.size() == 2);
    CHECK(level.guards.size() + level.reinforcements.size() <= world::maxFlashlights);
    CHECK(level.lights.size() <= world::maxLights);
    CHECK(level.cameras.size() == 3);
    CHECK(level.lasers.size() == 3);
    CHECK(level.sensors.size() == 3);
    CHECK(level.anchors.size() == 4);
    CHECK(level.entryPoints.size() == 4);
    CHECK(level.objectives.size() == 3);
    CHECK(level.optionals.size() == 3);
    CHECK(level.targetSeconds == doctest::Approx(1080.0f));
}

TEST_CASE("standing still at any way into the docks is safe for a minute and a half") {
    const world::Level level = harbor();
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

TEST_CASE("every guard on the docks can walk its round") {
    const world::Level level = harbor();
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

TEST_CASE("the hook reaches every ring on the docks and lands where a person can stand") {
    const world::Level level = harbor();
    const world::World world(level, 0.5f);
    const game::PlayerConfig player = shippedPlayer();
    const std::vector<std::pair<std::string, glm::vec3>> from{
        {"a_container", {-17, 0, -3}},
        {"a_gallery", {4, 0, 2.5f}},
        {"a_offices", {10, 0, -2}},
        {"a_roof", {-11, 0, -0.5f}},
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

// With the guards taken out, to show that the objectives, doors, traps, stairs and exits of
// the level fit together from every start. Two ways past the vault's lasers are taken: the
// jammer with the harbor master's card, and the two consoles.
TEST_CASE("Harbor Vault can be completed from every way in") {
    world::Level level = harbor();
    level.guards.clear();
    level.reinforcements.clear();

    // The door each entry goes in by: a point outside it and one inside.
    const std::vector<std::vector<glm::vec3>> ways{
        {{-9.3f, 0, -2}, {-6.6f, 0, -2}},           // the yard's side door
        {{-3, 0, 11.3f}, {-3, 0, 8.4f}},            // the quay door
        {{18.5f, 8, 9.6f}, {13.3f, 4, -3.6f}},      // the hatch stair
        {{16, 0, 11.2f}, {16, 0, 8}, {10.8f, 0, 6}}, // the shift door
    };

    for (std::size_t entry = 0; entry < level.entryPoints.size(); ++entry) {
        CAPTURE(level.entryPoints[entry].id);
        game::SessionSettings settings = settingsFor(entry);
        settings.guards.camera->vision.range = 0.01f; // the cameras see nothing
        Bot bot(level, settings);
        bot.crouch = true; // under the beam at the office door and past the sensors

        for (const glm::vec3& point : ways[entry]) {
            if (entry == 3 && point.z > 9.0f) {
                go(bot, point);
                unlock(bot, level, "d_shift");
                continue;
            }
            go(bot, point);
        }

        const world::Item& ledger = level.items[indexOf(level.items, "black_ledger")];
        const bool jamming = entry % 2 == 0;
        if (entry == 2) {
            crossWhenOff(bot, level, "laser_corridor", {13.3f, 4, -6});
        }
        if (jamming) {
            const world::Item& card = level.items[indexOf(level.items, "keycard_vault")];
            go(bot, {13.3f, 4, -9});
            unlock(bot, level, "d_master");
            go(bot, {16.8f, 4, -9.5f});
            REQUIRE(bot.use(card.position, game::Action::TakeItem));
            go(bot, {13.3f, 4, -9});
            go(bot, {10.8f, 0, -9});
            unlock(bot, level, "d_vault");
            bot.walkTo({13.6f, 0, -9});
            bot.fire(game::Gadget::Jammer);
            REQUIRE(bot.session.world().jamSecondsLeft() > 0.0f);
        } else {
            const world::Terminal& vault = level.terminals[indexOf(level.terminals, "t_vault")];
            const world::Terminal& lasers =
                level.terminals[indexOf(level.terminals, "t_lasers")];
            go(bot, {10.8f, 0, -1.5f});
            unlock(bot, level, "d_security");
            go(bot, {17.3f, 0, 0.9f});
            REQUIRE(bot.hold(lasers.position, game::Action::HackTerminal, lasers.hackSeconds));
            go(bot, {10.8f, 0, -7.6f});
            REQUIRE(bot.hold(vault.position, game::Action::HackTerminal, vault.hackSeconds));
            go(bot, {13.6f, 0, -9});
        }
        go(bot, {17.2f, 0, -9.5f});
        REQUIRE(bot.use(ledger.position, game::Action::TakeItem));
        REQUIRE(bot.session.mission().primaryStates()[0].done);
        REQUIRE(bot.session.mission().primaryStates()[1].done);
        CHECK_FALSE(bot.session.complete());
        go(bot, {10.8f, 0, -9});

        // Back out the way it came in.
        if (entry == 2) {
            go(bot, {13.3f, 4, -6});
            crossWhenOff(bot, level, "laser_corridor", {13.3f, 4, -3.6f});
        }
        for (auto point = ways[entry].rbegin(); point != ways[entry].rend(); ++point) {
            go(bot, *point);
        }
        go(bot, level.entryPoints[entry].position);
        CHECK(bot.session.complete());
        for (const game::ObjectiveState& state : bot.session.mission().optionalStates()) {
            CHECK(state.done);
        }
    }
}

TEST_CASE("the camera console of Harbor Vault blinds the camera on the vault") {
    world::Level level = harbor();
    level.guards.clear();
    level.reinforcements.clear();
    game::SessionSettings settings = settingsFor(3); // with the staff card
    settings.guards.camera->vision.range = 0.01f;
    Bot bot(level, settings);
    bot.crouch = true;

    go(bot, {16, 0, 11.2f});
    unlock(bot, level, "d_shift");
    go(bot, {10.8f, 0, 6});
    go(bot, {10.8f, 0, -1.5f});
    unlock(bot, level, "d_security");
    const world::Terminal& camera = level.terminals[indexOf(level.terminals, "t_camera")];
    go(bot, {17.3f, 0, -3.9f});
    REQUIRE(bot.hold(camera.position, game::Action::HackTerminal, camera.hackSeconds));
    CHECK(bot.session.guards().cameras()[camera.camera].disabled());
}

// Not a player: it runs at the guards, the loot and the ways in, pressing things as it goes,
// to drive alerts, traps, gadgets and checkpoints for a long time on the shipped level.
TEST_CASE("five long noisy runs on the docks, with everything there, stay sound") {
    const world::Level level = harbor();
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
