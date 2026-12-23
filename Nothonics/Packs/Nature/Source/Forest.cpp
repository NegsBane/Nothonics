#include <Nothonics/Packs/Nature/Forest.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Quaternion.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::nature {

using geometry::Mesh;

namespace {

constexpr Vec3 kUp{0, 1, 0};

struct Chance {
    Pcg32 random;
    f32 between(f32 low, f32 high) { return lerp(low, high, random.nextFloat()); }
    Vec3 anywhere() { return Vec3{between(-1, 1), between(-1, 1), between(-1, 1)}; }
};

void add(Mesh& all, Mesh piece, u32 material, const Mat4& where = Mat4::identity()) {
    piece.submeshes.clear();
    piece.submeshes.push(geometry::Submesh{0, piece.indices.size(), material});
    piece.tangents.clear();
    all.append(piece, where);
}

Vec3 across(Vec3 along) { return normalize(abs(along.y) < 0.9f ? cross(along, kUp) : cross(along, Vec3{1, 0, 0})); }

// Two triangles, folded along the middle
void leaf(Mesh& mesh, Vec3 at, Vec3 way, Vec3 aside, f32 size, Vec3 normal) {
    const u32 first = mesh.positions.size();
    const Vec3 over = cross(aside, way);
    const Vec3 corners[] = {at, at + way * (size * 0.5f) + aside * (size * 0.3f) + over * (size * 0.08f), at + way * size, at + way * (size * 0.5f) - aside * (size * 0.3f) + over * (size * 0.08f)};
    constexpr Vec2 kUvs[] = {{0.5f, 0}, {1, 0.5f}, {0.5f, 1}, {0, 0.5f}};
    for (u32 i = 0; i < 4; ++i) mesh.positions.push(corners[i]), mesh.normals.push(normal), mesh.uvs.push(kUvs[i]);
    mesh.indices.pushAll(first, first + 1, first + 2);
    mesh.indices.pushAll(first, first + 2, first + 3);
}

} // namespace

Mesh makeOldTree(u32 seed) {
    Chance chance{Pcg32{seed * 131 + 7}};
    Mesh tree, leaves;
    const f32 height = chance.between(9.0f, 11.5f);
    // The trunk leans one way and back
    const Vec3 lean{chance.between(-1.0f, 1.0f), 0, chance.between(-1.0f, 1.0f)};
    const auto spine = [&](f32 t) { return Vec3{0, height * t - 0.3f, 0} + lean * (0.8f * t * t - 0.5f * t * t * t) + Vec3{sin(t * 9.0f + lean.x * 5.0f), 0, cos(t * 7.0f)} * (0.12f * t); };
    Array<Vec3> line;
    for (u32 i = 0; i <= 18; ++i) line.push(spine(static_cast<f32>(i) / 18.0f));
    Mesh trunk = geometry::makeTube(line.span(), [](f32 t) { return lerp(kOldTreeRadius, 0.1f, pow(t, 0.85f)) + 0.22f * exp(-t * 26.0f); }, 20, 2.6f);
    // Furrows, and lobes where the roots begin
    const f32 turn = chance.between(0.0f, 6.0f);
    for (u32 i = 0; i < trunk.positions.size(); ++i) {
        Vec3& p = trunk.positions[i];
        const Vec3 n = trunk.normals[i];
        const f32 a = atan2(n.z, n.x), low = exp(-max(p.y, 0.0f) * 1.5f);
        p += n * (0.16f * low * sin(a * 5.0f + turn) + 0.025f * sin(a * 9.0f + p.y * 0.7f));
    }
    geometry::generateNormals(trunk, 1.4f);
    add(tree, move(trunk), 0);
    for (u32 i = 0; i < 6; ++i) {
        const f32 a = kTwoPi * (static_cast<f32>(i) + chance.between(-0.25f, 0.25f)) / 6.0f, long_ = chance.between(0.9f, 1.9f), bend = chance.between(-0.6f, 0.6f);
        line.clear();
        for (u32 k = 0; k <= 8; ++k) {
            const f32 t = static_cast<f32>(k) / 8.0f, r = 0.25f + long_ * t;
            line.push({cos(a + bend * t) * r, 0.42f * exp(-t * 3.6f) - 0.14f * t, sin(a + bend * t) * r});
        }
        add(tree, geometry::makeTube(line.span(), [](f32 t) { return lerp(0.17f, 0.03f, sqrt(t)); }, 9, 0.8f), 0);
    }
    // Leaves around the ends of the branches. They take the light like a round crown, so that it looks soft
    const auto crown = [&](Vec3 middle, f32 radius, u32 count) {
        for (u32 i = 0; i < count; ++i) {
            const Vec3 d = normalize(chance.anywhere() + Vec3{0, 0.12f, 0.01f});
            const Vec3 at = middle + d * Vec3{1, 0.7f, 1} * (radius * pow(chance.random.nextFloat(), 0.4f));
            const Vec3 way = normalize(d + chance.anywhere() * 0.7f - Vec3{0, 0.45f, 0});
            leaf(leaves, at, way, normalize(cross(way, chance.anywhere() + Vec3{0.01f, 0, 0})), chance.between(0.17f, 0.3f), normalize(d + Vec3{0, 0.35f, 0} + chance.anywhere() * 0.35f));
        }
    };
    const u32 branches = 9 + chance.random.nextU32() % 3;
    for (u32 i = 0; i < branches; ++i) {
        const f32 part = static_cast<f32>(i) / static_cast<f32>(branches - 1), from = lerp(0.36f, 0.95f, part), a = static_cast<f32>(i) * 2.4f + chance.between(-0.4f, 0.4f);
        const f32 long_ = lerp(4.2f, 1.7f, part) * chance.between(0.85f, 1.15f), rise = lerp(0.25f, 0.9f, part);
        const Vec3 out{cos(a), 0, sin(a)}, aside{-sin(a), 0, cos(a)}, start = spine(from);
        const f32 wave = chance.between(-0.5f, 0.5f), thick = lerp(0.17f, 0.07f, part);
        const auto limb = [&](f32 t) { return start + out * (long_ * t) + kUp * (long_ * (rise * t + 0.22f * t * t - 0.12f * sin(t * 5.0f))) + aside * (long_ * wave * t * t); };
        line.clear();
        for (u32 k = 0; k <= 9; ++k) line.push(limb(static_cast<f32>(k) / 9.0f));
        add(tree, geometry::makeTube(line.span(), [&](f32 t) { return lerp(thick, 0.025f, pow(t, 0.8f)); }, 9, 0.8f), 0);
        crown(limb(1.0f), lerp(1.55f, 1.2f, part), 330);
        for (u32 k = 0; k < 3; ++k) {
            const f32 t = 0.42f + 0.2f * static_cast<f32>(k), side = k % 2 ? 1.0f : -1.0f, far = long_ * chance.between(0.3f, 0.45f);
            const Vec3 fork = limb(t), way = normalize(out * 0.7f + aside * (side * chance.between(0.6f, 1.0f)) + kUp * chance.between(0.1f, 0.6f));
            const Vec3 twig[] = {fork, fork + way * (far * 0.5f) + kUp * 0.08f, fork + way * far + kUp * 0.25f};
            add(tree, geometry::makeTube(twig, [&](f32 s) { return lerp(thick * 0.45f, 0.014f, s); }, 6, 0.4f), 0);
            crown(twig[2], chance.between(0.85f, 1.2f), 190);
        }
    }
    crown(spine(1.0f) + kUp * 0.5f, 1.5f, 330);
    add(tree, move(leaves), 1);
    return tree;
}

Mesh makeLog(u32 seed) {
    Chance chance{Pcg32{seed * 57 + 3}};
    Mesh log;
    constexpr f32 kHalf = 2.0f, kRadius = 0.3f;
    Array<Vec3> line;
    const f32 bend = chance.between(-0.12f, 0.12f);
    for (u32 i = 0; i <= 14; ++i) {
        const f32 t = static_cast<f32>(i) / 14.0f * 2.0f - 1.0f;
        line.push({t * kHalf, kRadius - 0.06f, bend * (1.0f - t * t)});
    }
    Mesh trunk = geometry::makeTube(line.span(), [](f32 t) { return kRadius * (1.06f - 0.14f * t); }, 22, 1.9f);
    // Its ends are another material
    Mesh ends;
    const u32 caps = 22 * 3 * 2;
    for (u32 i = trunk.indices.size() - caps; i < trunk.indices.size(); ++i) {
        const Vec3 p = trunk.positions[trunk.indices[i]];
        ends.positions.push(p), ends.uvs.push({p.y, p.z}), ends.normals.push({p.x < 0.0f ? -1.0f : 1.0f, 0, 0}), ends.indices.push(ends.positions.size() - 1);
    }
    trunk.indices.resize(trunk.indices.size() - caps);
    for (u32 i = 0; i < trunk.positions.size(); ++i) {
        const Vec3 n = trunk.normals[i];
        const f32 a = atan2(n.y, n.z), inner = 1.0f - smoothstep(kHalf - 0.3f, kHalf - 0.05f, abs(trunk.positions[i].x));
        trunk.positions[i] += n * (inner * (0.018f * sin(a * 7.0f + trunk.positions[i].x * 1.3f) + 0.02f * sin(trunk.positions[i].x * 6.0f + a * 2.0f)));
    }
    geometry::generateNormals(trunk, 1.4f);
    add(log, move(trunk), 0);
    add(log, move(ends), 1);
    Mesh moss;
    for (u32 i = 0; i < 1500; ++i) {
        const f32 x = chance.between(-0.93f, 0.93f), a = chance.between(-1.15f, 1.15f) * chance.random.nextFloat();
        if (sin(x * 5.0f + static_cast<f32>(seed)) + chance.between(-0.6f, 0.6f) < -0.3f) continue;
        const Vec3 out{0, cos(a), sin(a)}, at = Vec3{x * kHalf, kRadius - 0.06f, bend * (1.0f - x * x)} + out * (kRadius * (0.99f - 0.07f * x));
        const Vec3 way = normalize(out + chance.anywhere() * 0.8f);
        leaf(moss, at, way, across(way), chance.between(0.035f, 0.075f), normalize(out + kUp));
    }
    add(log, move(moss), 2);
    return log;
}

Mesh makeFern(u32 seed) {
    Chance chance{Pcg32{seed * 91 + 13}};
    Mesh fern;
    const u32 fronds = 9 + chance.random.nextU32() % 4;
    for (u32 f = 0; f < fronds; ++f) {
        const f32 a = kTwoPi * (static_cast<f32>(f) + chance.between(-0.3f, 0.3f)) / static_cast<f32>(fronds), long_ = chance.between(0.6f, 0.95f), steep = chance.between(1.0f, 1.35f);
        const Vec3 out{cos(a), 0, sin(a)}, aside{-sin(a), 0, cos(a)};
        constexpr u32 kSteps = 17;
        Vec3 at{0, -0.02f, 0};
        for (u32 i = 0; i < kSteps; ++i) {
            const f32 t = static_cast<f32>(i) / kSteps, slope = steep - 2.0f * t * t - 0.3f * t;
            const Vec3 way = out * cos(slope) + kUp * sin(slope), over = normalize(cross(aside, way)), next = at + way * (long_ / kSteps);
            // The rib, and a leaf to each side
            leaf(fern, at, way, aside, long_ / kSteps * 1.3f * 0.8f, over);
            const f32 wide = 0.21f * long_ * sin(kPi * pow(0.05f + 0.93f * t, 0.6f)) + 0.012f;
            for (u32 side = 0; side < 2 && i > 1; ++side) {
                const Vec3 away = normalize(aside * (side ? 1.0f : -1.0f) + way * 0.45f - over * 0.15f);
                const u32 first = fern.positions.size();
                const Vec3 corners[] = {at, at + away * (wide * 0.4f) + way * 0.021f, at + away * wide, at + away * (wide * 0.4f) - way * 0.021f};
                constexpr Vec2 kUvs[] = {{0.5f, 0}, {1, 0.5f}, {0.5f, 1}, {0, 0.5f}};
                for (u32 k = 0; k < 4; ++k) fern.positions.push(corners[k]), fern.normals.push(normalize(over + kUp * 0.5f)), fern.uvs.push(kUvs[k]);
                fern.indices.pushAll(first, first + 1, first + 2);
                fern.indices.pushAll(first, first + 2, first + 3);
            }
            at = next;
        }
    }
    fern.submeshes.push(geometry::Submesh{0, fern.indices.size(), 0});
    return fern;
}

Mesh makeMushrooms(u32 seed) {
    Chance chance{Pcg32{seed * 17 + 29}};
    Mesh all;
    const u32 count = 3 + chance.random.nextU32() % 5;
    for (u32 i = 0; i < count; ++i) {
        const f32 high = chance.between(0.08f, 0.3f) * (i == 0 ? 1.0f : 0.8f), a = static_cast<f32>(i) * 2.4f, r = 0.05f * sqrt(static_cast<f32>(i)) * chance.between(0.9f, 1.6f);
        const Vec3 foot{cos(a) * r, -0.03f, sin(a) * r}, lean = Vec3{cos(a), 0, sin(a)} * (high * chance.between(0.05f, 0.35f));
        const Vec3 stem[] = {foot, foot + kUp * (high * 0.4f) + lean * 0.7f, foot + kUp * (high * 0.8f) + lean, foot + kUp * high + lean * 1.05f};
        const f32 thick = high * 0.075f + 0.003f, wide = high * chance.between(0.3f, 0.44f) + 0.008f;
        add(all, geometry::makeTube(stem, [&](f32 t) { return thick * (1.25f - 0.6f * t); }, 9, 0.05f), 0);
        // A cap: a bell with its edge turned in
        const Vec2 outline[] = {{0, 0.62f}, {0.3f, 0.58f}, {0.62f, 0.42f}, {0.88f, 0.16f}, {1.0f, -0.08f}, {0.94f, -0.12f}, {0.6f, 0.05f}, {0.2f, 0.14f}, {0, 0.14f}};
        add(all, geometry::makeLathe(outline, 20).toMesh(1.2f), 1, Mat4::translation(stem[3] - kUp * (wide * 0.12f)) * Quat::fromAxisAngle(across(normalize(lean + kUp)), -0.25f).toMat4() * Mat4::scale(Vec3{wide}));
    }
    return all;
}

Mesh makeBoulder(f32 radius, u32 seed) {
    Chance chance{Pcg32{seed * 211 + 5}};
    Mesh rock = geometry::makeIcoSphere(radius, 4).toMesh();
    Vec3 cuts[9];
    f32 deep[9];
    for (u32 i = 0; i < 9; ++i) cuts[i] = normalize(chance.anywhere() + Vec3{0.01f, 0, 0}), deep[i] = chance.between(0.72f, 0.95f);
    const Vec3 shape{chance.between(0.85f, 1.25f), chance.between(0.6f, 0.85f), chance.between(0.85f, 1.25f)}, wave = chance.anywhere() * 5.0f;
    for (Vec3& p : rock.positions) {
        Vec3 d = p * (1.0f / radius);
        // Flat faces with soft edges, and a rough surface
        for (u32 i = 0; i < 9; ++i) {
            const f32 over = dot(d, cuts[i]) - deep[i];
            if (over > 0.0f) d -= cuts[i] * (over * 0.85f);
        }
        d += normalize(d) * (0.018f * sin(d.x * 11.0f + wave.x) * sin(d.y * 13.0f + wave.y) + 0.012f * sin(d.z * 23.0f + wave.z) * sin(d.x * 19.0f));
        p = d * shape * radius;
    }
    geometry::generateNormals(rock, 1.0f);
    return rock;
}

} // namespace nt::packs::nature
