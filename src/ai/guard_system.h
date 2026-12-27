#pragma once

#include "ai/guard.h"

#include <memory>

namespace ns::ai {

// All the guards of a level and the navigation grids they walk on.
class GuardSystem {
public:
    // Throws core::ConfigError if a guard names a type that does not exist. Warns about route
    // points nobody can stand on.
    GuardSystem(const world::Level& level, const GuardSettings& settings, const world::World& world,
                core::Logger& log);

    // One fixed tick. Guards cannot walk through the player. stimuli is what they can see
    // and hear this tick.
    void update(world::World& world, const world::Capsule& player, float gravity,
                float stepSeconds, const Stimuli& stimuli = {});

    std::span<const Guard> guards() const { return guards_; }
    const world::NavGrid& grid(std::size_t guard) const { return *grids_[gridOf_[guard]]; }

    std::vector<world::Light> flashlights(float alpha = 1.0f) const;
    // What blocks light, in the order of the flashlights.
    std::vector<world::Aabb> shadowBoxes() const;

private:
    core::Logger& log_;
    std::vector<Guard> guards_;
    std::vector<std::unique_ptr<world::NavGrid>> grids_; // one per floor height and body size
    std::vector<std::size_t> gridOf_;                    // per guard
};

} // namespace ns::ai
