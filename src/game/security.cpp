#include "game/security.h"

#include <algorithm>
#include <cmath>

namespace ns::game {

Security::Security(std::vector<world::Laser> lasers, std::vector<world::Sensor> sensors,
                   const ai::SensorSettings& settings)
    : lasers_(std::move(lasers)),
      sensors_(std::move(sensors)),
      settings_(settings),
      disabled_(lasers_.size(), false) {}

bool Security::jammed(const world::Laser& laser, const world::World& world) const {
    return std::any_of(laser.heights.begin(), laser.heights.end(), [&](float height) {
        const glm::vec3 up(0.0f, height, 0.0f);
        return world.jammed(
            world::nearestOnLine(world.jamCenter(), laser.from + up, laser.to + up));
    });
}

bool Security::laserOn(std::size_t index, const world::World& world) const {
    const world::Laser& laser = lasers_[index];
    if (disabled_[index] || jammed(laser, world)) {
        return false;
    }
    if (laser.onSeconds <= 0.0f) {
        return true;
    }
    const double cycle = static_cast<double>(laser.onSeconds) + laser.offSeconds;
    return std::fmod(seconds_ + laser.phaseSeconds, cycle) < laser.onSeconds;
}

bool Security::sensorOn(std::size_t index, const world::World& world) const {
    return !world.jammed(sensors_[index].position);
}

SecurityReport Security::update(const world::World& world, const Intruder* intruder,
                                float stepSeconds) {
    seconds_ += stepSeconds;
    holdLeft_ = std::max(0.0f, holdLeft_ - stepSeconds);
    callLeft_ = std::max(0.0f, callLeft_ - stepSeconds);

    SecurityReport report;
    if (intruder == nullptr) {
        return report;
    }
    std::optional<std::size_t> laser;
    for (std::size_t i = 0; i < lasers_.size() && !laser; ++i) {
        if (!laserOn(i, world)) {
            continue;
        }
        for (const float height : lasers_[i].heights) {
            const glm::vec3 up(0.0f, height, 0.0f);
            if (world::touches(intruder->capsule, lasers_[i].from + up, lasers_[i].to + up)) {
                laser = i;
            }
        }
    }
    std::optional<std::size_t> sensor;
    if (intruder->speed > settings_.tripSpeed || intruder->landed) {
        for (std::size_t i = 0; i < sensors_.size() && !sensor; ++i) {
            if (sensorOn(i, world) &&
                world::overlaps(intruder->capsule, {sensors_[i].min, sensors_[i].max})) {
                sensor = i;
            }
        }
    }
    if (!laser && !sensor) {
        return report;
    }

    if (!ringing()) {
        report.laser = laser;
        report.sensor = sensor;
    }
    holdLeft_ = settings_.holdSeconds;
    if (callLeft_ <= 0.0f) {
        report.call = intruder->capsule.feet;
        callLeft_ = settings_.callRepeatSeconds;
    }
    return report;
}

} // namespace ns::game
