#pragma once

// Terrain level of detail as meshes, for exports, physics, baking and renderers other than the
// GPU CDLOD path (render::TerrainRenderer): chunk meshes at a level (every 2^level-th sample) with
// skirts hiding cracks against neighbors at other levels, the error each level introduces, and
// screen-space-error level selection.

#include <Nothonics/Geometry/Mesh.h>
#include <Nothonics/Terrain/Heightfield.h>

namespace nt::terrain {

struct ChunkMeshSettings {
    u32 chunkSize = 64;     // cells per side (a power of two)
    u32 level = 0;          // detail level: sample step 2^level
    f32 skirtDepth = 2.0f;  // meters the skirt hangs below the edge (0: none)
    f32 uvScale = 1.0f / 8.0f; // texture repeats per meter (uv = world xz * uvScale)
};

// A chunk as a render mesh: positions, smooth normals, UVs, tangents; holes are left open.
geometry::Mesh buildChunkMesh(const Heightfield& field, u32 chunkX, u32 chunkZ, const ChunkMeshSettings& settings);
// The whole terrain at a sample step (1: every sample), without skirts.
geometry::Mesh buildTerrainMesh(const Heightfield& field, u32 step = 1, f32 uvScale = 1.0f / 8.0f);

// The largest vertical distance between the chunk's samples and its surface at `level`.
f32 chunkLevelError(const Heightfield& field, u32 chunkX, u32 chunkZ, u32 chunkSize, u32 level);
// The coarsest level whose error, seen from `distance` with a vertical field of view `fovY` on a
// target `screenHeight` pixels tall, stays under `maxPixelError` (errors: per level, finest first).
u32 selectLevel(Span<const f32> errors, f32 distance, f32 fovY, f32 screenHeight, f32 maxPixelError);

} // namespace nt::terrain
