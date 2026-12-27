#pragma once

#include "world/level.h"

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

namespace ns::ai {

struct FlashlightSettings {
    glm::vec3 color{1.0f}; // linear
    float intensity = 0.0f;
    float range = 1.0f;
    float coneDegrees = 45.0f; // full angle
    float pitchDownDegrees = 0.0f;
    // Where it is held, from the guard's feet.
    float up = 0.0f;
    float forward = 0.0f;
    float right = 0.0f;
};

struct WalkAnimation {
    float strideMetres = 1.0f; // ground covered by two steps
    float legSwingDegrees = 0.0f;
    float armSwingDegrees = 0.0f;
    float blendSeconds = 0.1f; // from standing to a full swing
};

// The parts of one type in data/guards.json that are used so far.
struct GuardType {
    float walkSpeed = 0.0f;
    float radius = 0.0f;
    float height = 0.0f;
    float stepHeight = 0.0f;
    float turnDegreesPerSecond = 0.0f;
    float walkWithinDegrees = 0.0f; // turns on the spot until facing this close to the way
    float doorReach = 0.0f;         // how far ahead a closed door is opened
    float retrySeconds = 0.0f;      // before another try when the way is blocked
    WalkAnimation animation;
    FlashlightSettings flashlight;
};

struct GuardSettings {
    float cellSize = 0.5f; // of the navigation grid
    std::map<std::string, GuardType> types;
};

// Throws core::ConfigError for missing or unusable fields.
GuardSettings parseGuardSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings);

} // namespace ns::ai
