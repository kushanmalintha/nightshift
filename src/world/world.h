#pragma once

#include "world/collision.h"
#include "world/level.h"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ns::world {

enum class DoorState { Closed, Opening, Open, Closing };
enum class DoorUse { Opening, Closing, Locked };

// The changing state of a loaded level: what is solid, and the doors.
class World {
public:
    World(const Level& level, float doorOpenSeconds);

    // Every solid box right now, doors included.
    std::span<const Aabb> solids() const { return solids_; }

    // Moves the doors. A closing door that would hit blocker opens again.
    void update(float stepSeconds, const Capsule& blocker);

    // The door looked at within reach, unless something solid is in front of it. An open
    // door is found by looking into its doorway.
    std::optional<std::size_t> doorInView(const glm::vec3& origin, const glm::vec3& direction,
                                          float reach) const;

    DoorUse useDoor(std::size_t index);

    std::size_t doorCount() const { return doors_.size(); }
    const Door& door(std::size_t index) const { return doors_[index].definition; }
    DoorState doorState(std::size_t index) const { return doors_[index].state; }

    // Where the door is drawn; alpha runs from the previous tick (0) to the current one (1).
    Box doorBox(std::size_t index, float alpha) const;

private:
    struct DoorRuntime {
        Door definition;
        DoorState state = DoorState::Closed;
        float open = 0.0f; // 0 closed, 1 fully open
        float previousOpen = 0.0f;
    };

    static glm::vec3 doorCentre(const Door& door, float open);

    std::vector<Aabb> solids_; // static boxes first, then one per door
    std::size_t staticCount_ = 0;
    std::vector<DoorRuntime> doors_;
    float openSeconds_;
};

} // namespace ns::world
