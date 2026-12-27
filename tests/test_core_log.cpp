#include "core/log.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

using ns::core::Logger;
using ns::core::LogLevel;

namespace {

// A fresh directory under the system temp folder, removed when the test ends.
class TempDir {
public:
    explicit TempDir(const char* name) : path_(std::filesystem::temp_directory_path() / name) {
        std::filesystem::remove_all(path_);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};

std::string readAll(const std::filesystem::path& path) {
    std::ifstream in(path);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool contains(const std::string& text, const char* part) {
    return text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("logger writes the level and formatted message to the console stream") {
    std::ostringstream console;
    Logger log(&console);

    log.info("guard {} is {}", 3, "calm");

    CHECK(contains(console.str(), "[info] guard 3 is calm\n"));
}

TEST_CASE("logger drops messages below the minimum level") {
    std::ostringstream console;
    Logger log(&console, LogLevel::Warn);

    log.info("quiet");
    log.log(LogLevel::Debug, "quiet");
    log.warn("loud");
    log.error("louder");

    CHECK_FALSE(contains(console.str(), "quiet"));
    CHECK(contains(console.str(), "[warn] loud"));
    CHECK(contains(console.str(), "[error] louder"));

    log.setMinLevel(LogLevel::Trace);
    log.trace("now visible");
    CHECK(contains(console.str(), "[trace] now visible"));
}

TEST_CASE("logger writes to a file and creates its directory") {
    const TempDir dir("nightshift_test_log_file");
    const auto file = dir.path() / "logs" / "nightshift.log";
    std::ostringstream console;

    {
        Logger log(&console);
        REQUIRE(log.openFile(file));
        log.info("to both");
    }

    CHECK(contains(readAll(file), "[info] to both"));
    CHECK(contains(console.str(), "[info] to both"));
}

TEST_CASE("logger works without a console stream") {
    const TempDir dir("nightshift_test_log_no_console");
    const auto file = dir.path() / "only.log";

    {
        Logger log(nullptr);
        REQUIRE(log.openFile(file));
        log.error("file only");
    }

    CHECK(contains(readAll(file), "[error] file only"));
}

TEST_CASE("opening a log file that is a directory fails") {
    const TempDir dir("nightshift_test_log_bad_path");
    std::filesystem::create_directories(dir.path());
    Logger log(nullptr);

    CHECK_FALSE(log.openFile(dir.path()));
}
