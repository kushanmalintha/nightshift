#pragma once

#include "ai/guard_config.h"
#include "audio/device.h"
#include "audio/mixer.h"
#include "core/log.h"
#include "game/app_config.h"
#include "game/awareness.h"
#include "game/campaign.h"
#include "game/difficulty.h"
#include "game/flow.h"
#include "game/free_camera.h"
#include "game/gadget_config.h"
#include "game/noise.h"
#include "game/player.h"
#include "game/progress.h"
#include "game/session.h"
#include "game/suspended.h"
#include "game/settings_page.h"
#include "game/soundscape.h"
#include "game/user_settings.h"
#include "platform/window.h"
#include "render/canvas_renderer.h"
#include "render/gl_context.h"
#include "render/renderer.h"
#include "ui/debug_overlay.h"
#include "ui/hud_config.h"
#include "ui/menus.h"
#include "world/level.h"
#include "world/noise_event.h"
#include "world/world.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace ns {

// A camera put somewhere for a picture, instead of the player's eyes.
struct Viewpoint {
    glm::vec3 position{};
    float yawDegrees = 0.0f;
    float pitchDegrees = 0.0f;
};

struct RunOptions {
    std::optional<int> maxFrames;                     // exit after this many frames
    std::optional<std::filesystem::path> screenshot;  // saved from the last of those frames
    std::optional<std::filesystem::path> level;       // replaces the campaign
    bool captureMouse = true;                         // capture the cursor at startup
    bool vsync = true;                                // false to measure performance
    bool audio = true;                                // false to stay silent
    // The screen to open on: main, missions, briefing, loadout, play, pause, failed or debrief. With
    // none, the main menu, or straight into play when a level is named.
    std::optional<std::string> screen;
    std::size_t entry = 0;                            // the entry point of those screens
    std::size_t mission = 0;                          // and the mission of the campaign
    // Where the save and the settings are kept. None: nothing is read or written.
    std::optional<std::filesystem::path> saveDirectory;
    std::size_t tab = 0; // of the settings screen
    std::optional<game::Difficulty> difficulty; // in place of the one last played on
    std::optional<Viewpoint> view;
    std::filesystem::path pictures; // where F9 saves to
    bool crashTest = false;         // crash on purpose after a few frames
};

// The settings files of data/, apart from the level, and what the player has chosen.
struct Settings {
    game::AppConfig app;
    game::PlayerConfig player;
    game::NoiseSettings noise;
    ui::HudConfig hud;
    ai::GuardSettings guards;
    game::GadgetSettings gadgets;
    game::AudioSettings audio;
    game::Economy economy;
    game::DifficultySettings difficulty;
    game::UserSettings defaults;    // data/settings.json
    game::UserSettings user;        // the player's own, over the defaults
    std::string version;            // of the game, shown on the main menu
    std::filesystem::path userFile; // where those are kept; empty: nothing is written
};

// Owns the window and the systems, and runs the main loop.
class App {
public:
    // levels are those of the campaign's missions, in order. vsync false keeps it off whatever
    // the player has chosen. Throws std::runtime_error if the window or renderer cannot be
    // created.
    App(core::Logger& log, const Settings& settings, const game::Campaign& campaign,
        std::vector<world::Level> levels, const std::filesystem::path& root, bool vsync);

    // Returns the process exit code.
    int run(const RunOptions& options);

private:
    void openSave(const RunOptions& options);
    void writeSave();
    void openSuspended(const RunOptions& options); // finds a mission left part way
    // Which mission of the campaign it is. Throws core::ConfigError if it cannot be gone on with.
    std::size_t missionOf(const game::SuspendedMission& left) const;
    void keepMission(); // writes the last checkpoint, to go on from after quitting
    void dropMission(); // this run was finished or given up
    void discardSuspended(const std::string& why); // it cannot be used: set it aside
    void resumeMission();
    void openScreen(const RunOptions& options); // what --screen and --level ask for
    void handleInput();
    void handleMenuInput();
    void handleSettingsInput();
    void handlePlayInput();
    void applySettings(); // makes the game what the player has chosen
    std::vector<game::WindowSize> windowSizes() const; // those the screen has room for
    // Whether a key of the control went down, or is down. Mouse buttons count only while the
    // mouse belongs to the game.
    bool pressed(game::Control control, bool mouse) const;
    bool held(game::Control control) const;
    void handleDebugKeys();
    void act(game::FlowEvent event);
    void startMission();
    void endMission();    // back to the menus
    void finishMission(); // it was completed: pay and record
    void showProgress();  // tells the menus what the save has opened
    const world::Level& level() const; // of the mission chosen, at the difficulty chosen
    const std::vector<world::Level>& levels() const; // every mission at that difficulty
    void showShop();                    // tells the menus what can be bought
    game::CarryLimits carried() const;  // with what has been bought
    void screenChanged(game::Screen from);
    void tick(float stepSeconds);
    void restart(); // from the last checkpoint
    void drawMission(const RunOptions& options, platform::Size size, float alpha,
                     ui::FrameStats& stats);
    std::vector<std::string> visibilityLines() const;
    std::vector<std::string> guardLines() const; // F3, on the debug panel
    std::vector<std::string> noiseLines() const; // F4, on the debug panel
    std::vector<render::LineVertex> gridLines() const;  // F8
    std::vector<render::LineVertex> guardDebugLines() const; // F3
    std::vector<render::LineVertex> noiseDebugLines() const; // F4
    std::vector<render::Figure> guardFigures(float alpha) const;
    std::vector<render::GlowBox> glowBoxes(float alpha) const; // lamps, screens, coins
    std::vector<render::SmokePuffs> smoke() const;
    std::vector<render::FigurePart> props(float alpha) const;   // pickups, cameras, lifts, traps
    // The HUD while there is a mission, and the menu of the screen over it.
    void drawInterface(platform::Size size, const render::CameraView* view, float alpha);
    game::PlayerInput readPlayerInput() const;
    game::MoveInput readFlyInput() const;
    std::string shadowViewName() const;
    std::vector<world::Box> movingBoxes(float alpha) const;
    render::CameraView buildView(float alpha, float aspect) const;
    void saveScreenshot(const std::filesystem::path& path, platform::Size size);

    core::Logger& log_;
    Settings settings_;
    game::AppConfig config_;
    game::PlayerConfig playerConfig_;
    game::NoiseSettings noise_;
    ui::HudConfig hudConfig_;
    game::UserSettings user_;
    bool allowVsync_;
    game::Campaign campaign_;
    // One for each mission of the campaign, as each difficulty plays it.
    std::array<std::vector<world::Level>, game::difficultyCount> leveled_;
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

    game::SaveData save_;
    std::filesystem::path savePath_; // empty: nothing is written
    bool hasSave_ = false;
    std::filesystem::path suspendedPath_;               // empty: nothing is written
    std::optional<game::SuspendedMission> suspended_;   // what that file holds
    bool ownsSuspended_ = false;                        // the mission being played is that one
    std::optional<game::Flow> flow_;       // set before the first frame
    std::optional<game::Session> session_; // the mission being played, if one is
    std::optional<game::Debrief> debrief_; // of the mission just completed
    std::vector<ui::Rect> menuRects_;      // where the items of the screen are, as drawn
    std::optional<game::SettingsPage> settingsPage_; // while that screen is up
    std::vector<ui::SettingsArea> settingsAreas_;    // and what the mouse can be on
    game::StanceLatches latches_;
    platform::CursorPosition cursor_{};
    bool captureWanted_ = true;                  // the mouse is taken for looking while playing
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
    bool showOverlay_ = false; // F1; it would cover the objectives
    bool screenshotRequested_ = false;
};

} // namespace ns
