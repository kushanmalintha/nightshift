#include "render/mesh.h"

#include <glm/geometric.hpp>

#include <array>

namespace ns::render {

void appendBox(MeshData& mesh, const glm::vec3& center, const glm::vec3& size,
               float metresPerTile, const glm::vec3& textureOrigin, BoxFaces faces) {
    const std::array<glm::vec3, 6> normals{glm::vec3{1, 0, 0},  glm::vec3{-1, 0, 0},
                                           glm::vec3{0, 1, 0},  glm::vec3{0, -1, 0},
                                           glm::vec3{0, 0, 1},  glm::vec3{0, 0, -1}};
    const glm::vec3 half = size * 0.5f;

    for (const glm::vec3& normal : normals) {
        const bool top = normal.y > 0.5f;
        if ((faces == BoxFaces::Top && !top) || (faces == BoxFaces::AllButTop && top)) {
            continue;
        }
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

void appendOrientedBox(MeshData& mesh, const glm::mat4& transform, const glm::vec3& size,
                       const glm::vec2& uv) {
    const std::size_t first = mesh.vertices.size();
    appendBox(mesh, glm::vec3(0.0f), size, 1.0f);
    for (std::size_t i = first; i < mesh.vertices.size(); ++i) {
        Vertex& vertex = mesh.vertices[i];
        vertex.position = glm::vec3(transform * glm::vec4(vertex.position, 1.0f));
        vertex.normal = glm::vec3(transform * glm::vec4(vertex.normal, 0.0f));
        vertex.uv = uv;
    }
}

} // namespace ns::render
