#pragma once

#include <glm/vec3.hpp>

// Where a sound seems to come from, and how loud it is from there. Needs no audio device.
namespace ns::audio {

// The ears: where they are and which way the head faces (yaw as in core::heading).
struct Listener {
    glm::vec3 position{};
    float yawDegrees = 0.0f;
};

struct StereoGain {
    float left = 0.0f;
    float right = 0.0f;
};

// 1 up to fullMetres, then falling with distance to nothing at rangeMetres.
float distanceGain(float metres, float fullMetres, float rangeMetres);

// Splits a source between the ears by the side it is on, keeping the total power the same.
// A source at the listener, straight ahead or straight behind is in the middle.
StereoGain panGain(const Listener& listener, const glm::vec3& source);

} // namespace ns::audio
