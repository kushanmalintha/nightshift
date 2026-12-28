#pragma once

#include "game/gadget_config.h"
#include "world/level.h"
#include "world/world.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ns::game {

// The body the hook pulls up: it curls up, so it needs only its crouched height.
struct GrappleBody {
    glm::vec3 feet{};
    float radius = 0.0f;
    float height = 0.0f;
};

// Where the hook would take the player.
struct GrappleShot {
    std::size_t anchor = 0;
    std::vector<glm::vec3> path; // of the feet: up, over and down onto the landing

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(anchor, path);
    }
};

// The anchor aimed at that the hook can use: in range, in sight and with a clear way up.
std::optional<GrappleShot> grappleShot(const world::World& world,
                                       std::span<const world::Anchor> anchors,
                                       const glm::vec3& eye, const glm::vec3& direction,
                                       const GrappleBody& body, const GrappleSettings& settings);

float pathLength(std::span<const glm::vec3> path);
// The point this far along the path, stopping at its ends.
glm::vec3 alongPath(std::span<const glm::vec3> path, float metres);

} // namespace ns::game
