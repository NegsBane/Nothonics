#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/HashMap.h>

namespace nt {


// Wraps another allocator to measure usage and find leaks. With recording on, every live
// allocation is remembered (size, alignment, sequence number), deallocations are checked against
// it (unknown pointers and size mismatches assert), and leaks are reported on destruction.
// Thread-safe.
class TrackingAllocator final : public Allocator {
public:
    explicit TrackingAllocator(const char* name, Allocator& parent = heapAllocator(), bool recordAllocations = true);
    ~TrackingAllocator();
    TrackingAllocator(const TrackingAllocator&) = delete;
    TrackingAllocator& operator=(const TrackingAllocator&) = delete;

    void* allocate(usize size, usize alignment) override;
    void deallocate(void* pointer, usize size, usize alignment) override;

    AllocationStats stats() const;
    const char* name() const { return m_name; }

    // Live allocations (with recording on).
    u32 leakCount() const;
    // Logs up to `limit` live allocations as leaks; returns how many there are.
    u32 reportLeaks(u32 limit = 32) const;

private:
    struct Record {
        usize size;
        usize alignment;
        u64 sequence;
    };

    const char* m_name;
    Allocator* m_parent;
    bool m_record;
    mutable SpinLock m_lock;
    AllocationStats m_stats;
    HashMap<const void*, Record> m_live;
};

} // namespace nt
