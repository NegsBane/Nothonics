#include "Win32Common.h"

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Application.h>
#include <Nothonics/Platform/Debug.h>
#include <Nothonics/Platform/DynamicLibrary.h>
#include <Nothonics/Platform/Time.h>


namespace nt::platform {

// --- Time -------------------------------------------------------------------

// The monotonic clock lives in Core (Instant); these are thin views of it.
u64 ticks() { return static_cast<u64>(Instant::now().nanoseconds); }

u64 ticksPerSecond() { return 1000000000ull; }

f64 ticksToSeconds(u64 value) { return static_cast<f64>(value) * 1e-9; }

f64 secondsNow() { return ticksToSeconds(ticks()); }

void sleepSeconds(f64 seconds) {
    if (seconds <= 0.0) return;
    // Sleep() can take 15 ms longer; this kind of timer half a millisecond.
    if (const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS)) {
        LARGE_INTEGER due;
        due.QuadPart = -static_cast<LONGLONG>(seconds * 1e7);
        const bool set = SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) != FALSE;
        if (set) WaitForSingleObject(timer, INFINITE);
        CloseHandle(timer);
        if (set) return;
    }
    Sleep(static_cast<DWORD>(seconds * 1000.0));
}

// --- The end --------------------------------------------------------------------

namespace {
Atomic<bool> g_stop{false};

BOOL WINAPI stopHandler(DWORD event) {
    g_stop.store(true);
    // After these the process ends as soon as this returns. It ends sooner by itself.
    if (event == CTRL_CLOSE_EVENT || event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT) Sleep(20000);
    return TRUE;
}
} // namespace

bool stopRequested() {
    static const bool watching = SetConsoleCtrlHandler(&stopHandler, TRUE) != FALSE;
    NT_UNUSED(watching);
    return g_stop.load();
}

// --- Dynamic libraries --------------------------------------------------------

bool openLibrary(DynamicLibrary& library, const char* utf8Path) {
    wchar_t path[MAX_PATH];
    win32::utf8ToWide(utf8Path, path, MAX_PATH);
    library.handle = LoadLibraryW(path);
    return library.handle != nullptr;
}

void closeLibrary(DynamicLibrary& library) {
    if (library.handle) {
        FreeLibrary(static_cast<HMODULE>(library.handle));
        library.handle = nullptr;
    }
}

void* librarySymbol(const DynamicLibrary& library, const char* name) {
    FARPROC procedure = GetProcAddress(static_cast<HMODULE>(library.handle), name);
    return reinterpret_cast<void*>(reinterpret_cast<uptr>(procedure));
}

const void* moduleOf(const void* code) {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(code), &module);
    return module;
}

// --- Debugging ----------------------------------------------------------------

bool isDebuggerAttached() { return IsDebuggerPresent() != FALSE; }

void debugOutput(const char* utf8Text) {
    wchar_t text[2048];
    win32::utf8ToWide(utf8Text, text, 2048);
    OutputDebugStringW(text);
}

void showErrorMessageBox(const char* utf8Title, const char* utf8Message) {
    wchar_t title[256];
    wchar_t message[2048];
    win32::utf8ToWide(utf8Title, title, 256);
    win32::utf8ToWide(utf8Message, message, 2048);
    MessageBoxW(nullptr, message, title, MB_OK | MB_ICONERROR);
}

// --- Process setup ------------------------------------------------------------

namespace {

void debuggerLogSink(LogLevel level, const char* channel, const char* message, void*) {
    if (!isDebuggerAttached()) {
        return;
    }
    char line[2304];
    formatString(line, sizeof(line), "[%s] [%s] %s\n", logLevelName(level), channel, message);
    debugOutput(line);
}

AssertAction assertHandler(const char*, const char*, const char*, int) {
    return isDebuggerAttached() ? AssertAction::Break : AssertAction::Abort;
}

} // namespace

void initializePlatform() {
    static bool initialized = false;
    if (initialized) {
        return;
    }
    initialized = true;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetConsoleOutputCP(CP_UTF8);
    addLogSink(&debuggerLogSink, nullptr);
    setAssertHandler(&assertHandler);
}

} // namespace nt::platform
