#pragma once

#include "ai/alert.h"
#include "ai/guard_config.h"
#include "ai/senses.h"
#include "core/log.h"
#include "core/rng.h"
#include "world/nav_grid.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace ns::ai {

// Where a guard is and how it stands, at one moment.
struct GuardPose {
    glm::vec3 feet{};
    float yawDegrees = 0.0f;
    float walkPhase = 0.0f;  // radians round the walk cycle
    float walkAmount = 0.0f; // 0 standing, 1 walking
    float strike = 0.0f;     // through a blow, 0 to 1 (0 when not striking)

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(feet, yawDegrees, walkPhase, walkAmount, strike);
    }
};

// What has been done to a guard.
enum class GuardCondition {
    Awake,
    Held,    // being taken down: does nothing
    Down,    // unconscious on the floor
    Carried, // by the player
    Hidden,  // in a locker
};

enum class GuardActivity {
    Walking,
    OpeningDoor,
    Waiting, // at a route point
    Blocked, // no way to the next point
    Done,    // a route that runs once has ended
    Looking,       // stopped, facing something noticed
    Investigating, // walking over to a distraction
    Searching,     // walking to where the player was, and looking round
    Chasing,       // after the player
    Attacking,     // close enough to strike
    Held,
    Unconscious,
};

const char* activityName(GuardActivity activity);

// The light of a flashlight held by a guard standing like this.
world::Light flashlightAt(const FlashlightSettings& settings, const std::string& id,
                          const glm::vec3& feet, float yawDegrees);

// One guard: walks a patrol route, sees and hears, and acts on it according to its alert
// state (GDD section 8).
class Guard {
public:
    // random picks the places a search looks at.
    Guard(const world::GuardSpawn& spawn, const GuardType& type,
          const core::Rng& random = core::Rng(1));

    // One fixed tick. blockers are bodies the guard cannot walk through.
    void update(world::World& world, const world::NavGrid& grid,
                std::span<const world::Aabb> blockers, const Stimuli& stimuli, float gravity,
                float stepSeconds, core::Logger& log);

    const std::string& id() const { return spawn_.id; }
    const GuardType& type() const { return type_; }
    bool dog() const { return type_.dog; }
    const world::GuardSpawn& spawn() const { return spawn_; }
    GuardActivity activity() const;
    AlertState state() const { return brain_.state(); }
    GuardCondition condition() const { return condition_; }
    // On the floor or somewhere else, and no part of things any more.
    bool out() const {
        return condition_ != GuardCondition::Awake && condition_ != GuardCondition::Held;
    }
    bool drugged() const { return drowsyLeft_ > 0.0f; }

    // A takedown has begun.
    void hold() { condition_ = GuardCondition::Held; }
    // Unconscious after this long.
    void sedate(float seconds);
    // A dart, or a breath of sleep gas. True if that was the last one it takes: it drops after
    // sleepSeconds. If it takes more, it stays up and goes to search `from`, where this one
    // came from.
    bool dose(float sleepSeconds, const glm::vec3& from);
    int doses() const { return doses_; }
    // True the first time for each gas cloud: one cloud is one dose.
    bool inhale(unsigned cloud) { return inhaled_.insert(cloud).second; }
    void knockOut();
    void carry() { condition_ = GuardCondition::Carried; }
    // Puts an unconscious guard down, its middle at position.
    void lay(const glm::vec3& position, float yawDegrees);
    void hide() { condition_ = GuardCondition::Hidden; }
    // Forgets having seen that body, so that it can be found again where it is next left.
    void forgetBody(std::size_t guard) { bodies_.erase(guard); }
    bool knowsBody(std::size_t guard) const {
        const auto found = bodies_.find(guard);
        return found != bodies_.end() && found->second >= 1.0f;
    }
    // Whether a foot came down during the last tick.
    bool stepped() const { return stepped_; }

    // Whether the guard walked anywhere during the last tick.
    bool moving() const { return moved_; }
    float yawDegrees() const { return yaw_; }
    // Pushed or stepped aside by another guard, as far as the walls allow.
    void nudge(const world::World& world, const glm::vec2& move, float gravity,
               float stepSeconds);
    // A patrol whose next stop somebody else is standing on counts it as reached.
    void skipTakenPoint(const glm::vec3& taken);

    // Another guard says the player is there. Acted on at the next update.
    void call(const glm::vec3& point) { call_ = point; }
    // Somebody has called it and it has not yet acted on that.
    bool called() const { return call_.has_value(); }
    // Alerted, with the player in view this tick.
    bool seesPlayer() const { return seesPlayer_; }
    // Where this guard is telling the others the player is, this tick.
    std::optional<glm::vec3> callOut() const { return callOut_; }
    // What its blows did to the player this tick.
    float strikeDamage() const { return strikeDamage_; }
    // How sure the guard is that it has seen the player: 0 nothing, 1 detected.
    float awareness() const { return awareness_; }
    // Where the thing it is attending to is, if there is one.
    std::optional<glm::vec3> attention() const;
    std::size_t routeIndex() const { return target_; } // the point being walked to or waited at
    // The points still to walk to, on the way to that one.
    std::span<const glm::vec3> path() const;

    // alpha runs from the previous tick (0) to the current one (1).
    GuardPose pose(float alpha = 1.0f) const;
    // Where it stands, or for an unconscious guard the middle of where it lies.
    world::Capsule capsule() const { return {body_.feet, type_.radius, type_.height}; }
    world::Aabb bounds() const;
    // The narrower box that blocks light.
    world::Aabb shadowBox() const;
    world::Light flashlight(float alpha = 1.0f) const;

    // Everything that changes as it plays: all but who it is and what kind.
    template <typename Archive>
    void serialize(Archive& archive) {
        archive(body_, previous_, condition_, drowsyLeft_, doses_, inhaled_, strikeShown_,
                stepped_, moved_, bodies_, yaw_, walkPhase_, walkAmount_, activity_, target_,
                direction_, path_, next_, waitLeft_, stuckSeconds_, speed_, warned_,
                openedDoors_, random_, brain_, awareness_, noticed_, seesPlayer_, point_,
                goThere_, leftRoute_, backOnRoute_, noWayBack_, goal_, plannedFor_, atGoal_,
                searched_, lookLeft_, lookYaw_, repathLeft_, noPath_, call_, callOut_, callLeft_,
                attackSeconds_, attacking_, strikeDamage_);
        archive.require(target_ < std::max<std::size_t>(spawn_.route.size(), 1) &&
                            next_ <= path_.size(),
                        "a guard off its route");
    }

private:
    // How a walk towards a goal is getting on.
    enum class Travel { Moving, Door, Arrived, NoWay };

    void perceive(const world::World& world, const Stimuli& stimuli, float stepSeconds);
    void entered(AlertState from);
    // Each sets move and returns true if the guard is following its path this tick.
    bool act(world::World& world, const world::NavGrid& grid, const Stimuli& stimuli,
             float stepSeconds, core::Logger& log, glm::vec2& move);
    bool followRoute(world::World& world, const world::NavGrid& grid, float stepSeconds,
                     core::Logger& log, glm::vec2& move);
    bool investigate(world::World& world, const world::NavGrid& grid, float stepSeconds,
                     glm::vec2& move);
    bool search(world::World& world, const world::NavGrid& grid, float speed, float stepSeconds,
                glm::vec2& move);
    bool chase(world::World& world, const world::NavGrid& grid, const glm::vec3& player,
               float stepSeconds, glm::vec2& move);
    Travel travelTo(world::World& world, const world::NavGrid& grid, const glm::vec3& goal,
                    float speed, float stepSeconds, glm::vec2& move);
    void lookAround(const world::World& world, const world::NavGrid& grid, float stepSeconds);
    void startLooking();
    // Cannot get where it was going: what to do instead.
    void giveUpOnGoal();
    // Turns to the next point of the path and steps towards it once roughly facing it.
    glm::vec2 stepAlongPath(float speed, float stepSeconds);
    bool pathTo(const world::World& world, const world::NavGrid& grid, const glm::vec3& goal);
    void dropPath();
    void arrive();
    void nextPoint();
    std::size_t nearestRoutePoint() const;
    void plan(world::World& world, const world::NavGrid& grid, core::Logger& log);
    // Opens the door ahead. True if the guard has to stand and wait for it.
    bool handleDoorAhead(world::World& world, float stepSeconds);
    void closeDoorsBehind(world::World& world);
    void turnTowards(float yawDegrees, float stepSeconds);
    void face(const glm::vec3& point, float stepSeconds);

    world::GuardSpawn spawn_;
    GuardType type_;
    world::Body body_;
    GuardPose previous_;
    GuardCondition condition_ = GuardCondition::Awake;
    float drowsyLeft_ = 0.0f;
    int doses_ = 0;
    std::set<unsigned> inhaled_; // gas clouds already breathed
    float strikeShown_ = 0.0f; // seconds left of the arm going out
    bool stepped_ = false;
    bool moved_ = false;
    std::map<std::size_t, float> bodies_; // how far each has been made out, 1 found
    float yaw_ = 0.0f;
    float walkPhase_ = 0.0f;
    float walkAmount_ = 0.0f;

    GuardActivity activity_ = GuardActivity::Walking; // of the patrol
    std::size_t target_ = 0;
    int direction_ = 1; // along a pingpong route
    std::vector<glm::vec3> path_;
    std::size_t next_ = 0; // of path_
    float waitLeft_ = 0.0f;
    float stuckSeconds_ = 0.0f;
    float speed_ = 0.0f;                   // of the walk this tick
    std::vector<bool> warned_;             // route points already reported as unreachable
    std::vector<std::size_t> openedDoors_; // to close once past

    core::Rng random_;
    AlertBrain brain_;
    float awareness_ = 0.0f;
    bool noticed_ = false;    // sees enough of the player to stop for, this tick
    bool seesPlayer_ = false; // alerted and seeing, this tick
    std::optional<glm::vec3> point_; // what it is attending to
    bool goThere_ = false;           // suspicious: walk to the point (a coin)
    bool leftRoute_ = false;         // the patrol path no longer applies
    bool backOnRoute_ = false;       // returning, and there
    bool noWayBack_ = false;

    // Searching and chasing.
    glm::vec3 goal_{};
    glm::vec3 plannedFor_{}; // the goal the path was made for
    bool atGoal_ = false;    // looking round at the goal
    bool searched_ = false;  // has been to the last known place, or given up on it
    float lookLeft_ = 0.0f;
    float lookYaw_ = 0.0f;
    float repathLeft_ = 0.0f;
    bool noPath_ = false; // the last search for a way to the goal found none

    std::optional<glm::vec3> call_;
    std::optional<glm::vec3> callOut_;
    float callLeft_ = 0.0f;
    float attackSeconds_ = 0.0f;
    bool attacking_ = false;
    float strikeDamage_ = 0.0f;
};

} // namespace ns::ai
