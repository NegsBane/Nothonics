#pragma once

#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/New.h>
#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// An error with a static message. Log any dynamic detail at the point of failure.
struct Error {
    i32 code = -1;
    const char* message = "";
};

inline constexpr Error makeError(const char* message, i32 code = -1) { return Error{code, message}; }

// Holds either a value of type T or an Error.
template <typename T>
class [[nodiscard]] Result {
public:
    Result(const T& value) : m_ok(true) { NT_PLACEMENT_NEW(&m_value) T(value); }
    Result(T&& value) : m_ok(true) { NT_PLACEMENT_NEW(&m_value) T(nt::move(value)); }
    Result(Error error) : m_ok(false) { NT_PLACEMENT_NEW(&m_error) Error(error); }

    Result(const Result& other) : m_ok(other.m_ok) {
        if (m_ok) {
            NT_PLACEMENT_NEW(&m_value) T(other.m_value);
        } else {
            NT_PLACEMENT_NEW(&m_error) Error(other.m_error);
        }
    }

    Result(Result&& other) noexcept : m_ok(other.m_ok) {
        if (m_ok) {
            NT_PLACEMENT_NEW(&m_value) T(nt::move(other.m_value));
        } else {
            NT_PLACEMENT_NEW(&m_error) Error(other.m_error);
        }
    }

    Result& operator=(const Result& other) {
        if (this != &other) {
            destroy();
            NT_PLACEMENT_NEW(this) Result(other);
        }
        return *this;
    }

    Result& operator=(Result&& other) noexcept {
        if (this != &other) {
            destroy();
            NT_PLACEMENT_NEW(this) Result(nt::move(other));
        }
        return *this;
    }

    ~Result() { destroy(); }

    bool ok() const { return m_ok; }
    explicit operator bool() const { return m_ok; }

    T& value() & {
        NT_ASSERT(m_ok, "Result has no value");
        return m_value;
    }
    const T& value() const& {
        NT_ASSERT(m_ok, "Result has no value");
        return m_value;
    }
    T&& value() && {
        NT_ASSERT(m_ok, "Result has no value");
        return nt::move(m_value);
    }

    const Error& error() const {
        NT_ASSERT(!m_ok, "Result has no error");
        return m_error;
    }

private:
    void destroy() {
        if (m_ok) {
            m_value.~T();
        }
    }

    union {
        T m_value;
        Error m_error;
    };
    bool m_ok;
};

template <>
class [[nodiscard]] Result<void> {
public:
    Result() = default;
    Result(Error error) : m_error(error), m_ok(false) {}

    bool ok() const { return m_ok; }
    explicit operator bool() const { return m_ok; }

    const Error& error() const {
        NT_ASSERT(!m_ok, "Result has no error");
        return m_error;
    }

private:
    Error m_error{};
    bool m_ok = true;
};

} // namespace nt
