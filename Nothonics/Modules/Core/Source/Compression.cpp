#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Compression.h>

namespace nt {
namespace {

constexpr u32 kLiteralCodes = 288, kDistanceCodes = 32, kLengthCodes = 19, kMaxCodeLength = 15;
constexpr u32 kEndOfBlock = 256;
constexpr u32 kMinMatch = 3, kMaxMatch = 258, kWindow = 32768;

constexpr u16 kLengthBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr u8 kLengthExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr u16 kDistanceBase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                   193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr u8 kDistanceExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
constexpr u8 kLengthOrder[kLengthCodes] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

void fixedLengths(u8 (&literals)[kLiteralCodes], u8 (&distances)[kDistanceCodes]) {
    for (u32 i = 0; i < kLiteralCodes; ++i) literals[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
    for (u8& l : distances) l = 5;
}

u32 reverseBits(u32 value, u32 count) {
    u32 result = 0;
    for (u32 i = 0; i < count; ++i) result |= ((value >> i) & 1u) << (count - 1 - i);
    return result;
}

// --- Decompression -----------------------------------------------------------------------------------

struct BitReader {
    const u8* cursor;
    const u8* end;
    u64 buffer = 0;
    u32 count = 0;

    // At least 48 bits, or everything that is left.
    void refill() {
        if (end - cursor >= 8) {
            u64 next;
            __builtin_memcpy(&next, cursor, 8);
            buffer |= next << count;
            const u32 bytes = (63 - count) >> 3;
            cursor += bytes;
            count += bytes * 8;
            buffer &= count < 64 ? (u64{1} << count) - 1 : ~u64{0};
        } else {
            while (count <= 56 && cursor < end) {
                buffer |= static_cast<u64>(*cursor++) << count;
                count += 8;
            }
        }
    }
    // Reading past the end gives false. `n` <= 16.
    bool bits(u32 n, u32& value) {
        if (count < n) refill();
        if (count < n) return false;
        value = static_cast<u32>(buffer) & ((1u << n) - 1);
        buffer >>= n;
        count -= n;
        return true;
    }
};

// Canonical Huffman decoder: codes up to kFastBits long by table, longer ones bit by bit.
class Decoder {
public:
    // False if the lengths describe more codes than fit.
    bool build(const u8* lengths, u32 count) {
        for (u16& entry : m_fast) entry = 0;
        for (u16& c : m_count) c = 0;
        for (u32 i = 0; i < count; ++i) ++m_count[lengths[i]];
        m_count[0] = 0;
        i32 left = 1;
        u32 code = 0;
        u32 nextCode[kMaxCodeLength + 1] = {};
        u32 offsets[kMaxCodeLength + 2] = {};
        for (u32 length = 1; length <= kMaxCodeLength; ++length) {
            left = left * 2 - m_count[length];
            if (left < 0) return false;
            nextCode[length] = code;
            code = (code + m_count[length]) << 1;
            offsets[length + 1] = offsets[length] + m_count[length];
        }
        for (u32 symbol = 0; symbol < count; ++symbol) {
            const u32 length = lengths[symbol];
            if (length == 0) continue;
            m_symbols[offsets[length]++] = static_cast<u16>(symbol);
            const u32 assigned = nextCode[length]++;
            if (length > kFastBits) continue;
            const u16 entry = static_cast<u16>((length << 9) | symbol);
            for (u32 i = reverseBits(assigned, length); i < (1u << kFastBits); i += 1u << length) m_fast[i] = entry;
        }
        return true;
    }

    // The next symbol, or -1. The caller has refilled the reader.
    i32 decode(BitReader& in) const {
        const u32 entry = m_fast[in.buffer & ((1u << kFastBits) - 1)];
        if (entry != 0) {
            const u32 length = entry >> 9;
            if (length > in.count) return -1;
            in.buffer >>= length;
            in.count -= length;
            return static_cast<i32>(entry & 511);
        }
        i32 code = 0, first = 0, index = 0;
        for (u32 length = 1; length <= kMaxCodeLength && length <= in.count; ++length) {
            code |= static_cast<i32>((in.buffer >> (length - 1)) & 1);
            const i32 count = m_count[length];
            if (code - count < first) {
                in.buffer >>= length;
                in.count -= length;
                return m_symbols[index + (code - first)];
            }
            index += count;
            first = (first + count) << 1;
            code <<= 1;
        }
        return -1;
    }

private:
    static constexpr u32 kFastBits = 10;
    u16 m_fast[1u << kFastBits]; // length << 9 | symbol; 0: longer code, or none
    u16 m_count[kMaxCodeLength + 1];
    u16 m_symbols[kLiteralCodes + kDistanceCodes];
};

struct Output {
    Array<u8>& bytes;
    u32 size = 0;
    u32 maxSize;

    bool ensure(u32 extra) {
        if (extra <= bytes.size() - size) return true;
        if (extra > maxSize - size) return false;
        const u64 wanted = max(static_cast<u64>(bytes.size()) * 2, static_cast<u64>(size) + extra + 1024);
        bytes.resize(static_cast<u32>(min(wanted, static_cast<u64>(maxSize))));
        return true;
    }
    static u64 max(u64 a, u64 b) { return a > b ? a : b; }
    static u64 min(u64 a, u64 b) { return a < b ? a : b; }
};

bool inflateCodes(BitReader& in, Output& out, const Decoder& literals, const Decoder& distances) {
    for (;;) {
        in.refill(); // enough for a whole literal or match: 15 + 5 + 15 + 13 bits
        const i32 symbol = literals.decode(in);
        if (symbol < 0) return false;
        if (symbol < 256) {
            if (!out.ensure(1)) return false;
            out.bytes[out.size++] = static_cast<u8>(symbol);
            continue;
        }
        if (symbol == static_cast<i32>(kEndOfBlock)) return true;
        const u32 lengthCode = static_cast<u32>(symbol) - 257;
        u32 extra = 0;
        if (lengthCode >= 29 || !in.bits(kLengthExtra[lengthCode], extra)) return false;
        const u32 length = kLengthBase[lengthCode] + extra;
        const i32 distanceCode = distances.decode(in);
        if (distanceCode < 0 || distanceCode >= 30 || !in.bits(kDistanceExtra[distanceCode], extra)) return false;
        const u32 distance = kDistanceBase[distanceCode] + extra;
        if (distance > out.size || !out.ensure(length)) return false;
        u8* to = out.bytes.data() + out.size;
        const u8* from = to - distance;
        if (distance >= length) {
            __builtin_memcpy(to, from, length);
        } else {
            for (u32 i = 0; i < length; ++i) to[i] = from[i]; // overlapping: repeats
        }
        out.size += length;
    }
}

bool readDynamicCodes(BitReader& in, Decoder& literals, Decoder& distances) {
    u32 literalCount = 0, distanceCount = 0, lengthCount = 0;
    if (!in.bits(5, literalCount) || !in.bits(5, distanceCount) || !in.bits(4, lengthCount)) return false;
    literalCount += 257;
    distanceCount += 1;
    lengthCount += 4;
    u8 codeLengths[kLengthCodes] = {};
    for (u32 i = 0; i < lengthCount; ++i) {
        u32 length = 0;
        if (!in.bits(3, length)) return false;
        codeLengths[kLengthOrder[i]] = static_cast<u8>(length);
    }
    Decoder lengthDecoder;
    if (!lengthDecoder.build(codeLengths, kLengthCodes)) return false;
    u8 lengths[kLiteralCodes + kDistanceCodes] = {};
    const u32 total = literalCount + distanceCount;
    if (total > kLiteralCodes + kDistanceCodes) return false;
    for (u32 n = 0; n < total;) {
        in.refill();
        const i32 symbol = lengthDecoder.decode(in);
        if (symbol < 0) return false;
        if (symbol < 16) {
            lengths[n++] = static_cast<u8>(symbol);
            continue;
        }
        if (symbol == 16 && n == 0) return false;
        const u8 value = symbol == 16 ? lengths[n - 1] : u8{0};
        u32 repeat = 0;
        if (!in.bits(symbol == 16 ? 2 : symbol == 17 ? 3 : 7, repeat)) return false;
        repeat += symbol == 18 ? 11 : 3;
        if (repeat > total - n) return false;
        while (repeat-- > 0) lengths[n++] = value;
    }
    return literals.build(lengths, literalCount) && distances.build(lengths + literalCount, distanceCount);
}

// Decompresses one deflate stream; `end` receives the first byte after it.
bool inflateStream(Span<const u8> data, Array<u8>& out, u32 maxSize, const u8*& end) {
    out.clear();
    BitReader in{data.data(), data.data() + data.size()};
    Output output{out, 0, maxSize};
    Decoder literals, distances;
    bool ok = true;
    for (u32 last = 0; ok && !last;) {
        u32 type = 0;
        ok = in.bits(1, last) && in.bits(2, type) && type != 3;
        if (!ok) break;
        if (type == 0) {
            const u32 skip = in.count & 7;
            u32 size = 0, check = 0;
            ok = in.bits(skip, check) && in.bits(16, size) && in.bits(16, check) && size == (~check & 0xFFFF);
            if (!ok) break;
            in.cursor -= in.count / 8; // hand back whole bytes
            in.buffer = 0;
            in.count = 0;
            ok = static_cast<usize>(in.end - in.cursor) >= size && output.ensure(size);
            if (!ok) break;
            if (size > 0) __builtin_memcpy(out.data() + output.size, in.cursor, size);
            output.size += size;
            in.cursor += size;
        } else {
            if (type == 1) {
                u8 literalLengths[kLiteralCodes], distanceLengths[kDistanceCodes];
                fixedLengths(literalLengths, distanceLengths);
                ok = literals.build(literalLengths, kLiteralCodes) && distances.build(distanceLengths, kDistanceCodes);
            } else {
                ok = readDynamicCodes(in, literals, distances);
            }
            ok = ok && inflateCodes(in, output, literals, distances);
        }
    }
    out.resize(ok ? output.size : 0);
    end = in.cursor - in.count / 8;
    return ok;
}

// --- Compression -------------------------------------------------------------------------------------

struct BitWriter {
    Array<u8>& out;
    u64 buffer = 0;
    u32 count = 0;

    void bits(u32 value, u32 n) {
        buffer |= static_cast<u64>(value) << count;
        count += n;
        while (count >= 8) {
            out.push(static_cast<u8>(buffer));
            buffer >>= 8;
            count -= 8;
        }
    }
    void alignToByte() {
        if (count > 0) bits(0, 8 - count);
    }
};

struct Code {
    u8 length[kLiteralCodes] = {};
    u16 bits[kLiteralCodes] = {}; // reversed, ready to write

    void assign(u32 count) {
        u32 perLength[kMaxCodeLength + 1] = {};
        for (u32 i = 0; i < count; ++i) ++perLength[length[i]];
        perLength[0] = 0;
        u32 next[kMaxCodeLength + 2] = {};
        for (u32 l = 1; l <= kMaxCodeLength; ++l) next[l + 1] = (next[l] + perLength[l]) << 1;
        for (u32 i = 0; i < count; ++i) {
            if (length[i]) bits[i] = static_cast<u16>(reverseBits(next[length[i]]++, length[i]));
        }
    }
};

// Huffman code lengths for `frequencies`, none longer than `limit`.
void buildLengths(u32* frequencies, u32 count, u32 limit, Code& code) {
    // A code needs two symbols to be complete.
    u32 used = 0;
    for (u32 i = 0; i < count; ++i) used += frequencies[i] > 0 ? 1 : 0;
    for (u32 i = 0; i < count && used < 2; ++i) {
        if (frequencies[i] > 0) continue;
        frequencies[i] = 1;
        ++used;
    }
    struct Leaf {
        u32 frequency;
        u16 symbol;
    };
    Leaf leaves[kLiteralCodes];
    u32 n = 0;
    for (u32 i = 0; i < count; ++i) {
        if (frequencies[i] == 0) continue;
        u32 at = n++;
        for (; at > 0 && leaves[at - 1].frequency > frequencies[i]; --at) leaves[at] = leaves[at - 1];
        leaves[at] = Leaf{frequencies[i], static_cast<u16>(i)};
    }
    // Two queues: sorted leaves, and merged nodes, which come out sorted too.
    u32 weight[kLiteralCodes * 2];
    u16 parent[kLiteralCodes * 2];
    for (u32 i = 0; i < n; ++i) weight[i] = leaves[i].frequency;
    u32 leaf = 0, node = n;
    for (u32 next = n; next < 2 * n - 1; ++next) {
        weight[next] = 0;
        for (u32 child = 0; child < 2; ++child) {
            const u32 smallest = leaf < n && (node >= next || weight[leaf] <= weight[node]) ? leaf++ : node++;
            weight[next] += weight[smallest];
            parent[smallest] = static_cast<u16>(next);
        }
    }
    u32 depth[kLiteralCodes * 2];
    depth[2 * n - 2] = 0;
    u32 perLength[kMaxCodeLength + 1] = {};
    for (u32 i = 2 * n - 2; i-- > 0;) {
        depth[i] = depth[parent[i]] + 1;
        if (i < n) ++perLength[depth[i] < limit ? depth[i] : limit];
    }
    // Shortening the longest codes used too much code space: lengthen others until it fits.
    u32 space = 0;
    for (u32 l = 1; l <= limit; ++l) space += perLength[l] << (limit - l);
    while (space > (1u << limit)) {
        --perLength[limit];
        for (u32 l = limit - 1; l > 0; --l) {
            if (perLength[l] == 0) continue;
            --perLength[l];
            perLength[l + 1] += 2;
            break;
        }
        --space;
    }
    for (u32 i = 0; i < count; ++i) code.length[i] = 0;
    u32 next = n;
    for (u32 l = 1; l <= limit; ++l) {
        for (u32 i = 0; i < perLength[l]; ++i) code.length[leaves[--next].symbol] = static_cast<u8>(l);
    }
    code.assign(count);
}

u32 lengthCodeOf(u32 length) {
    u32 code = 28;
    while (kLengthBase[code] > length) --code;
    return code;
}
u32 distanceCodeOf(u32 distance) {
    if (distance <= 4) return distance - 1;
    const u32 high = 31 - static_cast<u32>(__builtin_clz(distance - 1));
    return high * 2 + (((distance - 1) >> (high - 1)) & 1);
}

class Compressor {
public:
    Compressor(Span<const u8> data, Array<u8>& out, CompressionLevel level) : m_data(data.data()), m_size(static_cast<u32>(data.size())), m_out{out} {
        m_chain = level == CompressionLevel::Fast ? 6 : level == CompressionLevel::Default ? 48 : 1024;
        m_lazy = level != CompressionLevel::Fast;
        for (u32 i = 0; i < 256; ++i) m_lengthCode[i] = static_cast<u8>(lengthCodeOf(i + kMinMatch));
        m_head.resize(kHashSize);
        m_previous.resize(kWindow);
        for (u32& h : m_head) h = kNone;
        m_tokens.reserve(kBlockTokens);
    }

    void run() {
        u32 position = 0, blockStart = 0;
        u32 length = 0, distance = 0; // the match found at `position`, when looked up already
        bool known = false;
        while (position < m_size) {
            if (!known) length = match(position, distance);
            known = false;
            insert(position);
            if (length >= kMinMatch && m_lazy && length < 64 && position + 1 < m_size) {
                u32 nextDistance = 0;
                const u32 nextLength = match(position + 1, nextDistance);
                if (nextLength > length) { // a literal now, for the longer match after it
                    literal(position++);
                    length = nextLength;
                    distance = nextDistance;
                    known = true;
                    if (m_tokens.size() == kBlockTokens) blockStart = flush(blockStart, position, false);
                    continue;
                }
            }
            if (length >= kMinMatch) {
                m_tokens.push((length << 16) | distance);
                ++m_literalUse[257 + m_lengthCode[length - kMinMatch]];
                ++m_distanceUse[distanceCodeOf(distance)];
                for (u32 i = 1; i < length; ++i) insert(position + i);
                position += length;
            } else {
                literal(position++);
            }
            if (m_tokens.size() == kBlockTokens) blockStart = flush(blockStart, position, false);
        }
        flush(blockStart, m_size, true);
        m_out.alignToByte();
    }

private:
    static constexpr u32 kHashSize = 1u << 15, kNone = 0xFFFFFFFFu, kBlockTokens = 1u << 15;

    u32 hashAt(u32 position) const {
        const u8* p = m_data + position;
        return ((static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) | (static_cast<u32>(p[2]) << 16)) * 0x9E3779B1u) >> 17;
    }
    void insert(u32 position) {
        if (m_size - position < kMinMatch) return;
        u32& head = m_head[hashAt(position)];
        m_previous[position % kWindow] = head;
        head = position;
    }
    // Length of the longest earlier match for the data at `position` (0: none).
    u32 match(u32 position, u32& distance) const {
        const u32 longest = m_size - position < kMaxMatch ? m_size - position : kMaxMatch;
        if (longest < kMinMatch) return 0;
        const u8* data = m_data + position;
        u32 best = kMinMatch - 1;
        u32 candidate = m_head[hashAt(position)];
        for (u32 i = 0; i < m_chain && candidate != kNone && position - candidate <= kWindow; ++i) {
            const u8* earlier = m_data + candidate;
            if (earlier[best] == data[best] && earlier[0] == data[0]) {
                u32 length = 0;
                while (length < longest && earlier[length] == data[length]) ++length;
                if (length > best) {
                    best = length;
                    distance = position - candidate;
                    if (length == longest) break;
                }
            }
            const u32 older = m_previous[candidate % kWindow];
            if (older == kNone || older >= candidate) break; // the slot belongs to a newer position now
            candidate = older;
        }
        // Three bytes far away cost more than three literals.
        return best >= kMinMatch && !(best == kMinMatch && distance > 4096) ? best : 0;
    }
    void literal(u32 position) {
        m_tokens.push(m_data[position]);
        ++m_literalUse[m_data[position]];
    }

    void writeStored(u32 start, u32 end, bool last) {
        do {
            const u32 size = end - start < 65535 ? end - start : 65535;
            m_out.bits(last && start + size == end ? 1 : 0, 3);
            m_out.alignToByte();
            m_out.bits(size, 16);
            m_out.bits(~size & 0xFFFF, 16);
            for (u32 i = 0; i < size; ++i) m_out.out.push(m_data[start + i]);
            start += size;
        } while (start < end);
    }

    // Writes the collected tokens, which stand for the data from `start` to `end`, in the smallest form.
    u32 flush(u32 start, u32 end, bool last) {
        ++m_literalUse[kEndOfBlock];
        u64 extraBits = 0;
        for (u32 i = 0; i < 29; ++i) extraBits += static_cast<u64>(m_literalUse[257 + i]) * kLengthExtra[i];
        for (u32 i = 0; i < 30; ++i) extraBits += static_cast<u64>(m_distanceUse[i]) * kDistanceExtra[i];

        Code literals, distances;
        u8 fixedLiteral[kLiteralCodes], fixedDistance[kDistanceCodes];
        fixedLengths(fixedLiteral, fixedDistance);
        u64 fixedBits = 3 + extraBits;
        for (u32 i = 0; i < kLiteralCodes; ++i) fixedBits += static_cast<u64>(m_literalUse[i]) * fixedLiteral[i];
        for (u32 i = 0; i < 30; ++i) fixedBits += static_cast<u64>(m_distanceUse[i]) * 5;

        buildLengths(m_literalUse, 286, kMaxCodeLength, literals);
        buildLengths(m_distanceUse, 30, kMaxCodeLength, distances);
        u32 literalCount = 286, distanceCount = 30;
        while (literalCount > 257 && literals.length[literalCount - 1] == 0) --literalCount;
        while (distanceCount > 1 && distances.length[distanceCount - 1] == 0) --distanceCount;
        // The code lengths, run-length encoded: symbol | extra value << 8.
        u8 lengths[kLiteralCodes + kDistanceCodes];
        const u32 total = literalCount + distanceCount;
        for (u32 i = 0; i < literalCount; ++i) lengths[i] = literals.length[i];
        for (u32 i = 0; i < distanceCount; ++i) lengths[literalCount + i] = distances.length[i];
        u16 runs[kLiteralCodes + kDistanceCodes];
        u32 runCount = 0;
        u32 lengthUse[kLengthCodes] = {};
        auto emit = [&](u32 symbol, u32 extra) {
            runs[runCount++] = static_cast<u16>(symbol | (extra << 8));
            ++lengthUse[symbol];
        };
        for (u32 i = 0; i < total;) {
            u32 run = 1;
            while (i + run < total && lengths[i + run] == lengths[i]) ++run;
            i += run;
            const u32 value = lengths[i - 1];
            if (value == 0) {
                while (run >= 11) {
                    const u32 n = run < 138 ? run : 138;
                    emit(18, n - 11);
                    run -= n;
                }
                if (run >= 3) {
                    emit(17, run - 3);
                    run = 0;
                }
            } else {
                emit(value, 0);
                --run;
                while (run >= 3) {
                    const u32 n = run < 6 ? run : 6;
                    emit(16, n - 3);
                    run -= n;
                }
            }
            while (run-- > 0) emit(value, 0);
        }
        Code lengthCode;
        buildLengths(lengthUse, kLengthCodes, 7, lengthCode);
        u32 lengthCount = kLengthCodes;
        while (lengthCount > 4 && lengthCode.length[kLengthOrder[lengthCount - 1]] == 0) --lengthCount;
        u64 dynamicBits = 3 + 14 + lengthCount * 3 + extraBits;
        for (u32 i = 0; i < runCount; ++i) {
            const u32 symbol = runs[i] & 0xFF;
            dynamicBits += lengthCode.length[symbol] + (symbol == 16 ? 2u : symbol == 17 ? 3u : symbol == 18 ? 7u : 0u);
        }
        for (u32 i = 0; i < 286; ++i) dynamicBits += static_cast<u64>(m_literalUse[i]) * literals.length[i];
        for (u32 i = 0; i < 30; ++i) dynamicBits += static_cast<u64>(m_distanceUse[i]) * distances.length[i];

        const u64 storedBits = (static_cast<u64>(end - start) + ((end - start) / 65535 + 1) * 5) * 8;
        if (storedBits <= fixedBits && storedBits <= dynamicBits) {
            writeStored(start, end, last);
        } else {
            const bool dynamic = dynamicBits < fixedBits;
            m_out.bits(last ? 1 : 0, 1);
            m_out.bits(dynamic ? 2 : 1, 2);
            if (dynamic) {
                m_out.bits(literalCount - 257, 5);
                m_out.bits(distanceCount - 1, 5);
                m_out.bits(lengthCount - 4, 4);
                for (u32 i = 0; i < lengthCount; ++i) m_out.bits(lengthCode.length[kLengthOrder[i]], 3);
                for (u32 i = 0; i < runCount; ++i) {
                    const u32 symbol = runs[i] & 0xFF, extra = runs[i] >> 8;
                    m_out.bits(lengthCode.bits[symbol], lengthCode.length[symbol]);
                    if (symbol >= 16) m_out.bits(extra, symbol == 16 ? 2 : symbol == 17 ? 3 : 7);
                }
            } else {
                for (u32 i = 0; i < kLiteralCodes; ++i) literals.length[i] = fixedLiteral[i];
                for (u32 i = 0; i < kDistanceCodes; ++i) distances.length[i] = fixedDistance[i];
                literals.assign(kLiteralCodes);
                distances.assign(kDistanceCodes);
            }
            for (const u32 token : m_tokens) {
                const u32 length = token >> 16;
                if (length == 0) {
                    m_out.bits(literals.bits[token], literals.length[token]);
                    continue;
                }
                const u32 distance = token & 0xFFFF;
                const u32 lc = m_lengthCode[length - kMinMatch], dc = distanceCodeOf(distance);
                m_out.bits(literals.bits[257 + lc], literals.length[257 + lc]);
                m_out.bits(length - kLengthBase[lc], kLengthExtra[lc]);
                m_out.bits(distances.bits[dc], distances.length[dc]);
                m_out.bits(distance - kDistanceBase[dc], kDistanceExtra[dc]);
            }
            m_out.bits(literals.bits[kEndOfBlock], literals.length[kEndOfBlock]);
        }
        m_tokens.clear();
        for (u32& f : m_literalUse) f = 0;
        for (u32& f : m_distanceUse) f = 0;
        return end;
    }

    const u8* m_data;
    u32 m_size;
    BitWriter m_out;
    u32 m_chain;
    bool m_lazy;
    u8 m_lengthCode[256];
    Array<u32> m_head, m_previous; // hash chains of earlier positions
    Array<u32> m_tokens;           // literal, or length << 16 | distance
    u32 m_literalUse[kLiteralCodes] = {};
    u32 m_distanceUse[kDistanceCodes] = {};
};

void appendDeflate(Span<const u8> data, Array<u8>& out, CompressionLevel level) {
    NT_ASSERT(data.size() < 0xFFFFFFFFu, "deflate: at most 4 GiB at once");
    if (level != CompressionLevel::Store) {
        Compressor(data, out, level).run();
        return;
    }
    u32 position = 0;
    const u32 total = static_cast<u32>(data.size());
    out.reserve(out.size() + total + (total / 65535 + 1) * 5 + 4);
    do {
        const u32 size = total - position < 65535 ? total - position : 65535;
        out.pushAll(static_cast<u8>(position + size == total ? 1 : 0), static_cast<u8>(size), static_cast<u8>(size >> 8), static_cast<u8>(~size),
                    static_cast<u8>(~size >> 8));
        const u32 at = out.size();
        out.resize(at + size);
        if (size > 0) __builtin_memcpy(out.data() + at, data.data() + position, size);
        position += size;
    } while (position < total);
}

} // namespace

void deflate(Span<const u8> data, Array<u8>& out, CompressionLevel level) {
    out.clear();
    appendDeflate(data, out, level);
}

void deflateZlib(Span<const u8> data, Array<u8>& out, CompressionLevel level) {
    out.clear();
    out.push(0x78);
    out.push(level == CompressionLevel::Best ? 0xDA : level == CompressionLevel::Default ? 0x9C : 0x01);
    appendDeflate(data, out, level);
    const u32 checksum = adler32(data);
    out.pushAll(static_cast<u8>(checksum >> 24), static_cast<u8>(checksum >> 16), static_cast<u8>(checksum >> 8), static_cast<u8>(checksum));
}

bool inflate(Span<const u8> data, Array<u8>& out, u32 maxSize) {
    const u8* end = nullptr;
    return inflateStream(data, out, maxSize, end);
}

bool inflateZlib(Span<const u8> data, Array<u8>& out, u32 maxSize) {
    out.clear();
    if (data.size() < 6 || (data[0] & 0x0F) != 8 || ((data[0] << 8) | data[1]) % 31 != 0 || (data[1] & 0x20)) return false;
    const u8* end = nullptr;
    if (!inflateStream({data.data() + 2, data.size() - 2}, out, maxSize, end)) return false;
    if (data.data() + data.size() - end < 4) return false;
    const u32 expected = (static_cast<u32>(end[0]) << 24) | (static_cast<u32>(end[1]) << 16) | (static_cast<u32>(end[2]) << 8) | end[3];
    return adler32(out.span()) == expected;
}

u32 adler32(Span<const u8> data, u32 previous) {
    u32 a = previous & 0xFFFF, b = previous >> 16;
    for (usize i = 0; i < data.size();) {
        const usize end = data.size() - i < 5552 ? data.size() : i + 5552; // the sums cannot overflow before this
        for (; i < end; ++i) {
            a += data[i];
            b += a;
        }
        a %= 65521;
        b %= 65521;
    }
    return (b << 16) | a;
}

} // namespace nt
