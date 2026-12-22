#pragma once

#include <Nothonics/Core/Types.h>

namespace nt {

NT_FORCEINLINE void copyMemory(void* destination, const void* source, usize bytes) {
    __builtin_memcpy(destination, source, bytes);
}

NT_FORCEINLINE void moveMemory(void* destination, const void* source, usize bytes) {
    __builtin_memmove(destination, source, bytes);
}

NT_FORCEINLINE void setMemory(void* destination, u8 value, usize bytes) { __builtin_memset(destination, value, bytes); }

NT_FORCEINLINE void zeroMemory(void* destination, usize bytes) { __builtin_memset(destination, 0, bytes); }

constexpr bool isPowerOfTwo(usize value) { return value != 0 && (value & (value - 1)) == 0; }

// alignment must be a power of two.
constexpr usize alignUp(usize value, usize alignment) { return (value + alignment - 1) & ~(alignment - 1); }
constexpr usize alignDown(usize value, usize alignment) { return value & ~(alignment - 1); }

inline void* alignPointer(void* pointer, usize alignment) {
    return reinterpret_cast<void*>(alignUp(reinterpret_cast<uptr>(pointer), alignment));
}

} // namespace nt
