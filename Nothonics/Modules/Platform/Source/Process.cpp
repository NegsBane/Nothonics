#include <Nothonics/Platform/Process.h>

namespace nt::platform {

i32 runProcess(StringView program, Span<const StringView> arguments, String* output) {
    Process process;
    ProcessDesc desc;
    desc.program = program;
    desc.arguments = arguments;
    desc.capture = output != nullptr;
    if (!process.start(desc)) return -1;
    process.wait();
    if (output) process.readOutput(*output);
    return process.exitCode();
}

} // namespace nt::platform
