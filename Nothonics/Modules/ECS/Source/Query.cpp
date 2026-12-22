#include <Nothonics/ECS/World.h>
#include <Nothonics/Jobs/Jobs.h>

namespace nt::ecs {

bool QueryDesc::matches(const detail::Archetype& archetype) const {
    return archetype.mask.containsAll(m_required) && !archetype.mask.intersects(m_excluded) &&
           (m_includePrefabs || !archetype.prefab);
}

const void* ChunkView::readColumn(ComponentId id) const {
    const i32 column = m_archetype->column(id);
    return column < 0 ? nullptr : m_archetype->data(*m_chunk, static_cast<u32>(column));
}

void* ChunkView::writeColumn(ComponentId id) {
    const i32 column = m_archetype->column(id);
    if (column < 0) return nullptr;
    markColumnChanged(static_cast<u32>(column));
    return m_archetype->data(*m_chunk, static_cast<u32>(column));
}

void ChunkView::markColumnChanged(u32 column) {
    u32* ticks = m_archetype->changedTicks(*m_chunk, column);
    for (u32 row = 0; row < m_chunk->count; ++row) ticks[row] = m_tick;
}

bool ChunkView::rowMatches(u32 row) const {
    for (ComponentId id : m_query->m_changedIds) {
        const i32 column = m_archetype->column(id);
        if (column >= 0 && m_archetype->changedTicks(*m_chunk, static_cast<u32>(column))[row] <= m_since) return false;
    }
    for (ComponentId id : m_query->m_addedIds) {
        const i32 column = m_archetype->column(id);
        if (column >= 0 && m_archetype->addedTicks(*m_chunk, static_cast<u32>(column))[row] <= m_since) return false;
    }
    return true;
}

Query::Query(World& world, const QueryDesc& desc) : m_world(&world), m_desc(desc) {
    for (ComponentId id = 0; id < kMaxComponentTypes; ++id) {
        if (desc.changedFilter().test(id)) m_changedIds.push(id);
        if (desc.addedFilter().test(id)) m_addedIds.push(id);
    }
    refresh();
}

void Query::refresh() {
    const Array<detail::Archetype*>& archetypes = m_world->archetypes();
    for (u32 i = m_archetypesSeen; i < archetypes.size(); ++i) {
        if (m_desc.matches(*archetypes[i])) m_archetypes.push(archetypes[i]);
    }
    m_archetypesSeen = archetypes.size();
}

u32 Query::count() {
    refresh();
    u32 total = 0;
    for (const detail::Archetype* archetype : m_archetypes) total += archetype->entityCount;
    return total;
}

Query::IterationScope::IterationScope(Query& q) : query(q) {
    q.refresh();
    since = q.m_lastRun;
    // Changes made from here on (including this iteration's writes) carry a later tick, so the
    // next iteration sees them.
    q.m_lastRun = q.m_world->advanceTick();
    tick = q.m_world->tick();
    q.m_world->beginIteration();
}

Query::IterationScope::~IterationScope() { query.m_world->endIteration(); }

void Query::parallelEachChunkImpl(void (*invoke)(void*, ChunkView&), void* fn) {
    const IterationScope scope(*this);
    struct Item {
        detail::Archetype* archetype;
        u32 chunk;
    };
    Array<Item> items;
    for (detail::Archetype* archetype : m_archetypes) {
        for (u32 c = 0; c < archetype->chunks.size(); ++c) {
            if (archetype->chunks[c].count > 0) items.push(Item{archetype, c});
        }
    }
    jobs::parallelFor(items.size(), 1, [&](u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            ChunkView view = makeView(*items[i].archetype, items[i].archetype->chunks[items[i].chunk], scope.since, scope.tick);
            invoke(fn, view);
        }
    }, jobs::Priority::High, "query chunks");
}

} // namespace nt::ecs
