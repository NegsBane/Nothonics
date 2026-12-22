#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Core/Random.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Terrain/Scatter.h>

namespace nt::terrain {

void scatter(const Heightfield& field, const SplatMap* splat, Span<const ScatterRule> rules, Array<ScatterInstance>& out, Vec2 lo, Vec2 hi) {
    out.clear();
    const Vec3 origin = field.origin();
    if (hi.x <= lo.x || hi.y <= lo.y) {
        lo = Vec2{origin.x, origin.z};
        hi = lo + field.extent();
    }
    const f32 area = (hi.x - lo.x) * (hi.y - lo.y);
    for (u32 r = 0; r < rules.size(); ++r) {
        const ScatterRule& rule = rules[r];
        Pcg32 random(rule.seed * 2654435761ull + r);
        const u32 attempts = static_cast<u32>(max(rule.density * area, 0.0f));
        // Spacing grid: cells of minSpacing / sqrt(2) hold at most one instance.
        const f32 spacing = max(rule.minSpacing, 1e-3f);
        const f32 cell = spacing / 1.41421356f;
        HashMap<u64, u32> grid;
        auto key = [&](i32 x, i32 z) { return (static_cast<u64>(static_cast<u32>(x)) << 32) | static_cast<u32>(z); };
        const u32 first = out.size();
        for (u32 a = 0; a < attempts; ++a) {
            const Vec2 p{random.nextFloat(lo.x, hi.x), random.nextFloat(lo.y, hi.y)};
            const f32 yaw = random.nextFloat(0.0f, kTwoPi);
            const f32 scale = random.nextFloat(rule.minScale, rule.maxScale);
            if (!field.contains(p.x, p.y)) continue;
            const f32 h = field.sample(p.x, p.y);
            if (h < rule.minHeight || h > rule.maxHeight) continue;
            const f32 slope = field.slope(p.x, p.y);
            if (slope < rule.minSlope || slope > rule.maxSlope) continue;
            const Vec2 g = field.toGrid(p.x, p.y);
            const u32 cx = min(static_cast<u32>(g.x), field.columns() - 2), cz = min(static_cast<u32>(g.y), field.rows() - 2);
            if (field.hole(cx, cz)) continue;
            if (rule.layer >= 0 && splat && splat->sample(g, static_cast<u32>(rule.layer)) < rule.minLayerWeight) continue;
            // Spacing against neighbors.
            const i32 gx = static_cast<i32>(floor(p.x / cell)), gz = static_cast<i32>(floor(p.y / cell));
            bool tooClose = false;
            for (i32 dz = -2; dz <= 2 && !tooClose; ++dz) {
                for (i32 dx = -2; dx <= 2 && !tooClose; ++dx) {
                    const u32* other = grid.find(key(gx + dx, gz + dz));
                    if (!other) continue;
                    const Vec3 q = out[*other].position;
                    tooClose = (q.x - p.x) * (q.x - p.x) + (q.z - p.y) * (q.z - p.y) < spacing * spacing;
                }
            }
            if (tooClose) continue;
            ScatterInstance instance;
            instance.position = Vec3{p.x, h - rule.sink, p.y};
            instance.scale = scale;
            instance.rule = r;
            Quat rotation = Quat::fromAxisAngle({0, 1, 0}, yaw);
            if (rule.alignToNormal) {
                const Vec3 n = field.smoothNormal(p.x, p.y);
                const Vec3 axis = cross(Vec3{0, 1, 0}, n);
                const f32 s = length(axis);
                if (s > 1e-6f) rotation = Quat::fromAxisAngle(axis / s, atan2(s, n.y)) * rotation;
            }
            instance.rotation = rotation;
            grid.set(key(gx, gz), out.size());
            out.push(instance);
        }
        (void)first;
    }
}

} // namespace nt::terrain
