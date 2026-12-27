#include "app.h"

#include "core/fixed_timestep.h"
#include "core/png.h"
#include "platform/files.h"

#include <glm/gtc/matrix_transform.hpp>

#include <chrono>
#include <cstdlib>
#include <format>
#include <string>

namespace ns {
namespace {

#ifdef NDEBUG
constexpr bool debugBuild = false;
#else
constexpr bool debugBuild = true;
#endif

platform::WindowDesc windowDesc(const game::WindowConfig& config) {
    return {config.width, config.height, config.title, config.vsync, debugBuild};
}

game::FreeCamera cameraAtEntry(const game::CameraSettings& settings,
                               const world::EntryPoint& entry) {
    return {settings, entry.position + glm::vec3(0, settings.eyeHeight, 0), entry.facingDegrees};
}

} // namespace

App::App(core::Logger& log, const game::AppConfig& config, const world::Level& level,
         const std::filesystem::path& root)
    : log_(log),
      config_(config),
      root_(root),
      window_(windowDesc(config.window)),
      camera_(cameraAtEntry(config.camera, level.entryPoints.front())) {
    render::loadGl(&platform::Window::getGlProcAddress);
    log_.info("Graphics: {}", render::describeGl());

    if (debugBuild) {
        glDebug_.emplace(log_);
    }
    renderer_.emplace(root_ / "shaders", config_.render);
    renderer_->setLevel(level);
    log_.info("Level \"{}\": {} boxes, {} lights", level.name, level.boxes.size(),
              level.lights.size());
    if (level.lights.size() > render::maxLights) {
        log_.warn("Only the first {} lights are used", render::maxLights);
    }
    if (debugBuild) {
        overlay_.emplace(window_.handle());
    }
}

int App::run(const RunOptions& options) {
    core::FixedTimestep timestep;
    ui::FrameStats stats;
    stats.lightCount = renderer_->lightCount();
    window_.setCursorCaptured(options.captureMouse && !options.maxFrames);

    const double start = window_.time();
    double previousTime = start;
    double statsStart = start;
    int statsFrames = 0;
    int totalFrames = 0;

    while (!window_.shouldClose()) {
        window_.pollEvents();
        handleInput();

        const platform::Size size = window_.framebufferSize();
        if (size.width == 0 || size.height == 0) { // minimised
            window_.waitEvents();
            previousTime = window_.time();
            continue;
        }

        const double now = window_.time();
        const int ticks = timestep.advance(now - previousTime);
        previousTime = now;

        const auto updateStart = std::chrono::steady_clock::now();
        const game::MoveInput movement = readMovement();
        for (int i = 0; i < ticks; ++i) {
            camera_.update(movement, static_cast<float>(timestep.step()));
        }
        if (ticks > 0) {
            const std::chrono::duration<double, std::milli> elapsed =
                std::chrono::steady_clock::now() - updateStart;
            stats.updateMs = elapsed.count() / ticks;
        }

        const float aspect = static_cast<float>(size.width) / static_cast<float>(size.height);
        const auto alpha = static_cast<float>(timestep.alpha());
        stats.drawCalls = renderer_->draw(buildView(alpha, aspect), size.width, size.height);
        const glm::vec3 position = camera_.position(alpha);
        stats.position[0] = position.x;
        stats.position[1] = position.y;
        stats.position[2] = position.z;
        stats.yawDegrees = camera_.yawDegrees();
        stats.pitchDegrees = camera_.pitchDegrees();
        if (overlay_ && showOverlay_) {
            overlay_->draw(stats);
        }
        if (glDebug_) {
            glDebug_->checkFrame();
        }

        ++totalFrames;
        const bool lastFrame = options.maxFrames && totalFrames >= *options.maxFrames;
        if (screenshotRequested_) {
            screenshotRequested_ = false;
            const auto time =
                std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
            saveScreenshot(root_ / "screenshots" /
                               std::format("screenshot_{:%Y%m%d_%H%M%S}_{}.png", time, totalFrames),
                           size);
        }
        if (lastFrame && options.screenshot) {
            saveScreenshot(*options.screenshot, size);
        }
        window_.swapBuffers();

        ++statsFrames;
        if (const double elapsed = window_.time() - statsStart; elapsed >= 0.5) {
            stats.fps = statsFrames / elapsed;
            stats.frameMs = 1000.0 * elapsed / statsFrames;
            statsStart = window_.time();
            statsFrames = 0;
        }

        if (lastFrame) {
            break;
        }
    }

    const double seconds = window_.time() - start;
    if (totalFrames > 0 && seconds > 0.0) {
        log_.info("Drew {} frames in {:.2f} s ({:.1f} fps)", totalFrames, seconds,
                  totalFrames / seconds);
    }
    const glm::vec3 end = camera_.position(1.0f);
    log_.info("Camera at ({:.2f}, {:.2f}, {:.2f}), yaw {:.0f}, pitch {:.0f}", end.x, end.y, end.z,
              camera_.yawDegrees(), camera_.pitchDegrees());
    const int glErrors = glDebug_ ? glDebug_->errorCount() : 0;
    if (glDebug_) {
        log_.info("OpenGL errors: {}", glErrors);
    }
    return glErrors == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

void App::handleInput() {
    using platform::Key;

    // Esc frees the mouse first and quits when it is already free.
    if (window_.wasPressed(Key::Escape)) {
        if (window_.cursorCaptured()) {
            window_.setCursorCaptured(false);
        } else {
            window_.requestClose();
        }
    }
    const bool overPanel = overlay_ && showOverlay_ && overlay_->wantsMouse();
    if (window_.wasClicked() && !window_.cursorCaptured() && !overPanel) {
        window_.setCursorCaptured(true);
    }
    const platform::MouseDelta mouse = window_.mouseDelta();
    camera_.look(mouse.x, mouse.y);

    if (window_.wasPressed(Key::F9)) {
        screenshotRequested_ = true;
    }
    if (!debugBuild) {
        return;
    }
    if (window_.wasPressed(Key::F1)) {
        showOverlay_ = !showOverlay_;
    }
    const bool control = window_.isDown(Key::LeftControl) || window_.isDown(Key::RightControl);
    if (control && window_.wasPressed(Key::R)) {
        std::string error;
        if (renderer_->reloadShaders(error)) {
            log_.info("Shaders reloaded");
        } else {
            log_.error("Shader reload failed, keeping the old shaders: {}", error);
        }
    }
}

game::MoveInput App::readMovement() const {
    using platform::Key;
    const auto axis = [this](Key positive, Key negative) {
        return (window_.isDown(positive) ? 1.0f : 0.0f) - (window_.isDown(negative) ? 1.0f : 0.0f);
    };
    return {axis(Key::W, Key::S), axis(Key::D, Key::A), axis(Key::Space, Key::C),
            window_.isDown(Key::LeftShift)};
}

render::CameraView App::buildView(float alpha, float aspect) const {
    constexpr float nearPlane = 0.05f;
    constexpr float farPlane = 200.0f;
    return {camera_.viewMatrix(alpha),
            glm::perspective(glm::radians(config_.camera.fovDegrees), aspect, nearPlane, farPlane),
            camera_.position(alpha)};
}

void App::saveScreenshot(const std::filesystem::path& path, platform::Size size) {
    const auto png = core::encodePng(size.width, size.height,
                                     render::Renderer::readPixelsRgb(size.width, size.height));
    if (platform::writeBinaryFile(path, png)) {
        log_.info("Saved screenshot {}", path.generic_string());
    } else {
        log_.error("Could not save screenshot {}", path.generic_string());
    }
}

} // namespace ns
