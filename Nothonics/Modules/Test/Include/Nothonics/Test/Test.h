#pragma once

#include <Nothonics/Core/String.h>
#include <Nothonics/Core/TypeTraits.h>
#include <Nothonics/Core/UniquePtr.h>

namespace nt::test {

// Per-test state passed to each test body.
class Context {
public:
    bool check(bool passed, const char* expression, const char* file, int line);
    bool checkNear(f64 actual, f64 expected, f64 tolerance, const char* actualText, const char* expectedText,
                   const char* file, int line);

    template <typename A, typename B>
    bool checkEqual(const A& actual, const B& expected, const char* actualText, const char* expectedText,
                    const char* file, int line) {
        if (actual == expected) {
            return true;
        }
        if constexpr (kIsIntegral<A> && kIsIntegral<B>) {
            if constexpr (kIsSigned<A>) {
                failInteger(static_cast<i64>(actual), static_cast<i64>(expected), actualText, expectedText, file, line);
            } else {
                failUnsigned(static_cast<u64>(actual), static_cast<u64>(expected), actualText, expectedText, file, line);
            }
        } else if constexpr (kIsArithmetic<A> && kIsArithmetic<B>) {
            failFloat(static_cast<f64>(actual), static_cast<f64>(expected), actualText, expectedText, file, line);
        } else {
            fail(actualText, expectedText, file, line);
        }
        return false;
    }

    // The test cannot run here, for example without a GPU. It counts as skipped, not as passed.
    void skip(StringView reason);

    u32 failures() const { return m_failures; }
    bool skipped() const { return m_skipped; }
    const String& messages() const { return m_messages; } // what failed, or why it was skipped

private:
    void failInteger(i64 actual, i64 expected, const char* actualText, const char* expectedText, const char* file, int line);
    void failUnsigned(u64 actual, u64 expected, const char* actualText, const char* expectedText, const char* file, int line);
    void failFloat(f64 actual, f64 expected, const char* actualText, const char* expectedText, const char* file, int line);
    void fail(const char* actualText, const char* expectedText, const char* file, int line);

    void failed(const char* file, int line, const char* format, ...) NT_PRINTF_FORMAT(4, 5);

    u32 m_failures = 0;
    bool m_skipped = false;
    String m_messages;
};

// For helpers without the context: the test that is running counts as skipped. It still has to return.
void skipTest(StringView reason);

using TestFunction = void (*)(Context&);

// A fixture that NT_TEST_F made a test of.
template <typename T>
void runFixture(Context& context) {
    T fixture;
    if constexpr (requires { fixture.setUp(context); }) fixture.setUp(context);
    if (context.failures() == 0 && !context.skipped()) fixture.run(context);
    if constexpr (requires { fixture.tearDown(context); }) fixture.tearDown(context);
}
template <typename T>
bool runFixtureAsync(Context& context, u32 step) {
    static UniquePtr<T> fixture;
    if (step == 0) {
        fixture = makeUnique<T>(); // also ends one whose test ran out of time
        if constexpr (requires { fixture->setUp(context); }) fixture->setUp(context);
    }
    if (context.failures() == 0 && !context.skipped() && !fixture->run(context, step)) return false;
    if constexpr (requires { fixture->tearDown(context); }) fixture->tearDown(context);
    fixture.reset();
    return true;
}
// An asynchronous test step: called repeatedly (once per frame on the Web, in a loop natively) with
// step = 0, 1, 2, ... until it returns true. Fails if not done within kAsyncTestTimeoutSeconds, or on the
// Web within kAsyncTestTimeoutSteps frames (headless test pages run on virtual time, which races
// ahead of real-time work such as storage IO, so a clock-based timeout would fire early).
using AsyncTestFunction = bool (*)(Context&, u32 step);
inline constexpr f64 kAsyncTestTimeoutSeconds = 20.0;
inline constexpr u32 kAsyncTestTimeoutSteps = 5000000; // some 50 real seconds: software GPUs take long to compile shaders
// For tests that say themselves what they waited for, before their time is up.
inline constexpr u32 kAsyncTestPatience = kAsyncTestTimeoutSteps / 4 * 3;

struct TestCase {
    const char* suite;
    const char* name;
    TestFunction function;
    AsyncTestFunction asyncFunction;
    const char* file;
    int line;
    TestCase* next;
};

// Adds a test to the global list during static initialization.
class Registrar {
public:
    Registrar(const char* suite, const char* name, TestFunction function, const char* file, int line);
    Registrar(const char* suite, const char* name, AsyncTestFunction function, const char* file, int line);

private:
    TestCase m_case;
};

// Runs registered tests. Arguments: --filter=<pattern> (`*` wildcard, matched against "Suite.Name"), --list,
// --junit=<file> (a report in JUnit's XML format, which build servers show; the environment variable NT_JUNIT_FOLDER
// asks every test program for one, named after the program).
// Returns 0 when no selected test fails.
int runTests(int argc, char** argv);

} // namespace nt::test

#define NT_TEST_CONCAT_INNER(a, b) a##b
#define NT_TEST_CONCAT(a, b) NT_TEST_CONCAT_INNER(a, b)

#define NT_TEST(suite, name)                                                                                     \
    static void NT_TEST_CONCAT(ntTest_##suite##_, name)(::nt::test::Context & ntTestContext);                   \
    static ::nt::test::Registrar NT_TEST_CONCAT(ntTestRegistrar_##suite##_, name){                              \
        #suite, #name, &NT_TEST_CONCAT(ntTest_##suite##_, name), __FILE__, __LINE__};                           \
    static void NT_TEST_CONCAT(ntTest_##suite##_, name)([[maybe_unused]] ::nt::test::Context & ntTestContext)

#define NT_EXPECT(condition) ntTestContext.check(static_cast<bool>(condition), #condition, __FILE__, __LINE__)
#define NT_EXPECT_EQ(actual, expected) ntTestContext.checkEqual((actual), (expected), #actual, #expected, __FILE__, __LINE__)
#define NT_EXPECT_NEAR(actual, expected, tolerance)                                                                    \
    ntTestContext.checkNear(static_cast<::nt::f64>(actual), static_cast<::nt::f64>(expected),                          \
                            static_cast<::nt::f64>(tolerance), #actual, #expected, __FILE__, __LINE__)

// A test whose body runs across frames, for asynchronous work (file IO, fetch, storage): the body
// receives `step` (0, 1, 2, ...) and returns true when finished. Keep state in statics.
//   NT_ASYNC_TEST(Storage, RoundTrip) {
//       static Request request;
//       if (step == 0) { request = startSomething(); return false; }
//       if (!request.done()) return false;
//       NT_EXPECT(request.succeeded());
//       return true;
//   }
#define NT_ASYNC_TEST(suite, name)                                                                                \
    static bool NT_TEST_CONCAT(ntTest_##suite##_, name)(::nt::test::Context & ntTestContext, ::nt::u32 step);   \
    static ::nt::test::Registrar NT_TEST_CONCAT(ntTestRegistrar_##suite##_, name){                              \
        #suite, #name, &NT_TEST_CONCAT(ntTest_##suite##_, name), __FILE__, __LINE__};                           \
    static bool NT_TEST_CONCAT(ntTest_##suite##_, name)([[maybe_unused]] ::nt::test::Context & ntTestContext,   \
                                                       [[maybe_unused]] ::nt::u32 step)

// A test with a fixture: the body is a member function of a type derived from `fixture`, which is made for this test
// alone and destroyed after it. A fixture can have setUp and tearDown functions that check things; if setUp fails or
// skips, the body does not run.
//   struct Level {
//       void setUp(NT_TEST_CONTEXT) { NT_REQUIRE(world.load("Test.scene")); }
//       World world;
//   };
//   NT_TEST_F(Level, HasAPlayer) { NT_EXPECT(world.find("Player")); }
#define NT_TEST_CONTEXT [[maybe_unused]] ::nt::test::Context& ntTestContext
#define NT_TEST_F(fixture, name)                                                                                  \
    namespace {                                                                                                  \
    struct NT_TEST_CONCAT(ntFixture_##fixture##_, name) : fixture {                                              \
        void run(NT_TEST_CONTEXT);                                                                               \
    };                                                                                                           \
    }                                                                                                            \
    static ::nt::test::Registrar NT_TEST_CONCAT(ntTestRegistrar_##fixture##_, name){                            \
        #fixture, #name, &::nt::test::runFixture<NT_TEST_CONCAT(ntFixture_##fixture##_, name)>, __FILE__, __LINE__}; \
    void NT_TEST_CONCAT(ntFixture_##fixture##_, name)::run(NT_TEST_CONTEXT)
// The same for a body that runs across frames. State can be in the fixture.
#define NT_ASYNC_TEST_F(fixture, name)                                                                            \
    namespace {                                                                                                  \
    struct NT_TEST_CONCAT(ntFixture_##fixture##_, name) : fixture {                                              \
        bool run(NT_TEST_CONTEXT, ::nt::u32 step);                                                               \
    };                                                                                                           \
    }                                                                                                            \
    static ::nt::test::Registrar NT_TEST_CONCAT(ntTestRegistrar_##fixture##_, name){                            \
        #fixture, #name, &::nt::test::runFixtureAsync<NT_TEST_CONCAT(ntFixture_##fixture##_, name)>, __FILE__, __LINE__}; \
    bool NT_TEST_CONCAT(ntFixture_##fixture##_, name)::run(NT_TEST_CONTEXT, [[maybe_unused]] ::nt::u32 step)

// Ends the test: it cannot run here.
#define NT_SKIP(reason)                          \
    do {                                         \
        ntTestContext.skip(reason);              \
        return;                                  \
    } while (0)

// Like NT_EXPECT, but returns from the test on failure.
#define NT_REQUIRE(condition)                    \
    do {                                         \
        if (!NT_EXPECT(condition)) {             \
            return;                              \
        }                                        \
    } while (0)

// In an NT_ASYNC_TEST: like NT_EXPECT, but ends the test (as finished) on failure.
#define NT_REQUIRE_ASYNC(condition)              \
    do {                                         \
        if (!NT_EXPECT(condition)) {             \
            return true;                         \
        }                                        \
    } while (0)
