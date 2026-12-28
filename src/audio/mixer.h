#pragma once

#include "audio/sound.h"
#include "audio/spatial.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ns::audio {

struct SoundLevel {
    float volume = 1.0f;
    float rangeMetres = 0.0f; // where a placed sound can no longer be heard; 0: everywhere
};

// How sounds are mixed (data/audio.json).
struct MixSettings {
    float masterVolume = 1.0f;
    float fullVolumeMetres = 1.0f;  // nearer than this is no louder
    float occlusionStrength = 0.0f; // how much of what walls take off is heard as quieter
    float muffledHertz = 1000.0f;   // the low-pass corner for a fully occluded sound
    std::array<SoundLevel, soundCount> sounds{};
};

// Reads the parts of data/audio.json that shape the mix into settings. The caller reads the
// version and the rest. Throws core::ConfigError for missing or unusable fields.
MixSettings parseMixSettings(const nlohmann::json& json, const std::string& fileName,
                             std::vector<std::string>& warnings);

// One thing to be heard.
struct Play {
    Sound sound = Sound::Count;
    std::optional<glm::vec3> position; // none: everywhere alike
    float volume = 1.0f;               // on top of the sound's own
    float occlusion = 0.0f;            // 0 nothing in the way, 1 all of it lost
};

// Adds up the sounds playing into stereo samples. The audio device calls render from its own
// thread; everything else is called from the game.
class Mixer {
public:
    Mixer(int sampleRate, const MixSettings& settings, std::uint64_t seed);

    void setListener(const Listener& listener);

    // The player's own volumes, 0 to 1, over those of the settings. They change what is
    // heard, not what counts as within earshot.
    void setVolumes(float master, float effects, float music);

    // A sound that could not be heard from where the listener is now is not started. True
    // if it was.
    bool play(const Play& play);
    // Starts a repeating sound if it is not going, or stops it, and sets how loud it is.
    void setLoop(Sound sound, bool on, float volume = 1.0f);
    void stopAll();

    // Fills interleaved left and right samples.
    void render(std::span<float> stereo);

    int sampleRate() const { return sampleRate_; }
    std::size_t voiceCount() const;
    float peak() const; // the loudest sample rendered so far

private:
    struct Voice {
        Play play;
        std::size_t at = 0;    // the next sample
        float filtered = 0.0f; // of the low-pass
    };

    // What each ear gets of a voice, from where the listener is now.
    StereoGain gainOf(const Play& play) const;

    int sampleRate_;
    MixSettings settings_;
    std::array<std::vector<float>, soundCount> samples_; // never change once built
    mutable std::mutex mutex_;                           // guards what follows
    Listener listener_;
    float master_ = 1.0f;
    float effects_ = 1.0f;
    float music_ = 1.0f;
    std::vector<Voice> voices_;
    float peak_ = 0.0f;
};

} // namespace ns::audio
