#pragma once

#include "render/gl_handle.h"
#include "render/shader.h"
#include "world/level.h"

#include <filesystem>
#include <string>

namespace ns::render {

// The scene is drawn in linear light into a floating point target, and then turned into the
// picture on screen: tone curve, gamma and colour grade.
class PostProcess {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    explicit PostProcess(const std::filesystem::path& shaderDirectory);

    // What is drawn next goes into the target, which is made again when the size changes.
    void beginScene(int width, int height);

    // Writes the picture and the scene's depth into the back buffer, and leaves that bound.
    void composite(const world::ColorGrade& grade, float toneKnee);

    [[nodiscard]] bool reloadShaders(std::string& error);

private:
    void resize(int width, int height);

    ShaderProgram compositeShader_;
    VertexArray noAttributes_;
    Framebuffer framebuffer_;
    Texture color_;
    Texture depth_;
    int width_ = 0;
    int height_ = 0;
};

} // namespace ns::render
