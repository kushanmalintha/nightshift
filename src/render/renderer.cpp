#include "render/renderer.h"

#include "render/mesh.h"
#include "render/procedural_texture.h"

#include <glm/gtc/type_ptr.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <format>
#include <stdexcept>

namespace ns::render {
namespace {

constexpr int textureSize = 256;

Texture uploadTexture(const Image& image) {
    GLuint id = 0;
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    Texture texture(id);

    const auto levels = static_cast<GLsizei>(std::bit_width(static_cast<unsigned>(image.width)));
    glTextureStorage2D(id, levels, GL_SRGB8_ALPHA8, image.width, image.height);
    glTextureSubImage2D(id, 0, 0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE,
                        image.rgba.data());
    glGenerateTextureMipmap(id);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return texture;
}

void setAttribute(GLuint vertexArray, GLuint index, GLint components, std::size_t offset) {
    glEnableVertexArrayAttrib(vertexArray, index);
    glVertexArrayAttribFormat(vertexArray, index, components, GL_FLOAT, GL_FALSE,
                              static_cast<GLuint>(offset));
    glVertexArrayAttribBinding(vertexArray, index, 0);
}

} // namespace

Renderer::Renderer(const std::filesystem::path& shaderDirectory, const RenderSettings& settings)
    : settings_(settings),
      litShader_(shaderDirectory / "lit.vert", shaderDirectory / "lit.frag"),
      shadowMaps_(shaderDirectory, settings.shadows) {
    std::string error;
    if (!litShader_.reload(error)) {
        throw std::runtime_error(std::format("Shader error: {}", error));
    }
    for (std::size_t i = 0; i < textures_.size(); ++i) {
        textures_[i] = uploadTexture(makeMaterialTexture(static_cast<world::Material>(i),
                                                         textureSize, settings_.textureSeed));
    }
}

void Renderer::upload(Batch& batch, const MeshData& mesh) {
    batch.indexCount = static_cast<GLsizei>(mesh.indices.size());
    if (mesh.indices.empty()) {
        return;
    }
    if (batch.vertexArray.get() == 0) {
        GLuint buffers[2] = {};
        glCreateBuffers(2, buffers);
        batch.vertices = Buffer(buffers[0]);
        batch.indices = Buffer(buffers[1]);

        GLuint vertexArray = 0;
        glCreateVertexArrays(1, &vertexArray);
        batch.vertexArray = VertexArray(vertexArray);
        glVertexArrayVertexBuffer(vertexArray, 0, buffers[0], 0, sizeof(Vertex));
        glVertexArrayElementBuffer(vertexArray, buffers[1]);
        setAttribute(vertexArray, 0, 3, offsetof(Vertex, position));
        setAttribute(vertexArray, 1, 3, offsetof(Vertex, normal));
        setAttribute(vertexArray, 2, 2, offsetof(Vertex, uv));
    }
    glNamedBufferData(batch.vertices.get(),
                      static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(Vertex)),
                      mesh.vertices.data(), GL_DYNAMIC_DRAW);
    glNamedBufferData(batch.indices.get(),
                      static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(std::uint32_t)),
                      mesh.indices.data(), GL_DYNAMIC_DRAW);
}

void Renderer::setLevel(const world::Level& level) {
    std::array<MeshData, world::materialCount> meshes;
    for (const world::Box& box : level.boxes) {
        const auto material = static_cast<std::size_t>(box.material);
        appendBox(meshes[material], box.center, box.size, settings_.metresPerTile[material]);
    }
    for (std::size_t i = 0; i < staticBatches_.size(); ++i) {
        upload(staticBatches_[i], meshes[i]);
    }

    lights_ = level.lights;
    if (lights_.size() > maxLights) {
        lights_.resize(maxLights);
    }
    ambient_ = level.ambientLight;
    shadowMaps_.setLights(lights_);
    shadowCache_.reset(lights_);
}

Renderer::FrameCounts Renderer::draw(const CameraView& camera,
                                     std::span<const world::Box> movingBoxes,
                                     std::span<const float> lightLevels, int width, int height) {
    std::array<MeshData, world::materialCount> moving;
    for (const world::Box& box : movingBoxes) {
        const auto material = static_cast<std::size_t>(box.material);
        appendBox(moving[material], box.center, box.size, settings_.metresPerTile[material],
                  box.center);
    }
    for (std::size_t i = 0; i < movingBatches_.size(); ++i) {
        upload(movingBatches_[i], moving[i]);
    }

    FrameCounts counts;
    const std::vector<std::size_t> stale = shadowCache_.update(movingBoxes);
    if (!stale.empty()) {
        shadowMaps_.render(stale, [this] { drawGeometry(); });
        counts.shadowMapsDrawn = static_cast<int>(stale.size());
    }

    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glClearColor(settings_.background.r, settings_.background.g, settings_.background.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const GLuint program = litShader_.id();
    const glm::mat4 viewProjection = camera.projection * camera.view;
    const auto location = [program](const char* name) {
        return glGetUniformLocation(program, name);
    };
    glProgramUniformMatrix4fv(program, location("uViewProjection"), 1, GL_FALSE,
                              glm::value_ptr(viewProjection));
    glProgramUniform3fv(program, location("uCameraPosition"), 1, glm::value_ptr(camera.position));
    glProgramUniform1f(program, location("uAmbient"), ambient_);
    glProgramUniform1f(program, location("uSpecular"), settings_.specular);
    glProgramUniform1f(program, location("uShininess"), settings_.shininess);
    glProgramUniform1f(program, location("uDepthBias"), settings_.shadows.depthBias);
    glProgramUniform1f(program, location("uNormalOffsetTexels"),
                       settings_.shadows.normalOffsetTexels);
    glProgramUniform1f(program, location("uPcfRadiusTexels"), settings_.shadows.pcfRadiusTexels);
    uploadLights(lightLevels);

    glUseProgram(program);
    shadowMaps_.bind(1, 2);
    for (std::size_t i = 0; i < textures_.size(); ++i) {
        glBindTextureUnit(0, textures_[i].get());
        for (const Batch* batch : {&staticBatches_[i], &movingBatches_[i]}) {
            if (batch->indexCount == 0) {
                continue;
            }
            glBindVertexArray(batch->vertexArray.get());
            glDrawElements(GL_TRIANGLES, batch->indexCount, GL_UNSIGNED_INT, nullptr);
            ++counts.drawCalls;
        }
    }
    return counts;
}

void Renderer::drawGeometry() const {
    for (const auto* batches : {&staticBatches_, &movingBatches_}) {
        for (const Batch& batch : *batches) {
            if (batch.indexCount == 0) {
                continue;
            }
            glBindVertexArray(batch.vertexArray.get());
            glDrawElements(GL_TRIANGLES, batch.indexCount, GL_UNSIGNED_INT, nullptr);
        }
    }
}

void Renderer::drawShadowDebug(std::size_t light, int width, int height) const {
    shadowMaps_.drawDebug(light, width, height);
}

int Renderer::shadowedLightCount() const {
    return static_cast<int>(std::count_if(lights_.begin(), lights_.end(),
                                          [](const world::Light& l) { return l.castsShadow; }));
}

void Renderer::uploadLights(std::span<const float> lightLevels) const {
    const GLuint program = litShader_.id();
    glProgramUniform1i(program, glGetUniformLocation(program, "uLightCount"), lightCount());

    for (std::size_t i = 0; i < lights_.size(); ++i) {
        const world::Light& light = lights_[i];
        const auto location = [program, i](const char* field) {
            return glGetUniformLocation(program, std::format("uLights[{}].{}", i, field).c_str());
        };

        // Point lights get cone limits that every direction passes.
        float cosOuter = -3.0f;
        float cosInner = -2.0f;
        if (light.type == world::LightType::Spot) {
            const float half = glm::radians(light.coneDegrees) * 0.5f;
            cosOuter = glm::cos(half);
            cosInner = glm::cos(half * 0.8f); // the outer fifth of the cone fades out
        }

        const float level = i < lightLevels.size() ? lightLevels[i] : 1.0f;
        const glm::vec3 color = light.color * light.intensity * level;
        glProgramUniform3fv(program, location("position"), 1, glm::value_ptr(light.position));
        glProgramUniform3fv(program, location("direction"), 1, glm::value_ptr(light.direction));
        glProgramUniform3fv(program, location("color"), 1, glm::value_ptr(color));
        glProgramUniform1f(program, location("range"), light.range);
        glProgramUniform1f(program, location("cosOuter"), cosOuter);
        glProgramUniform1f(program, location("cosInner"), cosInner);

        const ShadowSlot& slot = shadowMaps_.slot(i);
        glProgramUniform1i(program, location("shadowKind"), static_cast<int>(slot.kind));
        glProgramUniform1i(program, location("shadowLayer"), slot.layer);
        glProgramUniform1f(program, location("texelAtOneMetre"), slot.texelAtOneMetre);
        glProgramUniformMatrix4fv(program, location("shadowMatrix"), 1, GL_FALSE,
                                  glm::value_ptr(slot.matrix));
    }
}

bool Renderer::reloadShaders(std::string& error) {
    if (!litShader_.reload(error) || !shadowMaps_.reloadShaders(error)) {
        return false;
    }
    shadowCache_.reset(lights_); // the depth shader may have changed
    return true;
}

std::vector<std::uint8_t> Renderer::readPixelsRgb(int width, int height) {
    const auto stride = static_cast<std::size_t>(width) * 3;
    std::vector<std::uint8_t> pixels(stride * static_cast<std::size_t>(height));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // OpenGL returns the bottom row first.
    for (int top = 0, bottom = height - 1; top < bottom; ++top, --bottom) {
        std::swap_ranges(pixels.begin() + static_cast<std::ptrdiff_t>(stride * top),
                         pixels.begin() + static_cast<std::ptrdiff_t>(stride * (top + 1)),
                         pixels.begin() + static_cast<std::ptrdiff_t>(stride * bottom));
    }
    return pixels;
}

} // namespace ns::render
