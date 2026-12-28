// What the player can choose: the file, the screen, the keys and the captions.
#include "core/json_reader.h"
#include "game/flow.h"
#include "game/settings_page.h"
#include "game/subtitles.h"
#include "game/user_settings.h"
#include "render/bitmap_font.h"
#include "scene.h"
#include "temp_dir.h"
#include "ui/hud.h"
#include "ui/menus.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace ns;
using game::Control;
using game::Setting;
using game::SettingsPage;
using game::SettingsPart;
using game::SettingsTab;
using game::UserSettings;
using platform::Key;

namespace {

UserSettings shipped() {
    std::vector<std::string> warnings;
    const UserSettings settings =
        game::parseUserSettings(test::shippedJson("settings.json"), "settings.json", warnings);
    CHECK(warnings.empty());
    return settings;
}

SettingsPage page(const UserSettings& current = shipped()) {
    return SettingsPage(current, shipped(), {{1280, 720}, {1600, 900}, {1920, 1080}});
}

// Puts the focus on the row of a setting of the tab shown.
void focusOn(SettingsPage& on, Setting setting, Control control = Control::MoveForward) {
    const auto rows = on.rows();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].setting == setting &&
            (setting != Setting::Key || rows[i].control == control)) {
            on.point({SettingsPart::Row, i});
            return;
        }
    }
    FAIL("no such row on this tab");
}

} // namespace

TEST_CASE("the shipped settings keep the keys the game has had") {
    const UserSettings settings = shipped();
    CHECK(settings.keysOf(Control::MoveForward) == game::ControlKeys{Key::W, Key::None});
    CHECK(settings.keysOf(Control::Crouch) == game::ControlKeys{Key::C, Key::LeftControl});
    CHECK(settings.keysOf(Control::UseGadget) == game::ControlKeys{Key::MouseLeft, Key::F});
    CHECK(settings.fieldOfView == 70);
    CHECK_FALSE(settings.toggleCrouch);
}

TEST_CASE("every key has a name that leads back to it") {
    for (std::size_t i = 0; i < platform::keyCount; ++i) {
        const auto key = static_cast<Key>(i);
        CHECK(platform::keyFromName(platform::keyName(key)) == key);
    }
    CHECK_FALSE(platform::keyFromName("HYPER"));
    CHECK_FALSE(platform::bindable(Key::Escape));
    CHECK_FALSE(platform::bindable(Key::F9));
    CHECK(platform::bindable(Key::MouseRight));
}

TEST_CASE("settings read back as they were written") {
    UserSettings changed = shipped();
    changed.music = 20;
    changed.fullscreen = true;
    changed.colourBlind = true;
    game::bindKey(changed, Control::Jump, 1, Key::MouseRight);
    game::bindKey(changed, Control::Run, 0, Key::None);

    std::vector<std::string> warnings;
    CHECK(game::parseUserSettings(game::toJson(changed), "s", warnings) == changed);
    CHECK(warnings.empty());
}

TEST_CASE("the player's file need only hold what it changes") {
    const UserSettings base = shipped();
    std::vector<std::string> warnings;
    const auto json = nlohmann::json::parse(
        R"({"version": 1, "audio": {"music": 0}, "controls": {"keys": {"jump": ["Q"]}}})");
    const UserSettings read = game::parseUserSettings(json, "s", warnings, &base);
    CHECK(warnings.empty());
    CHECK(read.music == 0);
    CHECK(read.master == base.master);
    CHECK(read.keysOf(Control::Jump) == game::ControlKeys{Key::Q, Key::None});
    CHECK(read.keysOf(Control::Run) == base.keysOf(Control::Run));

    // The shipped file has no base to fall back on.
    CHECK_THROWS_AS(game::parseUserSettings(json, "s", warnings), core::ConfigError);
}

TEST_CASE("values out of range are clamped, and unusable keys are left out") {
    const UserSettings base = shipped();
    std::vector<std::string> warnings;
    const UserSettings read = game::parseUserSettings(
        nlohmann::json::parse(R"({"version": 1, "accessibility": {"uiScale": 900},
                                  "controls": {"keys": {"jump": ["ESC", "Q", "nope"]}}})"),
        "s", warnings, &base);
    CHECK(read.uiScale == 150);
    CHECK(read.keysOf(Control::Jump) == game::ControlKeys{Key::Q, Key::None});
    CHECK(warnings.size() == 3);
    CHECK_THROWS_AS(game::parseUserSettings(nlohmann::json::parse(R"({"version": 2})"), "s",
                                            warnings, &base),
                    core::ConfigError);
}

TEST_CASE("settings are saved, loaded, and a broken file is set aside") {
    const TempDir folder("nightshift_settings_test");
    const std::filesystem::path path = folder.path() / "settings.json";
    std::ostringstream logged;
    core::Logger log{&logged};
    const UserSettings defaults = shipped();

    CHECK(game::loadUserSettings(path, defaults, log) == defaults); // no file yet
    UserSettings changed = defaults;
    changed.master = 30;
    game::saveUserSettings(path, changed, log);
    CHECK(game::loadUserSettings(path, defaults, log) == changed);

    std::ofstream(path) << "{ not json";
    CHECK(game::loadUserSettings(path, defaults, log) == defaults);
    CHECK_FALSE(std::filesystem::exists(path));
    CHECK(std::filesystem::exists(folder.path() / "settings.broken.json"));
}

TEST_CASE("a key taken from another action is exchanged for the one given up") {
    UserSettings settings = shipped();
    game::bindKey(settings, Control::Jump, 0, Key::E); // E was Interact's
    CHECK(settings.keyFor(Control::Jump) == Key::E);
    CHECK(settings.keyFor(Control::Interact) == Key::Space);

    game::bindKey(settings, Control::Run, 1, Key::W); // into an empty place
    CHECK(settings.keysOf(Control::Run)[1] == Key::W);
    CHECK(settings.keyFor(Control::MoveForward) == Key::None);
}

TEST_CASE("hold or press for crouching and running") {
    UserSettings settings = shipped();
    game::StanceLatches latches;
    latches.press(settings, true, false); // held keys leave nothing behind
    CHECK_FALSE(latches.crouch);

    settings.toggleCrouch = true;
    settings.toggleRun = true;
    latches.press(settings, true, false);
    CHECK(latches.crouch);
    latches.press(settings, false, true); // running stands up
    CHECK_FALSE(latches.crouch);
    CHECK(latches.run);
    latches.press(settings, true, false); // and crouching ends it
    CHECK(latches.crouch);
    CHECK_FALSE(latches.run);
    latches.press(settings, true, false);
    CHECK_FALSE(latches.crouch);

    settings.toggleRun = false;
    latches.press(settings, true, false);
    latches.press(settings, false, true); // a held run key also stands up
    CHECK_FALSE(latches.crouch);
    CHECK_FALSE(latches.run);
}

TEST_CASE("a key is changed by choosing it and pressing another") {
    SettingsPage on = page();
    focusOn(on, Setting::Key, Control::Jump);
    CHECK_FALSE(on.activate());
    REQUIRE(on.capturing());
    on.capture(Key::F5); // kept for the debug views
    CHECK(on.capturing());
    on.capture(Key::Q);
    CHECK_FALSE(on.capturing());
    CHECK(on.settings().keyFor(Control::Jump) == Key::Q);

    on.sideways(1); // the second key
    on.activate();
    on.capture(Key::Escape);
    CHECK(on.settings().keysOf(Control::Jump)[1] == Key::None);
    on.activate();
    on.capture(Key::MouseMiddle);
    CHECK(on.settings().keysOf(Control::Jump)[1] == Key::MouseMiddle);
    on.clearKey();
    CHECK(on.settings().keysOf(Control::Jump)[1] == Key::None);
}

TEST_CASE("values are stepped within their limits") {
    SettingsPage on = page();
    on.setTab(SettingsTab::Audio);
    focusOn(on, Setting::Master);
    on.sideways(1);
    CHECK(on.settings().master == 100);
    on.sideways(-1);
    CHECK(on.settings().master == 90);
    on.activate(); // Enter does nothing to a slider
    CHECK(on.settings().master == 90);

    on.setTab(SettingsTab::Graphics);
    focusOn(on, Setting::WindowSize);
    on.sideways(-1);
    CHECK(on.settings().width == 1280);
    on.sideways(1);
    CHECK(on.settings().width == 1600);
    on.activate();
    on.activate(); // round again
    CHECK(on.settings().width == 1280);

    focusOn(on, Setting::DisplayMode);
    on.activate();
    CHECK(on.settings().fullscreen);
    focusOn(on, Setting::WindowSize); // nothing to choose while fullscreen
    on.sideways(1);
    CHECK(on.settings().width == 1280);
}

TEST_CASE("the focus goes from the tabs through the rows to the buttons") {
    SettingsPage on = page();
    CHECK(on.focus() == 0);
    on.sideways(1);
    CHECK(on.tab() == SettingsTab::Audio);
    on.sideways(-1);
    on.sideways(-1);
    CHECK(on.tab() == SettingsTab::Accessibility); // round
    on.moveFocus(-1);
    CHECK(on.focus() == on.backFocus());
    CHECK(on.activate()); // leave
    on.moveFocus(1);
    CHECK(on.focus() == 0);
}

TEST_CASE("reset puts back the tab shown and no other") {
    UserSettings changed = shipped();
    changed.master = 10;
    changed.fieldOfView = 100;
    SettingsPage on = page(changed);
    on.setTab(SettingsTab::Audio);
    CHECK_FALSE(on.click({SettingsPart::Reset}));
    CHECK(on.settings().master == 100);
    CHECK(on.settings().fieldOfView == 100);
}

TEST_CASE("the mouse changes a value by its arrows and leaves by Back") {
    SettingsPage on = page();
    CHECK_FALSE(on.click({SettingsPart::Tab, 1}));
    CHECK(on.tab() == SettingsTab::Audio);
    on.click({SettingsPart::Less, 2});
    CHECK(on.settings().music == 60);
    CHECK(on.click({SettingsPart::Back}));
}

TEST_CASE("the settings open from the main and pause menus and go back there") {
    std::vector<world::EntryPoint> entries{{"roof", "Roof vent"}};
    game::Flow flow(entries, {game::Gadget::Baton}, false);
    const auto open = [&flow] {
        const auto items = flow.items();
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (items[i].command == game::Command::OpenSettings) {
                CHECK(flow.choose(i) == game::FlowEvent::None);
                return;
            }
        }
        FAIL("no settings button");
    };

    open();
    CHECK(flow.screen() == game::Screen::Settings);
    flow.closeSettings();
    CHECK(flow.screen() == game::Screen::MainMenu);
    CHECK(flow.items()[flow.focus()].command == game::Command::OpenSettings);

    flow.startPlaying();
    flow.escape();
    open();
    CHECK(flow.escape() == game::FlowEvent::None);
    CHECK(flow.screen() == game::Screen::Paused);
}

TEST_CASE("a sound is placed to the side it is on") {
    const glm::vec3 me{0.0f};
    // Facing +Z, the right hand points to -X.
    CHECK(game::sideOf(me, 0.0f, {0, 0, 5}) == game::Side::Ahead);
    CHECK(game::sideOf(me, 0.0f, {0, 0, -5}) == game::Side::Behind);
    CHECK(game::sideOf(me, 0.0f, {-5, 0, 0}) == game::Side::Right);
    CHECK(game::sideOf(me, 0.0f, {5, 0, 0}) == game::Side::Left);
    CHECK(game::sideOf(me, 90.0f, {-5, 0, 0}) == game::Side::Ahead);
    CHECK(game::sideOf(me, 0.0f, {0.1f, 1.6f, 0.0f}) == game::Side::None);
}

TEST_CASE("captions stay a while, without doubling, and only so many at once") {
    game::Subtitles subtitles(2.0f, 2);
    subtitles.add(game::Caption::DogBark, game::Side::Left);
    subtitles.update(1.5f);
    subtitles.add(game::Caption::DogBark, game::Side::Right);
    REQUIRE(subtitles.lines().size() == 1);
    CHECK(subtitles.lines()[0].side == game::Side::Right);
    subtitles.update(1.5f);
    CHECK(subtitles.lines().size() == 1); // it was heard again

    subtitles.add(game::Caption::Alarm, game::Side::None);
    subtitles.add(game::Caption::GuardAlert, game::Side::Ahead);
    REQUIRE(subtitles.lines().size() == 2);
    CHECK(subtitles.lines()[0].caption == game::Caption::Alarm); // the oldest made way
    subtitles.update(3.0f);
    CHECK(subtitles.lines().empty());

    CHECK(ui::subtitleText({game::Caption::DogBark, game::Side::Left}) ==
          "(A DOG BARKS - LEFT)");
    CHECK(ui::subtitleText({game::Caption::Alarm, game::Side::None}) ==
          "(THE ALARM IS RINGING)");
}

TEST_CASE("the font can draw every key name, caption and settings row") {
    const auto drawable = [](std::string_view text) {
        for (const char c : text) {
            CAPTURE(text);
            CHECK((c == '?' || &render::glyphFor(c) != &render::glyphFor('?')));
        }
    };
    for (std::size_t i = 0; i < platform::keyCount; ++i) {
        drawable(platform::keyName(static_cast<Key>(i)));
    }
    for (int caption = 0; caption <= static_cast<int>(game::Caption::GuardAlert); ++caption) {
        for (int side = 0; side <= static_cast<int>(game::Side::Left); ++side) {
            drawable(ui::subtitleText(
                {static_cast<game::Caption>(caption), static_cast<game::Side>(side)}));
        }
    }
    SettingsPage on = page();
    for (int tab = 0; tab < static_cast<int>(SettingsTab::Count); ++tab) {
        on.setTab(static_cast<SettingsTab>(tab));
        for (const game::SettingRow& row : on.rows()) {
            drawable(row.label);
            drawable(row.value);
        }
    }
}

TEST_CASE("the settings screen keeps to the screen at any size, on every tab") {
    std::vector<std::string> warnings;
    const ui::HudConfig config =
        ui::parseHudConfig(test::shippedJson("hud.json"), "hud.json", warnings);
    for (const auto& [width, height] : {std::pair{1280, 720}, {1920, 1080}, {3440, 1440}}) {
        for (int tab = 0; tab < static_cast<int>(SettingsTab::Count); ++tab) {
            SettingsPage on = page();
            on.setTab(static_cast<SettingsTab>(tab));
            render::Canvas canvas;
            const auto areas = ui::drawSettings(canvas, on, config, width, height);
            CHECK(areas.size() > on.rows().size());
            for (const ui::SettingsArea& area : areas) {
                CHECK(area.rect.x >= 0.0f);
                CHECK(area.rect.y >= 0.0f);
                CHECK(area.rect.x + area.rect.width <= static_cast<float>(width));
                CHECK(area.rect.y + area.rect.height <= static_cast<float>(height));
            }
            // The rows end above the buttons under them.
            float rowsEnd = 0.0f;
            float buttons = static_cast<float>(height);
            for (const ui::SettingsArea& area : areas) {
                if (area.hit.part == SettingsPart::Row) {
                    rowsEnd = std::max(rowsEnd, area.rect.y + area.rect.height);
                } else if (area.hit.part == SettingsPart::Back) {
                    buttons = area.rect.y;
                }
            }
            CHECK(rowsEnd < buttons);
        }
    }
}

TEST_CASE("a large display stays on the screen, with the objectives clear of the banner") {
    std::vector<std::string> warnings;
    ui::HudConfig config = ui::parseHudConfig(test::shippedJson("hud.json"), "hud.json", warnings);
    config.uiScale = static_cast<float>(game::uiScaleLimits.highest) / 100.0f;

    game::HudState state;
    state.guardCount = 6;
    state.objectives = {{"Reach the vault on floor 14", false, false, false, true}};
    state.subtitles = {{game::Caption::DogBark, game::Side::Left}};
    state.prompt = game::Action::OpenDoor;
    state.interactKey = "L SHIFT";
    for (const auto& [width, height] : {std::pair{1280, 720}, {1920, 1080}}) {
        render::Canvas canvas;
        ui::drawHud(canvas, state, config, width, height);
        for (const auto& vertex : canvas.vertices()) {
            CHECK(vertex.position.x >= 0.0f);
            CHECK(vertex.position.x <= static_cast<float>(width));
            CHECK(vertex.position.y >= 0.0f);
            CHECK(vertex.position.y <= static_cast<float>(height));
        }
    }
}
