#include "render/procedural_texture.h"

#include <doctest/doctest.h>

#include <cmath>
#include <initializer_list>

using ns::render::Image;
using ns::render::makeMaterialMaps;
using ns::render::makeMaterialTexture;
using ns::render::SurfaceSettings;
using ns::world::Material;

namespace {

// Mean difference in the red channel between two columns, or between two rows.
float edgeDifference(const Image& image, int first, int second, bool columns) {
    float sum = 0.0f;
    for (int i = 0; i < image.width; ++i) {
        const int a = columns ? i * image.width + first : first * image.width + i;
        const int b = columns ? i * image.width + second : second * image.width + i;
        sum += std::abs(static_cast<float>(image.rgba[static_cast<std::size_t>(a) * 4]) -
                        static_cast<float>(image.rgba[static_cast<std::size_t>(b) * 4]));
    }
    return sum / static_cast<float>(image.width);
}

} // namespace

TEST_CASE("material textures are opaque, sized and repeatable for a seed") {
    for (const auto material : {Material::Concrete, Material::Carpet, Material::Metal,
                                Material::Glass}) {
        const Image image = makeMaterialTexture(material, 64, 5);

        CHECK(image.width == 64);
        CHECK(image.height == 64);
        REQUIRE(image.rgba.size() == 64 * 64 * 4);
        for (std::size_t i = 3; i < image.rgba.size(); i += 4) {
            REQUIRE(image.rgba[i] == 255);
        }
        CHECK(image.rgba == makeMaterialTexture(material, 64, 5).rgba);
        CHECK(image.rgba != makeMaterialTexture(material, 64, 6).rgba);
    }
}

TEST_CASE("materials look different from each other") {
    const auto concrete = makeMaterialTexture(Material::Concrete, 64, 5).rgba;
    const auto carpet = makeMaterialTexture(Material::Carpet, 64, 5).rgba;
    const auto metal = makeMaterialTexture(Material::Metal, 64, 5).rgba;

    CHECK(concrete != carpet);
    CHECK(carpet != metal);
    CHECK(concrete != metal);
}

TEST_CASE("textures without seams tile: the wrap edge is no rougher than the inside") {
    for (const auto material : {Material::Concrete, Material::Carpet}) {
        const Image image = makeMaterialTexture(material, 256, 5);
        for (const bool columns : {true, false}) {
            const float inside = edgeDifference(image, 100, 101, columns);
            CHECK(edgeDifference(image, 255, 0, columns) < inside * 1.6f + 1.0f);
        }
    }
}

TEST_CASE("normal maps are unit vectors that face out of the surface") {
    for (const auto material : {Material::Concrete, Material::Carpet, Material::Metal}) {
        const Image normal =
            makeMaterialMaps(material, 64, 5, SurfaceSettings{0.8f, 0.0f, 1.0f}).normal;
        REQUIRE(normal.rgba.size() == 64 * 64 * 4);
        for (std::size_t i = 0; i < normal.rgba.size(); i += 4) {
            const float x = static_cast<float>(normal.rgba[i]) / 127.5f - 1.0f;
            const float y = static_cast<float>(normal.rgba[i + 1]) / 127.5f - 1.0f;
            const float z = static_cast<float>(normal.rgba[i + 2]) / 127.5f - 1.0f;
            REQUIRE(z > 0.0f);
            REQUIRE(std::sqrt(x * x + y * y + z * z) == doctest::Approx(1.0f).epsilon(0.02));
        }
    }
}

TEST_CASE("a material without relief is flat, and relief leaves its colour alone") {
    const auto flat =
        makeMaterialMaps(Material::Gravel, 64, 5, SurfaceSettings{0.9f, 0.0f, 0.0f});
    const auto rough =
        makeMaterialMaps(Material::Gravel, 64, 5, SurfaceSettings{0.9f, 0.0f, 2.0f});
    for (std::size_t i = 0; i < flat.normal.rgba.size(); i += 4) {
        REQUIRE(flat.normal.rgba[i] == 128);
        REQUIRE(flat.normal.rgba[i + 1] == 128);
        REQUIRE(flat.normal.rgba[i + 2] == 255);
    }
    CHECK(flat.normal.rgba != rough.normal.rgba);
    CHECK(flat.albedo.rgba == rough.albedo.rgba);
}

TEST_CASE("the surface map holds the roughness and metalness asked for") {
    const Image surface =
        makeMaterialMaps(Material::Concrete, 64, 5, SurfaceSettings{0.6f, 0.2f, 1.0f}).surface;
    float roughness = 0.0f;
    for (std::size_t i = 0; i < surface.rgba.size(); i += 4) {
        roughness += static_cast<float>(surface.rgba[i]) / 255.0f;
        REQUIRE(surface.rgba[i + 1] == 51);
    }
    CHECK(roughness / (64.0f * 64.0f) == doctest::Approx(0.6f).epsilon(0.05));
}

TEST_CASE("normal maps tile: the wrap edge is no rougher than the inside") {
    for (const auto material : {Material::Concrete, Material::Carpet}) {
        const Image normal =
            makeMaterialMaps(material, 256, 5, SurfaceSettings{0.8f, 0.0f, 1.0f}).normal;
        for (const bool columns : {true, false}) {
            const float inside = edgeDifference(normal, 100, 101, columns);
            CHECK(edgeDifference(normal, 255, 0, columns) < inside * 1.6f + 1.0f);
        }
    }
}

TEST_CASE("the surface map holds the clear coat asked for") {
    const Image surface = makeMaterialMaps(Material::Polished, 64, 5,
                                           SurfaceSettings{0.5f, 0.0f, 0.1f, 1.0f})
                              .surface;
    for (std::size_t i = 0; i < surface.rgba.size(); i += 4) {
        REQUIRE(surface.rgba[i + 2] == 255);
    }
}
