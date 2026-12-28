#pragma once

#include <glm/vec3.hpp>

namespace ns::world {

enum class NoiseSource { CrouchWalk, Walk, Run, Landing, Coin, Dart, Lockpick, Lift, Smoke, Grapple, Gas };

inline const char* noiseSourceName(NoiseSource source) {
    switch (source) {
    case NoiseSource::CrouchWalk: return "crouch-walk";
    case NoiseSource::Walk: return "walk";
    case NoiseSource::Run: return "run";
    case NoiseSource::Landing: return "landing";
    case NoiseSource::Coin: return "coin";
    case NoiseSource::Dart: return "dart pistol";
    case NoiseSource::Lockpick: return "lockpick";
    case NoiseSource::Lift: return "lift";
    case NoiseSource::Smoke: return "smoke bomb";
    case NoiseSource::Grapple: return "grappling hook";
    case NoiseSource::Gas: return "sleep grenade";
    }
    return "";
}

// Something that can be heard during one tick.
struct NoiseEvent {
    glm::vec3 position{}; // on the floor
    float radius = 0.0f;  // in the open, floor surface included
    NoiseSource source = NoiseSource::Walk;
};

// How solids cut the radius of a noise (data/noise.json).
struct SoundSettings {
    float closedDoorMultiplier = 1.0f;   // for each closed door in the way
    float wallMultiplierPerMetre = 1.0f; // for each metre of wall in the way
};

} // namespace ns::world
