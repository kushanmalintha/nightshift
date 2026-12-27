#include "render/mesh.h"

#include <glm/geometric.hpp>

#include <array>

namespace ns::render {

MeshData makeCube(float size) {
    const std::array<glm::vec3, 6> normals{glm::vec3{1, 0, 0},  glm::vec3{-1, 0, 0},
                                           glm::vec3{0, 1, 0},  glm::vec3{0, -1, 0},
                                           glm::vec3{0, 0, 1},  glm::vec3{0, 0, -1}};
    const float half = size * 0.5f;

    MeshData mesh;
    for (const glm::vec3& normal : normals) {
        // right x up = normal, so the corner order below is counter-clockwise from outside.
        const glm::vec3 up = normal.y == 0.0f ? glm::vec3{0, 1, 0} : glm::vec3{0, 0, -normal.y};
        const glm::vec3 right = glm::cross(up, normal);
        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());

        const std::array<glm::vec2, 4> corners{glm::vec2{0, 0}, glm::vec2{1, 0}, glm::vec2{1, 1},
                                               glm::vec2{0, 1}};
        for (const glm::vec2& uv : corners) {
            const glm::vec3 position =
                (normal + right * (uv.x * 2.0f - 1.0f) + up * (uv.y * 2.0f - 1.0f)) * half;
            mesh.vertices.push_back({position, normal, uv});
        }
        for (const std::uint32_t offset : {0u, 1u, 2u, 0u, 2u, 3u}) {
            mesh.indices.push_back(base + offset);
        }
    }
    return mesh;
}

} // namespace ns::render
