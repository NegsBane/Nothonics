#pragma once

#include <Nothonics/Core/StringView.h>

namespace nt {

// An interned string: equal text always yields the same small integer id, so names compare and
// hash as integers. The text is stored once, null-terminated, for the life of the process.
// Interning is thread-safe.
class Name {
public:
    constexpr Name() = default;
    explicit Name(StringView text);

    // The empty Name (id 0) has empty text.
    StringView view() const;
    const char* cStr() const;
    u32 id() const { return m_id; }
    bool isEmpty() const { return m_id == 0; }

    friend bool operator==(Name a, Name b) { return a.m_id == b.m_id; }

    // Number of distinct names interned so far.
    static u32 count();

private:
    u32 m_id = 0;
};

template <>
struct Hasher<Name> {
    constexpr u64 operator()(Name name) const { return hashMix(name.id()); }
};

} // namespace nt
