#include "game/alarm.h"
#include "game/health.h"

#include <doctest/doctest.h>

using namespace ns::game;

namespace {
constexpr float tick = 1.0f / 60.0f;
}

TEST_CASE("health heals up to the next step and no further") {
    Health health({100.0f, 25.0f, 2.0f});
    health.damage(40.0f);
    CHECK(health.value() == 60.0f);
    for (int i = 0; i < 60; ++i) {
        health.update(tick);
    }
    CHECK(health.value() == doctest::Approx(62.0f));
    for (int i = 0; i < 1200; ++i) {
        health.update(tick);
    }
    CHECK(health.value() == 75.0f);

    health.damage(25.0f); // lands on a step: nothing to heal
    for (int i = 0; i < 600; ++i) {
        health.update(tick);
    }
    CHECK(health.value() == 50.0f);
}

TEST_CASE("four blows of 25 kill, and the dead do not heal") {
    Health health({100.0f, 25.0f, 2.0f});
    for (int i = 0; i < 3; ++i) {
        health.damage(25.0f);
    }
    CHECK_FALSE(health.dead());
    health.damage(30.0f);
    CHECK(health.dead());
    health.update(10.0f);
    CHECK(health.value() == 0.0f);
}

TEST_CASE("falls hurt from 4 m and kill at 12 m") {
    CHECK(fallDamage(0.9f, 4.0f, 12.0f, 100.0f) == 0.0f);
    CHECK(fallDamage(4.0f, 4.0f, 12.0f, 100.0f) == 0.0f);
    CHECK(fallDamage(8.0f, 4.0f, 12.0f, 100.0f) == doctest::Approx(50.0f));
    CHECK(fallDamage(12.0f, 4.0f, 12.0f, 100.0f) == doctest::Approx(100.0f));
    CHECK(fallDamage(40.0f, 4.0f, 12.0f, 100.0f) == doctest::Approx(100.0f));
}

TEST_CASE("an alarm that rings for 60 s without a break means lockdown") {
    Alarm alarm(60.0f);
    int started = 0;
    for (int i = 0; i < 59 * 60; ++i) {
        started += alarm.update(true, tick) ? 1 : 0;
    }
    CHECK(started == 0);
    CHECK(alarm.secondsToLockdown() == doctest::Approx(1.0f).epsilon(0.01));
    for (int i = 0; i < 60; ++i) {
        started += alarm.update(true, tick) ? 1 : 0;
    }
    CHECK(started == 1);
    CHECK(alarm.lockedDown());

    alarm.update(false, tick);
    CHECK_FALSE(alarm.ringing());
    CHECK(alarm.lockedDown()); // for good
}

TEST_CASE("a quiet moment starts the alarm's count over") {
    Alarm alarm(60.0f);
    for (int i = 0; i < 50 * 60; ++i) {
        alarm.update(true, tick);
    }
    alarm.update(false, tick);
    CHECK(alarm.secondsToLockdown() == doctest::Approx(60.0f));
    for (int i = 0; i < 50 * 60; ++i) {
        alarm.update(true, tick);
    }
    CHECK_FALSE(alarm.lockedDown());
}
