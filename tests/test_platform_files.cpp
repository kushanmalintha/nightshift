#include "platform/files.h"

#include "temp_dir.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <vector>

using namespace ns::platform;

TEST_CASE("written bytes can be read back, creating directories") {
    const TempDir dir("nightshift_test_files");
    const std::vector<std::uint8_t> bytes{'h', 'i', '\n'};
    const auto file = dir.path() / "a" / "b.txt";

    REQUIRE(writeBinaryFile(file, bytes));
    CHECK(readTextFile(file) == "hi\n");
    CHECK_FALSE(readTextFile(dir.path() / "missing.txt").has_value());
}

TEST_CASE("project root is found from a folder inside it") {
    const TempDir dir("nightshift_test_root");
    std::filesystem::create_directories(dir.path() / "data");
    std::filesystem::create_directories(dir.path() / "shaders");
    std::filesystem::create_directories(dir.path() / "build" / "debug");

    const auto root = findProjectRoot(dir.path() / "build" / "debug");

    REQUIRE(root.has_value());
    CHECK(std::filesystem::equivalent(*root, dir.path()));
}

TEST_CASE("executable directory exists") {
    CHECK(std::filesystem::is_directory(executableDirectory()));
}
