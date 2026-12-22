#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Generation.h>

namespace nt::terrain {

namespace {

f32 layerValue(const NoiseLayer& layer, const Noise& noise, const Noise& warpNoise, Vec2 p) {
    if (layer.warp > 0.0f) {
        const Vec2 q = p * (layer.frequency * 0.5f);
        p += Vec2{warpNoise.simplex(q), warpNoise.simplex(q + Vec2{31.7f, 17.3f})} * layer.warp;
    }
    FractalSettings fractal;
    fractal.octaves = max(layer.octaves, 1u);
    fractal.frequency = layer.frequency;
    fractal.lacunarity = layer.lacunarity;
    fractal.gain = layer.gain;
    f32 v = 0.0f;
    switch (layer.type) {
    case NoiseType::Simplex: v = fbm(p, fractal, [&](Vec2 q) { return noise.simplex(q); }) * 0.5f + 0.5f; break;
    case NoiseType::Perlin: v = fbm(p, fractal, [&](Vec2 q) { return noise.perlin(q); }) * 0.5f + 0.5f; break;
    case NoiseType::Ridged: v = ridged(p, fractal, [&](Vec2 q) { return noise.simplex(q); }); break;
    case NoiseType::Billow: v = turbulence(p, fractal, [&](Vec2 q) { return noise.simplex(q); }); break;
    case NoiseType::Cellular: v = fbm(p, fractal, [&](Vec2 q) { return min(noise.worley(q).f1, 1.0f); }); break;
    }
    v = clamp(v, 0.0f, 1.0f);
    if (layer.exponent != 1.0f) v = pow(v, max(layer.exponent, 0.01f));
    return v;
}

} // namespace

f32 evaluateLayer(const NoiseLayer& layer, Vec2 world) {
    const Noise noise(layer.seed), warpNoise(layer.seed ^ 0x9E3779B97F4A7C15ull);
    return layerValue(layer, noise, warpNoise, world);
}

void generate(Heightfield& field, Span<const NoiseLayer> layers, bool clear) {
    if (clear) field.fill(0.0f);
    f32* h = field.data();
    const Vec3 origin = field.origin();
    for (const NoiseLayer& layer : layers) {
        if (!layer.enabled) continue;
        const Noise noise(layer.seed), warpNoise(layer.seed ^ 0x9E3779B97F4A7C15ull);
        for (u32 z = 0; z < field.rows(); ++z) {
            for (u32 x = 0; x < field.columns(); ++x) {
                const Vec2 world{origin.x + static_cast<f32>(x) * field.spacing(), origin.z + static_cast<f32>(z) * field.spacing()};
                f32& current = h[z * field.columns() + x];
                // Height mask (with fades at both ends).
                f32 mask = 1.0f;
                if (layer.maskMin > -1e29f || layer.maskMax < 1e29f) {
                    const f32 fade = max(layer.maskFade, 1e-6f);
                    mask = clamp((current - layer.maskMin) / fade + 0.5f, 0.0f, 1.0f) * clamp((layer.maskMax - current) / fade + 0.5f, 0.0f, 1.0f);
                }
                if (mask <= 0.0f) continue;
                const f32 v = layerValue(layer, noise, warpNoise, world) * layer.amplitude + layer.offset;
                f32 result = current;
                switch (layer.blend) {
                case LayerBlend::Add: result = current + v; break;
                case LayerBlend::Subtract: result = current - v; break;
                case LayerBlend::Multiply: result = current * (v / max(layer.amplitude + layer.offset, 1e-6f)); break;
                case LayerBlend::Max: result = max(current, v); break;
                case LayerBlend::Min: result = min(current, v); break;
                case LayerBlend::Replace: result = v; break;
                }
                current = lerp(current, result, mask);
            }
        }
    }
    field.markDirty(Rect{0, 0, field.columns(), field.rows()});
}

void radialFalloff(Heightfield& field, Vec2 center, f32 radius, f32 falloff, f32 floor) {
    for (u32 z = 0; z < field.rows(); ++z) {
        for (u32 x = 0; x < field.columns(); ++x) {
            const Vec3 p = field.samplePosition(x, z);
            const f32 d = length(Vec2{p.x, p.z} - center);
            const f32 t = clamp((d - radius) / max(falloff, 1e-6f), 0.0f, 1.0f);
            const f32 s = t * t * (3.0f - 2.0f * t);
            field.data()[z * field.columns() + x] = lerp(field.height(x, z), floor, s);
        }
    }
    field.markDirty(Rect{0, 0, field.columns(), field.rows()});
}

// --- Erosion -----------------------------------------------------------------------------------------------

namespace {

// Height and gradient (per sample) at a fractional grid position (bilinear).
void heightAndGradient(const Heightfield& f, Vec2 pos, f32& height, Vec2& gradient) {
    const u32 x = static_cast<u32>(pos.x), z = static_cast<u32>(pos.y);
    const f32 u = pos.x - static_cast<f32>(x), v = pos.y - static_cast<f32>(z);
    const f32 h00 = f.height(x, z), h10 = f.height(x + 1, z), h01 = f.height(x, z + 1), h11 = f.height(x + 1, z + 1);
    gradient = Vec2{(h10 - h00) * (1.0f - v) + (h11 - h01) * v, (h01 - h00) * (1.0f - u) + (h11 - h10) * u};
    height = h00 * (1 - u) * (1 - v) + h10 * u * (1 - v) + h01 * (1 - u) * v + h11 * u * v;
}

} // namespace

Rect erodeHydraulic(Heightfield& field, const HydraulicErosion& s) {
    const u32 cols = field.columns(), rows = field.rows();
    if (cols < 4 || rows < 4) return {};
    f32* h = field.data();
    // Erosion brush: offsets within the radius, weights falling off linearly, normalized.
    struct Tap {
        i32 dx, dz;
        f32 w;
    };
    Array<Tap> brush;
    const i32 r = static_cast<i32>(max(s.radius, 1u));
    f32 total = 0.0f;
    for (i32 dz = -r; dz <= r; ++dz) {
        for (i32 dx = -r; dx <= r; ++dx) {
            const f32 d = sqrt(static_cast<f32>(dx * dx + dz * dz));
            if (d >= static_cast<f32>(r)) continue;
            const f32 w = static_cast<f32>(r) - d;
            brush.push(Tap{dx, dz, w});
            total += w;
        }
    }
    for (Tap& t : brush) t.w /= total;
    Pcg32 random(s.seed);
    Rect changed{cols, rows, 0, 0};
    for (u32 d = 0; d < s.droplets; ++d) {
        Vec2 pos{random.nextFloat(0.0f, static_cast<f32>(cols - 2)), random.nextFloat(0.0f, static_cast<f32>(rows - 2))};
        Vec2 dir{};
        f32 speed = 1.0f, water = 1.0f, sediment = 0.0f;
        for (u32 step = 0; step < s.maxSteps; ++step) {
            const i32 nx = static_cast<i32>(pos.x), nz = static_cast<i32>(pos.y);
            const Vec2 cellOffset{pos.x - static_cast<f32>(nx), pos.y - static_cast<f32>(nz)};
            f32 height;
            Vec2 gradient;
            heightAndGradient(field, pos, height, gradient);
            dir = dir * s.inertia - gradient * (1.0f - s.inertia);
            const f32 len = length(dir);
            if (len < 1e-8f) break;
            dir = dir / len;
            pos += dir;
            if (pos.x < 0.0f || pos.y < 0.0f || pos.x >= static_cast<f32>(cols - 2) || pos.y >= static_cast<f32>(rows - 2)) break;
            f32 newHeight;
            Vec2 unused;
            heightAndGradient(field, pos, newHeight, unused);
            const f32 deltaH = newHeight - height;
            const f32 capacity = max(-deltaH * speed * water * s.capacity, s.minCapacity);
            if (sediment > capacity || deltaH > 0.0f) {
                // Deposit at the previous position (bilinear).
                const f32 amount = deltaH > 0.0f ? min(deltaH, sediment) : (sediment - capacity) * s.deposition;
                sediment -= amount;
                const u32 i = static_cast<u32>(nz) * cols + static_cast<u32>(nx);
                h[i] += amount * (1 - cellOffset.x) * (1 - cellOffset.y);
                h[i + 1] += amount * cellOffset.x * (1 - cellOffset.y);
                h[i + cols] += amount * (1 - cellOffset.x) * cellOffset.y;
                h[i + cols + 1] += amount * cellOffset.x * cellOffset.y;
            } else {
                const f32 amount = min((capacity - sediment) * s.erosion, -deltaH);
                for (const Tap& t : brush) {
                    const i32 x = nx + t.dx, z = nz + t.dz;
                    if (x < 0 || z < 0 || x >= static_cast<i32>(cols) || z >= static_cast<i32>(rows)) continue;
                    h[static_cast<u32>(z) * cols + static_cast<u32>(x)] -= amount * t.w;
                }
                sediment += amount;
            }
            changed.x0 = min(changed.x0, static_cast<u32>(max(nx - r, 0)));
            changed.z0 = min(changed.z0, static_cast<u32>(max(nz - r, 0)));
            changed.x1 = max(changed.x1, min(static_cast<u32>(nx + r + 2), cols));
            changed.z1 = max(changed.z1, min(static_cast<u32>(nz + r + 2), rows));
            speed = sqrt(max(speed * speed + deltaH * s.gravity, 0.0f));
            water *= 1.0f - s.evaporation;
        }
    }
    if (changed.empty()) return {};
    field.markDirty(changed);
    return changed;
}

void erodeThermal(Heightfield& field, const ThermalErosion& s) {
    const u32 cols = field.columns(), rows = field.rows();
    f32* h = field.data();
    const f32 talus = tan(s.talusAngle) * field.spacing();
    const i32 dx[8] = {1, -1, 0, 0, 1, -1, 1, -1};
    const i32 dz[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    const f32 distance[8] = {1, 1, 1, 1, 1.41421356f, 1.41421356f, 1.41421356f, 1.41421356f};
    Array<f32> delta;
    delta.resize(cols * rows);
    for (u32 it = 0; it < s.iterations; ++it) {
        for (f32& d : delta) d = 0.0f;
        for (u32 z = 0; z < rows; ++z) {
            for (u32 x = 0; x < cols; ++x) {
                const f32 hc = h[z * cols + x];
                f32 excess[8];
                f32 totalExcess = 0.0f, maxExcess = 0.0f;
                for (u32 k = 0; k < 8; ++k) {
                    excess[k] = 0.0f;
                    const i32 nx = static_cast<i32>(x) + dx[k], nz = static_cast<i32>(z) + dz[k];
                    if (nx < 0 || nz < 0 || nx >= static_cast<i32>(cols) || nz >= static_cast<i32>(rows)) continue;
                    const f32 diff = hc - h[static_cast<u32>(nz) * cols + static_cast<u32>(nx)] - talus * distance[k];
                    if (diff > 0.0f) {
                        excess[k] = diff;
                        totalExcess += diff;
                        maxExcess = max(maxExcess, diff);
                    }
                }
                if (totalExcess <= 0.0f) continue;
                // Move half the largest excess (so the slope settles at the talus angle), shared out.
                const f32 moved = s.rate * maxExcess * 0.5f;
                delta[z * cols + x] -= moved;
                for (u32 k = 0; k < 8; ++k) {
                    if (excess[k] <= 0.0f) continue;
                    const u32 n = static_cast<u32>(static_cast<i32>(z) + dz[k]) * cols + static_cast<u32>(static_cast<i32>(x) + dx[k]);
                    delta[n] += moved * excess[k] / totalExcess;
                }
            }
        }
        for (u32 i = 0; i < cols * rows; ++i) h[i] += delta[i];
    }
    field.markDirty(Rect{0, 0, cols, rows});
}

} // namespace nt::terrain
