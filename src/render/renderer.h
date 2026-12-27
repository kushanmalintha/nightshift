#pragma once

#include "render/gl_handle.h"
#include "render/mesh.h"
#include "render/shader.h"
#include "render/shadow.h"
#include "render/shadow_maps.h"
#include "world/level.h"
#include "world/lighting.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace ns::render {

// How many lights the shader can use at once. Each one that casts shadows gets a map.
inline constexpr std::size_t maxLights = world::maxLights;

struct RenderSettings {
    ShadowSettings shadows;
    glm::vec3 background{};
    float specular = 0.0f;
    float shininess = 1.0f;
    std::uint64_t textureSeed = 0;
    std::array<float, world::materialCount> metresPerTile{}; // indexed by world::Material
};

struct CameraView {
    glm::mat4 view;
    glm::mat4 projection;
    glm::vec3 position;
};

class Renderer {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    Renderer(const std::filesystem::path& shaderDirectory, const RenderSettings& settings,
             const world::LightingSettings& lighting);

    // Builds the static meshes, one per material, and the shadow maps of the lights.
    void setLevel(const world::Level& level);

    struct FrameCounts {
        int drawCalls = 0; // of the main pass
        int shadowMapsDrawn = 0;
    };

    // Draws the level and the boxes that move (doors) into the back buffer. Shadow maps that
    // a moving box has changed are drawn first. lightLevels scales each light, 0 is off.
    FrameCounts draw(const CameraView& camera, std::span<const world::Box> movingBoxes,
                     std::span<const float> lightLevels, int width, int height);

    // Debug view of one light's shadow map, over the last frame drawn.
    void drawShadowDebug(std::size_t light, int width, int height) const;

    [[nodiscard]] bool reloadShaders(std::string& error);

    int lightCount() const { return static_cast<int>(lights_.size()); }
    int shadowedLightCount() const;
    const world::Light& light(std::size_t index) const { return lights_[index]; }

    // The back buffer as 8-bit RGB, rows top to bottom. Call before swapping buffers.
    static std::vector<std::uint8_t> readPixelsRgb(int width, int height);

private:
    struct Batch {
        VertexArray vertexArray;
        Buffer vertices;
        Buffer indices;
        GLsizei indexCount = 0;
    };

    static void upload(Batch& batch, const MeshData& mesh);

    void uploadLights(std::span<const float> lightLevels) const;
    void drawGeometry() const;

    RenderSettings settings_;
    world::LightingSettings lighting_;
    ShaderProgram litShader_;
    ShadowMaps shadowMaps_;
    ShadowCache shadowCache_;
    std::array<Texture, world::materialCount> textures_;
    std::array<Batch, world::materialCount> staticBatches_;
    std::array<Batch, world::materialCount> movingBatches_; // rebuilt every frame
    std::vector<world::Light> lights_;
    float ambient_ = 0.0f;
};

} // namespace ns::render
