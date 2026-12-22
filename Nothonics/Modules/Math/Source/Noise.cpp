#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Noise.h>

namespace nt {
namespace {

// The 12 edge midpoints of a cube: gradients for 3D noise (and, ignoring z, 2D simplex).
constexpr f32 kGradients3[12][3] = {{1, 1, 0}, {-1, 1, 0}, {1, -1, 0}, {-1, -1, 0}, {1, 0, 1}, {-1, 0, 1},
                                    {1, 0, -1}, {-1, 0, -1}, {0, 1, 1}, {0, -1, 1}, {0, 1, -1}, {0, -1, -1}};
// Eight directions for 2D Perlin noise.
constexpr f32 kGradients2[8][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};

// Scales 3D simplex (radius^2 0.5, gradients of length sqrt 2) to [-1, 1]: the measured peak of
// the unscaled sum is 0.013007 (found by dense search with hill climbing), so 1 / 0.013007 = 76.88,
// rounded down to keep a margin.
constexpr f32 kSimplex3Scale = 76.8f;

constexpr f32 fade(f32 t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

inline i32 floorToInt(f32 v) {
    const i32 i = static_cast<i32>(v);
    return v < static_cast<f32>(i) ? i - 1 : i;
}

inline f32 gradientDot3(u32 hash, f32 x, f32 y, f32 z) {
    const f32* g = kGradients3[hash % 12];
    return g[0] * x + g[1] * y + g[2] * z;
}

inline u32 mix32(u32 h) {
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

inline f32 unitFloat(u32 h) { return static_cast<f32>(h >> 8) * 0x1p-24f; }

} // namespace

Noise::Noise(u64 seed) : m_seed(static_cast<u32>(seed ^ (seed >> 32))) {
    for (u32 i = 0; i < 256; ++i) {
        m_permutation[i] = static_cast<u8>(i);
    }
    Pcg32 rng(seed);
    for (u32 i = 255; i > 0; --i) { // Fisher-Yates
        const u32 j = rng.nextBelow(i + 1);
        const u8 swap = m_permutation[i];
        m_permutation[i] = m_permutation[j];
        m_permutation[j] = swap;
    }
    for (u32 i = 0; i < 256; ++i) {
        m_permutation[256 + i] = m_permutation[i];
    }
}

u32 Noise::hashCell(i32 x, i32 y, i32 z) const {
    return mix32(m_seed ^ (static_cast<u32>(x) * 0x8DA6B343u) ^ (static_cast<u32>(y) * 0xD8163841u) ^
                 (static_cast<u32>(z) * 0xCB1AB31Fu));
}

// --- Perlin --------------------------------------------------------------------------------------

f32 Noise::perlin(Vec2 p) const {
    const i32 xi = floorToInt(p.x);
    const i32 yi = floorToInt(p.y);
    const f32 x = p.x - static_cast<f32>(xi);
    const f32 y = p.y - static_cast<f32>(yi);
    const u32 X = static_cast<u32>(xi) & 255u;
    const u32 Y = static_cast<u32>(yi) & 255u;
    const u8* perm = m_permutation;

    auto corner = [&](u32 cx, u32 cy, f32 dx, f32 dy) {
        const f32* g = kGradients2[perm[perm[X + cx] + Y + cy] & 7u];
        return g[0] * dx + g[1] * dy;
    };
    const f32 u = fade(x);
    const f32 v = fade(y);
    const f32 bottom = lerp(corner(0, 0, x, y), corner(1, 0, x - 1.0f, y), u);
    const f32 top = lerp(corner(0, 1, x, y - 1.0f), corner(1, 1, x - 1.0f, y - 1.0f), u);
    return lerp(bottom, top, v);
}

f32 Noise::perlin(Vec3 p) const {
    const i32 xi = floorToInt(p.x);
    const i32 yi = floorToInt(p.y);
    const i32 zi = floorToInt(p.z);
    const f32 x = p.x - static_cast<f32>(xi);
    const f32 y = p.y - static_cast<f32>(yi);
    const f32 z = p.z - static_cast<f32>(zi);
    const u32 X = static_cast<u32>(xi) & 255u;
    const u32 Y = static_cast<u32>(yi) & 255u;
    const u32 Z = static_cast<u32>(zi) & 255u;
    const u8* perm = m_permutation;

    const u32 a = perm[X] + Y;
    const u32 aa = perm[a] + Z;
    const u32 ab = perm[a + 1] + Z;
    const u32 b = perm[X + 1] + Y;
    const u32 ba = perm[b] + Z;
    const u32 bb = perm[b + 1] + Z;

    const f32 u = fade(x);
    const f32 v = fade(y);
    const f32 w = fade(z);
    const f32 x1 = x - 1.0f;
    const f32 y1 = y - 1.0f;
    const f32 z1 = z - 1.0f;
    return lerp(lerp(lerp(gradientDot3(perm[aa], x, y, z), gradientDot3(perm[ba], x1, y, z), u),
                     lerp(gradientDot3(perm[ab], x, y1, z), gradientDot3(perm[bb], x1, y1, z), u), v),
                lerp(lerp(gradientDot3(perm[aa + 1], x, y, z1), gradientDot3(perm[ba + 1], x1, y, z1), u),
                     lerp(gradientDot3(perm[ab + 1], x, y1, z1), gradientDot3(perm[bb + 1], x1, y1, z1), u), v),
                w);
}

// --- Simplex -------------------------------------------------------------------------------------

f32 Noise::simplex(Vec2 p) const {
    constexpr f32 kSkew = 0.36602540378443864676f;   // (sqrt(3) - 1) / 2
    constexpr f32 kUnskew = 0.21132486540518711775f; // (3 - sqrt(3)) / 6

    const f32 s = (p.x + p.y) * kSkew;
    const i32 i = floorToInt(p.x + s);
    const i32 j = floorToInt(p.y + s);
    const f32 t = static_cast<f32>(i + j) * kUnskew;
    const f32 x0 = p.x - (static_cast<f32>(i) - t);
    const f32 y0 = p.y - (static_cast<f32>(j) - t);

    const u32 i1 = x0 > y0 ? 1u : 0u; // which triangle of the skewed cell
    const u32 j1 = 1u - i1;
    const f32 x1 = x0 - static_cast<f32>(i1) + kUnskew;
    const f32 y1 = y0 - static_cast<f32>(j1) + kUnskew;
    const f32 x2 = x0 - 1.0f + 2.0f * kUnskew;
    const f32 y2 = y0 - 1.0f + 2.0f * kUnskew;

    const u32 ii = static_cast<u32>(i) & 255u;
    const u32 jj = static_cast<u32>(j) & 255u;
    const u8* perm = m_permutation;

    auto contribution = [](u32 hash, f32 x, f32 y) {
        f32 falloff = 0.5f - x * x - y * y;
        if (falloff <= 0.0f) {
            return 0.0f;
        }
        falloff *= falloff;
        return falloff * falloff * gradientDot3(hash, x, y, 0.0f);
    };
    const f32 n0 = contribution(perm[ii + perm[jj]], x0, y0);
    const f32 n1 = contribution(perm[ii + i1 + perm[jj + j1]], x1, y1);
    const f32 n2 = contribution(perm[ii + 1 + perm[jj + 1]], x2, y2);
    return 70.0f * (n0 + n1 + n2);
}

f32 Noise::simplex(Vec3 p) const {
    constexpr f32 kSkew = 1.0f / 3.0f;
    constexpr f32 kUnskew = 1.0f / 6.0f;

    const f32 s = (p.x + p.y + p.z) * kSkew;
    const i32 i = floorToInt(p.x + s);
    const i32 j = floorToInt(p.y + s);
    const i32 k = floorToInt(p.z + s);
    const f32 t = static_cast<f32>(i + j + k) * kUnskew;
    const f32 x0 = p.x - (static_cast<f32>(i) - t);
    const f32 y0 = p.y - (static_cast<f32>(j) - t);
    const f32 z0 = p.z - (static_cast<f32>(k) - t);

    // Which of the six tetrahedra of the skewed cube: order the offsets.
    u32 i1, j1, k1, i2, j2, k2;
    if (x0 >= y0) {
        if (y0 >= z0) {
            i1 = 1, j1 = 0, k1 = 0, i2 = 1, j2 = 1, k2 = 0;
        } else if (x0 >= z0) {
            i1 = 1, j1 = 0, k1 = 0, i2 = 1, j2 = 0, k2 = 1;
        } else {
            i1 = 0, j1 = 0, k1 = 1, i2 = 1, j2 = 0, k2 = 1;
        }
    } else {
        if (y0 < z0) {
            i1 = 0, j1 = 0, k1 = 1, i2 = 0, j2 = 1, k2 = 1;
        } else if (x0 < z0) {
            i1 = 0, j1 = 1, k1 = 0, i2 = 0, j2 = 1, k2 = 1;
        } else {
            i1 = 0, j1 = 1, k1 = 0, i2 = 1, j2 = 1, k2 = 0;
        }
    }

    const f32 x1 = x0 - static_cast<f32>(i1) + kUnskew;
    const f32 y1 = y0 - static_cast<f32>(j1) + kUnskew;
    const f32 z1 = z0 - static_cast<f32>(k1) + kUnskew;
    const f32 x2 = x0 - static_cast<f32>(i2) + 2.0f * kUnskew;
    const f32 y2 = y0 - static_cast<f32>(j2) + 2.0f * kUnskew;
    const f32 z2 = z0 - static_cast<f32>(k2) + 2.0f * kUnskew;
    const f32 x3 = x0 - 1.0f + 3.0f * kUnskew;
    const f32 y3 = y0 - 1.0f + 3.0f * kUnskew;
    const f32 z3 = z0 - 1.0f + 3.0f * kUnskew;

    const u32 ii = static_cast<u32>(i) & 255u;
    const u32 jj = static_cast<u32>(j) & 255u;
    const u32 kk = static_cast<u32>(k) & 255u;
    const u8* perm = m_permutation;

    // Radius^2 of 0.5 (not Gustavson's 0.6) keeps each kernel inside its simplex, so the noise
    // has no discontinuities.
    auto contribution = [](u32 hash, f32 x, f32 y, f32 z) {
        f32 falloff = 0.5f - x * x - y * y - z * z;
        if (falloff <= 0.0f) {
            return 0.0f;
        }
        falloff *= falloff;
        return falloff * falloff * gradientDot3(hash, x, y, z);
    };
    const f32 n0 = contribution(perm[ii + perm[jj + perm[kk]]], x0, y0, z0);
    const f32 n1 = contribution(perm[ii + i1 + perm[jj + j1 + perm[kk + k1]]], x1, y1, z1);
    const f32 n2 = contribution(perm[ii + i2 + perm[jj + j2 + perm[kk + k2]]], x2, y2, z2);
    const f32 n3 = contribution(perm[ii + 1 + perm[jj + 1 + perm[kk + 1]]], x3, y3, z3);
    return kSimplex3Scale * (n0 + n1 + n2 + n3);
}

// --- Worley --------------------------------------------------------------------------------------

WorleyResult Noise::worley(Vec2 p) const {
    const i32 cx = floorToInt(p.x);
    const i32 cy = floorToInt(p.y);
    f32 f1 = kMaxF32;
    f32 f2 = kMaxF32;
    for (i32 dy = -1; dy <= 1; ++dy) {
        for (i32 dx = -1; dx <= 1; ++dx) {
            const u32 h = hashCell(cx + dx, cy + dy, 0);
            const f32 fx = static_cast<f32>(cx + dx) + unitFloat(h);
            const f32 fy = static_cast<f32>(cy + dy) + unitFloat(mix32(h));
            const f32 d = (fx - p.x) * (fx - p.x) + (fy - p.y) * (fy - p.y);
            if (d < f1) {
                f2 = f1;
                f1 = d;
            } else if (d < f2) {
                f2 = d;
            }
        }
    }
    return {sqrt(f1), sqrt(f2)};
}

WorleyResult Noise::worley(Vec3 p) const {
    const i32 cx = floorToInt(p.x);
    const i32 cy = floorToInt(p.y);
    const i32 cz = floorToInt(p.z);
    f32 f1 = kMaxF32;
    f32 f2 = kMaxF32;
    for (i32 dz = -1; dz <= 1; ++dz) {
        for (i32 dy = -1; dy <= 1; ++dy) {
            for (i32 dx = -1; dx <= 1; ++dx) {
                const u32 h0 = hashCell(cx + dx, cy + dy, cz + dz);
                const u32 h1 = mix32(h0);
                const u32 h2 = mix32(h1);
                const f32 fx = static_cast<f32>(cx + dx) + unitFloat(h0) - p.x;
                const f32 fy = static_cast<f32>(cy + dy) + unitFloat(h1) - p.y;
                const f32 fz = static_cast<f32>(cz + dz) + unitFloat(h2) - p.z;
                const f32 d = fx * fx + fy * fy + fz * fz;
                if (d < f1) {
                    f2 = f1;
                    f1 = d;
                } else if (d < f2) {
                    f2 = d;
                }
            }
        }
    }
    return {sqrt(f1), sqrt(f2)};
}

} // namespace nt
