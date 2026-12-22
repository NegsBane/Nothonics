#include <Nothonics/Asset/Image.h>
#include <Nothonics/Math/Scalar.h>

// JPEG (ITU T.81): baseline, extended and progressive Huffman coding with 8 bits per sample. All
// coefficients are decoded first, then transformed, which serves every mode alike.

namespace nt::asset {
namespace {

constexpr u8 kZigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                            41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                            30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

u32 readBe16(const u8* p) { return (static_cast<u32>(p[0]) << 8) | p[1]; }

struct HuffmanTable {
    static constexpr u32 kFastBits = 9;
    u16 fast[1 << kFastBits] = {}; // length << 8 | symbol; 0: a longer code
    u32 limit[18] = {};            // first code beyond those of each length, aligned to 16 bits
    i32 offset[17] = {};           // from a code to its symbol's index
    u8 symbols[256] = {};
    bool valid = false;

    bool build(const u8* counts, const u8* values, u32 total) {
        __builtin_memset(fast, 0, sizeof(fast));
        __builtin_memcpy(symbols, values, total);
        u32 code = 0, index = 0;
        for (u32 length = 1; length <= 16; ++length) {
            offset[length] = static_cast<i32>(index) - static_cast<i32>(code);
            for (u32 i = 0; i < counts[length - 1]; ++i, ++code, ++index) {
                if (code >= (1u << length)) return false;
                if (length > kFastBits) continue;
                const u32 first = code << (kFastBits - length);
                for (u32 k = 0; k < (1u << (kFastBits - length)); ++k) fast[first + k] = static_cast<u16>((length << 8) | symbols[index]);
            }
            limit[length] = code << (16 - length);
            code <<= 1;
        }
        limit[17] = 0xFFFFFFFF;
        valid = true;
        return true;
    }
};

// Bits of one entropy-coded segment. Reading past its end gives zeros and sets overrun().
class BitReader {
public:
    BitReader(const u8* data, const u8* end) : m_data(data), m_end(end) {}

    u32 peek16() {
        if (m_count < 16) fill();
        return static_cast<u32>(m_bits >> 48);
    }
    void skip(u32 count) {
        m_bits <<= count;
        m_count -= count;
    }
    u32 bits(u32 count) { // up to 16
        if (count == 0) return 0;
        const u32 value = peek16() >> (16 - count);
        skip(count);
        return value;
    }
    bool bit() { return bits(1) != 0; }
    // A value of `size` bits in JPEG's signed form: the lower half of the range is negative.
    i32 signedBits(u32 size) {
        if (size == 0) return 0;
        const i32 value = static_cast<i32>(bits(size));
        return value < (1 << (size - 1)) ? value - (1 << size) + 1 : value;
    }
    u32 decode(const HuffmanTable& table) {
        const u32 code = peek16();
        if (const u16 entry = table.fast[code >> (16 - HuffmanTable::kFastBits)]) {
            skip(entry >> 8);
            return entry & 0xFF;
        }
        u32 length = HuffmanTable::kFastBits + 1;
        while (length <= 16 && code >= table.limit[length]) ++length;
        if (length > 16) { // no such code
            m_damaged = true;
            return 0;
        }
        skip(length);
        return table.symbols[(static_cast<i32>(code >> (16 - length)) + table.offset[length]) & 0xFF];
    }
    bool damaged() const { return m_damaged || m_count < m_padding; }

    // Discards the rest of the segment and continues after the restart marker that must follow.
    bool restart() {
        while (m_data + 1 < m_end && !(m_data[0] == 0xFF && m_data[1] != 0 && m_data[1] != 0xFF)) ++m_data;
        if (m_data + 1 >= m_end || m_data[1] < 0xD0 || m_data[1] > 0xD7) return false;
        m_data += 2;
        m_bits = 0;
        m_count = m_padding = 0;
        return true;
    }
    const u8* position() const { return m_data; }

private:
    void fill() {
        while (m_count <= 48) {
            u64 byte = 0;
            if (m_data < m_end && *m_data != 0xFF) {
                byte = *m_data++;
            } else if (m_data + 1 < m_end && m_data[1] == 0) {
                byte = 0xFF; // a stuffed zero follows every 0xFF of data
                m_data += 2;
            } else {
                m_padding += 8; // a marker, or the end
            }
            m_bits |= byte << (56 - m_count);
            m_count += 8;
        }
    }

    const u8* m_data;
    const u8* m_end;
    u64 m_bits = 0; // the next bit on top
    u32 m_count = 0;
    u32 m_padding = 0; // bits in m_bits (at its end) that the file did not have
    bool m_damaged = false;
};

struct Component {
    u32 id = 0, h = 1, v = 1, quantization = 0;
    u32 width = 0, height = 0;             // in samples
    u32 blocksWide = 0, blocksHigh = 0;    // that hold samples
    u32 paddedWide = 0, paddedHigh = 0;    // whole MCUs
    u16 table[64] = {};                    // dequantization, taken at the component's first scan
    bool seen = false;
    Array<i16> coefficients;
    Array<u8> samples; // paddedWide * 8 per row
    // The current scan
    const HuffmanTable* dc = nullptr;
    const HuffmanTable* ac = nullptr;
    i32 prediction = 0;

    i16* block(u32 x, u32 y) { return coefficients.data() + (static_cast<usize>(y) * paddedWide + x) * 64; }
};

struct Scan {
    u32 first = 0, last = 63, high = 0, low = 0; // spectral selection, successive approximation
    u32 endOfBandRun = 0;
};

// --- Blocks -------------------------------------------------------------------------------------------

void decodeSequential(BitReader& in, Component& c, i16* block) {
    c.prediction = static_cast<i16>(c.prediction + in.signedBits(in.decode(*c.dc) & 15));
    block[0] = static_cast<i16>(c.prediction);
    for (u32 k = 1; k < 64; ++k) {
        const u32 symbol = in.decode(*c.ac), size = symbol & 15;
        k += symbol >> 4;
        if (size == 0) {
            if (symbol != 0xF0) return; // end of block
        } else if (k < 64) {
            block[kZigzag[k]] = static_cast<i16>(in.signedBits(size));
        }
    }
}

void decodeDc(BitReader& in, Component& c, const Scan& scan, i16* block) {
    if (scan.high == 0) {
        c.prediction = static_cast<i16>(c.prediction + in.signedBits(in.decode(*c.dc) & 15));
        block[0] = static_cast<i16>(static_cast<u32>(c.prediction) << scan.low);
    } else if (in.bit()) {
        block[0] = static_cast<i16>(block[0] | (1 << scan.low));
    }
}

void decodeAcFirst(BitReader& in, Component& c, Scan& scan, i16* block) {
    if (scan.endOfBandRun > 0) {
        --scan.endOfBandRun;
        return;
    }
    for (u32 k = scan.first; k <= scan.last; ++k) {
        const u32 symbol = in.decode(*c.ac), run = symbol >> 4, size = symbol & 15;
        if (size == 0) {
            if (run < 15) {
                scan.endOfBandRun = (1u << run) + in.bits(run) - 1;
                return;
            }
            k += 15;
            continue;
        }
        k += run;
        if (k > scan.last) return;
        block[kZigzag[k]] = static_cast<i16>(static_cast<u32>(in.signedBits(size)) << scan.low);
    }
}

void decodeAcRefine(BitReader& in, Component& c, Scan& scan, i16* block) {
    const i32 one = 1 << scan.low;
    auto refine = [&](i16& value) {
        if (in.bit() && (value & one) == 0) value = static_cast<i16>(value > 0 ? value + one : value - one);
    };
    u32 k = scan.first;
    if (scan.endOfBandRun == 0) {
        for (; k <= scan.last; ++k) {
            const u32 symbol = in.decode(*c.ac), size = symbol & 15;
            u32 run = symbol >> 4;
            i32 value = 0;
            if (size != 0) {
                value = in.bit() ? one : -one;
            } else if (run < 15) {
                scan.endOfBandRun = (1u << run) + in.bits(run);
                break;
            }
            // Refines the coefficients passed on the way to the next one that was zero.
            for (; k <= scan.last; ++k) {
                i16& coefficient = block[kZigzag[k]];
                if (coefficient != 0) {
                    refine(coefficient);
                } else if (run-- == 0) {
                    coefficient = static_cast<i16>(value);
                    break;
                }
            }
        }
    }
    if (scan.endOfBandRun > 0) {
        for (; k <= scan.last; ++k) {
            i16& coefficient = block[kZigzag[k]];
            if (coefficient != 0) refine(coefficient);
        }
        --scan.endOfBandRun;
    }
}

// --- Inverse cosine transform (Loeffler, Ligtenberg and Moschytz; integers, so exact everywhere) ------------

struct Butterfly {
    i32 even[4], odd[4];
};

NT_FORCEINLINE Butterfly transform(i32 s0, i32 s1, i32 s2, i32 s3, i32 s4, i32 s5, i32 s6, i32 s7) {
    constexpr i32 kBits = 12;
    auto fixed = [](f64 v) { return static_cast<i32>(v * (1 << kBits) + 0.5); };
    const i32 z1 = (s2 + s6) * fixed(0.5411961);
    const i32 e2 = z1 - s6 * fixed(1.847759065), e3 = z1 + s2 * fixed(0.765366865);
    const i32 e0 = (s0 + s4) * (1 << kBits), e1 = (s0 - s4) * (1 << kBits);
    Butterfly b;
    b.even[0] = e0 + e3;
    b.even[3] = e0 - e3;
    b.even[1] = e1 + e2;
    b.even[2] = e1 - e2;
    const i32 p3 = s7 + s3, p4 = s5 + s1, p1 = s7 + s1, p2 = s5 + s3;
    const i32 p5 = (p3 + p4) * fixed(1.175875602);
    const i32 q1 = p5 - p1 * fixed(0.899976223), q2 = p5 - p2 * fixed(2.562915447);
    const i32 q3 = -p3 * fixed(1.961570560), q4 = -p4 * fixed(0.390180644);
    b.odd[3] = s1 * fixed(1.501321110) + q1 + q4;
    b.odd[2] = s3 * fixed(3.072711026) + q2 + q3;
    b.odd[1] = s5 * fixed(2.053119869) + q2 + q4;
    b.odd[0] = s7 * fixed(0.298631336) + q1 + q3;
    return b;
}

void inverseTransform(const i16* coefficients, const u16* table, u8* out, u32 stride) {
    // 16 bits bound every input, so the 32-bit sums below cannot overflow on damaged files.
    auto dequantize = [&](u32 i) { return clamp(static_cast<i32>(coefficients[i]) * table[i], -16384, 16383); };
    i32 work[64];
    bool flat = true;
    for (u32 i = 1; i < 64 && flat; ++i) flat = coefficients[i] == 0;
    if (flat) {
        const u8 value = static_cast<u8>(clamp((dequantize(0) + 4 + 1024) >> 3, 0, 255));
        for (u32 y = 0; y < 8; ++y) __builtin_memset(out + y * stride, value, 8);
        return;
    }
    for (u32 x = 0; x < 8; ++x) {
        i32 s[8];
        for (u32 y = 0; y < 8; ++y) s[y] = dequantize(y * 8 + x);
        const Butterfly b = transform(s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]);
        for (u32 y = 0; y < 4; ++y) { // two more bits of precision than the input
            work[y * 8 + x] = (b.even[y] + b.odd[3 - y] + 512) >> 10;
            work[(7 - y) * 8 + x] = (b.even[y] - b.odd[3 - y] + 512) >> 10;
        }
    }
    for (u32 y = 0; y < 8; ++y) {
        i32* w = work + y * 8;
        for (u32 x = 0; x < 8; ++x) w[x] = clamp(w[x], -32768, 32767);
        const Butterfly b = transform(w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
        constexpr i32 kRound = 65536 + (128 << 17);
        for (u32 x = 0; x < 4; ++x) {
            out[y * stride + x] = static_cast<u8>(clamp((b.even[x] + b.odd[3 - x] + kRound) >> 17, 0, 255));
            out[y * stride + 7 - x] = static_cast<u8>(clamp((b.even[x] - b.odd[3 - x] + kRound) >> 17, 0, 255));
        }
    }
}

// --- The file ----------------------------------------------------------------------------------------------

class Decoder {
public:
    Decoder(Span<const u8> data, Image& out, String* error) : m_data(data.data()), m_end(data.data() + data.size()), m_out(out), m_error(error) {}

    bool run() {
        if (m_end - m_data < 4 || m_data[0] != 0xFF || m_data[1] != 0xD8) return fail("jpeg: bad signature");
        const u8* p = m_data + 2;
        for (;;) {
            // Markers may be padded with 0xFF; bytes before one (after a scan) are skipped.
            while (p < m_end && *p != 0xFF) ++p;
            while (p < m_end && *p == 0xFF) ++p;
            if (p >= m_end) break;
            const u8 marker = *p++;
            if (marker == 0xD9) break;
            if (marker == 0 || marker == 1 || (marker >= 0xD0 && marker <= 0xD8)) continue;
            if (m_end - p < 2) return fail("jpeg: truncated");
            const u32 size = readBe16(p);
            if (size < 2 || size > static_cast<usize>(m_end - p)) return fail("jpeg: truncated");
            const Span<const u8> body(p + 2, size - 2);
            p += size;
            bool ok = true;
            switch (marker) {
            case 0xC0:
            case 0xC1:
            case 0xC2: ok = readFrame(body, marker == 0xC2); break;
            case 0xC4: ok = readHuffman(body); break;
            case 0xDB: ok = readQuantization(body); break;
            case 0xDD:
                if (body.size() != 2) return fail("jpeg: bad restart interval");
                m_restartInterval = readBe16(body.data());
                break;
            case 0xEE:
                if (body.size() >= 12 && __builtin_memcmp(body.data(), "Adobe", 5) == 0) m_adobe = body[11];
                break;
            case 0xDA: ok = readScan(body, p); break;
            default:
                if (marker >= 0xC3 && marker <= 0xCF) return fail("jpeg: lossless, hierarchical and arithmetic coding are not supported");
                break;
            }
            if (!ok) return false;
        }
        if (m_componentCount == 0) return fail("jpeg: no image");
        for (u32 i = 0; i < m_componentCount; ++i) {
            if (!m_components[i].seen) return fail("jpeg: truncated");
        }
        finish();
        return true;
    }

private:
    bool fail(const char* message) {
        if (m_error) *m_error = String(message);
        return false;
    }

    bool readFrame(Span<const u8> body, bool progressive) {
        if (m_componentCount != 0) return fail("jpeg: more than one image");
        if (body.size() < 6) return fail("jpeg: bad header");
        if (body[0] != 8) return fail("jpeg: only 8 bits per sample are supported");
        m_progressive = progressive;
        m_height = readBe16(body.data() + 1);
        m_width = readBe16(body.data() + 3);
        const u32 count = body[5];
        if (m_width == 0 || m_height == 0) return fail("jpeg: empty image");
        if (static_cast<u64>(m_width) * m_height > kMaxImagePixels) return fail("jpeg: image too large");
        if ((count != 1 && count != 3 && count != 4) || body.size() != 6 + count * 3) return fail("jpeg: bad header");
        for (u32 i = 0; i < count; ++i) {
            Component& c = m_components[i];
            c.id = body[6 + i * 3];
            c.h = body[7 + i * 3] >> 4;
            c.v = body[7 + i * 3] & 15;
            c.quantization = body[8 + i * 3];
            if (c.h < 1 || c.h > 4 || c.v < 1 || c.v > 4 || c.quantization > 3) return fail("jpeg: bad header");
            m_maxH = max(m_maxH, c.h);
            m_maxV = max(m_maxV, c.v);
        }
        m_mcusWide = (m_width + m_maxH * 8 - 1) / (m_maxH * 8);
        m_mcusHigh = (m_height + m_maxV * 8 - 1) / (m_maxV * 8);
        u64 blocks = 0;
        for (u32 i = 0; i < count; ++i) blocks += static_cast<u64>(m_mcusWide) * m_mcusHigh * m_components[i].h * m_components[i].v;
        // Every block takes at least one bit: don't allocate gigabytes for a few bytes of file.
        if (blocks > static_cast<u64>(m_end - m_data) * 8) return fail("jpeg: truncated");
        if (blocks * 64 > (1ull << 31)) return fail("jpeg: image too large");
        for (u32 i = 0; i < count; ++i) {
            Component& c = m_components[i];
            c.width = (m_width * c.h + m_maxH - 1) / m_maxH;
            c.height = (m_height * c.v + m_maxV - 1) / m_maxV;
            c.blocksWide = (c.width + 7) / 8;
            c.blocksHigh = (c.height + 7) / 8;
            c.paddedWide = m_mcusWide * c.h;
            c.paddedHigh = m_mcusHigh * c.v;
            c.coefficients.resize(c.paddedWide * c.paddedHigh * 64);
            __builtin_memset(c.coefficients.data(), 0, static_cast<usize>(c.coefficients.size()) * sizeof(i16));
        }
        m_componentCount = count;
        return true;
    }

    bool readQuantization(Span<const u8> body) {
        for (usize p = 0; p < body.size();) {
            const u32 wide = body[p] >> 4, id = body[p] & 15;
            ++p;
            if (wide > 1 || id > 3 || body.size() - p < 64u * (wide + 1)) return fail("jpeg: bad quantization table");
            for (u32 i = 0; i < 64; ++i, p += wide + 1) m_quantization[id][kZigzag[i]] = static_cast<u16>(wide ? readBe16(body.data() + p) : body[p]);
            m_quantized[id] = true;
        }
        return true;
    }

    bool readHuffman(Span<const u8> body) {
        for (usize p = 0; p < body.size();) {
            const u32 kind = body[p] >> 4, id = body[p] & 15;
            if (kind > 1 || id > 3 || body.size() - p < 17) return fail("jpeg: bad Huffman table");
            u32 total = 0;
            for (u32 i = 0; i < 16; ++i) total += body[p + 1 + i];
            if (total > 256 || body.size() - p - 17 < total) return fail("jpeg: bad Huffman table");
            if (!m_huffman[kind][id].build(body.data() + p + 1, body.data() + p + 17, total)) return fail("jpeg: bad Huffman table");
            p += 17 + total;
        }
        return true;
    }

    bool readScan(Span<const u8> body, const u8*& position) {
        if (m_componentCount == 0) return fail("jpeg: a scan without a header");
        const u32 count = body.empty() ? 0 : body[0];
        if (count < 1 || count > 4 || body.size() != 4 + count * 2) return fail("jpeg: bad scan");
        Scan scan;
        scan.first = body[1 + count * 2];
        scan.last = body[2 + count * 2];
        scan.high = body[3 + count * 2] >> 4;
        scan.low = body[3 + count * 2] & 15;
        if (m_progressive) {
            const bool dc = scan.first == 0;
            if (scan.last > 63 || scan.first > scan.last || (dc && scan.last != 0) || (!dc && count != 1) || scan.low > 13 || scan.high > 13) {
                return fail("jpeg: bad scan");
            }
        } else {
            scan = Scan{};
        }
        Component* list[4];
        u32 blocksPerMcu = 0;
        for (u32 i = 0; i < count; ++i) {
            Component* c = nullptr;
            for (u32 k = 0; k < m_componentCount; ++k) {
                if (m_components[k].id == body[1 + i * 2]) c = &m_components[k];
            }
            for (u32 k = 0; k < i; ++k) {
                if (list[k] == c) c = nullptr;
            }
            const u32 dc = body[2 + i * 2] >> 4, ac = body[2 + i * 2] & 15;
            if (!c || dc > 3 || ac > 3) return fail("jpeg: bad scan");
            c->dc = &m_huffman[0][dc];
            c->ac = &m_huffman[1][ac];
            const bool needsDc = scan.first == 0 && scan.high == 0, needsAc = scan.last > 0;
            if ((needsDc && !c->dc->valid) || (needsAc && !c->ac->valid)) return fail("jpeg: a Huffman table is missing");
            if (!c->seen) {
                if (!m_quantized[c->quantization]) return fail("jpeg: a quantization table is missing");
                __builtin_memcpy(c->table, m_quantization[c->quantization], sizeof(c->table));
                c->seen = true;
            }
            c->prediction = 0;
            blocksPerMcu += c->h * c->v;
            list[i] = c;
        }
        if (count > 1 && blocksPerMcu > 10) return fail("jpeg: bad scan");

        BitReader in(position, m_end);
        // A scan of one component covers just its blocks; several are interleaved in whole MCUs.
        const u32 unitsWide = count == 1 ? list[0]->blocksWide : m_mcusWide;
        const u32 unitsHigh = count == 1 ? list[0]->blocksHigh : m_mcusHigh;
        const u32 units = unitsWide * unitsHigh;
        u32 x = 0, y = 0;
        for (u32 unit = 0; unit < units; ++unit) {
            if (m_restartInterval != 0 && unit != 0 && unit % m_restartInterval == 0) {
                if (!in.restart()) return fail("jpeg: a restart marker is missing");
                for (u32 i = 0; i < count; ++i) list[i]->prediction = 0;
                scan.endOfBandRun = 0;
            }
            if (count == 1) {
                decodeBlock(in, *list[0], scan, list[0]->block(x, y));
            } else {
                for (u32 i = 0; i < count; ++i) {
                    Component& c = *list[i];
                    for (u32 v = 0; v < c.v; ++v) {
                        for (u32 h = 0; h < c.h; ++h) decodeBlock(in, c, scan, c.block(x * c.h + h, y * c.v + v));
                    }
                }
            }
            if (in.damaged()) return fail("jpeg: damaged or truncated data");
            if (++x == unitsWide) {
                x = 0;
                ++y;
            }
        }
        position = in.position();
        return true;
    }

    void decodeBlock(BitReader& in, Component& c, Scan& scan, i16* block) const {
        if (!m_progressive) decodeSequential(in, c, block);
        else if (scan.first == 0) decodeDc(in, c, scan, block);
        else if (scan.high == 0) decodeAcFirst(in, c, scan, block);
        else decodeAcRefine(in, c, scan, block);
    }

    // One full-width row of a component, scaled up smoothly (samples lie at the centers of the pixels they cover).
    void sampleRow(const Component& c, u32 y, const u32* columns, u8* out) const {
        const u32 stride = c.paddedWide * 8;
        if (c.h == m_maxH && c.v == m_maxV) {
            __builtin_memcpy(out, c.samples.data() + static_cast<usize>(y) * stride, m_width);
            return;
        }
        const u32 position = samplePosition(y, c.v, m_maxV, c.height);
        const u32 top = position >> 8, bottom = min(top + 1, c.height - 1), fy = position & 255;
        const u8* a = c.samples.data() + static_cast<usize>(top) * stride;
        const u8* b = c.samples.data() + static_cast<usize>(bottom) * stride;
        for (u32 x = 0; x < m_width; ++x) {
            const u32 left = columns[x] >> 8, right = min(left + 1, c.width - 1), fx = columns[x] & 255;
            const u32 upper = a[left] * (256 - fx) + a[right] * fx, lower = b[left] * (256 - fx) + b[right] * fx;
            out[x] = static_cast<u8>((upper * (256 - fy) + lower * fy + 32768) >> 16);
        }
    }
    // Where pixel `i` lies among a component's samples, in 1/256.
    static u32 samplePosition(u32 i, u32 factor, u32 maximum, u32 count) {
        const i32 position = static_cast<i32>((2 * i + 1) * 128 * factor / maximum) - 128;
        return static_cast<u32>(clamp(position, 0, static_cast<i32>((count - 1) * 256)));
    }

    void finish() {
        for (u32 i = 0; i < m_componentCount; ++i) {
            Component& c = m_components[i];
            const u32 stride = c.paddedWide * 8;
            c.samples.resize(stride * c.paddedHigh * 8);
            for (u32 y = 0; y < c.blocksHigh; ++y) {
                for (u32 x = 0; x < c.blocksWide; ++x) inverseTransform(c.block(x, y), c.table, c.samples.data() + static_cast<usize>(y) * 8 * stride + x * 8, stride);
            }
            c.coefficients = {};
        }
        m_out.width = m_width;
        m_out.height = m_height;
        m_out.channels = m_componentCount == 1 ? 1 : 3;
        m_out.pixels.resize(m_width * m_height * m_out.channels);
        Array<u8> rows;
        Array<u32> columns;
        rows.resize(m_width * 4);
        columns.resize(m_width * m_componentCount);
        for (u32 i = 0; i < m_componentCount; ++i) {
            const Component& c = m_components[i];
            for (u32 x = 0; x < m_width; ++x) columns[i * m_width + x] = samplePosition(x, c.h, m_maxH, c.width);
        }
        // Three components are YCbCr unless the file says otherwise; four are CMYK, or YCbCr and K.
        const bool rgbIds = m_components[0].id == 'R' && m_components[1].id == 'G' && m_components[2].id == 'B';
        const bool ycc = m_componentCount == 3 ? (m_adobe < 0 ? !rgbIds : m_adobe != 0) : m_adobe == 2;
        const bool inverted = m_adobe >= 0; // Adobe stores CMYK inverted
        u8* out = m_out.pixels.data();
        for (u32 y = 0; y < m_height; ++y) {
            for (u32 i = 0; i < m_componentCount; ++i) sampleRow(m_components[i], y, columns.data() + i * m_width, rows.data() + i * m_width);
            const u8 *a = rows.data(), *b = a + m_width, *c = b + m_width, *k = c + m_width;
            if (m_componentCount == 1) {
                __builtin_memcpy(out, a, m_width);
                out += m_width;
                continue;
            }
            for (u32 x = 0; x < m_width; ++x, out += 3) {
                i32 rgb[3] = {a[x], b[x], c[x]};
                if (ycc) {
                    const i32 luma = (a[x] << 16) + 32768, cb = b[x] - 128, cr = c[x] - 128;
                    rgb[0] = clamp((luma + 91881 * cr) >> 16, 0, 255);
                    rgb[1] = clamp((luma - 22554 * cb - 46802 * cr) >> 16, 0, 255);
                    rgb[2] = clamp((luma + 116130 * cb) >> 16, 0, 255);
                }
                for (u32 i = 0; i < 3; ++i) {
                    if (m_componentCount == 4 && ycc) rgb[i] = 255 - rgb[i];
                    if (m_componentCount == 4) rgb[i] = inverted ? (rgb[i] * k[x] + 127) / 255 : ((255 - rgb[i]) * (255 - k[x]) + 127) / 255;
                    out[i] = static_cast<u8>(rgb[i]);
                }
            }
        }
    }

    const u8* m_data;
    const u8* m_end;
    Image& m_out;
    String* m_error;
    u32 m_width = 0, m_height = 0, m_mcusWide = 0, m_mcusHigh = 0, m_maxH = 1, m_maxV = 1;
    u32 m_componentCount = 0, m_restartInterval = 0;
    i32 m_adobe = -1; // the color transform an Adobe marker names
    bool m_progressive = false;
    bool m_quantized[4] = {};
    u16 m_quantization[4][64] = {}; // in natural order
    HuffmanTable m_huffman[2][4];   // DC, AC
    Component m_components[4];
};

} // namespace

bool decodeJpeg(Span<const u8> data, Image& out, String* error) {
    out = Image{};
    if (Decoder(data, out, error).run()) return true;
    out = Image{};
    return false;
}

} // namespace nt::asset
