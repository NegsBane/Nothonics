// Mutex, ConditionVariable and Semaphore over the platform futex (after Ulrich Drepper,
// "Futexes Are Tricky", 2011).

#include <Nothonics/Core/Atomic.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Platform/Thread.h>

namespace nt::platform {
namespace {

constexpr u32 kSpinCount = 64;

NT_FORCEINLINE u32 loadRelaxed(const u32* value) { return __atomic_load_n(value, __ATOMIC_RELAXED); }
NT_FORCEINLINE u32 exchange(u32* value, u32 desired) { return __atomic_exchange_n(value, desired, __ATOMIC_ACQUIRE); }
NT_FORCEINLINE bool compareExchange(u32* value, u32& expected, u32 desired) {
    return __atomic_compare_exchange_n(value, &expected, desired, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}

// Remaining time of a deadline, for repeated timed waits.
f64 remaining(Instant deadline) { return static_cast<f64>((deadline - Instant::now()).nanoseconds) * 1e-9; }

} // namespace

// --- Mutex -----------------------------------------------------------------------------------

void Mutex::lock() {
    u32 expected = 0;
    if (!compareExchange(&m_state, expected, 1)) {
        lockContended();
    }
}

bool Mutex::tryLock() {
    u32 expected = 0;
    return compareExchange(&m_state, expected, 1);
}

void Mutex::lockContended() {
    // Spin briefly: most critical sections are short, and sleeping costs a system call.
    for (u32 i = 0; i < kSpinCount; ++i) {
        u32 expected = 0;
        if (loadRelaxed(&m_state) == 0 && compareExchange(&m_state, expected, 1)) {
            return;
        }
        cpuPause();
    }
    // Mark the lock as contended (2) so unlock knows to wake someone, and sleep until it frees.
    while (exchange(&m_state, 2) != 0) {
        futexWait(&m_state, 2);
    }
}

void Mutex::unlock() {
    if (__atomic_exchange_n(&m_state, 0u, __ATOMIC_RELEASE) == 2) {
        futexWakeOne(&m_state);
    }
}

// --- ConditionVariable -------------------------------------------------------------------------

void ConditionVariable::wait(Mutex& mutex) {
    const u32 sequence = __atomic_load_n(&m_sequence, __ATOMIC_RELAXED);
    mutex.unlock();
    futexWait(&m_sequence, sequence);
    // Relock as contended: other waiters woken by notifyAll may be queued behind us.
    while (exchange(&mutex.m_state, 2) != 0) {
        futexWait(&mutex.m_state, 2);
    }
}

bool ConditionVariable::waitFor(Mutex& mutex, f64 timeoutSeconds) {
    const u32 sequence = __atomic_load_n(&m_sequence, __ATOMIC_RELAXED);
    mutex.unlock();
    const bool woken = futexWait(&m_sequence, sequence, timeoutSeconds);
    while (exchange(&mutex.m_state, 2) != 0) {
        futexWait(&mutex.m_state, 2);
    }
    return woken;
}

void ConditionVariable::notifyOne() {
    __atomic_fetch_add(&m_sequence, 1u, __ATOMIC_RELEASE);
    futexWakeOne(&m_sequence);
}

void ConditionVariable::notifyAll() {
    __atomic_fetch_add(&m_sequence, 1u, __ATOMIC_RELEASE);
    futexWakeAll(&m_sequence);
}

// --- Semaphore -------------------------------------------------------------------------------

bool Semaphore::tryAcquire() {
    u32 count = loadRelaxed(&m_count);
    while (count > 0) {
        if (compareExchange(&m_count, count, count - 1)) {
            return true;
        }
    }
    return false;
}

void Semaphore::acquire() {
    for (u32 i = 0; i < kSpinCount; ++i) {
        if (tryAcquire()) {
            return;
        }
        cpuPause();
    }
    for (;;) {
        if (tryAcquire()) {
            return;
        }
        __atomic_fetch_add(&m_waiters, 1u, __ATOMIC_SEQ_CST);
        futexWait(&m_count, 0);
        __atomic_fetch_sub(&m_waiters, 1u, __ATOMIC_SEQ_CST);
    }
}

bool Semaphore::acquireFor(f64 timeoutSeconds) {
    const Instant deadline = Instant::now() + Duration::fromSeconds(timeoutSeconds);
    for (;;) {
        if (tryAcquire()) {
            return true;
        }
        const f64 left = remaining(deadline);
        if (left <= 0.0) {
            return false;
        }
        __atomic_fetch_add(&m_waiters, 1u, __ATOMIC_SEQ_CST);
        const bool woken = futexWait(&m_count, 0, left);
        __atomic_fetch_sub(&m_waiters, 1u, __ATOMIC_SEQ_CST);
        if (!woken) {
            return tryAcquire(); // the time is up: one last try
        }
    }
}

void Semaphore::release(u32 count) {
    __atomic_fetch_add(&m_count, count, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&m_waiters, __ATOMIC_SEQ_CST) > 0) {
        if (count == 1) {
            futexWakeOne(&m_count);
        } else {
            futexWakeAll(&m_count);
        }
    }
}

} // namespace nt::platform
