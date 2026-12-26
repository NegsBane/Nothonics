#pragma once

// GPU profiling zones: named, nested timestamp pairs recorded into command lists. Results arrive
// a few frames later (no stalls); zones() returns the latest complete frame.
//
//   profiler.beginFrame(cmd);
//   { ScopedGpuZone zone(profiler, cmd, "Shadows"); ... }
//   profiler.endFrame(cmd);

#include <Nothonics/Core/Array.h>
#include <Nothonics/RHI/RHI.h>

namespace nt::render {

class GpuProfiler {
public:
    struct Zone {
        const char* name;
        u32 depth;
        f64 milliseconds;
    };

    bool initialize(rhi::Device* device, u32 maxZones = 128);
    void shutdown();

    void beginFrame(rhi::CommandList* commands);
    void begin(rhi::CommandList* commands, const char* name); // name must outlive the frame (literals)
    void end(rhi::CommandList* commands);
    void endFrame(rhi::CommandList* commands);

    // The latest frame whose timings are known, in begin order.
    Span<const Zone> zones() const { return Span<const Zone>(m_results.data(), m_results.size()); }
    f64 frameMilliseconds() const { return m_frameMilliseconds; }
    bool supported() const { return m_pools[0] != nullptr; }
    bool enabled = true;
    // A zone for each pass of the renderer's frame graph as well. Keeps the frame on one queue, so that the zones are
    // all of it: for measuring, not for players.
    bool passes = false;

private:
    static constexpr u32 kLatency = rhi::kMaxFramesInFlight + 1;
    struct Pending {
        const char* name;
        u32 depth;
        u32 beginQuery;
        u32 endQuery;
    };
    rhi::Device* m_device = nullptr;
    rhi::QueryPool* m_pools[kLatency] = {};
    Array<Pending> m_pending[kLatency];
    bool m_submitted[kLatency] = {};
    u32 m_slot = 0;
    u32 m_next = 0;
    u32 m_maxZones = 0;
    Array<u32> m_stack;
    Array<Zone> m_results;
    f64 m_frameMilliseconds = 0.0;
    bool m_active = false;
};

struct ScopedGpuZone {
    ScopedGpuZone(GpuProfiler& profiler, rhi::CommandList* commands, const char* name) : m_profiler(profiler), m_commands(commands) {
        profiler.begin(commands, name);
        rhi::cmdBeginMarker(commands, name);
    }
    ~ScopedGpuZone() {
        rhi::cmdEndMarker(m_commands);
        m_profiler.end(m_commands);
    }
    ScopedGpuZone(const ScopedGpuZone&) = delete;
    ScopedGpuZone& operator=(const ScopedGpuZone&) = delete;

private:
    GpuProfiler& m_profiler;
    rhi::CommandList* m_commands;
};

} // namespace nt::render
