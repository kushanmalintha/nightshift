#include "render/color.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ns::render {

float rollOff(float value, float knee) {
    if (value <= knee) {
        return value;
    }
    const float room = 1.0f - knee;
    return knee + room * (1.0f - std::exp(-(value - knee) / room));
}

glm::vec3 toneMap(const glm::vec3& linear, float knee) {
    const float peak = std::max({linear.r, linear.g, linear.b});
    return peak <= knee ? linear : linear * (rollOff(peak, knee) / peak);
}

float luminance(const glm::vec3& color) {
    return glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));
}

glm::vec3 applyGrade(const glm::vec3& shown, const world::ColorGrade& grade) {
    // One tint for the dark end and one for the light end.
    const float along = glm::smoothstep(0.0f, 1.0f, luminance(shown));
    glm::vec3 color = shown * glm::mix(grade.shadowTint, grade.highlightTint, along);
    color = glm::mix(glm::vec3(luminance(color)), color, grade.saturation);
    color = glm::clamp(color, 0.0f, 1.0f);
    // An S-curve that leaves black and white where they are.
    const glm::vec3 curve = color * color * (3.0f - 2.0f * color);
    color += (curve - color) * (grade.contrast - 1.0f);
    return glm::clamp(color, 0.0f, 1.0f);
}

std::vector<glm::ivec2> bloomSizes(int width, int height, int levels) {
    std::vector<glm::ivec2> sizes;
    glm::ivec2 size(width, height);
    for (int i = 0; i < levels; ++i) {
        size /= 2;
        if (size.x < 2 || size.y < 2) {
            break;
        }
        sizes.push_back(size);
    }
    return sizes;
}

} // namespace ns::render
