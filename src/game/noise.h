#pragma once

#include "world/level.h"
#include "world/noise_event.h"

#include <nlohmann/json.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace ns::game {

// The parts of data/noise.json used so far. Radii are in metres.
struct NoiseSettings {
    float crouchWalk = 0.0f;
    float walk = 0.0f;
    float run = 0.0f;
    float land = 0.0f;
    float coin = 0.0f;
    float dart = 0.0f;     // a shot
    float lockpick = 0.0f; // while picking
    float lift = 0.0f;     // a lift arriving
    float smoke = 0.0f;    // a smoke bomb bursting
    float grapple = 0.0f;  // the hook being fired
    float gas = 0.0f;      // a sleep grenade bursting
    world::SoundSettings sound; // how walls and doors muffle
    std::array<float, world::materialCount> surfaceMultiplier{}; // indexed by world::Material
};

// Throws core::ConfigError for missing or unusable fields.
NoiseSettings parseNoiseSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings);

// How the body moved during one tick.
struct Movement {
    bool moving = false;
    bool crouched = false;
    bool running = false;
    bool onGround = true;
    bool landed = false; // touched down this tick
};

// How far the movement can be heard. Nothing is heard from a still or airborne body.
float movementNoise(const NoiseSettings& settings, const Movement& movement,
                    std::optional<world::Material> surface);

// The event for a movement heard this far from feet, if it can be heard at all.
std::optional<world::NoiseEvent> movementEvent(const Movement& movement, float radius,
                                               const glm::vec3& feet);

} // namespace ns::game
