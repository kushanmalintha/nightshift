#include "game/session.h"

#include "world/visibility.h"

#include <algorithm>
#include <cmath>

namespace ns::game {
namespace {

constexpr float checkpointLevel = 1.0f; // feet this close to its height are on its floor

} // namespace

SecurityStatus securityStatus(std::span<const ai::Guard> guards, bool lockedDown) {
    if (lockedDown) {
        return SecurityStatus::Lockdown;
    }
    const auto any = [guards](ai::AlertState state) {
        return std::any_of(guards.begin(), guards.end(),
                           [state](const ai::Guard& guard) { return guard.state() == state; });
    };
    if (any(ai::AlertState::Alert)) {
        return SecurityStatus::Spotted;
    }
    if (any(ai::AlertState::Searching)) {
        return SecurityStatus::Hunted;
    }
    return any(ai::AlertState::Suspicious) ? SecurityStatus::Suspected
                                           : SecurityStatus::Undetected;
}

Session::Session(const world::Level& level, const SessionSettings& settings, core::Logger& log)
    : log_(log),
      settings_(settings),
      checkpoints_(level.checkpoints),
      world_(level, settings.player.doorOpenSeconds, settings.flicker, settings.lighting),
      guards_(level, settings.guards, world_, log),
      player_(settings.player, level.entryPoints.front().position,
              level.entryPoints.front().facingDegrees),
      health_({settings.player.health, settings.player.healthStep,
               settings.player.healthRegenPerSecond}),
      alarm_(settings.guards.alarm.lockdownAfterSeconds),
      hud_(settings.hud) {
    lightGuards();
    sense(); // the meter is right from the first frame
    hud_.update(0.0f, {visibility_, noiseMetres_});
    saved_.emplace(snapshot()); // the start is the first place to go back to
}

world::Pose Session::pose() const {
    const bool moving = !frozen_ && player_.moving();
    return {player_.feet(), player_.capsule().height, player_.crouched(), moving};
}

void Session::tick(const TickInput& input, float stepSeconds) {
    if (failure_ != Failure::None) {
        return;
    }
    frozen_ = !input.move;
    if (input.move) {
        // Guards are solid to the player. One already overlapping is left out, so that the
        // player can always walk away.
        std::vector<world::Aabb> solids(world_.solids().begin(), world_.solids().end());
        for (const ai::Guard& guard : guards_.guards()) {
            if (!world::overlaps(player_.capsule(), guard.bounds())) {
                solids.push_back(guard.bounds());
            }
        }
        player_.update(*input.move, solids, stepSeconds);
        if (input.use) {
            interact();
        }
    }

    std::vector<world::Capsule> bodies{player_.capsule()};
    for (const ai::Guard& guard : guards_.guards()) {
        bodies.push_back(guard.capsule());
    }
    world_.update(stepSeconds, bodies);
    sense();

    const world::Pose here = pose();
    const ai::SightTarget target{here.feet, here.height, here.moving, visibility_,
                                 settings_.player.visibility.sampleHeights};
    float damage = guards_
                       .update(world_, player_.capsule(), settings_.player.gravity, stepSeconds,
                               {&target, noises_, settings_.noise.sound})
                       .damage;
    lightGuards();

    if (!frozen_) {
        damage += fallDamage(player_.fallHeight(), settings_.player.fallDamageStartsAt,
                             settings_.player.fallLethalAt, settings_.player.health);
    }
    health_.damage(damage);
    health_.update(stepSeconds);

    bool checkpointReached = false;
    updateMission(stepSeconds, checkpointReached);

    const Stance stance = here.crouched                  ? Stance::Crouching
                          : !frozen_ && player_.running() ? Stance::Running
                                                          : Stance::Standing;
    hud_.update(stepSeconds, {visibility_, noiseMetres_, !frozen_ && player_.landed(), stance,
                              damage, checkpointReached});
}

void Session::sense() {
    const world::Pose here = pose();
    visibility_ = world::visibility(world_, here, settings_.player.visibility);

    const Movement movement{here.moving, here.crouched, !frozen_ && player_.running(),
                            player_.onGround(), !frozen_ && player_.landed()};
    noiseMetres_ = movementNoise(settings_.noise, movement, world_.surfaceUnder(here.feet));
    noises_.clear();
    if (const auto noise = movementEvent(movement, noiseMetres_, here.feet)) {
        noises_.push_back(*noise);
    }
}

void Session::lightGuards() {
    world_.setFlashlights(guards_.flashlights());
    world_.setBodies(guards_.shadowBoxes());
}

void Session::updateMission(float stepSeconds, bool& checkpointReached) {
    const auto alerted = std::find_if(
        guards_.guards().begin(), guards_.guards().end(),
        [](const ai::Guard& guard) { return guard.state() == ai::AlertState::Alert; });
    const bool raised = alerted != guards_.guards().end();
    if (alarm_.update(raised, stepSeconds)) {
        const glm::vec3 lastKnown = alerted->attention().value_or(player_.feet());
        world_.lockDown();
        const auto count = static_cast<std::size_t>(settings_.guards.alarm.extraGuardsOnLockdown);
        const std::size_t came = guards_.reinforce(count, lastKnown);
        lightGuards();
        log_.info("Lockdown: doors sealed, {} more guards", came);
    }

    const auto seeing = std::count_if(guards_.guards().begin(), guards_.guards().end(),
                                      [](const ai::Guard& guard) { return guard.seesPlayer(); });
    if (health_.dead()) {
        failure_ = Failure::Health;
        log_.info("Mission failed: no health left");
    } else if (seeing >= settings_.guards.alarm.failWhenSeenBy) {
        failure_ = Failure::Seen;
        log_.info("Mission failed: seen by {} guards at once", seeing);
    } else {
        checkpointReached = reachCheckpoint();
    }
}

bool Session::reachCheckpoint() {
    // Only a safe moment is worth going back to.
    const bool calm = !alarm_.ringing() && !alarm_.lockedDown() &&
                      std::all_of(guards_.guards().begin(), guards_.guards().end(),
                                  [](const ai::Guard& guard) {
                                      return guard.state() == ai::AlertState::Calm;
                                  });
    if (!calm || frozen_ || !player_.onGround()) {
        return false;
    }
    for (std::size_t i = 0; i < checkpoints_.size(); ++i) {
        const glm::vec3 to = checkpoints_[i].position - player_.feet();
        if (checkpoint_ == i || std::abs(to.y) > checkpointLevel ||
            std::hypot(to.x, to.z) > settings_.player.checkpointReach) {
            continue;
        }
        checkpoint_ = i;
        saved_.emplace(snapshot());
        log_.info("Checkpoint {}", checkpoints_[i].id);
        return true;
    }
    return false;
}

void Session::restart() {
    world_ = saved_->world;
    guards_.restore(saved_->guards);
    player_ = saved_->player;
    health_ = saved_->health;
    alarm_ = saved_->alarm;
    failure_ = Failure::None;
    frozen_ = false;
    sense();
    noises_.clear();
    hud_ = HudTracker(settings_.hud);
    hud_.update(0.0f, {visibility_, noiseMetres_});
}

void Session::interact() {
    const glm::vec3 eye = player_.eyePosition(1.0f);
    const glm::vec3 direction = player_.look().direction();

    const float reach = settings_.player.interactReach;
    if (const auto wall = world_.switchInView(eye, direction, reach)) {
        world_.useSwitch(*wall);
        return;
    }
    if (const auto door = world_.doorInView(eye, direction, reach)) {
        if (world_.useDoor(*door) == world::DoorUse::Locked) {
            log_.info("Door {} is locked", world_.door(*door).id);
        }
    }
}

HudState Session::hud() const {
    HudState state = hud_.state();
    const auto guards = guards_.guards();
    state.status = securityStatus(guards, alarm_.lockedDown());
    state.guardsAlerted = static_cast<int>(
        std::count_if(guards.begin(), guards.end(), [](const ai::Guard& guard) {
            return guard.state() == ai::AlertState::Alert ||
                   guard.state() == ai::AlertState::Searching;
        }));
    state.guardCount = static_cast<int>(guards.size());
    state.lockdownSeconds =
        alarm_.ringing() && !alarm_.lockedDown() ? alarm_.secondsToLockdown() : -1.0f;
    state.failure = failure_;
    return state;
}

} // namespace ns::game
