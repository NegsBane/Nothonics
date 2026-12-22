#include <Nothonics/Render/GpuProfiler.h>

namespace nt::render {

bool GpuProfiler::initialize(rhi::Device* device, u32 maxZones) {
    m_device = device;
    m_maxZones = maxZones;
    if (!rhi::deviceFeatures(device).timestampInsidePasses) return false;
    for (rhi::QueryPool*& pool : m_pools) pool = rhi::createQueryPool(device, rhi::QueryType::Timestamp, maxZones * 2 + 2, "GPU profiler");
    return true;
}

void GpuProfiler::shutdown() {
    for (rhi::QueryPool*& pool : m_pools) {
        rhi::destroyQueryPool(m_device, pool);
        pool = nullptr;
    }
}

void GpuProfiler::beginFrame(rhi::CommandList* commands) {
    m_active = enabled && supported();
    if (!m_active) return;
    // Collect the oldest slot if its results are in.
    m_slot = (m_slot + 1) % kLatency;
    if (m_submitted[m_slot]) {
        const Array<Pending>& pending = m_pending[m_slot];
        Array<u64> times;
        times.resize(m_next ? m_maxZones * 2 + 2 : 2);
        const u32 count = pending.empty() ? 2 : pending.back().endQuery + 1;
        times.resize(count > 2 ? count : 2);
        if (rhi::queryResults(m_device, m_pools[m_slot], 0, times.size(), times.data())) {
            m_results.clear();
            for (const Pending& p : pending) {
                m_results.push({p.name, p.depth, static_cast<f64>(times[p.endQuery] - times[p.beginQuery]) * 1e-6});
            }
            m_frameMilliseconds = static_cast<f64>(times[1] - times[0]) * 1e-6;
        }
    }
    m_pending[m_slot].clear();
    m_stack.clear();
    m_next = 2;
    rhi::cmdResetQueries(commands, m_pools[m_slot], 0, m_maxZones * 2 + 2);
    rhi::cmdWriteTimestamp(commands, m_pools[m_slot], 0);
}

void GpuProfiler::begin(rhi::CommandList* commands, const char* name) {
    if (!m_active || m_next + 2 > m_maxZones * 2 + 2) {
        m_stack.push(0xFFFFFFFFu);
        return;
    }
    Pending zone{name, m_stack.size(), m_next, m_next + 1};
    m_next += 2;
    rhi::cmdWriteTimestamp(commands, m_pools[m_slot], zone.beginQuery);
    m_stack.push(m_pending[m_slot].size());
    m_pending[m_slot].push(zone);
}

void GpuProfiler::end(rhi::CommandList* commands) {
    if (m_stack.empty()) return;
    const u32 index = m_stack.back();
    m_stack.pop();
    if (index == 0xFFFFFFFFu || !m_active) return;
    rhi::cmdWriteTimestamp(commands, m_pools[m_slot], m_pending[m_slot][index].endQuery);
}

void GpuProfiler::endFrame(rhi::CommandList* commands) {
    if (!m_active) return;
    rhi::cmdWriteTimestamp(commands, m_pools[m_slot], 1);
    const u32 used = m_pending[m_slot].empty() ? 2 : m_pending[m_slot].back().endQuery + 1;
    rhi::cmdResolveQueries(commands, m_pools[m_slot], 0, used);
    m_submitted[m_slot] = true;
}

} // namespace nt::render
