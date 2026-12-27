#include "game/look.h"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>

namespace ns::game {

glm::vec3 heading(float yawDegrees) {
    const float yaw = glm::radians(yawDegrees);
    return {-glm::sin(yaw), 0.0f, glm::cos(yaw)};
}

void Look::turn(const CameraSettings& settings, float dx, float dy) {
    yaw_ = std::fmod(yaw_ + dx * settings.mouseDegreesPerCount, 360.0f);
    const float sign = settings.invertY ? 1.0f : -1.0f;
    pitch_ = glm::clamp(pitch_ + dy * settings.mouseDegreesPerCount * sign,
                        -settings.pitchLimitDegrees, settings.pitchLimitDegrees);
}

glm::vec3 Look::direction() const {
    const float pitch = glm::radians(pitch_);
    const glm::vec3 flat = heading(yaw_);
    return {flat.x * glm::cos(pitch), glm::sin(pitch), flat.z * glm::cos(pitch)};
}

} // namespace ns::game
