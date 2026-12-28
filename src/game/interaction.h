#pragma once

#include "ai/guard.h"
#include "game/gadget_config.h"
#include "world/level.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ns::game {

// What the player can do right now.
enum class Action {
    None,
    SwitchOn,
    SwitchOff,
    ThrowBreaker,
    OpenDoor,
    CloseDoor,
    LockedDoor, // nothing to be done about it
    PickLock,
    PickSealedLock, // shut by a lockdown: slower
    HackTerminal,
    TakeDown,
    TooStrong, // a heavy guard: no takedown
    Watched,   // a locker, but a guard is looking
    CarryBody,
    HideBody,
    DropBody,
    TakeItem,
    UseKeycard,
    RideLift,
    LiftStopped, // by a lockdown
    HideSelf,
    LeaveLocker,
};

// Done by holding the key until it has finished.
bool isHeld(Action action);

struct Interaction {
    Action action = Action::None;
    std::size_t target = 0; // the switch, door, terminal, guard, locker, item or lift

    bool operator==(const Interaction&) const = default;

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(action, target);
    }
};

// A takedown needs a guard who is awake, within reach, looked at, turned away and with
// nothing solid in between.
bool canTakeDown(const world::World& world, const ai::Guard& guard, const glm::vec3& feet,
                 float yawDegrees, const BatonSettings& baton);
std::optional<std::size_t> takedownTarget(const world::World& world,
                                          std::span<const ai::Guard> guards, const glm::vec3& feet,
                                          float yawDegrees, const BatonSettings& baton);

// The player and everything it might act on.
struct InteractionScene {
    const world::World& world;
    std::span<const ai::Guard> guards;
    std::span<const world::Terminal> terminals;
    const std::vector<bool>& usedTerminals;
    std::span<const world::Locker> lockers;
    const std::vector<bool>& fullLockers;
    glm::vec3 eye{};
    glm::vec3 direction{}; // the way the eye looks, unit length
    glm::vec3 feet{};
    float yawDegrees = 0.0f;
    float reach = 0.0f;
    bool carrying = false;
    bool hasLockpick = false;
    BatonSettings baton;
    bool hasBaton = true; // the baton was taken on this mission
    std::span<const world::Item> items;
    const std::vector<bool>* takenItems = nullptr;
    std::span<const world::Lift> lifts;
    std::span<const std::string> keycards; // those the player holds
};

Interaction findInteraction(const InteractionScene& scene);

// The sizes of a terminal's screen, a lift's button plate and something to pick up, for
// drawing and for looking at.
inline constexpr float terminalSize = 0.25f;
inline constexpr float liftPanelSize = 0.3f;
inline constexpr float itemSize = 0.2f;

} // namespace ns::game
