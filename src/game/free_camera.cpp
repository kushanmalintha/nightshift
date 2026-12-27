#include "game/free_camera.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace ns::game {

FreeCamera::FreeCamera(const CameraSettings& settings, const glm::vec3& position, const Look& look)
    : settings_(settings), previous_(position), current_(position), look_(look) {}

void FreeCamera::update(const MoveInput& input, float stepSeconds) {
    previous_ = current_;

    const glm::vec3 forward = heading(look_.yawDegrees());
    const glm::vec3 right = heading(look_.yawDegrees() + 90.0f);
    glm::vec3 move = forward * input.forward + right * input.right + glm::vec3(0, input.up, 0);
    if (const float length = glm::length(move); length > 1.0f) {
        move /= length; // diagonals are not faster
    }

    const float speed = settings_.flySpeed * (input.fast ? settings_.flyFastMultiplier : 1.0f);
    current_ += move * speed * stepSeconds;
}

glm::vec3 FreeCamera::position(float alpha) const {
    return glm::mix(previous_, current_, alpha);
}

} // namespace ns::game
