#include "game/hud_state.h"

#include <doctest/doctest.h>

using namespace ns::game;

namespace {
constexpr float tick = 1.0f / 60.0f;
}

TEST_CASE("the meter smooths towards a new value within the set time") {
    HudTracker tracker({0.15f, 0.4f});
    tracker.update(tick, {80.0f});
    CHECK(tracker.state().visibility == 80.0f); // no ramp at the start

    tracker.update(tick, {20.0f});
    CHECK(tracker.state().visibility < 80.0f);
    CHECK(tracker.state().visibility > 20.0f);
    for (int i = 0; i < 9; ++i) { // 0.15 s in all
        tracker.update(tick, {20.0f});
    }
    CHECK(tracker.state().visibility == doctest::Approx(20.0f).epsilon(0.2));
}

TEST_CASE("a landing stays on the noise meter for a moment") {
    HudTracker tracker({0.15f, 0.4f});
    tracker.update(tick, {0.0f, 14.0f, true});
    tracker.update(tick, {0.0f, 0.0f, false});
    CHECK(tracker.state().noiseMetres == 14.0f);

    for (int i = 0; i < 30; ++i) {
        tracker.update(tick, {});
    }
    CHECK(tracker.state().noiseMetres == 0.0f);
}
