#pragma once

// ---------------------------------------------------------------------------
// Platform
// ---------------------------------------------------------------------------
#if defined(_WIN32)
    #define NT_PLATFORM_WINDOWS 1
#elif defined(__wasm__)
    #define NT_PLATFORM_WEB 1
#else
    #error "Nothonics: unsupported platform (Windows and the Web are supported)"
#endif

#ifndef NT_PLATFORM_WINDOWS
    #define NT_PLATFORM_WINDOWS 0
#endif
#ifndef NT_PLATFORM_WEB
    #define NT_PLATFORM_WEB 0
#endif

// ---------------------------------------------------------------------------
// Architecture
// ---------------------------------------------------------------------------
#if defined(__x86_64__) || defined(_M_X64)
    #define NT_ARCH_X64 1
#elif defined(__wasm32__)
    #define NT_ARCH_WASM32 1
#elif defined(__wasm64__)
    #define NT_ARCH_WASM64 1
#else
    #error "Nothonics: unsupported architecture (x64, wasm32 and wasm64 are supported)"
#endif

#ifndef NT_ARCH_X64
    #define NT_ARCH_X64 0
#endif
#ifndef NT_ARCH_WASM32
    #define NT_ARCH_WASM32 0
#endif
#ifndef NT_ARCH_WASM64
    #define NT_ARCH_WASM64 0
#endif

// ---------------------------------------------------------------------------
// Compiler
// ---------------------------------------------------------------------------
#if defined(__clang__)
    #define NT_COMPILER_CLANG 1
#else
    #error "Nothonics: Clang is required"
#endif

// ---------------------------------------------------------------------------
// Build configuration (set by the build system)
// ---------------------------------------------------------------------------
#ifndef NT_BUILD_DEBUG
    #define NT_BUILD_DEBUG 0
#endif
#ifndef NT_BUILD_DEVELOPMENT
    #define NT_BUILD_DEVELOPMENT 0
#endif
#ifndef NT_BUILD_PROFILE
    #define NT_BUILD_PROFILE 0
#endif
#ifndef NT_BUILD_SHIPPING
    #define NT_BUILD_SHIPPING 0
#endif

#ifndef NT_ENABLE_ASSERTS
    #define NT_ENABLE_ASSERTS (NT_BUILD_DEBUG || NT_BUILD_DEVELOPMENT)
#endif

#ifndef NT_ENABLE_PROFILER
    #define NT_ENABLE_PROFILER (NT_BUILD_DEBUG || NT_BUILD_DEVELOPMENT || NT_BUILD_PROFILE)
#endif

// Shaders remember how they were compiled, see RHI/ShaderReload.h.
#ifndef NT_ENABLE_SHADER_RELOAD
    #if defined(__wasm__)
        #define NT_ENABLE_SHADER_RELOAD 0
    #else
        #define NT_ENABLE_SHADER_RELOAD (NT_BUILD_DEBUG || NT_BUILD_DEVELOPMENT)
    #endif
#endif

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "Nothonics assumes a little-endian target");

// ---------------------------------------------------------------------------
// Compiler helpers
// ---------------------------------------------------------------------------
#define NT_FORCEINLINE inline __attribute__((always_inline))
#define NT_NOINLINE __attribute__((noinline))
#define NT_COLD __attribute__((cold))
#define NT_LIKELY(x) __builtin_expect(!!(x), 1)
#define NT_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define NT_DEBUG_BREAK() __builtin_debugtrap()
#define NT_PRINTF_FORMAT(formatIndex, firstArg) __attribute__((format(printf, formatIndex, firstArg)))
#define NT_UNUSED(x) ((void)(x))
#define NT_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define NT_CONCAT_INNER(a, b) a##b
#define NT_CONCAT(a, b) NT_CONCAT_INNER(a, b)
