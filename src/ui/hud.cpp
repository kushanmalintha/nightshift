#include "ui/hud.h"

#include "render/bitmap_font.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <string>

#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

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
constexpr float bannerHalf = 180; // the status banner is at least twice this wide

// Reference pixels to screen pixels, with the size the player has chosen.
float scaleFor(int height, const HudConfig& config) {
    return static_cast<float>(height) / referenceHeight * config.uiScale;
}

// The visibility and noise panel, bottom left (sections 3.4 and 3.5).
class MeterPanel {
public:
    MeterPanel(render::Canvas& canvas, float scale, int screenHeight)
        : canvas_(canvas), scale_(scale), left_(at(32)),
          top_(static_cast<float>(screenHeight) - at(32) - at(height)) {}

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

// How far the status banner reaches: its half width about the middle of the screen, and its
// lower edge. Both are nothing where there is no banner.
struct BannerArea {
    float half = 0.0f;
    float bottom = 0.0f;
};

std::string alertedLine(const game::HudState& state) {
    return std::format("{} OF {} GUARDS ALERTED", state.guardsAlerted, state.guardCount);
}

BannerArea bannerArea(const game::HudState& state, const HudConfig& config, int height) {
    if (state.guardCount <= 0) {
        return {};
    }
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    // Wide enough for the line under the word, whose pixels do not scale evenly.
    const int small = std::max(1, static_cast<int>(std::lround(1.6f * scale)));
    const float line =
        static_cast<float>(render::textWidth(alertedLine(state), labelSpacing) * small);
    const bool countdown = state.lockdownSeconds >= 0.0f;
    return {std::max(at(bannerHalf), line / 2.0f + at(16)),
            at(28) + at(countdown ? 104.0f : 80.0f)};
}

// The ring over a guard's head (section 3.7): it fills as detection builds.
void drawMarker(render::Canvas& canvas, const game::AwarenessMarker& marker,
                const HudConfig& config, const BannerArea& banner, int width, int height) {
    const float scale = scaleFor(height, config);
    glm::vec2 centre{std::round(marker.position.x * static_cast<float>(width)),
                     std::round(marker.position.y * static_cast<float>(height))};
    const float radius = config.ringRadius * scale;
    // A guard close by would have its ring behind the banner: it hangs under it instead.
    const float clear = banner.bottom + radius + std::round(8.0f * scale);
    if (banner.half > 0.0f &&
        std::abs(centre.x - static_cast<float>(width) / 2.0f) < banner.half + radius) {
        centre.y = std::max(centre.y, clear);
    }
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
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const float middle = std::round(static_cast<float>(width) / 2.0f);
    const bool countdown = state.lockdownSeconds >= 0.0f;

    const int small = pixelFor(1.6f, scale);
    const std::string alerted = alertedLine(state);
    const BannerArea area = bannerArea(state, config, height);
    canvas.panel(middle - area.half, at(28), area.half * 2.0f, area.bottom - at(28), at(4),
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
    if (pulses && !config.reduceMotion) {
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
constexpr GadgetIcon hookIcon{".....#.....", ".....#.....", ".#...#...#.", "##...#...##",
                              "#....#....#", "#....#....#", "##...#...##", ".###.#.###.",
                              "...#####...", ".....#.....", "....###...."};
constexpr GadgetIcon smokeIcon{"......##...", ".....#..##.", "....#......", "..#####....",
                               ".#######...", ".##...##...", ".##...##...", ".#######...",
                               ".##...##...", ".#######...", "..#####...."};
constexpr GadgetIcon jammerIcon{"#....#....#", ".#...#...#.", "..#..#..#..", "...#.#.#...",
                                "....###....", "...#####...", "...#...#...", "...#.#.#...",
                                "...#...#...", "...#.#.#...", "...#####..."};
constexpr GadgetIcon gasIcon{".....##....", "....#..#...", "...####....", "..#....#...",
                             ".#......#..", ".#.#..#.#..", ".#..##..#..", ".#.#..#.#..",
                             ".#......#..", "..#....#...", "...####...."};

// What to do, top left (section 3.1).
void drawObjectives(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                    int width, int height) {
    if (state.objectives.empty()) {
        return;
    }
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const int large = pixelFor(2, scale);
    const int small = pixelFor(1.6f, scale);
    const float left = at(32);
    float top = at(28);
    // Text is drawn in whole pixels, so at some sizes it is wider than the panel is
    // meant to be: the panel widens to its longest row.
    float wide = at(360);
    for (const game::HudObjective& objective : state.objectives) {
        const int pixel = objective.optional ? small : large;
        const auto length = static_cast<float>(render::textWidth(objective.text, 1) * pixel);
        wide = std::max(wide, at(38) + length + at(16));
    }
    // A large display on a narrow screen would run into the banner: go under it.
    if (state.guardCount > 0 &&
        left + wide > static_cast<float>(width) / 2.0f - at(bannerHalf) - at(8)) {
        top = at(28.0f + (state.lockdownSeconds >= 0.0f ? 104.0f : 80.0f) + 8.0f);
    }
    const bool optionals = std::any_of(state.objectives.begin(), state.objectives.end(),
                                       [](const game::HudObjective& o) { return o.optional; });
    const auto rows = static_cast<float>(state.objectives.size());
    const float tall = at(52) + rows * at(28) + (optionals ? at(30) : 0.0f);
    canvas.panel(left, top, wide, tall, at(4), std::max(1.0f, at(1)), panelFill, panelBorder);
    canvas.text(left + at(16), top + at(16), "OBJECTIVES", small, labelSpacing, textMuted);

    float y = top + at(46);
    bool headed = false;
    for (const game::HudObjective& objective : state.objectives) {
        if (objective.optional && !headed) {
            canvas.text(left + at(16), y + at(4), "OPTIONAL", small, labelSpacing, textMuted);
            y += at(30);
            headed = true;
        }
        glm::vec4 ink = objective.current ? textPrimary : textMuted;
        glm::vec4 mark = objective.current || objective.done ? config.accent : textMuted;
        if (objective.done && objective.sinceDone > config.objectiveDimSeconds &&
            !objective.optional) {
            ink.a = 0.45f;
            mark.a = 0.45f;
        }
        if (objective.failed) {
            ink = {config.danger.r, config.danger.g, config.danger.b, 0.6f};
            mark = ink;
        }
        // A new one flashes: the row lights up and fades, a few times over.
        if (objective.current && objective.sinceTurn < config.objectiveFlashSeconds) {
            // Held steady where motion is turned down.
            const float beat =
                config.reduceMotion
                    ? 1.0f
                    : 0.5f - 0.5f * std::cos(glm::two_pi<float>() * objective.sinceTurn * 2.0f);
            canvas.rect(left + at(4), y - at(5), wide - at(8), at(26),
                        {config.accent.r, config.accent.g, config.accent.b, 0.22f * beat});
        }

        const float box = at(12);
        const float boxTop = y + at(2);
        const float border = std::max(1.0f, at(2));
        if (objective.done) {
            canvas.rect(left + at(16), boxTop, box, box, mark);
        } else {
            canvas.rect(left + at(16), boxTop, box, border, mark);
            canvas.rect(left + at(16), boxTop + box - border, box, border, mark);
            canvas.rect(left + at(16), boxTop, border, box, mark);
            canvas.rect(left + at(16) + box - border, boxTop, border, box, mark);
            if (objective.failed) { // a cross says it as well as the colour
                canvas.text(left + at(17), boxTop - at(1), "x", small, 0, mark);
            }
        }
        const int pixel = objective.optional ? small : large;
        canvas.text(left + at(38), y + (pixel == large ? 0.0f : at(2)), objective.text, pixel, 1,
                    ink);
        y += at(28);
    }
}

// A triangle pointing the way of yaw, 0 up and clockwise.
void arrow(render::Canvas& canvas, const glm::vec2& centre, float yawDegrees, float size,
           const glm::vec4& colour) {
    const float turn = glm::radians(yawDegrees);
    const glm::vec2 ahead{std::sin(turn), -std::cos(turn)};
    const glm::vec2 side{-ahead.y, ahead.x};
    const glm::vec2 tip = centre + ahead * size;
    const glm::vec2 left = centre - ahead * size * 0.7f - side * size * 0.7f;
    const glm::vec2 right = centre - ahead * size * 0.7f + side * size * 0.7f;
    canvas.quad({tip, right, centre - ahead * size * 0.25f, left}, {colour, colour, colour, colour});
}

// The floor the player is on, and under it the time (section 3.3).
void drawMap(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
             int width, int height) {
    const game::MapState& map = state.map;
    if (!map.shown) {
        return;
    }
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const int small = pixelFor(1.6f, scale);
    const float size = at(220);
    const float left = static_cast<float>(width) - at(32) - size;
    const float top = at(28);
    canvas.panel(left, top, size, size, at(4), std::max(1.0f, at(1)), panelFill, panelBorder);

    const float inset = at(10);
    const float inner = size - 2.0f * inset;
    const auto put = [&](const glm::vec2& share) {
        return glm::vec2(left + inset + std::clamp(share.x, 0.0f, 1.0f) * inner,
                         top + inset + std::clamp(share.y, 0.0f, 1.0f) * inner);
    };
    const glm::vec4 wall{0.35f, 0.52f, 0.62f, 0.8f};
    for (const game::MapRect& rect : map.walls) {
        const glm::vec2 from = put(rect.min);
        const glm::vec2 to = put(rect.max);
        canvas.rect(from.x, from.y, std::max(1.0f, to.x - from.x), std::max(1.0f, to.y - from.y),
                    wall);
    }

    for (const game::MapRect& zone : map.zones) {
        const glm::vec2 from = put(zone.min);
        const glm::vec2 to = put(zone.max);
        const float line = std::max(1.0f, at(1));
        const glm::vec4 edge{config.warning.r, config.warning.g, config.warning.b, 0.7f};
        canvas.rect(from.x, from.y, to.x - from.x, to.y - from.y,
                    {edge.r, edge.g, edge.b, 0.1f});
        canvas.rect(from.x, from.y, to.x - from.x, line, edge);
        canvas.rect(from.x, to.y - line, to.x - from.x, line, edge);
        canvas.rect(from.x, from.y, line, to.y - from.y, edge);
        canvas.rect(to.x - line, from.y, line, to.y - from.y, edge);
    }
    for (const game::MapRect& beam : map.beams) {
        const glm::vec2 from = put(beam.min);
        const glm::vec2 to = put(beam.max);
        const float thick = std::max(2.0f, at(2));
        canvas.rect(from.x, from.y, std::max(thick, to.x - from.x), std::max(thick, to.y - from.y),
                    config.danger);
    }

    const auto moodColour = [&config](game::MapMood mood) {
        return mood == game::MapMood::Alert  ? config.danger
               : mood == game::MapMood::Wary ? config.warning
                                             : glm::vec4(0.72f, 0.76f, 0.8f, 1.0f);
    };
    const auto cone = [&](const game::MapMarker& marker, const glm::vec4& colour) {
        constexpr int slices = 6;
        const float reach = marker.coneMetres * map.shareOfMetre;
        const glm::vec2 from = put(marker.position);
        const glm::vec4 near{colour.r, colour.g, colour.b, 0.32f};
        const glm::vec4 far{colour.r, colour.g, colour.b, 0.05f};
        const auto rim = [&](int i) {
            const float turn = glm::radians(marker.yawDegrees - marker.fovDegrees * 0.5f +
                                            marker.fovDegrees * static_cast<float>(i) / slices);
            return put(marker.position + glm::vec2(std::sin(turn), -std::cos(turn)) * reach);
        };
        for (int i = 0; i < slices; ++i) {
            canvas.quad({from, rim(i), rim(i + 1), from}, {near, far, far, near});
        }
    };
    for (const game::MapMarker& camera : map.cameras) {
        // A jammed camera is still marked, but sees nothing.
        const glm::vec4 colour = camera.cone ? config.danger : textMuted;
        if (camera.cone) {
            cone(camera, colour);
        }
        const glm::vec2 dot = put(camera.position);
        canvas.ring(dot, 0.0f, std::max(2.0f, at(4)), 1.0f, colour);
    }
    for (const game::MapMarker& guard : map.guards) {
        const glm::vec4 colour = moodColour(guard.mood);
        if (guard.cone) {
            cone(guard, colour);
        }
        if (guard.dog) { // a diamond, not an arrow
            const glm::vec2 middle = put(guard.position);
            const float half = std::max(3.0f, at(5));
            canvas.quad({middle - glm::vec2(0.0f, half), middle + glm::vec2(half, 0.0f),
                         middle + glm::vec2(0.0f, half), middle - glm::vec2(half, 0.0f)},
                        {colour, colour, colour, colour});
        } else {
            // A heavy guard is a bigger arrow.
            arrow(canvas, put(guard.position), guard.yawDegrees,
                  guard.heavy ? std::max(5.0f, at(9)) : std::max(3.0f, at(6)), colour);
        }
        if (guard.supervisor) { // ringed, so that the one with the radio can be picked out
            canvas.ring(put(guard.position), std::max(5.0f, at(9)), std::max(6.0f, at(11)),
                        1.0f, colour);
        }
    }
    if (map.goal) {
        const glm::vec2 goal = put(*map.goal);
        const float half = std::max(3.0f, at(5));
        const float border = std::max(1.0f, at(2));
        canvas.rect(goal.x - half, goal.y - half, half * 2.0f, border, textPrimary);
        canvas.rect(goal.x - half, goal.y + half - border, half * 2.0f, border, textPrimary);
        canvas.rect(goal.x - half, goal.y - half, border, half * 2.0f, textPrimary);
        canvas.rect(goal.x + half - border, goal.y - half, border, half * 2.0f, textPrimary);
    }
    arrow(canvas, put(map.player), map.playerYaw, std::max(4.0f, at(8)), config.accent);
    canvas.text(left + at(10), top + at(10), map.floorLabel, small, labelSpacing, textPrimary);

    const float clockTop = top + size + at(8);
    canvas.panel(left, clockTop, size, at(44), at(4), std::max(1.0f, at(1)), panelFill,
                 panelBorder);
    const int hour = state.clockMinutes / 60;
    const std::string clock = std::format("{:02}:{:02} {}", (hour + 11) % 12 + 1,
                                          state.clockMinutes % 60, hour < 12 ? "AM" : "PM");
    canvas.text(left + at(14), clockTop + at(17), clock, small, labelSpacing, textMuted);
    const int seconds = static_cast<int>(state.missionSeconds);
    const std::string elapsed = std::format("{:02}:{:02}", seconds / 60, seconds % 60);
    const int big = pixelFor(2.8f, scale);
    canvas.text(left + size - at(14) -
                    static_cast<float>(render::textWidth(elapsed, 1) * big),
                clockTop + at(12), elapsed, big, 1, textPrimary);
}

// Guards that are aware of the player and out of view, at the sides (section 3.8).
void drawEdgeMarkers(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                     int width, int height) {
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const int small = pixelFor(1.6f, scale);
    std::array<int, 2> used{};
    // Under the minimap and its clock, which end this far down.
    const float first = std::max(std::round(static_cast<float>(height) * 0.46f),
                                 at(28 + 220 + 8 + 44 + 8));
    for (const game::EdgeMarker& marker : state.edges) {
        const std::string text = std::format("GUARD {} M", std::lround(marker.metres));
        const auto textWide = static_cast<float>(render::textWidth(text, labelSpacing) * small);
        const float wide = textWide + at(48);
        const float tall = at(34);
        int& row = used[marker.right ? 1 : 0];
        const float left =
            marker.right ? static_cast<float>(width) - at(32) - wide : at(32);
        const float top = first + static_cast<float>(row++) * (tall + at(8));
        const glm::vec4 colour = marker.alert ? config.danger : config.warning;
        canvas.panel(left, top, wide, tall, at(4), std::max(1.0f, at(1)), panelFill, panelBorder);
        const glm::vec2 point{marker.right ? left + wide - at(16) : left + at(16),
                              top + tall / 2.0f};
        arrow(canvas, point, marker.right ? 90.0f : 270.0f, at(8), colour);
        canvas.text(left + (marker.right ? at(14) : at(34)),
                    std::round(top + (tall - static_cast<float>(render::glyphHeight * small)) / 2),
                    text, small, labelSpacing, textPrimary);
    }
}

// The view out of a locker: dark but for the slits in its door.
void drawLocker(render::Canvas& canvas, int width, int height) {
    constexpr int slits = 5;
    const auto w = static_cast<float>(width);
    const auto h = static_cast<float>(height);
    const glm::vec4 dark{0.0f, 0.0f, 0.0f, 0.97f};
    const float open = std::round(h * 0.025f);
    const float step = std::round(h * 0.07f);
    float y = std::round(h * 0.34f);
    canvas.rect(0, 0, w, y, dark);
    for (int i = 0; i < slits; ++i) {
        canvas.rect(0, y, std::round(w * 0.3f), open, dark);
        canvas.rect(std::round(w * 0.7f), y, w - std::round(w * 0.7f), open, dark);
        canvas.rect(0, y + open, w, step - open, dark);
        y += step;
    }
    canvas.rect(0, y, w, h - y, dark);
}

// The gadget slots, bottom right (section 3.6).
void drawGadgets(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                 int width, int height) {
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const float size = at(76);
    const float gap = at(10);
    const float right = static_cast<float>(width) - at(32);
    const float top = static_cast<float>(height) - at(32) - size;
    constexpr auto count = static_cast<int>(game::slotCount);
    const int small = pixelFor(1.6f, scale);
    const int iconPixel = pixelFor(3.0f, scale);

    for (int i = 0; i < count; ++i) {
        const float left = right - static_cast<float>(count - i) * size -
                           static_cast<float>(count - 1 - i) * gap;
        const game::Gadget gadget = state.slots[static_cast<std::size_t>(i)];
        const bool selected = state.selected == gadget;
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

        const auto pixel = static_cast<float>(iconPixel);
        drawGadgetIcon(canvas, gadget, std::round(left + (size - 11 * pixel) / 2),
                       std::round(top + (size - 11 * pixel) / 2), pixel, ink);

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

    const std::string hint = gadgetHint(state.selected, state.interactKey);
    const auto wide = static_cast<float>(render::textWidth(hint, labelSpacing) * small);
    canvas.text(right - wide, top - at(22), hint, small, labelSpacing, textMuted);
    if (state.jamSeconds > 0.0f) {
        const std::string left =
            std::format("JAMMING {} S", static_cast<int>(std::ceil(state.jamSeconds)));
        const auto leftWide =
            static_cast<float>(render::textWidth(left, labelSpacing) * small);
        canvas.text(right - leftWide, top - at(46), left, small, labelSpacing, config.accent);
    }
}

// The dot at the centre, a ring over something to act on (section 3.10), and what the
// interaction key would do (section 3.9).
void drawPrompt(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                int width, int height) {
    using game::Action;
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const glm::vec2 centre{std::round(static_cast<float>(width) / 2.0f),
                           std::round(static_cast<float>(height) / 2.0f)};

    // The hook is fired with the mouse, and only offered when E has nothing to do.
    const bool grapple = state.prompt == Action::None && state.grappleReady;
    const bool object =
        grapple || (state.prompt != Action::None && state.prompt != Action::DropBody);
    if (object) {
        canvas.ring(centre, at(5), at(8), 1.0f, textPrimary);
    } else {
        canvas.ring(centre, 0.0f, std::max(1.0f, at(4)), 1.0f, textPrimary);
    }
    if (state.prompt == Action::None && !grapple) {
        return;
    }

    std::string label(grapple ? std::string_view("GRAPPLE") : actionName(state.prompt));
    if (!state.promptDetail.empty()) {
        label += ' ';
        for (const char c : state.promptDetail) {
            label += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
    }
    const int pixel = pixelFor(2, scale);
    const bool usable =
        state.prompt != Action::LockedDoor && state.prompt != Action::LiftStopped &&
        state.prompt != Action::TooStrong && state.prompt != Action::Watched;
    const bool working = state.progress >= 0.0f;
    const std::string_view keyName = grapple ? state.useKey : state.interactKey;
    // A letter fills the cap; a longer name is smaller and widens it.
    const bool letter = keyName.size() == 1;
    const int key = pixelFor(letter ? 2.6f : 2.0f, scale);
    const float cap = at(36);
    const int spacing = letter ? 0 : 1;
    const auto keyWide = static_cast<float>(render::textWidth(keyName, spacing) * key);
    const float capWide = letter ? cap : std::max(cap, keyWide + at(16));
    const float gap = at(12);
    const float textWide = static_cast<float>(render::textWidth(label, 1) * pixel);
    const float labelWide = textWide + at(28);
    const float whole = labelWide + (usable ? capWide + gap : 0.0f);
    const float top = centre.y + at(110);
    float left = std::round(centre.x - whole / 2.0f);

    if (usable) {
        canvas.panel(left, top, capWide, cap, at(4), 0.0f, textPrimary, textPrimary);
        canvas.text(std::round(left + (capWide - keyWide) / 2),
                    std::round(top + (cap - static_cast<float>(render::glyphHeight * key)) / 2),
                    keyName, key, spacing, {0.0f, 0.0f, 0.0f, 1.0f});
        left += capWide + gap;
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

// The sounds in words, above the meters (section 3.13). The newest is the lowest.
void drawSubtitles(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
                   int width, int height) {
    const float scale = scaleFor(height, config);
    const auto at = [scale](float reference) { return std::round(reference * scale); };
    const int small = pixelFor(1.6f, scale);
    const float middle = std::round(static_cast<float>(width) / 2.0f);
    float top = static_cast<float>(height) - at(244);
    for (std::size_t i = state.subtitles.size(); i-- > 0;) {
        const std::string text = subtitleText(state.subtitles[i]);
        const auto wide = static_cast<float>(render::textWidth(text, 1) * small);
        canvas.rect(std::round(middle - wide / 2.0f) - at(8), top - at(5), wide + at(16), at(22),
                    panelFill);
        centredText(canvas, middle, top, text, small, 1, textPrimary);
        top -= at(26);
    }
}

// Over everything once the mission is lost (section 3.12).
void drawFailure(render::Canvas& canvas, game::Failure failure, const HudConfig& config,
                 int width, int height) {
    const float scale = scaleFor(height, config);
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
    centredText(canvas, middle, top + at(210), "ESC: ABANDON MISSION", pixelFor(2, scale),
                labelSpacing, textMuted);
}

} // namespace

void drawGadgetIcon(render::Canvas& canvas, game::Gadget gadget, float x, float y, float pixel,
                    const glm::vec4& colour) {
    constexpr std::array<const GadgetIcon*, game::gadgetCount> icons{
        &batonIcon, &pistolIcon, &coinIcon, &pickIcon, &hookIcon, &smokeIcon, &jammerIcon, &gasIcon};
    if (gadget >= game::Gadget::Count) {
        return;
    }
    const GadgetIcon& icon = *icons[static_cast<std::size_t>(gadget)];
    for (std::size_t row = 0; row < icon.size(); ++row) {
        for (std::size_t column = 0; column < icon[row].size(); ++column) {
            if (icon[row][column] == '#') {
                canvas.rect(x + static_cast<float>(column) * pixel,
                            y + static_cast<float>(row) * pixel, pixel, pixel, colour);
            }
        }
    }
}

void drawHud(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
             int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    if (state.hiding) {
        drawLocker(canvas, width, height);
    }
    if (state.smoke > 0.0f) {
        canvas.rect(0, 0, static_cast<float>(width), static_cast<float>(height),
                    {0.42f, 0.45f, 0.48f, 0.55f * state.smoke});
    }
    for (const game::AnchorMarker& anchor : state.anchors) {
        const glm::vec2 point{anchor.position.x * static_cast<float>(width),
                              anchor.position.y * static_cast<float>(height)};
        const float scale = scaleFor(height, config);
        const float radius = std::round((anchor.aimed ? 24.0f : 17.0f) * scale);
        canvas.ring(point, radius - std::max(2.0f, std::round(3.0f * scale)), radius, 1.0f,
                    anchor.aimed ? config.accent : textMuted);
    }
    drawDamage(canvas, state.damageFlash, config, width, height);
    const BannerArea banner = bannerArea(state, config, height);
    for (const game::AwarenessMarker& marker : state.guards) {
        drawMarker(canvas, marker, config, banner, width, height);
    }
    MeterPanel(canvas, scaleFor(height, config), height).draw(state, config);
    drawGadgets(canvas, state, config, width, height);
    drawObjectives(canvas, state, config, width, height);
    drawMap(canvas, state, config, width, height);
    drawEdgeMarkers(canvas, state, config, width, height);
    if (state.failure == game::Failure::None) {
        drawPrompt(canvas, state, config, width, height);
    }
    if (state.guardCount > 0) {
        drawStatus(canvas, state, config, width, height);
    }
    drawSubtitles(canvas, state, config, width, height);
    if (state.checkpointMessage) {
        const float scale = scaleFor(height, config);
        centredText(canvas, static_cast<float>(width) / 2.0f, std::round(150 * scale),
                    "CHECKPOINT REACHED", pixelFor(2, scale), labelSpacing, config.accent);
    }
    if (state.missedCheckInMessage) {
        const float scale = scaleFor(height, config);
        centredText(canvas, static_cast<float>(width) / 2.0f, std::round(185 * scale),
                    "GUARD MISSED CHECK-IN", pixelFor(2, scale), labelSpacing, config.warning);
    }
    if (state.stillStandingMessage) {
        const float scale = scaleFor(height, config);
        centredText(canvas, static_cast<float>(width) / 2.0f, std::round(220 * scale),
                    "HEAVY GUARD: ONE DOSE IS NOT ENOUGH", pixelFor(2, scale), labelSpacing,
                    config.warning);
    }
    if (state.failure != game::Failure::None) {
        drawFailure(canvas, state.failure, config, width, height);
    }
}

} // namespace ns::ui
