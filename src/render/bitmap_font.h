#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ns::render {

// Our own pixel font: capitals, digits and some punctuation, 5 wide and 7 tall.
inline constexpr int glyphWidth = 5;
inline constexpr int glyphHeight = 7;

// One byte per row from the top; bit 4 is the left column.
using Glyph = std::array<std::uint8_t, glyphHeight>;

// Small letters use the capitals. A space is empty, anything unknown shows as '?'.
const Glyph& glyphFor(char character);

// Width in font pixels, with spacing empty columns between characters.
int textWidth(std::string_view text, int spacing);

} // namespace ns::render
