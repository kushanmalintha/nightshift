#include "game/grapple.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace ns::game {
namespace {

constexpr float checkEvery = 0.1f; // metres between the places tried along a path
constexpr float offFloor = 0.02f;  // standing on a floor is not being in it

std::vector<glm::vec3> pathTo(const glm::vec3& from, const glm::vec3& land, float clearance) {
    const float top = std::max(from.y, land.y) + clearance;
    return {from, {from.x, top, from.z}, {land.x, top, land.z}, land};
}

bool clear(const world::World& world, std::span<const glm::vec3> path, const GrappleBody& body) {
    const float length = pathLength(path);
    const int steps = std::max(1, static_cast<int>(std::ceil(length / checkEvery)));
    for (int i = 0; i <= steps; ++i) {
        const glm::vec3 feet =
            alongPath(path, length * static_cast<float>(i) / static_cast<float>(steps));
        if (world::overlapsAny({feet + glm::vec3(0.0f, offFloor, 0.0f), body.radius, body.height},
                               world.solids())) {
            return false;
        }
    }
    return true;
}

} // namespace

float pathLength(std::span<const glm::vec3> path) {
    float length = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i) {
        length += glm::distance(path[i - 1], path[i]);
    }
    return length;
}

glm::vec3 alongPath(std::span<const glm::vec3> path, float metres) {
    for (std::size_t i = 1; i < path.size(); ++i) {
        const float leg = glm::distance(path[i - 1], path[i]);
        if (metres <= leg && leg > 1e-6f) {
            return glm::mix(path[i - 1], path[i], std::max(0.0f, metres) / leg);
        }
        metres -= leg;
    }
    return path.back();
}

std::optional<GrappleShot> grappleShot(const world::World& world,
                                       std::span<const world::Anchor> anchors,
                                       const glm::vec3& eye, const glm::vec3& direction,
                                       const GrappleBody& body, const GrappleSettings& settings) {
    const float narrowest = std::cos(glm::radians(settings.aimDegrees));
    std::optional<GrappleShot> best;
    float closest = narrowest;
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        const glm::vec3 to = anchors[i].position - eye;
        const float distance = glm::length(to);
        if (distance > settings.range || distance < 1e-3f) {
            continue;
        }
        const float aim = glm::dot(to / distance, direction);
        if (aim < closest || world::blockedBetween(world.solids(), eye, anchors[i].position)) {
            continue;
        }
        std::vector<glm::vec3> path = pathTo(body.feet, anchors[i].land, settings.clearance);
        if (!clear(world, path, body)) {
            continue;
        }
        closest = aim;
        best = GrappleShot{i, std::move(path)};
    }
    return best;
}

} // namespace ns::game
