#include "game/interaction.h"

#include "core/angles.h"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace ns::game {
namespace {

constexpr float sameLevel = 0.5f;   // feet this close in height are on one floor
constexpr float chest = 1.0f;       // the height a takedown is judged clear at
constexpr float bodyWidth = 0.6f;   // of somebody lying down
constexpr float bodyHeight = 0.35f;
constexpr float surface = 0.02f;    // the thing looked at may itself be solid
constexpr float itemReach = 0.3f;   // the box looked at is this much more than the item

// How far along the view the box is, if it is within reach and nothing solid is in front.
std::optional<float> seen(const InteractionScene& scene, const world::Aabb& box) {
    const auto hit = world::raycast(box, scene.eye, scene.direction);
    if (!hit || *hit > scene.reach) {
        return std::nullopt;
    }
    for (const world::Aabb& solid : scene.world.solids()) {
        const auto before = world::raycast(solid, scene.eye, scene.direction);
        if (before && *before < *hit - surface) {
            return std::nullopt;
        }
    }
    return hit;
}

world::Aabb lyingBox(const ai::Guard& guard) {
    const glm::vec3 centre = guard.capsule().feet;
    const glm::vec3 extent =
        glm::abs(core::heading(guard.pose().yawDegrees)) * (guard.type().height * 0.5f) +
        glm::vec3(bodyWidth * 0.5f, 0.0f, bodyWidth * 0.5f);
    return {centre - extent, centre + extent + glm::vec3(0.0f, bodyHeight, 0.0f)};
}

} // namespace

bool isHeld(Action action) {
    return action == Action::PickLock || action == Action::PickSealedLock ||
           action == Action::HackTerminal;
}

namespace {

// Placed for a takedown, whether or not this one can be taken down.
bool behindGuard(const world::World& world, const ai::Guard& guard, const glm::vec3& feet,
                 float yawDegrees, const BatonSettings& baton) {
    if (guard.condition() != ai::GuardCondition::Awake || guard.dog()) {
        return false;
    }
    const glm::vec3 there = guard.capsule().feet;
    const glm::vec3 to = there - feet;
    if (std::abs(to.y) > sameLevel || std::hypot(to.x, to.z) > baton.reach) {
        return false;
    }
    // Looked at, and from behind.
    if (std::abs(core::yawDifference(yawDegrees, core::yawOf(to.x, to.z))) > baton.aimDegrees) {
        return false;
    }
    const float fromFront = std::abs(
        core::yawDifference(guard.pose().yawDegrees, core::yawOf(-to.x, -to.z)));
    if (fromFront < 180.0f - baton.behindDegrees * 0.5f) {
        return false;
    }
    const glm::vec3 up(0.0f, chest, 0.0f);
    return !world::blockedBetween(world.solids(), feet + up, there + up);
}

} // namespace

bool canTakeDown(const world::World& world, const ai::Guard& guard, const glm::vec3& feet,
                 float yawDegrees, const BatonSettings& baton) {
    return guard.type().takedown && behindGuard(world, guard, feet, yawDegrees, baton);
}

std::optional<std::size_t> takedownTarget(const world::World& world,
                                          std::span<const ai::Guard> guards, const glm::vec3& feet,
                                          float yawDegrees, const BatonSettings& baton) {
    for (std::size_t i = 0; i < guards.size(); ++i) {
        if (canTakeDown(world, guards[i], feet, yawDegrees, baton)) {
            return i;
        }
    }
    return std::nullopt;
}

Interaction findInteraction(const InteractionScene& scene) {
    const world::World& world = scene.world;
    if (!scene.carrying && scene.hasBaton) {
        if (const auto guard = takedownTarget(world, scene.guards, scene.feet, scene.yawDegrees,
                                              scene.baton)) {
            return {Action::TakeDown, *guard};
        }
    }
    for (std::size_t i = 0; i < scene.items.size(); ++i) {
        if (!(*scene.takenItems)[i] &&
            seen(scene, world::Aabb::fromCenter(scene.items[i].position, glm::vec3(itemReach)))) {
            return {Action::TakeItem, i};
        }
    }
    for (std::size_t i = 0; i < scene.lifts.size(); ++i) {
        if (seen(scene, world::Aabb::fromCenter(scene.lifts[i].panel,
                                                glm::vec3(liftPanelSize)))) {
            return {world.lockedDown() ? Action::LiftStopped : Action::RideLift, i};
        }
    }
    if (const auto wall = world.switchInView(scene.eye, scene.direction, scene.reach)) {
        if (world.switchIsBreaker(*wall)) {
            return {Action::ThrowBreaker, *wall};
        }
        return {world.switchOn(*wall) ? Action::SwitchOff : Action::SwitchOn, *wall};
    }
    for (std::size_t i = 0; i < scene.terminals.size(); ++i) {
        if (!scene.usedTerminals[i] &&
            seen(scene, world::Aabb::fromCenter(scene.terminals[i].position,
                                                glm::vec3(terminalSize)))) {
            return {Action::HackTerminal, i};
        }
    }
    if (scene.carrying) {
        for (std::size_t i = 0; i < scene.lockers.size(); ++i) {
            const world::Locker& locker = scene.lockers[i];
            const glm::vec3 centre = locker.position + glm::vec3(0.0f, locker.size.y * 0.5f, 0.0f);
            if (locker.canHideBody && !scene.fullLockers[i] &&
                seen(scene, world::Aabb::fromCenter(centre, locker.size))) {
                return {Action::HideBody, i};
            }
        }
    } else {
        for (std::size_t i = 0; i < scene.guards.size(); ++i) {
            if (scene.guards[i].condition() == ai::GuardCondition::Down && !scene.guards[i].dog() &&
                seen(scene, lyingBox(scene.guards[i]))) {
                return {Action::CarryBody, i};
            }
        }
        for (std::size_t i = 0; i < scene.lockers.size(); ++i) {
            const world::Locker& locker = scene.lockers[i];
            const glm::vec3 centre = locker.position + glm::vec3(0.0f, locker.size.y * 0.5f, 0.0f);
            if (!scene.fullLockers[i] &&
                seen(scene, world::Aabb::fromCenter(centre, locker.size))) {
                // No getting in while a guard is looking.
                const bool watched =
                    std::any_of(scene.guards.begin(), scene.guards.end(),
                                [](const ai::Guard& guard) { return guard.seesPlayer(); });
                return {watched ? Action::Watched : Action::HideSelf, i};
            }
        }
    }
    if (const auto door = world.doorInView(scene.eye, scene.direction, scene.reach)) {
        if (world.locked(*door)) {
            // A card does not undo a lockdown.
            const std::string& card = world.door(*door).keycard;
            if (!world.sealed(*door) && !card.empty() &&
                std::find(scene.keycards.begin(), scene.keycards.end(), card) !=
                    scene.keycards.end()) {
                return {Action::UseKeycard, *door};
            }
            if (!scene.hasLockpick || scene.carrying) {
                return {Action::LockedDoor, *door};
            }
            return {world.sealed(*door) ? Action::PickSealedLock : Action::PickLock, *door};
        }
        const world::DoorState state = world.doorState(*door);
        const bool open = state == world::DoorState::Open || state == world::DoorState::Opening;
        return {open ? Action::CloseDoor : Action::OpenDoor, *door};
    }
    // Said only when there is nothing else to do, so that it never hides a door.
    if (!scene.carrying && scene.hasBaton) {
        for (std::size_t i = 0; i < scene.guards.size(); ++i) {
            const ai::Guard& guard = scene.guards[i];
            if (!guard.type().takedown &&
                behindGuard(world, guard, scene.feet, scene.yawDegrees, scene.baton)) {
                return {Action::TooStrong, i};
            }
        }
    }
    return {scene.carrying ? Action::DropBody : Action::None, 0};
}

} // namespace ns::game
