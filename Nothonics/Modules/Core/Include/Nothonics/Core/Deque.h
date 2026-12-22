#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// Double-ended queue on a growable power-of-two ring buffer: O(1) push and pop at both ends,
// O(1) indexing. Elements move when it grows.
template <typename T>
class Deque {
public:
    Deque() : Deque(heapAllocator()) {}
    explicit Deque(Allocator& allocator) : m_allocator(&allocator) {}

    Deque(const Deque& other) : m_allocator(other.m_allocator) {
        reserve(other.m_size);
        for (u32 i = 0; i < other.m_size; ++i) {
            pushBack(other[i]);
        }
    }

    Deque(Deque&& other) noexcept
        : m_data(other.m_data), m_capacity(other.m_capacity), m_head(other.m_head), m_size(other.m_size),
          m_allocator(other.m_allocator) {
        other.m_data = nullptr;
        other.m_capacity = 0;
        other.m_head = 0;
        other.m_size = 0;
    }

    Deque& operator=(Deque other) noexcept {
        nt::swap(m_data, other.m_data);
        nt::swap(m_capacity, other.m_capacity);
        nt::swap(m_head, other.m_head);
        nt::swap(m_size, other.m_size);
        nt::swap(m_allocator, other.m_allocator);
        return *this;
    }

    ~Deque() {
        clear();
        if (m_data) {
            m_allocator->deallocate(m_data, sizeof(T) * m_capacity, kAlignment);
        }
    }

    u32 size() const { return m_size; }
    bool empty() const { return m_size == 0; }

    T& operator[](u32 index) {
        NT_ASSERT(index < m_size, "Deque index out of range");
        return m_data[(m_head + index) & (m_capacity - 1)];
    }
    const T& operator[](u32 index) const {
        NT_ASSERT(index < m_size, "Deque index out of range");
        return m_data[(m_head + index) & (m_capacity - 1)];
    }

    T& front() { return (*this)[0]; }
    const T& front() const { return (*this)[0]; }
    T& back() { return (*this)[m_size - 1]; }
    const T& back() const { return (*this)[m_size - 1]; }

    void reserve(u32 capacity) {
        if (capacity > m_capacity) {
            u32 newCapacity = m_capacity ? m_capacity : 8;
            while (newCapacity < capacity) {
                newCapacity *= 2;
            }
            reallocate(newCapacity);
        }
    }

    template <typename... Args>
    T& emplaceBack(Args&&... args) {
        if (m_size == m_capacity) { // args may refer into this deque: construct before growing
            T value(nt::forward<Args>(args)...);
            reserve(m_size + 1);
            return emplaceBack(nt::move(value));
        }
        T* slot = &m_data[(m_head + m_size) & (m_capacity - 1)];
        NT_PLACEMENT_NEW(slot) T(nt::forward<Args>(args)...);
        ++m_size;
        return *slot;
    }

    template <typename... Args>
    T& emplaceFront(Args&&... args) {
        if (m_size == m_capacity) {
            T value(nt::forward<Args>(args)...);
            reserve(m_size + 1);
            return emplaceFront(nt::move(value));
        }
        m_head = (m_head + m_capacity - 1) & (m_capacity - 1);
        NT_PLACEMENT_NEW(&m_data[m_head]) T(nt::forward<Args>(args)...);
        ++m_size;
        return m_data[m_head];
    }

    T& pushBack(const T& value) { return emplaceBack(value); }
    T& pushBack(T&& value) { return emplaceBack(nt::move(value)); }
    T& pushFront(const T& value) { return emplaceFront(value); }
    T& pushFront(T&& value) { return emplaceFront(nt::move(value)); }

    void popFront() {
        NT_ASSERT(m_size > 0, "popFront() on an empty Deque");
        m_data[m_head].~T();
        m_head = (m_head + 1) & (m_capacity - 1);
        --m_size;
    }

    void popBack() {
        NT_ASSERT(m_size > 0, "popBack() on an empty Deque");
        back().~T();
        --m_size;
    }

    // Removes and returns the front element.
    T takeFront() {
        T value = nt::move(front());
        popFront();
        return value;
    }

    void clear() {
        while (m_size > 0) {
            popBack();
        }
        m_head = 0;
    }

private:
    static constexpr usize kAlignment = alignof(T) > kDefaultAlignment ? alignof(T) : kDefaultAlignment;

    void reallocate(u32 capacity) {
        T* storage = static_cast<T*>(m_allocator->allocate(sizeof(T) * capacity, kAlignment));
        NT_VERIFY(storage != nullptr, "Deque allocation failed");
        for (u32 i = 0; i < m_size; ++i) {
            T& source = (*this)[i];
            NT_PLACEMENT_NEW(storage + i) T(nt::move(source));
            source.~T();
        }
        if (m_data) {
            m_allocator->deallocate(m_data, sizeof(T) * m_capacity, kAlignment);
        }
        m_data = storage;
        m_capacity = capacity;
        m_head = 0;
    }

    T* m_data = nullptr;
    u32 m_capacity = 0; // power of two
    u32 m_head = 0;
    u32 m_size = 0;
    Allocator* m_allocator;
};

// First-in, first-out queue: pushBack to enqueue, takeFront to dequeue.
template <typename T>
using Queue = Deque<T>;

} // namespace nt
