#pragma once

#include <source_location>
#include <string>
#include <string_view>

namespace ns::core {

std::string formatAssertMessage(std::string_view expression, std::string_view message,
                                const std::source_location& location);

// Prints the failure to stderr, breaks into an attached debugger and aborts.
[[noreturn]] void assertFailed(std::string_view expression, std::string_view message,
                               const std::source_location& location);

} // namespace ns::core

// NS_ASSERT(condition, message) checks programmer errors in debug builds only.
// In release builds the condition is compiled but not evaluated.
#ifdef NDEBUG
#define NS_ASSERT(condition, message) \
    do {                              \
        (void)sizeof(!(condition));   \
        (void)sizeof(message);        \
    } while (false)
#else
#define NS_ASSERT(condition, message)                                                      \
    do {                                                                                   \
        if (!(condition)) {                                                                \
            ::ns::core::assertFailed(#condition, message, std::source_location::current()); \
        }                                                                                  \
    } while (false)
#endif
