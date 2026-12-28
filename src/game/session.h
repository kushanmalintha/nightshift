#pragma once

#include "ai/guard_system.h"
#include "audio/sound.h"
#include "core/archive.h"
#include "core/log.h"
#include "game/alarm.h"
#include "game/coins.h"
#include "game/gadget_config.h"
#include "game/grapple.h"
#include "game/health.h"
#include "game/hud_state.h"
#include "game/interaction.h"
#include "game/inventory.h"
#include "game/minimap.h"
#include "game/mission.h"
#include "game/noise.h"
#include "game/player.h"
#include "game/security.h"
#include "world/level.h"
#include "world/noise_event.h"
#include "world/world.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ns::game {

// The settings a mission is played with.
struct SessionSettings {
    PlayerConfig player;
    NoiseSettings noise;
    ai::GuardSettings guards;
    GadgetSettings gadgets;
    world::FlickerSettings flicker;
    world::LightingSettings lighting;
    HudTimings hud;
    Loadout loadout = defaultLoadout; // what was taken along
    std::size_t entry = 0;            // into the level's entry points
    MapSettings map;
};

// What the player asks for during one tick.
struct TickInput {
    std::optional<PlayerInput> move; // none: the player is frozen (the free camera)
    bool use = false;                // E was pressed
    bool useHeld = false;            // and is still down
    bool fire = false;               // use the selected gadget, pressed
    std::optional<Gadget> select;    // a slot was chosen
};

// Something that happened during a tick and can be heard by the person playing.
struct SoundCue {
    audio::Sound sound = audio::Sound::Count;
    glm::vec3 position{};
};

// An action that takes time, under way.
struct Busy {
    Interaction what;
    float seconds = 0.0f; // done so far
    float duration = 0.0f;

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(what, seconds, duration);
    }
};

// Where the player came from when getting into a locker.
struct Hiding {
    glm::vec3 from{};
    float yawDegrees = 0.0f;

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(from, yawDegrees);
    }
};

// Being pulled along the hook's rope.
struct Pull {
    GrappleShot shot;
    float metres = 0.0f; // along its path

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(shot, metres);
    }
};

// The player's tools and what has been done with them.
struct Kit {
    Inventory inventory;
    Gadget selected = Gadget::Baton;
    std::array<float, gadgetCount> cooldown{}; // until each gadget can be used again
    std::array<float, gadgetCount> cooldownFull{};
    std::vector<Coin> coins; // in the air
    std::vector<Coin> bombs; // smoke bombs in the air
    std::vector<Coin> grenades; // sleep grenades in the air
    std::optional<Pull> pull;
    std::vector<bool> usedTerminals;
    std::vector<bool> fullLockers;
    std::optional<std::size_t> carried; // the guard whose body is being carried
    std::optional<Busy> busy;
    std::vector<bool> takenItems;
    std::vector<std::string> keycards;
    std::optional<Hiding> hiding;

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(inventory, selected, cooldown, cooldownFull, coins, bombs, grenades, pull,
                usedTerminals, fullLockers, carried, busy, takenItems, keycards, hiding);
    }
};

// What the banner says for guards in these states.
SecurityStatus securityStatus(std::span<const ai::Guard> guards, bool lockedDown);

// One mission being played, without a window: the world, the guards, the player, its tools and
// the rules of alarm, lockdown, failure and checkpoints.
class Session {
public:
    // Throws core::ConfigError if the level and the settings do not fit together.
    Session(const world::Level& level, const SessionSettings& settings, core::Logger& log);

    // One fixed tick, in the order of docs/ARCHITECTURE.md section 3. Nothing happens once
    // the mission has failed or is complete.
    void tick(const TickInput& input, float stepSeconds);

    // Goes back to the last checkpoint, with the world as it was there.
    void restart();

    // The last checkpoint, as a saved game keeps it; nothing before the first.
    std::optional<nlohmann::json> writeCheckpoint() const;
    // Goes on from one, on a session just made for the same level, difficulty, loadout and
    // entry point. missionSeconds is the time played so far. Throws core::ConfigError, and is
    // left as it was, if it does not fit.
    void resume(const nlohmann::json& state, float missionSeconds);

    // Applied at once, every frame.
    void turn(const CameraSettings& camera, float dx, float dy) { player_.turn(camera, dx, dy); }

    const world::World& world() const { return world_; }
    const ai::GuardSystem& guards() const { return guards_; }
    const Player& player() const { return player_; }
    const Health& health() const { return health_; }
    const Alarm& alarm() const { return alarm_; }
    const Kit& kit() const { return kit_; }
    std::span<const world::Terminal> terminals() const { return terminals_; }
    std::span<const world::Item> items() const { return items_; }
    std::span<const world::Lift> lifts() const { return lifts_; }
    std::span<const world::Anchor> anchors() const { return anchors_; }
    const Security& security() const { return security_; }
    // Where the hook would take the player now, if it is out, ready and aimed at an anchor.
    std::optional<GrappleShot> grappleAim() const;
    const Mission& mission() const { return mission_; }
    Failure failure() const { return failure_; }
    // Every primary objective is done: the player got away.
    bool complete() const { return mission_.complete(); }
    // Time played, which going back to a checkpoint does not take off.
    float missionSeconds() const { return static_cast<float>(seconds_); }
    bool carries(Gadget gadget) const;
    // The last checkpoint reached, as an index into the level's; none before the first.
    std::optional<std::size_t> checkpoint() const { return checkpoint_; }

    // What the interaction key would do now.
    Interaction interaction() const;

    world::Pose pose() const;
    float visibility() const { return visibility_; } // this tick, 0 to 100
    bool hiding() const { return kit_.hiding.has_value(); }
    float noiseMetres() const { return noiseMetres_; }
    std::span<const world::NoiseEvent> noises() const { return noises_; } // made this tick
    std::span<const SoundCue> cues() const { return cues_; }              // of this tick

    // Everything for the HUD but what needs a camera: the rings over the guards and the
    // markers at the sides.
    HudState hud() const;

private:
    struct Snapshot {
        world::World world;
        ai::GuardSystem::Saved guards;
        Player player;
        Health health;
        Alarm alarm;
        Kit kit;
        Mission mission;
        Security security;
    };

    // Lists what a checkpoint keeps, to write it or to read it back.
    static void serialize(core::Archive& archive, Snapshot& snapshot, std::size_t& checkpoint);

    // session_tools.cpp: interactions and gadgets.
    void act(const TickInput& input);
    void perform(const Interaction& what);
    void useGadget();
    void shootDart();
    void throwCoin();
    void throwSmoke();
    void throwGas();
    void updateGas(); // puts to sleep whoever the gas reaches
    // A dart or a breath of gas has reached a guard.
    void dose(std::size_t guard, float sleepSeconds, const glm::vec3& from);
    Coin thrown(float speed, float lifetime) const; // from the hand, where the player looks
    void updatePull(float stepSeconds);
    void updateSecurity(float moved, float stepSeconds);
    void updateBusy(const TickInput& input, float stepSeconds);
    void finish(const Interaction& what);
    void takeItem(std::size_t item);
    void rideLift(std::size_t lift);
    void hideIn(std::size_t locker);
    void leaveLocker();
    void updateCoins(float stepSeconds);
    void makeNoise(const glm::vec3& at, float radius, world::NoiseSource source);
    void cue(audio::Sound sound, const glm::vec3& at) { cues_.push_back({sound, at}); }
    std::vector<ai::BodyTarget> bodies() const; // lying where a guard could see them

    void sense(); // visibility and noise of the player
    void lightGuards();
    void updateMission(float stepSeconds, bool& checkpointReached);
    bool reachCheckpoint();
    std::optional<glm::vec3> goal() const; // where the current objective is
    Snapshot snapshot() const {
        return {world_, guards_.save(), player_, health_, alarm_, kit_, mission_, security_};
    }

    core::Logger& log_;
    SessionSettings settings_;
    std::vector<world::Checkpoint> checkpoints_;
    std::vector<world::Terminal> terminals_;
    std::vector<world::Locker> lockers_;
    std::vector<world::Item> items_;
    std::vector<world::Lift> lifts_;
    std::vector<world::Anchor> anchors_;
    std::vector<world::Zone> zones_;
    int startMinutes_ = 0;
    world::World world_;
    ai::GuardSystem guards_; // needs world_
    Player player_;
    Health health_;
    Alarm alarm_;
    Security security_;
    Kit kit_;
    Mission mission_;
    MapTracker map_;
    HudTracker hud_;
    double seconds_ = 0.0;
    bool frozen_ = false;
    float visibility_ = 0.0f;
    bool stillStanding_ = false; // a dose this tick was not enough
    float noiseMetres_ = 0.0f;
    float gadgetNoise_ = 0.0f; // the loudest the player's tools were this tick
    std::vector<world::NoiseEvent> noises_;
    std::vector<SoundCue> cues_;
    Failure failure_ = Failure::None;
    std::optional<std::size_t> checkpoint_;
    std::optional<Snapshot> saved_; // always set once constructed
};

} // namespace ns::game
