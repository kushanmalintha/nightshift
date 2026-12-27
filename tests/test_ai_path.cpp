#include "ai/pathfinding.h"

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

using namespace ns;
using world::Aabb;

namespace {

const world::NavSettings settings{0.5f, 0.3f, 1.8f, 0.3f};
const ai::DoorFilter anyDoor = [](std::size_t) { return true; };
const ai::DoorFilter noDoor = [](std::size_t) { return false; };

Aabb box(const glm::vec3& centre, const glm::vec3& size) {
    return Aabb::fromCenter(centre, size);
}

std::vector<Aabb> floorOnly() {
    return {box({0, -0.15f, 0}, {20, 0.3f, 20})};
}

// A wall along X at z = 0 with a doorway at x = 0.
std::vector<Aabb> dividedFloor() {
    auto solids = floorOnly();
    solids.push_back(box({-5.35f, 1.5f, 0}, {9.3f, 3, 0.3f}));
    solids.push_back(box({5.35f, 1.5f, 0}, {9.3f, 3, 0.3f}));
    return solids;
}

const std::vector<Aabb> doorway{box({0, 1.1f, 0}, {1.4f, 2.2f, 0.15f})};

// Every stretch of the path has room for the body all the way.
void checkClear(const world::NavGrid& grid, glm::vec3 from, const std::vector<glm::vec3>& path) {
    for (const glm::vec3& point : path) {
        CHECK(ai::clearLine(grid, from, point, anyDoor));
        from = point;
    }
}

float length(glm::vec3 from, const std::vector<glm::vec3>& path) {
    float total = 0.0f;
    for (const glm::vec3& point : path) {
        total += std::hypot(point.x - from.x, point.z - from.z);
        from = point;
    }
    return total;
}

} // namespace

TEST_CASE("across open floor the path is one straight line") {
    const world::NavGrid grid(floorOnly(), {}, 0.0f, settings);
    const glm::vec3 from{-6, 0, -3};
    const glm::vec3 to{5.2f, 0, 4.1f};

    const auto path = ai::findPath(grid, from, to, anyDoor);
    REQUIRE(path);
    REQUIRE(path->size() == 1);
    CHECK(path->back().x == doctest::Approx(to.x));
    CHECK(path->back().z == doctest::Approx(to.z));
}

TEST_CASE("the path goes round an obstacle and stays short") {
    auto solids = floorOnly();
    solids.push_back(box({0, 1.5f, 0}, {1, 3, 8}));
    const world::NavGrid grid(solids, {}, 0.0f, settings);
    const glm::vec3 from{-4, 0, 0};

    const auto path = ai::findPath(grid, from, {4, 0, 0}, anyDoor);
    REQUIRE(path);
    CHECK(path->size() >= 2);
    checkClear(grid, from, *path);
    // Round one end of the wall: a little over two hypotenuses to the corners at z = 4.3.
    CHECK(length(from, *path) > 11.0f);
    CHECK(length(from, *path) < 13.0f);
}

TEST_CASE("a door is a way through only if it may be passed") {
    const world::NavGrid grid(dividedFloor(), doorway, 0.0f, settings);
    const glm::vec3 from{3, 0, 3};
    const glm::vec3 to{3, 0, -3};

    const auto open = ai::findPath(grid, from, to, anyDoor);
    REQUIRE(open);
    checkClear(grid, from, *open);
    CHECK_FALSE(ai::findPath(grid, from, to, noDoor).has_value());
}

TEST_CASE("a goal nothing can stand on is approached as closely as possible") {
    auto solids = floorOnly();
    solids.push_back(box({4, 0.5f, 0}, {0.6f, 1, 0.6f}));
    const world::NavGrid grid(solids, {}, 0.0f, settings);

    const auto path = ai::findPath(grid, {-4, 0, 0}, {4, 0, 0}, anyDoor);
    REQUIRE(path);
    CHECK(std::hypot(path->back().x - 4.0f, path->back().z) < 1.0f);
}

TEST_CASE("there is no path to or from nowhere") {
    const world::NavGrid grid(floorOnly(), {}, 0.0f, settings);
    CHECK_FALSE(ai::findPath(grid, {0, 0, 0}, {50, 0, 0}, anyDoor).has_value());
    CHECK_FALSE(ai::findPath(grid, {50, 0, 0}, {0, 0, 0}, anyDoor).has_value());
}
