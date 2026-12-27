#pragma once

#include "core/log.h"
#include "game/app_config.h"
#include "game/spinner.h"
#include "platform/window.h"
#include "render/gl_context.h"
#include "render/renderer.h"
#include "ui/debug_overlay.h"

#include <cstdint>
#include <filesystem>
#include <optional>

namespace ns {

struct RunOptions {
    std::optional<int> maxFrames;                     // exit after this many frames
    std::optional<std::filesystem::path> screenshot;  // saved from the last of those frames
};

// Owns the window and the systems, and runs the main loop.
class App {
public:
    // Throws std::runtime_error if the window or renderer cannot be created.
    App(core::Logger& log, const game::AppConfig& config, const std::filesystem::path& root);

    // Returns the process exit code.
    int run(const RunOptions& options);

private:
    void handleKeys();
    render::SceneView buildScene(float alpha, float aspect) const;
    void saveScreenshot(const std::filesystem::path& path, platform::Size size);

    core::Logger& log_;
    game::AppConfig config_;
    std::filesystem::path root_;

    // Declaration order matters: everything below needs the window's OpenGL context,
    // so the window is created first and destroyed last.
    platform::Window window_;
    std::optional<render::GlDebug> glDebug_;
    std::optional<render::Renderer> renderer_;
    std::optional<ui::DebugOverlay> overlay_;

    game::Spinner spinner_;
    bool showOverlay_ = true;
    bool screenshotRequested_ = false;
};

} // namespace ns
