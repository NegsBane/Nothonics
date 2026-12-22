#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Jobs/TaskGraph.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::jobs;
using bench::doNotOptimize;

namespace {

void empty(void*) {}

// Submits and waits for batches of empty jobs: the scheduling cost per job.
void emptyJobs(bench::State& state, ExecutionMode mode) {
    JobSystemDesc desc;
    desc.mode = mode;
    initialize(desc);
    JobDesc jobs[256];
    for (JobDesc& job : jobs) job = JobDesc{&empty, nullptr, "empty"};
    while (state.keepRunning()) {
        Counter counter;
        submit(jobs, 256, &counter);
        waitForCounter(counter);
    }
    shutdown();
    state.setItemsProcessed(256);
}

void squareRoots(bench::State& state, bool parallel) {
    constexpr u32 kCount = 1 << 20;
    static f32 values[kCount];
    if (parallel) initialize();
    while (state.keepRunning()) {
        auto body = [](u32 begin, u32 end) {
            for (u32 i = begin; i < end; ++i) values[i] = __builtin_sqrtf(static_cast<f32>(i)) * 1.5f + 0.25f;
        };
        if (parallel) {
            parallelFor(kCount, 0, body);
        } else {
            body(0, kCount);
        }
        doNotOptimize(values);
    }
    if (parallel) shutdown();
    state.setItemsProcessed(kCount);
}

} // namespace

NT_BENCHMARK(Jobs, EmptyJobsFibers) { emptyJobs(state, ExecutionMode::Fibers); }
NT_BENCHMARK(Jobs, EmptyJobsThreads) { emptyJobs(state, ExecutionMode::Threads); }
NT_BENCHMARK(Jobs, SquareRootsSerial) { squareRoots(state, false); }
NT_BENCHMARK(Jobs, SquareRootsParallelFor) { squareRoots(state, true); }

NT_BENCHMARK(Jobs, TaskGraphDiamondRun) {
    initialize();
    TaskGraph graph;
    const auto a = graph.add({&empty, nullptr, "A"});
    const auto b = graph.add({&empty, nullptr, "B"});
    const auto c = graph.add({&empty, nullptr, "C"});
    const auto d = graph.add({&empty, nullptr, "D"});
    graph.precede(a, b);
    graph.precede(a, c);
    graph.precede(b, d);
    graph.precede(c, d);
    while (state.keepRunning()) {
        graph.run();
        graph.wait();
    }
    shutdown();
    state.setItemsProcessed(4);
}
