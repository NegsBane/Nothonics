#include <Nothonics/Packs/Medieval/Arms.h>

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::medieval {

using characters::Fighter;
using characters::Shield;

namespace {
void triangle(geometry::Mesh& mesh, Vec3 a, Vec3 b, Vec3 c) {
    const u32 first = mesh.positions.size();
    mesh.positions.pushAll(a, b, c);
    mesh.indices.pushAll(first, first + 1, first + 2);
}
} // namespace

Fighter::Gear makeSwordAndShield(runtime::Engine& engine) {
    render::Scene& scene = engine.scene();
    Fighter::Gear gear;
    const auto part = [](geometry::Mesh& all, geometry::Mesh piece, u32 material, const Mat4& where) {
        piece.submeshes.clear();
        piece.submeshes.push(geometry::Submesh{0, piece.indices.size(), material});
        all.append(piece, where);
    };
    // The grip is at the origin, and the blade along -z with its edges up and down.
    geometry::Mesh sword, blade;
    const f32 along[] = {-0.1f, -0.7f, -0.1f - Fighter::kBlade + 0.02f}, wide[] = {0.025f, 0.019f, 0.0f};
    for (u32 i = 0; i < 2; ++i) {
        const Vec3 near[] = {{0, wide[i], along[i]}, {0.0045f, 0, along[i]}, {0, -wide[i], along[i]}, {-0.0045f, 0, along[i]}};
        const f32 thin = i ? 0.0f : 0.0035f;
        const Vec3 far[] = {{0, wide[i + 1], along[i + 1]}, {thin, 0, along[i + 1]}, {0, -wide[i + 1], along[i + 1]}, {-thin, 0, along[i + 1]}};
        for (u32 k = 0; k < 4; ++k) {
            const u32 n = (k + 1) % 4;
            triangle(blade, near[k], far[k], near[n]);
            if (i == 0) triangle(blade, near[n], far[k], far[n]);
        }
    }
    geometry::generateFlatNormals(blade);
    part(sword, blade, 0, Mat4::identity());
    const Mat4 lying = Mat4::fromMat3(Mat3::rotationX(kPi * 0.5f));
    part(sword, geometry::makeCube({0.022f, 0.2f, 0.022f}).toMesh(0.6f), 1, Mat4::translation({0, 0, -0.092f}));
    part(sword, geometry::makeCylinder(0.014f, 0.17f, 16).toMesh(0.6f), 2, Mat4::translation({0, 0, 0.0f}) * lying);
    part(sword, geometry::makeUvSphere(0.024f, 16, 10).toMesh(), 1, Mat4::translation({0, 0, 0.1f}));
    gear.sword = scene.addMesh(sword);

    // The shield: slightly domed, with a rim, a boss over the fist and a painted cross. It faces -z.
    geometry::Mesh shield;
    constexpr u32 kSides = 40, kRings = 5;
    const auto dome = [](f32 r) { return -Shield::kThickness * 0.5f + 0.045f * (r / Shield::kRadius) * (r / Shield::kRadius); };
    geometry::Mesh faces[3]; // two colors in front, wood behind
    for (u32 ring = 0; ring < kRings; ++ring) {
        const f32 r0 = 0.3f * static_cast<f32>(ring) / static_cast<f32>(kRings), r1 = 0.3f * static_cast<f32>(ring + 1) / static_cast<f32>(kRings);
        for (u32 s = 0; s < kSides; ++s) {
            const f32 a0 = kTwoPi * static_cast<f32>(s) / static_cast<f32>(kSides), a1 = kTwoPi * static_cast<f32>(s + 1) / static_cast<f32>(kSides);
            const auto at = [&](f32 r, f32 a, f32 back) { return Vec3{cos(a) * r, sin(a) * r, dome(r) + back}; };
            geometry::Mesh& front = faces[(s / 10) % 2];
            triangle(front, at(r0, a0, 0), at(r1, a1, 0), at(r1, a0, 0));
            if (ring > 0) triangle(front, at(r0, a0, 0), at(r0, a1, 0), at(r1, a1, 0));
            triangle(faces[2], at(r0, a0, 0.012f), at(r1, a0, 0.012f), at(r1, a1, 0.012f));
            if (ring > 0) triangle(faces[2], at(r0, a0, 0.012f), at(r1, a1, 0.012f), at(r0, a1, 0.012f));
        }
    }
    for (u32 i = 0; i < 3; ++i) {
        geometry::generateNormals(faces[i]);
        part(shield, move(faces[i]), i, Mat4::identity());
    }
    part(shield, geometry::makeTorus(0.302f, 0.011f, 48, 10).toMesh(), 3, Mat4::translation({0, 0, dome(0.3f) + 0.006f}) * lying);
    part(shield, geometry::makeUvSphere(0.075f, 24, 14).toMesh(), 3, Mat4::translation({0, 0, dome(0) + 0.012f}) * Mat4::scale({1, 1, 0.62f}));
    part(shield, geometry::makeCube({0.02f, 0.28f, 0.014f}).toMesh(0.6f), 2, Mat4::translation({0, 0, 0.034f}));
    gear.shield = scene.addMesh(shield);

    const auto material = [&](u32 color, f32 roughness, f32 metallic) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color);
        desc.roughness = roughness;
        desc.metallic = metallic;
        return scene.addMaterial(desc);
    };
    gear.steel = material(0xD5D9DE, 0.18f, 1.0f);
    gear.iron = material(0xB08D4F, 0.35f, 1.0f);
    gear.grip = material(0x3B2417, 0.7f, 0.0f);
    gear.wood = material(0x7A5A3A, 0.8f, 0.0f);
    return gear;
}

void makeKnight(runtime::Engine& engine, Knight who, characters::PersonKit& kit) {
    // Skin, hair, eyes, shirt, trousers, leather, metal, cloth. 0: the usual one
    static constexpr u32 kColors[][8] = {
        {0, 0x2A1B12, 0, 0x3C4654, 0x34373E, 0, 0xB9BEC6, 0x2456A6},
        {0xA8714E, 0x151210, 0, 0x4A3A34, 0x2E2A2A, 0, 0x8E8A86, 0xA32A22},
        {0, 0x2A1B12, 0, 0x3C3A46, 0x34373E, 0, 0xC4C8CE, 0x7A1F22},
        {0, 0, 0, 0x2B3A55, 0x23262C, 0x1C1410, 0, 0xB08A2E},
    };
    static constexpr f32 kBuild[] = {1.0f, 1.06f, 1.03f, 1.06f};
    const u32 i = static_cast<u32>(who);
    kit.make(engine, {.armor = true, .fists = who != Knight::Watchman, .build = kBuild[i]}, kColors[i]);
}

characters::FolkLook knightLook(Knight who) {
    using Look = characters::FolkLook;
    // Skin, hair, trousers, steel
    static constexpr u32 kColors[][4] = {{0xF1C7A5, 0x2A1B12, 0x34373E, 0xB9BEC6}, {0xA8714E, 0x151210, 0x2E2A2A, 0x8E8A86}, {0xF1C7A5, 0x2A1B12, 0x34373E, 0xC4C8CE}, {0xE8BE9A, 0x4A3020, 0x23262C, 0xA9B1BA}};
    static constexpr f32 kBuild[] = {1.0f, 1.06f, 1.03f, 1.06f};
    const u32 i = static_cast<u32>(who);
    Look look;
    look.kin = Look::Kin::Human;
    look.skin = kColors[i][0], look.hairColor = look.beardColor = kColors[i][1], look.legs = kColors[i][2], look.plates = kColors[i][3];
    look.main = look.hatTrim = knightColor(who), look.trim = 0xD8CDB6; // the cloth over the mail has their color
    look.width = kBuild[i], look.fists = who != Knight::Watchman;
    look.garment = Look::Garment::Armor, look.headgear = who == Knight::Watchman ? Look::Headgear::KettleHat : Look::Headgear::Helmet;
    look.legPlates = Look::LegPlates::Greaves, look.handwear = Look::Handwear::Gauntlets, look.footwear = Look::Footwear::Sabatons;
    look.beard = who == Knight::Red ? Look::Beard::Small : Look::Beard::None;
    return look;
}

u32 knightColor(Knight who) {
    static constexpr u32 kColors[] = {0x2456A6, 0xA32A22, 0x7A1F22, 0xB08A2E};
    return kColors[static_cast<u32>(who)];
}

geometry::Mesh makeSpikedBall(f32 radius) {
    geometry::Mesh mesh = geometry::makeIcoSphere(radius * 0.78f, 2).toMesh();
    const geometry::Mesh ends = geometry::makeIcoSphere(1.0f, 1).toMesh();
    Array<Vec3> done;
    geometry::Mesh spikes;
    for (const Vec3 at : ends.positions) {
        const Vec3 d = normalize(at);
        bool twice = false;
        for (const Vec3 other : done) twice = twice || dot(other, d) > 0.99f;
        if (twice) continue;
        done.push(d);
        const Vec3 u = normalize(abs(d.y) < 0.9f ? cross(d, Vec3{0, 1, 0}) : cross(d, Vec3{1, 0, 0})) * (radius * 0.17f), v = cross(d, u);
        const Vec3 base = d * (radius * 0.7f), tip = d * (radius * 1.12f);
        const Vec3 corners[] = {base + u, base + v, base - u, base - v};
        for (u32 i = 0; i < 4; ++i) triangle(spikes, corners[i], corners[(i + 1) % 4], tip);
    }
    geometry::generateFlatNormals(spikes);
    mesh.append(spikes, Mat4::identity());
    return mesh;
}

} // namespace nt::packs::medieval
