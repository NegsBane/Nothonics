#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// A fixed-capacity FIFO with inline storage. push() fails when full; pushOverwrite() drops the
// oldest element instead (useful for histories such as frame times or log lines).
template <typename T, u32 Capacity>
class RingBuffer {
    static_assert(Capacity > 0, "RingBuffer capacity must be positive");

public:
    RingBuffer() = default;
    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;
    ~RingBuffer() { clear(); }

    static constexpr u32 capacity() { return Capacity; }
    u32 size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    bool full() const { return m_size == Capacity; }

    // index 0 is the oldest element.
    T& operator[](u32 index) {
        NT_ASSERT(index < m_size, "RingBuffer index out of range");
        return slot((m_head + index) % Capacity);
    }
    const T& operator[](u32 index) const {
        NT_ASSERT(index < m_size, "RingBuffer index out of range");
        return slot((m_head + index) % Capacity);
    }
    T& front() { return (*this)[0]; }
    T& back() { return (*this)[m_size - 1]; }

    bool push(const T& value) {
        if (full()) {
            return false;
        }
        NT_PLACEMENT_NEW(&slot((m_head + m_size) % Capacity)) T(value);
        ++m_size;
        return true;
    }

    void pushOverwrite(const T& value) {
        if (full()) {
            pop();
        }
        push(value);
    }

    void pop() {
        NT_ASSERT(m_size > 0, "pop() on an empty RingBuffer");
        slot(m_head).~T();
        m_head = (m_head + 1) % Capacity;
        --m_size;
    }

    // Removes the oldest element into `out`; returns false when empty.
    bool tryPop(T& out) {
        if (empty()) {
            return false;
        }
        out = nt::move(front());
        pop();
        return true;
    }

    void clear() {
        while (m_size > 0) {
            pop();
        }
        m_head = 0;
    }

private:
    T& slot(u32 index) { return reinterpret_cast<T*>(m_storage)[index]; }
    const T& slot(u32 index) const { return reinterpret_cast<const T*>(m_storage)[index]; }

    alignas(T) u8 m_storage[sizeof(T) * Capacity];
    u32 m_head = 0;
    u32 m_size = 0;
};

} // namespace nt
