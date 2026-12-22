#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// Fixed-size block allocator: O(1) allocate and free from an intrusive free list. Grows by
// chunks of elementsPerChunk blocks taken from the parent; chunks are released on destruction.
class PoolAllocator final : public Allocator {
public:
    PoolAllocator(usize elementSize, usize elementAlignment, u32 elementsPerChunk = 256,
                  Allocator& parent = heapAllocator());
    ~PoolAllocator();
    PoolAllocator(const PoolAllocator&) = delete;
    PoolAllocator& operator=(const PoolAllocator&) = delete;

    // size and alignment must not exceed the pool's element size and alignment.
    void* allocate(usize size, usize alignment) override;
    void deallocate(void* pointer, usize size, usize alignment) override;

    u32 liveCount() const { return m_live; }
    u32 capacity() const { return m_capacity; }

private:
    struct FreeNode {
        FreeNode* next;
    };
    struct ChunkHeader {
        ChunkHeader* next;
    };

    bool addChunk();

    usize m_stride;
    usize m_alignment;
    u32 m_elementsPerChunk;
    Allocator* m_parent;
    FreeNode* m_free = nullptr;
    ChunkHeader* m_chunks = nullptr;
    u32 m_live = 0;
    u32 m_capacity = 0;
};

// Typed object pool on a PoolAllocator.
template <typename T>
class ObjectPool {
public:
    explicit ObjectPool(u32 objectsPerChunk = 256, Allocator& parent = heapAllocator())
        : m_pool(sizeof(T), alignof(T), objectsPerChunk, parent) {}

    template <typename... Args>
    T* create(Args&&... args) {
        void* memory = m_pool.allocate(sizeof(T), alignof(T));
        return memory ? NT_PLACEMENT_NEW(memory) T(nt::forward<Args>(args)...) : nullptr;
    }

    void destroy(T* object) {
        if (object) {
            object->~T();
            m_pool.deallocate(object, sizeof(T), alignof(T));
        }
    }

    u32 liveCount() const { return m_pool.liveCount(); }

private:
    PoolAllocator m_pool;
};

} // namespace nt
