#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace ns::platform {

std::optional<std::string> readTextFile(const std::filesystem::path& path);

// Creates missing parent directories.
[[nodiscard]] bool writeBinaryFile(const std::filesystem::path& path,
                                   std::span<const std::uint8_t> bytes);

// Writes the text beside the file first and then puts it in its place, so that a crash
// cannot leave half a file.
[[nodiscard]] bool replaceTextFile(const std::filesystem::path& path, std::string_view text);

std::filesystem::path executableDirectory();

// Where this user's saves go: %LOCALAPPDATA%\nightshift. Nothing if Windows names none.
std::optional<std::filesystem::path> userDataDirectory();

// The first folder, from start upwards, that holds both data/ and shaders/.
std::optional<std::filesystem::path> findProjectRoot(const std::filesystem::path& start);

} // namespace ns::platform
