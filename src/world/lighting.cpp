#include "world/lighting.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>

namespace ns::world {

ConeCosines coneCosines(const Light& light, const LightingSettings& settings) {
    if (light.type != LightType::Spot) {
        return {-2.0f, -3.0f};
    }
    const float half = glm::radians(light.coneDegrees) * 0.5f;
    return {glm::cos(half * settings.coneInnerFraction), glm::cos(half)};
}

float lightFalloff(const Light& light, float distance, const LightingSettings& settings) {
    const float share = distance / light.range;
    const float window = std::clamp(1.0f - share * share * share * share, 0.0f, 1.0f);
    return window * window / (1.0f + settings.falloffPerSquareMetre * distance * distance);
}

float coneFactor(const Light& light, const glm::vec3& direction,
                 const LightingSettings& settings) {
    const ConeCosines cone = coneCosines(light, settings);
    return glm::smoothstep(cone.outer, cone.inner, glm::dot(direction, light.direction));
}

float luminance(const glm::vec3& color) {
    return glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));
}

} // namespace ns::world
