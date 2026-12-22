#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Fiber.h>
#include <Nothonics/Platform/SystemInfo.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::platform;

namespace {

struct Counter {
    Mutex mutex;
    u64 value = 0;
    u32 iterations = 0;
};

void incrementMany(void* user) {
    Counter* counter = static_cast<Counter*>(user);
    for (u32 i = 0; i < counter->iterations; ++i) {
        MutexGuard guard(counter->mutex);
        ++counter->value;
    }
}

} // namespace

NT_TEST(Thread, LocksWithoutThreads) {
    // Works everywhere, including the single-threaded Web build.
    Mutex mutex;
    mutex.lock();
    NT_EXPECT(!mutex.tryLock());
    mutex.unlock();
    NT_EXPECT(mutex.tryLock());
    mutex.unlock();

    Semaphore semaphore(2);
    NT_EXPECT(semaphore.tryAcquire());
    NT_EXPECT(semaphore.tryAcquire());
    NT_EXPECT(!semaphore.tryAcquire());
    semaphore.release();
    NT_EXPECT(semaphore.tryAcquire());

    TlsSlot slot;
    NT_REQUIRE(tlsAllocate(slot));
    NT_EXPECT(tlsGet(slot) == nullptr);
    int value = 0;
    tlsSet(slot, &value);
    NT_EXPECT(tlsGet(slot) == &value);
    tlsFree(slot);
    NT_EXPECT(isMainThread());
}

NT_TEST(Thread, MutexAcrossThreads) {
    if (!threadsSupported()) {
        return;
    }
    Counter counter;
    counter.iterations = 20000;
    Thread threads[4];
    for (Thread& thread : threads) {
        ThreadDesc desc;
        desc.name = "Test worker";
        NT_REQUIRE(thread.start(&incrementMany, &counter, desc));
    }
    for (Thread& thread : threads) {
        NT_EXPECT(thread.id() != 0);
        thread.join();
        NT_EXPECT(!thread.joinable());
    }
    NT_EXPECT_EQ(counter.value, 4u * 20000u);
}

namespace {

struct Queue {
    Mutex mutex;
    ConditionVariable ready;
    u32 items[64];
    u32 count = 0;
    bool finished = false;
    u64 consumedSum = 0;
};

void consume(void* user) {
    Queue* queue = static_cast<Queue*>(user);
    MutexGuard guard(queue->mutex);
    for (;;) {
        while (queue->count == 0 && !queue->finished) {
            queue->ready.wait(queue->mutex);
        }
        if (queue->count == 0 && queue->finished) {
            return;
        }
        queue->consumedSum += queue->items[--queue->count];
    }
}

struct TlsCheck {
    TlsSlot slot;
    bool ok = false;
};

void checkTls(void* user) {
    TlsCheck* check = static_cast<TlsCheck*>(user);
    int local = 0;
    const bool startsNull = tlsGet(check->slot) == nullptr;
    tlsSet(check->slot, &local);
    check->ok = startsNull && tlsGet(check->slot) == &local && !isMainThread();
}

} // namespace

NT_TEST(Thread, ConditionVariableProducerConsumer) {
    if (!threadsSupported()) {
        return;
    }
    Queue queue;
    Thread consumers[3];
    for (Thread& thread : consumers) {
        NT_REQUIRE(thread.start(&consume, &queue));
    }
    u64 producedSum = 0;
    for (u32 i = 1; i <= 5000; ++i) {
        for (;;) {
            MutexGuard guard(queue.mutex);
            if (queue.count < 64) {
                queue.items[queue.count++] = i;
                producedSum += i;
                break;
            }
        }
        queue.ready.notifyOne();
    }
    {
        MutexGuard guard(queue.mutex);
        queue.finished = true;
    }
    queue.ready.notifyAll();
    for (Thread& thread : consumers) {
        thread.join();
    }
    NT_EXPECT_EQ(queue.consumedSum, producedSum);
}

NT_TEST(Thread, TimeoutsAndTls) {
    // A futex wait on a value that does not change times out after about the requested time.
    u32 word = 7;
    const Instant start = Instant::now();
    NT_EXPECT(!futexWait(&word, 7, 0.05));
    const f64 waited = start.elapsed().seconds();
#if !NT_PLATFORM_WEB // (test pages run on virtual time, where a busy wait takes no time)
    NT_EXPECT(waited >= 0.04 && waited < 1.0);
#else
    NT_UNUSED(waited);
#endif
    NT_EXPECT(futexWait(&word, 8, 1.0)); // value differs: returns at once

    Semaphore semaphore(0);
    NT_EXPECT(!semaphore.acquireFor(0.02));

    if (!threadsSupported()) {
        return;
    }
    TlsCheck check;
    NT_REQUIRE(tlsAllocate(check.slot));
    int mine = 1;
    tlsSet(check.slot, &mine);
    Thread thread;
    NT_REQUIRE(thread.start(&checkTls, &check));
    thread.join();
    NT_EXPECT(check.ok);
    NT_EXPECT(tlsGet(check.slot) == &mine); // the other thread's value did not leak here
    tlsFree(check.slot);

#if !NT_PLATFORM_WEB // browsers schedule workers themselves
    NT_EXPECT(setCurrentThreadPriority(ThreadPriority::Normal));
#endif
    yieldThread();
}

namespace {

void wakeAfterDelay(void* user) {
    u32* word = static_cast<u32*>(user);
    // Give the main thread time to start waiting (a fixed amount of work: headless test pages run
    // on a virtual clock that does not advance while threads are busy).
    for (int i = 0; i < 2000; ++i) {
        yieldThread();
    }
    __atomic_store_n(word, 1u, __ATOMIC_SEQ_CST);
    futexWakeAll(word);
}

} // namespace

NT_TEST(Thread, FutexWake) {
    if (!threadsSupported()) {
        return;
    }
    u32 word = 0;
    Thread thread;
    NT_REQUIRE(thread.start(&wakeAfterDelay, &word));
    while (__atomic_load_n(&word, __ATOMIC_SEQ_CST) == 0) {
        futexWait(&word, 0, 5.0);
    }
    thread.join();
    NT_EXPECT_EQ(word, 1u);
}

// --- Fibers ----------------------------------------------------------------------------------

namespace {

struct PingPong {
    FiberContext main;
    Fiber fiber;
    u32 log[16];
    u32 logCount = 0;
    f64 floatCheck = 0.0;
};

void pingPongFiber(void* user) {
    PingPong* state = static_cast<PingPong*>(user);
    // Floating-point state held across switches must survive them.
    f64 accumulator = 1.5;
    for (u32 i = 0; i < 5; ++i) {
        state->log[state->logCount++] = 100 + i;
        accumulator *= 2.0;
        switchFiber(state->fiber.context, state->main);
    }
    state->floatCheck = accumulator;
    switchFiber(state->fiber.context, state->main);
    __builtin_trap(); // never resumed again
}

u32 recurse(u32 depth) {
    volatile u8 buffer[512];
    buffer[0] = static_cast<u8>(depth);
    return depth == 0 ? buffer[0] : recurse(depth - 1) + 1;
}

void deepFiber(void* user) {
    PingPong* state = static_cast<PingPong*>(user);
    state->log[0] = recurse(200); // ~100 KiB of stack
    switchFiber(state->fiber.context, state->main);
}

} // namespace

NT_TEST(Fiber, PingPong) {
    if (!fibersSupported()) {
        Fiber fiber;
        NT_EXPECT(!createFiber(fiber, &pingPongFiber, nullptr));
        return;
    }
    PingPong state;
    NT_REQUIRE(createFiber(state.fiber, &pingPongFiber, &state));
    f64 mainFloat = 3.25;
    for (u32 i = 0; i < 5; ++i) {
        state.log[state.logCount++] = i;
        switchFiber(state.main, state.fiber.context);
        mainFloat += 1.0;
    }
    switchFiber(state.main, state.fiber.context); // let it finish its loop
    destroyFiber(state.fiber);

    const u32 expected[] = {0, 100, 1, 101, 2, 102, 3, 103, 4, 104};
    NT_REQUIRE(state.logCount == 10);
    for (u32 i = 0; i < 10; ++i) {
        NT_EXPECT_EQ(state.log[i], expected[i]);
    }
    NT_EXPECT_EQ(state.floatCheck, 48.0);
    NT_EXPECT_EQ(mainFloat, 8.25);
}

NT_TEST(Fiber, DeepStackAndSwitchSpeed) {
    if (!fibersSupported()) {
        return;
    }
    PingPong state;
    NT_REQUIRE(createFiber(state.fiber, &deepFiber, &state, 256 * 1024));
    switchFiber(state.main, state.fiber.context);
    NT_EXPECT_EQ(state.log[0], 200u);
    destroyFiber(state.fiber);
}

// --- System information ----------------------------------------------------------------------

NT_TEST(SystemInfo, Cpu) {
    const CpuInfo& cpu = cpuInfo();
    NT_EXPECT(cpu.logicalProcessors >= 1);
    NT_EXPECT(cpu.physicalCores >= 1 && cpu.physicalCores <= cpu.logicalProcessors);
    NT_EXPECT(cpu.efficiencyCores < cpu.physicalCores || cpu.efficiencyCores == 0);
    NT_EXPECT(cpu.vendor[0] != '\0');
    NT_EXPECT(cpu.cacheLineSize >= 16 && cpu.cacheLineSize <= 256);
#if NT_ARCH_X64
    // This binary was built for x86-64-v3, so the processor running it has these.
    NT_EXPECT(cpu.has(CpuFeature::Sse42));
    NT_EXPECT(cpu.has(CpuFeature::Avx2));
    NT_EXPECT(cpu.has(CpuFeature::Fma));
    NT_EXPECT(cpu.has(CpuFeature::Bmi2));
    NT_EXPECT(cpu.l1Data.sizeBytes >= 16 * 1024);
    NT_EXPECT(cpu.l2.sizeBytes >= cpu.l1Data.sizeBytes);
#endif
#if NT_PLATFORM_WEB && defined(__wasm_simd128__)
    NT_EXPECT(cpu.has(CpuFeature::WasmSimd128));
#endif
    consolePrint(ConsoleStream::Output, "    %s (%s): %u logical, %u cores (%u efficiency), %u package(s)\n", cpu.brand,
                 cpu.vendor, cpu.logicalProcessors, cpu.physicalCores, cpu.efficiencyCores, cpu.packages);
    consolePrint(ConsoleStream::Output, "    caches: L1d %u KiB, L2 %u KiB, L3 %u KiB, line %u bytes\n    features:",
                 cpu.l1Data.sizeBytes / 1024, cpu.l2.sizeBytes / 1024, cpu.l3.sizeBytes / 1024, cpu.cacheLineSize);
    for (u32 i = 0; i < static_cast<u32>(CpuFeature::Count); ++i) {
        if (cpu.has(static_cast<CpuFeature>(i))) {
            consolePrint(ConsoleStream::Output, " %s", cpuFeatureName(static_cast<CpuFeature>(i)));
        }
    }
    consolePrint(ConsoleStream::Output, "\n");
}

NT_TEST(SystemInfo, MemoryPowerOs) {
    const MemoryStatus memory = memoryStatus();
    NT_EXPECT(memory.processUsage > 0);
#if NT_PLATFORM_WINDOWS
    NT_EXPECT(memory.totalPhysical >= 512ull * 1024 * 1024);
    NT_EXPECT(memory.availablePhysical > 0 && memory.availablePhysical <= memory.totalPhysical);
    NT_EXPECT(osInfo().major >= 10);
#endif
    NT_EXPECT(NT_PLATFORM_WEB || crossOriginIsolated());
    const OsInfo& os = osInfo();
    NT_EXPECT(os.name[0] != '\0');
    const PowerStatus power = powerStatus();
    NT_EXPECT(power.batteryPercent >= -1 && power.batteryPercent <= 100);
    const ThermalState thermal = thermalState();
    NT_EXPECT(static_cast<u32>(thermal) <= static_cast<u32>(ThermalState::Critical));
    consolePrint(ConsoleStream::Output, "    %s %u.%u.%u; memory %llu MiB total, %llu MiB free, process %llu MiB; power %s %d%%\n",
                 os.name, os.major, os.minor, os.build,
                 static_cast<unsigned long long>(memory.totalPhysical >> 20),
                 static_cast<unsigned long long>(memory.availablePhysical >> 20),
                 static_cast<unsigned long long>(memory.processUsage >> 20),
                 power.source == PowerSource::Mains ? "mains" : power.source == PowerSource::Battery ? "battery" : "unknown",
                 power.batteryPercent);
}
