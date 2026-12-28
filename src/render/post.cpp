#include "render/post.h"

#include "render/color.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <format>
#include <stdexcept>

namespace ns::render {
namespace {

Texture makeTarget(GLenum format, int width, int height, GLint filter) {
    GLuint id = 0;
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    Texture texture(id);
    glTextureStorage2D(id, 1, format, width, height);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, filter);
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, filter);
    glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

} // namespace

PostProcess::PostProcess(const std::filesystem::path& shaderDirectory)
    : compositeShader_(shaderDirectory / "post.vert", shaderDirectory / "post_composite.frag"),
      downShader_(shaderDirectory / "post.vert", shaderDirectory / "post_down.frag"),
      upShader_(shaderDirectory / "post.vert", shaderDirectory / "post_up.frag") {
    std::string error;
    if (!reloadShaders(error)) {
        throw std::runtime_error(std::format("Shader error: {}", error));
    }
    GLuint id = 0;
    glCreateVertexArrays(1, &id);
    noAttributes_ = VertexArray(id);
    glCreateFramebuffers(1, &id);
    bloomFramebuffer_ = Framebuffer(id);
}

void PostProcess::resize(int width, int height) {
    width_ = width;
    height_ = height;
    bloomLevels_ = 0; // the chain is made again
    color_ = makeTarget(GL_RGBA16F, width, height, GL_LINEAR);
    depth_ = makeTarget(GL_DEPTH_COMPONENT32F, width, height, GL_NEAREST);

    GLuint id = 0;
    glCreateFramebuffers(1, &id);
    framebuffer_ = Framebuffer(id);
    glNamedFramebufferTexture(id, GL_COLOR_ATTACHMENT0, color_.get(), 0);
    glNamedFramebufferTexture(id, GL_DEPTH_ATTACHMENT, depth_.get(), 0);
    if (glCheckNamedFramebufferStatus(id, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error("Could not create the picture's render target");
    }
}

void PostProcess::beginScene(int width, int height) {
    width = std::max(width, 1);
    height = std::max(height, 1);
    if (width != width_ || height != height_) {
        resize(width, height);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_.get());
    glViewport(0, 0, width_, height_);
}

void PostProcess::drawBloom(const BloomSettings& bloom) {
    if (bloom.levels != bloomLevels_) {
        bloomLevels_ = bloom.levels;
        bloomSizes_ = bloomSizes(width_, height_, bloom.levels);
        bloom_.clear();
        for (const glm::ivec2& size : bloomSizes_) {
            bloom_.push_back(makeTarget(GL_R11F_G11F_B10F, size.x, size.y, GL_LINEAR));
        }
    }
    if (bloom_.empty()) {
        return;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, bloomFramebuffer_.get());
    glBindVertexArray(noAttributes_.get());
    const auto drawInto = [&](std::size_t level, GLuint source) {
        glNamedFramebufferTexture(bloomFramebuffer_.get(), GL_COLOR_ATTACHMENT0,
                                  bloom_[level].get(), 0);
        glViewport(0, 0, bloomSizes_[level].x, bloomSizes_[level].y);
        glBindTextureUnit(0, source);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    };

    const GLuint down = downShader_.id();
    glUseProgram(down);
    glUniform1f(glGetUniformLocation(down, "uThreshold"), bloom.threshold);
    glUniform1f(glGetUniformLocation(down, "uSoftKnee"), bloom.softKnee);
    const GLint first = glGetUniformLocation(down, "uFirst");
    for (std::size_t i = 0; i < bloom_.size(); ++i) {
        glUniform1i(first, i == 0 ? 1 : 0);
        drawInto(i, i == 0 ? color_.get() : bloom_[i - 1].get());
    }

    // Back up the chain, each level added to the one above it.
    glUseProgram(upShader_.id());
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (std::size_t i = bloom_.size() - 1; i > 0; --i) {
        drawInto(i - 1, bloom_[i].get());
    }
    glDisable(GL_BLEND);
}

void PostProcess::composite(const world::ColorGrade& grade, float toneKnee,
                            const BloomSettings& bloom) {
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    const bool glowing = bloom.strength > 0.0f;
    if (glowing) {
        drawBloom(bloom);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width_, height_);
    // The depth is written too, so that smoke and debug lines are still hidden by walls.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);

    const GLuint program = compositeShader_.id();
    const auto location = [program](const char* name) {
        return glGetUniformLocation(program, name);
    };
    glUseProgram(program);
    glUniform1f(location("uKnee"), toneKnee);
    // Every level adds its own copy of the light, so the strength is shared between them.
    const bool haveBloom = glowing && !bloom_.empty();
    glUniform1f(location("uBloomStrength"),
                haveBloom ? bloom.strength / static_cast<float>(bloom_.size()) : 0.0f);
    glBindTextureUnit(2, haveBloom ? bloom_.front().get() : 0);
    glUniform1f(location("uSaturation"), grade.saturation);
    glUniform1f(location("uContrast"), grade.contrast);
    glUniform3fv(location("uShadowTint"), 1, glm::value_ptr(grade.shadowTint));
    glUniform3fv(location("uHighlightTint"), 1, glm::value_ptr(grade.highlightTint));
    glBindTextureUnit(0, color_.get());
    glBindTextureUnit(1, depth_.get());
    glBindVertexArray(noAttributes_.get());
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
}

bool PostProcess::reloadShaders(std::string& error) {
    return compositeShader_.reload(error) && downShader_.reload(error) &&
           upShader_.reload(error);
}

} // namespace ns::render
