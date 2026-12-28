#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

namespace ns::render {

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

// Triangles wind counter-clockwise seen from outside.
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

// Which faces of a box to add.
enum class BoxFaces { All, Top, AllButTop };

// Adds a flat-shaded axis-aligned box. Texture coordinates are positions measured from
// textureOrigin, repeating every metresPerTile metres. Static geometry uses the world origin
// so textures line up across boxes; a moving box passes its centre so they move with it.
void appendBox(MeshData& mesh, const glm::vec3& center, const glm::vec3& size,
               float metresPerTile, const glm::vec3& textureOrigin = glm::vec3(0.0f),
               BoxFaces faces = BoxFaces::All);

// Adds a box of the given size turned and placed by transform (rotation and translation
// only). Every vertex gets the same texture coordinate, so the box has one flat colour.
void appendOrientedBox(MeshData& mesh, const glm::mat4& transform, const glm::vec3& size,
                       const glm::vec2& uv);

} // namespace ns::render
