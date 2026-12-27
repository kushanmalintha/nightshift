#pragma once

namespace ns::game {

enum class Stance { Standing, Crouching, Running };

// Everything the HUD shows. The ui module reads only this (docs/UI_SPEC.md section 7).
struct HudState {
    float visibility = 0.0f;  // 0 to 100, smoothed
    float noiseMetres = 0.0f; // how far the player can be heard
    Stance stance = Stance::Standing;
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
