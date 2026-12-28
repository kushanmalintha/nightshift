#pragma once

#include <algorithm>

namespace ns::game {

// The building's alarm. It rings while any guard is alerted; after ringing for long enough
// without a break, the building goes into lockdown for good.
class Alarm {
public:
    explicit Alarm(float lockdownAfterSeconds) : lockdownAfter_(lockdownAfterSeconds) {}

    // One fixed tick. True on the tick the lockdown starts.
    bool update(bool raised, float stepSeconds) {
        ringing_ = raised;
        seconds_ = raised ? seconds_ + stepSeconds : 0.0;
        // Ticks do not add up exactly: this close to the time is the time.
        if (!lockedDown_ && seconds_ >= lockdownAfter_ - 1e-3) {
            lockedDown_ = true;
            return true;
        }
        return false;
    }

    bool ringing() const { return ringing_; }
    bool lockedDown() const { return lockedDown_; }
    float secondsToLockdown() const {
        return static_cast<float>(std::max(0.0, lockdownAfter_ - seconds_));
    }

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(seconds_, ringing_, lockedDown_);
    }

private:
    double lockdownAfter_;
    double seconds_ = 0.0;
    bool ringing_ = false;
    bool lockedDown_ = false;
};

} // namespace ns::game
