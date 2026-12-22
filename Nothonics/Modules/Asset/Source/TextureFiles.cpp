#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Core/BinaryStream.h>
#include <Nothonics/Core/Compression.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::asset {
namespace {

bool fail(String* error, const char* message) {
    if (error) *error = message;
    return false;
}

struct NumberedFormat {
    u32 number;
    TextureFormat format;
    bool srgb;
};
constexpr NumberedFormat kDxgi[] = {
    {61, TextureFormat::R8, false},    {49, TextureFormat::RG8, false},  {28, TextureFormat::RGBA8, false}, {29, TextureFormat::RGBA8, true},
    {10, TextureFormat::RGBA16F, false}, {71, TextureFormat::BC1, false}, {72, TextureFormat::BC1, true},    {77, TextureFormat::BC3, false},
    {78, TextureFormat::BC3, true},    {80, TextureFormat::BC4, false},  {83, TextureFormat::BC5, false},   {95, TextureFormat::BC6H, false},
    {98, TextureFormat::BC7, false},   {99, TextureFormat::BC7, true},    {134, TextureFormat::ASTC4x4, false}, {135, TextureFormat::ASTC4x4, true},
    // DDS has no numbers for these. No other program reads them; they are those of Vulkan, moved out of the way.
    {0x10093, TextureFormat::ETC2, false}, {0x10094, TextureFormat::ETC2, true}, {0x10097, TextureFormat::ETC2A, false}, {0x10098, TextureFormat::ETC2A, true},
    {0x10099, TextureFormat::EACR, false}, {0x1009B, TextureFormat::EACRG, false},
};
constexpr u32 kDxgiBgra = 87, kDxgiBgraSrgb = 91;
constexpr NumberedFormat kVulkan[] = {
    {9, TextureFormat::R8, false},      {16, TextureFormat::RG8, false},  {37, TextureFormat::RGBA8, false}, {43, TextureFormat::RGBA8, true},
    {97, TextureFormat::RGBA16F, false}, {131, TextureFormat::BC1, false}, {132, TextureFormat::BC1, true},   {133, TextureFormat::BC1, false},
    {134, TextureFormat::BC1, true},    {137, TextureFormat::BC3, false}, {138, TextureFormat::BC3, true},   {139, TextureFormat::BC4, false},
    {141, TextureFormat::BC5, false},   {143, TextureFormat::BC6H, false}, {145, TextureFormat::BC7, false}, {146, TextureFormat::BC7, true},
    {147, TextureFormat::ETC2, false},  {148, TextureFormat::ETC2, true},  {151, TextureFormat::ETC2A, false}, {152, TextureFormat::ETC2A, true},
    {153, TextureFormat::EACR, false},  {155, TextureFormat::EACRG, false}, {157, TextureFormat::ASTC4x4, false}, {158, TextureFormat::ASTC4x4, true},
};

template <usize N>
bool find(const NumberedFormat (&formats)[N], u32 number, Texture& out) {
    for (const NumberedFormat& f : formats) {
        if (f.number != number) continue;
        out.format = f.format;
        out.srgb = f.srgb;
        return true;
    }
    return false;
}

constexpr u32 fourCC(char a, char b, char c, char d) {
    return static_cast<u32>(a) | (static_cast<u32>(b) << 8) | (static_cast<u32>(c) << 16) | (static_cast<u32>(d) << 24);
}

struct DdsHeader {
    u32 magic;
    u32 size, flags, height, width, pitch, depth, mips, reserved[11];
    u32 formatSize, formatFlags, fourCC, bits, masks[4];
    u32 caps, caps2, caps3, caps4, reserved2;
};
struct DdsExtension {
    u32 format, dimension, flags, layers, flags2;
};
static_assert(sizeof(DdsHeader) == 128 && sizeof(DdsExtension) == 20);

constexpr u32 kStreamedMagic = fourCC('N', 'T', 'S', 'M');
constexpr u32 kDdsMagic = fourCC('D', 'D', 'S', ' ');
constexpr u8 kKtx2Magic[12] = {0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};

// False if the sizes make no sense. A file cannot be believed about them: they decide how much memory is taken.
bool sensible(const Texture& t) {
    if (t.width == 0 || t.height == 0 || t.width > kMaxTextureSize || t.height > kMaxTextureSize || t.layers == 0 || t.layers > 4096 || t.mips == 0) return false;
    if (t.cube && (t.layers % 6 != 0 || t.width != t.height)) return false;
    return t.mips <= 32u - static_cast<u32>(__builtin_clz(max(t.width, t.height)));
}

u64 dataSize(const Texture& t) {
    u64 chain = 0;
    for (u32 m = 0; m < t.mips; ++m) chain += textureLevelSize(t.format, max(t.width >> m, 1u), max(t.height >> m, 1u));
    return chain * t.layers;
}

} // namespace

bool decodeDds(Span<const u8> data, Texture& out, String* error) {
    DdsHeader h;
    if (data.size() < sizeof(h)) return fail(error, "dds: not a DDS file");
    copyMemory(&h, data.data(), sizeof(h));
    if (h.magic != kDdsMagic || h.size != 124 || h.formatSize != 32) return fail(error, "dds: not a DDS file");
    usize position = sizeof(h);
    Texture t;
    t.width = h.width;
    t.height = h.height;
    t.mips = max(h.mips, 1u);
    if (h.reserved[0] == kStreamedMagic) {
        const u32 levels = h.reserved[1], w = h.reserved[2], tall = h.reserved[3];
        if (levels == 0 || levels > 14 || w > kMaxTextureSize || tall > kMaxTextureSize || max(w >> levels, 1u) != t.width || max(tall >> levels, 1u) != t.height) {
            return fail(error, "dds: damaged");
        }
        t.streamedMips = levels;
        t.fullWidth = w;
        t.fullHeight = tall;
    }
    bool bgra = false, known = true;
    constexpr u32 kVolume = 0x200000, kCube = 0x200, kAllFaces = 0xFC00;
    if (h.caps2 & kVolume) return fail(error, "dds: 3D textures are not supported");
    if (h.formatFlags & 4) {
        switch (h.fourCC) {
        case fourCC('D', 'X', '1', '0'): {
            DdsExtension e;
            if (data.size() - position < sizeof(e)) return fail(error, "dds: truncated");
            copyMemory(&e, data.data() + position, sizeof(e));
            position += sizeof(e);
            if (e.dimension != 3) return fail(error, "dds: only 2D textures are supported");
            bgra = e.format == kDxgiBgra || e.format == kDxgiBgraSrgb;
            known = bgra || find(kDxgi, e.format, t);
            if (bgra) t.srgb = e.format == kDxgiBgraSrgb;
            t.cube = (e.flags & 4) != 0;
            if (e.layers > 4096) return fail(error, "dds: bad size");
            t.layers = e.layers * (t.cube ? 6 : 1);
            break;
        }
        case fourCC('D', 'X', 'T', '1'): t.format = TextureFormat::BC1; break;
        case fourCC('D', 'X', 'T', '5'): t.format = TextureFormat::BC3; break;
        case fourCC('A', 'T', 'I', '1'):
        case fourCC('B', 'C', '4', 'U'): t.format = TextureFormat::BC4; break;
        case fourCC('A', 'T', 'I', '2'):
        case fourCC('B', 'C', '5', 'U'): t.format = TextureFormat::BC5; break;
        case 113: t.format = TextureFormat::RGBA16F; break;
        default: known = false;
        }
    } else if (h.bits == 32 && h.masks[1] == 0xFF00) {
        bgra = h.masks[0] == 0xFF0000 && h.masks[2] == 0xFF;
        known = bgra || (h.masks[0] == 0xFF && h.masks[2] == 0xFF0000);
    } else if (h.bits == 8 && h.masks[0] == 0xFF) {
        t.format = TextureFormat::R8;
    } else {
        known = false;
    }
    if (!known) return fail(error, "dds: this pixel format is not supported");
    if ((h.caps2 & kCube) && !t.cube) {
        if ((h.caps2 & kAllFaces) != kAllFaces) return fail(error, "dds: a cube without all its faces");
        t.cube = true;
        t.layers = 6;
    }
    if (!sensible(t)) return fail(error, "dds: bad size");
    const u64 size = dataSize(t);
    if (size > data.size() - position) return fail(error, "dds: truncated");
    t.data.resize(static_cast<u32>(size));
    copyMemory(t.data.data(), data.data() + position, static_cast<usize>(size));
    if (bgra) {
        const bool opaque = !(h.formatFlags & 4) && h.masks[3] == 0;
        for (u32 i = 0; i + 3 < t.data.size(); i += 4) {
            swap(t.data[i], t.data[i + 2]);
            if (opaque) t.data[i + 3] = 255;
        }
    }
    out = static_cast<Texture&&>(t);
    return true;
}

void encodeDds(const Texture& texture, Array<u8>& out) {
    DdsHeader h{};
    h.magic = kDdsMagic;
    h.size = 124;
    h.flags = 0x1 | 0x2 | 0x4 | 0x1000 | (texture.mips > 1 ? 0x20000 : 0) | (isBlockFormat(texture.format) ? 0x80000 : 0x8);
    h.height = texture.height;
    h.width = texture.width;
    h.pitch = static_cast<u32>(textureLevelSize(texture.format, texture.width, isBlockFormat(texture.format) ? texture.height : 1));
    h.depth = 1;
    h.mips = texture.mips;
    if (texture.streamedMips > 0) { // other programs ignore this and see a small texture
        h.reserved[0] = kStreamedMagic;
        h.reserved[1] = texture.streamedMips;
        h.reserved[2] = texture.fullWidth;
        h.reserved[3] = texture.fullHeight;
    }
    h.formatSize = 32;
    h.formatFlags = 4;
    h.fourCC = fourCC('D', 'X', '1', '0');
    h.caps = 0x1000 | (texture.mips > 1 ? 0x400008 : 0) | (texture.layers > 1 ? 0x8 : 0);
    h.caps2 = texture.cube ? 0xFE00 : 0;
    DdsExtension e{};
    for (const NumberedFormat& f : kDxgi) {
        if (f.format == texture.format && (e.format == 0 || f.srgb == texture.srgb)) e.format = f.number;
    }
    e.dimension = 3;
    e.flags = texture.cube ? 4 : 0;
    e.layers = texture.cube ? texture.layers / 6 : texture.layers;
    out.clear();
    out.resize(static_cast<u32>(sizeof(h) + sizeof(e)) + texture.data.size());
    copyMemory(out.data(), &h, sizeof(h));
    copyMemory(out.data() + sizeof(h), &e, sizeof(e));
    if (!texture.data.empty()) copyMemory(out.data() + sizeof(h) + sizeof(e), texture.data.data(), texture.data.size());
}

bool decodeKtx2(Span<const u8> data, Texture& out, String* error) {
    if (data.size() < 80 || __builtin_memcmp(data.data(), kKtx2Magic, 12) != 0) return fail(error, "ktx2: not a KTX2 file");
    BinaryReader in(data.subspan(12));
    const u32 format = in.read<u32>();
    in.read<u32>(); // the size of the type, for swapping bytes
    Texture t;
    t.width = in.read<u32>();
    t.height = in.read<u32>();
    const u32 depth = in.read<u32>(), layers = in.read<u32>(), faces = in.read<u32>(), levels = in.read<u32>(), packing = in.read<u32>();
    for (u32 i = 0; i < 4; ++i) in.read<u32>(); // descriptions
    for (u32 i = 0; i < 2; ++i) in.read<u64>(); // global data of other packings
    if (depth > 1) return fail(error, "ktx2: 3D textures are not supported");
    if (packing != 0 && packing != 3) return fail(error, "ktx2: Basis Universal and Zstandard are not supported");
    if (!find(kVulkan, format, t)) return fail(error, "ktx2: this pixel format is not supported");
    if ((faces != 1 && faces != 6) || layers > 4096) return fail(error, "ktx2: bad size");
    t.cube = faces == 6;
    t.layers = max(layers, 1u) * faces;
    t.mips = max(levels, 1u);
    if (!sensible(t)) return fail(error, "ktx2: bad size");
    const u64 total = dataSize(t), chain = total / t.layers;
    // Even the best packing takes a thousandth; memory is not taken for less.
    if (total > kMaxU32 / 2 || total / 1100 > data.size()) return fail(error, "ktx2: truncated");
    t.data.resize(static_cast<u32>(total));
    u64 place = 0; // of this mip in each layer's chain
    for (u32 m = 0; m < t.mips; ++m) {
        const u64 offset = in.read<u64>(), stored = in.read<u64>();
        in.read<u64>(); // the size without packing, which is known
        const u64 bytes = textureLevelSize(t.format, max(t.width >> m, 1u), max(t.height >> m, 1u)), size = bytes * t.layers;
        if (in.failed() || offset > data.size() || stored > data.size() - offset) return fail(error, "ktx2: truncated");
        Span<const u8> level(data.data() + offset, static_cast<usize>(stored));
        Array<u8> unpacked;
        if (packing == 3) {
            if (!inflateZlib(level, unpacked, static_cast<u32>(size))) return fail(error, "ktx2: damaged data");
            level = unpacked.span();
        }
        if (level.size() < size) return fail(error, "ktx2: truncated");
        for (u32 l = 0; l < t.layers; ++l) copyMemory(t.data.data() + chain * l + place, level.data() + bytes * l, static_cast<usize>(bytes));
        place += bytes;
    }
    out = static_cast<Texture&&>(t);
    return true;
}

bool splitLevels(Texture& texture, u32 size, Array<Array<u8>>& levels) {
    levels.clear();
    if (texture.layers != 1 || texture.streamedMips > 0) return false;
    u32 count = 0;
    while (count + 1 < texture.mips && max(texture.width >> count, texture.height >> count) > size) ++count;
    if (count == 0) return false;
    usize taken = 0;
    for (u32 mip = 0; mip < count; ++mip) {
        const Span<const u8> level = texture.level(0, mip);
        Array<u8>& out = levels.emplace();
        out.resize(static_cast<u32>(level.size()));
        copyMemory(out.data(), level.data(), level.size());
        taken += level.size();
    }
    Array<u8> rest;
    rest.resize(static_cast<u32>(texture.data.size() - taken));
    copyMemory(rest.data(), texture.data.data() + taken, rest.size());
    texture.data = static_cast<Array<u8>&&>(rest);
    texture.fullWidth = texture.width;
    texture.fullHeight = texture.height;
    texture.streamedMips = count;
    texture.width = max(texture.width >> count, 1u);
    texture.height = max(texture.height >> count, 1u);
    texture.mips -= count;
    return true;
}

bool isTextureFile(Span<const u8> data) {
    return (data.size() >= 4 && __builtin_memcmp(data.data(), "DDS ", 4) == 0) || (data.size() >= 12 && __builtin_memcmp(data.data(), kKtx2Magic, 12) == 0);
}

bool decodeTexture(Span<const u8> data, Texture& out, String* error) {
    if (!isTextureFile(data)) return fail(error, "texture: neither DDS nor KTX2");
    return data[0] == 'D' ? decodeDds(data, out, error) : decodeKtx2(data, out, error);
}

} // namespace nt::asset
