#include "world/nav_grid.h"

#include <doctest/doctest.h>

#include <vector>

using namespace ns::world;

namespace {

const NavSettings settings{0.5f, 0.3f, 1.8f, 0.3f};

Aabb box(const glm::vec3& centre, const glm::vec3& size) {
    return Aabb::fromCenter(centre, size);
}

// A 10 x 10 floor with its top at y = 0.
std::vector<Aabb> floorOnly() {
    return {box({0, -0.15f, 0}, {10, 0.3f, 10})};
}

bool walkableAt(const NavGrid& grid, float x, float z) {
    const auto cell = grid.cellAt({x, 0, z});
    return cell && grid.walkable(*cell);
}

} // namespace

TEST_CASE("an open floor is walkable and nothing beyond it is") {
    const NavGrid grid(floorOnly(), {}, 0.0f, settings);

    CHECK(grid.width() == 20);
    CHECK(grid.depth() == 20);
    for (std::size_t i = 0; i < grid.cellCount(); ++i) {
        CHECK(grid.walkable(i));
        CHECK(grid.center(i).y == 0.0f);
    }
    CHECK_FALSE(grid.cellAt({6, 0, 0}).has_value());
    CHECK_FALSE(grid.standAt(6, 0).has_value());
}

TEST_CASE("cells too close to a wall are not walkable") {
    auto solids = floorOnly();
    solids.push_back(box({0, 1.5f, 0}, {0.3f, 3, 10}));
    const NavGrid grid(solids, {}, 0.0f, settings);

    CHECK_FALSE(walkableAt(grid, 0.25f, 0.25f)); // 0.1 m from the face
    CHECK(walkableAt(grid, 0.75f, 0.25f));
    CHECK(walkableAt(grid, -0.75f, 0.25f));
}

TEST_CASE("desks and low ducts block, small steps and high ceilings do not") {
    auto solids = floorOnly();
    solids.push_back(box({-3, 0.76f, 0}, {1.8f, 0.08f, 0.9f})); // desk top
    solids.push_back(box({0, 1.6f, 0}, {0.8f, 0.6f, 2}));       // duct, 1.3 m clear
    solids.push_back(box({3, 0.1f, 0}, {1, 0.2f, 1}));          // a low step
    solids.push_back(box({0, 3.15f, 0}, {10, 0.3f, 10}));       // ceiling
    const NavGrid grid(solids, {}, 0.0f, settings);

    CHECK_FALSE(walkableAt(grid, -3.0f, 0.0f));
    CHECK_FALSE(walkableAt(grid, 0.0f, 0.0f));
    CHECK(walkableAt(grid, 3.0f, 0.0f));
    CHECK(grid.standAt(3.0f, 0.0f) == doctest::Approx(0.2f));
    CHECK(walkableAt(grid, 0.0f, 3.0f));
}

TEST_CASE("cells in a doorway are marked with their door") {
    auto solids = floorOnly();
    solids.push_back(box({-2.85f, 1.5f, 0}, {4.3f, 3, 0.3f}));
    solids.push_back(box({2.85f, 1.5f, 0}, {4.3f, 3, 0.3f}));
    const std::vector<Aabb> doors{box({0, 1.1f, 0}, {1.4f, 2.2f, 0.15f})};
    const NavGrid grid(solids, doors, 0.0f, settings);

    const auto inside = grid.cellAt({0.1f, 0, 0.1f});
    REQUIRE(inside);
    CHECK(grid.walkable(*inside));
    CHECK(grid.door(*inside) == std::size_t{0});
    CHECK_FALSE(grid.door(*grid.cellAt({0, 0, 2})).has_value());
}

TEST_CASE("diagonal steps do not cut corners and thin walls are not stepped through") {
    auto solids = floorOnly();
    solids.push_back(box({0, 1.5f, 0}, {0.02f, 3, 10})); // thinner than any cell gap
    const NavSettings slim{0.5f, 0.1f, 1.8f, 0.3f};
    const NavGrid grid(solids, {}, 0.0f, slim);

    for (std::size_t cell = 0; cell < grid.cellCount(); ++cell) {
        if (!grid.walkable(cell)) {
            continue;
        }
        for (const std::size_t next : grid.neighbours(cell)) {
            CHECK(grid.center(cell).x * grid.center(next).x > 0.0f);
        }
    }
}

TEST_CASE("the nearest walkable cell is found within the given distance") {
    auto solids = floorOnly();
    solids.push_back(box({0, 1.5f, 0}, {1, 3, 1}));
    const NavGrid grid(solids, {}, 0.0f, settings);

    const auto found = grid.nearestWalkable({0, 0, 0}, 2.0f);
    REQUIRE(found);
    CHECK(grid.walkable(*found));
    CHECK_FALSE(grid.nearestWalkable({0, 0, 0}, 0.3f).has_value());
}
