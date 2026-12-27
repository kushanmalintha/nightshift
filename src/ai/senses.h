#pragma once

#include "ai/guard_config.h"
#include "world/noise_event.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <span>

namespace ns::ai {

// What a guard may see: the player as it is this tick.
struct SightTarget {
    glm::vec3 feet{};
    float height = 0.0f; // of the body
    bool moving = false;
    float visibility = 0.0f;              // 0 to 100, the value the HUD meter shows (D-009)
    std::span<const float> sampleHeights; // shares of the height that can be looked at
};

// Everything the guards can notice during one tick.
struct Stimuli {
    const SightTarget* player = nullptr; // none when there is nobody to see
    std::span<const world::NoiseEvent> noises;
    world::SoundSettings sound;
};

struct Sight {
    float rate = 0.0f;  // how much awareness (0 to 1) builds up per second
    float shown = 0.0f; // share of the sample points with a clear line from the eyes
    bool close = false; // within close awareness, where light does not matter
};

// What a guard standing at feet and facing yawDegrees makes of the target. The view is a
// wedge seen from above: the angle is measured along the ground (D-030).
Sight sightOf(const world::World& world, const VisionSettings& vision, const glm::vec3& feet,
              float yawDegrees, const SightTarget& target);

// What is left of a sound's radius on the way from source to listener, 0 to 1. Both ends are
// at floor height; the line is tested earHeight above them, so only tall things muffle.
float soundShare(const world::World& world, const world::SoundSettings& sound,
                 const glm::vec3& source, const glm::vec3& listener, float earHeight);

// The radius of the noise towards this listener, sensitivity and solids included.
float heardRadius(const world::World& world, const world::SoundSettings& sound,
                  const world::NoiseEvent& noise, const glm::vec3& listener, float earHeight,
                  float sensitivity);

bool hears(const world::World& world, const world::SoundSettings& sound,
           const world::NoiseEvent& noise, const glm::vec3& listener, float earHeight,
           float sensitivity);

} // namespace ns::ai
