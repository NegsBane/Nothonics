#include <Nothonics/Asset/Texture.h>
#include <Nothonics/Core/Memory.h>
#include <Nothonics/Jobs/Jobs.h>
#include <Nothonics/Math/Color.h>
#include <Nothonics/Math/Half.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Math/Vector.h>

namespace nt::asset {
namespace {

u32 mipSize(u32 size, u32 mip) { return max(size >> mip, 1u); }

void setFloat(Image& image, u32 x, u32 y, u32 channel, f32 value) { __builtin_memcpy(image.at(x, y) + channel * 4, &value, 4); }

// The next level of normals: averages directions, not numbers.
void halveNormals(const Image& image, Image& out) {
    out = Image{};
    out.width = max(image.width / 2, 1u);
    out.height = max(image.height / 2, 1u);
    out.channels = image.channels;
    out.pixels.resize(out.width * out.height * out.channels);
    for (u32 y = 0; y < out.height; ++y) {
        for (u32 x = 0; x < out.width; ++x) {
            Vec3 sum{};
            u32 rest = 0;
            for (u32 i = 0; i < 4; ++i) {
                const u8* p = image.at(min(x * 2 + (i & 1), image.width - 1), min(y * 2 + (i >> 1), image.height - 1));
                sum += Vec3{static_cast<f32>(p[0]), static_cast<f32>(p[1]), static_cast<f32>(p[2])} / 127.5f - Vec3{1.0f};
                if (image.channels == 4) rest += p[3];
            }
            const f32 size = length(sum);
            const Vec3 n = size > 1e-4f ? sum / size : Vec3{0, 0, 1};
            u8* to = out.at(x, y);
            for (u32 k = 0; k < 3; ++k) to[k] = static_cast<u8>((n[k] + 1.0f) * 127.5f + 0.5f);
            if (image.channels == 4) to[3] = static_cast<u8>((rest + 2) / 4);
        }
    }
}

void halveFloats(const Image& image, Image& out) {
    out = Image{};
    out.width = max(image.width / 2, 1u);
    out.height = max(image.height / 2, 1u);
    out.channels = image.channels;
    out.type = SampleType::F32;
    out.pixels.resize(out.width * out.height * out.pixelSize());
    for (u32 y = 0; y < out.height; ++y) {
        const u32 y0 = min(y * 2, image.height - 1), y1 = min(y * 2 + 1, image.height - 1);
        for (u32 x = 0; x < out.width; ++x) {
            const u32 x0 = min(x * 2, image.width - 1), x1 = min(x * 2 + 1, image.width - 1);
            for (u32 k = 0; k < image.channels; ++k) {
                setFloat(out, x, y, k, (image.sample(x0, y0, k) + image.sample(x1, y0, k) + image.sample(x0, y1, k) + image.sample(x1, y1, k)) * 0.25f);
            }
        }
    }
}

} // namespace

u64 textureLevelSize(TextureFormat format, u32 width, u32 height) {
    if (isBlockFormat(format)) return blockDataSize(blockFormat(format), width, height);
    const u64 pixel = format == TextureFormat::R8 ? 1 : format == TextureFormat::RG8 ? 2 : format == TextureFormat::RGBA8 ? 4 : 8;
    return pixel * width * height;
}

Span<const u8> Texture::level(u32 layer, u32 mip) const {
    if (layer >= layers || mip >= mips) return {};
    u64 before = 0, chain = 0, size = 0;
    for (u32 m = 0; m < mips; ++m) {
        const u64 bytes = textureLevelSize(format, mipSize(width, m), mipSize(height, m));
        if (m < mip) before += bytes;
        if (m == mip) size = bytes;
        chain += bytes;
    }
    const u64 offset = chain * layer + before;
    if (offset + size > data.size()) return {};
    return {data.data() + offset, static_cast<usize>(size)};
}

void buildMips(const Image& image, TextureUse use, Array<Image>& out) {
    out.clear();
    out.push(image);
    while (out.back().width > 1 || out.back().height > 1) {
        Image next;
        const Image& last = out.back();
        if (last.type == SampleType::F32) halveFloats(last, next);
        else if (use == TextureUse::Normal && last.channels >= 3) halveNormals(last, next);
        else halveImage(last, use == TextureUse::Color, next);
        out.push(static_cast<Image&&>(next));
    }
}

namespace {

constexpr Vec3 kFaceForward[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
constexpr Vec3 kFaceRight[6] = {{0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}};
constexpr Vec3 kFaceDown[6] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};

struct CubeLevel {
    u32 size = 0;
    Array<Vec4> pixels; // face by face
    const Vec4& at(u32 face, u32 x, u32 y) const { return pixels[(face * size + y) * size + x]; }
};

// Any place on the plane of a face, also beyond its edges, where another face has it: there the nearest pixel.
Vec4 lookUp(const CubeLevel& level, u32 face, i32 x, i32 y, f32& cover) {
    const i32 size = static_cast<i32>(level.size);
    const f32 scale = 2.0f / static_cast<f32>(size);
    f32 u = (static_cast<f32>(x) + 0.5f) * scale - 1.0f, v = (static_cast<f32>(y) + 0.5f) * scale - 1.0f;
    if (x < 0 || y < 0 || x >= size || y >= size) {
        const Vec3 direction = kFaceForward[face] + kFaceRight[face] * u + kFaceDown[face] * v;
        f32 farthest = 0.0f;
        for (u32 f = 0; f < 6; ++f) {
            const f32 along = dot(direction, kFaceForward[f]);
            if (along > farthest) farthest = along, face = f;
        }
        x = clamp(static_cast<i32>((dot(direction, kFaceRight[face]) / farthest + 1.0f) / scale), 0, size - 1);
        y = clamp(static_cast<i32>((dot(direction, kFaceDown[face]) / farthest + 1.0f) / scale), 0, size - 1);
        u = (static_cast<f32>(x) + 0.5f) * scale - 1.0f;
        v = (static_cast<f32>(y) + 0.5f) * scale - 1.0f;
    }
    const f32 squared = 1.0f + u * u + v * v;
    cover = 1.0f / (squared * sqrt(squared)); // the part of the sky behind the pixel
    return level.at(face, static_cast<u32>(x), static_cast<u32>(y));
}

} // namespace

void buildCubeMips(Span<const Image> faces, TextureUse use, Array<Image> (&out)[6]) {
    NT_ASSERT(faces.size() == 6 && faces[0].width == faces[0].height, "buildCubeMips: six square faces");
    const Image& first = faces[0];
    const bool isFloat = first.type == SampleType::F32, srgb = use == TextureUse::Color && !isFloat;
    const u32 channels = first.channels;
    CubeLevel level;
    level.size = first.width;
    level.pixels.resize(level.size * level.size * 6);
    for (u32 f = 0; f < 6; ++f) {
        const Image& face = faces[f];
        NT_ASSERT(face.width == first.width && face.height == first.width && face.channels == channels && face.type == first.type, "buildCubeMips: faces that differ");
        out[f].clear();
        out[f].push(face);
        for (u32 i = 0; i < level.size * level.size; ++i) {
            Vec4& to = level.pixels[f * level.size * level.size + i];
            to = Vec4{0.0f};
            for (u32 k = 0; k < channels; ++k) {
                const f32 value = face.sample(i % level.size, i / level.size, k);
                to[k] = srgb && k < 3 ? srgbToLinear(value) : value;
            }
        }
    }
    while (level.size > 1) {
        CubeLevel next;
        next.size = level.size / 2;
        next.pixels.resize(next.size * next.size * 6);
        jobs::parallelFor(next.size * 6, 0, [&](u32 begin, u32 end) {
            constexpr f32 kShare[4] = {1.0f, 3.0f, 3.0f, 1.0f};
            for (u32 row = begin; row < end; ++row) {
                const u32 face = row / next.size, y = row % next.size;
                for (u32 x = 0; x < next.size; ++x) {
                    Vec4 sum{0.0f};
                    f32 total = 0.0f;
                    for (u32 i = 0; i < 16; ++i) {
                        f32 cover = 0.0f;
                        const Vec4 pixel = lookUp(level, face, static_cast<i32>(x * 2 + i % 4) - 1, static_cast<i32>(y * 2 + i / 4) - 1, cover);
                        const f32 weight = kShare[i % 4] * kShare[i / 4] * cover;
                        sum += pixel * weight;
                        total += weight;
                    }
                    next.pixels[row * next.size + x] = sum * (1.0f / total);
                }
            }
        }, jobs::Priority::Low, "cube mips");
        level = static_cast<CubeLevel&&>(next);
        for (u32 f = 0; f < 6; ++f) {
            Image& image = out[f].emplace();
            image.width = image.height = level.size;
            image.channels = channels;
            image.type = first.type;
            image.pixels.resize(level.size * level.size * image.pixelSize());
            for (u32 y = 0; y < level.size; ++y) {
                for (u32 x = 0; x < level.size; ++x) {
                    const Vec4& pixel = level.at(f, x, y);
                    for (u32 k = 0; k < channels; ++k) {
                        if (isFloat) setFloat(image, x, y, k, pixel[k]);
                        else image.at(x, y)[k] = static_cast<u8>(clamp(srgb && k < 3 ? linearToSrgb(pixel[k]) : pixel[k], 0.0f, 1.0f) * 255.0f + 0.5f);
                    }
                }
            }
        }
    }
}

void buildTexture(const Image& image, const TextureSettings& settings, Texture& out) { buildTexture(Span<const Image>(&image, 1), false, settings, out); }

void buildTexture(Span<const Image> layers, bool cube, const TextureSettings& settings, Texture& out) {
    NT_ASSERT(!layers.empty() && (!cube || layers.size() % 6 == 0), "buildTexture: no images, or a cube without 6 faces");
    const bool light = settings.use == TextureUse::Light;
    out = Texture{};
    out.width = layers[0].width;
    out.height = layers[0].height;
    out.layers = static_cast<u32>(layers.size());
    out.cube = cube;
    out.srgb = settings.use == TextureUse::Color;
    const bool normal = settings.use == TextureUse::Normal, compress = settings.compress && (!light || settings.family == TextureFamily::BC);
    if (!compress) {
        out.format = light ? TextureFormat::RGBA16F : TextureFormat::RGBA8;
    } else if (settings.family == TextureFamily::BC) {
        out.format = light ? TextureFormat::BC6H : normal ? TextureFormat::BC5 : TextureFormat::BC7;
    } else if (normal) {
        out.format = TextureFormat::EACRG;
    } else if (settings.family == TextureFamily::ASTC) {
        out.format = TextureFormat::ASTC4x4;
    } else {
        bool opaque = true;
        for (const Image& layer : layers) {
            if (layer.channels == 1 || layer.channels == 3) continue;
            for (u32 y = 0; y < layer.height && opaque; ++y) {
                for (u32 x = 0; x < layer.width && opaque; ++x) opaque = layer.sample(x, y, layer.channels - 1) >= 1.0f;
            }
        }
        out.format = opaque ? TextureFormat::ETC2 : TextureFormat::ETC2A;
    }
    Array<Image> cubes[6];
    for (usize l = 0; l < layers.size(); ++l) {
        const Image& layer = layers[l];
        NT_ASSERT(layer.width == out.width && layer.height == out.height, "buildTexture: images of different sizes");
        Image source = layer;
        convertImage(source, 4, light ? SampleType::F32 : SampleType::U8);
        Array<Image> levels;
        if (settings.mips && cube) {
            if (l % 6 == 0) {
                Image faces[6];
                for (u32 f = 0; f < 6; ++f) {
                    faces[f] = layers[l + f];
                    convertImage(faces[f], 4, light ? SampleType::F32 : SampleType::U8);
                }
                buildCubeMips(faces, settings.use, cubes);
            }
            levels = static_cast<Array<Image>&&>(cubes[l % 6]);
        } else if (settings.mips) buildMips(source, settings.use, levels);
        else levels.push(static_cast<Image&&>(source));
        out.mips = levels.size();
        for (const Image& level : levels) {
            if (compress) {
                encodeBlocks(level, blockFormat(out.format), settings.quality, out.data);
                continue;
            }
            const u32 start = out.data.size(), samples = level.width * level.height * 4;
            out.data.resize(start + (light ? samples * 2 : samples));
            if (!light) {
                copyMemory(out.data.data() + start, level.pixels.data(), samples);
                continue;
            }
            for (u32 i = 0; i < samples; ++i) {
                f32 value;
                __builtin_memcpy(&value, level.pixels.data() + i * 4, 4);
                const u16 half = floatToHalf(clamp(value, -65504.0f, 65504.0f));
                __builtin_memcpy(out.data.data() + start + i * 2, &half, 2);
            }
        }
    }
}

void normalsFromHeights(const Image& heights, f32 strength, Image& out) {
    Image normals;
    const u32 w = normals.width = heights.width, h = normals.height = heights.height;
    normals.pixels.resize(w * h * 4);
    const auto at = [&](u32 x, u32 y) { return heights.sample(x % w, y % h, 0) * strength; };
    for (u32 y = 0; y < h; ++y) {
        for (u32 x = 0; x < w; ++x) {
            // Sobel: the slope across three rows, so that noise in one pixel counts less.
            const u32 l = x + w - 1, r = x + 1, u = y + h - 1, d = y + 1;
            const f32 right = (at(r, u) + 2.0f * at(r, y) + at(r, d) - at(l, u) - 2.0f * at(l, y) - at(l, d)) / 8.0f;
            const f32 up = (at(l, u) + 2.0f * at(x, u) + at(r, u) - at(l, d) - 2.0f * at(x, d) - at(r, d)) / 8.0f;
            const Vec3 n = normalize(Vec3{-right, -up, 1.0f});
            u8* to = normals.at(x, y);
            for (u32 k = 0; k < 3; ++k) to[k] = static_cast<u8>((n[k] + 1.0f) * 127.5f + 0.5f);
            to[3] = 255;
        }
    }
    out = static_cast<Image&&>(normals);
}

void cubeFromPanorama(const Image& panorama, u32 size, Image (&faces)[6]) {
    // The panorama is halved until its pixels are about as large as those of the faces.
    Image source = panorama;
    convertImage(source, 3, SampleType::F32);
    while (source.height / 2 >= size * 2 && source.width > 1) {
        Image half;
        halveFloats(source, half);
        source = static_cast<Image&&>(half);
    }
    for (Image& face : faces) {
        face = Image{};
        face.width = face.height = size;
        face.channels = 3;
        face.type = SampleType::F32;
        face.pixels.resize(size * size * 12);
    }
    const u32 w = source.width, h = source.height;
    jobs::parallelFor(size * 6, 0, [&](u32 begin, u32 end) {
        for (u32 row = begin; row < end; ++row) {
            const u32 f = row / size, y = row % size;
            const f32 v = (static_cast<f32>(y) + 0.5f) * 2.0f / static_cast<f32>(size) - 1.0f;
            for (u32 x = 0; x < size; ++x) {
                const f32 u = (static_cast<f32>(x) + 0.5f) * 2.0f / static_cast<f32>(size) - 1.0f;
                const Vec3 d = normalize(kFaceForward[f] + kFaceRight[f] * u + kFaceDown[f] * v);
                const f32 across = (0.5f + atan2(d.x, -d.z) / kTwoPi) * static_cast<f32>(w) - 0.5f;
                const f32 along = acos(clamp(d.y, -1.0f, 1.0f)) / kPi * static_cast<f32>(h) - 0.5f;
                const f32 left = floor(across), top = floor(along), tx = across - left, ty = clamp(along - top, 0.0f, 1.0f);
                const u32 x0 = static_cast<u32>(static_cast<i32>(left) + static_cast<i32>(w)) % w, x1 = (x0 + 1) % w;
                const u32 y0 = static_cast<u32>(clamp(static_cast<i32>(top), 0, static_cast<i32>(h) - 1)), y1 = static_cast<u32>(clamp(static_cast<i32>(top) + 1, 0, static_cast<i32>(h) - 1));
                for (u32 k = 0; k < 3; ++k) {
                    const f32 upper = source.sample(x0, y0, k) * (1.0f - tx) + source.sample(x1, y0, k) * tx;
                    const f32 lower = source.sample(x0, y1, k) * (1.0f - tx) + source.sample(x1, y1, k) * tx;
                    setFloat(faces[f], x, y, k, upper * (1.0f - ty) + lower * ty);
                }
            }
        }
    }, jobs::Priority::Low, "cube from panorama");
}

bool textureImage(const Texture& texture, u32 layer, u32 mip, Image& out) {
    const Span<const u8> data = texture.level(layer, mip);
    if (data.empty() || texture.format == TextureFormat::BC6H) return false;
    const u32 width = mipSize(texture.width, mip), height = mipSize(texture.height, mip);
    if (isBlockFormat(texture.format)) return decodeBlocks(data, blockFormat(texture.format), width, height, out);
    Image image;
    image.width = width;
    image.height = height;
    const u32 count = width * height;
    if (texture.format == TextureFormat::RGBA16F) {
        image.type = SampleType::F32;
        image.pixels.resize(count * 16);
        for (u32 i = 0; i < count * 4; ++i) {
            u16 half;
            __builtin_memcpy(&half, data.data() + i * 2, 2);
            const f32 value = halfToFloat(half);
            __builtin_memcpy(image.pixels.data() + i * 4, &value, 4);
        }
    } else {
        const u32 channels = texture.format == TextureFormat::R8 ? 1 : texture.format == TextureFormat::RG8 ? 2 : 4;
        image.pixels.resize(count * 4);
        for (u32 i = 0; i < count; ++i) {
            for (u32 k = 0; k < 4; ++k) image.pixels[i * 4 + k] = k < channels ? data[i * channels + k] : k == 3 ? u8{255} : u8{0};
        }
    }
    out = static_cast<Image&&>(image);
    return true;
}

} // namespace nt::asset
