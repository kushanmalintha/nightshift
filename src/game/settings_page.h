#pragma once

#include "game/user_settings.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace ns::game {

enum class SettingsTab { Controls, Audio, Graphics, Accessibility, Count };

enum class Setting {
    Key,
    MouseSensitivity,
    InvertY,
    Master,
    Effects,
    Music,
    DisplayMode,
    WindowSize,
    Vsync,
    FieldOfView,
    Bloom,
    ColourBlind,
    UiScale,
    Subtitles,
    ReduceMotion,
    CrouchMode,
    RunMode,
};

struct SettingRow {
    Setting setting = Setting::Key;
    Control control = Control::MoveForward; // of a key row
    std::string label;
    std::string value;   // empty for a key row
    float share = -1.0f; // how full a slider is, or negative for a row that is not one
    std::array<std::string, keysPerControl> keys{}; // the names on a key row
    bool enabled = true;
};

struct WindowSize {
    int width = 0;
    int height = 0;
    bool operator==(const WindowSize&) const = default;
};

// The parts of the screen the mouse can be on.
enum class SettingsPart { Tab, Row, Less, More, KeyCell, Reset, Back };

struct SettingsHit {
    SettingsPart part = SettingsPart::Back;
    std::size_t index = 0;  // the tab, or the row
    std::size_t column = 0; // of a key cell
};

// The settings screen: what it shows and what the keys and the mouse do to it. Holds no
// window, so that it can be tested. Changes are made to its own copy of the settings, which
// whoever runs the game applies.
//
// The focus goes through the tab strip (0), each row of the tab, Reset and Back.
class SettingsPage {
public:
    // sizes: the window sizes to choose between, smallest first.
    SettingsPage(const UserSettings& current, const UserSettings& defaults,
                 std::vector<WindowSize> sizes);

    const UserSettings& settings() const { return settings_; }
    SettingsTab tab() const { return tab_; }
    void setTab(SettingsTab tab);
    std::vector<SettingRow> rows() const;

    std::size_t focus() const { return focus_; }
    std::size_t column() const { return column_; } // which key of a key row has the focus
    std::size_t resetFocus() const { return rows().size() + 1; }
    std::size_t backFocus() const { return rows().size() + 2; }

    // Up and down.
    void moveFocus(int by);
    // Left and right: the tab, the value or the key column.
    void sideways(int by);
    // Enter. True if the screen is to be left.
    bool activate();
    // The mouse has moved onto something, or clicked it. click is true to leave.
    void point(const SettingsHit& hit);
    bool click(const SettingsHit& hit);
    // Empties the key that has the focus.
    void clearKey();

    // Waiting for the key to put on a control.
    bool capturing() const { return capturing_; }
    // A key or button pressed while waiting. Esc gives up, Backspace and Delete empty the
    // place, and keys that cannot be used are passed over.
    void capture(platform::Key key);

private:
    const SettingRow* focusedRow(const std::vector<SettingRow>& rows) const;
    void adjust(Setting setting, int by);
    void reset(); // the tab shown, to the defaults

    UserSettings settings_;
    UserSettings defaults_;
    std::vector<WindowSize> sizes_;
    SettingsTab tab_ = SettingsTab::Controls;
    std::size_t focus_ = 0;
    std::size_t column_ = 0;
    bool capturing_ = false;
};

std::string_view tabName(SettingsTab tab);

} // namespace ns::game
