#include "app.h"

#include "ai/senses.h"
#include "core/angles.h"
#include "core/fixed_timestep.h"
#include "core/png.h"
#include "platform/files.h"
#include "ui/hud.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>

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

game::SessionSettings sessionSettings(const Settings& settings) {
    return {settings.player,      settings.noise,        settings.guards, settings.gadgets,
            settings.app.flicker, settings.app.lighting, settings.hud.timings};
}

constexpr int sampleRate = 48000;

} // namespace

App::App(core::Logger& log, const Settings& settings, const world::Level& level,
         const std::filesystem::path& root)
    : log_(log),
      config_(settings.app),
      playerConfig_(settings.player),
      noise_(settings.noise),
      hudConfig_(settings.hud),
      root_(root),
      window_(windowDesc(settings.app.window)),
      session_(level, sessionSettings(settings), log) {
    mixer_.emplace(sampleRate, settings.audio.mix, level.seed);
    soundscape_.emplace(*mixer_, settings.audio.soundscape, settings.noise.sound,
                        settings.player.eyeHeightStanding);
    soundscape_->reset(session_);
    render::loadGl(&platform::Window::getGlProcAddress);
    log_.info("Graphics: {}", render::describeGl());

    if (debugBuild) {
        glDebug_.emplace(log_);
    }
    renderer_.emplace(root_ / "shaders", config_.render, config_.lighting);
    renderer_->setLevel(level, session_.guards().allFlashlights());
    canvasRenderer_.emplace(root_ / "shaders");
    log_.info("Level \"{}\": {} boxes, {} doors, {} lights, {} guards", level.name,
              level.boxes.size(), level.doors.size(), level.lights.size(), level.guards.size());
    if (level.lights.size() > world::maxLights) {
        log_.warn("Only the first {} lights are used", world::maxLights);
    }
    if (level.guards.size() + level.reinforcements.size() > world::maxFlashlights) {
        log_.warn("Only the first {} flashlights give light", world::maxFlashlights);
    }
    if (debugBuild) {
        overlay_.emplace(window_.handle());
    }
}

int App::run(const RunOptions& options) {
    core::FixedTimestep timestep;
    ui::FrameStats stats;
    int shadowMapsDrawn = 0;
    window_.setCursorCaptured(options.captureMouse && !options.maxFrames);
    if (options.audio) {
        audioDevice_.emplace(*mixer_, log_);
    }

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
        for (int i = 0; i < ticks; ++i) {
            tick(static_cast<float>(timestep.step()));
        }
        if (ticks > 0) {
            const std::chrono::duration<double, std::milli> elapsed =
                std::chrono::steady_clock::now() - updateStart;
            stats.updateMs = elapsed.count() / ticks;
        }

        const float aspect = static_cast<float>(size.width) / static_cast<float>(size.height);
        // Nothing moves once the mission has failed, so the last tick is drawn as it ended.
        const auto alpha = session_.failure() == game::Failure::None
                               ? static_cast<float>(timestep.alpha())
                               : 1.0f;
        const render::CameraView view = buildView(alpha, aspect);
        const std::vector<world::Box> boxes = movingBoxes(alpha);
        const std::vector<render::Figure> figures = guardFigures(alpha);
        const std::vector<world::Light> torches = session_.guards().flashlights(alpha);
        const std::vector<render::GlowBox> glows = glowBoxes(alpha);
        soundscape_->listen(view.position, freeCamera_ ? freeCamera_->look().yawDegrees()
                                                       : session_.player().look().yawDegrees());
        const auto counts = renderer_->draw(
            view, {boxes, session_.world().lightLevels(), figures, torches, glows}, size.width,
            size.height);
        stats.lightCount = renderer_->lightCount();
        stats.shadowedLights = renderer_->shadowedLightCount();
        stats.drawCalls = counts.drawCalls;
        stats.shadowMapsDrawn = counts.shadowMapsDrawn;
        shadowMapsDrawn += counts.shadowMapsDrawn;
        if (shadowView_) {
            renderer_->drawShadowDebug(*shadowView_, size.width, size.height);
        }
        stats.shadowView = shadowViewName();
        if (showNavGrid_) {
            renderer_->drawLines(view, gridLines(), true);
        }
        if (showGuards_) {
            renderer_->drawLines(view, guardDebugLines(), false); // seen through walls
        }
        if (showNoise_) {
            renderer_->drawLines(view, noiseDebugLines(), false);
        }

        const game::Player& player = session_.player();
        const game::Look& look = freeCamera_ ? freeCamera_->look() : player.look();
        const glm::vec3 position = freeCamera_ ? view.position : player.feet();
        stats.position[0] = position.x;
        stats.position[1] = position.y;
        stats.position[2] = position.z;
        stats.yawDegrees = look.yawDegrees();
        stats.pitchDegrees = look.pitchDegrees();
        stats.mode = freeCamera_          ? "free camera"
                     : !player.onGround() ? "in the air"
                     : player.crouched()  ? "crouched"
                                          : "standing";
        stats.health = session_.health().value();
        stats.visibility = showVisibility_ ? visibilityLines() : std::vector<std::string>{};
        stats.guards = showGuards_ ? guardLines() : std::vector<std::string>{};
        stats.noise = showNoise_ ? noiseLines() : std::vector<std::string>{};
        drawInterface(size, view, alpha);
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
    log_.info("Shadow maps drawn: {}", shadowMapsDrawn);
    if (audioDevice_ && audioDevice_->playing()) {
        log_.info("Audio: {} sounds playing, loudest sample {:.2f}", mixer_->voiceCount(),
                  mixer_->peak());
    }
    log_.info("Visibility {:.0f}, noise {:.1f} m", session_.visibility(), session_.noiseMetres());
    const glm::vec3 feet = session_.player().feet();
    log_.info("Player at ({:.2f}, {:.2f}, {:.2f}), yaw {:.0f}, {}, health {:.0f}", feet.x, feet.y,
              feet.z, session_.player().look().yawDegrees(),
              session_.player().crouched() ? "crouched" : "standing", session_.health().value());
    for (const std::string& line : guardLines()) {
        log_.info("Guard {}", line);
    }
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
    // The click that captures the mouse does nothing else.
    const bool clickedInGame = window_.wasClicked() && window_.cursorCaptured();
    if (window_.wasClicked() && !window_.cursorCaptured() && !overPanel) {
        window_.setCursorCaptured(true);
    }
    const platform::MouseDelta mouse = window_.mouseDelta();
    if (freeCamera_) {
        freeCamera_->turn(mouse.x, mouse.y);
    } else if (session_.failure() == game::Failure::None) {
        session_.turn(config_.camera, mouse.x, mouse.y);
        jumpRequested_ = jumpRequested_ || window_.wasPressed(Key::Space);
        useRequested_ = useRequested_ || window_.wasPressed(Key::E);
        fireRequested_ = fireRequested_ || clickedInGame || window_.wasPressed(Key::F);
        const Key slots[] = {Key::Num1, Key::Num2, Key::Num3, Key::Num4};
        for (std::size_t i = 0; i < game::gadgetCount; ++i) {
            if (window_.wasPressed(slots[i])) {
                selectRequested_ = static_cast<game::Gadget>(i);
            }
        }
    }
    if (session_.failure() != game::Failure::None && window_.wasPressed(Key::Enter)) {
        restart();
    }
    if (debugBuild && window_.wasPressed(Key::F5)) {
        if (freeCamera_) {
            freeCamera_.reset();
        } else {
            freeCamera_.emplace(config_.camera, session_.player().eyePosition(1.0f),
                                session_.player().look());
        }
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
    if (window_.wasPressed(Key::F2)) {
        showVisibility_ = !showVisibility_;
    }
    if (window_.wasPressed(Key::F3)) {
        showGuards_ = !showGuards_;
    }
    if (window_.wasPressed(Key::F4)) {
        showNoise_ = !showNoise_;
    }
    if (window_.wasPressed(Key::F8)) {
        showNavGrid_ = !showNavGrid_;
    }
    if (window_.wasPressed(Key::F6)) { // off, then each light in turn
        const std::size_t next = shadowView_ ? *shadowView_ + 1 : 0;
        if (next < static_cast<std::size_t>(renderer_->lightCount())) {
            shadowView_ = next;
        } else {
            shadowView_.reset();
        }
    }
    const bool control = window_.isDown(Key::LeftControl) || window_.isDown(Key::RightControl);
    if (control && window_.wasPressed(Key::R)) {
        std::string error;
        if (renderer_->reloadShaders(error) && canvasRenderer_->reloadShaders(error)) {
            log_.info("Shaders reloaded");
        } else {
            log_.error("Shader reload failed, keeping the old shaders: {}", error);
        }
    }
}

void App::restart() {
    session_.restart();
    jumpRequested_ = false;
    useRequested_ = false;
    fireRequested_ = false;
    selectRequested_.reset();
    noiseRings_.clear();
    soundscape_->reset(session_);
}

void App::tick(float stepSeconds) {
    if (session_.failure() != game::Failure::None) {
        return;
    }
    game::TickInput input;
    if (freeCamera_) {
        freeCamera_->update(readFlyInput(), stepSeconds);
    } else {
        input.move = readPlayerInput();
        input.use = useRequested_;
        // A press and release between two ticks still counts as held for this one.
        input.useHeld = useRequested_ || window_.isDown(platform::Key::E);
        input.fire = fireRequested_;
        input.select = selectRequested_;
        jumpRequested_ = false;
        useRequested_ = false;
        fireRequested_ = false;
        selectRequested_.reset();
    }
    session_.tick(input, stepSeconds);
    soundscape_->tick(session_, stepSeconds);

    std::erase_if(noiseRings_, [stepSeconds](NoiseRing& ring) {
        ring.secondsLeft -= stepSeconds;
        return ring.secondsLeft <= 0.0f;
    });
    for (const world::NoiseEvent& noise : session_.noises()) {
        const bool single = noise.source == world::NoiseSource::Landing ||
                            noise.source == world::NoiseSource::Coin ||
                            noise.source == world::NoiseSource::Dart;
        noiseRings_.push_back({noise, single ? hudConfig_.timings.noiseHoldSeconds : 0.0f});
    }
}

std::vector<std::string> App::visibilityLines() const {
    const world::World& world = session_.world();
    std::vector<std::string> lines{
        std::format("Visibility {:.0f}, noise {:.1f} m", session_.visibility(),
                    session_.noiseMetres()),
        std::format("Ambient    {:.2f}", world.ambientLight())};
    for (const world::LampShare& share :
         world::lampShares(world, session_.pose(), playerConfig_.visibility)) {
        lines.push_back(std::format("{}  {:.2f}{}", world.light(share.light).id, share.amount,
                                    share.blockedSamples > 0
                                        ? std::format("  ({} of {} points in shadow)",
                                                      share.blockedSamples,
                                                      playerConfig_.visibility.sampleHeights.size())
                                        : std::string()));
    }
    return lines;
}

std::vector<std::string> App::guardLines() const {
    std::vector<std::string> lines;
    const game::Alarm& alarm = session_.alarm();
    if (alarm.lockedDown()) {
        lines.emplace_back("Lockdown");
    } else if (alarm.ringing()) {
        lines.push_back(
            std::format("Alarm, lockdown in {:.0f} s", alarm.secondsToLockdown()));
    }
    for (const ai::Guard& guard : session_.guards().guards()) {
        const glm::vec3 feet = guard.capsule().feet;
        lines.push_back(std::format(
            "{}: {}, {}, awareness {:.0f}%, point {} of {}, at ({:.1f}, {:.1f}, {:.1f})",
            guard.id(), ai::alertName(guard.state()), ai::activityName(guard.activity()),
            guard.awareness() * 100.0f, guard.routeIndex() + 1, guard.spawn().route.size(),
            feet.x, feet.y, feet.z));
    }
    return lines;
}

std::vector<std::string> App::noiseLines() const {
    std::vector<std::string> lines;
    if (noiseRings_.empty()) {
        lines.push_back("No noise");
    }
    for (const NoiseRing& ring : noiseRings_) {
        const world::NoiseEvent& noise = ring.noise;
        lines.push_back(std::format("{}, {:.1f} m in the open",
                                    world::noiseSourceName(noise.source), noise.radius));
        for (const ai::Guard& guard : session_.guards().guards()) {
            const ai::GuardType& type = guard.type();
            const glm::vec3 feet = guard.capsule().feet;
            const float reach =
                ai::heardRadius(session_.world(), noise_.sound, noise, feet, type.vision.eyeHeight,
                                type.hearingSensitivity);
            const float distance = glm::length(feet - noise.position);
            lines.push_back(std::format("  {}: reaches {:.1f} m, {:.1f} m away{}", guard.id(),
                                        reach, distance, distance <= reach ? ", HEARD" : ""));
        }
    }
    return lines;
}

namespace {

void addLine(std::vector<render::LineVertex>& lines, const glm::vec3& from, const glm::vec3& to,
             const glm::vec3& color) {
    lines.push_back({from, color});
    lines.push_back({to, color});
}

// Just above the floor, so it does not flicker against it.
glm::vec3 lift(const glm::vec3& point) {
    return point + glm::vec3(0, 0.03f, 0);
}

// The outline of a wedge on the ground, cut short where something stands at eye height.
void addWedge(std::vector<render::LineVertex>& lines, const world::World& world,
              const glm::vec3& feet, float yawDegrees, float fovDegrees, float range,
              float eyeHeight, const glm::vec3& color) {
    constexpr int segments = 48;
    const glm::vec3 eye = feet + glm::vec3(0, eyeHeight, 0);
    glm::vec3 previous = lift(feet);
    for (int i = 0; i <= segments; ++i) {
        const float share = static_cast<float>(i) / segments;
        const glm::vec3 direction = core::heading(yawDegrees + fovDegrees * (share - 0.5f));
        float reach = range;
        for (const world::Aabb& solid : world.solids()) {
            if (const auto hit = world::raycast(solid, eye, direction)) {
                reach = std::min(reach, *hit);
            }
        }
        const glm::vec3 point = lift(feet + direction * reach);
        addLine(lines, previous, point, color);
        previous = point;
    }
    addLine(lines, previous, lift(feet), color);
}

} // namespace

std::vector<render::LineVertex> App::gridLines() const {
    std::vector<render::LineVertex> lines;
    std::vector<const world::NavGrid*> drawn;
    for (std::size_t i = 0; i < session_.guards().guards().size(); ++i) {
        const world::NavGrid& nav = session_.guards().grid(i);
        if (std::find(drawn.begin(), drawn.end(), &nav) != drawn.end()) {
            continue;
        }
        drawn.push_back(&nav);
        const float half = nav.settings().cellSize * 0.4f;
        for (std::size_t cell = 0; cell < nav.cellCount(); ++cell) {
            if (!nav.walkable(cell)) {
                continue;
            }
            glm::vec3 color{0.2f, 0.8f, 0.3f};
            if (const auto door = nav.door(cell)) {
                color = session_.world().locked(*door) ? glm::vec3(1.0f, 0.29f, 0.24f)
                                                       : glm::vec3(1.0f, 0.71f, 0.33f);
            }
            const glm::vec3 middle = lift(nav.center(cell));
            const glm::vec3 corners[4] = {middle + glm::vec3(-half, 0, -half),
                                          middle + glm::vec3(half, 0, -half),
                                          middle + glm::vec3(half, 0, half),
                                          middle + glm::vec3(-half, 0, half)};
            for (int side = 0; side < 4; ++side) {
                addLine(lines, corners[side], corners[(side + 1) % 4], color);
            }
        }
    }
    return lines;
}

std::vector<render::LineVertex> App::guardDebugLines() const {
    std::vector<render::LineVertex> lines;
    for (const ai::Guard& guard : session_.guards().guards()) {
        if (guard.out()) {
            continue;
        }
        const auto& route = guard.spawn().route;
        for (std::size_t i = 0; i < route.size(); ++i) {
            const glm::vec3 color = i == guard.routeIndex() ? glm::vec3(1.0f, 0.9f, 0.2f)
                                                            : glm::vec3(0.8f);
            addLine(lines, route[i].position, route[i].position + glm::vec3(0, 0.6f, 0), color);
        }
        glm::vec3 from = lift(guard.capsule().feet);
        for (const glm::vec3& point : guard.path()) {
            addLine(lines, from, lift(point), {0.56f, 0.83f, 1.0f});
            from = lift(point);
        }
        const world::Light torch = guard.flashlight();
        addLine(lines, torch.position, torch.position + torch.direction * 2.0f,
                {1.0f, 0.71f, 0.33f});

        // The view and the close awareness: grey with nothing, amber noticing or searching,
        // red alerted.
        const ai::VisionSettings& vision = guard.type().vision;
        const glm::vec3 state = guard.state() == ai::AlertState::Alert
                                    ? glm::vec3(1.0f, 0.29f, 0.24f)
                                : guard.awareness() > 0.0f || guard.attention()
                                    ? glm::vec3(1.0f, 0.71f, 0.33f)
                                    : glm::vec3(0.55f);
        const float yaw = guard.pose().yawDegrees;
        const glm::vec3 feet = guard.capsule().feet;
        addWedge(lines, session_.world(), feet, yaw, vision.fovDegrees, vision.range, vision.eyeHeight,
                 state);
        addWedge(lines, session_.world(), feet, yaw, vision.closeFovDegrees, vision.closeAwareness,
                 vision.eyeHeight, state);

        // The last place something was seen or heard.
        if (const auto point = guard.attention()) {
            for (const glm::vec3& arm : {glm::vec3(0.3f, 0, 0.3f), glm::vec3(0.3f, 0, -0.3f)}) {
                addLine(lines, lift(*point - arm), lift(*point + arm), state);
            }
            addLine(lines, *point, *point + glm::vec3(0, 1.0f, 0), state);
        }
    }
    return lines;
}

std::vector<render::LineVertex> App::noiseDebugLines() const {
    constexpr int segments = 64;
    std::vector<render::LineVertex> lines;
    for (const NoiseRing& ring : noiseRings_) {
        const world::NoiseEvent& noise = ring.noise;
        const bool guards = !session_.guards().guards().empty();
        const float ear =
            guards ? session_.guards().guards().front().type().vision.eyeHeight : 0.0f;
        glm::vec3 previousOpen{};
        glm::vec3 previousReach{};
        for (int i = 0; i <= segments; ++i) {
            const glm::vec3 direction =
                core::heading(360.0f * static_cast<float>(i) / segments);
            // How far that way the sound carries, walls and doors included. What is left of
            // it only falls with distance, so halving finds the edge.
            float low = 0.0f;
            float high = noise.radius;
            for (int step = 0; guards && step < 10; ++step) {
                const float middle = (low + high) * 0.5f;
                const float left = noise.radius * ai::soundShare(session_.world(), noise_.sound,
                                                                 noise.position,
                                                                 noise.position +
                                                                     direction * middle,
                                                                 ear);
                (middle <= left ? low : high) = middle;
            }
            const glm::vec3 open = lift(noise.position + direction * noise.radius);
            const glm::vec3 reach = lift(noise.position + direction * (guards ? low : high));
            if (i > 0) {
                addLine(lines, previousOpen, open, glm::vec3(0.35f));
                addLine(lines, previousReach, reach, {0.56f, 0.83f, 1.0f});
            }
            previousOpen = open;
            previousReach = reach;
        }
    }
    return lines;
}

std::vector<render::Figure> App::guardFigures(float alpha) const {
    std::vector<render::Figure> figures;
    for (const ai::Guard& guard : session_.guards().guards()) {
        const ai::GuardPose pose = guard.pose(alpha);
        const ai::GuardType& type = guard.type();
        const float swing = std::sin(pose.walkPhase) * pose.walkAmount;
        // A blow swings the free arm up and out, and back again.
        const float strike = std::sin(pose.strike * glm::pi<float>());
        const float arm = swing * type.animation.armSwingDegrees * (1.0f - strike) -
                          strike * type.animation.strikeArmDegrees;
        const ai::GuardCondition condition = guard.condition();
        figures.push_back({pose.feet, pose.yawDegrees, type.height,
                           swing * type.animation.legSwingDegrees, arm,
                           {type.flashlight.up, type.flashlight.forward, type.flashlight.right},
                           condition == ai::GuardCondition::Down,
                           condition == ai::GuardCondition::Carried ||
                               condition == ai::GuardCondition::Hidden,
                           !guard.out()});
    }
    return figures;
}

void App::drawInterface(platform::Size size, const render::CameraView& view, float alpha) {
    canvas_.clear();
    game::HudState state = session_.hud();
    state.guards = game::awarenessMarkers(session_.world(), session_.guards().guards(),
                                          view.position, view.projection * view.view,
                                          hudConfig_.markers, alpha);
    ui::drawHud(canvas_, state, hudConfig_, size.width, size.height);
    canvasRenderer_->draw(canvas_, size.width, size.height);
}

std::vector<render::GlowBox> App::glowBoxes(float alpha) const {
    // Fixtures sit just above their lamps.
    const glm::vec3 fixtureSize(0.24f, 0.06f, 0.24f);
    const glm::vec3 above(0.0f, 0.05f, 0.0f);
    constexpr float coinSize = 0.05f;
    const world::World& world = session_.world();

    std::vector<render::GlowBox> glows;
    for (std::size_t i = 0; i < world.lampCount(); ++i) {
        const bool lit = i < world.lightLevels().size() && world.lightLevels()[i] > 0.05f;
        glows.push_back({world.light(i).position + above, fixtureSize, lit});
    }
    for (std::size_t i = 0; i < session_.terminals().size(); ++i) {
        glows.push_back({session_.terminals()[i].position, glm::vec3(game::terminalSize),
                         !session_.kit().usedTerminals[i]});
    }
    for (const game::Coin& coin : session_.kit().coins) {
        glows.push_back({coin.previous + (coin.position - coin.previous) * alpha,
                         glm::vec3(coinSize), true});
    }
    return glows;
}

std::string App::shadowViewName() const {
    if (!shadowView_) {
        return {};
    }
    const world::Light& light = renderer_->light(*shadowView_);
    const char* kind = !light.castsShadow             ? "no shadow"
                       : render::needsCubeMap(light) ? "cube map"
                                                     : "flat map";
    return std::format("F6: {} ({})", light.id, kind);
}

std::vector<world::Box> App::movingBoxes(float alpha) const {
    std::vector<world::Box> boxes;
    const world::World& world = session_.world();
    for (std::size_t i = 0; i < world.doorCount(); ++i) {
        boxes.push_back(world.doorBox(i, alpha));
    }
    for (std::size_t i = 0; i < world.switchCount(); ++i) {
        boxes.push_back(world.switchBox(i));
    }
    return boxes;
}

game::PlayerInput App::readPlayerInput() const {
    using platform::Key;
    const game::MoveInput move = readFlyInput();
    const bool crouch = window_.isDown(Key::C) || window_.isDown(Key::LeftControl);
    return {move.forward, move.right, window_.isDown(Key::LeftShift), crouch, jumpRequested_};
}

game::MoveInput App::readFlyInput() const {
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
    const glm::vec3 eye = freeCamera_ ? freeCamera_->position(alpha)
                                      : session_.player().eyePosition(alpha);
    const game::Look& look = freeCamera_ ? freeCamera_->look() : session_.player().look();
    return {glm::lookAt(eye, eye + look.direction(), glm::vec3(0, 1, 0)),
            glm::perspective(glm::radians(config_.camera.fovDegrees), aspect, nearPlane, farPlane),
            eye};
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
