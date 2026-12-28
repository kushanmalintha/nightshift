#pragma once

#include "render/debug_lines.h"
#include "render/gl_handle.h"
#include "render/humanoid.h"
#include "render/mesh.h"
#include "render/post.h"
#include "render/procedural_texture.h"
#include "render/shader.h"
#include "render/shadow.h"
#include "render/shadow_maps.h"
#include "render/smoke.h"
#include "world/level.h"
#include "world/lighting.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ns::render {

// How many lights the shader can use at once: the lamps that matter most to the view and the
// guards' flashlights. A level may hold more lamps (world::maxLights); every one that casts
// shadows gets a map.
inline constexpr std::size_t maxDrawnLamps = 32;
inline constexpr std::size_t maxDrawnLights = maxDrawnLamps + world::maxFlashlights;

struct RenderSettings {
    ShadowSettings shadows;
    glm::vec3 background{};
    float toneKnee = 0.8f;     // linear light above this is eased towards white
    world::ColorGrade grade;   // for a level without its own
    float emissiveStrength = 1.0f; // how brightly glowing things glow, in linear light
    BloomSettings bloom;
    std::uint64_t textureSeed = 0;
    std::array<float, world::materialCount> metresPerTile{}; // indexed by world::Material
    std::array<SurfaceSettings, world::materialCount> surfaces{}; // likewise
    SurfaceSettings cloth; // of the guards
    SurfaceSettings armor; // and of their hard parts
    float minRoughness = 0.2f;       // a sharper highlight would sparkle
    float clearCoatRoughness = 0.2f; // of the glossy layer
    float highlightLimit = 1.0f;     // of a gloss, as a share of its lamp's light
};

struct CameraView {
    glm::mat4 view;
    glm::mat4 projection;
    glm::vec3 position;
};

// A small box that shines by itself when on: a lamp, a screen, a coin catching the light. It
// casts no shadow, so that a lamp does not shut in its own light.
struct GlowBox {
    glm::vec3 center{};
    glm::vec3 size{};
    bool on = true;
    glm::vec3 color{1.0f}; // linear: a lamp glows in its own colour
    float brightness = 1.0f;
};

class Renderer {
public:
    // Throws std::runtime_error if the shaders cannot be built.
    Renderer(const std::filesystem::path& shaderDirectory, const RenderSettings& settings,
             const world::LightingSettings& lighting);

    // Builds the static meshes, one per material, and the shadow maps of the lights.
    // flashlights are the lights of every guard there can be, as they start. A frame lights
    // as many of them as it is given.
    void setLevel(const world::Level& level, std::span<const world::Light> flashlights = {});

    struct FrameCounts {
        int drawCalls = 0; // of the main pass
        int shadowMapsDrawn = 0;
    };

    // Everything that can be different from one frame to the next.
    struct FrameScene {
        std::span<const world::Box> movingBoxes; // doors and switches
        std::span<const float> lightLevels;      // of the lamps, 0 is off
        std::span<const Figure> figures;         // the guards
        std::span<const world::Light> flashlights; // one per figure, in the same order
        std::span<const GlowBox> glows;
        std::span<const FigurePart> props; // small things that cast no shadow
        std::span<const SmokePuffs> smoke;
    };

    // Draws the level and what moves, graded, into the back buffer. Shadow maps that anything has
    // changed are drawn first.
    FrameCounts draw(const CameraView& camera, const FrameScene& scene, int width, int height);

    // Lines over the last frame drawn, for the debug views.
    void drawLines(const CameraView& camera, std::span<const LineVertex> lines, bool depthTest);

    // Debug view of one light's shadow map, over the last frame drawn.
    void drawShadowDebug(std::size_t light, int width, int height) const;

    [[nodiscard]] bool reloadShaders(std::string& error);

    // Turns the glow around bright things off, or back to the strength of the settings.
    void setBloom(bool on) { settings_.bloom.strength = on ? bloomStrength_ : 0.0f; }

    // Gives laser beams and signal lamps other colours, or their own again with none.
    void setSignalColors(const std::optional<SignalColors>& signals);

    int lightCount() const { return static_cast<int>(lampCount_ + torchCount_); }
    // Of those, how many lit the last frame, and how many of these cast shadows.
    int drawnLightCount() const { return static_cast<int>(drawn_.size()); }
    int shadowedLightCount() const;
    const world::Light& light(std::size_t index) const { return lights_[index]; }

    // The back buffer as 8-bit RGB, rows top to bottom. Call before swapping buffers.
    static std::vector<std::uint8_t> readPixelsRgb(int width, int height);

private:
    // What one set of triangles is painted with.
    struct Paint {
        Texture albedo;
        Texture normal;
        Texture surface;
        void bind() const;
    };

    struct Batch {
        VertexArray vertexArray;
        Buffer vertices;
        Buffer indices;
        GLsizei indexCount = 0;
    };

    static void upload(Batch& batch, const MeshData& mesh);

    void updateGlows(std::span<const GlowBox> glows);
    void uploadLights(std::span<const float> lightLevels) const;
    void updateFigures(std::span<const Figure> figures, std::vector<world::Box>& bounds);
    // skipFigure leaves one guard out, so its own flashlight is not blocked by its holder.
    void drawGeometry(std::size_t skipFigure) const;
    // Draws everything the camera sees with the bound program; returns the draw calls.
    int drawScene() const;

    RenderSettings settings_;
    float bloomStrength_ = settings_.bloom.strength;
    world::LightingSettings lighting_;
    ShaderProgram litShader_;
    ShaderProgram depthShader_;
    ShadowMaps shadowMaps_;
    ShadowCache shadowCache_;
    std::array<Paint, world::materialCount> paints_;
    std::array<Batch, world::materialCount> staticBatches_;
    std::array<Batch, world::materialCount> movingBatches_; // rebuilt every frame
    Paint palette_;                     // the colours of the guards
    // Every figure in one batch, rebuilt every frame. figureEnds_[i] is where the indices of
    // figure i stop, so that one figure can be left out of a shadow map.
    Batch figureBatch_;
    MeshData figureMesh_; // kept so that its memory is reused
    std::vector<GLsizei> figureEnds_;
    // The glowing boxes, one batch for each colour they are drawn in. Rebuilt every frame.
    std::vector<Batch> glowBatches_;
    std::vector<glm::vec3> glowTints_;
    Batch propBatch_; // rebuilt every frame
    std::vector<std::size_t> drawn_; // the lights of this frame, as indices into lights_
    DebugLines debugLines_;
    SmokeRenderer smoke_;
    PostProcess post_;
    world::ColorGrade grade_; // of the level being drawn
    std::vector<world::Light> lights_; // the lamps, then the flashlights
    std::size_t lampCount_ = 0;
    std::size_t torchCount_ = 0; // of the flashlights, those lit this frame
    float ambient_ = 0.0f;
};

} // namespace ns::render
