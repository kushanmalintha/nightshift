#include "platform/system.h"

#include <cstdio>
#include <iostream>
#include <string>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ns::platform {
namespace {

std::wstring widen(std::string_view text) {
    const int from = static_cast<int>(text.size());
    std::wstring wide(
        static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), from, nullptr, 0)),
        L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), from, wide.data(), static_cast<int>(wide.size()));
    return wide;
}

} // namespace

void showError(std::string_view title, std::string_view text) {
    ClipCursor(nullptr); // the game may have been holding the mouse
    MessageBoxW(nullptr, widen(text).c_str(), widen(title).c_str(),
                MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
}

void attachConsole() {
    // Output that already goes somewhere, to a file or a pipe, stays as it is.
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if ((out != nullptr && out != INVALID_HANDLE_VALUE) ||
        AttachConsole(ATTACH_PARENT_PROCESS) == 0) {
        return;
    }
    std::FILE* stream = nullptr;
    if (freopen_s(&stream, "CONOUT$", "w", stdout) == 0) {
        std::cout.clear();
    }
    if (freopen_s(&stream, "CONOUT$", "w", stderr) == 0) {
        std::cerr.clear();
    }
}

} // namespace ns::platform
