#pragma once

#include "render/gl_handle.h"
#include "render/shader.h"
#include "world/level.h"

#include <glm/mat4x4.hpp>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace ns::render {

struct ShadowSettings {
    int spotMapSize = 0; // pixels along each side
    int pointMapSize = 0;
    float depthBias = 0.0f;          // metres
    float normalOffsetTexels = 0.0f; // shifts the lookup away from the surface
    float pcfRadiusTexels = 0.0f;    // softness of shadow edges
};

enum class ShadowKind { None = 0, Flat = 1, Cube = 2 }; // matches shaders/lit.frag

// Where one light's shadow map is and how to read it.
struct ShadowSlot {
    ShadowKind kind = ShadowKind::None;
    int layer = 0;            // in the flat or the cube texture array
    glm::mat4 matrix{1.0f};   // flat maps only
    float texelAtOneMetre = 0.0f;
};

// The depth textures of every shadow-casting light. Each texel holds the distance from the
// light divided by the light's range.
class ShadowMaps {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    ShadowMaps(const std::filesystem::path& shaderDirectory, const ShadowSettings& settings);

    // Allocates one map per shadow-casting light.
    void setLights(std::span<const world::Light> lights);

    // Puts a light somewhere new. It keeps its map, so its kind must not change.
    void moveLight(std::size_t index, const world::Light& light);

    // Draws the maps of the given lights. drawGeometry issues the draw calls of everything
    // that casts shadows for that light.
    void render(std::span<const std::size_t> lights,
                const std::function<void(std::size_t light)>& drawGeometry);

    // Binds the flat array to the first texture unit and the cube array to the second.
    void bind(GLuint flatUnit, GLuint cubeUnit) const;

    // Debug view of one light's map in the lower right corner of the screen.
    void drawDebug(std::size_t light, int width, int height) const;

    [[nodiscard]] bool reloadShaders(std::string& error);

    const ShadowSlot& slot(std::size_t light) const { return slots_[light]; }

private:
    ShadowSettings settings_;
    ShaderProgram depthShader_;
    ShaderProgram debugShader_;
    Framebuffer framebuffer_;
    Texture flatMaps_;
    Texture cubeMaps_;
    Sampler rawDepth_; // reads depth values instead of comparing them
    VertexArray noAttributes_;
    std::vector<world::Light> lights_;
    std::vector<ShadowSlot> slots_;
};

} // namespace ns::render
