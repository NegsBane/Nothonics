#pragma once

// Heightfield terrain data: heights on a regular grid in XZ (y up), with optional holes per cell,
// chunking for rendering and streaming, and dirty-region tracking for incremental GPU uploads.
//
// Each cell (between samples x..x+1, z..z+1) is two triangles split along the diagonal from
// (x, z) to (x+1, z+1); sample(), normals and ray casts use the same triangles as the meshes and
// the physics collider, so they all agree exactly.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Core/Span.h>
#include <Nothonics/Math/Geometry.h>
#include <Nothonics/Math/Vector.h>

namespace nt::terrain {

// A rectangle of samples [x0, x1) x [z0, z1).
struct Rect {
    u32 x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    bool empty() const { return x1 <= x0 || z1 <= z0; }
    u32 width() const { return x1 - x0; }
    u32 depth() const { return z1 - z0; }
    void merge(const Rect& other);
};

class Heightfield {
public:
    Heightfield() = default;
    Heightfield(u32 columns, u32 rows, f32 spacing = 1.0f, Vec3 origin = {});
    void resize(u32 columns, u32 rows, f32 spacing = 1.0f, Vec3 origin = {});

    u32 columns() const { return m_columns; }
    u32 rows() const { return m_rows; }
    f32 spacing() const { return m_spacing; }
    Vec3 origin() const { return m_origin; } // the world position of sample (0, 0) at height 0
    void setOrigin(Vec3 origin) { m_origin = origin; }
    Vec2 extent() const { return Vec2{static_cast<f32>(m_columns - 1) * m_spacing, static_cast<f32>(m_rows - 1) * m_spacing}; }
    bool valid() const { return m_columns >= 2 && m_rows >= 2; }

    // --- Samples (heights relative to the origin's y)
    f32 height(u32 x, u32 z) const { return m_heights[z * m_columns + x]; }
    void setHeight(u32 x, u32 z, f32 h);
    f32* data() { return m_heights.data(); }
    Span<const f32> heights() const { return m_heights.span(); }
    f32 heightClamped(i32 x, i32 z) const;
    void fill(f32 h);
    // Lowest and highest sample in a rectangle (all of it when empty).
    Vec2 range(Rect rect = {}) const;

    // --- World space
    Vec3 samplePosition(u32 x, u32 z) const;
    Vec2 toGrid(f32 worldX, f32 worldZ) const; // fractional sample coordinates
    bool contains(f32 worldX, f32 worldZ) const;
    // Height (world y) on the terrain's triangles; clamped to the edge outside.
    f32 sample(f32 worldX, f32 worldZ) const;
    Vec3 normal(f32 worldX, f32 worldZ) const;      // of the triangle under the point
    Vec3 smoothNormal(f32 worldX, f32 worldZ) const; // central differences (for shading, scattering)
    f32 slope(f32 worldX, f32 worldZ) const;        // radians from horizontal
    // Nearest hit of a ray with the terrain's triangles (holes are open).
    // `heights`: the lowest and the highest, if they are known; otherwise all samples are looked at for them.
    bool raycast(Vec3 origin, Vec3 direction, f32 maxDistance, f32& t, Vec3& normal, const Vec2* heights = nullptr) const;
    // Samples covered by a world-space circle (expanded by one sample).
    Rect rectAround(Vec2 center, f32 radius) const;

    // --- Holes (per cell; cells are columns-1 by rows-1)
    void setHole(u32 cellX, u32 cellZ, bool hole);
    bool hole(u32 cellX, u32 cellZ) const { return !m_holes.empty() && m_holes[cellZ * (m_columns - 1) + cellX] != 0; }
    bool hasHoles() const { return m_holeCount > 0; }
    Span<const u8> holes() const { return m_holes.span(); } // empty when there are none

    // --- Changes since the last clearDirty()
    void markDirty(Rect rect);
    Rect dirty() const { return m_dirty; }
    void clearDirty() { m_dirty = Rect{}; }

    // --- Chunks: chunkSize cells per side; neighboring chunks share their edge samples
    u32 chunksX(u32 chunkSize) const { return (m_columns - 2) / chunkSize + 1; }
    u32 chunksZ(u32 chunkSize) const { return (m_rows - 2) / chunkSize + 1; }
    Rect chunkRect(u32 chunkX, u32 chunkZ, u32 chunkSize) const; // samples, edges included
    Aabb chunkBounds(u32 chunkX, u32 chunkZ, u32 chunkSize) const;

    // Bilinear resampling to another resolution (same extent).
    Heightfield resampled(u32 columns, u32 rows) const;

private:
    u32 m_columns = 0;
    u32 m_rows = 0;
    f32 m_spacing = 1.0f;
    Vec3 m_origin{};
    Array<f32> m_heights;
    Array<u8> m_holes;
    u32 m_holeCount = 0;
    Rect m_dirty{};
};

} // namespace nt::terrain
