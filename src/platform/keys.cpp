#include "platform/keys.h"

#include <array>

namespace ns::platform {
namespace {

// In the order of Key. The names use only what the game's font can draw.
constexpr std::array<std::string_view, keyCount> names{
    "",
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S",
    "T", "U", "V", "W", "X", "Y", "Z",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
    "ESC", "ENTER", "SPACE", "TAB", "BACKSPACE", "INSERT", "DELETE", "HOME", "END", "PAGE UP",
    "PAGE DOWN", "CAPS LOCK",
    "L SHIFT", "R SHIFT", "L CTRL", "R CTRL", "L ALT", "R ALT",
    "UP", "DOWN", "LEFT", "RIGHT",
    "MINUS", "EQUALS", "L BRACKET", "R BRACKET", "BACKSLASH", "SEMICOLON", "QUOTE", "BACKQUOTE",
    "COMMA", "PERIOD", "SLASH",
    "PAD 0", "PAD 1", "PAD 2", "PAD 3", "PAD 4", "PAD 5", "PAD 6", "PAD 7", "PAD 8", "PAD 9",
    "LMB", "RMB", "MMB", "MOUSE 4", "MOUSE 5"};

} // namespace

std::string_view keyName(Key key) {
    const auto index = static_cast<std::size_t>(key);
    return index < keyCount ? names[index] : std::string_view{};
}

std::optional<Key> keyFromName(std::string_view name) {
    for (std::size_t i = 0; i < keyCount; ++i) {
        if (names[i] == name) {
            return static_cast<Key>(i);
        }
    }
    return std::nullopt;
}

bool bindable(Key key) {
    const bool kept = key == Key::Escape || key == Key::Backspace || key == Key::Delete ||
                      (key >= Key::F1 && key <= Key::F12);
    return key != Key::None && key < Key::Count && !kept;
}

} // namespace ns::platform
