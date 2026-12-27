#pragma once

#include "world/world.h"

#include <glm/vec3.hpp>

#include <vector>

namespace ns::world {

// Contents of data/player.json that decide how visible the player is.
struct VisibilitySettings {
    float fullLightLevel = 1.0f;     // this much light on the body reads as 100
    std::vector<float> sampleHeights; // where the light is measured, as shares of body height
    float profileCrouched = 1.0f;
    float profileStill = 1.0f;
};

struct Pose {
    glm::vec3 feet{};
    float height = 0.0f; // of the body
    bool crouched = false;
    bool moving = false;
};

// How lit a body is and how much of it shows, 0 to 100. The one function behind both the
// HUD meter and the guards (docs/DECISIONS.md D-009).
float visibility(const World& world, const Pose& pose, const VisibilitySettings& settings);

// What one lamp adds, averaged over the sample points. For the F2 debug view.
struct LampShare {
    std::size_t light = 0;
    float amount = 0.0f;    // of the light level, before posture and fullLightLevel
    int blockedSamples = 0; // sample points it would light if nothing were in the way
};

// The lamps that light the pose or would if unblocked.
std::vector<LampShare> lampShares(const World& world, const Pose& pose,
                                  const VisibilitySettings& settings);

} // namespace ns::world
