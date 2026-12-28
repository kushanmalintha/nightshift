#pragma once

#include "ai/camera.h"
#include "ai/guard.h"

#include <memory>

namespace ns::ai {

// What the guards did during one tick.
struct GuardReport {
    float damage = 0.0f; // dealt to the player
    std::vector<glm::vec3> checkIns; // where supervisors radioed from
    int missing = 0;                 // guards those check-ins have just found missing
    std::vector<glm::vec3> barks;    // where dogs barked from
};

// All the guards of a level and the navigation grids they walk on.
class GuardSystem {
public:
    // Throws core::ConfigError if a guard names a type that does not exist, or the level has
    // cameras and the settings no camera. Warns about route points nobody can stand on. The
    // level's reinforcements wait until they are called.
    GuardSystem(const world::Level& level, const GuardSettings& settings, const world::World& world,
                core::Logger& log);

    // One fixed tick. Guards cannot walk through the player. stimuli is what they can see
    // and hear this tick. An alerted guard that sees the player calls the guards near it,
    // who act on it in the next tick.
    GuardReport update(world::World& world, const world::Capsule& player, float gravity,
                       float stepSeconds, const Stimuli& stimuli = {});

    // Brings up to count of the waiting reinforcements in, to search from lastKnown. Returns
    // how many came.
    std::size_t reinforce(std::size_t count, const glm::vec3& lastKnown);

    // The guards and cameras as they are, to go back to at a checkpoint.
    struct Saved {
        std::vector<Guard> guards;
        std::vector<SecurityCamera> cameras;
        std::vector<float> radioLeft;
        std::vector<bool> reported;
    };
    Saved save() const { return {guards_, cameras_, radioLeft_, reported_}; }
    void restore(Saved saved) {
        guards_ = std::move(saved.guards);
        cameras_ = std::move(saved.cameras);
        radioLeft_ = std::move(saved.radioLeft);
        reported_ = std::move(saved.reported);
    }

    // Writes or reads saved guards, for a saved game. saved holds those of a new mission to
    // begin with. No reinforcements have come to a checkpoint: there is none during a lockdown.
    template <typename Archive>
    static void serialize(Archive& archive, Saved& saved) {
        archive.each(saved.guards);
        archive.each(saved.cameras);
        archive(saved.radioLeft, saved.reported);
    }

    std::span<const SecurityCamera> cameras() const { return cameras_; }
    void disableCamera(std::size_t index) { cameras_[index].disable(); }
    // Sends the guards within radius of point to look there.
    void call(const glm::vec3& point, float radius);

    std::span<const Guard> guards() const { return guards_; }
    // To take down, carry or drug one.
    Guard& guard(std::size_t index) { return guards_[index]; }
    // Everybody forgets having found that body.
    void forgetBody(std::size_t index);
    const world::NavGrid& grid(std::size_t guard) const { return *grids_[gridOf_[guard]]; }

    // Of those who carry one, in the order of the guards. Dogs carry none.
    std::vector<world::Light> flashlights(float alpha = 1.0f) const;
    // Those of every guard there can be: the ones here, then the reinforcements.
    std::vector<world::Light> allFlashlights() const;
    // What blocks light: first the holders of the flashlights, in their order, then the dogs.
    std::vector<world::Aabb> shadowBoxes() const;

private:
    // Supervisors check in, and whoever does not answer is searched for.
    void radio(float stepSeconds, GuardReport& report);
    void searchFor(std::size_t missing, std::vector<bool>& sent);
    // Steps guards round and apart from each other.
    void avoid(const world::World& world, float gravity, float stepSeconds);

    core::Logger& log_;
    AvoidanceSettings avoidance_;
    RadioSettings radio_;
    std::vector<float> radioLeft_; // per guard: until a supervisor's next check-in
    std::vector<bool> reported_;   // per guard: already found missing
    std::vector<SecurityCamera> cameras_;
    std::vector<Guard> guards_;
    std::vector<Guard> reserve_; // every reinforcement of the level, as it arrives
    std::size_t startCount_ = 0; // guards that are there from the start
    std::vector<std::unique_ptr<world::NavGrid>> grids_; // one per floor height and body size
    std::vector<std::size_t> gridOf_; // per guard, reinforcements after the others
};

} // namespace ns::ai
