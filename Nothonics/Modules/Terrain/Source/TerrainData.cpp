#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Paths.h>
#include <Nothonics/Terrain/TerrainData.h>

#include "Parallel.h"

namespace nt::terrain {
namespace {

Spline splineOf(const TerrainData& land, const TerrainPath& path) {
    Spline spline;
    spline.closed = path.closed;
    for (const Vec3& p : path.points) spline.points.push(land.field.origin() + p);
    return spline;
}

f32 stepOf(const TerrainData& land) { return max(land.field.spacing() * 0.5f, 0.25f); }

RiverSettings riverOf(const TerrainData& land, const TerrainPath& path) { return {path.width, path.depth, path.side, stepOf(land)}; }

} // namespace

void tilesOf(const Heightfield& field, Span<const Rect> parts, Array<Rect>& tiles) {
    constexpr u32 kTile = 32;
    const u32 across = (field.columns() + kTile - 1) / kTile, down = (field.rows() + kTile - 1) / kTile;
    Array<u8> there;
    there.resize(across * down);
    for (u8& t : there) t = 0;
    tiles.clear();
    for (const Rect& part : parts) {
        if (part.empty()) continue;
        for (u32 z = part.z0 / kTile; z <= min((part.z1 - 1) / kTile, down - 1); ++z) {
            for (u32 x = part.x0 / kTile; x <= min((part.x1 - 1) / kTile, across - 1); ++x) {
                if (there[z * across + x]) continue;
                there[z * across + x] = 1;
                tiles.push({x * kTile, z * kTile, min((x + 1) * kTile, field.columns()), min((z + 1) * kTile, field.rows())});
            }
        }
    }
}

void pathTiles(const TerrainData& land, Array<Rect>& tiles) {
    const f32 step = land.field.spacing() * 8.0f;
    Array<Rect> parts;
    Array<Vec3> line;
    for (const TerrainPath& path : land.paths) {
        if (path.points.size() < 2 || !(path.width > 0.0f)) continue;
        splineOf(land, path).sample(step, line);
        // Between two places it may be a little beside the straight line.
        const f32 reach = max(path.width * 0.5f + path.side, path.width * 0.75f) + step * 0.25f;
        for (u32 i = 1; i < line.size(); ++i) {
            Rect& part = parts.emplace(land.field.rectAround({line[i - 1].x, line[i - 1].z}, reach));
            part.merge(land.field.rectAround({line[i].x, line[i].z}, reach));
        }
    }
    tilesOf(land.field, parts.span(), tiles);
}

Rect layPaths(TerrainData& land, Span<const Rect> only) {
    Rect changed{};
    for (const TerrainPath& path : land.paths) {
        if (path.points.size() < 2 || !(path.width > 0.0f)) continue;
        const Spline spline = splineOf(land, path);
        if (path.kind == TerrainPath::Kind::River) {
            changed.merge(carveRiver(land.field, spline, riverOf(land, path)));
        } else {
            RoadSettings road;
            road.width = path.width;
            road.shoulder = path.side;
            road.followTerrain = !path.level;
            road.smoothing = path.smoothing;
            road.step = stepOf(land);
            changed.merge(carveRoad(land.field, spline, road));
        }
    }
    if (!land.painted) {
        if (land.layers.empty()) land.splat = {};
        else if (only.empty()) computeAutoMaterial(land.field, land.layers.span(), land.splat);
        else {
            Array<Rect> parts, tiles;
            pathTiles(land, parts);
            for (const Rect& part : only) parts.push(part);
            for (Rect& p : parts) { // slopes reach to the next samples
                if (!p.empty()) p = {p.x0 > 1 ? p.x0 - 2 : 0, p.z0 > 1 ? p.z0 - 2 : 0, min(p.x1 + 2, land.field.columns()), min(p.z1 + 2, land.field.rows())};
            }
            tilesOf(land.field, parts.span(), tiles);
            const auto make = [&](u32 begin, u32 end) {
                for (u32 i = begin; i < end; ++i) computeAutoMaterial(land.field, land.layers.span(), land.splat, tiles[i]);
            };
            if (tiles.size() > 4 && jobs::isInitialized()) jobs::parallelFor(tiles.size(), 4, make, jobs::Priority::Normal, "Terrain layers");
            else make(0, tiles.size());
        }
    }
    for (const TerrainPath& path : land.paths) {
        if (path.points.size() < 2 || path.layer < 0 || land.splat.data().empty()) continue;
        // (The brush is full only in its middle.)
        changed.merge(paintPath(land.splat, land.field, splineOf(land, path), path.width * 1.5f, static_cast<u32>(path.layer), stepOf(land)));
    }
    if (only.empty()) markPaths(land);
    return changed;
}

void markPaths(TerrainData& land) {
    land.bare.clear();
    const u32 columns = land.field.columns(), rows = land.field.rows();
    const f32 spacing = land.field.spacing();
    Array<Vec3> line;
    for (const TerrainPath& path : land.paths) {
        if (path.points.size() < 2) continue;
        if (land.bare.empty()) {
            land.bare.resize(columns * rows);
            for (u8& b : land.bare) b = 0;
        }
        Spline spline;
        spline.closed = path.closed;
        for (const Vec3& p : path.points) spline.points.push(p);
        spline.sample(stepOf(land), line);
        const f32 reach = path.width * 0.5f + spacing * 0.5f;
        for (const Vec3& p : line) {
            const i32 x0 = max(static_cast<i32>(ceil((p.x - reach) / spacing)), 0), x1 = min(static_cast<i32>(floor((p.x + reach) / spacing)), static_cast<i32>(columns) - 1);
            const i32 z0 = max(static_cast<i32>(ceil((p.z - reach) / spacing)), 0), z1 = min(static_cast<i32>(floor((p.z + reach) / spacing)), static_cast<i32>(rows) - 1);
            for (i32 z = z0; z <= z1; ++z) {
                for (i32 x = x0; x <= x1; ++x) {
                    const Vec2 d{static_cast<f32>(x) * spacing - p.x, static_cast<f32>(z) * spacing - p.z};
                    if (lengthSquared(d) <= reach * reach) land.bare[static_cast<u32>(z) * columns + static_cast<u32>(x)] = 1;
                }
            }
        }
    }
}

geometry::Mesh pathMesh(const TerrainData& land, u32 index) {
    const TerrainPath& path = land.paths[index];
    geometry::Mesh mesh;
    if (path.points.size() < 2) return mesh;
    const Spline spline = splineOf(land, path);
    if (path.kind == TerrainPath::Kind::River) {
        mesh = riverMesh(land.field, spline, riverOf(land, path));
        for (Vec2& uv : mesh.uvs) uv.y *= max(path.width, 1e-3f) / max(path.repeat, 1e-3f);
    } else {
        mesh = roadMesh(land.field, spline, path.width, 0.05f, path.repeat, stepOf(land));
    }
    for (Vec3& p : mesh.positions) p -= land.field.origin();
    return mesh;
}

// The land is divided into squares with a place for one plant each. It stands somewhere in the middle part of its square, so
// that its neighbors are far enough, and which one it is depends only on the square.
void growPlants(const TerrainData& land, u32 index, Vec2 lo, Vec2 hi, Array<ScatterInstance>& out) {
    const TerrainPlant& plant = land.plants[index];
    const ScatterRule& rule = plant.rule;
    const Heightfield& field = land.field;
    if (!field.valid() || !(rule.density > 1e-7f)) return;
    lo = max(lo, Vec2{0, 0});
    hi = min(hi, field.extent());
    if (!(hi.x > lo.x) || !(hi.y > lo.y)) return;
    const f32 each = 1.0f / sqrt(min(rule.density, 64.0f));
    f32 spacing = max(rule.minSpacing, 0.0f);
    if (plant.model.empty()) spacing = min(spacing, each * 0.5f); // blades may be as dense as one likes
    const f32 square = max(each, spacing);
    // With squares hardly larger than the spacing they would stand in rows: some disorder is worth being a little closer.
    const f32 margin = min(spacing * 0.5f, square * 0.35f);
    const u32 columns = field.columns();
    const f32 perSample = 1.0f / field.spacing();
    const f32 minUp = cos(clamp(rule.maxSlope, 0.0f, 1.5707f)), maxUp = cos(clamp(rule.minSlope, 0.0f, 1.5707f));
    const f32* const heights = field.heights().data();
    const Vec3 origin = field.origin();
    const u32 layer = static_cast<u32>(rule.layer);
    const bool needsLayer = rule.layer >= 0 && !land.splat.data().empty() && layer < land.splat.layers();
    const u32 x0 = static_cast<u32>(lo.x / square), x1 = static_cast<u32>(hi.x / square);
    const u32 z0 = static_cast<u32>(lo.y / square), z1 = static_cast<u32>(hi.y / square);
    for (u32 sz = z0; sz <= z1; ++sz) {
        for (u32 sx = x0; sx <= x1; ++sx) {
            SplitMix64 random((rule.seed * 0x9E3779B97F4A7C15ull) ^ (static_cast<u64>(index) << 56) ^ (static_cast<u64>(sz) << 28) ^ sx);
            const Vec2 p{static_cast<f32>(sx) * square + random.nextFloat(margin, square - margin), static_cast<f32>(sz) * square + random.nextFloat(margin, square - margin)};
            const f32 chance = random.nextFloat();
            if (p.x < lo.x || p.x >= hi.x || p.y < lo.y || p.y >= hi.y) continue;
            const Vec2 g = p * perSample;
            const u32 cx = min(static_cast<u32>(g.x), columns - 2), cz = min(static_cast<u32>(g.y), field.rows() - 2);
            const u32 nearest = (cz + (g.y - static_cast<f32>(cz) > 0.5f ? 1u : 0u)) * columns + cx + (g.x - static_cast<f32>(cx) > 0.5f ? 1u : 0u);
            if (!plant.growth.empty() && chance * 255.0f >= static_cast<f32>(plant.growth[nearest])) continue;
            if (!land.bare.empty() && land.bare[nearest]) continue;
            if (field.hole(cx, cz)) continue;
            // On the triangle below: as Heightfield::sample
            const f32 fx = g.x - static_cast<f32>(cx), fz = g.y - static_cast<f32>(cz);
            const f32* const at = heights + cz * columns + cx;
            const f32 h00 = at[0], h10 = at[1], h01 = at[columns], h11 = at[columns + 1];
            const f32 dx = fx > fz ? h10 - h00 : h11 - h01, dz = fx > fz ? h11 - h10 : h01 - h00;
            const f32 h = h00 + dx * fx + dz * fz;
            if (h < rule.minHeight || h > rule.maxHeight) continue;
            const f32 sx1 = dx * perSample, sz1 = dz * perSample;
            const f32 up = 1.0f / sqrt(1.0f + sx1 * sx1 + sz1 * sz1);
            if (up < minUp || up > maxUp + 1e-6f) continue;
            if (needsLayer && land.splat.sample(g, layer) < rule.minLayerWeight) continue;
            ScatterInstance& instance = out.emplace();
            instance.position = {p.x, h - rule.sink, p.y};
            instance.scale = random.nextFloat(rule.minScale, max(rule.maxScale, rule.minScale));
            instance.rule = index;
            instance.rotation = Quat::fromAxisAngle({0, 1, 0}, random.nextFloat(0.0f, kTwoPi));
            if (!rule.alignToNormal) continue;
            const Vec3 n = field.smoothNormal(origin.x + p.x, origin.z + p.y);
            const Vec3 axis = cross(Vec3{0, 1, 0}, n);
            if (const f32 s = length(axis); s > 1e-6f) instance.rotation = Quat::fromAxisAngle(axis / s, atan2(s, n.y)) * instance.rotation;
        }
    }
}

} // namespace nt::terrain
