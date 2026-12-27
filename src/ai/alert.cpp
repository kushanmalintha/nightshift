#include "ai/alert.h"

#include <algorithm>

namespace ns::ai {
namespace {

// Ticks of 1/60 s do not add up exactly: a timer this close to its end has ended.
constexpr float slack = 1e-3f;

} // namespace

const char* alertName(AlertState state) {
    switch (state) {
    case AlertState::Calm: return "calm";
    case AlertState::Suspicious: return "suspicious";
    case AlertState::Searching: return "searching";
    case AlertState::Alert: return "alert";
    case AlertState::Returning: return "returning";
    }
    return "";
}

bool AlertBrain::enter(AlertState state) {
    state_ = state;
    secondsLeft_ = state == AlertState::Searching ? timers_.searchSeconds
                                                  : timers_.suspiciousSeconds;
    heardSeconds_ = 0.0f;
    peak_ = 0.0f;
    unseenSeconds_ = 0.0f;
    stuckSeconds_ = 0.0f;
    return true;
}

bool AlertBrain::update(const AlertSignals& signals, float stepSeconds) {
    if (signals.detected && state_ != AlertState::Alert) {
        return enter(AlertState::Alert);
    }
    const bool something = signals.noticed || signals.heard || signals.distraction;

    switch (state_) {
    case AlertState::Calm:
    case AlertState::Returning:
        if (signals.called || signals.foundBody) {
            return enter(AlertState::Searching);
        }
        if (something) {
            enter(AlertState::Suspicious);
            peak_ = signals.awareness;
            heardSeconds_ = signals.heard ? stepSeconds : 0.0f;
            return true;
        }
        if (state_ == AlertState::Returning) {
            if (signals.backOnRoute) {
                return enter(AlertState::Calm);
            }
            if (signals.noWayBack) {
                stuckSeconds_ += stepSeconds;
                if (stuckSeconds_ >= timers_.returnToCalmSeconds - slack) {
                    return enter(AlertState::Calm);
                }
            }
        }
        return false;

    case AlertState::Suspicious:
        if (signals.called || signals.foundBody) {
            return enter(AlertState::Searching);
        }
        peak_ = std::max(peak_, signals.awareness);
        if (signals.heard) {
            heardSeconds_ += stepSeconds;
            if (heardSeconds_ >= timers_.confirmHearingSeconds - slack) {
                return enter(AlertState::Searching);
            }
        }
        if (something) {
            secondsLeft_ = timers_.suspiciousSeconds;
        } else if (!signals.travelling) {
            secondsLeft_ -= stepSeconds;
            if (secondsLeft_ <= slack) {
                return enter(peak_ >= timers_.confirmAt ? AlertState::Searching
                                                        : AlertState::Calm);
            }
        }
        return false;

    case AlertState::Searching:
        if (something || signals.called || signals.foundBody) {
            secondsLeft_ = timers_.searchSeconds; // something new: the search starts over
        } else if (!signals.travelling) {
            secondsLeft_ -= stepSeconds;
            if (secondsLeft_ <= slack) {
                return enter(AlertState::Returning);
            }
        }
        return false;

    case AlertState::Alert:
        // A call means somebody else still has the player in sight.
        if (signals.seen || signals.called) {
            unseenSeconds_ = 0.0f;
        } else {
            unseenSeconds_ += stepSeconds;
            if (unseenSeconds_ >= timers_.loseSightSeconds - slack) {
                return enter(AlertState::Searching);
            }
        }
        return false;
    }
    return false;
}

} // namespace ns::ai
