#include "game/spinner.h"

namespace ns::game {

void Spinner::update(float stepSeconds) {
    previous_ = current_;
    current_ += rate_ * stepSeconds;

    // Wrap both together so interpolation never jumps the long way round.
    if (current_ >= 360.0f) {
        current_ -= 360.0f;
        previous_ -= 360.0f;
    } else if (current_ <= -360.0f) {
        current_ += 360.0f;
        previous_ += 360.0f;
    }
}

} // namespace ns::game
