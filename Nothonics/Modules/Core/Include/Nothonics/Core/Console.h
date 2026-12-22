#pragma once

#include <Nothonics/Core/Types.h>

// Process console output: stdout/stderr on desktop, the browser console (via the loader) on the Web.
namespace nt {

enum class ConsoleStream : u8 { Output, Error };

void consoleWrite(ConsoleStream stream, const char* text, usize length);

// Formats (see formatString) and writes. Output longer than 4 KiB is truncated.
void consolePrint(ConsoleStream stream, const char* format, ...) NT_PRINTF_FORMAT(2, 3);

} // namespace nt
