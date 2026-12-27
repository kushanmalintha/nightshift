#include "ai/alert.h"

#include <doctest/doctest.h>

#include <initializer_list>

using namespace ns::ai;

namespace {

constexpr float tick = 1.0f / 60.0f;
// Looks 4 s, searches 20 s, loses the player after 30 s, gives up returning after 5 s.
constexpr AlertTimers timers{4.0f, 20.0f, 30.0f, 5.0f, 0.6f, 1.5f};

// Seconds of the same signals until the state changes, or -1 if it does not.
float secondsUntilChange(AlertBrain& brain, const AlertSignals& signals, float most = 120.0f) {
    for (int i = 1; i <= static_cast<int>(most / tick); ++i) {
        if (brain.update(signals, tick)) {
            return static_cast<float>(i) * tick;
        }
    }
    return -1.0f;
}

AlertBrain in(AlertState state) {
    AlertBrain brain(timers);
    switch (state) {
    case AlertState::Calm: break;
    case AlertState::Suspicious: brain.update({.heard = true}, tick); break;
    case AlertState::Searching: brain.update({.called = true}, tick); break;
    case AlertState::Alert: brain.update({.detected = true}, tick); break;
    case AlertState::Returning:
        brain.update({.called = true}, tick);
        secondsUntilChange(brain, {});
        break;
    }
    REQUIRE(brain.state() == state);
    return brain;
}

} // namespace

TEST_CASE("a calm guard stays calm with nothing to notice") {
    AlertBrain brain(timers);
    CHECK(secondsUntilChange(brain, {}) < 0.0f);
    CHECK(brain.state() == AlertState::Calm);
}

TEST_CASE("calm and returning guards become suspicious of anything noticed") {
    for (const AlertState from : {AlertState::Calm, AlertState::Returning}) {
        for (const AlertSignals& signals :
             {AlertSignals{.noticed = true}, AlertSignals{.heard = true},
              AlertSignals{.distraction = true}}) {
            AlertBrain brain = in(from);
            CHECK(brain.update(signals, tick));
            CHECK(brain.state() == AlertState::Suspicious);
        }
    }
}

TEST_CASE("a guard that is sure it sees the player is alerted from any state") {
    for (const AlertState from : {AlertState::Calm, AlertState::Suspicious,
                                  AlertState::Searching, AlertState::Returning}) {
        AlertBrain brain = in(from);
        CHECK(brain.update({.detected = true}, tick));
        CHECK(brain.state() == AlertState::Alert);
    }
}

TEST_CASE("a called guard goes to search, unless it is already after the player") {
    for (const AlertState from :
         {AlertState::Calm, AlertState::Suspicious, AlertState::Returning}) {
        AlertBrain brain = in(from);
        CHECK(brain.update({.called = true}, tick));
        CHECK(brain.state() == AlertState::Searching);
    }
    AlertBrain alerted = in(AlertState::Alert);
    CHECK_FALSE(alerted.update({.called = true}, tick));
    CHECK(alerted.state() == AlertState::Alert);
}

TEST_CASE("a suspicious guard loses interest after looking") {
    AlertBrain brain = in(AlertState::Suspicious);
    CHECK(secondsUntilChange(brain, {}) == doctest::Approx(4.0f).epsilon(0.01));
    CHECK(brain.state() == AlertState::Calm);
}

TEST_CASE("the look only counts once a suspicious guard is there, and anew for each thing") {
    AlertBrain brain = in(AlertState::Suspicious);
    CHECK(secondsUntilChange(brain, {.travelling = true}, 30.0f) < 0.0f);
    for (int i = 0; i < 180; ++i) { // 3 s of looking
        brain.update({}, tick);
    }
    brain.update({.distraction = true}, tick);
    CHECK(secondsUntilChange(brain, {}) == doctest::Approx(4.0f).epsilon(0.01));
}

TEST_CASE("a suspicious guard that half saw the player goes to search after looking") {
    AlertBrain brain = in(AlertState::Suspicious);
    brain.update({.noticed = true, .awareness = 0.7f}, tick);
    CHECK(secondsUntilChange(brain, {}) == doctest::Approx(4.0f).epsilon(0.01));
    CHECK(brain.state() == AlertState::Searching);

    AlertBrain glimpse = in(AlertState::Suspicious);
    glimpse.update({.noticed = true, .awareness = 0.5f}, tick);
    secondsUntilChange(glimpse, {});
    CHECK(glimpse.state() == AlertState::Calm);
}

TEST_CASE("a suspicious guard that goes on hearing something goes to search") {
    AlertBrain brain = in(AlertState::Suspicious); // one tick heard already
    const float more = secondsUntilChange(brain, {.heard = true});
    CHECK(more + tick == doctest::Approx(1.5f).epsilon(0.02));
    CHECK(brain.state() == AlertState::Searching);

    AlertBrain coins = in(AlertState::Suspicious);
    CHECK(secondsUntilChange(coins, {.distraction = true}, 10.0f) < 0.0f);
}

TEST_CASE("a searching guard gives up after the search time, counted once it is there") {
    AlertBrain brain = in(AlertState::Searching);
    CHECK(secondsUntilChange(brain, {.travelling = true}, 60.0f) < 0.0f);
    CHECK(secondsUntilChange(brain, {}) == doctest::Approx(20.0f).epsilon(0.01));
    CHECK(brain.state() == AlertState::Returning);
}

TEST_CASE("something new starts the search over") {
    for (const AlertSignals& signals :
         {AlertSignals{.noticed = true}, AlertSignals{.heard = true},
          AlertSignals{.distraction = true}, AlertSignals{.called = true}}) {
        AlertBrain brain = in(AlertState::Searching);
        for (int i = 0; i < 900; ++i) { // 15 s
            brain.update({}, tick);
        }
        CHECK_FALSE(brain.update(signals, tick));
        CHECK(secondsUntilChange(brain, {}) == doctest::Approx(20.0f).epsilon(0.01));
    }
}

TEST_CASE("an alerted guard searches once it has seen nothing for long enough") {
    AlertBrain brain = in(AlertState::Alert);
    CHECK(secondsUntilChange(brain, {}) == doctest::Approx(30.0f).epsilon(0.01));
    CHECK(brain.state() == AlertState::Searching);

    for (const AlertSignals& signals :
         {AlertSignals{.seen = true}, AlertSignals{.called = true}}) {
        AlertBrain held = in(AlertState::Alert);
        for (int i = 0; i < 1500; ++i) { // 25 s
            held.update({}, tick);
        }
        held.update(signals, tick);
        CHECK(secondsUntilChange(held, {}) == doctest::Approx(30.0f).epsilon(0.01));
    }

    AlertBrain deaf = in(AlertState::Alert); // noise alone does not keep the alert up
    CHECK(secondsUntilChange(deaf, {.heard = true}) == doctest::Approx(30.0f).epsilon(0.01));
}

TEST_CASE("a returning guard is calm once back, or once it gives up on the way") {
    AlertBrain brain = in(AlertState::Returning);
    CHECK(secondsUntilChange(brain, {}) < 0.0f);
    CHECK(brain.update({.backOnRoute = true}, tick));
    CHECK(brain.state() == AlertState::Calm);

    AlertBrain stuck = in(AlertState::Returning);
    CHECK(secondsUntilChange(stuck, {.noWayBack = true}) == doctest::Approx(5.0f).epsilon(0.01));
    CHECK(stuck.state() == AlertState::Calm);
}

TEST_CASE("finding a body sends a guard to search, unless it is already after the player") {
    for (const AlertState from : {AlertState::Calm, AlertState::Suspicious, AlertState::Returning}) {
        AlertBrain brain = in(from);
        REQUIRE(brain.state() == from);
        CHECK(brain.update({.foundBody = true}, tick));
        CHECK(brain.state() == AlertState::Searching);
    }
    AlertBrain alerted = in(AlertState::Alert);
    alerted.update({.foundBody = true}, tick);
    CHECK(alerted.state() == AlertState::Alert);
}

TEST_CASE("a body found during a search starts the search over") {
    AlertBrain brain = in(AlertState::Searching);
    for (int i = 0; i < 600; ++i) {
        brain.update({}, tick);
    }
    brain.update({.foundBody = true}, tick);
    CHECK(secondsUntilChange(brain, {}) == doctest::Approx(timers.searchSeconds).epsilon(0.02));
    CHECK(brain.state() == AlertState::Returning);
}
