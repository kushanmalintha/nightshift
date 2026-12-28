#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace ns::game {

// The gadgets there are so far (GDD section 9).
enum class Gadget { Baton, DartPistol, Coin, Lockpick, Grapple, SmokeBomb, Jammer, SleepGrenade, Count };

inline constexpr std::size_t gadgetCount = static_cast<std::size_t>(Gadget::Count);

// How many are taken on a mission, one to each HUD slot.
inline constexpr std::size_t slotCount = 4;
using Loadout = std::array<Gadget, slotCount>;
inline constexpr Loadout defaultLoadout{Gadget::Baton, Gadget::DartPistol, Gadget::Coin,
                                        Gadget::Lockpick};

// The name of a gadget in data and save files, such as "stunBaton".
const char* gadgetId(Gadget gadget);
std::optional<Gadget> gadgetFromId(std::string_view id);

// How many of each can be carried (data/player.json).
struct CarryLimits {
    int coins = 0;
    int lockpicks = 0;
    int darts = 0;
    int smokeBombs = 0;
    int jammers = 0;
    int sleepGrenades = 0;
};

// What the player carries. It starts full. The baton and the hook are not counted: there is
// just the one of each.
// Lockpicks are never used up (D-040).
class Inventory {
public:
    explicit Inventory(const CarryLimits& limits);

    static bool counted(Gadget gadget) {
        return gadget != Gadget::Baton && gadget != Gadget::Grapple;
    }

    int count(Gadget gadget) const { return counts_[static_cast<std::size_t>(gadget)]; }
    int limit(Gadget gadget) const { return limits_[static_cast<std::size_t>(gadget)]; }
    // True if there is at least one to use.
    bool has(Gadget gadget) const { return !counted(gadget) || count(gadget) > 0; }

    // Returns how many of them there was room for.
    int add(Gadget gadget, int amount);
    // Uses one up. False if there is none.
    bool take(Gadget gadget);

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(limits_, counts_);
    }

private:
    std::array<int, gadgetCount> limits_{};
    std::array<int, gadgetCount> counts_{};
};

} // namespace ns::game
