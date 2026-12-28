#include "render/renderer.h"

#include "render/mesh.h"
#include "render/procedural_texture.h"

#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <format>
#include <limits>
#include <stdexcept>

namespace ns::render {
namespace {

constexpr int textureSize = 256;
constexpr std::size_t noFigure = std::numeric_limits<std::size_t>::max();

// One texel per FigureColor, sampled without blending between them.
Texture uploadPalette(const Image& image, GLenum format) {
    GLuint id = 0;
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    Texture texture(id);
    glTextureStorage2D(id, 1, format, image.width, image.height);
    glTextureSubImage2D(id, 0, 0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE,
                        image.rgba.data());
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return texture;
}

Texture uploadTexture(const Image& image, GLenum format) {
    GLuint id = 0;
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    Texture texture(id);

    const auto levels = static_cast<GLsizei>(std::bit_width(static_cast<unsigned>(image.width)));
    glTextureStorage2D(id, levels, format, image.width, image.height);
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

Renderer::Renderer(const std::filesystem::path& shaderDirectory, const RenderSettings& settings,
                   const world::LightingSettings& lighting)
    : settings_(settings),
      lighting_(lighting),
      litShader_(shaderDirectory / "lit.vert", shaderDirectory / "lit.frag"),
      depthShader_(shaderDirectory / "lit.vert", shaderDirectory / "depth.frag"),
      shadowMaps_(shaderDirectory, settings.shadows),
      debugLines_(shaderDirectory),
      smoke_(shaderDirectory),
      post_(shaderDirectory) {
    std::string error;
    if (!litShader_.reload(error) || !depthShader_.reload(error)) {
        throw std::runtime_error(std::format("Shader error: {}", error));
    }
    for (std::size_t i = 0; i < paints_.size(); ++i) {
        const MaterialMaps maps =
            makeMaterialMaps(static_cast<world::Material>(i), textureSize, settings_.textureSeed,
                             settings_.surfaces[i]);
        paints_[i] = {uploadTexture(maps.albedo, GL_SRGB8_ALPHA8),
                      uploadTexture(maps.normal, GL_RGBA8),
                      uploadTexture(maps.surface, GL_RGBA8)};
    }
    // The guards' surfaces are flat.
    palette_ = {uploadPalette(makeFigurePalette(), GL_SRGB8_ALPHA8),
                uploadPalette(Image{1, 1, {128, 128, 255, 255}}, GL_RGBA8),
                uploadPalette(makeFigureSurfaces(settings_.cloth, settings_.armor), GL_RGBA8)};
}

void Renderer::setSignalColors(const std::optional<SignalColors>& signals) {
    palette_.albedo = uploadPalette(makeFigurePalette(signals), GL_SRGB8_ALPHA8);
}

void Renderer::Paint::bind() const {
    glBindTextureUnit(0, albedo.get());
    glBindTextureUnit(3, normal.get());
    glBindTextureUnit(4, surface.get());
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

void Renderer::setLevel(const world::Level& level, std::span<const world::Light> flashlights) {
    std::array<MeshData, world::materialCount> meshes;
    for (const world::Box& box : level.boxes) {
        const auto material = static_cast<std::size_t>(box.material);
        BoxFaces faces = BoxFaces::All;
        if (box.material == world::Material::Polished) {
            // Only floors are polished: the same slab is the ceiling of the floor below.
            faces = BoxFaces::Top;
            const auto plain = static_cast<std::size_t>(world::Material::Concrete);
            appendBox(meshes[plain], box.center, box.size, settings_.metresPerTile[plain],
                      glm::vec3(0.0f), BoxFaces::AllButTop);
        }
        appendBox(meshes[material], box.center, box.size, settings_.metresPerTile[material],
                  glm::vec3(0.0f), faces);
    }
    for (std::size_t i = 0; i < staticBatches_.size(); ++i) {
        upload(staticBatches_[i], meshes[i]);
    }

    lights_ = level.lights;
    if (lights_.size() > world::maxLights) {
        lights_.resize(world::maxLights);
    }
    lampCount_ = lights_.size();
    const auto torches = flashlights.first(std::min(flashlights.size(), world::maxFlashlights));
    lights_.insert(lights_.end(), torches.begin(), torches.end());
    torchCount_ = torches.size();
    ambient_ = level.ambientLight;
    grade_ = level.grade.value_or(settings_.grade);
    shadowMaps_.setLights(lights_);
    shadowCache_.reset(lights_);
}

void Renderer::updateFigures(std::span<const Figure> figures, std::vector<world::Box>& bounds) {
    figureMesh_.vertices.clear();
    figureMesh_.indices.clear();
    figureEnds_.clear();
    for (const Figure& figure : figures) {
        for (const FigurePart& part : figureParts(figure)) {
            appendOrientedBox(figureMesh_, part.transform, part.size, paletteUv(part.color));
            bounds.push_back(partBounds(part));
        }
        figureEnds_.push_back(static_cast<GLsizei>(figureMesh_.indices.size()));
    }
    upload(figureBatch_, figureMesh_);
}

void Renderer::updateGlows(std::span<const GlowBox> glows) {
    std::vector<MeshData> meshes;
    glowTints_.clear();
    for (const GlowBox& box : glows) {
        const glm::vec3 tint = box.on ? box.color * box.brightness : glm::vec3(1.0f);
        std::size_t batch = 0;
        while (batch < glowTints_.size() && glowTints_[batch] != tint) {
            ++batch;
        }
        if (batch == glowTints_.size()) {
            glowTints_.push_back(tint);
            meshes.emplace_back();
        }
        appendOrientedBox(meshes[batch], glm::translate(glm::mat4(1.0f), box.center), box.size,
                          paletteUv(box.on ? FigureColor::Lens : FigureColor::Gear));
    }
    glowBatches_.resize(meshes.size());
    for (std::size_t i = 0; i < meshes.size(); ++i) {
        upload(glowBatches_[i], meshes[i]);
    }
}

Renderer::FrameCounts Renderer::draw(const CameraView& camera, const FrameScene& scene, int width,
                                     int height) {
    std::array<MeshData, world::materialCount> moving;
    for (const world::Box& box : scene.movingBoxes) {
        const auto material = static_cast<std::size_t>(box.material);
        appendBox(moving[material], box.center, box.size, settings_.metresPerTile[material],
                  box.center);
    }
    for (std::size_t i = 0; i < movingBatches_.size(); ++i) {
        upload(movingBatches_[i], moving[i]);
    }

    updateGlows(scene.glows);
    MeshData props;
    for (const FigurePart& part : scene.props) {
        appendOrientedBox(props, part.transform, part.size, paletteUv(part.color));
    }
    upload(propBatch_, props);

    std::vector<world::Box> casters(scene.movingBoxes.begin(), scene.movingBoxes.end());
    updateFigures(scene.figures, casters);
    torchCount_ = std::min(scene.flashlights.size(), lights_.size() - lampCount_);
    for (std::size_t i = 0; i < torchCount_; ++i) {
        lights_[lampCount_ + i] = scene.flashlights[i];
        shadowCache_.setLight(lampCount_ + i, scene.flashlights[i]);
        shadowMaps_.moveLight(lampCount_ + i, scene.flashlights[i]);
    }

    // The lamps that matter to this view, then every flashlight.
    const glm::mat4 viewProjection = camera.projection * camera.view;
    drawn_ = visibleLights(std::span(lights_).first(lampCount_), scene.lightLevels,
                           viewProjection, camera.position, maxDrawnLamps);
    for (const std::size_t torch :
         visibleLights(std::span(lights_).subspan(lampCount_, torchCount_), {}, viewProjection,
                       camera.position, world::maxFlashlights)) {
        drawn_.push_back(lampCount_ + torch);
    }
    std::vector<bool> wanted(lights_.size(), false);
    for (const std::size_t light : drawn_) {
        wanted[light] = true;
    }

    FrameCounts counts;
    const std::vector<std::size_t> stale = shadowCache_.update(casters, &wanted);
    if (!stale.empty()) {
        shadowMaps_.render(stale, [this](std::size_t light) {
            drawGeometry(light >= lampCount_ ? light - lampCount_ : noFigure);
        });
        counts.shadowMapsDrawn = static_cast<int>(stale.size());
    }

    post_.beginScene(width, height);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    // The background colour is as shown on screen; the target holds linear light.
    const glm::vec3 background = glm::pow(settings_.background, glm::vec3(2.2f));
    glClearColor(background.r, background.g, background.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const GLuint program = litShader_.id();
    const auto location = [program](const char* name) {
        return glGetUniformLocation(program, name);
    };
    glProgramUniformMatrix4fv(program, location("uViewProjection"), 1, GL_FALSE,
                              glm::value_ptr(viewProjection));
    glProgramUniform3fv(program, location("uCameraPosition"), 1, glm::value_ptr(camera.position));
    glProgramUniform1f(program, location("uAmbient"), ambient_);
    glProgramUniform1f(program, location("uEmissive"), settings_.emissiveStrength);
    glProgramUniform1f(program, location("uMinRoughness"), settings_.minRoughness);
    glProgramUniform1f(program, location("uCoatRoughness"), settings_.clearCoatRoughness);
    glProgramUniform1f(program, location("uHighlightLimit"), settings_.highlightLimit);
    glProgramUniform3f(program, location("uTint"), 1.0f, 1.0f, 1.0f);
    glProgramUniform1f(program, location("uFalloff"), lighting_.falloffPerSquareMetre);
    glProgramUniform1f(program, location("uDepthBias"), settings_.shadows.depthBias);
    glProgramUniform1f(program, location("uNormalOffsetTexels"),
                       settings_.shadows.normalOffsetTexels);
    glProgramUniform1f(program, location("uPcfRadiusTexels"), settings_.shadows.pcfRadiusTexels);
    uploadLights(scene.lightLevels);

    // Depth first, so that the lights are worked out once per pixel and not again for every
    // surface that ends up hidden behind another.
    glProgramUniformMatrix4fv(depthShader_.id(),
                              glGetUniformLocation(depthShader_.id(), "uViewProjection"), 1,
                              GL_FALSE, glm::value_ptr(viewProjection));
    glUseProgram(depthShader_.id());
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawScene();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    glUseProgram(program);
    shadowMaps_.bind(1, 2);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    counts.drawCalls = drawScene();
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    post_.composite(grade_, settings_.toneKnee, settings_.bloom);
    // Smoke goes over the finished picture, in the colours it is given.
    smoke_.draw(camera.view, camera.projection, camera.position, scene.smoke);
    return counts;
}

int Renderer::drawScene() const {
    int drawCalls = 0;
    const auto drawBatch = [&drawCalls](const Batch& batch) {
        if (batch.indexCount != 0) {
            glBindVertexArray(batch.vertexArray.get());
            glDrawElements(GL_TRIANGLES, batch.indexCount, GL_UNSIGNED_INT, nullptr);
            ++drawCalls;
        }
    };
    for (std::size_t i = 0; i < paints_.size(); ++i) {
        paints_[i].bind();
        drawBatch(staticBatches_[i]);
        drawBatch(movingBatches_[i]);
    }
    palette_.bind();
    drawBatch(figureBatch_);
    drawBatch(propBatch_);
    const GLint tint = glGetUniformLocation(litShader_.id(), "uTint");
    for (std::size_t i = 0; i < glowBatches_.size(); ++i) {
        glProgramUniform3fv(litShader_.id(), tint, 1, glm::value_ptr(glowTints_[i]));
        drawBatch(glowBatches_[i]);
    }
    glProgramUniform3f(litShader_.id(), tint, 1.0f, 1.0f, 1.0f);
    return drawCalls;
}

void Renderer::drawLines(const CameraView& camera, std::span<const LineVertex> lines,
                         bool depthTest) {
    debugLines_.draw(camera.projection * camera.view, lines, depthTest);
}

void Renderer::drawGeometry(std::size_t skipFigure) const {
    for (const auto* batches : {&staticBatches_, &movingBatches_}) {
        for (const Batch& batch : *batches) {
            if (batch.indexCount == 0) {
                continue;
            }
            glBindVertexArray(batch.vertexArray.get());
            glDrawElements(GL_TRIANGLES, batch.indexCount, GL_UNSIGNED_INT, nullptr);
        }
    }
    if (figureBatch_.indexCount == 0) {
        return;
    }
    glBindVertexArray(figureBatch_.vertexArray.get());
    const auto drawRange = [](GLsizei first, GLsizei end) {
        if (end > first) {
            const auto offset = static_cast<std::size_t>(first) * sizeof(std::uint32_t);
            glDrawElements(GL_TRIANGLES, end - first, GL_UNSIGNED_INT,
                           reinterpret_cast<const void*>(offset));
        }
    };
    if (skipFigure >= figureEnds_.size()) {
        drawRange(0, figureBatch_.indexCount);
        return;
    }
    drawRange(0, skipFigure == 0 ? 0 : figureEnds_[skipFigure - 1]);
    drawRange(figureEnds_[skipFigure], figureBatch_.indexCount);
}

void Renderer::drawShadowDebug(std::size_t light, int width, int height) const {
    shadowMaps_.drawDebug(light, width, height);
}

int Renderer::shadowedLightCount() const {
    return static_cast<int>(std::count_if(drawn_.begin(), drawn_.end(), [this](std::size_t i) {
        return lights_[i].castsShadow;
    }));
}

void Renderer::uploadLights(std::span<const float> lightLevels) const {
    const GLuint program = litShader_.id();
    glProgramUniform1i(program, glGetUniformLocation(program, "uLightCount"), drawnLightCount());

    for (std::size_t slotIndex = 0; slotIndex < drawn_.size(); ++slotIndex) {
        const std::size_t i = drawn_[slotIndex];
        const world::Light& light = lights_[i];
        const auto location = [program, slotIndex](const char* field) {
            return glGetUniformLocation(program,
                                        std::format("uLights[{}].{}", slotIndex, field).c_str());
        };

        const world::ConeCosines cone = world::coneCosines(light, lighting_);
        const float level = i < lampCount_ && i < lightLevels.size() ? lightLevels[i] : 1.0f;
        const glm::vec3 color = light.color * light.intensity * level;
        glProgramUniform3fv(program, location("position"), 1, glm::value_ptr(light.position));
        glProgramUniform3fv(program, location("direction"), 1, glm::value_ptr(light.direction));
        glProgramUniform3fv(program, location("color"), 1, glm::value_ptr(color));
        glProgramUniform1f(program, location("range"), light.range);
        glProgramUniform1f(program, location("cosOuter"), cone.outer);
        glProgramUniform1f(program, location("cosInner"), cone.inner);

        const ShadowSlot& slot = shadowMaps_.slot(i);
        glProgramUniform1i(program, location("shadowKind"), static_cast<int>(slot.kind));
        glProgramUniform1i(program, location("shadowLayer"), slot.layer);
        glProgramUniform1f(program, location("texelAtOneMetre"), slot.texelAtOneMetre);
        glProgramUniformMatrix4fv(program, location("shadowMatrix"), 1, GL_FALSE,
                                  glm::value_ptr(slot.matrix));
    }
}

bool Renderer::reloadShaders(std::string& error) {
    if (!litShader_.reload(error) || !depthShader_.reload(error) ||
        !shadowMaps_.reloadShaders(error) || !debugLines_.reloadShaders(error) ||
        !smoke_.reloadShaders(error) || !post_.reloadShaders(error)) {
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
