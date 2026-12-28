// Draws the game's icon and writes it as an .ico file. The build runs it:
//   nightshift_icon <file.ico>
// The picture: a lamp's cone of light at night, and somebody standing just outside it.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

struct Color {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
};

Color mix(const Color& from, const Color& to, float t) {
    return {from.r + (to.r - from.r) * t, from.g + (to.g - from.g) * t,
            from.b + (to.b - from.b) * t, from.a + (to.a - from.a) * t};
}

constexpr Color skyTop{0.075f, 0.110f, 0.190f, 1.0f};
constexpr Color skyBottom{0.030f, 0.045f, 0.085f, 1.0f};
constexpr Color ground{0.085f, 0.115f, 0.180f, 1.0f};
constexpr Color rim{0.200f, 0.275f, 0.400f, 1.0f};
constexpr Color lampLight{1.000f, 0.780f, 0.430f, 1.0f};
constexpr Color lampHot{1.000f, 0.940f, 0.780f, 1.0f};
constexpr Color figure{0.500f, 0.730f, 0.960f, 1.0f}; // the cool blue of the display

// How far outside a rounded box a point is; below zero it is inside.
float roundedBox(float x, float y, float centerX, float centerY, float halfWidth,
                 float halfHeight, float radius) {
    const float dx = std::abs(x - centerX) - halfWidth + radius;
    const float dy = std::abs(y - centerY) - halfHeight + radius;
    return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) +
           std::min(std::max(dx, dy), 0.0f) - radius;
}

// The picture at a point, from 0 to 1 across and down. Small sizes leave out the fine parts and
// have a bigger figure.
Color colorAt(float x, float y, bool small) {
    constexpr float floorY = 0.80f;
    constexpr float lampX = 0.37f;
    constexpr float lampY = 0.19f;
    const float edge = roundedBox(x, y, 0.5f, 0.5f, 0.48f, 0.48f, 0.19f);
    if (edge > 0.0f) {
        return {};
    }
    Color color = y < floorY ? mix(skyTop, skyBottom, y / floorY) : ground;

    // The cone, thinning towards the floor, and its pool there.
    const float down = (y - lampY) / (floorY - lampY);
    if (down > 0.0f && down <= 1.0f && std::abs(x - lampX) < 0.05f + 0.24f * down) {
        color = mix(color, lampLight, 0.95f - 0.45f * down);
    }
    const float poolX = (x - lampX) / 0.29f;
    const float poolY = (y - floorY) / 0.055f;
    if (poolX * poolX + poolY * poolY < 1.0f) {
        color = mix(color, lampLight, 0.9f);
    }
    if (roundedBox(x, y, lampX, lampY, small ? 0.10f : 0.085f, 0.035f, 0.015f) < 0.0f) {
        color = lampHot;
    }

    const float personX = small ? 0.81f : 0.80f;
    const float head = small ? 0.085f : 0.066f;
    const float shoulders = small ? 0.095f : 0.080f;
    const float headY = small ? 0.45f : 0.475f;
    const float bodyTop = headY + head + (small ? 0.0f : 0.018f);
    const float bodyBottom = floorY + 0.03f;
    if (std::hypot(x - personX, y - headY) < head ||
        roundedBox(x, y, personX, (bodyTop + bodyBottom) * 0.5f, shoulders,
                   (bodyBottom - bodyTop) * 0.5f, 0.055f) < 0.0f) {
        color = figure;
    }
    if (!small && edge > -0.016f) { // so that it stands out from a dark taskbar
        color = rim;
    }
    return color;
}

// Blue, green, red and opacity for each pixel, from the bottom row up, as a bitmap has them.
std::vector<std::uint8_t> draw(int size) {
    constexpr int samples = 8; // along each side of a pixel, for smooth edges
    std::vector<std::uint8_t> pixels;
    for (int row = size - 1; row >= 0; --row) {
        for (int column = 0; column < size; ++column) {
            Color sum;
            for (int i = 0; i < samples * samples; ++i) {
                const float dx = (static_cast<float>(i % samples) + 0.5f) / samples;
                const float dy = (static_cast<float>(i / samples) + 0.5f) / samples;
                const Color c = colorAt((static_cast<float>(column) + dx) / static_cast<float>(size),
                                        (static_cast<float>(row) + dy) / static_cast<float>(size),
                                        size <= 32);
                sum = {sum.r + c.r * c.a, sum.g + c.g * c.a, sum.b + c.b * c.a, sum.a + c.a};
            }
            const auto byte = [](float value) {
                return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
            };
            const float solid = std::max(sum.a, 1.0f);
            pixels.push_back(byte(sum.b / solid));
            pixels.push_back(byte(sum.g / solid));
            pixels.push_back(byte(sum.r / solid));
            pixels.push_back(byte(sum.a / static_cast<float>(samples * samples)));
        }
    }
    return pixels;
}

void put(std::vector<std::uint8_t>& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
}

// One picture of the file: a bitmap header, the pixels, and the old one-bit mask left empty.
std::vector<std::uint8_t> bitmap(int size) {
    const auto side = static_cast<std::uint32_t>(size);
    std::vector<std::uint8_t> out;
    put(out, 40, 4); // size of the header
    put(out, side, 4);
    put(out, side * 2, 4); // the height counts the mask as well
    put(out, 1, 2);
    put(out, 32, 2);
    for (int i = 0; i < 6; ++i) { // no compression, and nothing to say about the rest
        put(out, 0, 4);
    }
    const std::vector<std::uint8_t> pixels = draw(size);
    out.insert(out.end(), pixels.begin(), pixels.end());
    const std::uint32_t maskRow = (side + 31) / 32 * 4;
    out.insert(out.end(), maskRow * side, std::uint8_t{0});
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "nightshift_icon <file.ico>\n";
        return EXIT_FAILURE;
    }
    constexpr std::array sizes{16, 20, 24, 32, 40, 48, 64, 128, 256};
    std::vector<std::uint8_t> list;
    std::vector<std::uint8_t> pictures;
    put(list, 0, 2);
    put(list, 1, 2); // an icon
    put(list, static_cast<std::uint32_t>(sizes.size()), 2);
    const std::uint32_t start = 6 + 16 * static_cast<std::uint32_t>(sizes.size());
    for (const int size : sizes) {
        const std::vector<std::uint8_t> picture = bitmap(size);
        const std::uint32_t side = size == 256 ? 0u : static_cast<std::uint32_t>(size);
        put(list, side, 1);
        put(list, side, 1);
        put(list, 0, 2);
        put(list, 1, 2);
        put(list, 32, 2);
        put(list, static_cast<std::uint32_t>(picture.size()), 4);
        put(list, start + static_cast<std::uint32_t>(pictures.size()), 4);
        pictures.insert(pictures.end(), picture.begin(), picture.end());
    }
    std::ofstream file(argv[1], std::ios::binary | std::ios::trunc);
    for (const auto* part : {&list, &pictures}) {
        file.write(reinterpret_cast<const char*>(part->data()),
                   static_cast<std::streamsize>(part->size()));
    }
    file.flush();
    if (!file) {
        std::cerr << "Could not write " << argv[1] << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
