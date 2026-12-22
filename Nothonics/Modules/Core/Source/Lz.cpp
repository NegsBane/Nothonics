#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/Memory.h>

// The LZ4 block format. A block is a list of sequences:
//   token     high 4 bits: literal count, low 4 bits: match length - 4; 15 means that bytes follow,
//             which are added up until one is not 255
//   literals  copied as they are
//   offset    16 bits: how far back the match starts
// The last sequence has literals only. The format wants the last 5 bytes to be literals, and no match to
// start within the last 12.

namespace nt {
namespace {

constexpr u32 kMinMatch = 4;
constexpr u32 kLastLiterals = 5;
constexpr u32 kLastMatchStart = 12;
constexpr u32 kMaxOffset = 65535;

NT_FORCEINLINE u32 read32(const u8* p) {
    u32 value;
    __builtin_memcpy(&value, p, 4);
    return value;
}
NT_FORCEINLINE u64 read64(const u8* p) {
    u64 value;
    __builtin_memcpy(&value, p, 8);
    return value;
}

// Bytes that are the same at a and b; b stays below `end`.
u32 commonLength(const u8* a, const u8* b, const u8* end) {
    const u8* const start = b;
    while (end - b >= 8) {
        const u64 difference = read64(a) ^ read64(b);
        if (difference) return static_cast<u32>(b - start) + static_cast<u32>(__builtin_ctzll(difference)) / 8;
        a += 8;
        b += 8;
    }
    while (b < end && *a == *b) ++a, ++b;
    return static_cast<u32>(b - start);
}

u8* writeLength(u8* to, u32 rest) {
    for (; rest >= 255; rest -= 255) *to++ = 255;
    *to++ = static_cast<u8>(rest);
    return to;
}

u8* writeSequence(u8* to, const u8* literals, u32 count, u32 offset, u32 length) {
    u8* const token = to++;
    const u32 match = length - kMinMatch;
    *token = static_cast<u8>(((count < 15 ? count : 15) << 4) | (match < 15 ? match : 15));
    if (count >= 15) to = writeLength(to, count - 15);
    if (count) copyMemory(to, literals, count);
    to += count;
    *to++ = static_cast<u8>(offset);
    *to++ = static_cast<u8>(offset >> 8);
    if (match >= 15) to = writeLength(to, match - 15);
    return to;
}

u8* writeLastLiterals(u8* to, const u8* literals, u32 count) {
    *to++ = static_cast<u8>((count < 15 ? count : 15) << 4);
    if (count >= 15) to = writeLength(to, count - 15);
    if (count) copyMemory(to, literals, count);
    return to + count;
}

// One candidate per hash, and bigger steps through data that does not compress.
u8* compressFast(const u8* data, u32 size, u8* to) {
    constexpr u32 kHashBits = 14;
    const auto hash = [](const u8* p) { return (read32(p) * 0x9E3779B1u) >> (32 - kHashBits); };
    Array<u32> table; // positions
    table.resize(1u << kHashBits);
    const u32 lastStart = size - kLastMatchStart;
    const u8* const matchEnd = data + size - kLastLiterals;
    u32 anchor = 0, position = 1, misses = 0; // position 0 is what empty entries point to: a valid candidate
    while (position <= lastStart) {
        u32& entry = table[hash(data + position)];
        u32 candidate = entry;
        entry = position;
        if (position - candidate > kMaxOffset || read32(data + candidate) != read32(data + position)) {
            position += 1 + (misses++ >> 6);
            continue;
        }
        while (position > anchor && candidate > 0 && data[position - 1] == data[candidate - 1]) --position, --candidate;
        const u32 length = kMinMatch + commonLength(data + candidate + kMinMatch, data + position + kMinMatch, matchEnd);
        to = writeSequence(to, data + anchor, position - anchor, position - candidate, length);
        position += length;
        anchor = position;
        misses = 0;
        if (position <= lastStart) table[hash(data + position - 2)] = position - 2;
    }
    return writeLastLiterals(to, data + anchor, size - anchor);
}

// Searches chains of earlier places with the same hash, and looks one byte ahead for a longer match.
class ChainCompressor {
public:
    ChainCompressor(const u8* data, u32 size, u32 depth) : m_data(data), m_size(size), m_depth(depth) {
        m_head.resize(1u << kHashBits);
        for (u32& h : m_head) h = kNone;
        m_previous.resize(kMaxOffset + 1);
    }

    u8* run(u8* to) {
        const u32 lastStart = m_size - kLastMatchStart;
        u32 anchor = 0, position = 0;
        while (position <= lastStart) {
            Match best = find(position);
            if (best.length < kMinMatch) {
                ++position;
                continue;
            }
            while (position + 1 <= lastStart) {
                const Match next = find(position + 1);
                if (next.length <= best.length + 1) break;
                best = next;
                ++position;
            }
            to = writeSequence(to, m_data + anchor, position - anchor, best.offset, best.length);
            position += best.length;
            anchor = position;
        }
        return writeLastLiterals(to, m_data + anchor, m_size - anchor);
    }

private:
    static constexpr u32 kHashBits = 16;
    static constexpr u32 kNone = 0xFFFFFFFFu;
    struct Match {
        u32 length = 0, offset = 0;
    };

    static u32 hash(const u8* p) { return (read32(p) * 0x9E3779B1u) >> (32 - kHashBits); }

    Match find(u32 position) {
        for (; m_inserted < position; ++m_inserted) {
            u32& head = m_head[hash(m_data + m_inserted)];
            m_previous[m_inserted & kMaxOffset] = head;
            head = m_inserted;
        }
        Match best;
        const u8* const here = m_data + position;
        const u8* const end = m_data + m_size - kLastLiterals;
        const u32 longest = static_cast<u32>(end - here);
        u32 candidate = m_head[hash(here)];
        for (u32 i = 0; i < m_depth && candidate != kNone && position - candidate <= kMaxOffset; ++i) {
            const u8* const there = m_data + candidate;
            if (read32(there) == read32(here) && (best.length == 0 || there[best.length] == here[best.length])) {
                const u32 length = kMinMatch + commonLength(there + kMinMatch, here + kMinMatch, end);
                if (length > best.length) best = {length, position - candidate};
                if (length >= longest) break;
            }
            const u32 before = m_previous[candidate & kMaxOffset];
            if (before == kNone || before >= candidate) break; // the slot was reused
            candidate = before;
        }
        return best;
    }

    const u8* m_data;
    u32 m_size, m_depth, m_inserted = 0;
    Array<u32> m_head, m_previous;
};

// Adds the bytes that follow a count of 15.
NT_FORCEINLINE bool readLength(const u8*& in, const u8* end, u64& length) {
    u8 byte;
    do {
        if (in == end) return false;
        byte = *in++;
        length += byte;
    } while (byte == 255);
    return true;
}

} // namespace

void lzCompress(Span<const u8> data, Array<u8>& out, CompressionLevel level) {
    const u64 bound = static_cast<u64>(data.size()) + data.size() / 255 + 16;
    NT_ASSERT(bound <= kMaxU32, "lzCompress: compress large data in pieces");
    const u32 size = static_cast<u32>(data.size());
    out.clear();
    out.resize(static_cast<u32>(bound));
    u8* end;
    if (size <= kLastMatchStart || level == CompressionLevel::Store) {
        end = writeLastLiterals(out.data(), data.data(), size);
    } else if (level == CompressionLevel::Fast) {
        end = compressFast(data.data(), size, out.data());
    } else {
        end = ChainCompressor(data.data(), size, level == CompressionLevel::Default ? 16 : 256).run(out.data());
    }
    out.resize(static_cast<u32>(end - out.data()));
}

bool lzDecompress(Span<const u8> data, Span<u8> out) {
    // Copies run over by up to this many bytes where there is room, which saves the exact handling of ends.
    constexpr usize kSlack = 16;
    const u8* in = data.data();
    const u8* const inEnd = in + data.size();
    u8* const start = out.data();
    u8* to = start;
    u8* const end = start + out.size();
    while (in != inEnd) {
        const u32 token = *in++;
        u64 literals = token >> 4;
        if (literals == 15 && !readLength(in, inEnd, literals)) return false;
        const usize inRoom = static_cast<usize>(inEnd - in), room = static_cast<usize>(end - to);
        if (literals > inRoom || literals > room) return false;
        if (literals + kSlack <= inRoom && literals + kSlack <= room) {
            const u8* from = in;
            u8* const stop = to + literals;
            for (u8* p = to; p < stop; p += 16, from += 16) __builtin_memcpy(p, from, 16);
        } else if (literals) {
            copyMemory(to, in, static_cast<usize>(literals));
        }
        in += literals;
        to += literals;
        if (in == inEnd) return to == end;

        if (inEnd - in < 2) return false;
        const usize offset = static_cast<usize>(in[0] | (in[1] << 8));
        in += 2;
        u64 length = token & 15;
        if (length == 15 && !readLength(in, inEnd, length)) return false;
        length += kMinMatch;
        if (offset == 0 || offset > static_cast<usize>(to - start) || length > static_cast<usize>(end - to)) return false;
        u8* const stop = to + length;
        if (length + kSlack <= static_cast<usize>(end - to)) {
            usize distance = offset;
            if (offset < 8) {
                // The match repeats itself: after 8 bytes, a multiple of the offset is far enough back to copy 8 at a time.
                for (u32 i = 0; i < 8; ++i) to[i] = (to - offset)[i];
                to += 8;
                while (distance < 8) distance += offset;
            }
            for (; to < stop; to += 8) __builtin_memcpy(to, to - distance, 8);
            to = stop;
        } else {
            for (; to < stop; ++to) *to = *(to - offset);
        }
    }
    return false; // a block ends with literals
}

} // namespace nt
