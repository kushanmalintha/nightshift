// Interactions and gadgets: the part of Session that acts on what the player asks for.
#include "game/session.h"

#include "core/angles.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace ns::game {
namespace {

constexpr float slack = 1e-3f;      // ticks of 1/60 s do not add up exactly
constexpr float dropAhead = 0.8f;   // a body is put down this far in front
constexpr float dropCheck = 0.2f;   // and needs a clear line at this height
constexpr float handAhead = 0.3f;   // a coin leaves the hand this far from the eye

} // namespace

Interaction Session::interaction() const {
    if (hiding()) {
        return {Action::LeaveLocker, 0};
    }
    const InteractionScene scene{world_,
                                 guards_.guards(),
                                 terminals_,
                                 kit_.usedTerminals,
                                 lockers_,
                                 kit_.fullLockers,
                                 player_.eyePosition(1.0f),
                                 player_.look().direction(),
                                 player_.feet(),
                                 player_.look().yawDegrees(),
                                 settings_.player.interactReach,
                                 kit_.carried.has_value(),
                                 carries(Gadget::Lockpick) &&
                                     kit_.inventory.has(Gadget::Lockpick),
                                 settings_.gadgets.baton,
                                 carries(Gadget::Baton),
                                 items_,
                                 &kit_.takenItems,
                                 lifts_,
                                 kit_.keycards};
    return findInteraction(scene);
}

void Session::act(const TickInput& input) {
    if (kit_.busy || kit_.pull) {
        return;
    }
    if (input.use) {
        perform(interaction());
    }
    if (input.fire && !kit_.busy && !kit_.carried && !hiding() && carries(kit_.selected)) {
        useGadget();
    }
}

void Session::perform(const Interaction& what) {
    const std::size_t i = what.target;
    switch (what.action) {
    case Action::None:
    case Action::TooStrong: break;
    case Action::SwitchOn:
    case Action::SwitchOff:
    case Action::ThrowBreaker:
        world_.useSwitch(i);
        cue(audio::Sound::SwitchClick, world_.switchBox(i).center);
        break;
    case Action::OpenDoor:
    case Action::CloseDoor: world_.useDoor(i); break;
    case Action::LockedDoor: log_.info("Door {} is locked", world_.door(i).id); break;
    case Action::PickLock:
    case Action::PickSealedLock:
        kit_.busy = Busy{what, 0.0f,
                         pickSeconds(settings_.gadgets.lockpick, world_.door(i).lockTier,
                                     what.action == Action::PickSealedLock)};
        break;
    case Action::HackTerminal:
        kit_.busy = Busy{what, 0.0f, terminals_[i].hackSeconds};
        break;
    case Action::TakeDown:
        guards_.guard(i).hold();
        kit_.busy = Busy{what, 0.0f, settings_.gadgets.baton.takedownSeconds};
        cue(audio::Sound::BatonSwing, guards_.guards()[i].capsule().feet);
        break;
    case Action::CarryBody:
        guards_.guard(i).carry();
        guards_.forgetBody(i); // wherever it is left, it can be found again
        kit_.carried = i;
        cue(audio::Sound::BodyDrop, player_.feet());
        break;
    case Action::HideBody:
        if (kit_.carried) {
            guards_.guard(*kit_.carried).hide();
            kit_.carried.reset();
            kit_.fullLockers[i] = true;
            cue(audio::Sound::Locker, lockers_[i].position);
        }
        break;
    case Action::DropBody:
        if (kit_.carried) {
            const float yaw = player_.look().yawDegrees();
            const glm::vec3 up(0.0f, dropCheck, 0.0f);
            glm::vec3 at = player_.feet() + core::heading(yaw) * dropAhead;
            // Not through a wall or off a ledge.
            if (world::blockedBetween(world_.solids(), player_.feet() + up, at + up) ||
                !world_.surfaceUnder(at)) {
                at = player_.feet();
            }
            guards_.guard(*kit_.carried).lay(at, yaw + 90.0f); // across the view
            kit_.carried.reset();
            cue(audio::Sound::BodyDrop, at);
        }
        break;
    case Action::TakeItem: takeItem(i); break;
    case Action::UseKeycard: {
        world_.unlockDoor(i);
        world_.useDoor(i);
        const world::Aabb doorway = world_.doorway(i);
        cue(audio::Sound::Unlock, (doorway.min + doorway.max) * 0.5f);
        break;
    }
    case Action::RideLift: rideLift(i); break;
    case Action::LiftStopped: log_.info("The lifts are stopped"); break;
    case Action::HideSelf: hideIn(i); break;
    case Action::LeaveLocker: leaveLocker(); break;
    }
}

void Session::takeItem(std::size_t item) {
    kit_.takenItems[item] = true;
    if (items_[item].type == world::ItemType::Keycard) {
        kit_.keycards.push_back(items_[item].keycard);
    }
    mission_.took(item);
    cue(audio::Sound::Unlock, items_[item].position);
    log_.info("Took {}", items_[item].name);
}

void Session::rideLift(std::size_t lift) {
    const world::Lift& ride = lifts_[lift];
    player_.teleport(ride.to, ride.facingDegrees);
    // The doors are heard where they open.
    makeNoise(ride.to, settings_.noise.lift, world::NoiseSource::Lift);
    cue(audio::Sound::TerminalDone, ride.to);
}

void Session::hideIn(std::size_t locker) {
    // No getting in while a guard is looking.
    if (std::any_of(guards_.guards().begin(), guards_.guards().end(),
                    [](const ai::Guard& guard) { return guard.seesPlayer(); })) {
        return;
    }
    const glm::vec3& at = lockers_[locker].position;
    const Hiding from{player_.feet(), player_.look().yawDegrees()};
    const glm::vec3 out = from.from - at;
    player_.teleport(at, core::yawOf(out.x, out.z));
    kit_.hiding = from;
    cue(audio::Sound::Locker, at);
}

void Session::leaveLocker() {
    if (kit_.hiding) {
        player_.teleport(kit_.hiding->from, player_.look().yawDegrees());
        kit_.hiding.reset();
        cue(audio::Sound::Locker, player_.feet());
    }
}

void Session::useGadget() {
    const auto selected = static_cast<std::size_t>(kit_.selected);
    if (kit_.cooldown[selected] > 0.0f) {
        return;
    }
    const GadgetSettings& gadgets = settings_.gadgets;
    const auto cool = [this, selected](float seconds) {
        kit_.cooldown[selected] = kit_.cooldownFull[selected] = seconds;
    };

    switch (kit_.selected) {
    case Gadget::Baton:
        if (const auto guard = takedownTarget(world_, guards_.guards(), player_.feet(),
                                              player_.look().yawDegrees(), gadgets.baton)) {
            perform({Action::TakeDown, *guard});
        } else {
            cue(audio::Sound::BatonSwing, player_.eyePosition(1.0f));
            cool(gadgets.baton.swingSeconds);
        }
        break;
    case Gadget::DartPistol:
        if (kit_.inventory.take(Gadget::DartPistol)) {
            shootDart();
            cool(gadgets.dart.cooldownSeconds);
        }
        break;
    case Gadget::Coin:
        if (kit_.inventory.take(Gadget::Coin)) {
            throwCoin();
            cool(gadgets.coin.cooldownSeconds);
        }
        break;
    case Gadget::Grapple:
        if (auto shot = grappleAim()) {
            makeNoise(player_.feet(), settings_.noise.grapple, world::NoiseSource::Grapple);
            cue(audio::Sound::GrappleFire, player_.eyePosition(1.0f));
            kit_.pull = Pull{std::move(*shot), 0.0f};
            cool(gadgets.grapple.cooldownSeconds);
        }
        break;
    case Gadget::SmokeBomb:
        if (kit_.inventory.take(Gadget::SmokeBomb)) {
            throwSmoke();
            cool(gadgets.smoke.cooldownSeconds);
        }
        break;
    case Gadget::SleepGrenade:
        if (kit_.inventory.take(Gadget::SleepGrenade)) {
            throwGas();
            cool(gadgets.gas.cooldownSeconds);
        }
        break;
    case Gadget::Jammer:
        if (kit_.inventory.take(Gadget::Jammer)) {
            world_.jam(player_.eyePosition(1.0f), gadgets.jammer.radius, gadgets.jammer.seconds);
            cue(audio::Sound::JammerPulse, player_.eyePosition(1.0f));
            cool(gadgets.jammer.cooldownSeconds);
        }
        break;
    case Gadget::Lockpick: // used with the interaction key, at a locked door
    case Gadget::Count: break;
    }
}

void Session::shootDart() {
    const DartSettings& dart = settings_.gadgets.dart;
    const glm::vec3 eye = player_.eyePosition(1.0f);
    const glm::vec3 direction = player_.look().direction();

    // The dart stops at the first of: something solid, a guard, a lamp.
    float reach = dart.range;
    bool wall = false;
    for (const world::Aabb& solid : world_.solids()) {
        if (const auto hit = world::raycast(solid, eye, direction); hit && *hit < reach) {
            reach = *hit;
            wall = true;
        }
    }
    std::optional<std::size_t> guard;
    for (std::size_t i = 0; i < guards_.guards().size(); ++i) {
        const ai::Guard& each = guards_.guards()[i];
        if (each.condition() != ai::GuardCondition::Awake) {
            continue;
        }
        if (const auto hit = world::raycast(each.bounds(), eye, direction); hit && *hit < reach) {
            reach = *hit;
            guard = i;
        }
    }
    std::optional<std::size_t> lamp;
    for (std::size_t i = 0; i < world_.lampCount(); ++i) {
        if (world_.lightBroken(i)) {
            continue;
        }
        const glm::vec3 position = world_.light(i).position;
        const float along = glm::dot(position - eye, direction);
        if (along > 0.0f && along < reach &&
            glm::distance(eye + direction * along, position) <= dart.lampHitRadius &&
            !world::blockedBetween(world_.solids(), eye, position)) {
            reach = along;
            lamp = i;
        }
    }

    makeNoise(player_.feet(), settings_.noise.dart, world::NoiseSource::Dart);
    cue(audio::Sound::DartShot, eye);
    const glm::vec3 end = eye + direction * reach;
    if (lamp) {
        world_.breakLight(*lamp);
        cue(audio::Sound::LampBreak, end);
    } else if (guard) {
        dose(*guard, dart.sleepSeconds, player_.feet());
        cue(audio::Sound::DartHit, end);
    } else if (wall) {
        cue(audio::Sound::DartHit, end);
    }
}

Coin Session::thrown(float speed, float lifetime) const {
    const glm::vec3 eye = player_.eyePosition(1.0f);
    const glm::vec3 direction = player_.look().direction();
    glm::vec3 from = eye + direction * handAhead;
    if (world::blockedBetween(world_.solids(), eye, from)) {
        from = eye; // the hand is against a wall
    }
    return {from, from, direction * speed, lifetime};
}

void Session::throwCoin() {
    const CoinSettings& coin = settings_.gadgets.coin;
    kit_.coins.push_back(thrown(coin.throwSpeed, coin.lifetimeSeconds));
    cue(audio::Sound::ThrowCoin, player_.eyePosition(1.0f));
}

void Session::throwSmoke() {
    const SmokeSettings& smoke = settings_.gadgets.smoke;
    kit_.bombs.push_back(thrown(smoke.throwSpeed, smoke.lifetimeSeconds));
    cue(audio::Sound::ThrowCoin, player_.eyePosition(1.0f));
}

void Session::throwGas() {
    const GasSettings& gas = settings_.gadgets.gas;
    kit_.grenades.push_back(thrown(gas.throwSpeed, gas.lifetimeSeconds));
    cue(audio::Sound::ThrowCoin, player_.eyePosition(1.0f));
}

void Session::dose(std::size_t guard, float sleepSeconds, const glm::vec3& from) {
    ai::Guard& target = guards_.guard(guard);
    if (target.drugged()) {
        return; // already on the way down
    }
    if (target.dose(sleepSeconds, from)) {
        mission_.guardDown();
    } else {
        stillStanding_ = true;
    }
}

void Session::updateGas() {
    for (std::size_t i = 0; i < guards_.guards().size(); ++i) {
        const ai::Guard& guard = guards_.guards()[i];
        if (guard.condition() != ai::GuardCondition::Awake || guard.drugged()) {
            continue;
        }
        const glm::vec3 chest =
            guard.capsule().feet + glm::vec3(0.0f, guard.type().height * 0.5f, 0.0f);
        const GasSettings& gas = settings_.gadgets.gas;
        for (const world::GasCloud& cloud : world_.gas()) {
            // Walls and closed doors keep it out.
            if (glm::distance(cloud.center, chest) <= cloud.radius &&
                !world::blockedBetween(world_.solids(), cloud.center, chest) &&
                guards_.guard(i).inhale(cloud.id)) {
                // It burst on the floor, below the middle of the cloud.
                dose(i, gas.sleepSeconds,
                     cloud.center - glm::vec3(0.0f, gas.riseMetres, 0.0f));
            }
        }
    }
}

std::optional<GrappleShot> Session::grappleAim() const {
    const auto hook = static_cast<std::size_t>(Gadget::Grapple);
    if (kit_.selected != Gadget::Grapple || !carries(Gadget::Grapple) || kit_.cooldown[hook] > 0.0f ||
        kit_.pull || kit_.busy || kit_.carried || hiding()) {
        return std::nullopt;
    }
    const PlayerConfig& player = settings_.player;
    return grappleShot(world_, anchors_, player_.eyePosition(1.0f), player_.look().direction(),
                       {player_.feet(), player.capsuleRadius, player.heightCrouched},
                       settings_.gadgets.grapple);
}

void Session::updatePull(float stepSeconds) {
    Pull& pull = *kit_.pull;
    pull.metres += settings_.gadgets.grapple.pullSpeed * stepSeconds;
    const bool arrived = pull.metres >= pathLength(pull.shot.path);
    player_.haul(alongPath(pull.shot.path, pull.metres), arrived, stepSeconds);
    if (arrived) {
        kit_.pull.reset();
    }
}

void Session::updateCoins(float stepSeconds) {
    for (const glm::vec3& at :
         flyCoins(kit_.coins, world_.solids(), settings_.player.gravity, stepSeconds)) {
        // It rings on metal and is dulled by carpet, like a footstep.
        float radius = settings_.noise.coin;
        if (const auto surface = world_.surfaceUnder(at)) {
            radius *= settings_.noise.surfaceMultiplier[static_cast<std::size_t>(*surface)];
        }
        noises_.push_back({at, radius, world::NoiseSource::Coin});
        cue(audio::Sound::Coin, at);
    }
    const SmokeSettings& smoke = settings_.gadgets.smoke;
    for (const glm::vec3& at :
         flyCoins(kit_.bombs, world_.solids(), settings_.player.gravity, stepSeconds)) {
        world_.addSmoke(at + glm::vec3(0.0f, smoke.riseMetres, 0.0f), smoke.radius, smoke.seconds,
                        smoke.blockMetres);
        noises_.push_back({at, settings_.noise.smoke, world::NoiseSource::Smoke});
        cue(audio::Sound::SmokeBurst, at);
    }
    const GasSettings& gas = settings_.gadgets.gas;
    for (const glm::vec3& at :
         flyCoins(kit_.grenades, world_.solids(), settings_.player.gravity, stepSeconds)) {
        world_.addGas(at + glm::vec3(0.0f, gas.riseMetres, 0.0f), gas.radius, gas.seconds);
        noises_.push_back({at, settings_.noise.gas, world::NoiseSource::Gas});
        cue(audio::Sound::SleepGas, at);
    }
}

void Session::makeNoise(const glm::vec3& at, float radius, world::NoiseSource source) {
    noises_.push_back({at, radius, source});
    gadgetNoise_ = std::max(gadgetNoise_, radius);
}

void Session::updateBusy(const TickInput& input, float stepSeconds) {
    if (!kit_.busy) {
        return;
    }
    Busy& busy = *kit_.busy;
    if (isHeld(busy.what.action)) {
        // Let go of, or looked away from.
        if (frozen_ || !input.useHeld || !(interaction() == busy.what)) {
            kit_.busy.reset();
            return;
        }
        if (busy.what.action != Action::HackTerminal) {
            makeNoise(player_.feet(), settings_.noise.lockpick, world::NoiseSource::Lockpick);
        }
    }
    busy.seconds += stepSeconds;
    if (busy.seconds >= busy.duration - slack) {
        const Interaction what = busy.what;
        kit_.busy.reset();
        finish(what);
    }
}

void Session::finish(const Interaction& what) {
    const std::size_t i = what.target;
    // Unlocked and on its way open.
    const auto open = [this](std::size_t door) {
        world_.unlockDoor(door);
        const world::DoorState state = world_.doorState(door);
        if (state == world::DoorState::Closed || state == world::DoorState::Closing) {
            world_.useDoor(door);
        }
    };

    if (what.action == Action::TakeDown) {
        guards_.guard(i).knockOut();
        mission_.guardDown();
        cue(audio::Sound::Takedown, guards_.guards()[i].capsule().feet);
    } else if (what.action == Action::HackTerminal) {
        kit_.usedTerminals[i] = true;
        if (terminals_[i].action == world::TerminalAction::DisableCamera) {
            guards_.disableCamera(terminals_[i].camera);
        } else if (terminals_[i].action == world::TerminalAction::DisableLaser) {
            security_.disableLaser(terminals_[i].laser);
        } else {
            open(terminals_[i].door);
        }
        cue(audio::Sound::TerminalDone, terminals_[i].position);
    } else {
        open(i);
        const world::Aabb doorway = world_.doorway(i);
        cue(audio::Sound::Unlock, (doorway.min + doorway.max) * 0.5f);
    }
}

} // namespace ns::game
