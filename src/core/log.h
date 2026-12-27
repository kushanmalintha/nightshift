#pragma once

#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <iosfwd>
#include <string_view>
#include <utility>

namespace ns::core {

enum class LogLevel { Trace, Debug, Info, Warn, Error };

std::string_view toString(LogLevel level);

// Writes each message to a console stream and, once openFile succeeds, to a file.
// There is no global logger: the owner passes a reference to the systems that log.
class Logger {
public:
    // Pass nullptr to disable console output. The stream must outlive the logger.
    explicit Logger(std::ostream* console, LogLevel minLevel = LogLevel::Info);

    // Creates missing parent directories and replaces any existing file.
    [[nodiscard]] bool openFile(const std::filesystem::path& path);

    void setMinLevel(LogLevel level) { minLevel_ = level; }

    void log(LogLevel level, std::string_view message);

    template <class... Args>
    void trace(std::format_string<Args...> fmt, Args&&... args) {
        logFormatted(LogLevel::Trace, fmt, std::forward<Args>(args)...);
    }

    template <class... Args>
    void debug(std::format_string<Args...> fmt, Args&&... args) {
        logFormatted(LogLevel::Debug, fmt, std::forward<Args>(args)...);
    }

    template <class... Args>
    void info(std::format_string<Args...> fmt, Args&&... args) {
        logFormatted(LogLevel::Info, fmt, std::forward<Args>(args)...);
    }

    template <class... Args>
    void warn(std::format_string<Args...> fmt, Args&&... args) {
        logFormatted(LogLevel::Warn, fmt, std::forward<Args>(args)...);
    }

    template <class... Args>
    void error(std::format_string<Args...> fmt, Args&&... args) {
        logFormatted(LogLevel::Error, fmt, std::forward<Args>(args)...);
    }

private:
    template <class... Args>
    void logFormatted(LogLevel level, std::format_string<Args...> fmt, Args&&... args) {
        if (level >= minLevel_) {
            log(level, std::format(fmt, std::forward<Args>(args)...));
        }
    }

    std::ostream* console_;
    std::ofstream file_;
    LogLevel minLevel_;
    std::chrono::steady_clock::time_point start_;
};

} // namespace ns::core
