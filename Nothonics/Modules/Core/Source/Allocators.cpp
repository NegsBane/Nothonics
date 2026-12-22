#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/FrameAllocator.h>
#include <Nothonics/Core/LinearAllocator.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/PoolAllocator.h>
#include <Nothonics/Core/StackAllocator.h>
#include <Nothonics/Core/TaggedHeap.h>
#include <Nothonics/Core/TrackingAllocator.h>
#include <Nothonics/Core/VirtualMemory.h>

namespace nt {

// --- LinearAllocator ----------------------------------------------------------------------------

namespace {
constexpr usize kLinearHeaderSize = alignUp(sizeof(void*) * 2, kDefaultAlignment);
}

LinearAllocator::LinearAllocator(void* buffer, usize size) : m_data(static_cast<u8*>(buffer)), m_capacity(size) {}

LinearAllocator::LinearAllocator(usize blockSize, Allocator& parent) : m_parent(&parent), m_blockSize(blockSize) {}

LinearAllocator::~LinearAllocator() { releaseBlocksAfter(nullptr); }

u8* LinearAllocator::blockData(void* block) const { return static_cast<u8*>(block) + kLinearHeaderSize; }

bool LinearAllocator::addBlock(usize minimumSize) {
    const usize usable = minimumSize > m_blockSize ? minimumSize : m_blockSize;
    void* memory = m_parent->allocate(kLinearHeaderSize + usable, kDefaultAlignment);
    if (!memory) {
        return false;
    }
    auto* header = static_cast<BlockHeader*>(memory);
    header->previous = static_cast<BlockHeader*>(m_block);
    header->size = usable;
    m_block = header;
    m_data = blockData(header);
    m_capacity = usable;
    m_offset = 0;
    return true;
}

void* LinearAllocator::allocate(usize size, usize alignment) {
    if (alignment < kDefaultAlignment) {
        alignment = kDefaultAlignment;
    }
    if (m_data) {
        const usize start = alignUp(reinterpret_cast<uptr>(m_data) + m_offset, alignment) - reinterpret_cast<uptr>(m_data);
        if (start + size <= m_capacity) {
            m_offset = start + size;
            return m_data + start;
        }
    }
    if (!m_parent || !addBlock(size + alignment)) {
        return nullptr;
    }
    const usize start = alignUp(reinterpret_cast<uptr>(m_data), alignment) - reinterpret_cast<uptr>(m_data);
    m_offset = start + size;
    return m_data + start;
}

void LinearAllocator::releaseBlocksAfter(void* keep) {
    while (m_block && m_block != keep) {
        auto* header = static_cast<BlockHeader*>(m_block);
        m_block = header->previous;
        m_parent->deallocate(header, kLinearHeaderSize + header->size, kDefaultAlignment);
    }
    if (m_block) {
        auto* header = static_cast<BlockHeader*>(m_block);
        m_data = blockData(header);
        m_capacity = header->size;
    } else if (m_parent) {
        m_data = nullptr;
        m_capacity = 0;
    }
}

void LinearAllocator::rewind(Marker marker) {
    if (m_parent) {
        releaseBlocksAfter(marker.block);
    }
    m_offset = marker.offset;
}

void LinearAllocator::reset() {
    if (m_parent && m_block) {
        void* first = m_block;
        while (static_cast<BlockHeader*>(first)->previous) {
            first = static_cast<BlockHeader*>(first)->previous;
        }
        releaseBlocksAfter(first);
    }
    m_offset = 0;
}

// --- StackAllocator -----------------------------------------------------------------------------

StackAllocator::StackAllocator(void* buffer, usize size) : m_data(static_cast<u8*>(buffer)), m_capacity(size) {}

StackAllocator::StackAllocator(usize size, Allocator& parent)
    : m_data(static_cast<u8*>(parent.allocate(size, kDefaultAlignment))), m_capacity(size), m_parent(&parent) {
    NT_VERIFY(m_data != nullptr, "StackAllocator buffer allocation failed");
}

StackAllocator::~StackAllocator() {
    if (m_parent) {
        m_parent->deallocate(m_data, m_capacity, kDefaultAlignment);
    }
}

void* StackAllocator::allocate(usize size, usize alignment) {
    if (alignment < alignof(Header)) {
        alignment = alignof(Header);
    }
    const uptr base = reinterpret_cast<uptr>(m_data);
    const uptr aligned = alignUp(base + m_offset + sizeof(Header), alignment);
    if (aligned + size > base + m_capacity) {
        return nullptr;
    }
    auto* header = reinterpret_cast<Header*>(aligned - sizeof(Header));
    header->previousOffset = m_offset;
    header->previousTop = m_top;
    m_offset = aligned + size - base;
    m_top = reinterpret_cast<void*>(aligned);
    return m_top;
}

void StackAllocator::deallocate(void* pointer, usize, usize) {
    if (!pointer) {
        return;
    }
    NT_ASSERT(pointer == m_top, "StackAllocator: deallocation out of LIFO order");
    const auto* header = reinterpret_cast<const Header*>(static_cast<u8*>(pointer) - sizeof(Header));
    m_offset = header->previousOffset;
    m_top = header->previousTop;
}

void StackAllocator::reset() {
    m_offset = 0;
    m_top = nullptr;
}

// --- PoolAllocator ------------------------------------------------------------------------------

PoolAllocator::PoolAllocator(usize elementSize, usize elementAlignment, u32 elementsPerChunk, Allocator& parent)
    : m_alignment(elementAlignment > alignof(FreeNode) ? elementAlignment : alignof(FreeNode)),
      m_elementsPerChunk(elementsPerChunk), m_parent(&parent) {
    const usize size = elementSize > sizeof(FreeNode) ? elementSize : sizeof(FreeNode);
    m_stride = alignUp(size, m_alignment);
    NT_ASSERT(elementsPerChunk > 0, "PoolAllocator needs at least one element per chunk");
}

PoolAllocator::~PoolAllocator() {
    NT_ASSERT(m_live == 0, "PoolAllocator destroyed with live allocations");
    const usize chunkBytes = alignUp(sizeof(ChunkHeader), m_alignment) + m_stride * m_elementsPerChunk;
    while (m_chunks) {
        ChunkHeader* next = m_chunks->next;
        m_parent->deallocate(m_chunks, chunkBytes, m_alignment > kDefaultAlignment ? m_alignment : kDefaultAlignment);
        m_chunks = next;
    }
}

bool PoolAllocator::addChunk() {
    const usize headerBytes = alignUp(sizeof(ChunkHeader), m_alignment);
    const usize chunkBytes = headerBytes + m_stride * m_elementsPerChunk;
    void* memory = m_parent->allocate(chunkBytes, m_alignment > kDefaultAlignment ? m_alignment : kDefaultAlignment);
    if (!memory) {
        return false;
    }
    auto* chunk = static_cast<ChunkHeader*>(memory);
    chunk->next = m_chunks;
    m_chunks = chunk;
    u8* elements = static_cast<u8*>(memory) + headerBytes;
    for (u32 i = m_elementsPerChunk; i > 0; --i) { // push in reverse so allocation order is ascending
        auto* node = reinterpret_cast<FreeNode*>(elements + (i - 1) * m_stride);
        node->next = m_free;
        m_free = node;
    }
    m_capacity += m_elementsPerChunk;
    return true;
}

void* PoolAllocator::allocate(usize size, usize alignment) {
    NT_ASSERT(size <= m_stride && alignment <= m_alignment, "PoolAllocator request exceeds the element size or alignment");
    NT_UNUSED(size);
    NT_UNUSED(alignment);
    if (!m_free && !addChunk()) {
        return nullptr;
    }
    FreeNode* node = m_free;
    m_free = node->next;
    ++m_live;
    return node;
}

void PoolAllocator::deallocate(void* pointer, usize, usize) {
    if (!pointer) {
        return;
    }
    auto* node = static_cast<FreeNode*>(pointer);
    node->next = m_free;
    m_free = node;
    --m_live;
}

// --- FrameAllocator -----------------------------------------------------------------------------

FrameAllocator::FrameAllocator(usize blockSize, u32 frameCount, Allocator& parent) : m_frameCount(frameCount) {
    NT_ASSERT(frameCount >= 1 && frameCount <= kMaxFrames, "FrameAllocator supports 1 to kMaxFrames frames");
    for (u32 i = 0; i < m_frameCount; ++i) {
        NT_PLACEMENT_NEW(frame(i)) LinearAllocator(blockSize, parent);
    }
}

FrameAllocator::~FrameAllocator() {
    for (u32 i = 0; i < m_frameCount; ++i) {
        frame(i)->~LinearAllocator();
    }
}

void FrameAllocator::beginFrame() {
    m_index = (m_index + 1) % m_frameCount;
    current().reset();
}

// --- TaggedHeap ---------------------------------------------------------------------------------

TaggedHeap::TaggedHeap(usize blockSize) : m_blockSize(alignUp(blockSize, vm::pageSize())) {}

TaggedHeap::~TaggedHeap() {
    for (u32 i = 0; i < m_blockCount; ++i) {
        vm::release(m_allBlocks[i], m_blockSize);
    }
}

TaggedHeap::Block* TaggedHeap::takeBlock() {
    if (m_freeBlocks) {
        Block* block = m_freeBlocks;
        m_freeBlocks = block->next;
        --m_freeCount;
        return block;
    }
    if (m_blockCount == NT_ARRAY_COUNT(m_allBlocks)) {
        NT_LOG_ERROR("Memory", "TaggedHeap: block limit reached");
        return nullptr;
    }
    auto* block = static_cast<Block*>(vm::allocate(m_blockSize));
    if (block) {
        m_allBlocks[m_blockCount++] = block;
    }
    return block;
}

void* TaggedHeap::allocate(u64 tag, usize size, usize alignment) {
    NT_ASSERT(size + alignment <= usableBlockSize(), "TaggedHeap allocation larger than a block");
    SpinLockGuard guard(m_lock);
    TagState& state = m_tags[tag];
    if (state.blocks) {
        const uptr base = reinterpret_cast<uptr>(state.blocks) + kHeaderSize;
        const uptr start = alignUp(base + state.offset, alignment);
        if (start + size <= base + usableBlockSize()) {
            state.offset = start + size - base;
            return reinterpret_cast<void*>(start);
        }
    }
    Block* block = takeBlock();
    if (!block) {
        return nullptr;
    }
    block->next = state.blocks;
    state.blocks = block;
    const uptr base = reinterpret_cast<uptr>(block) + kHeaderSize;
    const uptr start = alignUp(base, alignment);
    state.offset = start + size - base;
    return reinterpret_cast<void*>(start);
}

void TaggedHeap::freeTag(u64 tag) {
    SpinLockGuard guard(m_lock);
    TagState* state = m_tags.find(tag);
    if (!state) {
        return;
    }
    Block* block = state->blocks;
    while (block) {
        Block* next = block->next;
        block->next = m_freeBlocks;
        m_freeBlocks = block;
        ++m_freeCount;
        block = next;
    }
    m_tags.remove(tag);
}

u32 TaggedHeap::blocksInUse() const {
    SpinLockGuard guard(m_lock);
    return m_blockCount - m_freeCount;
}

u32 TaggedHeap::freeBlockCount() const {
    SpinLockGuard guard(m_lock);
    return m_freeCount;
}

// --- TrackingAllocator --------------------------------------------------------------------------

TrackingAllocator::TrackingAllocator(const char* name, Allocator& parent, bool recordAllocations)
    : m_name(name), m_parent(&parent), m_record(recordAllocations) {}

TrackingAllocator::~TrackingAllocator() {
    if (leakCount() > 0) {
        reportLeaks();
    }
}

void* TrackingAllocator::allocate(usize size, usize alignment) {
    void* pointer = m_parent->allocate(size, alignment);
    if (!pointer) {
        return nullptr;
    }
    SpinLockGuard guard(m_lock);
    m_stats.currentBytes += size;
    if (m_stats.currentBytes > m_stats.peakBytes) {
        m_stats.peakBytes = m_stats.currentBytes;
    }
    ++m_stats.currentAllocations;
    ++m_stats.totalAllocations;
    if (m_record) {
        m_live.insert(pointer, Record{size, alignment, m_stats.totalAllocations});
    }
    return pointer;
}

void TrackingAllocator::deallocate(void* pointer, usize size, usize alignment) {
    if (!pointer) {
        return;
    }
    {
        SpinLockGuard guard(m_lock);
        if (m_record) {
            const Record* record = m_live.find(pointer);
            NT_ASSERT(record != nullptr, "TrackingAllocator: freeing an unknown pointer (double free?)");
            NT_ASSERT(!record || record->size == size, "TrackingAllocator: deallocation size does not match");
            m_live.remove(pointer);
        }
        m_stats.currentBytes -= size;
        --m_stats.currentAllocations;
    }
    m_parent->deallocate(pointer, size, alignment);
}

AllocationStats TrackingAllocator::stats() const {
    SpinLockGuard guard(m_lock);
    return m_stats;
}

u32 TrackingAllocator::leakCount() const {
    SpinLockGuard guard(m_lock);
    return m_record ? m_live.size() : static_cast<u32>(m_stats.currentAllocations);
}

u32 TrackingAllocator::reportLeaks(u32 limit) const {
    SpinLockGuard guard(m_lock);
    const u32 count = m_record ? m_live.size() : static_cast<u32>(m_stats.currentAllocations);
    if (count == 0) {
        return 0;
    }
    NT_LOG_WARNING("Memory", "%s: %u leaked allocation(s), %zu bytes", m_name, count, m_stats.currentBytes);
    u32 reported = 0;
    for (const auto& entry : m_live) {
        if (reported++ == limit) {
            break;
        }
        NT_LOG_WARNING("Memory", "  leak #%llu: %zu bytes at %p", static_cast<unsigned long long>(entry.value.sequence),
                       entry.value.size, entry.key);
    }
    return count;
}

} // namespace nt
