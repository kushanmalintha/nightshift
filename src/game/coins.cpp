#include "game/coins.h"

#include <glm/geometric.hpp>

#include <optional>

namespace ns::game {
namespace {

constexpr float offTheWall = 0.05f; // a coin drops down just short of what it hit

std::optional<float> nearest(std::span<const world::Aabb> solids, const glm::vec3& from,
                             const glm::vec3& direction, float reach) {
    std::optional<float> found;
    for (const world::Aabb& solid : solids) {
        const auto hit = world::raycast(solid, from, direction);
        if (hit && *hit <= reach && (!found || *hit < *found)) {
            found = hit;
        }
    }
    return found;
}

} // namespace

std::vector<glm::vec3> flyCoins(std::vector<Coin>& coins, std::span<const world::Aabb> solids,
                                float gravity, float stepSeconds) {
    std::vector<glm::vec3> landed;
    std::erase_if(coins, [&](Coin& coin) {
        coin.previous = coin.position;
        coin.velocity.y -= gravity * stepSeconds;
        const glm::vec3 move = coin.velocity * stepSeconds;
        const float length = glm::length(move);
        coin.secondsLeft -= stepSeconds;
        if (length > 1e-6f) {
            const glm::vec3 direction = move / length;
            if (const auto hit = nearest(solids, coin.position, direction, length)) {
                glm::vec3 at = coin.position + direction * std::max(0.0f, *hit - offTheWall);
                const float drop = at.y + 100.0f; // far below any floor of a level
                if (const auto floor = nearest(solids, at, {0.0f, -1.0f, 0.0f}, drop)) {
                    at.y -= *floor;
                }
                landed.push_back(at);
                return true;
            }
        }
        coin.position += move;
        return coin.secondsLeft <= 0.0f;
    });
    return landed;
}

} // namespace ns::game
