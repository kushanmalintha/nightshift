#include "render/mesh.h"

#include <doctest/doctest.h>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

using ns::render::MeshData;

TEST_CASE("a box has four vertices and two triangles per face, at its size and place") {
    MeshData mesh;
    ns::render::appendBox(mesh, {10, 2, -3}, {4, 2, 6}, 1.0f);

    REQUIRE(mesh.vertices.size() == 24);
    CHECK(mesh.indices.size() == 36);
    for (const auto& v : mesh.vertices) {
        const glm::vec3 offset = glm::abs(v.position - glm::vec3(10, 2, -3));
        CHECK(offset.x == doctest::Approx(2.0f));
        CHECK(offset.y == doctest::Approx(1.0f));
        CHECK(offset.z == doctest::Approx(3.0f));
    }
}

TEST_CASE("box triangles wind counter-clockwise around their outward normal") {
    MeshData mesh;
    const glm::vec3 center{1, 2, 3};
    ns::render::appendBox(mesh, center, {1, 2, 3}, 1.0f);
    ns::render::appendBox(mesh, center, {1, 1, 1}, 1.0f); // indices must offset

    CHECK(mesh.indices.size() == 72);
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        const auto& a = mesh.vertices.at(mesh.indices[i]);
        const auto& b = mesh.vertices.at(mesh.indices[i + 1]);
        const auto& c = mesh.vertices.at(mesh.indices[i + 2]);
        const glm::vec3 faceNormal =
            glm::normalize(glm::cross(b.position - a.position, c.position - a.position));

        CHECK(glm::dot(faceNormal, a.normal) == doctest::Approx(1.0f));
        CHECK(glm::dot(a.position - center, a.normal) > 0.0f);
    }
}

TEST_CASE("texture coordinates repeat every metresPerTile metres") {
    MeshData mesh;
    ns::render::appendBox(mesh, {0, 0, 0}, {8, 2, 4}, 2.0f);

    // The first four vertices are the +X face: 4 m along Z by 2 m up.
    const glm::vec2 span = glm::abs(mesh.vertices[2].uv - mesh.vertices[0].uv);
    CHECK(span.x == doctest::Approx(2.0f));
    CHECK(span.y == doctest::Approx(1.0f));
}

TEST_CASE("a box can be split into its top and the rest") {
    using ns::render::BoxFaces;
    MeshData top;
    MeshData rest;
    ns::render::appendBox(top, {0, 0, 0}, {2, 2, 2}, 1.0f, glm::vec3(0.0f), BoxFaces::Top);
    ns::render::appendBox(rest, {0, 0, 0}, {2, 2, 2}, 1.0f, glm::vec3(0.0f),
                          BoxFaces::AllButTop);
    CHECK(top.indices.size() == 6);
    CHECK(rest.indices.size() == 30);
    for (const auto& vertex : top.vertices) {
        CHECK(vertex.normal.y == doctest::Approx(1.0f));
    }
    for (const auto& vertex : rest.vertices) {
        CHECK(vertex.normal.y < 0.5f);
    }
}
