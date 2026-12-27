#include "audio/spatial.h"

#include "core/angles.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>

namespace ns::audio {

float distanceGain(float metres, float fullMetres, float rangeMetres) {
    if (metres >= rangeMetres) {
        return 0.0f;
    }
    if (metres <= fullMetres) {
        return 1.0f;
    }
    const float along = (metres - fullMetres) / (rangeMetres - fullMetres);
    return fullMetres / metres * (1.0f - along * along);
}

StereoGain panGain(const Listener& listener, const glm::vec3& source) {
    const glm::vec3 to = source - listener.position;
    const float flat = std::hypot(to.x, to.z);
    const glm::vec3 right = core::heading(listener.yawDegrees + 90.0f);
    const float side = flat > 1e-3f ? (to.x * right.x + to.z * right.z) / flat : 0.0f;
    const float angle = (side + 1.0f) * glm::quarter_pi<float>();
    return {std::cos(angle), std::sin(angle)};
}

} // namespace ns::audio
