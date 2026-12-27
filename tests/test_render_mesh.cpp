#include "render/mesh.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

TEST_CASE("cube has four vertices and two triangles per face") {
    const auto cube = ns::render::makeCube(2.0f);

    CHECK(cube.vertices.size() == 24);
    CHECK(cube.indices.size() == 36);
    for (const auto& v : cube.vertices) {
        CHECK(glm::abs(v.position.x) == doctest::Approx(1.0f));
        CHECK(glm::abs(v.position.y) == doctest::Approx(1.0f));
        CHECK(glm::abs(v.position.z) == doctest::Approx(1.0f));
    }
}

TEST_CASE("cube triangles wind counter-clockwise around their outward normal") {
    const auto cube = ns::render::makeCube(1.0f);

    for (std::size_t i = 0; i < cube.indices.size(); i += 3) {
        const auto& a = cube.vertices.at(cube.indices[i]);
        const auto& b = cube.vertices.at(cube.indices[i + 1]);
        const auto& c = cube.vertices.at(cube.indices[i + 2]);
        const glm::vec3 faceNormal =
            glm::normalize(glm::cross(b.position - a.position, c.position - a.position));

        CHECK(glm::dot(faceNormal, a.normal) == doctest::Approx(1.0f));
        CHECK(glm::dot(a.position, a.normal) > 0.0f);
    }
}
