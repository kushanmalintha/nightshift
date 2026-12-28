// Sounds are made in code, come from a side and fade with distance. No audio device is used.
#include "audio/mixer.h"
#include "audio/synth.h"
#include "game/soundscape.h"
#include "scene.h"

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

using namespace ns;
using namespace ns::test;
using audio::Sound;

namespace {

constexpr int rate = 48000;

game::AudioSettings shippedAudio() {
    std::vector<std::string> warnings;
    const auto settings =
        game::parseAudioSettings(shippedJson("audio.json"), "audio.json", warnings);
    CHECK(warnings.empty());
    return settings;
}

// How loud each ear is over the next part of a second.
struct Ears {
    float left = 0.0f;
    float right = 0.0f;
    float roughness = 0.0f; // the change from sample to sample: high tones
};

Ears listen(audio::Mixer& mixer, float seconds = 0.6f) {
    std::vector<float> samples(static_cast<std::size_t>(seconds * rate) * 2);
    mixer.render(samples);
    Ears ears;
    for (std::size_t i = 0; i < samples.size(); i += 2) {
        ears.left += samples[i] * samples[i];
        ears.right += samples[i + 1] * samples[i + 1];
        if (i >= 2) {
            const float change = samples[i] - samples[i - 2];
            ears.roughness += change * change;
        }
    }
    return ears;
}

Ears coinAt(const glm::vec3& at, float occlusion = 0.0f) {
    audio::Mixer mixer(rate, shippedAudio().mix, 1);
    mixer.play({Sound::Coin, at, 1.0f, occlusion});
    return listen(mixer);
}

} // namespace

TEST_CASE("every sound is synthesized, within range and the same each time") {
    for (std::size_t i = 0; i < audio::soundCount; ++i) {
        const auto sound = static_cast<Sound>(i);
        CAPTURE(audio::soundName(sound));
        const std::vector<float> samples = audio::synthesize(sound, rate, 7);
        REQUIRE(samples.size() > 100);
        float loudest = 0.0f;
        bool inRange = true;
        for (const float sample : samples) {
            loudest = std::max(loudest, std::abs(sample));
            inRange = inRange && sample >= -1.0f && sample <= 1.0f;
        }
        CHECK(inRange);
        CHECK(loudest > 0.05f);
        CHECK(samples == audio::synthesize(sound, rate, 7));
    }
}

TEST_CASE("distance takes a sound down to nothing at its range") {
    CHECK(audio::distanceGain(0.5f, 1.5f, 20.0f) == 1.0f);
    float last = 1.0f;
    for (float metres = 2.0f; metres < 20.0f; metres += 2.0f) {
        const float gain = audio::distanceGain(metres, 1.5f, 20.0f);
        CHECK(gain < last);
        CHECK(gain > 0.0f);
        last = gain;
    }
    CHECK(audio::distanceGain(20.0f, 1.5f, 20.0f) == 0.0f);
}

TEST_CASE("a sound comes from the side it is on") {
    // The listener faces +Z, so its right is -X.
    const audio::Listener listener{{0, 0, 0}, 0.0f};
    const audio::StereoGain right = audio::panGain(listener, {-5, 0, 0});
    CHECK(right.right > 0.9f);
    CHECK(right.left < 0.1f);
    const audio::StereoGain ahead = audio::panGain(listener, {0, 0, 5});
    CHECK(ahead.left == doctest::Approx(ahead.right));

    const Ears ears = coinAt({-4, 0, 0});
    CHECK(ears.right > ears.left * 10.0f);
}

TEST_CASE("a nearer sound is louder, and one out of range is silent") {
    const Ears near = coinAt({0, 0, 3});
    const Ears far = coinAt({0, 0, 12});
    CHECK(near.left > far.left * 2.0f);
    CHECK(far.left > 0.0f);
    CHECK(coinAt({0, 0, 25}).left == 0.0f);
}

TEST_CASE("a sound through a wall is quieter and duller") {
    const Ears open = coinAt({0, 0, 4});
    const Ears walled = coinAt({0, 0, 4}, 1.0f);
    CHECK(walled.left < open.left);
    CHECK(walled.roughness / walled.left < open.roughness / open.left);
}

TEST_CASE("a sound ends by itself, a loop goes on until stopped") {
    audio::Mixer mixer(rate, shippedAudio().mix, 1);
    mixer.play({Sound::Coin});
    mixer.setLoop(Sound::Alarm, true);
    mixer.setLoop(Sound::Alarm, true); // once is enough
    CHECK(mixer.voiceCount() == 2);
    listen(mixer, 2.0f);
    CHECK(mixer.voiceCount() == 1);
    CHECK(listen(mixer).left > 0.0f);
    mixer.setLoop(Sound::Alarm, false);
    CHECK(mixer.voiceCount() == 0);
    CHECK(mixer.peak() <= 1.0f);
}

TEST_CASE("audio settings need every sound and a known version") {
    std::vector<std::string> warnings;
    auto json = shippedJson("audio.json");
    json["sounds"].erase("coin");
    CHECK_THROWS_AS(game::parseAudioSettings(json, "audio.json", warnings), core::ConfigError);
    json = shippedJson("audio.json");
    json["version"] = 3;
    CHECK_THROWS_AS(game::parseAudioSettings(json, "audio.json", warnings), core::ConfigError);
}

TEST_CASE("a mission hums, steps, and opens doors out loud") {
    std::ostringstream logged;
    core::Logger log{&logged};
    game::SessionSettings settings;
    settings.player = shippedPlayer();
    settings.noise = shippedNoise();
    settings.guards = shippedGuards();
    settings.gadgets = shippedGadgets();

    world::Level level = openLevel();
    level.guards.clear();
    level.entryPoints = {{"e1", "start", {0, 0, 0}, 0.0f}};
    level.doors = {{"door", {0, 1.1f, 1.5f}, {1.4f, 2.2f, 0.15f}, false}};
    game::Session session(level, settings, log);

    const game::AudioSettings audioSettings = shippedAudio();
    audio::Mixer mixer(rate, audioSettings.mix, 1);
    game::Soundscape soundscape(mixer, audioSettings.soundscape, settings.noise.sound, 1.65f);
    soundscape.reset(session);
    soundscape.listen(session.player().eyePosition(1.0f), 0.0f);
    CHECK(mixer.voiceCount() == 2); // the hum and the music

    session.tick({game::PlayerInput{}, true, true, false, std::nullopt}, test::tick);
    soundscape.tick(session, test::tick);
    CHECK(mixer.voiceCount() == 3); // the door

    listen(mixer, 2.0f);
    CHECK(mixer.voiceCount() == 2);
    int most = 0;
    for (int i = 0; i < 40; ++i) { // walking, long enough for a step
        session.tick({game::PlayerInput{-1.0f}, false, false, false, std::nullopt}, test::tick);
        soundscape.tick(session, test::tick);
        most = std::max(most, static_cast<int>(mixer.voiceCount()));
    }
    CHECK(most >= 3);
    CHECK(soundscape.subtitles().empty()); // a door needs no words
}

TEST_CASE("the player's volumes turn down what is heard, by kind") {
    const auto loudness = [](float master, float effects, float music, Sound sound) {
        audio::Mixer mixer(rate, shippedAudio().mix, 1);
        mixer.setVolumes(master, effects, music);
        if (audio::loops(sound)) {
            mixer.setLoop(sound, true);
        } else {
            CHECK(mixer.play({sound})); // within earshot whatever the volumes are
        }
        return listen(mixer, 0.3f).left;
    };
    CHECK(loudness(1, 1, 1, Sound::Coin) > loudness(1, 0.5f, 1, Sound::Coin));
    CHECK(loudness(1, 0, 1, Sound::Coin) == 0.0f);
    CHECK(loudness(1, 1, 0, Sound::Coin) > 0.0f);
    CHECK(loudness(1, 1, 0, Sound::Music) == 0.0f);
    CHECK(loudness(1, 0, 1, Sound::Music) > 0.0f);
    CHECK(loudness(0, 1, 1, Sound::Music) == 0.0f);
}

TEST_CASE("a sound with no range is heard wherever it is put") {
    // The call for a missing guard is played at the player's own head.
    audio::Mixer mixer(rate, shippedAudio().mix, 1);
    CHECK(mixer.play({Sound::RadioMissing, glm::vec3(30.0f, 0.0f, 0.0f)}));
    CHECK(listen(mixer).left > 0.0f);
}

TEST_CASE("a loop's volume can be changed while it goes") {
    audio::Mixer mixer(rate, shippedAudio().mix, 1);
    mixer.setLoop(Sound::Tension, true, 0.2f);
    const float quiet = listen(mixer, 1.0f).left;
    mixer.setLoop(Sound::Tension, true, 1.0f);
    CHECK(mixer.voiceCount() == 1);
    CHECK(listen(mixer, 1.0f).left > quiet * 4.0f);
}
