#include "render/shadow_maps.h"

#include "render/shadow.h"

#include <glm/gtc/type_ptr.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace ns::render {
namespace {

Texture makeDepthArray(GLenum target, int size, int layers) {
    GLuint id = 0;
    glCreateTextures(target, 1, &id);
    Texture texture(id);
    glTextureStorage3D(id, 1, GL_DEPTH_COMPONENT24, size, size, layers);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // Sampling returns how much of the footprint is lit.
    glTextureParameteri(id, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTextureParameteri(id, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    return texture;
}

} // namespace

ShadowMaps::ShadowMaps(const std::filesystem::path& shaderDirectory,
                       const ShadowSettings& settings)
    : settings_(settings),
      depthShader_(shaderDirectory / "shadow.vert", shaderDirectory / "shadow.frag"),
      debugShader_(shaderDirectory / "shadow_debug.vert", shaderDirectory / "shadow_debug.frag") {
    std::string error;
    if (!reloadShaders(error)) {
        throw std::runtime_error(std::format("Shader error: {}", error));
    }

    GLuint id = 0;
    glCreateFramebuffers(1, &id);
    framebuffer_ = Framebuffer(id);
    glNamedFramebufferDrawBuffer(id, GL_NONE);
    glNamedFramebufferReadBuffer(id, GL_NONE);

    glCreateSamplers(1, &id);
    rawDepth_ = Sampler(id);
    glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(id, GL_TEXTURE_COMPARE_MODE, GL_NONE);

    glCreateVertexArrays(1, &id);
    noAttributes_ = VertexArray(id);
}

void ShadowMaps::setLights(std::span<const world::Light> lights) {
    lights_.assign(lights.begin(), lights.end());
    slots_.assign(lights_.size(), {});

    int flat = 0;
    int cube = 0;
    for (std::size_t i = 0; i < lights_.size(); ++i) {
        const world::Light& light = lights_[i];
        if (!light.castsShadow) {
            continue;
        }
        ShadowSlot& slot = slots_[i];
        if (needsCubeMap(light)) {
            slot.kind = ShadowKind::Cube;
            slot.layer = cube++;
            slot.texelAtOneMetre = 2.0f / static_cast<float>(settings_.pointMapSize);
        } else {
            slot.kind = ShadowKind::Flat;
            slot.layer = flat++;
            slot.matrix = spotShadowMatrix(light);
            slot.texelAtOneMetre = 2.0f * std::tan(glm::radians(light.coneDegrees) * 0.5f) /
                                   static_cast<float>(settings_.spotMapSize);
        }
    }

    // At least one layer each, so the samplers in the shader always have a texture.
    flatMaps_ = makeDepthArray(GL_TEXTURE_2D_ARRAY, settings_.spotMapSize, std::max(flat, 1));
    cubeMaps_ = makeDepthArray(GL_TEXTURE_CUBE_MAP_ARRAY, settings_.pointMapSize,
                               std::max(cube, 1) * 6);
}

void ShadowMaps::moveLight(std::size_t index, const world::Light& light) {
    lights_[index] = light;
    if (slots_[index].kind == ShadowKind::Flat) {
        slots_[index].matrix = spotShadowMatrix(light);
    }
}

void ShadowMaps::render(std::span<const std::size_t> lights,
                        const std::function<void(std::size_t light)>& drawGeometry) {
    const GLuint program = depthShader_.id();
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_.get());
    glUseProgram(program);
    glEnable(GL_DEPTH_TEST);
    // Both sides are drawn: the nearest surface is stored, and nothing leaks at joints.
    glDisable(GL_CULL_FACE);

    std::size_t current = 0;
    const auto drawInto = [&](GLuint texture, int layer, const glm::mat4& matrix) {
        glNamedFramebufferTextureLayer(framebuffer_.get(), GL_DEPTH_ATTACHMENT, texture, 0, layer);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUniformMatrix4fv(glGetUniformLocation(program, "uLightViewProjection"), 1, GL_FALSE,
                           glm::value_ptr(matrix));
        drawGeometry(current);
    };

    for (const std::size_t index : lights) {
        const world::Light& light = lights_[index];
        const ShadowSlot& slot = slots_[index];
        current = index;
        glUniform3fv(glGetUniformLocation(program, "uLightPosition"), 1,
                     glm::value_ptr(light.position));
        glUniform1f(glGetUniformLocation(program, "uRange"), light.range);

        if (slot.kind == ShadowKind::Flat) {
            glViewport(0, 0, settings_.spotMapSize, settings_.spotMapSize);
            drawInto(flatMaps_.get(), slot.layer, slot.matrix);
        } else if (slot.kind == ShadowKind::Cube) {
            glViewport(0, 0, settings_.pointMapSize, settings_.pointMapSize);
            const auto matrices = cubeShadowMatrices(light);
            for (int face = 0; face < 6; ++face) {
                drawInto(cubeMaps_.get(), slot.layer * 6 + face,
                         matrices[static_cast<std::size_t>(face)]);
            }
        }
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ShadowMaps::bind(GLuint flatUnit, GLuint cubeUnit) const {
    glBindTextureUnit(flatUnit, flatMaps_.get());
    glBindTextureUnit(cubeUnit, cubeMaps_.get());
}

void ShadowMaps::drawDebug(std::size_t light, int width, int height) const {
    const ShadowSlot& slot = slots_[light];
    if (slot.kind == ShadowKind::None) {
        return;
    }

    const GLuint program = debugShader_.id();
    glUseProgram(program);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(noAttributes_.get());
    bind(1, 2);
    glBindSampler(1, rawDepth_.get());
    glBindSampler(2, rawDepth_.get());
    glUniform1i(glGetUniformLocation(program, "uCube"), slot.kind == ShadowKind::Cube ? 1 : 0);
    glUniform1i(glGetUniformLocation(program, "uLayer"), slot.layer);

    const GLint faceLocation = glGetUniformLocation(program, "uFace");
    const auto drawTile = [&](int x, int y, int side, int face) {
        glViewport(x, y, side, side);
        glUniform1i(faceLocation, face);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    };

    if (slot.kind == ShadowKind::Flat) {
        const int side = std::min(width, height) / 2;
        drawTile(width - side - 10, 10, side, 0);
    } else {
        const int side = std::min(width / 5, height / 3); // three across, two up
        for (int face = 0; face < 6; ++face) {
            drawTile(width - (3 - face % 3) * (side + 4) - 6, 10 + (1 - face / 3) * (side + 4),
                     side, face);
        }
    }

    // Leaving this program bound without the raw sampler makes the driver warn: its samplers
    // cannot read textures that have depth comparison on.
    glUseProgram(0);
    glBindSampler(1, 0);
    glBindSampler(2, 0);
    glViewport(0, 0, width, height);
}

bool ShadowMaps::reloadShaders(std::string& error) {
    return depthShader_.reload(error) && debugShader_.reload(error);
}

} // namespace ns::render
