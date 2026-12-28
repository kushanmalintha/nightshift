#include "ui/menus.h"

#include "ui/page.h"

#include <format>

namespace ns::ui {
namespace {

using game::Setting;
using game::SettingRow;
using game::SettingsHit;
using game::SettingsPage;
using game::SettingsPart;
using game::SettingsTab;
using namespace page;

// In reference units, on the 1600 by 900 page.
constexpr float panelLeft = 250;
constexpr float panelWidth = 1100;
constexpr float rowsTop = 232;
constexpr float rowHeight = 33;
constexpr float rowGap = 3;
constexpr float labelLeft = panelLeft + 28;
constexpr float valueLeft = 800; // where values, sliders and keys begin
constexpr float valueWidth = 522;
constexpr float arrowWidth = 40;
constexpr float keyWidth = 250;

// A small pointing triangle for the ends of a value.
void chevron(Page& page, float atX, float atY, bool right, const glm::vec4& colour) {
    const glm::vec2 centre{page.x(atX), page.y(atY)};
    const float half = page.size(7);
    const float way = right ? half : -half;
    page.canvas.quad({centre + glm::vec2(way, 0.0f), centre + glm::vec2(-way * 0.6f, -half),
                      centre + glm::vec2(-way * 0.6f, half), centre + glm::vec2(way, 0.0f)},
                     {colour, colour, colour, colour});
}

} // namespace

std::vector<SettingsArea> drawSettings(render::Canvas& canvas, const game::SettingsPage& settings,
                                       const HudConfig& config, int width, int height) {
    if (width <= 0 || height <= 0) {
        return {};
    }
    Page page(canvas, config, width, height);
    page.backdrop();
    page.text(panelLeft, 56, "HOW YOU LIKE IT", 1.6f, textMuted, spaced);
    page.text(panelLeft, 82, "Settings", 7, textPrimary);

    std::vector<SettingsArea> areas;
    const auto area = [&](float atX, float atY, float wide, float tall, SettingsPart part,
                          std::size_t index = 0, std::size_t column = 0) {
        areas.push_back({page.rect(atX, atY, wide, tall), {part, index, column}});
    };

    constexpr int tabCount = static_cast<int>(SettingsTab::Count);
    constexpr float tabGap = 8;
    constexpr float tabWidth = (panelWidth - tabGap * (tabCount - 1)) / tabCount;
    for (int i = 0; i < tabCount; ++i) {
        const auto tab = static_cast<SettingsTab>(i);
        const bool shown = tab == settings.tab();
        const float left = panelLeft + static_cast<float>(i) * (tabWidth + tabGap);
        page.panel(left, 166, tabWidth, 46, shown ? config.accent : panelFill,
                   shown ? config.accent : panelBorder);
        page.textCentred(left + tabWidth / 2, 182, game::tabName(tab), 2,
                         shown ? onAccent : textSecondary, spaced);
        area(left, 166, tabWidth, 46, SettingsPart::Tab, static_cast<std::size_t>(i));
    }
    if (settings.focus() == 0) {
        page.focusRing(panelLeft, 166, panelWidth, 46);
    }

    const std::vector<SettingRow> rows = settings.rows();
    const bool keys = !rows.empty() && rows.front().setting == Setting::Key;
    if (keys) {
        page.text(valueLeft, rowsTop - 2, "KEY", 1.6f, textMuted, spaced);
        page.text(valueLeft + keyWidth + 22, rowsTop - 2, "OR", 1.6f, textMuted, spaced);
    }
    float top = rowsTop + (keys ? 18.0f : 0.0f);
    for (std::size_t i = 0; i < rows.size(); ++i, top += rowHeight + rowGap) {
        const SettingRow& row = rows[i];
        const bool focused = settings.focus() == i + 1;
        const float alpha = row.enabled ? 1.0f : 0.45f;
        const glm::vec4 ink{textPrimary.r, textPrimary.g, textPrimary.b, alpha};
        page.panel(panelLeft, top, panelWidth, rowHeight,
                   focused ? glm::vec4(config.accent.r * 0.14f, config.accent.g * 0.14f,
                                       config.accent.b * 0.14f, 1.0f)
                           : panelFill);
        page.text(labelLeft, top + 10, row.label, 2, ink);
        area(panelLeft, top, panelWidth, rowHeight, SettingsPart::Row, i);

        if (row.setting == Setting::Key) {
            for (std::size_t k = 0; k < game::keysPerControl; ++k) {
                const float left = valueLeft + static_cast<float>(k) * (keyWidth + 22);
                const bool here = focused && settings.column() == k;
                const bool waiting = here && settings.capturing();
                const std::string& name = row.keys[k];
                // A control with no key at all is pointed out, in words and colour.
                const bool unset = row.keys[0].empty() && row.keys[1].empty() && k == 0;
                page.panel(left, top + 3, keyWidth, rowHeight - 6,
                           waiting ? config.accent : slabFill,
                           here ? textPrimary : panelBorder, here ? 2.0f : 1.0f);
                const std::string_view shown = waiting        ? "PRESS A KEY"
                                               : !name.empty() ? std::string_view(name)
                                               : unset         ? "NOT SET"
                                                               : "-";
                page.textCentred(left + keyWidth / 2, top + 10, shown, 2,
                                 waiting                  ? onAccent
                                 : unset                  ? config.warning
                                 : name.empty()           ? textMuted
                                                          : textPrimary);
                area(left, top + 3, keyWidth, rowHeight - 6, SettingsPart::KeyCell, i, k);
            }
            continue;
        }

        const glm::vec4 arrows{config.accent.r, config.accent.g, config.accent.b,
                               row.enabled ? 1.0f : 0.25f};
        chevron(page, valueLeft + arrowWidth / 2, top + rowHeight / 2, false, arrows);
        chevron(page, valueLeft + valueWidth - arrowWidth / 2, top + rowHeight / 2, true, arrows);
        area(valueLeft, top, arrowWidth, rowHeight, SettingsPart::Less, i);
        area(valueLeft + valueWidth - arrowWidth, top, arrowWidth, rowHeight, SettingsPart::More,
             i);
        if (row.share >= 0.0f) {
            constexpr float barLeft = valueLeft + arrowWidth + 16;
            constexpr float barWidth = 270;
            page.canvas.rect(page.x(barLeft), page.y(top + 13), page.size(barWidth), page.size(8),
                             {1.0f, 1.0f, 1.0f, 0.1f});
            page.canvas.rect(page.x(barLeft), page.y(top + 13), page.size(barWidth * row.share),
                             page.size(8), config.accent);
            page.textRight(valueLeft + valueWidth - arrowWidth - 14, top + 10, row.value, 2, ink);
        } else {
            page.textCentred(valueLeft + valueWidth / 2, top + 10, row.value, 2, ink, spaced);
        }
    }

    const MenuItem reset{game::Command::Back, 0, "RESET THIS TAB"};
    const MenuItem back{game::Command::Back, 0, "BACK"};
    page.button(panelLeft, 822, 300, 50, reset, settings.focus() == settings.resetFocus(), false);
    area(panelLeft, 822, 300, 50, SettingsPart::Reset);
    page.button(panelLeft + panelWidth - 200, 822, 200, 50, back,
                settings.focus() == settings.backFocus(), true);
    area(panelLeft + panelWidth - 200, 822, 200, 50, SettingsPart::Back);

    const std::string_view help =
        settings.capturing() ? "ESC CANCELS, DELETE EMPTIES"
        : keys               ? "ENTER OR CLICK A KEY TO CHANGE IT"
                             : "UP AND DOWN, THEN LEFT AND RIGHT";
    page.textCentred(800, 838, help, 1.6f, textMuted, spaced);
    return areas;
}

} // namespace ns::ui
