#include "platform/files.h"

#include <array>
#include <fstream>
#include <iterator>
#include <system_error>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ns::platform {

std::optional<std::string> readTextFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool writeBinaryFile(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    out.flush();
    return out.good();
}

bool replaceTextFile(const std::filesystem::path& path, std::string_view text) {
    std::filesystem::path fresh = path;
    fresh += ".new";
    if (!writeBinaryFile(fresh,
                         {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()})) {
        return false;
    }
    std::error_code ec;
    std::filesystem::rename(fresh, path, ec);
    return !ec;
}

std::filesystem::path executableDirectory() {
    std::array<wchar_t, 32768> buffer{};
    const DWORD length =
        GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    return std::filesystem::path(buffer.data(), buffer.data() + length).parent_path();
}

std::optional<std::filesystem::path> userDataDirectory() {
    std::array<wchar_t, 32768> buffer{};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer.data(),
                                                 static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) {
        return std::nullopt;
    }
    return std::filesystem::path(buffer.data(), buffer.data() + length) / "nightshift";
}

std::optional<std::filesystem::path>
writableDirectory(const std::filesystem::path& preferred,
                  const std::optional<std::filesystem::path>& fallback) {
    // Trying is the only sure way: permissions, read-only disks and virus guards all count.
    const auto writable = [](const std::filesystem::path& folder) {
        const std::filesystem::path trial = folder / "write_test.tmp";
        const bool written = writeBinaryFile(trial, {});
        std::error_code ec;
        std::filesystem::remove(trial, ec);
        return written;
    };
    if (writable(preferred)) {
        return preferred;
    }
    if (fallback && writable(*fallback)) {
        return fallback;
    }
    return std::nullopt;
}

namespace {

bool holdsGame(const std::filesystem::path& folder) {
    std::error_code ec;
    return std::filesystem::is_directory(folder / "data", ec) &&
           std::filesystem::is_directory(folder / "shaders", ec);
}

} // namespace

std::optional<std::filesystem::path> findProjectRoot(const std::filesystem::path& start) {
    std::error_code ec;
    std::filesystem::path current = std::filesystem::absolute(start, ec);
    while (!ec && !current.empty()) {
        if (holdsGame(current)) {
            return current;
        }
        if (current == current.parent_path()) {
            break;
        }
        current = current.parent_path();
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> findGameRoot(const std::filesystem::path& programFolder,
                                                  const std::filesystem::path& currentFolder) {
    if (holdsGame(programFolder)) {
        return programFolder;
    }
    if (auto root = findProjectRoot(currentFolder)) {
        return root;
    }
    return findProjectRoot(programFolder);
}

} // namespace ns::platform
