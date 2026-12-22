#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/LinearAllocator.h>
#include <Nothonics/Core/New.h>

namespace nt {

// Per-frame scratch memory: one growing linear allocator per frame in flight. beginFrame()
// moves to the next one and resets it, so an allocation stays valid for frameCount frames
// (long enough for the GPU to finish reading per-frame data).
class FrameAllocator final : public Allocator {
public:
    static constexpr u32 kMaxFrames = 4;

    explicit FrameAllocator(usize blockSize, u32 frameCount = 2, Allocator& parent = heapAllocator());
    ~FrameAllocator();
    FrameAllocator(const FrameAllocator&) = delete;
    FrameAllocator& operator=(const FrameAllocator&) = delete;

    // Call once at the start of every frame.
    void beginFrame();

    void* allocate(usize size, usize alignment) override { return current().allocate(size, alignment); }
    void deallocate(void*, usize, usize) override {}

    template <typename T>
    T* allocateArray(usize count) {
        return current().allocateArray<T>(count);
    }

    LinearAllocator& current() { return *frame(m_index); }
    u32 frameIndex() const { return m_index; }

private:
    LinearAllocator* frame(u32 index) { return reinterpret_cast<LinearAllocator*>(m_storage) + index; }

    alignas(LinearAllocator) u8 m_storage[sizeof(LinearAllocator) * kMaxFrames];
    u32 m_frameCount;
    u32 m_index = 0;
};

} // namespace nt
