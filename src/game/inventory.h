#pragma once

#include <array>
#include <cstddef>

namespace ns::game {

// The gadgets of the four HUD slots, in slot order (GDD section 9).
enum class Gadget { Baton, DartPistol, Coin, Lockpick, Count };

inline constexpr std::size_t gadgetCount = static_cast<std::size_t>(Gadget::Count);

// How many of each can be carried (data/player.json).
struct CarryLimits {
    int coins = 0;
    int lockpicks = 0;
    int darts = 0;
};

// What the player carries. It starts full. The baton is not counted: there is just the one.
// Lockpicks are never used up (D-040).
class Inventory {
public:
    explicit Inventory(const CarryLimits& limits);

    static bool counted(Gadget gadget) { return gadget != Gadget::Baton; }

    int count(Gadget gadget) const { return counts_[static_cast<std::size_t>(gadget)]; }
    int limit(Gadget gadget) const { return limits_[static_cast<std::size_t>(gadget)]; }
    // True if there is at least one to use.
    bool has(Gadget gadget) const { return !counted(gadget) || count(gadget) > 0; }

    // Returns how many of them there was room for.
    int add(Gadget gadget, int amount);
    // Uses one up. False if there is none.
    bool take(Gadget gadget);

private:
    std::array<int, gadgetCount> limits_{};
    std::array<int, gadgetCount> counts_{};
};

} // namespace ns::game
