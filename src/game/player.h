#pragma once

#include "game/inventory.h"
#include "game/look.h"
#include "world/collision.h"
#include "world/visibility.h"

#include <nlohmann/json.hpp>

#include <span>
#include <string>
#include <vector>

namespace ns::game {

// The parts of data/player.json used so far.
struct PlayerConfig {
    float walkSpeed = 0.0f;
    float runSpeed = 0.0f;
    float crouchSpeed = 0.0f;
    float carrySpeedMultiplier = 1.0f; // while carrying a body
    CarryLimits carryLimits;
    float heightStanding = 0.0f;
    float heightCrouched = 0.0f;
    float eyeHeightStanding = 0.0f;
    float eyeHeightCrouched = 0.0f;
    float crouchTransitionSeconds = 0.0f;
    float capsuleRadius = 0.0f;
    float stepHeight = 0.0f;
    float jumpSpeed = 0.0f;
    float gravity = 0.0f;
    float interactReach = 0.0f;
    float doorOpenSeconds = 0.0f;
    float health = 0.0f;
    float healthStep = 0.0f; // health heals up to the next multiple of this
    float healthRegenPerSecond = 0.0f;
    float fallDamageStartsAt = 0.0f; // metres fallen
    float fallLethalAt = 0.0f;
    float checkpointReach = 0.0f; // how close a checkpoint is reached
    world::VisibilitySettings visibility;
};

// Throws core::ConfigError for missing or unusable fields.
PlayerConfig parsePlayerConfig(const nlohmann::json& json, const std::string& fileName,
                               std::vector<std::string>& warnings);

// What the player asks for during one tick.
struct PlayerInput {
    float forward = 0.0f; // -1 to 1
    float right = 0.0f;   // -1 to 1
    bool run = false;
    bool crouch = false;  // held
    bool jump = false;    // pressed since the last tick
    bool carrying = false; // a body: no running or jumping
};

class Player {
public:
    Player(const PlayerConfig& config, const glm::vec3& feet, float yawDegrees);

    // Applied at once, every frame.
    void turn(const CameraSettings& settings, float dx, float dy) { look_.turn(settings, dx, dy); }

    // Stands the player somewhere else, facing this way, as a lift does.
    void teleport(const glm::vec3& feet, float yawDegrees);

    // One tick of being pulled along on a rope, curled up, in place of update. On the last one
    // arrived is true and the feet are on something.
    void haul(const glm::vec3& feet, bool arrived, float stepSeconds);

    // One fixed tick: stance, jumping and movement against the solids.
    void update(const PlayerInput& input, std::span<const world::Aabb> solids, float stepSeconds);

    world::Capsule capsule() const;
    const glm::vec3& feet() const { return body_.feet; }
    bool onGround() const { return body_.onGround; }
    bool crouched() const { return crouched_; }
    // About the last tick: changed place, ran, touched down.
    bool moving() const { return moving_; }
    bool running() const { return running_; }
    bool landed() const { return landed_; }
    // How far the body came down, on the tick it lands.
    float fallHeight() const { return fallHeight_; }
    const Look& look() const { return look_; }

    // alpha is how far the frame is between the previous tick (0) and the current one (1).
    glm::vec3 eyePosition(float alpha) const;

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(body_, look_, crouched_, moving_, running_, landed_, fallHeight_, peakY_,
                eyeHeight_, previousEye_);
    }

private:
    float height() const;

    PlayerConfig config_;
    world::Body body_;
    Look look_;
    bool crouched_ = false;
    bool moving_ = false;
    bool running_ = false;
    bool landed_ = false;
    float fallHeight_ = 0.0f;
    float peakY_; // the highest point since the ground was left
    float eyeHeight_;
    glm::vec3 previousEye_;
};

} // namespace ns::game
