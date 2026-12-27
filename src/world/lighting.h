#pragma once

#include "world/level.h"

#include <glm/vec3.hpp>

namespace ns::world {

// How lamp light spreads. The renderer (shaders/lit.frag) and the visibility value both use
// these, so the meter agrees with the picture (docs/DECISIONS.md D-009).
struct LightingSettings {
    float falloffPerSquareMetre = 0.2f; // higher makes light fade sooner
    float coneInnerFraction = 0.8f;     // part of a spot cone at full strength
};

// Cosines of the half angles where a spot starts to fade and where it ends.
struct ConeCosines {
    float inner = 0.0f;
    float outer = 0.0f;
};

// Point lights get limits that every direction passes.
ConeCosines coneCosines(const Light& light, const LightingSettings& settings);

// Share of a lamp's intensity left at a distance. Exactly zero from its range on.
float lightFalloff(const Light& light, float distance, const LightingSettings& settings);

// Share left in a direction: 1 inside a spot's inner cone, 0 outside it. direction runs
// from the lamp and has unit length.
float coneFactor(const Light& light, const glm::vec3& direction, const LightingSettings& settings);

// How bright a linear colour looks.
float luminance(const glm::vec3& color);

} // namespace ns::world
