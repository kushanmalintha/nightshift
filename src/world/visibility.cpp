#include "world/visibility.h"

#include <algorithm>

namespace ns::world {
namespace {

glm::vec3 samplePoint(const Pose& pose, float share) {
    return pose.feet + glm::vec3(0.0f, pose.height * share, 0.0f);
}

} // namespace

float visibility(const World& world, const Pose& pose, const VisibilitySettings& settings) {
    if (settings.sampleHeights.empty()) {
        return 0.0f;
    }
    float total = 0.0f;
    for (const float share : settings.sampleHeights) {
        const glm::vec3 point = samplePoint(pose, share);
        total += world.ambientLight();
        for (std::size_t i = 0; i < world.lightCount(); ++i) {
            total += world.lampLight(i, point).amount;
        }
    }
    const float light = total / static_cast<float>(settings.sampleHeights.size());

    float profile = pose.crouched ? settings.profileCrouched : 1.0f;
    profile *= pose.moving ? 1.0f : settings.profileStill;
    return std::clamp(light * profile / settings.fullLightLevel, 0.0f, 1.0f) * 100.0f;
}

std::vector<LampShare> lampShares(const World& world, const Pose& pose,
                                  const VisibilitySettings& settings) {
    std::vector<LampShare> shares;
    const auto samples = static_cast<float>(settings.sampleHeights.size());
    for (std::size_t i = 0; i < world.lightCount(); ++i) {
        LampShare share{i, 0.0f, 0};
        for (const float height : settings.sampleHeights) {
            const LampLight light = world.lampLight(i, samplePoint(pose, height));
            share.amount += light.amount / samples;
            share.blockedSamples += light.blocked ? 1 : 0;
        }
        if (share.amount > 0.0f || share.blockedSamples > 0) {
            shares.push_back(share);
        }
    }
    return shares;
}

} // namespace ns::world
