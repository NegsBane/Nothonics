#pragma once

#include <Nothonics/Core/Types.h>

// Variadic argument access without <cstdarg>.
#define NT_VA_START(list, last) __builtin_va_start(list, last)
#define NT_VA_END(list) __builtin_va_end(list)
#define NT_VA_ARG(list, type) __builtin_va_arg(list, type)
#define NT_VA_COPY(destination, source) __builtin_va_copy(destination, source)

namespace nt {

using VaList = __builtin_va_list;

// printf-style formatting into a fixed buffer (no C runtime).
// Supports flags `-+ 0#`, width and precision (including `*`), length modifiers `hh h l ll z t j`,
// and conversions `d i u x X o c s p f F e E g G %`.
// Always null-terminates when capacity > 0. Returns the length the full result would have,
// excluding the terminator (so a result >= capacity means it was truncated).
usize formatString(char* buffer, usize capacity, const char* format, ...) NT_PRINTF_FORMAT(3, 4);
usize formatStringV(char* buffer, usize capacity, const char* format, VaList arguments);

} // namespace nt
