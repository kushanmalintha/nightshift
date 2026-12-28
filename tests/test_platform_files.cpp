#include "platform/files.h"

#include "temp_dir.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <optional>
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

TEST_CASE("files go to the first folder that can be written to") {
    const TempDir dir("nightshift_test_writable");
    const auto good = dir.path() / "good" / "logs";
    const auto other = dir.path() / "other";
    // A file where the folder should be: nothing can be written below it.
    const auto blocked = dir.path() / "blocked";
    REQUIRE(writeBinaryFile(blocked, {}));

    CHECK(writableDirectory(good, other) == good);
    CHECK(std::filesystem::is_directory(good));
    CHECK(std::filesystem::is_empty(good)); // the trial leaves nothing behind
    CHECK_FALSE(std::filesystem::exists(other));

    CHECK(writableDirectory(blocked / "logs", other) == other);
    CHECK_FALSE(writableDirectory(blocked / "logs", std::nullopt).has_value());
    CHECK_FALSE(writableDirectory(blocked / "logs", blocked).has_value());
}

TEST_CASE("a player's copy uses its own files, a developer's build those it is started among") {
    const TempDir dir("nightshift_test_game_root");
    const auto make = [&dir](const char* name) {
        std::filesystem::create_directories(dir.path() / name / "data");
        std::filesystem::create_directories(dir.path() / name / "shaders");
        return dir.path() / name;
    };
    const auto game = make("game");
    const auto other = make("other");
    const auto build = game / "build" / "Release";
    const auto elsewhere = dir.path() / "elsewhere";
    std::filesystem::create_directories(build);
    std::filesystem::create_directories(elsewhere);

    CHECK(findGameRoot(game, other) == game);
    CHECK(findGameRoot(build, other) == other);
    CHECK(findGameRoot(build, elsewhere) == game);
    CHECK_FALSE(findGameRoot(elsewhere, elsewhere).has_value());
}
