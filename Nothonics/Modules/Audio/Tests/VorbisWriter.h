#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Scalar.h>

// A small encoder, written from the format's definition with direct sums, to have something to decode.
namespace nt::audio::test {

class VorbisWriter {
public:
    static constexpr u32 kShort = 64, kLong = 512;
    static constexpr i32 kSteps = 64; // of residues in 1

    struct Options {
        u32 channels = 1, sampleRate = 48000;
        u32 residueType = 1;
        bool coupled = false;
        u32 skipFront = 0; // frames that the positions leave out at the start
        u32 packetsPerPage = 3;
        const char* comments[2] = {};
    };

    // `samples`: one array for each channel, in the order of Vorbis
    static Array<u8> write(const Array<Array<f32>>& samples, const Options& o) {
        VorbisWriter w(o);
        w.headers();
        const u32 frames = samples[0].size() + o.skipFront;
        // Short and long blocks by turns, and two of a kind in between
        const auto isLong = [](u32 block) { return block % 7 != 2 && block % 7 != 3 && block % 7 != 5; };
        i64 center = 0;
        for (u32 block = 0;; ++block) {
            const u32 size = isLong(block) ? kLong : kShort;
            if (block > 0) center += (isLong(block - 1) ? kLong : kShort) / 4 + size / 4;
            w.block(samples, center - static_cast<i64>(size / 2) - o.skipFront, isLong(block), block > 0 && isLong(block - 1), isLong(block + 1));
            const bool last = center >= frames;
            w.packet(last ? frames - o.skipFront : max(center - static_cast<i64>(o.skipFront), i64{0}), last);
            if (last) break;
        }
        return move(w.m_file);
    }

private:
    explicit VorbisWriter(const Options& options) : o(options) {}

    void put(u64 value, u32 count) {
        for (u32 i = 0; i < count; ++i, ++m_bits) {
            if (m_bits % 8 == 0) m_packet.push(0);
            m_packet.back() = static_cast<u8>(m_packet.back() | (value >> i & 1) << (m_bits % 8));
        }
    }
    void code(u32 value, u32 length) { // from the top bit down
        for (u32 i = length; i-- > 0;) put(value >> i & 1, 1);
    }
    void text(const char* s) {
        for (; *s; ++s) put(static_cast<u8>(*s), 8);
    }
    void number(f64 value) { // mantissa * 2^(exponent - 788)
        u32 exponent = 788;
        const u64 sign = value < 0.0 ? 1 : 0;
        for (value = abs(value); value != floor(value); value *= 2.0) --exponent;
        put(static_cast<u64>(value) | static_cast<u64>(exponent) << 21 | sign << 31, 32);
    }

    void headers() {
        put(1, 8), text("vorbis"), put(0, 32), put(o.channels, 8), put(o.sampleRate, 32), put(0, 32), put(0, 32), put(0, 32);
        put(6, 4), put(9, 4), put(1, 8);
        packet(0, false, true);
        put(3, 8), text("vorbis"), put(4, 32), text("test");
        u32 comments = 0;
        for (const char* c : o.comments) comments += c != nullptr;
        put(comments, 32);
        for (const char* c : o.comments) {
            if (!c) continue;
            u32 length = 0;
            while (c[length]) ++length;
            put(length, 32), text(c);
        }
        put(1, 8);
        packet(0, false);

        put(5, 8), text("vorbis");
        put(4 - 1, 8);
        // 0: numbers of 8 bits
        put(0x564342, 24), put(1, 16), put(256, 24), put(0, 1), put(0, 1);
        for (u32 i = 0; i < 256; ++i) put(8 - 1, 5);
        put(0, 4);
        // 1: classes of two parts at once, not all entries in use
        put(0x564342, 24), put(2, 16), put(6, 24), put(0, 1), put(1, 1);
        for (u32 i = 0; i < 6; ++i) {
            put(i < 4, 1);
            if (i < 4) put(2 - 1, 5);
        }
        put(0, 4);
        // 2 and 3: residues, first whole, then what is missing. Pairs of 64 values each, in order of their lengths:
        // 12 bits, longer than the quick table
        const f64 steps[] = {1.0, 1.0 / kSteps};
        for (const f64 step : steps) {
            put(0x564342, 24), put(2, 16), put(4096, 24), put(1, 1), put(12 - 1, 5), put(4096, 13);
            put(1, 4), number(-32.0 * step), number(step), put(6 - 1, 4), put(0, 1);
            for (u32 i = 0; i < 64; ++i) put(i, 6);
        }
        put(0, 6), put(0, 16); // times
        put(2 - 1, 6);         // floors, for each size
        const u32 widths[] = {5, 8}, halves[] = {kShort / 2, kLong / 2};
        for (const u32 bits : widths) {
            put(1, 16), put(1, 5), put(0, 4), put(1 - 1, 3), put(0, 2), put(0 + 1, 8), put(1 - 1, 2), put(bits, 4), put(1u << (bits - 1), bits);
        }
        put(2 - 1, 6); // residues
        for (const u32 half : halves) {
            put(o.residueType, 16), put(0, 24), put(half * (o.residueType == 2 ? o.channels : 1), 24), put(8 - 1, 24), put(2 - 1, 6), put(1, 8);
            put(0, 3), put(0, 1), put(3, 3), put(0, 1), put(2, 8), put(3, 8); // class 0: nothing, class 1: two passes
        }
        put(2 - 1, 6); // mappings
        for (u32 i = 0; i < 2; ++i) {
            put(0, 16), put(0, 1), put(o.coupled, 1);
            if (o.coupled) put(1 - 1, 8), put(0, 1), put(1, 1);
            put(0, 2), put(0, 8), put(i, 8), put(i, 8);
        }
        put(2 - 1, 6); // modes
        for (u32 i = 0; i < 2; ++i) put(i, 1), put(0, 32), put(i, 8);
        put(1, 1);
        packet(0, true, false, true);
    }

    static f64 slope(f64 part) { return sin(kHalfPiF64 * square(sin(kHalfPiF64 * part))); }

    void block(const Array<Array<f32>>& samples, i64 start, bool isLong, bool before, bool after) {
        const u32 size = isLong ? kLong : kShort, half = size / 2;
        put(0, 1), put(isLong, 1);
        if (isLong) put(before, 1), put(after, 1);
        // The floor: up to the middle, then down. In steps of 0.55 decibels
        constexpr u32 kLeft = 195, kMiddle = 205, kRight = 180;
        const u32 guess = kLeft - (kLeft - kRight) / 2;
        for (u32 c = 0; c < o.channels; ++c) put(1, 1), put(kLeft, 8), put(kRight, 8), code(2 * (kMiddle - guess), 8);
        Array<Array<i32>> residues;
        for (u32 c = 0; c < o.channels; ++c) {
            Array<i32>& r = residues.emplace();
            for (u32 k = 0; k < half; ++k) {
                f64 sum = 0.0;
                for (u32 i = 0; i < size; ++i) {
                    const i64 at = start + static_cast<i64>(i);
                    if (at < 0 || at >= samples[c].size()) continue;
                    f64 window = 1.0;
                    const auto edge = [&](u32 from, bool wide, bool rises) { // around a quarter of the block
                        const f64 length = (wide ? kLong : kShort) / 2, x = (i + 0.5 - (from - length / 2)) / length;
                        const f64 part = clamp(rises ? x : 1.0 - x, 0.0, 1.0);
                        window *= slope(part);
                    };
                    if (i < half) edge(size / 4, isLong && before, true);
                    else edge(size - size / 4, isLong && after, false);
                    sum += window * static_cast<f64>(samples[c][static_cast<u32>(at)]) * cos(kPiF64 / half * (i + 0.5 + half / 2.0) * (k + 0.5));
                }
                const u32 middle = half / 2, height = k < middle ? kLeft + k * (kMiddle - kLeft) / middle : kMiddle - (k - middle) * (kMiddle - kRight) / middle;
                const f64 loudness = exp(ln(1.0649863e-07) * (255.0 - height) / 255.0);
                r.push(static_cast<i32>(roundEven(sum * 2.0 / half / loudness * kSteps)));
            }
        }
        for (u32 k = 0; o.coupled && k < half; ++k) {
            const i32 l = residues[0][k], r = residues[1][k];
            const bool left = abs(l) > abs(r);
            const i32 magnitude = left ? l : r;
            residues[0][k] = magnitude;
            residues[1][k] = magnitude > 0 ? l - r : r - l;
        }
        // Vectors: each channel, or all by turns
        Array<Array<i32>> vectors;
        if (o.residueType == 2) {
            Array<i32>& v = vectors.emplace();
            for (u32 k = 0; k < half; ++k) {
                for (u32 c = 0; c < o.channels; ++c) v.push(residues[c][k]);
            }
        } else {
            vectors = residues;
        }
        const u32 parts = vectors[0].size() / 8;
        const auto silent = [&](u32 v, u32 p) {
            for (u32 i = 0; i < 8; ++i) {
                if (vectors[v][p * 8 + i] != 0) return false;
            }
            return true;
        };
        for (u32 p = 0, pass = 0; pass < 2; p + 2 < parts ? p += 2 : (++pass, p = 0)) {
            for (u32 v = 0; pass == 0 && v < vectors.size(); ++v) code((silent(v, p) ? 0u : 2u) + (silent(v, p + 1) ? 0u : 1u), 2);
            for (u32 q = p; q < p + 2; ++q) {
                for (u32 v = 0; v < vectors.size(); ++v) {
                    if (silent(v, q)) continue;
                    for (u32 pair = 0; pair < 4; ++pair) {
                        const i32* at = vectors[v].data() + q * 8;
                        const i32 a = o.residueType == 0 ? at[pair] : at[pair * 2], b = o.residueType == 0 ? at[pair + 4] : at[pair * 2 + 1];
                        const auto index = [&](i32 x) {
                            const i32 whole = clamp((x + 32 * kSteps + kSteps / 2) / kSteps, 0, 63);
                            return static_cast<u32>(pass == 0 ? whole : clamp(x - (whole - 32) * kSteps + 32, 0, 63));
                        };
                        code(index(a) + 64 * index(b), 12);
                    }
                }
            }
        }
    }

    // Ends a packet; pages follow when enough have come together.
    void packet(i64 position, bool last, bool alone = false, bool flush = false) {
        const u32 before = m_page.size();
        m_page.resize(before + m_packet.size());
        for (u32 i = 0; i < m_packet.size(); ++i) m_page[before + i] = m_packet[i];
        u32 rest = m_packet.size();
        for (; rest >= 255; rest -= 255) m_lacing.push(255);
        m_lacing.push(static_cast<u8>(rest));
        m_packet.clear();
        m_bits = 0;
        const bool end = last && !flush;
        if (end || alone || flush || ++m_waiting >= o.packetsPerPage) page(position, end);
    }
    void page(i64 position, bool end) {
        u32 lace = 0, data = 0;
        while (lace < m_lacing.size()) { // small ones, so that packets go across pages
            const u32 count = min(m_lacing.size() - lace, 2u + m_sequence % 5);
            const bool goesOn = lace > 0 && m_lacing[lace - 1] == 255, final = lace + count == m_lacing.size();
            const u32 begin = m_file.size();
            const auto bytes = [&](u64 value, u32 n) {
                for (u32 i = 0; i < n; ++i) m_file.push(static_cast<u8>(value >> (8 * i)));
            };
            bytes(0x5367674F, 4), bytes(0, 1), bytes((goesOn ? 1u : 0u) | (m_sequence == 0 ? 2u : 0u) | (end && final ? 4u : 0u), 1);
            bytes(final ? static_cast<u64>(position) : ~0ull, 8), bytes(77, 4), bytes(m_sequence++, 4), bytes(0, 4), bytes(count, 1);
            u32 size = 0;
            for (u32 i = 0; i < count; ++i) m_file.push(m_lacing[lace + i]), size += m_lacing[lace + i];
            for (u32 i = 0; i < size; ++i) m_file.push(m_page[data + i]);
            data += size;
            lace += count;
            u32 sum = 0;
            for (u32 i = begin; i < m_file.size(); ++i) {
                sum ^= static_cast<u32>(m_file[i]) << 24;
                for (u32 b = 0; b < 8; ++b) sum = sum << 1 ^ (sum >> 31 ? 0x04C11DB7u : 0u);
            }
            for (u32 i = 0; i < 4; ++i) m_file[begin + 22 + i] = static_cast<u8>(sum >> (8 * i));
        }
        m_page.clear();
        m_lacing.clear();
        m_waiting = 0;
    }

    Options o;
    Array<u8> m_packet, m_page, m_lacing, m_file;
    u32 m_bits = 0, m_waiting = 0, m_sequence = 0;
};

} // namespace nt::audio::test
