#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Console.h>
#include <Nothonics/Core/Format.h>
#include <Nothonics/Core/Log.h>

namespace nt {
namespace {

struct SinkEntry {
    LogSink sink = nullptr;
    void* user = nullptr;
};

SinkEntry g_sinks[kMaxLogSinks];
u32 g_sinkCount = 0;
constinit SpinLock g_lock;
constinit Atomic<LogLevel> g_minimumLevel{LogLevel::Info};
constinit Atomic<bool> g_consoleEnabled{true};

void writeConsoleLine(LogLevel level, const char* channel, const char* message) {
    char line[2304];
    usize length = formatString(line, sizeof(line), "[%-7s] [%s] %s\n", logLevelName(level), channel, message);
    if (length >= sizeof(line)) {
        length = sizeof(line) - 1;
        line[length - 1] = '\n';
    }
    consoleWrite(level >= LogLevel::Warning ? ConsoleStream::Error : ConsoleStream::Output, line, length);
}

} // namespace

bool addLogSink(LogSink sink, void* user) {
    SpinLockGuard guard(g_lock);
    if (g_sinkCount == kMaxLogSinks) {
        return false;
    }
    g_sinks[g_sinkCount++] = SinkEntry{sink, user};
    return true;
}

void removeLogSink(LogSink sink, void* user) {
    SpinLockGuard guard(g_lock);
    for (u32 i = 0; i < g_sinkCount; ++i) {
        if (g_sinks[i].sink == sink && g_sinks[i].user == user) {
            g_sinks[i] = g_sinks[--g_sinkCount];
            return;
        }
    }
}

void setLogLevel(LogLevel minimum) { g_minimumLevel.store(minimum); }

LogLevel logLevel() { return g_minimumLevel.load(); }

void setConsoleLogEnabled(bool enabled) { g_consoleEnabled.store(enabled); }

const char* logLevelName(LogLevel level) {
    switch (level) {
    case LogLevel::Trace: return "Trace";
    case LogLevel::Debug: return "Debug";
    case LogLevel::Info: return "Info";
    case LogLevel::Warning: return "Warning";
    case LogLevel::Error: return "Error";
    case LogLevel::Fatal: return "Fatal";
    }
    return "?";
}

void log(LogLevel level, const char* channel, const char* format, ...) {
    if (level < g_minimumLevel.load(MemoryOrder::Relaxed)) {
        return;
    }

    char message[2048];
    VaList arguments;
    NT_VA_START(arguments, format);
    formatStringV(message, sizeof(message), format, arguments);
    NT_VA_END(arguments);

    SpinLockGuard guard(g_lock);
    if (g_consoleEnabled.load(MemoryOrder::Relaxed)) {
        writeConsoleLine(level, channel, message);
    }
    for (u32 i = 0; i < g_sinkCount; ++i) {
        g_sinks[i].sink(level, channel, message, g_sinks[i].user);
    }
}

} // namespace nt
