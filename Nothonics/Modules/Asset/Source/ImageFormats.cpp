#include <Nothonics/Asset/Image.h>
#include <Nothonics/Math/Scalar.h>

// TGA, BMP and Radiance HDR, and the function that recognizes a file's format.

namespace nt::asset {
namespace {

bool fail(Image& out, String* error, const char* message) {
    out = Image{};
    if (error) *error = String(message);
    return false;
}

u32 readLe16(const u8* p) { return p[0] | (static_cast<u32>(p[1]) << 8); }
u32 readLe32(const u8* p) { return readLe16(p) | (readLe16(p + 2) << 16); }
u8 from5(u32 v) { return static_cast<u8>(((v & 31) * 255 + 15) / 31); }

bool prepare(Image& out, u32 width, u32 height, u32 channels, SampleType type) {
    if (width == 0 || height == 0 || static_cast<u64>(width) * height > kMaxImagePixels) return false;
    if (static_cast<u64>(width) * height * channels * (type == SampleType::F32 ? 4 : 1) > 0xFFFFFFFFull) return false;
    out.width = width;
    out.height = height;
    out.channels = channels;
    out.type = type;
    out.pixels.resize(width * height * out.pixelSize());
    return true;
}

bool startsWith(Span<const u8> data, const char* text, usize size) { return data.size() >= size && __builtin_memcmp(data.data(), text, size) == 0; }

// --- TGA -----------------------------------------------------------------------------------------------

struct TgaHeader {
    u32 idSize, mapType, type, mapFirst, mapCount, mapBits, width, height, bits, descriptor;
    bool runLength() const { return type >= 8; }
    u32 kind() const { return type & 7; } // 1: palette, 2: color, 3: gray
};

// TGA files have no signature: the header has to make sense.
bool readTgaHeader(Span<const u8> data, TgaHeader& h) {
    if (data.size() < 18) return false;
    const u8* p = data.data();
    h = {p[0], p[1], p[2], readLe16(p + 3), readLe16(p + 5), p[7], readLe16(p + 12), readLe16(p + 14), p[16], p[17]};
    if (h.width == 0 || h.height == 0 || h.mapType > 1 || (h.descriptor & 0xC0) != 0) return false;
    const bool mapBits = h.mapBits == 15 || h.mapBits == 16 || h.mapBits == 24 || h.mapBits == 32;
    switch (h.type) {
    case 1:
    case 9: return h.mapType == 1 && mapBits && h.mapCount > 0 && h.bits == 8;
    case 2:
    case 10: return h.bits == 15 || h.bits == 16 || h.bits == 24 || h.bits == 32;
    case 3:
    case 11: return h.bits == 8 || h.bits == 16;
    default: return false;
    }
}

// A stored color as RGBA.
void tgaColor(const u8* p, u32 bits, bool alphaBit, u8* rgba) {
    if (bits <= 16) {
        const u32 v = readLe16(p);
        rgba[0] = from5(v >> 10);
        rgba[1] = from5(v >> 5);
        rgba[2] = from5(v);
        rgba[3] = alphaBit && (v & 0x8000) == 0 ? 0 : 255;
    } else {
        rgba[0] = p[2];
        rgba[1] = p[1];
        rgba[2] = p[0];
        rgba[3] = bits == 32 ? p[3] : 255;
    }
}

// --- BMP -----------------------------------------------------------------------------------------------

// A channel of a pixel, by its bit mask.
struct Channel {
    u32 shift = 0, maximum = 0;
    void set(u32 mask) {
        shift = mask ? static_cast<u32>(__builtin_ctz(mask)) : 0;
        maximum = mask >> shift;
    }
    u8 of(u32 pixel) const { return maximum ? static_cast<u8>((static_cast<u64>((pixel >> shift) & maximum) * 255 + maximum / 2) / maximum) : u8{0}; }
};

} // namespace

bool decodeTga(Span<const u8> data, Image& out, String* error) {
    out = Image{};
    TgaHeader h;
    if (!readTgaHeader(data, h)) return fail(out, error, "tga: bad header");
    const u8* p = data.data() + 18;
    const u8* const end = data.data() + data.size();
    const u32 mapBytes = (h.mapBits + 7) / 8, stored = (h.bits + 7) / 8;
    const usize mapSize = h.mapType ? static_cast<usize>(h.mapCount) * mapBytes : 0;
    if (static_cast<usize>(end - p) < h.idSize + mapSize) return fail(out, error, "tga: truncated");
    p += h.idSize;
    const u8* const map = p;
    p += mapSize;
    // A run is at most 128 pixels: a short file cannot hold a large image.
    const u64 pixels = static_cast<u64>(h.width) * h.height;
    const u64 least = h.runLength() ? (pixels + 127) / 128 * (1 + stored) : pixels * stored;
    if (static_cast<u64>(end - p) < least) return fail(out, error, "tga: truncated");

    const u32 alphaBits = h.descriptor & 15, colorBits = h.kind() == 1 ? h.mapBits : h.bits;
    const bool alpha = h.kind() != 3 && (colorBits == 32 || (colorBits == 16 && alphaBits > 0));
    const u32 channels = h.kind() == 3 ? stored : alpha ? 4 : 3;
    if (!prepare(out, h.width, h.height, channels, SampleType::U8)) return fail(out, error, "tga: image too large");
    u32 run = 0;
    bool repeat = false;
    const u8* pixel = nullptr;
    for (u32 row = 0; row < h.height; ++row) {
        const u32 y = h.descriptor & 0x20 ? row : h.height - 1 - row;
        for (u32 column = 0; column < h.width; ++column) {
            if (!h.runLength() || run == 0 || !repeat) {
                if (h.runLength() && run == 0) {
                    if (p >= end) return fail(out, error, "tga: truncated");
                    run = (*p & 127) + 1u;
                    repeat = (*p++ & 128) != 0;
                }
                if (static_cast<usize>(end - p) < stored) return fail(out, error, "tga: truncated");
                pixel = p;
                p += stored;
            }
            if (run > 0) --run;
            u8* to = out.at(h.descriptor & 0x10 ? h.width - 1 - column : column, y);
            if (h.kind() == 3) {
                for (u32 c = 0; c < stored; ++c) to[c] = pixel[c];
                continue;
            }
            u8 rgba[4];
            if (h.kind() == 1) {
                const u32 index = *pixel;
                if (index < h.mapFirst || index - h.mapFirst >= h.mapCount) return fail(out, error, "tga: a color outside the palette");
                tgaColor(map + static_cast<usize>(index - h.mapFirst) * mapBytes, h.mapBits, alpha, rgba);
            } else {
                tgaColor(pixel, h.bits, alpha, rgba);
            }
            for (u32 c = 0; c < channels; ++c) to[c] = rgba[c];
        }
    }
    return true;
}

bool decodeBmp(Span<const u8> data, Image& out, String* error) {
    out = Image{};
    if (!startsWith(data, "BM", 2)) return fail(out, error, "bmp: bad signature");
    if (data.size() < 26) return fail(out, error, "bmp: truncated");
    const u8* const base = data.data();
    const u32 offset = readLe32(base + 10), headerSize = readLe32(base + 14);
    if (headerSize < 12 || headerSize > data.size() - 14) return fail(out, error, "bmp: bad header");
    const u8* const h = base + 14;
    const bool old = headerSize == 12; // OS/2: 16-bit sizes, 3-byte palette entries
    if (!old && headerSize < 40) return fail(out, error, "bmp: bad header");
    const i64 signedHeight = old ? static_cast<i64>(readLe16(h + 6)) : static_cast<i32>(readLe32(h + 8));
    const u32 width = old ? readLe16(h + 4) : readLe32(h + 4);
    const bool topDown = signedHeight < 0;
    const u32 height = static_cast<u32>(topDown ? -signedHeight : signedHeight);
    const u32 bits = readLe16(h + (old ? 10 : 14)), compression = old ? 0 : readLe32(h + 16);
    const bool rle = compression == 1 || compression == 2, masks = compression == 3 || compression == 6;
    if (width == 0 || height == 0 || static_cast<u64>(width) * height > kMaxImagePixels) return fail(out, error, "bmp: bad size");
    if (bits != 1 && bits != 4 && bits != 8 && bits != 16 && bits != 24 && bits != 32) return fail(out, error, "bmp: unsupported bit depth");
    if ((compression > 3 && compression != 6) || (compression == 1 && bits != 8) || (compression == 2 && bits != 4) ||
        (masks && bits != 16 && bits != 32) || (rle && topDown)) {
        return fail(out, error, "bmp: unsupported compression");
    }

    Channel channel[4];
    channel[0].set(bits == 16 ? 0x7C00 : 0xFF0000);
    channel[1].set(bits == 16 ? 0x03E0 : 0x00FF00);
    channel[2].set(bits == 16 ? 0x001F : 0x0000FF);
    usize position = 14 + static_cast<usize>(headerSize);
    if (masks) {
        // In the header from version 2 on, behind it before.
        const u32 count = headerSize >= 56 || compression == 6 ? 4 : 3;
        if (data.size() - 54 < count * 4) return fail(out, error, "bmp: truncated");
        for (u32 i = 0; i < count; ++i) channel[i].set(readLe32(base + 54 + i * 4));
        if (headerSize == 40) position += count * 4;
    }
    const bool alpha = channel[3].maximum != 0;

    u8 palette[256][3] = {};
    if (bits <= 8) {
        const u32 entry = old ? 3 : 4;
        u32 count = old ? 0 : readLe32(h + 32);
        if (count == 0 || count > (1u << bits)) count = 1u << bits;
        if (offset > position) count = min(count, static_cast<u32>((offset - position) / entry));
        if (data.size() - position < static_cast<usize>(count) * entry) return fail(out, error, "bmp: truncated");
        for (u32 i = 0; i < count; ++i) {
            for (u32 c = 0; c < 3; ++c) palette[i][c] = base[position + i * entry + 2 - c];
        }
    }
    if (offset > data.size()) return fail(out, error, "bmp: truncated");
    const u8* p = base + offset;
    const u8* const end = base + data.size();
    const u64 stride = (static_cast<u64>(width) * bits + 31) / 32 * 4;
    if (!rle && static_cast<u64>(end - p) < stride * height) return fail(out, error, "bmp: truncated");
    // An escape can end the picture early, but no pixel comes from nothing by the thousands.
    if (rle && static_cast<u64>(end - p) * 1024 < static_cast<u64>(width) * height) return fail(out, error, "bmp: truncated");
    if (!prepare(out, width, height, alpha ? 4 : 3, SampleType::U8)) return fail(out, error, "bmp: image too large");

    if (rle) {
        for (u32 i = 0; i < width * height; ++i) __builtin_memcpy(out.pixels.data() + static_cast<usize>(i) * 3, palette[0], 3);
        u32 x = 0, y = 0;
        auto put = [&](u32 index) {
            if (x < width && y < height) __builtin_memcpy(out.at(x, height - 1 - y), palette[index], 3);
            ++x;
        };
        while (end - p >= 2 && y < height) {
            const u32 count = *p++, value = *p++;
            if (count > 0) {
                for (u32 i = 0; i < count; ++i) put(bits == 8 ? value : i & 1 ? value & 15 : value >> 4);
            } else if (value == 0) {
                x = 0;
                ++y;
            } else if (value == 1) {
                break;
            } else if (value == 2) {
                if (end - p < 2) break;
                x += *p++;
                y += *p++;
            } else {
                const u32 bytes = bits == 8 ? value : (value + 1) / 2, padded = (bytes + 1) & ~1u;
                if (static_cast<usize>(end - p) < bytes) return fail(out, error, "bmp: truncated");
                for (u32 i = 0; i < value; ++i) put(bits == 8 ? p[i] : i & 1 ? p[i / 2] & 15 : p[i / 2] >> 4);
                p += min(static_cast<usize>(padded), static_cast<usize>(end - p));
            }
        }
        return true;
    }
    for (u32 row = 0; row < height; ++row, p += stride) {
        u8* to = out.at(0, topDown ? row : height - 1 - row);
        for (u32 x = 0; x < width; ++x, to += out.channels) {
            if (bits <= 8) {
                const u32 bit = x * bits, index = (p[bit / 8] >> (8 - bits - bit % 8)) & ((1u << bits) - 1);
                __builtin_memcpy(to, palette[index], 3);
            } else if (bits == 24) {
                to[0] = p[x * 3 + 2];
                to[1] = p[x * 3 + 1];
                to[2] = p[x * 3];
            } else {
                const u32 pixel = bits == 16 ? readLe16(p + x * 2) : readLe32(p + x * 4);
                for (u32 c = 0; c < out.channels; ++c) to[c] = channel[c].of(pixel);
            }
        }
    }
    return true;
}

bool decodeHdr(Span<const u8> data, Image& out, String* error) {
    out = Image{};
    if (!startsWith(data, "#?", 2)) return fail(out, error, "hdr: bad signature");
    const u8* p = data.data();
    const u8* const end = p + data.size();
    auto line = [&]() {
        const u8* const start = p;
        while (p < end && *p != '\n') ++p;
        const StringView text(reinterpret_cast<const char*>(start), static_cast<usize>(p - start));
        if (p < end) ++p;
        return text;
    };
    // Lines of variables, an empty line, then the size: "-Y height +X width" for rows from the top.
    line();
    for (;;) {
        if (p >= end) return fail(out, error, "hdr: truncated");
        const StringView text = line();
        if (text.empty()) break;
        if (text.startsWith("FORMAT=") && !text.startsWith("FORMAT=32-bit_rle_rgbe")) return fail(out, error, "hdr: unsupported format");
    }
    const StringView size = line();
    u32 numbers[2] = {}, at = 0;
    char sign[2] = {}, axis[2] = {};
    for (u32 i = 0; i < 2; ++i) {
        while (at < size.size() && size[at] == ' ') ++at;
        if (size.size() - at < 4) return fail(out, error, "hdr: bad size");
        sign[i] = size[at];
        axis[i] = size[at + 1];
        for (at += 3; at < size.size() && size[at] >= '0' && size[at] <= '9'; ++at) {
            if (numbers[i] > 1000000) return fail(out, error, "hdr: bad size");
            numbers[i] = numbers[i] * 10 + static_cast<u32>(size[at] - '0');
        }
    }
    if (axis[0] != 'Y' || axis[1] != 'X') return fail(out, error, "hdr: unsupported orientation");
    const u32 height = numbers[0], width = numbers[1];
    if (static_cast<u64>(end - p) * 64 < static_cast<u64>(width) * height) return fail(out, error, "hdr: truncated");
    if (!prepare(out, width, height, 3, SampleType::F32)) return fail(out, error, "hdr: bad size");

    Array<u8> scanline; // R, G, B and exponents, one after the other
    scanline.resize(width * 4);
    for (u32 row = 0; row < height; ++row) {
        if (width >= 8 && width < 32768 && end - p >= 4 && p[0] == 2 && p[1] == 2 && p[2] < 128) {
            if (((static_cast<u32>(p[2]) << 8) | p[3]) != width) return fail(out, error, "hdr: damaged data");
            p += 4;
            for (u32 c = 0; c < 4; ++c) {
                for (u32 x = 0; x < width;) {
                    if (end - p < 2) return fail(out, error, "hdr: truncated");
                    const bool repeat = *p > 128;
                    const u32 count = repeat ? *p - 128u : *p;
                    ++p;
                    if (count == 0 || count > width - x || (!repeat && static_cast<usize>(end - p) < count)) return fail(out, error, "hdr: damaged data");
                    if (repeat) __builtin_memset(scanline.data() + c * width + x, *p++, count);
                    else __builtin_memcpy(scanline.data() + c * width + x, p, count);
                    if (!repeat) p += count;
                    x += count;
                }
            }
        } else {
            // Plain pixels, or the old run-length form: (1, 1, 1, n) repeats the pixel before n times.
            u32 shift = 0;
            for (u32 x = 0; x < width;) {
                if (end - p < 4) return fail(out, error, "hdr: truncated");
                if (p[0] == 1 && p[1] == 1 && p[2] == 1 && x > 0) {
                    if (shift > 16) return fail(out, error, "hdr: damaged data");
                    const u32 count = min(static_cast<u32>(p[3]) << shift, width - x);
                    for (u32 i = 0; i < count; ++i, ++x) {
                        for (u32 c = 0; c < 4; ++c) scanline[c * width + x] = scanline[c * width + x - 1];
                    }
                    shift += 8;
                } else {
                    for (u32 c = 0; c < 4; ++c) scanline[c * width + x] = p[c];
                    ++x;
                    shift = 0;
                }
                p += 4;
            }
        }
        const u32 y = sign[0] == '-' ? row : height - 1 - row;
        for (u32 x = 0; x < width; ++x) {
            const u32 exponent = scanline[3 * width + x];
            // 2^(exponent - 136); values too small for a normal float are black.
            const f32 scale = exponent >= 10 ? bitCast<f32>((exponent - 9) << 23) : 0.0f;
            f32 rgb[3];
            for (u32 c = 0; c < 3; ++c) rgb[c] = static_cast<f32>(scanline[c * width + x]) * scale;
            __builtin_memcpy(out.at(sign[1] == '+' ? x : width - 1 - x, y), rgb, sizeof(rgb));
        }
    }
    return true;
}

ImageFormat imageFormat(Span<const u8> data) {
    if (startsWith(data, "\x89PNG", 4)) return ImageFormat::Png;
    if (startsWith(data, "\xFF\xD8\xFF", 3)) return ImageFormat::Jpeg;
    if (startsWith(data, "#?", 2)) return ImageFormat::Hdr;
    if (startsWith(data, "BM", 2)) return ImageFormat::Bmp;
    TgaHeader header;
    return readTgaHeader(data, header) ? ImageFormat::Tga : ImageFormat::Unknown;
}

bool decodeImage(Span<const u8> data, Image& out, String* error) {
    switch (imageFormat(data)) {
    case ImageFormat::Png: return decodePng(data, out, error);
    case ImageFormat::Jpeg: return decodeJpeg(data, out, error);
    case ImageFormat::Hdr: return decodeHdr(data, out, error);
    case ImageFormat::Bmp: return decodeBmp(data, out, error);
    case ImageFormat::Tga: return decodeTga(data, out, error);
    case ImageFormat::Unknown: break;
    }
    return fail(out, error, "image: unknown format");
}

} // namespace nt::asset
