#pragma once

namespace ns::ai {

// The states of GDD section 8.
enum class AlertState { Calm, Suspicious, Searching, Alert, Returning };

const char* alertName(AlertState state);

// The part of data/guards.json that decides when a guard changes state.
struct AlertTimers {
    float suspiciousSeconds = 0.0f;   // a suspicious guard looks this long, then decides
    float searchSeconds = 0.0f;       // of searching, once the guard is where it was going
    float loseSightSeconds = 0.0f;    // an alerted guard that sees nothing this long searches
    float returnToCalmSeconds = 0.0f; // with no way back to the route, it gives up after this
    float confirmAt = 1.0f;           // awareness that makes a suspicious guard go and search
    float confirmHearingSeconds = 0.0f; // hearing something this long does the same
};

// What happened to one guard during one tick.
struct AlertSignals {
    bool detected = false;    // sure that it sees the player
    bool noticed = false;     // sees enough of the player to stop and look
    bool seen = false;        // the player is in view, however faintly
    bool heard = false;       // footsteps or a landing
    bool distraction = false; // a coin
    bool called = false;      // another guard called it
    bool foundBody = false;   // has just made out somebody lying there
    float awareness = 0.0f;   // 0 to 1
    bool travelling = false;  // still on the way to what it is attending to
    bool backOnRoute = false; // reached the route point it was returning to
    bool noWayBack = false;   // returning, and cannot get there
};

// Which state a guard is in. It decides nothing about where the guard goes: see Guard.
class AlertBrain {
public:
    explicit AlertBrain(const AlertTimers& timers) : timers_(timers) {}

    AlertState state() const { return state_; }

    // One fixed tick. True if the state changed.
    bool update(const AlertSignals& signals, float stepSeconds);

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(state_, secondsLeft_, heardSeconds_, peak_, unseenSeconds_, stuckSeconds_);
    }

private:
    bool enter(AlertState state);

    AlertTimers timers_;
    AlertState state_ = AlertState::Calm;
    float secondsLeft_ = 0.0f;   // of looking or searching
    float heardSeconds_ = 0.0f;  // while suspicious
    float peak_ = 0.0f;          // highest awareness while suspicious
    float unseenSeconds_ = 0.0f; // while alerted
    float stuckSeconds_ = 0.0f;  // while returning
};

} // namespace ns::ai
