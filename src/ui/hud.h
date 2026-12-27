#pragma once

#include "game/hud_state.h"
#include "render/canvas.h"
#include "ui/hud_config.h"

namespace ns::ui {

// Lays out the in-game HUD (docs/UI_SPEC.md section 3) for a screen of this size.
void drawHud(render::Canvas& canvas, const game::HudState& state, const HudConfig& config,
             int width, int height);

// A gadget's picture, 11 by 11 squares of `pixel` screen pixels from (x, y).
void drawGadgetIcon(render::Canvas& canvas, game::Gadget gadget, float x, float y, float pixel,
                    const glm::vec4& colour);

} // namespace ns::ui
