// Stack traces and the crash handler. Unwinding uses the executable's unwind tables
// (RtlVirtualUnwind); names and lines come from DbgHelp and the .pdb, loaded at run time.

#include "Win32Common.h"

#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Platform/Crash.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Thread.h>

#include <dbghelp.h>

namespace nt::platform {
namespace {

// --- DbgHelp (not thread-safe: every call holds g_symbolLock) -------------------------------

using SymInitializeFn = BOOL(WINAPI*)(HANDLE, PCSTR, BOOL);
using SymSetOptionsFn = DWORD(WINAPI*)(DWORD);
using SymFromAddrFn = BOOL(WINAPI*)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO);
using SymGetLineFromAddr64Fn = BOOL(WINAPI*)(HANDLE, DWORD64, PDWORD, PIMAGEHLP_LINE64);
using MiniDumpWriteDumpFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                                          PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);

struct DbgHelp {
    bool tried = false;
    bool symbols = false;
    SymFromAddrFn symFromAddr = nullptr;
    SymGetLineFromAddr64Fn symGetLine = nullptr;
    MiniDumpWriteDumpFn writeDump = nullptr;
};

DbgHelp g_dbghelp;
Mutex g_symbolLock;

template <typename T>
T procedure(HMODULE module, const char* name) {
    return reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(module, name)));
}

DbgHelp& dbghelp() {
    if (!g_dbghelp.tried) {
        g_dbghelp.tried = true;
        if (HMODULE module = LoadLibraryW(L"dbghelp.dll")) {
            const auto initialize = procedure<SymInitializeFn>(module, "SymInitialize");
            const auto setOptions = procedure<SymSetOptionsFn>(module, "SymSetOptions");
            g_dbghelp.symFromAddr = procedure<SymFromAddrFn>(module, "SymFromAddr");
            g_dbghelp.symGetLine = procedure<SymGetLineFromAddr64Fn>(module, "SymGetLineFromAddr64");
            g_dbghelp.writeDump = procedure<MiniDumpWriteDumpFn>(module, "MiniDumpWriteDump");
            if (initialize && setOptions && g_dbghelp.symFromAddr) {
                setOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS);
                g_dbghelp.symbols = initialize(GetCurrentProcess(), nullptr, TRUE) != FALSE;
            }
        }
    }
    return g_dbghelp;
}

// Writes "name + 0xoffset (file:line)" or "module+0xoffset" into `out` (fixed buffer: usable
// inside the crash handler).
bool symbolize(void* address, char* out, usize capacity) {
    MutexGuard guard(g_symbolLock);
    DbgHelp& help = dbghelp();
    const DWORD64 pc = reinterpret_cast<DWORD64>(address);
    if (help.symbols) {
        alignas(SYMBOL_INFO) u8 storage[sizeof(SYMBOL_INFO) + 256];
        SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(storage);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 256;
        DWORD64 displacement = 0;
        if (help.symFromAddr(GetCurrentProcess(), pc, &displacement, symbol)) {
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof(line);
            DWORD lineDisplacement = 0;
            if (help.symGetLine && help.symGetLine(GetCurrentProcess(), pc, &lineDisplacement, &line)) {
                formatString(out, capacity, "%s + 0x%llx (%s:%lu)", symbol->Name, static_cast<unsigned long long>(displacement),
                             line.FileName, line.LineNumber);
            } else {
                formatString(out, capacity, "%s + 0x%llx", symbol->Name, static_cast<unsigned long long>(displacement));
            }
            return true;
        }
    }
    // No symbol: name the module and the offset into it.
    HMODULE module = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(address), &module)) {
        wchar_t path[MAX_PATH];
        char name[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);
        const wchar_t* base = path;
        for (const wchar_t* p = path; *p; ++p) {
            if (*p == L'\\' || *p == L'/') base = p + 1;
        }
        WideCharToMultiByte(CP_UTF8, 0, base, -1, name, sizeof(name), nullptr, nullptr);
        formatString(out, capacity, "%s+0x%llx", name, static_cast<unsigned long long>(pc - reinterpret_cast<DWORD64>(module)));
        return false;
    }
    formatString(out, capacity, "0x%llx", static_cast<unsigned long long>(pc));
    return false;
}

// Walks a thread's stack from a register context (an exception's), using the unwind tables.
u32 walk(CONTEXT context, void** addresses, u32 capacity) {
    u32 count = 0;
    while (count < capacity) {
        DWORD64& pc = context.Rip;
        if (pc == 0) {
            break;
        }
        addresses[count++] = reinterpret_cast<void*>(pc);
        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(pc, &imageBase, nullptr);
        const DWORD64 previous = pc;
        if (function) {
            void* handlerData = nullptr;
            DWORD64 establisherFrame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, pc, function, &context, &handlerData, &establisherFrame, nullptr);
        } else {
            // A leaf function without unwind data: the return address is at the stack pointer.
            if (!context.Rsp) break;
            pc = *reinterpret_cast<DWORD64*>(context.Rsp);
            context.Rsp += 8;
        }
        if (pc == previous) {
            break;
        }
    }
    return count;
}

const char* exceptionName(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "EXCEPTION_ACCESS_VIOLATION";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "EXCEPTION_ILLEGAL_INSTRUCTION (a trap or failed assertion)";
    case EXCEPTION_STACK_OVERFLOW: return "EXCEPTION_STACK_OVERFLOW";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case EXCEPTION_BREAKPOINT: return "EXCEPTION_BREAKPOINT";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case EXCEPTION_IN_PAGE_ERROR: return "EXCEPTION_IN_PAGE_ERROR";
    case EXCEPTION_PRIV_INSTRUCTION: return "EXCEPTION_PRIV_INSTRUCTION";
    case 0xC0000409: return "STATUS_STACK_BUFFER_OVERRUN (fast fail)";
    default: return "unknown exception";
    }
}

// --- Crash handler state (prepared at install time; the handler avoids allocating) ---------

struct CrashSettings {
    wchar_t directory[MAX_PATH] = {};
    bool writeMinidump = true;
    void (*onCrash)(const char*, void*) = nullptr;
    void* user = nullptr;
    bool installed = false;
};

CrashSettings g_crash;
char g_report[32 * 1024];
volatile LONG g_crashing = 0;

usize append(usize length, const char* format, ...) NT_PRINTF_FORMAT(2, 3);
usize append(usize length, const char* format, ...) {
    if (length >= sizeof(g_report)) {
        return length;
    }
    VaList arguments;
    NT_VA_START(arguments, format);
    const usize written = formatStringV(g_report + length, sizeof(g_report) - length, format, arguments);
    NT_VA_END(arguments);
    const usize next = length + written;
    return next < sizeof(g_report) ? next : sizeof(g_report) - 1;
}

LONG WINAPI crashFilter(EXCEPTION_POINTERS* exception) {
    if (InterlockedExchange(&g_crashing, 1) != 0) {
        return EXCEPTION_CONTINUE_SEARCH; // a crash while reporting a crash: let Windows end it
    }
    const EXCEPTION_RECORD& record = *exception->ExceptionRecord;
    SYSTEMTIME time;
    GetLocalTime(&time);

    usize length = 0;
    length = append(length, "Nothonics crash report\n");
    length = append(length, "Time: %04u-%02u-%02u %02u:%02u:%02u\n", time.wYear, time.wMonth, time.wDay, time.wHour,
                    time.wMinute, time.wSecond);
    length = append(length, "Exception: 0x%08lX %s\n", record.ExceptionCode, exceptionName(record.ExceptionCode));
    if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2) {
        const ULONG_PTR operation = record.ExceptionInformation[0];
        length = append(length, "Access: %s address 0x%llx\n",
                        operation == 0 ? "reading" : operation == 1 ? "writing" : "executing",
                        static_cast<unsigned long long>(record.ExceptionInformation[1]));
    }
    length = append(length, "Thread: %lu\nStack:\n", GetCurrentThreadId());

    void* frames[64];
    const u32 count = walk(*exception->ContextRecord, frames, 64);
    char symbol[512];
    for (u32 i = 0; i < count; ++i) {
        symbolize(frames[i], symbol, sizeof(symbol));
        length = append(length, "  #%-2u %s\n", i, symbol);
    }

    // crash-<date>-<time>.txt and .dmp in the crash directory.
    wchar_t basePath[MAX_PATH + 64];
    wsprintfW(basePath, L"%s\\crash-%04u%02u%02u-%02u%02u%02u", g_crash.directory, time.wYear, time.wMonth, time.wDay,
              time.wHour, time.wMinute, time.wSecond);
    wchar_t path[MAX_PATH + 80];
    if (g_crash.writeMinidump && dbghelp().writeDump) {
        wsprintfW(path, L"%s.dmp", basePath);
        HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(), exception, FALSE};
            const auto type = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo |
                                                         MiniDumpWithUnloadedModules);
            MutexGuard guard(g_symbolLock);
            if (dbghelp().writeDump(GetCurrentProcess(), GetCurrentProcessId(), file, type, &info, nullptr, nullptr)) {
                length = append(length, "Minidump: written next to this report\n");
            }
            CloseHandle(file);
        }
    }
    wsprintfW(path, L"%s.txt", basePath);
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, g_report, static_cast<DWORD>(length), &written, nullptr);
        CloseHandle(file);
    }
    consoleWrite(ConsoleStream::Error, g_report, length);
    if (g_crash.onCrash) {
        g_crash.onCrash(g_report, g_crash.user);
    }
    return EXCEPTION_EXECUTE_HANDLER; // end the process with the exception code as its exit code
}

} // namespace

// Not inlined: the skip counts assume these are real calls.
NT_NOINLINE u32 captureStackTrace(void** addresses, u32 capacity, u32 skip) {
    return RtlCaptureStackBackTrace(skip + 1, capacity, addresses, nullptr);
}

bool symbolizeAddress(void* address, String& out) {
    char buffer[512];
    const bool found = symbolize(address, buffer, sizeof(buffer));
    out.clear();
    out.append(buffer);
    return found;
}

NT_NOINLINE void currentStackTrace(String& out, u32 skip) {
    void* frames[64];
    const u32 count = captureStackTrace(frames, 64, skip + 1);
    out.clear();
    char buffer[512];
    for (u32 i = 0; i < count; ++i) {
        symbolize(frames[i], buffer, sizeof(buffer));
        out.appendFormat("#%-2u %s\n", i, buffer);
    }
}

void installCrashHandler(const CrashHandlerDesc& desc) {
    String directory;
    if (desc.directory) {
        directory = String(desc.directory);
    } else {
        knownFolderPath(KnownFolder::Cache, directory);
        directory = pathJoin(directory, "Crashes");
    }
    createDirectory(directory.cStr(), true);
    win32::WidePath wide(directory.cStr());
    usize i = 0;
    for (const wchar_t* p = wide.get(); *p && i + 1 < MAX_PATH; ++p) g_crash.directory[i++] = *p;
    g_crash.directory[i] = L'\0';
    g_crash.writeMinidump = desc.writeMinidump;
    g_crash.onCrash = desc.onCrash;
    g_crash.user = desc.user;
    dbghelp(); // load DbgHelp now rather than while crashing
    if (!g_crash.installed) {
        g_crash.installed = true;
        SetUnhandledExceptionFilter(&crashFilter);
        // Keep enough stack to report a stack overflow on this thread.
        ULONG guarantee = 64 * 1024;
        SetThreadStackGuarantee(&guarantee);
    }
}

} // namespace nt::platform
