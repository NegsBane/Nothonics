#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Paths.h>

namespace nt::terrain {

// --- Spline -------------------------------------------------------------------------------------------------

u32 Spline::segments() const {
    if (points.size() < 2) return 0;
    return closed ? points.size() : points.size() - 1;
}

namespace {

Vec3 controlPoint(const Spline& s, i32 i) {
    const i32 n = static_cast<i32>(s.points.size());
    if (s.closed) return s.points[static_cast<u32>(((i % n) + n) % n)];
    if (i < 0) return s.points[0] * 2.0f - s.points[1]; // mirrored end points
    if (i >= n) return s.points[static_cast<u32>(n - 1)] * 2.0f - s.points[static_cast<u32>(n - 2)];
    return s.points[static_cast<u32>(i)];
}

// Centripetal Catmull-Rom (Barry-Goldman), no cusps or self-intersections within a segment.
Vec3 catmullRom(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, f32 t) {
    auto knot = [](f32 ti, Vec3 a, Vec3 b) { return ti + max(pow(max(distance(a, b), 1e-6f), 0.5f), 1e-4f); };
    const f32 t0 = 0.0f, t1 = knot(t0, p0, p1), t2 = knot(t1, p1, p2), t3 = knot(t2, p2, p3);
    const f32 u = lerp(t1, t2, t);
    const Vec3 a1 = p0 * ((t1 - u) / (t1 - t0)) + p1 * ((u - t0) / (t1 - t0));
    const Vec3 a2 = p1 * ((t2 - u) / (t2 - t1)) + p2 * ((u - t1) / (t2 - t1));
    const Vec3 a3 = p2 * ((t3 - u) / (t3 - t2)) + p3 * ((u - t2) / (t3 - t2));
    const Vec3 b1 = a1 * ((t2 - u) / (t2 - t0)) + a2 * ((u - t0) / (t2 - t0));
    const Vec3 b2 = a2 * ((t3 - u) / (t3 - t1)) + a3 * ((u - t1) / (t3 - t1));
    return b1 * ((t2 - u) / (t2 - t1)) + b2 * ((u - t1) / (t2 - t1));
}

} // namespace

Vec3 Spline::evaluate(f32 t) const {
    const u32 n = segments();
    if (n == 0) return points.empty() ? Vec3{} : points[0];
    t = clamp(t, 0.0f, static_cast<f32>(n));
    const u32 i = min(static_cast<u32>(t), n - 1);
    const f32 f = t - static_cast<f32>(i);
    const i32 k = static_cast<i32>(i);
    return catmullRom(controlPoint(*this, k - 1), controlPoint(*this, k), controlPoint(*this, k + 1), controlPoint(*this, k + 2), f);
}

Vec3 Spline::tangent(f32 t) const {
    const f32 h = 1e-3f;
    const f32 n = static_cast<f32>(segments());
    const Vec3 d = evaluate(min(t + h, n)) - evaluate(max(t - h, 0.0f));
    const f32 len = nt::length(d);
    return len > 0.0f ? d / len : Vec3{1, 0, 0};
}

f32 Spline::length(u32 steps) const {
    const u32 n = segments() * max(steps, 1u);
    f32 total = 0.0f;
    Vec3 previous = evaluate(0.0f);
    for (u32 i = 1; i <= n; ++i) {
        const Vec3 p = evaluate(static_cast<f32>(i) / static_cast<f32>(max(steps, 1u)));
        total += distance(p, previous);
        previous = p;
    }
    return total;
}

void Spline::sample(f32 step, Array<Vec3>& out, Array<Vec3>* tangents) const {
    out.clear();
    if (tangents) tangents->clear();
    const u32 n = segments();
    if (n == 0) return;
    // Dense polyline, then walk it at even distances.
    const u32 dense = n * 32;
    Array<Vec3> poly;
    for (u32 i = 0; i <= dense; ++i) poly.push(evaluate(static_cast<f32>(i) / 32.0f));
    step = max(step, 1e-3f);
    out.push(poly[0]);
    f32 carried = 0.0f;
    for (u32 i = 1; i < poly.size(); ++i) {
        const Vec3 a = poly[i - 1], b = poly[i];
        f32 segment = distance(a, b);
        f32 at = step - carried;
        while (at <= segment) {
            out.push(lerp(a, b, at / max(segment, 1e-9f)));
            at += step;
        }
        carried = segment - (at - step);
    }
    if (distance(out.back(), poly.back()) > step * 0.25f) out.push(poly.back());
    if (tangents) {
        for (u32 i = 0; i < out.size(); ++i) {
            const Vec3 d = out[min(i + 1, out.size() - 1)] - out[i > 0 ? i - 1 : 0];
            const f32 len = nt::length(d);
            tangents->push(len > 0.0f ? d / len : Vec3{1, 0, 0});
        }
    }
}

// --- Carving --------------------------------------------------------------------------------------------------

namespace {

// For each sample near the polyline: the distance to it and the interpolated profile height.
template <typename F>
Rect alongPath(Heightfield& field, const Array<Vec3>& path, const Array<f32>& profile, f32 reach, F&& apply) {
    Rect touched{};
    if (path.size() < 2) return touched;
    Vec2 lo{3.4e38f, 3.4e38f}, hi{-3.4e38f, -3.4e38f};
    for (const Vec3& p : path) {
        lo = min(lo, Vec2{p.x, p.z});
        hi = max(hi, Vec2{p.x, p.z});
    }
    Rect r = field.rectAround(lo, reach);
    r.merge(field.rectAround(hi, reach));
    if (r.empty()) return touched;
    // Each piece of the path looks only at the samples around it: in squares that are there only where the path is.
    struct Nearest {
        f32 distance, height;
    };
    constexpr u32 kTile = 32;
    const u32 across = (r.width() + kTile - 1) / kTile, down = (r.depth() + kTile - 1) / kTile;
    Array<u32> tiles; // 1 + where its samples begin, in tiles
    Array<Nearest> nearest;
    tiles.resize(across * down);
    for (u32& tile : tiles) tile = 0;
    for (u32 i = 0; i + 1 < path.size(); ++i) {
        const Vec2 p0{path[i].x, path[i].z}, p1{path[i + 1].x, path[i + 1].z};
        const Vec2 d = p1 - p0;
        const f32 len2 = max(lengthSquared(d), 1e-12f);
        Rect around = field.rectAround(p0, reach);
        around.merge(field.rectAround(p1, reach));
        for (u32 z = max(around.z0, r.z0); z < min(around.z1, r.z1); ++z) {
            for (u32 x = max(around.x0, r.x0); x < min(around.x1, r.x1); ++x) {
                const Vec3 s = field.samplePosition(x, z);
                const Vec2 q{s.x, s.z};
                const f32 t = clamp(dot(q - p0, d) / len2, 0.0f, 1.0f);
                const f32 dist = length(q - (p0 + d * t));
                if (dist > reach) continue;
                const u32 lx = x - r.x0, lz = z - r.z0;
                u32& tile = tiles[lz / kTile * across + lx / kTile];
                if (tile == 0) {
                    tile = nearest.size() / (kTile * kTile) + 1;
                    nearest.resize(nearest.size() + kTile * kTile);
                    for (u32 k = (tile - 1) * kTile * kTile; k < nearest.size(); ++k) nearest[k] = {3.4e38f, 0.0f};
                }
                Nearest& n = nearest[((tile - 1) * kTile + lz % kTile) * kTile + lx % kTile];
                if (dist < n.distance) n = {dist, lerp(profile[i], profile[i + 1], t)};
            }
        }
    }
    for (u32 i = 0; i < tiles.size(); ++i) {
        for (u32 k = 0; k < kTile * kTile && tiles[i] > 0; ++k) {
            const Nearest& n = nearest[(tiles[i] - 1) * kTile * kTile + k];
            const u32 x = r.x0 + i % across * kTile + k % kTile, z = r.z0 + i / across * kTile + k / kTile;
            if (n.distance <= reach && apply(x, z, n.distance, n.height)) touched.merge(Rect{x, z, x + 1, z + 1});
        }
    }
    field.markDirty(touched);
    return touched;
}

} // namespace

Rect carveRoad(Heightfield& field, const Spline& spline, const RoadSettings& settings) {
    Array<Vec3> path;
    spline.sample(settings.step, path);
    Array<f32> profile;
    profile.resize(path.size());
    for (u32 i = 0; i < path.size(); ++i) profile[i] = settings.followTerrain ? field.sample(path[i].x, path[i].z) : path[i].y;
    if (settings.followTerrain && settings.smoothing > 0.0f) {
        // Moving average along the road keeps grades gentle.
        const u32 window = max(static_cast<u32>(settings.smoothing / max(settings.step, 1e-3f) * 0.5f), 1u);
        Array<f32> smoothed;
        smoothed.resize(profile.size());
        for (u32 i = 0; i < profile.size(); ++i) {
            f32 sum = 0.0f;
            u32 count = 0;
            for (u32 j = i > window ? i - window : 0; j <= min(i + window, profile.size() - 1); ++j) {
                sum += profile[j];
                ++count;
            }
            smoothed[i] = sum / static_cast<f32>(count);
        }
        profile = static_cast<Array<f32>&&>(smoothed);
    }
    const f32 half = settings.width * 0.5f;
    f32* h = field.data();
    const f32 base = field.origin().y;
    return alongPath(field, path, profile, half + settings.shoulder, [&](u32 x, u32 z, f32 d, f32 height) {
        const f32 t = d <= half ? 1.0f : 1.0f - (d - half) / max(settings.shoulder, 1e-6f);
        const f32 w = t * t * (3.0f - 2.0f * t);
        f32& v = h[z * field.columns() + x];
        v = lerp(v, height - base, w);
        return true;
    });
}

geometry::Mesh roadMesh(const Heightfield& field, const Spline& spline, f32 width, f32 lift, f32 uvLength, f32 step) {
    geometry::Mesh mesh;
    Array<Vec3> path, tangents;
    spline.sample(step, path, &tangents);
    f32 travelled = 0.0f;
    for (u32 i = 0; i < path.size(); ++i) {
        if (i > 0) travelled += distance(path[i], path[i - 1]);
        const Vec3 side = normalize(cross(Vec3{0, 1, 0}, tangents[i])) * (width * 0.5f);
        for (u32 k = 0; k < 2; ++k) {
            Vec3 p = path[i] + (k == 0 ? side : -side);
            p.y = field.sample(p.x, p.z) + lift;
            mesh.positions.push(p);
            mesh.normals.push(field.smoothNormal(p.x, p.z));
            mesh.uvs.push(Vec2{static_cast<f32>(k), travelled / max(uvLength, 1e-3f)});
        }
        if (i > 0) {
            const u32 a = (i - 1) * 2, b = a + 1, c = a + 2, d = a + 3;
            // Upward-facing (left side first along the tangent).
            mesh.indices.pushAll(a, c, b, b, c, d);
        }
    }
    // Make sure the ribbon faces up whichever way the curve turns.
    if (mesh.indices.size() >= 3) {
        const Vec3 n = cross(mesh.positions[mesh.indices[1]] - mesh.positions[mesh.indices[0]], mesh.positions[mesh.indices[2]] - mesh.positions[mesh.indices[0]]);
        if (n.y < 0.0f) {
            for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
                const u32 tmp = mesh.indices[t + 1];
                mesh.indices[t + 1] = mesh.indices[t + 2];
                mesh.indices[t + 2] = tmp;
            }
        }
    }
    geometry::generateTangents(mesh);
    return mesh;
}

Rect paintPath(SplatMap& splat, const Heightfield& field, const Spline& spline, f32 width, u32 layer, f32 step) {
    Array<Vec3> path;
    spline.sample(step, path);
    Rect touched{};
    for (const Vec3& p : path) {
        Brush brush;
        brush.center = Vec2{p.x, p.z};
        brush.radius = width * 0.5f;
        brush.strength = 1.0f;
        brush.falloff = Falloff::Smooth;
        touched.merge(paintLayer(splat, field, brush, layer));
    }
    return touched;
}

namespace {
// Water surface heights along a river: the terrain under the path, made non-increasing.
void riverSurface(const Heightfield& field, const Array<Vec3>& path, Array<f32>& surface) {
    surface.resize(path.size());
    for (u32 i = 0; i < path.size(); ++i) surface[i] = field.sample(path[i].x, path[i].z);
    for (u32 i = 1; i < surface.size(); ++i) surface[i] = min(surface[i], surface[i - 1]);
}
} // namespace

Rect carveRiver(Heightfield& field, const Spline& spline, const RiverSettings& settings) {
    Array<Vec3> path;
    spline.sample(settings.step, path);
    Array<f32> surface;
    riverSurface(field, path, surface);
    const f32 half = settings.width * 0.5f;
    f32* h = field.data();
    const f32 base = field.origin().y;
    return alongPath(field, path, surface, half + settings.bank, [&](u32 x, u32 z, f32 d, f32 water) {
        f32& v = h[z * field.columns() + x];
        if (d <= half) {
            // A rounded channel: deepest in the middle.
            const f32 u = d / max(half, 1e-6f);
            const f32 bed = water - settings.depth * (1.0f - u * u) - 0.1f;
            v = min(v, bed - base);
        } else {
            // Banks blend from the water's edge to the terrain.
            const f32 t = (d - half) / max(settings.bank, 1e-6f);
            const f32 edge = water - base;
            v = min(v, lerp(edge, v, t * t * (3.0f - 2.0f * t)));
        }
        return true;
    });
}

geometry::Mesh riverMesh(const Heightfield& field, const Spline& spline, const RiverSettings& settings) {
    geometry::Mesh mesh;
    Array<Vec3> path, tangents;
    spline.sample(settings.step, path, &tangents);
    // The water level of the carved channel: its center bed plus the depth, never rising downstream.
    Array<f32> surface;
    surface.resize(path.size());
    for (u32 i = 0; i < path.size(); ++i) surface[i] = field.sample(path[i].x, path[i].z) + settings.depth + 0.1f;
    for (u32 i = 1; i < surface.size(); ++i) surface[i] = min(surface[i], surface[i - 1]);
    f32 travelled = 0.0f;
    for (u32 i = 0; i < path.size(); ++i) {
        if (i > 0) travelled += distance(path[i], path[i - 1]);
        const Vec3 side = normalize(cross(Vec3{0, 1, 0}, tangents[i])) * (settings.width * 0.5f + settings.bank * 0.25f);
        for (u32 k = 0; k < 2; ++k) {
            Vec3 p = path[i] + (k == 0 ? side : -side);
            p.y = surface[i];
            mesh.positions.push(p);
            mesh.normals.push(Vec3{0, 1, 0});
            mesh.uvs.push(Vec2{static_cast<f32>(k), travelled / max(settings.width, 1e-3f)});
        }
        if (i > 0) {
            const u32 a = (i - 1) * 2, b = a + 1, c = a + 2, d = a + 3;
            mesh.indices.pushAll(a, c, b, b, c, d);
        }
    }
    if (mesh.indices.size() >= 3) {
        const Vec3 n = cross(mesh.positions[mesh.indices[1]] - mesh.positions[mesh.indices[0]], mesh.positions[mesh.indices[2]] - mesh.positions[mesh.indices[0]]);
        if (n.y < 0.0f) {
            for (u32 t = 0; t + 2 < mesh.indices.size(); t += 3) {
                const u32 tmp = mesh.indices[t + 1];
                mesh.indices[t + 1] = mesh.indices[t + 2];
                mesh.indices[t + 2] = tmp;
            }
        }
    }
    geometry::generateTangents(mesh);
    return mesh;
}

// --- Lakes ----------------------------------------------------------------------------------------------------

void fillDepressions(const Heightfield& field, Array<f32>& filled) {
    // Priority-flood (Barnes et al.): grow inward from the border in height order; a sample lower
    // than its spill path is raised to it.
    const u32 cols = field.columns(), rows = field.rows(), n = cols * rows;
    filled.resize(n);
    for (u32 i = 0; i < n; ++i) filled[i] = field.heights()[i];
    Array<u8> closed;
    closed.resize(n);
    for (u8& c : closed) c = 0;
    struct Item {
        f32 height;
        u32 index;
    };
    Array<Item> heap;
    auto push = [&](Item item) {
        heap.push(item);
        u32 i = heap.size() - 1;
        while (i > 0) {
            const u32 parent = (i - 1) / 2;
            if (heap[parent].height <= heap[i].height) break;
            const Item t = heap[parent];
            heap[parent] = heap[i];
            heap[i] = t;
            i = parent;
        }
    };
    auto pop = [&]() {
        const Item top = heap[0];
        heap[0] = heap.back();
        heap.pop();
        u32 i = 0;
        for (;;) {
            const u32 l = i * 2 + 1, r = l + 1;
            u32 s = i;
            if (l < heap.size() && heap[l].height < heap[s].height) s = l;
            if (r < heap.size() && heap[r].height < heap[s].height) s = r;
            if (s == i) break;
            const Item t = heap[s];
            heap[s] = heap[i];
            heap[i] = t;
            i = s;
        }
        return top;
    };
    for (u32 z = 0; z < rows; ++z) {
        for (u32 x = 0; x < cols; ++x) {
            if (x == 0 || z == 0 || x == cols - 1 || z == rows - 1) {
                closed[z * cols + x] = 1;
                push(Item{filled[z * cols + x], z * cols + x});
            }
        }
    }
    const i32 dx[8] = {1, -1, 0, 0, 1, -1, 1, -1}, dz[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    while (!heap.empty()) {
        const Item c = pop();
        const i32 x = static_cast<i32>(c.index % cols), z = static_cast<i32>(c.index / cols);
        for (u32 k = 0; k < 8; ++k) {
            const i32 nx = x + dx[k], nz = z + dz[k];
            if (nx < 0 || nz < 0 || nx >= static_cast<i32>(cols) || nz >= static_cast<i32>(rows)) continue;
            const u32 ni = static_cast<u32>(nz) * cols + static_cast<u32>(nx);
            if (closed[ni]) continue;
            closed[ni] = 1;
            filled[ni] = max(filled[ni], c.height);
            push(Item{filled[ni], ni});
        }
    }
}

void findLakes(const Heightfield& field, f32 minDepth, u32 minSamples, Array<Lake>& lakes) {
    lakes.clear();
    Array<f32> filled;
    fillDepressions(field, filled);
    const u32 cols = field.columns(), rows = field.rows(), n = cols * rows;
    Array<u8> visited;
    visited.resize(n);
    for (u8& v : visited) v = 0;
    Array<u32> stack;
    const f32 epsilon = 1e-4f;
    for (u32 start = 0; start < n; ++start) {
        if (visited[start] || filled[start] - field.heights()[start] <= epsilon) continue;
        // A connected flooded region at one water level.
        Lake lake;
        lake.level = field.origin().y + filled[start];
        lake.min = Vec2{3.4e38f, 3.4e38f};
        lake.max = Vec2{-3.4e38f, -3.4e38f};
        stack.clear();
        stack.push(start);
        visited[start] = 1;
        while (!stack.empty()) {
            const u32 i = stack.back();
            stack.pop();
            lake.samples.push(i);
            const u32 x = i % cols, z = i / cols;
            const Vec3 p = field.samplePosition(x, z);
            lake.min = min(lake.min, Vec2{p.x, p.z});
            lake.max = max(lake.max, Vec2{p.x, p.z});
            lake.maxDepth = max(lake.maxDepth, filled[i] - field.heights()[i]);
            const i32 dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
            for (u32 k = 0; k < 4; ++k) {
                const i32 nx = static_cast<i32>(x) + dx[k], nz = static_cast<i32>(z) + dz[k];
                if (nx < 0 || nz < 0 || nx >= static_cast<i32>(cols) || nz >= static_cast<i32>(rows)) continue;
                const u32 ni = static_cast<u32>(nz) * cols + static_cast<u32>(nx);
                if (visited[ni] || filled[ni] - field.heights()[ni] <= epsilon || abs(filled[ni] - filled[i]) > epsilon) continue;
                visited[ni] = 1;
                stack.push(ni);
            }
        }
        lake.area = static_cast<f32>(lake.samples.size()) * field.spacing() * field.spacing();
        if (lake.maxDepth >= minDepth && lake.samples.size() >= minSamples) lakes.push(static_cast<Lake&&>(lake));
    }
}

} // namespace nt::terrain
