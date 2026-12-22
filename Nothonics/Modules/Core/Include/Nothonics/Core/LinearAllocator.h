#pragma once

#include <Nothonics/Core/Allocator.h>

namespace nt {

// Bump allocator: each allocation advances an offset; nothing is freed individually.
// Memory is reclaimed all at once with reset(), or back to a mark() with rewind().
//
// Fixed mode allocates only from a caller-provided buffer and returns nullptr when it is full.
// Growing mode takes blocks of at least blockSize bytes from a parent allocator as needed.
class LinearAllocator final : public Allocator {
public:
    LinearAllocator(void* buffer, usize size);
    explicit LinearAllocator(usize blockSize, Allocator& parent = heapAllocator());
    ~LinearAllocator();
    LinearAllocator(const LinearAllocator&) = delete;
    LinearAllocator& operator=(const LinearAllocator&) = delete;

    void* allocate(usize size, usize alignment) override;
    void deallocate(void*, usize, usize) override {} // freed by reset() / rewind()

    template <typename T>
    T* allocateArray(usize count) {
        return static_cast<T*>(allocate(sizeof(T) * count, alignof(T)));
    }

    struct Marker {
        void* block = nullptr;
        usize offset = 0;
    };

    Marker mark() const { return {m_block, m_offset}; }
    // Frees everything allocated after `marker` was taken.
    void rewind(Marker marker);
    // Frees everything; growing mode keeps its first block for reuse.
    void reset();

    // Bytes handed out from the current block.
    usize currentBlockUsed() const { return m_offset; }

private:
    struct BlockHeader {
        BlockHeader* previous;
        usize size; // usable bytes after the header
    };

    void releaseBlocksAfter(void* keep);
    bool addBlock(usize minimumSize);
    u8* blockData(void* block) const;

    u8* m_data = nullptr;          // usable memory of the current block
    usize m_capacity = 0;          // usable bytes in the current block
    usize m_offset = 0;
    void* m_block = nullptr;       // current BlockHeader (growing mode), nullptr in fixed mode
    Allocator* m_parent = nullptr; // nullptr in fixed mode
    usize m_blockSize = 0;
};

} // namespace nt
