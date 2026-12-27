#include "render/shadow.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>

namespace ns::render {
namespace {

constexpr float nearPlane = 0.05f;

glm::mat4 projection(float degrees, float range) {
    return glm::perspective(glm::radians(degrees), 1.0f, nearPlane, range);
}

} // namespace

bool needsCubeMap(const world::Light& light) {
    return light.type == world::LightType::Point || light.coneDegrees > maxSpotMapDegrees;
}

glm::mat4 spotShadowMatrix(const world::Light& light) {
    // Any up vector works as long as it is not parallel to the light.
    const glm::vec3 up =
        std::abs(light.direction.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    return projection(light.coneDegrees, light.range) *
           glm::lookAt(light.position, light.position + light.direction, up);
}

std::array<glm::mat4, 6> cubeShadowMatrices(const world::Light& light) {
    const std::array<glm::vec3, 6> directions{glm::vec3{1, 0, 0},  glm::vec3{-1, 0, 0},
                                              glm::vec3{0, 1, 0},  glm::vec3{0, -1, 0},
                                              glm::vec3{0, 0, 1},  glm::vec3{0, 0, -1}};
    const std::array<glm::vec3, 6> ups{glm::vec3{0, -1, 0}, glm::vec3{0, -1, 0},
                                       glm::vec3{0, 0, 1},  glm::vec3{0, 0, -1},
                                       glm::vec3{0, -1, 0}, glm::vec3{0, -1, 0}};
    std::array<glm::mat4, 6> matrices{};
    for (std::size_t face = 0; face < matrices.size(); ++face) {
        matrices[face] =
            projection(90.0f, light.range) *
            glm::lookAt(light.position, light.position + directions[face], ups[face]);
    }
    return matrices;
}

bool lightReaches(const world::Light& light, const world::Box& box) {
    const glm::vec3 half = box.size * 0.5f;
    const glm::vec3 closest =
        glm::clamp(light.position, box.center - half, box.center + half);
    return glm::distance(closest, light.position) < light.range;
}

void ShadowCache::reset(std::span<const world::Light> lights) {
    lights_.assign(lights.begin(), lights.end());
    previous_.clear();
    stale_.assign(lights_.size(), true);
}

void ShadowCache::setLight(std::size_t index, const world::Light& light) {
    world::Light& old = lights_[index];
    if (old.position != light.position || old.direction != light.direction ||
        old.range != light.range || old.coneDegrees != light.coneDegrees) {
        stale_[index] = true;
    }
    old = light;
}

std::vector<std::size_t> ShadowCache::update(std::span<const world::Box> movingBoxes) {
    const bool sameSet = movingBoxes.size() == previous_.size();
    for (std::size_t i = 0; i < movingBoxes.size(); ++i) {
        const world::Box& now = movingBoxes[i];
        if (sameSet && now.center == previous_[i].center && now.size == previous_[i].size) {
            continue;
        }
        for (std::size_t light = 0; light < lights_.size(); ++light) {
            if (lightReaches(lights_[light], now) ||
                (sameSet && lightReaches(lights_[light], previous_[i]))) {
                stale_[light] = true;
            }
        }
    }
    previous_.assign(movingBoxes.begin(), movingBoxes.end());

    std::vector<std::size_t> redraw;
    for (std::size_t light = 0; light < lights_.size(); ++light) {
        if (stale_[light] && lights_[light].castsShadow) {
            redraw.push_back(light);
        }
        stale_[light] = false;
    }
    return redraw;
}

} // namespace ns::render
