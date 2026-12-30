#include <Nothonics/Packs/Seafaring/Sailors.h>

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::packs::seafaring {

using namespace runtime;
using characters::HumanoidLook;
using characters::PersonKit;
using geometry::Mesh;

namespace {

constexpr Vec3 kUp{0, 1, 0};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }

void add(Mesh& out, Mesh part, u32 material, const Mat4& at = Mat4::identity()) {
    part.submeshes.clear();
    part.submeshes.push({0, part.indices.size(), material});
    out.append(part, at);
}
void add(Mesh& out, const geometry::EditableMesh& part, u32 material, const Mat4& at = Mat4::identity()) { add(out, part.toMesh(0.7f), material, at); }

// A tube along a path; closed when it ends where it begins.
Mesh tube(Span<const Vec3> path, f32 radius, bool closed = false) {
    constexpr u32 kAround = 7;
    Mesh mesh;
    const u32 count = static_cast<u32>(path.size());
    for (u32 i = 0; i < count + (closed ? 1 : 0); ++i) {
        const Vec3 at = path[i % count], next = path[closed ? (i + 1) % count : min(i + 1, count - 1)], last = path[closed ? (i + count - 1) % count : i > 0 ? i - 1 : 0];
        const Vec3 way = normalize(next - last), u = normalize(cross(way, abs(way.y) < 0.95f ? kUp : Vec3{1, 0, 0})), v = cross(way, u);
        for (u32 k = 0; k <= kAround; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k) / kAround;
            const Vec3 n = u * cos(a) + v * sin(a);
            mesh.positions.push(at + n * radius), mesh.normals.push(n), mesh.uvs.push({static_cast<f32>(k) / kAround, static_cast<f32>(i)});
        }
    }
    for (u32 i = 0; i + 1 < count + (closed ? 1 : 0); ++i) {
        for (u32 k = 0; k < kAround; ++k) {
            const u32 a = i * (kAround + 1) + k, b = a + kAround + 1;
            mesh.indices.pushAll(a, a + 1, b + 1, a, b + 1, b);
        }
    }
    return mesh;
}

// A hat whose brim is turned up on three sides, around the middle of the head. Materials: felt, trim, feather, bone.
Mesh makeTricorn(bool skull) {
    Mesh hat;
    constexpr u32 kAround = 60;
    constexpr f32 kTurn = 0.0f; // one corner is at the back: the front is flat, with room for a badge
    const auto corner = [](f32 a) { return pow(0.5f + 0.5f * cos(3.0f * (a - kTurn)), 1.5f); };
    // The crown sits on the head, which is longer than wide
    Mesh felt;
    struct Ring {
        f32 r, y;
    };
    const Ring crown[] = {{0.0f, 0.118f}, {0.035f, 0.116f}, {0.065f, 0.105f}, {0.083f, 0.08f}, {0.09f, 0.04f}, {0.0935f, 0.0f}};
    const u32 kCrown = 6;
    const auto grid = [&](u32 rings, auto&& at) {
        const u32 base = felt.vertexCount();
        for (u32 r = 0; r < rings; ++r) {
            for (u32 k = 0; k <= kAround; ++k) {
                const f32 a = kTwoPi * static_cast<f32>(k) / kAround;
                felt.positions.push(at(r, a)), felt.uvs.push({static_cast<f32>(k) / kAround, static_cast<f32>(r) / static_cast<f32>(rings)});
            }
        }
        for (u32 r = 0; r + 1 < rings; ++r) {
            for (u32 k = 0; k < kAround; ++k) {
                const u32 a = base + r * (kAround + 1) + k, b = a + kAround + 1;
                felt.indices.pushAll(a, b, b + 1, a, b + 1, a + 1);
            }
        }
    };
    grid(kCrown, [&](u32 r, f32 a) { return Vec3{sin(a) * crown[r].r, crown[r].y, cos(a) * crown[r].r * 1.12f}; });
    // The brim goes out, and then up: steeply between the corners
    const auto brim = [&](f32 t, f32 a) {
        const f32 k = corner(a), out = lerp(0.034f, 0.135f, k) * sin(min(t * 1.35f, 1.0f) * kHalfPi) + 0.012f * t * (1.0f - k), up = lerp(0.125f, 0.045f, k) * pow(t, lerp(1.25f, 1.9f, k)) - 0.012f * sin(kPi * t);
        const f32 r = 0.0935f + out;
        return Vec3{sin(a) * r, up, cos(a) * r * (1.0f + 0.12f * (1.0f - t))};
    };
    constexpr u32 kBrim = 8;
    grid(kBrim, [&](u32 r, f32 a) { return brim(static_cast<f32>(r) / (kBrim - 1), a); });
    geometry::generateNormals(felt, 1.2f);
    add(hat, move(felt), 0);
    Vec3 edge[kAround], band[kAround];
    for (u32 k = 0; k < kAround; ++k) {
        const f32 a = kTwoPi * static_cast<f32>(k) / kAround;
        edge[k] = brim(1.0f, a), band[k] = {sin(a) * 0.0945f, 0.022f, cos(a) * 0.106f};
    }
    add(hat, tube(edge, 0.0065f, true), 1);
    add(hat, tube(band, 0.007f, true), 1);
    if (skull) {
        // On the front, which is turned up
        const Vec3 at = brim(0.62f, kPi) + Vec3{0, 0.004f, -0.006f};
        const Mat4 turned = Mat4::translation(at) * Transform{{}, about({1, 0, 0}, -0.22f), Vec3{1.0f}}.toMat4();
        add(hat, geometry::makeUvSphere(1.0f, 14, 10), 3, turned * Mat4::translation({0, 0.012f, 0}) * Mat4::scale({0.0235f, 0.023f, 0.01f}));
        add(hat, geometry::makeCube({0.024f, 0.018f, 0.012f}), 3, turned * Mat4::translation({0, -0.013f, 0}));
        for (u32 side = 0; side < 2; ++side) {
            const f32 s = side ? 1.0f : -1.0f;
            add(hat, geometry::makeUvSphere(1.0f, 8, 6), 0, turned * Mat4::translation({s * 0.0095f, 0.009f, -0.0085f}) * Mat4::scale({0.0068f, 0.0068f, 0.0035f}));
            const Vec3 bone[] = {{-s * 0.042f, -0.045f, 0.002f}, {s * 0.042f, -0.014f, 0.002f}};
            add(hat, tube(bone, 0.0045f), 3, turned);
            for (const Vec3 end : bone) add(hat, geometry::makeUvSphere(0.0075f, 8, 6), 3, turned * Mat4::translation(end));
        }
    }
    // A feather that is stuck in the left side and waves to the back
    Mesh feather;
    constexpr u32 kSteps = 14;
    for (u32 i = 0; i <= kSteps; ++i) {
        const f32 t = static_cast<f32>(i) / kSteps;
        const Vec3 spine = Vec3{-0.098f - 0.03f * t, 0.055f + 0.2f * sin(t * 2.0f), 0.0f + 0.3f * t * t + 0.05f * t};
        const f32 wide = 0.042f * pow(sin(kPi * min(t * 0.93f + 0.05f, 1.0f)), 0.6f) * (i % 2 ? 1.0f : 0.9f);
        const Vec3 way = normalize(Vec3{-0.03f, 0.4f * cos(t * 2.0f), 0.6f * t + 0.05f}), over = normalize(cross(way, Vec3{1, 0, 0}));
        feather.positions.push(spine + over * wide - Vec3{0.012f, 0, 0}), feather.positions.push(spine), feather.positions.push(spine - over * wide - Vec3{0.012f, 0, 0});
        for (u32 k = 0; k < 3; ++k) feather.uvs.push({static_cast<f32>(k) * 0.5f, t});
    }
    for (u32 i = 0; i < kSteps; ++i) {
        for (u32 k = 0; k < 2; ++k) {
            const u32 a = i * 3 + k;
            feather.indices.pushAll(a, a + 1, a + 4, a, a + 4, a + 3);
        }
    }
    geometry::generateNormals(feather);
    add(hat, move(feather), 2);
    return hat;
}

// Over the left eye, tied around the head
Mesh makePatch() {
    Mesh patch;
    add(patch, geometry::makeUvSphere(1.0f, 14, 8), 0, Mat4::translation({-0.031f, 0.101f, -0.0875f}) * Transform{{}, about(kUp, 0.3f), Vec3{1.0f}}.toMat4() * Mat4::scale({0.0215f, 0.0175f, 0.0065f}));
    Vec3 strap[40];
    for (u32 i = 0; i < 40; ++i) {
        const f32 a = kTwoPi * static_cast<f32>(i) / 40.0f;
        strap[i] = {sin(a) * 0.0775f, 0.118f - 0.016f * cos(a) - 0.014f * sin(a) * -1.0f, 0.008f - cos(a) * 0.0965f};
    }
    add(patch, tube(strap, 0.0035f, true), 0);
    return patch;
}

// In its sheath at the left hip, edge down, with a guard around the hand. Materials: leather, gold, grip.
Mesh makeCutlass() {
    Mesh sword;
    Mesh sheath;
    constexpr u32 kSteps = 12;
    for (u32 i = 0; i <= kSteps; ++i) {
        const f32 t = static_cast<f32>(i) / kSteps, wide = 0.024f * (t > 0.85f ? 1.0f - 0.75f * (t - 0.85f) / 0.15f : 1.0f);
        const Vec3 at{0, 0.09f * t * t * -1.0f + 0.045f * t, 0.62f * t};
        const Vec3 corners[] = {at + Vec3{0, wide, 0}, at + Vec3{0.011f, 0, 0}, at - Vec3{0, wide, 0}, at - Vec3{0.011f, 0, 0}};
        for (u32 k = 0; k < 4; ++k) sheath.positions.push(corners[k]), sheath.uvs.push({static_cast<f32>(k) * 0.25f, t});
    }
    for (u32 i = 0; i < kSteps; ++i) {
        for (u32 k = 0; k < 4; ++k) {
            const u32 a = i * 4 + k, b = i * 4 + (k + 1) % 4;
            sheath.indices.pushAll(a, a + 4, b + 4, a, b + 4, b);
        }
    }
    geometry::generateNormals(sheath, 0.5f);
    add(sword, move(sheath), 0);
    const f32 rings[] = {0.02f, 0.2f, 0.6f};
    for (const f32 z : rings) {
        const f32 t = z / 0.62f;
        add(sword, geometry::makeCube({0.03f, 0.056f, 0.022f}), 1, Mat4::translation({0, -0.09f * t * t + 0.045f * t, z}));
    }
    const Vec3 grip[] = {{0, 0, -0.005f}, {0, 0.002f, -0.06f}, {0, -0.004f, -0.115f}};
    add(sword, tube(grip, 0.0135f), 2);
    add(sword, geometry::makeUvSphere(0.019f, 12, 8), 1, Mat4::translation({0, -0.006f, -0.128f}));
    add(sword, geometry::makeUvSphere(1.0f, 16, 8), 1, Mat4::translation({0, -0.012f, -0.012f}) * Mat4::scale({0.034f, 0.05f, 0.012f}));
    Vec3 guard[9];
    for (u32 i = 0; i < 9; ++i) {
        const f32 a = kPi * static_cast<f32>(i) / 8.0f;
        guard[i] = {0, -0.02f - 0.042f * sin(a), -0.012f - 0.112f * (1.0f - cos(a)) * 0.5f};
    }
    add(sword, tube(guard, 0.0055f), 1);
    return sword;
}

// In the sash: barrel down, grip up and to the right. Materials: wood, brass, iron
Mesh makePistol() {
    Mesh pistol;
    const Vec3 barrel[] = {{0, 0, 0}, {0, -0.2f, 0}};
    add(pistol, tube(barrel, 0.0105f), 2);
    const Vec3 stock[] = {{0, -0.1f, 0.012f}, {0, 0.0f, 0.012f}, {0.01f, 0.045f, 0.01f}, {0.035f, 0.085f, 0.006f}, {0.066f, 0.108f, 0.002f}};
    add(pistol, tube(stock, 0.0155f), 0);
    add(pistol, geometry::makeUvSphere(0.021f, 12, 8), 1, Mat4::translation({0.072f, 0.112f, 0.0f}));
    add(pistol, geometry::makeCube({0.012f, 0.045f, 0.012f}), 1, Mat4::translation({0.014f, 0.02f, -0.006f}));
    const Vec3 cock[] = {{0.016f, 0.03f, -0.01f}, {0.0f, 0.052f, -0.018f}, {-0.012f, 0.048f, -0.016f}};
    add(pistol, tube(cock, 0.005f), 2);
    return pistol;
}

// A scarf tied over the hair, with a knot and two ends at the back
Mesh makeScarf() {
    Mesh scarf, cap;
    constexpr u32 kAround = 28, kRings = 8;
    for (u32 r = 0; r <= kRings; ++r) {
        const f32 t = static_cast<f32>(r) / kRings * 1.72f;
        for (u32 k = 0; k <= kAround; ++k) {
            const f32 a = kTwoPi * static_cast<f32>(k) / kAround, fold = 1.0f + 0.012f * sin(a * 9.0f) * t;
            cap.positions.push({sin(a) * sin(t) * 0.0845f * fold, 0.128f + cos(t) * 0.098f - 0.012f * cos(a) * t, 0.01f + cos(a) * sin(t) * 0.102f * fold});
            cap.uvs.push({static_cast<f32>(k) / kAround, t});
        }
    }
    for (u32 r = 0; r < kRings; ++r) {
        for (u32 k = 0; k < kAround; ++k) {
            const u32 a = r * (kAround + 1) + k, b = a + kAround + 1;
            cap.indices.pushAll(a, b, b + 1, a, b + 1, a + 1);
        }
    }
    geometry::generateNormals(cap, 2.0f);
    add(scarf, move(cap), 0);
    add(scarf, geometry::makeUvSphere(1.0f, 10, 8), 0, Mat4::translation({0, 0.1f, 0.115f}) * Mat4::scale({0.02f, 0.016f, 0.014f}));
    for (u32 side = 0; side < 2; ++side) {
        const f32 s = side ? 1.0f : -1.0f;
        const Vec3 end[] = {{0, 0.1f, 0.115f}, {s * 0.02f, 0.06f, 0.128f}, {s * 0.032f, 0.0f, 0.118f}, {s * 0.03f, -0.05f, 0.122f}};
        add(scarf, tube(end, 0.0095f), 0);
    }
    return scarf;
}

} // namespace

void makeSailor(Engine& engine, Sailor who, PersonKit& kit) {
    // Skin, hair, eyes, shirt, trousers, leather, metal, cloth, trim, sash. 0: the usual one
    static constexpr u32 kColors[][10] = {
        {0xB9805A, 0x17110E, 0, 0xD8CDB6, 0x2C2A2E, 0x2A1B12, 0, 0x5E1418, 0xD4A33C, 0x1C1A1D},
        {0, 0x4A3320, 0, 0xE6E0D2, 0xD8D2C2, 0x1C1714, 0, 0x1E3563, 0xDDB04A, 0xE6E0D2},
        {0xC08A62, 0x3A2618, 0, 0xCFC6B0, 0x5A6672, 0x3A2A1C, 0, 0x2C4468, 0, 0xA23A2C},
    };
    const u32 index = static_cast<u32>(who);
    HumanoidLook look;
    look.coat = who != Sailor::Deckhand, look.beard = who == Sailor::Pirate, look.longHair = who == Sailor::Pirate;
    look.build = who == Sailor::Pirate ? 1.05f : 1.0f;
    kit.make(engine, look, kColors[index]);
    addSailorGear(engine, who, kit);
    if (who != Sailor::Deckhand || engine.headless()) return;
    render::MaterialDesc cloth;
    cloth.baseColor = colorFromHex(0xA23A2C), cloth.roughness = 0.9f, cloth.doubleSided = true;
    PersonKit::Extra& scarf = kit.extras.emplace();
    scarf.joint = characters::kHead, scarf.mesh = engine.scene().addMesh(makeScarf()), scarf.materials.push(engine.scene().addMaterial(cloth));
}

characters::FolkLook sailorLook(Sailor who) {
    using Look = characters::FolkLook;
    Look look;
    look.kin = Look::Kin::Human;
    switch (who) {
        case Sailor::Pirate:
            look.skin = 0xB9805A, look.hair = Look::Hair::Long, look.hairColor = look.beardColor = 0x17110E, look.beard = Look::Beard::Full, look.width = 1.05f;
            look.garment = Look::Garment::Coat, look.main = 0x5E1418, look.trim = 0xD4A33C, look.legs = 0x2C2A2E, look.boots = 0x2A1B12, look.belt = 0x1C1A1D;
            break;
        case Sailor::Officer:
            look.hairColor = 0x4A3320, look.garment = Look::Garment::Coat, look.main = 0x1E3563, look.trim = 0xDDB04A, look.legs = 0xD8D2C2, look.boots = 0x1C1714, look.belt = 0xE6E0D2;
            break;
        case Sailor::Deckhand:
            look.skin = 0xC08A62, look.hairColor = 0x3A2618, look.garment = Look::Garment::Tunic, look.main = 0xCFC6B0, look.trim = 0xA23A2C, look.legs = 0x5A6672, look.boots = 0x3A2A1C, look.belt = 0xA23A2C;
            look.headgear = Look::Headgear::Scarf, look.hat = 0xA23A2C, look.footwear = Look::Footwear::Bare;
            break;
    }
    return look;
}

void addSailorGear(Engine& engine, Sailor who, PersonKit& kit) {
    kit.extras.clear();
    if (engine.headless() || who == Sailor::Deckhand) return;
    render::Scene& scene = engine.scene();
    const auto paint = [&](u32 color, f32 roughness, f32 metallic = 0.0f, bool both = false) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color), desc.roughness = roughness, desc.metallic = metallic, desc.doubleSided = both;
        return scene.addMaterial(desc);
    };
    const render::MaterialId gold = paint(0xD4A33C, 0.32f, 1.0f), leather = paint(0x241812, 0.6f), iron = paint(0x55585E, 0.35f, 1.0f), wood = paint(0x5B3620, 0.5f);
    const auto wear = [&](characters::Joint joint, const Mesh& mesh, Vec3 at, Quat turned = {}) -> PersonKit::Extra& {
        PersonKit::Extra& extra = kit.extras.emplace();
        extra.joint = joint, extra.mesh = scene.addMesh(mesh), extra.offset = Transform{at, turned, Vec3{1.0f}};
        return extra;
    };
    const bool pirate = who == Sailor::Pirate;
    wear(characters::kHead, makeTricorn(pirate), {0, 0.148f, 0.006f}, about({1, 0, 0}, 0.1f)).materials.pushAll(paint(pirate ? 0x1B1716 : 0x18203A, 0.85f, 0.0f, true), gold, paint(pirate ? 0xA81E22 : 0xE8E4DA, 0.8f, 0.0f, true), paint(0xE2DAC4, 0.6f));
    wear(characters::kHips, makeCutlass(), {-0.2f, 0.06f, -0.03f}, about(kUp, -0.12f) * about({1, 0, 0}, 0.75f)).materials.pushAll(leather, gold, wood);
    if (!pirate) return;
    wear(characters::kHead, makePatch(), {}).materials.push(leather);
    wear(characters::kHips, makePistol(), {0.03f, 0.115f, -0.155f}, about({0, 0, 1}, -0.45f)).materials.pushAll(wood, gold, iron);
}

} // namespace nt::packs::seafaring
