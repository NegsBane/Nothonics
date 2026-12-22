#pragma once

#include <Nothonics/Asset/BlockCompression.h>
#include <Nothonics/Core/String.h>

// Textures as GPUs want them: a format, mip levels, array layers and cube faces. Images turn into them here,
// and .dds and .ktx2 files hold them.
//
//   Texture rock;
//   buildTexture(image, {.use = TextureUse::Color}, rock);
//   encodeDds(rock, file);

namespace nt::asset {

enum class TextureFormat : u8 {
    R8,
    RG8,
    RGBA8,
    RGBA16F,
    BC1,
    BC3,
    BC4,
    BC5,
    BC6H,
    BC7,
    ETC2,
    ETC2A,
    EACR,
    EACRG,
    ASTC4x4,
};
constexpr bool isBlockFormat(TextureFormat format) { return format >= TextureFormat::BC1; }
constexpr BlockFormat blockFormat(TextureFormat format) { return static_cast<BlockFormat>(static_cast<u8>(format) - static_cast<u8>(TextureFormat::BC1)); }
u64 textureLevelSize(TextureFormat format, u32 width, u32 height);

inline constexpr u32 kMaxTextureSize = 16384;

struct Texture {
    u32 width = 0;
    u32 height = 0;
    u32 mips = 1;
    u32 layers = 1;     // a cube has 6: +x, -x, +y, -y, +z, -z
    bool cube = false;  // or an array of cubes
    bool srgb = false;  // colors are stored in sRGB
    TextureFormat format = TextureFormat::RGBA8;
    Array<u8> data;     // layer by layer, each with all its mips, largest first, tightly packed

    // For streaming, the cooker leaves the largest levels out: the texture is then only as large as the first that is
    // left. The others are in files named like the texture's with ".mip0" (the largest), ".mip1"... after it.
    u32 streamedMips = 0; // how many
    u32 fullWidth = 0;    // with them
    u32 fullHeight = 0;
    String levelPath;     // the asset path without the ending; whoever loads the texture knows it

    // Empty if there is no such level.
    Span<const u8> level(u32 layer, u32 mip) const;
};

enum class TextureUse : u8 {
    Color,  // sRGB: base color, emissive
    Data,   // linear: roughness, metal, masks
    Normal, // tangent space directions as (n + 1) / 2
    Light,  // floating point: environments. For F32 images.
};
// Which block formats: computers read BC, phones and tablets ASTC and ETC2. No GPU has to know all of them; the texture
// pool unpacks those that it does not.
enum class TextureFamily : u8 {
    BC,   // BC7, BC5 for normals and BC6H for light
    ASTC, // ASTC 4x4, and EAC for normals. Light is not compressed.
    ETC2, // half the size of ASTC where nothing is transparent, but worse. The others as above.
};
struct TextureSettings {
    TextureUse use = TextureUse::Color;
    bool mips = true;
    bool compress = true; // else RGBA8 or RGBA16F
    TextureFamily family = TextureFamily::BC;
    BlockQuality quality = BlockQuality::Normal;
};
void buildTexture(const Image& image, const TextureSettings& settings, Texture& out);
// Several of one size: array layers, or the faces of cubes.
void buildTexture(Span<const Image> layers, bool cube, const TextureSettings& settings, Texture& out);

// Every mip level, down to one pixel; the first is a copy of the image. Averages colors as light, and keeps
// normals one unit long.
void buildMips(const Image& image, TextureUse use, Array<Image>& out);
// The same for the six faces of a cube, in the order above. Pixels near an edge also average those beyond it, and all count
// by how much of the sky they cover: so no edge shows in the small levels, where a face alone does not know its neighbors.
void buildCubeMips(Span<const Image> faces, TextureUse use, Array<Image> (&out)[6]);

// From a height map (its first channel, 0 to 1). `strength`: the height of white, in pixels. The edges wrap
// around, as for a texture that repeats. +y points up the image, as glTF wants it.
void normalsFromHeights(const Image& heights, f32 strength, Image& out);

// The six faces, `size` pixels wide, of a panorama of all directions (2:1, such as most .hdr files). The
// middle of the panorama is -z, and its top +y. Small faces average what they cover. F32 RGB.
void cubeFromPanorama(const Image& panorama, u32 size, Image (&faces)[6]);

// Moves the levels that are larger than `size` pixels out of a texture of one layer, largest first, and shrinks it to
// the rest. False if there are none.
bool splitLevels(Texture& texture, u32 size, Array<Array<u8>>& levels);

// One level as RGBA U8, or F32 for RGBA16F. False for BC6H, and if there is no such level.
bool textureImage(const Texture& texture, u32 layer, u32 mip, Image& out);

// DDS: 2D textures, arrays and cubes in the formats above, and BGRA, which becomes RGBA. Old files do not
// say whether colors are sRGB: then `srgb` is false.
bool decodeDds(Span<const u8> data, Texture& out, String* error = nullptr);
void encodeDds(const Texture& texture, Array<u8>& out);
// KTX2: the same, without Basis Universal and Zstandard compression.
bool decodeKtx2(Span<const u8> data, Texture& out, String* error = nullptr);

bool isTextureFile(Span<const u8> data); // DDS or KTX2, by content
bool decodeTexture(Span<const u8> data, Texture& out, String* error = nullptr);

} // namespace nt::asset
