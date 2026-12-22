#pragma once

#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/ECS/Query.h>

// A world: entities, their components, resources (singletons) and events. Worlds are independent
// (any number can exist); component ids are shared, so entities can be copied between them, for
// example to instantiate prefabs kept in a separate world.
//
//   World world;
//   Entity ship = world.create(Position{}, Velocity{{1, 0, 0}});
//   world.add(ship, Health{100});
//   world.get<Health>(ship)->value;      // read
//   world.getMut<Health>(ship)->value--; // write (marks Health changed)
//   world.remove<Velocity>(ship);
//   world.destroy(ship);
//
// Structural changes (create, destroy, add, remove) are not allowed while iterating a query or
// while systems run in parallel; record them in a CommandBuffer instead.
namespace nt::ecs {

class CommandBuffer;

namespace detail {
// Events of one type, kept for two world updates (so every system sees them once).
struct EventChannelBase {
    virtual ~EventChannelBase() = default;
    virtual void update() = 0;
};
template <typename T>
struct EventChannel final : EventChannelBase {
    SpinLock lock;
    Array<T> events;
    u64 firstSequence = 0; // sequence number of events[0]
    u32 olderCount = 0;    // events sent before the last update (dropped at the next)
    void update() override {
        SpinLockGuard guard(lock);
        if (olderCount > 0) {
            Array<T> kept;
            for (u32 i = olderCount; i < events.size(); ++i) kept.push(nt::move(events[i]));
            events = nt::move(kept);
            firstSequence += olderCount;
        }
        olderCount = events.size();
    }
};
} // namespace detail

// Where a reader is in an event stream.
template <typename T>
struct EventCursor {
    u64 next = 0;
};

class World {
public:
    World();
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // --- Entities --------------------------------------------------------------------------
    Entity create();
    // Creates an entity with these components, placed straight into its final archetype.
    template <typename... Ts>
    Entity create(Ts&&... components) {
        const ComponentId ids[] = {componentId<Ts>()...};
        void* values[] = {const_cast<void*>(static_cast<const void*>(&components))...};
        return createWith(ids, values, sizeof...(Ts));
    }
    // Removes the entity and its components. Its children become roots (see destroyRecursive).
    void destroy(Entity entity);
    // Destroys the entity and all its descendants.
    void destroyRecursive(Entity entity);
    bool alive(Entity entity) const;
    u32 entityCount() const { return m_aliveCount; }

    // Reserves an entity id that a CommandBuffer will create later (safe from any thread).
    Entity reserve();
    // Creates a reserved entity (with no components) now.
    void createReserved(Entity entity);

    // --- Components --------------------------------------------------------------------------
    // Adds T (or assigns it if present) and marks it changed.
    template <typename T>
    T& add(Entity entity, T value = T()) {
        T* component = static_cast<T*>(addComponent(entity, componentId<T>(), &value));
        if constexpr (__is_empty(T)) {
            static T tag{}; // tags have no storage
            return tag;
        } else {
            NT_ASSERT(component, "component added to an entity that does not exist");
            return *component;
        }
    }
    template <typename T>
    void remove(Entity entity) {
        removeComponent(entity, componentId<T>());
    }
    template <typename T>
    bool has(Entity entity) const {
        return hasComponent(entity, componentId<T>());
    }
    // Null if the entity is dead or lacks T.
    template <typename T>
    const T* get(Entity entity) const {
        return static_cast<const T*>(getComponent(entity, componentId<T>()));
    }
    // For writing: marks T changed on this entity.
    template <typename T>
    T* getMut(Entity entity) {
        return static_cast<T*>(getComponentMut(entity, componentId<T>()));
    }

    // Untyped versions. addComponent moves from `value` (null: default-constructs) and returns
    // the stored component (null for tags).
    void* addComponent(Entity entity, ComponentId id, void* value);
    bool removeComponent(Entity entity, ComponentId id);
    bool hasComponent(Entity entity, ComponentId id) const;
    const void* getComponent(Entity entity, ComponentId id) const;
    void* getComponentMut(Entity entity, ComponentId id);
    // When T was last added / changed on the entity (0 if never).
    u32 addedTick(Entity entity, ComponentId id) const;
    u32 changedTick(Entity entity, ComponentId id) const;
    // The component types of an entity.
    Span<const ComponentId> componentsOf(Entity entity) const;

    // --- Resources (one instance per world) ----------------------------------------------------
    template <typename T>
    T& setResource(T value) {
        return *static_cast<T*>(setResourceRaw(componentId<T>(), &value));
    }
    template <typename T>
    T* resource() {
        return static_cast<T*>(resourceRaw(componentId<T>()));
    }
    template <typename T>
    const T* resource() const {
        return static_cast<const T*>(resourceRaw(componentId<T>()));
    }
    template <typename T>
    bool hasResource() const {
        return resourceRaw(componentId<T>()) != nullptr;
    }
    template <typename T>
    void removeResource() {
        removeResourceRaw(componentId<T>());
    }
    void* setResourceRaw(ComponentId id, void* value);
    void* resourceRaw(ComponentId id) const;
    void removeResourceRaw(ComponentId id);
    // Resource types present (for serialization and tools).
    Array<ComponentId> resourceTypes() const;

    // --- Events --------------------------------------------------------------------------------
    // Events live until two update() calls have passed, so readers that run once per update see
    // each event exactly once. Safe to send from parallel systems.
    template <typename T>
    void send(T event) {
        detail::EventChannel<T>& channel = eventChannel<T>();
        SpinLockGuard guard(channel.lock);
        channel.events.push(nt::move(event));
    }
    // Calls fn(const T&) for each event the cursor has not seen; returns how many.
    template <typename T, typename F>
    u32 read(EventCursor<T>& cursor, F&& fn) {
        detail::EventChannel<T>& channel = eventChannel<T>();
        SpinLockGuard guard(channel.lock);
        const u64 end = channel.firstSequence + channel.events.size();
        u64 sequence = cursor.next > channel.firstSequence ? cursor.next : channel.firstSequence;
        u32 count = 0;
        for (; sequence < end; ++sequence, ++count) {
            fn(static_cast<const T&>(channel.events[static_cast<u32>(sequence - channel.firstSequence)]));
        }
        cursor.next = end;
        return count;
    }

    // --- Time ----------------------------------------------------------------------------------
    // The change tick: stamped on components when they are added or changed.
    u32 tick() const { return m_tick.load(MemoryOrder::Acquire); }
    // Returns the current tick and starts a new one (queries and systems do this when they run,
    // so changes after it are seen next time).
    u32 advanceTick() { return m_tick.fetchAdd(1); }
    // Once per frame: drops events older than the previous update and advances the tick.
    void update();

    // --- Queries -------------------------------------------------------------------------------
    Query query(const QueryDesc& desc) { return Query(*this, desc); }
    // Visits every entity with all of Ts (const T: read; T: write). Prefabs are skipped.
    template <typename... Ts, typename F>
    void each(F&& fn) {
        Query& query = cachedQuery<Ts...>();
        query.each<Ts...>(fn);
    }

    // --- Commands and prefabs --------------------------------------------------------------------
    // Performs a command buffer's recorded changes, in order, and clears it.
    void apply(CommandBuffer& commands);
    // A copy of `prefab` (from this world or another) and its descendants, without the Prefab
    // tag. `into` may be a reserved entity to use for the copy's root.
    Entity instantiate(Entity prefab, Entity into = Entity::null());
    Entity instantiate(const World& source, Entity prefab, Entity into = Entity::null());

    // --- Internals (queries, systems, serialization) ---------------------------------------------
    const Array<detail::Archetype*>& archetypes() const { return m_archetypes; }
    // Entities in no particular order.
    void allEntities(Array<Entity>& out) const;
    bool iterating() const { return m_iterating.load(MemoryOrder::Relaxed) > 0; }
    void beginIteration() { m_iterating.fetchAdd(1); }
    void endIteration() { m_iterating.fetchSub(1); }
    void clear(); // destroys every entity and resource

private:
    struct EntityRecord {
        detail::Archetype* archetype = nullptr;
        u32 chunk = 0;
        u32 row = 0;
        u32 generation = 0;
        u32 nextFree = kMaxU32;
        bool reserved = false;
    };
    static constexpr u32 kPageSize = 4096;
    static constexpr u32 kMaxPages = 4096; // 16 M entities

    EntityRecord* record(u32 index) const { return &m_pages[index / kPageSize][index % kPageSize]; }
    const EntityRecord* liveRecord(Entity entity) const;
    EntityRecord* liveRecord(Entity entity);
    Entity allocateEntity();
    detail::Archetype* archetypeFor(Span<const ComponentId> sorted);
    detail::Archetype* archetypeWith(detail::Archetype* from, ComponentId id);
    detail::Archetype* archetypeWithout(detail::Archetype* from, ComponentId id);
    // Allocates a row; components are uninitialized.
    void allocateRow(detail::Archetype* archetype, Entity entity, u32& chunk, u32& row);
    // Removes a row (components must already be destroyed or moved out).
    void freeRow(detail::Archetype* archetype, u32 chunk, u32 row);
    void moveEntity(Entity entity, EntityRecord& rec, detail::Archetype* to, ComponentId added, void* value);
    Entity createWith(const ComponentId* ids, void** values, u32 count);
    void destroyComponents(detail::Archetype* archetype, u32 chunk, u32 row);
    void copyEntityHierarchy(const World& source, Entity original, Entity copy);

    template <typename T>
    detail::EventChannel<T>& eventChannel() {
        const TypeId id = typeIdOf<T>();
        SpinLockGuard guard(m_eventsLock);
        detail::EventChannelBase** found = m_events.find(id);
        if (found) {
            return *static_cast<detail::EventChannel<T>*>(*found);
        }
        auto* channel = newObject<detail::EventChannel<T>>(heapAllocator());
        m_events.insert(id, channel);
        return *channel;
    }

    template <typename... Ts>
    Query& cachedQuery() {
        u64 key = 0x51ED27u;
        ((key = key * 1099511628211ull ^ (static_cast<u64>(componentId<Ts>()) * 2 + (__is_const(RemoveReferenceT<Ts>) ? 1 : 0))), ...);
        if (Query** found = m_cachedQueries.find(key)) {
            return **found;
        }
        QueryDesc desc;
        ((__is_const(RemoveReferenceT<Ts>) ? desc.read<detail::Plain<Ts>>() : desc.write<detail::Plain<Ts>>()), ...);
        Query* query = newObject<Query>(heapAllocator(), *this, desc);
        m_cachedQueries.insert(key, query);
        return *query;
    }

    EntityRecord* m_pages[kMaxPages] = {};
    u32 m_pageCount = 0;
    u32 m_nextIndex = 0;       // indices handed out so far
    u32 m_freeHead = kMaxU32;  // reusable indices
    u32 m_aliveCount = 0;
    SpinLock m_entityLock;     // reserve() from other threads

    Array<detail::Archetype*> m_archetypes;
    HashMap<u64, Array<detail::Archetype*>> m_archetypeLookup; // hash of components -> candidates
    detail::Archetype* m_emptyArchetype = nullptr;

    HashMap<ComponentId, void*> m_resources;
    SpinLock m_eventsLock;
    HashMap<TypeId, detail::EventChannelBase*> m_events;
    HashMap<u64, Query*> m_cachedQueries;
    Atomic<u32> m_tick{1};
    Atomic<u32> m_iterating{0};
};

} // namespace nt::ecs
