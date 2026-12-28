#pragma once

#include "world/level.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <vector>

// The maths of the post-processing passes: the colour maths of shaders/post_composite.frag, kept here as well so that it can be tested
// without a GPU. A change to one must be made in the other.
namespace ns::render {

// Unchanged up to knee, then easing towards 1 without ever passing it. knee is below 1.
float rollOff(float value, float knee);

// Brings a linear colour into range by its largest channel, so that the hue is kept.
glm::vec3 toneMap(const glm::vec3& linear, float knee);

// Brightness of a colour as the eye weighs it.
float luminance(const glm::vec3& color);

// Grades a colour as shown on screen, 0 to 1. Black stays black.
glm::vec3 applyGrade(const glm::vec3& shown, const world::ColorGrade& grade);

// The sizes of the bloom chain for a picture: each half the one before, the first half the
// picture. It stops early rather than go below two pixels a side.
std::vector<glm::ivec2> bloomSizes(int width, int height, int levels);

} // namespace ns::render
