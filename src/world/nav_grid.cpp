#include "world/nav_grid.h"

#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace ns::world {
namespace {

struct Offset {
    int x;
    int z;
};

// Straight directions first, then diagonals.
constexpr std::array<Offset, 8> directions{{{1, 0}, {-1, 0}, {0, 1}, {0, -1},
                                            {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};

} // namespace

NavGrid::NavGrid(std::span<const Aabb> statics, std::span<const Aabb> doorways, float floorY,
                 const NavSettings& settings)
    : settings_(settings),
      floorY_(floorY),
      statics_(statics.begin(), statics.end()),
      doorways_(doorways.begin(), doorways.end()) {
    if (statics_.empty()) {
        return;
    }
    glm::vec3 low(std::numeric_limits<float>::max());
    glm::vec3 high(std::numeric_limits<float>::lowest());
    for (const Aabb& box : statics_) {
        low = glm::min(low, box.min);
        high = glm::max(high, box.max);
    }
    origin_ = {low.x, floorY, low.z};
    const float size = settings_.cellSize;
    width_ = std::max(1, static_cast<int>(std::ceil((high.x - low.x) / size)));
    depth_ = std::max(1, static_cast<int>(std::ceil((high.z - low.z) / size)));
    cells_.resize(static_cast<std::size_t>(width_) * static_cast<std::size_t>(depth_));

    for (std::size_t i = 0; i < cells_.size(); ++i) {
        const glm::vec3 middle = center(i);
        if (const auto height = standAt(middle.x, middle.z)) {
            cells_[i].walkable = true;
            cells_[i].height = *height;
            if (const auto door = doorAt(middle.x, middle.z)) {
                cells_[i].door = static_cast<int>(*door);
            }
        }
    }

    // A link needs room half way too, so nothing thinner than a cell is stepped through.
    // A diagonal also needs both cells beside it, so corners are not cut.
    const auto at = [this](int x, int z) -> const Cell* {
        if (x < 0 || z < 0 || x >= width_ || z >= depth_) {
            return nullptr;
        }
        return &cells_[static_cast<std::size_t>(z * width_ + x)];
    };
    for (int z = 0; z < depth_; ++z) {
        for (int x = 0; x < width_; ++x) {
            const auto index = static_cast<std::size_t>(z * width_ + x);
            if (!cells_[index].walkable) {
                continue;
            }
            for (std::size_t d = 0; d < directions.size(); ++d) {
                const auto [dx, dz] = directions[d];
                const Cell* to = at(x + dx, z + dz);
                if (to == nullptr || !to->walkable ||
                    std::abs(to->height - cells_[index].height) > settings_.stepHeight) {
                    continue;
                }
                if (dx != 0 && dz != 0) {
                    const Cell* besideX = at(x + dx, z);
                    const Cell* besideZ = at(x, z + dz);
                    if (besideX == nullptr || besideZ == nullptr || !besideX->walkable ||
                        !besideZ->walkable) {
                        continue;
                    }
                }
                const glm::vec3 middle = center(index);
                if (!standAt(middle.x + 0.5f * size * static_cast<float>(dx),
                             middle.z + 0.5f * size * static_cast<float>(dz))) {
                    continue;
                }
                cells_[index].links |= 1u << d;
            }
        }
    }
}

glm::vec3 NavGrid::center(std::size_t cell) const {
    const auto x = static_cast<float>(cell % static_cast<std::size_t>(width_));
    const auto z = static_cast<float>(cell / static_cast<std::size_t>(width_));
    const float height = cells_[cell].walkable ? cells_[cell].height : floorY_;
    return {origin_.x + (x + 0.5f) * settings_.cellSize, height,
            origin_.z + (z + 0.5f) * settings_.cellSize};
}

std::optional<std::size_t> NavGrid::cellAt(const glm::vec3& position) const {
    const int x = static_cast<int>(std::floor((position.x - origin_.x) / settings_.cellSize));
    const int z = static_cast<int>(std::floor((position.z - origin_.z) / settings_.cellSize));
    if (x < 0 || z < 0 || x >= width_ || z >= depth_) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(z * width_ + x);
}

std::optional<std::size_t> NavGrid::nearestWalkable(const glm::vec3& position,
                                                    float maxDistance) const {
    std::optional<std::size_t> found;
    float nearest = maxDistance;
    for (std::size_t i = 0; i < cells_.size(); ++i) {
        if (!cells_[i].walkable) {
            continue;
        }
        const glm::vec3 middle = center(i);
        const float distance = std::hypot(middle.x - position.x, middle.z - position.z);
        if (distance <= nearest) {
            nearest = distance;
            found = i;
        }
    }
    return found;
}

std::optional<std::size_t> NavGrid::door(std::size_t cell) const {
    if (cells_[cell].door < 0) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(cells_[cell].door);
}

std::optional<std::size_t> NavGrid::doorAt(float x, float z) const {
    for (std::size_t i = 0; i < doorways_.size(); ++i) {
        const Aabb& doorway = doorways_[i];
        const bool sameFloor = doorway.min.y < floorY_ + settings_.height &&
                               doorway.max.y > floorY_ + settings_.stepHeight;
        if (sameFloor && footprintDistance(doorway, x, z) < settings_.radius) {
            return i;
        }
    }
    return std::nullopt;
}

std::vector<std::size_t> NavGrid::neighbours(std::size_t cell) const {
    std::vector<std::size_t> result;
    result.reserve(directions.size());
    for (std::size_t d = 0; d < directions.size(); ++d) {
        if ((cells_[cell].links & (1u << d)) != 0) {
            const auto [dx, dz] = directions[d];
            result.push_back(static_cast<std::size_t>(static_cast<int>(cell) + dz * width_ + dx));
        }
    }
    return result;
}

std::optional<float> NavGrid::standAt(float x, float z) const {
    // The floor: the highest top under the point that is within a step of this storey.
    std::optional<float> floor;
    for (const Aabb& box : statics_) {
        const bool under = x >= box.min.x && x <= box.max.x && z >= box.min.z && z <= box.max.z;
        if (under && std::abs(box.max.y - floorY_) <= settings_.stepHeight + 1e-3f &&
            (!floor || box.max.y > *floor)) {
            floor = box.max.y;
        }
    }
    if (!floor) {
        return std::nullopt;
    }
    for (const Aabb& box : statics_) {
        const bool atBodyHeight = box.max.y > *floor + settings_.stepHeight + 1e-3f &&
                                  box.min.y < *floor + settings_.height;
        if (atBodyHeight && footprintDistance(box, x, z) < settings_.radius - 1e-3f) {
            return std::nullopt;
        }
    }
    return floor;
}

} // namespace ns::world
