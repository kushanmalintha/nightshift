#include "render/procedural_texture.h"

#include "core/assert.h"
#include "core/rng.h"

#include <algorithm>

namespace ns::render {

Image makePanelTexture(int size, std::uint64_t seed) {
    NS_ASSERT(size >= 16, "the panel texture needs at least 16 pixels per side");

    core::Rng rng(seed);
    Image image{size, size, {}};
    image.rgba.reserve(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4);

    const int seam = size / 32;
    const int rivetInset = size / 8;
    const int rivetRadius = size / 32;

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            float shade = 0.55f + (rng.nextFloat() - 0.5f) * 0.12f;

            const int edge = std::min({x, y, size - 1 - x, size - 1 - y});
            if (edge < seam) {
                shade *= 0.45f;
            }

            const int dx = std::min(x, size - 1 - x) - rivetInset;
            const int dy = std::min(y, size - 1 - y) - rivetInset;
            if (dx * dx + dy * dy <= rivetRadius * rivetRadius) {
                shade *= 1.45f;
            }

            const auto channel = [shade](float tint) {
                return static_cast<std::uint8_t>(std::clamp(shade * tint, 0.0f, 1.0f) * 255.0f);
            };
            // Slightly blue-grey.
            image.rgba.insert(image.rgba.end(), {channel(0.92f), channel(0.97f), channel(1.08f), 255});
        }
    }
    return image;
}

} // namespace ns::render
