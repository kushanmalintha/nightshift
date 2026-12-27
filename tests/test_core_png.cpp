#include "core/png.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

namespace {

std::uint32_t bigEndian(const std::vector<std::uint8_t>& data, std::size_t at) {
    return (std::uint32_t{data[at]} << 24) | (std::uint32_t{data[at + 1]} << 16) |
           (std::uint32_t{data[at + 2]} << 8) | std::uint32_t{data[at + 3]};
}

} // namespace

TEST_CASE("crc32 matches the standard check value") {
    const std::string_view text = "123456789";
    const std::vector<std::uint8_t> bytes(text.begin(), text.end());
    CHECK(ns::core::crc32(bytes) == 0xCBF43926u);
}

TEST_CASE("png has the signature, header and pixel rows") {
    const std::vector<std::uint8_t> rgb{255, 0, 0, 0, 255, 0,   // row 0
                                        0, 0, 255, 9, 8, 7};    // row 1
    const auto png = ns::core::encodePng(2, 2, rgb);

    REQUIRE(png.size() > 57);
    CHECK(png[1] == 'P');
    CHECK(png[2] == 'N');
    CHECK(png[3] == 'G');
    CHECK(bigEndian(png, 8) == 13);
    CHECK(bigEndian(png, 16) == 2);
    CHECK(bigEndian(png, 20) == 2);

    // IDAT data starts at 41: zlib header (2), block header (5), then filtered rows.
    const std::vector<std::uint8_t> rows(png.begin() + 48, png.begin() + 62);
    CHECK(rows == std::vector<std::uint8_t>{0, 255, 0, 0, 0, 255, 0, 0, 0, 0, 255, 9, 8, 7});

    // The file ends with the fixed IEND chunk and its CRC.
    CHECK(bigEndian(png, png.size() - 4) == 0xAE426082u);
}

TEST_CASE("png rejects a size that does not match the pixels") {
    const std::vector<std::uint8_t> rgb(12, 0);
    CHECK(ns::core::encodePng(3, 2, rgb).empty());
    CHECK(ns::core::encodePng(0, 0, {}).empty());
}

TEST_CASE("png splits large images into several deflate blocks") {
    const std::vector<std::uint8_t> rgb(200 * 200 * 3, 5);
    const auto png = ns::core::encodePng(200, 200, rgb);

    const std::size_t raw = 200 * (200 * 3 + 1);
    const std::size_t blocks = (raw + 65534) / 65535;
    CHECK(bigEndian(png, 33) == 2 + blocks * 5 + raw + 4);
}
