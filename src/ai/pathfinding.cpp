#include "ai/pathfinding.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <tuple>

namespace ns::ai {
namespace {

// How far from a start or goal to look for a cell to begin or end on.
constexpr float snapCells = 2.0f;
// How many cells ahead smoothing looks for a straight line, so long paths stay cheap.
constexpr std::size_t smoothAhead = 40;

float flatDistance(const glm::vec3& a, const glm::vec3& b) {
    return std::hypot(b.x - a.x, b.z - a.z);
}

float distance(const glm::vec3& a, const glm::vec3& b) {
    return std::hypot(b.x - a.x, b.y - a.y, b.z - a.z);
}

// Cell centres from start to goal, or empty if they are not connected.
std::vector<std::size_t> searchCells(const world::NavGrid& grid, std::size_t start,
                                     std::size_t goal, const DoorFilter& passable) {
    constexpr auto none = std::numeric_limits<std::size_t>::max();
    std::vector<float> cost(grid.cellCount(), std::numeric_limits<float>::max());
    std::vector<std::size_t> from(grid.cellCount(), none);
    std::vector<bool> done(grid.cellCount(), false);

    // Ordered by estimate, then distance left, then index, so ties always break the same way.
    using Entry = std::tuple<float, float, std::size_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    const glm::vec3 target = grid.center(goal);
    cost[start] = 0.0f;
    open.emplace(distance(grid.center(start), target), distance(grid.center(start), target),
                 start);

    while (!open.empty()) {
        const std::size_t cell = std::get<2>(open.top());
        open.pop();
        if (done[cell]) {
            continue;
        }
        done[cell] = true;
        if (cell == goal) {
            break;
        }
        for (const std::size_t next : grid.neighbours(cell)) {
            const auto door = grid.door(next);
            if (done[next] || (door && !passable(*door))) {
                continue;
            }
            const float total = cost[cell] + distance(grid.center(cell), grid.center(next));
            if (total < cost[next]) {
                cost[next] = total;
                from[next] = cell;
                const float left = distance(grid.center(next), target);
                open.emplace(total + left, left, next);
            }
        }
    }

    std::vector<std::size_t> cells;
    if (!done[goal]) {
        return cells;
    }
    for (std::size_t cell = goal; cell != none; cell = from[cell]) {
        cells.push_back(cell);
    }
    std::reverse(cells.begin(), cells.end());
    return cells;
}

} // namespace

bool clearLine(const world::NavGrid& grid, const glm::vec3& from, const glm::vec3& to,
               const DoorFilter& passable) {
    const float length = flatDistance(from, to);
    const int samples = std::max(1, static_cast<int>(std::ceil(length * 4.0f /
                                                               grid.settings().cellSize)));
    float height = from.y;
    for (int i = 1; i <= samples; ++i) {
        const float share = static_cast<float>(i) / static_cast<float>(samples);
        const float x = from.x + (to.x - from.x) * share;
        const float z = from.z + (to.z - from.z) * share;
        const auto floor = grid.standAt(x, z, height);
        if (!floor) {
            return false;
        }
        height = *floor;
        if (const auto door = grid.doorAt({x, height, z}); door && !passable(*door)) {
            return false;
        }
    }
    // Under or over the point is not at it.
    return std::abs(height - to.y) <= grid.settings().stepHeight + 1e-3f;
}

std::optional<std::vector<glm::vec3>> findPath(const world::NavGrid& grid, const glm::vec3& from,
                                               const glm::vec3& to, const DoorFilter& passable) {
    const float reach = grid.settings().cellSize * snapCells;
    const auto snap = [&](const glm::vec3& position) {
        const auto cell = grid.cellAt(position);
        return cell && grid.walkable(*cell) ? cell : grid.nearestWalkable(position, reach);
    };
    const auto start = snap(from);
    const auto goal = snap(to);
    if (!start || !goal) {
        return std::nullopt;
    }
    const std::vector<std::size_t> cells = searchCells(grid, *start, *goal, passable);
    if (cells.empty()) {
        return std::nullopt;
    }

    // From, the cells in between, and the goal. The cells at the two ends are kept as
    // fallbacks for when the exact points cannot be reached in a straight line.
    std::vector<glm::vec3> points{from};
    for (const std::size_t cell : cells) {
        points.push_back(grid.center(cell));
    }
    if (const auto floor = grid.standAt(to.x, to.z, to.y)) {
        points.push_back({to.x, *floor, to.z});
    }

    std::vector<glm::vec3> path;
    for (std::size_t anchor = 0; anchor + 1 < points.size();) {
        std::size_t next = std::min(points.size() - 1, anchor + smoothAhead);
        while (next > anchor + 1 && !clearLine(grid, points[anchor], points[next], passable)) {
            --next;
        }
        path.push_back(points[next]);
        anchor = next;
    }
    return path;
}

} // namespace ns::ai
