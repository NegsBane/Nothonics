#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Noise.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Generation.h>

#include "Parallel.h"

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
    // The tables of a seed are kept: whoever shapes a landscape point by point asks many thousand times for the same few
    // seeds, and making the tables takes far longer than the noise itself
    struct Tables {
        u64 seed = 0;
        bool made = false;
        Noise noise{0}, warp{0};
    };
    constexpr u32 kKept = 8;
    thread_local Tables kept[kKept];
    thread_local u32 next = 0;
    const Tables* tables = nullptr;
    for (const Tables& t : kept) {
        if (t.made && t.seed == layer.seed) tables = &t;
    }
    if (!tables) {
        Tables& t = kept[next++ % kKept];
        t.seed = layer.seed, t.made = true, t.noise = Noise(layer.seed), t.warp = Noise(layer.seed ^ 0x9E3779B97F4A7C15ull);
        tables = &t;
    }
    return layerValue(layer, tables->noise, tables->warp, world);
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
    // The settings suit heights of this many meters: what the water does depends on how steep it is, not on the distance
    // between the samples.
    const f32 unit = 128.0f * field.spacing(), perMeter = 1.0f / unit;
    // One drop: from somewhere in a part of the land to where it ends
    const auto fall = [&](Pcg32& random, const Rect& from, Rect& changed) {
        Vec2 pos{random.nextFloat(static_cast<f32>(from.x0), static_cast<f32>(from.x1)), random.nextFloat(static_cast<f32>(from.z0), static_cast<f32>(from.z1))};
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
            if (len < 1e-8f) return;
            dir = dir / len;
            pos += dir;
            if (pos.x < 0.0f || pos.y < 0.0f || pos.x >= static_cast<f32>(cols - 2) || pos.y >= static_cast<f32>(rows - 2)) return;
            f32 newHeight;
            Vec2 unused;
            heightAndGradient(field, pos, newHeight, unused);
            const f32 deltaH = (newHeight - height) * perMeter;
            const f32 capacity = max(-deltaH * speed * water * s.capacity, s.minCapacity);
            if (sediment > capacity || deltaH > 0.0f) {
                // Deposit at the previous position (bilinear).
                const f32 amount = deltaH > 0.0f ? min(deltaH, sediment) : (sediment - capacity) * s.deposition;
                sediment -= amount;
                const f32 meters = amount * unit;
                const u32 i = static_cast<u32>(nz) * cols + static_cast<u32>(nx);
                h[i] += meters * (1 - cellOffset.x) * (1 - cellOffset.y);
                h[i + 1] += meters * cellOffset.x * (1 - cellOffset.y);
                h[i + cols] += meters * (1 - cellOffset.x) * cellOffset.y;
                h[i + cols + 1] += meters * cellOffset.x * cellOffset.y;
            } else {
                const f32 amount = min((capacity - sediment) * s.erosion, -deltaH);
                f32 taken = 0.0f;
                const bool inside = nx >= r && nz >= r && nx + r < static_cast<i32>(cols) && nz + r < static_cast<i32>(rows);
                for (const Tap& t : brush) {
                    const i32 x = nx + t.dx, z = nz + t.dz;
                    if (!inside && (x < 0 || z < 0 || x >= static_cast<i32>(cols) || z >= static_cast<i32>(rows))) continue;
                    // Never deeper than where the water goes: holes would grow without end.
                    f32& at = h[static_cast<u32>(z) * cols + static_cast<u32>(x)];
                    const f32 meters = min(amount * unit * t.w, max(at - newHeight, 0.0f));
                    at -= meters;
                    taken += meters;
                }
                sediment += taken * perMeter;
            }
            changed.x0 = min(changed.x0, static_cast<u32>(max(nx - r, 0)));
            changed.z0 = min(changed.z0, static_cast<u32>(max(nz - r, 0)));
            changed.x1 = max(changed.x1, min(static_cast<u32>(nx + r + 2), cols));
            changed.z1 = max(changed.z1, min(static_cast<u32>(nz + r + 2), rows));
            speed = sqrt(max(speed * speed - deltaH * s.gravity, 0.0f)); // faster on its way down
            water *= 1.0f - s.evaporation;
        }
    };
    // Many threads at a time, and always with the same result: a drop goes so far at most, so parts with others between them
    // do not touch the same samples. All parts have some of their rain before any has more.
    const u32 part = max(192u, 2 * (s.maxSteps + static_cast<u32>(r) + 3));
    const u32 across = max(cols / part, 1u), down = max(rows / part, 1u);
    constexpr u32 kRounds = 4;
    Array<Rect> changes;
    changes.resize(across * down);
    for (Rect& change : changes) change = {cols, rows, 0, 0};
    Array<u32> group;
    for (u32 round = 0; round < kRounds; ++round) {
        for (u32 color = 0; color < 4; ++color) {
            group.clear();
            for (u32 i = 0; i < across * down; ++i) {
                if ((i % across % 2) + (i / across % 2) * 2 == color) group.push(i);
            }
            const auto rain = [&](u32 begin, u32 end) {
                for (u32 g = begin; g < end; ++g) {
                    const u32 x = group[g] % across, z = group[g] / across;
                    const Rect from{x * (cols - 2) / across, z * (rows - 2) / down, (x + 1) * (cols - 2) / across, (z + 1) * (rows - 2) / down};
                    const u64 drops = static_cast<u64>(s.droplets) * from.width() * from.depth() / (static_cast<u64>(cols - 2) * (rows - 2));
                    Pcg32 random(s.seed * 0x9E3779B97F4A7C15ull + (static_cast<u64>(group[g]) << 8 | round));
                    for (u64 d = drops * round / kRounds; d < drops * (round + 1) / kRounds; ++d) fall(random, from, changes[group[g]]);
                }
            };
            if (group.size() > 1 && jobs::isInitialized()) jobs::parallelFor(group.size(), 1, rain, jobs::Priority::Normal, "Rain");
            else rain(0, group.size());
        }
    }
    Rect changed;
    for (const Rect& change : changes) changed.merge(change);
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
    // First how much leaves each sample, per meter that a neighbor is too low; then each takes what comes to it.
    Array<f32> before, leaves, share;
    before.resize(cols * rows);
    leaves.resize(cols * rows);
    share.resize(cols * rows);
    const auto next = [&](u32 x, u32 z, u32 k, u32& index) {
        const i32 nx = static_cast<i32>(x) + dx[k], nz = static_cast<i32>(z) + dz[k];
        if (nx < 0 || nz < 0 || nx >= static_cast<i32>(cols) || nz >= static_cast<i32>(rows)) return false;
        index = static_cast<u32>(nz) * cols + static_cast<u32>(nx);
        return true;
    };
    for (u32 it = 0; it < s.iterations; ++it) {
        __builtin_memcpy(before.data(), h, static_cast<usize>(cols) * rows * sizeof(f32));
        forRows(rows, [&](u32 begin, u32 end) {
            for (u32 z = begin; z < end; ++z) {
                for (u32 x = 0; x < cols; ++x) {
                    const u32 i = z * cols + x;
                    f32 total = 0.0f, most = 0.0f;
                    u32 n = 0;
                    for (u32 k = 0; k < 8; ++k) {
                        if (!next(x, z, k, n)) continue;
                        const f32 over = before[i] - before[n] - talus * distance[k];
                        if (over <= 0.0f) continue;
                        total += over;
                        most = max(most, over);
                    }
                    // Half of the largest excess, so that the slope settles at the talus angle, shared out
                    leaves[i] = s.rate * most * 0.5f;
                    share[i] = total > 0.0f ? leaves[i] / total : 0.0f;
                }
            }
        });
        forRows(rows, [&](u32 begin, u32 end) {
            for (u32 z = begin; z < end; ++z) {
                for (u32 x = 0; x < cols; ++x) {
                    const u32 i = z * cols + x;
                    f32 change = -leaves[i];
                    u32 n = 0;
                    for (u32 k = 0; k < 8; ++k) {
                        if (!next(x, z, k, n) || share[n] <= 0.0f) continue;
                        change += share[n] * max(before[n] - before[i] - talus * distance[k], 0.0f);
                    }
                    h[i] += change;
                }
            }
        });
    }
    field.markDirty(Rect{0, 0, cols, rows});
}

} // namespace nt::terrain
