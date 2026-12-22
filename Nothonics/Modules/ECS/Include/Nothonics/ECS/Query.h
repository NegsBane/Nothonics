#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/ECS/Archetype.h>

// Queries: which entities to visit and how their components are used.
//
//   Query movers = world.query(QueryDesc().write<Position>().read<Velocity>().without<Frozen>());
//   movers.each<Position, const Velocity>([](Position& p, const Velocity& v) { p.value += v.value; });
//
//   movers.eachChunk([](ChunkView& chunk) {          // the fastest form: whole columns
//       Position* p = chunk.write<Position>();
//       const Velocity* v = chunk.read<Velocity>();
//       for (u32 i = 0; i < chunk.count(); ++i) p[i].value += v[i].value;
//   });
//
// Terms: read<T> / write<T> (required, with that access), with<T> (required, not accessed),
// without<T> (excluded), optional<T> (accessed if present: tryRead / tryWrite), changed<T> /
// added<T> (only rows where T changed or was added since this query last ran).
// Declared access is what the system scheduler uses to run non-conflicting systems in parallel.
// Entities with the Prefab tag are skipped unless includePrefabs().
namespace nt::ecs {

class World;

class QueryDesc {
public:
    template <typename T> QueryDesc& read() { return term(componentId<T>(), true, false); }
    template <typename T> QueryDesc& write() { return term(componentId<T>(), true, true); }
    template <typename T> QueryDesc& with() { m_required.set(componentId<T>()); return *this; }
    template <typename T> QueryDesc& without() { m_excluded.set(componentId<T>()); return *this; }
    template <typename T> QueryDesc& optional() { return term(componentId<T>(), false, false); }
    template <typename T> QueryDesc& optionalWrite() { return term(componentId<T>(), false, true); }
    template <typename T> QueryDesc& changed() { m_changed.set(componentId<T>()); m_required.set(componentId<T>()); m_hasFilters = true; return *this; }
    template <typename T> QueryDesc& added() { m_added.set(componentId<T>()); m_required.set(componentId<T>()); m_hasFilters = true; return *this; }
    QueryDesc& includePrefabs() { m_includePrefabs = true; return *this; }

    QueryDesc& readId(ComponentId id) { return term(id, true, false); }
    QueryDesc& writeId(ComponentId id) { return term(id, true, true); }

    const ComponentMask& required() const { return m_required; }
    const ComponentMask& excluded() const { return m_excluded; }
    const ComponentMask& reads() const { return m_reads; }
    const ComponentMask& writes() const { return m_writes; }
    const ComponentMask& changedFilter() const { return m_changed; }
    const ComponentMask& addedFilter() const { return m_added; }
    bool hasChangeFilters() const { return m_hasFilters; }
    bool prefabsIncluded() const { return m_includePrefabs; }
    // True if an archetype with these components is visited.
    bool matches(const detail::Archetype& archetype) const;

private:
    QueryDesc& term(ComponentId id, bool required, bool write) {
        if (required) m_required.set(id);
        (write ? m_writes : m_reads).set(id);
        return *this;
    }

    ComponentMask m_required, m_excluded, m_reads, m_writes, m_changed, m_added;
    bool m_hasFilters = false;
    bool m_includePrefabs = false;
};

class Query;

// One chunk of matching entities, during iteration.
class ChunkView {
public:
    u32 count() const { return m_chunk->count; }
    const Entity* entities() const { return m_archetype->entities(*m_chunk); }
    Entity entity(u32 row) const { return entities()[row]; }

    template <typename T> bool has() const { return m_archetype->mask.test(componentId<T>()); }

    // The column of T for reading; T must be required by the query.
    template <typename T>
    const T* read() const {
        const T* column = tryRead<T>();
        NT_ASSERT(column || __is_empty(T), "ChunkView::read: component not in this chunk");
        return column;
    }
    // The column of T for writing: every row of the chunk counts as changed.
    template <typename T>
    T* write() {
        T* column = tryWrite<T>();
        NT_ASSERT(column || __is_empty(T), "ChunkView::write: component not in this chunk");
        return column;
    }
    // Null when this chunk's entities do not have T (optional terms).
    template <typename T>
    const T* tryRead() const {
        const i32 column = m_archetype->column(componentId<T>());
        return column < 0 ? nullptr : reinterpret_cast<const T*>(m_archetype->data(*m_chunk, static_cast<u32>(column)));
    }
    template <typename T>
    T* tryWrite() {
        const i32 column = m_archetype->column(componentId<T>());
        if (column < 0) {
            return nullptr;
        }
        markColumnChanged(static_cast<u32>(column));
        return reinterpret_cast<T*>(m_archetype->data(*m_chunk, static_cast<u32>(column)));
    }
    // Writes T for one row only, marking just that row changed.
    template <typename T>
    T* writeRow(u32 row) {
        const i32 column = m_archetype->column(componentId<T>());
        if (column < 0) return nullptr;
        m_archetype->changedTicks(*m_chunk, static_cast<u32>(column))[row] = m_tick;
        return static_cast<T*>(m_archetype->component(*m_chunk, static_cast<u32>(column), row));
    }

    // Untyped column access.
    const void* readColumn(ComponentId id) const;
    void* writeColumn(ComponentId id);

    // Whether a row passes the query's changed / added filters (always true without filters).
    bool rowMatches(u32 row) const;
    // The tick the query's change filters compare against.
    u32 changesSince() const { return m_since; }
    const detail::Archetype& archetype() const { return *m_archetype; }

private:
    friend class Query;
    void markColumnChanged(u32 column);

    detail::Archetype* m_archetype = nullptr;
    detail::Chunk* m_chunk = nullptr;
    const QueryDesc* m_desc = nullptr;
    const Query* m_query = nullptr;
    u32 m_since = 0;
    u32 m_tick = 0;
};

namespace detail {
template <typename T, T... Values> struct IntegerSequence {};
template <u32 Count> using MakeIndexSequence = __make_integer_seq<IntegerSequence, u32, Count>;
template <typename T> using Plain = RemoveCVRefT<T>;
} // namespace detail

// A query bound to a world. Matching archetypes are cached and refreshed as new ones appear.
class Query {
    friend class ChunkView;

public:
    Query() = default;
    Query(World& world, const QueryDesc& desc);

    const QueryDesc& desc() const { return m_desc; }
    World* world() const { return m_world; }

    // Calls fn(ChunkView&) for every non-empty matching chunk.
    template <typename F>
    void eachChunk(F&& fn) {
        const IterationScope scope(*this);
        for (detail::Archetype* archetype : m_archetypes) {
            for (detail::Chunk& chunk : archetype->chunks) {
                if (chunk.count == 0) continue;
                ChunkView view = makeView(*archetype, chunk, scope.since, scope.tick);
                fn(view);
            }
        }
    }

    // Calls fn(Ts&...) or fn(Entity, Ts&...) for every matching entity (that passes the change
    // filters). `const T` reads; plain T writes (marking rows changed).
    template <typename... Ts, typename F>
    void each(F&& fn) {
        eachChunk([&](ChunkView& chunk) { eachRows<Ts...>(chunk, fn, detail::MakeIndexSequence<sizeof...(Ts)>{}); });
    }

    // eachChunk spread over the job system's workers (returns when all chunks are done). The
    // function must be safe to call from several threads at once.
    template <typename F>
    void parallelEachChunk(F&& fn) {
        parallelEachChunkImpl([](void* f, ChunkView& view) { (*static_cast<detail::Plain<F>*>(f))(view); }, &fn);
    }
    template <typename... Ts, typename F>
    void parallelEach(F&& fn) {
        parallelEachChunk([&](ChunkView& chunk) { eachRows<Ts...>(chunk, fn, detail::MakeIndexSequence<sizeof...(Ts)>{}); });
    }

    // Matching entities (ignores change filters).
    u32 count();
    // Sets the tick the next iteration's change filters compare against (systems use their last
    // run); by default each iteration compares against the previous one.
    void setChangesSince(u32 tick) { m_lastRun = tick; }

private:
    struct IterationScope {
        Query& query;
        u32 since;
        u32 tick;
        explicit IterationScope(Query& q);
        ~IterationScope();
    };

    void refresh();
    ChunkView makeView(detail::Archetype& archetype, detail::Chunk& chunk, u32 since, u32 tick) {
        ChunkView view;
        view.m_archetype = &archetype;
        view.m_chunk = &chunk;
        view.m_desc = &m_desc;
        view.m_query = this;
        view.m_since = since;
        view.m_tick = tick;
        return view;
    }
    void parallelEachChunkImpl(void (*invoke)(void*, ChunkView&), void* fn);

    template <typename T>
    static void* columnFor(ChunkView& chunk) {
        if constexpr (__is_const(RemoveReferenceT<T>)) {
            return const_cast<void*>(static_cast<const void*>(chunk.read<detail::Plain<T>>()));
        } else {
            return chunk.write<detail::Plain<T>>();
        }
    }

    template <typename... Ts, typename F, u32... Indices>
    static void eachRows(ChunkView& chunk, F& fn, detail::IntegerSequence<u32, Indices...>) {
        void* columns[sizeof...(Ts) > 0 ? sizeof...(Ts) : 1] = {columnFor<Ts>(chunk)...};
        const u32 count = chunk.count();
        const bool filtered = chunk.m_desc->hasChangeFilters();
        const Entity* entities = chunk.entities();
        for (u32 row = 0; row < count; ++row) {
            if (filtered && !chunk.rowMatches(row)) continue;
            if constexpr (requires { fn(entities[row], static_cast<RemoveReferenceT<Ts>*>(columns[Indices])[row]...); }) {
                fn(entities[row], static_cast<RemoveReferenceT<Ts>*>(columns[Indices])[row]...);
            } else {
                fn(static_cast<RemoveReferenceT<Ts>*>(columns[Indices])[row]...);
            }
        }
        NT_UNUSED(columns);
    }

    World* m_world = nullptr;
    QueryDesc m_desc;
    Array<detail::Archetype*> m_archetypes;
    Array<ComponentId> m_changedIds; // the change filters as lists
    Array<ComponentId> m_addedIds;
    u32 m_archetypesSeen = 0;
    u32 m_lastRun = 0;
};

} // namespace nt::ecs
