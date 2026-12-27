#pragma once

namespace ns::core {

// Turns variable frame times into a whole number of fixed logic ticks (docs/ARCHITECTURE.md section 3).
class FixedTimestep {
public:
    explicit FixedTimestep(double stepSeconds = 1.0 / 60.0, double maxFrameSeconds = 0.25);

    // Adds one frame of real time and returns how many ticks to run now.
    [[nodiscard]] int advance(double frameSeconds);

    // How far the current frame is between the last tick and the next one, 0 to 1.
    double alpha() const { return accumulator_ / step_; }

    double step() const { return step_; }

private:
    double step_;
    double maxFrame_;
    double accumulator_ = 0.0;
};

} // namespace ns::core
