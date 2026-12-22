#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// A growable array that keeps up to InlineCapacity elements inside the object and moves to the
// allocator only when it grows beyond that. Ideal for usually-small lists.
template <typename T, u32 InlineCapacity>
class SmallArray {
    static_assert(InlineCapacity > 0, "SmallArray inline capacity must be positive");

public:
    SmallArray() : SmallArray(heapAllocator()) {}
    explicit SmallArray(Allocator& allocator) : m_allocator(&allocator) {}

    SmallArray(const SmallArray& other) : m_allocator(other.m_allocator) {
        reserve(other.m_size);
        for (const T& value : other) {
            push(value);
        }
    }

    SmallArray(SmallArray&& other) noexcept : m_allocator(other.m_allocator) { takeFrom(other); }

    SmallArray& operator=(const SmallArray& other) {
        if (this != &other) {
            clear();
            reserve(other.m_size);
            for (const T& value : other) {
                push(value);
            }
        }
        return *this;
    }

    SmallArray& operator=(SmallArray&& other) noexcept {
        if (this != &other) {
            clear();
            releaseHeap();
            m_allocator = other.m_allocator;
            takeFrom(other);
        }
        return *this;
    }

    ~SmallArray() {
        clear();
        releaseHeap();
    }

    u32 size() const { return m_size; }
    u32 capacity() const { return m_capacity; }
    bool empty() const { return m_size == 0; }
    bool isInline() const { return m_data == inlineData(); }
    T* data() { return m_data; }
    const T* data() const { return m_data; }

    T& operator[](u32 index) {
        NT_ASSERT(index < m_size, "SmallArray index out of range");
        return m_data[index];
    }
    const T& operator[](u32 index) const {
        NT_ASSERT(index < m_size, "SmallArray index out of range");
        return m_data[index];
    }
    T& back() { return (*this)[m_size - 1]; }
    const T& back() const { return (*this)[m_size - 1]; }

    T* begin() { return m_data; }
    T* end() { return m_data + m_size; }
    const T* begin() const { return m_data; }
    const T* end() const { return m_data + m_size; }

    Span<T> span() { return {m_data, m_size}; }
    Span<const T> span() const { return {m_data, m_size}; }
    operator Span<T>() { return span(); }
    operator Span<const T>() const { return span(); }

    void reserve(u32 capacity) {
        if (capacity > m_capacity) {
            grow(capacity);
        }
    }

    template <typename... Args>
    T& emplace(Args&&... args) {
        if (m_size == m_capacity) {
            // Construct into a temporary first: args may refer into this array.
            T value(nt::forward<Args>(args)...);
            grow(m_capacity * 2);
            return *NT_PLACEMENT_NEW(m_data + m_size++) T(nt::move(value));
        }
        return *NT_PLACEMENT_NEW(m_data + m_size++) T(nt::forward<Args>(args)...);
    }
    T& push(const T& value) { return emplace(value); }
    T& push(T&& value) { return emplace(nt::move(value)); }

    void pop() {
        NT_ASSERT(m_size > 0, "pop() on an empty SmallArray");
        m_data[--m_size].~T();
    }

    void removeAtSwap(u32 index) {
        NT_ASSERT(index < m_size, "SmallArray index out of range");
        if (index != m_size - 1) {
            m_data[index] = nt::move(m_data[m_size - 1]);
        }
        pop();
    }

    void resize(u32 size) {
        reserve(size);
        while (m_size > size) {
            pop();
        }
        while (m_size < size) {
            NT_PLACEMENT_NEW(m_data + m_size++) T();
        }
    }

    void clear() {
        while (m_size > 0) {
            pop();
        }
    }

private:
    static constexpr usize kAlignment = alignof(T) > kDefaultAlignment ? alignof(T) : kDefaultAlignment;

    T* inlineData() { return reinterpret_cast<T*>(m_inline); }
    const T* inlineData() const { return reinterpret_cast<const T*>(m_inline); }

    void grow(u32 capacity) {
        T* storage = static_cast<T*>(m_allocator->allocate(sizeof(T) * capacity, kAlignment));
        NT_VERIFY(storage != nullptr, "SmallArray allocation failed");
        for (u32 i = 0; i < m_size; ++i) {
            NT_PLACEMENT_NEW(storage + i) T(nt::move(m_data[i]));
            m_data[i].~T();
        }
        releaseHeap();
        m_data = storage;
        m_capacity = capacity;
    }

    void releaseHeap() {
        if (!isInline()) {
            m_allocator->deallocate(m_data, sizeof(T) * m_capacity, kAlignment);
            m_data = inlineData();
            m_capacity = InlineCapacity;
        }
    }

    // Takes other's elements; other is left empty and inline.
    void takeFrom(SmallArray& other) {
        if (other.isInline()) {
            for (u32 i = 0; i < other.m_size; ++i) {
                NT_PLACEMENT_NEW(inlineData() + i) T(nt::move(other.m_data[i]));
            }
            m_size = other.m_size;
            other.clear();
        } else {
            m_data = other.m_data;
            m_size = other.m_size;
            m_capacity = other.m_capacity;
            other.m_data = other.inlineData();
            other.m_size = 0;
            other.m_capacity = InlineCapacity;
        }
    }

    T* m_data = inlineData();
    u32 m_size = 0;
    u32 m_capacity = InlineCapacity;
    Allocator* m_allocator;
    alignas(T) u8 m_inline[sizeof(T) * InlineCapacity];
};

} // namespace nt
