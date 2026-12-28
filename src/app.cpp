#include "app.h"

#include "ai/senses.h"
#include "core/angles.h"
#include "core/fixed_timestep.h"
#include "core/json_reader.h"
#include "core/png.h"
#include "platform/files.h"
#include "ui/hud.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <stdexcept>
#include <system_error>
#include <string>
#include <vector>

namespace ns {
namespace {

#ifdef NDEBUG
constexpr bool debugBuild = false;
#else
constexpr bool debugBuild = true;
#endif

platform::WindowDesc windowDesc(const Settings& settings, bool vsync) {
    return {settings.user.width,          settings.user.height,     settings.app.window.title,
            settings.user.vsync && vsync, settings.user.fullscreen, debugBuild};
}

game::SessionSettings sessionSettings(const Settings& settings) {
    return {settings.player,      settings.noise,        settings.guards,
            settings.gadgets,     settings.app.flicker,  settings.app.lighting,
            settings.hud.timings, game::defaultLoadout, 0,
            settings.hud.map};
}

constexpr int sampleRate = 48000;

} // namespace

App::App(core::Logger& log, const Settings& settings, const game::Campaign& campaign,
         std::vector<world::Level> levels, const std::filesystem::path& root, bool vsync)
    : log_(log),
      settings_(settings),
      config_(settings.app),
      playerConfig_(settings.player),
      noise_(settings.noise),
      hudConfig_(settings.hud),
      user_(settings.user),
      allowVsync_(vsync),
      campaign_(campaign),
      root_(root),
      window_(windowDesc(settings, vsync)) {
    for (std::size_t i = 0; i < game::difficultyCount; ++i) {
        for (const world::Level& level : levels) {
            leveled_[i].push_back(game::atDifficulty(level, static_cast<game::Difficulty>(i)));
        }
    }
    mixer_.emplace(sampleRate, settings.audio.mix, levels.front().seed);
    soundscape_.emplace(*mixer_, settings.audio.soundscape, settings.noise.sound,
                        settings.player.eyeHeightStanding);
    render::loadGl(&platform::Window::getGlProcAddress);
    log_.info("Graphics: {}", render::describeGl());

    if (debugBuild) {
        glDebug_.emplace(log_);
    }
    renderer_.emplace(root_ / "shaders", config_.render, config_.lighting);
    canvasRenderer_.emplace(root_ / "shaders");
    // Hard has the most guards, so it is what the limits have to hold.
    for (const world::Level& level :
         leveled_[static_cast<std::size_t>(game::Difficulty::Hard)]) {
        log_.info("Level \"{}\": {} boxes, {} doors, {} lights, {} guards on hard", level.name,
                  level.boxes.size(), level.doors.size(), level.lights.size(),
                  level.guards.size());
        if (level.lights.size() > world::maxLights) {
            log_.warn("Only the first {} lights are used", world::maxLights);
        }
        // Dogs carry no torch.
        const auto carries = [this](const world::GuardSpawn& guard) {
            const auto type = settings_.guards.types.find(guard.type);
            return type == settings_.guards.types.end() || !type->second.dog;
        };
        const auto torches = std::count_if(level.guards.begin(), level.guards.end(), carries) +
                             std::count_if(level.reinforcements.begin(),
                                           level.reinforcements.end(), carries);
        if (static_cast<std::size_t>(torches) > world::maxFlashlights) {
            log_.warn("Only the first {} flashlights give light", world::maxFlashlights);
        }
    }
    if (debugBuild) {
        overlay_.emplace(window_.handle());
    }
    applySettings();
}

void App::applySettings() {
    config_.camera = settings_.app.camera;
    config_.camera.mouseDegreesPerCount *= static_cast<float>(user_.mouseSensitivity) / 100.0f;
    config_.camera.invertY = user_.invertY;
    config_.camera.fovDegrees = static_cast<float>(user_.fieldOfView);

    hudConfig_ = settings_.hud;
    if (user_.colourBlind) {
        hudConfig_.accent = hudConfig_.colourBlind.accent;
        hudConfig_.warning = hudConfig_.colourBlind.warning;
        hudConfig_.danger = hudConfig_.colourBlind.danger;
        hudConfig_.success = hudConfig_.colourBlind.success;
    }
    hudConfig_.uiScale = static_cast<float>(user_.uiScale) / 100.0f;
    hudConfig_.reduceMotion = user_.reduceMotion;

    mixer_->setVolumes(static_cast<float>(user_.master) / 100.0f,
                       static_cast<float>(user_.effects) / 100.0f,
                       static_cast<float>(user_.music) / 100.0f);
    renderer_->setBloom(user_.bloom);
    // In the world as on the display, so that a lamp means what the same colour means there.
    renderer_->setSignalColors(
        user_.colourBlind ? std::optional(render::SignalColors{glm::vec3(hudConfig_.danger),
                                                               glm::vec3(hudConfig_.success),
                                                               glm::vec3(hudConfig_.warning)})
                          : std::nullopt);
    window_.setDisplay(user_.fullscreen, user_.width, user_.height);
    window_.setVsync(user_.vsync && allowVsync_);
}

std::vector<game::WindowSize> App::windowSizes() const {
    constexpr game::WindowSize common[] = {{1280, 720},  {1366, 768},  {1600, 900},
                                           {1920, 1080}, {2560, 1440}, {3840, 2160}};
    const platform::Size desktop = window_.desktopSize();
    std::vector<game::WindowSize> sizes;
    for (const game::WindowSize& size : common) {
        if (desktop.width == 0 || (size.width <= desktop.width && size.height <= desktop.height)) {
            sizes.push_back(size);
        }
    }
    if (sizes.empty()) {
        sizes.push_back(common[0]);
    }
    return sizes;
}

bool App::pressed(game::Control control, bool mouse) const {
    const game::ControlKeys& keys = user_.keysOf(control);
    return std::any_of(keys.begin(), keys.end(), [this, mouse](platform::Key key) {
        return key != platform::Key::None && (mouse || !platform::isMouseButton(key)) &&
               window_.wasPressed(key);
    });
}

bool App::held(game::Control control) const {
    const game::ControlKeys& keys = user_.keysOf(control);
    return std::any_of(keys.begin(), keys.end(), [this](platform::Key key) {
        return key != platform::Key::None && window_.isDown(key);
    });
}

void App::openSave(const RunOptions& options) {
    if (!options.saveDirectory) {
        return;
    }
    savePath_ = *options.saveDirectory / "save_1.json";
    std::error_code ec;
    if (!std::filesystem::exists(savePath_, ec)) {
        return;
    }
    try {
        std::vector<std::string> warnings;
        save_ = game::parseSave(core::loadJsonFile(savePath_), savePath_.generic_string(),
                                warnings);
        hasSave_ = true;
        for (const std::string& warning : warnings) {
            log_.warn("{}", warning);
        }
        game::backfillBestPay(save_,
                              leveled_[static_cast<std::size_t>(game::Difficulty::Normal)],
                              settings_.economy);
    } catch (const core::ConfigError& e) {
        // Set it aside rather than write over it.
        std::filesystem::path aside = savePath_;
        aside.replace_extension(".broken.json");
        std::filesystem::rename(savePath_, aside, ec);
        log_.error("{}. The save was moved to {}", e.what(), aside.generic_string());
        if (ec) {
            savePath_.clear();
        }
    }
}

void App::writeSave() {
    if (savePath_.empty()) {
        return;
    }
    if (platform::replaceTextFile(savePath_, game::toJson(save_).dump(2) + "\n")) {
        log_.info("Saved progress to {}", savePath_.generic_string());
    } else {
        log_.error("Could not save progress to {}", savePath_.generic_string());
    }
}

void App::openSuspended(const RunOptions& options) {
    if (!options.saveDirectory) {
        return;
    }
    suspendedPath_ = *options.saveDirectory / "mission.json";
    std::error_code ec;
    if (!std::filesystem::exists(suspendedPath_, ec)) {
        return;
    }
    try {
        std::vector<std::string> warnings;
        game::SuspendedMission left = game::parseSuspendedMission(
            core::loadJsonFile(suspendedPath_), suspendedPath_.generic_string(), warnings);
        for (const std::string& warning : warnings) {
            log_.warn("{}", warning);
        }
        missionOf(left);
        suspended_ = std::move(left);
    } catch (const core::ConfigError& e) {
        discardSuspended(e.what());
    }
    flow_->setResumable(suspended_.has_value());
}

std::size_t App::missionOf(const game::SuspendedMission& left) const {
    const auto refuse = [this](std::string_view why) {
        return core::ConfigError(std::format("{}: {}", suspendedPath_.generic_string(), why));
    };
    const std::optional<game::Difficulty> difficulty = game::difficultyFromId(left.difficulty);
    if (!difficulty) {
        throw refuse("no such difficulty");
    }
    const std::vector<world::Level>& all = leveled_[static_cast<std::size_t>(*difficulty)];
    const auto found = std::find_if(all.begin(), all.end(), [&left](const world::Level& level) {
        return level.id == left.level;
    });
    if (found == all.end()) {
        throw refuse("no such mission");
    }
    if (found->checksum != left.checksum) {
        throw refuse("the mission has changed since it was left");
    }
    if (left.entry >= found->entryPoints.size()) {
        throw refuse("no such way in");
    }
    if (left.loadout.size() != game::slotCount ||
        !std::all_of(left.loadout.begin(), left.loadout.end(), [](const std::string& id) {
            return game::gadgetFromId(id).has_value();
        })) {
        throw refuse("no such gadgets");
    }
    return static_cast<std::size_t>(found - all.begin());
}

void App::discardSuspended(const std::string& why) {
    std::filesystem::path aside = suspendedPath_;
    aside.replace_extension(".broken.json");
    std::error_code ec;
    std::filesystem::rename(suspendedPath_, aside, ec);
    log_.error("{}. The mission left part way was moved to {}", why, aside.generic_string());
    suspended_.reset();
    ownsSuspended_ = false;
}

void App::keepMission() {
    if (suspendedPath_.empty() || !session_ || session_->complete()) {
        return;
    }
    std::optional<nlohmann::json> state = session_->writeCheckpoint();
    if (!state) {
        return; // no checkpoint yet: what an earlier run left stays
    }
    game::SuspendedMission left;
    left.level = level().id;
    left.checksum = level().checksum;
    left.difficulty = game::difficultyId(flow_->difficulty());
    left.entry = flow_->entry();
    for (const game::Gadget gadget : flow_->loadout()) {
        left.loadout.emplace_back(game::gadgetId(gadget));
    }
    left.seconds = session_->missionSeconds();
    left.state = std::move(*state);
    if (!platform::replaceTextFile(suspendedPath_, game::toJson(left).dump() + "\n")) {
        log_.error("Could not keep the mission in {}", suspendedPath_.generic_string());
        return;
    }
    suspended_ = std::move(left);
    ownsSuspended_ = true;
    flow_->setResumable(true);
}

void App::dropMission() {
    if (!ownsSuspended_) {
        return;
    }
    std::error_code ec;
    std::filesystem::remove(suspendedPath_, ec);
    if (ec) {
        log_.error("Could not remove {}", suspendedPath_.generic_string());
    }
    suspended_.reset();
    ownsSuspended_ = false;
    flow_->setResumable(false);
}

void App::resumeMission() {
    if (!suspended_) {
        return;
    }
    try {
        const std::size_t mission = missionOf(*suspended_);
        flow_->setDifficulty(*game::difficultyFromId(suspended_->difficulty));
        showProgress();
        game::Loadout loadout{};
        for (std::size_t i = 0; i < game::slotCount; ++i) {
            loadout[i] = *game::gadgetFromId(suspended_->loadout[i]);
        }
        flow_->select(mission, suspended_->entry, loadout);
        startMission();
        session_->resume(suspended_->state, suspended_->seconds);
        soundscape_->reset(*session_);
        ownsSuspended_ = true;
        flow_->startPlaying();
    } catch (const core::ConfigError& e) {
        endMission();
        discardSuspended(e.what());
        flow_->setResumable(false);
    }
}

void App::openScreen(const RunOptions& options) {
    const std::string screen =
        options.screen.value_or(options.level ? "play" : "main");
    if (screen == "main") {
        return;
    }
    if (screen == "settings") {
        const auto items = flow_->items();
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (items[i].command == game::Command::OpenSettings) {
                flow_->choose(i);
                screenChanged(game::Screen::MainMenu);
                settingsPage_->setTab(static_cast<game::SettingsTab>(std::min(
                    options.tab, static_cast<std::size_t>(game::SettingsTab::Count) - 1)));
                break;
            }
        }
        return;
    }
    // Walk the menus, as a player would.
    const auto choose = [this](game::Command command, std::size_t index = 0) {
        const auto items = flow_->items();
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (items[i].command == command && items[i].index == index) {
                flow_->choose(i);
                return;
            }
        }
    };
    choose(game::Command::NewGame);
    choose(game::Command::NewGame); // over a save it asks twice
    // As if the jobs before were done.
    if (screen == "missions" || screen == "shop" || options.mission > 0) {
        std::vector<game::Gadget> all;
        for (std::size_t i = 0; i < game::gadgetCount; ++i) {
            all.push_back(static_cast<game::Gadget>(i));
        }
        flow_->setProgress(std::vector<bool>(levels().size(), true), std::move(all));
        flow_->escape(); // from the briefing to the missions
        showShop();
        if (screen == "missions") {
            return;
        }
        if (screen == "shop") {
            choose(game::Command::OpenShop);
            return;
        }
        choose(game::Command::SelectMission, options.mission);
    }
    choose(game::Command::SelectEntry, options.entry);
    if (screen == "briefing") {
        return;
    }
    choose(game::Command::ToLoadout);
    if (flow_->missing() == game::Gadget::Grapple) { // pack what the entry needs
        choose(game::Command::ToggleGadget, static_cast<std::size_t>(game::Gadget::Baton));
        choose(game::Command::ToggleGadget, static_cast<std::size_t>(game::Gadget::Grapple));
    }
    if (screen == "loadout") {
        return;
    }
    flow_->startPlaying();
    startMission();
    if (screen == "pause") {
        flow_->escape();
    } else if (screen == "failed") {
        flow_->missionFailed();
    } else if (screen == "debrief") {
        debrief_ = game::debrief(level(), session_->mission(), session_->missionSeconds(),
                                 settings_.economy);
        debrief_->difficulty = game::difficultyId(flow_->difficulty());
        game::SaveData trial = save_; // as it would be paid, without keeping it
        debrief_->paid = game::record(trial, level().id, *debrief_);
        flow_->missionComplete();
    } else if (screen != "play") {
        throw std::runtime_error(std::format("Unknown screen: {}", screen));
    }
}

const std::vector<world::Level>& App::levels() const {
    return leveled_[static_cast<std::size_t>(flow_->difficulty())];
}

const world::Level& App::level() const {
    return levels()[flow_->mission()];
}

game::CarryLimits App::carried() const {
    game::CarryLimits limits = playerConfig_.carryLimits;
    game::LockpickSettings lockpick = settings_.gadgets.lockpick;
    game::NoiseSettings noise = noise_;
    game::applyUpgrades(settings_.economy.upgrades, save_.upgrades, limits, lockpick, noise);
    return limits;
}

void App::showShop() {
    std::vector<game::Gadget> owned;
    for (std::size_t i = 0; i < game::gadgetCount; ++i) {
        if (flow_->unlocked(static_cast<game::Gadget>(i))) {
            owned.push_back(static_cast<game::Gadget>(i));
        }
    }
    std::vector<game::FlowOffer> offers;
    for (const game::Upgrade& upgrade : settings_.economy.upgrades) {
        offers.push_back({upgrade.name, game::offerState(upgrade, save_.upgrades, save_.money,
                                                         owned) == game::OfferState::Buyable});
    }
    flow_->setShop(std::move(offers));
}

void App::showProgress() {
    std::vector<std::string> ids;
    for (const world::Level& level : levels()) {
        ids.push_back(level.id);
    }
    const std::vector<bool> open = game::openMissions(ids, save_);
    save_.unlocked = game::ownedGadgets(campaign_, open, save_);
    flow_->setProgress(open, save_.unlocked);
    showShop();
}

void App::startMission() {
    ownsSuspended_ = false; // until this run reaches a checkpoint of its own
    game::SessionSettings settings = sessionSettings(settings_);
    settings.loadout = flow_->loadout();
    settings.entry = flow_->entry();
    const game::Difficulty difficulty = flow_->difficulty();
    game::applyDifficulty(settings_.difficulty.of(difficulty), settings.guards);
    game::applyUpgrades(settings_.economy.upgrades, save_.upgrades, settings.player.carryLimits,
                        settings.gadgets.lockpick, settings.noise);
    // The choice is remembered for the next time.
    if (save_.difficulty != game::difficultyId(difficulty)) {
        save_.difficulty = game::difficultyId(difficulty);
        writeSave();
    }
    log_.info("Mission \"{}\" on {}", level().name, game::difficultyId(difficulty));
    session_.emplace(level(), settings, log_);
    renderer_->setLevel(level(), session_->guards().allFlashlights());
    soundscape_->reset(*session_);
    debrief_.reset();
    freeCamera_.reset();
    shadowView_.reset();
    jumpRequested_ = false;
    useRequested_ = false;
    fireRequested_ = false;
    selectRequested_.reset();
    latches_ = {};
    noiseRings_.clear();
}

void App::endMission() {
    session_.reset();
    freeCamera_.reset();
    mixer_->stopAll();
}

void App::finishMission() {
    dropMission();
    debrief_ = game::debrief(level(), session_->mission(), session_->missionSeconds(),
                             settings_.economy);
    debrief_->difficulty = game::difficultyId(flow_->difficulty());
    debrief_->paid = game::record(save_, level().id, *debrief_);
    showProgress();
    writeSave();
    log_.info("Paid {} of {}", debrief_->paid, debrief_->total);
}

void App::act(game::FlowEvent event) {
    switch (event) {
    case game::FlowEvent::None: break;
    case game::FlowEvent::Quit: window_.requestClose(); break;
    case game::FlowEvent::NewGame:
        save_ = {};
        hasSave_ = true;
        flow_->setDifficulty(game::Difficulty::Normal);
        // A new game starts from nothing, a mission left part way included.
        if (suspended_) {
            ownsSuspended_ = true;
            dropMission();
        }
        showProgress();
        writeSave();
        break;
    case game::FlowEvent::StartMission: startMission(); break;
    case game::FlowEvent::ResumeMission: resumeMission(); break;
    case game::FlowEvent::RestartCheckpoint: restart(); break;
    case game::FlowEvent::LeaveMission:
        // After completion there is nothing left to drop; before it, the run is given up.
        dropMission();
        endMission();
        break;
    case game::FlowEvent::Buy: {
        const game::Upgrade& upgrade = settings_.economy.upgrades[flow_->purchase()];
        if (game::buy(upgrade, save_.upgrades, save_.money, save_.unlocked)) {
            log_.info("Bought {}", upgrade.name);
            mixer_->play({audio::Sound::Coin});
            writeSave();
        }
        showShop();
        break;
    }
    }
}

// Takes or frees the mouse, and quietens a mission that is not running.
void App::screenChanged(game::Screen from) {
    const game::Screen now = flow_->screen();
    if (now == from) {
        return;
    }
    if (now == game::Screen::Playing) {
        window_.setCursorCaptured(captureWanted_);
        // A key or click that chose the menu item is not an order to the player.
        jumpRequested_ = false;
        useRequested_ = false;
        fireRequested_ = false;
    } else {
        window_.setCursorCaptured(false);
        if (now != game::Screen::Failed) {
            mixer_->stopAll();
        }
    }
    if (from == game::Screen::Settings) {
        // Kept once on the way out, not at every step of a slider.
        game::saveUserSettings(settings_.userFile, user_, log_);
        settingsPage_.reset();
    }
    if (now == game::Screen::Settings) {
        settingsPage_.emplace(user_, settings_.defaults, windowSizes());
    }
    menuRects_.clear();
    settingsAreas_.clear();
    cursor_ = window_.cursorPosition();
}

void App::handleSettingsInput() {
    using platform::Key;
    game::SettingsPage& page = *settingsPage_;
    const auto went = [this](Key a, Key b) {
        return window_.wasPressed(a) || window_.wasPressed(b);
    };

    const platform::CursorPosition cursor = window_.cursorPosition();
    std::optional<game::SettingsHit> under;
    for (const ui::SettingsArea& area : settingsAreas_) {
        if (area.rect.contains({cursor.x, cursor.y})) {
            under = area.hit;
        }
    }
    const bool moved = cursor.x != cursor_.x || cursor.y != cursor_.y;
    cursor_ = cursor;

    bool leave = false;
    if (page.capturing()) {
        page.capture(window_.firstPressed());
    } else {
        // Only a mouse that moves takes the focus, as on the other screens.
        if (under && moved) {
            page.point(*under);
        }
        if (went(Key::Up, Key::W)) {
            page.moveFocus(-1);
        }
        if (went(Key::Down, Key::S)) {
            page.moveFocus(1);
        }
        if (went(Key::Left, Key::A)) {
            page.sideways(-1);
        }
        if (went(Key::Right, Key::D)) {
            page.sideways(1);
        }
        if (went(Key::Backspace, Key::Delete)) {
            page.clearKey();
        }
        if (window_.wasPressed(Key::Escape)) {
            leave = true;
        } else if (window_.wasClicked()) {
            leave = under && page.click(*under);
        } else if (went(Key::Enter, Key::Space) || window_.wasPressed(Key::E)) {
            leave = page.activate();
        }
    }

    // Changes are seen and heard at once.
    if (!(page.settings() == user_)) {
        const bool louder =
            page.settings().master != user_.master || page.settings().effects != user_.effects;
        user_ = page.settings();
        applySettings();
        // The window may have moved under a mouse that did not: that takes no focus.
        cursor_ = window_.cursorPosition();
        if (louder) {
            mixer_->play({audio::Sound::Coin});
        }
    }
    mixer_->setLoop(audio::Sound::Music, !leave && page.tab() == game::SettingsTab::Audio);
    if (leave) {
        flow_->closeSettings();
    }
}

void App::handleMenuInput() {
    using platform::Key;
    const auto pressed = [this](Key a, Key b) {
        return window_.wasPressed(a) || window_.wasPressed(b);
    };

    const platform::CursorPosition cursor = window_.cursorPosition();
    std::optional<std::size_t> under;
    for (std::size_t i = 0; i < menuRects_.size(); ++i) {
        if (menuRects_[i].contains({cursor.x, cursor.y})) {
            under = i;
        }
    }
    // Only a mouse that moves takes the focus, so that the keys work with it lying on a button.
    if (under && (cursor.x != cursor_.x || cursor.y != cursor_.y) && *under != flow_->focus()) {
        flow_->setFocus(*under);
    }
    cursor_ = cursor;

    if (window_.wasPressed(Key::Escape)) {
        act(flow_->escape());
        return;
    }
    if (pressed(Key::Up, Key::W) || pressed(Key::Left, Key::A)) {
        flow_->moveFocus(-1);
    }
    if (pressed(Key::Down, Key::S) || pressed(Key::Right, Key::D)) {
        flow_->moveFocus(1);
    }
    if (window_.wasClicked()) {
        if (under) {
            act(flow_->choose(*under));
        }
        return;
    }
    if (pressed(Key::Enter, Key::Space) || window_.wasPressed(Key::E)) {
        act(flow_->chooseFocused());
    }
}

void App::handlePlayInput() {
    using platform::Key;
    if (window_.wasPressed(Key::Escape)) {
        act(flow_->escape()); // pause
        return;
    }
    const bool overPanel = overlay_ && showOverlay_ && overlay_->wantsMouse();
    const bool mouse = window_.cursorCaptured(); // before a click takes it
    // The click that captures the mouse does nothing else.
    if (window_.wasClicked() && !window_.cursorCaptured() && !overPanel) {
        captureWanted_ = true;
        window_.setCursorCaptured(true);
    }
    const platform::MouseDelta turned = window_.mouseDelta();
    if (freeCamera_) {
        freeCamera_->turn(turned.x, turned.y);
    } else {
        session_->turn(config_.camera, turned.x, turned.y);
        using game::Control;
        jumpRequested_ = jumpRequested_ || pressed(Control::Jump, mouse);
        useRequested_ = useRequested_ || pressed(Control::Interact, mouse);
        fireRequested_ = fireRequested_ || pressed(Control::UseGadget, mouse);
        latches_.press(user_, pressed(Control::Crouch, mouse), pressed(Control::Run, mouse));
        constexpr Control slotControls[] = {Control::Slot1, Control::Slot2, Control::Slot3,
                                            Control::Slot4};
        const game::Loadout slots = session_->hud().slots;
        for (std::size_t i = 0; i < game::slotCount; ++i) {
            if (pressed(slotControls[i], mouse)) {
                selectRequested_ = slots[i];
            }
        }
    }
    if (debugBuild && window_.wasPressed(Key::F5)) {
        if (freeCamera_) {
            freeCamera_.reset();
        } else {
            freeCamera_.emplace(config_.camera, session_->player().eyePosition(1.0f),
                                session_->player().look());
        }
    }
}

void App::handleDebugKeys() {
    using platform::Key;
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
    if (window_.wasPressed(Key::F6) && session_) { // off, then each light in turn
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

void App::handleInput() {
    const game::Screen from = flow_->screen();
    if (from == game::Screen::Playing) {
        handlePlayInput();
    } else if (from == game::Screen::Settings) {
        handleSettingsInput();
    } else {
        handleMenuInput();
    }
    handleDebugKeys();
    screenChanged(from);
}

void App::restart() {
    session_->restart();
    jumpRequested_ = false;
    useRequested_ = false;
    fireRequested_ = false;
    selectRequested_.reset();
    latches_ = {};
    noiseRings_.clear();
    soundscape_->reset(*session_);
}

void App::tick(float stepSeconds) {
    if (!session_ || flow_->screen() != game::Screen::Playing) {
        return;
    }
    game::TickInput input;
    if (freeCamera_) {
        freeCamera_->update(readFlyInput(), stepSeconds);
    } else {
        input.move = readPlayerInput();
        input.use = useRequested_;
        // A press and release between two ticks still counts as held for this one.
        input.useHeld = useRequested_ || held(game::Control::Interact);
        input.fire = fireRequested_;
        input.select = selectRequested_;
        jumpRequested_ = false;
        useRequested_ = false;
        fireRequested_ = false;
        selectRequested_.reset();
    }
    const std::optional<std::size_t> reached = session_->checkpoint();
    session_->tick(input, stepSeconds);
    soundscape_->tick(*session_, stepSeconds);
    if (session_->checkpoint() != reached) {
        keepMission();
    }

    std::erase_if(noiseRings_, [stepSeconds](NoiseRing& ring) {
        ring.secondsLeft -= stepSeconds;
        return ring.secondsLeft <= 0.0f;
    });
    for (const world::NoiseEvent& noise : session_->noises()) {
        const bool single = noise.source == world::NoiseSource::Landing ||
                            noise.source == world::NoiseSource::Coin ||
                            noise.source == world::NoiseSource::Dart ||
                            noise.source == world::NoiseSource::Lift ||
                            noise.source == world::NoiseSource::Smoke ||
                            noise.source == world::NoiseSource::Gas ||
                            noise.source == world::NoiseSource::Grapple;
        noiseRings_.push_back({noise, single ? hudConfig_.timings.noiseHoldSeconds : 0.0f});
    }

    const game::Screen from = flow_->screen();
    if (session_->failure() != game::Failure::None) {
        flow_->missionFailed();
    } else if (session_->complete()) {
        finishMission();
        flow_->missionComplete();
    }
    screenChanged(from);
}

int App::run(const RunOptions& options) {
    core::FixedTimestep timestep;
    ui::FrameStats stats;
    int shadowMapsDrawn = 0;
    captureWanted_ = options.captureMouse && !options.maxFrames;
    openSave(options);
    std::vector<game::FlowMission> missions;
    for (const world::Level& each : leveled_.front()) {
        missions.push_back({each.entryPoints});
    }
    flow_.emplace(std::move(missions), save_.unlocked, hasSave_);
    flow_->setDifficulty(options.difficulty.value_or(
        game::difficultyFromId(save_.difficulty).value_or(game::Difficulty::Normal)));
    showProgress();
    openSuspended(options);
    openScreen(options);
    window_.setCursorCaptured(captureWanted_ && flow_->screen() == game::Screen::Playing);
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

        if (session_) {
            // Nothing moves unless the mission is running, so the last tick is drawn as it
            // ended.
            const auto alpha = flow_->screen() == game::Screen::Playing
                                   ? static_cast<float>(timestep.alpha())
                                   : 1.0f;
            drawMission(options, size, alpha, stats);
            shadowMapsDrawn += stats.shadowMapsDrawn;
        } else {
            drawInterface(size, nullptr, 1.0f);
        }
        if (overlay_ && showOverlay_ && flow_->screen() == game::Screen::Playing) {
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
            saveScreenshot(options.pictures /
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
        if (options.crashTest && totalFrames == 30) {
            log_.warn("Crashing on purpose (--crash-test)");
            volatile int* nowhere = nullptr;
            *nowhere = 1;
        }
        if (lastFrame) {
            break;
        }
    }

    if (settingsPage_) { // the window was closed with the screen still up
        game::saveUserSettings(settings_.userFile, user_, log_);
    }
    keepMission(); // with the time played up to now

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
    if (session_) {
        log_.info("Visibility {:.0f}, noise {:.1f} m", session_->visibility(),
                  session_->noiseMetres());
        const glm::vec3 feet = session_->player().feet();
        log_.info("Player at ({:.2f}, {:.2f}, {:.2f}), yaw {:.0f}, {}, health {:.0f}", feet.x,
                  feet.y, feet.z, session_->player().look().yawDegrees(),
                  session_->player().crouched() ? "crouched" : "standing",
                  session_->health().value());
        for (const std::string& line : guardLines()) {
            log_.info("Guard {}", line);
        }
    }
    const int glErrors = glDebug_ ? glDebug_->errorCount() : 0;
    if (glDebug_) {
        log_.info("OpenGL errors: {}", glErrors);
    }
    return glErrors == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

void App::drawMission(const RunOptions& options, platform::Size size, float alpha,
                      ui::FrameStats& stats) {
    const float aspect = static_cast<float>(size.width) / static_cast<float>(size.height);
    if (options.view && !freeCamera_) {
        game::Look look(options.view->yawDegrees);
        const float sign = config_.camera.invertY ? 1.0f : -1.0f;
        look.turn(config_.camera, 0.0f,
                  options.view->pitchDegrees / (config_.camera.mouseDegreesPerCount * sign));
        freeCamera_.emplace(config_.camera, options.view->position, look);
    }
    const render::CameraView view = buildView(alpha, aspect);
    const std::vector<world::Box> boxes = movingBoxes(alpha);
    const std::vector<render::Figure> figures = guardFigures(alpha);
    const std::vector<world::Light> torches = session_->guards().flashlights(alpha);
    const std::vector<render::GlowBox> glows = glowBoxes(alpha);
    const std::vector<render::FigurePart> parts = props(alpha);
    soundscape_->listen(view.position, freeCamera_ ? freeCamera_->look().yawDegrees()
                                                   : session_->player().look().yawDegrees());
    const auto counts = renderer_->draw(
        view, {boxes, session_->world().lightLevels(), figures, torches, glows, parts, smoke()},
        size.width, size.height);
    stats.lightCount = renderer_->drawnLightCount();
    stats.shadowedLights = renderer_->shadowedLightCount();
    stats.drawCalls = counts.drawCalls;
    stats.shadowMapsDrawn = counts.shadowMapsDrawn;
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

    const game::Player& player = session_->player();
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
    stats.health = session_->health().value();
    stats.visibility = showVisibility_ ? visibilityLines() : std::vector<std::string>{};
    stats.guards = showGuards_ ? guardLines() : std::vector<std::string>{};
    stats.noise = showNoise_ ? noiseLines() : std::vector<std::string>{};
    drawInterface(size, &view, alpha);
}

std::vector<std::string> App::visibilityLines() const {
    const world::World& world = session_->world();
    std::vector<std::string> lines{
        std::format("Visibility {:.0f}, noise {:.1f} m", session_->visibility(),
                    session_->noiseMetres()),
        std::format("Ambient    {:.2f}", world.ambientLight())};
    for (const world::LampShare& share :
         world::lampShares(world, session_->pose(), playerConfig_.visibility)) {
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
    const game::Alarm& alarm = session_->alarm();
    if (alarm.lockedDown()) {
        lines.emplace_back("Lockdown");
    } else if (alarm.ringing()) {
        lines.push_back(
            std::format("Alarm, lockdown in {:.0f} s", alarm.secondsToLockdown()));
    }
    for (const ai::Guard& guard : session_->guards().guards()) {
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
        for (const ai::Guard& guard : session_->guards().guards()) {
            const ai::GuardType& type = guard.type();
            const glm::vec3 feet = guard.capsule().feet;
            const float reach =
                ai::heardRadius(session_->world(), noise_.sound, noise, feet, type.vision.eyeHeight,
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
    for (std::size_t i = 0; i < session_->guards().guards().size(); ++i) {
        const world::NavGrid& nav = session_->guards().grid(i);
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
                color = session_->world().locked(*door) ? glm::vec3(1.0f, 0.29f, 0.24f)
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
    for (const ai::SecurityCamera& camera : session_->guards().cameras()) {
        if (camera.disabled()) {
            continue;
        }
        constexpr float height = 2.8f; // cameras hang about this far over their floor
        addWedge(lines, session_->world(), camera.position() - glm::vec3(0, height, 0),
                 camera.yawDegrees(), camera.type().vision.fovDegrees, camera.type().vision.range,
                 height, camera.alarmed() ? glm::vec3(1.0f, 0.29f, 0.24f) : glm::vec3(0.55f));
    }
    for (const ai::Guard& guard : session_->guards().guards()) {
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
        addWedge(lines, session_->world(), feet, yaw, vision.fovDegrees, vision.range, vision.eyeHeight,
                 state);
        addWedge(lines, session_->world(), feet, yaw, vision.closeFovDegrees, vision.closeAwareness,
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
        const bool guards = !session_->guards().guards().empty();
        const float ear =
            guards ? session_->guards().guards().front().type().vision.eyeHeight : 0.0f;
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
                const float left = noise.radius * ai::soundShare(session_->world(), noise_.sound,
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
    // Those with torches first, in the order of the torches, then the dogs: the renderer
    // leaves figure i out of the shadows of torch i.
    for (const bool dogs : {false, true}) {
        for (const ai::Guard& guard : session_->guards().guards()) {
            if (guard.dog() != dogs) {
                continue;
            }
            const ai::GuardPose pose = guard.pose(alpha);
            const ai::GuardType& type = guard.type();
            const float swing = std::sin(pose.walkPhase) * pose.walkAmount;
            // A blow swings the free arm up and out, and back again.
            const float strike = std::sin(pose.strike * glm::pi<float>());
            const float arm = swing * type.animation.armSwingDegrees * (1.0f - strike) -
                              strike * type.animation.strikeArmDegrees;
            const ai::GuardCondition condition = guard.condition();
            figures.push_back(
                {pose.feet, pose.yawDegrees, type.height, swing * type.animation.legSwingDegrees,
                 arm, {type.flashlight.up, type.flashlight.forward, type.flashlight.right},
                 condition == ai::GuardCondition::Down,
                 condition == ai::GuardCondition::Carried ||
                     condition == ai::GuardCondition::Hidden,
                 !guard.out(), type.radioIntervalSeconds > 0.0f, type.dog,
                 type.dartsToSleep > 1});
        }
    }
    return figures;
}

void App::drawInterface(platform::Size size, const render::CameraView* view, float alpha) {
    canvas_.clear();
    const game::Screen screen = flow_->screen();
    if (view != nullptr &&
        (screen == game::Screen::Playing || screen == game::Screen::Failed)) {
        game::HudState state = session_->hud();
        const glm::mat4 viewProjection = view->projection * view->view;
        state.guards = game::awarenessMarkers(session_->world(), session_->guards().guards(),
                                              view->position, viewProjection,
                                              hudConfig_.markers, alpha);
        const std::vector<game::AwarenessMarker> cameras = game::cameraMarkers(
            session_->world(), session_->guards().cameras(), view->position, viewProjection);
        state.guards.insert(state.guards.end(), cameras.begin(), cameras.end());
        const auto hook = static_cast<std::size_t>(game::Gadget::Grapple);
        if (state.selected == game::Gadget::Grapple && !state.hiding &&
            session_->carries(game::Gadget::Grapple) && session_->kit().cooldown[hook] <= 0.0f) {
            const auto aimed = session_->grappleAim();
            state.anchors = game::anchorMarkers(
                session_->world(), session_->anchors(), view->position, viewProjection,
                settings_.gadgets.grapple.range,
                aimed ? std::optional<std::size_t>(aimed->anchor) : std::nullopt);
        }
        state.edges = game::edgeMarkers(session_->guards().guards(), view->position,
                                        session_->player().look().yawDegrees(), viewProjection,
                                        hudConfig_.edgeRangeMetres);
        const auto named = [this](game::Control control) {
            const platform::Key key = user_.keyFor(control);
            return key == platform::Key::None ? std::string("?")
                                              : std::string(platform::keyName(key));
        };
        state.interactKey = named(game::Control::Interact);
        state.useKey = named(game::Control::UseGadget);
        if (user_.subtitles) {
            state.subtitles = soundscape_->subtitles();
        }
        ui::drawHud(canvas_, state, hudConfig_, size.width, size.height);
    }
    std::vector<std::string> dogTypes;
    for (const auto& [name, type] : settings_.guards.types) {
        if (type.dog) {
            dogTypes.push_back(name);
        }
    }
    const game::CarryLimits limits = carried();
    ui::MenuContext context{level(),
                            save_,
                            limits,
                            debrief_ ? &*debrief_ : nullptr,
                            levels(),
                            dogTypes,
                            settings_.economy.upgrades,
                            &settings_.difficulty};
    context.version = "Version " + settings_.version;
    if (suspended_ && flow_->screen() == game::Screen::MainMenu) {
        const auto left = std::find_if(levels().begin(), levels().end(),
                                       [this](const world::Level& each) {
                                           return each.id == suspended_->level;
                                       });
        if (left != levels().end()) {
            const int seconds = static_cast<int>(suspended_->seconds);
            std::string difficulty = suspended_->difficulty;
            std::transform(difficulty.begin(), difficulty.end(), difficulty.begin(), [](char c) {
                return static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            });
            context.resumeName = left->name;
            context.resumeDetail =
                std::format("{}, {}:{:02} PLAYED", difficulty, seconds / 60, seconds % 60);
        }
    }
    if (settingsPage_) {
        settingsAreas_ =
            ui::drawSettings(canvas_, *settingsPage_, hudConfig_, size.width, size.height);
    } else {
        menuRects_ = ui::drawMenu(canvas_, *flow_, context, hudConfig_, size.width, size.height);
    }
    canvasRenderer_->draw(canvas_, size.width, size.height);
}

std::vector<render::FigurePart> App::props(float alpha) const {
    std::vector<render::FigurePart> parts;
    const auto add = [&parts](const glm::mat4& base, const glm::vec3& at, const glm::vec3& size,
                              render::FigureColor color) {
        parts.push_back({glm::translate(base, at), size, color});
    };
    const auto placed = [](const glm::vec3& position, float yawDegrees) {
        return glm::rotate(glm::translate(glm::mat4(1.0f), position),
                           glm::radians(-yawDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
    };

    const std::span<const world::Item> items = session_->items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (session_->kit().takenItems[i]) {
            continue;
        }
        const glm::mat4 base = placed(items[i].position, 0.0f);
        using render::FigureColor;
        switch (items[i].type) {
        case world::ItemType::Target: // a small drum in a cradle
            add(base, {0, 0, 0}, {0.14f, 0.2f, 0.14f}, FigureColor::Core);
            add(base, {0, 0.12f, 0}, {0.18f, 0.04f, 0.18f}, FigureColor::Metal);
            add(base, {0, -0.12f, 0}, {0.18f, 0.04f, 0.18f}, FigureColor::Metal);
            break;
        case world::ItemType::Keycard:
            add(base, {0, 0, 0}, {0.16f, 0.015f, 0.1f}, FigureColor::Card);
            break;
        case world::ItemType::Loot: // a bundle of notes
            add(base, {0, 0, 0}, {0.18f, 0.06f, 0.09f}, FigureColor::Cash);
            add(base, {0, 0, 0}, {0.04f, 0.065f, 0.095f}, FigureColor::Gear);
            break;
        }
    }

    for (const world::Lift& button : session_->lifts()) {
        const glm::mat4 base = placed(button.panel, 0.0f);
        add(base, {0, 0, 0}, {game::liftPanelSize, game::liftPanelSize, 0.06f},
            render::FigureColor::Metal);
        add(base, {0, 0, 0}, {0.08f, 0.08f, 0.09f},
            session_->world().lockedDown() ? render::FigureColor::Red
                                           : render::FigureColor::Green);
    }

    for (const ai::SecurityCamera& camera : session_->guards().cameras()) {
        const glm::mat4 base = placed(camera.position(), camera.yawDegrees(alpha));
        add(base, {0, 0.02f, -0.16f}, {0.18f, 0.16f, 0.3f}, render::FigureColor::Metal);
        add(base, {0, 0.0f, 0.0f}, {0.1f, 0.1f, 0.04f}, render::FigureColor::Gear);
        add(base, {0, 0.12f, -0.02f}, {0.05f, 0.05f, 0.05f},
            camera.disabled() ? render::FigureColor::Green
            : camera.jammed() ? render::FigureColor::Amber
                              : render::FigureColor::Red);
    }

    using render::FigureColor;
    const game::Security& security = session_->security();
    for (std::size_t i = 0; i < security.lasers().size(); ++i) {
        const world::Laser& laser = security.lasers()[i];
        const glm::vec3 along = laser.to - laser.from;
        const float length = glm::length(along);
        const float yaw = core::yawOf(along.x, along.z);
        const float top = *std::max_element(laser.heights.begin(), laser.heights.end()) + 0.12f;
        for (const glm::vec3& post : {laser.from, laser.to}) {
            add(placed(post, yaw), {0, top * 0.5f, 0}, {0.08f, top, 0.08f}, FigureColor::Metal);
        }
        const glm::mat4 base = placed((laser.from + laser.to) * 0.5f, yaw);
        const bool on = security.laserOn(i, session_->world());
        for (const float height : laser.heights) {
            if (on) {
                add(base, {0, height, 0}, {0.014f, 0.014f, length}, FigureColor::Red);
            }
            // The emitters stay, so that a gate that is off for now can still be judged.
            for (const float end : {-0.5f, 0.5f}) {
                add(base, {0, height, end * (length - 0.06f)}, {0.05f, 0.05f, 0.06f},
                    FigureColor::Gear);
            }
        }
    }

    for (std::size_t i = 0; i < security.sensors().size(); ++i) {
        const world::Sensor& sensor = security.sensors()[i];
        const bool on = security.sensorOn(i, session_->world());
        const glm::mat4 device = placed(sensor.position, 0.0f);
        add(device, {0, 0, 0}, {0.2f, 0.12f, 0.2f}, FigureColor::Metal);
        add(device, {0, -0.08f, 0}, {0.08f, 0.05f, 0.08f},
            on ? FigureColor::Red : FigureColor::Green);
        if (!on) {
            continue;
        }
        // The watched space, dashed out on the floor.
        constexpr float dash = 0.3f;
        constexpr float line = 0.04f;
        // The box may reach below the floor to catch feet, so draw on the floor itself.
        const auto storey = world::floorAt(level().floors, sensor.min.y);
        const float floorY = storey ? level().floors[*storey].y : sensor.min.y;
        const float y = std::max(sensor.min.y, floorY) + 0.012f;
        const auto dashes = [&](const glm::vec3& from, const glm::vec3& to) {
            const float length = glm::distance(from, to);
            const int count = std::max(1, static_cast<int>(length / (dash * 2.0f)));
            for (int d = 0; d < count; ++d) {
                const glm::vec3 at = glm::mix(
                    from, to, (static_cast<float>(d) + 0.5f) / static_cast<float>(count));
                const bool alongX = std::abs(to.x - from.x) > std::abs(to.z - from.z);
                add(placed(at, 0.0f), {0, 0, 0},
                    {alongX ? dash : line, 0.008f, alongX ? line : dash}, FigureColor::Amber);
            }
        };
        const glm::vec3 a{sensor.min.x, y, sensor.min.z};
        const glm::vec3 b{sensor.max.x, y, sensor.min.z};
        const glm::vec3 c{sensor.max.x, y, sensor.max.z};
        const glm::vec3 d{sensor.min.x, y, sensor.max.z};
        dashes(a, b);
        dashes(b, c);
        dashes(d, c);
        dashes(a, d);
    }

    // A ring for the hook: a frame of metal with a light in it, so it shows in the dark.
    for (const world::Anchor& anchor : session_->anchors()) {
        const glm::mat4 base = placed(anchor.position, 0.0f);
        for (const float side : {-0.13f, 0.13f}) {
            add(base, {side, 0, 0}, {0.05f, 0.31f, 0.05f}, FigureColor::Metal);
            add(base, {0, side, 0}, {0.31f, 0.05f, 0.05f}, FigureColor::Metal);
        }
        add(base, {0, 0, 0}, {0.07f, 0.07f, 0.07f}, FigureColor::Amber);
    }

    for (const game::Coin& bomb : session_->kit().bombs) {
        const glm::vec3 at = bomb.previous + (bomb.position - bomb.previous) * alpha;
        add(placed(at, 0.0f), {0, 0, 0}, {0.09f, 0.12f, 0.09f}, FigureColor::Metal);
        add(placed(at, 0.0f), {0, 0.07f, 0}, {0.04f, 0.03f, 0.04f}, FigureColor::Amber);
    }

    if (const auto& pull = session_->kit().pull) {
        // The rope, from the ring to the hand.
        const glm::vec3 ring = session_->anchors()[pull->shot.anchor].position;
        const glm::vec3 hand = session_->player().eyePosition(alpha) - glm::vec3(0.0f, 0.35f, 0.0f);
        const glm::vec3 rope = ring - hand;
        const float length = glm::length(rope);
        if (length > 0.05f) {
            const glm::vec3 forward = rope / length;
            const glm::vec3 side = glm::normalize(glm::cross(
                std::abs(forward.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0), forward));
            glm::mat4 turn(1.0f);
            turn[0] = glm::vec4(side, 0.0f);
            turn[1] = glm::vec4(glm::cross(forward, side), 0.0f);
            turn[2] = glm::vec4(forward, 0.0f);
            turn[3] = glm::vec4((ring + hand) * 0.5f, 1.0f);
            add(turn, {0, 0, 0}, {0.02f, 0.02f, length}, FigureColor::Gear);
        }
    }
    return parts;
}

std::vector<render::SmokePuffs> App::smoke() const {
    constexpr float spreadSeconds = 0.6f; // to reach its full size
    constexpr float clearSeconds = 1.5f;  // to thin away at the end
    std::vector<render::SmokePuffs> clouds;
    for (const world::SmokeCloud& cloud : session_->world().smoke()) {
        const float grown = std::min(1.0f, cloud.age / spreadSeconds);
        clouds.push_back({cloud.center, cloud.radius * (0.35f + 0.65f * grown),
                          std::min(1.0f, cloud.secondsLeft / clearSeconds), cloud.age, false,
                          session_->world().solids()});
    }
    // Thinner than smoke: it hides nothing.
    constexpr float gasDensity = 0.6f;
    for (const world::GasCloud& cloud : session_->world().gas()) {
        const float grown = std::min(1.0f, cloud.age / spreadSeconds);
        clouds.push_back({cloud.center, cloud.radius * (0.35f + 0.65f * grown),
                          gasDensity * std::min(1.0f, cloud.secondsLeft / clearSeconds),
                          cloud.age, true, session_->world().solids()});
    }
    return clouds;
}

std::vector<render::GlowBox> App::glowBoxes(float alpha) const {
    // Fixtures sit just above their lamps.
    const glm::vec3 fixtureSize(0.24f, 0.06f, 0.24f);
    const glm::vec3 above(0.0f, 0.05f, 0.0f);
    constexpr float coinSize = 0.05f;
    const world::World& world = session_->world();

    std::vector<render::GlowBox> glows;
    for (std::size_t i = 0; i < world.lampCount(); ++i) {
        if (!world.light(i).fixture) {
            continue;
        }
        const float level = i < world.lightLevels().size() ? world.lightLevels()[i] : 0.0f;
        glows.push_back({world.light(i).position + above, fixtureSize, level > 0.05f,
                         world.light(i).color, level});
    }
    for (std::size_t i = 0; i < session_->terminals().size(); ++i) {
        glows.push_back({session_->terminals()[i].position, glm::vec3(game::terminalSize),
                         !session_->kit().usedTerminals[i]});
    }
    for (const game::Coin& coin : session_->kit().coins) {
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
    const world::World& world = session_->world();
    for (std::size_t i = 0; i < world.doorCount(); ++i) {
        boxes.push_back(world.doorBox(i, alpha));
    }
    for (std::size_t i = 0; i < world.switchCount(); ++i) {
        boxes.push_back(world.switchBox(i));
    }
    return boxes;
}

game::PlayerInput App::readPlayerInput() const {
    const game::MoveInput move = readFlyInput();
    const bool run = user_.toggleRun ? latches_.run : held(game::Control::Run);
    const bool crouch = user_.toggleCrouch ? latches_.crouch : held(game::Control::Crouch);
    return {move.forward, move.right, run, crouch, jumpRequested_};
}

game::MoveInput App::readFlyInput() const {
    using game::Control;
    const auto axis = [this](Control positive, Control negative) {
        return (held(positive) ? 1.0f : 0.0f) - (held(negative) ? 1.0f : 0.0f);
    };
    return {axis(Control::MoveForward, Control::MoveBack),
            axis(Control::MoveRight, Control::MoveLeft), axis(Control::Jump, Control::Crouch),
            held(Control::Run)};
}

render::CameraView App::buildView(float alpha, float aspect) const {
    constexpr float nearPlane = 0.05f;
    constexpr float farPlane = 200.0f;
    const glm::vec3 eye = freeCamera_ ? freeCamera_->position(alpha)
                                      : session_->player().eyePosition(alpha);
    const game::Look& look = freeCamera_ ? freeCamera_->look() : session_->player().look();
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
