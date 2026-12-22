// Threads on the Web. This single-threaded build has one thread: thread creation fails, locks
// never contend, and futex waits return at once (nothing else could change the value).

#include "WebImports.h"

#include <Nothonics/Platform/Thread.h>

#if !defined(__wasm_atomics__)

namespace nt::platform {
namespace {
constexpr u32 kMaxTlsSlots = 64;
void* g_tlsValues[kMaxTlsSlots] = {};
bool g_tlsUsed[kMaxTlsSlots] = {};
} // namespace

Thread::~Thread() {}
bool Thread::start(ThreadFunction, void*, const ThreadDesc&) { return false; }
void Thread::join() {}

bool threadsSupported() { return false; }
void setCurrentThreadName(const char*) {}
bool setCurrentThreadPriority(ThreadPriority) { return false; }
bool setCurrentThreadAffinity(u64) { return false; }
void yieldThread() {}
bool isMainThread() { return true; }

bool tlsAllocate(TlsSlot& slot) {
    for (u32 i = 0; i < kMaxTlsSlots; ++i) {
        if (!g_tlsUsed[i]) {
            g_tlsUsed[i] = true;
            g_tlsValues[i] = nullptr;
            slot.index = i;
            return true;
        }
    }
    return false;
}

void tlsFree(TlsSlot& slot) {
    if (slot.index < kMaxTlsSlots) {
        g_tlsUsed[slot.index] = false;
    }
    slot.index = kMaxU32;
}

void tlsSet(TlsSlot slot, void* value) { g_tlsValues[slot.index] = value; }
void* tlsGet(TlsSlot slot) { return g_tlsValues[slot.index]; }

bool futexWait(const u32* address, u32 expected, f64 timeoutSeconds) {
    // No other thread can change *address: report a timeout if one was given, else a wakeup.
    return *address != expected || timeoutSeconds < 0.0;
}
void futexWakeOne(const u32*) {}
void futexWakeAll(const u32*) {}

} // namespace nt::platform

#endif

#if defined(__wasm_atomics__)

// --- The threaded build ----------------------------------------------------------------------
// Threads run on a pool of Web Workers that the loader starts before main() (a browser cannot
// start a worker while its main thread is busy, which a join would be). Each worker instantiates
// the same module on the shared memory; a thread gets its own stack and TLS block from here.
// Futex waits use memory.atomic.wait32, except on the main thread, where browsers forbid blocking:
// there they spin.

    #include <Nothonics/Core/Allocator.h>
    #include <Nothonics/Core/Atomic.h>
    #include <Nothonics/Core/Time.h>
    #include <Nothonics/Core/WebHost.h>

extern "C" {
// Runs nt_thread_entry(start) on an idle worker. Returns 0 if every worker is busy.
NT_WEB_IMPORT(threadSpawn) int ntJsThreadSpawn(void* start, nt::uptr stackTop, void* tls);
NT_WEB_IMPORT(threadPoolSize) int ntJsThreadPoolSize();
}

namespace nt::platform {
namespace {

constexpr usize kDefaultStackSize = 1024 * 1024;
constexpr u32 kMaxTlsSlots = 64;

struct WebThreadStart {
    ThreadFunction function;
    void* user;
    u64 id;
    u32 done;
    u8* stack;
    usize stackSize;
    u8* tls;
    usize tlsSize;
};

Atomic<u64> g_nextThreadId{2};
thread_local void* t_tlsValues[kMaxTlsSlots] = {};
u32 g_tlsUsed[kMaxTlsSlots] = {};

} // namespace

Thread::~Thread() {}

bool Thread::start(ThreadFunction function, void* user, const ThreadDesc& desc) {
    if (m_handle || !threadsSupported()) {
        return false;
    }
    WebThreadStart* start = newObject<WebThreadStart>(heapAllocator());
    start->function = function;
    start->user = user;
    start->id = g_nextThreadId.fetchAdd(1);
    start->done = 0;
    start->stackSize = desc.stackSize ? desc.stackSize : kDefaultStackSize;
    start->stack = static_cast<u8*>(heapAllocator().allocate(start->stackSize, 16));
    start->tlsSize = __builtin_wasm_tls_size();
    const usize tlsAlign = __builtin_wasm_tls_align() > 16 ? __builtin_wasm_tls_align() : 16;
    start->tls = start->tlsSize ? static_cast<u8*>(heapAllocator().allocate(start->tlsSize, tlsAlign)) : nullptr;
    const uptr stackTop = reinterpret_cast<uptr>(start->stack + start->stackSize) & ~static_cast<uptr>(15);
    if (!ntJsThreadSpawn(start, stackTop, start->tls)) {
        heapAllocator().deallocate(start->stack, start->stackSize, 16);
        if (start->tls) heapAllocator().deallocate(start->tls, start->tlsSize, tlsAlign);
        deleteObject(heapAllocator(), start);
        return false;
    }
    m_handle = start;
    m_id = start->id;
    return true;
}

void Thread::join() {
    WebThreadStart* start = static_cast<WebThreadStart*>(m_handle);
    if (!start) {
        return;
    }
    while (__atomic_load_n(&start->done, __ATOMIC_ACQUIRE) == 0) {
        futexWait(&start->done, 0);
    }
    const usize tlsAlign = __builtin_wasm_tls_align() > 16 ? __builtin_wasm_tls_align() : 16;
    heapAllocator().deallocate(start->stack, start->stackSize, 16);
    if (start->tls) heapAllocator().deallocate(start->tls, start->tlsSize, tlsAlign);
    deleteObject(heapAllocator(), start);
    m_handle = nullptr;
}

bool threadsSupported() { return ntJsThreadPoolSize() > 0; }
void setCurrentThreadName(const char*) {}
bool setCurrentThreadPriority(ThreadPriority) { return false; } // browsers schedule workers themselves
bool setCurrentThreadAffinity(u64) { return false; }
void yieldThread() {}
bool isMainThread() { return currentThreadId() == 1; }

bool tlsAllocate(TlsSlot& slot) {
    for (u32 i = 0; i < kMaxTlsSlots; ++i) {
        u32 expected = 0;
        if (__atomic_compare_exchange_n(&g_tlsUsed[i], &expected, 1u, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
            slot.index = i;
            return true;
        }
    }
    return false;
}

void tlsFree(TlsSlot& slot) {
    if (slot.index < kMaxTlsSlots) {
        __atomic_store_n(&g_tlsUsed[slot.index], 0u, __ATOMIC_RELEASE);
    }
    slot.index = kMaxU32;
}

void tlsSet(TlsSlot slot, void* value) { t_tlsValues[slot.index] = value; }
void* tlsGet(TlsSlot slot) { return t_tlsValues[slot.index]; }

bool futexWait(const u32* address, u32 expected, f64 timeoutSeconds) {
    if (isMainThread()) {
        // The main thread may not block: spin until the value changes or the time is up. A clock that
        // has not moved after millions of spins is frozen (headless pages on virtual time): give up
        // then too, or a timed wait would never end.
        const Instant start = Instant::now();
        u64 spins = 0;
        while (__atomic_load_n(address, __ATOMIC_ACQUIRE) == expected) {
            if (timeoutSeconds >= 0.0 && (++spins & 1023) == 0) {
                const Duration waited = start.elapsed();
                if (waited.seconds() >= timeoutSeconds || (waited.nanoseconds == 0 && spins >= 16u * 1024 * 1024)) {
                    return false;
                }
            }
        }
        return true;
    }
    const i64 nanoseconds = timeoutSeconds < 0.0 ? -1 : static_cast<i64>(timeoutSeconds * 1e9);
    // 0: woken, 1: the value was not `expected`, 2: timed out.
    return __builtin_wasm_memory_atomic_wait32(reinterpret_cast<int*>(const_cast<u32*>(address)),
                                              static_cast<int>(expected), nanoseconds) != 2;
}

void futexWakeOne(const u32* address) {
    __builtin_wasm_memory_atomic_notify(reinterpret_cast<int*>(const_cast<u32*>(address)), 1);
}

void futexWakeAll(const u32* address) {
    __builtin_wasm_memory_atomic_notify(reinterpret_cast<int*>(const_cast<u32*>(address)), 0xFFFFFFFFu);
}

} // namespace nt::platform

extern "C" {

// Called by a worker (after it has set the stack pointer and TLS block) to run a thread.
__attribute__((export_name("nt_thread_entry"))) void nt_thread_entry(nt::platform::WebThreadStart* start) {
    nt::web::setCurrentThreadId(start->id);
    start->function(start->user);
    __atomic_store_n(&start->done, 1u, __ATOMIC_RELEASE);
    nt::platform::futexWakeAll(&start->done);
}

} // extern "C"

#endif
