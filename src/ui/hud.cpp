#include "ui/hud.h"

#include "render/bitmap_font.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace ns::ui {
namespace {

// Style tokens from docs/UI_SPEC.md section 2.
const glm::vec4 panelFill{8 / 255.0f, 12 / 255.0f, 16 / 255.0f, 0.72f};
const glm::vec4 panelBorder{1.0f, 1.0f, 1.0f, 0.12f};
const glm::vec4 emptyCell{1.0f, 1.0f, 1.0f, 0.08f};
const glm::vec4 textPrimary{0xE6 / 255.0f, 0xED / 255.0f, 0xF3 / 255.0f, 1.0f};
const glm::vec4 textMuted{0x9F / 255.0f, 0xB0 / 255.0f, 0xBC / 255.0f, 1.0f};

constexpr float referenceHeight = 900.0f; // layout numbers are for a 1600 x 900 screen
constexpr int labelSpacing = 2;           // wide letter spacing for small labels
constexpr int meterSegments = 20;
constexpr int noiseBarCount = 5;

// The visibility and noise panel, bottom left (sections 3.4 and 3.5).
class MeterPanel {
public:
    MeterPanel(render::Canvas& canvas, int screenHeight)
        : canvas_(canvas), scale_(static_cast<float>(screenHeight) / referenceHeight),
          left_(at(32)), top_(static_cast<float>(screenHeight) - at(32) - at(height)) {}

    // Reference pixels to screen pixels, kept whole so edges stay sharp.
    float at(float reference) const { return std::round(reference * scale_); }
    float x(float reference) const { return left_ + at(reference); }
    float y(float reference) const { return top_ + at(reference); }
    int fontPixel(float reference) const {
        return std::max(1, static_cast<int>(std::lround(reference * scale_)));
    }

    void draw(const game::HudState& state, const HudConfig& config) {
        canvas_.panel(left_, top_, at(width), at(height), at(4), std::max(1.0f, at(1)), panelFill,
                      panelBorder);
        drawVisibility(state, config);
        drawNoise(state, config);
    }

private:
    static constexpr float width = 420;
    static constexpr float height = 184;

    float textWidth(std::string_view text, int pixel, int spacing) const {
        return static_cast<float>(render::textWidth(text, spacing) * pixel);
    }

    void drawVisibility(const game::HudState& state, const HudConfig& config) {
        const Band band = bandFor(state.visibility, config);
        const glm::vec4 colour = band == Band::Lit   ? config.danger
                                 : band == Band::Dim ? config.warning
                                                     : config.accent;
        const int label = fontPixel(2);

        canvas_.text(x(20), y(16), "VISIBILITY", label, labelSpacing, textMuted);
        const std::string_view name = bandName(band);
        canvas_.text(x(width - 20) - textWidth(name, label, labelSpacing), y(16), name, label,
                     labelSpacing, colour);

        const int big = fontPixel(5);
        const std::string number = std::format("{}", std::lround(state.visibility));
        canvas_.text(x(20), y(44), number, big, 1, textPrimary);
        canvas_.text(x(20) + textWidth(number, big, 1) + static_cast<float>(big),
                     y(44) + static_cast<float>((render::glyphHeight * (big)) -
                                                (render::glyphHeight * label)),
                     "%", label, 0, textMuted);

        // The segmented bar, the last segment partly filled.
        const float barLeft = x(130);
        const float barRight = x(width - 20);
        const float step = (barRight - barLeft + at(3)) / meterSegments;
        const float filled = state.visibility / 100.0f * meterSegments;
        for (int i = 0; i < meterSegments; ++i) {
            const float segmentLeft = std::round(barLeft + step * static_cast<float>(i));
            const float segmentWidth = std::round(step - at(3));
            canvas_.rect(segmentLeft, y(52), segmentWidth, at(20), emptyCell);
            const float share = std::clamp(filled - static_cast<float>(i), 0.0f, 1.0f);
            canvas_.rect(segmentLeft, y(52), std::round(segmentWidth * share), at(20), colour);
        }

        const int small = fontPixel(1.6f);
        const float scaleTop = y(84);
        canvas_.text(barLeft, scaleTop, "HIDDEN", small, labelSpacing, textMuted);
        canvas_.text(std::round((barLeft + barRight - textWidth("DIM", small, labelSpacing)) / 2),
                     scaleTop, "DIM", small, labelSpacing, textMuted);
        canvas_.text(barRight - textWidth("LIT", small, labelSpacing), scaleTop, "LIT", small,
                     labelSpacing, textMuted);
    }

    void drawNoise(const game::HudState& state, const HudConfig& config) {
        const int bars = noiseBars(state.noiseMetres, config);
        const int label = fontPixel(2);

        canvas_.text(x(20), y(112), "NOISE", label, labelSpacing, textMuted);
        canvas_.text(x(20) + textWidth("NOISE ", label, labelSpacing) + static_cast<float>(label),
                     y(112), noiseName(bars), label, labelSpacing, textPrimary);

        for (int i = 0; i < noiseBarCount; ++i) {
            const float barHeight = at(10.0f + 5.0f * static_cast<float>(i));
            canvas_.rect(x(20.0f + 21.0f * static_cast<float>(i)), y(168) - barHeight, at(16),
                         barHeight, i < bars ? config.accent : emptyCell);
        }

        const std::string_view stance = stanceName(state.stance);
        const float stanceText = textWidth(stance, label, labelSpacing);
        const float tagWidth = stanceText + 2 * at(14);
        const float tagHeight = static_cast<float>(render::glyphHeight * label) + 2 * at(9);
        const float tagLeft = x(width - 20) - tagWidth;
        const float tagTop = y(168) - tagHeight;
        canvas_.panel(tagLeft, tagTop, tagWidth, tagHeight, at(4), std::max(1.0f, at(1)),
                      panelFill, panelBorder);
        canvas_.text(tagLeft + at(14), tagTop + at(9), stance, label, labelSpacing, textPrimary);
    }

    render::Canvas& canvas_;
    float scale_;
    float left_;
    float top_;
};

} // namespace

void drawHud(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
             int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    MeterPanel(canvas, height).draw(state, config);
}

} // namespace ns::ui
