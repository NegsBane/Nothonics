#pragma once

#include <Nothonics/Core/Allocator.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// Contiguous, growable array that owns its elements and allocates from an Allocator.
template <typename T>
class Array {
public:
    Array() : Array(heapAllocator()) {}
    explicit Array(Allocator& allocator) : m_allocator(&allocator) {}

    Array(const Array& other) : m_allocator(other.m_allocator) { copyFrom(other); }

    Array(Array&& other) noexcept
        : m_data(other.m_data), m_size(other.m_size), m_capacity(other.m_capacity), m_allocator(other.m_allocator) {
        other.m_data = nullptr;
        other.m_size = 0;
        other.m_capacity = 0;
    }

    Array& operator=(const Array& other) {
        if (this != &other) {
            clear();
            copyFrom(other);
        }
        return *this;
    }

    Array& operator=(Array&& other) noexcept {
        if (this != &other) {
            clear();
            releaseStorage();
            m_data = other.m_data;
            m_size = other.m_size;
            m_capacity = other.m_capacity;
            m_allocator = other.m_allocator;
            other.m_data = nullptr;
            other.m_size = 0;
            other.m_capacity = 0;
        }
        return *this;
    }

    ~Array() {
        clear();
        releaseStorage();
    }

    u32 size() const { return m_size; }
    u32 capacity() const { return m_capacity; }
    bool empty() const { return m_size == 0; }
    T* data() { return m_data; }
    const T* data() const { return m_data; }
    Allocator& allocator() const { return *m_allocator; }

    T& operator[](u32 index) {
        NT_ASSERT(index < m_size, "Array index out of range");
        return m_data[index];
    }
    const T& operator[](u32 index) const {
        NT_ASSERT(index < m_size, "Array index out of range");
        return m_data[index];
    }

    T& front() { return (*this)[0]; }
    const T& front() const { return (*this)[0]; }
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
            reallocate(capacity);
        }
    }

    // Grows with value-initialized elements or shrinks by destroying the tail.
    void resize(u32 size) {
        if (size > m_size) {
            reserve(size);
            for (u32 i = m_size; i < size; ++i) {
                NT_PLACEMENT_NEW(&m_data[i]) T();
            }
        } else {
            destroyRange(size, m_size);
        }
        m_size = size;
    }

    T& push(const T& value) { return emplace(value); }
    T& push(T&& value) { return emplace(nt::move(value)); }

    // Appends each argument.
    template <typename... Values>
    void pushAll(Values&&... values) {
        const u32 required = m_size + static_cast<u32>(sizeof...(Values));
        if (required <= m_capacity) {
            (emplace(nt::forward<Values>(values)), ...);
            return;
        }
        // As in emplace(): the values may refer into this array.
        const u32 newCapacity = grownCapacity(required);
        T* storage = allocateStorage(newCapacity);
        u32 end = m_size;
        (NT_PLACEMENT_NEW(&storage[end++]) T(nt::forward<Values>(values)), ...);
        relocate(m_data, storage, m_size);
        releaseStorage();
        m_data = storage;
        m_capacity = newCapacity;
        m_size = required;
    }

    template <typename... Args>
    T& emplace(Args&&... args) {
        if (m_size < m_capacity) {
            return *NT_PLACEMENT_NEW(&m_data[m_size++]) T(nt::forward<Args>(args)...);
        }
        // Construct the new element before moving the old ones: args may refer into this array.
        const u32 newCapacity = grownCapacity(m_size + 1);
        T* storage = allocateStorage(newCapacity);
        NT_PLACEMENT_NEW(&storage[m_size]) T(nt::forward<Args>(args)...);
        relocate(m_data, storage, m_size);
        releaseStorage();
        m_data = storage;
        m_capacity = newCapacity;
        return m_data[m_size++];
    }

    void pop() {
        NT_ASSERT(m_size > 0, "pop() on an empty Array");
        m_data[--m_size].~T();
    }

    // Removes those for which the function says true, and keeps the order of the others. Returns how many are gone.
    template <typename F>
    u32 removeIf(F&& gone) {
        u32 kept = 0;
        const u32 before = m_size;
        for (u32 i = 0; i < before; ++i) {
            if (gone(m_data[i])) continue;
            if (kept != i) m_data[kept] = nt::move(m_data[i]);
            ++kept;
        }
        while (m_size > kept) pop();
        return before - kept;
    }

    // Removes an element by moving the last element into its place (order not preserved).
    void removeAtSwap(u32 index) {
        NT_ASSERT(index < m_size, "Array index out of range");
        if (index != m_size - 1) {
            m_data[index] = nt::move(m_data[m_size - 1]);
        }
        pop();
    }

    // Removes an element and shifts the following elements down (order preserved).
    void removeAt(u32 index) {
        NT_ASSERT(index < m_size, "Array index out of range");
        for (u32 i = index; i + 1 < m_size; ++i) {
            m_data[i] = nt::move(m_data[i + 1]);
        }
        pop();
    }

    void clear() {
        destroyRange(0, m_size);
        m_size = 0;
    }

private:
    static constexpr usize kAlignment = alignof(T) > kDefaultAlignment ? alignof(T) : kDefaultAlignment;

    T* allocateStorage(u32 capacity) {
        void* memory = m_allocator->allocate(sizeof(T) * capacity, kAlignment);
        NT_VERIFY(memory != nullptr, "Array allocation failed");
        return static_cast<T*>(memory);
    }

    void releaseStorage() {
        if (m_data) {
            m_allocator->deallocate(m_data, sizeof(T) * m_capacity, kAlignment);
            m_data = nullptr;
            m_capacity = 0;
        }
    }

    void reallocate(u32 capacity) {
        T* storage = allocateStorage(capacity);
        relocate(m_data, storage, m_size);
        releaseStorage();
        m_data = storage;
        m_capacity = capacity;
    }

    static void relocate(T* from, T* to, u32 count) {
        if constexpr (kIsTriviallyCopyable<T>) {
            if (count > 0) {
                copyMemory(static_cast<void*>(to), static_cast<const void*>(from), sizeof(T) * count);
            }
        } else {
            for (u32 i = 0; i < count; ++i) {
                NT_PLACEMENT_NEW(&to[i]) T(nt::move(from[i]));
                from[i].~T();
            }
        }
    }

    void destroyRange(u32 first, u32 last) {
        if constexpr (!kIsTriviallyDestructible<T>) {
            for (u32 i = first; i < last; ++i) {
                m_data[i].~T();
            }
        }
    }

    void copyFrom(const Array& other) {
        reserve(other.m_size);
        for (u32 i = 0; i < other.m_size; ++i) {
            NT_PLACEMENT_NEW(&m_data[i]) T(other.m_data[i]);
        }
        m_size = other.m_size;
    }

    u32 grownCapacity(u32 required) const {
        const u32 grown = m_capacity ? m_capacity + m_capacity / 2 : 8;
        return grown > required ? grown : required;
    }

    T* m_data = nullptr;
    u32 m_size = 0;
    u32 m_capacity = 0;
    Allocator* m_allocator;
};

} // namespace nt
