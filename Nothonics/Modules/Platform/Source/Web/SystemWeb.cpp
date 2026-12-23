#include "WebImports.h"

#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Application.h>
#include <Nothonics/Platform/Debug.h>
#include <Nothonics/Platform/DynamicLibrary.h>
#include <Nothonics/Platform/Time.h>

extern "C" {
NT_WEB_IMPORT(debugOutput) void ntJsDebugOutput(const char* text, nt::usize length);
NT_WEB_IMPORT(alert) void ntJsAlert(const char* title, nt::usize titleLength, const char* message, nt::usize messageLength);
}

namespace nt::platform {

// --- Time ------------------------------------------------------------------------------------

u64 ticks() { return static_cast<u64>(Instant::now().nanoseconds); }
u64 ticksPerSecond() { return 1000000000ull; }
f64 ticksToSeconds(u64 value) { return static_cast<f64>(value) * 1e-9; }
f64 secondsNow() { return ticksToSeconds(ticks()); }
// The browser's main thread cannot block; frames are paced by requestAnimationFrame instead.
void sleepSeconds(f64) {}
bool stopRequested() { return false; }

// --- Dynamic libraries: a WebAssembly module cannot load native code -----------------------

bool openLibrary(DynamicLibrary& library, const char*) {
    library.handle = nullptr;
    return false;
}
void closeLibrary(DynamicLibrary& library) { library.handle = nullptr; }
void* librarySymbol(const DynamicLibrary&, const char*) { return nullptr; }
const void* moduleOf(const void*) { return nullptr; } // there is only one

// --- Debugging -------------------------------------------------------------------------------

// The developer tools may be open, but the page cannot tell.
bool isDebuggerAttached() { return false; }

void debugOutput(const char* utf8Text) { ntJsDebugOutput(utf8Text, StringView(utf8Text).size()); }

void showErrorMessageBox(const char* utf8Title, const char* utf8Message) {
    ntJsAlert(utf8Title, StringView(utf8Title).size(), utf8Message, StringView(utf8Message).size());
}

// --- Process setup ---------------------------------------------------------------------------

void initializePlatform() {} // the loader sets everything up before main()

} // namespace nt::platform
