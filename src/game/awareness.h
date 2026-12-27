#pragma once

#include "ai/camera.h"
#include "ai/guard.h"
#include "game/hud_state.h"
#include "world/world.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <optional>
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

// Markers for the guards within rangeMetres that are aware of the player and not on screen.
std::vector<EdgeMarker> edgeMarkers(std::span<const ai::Guard> guards, const glm::vec3& eye,
                                    float yawDegrees, const glm::mat4& viewProjection,
                                    float rangeMetres);

// Rings for the cameras that are making the player out, on the same terms as for guards.
std::vector<AwarenessMarker> cameraMarkers(const world::World& world,
                                           std::span<const ai::SecurityCamera> cameras,
                                           const glm::vec3& eye, const glm::mat4& viewProjection);

// Rings on the grappling anchors in sight and within range of the hook.
std::vector<AnchorMarker> anchorMarkers(const world::World& world,
                                        std::span<const world::Anchor> anchors,
                                        const glm::vec3& eye, const glm::mat4& viewProjection,
                                        float range, std::optional<std::size_t> aimed);

} // namespace ns::game
