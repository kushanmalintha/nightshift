#pragma once

#include "world/collision.h"

#include <glm/vec3.hpp>

#include <span>
#include <vector>

namespace ns::game {

// A thrown coin in the air.
struct Coin {
    glm::vec3 position{};
    glm::vec3 previous{}; // a tick ago, to draw it between the two
    glm::vec3 velocity{};
    float secondsLeft = 0.0f;

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(position, previous, velocity, secondsLeft);
    }
};

// Flies every coin for one tick. A coin that hits something solid is taken out, and the place
// on the floor below where it hit is returned: that is where it is heard from.
std::vector<glm::vec3> flyCoins(std::vector<Coin>& coins, std::span<const world::Aabb> solids,
                                float gravity, float stepSeconds);

} // namespace ns::game
