#pragma once

#include <Nothonics/Core/Types.h>

namespace nt {

enum class LogLevel : u8 {
    Trace,
    Debug,
    Info,
    Warning,
    Error,
    Fatal,
};

// Receives every message at or above the current log level. Called under a lock, one message at a time.
using LogSink = void (*)(LogLevel level, const char* channel, const char* message, void* user);

inline constexpr u32 kMaxLogSinks = 8;

bool addLogSink(LogSink sink, void* user);
void removeLogSink(LogSink sink, void* user);

void setLogLevel(LogLevel minimum);
LogLevel logLevel();

// The built-in console sink writes to stdout (stderr for warnings and above). Enabled by default.
void setConsoleLogEnabled(bool enabled);

const char* logLevelName(LogLevel level);

void log(LogLevel level, const char* channel, const char* format, ...) NT_PRINTF_FORMAT(3, 4);

} // namespace nt

#define NT_LOG_TRACE(channel, ...) ::nt::log(::nt::LogLevel::Trace, channel, __VA_ARGS__)
#define NT_LOG_DEBUG(channel, ...) ::nt::log(::nt::LogLevel::Debug, channel, __VA_ARGS__)
#define NT_LOG_INFO(channel, ...) ::nt::log(::nt::LogLevel::Info, channel, __VA_ARGS__)
#define NT_LOG_WARNING(channel, ...) ::nt::log(::nt::LogLevel::Warning, channel, __VA_ARGS__)
#define NT_LOG_ERROR(channel, ...) ::nt::log(::nt::LogLevel::Error, channel, __VA_ARGS__)
#define NT_LOG_FATAL(channel, ...) ::nt::log(::nt::LogLevel::Fatal, channel, __VA_ARGS__)
