#include "ui/menus.h"

#include "render/bitmap_font.h"
#include "ui/hud.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <limits>

namespace ns::ui {
namespace {

using game::Command;
using game::Flow;
using game::Gadget;
using game::MenuItem;
using game::Screen;

// Style tokens from docs/UI_SPEC.md section 2.
const glm::vec4 background{5 / 255.0f, 8 / 255.0f, 12 / 255.0f, 1.0f};
const glm::vec4 gridLine{1.0f, 1.0f, 1.0f, 0.025f};
const glm::vec4 panelFill{12 / 255.0f, 18 / 255.0f, 24 / 255.0f, 0.94f};
const glm::vec4 slabFill{10 / 255.0f, 16 / 255.0f, 22 / 255.0f, 1.0f};
const glm::vec4 panelBorder{1.0f, 1.0f, 1.0f, 0.12f};
const glm::vec4 textPrimary{0xE6 / 255.0f, 0xED / 255.0f, 0xF3 / 255.0f, 1.0f};
const glm::vec4 textSecondary{0xB4 / 255.0f, 0xC3 / 255.0f, 0xCE / 255.0f, 1.0f};
const glm::vec4 textMuted{0x9F / 255.0f, 0xB0 / 255.0f, 0xBC / 255.0f, 1.0f};
const glm::vec4 success{0x7B / 255.0f, 0xE0 / 255.0f, 0xA8 / 255.0f, 1.0f};
const glm::vec4 onAccent{0.02f, 0.04f, 0.06f, 1.0f};
const glm::vec4 dimmed{0.0f, 0.0f, 0.0f, 0.72f};

constexpr int spaced = 2; // wide letter spacing for small labels

std::string upper(std::string_view text) {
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

std::string missionNumber(const world::Level& level) {
    const std::string prefix = "mission_";
    return level.id.starts_with(prefix) ? level.id.substr(prefix.size()) : std::string("--");
}

std::string_view medalName(std::string_view id) {
    if (id == "unseen") {
        return "Unseen";
    }
    if (id == "noTakedowns") {
        return "No takedowns";
    }
    return id == "underTime" ? "Under target time" : id;
}

bool isDog(const world::GuardSpawn& guard, const MenuContext& context) {
    return std::find(context.dogTypes.begin(), context.dogTypes.end(), guard.type) !=
           context.dogTypes.end();
}

std::size_t peopleOn(const world::Level& level, const MenuContext& context) {
    return static_cast<std::size_t>(std::count_if(
        level.guards.begin(), level.guards.end(),
        [&](const world::GuardSpawn& guard) { return !isDog(guard, context); }));
}

std::vector<Rect> mainMenu(Page& page, const Flow& flow, const MenuContext& context) {
    page.backdrop();
    page.text(96, 150, "NIGHTSHIFT", 14, textPrimary, 1);
    page.text(100, 270, "A QUIET JOB, AFTER HOURS", 2, textMuted, spaced);

    std::vector<Rect> rects;
    const auto items = flow.items();
    float y = 360;
    for (std::size_t i = 0; i < items.size(); ++i, y += 76) {
        rects.push_back(page.button(100, y, 420, 56, items[i], flow.focus() == i,
                                    items[i].command == Command::Continue));
    }
    if (flow.confirmingNewGame()) {
        page.text(100, y, "This erases your funds and records.", 2, page.config.warning);
    }

    // What has been done so far.
    const bool anything = !context.save.missions.empty() || context.save.money > 0;
    if (anything) {
        page.panel(900, 360, 600, 300);
        page.text(928, 388, "RECORD", 1.6f, textMuted, spaced);
        page.text(928, 420, "Funds", 2, textSecondary);
        page.textRight(1472, 420, money(context.save.money), 2, page.config.accent);
        float row = 470;
        for (const auto& [id, record] : context.save.missions) {
            const auto level =
                std::find_if(context.levels.begin(), context.levels.end(),
                             [&](const world::Level& each) { return each.id == id; });
            const std::string name = level != context.levels.end() ? level->name : id;
            page.text(928, row, name, 2, textPrimary);
            page.textRight(1472, row, "Best " + clockTime(record.bestTimeSeconds), 2,
                           textSecondary);
            row += 30;
            std::string medals;
            for (const std::string& medal : record.medals) {
                medals += (medals.empty() ? "" : ", ") + std::string(medalName(medal));
            }
            page.text(928, row, medals.empty() ? "No medals yet" : medals, 1.6f, textMuted);
            row += 40;
        }
    }
    page.text(100, 840, "ARROWS AND ENTER, OR THE MOUSE", 1.6f, textMuted, spaced);
    return rects;
}

// The jobs, in order, and how far the player has got (section 4).
std::vector<Rect> missionList(Page& page, const Flow& flow, const MenuContext& context) {
    page.backdrop();
    page.text(77, 56, "WHICH JOB TONIGHT", 1.6f, textMuted, spaced);
    page.text(77, 82, "Jobs", 7, textPrimary);

    std::vector<Rect> rects;
    const auto items = flow.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const MenuItem& item = items[i];
        const bool focused = flow.focus() == i;
        if (item.command == Command::Back) {
            rects.push_back(page.button(77, 805, 160, 56, item, focused, false));
            continue;
        }
        const world::Level& level = context.levels[item.index];
        const float top = 180 + static_cast<float>(item.index) * 104;
        const float alpha = item.enabled ? 1.0f : 0.45f;
        page.panel(77, top, 1459, 92);
        page.badge(118, top + 46, item.index + 1, focused && item.enabled);
        page.fitted(156, top + 18, level.name, 3.6f, 700,
                    {textPrimary.r, textPrimary.g, textPrimary.b, alpha});
        float line = top + 56;
        for (const std::string& words : wrap(level.description, page.fits(900, 1.6f))) {
            page.text(156, line, words, 1.6f, {textMuted.r, textMuted.g, textMuted.b, alpha});
            line += 16;
        }

        const auto record = context.save.missions.find(level.id);
        const bool done = record != context.save.missions.end() && record->second.completed;
        page.textRight(1512, top + 22,
                       !item.enabled ? "LOCKED" : done ? "DONE" : "READY", 2,
                       !item.enabled ? textMuted : done ? success : page.config.accent, spaced);
        const std::string under =
            !item.enabled ? "Finish the job before it"
            : done        ? "Best " + clockTime(record->second.bestTimeSeconds)
                          : std::format("{} guards on site", peopleOn(level, context));
        page.textRight(1512, top + 58, under, 1.6f, textSecondary);
        if (focused) {
            page.focusRing(77, top, 1459, 92);
        }
        rects.push_back(page.rect(77, top, 1459, 92));
    }
    return rects;
}

// The building cut through, with who and what is on each floor (section 4).
void drawSection(Page& page, const Flow& flow, const world::Level& level,
                 const MenuContext& context) {
    constexpr float left = 640, top = 56, wide = 896, tall = 722;
    constexpr float slabLeft = 756, slabRight = 1518, rowsTop = 112, rowsBottom = 764;
    page.panel(left, top, wide, tall);
    const std::size_t people = peopleOn(level, context);
    const std::size_t dogs = level.guards.size() - people;
    const std::string dogWords =
        dogs == 0 ? std::string{} : std::format(", {} DOG{}", dogs, dogs == 1 ? "" : "S");
    page.text(660, 76,
              std::format("BUILDING SECTION // {} GUARDS{} ON SITE", people, dogWords), 1.6f,
              textMuted, spaced);
    page.diamond(1258, 82, 7, page.config.warning);
    page.text(1272, 76, "TARGET", 1.6f, textMuted, spaced);
    page.dot(1374, 82, 5, page.config.danger);
    page.text(1386, 76, "GUARDS", 1.6f, textMuted, spaced);
    page.canvas.ring({page.x(1482), page.y(82)}, page.size(4), page.size(6), 1.0f,
                     page.config.accent);
    page.text(1494, 76, "ENTRY", 1.6f, textMuted, spaced);
    if (level.floors.empty() || level.boxes.empty()) {
        return;
    }

    float low = std::numeric_limits<float>::max();
    float high = std::numeric_limits<float>::lowest();
    for (const world::Box& box : level.boxes) {
        low = std::min(low, box.center.x - box.size.x / 2.0f);
        high = std::max(high, box.center.x + box.size.x / 2.0f);
    }
    const auto across = [&](float worldX) {
        const float share = std::clamp((worldX - low) / std::max(1.0f, high - low), 0.0f, 1.0f);
        return slabLeft + share * (slabRight - slabLeft);
    };
    const float rowHeight = (rowsBottom - rowsTop) / static_cast<float>(level.floors.size());
    const auto middle = [&](std::size_t floor) { // the highest floor is the top row
        return rowsTop +
               rowHeight * (static_cast<float>(level.floors.size() - 1 - floor) + 0.5f);
    };
    const auto floorOf = [&level](float y) {
        return world::floorAt(level.floors, y).value_or(0);
    };

    for (std::size_t i = 0; i < level.floors.size(); ++i) {
        const float rowTop = middle(i) - rowHeight / 2.0f + 4.0f;
        page.panel(slabLeft, rowTop, slabRight - slabLeft, rowHeight - 8.0f, slabFill);
        const auto count = std::count_if(
            level.guards.begin(), level.guards.end(), [&](const world::GuardSpawn& guard) {
                return floorOf(guard.position.y) == i && !isDog(guard, context);
            });
        page.text(slabLeft + 10, rowTop + 10,
                  std::format("{} GUARD{}", count, count == 1 ? "" : "S"), 1.6f,
                  count > 0 ? page.config.danger : textMuted, spaced);
        page.text(657, middle(i) - 6, level.floors[i].label, 1.6f, textSecondary, spaced);
    }

    // The shaft the lifts are in, which is also the way the route takes.
    float shaft = (slabLeft + slabRight) / 2.0f;
    if (!level.lifts.empty()) {
        shaft = across(level.lifts.front().panel.x);
        page.canvas.rect(page.x(shaft - 18), page.y(rowsTop + 4), page.size(36),
                         page.size(rowsBottom - rowsTop - 8), {1.0f, 1.0f, 1.0f, 0.04f});
    }

    for (const world::GuardSpawn& guard : level.guards) {
        // A dog is a smaller dot, a little lower.
        const bool dog = isDog(guard, context);
        page.dot(across(guard.position.x), middle(floorOf(guard.position.y)) + (dog ? 22.0f : 8.0f),
                 dog ? 3.0f : 6.0f, page.config.danger);
    }

    const auto target =
        std::find_if(level.items.begin(), level.items.end(), [](const world::Item& item) {
            return item.type == world::ItemType::Target;
        });
    if (target != level.items.end() && flow.entry() < level.entryPoints.size()) {
        const world::EntryPoint& entry = level.entryPoints[flow.entry()];
        const glm::vec2 from{across(entry.position.x), middle(floorOf(entry.position.y))};
        const glm::vec2 to{across(target->position.x), middle(floorOf(target->position.y))};
        if (from.y == to.y) {
            page.dashes(from, to, page.config.accent);
        } else {
            page.dashes(from, {shaft, from.y}, page.config.accent);
            page.dashes({shaft, from.y}, {shaft, to.y}, page.config.accent);
            page.dashes({shaft, to.y}, to, page.config.accent);
        }
    }
    if (target != level.items.end()) {
        const float atX = across(target->position.x);
        const float atY = middle(floorOf(target->position.y));
        page.diamond(atX, atY, 19, page.config.warning);
        page.textCentred(atX, atY + 26, upper(target->name), 1.6f, page.config.warning, spaced);
    }
    std::vector<glm::vec2> placed;
    for (std::size_t i = 0; i < level.entryPoints.size(); ++i) {
        const world::EntryPoint& entry = level.entryPoints[i];
        glm::vec2 at{across(entry.position.x), middle(floorOf(entry.position.y))};
        // Side by side where two ways in are too near to show apart.
        while (std::any_of(placed.begin(), placed.end(), [&at](const glm::vec2& other) {
            return std::abs(other.x - at.x) < 34.0f && other.y == at.y;
        })) {
            at.x += 34.0f;
        }
        placed.push_back(at);
        page.badge(at.x, at.y, i + 1, flow.entry() == i);
    }
}

std::vector<Rect> briefing(Page& page, const Flow& flow, const MenuContext& context) {
    const world::Level& level = context.level;
    page.backdrop();
    page.text(77, 56, "MISSION " + missionNumber(level) + " // NIGHT OPERATION", 1.6f, textMuted,
              spaced);
    page.fitted(77, 82, level.name, 7, 540, textPrimary);
    float y = 160;
    for (const std::string& line : wrap(level.description, page.fits(540, 2))) {
        page.text(77, y, line, 2, textSecondary);
        y += 26;
    }

    page.panel(77, 262, 520, 226);
    page.text(98, 278, "PRIMARY", 1.6f, textMuted, spaced);
    y = 304;
    for (const world::Objective& objective : level.objectives) {
        if (objective.type == world::ObjectiveType::Escape) {
            continue; // leaving again goes without saying
        }
        page.canvas.panel(page.x(98), page.y(y), page.size(12), page.size(12), 0.0f,
                          std::max(1.0f, page.size(2)), {0.0f, 0.0f, 0.0f, 0.0f},
                          page.config.accent);
        page.text(122, y, objective.text, 2, textPrimary);
        y += 30;
    }
    page.text(98, y + 4, "OPTIONAL", 1.6f, textMuted, spaced);
    y += 30;
    for (const world::Objective& objective : level.optionals) {
        page.text(98, y, objective.text, 2, textSecondary);
        page.textRight(576, y, "+" + money(objective.bonus), 2, page.config.accent);
        y += 28;
    }

    page.text(77, 522, "CHOOSE AN ENTRY POINT", 1.6f, textMuted, spaced);
    std::vector<Rect> rects;
    const auto items = flow.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const MenuItem& item = items[i];
        const bool focused = flow.focus() == i;
        if (item.command == Command::Back) {
            rects.push_back(page.button(1054, 805, 160, 56, item, focused, false));
        } else if (item.command == Command::ToLoadout) {
            rects.push_back(page.button(1228, 805, 308, 56, item, focused, true));
        } else {
            const world::EntryPoint& entry = level.entryPoints[item.index];
            const float top = 548 + static_cast<float>(item.index) * 72;
            const bool chosen = flow.entry() == item.index;
            const glm::vec4 fill =
                chosen ? glm::vec4(page.config.accent.r * 0.14f, page.config.accent.g * 0.14f,
                                   page.config.accent.b * 0.14f, 1.0f)
                       : panelFill;
            page.panel(77, top, 520, 62, fill, chosen ? page.config.accent : panelBorder,
                       chosen ? 2.0f : 1.0f);
            page.badge(108, top + 31, item.index + 1, chosen);
            const float alpha = item.enabled ? 1.0f : 0.4f;
            page.fitted(138, top + 12, entry.name, 2, 450,
                        {textPrimary.r, textPrimary.g, textPrimary.b, alpha});
            page.fitted(138, top + 39, entry.note, 1.6f, 320,
                        {textMuted.r, textMuted.g, textMuted.b, alpha});
            const bool low = entry.risk == "low";
            const bool high = entry.risk == "high";
            page.textRight(578, top + 39, low ? "LOW RISK" : high ? "HIGH RISK" : "MEDIUM", 1.6f,
                           low ? success : high ? page.config.danger : page.config.warning,
                           spaced);
            if (focused) {
                page.focusRing(77, top, 520, 62);
            }
            rects.push_back(page.rect(77, top, 520, 62));
        }
    }
    drawSection(page, flow, level, context);
    return rects;
}

int carriedCount(const game::CarryLimits& limits, Gadget gadget) {
    switch (gadget) {
    case Gadget::DartPistol: return limits.darts;
    case Gadget::Coin: return limits.coins;
    case Gadget::Lockpick: return limits.lockpicks;
    case Gadget::SmokeBomb: return limits.smokeBombs;
    case Gadget::Jammer: return limits.jammers;
    case Gadget::SleepGrenade: return limits.sleepGrenades;
    default: return -1;
    }
}

std::vector<Rect> loadout(Page& page, const Flow& flow, const MenuContext& context) {
    page.backdrop();
    page.text(77, 56, "BEFORE YOU GO IN", 1.6f, textMuted, spaced);
    page.text(77, 82, "Loadout", 7, textPrimary);
    const world::EntryPoint& entry = flow.entries()[flow.entry()];
    page.text(77, 168, "Going in by: " + entry.name, 2, textSecondary);
    page.text(77, 200,
              std::format("{} of {} slots filled", flow.selectedCount(), game::slotCount), 2,
              flow.selectedCount() == game::slotCount ? page.config.accent : page.config.warning);

    // One card for each gadget there is, side by side across the page.
    constexpr float cardGap = 12, cardTop = 270;
    constexpr float cardWidth =
        (1459 - cardGap * static_cast<float>(game::gadgetCount - 1)) /
        static_cast<float>(game::gadgetCount);
    std::vector<Rect> rects;
    const auto items = flow.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const MenuItem& item = items[i];
        const bool focused = flow.focus() == i;
        if (item.command == Command::Back) {
            rects.push_back(page.button(1054, 805, 160, 56, item, focused, false));
            continue;
        }
        if (item.command == Command::Start) {
            rects.push_back(page.button(1228, 805, 308, 56, item, focused, true));
            continue;
        }
        const auto gadget = static_cast<Gadget>(item.index);
        const float left = 77 + static_cast<float>(item.index) * (cardWidth + cardGap);
        const bool chosen = flow.selected(gadget);
        const glm::vec4 fill =
            chosen ? glm::vec4(page.config.accent.r * 0.14f, page.config.accent.g * 0.14f,
                               page.config.accent.b * 0.14f, 1.0f)
                   : panelFill;
        page.panel(left, cardTop, cardWidth, 300, fill,
                   chosen ? page.config.accent : panelBorder, chosen ? 2.0f : 1.0f);
        glm::vec4 ink = chosen ? page.config.accent : textPrimary;
        ink.a = item.enabled ? 1.0f : 0.45f;
        const float pixel = page.size(10);
        drawGadgetIcon(page.canvas, gadget, page.x(left + cardWidth / 2) - 5.5f * pixel,
                       page.y(cardTop + 44), pixel, ink);
        page.fitted(left + cardWidth / 2, cardTop + 184, item.label, 2, cardWidth - 6, ink, 1,
                    true);
        const int count = carriedCount(context.carried, gadget);
        page.textCentred(left + cardWidth / 2, cardTop + 216,
                         count >= 0 ? std::format("carry {}", count) : std::string("one"), 1.6f,
                         textMuted);
        page.fitted(left + cardWidth / 2, cardTop + 260,
                    chosen ? "PACKED" : flow.unlocked(gadget) ? "LEFT BEHIND" : "NOT YOURS YET",
                    1.6f, cardWidth - 12, chosen ? page.config.accent : textMuted, spaced, true);
        if (focused) {
            page.focusRing(left, cardTop, cardWidth, 300);
        }
        rects.push_back(page.rect(left, cardTop, cardWidth, 300));
    }

    if (const auto need = flow.missing()) {
        const std::string_view what =
            *need == Gadget::Grapple ? "the grappling hook" : "another gadget";
        page.fitted(77, 600, entry.name + " needs " + std::string(what) + ".", 2, 1400,
                    page.config.warning);
        page.text(77, 628, "Leave something else behind and pack it.", 2, textSecondary);
    } else if (flow.selectedCount() < game::slotCount) {
        page.text(77, 600, "Fill all four slots to start.", 2, page.config.warning);
    } else {
        page.text(77, 600, "To take something else, leave one of these behind first.", 2,
                  textMuted);
    }
    return rects;
}

std::vector<Rect> paused(Page& page, const Flow& flow) {
    page.dim();
    page.panel(550, 230, 500, 440);
    page.textCentred(800, 264, "PAUSED", 5, textPrimary, spaced);
    std::vector<Rect> rects;
    const auto items = flow.items();
    float y = 340;
    for (std::size_t i = 0; i < items.size(); ++i, y += 76) {
        rects.push_back(page.button(590, y, 420, 56, items[i], flow.focus() == i,
                                    items[i].command == Command::Resume));
    }
    return rects;
}

std::vector<Rect> debriefScreen(Page& page, const Flow& flow, const MenuContext& context) {
    page.backdrop();
    page.text(77, 56, "DEBRIEF // " + upper(context.level.name), 1.6f, textMuted, spaced);
    page.fitted(77, 82, "Mission complete", 7, 900, textPrimary);

    if (context.debrief != nullptr) {
        const game::Debrief& result = *context.debrief;
        page.panel(77, 200, 700, 520);
        page.text(105, 228, "PAY", 1.6f, textMuted, spaced);
        float y = 268;
        for (const game::PayLine& line : result.pay) {
            page.text(105, y, line.label, 2, line.money > 0 ? textPrimary : textMuted);
            page.textRight(749, y, money(line.money), 2,
                           line.money > 0 ? page.config.accent : textMuted);
            y += 36;
        }
        page.canvas.rect(page.x(105), page.y(y + 6), page.size(644), std::max(1.0f, page.size(1)),
                         panelBorder);
        page.text(105, y + 26, "Total", 3, textPrimary);
        page.textRight(749, y + 26, money(result.total), 3, page.config.accent);
        page.text(105, y + 76, "Funds now", 2, textSecondary);
        page.textRight(749, y + 76, money(context.save.money), 2, textSecondary);

        page.panel(805, 200, 718, 520);
        page.text(833, 228, "TIME", 1.6f, textMuted, spaced);
        page.text(833, 260, clockTime(result.seconds), 5, textPrimary);
        page.text(833, 312, "Target " + clockTime(context.level.targetSeconds), 2, textMuted);
        page.text(833, 376, "MEDALS", 1.6f, textMuted, spaced);
        y = 420;
        for (const game::Medal& medal : result.medals) {
            page.diamond(851, y + 7, 16, medal.earned ? page.config.warning : panelBorder);
            page.text(884, y, medal.name, 2, medal.earned ? textPrimary : textMuted);
            page.textRight(1495, y, medal.earned ? "EARNED" : "MISSED", 1.6f,
                           medal.earned ? success : textMuted, spaced);
            y += 56;
        }
    }

    std::vector<Rect> rects;
    const auto items = flow.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        rects.push_back(page.button(1215, 805, 308, 56, items[i], flow.focus() == i, true));
    }
    return rects;
}

} // namespace

std::string money(int amount) {
    std::string digits = std::to_string(amount);
    for (int at = static_cast<int>(digits.size()) - 3; at > (amount < 0 ? 1 : 0); at -= 3) {
        digits.insert(static_cast<std::size_t>(at), ",");
    }
    return "$" + digits;
}

std::string clockTime(float seconds) {
    const int whole = std::max(0, static_cast<int>(seconds));
    return std::format("{:02}:{:02}", whole / 60, whole % 60);
}

std::vector<std::string> wrap(std::string_view text, std::size_t most) {
    std::vector<std::string> lines;
    std::string line;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t space = std::min(text.find(' ', at), text.size());
        const std::string_view word = text.substr(at, space - at);
        at = space + 1;
        if (word.empty()) {
            continue;
        }
        if (!line.empty() && line.size() + 1 + word.size() > most) {
            lines.push_back(std::move(line));
            line.clear();
        }
        line += (line.empty() ? "" : " ") + std::string(word);
    }
    if (!line.empty()) {
        lines.push_back(std::move(line));
    }
    return lines;
}

std::vector<Rect> drawMenu(render::Canvas& canvas, const game::Flow& flow,
                           const MenuContext& context, const HudConfig& config, int width,
                           int height) {
    if (width <= 0 || height <= 0) {
        return {};
    }
    Page page(canvas, config, width, height);
    switch (flow.screen()) {
    case Screen::MainMenu: return mainMenu(page, flow, context);
    case Screen::Missions: return missionList(page, flow, context);
    case Screen::Briefing: return briefing(page, flow, context);
    case Screen::Loadout: return loadout(page, flow, context);
    case Screen::Paused: return paused(page, flow);
    case Screen::Debrief: return debriefScreen(page, flow, context);
    case Screen::Failed: {
        // The two lines of the HUD's failure panel, which is scaled by the height alone.
        const float scale = static_cast<float>(height) / 900.0f;
        const float middle = static_cast<float>(width) / 2.0f;
        const float top = static_cast<float>(height) / 2.0f - 130.0f * scale;
        const Rect line{middle - 240.0f * scale, top + 160.0f * scale, 480.0f * scale,
                        36.0f * scale};
        return {line, {line.x, line.y + 40.0f * scale, line.width, line.height}};
    }
    case Screen::Playing: break;
    }
    return {};
}

} // namespace ns::ui
