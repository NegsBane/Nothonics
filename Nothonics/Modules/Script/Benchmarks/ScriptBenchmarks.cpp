#include <Nothonics/Script/Vm.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;
using namespace nt::script;

namespace {

struct Bench {
    Vm vm;
    Module* module = nullptr;
    explicit Bench(const char* source) {
        Compiled compiled;
        CompileError error;
        if (!compile(source, "Bench", compiled, &error)) return;
        module = vm.make(vm.load(compiled));
        vm.keep(Vm::value(module));
    }
    f64 run() {
        Value result;
        vm.call(vm.function(module, "run"), {}, module, &result);
        return result.isNumber() ? result.number() : 0.0;
    }
};

} // namespace

// 832,040 calls
NT_BENCHMARK(Script, Calls) {
    Bench b("fn fib(n) { if n < 2 { return n }\n return fib(n - 1) + fib(n - 2) }\nfn run() => fib(29)");
    while (state.keepRunning()) nt::bench::doNotOptimize(b.run());
}

// 3 million rounds
NT_BENCHMARK(Script, Numbers) {
    Bench b("fn run() { let s = 0\n for i in 0..3000000 { s = s + i * 2 - s / 3 }\n return s }");
    while (state.keepRunning()) nt::bench::doNotOptimize(b.run());
}

// 1 million times three reads and a write
NT_BENCHMARK(Script, Fields) {
    Bench b("fn run() { let o = {x: 1, y: 2, vx: 0.1, vy: 0.2}\n for i in 0..500000 { o.x += o.vx\n o.y += o.vy }\n return o.x + o.y }");
    while (state.keepRunning()) nt::bench::doNotOptimize(b.run());
}

// Sieve: 1 million items
NT_BENCHMARK(Script, Lists) {
    Bench b("fn run() { let n = 1000000\n let l = []\n for i in 0..n { l.add(true) }\n let c = 0\n for i in 2..n { if l[i] { c += 1\n for j in i * 2..n step i { l[j] = false } } }\n return c }");
    while (state.keepRunning()) nt::bench::doNotOptimize(b.run());
}

NT_BENCHMARK(Script, Garbage) {
    Bench b("fn run() { let s = 0\n for i in 0..200000 { let p = {x: i, y: [i]}\n s += p.y[0] }\n return s }");
    while (state.keepRunning()) nt::bench::doNotOptimize(b.run());
}

// 1000 scripts with a short update each
NT_BENCHMARK(Script, Updates) {
    Bench b("let t = 0\nlet at = vec(0, 0, 0)\nfn update(dt) { t += dt\n if t > 1 { t -= 1 }\n at.x += sin(t * 360) * dt }");
    const Value update = b.vm.function(b.module, "update");
    const Value dt(1.0 / 60.0);
    while (state.keepRunning()) {
        for (u32 i = 0; i < 1000; ++i) b.vm.call(update, {&dt, 1}, b.module);
    }
}

NT_BENCHMARK(Script, Compile) {
    String source;
    for (u32 i = 0; i < 1000; ++i) source.appendFormat("fn f%u(a, b) {\n    let c = a * %u + b.x\n    if c > 3 and not b.y { print(\"c is {c}\") }\n    return [c, {a: a, b: b}]\n}\n", i, i);
    while (state.keepRunning()) {
        Compiled compiled;
        nt::bench::doNotOptimize(compile(source.view(), "Bench", compiled));
    }
}
