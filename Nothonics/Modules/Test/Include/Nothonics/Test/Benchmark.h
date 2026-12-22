#pragma once

#include <Nothonics/Core/Time.h>

// Micro-benchmarks. Files in a module's Benchmarks/ folder build into <Module>Benchmarks.
//
//   NT_BENCHMARK(Math, Mat4Multiply) {
//       Mat4 a = ..., b = ...;
//       while (state.keepRunning()) {
//           nt::bench::doNotOptimize(a = a * b);
//       }
//       state.setItemsProcessed(1);
//   }
//
// Only the loop is timed. The runner grows the iteration count until one run lasts long enough
// to measure, then reports the best and median time per iteration over several runs.
// Arguments: --filter=<pattern>, --list, --quick (short runs: a smoke test, not a measurement).
namespace nt::bench {

class State {
public:
    explicit State(u64 iterations) : m_iterations(iterations), m_remaining(iterations) {}

    NT_FORCEINLINE bool keepRunning() {
        if (m_remaining == m_iterations) [[unlikely]] {
            m_start = Instant::now();
        }
        if (m_remaining == 0) [[unlikely]] {
            m_end = Instant::now();
            return false;
        }
        --m_remaining;
        return true;
    }

    u64 iterations() const { return m_iterations; }
    // Work done per iteration, for throughput: items (e.g. vectors transformed) or bytes.
    void setItemsProcessed(u64 itemsPerIteration) { m_items = itemsPerIteration; }
    void setBytesProcessed(u64 bytesPerIteration) { m_bytes = bytesPerIteration; }

    Duration elapsed() const { return m_end - m_start; }
    u64 itemsPerIteration() const { return m_items; }
    u64 bytesPerIteration() const { return m_bytes; }

private:
    u64 m_iterations;
    u64 m_remaining;
    u64 m_items = 0;
    u64 m_bytes = 0;
    Instant m_start{};
    Instant m_end{};
};

// Where doNotOptimize stores addresses; reading it is never needed.
extern const void* volatile g_sink;

// Forces `value` to be computed and stored in memory, so the optimizer cannot delete the work
// that produced it.
template <typename T>
NT_FORCEINLINE void doNotOptimize(const T& value) {
    g_sink = &value;
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
}

// Makes the compiler assume all memory was read and written (forces pending stores out).
NT_FORCEINLINE void clobberMemory() { __atomic_signal_fence(__ATOMIC_SEQ_CST); }

using BenchmarkFunction = void (*)(State&);

struct BenchmarkCase {
    const char* suite;
    const char* name;
    BenchmarkFunction function;
    BenchmarkCase* next;
};

class Registrar {
public:
    Registrar(const char* suite, const char* name, BenchmarkFunction function);

private:
    BenchmarkCase m_case;
};

int runBenchmarks(int argc, char** argv);

} // namespace nt::bench

#define NT_BENCHMARK_CONCAT_INNER(a, b) a##b
#define NT_BENCHMARK_CONCAT(a, b) NT_BENCHMARK_CONCAT_INNER(a, b)

#define NT_BENCHMARK(suite, name)                                                                                \
    static void NT_BENCHMARK_CONCAT(ntBenchmark_##suite##_, name)(::nt::bench::State & state);                  \
    static ::nt::bench::Registrar NT_BENCHMARK_CONCAT(ntBenchmarkRegistrar_##suite##_, name){                   \
        #suite, #name, &NT_BENCHMARK_CONCAT(ntBenchmark_##suite##_, name)};                                       \
    static void NT_BENCHMARK_CONCAT(ntBenchmark_##suite##_, name)(::nt::bench::State & state)
