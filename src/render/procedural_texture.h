#pragma once

#include "world/level.h"

#include <cstdint>
#include <vector>

namespace ns::render {

// 8-bit RGBA pixels in sRGB colour space.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

// A square texture for a material that tiles without visible jumps.
// The same material, size and seed always give the same pixels.
Image makeMaterialTexture(world::Material material, int size, std::uint64_t seed);

} // namespace ns::render
