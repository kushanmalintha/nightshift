#include "render/procedural_texture.h"

#include "core/assert.h"
#include "core/rng.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>

namespace ns::render {
namespace {

// Smooth random values on a grid that wraps around, so the result tiles.
class TileNoise {
public:
    TileNoise(core::Rng& rng, int cellsX, int cellsY)
        : cellsX_(cellsX), cellsY_(cellsY), values_(static_cast<std::size_t>(cellsX * cellsY)) {
        for (float& value : values_) {
            value = rng.nextFloat() - 0.5f;
        }
    }

    // u and v are in [0, 1) across the texture. The result is in [-0.5, 0.5].
    float sample(float u, float v) const {
        const float x = u * static_cast<float>(cellsX_);
        const float y = v * static_cast<float>(cellsY_);
        const int x0 = static_cast<int>(x);
        const int y0 = static_cast<int>(y);
        const auto smooth = [](float t) { return t * t * (3.0f - 2.0f * t); };
        const float tx = smooth(x - static_cast<float>(x0));
        const float ty = smooth(y - static_cast<float>(y0));

        const float top = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * tx;
        const float bottom = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * tx;
        return top + (bottom - top) * ty;
    }

private:
    float at(int x, int y) const {
        return values_[static_cast<std::size_t>((y % cellsY_) * cellsX_ + (x % cellsX_))];
    }

    int cellsX_;
    int cellsY_;
    std::vector<float> values_;
};

struct Style {
    glm::vec3 tint;
    int coarseX, coarseY; // large blotches or streaks
    float coarse;         // their strength
    int fineX, fineY;     // small detail
    float fine;
    float grain;          // per-pixel speckle
    bool seam;            // a dark line along two edges, which reads as a grid of plates
};

Style styleFor(world::Material material) {
    switch (material) {
    case world::Material::Concrete:
        return {{0.46f, 0.47f, 0.50f}, 5, 5, 0.07f, 32, 32, 0.06f, 0.09f, false};
    case world::Material::Carpet:
        return {{0.17f, 0.17f, 0.24f}, 6, 6, 0.05f, 96, 96, 0.18f, 0.16f, false};
    case world::Material::Metal:
        return {{0.46f, 0.51f, 0.58f}, 3, 48, 0.14f, 8, 128, 0.10f, 0.04f, true};
    case world::Material::Glass:
        return {{0.45f, 0.66f, 0.74f}, 3, 3, 0.04f, 16, 16, 0.02f, 0.01f, true};
    case world::Material::Grass:
        return {{0.13f, 0.23f, 0.12f}, 6, 6, 0.10f, 96, 96, 0.22f, 0.22f, false};
    case world::Material::Gravel:
        return {{0.42f, 0.39f, 0.34f}, 4, 4, 0.06f, 40, 40, 0.30f, 0.20f, false};
    case world::Material::Polished: // pale stone tiles with broad veins
        return {{0.45f, 0.46f, 0.49f}, 9, 9, 0.13f, 48, 48, 0.04f, 0.03f, true};
    case world::Material::Count:
        break;
    }
    NS_ASSERT(false, "unknown material");
    return {};
}

// The relief of a surface is measured in pixels, for a texture of this size.
constexpr float reliefSize = 256.0f;
constexpr float reliefDepth = 16.0f; // of the blotches and detail
constexpr float grainDepth = 0.25f;  // of that, for the per-pixel speckle
constexpr float seamDepth = 2.0f;

std::uint8_t unit(float value) {
    return static_cast<std::uint8_t>(glm::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
}

} // namespace

MaterialMaps makeMaterialMaps(world::Material material, int size, std::uint64_t seed,
                              const SurfaceSettings& surface) {
    NS_ASSERT(size >= 16, "material textures need at least 16 pixels per side");

    const Style style = styleFor(material);
    core::Rng rng(seed, static_cast<std::uint64_t>(material)); // one stream per material
    const TileNoise coarse(rng, style.coarseX, style.coarseY);
    const TileNoise fine(rng, style.fineX, style.fineY);

    const auto pixels = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
    MaterialMaps maps{{size, size, {}}, {size, size, {}}, {size, size, {}}};
    maps.albedo.rgba.reserve(pixels * 4);
    maps.normal.rgba.reserve(pixels * 4);
    maps.surface.rgba.reserve(pixels * 4);
    std::vector<float> height;
    height.reserve(pixels);
    const int seam = std::max(1, size / 128);
    const float relief = static_cast<float>(size) / reliefSize;

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(size);
            const float v = static_cast<float>(y) / static_cast<float>(size);
            const float blotch = coarse.sample(u, v) * style.coarse * 2.0f;
            const float detail = fine.sample(u, v) * style.fine * 2.0f;
            const float speckle = (rng.nextFloat() - 0.5f) * style.grain;
            float shade = 1.0f + blotch + detail + speckle;
            float raised = (blotch + detail + speckle * grainDepth) * reliefDepth;
            if (style.seam && (x < seam || y < seam)) {
                shade *= 0.55f;
                raised -= seamDepth;
            }
            height.push_back(raised * relief * surface.bump);

            const glm::vec3 color = glm::clamp(style.tint * shade, 0.0f, 1.0f) * 255.0f;
            maps.albedo.rgba.insert(maps.albedo.rgba.end(),
                                    {static_cast<std::uint8_t>(color.r),
                                     static_cast<std::uint8_t>(color.g),
                                     static_cast<std::uint8_t>(color.b), 255});
            // Darker spots are a little rougher than the pale ones.
            maps.surface.rgba.insert(maps.surface.rgba.end(),
                                     {unit(surface.roughness + (1.0f - shade) * 0.3f),
                                      unit(surface.metallic), unit(surface.clearCoat), 255});
        }
    }

    // Each pixel faces away from the rise of its neighbours, which wrap round at the edges.
    const auto at = [&height, size](int x, int y) {
        return height[static_cast<std::size_t>(((y + size) % size) * size + (x + size) % size)];
    };
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const glm::vec3 normal = glm::normalize(glm::vec3(
                (at(x - 1, y) - at(x + 1, y)) * 0.5f, (at(x, y - 1) - at(x, y + 1)) * 0.5f, 1.0f));
            maps.normal.rgba.insert(maps.normal.rgba.end(),
                                    {unit(normal.x * 0.5f + 0.5f), unit(normal.y * 0.5f + 0.5f),
                                     unit(normal.z * 0.5f + 0.5f), 255});
        }
    }
    return maps;
}

Image makeMaterialTexture(world::Material material, int size, std::uint64_t seed) {
    return makeMaterialMaps(material, size, seed, SurfaceSettings{}).albedo;
}

} // namespace ns::render
