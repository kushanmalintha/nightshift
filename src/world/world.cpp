#include "world/world.h"

#include <glm/common.hpp>

#include <algorithm>

namespace ns::world {

namespace {

constexpr float switchSize = 0.16f; // a small cube, half sunk into its wall

} // namespace

World::World(const Level& level, float doorOpenSeconds, const FlickerSettings& flicker)
    : switches_(level.switches), openSeconds_(doorOpenSeconds), flicker_(flicker) {
    for (const Box& box : level.boxes) {
        solids_.push_back(Aabb::fromCenter(box.center, box.size));
    }
    staticCount_ = solids_.size();
    for (const Door& door : level.doors) {
        doors_.push_back({door});
        solids_.push_back(Aabb::fromCenter(door.center, door.size));
    }
    for (std::size_t i = 0; i < level.lights.size(); ++i) {
        // One random stream per lamp, so adding a lamp does not change the others.
        lights_.push_back({level.lights[i].flicker, true, 1.0f, 0.0f,
                           core::Rng(level.seed, static_cast<std::uint64_t>(i))});
        levels_.push_back(1.0f);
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
    for (std::size_t i = 0; i < lights_.size(); ++i) {
        LampRuntime& lamp = lights_[i];
        if (lamp.flicker > 0.0f) {
            lamp.holdSeconds -= stepSeconds;
            if (lamp.holdSeconds <= 0.0f) {
                lamp.brightness = 1.0f - lamp.flicker * lamp.rng.nextFloat();
                lamp.holdSeconds +=
                    glm::mix(flicker_.minSeconds, flicker_.maxSeconds, lamp.rng.nextFloat());
            }
        }
        levels_[i] = lamp.on ? lamp.brightness : 0.0f;
    }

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

float World::nearestWall(const glm::vec3& origin, const glm::vec3& direction,
                         float reach) const {
    float nearest = reach;
    for (std::size_t i = 0; i < staticCount_; ++i) {
        if (const auto hit = raycast(solids_[i], origin, direction)) {
            nearest = std::min(nearest, *hit);
        }
    }
    return nearest;
}

std::optional<std::size_t> World::doorInView(const glm::vec3& origin, const glm::vec3& direction,
                                             float reach) const {
    std::optional<std::size_t> found;
    float nearest = nearestWall(origin, direction, reach);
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

std::optional<std::size_t> World::switchInView(const glm::vec3& origin,
                                               const glm::vec3& direction, float reach) const {
    std::optional<std::size_t> found;
    float nearest = nearestWall(origin, direction, reach);
    for (std::size_t i = staticCount_; i < solids_.size(); ++i) { // doors hide switches too
        if (const auto hit = raycast(solids_[i], origin, direction)) {
            nearest = std::min(nearest, *hit);
        }
    }
    for (std::size_t i = 0; i < switches_.size(); ++i) {
        const Box box = switchBox(i);
        const auto hit = raycast(Aabb::fromCenter(box.center, box.size), origin, direction);
        if (hit && *hit <= nearest) {
            nearest = *hit;
            found = i;
        }
    }
    return found;
}

bool World::switchOn(std::size_t index) const {
    const auto& lamps = switches_[index].lights;
    return std::any_of(lamps.begin(), lamps.end(),
                       [this](std::size_t light) { return lights_[light].on; });
}

bool World::useSwitch(std::size_t index) {
    const Switch& wallSwitch = switches_[index];
    const bool anyOn = switchOn(index);
    for (const std::size_t light : wallSwitch.lights) {
        lights_[light].on = !anyOn;
        levels_[light] = anyOn ? 0.0f : lights_[light].brightness;
    }
    return !anyOn;
}

Box World::switchBox(std::size_t index) const {
    return {switches_[index].id, switches_[index].position, glm::vec3(switchSize),
            Material::Glass};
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
