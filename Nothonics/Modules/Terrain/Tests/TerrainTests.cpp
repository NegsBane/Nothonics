#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/EditableMesh.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Brushes.h>
#include <Nothonics/Terrain/Generation.h>
#include <Nothonics/Terrain/HeightmapIO.h>
#include <Nothonics/Terrain/Materials.h>
#include <Nothonics/Terrain/Paths.h>
#include <Nothonics/Terrain/Scatter.h>
#include <Nothonics/Terrain/Streaming.h>
#include <Nothonics/Terrain/TerrainMesh.h>
#include <Nothonics/Terrain/Voxel.h>
#include <Nothonics/Test/Fuzz.h>
#include <Nothonics/Test/Test.h>

#include "TestPng.h"

using namespace nt;
using namespace nt::terrain;

namespace {

// A tilted plane: h = 0.5 x + 0.25 z (meters, world).
Heightfield plane(u32 n = 33, f32 spacing = 1.0f) {
    Heightfield f(n, n, spacing, Vec3{-10, 2, -10});
    for (u32 z = 0; z < n; ++z) {
        for (u32 x = 0; x < n; ++x) f.data()[z * n + x] = 0.5f * static_cast<f32>(x) * spacing + 0.25f * static_cast<f32>(z) * spacing;
    }
    return f;
}

Heightfield hills(u32 n = 129, u64 seed = 7) {
    Heightfield f(n, n, 1.0f);
    NoiseLayer layer;
    layer.frequency = 1.0f / 48.0f;
    layer.amplitude = 30.0f;
    layer.seed = seed;
    generate(f, Span<const NoiseLayer>(&layer, 1));
    return f;
}

f32 variance(const Heightfield& f, Rect r) {
    f64 sum = 0, sum2 = 0;
    u32 n = 0;
    for (u32 z = r.z0; z < r.z1; ++z) {
        for (u32 x = r.x0; x < r.x1; ++x) {
            sum += f.height(x, z);
            sum2 += static_cast<f64>(f.height(x, z)) * f.height(x, z);
            ++n;
        }
    }
    const f64 mean = sum / n;
    return static_cast<f32>(sum2 / n - mean * mean);
}

f64 totalHeight(const Heightfield& f) {
    f64 s = 0.0;
    for (f32 h : f.heights()) s += h;
    return s;
}

} // namespace

// --- Heightfield, holes, chunking ------------------------------------------------------------------------------

NT_TEST(Heightfield, SamplingNormalsAndRays) {
    Heightfield f = plane();
    NT_EXPECT_EQ(f.columns(), 33u);
    NT_EXPECT_NEAR(f.extent().x, 32.0f, 1e-6f);
    // Exact on a plane anywhere (both triangles of a cell).
    for (f32 x = -9.7f; x < 21.0f; x += 1.37f) {
        for (f32 z = -9.9f; z < 21.0f; z += 1.71f) NT_EXPECT_NEAR(f.sample(x, z), 2.0f + 0.5f * (x + 10.0f) + 0.25f * (z + 10.0f), 1e-4f);
    }
    const Vec3 n = f.normal(3.3f, 4.1f);
    NT_EXPECT_NEAR(dot(n, normalize(Vec3{-0.5f, 1.0f, -0.25f})), 1.0f, 1e-5f);
    NT_EXPECT_NEAR(f.slope(0, 0), atan(sqrt(0.25f + 0.0625f)), 1e-3f);
    NT_EXPECT(f.contains(0, 0) && !f.contains(30, 0));
    // A vertical ray down onto the plane, and a slanted one.
    f32 t;
    Vec3 hit;
    NT_REQUIRE(f.raycast(Vec3{1, 100, 1}, Vec3{0, -1, 0}, 1000.0f, t, hit));
    NT_EXPECT_NEAR(100.0f - t, f.sample(1, 1), 1e-3f);
    NT_EXPECT(hit.y > 0.8f);
    NT_REQUIRE(f.raycast(Vec3{-30, 40, 5}, Vec3{1, -1, 0}, 1000.0f, t, hit));
    const Vec3 p = Vec3{-30, 40, 5} + normalize(Vec3{1, -1, 0}) * t;
    NT_EXPECT_NEAR(p.y, f.sample(p.x, p.z), 1e-3f);
    NT_EXPECT(!f.raycast(Vec3{1, 100, 1}, Vec3{0, 1, 0}, 1000.0f, t, hit));
    // A hole lets the ray through.
    const Vec2 g = f.toGrid(1, 1);
    f.setHole(static_cast<u32>(g.x), static_cast<u32>(g.y), true);
    NT_EXPECT(f.hasHoles());
    NT_EXPECT(!f.raycast(Vec3{1, 100, 1}, Vec3{0, -1, 0}, 1000.0f, t, hit));
    f.setHole(static_cast<u32>(g.x), static_cast<u32>(g.y), false);
    NT_EXPECT(!f.hasHoles());
    // Dirty tracking and chunks.
    f.clearDirty();
    f.setHeight(5, 6, 1.0f);
    NT_EXPECT(f.dirty().x0 == 5 && f.dirty().z1 == 7);
    NT_EXPECT_EQ(f.chunksX(16), 2u);
    const Rect c = f.chunkRect(1, 0, 16);
    NT_EXPECT(c.x0 == 16 && c.x1 == 33 && c.z1 == 17);
    const Aabb b = f.chunkBounds(0, 0, 16);
    NT_EXPECT_NEAR(b.max.x, 6.0f, 1e-6f);
    const Heightfield coarse = f.resampled(17, 17);
    NT_EXPECT_NEAR(coarse.spacing(), 2.0f, 1e-6f);
    NT_EXPECT_NEAR(coarse.sample(10, 10), f.sample(10, 10), 1e-3f);
}

// --- Generation and erosion -------------------------------------------------------------------------------------

NT_TEST(TerrainGeneration, NoiseLayers) {
    const Heightfield a = hills(65, 3), b = hills(65, 3), c = hills(65, 4);
    bool same = true, differs = false;
    for (u32 i = 0; i < a.heights().size(); ++i) {
        same = same && a.heights()[i] == b.heights()[i];
        differs = differs || a.heights()[i] != c.heights()[i];
    }
    NT_EXPECT(same);
    NT_EXPECT(differs);
    const Vec2 r = a.range();
    NT_EXPECT(r.x >= 0.0f && r.y <= 30.0f && r.y - r.x > 5.0f);
    // Ridged mountains added only above 15 m, and an island falloff.
    Heightfield f = hills(65, 3);
    NoiseLayer ridges;
    ridges.type = NoiseType::Ridged;
    ridges.amplitude = 20.0f;
    ridges.frequency = 1.0f / 16.0f;
    ridges.maskMin = 15.0f;
    ridges.maskFade = 0.01f;
    generate(f, Span<const NoiseLayer>(&ridges, 1), false);
    for (u32 i = 0; i < f.heights().size(); ++i) {
        if (a.heights()[i] < 14.9f) NT_EXPECT_NEAR(f.heights()[i], a.heights()[i], 1e-4f);
    }
    NT_EXPECT(f.range().y > a.range().y);
    radialFalloff(f, Vec2{32, 32}, 10.0f, 15.0f, -5.0f);
    NT_EXPECT_NEAR(f.height(0, 0), -5.0f, 1e-4f);
    NT_EXPECT(evaluateLayer(ridges, Vec2{1, 2}) >= 0.0f);
}

NT_TEST(TerrainGeneration, OnePointIsAsTheWholeField) {
    // evaluateLayer keeps the tables of the seeds it was asked for. Asked for more seeds than it keeps, by turns, it still
    // says for each what generate() makes of the same layer
    constexpr u32 kSeeds = 11;
    Heightfield fields[kSeeds];
    NoiseLayer layers[kSeeds];
    for (u32 s = 0; s < kSeeds; ++s) {
        layers[s].seed = 100 + s * 7, layers[s].frequency = 1.0f / 24.0f, layers[s].amplitude = 1.0f, layers[s].octaves = 3, layers[s].warp = s % 2 ? 6.0f : 0.0f;
        layers[s].type = s % 3 == 0 ? NoiseType::Ridged : NoiseType::Simplex;
        fields[s].resize(9, 9, 5.0f, Vec3{40, 0, -20});
        generate(fields[s], Span<const NoiseLayer>(&layers[s], 1));
    }
    for (u32 round = 0; round < 3; ++round) {
        for (u32 s = 0; s < kSeeds; ++s) {
            for (u32 i = 0; i < 9; ++i) NT_EXPECT_NEAR(evaluateLayer(layers[s], Vec2{40.0f + 5.0f * static_cast<f32>(i), -20.0f + 5.0f * static_cast<f32>(8 - i)}), fields[s].height(i, 8 - i), 1e-5f);
        }
    }
    NT_EXPECT(abs(evaluateLayer(layers[1], Vec2{3, 4}) - evaluateLayer(layers[2], Vec2{3, 4})) > 1e-4f);
}

NT_TEST(TerrainGeneration, Erosion) {
    // Thermal: conserves material and relaxes slopes toward the talus angle.
    Heightfield spike(33, 33);
    spike.data()[16 * 33 + 16] = 30.0f;
    const f64 before = totalHeight(spike);
    ThermalErosion thermal;
    thermal.iterations = 400;
    thermal.talusAngle = 0.7f;
    erodeThermal(spike, thermal);
    NT_EXPECT_NEAR(totalHeight(spike), before, 1e-2);
    f32 steepest = 0.0f;
    for (u32 z = 0; z < 33; ++z) {
        for (u32 x = 0; x + 1 < 33; ++x) steepest = max(steepest, abs(spike.height(x + 1, z) - spike.height(x, z)));
    }
    NT_EXPECT(spike.height(16, 16) < 10.0f);
    NT_EXPECT(steepest < tan(0.7f) * 1.5f);
    // Hydraulic: carves the terrain (deepest changes in valleys), deterministic per seed.
    Heightfield a = hills(97, 5), b = hills(97, 5);
    const Heightfield original = a;
    HydraulicErosion settings;
    settings.droplets = 20000;
    const Rect changed = erodeHydraulic(a, settings);
    erodeHydraulic(b, settings);
    NT_EXPECT(!changed.empty());
    f32 maxChange = 0.0f;
    bool same = true;
    for (u32 i = 0; i < a.heights().size(); ++i) {
        maxChange = max(maxChange, abs(a.heights()[i] - original.heights()[i]));
        same = same && a.heights()[i] == b.heights()[i];
    }
    NT_EXPECT(same);
    NT_EXPECT(maxChange > 0.05f && maxChange < 10.0f);
    // However much it rains, no hole becomes deeper than the lowest valley was, also not at the edges where the sand leaves.
    settings.droplets = 60000;
    Heightfield steep = hills(97, 6);
    for (u32 i = 0; i < steep.heights().size(); ++i) steep.data()[i] *= 8.0f;
    const f32 lowest = steep.range().x;
    erodeHydraulic(steep, settings);
    NT_EXPECT(steep.range().x >= lowest - 1e-3f);
}

// --- Brushes ----------------------------------------------------------------------------------------------------

NT_TEST(TerrainBrushes, RaiseSmoothFlattenNoiseStamp) {
    Heightfield f(65, 65);
    Brush brush;
    brush.center = Vec2{32, 32};
    brush.radius = 10.0f;
    brush.strength = 2.0f;
    const Rect r = raise(f, brush);
    NT_EXPECT(!r.empty());
    NT_EXPECT_NEAR(f.height(32, 32), 2.0f, 1e-5f);
    NT_EXPECT_EQ(f.height(32, 50), 0.0f);
    NT_EXPECT(f.height(36, 32) > 0.0f && f.height(36, 32) < 2.0f);
    brush.strength = -1.0f;
    raise(f, brush);
    NT_EXPECT_NEAR(f.height(32, 32), 1.0f, 1e-5f);
    // Smooth lowers the variance of noisy ground.
    Heightfield noisy = hills(65, 9);
    addNoise(noisy, Brush{Vec2{32, 32}, 20.0f, 3.0f, Falloff::Constant}, 0.5f, 1);
    const Rect area{20, 20, 44, 44};
    const f32 roughness = variance(noisy, area);
    for (u32 i = 0; i < 5; ++i) smooth(noisy, Brush{Vec2{32, 32}, 20.0f, 1.0f, Falloff::Constant});
    NT_EXPECT(variance(noisy, area) < roughness * 0.9f);
    // Flatten converges to the target height.
    for (u32 i = 0; i < 30; ++i) flatten(noisy, Brush{Vec2{32, 32}, 6.0f, 0.5f, Falloff::Constant}, 12.0f);
    NT_EXPECT_NEAR(noisy.height(32, 32), 12.0f, 1e-3f);
    // A cone stamp, rotated: the peak lands in the middle.
    Array<f32> cone;
    for (u32 y = 0; y < 9; ++y) {
        for (u32 x = 0; x < 9; ++x) cone.push(max(0.0f, 1.0f - length(Vec2{static_cast<f32>(x) - 4.0f, static_cast<f32>(y) - 4.0f}) / 4.0f));
    }
    Heightfield flat(65, 65);
    stamp(flat, Brush{Vec2{20, 20}, 8.0f, 1.0f, Falloff::Constant}, cone.span(), 9, 9, 10.0f, 0.7f, StampBlend::Max);
    NT_EXPECT_NEAR(flat.height(20, 20), 10.0f, 0.1f);
    NT_EXPECT_NEAR(flat.height(20, 26), 2.5f, 0.6f);
    NT_EXPECT_EQ(flat.height(40, 40), 0.0f);
}

// --- Materials --------------------------------------------------------------------------------------------------

NT_TEST(TerrainMaterials, AutoMaterialAndPainting) {
    // A slope that rises from flat to a cliff, ending high up.
    Heightfield f(65, 33);
    for (u32 z = 0; z < 33; ++z) {
        for (u32 x = 0; x < 65; ++x) f.data()[z * 65 + x] = x < 32 ? 0.0f : static_cast<f32>(x - 32) * 3.0f;
    }
    MaterialLayer layers[3];
    layers[0].name = String("grass");
    layers[1].name = String("rock");
    layers[1].minSlope = 0.6f;
    layers[2].name = String("snow");
    layers[2].minHeight = 60.0f;
    layers[2].maxSlope = 1.6f;
    SplatMap splat;
    computeAutoMaterial(f, Span<const MaterialLayer>(layers, 3), splat);
    NT_EXPECT_EQ(splat.layers(), 3u);
    NT_EXPECT_EQ(splat.dominant(10, 16), 0u); // flat: grass
    NT_EXPECT_EQ(splat.dominant(45, 16), 1u); // cliff: rock
    NT_EXPECT_EQ(splat.dominant(63, 16), 2u); // high: snow wins over rock
    for (u32 i = 0; i < 65 * 33; ++i) {
        u32 sum = 0;
        for (u32 l = 0; l < 3; ++l) sum += splat.data()[i * 3 + l];
        NT_EXPECT_EQ(sum, 255u);
    }
    // Painting a layer.
    paintLayer(splat, f, Brush{Vec2{10, 16}, 4.0f, 1.0f, Falloff::Constant}, 2);
    NT_EXPECT_EQ(splat.dominant(10, 16), 2u);
    NT_EXPECT_NEAR(splat.weight(10, 16, 2), 1.0f, 1e-6f);
    Array<u8> rgba;
    splat.packRgba(rgba);
    NT_EXPECT_EQ(rgba.size(), 65u * 33u * 4u);
    NT_EXPECT_EQ(rgba[(16 * 65 + 10) * 4 + 2], 255u);
    NT_EXPECT_EQ(rgba[(16 * 65 + 10) * 4 + 3], 0u);
}

// --- Level of detail --------------------------------------------------------------------------------------------

NT_TEST(TerrainLod, ChunkMeshesErrorsAndSelection) {
    const Heightfield flat = plane(65);
    NT_EXPECT_NEAR(chunkLevelError(flat, 0, 0, 32, 3), 0.0f, 1e-4f); // planes simplify exactly
    const Heightfield f = hills(129, 2);
    Array<f32> errors;
    for (u32 level = 0; level < 5; ++level) errors.push(chunkLevelError(f, 1, 1, 32, level));
    NT_EXPECT_EQ(errors[0], 0.0f);
    for (u32 l = 1; l < errors.size(); ++l) NT_EXPECT(errors[l] >= errors[l - 1]);
    NT_EXPECT(errors[4] > 0.01f);
    // Far chunks pick coarser levels.
    const u32 nearLevel = selectLevel(errors.span(), 10.0f, 1.0f, 1080.0f, 1.0f);
    const u32 farLevel = selectLevel(errors.span(), 2000.0f, 1.0f, 1080.0f, 1.0f);
    NT_EXPECT(farLevel > nearLevel);
    // Meshes: (32 / step + 1)^2 grid vertices plus skirts.
    ChunkMeshSettings settings;
    settings.chunkSize = 32;
    settings.skirtDepth = 0.0f;
    for (u32 level = 0; level < 4; ++level) {
        settings.level = level;
        const geometry::Mesh m = buildChunkMesh(f, 1, 1, settings);
        const u32 n = 32 / (1u << level) + 1;
        NT_EXPECT_EQ(m.vertexCount(), n * n);
        NT_EXPECT_EQ(m.triangleCount(), (n - 1) * (n - 1) * 2);
        NT_EXPECT(m.validate());
        for (u32 t = 0; t + 2 < m.indices.size(); t += 3) {
            const Vec3 a = m.positions[m.indices[t]];
            NT_EXPECT(cross(m.positions[m.indices[t + 1]] - a, m.positions[m.indices[t + 2]] - a).y > 0.0f);
        }
    }
    settings.level = 1;
    settings.skirtDepth = 3.0f;
    const geometry::Mesh skirted = buildChunkMesh(f, 0, 0, settings);
    NT_EXPECT_EQ(skirted.triangleCount(), 16u * 16u * 2u + 4u * 16u * 2u);
    f32 lowestEdge = 1e30f;
    for (u32 i = 0; i <= 32; ++i) lowestEdge = min(lowestEdge, min(min(f.height(i, 0), f.height(i, 32)), min(f.height(0, i), f.height(32, i))));
    NT_EXPECT(skirted.bounds().min.y <= lowestEdge - 2.9f);
    // Holes leave cells out; the whole-terrain mesh matches the heightfield.
    Heightfield holed = f;
    holed.setHole(40, 40, true);
    const geometry::Mesh whole = buildTerrainMesh(holed);
    NT_EXPECT_EQ(whole.triangleCount(), 128u * 128u * 2u - 2u);
    NT_EXPECT_NEAR(whole.positions[200].y, f.samplePosition(200 % 129, 200 / 129).y, 1e-5f);
}

// --- Streaming --------------------------------------------------------------------------------------------------

namespace {
struct GeneratedTiles : TileSource {
    u32 loads = 0;
    bool load(TileCoord c, Array<u8>& data) override {
        if (c.x < -4 || c.x > 4 || c.z < -4 || c.z > 4) return false; // the world ends
        ++loads;
        Heightfield tile(33, 33, 4.0f, Vec3{static_cast<f32>(c.x) * 128.0f, 0, static_cast<f32>(c.z) * 128.0f});
        NoiseLayer layer;
        layer.frequency = 1.0f / 200.0f;
        layer.amplitude = 40.0f;
        generate(tile, Span<const NoiseLayer>(&layer, 1));
        encodeTile(tile, data);
        return true;
    }
};
} // namespace

NT_TEST(TerrainStreaming, TilesAroundTheViewer) {
    // Encoding round trip (16-bit quantization).
    Heightfield h = hills(33, 3);
    h.setHole(3, 4, true);
    Array<u8> blob;
    encodeTile(h, blob);
    Heightfield back;
    NT_REQUIRE(decodeTile(blob.span(), back));
    NT_EXPECT_EQ(back.columns(), 33u);
    const f32 range = h.range().y - h.range().x;
    for (u32 i = 0; i < h.heights().size(); ++i) NT_EXPECT_NEAR(back.heights()[i], h.heights()[i], range / 65535.0f + 1e-5f);
    NT_EXPECT(back.hole(3, 4) && !back.hole(4, 3));
    NT_EXPECT(!decodeTile(Span<const u8>(blob.data(), 10), back));

    GeneratedTiles source;
    StreamingSettings settings;
    settings.tileSize = 128.0f;
    settings.loadRadius = 200.0f;
    settings.unloadRadius = 300.0f;
    settings.maxTiles = 20;
    settings.loadsPerUpdate = 3;
    TileStreamer streamer(source, settings);
    streamer.update(Vec3{64, 0, 64});
    NT_EXPECT_EQ(streamer.loaded().size(), 3u);
    NT_EXPECT(streamer.loaded()[0] == (TileCoord{0, 0})); // nearest first
    for (u32 i = 0; i < 10; ++i) streamer.update(Vec3{64, 0, 64});
    NT_EXPECT_EQ(streamer.pendingCount(), 0u);
    const u32 loadedHere = streamer.loadedCount();
    NT_EXPECT(loadedHere >= 9 && loadedHere <= 20);
    f32 height;
    NT_EXPECT(streamer.height(100, 30, height));
    NT_EXPECT(height >= 0.0f && height <= 40.0f);
    // Travel east: far tiles go, new ones come; never over budget.
    for (u32 step = 0; step < 40; ++step) {
        streamer.update(Vec3{64.0f + static_cast<f32>(step) * 20.0f, 0, 64});
        NT_EXPECT(streamer.loadedCount() <= settings.maxTiles);
    }
    NT_EXPECT(streamer.tile(TileCoord{0, 0}) == nullptr);
    NT_EXPECT(streamer.tile(TileCoord{6, 0}) == nullptr); // beyond the world's edge: missing, not retried
    const u32 loadsBefore = source.loads;
    streamer.update(Vec3{864, 0, 64});
    NT_EXPECT_EQ(source.loads, loadsBefore);
}

// --- Voxel terrain ----------------------------------------------------------------------------------------------

NT_TEST(TerrainVoxels, CavesAndOverhangs) {
    Heightfield ground(33, 33, 1.0f);
    ground.fill(8.0f);
    VoxelVolume volume(33, 24, 33, 1.0f);
    volume.fromHeightfield(ground);
    NT_EXPECT(volume.solid(Vec3{16, 7.5f, 16}) && !volume.solid(Vec3{16, 8.5f, 16}));
    geometry::Mesh flat = volume.extract();
    NT_EXPECT(flat.triangleCount() > 0);
    // The surface is closed (the volume's bounds close the solid) and its top is at 8 m.
    geometry::EditableMesh closed = geometry::EditableMesh::fromMesh(flat);
    NT_EXPECT(closed.isClosed());
    // Closing at the volume's bounds extends the solid by up to a voxel on each side.
    NT_EXPECT(flat.volume() > 32.0f * 32.0f * 8.0f && flat.volume() < 34.0f * 34.0f * 9.0f);
    NT_EXPECT_NEAR(flat.bounds().max.y, 8.0f, 1e-3f);
    // A cave inside: volume drops by about the sphere's, the surface stays closed.
    volume.subtractSphere(Vec3{16, 4, 16}, 3.0f);
    geometry::Mesh cave = volume.extract();
    NT_EXPECT(geometry::EditableMesh::fromMesh(cave).isClosed());
    NT_EXPECT(cave.volume() < flat.volume() - 0.8f * 4.0f / 3.0f * kPi * 27.0f);
    NT_EXPECT(!volume.solid(Vec3{16, 4, 16}));
    // An overhang: solid above air.
    volume.addBox(Vec3{2, 8, 2}, Vec3{10, 14, 6});
    volume.subtractBox(Vec3{2, 6, 2}, Vec3{6, 11, 6});
    NT_EXPECT(volume.solid(Vec3{4, 12.5f, 4}) && !volume.solid(Vec3{4, 9.5f, 4}));
    // Noise caves keep a roof: solid near the surface stays solid.
    VoxelVolume caves(33, 24, 33, 1.0f);
    caves.fromHeightfield(ground);
    caves.carveCaves(5, 0.15f, 0.25f, 3.0f);
    NT_EXPECT(caves.solid(Vec3{16, 7.0f, 16}));
    u32 carved = 0;
    for (u32 y = 0; y < 4; ++y) carved += caves.density(16, y, 16) <= 0.0f ? 1 : 0;
    const geometry::Mesh chunk = caves.extract(0, 0, 0, 17, 24, 17);
    NT_EXPECT(chunk.triangleCount() > 0);
    (void)carved;
}

// --- Scattering -------------------------------------------------------------------------------------------------

NT_TEST(TerrainScatter, RulesAndSpacing) {
    Heightfield f(65, 65);
    for (u32 z = 0; z < 65; ++z) {
        for (u32 x = 0; x < 65; ++x) f.data()[z * 65 + x] = x < 32 ? 0.0f : static_cast<f32>(x - 32) * 2.0f; // flat, then steep
    }
    SplatMap splat(65, 65, 2);
    paintLayer(splat, f, Brush{Vec2{16, 48}, 12.0f, 1.0f, Falloff::Constant}, 1);
    ScatterRule rules[2];
    rules[0].density = 0.5f;
    rules[0].minSpacing = 2.0f;
    rules[0].maxSlope = 0.3f;
    rules[1].density = 0.5f;
    rules[1].minSpacing = 1.0f;
    rules[1].layer = 1;
    rules[1].alignToNormal = true;
    Array<ScatterInstance> instances;
    scatter(f, &splat, Span<const ScatterRule>(rules, 2), instances);
    u32 counts[2] = {};
    for (const ScatterInstance& a : instances) {
        ++counts[a.rule];
        NT_EXPECT(f.slope(a.position.x, a.position.z) <= rules[a.rule].maxSlope + 1e-4f);
        NT_EXPECT_NEAR(a.position.y, f.sample(a.position.x, a.position.z), 1e-4f);
        if (a.rule == 1) NT_EXPECT(splat.sample(f.toGrid(a.position.x, a.position.z), 1) >= 0.5f);
        if (a.rule == 0) NT_EXPECT(a.position.x < 33.0f); // the steep half is too steep
    }
    for (u32 i = 0; i < instances.size(); ++i) {
        for (u32 j = i + 1; j < instances.size(); ++j) {
            if (instances[i].rule != instances[j].rule) continue;
            const Vec3 d = instances[i].position - instances[j].position;
            NT_EXPECT(d.x * d.x + d.z * d.z >= rules[instances[i].rule].minSpacing * rules[instances[i].rule].minSpacing - 1e-4f);
        }
    }
    NT_EXPECT(counts[0] > 100);
    NT_EXPECT(counts[1] > 50);
}

// --- Roads, rivers, lakes ---------------------------------------------------------------------------------------

NT_TEST(TerrainPaths, RoadsRiversAndLakes) {
    Heightfield f = hills(129, 4);
    Spline road;
    road.points.pushAll(Vec3{10, 0, 20}, Vec3{50, 0, 40}, Vec3{90, 0, 60}, Vec3{118, 0, 100});
    NT_EXPECT_EQ(road.segments(), 3u);
    NT_EXPECT(distance(road.evaluate(1.0f), road.points[1]) < 1e-3f); // passes through its points
    NT_EXPECT(road.length() > 120.0f);
    Array<Vec3> samples;
    road.sample(2.0f, samples);
    for (u32 i = 1; i + 1 < samples.size(); ++i) NT_EXPECT_NEAR(distance(samples[i], samples[i - 1]), 2.0f, 0.05f);
    RoadSettings settings;
    settings.width = 6.0f;
    const Rect carved = carveRoad(f, road, settings);
    NT_EXPECT(!carved.empty());
    // Level across the road: left and right edges match the center.
    road.sample(5.0f, samples);
    Array<Vec3> tangents;
    road.sample(5.0f, samples, &tangents);
    for (u32 i = 2; i + 2 < samples.size(); ++i) {
        const Vec3 side = normalize(cross(Vec3{0, 1, 0}, tangents[i])) * 2.0f;
        const f32 c = f.sample(samples[i].x, samples[i].z);
        NT_EXPECT_NEAR(f.sample(samples[i].x + side.x, samples[i].z + side.z), c, 0.35f);
        NT_EXPECT_NEAR(f.sample(samples[i].x - side.x, samples[i].z - side.z), c, 0.35f);
    }
    const geometry::Mesh roadSurface = roadMesh(f, road, 6.0f);
    NT_EXPECT(roadSurface.validate());
    for (u32 t = 0; t + 2 < roadSurface.indices.size(); t += 3) {
        const Vec3 a = roadSurface.positions[roadSurface.indices[t]];
        NT_EXPECT(cross(roadSurface.positions[roadSurface.indices[t + 1]] - a, roadSurface.positions[roadSurface.indices[t + 2]] - a).y > 0.0f);
    }
    SplatMap splat(129, 129, 2);
    paintPath(splat, f, road, 6.0f, 1);
    NT_EXPECT_EQ(splat.dominant(static_cast<u32>(samples[5].x + 0.5f), static_cast<u32>(samples[5].z + 0.5f)), 1u);

    // A river: the water surface never rises downstream, the bed lies below it.
    Spline river;
    river.points.pushAll(Vec3{5, 0, 120}, Vec3{60, 0, 100}, Vec3{120, 0, 110});
    RiverSettings rs;
    carveRiver(f, river, rs);
    const geometry::Mesh water = riverMesh(f, river, rs);
    NT_EXPECT(water.validate());
    river.sample(rs.step, samples);
    f32 previous = 1e30f;
    for (u32 i = 0; i < water.vertexCount(); i += 2) {
        NT_EXPECT(water.positions[i].y <= previous + 1e-4f);
        previous = water.positions[i].y;
        NT_EXPECT(f.sample(water.positions[i].x * 0.5f + water.positions[i + 1].x * 0.5f, water.positions[i].z * 0.5f + water.positions[i + 1].z * 0.5f) <
                  water.positions[i].y);
    }

    // A bowl holds one lake at its rim height.
    Heightfield bowl(65, 65);
    for (u32 z = 0; z < 65; ++z) {
        for (u32 x = 0; x < 65; ++x) {
            const f32 d = length(Vec2{static_cast<f32>(x) - 32.0f, static_cast<f32>(z) - 32.0f});
            bowl.data()[z * 65 + x] = d < 20.0f ? d * 0.25f : 5.0f - (d - 20.0f) * 0.05f; // a basin with a 5 m rim, the plain falling away
        }
    }
    Array<Lake> lakes;
    findLakes(bowl, 0.5f, 10, lakes);
    NT_REQUIRE(lakes.size() == 1u);
    NT_EXPECT_NEAR(lakes[0].level, 5.0f, 0.15f); // the spill point on the sampled rim
    NT_EXPECT_NEAR(lakes[0].maxDepth, lakes[0].level, 1e-4f);
    NT_EXPECT(lakes[0].area > kPi * 18.0f * 18.0f && lakes[0].area < kPi * 21.0f * 21.0f);
}

// --- Heightmap import / export ----------------------------------------------------------------------------------

NT_TEST(TerrainHeightmaps, ImportExport) {
    const Heightfield f = hills(65, 6);
    const HeightmapFormat formats[4] = {HeightmapFormat::Raw16, HeightmapFormat::Raw32, HeightmapFormat::Pgm, HeightmapFormat::Png};
    const HeightmapRange range{0.0f, 40.0f};
    for (HeightmapFormat format : formats) {
        Array<u8> bytes;
        NT_REQUIRE(exportHeightmap(f, format, range, bytes));
        Heightfield back;
        String error;
        const bool ok = importHeightmap(bytes.span(), format, range, 1.0f, back, &error);
        if (!ok) NT_LOG_ERROR("TerrainTests", "import: %s", error.cStr());
        NT_REQUIRE(ok);
        NT_EXPECT_EQ(back.columns(), 65u);
        NT_EXPECT_EQ(back.rows(), 65u);
        const f32 tolerance = format == HeightmapFormat::Raw32 ? 1e-6f : 40.0f / 65535.0f + 1e-5f;
        for (u32 i = 0; i < f.heights().size(); ++i) NT_EXPECT_NEAR(back.heights()[i], f.heights()[i], tolerance);
    }
    // A real compressed PNG (dynamic Huffman, every filter).
    Heightfield png;
    String error;
    NT_REQUIRE(importHeightmap(Span<const u8>(kTestPng, sizeof(kTestPng)), HeightmapFormat::Png, HeightmapRange{0.0f, 65535.0f}, 1.0f, png, &error));
    NT_EXPECT_EQ(png.columns(), 24u);
    NT_EXPECT_EQ(png.rows(), 20u);
    bool exact = true;
    for (u32 y = 0; y < 20; ++y) {
        for (u32 x = 0; x < 24; ++x) exact = exact && abs(png.height(x, y) - static_cast<f32>((x * 2731 + y * 1500 + ((x * y) % 7) * 300) & 0xFFFF)) < 0.01f;
    }
    NT_EXPECT(exact);
    NT_EXPECT(!importHeightmap(Span<const u8>(kTestPng, 40), HeightmapFormat::Png, range, 1.0f, png, &error));
    static const char pgm[] = "P5\n# comment\n2 2\n255\n\x00\x40\x80\xff";
    NT_REQUIRE(importHeightmap(Span<const u8>(reinterpret_cast<const u8*>(pgm), sizeof(pgm) - 1), HeightmapFormat::Pgm, range, 1.0f, png, &error));
    NT_EXPECT_NEAR(png.height(1, 1), 40.0f, 1e-4f);
    NT_EXPECT_NEAR(png.height(1, 0), 40.0f * 64.0f / 255.0f, 1e-4f);
}

NT_TEST(TerrainFormats, DamagedFiles) {
    Heightfield field;
    field.resize(17, 17);
    for (u32 i = 0; i < 17 * 17; ++i) field.setHeight(i % 17, i / 17, static_cast<f32>(i * 7 % 10));
    const HeightmapFormat formats[] = {HeightmapFormat::Png, HeightmapFormat::Pgm};
    for (HeightmapFormat format : formats) {
        Array<u8> bytes;
        exportHeightmap(field, format, {}, bytes);
        test::fuzz(bytes.span(), [&](Span<const u8> damaged) {
            Heightfield loaded;
            importHeightmap(damaged, format, {0, 1}, 1, loaded);
        });
    }
    Array<u8> tile;
    encodeTile(field, tile);
    test::fuzz(tile.span(), [](Span<const u8> damaged) {
        Heightfield loaded;
        decodeTile(damaged, loaded);
    });
}
