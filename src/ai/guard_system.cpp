#include "ai/guard_system.h"

#include "core/json_reader.h"

#include <cmath>
#include <format>

namespace ns::ai {
namespace {

bool sameGrid(const world::NavGrid& grid, float floorY, const world::NavSettings& settings) {
    const world::NavSettings& other = grid.settings();
    return std::abs(grid.floorY() - floorY) < 0.01f && other.radius == settings.radius &&
           other.height == settings.height && other.stepHeight == settings.stepHeight;
}

} // namespace

GuardSystem::GuardSystem(const world::Level& level, const GuardSettings& settings,
                         const world::World& world, core::Logger& log)
    : log_(log) {
    std::vector<world::Aabb> doorways;
    for (std::size_t i = 0; i < world.doorCount(); ++i) {
        doorways.push_back(world.doorway(i));
    }

    for (const world::GuardSpawn& spawn : level.guards) {
        const auto type = settings.types.find(spawn.type);
        if (type == settings.types.end()) {
            throw core::ConfigError(std::format("level {}: guard {}: unknown type \"{}\"",
                                                level.id, spawn.id, spawn.type));
        }
        const world::NavSettings nav{settings.cellSize, type->second.radius, type->second.height,
                                     type->second.stepHeight};
        std::size_t index = 0;
        while (index < grids_.size() && !sameGrid(*grids_[index], spawn.position.y, nav)) {
            ++index;
        }
        if (index == grids_.size()) {
            grids_.push_back(std::make_unique<world::NavGrid>(world.staticSolids(), doorways,
                                                              spawn.position.y, nav));
        }
        for (std::size_t point = 0; point < spawn.route.size(); ++point) {
            const glm::vec3& position = spawn.route[point].position;
            if (!grids_[index]->standAt(position.x, position.z)) {
                log_.warn("Guard {}: there is no room to stand at route point {}", spawn.id, point);
            }
        }
        gridOf_.push_back(index);
        guards_.emplace_back(spawn, type->second);
    }
}

void GuardSystem::update(world::World& world, const world::Capsule& player, float gravity,
                         float stepSeconds, const Stimuli& stimuli) {
    const world::Aabb playerBox{
        player.feet - glm::vec3(player.radius, 0.0f, player.radius),
        player.feet + glm::vec3(player.radius, player.height, player.radius)};
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        // A player the guard already overlaps is left out, so it cannot be shoved about.
        const bool apart = !world::overlaps(guards_[i].capsule(), playerBox);
        const std::span<const world::Aabb> blockers(&playerBox, apart ? 1 : 0);
        guards_[i].update(world, *grids_[gridOf_[i]], blockers, stimuli, gravity, stepSeconds,
                          log_);
    }
}

std::vector<world::Light> GuardSystem::flashlights(float alpha) const {
    std::vector<world::Light> lights;
    lights.reserve(guards_.size());
    for (const Guard& guard : guards_) {
        lights.push_back(guard.flashlight(alpha));
    }
    return lights;
}

std::vector<world::Aabb> GuardSystem::shadowBoxes() const {
    std::vector<world::Aabb> boxes;
    boxes.reserve(guards_.size());
    for (const Guard& guard : guards_) {
        boxes.push_back(guard.shadowBox());
    }
    return boxes;
}

} // namespace ns::ai
