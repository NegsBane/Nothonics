#pragma once

#include <Nothonics/Core/Allocator.h>

namespace nt {

// Last-in, first-out allocator over one buffer: deallocate must release the most recent live
// allocation (asserted). A small header before each allocation records the previous top.
class StackAllocator final : public Allocator {
public:
    StackAllocator(void* buffer, usize size);
    explicit StackAllocator(usize size, Allocator& parent = heapAllocator());
    ~StackAllocator();
    StackAllocator(const StackAllocator&) = delete;
    StackAllocator& operator=(const StackAllocator&) = delete;

    void* allocate(usize size, usize alignment) override;
    void deallocate(void* pointer, usize size, usize alignment) override;

    usize used() const { return m_offset; }
    usize capacity() const { return m_capacity; }
    void reset();

private:
    struct Header {
        usize previousOffset;
        void* previousTop;
    };

    u8* m_data;
    usize m_capacity;
    usize m_offset = 0;
    void* m_top = nullptr; // most recent live allocation
    Allocator* m_parent = nullptr;
};

} // namespace nt
