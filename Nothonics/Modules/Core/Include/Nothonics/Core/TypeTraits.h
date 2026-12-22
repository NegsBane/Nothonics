#pragma once

#include <Nothonics/Core/Types.h>

// Type traits and value-category helpers built on compiler intrinsics (no <type_traits>/<utility>).
namespace nt {

template <typename T>
struct RemoveReference {
    using Type = T;
};
template <typename T>
struct RemoveReference<T&> {
    using Type = T;
};
template <typename T>
struct RemoveReference<T&&> {
    using Type = T;
};
template <typename T>
using RemoveReferenceT = typename RemoveReference<T>::Type;

template <typename T>
struct RemoveConst {
    using Type = T;
};
template <typename T>
struct RemoveConst<const T> {
    using Type = T;
};
template <typename T>
using RemoveConstT = typename RemoveConst<T>::Type;

template <typename T>
struct RemoveVolatile {
    using Type = T;
};
template <typename T>
struct RemoveVolatile<volatile T> {
    using Type = T;
};

// Removes const, volatile and references.
template <typename T>
using RemoveCVRefT = typename RemoveVolatile<RemoveConstT<RemoveReferenceT<T>>>::Type;

// The type a by-value parameter would have (arrays and functions become pointers).
template <typename T>
using DecayT = __decay(T);

template <typename T>
using UnderlyingTypeT = __underlying_type(T);

template <typename T>
T&& declareValue() noexcept; // unevaluated contexts only

template <typename T>
inline constexpr bool kIsLValueReference = false;
template <typename T>
inline constexpr bool kIsLValueReference<T&> = true;

template <typename T>
inline constexpr bool kIsTriviallyCopyable = __is_trivially_copyable(T);
template <typename T>
inline constexpr bool kIsTriviallyDestructible = __is_trivially_destructible(T);
template <typename T>
inline constexpr bool kIsIntegral = __is_integral(T);
template <typename T>
inline constexpr bool kIsFloatingPoint = __is_floating_point(T);
template <typename T>
inline constexpr bool kIsArithmetic = __is_arithmetic(T);
template <typename T>
inline constexpr bool kIsSigned = __is_signed(T);
template <typename T>
inline constexpr bool kIsEnum = __is_enum(T);
template <typename A, typename B>
inline constexpr bool kIsSame = __is_same(A, B);
template <typename From, typename To>
inline constexpr bool kIsConvertible = __is_convertible(From, To);
template <typename T>
inline constexpr bool kIsPointer = __is_pointer(T);
template <typename T, typename... Args>
inline constexpr bool kIsConstructible = __is_constructible(T, Args...);

// Casts to an rvalue so the value can be moved from.
template <typename T>
[[nodiscard]] constexpr RemoveReferenceT<T>&& move(T&& value) noexcept {
    return static_cast<RemoveReferenceT<T>&&>(value);
}

// Preserves the value category of a forwarding reference.
template <typename T>
[[nodiscard]] constexpr T&& forward(RemoveReferenceT<T>& value) noexcept {
    return static_cast<T&&>(value);
}
template <typename T>
[[nodiscard]] constexpr T&& forward(RemoveReferenceT<T>&& value) noexcept {
    static_assert(!kIsLValueReference<T>, "Cannot forward an rvalue as an lvalue");
    return static_cast<T&&>(value);
}

template <typename T>
constexpr void swap(T& a, T& b) noexcept {
    T temporary = nt::move(a);
    a = nt::move(b);
    b = nt::move(temporary);
}

// Reinterprets the bits of a value as another type of the same size.
template <typename To, typename From>
[[nodiscard]] constexpr To bitCast(const From& value) noexcept {
    static_assert(sizeof(To) == sizeof(From), "bitCast requires equal sizes");
    return __builtin_bit_cast(To, value);
}

} // namespace nt
