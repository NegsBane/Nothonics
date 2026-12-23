#include <Nothonics/Core/Profiler.h>
#include <Nothonics/Jobs/FramePipeline.h>
#include <Nothonics/Jobs/Io.h>
#include <Nothonics/Jobs/TaskGraph.h>
#include <Nothonics/Platform/Fiber.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Platform/Thread.h>
#include <Nothonics/Platform/Time.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::jobs;

namespace {

struct Config {
    const char* name;
    JobSystemDesc desc;
};

// Every test runs in each execution mode the platform supports (on the single-threaded Web they
// all become single-threaded, thread mode).
Config configurations(u32 index) {
    Config config{"", {}};
    switch (index) {
    case 0: config.name = "fibers, 4 threads"; config.desc.mode = ExecutionMode::Fibers; config.desc.workerThreads = 3; break;
    case 1: config.name = "threads, 4 threads"; config.desc.mode = ExecutionMode::Threads; config.desc.workerThreads = 3; break;
    case 2: config.name = "fibers, single-threaded"; config.desc.mode = ExecutionMode::Fibers; config.desc.workerThreads = 0; break;
    default: config.name = "threads, single-threaded"; config.desc.mode = ExecutionMode::Threads; config.desc.workerThreads = 0; break;
    }
    return config;
}
constexpr u32 kConfigurations = 4;

template <typename Body>
void forEachConfiguration(test::Context& ntTestContext, Body&& body) {
    for (u32 i = 0; i < kConfigurations; ++i) {
        const Config config = configurations(i);
        NT_REQUIRE(initialize(config.desc));
        body(config);
        shutdown();
        NT_EXPECT(!isInitialized());
    }
}

// A fixed amount of work.
void spin(u32 iterations) {
    volatile u32 sink = 0;
    for (u32 i = 0; i < iterations; ++i) sink = sink + i;
}

// --- Jobs used by the tests --------------------------------------------------------------------

void increment(void* data) { static_cast<Atomic<u32>*>(data)->fetchAdd(1); }

struct TreeNode {
    u32 depth;
    u64 leaves;
};

// Each node spawns two children and waits for them: exercises waits inside jobs.
void tree(void* data) {
    TreeNode& node = *static_cast<TreeNode*>(data);
    if (node.depth == 0) {
        node.leaves = 1;
        return;
    }
    TreeNode children[2] = {{node.depth - 1, 0}, {node.depth - 1, 0}};
    Counter counter;
    const JobDesc jobs[2] = {{&tree, &children[0], "tree"}, {&tree, &children[1], "tree"}};
    submit(jobs, 2, &counter);
    waitForCounter(counter);
    node.leaves = children[0].leaves + children[1].leaves;
}

} // namespace

NT_TEST(Jobs, WithoutInitializeRunsInPlace) {
    Atomic<u32> count{0};
    Counter counter;
    submit({&increment, &count}, &counter);
    NT_EXPECT_EQ(count.load(), 1u);
    NT_EXPECT_EQ(counter.value(), 0);
    u64 sum = 0;
    parallelFor(100, 10, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) sum += i;
    });
    NT_EXPECT_EQ(sum, 4950u);
}

NT_TEST(Jobs, ManyJobsAndModes) {
    forEachConfiguration(ntTestContext, [&](const Config& config) {
        NT_EXPECT(isInitialized());
        NT_EXPECT(onMainThread());
        if (platform::fibersSupported() && config.desc.mode == ExecutionMode::Fibers) {
            NT_EXPECT(executionMode() == ExecutionMode::Fibers);
        } else {
            NT_EXPECT(executionMode() == ExecutionMode::Threads);
        }
        if (config.desc.workerThreads == 0) {
            NT_EXPECT(isSingleThreaded());
        }
        Atomic<u32> count{0};
        Counter counter;
        for (u32 i = 0; i < 10000; ++i) {
            submit({&increment, &count, "increment"}, &counter);
        }
        waitForCounter(counter);
        NT_EXPECT_EQ(count.load(), 10000u);
        NT_EXPECT_EQ(counter.value(), 0);
    });
}

NT_TEST(Jobs, NestedWaits) {
    forEachConfiguration(ntTestContext, [&](const Config&) {
        TreeNode root{7, 0}; // 255 jobs, up to 127 of them waiting at once
        Counter counter;
        submit({&tree, &root, "tree"}, &counter);
        waitForCounter(counter);
        NT_EXPECT_EQ(root.leaves, 128u);
    });
}

namespace {
struct OrderLog {
    Atomic<u32> next{0};
    char order[8] = {};
};
OrderLog* g_order = nullptr;
void logHigh(void*) { g_order->order[g_order->next.fetchAdd(1)] = 'H'; }
void logNormal(void*) { g_order->order[g_order->next.fetchAdd(1)] = 'N'; }
void logLow(void*) { g_order->order[g_order->next.fetchAdd(1)] = 'L'; }
} // namespace

NT_TEST(Jobs, Priorities) {
    // Single-threaded, so nothing runs until the main thread asks.
    JobSystemDesc desc;
    desc.workerThreads = 0;
    NT_REQUIRE(initialize(desc));
    OrderLog log;
    g_order = &log;
    Counter counter;
    submit({&logLow, nullptr, "low", Priority::Low}, &counter);
    submit({&logNormal, nullptr, "normal", Priority::Normal}, &counter);
    submit({&logHigh, nullptr, "high", Priority::High}, &counter);
    submit({&logLow, nullptr, "low", Priority::Low}, &counter);
    submit({&logHigh, nullptr, "high", Priority::High}, &counter);
    NT_EXPECT_EQ(counter.value(), 5);
    runMainThreadJobs();
    NT_EXPECT_EQ(counter.value(), 0);
    NT_EXPECT(StringView(log.order, 5) == "HHNLL");
    shutdown();
}

namespace {
struct StealTest {
    Atomic<u64> workersSeen{0};
    Counter inner;
};
void recordWorker(void* data) {
    StealTest& test = *static_cast<StealTest*>(data);
    spin(20000);
    test.workersSeen.fetchOr(1ull << currentWorkerIndex());
}
void spawnFromOneThread(void* data) {
    StealTest& test = *static_cast<StealTest*>(data);
    for (u32 i = 0; i < 500; ++i) {
        submit({&recordWorker, &test, "stolen"}, &test.inner); // all into this thread's deque
    }
    waitForCounter(test.inner);
}
} // namespace

NT_TEST(Jobs, WorkStealing) {
    forEachConfiguration(ntTestContext, [&](const Config& config) {
        // One round is shorter than a time slice: on a busy machine the others may not get to run at all, for many rounds.
        const bool canSteal = config.desc.workerThreads > 0 && workerCount() > 1;
        u32 distinct = 0;
        const Instant start = Instant::now();
        while (distinct == 0 || (canSteal && distinct < 2 && start.elapsed().seconds() < 10.0)) {
            StealTest test;
            Counter counter;
            submit({&spawnFromOneThread, &test, "spawner"}, &counter);
            waitForCounter(counter);
            distinct = static_cast<u32>(__builtin_popcountll(test.workersSeen.load()));
        }
        if (canSteal) {
            NT_EXPECT(distinct > 1); // others stole from the spawning thread's queue
        } else {
            NT_EXPECT_EQ(distinct, 1u);
        }
    });
}

NT_TEST(Jobs, ParallelFor) {
    forEachConfiguration(ntTestContext, [&](const Config&) {
        constexpr u32 kCount = 1000000;
        Atomic<u64> sum{0};
        parallelFor(kCount, 0, [&](u32 begin, u32 end) {
            u64 partial = 0;
            for (u32 i = begin; i < end; ++i) partial += i;
            sum.fetchAdd(partial);
        });
        NT_EXPECT_EQ(sum.load(), static_cast<u64>(kCount) * (kCount - 1) / 2);
        u32 calls = 0;
        parallelFor(5, 100, [&](u32 begin, u32 end) {
            ++calls;
            NT_EXPECT(begin == 0 && end == 5);
        });
        NT_EXPECT_EQ(calls, 1u);
    });
}

namespace {
struct GraphLog {
    Atomic<u32> sequence{0};
    u32 at[4] = {};
};
GraphLog* g_graph = nullptr;
template <u32 Index>
void graphTask(void*) {
    spin(5000);
    g_graph->at[Index] = g_graph->sequence.fetchAdd(1);
}
} // namespace

NT_TEST(Jobs, TaskGraph) {
    forEachConfiguration(ntTestContext, [&](const Config&) {
        GraphLog log;
        g_graph = &log;
        TaskGraph graph;
        const auto a = graph.add({&graphTask<0>, nullptr, "A"});
        const auto b = graph.add({&graphTask<1>, nullptr, "B"});
        const auto c = graph.add({&graphTask<2>, nullptr, "C"});
        const auto d = graph.add({&graphTask<3>, nullptr, "D", Priority::High, true}); // on the main thread
        graph.precede(a, b);
        graph.precede(a, c);
        graph.precede(b, d);
        graph.precede(c, d);
        NT_EXPECT(graph.validate());
        for (u32 run = 0; run < 3; ++run) { // reusable
            log.sequence.store(0);
            graph.run();
            graph.wait();
            NT_EXPECT(!graph.running());
            NT_EXPECT(log.at[0] < log.at[1] && log.at[0] < log.at[2]);
            NT_EXPECT(log.at[1] < log.at[3] && log.at[2] < log.at[3]);
            NT_EXPECT_EQ(log.at[0], 0u);
            NT_EXPECT_EQ(log.at[3], 3u);
        }
        TaskGraph cyclic;
        const auto x = cyclic.add({&graphTask<0>, nullptr, "X"});
        const auto y = cyclic.add({&graphTask<1>, nullptr, "Y"});
        cyclic.precede(x, y);
        cyclic.precede(y, x);
        NT_EXPECT(!cyclic.validate());
    });
}

namespace {
struct MainTest {
    bool ranOnMain = false;
    bool workerSawResult = false;
};
void onMain(void* data) { static_cast<MainTest*>(data)->ranOnMain = onMainThread(); }
void submitsMainJob(void* data) {
    MainTest& test = *static_cast<MainTest*>(data);
    Counter counter;
    submit({&onMain, &test, "main only", Priority::Normal, true}, &counter);
    waitForCounter(counter);
    test.workerSawResult = test.ranOnMain;
}
} // namespace

NT_TEST(Jobs, MainThreadOnly) {
    forEachConfiguration(ntTestContext, [&](const Config&) {
        MainTest test;
        Counter counter;
        submit({&submitsMainJob, &test, "submitter"}, &counter);
        waitForCounter(counter); // the main thread runs the main-only job while it waits
        NT_EXPECT(test.ranOnMain);
        NT_EXPECT(test.workerSawResult);
    });
}

namespace {
struct IoProbe {
    u32 worker = 0;
};
void probeIo(void* data) { static_cast<IoProbe*>(data)->worker = currentWorkerIndex(); }
} // namespace

NT_TEST(Jobs, IoThread) {
    String temp;
    platform::knownFolderPath(platform::KnownFolder::Temp, temp);
    const String path = platform::pathJoin(temp, "nothonics-jobs-io.bin");
    NT_REQUIRE(platform::writeFile(path.cStr(), "loaded on the IO thread", 23) == platform::FileError::None);
    forEachConfiguration(ntTestContext, [&](const Config&) {
        FileLoad load;
        load.path = path;
        IoProbe probe;
        Counter counter;
        loadFile(load, &counter);
        submitIo({&probeIo, &probe, "probe"}, &counter);
        waitForCounter(counter);
        NT_EXPECT(load.error == platform::FileError::None);
        NT_EXPECT(StringView(reinterpret_cast<const char*>(load.data.data()), load.data.size()) == "loaded on the IO thread");
#if NT_PLATFORM_WEB
        NT_EXPECT_EQ(probe.worker, 0u); // the Web runs IO jobs on the main thread
#else
        NT_EXPECT_EQ(probe.worker, kMaxU32); // the IO thread is not a worker
#endif
    });
    platform::deleteFile(path.cStr());
}

namespace {
struct MutexTest {
    JobMutex mutex;
    u32 value = 0; // not atomic: protected by the mutex
};
void lockedIncrement(void* data) {
    MutexTest& test = *static_cast<MutexTest*>(data);
    JobMutexGuard guard(test.mutex);
    const u32 read = test.value;
    yield(); // hold the lock across a yield: others must wait without blocking their threads
    test.value = read + 1;
}
} // namespace

NT_TEST(Jobs, JobMutexAndEvent) {
    forEachConfiguration(ntTestContext, [&](const Config&) {
        MutexTest test;
        Counter counter;
        for (u32 i = 0; i < 300; ++i) {
            submit({&lockedIncrement, &test, "locked"}, &counter);
        }
        waitForCounter(counter);
        NT_EXPECT_EQ(test.value, 300u);

        JobEvent event;
        NT_EXPECT(!event.signaled());
        submit({[](void* e) { static_cast<JobEvent*>(e)->signal(); }, &event, "signal"});
        event.wait();
        NT_EXPECT(event.signaled());
    });
}

namespace {
struct PipelineLog {
    Atomic<u32> sequence{0};
    u32 start[2][8] = {};
    u32 end[2][8] = {};
    bool renderOnMain = true;
};
void simulateStage(void* user, u64 frame) {
    PipelineLog& log = *static_cast<PipelineLog*>(user);
    log.start[0][frame] = log.sequence.fetchAdd(1);
    spin(200000);
    log.end[0][frame] = log.sequence.fetchAdd(1);
}
void renderStage(void* user, u64 frame) {
    PipelineLog& log = *static_cast<PipelineLog*>(user);
    log.start[1][frame] = log.sequence.fetchAdd(1);
    log.renderOnMain = log.renderOnMain && onMainThread();
    spin(200000);
    log.end[1][frame] = log.sequence.fetchAdd(1);
}
} // namespace

NT_TEST(Jobs, FramePipeline) {
    forEachConfiguration(ntTestContext, [&](const Config& config) {
        // Whether two frames overlap depends on the scheduler of a busy machine: one run must, within a time that is
        // long enough for the workers to get their turn.
        const bool canOverlap = config.desc.workerThreads > 0 && workerCount() > 1;
        bool overlapped = false;
        const Instant start = Instant::now();
        for (u32 attempt = 0; attempt == 0 || (canOverlap && !overlapped && start.elapsed().seconds() < 10.0); ++attempt) {
            if (attempt > 0) platform::sleepSeconds(0.001);
            PipelineLog log;
            {
                FramePipeline pipeline(2);
                pipeline.addStage("simulate", &simulateStage, &log);
                pipeline.addStage("render", &renderStage, &log, true);
                for (u32 i = 0; i < 8; ++i) {
                    NT_EXPECT_EQ(pipeline.beginFrame(), static_cast<u64>(i));
                }
                pipeline.flush();
                NT_EXPECT_EQ(pipeline.framesStarted(), 8u);
            }
            for (u32 f = 0; f < 8; ++f) {
                NT_EXPECT(log.start[1][f] > log.end[0][f]); // stages in order within a frame
                if (f > 0) {
                    NT_EXPECT(log.start[0][f] > log.end[0][f - 1]); // each stage sees frames in order
                    NT_EXPECT(log.start[1][f] > log.end[1][f - 1]);
                }
                if (f + 1 < 8 && log.start[0][f + 1] < log.end[1][f]) {
                    overlapped = true; // frame f+1 simulated while frame f rendered
                }
            }
            NT_EXPECT(log.renderOnMain);
        }
        if (canOverlap) NT_EXPECT(overlapped);
    });
}

#if NT_ENABLE_PROFILER
namespace {
void profiledJob(void* onWorker) {
    if (currentWorkerIndex() != 0) static_cast<Atomic<u32>*>(onWorker)->store(1);
    spin(20000);
}
} // namespace

NT_TEST(Jobs, ProfilerZones) {
    JobSystemDesc desc;
    desc.workerThreads = 3;
    NT_REQUIRE(initialize(desc));
    profiler::startCapture();
    Atomic<u32> onWorker{0};
    Counter counter;
    for (u32 i = 0; i < 200; ++i) {
        submit({&profiledJob, &onWorker, "profiled job"}, &counter);
    }
    // On a busy computer this thread could do all the jobs before a worker wakes up.
    for (u32 i = 0; i < 5000 && platform::threadsSupported() && onWorker.load() == 0; ++i) platform::sleepSeconds(0.001);
    waitForCounter(counter);
    shutdown();
    const profiler::Capture capture = profiler::stopCapture();
    u64 zones = 0;
    for (const profiler::ZoneStatistics& zone : capture.zoneStatistics()) {
        if (zone.name == "profiled job") zones = zone.count;
    }
    NT_EXPECT_EQ(zones, 200u);
    bool namedWorker = false;
    for (const profiler::CaptureThread& thread : capture.threads) {
        namedWorker = namedWorker || thread.name.view().substr(0, 10) == "Job worker";
    }
    NT_EXPECT(namedWorker || !platform::threadsSupported());
}
#endif

namespace {
struct Stress {
    Atomic<u32> completed{0};
    JobMutex mutex;
    u32 guarded = 0;
};
struct StressJob {
    Stress* stress;
    u32 seed;
    u32 depth;
};
void stressJob(void* data) {
    StressJob& self = *static_cast<StressJob*>(data);
    u32 state = self.seed * 2654435761u + 1;
    auto next = [&] {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    };
    switch (next() % 4) {
    case 0: { // children, then wait for them
        if (self.depth < 3) {
            StressJob children[3];
            JobDesc descs[3];
            const u32 count = 1 + next() % 3;
            for (u32 i = 0; i < count; ++i) {
                children[i] = StressJob{self.stress, next(), self.depth + 1};
                descs[i] = JobDesc{&stressJob, &children[i], "stress child", static_cast<Priority>(next() % 3),
                                   (next() % 8) == 0};
            }
            Counter counter;
            submit(descs, count, &counter);
            waitForCounter(counter);
        }
        break;
    }
    case 1: yield(); break;
    case 2: {
        JobMutexGuard guard(self.stress->mutex);
        ++self.stress->guarded;
        break;
    }
    default: spin(next() % 5000); break;
    }
    self.stress->completed.fetchAdd(1);
}
} // namespace

NT_TEST(Jobs, StressMixed) {
    forEachConfiguration(ntTestContext, [&](const Config&) {
        Stress stress;
        static StressJob roots[400];
        Counter counter;
        for (u32 i = 0; i < 400; ++i) {
            roots[i] = StressJob{&stress, i + 1, 0};
            submit({&stressJob, &roots[i], "stress", static_cast<Priority>(i % 3), (i % 16) == 0}, &counter);
        }
        waitForCounter(counter);
        NT_EXPECT(stress.completed.load() >= 400u);
        NT_EXPECT(stress.guarded <= stress.completed.load());
    });
}

NT_TEST(Jobs, CounterCanBeDestroyedAfterTheWait) {
    // The last job to finish must not touch the counter once the wait has returned: its memory (often a
    // stack frame) belongs to something else by then.
    forEachConfiguration(ntTestContext, [&](const Config&) {
        alignas(64) u8 storage[sizeof(Counter)];
        volatile u8* memory = storage;
        u32 overwritten = 0;
        for (u32 round = 0; round < 5000; ++round) {
            Counter* counter = NT_PLACEMENT_NEW(storage) Counter();
            JobDesc jobs[4];
            for (JobDesc& job : jobs) job = JobDesc{[](void*) {}, nullptr, "empty"};
            submit(jobs, 4, counter);
            if (round % 2 || workerCount() == 1) {
                waitForCounter(*counter);
            } else {
                while (counter->value() != 0) cpuPause(); // the workers do them all
            }
            counter->~Counter();
            for (u32 i = 0; i < sizeof(Counter); ++i) memory[i] = 0x54;
            spin(50);
            for (u32 i = 0; i < sizeof(Counter); ++i) overwritten += memory[i] != 0x54 ? 1 : 0;
        }
        NT_EXPECT_EQ(overwritten, 0u);
    });
}
