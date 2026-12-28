#pragma once

// A stand-in for a person playing a mission, for tests of the shipped levels.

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
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace ns::test {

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
            game::PlayerInput still;
            still.crouch = crouch;
            session.tick({still, false, true, false, std::nullopt}, tick);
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

    // Chooses a gadget and uses it once.
    void fire(game::Gadget gadget) {
        session.tick({game::PlayerInput{}, false, false, false, gadget}, tick);
        session.tick({game::PlayerInput{}, false, false, true, std::nullopt}, tick);
    }

    std::string where() const {
        const glm::vec3 feet = session.player().feet();
        return std::to_string(feet.x) + ", " + std::to_string(feet.y) + ", " +
               std::to_string(feet.z);
    }

private:
    void step(game::PlayerInput input, bool use = false) {
        input.crouch = crouch;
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
    bool crouch = false; // goes about crouched: slower, and quieter

private:
    game::CameraSettings camera_;
    std::unique_ptr<world::NavGrid> grid_;
};

template <class T> std::size_t indexOf(const std::vector<T>& list, const std::string& id) {
    const auto found = std::find_if(list.begin(), list.end(),
                                    [&id](const T& each) { return each.id == id; });
    REQUIRE(found != list.end());
    return static_cast<std::size_t>(found - list.begin());
}

// Gets a locked door open the way the player would: with its card, else by picking it.
inline void unlock(Bot& bot, const world::Level& level, const std::string& id) {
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

inline void go(Bot& bot, const glm::vec3& to) {
    const bool there = bot.walkTo(to);
    CAPTURE(bot.where());
    CAPTURE(to.x);
    CAPTURE(to.z);
    REQUIRE(there);
}

// Waits for a blinking gate to go dark, then goes through it.
inline void crossWhenOff(Bot& bot, const world::Level& level, const std::string& id,
                  const glm::vec3& to) {
    const std::size_t laser = indexOf(level.lasers, id);
    const auto on = [&] { return bot.session.security().laserOn(laser, bot.session.world()); };
    const auto wait = [&bot] {
        game::PlayerInput still;
        still.crouch = true;
        bot.session.tick({still, false, false, false, std::nullopt}, tick);
    };
    // Long enough to sit out a jam as well.
    for (int i = 0; i < 1200 && !on(); ++i) {
        wait();
    }
    for (int i = 0; i < 600 && on(); ++i) {
        wait();
    }
    go(bot, to);
    CAPTURE(id);
    CAPTURE(bot.where());
    REQUIRE_FALSE(bot.session.security().ringing());
}

// Two minutes of play and more by someone who runs about, presses everything and starts again
// when caught. Nothing may break. Says how often the guards caught them.
inline int noisyRun(const world::Level& level, const game::SessionSettings& settings,
                    core::Rng& rng) {
    Bot bot(level, settings);
    int caught = 0;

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
    return caught;
}

} // namespace ns::test
