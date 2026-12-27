#pragma once

#include "ai/guard_system.h"
#include "game/hud_state.h"
#include "world/level.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace ns::game {

// Builds the minimap (docs/UI_SPEC.md section 3.3): the walls of the player's floor, and the
// guards the player has seen or heard. North, up the map, is +Z.
class MapTracker {
public:
    // Without floors in the level there is no map.
    MapTracker(const world::Level& level, const MapSettings& settings);

    // One fixed tick: what the player sees and hears of the guards.
    void update(const world::World& world, const ai::GuardSystem& guards, const glm::vec3& eye,
                float yawDegrees, float stepSeconds);
    void forget() { known_.clear(); }

    // goal is marked if it is on the player's floor, as are the hazards there.
    MapState state(const ai::GuardSystem& guards, const glm::vec3& feet, float yawDegrees,
                   const std::optional<glm::vec3>& goal,
                   std::span<const MapHazard> hazards = {}) const;

private:
    struct Known {
        bool inSight = false;
        float age = 1e9f; // since last seen or heard
        glm::vec3 at{};
        float yawDegrees = 0.0f;
    };

    glm::vec2 place(const glm::vec3& position) const; // as shares of the map

    MapSettings settings_;
    std::vector<world::Floor> floors_;
    std::vector<std::vector<MapRect>> walls_; // per floor
    glm::vec3 centre_{};
    float span_ = 1.0f; // metres across the map
    std::vector<Known> known_;
};

} // namespace ns::game
