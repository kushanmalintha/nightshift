#pragma once

#include "render/gl_handle.h"
#include "render/shader.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace ns::render {

struct PointLight {
    glm::vec3 position;
    glm::vec3 color;
    float intensity = 1.0f;
};

// Everything needed to draw one frame of the M1 test scene. Colours are linear.
struct SceneView {
    glm::mat4 view;
    glm::mat4 projection;
    glm::vec3 cameraPosition;
    glm::mat4 cubeModel;
    PointLight light;
    float ambient = 0.0f;
    float specular = 0.0f;
    float shininess = 1.0f;
    glm::vec3 background;
};

class Renderer {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    Renderer(const std::filesystem::path& shaderDirectory, std::uint64_t textureSeed);

    // Draws into the back buffer and returns the number of draw calls.
    int draw(const SceneView& scene, int width, int height);

    [[nodiscard]] bool reloadShaders(std::string& error);

    // The back buffer as 8-bit RGB, rows top to bottom. Call before swapping buffers.
    static std::vector<std::uint8_t> readPixelsRgb(int width, int height);

private:
    ShaderProgram litShader_;
    VertexArray cubeVertexArray_;
    Buffer cubeVertices_;
    Buffer cubeIndices_;
    Texture panelTexture_;
    GLsizei cubeIndexCount_ = 0;
};

} // namespace ns::render
