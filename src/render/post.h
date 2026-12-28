#pragma once

#include "render/gl_handle.h"
#include "render/shader.h"
#include "world/level.h"

#include <glm/vec2.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace ns::render {

// The soft light around what is very bright.
struct BloomSettings {
    float strength = 0.0f;  // of the whole halo; 0 turns it off
    float threshold = 1.0f; // linear light above this spreads
    float softKnee = 0.5f;  // how gently it starts, as a share of the threshold
    int levels = 1;         // more reach further
};

// The scene is drawn in linear light into a floating point target, and then turned into the
// picture on screen: bloom, tone curve, gamma and colour grade.
class PostProcess {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    explicit PostProcess(const std::filesystem::path& shaderDirectory);

    // What is drawn next goes into the target, which is made again when the size changes.
    void beginScene(int width, int height);

    // Writes the picture and the scene's depth into the back buffer, and leaves that bound.
    void composite(const world::ColorGrade& grade, float toneKnee, const BloomSettings& bloom);

    [[nodiscard]] bool reloadShaders(std::string& error);

private:
    void resize(int width, int height);
    // Fills the bloom chain from the scene; the whole halo ends in its first level.
    void drawBloom(const BloomSettings& bloom);

    ShaderProgram compositeShader_;
    ShaderProgram downShader_;
    ShaderProgram upShader_;
    VertexArray noAttributes_;
    Framebuffer framebuffer_;
    Texture color_;
    Texture depth_;
    Framebuffer bloomFramebuffer_;
    std::vector<Texture> bloom_; // made for the size and the number of levels asked for
    std::vector<glm::ivec2> bloomSizes_;
    int bloomLevels_ = 0;
    int width_ = 0;
    int height_ = 0;
};

} // namespace ns::render
