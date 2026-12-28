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

TEST_CASE("damage turns the edges red, and they fade") {
    HudTracker tracker({0.15f, 0.4f, 1.5f, 25.0f, 2.0f});
    tracker.update(tick, {.damage = 25.0f});
    CHECK(tracker.state().damageFlash == doctest::Approx(1.0f));
    for (int i = 0; i < 45; ++i) { // half the fade
        tracker.update(tick, {});
    }
    CHECK(tracker.state().damageFlash == doctest::Approx(0.5f).epsilon(0.02));
    for (int i = 0; i < 46; ++i) {
        tracker.update(tick, {});
    }
    CHECK(tracker.state().damageFlash == 0.0f);
}

TEST_CASE("the checkpoint message stays a moment") {
    HudTracker tracker({0.15f, 0.4f, 1.5f, 25.0f, 2.0f});
    tracker.update(tick, {.checkpoint = true});
    CHECK(tracker.state().checkpointMessage);
    for (int i = 0; i < 110; ++i) {
        tracker.update(tick, {});
    }
    CHECK(tracker.state().checkpointMessage);
    for (int i = 0; i < 20; ++i) {
        tracker.update(tick, {});
    }
    CHECK_FALSE(tracker.state().checkpointMessage);
}

TEST_CASE("a missed check-in is announced for a while") {
    HudTimings timings;
    timings.messageSeconds = 1.0f;
    HudTracker tracker(timings);
    tracker.update(0.1f, {});
    CHECK_FALSE(tracker.state().missedCheckInMessage);

    HudInput missed;
    missed.missedCheckIn = true;
    tracker.update(0.1f, missed);
    CHECK(tracker.state().missedCheckInMessage);
    CHECK_FALSE(tracker.state().checkpointMessage);
    for (int i = 0; i < 12; ++i) {
        tracker.update(0.1f, {});
    }
    CHECK_FALSE(tracker.state().missedCheckInMessage);
}
