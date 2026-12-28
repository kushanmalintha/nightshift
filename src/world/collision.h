#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <span>

namespace ns::world {

// An axis-aligned solid.
struct Aabb {
    glm::vec3 min{};
    glm::vec3 max{};

    static Aabb fromCenter(const glm::vec3& center, const glm::vec3& size) {
        return {center - size * 0.5f, center + size * 0.5f};
    }
};

// An upright capsule. height includes both rounded ends and is at least twice the radius.
struct Capsule {
    glm::vec3 feet{};
    float radius = 0.0f;
    float height = 0.0f;
};

// Horizontal distance from a point to the box seen from above (0 when over it).
float footprintDistance(const Aabb& box, float x, float z);

// True if they intersect. Touching does not count.
bool overlaps(const Capsule& capsule, const Aabb& box);
bool overlapsAny(const Capsule& capsule, std::span<const Aabb> boxes);

// Distance along a unit direction to the box, or nothing if the ray misses it.
std::optional<float> raycast(const Aabb& box, const glm::vec3& origin, const glm::vec3& direction);

// How far a cloud of smoke or gas centred at center gets towards point before something solid
// stops it, or nothing if it gets there. What the centre itself is inside of does not stop it.
std::optional<float> cloudStop(std::span<const Aabb> boxes, const glm::vec3& center,
                               const glm::vec3& point);

// How much of the straight line between two points is inside the box, in metres.
float lengthInside(const Aabb& box, const glm::vec3& from, const glm::vec3& to);

// The point of the line from "from" to "to" that is nearest to "point".
glm::vec3 nearestOnLine(const glm::vec3& point, const glm::vec3& from, const glm::vec3& to);

// True if the straight line between two points passes through the capsule.
bool touches(const Capsule& capsule, const glm::vec3& from, const glm::vec3& to);

// True if a box stands between the two points.
bool blockedBetween(std::span<const Aabb> boxes, const glm::vec3& from, const glm::vec3& to);

// A walking character. feet is the lowest point of its capsule.
struct Body {
    glm::vec3 feet{};
    float velocityY = 0.0f;
    bool onGround = false;

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(feet, velocityY, onGround);
    }
};

struct BodyShape {
    float radius = 0.0f;
    float height = 0.0f;
    float stepHeight = 0.0f; // ledges up to this high are walked onto
};

// Moves a body for one tick: slides along walls, steps up and down, falls under gravity.
// move is the wanted horizontal displacement as (x, z).
void moveBody(Body& body, const BodyShape& shape, const glm::vec2& move, float gravity,
              float stepSeconds, std::span<const Aabb> solids);

} // namespace ns::world
