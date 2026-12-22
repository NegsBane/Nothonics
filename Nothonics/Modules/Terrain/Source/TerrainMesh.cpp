#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/TerrainMesh.h>

namespace nt::terrain {

namespace {

// Height (relative to the origin) of the surface a level draws, at sample (x, z): the coarse
// grid's triangles interpolated at the fine sample.
f32 levelHeight(const Heightfield& f, u32 x, u32 z, u32 step, Rect r) {
    const u32 bx = r.x0 + (x - r.x0) / step * step, bz = r.z0 + (z - r.z0) / step * step;
    const u32 ex = min(bx + step, r.x1 - 1), ez = min(bz + step, r.z1 - 1);
    const f32 sx = ex > bx ? static_cast<f32>(ex - bx) : 1.0f, sz = ez > bz ? static_cast<f32>(ez - bz) : 1.0f;
    const f32 fx = static_cast<f32>(x - bx) / sx, fz = static_cast<f32>(z - bz) / sz;
    const f32 h00 = f.height(bx, bz), h10 = f.height(ex, bz), h01 = f.height(bx, ez), h11 = f.height(ex, ez);
    return fx >= fz ? h00 + fx * (h10 - h00) + fz * (h11 - h10) : h00 + fz * (h01 - h00) + fx * (h11 - h01);
}

bool cellHole(const Heightfield& f, u32 x0, u32 z0, u32 x1, u32 z1) {
    if (!f.hasHoles()) return false;
    for (u32 z = z0; z < z1; ++z) {
        for (u32 x = x0; x < x1; ++x) {
            if (f.hole(x, z)) return true;
        }
    }
    return false;
}

geometry::Mesh buildGrid(const Heightfield& field, Rect r, u32 step, f32 skirtDepth, f32 uvScale) {
    geometry::Mesh mesh;
    // Grid coordinates at this step (the last row/column always lands on the edge).
    Array<u32> xs, zs;
    for (u32 x = r.x0; x < r.x1 - 1; x += step) xs.push(x);
    xs.push(r.x1 - 1);
    for (u32 z = r.z0; z < r.z1 - 1; z += step) zs.push(z);
    zs.push(r.z1 - 1);
    const u32 nx = xs.size(), nz = zs.size();
    for (u32 j = 0; j < nz; ++j) {
        for (u32 i = 0; i < nx; ++i) {
            const Vec3 p = field.samplePosition(xs[i], zs[j]);
            mesh.positions.push(p);
            mesh.normals.push(field.smoothNormal(p.x, p.z));
            mesh.uvs.push(Vec2{p.x, p.z} * uvScale);
        }
    }
    auto at = [&](u32 i, u32 j) { return j * nx + i; };
    for (u32 j = 0; j + 1 < nz; ++j) {
        for (u32 i = 0; i + 1 < nx; ++i) {
            if (cellHole(field, xs[i], zs[j], xs[i + 1], zs[j + 1])) continue;
            // The same diagonal as the heightfield: (x, z) to (x+1, z+1).
            const u32 a = at(i, j), b = at(i + 1, j), c = at(i + 1, j + 1), d = at(i, j + 1);
            mesh.indices.pushAll(a, c, b, a, d, c);
        }
    }
    if (skirtDepth > 0.0f) {
        // Walls hanging down from the four edges, facing outward.
        auto skirt = [&](u32 from, u32 to, bool reverse) {
            const Vec3 p0 = mesh.positions[from], p1 = mesh.positions[to];
            const u32 base = mesh.positions.size();
            const Vec3 n0 = mesh.normals[from], n1 = mesh.normals[to];
            mesh.positions.pushAll(p0, p1, p0 - Vec3{0, skirtDepth, 0}, p1 - Vec3{0, skirtDepth, 0});
            mesh.normals.pushAll(n0, n1, n0, n1);
            mesh.uvs.pushAll(mesh.uvs[from], mesh.uvs[to], mesh.uvs[from], mesh.uvs[to]);
            if (reverse) mesh.indices.pushAll(base, base + 2, base + 1, base + 1, base + 2, base + 3);
            else mesh.indices.pushAll(base, base + 1, base + 2, base + 1, base + 3, base + 2);
        };
        for (u32 i = 0; i + 1 < nx; ++i) {
            skirt(at(i, 0), at(i + 1, 0), false);
            skirt(at(i, nz - 1), at(i + 1, nz - 1), true);
        }
        for (u32 j = 0; j + 1 < nz; ++j) {
            skirt(at(0, j), at(0, j + 1), true);
            skirt(at(nx - 1, j), at(nx - 1, j + 1), false);
        }
    }
    geometry::generateTangents(mesh);
    return mesh;
}

} // namespace

geometry::Mesh buildChunkMesh(const Heightfield& field, u32 chunkX, u32 chunkZ, const ChunkMeshSettings& settings) {
    const Rect r = field.chunkRect(chunkX, chunkZ, settings.chunkSize);
    return buildGrid(field, r, 1u << min(settings.level, 15u), settings.skirtDepth, settings.uvScale);
}

geometry::Mesh buildTerrainMesh(const Heightfield& field, u32 step, f32 uvScale) {
    return buildGrid(field, Rect{0, 0, field.columns(), field.rows()}, max(step, 1u), 0.0f, uvScale);
}

f32 chunkLevelError(const Heightfield& field, u32 chunkX, u32 chunkZ, u32 chunkSize, u32 level) {
    if (level == 0) return 0.0f;
    const Rect r = field.chunkRect(chunkX, chunkZ, chunkSize);
    const u32 step = 1u << min(level, 15u);
    f32 error = 0.0f;
    for (u32 z = r.z0; z < r.z1; ++z) {
        for (u32 x = r.x0; x < r.x1; ++x) error = max(error, abs(field.height(x, z) - levelHeight(field, x, z, step, r)));
    }
    return error;
}

u32 selectLevel(Span<const f32> errors, f32 distance, f32 fovY, f32 screenHeight, f32 maxPixelError) {
    // Projected size of one meter at this distance, in pixels.
    const f32 pixelsPerMeter = screenHeight / (2.0f * max(distance, 1e-3f) * tan(fovY * 0.5f));
    u32 level = 0;
    for (u32 l = 0; l < errors.size(); ++l) {
        if (errors[l] * pixelsPerMeter <= maxPixelError) level = l;
        else break;
    }
    return level;
}

} // namespace nt::terrain
