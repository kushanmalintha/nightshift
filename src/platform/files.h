#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>

namespace ns::platform {

std::optional<std::string> readTextFile(const std::filesystem::path& path);

// Creates missing parent directories.
[[nodiscard]] bool writeBinaryFile(const std::filesystem::path& path,
                                   std::span<const std::uint8_t> bytes);

std::filesystem::path executableDirectory();

// The first folder, from start upwards, that holds both data/ and shaders/.
std::optional<std::filesystem::path> findProjectRoot(const std::filesystem::path& start);

} // namespace ns::platform
