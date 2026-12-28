#pragma once

#include "game/gadget_config.h"
#include "game/inventory.h"
#include "game/noise.h"
#include "game/player.h"

#include <map>
#include <span>
#include <string>
#include <vector>

namespace ns::core {
class JsonObject;
}

namespace ns::game {

// What an upgrade makes better (GDD section 11).
enum class UpgradeEffect {
    Carry,         // more of a gadget: value is how many more
    LockpickTime,  // value is the share of the time a lock still takes
    MovementNoise, // value is the share of the radius footsteps are still heard at
};

struct UpgradeLevel {
    int price = 0;
    float value = 0.0f; // in all, not on top of the level before
};

struct Upgrade {
    std::string id;
    std::string name;
    UpgradeEffect effect = UpgradeEffect::Carry;
    Gadget gadget = Gadget::Count; // for Carry
    std::vector<UpgradeLevel> levels;
};

// How far each upgrade has been bought, by id. One that is missing has not been.
using UpgradeLevels = std::map<std::string, int>;

// The "upgrades" list of data/economy.json. Throws core::ConfigError.
std::vector<Upgrade> readUpgrades(core::JsonObject& root, const std::string& fileName);

int levelOf(const Upgrade& upgrade, const UpgradeLevels& bought);
// The value of the level reached: what there is to start with if none has been.
float valueOf(const Upgrade& upgrade, int level);

enum class OfferState {
    Buyable,
    TooDear,  // there is not the money for the next level
    Complete, // every level has been bought
    NotOwned, // its gadget is not the player's yet
};

OfferState offerState(const Upgrade& upgrade, const UpgradeLevels& bought, int money,
                      std::span<const Gadget> owned);

// Buys the next level if it can be bought, taking the price. Says whether it did.
bool buy(const Upgrade& upgrade, UpgradeLevels& bought, int& money,
         std::span<const Gadget> owned);

// How many of a gadget can be carried; 0 for one that is not counted.
int carryLimit(const CarryLimits& limits, Gadget gadget);

// Makes the settings of a mission what has been bought.
void applyUpgrades(std::span<const Upgrade> upgrades, const UpgradeLevels& bought,
                   CarryLimits& carry, LockpickSettings& lockpick, NoiseSettings& noise);

} // namespace ns::game
