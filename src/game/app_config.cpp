#include "game/app_config.h"

#include "core/json_reader.h"

#include <format>

namespace ns::game {
namespace {

float readFloat(core::JsonObject& object, const char* key, double min, double max) {
    return static_cast<float>(object.number(key, min, max));
}

// bumped is false for the guards, whose surfaces are flat.
render::SurfaceSettings readSurface(core::JsonObject& surfaces, const char* name, bool bumped) {
    auto object = surfaces.object(name);
    render::SurfaceSettings surface;
    surface.roughness = readFloat(object, "roughness", 0.05, 1.0);
    surface.metallic = readFloat(object, "metallic", 0.0, 1.0);
    surface.clearCoat = readFloat(object, "clearCoat", 0.0, 1.0);
    if (bumped) {
        surface.bump = readFloat(object, "bump", 0.0, 4.0);
    }
    object.finish();
    return surface;
}

} // namespace

AppConfig parseAppConfig(const nlohmann::json& json, const std::string& fileName,
                         std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 8) {
        throw core::ConfigError(
            std::format("{}: version: expected 8, found {}", fileName, version));
    }

    AppConfig config;
    config.campaign = root.string("campaign");

    auto window = root.object("window");
    config.window.width = window.integer("width", 320, 7680);
    config.window.height = window.integer("height", 240, 4320);
    config.window.title = window.string("title");
    config.window.vsync = window.boolean("vsync");
    window.finish();

    auto camera = root.object("camera");
    config.camera.fovDegrees = readFloat(camera, "fovDegrees", 10.0, 150.0);
    config.camera.mouseDegreesPerCount = readFloat(camera, "mouseDegreesPerCount", 0.001, 5.0);
    config.camera.invertY = camera.boolean("invertY");
    config.camera.pitchLimitDegrees = readFloat(camera, "pitchLimitDegrees", 0.0, 89.9);
    config.camera.flySpeed = readFloat(camera, "flySpeed", 0.1, 100.0);
    config.camera.flyFastMultiplier = readFloat(camera, "flyFastMultiplier", 1.0, 20.0);
    camera.finish();

    auto renderer = root.object("render");
    const auto background = renderer.vec3("background", 0.0, 1.0);
    config.render.background = {background[0], background[1], background[2]};
    config.render.toneKnee = readFloat(renderer, "toneKnee", 0.5, 0.95);
    config.render.emissiveStrength = readFloat(renderer, "emissiveStrength", 0.0, 20.0);
    auto bloom = renderer.object("bloom");
    config.render.bloom.strength = readFloat(bloom, "strength", 0.0, 4.0);
    config.render.bloom.threshold = readFloat(bloom, "threshold", 0.5, 10.0);
    config.render.bloom.softKnee = readFloat(bloom, "softKnee", 0.0, 1.0);
    config.render.bloom.levels = bloom.integer("levels", 1, 8);
    bloom.finish();
    auto grade = renderer.object("grade");
    config.render.grade = world::readColorGrade(grade);
    config.render.textureSeed =
        static_cast<std::uint64_t>(renderer.integer("textureSeed", 0, 1000000000));

    auto tiles = renderer.object("metresPerTile");
    const char* names[world::materialCount] = {"concrete", "carpet", "metal",
                                               "glass",    "grass",  "gravel",
                                               "polished"};
    for (std::size_t i = 0; i < world::materialCount; ++i) {
        config.render.metresPerTile[i] = readFloat(tiles, names[i], 0.1, 100.0);
    }
    tiles.finish();

    config.render.minRoughness = readFloat(renderer, "minRoughness", 0.05, 1.0);
    config.render.clearCoatRoughness = readFloat(renderer, "clearCoatRoughness", 0.1, 1.0);
    config.render.highlightLimit = readFloat(renderer, "highlightLimit", 0.05, 10.0);
    auto surfaces = renderer.object("surfaces");
    for (std::size_t i = 0; i < world::materialCount; ++i) {
        config.render.surfaces[i] = readSurface(surfaces, names[i], true);
    }
    config.render.cloth = readSurface(surfaces, "cloth", false);
    config.render.armor = readSurface(surfaces, "armor", false);
    surfaces.finish();

    auto shadows = renderer.object("shadows");
    config.render.shadows.spotMapSize = shadows.integer("spotMapSize", 64, 4096);
    config.render.shadows.pointMapSize = shadows.integer("pointMapSize", 64, 2048);
    config.render.shadows.depthBias = readFloat(shadows, "depthBias", 0.0, 0.5);
    config.render.shadows.normalOffsetTexels =
        readFloat(shadows, "normalOffsetTexels", 0.0, 10.0);
    config.render.shadows.pcfRadiusTexels = readFloat(shadows, "pcfRadiusTexels", 0.0, 5.0);
    shadows.finish();
    renderer.finish();

    auto flicker = root.object("flicker");
    config.flicker.minSeconds = readFloat(flicker, "minSeconds", 0.01, 5.0);
    config.flicker.maxSeconds = readFloat(flicker, "maxSeconds", 0.01, 5.0);
    flicker.finish();

    auto lighting = root.object("lighting");
    config.lighting.falloffPerSquareMetre =
        readFloat(lighting, "falloffPerSquareMetre", 0.0, 10.0);
    config.lighting.coneInnerFraction = readFloat(lighting, "coneInnerFraction", 0.0, 0.99);
    lighting.finish();

    root.finish();
    return config;
}

} // namespace ns::game
