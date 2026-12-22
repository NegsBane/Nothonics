#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::asset;

namespace {

Image testImage(u32 width, u32 height, u32 channels, SampleType type) {
    Image image;
    image.width = width;
    image.height = height;
    image.channels = channels;
    image.type = type;
    image.pixels.resize(width * height * image.pixelSize());
    Pcg32 random(width * 31 + channels);
    for (u32 i = 0; i < image.pixels.size(); ++i) image.pixels[i] = static_cast<u8>((i * 3) + (random.nextU32() % 9));
    return image;
}

void put32(Array<u8>& out, u32 v) { out.pushAll(static_cast<u8>(v >> 24), static_cast<u8>(v >> 16), static_cast<u8>(v >> 8), static_cast<u8>(v)); }
void chunk(Array<u8>& out, const char* type, Span<const u8> body) {
    put32(out, static_cast<u32>(body.size()));
    const u32 start = out.size();
    for (u32 i = 0; i < 4; ++i) out.push(static_cast<u8>(type[i]));
    for (u8 b : body) out.push(b);
    put32(out, crc32(out.data() + start, out.size() - start));
}
// A PNG file from its parts; `rows` holds the filter byte and data of every row.
Array<u8> makePng(u32 width, u32 height, u8 depth, u8 colorType, bool interlaced, Span<const u8> rows, Span<const u8> palette = {}, Span<const u8> transparency = {}) {
    Array<u8> out, header, data;
    out.pushAll(u8{0x89}, u8{'P'}, u8{'N'}, u8{'G'}, u8{'\r'}, u8{'\n'}, u8{0x1A}, u8{'\n'});
    put32(header, width);
    put32(header, height);
    header.pushAll(depth, colorType, u8{0}, u8{0}, static_cast<u8>(interlaced ? 1 : 0));
    chunk(out, "IHDR", header.span());
    if (!palette.empty()) chunk(out, "PLTE", palette);
    if (!transparency.empty()) chunk(out, "tRNS", transparency);
    deflateZlib(rows, data);
    chunk(out, "IDAT", data.span());
    chunk(out, "IEND", {});
    return out;
}

} // namespace

NT_TEST(Png, RoundTripsEveryLayout) {
    const CompressionLevel levels[] = {CompressionLevel::Store, CompressionLevel::Fast, CompressionLevel::Default};
    for (u32 channels = 1; channels <= 4; ++channels) {
        const SampleType types[] = {SampleType::U8, SampleType::U16};
        for (SampleType type : types) {
            const Image image = testImage(37, 23, channels, type);
            for (CompressionLevel level : levels) {
                Array<u8> file;
                encodePng(image, file, level);
                Image loaded;
                NT_REQUIRE(decodePng(file.span(), loaded));
                NT_EXPECT(loaded.width == 37 && loaded.height == 23 && loaded.channels == channels && loaded.type == type);
                NT_REQUIRE(loaded.pixels.size() == image.pixels.size());
                NT_EXPECT(__builtin_memcmp(loaded.pixels.data(), image.pixels.data(), image.pixels.size()) == 0);
            }
        }
    }
}

NT_TEST(Png, PalettesSmallDepthsAndTransparency) {
    const u8 palette[] = {255, 0, 0, 0, 255, 0, 0, 0, 255};
    const u8 alpha[] = {128};
    const u8 indexed[] = {0, 0b00011000}; // 2 bits each: 0 1 2 0
    Image image;
    NT_REQUIRE(decodePng(makePng(4, 1, 2, 3, false, indexed, palette).span(), image));
    NT_EXPECT_EQ(image.channels, 3u);
    NT_EXPECT(image.at(1, 0)[1] == 255 && image.at(2, 0)[2] == 255 && image.at(3, 0)[0] == 255);
    NT_REQUIRE(decodePng(makePng(4, 1, 2, 3, false, indexed, palette, alpha).span(), image));
    NT_EXPECT(image.channels == 4 && image.at(0, 0)[3] == 128 && image.at(1, 0)[3] == 255);
    const u8 outside[] = {0, 0b00011100}; // index 3 of a palette of 3
    NT_EXPECT(!decodePng(makePng(4, 1, 2, 3, false, outside, palette).span(), image));

    const u8 bits[] = {0, 0b10100000};
    const u8 key[] = {0, 1}; // the white pixels are transparent
    NT_REQUIRE(decodePng(makePng(3, 1, 1, 0, false, bits, {}, key).span(), image));
    NT_EXPECT(image.channels == 2 && image.at(0, 0)[0] == 255 && image.at(0, 0)[1] == 0 && image.at(1, 0)[0] == 0 && image.at(1, 0)[1] == 255);
}

NT_TEST(Png, Interlaced) {
    // Pixel (x, y) of a 5 x 5 gray image has the value y * 5 + x, stored in the order of the passes.
    const u32 passes[7][4] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};
    Array<u8> rows;
    for (const auto& pass : passes) {
        for (u32 y = pass[1]; y < 5; y += pass[3]) {
            if (pass[0] >= 5) continue;
            rows.push(0);
            for (u32 x = pass[0]; x < 5; x += pass[2]) rows.push(static_cast<u8>(y * 5 + x));
        }
    }
    Image image;
    NT_REQUIRE(decodePng(makePng(5, 5, 8, 0, true, rows.span()).span(), image));
    for (u32 i = 0; i < 25; ++i) NT_EXPECT_EQ(static_cast<u32>(image.pixels[i]), i);
}

NT_TEST(Png, DamagedFiles) {
    const u8 palette[] = {255, 0, 0, 0, 255, 0, 0, 0, 255};
    const u8 indexed[] = {0, 0b00011000};
    Array<u8> files[3];
    encodePng(testImage(16, 9, 4, SampleType::U8), files[0]);
    encodePng(testImage(7, 5, 1, SampleType::U16), files[1], CompressionLevel::Store);
    files[2] = makePng(4, 1, 2, 3, false, indexed, palette);
    for (const Array<u8>& file : files) {
        test::fuzz(file.span(), [](Span<const u8> damaged) {
            Image image;
            decodePng(damaged, image);
        });
    }
    // A header chunk too short for its fields, at the very end of the data.
    const u8 shortHeader[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 1, 'I', 'H', 'D', 'R', 0, 0, 0, 0, 0};
    Image image;
    NT_EXPECT(!decodePng(shortHeader, image));
}

NT_TEST(Image, HalveAndResize) {
    Image checker; // black and white average to half the light, not half the value
    checker.width = checker.height = 4;
    checker.channels = 4;
    for (u32 i = 0; i < 16; ++i) {
        const u8 v = (i + i / 4) % 2 ? 255 : 0;
        checker.pixels.pushAll(v, v, v, v);
    }
    Image out;
    halveImage(checker, true, out);
    NT_EXPECT(out.width == 2 && out.pixels[0] == 188 && out.pixels[3] == 128); // alpha is linear
    halveImage(checker, false, out);
    NT_EXPECT_EQ(static_cast<u32>(out.pixels[0]), 128u);
    resizeImage(checker, 1, 1, false, checker); // into itself
    NT_EXPECT(checker.width == 1 && checker.pixels.size() == 4 && checker.pixels[0] == 128);
    resizeImage(checker, 5, 3, false, checker);
    NT_EXPECT(checker.pixels.size() == 60 && checker.pixels[59] == 128);
}

NT_TEST(Image, Compare) {
    // A white square on gray; moved by a pixel; with a spot; darker by a little.
    const auto picture = [](u32 left, bool spot, u8 gray) {
        Image image;
        image.width = 64, image.height = 32, image.channels = 4;
        image.pixels.resize(64 * 32 * 4);
        for (u32 y = 0; y < 32; ++y) {
            for (u32 x = 0; x < 64; ++x) {
                const bool white = x >= left && x < left + 16 && y >= 8 && y < 24;
                for (u32 c = 0; c < 4; ++c) image.at(x, y)[c] = c == 3 ? static_cast<u8>(x) : white ? 255 : gray;
                if (spot && x >= 40 && x < 48 && y >= 4 && y < 12) image.at(x, y)[1] = 0;
            }
        }
        return image;
    };
    const Image plain = picture(10, false, 100);
    ImageDifference d = compareImages(plain, plain);
    NT_EXPECT(d.mean == 0.0f && d.changed == 0.0f);
    d = compareImages(plain, picture(11, false, 100));
    NT_EXPECT(d.mean > 0.0f && d.changed == 0.0f);
    Image marked;
    d = compareImages(plain, picture(10, true, 100), 24, &marked);
    NT_EXPECT_NEAR(d.changed, 64.0f / 2048.0f, 1e-6f);
    NT_EXPECT(marked.at(44, 8)[0] == 255 && marked.at(44, 8)[1] == 0 && marked.at(60, 8)[0] == 50 && marked.at(60, 8)[1] == 50);
    d = compareImages(plain, picture(10, false, 90));
    NT_EXPECT(d.changed == 0.0f);
    NT_EXPECT_NEAR(d.mean, 10.0f / 255.0f * 0.875f, 1e-4f);
    // Another size or number of colors: nothing alike.
    Image other = plain;
    other.width = 32, other.height = 64;
    NT_EXPECT(compareImages(plain, other).changed == 1.0f);
    other = plain;
    convertImage(other, 1);
    NT_EXPECT(compareImages(plain, other).changed == 1.0f);
}

NT_TEST(Image, Convert) {
    Image image;
    image.width = 1;
    image.height = 1;
    image.channels = 1;
    image.pixels.push(51);
    convertImage(image, 4, SampleType::F32);
    NT_EXPECT_EQ(image.pixels.size(), 16u);
    NT_EXPECT_NEAR(image.sample(0, 0, 2), 0.2f, 1e-6f);
    NT_EXPECT_NEAR(image.sample(0, 0, 3), 1.0f, 1e-6f);
    convertImage(image, 2, SampleType::U8);
    NT_EXPECT(image.pixels[0] == 51 && image.pixels[1] == 255);
}
