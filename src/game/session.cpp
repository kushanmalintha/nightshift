#include "game/session.h"

#include "world/visibility.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ns::game {
namespace {

constexpr float checkpointLevel = 1.0f; // feet this close to its height are on its floor
constexpr float lyingThickness = 0.4f;  // of an unconscious body, where its light is measured

const world::EntryPoint& entryPoint(const world::Level& level, std::size_t index) {
    return level.entryPoints[std::min(index, level.entryPoints.size() - 1)];
}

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
      terminals_(level.terminals),
      lockers_(level.lockers),
      items_(level.items),
      lifts_(level.lifts),
      anchors_(level.anchors),
      zones_(level.zones),
      startMinutes_(level.startMinutes),
      world_(level, settings.player.doorOpenSeconds, settings.flicker, settings.lighting),
      guards_(level, settings.guards, world_, log),
      player_(settings.player, entryPoint(level, settings.entry).position,
              entryPoint(level, settings.entry).facingDegrees),
      health_({settings.player.health, settings.player.healthStep,
               settings.player.healthRegenPerSecond}),
      alarm_(settings.guards.alarm.lockdownAfterSeconds),
      security_(level.lasers, level.sensors, settings.guards.sensors),
      kit_{Inventory(settings.player.carryLimits)},
      mission_(level),
      map_(level, settings.map),
      hud_(settings.hud) {
    kit_.selected = settings.loadout.front();
    kit_.usedTerminals.assign(terminals_.size(), false);
    kit_.fullLockers.assign(lockers_.size(), false);
    kit_.takenItems.assign(items_.size(), false);
    kit_.keycards = entryPoint(level, settings.entry).grants;
    lightGuards();
    sense(); // the meter is right from the first frame
    hud_.update(0.0f, {visibility_, noiseMetres_});
    saved_.emplace(snapshot()); // the start is the first place to go back to
}

bool Session::carries(Gadget gadget) const {
    const Loadout& loadout = settings_.loadout;
    return std::find(loadout.begin(), loadout.end(), gadget) != loadout.end();
}

world::Pose Session::pose() const {
    const bool moving = !frozen_ && !hiding() && player_.moving();
    return {player_.feet(), player_.capsule().height, player_.crouched(), moving};
}

void Session::tick(const TickInput& input, float stepSeconds) {
    if (failure_ != Failure::None || complete()) {
        return;
    }
    seconds_ += stepSeconds;
    frozen_ = !input.move;
    noises_.clear();
    cues_.clear();
    gadgetNoise_ = 0.0f;
    for (float& cooldown : kit_.cooldown) {
        cooldown = std::max(0.0f, cooldown - stepSeconds);
    }
    if (input.select && carries(*input.select)) {
        kit_.selected = *input.select;
    }
    const glm::vec3 feetBefore = player_.feet();
    float moved = 0.0f; // along the floor by the player's own doing, this tick
    if (kit_.pull) {
        updatePull(stepSeconds);
        moved = settings_.gadgets.grapple.pullSpeed * stepSeconds;
    } else if (input.move && hiding()) {
        if (input.use) {
            leaveLocker();
        }
    } else if (input.move) {
        PlayerInput move = *input.move;
        move.carrying = kit_.carried.has_value();
        if (kit_.busy) {
            if (kit_.busy->what.action == Action::TakeDown) {
                move = {}; // both hands are full of guard
            } else if (move.forward != 0.0f || move.right != 0.0f || move.jump) {
                kit_.busy.reset(); // walking away from the lock or the screen
            }
        }
        // Guards are solid to the player. One already overlapping is left out, so that the
        // player can always walk away. Bodies on the floor are stepped over.
        std::vector<world::Aabb> solids(world_.solids().begin(), world_.solids().end());
        for (const ai::Guard& guard : guards_.guards()) {
            if (!guard.out() && !world::overlaps(player_.capsule(), guard.bounds())) {
                solids.push_back(guard.bounds());
            }
        }
        player_.update(move, solids, stepSeconds);
        moved = glm::length(glm::vec2(player_.feet().x - feetBefore.x,
                                      player_.feet().z - feetBefore.z));
        act(input);
    }
    updateBusy(input, stepSeconds);
    updateCoins(stepSeconds);
    updateGas();

    std::vector<world::Capsule> blockers{player_.capsule()};
    for (const ai::Guard& guard : guards_.guards()) {
        if (!guard.out()) {
            blockers.push_back(guard.capsule());
        } else if (guard.condition() == ai::GuardCondition::Down) {
            const world::Capsule standing = guard.capsule();
            blockers.push_back({standing.feet, standing.radius, standing.radius * 2.0f});
        }
    }
    world_.update(stepSeconds, blockers);
    sense();

    // Nobody sees or hears into a locker.
    const world::Pose here = pose();
    const ai::SightTarget target{here.feet, here.height, here.moving, visibility_,
                                 settings_.player.visibility.sampleHeights};
    const std::vector<ai::BodyTarget> lying = bodies();
    const ai::GuardReport report =
        guards_.update(world_, player_.capsule(), settings_.player.gravity, stepSeconds,
                       {hiding() ? nullptr : &target, noises_, settings_.noise.sound, lying});
    const float struck = report.damage;
    for (const glm::vec3& at : report.barks) {
        cue(audio::Sound::DogBark, at);
    }
    for (const glm::vec3& at : report.checkIns) {
        cue(audio::Sound::RadioCheck, at + glm::vec3(0.0f, here.height * 0.8f, 0.0f));
    }
    if (report.missing > 0) {
        log_.info("Radio check: {} guards missing", report.missing);
        cue(audio::Sound::RadioMissing, player_.eyePosition(1.0f));
    }
    if (struck > 0.0f) {
        cue(audio::Sound::Blow, player_.eyePosition(1.0f));
    }
    updateSecurity(moved, stepSeconds);
    lightGuards();
    map_.update(world_, guards_, player_.eyePosition(1.0f), player_.look().yawDegrees(),
                stepSeconds);

    float damage = struck;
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
                              damage, checkpointReached, gadgetNoise_ > 0.0f,
                              report.missing > 0, stillStanding_});
    stillStanding_ = false;
}

std::vector<ai::BodyTarget> Session::bodies() const {
    std::vector<ai::BodyTarget> found;
    const auto guards = guards_.guards();
    for (std::size_t i = 0; i < guards.size(); ++i) {
        if (guards[i].condition() != ai::GuardCondition::Down) {
            continue;
        }
        const glm::vec3 at = guards[i].capsule().feet;
        const float lit = world::visibility(world_, {at, lyingThickness, false, false},
                                            settings_.player.visibility);
        found.push_back(
            {i, at, guards[i].pose().yawDegrees, guards[i].type().height, lit});
    }
    return found;
}

void Session::sense() {
    const world::Pose here = pose();
    if (hiding()) {
        visibility_ = 0.0f;
        noiseMetres_ = 0.0f;
        return;
    }
    visibility_ = world::visibility(world_, here, settings_.player.visibility);

    const Movement movement{here.moving, here.crouched, !frozen_ && player_.running(),
                            player_.onGround(), !frozen_ && player_.landed()};
    noiseMetres_ = movementNoise(settings_.noise, movement, world_.surfaceUnder(here.feet));
    if (const auto noise = movementEvent(movement, noiseMetres_, here.feet)) {
        noises_.push_back(*noise);
    }
    noiseMetres_ = std::max(noiseMetres_, gadgetNoise_);
}

void Session::lightGuards() {
    world_.setFlashlights(guards_.flashlights());
    world_.setBodies(guards_.shadowBoxes());
}

void Session::updateSecurity(float moved, float stepSeconds) {
    const Intruder intruder{player_.capsule(), moved / stepSeconds, player_.landed()};
    const SecurityReport report = security_.update(
        world_, hiding() || frozen_ ? nullptr : &intruder, stepSeconds);
    if (report.call) {
        guards_.call(*report.call, settings_.guards.sensors.callRadius);
    }
    if (report.laser) {
        log_.info("Laser {} tripped", security_.lasers()[*report.laser].id);
        cue(audio::Sound::SensorTrip, player_.eyePosition(1.0f));
    }
    if (report.sensor) {
        log_.info("Sensor {} tripped", security_.sensors()[*report.sensor].id);
        cue(audio::Sound::SensorTrip, security_.sensors()[*report.sensor].position);
    }
}

void Session::updateMission(float stepSeconds, bool& checkpointReached) {
    const auto alerted = std::find_if(
        guards_.guards().begin(), guards_.guards().end(),
        [](const ai::Guard& guard) { return guard.state() == ai::AlertState::Alert; });
    const bool camera = std::any_of(
        guards_.cameras().begin(), guards_.cameras().end(),
        [](const ai::SecurityCamera& each) { return each.alarmed(); });
    const bool raised = camera || security_.ringing() || alerted != guards_.guards().end();
    if (raised) {
        mission_.detected();
    }
    if (alarm_.update(raised, stepSeconds)) {
        const glm::vec3 lastKnown = alerted != guards_.guards().end()
                                        ? alerted->attention().value_or(player_.feet())
                                        : player_.feet();
        world_.lockDown();
        const auto count = static_cast<std::size_t>(settings_.guards.alarm.extraGuardsOnLockdown);
        const std::size_t came = guards_.reinforce(count, lastKnown);
        lightGuards();
        log_.info("Lockdown: doors sealed, {} more guards", came);
    }

    const auto seeing = std::count_if(guards_.guards().begin(), guards_.guards().end(),
                                      [](const ai::Guard& guard) {
                                          return guard.seesPlayer() && !guard.dog();
                                      });
    if (health_.dead()) {
        failure_ = Failure::Health;
        log_.info("Mission failed: no health left");
    } else if (seeing >= settings_.guards.alarm.failWhenSeenBy) {
        failure_ = Failure::Seen;
        log_.info("Mission failed: seen by {} guards at once", seeing);
    } else {
        mission_.update(player_.feet(), stepSeconds);
        if (complete()) {
            log_.info("Mission complete");
        } else {
            checkpointReached = reachCheckpoint();
        }
    }
}

bool Session::reachCheckpoint() {
    // Only a safe moment is worth going back to.
    const bool calm = !alarm_.ringing() && !alarm_.lockedDown() &&
                      std::all_of(guards_.guards().begin(), guards_.guards().end(),
                                  [](const ai::Guard& guard) {
                                      return guard.state() == ai::AlertState::Calm;
                                  });
    if (!calm || frozen_ || hiding() || !player_.onGround()) {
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
    kit_ = saved_->kit;
    mission_ = saved_->mission;
    security_ = saved_->security;
    map_.forget();
    failure_ = Failure::None;
    frozen_ = false;
    noises_.clear();
    cues_.clear();
    gadgetNoise_ = 0.0f;
    sense();
    hud_ = HudTracker(settings_.hud);
    hud_.update(0.0f, {visibility_, noiseMetres_});
}

void Session::serialize(core::Archive& archive, Snapshot& snapshot, std::size_t& checkpoint) {
    snapshot.world.serialize(archive);
    ai::GuardSystem::serialize(archive, snapshot.guards);
    archive(snapshot.player, snapshot.health, snapshot.alarm, snapshot.kit, snapshot.mission,
            snapshot.security, checkpoint);
    archive.finished();
}

std::optional<nlohmann::json> Session::writeCheckpoint() const {
    if (!checkpoint_) {
        return std::nullopt;
    }
    Snapshot copy = *saved_;
    std::size_t checkpoint = *checkpoint_;
    core::Archive archive;
    serialize(archive, copy, checkpoint);
    return std::optional<nlohmann::json>(std::in_place, archive.values());
}

void Session::resume(const nlohmann::json& state, float missionSeconds) {
    // Read into a copy, so that a file that turns out not to fit changes nothing.
    Snapshot read = *saved_;
    std::size_t checkpoint = 0;
    core::Archive archive(state);
    serialize(archive, read, checkpoint);
    // What a damaged file could point out of the lists with.
    const std::size_t guards = read.guards.guards.size();
    core::Archive::require(checkpoint < checkpoints_.size(), "no such checkpoint");
    core::Archive::require(!read.kit.carried || *read.kit.carried < guards, "no such guard");
    core::Archive::require(!read.kit.pull || read.kit.pull->shot.anchor < anchors_.size(),
                           "no such anchor");
    core::Archive::require(read.kit.usedTerminals.size() == terminals_.size() &&
                               read.kit.fullLockers.size() == lockers_.size() &&
                               read.kit.takenItems.size() == items_.size(),
                           "not the things of this level");

    saved_.emplace(std::move(read));
    checkpoint_ = checkpoint;
    seconds_ = missionSeconds;
    restart();
    // The torches and the shadows of bodies are not in the file: they come from the guards.
    lightGuards();
    saved_->world = world_;
    restart();
}

HudState Session::hud() const {
    HudState state = hud_.state();
    const auto guards = guards_.guards();
    state.status = securityStatus(guards, alarm_.lockedDown());
    state.guardsAlerted = static_cast<int>(
        std::count_if(guards.begin(), guards.end(), [](const ai::Guard& guard) {
            return !guard.dog() && (guard.state() == ai::AlertState::Alert ||
                                    guard.state() == ai::AlertState::Searching);
        }));
    state.guardCount = static_cast<int>(std::count_if(
        guards.begin(), guards.end(), [](const ai::Guard& guard) { return !guard.dog(); }));
    state.lockdownSeconds =
        alarm_.ringing() && !alarm_.lockedDown() ? alarm_.secondsToLockdown() : -1.0f;
    state.failure = failure_;

    state.slots = settings_.loadout;
    for (std::size_t i = 0; i < slotCount; ++i) {
        const Gadget gadget = settings_.loadout[i];
        state.gadgets[i] = Inventory::counted(gadget) ? kit_.inventory.count(gadget) : -1;
    }
    state.selected = kit_.selected;
    const auto selected = static_cast<std::size_t>(kit_.selected);
    state.cooldown = kit_.cooldownFull[selected] > 0.0f
                         ? kit_.cooldown[selected] / kit_.cooldownFull[selected]
                         : 0.0f;
    state.jamSeconds = world_.jamSecondsLeft();
    if (kit_.busy) {
        state.prompt = kit_.busy->what.action;
        state.progress = std::min(1.0f, kit_.busy->seconds / kit_.busy->duration);
    } else if (!frozen_ && !kit_.pull && failure_ == Failure::None && !complete()) {
        state.grappleReady = grappleAim().has_value();
        const Interaction what = interaction();
        state.prompt = what.action;
        if (what.action == Action::TakeItem) {
            state.promptDetail = items_[what.target].name;
        } else if (what.action == Action::RideLift) {
            state.promptDetail = lifts_[what.target].label;
        }
    }

    state.hiding = hiding();
    state.missionSeconds = static_cast<float>(seconds_);
    state.clockMinutes = (startMinutes_ + static_cast<int>(seconds_) / 60) % (24 * 60);

    const auto add = [&state](std::span<const world::Objective> objectives,
                              const std::vector<ObjectiveState>& states, bool optional,
                              std::optional<std::size_t> current) {
        for (std::size_t i = 0; i < objectives.size(); ++i) {
            state.objectives.push_back({objectives[i].text, optional, states[i].done,
                                        states[i].failed, current == i, states[i].sinceDone,
                                        states[i].sinceTurn});
        }
    };
    add(mission_.primary(), mission_.primaryStates(), false, mission_.current());
    add(mission_.optional(), mission_.optionalStates(), true, std::nullopt);
    std::vector<MapHazard> hazards;
    for (std::size_t i = 0; i < security_.lasers().size(); ++i) {
        const world::Laser& laser = security_.lasers()[i];
        if (security_.laserOn(i, world_)) {
            hazards.push_back(
                {glm::min(laser.from, laser.to), glm::max(laser.from, laser.to), true});
        }
    }
    for (std::size_t i = 0; i < security_.sensors().size(); ++i) {
        if (security_.sensorOn(i, world_)) {
            hazards.push_back({security_.sensors()[i].min, security_.sensors()[i].max, false});
        }
    }
    state.map = map_.state(guards_, player_.feet(), player_.look().yawDegrees(), goal(), hazards);

    const glm::vec3 eye = player_.eyePosition(1.0f);
    for (const world::SmokeCloud& cloud : world_.smoke()) {
        // Thickest well inside the cloud, and thinning as it goes.
        const float inside = (cloud.radius - glm::distance(eye, cloud.center)) / cloud.radius;
        state.smoke = std::max(state.smoke, std::clamp(inside * 2.0f, 0.0f, 1.0f) *
                                                std::min(1.0f, cloud.secondsLeft));
    }
    return state;
}

std::optional<glm::vec3> Session::goal() const {
    const auto current = mission_.current();
    if (!current) {
        return std::nullopt;
    }
    const world::Objective& objective = mission_.primary()[*current];
    if (objective.type == world::ObjectiveType::Collect) {
        return items_[objective.item].position;
    }
    // The zone on this floor if there is one: the map shows only that.
    std::optional<glm::vec3> found;
    for (const std::size_t index : objective.zones) {
        const world::Zone& zone = zones_[index];
        const glm::vec3 middle{(zone.min.x + zone.max.x) * 0.5f, zone.min.y + 0.1f,
                               (zone.min.z + zone.max.z) * 0.5f};
        if (!found || std::abs(middle.y - player_.feet().y) <
                          std::abs(found->y - player_.feet().y)) {
            found = middle;
        }
    }
    return found;
}

} // namespace ns::game
