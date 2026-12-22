#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Test/Benchmark.h>

namespace nt::bench {

const void* volatile g_sink = nullptr;

namespace {

BenchmarkCase* g_first = nullptr;
BenchmarkCase* g_last = nullptr;

constexpr ConsoleStream kOut = ConsoleStream::Output;

bool matches(const char* pattern, const char* text) {
    if (*pattern == '\0') {
        return *text == '\0';
    }
    if (*pattern == '*') {
        return matches(pattern + 1, text) || (*text != '\0' && matches(pattern, text + 1));
    }
    return *pattern == *text && matches(pattern + 1, text + 1);
}

struct Sample {
    f64 nanosecondsPerIteration;
    u64 items;
    u64 bytes;
};

Sample runOnce(BenchmarkFunction function, u64 iterations) {
    State state(iterations);
    function(state);
    const f64 ns = static_cast<f64>(state.elapsed().nanoseconds);
    return {ns / static_cast<f64>(iterations), state.itemsPerIteration(), state.bytesPerIteration()};
}

// Formats a rate with an SI prefix, e.g. "1.25 G".
void formatRate(char* buffer, usize size, f64 perSecond) {
    const char* prefixes[] = {"", "k", "M", "G", "T"};
    u32 index = 0;
    while (perSecond >= 1000.0 && index < 4) {
        perSecond /= 1000.0;
        ++index;
    }
    formatString(buffer, size, "%.3g %s", perSecond, prefixes[index]);
}

} // namespace

Registrar::Registrar(const char* suite, const char* name, BenchmarkFunction function)
    : m_case{suite, name, function, nullptr} {
    if (g_last) {
        g_last->next = &m_case;
    } else {
        g_first = &m_case;
    }
    g_last = &m_case;
}

int runBenchmarks(int argc, char** argv) {
    const char* filter = "*";
    bool listOnly = false;
    bool quick = false;
    bool plain = false;
    for (int i = 1; i < argc; ++i) {
        if (stringStartsWith(argv[i], "--filter=")) {
            filter = argv[i] + 9;
        } else if (stringEqual(argv[i], "--list")) {
            listOnly = true;
        } else if (stringEqual(argv[i], "--quick")) {
            quick = true;
        } else if (stringEqual(argv[i], "--plain")) {
            plain = true;
        } else {
            consolePrint(kOut, "Unknown argument: %s\nUsage: %s [--filter=Suite.Name*] [--list] [--quick] [--plain]\n", argv[i], argv[0]);
            return 2;
        }
    }

    const f64 targetNanoseconds = quick ? 2e6 : 1e8; // per run: 2 ms quick, 100 ms full
    const u32 runs = quick ? 1 : 7;

    if (!listOnly && !plain) {
        consolePrint(kOut, "%-44s %14s %14s %14s %12s\n", "Benchmark", "best ns/op", "median ns/op", "iterations",
                     "throughput");
    }
    char fullName[256];
    for (BenchmarkCase* bench = g_first; bench; bench = bench->next) {
        formatString(fullName, sizeof(fullName), "%s.%s", bench->suite, bench->name);
        if (!matches(filter, fullName)) {
            continue;
        }
        if (listOnly) {
            consolePrint(kOut, "%s\n", fullName);
            continue;
        }

        // Calibrate: grow the count until one run is long enough, predicting from the last run.
        u64 iterations = 1;
        for (;;) {
            const Sample sample = runOnce(bench->function, iterations);
            const f64 total = sample.nanosecondsPerIteration * static_cast<f64>(iterations);
            if (total >= targetNanoseconds || iterations >= (1ull << 40)) {
                break;
            }
            const f64 predicted = total > 0.0 ? targetNanoseconds / sample.nanosecondsPerIteration * 1.2 : 0.0;
            const u64 next = predicted > static_cast<f64>(iterations * 100) ? iterations * 100 : static_cast<u64>(predicted);
            iterations = next > iterations ? next : iterations * 2;
        }

        f64 times[16];
        Sample last{};
        for (u32 r = 0; r < runs; ++r) {
            last = runOnce(bench->function, iterations);
            times[r] = last.nanosecondsPerIteration;
        }
        sort(Span<f64>(times, runs));
        const f64 best = times[0];
        const f64 median = times[runs / 2];

        if (plain) { // for programs: see Tools/Perf
            consolePrint(kOut, "%s\t%.4f\t%.4f\n", fullName, best, median);
            continue;
        }
        char throughput[32] = "";
        if (last.bytes > 0 && best > 0.0) {
            formatRate(throughput, sizeof(throughput), static_cast<f64>(last.bytes) * 1e9 / best);
            const usize length = stringLength(throughput);
            formatString(throughput + length, sizeof(throughput) - length, "B/s");
        } else if (last.items > 0 && best > 0.0) {
            formatRate(throughput, sizeof(throughput), static_cast<f64>(last.items) * 1e9 / best);
            const usize length = stringLength(throughput);
            formatString(throughput + length, sizeof(throughput) - length, "items/s");
        }
        consolePrint(kOut, "%-44s %14.3f %14.3f %14llu %12s\n", fullName, best, median,
                     static_cast<unsigned long long>(iterations), throughput);
    }
    return 0;
}

} // namespace nt::bench
