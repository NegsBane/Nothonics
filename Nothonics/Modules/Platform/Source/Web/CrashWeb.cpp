// The Web: the loader catches traps and prints the browser's stack trace (named frames come from
// the module's name section); installCrashHandler adds the onCrash callback.

#include "WebImports.h"

#include <Nothonics/Platform/Crash.h>

extern "C" {
NT_WEB_IMPORT(stackTrace) nt::usize ntJsStackTrace(char* buffer, nt::usize capacity);
}

namespace nt::platform {
namespace {
CrashHandlerDesc g_desc;
bool g_installed = false;
} // namespace

u32 captureStackTrace(void**, u32, u32) { return 0; } // WebAssembly cannot read its own stack
bool symbolizeAddress(void*, String& out) {
    out.clear();
    return false;
}

void currentStackTrace(String& out, u32) {
    char buffer[4096];
    const usize length = ntJsStackTrace(buffer, sizeof(buffer));
    out.clear();
    out.append(StringView(buffer, length < sizeof(buffer) ? length : sizeof(buffer) - 1));
}

void installCrashHandler(const CrashHandlerDesc& desc) {
    g_desc = desc;
    g_installed = true;
}

} // namespace nt::platform

extern "C" {
// Called by the loader after it has reported a crash (the module trapped; its memory is intact).
__attribute__((export_name("nt_crash_hook"))) void nt_crash_hook(const char* report) {
    if (nt::platform::g_installed && nt::platform::g_desc.onCrash) {
        nt::platform::g_desc.onCrash(report, nt::platform::g_desc.user);
    }
}
}
