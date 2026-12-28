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

// The first of the two that files can be written to, created if it is missing. Nothing if
// neither can: the game may have been unpacked where it may not write.
std::optional<std::filesystem::path>
writableDirectory(const std::filesystem::path& preferred,
                  const std::optional<std::filesystem::path>& fallback);

// The first folder, from start upwards, that holds both data/ and shaders/.
std::optional<std::filesystem::path> findProjectRoot(const std::filesystem::path& start);

// Where the game's own files are. A player's copy has them beside the program and uses those
// wherever it is started from. A developer's build finds them from the current folder upwards, so
// that it can be run on a copy of the data, or else from the program upwards.
std::optional<std::filesystem::path> findGameRoot(const std::filesystem::path& programFolder,
                                                  const std::filesystem::path& currentFolder);

} // namespace ns::platform
