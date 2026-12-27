#include "game/free_camera.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>

namespace ns::game {
namespace {

glm::vec3 heading(float yawDegrees) {
    const float yaw = glm::radians(yawDegrees);
    return {-glm::sin(yaw), 0.0f, glm::cos(yaw)};
}

} // namespace

FreeCamera::FreeCamera(const CameraSettings& settings, const glm::vec3& position, float yawDegrees)
    : settings_(settings), previous_(position), current_(position), yaw_(yawDegrees) {}

void FreeCamera::look(float dx, float dy) {
    yaw_ = std::fmod(yaw_ + dx * settings_.mouseDegreesPerCount, 360.0f);
    const float direction = settings_.invertY ? 1.0f : -1.0f;
    pitch_ = glm::clamp(pitch_ + dy * settings_.mouseDegreesPerCount * direction,
                        -settings_.pitchLimitDegrees, settings_.pitchLimitDegrees);
}

void FreeCamera::update(const MoveInput& input, float stepSeconds) {
    previous_ = current_;

    const glm::vec3 forward = heading(yaw_);
    const glm::vec3 right = heading(yaw_ + 90.0f);
    glm::vec3 move = forward * input.forward + right * input.right + glm::vec3(0, input.up, 0);
    if (const float length = glm::length(move); length > 1.0f) {
        move /= length; // diagonals are not faster
    }

    const float speed =
        settings_.flySpeed * (input.fast ? settings_.flyFastMultiplier : 1.0f);
    current_ += move * speed * stepSeconds;
}

glm::vec3 FreeCamera::position(float alpha) const {
    return glm::mix(previous_, current_, alpha);
}

glm::vec3 FreeCamera::lookDirection() const {
    const float pitch = glm::radians(pitch_);
    const glm::vec3 flat = heading(yaw_);
    return {flat.x * glm::cos(pitch), glm::sin(pitch), flat.z * glm::cos(pitch)};
}

glm::mat4 FreeCamera::viewMatrix(float alpha) const {
    const glm::vec3 eye = position(alpha);
    return glm::lookAt(eye, eye + lookDirection(), glm::vec3(0, 1, 0));
}

} // namespace ns::game
