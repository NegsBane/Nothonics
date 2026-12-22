#pragma once

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>

// Two compressors. Decompression is safe on damaged and hostile input.
//   deflate  (RFC 1951) with and without the zlib wrapper (RFC 1950): the format inside PNG files. Small.
//   lz       (the LZ4 block format): larger, but decompresses many times faster. For assets.

namespace nt {

enum class CompressionLevel : u8 {
    Store, // no compression, only the wrapping
    Fast,
    Default,
    Best,
};

// Replaces `out` with the compressed form of `data`.
void deflate(Span<const u8> data, Array<u8>& out, CompressionLevel level = CompressionLevel::Default);
void deflateZlib(Span<const u8> data, Array<u8>& out, CompressionLevel level = CompressionLevel::Default);

// Replaces `out` with the decompressed data. False if the data is damaged, cut off, or larger than
// `maxSize` once decompressed (a few bytes can expand a thousandfold: pass the size you expect).
// The zlib form also verifies its checksum.
inline constexpr u32 kMaxInflatedSize = 1u << 30;
bool inflate(Span<const u8> data, Array<u8>& out, u32 maxSize = kMaxInflatedSize);
bool inflateZlib(Span<const u8> data, Array<u8>& out, u32 maxSize = kMaxInflatedSize);

// The checksum of the zlib format. Pass the previous result to continue a running checksum.
u32 adler32(Span<const u8> data, u32 previous = 1);

// Replaces `out` with the compressed form of `data`, in the LZ4 block format. The size of the data is not
// stored: keep it, lzDecompress needs it.
void lzCompress(Span<const u8> data, Array<u8>& out, CompressionLevel level = CompressionLevel::Default);
// Fills `out`, which has the size of the original data. False if the data is damaged or of another size.
bool lzDecompress(Span<const u8> data, Span<u8> out);

} // namespace nt
