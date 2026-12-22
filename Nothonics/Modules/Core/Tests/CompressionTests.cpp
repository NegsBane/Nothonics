#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/String.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

using namespace nt;

namespace {

constexpr CompressionLevel kLevels[] = {CompressionLevel::Store, CompressionLevel::Fast, CompressionLevel::Default, CompressionLevel::Best};

bool roundTrips(Span<const u8> data, u32* sizes = nullptr) {
    for (u32 i = 0; i < 4; ++i) {
        Array<u8> compressed, restored;
        deflateZlib(data, compressed, kLevels[i]);
        if (sizes) sizes[i] = compressed.size();
        if (!inflateZlib(compressed.span(), restored) || restored.size() != data.size()) return false;
        if (!data.empty() && __builtin_memcmp(restored.data(), data.data(), data.size()) != 0) return false;
        deflate(data, compressed, kLevels[i]);
        if (!inflate(compressed.span(), restored, static_cast<u32>(data.size())) || restored.size() != data.size()) return false;
    }
    return true;
}

} // namespace

NT_TEST(Compression, RoundTrips) {
    Pcg32 random(7);
    NT_EXPECT(roundTrips({}));
    const u8 one[] = {42};
    NT_EXPECT(roundTrips(one));
    Array<u8> zeros;
    zeros.resize(300000); // matches at the longest length and distance 1
    u32 sizes[4];
    NT_EXPECT(roundTrips(zeros.span(), sizes));
    NT_EXPECT(sizes[1] < 1000 && sizes[2] < 1000);
    Array<u8> noise; // incompressible: stored blocks
    for (u32 i = 0; i < 200000; ++i) noise.push(static_cast<u8>(random.nextU32() >> 24));
    NT_EXPECT(roundTrips(noise.span(), sizes));
    NT_EXPECT(sizes[2] < noise.size() + 100);
    Array<u8> text; // words from a small vocabulary, over several windows
    const char* const words[] = {"engine ", "render ", "physics ", "a ", "the ", "animation ", "world\n", "entity "};
    while (text.size() < 250000) {
        for (const char* c = words[random.nextU32() % 8]; *c; ++c) text.push(static_cast<u8>(*c));
    }
    NT_EXPECT(roundTrips(text.span(), sizes));
    NT_EXPECT(sizes[1] < text.size() / 3);
    NT_EXPECT(sizes[2] < sizes[1] && sizes[3] <= sizes[2]);
    // Fibonacci-like frequencies make the longest codes: lengths have to be limited.
    Array<u8> skewed;
    u32 previous = 1, count = 1;
    for (u8 symbol = 0; symbol < 24; ++symbol) {
        for (u32 i = 0; i < count; ++i) skewed.push(symbol);
        const u32 next = previous + count;
        previous = count;
        count = next;
    }
    for (u32 i = skewed.size() - 1; i > 0; --i) {
        const u32 j = random.nextU32() % (i + 1);
        const u8 t = skewed[i];
        skewed[i] = skewed[j];
        skewed[j] = t;
    }
    NT_EXPECT(roundTrips(skewed.span()));
    for (u32 round = 0; round < 200; ++round) { // short inputs of few symbols: small codes, all block types
        Array<u8> data;
        const u32 size = random.nextU32() % 600, symbols = 1 + random.nextU32() % 20;
        for (u32 i = 0; i < size; ++i) data.push(static_cast<u8>(random.nextU32() % symbols));
        NT_REQUIRE(roundTrips(data.span()));
    }
}

NT_TEST(Compression, ReadsZlibOutput) {
    // Written by zlib itself, with dynamic and with fixed codes.
    const u8 dynamicCodes[] = {
        0x78, 0xda, 0xdd, 0x8d, 0x41, 0x4e, 0xc3, 0x30, 0x10, 0x00, 0xef, 0xbc, 0x62, 0x1f, 0x30, 0x87, 0xec, 0x7a, 0xbd, 0xb1,
        0xc5, 0x6b, 0x52, 0x30, 0x4d, 0xda, 0xd0, 0x94, 0x26, 0xa5, 0xc0, 0xeb, 0x91, 0xb8, 0x21, 0xf5, 0x05, 0x3d, 0x8e, 0x46,
        0x9a, 0xd9, 0xc6, 0x26, 0x1f, 0xd7, 0xe9, 0xe5, 0x28, 0xbb, 0xcb, 0x72, 0x3b, 0xc9, 0xdb, 0xf2, 0x25, 0x87, 0xeb, 0xfb,
        0x79, 0x95, 0xe5, 0xb3, 0x5d, 0x64, 0x1b, 0x9b, 0xcc, 0xc3, 0xcf, 0xb7, 0xbc, 0x2e, 0xfb, 0xe7, 0x7f, 0x24, 0xeb, 0xdc,
        0xda, 0x79, 0x95, 0xdb, 0x38, 0xcd, 0xed, 0xcf, 0xdc, 0xcf, 0x0c, 0xfb, 0x61, 0x3a, 0x3d, 0x6d, 0x0f, 0xb5, 0xe9, 0x50,
        0x9c, 0x8a, 0x06, 0x96, 0x49, 0x81, 0x57, 0xc2, 0x29, 0x4a, 0xc2, 0x1c, 0xef, 0xe9, 0x0d, 0x23, 0x29, 0x61, 0xd4, 0x4c,
        0x4a, 0xf4, 0x1d, 0x6a, 0xe4, 0x44, 0x0d, 0xdc, 0xa9, 0x8a, 0x27, 0xaa, 0x93, 0x3b, 0x0a, 0x91, 0xb1, 0x9e, 0x52, 0xc8,
        0x8e, 0x19, 0xa5, 0x12, 0x4a, 0xca, 0xa8, 0x52, 0x82, 0x08, 0x7e, 0x01, 0xcf, 0xbd, 0x86, 0x56};
    const u8 fixedCodes[] = {
        0x78, 0x01, 0x2b, 0xc9, 0x48, 0x55, 0x28, 0x2c, 0xcd, 0x4c, 0xce, 0x56, 0x48, 0x2a, 0xca, 0x2f, 0xcf, 0x53, 0x48, 0xcb,
        0xaf, 0x50, 0xc8, 0x2a, 0xcd, 0x2d, 0x28, 0x56, 0xc8, 0x2f, 0x4b, 0x2d, 0x52, 0x28, 0xc9, 0x48, 0x55, 0xc8, 0x49, 0xac,
        0xaa, 0x54, 0x48, 0xc9, 0x4f, 0xb7, 0x46, 0xe1, 0x29, 0x14, 0xe7, 0xa4, 0xa6, 0x16, 0x14, 0x2b, 0x94, 0x67, 0x64, 0xe6,
        0xa4, 0x82, 0x65, 0xb0, 0x1b, 0x93, 0x98, 0x9e, 0x98, 0x99, 0xc7, 0x55, 0x32, 0xac, 0xac, 0x31, 0xd0, 0x31, 0xd4, 0x31,
        0xd1, 0xb1, 0xd4, 0x31, 0x34, 0xd3, 0x31, 0x32, 0xd5, 0x31, 0x36, 0xd3, 0x31, 0xb1, 0xd4, 0x31, 0x33, 0xd1, 0xb1, 0x30,
        0xd4, 0x31, 0xd6, 0x31, 0x32, 0xd1, 0x31, 0x31, 0xd7, 0x31, 0x37, 0xd2, 0x31, 0xd2, 0x31, 0x36, 0xd4, 0x31, 0x33, 0xd2,
        0xb1, 0x34, 0xd5, 0x31, 0x36, 0xd6, 0x31, 0x37, 0xd0, 0x31, 0x34, 0xd2, 0x31, 0x35, 0xd6, 0xb1, 0x34, 0xd3, 0x31, 0x31,
        0xd1, 0xb1, 0x34, 0xd4, 0x31, 0x31, 0xd6, 0xb1, 0x34, 0xd1, 0x31, 0x35, 0xd0, 0xb1, 0xd0, 0x31, 0x33, 0xd5, 0x31, 0x32,
        0xd7, 0xb1, 0xb0, 0xd0, 0x31, 0x35, 0xd1, 0x31, 0x32, 0xd2, 0xb1, 0xb0, 0xd4, 0x31, 0x33, 0xd4, 0x31, 0x36, 0xd5, 0x31,
        0x34, 0xd4, 0xb1, 0x30, 0xd3, 0x31, 0x33, 0xd3, 0x01, 0x00, 0xcf, 0xbd, 0x86, 0x56};
    String expected;
    for (u32 i = 0; i < 3; ++i) expected.append("the quick brown fox jumps over the lazy dog; the lazy dog sleeps while the quick brown fox jumps again\n");
    for (u32 i = 0; i < 40; ++i) expected.append(String::format("%u,", i * i % 97));
    Array<u8> out;
    NT_REQUIRE(inflateZlib(dynamicCodes, out));
    NT_EXPECT(StringView(reinterpret_cast<const char*>(out.data()), out.size()) == expected.view());
    NT_REQUIRE(inflateZlib(fixedCodes, out));
    NT_EXPECT(StringView(reinterpret_cast<const char*>(out.data()), out.size()) == expected.view());
    NT_EXPECT_EQ(adler32({reinterpret_cast<const u8*>("Wikipedia"), 9}), 0x11E60398u);
}

NT_TEST(Compression, RejectsBadStreams) {
    Array<u8> data, compressed, out;
    for (u32 i = 0; i < 5000; ++i) data.push(static_cast<u8>(i * i >> 5));
    deflateZlib(data.span(), compressed);
    NT_EXPECT(!inflateZlib(compressed.span(), out, data.size() - 1)); // larger than allowed
    NT_EXPECT(inflateZlib(compressed.span(), out, data.size()));
    bool cutAccepted = false;
    for (u32 size = 0; size < compressed.size(); ++size) cutAccepted = cutAccepted || inflateZlib({compressed.data(), size}, out);
    NT_EXPECT(!cutAccepted);
    compressed[compressed.size() - 1] ^= 1; // checksum
    NT_EXPECT(!inflateZlib(compressed.span(), out));
    for (CompressionLevel level : kLevels) {
        deflateZlib({data.data(), 700}, compressed, level);
        test::fuzz(compressed.span(), [&](Span<const u8> damaged) { inflateZlib(damaged, out, 1u << 20); });
    }
}

namespace {

bool lzRoundTrips(Span<const u8> data, u32* sizes = nullptr) {
    for (u32 i = 0; i < 4; ++i) {
        Array<u8> compressed, restored;
        lzCompress(data, compressed, kLevels[i]);
        if (sizes) sizes[i] = compressed.size();
        restored.resize(static_cast<u32>(data.size()));
        if (!lzDecompress(compressed.span(), restored.span())) return false;
        if (!data.empty() && __builtin_memcmp(restored.data(), data.data(), data.size()) != 0) return false;
        // Of another size
        restored.resize(static_cast<u32>(data.size()) + 1);
        if (lzDecompress(compressed.span(), restored.span())) return false;
        if (!data.empty() && lzDecompress(compressed.span(), Span<u8>(restored.data(), data.size() - 1))) return false;
    }
    return true;
}

} // namespace

NT_TEST(Compression, LzRoundTrips) {
    Pcg32 random(7);
    Array<u8> data;
    // Every short length, where the rules for the end of a block apply, and every short repeat distance.
    for (u32 period = 1; period <= 20; ++period) {
        data.clear();
        for (u32 i = 0; i < 80; ++i) {
            NT_REQUIRE(lzRoundTrips(data.span()));
            data.push(static_cast<u8>(i % period));
        }
    }
    data.clear();
    data.resize(300000);
    u32 sizes[4];
    NT_EXPECT(lzRoundTrips(data.span(), sizes));
    NT_EXPECT(sizes[1] < 1500 && sizes[2] < 1500);
    for (u8& byte : data) byte = static_cast<u8>(random.nextU32() >> 24); // incompressible
    NT_EXPECT(lzRoundTrips(data.span(), sizes));
    NT_EXPECT(sizes[1] <= data.size() + data.size() / 255 + 16);
    // Text, with repeats further apart than an offset can reach.
    const char* const words[] = {"engine ", "render ", "physics ", "a ", "the ", "animation ", "world\n", "entity "};
    data.clear();
    while (data.size() < 250000) {
        for (const char* c = words[random.nextU32() % 8]; *c; ++c) data.push(static_cast<u8>(*c));
        if (random.nextU32() % 8 == 0) data.push(static_cast<u8>(random.nextU32()));
    }
    NT_EXPECT(lzRoundTrips(data.span(), sizes));
    NT_EXPECT(sizes[1] < data.size() / 2);
    NT_EXPECT(sizes[2] < sizes[1] && sizes[3] <= sizes[2]);
}

NT_TEST(Compression, LzReadsTheLz4Format) {
    // Written by hand from the format's description: 1 literal, a match of 19 at distance 1, 5 literals.
    const u8 block[] = {0x1F, 'a', 1, 0, 0, 0x50, 'b', 'c', 'd', 'e', 'f'};
    u8 out[25];
    NT_REQUIRE(lzDecompress(block, out));
    NT_EXPECT(StringView(reinterpret_cast<const char*>(out), 25) == "aaaaaaaaaaaaaaaaaaaabcdef");
    const u8 farBack[] = {0x1F, 'a', 2, 0, 0, 0x50, 'b', 'c', 'd', 'e', 'f'}; // before the start
    NT_EXPECT(!lzDecompress(farBack, out));
}

NT_TEST(Compression, LzRejectsDamagedData) {
    Pcg32 random(3);
    Array<u8> data, compressed;
    for (u32 i = 0; i < 3000; ++i) data.push(static_cast<u8>(random.nextU32() % 3 ? i / 40 : random.nextU32()));
    lzCompress(data.span(), compressed);
    test::fuzz(compressed.span(), [&](Span<const u8> damaged) {
        u8* exact = static_cast<u8*>(heapAllocator().allocate(data.size(), 1)); // overruns show in the sanitizer build
        (void)lzDecompress(damaged, Span<u8>(exact, data.size()));
        heapAllocator().deallocate(exact, data.size(), 1);
    });
}
