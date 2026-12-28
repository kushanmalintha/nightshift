#include "audio/synth.h"

#include "core/rng.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

// The recipes below are the game's sound content, the way the procedural textures are its
// pictures: the numbers are pitches and lengths, not tuning values.
namespace ns::audio {
namespace {

class Builder {
public:
    Builder(int rate, float seconds, std::uint64_t seed, Sound sound)
        : rate_(static_cast<float>(rate)),
          samples_(static_cast<std::size_t>(seconds * static_cast<float>(rate)), 0.0f),
          random_(seed, static_cast<std::uint64_t>(sound) + 1u) {}

    // A tone from start, gliding from one pitch to another, dying away at `decay` per second.
    Builder& tone(float start, float seconds, float fromHertz, float toHertz, float level,
                  float decay) {
        float phase = 0.0f;
        each(start, seconds, [&](float t, float share) {
            phase += glm::two_pi<float>() * (fromHertz + (toHertz - fromHertz) * share) / rate_;
            return std::sin(phase) * level * std::exp(-decay * t);
        });
        return *this;
    }

    // Noise between two pitches (0 for no limit on that side), dying away at `decay`.
    Builder& noise(float start, float seconds, float lowHertz, float highHertz, float level,
                   float decay) {
        const float top = highHertz > 0.0f ? smoothing(highHertz) : 1.0f;
        const float bottom = lowHertz > 0.0f ? smoothing(lowHertz) : 0.0f;
        float low = 0.0f;
        float floor = 0.0f;
        each(start, seconds, [&](float t, float) {
            low += (random_.nextFloat() * 2.0f - 1.0f - low) * top;
            floor += (low - floor) * bottom;
            return (low - floor) * level * std::exp(-decay * t);
        });
        return *this;
    }

    // Fades the last part into the first, so that the sound can go round without a click.
    Builder& seamless(float seconds) {
        const auto overlap = static_cast<std::size_t>(seconds * rate_);
        const std::size_t length = samples_.size() - overlap;
        for (std::size_t i = 0; i < overlap; ++i) {
            const float share = static_cast<float>(i) / static_cast<float>(overlap);
            samples_[i] = samples_[i] * share + samples_[length + i] * (1.0f - share);
        }
        samples_.resize(length);
        return *this;
    }

    std::vector<float> take() {
        for (float& sample : samples_) {
            sample = std::clamp(sample, -1.0f, 1.0f);
        }
        return std::move(samples_);
    }

private:
    // How far a one-pole filter moves towards its input each sample, for a corner pitch.
    float smoothing(float hertz) const {
        return 1.0f - std::exp(-glm::two_pi<float>() * hertz / rate_);
    }

    // Adds wave(seconds since start, share of the way) over the span, with short ramps at
    // both ends so that nothing clicks.
    template <typename Wave>
    void each(float start, float seconds, Wave wave) {
        const auto first = static_cast<std::size_t>(start * rate_);
        const auto count = static_cast<std::size_t>(seconds * rate_);
        const float ramp = 0.003f * rate_;
        for (std::size_t i = 0; i < count && first + i < samples_.size(); ++i) {
            const float edge = std::min({1.0f, static_cast<float>(i) / ramp,
                                         static_cast<float>(count - 1 - i) / ramp});
            const auto at = static_cast<float>(i);
            samples_[first + i] +=
                wave(at / rate_, at / static_cast<float>(count)) * std::max(0.0f, edge);
        }
    }

    float rate_;
    std::vector<float> samples_;
    core::Rng random_;
};

} // namespace

std::vector<float> synthesize(Sound sound, int sampleRate, std::uint64_t seed) {
    const auto make = [&](float seconds) { return Builder(sampleRate, seconds, seed, sound); };

    switch (sound) {
    case Sound::FootstepConcrete:
        return make(0.14f).noise(0, 0.14f, 200, 2600, 0.9f, 38).tone(0, 0.08f, 110, 70, 0.4f, 40)
            .take();
    case Sound::FootstepCarpet:
        return make(0.16f).noise(0, 0.16f, 60, 700, 1.0f, 30).take();
    case Sound::FootstepMetal:
        return make(0.3f)
            .noise(0, 0.08f, 500, 5000, 0.6f, 55)
            .tone(0, 0.3f, 420, 410, 0.25f, 16)
            .tone(0, 0.3f, 1130, 1120, 0.15f, 20)
            .take();
    case Sound::FootstepGlass:
        return make(0.14f).noise(0, 0.14f, 1500, 6000, 0.6f, 40).tone(0, 0.1f, 2300, 2300, 0.15f, 35)
            .take();
    case Sound::FootstepGrass: // a soft swish
        return make(0.2f).noise(0, 0.2f, 700, 2600, 0.55f, 22).noise(0, 0.1f, 60, 300, 0.5f, 35)
            .take();
    case Sound::FootstepGravel: // small stones, one after another
        return make(0.24f)
            .noise(0.0f, 0.05f, 900, 6000, 0.9f, 60)
            .noise(0.045f, 0.05f, 1300, 7000, 0.7f, 65)
            .noise(0.095f, 0.09f, 700, 5000, 0.6f, 35)
            .noise(0, 0.2f, 100, 900, 0.5f, 25)
            .take();
    case Sound::Land:
        return make(0.3f).noise(0, 0.3f, 40, 900, 1.0f, 18).tone(0, 0.25f, 90, 45, 0.7f, 14).take();
    case Sound::DoorOpen:
        return make(0.55f)
            .noise(0, 0.5f, 250, 1400, 0.35f, 2)
            .tone(0, 0.45f, 130, 190, 0.2f, 1)
            .noise(0, 0.05f, 800, 4000, 0.6f, 60)
            .take();
    case Sound::DoorClose:
        return make(0.55f)
            .noise(0, 0.4f, 250, 1200, 0.3f, 2)
            .tone(0, 0.4f, 180, 120, 0.2f, 1)
            .noise(0.4f, 0.15f, 50, 1200, 1.0f, 30)
            .tone(0.4f, 0.14f, 100, 60, 0.6f, 25)
            .take();
    case Sound::Unlock:
        return make(0.3f)
            .noise(0, 0.04f, 1500, 7000, 0.8f, 70)
            .noise(0.14f, 0.06f, 700, 5000, 0.9f, 55)
            .tone(0.14f, 0.1f, 900, 860, 0.25f, 30)
            .take();
    case Sound::Lockpick:
        return make(0.22f)
            .noise(0, 0.02f, 2500, 8000, 0.7f, 90)
            .noise(0.09f, 0.02f, 2000, 7000, 0.5f, 90)
            .tone(0.09f, 0.05f, 2800, 2800, 0.15f, 60)
            .take();
    case Sound::SwitchClick:
        return make(0.08f).noise(0, 0.03f, 1000, 6000, 0.9f, 90).tone(0, 0.05f, 320, 300, 0.3f, 60)
            .take();
    case Sound::Coin:
        return make(0.5f)
            .tone(0, 0.3f, 3150, 3150, 0.4f, 14)
            .tone(0, 0.3f, 4720, 4720, 0.25f, 18)
            .tone(0.13f, 0.25f, 3150, 3150, 0.25f, 16)
            .tone(0.23f, 0.25f, 3180, 3180, 0.15f, 18)
            .noise(0, 0.02f, 3000, 0, 0.6f, 120)
            .take();
    case Sound::ThrowCoin:
        return make(0.18f).noise(0, 0.18f, 500, 2500, 0.5f, 10).tone(0, 0.12f, 3150, 3150, 0.1f, 30)
            .take();
    case Sound::DartShot:
        return make(0.22f).noise(0, 0.07f, 300, 5000, 1.0f, 45).tone(0, 0.2f, 600, 140, 0.4f, 18)
            .take();
    case Sound::DartHit:
        return make(0.14f).noise(0, 0.05f, 800, 5000, 0.8f, 70).tone(0, 0.1f, 240, 160, 0.5f, 30)
            .take();
    case Sound::LampBreak:
        return make(0.6f)
            .noise(0, 0.45f, 2500, 0, 0.9f, 9)
            .tone(0, 0.3f, 5200, 5100, 0.2f, 14)
            .tone(0.05f, 0.4f, 3900, 3880, 0.15f, 10)
            .noise(0.18f, 0.3f, 4000, 0, 0.4f, 14)
            .take();
    case Sound::BatonSwing:
        return make(0.2f).noise(0, 0.2f, 300, 1800, 0.7f, 12).take();
    case Sound::Takedown:
        return make(0.45f)
            .noise(0, 0.2f, 200, 1500, 0.4f, 10)
            .noise(0.22f, 0.2f, 40, 700, 1.0f, 22)
            .tone(0.22f, 0.18f, 130, 60, 0.6f, 18)
            .take();
    case Sound::BodyDrop:
        return make(0.45f).noise(0, 0.3f, 40, 500, 1.0f, 15).tone(0, 0.2f, 75, 40, 0.8f, 14)
            .noise(0.16f, 0.2f, 100, 800, 0.5f, 20)
            .take();
    case Sound::Locker:
        return make(0.6f)
            .noise(0, 0.1f, 400, 3000, 0.8f, 35)
            .tone(0, 0.4f, 260, 255, 0.3f, 9)
            .noise(0.3f, 0.1f, 300, 2500, 0.7f, 35)
            .tone(0.3f, 0.3f, 190, 186, 0.35f, 10)
            .take();
    case Sound::TerminalBeep:
        return make(0.09f).tone(0, 0.07f, 1250, 1250, 0.6f, 8).take();
    case Sound::TerminalDone:
        return make(0.36f).tone(0, 0.11f, 880, 880, 0.55f, 5).tone(0.11f, 0.11f, 1175, 1175, 0.55f, 5)
            .tone(0.22f, 0.14f, 1568, 1568, 0.55f, 8)
            .take();
    case Sound::GuardNotice: // a questioning radio tone, going up
        return make(0.34f).tone(0, 0.13f, 420, 440, 0.6f, 3).tone(0.15f, 0.18f, 520, 640, 0.6f, 4)
            .noise(0, 0.33f, 1000, 3000, 0.08f, 1)
            .take();
    case Sound::GuardAlert: // harsh and urgent
        return make(0.5f)
            .tone(0, 0.14f, 760, 760, 0.55f, 1)
            .tone(0, 0.14f, 1140, 1140, 0.3f, 1)
            .tone(0.17f, 0.3f, 990, 940, 0.55f, 3)
            .tone(0.17f, 0.3f, 1485, 1410, 0.3f, 3)
            .noise(0, 0.48f, 1200, 4000, 0.12f, 1)
            .take();
    case Sound::Blow:
        return make(0.25f).noise(0, 0.12f, 60, 1800, 1.0f, 30).tone(0, 0.2f, 120, 55, 0.8f, 18)
            .take();
    case Sound::SmokeBurst: // a pop and a long hiss
        return make(1.3f)
            .noise(0, 0.08f, 100, 2000, 1.0f, 40)
            .tone(0, 0.12f, 140, 60, 0.6f, 25)
            .noise(0.04f, 1.25f, 700, 5000, 0.4f, 2.5f)
            .take();
    case Sound::JammerPulse: // a rising electric whine
        return make(0.6f)
            .tone(0, 0.45f, 300, 2400, 0.45f, 3)
            .tone(0, 0.45f, 305, 2430, 0.3f, 3)
            .noise(0.4f, 0.18f, 1500, 6000, 0.3f, 18)
            .take();
    case Sound::GrappleFire: // the shot, the rope paying out and the hook catching
        return make(0.55f)
            .noise(0, 0.07f, 300, 3000, 0.9f, 45)
            .noise(0.05f, 0.3f, 900, 3500, 0.25f, 5)
            .tone(0.34f, 0.18f, 620, 590, 0.55f, 22)
            .tone(0.34f, 0.12f, 1570, 1540, 0.3f, 30)
            .take();
    case Sound::SensorTrip: // three quick beeps
        return make(0.45f)
            .tone(0.0f, 0.09f, 1900, 1900, 0.55f, 2)
            .tone(0.14f, 0.09f, 1900, 1900, 0.55f, 2)
            .tone(0.28f, 0.12f, 2350, 2350, 0.6f, 6)
            .take();
    case Sound::RadioCheck: // a squelch, two flat tones and a squelch
        return make(0.5f)
            .noise(0, 0.05f, 1200, 4000, 0.45f, 20)
            .tone(0.07f, 0.12f, 980, 980, 0.35f, 2)
            .tone(0.22f, 0.12f, 1310, 1310, 0.35f, 2)
            .noise(0.07f, 0.3f, 1500, 3500, 0.07f, 1)
            .noise(0.39f, 0.06f, 1200, 4000, 0.45f, 25)
            .take();
    case Sound::RadioMissing: // the same channel, calling again and again, falling
        return make(0.9f)
            .noise(0, 0.05f, 1200, 4000, 0.45f, 20)
            .tone(0.08f, 0.16f, 1310, 1310, 0.45f, 2)
            .tone(0.30f, 0.16f, 1310, 1310, 0.45f, 2)
            .tone(0.52f, 0.28f, 980, 740, 0.5f, 3)
            .noise(0.08f, 0.7f, 1500, 3500, 0.08f, 1)
            .take();
    case Sound::DogBark: // two short barks, falling
        return make(0.55f)
            .tone(0.0f, 0.13f, 620, 330, 0.7f, 12)
            .tone(0.0f, 0.13f, 930, 500, 0.35f, 14)
            .noise(0.0f, 0.12f, 500, 3500, 0.6f, 22)
            .tone(0.24f, 0.16f, 560, 280, 0.75f, 11)
            .tone(0.24f, 0.16f, 840, 420, 0.35f, 13)
            .noise(0.24f, 0.15f, 500, 3000, 0.6f, 20)
            .take();
    case Sound::DogGrowl: // low and rough
        return make(0.9f)
            .tone(0, 0.85f, 92, 104, 0.6f, 1.5f)
            .tone(0, 0.85f, 137, 151, 0.35f, 2)
            .noise(0, 0.85f, 60, 420, 0.7f, 1.5f)
            .take();
    case Sound::SleepGas: // a long soft hiss
        return make(1.8f)
            .noise(0, 0.05f, 300, 2000, 0.6f, 40)
            .noise(0.02f, 1.75f, 2000, 7000, 0.35f, 1.6f)
            .take();
    case Sound::Alarm: // two tones, a second round, whole cycles in each half
        return make(1.0f)
            .tone(0.0f, 0.5f, 700, 700, 0.5f, 0)
            .tone(0.0f, 0.5f, 1400, 1400, 0.15f, 0)
            .tone(0.5f, 0.5f, 560, 560, 0.5f, 0)
            .tone(0.5f, 0.5f, 1120, 1120, 0.15f, 0)
            .take();
    case Sound::Hum: // ventilation and mains
        return make(3.5f)
            .noise(0, 3.5f, 30, 180, 0.9f, 0)
            .tone(0, 3.5f, 50, 50, 0.16f, 0)
            .tone(0, 3.5f, 100, 100, 0.08f, 0)
            .tone(0, 3.5f, 150, 150, 0.04f, 0)
            .seamless(0.5f)
            .take();
    case Sound::Heartbeat:
        return make(0.9f).tone(0.0f, 0.16f, 70, 45, 0.9f, 20).tone(0.22f, 0.16f, 62, 40, 0.65f, 22)
            .take();
    case Sound::Music: { // a low drone, swelling slowly: whole cycles in its eight seconds
        return make(8.5f)
            .tone(0, 8.5f, 55, 55, 0.34f, 0)
            .tone(0, 8.5f, 55.25f, 55.25f, 0.24f, 0)
            .tone(0, 8.5f, 82.5f, 82.5f, 0.12f, 0)
            .tone(0, 8.5f, 110.125f, 110.125f, 0.08f, 0)
            .seamless(0.5f)
            .take();
    }
    case Sound::Tension: { // a slow pulse under two notes that rub
        Builder pulse = make(8.5f);
        for (int i = 0; i < 17; ++i) {
            pulse.tone(0.5f * static_cast<float>(i), 0.4f, 70, 65, 0.6f, 9);
        }
        return pulse.tone(0, 8.5f, 233, 233, 0.07f, 0)
            .tone(0, 8.5f, 247, 247, 0.07f, 0)
            .seamless(0.5f)
            .take();
    }
    case Sound::Count: break;
    }
    return {};
}

} // namespace ns::audio
