#include <Nothonics/Core/Time.h>
#include <Nothonics/Test/Test.h>

#include "TestReport.h"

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
    NT_EXPECT(step >= 1); // one step can take all that time
    return true;
}

NT_ASYNC_TEST(TestFramework, SecondAsyncTestRunsAfterFirst) {
    NT_EXPECT_EQ(step, 0u);
    return true;
}

namespace {
u32 g_fixtures = 0;

struct Counted {
    Counted() { ++g_fixtures; }
    ~Counted() { --g_fixtures; }
    void setUp(NT_TEST_CONTEXT) {
        NT_REQUIRE(value == 0);
        value = 1;
    }
    void tearDown(NT_TEST_CONTEXT) { NT_EXPECT_EQ(value, 2u); }
    u32 value = 0;
};

// Not registered: run by hand below.
struct Refuses {
    void setUp(NT_TEST_CONTEXT) { ntTestContext.skip("not today"); }
    void run(NT_TEST_CONTEXT) { NT_EXPECT(false); }
    void tearDown(NT_TEST_CONTEXT) { ended = true; }
    static bool ended;
};
bool Refuses::ended = false;
} // namespace

NT_TEST_F(Counted, SetUpForEachTest) {
    NT_EXPECT(value == 1 && g_fixtures == 1);
    value = 2;
}
NT_TEST_F(Counted, SetUpAgain) {
    NT_EXPECT(value == 1 && g_fixtures == 1);
    value = 2;
}
NT_ASYNC_TEST_F(Counted, KeptAcrossFrames) {
    NT_EXPECT(g_fixtures == 1);
    if (step < 3) {
        NT_EXPECT_EQ(value, 1u);
        return false;
    }
    value = 2;
    return true;
}
NT_ASYNC_TEST_F(Counted, MadeAnewForTheNext) {
    NT_EXPECT(step == 0 && value == 1 && g_fixtures == 1);
    value = 2;
    return true;
}

NT_TEST(TestFramework, SkippedTestsDoNotRun) {
    test::Context context;
    test::runFixture<Refuses>(context);
    NT_EXPECT(context.skipped() && context.failures() == 0 && context.messages() == "not today" && Refuses::ended);
}

NT_TEST(TestFramework, JUnitReport) {
    const test::TestCase cases[] = {{"First", "Passes", nullptr, nullptr, "A.cpp", 1, nullptr},
                                    {"Second", "Skips", nullptr, nullptr, "B.cpp", 2, nullptr},
                                    {"First", "Fails", nullptr, nullptr, "A.cpp", 3, nullptr}};
    Array<test::TestResult> results;
    for (const test::TestCase& c : cases) results.emplace().test = &c;
    results[0].seconds = 0.25;
    results[1].skipped = true;
    results[1].messages = "no \"GPU\"";
    results[2].failures = 1;
    results[2].messages = "a < b && c\x01\nA.cpp:3\n";
    String xml;
    test::writeJUnit(results, 1.5, xml);
    const char* const expected = R"(<?xml version="1.0" encoding="UTF-8"?>
<testsuites tests="3" failures="1" errors="0" skipped="1" time="1.500">
  <testsuite name="First" tests="2" failures="1" errors="0" skipped="0" time="0.250">
    <testcase classname="First" name="Passes" file="A.cpp" line="1" time="0.250"/>
    <testcase classname="First" name="Fails" file="A.cpp" line="3" time="0.000">
      <failure message="a &lt; b &amp;&amp; c?">a &lt; b &amp;&amp; c?
A.cpp:3
</failure>
    </testcase>
  </testsuite>
  <testsuite name="Second" tests="1" failures="0" errors="0" skipped="1" time="0.000">
    <testcase classname="Second" name="Skips" file="B.cpp" line="2" time="0.000">
      <skipped message="no &quot;GPU&quot;"/>
    </testcase>
  </testsuite>
</testsuites>
)";
    NT_EXPECT(xml == expected);
}
