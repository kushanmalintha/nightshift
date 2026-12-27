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

} // namespace

App::App(core::Logger& log, const game::AppConfig& config, const std::filesystem::path& root)
    : log_(log),
      config_(config),
      root_(root),
      window_(windowDesc(config.window)),
      spinner_(config.testScene.spinDegreesPerSecond) {
    render::loadGl(&platform::Window::getGlProcAddress);
    log_.info("Graphics: {}", render::describeGl());

    if (debugBuild) {
        glDebug_.emplace(log_);
    }
    renderer_.emplace(root_ / "shaders", config_.testScene.textureSeed);
    if (debugBuild) {
        overlay_.emplace(window_.handle());
    }
}

int App::run(const RunOptions& options) {
    core::FixedTimestep timestep;
    ui::FrameStats stats;
    stats.lightCount = 1;

    const double start = window_.time();
    double previousTime = start;
    double statsStart = start;
    int statsFrames = 0;
    int totalFrames = 0;

    while (!window_.shouldClose()) {
        window_.pollEvents();
        handleKeys();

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
        for (int i = 0; i < ticks; ++i) {
            spinner_.update(static_cast<float>(timestep.step()));
        }
        if (ticks > 0) {
            const std::chrono::duration<double, std::milli> elapsed =
                std::chrono::steady_clock::now() - updateStart;
            stats.updateMs = elapsed.count() / ticks;
        }

        const float aspect = static_cast<float>(size.width) / static_cast<float>(size.height);
        stats.drawCalls = renderer_->draw(
            buildScene(static_cast<float>(timestep.alpha()), aspect), size.width, size.height);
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
    const int glErrors = glDebug_ ? glDebug_->errorCount() : 0;
    if (glDebug_) {
        log_.info("OpenGL errors: {}", glErrors);
    }
    return glErrors == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

void App::handleKeys() {
    using platform::Key;

    if (window_.wasPressed(Key::Escape)) {
        window_.requestClose();
    }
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

render::SceneView App::buildScene(float alpha, float aspect) const {
    const game::TestSceneConfig& scene = config_.testScene;

    render::SceneView view{};
    view.view = glm::lookAt(scene.cameraPosition, scene.cameraTarget, glm::vec3(0, 1, 0));
    view.projection = glm::perspective(glm::radians(scene.fovDegrees), aspect, 0.1f, 100.0f);
    view.cameraPosition = scene.cameraPosition;
    view.cubeModel = glm::rotate(glm::mat4(1.0f), glm::radians(spinner_.angleDegrees(alpha)),
                                 glm::vec3(0, 1, 0));
    view.light = {scene.lightPosition, scene.lightColor, scene.lightIntensity};
    view.ambient = scene.ambient;
    view.specular = scene.specular;
    view.shininess = scene.shininess;
    view.background = scene.background;
    return view;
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
