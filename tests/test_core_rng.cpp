#include "core/rng.h"

#include <doctest/doctest.h>

using ns::core::Rng;

TEST_CASE("rng matches the PCG32 reference sequence") {
    Rng rng(42u, 54u);
    CHECK(rng.next() == 0xa15c02b7u);
    CHECK(rng.next() == 0x7b47f409u);
    CHECK(rng.next() == 0xba1d3330u);
}

TEST_CASE("rng repeats for the same seed and differs for another") {
    Rng a(7);
    Rng b(7);
    Rng c(8);
    bool differs = false;
    for (int i = 0; i < 32; ++i) {
        const auto value = a.next();
        CHECK(value == b.next());
        differs = differs || value != c.next();
    }
    CHECK(differs);
}

TEST_CASE("rng floats are at least 0 and below 1") {
    Rng rng(3);
    for (int i = 0; i < 10000; ++i) {
        const float value = rng.nextFloat();
        REQUIRE(value >= 0.0f);
        REQUIRE(value < 1.0f);
    }
}
