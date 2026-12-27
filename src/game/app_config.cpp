#include "game/app_config.h"

#include "core/json_reader.h"

#include <format>

namespace ns::game {
namespace {

glm::vec3 toVec3(const std::array<float, 3>& v) {
    return {v[0], v[1], v[2]};
}

float readFloat(core::JsonObject& object, const char* key, double min, double max) {
    return static_cast<float>(object.number(key, min, max));
}

} // namespace

AppConfig parseAppConfig(const nlohmann::json& json, const std::string& fileName,
                         std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 1) {
        throw core::ConfigError(
            std::format("{}: version: expected 1, found {}", fileName, version));
    }

    AppConfig config;

    auto window = root.object("window");
    config.window.width = window.integer("width", 320, 7680);
    config.window.height = window.integer("height", 240, 4320);
    config.window.title = window.string("title");
    config.window.vsync = window.boolean("vsync");
    window.finish();

    auto scene = root.object("testScene");
    TestSceneConfig& out = config.testScene;
    out.background = toVec3(scene.vec3("background", 0.0, 1.0));
    out.textureSeed = static_cast<std::uint64_t>(scene.integer("textureSeed", 0, 1000000000));

    auto camera = scene.object("camera");
    out.cameraPosition = toVec3(camera.vec3("position", -1000.0, 1000.0));
    out.cameraTarget = toVec3(camera.vec3("target", -1000.0, 1000.0));
    out.fovDegrees = readFloat(camera, "fovDegrees", 10.0, 150.0);
    camera.finish();

    auto cube = scene.object("cube");
    out.spinDegreesPerSecond = readFloat(cube, "spinDegreesPerSecond", -720.0, 720.0);
    cube.finish();

    auto light = scene.object("light");
    out.lightPosition = toVec3(light.vec3("position", -1000.0, 1000.0));
    out.lightColor = toVec3(light.vec3("color", 0.0, 1.0));
    out.lightIntensity = readFloat(light, "intensity", 0.0, 100.0);
    out.ambient = readFloat(light, "ambient", 0.0, 1.0);
    light.finish();

    auto material = scene.object("material");
    out.specular = readFloat(material, "specular", 0.0, 1.0);
    out.shininess = readFloat(material, "shininess", 1.0, 1000.0);
    material.finish();

    scene.finish();
    root.finish();
    return config;
}

} // namespace ns::game
