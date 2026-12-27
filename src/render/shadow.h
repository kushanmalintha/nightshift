#pragma once

#include "world/level.h"

#include <glm/mat4x4.hpp>

#include <array>
#include <cstddef>
#include <span>
#include <vector>

// The parts of shadow mapping that need no GPU.
namespace ns::render {

// Spot lights wider than this use a cube map: one flat map cannot cover them well.
inline constexpr float maxSpotMapDegrees = 150.0f;

// Point lights and very wide spot lights need all six directions.
bool needsCubeMap(const world::Light& light);

// World space to the clip space of a spot light's shadow map.
glm::mat4 spotShadowMatrix(const world::Light& light);

// The same for the six faces of a cube map, in OpenGL face order (+X, -X, +Y, -Y, +Z, -Z).
std::array<glm::mat4, 6> cubeShadowMatrices(const world::Light& light);

// Whether a box comes within the light's range.
bool lightReaches(const world::Light& light, const world::Box& box);

// The lamps that can light something in view, nearest first and at most `most` of them.
// A lamp whose level is 0 is off. levels may be shorter than lights: the rest are on.
std::vector<std::size_t> visibleLights(std::span<const world::Light> lights,
                                       std::span<const float> levels,
                                       const glm::mat4& viewProjection, const glm::vec3& eye,
                                       std::size_t most);

// Keeps track of which shadow maps are out of date. Level geometry never moves, so a map
// only needs drawing again when a moving box (a door, a part of a guard) changes within the
// light's range, or when the light itself moves (a flashlight).
class ShadowCache {
public:
    // Every shadow-casting light becomes out of date.
    void reset(std::span<const world::Light> lights);

    // Puts a light somewhere new. Its map becomes out of date if anything changed.
    void setLight(std::size_t index, const world::Light& light);

    // Takes the moving boxes as drawn this frame and returns the lights whose maps must be
    // drawn. Each is returned once per change. With `wanted`, only the lights it marks are
    // returned; the others stay out of date until they are wanted.
    std::vector<std::size_t> update(std::span<const world::Box> movingBoxes,
                                    const std::vector<bool>* wanted = nullptr);

private:
    std::vector<world::Light> lights_;
    std::vector<world::Box> previous_;
    std::vector<bool> stale_;
};

} // namespace ns::render
