#pragma once

#include "world/collision.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ns::world {

// Who the grid is for: a cell is walkable if a body of this size can stand on it.
struct NavSettings {
    float cellSize = 0.5f;
    float radius = 0.3f;
    float height = 1.8f;
    float stepHeight = 0.3f; // ledges up to this high are walked onto
};

// Where on one floor a guard can walk, as square cells seen from above (docs/DECISIONS.md
// D-027). Doors do not block the grid: their cells are marked, and whoever searches it
// decides which doors can be passed.
class NavGrid {
public:
    // statics are the boxes that never move and doorways the closed doors. floorY is the
    // height of the floor the grid covers.
    NavGrid(std::span<const Aabb> statics, std::span<const Aabb> doorways, float floorY,
            const NavSettings& settings);

    int width() const { return width_; } // cells along X
    int depth() const { return depth_; } // cells along Z
    std::size_t cellCount() const { return cells_.size(); }
    float floorY() const { return floorY_; }
    const NavSettings& settings() const { return settings_; }

    bool walkable(std::size_t cell) const { return cells_[cell].walkable; }
    // The middle of a cell, at the height of its floor.
    glm::vec3 center(std::size_t cell) const;
    // The cell a position is in, if it is inside the grid.
    std::optional<std::size_t> cellAt(const glm::vec3& position) const;
    // The closest walkable cell, no further than maxDistance horizontally.
    std::optional<std::size_t> nearestWalkable(const glm::vec3& position, float maxDistance) const;
    // The door a body standing in the middle of the cell would touch.
    std::optional<std::size_t> door(std::size_t cell) const;
    // The doorway a body standing here would touch.
    std::optional<std::size_t> doorAt(float x, float z) const;

    // Walkable cells that can be stepped to from a walkable cell, diagonals included.
    std::vector<std::size_t> neighbours(std::size_t cell) const;

    // The floor height a body standing at (x, z) would have, if there is room for it.
    std::optional<float> standAt(float x, float z) const;

private:
    struct Cell {
        bool walkable = false;
        float height = 0.0f;
        int door = -1;
        unsigned links = 0; // one bit per direction
    };

    NavSettings settings_;
    float floorY_;
    glm::vec3 origin_{}; // the corner with the smallest X and Z
    int width_ = 0;
    int depth_ = 0;
    std::vector<Aabb> statics_;
    std::vector<Aabb> doorways_;
    std::vector<Cell> cells_;
};

} // namespace ns::world
