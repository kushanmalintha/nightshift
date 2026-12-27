#include "game/awareness.h"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace ns::game {

std::vector<AwarenessMarker> awarenessMarkers(const world::World& world,
                                              std::span<const ai::Guard> guards,
                                              const glm::vec3& eye,
                                              const glm::mat4& viewProjection,
                                              const MarkerSettings& settings, float alpha) {
    std::vector<AwarenessMarker> markers;
    for (const ai::Guard& guard : guards) {
        if (guard.condition() != ai::GuardCondition::Awake) {
            continue; // being taken down, or out of it
        }
        const ai::AlertState state = guard.state();
        const bool detected = state == ai::AlertState::Alert;
        const bool searching = state == ai::AlertState::Searching;
        const bool attending = state == ai::AlertState::Suspicious;
        if (guard.awareness() <= 0.0f && !detected && !searching && !attending) {
            continue;
        }
        const glm::vec3 above =
            guard.pose(alpha).feet +
            glm::vec3(0.0f, guard.type().height + settings.aboveHeadMetres, 0.0f);
        // Aware of the player: hunting, or it has seen enough to stop for.
        const bool aware =
            detected || searching || guard.awareness() >= guard.type().vision.noticeAt;
        if (!aware && (glm::length(above - eye) > settings.rangeMetres ||
                       world::blockedBetween(world.solids(), eye, above))) {
            continue;
        }
        const glm::vec4 clip = viewProjection * glm::vec4(above, 1.0f);
        if (clip.w <= 0.0f) {
            continue; // behind the camera
        }
        const glm::vec2 position{clip.x / clip.w * 0.5f + 0.5f, 0.5f - clip.y / clip.w * 0.5f};
        if (position.x < 0.0f || position.x > 1.0f || position.y < 0.0f || position.y > 1.0f) {
            continue;
        }
        const float fill = detected || searching ? 1.0f : guard.awareness();
        markers.push_back({position, fill, detected, attending, searching});
    }
    return markers;
}

} // namespace ns::game
