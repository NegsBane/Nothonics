#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Core/WebHost.h>
#include <Nothonics/Test/Test.h>

#include <stdarg.h>

#include "TestReport.h"

namespace nt::test {
namespace {

TestCase* g_firstTest = nullptr;
TestCase* g_lastTest = nullptr;

constexpr ConsoleStream kOut = ConsoleStream::Output;

// Glob match with `*` only.
bool matches(const char* pattern, const char* text) {
    if (*pattern == '\0') {
        return *text == '\0';
    }
    if (*pattern == '*') {
        return matches(pattern + 1, text) || (*text != '\0' && matches(pattern, text + 1));
    }
    return *pattern == *text && matches(pattern + 1, text + 1);
}

Context* g_context = nullptr; // of the test that is running

} // namespace

// Every failure has the same shape: what, then where.
void Context::failed(const char* file, int line, const char* format, ...) {
    ++m_failures;
    String text;
    va_list arguments;
    va_start(arguments, format);
    text.appendFormatV(format, arguments);
    va_end(arguments);
    consolePrint(kOut, "    FAILED: %s\n    %s:%d\n", text.cStr(), file, line);
    m_messages.appendFormat("%s\n%s:%d\n", text.cStr(), file, line);
}

bool Context::check(bool passed, const char* expression, const char* file, int line) {
    if (!passed) failed(file, line, "%s", expression);
    return passed;
}

bool Context::checkNear(f64 actual, f64 expected, f64 tolerance, const char* actualText, const char* expectedText,
                        const char* file, int line) {
    const f64 difference = actual > expected ? actual - expected : expected - actual;
    if (difference <= tolerance) return true;
    failed(file, line, "%s ~= %s (tolerance %.9g)\n      actual:   %.17g\n      expected: %.17g", actualText, expectedText, tolerance, actual, expected);
    return false;
}

void Context::failInteger(i64 actual, i64 expected, const char* actualText, const char* expectedText, const char* file, int line) {
    failed(file, line, "%s == %s\n      actual:   %lld\n      expected: %lld", actualText, expectedText, static_cast<long long>(actual),
           static_cast<long long>(expected));
}

void Context::failUnsigned(u64 actual, u64 expected, const char* actualText, const char* expectedText, const char* file, int line) {
    failed(file, line, "%s == %s\n      actual:   %llu\n      expected: %llu", actualText, expectedText, static_cast<unsigned long long>(actual),
           static_cast<unsigned long long>(expected));
}

void Context::failFloat(f64 actual, f64 expected, const char* actualText, const char* expectedText, const char* file, int line) {
    failed(file, line, "%s == %s\n      actual:   %.17g\n      expected: %.17g", actualText, expectedText, actual, expected);
}

void Context::fail(const char* actualText, const char* expectedText, const char* file, int line) {
    failed(file, line, "%s == %s", actualText, expectedText);
}

void Context::skip(StringView reason) {
    if (m_skipped) return;
    m_skipped = true;
    if (m_failures == 0) m_messages = reason;
}

void skipTest(StringView reason) {
    if (g_context) g_context->skip(reason);
}

namespace {
void registerCase(TestCase& testCase) {
    if (g_lastTest) {
        g_lastTest->next = &testCase;
    } else {
        g_firstTest = &testCase;
    }
    g_lastTest = &testCase;
}
} // namespace

Registrar::Registrar(const char* suite, const char* name, TestFunction function, const char* file, int line)
    : m_case{suite, name, function, nullptr, file, line, nullptr} {
    registerCase(m_case);
}

Registrar::Registrar(const char* suite, const char* name, AsyncTestFunction function, const char* file, int line)
    : m_case{suite, name, nullptr, function, file, line, nullptr} {
    registerCase(m_case);
}

namespace {

struct RunState {
    const char* filter = "*";
    u32 run = 0;
    u32 failed = 0;
    u32 skipped = 0;
    String junit; // the file for the report; empty: none
    StringView argument;
    Array<TestResult> results;
    Instant start{};
    // Asynchronous tests in progress (the Web runs them from the frame loop).
    TestCase* asyncTest = nullptr;
    Context asyncContext;
    u32 asyncStep = 0;
    Instant asyncStart{};
};

RunState g_state;

const char* fullNameOf(const TestCase* test, char* buffer, usize size) {
    formatString(buffer, size, "%s.%s", test->suite, test->name);
    return buffer;
}

void report(const TestCase* test, const Context& context, Instant start) {
    char fullName[256];
    fullNameOf(test, fullName, sizeof(fullName));
    ++g_state.run;
    if (!g_state.junit.empty()) {
        TestResult& result = g_state.results.emplace();
        result.test = test;
        result.seconds = start.elapsed().seconds();
        result.failures = context.failures();
        result.skipped = context.skipped();
        result.messages = context.messages();
    }
    if (context.failures() == 0 && context.skipped()) {
        ++g_state.skipped;
        consolePrint(kOut, "[  SKIPPED ] %s: %s\n", fullName, context.messages().cStr());
    } else if (context.failures() == 0) {
        consolePrint(kOut, "[       OK ] %s\n", fullName);
    } else {
        ++g_state.failed;
        consolePrint(kOut, "[  FAILED  ] %s\n", fullName);
    }
}

bool selected(const TestCase* test) {
    char fullName[256];
    return matches(g_state.filter, fullNameOf(test, fullName, sizeof(fullName)));
}

TestCase* nextAsync(TestCase* after) {
    for (TestCase* test = after ? after->next : g_firstTest; test; test = test->next) {
        if (test->asyncFunction && selected(test)) {
            return test;
        }
    }
    return nullptr;
}

void startAsync(TestCase* test) {
    char fullName[256];
    consolePrint(kOut, "[ RUN      ] %s\n", fullNameOf(test, fullName, sizeof(fullName)));
    g_state.asyncTest = test;
    g_state.asyncContext = Context{};
    g_state.asyncStep = 0;
    g_state.asyncStart = Instant::now();
}

// Advances the current asynchronous test by one step; returns false when every one has finished.
bool stepAsync() {
    TestCase* test = g_state.asyncTest;
    if (!test) {
        return false;
    }
    g_context = &g_state.asyncContext;
    const bool done = test->asyncFunction(g_state.asyncContext, g_state.asyncStep++);
    g_context = nullptr;
    const bool timedOut = !done && g_state.asyncStart.elapsed().seconds() > kAsyncTestTimeoutSeconds;
    if (timedOut) {
        g_state.asyncContext.check(false, "asynchronous test finished before the timeout", test->file, test->line);
    }
    if (done || timedOut) {
        report(test, g_state.asyncContext, g_state.asyncStart);
        TestCase* next = nextAsync(test);
        if (!next) {
            g_state.asyncTest = nullptr;
            return false;
        }
        startAsync(next);
    }
    return true;
}

int finishRun() {
    consolePrint(kOut, "\n%u test(s) run, %u passed, %u failed", g_state.run - g_state.skipped, g_state.run - g_state.skipped - g_state.failed, g_state.failed);
    if (g_state.skipped > 0) consolePrint(kOut, ", %u skipped", g_state.skipped);
    consolePrint(kOut, "\n");
    bool written = true;
    if (!g_state.junit.empty()) {
        String xml;
        writeJUnit(g_state.results, g_state.start.elapsed().seconds(), xml);
        written = saveReport(g_state.junit, xml);
        if (!written) consolePrint(kOut, "Could not write the report '%s'\n", g_state.junit.cStr());
        g_state.results = {};
    }
    return g_state.failed == 0 && written ? 0 : 1;
}

#if NT_PLATFORM_WEB
bool asyncFrame(f64, void*) {
    if (stepAsync()) {
        return true;
    }
    web::exitProgram(finishRun());
    return false;
}
#endif

} // namespace

bool hasPatience() { return g_state.asyncStart.elapsed().seconds() < kAsyncTestTimeoutSeconds * 0.75; }

StringView argument() { return g_state.argument; }

int runTests(int argc, char** argv) {
    bool listOnly = false;
    g_state.start = Instant::now();
    defaultReport(g_state.junit);
    for (int i = 1; i < argc; ++i) {
        if (stringStartsWith(argv[i], "--filter=")) {
            g_state.filter = argv[i] + 9;
        } else if (stringEqual(argv[i], "--list")) {
            listOnly = true;
        } else if (stringStartsWith(argv[i], "--junit=")) {
            g_state.junit = argv[i] + 8;
        } else if (stringStartsWith(argv[i], "--argument=")) {
            g_state.argument = argv[i] + 11;
        } else {
            consolePrint(kOut, "Unknown argument: %s\nUsage: %s [--filter=Suite.Name*] [--list] [--junit=<file>] [--argument=<text>]\n", argv[i], argv[0]);
            return 2;
        }
    }

    char fullName[256];
    for (TestCase* test = g_firstTest; test; test = test->next) {
        if (!selected(test)) {
            continue;
        }
        fullNameOf(test, fullName, sizeof(fullName));
        if (listOnly) {
            consolePrint(kOut, "%s%s\n", fullName, test->asyncFunction ? " (async)" : "");
            continue;
        }
        if (!test->function) {
            continue; // asynchronous: run after the synchronous tests
        }
        consolePrint(kOut, "[ RUN      ] %s\n", fullName);
        Context context;
        const Instant start = Instant::now();
        g_context = &context;
        test->function(context);
        g_context = nullptr;
        report(test, context, start);
    }
    if (listOnly) {
        return 0;
    }

    if (TestCase* first = nextAsync(nullptr)) {
        startAsync(first);
#if NT_PLATFORM_WEB
        // The browser must run its event loop for asynchronous work to complete: continue from
        // requestAnimationFrame and report the exit code when done. Does not return.
        web::runFrameLoop(&asyncFrame, nullptr);
#else
        while (stepAsync()) {
        }
#endif
    }
    return finishRun();
}

} // namespace nt::test
