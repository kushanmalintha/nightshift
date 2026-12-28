#include "game/player.h"

#include "core/json_reader.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace ns::game {

PlayerConfig parsePlayerConfig(const nlohmann::json& json, const std::string& fileName,
                               std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 5) {
        throw core::ConfigError(
            std::format("{}: version: expected 5, found {}", fileName, version));
    }

    const auto read = [&root](const char* key, double min, double max) {
        return static_cast<float>(root.number(key, min, max));
    };
    PlayerConfig config;
    config.walkSpeed = read("walkSpeed", 0.1, 20.0);
    config.runSpeed = read("runSpeed", 0.1, 20.0);
    config.crouchSpeed = read("crouchSpeed", 0.1, 20.0);
    config.carrySpeedMultiplier = read("carrySpeedMultiplier", 0.05, 1.0);
    config.capsuleRadius = read("capsuleRadius", 0.1, 1.0);
    config.heightStanding = read("heightStanding", 0.5, 3.0);
    config.heightCrouched = read("heightCrouched", 0.3, 3.0);
    config.eyeHeightStanding = read("eyeHeightStanding", 0.2, 3.0);
    config.eyeHeightCrouched = read("eyeHeightCrouched", 0.2, 3.0);
    config.crouchTransitionSeconds = read("crouchTransitionSeconds", 0.01, 2.0);
    config.stepHeight = read("stepHeight", 0.0, 1.0);
    config.jumpSpeed = read("jumpSpeed", 0.0, 20.0);
    config.gravity = read("gravity", 0.1, 100.0);
    config.interactReach = read("interactReach", 0.1, 10.0);
    config.doorOpenSeconds = read("doorOpenSeconds", 0.05, 10.0);

    config.visibility.profileCrouched = read("profileCrouched", 0.0, 1.0);
    config.visibility.profileStill = read("profileStill", 0.0, 1.0);
    auto visibility = root.object("visibility");
    config.visibility.fullLightLevel =
        static_cast<float>(visibility.number("fullLightLevel", 0.01, 100.0));
    config.visibility.sampleHeights = visibility.numbers("sampleHeights", 0.0, 1.0);
    visibility.finish();
    if (config.visibility.sampleHeights.empty()) {
        throw core::ConfigError(
            std::format("{}: visibility.sampleHeights: needs at least one height", fileName));
    }

    config.health = read("health", 1.0, 10000.0);
    config.healthStep = read("healthStep", 1.0, 10000.0);
    config.healthRegenPerSecond = read("healthRegenPerSecond", 0.0, 1000.0);
    config.fallDamageStartsAt = read("fallDamageStartsAt", 0.5, 1000.0);
    config.fallLethalAt = read("fallLethalAt", 1.0, 1000.0);
    config.checkpointReach = read("checkpointReach", 0.1, 20.0);

    auto carry = root.object("carryLimits");
    config.carryLimits.coins = carry.integer("coins", 0, 999);
    config.carryLimits.lockpicks = carry.integer("lockpicks", 0, 999);
    config.carryLimits.darts = carry.integer("darts", 0, 999);
    config.carryLimits.smokeBombs = carry.integer("smokeBombs", 0, 999);
    config.carryLimits.jammers = carry.integer("jammers", 0, 999);
    config.carryLimits.sleepGrenades = carry.integer("sleepGrenades", 0, 999);
    carry.finish();
    root.finish();

    if (config.heightCrouched < config.capsuleRadius * 2.0f ||
        config.heightCrouched > config.heightStanding ||
        config.eyeHeightStanding > config.heightStanding ||
        config.eyeHeightCrouched > config.heightCrouched) {
        throw core::ConfigError(std::format(
            "{}: heights must satisfy: 2 x capsuleRadius <= heightCrouched <= heightStanding, "
            "and each eye height no higher than its body",
            fileName));
    }
    if (config.fallLethalAt <= config.fallDamageStartsAt) {
        throw core::ConfigError(
            std::format("{}: fallLethalAt must be more than fallDamageStartsAt", fileName));
    }
    return config;
}

Player::Player(const PlayerConfig& config, const glm::vec3& feet, float yawDegrees)
    : config_(config),
      body_{feet, 0.0f, true},
      look_(yawDegrees),
      peakY_(feet.y),
      eyeHeight_(config.eyeHeightStanding),
      previousEye_(feet + glm::vec3(0, config.eyeHeightStanding, 0)) {}

void Player::teleport(const glm::vec3& feet, float yawDegrees) {
    body_ = {feet, 0.0f, true};
    look_ = Look(yawDegrees);
    crouched_ = false;
    moving_ = false;
    running_ = false;
    landed_ = false;
    fallHeight_ = 0.0f;
    peakY_ = feet.y;
    eyeHeight_ = config_.eyeHeightStanding;
    previousEye_ = feet + glm::vec3(0, eyeHeight_, 0);
}

float Player::height() const {
    return crouched_ ? config_.heightCrouched : config_.heightStanding;
}

void Player::haul(const glm::vec3& feet, bool arrived, float stepSeconds) {
    previousEye_ = body_.feet + glm::vec3(0, eyeHeight_, 0);
    body_ = {feet, 0.0f, arrived};
    crouched_ = true;
    moving_ = true;
    running_ = false;
    landed_ = false;
    fallHeight_ = 0.0f;
    peakY_ = feet.y;
    const float change = (config_.eyeHeightStanding - config_.eyeHeightCrouched) * stepSeconds /
                         config_.crouchTransitionSeconds;
    eyeHeight_ += std::clamp(config_.eyeHeightCrouched - eyeHeight_, -change, change);
}

world::Capsule Player::capsule() const {
    return {body_.feet, config_.capsuleRadius, height()};
}

void Player::update(const PlayerInput& input, std::span<const world::Aabb> solids,
                    float stepSeconds) {
    previousEye_ = body_.feet + glm::vec3(0, eyeHeight_, 0);
    const glm::vec3 before = body_.feet;
    const bool wasOnGround = body_.onGround;

    if (input.crouch) {
        crouched_ = true;
    } else if (crouched_ &&
               !world::overlapsAny(
                   {body_.feet, config_.capsuleRadius, config_.heightStanding}, solids)) {
        crouched_ = false; // stands up only when there is room
    }

    if (input.jump && !input.carrying && body_.onGround && !crouched_) {
        body_.velocityY = config_.jumpSpeed;
        body_.onGround = false;
    }

    const bool run = input.run && !input.carrying;
    const float speed = (crouched_ ? config_.crouchSpeed
                         : run     ? config_.runSpeed
                                   : config_.walkSpeed) *
                        (input.carrying ? config_.carrySpeedMultiplier : 1.0f);
    const glm::vec3 forward = heading(look_.yawDegrees());
    const glm::vec3 right = heading(look_.yawDegrees() + 90.0f);
    glm::vec2 move = glm::vec2(forward.x, forward.z) * input.forward +
                     glm::vec2(right.x, right.z) * input.right;
    if (const float length = glm::length(move); length > 1.0f) {
        move /= length; // diagonals are not faster
    }

    world::moveBody(body_, {config_.capsuleRadius, height(), config_.stepHeight},
                    move * speed * stepSeconds, config_.gravity, stepSeconds, solids);

    // Judged by what happened, so walking into a wall is not movement.
    const float travelled =
        glm::length(glm::vec2(body_.feet.x - before.x, body_.feet.z - before.z));
    moving_ = travelled > 1e-4f || !body_.onGround;
    running_ = run && !crouched_ && body_.onGround && travelled > 1e-4f;
    landed_ = !wasOnGround && body_.onGround;
    peakY_ = std::max(peakY_, body_.feet.y);
    fallHeight_ = landed_ ? peakY_ - body_.feet.y : 0.0f;
    if (body_.onGround) {
        peakY_ = body_.feet.y;
    }

    // The view glides between standing and crouched height.
    const float target = crouched_ ? config_.eyeHeightCrouched : config_.eyeHeightStanding;
    const float change = (config_.eyeHeightStanding - config_.eyeHeightCrouched) * stepSeconds /
                         config_.crouchTransitionSeconds;
    eyeHeight_ += std::clamp(target - eyeHeight_, -change, change);
}

glm::vec3 Player::eyePosition(float alpha) const {
    return glm::mix(previousEye_, body_.feet + glm::vec3(0, eyeHeight_, 0), alpha);
}

} // namespace ns::game
