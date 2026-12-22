#pragma once

#include <Nothonics/Core/TypeTraits.h>

// Atomics on compiler intrinsics (no <atomic>). On single-threaded WebAssembly builds they compile
// to plain loads and stores.
namespace nt {

enum class MemoryOrder : int {
    Relaxed = __ATOMIC_RELAXED,
    Acquire = __ATOMIC_ACQUIRE,
    Release = __ATOMIC_RELEASE,
    AcquireRelease = __ATOMIC_ACQ_REL,
    SequentiallyConsistent = __ATOMIC_SEQ_CST,
};

template <typename T>
class Atomic {
    static_assert(kIsTriviallyCopyable<T>, "Atomic<T> requires a trivially copyable T");

public:
    constexpr Atomic() = default;
    constexpr Atomic(T value) : m_value(value) {}
    Atomic(const Atomic&) = delete;
    Atomic& operator=(const Atomic&) = delete;

    T load(MemoryOrder order = MemoryOrder::SequentiallyConsistent) const {
        T result;
        __atomic_load(&m_value, &result, static_cast<int>(order));
        return result;
    }

    void store(T value, MemoryOrder order = MemoryOrder::SequentiallyConsistent) {
        __atomic_store(&m_value, &value, static_cast<int>(order));
    }

    T exchange(T value, MemoryOrder order = MemoryOrder::SequentiallyConsistent) {
        T previous;
        __atomic_exchange(&m_value, &value, &previous, static_cast<int>(order));
        return previous;
    }

    // On failure, `expected` receives the current value.
    bool compareExchange(T& expected, T desired, MemoryOrder order = MemoryOrder::SequentiallyConsistent) {
        return __atomic_compare_exchange(&m_value, &expected, &desired, false, static_cast<int>(order),
                                         static_cast<int>(failureOrder(order)));
    }

    T fetchAdd(T value, MemoryOrder order = MemoryOrder::SequentiallyConsistent)
        requires(kIsIntegral<T>)
    {
        return __atomic_fetch_add(&m_value, value, static_cast<int>(order));
    }

    T fetchSub(T value, MemoryOrder order = MemoryOrder::SequentiallyConsistent)
        requires(kIsIntegral<T>)
    {
        return __atomic_fetch_sub(&m_value, value, static_cast<int>(order));
    }

    T fetchOr(T value, MemoryOrder order = MemoryOrder::SequentiallyConsistent)
        requires(kIsIntegral<T>)
    {
        return __atomic_fetch_or(&m_value, value, static_cast<int>(order));
    }

    T fetchAnd(T value, MemoryOrder order = MemoryOrder::SequentiallyConsistent)
        requires(kIsIntegral<T>)
    {
        return __atomic_fetch_and(&m_value, value, static_cast<int>(order));
    }

private:
    static constexpr MemoryOrder failureOrder(MemoryOrder order) {
        switch (order) {
        case MemoryOrder::Release: return MemoryOrder::Relaxed;
        case MemoryOrder::AcquireRelease: return MemoryOrder::Acquire;
        default: return order;
        }
    }

    alignas(sizeof(T) <= 16 ? sizeof(T) : alignof(T)) T m_value{};
};

NT_FORCEINLINE void cpuPause() {
#if NT_ARCH_X64
    __builtin_ia32_pause();
#endif
}

// A minimal test-and-set lock for short critical sections.
class SpinLock {
public:
    void lock() {
        while (m_locked.exchange(true, MemoryOrder::Acquire)) {
            while (m_locked.load(MemoryOrder::Relaxed)) {
                cpuPause();
            }
        }
    }

    bool tryLock() { return !m_locked.exchange(true, MemoryOrder::Acquire); }
    void unlock() { m_locked.store(false, MemoryOrder::Release); }

private:
    Atomic<bool> m_locked{false};
};

class SpinLockGuard {
public:
    explicit SpinLockGuard(SpinLock& lock) : m_lock(lock) { m_lock.lock(); }
    ~SpinLockGuard() { m_lock.unlock(); }
    SpinLockGuard(const SpinLockGuard&) = delete;
    SpinLockGuard& operator=(const SpinLockGuard&) = delete;

private:
    SpinLock& m_lock;
};

} // namespace nt
