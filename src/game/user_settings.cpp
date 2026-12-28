#include "game/user_settings.h"

#include "core/json_reader.h"
#include "platform/files.h"

#include <format>
#include <system_error>

namespace ns::game {
namespace {

constexpr int settingsVersion = 1;

// Reads the groups of the file. Without a base every field must be there.
class Reader {
public:
    Reader(core::JsonObject& root, const char* group, bool optional)
        : optional_(optional) {
        if (!optional || root.has(group)) {
            object_.emplace(root.object(group));
        }
    }

    void integer(const char* key, int& value, int lowest, int highest) {
        if (wanted(key)) {
            value = object_->integer(key, lowest, highest);
        }
    }
    void integer(const char* key, int& value, const SettingLimits& limits) {
        integer(key, value, limits.lowest, limits.highest);
    }
    void boolean(const char* key, bool& value) {
        if (wanted(key)) {
            value = object_->boolean(key);
        }
    }
    bool wanted(const char* key) const {
        return object_.has_value() && (!optional_ || object_->has(key));
    }
    std::optional<core::JsonObject>& object() { return object_; }
    void finish() {
        if (object_) {
            object_->finish();
        }
    }

private:
    bool optional_;
    std::optional<core::JsonObject> object_;
};

void readKeys(core::JsonObject& keys, UserSettings& settings, const std::string& fileName,
              std::vector<std::string>& warnings, bool optional) {
    for (std::size_t i = 0; i < controlCount; ++i) {
        const std::string id(controlId(static_cast<Control>(i)));
        if (optional && !keys.has(id)) {
            continue;
        }
        const std::vector<std::string> names = keys.strings(id);
        ControlKeys chosen{};
        std::size_t filled = 0;
        for (const std::string& name : names) {
            const auto key = platform::keyFromName(name);
            if (!key || (*key != platform::Key::None && !platform::bindable(*key))) {
                warnings.push_back(std::format("{}: controls.keys.{}: \"{}\" cannot be used",
                                               fileName, id, name));
            } else if (filled < keysPerControl) {
                chosen[filled++] = *key;
            } else {
                warnings.push_back(std::format("{}: controls.keys.{}: only {} keys are used",
                                               fileName, id, keysPerControl));
                break;
            }
        }
        settings.keys[i] = chosen;
    }
    keys.finish();
}

} // namespace

std::string_view controlId(Control control) {
    static constexpr std::array<std::string_view, controlCount> ids{
        "moveForward", "moveBack", "moveLeft", "moveRight", "jump",  "crouch", "run",
        "interact",    "useGadget", "slot1",   "slot2",     "slot3", "slot4"};
    const auto index = static_cast<std::size_t>(control);
    return index < controlCount ? ids[index] : std::string_view{};
}

platform::Key UserSettings::keyFor(Control control) const {
    for (const platform::Key key : keysOf(control)) {
        if (key != platform::Key::None) {
            return key;
        }
    }
    return platform::Key::None;
}

void bindKey(UserSettings& settings, Control control, std::size_t slot, platform::Key key) {
    platform::Key& target = settings.keys[static_cast<std::size_t>(control)][slot];
    if (key != platform::Key::None) {
        for (ControlKeys& keys : settings.keys) {
            for (platform::Key& other : keys) {
                if (other == key && &other != &target) {
                    other = target;
                }
            }
        }
    }
    target = key;
}

UserSettings parseUserSettings(const nlohmann::json& json, const std::string& fileName,
                               std::vector<std::string>& warnings, const UserSettings* base) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != settingsVersion) {
        throw core::ConfigError(std::format("{}: version: expected {}, found {}", fileName,
                                            settingsVersion, version));
    }

    const bool optional = base != nullptr;
    UserSettings settings = optional ? *base : UserSettings{};

    Reader controls(root, "controls", optional);
    controls.integer("mouseSensitivity", settings.mouseSensitivity, sensitivityLimits);
    controls.boolean("invertY", settings.invertY);
    if (controls.wanted("keys")) {
        auto keys = controls.object()->object("keys");
        readKeys(keys, settings, fileName, warnings, optional);
    }
    controls.finish();

    Reader audio(root, "audio", optional);
    audio.integer("master", settings.master, volumeLimits);
    audio.integer("effects", settings.effects, volumeLimits);
    audio.integer("music", settings.music, volumeLimits);
    audio.finish();

    Reader graphics(root, "graphics", optional);
    graphics.boolean("fullscreen", settings.fullscreen);
    graphics.integer("width", settings.width, 640, 7680);
    graphics.integer("height", settings.height, 480, 4320);
    graphics.boolean("vsync", settings.vsync);
    graphics.integer("fieldOfView", settings.fieldOfView, fieldOfViewLimits);
    graphics.boolean("bloom", settings.bloom);
    graphics.finish();

    Reader access(root, "accessibility", optional);
    access.boolean("colourBlind", settings.colourBlind);
    access.integer("uiScale", settings.uiScale, uiScaleLimits);
    access.boolean("subtitles", settings.subtitles);
    access.boolean("reduceMotion", settings.reduceMotion);
    access.boolean("toggleCrouch", settings.toggleCrouch);
    access.boolean("toggleRun", settings.toggleRun);
    access.finish();

    root.finish();
    return settings;
}

nlohmann::json toJson(const UserSettings& settings) {
    nlohmann::json keys = nlohmann::json::object();
    for (std::size_t i = 0; i < controlCount; ++i) {
        nlohmann::json names = nlohmann::json::array();
        for (const platform::Key key : settings.keys[i]) {
            names.push_back(platform::keyName(key)); // "" keeps an empty place in its place
        }
        keys[std::string(controlId(static_cast<Control>(i)))] = std::move(names);
    }
    return {{"version", settingsVersion},
            {"controls",
             {{"mouseSensitivity", settings.mouseSensitivity},
              {"invertY", settings.invertY},
              {"keys", std::move(keys)}}},
            {"audio",
             {{"master", settings.master},
              {"effects", settings.effects},
              {"music", settings.music}}},
            {"graphics",
             {{"fullscreen", settings.fullscreen},
              {"width", settings.width},
              {"height", settings.height},
              {"vsync", settings.vsync},
              {"fieldOfView", settings.fieldOfView},
              {"bloom", settings.bloom}}},
            {"accessibility",
             {{"colourBlind", settings.colourBlind},
              {"uiScale", settings.uiScale},
              {"subtitles", settings.subtitles},
              {"reduceMotion", settings.reduceMotion},
              {"toggleCrouch", settings.toggleCrouch},
              {"toggleRun", settings.toggleRun}}}};
}

UserSettings loadUserSettings(const std::filesystem::path& path, const UserSettings& defaults,
                              core::Logger& log) {
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) {
        return defaults;
    }
    try {
        std::vector<std::string> warnings;
        const UserSettings settings = parseUserSettings(core::loadJsonFile(path),
                                                        path.generic_string(), warnings, &defaults);
        for (const std::string& warning : warnings) {
            log.warn("{}", warning);
        }
        return settings;
    } catch (const core::ConfigError& e) {
        // Set it aside rather than write over it.
        std::filesystem::path aside = path;
        aside.replace_extension(".broken.json");
        std::filesystem::rename(path, aside, ec);
        log.error("{}. The settings were moved to {}", e.what(), aside.generic_string());
        return defaults;
    }
}

void saveUserSettings(const std::filesystem::path& path, const UserSettings& settings,
                      core::Logger& log) {
    if (path.empty()) {
        return;
    }
    if (platform::replaceTextFile(path, toJson(settings).dump(2) + "\n")) {
        log.info("Saved settings to {}", path.generic_string());
    } else {
        log.error("Could not save settings to {}", path.generic_string());
    }
}

void StanceLatches::press(const UserSettings& settings, bool crouchPressed, bool runPressed) {
    if (crouchPressed) {
        crouch = settings.toggleCrouch && !crouch;
        run = false;
    }
    if (runPressed) {
        crouch = false;
        run = settings.toggleRun && !run;
    }
}

} // namespace ns::game
