#pragma once

// Texture and vertex formats, shared by every backend.

#include <Nothonics/Core/Types.h>

namespace nt::rhi {

enum class Format : u8 {
    Undefined,
    // 8-bit channels
    R8Unorm,
    R8Snorm,
    R8Uint,
    RG8Unorm,
    RG8Snorm,
    RGBA8Unorm,
    RGBA8Snorm,
    RGBA8Uint,
    RGBA8Srgb,
    BGRA8Unorm,
    BGRA8Srgb,
    // 16-bit channels
    R16Uint,
    R16Unorm,
    R16Float,
    RG16Float,
    RG16Unorm,
    RGBA16Float,
    RGBA16Unorm,
    // 32-bit channels
    R32Uint,
    R32Sint,
    R32Float,
    RG32Uint,
    RG32Float,
    RGB32Float, // vertex data only
    RGBA32Uint,
    RGBA32Float,
    // packed
    RGB10A2Unorm,
    RG11B10Float,
    RGB9E5Float,
    // depth / stencil
    D16Unorm,
    D24UnormS8Uint,
    D32Float,
    D32FloatS8Uint,
    // block compressed (desktop)
    BC1Unorm,
    BC1Srgb,
    BC3Unorm,
    BC3Srgb,
    BC4Unorm,
    BC5Unorm,
    BC6HUfloat,
    BC7Unorm,
    BC7Srgb,
    // block compressed (mobile)
    ETC2RGB8Unorm,
    ETC2RGB8Srgb,
    ETC2RGBA8Unorm,
    ETC2RGBA8Srgb,
    EACR11Unorm,
    EACRG11Unorm,
    ASTC4x4Unorm,
    ASTC4x4Srgb,
    Count,
};

enum class FormatKind : u8 { Float, Unorm, Snorm, Uint, Sint, Srgb, Depth, DepthStencil };

struct FormatInfo {
    const char* name;
    u8 bytesPerBlock; // bytes per pixel for uncompressed formats
    u8 blockWidth;    // 1 for uncompressed formats
    u8 blockHeight;
    u8 channels;
    FormatKind kind;
    bool compressed;
};

const FormatInfo& formatInfo(Format format);

inline bool isDepthFormat(Format format) {
    const FormatKind kind = formatInfo(format).kind;
    return kind == FormatKind::Depth || kind == FormatKind::DepthStencil;
}
inline bool hasStencil(Format format) { return formatInfo(format).kind == FormatKind::DepthStencil; }
inline bool isSrgbFormat(Format format) { return formatInfo(format).kind == FormatKind::Srgb; }
inline bool isIntegerFormat(Format format) {
    const FormatKind kind = formatInfo(format).kind;
    return kind == FormatKind::Uint || kind == FormatKind::Sint;
}

// Bytes in one row of blocks for a mip of `width` pixels.
u32 formatRowBytes(Format format, u32 width);
// Bytes of a `width` x `height` x `depth` region, tightly packed.
u64 formatRegionBytes(Format format, u32 width, u32 height, u32 depth = 1);
// Number of mip levels of a full chain down to 1x1.
u32 fullMipCount(u32 width, u32 height, u32 depth = 1);
inline u32 mipExtent(u32 extent, u32 mip) {
    const u32 e = extent >> mip;
    return e ? e : 1;
}

} // namespace nt::rhi
