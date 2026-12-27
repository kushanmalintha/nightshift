#include "render/procedural_texture.h"

#include <doctest/doctest.h>

using ns::render::makePanelTexture;

TEST_CASE("panel texture is opaque, sized and repeatable for a seed") {
    const auto a = makePanelTexture(64, 5);

    CHECK(a.width == 64);
    CHECK(a.height == 64);
    REQUIRE(a.rgba.size() == 64 * 64 * 4);
    for (std::size_t i = 3; i < a.rgba.size(); i += 4) {
        REQUIRE(a.rgba[i] == 255);
    }
    CHECK(a.rgba == makePanelTexture(64, 5).rgba);
    CHECK(a.rgba != makePanelTexture(64, 6).rgba);
}

TEST_CASE("panel texture has a darker seam than its middle") {
    const auto image = makePanelTexture(64, 5);
    const auto red = [&](int x, int y) { return image.rgba[static_cast<std::size_t>(y * 64 + x) * 4]; };

    CHECK(red(0, 32) < red(32, 32));
    CHECK(red(32, 63) < red(32, 32));
}
