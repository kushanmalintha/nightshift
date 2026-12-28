#include "render/humanoid.h"
#include "render/mesh.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

using namespace ns::render;

namespace {

Figure standing() {
    Figure figure;
    figure.feet = {3, 1, -2};
    figure.torch = {1.2f, 0.18f, 0.22f};
    return figure;
}

glm::vec3 lensCentre(const Figure& figure) {
    for (const FigurePart& part : figureParts(figure)) {
        if (part.color == FigureColor::Lens) {
            return glm::vec3(part.transform[3]);
        }
    }
    FAIL("no lens");
    return {};
}

} // namespace

TEST_CASE("a figure stands on its feet and is as tall as asked") {
    const Figure figure = standing();
    float low = 100.0f;
    float high = -100.0f;
    for (const FigurePart& part : figureParts(figure)) {
        const auto box = partBounds(part);
        low = std::min(low, box.center.y - box.size.y * 0.5f);
        high = std::max(high, box.center.y + box.size.y * 0.5f);
        CHECK(glm::length(glm::vec2(box.center.x - 3, box.center.z + 2)) < 0.6f);
    }
    CHECK(low == doctest::Approx(1.0f).epsilon(0.02));
    CHECK(high == doctest::Approx(2.8f).epsilon(0.02));
}

TEST_CASE("the flashlight is in front of the figure, on its right, whichever way it faces") {
    Figure figure = standing();
    const glm::vec3 south = lensCentre(figure) - figure.feet; // facing +Z, right is -X
    CHECK(south.z > 0.3f);
    CHECK(south.x == doctest::Approx(-0.22f));

    figure.yawDegrees = 90.0f; // facing -X, right is -Z
    const glm::vec3 west = lensCentre(figure) - figure.feet;
    CHECK(west.x < -0.3f);
    CHECK(west.z == doctest::Approx(-0.22f));
}

TEST_CASE("walking swings the legs apart") {
    Figure figure = standing();
    const auto still = figureParts(figure);
    figure.legDegrees = 30.0f;
    const auto walking = figureParts(figure);

    // The first four parts are the two legs and their boots, left first.
    CHECK(walking[0].transform[3].z > still[0].transform[3].z + 0.1f);
    CHECK(walking[2].transform[3].z < still[2].transform[3].z - 0.1f);
}

TEST_CASE("a heavy guard is broader than a patrol guard and no taller to speak of") {
    const auto size = [](const Figure& figure) {
        glm::vec3 low(100.0f);
        glm::vec3 high(-100.0f);
        for (const FigurePart& part : figureParts(figure)) {
            const auto box = partBounds(part);
            low = glm::min(low, box.center - box.size * 0.5f);
            high = glm::max(high, box.center + box.size * 0.5f);
        }
        return high - low;
    };
    Figure figure = standing();
    const glm::vec3 patrol = size(figure);
    figure.heavy = true;
    const glm::vec3 big = size(figure);

    CHECK(big.x > patrol.x + 0.1f);
    CHECK(big.y == doctest::Approx(patrol.y).epsilon(0.05));
}

TEST_CASE("an oriented box is turned, placed and one colour") {
    MeshData mesh;
    const glm::mat4 turned = glm::rotate(glm::translate(glm::mat4(1.0f), {5, 0, 0}),
                                         glm::radians(90.0f), glm::vec3(0, 1, 0));
    appendOrientedBox(mesh, turned, {2, 1, 0.5f}, {0.25f, 0.5f});

    REQUIRE(mesh.vertices.size() == 24);
    for (const Vertex& vertex : mesh.vertices) {
        CHECK(std::abs(vertex.position.x - 5.0f) == doctest::Approx(0.25f));
        CHECK(std::abs(vertex.position.z) == doctest::Approx(1.0f));
        CHECK(glm::length(vertex.normal) == doctest::Approx(1.0f));
        CHECK(glm::dot(vertex.normal, vertex.position - glm::vec3(5, 0, 0)) > 0.0f);
        CHECK(vertex.uv == glm::vec2(0.25f, 0.5f));
    }
}

TEST_CASE("the palette has one texel per colour and only lights and pickups glow") {
    const Image palette = makeFigurePalette();
    REQUIRE(palette.width == static_cast<int>(FigureColor::Count));
    REQUIRE(palette.rgba.size() == static_cast<std::size_t>(palette.width) * 4);
    for (int i = 0; i < palette.width; ++i) {
        const auto color = static_cast<FigureColor>(i);
        const bool glows = color == FigureColor::Lens || color == FigureColor::Core ||
                           color == FigureColor::Card || color == FigureColor::Cash ||
                           color == FigureColor::Red || color == FigureColor::Green ||
                           color == FigureColor::Amber;
        CHECK((palette.rgba[static_cast<std::size_t>(i) * 4 + 3] == 0) == glows);
    }
}

TEST_CASE("signal colours replace the red, green and amber, which still glow, and no other") {
    const Image own = makeFigurePalette();
    const Image other = makeFigurePalette(
        SignalColors{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}});
    REQUIRE(other.rgba.size() == own.rgba.size());
    const auto texel = [](const Image& image, FigureColor color) {
        const auto at = static_cast<std::ptrdiff_t>(color) * 4;
        return std::vector<std::uint8_t>(image.rgba.begin() + at, image.rgba.begin() + at + 4);
    };
    CHECK(texel(other, FigureColor::Red) == std::vector<std::uint8_t>{255, 0, 0, 0});
    CHECK(texel(other, FigureColor::Green) == std::vector<std::uint8_t>{0, 255, 0, 0});
    CHECK(texel(other, FigureColor::Amber) == std::vector<std::uint8_t>{0, 0, 255, 0});
    for (int i = 0; i < own.width; ++i) {
        const auto color = static_cast<FigureColor>(i);
        if (color != FigureColor::Red && color != FigureColor::Green &&
            color != FigureColor::Amber) {
            CHECK(texel(other, color) == texel(own, color));
        }
    }
}
