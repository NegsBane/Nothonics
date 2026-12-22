#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Test/Test.h>

// What a test run leaves for build servers.
namespace nt::test {

struct TestResult {
    const TestCase* test = nullptr;
    f64 seconds = 0.0;
    u32 failures = 0;
    bool skipped = false;
    String messages;
};

// One <testsuite> for each suite, in the order of their first tests.
void writeJUnit(const Array<TestResult>& results, f64 seconds, String& xml);

// Saves it as a file. The Web has no files: there it goes to the page's output between two lines, and
// RunWebTest.cmake makes the file.
bool saveReport(const String& path, StringView xml);
// The file that NT_JUNIT_FOLDER asks for; unchanged if it does not.
void defaultReport(String& path);

} // namespace nt::test
