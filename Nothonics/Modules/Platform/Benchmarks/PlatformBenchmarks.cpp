#include <Nothonics/Platform/Fiber.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::platform;
using bench::doNotOptimize;

namespace {
FiberContext g_mainContext;
Fiber g_fiber;

void bounce(void*) {
    for (;;) {
        switchFiber(g_fiber.context, g_mainContext);
    }
}
} // namespace

// A switch to the fiber and back (two context switches).
NT_BENCHMARK(Fiber, SwitchRoundTrip) {
    if (!fibersSupported() || !createFiber(g_fiber, &bounce, nullptr)) {
        while (state.keepRunning()) {
        }
        return;
    }
    while (state.keepRunning()) {
        switchFiber(g_mainContext, g_fiber.context);
    }
    destroyFiber(g_fiber);
    state.setItemsProcessed(2);
}

NT_BENCHMARK(Thread, MutexUncontended) {
    Mutex mutex;
    u64 counter = 0;
    while (state.keepRunning()) {
        mutex.lock();
        ++counter;
        mutex.unlock();
    }
    doNotOptimize(counter);
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Time, Ticks) {
    u64 total = 0;
    while (state.keepRunning()) {
        total += ticks();
    }
    doNotOptimize(total);
    state.setItemsProcessed(1);
}

NT_BENCHMARK(Path, Normalize) {
    while (state.keepRunning()) {
        String normalized = pathNormalize("assets/./textures/../models\\hero/hero.mesh");
        doNotOptimize(normalized);
    }
    state.setItemsProcessed(1);
}
