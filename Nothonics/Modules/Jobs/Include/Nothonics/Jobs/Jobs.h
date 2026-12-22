#pragma once

#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Types.h>

// The job system: small units of work run in parallel on one worker thread per core.
//
//   jobs::initialize();
//   jobs::Counter done;
//   jobs::submit({&updateParticles, &particles, "particles"}, &done);
//   jobs::submit({&updateAudio, &audio, "audio"}, &done);
//   jobs::waitForCounter(done);   // from a job: suspends it; elsewhere: runs other jobs meanwhile
//
// Execution modes (jobs must not depend on which one runs them):
//   Fibers   jobs run on pooled fibers; a job that waits is parked and its thread runs other
//            jobs, then any thread resumes it when its counter is reached (desktop default).
//   Threads  no fibers: a thread that waits runs other jobs on its own stack until the counter
//            is reached (the Web, where WebAssembly cannot switch stacks).
//   With no worker threads (single-threaded fallback: the Web without cross-origin isolation, or
//   workerThreads = 0) the main thread runs jobs while it waits and in runMainThreadJobs().
//
// Each thread has its own work-stealing queues: a job submitted from a job goes to its thread's
// queue (good locality), and idle threads steal from busy ones. Higher priorities run first.
// Rules for job code: do not block the OS thread for long (use waitForCounter or JobMutex,
// not platform locks, across waits); do not keep profiler zones open across waits (a parked job
// can resume on another thread).
namespace nt::jobs {

enum class Priority : u8 { High, Normal, Low };
inline constexpr u32 kPriorityCount = 3;

enum class ExecutionMode : u8 {
    Auto,    // fibers where supported (x64), threads otherwise
    Fibers,
    Threads, // non-fiber execution
};

using JobFunction = void (*)(void* data);

struct JobDesc {
    JobFunction function = nullptr;
    void* data = nullptr;
    const char* name = "job"; // a string literal: shown in profiler captures
    Priority priority = Priority::Normal;
    bool mainThreadOnly = false; // runs (and resumes after waits) only on the main thread
};

struct WaitNode;

// Counts outstanding work: submit adds one per job, each finished job subtracts one, and
// waitForCounter waits until the count drops to a target (usually 0). Reusable once it reaches
// zero. It may be destroyed as soon as a wait has returned, or value() has shown that every job is
// done: the destructor waits for the last decrement() to let go of it.
class Counter {
public:
    Counter() = default;
    explicit Counter(i32 initial) : m_value(initial) {}
    ~Counter() { SpinLockGuard guard(m_lock); }
    Counter(const Counter&) = delete;
    Counter& operator=(const Counter&) = delete;

    i32 value() const { return m_value.load(MemoryOrder::Acquire); }
    // Adds to the count by hand (for work that is not a job; pair with decrement()).
    void increment(i32 amount = 1) { m_value.fetchAdd(amount); }
    // Subtracts and resumes anyone whose target is now reached.
    void decrement(i32 amount = 1);

private:
    friend struct Scheduler;
    Atomic<i32> m_value{0};
    Atomic<u32> m_threadWaiters{0}; // threads sleeping on m_value (not fibers)
    SpinLock m_lock;
    WaitNode* m_waiters = nullptr;
};

inline constexpr u32 kAutomatic = kMaxU32;

struct JobSystemDesc {
    u32 workerThreads = kAutomatic; // besides the main thread; automatic: one per extra logical processor
    ExecutionMode mode = ExecutionMode::Auto;
    u32 fiberCount = 256;          // fibers in the pool (fiber mode): the most jobs in flight at once
    usize fiberStackSize = 128 * 1024;
    bool ioThread = true;          // a dedicated thread for submitIo (the Web: the main thread runs them)
};

// Call on the main thread (it becomes worker 0). Returns false if already initialized.
bool initialize(const JobSystemDesc& desc = {});
// Waits for every outstanding job, then stops the threads.
void shutdown();
bool isInitialized();

ExecutionMode executionMode(); // Fibers or Threads
// Threads that run jobs, including the main thread (1 = single-threaded fallback).
u32 workerCount();
bool isSingleThreaded();

// Adds one to `counter` (if given) per job; the job subtracts it when done.
void submit(const JobDesc& job, Counter* counter = nullptr);
void submit(const JobDesc* jobs, u32 count, Counter* counter = nullptr);
// Waits until counter.value() <= target.
void waitForCounter(Counter& counter, i32 target = 0);
// Lets other jobs run before continuing (a fiber goes to the back of the queue).
void yield();

// Runs queued main-thread-only jobs and resumes main-thread fibers; single-threaded, also runs
// other jobs. Call once per frame on the main thread (waits there do it too).
void runMainThreadJobs();

// The calling thread's worker index (0 = main thread), or kMaxU32 outside the job system.
u32 currentWorkerIndex();
bool onMainThread();

// --- IO --------------------------------------------------------------------------------------

// Runs the job on the IO thread, for blocking work (file reads, decompression waits) that should
// not occupy a worker. Without an IO thread it is a main-thread job.
void submitIo(const JobDesc& job, Counter* counter = nullptr);

// --- Parallel-for ----------------------------------------------------------------------------

namespace detail {
struct ForBatch {
    void (*invoke)(void* body, u32 begin, u32 end);
    void* body;
    u32 begin;
    u32 end;
};
void parallelForImpl(u32 count, u32 batchSize, void (*invoke)(void*, u32, u32), void* body, Priority priority,
                     const char* name);
} // namespace detail

// Calls body(begin, end) for consecutive ranges covering [0, count), batchSize items each (0:
// chosen from count and worker count), in parallel, and returns when all are done.
template <typename Body>
void parallelFor(u32 count, u32 batchSize, Body&& body, Priority priority = Priority::Normal,
                 const char* name = "parallelFor") {
    using Plain = typename RemoveReference<Body>::Type;
    detail::parallelForImpl(
        count, batchSize, [](void* b, u32 begin, u32 end) { (*static_cast<Plain*>(b))(begin, end); },
        const_cast<void*>(static_cast<const void*>(&body)), priority, name);
}

// --- Fiber-safe synchronization ----------------------------------------------------------------

// A lock that never blocks the OS thread: a job that cannot get it yields to other jobs and
// retries, so holding it across a wait cannot deadlock a worker. For short critical sections
// shared between jobs.
class JobMutex {
public:
    JobMutex() = default;
    JobMutex(const JobMutex&) = delete;
    JobMutex& operator=(const JobMutex&) = delete;

    void lock();
    bool tryLock();
    void unlock();

private:
    Atomic<u32> m_locked{0};
};

class JobMutexGuard {
public:
    explicit JobMutexGuard(JobMutex& mutex) : m_mutex(mutex) { m_mutex.lock(); }
    ~JobMutexGuard() { m_mutex.unlock(); }
    JobMutexGuard(const JobMutexGuard&) = delete;
    JobMutexGuard& operator=(const JobMutexGuard&) = delete;

private:
    JobMutex& m_mutex;
};

// A one-shot event: wait() until signal(). Built on a Counter.
class JobEvent {
public:
    JobEvent() : m_counter(1) {}
    void signal() {
        if (m_signaled.exchange(1u) == 0) m_counter.decrement();
    }
    void wait() { waitForCounter(m_counter); }
    bool signaled() const { return m_counter.value() == 0; }
    void reset() {
        if (m_signaled.exchange(0u) == 1) m_counter.increment();
    }

private:
    Atomic<u32> m_signaled{0};
    Counter m_counter;
};

} // namespace nt::jobs
