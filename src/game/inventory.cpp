#include "game/inventory.h"

#include <algorithm>

namespace ns::game {
namespace {

constexpr std::array<const char*, gadgetCount> ids{"stunBaton", "dartPistol", "coin",
                                                   "lockpick",  "grapple",    "smokeBomb",
                                                   "jammer",    "sleepGrenade"};

} // namespace

const char* gadgetId(Gadget gadget) {
    return gadget < Gadget::Count ? ids[static_cast<std::size_t>(gadget)] : "";
}

std::optional<Gadget> gadgetFromId(std::string_view id) {
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (id == ids[i]) {
            return static_cast<Gadget>(i);
        }
    }
    return std::nullopt;
}

Inventory::Inventory(const CarryLimits& limits) {
    limits_[static_cast<std::size_t>(Gadget::DartPistol)] = limits.darts;
    limits_[static_cast<std::size_t>(Gadget::Coin)] = limits.coins;
    limits_[static_cast<std::size_t>(Gadget::Lockpick)] = limits.lockpicks;
    limits_[static_cast<std::size_t>(Gadget::SmokeBomb)] = limits.smokeBombs;
    limits_[static_cast<std::size_t>(Gadget::Jammer)] = limits.jammers;
    limits_[static_cast<std::size_t>(Gadget::SleepGrenade)] = limits.sleepGrenades;
    counts_ = limits_;
}

int Inventory::add(Gadget gadget, int amount) {
    const auto i = static_cast<std::size_t>(gadget);
    const int taken = std::clamp(amount, 0, limits_[i] - counts_[i]);
    counts_[i] += taken;
    return taken;
}

bool Inventory::take(Gadget gadget) {
    if (!counted(gadget)) {
        return true;
    }
    int& count = counts_[static_cast<std::size_t>(gadget)];
    if (count <= 0) {
        return false;
    }
    --count;
    return true;
}

} // namespace ns::game
