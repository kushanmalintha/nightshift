#include "render/humanoid.h"

#include "core/angles.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace ns::render {
namespace {

// In the dog's own space Z is forward and its right is -X. About 0.8 m tall as built.
std::vector<FigurePart> dogParts(const Figure& figure) {
    const float s = figure.height / 0.8f;
    glm::mat4 body =
        glm::rotate(glm::translate(glm::mat4(1.0f), figure.feet),
                    glm::radians(-figure.yawDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
    if (figure.lying) {
        // Over on its side, the legs out: the middle of the body stays at feet.
        body = glm::rotate(glm::translate(body, {0.46f * s, 0.14f * s, 0.0f}),
                           glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    }
    std::vector<FigurePart> parts;
    const auto add = [&parts, s](const glm::mat4& frame, const glm::vec3& centre,
                                 const glm::vec3& size, FigureColor color) {
        parts.push_back({glm::translate(frame, centre * s), size * s, color});
    };
    const auto swung = [s](const glm::mat4& frame, const glm::vec3& pivot, float degrees) {
        return glm::rotate(glm::translate(frame, pivot * s), glm::radians(-degrees),
                           glm::vec3(1.0f, 0.0f, 0.0f));
    };

    // Legs move in diagonal pairs.
    for (const float side : {1.0f, -1.0f}) {
        for (const float end : {1.0f, -1.0f}) {
            const glm::mat4 leg = swung(body, {side * 0.1f, 0.38f, end * 0.27f},
                                        side * end * figure.legDegrees);
            add(leg, {0.0f, -0.19f, 0.0f}, {0.08f, 0.38f, 0.09f}, FigureColor::Coat);
        }
    }
    add(body, {0.0f, 0.47f, 0.0f}, {0.26f, 0.27f, 0.72f}, FigureColor::Coat);
    add(body, {0.0f, 0.49f, 0.2f}, {0.28f, 0.29f, 0.3f}, FigureColor::Coat); // chest
    add(swung(body, {0.0f, 0.55f, -0.36f}, 0.0f), {0.0f, 0.09f, -0.08f}, {0.06f, 0.2f, 0.07f},
        FigureColor::Gear); // tail, up

    // Neck and head turn down together to bite.
    const glm::mat4 neck = swung(body, {0.0f, 0.55f, 0.32f}, -figure.armDegrees);
    add(neck, {0.0f, 0.06f, 0.05f}, {0.15f, 0.2f, 0.15f}, FigureColor::Coat);
    add(neck, {0.0f, 0.16f, 0.14f}, {0.2f, 0.18f, 0.2f}, FigureColor::Coat);
    add(neck, {0.0f, 0.12f, 0.29f}, {0.11f, 0.09f, 0.14f}, FigureColor::Gear); // muzzle
    for (const float side : {1.0f, -1.0f}) {
        add(neck, {side * 0.065f, 0.28f, 0.1f}, {0.05f, 0.09f, 0.04f}, FigureColor::Gear); // ear
    }
    // A collar with a small lamp: a dog carries no torch, and must still be seen coming.
    add(neck, {0.0f, -0.01f, 0.06f}, {0.17f, 0.045f, 0.17f}, FigureColor::Gear);
    add(neck, {0.0f, -0.035f, 0.15f}, {0.035f, 0.035f, 0.02f},
        figure.torchOn ? FigureColor::Amber : FigureColor::Gear);
    return parts;
}

} // namespace

std::vector<FigurePart> figureParts(const Figure& figure) {
    // In the figure's own space Z is forward and its right is -X. Heights are shares of the
    // body height.
    const float h = figure.height;
    glm::mat4 body =
        glm::rotate(glm::translate(glm::mat4(1.0f), figure.feet),
                    glm::radians(-figure.yawDegrees), glm::vec3(0.0f, 1.0f, 0.0f));
    std::vector<FigurePart> parts;
    if (figure.hidden) {
        return parts;
    }
    if (figure.dog) {
        return dogParts(figure);
    }
    if (figure.lying) {
        // Tipped onto its front: up becomes forward, and the chest faces the floor.
        constexpr float rest = 0.16f; // the thickness that keeps it on top of the floor
        body = glm::rotate(glm::translate(body, {0.0f, rest, -h * 0.5f}), glm::radians(90.0f),
                           glm::vec3(1.0f, 0.0f, 0.0f));
    }
    const auto add = [&parts](const glm::mat4& frame, const glm::vec3& centre,
                              const glm::vec3& size, FigureColor color) {
        parts.push_back({glm::translate(frame, centre), size, color});
    };
    // A limb hangs from its pivot and swings forward by degrees.
    const auto limb = [&body](const glm::vec3& pivot, float degrees) {
        return glm::rotate(glm::translate(body, pivot), glm::radians(-degrees),
                           glm::vec3(1.0f, 0.0f, 0.0f));
    };

    const FigureColor uniform = figure.heavy        ? FigureColor::Armor
                                : figure.supervisor ? FigureColor::Officer
                                                    : FigureColor::Uniform;
    const float bulk = figure.heavy ? 1.35f : 1.0f; // across and through
    const float armOut = 0.285f + (figure.heavy ? 0.085f : 0.0f);
    const float hip = 0.47f * h;
    const float shoulder = 0.78f * h;
    for (const float side : {1.0f, -1.0f}) { // left, then right
        const glm::mat4 leg = limb({side * 0.11f, hip, 0.0f}, side * figure.legDegrees);
        add(leg, {0.0f, -hip * 0.47f, 0.0f}, {0.17f * bulk, hip * 0.94f, 0.19f * bulk},
            FigureColor::Trousers);
        add(leg, {0.0f, -hip + 0.04f, 0.04f}, {0.18f, 0.08f, 0.28f}, FigureColor::Gear);
    }

    add(body, {0.0f, 0.635f * h, 0.0f}, {0.44f * bulk, 0.33f * h, 0.25f * bulk}, uniform);
    add(body, {0.0f, 0.49f * h, 0.0f}, {0.46f * bulk, 0.07f, 0.27f * bulk},
        FigureColor::Gear); // belt
    if (figure.heavy) {
        for (const float side : {1.0f, -1.0f}) { // shoulder plates
            add(body, {side * armOut, shoulder + 0.02f, 0.0f}, {0.2f, 0.11f, 0.26f},
                FigureColor::Gear);
        }
    }
    add(body, {0.0f, 0.875f * h, 0.0f}, {0.23f, 0.13f * h, 0.23f}, FigureColor::Skin);
    if (figure.heavy) { // a helmet, down over the ears
        add(body, {0.0f, 0.94f * h, -0.01f}, {0.32f, 0.11f * h, 0.33f}, FigureColor::Armor);
    } else {
        add(body, {0.0f, 0.96f * h, 0.02f}, {0.26f, 0.07f * h, 0.29f},
            figure.supervisor ? FigureColor::Metal : FigureColor::Gear); // cap
    }

    // The left arm swings freely, against the left leg.
    const glm::mat4 free = limb({armOut, shoulder, 0.0f}, -figure.armDegrees);
    add(free, {0.0f, -0.16f * h, 0.0f}, {0.12f, 0.32f * h, 0.14f}, uniform);
    add(free, {0.0f, -0.35f * h, 0.0f}, {0.09f, 0.1f, 0.1f}, FigureColor::Skin);

    // The right arm holds the flashlight: upper arm down, forearm reaching to it.
    const float torchHeight = figure.torch.x;
    const float torchForward = figure.torch.y;
    const float torchX = -figure.torch.z;
    const glm::vec3 shoulderAt{-armOut, shoulder, 0.0f};
    const glm::vec3 elbow{-armOut, torchHeight, -0.04f};
    add(body, (shoulderAt + elbow) * 0.5f, {0.12f, shoulder - torchHeight + 0.08f, 0.14f},
        uniform);

    const glm::vec3 hand{torchX, torchHeight, torchForward + 0.04f};
    const glm::vec3 forearm = hand - elbow;
    const float length = glm::length(forearm);
    const glm::mat4 reach =
        glm::rotate(glm::translate(body, elbow + forearm * 0.5f),
                    std::atan2(forearm.x, forearm.z), glm::vec3(0.0f, 1.0f, 0.0f));
    add(reach, {0.0f, 0.0f, 0.0f}, {0.1f, 0.1f, length}, uniform);
    add(body, hand, {0.09f, 0.09f, 0.09f}, FigureColor::Skin);
    add(body, {torchX, torchHeight, torchForward + 0.13f}, {0.07f, 0.07f, 0.14f},
        FigureColor::Gear);
    add(body, {torchX, torchHeight, torchForward + 0.205f}, {0.06f, 0.06f, 0.012f},
        figure.torchOn ? FigureColor::Lens : FigureColor::Gear);
    return parts;
}

world::Box partBounds(const FigurePart& part) {
    const glm::vec3 half = part.size * 0.5f;
    const glm::vec3 extent = glm::abs(glm::vec3(part.transform[0])) * half.x +
                             glm::abs(glm::vec3(part.transform[1])) * half.y +
                             glm::abs(glm::vec3(part.transform[2])) * half.z;
    return {"", glm::vec3(part.transform[3]), extent * 2.0f, world::Material::Concrete};
}

Image makeFigurePalette(const std::optional<SignalColors>& signals) {
    constexpr auto count = static_cast<int>(FigureColor::Count);
    constexpr std::array<std::array<std::uint8_t, 4>, count> colors{{
        {58, 74, 112, 255},   // uniform
        {44, 50, 68, 255},    // trousers
        {176, 128, 100, 255}, // skin
        {34, 36, 42, 255},    // boots, belt, cap, flashlight
        {235, 244, 255, 0},   // lens, glowing
        {112, 122, 134, 255}, // metal
        {90, 230, 255, 0},    // the target, glowing
        {255, 186, 84, 0},    // keycard, glowing
        {96, 214, 138, 0},    // cash, glowing
        {255, 66, 52, 0},     // a camera's lamp, glowing
        {90, 255, 150, 0},    // a button or a camera turned off, glowing
        {255, 170, 40, 0},    // anchors, sensor spaces and jammed cameras, glowing
        {124, 46, 54, 255},   // a supervisor's uniform
        {104, 74, 46, 255},   // a dog's coat
        {62, 70, 60, 255},    // a heavy guard's armour
    }};
    Image image{count, 1, {}};
    for (const auto& color : colors) {
        image.rgba.insert(image.rgba.end(), color.begin(), color.end());
    }
    if (signals) {
        const auto paint = [&image](FigureColor color, const glm::vec3& with) {
            for (int channel = 0; channel < 3; ++channel) {
                image.rgba[static_cast<std::size_t>(color) * 4 +
                           static_cast<std::size_t>(channel)] =
                    static_cast<std::uint8_t>(std::clamp(with[channel], 0.0f, 1.0f) * 255.0f +
                                              0.5f);
            }
        };
        paint(FigureColor::Red, signals->red);
        paint(FigureColor::Green, signals->green);
        paint(FigureColor::Amber, signals->amber);
    }
    return image;
}

Image makeFigureSurfaces(const SurfaceSettings& cloth, const SurfaceSettings& armor) {
    constexpr auto count = static_cast<int>(FigureColor::Count);
    Image image{count, 1, {}};
    for (int i = 0; i < count; ++i) {
        const auto color = static_cast<FigureColor>(i);
        const bool hard = color == FigureColor::Armor || color == FigureColor::Metal;
        const SurfaceSettings& surface = hard ? armor : cloth;
        image.rgba.insert(image.rgba.end(),
                          {static_cast<std::uint8_t>(surface.roughness * 255.0f + 0.5f),
                           static_cast<std::uint8_t>(surface.metallic * 255.0f + 0.5f),
                           static_cast<std::uint8_t>(surface.clearCoat * 255.0f + 0.5f), 255});
    }
    return image;
}

glm::vec2 paletteUv(FigureColor color) {
    const auto count = static_cast<float>(FigureColor::Count);
    return {(static_cast<float>(color) + 0.5f) / count, 0.5f};
}

} // namespace ns::render
