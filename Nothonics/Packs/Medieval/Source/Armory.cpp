#include <Nothonics/Packs/Medieval/Armory.h>

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Medieval/Arms.h>

namespace nt::packs::medieval {

using characters::Arms;

namespace {
constexpr const char* kWeapons[] = {"fists", "sword", "greatsword", "axe", "mace", "hammer", "dagger", "spear", "staff", "leafstaff", "bow", "claws", "orb", "torch", "lute"};
constexpr const char* kOthers[] = {"none", "shield", "tome", "dagger", "torch"};
constexpr f32 kPiHalf = kPi * 0.5f;

// Materials of all: 0 steel, 1 wood, 2 leather, 3 gold, 4 magic
struct Smith {
    geometry::Mesh mesh;
    void add(geometry::Mesh piece, u32 material, const Mat4& where) {
        piece.submeshes.clear();
        piece.submeshes.push(geometry::Submesh{0, piece.indices.size(), material});
        mesh.append(piece, where);
    }
    // Along -z, from there to there
    void rod(f32 from, f32 to, f32 radius, u32 material) { add(geometry::makeCylinder(radius, abs(to - from), 14).toMesh(0.6f), material, Mat4::translation({0, 0, -0.5f * (from + to)}) * Mat4::fromMat3(Mat3::rotationX(kPiHalf))); }
    void ball(Vec3 at, f32 radius, u32 material, Vec3 scale = Vec3{1.0f}) { add(geometry::makeUvSphere(radius, 16, 10).toMesh(), material, Mat4::translation(at) * Mat4::scale(scale)); }
    void box(Vec3 at, Vec3 size, u32 material, f32 tilt = 0.0f) { add(geometry::makeCube(size).toMesh(0.6f), material, Mat4::translation(at) * Mat4::fromMat3(Mat3::rotationX(tilt))); }
    // Flat, with edges: points (along, up) around it, thick in the middle
    void blade(Span<const Vec2> outline, f32 thick, u32 material) {
        geometry::Mesh piece;
        Vec2 middle{};
        for (const Vec2 p : outline) middle += p;
        middle = middle / static_cast<f32>(outline.size());
        const u32 count = static_cast<u32>(outline.size());
        for (u32 i = 0; i < count; ++i) {
            const Vec2 a = outline[i], b = outline[(i + 1) % count];
            for (u32 side = 0; side < 2; ++side) {
                const f32 x = side ? thick : -thick;
                const u32 first = piece.positions.size();
                const Vec3 pa{0, a.y, -a.x}, pb{0, b.y, -b.x}, pm{x, middle.y, -middle.x};
                const bool turn = cross(pb - pa, pm - pa).x * x < 0.0f;
                piece.positions.pushAll(turn ? pb : pa, turn ? pa : pb, pm);
                piece.indices.pushAll(first, first + 1, first + 2);
            }
        }
        geometry::generateFlatNormals(piece);
        add(move(piece), material, Mat4::identity());
    }
};
} // namespace

Weapon weaponNamed(StringView word) {
    for (u32 i = 0; i < static_cast<u32>(Weapon::Count); ++i) {
        if (word == kWeapons[i]) return static_cast<Weapon>(i);
    }
    return word == "flame" ? Weapon::Orb : Weapon::Fists;
}
OffHand offHandNamed(StringView word) {
    for (u32 i = 0; i < 5; ++i) {
        if (word == kOthers[i]) return static_cast<OffHand>(i);
    }
    return OffHand::None;
}
bool shoots(Weapon weapon) { return weapon == Weapon::Bow || weapon == Weapon::Staff || weapon == Weapon::LeafStaff || weapon == Weapon::Orb; }

void Armory::create(runtime::Engine& engine, models::ModelLibrary* library) {
    m_engine = &engine, m_library = library;
    m_pieces.clear();
    for (Made& made : m_weapons) made = {};
    for (Made& made : m_others) made = {};
    m_paints.clear();
    if (engine.headless()) return;
    steel = color(0xD5D9DE, 0.2f, 1.0f), dark = color(0x4A4D55, 0.4f, 1.0f), wood = color(0x6B4A2E, 0.8f), leather = color(0x3B2417, 0.7f), gold = color(0xB08D4F, 0.35f, 1.0f);
    Smith smith;
    smith.rod(0.0f, 0.64f, 0.0045f, 1);
    const Vec2 head[] = {{0.62f, 0.0f}, {0.6f, 0.014f}, {0.7f, 0.0f}, {0.6f, -0.014f}};
    smith.blade(head, 0.004f, 0);
    for (u32 i = 0; i < 3; ++i) smith.add(geometry::makeCube({0.0015f, 0.034f, 0.09f}).toMesh(), 2, Mat4::fromMat3(Mat3::rotationZ(kTwoPi * static_cast<f32>(i) / 3.0f)) * Mat4::translation({0, 0.016f, -0.06f}));
    arrow = engine.scene().addMesh(smith.mesh, "Arrow");
}

render::MaterialId Armory::color(u32 srgb, f32 roughness, f32 metallic, f32 nits) {
    for (const Paint& paint : m_paints) {
        if (paint.srgb == srgb && paint.nits == nits + metallic) return paint.material;
    }
    render::MaterialDesc desc;
    desc.baseColor = colorFromHex(srgb), desc.roughness = roughness, desc.metallic = metallic;
    if (nits > 0.0f) desc.emissive = colorFromHex(srgb), desc.emissiveIntensity = nits;
    m_paints.push(Paint{srgb, nits + metallic, m_engine->scene().addMaterial(desc)});
    return m_paints.back().material;
}

render::MeshId Armory::meshOf(Weapon weapon) {
    Made& made = m_weapons[static_cast<u32>(weapon)];
    if (made.mesh != render::kInvalidMesh || weapon == Weapon::Fists) return made.mesh;
    Smith s;
    switch (weapon) {
    case Weapon::Sword:
    case Weapon::Greatsword: {
        const f32 l = weapon == Weapon::Sword ? 0.88f : 1.22f, w = weapon == Weapon::Sword ? 0.025f : 0.032f, g = weapon == Weapon::Sword ? 0.0f : 0.12f;
        const Vec2 blade[] = {{0.1f, w}, {l * 0.85f, w * 0.75f}, {l, 0}, {l * 0.85f, -w * 0.75f}, {0.1f, -w}};
        s.blade(blade, 0.0055f, 0), s.box({0, 0, -0.092f}, {0.024f, 0.2f + g, 0.024f}, 3), s.rod(-0.085f - g * 1.3f, 0.09f, 0.0145f, 2), s.ball({0, 0, 0.1f + g * 1.3f}, 0.025f, 3);
        break;
    }
    case Weapon::Dagger: {
        const Vec2 blade[] = {{0.07f, 0.018f}, {0.26f, 0.013f}, {0.34f, 0}, {0.26f, -0.013f}, {0.07f, -0.018f}};
        s.blade(blade, 0.0045f, 0), s.box({0, 0, -0.065f}, {0.02f, 0.1f, 0.018f}, 3), s.rod(-0.06f, 0.06f, 0.0125f, 2), s.ball({0, 0, 0.066f}, 0.017f, 3);
        break;
    }
    case Weapon::Axe: {
        s.rod(-0.18f, 0.72f, 0.017f, 1), s.rod(-0.08f, 0.1f, 0.0195f, 2);
        const Vec2 blade[] = {{0.56f, -0.02f}, {0.6f, -0.1f}, {0.48f, -0.2f}, {0.62f, -0.235f}, {0.77f, -0.19f}, {0.68f, -0.09f}, {0.69f, -0.02f}, {0.69f, 0.03f}, {0.56f, 0.03f}};
        s.blade(blade, 0.016f, 0);
        break;
    }
    case Weapon::Mace:
        s.rod(-0.16f, 0.62f, 0.016f, 1), s.rod(-0.08f, 0.1f, 0.0195f, 2), s.ball({0, 0, -0.66f}, 0.056f, 0);
        for (u32 i = 0; i < 7; ++i) s.add(geometry::makeCube({0.012f, 0.06f, 0.13f}).toMesh(0.6f), 0, Mat4::translation({0, 0, -0.66f}) * Mat4::fromMat3(Mat3::rotationZ(kTwoPi * static_cast<f32>(i) / 7.0f)) * Mat4::translation({0, 0.055f, 0}));
        break;
    case Weapon::Hammer: s.rod(-0.3f, 0.86f, 0.019f, 1), s.rod(-0.08f, 0.1f, 0.0215f, 2), s.box({0, 0, -0.86f}, {0.11f, 0.26f, 0.12f}, 0), s.box({0, 0, -0.86f}, {0.12f, 0.05f, 0.13f}, 3), s.ball({0, 0, -0.93f}, 0.03f, 3); break;
    case Weapon::Spear: {
        s.rod(-0.75f, 1.1f, 0.0155f, 1), s.rod(-0.08f, 0.1f, 0.0185f, 2);
        const Vec2 head[] = {{1.08f, 0.012f}, {1.15f, 0.034f}, {1.36f, 0}, {1.15f, -0.034f}, {1.08f, -0.012f}};
        s.blade(head, 0.01f, 0), s.rod(1.04f, 1.11f, 0.02f, 3);
        break;
    }
    case Weapon::Staff:
        s.rod(-0.75f, 0.8f, 0.017f, 1), s.rod(-0.08f, 0.1f, 0.02f, 2), s.rod(0.74f, 0.79f, 0.024f, 3), s.ball({0, 0, -0.88f}, 0.052f, 4);
        for (u32 i = 0; i < 4; ++i) s.add(geometry::makeCube({0.012f, 0.012f, 0.15f}).toMesh(), 3, Mat4::fromMat3(Mat3::rotationZ(kPiHalf * static_cast<f32>(i))) * Mat4::translation({0, 0.05f, -0.85f}) * Mat4::fromMat3(Mat3::rotationX(0.12f)));
        break;
    case Weapon::LeafStaff:
        s.rod(-0.75f, 0.85f, 0.018f, 1), s.ball({0, 0.01f, 0.2f}, 0.026f, 1), s.ball({0.01f, 0, -0.45f}, 0.027f, 1);
        for (u32 i = 0; i < 9; ++i) s.add(geometry::makeUvSphere(0.05f, 10, 6).toMesh(), 4, Mat4::translation({0.07f * sin(static_cast<f32>(i) * 2.4f), 0.07f * cos(static_cast<f32>(i) * 2.4f), -0.8f - 0.025f * static_cast<f32>(i)}) * Mat4::fromMat3(Mat3::rotationZ(static_cast<f32>(i) * 2.4f)) * Mat4::scale({0.5f, 1.0f, 0.25f}));
        break;
    case Weapon::Bow: { // limbs up and down along z, and the string towards +y
        const auto at = [](f32 t) { return Vec3{0, 0.02f + 0.2f * t * t - 0.09f * t * t * t * t, 0.62f * t}; };
        for (i32 i = -10; i < 10; ++i) {
            const Vec3 a = at(static_cast<f32>(i) / 10.0f), b = at(static_cast<f32>(i + 1) / 10.0f);
            const f32 thick = 0.0155f - 0.0085f * abs(static_cast<f32>(i) + 0.5f) / 10.0f;
            s.add(geometry::makeCylinder(thick, length(b - a) * 1.12f, 10).toMesh(), 1, Mat4::translation((a + b) * 0.5f) * Mat4::fromMat3(Quat::fromTo({0, 1, 0}, normalize(b - a)).toMat3()));
        }
        s.add(geometry::makeCylinder(0.0026f, 1.24f, 6).toMesh(), 3, Mat4::translation({0, at(1.0f).y, 0}) * Mat4::fromMat3(Mat3::rotationX(kPiHalf)));
        s.rod(-0.07f, 0.07f, 0.0195f, 2);
        break;
    }
    case Weapon::Claws:
        for (u32 i = 0; i < 3; ++i) {
            const Vec2 claw[] = {{0.04f, 0.012f}, {0.2f, -0.012f}, {0.06f, -0.01f}};
            Smith one;
            one.blade(claw, 0.005f, 0);
            s.mesh.append(one.mesh, Mat4::translation({(static_cast<f32>(i) - 1.0f) * 0.026f, -0.01f, 0}));
        }
        break;
    case Weapon::Orb: s.ball({0, 0.03f, -0.1f}, 0.06f, 4), s.rod(-0.05f, 0.05f, 0.018f, 3); break;
    case Weapon::Torch: s.rod(-0.18f, 0.32f, 0.02f, 1), s.rod(0.28f, 0.4f, 0.034f, 2), s.ball({0, 0, -0.44f}, 0.045f, 4, {1, 1, 1.5f}); break;
    case Weapon::Lute: s.rod(-0.1f, 0.5f, 0.018f, 1), s.ball({0, 0, 0.26f}, 0.17f, 1, {0.42f, 0.9f, 1.15f}), s.box({0, 0, -0.52f}, {0.02f, 0.07f, 0.12f}, 2), s.ball({-0.045f, 0, 0.24f}, 0.045f, 2, {0.7f, 1, 1}); break;
    case Weapon::Fists:
    case Weapon::Count: break;
    }
    return made.mesh = m_engine->scene().addMesh(s.mesh, "Arms");
}

render::MeshId Armory::meshOf(OffHand other) {
    if (other == OffHand::None) return render::kInvalidMesh;
    if (other == OffHand::Dagger) return meshOf(Weapon::Dagger);
    if (other == OffHand::Torch) return meshOf(Weapon::Torch);
    Made& made = m_others[static_cast<u32>(other)];
    if (made.mesh != render::kInvalidMesh) return made.mesh;
    if (other == OffHand::Shield) return made.mesh = makeSwordAndShield(*m_engine).shield;
    Smith s; // a book, open enough to read from
    for (u32 i = 0; i < 2; ++i) {
        const f32 m = i ? 1.0f : -1.0f;
        s.add(geometry::makeCube({0.15f, 0.012f, 0.24f}).toMesh(0.6f), 2, Mat4::fromMat3(Mat3::rotationZ(m * 0.3f)) * Mat4::translation({m * 0.076f, 0, -0.06f})), s.add(geometry::makeCube({0.138f, 0.022f, 0.225f}).toMesh(0.6f), 4, Mat4::fromMat3(Mat3::rotationZ(m * 0.3f)) * Mat4::translation({m * 0.072f, 0.015f, -0.06f}));
    }
    return made.mesh = m_engine->scene().addMesh(s.mesh, "Arms");
}

// --- From files -------------------------------------------------------------------------------------------------------------------

StringView Armory::usual(Weapon weapon) {
    constexpr const char* kModels[] = {"", "Longsword", "Greatsword", "Battleaxe", "Mace", "Warhammer", "Dagger", "Spear", "ArcaneStaff", "DruidsStaff", "Longbow", "", "ArcaneOrb", "Torch", "Lute"};
    static_assert(sizeof(kModels) / sizeof(kModels[0]) == static_cast<u32>(Weapon::Count));
    return weapon < Weapon::Count ? StringView(kModels[static_cast<u32>(weapon)]) : StringView{};
}
StringView Armory::usual(OffHand other) {
    constexpr const char* kModels[] = {"", "RoundShield", "Spellbook", "Dagger", "Torch"};
    return kModels[static_cast<u32>(other)];
}

namespace {
u32 kindOf(StringView model, StringView usual) {
    const auto find = [](StringView name) { return name.empty() ? models::kNoKind : models::findKind(String::format("Arms/%.*s", static_cast<int>(name.size()), name.data()).view()); };
    const u32 kind = find(model);
    return kind != models::kNoKind ? kind : find(usual);
}
} // namespace

u32 Armory::pieceOf(u32 kind, const InHand& held) {
    if (kind == models::kNoKind || !m_library || !m_engine || m_engine->headless()) return 0;
    for (u32 i = 0; i < m_pieces.size(); ++i) {
        const Piece& p = m_pieces[i];
        if (p.kind == kind && p.magic == held.magic && p.shield == held.shield && p.trim == held.trim) return i + 1;
    }
    Piece& p = m_pieces.emplace();
    p.kind = kind, p.magic = held.magic, p.shield = held.shield, p.trim = held.trim;
    p.file = m_library->load(kind, 1);
    return m_pieces.size();
}

bool Armory::update() {
    bool any = false;
    for (Piece& p : m_pieces) {
        const runtime::Model* const model = p.arrived ? nullptr : p.file.get();
        if (!model) continue;
        p.arrived = any = true;
        const u32 magic = p.magic ? p.magic : 0x6FC8FF, front = p.shield ? p.shield : 0x2456A6, trim = p.trim ? p.trim : 0xD8D2C0;
        const models::Tint tints[] = {{Name("glow"), magic}, {Name("main"), front}, {Name("trim"), trim}};
        p.looks = m_library->looksOf(*model, 1, tints);
        model->forEachRigidPart([&](render::MeshId mesh, Span<const render::MaterialId>, const Mat4&) {
            if (p.mesh == render::kInvalidMesh) p.mesh = mesh; // each is one node: Blender/ArmsKit.py
        });
        if (p.mesh == render::kInvalidMesh) NT_LOG_WARNING("Armory", "'%.*s' has nothing to hold", static_cast<int>(models::kindName(p.kind).size()), models::kindName(p.kind).data());
    }
    return any;
}

bool Armory::complete(Arms& arms) {
    const auto put = [&](u32& number, render::MeshId& mesh, Array<render::MaterialId>& materials) {
        if (!number || number > m_pieces.size() || !m_pieces[number - 1].arrived) return false;
        const Piece& p = m_pieces[number - 1];
        number = 0;
        if (p.mesh == render::kInvalidMesh) return false;
        mesh = p.mesh, materials = p.looks;
        return true;
    };
    const bool weapon = put(arms.model, arms.weapon, arms.materials);
    return put(arms.otherModel, arms.other, arms.otherMaterials) || weapon;
}

Arms Armory::arms(const InHand& held) {
    const auto [weapon, other, model, otherModel, magic, shield, trim] = held;
    Arms arms;
    if (m_engine && !m_engine->headless()) {
        const bool glows = weapon == Weapon::Staff || weapon == Weapon::Orb || weapon == Weapon::Torch;
        const render::MaterialId shine = weapon == Weapon::Torch ? color(0xFFB45A, 0.5f, 0, 9000.0f) : color(magic ? magic : weapon == Weapon::LeafStaff ? 0x5F9A45 : 0x6FC8FF, 0.35f, 0, glows ? 900.0f : 0.0f);
        const auto dress = [&](Array<render::MaterialId>& of) { of.pushAll(steel, wood, leather, gold, shine); };
        arms.weapon = meshOf(weapon);
        dress(arms.materials);
        arms.other = meshOf(other);
        if (other == OffHand::Shield) arms.otherMaterials.pushAll(color(shield ? shield : 0x2456A6), wood, wood, dark), arms.otherMaterials[1] = color(0xD8D2C0);
        else {
            arms.otherMaterials.pushAll(steel, wood, leather, gold, other == OffHand::Torch ? color(0xFFB45A, 0.5f, 0, 9000.0f) : color(0xEDE3C8));
        }
    }
    arms.shield = other == OffHand::Shield;
    struct Way {
        f32 from, reach, thick, pace, second;
        bool two, thrusts;
    };
    // A spear strikes with its shaft too, for half (`point`): with the point alone, whoever had come close was never hit
    static constexpr Way kWays[] = {
        {0.0f, 0.1f, 0.09f, 1.25f, 0, false, true}, {0.1f, 0.78f, 0.03f, 1.0f, 0, false, false}, {0.1f, 1.1f, 0.035f, 0.82f, -0.17f, true, false}, {0.45f, 0.33f, 0.06f, 0.92f, 0, false, false}, {0.45f, 0.28f, 0.07f, 0.92f, 0, false, false},
        {0.6f, 0.34f, 0.09f, 0.74f, -0.2f, true, false}, {0.06f, 0.32f, 0.055f, 1.4f, 0, false, false}, {0.25f, 1.1f, 0.035f, 0.95f, -0.42f, true, true}, {0.3f, 0.62f, 0.045f, 1.0f, -0.36f, true, false}, {0.3f, 0.7f, 0.05f, 1.0f, -0.36f, true, false},
        {0.0f, 0.12f, 0.09f, 1.2f, 0, false, true}, {0.03f, 0.2f, 0.09f, 1.3f, 0, false, false}, {0.0f, 0.14f, 0.09f, 1.15f, 0, false, true}, {0.1f, 0.38f, 0.05f, 1.1f, 0, false, false}, {0.1f, 0.4f, 0.06f, 0.95f, 0, false, false},
    };
    const Way& way = kWays[static_cast<u32>(weapon)];
    arms.from = way.from, arms.reach = way.reach, arms.thick = way.thick, arms.pace = way.pace, arms.second = way.second, arms.twoHanded = way.two && other == OffHand::None, arms.thrusts = way.thrusts;
    if (weapon == Weapon::Spear) arms.point = 0.7f;
    // As far as this one reaches, and not all of its kind
    const u32 kind = kindOf(model, usual(weapon)), second = other == OffHand::None ? models::kNoKind : kindOf(otherModel, usual(other));
    if (kind != models::kNoKind) {
        const f32 tip = -models::boundsOf(kind, 1).min.z;
        switch (weapon) {
        case Weapon::Sword:
        case Weapon::Greatsword:
        case Weapon::Dagger: arms.reach = max(tip - arms.from, 0.12f); break;
        case Weapon::Spear: arms.reach = max(tip - arms.from, 0.4f), arms.point = max(tip - 0.65f, 0.3f); break;
        case Weapon::Axe:
        case Weapon::Mace:
        case Weapon::Hammer:
        case Weapon::Staff:
        case Weapon::LeafStaff: arms.from = max(tip - arms.reach, 0.1f); break;
        default: break;
        }
        arms.model = pieceOf(kind, held);
    }
    if (arms.shield && second != models::kNoKind) {
        const Aabb box = models::boundsOf(second, 1);
        arms.upright = true;
        // A tall one hangs nearly straight: its lower end would go through the knee
        if (box.max.y - box.min.y > 0.95f) arms.lean = 0.05f, arms.away = 0.075f;
    }
    arms.otherModel = pieceOf(second, held);
    if (weapon == Weapon::Bow) { // in the left hand, and the right one draws
        arms.other = arms.weapon, arms.otherMaterials = arms.materials;
        arms.weapon = render::kInvalidMesh, arms.shield = false, arms.bow = true;
        arms.otherModel = arms.model, arms.model = 0;
    }
    complete(arms);
    return arms;
}

} // namespace nt::packs::medieval
