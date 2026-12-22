#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Result.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Core/Time.h>

// Instrumenting CPU profiler. Mark code with zones; while a capture runs, each thread records
// timestamped events into its own buffer (no locking on the hot path). Stopping the capture
// collects every thread's events into a Capture that can be analyzed, saved and loaded.
//
//   void update() {
//       NT_PROFILE_FUNCTION();
//       { NT_PROFILE_ZONE("physics"); stepPhysics(); }
//       nt::profiler::plot("bodies", bodyCount);
//   }
//
// Zone, plot and counter names must be string literals (or otherwise live for the whole run).
// Compiled out unless NT_ENABLE_PROFILER (Debug, Development and Profile builds).
namespace nt::profiler {

enum class EventType : u8 { ZoneBegin, ZoneEnd, Frame, Plot, Counter };

struct CaptureEvent {
    i64 time;       // nanoseconds since the capture started
    u32 nameIndex;  // into Capture::names (unused for Frame)
    EventType type;
    f64 value;      // Plot: the sample; Counter: the delta
};

struct CaptureThread {
    u64 threadId = 0;
    String name;
    Array<CaptureEvent> events;
};

struct ZoneStatistics {
    StringView name;
    u64 count = 0;
    Duration total;
    Duration minimum;
    Duration maximum;
};

class Capture {
public:
    Array<String> names;
    Array<CaptureThread> threads;
    Duration duration;
    u64 droppedEvents = 0;

    u32 frameCount() const;
    // Per-zone totals across all threads, sorted by total time (largest first).
    Array<ZoneStatistics> zoneStatistics() const;
    // Final value of a counter (sum of its deltas), or 0.
    f64 counterTotal(StringView name) const;

    // Compact binary form (see Profiler.cpp for the layout).
    Array<u8> serialize() const;
    static Result<Capture> deserialize(Span<const u8> data);
};

#if NT_ENABLE_PROFILER

void beginZone(const char* name);
void endZone();
void frameMark();
void plot(const char* name, f64 value);
void counterAdd(const char* name, f64 delta);
void setThreadName(const char* name);

// Starts recording on all threads (discarding any previous unfinished capture).
void startCapture();
bool isCapturing();
// Stops recording and returns everything recorded since startCapture().
Capture stopCapture();

class ZoneScope {
public:
    explicit ZoneScope(const char* name) { beginZone(name); }
    ~ZoneScope() { endZone(); }
    ZoneScope(const ZoneScope&) = delete;
    ZoneScope& operator=(const ZoneScope&) = delete;
};

    #define NT_PROFILE_ZONE(name) ::nt::profiler::ZoneScope NT_CONCAT(ntProfileZone_, __LINE__)(name)
    #define NT_PROFILE_FUNCTION() NT_PROFILE_ZONE(__func__)

#else

inline void beginZone(const char*) {}
inline void endZone() {}
inline void frameMark() {}
inline void plot(const char*, f64) {}
inline void counterAdd(const char*, f64) {}
inline void setThreadName(const char*) {}
inline void startCapture() {}
inline bool isCapturing() { return false; }
inline Capture stopCapture() { return Capture(); }

    #define NT_PROFILE_ZONE(name) ((void)0)
    #define NT_PROFILE_FUNCTION() ((void)0)

#endif

} // namespace nt::profiler
