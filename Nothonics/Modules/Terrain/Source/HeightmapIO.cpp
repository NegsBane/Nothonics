#include <Nothonics/Asset/Image.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/HeightmapIO.h>

namespace nt::terrain {

// --- Export ----------------------------------------------------------------------------------------------

namespace {

Vec2 resolveRange(const Heightfield& field, HeightmapRange range) {
    if (range.maxHeight > range.minHeight) return Vec2{range.minHeight, range.maxHeight};
    const Vec2 r = field.range();
    return Vec2{r.x + field.origin().y, r.y + field.origin().y};
}

u16 quantize(f32 h, Vec2 r) { return static_cast<u16>(clamp((h - r.x) / max(r.y - r.x, 1e-20f), 0.0f, 1.0f) * 65535.0f + 0.5f); }

} // namespace

bool exportHeightmap(const Heightfield& field, HeightmapFormat format, HeightmapRange range, Array<u8>& out) {
    out.clear();
    if (!field.valid()) return false;
    const Vec2 r = resolveRange(field, range);
    const u32 w = field.columns(), h = field.rows();
    const f32 base = field.origin().y;
    switch (format) {
    case HeightmapFormat::Raw16:
        for (f32 v : field.heights()) {
            const u16 q = quantize(v + base, r);
            out.push(static_cast<u8>(q));
            out.push(static_cast<u8>(q >> 8));
        }
        return true;
    case HeightmapFormat::Raw32:
        out.resize(w * h * 4);
        for (u32 i = 0; i < w * h; ++i) {
            const f32 v = field.heights()[i] + base;
            __builtin_memcpy(out.data() + i * 4, &v, 4);
        }
        return true;
    case HeightmapFormat::Pgm: {
        String header = String::format("P5\n%u %u\n65535\n", w, h);
        for (u32 i = 0; i < header.size(); ++i) out.push(static_cast<u8>(header[i]));
        for (f32 v : field.heights()) {
            const u16 q = quantize(v + base, r);
            out.push(static_cast<u8>(q >> 8)); // big-endian
            out.push(static_cast<u8>(q));
        }
        return true;
    }
    case HeightmapFormat::Png: {
        asset::Image image;
        image.width = w;
        image.height = h;
        image.channels = 1;
        image.type = asset::SampleType::U16;
        image.pixels.resize(w * h * 2);
        for (u32 z = 0; z < h; ++z) {
            for (u32 x = 0; x < w; ++x) {
                const u16 q = quantize(field.height(x, z) + base, r);
                __builtin_memcpy(image.at(x, z), &q, 2);
            }
        }
        asset::encodePng(image, out);
        return true;
    }
    }
    return false;
}

// --- Import ----------------------------------------------------------------------------------------------

namespace {

bool fail(String* error, const char* message) {
    if (error) *error = String(message);
    return false;
}

} // namespace

bool importHeightmap(Span<const u8> data, HeightmapFormat format, HeightmapRange range, f32 spacing, Heightfield& out, String* error, u32 columns, u32 rows) {
    Array<f32> values; // normalized, or meters for Raw32
    u32 w = columns, h = rows;
    const u32 sampleSize = format == HeightmapFormat::Raw32 ? 4 : 2;
    if (format == HeightmapFormat::Raw16 || format == HeightmapFormat::Raw32) {
        const u32 samples = static_cast<u32>(data.size() / sampleSize);
        if (w == 0 || h == 0) {
            w = h = static_cast<u32>(sqrt(static_cast<f32>(samples)) + 0.5f);
        }
        if (w < 2 || h < 2 || static_cast<u64>(w) * h * sampleSize > data.size()) return fail(error, "raw: size does not match the data");
        values.resize(w * h);
        for (u32 i = 0; i < w * h; ++i) {
            if (format == HeightmapFormat::Raw32) __builtin_memcpy(&values[i], data.data() + i * 4, 4);
            else values[i] = static_cast<f32>(static_cast<u32>(data[i * 2]) | (static_cast<u32>(data[i * 2 + 1]) << 8)) / 65535.0f;
        }
    } else if (format == HeightmapFormat::Pgm) {
        // Header: P5, width, height, maxval (whitespace and comments between).
        usize pos = 0;
        auto token = [&](u32& value) {
            for (;;) {
                while (pos < data.size() && (data[pos] == ' ' || data[pos] == '\n' || data[pos] == '\r' || data[pos] == '\t')) ++pos;
                if (pos < data.size() && data[pos] == '#') {
                    while (pos < data.size() && data[pos] != '\n') ++pos;
                    continue;
                }
                break;
            }
            value = 0;
            bool any = false;
            while (pos < data.size() && data[pos] >= '0' && data[pos] <= '9') {
                value = min(value * 10 + (data[pos++] - '0'), 1u << 24); // larger than any image
                any = true;
            }
            return any;
        };
        if (data.size() < 2 || data[0] != 'P' || data[1] != '5') return fail(error, "pgm: not a binary PGM");
        pos = 2;
        u32 maxval = 0;
        if (!token(w) || !token(h) || !token(maxval) || maxval == 0 || maxval > 65535) return fail(error, "pgm: bad header");
        ++pos; // one whitespace byte
        const u32 bytes = maxval > 255 ? 2 : 1;
        if (w < 2 || h < 2 || pos + static_cast<u64>(w) * h * bytes > data.size()) return fail(error, "pgm: short data");
        values.resize(w * h);
        for (u32 i = 0; i < w * h; ++i) {
            const u32 v = bytes == 2 ? (static_cast<u32>(data[pos + i * 2]) << 8) | data[pos + i * 2 + 1] : data[pos + i];
            values[i] = static_cast<f32>(v) / static_cast<f32>(maxval);
        }
    } else {
        asset::Image image;
        if (!asset::decodePng(data, image, error)) return false;
        w = image.width;
        h = image.height;
        if (w < 2 || h < 2) return fail(error, "png: image too small");
        values.resize(w * h);
        for (u32 i = 0; i < w * h; ++i) values[i] = image.sample(i % w, i / w, 0);
    }
    out.resize(w, h, spacing);
    const f32 lo = range.minHeight, hi = range.maxHeight > range.minHeight ? range.maxHeight : range.minHeight + 1.0f;
    f32* dst = out.data();
    for (u32 i = 0; i < w * h; ++i) dst[i] = format == HeightmapFormat::Raw32 ? values[i] : lo + values[i] * (hi - lo);
    return true;
}

} // namespace nt::terrain
