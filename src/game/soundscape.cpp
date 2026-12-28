#include "game/soundscape.h"

#include "ai/senses.h"
#include "core/json_reader.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ns::game {
namespace {

audio::Sound footstepOn(std::optional<world::Material> surface) {
    switch (surface.value_or(world::Material::Concrete)) {
    case world::Material::Carpet: return audio::Sound::FootstepCarpet;
    case world::Material::Metal: return audio::Sound::FootstepMetal;
    case world::Material::Glass: return audio::Sound::FootstepGlass;
    case world::Material::Grass: return audio::Sound::FootstepGrass;
    case world::Material::Gravel: return audio::Sound::FootstepGravel;
    case world::Material::Concrete:
    case world::Material::Polished: // stone, as concrete
    case world::Material::Count: break;
    }
    return audio::Sound::FootstepConcrete;
}

// The sounds a player should not miss for want of hearing them.
std::optional<Caption> captionFor(audio::Sound sound) {
    switch (sound) {
    case audio::Sound::RadioCheck: return Caption::RadioCheck;
    case audio::Sound::RadioMissing: return Caption::RadioMissing;
    case audio::Sound::SensorTrip: return Caption::SensorTrip;
    case audio::Sound::DogBark: return Caption::DogBark;
    case audio::Sound::DogGrowl: return Caption::DogGrowl;
    case audio::Sound::GuardNotice: return Caption::GuardNotice;
    case audio::Sound::GuardAlert: return Caption::GuardAlert;
    default: return std::nullopt;
    }
}

bool opening(world::DoorState state) {
    return state == world::DoorState::Opening || state == world::DoorState::Open;
}

} // namespace

AudioSettings parseAudioSettings(const nlohmann::json& json, const std::string& fileName,
                                 std::vector<std::string>& warnings) {
    core::JsonObject root(json, fileName, "", warnings);
    if (const int version = root.integer("version", 0, 1000000); version != 2) {
        throw core::ConfigError(
            std::format("{}: version: expected 2, found {}", fileName, version));
    }
    const auto read = [](core::JsonObject& object, const char* key, double min, double max) {
        return static_cast<float>(object.number(key, min, max));
    };
    AudioSettings settings;
    SoundscapeSettings& scape = settings.soundscape;

    auto steps = root.object("footsteps");
    scape.walkStrideMetres = read(steps, "walkStrideMetres", 0.2, 5.0);
    scape.runStrideMetres = read(steps, "runStrideMetres", 0.2, 5.0);
    scape.crouchStrideMetres = read(steps, "crouchStrideMetres", 0.2, 5.0);
    scape.runVolume = read(steps, "runVolume", 0.0, 4.0);
    scape.crouchVolume = read(steps, "crouchVolume", 0.0, 4.0);
    steps.finish();

    auto rhythm = root.object("rhythm");
    scape.lockpickClickSeconds = read(rhythm, "lockpickClickSeconds", 0.05, 10.0);
    scape.hackBeepSeconds = read(rhythm, "hackBeepSeconds", 0.05, 10.0);
    rhythm.finish();
    scape.heartbeatAtOrBelowHealth = read(root, "heartbeatAtOrBelowHealth", 0.0, 10000.0);

    auto music = root.object("music");
    scape.suspiciousMusicLevel = read(music, "suspiciousLevel", 0.0, 1.0);
    scape.musicRiseSeconds = read(music, "riseSeconds", 0.05, 60.0);
    scape.musicFallSeconds = read(music, "fallSeconds", 0.05, 60.0);
    music.finish();

    auto subtitles = root.object("subtitles");
    scape.subtitleSeconds = read(subtitles, "seconds", 0.5, 30.0);
    scape.subtitleLines = subtitles.integer("lines", 1, 6);
    subtitles.finish();
    root.ignore({"masterVolume", "fullVolumeMetres", "occlusion", "sounds"}); // the mix
    root.finish();

    settings.mix = audio::parseMixSettings(json, fileName, warnings);
    return settings;
}

Soundscape::Soundscape(audio::Mixer& mixer, const SoundscapeSettings& settings,
                       const world::SoundSettings& muffling, float earHeight)
    : mixer_(mixer),
      settings_(settings),
      muffling_(muffling),
      earHeight_(earHeight),
      subtitles_(settings.subtitleSeconds, static_cast<std::size_t>(settings.subtitleLines)) {}

void Soundscape::reset(const Session& session) {
    mixer_.stopAll();
    feet_ = session.player().feet();
    walked_ = 0.0f;
    rhythm_ = 0.0f;
    doors_.clear();
    for (std::size_t i = 0; i < session.world().doorCount(); ++i) {
        doors_.push_back(session.world().doorState(i));
    }
    guards_.clear();
    for (const ai::Guard& guard : session.guards().guards()) {
        guards_.push_back(guard.state());
    }
    tension_ = 0.0f;
    subtitles_.clear();
    mixer_.setLoop(audio::Sound::Hum, true);
    mixer_.setLoop(audio::Sound::Music, true);
}

void Soundscape::listen(const glm::vec3& eye, float yawDegrees) {
    mixer_.setListener({eye, yawDegrees});
}

void Soundscape::play(const Session& session, audio::Sound sound, const glm::vec3& at,
                      float volume) {
    // Muffled by whatever stands between, along a line at head height.
    const float floor = session.player().feet().y;
    const float share =
        ai::soundShare(session.world(), muffling_, {at.x, floor, at.z},
                       session.player().feet(), earHeight_);
    if (!mixer_.play({sound, at, volume, 1.0f - share})) {
        return;
    }
    if (const auto caption = captionFor(sound)) {
        const Player& player = session.player();
        subtitles_.add(*caption, sideOf(player.feet(), player.look().yawDegrees(), at));
    }
}

void Soundscape::tick(const Session& session, float stepSeconds) {
    const world::World& world = session.world();
    const Player& player = session.player();
    subtitles_.update(stepSeconds);

    // The player's own steps.
    const glm::vec3 feet = player.feet();
    const float moved = std::hypot(feet.x - feet_.x, feet.z - feet_.z);
    feet_ = feet;
    if (player.landed()) {
        mixer_.play({audio::Sound::Land, feet});
        walked_ = 0.0f;
    } else if (player.onGround() && player.moving()) {
        const bool crouched = player.crouched();
        const bool running = player.running();
        walked_ += moved;
        const float stride = crouched  ? settings_.crouchStrideMetres
                             : running ? settings_.runStrideMetres
                                       : settings_.walkStrideMetres;
        if (walked_ >= stride) {
            walked_ -= stride;
            const float volume = crouched  ? settings_.crouchVolume
                                 : running ? settings_.runVolume
                                           : 1.0f;
            mixer_.play({footstepOn(world.surfaceUnder(feet)), feet, volume});
        }
    }

    // Doors, whoever used them.
    for (std::size_t i = 0; i < doors_.size() && i < world.doorCount(); ++i) {
        const world::DoorState state = world.doorState(i);
        if (opening(state) != opening(doors_[i])) {
            const world::Aabb doorway = world.doorway(i);
            play(session, opening(state) ? audio::Sound::DoorOpen : audio::Sound::DoorClose,
                 (doorway.min + doorway.max) * 0.5f);
        }
        doors_[i] = state;
    }

    // The guards: their steps, and their voices when something catches their attention.
    const auto guards = session.guards().guards();
    guards_.resize(guards.size(), ai::AlertState::Calm); // reinforcements arrive calm
    for (std::size_t i = 0; i < guards.size(); ++i) {
        const ai::Guard& guard = guards[i];
        const glm::vec3 at = guard.capsule().feet;
        constexpr float pawVolume = 0.35f; // of a guard's step
        if (guard.stepped()) {
            play(session, footstepOn(world.surfaceUnder(at)), at, guard.dog() ? pawVolume : 1.0f);
        }
        const ai::AlertState state = guard.state();
        if (state != guards_[i]) {
            const glm::vec3 mouth = at + glm::vec3(0.0f, guard.type().vision.eyeHeight, 0.0f);
            // A dog that has seen somebody barks, which the session reports.
            if (state == ai::AlertState::Alert && !guard.dog()) {
                play(session, audio::Sound::GuardAlert, mouth);
            } else if (state == ai::AlertState::Suspicious) {
                play(session, guard.dog() ? audio::Sound::DogGrowl : audio::Sound::GuardNotice,
                     mouth);
            }
            guards_[i] = state;
        }
    }

    for (const SoundCue& cue : session.cues()) {
        play(session, cue.sound, cue.position);
    }

    // The clicks of a lock being picked and the beeps of a screen being hacked.
    const auto& busy = session.kit().busy;
    if (busy && isHeld(busy->what.action)) {
        rhythm_ -= stepSeconds;
        if (rhythm_ <= 0.0f) {
            const bool hacking = busy->what.action == Action::HackTerminal;
            rhythm_ = hacking ? settings_.hackBeepSeconds : settings_.lockpickClickSeconds;
            mixer_.play({hacking ? audio::Sound::TerminalBeep : audio::Sound::Lockpick, feet});
        }
    } else {
        rhythm_ = 0.0f;
    }

    // What goes on and on. All of it stops with the mission.
    const bool going = session.failure() == Failure::None;
    mixer_.setLoop(audio::Sound::Hum, going);
    mixer_.setLoop(audio::Sound::Alarm, going && session.alarm().ringing());
    mixer_.setLoop(audio::Sound::Heartbeat,
                   going && session.health().value() <= settings_.heartbeatAtOrBelowHealth);
    if (going && session.alarm().ringing()) {
        subtitles_.add(Caption::Alarm, Side::None);
    }

    // The music: the drone always, and the tension over it as the guards grow suspicious.
    const SecurityStatus status = session.hud().status;
    const float wanted = status == SecurityStatus::Spotted || status == SecurityStatus::Lockdown
                             ? 1.0f
                         : status == SecurityStatus::Undetected ? 0.0f
                                                                : settings_.suspiciousMusicLevel;
    tension_ = wanted > tension_
                   ? std::min(wanted, tension_ + stepSeconds / settings_.musicRiseSeconds)
                   : std::max(wanted, tension_ - stepSeconds / settings_.musicFallSeconds);
    mixer_.setLoop(audio::Sound::Music, going);
    mixer_.setLoop(audio::Sound::Tension, going && tension_ > 0.0f, tension_);
}

} // namespace ns::game
