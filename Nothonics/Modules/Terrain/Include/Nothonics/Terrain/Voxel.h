#pragma once

// Voxel terrain for caves, overhangs and arches: a density volume (positive = solid, the surface at
// zero) edited with spheres and boxes, seeded from a heightfield and carved with 3D noise caves,
// meshed with surface nets (smooth, watertight, one vertex per surface cell) by chunk.

#include <Nothonics/Core/Array.h>
#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::terrain {

class VoxelVolume {
public:
    VoxelVolume() = default;
    VoxelVolume(u32 sizeX, u32 sizeY, u32 sizeZ, f32 voxelSize = 1.0f, Vec3 origin = {});
    void resize(u32 sizeX, u32 sizeY, u32 sizeZ, f32 voxelSize = 1.0f, Vec3 origin = {});

    u32 sizeX() const { return m_size[0]; }
    u32 sizeY() const { return m_size[1]; }
    u32 sizeZ() const { return m_size[2]; }
    f32 voxelSize() const { return m_voxel; }
    Vec3 origin() const { return m_origin; }
    f32 density(u32 x, u32 y, u32 z) const { return m_density[index(x, y, z)]; }
    void setDensity(u32 x, u32 y, u32 z, f32 d) { m_density[index(x, y, z)] = d; }
    // Trilinear density at a world position (outside the volume: empty).
    f32 sample(Vec3 world) const;
    bool solid(Vec3 world) const { return sample(world) > 0.0f; }

    // Solid below the heightfield's surface (density = height above the voxel, clamped).
    void fromHeightfield(const Heightfield& field);
    // Smooth edits (density from signed distance, blended with min/max).
    void addSphere(Vec3 center, f32 radius);
    void subtractSphere(Vec3 center, f32 radius);
    void addBox(Vec3 min, Vec3 max);
    void subtractBox(Vec3 min, Vec3 max);
    // Tunnels where |3D noise| is small, kept `cover` meters below the surface.
    void carveCaves(u64 seed, f32 frequency, f32 threshold, f32 cover = 4.0f);

    // Surface-nets mesh of voxels [min, max) (whole volume when max is zero), in world space.
    geometry::Mesh extract(u32 minX = 0, u32 minY = 0, u32 minZ = 0, u32 maxX = 0, u32 maxY = 0, u32 maxZ = 0) const;

private:
    u32 index(u32 x, u32 y, u32 z) const { return (z * m_size[1] + y) * m_size[0] + x; }
    Vec3 position(u32 x, u32 y, u32 z) const { return m_origin + Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * m_voxel; }

    u32 m_size[3] = {};
    f32 m_voxel = 1.0f;
    Vec3 m_origin{};
    Array<f32> m_density;
};

} // namespace nt::terrain
