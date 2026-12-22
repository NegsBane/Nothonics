#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/HashMap.h>

namespace nt {

// Large fixed-size blocks handed out per tag (for example "frame 1042 render data"). Within a
// tag, allocation is a bump inside the tag's current block. freeTag() returns all of that tag's
// blocks at once for reuse. Blocks come from OS pages and are reused, never returned until the
// heap is destroyed. Thread-safe.
class TaggedHeap {
public:
    explicit TaggedHeap(usize blockSize = usize(2) << 20);
    ~TaggedHeap();
    TaggedHeap(const TaggedHeap&) = delete;
    TaggedHeap& operator=(const TaggedHeap&) = delete;

    // size must fit in one block. Returns nullptr when the OS is out of memory.
    void* allocate(u64 tag, usize size, usize alignment = kDefaultAlignment);
    void freeTag(u64 tag);

    usize blockSize() const { return m_blockSize; }
    usize usableBlockSize() const { return m_blockSize - kHeaderSize; }
    u32 blocksInUse() const;
    u32 freeBlockCount() const;

private:
    struct Block {
        Block* next;
    };
    struct TagState {
        Block* blocks = nullptr; // most recent first
        usize offset = 0;        // into the most recent block
    };
    static constexpr usize kHeaderSize = 64;

    Block* takeBlock();

    usize m_blockSize;
    mutable SpinLock m_lock;
    HashMap<u64, TagState> m_tags;
    Block* m_freeBlocks = nullptr;
    Block* m_allBlocks[1024] = {}; // every block ever created, for release on destruction
    u32 m_blockCount = 0;
    u32 m_freeCount = 0;
};

// An Allocator that allocates from one tag of a TaggedHeap (deallocate is a no-op).
class TaggedAllocator final : public Allocator {
public:
    TaggedAllocator(TaggedHeap& heap, u64 tag) : m_heap(&heap), m_tag(tag) {}
    void* allocate(usize size, usize alignment) override { return m_heap->allocate(m_tag, size, alignment); }
    void deallocate(void*, usize, usize) override {}

private:
    TaggedHeap* m_heap;
    u64 m_tag;
};

} // namespace nt
