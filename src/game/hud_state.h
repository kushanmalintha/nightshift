#pragma once

#include <glm/vec2.hpp>

#include <vector>

namespace ns::game {

enum class Stance { Standing, Crouching, Running };

// The ring over a guard's head (docs/UI_SPEC.md section 3.7).
struct AwarenessMarker {
    glm::vec2 position{}; // of the ring's centre, as shares of the screen from the top left
    float fill = 0.0f;    // 0 to 1
    bool detected = false;  // full: an exclamation mark instead of a question mark
    bool attending = false; // stopped for something: the label under the ring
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
};

struct HudTimings {
    float smoothingSeconds = 0.15f; // the meter reaches a new value in about this long
    float noiseHoldSeconds = 0.4f;  // a landing stays on the noise meter this long
};

// What happened during one tick.
struct HudInput {
    float visibility = 0.0f;
    float noiseMetres = 0.0f;
    bool landed = false;
    Stance stance = Stance::Standing;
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
    bool started_ = false;
};

} // namespace ns::game
