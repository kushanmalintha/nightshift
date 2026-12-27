#include "core/assert.h"

#include <doctest/doctest.h>

#include <source_location>
#include <string>

TEST_CASE("assert message names the expression, reason and location") {
    const auto location = std::source_location::current();
    const std::string text = ns::core::formatAssertMessage("x > 0", "x must be positive", location);

    CHECK(text.find("x > 0") != std::string::npos);
    CHECK(text.find("x must be positive") != std::string::npos);
    CHECK(text.find("test_core_assert.cpp:" + std::to_string(location.line())) != std::string::npos);
}

TEST_CASE("a passing assertion evaluates its condition only in debug builds") {
    int evaluations = 0;
    NS_ASSERT(++evaluations > 0, "counts evaluations");

#ifdef NDEBUG
    CHECK(evaluations == 0);
#else
    CHECK(evaluations == 1);
#endif
}
