#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;
using namespace nt::asset;

namespace {

// Gradients, edges between two colors, noise and changing alpha, in one picture. Not a multiple of 4 pixels.
Image testPicture(u32 width = 126, u32 height = 65) {
    Image image;
    image.width = width;
    image.height = height;
    image.pixels.resize(width * height * 4);
    Pcg32 random(5);
    for (u32 y = 0; y < height; ++y) {
        for (u32 x = 0; x < width; ++x) {
            u8* p = image.at(x, y);
            const f32 u = static_cast<f32>(x) / static_cast<f32>(width), v = static_cast<f32>(y) / static_cast<f32>(height);
            p[0] = static_cast<u8>(255.0f * u);
            p[1] = static_cast<u8>(255.0f * v);
            p[2] = static_cast<u8>(127.0f + 100.0f * sin(u * 9.0f + v * 5.0f));
            p[3] = u > 0.75f ? static_cast<u8>(255.0f * v) : u8{255};
            if (length(Vec2{u - 0.4f, v - 0.5f}) < 0.2f) p[0] = 230, p[1] = 60, p[2] = 20;
            if (v > 0.8f) {
                for (u32 k = 0; k < 3; ++k) p[k] = static_cast<u8>(90 + random.nextU32() % 24);
            }
        }
    }
    return image;
}

// The error of the first channels, in decibels: 30 is visible, 40 hardly.
f32 decibels(const Image& a, const Image& b, u32 first, u32 count) {
    f64 sum = 0.0;
    for (u32 y = 0; y < a.height; ++y) {
        for (u32 x = 0; x < a.width; ++x) {
            for (u32 k = first; k < first + count; ++k) {
                const f64 d = static_cast<f64>(a.at(x, y)[k]) - static_cast<f64>(b.at(x, y)[k]);
                sum += d * d;
            }
        }
    }
    const f64 mean = sum / (static_cast<f64>(a.width) * a.height * count);
    return mean > 0.0 ? 10.0f * log2(static_cast<f32>(65025.0 / mean)) / 3.321928f : 99.0f;
}

constexpr BlockQuality kQualities[] = {BlockQuality::Fast, BlockQuality::Normal, BlockQuality::High};

bool same(const Texture& a, const Texture& b) {
    return a.width == b.width && a.height == b.height && a.mips == b.mips && a.layers == b.layers && a.cube == b.cube && a.srgb == b.srgb &&
           a.format == b.format && a.data.size() == b.data.size() && __builtin_memcmp(a.data.data(), b.data.data(), a.data.size()) == 0;
}

} // namespace

NT_TEST(BlockCompression, KeepsPicturesClose) {
    const Image picture = testPicture();
    struct Case {
        BlockFormat format;
        u32 first, count;
        f32 least[3];
    };
    const Case cases[] = {
        {BlockFormat::BC1, 0, 3, {33.0f, 34.0f, 34.0f}}, {BlockFormat::BC3, 0, 4, {34.0f, 35.0f, 35.0f}}, {BlockFormat::BC4, 0, 1, {42.0f, 43.0f, 44.0f}},
        {BlockFormat::BC5, 0, 2, {42.0f, 43.0f, 44.0f}}, {BlockFormat::BC7, 0, 4, {37.0f, 39.0f, 40.0f}},
        {BlockFormat::ETC2, 0, 3, {33.0f, 34.0f, 34.0f}}, {BlockFormat::ETC2A, 0, 4, {34.0f, 35.0f, 35.0f}}, {BlockFormat::EACR, 0, 1, {42.0f, 43.0f, 44.0f}},
        {BlockFormat::EACRG, 0, 2, {42.0f, 43.0f, 44.0f}}, {BlockFormat::ASTC4x4, 0, 4, {36.0f, 38.0f, 39.0f}},
    };
    for (const Case& c : cases) {
        f32 previous = 0.0f;
        for (u32 q = 0; q < 3; ++q) {
            Array<u8> blocks;
            Image back;
            encodeBlocks(picture, c.format, kQualities[q], blocks);
            NT_EXPECT_EQ(static_cast<u64>(blocks.size()), blockDataSize(c.format, picture.width, picture.height));
            NT_REQUIRE(decodeBlocks(blocks.span(), c.format, picture.width, picture.height, back));
            const f32 quality = decibels(picture, back, c.first, c.count);
            if (!NT_EXPECT(quality >= c.least[q] && quality >= previous)) {
                NT_LOG_ERROR("AssetTests", "Format %u at quality %u: %.2f dB", static_cast<u32>(c.format), q, static_cast<f64>(quality));
            }
            previous = quality;
            blocks.pop();
            NT_EXPECT(!decodeBlocks(blocks.span(), c.format, picture.width, picture.height, back));
        }
    }
}

NT_TEST(BlockCompression, SimpleBlocksAreExact) {
    Image image;
    image.width = image.height = 4;
    image.pixels.resize(64);
    Image back;
    for (const BlockQuality quality : kQualities) {
        for (u32 value = 0; value < 256; value += 5) { // every gray, in every channel
            for (u32 i = 0; i < 64; ++i) image.pixels[i] = static_cast<u8>(value);
            Array<u8> four, seven;
            encodeBlocks(image, BlockFormat::BC4, quality, four);
            encodeBlocks(image, BlockFormat::BC7, quality, seven);
            decodeBlocks(four.span(), BlockFormat::BC4, 4, 4, back);
            NT_EXPECT_EQ(static_cast<u32>(back.pixels[0]), value);
            decodeBlocks(seven.span(), BlockFormat::BC7, 4, 4, back);
            for (u32 k = 0; k < 4; ++k) NT_EXPECT(abs(static_cast<i32>(back.pixels[k]) - static_cast<i32>(value)) <= 1);
            const BlockFormat phones[] = {BlockFormat::ETC2A, BlockFormat::EACRG, BlockFormat::ASTC4x4};
            for (const BlockFormat format : phones) {
                Array<u8> blocks;
                encodeBlocks(image, format, quality, blocks);
                decodeBlocks(blocks.span(), format, 4, 4, back);
                const u32 channels = format == BlockFormat::EACRG ? 2 : 4;
                const i32 allowed = format == BlockFormat::ETC2A ? 2 : format == BlockFormat::EACRG ? 1 : 0;
                for (u32 k = 0; k < channels; ++k) {
                    if (!NT_EXPECT(abs(static_cast<i32>(back.pixels[k]) - static_cast<i32>(value)) <= allowed)) {
                        NT_LOG_ERROR("AssetTests", "Format %u at quality %u: %u instead of %u in channel %u", static_cast<u32>(format), static_cast<u32>(quality), back.pixels[k], value, k);
                    }
                }
            }
        }
        for (u32 i = 0; i < 64; ++i) image.pixels[i] = (i / 4) % 3 && i % 4 != 3 ? 0 : 255; // black and white
        const BlockFormat formats[] = {BlockFormat::BC1, BlockFormat::BC3, BlockFormat::BC7, BlockFormat::ASTC4x4};
        for (const BlockFormat format : formats) {
            Array<u8> blocks;
            encodeBlocks(image, format, quality, blocks);
            decodeBlocks(blocks.span(), format, 4, 4, back);
            // BC7 can share the lowest bit of alpha with the colors: black next to opaque becomes 1.
            i32 worst = 0;
            for (u32 i = 0; i < 64; ++i) worst = max(worst, abs(static_cast<i32>(back.pixels[i]) - static_cast<i32>(image.pixels[i])));
            NT_EXPECT(worst <= (format == BlockFormat::BC7 ? 1 : 0));
        }
    }
}

NT_TEST(Texture, MipsAreBuiltByUse) {
    Image checkers; // black and white
    checkers.width = 8;
    checkers.height = 4;
    checkers.pixels.resize(8 * 4 * 4);
    for (u32 i = 0; i < 32; ++i) {
        const u8 v = (i % 8 + i / 8) % 2 ? 255 : 0;
        for (u32 k = 0; k < 4; ++k) checkers.pixels[i * 4 + k] = k == 3 ? 255 : v;
    }
    Array<Image> mips;
    buildMips(checkers, TextureUse::Color, mips);
    NT_REQUIRE(mips.size() == 4);
    NT_EXPECT(mips[1].width == 4 && mips[1].height == 2 && mips[3].width == 1 && mips[3].height == 1);
    NT_EXPECT_NEAR(static_cast<f32>(mips[3].pixels[0]), 188.0f, 1.0f); // half the light, in sRGB
    buildMips(checkers, TextureUse::Data, mips);
    NT_EXPECT_NEAR(static_cast<f32>(mips[3].pixels[0]), 128.0f, 1.0f);

    Image leaning; // normals to the left and right of up average to up, at full length
    leaning.width = 2;
    leaning.height = 1;
    leaning.pixels.pushAll(u8{38}, u8{128}, u8{218}, u8{255}, u8{218}, u8{128}, u8{218}, u8{255});
    buildMips(leaning, TextureUse::Normal, mips);
    NT_REQUIRE(mips.size() == 2);
    NT_EXPECT_NEAR(static_cast<f32>(mips[1].pixels[0]), 128.0f, 1.0f);
    NT_EXPECT_NEAR(static_cast<f32>(mips[1].pixels[2]), 255.0f, 1.0f);
}

NT_TEST(Texture, NormalsFromHeights) {
    Image hill; // rises to the right and to the bottom, by a quarter of a pixel per pixel
    hill.width = hill.height = 16;
    hill.channels = 1;
    hill.type = SampleType::F32;
    hill.pixels.resize(16 * 16 * 4);
    for (u32 i = 0; i < 256; ++i) {
        const f32 h = static_cast<f32>(i % 16 + i / 16) / 32.0f;
        __builtin_memcpy(hill.pixels.data() + i * 4, &h, 4);
    }
    Image normals;
    normalsFromHeights(hill, 8.0f, normals);
    const u8* n = normals.at(8, 8);
    const Vec3 expected = normalize(Vec3{-0.25f, 0.25f, 1.0f}); // away from the rise; +y is up the image
    for (u32 k = 0; k < 3; ++k) NT_EXPECT_NEAR(static_cast<f32>(n[k]) / 127.5f - 1.0f, expected[k], 0.01f);
}

NT_TEST(Texture, CubeFromPanorama) {
    Image panorama; // its color is its direction
    panorama.width = 512;
    panorama.height = 256;
    panorama.channels = 3;
    panorama.type = SampleType::F32;
    panorama.pixels.resize(512 * 256 * 12);
    for (u32 y = 0; y < 256; ++y) {
        for (u32 x = 0; x < 512; ++x) {
            const f32 around = ((static_cast<f32>(x) + 0.5f) / 512.0f - 0.5f) * kTwoPi, down = (static_cast<f32>(y) + 0.5f) / 256.0f * kPi;
            const f32 color[3] = {sin(down) * sin(around) + 1.0f, cos(down) + 1.0f, -sin(down) * cos(around) + 1.0f};
            __builtin_memcpy(panorama.at(x, y), color, 12);
        }
    }
    Image faces[6];
    cubeFromPanorama(panorama, 32, faces);
    // The first pixel of each face, by the cube map rules that GPUs follow.
    const Vec3 corners[6] = {{1, 1, 1}, {-1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {-1, 1, 1}, {1, 1, -1}};
    const Vec3 middles[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (u32 f = 0; f < 6; ++f) {
        const Vec3 corner = normalize(corners[f]);
        for (u32 k = 0; k < 3; ++k) {
            NT_EXPECT_NEAR(faces[f].sample(0, 0, k) - 1.0f, corner[k], 0.05f);
            NT_EXPECT_NEAR(faces[f].sample(16, 16, k) - 1.0f, middles[f][k], 0.05f);
        }
    }
    Texture cube;
    buildTexture(faces, true, {.use = TextureUse::Light, .mips = true, .compress = false, .quality = BlockQuality::Fast}, cube);
    NT_EXPECT(cube.cube && cube.layers == 6 && cube.mips == 6 && cube.format == TextureFormat::RGBA16F);
    Image middle;
    NT_REQUIRE(textureImage(cube, 2, 0, middle));
    NT_EXPECT_NEAR(middle.sample(16, 16, 1), 2.0f, 0.01f);
}

NT_TEST(BlockCompression, AnyBitsDecode) {
    // Random blocks, of which many are not allowed, and all kinds of block modes: nothing is read or written out of bounds.
    // The sums are of pictures that were the same as those of another decoder, the one in SwiftShader (a GPU in software).
    Pcg32 random(11);
    struct Case {
        BlockFormat format;
        u64 sum;
    };
    const Case cases[] = {{BlockFormat::ETC2, 0x5E36FAA851AB025F}, {BlockFormat::ETC2A, 0x55F855018E814790}, {BlockFormat::EACR, 0xC10701D3EFB9AAE1},
                          {BlockFormat::EACRG, 0x41B98364C13285CA}, {BlockFormat::ASTC4x4, 0x724EADDF126144D8}};
    for (const Case& c : cases) {
        Array<u8> blocks;
        for (u32 i = 0; i < 4096 * blockBytes(c.format); ++i) blocks.push(static_cast<u8>(random.nextU32() >> 24));
        for (u32 b = 0; b < 4096 && c.format == BlockFormat::ASTC4x4; ++b) { // mostly grids that fit into 4x4 pixels, and few groups
            if (b % 8 == 0) continue;
            const u32 w = random.nextBelow(3), h = random.nextBelow(3), r = 2 + random.nextBelow(6);
            u32 mode = w == 2 ? r >> 1 | (r & 1) << 4 | h << 5 : r >> 1 | 3u << 2 | (r & 1) << 4 | h << 5 | (2u | w) << 7;
            mode |= random.nextBelow(2) << 9;
            if (random.nextBelow(3) == 0) mode |= 1u << 10;
            mode |= random.nextBelow(b % 3 ? 2 : 4) << 11;
            blocks[b * 16] = static_cast<u8>(mode);
            blocks[b * 16 + 1] = static_cast<u8>((blocks[b * 16 + 1] & 0xE0) | mode >> 8);
        }
        Image image;
        NT_REQUIRE(decodeBlocks(blocks.span(), c.format, 256, 256, image));
        const u64 sum = hash64(image.pixels.data(), image.pixels.size());
        if (!NT_EXPECT_EQ(sum, c.sum)) NT_LOG_ERROR("AssetTests", "Format %u: 0x%016llX", static_cast<u32>(c.format), static_cast<unsigned long long>(sum));
    }
}

NT_TEST(Texture, FormatsForPhones) {
    Image clear = testPicture(64, 64), opaque = clear;
    for (u32 i = 3; i < opaque.pixels.size(); i += 4) opaque.pixels[i] = 255;
    struct Case {
        TextureFamily family;
        TextureUse use;
        const Image* image;
        TextureFormat format;
    };
    const Case cases[] = {
        {TextureFamily::ASTC, TextureUse::Color, &clear, TextureFormat::ASTC4x4}, {TextureFamily::ASTC, TextureUse::Normal, &opaque, TextureFormat::EACRG},
        {TextureFamily::ETC2, TextureUse::Color, &clear, TextureFormat::ETC2A},   {TextureFamily::ETC2, TextureUse::Data, &opaque, TextureFormat::ETC2},
        {TextureFamily::ETC2, TextureUse::Color, &opaque, TextureFormat::ETC2},   {TextureFamily::ASTC, TextureUse::Data, &opaque, TextureFormat::ASTC4x4},
    };
    for (const Case& c : cases) {
        Texture texture, back;
        buildTexture(*c.image, {.use = c.use, .family = c.family, .quality = BlockQuality::Fast}, texture);
        NT_EXPECT(texture.format == c.format && texture.mips == 7);
        Array<u8> file;
        encodeDds(texture, file);
        NT_REQUIRE(decodeTexture(file.span(), back));
        NT_EXPECT(same(texture, back));
        Image level;
        NT_EXPECT(textureImage(back, 0, 1, level) && level.width == 32);
    }
    Image light;
    light.width = light.height = 4;
    light.channels = 3;
    light.type = SampleType::F32;
    light.pixels.resize(4 * 4 * 12);
    Texture texture;
    buildTexture(light, {.use = TextureUse::Light, .family = TextureFamily::ASTC}, texture);
    NT_EXPECT(texture.format == TextureFormat::RGBA16F);
}

NT_TEST(Texture, CubeMipsHaveNoSeams) {
    // The color is a smooth function of the direction, so every level must be close to it, near the edges as elsewhere.
    constexpr u32 kSize = 64;
    const Vec3 forward[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    const Vec3 right[6] = {{0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}};
    const Vec3 down[6] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
    const auto direction = [&](u32 face, u32 x, u32 y, u32 size) {
        const f32 u = (static_cast<f32>(x) + 0.5f) * 2.0f / static_cast<f32>(size) - 1.0f, v = (static_cast<f32>(y) + 0.5f) * 2.0f / static_cast<f32>(size) - 1.0f;
        return normalize(forward[face] + right[face] * u + down[face] * v);
    };
    Image faces[6];
    for (u32 f = 0; f < 6; ++f) {
        faces[f].width = faces[f].height = kSize;
        faces[f].channels = 3;
        faces[f].type = SampleType::F32;
        faces[f].pixels.resize(kSize * kSize * 12);
        for (u32 y = 0; y < kSize; ++y) {
            for (u32 x = 0; x < kSize; ++x) {
                const Vec3 d = direction(f, x, y, kSize) + Vec3{2.0f};
                __builtin_memcpy(faces[f].at(x, y), &d.x, 12);
            }
        }
    }
    Array<Image> levels[6];
    buildCubeMips(faces, TextureUse::Light, levels);
    NT_REQUIRE(levels[0].size() == 7 && levels[5].size() == 7);
    f32 worst = 0.0f;
    for (u32 mip = 1; mip < 4; ++mip) {
        const u32 size = kSize >> mip;
        for (u32 f = 0; f < 6; ++f) {
            for (u32 y = 0; y < size; ++y) {
                for (u32 x = 0; x < size; ++x) {
                    const Vec3 d = direction(f, x, y, size) + Vec3{2.0f};
                    for (u32 k = 0; k < 3; ++k) worst = max(worst, abs(levels[f][mip].sample(x, y, k) - d[k]));
                }
            }
        }
    }
    if (!NT_EXPECT(worst < 0.04f)) NT_LOG_ERROR("AssetTests", "Off by %.3f", static_cast<f64>(worst));
    // One bright face lights the pixels of its neighbors along the edge, but not those in their middle.
    for (u32 f = 0; f < 6; ++f) {
        faces[f] = Image{};
        faces[f].width = faces[f].height = 16;
        faces[f].pixels.resize(16 * 16 * 4);
        for (u8& p : faces[f].pixels) p = f == 0 ? 255 : 0;
    }
    buildCubeMips(faces, TextureUse::Color, levels);
    NT_EXPECT(levels[4][1].at(7, 4)[0] > 80 && levels[4][1].at(3, 4)[0] == 0); // +x is to the right of +z
    NT_EXPECT(levels[1][1].at(7, 4)[0] == 0 && levels[0][1].at(4, 4)[0] == 255);
    NT_EXPECT(levels[2][1].at(7, 4)[0] > 80 && levels[2][1].at(0, 4)[0] == 0); // and of +y
}

NT_TEST(Texture, DdsRoundTrip) {
    const Image picture = testPicture(61, 30);
    const TextureUse uses[] = {TextureUse::Color, TextureUse::Data, TextureUse::Normal};
    for (const TextureUse use : uses) {
        for (u32 compress = 0; compress < 2; ++compress) {
            Texture texture, back;
            buildTexture(picture, {.use = use, .mips = true, .compress = compress != 0, .quality = BlockQuality::Fast}, texture);
            NT_EXPECT_EQ(texture.mips, 6u);
            NT_EXPECT_EQ(texture.srgb, use == TextureUse::Color);
            Array<u8> file;
            encodeDds(texture, file);
            NT_EXPECT(isTextureFile(file.span()));
            NT_REQUIRE(decodeTexture(file.span(), back));
            NT_EXPECT(same(texture, back));
            Image level;
            NT_REQUIRE(textureImage(back, 0, 2, level));
            NT_EXPECT(level.width == 15 && level.height == 7);
            NT_EXPECT(!textureImage(back, 0, 6, level) && !textureImage(back, 1, 0, level));
        }
    }
    Image faces[6];
    for (Image& face : faces) face = testPicture(16, 16);
    Texture cube, back;
    buildTexture(faces, true, {}, cube);
    Array<u8> file;
    encodeDds(cube, file);
    NT_REQUIRE(decodeDds(file.span(), back));
    NT_EXPECT(same(cube, back));
    test::fuzz(file.span(), [](Span<const u8> damaged) {
        Texture t;
        Image image;
        if (!decodeTexture(damaged, t)) return;
        for (u32 m = 0; m < t.mips; ++m) textureImage(t, t.layers - 1, m, image);
    });
}

NT_TEST(Texture, OldDdsFiles) {
    // BGRX without the newer header, 2 x 1
    BinaryWriter w;
    const u32 header[32] = {0x20534444, 124, 0x1007, 1, 2, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0x40, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0, 0x1000, 0, 0, 0, 0};
    for (const u32 v : header) w.write(v);
    const u8 pixels[8] = {1, 2, 3, 0, 4, 5, 6, 0};
    w.writeBytes(pixels, 8);
    Texture t;
    NT_REQUIRE(decodeDds(w.bytes(), t));
    const u8 expected[8] = {3, 2, 1, 255, 6, 5, 4, 255};
    NT_EXPECT(t.width == 2 && t.height == 1 && t.format == TextureFormat::RGBA8 && __builtin_memcmp(t.data.data(), expected, 8) == 0);
}

NT_TEST(Texture, Ktx2) {
    Image pictures[2] = {testPicture(16, 8), testPicture(16, 8)};
    for (u8& p : pictures[1].pixels) p = static_cast<u8>(255 - p);
    Texture wanted;
    buildTexture(pictures, false, {.use = TextureUse::Color, .mips = true, .compress = true, .quality = BlockQuality::Fast}, wanted);
    for (u32 packed = 0; packed < 2; ++packed) {
        // By the specification: levels hold all layers, and may be stored in any order.
        BinaryWriter w;
        const u8 magic[12] = {0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
        w.writeBytes(magic, 12);
        const u32 numbers[13] = {146, 1, 16, 8, 0, 2, 1, wanted.mips, packed ? 3u : 0u, 0, 0, 0, 0};
        for (const u32 n : numbers) w.write(n);
        w.write(u64{0});
        w.write(u64{0});
        Array<Array<u8>> levels;
        u64 offset = 80 + 24 * wanted.mips;
        for (u32 m = 0; m < wanted.mips; ++m) {
            Array<u8> level;
            for (u32 l = 0; l < 2; ++l) {
                for (const u8 b : wanted.level(l, m)) level.push(b);
            }
            const u64 size = level.size();
            if (packed) {
                Array<u8> small;
                deflateZlib(level.span(), small);
                level = move(small);
            }
            w.write(offset);
            w.write(static_cast<u64>(level.size()));
            w.write(size);
            offset += level.size();
            levels.push(move(level));
        }
        for (const Array<u8>& level : levels) w.writeBytes(level.data(), level.size());
        Texture t;
        String error;
        if (!NT_EXPECT(decodeTexture(w.bytes(), t, &error))) NT_LOG_ERROR("AssetTests", "%s", error.cStr());
        NT_EXPECT(same(wanted, t));
        test::fuzz(w.bytes(), [](Span<const u8> damaged) {
            Texture d;
            decodeTexture(damaged, d);
        });
    }
}
