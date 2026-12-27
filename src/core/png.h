#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ns::core {

// Encodes an 8-bit RGB image (rows top to bottom) as an uncompressed PNG, used for screenshots.
// Returns an empty vector if the size does not match the pixel data.
std::vector<std::uint8_t> encodePng(int width, int height, std::span<const std::uint8_t> rgb);

std::uint32_t crc32(std::span<const std::uint8_t> data);

} // namespace ns::core
