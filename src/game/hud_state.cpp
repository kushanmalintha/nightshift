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

    if (input.landed || input.shot) {
        heldNoise_ = input.noiseMetres;
        holdLeft_ = timings_.noiseHoldSeconds;
    }
    state_.noiseMetres =
        holdLeft_ > 0.0f ? std::max(heldNoise_, input.noiseMetres) : input.noiseMetres;
    holdLeft_ = std::max(0.0f, holdLeft_ - stepSeconds);
    state_.stance = input.stance;

    // Fades first, so that a fresh blow shows at its full strength.
    const float faded =
        std::max(0.0f, state_.damageFlash - stepSeconds / timings_.damageFadeSeconds);
    state_.damageFlash = std::min(1.0f, faded + input.damage / timings_.damageFullAt);
    if (input.checkpoint) {
        messageLeft_ = timings_.messageSeconds;
    }
    state_.checkpointMessage = messageLeft_ > 0.0f;
    messageLeft_ = std::max(0.0f, messageLeft_ - stepSeconds);
    if (input.missedCheckIn) {
        radioLeft_ = timings_.messageSeconds;
    }
    state_.missedCheckInMessage = radioLeft_ > 0.0f;
    radioLeft_ = std::max(0.0f, radioLeft_ - stepSeconds);
    if (input.stillStanding) {
        standingLeft_ = timings_.messageSeconds;
    }
    state_.stillStandingMessage = standingLeft_ > 0.0f;
    standingLeft_ = std::max(0.0f, standingLeft_ - stepSeconds);
    state_.seconds += stepSeconds;
}

} // namespace ns::game
