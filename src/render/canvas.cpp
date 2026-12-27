#include "render/canvas.h"

#include "render/bitmap_font.h"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace ns::render {
namespace {

constexpr int cornerSegments = 4;
constexpr int ringSegments = 48; // round a whole circle
using Outline = std::array<glm::vec2, 4 * (cornerSegments + 1)>;

// The edge of a rounded box, clockwise from the start of the top left corner.
Outline roundedOutline(float x, float y, float width, float height, float radius) {
    radius = std::clamp(radius, 0.0f, std::min(width, height) * 0.5f);
    const glm::vec2 centres[4] = {{x + radius, y + radius},
                                  {x + width - radius, y + radius},
                                  {x + width - radius, y + height - radius},
                                  {x + radius, y + height - radius}};
    Outline outline{};
    std::size_t next = 0;
    for (int corner = 0; corner < 4; ++corner) {
        for (int i = 0; i <= cornerSegments; ++i) {
            const float angle = glm::radians(180.0f + 90.0f * static_cast<float>(corner) +
                                             90.0f * static_cast<float>(i) / cornerSegments);
            outline[next++] =
                centres[corner] + radius * glm::vec2(glm::cos(angle), glm::sin(angle));
        }
    }
    return outline;
}

} // namespace

void Canvas::triangle(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c,
                      const glm::vec4& color) {
    vertices_.push_back({a, color});
    vertices_.push_back({b, color});
    vertices_.push_back({c, color});
}

void Canvas::rect(float x, float y, float width, float height, const glm::vec4& color) {
    if (width <= 0.0f || height <= 0.0f) {
        return;
    }
    const glm::vec2 topLeft{x, y};
    const glm::vec2 topRight{x + width, y};
    const glm::vec2 bottomRight{x + width, y + height};
    const glm::vec2 bottomLeft{x, y + height};
    triangle(topLeft, topRight, bottomRight, color);
    triangle(topLeft, bottomRight, bottomLeft, color);
}

void Canvas::quad(const std::array<glm::vec2, 4>& corners,
                  const std::array<glm::vec4, 4>& colors) {
    for (const std::size_t i : {0, 1, 2, 0, 2, 3}) {
        vertices_.push_back({corners[i], colors[i]});
    }
}

void Canvas::panel(float x, float y, float width, float height, float radius, float borderWidth,
                   const glm::vec4& fill, const glm::vec4& border) {
    const Outline outer = roundedOutline(x, y, width, height, radius);
    const Outline inner =
        roundedOutline(x + borderWidth, y + borderWidth, width - 2.0f * borderWidth,
                       height - 2.0f * borderWidth, radius - borderWidth);
    const glm::vec2 centre{x + width * 0.5f, y + height * 0.5f};

    // The border is a ring around the fill, so see-through colours do not stack.
    for (std::size_t i = 0; i < outer.size(); ++i) {
        const std::size_t next = (i + 1) % outer.size();
        triangle(centre, inner[i], inner[next], fill);
        triangle(outer[i], outer[next], inner[next], border);
        triangle(outer[i], inner[next], inner[i], border);
    }
}

void Canvas::ring(const glm::vec2& centre, float innerRadius, float outerRadius, float share,
                  const glm::vec4& color) {
    share = std::clamp(share, 0.0f, 1.0f);
    const int segments = static_cast<int>(std::ceil(share * ringSegments));
    const auto at = [&](int i, float radius) {
        // Clockwise on screen, where y points down, starting at the top.
        const float angle = glm::radians(-90.0f + 360.0f * share * static_cast<float>(i) /
                                                      static_cast<float>(segments));
        return centre + radius * glm::vec2(glm::cos(angle), glm::sin(angle));
    };
    for (int i = 0; i < segments; ++i) {
        triangle(at(i, outerRadius), at(i + 1, outerRadius), at(i + 1, innerRadius), color);
        if (innerRadius > 0.0f) {
            triangle(at(i, outerRadius), at(i + 1, innerRadius), at(i, innerRadius), color);
        }
    }
}

void Canvas::text(float x, float y, std::string_view text, int pixel, int spacing,
                  const glm::vec4& color) {
    const auto size = static_cast<float>(pixel);
    for (const char character : text) {
        const Glyph& glyph = glyphFor(character);
        for (int row = 0; row < glyphHeight; ++row) {
            // Neighbouring pixels in a row become one rectangle.
            int start = -1;
            for (int column = 0; column <= glyphWidth; ++column) {
                const bool lit = column < glyphWidth &&
                                 (glyph[static_cast<std::size_t>(row)] >>
                                  (glyphWidth - 1 - column) & 1) != 0;
                if (lit && start < 0) {
                    start = column;
                } else if (!lit && start >= 0) {
                    rect(x + static_cast<float>(start) * size, y + static_cast<float>(row) * size,
                         static_cast<float>(column - start) * size, size, color);
                    start = -1;
                }
            }
        }
        x += static_cast<float>(glyphWidth + spacing) * size;
    }
}

} // namespace ns::render
