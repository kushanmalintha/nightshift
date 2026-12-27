#include "world/collision.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <vector>

using namespace ns::world;

namespace {

constexpr float tick = 1.0f / 60.0f;
constexpr float gravity = 9.81f;
constexpr BodyShape shape{0.3f, 1.8f, 0.3f};

Aabb box(float x0, float x1, float y0, float y1, float z0, float z1) {
    return {{x0, y0, z0}, {x1, y1, z1}};
}

const Aabb ground = box(-20, 20, -1, 0, -20, 20);

Body standing(float x = 0.0f, float z = 0.0f, float y = 0.0f) {
    return {{x, y, z}, 0.0f, true};
}

// Moves at a velocity (x, z) in metres per second.
void run(Body& body, const std::vector<Aabb>& solids, glm::vec2 velocity, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds / tick + 0.5f); ++i) {
        moveBody(body, shape, velocity * tick, gravity, tick, solids);
    }
}

} // namespace

TEST_CASE("walking on open floor covers speed times time") {
    Body body = standing();
    run(body, {ground}, {3.5f, 0.0f}, 2.0f);

    CHECK(body.feet.x == doctest::Approx(7.0f).epsilon(0.001));
    CHECK(body.feet.y == doctest::Approx(0.0f));
    CHECK(body.onGround);
}

TEST_CASE("a wall stops the body at its radius") {
    const std::vector<Aabb> solids{ground, box(2, 2.3f, 0, 3, -20, 20)};
    Body body = standing();
    run(body, solids, {6.0f, 0.0f}, 2.0f);

    CHECK(body.feet.x == doctest::Approx(1.7f).epsilon(0.001));
    CHECK_FALSE(overlapsAny({body.feet, shape.radius, shape.height}, solids));
}

TEST_CASE("a very fast body cannot jump through a thin wall") {
    const std::vector<Aabb> solids{ground, box(2, 2.05f, 0, 3, -20, 20)};
    Body body = standing();
    moveBody(body, shape, {8.0f, 0.0f}, gravity, tick, solids);

    CHECK(body.feet.x <= 1.7f + 1e-3f);
}

TEST_CASE("moving into a wall at an angle slides along it") {
    const std::vector<Aabb> solids{ground, box(2, 2.3f, 0, 3, -20, 20)};
    Body body = standing(1.7f, 0.0f);
    run(body, solids, {3.0f, 3.0f}, 1.0f);

    CHECK(body.feet.x == doctest::Approx(1.7f).epsilon(0.001));
    CHECK(body.feet.z == doctest::Approx(3.0f).epsilon(0.001));
}

TEST_CASE("sliding over the seam between two wall pieces does not snag") {
    const std::vector<Aabb> solids{ground, box(2, 2.3f, 0, 3, -20, 1),
                                   box(2, 2.3f, 0, 3, 1, 20)};
    Body body = standing(1.7f, 0.0f);
    run(body, solids, {3.0f, 3.0f}, 1.0f);

    CHECK(body.feet.z == doctest::Approx(3.0f).epsilon(0.001));
}

TEST_CASE("an inside corner holds the body") {
    const std::vector<Aabb> solids{ground, box(2, 2.3f, 0, 3, -20, 20),
                                   box(-20, 20, 0, 3, 2, 2.3f)};
    Body body = standing();
    run(body, solids, {4.0f, 4.0f}, 2.0f);

    CHECK(body.feet.x == doctest::Approx(1.7f).epsilon(0.001));
    CHECK(body.feet.z == doctest::Approx(1.7f).epsilon(0.001));
}

TEST_CASE("ledges up to the step height are walked onto, higher ones block") {
    for (const float height : {0.1f, 0.25f, 0.3f}) {
        Body body = standing();
        run(body, {ground, box(1, 10, 0, height, -5, 5)}, {3.0f, 0.0f}, 1.0f);

        CHECK(body.feet.y == doctest::Approx(height).epsilon(0.001));
        CHECK(body.feet.x == doctest::Approx(3.0f).epsilon(0.001));
        CHECK(body.onGround);
    }
    for (const float height : {0.35f, 0.6f, 1.2f}) {
        Body body = standing();
        run(body, {ground, box(1, 10, 0, height, -5, 5)}, {3.0f, 0.0f}, 1.0f);

        CHECK(body.feet.y == doctest::Approx(0.0f));
        CHECK(body.feet.x <= 0.75f);
    }
}

TEST_CASE("a step without headroom above it blocks") {
    // 1.65 m of room on the ledge, less than the 1.8 m body.
    const std::vector<Aabb> solids{ground, box(1, 10, 0, 0.25f, -5, 5),
                                   box(1, 10, 1.9f, 3, -5, 5)};
    Body body = standing();
    run(body, solids, {3.0f, 0.0f}, 1.0f);

    CHECK(body.feet.y == doctest::Approx(0.0f));
    CHECK(body.feet.x <= 0.75f);
}

TEST_CASE("walking down a step stays on the ground") {
    const std::vector<Aabb> solids{ground, box(-5, 1, 0, 0.25f, -5, 5)};
    Body body = standing(0.0f, 0.0f, 0.25f);

    for (int i = 0; i < 60; ++i) {
        moveBody(body, shape, {3.0f * tick, 0.0f}, gravity, tick, solids);
        CHECK(body.onGround);
    }
    CHECK(body.feet.y == doctest::Approx(0.0f));
}

TEST_CASE("walking off a high ledge falls and lands") {
    const std::vector<Aabb> solids{ground, box(-5, 1, 0, 2.0f, -5, 5)};
    Body body = standing(0.0f, 0.0f, 2.0f);
    run(body, solids, {3.0f, 0.0f}, 0.5f);
    CHECK_FALSE(body.onGround);

    run(body, solids, {0.0f, 0.0f}, 1.0f);
    CHECK(body.onGround);
    CHECK(body.feet.y == doctest::Approx(0.0f));
    CHECK(body.velocityY == 0.0f);
}

TEST_CASE("a jump rises about v squared over 2g and comes back down") {
    Body body = standing();
    body.velocityY = 4.2f;
    body.onGround = false;

    float peak = 0.0f;
    for (int i = 0; i < 90; ++i) {
        moveBody(body, shape, {0, 0}, gravity, tick, std::vector<Aabb>{ground});
        peak = std::max(peak, body.feet.y);
    }
    CHECK(peak == doctest::Approx(0.9f).epsilon(0.06));
    CHECK(body.onGround);
    CHECK(body.feet.y == doctest::Approx(0.0f));
}

TEST_CASE("a ceiling stops a jump") {
    const std::vector<Aabb> solids{ground, box(-5, 5, 2.2f, 3, -5, 5)};
    Body body = standing();
    body.velocityY = 4.2f;
    body.onGround = false;

    for (int i = 0; i < 90; ++i) {
        moveBody(body, shape, {0, 0}, gravity, tick, solids);
        CHECK(body.feet.y <= 0.4f + 1e-3f);
    }
    CHECK(body.onGround);
}

TEST_CASE("touching is not overlapping") {
    const Capsule capsule{{0, 0, 0}, 0.3f, 1.8f};
    CHECK_FALSE(overlaps(capsule, ground));
    CHECK_FALSE(overlaps(capsule, box(0.3f, 1, 0, 3, -1, 1)));
    CHECK_FALSE(overlaps(capsule, box(-1, 1, 1.8f, 3, -1, 1)));
    CHECK(overlaps(capsule, box(0.25f, 1, 0, 3, -1, 1)));
    CHECK(overlaps(capsule, box(-1, 1, 1.7f, 3, -1, 1)));
}

TEST_CASE("raycast returns the distance to a box") {
    const Aabb target = box(2, 3, -1, 1, -1, 1);

    CHECK(raycast(target, {0, 0, 0}, {1, 0, 0}).value() == doctest::Approx(2.0f));
    CHECK(raycast(target, {2.5f, 0, 0}, {1, 0, 0}).value() == 0.0f);
    CHECK_FALSE(raycast(target, {0, 0, 0}, {-1, 0, 0}).has_value());
    CHECK_FALSE(raycast(target, {0, 5, 0}, {1, 0, 0}).has_value());
}
