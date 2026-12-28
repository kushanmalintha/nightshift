#pragma once

#include <cstddef>
#include <string_view>

namespace ns::audio {

// Every sound in the game. All are synthesized (audio/synth.h).
enum class Sound {
    FootstepConcrete,
    FootstepCarpet,
    FootstepMetal,
    FootstepGlass,
    FootstepGrass,
    FootstepGravel,
    Land,
    DoorOpen,
    DoorClose,
    Unlock,
    Lockpick,
    SwitchClick,
    Coin,
    ThrowCoin,
    DartShot,
    DartHit,
    LampBreak,
    BatonSwing,
    Takedown,
    BodyDrop,
    Locker,
    TerminalBeep,
    TerminalDone,
    GuardNotice,
    GuardAlert,
    Blow,
    SmokeBurst,
    JammerPulse,
    GrappleFire,
    SensorTrip,
    RadioCheck,
    RadioMissing,
    DogBark,
    DogGrowl,
    SleepGas,
    Alarm,     // loops
    Hum,       // loops
    Heartbeat, // loops
    Music,     // loops: the low drone under a mission
    Tension,   // loops: what rises over it while the guards are suspicious
    Count
};

inline constexpr std::size_t soundCount = static_cast<std::size_t>(Sound::Count);

// The name used in data/audio.json.
std::string_view soundName(Sound sound);

// Whether the sound is made to repeat without a gap.
bool loops(Sound sound);

// Whether the sound is turned up and down with the music rather than the effects.
bool isMusic(Sound sound);

} // namespace ns::audio
