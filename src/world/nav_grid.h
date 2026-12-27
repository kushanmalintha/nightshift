#pragma once

#include "world/collision.h"

#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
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

// Where guards can walk, as square cells seen from above, one on top of another where there
// is more than one floor (docs/DECISIONS.md D-046). Stairs join the floors. Doors do not
// block the grid: their cells are marked, and whoever searches it decides which doors can
// be passed.
class NavGrid {
public:
    // statics are the boxes that never move and doorways the closed doors. floorY is the
    // height used where none is given. With seeds, only cells that can be walked to from one
    // of them are kept, which drops the tops of ceilings and furniture.
    NavGrid(std::span<const Aabb> statics, std::span<const Aabb> doorways, float floorY,
            const NavSettings& settings, std::span<const glm::vec3> seeds = {});

    int width() const { return width_; } // columns along X
    int depth() const { return depth_; } // columns along Z
    std::size_t cellCount() const { return cells_.size(); }
    float floorY() const { return floorY_; }
    const NavSettings& settings() const { return settings_; }

    bool walkable(std::size_t cell) const { return cell < cells_.size(); }
    // The middle of a cell, at the height of its floor.
    glm::vec3 center(std::size_t cell) const;
    // The cell a position stands in: of its column, the one within a step of its height.
    std::optional<std::size_t> cellAt(const glm::vec3& position) const;
    // The closest cell about as high as the position, no further than maxDistance
    // horizontally.
    std::optional<std::size_t> nearestWalkable(const glm::vec3& position, float maxDistance) const;
    // The door a body standing in the middle of the cell would touch.
    std::optional<std::size_t> door(std::size_t cell) const;
    // The doorway a body standing here would touch.
    std::optional<std::size_t> doorAt(const glm::vec3& feet) const;
    std::optional<std::size_t> doorAt(float x, float z) const { return doorAt({x, floorY_, z}); }

    // Cells that can be stepped to from a cell, diagonals included.
    std::vector<std::size_t> neighbours(std::size_t cell) const;

    // The floor height a body at (x, z) would have, within a step of height, if there is
    // room for it there.
    std::optional<float> standAt(float x, float z, float height) const;
    std::optional<float> standAt(float x, float z) const { return standAt(x, z, floorY_); }

private:
    struct Cell {
        int x = 0;
        int z = 0;
        float height = 0.0f;
        int door = -1;
        std::array<std::int32_t, 8> links{-1, -1, -1, -1, -1, -1, -1, -1}; // per direction
    };

    // The column of a position, as an index into first_, if it is over the grid.
    std::optional<std::size_t> columnAt(float x, float z) const;
    bool roomAt(float x, float z, float floor, const std::vector<std::uint32_t>& near) const;
    void link();
    void keepReachable(std::span<const glm::vec3> seeds);

    NavSettings settings_;
    float floorY_;
    glm::vec3 origin_{}; // the corner with the smallest X and Z
    int width_ = 0;
    int depth_ = 0;
    std::vector<Aabb> statics_;
    std::vector<Aabb> doorways_;
    std::vector<std::vector<std::uint32_t>> near_; // per column, the boxes that matter to it
    std::vector<Cell> cells_;                      // column by column, lowest first
    std::vector<std::uint32_t> first_;             // per column, its first cell; one extra
};

} // namespace ns::world
