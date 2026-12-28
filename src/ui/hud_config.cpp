#include "ui/hud_config.h"

#include "core/json_reader.h"

#include <charconv>
#include <cmath>
#include <format>

namespace ns::ui {
namespace {

// "#RRGGBB"
glm::vec4 readColour(core::JsonObject& object, const std::string& group, const char* key,
                     const std::string& fileName) {
    const std::string text = object.string(key);
    unsigned value = 0;
    if (text.size() == 7 && text[0] == '#') {
        const auto [end, error] = std::from_chars(text.data() + 1, text.data() + 7, value, 16);
        if (error == std::errc() && end == text.data() + 7) {
            return {static_cast<float>(value >> 16 & 255u) / 255.0f,
                    static_cast<float>(value >> 8 & 255u) / 255.0f,
                    static_cast<float>(value & 255u) / 255.0f, 1.0f};
        }
    }
    throw core::ConfigError(std::format("{}: {}.{}: expected a colour such as \"#8FD3FF\"",
                                        fileName, group, key));
}

HudConfig::Palette readPalette(core::JsonObject& root, const std::string& group,
                               const std::string& fileName) {
    auto colours = root.object(group);
    HudConfig::Palette palette;
    palette.accent = readColour(colours, group, "accent", fileName);
    palette.warning = readColour(colours, group, "warning", fileName);
    palette.danger = readColour(colours, group, "danger", fileName);
    palette.success = readColour(colours, group, "success", fileName);
    colours.finish();
    return palette;
}

} // namespace

HudConfig parseHudConfig(const nlohmann::json& json, const std::string& fileName,
                         std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 5) {
        throw core::ConfigError(
            std::format("{}: version: expected 5, found {}", fileName, version));
    }

    const auto read = [](core::JsonObject& object, const char* key, double min, double max) {
        return static_cast<float>(object.number(key, min, max));
    };
    HudConfig config;

    auto visibility = root.object("visibility");
    config.dimFrom = read(visibility, "dimFrom", 1.0, 100.0);
    config.litFrom = read(visibility, "litFrom", 1.0, 100.0);
    config.timings.smoothingSeconds = read(visibility, "smoothingSeconds", 0.01, 2.0);
    visibility.finish();

    auto noise = root.object("noise");
    const std::vector<float> bars = noise.numbers("barMetres", 0.0, 100.0);
    if (bars.size() != config.noiseBarMetres.size()) {
        throw core::ConfigError(
            std::format("{}: noise.barMetres: expected 4 distances", fileName));
    }
    std::copy(bars.begin(), bars.end(), config.noiseBarMetres.begin());
    config.timings.noiseHoldSeconds = read(noise, "holdSeconds", 0.0, 5.0);
    noise.finish();

    auto awareness = root.object("awareness");
    config.markers.rangeMetres = read(awareness, "rangeMetres", 1.0, 1000.0);
    config.markers.aboveHeadMetres = read(awareness, "aboveHeadMetres", 0.0, 3.0);
    config.ringRadius = read(awareness, "ringRadius", 4.0, 200.0);
    config.ringWidth = read(awareness, "ringWidth", 1.0, 100.0);
    awareness.finish();

    auto status = root.object("status");
    config.pulseSeconds = read(status, "pulseSeconds", 0.1, 10.0);
    status.finish();

    auto damage = root.object("damage");
    config.timings.damageFadeSeconds = read(damage, "fadeSeconds", 0.05, 30.0);
    config.timings.damageFullAt = read(damage, "fullAtDamage", 1.0, 1000.0);
    config.damageOpacity = read(damage, "opacity", 0.0, 1.0);
    config.damageEdgeShare = read(damage, "edgeShare", 0.01, 0.5);
    damage.finish();
    config.timings.messageSeconds = read(root, "messageSeconds", 0.1, 30.0);

    auto minimap = root.object("minimap");
    config.map.rememberSeconds = read(minimap, "rememberSeconds", 0.0, 60.0);
    config.map.hearMetres = read(minimap, "hearMetres", 0.0, 100.0);
    config.map.seeMetres = read(minimap, "seeMetres", 0.0, 200.0);
    config.map.seeHalfDegrees = read(minimap, "seeHalfDegrees", 1.0, 180.0);
    config.map.coneMetres = read(minimap, "coneMetres", 0.5, 30.0);
    minimap.finish();

    auto edge = root.object("edgeMarker");
    config.edgeRangeMetres = read(edge, "rangeMetres", 1.0, 100.0);
    edge.finish();

    auto objectives = root.object("objectives");
    config.objectiveDimSeconds = read(objectives, "dimAfterSeconds", 0.0, 60.0);
    config.objectiveFlashSeconds = read(objectives, "flashSeconds", 0.0, 60.0);
    objectives.finish();

    const HudConfig::Palette colours = readPalette(root, "colours", fileName);
    config.accent = colours.accent;
    config.warning = colours.warning;
    config.danger = colours.danger;
    config.success = colours.success;
    config.colourBlind = readPalette(root, "colourBlindColours", fileName);

    root.finish();
    return config;
}

Band bandFor(float visibility, const HudConfig& config) {
    const float shown = std::round(visibility);
    if (shown >= config.litFrom) {
        return Band::Lit;
    }
    return shown >= config.dimFrom ? Band::Dim : Band::InShadow;
}

std::string_view bandName(Band band) {
    switch (band) {
    case Band::Lit: return "LIT";
    case Band::Dim: return "DIM";
    case Band::InShadow: break;
    }
    return "IN SHADOW";
}

int noiseBars(float metres, const HudConfig& config) {
    int bars = 1;
    for (const float limit : config.noiseBarMetres) {
        bars += metres > limit ? 1 : 0;
    }
    return bars;
}

std::string_view noiseName(int bars) {
    if (bars >= 4) {
        return "HIGH";
    }
    return bars == 3 ? "MEDIUM" : "LOW";
}

std::string_view statusName(game::SecurityStatus status) {
    switch (status) {
    case game::SecurityStatus::Suspected: return "SUSPECTED";
    case game::SecurityStatus::Hunted: return "HUNTED";
    case game::SecurityStatus::Spotted: return "SPOTTED";
    case game::SecurityStatus::Lockdown: return "LOCKDOWN";
    case game::SecurityStatus::Undetected: break;
    }
    return "UNDETECTED";
}

std::string_view failureReason(game::Failure failure) {
    switch (failure) {
    case game::Failure::Health: return "YOU WERE TAKEN DOWN";
    case game::Failure::Seen: return "TOO MANY GUARDS SAW YOU";
    case game::Failure::None: break;
    }
    return "";
}

std::string_view actionName(game::Action action) {
    switch (action) {
    case game::Action::SwitchOn: return "LIGHTS ON";
    case game::Action::SwitchOff: return "LIGHTS OFF";
    case game::Action::ThrowBreaker: return "THROW BREAKER";
    case game::Action::OpenDoor: return "OPEN DOOR";
    case game::Action::CloseDoor: return "CLOSE DOOR";
    case game::Action::LockedDoor: return "LOCKED";
    case game::Action::TooStrong: return "TOO STRONG TO TAKE DOWN";
    case game::Action::Watched: return "CAN'T HIDE WHILE SEEN";
    case game::Action::PickLock: return "HOLD TO PICK LOCK";
    case game::Action::PickSealedLock: return "HOLD TO PICK SEALED LOCK";
    case game::Action::HackTerminal: return "HOLD TO HACK TERMINAL";
    case game::Action::TakeDown: return "TAKE DOWN";
    case game::Action::CarryBody: return "PICK UP BODY";
    case game::Action::HideBody: return "HIDE BODY";
    case game::Action::DropBody: return "DROP BODY";
    case game::Action::TakeItem: return "TAKE";
    case game::Action::UseKeycard: return "USE KEYCARD";
    case game::Action::RideLift: return "LIFT TO";
    case game::Action::LiftStopped: return "LIFT STOPPED";
    case game::Action::HideSelf: return "HIDE";
    case game::Action::LeaveLocker: return "LEAVE LOCKER";
    case game::Action::None: break;
    }
    return "";
}

std::string gadgetHint(game::Gadget gadget, std::string_view interactKey) {
    switch (gadget) {
    case game::Gadget::Baton: return "STUN BATON: TAKE DOWN FROM BEHIND";
    case game::Gadget::DartPistol: return "DART PISTOL: PUTS A GUARD TO SLEEP";
    case game::Gadget::Coin: return "COIN: THROW TO DISTRACT";
    case game::Gadget::Lockpick:
        return std::format("LOCKPICK: HOLD {} AT A LOCKED DOOR", interactKey);
    case game::Gadget::Grapple: return "GRAPPLING HOOK: AIM AT A RING";
    case game::Gadget::SmokeBomb: return "SMOKE BOMB: BLOCKS SIGHT AND LIGHT";
    case game::Gadget::Jammer: return "JAMMER: CAMERAS AND SENSORS OFF";
    case game::Gadget::SleepGrenade: return "SLEEP GRENADE: ALL NEAR IT SLEEP";
    case game::Gadget::Count: break;
    }
    return "";
}

std::string subtitleText(const game::Subtitle& subtitle) {
    std::string_view words;
    switch (subtitle.caption) {
    case game::Caption::Alarm: words = "THE ALARM IS RINGING"; break;
    case game::Caption::RadioCheck: words = "A RADIO CHECK-IN"; break;
    case game::Caption::RadioMissing: words = "THE RADIO CALLS A MISSING GUARD"; break;
    case game::Caption::SensorTrip: words = "A SENSOR BEEPS"; break;
    case game::Caption::DogBark: words = "A DOG BARKS"; break;
    case game::Caption::DogGrowl: words = "A DOG GROWLS"; break;
    case game::Caption::GuardNotice: words = "A GUARD WONDERS"; break;
    case game::Caption::GuardAlert: words = "A GUARD SHOUTS"; break;
    }
    std::string_view side;
    switch (subtitle.side) {
    case game::Side::None: break;
    case game::Side::Ahead: side = " - AHEAD"; break;
    case game::Side::Right: side = " - RIGHT"; break;
    case game::Side::Behind: side = " - BEHIND"; break;
    case game::Side::Left: side = " - LEFT"; break;
    }
    return std::format("({}{})", words, side);
}

std::string_view stanceName(game::Stance stance) {
    switch (stance) {
    case game::Stance::Crouching: return "CROUCHING";
    case game::Stance::Running: return "RUNNING";
    case game::Stance::Standing: break;
    }
    return "STANDING";
}

} // namespace ns::ui
