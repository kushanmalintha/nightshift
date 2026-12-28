#include "game/subtitles.h"

#include "core/angles.h"

#include <cmath>

namespace ns::game {

Side sideOf(const glm::vec3& listener, float yawDegrees, const glm::vec3& source) {
    constexpr float onTop = 0.5f; // metres
    const glm::vec3 to = source - listener;
    if (std::hypot(to.x, to.z) < onTop) {
        return Side::None;
    }
    const glm::vec3 ahead = core::heading(yawDegrees);
    // A quarter turn on is the listener's right, as for the stereo pan.
    const glm::vec3 right = core::heading(yawDegrees + 90.0f);
    const float forward = to.x * ahead.x + to.z * ahead.z;
    const float across = to.x * right.x + to.z * right.z;
    if (std::abs(forward) >= std::abs(across)) {
        return forward >= 0.0f ? Side::Ahead : Side::Behind;
    }
    return across >= 0.0f ? Side::Right : Side::Left;
}

void Subtitles::add(Caption caption, Side side) {
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].caption == caption) {
            lines_[i].side = side;
            left_[i] = seconds_;
            return;
        }
    }
    if (most_ == 0) {
        return;
    }
    if (lines_.size() >= most_) {
        lines_.erase(lines_.begin());
        left_.erase(left_.begin());
    }
    lines_.push_back({caption, side});
    left_.push_back(seconds_);
}

void Subtitles::update(float stepSeconds) {
    for (std::size_t i = lines_.size(); i-- > 0;) {
        left_[i] -= stepSeconds;
        if (left_[i] <= 0.0f) {
            lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
            left_.erase(left_.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }
}

void Subtitles::clear() {
    lines_.clear();
    left_.clear();
}

} // namespace ns::game
