#include "game/gadget_config.h"

#include "core/json_reader.h"

#include <algorithm>
#include <format>

namespace ns::game {

GadgetSettings parseGadgetSettings(const nlohmann::json& json, const std::string& fileName,
                                   std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 3) {
        throw core::ConfigError(
            std::format("{}: version: expected 3, found {}", fileName, version));
    }
    const auto read = [](core::JsonObject& object, const char* key, double min, double max) {
        return static_cast<float>(object.number(key, min, max));
    };
    GadgetSettings settings;
    auto gadgets = root.object("gadgets");

    auto baton = gadgets.object("stunBaton");
    settings.baton.takedownSeconds = read(baton, "takedownSeconds", 0.1, 30.0);
    settings.baton.reach = read(baton, "reach", 0.3, 5.0);
    settings.baton.behindDegrees = read(baton, "behindDegrees", 1.0, 360.0);
    settings.baton.aimDegrees = read(baton, "aimDegrees", 1.0, 180.0);
    settings.baton.swingSeconds = read(baton, "swingSeconds", 0.05, 10.0);
    baton.finish();

    auto dart = gadgets.object("dartPistol");
    settings.dart.sleepSeconds = read(dart, "sleepSeconds", 0.0, 30.0);
    settings.dart.range = read(dart, "range", 1.0, 1000.0);
    settings.dart.cooldownSeconds = read(dart, "cooldownSeconds", 0.05, 30.0);
    settings.dart.lampHitRadius = read(dart, "lampHitRadius", 0.01, 2.0);
    dart.finish();

    auto lockpick = gadgets.object("lockpick");
    settings.lockpick.pickSecondsByTier = lockpick.numbers("pickSecondsByTier", 0.1, 600.0);
    if (settings.lockpick.pickSecondsByTier.empty()) {
        throw core::ConfigError(std::format(
            "{}: gadgets.lockpick.pickSecondsByTier: needs at least one time", fileName));
    }
    settings.lockpick.sealedMultiplier = read(lockpick, "sealedMultiplier", 1.0, 100.0);
    lockpick.finish();

    auto coin = gadgets.object("coin");
    settings.coin.throwSpeed = read(coin, "throwSpeed", 0.1, 100.0);
    settings.coin.cooldownSeconds = read(coin, "cooldownSeconds", 0.05, 30.0);
    settings.coin.lifetimeSeconds = read(coin, "lifetimeSeconds", 0.5, 600.0);
    coin.finish();

    auto smoke = gadgets.object("smokeBomb");
    settings.smoke.throwSpeed = read(smoke, "throwSpeed", 0.1, 100.0);
    settings.smoke.cooldownSeconds = read(smoke, "cooldownSeconds", 0.05, 30.0);
    settings.smoke.lifetimeSeconds = read(smoke, "lifetimeSeconds", 0.5, 600.0);
    settings.smoke.radius = read(smoke, "radius", 0.5, 50.0);
    settings.smoke.seconds = read(smoke, "seconds", 0.5, 600.0);
    settings.smoke.riseMetres = read(smoke, "riseMetres", 0.0, 10.0);
    settings.smoke.blockMetres = read(smoke, "blockMetres", 0.0, 10.0);
    smoke.finish();

    auto jammer = gadgets.object("jammer");
    settings.jammer.radius = read(jammer, "radius", 0.5, 500.0);
    settings.jammer.seconds = read(jammer, "seconds", 0.5, 600.0);
    settings.jammer.cooldownSeconds = read(jammer, "cooldownSeconds", 0.05, 600.0);
    jammer.finish();

    auto gas = gadgets.object("sleepGrenade");
    settings.gas.throwSpeed = read(gas, "throwSpeed", 0.1, 100.0);
    settings.gas.cooldownSeconds = read(gas, "cooldownSeconds", 0.05, 30.0);
    settings.gas.lifetimeSeconds = read(gas, "lifetimeSeconds", 0.5, 600.0);
    settings.gas.radius = read(gas, "radius", 0.5, 50.0);
    settings.gas.seconds = read(gas, "seconds", 0.1, 600.0);
    settings.gas.sleepSeconds = read(gas, "sleepSeconds", 0.0, 30.0);
    settings.gas.riseMetres = read(gas, "riseMetres", 0.0, 10.0);
    gas.finish();

    auto grapple = gadgets.object("grapple");
    settings.grapple.range = read(grapple, "range", 1.0, 1000.0);
    settings.grapple.aimDegrees = read(grapple, "aimDegrees", 1.0, 90.0);
    settings.grapple.pullSpeed = read(grapple, "pullSpeed", 0.5, 100.0);
    settings.grapple.cooldownSeconds = read(grapple, "cooldownSeconds", 0.05, 600.0);
    settings.grapple.clearance = read(grapple, "clearance", 0.0, 10.0);
    grapple.finish();

    gadgets.finish();
    root.finish();
    return settings;
}

float pickSeconds(const LockpickSettings& settings, int tier, bool sealed) {
    const auto& times = settings.pickSecondsByTier;
    if (times.empty()) {
        return 0.0f;
    }
    const auto index = static_cast<std::size_t>(std::clamp(tier - 1, 0, static_cast<int>(times.size()) - 1));
    return times[index] * (sealed ? settings.sealedMultiplier : 1.0f);
}

} // namespace ns::game
