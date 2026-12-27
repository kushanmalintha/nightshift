#include "render/shadow.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

#include <cmath>
#include <vector>

using namespace ns::render;
using ns::world::Box;
using ns::world::Light;
using ns::world::LightType;

namespace {

Light spot(float cone, const glm::vec3& direction = {0, -1, 0}) {
    Light light;
    light.type = LightType::Spot;
    light.position = {1, 3, 2};
    light.direction = direction;
    light.coneDegrees = cone;
    light.range = 8.0f;
    return light;
}

Light point(const glm::vec3& position) {
    Light light;
    light.position = position;
    light.range = 4.0f;
    return light;
}

// Normalised device coordinates of a world point.
glm::vec3 project(const glm::mat4& matrix, const glm::vec3& position) {
    const glm::vec4 clip = matrix * glm::vec4(position, 1.0f);
    CHECK(clip.w > 0.0f);
    return glm::vec3(clip) / clip.w;
}

Box doorAt(float x) {
    return {"door", {x, 1, 0}, {1.4f, 2.2f, 0.15f}, ns::world::Material::Metal};
}

} // namespace

TEST_CASE("point lights and very wide spot lights use cube maps") {
    CHECK(needsCubeMap(point({0, 0, 0})));
    CHECK_FALSE(needsCubeMap(spot(130.0f)));
    CHECK(needsCubeMap(spot(170.0f)));
}

TEST_CASE("a spot shadow map covers the cone, also when pointing straight down") {
    for (const glm::vec3 direction : {glm::vec3(0, -1, 0), glm::normalize(glm::vec3(1, -0.2f, 0))}) {
        const Light light = spot(90.0f, direction);
        const glm::mat4 matrix = spotShadowMatrix(light);

        const glm::vec3 centre = project(matrix, light.position + direction * 2.0f);
        CHECK(std::abs(centre.x) < 1e-4f);
        CHECK(std::abs(centre.y) < 1e-4f);
    }

    // At 2 m below a 90 degree cone, points up to 2 m out are inside the map.
    const Light light = spot(90.0f);
    const glm::mat4 matrix = spotShadowMatrix(light);
    const glm::vec3 inside = project(matrix, light.position + glm::vec3(1.9f, -2.0f, 0));
    CHECK(std::max(std::abs(inside.x), std::abs(inside.y)) < 1.0f);
    const glm::vec3 outside = project(matrix, light.position + glm::vec3(2.1f, -2.0f, 0));
    CHECK(std::max(std::abs(outside.x), std::abs(outside.y)) > 1.0f);
}

TEST_CASE("each cube face looks along its own axis") {
    const Light light = point({1, 2, 3});
    const auto matrices = cubeShadowMatrices(light);
    const glm::vec3 axes[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

    for (int face = 0; face < 6; ++face) {
        const glm::vec3 ndc = project(matrices[static_cast<std::size_t>(face)],
                                      light.position + axes[face] * 2.0f);
        CHECK(std::abs(ndc.x) < 1e-4f);
        CHECK(std::abs(ndc.y) < 1e-4f);
    }
}

TEST_CASE("a light reaches boxes within its range") {
    const Light light = point({0, 1, 0});
    CHECK(lightReaches(light, doorAt(0)));
    CHECK(lightReaches(light, doorAt(4.5f)));
    CHECK_FALSE(lightReaches(light, doorAt(5.0f)));
}

TEST_CASE("shadow maps are drawn once, then again only when a door in range moves") {
    std::vector<Light> lights{point({0, 1, 0}), point({20, 1, 0}), point({0, 1, 1})};
    lights[2].castsShadow = false;

    ShadowCache cache;
    cache.reset(lights);
    std::vector<Box> boxes{doorAt(1.0f)};

    CHECK(cache.update(boxes) == std::vector<std::size_t>{0, 1});
    CHECK(cache.update(boxes).empty());

    boxes[0] = doorAt(1.2f); // only near the first light
    CHECK(cache.update(boxes) == std::vector<std::size_t>{0});
    CHECK(cache.update(boxes).empty());

    boxes[0] = doorAt(20.0f); // left the first, reached the second
    CHECK(cache.update(boxes) == std::vector<std::size_t>{0, 1});

    cache.reset(lights);
    CHECK(cache.update(boxes) == std::vector<std::size_t>{0, 1});
}

TEST_CASE("a map nobody wants stays out of date until somebody does") {
    const std::vector<Light> lights{point({0, 1, 0}), point({0, 1, 1})};
    ShadowCache cache;
    cache.reset(lights);
    const std::vector<bool> first{true, false};
    const std::vector<bool> both{true, true};

    CHECK(cache.update({}, &first) == std::vector<std::size_t>{0});
    CHECK(cache.update({}, &first).empty());
    CHECK(cache.update({}, &both) == std::vector<std::size_t>{1});
}

TEST_CASE("only lamps that can light the view are chosen, nearest first") {
    // Looking down -Z from the origin.
    const glm::mat4 view = glm::perspective(glm::radians(70.0f), 1.6f, 0.05f, 200.0f);
    std::vector<Light> lights{point({0, 1, -30}), point({0, 1, -8}), point({0, 1, 40}),
                              point({0, 1, -3}), point({0, 1, 2})};

    // Behind and out of reach is left out; behind but reaching into view is kept.
    CHECK(visibleLights(lights, {}, view, {0, 0, 0}, 8) ==
          std::vector<std::size_t>{4, 3, 1, 0});
    CHECK(visibleLights(lights, {}, view, {0, 0, 0}, 2) == std::vector<std::size_t>{4, 3});

    const std::vector<float> off{1.0f, 1.0f, 1.0f, 0.0f};
    CHECK(visibleLights(lights, off, view, {0, 0, 0}, 8) == std::vector<std::size_t>{4, 1, 0});
}

TEST_CASE("a light's map is drawn again when the light itself moves") {
    std::vector<Light> lights{point({0, 1, 0}), spot(45.0f)};
    ShadowCache cache;
    cache.reset(lights);
    CHECK(cache.update({}) == std::vector<std::size_t>{0, 1});

    cache.setLight(1, lights[1]);
    CHECK(cache.update({}).empty());

    lights[1].position.x += 0.1f;
    cache.setLight(1, lights[1]);
    CHECK(cache.update({}) == std::vector<std::size_t>{1});

    lights[1].direction = glm::normalize(glm::vec3(0.2f, -1, 0));
    cache.setLight(1, lights[1]);
    CHECK(cache.update({}) == std::vector<std::size_t>{1});
}
