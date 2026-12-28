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
constexpr float stuckShare = 0.25f;   // moving slower than this share of its speed is stuck
constexpr float goalMoved = 0.5f;     // a goal this far from where it was needs a new path
constexpr int sweepTries = 8;

float flatDistance(const glm::vec3& a, const glm::vec3& b) {
    return std::hypot(b.x - a.x, b.z - a.z);
}

// Height counts double, so that a place on another floor is not taken to be near.
float walkingDistance(const glm::vec3& a, const glm::vec3& b) {
    return flatDistance(a, b) + 2.0f * std::abs(b.y - a.y);
}

} // namespace

const char* activityName(GuardActivity activity) {
    switch (activity) {
    case GuardActivity::Walking: return "walking";
    case GuardActivity::OpeningDoor: return "opening a door";
    case GuardActivity::Waiting: return "waiting";
    case GuardActivity::Blocked: return "no way through";
    case GuardActivity::Done: return "done";
    case GuardActivity::Looking: return "looking";
    case GuardActivity::Investigating: return "investigating";
    case GuardActivity::Searching: return "searching";
    case GuardActivity::Chasing: return "chasing";
    case GuardActivity::Attacking: return "attacking";
    case GuardActivity::Held: return "held";
    case GuardActivity::Unconscious: return "unconscious";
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

Guard::Guard(const world::GuardSpawn& spawn, const GuardType& type, const core::Rng& random)
    : spawn_(spawn), type_(type), body_{spawn.position, 0.0f, true},
      warned_(spawn.route.size(), false), random_(random), brain_(type.timers) {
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
            previous_.walkAmount + (walkAmount_ - previous_.walkAmount) * alpha,
            strikeShown_ > 0.0f ? 1.0f - strikeShown_ / type_.animation.strikeSeconds : 0.0f};
}

world::Aabb Guard::bounds() const {
    return {body_.feet - glm::vec3(type_.radius, 0.0f, type_.radius),
            body_.feet + glm::vec3(type_.radius, type_.height, type_.radius)};
}

world::Aabb Guard::shadowBox() const {
    const float half = type_.shadowWidth * 0.5f;
    return {body_.feet - glm::vec3(half, 0.0f, half),
            body_.feet + glm::vec3(half, type_.height, half)};
}

void Guard::sedate(float seconds) {
    if (!out() && !drugged()) {
        drowsyLeft_ = seconds;
    }
}

bool Guard::dose(float sleepSeconds, const glm::vec3& from) {
    if (out() || drugged()) {
        return false;
    }
    if (++doses_ < type_.dartsToSleep) {
        call(from);
        return false;
    }
    sedate(sleepSeconds);
    return true;
}

void Guard::knockOut() {
    condition_ = GuardCondition::Down;
    brain_ = AlertBrain(type_.timers);
    dropPath();
    drowsyLeft_ = 0.0f;
    awareness_ = 0.0f;
    noticed_ = false;
    seesPlayer_ = false;
    attacking_ = false;
    goThere_ = false;
    point_.reset();
    call_.reset();
    callOut_.reset();
    strikeDamage_ = 0.0f;
    strikeShown_ = 0.0f;
    walkAmount_ = 0.0f;
    openedDoors_.clear(); // left as they are
    activity_ = GuardActivity::Walking;
    previous_ = {body_.feet, yaw_, walkPhase_, 0.0f};
}

void Guard::lay(const glm::vec3& position, float yawDegrees) {
    condition_ = GuardCondition::Down;
    body_.feet = position;
    yaw_ = yawDegrees;
    previous_ = {position, yawDegrees, walkPhase_, 0.0f};
}

GuardActivity Guard::activity() const {
    if (condition_ == GuardCondition::Held) {
        return GuardActivity::Held;
    }
    if (out()) {
        return GuardActivity::Unconscious;
    }
    switch (brain_.state()) {
    case AlertState::Suspicious:
        return goThere_ && !noticed_ ? GuardActivity::Investigating : GuardActivity::Looking;
    case AlertState::Searching: return GuardActivity::Searching;
    case AlertState::Alert:
        return attacking_ ? GuardActivity::Attacking : GuardActivity::Chasing;
    case AlertState::Calm:
    case AlertState::Returning: break;
    }
    return activity_;
}

std::optional<glm::vec3> Guard::attention() const {
    const AlertState state = brain_.state();
    if (state == AlertState::Calm || state == AlertState::Returning) {
        return std::nullopt;
    }
    return point_;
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

void Guard::face(const glm::vec3& point, float stepSeconds) {
    const glm::vec3 to = point - body_.feet;
    if (std::hypot(to.x, to.z) > 1e-3f) {
        turnTowards(core::yawOf(to.x, to.z), stepSeconds);
    }
}

void Guard::dropPath() {
    path_.clear();
    next_ = 0;
    stuckSeconds_ = 0.0f;
    noPath_ = false;
}

void Guard::arrive() {
    dropPath();
    waitLeft_ = spawn_.route[target_].waitSeconds;
    activity_ = GuardActivity::Waiting;
    backOnRoute_ = brain_.state() == AlertState::Returning;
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

std::size_t Guard::nearestRoutePoint() const {
    std::size_t nearest = 0;
    for (std::size_t i = 1; i < spawn_.route.size(); ++i) {
        if (walkingDistance(body_.feet, spawn_.route[i].position) <
            walkingDistance(body_.feet, spawn_.route[nearest].position)) {
            nearest = i;
        }
    }
    return nearest;
}

bool Guard::pathTo(const world::World& world, const world::NavGrid& grid,
                   const glm::vec3& goal) {
    // A guard opens what has no lock; a dog only goes through a door that stands open.
    const auto passable = [this, &world](std::size_t door) {
        return type_.dog ? world.doorState(door) == world::DoorState::Open
                         : !world.keyLocked(door);
    };
    auto path = findPath(grid, body_.feet, goal, passable);
    next_ = 0;
    stuckSeconds_ = 0.0f;
    path_.clear();
    if (path) {
        path_ = std::move(*path);
    }
    return !path_.empty();
}

void Guard::plan(world::World& world, const world::NavGrid& grid, core::Logger& log) {
    if (pathTo(world, grid, spawn_.route[target_].position)) {
        activity_ = GuardActivity::Walking;
        return;
    }
    if (!warned_[target_]) {
        log.warn("Guard {}: no way to route point {}", spawn_.id, target_);
        warned_[target_] = true;
    }
    activity_ = GuardActivity::Blocked;
    waitLeft_ = type_.retrySeconds;
}

void Guard::perceive(const world::World& world, const Stimuli& stimuli, float stepSeconds) {
    AlertSignals signals;
    std::optional<glm::vec3> point;
    bool coin = false;
    std::optional<glm::vec3> found; // somebody made out lying there, just now
    // A dog makes nothing of somebody lying there.
    const auto lying = type_.dog ? std::span<const BodyTarget>{} : stimuli.bodies;
    for (const BodyTarget& body : lying) {
        float& made = bodies_[body.guard];
        if (made >= 1.0f) {
            continue; // found already
        }
        const float rate = bodySightRate(world, type_.vision, body_.feet, yaw_, body);
        made = rate > 0.0f
                   ? std::min(1.0f, made + rate * stepSeconds)
                   : std::max(0.0f, made - stepSeconds / type_.vision.forgetSeconds);
        if (made >= 1.0f) {
            signals.foundBody = true;
            found = body.position;
        }
    }

    for (const world::NoiseEvent& noise : stimuli.noises) {
        if (!hears(world, stimuli.sound, noise, body_.feet, type_.vision.eyeHeight,
                   type_.hearingSensitivity)) {
            continue;
        }
        if (noise.source == world::NoiseSource::Coin) {
            if (brain_.state() == AlertState::Alert) {
                continue; // too busy to fall for it
            }
            signals.distraction = true;
            coin = true;
        } else {
            signals.heard = true;
            coin = type_.dog; // a dog goes to see what it hears
        }
        point = noise.position; // the latest thing heard wins
    }
    if (call_) {
        signals.called = true;
        point = *call_;
        coin = false;
        call_.reset();
    }

    Sight sight;
    if (stimuli.player != nullptr) {
        sight = sightOf(world, type_.vision, body_.feet, yaw_, *stimuli.player);
    }
    if (sight.rate > 0.0f) {
        awareness_ = std::min(1.0f, awareness_ + sight.rate * stepSeconds);
    } else {
        awareness_ = std::max(0.0f, awareness_ - stepSeconds / type_.vision.forgetSeconds);
    }
    signals.awareness = awareness_;
    signals.seen = sight.rate > 0.0f;
    signals.noticed = signals.seen && awareness_ >= type_.vision.noticeAt;
    signals.detected = signals.seen && awareness_ >= 1.0f;
    noticed_ = signals.noticed;
    // A body is worth more than any noise.
    if (found) {
        point = found;
        coin = false;
    }
    // What is seen outweighs what was heard. An alerted guard needs only a glimpse.
    if (signals.noticed || (signals.seen && brain_.state() == AlertState::Alert)) {
        point = stimuli.player->feet;
        coin = false;
    }

    signals.travelling = brain_.state() == AlertState::Suspicious ? goThere_ && !noticed_
                                                                  : !searched_;
    signals.backOnRoute = backOnRoute_;
    signals.noWayBack = noWayBack_;

    const AlertState before = brain_.state();
    const bool changed = brain_.update(signals, stepSeconds);
    seesPlayer_ = brain_.state() == AlertState::Alert && signals.seen;

    if (point) {
        point_ = point;
        goThere_ = coin;
        // A search or a chase makes for the new place.
        if (brain_.state() == AlertState::Searching || brain_.state() == AlertState::Alert) {
            goal_ = *point;
            atGoal_ = false;
            searched_ = false;
        }
    }
    if (changed) {
        entered(before);
    }
}

void Guard::entered(AlertState from) {
    attacking_ = false;
    attackSeconds_ = 0.0f;
    backOnRoute_ = false;
    noWayBack_ = false;
    switch (brain_.state()) {
    case AlertState::Suspicious: break;
    case AlertState::Searching:
    case AlertState::Alert:
        dropPath();
        leftRoute_ = true;
        goal_ = point_.value_or(body_.feet);
        atGoal_ = false;
        searched_ = false;
        callLeft_ = 0.0f; // call at once
        break;
    case AlertState::Returning:
        dropPath();
        leftRoute_ = false;
        target_ = nearestRoutePoint();
        activity_ = GuardActivity::Walking;
        point_.reset();
        break;
    case AlertState::Calm:
        if (from == AlertState::Suspicious && leftRoute_) {
            // Back to the route point it was heading for, from wherever it is now.
            dropPath();
            activity_ = GuardActivity::Walking;
        }
        leftRoute_ = false;
        goThere_ = false;
        point_.reset();
        break;
    }
}

glm::vec2 Guard::stepAlongPath(float speed, float stepSeconds) {
    speed_ = speed;
    const glm::vec3 to = path_[next_] - body_.feet;
    const float distance = std::hypot(to.x, to.z);
    const float wanted = distance > 1e-4f ? core::yawOf(to.x, to.z) : yaw_;
    turnTowards(wanted, stepSeconds);
    if (std::abs(core::yawDifference(yaw_, wanted)) > type_.walkWithinDegrees ||
        distance <= 1e-4f) {
        return glm::vec2(0.0f);
    }
    // Straight at the point whatever the facing, so the path is kept to.
    return glm::vec2(to.x, to.z) / distance * std::min(distance, speed * stepSeconds);
}

Guard::Travel Guard::travelTo(world::World& world, const world::NavGrid& grid,
                              const glm::vec3& goal, float speed, float stepSeconds,
                              glm::vec2& move) {
    repathLeft_ = std::max(0.0f, repathLeft_ - stepSeconds);
    const bool moved = walkingDistance(goal, plannedFor_) > goalMoved;
    if (noPath_ && !moved && repathLeft_ > 0.0f) {
        return Travel::NoWay; // looked a moment ago: not again every tick
    }
    if (path_.empty() || (moved && repathLeft_ <= 0.0f)) {
        const float stuck = stuckSeconds_;
        plannedFor_ = goal;
        repathLeft_ = type_.repathSeconds;
        noPath_ = !pathTo(world, grid, goal);
        if (noPath_) {
            return Travel::NoWay;
        }
        stuckSeconds_ = stuck; // a moving goal does not hide being stuck
    }
    if (next_ >= path_.size()) {
        return Travel::Arrived;
    }
    if (handleDoorAhead(world, stepSeconds)) {
        return Travel::Door;
    }
    move = stepAlongPath(speed, stepSeconds);
    return Travel::Moving;
}

bool Guard::investigate(world::World& world, const world::NavGrid& grid, float stepSeconds,
                        glm::vec2& move) {
    if (goThere_ && !noticed_) {
        if (!leftRoute_ || walkingDistance(*point_, plannedFor_) > goalMoved) {
            dropPath(); // the patrol path leads somewhere else
            leftRoute_ = true;
        }
        const Travel travel =
            travelTo(world, grid, *point_, type_.walkSpeed, stepSeconds, move);
        if (travel == Travel::Moving) {
            return true;
        }
        if (travel != Travel::Door) {
            goThere_ = false; // there, or no way there: look from here
        }
        return false;
    }
    if (point_) {
        face(*point_, stepSeconds);
    }
    return false;
}

void Guard::startLooking() {
    atGoal_ = true;
    searched_ = true;
    dropPath();
    lookLeft_ = type_.search.lookSeconds;
    lookYaw_ = yaw_;
}

void Guard::lookAround(const world::World& world, const world::NavGrid& grid,
                       float stepSeconds) {
    lookLeft_ -= stepSeconds;
    if (lookLeft_ > 0.0f) {
        const float side = lookLeft_ > type_.search.lookSeconds * 0.5f ? 1.0f : -1.0f;
        turnTowards(lookYaw_ + side * type_.search.lookDegrees, stepSeconds);
        return;
    }
    // Then on to another spot near where the player was last known to be.
    const glm::vec3 centre = point_.value_or(body_.feet);
    for (int i = 0; i < sweepTries; ++i) {
        const float yaw = random_.nextFloat() * 360.0f;
        const float nearest = std::min(type_.search.nearest, type_.search.radius);
        const float metres =
            nearest + random_.nextFloat() * (type_.search.radius - nearest);
        glm::vec3 spot = centre + core::heading(yaw) * metres;
        const auto floor = grid.standAt(spot.x, spot.z, centre.y);
        if (!floor) {
            continue;
        }
        spot.y = *floor;
        if (!pathTo(world, grid, spot)) {
            continue;
        }
        // Not one that is only near through a wall: the walk there would lead away.
        float length = 0.0f;
        glm::vec3 from = body_.feet;
        for (const glm::vec3& point : path_) {
            length += flatDistance(from, point);
            from = point;
        }
        if (length <= type_.search.radius * 2.0f) {
            goal_ = spot;
            plannedFor_ = spot;
            atGoal_ = false;
            return;
        }
        dropPath();
    }
    startLooking(); // nowhere to go: look the other way
    lookYaw_ += 180.0f;
}

bool Guard::search(world::World& world, const world::NavGrid& grid, float speed,
                   float stepSeconds, glm::vec2& move) {
    if (atGoal_) {
        lookAround(world, grid, stepSeconds);
        return false;
    }
    const Travel travel = travelTo(world, grid, goal_, speed, stepSeconds, move);
    if (travel == Travel::Arrived || travel == Travel::NoWay) {
        startLooking();
    }
    return travel == Travel::Moving;
}

bool Guard::chase(world::World& world, const world::NavGrid& grid, const glm::vec3& player,
                  float stepSeconds, glm::vec2& move) {
    const float distance = flatDistance(body_.feet, player);
    const bool level = std::abs(player.y - body_.feet.y) < type_.height * 0.5f;
    const glm::vec3 to = player - body_.feet;
    const bool facing =
        std::abs(core::yawDifference(yaw_, core::yawOf(to.x, to.z))) <=
        type_.melee.arcDegrees * 0.5f;

    attacking_ = level && distance <= type_.melee.reach;
    if (attacking_ && facing) {
        attackSeconds_ += stepSeconds;
        if (attackSeconds_ >= type_.melee.windupSeconds) {
            strikeDamage_ = type_.melee.damage;
            attackSeconds_ = type_.melee.windupSeconds - type_.melee.repeatSeconds;
        }
    } else if (!attacking_) {
        attackSeconds_ = 0.0f;
    }
    if (level && distance <= type_.melee.standDistance) {
        dropPath();
        face(player, stepSeconds);
        return false;
    }
    const Travel travel = travelTo(world, grid, player, type_.chaseSpeed, stepSeconds, move);
    if (travel == Travel::Arrived || travel == Travel::NoWay) {
        face(player, stepSeconds); // as near as it can get
    }
    return travel == Travel::Moving;
}

void Guard::giveUpOnGoal() {
    dropPath();
    switch (brain_.state()) {
    case AlertState::Suspicious: goThere_ = false; break;
    case AlertState::Searching: startLooking(); break;
    case AlertState::Alert:
        if (!seesPlayer_) {
            startLooking();
        }
        break;
    case AlertState::Calm:
    case AlertState::Returning: break; // plan again
    }
}

bool Guard::act(world::World& world, const world::NavGrid& grid, const Stimuli& stimuli,
                float stepSeconds, core::Logger& log, glm::vec2& move) {
    switch (brain_.state()) {
    case AlertState::Calm:
        return followRoute(world, grid, stepSeconds, log, move);
    case AlertState::Returning: {
        const bool following = followRoute(world, grid, stepSeconds, log, move);
        noWayBack_ = activity_ == GuardActivity::Blocked || activity_ == GuardActivity::Done;
        return following;
    }
    case AlertState::Suspicious:
        return investigate(world, grid, stepSeconds, move);
    case AlertState::Searching:
        return search(world, grid, type_.searchSpeed, stepSeconds, move);
    case AlertState::Alert:
        if (seesPlayer_) {
            atGoal_ = false;
            return chase(world, grid, stimuli.player->feet, stepSeconds, move);
        }
        attacking_ = false;
        attackSeconds_ = 0.0f;
        return search(world, grid, type_.chaseSpeed, stepSeconds, move);
    }
    return false;
}

bool Guard::followRoute(world::World& world, const world::NavGrid& grid, float stepSeconds,
                        core::Logger& log, glm::vec2& move) {
    switch (activity_) {
    case GuardActivity::Done:
    case GuardActivity::Looking: // the rest are never patrol activities
    case GuardActivity::Investigating:
    case GuardActivity::Searching:
    case GuardActivity::Chasing:
    case GuardActivity::Attacking:
        return false;
    case GuardActivity::Waiting:
        if (const auto look = spawn_.route[target_].lookDegrees) {
            turnTowards(*look, stepSeconds);
        }
        waitLeft_ -= stepSeconds;
        if (waitLeft_ <= 0.0f) {
            nextPoint();
        }
        return false;
    case GuardActivity::Blocked:
        waitLeft_ -= stepSeconds;
        if (waitLeft_ <= 0.0f) {
            nextPoint(); // try the rest of the route
        }
        return false;
    case GuardActivity::Walking:
    case GuardActivity::OpeningDoor:
        break;
    }
    activity_ = GuardActivity::Walking;
    if (next_ >= path_.size()) {
        plan(world, grid, log);
    }
    if (activity_ != GuardActivity::Walking) {
        return false;
    }
    if (handleDoorAhead(world, stepSeconds)) {
        activity_ = GuardActivity::OpeningDoor;
        return false;
    }
    move = stepAlongPath(type_.walkSpeed, stepSeconds);
    return true;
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
                const bool shut = type_.dog && world.doorState(door) != world::DoorState::Opening;
                if (shut || (!type_.dog && world.keyLocked(door))) {
                    path_.clear(); // find another way
                    return true;
                }
                if (!type_.dog && world.doorState(door) != world::DoorState::Opening) {
                    world.useDoor(door, true); // guards have keys for a lockdown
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
        world.useDoor(door, true);
        return true;
    });
}

void Guard::update(world::World& world, const world::NavGrid& grid,
                   std::span<const world::Aabb> blockers, const Stimuli& stimuli, float gravity,
                   float stepSeconds, core::Logger& log) {
    previous_ = {body_.feet, yaw_, walkPhase_, walkAmount_};
    const glm::vec3 before = body_.feet;
    callOut_.reset();
    strikeDamage_ = 0.0f;
    speed_ = 0.0f;
    stepped_ = false;
    moved_ = false;
    strikeShown_ = std::max(0.0f, strikeShown_ - stepSeconds);
    if (condition_ != GuardCondition::Awake) {
        seesPlayer_ = false;
        walkAmount_ = std::max(0.0f, walkAmount_ - stepSeconds / type_.animation.blendSeconds);
        return;
    }
    if (drowsyLeft_ > 0.0f) {
        drowsyLeft_ -= stepSeconds;
        if (drowsyLeft_ <= 0.0f) {
            knockOut();
            return;
        }
    }
    perceive(world, stimuli, stepSeconds);

    if (seesPlayer_) {
        callLeft_ -= stepSeconds;
        if (callLeft_ <= 0.0f) {
            callOut_ = stimuli.player->feet;
            callLeft_ = type_.callRepeatSeconds;
        }
    }

    glm::vec2 move{0.0f};
    const bool following = act(world, grid, stimuli, stepSeconds, log, move);
    const bool walking = move != glm::vec2(0.0f);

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
    moved_ = travelled > 1e-4f;
    // Arrival is checked even without a step: a path can lead to where the guard stands.
    if (following && next_ < path_.size() &&
        flatDistance(body_.feet, path_[next_]) <= arrived) {
        stuckSeconds_ = 0.0f;
        // At the end of a patrol path the guard is at its route point. Other paths stay,
        // so that travelTo knows it has arrived.
        const bool patrol = brain_.state() == AlertState::Calm ||
                            brain_.state() == AlertState::Returning;
        if (++next_ >= path_.size() && patrol) {
            arrive();
        }
    } else if (walking) {
        if (travelled < speed_ * stepSeconds * stuckShare &&
            flatDistance(before, path_[next_]) > speed_ * stepSeconds) {
            // Something is in the way: wait, then look for the way again.
            stuckSeconds_ += stepSeconds;
            if (stuckSeconds_ >= type_.retrySeconds) {
                giveUpOnGoal();
            }
        } else {
            stuckSeconds_ = 0.0f;
        }
    }
    closeDoorsBehind(world);

    if (strikeDamage_ > 0.0f) {
        strikeShown_ = type_.animation.strikeSeconds;
    }

    const float phase = walkPhase_;
    walkPhase_ += travelled / type_.animation.strideMetres * glm::two_pi<float>();
    // Two steps to a cycle.
    stepped_ = std::floor(walkPhase_ / glm::pi<float>()) > std::floor(phase / glm::pi<float>());
    if (walkPhase_ > glm::two_pi<float>()) { // wrapped together, so drawing stays smooth
        walkPhase_ -= glm::two_pi<float>();
        previous_.walkPhase -= glm::two_pi<float>();
    }
    const float target = travelled > 1e-4f ? 1.0f : 0.0f;
    const float change = stepSeconds / type_.animation.blendSeconds;
    walkAmount_ += std::clamp(target - walkAmount_, -change, change);
}

void Guard::nudge(const world::World& world, const glm::vec2& move, float gravity,
                  float stepSeconds) {
    if (condition_ == GuardCondition::Awake && body_.onGround) {
        world::moveBody(body_, {type_.radius, type_.height, type_.stepHeight}, move, gravity,
                        stepSeconds, world.solids());
    }
}

void Guard::skipTakenPoint(const glm::vec3& taken) {
    const bool patrol =
        brain_.state() == AlertState::Calm || brain_.state() == AlertState::Returning;
    if (!patrol || activity_ != GuardActivity::Walking || next_ + 1 != path_.size()) {
        return;
    }
    if (walkingDistance(path_.back(), taken) < type_.radius * 1.5f &&
        walkingDistance(body_.feet, path_.back()) < type_.radius * 3.0f) {
        arrive();
    }
}

} // namespace ns::ai
