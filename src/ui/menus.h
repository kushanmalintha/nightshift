#pragma once

#include "game/difficulty.h"
#include "game/flow.h"
#include "game/inventory.h"
#include "game/progress.h"
#include "game/settings_page.h"
#include "render/canvas.h"
#include "ui/hud_config.h"
#include "world/level.h"

#include <glm/vec2.hpp>

#include <string>
#include <string_view>
#include <span>
#include <vector>

namespace ns::ui {

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    bool contains(const glm::vec2& at) const {
        return at.x >= x && at.x < x + width && at.y >= y && at.y < y + height;
    }
};

// What the menus show besides the flow itself.
struct MenuContext {
    const world::Level& level;
    const game::SaveData& save;
    const game::CarryLimits& carried;
    const game::Debrief* debrief = nullptr; // of the mission just finished
    std::span<const world::Level> levels;   // of every mission of the campaign, in order
    std::span<const std::string> dogTypes;  // the guard types that are dogs, not people
    std::span<const game::Upgrade> upgrades; // that the shop sells
    const game::DifficultySettings* difficulties = nullptr;
    // The mission left part way, if the main menu offers one: its name, and how it stands.
    std::string resumeName;
    std::string resumeDetail;
    std::string version; // of the game
};

// Draws the screen the flow is on (docs/UI_SPEC.md sections 4 and 5) and returns where each
// of flow.items() is, in the same order. Nothing is drawn while playing; over a failed
// mission the HUD draws the panel and this only says where its two lines are.
std::vector<Rect> drawMenu(render::Canvas& canvas, const game::Flow& flow,
                           const MenuContext& context, const HudConfig& config, int width,
                           int height);

// Where something on the settings screen is.
struct SettingsArea {
    Rect rect;
    game::SettingsHit hit;
};

// Draws the settings screen (section 5.3) and returns what the mouse can be on, the later
// ones on top of the earlier.
std::vector<SettingsArea> drawSettings(render::Canvas& canvas, const game::SettingsPage& settings,
                                       const HudConfig& config, int width, int height);

// "$12,500"
std::string money(int amount);
// "07:05"
std::string clockTime(float seconds);
// Breaks text into lines no longer than `most` characters, between words.
std::vector<std::string> wrap(std::string_view text, std::size_t most);

} // namespace ns::ui
