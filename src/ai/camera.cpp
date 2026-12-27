#include "ai/camera.h"

#include "core/angles.h"

#include <algorithm>
#include <cmath>

namespace ns::ai {

SecurityCamera::SecurityCamera(const world::CameraSpawn& spawn, const CameraType& type)
    : spawn_(spawn), type_(type) {
    sweep_ = type_.sweepSeconds * 0.5f; // starts in the middle of its sweep
    yaw_ = sweepYaw();
    previousYaw_ = yaw_;
}

float SecurityCamera::sweepYaw() const {
    const float share = sweep_ / type_.sweepSeconds; // 0 to 2: there, then back
    const float there = share <= 1.0f ? share : 2.0f - share;
    return spawn_.facingDegrees + (there - 0.5f) * type_.sweepDegrees;
}

float SecurityCamera::yawDegrees(float alpha) const {
    return previousYaw_ + core::yawDifference(previousYaw_, yaw_) * alpha;
}

void SecurityCamera::disable() {
    disabled_ = true;
    awareness_ = 0.0f;
    holdLeft_ = 0.0f;
    callOut_.reset();
}

void SecurityCamera::update(const world::World& world, const SightTarget* player,
                            float stepSeconds) {
    previousYaw_ = yaw_;
    callOut_.reset();
    jammed_ = world.jammed(spawn_.position);
    if (jammed_) { // what it was making out is lost
        awareness_ = 0.0f;
        holdLeft_ = 0.0f;
        callLeft_ = 0.0f;
    }
    if (disabled_ || jammed_) {
        return;
    }
    Sight sight;
    if (player != nullptr) {
        sight = sightOf(world, type_.vision, spawn_.position, yaw_, *player);
    }
    if (sight.rate > 0.0f) {
        awareness_ = std::min(1.0f, awareness_ + sight.rate * stepSeconds);
    } else {
        awareness_ = std::max(0.0f, awareness_ - stepSeconds / type_.vision.forgetSeconds);
    }

    const bool seen = sight.rate > 0.0f;
    if (seen && (awareness_ >= 1.0f || alarmed())) {
        holdLeft_ = type_.holdSeconds;
        callLeft_ -= stepSeconds;
        if (callLeft_ <= 0.0f) {
            callOut_ = player->feet;
            callLeft_ = type_.callRepeatSeconds;
        }
    } else {
        holdLeft_ = std::max(0.0f, holdLeft_ - stepSeconds);
        callLeft_ = 0.0f;
    }

    // Follow what it sees, as far as it can turn; otherwise go on sweeping.
    float wanted;
    if (seen && awareness_ >= type_.vision.noticeAt) {
        const glm::vec3 to = player->feet - spawn_.position;
        const float half = type_.sweepDegrees * 0.5f;
        wanted = spawn_.facingDegrees +
                 std::clamp(core::yawDifference(spawn_.facingDegrees, core::yawOf(to.x, to.z)),
                            -half, half);
    } else {
        sweep_ = std::fmod(sweep_ + stepSeconds, type_.sweepSeconds * 2.0f);
        wanted = sweepYaw();
    }
    const float most = type_.turnDegreesPerSecond * stepSeconds;
    yaw_ += std::clamp(core::yawDifference(yaw_, wanted), -most, most);
}

} // namespace ns::ai
