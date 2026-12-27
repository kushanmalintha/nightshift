#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace ns::render {

struct CanvasVertex {
    glm::vec2 position; // pixels, from the top left
    glm::vec4 color;    // sRGB with alpha
};

// Flat 2D shapes and text for one frame, as triangles. Holds no OpenGL state.
class Canvas {
public:
    void clear() { vertices_.clear(); }

    void rect(float x, float y, float width, float height, const glm::vec4& color);

    // Any four-cornered shape, corners in order round it, blending between their colours.
    void quad(const std::array<glm::vec2, 4>& corners, const std::array<glm::vec4, 4>& colors);

    // A box with rounded corners and a border drawn inside its edge.
    void panel(float x, float y, float width, float height, float radius, float borderWidth,
               const glm::vec4& fill, const glm::vec4& border);

    // A band between two circles round a centre, from the top clockwise over `share` of a
    // turn. An inner radius of 0 makes it a slice of a disc.
    void ring(const glm::vec2& centre, float innerRadius, float outerRadius, float share,
              const glm::vec4& color);

    // Top left corner at (x, y). Each font pixel is `pixel` screen pixels wide.
    void text(float x, float y, std::string_view text, int pixel, int spacing,
              const glm::vec4& color);

    std::span<const CanvasVertex> vertices() const { return vertices_; }

private:
    void triangle(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c,
                  const glm::vec4& color);

    std::vector<CanvasVertex> vertices_;
};

} // namespace ns::render
