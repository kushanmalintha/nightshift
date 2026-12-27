#pragma once

#include "ai/guard_system.h"
#include "audio/sound.h"
#include "core/log.h"
#include "game/alarm.h"
#include "game/coins.h"
#include "game/gadget_config.h"
#include "game/health.h"
#include "game/hud_state.h"
#include "game/interaction.h"
#include "game/inventory.h"
#include "game/noise.h"
#include "game/player.h"
#include "world/level.h"
#include "world/noise_event.h"
#include "world/world.h"

#include <optional>
#include <span>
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
};

// The player's tools and what has been done with them.
struct Kit {
    Inventory inventory;
    Gadget selected = Gadget::Baton;
    float cooldown = 0.0f; // until the next gadget use
    float cooldownFull = 0.0f;
    std::vector<Coin> coins; // in the air
    std::vector<bool> usedTerminals;
    std::vector<bool> fullLockers;
    std::optional<std::size_t> carried; // the guard whose body is being carried
    std::optional<Busy> busy;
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
    // the mission has failed.
    void tick(const TickInput& input, float stepSeconds);

    // Goes back to the last checkpoint, with the world as it was there.
    void restart();

    // Applied at once, every frame.
    void turn(const CameraSettings& camera, float dx, float dy) { player_.turn(camera, dx, dy); }

    const world::World& world() const { return world_; }
    const ai::GuardSystem& guards() const { return guards_; }
    const Player& player() const { return player_; }
    const Health& health() const { return health_; }
    const Alarm& alarm() const { return alarm_; }
    const Kit& kit() const { return kit_; }
    std::span<const world::Terminal> terminals() const { return terminals_; }
    Failure failure() const { return failure_; }
    // The last checkpoint reached, as an index into the level's; none before the first.
    std::optional<std::size_t> checkpoint() const { return checkpoint_; }

    // What the interaction key would do now.
    Interaction interaction() const;

    world::Pose pose() const;
    float visibility() const { return visibility_; } // this tick, 0 to 100
    float noiseMetres() const { return noiseMetres_; }
    std::span<const world::NoiseEvent> noises() const { return noises_; } // made this tick
    std::span<const SoundCue> cues() const { return cues_; }              // of this tick

    // Everything for the HUD but the rings over the guards, which need a camera.
    HudState hud() const;

private:
    struct Snapshot {
        world::World world;
        std::vector<ai::Guard> guards;
        Player player;
        Health health;
        Alarm alarm;
        Kit kit;
    };

    // session_tools.cpp: interactions and gadgets.
    void act(const TickInput& input);
    void perform(const Interaction& what);
    void useGadget();
    void shootDart();
    void throwCoin();
    void updateBusy(const TickInput& input, float stepSeconds);
    void finish(const Interaction& what);
    void updateCoins(float stepSeconds);
    void makeNoise(const glm::vec3& at, float radius, world::NoiseSource source);
    void cue(audio::Sound sound, const glm::vec3& at) { cues_.push_back({sound, at}); }
    std::vector<ai::BodyTarget> bodies() const; // lying where a guard could see them

    void sense(); // visibility and noise of the player
    void lightGuards();
    void updateMission(float stepSeconds, bool& checkpointReached);
    bool reachCheckpoint();
    Snapshot snapshot() const { return {world_, guards_.save(), player_, health_, alarm_, kit_}; }

    core::Logger& log_;
    SessionSettings settings_;
    std::vector<world::Checkpoint> checkpoints_;
    std::vector<world::Terminal> terminals_;
    std::vector<world::Locker> lockers_;
    world::World world_;
    ai::GuardSystem guards_; // needs world_
    Player player_;
    Health health_;
    Alarm alarm_;
    Kit kit_;
    HudTracker hud_;
    bool frozen_ = false;
    float visibility_ = 0.0f;
    float noiseMetres_ = 0.0f;
    float gadgetNoise_ = 0.0f; // the loudest the player's tools were this tick
    std::vector<world::NoiseEvent> noises_;
    std::vector<SoundCue> cues_;
    Failure failure_ = Failure::None;
    std::optional<std::size_t> checkpoint_;
    std::optional<Snapshot> saved_; // always set once constructed
};

} // namespace ns::game
