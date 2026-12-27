#pragma once

#include "render/canvas.h"
#include "render/gl_handle.h"
#include "render/shader.h"

#include <filesystem>
#include <string>

namespace ns::render {

// Draws a Canvas over the frame.
class CanvasRenderer {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    explicit CanvasRenderer(const std::filesystem::path& shaderDirectory);

    void draw(const Canvas& canvas, int width, int height);

    [[nodiscard]] bool reloadShaders(std::string& error) { return shader_.reload(error); }

private:
    ShaderProgram shader_;
    VertexArray vertexArray_;
    Buffer vertices_;
};

} // namespace ns::render
