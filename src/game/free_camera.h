#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace ns::game {

struct CameraSettings {
    float fovDegrees = 0.0f; // vertical
    float eyeHeight = 0.0f;
    float mouseDegreesPerCount = 0.0f;
    bool invertY = false;
    float pitchLimitDegrees = 0.0f;
    float flySpeed = 0.0f;
    float flyFastMultiplier = 1.0f;
};

// What the movement keys ask for, each from -1 to 1.
struct MoveInput {
    float forward = 0.0f;
    float right = 0.0f;
    float up = 0.0f;
    bool fast = false;
};

// A camera that flies through walls. Yaw 0 faces +Z and increases clockwise seen from above
// (turning right), as in docs/DATA_FORMATS.md.
class FreeCamera {
public:
    FreeCamera(const CameraSettings& settings, const glm::vec3& position, float yawDegrees);

    // Mouse movement in counts: x to the right, y downwards. Applied at once, every frame.
    void look(float dx, float dy);

    // One fixed tick of movement. W and S stay level whatever the pitch.
    void update(const MoveInput& input, float stepSeconds);

    // alpha is how far the frame is between the previous tick (0) and the current one (1).
    glm::vec3 position(float alpha) const;
    glm::vec3 lookDirection() const;
    glm::mat4 viewMatrix(float alpha) const;

    float yawDegrees() const { return yaw_; }
    float pitchDegrees() const { return pitch_; }

private:
    CameraSettings settings_;
    glm::vec3 previous_;
    glm::vec3 current_;
    float yaw_;
    float pitch_ = 0.0f;
};

} // namespace ns::game
