#include "game/health.h"

#include <algorithm>
#include <cmath>

namespace ns::game {

void Health::damage(float amount) {
    value_ = std::max(0.0f, value_ - std::max(0.0f, amount));
}

void Health::update(float stepSeconds) {
    if (dead()) {
        return;
    }
    const float target =
        std::min(settings_.max, std::ceil(value_ / settings_.step) * settings_.step);
    value_ = std::min(target, value_ + settings_.regenPerSecond * stepSeconds);
}

float fallDamage(float metres, float startsAt, float lethalAt, float maxHealth) {
    return std::clamp((metres - startsAt) / (lethalAt - startsAt), 0.0f, 1.0f) * maxHealth;
}

} // namespace ns::game
