#include "game/upgrades.h"

#include "core/json_reader.h"

#include <algorithm>
#include <format>
#include <set>

namespace ns::game {
namespace {

int* limitOf(CarryLimits& limits, Gadget gadget) {
    switch (gadget) {
    case Gadget::DartPistol: return &limits.darts;
    case Gadget::Coin: return &limits.coins;
    case Gadget::Lockpick: return &limits.lockpicks;
    case Gadget::SmokeBomb: return &limits.smokeBombs;
    case Gadget::Jammer: return &limits.jammers;
    case Gadget::SleepGrenade: return &limits.sleepGrenades;
    default: return nullptr;
    }
}

} // namespace

std::vector<Upgrade> readUpgrades(core::JsonObject& root, const std::string& fileName) {
    std::vector<Upgrade> upgrades;
    std::set<std::string> ids;
    for (core::JsonObject& item : root.objects("upgrades")) {
        Upgrade upgrade;
        upgrade.id = item.string("id");
        if (!ids.insert(upgrade.id).second) {
            throw core::ConfigError(
                std::format("{}: duplicate upgrade \"{}\"", fileName, upgrade.id));
        }
        upgrade.name = item.string("name");
        const std::string effect = item.string("effect");
        double least = 0.1;
        double most = 1.0;
        if (effect == "carry") {
            upgrade.effect = UpgradeEffect::Carry;
            const std::string id = item.string("gadget");
            const auto gadget = gadgetFromId(id);
            CarryLimits any;
            if (!gadget || limitOf(any, *gadget) == nullptr) {
                throw core::ConfigError(std::format(
                    "{}: {}: \"{}\" is not a gadget that is counted", fileName, upgrade.id, id));
            }
            upgrade.gadget = *gadget;
            least = 1.0;
            most = 1000.0;
        } else if (effect == "lockpickTime") {
            upgrade.effect = UpgradeEffect::LockpickTime;
        } else if (effect == "movementNoise") {
            upgrade.effect = UpgradeEffect::MovementNoise;
        } else {
            throw core::ConfigError(
                std::format("{}: {}: unknown effect \"{}\"", fileName, upgrade.id, effect));
        }
        for (core::JsonObject& level : item.objects("levels")) {
            UpgradeLevel read;
            read.price = level.integer("price", 0, 1000000000);
            read.value = static_cast<float>(level.number("value", least, most));
            level.finish();
            upgrade.levels.push_back(read);
        }
        if (upgrade.levels.empty()) {
            throw core::ConfigError(
                std::format("{}: {}: needs at least one level", fileName, upgrade.id));
        }
        item.finish();
        upgrades.push_back(std::move(upgrade));
    }
    return upgrades;
}

int levelOf(const Upgrade& upgrade, const UpgradeLevels& bought) {
    const auto found = bought.find(upgrade.id);
    return found == bought.end()
               ? 0
               : std::clamp(found->second, 0, static_cast<int>(upgrade.levels.size()));
}

float valueOf(const Upgrade& upgrade, int level) {
    if (level <= 0 || upgrade.levels.empty()) {
        return upgrade.effect == UpgradeEffect::Carry ? 0.0f : 1.0f;
    }
    const auto last = std::min(static_cast<std::size_t>(level), upgrade.levels.size());
    return upgrade.levels[last - 1].value;
}

OfferState offerState(const Upgrade& upgrade, const UpgradeLevels& bought, int money,
                      std::span<const Gadget> owned) {
    if (upgrade.effect == UpgradeEffect::Carry &&
        std::find(owned.begin(), owned.end(), upgrade.gadget) == owned.end()) {
        return OfferState::NotOwned;
    }
    const int level = levelOf(upgrade, bought);
    if (level >= static_cast<int>(upgrade.levels.size())) {
        return OfferState::Complete;
    }
    return money >= upgrade.levels[static_cast<std::size_t>(level)].price ? OfferState::Buyable
                                                                          : OfferState::TooDear;
}

bool buy(const Upgrade& upgrade, UpgradeLevels& bought, int& money,
         std::span<const Gadget> owned) {
    if (offerState(upgrade, bought, money, owned) != OfferState::Buyable) {
        return false;
    }
    const int level = levelOf(upgrade, bought);
    money -= upgrade.levels[static_cast<std::size_t>(level)].price;
    bought[upgrade.id] = level + 1;
    return true;
}

int carryLimit(const CarryLimits& limits, Gadget gadget) {
    CarryLimits copy = limits;
    const int* limit = limitOf(copy, gadget);
    return limit != nullptr ? *limit : 0;
}

void applyUpgrades(std::span<const Upgrade> upgrades, const UpgradeLevels& bought,
                   CarryLimits& carry, LockpickSettings& lockpick, NoiseSettings& noise) {
    for (const Upgrade& upgrade : upgrades) {
        const int level = levelOf(upgrade, bought);
        if (level == 0) {
            continue;
        }
        const float value = valueOf(upgrade, level);
        switch (upgrade.effect) {
        case UpgradeEffect::Carry:
            if (int* limit = limitOf(carry, upgrade.gadget)) {
                *limit += static_cast<int>(value);
            }
            break;
        case UpgradeEffect::LockpickTime:
            for (float& seconds : lockpick.pickSecondsByTier) {
                seconds *= value;
            }
            break;
        case UpgradeEffect::MovementNoise:
            noise.crouchWalk *= value;
            noise.walk *= value;
            noise.run *= value;
            noise.land *= value;
            break;
        }
    }
}

} // namespace ns::game
