#pragma once

#include <Nothonics/Jobs/Jobs.h>

namespace nt::jobs {

// The scheduler's access to a Counter's wait list.
struct Scheduler {
    static SpinLock& lockOf(Counter& counter) { return counter.m_lock; }
    static WaitNode*& waitersOf(Counter& counter) { return counter.m_waiters; }
    // The counter value as a futex word (Atomic<i32> holds just the i32).
    static const u32* futexWordOf(Counter& counter) { return reinterpret_cast<const u32*>(&counter.m_value); }
    static Atomic<u32>& threadWaitersOf(Counter& counter) { return counter.m_threadWaiters; }
};

} // namespace nt::jobs
