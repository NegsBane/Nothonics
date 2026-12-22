#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Calendar.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Guid.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Core/VirtualMemory.h>
#include <Nothonics/Core/WebHost.h>

// Imports provided by the Nothonics JavaScript loader (module "nothonics").
extern "C" {
__attribute__((import_module("nothonics"), import_name("write"))) void ntJsWrite(int stream, const char* text,
                                                                                 nt::usize length);
// performance.now(): milliseconds as a double.
__attribute__((import_module("nothonics"), import_name("now"))) double ntJsNow();
// Date.now()
__attribute__((import_module("nothonics"), import_name("nowUnixMs"))) double ntJsNowUnixMs();
__attribute__((import_module("nothonics"), import_name("localOffsetMinutes"))) int ntJsLocalOffsetMinutes(double unixMs);
__attribute__((import_module("nothonics"), import_name("randomBytes"))) void ntJsRandomBytes(void* data, nt::usize size);
}

namespace nt {

void consoleWrite(ConsoleStream stream, const char* text, usize length) {
    ntJsWrite(stream == ConsoleStream::Error ? 2 : 1, text, length);
}

Instant Instant::now() { return Instant{static_cast<i64>(ntJsNow() * 1e6)}; }

Timestamp Timestamp::now() { return {static_cast<i64>(ntJsNowUnixMs() * 1e6)}; }
i32 DateTime::localOffsetMinutes(Timestamp time) { return ntJsLocalOffsetMinutes(static_cast<f64>(time.nanoseconds) * 1e-6); }
void secureRandomBytes(void* data, usize size) { ntJsRandomBytes(data, size); }

#if defined(__wasm_atomics__)
namespace {
thread_local u64 t_threadId = 1; // the main thread is 1; worker threads are numbered by Platform
}
u64 currentThreadId() { return t_threadId; }
namespace web {
void setCurrentThreadId(u64 id) { t_threadId = id; }
}
#else
u64 currentThreadId() { return 1; }
namespace web {
void setCurrentThreadId(u64) {}
}
#endif

namespace vm {

namespace {
constexpr usize kWasmPageSize = 65536;

// Released pages, sorted by address, neighbors merged. Each range starts with its own list node.
struct FreeRange {
    usize bytes;
    FreeRange* next;
};
constinit SpinLock g_lock;
constinit FreeRange* g_free = nullptr;

usize addressOf(const void* pointer) { return reinterpret_cast<usize>(pointer); }
} // namespace

usize pageSize() { return kWasmPageSize; }

void* reserve(usize bytes) {
    if (bytes == 0 || bytes > static_cast<usize>(-1) - kWasmPageSize) return nullptr;
    bytes = alignUp(bytes, kWasmPageSize);
    SpinLockGuard guard(g_lock);
    // The smallest released range that is large enough, cut from its start.
    FreeRange** best = nullptr;
    FreeRange** last = nullptr;
    for (FreeRange** link = &g_free; *link; link = &(*link)->next) {
        if ((*link)->bytes >= bytes && (!best || (*link)->bytes < (*best)->bytes)) best = link;
        last = link;
    }
    if (best) {
        FreeRange* range = *best;
        if (range->bytes > bytes) {
            auto* rest = reinterpret_cast<FreeRange*>(addressOf(range) + bytes);
            rest->bytes = range->bytes - bytes;
            rest->next = range->next;
            *best = rest;
        } else {
            *best = range->next;
        }
        return range;
    }
    // Grow the memory; a released range at its end is part of the new block.
    const usize end = __builtin_wasm_memory_size(0) * kWasmPageSize;
    const bool extend = last && addressOf(*last) + (*last)->bytes == end;
    const usize missing = extend ? bytes - (*last)->bytes : bytes;
    const usize previous = __builtin_wasm_memory_grow(0, missing / kWasmPageSize);
    if (previous == static_cast<usize>(-1)) return nullptr;
    if (extend && previous * kWasmPageSize == end) {
        FreeRange* range = *last;
        *last = nullptr;
        return range;
    }
    return reinterpret_cast<void*>(previous * kWasmPageSize);
}

bool commit(void*, usize) { return true; } // grown memory is always accessible

void decommit(void*, usize) {} // WebAssembly memory cannot shrink

void release(void* address, usize bytes) {
    if (!address || bytes == 0) return;
    auto* range = static_cast<FreeRange*>(address);
    SpinLockGuard guard(g_lock);
    FreeRange* before = nullptr;
    FreeRange* after = g_free;
    while (after && addressOf(after) < addressOf(range)) {
        before = after;
        after = after->next;
    }
    range->bytes = alignUp(bytes, kWasmPageSize);
    range->next = after;
    if (after && addressOf(range) + range->bytes == addressOf(after)) {
        range->bytes += after->bytes;
        range->next = after->next;
    }
    if (!before) {
        g_free = range;
    } else if (addressOf(before) + before->bytes == addressOf(range)) {
        before->bytes += range->bytes;
        before->next = range->next;
    } else {
        before->next = range;
    }
}

void* allocate(usize bytes) { return reserve(bytes); }

} // namespace vm
} // namespace nt
