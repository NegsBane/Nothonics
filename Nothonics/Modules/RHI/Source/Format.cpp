#include <Nothonics/RHI/Format.h>

namespace nt::rhi {

namespace {

constexpr FormatInfo kFormats[] = {
    {"Undefined", 0, 1, 1, 0, FormatKind::Float, false},
    {"R8Unorm", 1, 1, 1, 1, FormatKind::Unorm, false},
    {"R8Snorm", 1, 1, 1, 1, FormatKind::Snorm, false},
    {"R8Uint", 1, 1, 1, 1, FormatKind::Uint, false},
    {"RG8Unorm", 2, 1, 1, 2, FormatKind::Unorm, false},
    {"RG8Snorm", 2, 1, 1, 2, FormatKind::Snorm, false},
    {"RGBA8Unorm", 4, 1, 1, 4, FormatKind::Unorm, false},
    {"RGBA8Snorm", 4, 1, 1, 4, FormatKind::Snorm, false},
    {"RGBA8Uint", 4, 1, 1, 4, FormatKind::Uint, false},
    {"RGBA8Srgb", 4, 1, 1, 4, FormatKind::Srgb, false},
    {"BGRA8Unorm", 4, 1, 1, 4, FormatKind::Unorm, false},
    {"BGRA8Srgb", 4, 1, 1, 4, FormatKind::Srgb, false},
    {"R16Uint", 2, 1, 1, 1, FormatKind::Uint, false},
    {"R16Unorm", 2, 1, 1, 1, FormatKind::Unorm, false},
    {"R16Float", 2, 1, 1, 1, FormatKind::Float, false},
    {"RG16Float", 4, 1, 1, 2, FormatKind::Float, false},
    {"RG16Unorm", 4, 1, 1, 2, FormatKind::Unorm, false},
    {"RGBA16Float", 8, 1, 1, 4, FormatKind::Float, false},
    {"RGBA16Unorm", 8, 1, 1, 4, FormatKind::Unorm, false},
    {"R32Uint", 4, 1, 1, 1, FormatKind::Uint, false},
    {"R32Sint", 4, 1, 1, 1, FormatKind::Sint, false},
    {"R32Float", 4, 1, 1, 1, FormatKind::Float, false},
    {"RG32Uint", 8, 1, 1, 2, FormatKind::Uint, false},
    {"RG32Float", 8, 1, 1, 2, FormatKind::Float, false},
    {"RGB32Float", 12, 1, 1, 3, FormatKind::Float, false},
    {"RGBA32Uint", 16, 1, 1, 4, FormatKind::Uint, false},
    {"RGBA32Float", 16, 1, 1, 4, FormatKind::Float, false},
    {"RGB10A2Unorm", 4, 1, 1, 4, FormatKind::Unorm, false},
    {"RG11B10Float", 4, 1, 1, 3, FormatKind::Float, false},
    {"RGB9E5Float", 4, 1, 1, 3, FormatKind::Float, false},
    {"D16Unorm", 2, 1, 1, 1, FormatKind::Depth, false},
    {"D24UnormS8Uint", 4, 1, 1, 2, FormatKind::DepthStencil, false},
    {"D32Float", 4, 1, 1, 1, FormatKind::Depth, false},
    {"D32FloatS8Uint", 8, 1, 1, 2, FormatKind::DepthStencil, false},
    {"BC1Unorm", 8, 4, 4, 4, FormatKind::Unorm, true},
    {"BC1Srgb", 8, 4, 4, 4, FormatKind::Srgb, true},
    {"BC3Unorm", 16, 4, 4, 4, FormatKind::Unorm, true},
    {"BC3Srgb", 16, 4, 4, 4, FormatKind::Srgb, true},
    {"BC4Unorm", 8, 4, 4, 1, FormatKind::Unorm, true},
    {"BC5Unorm", 16, 4, 4, 2, FormatKind::Unorm, true},
    {"BC6HUfloat", 16, 4, 4, 3, FormatKind::Float, true},
    {"BC7Unorm", 16, 4, 4, 4, FormatKind::Unorm, true},
    {"BC7Srgb", 16, 4, 4, 4, FormatKind::Srgb, true},
    {"ETC2RGB8Unorm", 8, 4, 4, 3, FormatKind::Unorm, true},
    {"ETC2RGB8Srgb", 8, 4, 4, 3, FormatKind::Srgb, true},
    {"ETC2RGBA8Unorm", 16, 4, 4, 4, FormatKind::Unorm, true},
    {"ETC2RGBA8Srgb", 16, 4, 4, 4, FormatKind::Srgb, true},
    {"EACR11Unorm", 8, 4, 4, 1, FormatKind::Unorm, true},
    {"EACRG11Unorm", 16, 4, 4, 2, FormatKind::Unorm, true},
    {"ASTC4x4Unorm", 16, 4, 4, 4, FormatKind::Unorm, true},
    {"ASTC4x4Srgb", 16, 4, 4, 4, FormatKind::Srgb, true},
};
static_assert(sizeof(kFormats) / sizeof(kFormats[0]) == static_cast<u32>(Format::Count), "Format table out of date");

} // namespace

const FormatInfo& formatInfo(Format format) {
    const u32 index = static_cast<u32>(format);
    return kFormats[index < static_cast<u32>(Format::Count) ? index : 0];
}

u32 formatRowBytes(Format format, u32 width) {
    const FormatInfo& info = formatInfo(format);
    return (width + info.blockWidth - 1) / info.blockWidth * info.bytesPerBlock;
}

u64 formatRegionBytes(Format format, u32 width, u32 height, u32 depth) {
    const FormatInfo& info = formatInfo(format);
    const u64 rows = (height + info.blockHeight - 1) / info.blockHeight;
    return static_cast<u64>(formatRowBytes(format, width)) * rows * depth;
}

u32 fullMipCount(u32 width, u32 height, u32 depth) {
    u32 largest = width > height ? width : height;
    largest = largest > depth ? largest : depth;
    u32 count = 1;
    while (largest > 1) {
        largest >>= 1;
        ++count;
    }
    return count;
}

} // namespace nt::rhi
