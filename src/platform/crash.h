#pragma once

#include <filesystem>
#include <memory>
#include <string>

namespace ns::platform {

struct CrashSettings {
    std::filesystem::path folder;  // where reports go; it must exist
    std::filesystem::path logFile; // its last lines are copied into the report; may be empty
    std::string version;           // of the program, named in the report
    bool showMessage = true;       // tells the player where the report is
};

// While one exists, a crash (a bad memory access, a stack overflow, abort, an exception nobody
// caught) leaves crash_<date>_<time>.txt and .dmp in the folder before the program ends. The
// text holds what happened, the calls that led there and the end of the log; the dump opens in
// Visual Studio. Nothing is sent anywhere.
//
// Windows gives its crash callbacks no way to carry a context, so the one handler in use is
// kept behind a pointer in crash.cpp. Only one may exist at a time.
//
// Not caught, because Windows ends the program without asking: heap corruption and overrun
// stack buffers (__fastfail).
class CrashHandler {
public:
    explicit CrashHandler(CrashSettings settings);
    ~CrashHandler();
    CrashHandler(const CrashHandler&) = delete;
    CrashHandler& operator=(const CrashHandler&) = delete;

    struct State;

private:
    std::unique_ptr<State> state_;
};

} // namespace ns::platform
