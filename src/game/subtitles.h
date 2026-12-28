#pragma once

#include "game/hud_state.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

namespace ns::game {

// Which side of a listener facing yawDegrees something is on, along the ground. None for what
// is all but on top of the listener.
Side sideOf(const glm::vec3& listener, float yawDegrees, const glm::vec3& source);

// The captions on screen: each stays a while, and the same sound again keeps it there.
class Subtitles {
public:
    Subtitles(float seconds, std::size_t most) : seconds_(seconds), most_(most) {}

    void add(Caption caption, Side side);
    void update(float stepSeconds);
    void clear();
    // The oldest first.
    const std::vector<Subtitle>& lines() const { return lines_; }

private:
    float seconds_;
    std::size_t most_;
    std::vector<Subtitle> lines_;
    std::vector<float> left_; // seconds left of each line
};

} // namespace ns::game
