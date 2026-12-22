#pragma once

#include <Nothonics/Asset/Image.h>

// Block compression: 4 x 4 pixels in 8 or 16 bytes, which GPUs read directly. Textures take a quarter to
// an eighth of the memory, and are faster to sample.
//
//   BC1   8 bytes   RGB, without alpha. The smallest; gradients show bands.
//   BC3   16 bytes  RGBA: BC1 with a BC4 block for alpha
//   BC4   8 bytes   one channel: heights, masks, roughness
//   BC5   16 bytes  two channels: x and y of normals
//   BC6H  16 bytes  RGB, positive half floats: skies, light maps
//   BC7   16 bytes  RGBA: the best quality for 8 bit colors
//
// These are for computers. Phones and tablets have others:
//
//   ETC2      8 bytes   RGB
//   ETC2A     16 bytes  RGBA
//   EACR      8 bytes   one channel, finer than 8 bits
//   EACRG     16 bytes  two channels: x and y of normals
//   ASTC4x4   16 bytes  RGBA, about as good as BC7; for all but the oldest devices

namespace nt::asset {

enum class BlockFormat : u8 { BC1, BC3, BC4, BC5, BC6H, BC7, ETC2, ETC2A, EACR, EACRG, ASTC4x4 };
enum class BlockQuality : u8 {
    Fast,   // while editing
    Normal,
    High,   // for shipping: several times slower
};

constexpr u32 blockBytes(BlockFormat format) {
    return format == BlockFormat::BC1 || format == BlockFormat::BC4 || format == BlockFormat::ETC2 || format == BlockFormat::EACR ? 8 : 16;
}
constexpr u64 blockDataSize(BlockFormat format, u32 width, u32 height) {
    return static_cast<u64>((width + 3) / 4) * ((height + 3) / 4) * blockBytes(format);
}

// Appends the blocks of `image` to `out`, row by row. BC6H takes F32 images and the others U8, with any
// number of channels: missing ones are filled as by convertImage. BC4 stores the first channel and BC5 the
// first two, as do EACR and EACRG. Colors are compared as they are stored, which suits sRGB. Uses all cores if jobs are running.
void encodeBlocks(const Image& image, BlockFormat format, BlockQuality quality, Array<u8>& out);

// To RGBA U8, for GPUs without block compression, and for tests. BC4 and EACR give r, 0, 0, and BC5 and EACRG r, g, 0, as in a
// shader. Not for BC6H. False if there is not enough data.
bool decodeBlocks(Span<const u8> data, BlockFormat format, u32 width, u32 height, Image& out);

} // namespace nt::asset
