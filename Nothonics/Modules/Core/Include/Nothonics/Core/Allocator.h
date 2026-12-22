#pragma once

#include <Nothonics/Core/New.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

inline constexpr usize kDefaultAlignment = 16;

class Allocator {
public:
    // Returns memory aligned to `alignment` (a power of two), or nullptr when out of memory.
    virtual void* allocate(usize size, usize alignment) = 0;

    // Releases memory from allocate(); size and alignment must match the original request.
    virtual void deallocate(void* pointer, usize size, usize alignment) = 0;

protected:
    // Allocators are not deleted through this interface.
    ~Allocator() = default;
};

// The process-wide general-purpose heap: a TLSF allocator over pages from the OS.
// Thread-safe. Large allocations (a quarter of a pool or more) go straight to OS pages.
Allocator& heapAllocator();

struct AllocationStats {
    usize currentBytes = 0;   // requested bytes currently allocated
    usize peakBytes = 0;
    u64 currentAllocations = 0;
    u64 totalAllocations = 0;
};

// Usage of heapAllocator() since process start.
AllocationStats heapStats();

template <typename T, typename... Args>
T* newObject(Allocator& allocator, Args&&... args) {
    void* memory = allocator.allocate(sizeof(T), alignof(T) > kDefaultAlignment ? alignof(T) : kDefaultAlignment);
    return memory ? NT_PLACEMENT_NEW(memory) T(nt::forward<Args>(args)...) : nullptr;
}

template <typename T>
void deleteObject(Allocator& allocator, T* object) {
    if (object) {
        object->~T();
        allocator.deallocate(object, sizeof(T), alignof(T) > kDefaultAlignment ? alignof(T) : kDefaultAlignment);
    }
}

} // namespace nt
