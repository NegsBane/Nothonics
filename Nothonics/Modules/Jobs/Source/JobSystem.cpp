// The job scheduler.
//
// Every thread that runs jobs is a Worker (the main thread is worker 0) with one work-stealing
// deque per priority (Chase-Lev: the owner pushes and pops at the bottom, thieves take from the
// top). Jobs submitted from outside the workers go to shared injection queues; main-thread-only
// jobs to their own queue.
//
// Fiber mode: a job runs on a pooled fiber. To wait, the fiber records what it waits for and
// switches to its thread's scheduler context; the scheduler then (on its own stack, so the parked
// fiber is no longer running) adds the fiber to the counter's wait list, or straight back to the
// ready queue if the counter got there meanwhile. A counter that reaches a waiter's target moves
// the fiber to the ready queue, and any worker (the main thread for main-thread jobs) resumes it.
//
// Thread mode: jobs run on the worker's own stack and a waiting thread keeps running other jobs.

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Fiber.h>
#include <Nothonics/Platform/SystemInfo.h>
#include <Nothonics/Platform/Thread.h>

#include "JobsInternal.h"

namespace nt::jobs {

struct FiberState;

struct WaitNode {
    WaitNode* next;
    i32 target;
    FiberState* fiber;
};

namespace {

struct Job {
    JobFunction function;
    void* data;
    Counter* counter;
    const char* name;
    u8 priority;
    bool mainThreadOnly;
};

// --- Chase-Lev work-stealing deque (fixed capacity) ----------------------------------------
// A thief may read a slot the owner is overwriting, but then its compare-exchange on `top`
// fails and the value is discarded (the owner never overwrites a slot a successful thief reads:
// push refuses when full).
template <u32 Capacity>
class StealDeque {
    static_assert((Capacity & (Capacity - 1)) == 0, "capacity must be a power of two");

public:
    bool push(const Job& job) {
        const i64 bottom = __atomic_load_n(&m_bottom, __ATOMIC_RELAXED);
        const i64 top = __atomic_load_n(&m_top, __ATOMIC_ACQUIRE);
        if (bottom - top >= static_cast<i64>(Capacity)) {
            return false;
        }
        m_items[bottom & (Capacity - 1)] = job;
        __atomic_store_n(&m_bottom, bottom + 1, __ATOMIC_RELEASE);
        return true;
    }

    bool pop(Job& out) {
        const i64 bottom = __atomic_load_n(&m_bottom, __ATOMIC_RELAXED) - 1;
        __atomic_store_n(&m_bottom, bottom, __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        i64 top = __atomic_load_n(&m_top, __ATOMIC_RELAXED);
        if (top > bottom) {
            __atomic_store_n(&m_bottom, bottom + 1, __ATOMIC_RELAXED); // empty
            return false;
        }
        out = m_items[bottom & (Capacity - 1)];
        if (top == bottom) {
            // The last item: race the thieves for it.
            const bool won = __atomic_compare_exchange_n(&m_top, &top, top + 1, false, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED);
            __atomic_store_n(&m_bottom, bottom + 1, __ATOMIC_RELAXED);
            return won;
        }
        return true;
    }

    bool steal(Job& out) {
        i64 top = __atomic_load_n(&m_top, __ATOMIC_ACQUIRE);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        const i64 bottom = __atomic_load_n(&m_bottom, __ATOMIC_ACQUIRE);
        if (top >= bottom) {
            return false;
        }
        const Job job = m_items[top & (Capacity - 1)];
        if (!__atomic_compare_exchange_n(&m_top, &top, top + 1, false, __ATOMIC_SEQ_CST, __ATOMIC_RELAXED)) {
            return false;
        }
        out = job;
        return true;
    }

    bool empty() const { return __atomic_load_n(&m_bottom, __ATOMIC_ACQUIRE) <= __atomic_load_n(&m_top, __ATOMIC_ACQUIRE); }

private:
    alignas(64) i64 m_top = 0;
    alignas(64) i64 m_bottom = 0;
    Job m_items[Capacity];
};

// A FIFO guarded by a spin lock (the sections are a few instructions).
template <typename T>
class LockedQueue {
public:
    void push(const T& item) {
        SpinLockGuard guard(m_lock);
        m_items.push(item);
        m_count.fetchAdd(1, MemoryOrder::Release);
    }
    bool pop(T& out) {
        if (m_count.load(MemoryOrder::Acquire) == 0) {
            return false;
        }
        SpinLockGuard guard(m_lock);
        if (m_head >= m_items.size()) {
            return false;
        }
        out = m_items[m_head++];
        m_count.fetchSub(1, MemoryOrder::Release);
        if (m_head == m_items.size()) {
            m_items.clear();
            m_head = 0;
        }
        return true;
    }
    bool empty() const { return m_count.load(MemoryOrder::Acquire) == 0; }
    void reset() {
        SpinLockGuard guard(m_lock);
        m_items.clear();
        m_head = 0;
        m_count.store(0);
    }

private:
    SpinLock m_lock;
    Array<T> m_items;
    u32 m_head = 0;
    Atomic<u32> m_count{0};
};

enum class PostAction : u8 { None, Finished, Wait, Yield };

constexpr u32 kDequeCapacity = 1024;
constexpr u32 kMaxWorkers = 64;

} // namespace

struct FiberState {
    platform::Fiber fiber;
    Job job;
    FiberState* nextFree;
    WaitNode node;
};

namespace {

struct Worker {
    u32 index = 0;
    platform::Thread thread;
    platform::FiberContext scheduler;
    StealDeque<kDequeCapacity> deques[kPriorityCount];
    FiberState* current = nullptr; // the fiber running on this thread (fiber mode)
    PostAction post = PostAction::None;
    FiberState* postFiber = nullptr;
    Counter* waitCounter = nullptr;
    i32 waitTarget = 0;
    u32 stealSeed = 0;
};

struct State {
    bool initialized = false;
    bool fibers = false;
    u32 workerCount = 1;
    Worker* workers = nullptr;
    LockedQueue<Job> injection[kPriorityCount];
    LockedQueue<Job> mainJobs;
    LockedQueue<Job> ioJobs;
    LockedQueue<FiberState*> ready;
    LockedQueue<FiberState*> mainReady;
    FiberState* fiberStates = nullptr;
    u32 fiberCount = 0;
    u32 fiberAllocated = 0;
    u32 workerAllocated = 0;
    SpinLock freeLock;
    FiberState* freeFibers = nullptr;
    Atomic<i64> outstanding{0};
    u32 signal = 0; // futex word: bumped whenever work appears or a counter changes
    Atomic<u32> sleepers{0};
    Atomic<bool> quit{false};
    bool hasIoThread = false;
    platform::Thread ioThread;
    u32 ioSignal = 0;
};

State g_state;
char g_workerNames[kMaxWorkers][24];

thread_local Worker* t_worker = nullptr;

// Not inlined: a fiber can move between threads, so the thread-local must be read afresh each
// time (a compiler may otherwise keep the address it computed before a switch).
NT_NOINLINE Worker* currentWorker() { return t_worker; }
NT_NOINLINE void setCurrentWorker(Worker* worker) { t_worker = worker; }

// New work: wake one sleeping worker (it wakes the next if more is waiting; see step).
void signalWork() {
    __atomic_fetch_add(&g_state.signal, 1u, __ATOMIC_SEQ_CST);
    if (g_state.sleepers.load() > 0) {
        platform::futexWakeOne(&g_state.signal);
    }
}

bool anyWorkVisible(const Worker& worker) {
    if (!g_state.ready.empty() || (worker.index == 0 && (!g_state.mainReady.empty() || !g_state.mainJobs.empty()))) {
        return true;
    }
    for (u32 p = 0; p < kPriorityCount; ++p) {
        if (!g_state.injection[p].empty()) return true;
        for (u32 w = 0; w < g_state.workerCount; ++w) {
            if (!g_state.workers[w].deques[p].empty()) return true;
        }
    }
    return false;
}

// Waits until work may be available (or `timeout` passes): spins briefly first, since new work
// often arrives within microseconds and waking a sleeping thread costs far more.
void idle(const Worker* worker, f64 timeout) {
    constexpr u32 kSpins = 4000;
    for (u32 i = 0; i < kSpins; ++i) {
        if (!worker || anyWorkVisible(*worker) || g_state.quit.load(MemoryOrder::Relaxed)) {
            break;
        }
        cpuPause();
    }
    const u32 seen = __atomic_load_n(&g_state.signal, __ATOMIC_SEQ_CST);
    if (worker && anyWorkVisible(*worker)) {
        return;
    }
    g_state.sleepers.fetchAdd(1);
    platform::futexWait(&g_state.signal, seen, timeout);
    g_state.sleepers.fetchSub(1);
}

void makeReady(FiberState* fiber) {
    (fiber->job.mainThreadOnly ? g_state.mainReady : g_state.ready).push(fiber);
    signalWork();
}

void finishJob(const Job& job) {
    if (job.counter) {
        job.counter->decrement();
    }
    g_state.outstanding.fetchSub(1);
}

void execute(const Job& job) {
#if NT_ENABLE_PROFILER
    profiler::beginZone(job.name);
#endif
    job.function(job.data);
#if NT_ENABLE_PROFILER
    profiler::endZone();
#endif
    finishJob(job);
}

FiberState* allocateFiber() {
    SpinLockGuard guard(g_state.freeLock);
    FiberState* fiber = g_state.freeFibers;
    if (fiber) {
        g_state.freeFibers = fiber->nextFree;
    }
    return fiber;
}

void releaseFiber(FiberState* fiber) {
    SpinLockGuard guard(g_state.freeLock);
    fiber->nextFree = g_state.freeFibers;
    g_state.freeFibers = fiber;
}

bool takeJob(Worker& worker, Job& job);

void fiberMain(void* user) {
    FiberState* self = static_cast<FiberState*>(user);
    for (;;) {
        execute(self->job);
        Worker* worker = currentWorker();
        // On a worker thread, keep going on this fiber with the next job: no switch, no trip through
        // the fiber pool. Parked fibers that are ready come first, so only chain when there are none.
        // (The main thread always returns to its scheduler, so its own waits stay responsive.)
        Job next;
        if (worker->index != 0 && g_state.ready.empty() && takeJob(*worker, next)) {
            self->job = next;
            continue;
        }
        worker->post = PostAction::Finished;
        worker->postFiber = self;
        platform::switchFiber(self->fiber.context, worker->scheduler);
    }
}

// Runs on the scheduler's stack right after a fiber switched away from it.
void handlePostAction(Worker& worker) {
    FiberState* fiber = worker.postFiber;
    const PostAction action = worker.post;
    worker.post = PostAction::None;
    worker.postFiber = nullptr;
    switch (action) {
    case PostAction::Finished: releaseFiber(fiber); break;
    case PostAction::Yield: makeReady(fiber); break;
    case PostAction::Wait: {
        Counter& counter = *worker.waitCounter;
        bool readyNow = false;
        {
            SpinLockGuard guard(Scheduler::lockOf(counter));
            if (counter.value() <= worker.waitTarget) {
                readyNow = true; // reached while the fiber was switching out
            } else {
                fiber->node = WaitNode{Scheduler::waitersOf(counter), worker.waitTarget, fiber};
                Scheduler::waitersOf(counter) = &fiber->node;
            }
        }
        if (readyNow) {
            makeReady(fiber);
        }
        break;
    }
    case PostAction::None: break;
    }
}

void resume(Worker& worker, FiberState* fiber) {
    worker.current = fiber;
    platform::switchFiber(worker.scheduler, fiber->fiber.context);
    worker.current = nullptr;
    handlePostAction(worker);
}

// Starts a job: on a fiber in fiber mode (false if the pool is exhausted), else inline.
bool run(Worker& worker, const Job& job) {
    if (!g_state.fibers) {
        execute(job);
        return true;
    }
    FiberState* fiber = allocateFiber();
    if (!fiber) {
        // Every fiber is busy (mostly parked in waits): the job waits for one to free up. If all of
        // them wait on jobs that cannot start, nothing progresses: raise JobSystemDesc::fiberCount.
        static Atomic<bool> warned{false};
        if (!warned.exchange(true)) {
            NT_LOG_WARNING("Jobs", "Fiber pool exhausted (%u fibers); jobs are waiting for a free fiber", g_state.fiberCount);
        }
        return false;
    }
    fiber->job = job;
    resume(worker, fiber);
    return true;
}

bool takeJob(Worker& worker, Job& job) {
    const u32 count = g_state.workerCount;
    worker.stealSeed = worker.stealSeed * 1664525u + 1013904223u;
    const u32 start = count > 1 ? (worker.stealSeed >> 16) % count : 0;
    for (u32 p = 0; p < kPriorityCount; ++p) {
        if (worker.deques[p].pop(job) || g_state.injection[p].pop(job)) {
            return true;
        }
        for (u32 k = 0; k < count; ++k) {
            const u32 victim = (start + k) % count;
            if (victim != worker.index && g_state.workers[victim].deques[p].steal(job)) {
                return true;
            }
        }
    }
    return false;
}

// One scheduling decision. `allJobs` false (the main thread in a multi-threaded system calling
// runMainThreadJobs) limits it to main-thread work. Returns true if it ran something.
bool step(Worker& worker, bool allJobs = true) {
    const bool isMain = worker.index == 0;
    FiberState* fiber = nullptr;
    if (isMain && g_state.mainReady.pop(fiber)) {
        resume(worker, fiber);
        return true;
    }
    if (allJobs && g_state.ready.pop(fiber)) {
        resume(worker, fiber);
        return true;
    }
    Job job;
    if (isMain && g_state.mainJobs.pop(job)) {
        if (!run(worker, job)) {
            g_state.mainJobs.push(job);
            return false;
        }
        return true;
    }
    if (allJobs && takeJob(worker, job)) {
        // More waiting and someone asleep: wake the next worker before getting busy.
        if (g_state.sleepers.load(MemoryOrder::Relaxed) > 0 && anyWorkVisible(worker)) {
            signalWork();
        }
        if (!run(worker, job)) {
            g_state.injection[job.priority].push(job); // no free fiber: try again later
            return false;
        }
        return true;
    }
    return false;
}

void workerThread(void* user) {
    Worker& worker = *static_cast<Worker*>(user);
    setCurrentWorker(&worker);
#if NT_ENABLE_PROFILER
    profiler::setThreadName(g_workerNames[worker.index]);
#endif
    while (!g_state.quit.load()) {
        if (!step(worker)) {
            idle(&worker, 0.01);
        }
    }
    setCurrentWorker(nullptr);
}

[[maybe_unused]] void ioThreadMain(void*) { // (not on the Web: IO jobs run on the main thread there)
#if NT_ENABLE_PROFILER
    profiler::setThreadName("Job IO");
#endif
    while (!g_state.quit.load()) {
        Job job;
        if (g_state.ioJobs.pop(job)) {
            execute(job);
            continue;
        }
        const u32 seen = __atomic_load_n(&g_state.ioSignal, __ATOMIC_SEQ_CST);
        if (g_state.ioJobs.empty() && !g_state.quit.load()) {
            platform::futexWait(&g_state.ioSignal, seen, 0.05);
        }
    }
}

Job makeJob(const JobDesc& desc, Counter* counter) {
    return Job{desc.function, desc.data, counter, desc.name ? desc.name : "job", static_cast<u8>(desc.priority), desc.mainThreadOnly};
}

void enqueue(const Job& job) {
    if (job.mainThreadOnly) {
        g_state.mainJobs.push(job);
        return;
    }
    Worker* worker = currentWorker();
    if (!worker || !worker->deques[job.priority].push(job)) {
        g_state.injection[job.priority].push(job);
    }
}

} // namespace

// --- Counter ---------------------------------------------------------------------------------

void Counter::decrement(i32 amount) {
    // The value changes under the lock, and releasing the lock is the last access to this object: whoever
    // sees the final value may destroy the counter, and its destructor takes the lock first.
    WaitNode* resumed = nullptr;
    const u32* const futexWord = Scheduler::futexWordOf(*this);
    bool wakeThreads = false;
    {
        SpinLockGuard guard(m_lock);
        const i32 value = m_value.fetchSub(amount) - amount;
        for (WaitNode** link = &m_waiters; *link;) {
            WaitNode* node = *link;
            if (value <= node->target) {
                *link = node->next;
                node->next = resumed;
                resumed = node;
            } else {
                link = &node->next;
            }
        }
        wakeThreads = m_threadWaiters.load() > 0;
    }
    while (resumed) {
        WaitNode* next = resumed->next;
        makeReady(resumed->fiber);
        resumed = next;
    }
    // Threads sleeping on this counter (not fibers) re-check it.
    if (wakeThreads) {
        platform::futexWakeAll(futexWord); // only the address is used
    }
}

// --- Lifetime --------------------------------------------------------------------------------

bool initialize(const JobSystemDesc& desc) {
    if (g_state.initialized) {
        return false;
    }
    State& s = g_state;
    s.quit.store(false);
    s.outstanding.store(0);

    bool fibers = desc.mode != ExecutionMode::Threads && platform::fibersSupported();
    u32 extraThreads = desc.workerThreads;
    if (extraThreads == kAutomatic) {
        const u32 logical = platform::cpuInfo().logicalProcessors;
        extraThreads = logical > 1 ? logical - 1 : 0;
    }
    if (!platform::threadsSupported()) {
        extraThreads = 0;
    }
    extraThreads = min(extraThreads, kMaxWorkers - 1);
    s.workerCount = extraThreads + 1;

    s.workerAllocated = s.workerCount;
    s.workers = static_cast<Worker*>(heapAllocator().allocate(sizeof(Worker) * s.workerAllocated, alignof(Worker)));
    for (u32 i = 0; i < s.workerCount; ++i) {
        NT_PLACEMENT_NEW(&s.workers[i]) Worker();
        s.workers[i].index = i;
        s.workers[i].stealSeed = 0x9E3779B9u * (i + 1);
        formatString(g_workerNames[i], sizeof(g_workerNames[i]), i == 0 ? "Main" : "Job worker %u", i);
    }

    if (fibers) {
        s.fiberAllocated = desc.fiberCount;
        s.fiberStates = static_cast<FiberState*>(heapAllocator().allocate(sizeof(FiberState) * s.fiberAllocated, alignof(FiberState)));
        s.fiberCount = 0;
        for (u32 i = 0; i < desc.fiberCount; ++i) {
            FiberState* state = NT_PLACEMENT_NEW(&s.fiberStates[i]) FiberState();
            if (!platform::createFiber(state->fiber, &fiberMain, state, desc.fiberStackSize)) {
                break;
            }
            state->nextFree = s.freeFibers;
            s.freeFibers = state;
            ++s.fiberCount;
        }
        fibers = s.fiberCount > 0;
    }
    s.fibers = fibers;
    s.initialized = true;
    setCurrentWorker(&s.workers[0]);

    for (u32 i = 1; i < s.workerCount; ++i) {
        platform::ThreadDesc threadDesc;
        threadDesc.name = g_workerNames[i];
        if (!s.workers[i].thread.start(&workerThread, &s.workers[i], threadDesc)) {
            s.workerCount = i; // run with the workers that started
            break;
        }
    }
#if !NT_PLATFORM_WEB
    if (desc.ioThread && platform::threadsSupported()) {
        platform::ThreadDesc threadDesc;
        threadDesc.name = "Job IO";
        s.hasIoThread = s.ioThread.start(&ioThreadMain, nullptr, threadDesc);
    }
#endif
    return true;
}

void shutdown() {
    State& s = g_state;
    if (!s.initialized) {
        return;
    }
    Worker& main = s.workers[0];
    while (s.outstanding.load() > 0) {
        if (!step(main)) {
            idle(&main, 0.001);
        }
    }
    s.quit.store(true);
    __atomic_fetch_add(&s.signal, 1u, __ATOMIC_SEQ_CST);
    platform::futexWakeAll(&s.signal);
    __atomic_fetch_add(&s.ioSignal, 1u, __ATOMIC_SEQ_CST);
    platform::futexWakeAll(&s.ioSignal);
    for (u32 i = 1; i < s.workerCount; ++i) {
        s.workers[i].thread.join();
    }
    if (s.hasIoThread) {
        s.ioThread.join();
        s.hasIoThread = false;
    }
    for (u32 i = 0; i < s.fiberCount; ++i) {
        platform::destroyFiber(s.fiberStates[i].fiber);
    }
    if (s.fiberStates) {
        heapAllocator().deallocate(s.fiberStates, sizeof(FiberState) * s.fiberAllocated, alignof(FiberState));
    }
    for (u32 i = 0; i < s.workerAllocated; ++i) {
        s.workers[i].~Worker(); // (threads that failed to start are not joinable)
    }
    heapAllocator().deallocate(s.workers, sizeof(Worker) * s.workerAllocated, alignof(Worker));
    for (auto& queue : s.injection) queue.reset();
    s.mainJobs.reset();
    s.ioJobs.reset();
    s.ready.reset();
    s.mainReady.reset();
    s.fiberStates = nullptr;
    s.fiberCount = 0;
    s.freeFibers = nullptr;
    s.workers = nullptr;
    s.workerCount = 1;
    s.fibers = false;
    s.initialized = false;
    setCurrentWorker(nullptr);
}

bool isInitialized() { return g_state.initialized; }
ExecutionMode executionMode() { return g_state.fibers ? ExecutionMode::Fibers : ExecutionMode::Threads; }
u32 workerCount() { return g_state.initialized ? g_state.workerCount : 1; }
bool isSingleThreaded() { return workerCount() == 1; }

// --- Submitting and waiting ------------------------------------------------------------------

void submit(const JobDesc& job, Counter* counter) { submit(&job, 1, counter); }

void submit(const JobDesc* descs, u32 count, Counter* counter) {
    if (count == 0) {
        return;
    }
    if (counter) {
        counter->increment(static_cast<i32>(count));
    }
    if (!g_state.initialized) {
        // No job system: run in place (keeps tools and tests that skip initialize working).
        for (u32 i = 0; i < count; ++i) {
            descs[i].function(descs[i].data);
            if (counter) counter->decrement();
        }
        return;
    }
    g_state.outstanding.fetchAdd(count);
    for (u32 i = 0; i < count; ++i) {
        enqueue(makeJob(descs[i], counter));
    }
    signalWork();
}

void waitForCounter(Counter& counter, i32 target) {
    if (counter.value() <= target) {
        return;
    }
    Worker* worker = currentWorker();
    if (worker && worker->current) {
        // Inside a job fiber: park it until the counter gets there.
        FiberState* self = worker->current;
        worker->post = PostAction::Wait;
        worker->postFiber = self;
        worker->waitCounter = &counter;
        worker->waitTarget = target;
#if NT_ENABLE_PROFILER
        profiler::endZone(); // the job's zone ends here; it may resume on another thread
#endif
        platform::switchFiber(self->fiber.context, worker->scheduler);
#if NT_ENABLE_PROFILER
        profiler::beginZone(self->job.name);
#endif
        return;
    }
    // A thread (the main thread, a thread-mode job, or a thread outside the job system): run
    // other jobs until the counter gets there.
    u32 spins = 0;
    for (;;) {
        if (counter.value() <= target) {
            return;
        }
        if (worker && step(*worker)) {
            spins = 0;
            continue;
        }
        if (++spins < 4000) {
            cpuPause();
            continue;
        }
        // Sleep on the counter itself; a short timeout lets a worker go back to helping with work.
        Atomic<u32>& sleepers = Scheduler::threadWaitersOf(counter);
        sleepers.fetchAdd(1);
        const i32 value = counter.value();
        if (value > target) {
            platform::futexWait(Scheduler::futexWordOf(counter), static_cast<u32>(value), worker ? 0.0005 : 0.01);
        }
        sleepers.fetchSub(1);
        spins = 3000;
    }
}

void yield() {
    Worker* worker = currentWorker();
    if (worker && worker->current) {
        FiberState* self = worker->current;
        worker->post = PostAction::Yield;
        worker->postFiber = self;
#if NT_ENABLE_PROFILER
        profiler::endZone();
#endif
        platform::switchFiber(self->fiber.context, worker->scheduler);
#if NT_ENABLE_PROFILER
        profiler::beginZone(self->job.name);
#endif
        return;
    }
    platform::yieldThread();
}

void runMainThreadJobs() {
    Worker* worker = currentWorker();
    if (!g_state.initialized || !worker || worker->index != 0) {
        return;
    }
    const bool allJobs = g_state.workerCount == 1;
    // Bounded, so jobs that keep submitting more cannot hold the frame forever.
    for (u32 i = 0; i < 100000 && step(*worker, allJobs); ++i) {
    }
}

u32 currentWorkerIndex() {
    Worker* worker = currentWorker();
    return worker ? worker->index : kMaxU32;
}

bool onMainThread() { return currentWorkerIndex() == 0; }

void submitIo(const JobDesc& desc, Counter* counter) {
    if (!g_state.initialized || !g_state.hasIoThread) {
        JobDesc mainDesc = desc;
        mainDesc.mainThreadOnly = true;
        submit(mainDesc, counter);
        return;
    }
    if (counter) {
        counter->increment();
    }
    g_state.outstanding.fetchAdd(1);
    g_state.ioJobs.push(makeJob(desc, counter));
    __atomic_fetch_add(&g_state.ioSignal, 1u, __ATOMIC_SEQ_CST);
    platform::futexWakeOne(&g_state.ioSignal);
}

// --- Parallel-for ----------------------------------------------------------------------------

namespace detail {

namespace {
void runBatch(void* data) {
    const ForBatch& batch = *static_cast<const ForBatch*>(data);
    batch.invoke(batch.body, batch.begin, batch.end);
}
} // namespace

void parallelForImpl(u32 count, u32 batchSize, void (*invoke)(void*, u32, u32), void* body, Priority priority,
                     const char* name) {
    if (count == 0) {
        return;
    }
    if (batchSize == 0) {
        // About four batches per worker, for balance when batches take different times.
        batchSize = max(1u, count / (workerCount() * 4));
    }
    const u32 batches = (count + batchSize - 1) / batchSize;
    if (batches == 1 || !g_state.initialized) {
        invoke(body, 0, count);
        return;
    }
    Array<ForBatch> storage;
    storage.resize(batches);
    for (u32 i = 0; i < batches; ++i) {
        storage[i] = ForBatch{invoke, body, i * batchSize, min(count, (i + 1) * batchSize)};
    }
    Counter counter;
    // Submit all but the first batch in chunks; the caller runs the first one meanwhile.
    JobDesc descs[64];
    for (u32 i = 1; i < batches;) {
        u32 n = 0;
        for (; n < 64 && i < batches; ++n, ++i) {
            descs[n] = JobDesc{&runBatch, &storage[i], name, priority, false};
        }
        submit(descs, n, &counter);
    }
    invoke(body, storage[0].begin, storage[0].end);
    waitForCounter(counter);
}

} // namespace detail

// --- JobMutex --------------------------------------------------------------------------------

bool JobMutex::tryLock() {
    u32 expected = 0;
    return m_locked.compareExchange(expected, 1u, MemoryOrder::Acquire);
}

void JobMutex::lock() {
    for (u32 i = 0; i < 64; ++i) {
        if (tryLock()) return;
        cpuPause();
    }
    while (!tryLock()) {
        yield(); // let the holder (or other work) run instead of blocking this thread
    }
}

void JobMutex::unlock() { m_locked.store(0u, MemoryOrder::Release); }

} // namespace nt::jobs
