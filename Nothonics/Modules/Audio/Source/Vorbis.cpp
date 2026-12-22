#include "Decoders.h"

#include <Nothonics/Core/Memory.h>
#include <Nothonics/Core/UniquePtr.h>
#include <Nothonics/Math/Scalar.h>

// Ogg Vorbis as in the "Vorbis I specification" of Xiph.Org. Floors of type 0 are missing: no released encoder writes
// them.
namespace nt::audio {

namespace vorbis {

void Imdct::initialize(u32 size) {
    m_size = size;
    const u32 half = size / 2;
    m_twist.resize(size);
    m_roots.resize(half);
    m_work.resize(size * 2);
    m_reversed.resize(half);
    for (u32 i = 0; i < half; ++i) {
        const f64 twist = kPiF64 * (8.0 * i + 1.0) / (8.0 * size);
        m_twist[2 * i] = static_cast<f32>(cos(twist));
        m_twist[2 * i + 1] = static_cast<f32>(-sin(twist));
    }
    for (u32 i = 0; i < half / 2; ++i) {
        const f64 angle = kTwoPiF64 * i / half;
        m_roots[2 * i] = static_cast<f32>(cos(angle));
        m_roots[2 * i + 1] = static_cast<f32>(-sin(angle));
    }
    for (u32 i = 0; i < half; ++i) m_reversed[i] = static_cast<u16>(i == 0 ? 0 : (m_reversed[i / 2] + (i & 1 ? half : 0)) / 2);
}

void Imdct::run(const f32* in, f32* out) {
    // A cosine transform of kind IV by a complex Fourier transform of half its size
    const u32 n = m_size, half = n / 2;
    f32 *z = m_work.data(), *t = z + n;
    const f32 *twist = m_twist.data(), *roots = m_roots.data();
    for (u32 j = 0; j < half; ++j) {
        const f32 re = in[2 * j], im = in[n - 1 - 2 * j], c = twist[2 * j], s = twist[2 * j + 1];
        const u32 to = 2u * m_reversed[j];
        z[to] = re * c - im * s;
        z[to + 1] = re * s + im * c;
    }
    for (u32 length = 1; length < half; length *= 2) {
        const u32 stride = half / (2 * length);
        for (u32 start = 0; start < half; start += 2 * length) {
            f32 *a = z + static_cast<usize>(2) * start, *b = a + static_cast<usize>(2) * length;
            for (u32 k = 0; k < length; ++k) {
                const f32 c = roots[2 * k * stride], s = roots[2 * k * stride + 1];
                const f32 re = b[2 * k] * c - b[2 * k + 1] * s, im = b[2 * k] * s + b[2 * k + 1] * c;
                b[2 * k] = a[2 * k] - re;
                b[2 * k + 1] = a[2 * k + 1] - im;
                a[2 * k] += re;
                a[2 * k + 1] += im;
            }
        }
    }
    for (u32 k = 0; k < half; ++k) {
        const f32 re = z[2 * k], im = z[2 * k + 1], c = twist[2 * k], s = twist[2 * k + 1];
        t[2 * k] = re * c - im * s;
        t[n - 1 - 2 * k] = -(re * s + im * c);
    }
    // The other half of the outputs are reflections
    for (u32 i = 0; i < half; ++i) out[i] = t[half + i];
    for (u32 i = 0; i < n; ++i) out[half + i] = -t[n - 1 - i];
    for (u32 i = 0; i < half; ++i) out[n + half + i] = -t[i];
}

} // namespace vorbis

namespace {

constexpr u32 kMaxChannels = 8, kFastBits = 10, kMaxTable = 1u << 22;

u32 read32(const u8* p) { return static_cast<u32>(p[0]) | static_cast<u32>(p[1]) << 8 | static_cast<u32>(p[2]) << 16 | static_cast<u32>(p[3]) << 24; }
u64 read64(const u8* p) { return read32(p) | static_cast<u64>(read32(p + 4)) << 32; }
u32 bitWidth(u32 value) { return value == 0 ? 0 : 32 - static_cast<u32>(__builtin_clz(value)); }
bool matches(const u8* p, const char* text, u32 length) {
    for (u32 i = 0; i < length; ++i) {
        if (p[i] != static_cast<u8>(text[i])) return false;
    }
    return true;
}

// From the lowest bit up. Past the end: zeros, and `ended`.
class Bits {
public:
    Bits(const u8* data, u32 size) : m_data(data), m_size(size), m_end(static_cast<u64>(size) * 8) {}

    u32 peek() const { // 32 bits
        const u32 byte = static_cast<u32>(m_at / 8), shift = static_cast<u32>(m_at % 8);
        u64 value = 0;
        if (byte + 8 <= m_size) {
            value = read64(m_data + byte);
        } else {
            for (u32 i = byte; i < m_size; ++i) value |= static_cast<u64>(m_data[i]) << (8 * (i - byte));
        }
        return static_cast<u32>(value >> shift);
    }
    void skip(u32 count) {
        m_at += count;
        if (m_at > m_end) m_at = m_end, ended = true;
    }
    u32 take(u32 count) { // up to 32
        const u32 value = count == 0 ? 0 : peek() & (0xFFFFFFFFu >> (32 - count));
        skip(count);
        return ended ? 0 : value;
    }
    bool flag() { return take(1) != 0; }

    bool ended = false;

private:
    const u8* m_data;
    u32 m_size;
    u64 m_at = 0, m_end;
};

struct Codebook {
    u32 dimensions = 0, entries = 0;
    Array<u32> fast;    // by the next bits: entry * 64 + length; 0: longer
    Array<u32> codes;   // the others, from the top bit down, sorted
    Array<u32> longEntries; // entry * 64 + length
    Array<f32> vectors; // dimensions for each entry; empty: scalars only

    bool read(Bits& bits);
    bool assign(const Array<u8>& lengths);
    i32 decode(Bits& bits) const { // -1: the packet ends
        const u32 next = bits.peek();
        u32 found = fast[next & ((1u << kFastBits) - 1)];
        if (found == 0) {
            if (codes.empty()) return end(bits);
            const u32 code = __builtin_bitreverse32(next);
            u32 low = 0, high = codes.size();
            while (high - low > 1) {
                const u32 middle = (low + high) / 2;
                (codes[middle] <= code ? low : high) = middle;
            }
            found = longEntries[low];
            if (((codes[low] ^ code) >> (32 - (found & 63))) != 0) return end(bits);
        }
        bits.skip(found & 63);
        return bits.ended ? -1 : static_cast<i32>(found >> 6);
    }
    static i32 end(Bits& bits) {
        bits.ended = true;
        return -1;
    }
};

bool Codebook::assign(const Array<u8>& lengths) {
    fast.resize(1u << kFastBits);
    zeroMemory(fast.data(), sizeof(u32) << kFastBits);
    u32 free[33] = {}; // the lowest free code of each length, from the top bit down
    bool any = false;
    struct Long {
        u32 code, entry;
    };
    Array<Long> longer;
    for (u32 e = 0; e < entries; ++e) {
        const u32 length = lengths[e];
        if (length == 0) continue;
        u32 code = 0;
        if (!any) {
            for (u32 l = 1; l <= length; ++l) free[l] = 1u << (32 - l);
            any = true;
        } else {
            u32 from = length;
            while (from > 0 && free[from] == 0) --from;
            if (from == 0) return false; // more codes than fit
            code = free[from];
            free[from] = 0;
            for (u32 l = length; l > from; --l) free[l] = code + (1u << (32 - l));
        }
        if (length <= kFastBits) {
            for (u32 i = __builtin_bitreverse32(code); i < (1u << kFastBits); i += 1u << length) fast[i] = e * 64 + length;
        } else {
            longer.push({code, e * 64 + length});
        }
    }
    // Shell sort
    for (u32 gap = longer.size() / 2; gap > 0; gap = gap == 2 ? 1 : gap * 5 / 11) {
        for (u32 i = gap; i < longer.size(); ++i) {
            const Long item = longer[i];
            u32 j = i;
            for (; j >= gap && longer[j - gap].code > item.code; j -= gap) longer[j] = longer[j - gap];
            longer[j] = item;
        }
    }
    codes.resize(longer.size());
    longEntries.resize(longer.size());
    for (u32 i = 0; i < longer.size(); ++i) codes[i] = longer[i].code, longEntries[i] = longer[i].entry;
    return true;
}

f32 readFloat(Bits& bits) {
    const u32 raw = bits.take(32);
    const f64 size = static_cast<f64>(raw & 0x1FFFFF) * pow(2.0, static_cast<f64>((raw >> 21) & 0x3FF) - 788.0);
    return static_cast<f32>(raw >> 31 ? -size : size);
}

bool Codebook::read(Bits& bits) {
    if (bits.take(24) != 0x564342) return false;
    dimensions = bits.take(16);
    entries = bits.take(24);
    if (bits.ended || dimensions == 0 || entries == 0 || entries > kMaxTable) return false;
    Array<u8> lengths;
    lengths.resize(entries);
    if (bits.flag()) { // ordered
        u32 length = bits.take(5) + 1;
        for (u32 at = 0; at < entries; ++length) {
            const u32 count = bits.take(bitWidth(entries - at));
            if (bits.ended || length > 32 || count > entries - at) return false;
            for (u32 i = 0; i < count; ++i) lengths[at++] = static_cast<u8>(length);
        }
    } else {
        const bool sparse = bits.flag();
        for (u8& length : lengths) length = sparse && !bits.flag() ? u8{0} : static_cast<u8>(bits.take(5) + 1);
    }
    if (bits.ended || !assign(lengths)) return false;
    const u32 lookup = bits.take(4);
    if (lookup == 0) return !bits.ended;
    if (lookup > 2) return false;
    const f32 lowest = readFloat(bits), delta = readFloat(bits);
    const u32 valueBits = bits.take(4) + 1;
    const bool sequence = bits.flag();
    if (static_cast<u64>(entries) * dimensions > kMaxTable) return false;
    u32 count = entries * dimensions;
    if (lookup == 1) { // the greatest number whose power is not above the entries
        const auto fits = [&](u64 base) {
            u64 power = 1;
            for (u32 i = 0; i < dimensions; ++i) {
                power *= base;
                if (power > entries) return false;
            }
            return true;
        };
        count = 1;
        while (count < entries && fits(count + 1)) ++count;
    }
    Array<f32> values;
    values.resize(count);
    for (f32& v : values) v = static_cast<f32>(bits.take(valueBits)) * delta + lowest;
    if (bits.ended) return false;
    vectors.resize(entries * dimensions);
    for (u32 e = 0; e < entries; ++e) {
        f32 last = 0.0f;
        u32 rest = e;
        for (u32 d = 0; d < dimensions; ++d) {
            const f32 value = values[lookup == 1 ? rest % count : e * dimensions + d] + last;
            if (lookup == 1) rest /= count;
            if (sequence) last = value;
            vectors[e * dimensions + d] = value;
        }
    }
    return true;
}

struct Floor {
    static constexpr u32 kMaxPoints = 256;
    struct Class {
        u32 dimensions = 0, subBits = 0, master = 0;
        i32 books[8] = {};
    };
    Class classes[16];
    Array<u8> partitions;
    u32 multiplier = 1, points = 2;
    u16 x[kMaxPoints] = {};
    u8 sorted[kMaxPoints] = {}, low[kMaxPoints] = {}, high[kMaxPoints] = {};
};

struct Residue {
    u32 type = 0, begin = 0, end = 0, partition = 1, classes = 1, book = 0;
    i16 books[64][8] = {};
};

struct Mapping {
    struct Step {
        u8 magnitude, angle;
    };
    Array<Step> coupling;
    u32 submaps = 1;
    u8 mux[kMaxChannels] = {}, floors[16] = {}, residues[16] = {};
};

struct Mode {
    bool isLong = false;
    u32 mapping = 0;
};

class Decoder {
public:
    explicit Decoder(DecodedSound& to) : out(to) {
        for (u32 i = 0; i < 256; ++i) m_loudness[i] = static_cast<f32>(exp(ln(1.0649863e-07) * (255.0 - i) / 255.0));
    }
    bool readIdentity(Span<const u8> packet);
    void readComments(Span<const u8> packet);
    const char* readSetup(Span<const u8> packet); // null or an error
    void readAudio(Span<const u8> packet);
    u64 frames() const { return out.samples.size() / m_outChannels; }
    u32 outChannels() const { return m_outChannels; }

    DecodedSound& out;

private:
    const char* readFloor(Bits& bits);
    const char* readResidue(Bits& bits);
    const char* readMapping(Bits& bits);
    bool decodeFloor(Bits& bits, const Floor& floor, u16* y) const;
    void applyFloor(const Floor& floor, u16* y, f32* spectrum, u32 count) const;
    void decodeResidue(Bits& bits, const Residue& residue, const u8* channels, const bool* wanted, u32 count, u32 size);

    u32 m_channels = 0, m_outChannels = 1, m_blocks[2] = {};
    Array<Codebook> m_books;
    Array<Floor> m_floors;
    Array<Residue> m_residues;
    Array<Mapping> m_mappings;
    Array<Mode> m_modes;
    vorbis::Imdct m_transforms[2];
    Array<f32> m_slopes[2]; // rising
    Array<f32> m_spectrum[kMaxChannels], m_wave, m_last[kMaxChannels], m_together;
    Array<u8> m_classes;
    u32 m_lastSize = 0; // the block before; 0: none
    f32 m_loudness[256];
};

// Where the channels go in the order of WAV files; 255: silent
constexpr u8 kSilent = 255;
constexpr u8 kOrder[kMaxChannels][kMaxChannels] = {{0},          {0, 1},       {0, 2, 1}, {0, 1, 2, 3}, {0, 2, 1, kSilent, 3, 4}, {0, 2, 1, 5, 3, 4}, {0, 2, 1, 6, 3, 4, 5, 5}, {0, 2, 1, 7, 5, 6, 3, 4}};
constexpr u8 kOrderCount[kMaxChannels] = {1, 2, 3, 4, 6, 6, 8, 8};

bool Decoder::readIdentity(Span<const u8> packet) {
    if (packet.size() < 30 || packet[0] != 1 || read32(packet.data() + 7) != 0) return false;
    m_channels = packet[11];
    out.sampleRate = read32(packet.data() + 12);
    const u32 small = packet[28] & 15, large = packet[28] >> 4;
    if (m_channels < 1 || m_channels > kMaxChannels || small < 6 || large > 13 || small > large || out.sampleRate < 1000 || out.sampleRate > 384000) return false;
    out.channels = m_outChannels = kOrderCount[m_channels - 1];
    for (u32 i = 0; i < 2; ++i) {
        const u32 size = m_blocks[i] = 1u << (i == 0 ? small : large);
        m_transforms[i].initialize(size / 2);
        m_slopes[i].resize(size / 2);
        for (u32 s = 0; s < size / 2; ++s) {
            const f64 rise = sin((s + 0.5) / size * kPiF64);
            m_slopes[i][s] = static_cast<f32>(sin(kHalfPiF64 * rise * rise));
        }
    }
    for (u32 c = 0; c < m_channels; ++c) m_spectrum[c].resize(m_blocks[1] / 2), m_last[c].resize(m_blocks[1] / 2);
    m_wave.resize(m_blocks[1]);
    m_together.resize(m_blocks[1] / 2 * m_channels);
    return true;
}

void Decoder::readComments(Span<const u8> packet) {
    const u8* p = packet.data();
    const usize size = packet.size();
    usize at = 7;
    if (at + 4 > size) return;
    at += 4 + static_cast<usize>(read32(p + at));
    if (at + 4 > size) return;
    const u32 count = read32(p + at);
    at += 4;
    u64 start = 0, length = 0, end = 0;
    for (u32 i = 0; i < count && at + 4 <= size; ++i) {
        const usize bytes = read32(p + at);
        at += 4;
        if (bytes > size - at) return;
        const auto number = [&](const char* name, u32 nameLength, u64& value) {
            if (bytes <= nameLength || bytes > nameLength + 12u) return;
            for (u32 c = 0; c < nameLength; ++c) {
                const u8 letter = p[at + c];
                if ((letter >= 'a' && letter <= 'z' ? letter - 32 : letter) != name[c]) return;
            }
            u64 read = 0;
            for (usize c = nameLength; c < bytes; ++c) {
                const u8 digit = p[at + c];
                if (digit < '0' || digit > '9') return;
                read = read * 10 + (digit - '0');
            }
            value = read;
        };
        number("LOOPSTART=", 10, start);
        number("LOOPLENGTH=", 11, length);
        number("LOOPEND=", 8, end);
        at += bytes;
    }
    if (length > 0) end = start + length;
    if (end > start) out.loopStart = start, out.loopEnd = end;
}

const char* Decoder::readFloor(Bits& bits) {
    if (bits.take(16) != 1) return "the Vorbis file has a floor of type 0, which is not supported";
    constexpr const char* kDamaged = "the setup of the Vorbis file is damaged";
    Floor& f = m_floors.emplace();
    f.partitions.resize(bits.take(5));
    u32 classes = 0;
    for (u8& partition : f.partitions) {
        partition = static_cast<u8>(bits.take(4));
        classes = max(classes, partition + 1u);
    }
    for (u32 i = 0; i < classes; ++i) {
        Floor::Class& c = f.classes[i];
        c.dimensions = bits.take(3) + 1;
        c.subBits = bits.take(2);
        if (c.subBits > 0) c.master = bits.take(8);
        if (c.master >= m_books.size()) return kDamaged;
        for (u32 s = 0; s < (1u << c.subBits); ++s) {
            c.books[s] = static_cast<i32>(bits.take(8)) - 1;
            if (c.books[s] >= static_cast<i32>(m_books.size())) return kDamaged;
        }
    }
    f.multiplier = bits.take(2) + 1;
    const u32 range = bits.take(4);
    f.x[0] = 0;
    f.x[1] = static_cast<u16>(1u << range);
    for (const u8 partition : f.partitions) {
        for (u32 d = 0; d < f.classes[partition].dimensions; ++d) f.x[f.points++] = static_cast<u16>(bits.take(range)); // 31 * 8 + 2 at most
    }
    if (bits.ended) return kDamaged;
    for (u32 i = 0; i < f.points; ++i) {
        u32 j = i;
        for (; j > 0 && f.x[f.sorted[j - 1]] > f.x[i]; --j) f.sorted[j] = f.sorted[j - 1];
        f.sorted[j] = static_cast<u8>(i);
    }
    for (u32 i = 1; i < f.points; ++i) {
        if (f.x[f.sorted[i]] == f.x[f.sorted[i - 1]]) return kDamaged;
    }
    for (u32 i = 2; i < f.points; ++i) { // the neighbors among the points before
        u32 low = 0, high = 1;
        for (u32 j = 0; j < i; ++j) {
            if (f.x[j] < f.x[i] && f.x[j] > f.x[low]) low = j;
            if (f.x[j] > f.x[i] && f.x[j] < f.x[high]) high = j;
        }
        f.low[i] = static_cast<u8>(low);
        f.high[i] = static_cast<u8>(high);
    }
    return nullptr;
}

const char* Decoder::readResidue(Bits& bits) {
    constexpr const char* kDamaged = "the setup of the Vorbis file is damaged";
    Residue& r = m_residues.emplace();
    r.type = bits.take(16);
    r.begin = bits.take(24);
    r.end = bits.take(24);
    r.partition = bits.take(24) + 1;
    r.classes = bits.take(6) + 1;
    r.book = bits.take(8);
    if (bits.ended || r.type > 2 || r.end < r.begin || r.book >= m_books.size()) return kDamaged;
    u32 cascade[64];
    for (u32 c = 0; c < r.classes; ++c) {
        cascade[c] = bits.take(3);
        if (bits.flag()) cascade[c] |= bits.take(5) << 3;
    }
    for (u32 c = 0; c < r.classes; ++c) {
        for (u32 pass = 0; pass < 8; ++pass) {
            r.books[c][pass] = -1;
            if (!(cascade[c] >> pass & 1)) continue;
            const u32 book = bits.take(8);
            if (book >= m_books.size() || m_books[book].vectors.empty() || r.partition % m_books[book].dimensions != 0) return kDamaged;
            r.books[c][pass] = static_cast<i16>(book);
        }
    }
    return nullptr;
}

const char* Decoder::readMapping(Bits& bits) {
    constexpr const char* kDamaged = "the setup of the Vorbis file is damaged";
    Mapping& m = m_mappings.emplace();
    if (bits.take(16) != 0) return kDamaged;
    m.submaps = bits.flag() ? bits.take(4) + 1 : 1;
    if (bits.flag()) {
        const u32 width = bitWidth(m_channels - 1);
        m.coupling.resize(bits.take(8) + 1);
        for (Mapping::Step& step : m.coupling) {
            step.magnitude = static_cast<u8>(bits.take(width));
            step.angle = static_cast<u8>(bits.take(width));
            if (step.magnitude == step.angle || step.magnitude >= m_channels || step.angle >= m_channels) return kDamaged;
        }
    }
    if (bits.take(2) != 0) return kDamaged;
    for (u32 c = 0; m.submaps > 1 && c < m_channels; ++c) {
        m.mux[c] = static_cast<u8>(bits.take(4));
        if (m.mux[c] >= m.submaps) return kDamaged;
    }
    for (u32 s = 0; s < m.submaps; ++s) {
        bits.take(8);
        m.floors[s] = static_cast<u8>(bits.take(8));
        m.residues[s] = static_cast<u8>(bits.take(8));
        if (m.floors[s] >= m_floors.size() || m.residues[s] >= m_residues.size()) return kDamaged;
    }
    return nullptr;
}

const char* Decoder::readSetup(Span<const u8> packet) {
    constexpr const char* kDamaged = "the setup of the Vorbis file is damaged";
    Bits bits(packet.data() + 7, static_cast<u32>(packet.size() - 7));
    const u32 books = bits.take(8) + 1;
    for (u32 i = 0; i < books; ++i) {
        if (!m_books.emplace().read(bits)) return kDamaged;
    }
    for (u32 i = bits.take(6) + 1; i > 0; --i) {
        if (bits.take(16) != 0) return kDamaged;
    }
    for (u32 i = bits.take(6) + 1; i > 0; --i) {
        if (const char* error = readFloor(bits)) return error;
    }
    for (u32 i = bits.take(6) + 1; i > 0; --i) {
        if (const char* error = readResidue(bits)) return error;
    }
    for (u32 i = bits.take(6) + 1; i > 0; --i) {
        if (const char* error = readMapping(bits)) return error;
    }
    for (u32 i = bits.take(6) + 1; i > 0; --i) {
        Mode& mode = m_modes.emplace();
        mode.isLong = bits.flag();
        if (bits.take(32) != 0) return kDamaged;
        mode.mapping = bits.take(8);
        if (mode.mapping >= m_mappings.size()) return kDamaged;
    }
    return bits.flag() ? nullptr : kDamaged;
}

bool Decoder::decodeFloor(Bits& bits, const Floor& f, u16* y) const {
    static constexpr u32 kRanges[] = {256, 128, 86, 64};
    if (!bits.flag()) return false;
    const u32 width = bitWidth(kRanges[f.multiplier - 1] - 1);
    y[0] = static_cast<u16>(bits.take(width));
    y[1] = static_cast<u16>(bits.take(width));
    u32 at = 2;
    for (const u8 partition : f.partitions) {
        const Floor::Class& c = f.classes[partition];
        u32 value = 0;
        if (c.subBits > 0) value = static_cast<u32>(m_books[c.master].decode(bits));
        for (u32 d = 0; d < c.dimensions && !bits.ended; ++d) {
            const i32 book = c.books[value & ((1u << c.subBits) - 1)];
            value >>= c.subBits;
            y[at++] = book < 0 ? u16{0} : static_cast<u16>(m_books[static_cast<u32>(book)].decode(bits));
        }
    }
    return !bits.ended;
}

void Decoder::applyFloor(const Floor& f, u16* y, f32* spectrum, u32 count) const {
    static constexpr i32 kRanges[] = {256, 128, 86, 64};
    const i32 range = kRanges[f.multiplier - 1];
    bool used[Floor::kMaxPoints] = {true, true};
    i32 heights[Floor::kMaxPoints];
    heights[0] = y[0], heights[1] = y[1];
    for (u32 i = 2; i < f.points; ++i) {
        const u32 low = f.low[i], high = f.high[i];
        const i32 dy = heights[high] - heights[low], way = abs(dy) * (f.x[i] - f.x[low]) / (f.x[high] - f.x[low]);
        const i32 guess = dy < 0 ? heights[low] - way : heights[low] + way, value = y[i];
        const i32 above = range - guess, below = guess;
        heights[i] = guess;
        if (value == 0) continue;
        used[low] = used[high] = used[i] = true;
        if (value >= 2 * min(above, below)) {
            heights[i] = above > below ? value - below + guess : guess - value + above - 1;
        } else {
            heights[i] = value & 1 ? guess - (value + 1) / 2 : guess + value / 2;
        }
    }
    // Lines from point to point, on a scale in decibels
    const auto loudness = [&](i32 height) { return m_loudness[clamp(height, 0, 255)]; };
    i32 x0 = 0, y0 = heights[0] * static_cast<i32>(f.multiplier);
    const i32 end = static_cast<i32>(count);
    for (u32 i = 1; i < f.points && x0 < end; ++i) {
        const u32 point = f.sorted[i];
        if (!used[point]) continue;
        const i32 x1 = f.x[point], y1 = heights[point] * static_cast<i32>(f.multiplier);
        const i32 dx = x1 - x0, dy = y1 - y0, base = dy / dx, step = dy < 0 ? base - 1 : base + 1, rest = abs(dy) - abs(base) * dx;
        i32 height = y0, error = 0;
        for (i32 x = x0; x < min(x1, end); ++x) {
            spectrum[x] *= loudness(height);
            error += rest;
            if (error >= dx) {
                error -= dx;
                height += step;
            } else {
                height += base;
            }
        }
        x0 = x1, y0 = y1;
    }
    for (i32 x = x0; x < end; ++x) spectrum[x] *= loudness(y0);
}

// Adds to the spectra of the channels.
void Decoder::decodeResidue(Bits& bits, const Residue& r, const u8* channels, const bool* wanted, u32 count, u32 size) {
    f32* targets[kMaxChannels];
    bool decode[kMaxChannels];
    u32 vectors = count, length = size;
    bool any = false;
    for (u32 c = 0; c < count; ++c) {
        targets[c] = m_spectrum[channels[c]].data();
        decode[c] = wanted[c];
        any |= wanted[c];
    }
    if (!any) return;
    if (r.type == 2) { // all channels in one vector, by turns
        vectors = 1;
        length = size * count;
        targets[0] = m_together.data();
        decode[0] = true;
        zeroMemory(targets[0], sizeof(f32) * length);
    }
    const u32 begin = min(r.begin, length), end = min(r.end, length), partitions = (end - begin) / r.partition;
    const Codebook& classBook = m_books[r.book];
    const u32 words = classBook.dimensions;
    if (m_classes.size() < (partitions + words) * vectors) m_classes.resize((partitions + words) * vectors);
    for (u32 pass = 0; pass < 8 && !bits.ended; ++pass) {
        for (u32 p = 0; p < partitions && !bits.ended;) {
            for (u32 v = 0; pass == 0 && v < vectors; ++v) {
                if (!decode[v]) continue;
                const i32 entry = classBook.decode(bits);
                if (entry < 0) break;
                u32 rest = static_cast<u32>(entry);
                for (u32 w = words; w-- > 0; rest /= r.classes) m_classes[v * (partitions + words) + p + w] = static_cast<u8>(rest % r.classes);
            }
            for (u32 w = 0; w < words && p < partitions && !bits.ended; ++w, ++p) {
                for (u32 v = 0; v < vectors && !bits.ended; ++v) {
                    if (!decode[v]) continue;
                    const i32 index = r.books[m_classes[v * (partitions + words) + p]][pass];
                    if (index < 0) continue;
                    const Codebook& book = m_books[static_cast<u32>(index)];
                    f32* to = targets[v] + begin + static_cast<usize>(p) * r.partition;
                    const u32 steps = r.partition / book.dimensions;
                    for (u32 s = 0; s < steps; ++s) {
                        const i32 entry = book.decode(bits);
                        if (entry < 0) break;
                        const f32* from = book.vectors.data() + static_cast<usize>(static_cast<u32>(entry)) * book.dimensions;
                        if (r.type == 0) {
                            for (u32 d = 0; d < book.dimensions; ++d) to[s + d * steps] += from[d];
                        } else {
                            for (u32 d = 0; d < book.dimensions; ++d) to[s * book.dimensions + d] += from[d];
                        }
                    }
                }
            }
        }
    }
    if (r.type == 2) {
        for (u32 c = 0; c < count; ++c) {
            f32* to = m_spectrum[channels[c]].data();
            for (u32 i = 0; i < size; ++i) to[i] = m_together[i * count + c];
        }
    }
}

void Decoder::readAudio(Span<const u8> packet) {
    Bits bits(packet.data(), static_cast<u32>(packet.size()));
    if (packet.size() == 0 || bits.flag()) return;
    const u32 index = bits.take(bitWidth(m_modes.size() - 1));
    if (index >= m_modes.size()) return;
    const Mode& mode = m_modes[index];
    const Mapping& mapping = m_mappings[mode.mapping];
    const u32 size = m_blocks[mode.isLong], half = size / 2;
    const bool longBefore = !mode.isLong || bits.flag(), longAfter = !mode.isLong || bits.flag();
    if (bits.ended) return;

    u16 heights[kMaxChannels][Floor::kMaxPoints];
    bool hasFloor[kMaxChannels] = {}, wanted[kMaxChannels] = {};
    for (u32 c = 0; c < m_channels; ++c) {
        const bool before = bits.ended;
        hasFloor[c] = wanted[c] = !before && decodeFloor(bits, m_floors[mapping.floors[mapping.mux[c]]], heights[c]);
        zeroMemory(m_spectrum[c].data(), sizeof(f32) * half);
    }
    for (const Mapping::Step& step : mapping.coupling) {
        if (wanted[step.magnitude] || wanted[step.angle]) wanted[step.magnitude] = wanted[step.angle] = true;
    }
    for (u32 s = 0; s < mapping.submaps && !bits.ended; ++s) {
        u8 channels[kMaxChannels];
        bool decode[kMaxChannels];
        u32 count = 0;
        for (u32 c = 0; c < m_channels; ++c) {
            if (mapping.mux[c] != s) continue;
            channels[count] = static_cast<u8>(c);
            decode[count++] = wanted[c];
        }
        decodeResidue(bits, m_residues[mapping.residues[s]], channels, decode, count, half);
    }
    for (u32 i = mapping.coupling.size(); i-- > 0;) {
        f32 *m = m_spectrum[mapping.coupling[i].magnitude].data(), *a = m_spectrum[mapping.coupling[i].angle].data();
        for (u32 k = 0; k < half; ++k) {
            const f32 magnitude = m[k], angle = a[k], other = (magnitude > 0.0f) == (angle > 0.0f) ? magnitude - angle : magnitude + angle;
            if (angle > 0.0f) {
                a[k] = other;
            } else {
                a[k] = magnitude;
                m[k] = other;
            }
        }
    }

    // Each block overlaps the one before: from the middle of that one to the middle of this one.
    const u32 frames = m_lastSize == 0 ? 0 : m_lastSize / 4 + size / 4, first = out.samples.size();
    out.samples.resize(first + frames * m_outChannels);
    if (m_outChannels != m_channels && frames > 0) zeroMemory(out.samples.data() + first, sizeof(i16) * frames * m_outChannels);
    const Array<f32>&rise = m_slopes[mode.isLong && longBefore], &fall = m_slopes[mode.isLong && longAfter];
    for (u32 c = 0; c < m_channels; ++c) {
        f32* wave = m_wave.data();
        if (hasFloor[c]) {
            applyFloor(m_floors[mapping.floors[mapping.mux[c]]], heights[c], m_spectrum[c].data(), half);
            m_transforms[mode.isLong].run(m_spectrum[c].data(), wave);
            const u32 riseAt = size / 4 - rise.size() / 2, fallAt = size - size / 4 - fall.size() / 2;
            for (u32 i = 0; i < riseAt; ++i) wave[i] = 0.0f;
            for (u32 i = 0; i < rise.size(); ++i) wave[riseAt + i] *= rise[i];
            for (u32 i = 0; i < fall.size(); ++i) wave[fallAt + i] *= fall[fall.size() - 1 - i];
            for (u32 i = fallAt + fall.size(); i < size; ++i) wave[i] = 0.0f;
        } else {
            zeroMemory(wave, sizeof(f32) * size);
        }
        f32* last = m_last[c].data();
        if (frames > 0) {
            const i32 shift = static_cast<i32>(size / 4) - static_cast<i32>(m_lastSize / 4);
            for (u32 to = 0; to < m_outChannels; ++to) {
                if (kOrder[m_channels - 1][to] != c) continue;
                i16* samples = out.samples.data() + first + to;
                for (u32 i = 0; i < frames; ++i) {
                    const i32 at = static_cast<i32>(i) + shift;
                    const f32 value = (i < m_lastSize / 2 ? last[i] : 0.0f) + (at >= 0 ? wave[at] : 0.0f);
                    // (Damaged files can have numbers that are none.)
                    samples[i * m_outChannels] = value == value ? static_cast<i16>(roundEven(clamp(value * 32768.0f, -32768.0f, 32767.0f))) : i16{0};
                }
            }
        }
        copyMemory(last, wave + half, sizeof(f32) * half);
    }
    m_lastSize = size;
}

struct Page {
    u8 flags = 0; // 1: goes on with a packet, 2: first of a stream, 4: last
    u64 position = 0;
    u32 serial = 0, segments = 0, bytes = 0; // of the whole page
    const u8 *lacing = nullptr, *data = nullptr;
};

bool readPage(const u8* p, usize size, Page& page) {
    if (size < 27 || !matches(p, "OggS", 4) || p[4] != 0) return false;
    page.flags = p[5];
    page.position = read64(p + 6);
    page.serial = read32(p + 14);
    page.segments = p[26];
    page.lacing = p + 27;
    page.data = page.lacing + page.segments;
    if (size < 27u + page.segments) return false;
    page.bytes = 27 + page.segments;
    for (u32 i = 0; i < page.segments; ++i) page.bytes += page.lacing[i];
    if (size < page.bytes) return false;
    static constexpr auto kTable = [] {
        struct {
            u32 v[256];
        } t{};
        for (u32 i = 0; i < 256; ++i) {
            u32 r = i << 24;
            for (u32 b = 0; b < 8; ++b) r = r << 1 ^ (r >> 31 ? 0x04C11DB7u : 0u);
            t.v[i] = r;
        }
        return t;
    }();
    u32 sum = 0;
    for (u32 i = 0; i < page.bytes; ++i) sum = sum << 8 ^ kTable.v[sum >> 24 ^ (i >= 22 && i < 26 ? 0u : p[i])];
    return sum == read32(p + 22);
}

bool isIdentity(const Page& page) { return page.segments > 0 && page.lacing[0] == 30 && matches(page.data, "\x01vorbis", 7); }

} // namespace

bool isVorbis(Span<const u8> file) {
    // Streams of other kinds may begin first
    for (usize at = 0; at < file.size();) {
        Page page;
        if (!readPage(file.data() + at, file.size() - at, page) || !(page.flags & 2)) return false;
        if (isIdentity(page)) return true;
        at += page.bytes;
    }
    return false;
}

bool decodeVorbis(Span<const u8> file, DecodedSound& out, String* error) {
    out = DecodedSound();
    const auto fail = [&](const char* message) {
        if (error) *error = String(message);
        return false;
    };
    UniquePtr<Decoder> decoder = makeUnique<Decoder>(out);
    Array<u8> packet;
    u32 serial = 0, packets = 0;
    bool found = false, partial = false, last = false;
    u64 begin = 0, end = 0; // by the pages' positions
    bool positioned = false;
    for (usize at = 0; at < file.size() && !last;) {
        Page page;
        if (!readPage(file.data() + at, file.size() - at, page)) { // damaged: on to the next one
            ++at;
            partial = false;
            continue;
        }
        at += page.bytes;
        if (!found) {
            if (!(page.flags & 2) || !isIdentity(page)) continue;
            found = true;
            serial = page.serial;
        } else if (page.serial != serial) {
            continue;
        }
        const u8* data = page.data;
        bool skipping = (page.flags & 1) && !partial; // its beginning is lost
        if (!(page.flags & 1)) packet.clear();
        for (u32 s = 0; s < page.segments; ++s) {
            const u32 bytes = page.lacing[s], size = packet.size();
            packet.resize(size + bytes);
            if (bytes > 0) copyMemory(packet.data() + size, data, bytes);
            data += bytes;
            partial = bytes == 255;
            if (partial) continue;
            if (!skipping) {
                const u8 kind = packets < 3 ? static_cast<u8>(packets * 2 + 1) : u8{0};
                if (kind != 0 && (packet.size() < 8 || packet[0] != kind || !matches(packet.data() + 1, "vorbis", 6))) return fail("the headers of the Vorbis file are damaged");
                if (packets == 0) {
                    if (!decoder->readIdentity(packet)) return fail("the Vorbis file has an invalid header");
                } else if (packets == 1) {
                    decoder->readComments(packet);
                } else if (packets == 2) {
                    if (const char* problem = decoder->readSetup(packet)) return fail(problem);
                } else {
                    decoder->readAudio(packet);
                }
                ++packets;
            }
            skipping = false;
            packet.clear();
            if (out.samples.size() > kMaxDecodedSamples) return fail("the Vorbis file is too long");
        }
        last = (page.flags & 4) != 0;
        if (packets > 3 && page.position != ~0ull) {
            const u64 have = decoder->frames();
            if (!positioned && !last && page.position < have) begin = have - page.position; // starts with frames to be left out
            positioned = true;
            end = page.position + begin;
        }
    }
    if (packets < 3) return fail(found ? "the headers of the Vorbis file are incomplete" : "not an Ogg Vorbis file");
    const u32 channels = decoder->outChannels();
    const u64 frames = min(decoder->frames(), positioned && last ? end : decoder->frames());
    if (frames <= begin) return fail("the Vorbis file has no samples");
    const u32 count = static_cast<u32>(frames - begin) * channels;
    if (begin > 0) moveMemory(out.samples.data(), out.samples.data() + static_cast<usize>(begin) * channels, sizeof(i16) * count);
    out.samples.resize(count);
    return true;
}

} // namespace nt::audio
