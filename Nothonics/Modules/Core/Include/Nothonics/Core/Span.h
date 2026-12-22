#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// A non-owning view of a contiguous sequence of T.
template <typename T>
class Span {
public:
    constexpr Span() = default;
    constexpr Span(T* data, usize size) : m_data(data), m_size(size) {}

    template <usize N>
    constexpr Span(T (&array)[N]) : m_data(array), m_size(N) {}

    // Span<T> -> Span<const T>
    template <typename U>
        requires(kIsConvertible<U (*)[], T (*)[]>)
    constexpr Span(const Span<U>& other) : m_data(other.data()), m_size(other.size()) {}

    constexpr T* data() const { return m_data; }
    constexpr usize size() const { return m_size; }
    constexpr usize sizeBytes() const { return m_size * sizeof(T); }
    constexpr bool empty() const { return m_size == 0; }

    constexpr T& operator[](usize index) const {
        NT_ASSERT(index < m_size, "Span index out of range");
        return m_data[index];
    }

    constexpr T& front() const { return (*this)[0]; }
    constexpr T& back() const { return (*this)[m_size - 1]; }
    constexpr T* begin() const { return m_data; }
    constexpr T* end() const { return m_data + m_size; }

    constexpr Span first(usize count) const {
        NT_ASSERT(count <= m_size, "Span::first out of range");
        return {m_data, count};
    }

    constexpr Span subspan(usize offset, usize count = kMaxUSize) const {
        NT_ASSERT(offset <= m_size, "Span::subspan out of range");
        const usize available = m_size - offset;
        return {m_data + offset, count < available ? count : available};
    }

private:
    T* m_data = nullptr;
    usize m_size = 0;
};

} // namespace nt
