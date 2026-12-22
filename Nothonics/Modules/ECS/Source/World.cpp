#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/ECS/CommandBuffer.h>
#include <Nothonics/ECS/Hierarchy.h>
#include <Nothonics/ECS/World.h>

namespace nt::ecs {

using detail::Archetype;
using detail::Chunk;
using detail::Column;

namespace {

u64 hashComponents(Span<const ComponentId> ids) {
    return hash64(ids.data(), ids.size() * sizeof(ComponentId), 0x7E57A11);
}

constexpr usize kChunkAlignment = 64;

} // namespace

// --- Lifetime --------------------------------------------------------------------------------

World::World() { m_emptyArchetype = archetypeFor({}); }

World::~World() {
    clear();
    for (Archetype* archetype : m_archetypes) {
        for (Chunk& chunk : archetype->chunks) {
            heapAllocator().deallocate(chunk.memory, archetype->chunkBytes, kChunkAlignment);
        }
        deleteObject(heapAllocator(), archetype);
    }
    for (u32 i = 0; i < m_pageCount; ++i) {
        heapAllocator().deallocate(m_pages[i], sizeof(EntityRecord) * kPageSize, alignof(EntityRecord));
    }
    for (auto& entry : m_cachedQueries) {
        deleteObject(heapAllocator(), entry.value);
    }
    for (auto& entry : m_events) {
        deleteObject(heapAllocator(), entry.value);
    }
}

void World::clear() {
    NT_ASSERT(!iterating(), "World::clear during iteration");
    for (Archetype* archetype : m_archetypes) {
        while (archetype->entityCount > 0) {
            Chunk& last = archetype->chunks.back();
            const Entity entity = archetype->entities(last)[last.count - 1];
            destroyComponents(archetype, archetype->chunks.size() - 1, last.count - 1);
            freeRow(archetype, archetype->chunks.size() - 1, last.count - 1);
            EntityRecord* rec = record(entity.index);
            rec->archetype = nullptr;
            rec->generation = rec->generation + 1 == 0 ? 1 : rec->generation + 1;
            rec->nextFree = m_freeHead;
            m_freeHead = entity.index;
        }
    }
    // Reserved entities that were never created.
    for (u32 index = 0; index < m_nextIndex; ++index) {
        EntityRecord* rec = record(index);
        if (rec->reserved) {
            rec->reserved = false;
            rec->generation = rec->generation + 1 == 0 ? 1 : rec->generation + 1;
            rec->nextFree = m_freeHead;
            m_freeHead = index;
        }
    }
    m_aliveCount = 0;
    Array<ComponentId> resources = resourceTypes();
    for (ComponentId id : resources) {
        removeResourceRaw(id);
    }
}

// --- Entity table ----------------------------------------------------------------------------

Entity World::allocateEntity() {
    SpinLockGuard guard(m_entityLock);
    u32 index;
    if (m_freeHead != kMaxU32) {
        index = m_freeHead;
        m_freeHead = record(index)->nextFree;
    } else {
        index = m_nextIndex;
        if (index / kPageSize >= m_pageCount) {
            NT_ASSERT(m_pageCount < kMaxPages, "too many entities");
            auto* page = static_cast<EntityRecord*>(heapAllocator().allocate(sizeof(EntityRecord) * kPageSize, alignof(EntityRecord)));
            for (u32 i = 0; i < kPageSize; ++i) NT_PLACEMENT_NEW(&page[i]) EntityRecord();
            m_pages[m_pageCount] = page;
            __atomic_store_n(&m_pageCount, m_pageCount + 1, __ATOMIC_RELEASE);
        }
        ++m_nextIndex;
    }
    EntityRecord* rec = record(index);
    if (rec->generation == 0) rec->generation = 1;
    rec->archetype = nullptr;
    rec->nextFree = kMaxU32;
    return Entity{index, rec->generation};
}

const World::EntityRecord* World::liveRecord(Entity entity) const {
    if (entity.index >= m_nextIndex) return nullptr;
    const EntityRecord* rec = record(entity.index);
    if (rec->generation != entity.generation || (!rec->archetype && !rec->reserved)) return nullptr;
    return rec;
}

World::EntityRecord* World::liveRecord(Entity entity) {
    return const_cast<EntityRecord*>(static_cast<const World*>(this)->liveRecord(entity));
}

bool World::alive(Entity entity) const { return liveRecord(entity) != nullptr; }

Entity World::reserve() {
    const Entity entity = allocateEntity();
    record(entity.index)->reserved = true;
    return entity;
}

void World::createReserved(Entity entity) {
    EntityRecord* rec = liveRecord(entity);
    if (!rec || !rec->reserved) return;
    NT_ASSERT(!iterating(), "structural change during iteration: use a CommandBuffer");
    rec->reserved = false;
    allocateRow(m_emptyArchetype, entity, rec->chunk, rec->row);
    rec->archetype = m_emptyArchetype;
    ++m_aliveCount;
}

void World::allEntities(Array<Entity>& out) const {
    for (const Archetype* archetype : m_archetypes) {
        for (const Chunk& chunk : archetype->chunks) {
            for (u32 row = 0; row < chunk.count; ++row) out.push(archetype->entities(chunk)[row]);
        }
    }
}

// --- Archetypes --------------------------------------------------------------------------------

Archetype* World::archetypeFor(Span<const ComponentId> sorted) {
    const u64 key = hashComponents(sorted);
    Array<Archetype*>* candidates = m_archetypeLookup.find(key);
    if (candidates) {
        for (Archetype* candidate : *candidates) {
            if (candidate->components.size() == sorted.size()) {
                bool same = true;
                for (u32 i = 0; i < sorted.size() && same; ++i) same = candidate->components[i] == sorted[i];
                if (same) return candidate;
            }
        }
    }

    Archetype* archetype = newObject<Archetype>(heapAllocator());
    archetype->index = m_archetypes.size();
    for (u32 i = 0; i < kMaxComponentTypes; ++i) archetype->columnOf[i] = -1;
    u32 rowBytes = sizeof(Entity);
    u32 maxAlignment = alignof(Entity);
    for (ComponentId id : sorted) {
        archetype->components.push(id);
        archetype->mask.set(id);
        const ComponentInfo& info = componentInfo(id);
        if (info.size > 0) {
            archetype->columnOf[id] = static_cast<i16>(archetype->columns.size());
            archetype->columns.push(Column{id, 0, 0, 0, info.size, &info});
            rowBytes += info.size + 2 * sizeof(u32);
            maxAlignment = info.alignment > maxAlignment ? info.alignment : maxAlignment;
        }
    }
    archetype->prefab = archetype->mask.test(componentId<Prefab>());

    // As many rows as fit in a chunk, leaving room for aligning each column.
    const u32 slack = (archetype->columns.size() * 2 + 1) * static_cast<u32>(kChunkAlignment);
    u32 capacity = rowBytes > 0 && detail::kChunkBytes > slack ? (detail::kChunkBytes - slack) / rowBytes : 1;
    capacity = capacity < 1 ? 1 : capacity;
    archetype->capacity = capacity;
    usize offset = sizeof(Entity) * capacity;
    for (Column& column : archetype->columns) {
        offset = alignUp(offset, column.info->alignment);
        column.dataOffset = static_cast<u32>(offset);
        offset += static_cast<usize>(column.size) * capacity;
    }
    for (Column& column : archetype->columns) {
        offset = alignUp(offset, alignof(u32));
        column.addedOffset = static_cast<u32>(offset);
        offset += sizeof(u32) * capacity;
        column.changedOffset = static_cast<u32>(offset);
        offset += sizeof(u32) * capacity;
    }
    archetype->chunkBytes = static_cast<u32>(alignUp(offset > detail::kChunkBytes ? offset : detail::kChunkBytes, kChunkAlignment));
    NT_UNUSED(maxAlignment);

    m_archetypes.push(archetype);
    if (candidates) {
        candidates->push(archetype);
    } else {
        Array<Archetype*> list;
        list.push(archetype);
        m_archetypeLookup.insert(key, nt::move(list));
    }
    return archetype;
}

Archetype* World::archetypeWith(Archetype* from, ComponentId id) {
    if (Archetype** cached = from->addEdges.find(id)) return *cached;
    Array<ComponentId> ids;
    bool inserted = false;
    for (ComponentId existing : from->components) {
        if (!inserted && id < existing) {
            ids.push(id);
            inserted = true;
        }
        ids.push(existing);
    }
    if (!inserted) ids.push(id);
    Archetype* to = archetypeFor(Span<const ComponentId>(ids.data(), ids.size()));
    from->addEdges.insert(id, to);
    to->removeEdges.insert(id, from);
    return to;
}

Archetype* World::archetypeWithout(Archetype* from, ComponentId id) {
    if (Archetype** cached = from->removeEdges.find(id)) return *cached;
    Array<ComponentId> ids;
    for (ComponentId existing : from->components) {
        if (existing != id) ids.push(existing);
    }
    Archetype* to = archetypeFor(Span<const ComponentId>(ids.data(), ids.size()));
    from->removeEdges.insert(id, to);
    to->addEdges.insert(id, from);
    return to;
}

// --- Rows ------------------------------------------------------------------------------------

void World::allocateRow(Archetype* archetype, Entity entity, u32& chunkIndex, u32& row) {
    // Every chunk but the last is full (freeRow keeps it so), so new rows go at the end.
    if (archetype->chunks.empty() || archetype->chunks.back().count == archetype->capacity) {
        Chunk chunk;
        chunk.memory = static_cast<u8*>(heapAllocator().allocate(archetype->chunkBytes, kChunkAlignment));
        archetype->chunks.push(chunk);
    }
    chunkIndex = archetype->chunks.size() - 1;
    Chunk& chunk = archetype->chunks[chunkIndex];
    row = chunk.count++;
    archetype->entities(chunk)[row] = entity;
    ++archetype->entityCount;
}

void World::freeRow(Archetype* archetype, u32 chunkIndex, u32 row) {
    // Move the archetype's very last row into the hole.
    const u32 lastChunkIndex = archetype->chunks.size() - 1;
    Chunk& lastChunk = archetype->chunks[lastChunkIndex];
    const u32 lastRow = lastChunk.count - 1;
    if (chunkIndex != lastChunkIndex || row != lastRow) {
        Chunk& chunk = archetype->chunks[chunkIndex];
        const Entity moved = archetype->entities(lastChunk)[lastRow];
        archetype->entities(chunk)[row] = moved;
        for (u32 c = 0; c < archetype->columns.size(); ++c) {
            const ComponentInfo& info = *archetype->columns[c].info;
            void* destination = archetype->component(chunk, c, row);
            void* source = archetype->component(lastChunk, c, lastRow);
            if (info.trivial) {
                __builtin_memcpy(destination, source, info.size);
            } else {
                info.relocate(destination, source);
            }
            archetype->addedTicks(chunk, c)[row] = archetype->addedTicks(lastChunk, c)[lastRow];
            archetype->changedTicks(chunk, c)[row] = archetype->changedTicks(lastChunk, c)[lastRow];
        }
        EntityRecord* movedRecord = record(moved.index);
        movedRecord->chunk = chunkIndex;
        movedRecord->row = row;
    }
    --lastChunk.count;
    --archetype->entityCount;
    if (lastChunk.count == 0) {
        heapAllocator().deallocate(lastChunk.memory, archetype->chunkBytes, kChunkAlignment);
        archetype->chunks.pop();
    }
}

void World::destroyComponents(Archetype* archetype, u32 chunkIndex, u32 row) {
    Chunk& chunk = archetype->chunks[chunkIndex];
    for (u32 c = 0; c < archetype->columns.size(); ++c) {
        const ComponentInfo& info = *archetype->columns[c].info;
        if (!info.trivial) {
            info.destruct(archetype->component(chunk, c, row));
        }
    }
}

void World::moveEntity(Entity entity, EntityRecord& rec, Archetype* to, ComponentId added, void* value) {
    Archetype* from = rec.archetype;
    const u32 oldChunkIndex = rec.chunk;
    const u32 oldRow = rec.row;
    u32 newChunkIndex = 0;
    u32 newRow = 0;
    allocateRow(to, entity, newChunkIndex, newRow);
    Chunk& oldChunk = from->chunks[oldChunkIndex];
    Chunk& newChunk = to->chunks[newChunkIndex];
    const u32 now = tick();
    for (u32 c = 0; c < to->columns.size(); ++c) {
        const Column& column = to->columns[c];
        void* destination = to->component(newChunk, c, newRow);
        const i32 oldColumn = from->column(column.id);
        if (oldColumn >= 0) {
            void* source = from->component(oldChunk, static_cast<u32>(oldColumn), oldRow);
            if (column.info->trivial) {
                __builtin_memcpy(destination, source, column.size);
            } else {
                column.info->relocate(destination, source);
            }
            to->addedTicks(newChunk, c)[newRow] = from->addedTicks(oldChunk, static_cast<u32>(oldColumn))[oldRow];
            to->changedTicks(newChunk, c)[newRow] = from->changedTicks(oldChunk, static_cast<u32>(oldColumn))[oldRow];
        } else {
            NT_ASSERT(column.id == added, "moveEntity: unexpected new component");
            if (value) {
                column.info->move(destination, value);
            } else {
                NT_ASSERT(column.info->construct, "component is not default-constructible");
                column.info->construct(destination);
            }
            to->addedTicks(newChunk, c)[newRow] = now;
            to->changedTicks(newChunk, c)[newRow] = now;
        }
    }
    // Components the new archetype lacks (the removed one) are destroyed.
    for (u32 c = 0; c < from->columns.size(); ++c) {
        if (to->column(from->columns[c].id) < 0 && !from->columns[c].info->trivial) {
            from->columns[c].info->destruct(from->component(oldChunk, c, oldRow));
        }
    }
    rec.archetype = to;
    rec.chunk = newChunkIndex;
    rec.row = newRow;
    freeRow(from, oldChunkIndex, oldRow);
}

// --- Creating and destroying -------------------------------------------------------------------

Entity World::createWith(const ComponentId* ids, void** values, u32 count) {
    NT_ASSERT(!iterating(), "structural change during iteration: use a CommandBuffer");
    // Sort the (id, value) pairs by id (few of them: insertion sort).
    ComponentId sortedIds[64];
    void* sortedValues[64];
    NT_ASSERT(count <= 64, "too many components at once");
    u32 n = 0;
    for (u32 i = 0; i < count; ++i) {
        u32 position = n;
        while (position > 0 && sortedIds[position - 1] > ids[i]) {
            sortedIds[position] = sortedIds[position - 1];
            sortedValues[position] = sortedValues[position - 1];
            --position;
        }
        sortedIds[position] = ids[i];
        sortedValues[position] = values[i];
        ++n;
    }
    Archetype* archetype = archetypeFor(Span<const ComponentId>(sortedIds, n));
    const Entity entity = allocateEntity();
    EntityRecord* rec = record(entity.index);
    allocateRow(archetype, entity, rec->chunk, rec->row);
    rec->archetype = archetype;
    Chunk& chunk = archetype->chunks[rec->chunk];
    const u32 now = tick();
    for (u32 c = 0; c < archetype->columns.size(); ++c) {
        const Column& column = archetype->columns[c];
        for (u32 i = 0; i < n; ++i) {
            if (sortedIds[i] == column.id) {
                column.info->move(archetype->component(chunk, c, rec->row), sortedValues[i]);
                break;
            }
        }
        archetype->addedTicks(chunk, c)[rec->row] = now;
        archetype->changedTicks(chunk, c)[rec->row] = now;
    }
    ++m_aliveCount;
    return entity;
}

Entity World::create() { return createWith(nullptr, nullptr, 0); }

void World::destroy(Entity entity) {
    EntityRecord* rec = liveRecord(entity);
    if (!rec) return;
    NT_ASSERT(!iterating(), "structural change during iteration: use a CommandBuffer");
    if (rec->archetype) {
        // Detach from the hierarchy: leave the parent's list; children become roots.
        if (hasComponent(entity, componentId<Parent>())) {
            removeParent(*this, entity);
        }
        if (const Children* children = get<Children>(entity)) {
            Array<Entity> orphans = children->entities;
            for (Entity child : orphans) {
                removeParent(*this, child);
            }
        }
        rec = liveRecord(entity);
        destroyComponents(rec->archetype, rec->chunk, rec->row);
        freeRow(rec->archetype, rec->chunk, rec->row);
        --m_aliveCount;
    }
    SpinLockGuard guard(m_entityLock);
    rec->archetype = nullptr;
    rec->reserved = false;
    rec->generation = rec->generation + 1 == 0 ? 1 : rec->generation + 1;
    rec->nextFree = m_freeHead;
    m_freeHead = entity.index;
}

void World::destroyRecursive(Entity entity) {
    if (!alive(entity)) return;
    if (const Children* children = get<Children>(entity)) {
        Array<Entity> list = children->entities;
        for (Entity child : list) {
            destroyRecursive(child);
        }
    }
    destroy(entity);
}

// --- Components --------------------------------------------------------------------------------

void* World::addComponent(Entity entity, ComponentId id, void* value) {
    EntityRecord* rec = liveRecord(entity);
    if (!rec) return nullptr;
    if (rec->reserved) {
        createReserved(entity);
        rec = liveRecord(entity);
    }
    const ComponentInfo& info = componentInfo(id);
    Archetype* archetype = rec->archetype;
    if (archetype->mask.test(id)) {
        const i32 column = archetype->column(id);
        if (column < 0) return nullptr; // a tag, present already
        Chunk& chunk = archetype->chunks[rec->chunk];
        void* component = archetype->component(chunk, static_cast<u32>(column), rec->row);
        if (value) { // assign: replace the old value
            info.destruct(component);
            info.move(component, value);
        }
        archetype->changedTicks(chunk, static_cast<u32>(column))[rec->row] = tick();
        return component;
    }
    NT_ASSERT(!iterating(), "structural change during iteration: use a CommandBuffer");
    moveEntity(entity, *rec, archetypeWith(archetype, id), id, value);
    const i32 column = rec->archetype->column(id);
    return column < 0 ? nullptr : rec->archetype->component(rec->archetype->chunks[rec->chunk], static_cast<u32>(column), rec->row);
}

bool World::removeComponent(Entity entity, ComponentId id) {
    EntityRecord* rec = liveRecord(entity);
    if (!rec || !rec->archetype || !rec->archetype->mask.test(id)) return false;
    NT_ASSERT(!iterating(), "structural change during iteration: use a CommandBuffer");
    moveEntity(entity, *rec, archetypeWithout(rec->archetype, id), kInvalidComponent, nullptr);
    return true;
}

bool World::hasComponent(Entity entity, ComponentId id) const {
    const EntityRecord* rec = liveRecord(entity);
    return rec && rec->archetype && rec->archetype->mask.test(id);
}

const void* World::getComponent(Entity entity, ComponentId id) const {
    const EntityRecord* rec = liveRecord(entity);
    if (!rec || !rec->archetype) return nullptr;
    const i32 column = rec->archetype->column(id);
    return column < 0 ? nullptr : rec->archetype->component(rec->archetype->chunks[rec->chunk], static_cast<u32>(column), rec->row);
}

void* World::getComponentMut(Entity entity, ComponentId id) {
    EntityRecord* rec = liveRecord(entity);
    if (!rec || !rec->archetype) return nullptr;
    const i32 column = rec->archetype->column(id);
    if (column < 0) return nullptr;
    Chunk& chunk = rec->archetype->chunks[rec->chunk];
    rec->archetype->changedTicks(chunk, static_cast<u32>(column))[rec->row] = tick();
    return rec->archetype->component(chunk, static_cast<u32>(column), rec->row);
}

u32 World::addedTick(Entity entity, ComponentId id) const {
    const EntityRecord* rec = liveRecord(entity);
    if (!rec || !rec->archetype) return 0;
    const i32 column = rec->archetype->column(id);
    return column < 0 ? 0 : rec->archetype->addedTicks(rec->archetype->chunks[rec->chunk], static_cast<u32>(column))[rec->row];
}

u32 World::changedTick(Entity entity, ComponentId id) const {
    const EntityRecord* rec = liveRecord(entity);
    if (!rec || !rec->archetype) return 0;
    const i32 column = rec->archetype->column(id);
    return column < 0 ? 0 : rec->archetype->changedTicks(rec->archetype->chunks[rec->chunk], static_cast<u32>(column))[rec->row];
}

Span<const ComponentId> World::componentsOf(Entity entity) const {
    const EntityRecord* rec = liveRecord(entity);
    if (!rec || !rec->archetype) return {};
    return Span<const ComponentId>(rec->archetype->components.data(), rec->archetype->components.size());
}

// --- Resources ---------------------------------------------------------------------------------

void* World::setResourceRaw(ComponentId id, void* value) {
    const ComponentInfo& info = componentInfo(id);
    if (void** existing = m_resources.find(id)) {
        info.destruct(*existing);
        info.move(*existing, value);
        return *existing;
    }
    void* storage = heapAllocator().allocate(info.size ? info.size : 1, info.alignment > 16 ? info.alignment : 16);
    info.move(storage, value);
    m_resources.insert(id, storage);
    return storage;
}

void* World::resourceRaw(ComponentId id) const {
    void* const* found = m_resources.find(id);
    return found ? *found : nullptr;
}

void World::removeResourceRaw(ComponentId id) {
    void** found = m_resources.find(id);
    if (!found) return;
    const ComponentInfo& info = componentInfo(id);
    void* storage = *found;
    info.destruct(storage);
    heapAllocator().deallocate(storage, info.size ? info.size : 1, info.alignment > 16 ? info.alignment : 16);
    m_resources.remove(id);
}

Array<ComponentId> World::resourceTypes() const {
    Array<ComponentId> ids;
    for (const auto& entry : m_resources) ids.push(entry.key);
    sort(Span<ComponentId>(ids.data(), ids.size()));
    return ids;
}

// --- Time, commands, prefabs ---------------------------------------------------------------------

void World::update() {
    {
        SpinLockGuard guard(m_eventsLock);
        for (auto& entry : m_events) entry.value->update();
    }
    advanceTick();
}

void World::apply(CommandBuffer& commands) {
    NT_ASSERT(&commands.world() == this, "command buffer belongs to another world");
    NT_ASSERT(!iterating(), "World::apply during iteration");
    commands.apply();
}

Entity World::instantiate(Entity prefab, Entity into) { return instantiate(*this, prefab, into); }

Entity World::instantiate(const World& source, Entity prefab, Entity into) {
    const EntityRecord* sourceRecord = source.liveRecord(prefab);
    if (!sourceRecord || !sourceRecord->archetype) return Entity::null();
    NT_ASSERT(!iterating(), "structural change during iteration: use a CommandBuffer");
    const Archetype* sourceArchetype = sourceRecord->archetype;
    // The copy's components: all but the Prefab tag and the hierarchy (rebuilt below).
    const ComponentId skipped[] = {componentId<Prefab>(), componentId<Parent>(), componentId<Children>()};
    Array<ComponentId> ids;
    for (ComponentId id : sourceArchetype->components) {
        if (id != skipped[0] && id != skipped[1] && id != skipped[2]) ids.push(id);
    }
    Archetype* archetype = archetypeFor(Span<const ComponentId>(ids.data(), ids.size()));

    Entity entity = into;
    if (entity.isNull() || !liveRecord(entity) || !liveRecord(entity)->reserved) {
        entity = allocateEntity();
    }
    EntityRecord* rec = record(entity.index);
    rec->reserved = false;
    allocateRow(archetype, entity, rec->chunk, rec->row);
    rec->archetype = archetype;
    ++m_aliveCount;

    const Chunk& sourceChunk = sourceArchetype->chunks[sourceRecord->chunk];
    Chunk& chunk = archetype->chunks[rec->chunk];
    const u32 now = tick();
    for (u32 c = 0; c < archetype->columns.size(); ++c) {
        const Column& column = archetype->columns[c];
        const i32 sourceColumn = sourceArchetype->column(column.id);
        const void* value = sourceArchetype->component(sourceChunk, static_cast<u32>(sourceColumn), sourceRecord->row);
        void* destination = archetype->component(chunk, c, rec->row);
        if (column.info->trivial) {
            __builtin_memcpy(destination, value, column.size);
        } else {
            NT_ASSERT(column.info->copy, "instantiate: component is not copyable");
            column.info->copy(destination, value);
        }
        archetype->addedTicks(chunk, c)[rec->row] = now;
        archetype->changedTicks(chunk, c)[rec->row] = now;
    }
    copyEntityHierarchy(source, prefab, entity);
    return entity;
}

void World::copyEntityHierarchy(const World& source, Entity original, Entity copy) {
    const Children* children = source.get<Children>(original);
    if (!children) return;
    Array<Entity> list = children->entities; // (source may be this world: copy the list first)
    for (Entity child : list) {
        const Entity childCopy = instantiate(source, child);
        if (!childCopy.isNull()) setParent(*this, childCopy, copy);
    }
}

} // namespace nt::ecs
