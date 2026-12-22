#pragma once

#include <Nothonics/Core/TypeTraits.h>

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

    u32 failures() const { return m_failures; }

private:
    void failInteger(i64 actual, i64 expected, const char* actualText, const char* expectedText, const char* file, int line);
    void failUnsigned(u64 actual, u64 expected, const char* actualText, const char* expectedText, const char* file, int line);
    void failFloat(f64 actual, f64 expected, const char* actualText, const char* expectedText, const char* file, int line);
    void fail(const char* actualText, const char* expectedText, const char* file, int line);

    u32 m_failures = 0;
};

using TestFunction = void (*)(Context&);
// An asynchronous test step: called repeatedly (once per frame on the Web, in a loop natively) with
// step = 0, 1, 2, ... until it returns true. Fails if not done within kAsyncTestTimeoutSeconds, or on the
// Web within kAsyncTestTimeoutSteps frames (headless test pages run on virtual time, which races
// ahead of real-time work such as storage IO, so a clock-based timeout would fire early).
using AsyncTestFunction = bool (*)(Context&, u32 step);
inline constexpr f64 kAsyncTestTimeoutSeconds = 20.0;
inline constexpr u32 kAsyncTestTimeoutSteps = 2000000; // some 20 real seconds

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

// Runs registered tests. Arguments: --filter=<pattern> (`*` wildcard, matched against "Suite.Name"), --list.
// Returns 0 when every selected test passes.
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
