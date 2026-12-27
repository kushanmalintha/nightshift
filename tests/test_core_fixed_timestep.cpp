#include "core/fixed_timestep.h"

#include <doctest/doctest.h>

using ns::core::FixedTimestep;

TEST_CASE("fixed timestep runs whole ticks and keeps the remainder") {
    FixedTimestep timestep(0.125, 1.0);

    CHECK(timestep.advance(0.0625) == 0);
    CHECK(timestep.alpha() == doctest::Approx(0.5));
    CHECK(timestep.advance(0.0625) == 1);
    CHECK(timestep.alpha() == doctest::Approx(0.0));
    CHECK(timestep.advance(0.3125) == 2);
    CHECK(timestep.alpha() == doctest::Approx(0.5));
}

TEST_CASE("fixed timestep limits catch-up after a long frame and ignores negative time") {
    FixedTimestep timestep(0.125, 0.5);

    CHECK(timestep.advance(10.0) == 4);
    CHECK(timestep.advance(-5.0) == 0);
    CHECK(timestep.alpha() == doctest::Approx(0.0));
}

TEST_CASE("default timestep is 60 Hz") {
    FixedTimestep timestep;
    CHECK(timestep.step() == doctest::Approx(1.0 / 60.0));

    int ticks = 0;
    for (int i = 0; i < 1440; ++i) { // ten seconds of 144 Hz frames
        ticks += timestep.advance(1.0 / 144.0);
    }
    CHECK(ticks >= 599);
    CHECK(ticks <= 600);
}
