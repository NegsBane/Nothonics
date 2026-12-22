#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Core/Hash.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::asset {
namespace {

constexpr u8 kSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
enum ColorType : u32 { kGray = 0, kRgb = 2, kPalette = 3, kGrayAlpha = 4, kRgba = 6 };

bool fail(String* error, const char* message) {
    if (error) *error = String(message);
    return false;
}

u32 readBe32(const u8* p) { return (static_cast<u32>(p[0]) << 24) | (static_cast<u32>(p[1]) << 16) | (static_cast<u32>(p[2]) << 8) | p[3]; }

u8 paeth(u8 a, u8 b, u8 c) {
    const i32 p = static_cast<i32>(a) + b - c;
    const i32 pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

struct Header {
    u32 width = 0, height = 0, depth = 0, colorType = 0, channels = 0;
    bool interlaced = false;

    u64 rowBytes(u32 pixels) const { return (static_cast<u64>(pixels) * channels * depth + 7) / 8; }
};

// The part of the image one interlacing pass covers.
struct Pass {
    u32 x, y, stepX, stepY;
    u32 columns(const Header& h) const { return h.width > x ? (h.width - x + stepX - 1) / stepX : 0; }
    u32 rows(const Header& h) const { return h.height > y ? (h.height - y + stepY - 1) / stepY : 0; }
};
constexpr Pass kWhole[1] = {{0, 0, 1, 1}};
constexpr Pass kAdam7[7] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};

bool readHeader(Span<const u8> body, Header& h, String* error) {
    if (body.size() != 13) return fail(error, "png: bad header");
    h.width = readBe32(body.data());
    h.height = readBe32(body.data() + 4);
    h.depth = body[8];
    h.colorType = body[9];
    if (h.width == 0 || h.height == 0) return fail(error, "png: empty image");
    if (static_cast<u64>(h.width) * h.height > kMaxImagePixels) return fail(error, "png: image too large");
    if (body[10] != 0 || body[11] != 0 || body[12] > 1) return fail(error, "png: unknown compression, filter or interlace method");
    h.interlaced = body[12] == 1;
    const bool small = h.depth == 1 || h.depth == 2 || h.depth == 4;
    const bool normal = h.depth == 8 || h.depth == 16;
    bool valid = false;
    switch (h.colorType) {
    case kGray: h.channels = 1; valid = small || normal; break;
    case kRgb: h.channels = 3; valid = normal; break;
    case kPalette: h.channels = 1; valid = small || h.depth == 8; break;
    case kGrayAlpha: h.channels = 2; valid = normal; break;
    case kRgba: h.channels = 4; valid = normal; break;
    default: break;
    }
    return valid || fail(error, "png: unsupported color type or bit depth");
}

// Undoes the filter of a row in place. `above` is the unfiltered row before it, or null.
bool unfilter(u8* row, const u8* above, u64 size, u32 pixelBytes, u8 filter) {
    switch (filter) {
    case 0: return true;
    case 1:
        for (u64 i = pixelBytes; i < size; ++i) row[i] = static_cast<u8>(row[i] + row[i - pixelBytes]);
        return true;
    case 2:
        for (u64 i = 0; above && i < size; ++i) row[i] = static_cast<u8>(row[i] + above[i]);
        return true;
    case 3:
        for (u64 i = 0; i < size; ++i) {
            const u32 a = i >= pixelBytes ? row[i - pixelBytes] : 0, b = above ? above[i] : 0;
            row[i] = static_cast<u8>(row[i] + (a + b) / 2);
        }
        return true;
    case 4:
        for (u64 i = 0; i < size; ++i) {
            const bool left = i >= pixelBytes;
            row[i] = static_cast<u8>(row[i] + paeth(left ? row[i - pixelBytes] : u8{0}, above ? above[i] : u8{0}, left && above ? above[i - pixelBytes] : u8{0}));
        }
        return true;
    default: return false;
    }
}

void putBe32(Array<u8>& out, u32 v) {
    out.pushAll(static_cast<u8>(v >> 24), static_cast<u8>(v >> 16), static_cast<u8>(v >> 8), static_cast<u8>(v));
}

void putChunk(Array<u8>& out, const char (&type)[5], Span<const u8> body) {
    putBe32(out, static_cast<u32>(body.size()));
    const u32 start = out.size();
    out.resize(start + 4 + static_cast<u32>(body.size()));
    __builtin_memcpy(out.data() + start, type, 4);
    if (!body.empty()) __builtin_memcpy(out.data() + start + 4, body.data(), body.size());
    putBe32(out, crc32(out.data() + start, out.size() - start));
}

} // namespace

bool decodePng(Span<const u8> data, Image& out, String* error) {
    out = Image{};
    if (data.size() < 8 || __builtin_memcmp(data.data(), kSignature, 8) != 0) return fail(error, "png: bad signature");
    Header header;
    u8 palette[256][4];
    u32 paletteSize = 0;
    bool transparent = false;    // palette with alpha, or a color key
    u16 colorKey[3] = {};
    Array<u8> compressed;
    // Chunk checksums are not verified: the image data has its own.
    for (usize position = 8; data.size() - position >= 12;) {
        const u32 size = readBe32(data.data() + position);
        const u8* type = data.data() + position + 4;
        if (size > data.size() - position - 12) return fail(error, "png: truncated chunk");
        const Span<const u8> body(data.data() + position + 8, size);
        auto is = [type](const char(&name)[5]) { return __builtin_memcmp(type, name, 4) == 0; };
        if (header.width == 0 && !is("IHDR")) return fail(error, "png: the header is missing");
        if (is("IHDR")) {
            if (header.width != 0 || !readHeader(body, header, error)) return fail(error, "png: bad header");
        } else if (is("PLTE")) {
            if (size == 0 || size % 3 != 0 || size > 768) return fail(error, "png: bad palette");
            paletteSize = size / 3;
            for (u32 i = 0; i < paletteSize; ++i) {
                for (u32 c = 0; c < 3; ++c) palette[i][c] = body[i * 3 + c];
                palette[i][3] = 255;
            }
        } else if (is("tRNS")) {
            if (header.colorType == kPalette) {
                if (size > paletteSize) return fail(error, "png: bad transparency");
                for (u32 i = 0; i < size; ++i) palette[i][3] = body[i];
                transparent = true;
            } else if (header.colorType == kGray || header.colorType == kRgb) {
                if (size != header.channels * 2) return fail(error, "png: bad transparency");
                for (u32 c = 0; c < header.channels; ++c) colorKey[c] = static_cast<u16>((body[c * 2] << 8) | body[c * 2 + 1]);
                transparent = true;
            }
        } else if (is("IDAT")) {
            const u32 at = compressed.size();
            compressed.resize(at + size);
            if (size > 0) __builtin_memcpy(compressed.data() + at, body.data(), size);
        } else if (is("IEND")) {
            break;
        } else if (!(type[0] & 0x20)) {
            return fail(error, "png: unknown critical chunk");
        }
        position += 12 + static_cast<usize>(size);
    }
    if (header.width == 0) return fail(error, "png: the header is missing");
    if (header.colorType == kPalette && paletteSize == 0) return fail(error, "png: the palette is missing");

    const Span<const Pass> passes = header.interlaced ? Span<const Pass>(kAdam7) : Span<const Pass>(kWhole);
    u64 rawSize = 0;
    for (const Pass& pass : passes) {
        if (pass.columns(header) > 0) rawSize += (header.rowBytes(pass.columns(header)) + 1) * pass.rows(header);
    }
    if (rawSize > kMaxInflatedSize) return fail(error, "png: image too large");
    Array<u8> raw;
    if (!inflateZlib(compressed.span(), raw, static_cast<u32>(rawSize))) return fail(error, "png: damaged image data");
    if (raw.size() != rawSize) return fail(error, "png: not enough image data");

    out.width = header.width;
    out.height = header.height;
    out.type = header.depth == 16 ? SampleType::U16 : SampleType::U8;
    out.channels = (header.colorType == kPalette ? 3 : header.channels) + (transparent ? 1 : 0);
    out.pixels.resize(static_cast<u32>(static_cast<u64>(header.width) * header.height * out.pixelSize()));
    const u32 filterDistance = max(header.channels * header.depth / 8, 1u);
    u8* row = raw.data();
    for (const Pass& pass : passes) {
        const u32 columns = pass.columns(header), rows = pass.rows(header);
        if (columns == 0) continue;
        const u64 rowBytes = header.rowBytes(columns);
        const u8* above = nullptr;
        for (u32 r = 0; r < rows; ++r) {
            const u8 filter = *row++;
            if (!unfilter(row, above, rowBytes, filterDistance, filter)) return fail(error, "png: bad filter");
            for (u32 x = 0; x < columns; ++x) {
                u8* to = out.at(pass.x + x * pass.stepX, pass.y + r * pass.stepY);
                u16 samples[4];
                for (u32 c = 0; c < header.channels; ++c) {
                    const u32 index = x * header.channels + c;
                    if (header.depth == 16) {
                        samples[c] = static_cast<u16>((row[index * 2] << 8) | row[index * 2 + 1]);
                    } else if (header.depth == 8) {
                        samples[c] = row[index];
                    } else {
                        const u32 bit = index * header.depth;
                        samples[c] = static_cast<u16>((row[bit / 8] >> (8 - header.depth - bit % 8)) & ((1u << header.depth) - 1));
                    }
                }
                if (header.colorType == kPalette) {
                    if (samples[0] >= paletteSize) return fail(error, "png: palette index out of range");
                    __builtin_memcpy(to, palette[samples[0]], out.channels);
                    continue;
                }
                bool isKey = transparent;
                for (u32 c = 0; c < header.channels; ++c) isKey = isKey && samples[c] == colorKey[c];
                if (header.depth == 16) {
                    if (transparent) samples[header.channels] = isKey ? 0 : 65535;
                    __builtin_memcpy(to, samples, out.pixelSize());
                } else {
                    const u32 scale = 255 / ((1u << header.depth) - 1);
                    for (u32 c = 0; c < header.channels; ++c) to[c] = static_cast<u8>(samples[c] * scale);
                    if (transparent) to[header.channels] = isKey ? 0 : 255;
                }
            }
            above = row;
            row += rowBytes;
        }
    }
    return true;
}

void encodePng(const Image& image, Array<u8>& out, CompressionLevel level) {
    NT_ASSERT(image.type != SampleType::F32, "PNG files hold 8 or 16 bit samples: convert the image first");
    out.clear();
    out.resize(8);
    __builtin_memcpy(out.data(), kSignature, 8);
    constexpr u8 kColorTypes[5] = {0, kGray, kGrayAlpha, kRgb, kRgba};
    Array<u8> header;
    putBe32(header, image.width);
    putBe32(header, image.height);
    header.pushAll(static_cast<u8>(image.sampleSize() * 8), kColorTypes[image.channels], u8{0}, u8{0}, u8{0});
    putChunk(out, "IHDR", header.span());

    // Each row with the filter that leaves the smallest differences.
    const u32 pixelBytes = image.pixelSize(), rowBytes = image.width * pixelBytes;
    Array<u8> raw, row, above, candidate;
    raw.reserve((rowBytes + 1) * image.height);
    row.resize(rowBytes);
    above.resize(rowBytes);
    candidate.resize(rowBytes);
    for (u32 y = 0; y < image.height; ++y) {
        const u8* source = image.pixels.data() + static_cast<usize>(y) * rowBytes;
        for (u32 i = 0; i < rowBytes; ++i) row[i] = image.type == SampleType::U16 ? source[i ^ 1] : source[i]; // big-endian
        const u32 start = raw.size();
        raw.resize(start + 1 + rowBytes);
        u64 bestCost = ~u64{0};
        for (u32 filter = 0; filter < (level == CompressionLevel::Store ? 1 : 5); ++filter) {
            u64 cost = 0;
            for (u32 i = 0; i < rowBytes; ++i) {
                const u8 a = i >= pixelBytes ? row[i - pixelBytes] : u8{0}, b = above[i], c = i >= pixelBytes ? above[i - pixelBytes] : u8{0};
                const u32 predicted = filter == 0 ? 0u : filter == 1 ? a : filter == 2 ? b : filter == 3 ? (a + b) / 2u : paeth(a, b, c);
                candidate[i] = static_cast<u8>(row[i] - predicted);
                cost += candidate[i] < 128 ? candidate[i] : 256u - candidate[i];
            }
            if (cost >= bestCost) continue;
            bestCost = cost;
            raw[start] = static_cast<u8>(filter);
            if (rowBytes > 0) __builtin_memcpy(raw.data() + start + 1, candidate.data(), rowBytes);
        }
        Array<u8> swapped = static_cast<Array<u8>&&>(above);
        above = static_cast<Array<u8>&&>(row);
        row = static_cast<Array<u8>&&>(swapped);
    }
    Array<u8> compressed;
    deflateZlib(raw.span(), compressed, level);
    putChunk(out, "IDAT", compressed.span());
    putChunk(out, "IEND", {});
}

} // namespace nt::asset
