#pragma once

#include "core/rng.h"
#include "world/collision.h"
#include "world/level.h"
#include "world/lighting.h"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ns::world {

enum class DoorState { Closed, Opening, Open, Closing };
enum class DoorUse { Opening, Closing, Locked };

// How long a flickering lamp holds one brightness.
struct FlickerSettings {
    float minSeconds = 0.05f;
    float maxSeconds = 0.15f;
};

// What one lamp does to one point right now.
struct LampLight {
    float amount = 0.0f;  // brightness reaching the point, 0 if none
    bool blocked = false; // it would light the point, but something solid is in the way
};

// A cloud from a smoke bomb. Nothing is seen and no light gets through it.
struct SmokeCloud {
    glm::vec3 center{};
    float radius = 0.0f;
    float secondsLeft = 0.0f;
    float age = 0.0f;
    float blockMetres = 0.0f; // a line this far inside the cloud is blocked

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(center, radius, secondsLeft, age, blockMetres);
    }
};

// A cloud of sleeping gas. It puts people to sleep; it does not hide anything.
struct GasCloud {
    glm::vec3 center{};
    float radius = 0.0f;
    float secondsLeft = 0.0f;
    float age = 0.0f;
    unsigned id = 0; // tells one gas cloud from another

    template <typename Archive>
    void serialize(Archive& archive) {
        archive(center, radius, secondsLeft, age, id);
    }
};

// The changing state of a loaded level: what is solid, the doors, the lamps, and the smoke
// and jamming the player's gadgets leave.
class World {
public:
    World(const Level& level, float doorOpenSeconds, const FlickerSettings& flicker = {},
          const LightingSettings& lighting = {});

    // Every solid box right now, doors included.
    std::span<const Aabb> solids() const { return solids_; }

    // The boxes that never move: the level without its doors.
    std::span<const Aabb> staticSolids() const { return {solids_.data(), staticCount_}; }

    // Where a door is when closed.
    Aabb doorway(std::size_t index) const;

    // Moves the doors and flickers the lamps. A closing door that would hit a blocker opens
    // again.
    void update(float stepSeconds, std::span<const Capsule> blockers);
    void update(float stepSeconds, const Capsule& blocker) { update(stepSeconds, {&blocker, 1}); }

    // The guards' flashlights as they are now. At most maxFlashlights are kept.
    void setFlashlights(std::span<const Light> flashlights);

    // The guards' bodies as they are now. They block lamp light, so that the visibility value
    // agrees with the shadows drawn. bodies[i] does not block flashlight i, which it holds.
    void setBodies(std::span<const Aabb> bodies) { bodies_.assign(bodies.begin(), bodies.end()); }

    void addSmoke(const glm::vec3& center, float radius, float seconds, float blockMetres);
    std::span<const SmokeCloud> smoke() const { return smoke_; }
    void addGas(const glm::vec3& center, float radius, float seconds) {
        gas_.push_back({center, radius, seconds, 0.0f, ++gasClouds_});
    }
    std::span<const GasCloud> gas() const { return gas_; }
    // Whether smoke hides one point from the other.
    bool smokeBetween(const glm::vec3& from, const glm::vec3& to) const;

    // Cameras, lasers and sensors within radius of center stop working for a while.
    void jam(const glm::vec3& center, float radius, float seconds);
    bool jammed(const glm::vec3& point) const;
    float jamSecondsLeft() const { return jamLeft_; }
    const glm::vec3& jamCenter() const { return jamCenter_; }

    // A door's box where it is this tick.
    const Aabb& doorSolid(std::size_t index) const { return solids_[staticCount_ + index]; }

    // The door looked at within reach, unless something solid is in front of it. An open
    // door is found by looking into its doorway.
    std::optional<std::size_t> doorInView(const glm::vec3& origin, const glm::vec3& direction,
                                          float reach) const;
    // The same for light switches.
    std::optional<std::size_t> switchInView(const glm::vec3& origin, const glm::vec3& direction,
                                            float reach) const;

    // Picked or hacked: the door is no longer locked, or sealed, for anyone.
    void unlockDoor(std::size_t index);

    // hasKey: a guard, who can still use a door that a lockdown has sealed.
    DoorUse useDoor(std::size_t index, bool hasKey = false);

    // Shuts every door and seals it against anyone without a key. A door with somebody in it
    // shuts once it is clear.
    void lockDown();
    bool lockedDown() const { return lockedDown_; }
    // Whether the player can open the door.
    bool locked(std::size_t index) const { return keyLocked(index) || sealed(index); }
    // Locked even against a guard's keys.
    bool keyLocked(std::size_t index) const { return doors_[index].locked; }
    // Shut by a lockdown and not picked since.
    bool sealed(std::size_t index) const { return lockedDown_ && !doors_[index].unlockedSince; }

    // Turns the switch's lamps off if any is on, otherwise on. Returns whether they are now on.
    bool useSwitch(std::size_t index);

    std::size_t doorCount() const { return doors_.size(); }
    const Door& door(std::size_t index) const { return doors_[index].definition; }
    DoorState doorState(std::size_t index) const { return doors_[index].state; }

    // Where the door is drawn; alpha runs from the previous tick (0) to the current one (1).
    Box doorBox(std::size_t index, float alpha) const;

    std::size_t switchCount() const { return switches_.size(); }
    Box switchBox(std::size_t index) const;
    bool switchOn(std::size_t index) const; // any of its lamps is on
    bool switchIsBreaker(std::size_t index) const { return switches_[index].breaker; }

    bool lightOn(std::size_t index) const { return lights_[index].on && !lights_[index].broken; }
    // A shot-out lamp stays dark whatever its switch says.
    void breakLight(std::size_t index);
    bool lightBroken(std::size_t index) const { return lights_[index].broken; }

    // Every light there is: the level's lamps first, then the flashlights.
    std::size_t lightCount() const { return lamps_.size() + flashlights_.size(); }
    const Light& light(std::size_t index) const {
        return index < lamps_.size() ? lamps_[index] : flashlights_[index - lamps_.size()];
    }
    std::size_t lampCount() const { return lamps_.size(); } // without the flashlights
    float ambientLight() const { return ambient_; }
    LampLight lampLight(std::size_t index, const glm::vec3& point) const;

    // The material of the floor under someone standing at feet, if there is one.
    std::optional<Material> surfaceUnder(const glm::vec3& feet) const;

    // Brightness of each lamp this tick: 0 when off, otherwise up to 1 (less while
    // flickering). Both the renderer and the visibility value use this.
    std::span<const float> lightLevels() const { return levels_; }

    // Doors, lamps, clouds and the rest that changes, for a saved game. The torches and the
    // bodies that cast shadows are not kept: they come from the guards.
    template <typename Archive>
    void serialize(Archive& archive) {
        for (std::size_t i = staticCount_; i < solids_.size(); ++i) {
            archive(solids_[i].min, solids_[i].max);
        }
        archive.each(doors_);
        archive.each(lights_);
        archive.each(levels_);
        archive(lockedDown_, smoke_, gas_, gasClouds_, jamCenter_, jamRadius_, jamLeft_);
    }

private:
    struct DoorRuntime {
        Door definition;
        DoorState state = DoorState::Closed;
        float open = 0.0f; // 0 closed, 1 fully open
        float previousOpen = 0.0f;
        bool mustClose = false; // by the lockdown
        bool locked = false;
        bool unlockedSince = false; // picked or hacked, since any lockdown began

        template <typename Archive>
        void serialize(Archive& archive) {
            archive(state, open, previousOpen, mustClose, locked, unlockedSince);
        }
    };
    struct LampRuntime {
        float flicker = 0.0f; // 0 steady, 1 can go dark
        bool on = true;
        float brightness = 1.0f;
        float holdSeconds = 0.0f; // until the next flicker change
        core::Rng rng;
        bool broken = false;

        template <typename Archive>
        void serialize(Archive& archive) {
            archive(on, brightness, holdSeconds, rng, broken);
        }
    };

    static glm::vec3 doorCentre(const Door& door, float open);
    float nearestWall(const glm::vec3& origin, const glm::vec3& direction, float reach) const;

    std::vector<Aabb> solids_; // static boxes first, then one per door
    std::size_t staticCount_ = 0;
    std::vector<Material> materials_; // of the static boxes
    std::vector<DoorRuntime> doors_;
    std::vector<Light> lamps_; // as loaded; lights_ holds what changes
    std::vector<Light> flashlights_;
    std::vector<Aabb> bodies_;
    float ambient_ = 0.0f;
    LightingSettings lighting_;
    std::vector<Switch> switches_;
    std::vector<LampRuntime> lights_;
    std::vector<float> levels_;
    float openSeconds_;
    FlickerSettings flicker_;
    bool lockedDown_ = false;
    std::vector<SmokeCloud> smoke_;
    std::vector<GasCloud> gas_;
    unsigned gasClouds_ = 0; // made so far
    glm::vec3 jamCenter_{};
    float jamRadius_ = 0.0f;
    float jamLeft_ = 0.0f;
};

} // namespace ns::world
