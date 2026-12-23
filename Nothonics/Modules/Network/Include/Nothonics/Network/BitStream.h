#pragma once

// Values in as few bits as they need. One function can write and read, so that both sides always agree:
//
//   template <typename Stream> void describe(Stream& s, Shot& shot) {
//       s.whole(shot.weapon, 0, 12);                  // 4 bits
//       s.number(shot.angle, 0.0f, 360.0f, 0.1f);     // 12 bits, to a tenth of a degree
//       s.position(shot.from, 1000.0f, 0.01f);
//       if (s.flag(shot.hit)) s.bits(shot.target, 16);
//   }
//   BitWriter w;  describe(w, shot);  send(w.finish());
//   BitReader r(data);  describe(r, shot);  if (!r.ok()) ...;    // what others send can be anything
//
// What a reader gives is always inside of the limits, also when the data is damaged.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>

namespace nt::network {

constexpr u32 bitsFor(u64 largest) { // for 0 to `largest`
    u32 bits = 0;
    for (; largest; largest >>= 1) ++bits;
    return bits;
}

// What writers and readers have in common. `Self` has raw(value, bits).
template <typename Self>
class BitStream {
public:
    void bits(u32& value, u32 count) { self().raw(value, count); }
    void bits(u64& value, u32 count) {
        u32 low = static_cast<u32>(value), high = static_cast<u32>(value >> 32);
        self().raw(low, min(count, 32u));
        if (count > 32) self().raw(high, count - 32);
        else high = 0;
        if (Self::kReads) value = static_cast<u64>(high) << 32 | low;
    }
    // Returns it, for `if (s.flag(has)) ...`.
    bool flag(bool& value) {
        u32 bit = value;
        self().raw(bit, 1);
        return value = bit != 0;
    }
    template <typename T>
    void whole(T& value, i64 least, i64 most) {
        const u64 range = static_cast<u64>(most) - static_cast<u64>(least);
        u64 steps = static_cast<u64>(clamp(static_cast<i64>(value), least, most)) - static_cast<u64>(least);
        bits(steps, bitsFor(range));
        if (steps > range) self().fail(), steps = 0;
        if (Self::kReads) value = static_cast<T>(static_cast<i64>(static_cast<u64>(least) + steps));
    }
    template <typename T>
        requires(__is_enum(T))
    void choice(T& value, T most) {
        u32 number = static_cast<u32>(value);
        whole(number, 0, static_cast<i64>(most));
        value = static_cast<T>(number);
    }
    // Small numbers take few bits: 5 for those below 8, 10 below 64...
    void count(u32& value) {
        u32 groups = (max(bitsFor(value), 1u) + 3) / 4 - 1; // of 4 bits
        self().raw(groups, 3);
        self().raw(value, (groups + 1) * 4);
    }
    // To the nearest of steps that are `precision` apart, or a little closer. Both ends come out exactly.
    void number(f32& value, f32 least, f32 most, f32 precision) {
        if constexpr (requires { self().note(value, precision); }) return self().note(clamp(value, least, most), precision);
        const u32 steps = static_cast<u32>(min(ceil(static_cast<f64>(most - least) / static_cast<f64>(precision)), 4294967295.0));
        const f64 part = clamp((static_cast<f64>(value) - static_cast<f64>(least)) / static_cast<f64>(most - least), 0.0, 1.0);
        u32 at = value == value ? static_cast<u32>(part * steps + 0.5) : 0;
        self().raw(at, bitsFor(steps));
        if (at > steps) self().fail(), at = 0;
        if (Self::kReads) value = at == steps ? most : static_cast<f32>(static_cast<f64>(least) + static_cast<f64>(most - least) * at / steps);
    }
    void exact(f32& value) {
        u32 word = __builtin_bit_cast(u32, value);
        self().raw(word, 32);
        value = __builtin_bit_cast(f32, word);
    }
    // From -limit to limit
    void position(Vec3& value, f32 limit, f32 precision) {
        for (u32 i = 0; i < 3; ++i) number(value[i], -limit, limit, precision);
    }
    void position(Vec2& value, f32 limit, f32 precision) {
        for (u32 i = 0; i < 2; ++i) number(value[i], -limit, limit, precision);
    }
    // A unit quaternion: three of its parts. With 11 bits each, 35 in all, it is right to a tenth of a degree.
    void rotation(Quat& value, u32 bitsEach = 11) {
        f32 q[4] = {value.x, value.y, value.z, value.w};
        u32 largest = 0;
        for (u32 i = 1; i < 4; ++i) {
            if (abs(q[i]) > abs(q[largest])) largest = i;
        }
        const f32 turn = q[largest] < 0.0f ? -1.0f : 1.0f;
        self().raw(largest, 2);
        constexpr f32 kMost = 0.70710678f; // the others are not larger
        f32 rest = 1.0f;
        for (u32 i = 0; i < 4; ++i) {
            if (i == largest) continue;
            f32 part = q[i] * turn;
            number(part, -kMost, kMost, 2.0f * kMost / static_cast<f32>((1u << bitsEach) - 1));
            q[i] = part;
            rest -= part * part;
        }
        if (!Self::kReads) return;
        q[largest] = sqrt(max(rest, 0.0f));
        value = normalize(Quat{q[0], q[1], q[2], q[3]});
    }
    void text(String& value, u32 longest = 255) {
        u32 size = min(static_cast<u32>(value.size()), longest);
        whole(size, 0, longest);
        if (Self::kReads) value = {};
        for (u32 i = 0; i < size && self().ok(); ++i) {
            u32 c = Self::kReads ? 0 : static_cast<u8>(value.view()[i]);
            self().raw(c, 8);
            if (Self::kReads) value += static_cast<char>(c);
        }
    }
    void bytes(Array<u8>& value, u32 most) {
        u32 size = value.size();
        whole(size, 0, most);
        if (Self::kReads) {
            value.clear();
            if (size > self().bitsLeft() / 8) return self().fail(); // before memory is taken for it
            value.resize(size);
        }
        for (u32 i = 0; i < size; ++i) {
            u32 b = value[i];
            self().raw(b, 8);
            value[i] = static_cast<u8>(b);
        }
    }

private:
    Self& self() { return static_cast<Self&>(*this); }
};

class BitWriter : public BitStream<BitWriter> {
public:
    static constexpr bool kReads = false;

    void raw(u32& value, u32 count) { put(value, count); }
    void put(u32 value, u32 count) {
        if (count == 0) return;
        m_word |= static_cast<u64>(count < 32 ? value & ((1u << count) - 1) : value) << m_used;
        m_used += count;
        while (m_used >= 8) {
            m_data.push(static_cast<u8>(m_word));
            m_word >>= 8;
            m_used -= 8;
        }
    }
    void fail() {}
    static bool ok() { return true; }
    u32 bitsLeft() const { return kMaxU32; }
    u32 bitCount() const { return m_data.size() * 8 + m_used; }
    // Fills the last byte.
    Span<const u8> finish() {
        if (m_used) put(0, 8 - m_used);
        return m_data.span();
    }
    void clear() {
        m_data.clear();
        m_word = 0;
        m_used = 0;
    }
    // To take back what turned out to be too much
    struct Mark {
        u32 bytes, used;
        u64 word;
    };
    Mark mark() const { return {m_data.size(), m_used, m_word}; }
    void rewind(const Mark& m) {
        m_data.resize(m.bytes);
        m_used = m.used;
        m_word = m.word;
    }

private:
    Array<u8> m_data;
    u64 m_word = 0;
    u32 m_used = 0;
};

// Instead of writing, notes the values and how exact they are: to compare two that have come different ways.
class BitMeasure : public BitStream<BitMeasure> {
public:
    static constexpr bool kReads = false;
    struct Value {
        f64 value;
        f32 precision;
    };

    void raw(u32& value, u32 count) { values.push({static_cast<f64>(count < 32 ? value & ((1u << count) - 1) : value), 0.0f}); }
    void note(f32 value, f32 precision) { values.push({static_cast<f64>(value), precision}); }
    void fail() {}
    static bool ok() { return true; }
    u32 bitsLeft() const { return kMaxU32; }
    // Both have been rounded, perhaps to different sides
    static bool same(Span<const Value> a, Span<const Value> b) {
        if (a.size() != b.size()) return false;
        for (usize i = 0; i < a.size(); ++i) {
            if (!(abs(a[i].value - b[i].value) <= static_cast<f64>(a[i].precision) * 1.5)) return false;
        }
        return true;
    }

    Array<Value> values;
};

class BitReader : public BitStream<BitReader> {
public:
    static constexpr bool kReads = true;

    explicit BitReader(Span<const u8> data) : m_data(data) {}

    void raw(u32& value, u32 count) { value = take(count); }
    u32 take(u32 count) { // zeros after the end
        if (count > bitsLeft()) {
            fail();
            return 0;
        }
        while (m_used < count) {
            m_word |= static_cast<u64>(m_data[m_at++]) << m_used;
            m_used += 8;
        }
        const u32 value = static_cast<u32>(count < 32 ? m_word & ((1ull << count) - 1) : m_word);
        m_word >>= count;
        m_used -= count;
        return value;
    }
    void fail() {
        m_failed = true;
        m_at = m_data.size();
        m_word = 0;
        m_used = 0;
    }
    bool ok() const { return !m_failed; }
    u32 bitsLeft() const { return static_cast<u32>(m_data.size() - m_at) * 8 + m_used; }

private:
    Span<const u8> m_data;
    usize m_at = 0;
    u64 m_word = 0;
    u32 m_used = 0;
    bool m_failed = false;
};

} // namespace nt::network
