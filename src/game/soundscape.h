#pragma once

#include "ai/alert.h"
#include "audio/mixer.h"
#include "game/session.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace ns::game {

// When the mission makes its repeating sounds (data/audio.json).
struct SoundscapeSettings {
    float walkStrideMetres = 1.0f; // ground covered per footstep
    float runStrideMetres = 1.0f;
    float crouchStrideMetres = 1.0f;
    float runVolume = 1.0f;
    float crouchVolume = 1.0f;
    float lockpickClickSeconds = 0.5f;
    float hackBeepSeconds = 0.5f;
    float heartbeatAtOrBelowHealth = 0.0f;
};

struct AudioSettings {
    audio::MixSettings mix;
    SoundscapeSettings soundscape;
};

// Throws core::ConfigError for missing or unusable fields.
AudioSettings parseAudioSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings);

// Turns what happens in a mission into sound: footsteps, doors, guards' voices, the alarm and
// the things the session reports. Walls and doors muffle, as they do for the guards.
class Soundscape {
public:
    // mixer must outlive this object. earHeight is where the line of a sound is tested.
    Soundscape(audio::Mixer& mixer, const SoundscapeSettings& settings,
               const world::SoundSettings& muffling, float earHeight);

    // Takes the mission as it is, without a sound for how it got there: at the start and
    // after going back to a checkpoint.
    void reset(const Session& session);

    // After each tick of the mission.
    void tick(const Session& session, float stepSeconds);

    // Every frame: where the ears are.
    void listen(const glm::vec3& eye, float yawDegrees);

private:
    // placed false: heard the same everywhere, such as the player's own heart.
    void play(const Session& session, audio::Sound sound, const glm::vec3& at,
              float volume = 1.0f);

    audio::Mixer& mixer_;
    SoundscapeSettings settings_;
    world::SoundSettings muffling_;
    float earHeight_;
    glm::vec3 feet_{}; // of the player, last tick
    float walked_ = 0.0f;
    float rhythm_ = 0.0f; // until the next click or beep of what the player is doing
    std::vector<world::DoorState> doors_;
    std::vector<ai::AlertState> guards_;
};

} // namespace ns::game
