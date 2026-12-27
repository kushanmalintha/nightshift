#include "render/bitmap_font.h"
#include "render/canvas.h"

#include <doctest/doctest.h>

#include <string>

using namespace ns::render;

TEST_CASE("the font has every character the HUD needs") {
    const std::string needed =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,:-+%/()!'$<>";
    for (const char character : needed) {
        CAPTURE(character);
        CHECK(glyphFor(character) != glyphFor('?'));
    }
    CHECK(glyphFor('a') != glyphFor('A')); // the menus are set in mixed case
    CHECK(glyphFor('~') == glyphFor('?'));
    CHECK(textWidth("AB", 1) == 11);
    CHECK(textWidth("", 1) == 0);
}

TEST_CASE("text stays inside the box its size says") {
    Canvas canvas;
    canvas.text(10, 20, "W8", 3, 1, {1, 1, 1, 1});
    REQUIRE_FALSE(canvas.vertices().empty());
    for (const CanvasVertex& vertex : canvas.vertices()) {
        CHECK(vertex.position.x >= 10.0f);
        CHECK(vertex.position.x <= 10.0f + 3.0f * static_cast<float>(textWidth("W8", 1)));
        CHECK(vertex.position.y >= 20.0f);
        CHECK(vertex.position.y <= 20.0f + 3.0f * glyphHeight);
    }
}

TEST_CASE("shapes become triangles and empty rectangles are skipped") {
    Canvas canvas;
    canvas.rect(0, 0, 4, 4, {1, 1, 1, 1});
    CHECK(canvas.vertices().size() == 6);
    canvas.rect(0, 0, 0, 4, {1, 1, 1, 1});
    CHECK(canvas.vertices().size() == 6);

    canvas.clear();
    canvas.panel(0, 0, 100, 50, 4, 1, {0, 0, 0, 1}, {1, 1, 1, 1});
    CHECK(canvas.vertices().size() % 3 == 0);
    for (const CanvasVertex& vertex : canvas.vertices()) {
        CHECK(vertex.position.x >= -0.001f);
        CHECK(vertex.position.x <= 100.001f);
    }
}

TEST_CASE("a ring covers its share of a turn, from the top clockwise") {
    Canvas canvas;
    canvas.ring({100, 100}, 10.0f, 20.0f, 0.0f, {1, 1, 1, 1});
    CHECK(canvas.vertices().empty());

    canvas.ring({100, 100}, 10.0f, 20.0f, 0.25f, {1, 1, 1, 1});
    REQUIRE_FALSE(canvas.vertices().empty());
    for (const CanvasVertex& vertex : canvas.vertices()) {
        CHECK(vertex.position.x >= 99.9f); // the top right quarter
        CHECK(vertex.position.y <= 100.1f);
        CHECK(vertex.position.x <= 120.1f);
        CHECK(vertex.position.y >= 79.9f);
    }
}
