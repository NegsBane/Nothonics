#pragma once

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/StringView.h>

// Type names and identifiers without RTTI, computed at compile time from the compiler's
// function signature string. Stable across builds and modules for the same type spelling.
namespace nt {

template <typename T>
constexpr StringView typeName() {
    // Clang: "StringView nt::typeName() [T = <type>]"
    constexpr StringView signature = __PRETTY_FUNCTION__;
    constexpr StringView marker = "T = ";
    constexpr usize start = signature.find(marker) + marker.size();
    constexpr usize end = signature.findLast(']');
    return signature.substr(start, end - start);
}

struct TypeId {
    u64 value = 0;

    constexpr bool valid() const { return value != 0; }
    friend constexpr bool operator==(TypeId, TypeId) = default;
};

template <typename T>
constexpr TypeId typeIdOf() {
    constexpr StringView name = typeName<T>();
    return TypeId{fnv1a64(name.data(), name.size())};
}

template <>
struct Hasher<TypeId> {
    constexpr u64 operator()(TypeId id) const { return id.value; }
};

} // namespace nt
