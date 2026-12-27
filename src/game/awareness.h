#pragma once

#include "ai/guard.h"
#include "game/hud_state.h"
#include "world/world.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <span>
#include <vector>

namespace ns::game {

// The rings to draw for a camera at eye. A guard has one while it is aware of something,
// and it is on screen. An unaware guard has none. One that is aware of the player, whether
// searching, alerted or having seen enough to stop for, shows through walls and from any
// distance.
std::vector<AwarenessMarker> awarenessMarkers(const world::World& world,
                                              std::span<const ai::Guard> guards,
                                              const glm::vec3& eye,
                                              const glm::mat4& viewProjection,
                                              const MarkerSettings& settings, float alpha);

} // namespace ns::game
