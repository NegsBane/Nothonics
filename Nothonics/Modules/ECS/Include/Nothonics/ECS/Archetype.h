#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/ECS/Component.h>

// Archetype storage (an implementation detail exposed for the inline query code).
//
// Every distinct set of component types is an archetype. Its entities live in fixed-size chunks;
// inside a chunk each component has its own contiguous array (structure of arrays), followed by
// per-row "added" and "changed" ticks for change detection:
//
//   [Entity x capacity][A x capacity][B x capacity]...[A added][A changed][B added][B changed]...
//
// Removing an entity moves the chunk's last row into the hole, so rows stay packed.
namespace nt::ecs::detail {

inline constexpr u32 kChunkBytes = 16 * 1024;

struct Column {
    ComponentId id;
    u32 dataOffset;
    u32 addedOffset;
    u32 changedOffset;
    u32 size;
    const ComponentInfo* info;
};

struct Chunk {
    u8* memory = nullptr;
    u32 count = 0;
};

struct Archetype {
    u32 index = 0;
    Array<ComponentId> components; // sorted; tags included
    ComponentMask mask;
    Array<Column> columns; // components with storage (not tags), in `components` order
    i16 columnOf[kMaxComponentTypes];
    u32 capacity = 0;   // rows per chunk
    u32 chunkBytes = 0; // bytes per chunk (kChunkBytes, or more for very large components)
    Array<Chunk> chunks;
    u32 entityCount = 0;
    bool prefab = false;
    HashMap<ComponentId, Archetype*> addEdges;    // this + component
    HashMap<ComponentId, Archetype*> removeEdges; // this - component

    Entity* entities(const Chunk& chunk) const { return reinterpret_cast<Entity*>(chunk.memory); }
    u8* data(const Chunk& chunk, u32 column) const { return chunk.memory + columns[column].dataOffset; }
    void* component(const Chunk& chunk, u32 column, u32 row) const { return data(chunk, column) + row * columns[column].size; }
    u32* addedTicks(const Chunk& chunk, u32 column) const {
        return reinterpret_cast<u32*>(chunk.memory + columns[column].addedOffset);
    }
    u32* changedTicks(const Chunk& chunk, u32 column) const {
        return reinterpret_cast<u32*>(chunk.memory + columns[column].changedOffset);
    }
    i32 column(ComponentId id) const { return id < kMaxComponentTypes ? columnOf[id] : -1; }
};

} // namespace nt::ecs::detail
