#pragma once

#include <Nothonics/Core/Config.h>

namespace nt {

// What to do after an assertion failure has been logged.
enum class AssertAction {
    Break,    // break into the debugger, then continue
    Abort,    // terminate the process
    Continue, // ignore and continue
};

// Decides the action for a failed assertion. The failure has already been logged.
using AssertHandler = AssertAction (*)(const char* expression, const char* message, const char* file, int line);

// Replaces the handler; nullptr restores the default, which always aborts.
void setAssertHandler(AssertHandler handler);

namespace detail {
NT_COLD NT_NOINLINE void handleAssert(const char* expression, const char* message, const char* file, int line);
[[noreturn]] NT_COLD NT_NOINLINE void panic(const char* message, const char* file, int line);
} // namespace detail

} // namespace nt

// NT_ASSERT(condition [, "message literal"]): checked in Debug and Development builds.
// NT_VERIFY(condition [, "message literal"]): always evaluates the condition; checked like NT_ASSERT.
// NT_PANIC("message"): always terminates.
#if NT_ENABLE_ASSERTS
    #define NT_ASSERT(condition, ...)                                                    \
        do {                                                                             \
            if (NT_UNLIKELY(!(condition))) {                                             \
                ::nt::detail::handleAssert(#condition, "" __VA_ARGS__, __FILE__, __LINE__); \
            }                                                                            \
        } while (0)
    #define NT_VERIFY(condition, ...) NT_ASSERT(condition, __VA_ARGS__)
#else
    #define NT_ASSERT(condition, ...) \
        do {                          \
            (void)sizeof(condition);  \
        } while (0)
    #define NT_VERIFY(condition, ...) ((void)(condition))
#endif

#define NT_PANIC(message) ::nt::detail::panic(message, __FILE__, __LINE__)
#define NT_UNREACHABLE() NT_PANIC("unreachable code reached")
