#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>

namespace nt {

void consolePrint(ConsoleStream stream, const char* format, ...) {
    char buffer[4096];
    VaList arguments;
    NT_VA_START(arguments, format);
    usize length = formatStringV(buffer, sizeof(buffer), format, arguments);
    NT_VA_END(arguments);
    if (length >= sizeof(buffer)) {
        length = sizeof(buffer) - 1;
    }
    consoleWrite(stream, buffer, length);
}

} // namespace nt
