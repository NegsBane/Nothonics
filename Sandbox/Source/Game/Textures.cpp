#include <Game/Textures.h>

#include <Nothonics/Core/Array.h>
#include <Nothonics/Math/Scalar.h>

namespace sandbox {

using namespace nt;

namespace {

f32 random(u32 x, u32 y) { // [0, 1), the same for the same place
    u32 h = x * 374761393u + y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<f32>((h ^ (h >> 16)) & 0xFFFFu) / 65536.0f;
}

struct Texel {
    LinearColor color;
    f32 height; // in texels
    f32 roughness;
    f32 occlusion;
};

template <typename Surface>
SurfaceTextures bake(u32 size, Surface&& surface) {
    SurfaceTextures out;
    asset::Image* const images[] = {&out.color, &out.normal, &out.metalRough};
    for (asset::Image* image : images) {
        image->width = image->height = size;
        image->pixels.resize(size * size * 4);
    }
    Array<f32> heights;
    heights.resize(size * size);
    for (u32 y = 0; y < size; ++y) {
        for (u32 x = 0; x < size; ++x) {
            const Texel t = surface(x, y);
            heights[y * size + x] = t.height;
            const f32 color[3] = {t.color.r, t.color.g, t.color.b}, values[3] = {t.occlusion, t.roughness, 0.0f};
            u8 *c = out.color.at(x, y), *m = out.metalRough.at(x, y);
            for (u32 k = 0; k < 3; ++k) {
                c[k] = static_cast<u8>(linearToSrgb(clamp(color[k], 0.0f, 1.0f)) * 255.0f + 0.5f);
                m[k] = static_cast<u8>(values[k] * 255.0f + 0.5f);
            }
            c[3] = m[3] = 255;
        }
    }
    const auto height = [&](u32 x, u32 y) { return heights[(y % size) * size + x % size]; };
    for (u32 y = 0; y < size; ++y) {
        for (u32 x = 0; x < size; ++x) {
            const f32 dx = (height(x + 1, y) - height(x + size - 1, y)) * 0.5f, up = (height(x, y + size - 1) - height(x, y + 1)) * 0.5f;
            const Vec3 n = normalize(Vec3{-dx, -up, 1.0f});
            u8* p = out.normal.at(x, y);
            for (u32 k = 0; k < 3; ++k) p[k] = static_cast<u8>((n[k] * 0.5f + 0.5f) * 255.0f + 0.5f);
            p[3] = 255;
        }
    }
    return out;
}

LinearColor shade(LinearColor c, f32 factor) { return {c.r * factor, c.g * factor, c.b * factor, 1.0f}; }

} // namespace

SurfaceTextures makeBricks(u32 size, u32 columns, u32 rows, LinearColor brick, LinearColor mortar) {
    const f32 width = static_cast<f32>(size) / static_cast<f32>(columns), depth = static_cast<f32>(size) / static_cast<f32>(rows);
    const f32 joint = depth * 0.07f, slope = depth * 0.08f;
    return bake(size, [&](u32 x, u32 y) {
        const u32 row = static_cast<u32>((static_cast<f32>(y) + 0.5f) / depth);
        const f32 along = static_cast<f32>(x) + 0.5f + (row % 2 ? width * 0.5f : 0.0f);
        const u32 column = static_cast<u32>(along / width) % columns;
        const f32 u = along - floor(along / width) * width, v = static_cast<f32>(y) + 0.5f - static_cast<f32>(row) * depth;
        const f32 edge = min(min(u, width - u), min(v, depth - v)) - joint;
        const f32 raised = clamp(edge / slope, 0.0f, 1.0f), grain = random(x, y);
        const LinearColor body = shade(brick, 0.7f + 0.5f * random(column + 17, row + 31) + 0.12f * (grain - 0.5f));
        const LinearColor gap = shade(mortar, 0.9f + 0.2f * grain);
        Texel t;
        t.color = {lerp(gap.r, body.r, raised), lerp(gap.g, body.g, raised), lerp(gap.b, body.b, raised), 1.0f};
        t.height = raised * slope * 0.8f + grain * 0.35f;
        t.roughness = lerp(0.95f, 0.75f, raised);
        t.occlusion = lerp(0.6f, 1.0f, raised);
        return t;
    });
}

SurfaceTextures makeTiles(u32 size, u32 count, LinearColor light, LinearColor dark) {
    const f32 width = static_cast<f32>(size) / static_cast<f32>(count), joint = width * 0.012f, slope = width * 0.015f;
    return bake(size, [&](u32 x, u32 y) {
        const f32 fx = static_cast<f32>(x) + 0.5f, fy = static_cast<f32>(y) + 0.5f;
        const u32 column = static_cast<u32>(fx / width), row = static_cast<u32>(fy / width);
        const f32 u = fx - static_cast<f32>(column) * width, v = fy - static_cast<f32>(row) * width;
        const f32 raised = clamp((min(min(u, width - u), min(v, width - v)) - joint) / slope, 0.0f, 1.0f);
        Texel t;
        t.color = shade((column + row) % 2 ? dark : light, lerp(0.4f, 0.92f + 0.12f * random(column, row), raised));
        t.height = raised * slope * 0.6f;
        t.roughness = lerp(0.9f, 0.25f + 0.2f * random(column + 5, row + 9), raised);
        t.occlusion = lerp(0.7f, 1.0f, raised);
        return t;
    });
}

} // namespace sandbox
