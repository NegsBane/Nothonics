#include "TestJpegs.h"

#include <Nothonics/Asset/Image.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::asset;

namespace {

// --- A JPEG writer that takes coefficients and can spread them over progressive scans ------------------

struct Plane {
    u32 h, v;            // sampling factors
    u32 wide, high;      // blocks that hold samples
    u32 padded;          // blocks per row
    Array<i16> values;   // 64 per block, in zigzag order
    const i16* block(u32 x, u32 y) const { return values.data() + (y * padded + x) * 64; }
};

class JpegWriter {
public:
    static constexpr u32 kWidth = 35, kHeight = 27, kMcusWide = 3, kMcusHigh = 2;

    JpegWriter() {
        const u32 factors[] = {2, 1, 1};
        Pcg32 random(7);
        for (u32 i = 0; i < 3; ++i) {
            Plane& p = m_planes[i];
            p.h = p.v = factors[i];
            p.wide = ((kWidth * p.h + 1) / 2 + 7) / 8;
            p.high = ((kHeight * p.v + 1) / 2 + 7) / 8;
            p.padded = kMcusWide * p.h;
            p.values.resize(p.padded * kMcusHigh * p.v * 64);
            __builtin_memset(p.values.data(), 0, p.values.size() * sizeof(i16));
            for (u32 b = 0; b < p.values.size(); b += 64) {
                p.values[b] = static_cast<i16>(random.nextU32() % 400) - 200;
                if (b % 192 == 0) continue; // blocks without detail make end-of-band runs
                for (u32 n = 0; n < 12; ++n) {
                    const u32 k = 1 + random.nextU32() % (n < 6 ? 8 : 63);
                    p.values[b + k] = static_cast<i16>(static_cast<i32>(random.nextU32() % 31) - 15);
                }
            }
        }
    }

    Array<u8> baseline(u32 restartInterval) {
        begin(0xC0, restartInterval);
        beginScan(3, 0, 0, 63, 0, 0);
        interleaved(restartInterval, [&](Plane& p, u32 c, const i16* block) {
            putDc(block[0], c);
            NT_UNUSED(p);
            u32 run = 0;
            for (u32 k = 1; k < 64; ++k) {
                if (block[k] == 0) {
                    ++run;
                    continue;
                }
                for (; run > 15; run -= 16) symbol(0xF0);
                const u32 size = bitLength(block[k]);
                symbol((run << 4) | size);
                magnitude(block[k], size);
                run = 0;
            }
            if (run > 0) symbol(0);
        });
        return end();
    }

    Array<u8> progressive(u32 restartInterval) {
        begin(0xC2, restartInterval);
        beginScan(3, 0, 0, 0, 0, 1);
        interleaved(restartInterval, [&](Plane&, u32 c, const i16* block) { putDc(block[0] >> 1, c); });
        for (u32 c = 0; c < 3; ++c) {
            acFirst(c, 1, 5, 2, restartInterval);
            acFirst(c, 6, 63, 2, restartInterval);
            acRefine(c, 1, 63, 1, restartInterval);
        }
        beginScan(3, 0, 0, 0, 1, 0);
        interleaved(restartInterval, [&](Plane&, u32, const i16* block) { bits(static_cast<u32>(block[0]) & 1, 1); });
        for (u32 c = 0; c < 3; ++c) acRefine(c, 1, 63, 0, restartInterval);
        return end();
    }

private:
    static u32 bitLength(i32 v) { return v == 0 ? 0 : 32 - static_cast<u32>(__builtin_clz(static_cast<u32>(abs(v)))); }
    void byte(u32 v) { m_out.push(static_cast<u8>(v)); }
    void word(u32 v) { byte(v >> 8), byte(v & 255); }
    void bits(u32 value, u32 count) {
        for (u32 i = count; i-- > 0;) {
            m_bits = (m_bits << 1) | ((value >> i) & 1);
            if (++m_count < 8) continue;
            byte(m_bits);
            if (m_bits == 0xFF) byte(0);
            m_bits = m_count = 0;
        }
    }
    void flushBits() {
        while (m_count != 0) bits(1, 1);
    }
    // One code for every table: 254 symbols of 8 bits, two of 9.
    void symbol(u32 s) { s < 254 ? bits(s, 8) : bits(508 + s - 254, 9); }
    void magnitude(i32 v, u32 size) { bits(static_cast<u32>(v < 0 ? v - 1 : v) & ((1u << size) - 1), size); }
    void putDc(i32 value, u32 c) {
        const i32 difference = value - m_prediction[c];
        m_prediction[c] = value;
        symbol(bitLength(difference));
        magnitude(difference, bitLength(difference));
    }

    void begin(u32 frame, u32 restartInterval) {
        m_out.clear();
        word(0xFFD8);
        word(0xFFDB), word(67), byte(0);
        for (u32 i = 0; i < 64; ++i) byte(3 + i / 8);
        word(0xFF00 | frame), word(17), byte(8), word(kHeight), word(kWidth), byte(3);
        for (u32 c = 0; c < 3; ++c) byte(c + 1), byte(m_planes[c].h << 4 | m_planes[c].v), byte(0);
        for (u32 kind = 0; kind < 2; ++kind) {
            word(0xFFC4), word(2 + 17 + 256), byte(kind << 4);
            for (u32 length = 1; length <= 16; ++length) byte(length == 8 ? 254 : length == 9 ? 2 : 0);
            for (u32 s = 0; s < 256; ++s) byte(s);
        }
        if (restartInterval) word(0xFFDD), word(4), word(restartInterval);
    }
    Array<u8> end() {
        word(0xFFD9);
        return m_out;
    }
    void beginScan(u32 count, u32 component, u32 first, u32 last, u32 high, u32 low) {
        word(0xFFDA), word(6 + count * 2), byte(count);
        for (u32 c = 0; c < count; ++c) byte(component + c + 1), byte(0);
        byte(first), byte(last), byte(high << 4 | low);
        m_prediction[0] = m_prediction[1] = m_prediction[2] = 0;
        m_restarts = 0;
    }
    void restartAt(u32 unit, u32 interval) {
        if (interval == 0 || unit == 0 || unit % interval != 0) return;
        endRun();
        flushBits();
        word(0xFFD0 | (m_restarts++ & 7));
        m_prediction[0] = m_prediction[1] = m_prediction[2] = 0;
    }
    template <typename F>
    void interleaved(u32 interval, F&& write) {
        for (u32 mcu = 0; mcu < kMcusWide * kMcusHigh; ++mcu) {
            restartAt(mcu, interval);
            for (u32 c = 0; c < 3; ++c) {
                Plane& p = m_planes[c];
                for (u32 v = 0; v < p.v; ++v)
                    for (u32 h = 0; h < p.h; ++h) write(p, c, p.block(mcu % kMcusWide * p.h + h, mcu / kMcusWide * p.v + v));
            }
        }
        flushBits();
    }

    // Ends the run of blocks without further coefficients, and writes the refinements it held back.
    void endRun() {
        if (m_run > 0) {
            const u32 size = bitLength(static_cast<i32>(m_run)) - 1;
            symbol(size << 4);
            bits(m_run & ((1u << size) - 1), size);
        }
        for (u8 b : m_held) bits(b, 1);
        m_held.clear();
        m_run = 0;
    }
    void acFirst(u32 c, u32 first, u32 last, u32 low, u32 interval) {
        const Plane& p = m_planes[c];
        beginScan(1, c, first, last, 0, low);
        for (u32 unit = 0; unit < p.wide * p.high; ++unit) {
            restartAt(unit, interval);
            const i16* block = p.block(unit % p.wide, unit / p.wide);
            u32 run = 0;
            for (u32 k = first; k <= last; ++k) {
                const i32 value = block[k] < 0 ? -(-block[k] >> low) : block[k] >> low;
                if (value == 0) {
                    ++run;
                    continue;
                }
                endRun();
                for (; run > 15; run -= 16) symbol(0xF0);
                symbol((run << 4) | bitLength(value));
                magnitude(value, bitLength(value));
                run = 0;
            }
            if (run > 0) ++m_run;
        }
        endRun();
        flushBits();
    }
    void acRefine(u32 c, u32 first, u32 last, u32 low, u32 interval) {
        const Plane& p = m_planes[c];
        beginScan(1, c, first, last, low + 1, low);
        for (u32 unit = 0; unit < p.wide * p.high; ++unit) {
            restartAt(unit, interval);
            const i16* block = p.block(unit % p.wide, unit / p.wide);
            auto shifted = [&](u32 k) { return abs(static_cast<i32>(block[k])) >> low; };
            u32 lastNew = 0, run = 0;
            for (u32 k = first; k <= last; ++k) lastNew = shifted(k) == 1 ? k : lastNew;
            Array<u8> refinements;
            auto writeRefinements = [&] {
                for (u8 b : refinements) bits(b, 1);
                refinements.clear();
            };
            for (u32 k = first; k <= last; ++k) {
                const i32 value = shifted(k);
                if (value == 0) {
                    ++run;
                    continue;
                }
                for (; run > 15 && k <= lastNew; run -= 16) {
                    endRun();
                    symbol(0xF0);
                    writeRefinements();
                }
                if (value > 1) {
                    refinements.push(static_cast<u8>(value & 1));
                    continue;
                }
                endRun();
                symbol((run << 4) | 1);
                bits(block[k] > 0 ? 1 : 0, 1);
                writeRefinements();
                run = 0;
            }
            if (run > 0 || !refinements.empty()) {
                ++m_run;
                for (u8 b : refinements) m_held.push(b);
            }
        }
        endRun();
        flushBits();
    }

    Plane m_planes[3];
    Array<u8> m_out, m_held;
    u32 m_bits = 0, m_count = 0, m_run = 0, m_restarts = 0;
    i32 m_prediction[3] = {};
};

template <typename... Bytes>
Array<u8> bytes(Bytes... values) {
    Array<u8> out;
    (out.push(static_cast<u8>(values)), ...);
    return out;
}
void append(Array<u8>& out, const Array<u8>& more) {
    for (u8 b : more) out.push(b);
}
bool pixelIs(const Image& image, u32 x, u32 y, u32 r, u32 g, u32 b) {
    const u8* p = image.at(x, y);
    return p[0] == r && p[1] == g && p[2] == b;
}

Array<u8> tga(u32 mapType, u32 type, u32 mapCount, u32 mapBits, u32 width, u32 height, u32 bits, u32 descriptor) {
    return bytes(0, mapType, type, 0, 0, mapCount, 0, mapBits, 0, 0, 0, 0, width, 0, height, 0, bits, descriptor);
}
Array<u8> bmp(i32 width, i32 height, u32 bits, u32 compression, u32 colors, u32 extra) {
    Array<u8> out = bytes('B', 'M', 0, 0, 0, 0, 0, 0, 0, 0, 54 + colors * 4 + extra, 0, 0, 0, 40, 0, 0, 0);
    auto put = [&](u32 v) { append(out, bytes(v & 255, (v >> 8) & 255, (v >> 16) & 255, v >> 24)); };
    put(static_cast<u32>(width));
    put(static_cast<u32>(height));
    append(out, bytes(1, 0, bits, 0));
    put(compression);
    for (u32 i = 0; i < 3; ++i) put(0);
    put(colors);
    put(0);
    return out;
}
Array<u8> hdr(const char* size) {
    Array<u8> out;
    const char* const parts[] = {"#?RADIANCE\n# made by a test\nFORMAT=32-bit_rle_rgbe\n\n", size};
    for (const char* text : parts) {
        for (; *text; ++text) out.push(static_cast<u8>(*text));
    }
    return out;
}

} // namespace

NT_TEST(Jpeg, FilesFromAnotherEncoder) {
    Image image;
    NT_REQUIRE(decodeJpeg({kColorJpeg, sizeof(kColorJpeg)}, image));
    NT_REQUIRE(image.width == 40 && image.height == 29 && image.channels == 3);
    i32 worst = 0, sum = 0;
    for (u32 y = 0; y < 29; ++y) {
        for (u32 x = 0; x < 40; ++x) {
            const i32 expected[] = {static_cast<i32>(x * 255 / 39), static_cast<i32>(y * 255 / 28), 255 - static_cast<i32>((x + y) * 255 / 67)};
            for (u32 c = 0; c < 3; ++c) {
                const i32 difference = abs(image.at(x, y)[c] - expected[c]);
                worst = max(worst, difference);
                sum += difference;
            }
        }
    }
    NT_EXPECT(worst <= 16 && sum <= 2 * 40 * 29 * 3); // what the encoder lost
    NT_REQUIRE(decodeJpeg({kGrayJpeg, sizeof(kGrayJpeg)}, image));
    NT_REQUIRE(image.width == 40 && image.height == 29 && image.channels == 1);
    worst = 0;
    for (u32 y = 0; y < 29; ++y)
        for (u32 x = 0; x < 40; ++x) worst = max(worst, abs(*image.at(x, y) - static_cast<i32>(x * 255 / 39)));
    NT_EXPECT(worst <= 3);
}

NT_TEST(Jpeg, WhatIsWrittenCanBeRead) {
    for (u32 round = 0; round < 6; ++round) {
        Image image, again;
        image.width = 37 + round * 16, image.height = 50, image.channels = round % 3 == 2 ? 1 : 3 + round % 2; // not whole blocks
        image.pixels.resize(image.width * image.height * image.channels);
        for (u32 y = 0; y < image.height; ++y) {
            for (u32 x = 0; x < image.width; ++x) {
                for (u32 c = 0; c < image.channels; ++c) image.at(x, y)[c] = static_cast<u8>(c == 0 ? x * 255 / image.width : c == 1 ? y * 5 : 200 - x);
            }
        }
        Array<u8> small, large;
        encodeJpeg(image, 60, true, small), encodeJpeg(image, 95, round < 3, large);
        NT_EXPECT(small.size() < large.size() && large.size() < image.pixels.size());
        NT_REQUIRE(decodeJpeg(small.span(), again) && decodeJpeg(large.span(), again));
        NT_REQUIRE(again.width == image.width && again.height == image.height && again.channels == min(image.channels, 3u));
        u32 worst = 0;
        for (u32 y = 0; y < image.height; ++y) {
            for (u32 x = 0; x < image.width; ++x) {
                for (u32 c = 0; c < again.channels; ++c) worst = max(worst, static_cast<u32>(abs(static_cast<i32>(again.at(x, y)[c]) - static_cast<i32>(image.at(x, y)[c]))));
            }
        }
        NT_EXPECT(worst < 14);
    }
}

NT_TEST(Jpeg, ProgressiveMatchesBaseline) {
    JpegWriter writer;
    Image baseline;
    NT_REQUIRE(decodeJpeg(writer.baseline(0).span(), baseline));
    NT_EXPECT(baseline.width == JpegWriter::kWidth && baseline.height == JpegWriter::kHeight && baseline.channels == 3);
    for (u32 interval = 0; interval < 6; ++interval) {
        const Array<u8> files[] = {writer.baseline(interval), writer.progressive(interval)};
        for (const Array<u8>& file : files) {
            Image image;
            String error;
            NT_REQUIRE(decodeJpeg(file.span(), image, &error));
            NT_REQUIRE(image.pixels.size() == baseline.pixels.size());
            NT_EXPECT(__builtin_memcmp(image.pixels.data(), baseline.pixels.data(), image.pixels.size()) == 0);
        }
    }
}

NT_TEST(Jpeg, DamagedFiles) {
    JpegWriter writer;
    Array<u8> color;
    for (u8 b : kColorJpeg) color.push(b);
    const Array<u8> files[] = {color, writer.baseline(2), writer.progressive(0), writer.progressive(3)};
    for (const Array<u8>& file : files) {
        test::fuzz(file.span(), [](Span<const u8> damaged) {
            Image image;
            decodeJpeg(damaged, image);
        });
    }
    // Cut off in the middle of the picture.
    Image image;
    String error;
    NT_EXPECT(!decodeJpeg({kColorJpeg, sizeof(kColorJpeg) - 60}, image, &error));
    NT_EXPECT(!error.empty() && image.pixels.empty());
}

NT_TEST(Tga, ColorsGrayPalettesAndRuns) {
    Image image;
    // Rows from the bottom, 24 bits.
    Array<u8> file = tga(0, 2, 0, 0, 2, 2, 24, 0);
    append(file, bytes(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12));
    NT_REQUIRE(decodeTga(file.span(), image));
    NT_EXPECT(image.channels == 3 && pixelIs(image, 0, 1, 3, 2, 1) && pixelIs(image, 1, 0, 12, 11, 10));
    // Run-length, 32 bits, rows from the top: three equal pixels across a row's end, then one other.
    file = tga(0, 10, 0, 0, 2, 2, 32, 0x28);
    append(file, bytes(0x82, 10, 20, 30, 40, 0x00, 50, 60, 70, 80));
    NT_REQUIRE(decodeTga(file.span(), image));
    NT_EXPECT(image.channels == 4 && pixelIs(image, 0, 1, 30, 20, 10) && pixelIs(image, 1, 1, 70, 60, 50) && image.at(1, 1)[3] == 80);
    test::fuzz(file.span(), [](Span<const u8> damaged) {
        Image out;
        decodeTga(damaged, out);
    });
    // 16-bit palette.
    file = tga(1, 1, 2, 16, 3, 1, 8, 0x20);
    append(file, bytes(0x00, 0x7C, 0x1F, 0x00, 1, 0, 1));
    NT_REQUIRE(decodeTga(file.span(), image));
    NT_EXPECT(image.channels == 3 && pixelIs(image, 0, 0, 0, 0, 255) && pixelIs(image, 1, 0, 255, 0, 0));
    file[file.size() - 1] = 2; // not in the palette
    NT_EXPECT(!decodeTga(file.span(), image));
    // Gray.
    file = tga(0, 3, 0, 0, 2, 1, 8, 0x20);
    append(file, bytes(17, 99));
    NT_REQUIRE(decodeTga(file.span(), image));
    NT_EXPECT(image.channels == 1 && image.pixels[0] == 17 && image.pixels[1] == 99);
}

NT_TEST(Bmp, DepthsMasksAndRuns) {
    Image image;
    Array<u8> file = bmp(2, -2, 24, 0, 0, 0); // rows from the top, padded to 4 bytes
    append(file, bytes(1, 2, 3, 4, 5, 6, 0, 0, 7, 8, 9, 10, 11, 12, 0, 0));
    NT_REQUIRE(decodeBmp(file.span(), image));
    NT_EXPECT(image.channels == 3 && pixelIs(image, 1, 0, 6, 5, 4) && pixelIs(image, 0, 1, 9, 8, 7));
    file = bmp(3, 1, 1, 0, 2, 0); // one bit per pixel
    append(file, bytes(10, 20, 30, 0, 40, 50, 60, 0, 0b01000000, 0, 0, 0));
    NT_REQUIRE(decodeBmp(file.span(), image));
    NT_EXPECT(pixelIs(image, 0, 0, 30, 20, 10) && pixelIs(image, 1, 0, 60, 50, 40) && pixelIs(image, 2, 0, 30, 20, 10));
    file = bmp(2, 1, 16, 3, 0, 12); // 5-6-5
    append(file, bytes(0x00, 0xF8, 0, 0, 0xE0, 0x07, 0, 0, 0x1F, 0x00, 0, 0, 0x00, 0xF8, 0xE0, 0x07));
    NT_REQUIRE(decodeBmp(file.span(), image));
    NT_EXPECT(image.channels == 3 && pixelIs(image, 0, 0, 255, 0, 0) && pixelIs(image, 1, 0, 0, 255, 0));
    file = bmp(4, 2, 8, 1, 3, 0); // runs, literals and an end-of-line escape
    append(file, bytes(0, 0, 0, 0, 1, 1, 1, 0, 2, 2, 2, 0, 3, 1, 1, 2, 0, 0, 0, 3, 2, 1, 2, 0, 0, 1));
    NT_REQUIRE(decodeBmp(file.span(), image));
    NT_EXPECT(pixelIs(image, 2, 1, 1, 1, 1) && pixelIs(image, 3, 1, 2, 2, 2) && pixelIs(image, 1, 0, 1, 1, 1) && pixelIs(image, 3, 0, 0, 0, 0));
    test::fuzz(file.span(), [](Span<const u8> damaged) {
        Image out;
        decodeBmp(damaged, out);
    });
}

NT_TEST(Hdr, BothRunLengthForms) {
    Image image;
    Array<u8> file = hdr("-Y 1 +X 4\n"); // too narrow for the newer form
    append(file, bytes(128, 64, 32, 129, 1, 1, 1, 2, 128, 128, 128, 136));
    NT_REQUIRE(decodeHdr(file.span(), image));
    NT_REQUIRE(image.width == 4 && image.height == 1 && image.channels == 3 && image.type == SampleType::F32);
    NT_EXPECT_NEAR(image.sample(2, 0, 0), 1.0f, 1e-6f);
    NT_EXPECT_NEAR(image.sample(0, 0, 2), 0.25f, 1e-6f);
    NT_EXPECT_NEAR(image.sample(3, 0, 1), 128.0f, 1e-4f);
    file = hdr("-Y 1 +X 8\n");
    append(file, bytes(2, 2, 0, 8, 136, 128, 136, 64, 8, 1, 2, 3, 4, 5, 6, 7, 8, 136, 130));
    NT_REQUIRE(decodeHdr(file.span(), image));
    NT_EXPECT_NEAR(image.sample(5, 0, 0), 2.0f, 1e-6f);
    NT_EXPECT_NEAR(image.sample(7, 0, 2), 8.0f / 64.0f, 1e-6f);
    test::fuzz(file.span(), [](Span<const u8> damaged) {
        Image out;
        decodeHdr(damaged, out);
    });
}

NT_TEST(Image, RecognizesFormats) {
    Image image;
    image.width = image.height = 1;
    image.channels = 1;
    image.pixels.push(5);
    Array<u8> png;
    encodePng(image, png);
    NT_EXPECT(imageFormat(png.span()) == ImageFormat::Png && decodeImage(png.span(), image));
    NT_EXPECT(imageFormat({kGrayJpeg, sizeof(kGrayJpeg)}) == ImageFormat::Jpeg && decodeImage({kGrayJpeg, sizeof(kGrayJpeg)}, image));
    NT_EXPECT(imageFormat(bmp(1, 1, 24, 0, 0, 0).span()) == ImageFormat::Bmp);
    NT_EXPECT(imageFormat(hdr("").span()) == ImageFormat::Hdr);
    NT_EXPECT(imageFormat(tga(0, 2, 0, 0, 1, 1, 24, 0).span()) == ImageFormat::Tga);
    String error;
    NT_EXPECT(imageFormat({}) == ImageFormat::Unknown && !decodeImage({}, image, &error) && !error.empty());
}
