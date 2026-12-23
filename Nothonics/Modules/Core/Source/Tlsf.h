#pragma once

#include <Nothonics/Core/Types.h>

namespace nt {

// Two-Level Segregated Fit allocator (Masmano et al., 2004): O(1) allocate and free with low
// fragmentation, over caller-provided memory pools. Not thread-safe; callers lock.
//
// A C++ version of the allocator by Matt Conte (github.com/mattconte/tlsf), copyright (c) 2006-2016, Matt Conte, under
// the BSD license: see THIRD_PARTY_NOTICES.txt.
//
// Free blocks are kept in segregated lists indexed by a first level (power of two) and a second
// level (32 linear subdivisions); two bitmaps find a suitable list with bit scans.
class Tlsf {
public:
    static constexpr usize kAlignSizeLog2 = sizeof(void*) == 8 ? 3 : 2;
    static constexpr usize kAlignSize = usize(1) << kAlignSizeLog2;

    void initialize();

    // memory must be kAlignSize-aligned. Returns false if the pool is too small or too large.
    bool addPool(void* memory, usize bytes);

    // Returns nullptr when no pool has a large enough free block.
    void* allocate(usize size, usize alignment);
    void free(void* pointer);

    // Usable size of an allocated block.
    static usize blockSize(const void* pointer);

    // Bytes of a pool consumed by bookkeeping.
    static constexpr usize poolOverhead() { return 2 * kBlockHeaderOverhead; }

    // Walks a pool and verifies its blocks and free lists. For tests and debugging.
    bool checkPool(const void* memory) const;

private:
    static constexpr u32 kSlIndexCountLog2 = 5;
    static constexpr u32 kSlIndexCount = 1u << kSlIndexCountLog2;
    static constexpr u32 kFlIndexMax = sizeof(void*) == 8 ? 32 : 30;
    static constexpr u32 kFlIndexShift = kSlIndexCountLog2 + kAlignSizeLog2;
    static constexpr u32 kFlIndexCount = kFlIndexMax - kFlIndexShift + 1;
    static constexpr usize kSmallBlockSize = usize(1) << kFlIndexShift;

    // A block's header. prevPhysical lives at the end of the previous block and is only valid
    // when that block is free; size and the free-list links make up the rest.
    struct Block {
        Block* prevPhysical;
        usize size; // low bits hold the flags below
        Block* nextFree;
        Block* prevFree;
    };

    static constexpr usize kFreeBit = 1;
    static constexpr usize kPrevFreeBit = 2;
    static constexpr usize kBlockHeaderOverhead = sizeof(usize);
    static constexpr usize kBlockStartOffset = __builtin_offsetof(Block, size) + sizeof(usize);
    static constexpr usize kBlockSizeMin = sizeof(Block) - sizeof(Block*);
    static constexpr usize kBlockSizeMax = usize(1) << kFlIndexMax;

    static usize sizeOf(const Block* block) { return block->size & ~(kFreeBit | kPrevFreeBit); }
    static void setSize(Block* block, usize size) { block->size = size | (block->size & (kFreeBit | kPrevFreeBit)); }
    static bool isLast(const Block* block) { return sizeOf(block) == 0; }
    static bool isFree(const Block* block) { return (block->size & kFreeBit) != 0; }
    static void setFree(Block* block) { block->size |= kFreeBit; }
    static void setUsed(Block* block) { block->size &= ~kFreeBit; }
    static bool isPrevFree(const Block* block) { return (block->size & kPrevFreeBit) != 0; }
    static void setPrevFree(Block* block) { block->size |= kPrevFreeBit; }
    static void setPrevUsed(Block* block) { block->size &= ~kPrevFreeBit; }

    static Block* fromPointer(const void* pointer);
    static void* toPointer(const Block* block);
    static Block* offsetToBlock(const void* pointer, isize offset);
    static Block* next(const Block* block);
    static Block* linkNext(Block* block);
    static void markAsFree(Block* block);
    static void markAsUsed(Block* block);
    static bool canSplit(const Block* block, usize size);
    static Block* split(Block* block, usize size);
    static Block* absorb(Block* previous, Block* block);

    static void mappingInsert(usize size, u32& fl, u32& sl);
    static void mappingSearch(usize size, u32& fl, u32& sl);
    static usize adjustRequestSize(usize size, usize alignment);

    Block* searchSuitableBlock(u32& fl, u32& sl);
    void removeFreeBlock(Block* block, u32 fl, u32 sl);
    void insertFreeBlock(Block* block, u32 fl, u32 sl);
    void removeBlock(Block* block);
    void insertBlock(Block* block);
    Block* mergePrevious(Block* block);
    Block* mergeNext(Block* block);
    void trimFree(Block* block, usize size);
    Block* trimFreeLeading(Block* block, usize size);
    Block* locateFree(usize size);
    void* prepareUsed(Block* block, usize size);

    Block m_null{};
    u32 m_flBitmap = 0;
    u32 m_slBitmap[kFlIndexCount] = {};
    Block* m_blocks[kFlIndexCount][kSlIndexCount] = {};
};

} // namespace nt
