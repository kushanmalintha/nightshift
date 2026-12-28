#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

namespace ns::platform {

// Keys and mouse buttons, by where they are on a US keyboard. None is no key at all.
enum class Key {
    None,
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Escape, Enter, Space, Tab, Backspace, Insert, Delete, Home, End, PageUp, PageDown, CapsLock,
    LeftShift, RightShift, LeftControl, RightControl, LeftAlt, RightAlt,
    Up, Down, Left, Right,
    Minus, Equals, LeftBracket, RightBracket, Backslash, Semicolon, Apostrophe, Grave, Comma,
    Period, Slash,
    Keypad0, Keypad1, Keypad2, Keypad3, Keypad4, Keypad5, Keypad6, Keypad7, Keypad8, Keypad9,
    MouseLeft, MouseRight, MouseMiddle, Mouse4, Mouse5,
    Count
};

inline constexpr std::size_t keyCount = static_cast<std::size_t>(Key::Count);

// What the key is called on screen and in settings files, such as "L CTRL". Empty for None.
std::string_view keyName(Key key);

// The key of that name, or nothing if there is none. The empty name is None.
std::optional<Key> keyFromName(std::string_view name);

inline bool isMouseButton(Key key) {
    return key >= Key::MouseLeft && key <= Key::Mouse5;
}

// Whether an action may be put on the key. Esc, the function keys, Backspace and Delete are
// kept for the menus and the debug views.
bool bindable(Key key);

} // namespace ns::platform
