#include "core/fixed_timestep.h"

#include "core/assert.h"

#include <algorithm>

namespace ns::core {

FixedTimestep::FixedTimestep(double stepSeconds, double maxFrameSeconds)
    : step_(stepSeconds), maxFrame_(maxFrameSeconds) {
    NS_ASSERT(stepSeconds > 0.0, "the timestep must be positive");
}

int FixedTimestep::advance(double frameSeconds) {
    // A long stall (debugger, window drag) must not cause a burst of hundreds of ticks.
    accumulator_ += std::clamp(frameSeconds, 0.0, maxFrame_);

    int ticks = 0;
    while (accumulator_ >= step_) {
        accumulator_ -= step_;
        ++ticks;
    }
    return ticks;
}

} // namespace ns::core
