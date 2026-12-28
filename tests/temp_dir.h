#pragma once

#include <process.h>

#include <filesystem>
#include <string>
#include <system_error>

// A fresh directory under the system temp folder, removed when the test ends. Each process has its
// own, so that tests can run side by side.
class TempDir {
public:
    explicit TempDir(const char* name) : path_(std::filesystem::temp_directory_path() /
                (std::string(name) + "_" + std::to_string(_getpid()))) {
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
