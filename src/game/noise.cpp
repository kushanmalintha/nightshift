#include "game/noise.h"

#include "core/json_reader.h"

#include <format>

namespace ns::game {

NoiseSettings parseNoiseSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 6) {
        throw core::ConfigError(
            std::format("{}: version: expected 6, found {}", fileName, version));
    }

    const auto read = [](core::JsonObject& object, const char* key, double min, double max) {
        return static_cast<float>(object.number(key, min, max));
    };
    NoiseSettings settings;

    auto radius = root.object("radius");
    settings.crouchWalk = read(radius, "crouchWalk", 0.0, 100.0);
    settings.walk = read(radius, "walk", 0.0, 100.0);
    settings.run = read(radius, "run", 0.0, 100.0);
    settings.land = read(radius, "land", 0.0, 100.0);
    settings.coin = read(radius, "coin", 0.0, 100.0);
    settings.dart = read(radius, "dart", 0.0, 100.0);
    settings.lockpick = read(radius, "lockpick", 0.0, 100.0);
    settings.lift = read(radius, "lift", 0.0, 100.0);
    settings.smoke = read(radius, "smokeBomb", 0.0, 100.0);
    settings.grapple = read(radius, "grapple", 0.0, 100.0);
    settings.gas = read(radius, "sleepGrenade", 0.0, 100.0);
    radius.finish();

    auto surfaces = root.object("surfaceMultiplier");
    const char* names[world::materialCount] = {"concrete", "carpet", "metal",
                                               "glass",    "grass",  "gravel",
                                               "polished"};
    for (std::size_t i = 0; i < world::materialCount; ++i) {
        settings.surfaceMultiplier[i] = read(surfaces, names[i], 0.0, 10.0);
    }
    surfaces.finish();

    settings.sound.closedDoorMultiplier = read(root, "closedDoorMultiplier", 0.0, 1.0);
    settings.sound.wallMultiplierPerMetre = read(root, "wallMultiplierPerMetre", 0.0, 1.0);
    root.finish();
    return settings;
}

float movementNoise(const NoiseSettings& settings, const Movement& movement,
                    std::optional<world::Material> surface) {
    float radius = 0.0f;
    if (movement.landed) {
        radius = settings.land;
    } else if (movement.moving && movement.onGround) {
        radius = movement.crouched  ? settings.crouchWalk
                 : movement.running ? settings.run
                                    : settings.walk;
    }
    if (surface) {
        radius *= settings.surfaceMultiplier[static_cast<std::size_t>(*surface)];
    }
    return radius;
}

std::optional<world::NoiseEvent> movementEvent(const Movement& movement, float radius,
                                               const glm::vec3& feet) {
    if (radius <= 0.0f) {
        return std::nullopt;
    }
    const world::NoiseSource source = movement.landed     ? world::NoiseSource::Landing
                                      : movement.crouched ? world::NoiseSource::CrouchWalk
                                      : movement.running  ? world::NoiseSource::Run
                                                          : world::NoiseSource::Walk;
    return world::NoiseEvent{feet, radius, source};
}

} // namespace ns::game
