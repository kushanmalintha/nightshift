#pragma once

#include "render/gl_handle.h"
#include "render/mesh.h"
#include "render/shader.h"
#include "world/level.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace ns::render {

// How many lights the shader can use at once (no shadows yet, see docs/DECISIONS.md D-018).
inline constexpr std::size_t maxLights = 16;

struct RenderSettings {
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
    Renderer(const std::filesystem::path& shaderDirectory, const RenderSettings& settings);

    // Builds the static meshes, one per material, and remembers the lights.
    void setLevel(const world::Level& level);

    // Draws the level and the boxes that move (doors) into the back buffer.
    // Returns the number of draw calls.
    int draw(const CameraView& camera, std::span<const world::Box> movingBoxes, int width,
             int height);

    [[nodiscard]] bool reloadShaders(std::string& error);

    int lightCount() const { return static_cast<int>(lights_.size()); }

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

    void uploadLights() const;

    RenderSettings settings_;
    ShaderProgram litShader_;
    std::array<Texture, world::materialCount> textures_;
    std::array<Batch, world::materialCount> staticBatches_;
    std::array<Batch, world::materialCount> movingBatches_; // rebuilt every frame
    std::vector<world::Light> lights_;
    float ambient_ = 0.0f;
};

} // namespace ns::render
