#pragma once

#include "ai/guard_config.h"
#include "ai/senses.h"
#include "core/log.h"
#include "world/nav_grid.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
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
};

enum class GuardActivity {
    Walking,
    OpeningDoor,
    Waiting, // at a route point
    Blocked, // no way to the next point
    Done,    // a route that runs once has ended
    Looking,       // stopped, facing something noticed
    Investigating, // walking over to a distraction
};

const char* activityName(GuardActivity activity);

// The light of a flashlight held by a guard standing like this.
world::Light flashlightAt(const FlashlightSettings& settings, const std::string& id,
                          const glm::vec3& feet, float yawDegrees);

// One guard: walks a patrol route, sees and hears, and stops to look at what it notices.
// The alert states come with M8 (D-032).
class Guard {
public:
    Guard(const world::GuardSpawn& spawn, const GuardType& type);

    // One fixed tick. blockers are bodies the guard cannot walk through.
    void update(world::World& world, const world::NavGrid& grid,
                std::span<const world::Aabb> blockers, const Stimuli& stimuli, float gravity,
                float stepSeconds, core::Logger& log);

    const std::string& id() const { return spawn_.id; }
    const GuardType& type() const { return type_; }
    const world::GuardSpawn& spawn() const { return spawn_; }
    GuardActivity activity() const;
    // How sure the guard is that it has seen the player: 0 nothing, 1 detected.
    float awareness() const { return awareness_; }
    // Where the thing it is attending to is, if there is one.
    std::optional<glm::vec3> attention() const;
    std::size_t routeIndex() const { return target_; } // the point being walked to or waited at
    // The points still to walk to, on the way to that one.
    std::span<const glm::vec3> path() const;

    // alpha runs from the previous tick (0) to the current one (1).
    GuardPose pose(float alpha = 1.0f) const;
    world::Capsule capsule() const { return {body_.feet, type_.radius, type_.height}; }
    world::Aabb bounds() const;
    // The narrower box that blocks light.
    world::Aabb shadowBox() const;
    world::Light flashlight(float alpha = 1.0f) const;

private:
    // Something seen or heard that the guard has stopped its route for.
    struct Interest {
        glm::vec3 point{};
        float secondsLeft = 0.0f; // of looking, counted while nothing is in view
        bool goThere = false;     // walk to it first
        bool moved = false;       // left the route's path, so it must be planned again
    };

    void perceive(const world::World& world, const Stimuli& stimuli, float stepSeconds);
    void attend(const glm::vec3& point, bool goThere);
    void loseInterest();
    // Each sets move and returns true if the guard is following its path this tick.
    bool followRoute(world::World& world, const world::NavGrid& grid, float stepSeconds,
                     core::Logger& log, glm::vec2& move);
    bool followInterest(world::World& world, const world::NavGrid& grid, float stepSeconds,
                        glm::vec2& move);
    // Turns to the next point of the path and steps towards it once roughly facing it.
    glm::vec2 stepAlongPath(float stepSeconds);
    bool pathTo(const world::World& world, const world::NavGrid& grid, const glm::vec3& goal);
    void arrive();
    void nextPoint();
    void plan(world::World& world, const world::NavGrid& grid, core::Logger& log);
    // Opens the door ahead. True if the guard has to stand and wait for it.
    bool handleDoorAhead(world::World& world, float stepSeconds);
    void closeDoorsBehind(world::World& world);
    void turnTowards(float yawDegrees, float stepSeconds);

    world::GuardSpawn spawn_;
    GuardType type_;
    world::Body body_;
    GuardPose previous_;
    float yaw_ = 0.0f;
    float walkPhase_ = 0.0f;
    float walkAmount_ = 0.0f;

    GuardActivity activity_ = GuardActivity::Walking;
    std::size_t target_ = 0;
    int direction_ = 1; // along a pingpong route
    std::vector<glm::vec3> path_;
    std::size_t next_ = 0; // of path_
    float waitLeft_ = 0.0f;
    float stuckSeconds_ = 0.0f;
    std::vector<bool> warned_;             // route points already reported as unreachable
    std::vector<std::size_t> openedDoors_; // to close once past

    float awareness_ = 0.0f;
    bool inView_ = false; // noticed, and seen this tick
    std::optional<Interest> interest_;
};

} // namespace ns::ai
