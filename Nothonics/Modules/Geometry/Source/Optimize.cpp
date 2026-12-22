#include <Nothonics/Geometry/Optimize.h>
#include <Nothonics/Math/Scalar.h>

#include "GeometryInternal.h"

namespace nt::geometry {

namespace {

constexpr u32 kCacheSize = 32;

f32 vertexScore(i32 cachePosition, u32 remaining) {
    if (remaining == 0) return -1.0f;
    f32 score = 0.0f;
    if (cachePosition >= 0) {
        if (cachePosition < 3) {
            score = 0.75f; // the last triangle's vertices: no bonus for using them again immediately
        } else {
            const f32 scaler = 1.0f / static_cast<f32>(kCacheSize - 3);
            score = pow(1.0f - static_cast<f32>(cachePosition - 3) * scaler, 1.5f);
        }
    }
    return score + 2.0f * pow(static_cast<f32>(remaining), -0.5f); // finish off lonely vertices
}

} // namespace

void optimizeVertexCache(Span<u32> indices, u32 vertexCount) {
    const u32 triangles = indices.size() / 3;
    if (triangles < 2) return;
    detail::Buckets trianglesOf;
    trianglesOf.build(vertexCount, triangles * 3, [&](u32 corner) { return indices[corner]; });
    Array<u32> remaining;
    remaining.resize(vertexCount);
    for (u32 v = 0; v < vertexCount; ++v) remaining[v] = static_cast<u32>(trianglesOf.items(v).size());
    Array<i32> cachePos;
    cachePos.resize(vertexCount);
    for (i32& c : cachePos) c = -1;
    Array<f32> score;
    score.resize(vertexCount);
    for (u32 v = 0; v < vertexCount; ++v) score[v] = vertexScore(-1, remaining[v]);
    Array<f32> triScore;
    triScore.resize(triangles);
    Array<u8> emitted;
    emitted.resize(triangles);
    for (u32 t = 0; t < triangles; ++t) {
        triScore[t] = score[indices[t * 3]] + score[indices[t * 3 + 1]] + score[indices[t * 3 + 2]];
        emitted[t] = 0;
    }
    Array<u32> out;
    out.reserve(indices.size());
    u32 cache[kCacheSize + 3];
    u32 cacheCount = 0;
    u32 scanCursor = 0;
    u32 best = kNone;
    for (u32 emittedCount = 0; emittedCount < triangles; ++emittedCount) {
        if (best == kNone) {
            // No candidate near the cache: the best remaining triangle overall (scan forward).
            f32 bestScore = -1e30f;
            for (u32 t = scanCursor; t < triangles; ++t) {
                if (emitted[t]) continue;
                if (triScore[t] > bestScore) {
                    bestScore = triScore[t];
                    best = t;
                }
                if (bestScore >= 1e29f) break;
            }
            while (scanCursor < triangles && emitted[scanCursor]) ++scanCursor;
            if (best == kNone) break;
        }
        emitted[best] = 1;
        // Emit, and push its vertices to the front of the LRU cache.
        u32 newCache[kCacheSize + 3];
        u32 newCount = 0;
        for (u32 k = 0; k < 3; ++k) {
            const u32 v = indices[best * 3 + k];
            out.push(v);
            newCache[newCount++] = v;
            --remaining[v];
        }
        for (u32 i = 0; i < cacheCount; ++i) {
            const u32 v = cache[i];
            if (v != newCache[0] && v != newCache[1] && v != newCache[2]) newCache[newCount++] = v;
        }
        for (u32 i = 0; i < newCount; ++i) cachePos[newCache[i]] = i < kCacheSize ? static_cast<i32>(i) : -1;
        // Rescore the vertices that moved and their triangles; pick the next best among them.
        best = kNone;
        f32 bestScore = -1e30f;
        for (u32 i = 0; i < newCount; ++i) {
            const u32 v = newCache[i];
            score[v] = vertexScore(cachePos[v], remaining[v]);
        }
        for (u32 i = 0; i < newCount; ++i) {
            for (u32 corner : trianglesOf.items(newCache[i])) {
                const u32 t = corner / 3; // buckets hold triangle corners
                if (emitted[t]) continue;
                triScore[t] = score[indices[t * 3]] + score[indices[t * 3 + 1]] + score[indices[t * 3 + 2]];
                if (triScore[t] > bestScore) {
                    bestScore = triScore[t];
                    best = t;
                }
            }
        }
        cacheCount = min(newCount, kCacheSize);
        for (u32 i = 0; i < cacheCount; ++i) cache[i] = newCache[i];
    }
    for (u32 i = 0; i < out.size(); ++i) indices[i] = out[i];
}

void optimizeVertexCache(Mesh& mesh) {
    for (const Submesh& s : mesh.resolvedSubmeshes()) {
        optimizeVertexCache(Span<u32>(mesh.indices.data() + s.firstIndex, s.indexCount), mesh.positions.size());
    }
}

u32 optimizeVertexFetch(Mesh& mesh) {
    Array<u32> remap;
    remap.resize(mesh.positions.size());
    for (u32& r : remap) r = kNone;
    Mesh out;
    out.submeshes = mesh.submeshes;
    for (u32& i : mesh.indices) {
        if (remap[i] == kNone) remap[i] = out.copyVertex(mesh, i);
        i = remap[i];
    }
    out.indices = static_cast<Array<u32>&&>(mesh.indices);
    mesh = static_cast<Mesh&&>(out);
    return mesh.positions.size();
}

f32 averageCacheMissRatio(Span<const u32> indices, u32 vertexCount, u32 cacheSize) {
    if (indices.size() < 3) return 0.0f;
    Array<u32> insertedAt;
    insertedAt.resize(vertexCount);
    for (u32& t : insertedAt) t = kNone;
    u32 timestamp = 0, misses = 0;
    for (u32 v : indices) {
        if (insertedAt[v] == kNone || timestamp - insertedAt[v] >= cacheSize) {
            insertedAt[v] = timestamp++;
            ++misses;
        }
    }
    return static_cast<f32>(misses) / static_cast<f32>(indices.size() / 3);
}

void buildMeshlets(Span<const u32> indices, Span<const Vec3> positions, Meshlets& out, u32 maxVertices, u32 maxTriangles) {
    out.meshlets.clear();
    out.vertices.clear();
    out.triangles.clear();
    const u32 triangles = indices.size() / 3;
    if (triangles == 0) return;
    maxVertices = clamp(maxVertices, 3u, 255u);
    maxTriangles = clamp(maxTriangles, 1u, 512u);
    detail::Buckets trianglesOf;
    trianglesOf.build(positions.size(), triangles * 3, [&](u32 corner) { return indices[corner]; });
    Array<u8> used;
    used.resize(triangles);
    for (u8& u : used) u = 0;
    Array<u8> localOf; // per vertex: 0xFF not in the current meshlet, else local index
    localOf.resize(positions.size());
    for (u8& l : localOf) l = 0xFF;
    Array<Vec3> normals;
    normals.resize(triangles);
    for (u32 t = 0; t < triangles; ++t) {
        const Vec3 a = positions[indices[t * 3]];
        normals[t] = detail::safeNormalize(cross(positions[indices[t * 3 + 1]] - a, positions[indices[t * 3 + 2]] - a), Vec3{});
    }
    u32 seedCursor = 0;
    Array<u32> localVertices, localTriangles;
    while (true) {
        while (seedCursor < triangles && used[seedCursor]) ++seedCursor;
        if (seedCursor >= triangles) break;
        localVertices.clear();
        localTriangles.clear();
        Vec3 centerSum{};
        auto add = [&](u32 t) {
            used[t] = 1;
            localTriangles.push(t);
            for (u32 k = 0; k < 3; ++k) {
                const u32 v = indices[t * 3 + k];
                if (localOf[v] == 0xFF) {
                    localOf[v] = static_cast<u8>(localVertices.size());
                    localVertices.push(v);
                    centerSum += positions[v];
                }
            }
        };
        add(seedCursor);
        while (localTriangles.size() < maxTriangles) {
            // Candidates: unused triangles touching the meshlet's vertices.
            const Vec3 center = centerSum / static_cast<f32>(localVertices.size());
            u32 best = kNone;
            u32 bestNew = 4;
            f32 bestDistance = 3.4e38f;
            for (u32 v : localVertices) {
                for (u32 corner : trianglesOf.items(v)) {
                const u32 t = corner / 3; // buckets hold triangle corners
                    if (used[t]) continue;
                    u32 added = 0;
                    for (u32 k = 0; k < 3; ++k) added += localOf[indices[t * 3 + k]] == 0xFF ? 1 : 0;
                    if (localVertices.size() + added > maxVertices) continue;
                    const Vec3 c = (positions[indices[t * 3]] + positions[indices[t * 3 + 1]] + positions[indices[t * 3 + 2]]) / 3.0f;
                    const f32 d = distanceSquared(c, center);
                    if (added < bestNew || (added == bestNew && d < bestDistance)) {
                        best = t;
                        bestNew = added;
                        bestDistance = d;
                    }
                }
            }
            if (best == kNone) break;
            add(best);
        }
        // Emit with bounds.
        Meshlet m;
        m.vertexOffset = out.vertices.size();
        m.triangleOffset = out.triangles.size() / 3;
        m.vertexCount = localVertices.size();
        m.triangleCount = localTriangles.size();
        Vec3 lo{3.4e38f, 3.4e38f, 3.4e38f}, hi{-3.4e38f, -3.4e38f, -3.4e38f};
        for (u32 v : localVertices) {
            out.vertices.push(v);
            lo = min(lo, positions[v]);
            hi = max(hi, positions[v]);
        }
        Vec3 c = (lo + hi) * 0.5f;
        f32 r = 0.0f;
        for (u32 v : localVertices) r = max(r, distance(positions[v], c));
        m.sphere = Vec4{c, r};
        Vec3 axis{};
        for (u32 t : localTriangles) {
            axis += normals[t];
            for (u32 k = 0; k < 3; ++k) out.triangles.push(localOf[indices[t * 3 + k]]);
        }
        axis = detail::safeNormalize(axis, Vec3{0, 0, 1});
        f32 minDot = 1.0f;
        for (u32 t : localTriangles) minDot = min(minDot, dot(normals[t], axis));
        m.cone = minDot > 0.1f ? Vec4{axis, sqrt(1.0f - minDot * minDot)} : Vec4{axis, 2.0f};
        out.meshlets.push(m);
        for (u32 v : localVertices) localOf[v] = 0xFF;
    }
}

} // namespace nt::geometry
