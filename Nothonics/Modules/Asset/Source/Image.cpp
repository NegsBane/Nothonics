#include <Nothonics/Asset/Image.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::asset {

f32 Image::sample(u32 x, u32 y, u32 channel) const {
    const u8* p = at(x, y) + channel * sampleSize();
    if (type == SampleType::U8) return static_cast<f32>(*p) / 255.0f;
    if (type == SampleType::U16) {
        u16 v;
        __builtin_memcpy(&v, p, 2);
        return static_cast<f32>(v) / 65535.0f;
    }
    f32 v;
    __builtin_memcpy(&v, p, 4);
    return v;
}

void convertImage(Image& image, u32 channels, SampleType type) {
    NT_ASSERT(channels >= 1 && channels <= 4, "An image has 1 to 4 channels");
    if (image.channels == channels && image.type == type) return;
    Image out;
    out.width = image.width;
    out.height = image.height;
    out.channels = channels;
    out.type = type;
    out.pixels.resize(image.width * image.height * out.pixelSize());
    const bool color = image.channels >= 3, alpha = image.channels == 2 || image.channels == 4;
    u8* to = out.pixels.data();
    for (u32 y = 0; y < image.height; ++y) {
        for (u32 x = 0; x < image.width; ++x) {
            f32 rgba[4];
            for (u32 c = 0; c < 3; ++c) rgba[c] = image.sample(x, y, color ? c : 0);
            rgba[3] = alpha ? image.sample(x, y, image.channels - 1) : 1.0f;
            if (color && channels < 3) rgba[0] = rgba[0] * 0.2126f + rgba[1] * 0.7152f + rgba[2] * 0.0722f;
            if (channels == 2) rgba[1] = rgba[3];
            for (u32 c = 0; c < channels; ++c) {
                if (type == SampleType::U8) {
                    *to++ = static_cast<u8>(clamp(rgba[c], 0.0f, 1.0f) * 255.0f + 0.5f);
                } else if (type == SampleType::U16) {
                    const u16 v = static_cast<u16>(clamp(rgba[c], 0.0f, 1.0f) * 65535.0f + 0.5f);
                    __builtin_memcpy(to, &v, 2);
                    to += 2;
                } else {
                    __builtin_memcpy(to, &rgba[c], 4);
                    to += 4;
                }
            }
        }
    }
    image = static_cast<Image&&>(out);
}

namespace {

// Both directions of the sRGB curve: computing it for every pixel would dominate the loading of textures.
struct SrgbTable {
    static constexpr u32 kSteps = 16383;
    f32 linear[256];
    u8 srgb[kSteps + 1];
    SrgbTable() {
        for (u32 i = 0; i <= kSteps; ++i) srgb[i] = static_cast<u8>(saturate(linearToSrgb(static_cast<f32>(i) / kSteps)) * 255.0f + 0.5f);
        for (u32 i = 0; i < 256; ++i) linear[i] = srgbToLinear(static_cast<f32>(i) / 255.0f);
    }
};

bool isColorChannel(const Image& image, u32 channel) { return !((image.channels == 2 || image.channels == 4) && channel == image.channels - 1); }

} // namespace

void halveImage(const Image& image, bool srgb, Image& out) {
    NT_ASSERT(image.type == SampleType::U8, "halveImage works on 8 bit images");
    static const SrgbTable table;
    out = Image{};
    out.width = max(image.width / 2, 1u);
    out.height = max(image.height / 2, 1u);
    out.channels = image.channels;
    out.pixels.resize(out.width * out.height * out.channels);
    const bool color[4] = {srgb && isColorChannel(image, 0), srgb && isColorChannel(image, 1), srgb && isColorChannel(image, 2), srgb && isColorChannel(image, 3)};
    u8* to = out.pixels.data();
    for (u32 y = 0; y < out.height; ++y) {
        const u32 y0 = min(y * 2, image.height - 1), y1 = min(y * 2 + 1, image.height - 1);
        for (u32 x = 0; x < out.width; ++x) {
            const u32 x0 = min(x * 2, image.width - 1), x1 = min(x * 2 + 1, image.width - 1);
            const u8* const p[4] = {image.at(x0, y0), image.at(x1, y0), image.at(x0, y1), image.at(x1, y1)};
            for (u32 c = 0; c < image.channels; ++c) {
                if (color[c]) {
                    const f32 sum = table.linear[p[0][c]] + table.linear[p[1][c]] + table.linear[p[2][c]] + table.linear[p[3][c]];
                    *to++ = table.srgb[static_cast<u32>(sum * (SrgbTable::kSteps * 0.25f) + 0.5f)];
                } else {
                    *to++ = static_cast<u8>((p[0][c] + p[1][c] + p[2][c] + p[3][c] + 2) / 4);
                }
            }
        }
    }
}

void resizeImage(const Image& image, u32 width, u32 height, bool srgb, Image& out) {
    NT_ASSERT(image.type == SampleType::U8, "resizeImage works on 8 bit images");
    if (image.width == width && image.height == height) {
        if (&out != &image) out = image;
        return;
    }
    if (image.width >= width * 2 && image.height >= height * 2) {
        Image half;
        halveImage(image, srgb, half);
        resizeImage(half, width, height, srgb, out);
        return;
    }
    Image scaled; // `out` may be `image`
    scaled.width = width;
    scaled.height = height;
    scaled.channels = image.channels;
    scaled.pixels.resize(width * height * image.channels);
    u8* to = scaled.pixels.data();
    for (u32 y = 0; y < height; ++y) {
        const f32 fy = max((static_cast<f32>(y) + 0.5f) * static_cast<f32>(image.height) / static_cast<f32>(height) - 0.5f, 0.0f);
        const u32 y0 = min(static_cast<u32>(fy), image.height - 1), y1 = min(y0 + 1, image.height - 1);
        const f32 ty = fy - static_cast<f32>(y0);
        for (u32 x = 0; x < width; ++x) {
            const f32 fx = max((static_cast<f32>(x) + 0.5f) * static_cast<f32>(image.width) / static_cast<f32>(width) - 0.5f, 0.0f);
            const u32 x0 = min(static_cast<u32>(fx), image.width - 1), x1 = min(x0 + 1, image.width - 1);
            const f32 tx = fx - static_cast<f32>(x0);
            const u8 *a = image.at(x0, y0), *b = image.at(x1, y0), *c = image.at(x0, y1), *d = image.at(x1, y1);
            for (u32 i = 0; i < image.channels; ++i) {
                const f32 top = static_cast<f32>(a[i]) * (1.0f - tx) + static_cast<f32>(b[i]) * tx;
                const f32 bottom = static_cast<f32>(c[i]) * (1.0f - tx) + static_cast<f32>(d[i]) * tx;
                *to++ = static_cast<u8>(top * (1.0f - ty) + bottom * ty + 0.5f);
            }
        }
    }
    out = static_cast<Image&&>(scaled);
}

namespace {

// Whether `other` has a pixel like the one at (x, y) of `image`, there or next to it. Edges that lie a fraction of a
// pixel elsewhere are no change.
bool hasAlike(const Image& image, const Image& other, u32 x, u32 y, u32 channels, i32 tolerance) {
    const u8* p = image.at(x, y);
    for (u32 v = y > 0 ? y - 1 : 0; v <= y + 1 && v < other.height; ++v) {
        for (u32 u = x > 0 ? x - 1 : 0; u <= x + 1 && u < other.width; ++u) {
            const u8* q = other.at(u, v);
            i32 most = 0;
            for (u32 c = 0; c < channels; ++c) most = max(most, abs(static_cast<i32>(p[c]) - static_cast<i32>(q[c])));
            if (most <= tolerance) return true;
        }
    }
    return false;
}

} // namespace

ImageDifference compareImages(const Image& a, const Image& b, u32 tolerance, Image* marked) {
    ImageDifference result;
    NT_ASSERT(a.type == SampleType::U8 && b.type == SampleType::U8, "compareImages works on 8 bit images");
    if (a.width != b.width || a.height != b.height || a.pixels.empty()) return result;
    const auto colors = [](const Image& image) { return image.channels > 2 ? 3u : 1u; };
    if (colors(a) != colors(b)) return result;
    const u32 channels = colors(a);
    if (marked) {
        *marked = Image{};
        marked->width = a.width, marked->height = a.height, marked->channels = 3;
        marked->pixels.resize(a.width * a.height * 3);
    }
    u64 sum = 0;
    u32 changed = 0;
    for (u32 y = 0; y < a.height; ++y) {
        for (u32 x = 0; x < a.width; ++x) {
            const u8 *p = a.at(x, y), *q = b.at(x, y);
            u32 gray = 0;
            for (u32 c = 0; c < channels; ++c) {
                sum += static_cast<u32>(abs(static_cast<i32>(p[c]) - static_cast<i32>(q[c])));
                gray += p[c];
            }
            const bool differs = !hasAlike(a, b, x, y, channels, static_cast<i32>(tolerance)) || !hasAlike(b, a, x, y, channels, static_cast<i32>(tolerance));
            changed += differs ? 1 : 0;
            if (marked) {
                u8* m = marked->at(x, y);
                m[0] = differs ? 255 : static_cast<u8>(gray / channels / 2);
                m[1] = m[2] = differs ? 0 : m[0];
            }
        }
    }
    const f32 pixels = static_cast<f32>(a.width) * static_cast<f32>(a.height);
    result.mean = static_cast<f32>(static_cast<f64>(sum) / 255.0) / (pixels * static_cast<f32>(channels));
    result.changed = static_cast<f32>(changed) / pixels;
    return result;
}

} // namespace nt::asset
