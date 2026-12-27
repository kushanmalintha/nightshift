#pragma once

#include "game/interaction.h"
#include "game/inventory.h"

#include <glm/vec2.hpp>

#include <array>
#include <vector>

namespace ns::game {

enum class Stance { Standing, Crouching, Running };

// The status banner (docs/UI_SPEC.md section 3.2).
enum class SecurityStatus { Undetected, Suspected, Hunted, Spotted, Lockdown };

// Why the mission is over, if it is (GDD section 13).
enum class Failure { None, Health, Seen };

// The ring over a guard's head (docs/UI_SPEC.md section 3.7).
struct AwarenessMarker {
    glm::vec2 position{}; // of the ring's centre, as shares of the screen from the top left
    float fill = 0.0f;    // 0 to 1
    bool detected = false;  // alerted: a red exclamation mark instead of a question mark
    bool attending = false; // suspicious: stopped for something
    bool searching = false;
};

// Contents of data/hud.json that decide which guards get a ring.
struct MarkerSettings {
    float rangeMetres = 30.0f; // shown this near, in line of sight
    float aboveHeadMetres = 0.45f;
};

// Everything the HUD shows. The ui module reads only this (docs/UI_SPEC.md section 7).
struct HudState {
    float visibility = 0.0f;  // 0 to 100, smoothed
    float noiseMetres = 0.0f; // how far the player can be heard
    Stance stance = Stance::Standing;
    std::vector<AwarenessMarker> guards; // those with something to show

    SecurityStatus status = SecurityStatus::Undetected;
    int guardsAlerted = 0;         // searching or after the player
    int guardCount = 0;            // no banner without guards
    float lockdownSeconds = -1.0f; // until the lockdown while the alarm rings, else negative
    float damageFlash = 0.0f;      // 0 to 1, for the red edges
    bool checkpointMessage = false;
    Failure failure = Failure::None;
    float seconds = 0.0f; // since the start, for pulsing

    // The gadget slots, in order. A count of -1 is not counted (the baton).
    std::array<int, gadgetCount> gadgets{-1, 0, 0, 0};
    Gadget selected = Gadget::Baton;
    float cooldown = 0.0f; // of the selected gadget, 1 just used to 0 ready

    Action prompt = Action::None; // what the interaction key would do, or is doing
    float progress = -1.0f;       // of an action that takes time, 0 to 1, else negative
};

struct HudTimings {
    float smoothingSeconds = 0.15f; // the meter reaches a new value in about this long
    float noiseHoldSeconds = 0.4f;  // a landing stays on the noise meter this long
    float damageFadeSeconds = 1.5f; // a full red edge fades out in this long
    float damageFullAt = 25.0f;     // this much damage turns the edges fully red
    float messageSeconds = 2.0f;    // a message such as "checkpoint" stays this long
};

// What happened during one tick.
struct HudInput {
    float visibility = 0.0f;
    float noiseMetres = 0.0f;
    bool landed = false;
    Stance stance = Stance::Standing;
    float damage = 0.0f;
    bool checkpoint = false; // one was just reached
    bool shot = false;       // a gadget made a single sound, to hold on the noise meter
};

// Turns the raw values of each tick into what the HUD shows.
class HudTracker {
public:
    explicit HudTracker(const HudTimings& timings) : timings_(timings) {}

    void update(float stepSeconds, const HudInput& input);
    const HudState& state() const { return state_; }

private:
    HudTimings timings_;
    HudState state_;
    float heldNoise_ = 0.0f;
    float holdLeft_ = 0.0f;
    float messageLeft_ = 0.0f;
    bool started_ = false;
};

} // namespace ns::game
