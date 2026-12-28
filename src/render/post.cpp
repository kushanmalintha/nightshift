#include "render/post.h"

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
    : compositeShader_(shaderDirectory / "post.vert", shaderDirectory / "post_composite.frag") {
    std::string error;
    if (!compositeShader_.reload(error)) {
        throw std::runtime_error(std::format("Shader error: {}", error));
    }
    GLuint id = 0;
    glCreateVertexArrays(1, &id);
    noAttributes_ = VertexArray(id);
}

void PostProcess::resize(int width, int height) {
    width_ = width;
    height_ = height;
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

void PostProcess::composite(const world::ColorGrade& grade, float toneKnee) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width_, height_);
    glDisable(GL_CULL_FACE);
    // The depth is written too, so that smoke and debug lines are still hidden by walls.
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);

    const GLuint program = compositeShader_.id();
    const auto location = [program](const char* name) {
        return glGetUniformLocation(program, name);
    };
    glUseProgram(program);
    glUniform1f(location("uKnee"), toneKnee);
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
    return compositeShader_.reload(error);
}

} // namespace ns::render
