#include "render/mesh.h"

#include <array>

namespace ns::render {
namespace {

// A face as signed axes of its box: 0 to 2 for X, Y and Z. right x up = normal, so the corner
// order below is counter-clockwise from outside.
struct Face {
    int normal;
    float normalSign;
    int right;
    float rightSign;
    int up;
    float upSign;
};

constexpr std::array<Face, 6> faceTable{{
    {0, 1.0f, 2, -1.0f, 1, 1.0f},  // +X
    {0, -1.0f, 2, 1.0f, 1, 1.0f},  // -X
    {1, 1.0f, 0, 1.0f, 2, -1.0f},  // +Y
    {1, -1.0f, 0, 1.0f, 2, 1.0f},  // -Y
    {2, 1.0f, 0, 1.0f, 1, 1.0f},   // +Z
    {2, -1.0f, 0, -1.0f, 1, 1.0f}, // -Z
}};

bool wanted(const Face& face, BoxFaces faces) {
    const bool top = face.normal == 1 && face.normalSign > 0.0f;
    return faces == BoxFaces::All || (faces == BoxFaces::Top) == top;
}

// Moving things are rebuilt every frame, hundreds of boxes of them, so the corners are worked
// out once per face and written straight into the grown arrays. This is what keeps the debug
// build playable: it does not inline, and it checks every push_back.
//
// axes are the box's own, of unit length. paint gives a corner's texture coordinate from its
// position and the face.
template <typename Paint>
void writeBox(MeshData& mesh, const glm::vec3& center, const std::array<glm::vec3, 3>& axes,
              const glm::vec3& size, BoxFaces faces, const Paint& paint) {
    int count = 0;
    for (const Face& face : faceTable) {
        count += wanted(face, faces) ? 1 : 0;
    }
    const std::size_t firstVertex = mesh.vertices.size();
    const std::size_t firstIndex = mesh.indices.size();
    mesh.vertices.resize(firstVertex + static_cast<std::size_t>(count) * 4);
    mesh.indices.resize(firstIndex + static_cast<std::size_t>(count) * 6);
    Vertex* vertex = mesh.vertices.data() + firstVertex;
    std::uint32_t* index = mesh.indices.data() + firstIndex;
    auto base = static_cast<std::uint32_t>(firstVertex);

    const glm::vec3 half[3] = {axes[0] * (size.x * 0.5f), axes[1] * (size.y * 0.5f),
                               axes[2] * (size.z * 0.5f)};
    for (const Face& face : faceTable) {
        if (!wanted(face, faces)) {
            continue;
        }
        const glm::vec3 normal = axes[face.normal] * face.normalSign;
        const glm::vec3 middle = center + half[face.normal] * face.normalSign;
        const glm::vec3 right = half[face.right] * face.rightSign;
        const glm::vec3 up = half[face.up] * face.upSign;
        const glm::vec3 corners[4] = {middle - right - up, middle + right - up,
                                      middle + right + up, middle - right + up};
        for (const glm::vec3& corner : corners) {
            *vertex++ = {corner, normal, paint(corner, face)};
        }
        for (const std::uint32_t offset : {0u, 1u, 2u, 0u, 2u, 3u}) {
            *index++ = base + offset;
        }
        base += 4;
    }
}

} // namespace

void appendBox(MeshData& mesh, const glm::vec3& center, const glm::vec3& size,
               float metresPerTile, const glm::vec3& textureOrigin, BoxFaces faces) {
    const std::array<glm::vec3, 3> axes{glm::vec3{1, 0, 0}, glm::vec3{0, 1, 0},
                                        glm::vec3{0, 0, 1}};
    const float tiles = 1.0f / metresPerTile;
    writeBox(mesh, center, axes, size, faces, [&](const glm::vec3& at, const Face& face) {
        const glm::vec3 local = at - textureOrigin;
        return glm::vec2(local[face.right] * face.rightSign * tiles,
                         local[face.up] * face.upSign * tiles);
    });
}

void appendOrientedBox(MeshData& mesh, const glm::mat4& transform, const glm::vec3& size,
                       const glm::vec2& uv) {
    const std::array<glm::vec3, 3> axes{glm::vec3(transform[0]), glm::vec3(transform[1]),
                                        glm::vec3(transform[2])};
    writeBox(mesh, glm::vec3(transform[3]), axes, size, BoxFaces::All,
             [&uv](const glm::vec3&, const Face&) { return uv; });
}

} // namespace ns::render
