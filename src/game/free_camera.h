#pragma once

#include "game/look.h"

#include <glm/vec3.hpp>

namespace ns::game {

// What the movement keys ask for, each from -1 to 1.
struct MoveInput {
    float forward = 0.0f;
    float right = 0.0f;
    float up = 0.0f;
    bool fast = false;
};

// A debug camera that flies through walls.
class FreeCamera {
public:
    FreeCamera(const CameraSettings& settings, const glm::vec3& position, const Look& look);

    // Applied at once, every frame.
    void turn(float dx, float dy) { look_.turn(settings_, dx, dy); }

    // One fixed tick of movement. W and S stay level whatever the pitch.
    void update(const MoveInput& input, float stepSeconds);

    // alpha is how far the frame is between the previous tick (0) and the current one (1).
    glm::vec3 position(float alpha) const;
    const Look& look() const { return look_; }

private:
    CameraSettings settings_;
    glm::vec3 previous_;
    glm::vec3 current_;
    Look look_;
};

} // namespace ns::game
