#pragma once

// Two-level segregated fit allocator for ranges of an external resource (GPU memory blocks,
// descriptor ranges). It manages offsets only, never touches the memory, and allocates and
// frees in constant time with low fragmentation.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Types.h>

namespace nt::rhi {

class TlsfAllocator {
public:
    struct Allocation {
        u64 offset = 0;
        u64 size = 0;
        u32 node = 0xFFFFFFFFu; // internal
        bool valid() const { return node != 0xFFFFFFFFu; }
    };

    TlsfAllocator() = default;
    explicit TlsfAllocator(u64 size) { reset(size); }

    // Forgets every allocation and makes [0, size) free.
    void reset(u64 size);
    // Alignment must be a power of two. Returns an invalid allocation when nothing fits.
    Allocation allocate(u64 size, u64 alignment = 1);
    void free(const Allocation& allocation);

    u64 capacity() const { return m_capacity; }
    u64 freeBytes() const { return m_free; }
    u64 largestFreeRange() const;
    u32 allocationCount() const { return m_allocations; }
    bool empty() const { return m_allocations == 0; }

private:
    static constexpr u32 kFirstLevels = 64;
    static constexpr u32 kSecondLevelBits = 4;
    static constexpr u32 kSecondLevels = 1u << kSecondLevelBits;
    static constexpr u32 kNone = 0xFFFFFFFFu;

    struct Node {
        u64 offset;
        u64 size;
        u32 prevPhysical; // neighbors in address order
        u32 nextPhysical;
        u32 prevFree; // free list links (when free)
        u32 nextFree;
        bool free;
    };

    static void mapping(u64 size, u32& first, u32& second);
    u32 newNode();
    void insertFree(u32 node);
    void removeFree(u32 node);
    u32 findFree(u64 size) const;

    Array<Node> m_nodes;
    Array<u32> m_unusedNodes;
    u64 m_firstBitmap = 0;
    u32 m_secondBitmap[kFirstLevels] = {};
    u32 m_heads[kFirstLevels][kSecondLevels];
    u64 m_capacity = 0;
    u64 m_free = 0;
    u32 m_allocations = 0;
};

} // namespace nt::rhi
