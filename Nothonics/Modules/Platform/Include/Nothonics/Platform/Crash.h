#pragma once

#include <Nothonics/Core/String.h>

// Stack traces and crash reporting.
//
// installCrashHandler catches crashes (access violations, illegal instructions, failed asserts
// that abort, stack overflows) and writes a report with a symbolized stack trace and, on Windows,
// a minidump for the debugger. The Web: the loader reports traps with the browser's stack trace
// (function names from the module's name section); onCrash is still called.
namespace nt::platform {

// Captures return addresses of the calling thread, innermost first, skipping `skip` frames above
// the caller. Returns the number captured (0 where unsupported: the Web).
u32 captureStackTrace(void** addresses, u32 capacity, u32 skip = 0);
// "function + offset (file:line)" for a code address, when symbols are available (a .pdb next to
// the executable on Windows). Returns false if nothing is known.
bool symbolizeAddress(void* address, String& out);
// The calling thread's stack, one symbolized frame per line (on the Web the browser's trace).
void currentStackTrace(String& out, u32 skip = 0);

struct CrashHandlerDesc {
    // Where to write the report (.txt) and minidump (.dmp); null: <Cache>/Crashes.
    const char* directory = nullptr;
    bool writeMinidump = true;
    // Called with the report text after it is written (keep it simple: the process is in an
    // unknown state).
    void (*onCrash)(const char* report, void* user) = nullptr;
    void* user = nullptr;
};

// Installs the process-wide handler (once; later calls replace the settings).
void installCrashHandler(const CrashHandlerDesc& desc = {});

} // namespace nt::platform
