#pragma once

#include <Nothonics/Core/Types.h>

// Threads, thread-local storage and synchronization.
//
// Mutex, ConditionVariable and Semaphore are built on one OS primitive, the futex (wait on an
// address until its value changes): WaitOnAddress on Windows, memory.atomic.wait32 in WebAssembly
// workers. They are a few bytes each, need no initialization or cleanup, and never allocate.
//
// The Web: threads need the threaded build and a cross-origin isolated page (see
// threadsSupported()). Without them there is one thread; locks still work (never contended).
namespace nt::platform {

// --- Threads ---------------------------------------------------------------------------------

enum class ThreadPriority : u8 { Lowest, Low, Normal, High, Highest, TimeCritical };

using ThreadFunction = void (*)(void* user);

struct ThreadDesc {
    const char* name = nullptr; // shown in debuggers and profilers
    usize stackSize = 0;        // 0: platform default (1 MiB on Windows)
    ThreadPriority priority = ThreadPriority::Normal;
    u64 affinityMask = 0; // bit i = logical processor i (the first 64); 0: any processor
};

// An OS thread. Must be joined before it is destroyed.
class Thread {
public:
    Thread() = default;
    ~Thread();
    Thread(const Thread&) = delete;
    Thread& operator=(const Thread&) = delete;

    // Starts `function(user)` on a new thread. Returns false if the thread could not be created.
    bool start(ThreadFunction function, void* user, const ThreadDesc& desc = {});
    // Waits for the thread to finish.
    void join();
    bool joinable() const { return m_handle != nullptr; }
    u64 id() const { return m_id; }

private:
    void* m_handle = nullptr;
    u64 m_id = 0;
};

// Whether start() can create threads here (always on desktop; on the Web only in the threaded
// build on a cross-origin isolated page).
bool threadsSupported();

void setCurrentThreadName(const char* utf8Name);
bool setCurrentThreadPriority(ThreadPriority priority);
bool setCurrentThreadAffinity(u64 mask);
// Gives the rest of this thread's time slice to another ready thread.
void yieldThread();
// The main thread is the one that ran main().
bool isMainThread();

// --- Thread-local storage --------------------------------------------------------------------

// A dynamically allocated thread-local pointer (each thread sees its own value, initially null).
// For static data, the C++ thread_local keyword also works.
struct TlsSlot {
    u32 index = kMaxU32;
};

bool tlsAllocate(TlsSlot& slot);
void tlsFree(TlsSlot& slot);
void tlsSet(TlsSlot slot, void* value);
void* tlsGet(TlsSlot slot);

// --- Futex -----------------------------------------------------------------------------------

// Sleeps while *address == expected, until woken or the timeout passes (negative: no timeout).
// Returns false on timeout. May return early (spuriously): callers recheck their condition.
bool futexWait(const u32* address, u32 expected, f64 timeoutSeconds = -1.0);
void futexWakeOne(const u32* address);
void futexWakeAll(const u32* address);

// --- Locks -----------------------------------------------------------------------------------

// A non-recursive mutual-exclusion lock: spins briefly, then sleeps on the futex.
class Mutex {
public:
    Mutex() = default;
    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    void lock();
    bool tryLock();
    void unlock();

private:
    friend class ConditionVariable;
    void lockContended();

    u32 m_state = 0; // 0 unlocked, 1 locked, 2 locked with (possible) waiters
};

class MutexGuard {
public:
    explicit MutexGuard(Mutex& mutex) : m_mutex(mutex) { m_mutex.lock(); }
    ~MutexGuard() { m_mutex.unlock(); }
    MutexGuard(const MutexGuard&) = delete;
    MutexGuard& operator=(const MutexGuard&) = delete;

private:
    Mutex& m_mutex;
};

class ConditionVariable {
public:
    ConditionVariable() = default;
    ConditionVariable(const ConditionVariable&) = delete;
    ConditionVariable& operator=(const ConditionVariable&) = delete;

    // Atomically unlocks `mutex` and sleeps until notified, then relocks it. Wakeups can be
    // spurious: wait in a loop that checks the condition.
    void wait(Mutex& mutex);
    // As wait; returns false if the timeout passed without a notification.
    bool waitFor(Mutex& mutex, f64 timeoutSeconds);
    void notifyOne();
    void notifyAll();

private:
    u32 m_sequence = 0;
};

// A counting semaphore.
class Semaphore {
public:
    explicit Semaphore(u32 initialCount = 0) : m_count(initialCount) {}
    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    void acquire();
    bool tryAcquire();
    // Returns false if the timeout passed before a unit became available.
    bool acquireFor(f64 timeoutSeconds);
    void release(u32 count = 1);

private:
    u32 m_count;
    u32 m_waiters = 0;
};

} // namespace nt::platform
