#pragma once

#include "ai/guard_config.h"
#include "ai/guard_system.h"
#include "core/log.h"
#include "game/app_config.h"
#include "game/free_camera.h"
#include "game/hud_state.h"
#include "game/noise.h"
#include "game/player.h"
#include "platform/window.h"
#include "render/canvas_renderer.h"
#include "render/gl_context.h"
#include "render/renderer.h"
#include "ui/debug_overlay.h"
#include "ui/hud_config.h"
#include "world/level.h"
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
};

// The settings files of data/, apart from the level.
struct Settings {
    game::AppConfig app;
    game::PlayerConfig player;
    game::NoiseSettings noise;
    ui::HudConfig hud;
    ai::GuardSettings guards;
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
    void interact();
    void sense(float stepSeconds); // visibility and noise of the player, once per tick
    world::Pose playerPose() const;
    std::vector<std::string> visibilityLines() const;
    std::vector<std::string> guardLines() const;               // F3, on the debug panel
    std::vector<render::LineVertex> debugLines(bool grid) const; // F8 the grid, F3 the routes
    std::vector<render::Figure> guardFigures(float alpha) const;
    void drawInterface(platform::Size size);
    game::PlayerInput readPlayerInput() const;
    game::MoveInput readFlyInput() const;
    std::string prompt() const;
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

    world::World world_;
    ai::GuardSystem guards_; // needs world_
    game::Player player_;
    std::optional<game::FreeCamera> freeCamera_; // while set, the player is frozen
    game::HudTracker hud_;
    float visibility_ = 0.0f;  // this tick, 0 to 100; guards read this from M7
    float noiseMetres_ = 0.0f; // this tick
    bool showVisibility_ = false;
    bool showGuards_ = false;  // F3
    bool showNavGrid_ = false; // F8
    // Key presses wait here until a tick uses them: some frames run no tick.
    bool jumpRequested_ = false;
    bool useRequested_ = false;
    std::optional<std::size_t> shadowView_; // light whose shadow map is on screen
    bool showOverlay_ = true;
    bool screenshotRequested_ = false;
};

} // namespace ns
