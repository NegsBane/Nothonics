#pragma once

#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/StringView.h>

namespace nt {

// Unpredictable bytes from the operating system or browser, for identifiers, seeds and secrets.
void secureRandomBytes(void* data, usize size);

// A 128-bit identifier that is unique without a central registry, for assets, saved objects and sessions.
struct Guid {
    u64 high = 0;
    u64 low = 0;

    static constexpr usize kTextSize = 36;

    // A new random one (RFC 9562, version 4).
    static Guid create();
    // Always the same one for the same name in the same namespace (version 8).
    static Guid fromName(StringView name, Guid space);
    static Guid fromName(StringView name);
    // Reads "6ba7b810-9dad-11d1-80b4-00c04fd430c8" in either case, also in braces or without the dashes.
    static bool parse(StringView text, Guid& guid);
    // Writes lowercase text with dashes and a terminating zero.
    void print(char (&text)[kTextSize + 1]) const;

    constexpr bool isNull() const { return (high | low) == 0; }
    friend constexpr bool operator==(const Guid&, const Guid&) = default;
    friend constexpr bool operator<(const Guid& a, const Guid& b) { return a.high != b.high ? a.high < b.high : a.low < b.low; }
};

template <>
struct Hasher<Guid> {
    constexpr u64 operator()(const Guid& guid) const { return hashCombine(guid.high, guid.low); }
};

} // namespace nt
