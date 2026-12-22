#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/VirtualMemory.h>

#include "Tlsf.h"

// Sanitizer builds take every allocation from the C runtime, whose heap the address sanitizer
// watches: it cannot see overflows and stale pointers inside our own pools.
#if __has_feature(address_sanitizer)
#define NT_SANITIZER_HEAP 1
#include <malloc.h>
#else
#define NT_SANITIZER_HEAP 0
#endif

namespace nt {
namespace {

#if NT_PLATFORM_WEB
constexpr usize kPoolSize = usize(4) << 20; // WebAssembly memory grows and never shrinks: keep pools small
#else
constexpr usize kPoolSize = usize(64) << 20;
#endif

// Requests this large bypass the pools and map pages directly.
constexpr usize kLargeAllocationThreshold = kPoolSize / 4;

class HeapAllocator final : public Allocator {
public:
    constexpr HeapAllocator() = default;

    void* allocate(usize size, usize alignment) override {
        if (size == 0) {
            size = 1;
        }
        if (alignment < kDefaultAlignment) {
            alignment = kDefaultAlignment;
        }
#if NT_SANITIZER_HEAP
        void* block = _aligned_malloc(size, alignment);
        if (block) recordAllocation(size);
        return block;
#endif
        if (size >= kLargeAllocationThreshold) {
            NT_ASSERT(alignment <= vm::pageSize(), "Large allocations are page-aligned at most");
            void* pages = vm::allocate(size);
            if (pages) {
                recordAllocation(size);
            }
            return pages;
        }

        SpinLockGuard guard(m_lock);
        if (!m_initialized) {
            m_tlsf.initialize();
            m_initialized = true;
        }
        void* pointer = m_tlsf.allocate(size, alignment);
        if (!pointer && addPool(size + alignment)) {
            pointer = m_tlsf.allocate(size, alignment);
        }
        if (pointer) {
            recordAllocation(size);
        }
        return pointer;
    }

    void deallocate(void* pointer, usize size, usize) override {
        if (!pointer) {
            return;
        }
        if (size == 0) {
            size = 1; // matches allocate()
        }
        m_currentBytes.fetchSub(size, MemoryOrder::Relaxed);
        m_currentAllocations.fetchSub(1, MemoryOrder::Relaxed);
#if NT_SANITIZER_HEAP
        _aligned_free(pointer);
        return;
#endif
        if (size >= kLargeAllocationThreshold) {
            vm::release(pointer, size);
            return;
        }
        SpinLockGuard guard(m_lock);
        m_tlsf.free(pointer);
    }

    AllocationStats stats() const {
        AllocationStats result;
        result.currentBytes = m_currentBytes.load(MemoryOrder::Relaxed);
        result.peakBytes = m_peakBytes.load(MemoryOrder::Relaxed);
        result.currentAllocations = m_currentAllocations.load(MemoryOrder::Relaxed);
        result.totalAllocations = m_totalAllocations.load(MemoryOrder::Relaxed);
        return result;
    }

private:
    void recordAllocation(usize size) {
        const usize current = m_currentBytes.fetchAdd(size, MemoryOrder::Relaxed) + size;
        usize peak = m_peakBytes.load(MemoryOrder::Relaxed);
        while (current > peak && !m_peakBytes.compareExchange(peak, current, MemoryOrder::Relaxed)) {
        }
        m_currentAllocations.fetchAdd(1, MemoryOrder::Relaxed);
        m_totalAllocations.fetchAdd(1, MemoryOrder::Relaxed);
    }

    bool addPool(usize minimumBytes) {
        const usize required = minimumBytes + Tlsf::poolOverhead() + 64; // room for block headers and alignment
        const usize bytes = alignUp(required > kPoolSize ? required : kPoolSize, vm::pageSize());
        void* memory = vm::allocate(bytes);
        return memory && m_tlsf.addPool(memory, bytes);
    }

    SpinLock m_lock;
    bool m_initialized = false;
    Tlsf m_tlsf;
    Atomic<usize> m_currentBytes{0};
    Atomic<usize> m_peakBytes{0};
    Atomic<u64> m_currentAllocations{0};
    Atomic<u64> m_totalAllocations{0};
};

constinit HeapAllocator g_heap;

} // namespace

Allocator& heapAllocator() { return g_heap; }

AllocationStats heapStats() { return g_heap.stats(); }

} // namespace nt
