#pragma once

#include <cstdint>
#include <vector>

namespace ns::render {

// 8-bit RGBA pixels in sRGB colour space.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

// A square metal panel: speckled noise, a dark seam around the edge and four rivets.
// The same size and seed always give the same pixels.
Image makePanelTexture(int size, std::uint64_t seed);

} // namespace ns::render
