#include <Nothonics/Core/Console.h>

#include "TestReport.h"

namespace nt::test {

bool saveReport(const String&, StringView xml) {
    consolePrint(ConsoleStream::Output, "NT_JUNIT_BEGIN\n");
    consoleWrite(ConsoleStream::Output, xml.data(), xml.size());
    consolePrint(ConsoleStream::Output, "NT_JUNIT_END\n");
    return true;
}

void defaultReport(String&) {}

} // namespace nt::test
