#include "world/world.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace ns::world {

namespace {

constexpr float switchSize = 0.16f; // a small cube, half sunk into its wall

// Feet can sit this far above or below a floor's top and still stand on it.
constexpr float floorReach = 0.3f;

} // namespace

World::World(const Level& level, float doorOpenSeconds, const FlickerSettings& flicker,
             const LightingSettings& lighting)
    : lamps_(level.lights),
      ambient_(level.ambientLight),
      lighting_(lighting),
      switches_(level.switches),
      openSeconds_(doorOpenSeconds),
      flicker_(flicker) {
    if (lamps_.size() > maxLights) {
        lamps_.resize(maxLights); // the renderer draws no more, so no more may count
    }
    for (const Box& box : level.boxes) {
        solids_.push_back(Aabb::fromCenter(box.center, box.size));
        materials_.push_back(box.material);
    }
    staticCount_ = solids_.size();
    for (const Door& door : level.doors) {
        doors_.push_back({door});
        doors_.back().locked = door.locked;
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

Aabb World::doorway(std::size_t index) const {
    const Door& door = doors_[index].definition;
    return Aabb::fromCenter(door.center, door.size);
}

void World::setFlashlights(std::span<const Light> flashlights) {
    const auto kept = flashlights.first(std::min(flashlights.size(), maxFlashlights));
    flashlights_.assign(kept.begin(), kept.end());
}

void World::addSmoke(const glm::vec3& center, float radius, float seconds, float blockMetres) {
    smoke_.push_back({center, radius, seconds, 0.0f, blockMetres});
}

bool World::smokeBetween(const glm::vec3& from, const glm::vec3& to) const {
    const glm::vec3 line = to - from;
    const float length = glm::length(line);
    if (length < 1e-4f) {
        return false;
    }
    const glm::vec3 direction = line / length;
    for (const SmokeCloud& cloud : smoke_) {
        // Where the line goes into the ball and comes out, as metres along it.
        const float middle = glm::dot(cloud.center - from, direction);
        const float off = glm::distance(cloud.center, from + direction * middle);
        if (off >= cloud.radius) {
            continue;
        }
        const float half = std::sqrt(cloud.radius * cloud.radius - off * off);
        const float enter = std::max(0.0f, middle - half);
        const float leave = std::min(length, middle + half);
        // The smoke does not get through a wall, so none of it hides anything behind one.
        if (leave - enter >= cloud.blockMetres &&
            !cloudStop(solids_, cloud.center, from + direction * ((enter + leave) * 0.5f))) {
            return true;
        }
    }
    return false;
}

void World::jam(const glm::vec3& center, float radius, float seconds) {
    jamCenter_ = center;
    jamRadius_ = radius;
    jamLeft_ = seconds;
}

bool World::jammed(const glm::vec3& point) const {
    return jamLeft_ > 0.0f && glm::distance(point, jamCenter_) <= jamRadius_;
}

void World::update(float stepSeconds, std::span<const Capsule> blockers) {
    for (SmokeCloud& cloud : smoke_) {
        cloud.age += stepSeconds;
        cloud.secondsLeft -= stepSeconds;
    }
    std::erase_if(smoke_, [](const SmokeCloud& cloud) { return cloud.secondsLeft <= 0.0f; });
    for (GasCloud& cloud : gas_) {
        cloud.age += stepSeconds;
        cloud.secondsLeft -= stepSeconds;
    }
    std::erase_if(gas_, [](const GasCloud& cloud) { return cloud.secondsLeft <= 0.0f; });
    jamLeft_ = std::max(0.0f, jamLeft_ - stepSeconds);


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
        levels_[i] = lamp.on && !lamp.broken ? lamp.brightness : 0.0f;
    }

    const float change = stepSeconds / openSeconds_;
    for (std::size_t i = 0; i < doors_.size(); ++i) {
        DoorRuntime& door = doors_[i];
        door.previousOpen = door.open;

        if (door.mustClose) {
            const Aabb doorway = this->doorway(i);
            if (door.state == DoorState::Closed) {
                door.mustClose = false;
            } else if (door.state == DoorState::Open &&
                       std::none_of(blockers.begin(), blockers.end(),
                                    [&doorway](const Capsule& blocker) {
                                        return overlaps(blocker, doorway);
                                    })) {
                door.state = DoorState::Closing;
            }
        }

        if (door.state == DoorState::Closing) {
            const float next = std::max(0.0f, door.open - change);
            const Aabb box = Aabb::fromCenter(doorCentre(door.definition, next),
                                              door.definition.size);
            if (std::any_of(blockers.begin(), blockers.end(),
                            [&box](const Capsule& blocker) { return overlaps(blocker, box); })) {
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
                       [this](std::size_t light) { return lightOn(light); });
}

bool World::useSwitch(std::size_t index) {
    const Switch& wallSwitch = switches_[index];
    const bool anyOn = switchOn(index);
    for (const std::size_t light : wallSwitch.lights) {
        lights_[light].on = wallSwitch.breaker ? !lights_[light].on : !anyOn;
        levels_[light] = lightOn(light) ? lights_[light].brightness : 0.0f;
    }
    return switchOn(index);
}

LampLight World::lampLight(std::size_t index, const glm::vec3& point) const {
    const Light& lamp = light(index);
    const float level = index < levels_.size() ? levels_[index] : 1.0f; // flashlights are steady
    const glm::vec3 fromLamp = point - lamp.position;
    const float distance = glm::length(fromLamp);
    if (level <= 0.0f || distance >= lamp.range) {
        return {};
    }
    const glm::vec3 direction = distance > 1e-4f ? fromLamp / distance : lamp.direction;
    const float amount = luminance(lamp.color) * lamp.intensity * level *
                         lightFalloff(lamp, distance, lighting_) *
                         coneFactor(lamp, direction, lighting_);
    if (amount <= 0.0f) {
        return {};
    }
    if (smokeBetween(lamp.position, point)) {
        return {0.0f, true};
    }
    if (lamp.castsShadow) {
        if (blockedBetween(solids_, lamp.position, point)) {
            return {0.0f, true};
        }
        const std::size_t holder =
            index >= lamps_.size() ? index - lamps_.size() : bodies_.size();
        for (std::size_t i = 0; i < bodies_.size(); ++i) {
            if (i != holder && blockedBetween({&bodies_[i], 1}, lamp.position, point)) {
                return {0.0f, true};
            }
        }
    }
    return {amount, false};
}

std::optional<Material> World::surfaceUnder(const glm::vec3& feet) const {
    std::optional<Material> found;
    float highest = feet.y - floorReach;
    for (std::size_t i = 0; i < staticCount_; ++i) {
        const Aabb& box = solids_[i];
        const bool over = feet.x >= box.min.x && feet.x <= box.max.x && feet.z >= box.min.z &&
                          feet.z <= box.max.z;
        if (over && box.max.y >= highest && box.max.y <= feet.y + floorReach) {
            highest = box.max.y;
            found = materials_[i];
        }
    }
    return found;
}

Box World::switchBox(std::size_t index) const {
    // A breaker is a tall lever box, so that it can be told from a light switch.
    const float height = switches_[index].breaker ? switchSize * 2.0f : switchSize;
    return {switches_[index].id, switches_[index].position, {switchSize, height, switchSize},
            Material::Glass};
}

void World::breakLight(std::size_t index) {
    lights_[index].broken = true;
    levels_[index] = 0.0f;
}

void World::unlockDoor(std::size_t index) {
    doors_[index].locked = false;
    doors_[index].unlockedSince = true;
    doors_[index].mustClose = false;
}

void World::lockDown() {
    lockedDown_ = true;
    for (DoorRuntime& door : doors_) {
        door.unlockedSince = false;
        if (door.state != DoorState::Closed) {
            door.state = DoorState::Closing;
            door.mustClose = true;
        }
    }
}

DoorUse World::useDoor(std::size_t index, bool hasKey) {
    DoorRuntime& door = doors_[index];
    if (keyLocked(index) || (sealed(index) && !hasKey)) {
        return DoorUse::Locked;
    }
    door.mustClose = false;
    if (door.state == DoorState::Closed || door.state == DoorState::Closing) {
        door.state = DoorState::Opening;
        return DoorUse::Opening;
    }
    door.state = DoorState::Closing;
    return DoorUse::Closing;
}

Box World::doorBox(std::size_t index, float alpha) const {
    const DoorRuntime& door = doors_[index];
    // Exact when the door is still, so its shadow maps are not redrawn.
    const float open = door.previousOpen + (door.open - door.previousOpen) * alpha;
    return {door.definition.id, doorCentre(door.definition, open), door.definition.size,
            Material::Metal};
}

} // namespace ns::world
