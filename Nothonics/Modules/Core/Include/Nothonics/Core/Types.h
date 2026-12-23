#pragma once

#include <Nothonics/Core/Config.h>

// Fundamental types come from compiler-predefined macros, so no C or C++ library header is needed
// (WebAssembly builds have none). They are the same types the platform headers use for <stdint.h>.
namespace nt {

using u8 = __UINT8_TYPE__;
using u16 = __UINT16_TYPE__;
using u32 = __UINT32_TYPE__;
using u64 = __UINT64_TYPE__;
using i8 = __INT8_TYPE__;
using i16 = __INT16_TYPE__;
using i32 = __INT32_TYPE__;
using i64 = __INT64_TYPE__;
using f32 = float;
using f64 = double;
using usize = __SIZE_TYPE__;
using isize = __PTRDIFF_TYPE__;
using uptr = __UINTPTR_TYPE__;
using nullptr_t = decltype(nullptr);

inline constexpr u8 kMaxU8 = 0xFFu;
inline constexpr u16 kMaxU16 = 0xFFFFu;
inline constexpr u32 kMaxU32 = 0xFFFFFFFFu;
inline constexpr u64 kMaxU64 = 0xFFFFFFFFFFFFFFFFull;
inline constexpr usize kMaxUSize = static_cast<usize>(-1);
inline constexpr i32 kMaxI32 = 0x7FFFFFFF;
inline constexpr i32 kMinI32 = -kMaxI32 - 1;
inline constexpr i64 kMaxI64 = 0x7FFFFFFFFFFFFFFFll;
inline constexpr i64 kMinI64 = -kMaxI64 - 1;
inline constexpr f32 kMaxF32 = 3.402823466e+38f;
inline constexpr f32 kEpsilonF32 = 1.192092896e-07f;
inline constexpr f64 kMaxF64 = 1.7976931348623158e+308;
inline constexpr f64 kEpsilonF64 = 2.2204460492503131e-16;

// struct NT_REFLECT Settings { ... }: the tool NtReflect describes this type for editors and files. See Reflection.h.
#define NT_REFLECT

static_assert(sizeof(u8) == 1 && sizeof(u16) == 2 && sizeof(u32) == 4 && sizeof(u64) == 8, "Fixed-width types");
static_assert(sizeof(f32) == 4 && sizeof(f64) == 8, "IEEE-754 floats required");
static_assert(sizeof(void*) == sizeof(uptr), "uptr must hold a pointer");

} // namespace nt
