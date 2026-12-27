#pragma once

namespace ns::game {

// An angle that turns at a constant rate, updated on the fixed tick and interpolated for drawing.
class Spinner {
public:
    explicit Spinner(float degreesPerSecond) : rate_(degreesPerSecond) {}

    void update(float stepSeconds);

    // alpha is how far the frame is between the previous tick (0) and the current one (1).
    float angleDegrees(float alpha) const { return previous_ + (current_ - previous_) * alpha; }

private:
    float rate_;
    float previous_ = 0.0f;
    float current_ = 0.0f;
};

} // namespace ns::game
