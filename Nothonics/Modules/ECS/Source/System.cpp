#include <Nothonics/Core/Allocator.h>
#include <Nothonics/ECS/System.h>
#include <Nothonics/Jobs/TaskGraph.h>

namespace nt::ecs {

namespace {
bool overlap(const ComponentMask& a, const ComponentMask& b) { return a.intersects(b); }
} // namespace

bool systemsConflict(const SystemDesc& a, const SystemDesc& b) {
    if (a.exclusive || b.exclusive) {
        return true;
    }
    const QueryDesc& x = a.access;
    const QueryDesc& y = b.access;
    // Writes conflict with any access; reads only with writes.
    if (overlap(x.writes(), y.writes()) || overlap(x.writes(), y.reads()) || overlap(x.reads(), y.writes())) {
        return true;
    }
    return overlap(a.resourceWrites, b.resourceWrites) || overlap(a.resourceWrites, b.resourceReads) ||
           overlap(a.resourceReads, b.resourceWrites);
}

Schedule::~Schedule() { clear(); }

void Schedule::clear() {
    for (Entry* entry : m_systems) {
        if (entry->commands) deleteObject(heapAllocator(), entry->commands);
        deleteObject(heapAllocator(), entry);
    }
    m_systems.clear();
    if (m_graph) deleteObject(heapAllocator(), static_cast<jobs::TaskGraph*>(m_graph));
    m_graph = nullptr;
    m_graphDirty = true;
    m_world = nullptr;
}

void Schedule::add(const SystemDesc& system) {
    Entry* entry = newObject<Entry>(heapAllocator());
    entry->desc = system;
    entry->schedule = this;
    m_systems.push(entry);
    m_graphDirty = true;
    if (m_world) {
        entry->query = Query(*m_world, entry->desc.access);
        entry->commands = newObject<CommandBuffer>(heapAllocator(), *m_world);
    }
}

void Schedule::bind(World& world) {
    if (m_world == &world) {
        return;
    }
    m_world = &world;
    for (Entry* entry : m_systems) {
        entry->query = Query(world, entry->desc.access);
        if (entry->commands) deleteObject(heapAllocator(), entry->commands);
        entry->commands = newObject<CommandBuffer>(heapAllocator(), world);
        entry->lastRunTick = 0;
    }
}

void Schedule::runEntry(void* data) {
    Entry& entry = *static_cast<Entry*>(data);
    World& world = *entry.world;
    // Changes since the system last ran; everything it changes now carries a later tick.
    const u32 since = entry.lastRunTick;
    entry.lastRunTick = world.advanceTick();
    entry.query.setChangesSince(since);
    SystemContext context{world, entry.query, *entry.commands, entry.deltaSeconds, since, entry.desc.user};
    entry.desc.function(context);
}

void Schedule::run(World& world, f64 deltaSeconds, bool parallel) {
    bind(world);
    for (Entry* entry : m_systems) {
        entry->world = &world;
        entry->deltaSeconds = deltaSeconds;
    }
    if (!parallel || !jobs::isInitialized() || jobs::isSingleThreaded()) {
        for (Entry* entry : m_systems) {
            runEntry(entry);
        }
    } else {
        if (m_graphDirty || !m_graph) {
            if (m_graph) deleteObject(heapAllocator(), static_cast<jobs::TaskGraph*>(m_graph));
            auto* graph = newObject<jobs::TaskGraph>(heapAllocator());
            for (Entry* entry : m_systems) {
                graph->add(jobs::JobDesc{&runEntry, entry, entry->desc.name, jobs::Priority::High, entry->desc.mainThreadOnly});
            }
            // Conflicting systems run in registration order; the rest may overlap.
            for (u32 j = 0; j < m_systems.size(); ++j) {
                for (u32 i = 0; i < j; ++i) {
                    if (systemsConflict(m_systems[i]->desc, m_systems[j]->desc)) graph->precede(i, j);
                }
            }
            m_graph = graph;
            m_graphDirty = false;
        }
        auto* graph = static_cast<jobs::TaskGraph*>(m_graph);
        graph->run();
        graph->wait();
    }
    // Structural changes, deterministic: in registration order.
    for (Entry* entry : m_systems) {
        if (!entry->commands->empty()) world.apply(*entry->commands);
    }
}

} // namespace nt::ecs
