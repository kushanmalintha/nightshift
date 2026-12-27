#include "render/mesh.h"

#include <glm/geometric.hpp>

#include <array>

namespace ns::render {

void appendBox(MeshData& mesh, const glm::vec3& center, const glm::vec3& size,
               float metresPerTile, const glm::vec3& textureOrigin) {
    const std::array<glm::vec3, 6> normals{glm::vec3{1, 0, 0},  glm::vec3{-1, 0, 0},
                                           glm::vec3{0, 1, 0},  glm::vec3{0, -1, 0},
                                           glm::vec3{0, 0, 1},  glm::vec3{0, 0, -1}};
    const glm::vec3 half = size * 0.5f;

    for (const glm::vec3& normal : normals) {
        // right x up = normal, so the corner order below is counter-clockwise from outside.
        const glm::vec3 up = normal.y == 0.0f ? glm::vec3{0, 1, 0} : glm::vec3{0, 0, -normal.y};
        const glm::vec3 right = glm::cross(up, normal);
        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());

        const std::array<glm::vec2, 4> corners{glm::vec2{-1, -1}, glm::vec2{1, -1},
                                               glm::vec2{1, 1}, glm::vec2{-1, 1}};
        for (const glm::vec2& corner : corners) {
            const glm::vec3 position =
                center + (normal + right * corner.x + up * corner.y) * half;
            const glm::vec3 local = position - textureOrigin;
            const glm::vec2 uv =
                glm::vec2{glm::dot(local, right), glm::dot(local, up)} / metresPerTile;
            mesh.vertices.push_back({position, normal, uv});
        }
        for (const std::uint32_t offset : {0u, 1u, 2u, 0u, 2u, 3u}) {
            mesh.indices.push_back(base + offset);
        }
    }
}

} // namespace ns::render
