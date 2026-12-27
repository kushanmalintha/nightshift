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

struct VisionSettings {
    float range = 0.0f;
    float fovDegrees = 90.0f;      // full angle
    float closeAwareness = 0.0f;   // noticed this near, whatever the light
    float closeFovDegrees = 90.0f; // but not from behind (D-031)
    float detectSecondsAtFullLight5m = 1.0f;
    float unseenBelow = 0.0f;   // a visibility value this low hides the player
    float movingFactor = 1.0f;  // a moving player is noticed this much faster
    float forgetSeconds = 1.0f; // from full awareness to none with nothing in view
    float noticeAt = 0.0f;      // awareness at which the guard stops to look
    float eyeHeight = 0.0f;
};

// The parts of one type in data/guards.json that are used so far.
struct GuardType {
    float walkSpeed = 0.0f;
    float radius = 0.0f;
    float height = 0.0f;
    float stepHeight = 0.0f;
    float shadowWidth = 0.0f; // of the body, where it blocks light
    VisionSettings vision;
    float hearingSensitivity = 1.0f;
    float suspiciousSeconds = 0.0f; // how long something noticed holds a guard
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
