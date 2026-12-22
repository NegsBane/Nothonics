#include <Nothonics/Core/Time.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

NT_TEST(TestFramework, Synchronous) { NT_EXPECT_EQ(1 + 1, 2); }

// Runs across several steps (frames on the Web) and sees time advance between them.
NT_ASYNC_TEST(TestFramework, AsynchronousSteps) {
    static Instant start;
    if (step == 0) {
        start = Instant::now();
        return false;
    }
    if (start.elapsed().milliseconds() < 50.0) {
        return false;
    }
    NT_EXPECT(step >= 2);
    return true;
}

NT_ASYNC_TEST(TestFramework, SecondAsyncTestRunsAfterFirst) {
    NT_EXPECT_EQ(step, 0u);
    return true;
}
