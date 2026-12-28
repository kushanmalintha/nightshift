#include "world/collision.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace ns::world {
namespace {

// Tolerance that lets surfaces touch without counting as an overlap.
constexpr float skin = 1e-4f;

// How far a rounded capsule end sits past an edge that is d away horizontally.
float recess(float radius, float d) {
    return radius - std::sqrt(std::max(0.0f, radius * radius - d * d));
}

// Moves position (x, z) so that it is at least reach from the box footprint.
void pushOut(glm::vec3& position, const Aabb& box, float reach) {
    const float cx = std::clamp(position.x, box.min.x, box.max.x);
    const float cz = std::clamp(position.z, box.min.z, box.max.z);
    const float dx = position.x - cx;
    const float dz = position.z - cz;
    const float distance = std::sqrt(dx * dx + dz * dz);
    if (distance > skin) {
        position.x = cx + dx / distance * reach;
        position.z = cz + dz / distance * reach;
        return;
    }

    // The centre is inside the footprint: leave through the nearest side.
    const float toMinX = position.x - box.min.x;
    const float toMaxX = box.max.x - position.x;
    const float toMinZ = position.z - box.min.z;
    const float toMaxZ = box.max.z - position.z;
    const float nearest = std::min({toMinX, toMaxX, toMinZ, toMaxZ});
    if (nearest == toMinX) {
        position.x = box.min.x - reach;
    } else if (nearest == toMaxX) {
        position.x = box.max.x + reach;
    } else if (nearest == toMinZ) {
        position.z = box.min.z - reach;
    } else {
        position.z = box.max.z + reach;
    }
}

// Pushes a capsule at position out of walls, horizontally only, so walking into something
// never lifts the body. Boxes no higher than stepTop are left for the step-up.
void resolveWalls(glm::vec3& position, const BodyShape& shape, std::span<const Aabb> solids,
                  std::optional<float> stepTop) {
    const float r = shape.radius;
    const float lowerCentre = position.y + r;
    const float upperCentre = position.y + shape.height - r;

    // Deepest overlap first: where two wall pieces meet, the face of one is then resolved
    // before the hidden corner of the other, so sliding across the seam does not snag.
    for (int pass = 0; pass < 8; ++pass) { // corners need more than one push
        const Aabb* deepest = nullptr;
        float deepestReach = 0.0f;
        float depth = skin;
        for (const Aabb& box : solids) {
            if (stepTop && box.max.y <= *stepTop + skin) {
                continue;
            }
            const float gap =
                std::max({0.0f, lowerCentre - box.max.y, box.min.y - upperCentre});
            if (gap >= r - skin) {
                continue;
            }
            const float reach = std::sqrt(r * r - gap * gap);
            const float overlap = reach - footprintDistance(box, position.x, position.z);
            if (overlap > depth) {
                deepest = &box;
                deepestReach = reach;
                depth = overlap;
            }
        }
        if (deepest == nullptr) {
            break;
        }
        pushOut(position, *deepest, deepestReach);
    }
}

// The highest place the feet can rest between low and high.
std::optional<float> findSupport(const glm::vec3& position, float radius,
                                 std::span<const Aabb> solids, float low, float high) {
    std::optional<float> best;
    for (const Aabb& box : solids) {
        const float d = footprintDistance(box, position.x, position.z);
        if (d >= radius - skin || box.max.y > high + skin) {
            continue;
        }
        const float rest = box.max.y - recess(radius, d);
        if (rest >= low - skin && (!best || rest > *best)) {
            best = rest;
        }
    }
    return best;
}

// Walking on the ground: move, then follow the floor up or down by at most one step.
void walk(Body& body, const BodyShape& shape, const glm::vec2& move,
          std::span<const Aabb> solids) {
    const float stepTop = body.feet.y + shape.stepHeight;
    const float stepBottom = body.feet.y - shape.stepHeight;
    const glm::vec3 target = body.feet + glm::vec3(move.x, 0.0f, move.y);

    glm::vec3 position = target;
    resolveWalls(position, shape, solids, stepTop);
    std::optional<float> support =
        findSupport(position, shape.radius, solids, stepBottom, stepTop);

    glm::vec3 landed{position.x, support.value_or(position.y), position.z};
    if (overlapsAny({landed, shape.radius, shape.height}, solids)) {
        // No headroom up there: treat the step as a wall.
        position = target;
        resolveWalls(position, shape, solids, std::nullopt);
        support = findSupport(position, shape.radius, solids, stepBottom, body.feet.y);
        landed = {position.x, support.value_or(position.y), position.z};
    }

    body.feet = landed;
    body.onGround = support.has_value();
}

// Moving through the air: move sideways, then rise or fall.
void fly(Body& body, const BodyShape& shape, const glm::vec2& move, float rise,
         std::span<const Aabb> solids) {
    glm::vec3 position = body.feet + glm::vec3(move.x, 0.0f, move.y);
    resolveWalls(position, shape, solids, std::nullopt);
    body.feet = position;

    const float target = body.feet.y + rise;
    if (rise <= 0.0f) {
        const auto support =
            findSupport(body.feet, shape.radius, solids, target, body.feet.y);
        body.feet.y = support.value_or(target);
        if (support) {
            body.onGround = true;
            body.velocityY = 0.0f;
        }
        return;
    }

    float highest = target;
    for (const Aabb& box : solids) {
        const float d = footprintDistance(box, body.feet.x, body.feet.z);
        if (d >= shape.radius - skin) {
            continue;
        }
        const float ceiling = box.min.y + recess(shape.radius, d) - shape.height;
        if (ceiling >= body.feet.y - skin && ceiling < highest) {
            highest = ceiling;
            body.velocityY = 0.0f;
        }
    }
    body.feet.y = highest;
}

} // namespace

float footprintDistance(const Aabb& box, float x, float z) {
    const float dx = x - std::clamp(x, box.min.x, box.max.x);
    const float dz = z - std::clamp(z, box.min.z, box.max.z);
    return std::sqrt(dx * dx + dz * dz);
}

bool overlaps(const Capsule& capsule, const Aabb& box) {
    const float d = footprintDistance(box, capsule.feet.x, capsule.feet.z);
    if (d >= capsule.radius - skin) {
        return false;
    }
    const float inset = recess(capsule.radius, d);
    return capsule.feet.y < box.max.y - inset - skin &&
           capsule.feet.y + capsule.height > box.min.y + inset + skin;
}

bool overlapsAny(const Capsule& capsule, std::span<const Aabb> boxes) {
    return std::any_of(boxes.begin(), boxes.end(),
                       [&](const Aabb& box) { return overlaps(capsule, box); });
}

std::optional<float> raycast(const Aabb& box, const glm::vec3& origin,
                             const glm::vec3& direction) {
    float enter = 0.0f;
    float leave = std::numeric_limits<float>::max();
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(direction[axis]) < 1e-8f) {
            if (origin[axis] < box.min[axis] || origin[axis] > box.max[axis]) {
                return std::nullopt;
            }
            continue;
        }
        float first = (box.min[axis] - origin[axis]) / direction[axis];
        float second = (box.max[axis] - origin[axis]) / direction[axis];
        if (first > second) {
            std::swap(first, second);
        }
        enter = std::max(enter, first);
        leave = std::min(leave, second);
        if (enter > leave) {
            return std::nullopt;
        }
    }
    return enter;
}

float lengthInside(const Aabb& box, const glm::vec3& from, const glm::vec3& to) {
    const glm::vec3 line = to - from;
    const float length = glm::length(line);
    if (length < 1e-4f) {
        return 0.0f;
    }
    const glm::vec3 direction = line / length;
    const auto in = raycast(box, from, direction);
    if (!in || *in >= length) {
        return 0.0f;
    }
    // Where it comes out is where the way back goes in.
    const auto back = raycast(box, to, -direction);
    return back ? std::max(0.0f, length - *back - *in) : 0.0f;
}

glm::vec3 nearestOnLine(const glm::vec3& point, const glm::vec3& from, const glm::vec3& to) {
    const glm::vec3 line = to - from;
    const float squared = glm::dot(line, line);
    const float along =
        squared > 1e-8f ? std::clamp(glm::dot(point - from, line) / squared, 0.0f, 1.0f) : 0.0f;
    return from + line * along;
}

bool touches(const Capsule& capsule, const glm::vec3& from, const glm::vec3& to) {
    // The capsule is everything within its radius of its upright axis.
    const glm::vec3 low = capsule.feet + glm::vec3(0.0f, capsule.radius, 0.0f);
    const glm::vec3 high =
        capsule.feet + glm::vec3(0.0f, std::max(capsule.radius, capsule.height - capsule.radius),
                                 0.0f);
    // The distance between two lines is convex along either, so narrowing finds the nearest.
    const auto apart = [&](float share) {
        const glm::vec3 point = glm::mix(from, to, share);
        return glm::distance(point, nearestOnLine(point, low, high));
    };
    float least = 0.0f;
    float most = 1.0f;
    for (int i = 0; i < 40; ++i) {
        const float third = (most - least) / 3.0f;
        if (apart(least + third) < apart(most - third)) {
            most -= third;
        } else {
            least += third;
        }
    }
    return apart((least + most) * 0.5f) < capsule.radius;
}

bool blockedBetween(std::span<const Aabb> boxes, const glm::vec3& from, const glm::vec3& to) {
    const glm::vec3 line = to - from;
    const float length = glm::length(line);
    if (length < 1e-4f) {
        return false;
    }
    const glm::vec3 direction = line / length;
    return std::any_of(boxes.begin(), boxes.end(), [&](const Aabb& box) {
        const auto hit = raycast(box, from, direction);
        return hit && *hit < length - 0.01f;
    });
}

std::optional<float> cloudStop(std::span<const Aabb> boxes, const glm::vec3& center,
                               const glm::vec3& point) {
    const glm::vec3 line = point - center;
    const float length = glm::length(line);
    if (length < 1e-4f) {
        return std::nullopt;
    }
    const glm::vec3 direction = line / length;
    std::optional<float> nearest;
    for (const Aabb& box : boxes) {
        const bool holds = glm::all(glm::greaterThanEqual(center, box.min)) &&
                           glm::all(glm::lessThanEqual(center, box.max));
        if (holds) {
            continue;
        }
        const auto hit = raycast(box, center, direction);
        if (hit && *hit < length - 0.01f && (!nearest || *hit < *nearest)) {
            nearest = hit;
        }
    }
    return nearest;
}

void moveBody(Body& body, const BodyShape& shape, const glm::vec2& move, float gravity,
              float stepSeconds, std::span<const Aabb> solids) {
    if (!body.onGround) {
        body.velocityY -= gravity * stepSeconds;
    }
    const float rise = body.onGround ? 0.0f : body.velocityY * stepSeconds;

    // Small sub-steps so a fast body cannot jump over a wall or floor.
    const float distance = std::max(glm::length(move), std::abs(rise));
    const int steps = std::max(1, static_cast<int>(std::ceil(distance / (shape.radius * 0.5f))));
    const float share = 1.0f / static_cast<float>(steps);

    for (int i = 0; i < steps; ++i) {
        if (body.onGround) {
            walk(body, shape, move * share, solids);
        } else {
            fly(body, shape, move * share, rise * share, solids);
        }
    }
}

} // namespace ns::world
