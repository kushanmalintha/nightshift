// Crashes in the way it is told to, so that test_platform_crash.cpp can read the report.
//   nightshift_crash_probe <folder> <way>
#include "core/assert.h"
#include "platform/crash.h"

#include <crtdbg.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <source_location>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {

#pragma warning(push)
#pragma warning(disable : 4717) // recursive on all paths: that is the point
int overflow(int depth) {
    volatile char fill[4096] = {};
    fill[0] = static_cast<char>(depth);
    return overflow(depth + 1) + fill[0];
}
#pragma warning(pop)

void writeNowhere() {
    volatile int* nowhere = nullptr;
    *nowhere = 1;
}

struct Base {
    Base() { callIt(); }
    virtual ~Base() = default;
    void callIt() { it(); }
    virtual void it() = 0;
};
struct Derived : Base {
    void it() override {}
};

void fail() noexcept(false) {
    throw std::runtime_error("nobody catches this");
}

void failInNoexcept() noexcept {
#pragma warning(suppress : 4297)
    fail();
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        return 100;
    }
    // The debug runtime would ask in a window.
    _CrtSetReportMode(_CRT_ASSERT, 0);
    _CrtSetReportMode(_CRT_ERROR, 0);
    const std::filesystem::path folder = argv[1];
    const std::string_view way = argv[2];
    const ns::platform::CrashHandler handler({folder, folder / "probe.log", "9.8.7", false});
    if (way == "none") {
        return 0;
    }
    if (way == "memory") {
        writeNowhere();
    } else if (way == "thread") {
        std::thread(writeNowhere).join();
    } else if (way == "stack") {
        return overflow(0);
    } else if (way == "abort") {
        std::abort();
    } else if (way == "assert") {
        ns::core::assertFailed("1 == 2", "on purpose", std::source_location::current());
    } else if (way == "throw") {
        fail();
    } else if (way == "terminate") {
        failInNoexcept();
    } else if (way == "purecall") {
        const Derived derived;
    } else if (way == "parameter") {
        const char* none = nullptr;
#pragma warning(suppress : 6387)
        std::printf(none);
    }
    return 101; // it should not have come to this
}
