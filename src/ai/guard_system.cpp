#include "ai/guard_system.h"

#include "core/angles.h"
#include "core/json_reader.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace ns::ai {
namespace {

// Ticks of 1/60 s do not add up exactly: a timer this close to its end has ended.
constexpr float slack = 1e-3f;

// Lamps use the first streams of the level seed; guards take these.
constexpr std::uint64_t guardStream = 1000;

bool sameGrid(const world::NavGrid& grid, const world::NavSettings& settings) {
    const world::NavSettings& other = grid.settings();
    return other.radius == settings.radius && other.height == settings.height &&
           other.stepHeight == settings.stepHeight;
}

} // namespace

GuardSystem::GuardSystem(const world::Level& level, const GuardSettings& settings,
                         const world::World& world, core::Logger& log)
    : log_(log), avoidance_(settings.avoidance), radio_(settings.radio) {
    std::vector<world::Aabb> doorways;
    for (std::size_t i = 0; i < world.doorCount(); ++i) {
        doorways.push_back(world.doorway(i));
    }
    if (!level.cameras.empty() && !settings.camera) {
        throw core::ConfigError(
            std::format("level {}: has cameras, but guards.json has no camera", level.id));
    }
    for (const world::CameraSpawn& spawn : level.cameras) {
        cameras_.emplace_back(spawn, *settings.camera);
    }
    // Everywhere the guards are or go: the grid keeps what can be walked to from there.
    std::vector<glm::vec3> seeds;
    for (const auto* spawns : {&level.guards, &level.reinforcements}) {
        for (const world::GuardSpawn& spawn : *spawns) {
            seeds.push_back(spawn.position);
            for (const world::Waypoint& point : spawn.route) {
                seeds.push_back(point.position);
            }
        }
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
        while (index < grids_.size() && !sameGrid(*grids_[index], nav)) {
            ++index;
        }
        if (index == grids_.size()) {
            grids_.push_back(std::make_unique<world::NavGrid>(world.staticSolids(), doorways,
                                                              spawn.position.y, nav, seeds));
        }
        for (std::size_t point = 0; point < spawn.route.size(); ++point) {
            const glm::vec3& position = spawn.route[point].position;
            if (!grids_[index]->standAt(position.x, position.z, position.y)) {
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
        if (guards_[i].dog() && guards_[i].callOut()) {
            report.barks.push_back(guards_[i].capsule().feet);
        }
    }
    avoid(world, gravity, stepSeconds);
    for (SecurityCamera& camera : cameras_) {
        camera.update(world, stimuli.player, stepSeconds);
        if (const auto point = camera.callOut()) {
            for (Guard& guard : guards_) {
                if (!guard.out() && glm::distance(camera.position(), guard.capsule().feet) <=
                                        camera.type().callRadius) {
                    guard.call(*point);
                }
            }
        }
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
    radio(stepSeconds, report);
    return report;
}

void GuardSystem::radio(float stepSeconds, GuardReport& report) {
    radioLeft_.resize(guards_.size(), 0.0f);
    reported_.resize(guards_.size(), false);
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        const float interval = guards_[i].type().radioIntervalSeconds;
        if (interval <= 0.0f || guards_[i].out()) {
            continue;
        }
        if (radioLeft_[i] <= 0.0f) {
            radioLeft_[i] = interval; // its first tick
        }
        radioLeft_[i] -= stepSeconds;
        if (radioLeft_[i] <= slack) {
            radioLeft_[i] += interval;
            report.checkIns.push_back(guards_[i].capsule().feet);
        }
    }
    if (report.checkIns.empty()) {
        return;
    }
    std::vector<bool> sent(guards_.size(), false);
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        if (guards_[i].out() && !guards_[i].dog() && !reported_[i]) {
            reported_[i] = true;
            ++report.missing;
            searchFor(i, sent);
        }
    }
}

void GuardSystem::searchFor(std::size_t missing, std::vector<bool>& sent) {
    const std::vector<world::Waypoint>& route = guards_[missing].spawn().route;
    // Nobody knows where the body is: only where that guard was meant to be.
    const auto distance = [&](std::size_t guard) {
        const glm::vec3 to = route.front().position - guards_[guard].capsule().feet;
        return std::hypot(to.x, to.z) + 2.0f * std::abs(to.y);
    };
    std::vector<std::size_t> free;
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        const Guard& guard = guards_[i];
        if (!guard.out() && !guard.dog() && !sent[i] && !guard.called() &&
            guard.state() != AlertState::Alert) {
            free.push_back(i);
        }
    }
    std::stable_sort(free.begin(), free.end(),
                     [&](std::size_t a, std::size_t b) { return distance(a) < distance(b); });
    const std::size_t count = std::min(free.size(), static_cast<std::size_t>(radio_.responders));
    for (std::size_t i = 0; i < count; ++i) {
        guards_[free[i]].call(route[i % route.size()].position);
        sent[free[i]] = true;
    }
}

void GuardSystem::call(const glm::vec3& point, float radius) {
    for (Guard& guard : guards_) {
        if (!guard.out() && glm::distance(point, guard.capsule().feet) <= radius) {
            guard.call(point);
        }
    }
}

void GuardSystem::avoid(const world::World& world, float gravity, float stepSeconds) {
    std::vector<glm::vec2> push(guards_.size(), glm::vec2(0.0f));
    const auto flat = [](const glm::vec3& v) { return glm::vec2(v.x, v.z); };
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        for (std::size_t j = i + 1; j < guards_.size(); ++j) {
            const Guard& a = guards_[i];
            const Guard& b = guards_[j];
            if (a.out() || b.out()) {
                continue;
            }
            const world::Capsule one = a.capsule();
            const world::Capsule other = b.capsule();
            if (std::abs(other.feet.y - one.feet.y) > one.height) {
                continue; // on different floors
            }
            const glm::vec2 between = flat(other.feet - one.feet);
            const float distance = glm::length(between);
            const glm::vec2 towards =
                distance > 1e-4f ? between / distance : flat(core::heading(a.yawDegrees()));

            // Each walker steps to its own right, so two head on pass each other.
            const auto sidestep = [&](const Guard& walker, const glm::vec2& to, glm::vec2& out) {
                if (walker.moving() && distance < avoidance_.aheadMetres &&
                    glm::dot(flat(core::heading(walker.yawDegrees())), to) > 0.5f) {
                    out += flat(core::heading(walker.yawDegrees() + 90.0f)) *
                           (avoidance_.sidestepSpeed * stepSeconds);
                }
            };
            sidestep(a, towards, push[i]);
            sidestep(b, -towards, push[j]);

            const float overlap = one.radius + other.radius + avoidance_.clearance - distance;
            if (overlap > 1e-3f) {
                push[i] -= towards * (overlap * 0.5f);
                push[j] += towards * (overlap * 0.5f);
            }
        }
    }
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        if (push[i] != glm::vec2(0.0f)) {
            guards_[i].nudge(world, push[i], gravity, stepSeconds);
        }
    }
    for (Guard& guard : guards_) {
        for (const Guard& other : guards_) {
            if (&guard != &other && !other.out() && !other.moving()) {
                guard.skipTakenPoint(other.capsule().feet);
            }
        }
    }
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
        if (!reserve_[i].dog()) {
            lights.push_back(reserve_[i].flashlight());
        }
    }
    return lights;
}

std::vector<world::Light> GuardSystem::flashlights(float alpha) const {
    std::vector<world::Light> lights;
    lights.reserve(guards_.size());
    for (const Guard& guard : guards_) {
        if (guard.dog()) {
            continue;
        }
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
    for (const bool dogs : {false, true}) {
        for (const Guard& guard : guards_) {
            if (guard.dog() == dogs) {
                boxes.push_back(guard.out()
                                    ? world::Aabb{guard.capsule().feet, guard.capsule().feet}
                                    : guard.shadowBox());
            }
        }
    }
    return boxes;
}

} // namespace ns::ai
