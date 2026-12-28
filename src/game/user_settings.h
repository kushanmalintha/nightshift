#pragma once

#include "core/log.h"
#include "platform/keys.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ns::game {

// The things a key or mouse button can be put on.
enum class Control {
    MoveForward, MoveBack, MoveLeft, MoveRight, Jump, Crouch, Run, Interact, UseGadget,
    Slot1, Slot2, Slot3, Slot4,
    Count
};

inline constexpr std::size_t controlCount = static_cast<std::size_t>(Control::Count);
inline constexpr std::size_t keysPerControl = 2;

using ControlKeys = std::array<platform::Key, keysPerControl>;

// The name used in the settings files, such as "moveForward".
std::string_view controlId(Control control);

// What the player has chosen (docs/DATA_FORMATS.md section 9). data/settings.json holds the
// values the game comes with, and the player's own file those that were changed.
struct UserSettings {
    // Controls. The sensitivity is a percentage of data/app.json's.
    int mouseSensitivity = 100;
    bool invertY = false;
    std::array<ControlKeys, controlCount> keys{};
    // Audio, in percent.
    int master = 100;
    int effects = 100;
    int music = 100;
    // Graphics. The size is that of the window when not fullscreen.
    bool fullscreen = false;
    int width = 1280;
    int height = 720;
    bool vsync = true;
    int fieldOfView = 70; // vertical, in degrees
    bool bloom = true;
    // Accessibility.
    bool colourBlind = false;
    int uiScale = 100; // of the in-game display, in percent
    bool subtitles = false;
    bool reduceMotion = false;
    bool toggleCrouch = false; // press to crouch and again to stand, instead of holding
    bool toggleRun = false;

    bool operator==(const UserSettings&) const = default;

    const ControlKeys& keysOf(Control control) const {
        return keys[static_cast<std::size_t>(control)];
    }
    // The key to name on screen for a control: the first it has, or None.
    platform::Key keyFor(Control control) const;
};

// The limits of the values, used by the files and by the settings screen.
struct SettingLimits {
    int lowest = 0;
    int highest = 100;
    int step = 10;
};
inline constexpr SettingLimits sensitivityLimits{10, 300, 10};
inline constexpr SettingLimits volumeLimits{0, 100, 10};
inline constexpr SettingLimits fieldOfViewLimits{50, 100, 5};
inline constexpr SettingLimits uiScaleLimits{80, 150, 10};

// Puts a key on a control. If another place had it, that place gets what this one held, so
// that no key does two things. None empties the place.
void bindKey(UserSettings& settings, Control control, std::size_t slot, platform::Key key);

// With a base, fields that are missing keep the base's values; without one every field is
// required. Throws core::ConfigError for a file that cannot be used.
UserSettings parseUserSettings(const nlohmann::json& json, const std::string& fileName,
                               std::vector<std::string>& warnings,
                               const UserSettings* base = nullptr);
nlohmann::json toJson(const UserSettings& settings);

// The player's settings at path, over the defaults. A file that cannot be used is set aside
// and the defaults are returned. An empty path is no file.
UserSettings loadUserSettings(const std::filesystem::path& path, const UserSettings& defaults,
                              core::Logger& log);
void saveUserSettings(const std::filesystem::path& path, const UserSettings& settings,
                      core::Logger& log);

// Crouching and running that stay on until pressed again, when the settings say so.
struct StanceLatches {
    bool crouch = false;
    bool run = false;

    // The keys that went down since last time. Running stands the player up, and crouching
    // ends a run.
    void press(const UserSettings& settings, bool crouchPressed, bool runPressed);
};

} // namespace ns::game
