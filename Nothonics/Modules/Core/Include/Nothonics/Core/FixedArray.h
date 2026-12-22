#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// An array with inline storage for up to Capacity elements. Never allocates; exceeding the
// capacity is a programming error (asserted).
template <typename T, u32 Capacity>
class FixedArray {
    static_assert(Capacity > 0, "FixedArray capacity must be positive");

public:
    FixedArray() = default;

    FixedArray(const FixedArray& other) {
        for (const T& value : other) {
            push(value);
        }
    }

    FixedArray(FixedArray&& other) noexcept {
        for (T& value : other) {
            push(nt::move(value));
        }
        other.clear();
    }

    FixedArray& operator=(const FixedArray& other) {
        if (this != &other) {
            clear();
            for (const T& value : other) {
                push(value);
            }
        }
        return *this;
    }

    FixedArray& operator=(FixedArray&& other) noexcept {
        if (this != &other) {
            clear();
            for (T& value : other) {
                push(nt::move(value));
            }
            other.clear();
        }
        return *this;
    }

    ~FixedArray() { clear(); }

    static constexpr u32 capacity() { return Capacity; }
    u32 size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    bool full() const { return m_size == Capacity; }
    T* data() { return reinterpret_cast<T*>(m_storage); }
    const T* data() const { return reinterpret_cast<const T*>(m_storage); }

    T& operator[](u32 index) {
        NT_ASSERT(index < m_size, "FixedArray index out of range");
        return data()[index];
    }
    const T& operator[](u32 index) const {
        NT_ASSERT(index < m_size, "FixedArray index out of range");
        return data()[index];
    }
    T& back() { return (*this)[m_size - 1]; }
    const T& back() const { return (*this)[m_size - 1]; }

    T* begin() { return data(); }
    T* end() { return data() + m_size; }
    const T* begin() const { return data(); }
    const T* end() const { return data() + m_size; }

    Span<T> span() { return {data(), m_size}; }
    Span<const T> span() const { return {data(), m_size}; }
    operator Span<T>() { return span(); }
    operator Span<const T>() const { return span(); }

    template <typename... Args>
    T& emplace(Args&&... args) {
        NT_ASSERT(m_size < Capacity, "FixedArray is full");
        return *NT_PLACEMENT_NEW(data() + m_size++) T(nt::forward<Args>(args)...);
    }
    T& push(const T& value) { return emplace(value); }
    T& push(T&& value) { return emplace(nt::move(value)); }

    void pop() {
        NT_ASSERT(m_size > 0, "pop() on an empty FixedArray");
        data()[--m_size].~T();
    }

    void removeAtSwap(u32 index) {
        NT_ASSERT(index < m_size, "FixedArray index out of range");
        if (index != m_size - 1) {
            data()[index] = nt::move(data()[m_size - 1]);
        }
        pop();
    }

    void removeAt(u32 index) {
        NT_ASSERT(index < m_size, "FixedArray index out of range");
        for (u32 i = index; i + 1 < m_size; ++i) {
            data()[i] = nt::move(data()[i + 1]);
        }
        pop();
    }

    void resize(u32 size) {
        NT_ASSERT(size <= Capacity, "FixedArray resize beyond capacity");
        while (m_size > size) {
            pop();
        }
        while (m_size < size) {
            emplace();
        }
    }

    void clear() {
        while (m_size > 0) {
            pop();
        }
    }

private:
    alignas(T) u8 m_storage[sizeof(T) * Capacity];
    u32 m_size = 0;
};

} // namespace nt
