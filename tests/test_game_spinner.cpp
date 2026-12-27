#include "game/spinner.h"

#include <doctest/doctest.h>

#include <cmath>
#include <initializer_list>

using ns::game::Spinner;

TEST_CASE("spinner interpolates between the last two ticks") {
    Spinner spinner(60.0f);
    spinner.update(1.0f);

    CHECK(spinner.angleDegrees(0.0f) == doctest::Approx(0.0f));
    CHECK(spinner.angleDegrees(0.5f) == doctest::Approx(30.0f));
    CHECK(spinner.angleDegrees(1.0f) == doctest::Approx(60.0f));
}

TEST_CASE("spinner wraps without interpolating backwards") {
    for (const float rate : {100.0f, -100.0f}) {
        Spinner spinner(rate);
        for (int i = 0; i < 20; ++i) {
            spinner.update(1.0f);
            CHECK(spinner.angleDegrees(1.0f) - spinner.angleDegrees(0.0f) == doctest::Approx(rate));
            CHECK(std::abs(spinner.angleDegrees(1.0f)) < 360.0f);
        }
    }
}
