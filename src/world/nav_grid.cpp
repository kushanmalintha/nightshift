#include "world/nav_grid.h"

#include <glm/common.hpp>

#include <algorithm>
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

constexpr float tolerance = 1e-3f;
constexpr float feetSlack = 0.1f;  // beyond a step, that feet may be off their cell
constexpr float snapHeight = 1.5f; // how far off in height a nearest cell may be
constexpr float heightCost = 2.0f; // a metre up or down counts as this far

} // namespace

NavGrid::NavGrid(std::span<const Aabb> statics, std::span<const Aabb> doorways, float floorY,
                 const NavSettings& settings, std::span<const glm::vec3> seeds)
    : settings_(settings),
      floorY_(floorY),
      statics_(statics.begin(), statics.end()),
      doorways_(doorways.begin(), doorways.end()) {
    if (statics_.empty()) {
        first_.assign(1, 0);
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
    const auto columns = static_cast<std::size_t>(width_) * static_cast<std::size_t>(depth_);

    // Sort the boxes into the columns they can matter to, so each question looks at few.
    near_.resize(columns);
    const float reach = settings_.radius;
    for (std::size_t i = 0; i < statics_.size(); ++i) {
        const Aabb& box = statics_[i];
        const auto clampX = [this](float v) { return std::clamp(static_cast<int>(v), 0, width_ - 1); };
        const auto clampZ = [this](float v) { return std::clamp(static_cast<int>(v), 0, depth_ - 1); };
        const int x0 = clampX(std::floor((box.min.x - reach - origin_.x) / size));
        const int x1 = clampX(std::floor((box.max.x + reach - origin_.x) / size));
        const int z0 = clampZ(std::floor((box.min.z - reach - origin_.z) / size));
        const int z1 = clampZ(std::floor((box.max.z + reach - origin_.z) / size));
        for (int z = z0; z <= z1; ++z) {
            for (int x = x0; x <= x1; ++x) {
                near_[static_cast<std::size_t>(z * width_ + x)].push_back(
                    static_cast<std::uint32_t>(i));
            }
        }
    }

    // In each column, one cell for every surface with room to stand on it.
    first_.reserve(columns + 1);
    std::vector<float> tops;
    for (std::size_t column = 0; column < columns; ++column) {
        first_.push_back(static_cast<std::uint32_t>(cells_.size()));
        const int x = static_cast<int>(column) % width_;
        const int z = static_cast<int>(column) / width_;
        const float middleX = origin_.x + (static_cast<float>(x) + 0.5f) * size;
        const float middleZ = origin_.z + (static_cast<float>(z) + 0.5f) * size;

        tops.clear();
        for (const std::uint32_t i : near_[column]) {
            const Aabb& box = statics_[i];
            if (middleX >= box.min.x && middleX <= box.max.x && middleZ >= box.min.z &&
                middleZ <= box.max.z) {
                tops.push_back(box.max.y);
            }
        }
        std::sort(tops.begin(), tops.end());
        for (std::size_t t = 0; t < tops.size(); ++t) {
            // A surface just under another is not stood on: the upper one is.
            if (t + 1 < tops.size() && tops[t + 1] - tops[t] <= settings_.stepHeight + tolerance) {
                continue;
            }
            if (!roomAt(middleX, middleZ, tops[t], near_[column])) {
                continue;
            }
            Cell cell;
            cell.x = x;
            cell.z = z;
            cell.height = tops[t];
            if (const auto door = doorAt({middleX, tops[t], middleZ})) {
                cell.door = static_cast<int>(*door);
            }
            cells_.push_back(cell);
        }
    }
    first_.push_back(static_cast<std::uint32_t>(cells_.size()));
    link();
    if (!seeds.empty()) {
        keepReachable(seeds);
    }
}

// A link needs room half way too, so nothing thinner than a cell is stepped through, and
// each half must be a step that can be taken: on stairs a whole cell climbs more than one.
// A diagonal also needs cells beside it, so corners are not cut.
void NavGrid::link() {
    const float size = settings_.cellSize;
    const float step = settings_.stepHeight + tolerance;
    const auto cellNear = [this, step](int x, int z, float height) {
        if (x < 0 || z < 0 || x >= width_ || z >= depth_) {
            return false;
        }
        const auto column = static_cast<std::size_t>(z * width_ + x);
        for (std::uint32_t i = first_[column]; i < first_[column + 1]; ++i) {
            if (std::abs(cells_[i].height - height) <= step) {
                return true;
            }
        }
        return false;
    };
    for (std::size_t index = 0; index < cells_.size(); ++index) {
        const glm::vec3 middle = center(index);
        for (std::size_t d = 0; d < directions.size(); ++d) {
            const auto [dx, dz] = directions[d];
            const int x = cells_[index].x + dx;
            const int z = cells_[index].z + dz;
            if (x < 0 || z < 0 || x >= width_ || z >= depth_) {
                continue;
            }
            if (dx != 0 && dz != 0 &&
                (!cellNear(cells_[index].x + dx, cells_[index].z, middle.y) ||
                 !cellNear(cells_[index].x, cells_[index].z + dz, middle.y))) {
                continue;
            }
            const auto halfway = standAt(middle.x + 0.5f * size * static_cast<float>(dx),
                                         middle.z + 0.5f * size * static_cast<float>(dz),
                                         middle.y);
            if (!halfway) {
                continue;
            }
            const auto column = static_cast<std::size_t>(z * width_ + x);
            for (std::uint32_t i = first_[column]; i < first_[column + 1]; ++i) {
                if (std::abs(cells_[i].height - *halfway) <= step) {
                    cells_[index].links[d] = static_cast<std::int32_t>(i);
                }
            }
        }
    }
}

void NavGrid::keepReachable(std::span<const glm::vec3> seeds) {
    std::vector<bool> reached(cells_.size(), false);
    std::vector<std::size_t> open;
    const auto visit = [&](std::size_t cell) {
        if (!reached[cell]) {
            reached[cell] = true;
            open.push_back(cell);
        }
    };
    for (const glm::vec3& seed : seeds) {
        if (const auto cell = nearestWalkable(seed, settings_.cellSize * 2.0f)) {
            visit(*cell);
        }
    }
    while (!open.empty()) {
        const std::size_t cell = open.back();
        open.pop_back();
        for (const std::int32_t next : cells_[cell].links) {
            if (next >= 0) {
                visit(static_cast<std::size_t>(next));
            }
        }
    }

    std::vector<std::int32_t> moved(cells_.size(), -1);
    std::vector<Cell> kept;
    std::vector<std::uint32_t> first;
    first.reserve(first_.size());
    for (std::size_t column = 0; column + 1 < first_.size(); ++column) {
        first.push_back(static_cast<std::uint32_t>(kept.size()));
        for (std::uint32_t i = first_[column]; i < first_[column + 1]; ++i) {
            if (reached[i]) {
                moved[i] = static_cast<std::int32_t>(kept.size());
                kept.push_back(cells_[i]);
            }
        }
    }
    first.push_back(static_cast<std::uint32_t>(kept.size()));
    for (Cell& cell : kept) {
        for (std::int32_t& next : cell.links) {
            next = next >= 0 ? moved[static_cast<std::size_t>(next)] : -1;
        }
    }
    cells_ = std::move(kept);
    first_ = std::move(first);
}

glm::vec3 NavGrid::center(std::size_t cell) const {
    const Cell& it = cells_[cell];
    return {origin_.x + (static_cast<float>(it.x) + 0.5f) * settings_.cellSize, it.height,
            origin_.z + (static_cast<float>(it.z) + 0.5f) * settings_.cellSize};
}

std::optional<std::size_t> NavGrid::columnAt(float x, float z) const {
    const int cellX = static_cast<int>(std::floor((x - origin_.x) / settings_.cellSize));
    const int cellZ = static_cast<int>(std::floor((z - origin_.z) / settings_.cellSize));
    if (cellX < 0 || cellZ < 0 || cellX >= width_ || cellZ >= depth_) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(cellZ * width_ + cellX);
}

std::optional<std::size_t> NavGrid::cellAt(const glm::vec3& position) const {
    const auto column = columnAt(position.x, position.z);
    if (!column) {
        return std::nullopt;
    }
    std::optional<std::size_t> found;
    float nearest = settings_.stepHeight + feetSlack;
    for (std::uint32_t i = first_[*column]; i < first_[*column + 1]; ++i) {
        const float off = std::abs(cells_[i].height - position.y);
        if (off <= nearest) {
            nearest = off;
            found = i;
        }
    }
    return found;
}

std::optional<std::size_t> NavGrid::nearestWalkable(const glm::vec3& position,
                                                    float maxDistance) const {
    std::optional<std::size_t> found;
    float best = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < cells_.size(); ++i) {
        const float off = std::abs(cells_[i].height - position.y);
        if (off > snapHeight) {
            continue;
        }
        const glm::vec3 middle = center(i);
        const float distance = std::hypot(middle.x - position.x, middle.z - position.z);
        const float cost = distance + heightCost * off;
        if (distance <= maxDistance && cost <= best) {
            best = cost;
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

std::optional<std::size_t> NavGrid::doorAt(const glm::vec3& feet) const {
    for (std::size_t i = 0; i < doorways_.size(); ++i) {
        const Aabb& doorway = doorways_[i];
        const bool level = doorway.min.y < feet.y + settings_.height &&
                           doorway.max.y > feet.y + settings_.stepHeight;
        if (level && footprintDistance(doorway, feet.x, feet.z) < settings_.radius) {
            return i;
        }
    }
    return std::nullopt;
}

std::vector<std::size_t> NavGrid::neighbours(std::size_t cell) const {
    std::vector<std::size_t> result;
    result.reserve(directions.size());
    for (const std::int32_t next : cells_[cell].links) {
        if (next >= 0) {
            result.push_back(static_cast<std::size_t>(next));
        }
    }
    return result;
}

bool NavGrid::roomAt(float x, float z, float floor,
                     const std::vector<std::uint32_t>& near) const {
    for (const std::uint32_t i : near) {
        const Aabb& box = statics_[i];
        const bool atBodyHeight = box.max.y > floor + settings_.stepHeight + tolerance &&
                                  box.min.y < floor + settings_.height;
        if (atBodyHeight && footprintDistance(box, x, z) < settings_.radius - tolerance) {
            return false;
        }
    }
    return true;
}

std::optional<float> NavGrid::standAt(float x, float z, float height) const {
    const auto column = columnAt(x, z);
    if (!column) {
        return std::nullopt;
    }
    // The floor: the highest top under the point that is within a step of the height.
    std::optional<float> floor;
    for (const std::uint32_t i : near_[*column]) {
        const Aabb& box = statics_[i];
        const bool under = x >= box.min.x && x <= box.max.x && z >= box.min.z && z <= box.max.z;
        if (under && std::abs(box.max.y - height) <= settings_.stepHeight + tolerance &&
            (!floor || box.max.y > *floor)) {
            floor = box.max.y;
        }
    }
    if (!floor || !roomAt(x, z, *floor, near_[*column])) {
        return std::nullopt;
    }
    return floor;
}

} // namespace ns::world
