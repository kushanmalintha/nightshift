#include "game/hud_state.h"

#include <algorithm>
#include <cmath>

namespace ns::game {

void HudTracker::update(float stepSeconds, const HudInput& input) {
    if (!started_) { // no ramp up from zero at the start
        state_.visibility = input.visibility;
        started_ = true;
    } else {
        // Three time constants, about 95 percent of the way, fit in smoothingSeconds.
        const float blend = 1.0f - std::exp(-3.0f * stepSeconds / timings_.smoothingSeconds);
        state_.visibility += (input.visibility - state_.visibility) * blend;
    }

    if (input.landed) {
        heldNoise_ = input.noiseMetres;
        holdLeft_ = timings_.noiseHoldSeconds;
    }
    state_.noiseMetres =
        holdLeft_ > 0.0f ? std::max(heldNoise_, input.noiseMetres) : input.noiseMetres;
    holdLeft_ = std::max(0.0f, holdLeft_ - stepSeconds);
    state_.stance = input.stance;
}

} // namespace ns::game
