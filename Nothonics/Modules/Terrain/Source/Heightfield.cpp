#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::terrain {

void Rect::merge(const Rect& other) {
    if (other.empty()) return;
    if (empty()) {
        *this = other;
        return;
    }
    x0 = min(x0, other.x0);
    z0 = min(z0, other.z0);
    x1 = max(x1, other.x1);
    z1 = max(z1, other.z1);
}

Heightfield::Heightfield(u32 columns, u32 rows, f32 spacing, Vec3 origin) { resize(columns, rows, spacing, origin); }

void Heightfield::resize(u32 columns, u32 rows, f32 spacing, Vec3 origin) {
    m_columns = max(columns, 2u);
    m_rows = max(rows, 2u);
    m_spacing = spacing > 0.0f ? spacing : 1.0f;
    m_origin = origin;
    m_heights.resize(m_columns * m_rows);
    for (f32& h : m_heights) h = 0.0f;
    m_holes.clear();
    m_holeCount = 0;
    m_dirty = Rect{0, 0, m_columns, m_rows};
}

void Heightfield::setHeight(u32 x, u32 z, f32 h) {
    m_heights[z * m_columns + x] = h;
    markDirty(Rect{x, z, x + 1, z + 1});
}

f32 Heightfield::heightClamped(i32 x, i32 z) const {
    x = clamp(x, 0, static_cast<i32>(m_columns) - 1);
    z = clamp(z, 0, static_cast<i32>(m_rows) - 1);
    return m_heights[static_cast<u32>(z) * m_columns + static_cast<u32>(x)];
}

void Heightfield::fill(f32 h) {
    for (f32& v : m_heights) v = h;
    markDirty(Rect{0, 0, m_columns, m_rows});
}

Vec2 Heightfield::range(Rect rect) const {
    if (rect.empty()) rect = Rect{0, 0, m_columns, m_rows};
    Vec2 r{3.4e38f, -3.4e38f};
    for (u32 z = rect.z0; z < rect.z1; ++z) {
        for (u32 x = rect.x0; x < rect.x1; ++x) {
            const f32 h = height(x, z);
            r.x = min(r.x, h);
            r.y = max(r.y, h);
        }
    }
    return r;
}

Vec3 Heightfield::samplePosition(u32 x, u32 z) const {
    return m_origin + Vec3{static_cast<f32>(x) * m_spacing, height(x, z), static_cast<f32>(z) * m_spacing};
}

Vec2 Heightfield::toGrid(f32 worldX, f32 worldZ) const { return Vec2{(worldX - m_origin.x) / m_spacing, (worldZ - m_origin.z) / m_spacing}; }

bool Heightfield::contains(f32 worldX, f32 worldZ) const {
    const Vec2 g = toGrid(worldX, worldZ);
    return g.x >= 0.0f && g.y >= 0.0f && g.x <= static_cast<f32>(m_columns - 1) && g.y <= static_cast<f32>(m_rows - 1);
}

namespace {
// The cell and the position within it (clamped to the grid).
void locate(const Heightfield& h, Vec2 g, u32& x, u32& z, f32& fx, f32& fz) {
    g.x = clamp(g.x, 0.0f, static_cast<f32>(h.columns() - 1));
    g.y = clamp(g.y, 0.0f, static_cast<f32>(h.rows() - 1));
    x = min(static_cast<u32>(g.x), h.columns() - 2);
    z = min(static_cast<u32>(g.y), h.rows() - 2);
    fx = g.x - static_cast<f32>(x);
    fz = g.y - static_cast<f32>(z);
}
} // namespace

f32 Heightfield::sample(f32 worldX, f32 worldZ) const {
    u32 x, z;
    f32 fx, fz;
    locate(*this, toGrid(worldX, worldZ), x, z, fx, fz);
    const f32 h00 = height(x, z), h10 = height(x + 1, z), h01 = height(x, z + 1), h11 = height(x + 1, z + 1);
    const f32 h = fx >= fz ? h00 + fx * (h10 - h00) + fz * (h11 - h10) : h00 + fz * (h01 - h00) + fx * (h11 - h01);
    return m_origin.y + h;
}

Vec3 Heightfield::normal(f32 worldX, f32 worldZ) const {
    u32 x, z;
    f32 fx, fz;
    locate(*this, toGrid(worldX, worldZ), x, z, fx, fz);
    const f32 h00 = height(x, z), h10 = height(x + 1, z), h01 = height(x, z + 1), h11 = height(x + 1, z + 1);
    const f32 dx = fx >= fz ? (h10 - h00) : (h11 - h01);
    const f32 dz = fx >= fz ? (h11 - h10) : (h01 - h00);
    return normalize(Vec3{-dx, m_spacing, -dz});
}

Vec3 Heightfield::smoothNormal(f32 worldX, f32 worldZ) const {
    const f32 s = m_spacing;
    const f32 l = sample(worldX - s, worldZ), r = sample(worldX + s, worldZ);
    const f32 d = sample(worldX, worldZ - s), u = sample(worldX, worldZ + s);
    return normalize(Vec3{l - r, 2.0f * s, d - u});
}

f32 Heightfield::slope(f32 worldX, f32 worldZ) const { return acos(clamp(smoothNormal(worldX, worldZ).y, -1.0f, 1.0f)); }

bool Heightfield::raycast(Vec3 origin, Vec3 direction, f32 maxDistance, f32& t, Vec3& hitNormal, const Vec2* heights) const {
    if (!valid()) return false;
    const f32 len = length(direction);
    if (len <= 0.0f) return false;
    const Vec3 dir = direction / len;
    // Clip to the terrain's bounding box.
    const Vec2 r = heights ? *heights : range();
    const Vec3 lo = m_origin + Vec3{0, r.x, 0} - Vec3{1e-4f, 1e-4f, 1e-4f};
    const Vec3 hi = m_origin + Vec3{extent().x, r.y, extent().y} + Vec3{1e-4f, 1e-4f, 1e-4f};
    f32 t0 = 0.0f, t1 = maxDistance;
    for (u32 a = 0; a < 3; ++a) {
        const f32 o = (&origin.x)[a], d = (&dir.x)[a], l = (&lo.x)[a], h = (&hi.x)[a];
        if (abs(d) < 1e-12f) {
            if (o < l || o > h) return false;
            continue;
        }
        f32 ta = (l - o) / d, tb = (h - o) / d;
        if (ta > tb) {
            const f32 tmp = ta;
            ta = tb;
            tb = tmp;
        }
        t0 = max(t0, ta);
        t1 = min(t1, tb);
        if (t0 > t1) return false;
    }
    // Walk the cells along the ray (2D DDA in grid space).
    const Vec3 start = origin + dir * t0;
    Vec2 g = toGrid(start.x, start.z);
    i32 cx = clamp(static_cast<i32>(floor(g.x)), 0, static_cast<i32>(m_columns) - 2);
    i32 cz = clamp(static_cast<i32>(floor(g.y)), 0, static_cast<i32>(m_rows) - 2);
    const f32 dxg = dir.x / m_spacing, dzg = dir.z / m_spacing; // grid units per meter
    const i32 stepX = dxg > 0.0f ? 1 : -1, stepZ = dzg > 0.0f ? 1 : -1;
    const f32 tDeltaX = abs(dxg) > 1e-12f ? 1.0f / abs(dxg) : 3.4e38f;
    const f32 tDeltaZ = abs(dzg) > 1e-12f ? 1.0f / abs(dzg) : 3.4e38f;
    f32 tMaxX = abs(dxg) > 1e-12f ? ((dxg > 0.0f ? static_cast<f32>(cx + 1) - g.x : g.x - static_cast<f32>(cx)) * tDeltaX) : 3.4e38f;
    f32 tMaxZ = abs(dzg) > 1e-12f ? ((dzg > 0.0f ? static_cast<f32>(cz + 1) - g.y : g.y - static_cast<f32>(cz)) * tDeltaZ) : 3.4e38f;
    auto triangle = [&](Vec3 a, Vec3 b, Vec3 c, f32& hit) {
        const Vec3 e1 = b - a, e2 = c - a;
        const Vec3 p = cross(dir, e2);
        const f32 det = dot(e1, p);
        if (abs(det) < 1e-20f) return false;
        const f32 inv = 1.0f / det;
        const Vec3 s = origin - a;
        const f32 u = dot(s, p) * inv;
        if (u < -1e-6f || u > 1.0f + 1e-6f) return false;
        const Vec3 q = cross(s, e1);
        const f32 v = dot(dir, q) * inv;
        if (v < -1e-6f || u + v > 1.0f + 1e-6f) return false;
        hit = dot(e2, q) * inv;
        return hit >= 0.0f && hit <= maxDistance;
    };
    const u32 maxSteps = m_columns + m_rows + 4;
    for (u32 step = 0; step < maxSteps; ++step) {
        if (cx < 0 || cz < 0 || cx >= static_cast<i32>(m_columns) - 1 || cz >= static_cast<i32>(m_rows) - 1) break;
        const u32 x = static_cast<u32>(cx), z = static_cast<u32>(cz);
        if (!hole(x, z)) {
            const Vec3 p00 = samplePosition(x, z), p10 = samplePosition(x + 1, z), p01 = samplePosition(x, z + 1), p11 = samplePosition(x + 1, z + 1);
            f32 best = 3.4e38f, hit;
            Vec3 n{};
            if (triangle(p00, p11, p10, hit) && hit < best) {
                best = hit;
                n = normalize(cross(p11 - p00, p10 - p00));
            }
            if (triangle(p00, p01, p11, hit) && hit < best) {
                best = hit;
                n = normalize(cross(p01 - p00, p11 - p00));
            }
            if (best < 3.4e38f) {
                t = best; // distance along the (normalized) direction
                hitNormal = n.y < 0.0f ? -n : n;
                return true;
            }
        }
        if (min(tMaxX, tMaxZ) + t0 > t1) break;
        if (tMaxX < tMaxZ) {
            cx += stepX;
            tMaxX += tDeltaX;
        } else {
            cz += stepZ;
            tMaxZ += tDeltaZ;
        }
    }
    return false;
}

Rect Heightfield::rectAround(Vec2 center, f32 radius) const {
    const Vec2 lo = toGrid(center.x - radius, center.y - radius);
    const Vec2 hi = toGrid(center.x + radius, center.y + radius);
    const i32 x0 = clamp(static_cast<i32>(floor(lo.x)) - 1, 0, static_cast<i32>(m_columns));
    const i32 z0 = clamp(static_cast<i32>(floor(lo.y)) - 1, 0, static_cast<i32>(m_rows));
    const i32 x1 = clamp(static_cast<i32>(ceil(hi.x)) + 2, 0, static_cast<i32>(m_columns));
    const i32 z1 = clamp(static_cast<i32>(ceil(hi.y)) + 2, 0, static_cast<i32>(m_rows));
    return Rect{static_cast<u32>(x0), static_cast<u32>(z0), static_cast<u32>(x1), static_cast<u32>(z1)};
}

void Heightfield::setHole(u32 cellX, u32 cellZ, bool isHole) {
    if (m_holes.empty()) {
        if (!isHole) return;
        m_holes.resize((m_columns - 1) * (m_rows - 1));
        for (u8& h : m_holes) h = 0;
    }
    u8& h = m_holes[cellZ * (m_columns - 1) + cellX];
    if ((h != 0) == isHole) return;
    h = isHole ? 1 : 0;
    m_holeCount = isHole ? m_holeCount + 1 : m_holeCount - 1;
    if (m_holeCount == 0) m_holes.clear();
    markDirty(Rect{cellX, cellZ, cellX + 2, cellZ + 2});
}

void Heightfield::markDirty(Rect rect) {
    rect.x1 = min(rect.x1, m_columns);
    rect.z1 = min(rect.z1, m_rows);
    m_dirty.merge(rect);
}

Rect Heightfield::chunkRect(u32 chunkX, u32 chunkZ, u32 chunkSize) const {
    const u32 x0 = chunkX * chunkSize, z0 = chunkZ * chunkSize;
    return Rect{x0, z0, min(x0 + chunkSize + 1, m_columns), min(z0 + chunkSize + 1, m_rows)};
}

Aabb Heightfield::chunkBounds(u32 chunkX, u32 chunkZ, u32 chunkSize) const {
    const Rect r = chunkRect(chunkX, chunkZ, chunkSize);
    const Vec2 h = range(r);
    return Aabb{m_origin + Vec3{static_cast<f32>(r.x0) * m_spacing, h.x, static_cast<f32>(r.z0) * m_spacing},
                m_origin + Vec3{static_cast<f32>(r.x1 - 1) * m_spacing, h.y, static_cast<f32>(r.z1 - 1) * m_spacing}};
}

Heightfield Heightfield::resampled(u32 columns, u32 rows) const {
    columns = max(columns, 2u);
    rows = max(rows, 2u);
    const f32 spacing = extent().x / static_cast<f32>(columns - 1);
    Heightfield out(columns, rows, spacing, m_origin);
    for (u32 z = 0; z < rows; ++z) {
        for (u32 x = 0; x < columns; ++x) {
            const f32 gx = static_cast<f32>(x) * static_cast<f32>(m_columns - 1) / static_cast<f32>(columns - 1);
            const f32 gz = static_cast<f32>(z) * static_cast<f32>(m_rows - 1) / static_cast<f32>(rows - 1);
            const i32 ix = static_cast<i32>(floor(gx)), iz = static_cast<i32>(floor(gz));
            const f32 fx = gx - static_cast<f32>(ix), fz = gz - static_cast<f32>(iz);
            const f32 a = lerp(heightClamped(ix, iz), heightClamped(ix + 1, iz), fx);
            const f32 b = lerp(heightClamped(ix, iz + 1), heightClamped(ix + 1, iz + 1), fx);
            out.m_heights[z * columns + x] = lerp(a, b, fz);
        }
    }
    return out;
}

} // namespace nt::terrain
