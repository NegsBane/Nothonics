#include <Nothonics/Packs/Seafaring/Ship.h>

#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Basics/Surfaces.h>

namespace nt::packs::seafaring {

using namespace runtime;

namespace {

constexpr Vec3 kUp{0, 1, 0};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
f32 towards(f32 value, f32 to, f32 most) { return value + clamp(to - value, -most, most); }

// Black with a skull above crossed bones, or blue with a white cross
asset::Image paintFlag(ShipColors colors) {
    asset::Image image;
    image.width = 192, image.height = 128;
    image.pixels.resize(image.width * image.height * 4);
    for (u32 y = 0; y < image.height; ++y) {
        for (u32 x = 0; x < image.width; ++x) {
            const Vec2 p{(static_cast<f32>(x) + 0.5f) / 128.0f - 0.75f, 0.5f - (static_cast<f32>(y) + 0.5f) / 128.0f};
            Vec3 color;
            if (colors == ShipColors::Pirate) {
                const auto ball = [&](Vec2 at, Vec2 size) { return square((p.x - at.x) / size.x) + square((p.y - at.y) / size.y) < 1.0f; };
                const Vec2 q{abs(p.x), p.y};
                bool white = ball({0, 0.13f}, {0.17f, 0.17f}) || (q.x < 0.095f && p.y > -0.08f && p.y < 0.08f);
                if (length(Vec2{q.x - 0.068f, p.y - 0.1f}) < 0.047f) white = false;                       // eyes
                if (p.y > 0.0f && p.y < 0.045f && q.x < (0.045f - p.y) * 0.5f) white = false;             // nose
                if (p.y < -0.025f && p.y > -0.08f && modulo(p.x + 0.0125f, 0.036f) < 0.008f) white = false; // teeth
                // Bones, with two knobs at each end
                const f32 a = 0.42f;
                const Vec2 d{cos(a), -sin(a)}, from{q.x, p.y + 0.2f};
                const f32 along = p.x * d.x + (p.y + 0.2f) * d.y, across = abs(p.x * -d.y + (p.y + 0.2f) * d.x);
                const f32 along2 = p.x * d.x - (p.y + 0.2f) * d.y, across2 = abs(p.x * d.y + (p.y + 0.2f) * d.x);
                if ((abs(along) < 0.33f && across < 0.027f) || (abs(along2) < 0.33f && across2 < 0.027f)) white = true;
                for (u32 k = 0; k < 4; ++k) {
                    const f32 up = k < 2 ? 1.0f : -1.0f, side = k % 2 ? 1.0f : -1.0f;
                    const Vec2 end = Vec2{cos(a) * 0.33f, up * sin(a) * 0.33f} + Vec2{-sin(a), up * cos(a)} * (side * 0.032f);
                    if (length(from - end) < 0.037f) white = true;
                }
                color = white ? Vec3{225, 218, 200} : Vec3{22, 20, 22};
            } else {
                const bool cross_ = abs(p.y) < 0.09f || abs(p.x + 0.2f) < 0.09f, gold = abs(p.y) < 0.045f || abs(p.x + 0.2f) < 0.045f;
                color = gold ? Vec3{196, 44, 40} : cross_ ? Vec3{232, 228, 215} : Vec3{32, 58, 112};
            }
            u8* const pixel = image.at(x, y);
            pixel[0] = static_cast<u8>(color.x), pixel[1] = static_cast<u8>(color.y), pixel[2] = static_cast<u8>(color.z), pixel[3] = 255;
        }
    }
    return image;
}

} // namespace

// --- The kit ------------------------------------------------------------------------------------------------------------------------

bool ShipKit::make(Engine& engine) {
    m_engine = &engine;
    ShipParts parts;
    buildShip(parts, plan);
    describeVessel(plan, vessel);
    render::Scene* const scene = engine.headless() ? nullptr : &engine.scene();
    if (scene) {
        const auto textures = [&](const basics::SurfaceTextures& surface, render::MaterialDesc& desc) {
            desc.roughness = 1.0f;
            desc.baseColorTexture = scene->addTexture(surface.color, true);
            desc.normalTexture = scene->addTexture(surface.normal, false);
            desc.metalRoughTexture = scene->addTexture(surface.metalRough, false);
        };
        // One picture of boards and one of wood, in all colors
        render::MaterialDesc boards, wood, cloth;
        textures(basics::makePlanks(1024, 8, {0.80f, 0.76f, 0.70f, 1}, {0.34f, 0.29f, 0.24f, 1}, 0.35f), boards);
        textures(basics::makeWood(512, {0.82f, 0.77f, 0.70f, 1}, {0.4f, 0.34f, 0.28f, 1}), wood);
        textures(basics::makeCanvas(512, 5, {0.93f, 0.9f, 0.83f, 1}), cloth);
        struct Look {
            u32 hull, bottom, band, deck, timber, dark, gold, canvas;
        };
        static constexpr Look kLooks[kShipColors] = {{0x7E5232, 0x4C3A2C, 0x7C211B, 0xC79F6E, 0xA9773F, 0x3A2A20, 0xD9A53A, 0x57504C}, {0xB8854A, 0x55604F, 0x2B4C86, 0xD9B98A, 0xC08F55, 0x33302E, 0xE3B54C, 0xFFF6E2}};
        for (u32 c = 0; c < kShipColors; ++c) {
            const Look& look = kLooks[c];
            materials[c].resize(kStuffs);
            const auto tinted = [&](render::MaterialDesc desc, u32 color, f32 brighter = 1.35f) {
                const LinearColor tint = colorFromHex(color);
                desc.baseColor = {tint.r * brighter, tint.g * brighter, tint.b * brighter, 1};
                return scene->addMaterial(desc);
            };
            const auto plain = [&](u32 color, f32 roughness, f32 metallic) {
                render::MaterialDesc desc;
                desc.baseColor = colorFromHex(color), desc.roughness = roughness, desc.metallic = metallic;
                return scene->addMaterial(desc);
            };
            materials[c][kHull] = tinted(boards, look.hull), materials[c][kBottom] = tinted(boards, look.bottom), materials[c][kBand] = tinted(boards, look.band);
            materials[c][kDeck] = tinted(boards, look.deck), materials[c][kTimber] = tinted(wood, look.timber), materials[c][kDark] = tinted(wood, look.dark);
            materials[c][kSplit] = tinted(boards, 0xB88A55), materials[c][kGold] = plain(look.gold, 0.3f, 1.0f), materials[c][kIron] = plain(0x2B2D31, 0.42f, 0.85f);
            materials[c][kRope] = plain(0x5E4B33, 0.95f, 0.0f);
            render::MaterialDesc glass;
            glass.baseColor = {0.5f, 0.32f, 0.1f, 1}, glass.roughness = 0.12f, glass.emissive = {1.0f, 0.55f, 0.18f, 1}, glass.emissiveIntensity = 1400.0f;
            materials[c][kGlass] = scene->addMaterial(glass);
            cloth.doubleSided = true;
            canvas[c] = tinted(cloth, look.canvas, 1.0f);
            render::MaterialDesc picture;
            picture.baseColorTexture = scene->addTexture(paintFlag(static_cast<ShipColors>(c)), true), picture.roughness = 0.9f, picture.doubleSided = true;
            flag[c] = scene->addMaterial(picture);
        }
        for (u32 i = 0; i < kSails; ++i) {
            const ShipPlan::SailSpot& spot = plan.sails[i];
            yards[i] = spot.square ? scene->addMesh(buildYard(spot.yard), "Yard") : i == 4 ? scene->addMesh(buildSpars(spot), "Spars") : render::kInvalidMesh;
            bundles[i] = spot.square ? scene->addMesh(buildBundle(spot.yard), "Furled sail") : render::kInvalidMesh;
        }
        geometry::Mesh ropes;
        for (u32 m = 0; m < kMasts; ++m) {
            buildRigging(plan, m, ropes);
            rigging[m] = scene->addMesh(ropes, "Rigging");
        }
        barrel = scene->addMesh(buildBarrel(), "Cannon"), wheel = scene->addMesh(buildWheel(), "Wheel"), rudder = scene->addMesh(buildRudder(), "Rudder");
        ball = scene->addMesh(geometry::makeIcoSphere(0.1f, 2).toMesh(), "Cannonball");
    }
    for (u32 i = 0; i < 3; ++i) {
        shots[i] = basics::makeCannon(0.88f + 0.12f * static_cast<f32>(i), 80 + i);
        cracks[i] = basics::makeCrack(0.55f + 0.12f * static_cast<f32>(i), 90 + i);
        creaks[i] = basics::makeCreak(0.6f + 0.2f * static_cast<f32>(i), 95 + i);
    }
    splashes[0] = basics::makeSplash(1.3f, 85), splashes[1] = basics::makeSplash(2.0f, 86);
    tear = basics::makeWhoosh(0.35f, 88), knock = basics::makeKnock(0.45f, 89);
    blast = basics::makeGunBlast(), splash = basics::makeSplash(1.25f), spray = basics::makeSpray();
    constexpr LinearColor kWood{0.62f, 0.44f, 0.26f, 1}, kSand{0.75f, 0.64f, 0.45f, 1};
    splinters = basics::makeSplinters(kWood, 70, 0.045f, 11.0f, 9000.0f);
    basics::addDust(splinters, kWood, 12, 1.5f, 0.35f, 1.4f, 0.4f, 6000.0f);
    sand = basics::makeSplinters(kSand, 50, 0.03f, 8.0f, 9000.0f);
    basics::addDust(sand, kSand, 14, 2.2f, 0.5f, 1.8f, 0.45f, 9000.0f);
    return model.build(scene, parts.parts, {}, 0.03f, materials[0].span());
}

void ShipKit::show(const ShotEvent& event) const {
    const bool drawn = !m_engine->headless();
    const u32 any = event.shot;
    switch (event.kind) {
    case ShotEvent::Kind::Struck:
        if (drawn) m_engine->effects().play(event.entity.isNull() ? sand : splinters, event.at);
        if (event.entity.isNull()) m_engine->playAt(event.at, knock, 0.9f, 0.6f, 8.0f);
        else m_engine->playAt(event.at, cracks[any % 3], 1.0f, 0.9f + 0.05f * static_cast<f32>(any % 5), 9.0f);
        break;
    case ShotEvent::Kind::Tore: m_engine->playAt(event.at, tear, 0.7f, 0.8f, 6.0f); break;
    case ShotEvent::Kind::Splash:
        if (drawn) m_engine->effects().play(splash, event.at);
        m_engine->foam({.at = event.at, .radius = 0.9f, .spreads = 0.9f, .strength = 0.9f, .seconds = 6.0f});
        m_engine->playAt(event.at, splashes[any % 2], 0.8f, 0.95f + 0.05f * static_cast<f32>(any % 4), 9.0f);
        break;
    case ShotEvent::Kind::Skipped:
        if (drawn) m_engine->effects().play(spray, event.at);
        m_engine->foam({.at = event.at, .radius = 0.5f, .spreads = 0.7f, .strength = 0.7f, .seconds = 4.0f});
        m_engine->playAt(event.at, splashes[0], 0.5f, 1.5f, 7.0f);
        break;
    case ShotEvent::Kind::Over: break;
    }
}

// --- A ship -------------------------------------------------------------------------------------------------------------------------

u32 Ship::hang(render::MeshId mesh, u32 part, Transform place, Entity parent) {
    ecs::World& world = m_engine->world();
    MeshRenderer shown;
    shown.mesh = mesh;
    shown.materials = m_kit->materials[static_cast<u32>(colors)];
    shown.visible = mesh != render::kInvalidMesh;
    const Entity made = world.create(LocalTransform{place}, move(shown));
    ecs::setParent(world, made, parent.isNull() ? entity : parent);
    m_hung.push({made, part, place, !parent.isNull()});
    return m_hung.size() - 1;
}

void Ship::create(Engine& engine, const ShipKit& kit, Vec3 at, f32 facing, ShipColors look) {
    destroy();
    m_engine = &engine, m_kit = &kit, colors = look;
    orders = {};
    m_wheel = m_set = m_brace = m_swing = 0.0f, m_lost = 0, m_velocity = {}, m_spin = 0.0f;
    for (f32& a : m_angles) a = 0.0f;
    for (Gun& gun : guns) gun = {};
    m_place = m_next = Transform{at, about(kUp, facing), Vec3{1.0f}};
    m_random = Pcg32(17 + static_cast<u32>(look) * 5);

    Breakable breakable;
    breakable.model = &kit.model;
    breakable.materials = kit.materials[static_cast<u32>(look)];
    breakable.desc.density = 520.0f;
    breakable.desc.toughness = 9000.0f;
    breakable.desc.crackRadius = 1.0f;
    breakable.desc.material.friction = 0.7f;
    breakable.desc.material.restitution = 0.05f;
    breakable.desc.debrisMass = 90.0f;
    breakable.desc.debrisFilter.layers = ShipKit::kDebrisLayer;
    ecs::World& world = engine.world();
    entity = world.create(LocalTransform{m_place}, move(breakable), SailingVessel{.desc = &kit.vessel, .skin = &kit.plan.skin});

    const ShipPlan& plan = kit.plan;
    m_hung.clear();
    for (u32 i = 0; i < kSails; ++i) {
        const ShipPlan::SailSpot& spot = plan.sails[i];
        m_yards[i] = hang(kit.yards[i], spot.part, Transform::fromTranslation(spot.pivot));
        m_bundles[i] = hang(kit.bundles[i], spot.part, Transform{}, m_hung[m_yards[i]].entity);
        world.getMut<MeshRenderer>(m_hung[m_bundles[i]].entity)->materials.clear();
        world.getMut<MeshRenderer>(m_hung[m_bundles[i]].entity)->materials.push(kit.canvas[static_cast<u32>(look)]);
        m_sails[i] = makeUnique<Cloth>();
        const f32 scale = 0.25f;
        makeCloth(*m_sails[i], spot.columns, spot.rows, kit.canvas[static_cast<u32>(look)], scale, [&](f32 u, f32 v) { return corner(i, u, v, 1.0f); }, 0.5f);
        world.getMut<SoftBody>(m_sails[i]->entity)->tears = true;
    }
    for (u32 m = 0; m < kMasts; ++m) m_rigging[m] = hang(kit.rigging[m], plan.masts[m].lower, Transform{});
    for (u32 g = 0; g < kGuns; ++g) m_barrels[g] = hang(kit.barrel, plan.guns[g].part, Transform::fromTranslation(plan.guns[g].at));
    m_wheelShown = hang(kit.wheel, plan.helmPart, Transform::fromTranslation(plan.helm));
    m_rudderShown = hang(kit.rudder, 0, Transform::fromTranslation(plan.rudder));
    for (u32 f = 0; f < 2; ++f) {
        m_flags[f] = makeUnique<Cloth>();
        const Vec3 foot = plan.flags[f] + (f == 0 ? Vec3{0, 0.15f, 0} : Vec3{0, 1.0f, 0.36f});
        const f32 wide = f == 0 ? 1.7f : 1.9f;
        makeCloth(*m_flags[f], 11, 8, kit.flag[static_cast<u32>(look)], 0.0f, [&](f32 u, f32 v) { return foot + Vec3{0, (1.0f - v) * wide * 0.62f, u * wide + (f == 1 ? (1.0f - v) * 0.36f : 0.0f)}; }, 0.12f);
    }
    // What it leaves on the water
    const auto wake = [&](Vec3 where, const Wake& how) { ecs::setParent(world, world.create(LocalTransform{Transform::fromTranslation(where)}, how), entity); };
    wake({0, 0, 9.3f}, {.width = 1.7f, .spreads = 0.16f, .strength = 0.75f, .speed = 5.0f, .seconds = 22.0f});
    wake({0, 0, -8.4f}, {.width = 1.6f, .spreads = 0.95f, .strength = 0.8f, .speed = 4.5f, .seconds = 9.0f, .hollow = true});
    update(0.0f);
}

void Ship::destroy() {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    const auto drop = [&](UniquePtr<Cloth>& cloth) {
        if (cloth && world.alive(cloth->entity)) world.destroy(cloth->entity);
        cloth.reset();
    };
    for (UniquePtr<Cloth>& cloth : m_sails) drop(cloth);
    for (UniquePtr<Cloth>& cloth : m_flags) drop(cloth);
    for (const Hung& hung : m_hung) {
        if (world.alive(hung.entity)) world.destroyRecursive(hung.entity);
    }
    m_hung.clear();
    if (world.alive(entity)) world.destroyRecursive(entity);
    m_engine = nullptr;
}

void Ship::makeCloth(Cloth& cloth, u32 columns, u32 rows, render::MaterialId material, f32 uvScale, FunctionRef<Vec3(f32 u, f32 v)> at, f32 weight) {
    cloth.columns = columns, cloth.rows = rows;
    physics::Deformable& body = cloth.body;
    const f32 wide = 1.0f / static_cast<f32>(columns - 1), high = 1.0f / static_cast<f32>(rows - 1);
    SoftBody shown;
    f32 area = 0.0f;
    for (u32 r = 0; r + 1 < rows; ++r) {
        for (u32 c = 0; c + 1 < columns; ++c) {
            const f32 u = static_cast<f32>(c) * wide, v = static_cast<f32>(r) * high;
            area += 0.5f * length(cross(at(u + wide, v + high) - at(u, v), at(u + wide, v) - at(u, v + high)));
        }
    }
    const f32 mass = area * weight / static_cast<f32>(columns * rows);
    for (u32 r = 0; r < rows; ++r) {
        for (u32 c = 0; c < columns; ++c) {
            const f32 u = static_cast<f32>(c) * wide, v = static_cast<f32>(r) * high;
            const Vec3 p = at(u, v);
            body.addParticle(m_place.transformPoint(p), mass);
            shown.uvs.push(uvScale > 0.0f ? Vec2{(p.x + p.z) * uvScale, -p.y * uvScale} : Vec2{u, v});
        }
    }
    const auto link = [&](u32 a, u32 b, f32 compliance) {
        body.addDistance(a, b, compliance);
        cloth.links.push({a, b});
    };
    const auto index = [&](u32 r, u32 c) { return r * columns + c; };
    for (u32 r = 0; r < rows; ++r) {
        for (u32 c = 0; c < columns; ++c) {
            if (c + 1 < columns) link(index(r, c), index(r, c + 1), 0.0f);
            if (r + 1 < rows) link(index(r, c), index(r + 1, c), 0.0f);
            if (c + 1 < columns && r + 1 < rows) link(index(r, c), index(r + 1, c + 1), 1e-4f), link(index(r, c + 1), index(r + 1, c), 1e-4f);
            if (c + 2 < columns) link(index(r, c), index(r, c + 2), 4e-3f);
            if (r + 2 < rows) link(index(r, c), index(r + 2, c), 4e-3f);
        }
    }
    for (u32 r = 0; r + 1 < rows; ++r) {
        for (u32 c = 0; c + 1 < columns; ++c) {
            const u32 a = index(r, c), b = index(r, c + 1), d = index(r + 1, c), e = index(r + 1, c + 1);
            if ((r + c) % 2) body.addTriangle(a, d, e), body.addTriangle(a, e, b);
            else body.addTriangle(a, d, b), body.addTriangle(b, d, e);
        }
    }
    body.finish();
    body.settings.substeps = 6;
    body.settings.collideWorld = false;
    body.settings.damping = 0.6f;
    body.settings.airResistance = 0.35f;
    cloth.triangles = static_cast<u32>(body.triangles().size());
    shown.body = &body;
    shown.materials.push(material);
    cloth.entity = m_engine->world().create(LocalTransform{}, move(shown));
}

void Ship::stretch(Cloth& cloth, FunctionRef<Vec3(f32 u, f32 v)> at) {
    Array<Vec3> places;
    for (u32 i = 0; i < cloth.columns * cloth.rows; ++i) places.push(at(static_cast<f32>(i % cloth.columns) / static_cast<f32>(cloth.columns - 1), static_cast<f32>(i / cloth.columns) / static_cast<f32>(cloth.rows - 1)));
    // A little more than there is room for, so that it can fill
    for (u32 i = 0; i < cloth.links.size(); ++i) cloth.body.setRest(i, 1.06f * length(places[cloth.links[i].a] - places[cloth.links[i].b]));
}

Vec3 Ship::corner(u32 index, f32 u, f32 v, f32 set) const {
    const ShipPlan::SailSpot& spot = m_kit->plan.sails[index];
    const Vec3 top = nt::lerp(spot.corners[0], spot.corners[1], u), bottom = nt::lerp(spot.corners[2], spot.corners[3], u);
    Vec3 at = nt::lerp(top, bottom, v * max(set, 0.04f));
    if (spot.square) at.y += 0.35f * set * square(v) * 4.0f * u * (1.0f - u); // the foot is cut in a bow
    return spot.pivot + about(kUp, m_angles[index]).rotate(at);
}

bool Ship::holds(u32 part) const {
    const physics::Destructible* const thing = m_engine->destructibleOf(entity);
    return !thing || thing->groupOf(part) == 0;
}

Transform Ship::carrier(u32 part) const {
    const physics::Destructible* const thing = m_engine->destructibleOf(entity);
    if (!thing || thing->groupOf(part) == 0 || thing->groupOf(part) == physics::Destructible::kGone) return m_next;
    const physics::Pose pose = thing->piecePose(part);
    return Transform{pose.toWorld(-thing->data().pieces()[part].center), pose.rotation, Vec3{1.0f}};
}

void Ship::sail(u32 index, f32 dt) {
    const ShipPlan::SailSpot& spot = m_kit->plan.sails[index];
    Cloth& cloth = *m_sails[index];
    physics::Vessel* const ship = vessel();
    const bool jib = index == 5, stands = holds(spot.part) && mastStands(spot.mast);
    // Those with yards turn as they are told; the others lie to the side that the wind goes to
    const f32 before = m_angles[index];
    if (spot.square) m_angles[index] = m_brace;
    else m_angles[index] = m_swing;
    if (cloth.made != m_set) {
        cloth.made = m_set;
        m_angles[index] = 0.0f;
        stretch(cloth, [&](f32 u, f32 v) { return corner(index, u, v, m_set); });
        m_angles[index] = spot.square ? m_brace : m_swing;
    }
    static_cast<void>(before);
    const Transform at = carrier(spot.part);
    const auto pin = [&](u32 c, u32 r) {
        cloth.body.pinTo(r * cloth.columns + c, at.transformPoint(corner(index, static_cast<f32>(c) / static_cast<f32>(cloth.columns - 1), static_cast<f32>(r) / static_cast<f32>(cloth.rows - 1), m_set)));
    };
    const u32 right = cloth.columns - 1, bottom = cloth.rows - 1;
    if (jib) {
        for (u32 r = 0; r < cloth.rows; ++r) pin(0, r);
        pin(right, 0);
    } else {
        for (u32 c = 0; c < cloth.columns; ++c) pin(c, 0);
        if (!spot.square) {
            for (u32 r = 1; r < cloth.rows; ++r) pin(0, r);
        }
    }
    // The lower corners are held by ropes; without its mast the sail hangs free
    if (stands) pin(0, bottom), pin(right, bottom);
    else cloth.body.release(bottom * cloth.columns + right), cloth.body.release(spot.square ? bottom * cloth.columns : bottom * cloth.columns + right);
    const Vec3 middle = at.transformPoint(spot.pivot);
    cloth.body.settings.wind = m_engine->forceFields().windAt(middle) * (sunk() ? 0.0f : 1.0f);
    m_engine->world().getMut<SoftBody>(cloth.entity)->visible = m_set > 0.06f;
    if (!ship || index >= ship->sails.size()) return;
    physics::Sail& force = ship->sails[index];
    force.set = m_set;
    force.whole = stands ? static_cast<f32>(cloth.body.triangles().size()) / static_cast<f32>(cloth.triangles) : 0.0f;
    force.angle = spot.square ? m_brace : ship->bestAngle(index);
    static_cast<void>(dt);
}

void Ship::step(f32 dt) {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    physics::Vessel* const ship = vessel();
    physics::World& physics = m_engine->physics();
    if (ship && physics.alive(ship->body())) {
        const physics::Body& body = physics.body(ship->body());
        const physics::Pose pose = body.pose();
        const Vec3 spin = body.angularVelocity;
        m_velocity = body.velocityAt(pose.position);
        m_spin = spin.y;
        m_place = Transform{pose.position, pose.rotation, Vec3{1.0f}};
        m_next = m_place;
        m_next.translation += m_velocity * dt;
        if (const f32 speed = length(spin); speed > 1e-5f) m_next.rotation = normalize(about(spin / speed, speed * dt) * pose.rotation);
    }

    // The crew at work
    const bool lost = sunk();
    m_wheel = towards(m_wheel, clamp(orders.wheel, -1.0f, 1.0f), 0.8f * dt);
    m_set = towards(m_set, lost ? m_set : saturate(orders.set), 0.22f * dt);
    f32 wanted = orders.brace;
    if (ship && orders.trims) wanted = ship->bestAngle(2);
    if (ship) m_brace = towards(m_brace, clamp(wanted, -m_kit->vessel.sails[0].mostAngle, m_kit->vessel.sails[0].mostAngle), 0.32f * dt);
    if (ship) {
        const Vec3 felt = conjugate(m_place.rotation).rotate(ship->wind());
        m_swing = towards(m_swing, clamp(felt.x * 0.12f, -0.42f, 0.42f), 0.5f * dt); // away from the wind
        ship->rudder = m_wheel;
    }
    for (u32 i = 0; i < kSails; ++i) sail(i, dt);
    for (u32 f = 0; f < 2; ++f) {
        Cloth& flag = *m_flags[f];
        const Vec3 foot = m_kit->plan.flags[f] + (f == 0 ? Vec3{0, 0.15f, 0} : Vec3{0, 1.0f, 0.36f});
        const f32 high = (f == 0 ? 1.7f : 1.9f) * 0.62f;
        const Transform at = f == 0 ? carrier(m_kit->plan.masts[1].upper) : m_next;
        for (u32 r = 0; r < flag.rows; ++r) {
            const f32 up = 1.0f - static_cast<f32>(r) / static_cast<f32>(flag.rows - 1);
            flag.body.pinTo(r * flag.columns, at.transformPoint(foot + Vec3{0, up * high, f == 1 ? up * 0.36f : 0.0f}));
        }
        flag.body.settings.wind = m_engine->forceFields().windAt(at.transformPoint(foot));
        flag.body.settings.airResistance = 0.2f;
    }
    for (Gun& gun : guns) {
        gun.loads = max(gun.loads - dt, 0.0f);
        gun.recoil = gun.loads > kReload - 0.12f ? 0.55f * saturate((kReload - gun.loads) / 0.1f) : 0.55f * smoothstep(0.0f, kReload * 0.55f, gun.loads);
    }

    // Whatever hung on a part that has come off goes with it
    const physics::Destructible* const thing = m_engine->destructibleOf(entity);
    if (thing && !thing->intact()) {
        m_lost = 0;
        for (u32 i = 0; i < m_kit->plan.skin.size(); ++i) m_lost += thing->groupOf(i) != 0;
        for (Hung& hung : m_hung) {
            if (hung.loose || thing->groupOf(hung.part) == 0) continue;
            const Entity piece = m_engine->pieceOf(entity, hung.part);
            if (piece.isNull() || !world.alive(hung.entity)) continue;
            hung.loose = true;
            hung.place.translation -= thing->data().pieces()[hung.part].center;
            ecs::setParent(world, hung.entity, piece);
            world.getMut<LocalTransform>(hung.entity)->value.translation -= thing->data().pieces()[hung.part].center;
        }
        for (u32 m = 0; m < kMasts; ++m) {
            // Ropes that are tied to something that has gone
            if (!mastStands(m) && world.alive(m_hung[m_rigging[m]].entity)) world.getMut<MeshRenderer>(m_hung[m_rigging[m]].entity)->visible = false;
        }
    }

    // Timber that works in the waves
    m_creak -= dt * (0.4f + length(ship ? physics.body(ship->body()).angularVelocity : Vec3{}) * 8.0f);
    if (m_creak < 0.0f && !lost) {
        m_creak = 2.0f + 5.0f * m_random.nextFloat();
        m_engine->playAt(toWorld({0, 1.5f, -6.0f + 12.0f * m_random.nextFloat()}), m_kit->creaks[m_random.nextU32() % 3], 0.16f + 0.14f * m_random.nextFloat(), 0.8f + 0.3f * m_random.nextFloat(), 5.0f);
    }
}

void Ship::update(f32) {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    const auto place = [&](u32 index, Quat rotation, Vec3 shift = {}) {
        const Hung& hung = m_hung[index];
        if (!world.alive(hung.entity)) return;
        LocalTransform* const local = world.getMut<LocalTransform>(hung.entity);
        local->value.translation = hung.place.translation + shift;
        local->value.rotation = rotation;
    };
    for (u32 i = 0; i < kSails; ++i) {
        place(m_yards[i], about(kUp, m_angles[i]));
        const f32 rolled = 1.0f - m_set;
        if (LocalTransform* const local = world.getMut<LocalTransform>(m_hung[m_bundles[i]].entity)) local->value.scale = Vec3{1.0f, 0.3f + 0.7f * rolled, 0.3f + 0.7f * rolled};
    }
    place(m_wheelShown, about({0, 0, 1}, m_wheel * 4.2f));
    place(m_rudderShown, about(kUp, m_wheel * 0.6f));
    for (u32 g = 0; g < kGuns; ++g) {
        const f32 side = m_kit->plan.guns[g].side;
        const Quat turned = about(kUp, -side * kHalfPi + guns[g].turn) * about({1, 0, 0}, guns[g].elevation);
        place(m_barrels[g], turned, turned.rotate({0, 0, guns[g].recoil}));
    }
}

f32 Ship::yaw() const {
    const Vec3 ahead = m_place.rotation.rotate({0, 0, -1});
    return atan2(-ahead.x, -ahead.z);
}

bool Ship::sunk() const {
    const physics::Vessel* const ship = vessel();
    return ship && (ship->sunk() || ship->flooded() > 0.8f);
}

bool Ship::mastStands(u32 mast) const { return holds(m_kit->plan.masts[mast].lower) && holds(m_kit->plan.masts[mast].upper); }

bool Ship::aboard(Vec3 at) const {
    const Vec3 p = toShip(at);
    return p.z > -11.5f && p.z < 10.8f && p.y > kDeckHeight - 0.6f && p.y < 16.0f && abs(p.x) < hullWidth(clamp(p.y, kDeckHeight, 3.9f), p.z) + 0.3f;
}

Ship::Station Ship::station(Vec3 feet, f32 reach) const {
    using Kind = Station::Kind;
    const ShipPlan& plan = m_kit->plan;
    const Vec3 p = toShip(feet);
    Station best;
    const auto offer = [&](Kind kind, u32 gun, Vec3 at, f32 yaw) {
        const f32 away = distance(p, at);
        if (away < reach) reach = away, best = {kind, gun, at, yaw};
    };
    if (sunk()) return best;
    if (holds(plan.helmPart)) offer(Kind::Helm, 0, {0, kQuarterdeck, plan.helm.z + 0.5f}, 0.0f);
    offer(Kind::Ropes, 0, {0, kDeckHeight, plan.masts[1].foot.z + 0.72f}, 0.0f);
    for (u32 g = 0; g < kGuns; ++g) {
        if (usable(g)) offer(Kind::Gun, g, {plan.guns[g].at.x - plan.guns[g].side * 0.95f, kDeckHeight, plan.guns[g].at.z + 0.78f}, -plan.guns[g].side * kHalfPi); // beside it: it runs back
    }
    return best;
}

bool Ship::usable(u32 gun) const {
    if (!m_engine || !holds(m_kit->plan.guns[gun].part)) return false;
    const Vec3 at = toWorld(m_kit->plan.guns[gun].at);
    f32 surface = 0.0f;
    return !m_engine->forceFields().fluidAt(at, surface) || at.y > surface;
}

void Ship::muzzle(u32 gun, Vec3& at, Vec3& velocity) const {
    const ShipPlan::Gun& spot = m_kit->plan.guns[gun];
    const Quat turned = m_place.rotation * about(kUp, -spot.side * kHalfPi + guns[gun].turn) * about({1, 0, 0}, guns[gun].elevation);
    const Vec3 way = turned.rotate({0, 0, -1});
    at = toWorld(spot.at) + way * kMuzzle;
    velocity = way * kShotSpeed + m_velocity;
}

bool Ship::aim(u32 gun, Vec3 at, Vec3 moves) {
    const Vec3 from = toWorld(m_kit->plan.guns[gun].at);
    // Where it will be when the ball arrives, as seen from here
    Vec3 way{}, goal = at;
    for (u32 i = 0; i < 2; ++i) {
        goal = at + (moves - m_velocity) * (length(goal - from) / kShotSpeed);
        if (!Shots::aimAt(from, goal, kShotSpeed, way)) return false;
    }
    const Vec3 local = about(kUp, m_kit->plan.guns[gun].side * kHalfPi).rotate(conjugate(m_place.rotation).rotate(way));
    const f32 turn = atan2(-local.x, -local.z), elevation = asin(clamp(local.y, -1.0f, 1.0f));
    guns[gun].turn = clamp(turn, -kMostTurn, kMostTurn), guns[gun].elevation = clamp(elevation, kLowest, kHighest);
    return guns[gun].turn == turn && guns[gun].elevation == elevation;
}

bool Ship::fire(u32 gun) {
    if (!ready(gun)) return false;
    Vec3 at, velocity;
    muzzle(gun, at, velocity);
    guns[gun].loads = kReload;
    const Vec3 way = normalize(velocity - m_velocity);
    ShotDesc shot;
    shot.from = at, shot.velocity = velocity;
    shot.radius = 0.1f, shot.mass = 6.0f;
    shot.pieces = 2, shot.reach = 0.7f, shot.impulse = 800.0f, shot.bursts = 6.0f, shot.passes = 0.42f, shot.tears = 0.5f;
    shot.mesh = m_kit->ball, shot.material = m_kit->materials[static_cast<u32>(colors)].empty() ? 0 : m_kit->materials[static_cast<u32>(colors)][kIron];
    shot.owner = entity, shot.kind = ShipKit::kCannonball;
    m_engine->shots().fire(shot);
    if (!m_engine->headless()) m_engine->effects().play(m_kit->blast, Transform{at, Quat::fromTo(kUp, way), Vec3{1.0f}}.toMat4());
    m_engine->playAt(at, m_kit->shots[m_random.nextU32() % 3], 1.0f, 0.93f + 0.14f * m_random.nextFloat(), 14.0f);
    return true;
}

} // namespace nt::packs::seafaring
