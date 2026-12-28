#pragma once

#include "ai/guard_config.h"
#include "ai/senses.h"
#include "world/level.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <optional>
#include <string>

namespace ns::ai {

// A security camera (GDD section 8). It sweeps to and fro, makes the player out the way a
// guard does, and once sure raises the alarm, follows the player and calls guards.
class SecurityCamera {
public:
    SecurityCamera(const world::CameraSpawn& spawn, const CameraType& type);

    // One fixed tick. player is null when there is nobody to see.
    void update(const world::World& world, const SightTarget* player, float stepSeconds);

    // Off for good, by a terminal.
    void disable();
    bool disabled() const { return disabled_; }
    // Blind for now, by the player's jammer. It stops where it is.
    bool jammed() const { return jammed_; }

    const std::string& id() const { return spawn_.id; }
    const CameraType& type() const { return type_; }
    const glm::vec3& position() const { return spawn_.position; }
    float yawDegrees() const { return yaw_; }
    // alpha runs from the previous tick (0) to the current one (1).
    float yawDegrees(float alpha) const;
    // 0 nothing, 1 detected.
    float awareness() const { return awareness_; }
    // Detected the player, and not long enough ago to have let it go.
    bool alarmed() const { return holdLeft_ > 0.0f; }
    // Where this camera is telling the guards the player is, this tick.
    std::optional<glm::vec3> callOut() const { return callOut_; }

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(yaw_, previousYaw_, sweep_, awareness_, holdLeft_, callLeft_, disabled_, jammed_,
                callOut_);
    }

private:
    float sweepYaw() const;

    world::CameraSpawn spawn_;
    CameraType type_;
    float yaw_;
    float previousYaw_;
    float sweep_ = 0.0f; // seconds into one sweep there and back
    float awareness_ = 0.0f;
    float holdLeft_ = 0.0f;
    float callLeft_ = 0.0f;
    bool disabled_ = false;
    bool jammed_ = false;
    std::optional<glm::vec3> callOut_;
};

} // namespace ns::ai
