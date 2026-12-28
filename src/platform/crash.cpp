#include "platform/crash.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <exception>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// After windows.h, which it needs.
#include <dbghelp.h>

namespace ns::platform {

// A crash is written by a thread that was started beforehand and waits for one: the thread that
// crashed may have no stack left. Until the calls are looked up, writing takes no memory from the
// heap, which may be broken or locked.
struct CrashHandler::State {
    CrashSettings settings;
    std::string logTail; // room for the end of the log, taken beforehand
    HANDLE requested = nullptr;
    HANDLE written = nullptr;
    HANDLE told = nullptr;
    std::atomic<bool> closing = false;
    std::atomic<bool> crashed = false;
    // Of the crash, set before requested is signalled.
    EXCEPTION_POINTERS* exception = nullptr;
    const char* reason = nullptr;
    DWORD threadId = 0;
    HANDLE threadHandle = nullptr;

    LPTOP_LEVEL_EXCEPTION_FILTER previousFilter = nullptr;
    std::terminate_handler previousTerminate = nullptr;
    _invalid_parameter_handler previousInvalidParameter = nullptr;
    _purecall_handler previousPurecall = nullptr;
    void (*previousAbort)(int) = SIG_DFL;

    std::thread writer; // last, so that everything it uses is there
};

namespace {

std::atomic<CrashHandler::State*> active = nullptr;

constexpr DWORD writeMilliseconds = 20000; // then the program ends without the report
constexpr std::size_t logTailBytes = 6000;
constexpr int mostFrames = 64;
constexpr DWORD abortCode = 0xE0000001; // ours: the program ended itself

class ReportFile {
public:
    explicit ReportFile(const wchar_t* path)
        : file_(CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr)) {}
    ~ReportFile() {
        if (good()) {
            CloseHandle(file_);
        }
    }
    ReportFile(const ReportFile&) = delete;
    ReportFile& operator=(const ReportFile&) = delete;

    bool good() const { return file_ != INVALID_HANDLE_VALUE; }
    HANDLE handle() const { return file_; }

    void write(const char* text, std::size_t length) {
        DWORD done = 0;
        WriteFile(file_, text, static_cast<DWORD>(length), &done, nullptr);
    }

    template <class... Args> void print(const char* format, Args... args) {
        std::array<char, 1200> line{};
        const int length = std::snprintf(line.data(), line.size(), format, args...);
        if (length > 0) {
            write(line.data(), std::min(static_cast<std::size_t>(length), line.size() - 1));
        }
    }

private:
    HANDLE file_;
};

const char* nameOf(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "bad memory access";
    case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "division by zero";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
    case EXCEPTION_IN_PAGE_ERROR: return "a file or disk could not be read";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned memory access";
    case 0xE06D7363: return "a C++ exception nobody caught";
    default: return "unknown";
    }
}

// "nightshift.exe+0x1a2b", which with the program's .pdb leads to the line.
void printAddress(ReportFile& file, DWORD64 address) {
    HMODULE module = nullptr;
    std::array<char, MAX_PATH> path{};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(address), &module) == 0 ||
        GetModuleFileNameA(module, path.data(), static_cast<DWORD>(path.size())) == 0) {
        file.print("0x%016llx", address);
        return;
    }
    const char* slash = std::strrchr(path.data(), '\\');
    file.print("%s+0x%llx", slash != nullptr ? slash + 1 : path.data(),
               address - reinterpret_cast<DWORD64>(module));
}

// The function and line, if the program's symbols are there.
void printSymbol(ReportFile& file, HANDLE process, DWORD64 address) {
    alignas(SYMBOL_INFO) std::array<char, sizeof(SYMBOL_INFO) + 512> buffer{};
    auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer.data());
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = 512;
    DWORD64 offset = 0;
    IMAGEHLP_MODULE64 module{};
    module.SizeOfStruct = sizeof(module);
    // Without a .pdb the nearest exported name would be given, which only misleads.
    if (SymFromAddr(process, address, &offset, symbol) == 0 ||
        SymGetModuleInfo64(process, address, &module) == 0 || module.SymType != SymPdb) {
        return;
    }
    file.print("  %s", symbol->Name);
    IMAGEHLP_LINE64 line{};
    line.SizeOfStruct = sizeof(line);
    DWORD column = 0;
    if (SymGetLineFromAddr64(process, address, &column, &line) != 0) {
        file.print("  %s:%lu", line.FileName, line.LineNumber);
    }
}

void printCalls(ReportFile& file, HANDLE thread, const CONTEXT& at) {
    const HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES |
                  SYMOPT_FAIL_CRITICAL_ERRORS);
    SymInitialize(process, nullptr, TRUE);
    CONTEXT context = at; // walking changes it
    STACKFRAME64 frame{};
    frame.AddrPC = {context.Rip, 0, AddrModeFlat};
    frame.AddrFrame = {context.Rbp, 0, AddrModeFlat};
    frame.AddrStack = {context.Rsp, 0, AddrModeFlat};
    for (int i = 0; i < mostFrames; ++i) {
        if (StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr,
                        SymFunctionTableAccess64, SymGetModuleBase64, nullptr) == 0 ||
            frame.AddrPC.Offset == 0) {
            break;
        }
        // All but the first are where a call returns to, one past the call itself.
        const DWORD64 address = i == 0 ? frame.AddrPC.Offset : frame.AddrPC.Offset - 1;
        file.print("  %2d  ", i);
        printAddress(file, address);
        printSymbol(file, process, address);
        file.print("\r\n");
    }
}

void printLogTail(ReportFile& file, CrashHandler::State& state) {
    const HANDLE log =
        CreateFileW(state.settings.logFile.c_str(), GENERIC_READ,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (log == INVALID_HANDLE_VALUE) {
        return;
    }
    LARGE_INTEGER size{};
    GetFileSizeEx(log, &size);
    LARGE_INTEGER from{};
    from.QuadPart = std::max<LONGLONG>(0, size.QuadPart - static_cast<LONGLONG>(logTailBytes));
    SetFilePointerEx(log, from, nullptr, FILE_BEGIN);
    DWORD read = 0;
    ReadFile(log, state.logTail.data(), static_cast<DWORD>(logTailBytes), &read, nullptr);
    CloseHandle(log);
    file.print("\r\nEnd of the log:\r\n");
    file.write(state.logTail.data(), read);
}

void writeReport(CrashHandler::State& state, const wchar_t* textPath, const wchar_t* dumpPath,
                 const SYSTEMTIME& time) {
    const EXCEPTION_RECORD& record = *state.exception->ExceptionRecord;
    ReportFile file(textPath);
    if (file.good()) {
        file.print("NIGHTSHIFT %s stopped at %04d-%02d-%02d %02d:%02d:%02d\r\n",
                   state.settings.version.c_str(), time.wYear, time.wMonth, time.wDay, time.wHour,
                   time.wMinute, time.wSecond);
        if (state.reason != nullptr) {
            file.print("Reason: %s\r\n", state.reason);
        } else {
            file.print("Reason: %s (0x%08lx)\r\n", nameOf(record.ExceptionCode),
                       record.ExceptionCode);
        }
        if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2) {
            file.print("It tried to %s 0x%016llx\r\n",
                       record.ExceptionInformation[0] == 0   ? "read"
                       : record.ExceptionInformation[0] == 1 ? "write"
                                                             : "run",
                       static_cast<unsigned long long>(record.ExceptionInformation[1]));
        }
        file.print("At: ");
        printAddress(file, state.exception->ContextRecord->Rip);
        file.print("\r\n");
        printLogTail(file, state);
    }

    // The rest leans on dbghelp, which could fail in a broken program, so it comes last.
    const HANDLE dump = CreateFileW(dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    if (dump != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION information{state.threadId, state.exception, FALSE};
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump,
                          static_cast<MINIDUMP_TYPE>(MiniDumpNormal | MiniDumpWithThreadInfo |
                                                     MiniDumpWithUnloadedModules),
                          &information, nullptr, nullptr);
        CloseHandle(dump);
    }
    if (file.good()) {
        file.print("\r\nCalls, the latest first:\r\n");
        printCalls(file, state.threadHandle, *state.exception->ContextRecord);
    }
}

void writerLoop(CrashHandler::State& state) {
    WaitForSingleObject(state.requested, INFINITE);
    if (state.closing) {
        return;
    }
    SYSTEMTIME time{};
    GetLocalTime(&time);
    static_assert(sizeof(wchar_t) == 2);
    std::array<wchar_t, 1024> text{};
    std::array<wchar_t, 1024> dump{};
    const auto name = [&](std::array<wchar_t, 1024>& to, const wchar_t* extension) {
        std::swprintf(to.data(), to.size(), L"%ls\\crash_%04d%02d%02d_%02d%02d%02d.%ls",
                      state.settings.folder.c_str(), time.wYear, time.wMonth, time.wDay,
                      time.wHour, time.wMinute, time.wSecond, extension);
    };
    name(text, L"txt");
    name(dump, L"dmp");
    writeReport(state, text.data(), dump.data(), time);
    SetEvent(state.written);

    if (state.settings.showMessage) {
        ClipCursor(nullptr); // the game may have been holding the mouse
        std::array<wchar_t, 1400> message{};
        std::swprintf(message.data(), message.size(),
                      L"NIGHTSHIFT has stopped because of an error.\n\nA report was saved to:\n"
                      L"%ls\n\nNothing has been sent. To report the problem, pass this file on.",
                      text.data());
        MessageBoxW(nullptr, message.data(), L"NIGHTSHIFT",
                    MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
    }
    SetEvent(state.told);
}

// Has the report written, and waits for it. Returns once the program may end.
void report(EXCEPTION_POINTERS* exception, const char* reason) {
    CrashHandler::State* state = active.load();
    if (state == nullptr || GetCurrentThreadId() == GetThreadId(state->writer.native_handle())) {
        return; // the writer itself failed: nothing more can be done
    }
    if (state->crashed.exchange(true)) {
        Sleep(INFINITE); // another thread was first, and ends the program
    }
    state->exception = exception;
    state->reason = reason;
    state->threadId = GetCurrentThreadId();
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                    &state->threadHandle, 0, FALSE, DUPLICATE_SAME_ACCESS);
    SetEvent(state->requested);
    if (WaitForSingleObject(state->written, writeMilliseconds) == WAIT_OBJECT_0) {
        WaitForSingleObject(state->told, INFINITE);
    }
}

LONG WINAPI onException(EXCEPTION_POINTERS* exception) {
    report(exception, nullptr);
    TerminateProcess(GetCurrentProcess(), exception->ExceptionRecord->ExceptionCode);
    return EXCEPTION_EXECUTE_HANDLER;
}

// For the ways a program ends itself, which come without an exception.
[[noreturn]] void stop(const char* reason) {
    CONTEXT context{};
    RtlCaptureContext(&context);
    EXCEPTION_RECORD record{};
    record.ExceptionCode = abortCode;
    record.ExceptionAddress = reinterpret_cast<void*>(context.Rip);
    EXCEPTION_POINTERS pointers{&record, &context};
    report(&pointers, reason);
    TerminateProcess(GetCurrentProcess(), 3); // what abort would give
    std::_Exit(3);
}

void onAbort(int) {
    stop("the program ended itself (abort)");
}

void onTerminate() {
    if (const std::exception_ptr exception = std::current_exception()) {
        try {
            std::rethrow_exception(exception);
        } catch (const std::exception& e) {
            std::array<char, 600> reason{};
            std::snprintf(reason.data(), reason.size(), "an exception nobody caught: %s",
                          e.what());
            stop(reason.data());
        } catch (...) {
        }
    }
    stop("an exception nobody caught");
}

void onInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, std::uintptr_t) {
    stop("a library function was given a bad value");
}

void onPurecall() {
    stop("a pure virtual function was called");
}

HANDLE makeEvent() {
    const HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (event == nullptr) {
        throw std::runtime_error("Could not set up crash reports");
    }
    return event;
}

} // namespace

CrashHandler::CrashHandler(CrashSettings settings) : state_(std::make_unique<State>()) {
    state_->settings = std::move(settings);
    state_->logTail.resize(logTailBytes);
    state_->requested = makeEvent();
    state_->written = makeEvent();
    state_->told = makeEvent();
    state_->writer = std::thread([state = state_.get()] { writerLoop(*state); });
    active = state_.get();

    // Room for the callback itself to run in after a stack overflow, on this thread.
    ULONG guarantee = 32 * 1024;
    SetThreadStackGuarantee(&guarantee);
    // No "abort has been called" window, and no report to Microsoft in place of ours.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    state_->previousFilter = SetUnhandledExceptionFilter(&onException);
    state_->previousTerminate = std::set_terminate(&onTerminate);
    state_->previousInvalidParameter = _set_invalid_parameter_handler(&onInvalidParameter);
    state_->previousPurecall = _set_purecall_handler(&onPurecall);
    state_->previousAbort = std::signal(SIGABRT, &onAbort);
}

CrashHandler::~CrashHandler() {
    std::signal(SIGABRT, state_->previousAbort);
    _set_purecall_handler(state_->previousPurecall);
    _set_invalid_parameter_handler(state_->previousInvalidParameter);
    std::set_terminate(state_->previousTerminate);
    SetUnhandledExceptionFilter(state_->previousFilter);
    active = nullptr;
    state_->closing = true;
    SetEvent(state_->requested);
    state_->writer.join();
    for (const HANDLE event : {state_->requested, state_->written, state_->told}) {
        CloseHandle(event);
    }
}

} // namespace ns::platform
