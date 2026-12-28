#include "game/minimap.h"

#include "core/angles.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace ns::game {
namespace {

constexpr float wallHeight = 1.0f; // a box crossing this height over a floor is drawn
constexpr float chestShare = 0.7f; // of a guard's height: where it is looked for

} // namespace

MapTracker::MapTracker(const world::Level& level, const MapSettings& settings)
    : settings_(settings), floors_(level.floors) {
    if (level.boxes.empty()) {
        floors_.clear();
    }
    if (floors_.empty()) {
        return;
    }
    glm::vec3 low(std::numeric_limits<float>::max());
    glm::vec3 high(std::numeric_limits<float>::lowest());
    for (const world::Box& box : level.boxes) {
        low = glm::min(low, box.center - box.size * 0.5f);
        high = glm::max(high, box.center + box.size * 0.5f);
    }
    centre_ = (low + high) * 0.5f;
    span_ = std::max(high.x - low.x, high.z - low.z);

    for (const world::Floor& floor : floors_) {
        std::vector<MapRect> walls;
        for (const world::Box& box : level.boxes) {
            const glm::vec3 half = box.size * 0.5f;
            if (box.center.y - half.y >= floor.y + wallHeight ||
                box.center.y + half.y <= floor.y + wallHeight) {
                continue;
            }
            // +X is to the left when +Z is up and one looks down.
            walls.push_back({place(box.center + half), place(box.center - half)});
        }
        walls_.push_back(std::move(walls));
    }
}

glm::vec2 MapTracker::place(const glm::vec3& position) const {
    return {0.5f - (position.x - centre_.x) / span_, 0.5f - (position.z - centre_.z) / span_};
}

void MapTracker::update(const world::World& world, const ai::GuardSystem& guards,
                        const glm::vec3& eye, float yawDegrees, float stepSeconds) {
    if (floors_.empty()) {
        return;
    }
    const auto all = guards.guards();
    known_.resize(all.size());
    for (std::size_t i = 0; i < all.size(); ++i) {
        const ai::Guard& guard = all[i];
        Known& known = known_[i];
        known.age += stepSeconds;
        const glm::vec3 feet = guard.capsule().feet;
        const glm::vec3 chest =
            feet + glm::vec3(0.0f, guard.type().height * chestShare, 0.0f);
        const glm::vec3 to = chest - eye;
        const float distance = glm::length(to);
        const bool sameFloor = world::floorAt(floors_, feet.y) == world::floorAt(floors_, eye.y - 1.0f);

        known.inSight = !guard.out() && distance <= settings_.seeMetres &&
                        std::abs(core::yawDifference(yawDegrees, core::yawOf(to.x, to.z))) <=
                            settings_.seeHalfDegrees &&
                        !world::blockedBetween(world.solids(), eye, chest);
        const bool heard = guard.stepped() && sameFloor && distance <= settings_.hearMetres;
        if (known.inSight || heard) {
            known.age = 0.0f;
            known.at = feet;
            known.yawDegrees = guard.pose().yawDegrees;
        }
    }
}

MapState MapTracker::state(const ai::GuardSystem& guards, const glm::vec3& feet,
                           float yawDegrees, const std::optional<glm::vec3>& goal,
                           std::span<const MapHazard> hazards) const {
    MapState map;
    const auto floor = world::floorAt(floors_, feet.y);
    if (!floor) {
        return map;
    }
    map.shown = true;
    map.floorLabel = floors_[*floor].label;
    map.walls = walls_[*floor];
    map.player = place(feet);
    map.playerYaw = yawDegrees;
    map.shareOfMetre = 1.0f / span_;

    const auto here = [&](const glm::vec3& at) { return world::floorAt(floors_, at.y) == floor; };
    const auto all = guards.guards();
    for (std::size_t i = 0; i < all.size() && i < known_.size(); ++i) {
        const Known& known = known_[i];
        if (known.age > settings_.rememberSeconds || all[i].out() || !here(known.at)) {
            continue;
        }
        const ai::AlertState state = all[i].state();
        const MapMood mood = state == ai::AlertState::Alert ? MapMood::Alert
                             : state == ai::AlertState::Suspicious ||
                                       state == ai::AlertState::Searching
                                 ? MapMood::Wary
                                 : MapMood::Calm;
        const ai::VisionSettings& vision = all[i].type().vision;
        map.guards.push_back({place(known.at), known.yawDegrees, vision.fovDegrees,
                              settings_.coneMetres, mood, known.inSight,
                              all[i].type().radioIntervalSeconds > 0.0f, all[i].dog(),
                              all[i].type().dartsToSleep > 1});
    }
    for (const ai::SecurityCamera& camera : guards.cameras()) {
        if (camera.disabled() || !here(camera.position() - glm::vec3(0.0f, 2.0f, 0.0f))) {
            continue;
        }
        map.cameras.push_back({place(camera.position()), camera.yawDegrees(),
                               camera.type().vision.fovDegrees, settings_.coneMetres,
                               MapMood::Alert, !camera.jammed()});
    }
    for (const MapHazard& hazard : hazards) {
        if (!here(hazard.min)) {
            continue;
        }
        const glm::vec2 a = place(hazard.min);
        const glm::vec2 b = place(hazard.max);
        (hazard.beam ? map.beams : map.zones).push_back({glm::min(a, b), glm::max(a, b)});
    }
    if (goal && here(*goal)) {
        map.goal = place(*goal);
    }
    return map;
}

} // namespace ns::game
