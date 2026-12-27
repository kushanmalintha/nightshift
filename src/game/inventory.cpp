#include "game/inventory.h"

#include <algorithm>

namespace ns::game {

Inventory::Inventory(const CarryLimits& limits) {
    limits_[static_cast<std::size_t>(Gadget::DartPistol)] = limits.darts;
    limits_[static_cast<std::size_t>(Gadget::Coin)] = limits.coins;
    limits_[static_cast<std::size_t>(Gadget::Lockpick)] = limits.lockpicks;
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
