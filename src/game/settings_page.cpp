#include "game/settings_page.h"

#include <algorithm>
#include <format>

namespace ns::game {
namespace {

std::string_view controlLabel(Control control) {
    static constexpr std::array<std::string_view, controlCount> labels{
        "Move forward",  "Move back",     "Move left",     "Move right",    "Jump",
        "Crouch",        "Run",           "Interact",      "Use gadget",    "Gadget slot 1",
        "Gadget slot 2", "Gadget slot 3", "Gadget slot 4"};
    return labels[static_cast<std::size_t>(control)];
}

SettingRow slider(Setting setting, std::string label, int value, const SettingLimits& limits,
                  std::string shown) {
    SettingRow row;
    row.setting = setting;
    row.label = std::move(label);
    row.value = std::move(shown);
    row.share = static_cast<float>(value - limits.lowest) /
                static_cast<float>(limits.highest - limits.lowest);
    return row;
}

SettingRow percent(Setting setting, std::string label, int value, const SettingLimits& limits) {
    return slider(setting, std::move(label), value, limits, std::format("{}%", value));
}

SettingRow choice(Setting setting, std::string label, std::string value, bool enabled = true) {
    SettingRow row;
    row.setting = setting;
    row.label = std::move(label);
    row.value = std::move(value);
    row.enabled = enabled;
    return row;
}

SettingRow onOff(Setting setting, std::string label, bool on) {
    return choice(setting, std::move(label), on ? "ON" : "OFF");
}

void step(int& value, int by, const SettingLimits& limits) {
    value = std::clamp(value + by * limits.step, limits.lowest, limits.highest);
}

} // namespace

std::string_view tabName(SettingsTab tab) {
    switch (tab) {
    case SettingsTab::Controls: return "CONTROLS";
    case SettingsTab::Audio: return "AUDIO";
    case SettingsTab::Graphics: return "GRAPHICS";
    case SettingsTab::Accessibility: return "ACCESSIBILITY";
    case SettingsTab::Count: break;
    }
    return "";
}

SettingsPage::SettingsPage(const UserSettings& current, const UserSettings& defaults,
                           std::vector<WindowSize> sizes)
    : settings_(current), defaults_(defaults), sizes_(std::move(sizes)) {}

void SettingsPage::setTab(SettingsTab tab) {
    tab_ = tab;
    focus_ = 0;
    column_ = 0;
    capturing_ = false;
}

std::vector<SettingRow> SettingsPage::rows() const {
    std::vector<SettingRow> rows;
    const UserSettings& s = settings_;
    switch (tab_) {
    case SettingsTab::Controls:
        for (std::size_t i = 0; i < controlCount; ++i) {
            SettingRow row;
            row.control = static_cast<Control>(i);
            row.label = controlLabel(row.control);
            for (std::size_t k = 0; k < keysPerControl; ++k) {
                row.keys[k] = platform::keyName(s.keys[i][k]);
            }
            rows.push_back(std::move(row));
        }
        rows.push_back(percent(Setting::MouseSensitivity, "Mouse sensitivity", s.mouseSensitivity,
                               sensitivityLimits));
        rows.push_back(onOff(Setting::InvertY, "Invert mouse up and down", s.invertY));
        break;
    case SettingsTab::Audio:
        rows.push_back(percent(Setting::Master, "Master volume", s.master, volumeLimits));
        rows.push_back(percent(Setting::Effects, "Effects volume", s.effects, volumeLimits));
        rows.push_back(percent(Setting::Music, "Music volume", s.music, volumeLimits));
        break;
    case SettingsTab::Graphics:
        rows.push_back(choice(Setting::DisplayMode, "Display",
                              s.fullscreen ? "FULLSCREEN" : "WINDOW"));
        rows.push_back(choice(Setting::WindowSize, "Window size",
                              s.fullscreen ? std::string("DESKTOP")
                                           : std::format("{} x {}", s.width, s.height),
                              !s.fullscreen));
        rows.push_back(onOff(Setting::Vsync, "Vertical sync", s.vsync));
        rows.push_back(slider(Setting::FieldOfView, "Field of view", s.fieldOfView,
                              fieldOfViewLimits, std::format("{} deg", s.fieldOfView)));
        rows.push_back(onOff(Setting::Bloom, "Glow around lamps", s.bloom));
        break;
    case SettingsTab::Accessibility:
        rows.push_back(onOff(Setting::ColourBlind, "Colour-blind palette", s.colourBlind));
        rows.push_back(percent(Setting::UiScale, "Size of the in-game display", s.uiScale,
                               uiScaleLimits));
        rows.push_back(onOff(Setting::Subtitles, "Subtitles for important sounds", s.subtitles));
        rows.push_back(onOff(Setting::ReduceMotion, "Reduce motion", s.reduceMotion));
        rows.push_back(choice(Setting::CrouchMode, "Crouch key",
                              s.toggleCrouch ? "PRESS" : "HOLD"));
        rows.push_back(choice(Setting::RunMode, "Run key", s.toggleRun ? "PRESS" : "HOLD"));
        break;
    case SettingsTab::Count: break;
    }
    return rows;
}

const SettingRow* SettingsPage::focusedRow(const std::vector<SettingRow>& rows) const {
    return focus_ >= 1 && focus_ <= rows.size() ? &rows[focus_ - 1] : nullptr;
}

void SettingsPage::moveFocus(int by) {
    const int count = static_cast<int>(backFocus()) + 1;
    focus_ = static_cast<std::size_t>(((static_cast<int>(focus_) + by) % count + count) % count);
}

void SettingsPage::sideways(int by) {
    const std::vector<SettingRow> all = rows();
    if (focus_ == 0) {
        const int count = static_cast<int>(SettingsTab::Count);
        setTab(static_cast<SettingsTab>((static_cast<int>(tab_) + by + count) % count));
    } else if (const SettingRow* row = focusedRow(all)) {
        if (row->setting == Setting::Key) {
            column_ = by > 0 ? 1 : 0;
        } else if (row->enabled) {
            adjust(row->setting, by);
        }
    } else { // Reset and Back, side by side
        focus_ = by > 0 ? backFocus() : resetFocus();
    }
}

bool SettingsPage::activate() {
    const std::vector<SettingRow> all = rows();
    if (focus_ == backFocus()) {
        return true;
    }
    if (focus_ == resetFocus()) {
        reset();
    } else if (focus_ == 0) {
        sideways(1);
    } else if (const SettingRow* row = focusedRow(all)) {
        if (row->setting == Setting::Key) {
            capturing_ = true;
        } else if (row->enabled && row->share < 0.0f) {
            // A choice goes on to the next, and round again.
            if (row->setting == Setting::WindowSize) {
                const WindowSize now{settings_.width, settings_.height};
                if (!sizes_.empty()) {
                    auto next = std::find(sizes_.begin(), sizes_.end(), now);
                    next = next == sizes_.end() || next + 1 == sizes_.end() ? sizes_.begin()
                                                                            : next + 1;
                    settings_.width = next->width;
                    settings_.height = next->height;
                }
            } else {
                adjust(row->setting, 1);
            }
        }
    }
    return false;
}

void SettingsPage::adjust(Setting setting, int by) {
    UserSettings& s = settings_;
    switch (setting) {
    case Setting::Key: break;
    case Setting::MouseSensitivity: step(s.mouseSensitivity, by, sensitivityLimits); break;
    case Setting::InvertY: s.invertY = !s.invertY; break;
    case Setting::Master: step(s.master, by, volumeLimits); break;
    case Setting::Effects: step(s.effects, by, volumeLimits); break;
    case Setting::Music: step(s.music, by, volumeLimits); break;
    case Setting::DisplayMode: s.fullscreen = !s.fullscreen; break;
    case Setting::WindowSize: {
        const WindowSize now{s.width, s.height};
        const auto found = std::find(sizes_.begin(), sizes_.end(), now);
        if (sizes_.empty()) {
            break;
        }
        // A size that is not on the list, from a file edited by hand, goes to an end of it.
        auto index = found == sizes_.end() ? (by > 0 ? -1 : static_cast<int>(sizes_.size()))
                                           : static_cast<int>(found - sizes_.begin());
        index = std::clamp(index + by, 0, static_cast<int>(sizes_.size()) - 1);
        s.width = sizes_[static_cast<std::size_t>(index)].width;
        s.height = sizes_[static_cast<std::size_t>(index)].height;
        break;
    }
    case Setting::Vsync: s.vsync = !s.vsync; break;
    case Setting::FieldOfView: step(s.fieldOfView, by, fieldOfViewLimits); break;
    case Setting::Bloom: s.bloom = !s.bloom; break;
    case Setting::ColourBlind: s.colourBlind = !s.colourBlind; break;
    case Setting::UiScale: step(s.uiScale, by, uiScaleLimits); break;
    case Setting::Subtitles: s.subtitles = !s.subtitles; break;
    case Setting::ReduceMotion: s.reduceMotion = !s.reduceMotion; break;
    case Setting::CrouchMode: s.toggleCrouch = !s.toggleCrouch; break;
    case Setting::RunMode: s.toggleRun = !s.toggleRun; break;
    }
}

void SettingsPage::point(const SettingsHit& hit) {
    if (capturing_) {
        return;
    }
    switch (hit.part) {
    case SettingsPart::Tab: focus_ = 0; break;
    case SettingsPart::Row:
    case SettingsPart::Less:
    case SettingsPart::More: focus_ = hit.index + 1; break;
    case SettingsPart::KeyCell:
        focus_ = hit.index + 1;
        column_ = hit.column;
        break;
    case SettingsPart::Reset: focus_ = resetFocus(); break;
    case SettingsPart::Back: focus_ = backFocus(); break;
    }
}

bool SettingsPage::click(const SettingsHit& hit) {
    if (capturing_) {
        return false;
    }
    point(hit);
    const std::vector<SettingRow> all = rows();
    switch (hit.part) {
    case SettingsPart::Tab: setTab(static_cast<SettingsTab>(hit.index)); break;
    case SettingsPart::Less:
    case SettingsPart::More:
        if (const SettingRow* row = focusedRow(all); row != nullptr && row->enabled) {
            adjust(row->setting, hit.part == SettingsPart::Less ? -1 : 1);
        }
        break;
    case SettingsPart::Row: {
        // A click on a key row's name does nothing: the key cells are what is clicked.
        const SettingRow* row = focusedRow(all);
        return row != nullptr && row->setting != Setting::Key ? activate() : false;
    }
    case SettingsPart::KeyCell:
    case SettingsPart::Reset:
    case SettingsPart::Back: return activate();
    }
    return false;
}

void SettingsPage::clearKey() {
    const std::vector<SettingRow> all = rows();
    if (const SettingRow* row = focusedRow(all); row != nullptr && row->setting == Setting::Key) {
        bindKey(settings_, row->control, column_, platform::Key::None);
    }
}

void SettingsPage::capture(platform::Key key) {
    if (!capturing_) {
        return;
    }
    if (key == platform::Key::Escape) {
        capturing_ = false;
        return;
    }
    const bool empties = key == platform::Key::Backspace || key == platform::Key::Delete;
    if (!empties && !platform::bindable(key)) {
        return;
    }
    capturing_ = false;
    if (empties) {
        clearKey();
        return;
    }
    const std::vector<SettingRow> all = rows();
    if (const SettingRow* row = focusedRow(all)) {
        bindKey(settings_, row->control, column_, key);
    }
}

void SettingsPage::reset() {
    UserSettings& s = settings_;
    const UserSettings& d = defaults_;
    switch (tab_) {
    case SettingsTab::Controls:
        s.keys = d.keys;
        s.mouseSensitivity = d.mouseSensitivity;
        s.invertY = d.invertY;
        break;
    case SettingsTab::Audio:
        s.master = d.master;
        s.effects = d.effects;
        s.music = d.music;
        break;
    case SettingsTab::Graphics:
        s.fullscreen = d.fullscreen;
        s.width = d.width;
        s.height = d.height;
        s.vsync = d.vsync;
        s.fieldOfView = d.fieldOfView;
        s.bloom = d.bloom;
        break;
    case SettingsTab::Accessibility:
        s.colourBlind = d.colourBlind;
        s.uiScale = d.uiScale;
        s.subtitles = d.subtitles;
        s.reduceMotion = d.reduceMotion;
        s.toggleCrouch = d.toggleCrouch;
        s.toggleRun = d.toggleRun;
        break;
    case SettingsTab::Count: break;
    }
}

} // namespace ns::game
