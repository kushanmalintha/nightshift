#include "audio/mixer.h"

#include "audio/synth.h"
#include "core/json_reader.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ns::audio {
namespace {

// More than this at once is noise: the oldest one-off sound gives way.
constexpr std::size_t mostVoices = 32;

} // namespace

MixSettings parseMixSettings(const nlohmann::json& json, const std::string& fileName,
                             std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    const auto read = [](core::JsonObject& object, const char* key, double min, double max) {
        return static_cast<float>(object.number(key, min, max));
    };

    MixSettings settings;
    settings.masterVolume = read(root, "masterVolume", 0.0, 1.0);
    settings.fullVolumeMetres = read(root, "fullVolumeMetres", 0.1, 100.0);
    auto occlusion = root.object("occlusion");
    settings.occlusionStrength = read(occlusion, "strength", 0.0, 1.0);
    settings.muffledHertz = read(occlusion, "muffledHertz", 50.0, 20000.0);
    occlusion.finish();

    auto sounds = root.object("sounds");
    for (std::size_t i = 0; i < soundCount; ++i) {
        auto item = sounds.object(soundName(static_cast<Sound>(i)));
        settings.sounds[i].volume = read(item, "volume", 0.0, 2.0);
        settings.sounds[i].rangeMetres = read(item, "rangeMetres", 0.0, 1000.0);
        item.finish();
    }
    sounds.finish();
    // Read by the game.
    root.ignore({"version", "footsteps", "rhythm", "heartbeatAtOrBelowHealth", "music",
                 "subtitles"});
    root.finish();
    return settings;
}

Mixer::Mixer(int sampleRate, const MixSettings& settings, std::uint64_t seed)
    : sampleRate_(sampleRate), settings_(settings) {
    for (std::size_t i = 0; i < soundCount; ++i) {
        samples_[i] = synthesize(static_cast<Sound>(i), sampleRate, seed);
    }
}

void Mixer::setListener(const Listener& listener) {
    const std::lock_guard lock(mutex_);
    listener_ = listener;
}

StereoGain Mixer::gainOf(const Play& play) const {
    const SoundLevel& level = settings_.sounds[static_cast<std::size_t>(play.sound)];
    float gain = settings_.masterVolume * level.volume * play.volume *
                 (1.0f - settings_.occlusionStrength * std::clamp(play.occlusion, 0.0f, 1.0f));
    if (!play.position || level.rangeMetres <= 0.0f) {
        return {gain, gain};
    }
    gain *= distanceGain(glm::distance(*play.position, listener_.position),
                         settings_.fullVolumeMetres, level.rangeMetres);
    const StereoGain pan = panGain(listener_, *play.position);
    return {gain * pan.left, gain * pan.right};
}

void Mixer::setVolumes(float master, float effects, float music) {
    const std::lock_guard lock(mutex_);
    master_ = std::clamp(master, 0.0f, 1.0f);
    effects_ = std::clamp(effects, 0.0f, 1.0f);
    music_ = std::clamp(music, 0.0f, 1.0f);
}

bool Mixer::play(const Play& play) {
    if (play.sound >= Sound::Count) {
        return false;
    }
    const std::lock_guard lock(mutex_);
    const StereoGain gain = gainOf(play);
    if (gain.left <= 0.0f && gain.right <= 0.0f) {
        return false;
    }
    if (voices_.size() >= mostVoices) {
        const auto oldest = std::find_if(voices_.begin(), voices_.end(), [](const Voice& voice) {
            return !loops(voice.play.sound);
        });
        if (oldest != voices_.end()) {
            voices_.erase(oldest);
        }
    }
    voices_.push_back({play});
    return true;
}

void Mixer::setLoop(Sound sound, bool on, float volume) {
    const std::lock_guard lock(mutex_);
    const auto found = std::find_if(voices_.begin(), voices_.end(), [sound](const Voice& voice) {
        return voice.play.sound == sound;
    });
    if (on && found == voices_.end()) {
        voices_.push_back({{sound, std::nullopt, volume}});
    } else if (!on && found != voices_.end()) {
        voices_.erase(found);
    } else if (on) {
        found->play.volume = volume;
    }
}

void Mixer::stopAll() {
    const std::lock_guard lock(mutex_);
    voices_.clear();
}

void Mixer::render(std::span<float> stereo) {
    std::fill(stereo.begin(), stereo.end(), 0.0f);
    const std::size_t frames = stereo.size() / 2;

    const std::lock_guard lock(mutex_);
    for (Voice& voice : voices_) {
        const auto& samples = samples_[static_cast<std::size_t>(voice.play.sound)];
        const bool repeats = loops(voice.play.sound);
        StereoGain gain = gainOf(voice.play);
        const float chosen = master_ * (isMusic(voice.play.sound) ? music_ : effects_);
        gain.left *= chosen;
        gain.right *= chosen;
        // A one-pole low-pass, further closed the more is in the way.
        const float closed = 1.0f - std::exp(-glm::two_pi<float>() * settings_.muffledHertz /
                                             static_cast<float>(sampleRate_));
        const float open = std::clamp(voice.play.occlusion, 0.0f, 1.0f);
        const float blend = 1.0f + (closed - 1.0f) * open;

        for (std::size_t frame = 0; frame < frames; ++frame) {
            if (voice.at >= samples.size()) {
                if (!repeats || samples.empty()) {
                    break;
                }
                voice.at = 0;
            }
            voice.filtered += (samples[voice.at++] - voice.filtered) * blend;
            stereo[frame * 2] += voice.filtered * gain.left;
            stereo[frame * 2 + 1] += voice.filtered * gain.right;
        }
    }
    std::erase_if(voices_, [this](const Voice& voice) {
        return !loops(voice.play.sound) &&
               voice.at >= samples_[static_cast<std::size_t>(voice.play.sound)].size();
    });

    for (float& sample : stereo) {
        sample = std::clamp(sample, -1.0f, 1.0f);
        peak_ = std::max(peak_, std::abs(sample));
    }
}

std::size_t Mixer::voiceCount() const {
    const std::lock_guard lock(mutex_);
    return voices_.size();
}

float Mixer::peak() const {
    const std::lock_guard lock(mutex_);
    return peak_;
}

} // namespace ns::audio
