#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Test/Benchmark.h>

using namespace nt;

namespace {

// 4 MB of vertices of a wavy grid: 16 bit positions and packed normals, like cooked meshes.
const Array<u8>& vertices() {
    static const Array<u8> data = [] {
        Array<u8> bytes;
        Pcg32 random(1);
        for (u32 i = 0; bytes.size() < 4u << 20; ++i) {
            const u16 vertex[8] = {static_cast<u16>((i % 512) * 128),
                                   static_cast<u16>(random.nextU32() % 64 + 3000),
                                   static_cast<u16>((i / 512) * 128),
                                   0,
                                   static_cast<u16>(random.nextU32() % 16 + 32700),
                                   static_cast<u16>(random.nextU32() % 16 + 32700),
                                   static_cast<u16>((i % 512) * 128),
                                   static_cast<u16>((i / 512) * 128)};
            const u8* const from = reinterpret_cast<const u8*>(vertex);
            for (u32 b = 0; b < 16; ++b) bytes.push(from[b]);
        }
        return bytes;
    }();
    return data;
}

const Array<u8>& packed(bool lz) {
    static Array<u8> packs[2];
    Array<u8>& pack = packs[lz];
    if (pack.empty()) lz ? lzCompress(vertices().span(), pack) : deflate(vertices().span(), pack);
    return pack;
}

void compressLz(bench::State& state, CompressionLevel level) {
    Array<u8> out;
    const Array<u8>& data = vertices();
    while (state.keepRunning()) lzCompress(data.span(), out, level);
    state.setBytesProcessed(data.size());
}

} // namespace

NT_BENCHMARK(Compression, LzCompressFast4MB) { compressLz(state, CompressionLevel::Fast); }
NT_BENCHMARK(Compression, LzCompressDefault4MB) { compressLz(state, CompressionLevel::Default); }
NT_BENCHMARK(Compression, LzDecompress4MB) {
    const Array<u8>& pack = packed(true);
    Array<u8> out;
    out.resize(vertices().size());
    while (state.keepRunning()) lzDecompress(pack.span(), out.span());
    state.setBytesProcessed(out.size());
}
NT_BENCHMARK(Compression, Inflate4MB) {
    const Array<u8>& pack = packed(false);
    Array<u8> out;
    while (state.keepRunning()) inflate(pack.span(), out);
    state.setBytesProcessed(out.size());
}
