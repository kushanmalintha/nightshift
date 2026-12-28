#include "platform/crash.h"
#include "platform/files.h"

#include "temp_dir.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

using namespace ns::platform;

namespace {

struct Crash {
    int exitCode = 0;
    int reports = 0;
    std::string text;
    std::uintmax_t dumpBytes = 0;
};

// Runs the probe, which crashes in this way, and reads what it left.
Crash crash(const std::string& way) {
    const TempDir dir(("nightshift_test_crash_" + way).c_str());
    const std::string log = "[    0.001] [info] the last thing that went well\n";
    REQUIRE(writeBinaryFile(dir.path() / "probe.log",
                            {reinterpret_cast<const std::uint8_t*>(log.data()), log.size()}));
    // The outer quotes are for the command interpreter, which takes them off.
    const std::string command = "\"\"" NIGHTSHIFT_CRASH_PROBE "\" \"" + dir.path().string() +
                                "\" " + way + " 2>nul\"";
    Crash result;
    result.exitCode = std::system(command.c_str());
    for (const auto& entry : std::filesystem::directory_iterator(dir.path())) {
        const std::string name = entry.path().filename().string();
        if (!name.starts_with("crash_")) {
            continue;
        }
        if (entry.path().extension() == ".txt") {
            ++result.reports;
            result.text = readTextFile(entry.path()).value_or("");
        } else if (entry.path().extension() == ".dmp") {
            result.dumpBytes = entry.file_size();
        }
    }
    return result;
}

bool has(const Crash& crash, const char* part) {
    return crash.text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("a program that ends well leaves no crash report") {
    const Crash result = crash("none");

    CHECK(result.exitCode == 0);
    CHECK(result.reports == 0);
}

TEST_CASE("every kind of crash leaves a report that says what happened and where") {
    struct Way {
        const char* name;
        const char* reason;
    };
    constexpr Way ways[] = {{"memory", "bad memory access"},
                            {"thread", "bad memory access"},
                            {"stack", "stack overflow"},
                            {"abort", "abort"},
                            {"assert", "abort"},
                            {"throw", "nobody caught"},
                            {"terminate", "nobody caught: nobody catches this"},
                            {"purecall", "pure virtual"},
                            {"parameter", "bad value"}};
    for (const Way& way : ways) {
        CAPTURE(way.name);
        const Crash result = crash(way.name);
        CAPTURE(result.text);

        CHECK(result.exitCode != 0);
        CHECK(result.exitCode != 101); // it went on
        CHECK(result.reports == 1);
        CHECK(result.dumpBytes > 10000);
        CHECK(has(result, "NIGHTSHIFT 9.8.7"));
        CHECK(has(result, way.reason));
        CHECK(has(result, "the last thing that went well"));
        CHECK(has(result, "Calls, the latest first:"));
        CHECK(has(result, "nightshift_crash_probe.exe+0x"));
    }
}

TEST_CASE("a failed assertion stops the program and its report names the place") {
    const Crash result = crash("assert");
    CAPTURE(result.text);

    CHECK(result.exitCode == 3);
    CHECK(has(result, "assertFailed"));
    CHECK(has(result, "crash_probe.cpp:"));
}
