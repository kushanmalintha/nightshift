#include "ai/guard_config.h"

#include "core/json_reader.h"

#include <cmath>
#include <format>

namespace ns::ai {
namespace {

float readFloat(core::JsonObject& object, const char* key, double min, double max) {
    return static_cast<float>(object.number(key, min, max));
}

GuardType readType(core::JsonObject& item) {
    GuardType type;
    type.walkSpeed = readFloat(item, "walkSpeed", 0.1, 20.0);
    type.turnDegreesPerSecond = readFloat(item, "turnDegreesPerSecond", 10.0, 3600.0);
    type.walkWithinDegrees = readFloat(item, "walkWithinDegrees", 1.0, 180.0);
    type.doorReach = readFloat(item, "doorReach", 0.1, 5.0);
    type.retrySeconds = readFloat(item, "retrySeconds", 0.1, 60.0);

    auto body = item.object("body");
    type.radius = readFloat(body, "radius", 0.1, 1.0);
    type.height = readFloat(body, "height", 0.5, 3.0);
    type.stepHeight = readFloat(body, "stepHeight", 0.0, 1.0);
    body.finish();

    auto walk = item.object("walkAnimation");
    type.animation.strideMetres = readFloat(walk, "strideMetres", 0.2, 10.0);
    type.animation.legSwingDegrees = readFloat(walk, "legSwingDegrees", 0.0, 80.0);
    type.animation.armSwingDegrees = readFloat(walk, "armSwingDegrees", 0.0, 80.0);
    type.animation.blendSeconds = readFloat(walk, "blendSeconds", 0.01, 2.0);
    walk.finish();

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

    // Part of the format, used by later milestones.
    item.ignore({"health", "searchSpeed", "chaseSpeed", "vision", "hearing", "timers",
                 "meleeDamage"});
    item.finish();
    return type;
}

} // namespace

GuardSettings parseGuardSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 1) {
        throw core::ConfigError(
            std::format("{}: version: expected 1, found {}", fileName, version));
    }

    GuardSettings settings;
    auto navigation = root.object("navigation");
    settings.cellSize = readFloat(navigation, "cellSize", 0.1, 2.0);
    navigation.finish();

    auto types = root.object("types");
    for (const std::string& name : types.keys()) {
        auto item = types.object(name);
        const GuardType type = readType(item);
        // A flashlight held outside the body could end up inside a wall.
        if (std::hypot(type.flashlight.forward, type.flashlight.right) > type.radius) {
            throw core::ConfigError(std::format(
                "{}: types.{}.flashlight.offset: forward and right must stay within body.radius",
                fileName, name));
        }
        settings.types.emplace(name, type);
    }
    types.finish();
    root.ignore({"alarm"});
    root.finish();
    return settings;
}

} // namespace ns::ai
