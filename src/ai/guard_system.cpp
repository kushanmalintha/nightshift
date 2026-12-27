#include "ai/guard_system.h"

#include "core/json_reader.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace ns::ai {
namespace {

// Lamps use the first streams of the level seed; guards take these.
constexpr std::uint64_t guardStream = 1000;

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

    const auto add = [&](const world::GuardSpawn& spawn, std::vector<Guard>& to) {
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
        const core::Rng random(level.seed, guardStream + gridOf_.size());
        gridOf_.push_back(index);
        to.emplace_back(spawn, type->second, random);
    };
    for (const world::GuardSpawn& spawn : level.guards) {
        add(spawn, guards_);
    }
    startCount_ = guards_.size();
    for (const world::GuardSpawn& spawn : level.reinforcements) {
        add(spawn, reserve_);
    }
}

GuardReport GuardSystem::update(world::World& world, const world::Capsule& player, float gravity,
                                float stepSeconds, const Stimuli& stimuli) {
    const world::Aabb playerBox{
        player.feet - glm::vec3(player.radius, 0.0f, player.radius),
        player.feet + glm::vec3(player.radius, player.height, player.radius)};
    GuardReport report;
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        // A player the guard already overlaps is left out, so it cannot be shoved about.
        const bool apart = !guards_[i].out() && !world::overlaps(guards_[i].capsule(), playerBox);
        const std::span<const world::Aabb> blockers(&playerBox, apart ? 1 : 0);
        guards_[i].update(world, *grids_[gridOf_[i]], blockers, stimuli, gravity, stepSeconds,
                          log_);
        report.damage += guards_[i].strikeDamage();
    }

    // Delivered once all have acted, so the order of the guards does not matter.
    for (const Guard& caller : guards_) {
        const auto point = caller.callOut();
        if (!point) {
            continue;
        }
        for (Guard& other : guards_) {
            if (&other != &caller && !other.out() && glm::distance(caller.capsule().feet, other.capsule().feet) <=
                                         caller.type().callRadius) {
                other.call(*point);
            }
        }
    }
    return report;
}

void GuardSystem::forgetBody(std::size_t index) {
    for (Guard& guard : guards_) {
        guard.forgetBody(index);
    }
}

std::size_t GuardSystem::reinforce(std::size_t count, const glm::vec3& lastKnown) {
    const std::size_t here = guards_.size() - startCount_;
    const std::size_t coming = std::min(count, reserve_.size() - here);
    for (std::size_t i = here; i < here + coming; ++i) {
        guards_.push_back(reserve_[i]);
        guards_.back().call(lastKnown);
    }
    return coming;
}

std::vector<world::Light> GuardSystem::allFlashlights() const {
    std::vector<world::Light> lights = flashlights();
    for (std::size_t i = guards_.size() - startCount_; i < reserve_.size(); ++i) {
        lights.push_back(reserve_[i].flashlight());
    }
    return lights;
}

std::vector<world::Light> GuardSystem::flashlights(float alpha) const {
    std::vector<world::Light> lights;
    lights.reserve(guards_.size());
    for (const Guard& guard : guards_) {
        lights.push_back(guard.flashlight(alpha));
        if (guard.out()) {
            lights.back().intensity = 0.0f; // kept in the list, which follows the guards
        }
    }
    return lights;
}

std::vector<world::Aabb> GuardSystem::shadowBoxes() const {
    std::vector<world::Aabb> boxes;
    boxes.reserve(guards_.size());
    for (const Guard& guard : guards_) {
        boxes.push_back(guard.out() ? world::Aabb{guard.capsule().feet, guard.capsule().feet}
                                    : guard.shadowBox());
    }
    return boxes;
}

} // namespace ns::ai
