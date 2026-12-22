#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Log.h>

namespace nt {
namespace {

AssertAction defaultAssertHandler(const char*, const char*, const char*, int) { return AssertAction::Abort; }

constinit Atomic<AssertHandler> g_assertHandler{&defaultAssertHandler};

} // namespace

void setAssertHandler(AssertHandler handler) { g_assertHandler.store(handler ? handler : &defaultAssertHandler); }

namespace detail {

void handleAssert(const char* expression, const char* message, const char* file, int line) {
    NT_LOG_FATAL("Assert", "%s:%d: assertion failed: %s%s%s", file, line, expression, message[0] ? " -- " : "", message);
    switch (g_assertHandler.load()(expression, message, file, line)) {
    case AssertAction::Break:
        NT_DEBUG_BREAK();
        break;
    case AssertAction::Abort:
        __builtin_trap();
    case AssertAction::Continue:
        break;
    }
}

void panic(const char* message, const char* file, int line) {
    NT_LOG_FATAL("Panic", "%s:%d: %s", file, line, message);
    if (g_assertHandler.load()("panic", message, file, line) == AssertAction::Break) {
        NT_DEBUG_BREAK();
    }
    __builtin_trap();
}

} // namespace detail
} // namespace nt
