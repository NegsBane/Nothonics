#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

struct NullOptional {
    explicit constexpr NullOptional(int) {}
};
inline constexpr NullOptional kNullOptional{0};

// A value that may be absent, stored inline (no allocation).
template <typename T>
class Optional {
public:
    constexpr Optional() : m_empty{}, m_hasValue(false) {}
    constexpr Optional(NullOptional) : Optional() {}
    Optional(const T& value) : m_hasValue(true) { NT_PLACEMENT_NEW(&m_value) T(value); }
    Optional(T&& value) : m_hasValue(true) { NT_PLACEMENT_NEW(&m_value) T(nt::move(value)); }

    Optional(const Optional& other) : m_hasValue(other.m_hasValue) {
        if (m_hasValue) {
            NT_PLACEMENT_NEW(&m_value) T(other.m_value);
        }
    }

    Optional(Optional&& other) noexcept : m_hasValue(other.m_hasValue) {
        if (m_hasValue) {
            NT_PLACEMENT_NEW(&m_value) T(nt::move(other.m_value));
        }
    }

    Optional& operator=(const Optional& other) {
        if (this != &other) {
            reset();
            if (other.m_hasValue) {
                emplace(other.m_value);
            }
        }
        return *this;
    }

    Optional& operator=(Optional&& other) noexcept {
        if (this != &other) {
            reset();
            if (other.m_hasValue) {
                emplace(nt::move(other.m_value));
            }
        }
        return *this;
    }

    Optional& operator=(NullOptional) {
        reset();
        return *this;
    }

    ~Optional() { reset(); }

    template <typename... Args>
    T& emplace(Args&&... args) {
        reset();
        NT_PLACEMENT_NEW(&m_value) T(nt::forward<Args>(args)...);
        m_hasValue = true;
        return m_value;
    }

    void reset() {
        if (m_hasValue) {
            m_value.~T();
            m_hasValue = false;
        }
    }

    bool hasValue() const { return m_hasValue; }
    explicit operator bool() const { return m_hasValue; }

    T& value() & {
        NT_ASSERT(m_hasValue, "Optional is empty");
        return m_value;
    }
    const T& value() const& {
        NT_ASSERT(m_hasValue, "Optional is empty");
        return m_value;
    }
    T&& value() && {
        NT_ASSERT(m_hasValue, "Optional is empty");
        return nt::move(m_value);
    }

    T valueOr(const T& fallback) const { return m_hasValue ? m_value : fallback; }

    T* operator->() { return &value(); }
    const T* operator->() const { return &value(); }
    T& operator*() { return value(); }
    const T& operator*() const { return value(); }

private:
    struct Empty {};
    union {
        Empty m_empty;
        T m_value;
    };
    bool m_hasValue;
};

} // namespace nt
