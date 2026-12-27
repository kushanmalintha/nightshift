#include "core/log.h"

#include <ostream>
#include <string>
#include <system_error>

namespace ns::core {

std::string_view toString(LogLevel level) {
    switch (level) {
    case LogLevel::Trace: return "trace";
    case LogLevel::Debug: return "debug";
    case LogLevel::Info: return "info";
    case LogLevel::Warn: return "warn";
    case LogLevel::Error: return "error";
    }
    return "unknown";
}

Logger::Logger(std::ostream* console, LogLevel minLevel)
    : console_(console), minLevel_(minLevel), start_(std::chrono::steady_clock::now()) {}

bool Logger::openFile(const std::filesystem::path& path) {
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }
    file_.close();
    file_.clear();
    file_.open(path, std::ios::out | std::ios::trunc);
    return file_.is_open();
}

void Logger::log(LogLevel level, std::string_view message) {
    if (level < minLevel_) {
        return;
    }

    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start_;
    const std::string line =
        std::format("[{:9.3f}] [{}] {}\n", elapsed.count(), toString(level), message);

    // Flush every line so the log is complete if the game crashes.
    if (console_ != nullptr) {
        *console_ << line << std::flush;
    }
    if (file_.is_open()) {
        file_ << line << std::flush;
    }
}

} // namespace ns::core
