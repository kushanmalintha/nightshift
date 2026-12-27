#pragma once

#include "core/log.h"
#include "game/app_config.h"
#include "game/free_camera.h"
#include "game/player.h"
#include "platform/window.h"
#include "render/gl_context.h"
#include "render/renderer.h"
#include "ui/debug_overlay.h"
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

// Owns the window and the systems, and runs the main loop.
class App {
public:
    // Throws std::runtime_error if the window or renderer cannot be created.
    App(core::Logger& log, const game::AppConfig& config, const game::PlayerConfig& playerConfig,
        const world::Level& level, const std::filesystem::path& root);

    // Returns the process exit code.
    int run(const RunOptions& options);

private:
    void handleInput();
    void tick(float stepSeconds);
    void interact();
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
    std::filesystem::path root_;

    // Declaration order matters: everything below needs the window's OpenGL context,
    // so the window is created first and destroyed last.
    platform::Window window_;
    std::optional<render::GlDebug> glDebug_;
    std::optional<render::Renderer> renderer_;
    std::optional<ui::DebugOverlay> overlay_;

    world::World world_;
    game::Player player_;
    std::optional<game::FreeCamera> freeCamera_; // while set, the player is frozen
    // Key presses wait here until a tick uses them: some frames run no tick.
    bool jumpRequested_ = false;
    bool useRequested_ = false;
    std::optional<std::size_t> shadowView_; // light whose shadow map is on screen
    bool showOverlay_ = true;
    bool screenshotRequested_ = false;
};

} // namespace ns
