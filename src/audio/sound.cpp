#include "audio/sound.h"

#include <array>

namespace ns::audio {

std::string_view soundName(Sound sound) {
    static constexpr std::array<std::string_view, soundCount> names{
        "footstepConcrete", "footstepCarpet", "footstepMetal", "footstepGlass", "footstepGrass",
        "footstepGravel", "land", "doorOpen", "doorClose", "unlock", "lockpick", "switchClick",
        "coin", "throwCoin", "dartShot", "dartHit", "lampBreak", "batonSwing", "takedown",
        "bodyDrop", "locker", "terminalBeep", "terminalDone", "guardNotice", "guardAlert",
        "blow", "smokeBurst", "jammerPulse", "grappleFire", "sensorTrip", "radioCheck",
        "radioMissing", "dogBark", "dogGrowl", "sleepGas", "alarm", "hum", "heartbeat",
        "music", "tension"};
    const auto index = static_cast<std::size_t>(sound);
    return index < soundCount ? names[index] : std::string_view{};
}

bool loops(Sound sound) {
    return sound == Sound::Alarm || sound == Sound::Hum || sound == Sound::Heartbeat ||
           isMusic(sound);
}

bool isMusic(Sound sound) {
    return sound == Sound::Music || sound == Sound::Tension;
}

} // namespace ns::audio
