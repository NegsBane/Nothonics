#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Brushes.h>

namespace nt::terrain {

f32 brushWeight(const Brush& brush, Vec2 world) {
    const f32 d = length(world - brush.center) / max(brush.radius, 1e-6f);
    if (d >= 1.0f) return 0.0f;
    switch (brush.falloff) {
    case Falloff::Constant: return 1.0f;
    case Falloff::Linear: return 1.0f - d;
    case Falloff::Sphere: return sqrt(1.0f - d * d);
    case Falloff::Smooth: {
        const f32 t = 1.0f - d;
        return t * t * (3.0f - 2.0f * t);
    }
    }
    return 0.0f;
}

namespace {

// Calls apply(x, z, weight) for every sample under the brush; returns the touched rectangle.
template <typename F>
Rect forEachUnder(Heightfield& field, const Brush& brush, F&& apply) {
    const Rect r = field.rectAround(brush.center, brush.radius);
    Rect touched{};
    for (u32 z = r.z0; z < r.z1; ++z) {
        for (u32 x = r.x0; x < r.x1; ++x) {
            const Vec3 p = field.samplePosition(x, z);
            const f32 w = brushWeight(brush, Vec2{p.x, p.z});
            if (w <= 0.0f) continue;
            apply(x, z, w);
            touched.merge(Rect{x, z, x + 1, z + 1});
        }
    }
    field.markDirty(touched);
    return touched;
}

} // namespace

Rect raise(Heightfield& field, const Brush& brush) {
    f32* h = field.data();
    return forEachUnder(field, brush, [&](u32 x, u32 z, f32 w) { h[z * field.columns() + x] += brush.strength * w; });
}

Rect smooth(Heightfield& field, const Brush& brush) {
    // Average from a copy of the region, so the result does not depend on visiting order.
    const Rect r = field.rectAround(brush.center, brush.radius);
    Array<f32> average;
    average.resize(r.width() * r.depth());
    for (u32 z = r.z0; z < r.z1; ++z) {
        for (u32 x = r.x0; x < r.x1; ++x) {
            f32 sum = 0.0f;
            for (i32 dz = -1; dz <= 1; ++dz) {
                for (i32 dx = -1; dx <= 1; ++dx) sum += field.heightClamped(static_cast<i32>(x) + dx, static_cast<i32>(z) + dz);
            }
            average[(z - r.z0) * r.width() + (x - r.x0)] = sum / 9.0f;
        }
    }
    f32* h = field.data();
    const f32 strength = clamp(brush.strength, 0.0f, 1.0f);
    return forEachUnder(field, brush, [&](u32 x, u32 z, f32 w) {
        f32& v = h[z * field.columns() + x];
        v = lerp(v, average[(z - r.z0) * r.width() + (x - r.x0)], strength * w);
    });
}

Rect flatten(Heightfield& field, const Brush& brush, f32 height) {
    f32* h = field.data();
    const f32 target = height - field.origin().y;
    const f32 strength = clamp(brush.strength, 0.0f, 1.0f);
    return forEachUnder(field, brush, [&](u32 x, u32 z, f32 w) {
        f32& v = h[z * field.columns() + x];
        v = lerp(v, target, strength * w);
    });
}

Rect addNoise(Heightfield& field, const Brush& brush, f32 frequency, u64 seed) {
    const Noise noise(seed);
    f32* h = field.data();
    return forEachUnder(field, brush, [&](u32 x, u32 z, f32 w) {
        const Vec3 p = field.samplePosition(x, z);
        h[z * field.columns() + x] += noise.simplex(Vec2{p.x, p.z} * frequency) * brush.strength * w;
    });
}

Rect stamp(Heightfield& field, const Brush& brush, Span<const f32> image, u32 width, u32 height, f32 heightScale, f32 rotation, StampBlend blend) {
    if (width < 2 || height < 2 || image.size() < static_cast<usize>(width) * height) return {};
    f32* h = field.data();
    const f32 c = cos(-rotation), s = sin(-rotation);
    return forEachUnder(field, brush, [&](u32 x, u32 z, f32 w) {
        // The sample in the stamp's frame: the brush square [-radius, radius]^2, rotated.
        const Vec3 p = field.samplePosition(x, z);
        const Vec2 d = Vec2{p.x, p.z} - brush.center;
        const Vec2 local{d.x * c - d.y * s, d.x * s + d.y * c};
        const Vec2 uv = local / (2.0f * brush.radius) + Vec2{0.5f, 0.5f};
        if (uv.x < 0.0f || uv.y < 0.0f || uv.x > 1.0f || uv.y > 1.0f) return;
        const f32 gx = uv.x * static_cast<f32>(width - 1), gz = uv.y * static_cast<f32>(height - 1);
        const u32 ix = min(static_cast<u32>(gx), width - 2), iz = min(static_cast<u32>(gz), height - 2);
        const f32 fx = gx - static_cast<f32>(ix), fz = gz - static_cast<f32>(iz);
        const f32 a = lerp(image[iz * width + ix], image[iz * width + ix + 1], fx);
        const f32 b = lerp(image[(iz + 1) * width + ix], image[(iz + 1) * width + ix + 1], fx);
        const f32 value = lerp(a, b, fz) * heightScale;
        f32& v = h[z * field.columns() + x];
        f32 result = v;
        switch (blend) {
        case StampBlend::Add: result = v + value; break;
        case StampBlend::Max: result = max(v, value); break;
        case StampBlend::Min: result = min(v, value); break;
        case StampBlend::Replace: result = value; break;
        }
        v = lerp(v, result, w * clamp(brush.strength, 0.0f, 1.0f));
    });
}

} // namespace nt::terrain
