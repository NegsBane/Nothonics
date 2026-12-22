#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Core/WebHost.h>
#include <Nothonics/Test/Test.h>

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

void location(const char* file, int line) { consolePrint(kOut, "    %s:%d\n", file, line); }

} // namespace

bool Context::check(bool passed, const char* expression, const char* file, int line) {
    if (!passed) {
        ++m_failures;
        consolePrint(kOut, "    FAILED: %s\n", expression);
        location(file, line);
    }
    return passed;
}

bool Context::checkNear(f64 actual, f64 expected, f64 tolerance, const char* actualText, const char* expectedText,
                        const char* file, int line) {
    const f64 difference = actual > expected ? actual - expected : expected - actual;
    if (difference <= tolerance) {
        return true;
    }
    ++m_failures;
    consolePrint(kOut, "    FAILED: %s ~= %s (tolerance %.9g)\n      actual:   %.17g\n      expected: %.17g\n",
                 actualText, expectedText, tolerance, actual, expected);
    location(file, line);
    return false;
}

void Context::failInteger(i64 actual, i64 expected, const char* actualText, const char* expectedText, const char* file,
                          int line) {
    ++m_failures;
    consolePrint(kOut, "    FAILED: %s == %s\n      actual:   %lld\n      expected: %lld\n", actualText, expectedText,
                 static_cast<long long>(actual), static_cast<long long>(expected));
    location(file, line);
}

void Context::failUnsigned(u64 actual, u64 expected, const char* actualText, const char* expectedText, const char* file,
                           int line) {
    ++m_failures;
    consolePrint(kOut, "    FAILED: %s == %s\n      actual:   %llu\n      expected: %llu\n", actualText, expectedText,
                 static_cast<unsigned long long>(actual), static_cast<unsigned long long>(expected));
    location(file, line);
}

void Context::failFloat(f64 actual, f64 expected, const char* actualText, const char* expectedText, const char* file,
                        int line) {
    ++m_failures;
    consolePrint(kOut, "    FAILED: %s == %s\n      actual:   %.17g\n      expected: %.17g\n", actualText, expectedText,
                 actual, expected);
    location(file, line);
}

void Context::fail(const char* actualText, const char* expectedText, const char* file, int line) {
    ++m_failures;
    consolePrint(kOut, "    FAILED: %s == %s\n", actualText, expectedText);
    location(file, line);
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

void report(const TestCase* test, const Context& context) {
    char fullName[256];
    fullNameOf(test, fullName, sizeof(fullName));
    ++g_state.run;
    if (context.failures() == 0) {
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
    const bool done = test->asyncFunction(g_state.asyncContext, g_state.asyncStep++);
#if NT_PLATFORM_WEB
    const bool timedOut = !done && g_state.asyncStep > kAsyncTestTimeoutSteps;
#else
    const bool timedOut = !done && g_state.asyncStart.elapsed().seconds() > kAsyncTestTimeoutSeconds;
#endif
    if (timedOut) {
        g_state.asyncContext.check(false, "asynchronous test finished before the timeout", test->file, test->line);
    }
    if (done || timedOut) {
        report(test, g_state.asyncContext);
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
    consolePrint(kOut, "\n%u test(s) run, %u passed, %u failed\n", g_state.run, g_state.run - g_state.failed, g_state.failed);
    return g_state.failed == 0 ? 0 : 1;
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

int runTests(int argc, char** argv) {
    bool listOnly = false;
    for (int i = 1; i < argc; ++i) {
        if (stringStartsWith(argv[i], "--filter=")) {
            g_state.filter = argv[i] + 9;
        } else if (stringEqual(argv[i], "--list")) {
            listOnly = true;
        } else {
            consolePrint(kOut, "Unknown argument: %s\nUsage: %s [--filter=Suite.Name*] [--list]\n", argv[i], argv[0]);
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
        test->function(context);
        report(test, context);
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
