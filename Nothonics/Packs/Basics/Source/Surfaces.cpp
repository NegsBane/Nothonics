#include <Nothonics/Packs/Basics/Surfaces.h>

#include <Nothonics/Core/Array.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::basics {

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
LinearColor mix(LinearColor a, LinearColor b, f32 t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), 1.0f}; }

// Smooth noise in [0, 1) that repeats after `cells` along each axis; u and v run from 0 to 1.
f32 noise(f32 u, f32 v, u32 cellsU, u32 cellsV, u32 seed) {
    const f32 x = u * static_cast<f32>(cellsU), y = v * static_cast<f32>(cellsV);
    const u32 i = static_cast<u32>(x), k = static_cast<u32>(y);
    const f32 s = smoothstep(0.0f, 1.0f, x - static_cast<f32>(i)), t = smoothstep(0.0f, 1.0f, y - static_cast<f32>(k));
    const auto at = [&](u32 a, u32 b) { return random(a % cellsU + seed * 131, b % cellsV + seed * 57); };
    return lerp(lerp(at(i, k), at(i + 1, k), s), lerp(at(i, k + 1), at(i + 1, k + 1), s), t);
}
f32 clouds(f32 u, f32 v, u32 cells, u32 seed) { return 0.55f * noise(u, v, cells, cells, seed) + 0.3f * noise(u, v, cells * 2, cells * 2, seed + 1) + 0.15f * noise(u, v, cells * 5, cells * 5, seed + 2); }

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

SurfaceTextures makeStones(u32 size, u32 columns, u32 rows, LinearColor stone, LinearColor mortar) {
    const f32 width = static_cast<f32>(size) / static_cast<f32>(columns), depth = static_cast<f32>(size) / static_cast<f32>(rows);
    const f32 joint = depth * 0.035f, slope = depth * 0.12f;
    return bake(size, [&](u32 x, u32 y) {
        const f32 tu = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(size), tv = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(size);
        const u32 row = static_cast<u32>(tv * static_cast<f32>(rows));
        // Rows are not shifted by the same amount, and edges are not straight
        const f32 along = tu * static_cast<f32>(size) + width * (row % 2 ? 0.5f : 0.0f) + width * 0.2f * random(row, 77);
        const u32 column = static_cast<u32>(along / width) % columns;
        const f32 u = along - floor(along / width) * width, v = tv * static_cast<f32>(size) - static_cast<f32>(row) * depth;
        const f32 rough = clouds(tu, tv, 12, 3), stain = clouds(tu, tv, 3, 9), pits = noise(tu, tv, 48, 48, 5);
        const f32 edge = min(min(u, width - u), min(v, depth - v)) - joint - depth * 0.08f * (rough - 0.3f);
        const f32 raised = clamp(edge / slope, 0.0f, 1.0f);
        const f32 dent = pits > 0.82f ? (pits - 0.82f) * 5.0f : 0.0f;
        const LinearColor body = shade(stone, (0.66f + 0.42f * random(column + 17, row + 31)) * (0.6f + 0.55f * rough) * (0.75f + 0.45f * stain) * (1.0f - 0.35f * dent));
        Texel t;
        t.color = mix(shade(mortar, 0.7f + 0.5f * rough), body, raised);
        t.height = raised * slope * 0.55f + rough * 5.0f - dent * 2.0f + random(x, y) * 0.3f;
        t.roughness = lerp(0.98f, 0.74f + 0.2f * rough, raised);
        t.occlusion = lerp(0.5f, 1.0f, raised) * (1.0f - 0.3f * dent);
        return t;
    });
}

SurfaceTextures makeWood(u32 size, LinearColor light, LinearColor dark) {
    return bake(size, [&](u32 x, u32 y) {
        const f32 u = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(size), v = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(size);
        // Rings of the tree, cut lengthwise: wavy lines, some of them dark, with fine pores between them
        const f32 bend = noise(u, v, 5, 2, 1) * 0.09f + noise(u, v, 12, 4, 2) * 0.025f;
        const f32 rings = fract((u + bend) * 11.0f), line = smoothstep(0.0f, 0.75f, rings) * (1.0f - smoothstep(0.86f, 1.0f, rings));
        const f32 pores = noise(u, v, 160, 8, 4), broad = noise(u, v, 7, 2, 6);
        const f32 much = saturate(0.2f + 0.5f * line + 0.3f * (broad - 0.5f) + 0.35f * (pores - 0.5f));
        Texel t;
        t.color = shade(mix(light, dark, much), 0.86f + 0.24f * broad);
        t.height = -1.6f * line - (pores > 0.7f ? 1.4f * (pores - 0.7f) * 3.0f : 0.0f);
        t.roughness = 0.68f + 0.22f * much;
        t.occlusion = 1.0f - 0.25f * line;
        return t;
    });
}

SurfaceTextures makePlanks(u32 size, u32 rows, LinearColor light, LinearColor dark, f32 worn) {
    const f32 deep = static_cast<f32>(size) / static_cast<f32>(rows);
    return bake(size, [&](u32 x, u32 y) {
        const f32 u = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(size), v = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(size);
        const u32 row = min(static_cast<u32>(v * static_cast<f32>(rows)), rows - 1);
        const f32 inside = fract(v * static_cast<f32>(rows)) * deep, own = random(row + 3, 51), joint = fract(u - random(row, 19));
        const f32 side = min(inside, deep - inside), end = min(joint, 1.0f - joint) * static_cast<f32>(size), edge = min(side, end);
        const f32 raised = smoothstep(0.6f, 2.6f, edge);
        // The grain runs along the board; every board is of another tree
        const f32 bend = noise(u, v, 3, rows * 2, 5) * 0.5f + noise(u, v, 7, rows * 3, 8) * 0.2f;
        const f32 grain = fract((v * static_cast<f32>(rows) * 1.6f + bend + own * 7.0f) * 2.0f), line = smoothstep(0.1f, 0.8f, grain) * (1.0f - smoothstep(0.88f, 1.0f, grain));
        const f32 fine = noise(u, v, 10, rows * 30, 13), stain = clouds(u, v, 4, 23);
        const f32 much = saturate(0.12f + 0.42f * line + 0.4f * (fine - 0.35f) + worn * (0.75f - stain));
        // Two nails at each end, dark, with a streak of rust
        const f32 along = min(joint, 1.0f - joint) * static_cast<f32>(size) - deep * 0.32f, across = min(abs(inside - deep * 0.25f), abs(inside - deep * 0.75f));
        const f32 nail = 1.0f - smoothstep(deep * 0.045f, deep * 0.07f, sqrt(along * along + across * across));
        Texel t;
        t.color = shade(mix(light, dark, much), (0.82f + 0.3f * own) * (0.9f + 0.2f * fine));
        t.color = mix(shade(dark, 0.22f), t.color, raised);
        t.color = mix(t.color, LinearColor{0.03f, 0.022f, 0.018f, 1}, nail * 0.85f);
        t.height = raised * 3.0f - 0.9f * line - fine * 0.5f + nail * 0.8f;
        t.roughness = lerp(0.95f, 0.62f + 0.25f * much, raised);
        t.occlusion = lerp(0.45f, 1.0f, smoothstep(0.0f, 5.0f, edge));
        return t;
    });
}

SurfaceTextures makeCanvas(u32 size, u32 strips, LinearColor cloth) {
    const f32 wide = static_cast<f32>(size) / static_cast<f32>(strips);
    return bake(size, [&](u32 x, u32 y) {
        const f32 u = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(size), v = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(size);
        const u32 strip = static_cast<u32>(u * static_cast<f32>(strips));
        const f32 at = fract(u * static_cast<f32>(strips)) * wide, seam = min(at, wide - at);
        const f32 hem = 1.0f - smoothstep(1.5f, 3.5f, seam), stitch = (y / 3) % 2 ? 1.0f - smoothstep(0.6f, 1.6f, abs(seam - 4.5f)) : 0.0f;
        const f32 stain = clouds(u, v, 3, 41), dirt = clouds(u, v, 9, 43), weave = random(x, y);
        Texel t;
        t.color = shade(cloth, (0.9f + 0.1f * random(strip, 7)) * (0.78f + 0.3f * stain) * (0.93f + 0.1f * dirt) * (0.97f + 0.05f * weave) * (1.0f - 0.25f * hem - 0.16f * stitch));
        t.height = 1.6f * hem + weave * 0.35f + 1.2f * dirt;
        t.roughness = 0.92f;
        t.occlusion = 1.0f - 0.15f * hem;
        return t;
    });
}

SurfaceTextures makeGlaze(u32 size, LinearColor clay, LinearColor paint) {
    return bake(size, [&](u32 x, u32 y) {
        const f32 u = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(size), v = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(size);
        const f32 worn = clouds(u, v, 6, 21);
        // Two bands with a row of points between them, and a zigzag further down
        const auto band = [&](f32 middle, f32 half) { return 1.0f - smoothstep(half - 0.004f, half + 0.004f, abs(v - middle)); };
        const f32 cell = fract(u * 12.0f) - 0.5f, zig = abs(fract(u * 10.0f) - 0.5f) * 0.09f;
        f32 much = max(band(0.27f, 0.011f), band(0.37f, 0.011f));
        much = max(much, 1.0f - smoothstep(0.012f, 0.018f, sqrt(square(cell / 12.0f * 1.6f) + square(v - 0.32f))));
        much = max(much, 1.0f - smoothstep(0.008f, 0.014f, abs(v - 0.22f + zig - 0.02f)));
        much *= smoothstep(0.18f, 0.34f, worn);
        Texel t;
        t.color = mix(shade(clay, 0.78f + 0.4f * worn), shade(paint, 0.85f + 0.3f * worn), much);
        t.height = 1.2f * worn + 0.4f * wrapAngle(v * 260.0f) * 0.2f;
        t.roughness = lerp(0.62f, 0.38f, much);
        t.occlusion = 1.0f;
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

render::MaterialId addMaterial(render::Scene& scene, const SurfaceTextures& textures, f32 uvScale) {
    render::MaterialDesc desc;
    desc.roughness = 1.0f;
    desc.uvScale = uvScale;
    desc.baseColorTexture = scene.addTexture(textures.color, true);
    desc.normalTexture = scene.addTexture(textures.normal, false);
    desc.metalRoughTexture = scene.addTexture(textures.metalRough, false);
    return scene.addMaterial(desc);
}

ecs::Entity addGround(runtime::Engine& engine, f32 size, u32 light, u32 dark) {
    using namespace runtime;
    const render::MaterialId tiles = addMaterial(engine.scene(), makeTiles(512, 4, colorFromHex(light), colorFromHex(dark)), size / 4.0f);
    engine.world().create(LocalTransform{Transform::fromTranslation({0, -1, 0})}, Collider{physics::Shape::makeBox({size * 0.5f, 1, size * 0.5f}), {}, {}, false});
    return engine.world().create(LocalTransform{}, MeshRenderer(engine.scene().addMesh(geometry::makePlane({size, size}, 4, 4).toMesh()), tiles));
}

} // namespace nt::packs::basics
