#pragma once

#include "ai/guard_config.h"
#include "world/collision.h"
#include "world/level.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ns::game {

// The player as the lasers and sensors find it.
struct Intruder {
    world::Capsule capsule;
    float speed = 0.0f;  // along the floor, metres per second
    bool landed = false; // came down from a jump or a fall this tick
};

// What the lasers and sensors did in one tick.
struct SecurityReport {
    std::optional<std::size_t> laser;  // the gate that has just gone off
    std::optional<std::size_t> sensor; // the sensor that has just gone off
    std::optional<glm::vec3> call;     // send guards here, if a call goes out now
};

// The laser gates and alarm sensors of a level. Guards know the way past them; only the
// player sets them off. Copying it keeps its state for a checkpoint.
class Security {
public:
    Security(std::vector<world::Laser> lasers, std::vector<world::Sensor> sensors,
             const ai::SensorSettings& settings);

    // One fixed tick. intruder is null when there is nobody to notice.
    SecurityReport update(const world::World& world, const Intruder* intruder,
                          float stepSeconds);

    // Something has gone off and is still ringing.
    bool ringing() const { return holdLeft_ > 0.0f; }

    std::span<const world::Laser> lasers() const { return lasers_; }
    std::span<const world::Sensor> sensors() const { return sensors_; }
    // Whether the gate's beams are there: not switched off, jammed or between two blinks.
    bool laserOn(std::size_t laser, const world::World& world) const;
    bool sensorOn(std::size_t sensor, const world::World& world) const;
    // Switched off for good, by a terminal.
    void disableLaser(std::size_t laser) { disabled_[laser] = true; }

    // What is switched off and still ringing, for a saved game.
    template <typename Archive>
    void serialize(Archive& archive) {
        const std::size_t lasers = disabled_.size();
        archive(disabled_, seconds_, holdLeft_, callLeft_);
        archive.require(disabled_.size() == lasers, "a laser too many or too few");
    }

private:
    bool jammed(const world::Laser& laser, const world::World& world) const;

    std::vector<world::Laser> lasers_;
    std::vector<world::Sensor> sensors_;
    ai::SensorSettings settings_;
    std::vector<bool> disabled_;
    double seconds_ = 0.0; // for the blinking
    float holdLeft_ = 0.0f;
    float callLeft_ = 0.0f;
};

} // namespace ns::game
