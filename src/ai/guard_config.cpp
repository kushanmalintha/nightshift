#include "ai/guard_config.h"

#include "core/json_reader.h"

#include <cmath>
#include <format>
#include <set>

namespace ns::ai {
namespace {

float readFloat(core::JsonObject& object, const char* key, double min, double max) {
    return static_cast<float>(object.number(key, min, max));
}

GuardType readType(core::JsonObject& item) {
    GuardType type;
    type.walkSpeed = readFloat(item, "walkSpeed", 0.1, 20.0);
    type.searchSpeed = readFloat(item, "searchSpeed", 0.1, 20.0);
    type.chaseSpeed = readFloat(item, "chaseSpeed", 0.1, 20.0);
    type.turnDegreesPerSecond = readFloat(item, "turnDegreesPerSecond", 10.0, 3600.0);
    type.walkWithinDegrees = readFloat(item, "walkWithinDegrees", 1.0, 180.0);
    type.doorReach = readFloat(item, "doorReach", 0.1, 5.0);
    type.retrySeconds = readFloat(item, "retrySeconds", 0.1, 60.0);

    auto body = item.object("body");
    type.radius = readFloat(body, "radius", 0.1, 1.0);
    type.height = readFloat(body, "height", 0.5, 3.0);
    type.stepHeight = readFloat(body, "stepHeight", 0.0, 1.0);
    type.shadowWidth = readFloat(body, "shadowWidth", 0.0, 2.0);
    body.finish();

    auto vision = item.object("vision");
    VisionSettings& sight = type.vision;
    sight.range = readFloat(vision, "range", 0.1, 1000.0);
    sight.fovDegrees = readFloat(vision, "fovDegrees", 10.0, 360.0);
    sight.closeAwareness = readFloat(vision, "closeAwareness", 0.0, 100.0);
    sight.closeFovDegrees = readFloat(vision, "closeFovDegrees", 0.0, 360.0);
    sight.detectSecondsAtFullLight5m =
        readFloat(vision, "detectSecondsAtFullLight5m", 0.05, 60.0);
    sight.unseenBelow = readFloat(vision, "unseenBelow", 0.0, 99.0);
    sight.movingFactor = readFloat(vision, "movingFactor", 0.0, 10.0);
    sight.forgetSeconds = readFloat(vision, "forgetSeconds", 0.05, 600.0);
    sight.noticeAt = readFloat(vision, "noticeAt", 0.0, 1.0);
    sight.eyeHeight = readFloat(vision, "eyeHeight", 0.2, 3.0);
    if (vision.has("ignoresShadow")) {
        sight.ignoresShadow = vision.boolean("ignoresShadow");
    }
    vision.finish();

    auto hearing = item.object("hearing");
    type.hearingSensitivity = readFloat(hearing, "sensitivity", 0.0, 10.0);
    hearing.finish();

    auto timers = item.object("timers");
    type.timers.suspiciousSeconds = readFloat(timers, "suspiciousSeconds", 0.1, 600.0);
    type.timers.searchSeconds = readFloat(timers, "searchSeconds", 0.1, 600.0);
    type.timers.loseSightSeconds = readFloat(timers, "alertLoseSightSeconds", 0.1, 600.0);
    type.timers.returnToCalmSeconds = readFloat(timers, "returnToCalmSeconds", 0.0, 600.0);
    timers.finish();

    auto alert = item.object("alert");
    type.timers.confirmAt = readFloat(alert, "confirmAt", 0.0, 1.0);
    type.timers.confirmHearingSeconds = readFloat(alert, "confirmHearingSeconds", 0.0, 60.0);
    type.callRadius = readFloat(alert, "callRadius", 0.0, 1000.0);
    type.callRepeatSeconds = readFloat(alert, "callRepeatSeconds", 0.05, 60.0);
    type.repathSeconds = readFloat(alert, "repathSeconds", 0.0, 10.0);
    alert.finish();

    auto search = item.object("search");
    type.search.radius = readFloat(search, "radius", 1.0, 100.0);
    type.search.nearest = readFloat(search, "nearest", 0.0, 100.0);
    type.search.lookSeconds = readFloat(search, "lookSeconds", 0.1, 60.0);
    type.search.lookDegrees = readFloat(search, "lookDegrees", 0.0, 180.0);
    search.finish();

    type.melee.damage = readFloat(item, "meleeDamage", 0.0, 1000.0);
    auto melee = item.object("melee");
    type.melee.reach = readFloat(melee, "reach", 0.1, 5.0);
    type.melee.standDistance = readFloat(melee, "standDistance", 0.1, 5.0);
    type.melee.arcDegrees = readFloat(melee, "arcDegrees", 1.0, 360.0);
    type.melee.windupSeconds = readFloat(melee, "windupSeconds", 0.0, 10.0);
    type.melee.repeatSeconds = readFloat(melee, "repeatSeconds", 0.1, 60.0);
    melee.finish();

    auto walk = item.object("walkAnimation");
    type.animation.strideMetres = readFloat(walk, "strideMetres", 0.2, 10.0);
    type.animation.legSwingDegrees = readFloat(walk, "legSwingDegrees", 0.0, 80.0);
    type.animation.armSwingDegrees = readFloat(walk, "armSwingDegrees", 0.0, 80.0);
    type.animation.blendSeconds = readFloat(walk, "blendSeconds", 0.01, 2.0);
    type.animation.strikeSeconds = readFloat(walk, "strikeSeconds", 0.05, 2.0);
    type.animation.strikeArmDegrees = readFloat(walk, "strikeArmDegrees", 0.0, 180.0);
    walk.finish();

    if (item.has("dog")) {
        type.dog = item.boolean("dog");
    }
    if (item.has("dartsToSleep")) {
        type.dartsToSleep = item.integer("dartsToSleep", 1, 10);
    }
    if (item.has("takedown")) {
        type.takedown = item.boolean("takedown");
    }
    if (type.dog) {
        // Inherited from the guard it is built on, and of no use to a dog.
        item.ignore({"flashlight", "radioIntervalSeconds"});
    } else {
        auto light = item.object("flashlight");
        FlashlightSettings& flashlight = type.flashlight;
        const auto color = light.vec3("color", 0.0, 1.0);
        flashlight.color = {color[0], color[1], color[2]};
        flashlight.intensity = readFloat(light, "intensity", 0.0, 100.0);
        flashlight.range = readFloat(light, "range", 0.1, 1000.0);
        flashlight.coneDegrees = readFloat(light, "coneDegrees", 1.0, 150.0);
        flashlight.pitchDownDegrees = readFloat(light, "pitchDownDegrees", -89.0, 89.0);
        auto offset = light.object("offset");
        flashlight.up = readFloat(offset, "up", 0.0, 3.0);
        flashlight.forward = readFloat(offset, "forward", -1.0, 1.0);
        flashlight.right = readFloat(offset, "right", -1.0, 1.0);
        offset.finish();
        light.finish();
        if (item.has("radioIntervalSeconds")) {
            type.radioIntervalSeconds = readFloat(item, "radioIntervalSeconds", 1.0, 3600.0);
        }
    }
    // Part of the format, used by later milestones.
    item.ignore({"health"});
    item.finish();
    return type;
}

CameraType readCameraType(core::JsonObject& item) {
    CameraType type;
    auto vision = item.object("vision");
    VisionSettings& sight = type.vision;
    sight.range = readFloat(vision, "range", 0.1, 1000.0);
    sight.fovDegrees = readFloat(vision, "fovDegrees", 10.0, 360.0);
    sight.detectSecondsAtFullLight5m =
        readFloat(vision, "detectSecondsAtFullLight5m", 0.05, 60.0);
    sight.unseenBelow = readFloat(vision, "unseenBelow", 0.0, 99.0);
    sight.movingFactor = readFloat(vision, "movingFactor", 0.0, 10.0);
    sight.forgetSeconds = readFloat(vision, "forgetSeconds", 0.05, 600.0);
    sight.noticeAt = readFloat(vision, "noticeAt", 0.0, 1.0);
    vision.finish();
    type.sweepDegrees = readFloat(item, "sweepDegrees", 0.0, 360.0);
    type.sweepSeconds = readFloat(item, "sweepSeconds", 0.1, 600.0);
    type.turnDegreesPerSecond = readFloat(item, "turnDegreesPerSecond", 1.0, 3600.0);
    type.holdSeconds = readFloat(item, "holdSeconds", 0.1, 600.0);
    type.callRadius = readFloat(item, "callRadius", 0.0, 1000.0);
    type.callRepeatSeconds = readFloat(item, "callRepeatSeconds", 0.05, 60.0);
    item.finish();
    return type;
}

// The fields of a type, laid over those of the type it inherits from.
nlohmann::json inherited(const nlohmann::json& types, const std::string& name,
                         const std::string& fileName, std::set<std::string>& chain) {
    nlohmann::json own = types.at(name);
    if (!own.contains("inherits")) {
        return own;
    }
    const auto fail = [&](const char* problem) {
        throw core::ConfigError(
            std::format("{}: types.{}.inherits: {}", fileName, name, problem));
    };
    if (!own["inherits"].is_string()) {
        fail("expected the name of a type");
    }
    const std::string base = own["inherits"].get<std::string>();
    if (base == "camera" || !types.contains(base) || !types.at(base).is_object()) {
        fail("no guard type of that name");
    }
    if (!chain.insert(name).second || chain.contains(base)) {
        fail("goes round in a circle");
    }
    nlohmann::json merged = inherited(types, base, fileName, chain);
    own.erase("inherits");
    merged.merge_patch(own);
    return merged;
}

} // namespace

GuardSettings parseGuardSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 9) {
        throw core::ConfigError(
            std::format("{}: version: expected 9, found {}", fileName, version));
    }

    GuardSettings settings;
    auto navigation = root.object("navigation");
    settings.cellSize = readFloat(navigation, "cellSize", 0.1, 2.0);
    settings.avoidance.aheadMetres = readFloat(navigation, "avoidAheadMetres", 0.0, 10.0);
    settings.avoidance.sidestepSpeed = readFloat(navigation, "sidestepSpeed", 0.0, 10.0);
    settings.avoidance.clearance = readFloat(navigation, "clearance", 0.0, 1.0);
    navigation.finish();

    auto types = root.object("types");
    for (const std::string& name : types.keys()) {
        auto item = types.object(name);
        if (name == "camera") {
            settings.camera = readCameraType(item);
            continue;
        }
        std::set<std::string> chain;
        const nlohmann::json whole = inherited(json.at("types"), name, fileName, chain);
        core::JsonObject merged(whole, fileName, "types." + name, warnings);
        const GuardType type = readType(merged);
        // A flashlight held outside the body could end up inside a wall.
        if (std::hypot(type.flashlight.forward, type.flashlight.right) > type.radius) {
            throw core::ConfigError(std::format(
                "{}: types.{}.flashlight.offset: forward and right must stay within body.radius",
                fileName, name));
        }
        settings.types.emplace(name, type);
    }
    types.finish();

    auto alarm = root.object("alarm");
    settings.alarm.lockdownAfterSeconds = readFloat(alarm, "lockdownAfterSeconds", 1.0, 3600.0);
    settings.alarm.extraGuardsOnLockdown = alarm.integer("extraGuardsOnLockdown", 0, 16);
    settings.alarm.failWhenSeenBy = alarm.integer("failWhenSeenBy", 1, 16);
    alarm.finish();
    auto sensors = root.object("sensors");
    settings.sensors.holdSeconds = readFloat(sensors, "holdSeconds", 0.5, 600.0);
    settings.sensors.callRadius = readFloat(sensors, "callRadius", 0.0, 500.0);
    settings.sensors.callRepeatSeconds = readFloat(sensors, "callRepeatSeconds", 0.1, 60.0);
    settings.sensors.tripSpeed = readFloat(sensors, "tripSpeed", 0.1, 100.0);
    sensors.finish();
    auto radio = root.object("radio");
    settings.radio.responders = radio.integer("responders", 0, 16);
    radio.finish();
    root.finish();
    return settings;
}

} // namespace ns::ai
