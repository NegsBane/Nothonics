#pragma once

// Bytes as the standards of the internet have them: the largest first

#include <Nothonics/Core/Function.h>
#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/StringView.h>

namespace nt::network {

class ByteWriter {
public:
    explicit ByteWriter(Array<u8>& out) : m_out(out) {}
    void number(u64 value, u32 size) {
        for (u32 i = size; i-- > 0;) m_out.push(static_cast<u8>(value >> (i * 8)));
    }
    void u8_(u32 value) { number(value, 1); }
    void u16_(u32 value) { number(value, 2); }
    void u24_(u32 value) { number(value, 3); }
    void u32_(u32 value) { number(value, 4); }
    void bytes(Span<const u8> data) {
        const u32 at = m_out.size();
        m_out.resize(at + static_cast<u32>(data.size()));
        if (!data.empty()) copyMemory(m_out.data() + at, data.data(), data.size());
    }
    void text(StringView t) { bytes({reinterpret_cast<const u8*>(t.data()), t.size()}); }
    // QUIC's numbers, of 1 to 8 bytes
    void varint(u64 value) {
        if (value < 64) number(value, 1);
        else if (value < 16384) number(value | 0x4000, 2);
        else if (value < (1u << 30)) number(value | 0x80000000u, 4);
        else number(value | 0xC000000000000000ull, 8);
    }
    // A length of `size` bytes, for all that is written until end()
    u32 begin(u32 size) { return number(0, size), m_out.size() << 3 | size; }
    void end(u32 mark) {
        const u32 at = mark >> 3, size = mark & 7, length = m_out.size() - at;
        for (u32 i = 0; i < size; ++i) m_out[at - 1 - i] = static_cast<u8>(length >> (i * 8));
    }
    u32 size() const { return m_out.size(); }

private:
    Array<u8>& m_out;
};

// Reading past the end gives zeros, and ok() is false from then on.
class ByteReader {
public:
    explicit ByteReader(Span<const u8> data) : m_data(data) {}
    bool ok() const { return m_ok; }
    bool atEnd() const { return !m_ok || m_at >= m_data.size(); }
    usize left() const { return m_ok ? m_data.size() - m_at : 0; }
    usize at() const { return m_at; }
    u64 number(u32 size) {
        const Span<const u8> from = bytes(size);
        u64 value = 0;
        for (const u8 b : from) value = value << 8 | b;
        return value;
    }
    u32 u8_() { return static_cast<u32>(number(1)); }
    u32 u16_() { return static_cast<u32>(number(2)); }
    u32 u24_() { return static_cast<u32>(number(3)); }
    u32 u32_() { return static_cast<u32>(number(4)); }
    u64 varint() {
        if (left() == 0) return m_ok = false, 0;
        const u32 size = 1u << (m_data[m_at] >> 6);
        return number(size) & ~(3ull << (size * 8 - 2));
    }
    Span<const u8> bytes(u64 size) {
        if (!m_ok || size > m_data.size() - m_at) return m_ok = false, Span<const u8>{};
        const Span<const u8> part = m_data.subspan(m_at, static_cast<usize>(size));
        m_at += static_cast<usize>(size);
        return part;
    }
    Span<const u8> rest() { return bytes(left()); }
    ByteReader part(u32 lengthSize) { return ByteReader(bytes(number(lengthSize))); } // whose length comes first
    ByteReader varpart() { return ByteReader(bytes(varint())); }

private:
    Span<const u8> m_data;
    usize m_at = 0;
    bool m_ok = true;
};

inline bool sameBytes(Span<const u8> a, Span<const u8> b) {
    if (a.size() != b.size()) return false;
    u32 different = 0;
    for (usize i = 0; i < a.size(); ++i) different |= static_cast<u32>(a[i] ^ b[i]);
    return different == 0;
}
inline StringView textOf(Span<const u8> bytes) { return {reinterpret_cast<const char*>(bytes.data()), bytes.size()}; }
inline Span<const u8> bytesOf(StringView text) { return {reinterpret_cast<const u8*>(text.data()), text.size()}; }

} // namespace nt::network
