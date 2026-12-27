#include "ui/hud.h"

#include "render/bitmap_font.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

#include <glm/gtc/constants.hpp>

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

// The ring over a guard's head (section 3.7): it fills as detection builds.
void drawMarker(render::Canvas& canvas, const game::AwarenessMarker& marker,
                const HudConfig& config, int width, int height) {
    const float scale = static_cast<float>(height) / referenceHeight;
    const glm::vec2 centre{std::round(marker.position.x * static_cast<float>(width)),
                           std::round(marker.position.y * static_cast<float>(height))};
    const float radius = config.ringRadius * scale;
    const float inner = radius - config.ringWidth * scale;
    const glm::vec4 colour = marker.detected ? config.danger : config.warning;

    canvas.ring(centre, 0.0f, inner, 1.0f, panelFill);
    canvas.ring(centre, inner, radius, 1.0f, panelFill);
    canvas.ring(centre, inner, radius, marker.fill, colour);

    // The icon says the same as the colour.
    const int icon = std::max(1, static_cast<int>(std::lround(3.0f * scale)));
    canvas.text(centre.x - static_cast<float>(render::glyphWidth * icon) / 2.0f,
                centre.y - static_cast<float>(render::glyphHeight * icon) / 2.0f,
                marker.detected ? "!" : "?", icon, 0, colour);

    const std::string_view label = marker.detected    ? "ALERT"
                                   : marker.searching ? "SEARCHING"
                                   : marker.attending ? "SUSPICIOUS"
                                                      : "";
    if (!label.empty()) {
        const int small = std::max(1, static_cast<int>(std::lround(1.6f * scale)));
        const auto textWide =
            static_cast<float>(render::textWidth(label, labelSpacing) * small);
        canvas.text(std::round(centre.x - textWide / 2.0f), std::round(centre.y + radius + 4 * scale),
                    label, small, labelSpacing, colour);
    }
}

float scaleFor(int height) {
    return static_cast<float>(height) / referenceHeight;
}

int pixelFor(float reference, float scale) {
    return std::max(1, static_cast<int>(std::lround(reference * scale)));
}

// Draws text with its middle at x.
void centredText(render::Canvas& canvas, float x, float y, std::string_view text, int pixel,
                 int spacing, const glm::vec4& colour) {
    const auto wide = static_cast<float>(render::textWidth(text, spacing) * pixel);
    canvas.text(std::round(x - wide / 2.0f), std::round(y), text, pixel, spacing, colour);
}

// The banner icons, so that the state does not rest on colour alone.
using Icon = std::array<std::string_view, 7>;
constexpr Icon eyeIcon{"...#####...", ".##.....##.", "#...###...#", "#...###...#",
                       "#...###...#", ".##.....##.", "...#####..."};
constexpr Icon hiddenIcon{"...#####.##", ".##.....##.", "#...###.#.#", "#...##.#..#",
                          "#...#.#...#", ".##.#...##.", "..######..."};
constexpr Icon alarmIcon{".....#.....", "...#####...", "..#######..", "..#######..",
                         "..#######..", ".#########.", "....###...."};
constexpr Icon lockIcon{"...#####...", "..##...##..", "..##...##..", ".#########.",
                        ".####.####.", ".####.####.", ".#########."};
constexpr int iconWidth = 11;

void drawIcon(render::Canvas& canvas, const Icon& icon, float x, float y, int pixel,
              const glm::vec4& colour) {
    const auto size = static_cast<float>(pixel);
    for (std::size_t row = 0; row < icon.size(); ++row) {
        for (std::size_t column = 0; column < icon[row].size(); ++column) {
            if (icon[row][column] == '#') {
                canvas.rect(x + static_cast<float>(column) * size,
                            y + static_cast<float>(row) * size, size, size, colour);
            }
        }
    }
}

// The status banner, top centre (section 3.2).
void drawStatus(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                int width, int height) {
    using game::SecurityStatus;
    const float scale = scaleFor(height);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const float middle = std::round(static_cast<float>(width) / 2.0f);
    const bool countdown = state.lockdownSeconds >= 0.0f;

    // Wide enough for the line under the word, whose pixels do not scale evenly.
    const int small = pixelFor(1.6f, scale);
    const std::string alerted =
        std::format("{} OF {} GUARDS ALERTED", state.guardsAlerted, state.guardCount);
    const float half = std::max(
        at(180), static_cast<float>(render::textWidth(alerted, labelSpacing) * small) / 2.0f +
                     at(16));
    canvas.panel(middle - half, at(28), half * 2.0f, at(countdown ? 104.0f : 80.0f), at(4),
                 std::max(1.0f, at(1)), panelFill, panelBorder);

    glm::vec4 colour = config.accent;
    const Icon* icon = &hiddenIcon;
    bool pulses = false;
    switch (state.status) {
    case SecurityStatus::Undetected: break;
    case SecurityStatus::Suspected:
        colour = config.warning;
        icon = &eyeIcon;
        break;
    case SecurityStatus::Hunted:
        colour = config.warning;
        icon = &eyeIcon;
        pulses = true;
        break;
    case SecurityStatus::Spotted:
        colour = config.danger;
        icon = &alarmIcon;
        pulses = true;
        break;
    case SecurityStatus::Lockdown:
        colour = config.danger;
        icon = &lockIcon;
        break;
    }
    if (pulses) {
        const float beat = std::cos(glm::two_pi<float>() * state.seconds / config.pulseSeconds);
        colour.a = 0.7f + 0.3f * beat;
    }

    const int big = pixelFor(3.4f, scale);
    const std::string_view word = statusName(state.status);
    const auto wordWide = static_cast<float>(render::textWidth(word, labelSpacing) * big);
    const float iconWide = static_cast<float>(iconWidth * big);
    const float gap = at(12);
    const float left = std::round(middle - (iconWide + gap + wordWide) / 2.0f);
    drawIcon(canvas, *icon, left, at(44), big, colour);
    canvas.text(left + iconWide + gap, at(44), word, big, labelSpacing, colour);

    centredText(canvas, middle, at(80), alerted, small, labelSpacing, textMuted);
    if (countdown) {
        centredText(canvas, middle, at(104),
                    std::format("LOCKDOWN IN {} S",
                                static_cast<int>(std::ceil(state.lockdownSeconds))),
                    small, labelSpacing, config.danger);
    }
}

// Red edges after being hurt (section 3.11).
void drawDamage(render::Canvas& canvas, float flash, const HudConfig& config, int width,
                int height) {
    if (flash <= 0.0f) {
        return;
    }
    const auto w = static_cast<float>(width);
    const auto h = static_cast<float>(height);
    const float deep = std::round(config.damageEdgeShare * h);
    glm::vec4 edge = config.danger;
    edge.a = config.damageOpacity * flash;
    glm::vec4 inner = edge;
    inner.a = 0.0f;
    const std::array<glm::vec4, 4> colours{edge, edge, inner, inner};

    canvas.quad({glm::vec2{0, 0}, {w, 0}, {w - deep, deep}, {deep, deep}}, colours);
    canvas.quad({glm::vec2{w, 0}, {w, h}, {w - deep, h - deep}, {w - deep, deep}}, colours);
    canvas.quad({glm::vec2{w, h}, {0, h}, {deep, h - deep}, {w - deep, h - deep}}, colours);
    canvas.quad({glm::vec2{0, h}, {0, 0}, {deep, deep}, {deep, h - deep}}, colours);
}

// The gadget slots' pictures.
using GadgetIcon = std::array<std::string_view, 11>;
constexpr GadgetIcon batonIcon{".........##", "........###", ".......###.", "......###..",
                               ".....###...", "....###....", "...###.....", "..###......",
                               ".##........", "##.........", "#.........."};
constexpr GadgetIcon pistolIcon{"...........", "...........", "###########", "#.........#",
                                "###########", "...##.#....", "..##..#....", "..##.......",
                                ".##........", ".##........", "..........."};
constexpr GadgetIcon coinIcon{"...#####...", "..#.....#..", ".#..###..#.", "#..#...#..#",
                              "#.#..#..#.#", "#.#.###.#.#", "#.#..#..#.#", "#..#...#..#",
                              ".#..###..#.", "..#.....#..", "...#####..."};
constexpr GadgetIcon pickIcon{"...........", "........##.", ".......#...", "......#....",
                              ".....#.....", "....#......", "...#.......", "..#........",
                              ".###.......", ".#.#.......", ".###......."};

// The four gadget slots, bottom right (section 3.6).
void drawGadgets(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                 int width, int height) {
    const float scale = scaleFor(height);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const float size = at(76);
    const float gap = at(10);
    const float right = static_cast<float>(width) - at(32);
    const float top = static_cast<float>(height) - at(32) - size;
    constexpr auto count = static_cast<int>(game::gadgetCount);
    const std::array<const GadgetIcon*, game::gadgetCount> icons{&batonIcon, &pistolIcon,
                                                                 &coinIcon, &pickIcon};
    const int small = pixelFor(1.6f, scale);
    const int iconPixel = pixelFor(3.0f, scale);

    for (int i = 0; i < count; ++i) {
        const float left = right - static_cast<float>(count - i) * size -
                           static_cast<float>(count - 1 - i) * gap;
        const bool selected = static_cast<int>(state.selected) == i;
        const int held = state.gadgets[static_cast<std::size_t>(i)];
        glm::vec4 fill = panelFill;
        if (selected) {
            fill = {config.accent.r * 0.25f, config.accent.g * 0.25f, config.accent.b * 0.25f,
                    panelFill.a};
        }
        canvas.panel(left, top, size, size, at(4), std::max(1.0f, at(selected ? 2.0f : 1.0f)), fill,
                     selected ? config.accent : panelBorder);

        glm::vec4 ink = selected ? config.accent : textPrimary;
        ink.a = held == 0 ? 0.3f : 1.0f; // none left
        canvas.text(left + at(8), top + at(8), std::to_string(i + 1), small, 0,
                    selected ? config.accent : textMuted);

        const GadgetIcon& icon = *icons[static_cast<std::size_t>(i)];
        const auto pixel = static_cast<float>(iconPixel);
        const float iconLeft = std::round(left + (size - 11 * pixel) / 2);
        const float iconTop = std::round(top + (size - 11 * pixel) / 2);
        for (std::size_t row = 0; row < icon.size(); ++row) {
            for (std::size_t column = 0; column < icon[row].size(); ++column) {
                if (icon[row][column] == '#') {
                    canvas.rect(iconLeft + static_cast<float>(column) * pixel,
                                iconTop + static_cast<float>(row) * pixel, pixel, pixel, ink);
                }
            }
        }

        if (held >= 0) {
            const std::string text = std::format("X{}", held);
            const auto wide = static_cast<float>(render::textWidth(text, 1) * small);
            canvas.text(left + size - at(7) - wide,
                        top + size - at(7) - static_cast<float>(render::glyphHeight * small), text,
                        small, 1, ink);
        }
        // Draining while the gadget is not ready.
        if (selected && state.cooldown > 0.0f) {
            const float covered = std::round(size * std::min(1.0f, state.cooldown));
            canvas.rect(left, top + size - covered, size, covered, {0.0f, 0.0f, 0.0f, 0.55f});
        }
    }

    const std::string_view hint = gadgetHint(state.selected);
    const auto wide = static_cast<float>(render::textWidth(hint, labelSpacing) * small);
    canvas.text(right - wide, top - at(22), hint, small, labelSpacing, textMuted);
}

// The dot at the centre, a ring over something to act on (section 3.10), and what the
// interaction key would do (section 3.9).
void drawPrompt(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                int width, int height) {
    using game::Action;
    const float scale = scaleFor(height);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const glm::vec2 centre{std::round(static_cast<float>(width) / 2.0f),
                           std::round(static_cast<float>(height) / 2.0f)};

    const bool object = state.prompt != Action::None && state.prompt != Action::DropBody;
    if (object) {
        canvas.ring(centre, at(5), at(8), 1.0f, textPrimary);
    } else {
        canvas.ring(centre, 0.0f, std::max(1.0f, at(4)), 1.0f, textPrimary);
    }
    if (state.prompt == Action::None) {
        return;
    }

    const std::string_view label = actionName(state.prompt);
    const int pixel = pixelFor(2, scale);
    const bool usable = state.prompt != Action::LockedDoor;
    const bool working = state.progress >= 0.0f;
    const float cap = at(36);
    const float gap = at(12);
    const float textWide = static_cast<float>(render::textWidth(label, 1) * pixel);
    const float labelWide = textWide + at(28);
    const float whole = labelWide + (usable ? cap + gap : 0.0f);
    const float top = centre.y + at(110);
    float left = std::round(centre.x - whole / 2.0f);

    if (usable) {
        canvas.panel(left, top, cap, cap, at(4), 0.0f, textPrimary, textPrimary);
        const int key = pixelFor(2.6f, scale);
        canvas.text(std::round(left + (cap - static_cast<float>(render::glyphWidth * key)) / 2),
                    std::round(top + (cap - static_cast<float>(render::glyphHeight * key)) / 2),
                    "E", key, 0, {0.0f, 0.0f, 0.0f, 1.0f});
        left += cap + gap;
    }
    canvas.panel(left, top, labelWide, cap, at(4), std::max(1.0f, at(1)), panelFill, panelBorder);
    canvas.text(left + at(14),
                std::round(top + (cap - static_cast<float>(render::glyphHeight * pixel)) / 2),
                label, pixel, 1, textPrimary);
    if (working) {
        canvas.rect(left, top + cap + at(6), labelWide, at(6), emptyCell);
        canvas.rect(left, top + cap + at(6), std::round(labelWide * std::min(1.0f, state.progress)),
                    at(6), config.accent);
    }
}

// Over everything once the mission is lost (section 3.12).
void drawFailure(render::Canvas& canvas, game::Failure failure, const HudConfig& config,
                 int width, int height) {
    const float scale = scaleFor(height);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const float middle = std::round(static_cast<float>(width) / 2.0f);
    const float top = std::round(static_cast<float>(height) / 2.0f) - at(130);

    canvas.rect(0, 0, static_cast<float>(width), static_cast<float>(height),
                {0.0f, 0.0f, 0.0f, 0.65f});
    canvas.panel(middle - at(300), top, at(600), at(260), at(4), std::max(1.0f, at(1)), panelFill,
                 panelBorder);
    centredText(canvas, middle, top + at(36), "MISSION FAILED", pixelFor(5, scale), labelSpacing,
                config.danger);
    centredText(canvas, middle, top + at(108), failureReason(failure), pixelFor(2, scale),
                labelSpacing, textPrimary);
    centredText(canvas, middle, top + at(170), "ENTER: RETRY FROM CHECKPOINT",
                pixelFor(2, scale), labelSpacing, config.accent);
    centredText(canvas, middle, top + at(210), "ESC: QUIT", pixelFor(2, scale), labelSpacing,
                textMuted);
}

} // namespace

void drawHud(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
             int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    drawDamage(canvas, state.damageFlash, config, width, height);
    for (const game::AwarenessMarker& marker : state.guards) {
        drawMarker(canvas, marker, config, width, height);
    }
    MeterPanel(canvas, height).draw(state, config);
    drawGadgets(canvas, state, config, width, height);
    if (state.failure == game::Failure::None) {
        drawPrompt(canvas, state, config, width, height);
    }
    if (state.guardCount > 0) {
        drawStatus(canvas, state, config, width, height);
    }
    if (state.checkpointMessage) {
        const float scale = scaleFor(height);
        centredText(canvas, static_cast<float>(width) / 2.0f, std::round(150 * scale),
                    "CHECKPOINT REACHED", pixelFor(2, scale), labelSpacing, config.accent);
    }
    if (state.failure != game::Failure::None) {
        drawFailure(canvas, state.failure, config, width, height);
    }
}

} // namespace ns::ui
