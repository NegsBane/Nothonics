#include <Nothonics/Packs/Nature/Plants.h>

#include <Nothonics/Core/Random.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::nature {

geometry::Mesh makeTree(Tree kind) {
    const bool pine = kind == Tree::Pine;
    geometry::Mesh tree;
    geometry::Mesh trunk = geometry::makeCone(pine ? 0.22f : 0.32f, pine ? 7.0f : 4.5f, 8).toMesh();
    trunk.submeshes.push(geometry::Submesh{0, trunk.indices.size(), 0});
    tree.append(trunk, Mat4::translation({0, pine ? 3.4f : 2.1f, 0}));
    const auto leaves = [&](geometry::Mesh part, Vec3 at, Vec3 scale) {
        part.submeshes.clear();
        part.submeshes.push(geometry::Submesh{0, part.indices.size(), 1});
        tree.append(part, Mat4::translation(at) * Mat4::scale(scale));
    };
    if (pine) {
        for (u32 i = 0; i < 4; ++i) leaves(geometry::makeCone(1.0f, 1.0f, 9).toMesh(), {0, 2.4f + 1.45f * static_cast<f32>(i), 0}, Vec3{1.75f - 0.38f * static_cast<f32>(i), 2.4f, 1.75f - 0.38f * static_cast<f32>(i)});
    } else {
        const Vec3 at[] = {{0, 4.4f, 0}, {1.1f, 3.7f, 0.4f}, {-0.9f, 3.8f, 0.8f}, {-0.2f, 3.6f, -1.2f}};
        const f32 size[] = {1.7f, 1.2f, 1.25f, 1.2f};
        for (u32 i = 0; i < 4; ++i) leaves(geometry::makeUvSphere(1.0f, 10, 7).toMesh(), at[i], Vec3{size[i], size[i] * 0.8f, size[i]});
    }
    return tree;
}

geometry::Mesh makePalm(u32 seed) {
    Pcg32 random(seed * 97 + 5);
    geometry::Mesh palm, part;
    const auto finish = [&](u32 material) {
        geometry::generateNormals(part, 1.0f);
        part.submeshes.push(geometry::Submesh{0, part.indices.size(), material});
        palm.append(part);
        part.clear();
    };
    // The trunk rises in a bow, in rings
    const f32 height = 5.6f + 2.6f * random.nextFloat(), lean = 0.6f + 1.9f * random.nextFloat();
    constexpr u32 kRings = 22, kAround = 9;
    const auto spine = [&](f32 t) { return Vec3{lean * t * t, height * t * (1.0f - 0.06f * t), 0}; };
    for (u32 i = 0; i <= kRings; ++i) {
        const f32 t = static_cast<f32>(i) / kRings, r = lerp(0.2f, 0.1f, t) + 0.14f * exp(-t * 14.0f) + (i % 2 ? 0.014f : -0.008f);
        const Vec3 at = spine(t) - Vec3{0, i == 0 ? 0.5f : 0.0f, 0};
        for (u32 k = 0; k <= kAround; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k) / kAround;
            part.positions.push(at + Vec3{cos(a) * r, 0, sin(a) * r});
            part.uvs.push({static_cast<f32>(k) / kAround, t * 6.0f});
        }
    }
    for (u32 i = 0; i < kRings; ++i) {
        for (u32 k = 0; k < kAround; ++k) {
            const u32 a = i * (kAround + 1) + k, b = a + kAround + 1;
            part.indices.pushAll(a, b, b + 1, a, b + 1, a + 1);
        }
    }
    finish(0);
    // Fronds: a rib that falls over, with leaves to both sides that hang from it
    const Vec3 crown = spine(1.0f);
    const u32 fronds = 13 + random.nextU32() % 4;
    for (u32 f = 0; f < fronds; ++f) {
        const f32 a = kTwoPi * (static_cast<f32>(f) + 0.5f * random.nextFloat()) / static_cast<f32>(fronds) * 1.6f, up = lerp(1.15f, -0.2f, static_cast<f32>(f) / static_cast<f32>(fronds)) + 0.25f * random.nextFloat();
        const f32 size = 2.5f + 0.8f * random.nextFloat();
        const Vec3 out{cos(a), 0, sin(a)}, aside{-sin(a), 0, cos(a)};
        constexpr u32 kLeaves = 15;
        Vec3 at = crown, before = crown;
        f32 slope = up;
        for (u32 i = 0; i < kLeaves; ++i) {
            const f32 t = static_cast<f32>(i + 1) / kLeaves;
            slope -= 2.1f / kLeaves * (0.6f + t);
            const Vec3 way = out * cos(slope) + Vec3{0, sin(slope), 0}, over = cross(aside, way);
            before = at, at += way * (size / kLeaves);
            const f32 wide = 0.95f * sin(kPi * pow(t * 0.94f + 0.03f, 0.75f)) + 0.05f;
            for (u32 side = 0; side < 2; ++side) {
                const Vec3 away = aside * (side ? 1.0f : -1.0f);
                const Vec3 tip = at + (away * 0.82f + way * 0.45f - Vec3{0, 0.32f + 0.25f * t, 0}) * wide;
                const Vec3 middle = nt::lerp(before, tip, 0.5f) + over * (0.06f * wide);
                const u32 base = part.vertexCount();
                const Vec3 corners[] = {before, at, nt::lerp(at, tip, 0.55f) + over * (0.05f * wide), tip, middle};
                for (const Vec3 c : corners) part.positions.push(c), part.uvs.push({t, static_cast<f32>(side)});
                part.indices.pushAll(base, base + 1, base + 2, base, base + 2, base + 4, base + 4, base + 2, base + 3);
            }
        }
    }
    finish(1);
    for (u32 i = 0; i < 5; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 5.0f;
        geometry::Mesh nut = geometry::makeUvSphere(0.11f, 8, 6).toMesh();
        nut.submeshes.push(geometry::Submesh{0, nut.indices.size(), 2});
        palm.append(nut, Mat4::translation(crown + Vec3{cos(a) * 0.16f, -0.14f, sin(a) * 0.16f}));
    }
    return palm;
}

} // namespace nt::packs::nature
