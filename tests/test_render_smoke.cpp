#include "render/smoke.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>

using namespace ns;

TEST_CASE("the puffs of a cloud fill it, and none is beyond a wall") {
    const std::array<world::Aabb, 1> wall{
        world::Aabb::fromCenter({1.0f, 1.0f, 0.0f}, {0.2f, 6.0f, 20.0f})};
    render::SmokePuffs cloud{{0, 1, 0}, 3.0f, 1.0f, 2.5f};

    const std::vector<glm::vec3> open = render::puffCentres(cloud);
    cloud.solids = wall;
    const std::vector<glm::vec3> walled = render::puffCentres(cloud);

    REQUIRE(walled.size() == open.size());
    CHECK(std::any_of(open.begin(), open.end(),
                      [](const glm::vec3& at) { return at.x > 1.0f; }));
    for (std::size_t i = 0; i < walled.size(); ++i) {
        CHECK(walled[i].x < wall[0].min.x);
        CHECK(glm::distance(walled[i], cloud.center) <=
              glm::distance(open[i], cloud.center) + 0.001f);
        if (open[i].x < 0.0f) { // away from the wall nothing changes
            CHECK(glm::distance(walled[i], open[i]) < 0.001f);
        }
    }
}

TEST_CASE("what a cloud bursts inside of does not stop it") {
    const std::array<world::Aabb, 1> around{
        world::Aabb::fromCenter({0, 1, 0}, {0.5f, 0.5f, 0.5f})};
    render::SmokePuffs cloud{{0, 1, 0}, 3.0f, 1.0f, 0.0f};
    const std::vector<glm::vec3> open = render::puffCentres(cloud);
    cloud.solids = around;
    CHECK(render::puffCentres(cloud) == open);
}
