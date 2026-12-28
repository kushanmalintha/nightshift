#pragma once

#include "core/angles.h"

#include <glm/vec3.hpp>

namespace ns::game {

struct CameraSettings {
    float fovDegrees = 0.0f; // vertical
    float mouseDegreesPerCount = 0.0f;
    bool invertY = false;
    float pitchLimitDegrees = 0.0f;
    float flySpeed = 0.0f; // free camera
    float flyFastMultiplier = 1.0f;
};

using core::heading;

// Where a player or camera is looking.
class Look {
public:
    explicit Look(float yawDegrees, float pitchDegrees = 0.0f)
        : yaw_(yawDegrees), pitch_(pitchDegrees) {}

    // Mouse movement in counts: x to the right, y downwards.
    void turn(const CameraSettings& settings, float dx, float dy);

    glm::vec3 direction() const;
    float yawDegrees() const { return yaw_; }
    float pitchDegrees() const { return pitch_; }

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(yaw_, pitch_);
    }

private:
    float yaw_;
    float pitch_;
};

} // namespace ns::game
