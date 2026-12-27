#include "world/world.h"

#include <glm/common.hpp>

#include <algorithm>

namespace ns::world {

World::World(const Level& level, float doorOpenSeconds) : openSeconds_(doorOpenSeconds) {
    for (const Box& box : level.boxes) {
        solids_.push_back(Aabb::fromCenter(box.center, box.size));
    }
    staticCount_ = solids_.size();
    for (const Door& door : level.doors) {
        doors_.push_back({door});
        solids_.push_back(Aabb::fromCenter(door.center, door.size));
    }
}

glm::vec3 World::doorCentre(const Door& door, float open) {
    // Doors slide sideways along their width.
    glm::vec3 centre = door.center;
    if (door.size.x >= door.size.z) {
        centre.x += door.size.x * open;
    } else {
        centre.z += door.size.z * open;
    }
    return centre;
}

void World::update(float stepSeconds, const Capsule& blocker) {
    const float change = stepSeconds / openSeconds_;
    for (std::size_t i = 0; i < doors_.size(); ++i) {
        DoorRuntime& door = doors_[i];
        door.previousOpen = door.open;

        if (door.state == DoorState::Closing) {
            const float next = std::max(0.0f, door.open - change);
            const Aabb box = Aabb::fromCenter(doorCentre(door.definition, next),
                                              door.definition.size);
            if (overlaps(blocker, box)) {
                door.state = DoorState::Opening;
                continue;
            }
            door.open = next;
            if (next <= 0.0f) {
                door.state = DoorState::Closed;
            }
        } else if (door.state == DoorState::Opening) {
            door.open = std::min(1.0f, door.open + change);
            if (door.open >= 1.0f) {
                door.state = DoorState::Open;
            }
        }
        solids_[staticCount_ + i] =
            Aabb::fromCenter(doorCentre(door.definition, door.open), door.definition.size);
    }
}

std::optional<std::size_t> World::doorInView(const glm::vec3& origin, const glm::vec3& direction,
                                             float reach) const {
    float nearestWall = reach;
    for (std::size_t i = 0; i < staticCount_; ++i) {
        if (const auto hit = raycast(solids_[i], origin, direction)) {
            nearestWall = std::min(nearestWall, *hit);
        }
    }

    std::optional<std::size_t> found;
    float nearest = nearestWall;
    for (std::size_t i = 0; i < doors_.size(); ++i) {
        const Door& door = doors_[i].definition;
        const Aabb doorway = Aabb::fromCenter(door.center, door.size);
        for (const Aabb& box : {doorway, solids_[staticCount_ + i]}) {
            const auto hit = raycast(box, origin, direction);
            if (hit && *hit <= nearest) {
                nearest = *hit;
                found = i;
            }
        }
    }
    return found;
}

DoorUse World::useDoor(std::size_t index) {
    DoorRuntime& door = doors_[index];
    if (door.definition.locked) {
        return DoorUse::Locked;
    }
    if (door.state == DoorState::Closed || door.state == DoorState::Closing) {
        door.state = DoorState::Opening;
        return DoorUse::Opening;
    }
    door.state = DoorState::Closing;
    return DoorUse::Closing;
}

Box World::doorBox(std::size_t index, float alpha) const {
    const DoorRuntime& door = doors_[index];
    const float open = glm::mix(door.previousOpen, door.open, alpha);
    return {door.definition.id, doorCentre(door.definition, open), door.definition.size,
            Material::Metal};
}

} // namespace ns::world
