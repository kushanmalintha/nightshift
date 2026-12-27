// The takedown rules (GDD section 9: silent, from behind only).
#include "game/interaction.h"
#include "scene.h"

#include <doctest/doctest.h>

using namespace ns;
using namespace ns::test;

namespace {

// A guard at the origin facing +Z, and the takedown seen from where the player stands.
struct Takedown {
    Scene scene;
    game::BatonSettings baton = shippedGadgets().baton;

    explicit Takedown(const world::Level& level = openLevel()) : scene(level) {}

    // From this far from the guard, this many degrees round from its front, looking at it
    // (or `turned` degrees away from it).
    bool from(float metres, float degrees, float turned = 0.0f) {
        const glm::vec3 feet = around(metres, degrees);
        const float yaw = core::yawOf(-feet.x, -feet.z) + turned;
        return game::canTakeDown(scene.world, scene.guard(), feet, yaw, baton);
    }
};

} // namespace

TEST_CASE("a takedown only works from behind") {
    Takedown takedown;
    CHECK(takedown.from(1.0f, 180.0f));
    CHECK(takedown.from(1.0f, 130.0f)); // 50 degrees off straight behind
    CHECK(takedown.from(1.0f, 230.0f));
    CHECK_FALSE(takedown.from(1.0f, 90.0f));
    CHECK_FALSE(takedown.from(1.0f, 0.0f));
}

TEST_CASE("a takedown needs the guard within reach and looked at") {
    Takedown takedown;
    CHECK(takedown.from(1.35f, 180.0f));
    CHECK_FALSE(takedown.from(1.6f, 180.0f));
    CHECK(takedown.from(1.0f, 180.0f, 40.0f));
    CHECK_FALSE(takedown.from(1.0f, 180.0f, 90.0f));
}

TEST_CASE("there is no takedown through a wall, or of somebody already out") {
    world::Level level = openLevel();
    level.boxes.push_back({"wall", {0, 1.5f, -0.5f}, {4, 3, 0.2f}, world::Material::Concrete});
    Takedown walled(level);
    CHECK_FALSE(walled.from(1.0f, 180.0f));

    Takedown done;
    done.scene.guards.guard(0).knockOut();
    CHECK_FALSE(done.from(1.0f, 180.0f));
}

TEST_CASE("a lit body in view is made out, in the dark, behind or walled off it is not") {
    Scene scene(openLevel());
    const ai::VisionSettings vision = shippedGuards().types.at("patrol").vision;
    const auto rate = [&](const glm::vec3& at, float visibility) {
        return ai::bodySightRate(scene.world, vision, {0, 0, 0}, 0.0f,
                                 {1, at, 90.0f, 1.8f, visibility});
    };
    CHECK(rate({0, 0, 8}, 60.0f) > 0.0f);
    CHECK(rate({0, 0, 4}, 60.0f) > rate({0, 0, 8}, 60.0f));
    CHECK(rate({0, 0, 2}, vision.unseenBelow) == 0.0f); // however near
    CHECK(rate({0, 0, -4}, 60.0f) == 0.0f);
    CHECK(rate({0, 0, 40}, 60.0f) == 0.0f);

    world::Level level = openLevel();
    level.boxes.push_back({"wall", {0, 1.5f, 4}, {6, 3, 0.3f}, world::Material::Concrete});
    Scene walled(level);
    CHECK(ai::bodySightRate(walled.world, vision, {0, 0, 0}, 0.0f,
                            {1, {0, 0, 8}, 90.0f, 1.8f, 60.0f}) == 0.0f);
}
