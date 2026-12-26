#include <Nothonics/Asset/Image.h>
#include <Nothonics/Math/Scalar.h>

// Baseline JPEG (ITU T.81) with the tables that its annex K suggests.

namespace nt::asset {
namespace {

constexpr u8 kOrder[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                           41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                           30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
// In natural order
constexpr u8 kLight[64] = {16, 11, 10, 16, 24, 40, 51, 61, 12, 12, 14, 19, 26, 58, 60, 55, 14, 13, 16, 24, 40, 57, 69, 56, 14, 17, 22, 29, 51, 87, 80, 62,
                           18, 22, 37, 56, 68, 109, 103, 77, 24, 35, 55, 64, 81, 104, 113, 92, 49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99};
constexpr u8 kTone[64] = {17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99, 24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99,
                          99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99};

struct Codes {
    u8 counts[16];
    u32 total;
    u8 values[162];
};
constexpr Codes kCodes[4] = { // DC and AC of the light, DC and AC of the tone
    {{0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0}, 12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
    {{0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D}, 162,
     {0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24,
      0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53,
      0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93,
      0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9,
      0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA}},
    {{0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0}, 12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
    {{0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77}, 162,
     {0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15,
      0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A,
      0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A,
      0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7,
      0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA}},
};

struct Book {
    u16 code[256] = {};
    u8 length[256] = {};
};

struct Bits {
    Array<u8>& out;
    u32 bits = 0, count = 0;
    void put(u32 value, u32 length) {
        bits = bits << length | value, count += length; // at most 7 + 16
        while (count >= 8) {
            const u8 b = static_cast<u8>(bits >> (count - 8));
            out.push(b);
            if (b == 0xFF) out.push(0);
            count -= 8;
        }
        bits &= (1u << count) - 1u;
    }
};

// Of one row or column, scaled as by the definition
void transform(const f32 (&wave)[8][8], const f32* in, u32 step, f32* out) {
    for (u32 k = 0; k < 8; ++k) {
        f32 sum = 0.0f;
        for (u32 i = 0; i < 8; ++i) sum += in[i * step] * wave[k][i];
        out[k * step] = sum;
    }
}

} // namespace

void encodeJpeg(const Image& image, u32 quality, bool halfColor, Array<u8>& out) {
    out.clear();
    if (image.type != SampleType::U8 || image.width == 0 || image.height == 0 || image.width > 0xFFFF || image.height > 0xFFFF) return;
    const bool gray = image.channels < 3;
    quality = clamp(quality, 1u, 100u);
    const u32 scale = quality < 50 ? 5000 / quality : 200 - quality * 2;
    u8 divide[2][64];
    for (u32 i = 0; i < 64; ++i) {
        divide[0][i] = static_cast<u8>(clamp((kLight[i] * scale + 50) / 100, 1u, 255u));
        divide[1][i] = static_cast<u8>(clamp((kTone[i] * scale + 50) / 100, 1u, 255u));
    }
    Book books[4];
    for (u32 b = 0; b < 4; ++b) {
        u32 code = 0, index = 0;
        for (u32 length = 1; length <= 16; ++length, code <<= 1) {
            for (u32 i = 0; i < kCodes[b].counts[length - 1]; ++i, ++code, ++index) books[b].code[kCodes[b].values[index]] = static_cast<u16>(code), books[b].length[kCodes[b].values[index]] = static_cast<u8>(length);
        }
    }
    f32 wave[8][8];
    for (u32 k = 0; k < 8; ++k) {
        for (u32 i = 0; i < 8; ++i) wave[k][i] = cos((static_cast<f32>(i) + 0.5f) * static_cast<f32>(k) * kPi / 8.0f) * (k ? 0.5f : 0.35355339f);
    }

    const auto two = [&](u32 v) { out.push(static_cast<u8>(v >> 8)), out.push(static_cast<u8>(v)); };
    const auto marker = [&](u32 kind, u32 size) { two(0xFF00 | kind), two(size); };
    two(0xFFD8);
    marker(0xE0, 16);
    constexpr u8 kAbout[14] = {'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0};
    for (const u8 b : kAbout) out.push(b);
    const u32 tables = gray ? 1 : 2, planes = gray ? 1 : 3;
    for (u32 t = 0; t < tables; ++t) {
        marker(0xDB, 67);
        out.push(static_cast<u8>(t));
        for (const u8 at : kOrder) out.push(divide[t][at]);
    }
    const u32 step = !gray && halfColor ? 2 : 1; // pixels for each sample of the tone
    marker(0xC0, 8 + 3 * planes);
    out.push(8), two(image.height), two(image.width), out.push(static_cast<u8>(planes));
    for (u32 p = 0; p < planes; ++p) out.push(static_cast<u8>(p + 1)), out.push(p == 0 ? static_cast<u8>(step << 4 | step) : u8(0x11)), out.push(p ? u8(1) : u8(0));
    for (u32 b = 0; b < tables * 2; ++b) {
        marker(0xC4, 19 + kCodes[b].total);
        out.push(static_cast<u8>((b & 1) << 4 | b >> 1));
        for (const u8 count : kCodes[b].counts) out.push(count);
        for (u32 i = 0; i < kCodes[b].total; ++i) out.push(kCodes[b].values[i]);
    }
    marker(0xDA, 6 + 2 * planes);
    out.push(static_cast<u8>(planes));
    for (u32 p = 0; p < planes; ++p) out.push(static_cast<u8>(p + 1)), out.push(p ? u8(0x11) : u8(0x00));
    out.push(0), out.push(63), out.push(0);

    Bits bits{out};
    i32 before[3] = {};
    const auto sample = [&](u32 plane, u32 x, u32 y) {
        const u8* const p = image.at(min(x, image.width - 1), min(y, image.height - 1));
        if (gray) return static_cast<f32>(p[0]) - 128.0f;
        const f32 r = static_cast<f32>(p[0]), g = static_cast<f32>(p[1]), b = static_cast<f32>(p[2]);
        if (plane == 0) return 0.299f * r + 0.587f * g + 0.114f * b - 128.0f;
        return plane == 1 ? -0.168736f * r - 0.331264f * g + 0.5f * b : 0.5f * r - 0.418688f * g - 0.081312f * b;
    };
    const auto block = [&](u32 plane, u32 x0, u32 y0, u32 wide) {
        f32 in[64], rows[64], all[64];
        for (u32 i = 0; i < 64; ++i) {
            f32 sum = 0.0f;
            for (u32 k = 0; k < wide * wide; ++k) sum += sample(plane, x0 + (i % 8) * wide + k % wide, y0 + (i / 8) * wide + k / wide);
            in[i] = sum / static_cast<f32>(wide * wide);
        }
        for (u32 r = 0; r < 8; ++r) transform(wave, in + r * 8, 1, rows + r * 8);
        for (u32 c = 0; c < 8; ++c) transform(wave, rows + c, 8, all + c);
        const u32 kind = plane ? 1 : 0;
        i32 values[64];
        for (u32 i = 0; i < 64; ++i) {
            const f32 v = all[kOrder[i]] / static_cast<f32>(divide[kind][kOrder[i]]);
            values[i] = static_cast<i32>(v < 0.0f ? v - 0.5f : v + 0.5f);
        }
        const auto put = [&](const Book& book, u32 zeros, i32 value) {
            u32 size = 0;
            for (u32 v = static_cast<u32>(abs(value)); v; v >>= 1) ++size;
            const u32 symbol = zeros << 4 | size;
            bits.put(book.code[symbol], book.length[symbol]);
            if (size) bits.put(static_cast<u32>(value < 0 ? value + (1 << size) - 1 : value), size);
        };
        put(books[kind * 2], 0, values[0] - before[plane]);
        before[plane] = values[0];
        const Book& book = books[kind * 2 + 1];
        u32 zeros = 0;
        for (u32 i = 1; i < 64; ++i) {
            if (values[i] == 0) {
                ++zeros;
                continue;
            }
            for (; zeros > 15; zeros -= 16) bits.put(book.code[0xF0], book.length[0xF0]);
            put(book, zeros, clamp(values[i], -1023, 1023));
            zeros = 0;
        }
        if (zeros) bits.put(book.code[0], book.length[0]);
    };
    const u32 size = 8 * step;
    for (u32 y = 0; y < image.height; y += size) {
        for (u32 x = 0; x < image.width; x += size) {
            for (u32 k = 0; k < step * step; ++k) block(0, x + k % step * 8, y + k / step * 8, 1);
            for (u32 p = 1; p < planes; ++p) block(p, x, y, step);
        }
    }
    if (bits.count) bits.put((1u << (8 - bits.count)) - 1u, 8 - bits.count);
    two(0xFFD9);
}

} // namespace nt::asset
