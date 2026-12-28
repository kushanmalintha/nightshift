#include "render/procedural_texture.h"

#include "core/assert.h"
#include "core/rng.h"

#include <glm/common.hpp>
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
    case world::Material::Count:
        break;
    }
    NS_ASSERT(false, "unknown material");
    return {};
}

} // namespace

Image makeMaterialTexture(world::Material material, int size, std::uint64_t seed) {
    NS_ASSERT(size >= 16, "material textures need at least 16 pixels per side");

    const Style style = styleFor(material);
    core::Rng rng(seed, static_cast<std::uint64_t>(material)); // one stream per material
    const TileNoise coarse(rng, style.coarseX, style.coarseY);
    const TileNoise fine(rng, style.fineX, style.fineY);

    Image image{size, size, {}};
    image.rgba.reserve(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4);
    const int seam = std::max(1, size / 128);

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(size);
            const float v = static_cast<float>(y) / static_cast<float>(size);
            float shade = 1.0f + coarse.sample(u, v) * style.coarse * 2.0f +
                          fine.sample(u, v) * style.fine * 2.0f +
                          (rng.nextFloat() - 0.5f) * style.grain;
            if (style.seam && (x < seam || y < seam)) {
                shade *= 0.55f;
            }
            const glm::vec3 color = glm::clamp(style.tint * shade, 0.0f, 1.0f) * 255.0f;
            image.rgba.insert(image.rgba.end(),
                              {static_cast<std::uint8_t>(color.r),
                               static_cast<std::uint8_t>(color.g),
                               static_cast<std::uint8_t>(color.b), 255});
        }
    }
    return image;
}

} // namespace ns::render
