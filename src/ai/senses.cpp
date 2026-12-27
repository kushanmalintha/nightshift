#include "ai/senses.h"

#include "core/angles.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ns::ai {
namespace {

// The distance that detectSecondsAtFullLight5m is about.
constexpr float referenceMetres = 5.0f;
constexpr float nearestMetres = 1.0f; // closer than this is no quicker

} // namespace

Sight sightOf(const world::World& world, const VisionSettings& vision, const glm::vec3& feet,
              float yawDegrees, const SightTarget& target) {
    const glm::vec3 to = target.feet - feet;
    const float distance = glm::length(to);
    const float flat = std::hypot(to.x, to.z);
    // Right on top of the guard there is no direction to speak of.
    const float angle =
        flat > 1e-3f ? std::abs(core::yawDifference(yawDegrees, core::yawOf(to.x, to.z))) : 0.0f;

    Sight sight;
    sight.close = distance <= vision.closeAwareness && angle <= vision.closeFovDegrees * 0.5f;
    const bool inView = distance <= vision.range && angle <= vision.fovDegrees * 0.5f;
    if (!sight.close && !inView) {
        return sight;
    }

    const glm::vec3 eye = feet + glm::vec3(0.0f, vision.eyeHeight, 0.0f);
    int clear = 0;
    for (const float share : target.sampleHeights) {
        const glm::vec3 point = target.feet + glm::vec3(0.0f, target.height * share, 0.0f);
        clear += world::blockedBetween(world.solids(), eye, point) ? 0 : 1;
    }
    if (clear == 0) {
        return sight;
    }
    sight.shown = static_cast<float>(clear) / static_cast<float>(target.sampleHeights.size());

    const float light =
        sight.close ? 1.0f
                    : std::clamp((target.visibility - vision.unseenBelow) /
                                     (100.0f - vision.unseenBelow),
                                 0.0f, 1.0f);
    const float nearness = referenceMetres / std::max(distance, nearestMetres);
    const float motion = target.moving ? vision.movingFactor : 1.0f;
    sight.rate = light * nearness * motion * sight.shown / vision.detectSecondsAtFullLight5m;
    return sight;
}

float soundShare(const world::World& world, const world::SoundSettings& sound,
                 const glm::vec3& source, const glm::vec3& listener, float earHeight) {
    const glm::vec3 lift(0.0f, earHeight, 0.0f);
    const glm::vec3 from = source + lift;
    const glm::vec3 to = listener + lift;

    float wallMetres = 0.0f;
    for (const world::Aabb& box : world.staticSolids()) {
        wallMetres += world::lengthInside(box, from, to);
    }
    float share = std::pow(sound.wallMultiplierPerMetre, wallMetres);

    for (std::size_t door = 0; door < world.doorCount(); ++door) {
        // A door muffles only while it covers its doorway: slid aside, it is inside a wall.
        if (world::lengthInside(world.doorway(door), from, to) > 0.0f &&
            world::lengthInside(world.doorSolid(door), from, to) > 0.0f) {
            share *= sound.closedDoorMultiplier;
        }
    }
    return share;
}

float heardRadius(const world::World& world, const world::SoundSettings& sound,
                  const world::NoiseEvent& noise, const glm::vec3& listener, float earHeight,
                  float sensitivity) {
    return noise.radius * sensitivity *
           soundShare(world, sound, noise.position, listener, earHeight);
}

bool hears(const world::World& world, const world::SoundSettings& sound,
           const world::NoiseEvent& noise, const glm::vec3& listener, float earHeight,
           float sensitivity) {
    const float distance = glm::length(listener - noise.position);
    // The solids are only looked at when the noise could reach at all.
    return noise.radius > 0.0f && distance <= noise.radius * sensitivity &&
           distance <= heardRadius(world, sound, noise, listener, earHeight, sensitivity);
}

} // namespace ns::ai
