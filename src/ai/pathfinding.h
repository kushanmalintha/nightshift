#pragma once

#include "world/nav_grid.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace ns::ai {

// Whether a path may go through a door (by its index in the world).
using DoorFilter = std::function<bool(std::size_t door)>;

// Whether a body can walk in a straight line from one point to another.
bool clearLine(const world::NavGrid& grid, const glm::vec3& from, const glm::vec3& to,
               const DoorFilter& passable);

// The shortest way from one point to another over the grid (A*), with needless corners taken
// out. The result lists the points to walk to in turn and ends at the goal, or at the closest
// standing room if the goal itself has none. Nothing if there is no way.
std::optional<std::vector<glm::vec3>> findPath(const world::NavGrid& grid, const glm::vec3& from,
                                               const glm::vec3& to, const DoorFilter& passable);

} // namespace ns::ai
