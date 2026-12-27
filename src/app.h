#pragma once

#include "ai/guard_config.h"
#include "audio/device.h"
#include "audio/mixer.h"
#include "core/log.h"
#include "game/app_config.h"
#include "game/awareness.h"
#include "game/free_camera.h"
#include "game/gadget_config.h"
#include "game/noise.h"
#include "game/player.h"
#include "game/session.h"
#include "game/soundscape.h"
#include "platform/window.h"
#include "render/canvas_renderer.h"
#include "render/gl_context.h"
#include "render/renderer.h"
#include "ui/debug_overlay.h"
#include "ui/hud_config.h"
#include "world/level.h"
#include "world/noise_event.h"
#include "world/world.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace ns {

struct RunOptions {
    std::optional<int> maxFrames;                     // exit after this many frames
    std::optional<std::filesystem::path> screenshot;  // saved from the last of those frames
    std::optional<std::filesystem::path> level;       // replaces the level named in app.json
    bool captureMouse = true;                         // capture the cursor at startup
    bool vsync = true;                                // false to measure performance
    bool audio = true;                                // false to stay silent
};

// The settings files of data/, apart from the level.
struct Settings {
    game::AppConfig app;
    game::PlayerConfig player;
    game::NoiseSettings noise;
    ui::HudConfig hud;
    ai::GuardSettings guards;
    game::GadgetSettings gadgets;
    game::AudioSettings audio;
};

// Owns the window and the systems, and runs the main loop.
class App {
public:
    // Throws std::runtime_error if the window or renderer cannot be created.
    App(core::Logger& log, const Settings& settings, const world::Level& level,
        const std::filesystem::path& root);

    // Returns the process exit code.
    int run(const RunOptions& options);

private:
    void handleInput();
    void tick(float stepSeconds);
    void restart(); // from the last checkpoint
    std::vector<std::string> visibilityLines() const;
    std::vector<std::string> guardLines() const; // F3, on the debug panel
    std::vector<std::string> noiseLines() const; // F4, on the debug panel
    std::vector<render::LineVertex> gridLines() const;  // F8
    std::vector<render::LineVertex> guardDebugLines() const; // F3
    std::vector<render::LineVertex> noiseDebugLines() const; // F4
    std::vector<render::Figure> guardFigures(float alpha) const;
    std::vector<render::GlowBox> glowBoxes(float alpha) const; // lamps, screens, coins
    void drawInterface(platform::Size size, const render::CameraView& view, float alpha);
    game::PlayerInput readPlayerInput() const;
    game::MoveInput readFlyInput() const;
    std::string shadowViewName() const;
    std::vector<world::Box> movingBoxes(float alpha) const;
    render::CameraView buildView(float alpha, float aspect) const;
    void saveScreenshot(const std::filesystem::path& path, platform::Size size);

    core::Logger& log_;
    game::AppConfig config_;
    game::PlayerConfig playerConfig_;
    game::NoiseSettings noise_;
    ui::HudConfig hudConfig_;
    std::filesystem::path root_;

    // Declaration order matters: everything below needs the window's OpenGL context,
    // so the window is created first and destroyed last.
    platform::Window window_;
    std::optional<render::GlDebug> glDebug_;
    std::optional<render::Renderer> renderer_;
    std::optional<render::CanvasRenderer> canvasRenderer_;
    render::Canvas canvas_;
    std::optional<ui::DebugOverlay> overlay_;

    // The device plays what the mixer renders, so it goes first when they are destroyed.
    std::optional<audio::Mixer> mixer_;
    std::optional<audio::Device> audioDevice_;
    std::optional<game::Soundscape> soundscape_;

    game::Session session_;
    std::optional<game::FreeCamera> freeCamera_; // while set, the player is frozen
    // For the F4 view: a movement's ring lasts its tick, a single sound stays a moment.
    struct NoiseRing {
        world::NoiseEvent noise;
        float secondsLeft = 0.0f;
    };
    std::vector<NoiseRing> noiseRings_;
    bool showVisibility_ = false;
    bool showGuards_ = false;  // F3
    bool showNoise_ = false;   // F4
    bool showNavGrid_ = false; // F8
    // Key presses wait here until a tick uses them: some frames run no tick.
    bool jumpRequested_ = false;
    bool useRequested_ = false;
    bool fireRequested_ = false;
    std::optional<game::Gadget> selectRequested_;
    std::optional<std::size_t> shadowView_; // light whose shadow map is on screen
    bool showOverlay_ = true;
    bool screenshotRequested_ = false;
};

} // namespace ns
