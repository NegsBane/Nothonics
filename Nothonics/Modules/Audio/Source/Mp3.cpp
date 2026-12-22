#include "Decoders.h"
#include "Mp3Tables.h"

#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::audio {

using namespace mp3;

namespace {

constexpr f32 kSqrt2 = 1.41421356f;
f32 exp2(f32 x) { return exp(x * 0.69314718f); }

constexpr u32 kBands = 32, kLines = 18, kGranule = kBands * kLines;

bool fail(String* error, const char* message) {
    if (error) *error = String(message);
    return false;
}

struct Header {
    bool mpeg1 = false, crc = false;
    u32 rateRow = 0; // of the band tables
    u32 sampleRate = 0, channels = 0, bytes = 0;
    bool middleSide = false, intensity = false;
    bool highRow = false; // MPEG 2.5 at 8 kHz: its lowest long blocks are wider

    u32 granules() const { return mpeg1 ? 2 : 1; }
    u32 sideBytes() const { return mpeg1 ? (channels == 1 ? 17 : 32) : (channels == 1 ? 9 : 17); }
};

bool readHeader(const u8* p, Header& h) {
    if (p[0] != 0xFF || (p[1] & 0xE0) != 0xE0) return false;
    const u32 version = (p[1] >> 3) & 3, layer = (p[1] >> 1) & 3, bitrate = p[2] >> 4, rate = (p[2] >> 2) & 3;
    if (version == 1 || layer != 1 || bitrate == 0 || bitrate == 15 || rate == 3) return false; // layer III only
    static constexpr u16 kRates1[] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
    static constexpr u16 kRates2[] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
    static constexpr u32 kSampleRates[] = {44100, 48000, 32000};
    h.mpeg1 = version == 3;
    h.crc = (p[1] & 1) == 0;
    h.sampleRate = kSampleRates[rate] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
    const u32 row = rate + (version == 3 ? 6 : version == 2 ? 3 : 0);
    h.highRow = row == 2;
    h.rateRow = row - (row != 0);
    const u32 bits = (h.mpeg1 ? kRates1 : kRates2)[bitrate] * 1000u;
    h.bytes = (h.mpeg1 ? 144 : 72) * bits / h.sampleRate + ((p[2] >> 1) & 1);
    const u32 mode = p[3] >> 6, extension = (p[3] >> 4) & 3;
    h.channels = mode == 3 ? 1 : 2;
    h.middleSide = mode == 1 && (extension & 2);
    h.intensity = mode == 1 && (extension & 1);
    return true;
}
bool sameStream(const Header& a, const Header& b) { return a.sampleRate == b.sampleRate && a.mpeg1 == b.mpeg1 && a.channels == b.channels; }

// Reads zeros past the end.
struct Bits {
    const u8* data = nullptr;
    u32 at = 0, end = 0; // bits

    u32 peek(u32 count) const { // up to 25
        u32 value = 0;
        const u32 byte = at / 8;
        for (u32 i = 0; i < 4; ++i) value = (value << 8) | (byte + i < end / 8 ? data[byte + i] : 0u);
        return count == 0 ? 0 : (value << (at % 8)) >> (32 - count);
    }
    u32 take(u32 count) {
        const u32 value = peek(count);
        at += count;
        return value;
    }
};

struct Channel { // of a granule
    u32 bits = 0, pairs = 0, gain = 0, compress = 0;
    u32 blockType = 0;
    bool mixed = false, preflag = false, coarse = false, quadsB = false;
    u32 tables[3] = {}, regions[3] = {}, subGain[3] = {};
    u32 share = 0; // scale factors kept from the granule before
    const u8* bands = nullptr;
    u32 longBands = 0, shortBands = 0;
};

struct Shared { // tables computed once
    f32 window[512];
    f32 synthesis[64][kBands];
    f32 longCos[36][18], shortCos[12][6];
    f32 windows[4][36];
    f32 cs[8], ca[8];
    f32 power[8207]; // n^(4/3)

    Shared() {
        for (u32 k = 0; k <= 16; ++k) window[16 * k] = static_cast<f32>(kWindowMiddle[k]) / 65536.0f;
        for (u32 r = 1; r < 16; ++r) {
            for (u32 k = 0; k < 8; ++k) {
                window[32 * k + r] = static_cast<f32>(kWindow[(r - 1) * 16 + 2 * k]) / 65536.0f;
                window[32 * (k + 1) - r] = static_cast<f32>(-kWindow[(r - 1) * 16 + 2 * k + 1]) / 65536.0f;
            }
        }
        // Symmetric but for the sign of every other 64
        for (u32 i = 257; i < 512; ++i) window[i] = window[512 - i] * ((i / 64 + (512 - i) / 64) % 2 ? -1.0f : 1.0f);
        const auto cosine = [](u64 part, u64 whole) { return static_cast<f32>(cos(kPiF64 * static_cast<f64>(part) / static_cast<f64>(whole))); };
        for (u32 i = 0; i < 64; ++i) {
            for (u32 k = 0; k < kBands; ++k) synthesis[i][k] = cosine(static_cast<u64>(16 + i) * (2 * k + 1), 64);
        }
        for (u32 i = 0; i < 36; ++i) {
            for (u32 k = 0; k < 18; ++k) longCos[i][k] = cosine(static_cast<u64>(2 * i + 1 + 18) * (2 * k + 1), 72);
        }
        for (u32 i = 0; i < 12; ++i) {
            for (u32 k = 0; k < 6; ++k) shortCos[i][k] = cosine(static_cast<u64>(2 * i + 1 + 6) * (2 * k + 1), 24);
        }
        const auto sine = [](u32 i, f32 whole) { return sin(kPi / whole * (static_cast<f32>(i) + 0.5f)); };
        for (u32 i = 0; i < 36; ++i) {
            windows[0][i] = sine(i, 36);
            windows[1][i] = i < 18 ? sine(i, 36) : i < 24 ? 1.0f : i < 30 ? sine(i - 18, 12) : 0.0f;
            windows[2][i] = i < 12 ? sine(i, 12) : 0.0f;
            windows[3][i] = i < 6 ? 0.0f : i < 12 ? sine(i - 6, 12) : i < 18 ? 1.0f : sine(i, 36);
        }
        const f32 c[] = {-0.6f, -0.535f, -0.33f, -0.185f, -0.095f, -0.041f, -0.0142f, -0.0037f};
        for (u32 i = 0; i < 8; ++i) {
            cs[i] = 1.0f / sqrt(1.0f + c[i] * c[i]);
            ca[i] = c[i] / sqrt(1.0f + c[i] * c[i]);
        }
        for (u32 i = 0; i < 8207; ++i) power[i] = i == 0 ? 0.0f : static_cast<f32>(pow(static_cast<f64>(i), 4.0 / 3.0));
    }
};

class Decoder {
public:
    explicit Decoder(const Shared& shared) : t(shared) {}
    // Appends granules() * 576 frames, silent ones if the data for them is missing.
    void frame(const u8* data, const Header& h, Array<i16>& out);

private:
    bool readSide(Bits& bits, const Header& h);
    void readScales(Bits& bits, const Header& h, const Channel& c, u32 channel);
    void readLines(Bits& bits, const Channel& c, u32 channel, u32 end);
    void stereo(const Header& h, const Channel* c);
    void transform(const Header& h, const Channel& c, u32 channel);
    void synthesize(u32 channel, u32 channels, i16* out);

    const Shared& t;
    Channel m_side[2][2];
    u32 m_dataBegin = 0;
    u8 m_main[4096];   // what is left of earlier frames, then this one's
    u32 m_mainSize = 0;
    u8 m_scales[2][40] = {}; // also positions of intensity stereo; 255: none
    f32 m_gains[41] = {};
    f32 m_lines[2][kGranule];
    f32 m_overlap[2][kGranule] = {};
    f32 m_v[2][1024] = {};
    u32 m_vStart[2] = {};
};

bool Decoder::readSide(Bits& bits, const Header& h) {
    m_dataBegin = bits.take(h.mpeg1 ? 9 : 8);
    bits.take(h.mpeg1 ? (h.channels == 1 ? 5 : 3) : h.channels); // private
    u32 share[2] = {};
    for (u32 c = 0; h.mpeg1 && c < h.channels; ++c) share[c] = bits.take(4);
    for (u32 g = 0; g < h.granules(); ++g) {
        for (u32 n = 0; n < h.channels; ++n) {
            Channel& c = m_side[g][n];
            c = Channel{};
            c.bits = bits.take(12);
            c.pairs = bits.take(9);
            if (c.pairs > 288) return false;
            c.gain = bits.take(8);
            c.compress = bits.take(h.mpeg1 ? 4 : 9);
            c.share = g == 1 ? share[n] : 0;
            c.bands = kLongBands[h.rateRow];
            c.longBands = 22;
            if (bits.take(1)) {
                c.blockType = bits.take(2);
                if (c.blockType == 0) return false;
                c.mixed = bits.take(1) != 0;
                c.regions[0] = 8;
                c.regions[1] = c.regions[2] = 255;
                if (c.blockType == 2) {
                    c.share = 0;
                    c.regions[0] = c.mixed ? 8 : 9;
                    c.bands = c.mixed ? kMixedBands[h.rateRow] : kShortBands[h.rateRow];
                    c.longBands = !c.mixed ? 0 : h.mpeg1 ? 8 : 6;
                    c.shortBands = c.mixed ? 30 : 39;
                }
                for (u32 i = 0; i < 2; ++i) c.tables[i] = bits.take(5);
                for (u32& gain : c.subGain) gain = bits.take(3);
            } else {
                for (u32& table : c.tables) table = bits.take(5);
                c.regions[0] = bits.take(4) + 1;
                c.regions[1] = bits.take(3) + 1;
                c.regions[2] = 255;
            }
            c.preflag = h.mpeg1 ? bits.take(1) != 0 : c.compress >= 500;
            c.coarse = bits.take(1) != 0;
            c.quadsB = bits.take(1) != 0;
        }
    }
    return true;
}

void Decoder::readScales(Bits& bits, const Header& h, const Channel& c, u32 channel) {
    const u8* counts = kPartitions[(c.shortBands != 0) + (c.longBands == 0)];
    u32 sizes[4];
    const bool positions = !h.mpeg1 && h.intensity && channel == 1;
    if (h.mpeg1) {
        const u32 part = kScaleBits[c.compress];
        sizes[0] = sizes[1] = part >> 2;
        sizes[2] = sizes[3] = part & 3;
    } else {
        i32 rest = static_cast<i32>(c.compress >> (positions ? 1 : 0));
        u32 row = positions ? 12 : 0;
        for (;; row += 4) {
            i32 product = 1;
            for (u32 i = 4; i-- > 0;) {
                sizes[i] = static_cast<u32>(rest / product) % kScaleModulo[row + i];
                product *= kScaleModulo[row + i];
            }
            if (rest < product) break;
            rest -= product;
        }
        counts += row + 4; // the first row is for MPEG 1
    }
    u8* scales = m_scales[channel];
    u8 values[40] = {};
    u32 at = 0;
    for (u32 part = 0; part < 4 && counts[part] != 0; ++part) {
        for (u32 i = 0; i < counts[part]; ++i, ++at) {
            if (!(c.share & (8u >> part))) {
                const u32 value = bits.take(sizes[part]);
                // MPEG 2: the highest position means that there is none
                scales[at] = positions && sizes[part] > 0 && value == (1u << sizes[part]) - 1 ? u8{255} : static_cast<u8>(value);
                values[at] = static_cast<u8>(value);
            } else {
                values[at] = scales[at];
            }
        }
    }
    for (; at < 40; ++at) scales[at] = 0;

    const f32 step = c.coarse ? 1.0f : 0.5f;
    const f32 base = (static_cast<f32>(c.gain) - 210.0f) * 0.25f - (h.middleSide ? 0.5f : 0.0f);
    const u32 bands = c.longBands + c.shortBands;
    for (u32 i = 0; i < bands; ++i) {
        f32 down = static_cast<f32>(values[i]);
        if (c.shortBands == 0 && c.preflag && i >= 11 && i < 21) down += static_cast<f32>(kPreemphasis[i - 11]);
        const f32 sub = i >= c.longBands && c.shortBands ? 2.0f * static_cast<f32>(c.subGain[(i - c.longBands) % 3]) : 0.0f;
        m_gains[i] = exp2(base - step * down - sub);
    }
    m_gains[bands] = 0.0f;
}

void Decoder::readLines(Bits& bits, const Channel& c, u32 channel, u32 end) {
    f32* lines = m_lines[channel];
    zeroMemory(lines, sizeof(f32) * kGranule);
    // The band of each line
    u32 band = 0, bandEnd = c.bands[0], line = 0;
    const auto gainAt = [&](u32 l) {
        while (l >= bandEnd && c.bands[band] != 0) bandEnd += c.bands[++band];
        return m_gains[band];
    };
    const u32 bigEnd = min(c.pairs * 2, kGranule);
    for (u32 region = 0, firstBand = 0; region < 3 && line < bigEnd; ++region) {
        u32 regionEnd = line;
        u32 b = firstBand;
        for (; b < firstBand + c.regions[region] && c.bands[b] != 0; ++b) regionEnd += c.bands[b];
        firstBand = b;
        regionEnd = min(regionEnd, bigEnd);
        const u32 table = c.tables[region], longBits = kLongBits[table];
        const i16* codes = kCodes + kCodeStart[table];
        for (; line < regionEnd; line += 2) {
            if (bits.at > end) break;
            u32 width = 5;
            i32 leaf = codes[bits.peek(width)];
            while (leaf < 0) {
                bits.at += width;
                width = static_cast<u32>(leaf & 7);
                leaf = codes[static_cast<i32>(bits.peek(width)) - (leaf >> 3)];
            }
            bits.at += static_cast<u32>(leaf >> 8);
            for (u32 j = 0; j < 2; ++j, leaf >>= 4) {
                u32 value = static_cast<u32>(leaf & 15);
                if (value == 15 && longBits) value += bits.take(longBits);
                if (value) {
                    const f32 x = t.power[value] * gainAt(line + j);
                    lines[line + j] = bits.take(1) ? -x : x;
                }
            }
        }
    }
    for (; line + 4 <= kGranule && bits.at < end; line += 4) {
        const u8* codes = c.quadsB ? kQuadsB : kQuadsA;
        const u32 next = bits.peek(12);
        u32 leaf = codes[next >> 8];
        if (!(leaf & 8)) {
            const u32 more = leaf & 3;
            leaf = codes[(leaf >> 3) + ((next & 0xFF) >> (8 - more))];
        }
        bits.at += leaf & 7;
        if (bits.at > end) break;
        for (u32 j = 0; j < 4; ++j) {
            if (!(leaf & (128u >> j))) continue;
            const f32 x = gainAt(line + j);
            lines[line + j] = bits.take(1) ? -x : x;
        }
    }
    bits.at = end;
}

void Decoder::stereo(const Header& h, const Channel* c) {
    f32 *left = m_lines[0], *right = m_lines[1];
    if (!h.intensity) {
        for (u32 i = 0; h.middleSide && i < kGranule; ++i) {
            const f32 a = left[i], b = right[i];
            left[i] = a + b;
            right[i] = a - b;
        }
        return;
    }
    // Above the last line of the right channel, the left one is spread between both.
    const Channel& r = c[1];
    const u32 bands = r.longBands + r.shortBands, windows = r.shortBands ? 3 : 1;
    i32 last[3] = {-1, -1, -1};
    for (u32 b = 0, line = 0; b < bands; line += r.bands[b++]) {
        for (u32 i = 0; i < r.bands[b]; ++i) {
            if (right[line + i] != 0.0f) last[b % 3] = static_cast<i32>(b);
        }
    }
    if (r.longBands) last[0] = last[1] = last[2] = max(max(last[0], last[1]), last[2]);
    u8* positions = m_scales[1];
    for (u32 w = 0; w < windows; ++w) { // the top band has no position of its own
        const u32 top = bands - windows + w, below = top - windows;
        positions[top] = last[w] >= static_cast<i32>(below) ? (h.mpeg1 ? u8{3} : u8{0}) : positions[below];
    }
    const f32 strength = h.middleSide ? kSqrt2 : 1.0f;
    for (u32 b = 0, line = 0; b < bands; line += r.bands[b++]) {
        const u32 position = positions[b], width = r.bands[b];
        if (static_cast<i32>(b) > last[b % 3] && position < (h.mpeg1 ? 7u : 64u)) {
            f32 l = 1.0f, rr = 1.0f;
            if (h.mpeg1) {
                const f32 ratio = position == 6 ? 0.0f : tan(static_cast<f32>(position) * kPi / 12.0f);
                l = position == 6 ? 1.0f : ratio / (1.0f + ratio);
                rr = 1.0f - l;
            } else {
                const f32 fall = exp2(-static_cast<f32>((position + 1) / 2) * (r.compress & 1 ? 0.5f : 0.25f));
                (position & 1 ? l : rr) = fall;
            }
            for (u32 i = line; i < line + width; ++i) {
                right[i] = left[i] * rr * strength;
                left[i] *= l * strength;
            }
        } else if (h.middleSide) {
            for (u32 i = line; i < line + width; ++i) {
                const f32 a = left[i], s = right[i];
                left[i] = a + s;
                right[i] = a - s;
            }
        }
    }
}

void Decoder::transform(const Header& h, const Channel& c, u32 channel) {
    f32* lines = m_lines[channel];
    const u32 longPart = c.blockType != 2 ? kBands : c.mixed ? (h.highRow ? 4u : 2u) : 0u; // subbands
    if (c.shortBands) { // each band has one window after the other: interleave them
        f32 sorted[kGranule];
        const u32 start = longPart * kLines;
        u32 from = start, to = start;
        for (const u8* width = c.bands + c.longBands; *width != 0 && from + 3u * *width <= kGranule; from += 3u * *width, width += 3) {
            for (u32 i = 0; i < *width; ++i) {
                for (u32 w = 0; w < 3; ++w) sorted[to++] = lines[from + w * *width + i];
            }
        }
        copyMemory(lines + start, sorted + start, sizeof(f32) * (to - start));
    }
    for (u32 b = 1; b < longPart; ++b) { // between neighboring long bands
        f32* at = lines + b * kLines;
        for (u32 i = 0; i < 8; ++i) {
            const f32 up = at[-1 - static_cast<i32>(i)], down = at[i];
            at[-1 - static_cast<i32>(i)] = up * t.cs[i] - down * t.ca[i];
            at[i] = down * t.cs[i] + up * t.ca[i];
        }
    }
    for (u32 b = 0; b < kBands; ++b) {
        f32* in = lines + b * kLines;
        f32 raw[36] = {};
        if (b >= longPart) {
            for (u32 w = 0; w < 3; ++w) {
                for (u32 i = 0; i < 12; ++i) {
                    f32 sum = 0.0f;
                    for (u32 k = 0; k < 6; ++k) sum += in[3 * k + w] * t.shortCos[i][k];
                    raw[6 + 6 * w + i] += sum * t.windows[2][i];
                }
            }
        } else {
            const f32* window = t.windows[c.blockType == 2 || (c.mixed && b < 2) ? 0 : c.blockType];
            bool silent = true;
            for (u32 k = 0; k < kLines; ++k) silent &= in[k] == 0.0f;
            for (u32 i = 0; !silent && i < 36; ++i) {
                f32 sum = 0.0f;
                for (u32 k = 0; k < kLines; ++k) sum += in[k] * t.longCos[i][k];
                raw[i] = sum * window[i];
            }
        }
        f32* overlap = m_overlap[channel] + b * kLines;
        for (u32 i = 0; i < kLines; ++i) {
            const f32 y = raw[i] + overlap[i];
            in[i] = (b & i & 1) ? -y : y; // every other band runs backwards
            overlap[i] = raw[kLines + i];
        }
    }
}

void Decoder::synthesize(u32 channel, u32 channels, i16* out) {
    f32* v = m_v[channel];
    for (u32 slot = 0; slot < kLines; ++slot, out += kBands * channels) {
        const u32 start = m_vStart[channel] = (m_vStart[channel] + 1024 - 64) % 1024;
        f32 bands[kBands];
        for (u32 b = 0; b < kBands; ++b) bands[b] = m_lines[channel][b * kLines + slot];
        for (u32 i = 0; i < 64; ++i) {
            f32 sum = 0.0f;
            for (u32 k = 0; k < kBands; ++k) sum += t.synthesis[i][k] * bands[k];
            v[start + i] = sum;
        }
        f32 pcm[kBands] = {};
        for (u32 i = 0; i < 8; ++i) {
            const f32 *a = v + (start + i * 128) % 1024, *b = v + (start + i * 128 + 96) % 1024;
            const f32 *wa = t.window + i * 64, *wb = wa + 32;
            for (u32 j = 0; j < kBands; ++j) pcm[j] += a[j] * wa[j] + b[j] * wb[j];
        }
        for (u32 j = 0; j < kBands; ++j) out[j * channels + channel] = static_cast<i16>(roundEven(clamp(pcm[j] * 32768.0f, -32768.0f, 32767.0f)));
    }
}

void Decoder::frame(const u8* data, const Header& h, Array<i16>& out) {
    const u32 first = out.size(), size = h.granules() * kGranule * h.channels;
    out.resize(first + size);
    zeroMemory(out.data() + first, sizeof(i16) * size);
    const u32 headerBytes = 4 + (h.crc ? 2 : 0);
    if (h.bytes < headerBytes + h.sideBytes()) return;
    Bits side{data + headerBytes, 0, h.sideBytes() * 8};
    const bool valid = readSide(side, h);
    const u32 own = h.bytes - headerBytes - h.sideBytes();
    // The data may begin in earlier frames.
    const u32 kept = min(m_mainSize, 511u);
    moveMemory(m_main, m_main + m_mainSize - kept, kept);
    copyMemory(m_main + kept, data + headerBytes + h.sideBytes(), own);
    m_mainSize = kept + own;
    if (!valid || m_dataBegin > kept) return; // the first frames after a cut
    Bits bits{m_main, (kept - m_dataBegin) * 8, m_mainSize * 8};
    for (u32 g = 0; g < h.granules(); ++g) {
        for (u32 c = 0; c < h.channels; ++c) {
            const u32 end = bits.at + m_side[g][c].bits;
            if (end > bits.end) return;
            readScales(bits, h, m_side[g][c], c);
            readLines(bits, m_side[g][c], c, end);
        }
        if (h.channels == 2) stereo(h, m_side[g]);
        for (u32 c = 0; c < h.channels; ++c) {
            transform(h, m_side[g][c], c);
            synthesize(c, h.channels, out.data() + first + static_cast<usize>(g) * kGranule * h.channels);
        }
    }
}

// Where the first frame begins: behind a tag, and followed by another frame.
bool findStart(Span<const u8> file, usize& at, Header& h) {
    const u8* p = file.data();
    const usize size = file.size();
    at = 0;
    if (size > 10 && p[0] == 'I' && p[1] == 'D' && p[2] == '3') {
        at = 10 + ((static_cast<usize>(p[6] & 127) << 21) | (static_cast<usize>(p[7] & 127) << 14) | (static_cast<usize>(p[8] & 127) << 7) | (p[9] & 127));
        if (p[5] & 16) at += 10;
    }
    for (const usize limit = at + 65536; at + 4 <= size && at < limit; ++at) {
        Header next;
        if (!readHeader(p + at, h)) continue;
        const usize after = at + h.bytes;
        if (after == size || (after + 4 <= size && readHeader(p + after, next) && sameStream(h, next))) return true;
    }
    return false;
}

u32 bigEndian32(const u8* p) { return static_cast<u32>(p[0]) << 24 | static_cast<u32>(p[1]) << 16 | static_cast<u32>(p[2]) << 8 | p[3]; }

} // namespace

bool isMp3(Span<const u8> file) {
    usize at = 0;
    Header h;
    return findStart(file, at, h);
}

bool decodeMp3(Span<const u8> file, DecodedSound& out, String* error) {
    out = DecodedSound();
    usize at = 0;
    Header h;
    if (!findStart(file, at, h)) return fail(error, "not an MP3 file");
    out.channels = h.channels;
    out.sampleRate = h.sampleRate;

    // Encoders put a frame first that says how much silence they added.
    u32 skip = 0, cut = 0;
    const u8* info = file.data() + at + 4 + h.sideBytes();
    const usize infoSize = h.bytes - 4 - h.sideBytes();
    if (h.bytes > 4 + h.sideBytes() + 156 && at + h.bytes <= file.size() && (bigEndian32(info) == 0x58696E67 || bigEndian32(info) == 0x496E666F)) { // Xing, Info
        const u32 flags = bigEndian32(info + 4);
        const usize extra = 8 + (flags & 1 ? 4 : 0) + (flags & 2 ? 4 : 0) + (flags & 4 ? 100 : 0) + (flags & 8 ? 4 : 0);
        if (extra + 24 <= infoSize) {
            const u8* delay = info + extra + 21;
            const u32 before = (static_cast<u32>(delay[0]) << 4) | (delay[1] >> 4), after = (static_cast<u32>(delay[1] & 15) << 8) | delay[2];
            if (before > 0 || after > 0) {
                skip = before + 529; // the decoder's own delay
                cut = after > 529 ? after - 529 : 0;
            }
        }
        at += h.bytes;
    }

    UniquePtr<Shared> shared = makeUnique<Shared>();
    UniquePtr<Decoder> decoder = makeUnique<Decoder>(*shared);
    while (at + 4 <= file.size()) {
        Header next;
        if (!readHeader(file.data() + at, next) || !sameStream(h, next)) { // damage, or a tag at the end
            ++at;
            continue;
        }
        if (at + next.bytes > file.size()) break;
        if (out.samples.size() > kMaxDecodedSamples) return fail(error, "the MP3 file is too long");
        decoder->frame(file.data() + at, next, out.samples);
        at += next.bytes;
    }
    const u64 frames = out.samples.size() / h.channels;
    if (frames <= static_cast<u64>(skip) + cut) return fail(error, "the MP3 file has no samples");
    const u32 left = static_cast<u32>(frames - skip - cut) * h.channels;
    if (skip > 0) moveMemory(out.samples.data(), out.samples.data() + static_cast<usize>(skip) * h.channels, sizeof(i16) * left);
    out.samples.resize(left);
    return true;
}

} // namespace nt::audio
