#include "game/awareness.h"

#include "core/angles.h"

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

std::vector<EdgeMarker> edgeMarkers(std::span<const ai::Guard> guards, const glm::vec3& eye,
                                    float yawDegrees, const glm::mat4& viewProjection,
                                    float rangeMetres) {
    std::vector<EdgeMarker> markers;
    for (const ai::Guard& guard : guards) {
        const ai::AlertState state = guard.state();
        const bool hunting =
            state == ai::AlertState::Alert || state == ai::AlertState::Searching;
        if (guard.out() ||
            (!hunting && guard.awareness() < guard.type().vision.noticeAt)) {
            continue;
        }
        const glm::vec3 middle =
            guard.capsule().feet + glm::vec3(0.0f, guard.type().height * 0.5f, 0.0f);
        const float metres = glm::length(middle - eye);
        if (metres > rangeMetres) {
            continue;
        }
        const glm::vec4 clip = viewProjection * glm::vec4(middle, 1.0f);
        if (clip.w > 0.0f && std::abs(clip.x) <= clip.w && std::abs(clip.y) <= clip.w) {
            continue; // on screen
        }
        const glm::vec3 to = middle - eye;
        const bool right =
            core::yawDifference(yawDegrees, core::yawOf(to.x, to.z)) >= 0.0f;
        markers.push_back({right, metres, state == ai::AlertState::Alert});
    }
    return markers;
}

std::vector<AwarenessMarker> cameraMarkers(const world::World& world,
                                           std::span<const ai::SecurityCamera> cameras,
                                           const glm::vec3& eye,
                                           const glm::mat4& viewProjection) {
    constexpr float above = 0.45f;
    std::vector<AwarenessMarker> markers;
    for (const ai::SecurityCamera& camera : cameras) {
        const bool detected = camera.alarmed();
        if (camera.disabled() || (!detected && camera.awareness() <= 0.0f)) {
            continue;
        }
        const glm::vec3 at = camera.position() + glm::vec3(0.0f, above, 0.0f);
        const glm::vec4 clip = viewProjection * glm::vec4(at, 1.0f);
        if (clip.w <= 0.0f) {
            continue;
        }
        const glm::vec2 position{clip.x / clip.w * 0.5f + 0.5f, 0.5f - clip.y / clip.w * 0.5f};
        // Under the lens, so that a ceiling does not count as in the way.
        if (position.x < 0.0f || position.x > 1.0f || position.y < 0.0f || position.y > 1.0f ||
            (!detected && world::blockedBetween(world.solids(), eye, camera.position()))) {
            continue;
        }
        markers.push_back({position, detected ? 1.0f : camera.awareness(), detected, !detected,
                           false});
    }
    return markers;
}

std::vector<AnchorMarker> anchorMarkers(const world::World& world,
                                        std::span<const world::Anchor> anchors,
                                        const glm::vec3& eye, const glm::mat4& viewProjection,
                                        float range, std::optional<std::size_t> aimed) {
    std::vector<AnchorMarker> markers;
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        const glm::vec3& at = anchors[i].position;
        if (glm::length(at - eye) > range || world::blockedBetween(world.solids(), eye, at)) {
            continue;
        }
        const glm::vec4 clip = viewProjection * glm::vec4(at, 1.0f);
        if (clip.w <= 0.0f) {
            continue;
        }
        const glm::vec2 position{clip.x / clip.w * 0.5f + 0.5f, 0.5f - clip.y / clip.w * 0.5f};
        if (position.x < 0.0f || position.x > 1.0f || position.y < 0.0f || position.y > 1.0f) {
            continue;
        }
        markers.push_back({position, aimed == i});
    }
    return markers;
}

} // namespace ns::game
