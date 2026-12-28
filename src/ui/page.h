#pragma once

// Shared by the menu screens. Not for use outside ui.
#include "game/flow.h"
#include "render/bitmap_font.h"
#include "render/canvas.h"
#include "ui/hud_config.h"
#include "ui/menus.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <string_view>

namespace ns::ui::page {

using game::MenuItem;

// Style tokens from docs/UI_SPEC.md section 2.
inline const glm::vec4 background{5 / 255.0f, 8 / 255.0f, 12 / 255.0f, 1.0f};
inline const glm::vec4 gridLine{1.0f, 1.0f, 1.0f, 0.025f};
inline const glm::vec4 panelFill{12 / 255.0f, 18 / 255.0f, 24 / 255.0f, 0.94f};
inline const glm::vec4 slabFill{10 / 255.0f, 16 / 255.0f, 22 / 255.0f, 1.0f};
inline const glm::vec4 panelBorder{1.0f, 1.0f, 1.0f, 0.12f};
inline const glm::vec4 textPrimary{0xE6 / 255.0f, 0xED / 255.0f, 0xF3 / 255.0f, 1.0f};
inline const glm::vec4 textSecondary{0xB4 / 255.0f, 0xC3 / 255.0f, 0xCE / 255.0f, 1.0f};
inline const glm::vec4 textMuted{0x9F / 255.0f, 0xB0 / 255.0f, 0xBC / 255.0f, 1.0f};
inline const glm::vec4 onAccent{0.02f, 0.04f, 0.06f, 1.0f};
inline const glm::vec4 dimmed{0.0f, 0.0f, 0.0f, 0.72f};

inline constexpr int spaced = 2; // wide letter spacing for small labels

inline std::string upper(std::string_view text) {
    std::string result(text);
    for (char& c : result) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return result;
}

// Drawing in the units of a 1600 by 900 screen, centred on whatever there really is.
class Page {
public:
    Page(render::Canvas& canvas, const HudConfig& config, int width, int height)
        : canvas(canvas), config(config), width_(static_cast<float>(width)),
          height_(static_cast<float>(height)),
          scale_(std::min(width_ / 1600.0f, height_ / 900.0f)),
          left_((width_ - 1600.0f * scale_) / 2.0f), top_((height_ - 900.0f * scale_) / 2.0f) {}

    float x(float reference) const { return std::round(left_ + reference * scale_); }
    float y(float reference) const { return std::round(top_ + reference * scale_); }
    float size(float reference) const { return std::round(reference * scale_); }
    int pixel(float reference) const {
        return std::max(1, static_cast<int>(std::lround(reference * scale_)));
    }
    Rect rect(float atX, float atY, float wide, float tall) const {
        return {x(atX), y(atY), size(wide), size(tall)};
    }
    float textWidth(std::string_view text, float pixelSize, int spacing) const {
        return static_cast<float>(render::textWidth(text, spacing) * pixel(pixelSize));
    }

    void backdrop() {
        canvas.rect(0, 0, width_, height_, background);
        const float step = std::max(8.0f, size(40));
        const float line = std::max(1.0f, size(1));
        for (float at = 0.0f; at < width_; at += step) {
            canvas.rect(at, 0, line, height_, gridLine);
        }
        for (float at = 0.0f; at < height_; at += step) {
            canvas.rect(0, at, width_, line, gridLine);
        }
    }
    void dim() { canvas.rect(0, 0, width_, height_, dimmed); }

    void panel(float atX, float atY, float wide, float tall,
               const glm::vec4& fill = panelFill, const glm::vec4& border = panelBorder,
               float borderWidth = 1.0f) {
        canvas.panel(x(atX), y(atY), size(wide), size(tall), size(4),
                     std::max(1.0f, size(borderWidth)), fill, border);
    }
    void text(float atX, float atY, std::string_view what, float pixelSize,
              const glm::vec4& colour, int spacing = 1) {
        canvas.text(x(atX), y(atY), what, pixel(pixelSize), spacing, colour);
    }
    // Ending at atX.
    void textRight(float atX, float atY, std::string_view what, float pixelSize,
                   const glm::vec4& colour, int spacing = 1) {
        canvas.text(x(atX) - textWidth(what, pixelSize, spacing), y(atY), what, pixel(pixelSize),
                    spacing, colour);
    }
    void textCentred(float atX, float atY, std::string_view what, float pixelSize,
                     const glm::vec4& colour, int spacing = 1) {
        canvas.text(std::round(x(atX) - textWidth(what, pixelSize, spacing) / 2.0f), y(atY), what,
                    pixel(pixelSize), spacing, colour);
    }

    // Text no wider than `wide`, smaller if it has to be: whole font pixels do not scale
    // evenly with the screen.
    void fitted(float atX, float atY, std::string_view what, float pixelSize, float wide,
                const glm::vec4& colour, int spacing = 1, bool centred = false) {
        int font = pixel(pixelSize);
        const int columns = render::textWidth(what, spacing);
        while (font > 1 && static_cast<float>(columns * font) > size(wide)) {
            --font;
        }
        const float across = centred ? std::round(x(atX) - static_cast<float>(columns * font) / 2.0f)
                                     : x(atX);
        canvas.text(across, y(atY), what, font, spacing, colour);
    }
    // How many characters of this size a line this wide holds.
    std::size_t fits(float wide, float pixelSize) const {
        return static_cast<std::size_t>(
            size(wide) / static_cast<float>((render::glyphWidth + 1) * pixel(pixelSize)));
    }

    void diamond(float atX, float atY, float radius, const glm::vec4& colour) {
        const glm::vec2 c{x(atX), y(atY)};
        const float r = size(radius);
        canvas.quad({c + glm::vec2(0, -r), c + glm::vec2(r, 0), c + glm::vec2(0, r),
                     c + glm::vec2(-r, 0)},
                    {colour, colour, colour, colour});
    }
    void dot(float atX, float atY, float radius, const glm::vec4& colour) {
        canvas.ring({x(atX), y(atY)}, 0.0f, size(radius), 1.0f, colour);
    }
    // A numbered circle, filled when chosen.
    void badge(float atX, float atY, std::size_t number, bool chosen) {
        const glm::vec2 c{x(atX), y(atY)};
        canvas.ring(c, 0.0f, size(15), 1.0f, chosen ? config.accent : background);
        canvas.ring(c, size(13), size(15), 1.0f, chosen ? config.accent : textMuted);
        textCentred(atX, atY - 7, std::to_string(number), 2, chosen ? onAccent : textPrimary);
    }

    // A dashed line, level or upright, in reference units.
    void dashes(glm::vec2 from, glm::vec2 to, const glm::vec4& colour) {
        const float length = glm::length(to - from);
        if (length < 1.0f) {
            return;
        }
        const glm::vec2 step = (to - from) / length;
        for (float at = 0.0f; at < length; at += 14.0f) {
            const glm::vec2 a = from + step * at;
            const glm::vec2 b = from + step * std::min(length, at + 8.0f);
            canvas.rect(x(std::min(a.x, b.x)) - size(1.5f), y(std::min(a.y, b.y)) - size(1.5f),
                        size(std::abs(b.x - a.x)) + size(3), size(std::abs(b.y - a.y)) + size(3),
                        colour);
        }
    }

    // A button. The main way onward is filled; the one with the focus has a bright edge.
    Rect button(float atX, float atY, float wide, float tall, const MenuItem& item, bool focused,
                bool primary) {
        glm::vec4 fill = primary ? config.accent : panelFill;
        glm::vec4 ink = primary ? onAccent : textPrimary;
        glm::vec4 border = primary ? config.accent : glm::vec4(1.0f, 1.0f, 1.0f, 0.3f);
        if (!item.enabled) {
            fill = panelFill;
            ink = {textMuted.r, textMuted.g, textMuted.b, 0.45f};
            border = panelBorder;
        }
        panel(atX, atY, wide, tall, fill, border);
        fitted(atX + wide / 2.0f, atY + tall / 2.0f - 7.0f, item.label, 2, wide - 20.0f, ink,
               spaced, true);
        if (focused) {
            focusRing(atX, atY, wide, tall);
        }
        return rect(atX, atY, wide, tall);
    }
    void focusRing(float atX, float atY, float wide, float tall) {
        canvas.panel(x(atX) - size(5), y(atY) - size(5), size(wide) + size(10),
                     size(tall) + size(10), size(6), std::max(1.0f, size(2)),
                     {0.0f, 0.0f, 0.0f, 0.0f}, textPrimary);
    }

    render::Canvas& canvas;
    const HudConfig& config;

private:
    float width_;
    float height_;
    float scale_;
    float left_;
    float top_;
};

} // namespace ns::ui::page
