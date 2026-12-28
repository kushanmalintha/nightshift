#pragma once

#include "world/level.h"

#include <cstdint>
#include <vector>

namespace ns::render {

// 8-bit RGBA pixels: colours in sRGB space, other maps as plain numbers.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

// How a surface answers to light.
struct SurfaceSettings {
    float roughness = 0.9f; // 0 a mirror, 1 matt
    float metallic = 0.0f;
    float bump = 0.0f;      // how deep its relief looks; 0 is flat
    float clearCoat = 0.0f; // a glossy layer on top, 0 none to 1 full
};

// The maps of one material, all the same size and laid out alike.
struct MaterialMaps {
    Image albedo;  // colour
    Image normal;  // which way each pixel faces, 0 to 255 for -1 to 1; z points out
    Image surface; // red roughness, green metallic, blue clear coat
};

// The maps of a material, which tile without visible jumps. The same arguments always give
// the same pixels.
MaterialMaps makeMaterialMaps(world::Material material, int size, std::uint64_t seed,
                              const SurfaceSettings& surface);

// A square texture for a material that tiles without visible jumps.
// The same material, size and seed always give the same pixels.
Image makeMaterialTexture(world::Material material, int size, std::uint64_t seed);

} // namespace ns::render
