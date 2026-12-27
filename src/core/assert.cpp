#include "core/assert.h"

#include <cstdlib>
#include <format>
#include <iostream>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ns::core {

std::string formatAssertMessage(std::string_view expression, std::string_view message,
                                const std::source_location& location) {
    return std::format("Assertion failed: {} ({}) at {}:{} in {}", expression, message,
                       location.file_name(), location.line(), location.function_name());
}

void assertFailed(std::string_view expression, std::string_view message,
                  const std::source_location& location) {
    std::cerr << formatAssertMessage(expression, message, location) << std::endl;
    if (IsDebuggerPresent() != 0) {
        __debugbreak();
    }
    std::abort();
}

} // namespace ns::core
