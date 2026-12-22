#pragma once

#include <Nothonics/Core/TypeTraits.h>

namespace nt {

// Runs a callable when it goes out of scope, unless dismissed.
template <typename F>
class ScopeGuard {
public:
    explicit ScopeGuard(F function) : m_function(nt::move(function)) {}
    ~ScopeGuard() {
        if (m_active) {
            m_function();
        }
    }
    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;

    void dismiss() { m_active = false; }

private:
    F m_function;
    bool m_active = true;
};

namespace detail {
struct DeferHelper {
    template <typename F>
    ScopeGuard<F> operator+(F function) {
        return ScopeGuard<F>(nt::move(function));
    }
};
} // namespace detail

} // namespace nt

// Runs the following block at scope exit: NT_DEFER { cleanup(); };
#define NT_DEFER auto NT_CONCAT(ntDefer_, __LINE__) = ::nt::detail::DeferHelper{} + [&]()

// Bitwise operators for a scoped enum used as a set of flags.
#define NT_ENUM_FLAGS(Enum)                                                                                         \
    [[maybe_unused]] constexpr Enum operator|(Enum a, Enum b) {                                                                      \
        return static_cast<Enum>(static_cast<::nt::UnderlyingTypeT<Enum>>(a) |                                     \
                                 static_cast<::nt::UnderlyingTypeT<Enum>>(b));                                     \
    }                                                                                                               \
    [[maybe_unused]] constexpr Enum operator&(Enum a, Enum b) {                                                                      \
        return static_cast<Enum>(static_cast<::nt::UnderlyingTypeT<Enum>>(a) &                                     \
                                 static_cast<::nt::UnderlyingTypeT<Enum>>(b));                                     \
    }                                                                                                               \
    [[maybe_unused]] constexpr Enum operator^(Enum a, Enum b) {                                                                      \
        return static_cast<Enum>(static_cast<::nt::UnderlyingTypeT<Enum>>(a) ^                                     \
                                 static_cast<::nt::UnderlyingTypeT<Enum>>(b));                                     \
    }                                                                                                               \
    [[maybe_unused]] constexpr Enum operator~(Enum a) { return static_cast<Enum>(~static_cast<::nt::UnderlyingTypeT<Enum>>(a)); }  \
    [[maybe_unused]] constexpr Enum& operator|=(Enum& a, Enum b) { return a = a | b; }                                               \
    [[maybe_unused]] constexpr Enum& operator&=(Enum& a, Enum b) { return a = a & b; }                                               \
    [[maybe_unused]] constexpr Enum& operator^=(Enum& a, Enum b) { return a = a ^ b; }

namespace nt {

// True if every bit of `flags` is set in `value` (and `flags` is not empty).
template <typename Enum>
constexpr bool hasAllFlags(Enum value, Enum flags) {
    const auto bits = static_cast<UnderlyingTypeT<Enum>>(flags);
    return bits != 0 && (static_cast<UnderlyingTypeT<Enum>>(value) & bits) == bits;
}

// True if any bit of `flags` is set in `value`.
template <typename Enum>
constexpr bool hasAnyFlag(Enum value, Enum flags) {
    return (static_cast<UnderlyingTypeT<Enum>>(value) & static_cast<UnderlyingTypeT<Enum>>(flags)) != 0;
}

} // namespace nt
