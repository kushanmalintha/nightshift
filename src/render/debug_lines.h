#pragma once

#include "render/gl_handle.h"
#include "render/shader.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <filesystem>
#include <span>
#include <string>

namespace ns::render {

struct LineVertex {
    glm::vec3 position;
    glm::vec3 color; // as shown on screen
};

// Coloured lines in the world, for the debug views. Every two vertices make one line.
class DebugLines {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    explicit DebugLines(const std::filesystem::path& shaderDirectory);

    void draw(const glm::mat4& viewProjection, std::span<const LineVertex> vertices,
              bool depthTest);

    [[nodiscard]] bool reloadShaders(std::string& error) { return shader_.reload(error); }

private:
    ShaderProgram shader_;
    VertexArray vertexArray_;
    Buffer vertices_;
};

} // namespace ns::render
