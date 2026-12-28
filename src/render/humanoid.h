#pragma once

#include "render/procedural_texture.h"
#include "world/level.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <vector>

// The blocky guard, built from boxes and animated by code. Needs no GPU.
namespace ns::render {

enum class FigureColor {
    Uniform,
    Trousers,
    Skin,
    Gear,
    Lens,
    Metal, // the housings of cameras and lift panels
    Core,  // what a mission is after, glowing like the rest below
    Card,
    Cash,
    Red,
    Green,
    Amber,
    Officer, // a supervisor's uniform
    Coat,    // a dog's
    Armor,   // a heavy guard's
    Count
};

// One guard as it is this frame.
struct Figure {
    glm::vec3 feet{};
    float yawDegrees = 0.0f; // as in core::heading
    float height = 1.8f;
    float legDegrees = 0.0f; // the left leg forward by this much, the right leg back
    float armDegrees = 0.0f; // the free arm, against the leg on its side
    glm::vec3 torch{};       // where the flashlight is held: up, forward, right of the feet
    bool lying = false;      // unconscious, face down, the middle of the body at feet
    bool hidden = false;     // not to be drawn: carried off or in a locker
    bool torchOn = true;
    bool supervisor = false; // another uniform and a pale cap, to be told from the others
    // A guard dog, height to the top of its head. armDegrees lowers its head, for a bite,
    // and lying puts it on its side. It holds no torch.
    bool dog = false;
    bool heavy = false; // broader, armoured and helmeted
};

struct FigurePart {
    glm::mat4 transform{1.0f}; // places a box centred on the origin
    glm::vec3 size{};
    FigureColor color = FigureColor::Uniform;
};

std::vector<FigurePart> figureParts(const Figure& figure);

// The axis-aligned box around a part.
world::Box partBounds(const FigurePart& part);

// The colours that tell a state apart in the world: laser beams and the lamps of cameras,
// sensors and lifts. As shown on screen, 0 to 1.
struct SignalColors {
    glm::vec3 red{1.0f};
    glm::vec3 green{1.0f};
    glm::vec3 amber{1.0f};
};

// One texel per FigureColor, side by side. An alpha below 255 makes a colour glow. signals
// takes the place of the red, green and amber.
Image makeFigurePalette(const std::optional<SignalColors>& signals = std::nullopt);

// How each colour of the palette answers to light, laid out like it: armour and metal as
// armor, everything else as cloth.
Image makeFigureSurfaces(const SurfaceSettings& cloth, const SurfaceSettings& armor);

// The texture coordinate of a colour in that palette.
glm::vec2 paletteUv(FigureColor color);

} // namespace ns::render
