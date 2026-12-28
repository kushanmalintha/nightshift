#include "ui/menus.h"

#include "render/bitmap_font.h"
#include "ui/hud.h"
#include "ui/page.h"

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
using namespace page;

std::string missionNumber(const world::Level& level) {
    const std::string prefix = "mission_";
    return level.id.starts_with(prefix) ? level.id.substr(prefix.size()) : std::string("--");
}

// Three diamonds, lit for the medals the mission has earned: unseen, no takedowns, under the
// target time.
void drawMedals(Page& page, const game::MissionRecord& record, float left, float middle) {
    float at = left;
    for (const char* id : {"unseen", "noTakedowns", "underTime"}) {
        const bool earned =
            std::find(record.medals.begin(), record.medals.end(), id) != record.medals.end();
        page.diamond(at, middle, 10, earned ? page.config.warning : panelBorder);
        at += 26;
    }
}

constexpr std::string_view medalKey = "Medals: unseen, no takedowns, under target time";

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
        // The first button is the way onward.
        rects.push_back(page.button(100, y, 420, 56, items[i], flow.focus() == i,
                                    i == 0 && items[i].command != Command::NewGame));
        if (items[i].command == Command::ResumeMission) {
            page.fitted(548, y + 8, context.resumeName, 2, 320, textPrimary);
            page.text(548, y + 34, context.resumeDetail, 1.6f, textMuted, spaced);
        }
    }
    if (flow.confirmingNewGame()) {
        page.text(100, y, "This erases your funds and records.", 2, page.config.warning);
    }

    // What has been done so far.
    const bool anything = !context.save.missions.empty() || context.save.money > 0;
    if (anything) {
        page.panel(900, 360, 600, 380);
        page.text(928, 388, "RECORD", 1.6f, textMuted, spaced);
        page.text(928, 420, "Funds", 2, textSecondary);
        page.textRight(1472, 420, money(context.save.money), 2, page.config.accent);
        float row = 470;
        for (const auto& [id, record] : context.save.missions) {
            const auto level =
                std::find_if(context.levels.begin(), context.levels.end(),
                             [&](const world::Level& each) { return each.id == id; });
            const std::string name = level != context.levels.end() ? level->name : id;
            page.fitted(928, row, name, 2, 270, textPrimary);
            drawMedals(page, record, 1232, row + 7);
            page.textRight(1472, row, "Best " + clockTime(record.bestTimeSeconds), 2,
                           textSecondary);
            row += 42;
        }
    }
    page.text(100, 840, "ARROWS AND ENTER, OR THE MOUSE", 1.6f, textMuted, spaced);
    page.textRight(1500, 840, context.version, 1.6f, textMuted);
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
        if (item.command == Command::OpenShop) {
            rects.push_back(page.button(1228, 805, 308, 56, item, focused, false));
            page.textRight(1198, 826, "Funds " + money(context.save.money), 2,
                           page.config.accent);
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
                       !item.enabled ? textMuted : done ? page.config.success : page.config.accent, spaced);
        const std::string under =
            !item.enabled ? "Finish the job before it"
            : done        ? "Best " + clockTime(record->second.bestTimeSeconds)
                          : std::format("{} guards on site", peopleOn(level, context));
        page.textRight(1512, top + 58, under, 1.6f, textSecondary);
        if (done) {
            drawMedals(page, record->second, 1100, top + 30);
            const auto hardest = game::difficultyFromId(record->second.hardest);
            if (hardest) {
                page.textCentred(1126, top + 58,
                                 std::string("on ") + game::difficultyName(*hardest), 1.6f,
                                 textMuted);
            }
        }
        if (focused) {
            page.focusRing(77, top, 1459, 92);
        }
        rects.push_back(page.rect(77, top, 1459, 92));
    }
    page.text(260, 826, medalKey, 1.6f, textMuted);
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
        } else if (item.command == Command::SelectDifficulty) {
            const float left = 640 + static_cast<float>(item.index) * 118;
            const bool chosen = static_cast<std::size_t>(flow.difficulty()) == item.index;
            const glm::vec4 fill =
                chosen ? glm::vec4(page.config.accent.r * 0.14f, page.config.accent.g * 0.14f,
                                   page.config.accent.b * 0.14f, 1.0f)
                       : panelFill;
            page.panel(left, 805, 108, 56, fill, chosen ? page.config.accent : panelBorder,
                       chosen ? 2.0f : 1.0f);
            page.fitted(left + 54, 826, item.label, 2, 100,
                        chosen ? page.config.accent : textSecondary, 1, true);
            if (focused) {
                page.focusRing(left, 805, 108, 56);
            }
            rects.push_back(page.rect(left, 805, 108, 56));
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
                           low ? page.config.success : high ? page.config.danger : page.config.warning,
                           spaced);
            if (focused) {
                page.focusRing(77, top, 520, 62);
            }
            rects.push_back(page.rect(77, top, 520, 62));
        }
    }
    page.text(640, 786, "DIFFICULTY", 1.6f, textMuted, spaced);
    if (context.difficulties != nullptr) {
        page.text(640, 872, context.difficulties->of(flow.difficulty()).summary, 1.6f,
                  textSecondary);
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
    page.panel(550, 230, 500, 516);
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
        y += 76;
        if (result.paid < result.total) {
            // A replay pays only what beats the best run so far.
            page.text(105, y, "Paid for this job before", 2, textMuted);
            page.textRight(749, y, "-" + money(result.total - result.paid), 2, textMuted);
            page.text(105, y + 36, "Paid now", 2, textPrimary);
            page.textRight(749, y + 36, money(result.paid), 2, page.config.accent);
            y += 80;
        }
        page.text(105, y, "Funds now", 2, textSecondary);
        page.textRight(749, y, money(context.save.money), 2, textSecondary);

        page.panel(805, 200, 718, 520);
        page.text(833, 228, "TIME", 1.6f, textMuted, spaced);
        page.text(833, 260, clockTime(result.seconds), 5, textPrimary);
        page.text(833, 312, "Target " + clockTime(context.level.targetSeconds), 2, textMuted);
        if (const auto played = game::difficultyFromId(result.difficulty)) {
            page.textRight(1495, 276, std::string("Played on ") + game::difficultyName(*played),
                           2, textSecondary);
        }
        page.text(833, 376, "MEDALS", 1.6f, textMuted, spaced);
        y = 420;
        for (const game::Medal& medal : result.medals) {
            page.diamond(851, y + 7, 16, medal.earned ? page.config.warning : panelBorder);
            page.text(884, y, medal.name, 2, medal.earned ? textPrimary : textMuted);
            page.textRight(1495, y, medal.earned ? "EARNED" : "MISSED", 1.6f,
                           medal.earned ? page.config.success : textMuted, spaced);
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

// Two footprints, for the upgrade that has no gadget.
constexpr std::array<std::string_view, 11> soleIcon{
    ".###.......", "#####......", "#####......", ".###...###.", "......#####", ".##...#####",
    ".###...###.", "...........", ".......##..", ".......###.", "..........."};

std::string percentLess(float share) {
    return std::format("{}%", static_cast<int>(std::lround((1.0f - share) * 100.0f)));
}

// What the next level of an upgrade does, or the last one if all are bought.
std::string upgradeWords(const game::Upgrade& upgrade, int level,
                         const game::CarryLimits& carried) {
    const bool complete = level >= static_cast<int>(upgrade.levels.size());
    const int next = complete ? level : level + 1;
    switch (upgrade.effect) {
    case game::UpgradeEffect::Carry: {
        const int now = game::carryLimit(carried, upgrade.gadget);
        const int then = now + static_cast<int>(game::valueOf(upgrade, next) -
                                                game::valueOf(upgrade, level));
        return complete ? std::format("Carry {}", now) : std::format("Carry {} > {}", now, then);
    }
    case game::UpgradeEffect::LockpickTime:
        return "Locks take " + percentLess(game::valueOf(upgrade, next)) + " less time";
    case game::UpgradeEffect::MovementNoise:
        return "Steps carry " + percentLess(game::valueOf(upgrade, next)) + " less far";
    }
    return {};
}

std::vector<Rect> shop(Page& page, const Flow& flow, const MenuContext& context) {
    page.backdrop();
    page.text(77, 56, "BETWEEN JOBS", 1.6f, textMuted, spaced);
    page.text(77, 82, "Upgrades", 7, textPrimary);
    page.textRight(1536, 56, "FUNDS", 1.6f, textMuted, spaced);
    page.textRight(1536, 86, money(context.save.money), 5, page.config.accent);

    std::vector<game::Gadget> owned;
    for (std::size_t i = 0; i < game::gadgetCount; ++i) {
        if (flow.unlocked(static_cast<Gadget>(i))) {
            owned.push_back(static_cast<Gadget>(i));
        }
    }
    constexpr float cardGap = 12, cardTop = 230, cardTall = 400;
    const auto count = static_cast<float>(std::max<std::size_t>(1, context.upgrades.size()));
    const float cardWidth = (1459 - cardGap * (count - 1)) / count;

    std::vector<Rect> rects;
    const auto items = flow.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
        const MenuItem& item = items[i];
        const bool focused = flow.focus() == i;
        if (item.command == Command::Back) {
            rects.push_back(page.button(77, 805, 160, 56, item, focused, false));
            continue;
        }
        const game::Upgrade& upgrade = context.upgrades[item.index];
        const float left = 77 + static_cast<float>(item.index) * (cardWidth + cardGap);
        const float middle = left + cardWidth / 2;
        const int level = game::levelOf(upgrade, context.save.upgrades);
        const auto state =
            game::offerState(upgrade, context.save.upgrades, context.save.money, owned);
        const bool complete = state == game::OfferState::Complete;
        const bool confirming = flow.confirmingPurchase() == item.index;
        page.panel(left, cardTop, cardWidth, cardTall, panelFill,
                   confirming ? page.config.warning
                              : complete ? page.config.success : panelBorder,
                   confirming || complete ? 2.0f : 1.0f);

        glm::vec4 ink = item.enabled || complete ? textPrimary : textMuted;
        const float pixel = page.size(10);
        const float iconLeft = page.x(middle) - 5.5f * pixel;
        const float iconTop = page.y(cardTop + 30);
        if (upgrade.effect == game::UpgradeEffect::MovementNoise) {
            for (std::size_t row = 0; row < soleIcon.size(); ++row) {
                for (std::size_t column = 0; column < soleIcon[row].size(); ++column) {
                    if (soleIcon[row][column] == '#') {
                        page.canvas.rect(iconLeft + static_cast<float>(column) * pixel,
                                         iconTop + static_cast<float>(row) * pixel, pixel, pixel,
                                         ink);
                    }
                }
            }
        } else {
            const Gadget picture = upgrade.effect == game::UpgradeEffect::Carry
                                       ? upgrade.gadget
                                       : Gadget::Lockpick;
            drawGadgetIcon(page.canvas, picture, iconLeft, iconTop, pixel, ink);
        }

        page.fitted(middle, cardTop + 166, item.label, 2, cardWidth - 12, ink, 1, true);
        float line = cardTop + 204;
        for (const std::string& words :
             wrap(upgradeWords(upgrade, level, context.carried),
                  page.fits(cardWidth - 16, 1.6f))) {
            page.textCentred(middle, line, words, 1.6f, textSecondary);
            line += 22;
        }

        // One mark for each level, lit once bought.
        const auto levels = static_cast<float>(upgrade.levels.size());
        float mark = middle - (levels * 22 - 8) / 2;
        for (int at = 0; at < static_cast<int>(upgrade.levels.size()); ++at, mark += 22) {
            page.panel(mark, cardTop + 264, 14, 14,
                       at < level ? page.config.success : slabFill,
                       at < level ? page.config.success : textMuted);
        }

        if (!complete) {
            page.fitted(middle, cardTop + 308,
                        money(upgrade.levels[static_cast<std::size_t>(level)].price), 3,
                        cardWidth - 12,
                        state == game::OfferState::Buyable ? page.config.accent : textMuted, 1,
                        true);
        }
        const bool waiting = confirming && state == game::OfferState::Buyable;
        const char* word = waiting                                ? "PRESS AGAIN"
                           : state == game::OfferState::Buyable  ? "BUY"
                           : state == game::OfferState::TooDear  ? "NOT ENOUGH"
                           : state == game::OfferState::Complete ? "ALL BOUGHT"
                                                                 : "NOT YOURS YET";
        page.fitted(middle, cardTop + 362, word, 1.6f, cardWidth - 12,
                    waiting ? page.config.warning
                    : state == game::OfferState::Buyable  ? page.config.accent
                    : state == game::OfferState::Complete ? page.config.success
                                                          : textMuted,
                    spaced, true);
        if (focused) {
            page.focusRing(left, cardTop, cardWidth, cardTall);
        }
        rects.push_back(page.rect(left, cardTop, cardWidth, cardTall));
    }
    page.text(77, 670, "A replay of a job pays only what beats your best run of it.", 2,
              textMuted);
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
    case Screen::Shop: return shop(page, flow, context);
    case Screen::Failed: {
        // The two lines of the HUD's failure panel, which is scaled as the HUD is.
        const float scale = static_cast<float>(height) / 900.0f * config.uiScale;
        const float middle = static_cast<float>(width) / 2.0f;
        const float top = static_cast<float>(height) / 2.0f - 130.0f * scale;
        const Rect line{middle - 240.0f * scale, top + 160.0f * scale, 480.0f * scale,
                        36.0f * scale};
        return {line, {line.x, line.y + 40.0f * scale, line.width, line.height}};
    }
    case Screen::Playing:
    case Screen::Settings: break; // drawSettings
    }
    return {};
}

} // namespace ns::ui
