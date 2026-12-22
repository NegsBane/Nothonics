#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Guid.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Core/VirtualMemory.h>

#include <windows.h>

extern "C" BOOLEAN NTAPI SystemFunction036(PVOID buffer, ULONG length); // RtlGenRandom, in advapi32

namespace nt {

void consoleWrite(ConsoleStream stream, const char* text, usize length) {
    HANDLE handle = GetStdHandle(stream == ConsoleStream::Error ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
        return;
    }
    while (length > 0) {
        DWORD written = 0;
        const DWORD chunk = length > 0x40000000u ? 0x40000000u : static_cast<DWORD>(length);
        if (!WriteFile(handle, text, chunk, &written, nullptr) || written == 0) {
            return;
        }
        text += written;
        length -= written;
    }
}

Instant Instant::now() {
    static const i64 frequency = [] {
        LARGE_INTEGER value;
        QueryPerformanceFrequency(&value);
        return static_cast<i64>(value.QuadPart);
    }();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    const i64 ticks = counter.QuadPart;
    // Split to avoid overflow: whole seconds, then the remainder.
    return Instant{(ticks / frequency) * 1000000000ll + (ticks % frequency) * 1000000000ll / frequency};
}

Timestamp Timestamp::now() {
    FILETIME time;
    GetSystemTimePreciseAsFileTime(&time);
    return {(static_cast<i64>((static_cast<u64>(time.dwHighDateTime) << 32) | time.dwLowDateTime) - 116444736000000000ll) * 100};
}

i32 DateTime::localOffsetMinutes(Timestamp time) {
    const u64 ticks = static_cast<u64>(time.nanoseconds / 100 + 116444736000000000ll);
    const FILETIME fileTime{static_cast<DWORD>(ticks), static_cast<DWORD>(ticks >> 32)};
    SYSTEMTIME utc, local;
    if (!FileTimeToSystemTime(&fileTime, &utc) || !SystemTimeToTzSpecificLocalTimeEx(nullptr, &utc, &local)) return 0;
    const auto minutes = [](const SYSTEMTIME& t) { return daysFromDate(t.wYear, t.wMonth, t.wDay) * 1440 + t.wHour * 60 + t.wMinute; };
    return static_cast<i32>(minutes(local) - minutes(utc));
}

void secureRandomBytes(void* data, usize size) {
    u8* bytes = static_cast<u8*>(data);
    while (size > 0) {
        const ULONG part = static_cast<ULONG>(size < 0x10000000 ? size : 0x10000000);
        if (!SystemFunction036(bytes, part)) NT_PANIC("The system has no random numbers");
        bytes += part;
        size -= part;
    }
}

u64 currentThreadId() { return GetCurrentThreadId(); }

namespace vm {

usize pageSize() {
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return info.dwPageSize;
}

void* reserve(usize bytes) {
    return VirtualAlloc(nullptr, alignUp(bytes, pageSize()), MEM_RESERVE, PAGE_NOACCESS);
}

bool commit(void* address, usize bytes) {
    return VirtualAlloc(address, alignUp(bytes, pageSize()), MEM_COMMIT, PAGE_READWRITE) != nullptr;
}

void decommit(void* address, usize bytes) { VirtualFree(address, alignUp(bytes, pageSize()), MEM_DECOMMIT); }

void release(void* address, usize) { VirtualFree(address, 0, MEM_RELEASE); }

void* allocate(usize bytes) {
    return VirtualAlloc(nullptr, alignUp(bytes, pageSize()), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}

} // namespace vm
} // namespace nt
