// After the allocator by Matt Conte: see Tlsf.h.
#include "Tlsf.h"

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Memory.h>

namespace nt {
namespace {

// Index of the lowest / highest set bit; -1 for zero.
int findFirstSet(u32 word) { return word ? __builtin_ctz(word) : -1; }
int findLastSet(usize word) {
    if (!word) {
        return -1;
    }
    return static_cast<int>(sizeof(usize) * 8 - 1) - (sizeof(usize) == 8 ? __builtin_clzll(word) : __builtin_clz(static_cast<u32>(word)));
}

} // namespace

// --- Block helpers ------------------------------------------------------------------------------

Tlsf::Block* Tlsf::fromPointer(const void* pointer) {
    return reinterpret_cast<Block*>(reinterpret_cast<uptr>(pointer) - kBlockStartOffset);
}

void* Tlsf::toPointer(const Block* block) { return reinterpret_cast<void*>(reinterpret_cast<uptr>(block) + kBlockStartOffset); }

Tlsf::Block* Tlsf::offsetToBlock(const void* pointer, isize offset) {
    return reinterpret_cast<Block*>(reinterpret_cast<uptr>(pointer) + static_cast<uptr>(offset));
}

Tlsf::Block* Tlsf::next(const Block* block) {
    NT_ASSERT(!isLast(block));
    return offsetToBlock(toPointer(block), static_cast<isize>(sizeOf(block) - kBlockHeaderOverhead));
}

Tlsf::Block* Tlsf::linkNext(Block* block) {
    Block* nextBlock = next(block);
    nextBlock->prevPhysical = block;
    return nextBlock;
}

void Tlsf::markAsFree(Block* block) {
    Block* nextBlock = linkNext(block);
    setPrevFree(nextBlock);
    setFree(block);
}

void Tlsf::markAsUsed(Block* block) {
    setPrevUsed(next(block));
    setUsed(block);
}

bool Tlsf::canSplit(const Block* block, usize size) { return sizeOf(block) >= sizeof(Block) + size; }

Tlsf::Block* Tlsf::split(Block* block, usize size) {
    Block* remaining = offsetToBlock(toPointer(block), static_cast<isize>(size - kBlockHeaderOverhead));
    const usize remainingSize = sizeOf(block) - (size + kBlockHeaderOverhead);
    NT_ASSERT(remainingSize >= kBlockSizeMin);
    remaining->size = 0;
    setSize(remaining, remainingSize);
    setSize(block, size);
    markAsFree(remaining);
    return remaining;
}

Tlsf::Block* Tlsf::absorb(Block* previous, Block* block) {
    previous->size += sizeOf(block) + kBlockHeaderOverhead; // flags of `previous` are kept
    linkNext(previous);
    return previous;
}

// --- Size mapping -------------------------------------------------------------------------------

void Tlsf::mappingInsert(usize size, u32& fl, u32& sl) {
    if (size < kSmallBlockSize) {
        fl = 0;
        sl = static_cast<u32>(size / (kSmallBlockSize / kSlIndexCount));
    } else {
        const int last = findLastSet(size);
        sl = static_cast<u32>(size >> (last - static_cast<int>(kSlIndexCountLog2))) ^ kSlIndexCount;
        fl = static_cast<u32>(last - static_cast<int>(kFlIndexShift - 1));
    }
}

// Rounds up to the next list so any block found there is large enough.
void Tlsf::mappingSearch(usize size, u32& fl, u32& sl) {
    if (size >= kSmallBlockSize) {
        const usize round = (usize(1) << (findLastSet(size) - static_cast<int>(kSlIndexCountLog2))) - 1;
        size += round;
    }
    mappingInsert(size, fl, sl);
}

usize Tlsf::adjustRequestSize(usize size, usize alignment) {
    if (size == 0) {
        return 0;
    }
    const usize aligned = alignUp(size, alignment);
    if (aligned >= kBlockSizeMax) {
        return 0;
    }
    return aligned > kBlockSizeMin ? aligned : kBlockSizeMin;
}

// --- Free lists ---------------------------------------------------------------------------------

Tlsf::Block* Tlsf::searchSuitableBlock(u32& fl, u32& sl) {
    u32 slMap = m_slBitmap[fl] & (~0u << sl);
    if (!slMap) {
        const u32 flMap = fl + 1 < 32 ? m_flBitmap & (~0u << (fl + 1)) : 0;
        if (!flMap) {
            return nullptr;
        }
        fl = static_cast<u32>(findFirstSet(flMap));
        slMap = m_slBitmap[fl];
    }
    sl = static_cast<u32>(findFirstSet(slMap));
    return m_blocks[fl][sl];
}

void Tlsf::removeFreeBlock(Block* block, u32 fl, u32 sl) {
    Block* previous = block->prevFree;
    Block* nextBlock = block->nextFree;
    nextBlock->prevFree = previous;
    previous->nextFree = nextBlock;
    if (m_blocks[fl][sl] == block) {
        m_blocks[fl][sl] = nextBlock;
        if (nextBlock == &m_null) {
            m_slBitmap[fl] &= ~(1u << sl);
            if (!m_slBitmap[fl]) {
                m_flBitmap &= ~(1u << fl);
            }
        }
    }
}

void Tlsf::insertFreeBlock(Block* block, u32 fl, u32 sl) {
    Block* current = m_blocks[fl][sl];
    block->nextFree = current;
    block->prevFree = &m_null;
    current->prevFree = block;
    m_blocks[fl][sl] = block;
    m_flBitmap |= 1u << fl;
    m_slBitmap[fl] |= 1u << sl;
}

void Tlsf::removeBlock(Block* block) {
    u32 fl = 0;
    u32 sl = 0;
    mappingInsert(sizeOf(block), fl, sl);
    removeFreeBlock(block, fl, sl);
}

void Tlsf::insertBlock(Block* block) {
    u32 fl = 0;
    u32 sl = 0;
    mappingInsert(sizeOf(block), fl, sl);
    insertFreeBlock(block, fl, sl);
}

Tlsf::Block* Tlsf::mergePrevious(Block* block) {
    if (isPrevFree(block)) {
        Block* previous = block->prevPhysical;
        removeBlock(previous);
        block = absorb(previous, block);
    }
    return block;
}

Tlsf::Block* Tlsf::mergeNext(Block* block) {
    Block* nextBlock = next(block);
    if (isFree(nextBlock)) {
        removeBlock(nextBlock);
        block = absorb(block, nextBlock);
    }
    return block;
}

void Tlsf::trimFree(Block* block, usize size) {
    if (canSplit(block, size)) {
        Block* remaining = split(block, size);
        linkNext(block);
        setPrevFree(remaining);
        insertBlock(remaining);
    }
}

Tlsf::Block* Tlsf::trimFreeLeading(Block* block, usize size) {
    Block* remaining = block;
    if (canSplit(block, size)) {
        remaining = split(block, size - kBlockHeaderOverhead);
        setPrevFree(remaining);
        linkNext(block);
        insertBlock(block);
    }
    return remaining;
}

Tlsf::Block* Tlsf::locateFree(usize size) {
    if (!size) {
        return nullptr;
    }
    u32 fl = 0;
    u32 sl = 0;
    mappingSearch(size, fl, sl);
    if (fl >= kFlIndexCount) {
        return nullptr;
    }
    Block* block = searchSuitableBlock(fl, sl);
    if (block && block != &m_null) {
        NT_ASSERT(sizeOf(block) >= size);
        removeFreeBlock(block, fl, sl);
        return block;
    }
    return nullptr;
}

void* Tlsf::prepareUsed(Block* block, usize size) {
    if (!block) {
        return nullptr;
    }
    trimFree(block, size);
    markAsUsed(block);
    return toPointer(block);
}

// --- Public API ---------------------------------------------------------------------------------

void Tlsf::initialize() {
    m_null.nextFree = &m_null;
    m_null.prevFree = &m_null;
    m_flBitmap = 0;
    for (u32 i = 0; i < kFlIndexCount; ++i) {
        m_slBitmap[i] = 0;
        for (u32 j = 0; j < kSlIndexCount; ++j) {
            m_blocks[i][j] = &m_null;
        }
    }
}

bool Tlsf::addPool(void* memory, usize bytes) {
    NT_ASSERT((reinterpret_cast<uptr>(memory) % kAlignSize) == 0, "Pool memory must be aligned");
    if (bytes <= poolOverhead()) {
        return false;
    }
    const usize poolBytes = alignDown(bytes - poolOverhead(), kAlignSize);
    if (poolBytes < kBlockSizeMin || poolBytes > kBlockSizeMax) {
        return false;
    }

    // The first block's header starts one header-overhead before the pool, so its prevPhysical
    // field (never read: the "previous" block is marked used) falls outside the pool.
    Block* block = offsetToBlock(memory, -static_cast<isize>(kBlockHeaderOverhead));
    block->size = 0;
    setSize(block, poolBytes);
    setFree(block);
    setPrevUsed(block);
    insertBlock(block);

    // Zero-size sentinel block at the end of the pool.
    Block* sentinel = linkNext(block);
    sentinel->size = 0;
    setUsed(sentinel);
    setPrevFree(sentinel);
    return true;
}

void* Tlsf::allocate(usize size, usize alignment) {
    if (alignment <= kAlignSize) {
        const usize adjusted = adjustRequestSize(size, kAlignSize);
        return prepareUsed(locateFree(adjusted), adjusted);
    }

    // Over-aligned: allocate with room for a gap, then split the gap off as a free block.
    const usize adjusted = adjustRequestSize(size, kAlignSize);
    const usize gapMinimum = sizeof(Block);
    const usize withGap = adjustRequestSize(adjusted + alignment + gapMinimum, alignment);
    Block* block = locateFree(withGap);
    if (!block) {
        return nullptr;
    }
    void* pointer = toPointer(block);
    void* aligned = alignPointer(pointer, alignment);
    usize gap = reinterpret_cast<uptr>(aligned) - reinterpret_cast<uptr>(pointer);
    if (gap && gap < gapMinimum) {
        // The gap is too small to hold a free block: move to the next aligned address.
        const usize gapRemaining = gapMinimum - gap;
        const usize offset = gapRemaining > alignment ? gapRemaining : alignment;
        aligned = alignPointer(reinterpret_cast<void*>(reinterpret_cast<uptr>(aligned) + offset), alignment);
        gap = reinterpret_cast<uptr>(aligned) - reinterpret_cast<uptr>(pointer);
    }
    if (gap) {
        block = trimFreeLeading(block, gap);
    }
    return prepareUsed(block, adjusted);
}

void Tlsf::free(void* pointer) {
    if (!pointer) {
        return;
    }
    Block* block = fromPointer(pointer);
    NT_ASSERT(!isFree(block), "Double free or invalid pointer");
    markAsFree(block);
    block = mergePrevious(block);
    block = mergeNext(block);
    insertBlock(block);
}

usize Tlsf::blockSize(const void* pointer) { return pointer ? sizeOf(fromPointer(pointer)) : 0; }

bool Tlsf::checkPool(const void* memory) const {
    const Block* block = offsetToBlock(memory, -static_cast<isize>(kBlockHeaderOverhead));
    bool previousFree = false;
    while (!isLast(block)) {
        if (isPrevFree(block) != previousFree) {
            return false;
        }
        if (isFree(block)) {
            if (previousFree) {
                return false; // adjacent free blocks must have been merged
            }
            u32 fl = 0;
            u32 sl = 0;
            mappingInsert(sizeOf(block), fl, sl);
            if (!(m_flBitmap & (1u << fl)) || !(m_slBitmap[fl] & (1u << sl))) {
                return false;
            }
        }
        previousFree = isFree(block);
        block = next(block);
    }
    return isPrevFree(block) == previousFree;
}

} // namespace nt
