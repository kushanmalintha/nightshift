#pragma once

#include "ai/alert.h"
#include "world/level.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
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
    float strikeSeconds = 0.1f;  // the arm goes out and back after a blow
    float strikeArmDegrees = 0.0f;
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
    bool ignoresShadow = false; // sees in the dark as in full light
};

struct MeleeSettings {
    float damage = 0.0f;
    float reach = 0.0f;         // between the middles of the two bodies
    float standDistance = 0.0f; // a chasing guard comes this close
    float arcDegrees = 0.0f;    // how wide in front a blow reaches, full angle
    float windupSeconds = 0.0f; // in reach before the first blow
    float repeatSeconds = 1.0f; // between blows
};

// How a guard looks round for someone it has lost.
struct SearchSettings {
    float radius = 0.0f;      // around the last known place
    float nearest = 0.0f;     // the other spots are at least this far from it
    float lookSeconds = 0.0f; // at each spot
    float lookDegrees = 0.0f; // to either side
};

// The alarm and what it leads to, for the whole building.
struct AlarmSettings {
    float lockdownAfterSeconds = 60.0f;
    int extraGuardsOnLockdown = 0;
    int failWhenSeenBy = 3; // guards seeing the player at once
};

// How the laser gates and alarm sensors of a level raise the alarm.
struct SensorSettings {
    float holdSeconds = 12.0f;      // the alarm rings this long after the last trip
    float callRadius = 15.0f;       // guards this near are sent to look
    float callRepeatSeconds = 1.0f; // and sent again this often while it goes on
    float tripSpeed = 2.2f;         // moving faster than this sets off a sensor
};

// The parts of one type in data/guards.json that are used so far.
struct GuardType {
    float walkSpeed = 0.0f;
    float searchSpeed = 0.0f;
    float chaseSpeed = 0.0f;
    float radius = 0.0f;
    float height = 0.0f;
    float stepHeight = 0.0f;
    float shadowWidth = 0.0f; // of the body, where it blocks light
    VisionSettings vision;
    float hearingSensitivity = 1.0f;
    AlertTimers timers;
    float callRadius = 0.0f;        // an alerted guard calls the guards this near
    float callRepeatSeconds = 1.0f; // and again while it still sees the player
    float repathSeconds = 0.0f;     // least time between new paths after a moving goal
    SearchSettings search;
    MeleeSettings melee;
    float turnDegreesPerSecond = 0.0f;
    float walkWithinDegrees = 0.0f; // turns on the spot until facing this close to the way
    float doorReach = 0.0f;         // how far ahead a closed door is opened
    float retrySeconds = 0.0f;      // before another try when the way is blocked
    float radioIntervalSeconds = 0.0f; // a supervisor checks in this often; 0 for none
    // A guard dog: it carries no torch, opens no doors, takes no notice of bodies, walks to
    // what it hears, barks, and can only be put to sleep from a distance (D-067).
    bool dog = false;
    // Darts, or breaths of sleep gas, it takes to put it to sleep. A heavy guard takes two.
    int dartsToSleep = 1;
    bool takedown = true; // false: too strong for the baton
    WalkAnimation animation;
    FlashlightSettings flashlight;
};

// The security camera of data/guards.json.
struct CameraType {
    VisionSettings vision;
    float sweepDegrees = 0.0f; // from one end of the sweep to the other
    float sweepSeconds = 1.0f; // one way
    float turnDegreesPerSecond = 0.0f;
    float holdSeconds = 0.0f;  // the alarm it raises lasts this long after losing sight
    float callRadius = 0.0f;   // guards this near are called
    float callRepeatSeconds = 1.0f;
};

// What happens when a supervisor's check-in finds a guard missing.
struct RadioSettings {
    int responders = 0; // the nearest guards sent to where the missing one patrolled
};

// How guards keep out of each other's way.
struct AvoidanceSettings {
    float aheadMetres = 0.0f;   // another guard this near in front is stepped round
    float sidestepSpeed = 0.0f; // to the right, while doing so
    float clearance = 0.0f;     // kept between two bodies
};

struct GuardSettings {
    float cellSize = 0.5f; // of the navigation grid
    AvoidanceSettings avoidance;
    std::map<std::string, GuardType> types;
    std::optional<CameraType> camera;
    AlarmSettings alarm;
    SensorSettings sensors;
    RadioSettings radio;
};

// Throws core::ConfigError for missing or unusable fields.
GuardSettings parseGuardSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings);

} // namespace ns::ai
