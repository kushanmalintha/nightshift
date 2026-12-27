// Meridian Tower as shipped: it loads, its starts are safe, its guards can walk their rounds,
// and it can be played through from every way in.
#include "ai/pathfinding.h"
#include "core/angles.h"
#include "core/rng.h"
#include "game/session.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;
using namespace ns::test;

namespace {

world::Level meridian(std::vector<std::string>& warnings) {
    const auto path = std::filesystem::path(NIGHTSHIFT_SOURCE_DIR) / "data" / "missions" /
                      "mission_01.json";
    return world::parseLevel(core::loadJsonFile(path), "mission_01.json", warnings);
}

world::Level meridian() {
    std::vector<std::string> warnings;
    return meridian(warnings);
}

game::SessionSettings settingsFor(std::size_t entry) {
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();
    settings.entry = entry;
    return settings;
}

const std::vector<std::string> entryIds{"e_roof", "e_ledge", "e_dock", "e_lobby"};

// Plays the level by the same means a person has: looking, walking and the E key.
class Bot {
public:
    Bot(const world::Level& level, const game::SessionSettings& settings)
        : log_(&logged_), session(level, settings, log_),
          camera_{70.0f, 0.1f, false, 89.0f, 1.0f, 1.0f} {
        std::vector<world::Aabb> statics;
        for (const world::Box& box : level.boxes) {
            statics.push_back(world::Aabb::fromCenter(box.center, box.size));
        }
        std::vector<world::Aabb> doorways;
        for (const world::Door& door : level.doors) {
            doorways.push_back(world::Aabb::fromCenter(door.center, door.size));
        }
        const std::vector<glm::vec3> seeds{level.entryPoints.front().position};
        grid_ = std::make_unique<world::NavGrid>(
            statics, doorways, 0.0f,
            world::NavSettings{0.25f, settings.player.capsuleRadius,
                               settings.player.heightStanding, settings.player.stepHeight},
            seeds);
    }

    // Walks there, opening the doors on the way. False if there is no way or it takes too
    // long.
    bool walkTo(const glm::vec3& goal) {
        const auto path = ai::findPath(*grid_, session.player().feet(), goal,
                                       [](std::size_t) { return true; });
        if (!path) {
            return false;
        }
        for (const glm::vec3& point : *path) {
            for (int ticks = 0;; ++ticks) {
                const glm::vec3 to = point - session.player().feet();
                if (std::hypot(to.x, to.z) < 0.15f && std::abs(to.y) < 0.6f) {
                    break;
                }
                if (ticks > 20 * 60 || session.complete()) {
                    return session.complete();
                }
                openDoorAhead(point);
                face(core::yawOf(to.x, to.z), 0.0f);
                step({1.0f});
            }
        }
        return true;
    }

    void lookAt(const glm::vec3& target) {
        const glm::vec3 to = target - session.player().eyePosition(1.0f);
        face(core::yawOf(to.x, to.z),
             glm::degrees(std::atan2(to.y, std::hypot(to.x, to.z))));
    }

    // Looks at it and presses E, if E would do this.
    bool use(const glm::vec3& target, game::Action expected) {
        lookAt(target);
        if (session.interaction().action != expected) {
            return false;
        }
        step({}, true);
        return true;
    }

    bool hold(const glm::vec3& target, game::Action expected, float seconds) {
        if (!use(target, expected)) {
            return false;
        }
        for (int i = 0; i < static_cast<int>(seconds / tick) + 30; ++i) {
            session.tick({game::PlayerInput{}, false, true, false, std::nullopt}, tick);
        }
        return true;
    }

    // The way there through every door, for a run that steers itself.
    std::vector<glm::vec3> pathTo(const glm::vec3& goal) const {
        const auto path = ai::findPath(*grid_, session.player().feet(), goal,
                                       [](std::size_t) { return true; });
        return path ? std::vector<glm::vec3>(path->begin(), path->end())
                    : std::vector<glm::vec3>{};
    }

    void turnTo(float yaw) { face(yaw, 0.0f); }

    std::string where() const {
        const glm::vec3 feet = session.player().feet();
        return std::to_string(feet.x) + ", " + std::to_string(feet.y) + ", " +
               std::to_string(feet.z);
    }

private:
    void step(const game::PlayerInput& input, bool use = false) {
        session.tick({input, use, use, false, std::nullopt}, tick);
    }

    void face(float yaw, float pitch) {
        const game::Look& look = session.player().look();
        const float sensitivity = camera_.mouseDegreesPerCount;
        session.turn(camera_, core::yawDifference(look.yawDegrees(), yaw) / sensitivity,
                     -(pitch - look.pitchDegrees()) / sensitivity);
    }

    void openDoorAhead(const glm::vec3& point) {
        const world::World& world = session.world();
        const glm::vec3 feet = session.player().feet();
        for (std::size_t i = 0; i < world.doorCount(); ++i) {
            const world::Aabb doorway = world.doorway(i);
            const glm::vec3 middle = (doorway.min + doorway.max) * 0.5f;
            if (world.doorState(i) != world::DoorState::Closed ||
                std::hypot(middle.x - feet.x, middle.z - feet.z) > 1.5f ||
                std::abs(doorway.min.y - feet.y) > 1.0f ||
                glm::dot(glm::vec2(middle.x - feet.x, middle.z - feet.z),
                         glm::vec2(point.x - feet.x, point.z - feet.z)) <= 0.0f) {
                continue;
            }
            lookAt(middle);
            const game::Action action = session.interaction().action;
            if (action == game::Action::OpenDoor || action == game::Action::UseKeycard) {
                step({}, true);
                for (int ticks = 0; ticks < 40; ++ticks) {
                    step({});
                }
            }
        }
    }

    std::ostringstream logged_;
    core::Logger log_;

public:
    game::Session session;

private:
    game::CameraSettings camera_;
    std::unique_ptr<world::NavGrid> grid_;
};

const world::Item& itemNamed(const world::Level& level, const std::string& id) {
    return *std::find_if(level.items.begin(), level.items.end(),
                         [&id](const world::Item& item) { return item.id == id; });
}

} // namespace

TEST_CASE("Meridian Tower loads without warnings and holds what the design asks for") {
    std::vector<std::string> warnings;
    const world::Level level = meridian(warnings);

    CHECK(warnings.empty());
    CHECK(level.floors.size() == 6);
    CHECK(level.guards.size() == 6);
    CHECK(level.reinforcements.size() == 2);
    CHECK(level.lights.size() <= world::maxLights);
    CHECK(level.cameras.size() == 2);
    REQUIRE(level.entryPoints.size() == 4);
    for (std::size_t i = 0; i < entryIds.size(); ++i) {
        CHECK(level.entryPoints[i].id == entryIds[i]);
    }
    CHECK(level.objectives.size() == 3);
    CHECK(level.optionals.size() == 3);
    CHECK(level.targetSeconds > 0.0f);

    const auto onFloor = [&level](std::size_t floor) {
        return std::count_if(level.guards.begin(), level.guards.end(),
                             [&](const world::GuardSpawn& guard) {
                                 return world::floorAt(level.floors, guard.position.y) == floor;
                             });
    };
    CHECK(onFloor(0) == 0); // garage
    CHECK(onFloor(1) == 2); // lobby
    CHECK(onFloor(2) == 1); // servers
    CHECK(onFloor(3) == 1); // offices
    CHECK(onFloor(4) == 2); // vault
    CHECK(onFloor(5) == 0); // roof
}

TEST_CASE("standing still at any way in is safe for a minute and a half") {
    const world::Level level = meridian();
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
        CHECK(session.failure() == game::Failure::None);
        CHECK(session.player().feet().y ==
              doctest::Approx(level.entryPoints[entry].position.y));
        CHECK_FALSE(session.complete()); // starting at an exit is not escaping
    }
}

TEST_CASE("every guard can walk its round") {
    const world::Level level = meridian();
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

// With the guards taken out, to show that the objectives, doors, stairs and exits of the
// level fit together from every start.
TEST_CASE("the mission can be completed from every way in") {
    world::Level level = meridian();
    level.guards.clear();
    level.reinforcements.clear();

    for (std::size_t entry = 0; entry < level.entryPoints.size(); ++entry) {
        CAPTURE(level.entryPoints[entry].id);
        game::SessionSettings settings = settingsFor(entry);
        settings.guards.camera->vision.range = 0.01f; // the cameras see nothing
        Bot bot(level, settings);

        const world::Item& core = itemNamed(level, "helix_core");
        const bool byCard = entry % 2 == 1; // the vault by keycard, else by terminal
        if (byCard) {
            const world::Item& card = itemNamed(level, "keycard_vault");
            REQUIRE(bot.walkTo({card.position.x - 1.4f, 12.0f, card.position.z}));
            CAPTURE(bot.where());
            REQUIRE(bot.use(card.position, game::Action::TakeItem));
        }
        const world::Terminal& terminal = level.terminals.front();
        const world::Door& vault = level.doors[terminal.door];
        REQUIRE(bot.walkTo({-7.0f, 16.0f, byCard ? vault.center.z : terminal.position.z}));
        CAPTURE(bot.where());
        if (byCard) {
            // The card may already have opened it on the way up to it.
            if (bot.session.world().doorState(terminal.door) == world::DoorState::Closed) {
                REQUIRE(bot.use(vault.center, game::Action::UseKeycard));
            }
            CHECK_FALSE(bot.session.world().locked(terminal.door));
        } else {
            REQUIRE(bot.hold(terminal.position, game::Action::HackTerminal,
                             terminal.hackSeconds));
        }
        REQUIRE(bot.walkTo({core.position.x + 1.2f, 16.0f, core.position.z}));
        CAPTURE(bot.where());
        REQUIRE(bot.use(core.position, game::Action::TakeItem));
        REQUIRE(bot.session.mission().primaryStates()[0].done);
        REQUIRE(bot.session.mission().primaryStates()[1].done);
        CHECK_FALSE(bot.session.complete());

        // Back out the way it came in.
        REQUIRE(bot.walkTo(level.entryPoints[entry].position));
        CAPTURE(bot.where());
        CHECK(bot.session.complete());
        for (const game::ObjectiveState& state : bot.session.mission().optionalStates()) {
            CHECK(state.done);
        }
    }
}

TEST_CASE("the lift and the camera terminal of the shipped level work") {
    world::Level level = meridian();
    level.guards.clear();
    level.reinforcements.clear();
    game::SessionSettings settings = settingsFor(2); // the loading dock
    settings.guards.camera->vision.range = 0.01f;
    Bot bot(level, settings);

    const auto up = std::find_if(level.lifts.begin(), level.lifts.end(),
                                 [](const world::Lift& lift) { return lift.id == "lift_0_up"; });
    REQUIRE(up != level.lifts.end());
    REQUIRE(bot.walkTo({up->panel.x, 0.0f, -8.6f}));
    REQUIRE(bot.use(up->panel, game::Action::RideLift));
    CHECK(bot.session.player().feet().y == doctest::Approx(4.0f));

    const auto camera = std::find_if(
        level.terminals.begin(), level.terminals.end(), [](const world::Terminal& terminal) {
            return terminal.action == world::TerminalAction::DisableCamera;
        });
    REQUIRE(camera != level.terminals.end());
    // The server room is locked to all but staff: pick it from outside.
    const auto server = std::find_if(level.doors.begin(), level.doors.end(),
                                     [](const world::Door& door) { return door.id == "d_server"; });
    REQUIRE(server != level.doors.end());
    REQUIRE(bot.walkTo({server->center.x, 8.0f, server->center.z - 1.0f}));
    CAPTURE(bot.where());
    REQUIRE(bot.hold(server->center, game::Action::PickLock, 5.0f));
    REQUIRE(bot.walkTo({camera->position.x - 1.3f, 8.0f, camera->position.z}));
    CAPTURE(bot.where());
    REQUIRE(bot.hold(camera->position, game::Action::HackTerminal, camera->hackSeconds));
    CHECK(bot.session.guards().cameras()[camera->camera].disabled());
}

// Not a player: it runs at the guards, the loot and the doors, pressing things as it goes, to
// drive alerts, combat, gadgets and checkpoints for a long time on the shipped level.
TEST_CASE("five long noisy runs in a row, with the guards there, stay sound") {
    const world::Level level = meridian();
    core::Rng rng(20261227u);
    int caught = 0;

    for (std::size_t run = 0; run < 5; ++run) {
        CAPTURE(run);
        game::SessionSettings settings = settingsFor(run % level.entryPoints.size());
        settings.loadout = {game::Gadget::DartPistol, game::Gadget::Coin, game::Gadget::Lockpick,
                            game::Gadget::Grapple};
        if (run % 2 == 0) {
            settings.loadout[3] = game::Gadget::Baton;
            if (settings.entry == 1) {
                settings.loadout[0] = game::Gadget::Grapple; // the ledge needs it
            }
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
