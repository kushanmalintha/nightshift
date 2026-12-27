#include "ai/guard.h"

#include "ai/pathfinding.h"
#include "core/angles.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace ns::ai {
namespace {

constexpr float arrived = 0.05f;      // metres from a point that count as there
constexpr float lookAhead = 0.1f;     // spacing of the samples that look for doors
constexpr float closeMargin = 0.3f;   // beyond reach, so a door is not reopened at once
constexpr float stuckShare = 0.25f;   // moving slower than this share of walking speed is stuck

float flatDistance(const glm::vec3& a, const glm::vec3& b) {
    return std::hypot(b.x - a.x, b.z - a.z);
}

} // namespace

const char* activityName(GuardActivity activity) {
    switch (activity) {
    case GuardActivity::Walking: return "walking";
    case GuardActivity::OpeningDoor: return "opening a door";
    case GuardActivity::Waiting: return "waiting";
    case GuardActivity::Blocked: return "no way through";
    case GuardActivity::Done: return "done";
    }
    return "";
}

world::Light flashlightAt(const FlashlightSettings& settings, const std::string& id,
                          const glm::vec3& feet, float yawDegrees) {
    const glm::vec3 forward = core::heading(yawDegrees);
    const glm::vec3 right = core::heading(yawDegrees + 90.0f);
    const float pitch = glm::radians(settings.pitchDownDegrees);

    world::Light light;
    light.id = id;
    light.type = world::LightType::Spot;
    light.position = feet + glm::vec3(0.0f, settings.up, 0.0f) + forward * settings.forward +
                     right * settings.right;
    light.direction = forward * std::cos(pitch) - glm::vec3(0.0f, std::sin(pitch), 0.0f);
    light.color = settings.color;
    light.intensity = settings.intensity;
    light.range = settings.range;
    light.coneDegrees = settings.coneDegrees;
    return light;
}

Guard::Guard(const world::GuardSpawn& spawn, const GuardType& type)
    : spawn_(spawn), type_(type), body_{spawn.position, 0.0f, true},
      warned_(spawn.route.size(), false) {
    // Face the way the route says, or towards where it leads.
    const world::Waypoint& first = spawn_.route.front();
    if (first.lookDegrees) {
        yaw_ = *first.lookDegrees;
    } else {
        const glm::vec3 to = first.position - spawn_.position;
        yaw_ = core::yawOf(to.x, to.z);
    }
    previous_ = {body_.feet, yaw_, 0.0f, 0.0f};
}

std::span<const glm::vec3> Guard::path() const {
    return std::span<const glm::vec3>(path_).subspan(std::min(next_, path_.size()));
}

GuardPose Guard::pose(float alpha) const {
    // previous + change * alpha, not glm::mix: a guard standing still must give exactly the
    // same pose every frame, or the shadow maps around it are redrawn for nothing.
    return {previous_.feet + (body_.feet - previous_.feet) * alpha,
            previous_.yawDegrees + core::yawDifference(previous_.yawDegrees, yaw_) * alpha,
            previous_.walkPhase + (walkPhase_ - previous_.walkPhase) * alpha,
            previous_.walkAmount + (walkAmount_ - previous_.walkAmount) * alpha};
}

world::Aabb Guard::bounds() const {
    return {body_.feet - glm::vec3(type_.radius, 0.0f, type_.radius),
            body_.feet + glm::vec3(type_.radius, type_.height, type_.radius)};
}

world::Light Guard::flashlight(float alpha) const {
    const GuardPose now = pose(alpha);
    return flashlightAt(type_.flashlight, "torch_" + spawn_.id, now.feet, now.yawDegrees);
}

void Guard::turnTowards(float yawDegrees, float stepSeconds) {
    const float most = type_.turnDegreesPerSecond * stepSeconds;
    yaw_ += std::clamp(core::yawDifference(yaw_, yawDegrees), -most, most);
    yaw_ = std::fmod(yaw_, 360.0f);
}

void Guard::arrive() {
    path_.clear();
    next_ = 0;
    waitLeft_ = spawn_.route[target_].waitSeconds;
    activity_ = GuardActivity::Waiting;
}

void Guard::nextPoint() {
    const std::size_t count = spawn_.route.size();
    path_.clear();
    next_ = 0;
    activity_ = GuardActivity::Walking;
    if (count == 1) {
        activity_ = spawn_.loop == world::RouteLoop::Once ? GuardActivity::Done
                                                          : GuardActivity::Walking;
        return;
    }
    switch (spawn_.loop) {
    case world::RouteLoop::Loop:
        target_ = (target_ + 1) % count;
        break;
    case world::RouteLoop::PingPong:
        if ((direction_ > 0 && target_ + 1 == count) || (direction_ < 0 && target_ == 0)) {
            direction_ = -direction_;
        }
        target_ = static_cast<std::size_t>(static_cast<int>(target_) + direction_);
        break;
    case world::RouteLoop::Once:
        if (target_ + 1 == count) {
            activity_ = GuardActivity::Done;
        } else {
            ++target_;
        }
        break;
    }
}

void Guard::plan(world::World& world, const world::NavGrid& grid, core::Logger& log) {
    const auto unlocked = [&world](std::size_t door) { return !world.door(door).locked; };
    auto path = findPath(grid, body_.feet, spawn_.route[target_].position, unlocked);
    next_ = 0;
    stuckSeconds_ = 0.0f;
    if (path) {
        path_ = std::move(*path);
        activity_ = GuardActivity::Walking;
        return;
    }
    if (!warned_[target_]) {
        log.warn("Guard {}: no way to route point {}", spawn_.id, target_);
        warned_[target_] = true;
    }
    path_.clear();
    activity_ = GuardActivity::Blocked;
    waitLeft_ = type_.retrySeconds;
}

bool Guard::handleDoorAhead(world::World& world, float stepSeconds) {
    // Walk along the path for as far as the guard can reach, looking for a doorway.
    glm::vec3 from = body_.feet;
    float left = type_.doorReach;
    for (std::size_t i = next_; i < path_.size() && left > 0.0f; ++i) {
        const float length = flatDistance(from, path_[i]);
        const float walked = std::min(length, left);
        const int samples = std::max(1, static_cast<int>(std::ceil(walked / lookAhead)));
        for (int s = 1; s <= samples; ++s) {
            const float share =
                length > 0.0f
                    ? walked / length * static_cast<float>(s) / static_cast<float>(samples)
                    : 0.0f;
            const world::Capsule there{glm::mix(from, path_[i], share), type_.radius,
                                       type_.height};
            for (std::size_t door = 0; door < world.doorCount(); ++door) {
                if (world.doorState(door) == world::DoorState::Open ||
                    !world::overlaps(there, world.doorway(door))) {
                    continue;
                }
                if (world.door(door).locked) {
                    path_.clear(); // find another way
                    return true;
                }
                if (world.doorState(door) != world::DoorState::Opening) {
                    world.useDoor(door);
                    if (std::find(openedDoors_.begin(), openedDoors_.end(), door) ==
                        openedDoors_.end()) {
                        openedDoors_.push_back(door);
                    }
                }
                const glm::vec3 to = world.doorway(door).min + world.doorway(door).max;
                turnTowards(core::yawOf(to.x * 0.5f - body_.feet.x, to.z * 0.5f - body_.feet.z),
                            stepSeconds);
                return true;
            }
        }
        left -= length;
        from = path_[i];
    }
    return false;
}

void Guard::closeDoorsBehind(world::World& world) {
    const float clear = type_.doorReach + type_.radius + closeMargin;
    std::erase_if(openedDoors_, [&](std::size_t door) {
        if (world.doorState(door) != world::DoorState::Open) {
            return world.doorState(door) != world::DoorState::Opening;
        }
        if (world::footprintDistance(world.doorway(door), body_.feet.x, body_.feet.z) <= clear) {
            return false;
        }
        world.useDoor(door);
        return true;
    });
}

void Guard::update(world::World& world, const world::NavGrid& grid,
                   std::span<const world::Aabb> blockers, float gravity, float stepSeconds,
                   core::Logger& log) {
    previous_ = {body_.feet, yaw_, walkPhase_, walkAmount_};
    const glm::vec3 before = body_.feet;
    glm::vec2 move{0.0f};
    bool walking = false;

    switch (activity_) {
    case GuardActivity::Done:
        break;
    case GuardActivity::Waiting:
        if (const auto look = spawn_.route[target_].lookDegrees) {
            turnTowards(*look, stepSeconds);
        }
        waitLeft_ -= stepSeconds;
        if (waitLeft_ <= 0.0f) {
            nextPoint();
        }
        break;
    case GuardActivity::Blocked:
        waitLeft_ -= stepSeconds;
        if (waitLeft_ <= 0.0f) {
            nextPoint(); // try the rest of the route
        }
        break;
    case GuardActivity::Walking:
    case GuardActivity::OpeningDoor:
        activity_ = GuardActivity::Walking;
        if (next_ >= path_.size()) {
            plan(world, grid, log);
        }
        if (activity_ != GuardActivity::Walking) {
            break;
        }
        if (handleDoorAhead(world, stepSeconds)) {
            activity_ = GuardActivity::OpeningDoor;
            break;
        }
        {
            const glm::vec3 to = path_[next_] - body_.feet;
            const float distance = std::hypot(to.x, to.z);
            const float wanted = distance > 1e-4f ? core::yawOf(to.x, to.z) : yaw_;
            turnTowards(wanted, stepSeconds);
            if (std::abs(core::yawDifference(yaw_, wanted)) <= type_.walkWithinDegrees &&
                distance > 1e-4f) {
                // Straight at the point whatever the facing, so the path is kept to.
                const float length = std::min(distance, type_.walkSpeed * stepSeconds);
                move = glm::vec2(to.x, to.z) / distance * length;
                walking = true;
            }
        }
        break;
    }

    // Solids are copied only when there is a body to add to them.
    const world::BodyShape shape{type_.radius, type_.height, type_.stepHeight};
    if (blockers.empty()) {
        world::moveBody(body_, shape, move, gravity, stepSeconds, world.solids());
    } else {
        std::vector<world::Aabb> solids(world.solids().begin(), world.solids().end());
        solids.insert(solids.end(), blockers.begin(), blockers.end());
        world::moveBody(body_, shape, move, gravity, stepSeconds, solids);
    }

    const float travelled = flatDistance(before, body_.feet);
    // Arrival is checked even without a step: a path can lead to where the guard stands.
    if (activity_ == GuardActivity::Walking && next_ < path_.size() &&
        flatDistance(body_.feet, path_[next_]) <= arrived) {
        stuckSeconds_ = 0.0f;
        if (++next_ >= path_.size()) {
            arrive();
        }
    } else if (walking) {
        if (travelled < type_.walkSpeed * stepSeconds * stuckShare &&
                   flatDistance(before, path_[next_]) > type_.walkSpeed * stepSeconds) {
            // Something is in the way: wait, then look for the way again.
            stuckSeconds_ += stepSeconds;
            if (stuckSeconds_ >= type_.retrySeconds) {
                path_.clear();
            }
        } else {
            stuckSeconds_ = 0.0f;
        }
    }
    closeDoorsBehind(world);

    walkPhase_ += travelled / type_.animation.strideMetres * glm::two_pi<float>();
    if (walkPhase_ > glm::two_pi<float>()) { // wrapped together, so drawing stays smooth
        walkPhase_ -= glm::two_pi<float>();
        previous_.walkPhase -= glm::two_pi<float>();
    }
    const float target = travelled > 1e-4f ? 1.0f : 0.0f;
    const float change = stepSeconds / type_.animation.blendSeconds;
    walkAmount_ += std::clamp(target - walkAmount_, -change, change);
}

} // namespace ns::ai
