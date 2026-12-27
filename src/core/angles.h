#pragma once

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

// Compass directions on the ground. Yaw is in degrees: 0 looks towards +Z and it increases
// clockwise seen from above (the lookDegrees of docs/DATA_FORMATS.md section 7).
namespace ns::core {

// The level unit vector a yaw looks along.
inline glm::vec3 heading(float yawDegrees) {
    const float yaw = glm::radians(yawDegrees);
    return {-glm::sin(yaw), 0.0f, glm::cos(yaw)};
}

// The yaw that looks along (x, z). Zero for a zero vector.
inline float yawOf(float x, float z) {
    return x == 0.0f && z == 0.0f ? 0.0f : glm::degrees(glm::atan(-x, z));
}

// The shortest turn from one yaw to another, in [-180, 180).
inline float yawDifference(float from, float to) {
    float difference = glm::mod(to - from + 180.0f, 360.0f);
    if (difference < 0.0f) {
        difference += 360.0f;
    }
    return difference - 180.0f;
}

} // namespace ns::core
