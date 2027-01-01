#include <Nothonics/Packs/Seafaring/Ship.h>

#include "ShipShape.h"

#include <Nothonics/Core/Log.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Geometry/Primitives.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Basics/Effects.h>
#include <Nothonics/Packs/Basics/Sounds.h>
#include <Nothonics/Packs/Basics/Surfaces.h>
#include <Nothonics/Runtime/Flicker.h>

namespace nt::packs::seafaring {

using namespace runtime;

namespace {

constexpr Vec3 kUp{0, 1, 0};
Quat about(Vec3 axis, f32 angle) { return Quat::fromAxisAngle(axis, angle); }
f32 towards(f32 value, f32 to, f32 most) { return value + clamp(to - value, -most, most); }

// A part of a picture, repeated
asset::Image pieced(const asset::Image& from, u32 width, u32 height, Vec2 repeats) {
    asset::Image image;
    image.width = width, image.height = height;
    image.pixels.resize(width * height * 4);
    for (u32 y = 0; y < height; ++y) {
        for (u32 x = 0; x < width; ++x) {
            const u32 fx = static_cast<u32>((static_cast<f32>(x) + 0.5f) / static_cast<f32>(width) * repeats.x * static_cast<f32>(from.width)) % from.width;
            const u32 fy = static_cast<u32>((static_cast<f32>(y) + 0.5f) / static_cast<f32>(height) * repeats.y * static_cast<f32>(from.height)) % from.height;
            const u8 *const in = from.at(fx, fy);
            u8* const out = image.at(x, y);
            for (u32 k = 0; k < 4; ++k) out[k] = in[k];
        }
    }
    return image;
}

// The average colors of the library's surfaces: what is painted on them is meant against these
struct Average {
    const char* surface;
    LinearColor color;
};
constexpr Average kAverages[] = {
    {"WoodOak", {0.197f, 0.101f, 0.041f, 1}}, {"WoodDark", {0.05f, 0.024f, 0.014f, 1}}, {"WoodOld", {0.152f, 0.136f, 0.109f, 1}}, {"WoodPale", {0.489f, 0.303f, 0.137f, 1}},
    {"WoodRed", {0.179f, 0.068f, 0.035f, 1}}, {"WoodPainted", {0.672f, 0.661f, 0.643f, 1}}, {"Brass", {0.504f, 0.314f, 0.088f, 1}}, {"Gold", {0.723f, 0.423f, 0.086f, 1}},
    {"BronzeGreen", {0.139f, 0.177f, 0.118f, 1}}, {"Cloth", {0.732f, 0.732f, 0.732f, 1}}, {"Carpet", {0.732f, 0.732f, 0.732f, 1}},
};
LinearColor against(StringView surface, u32 hex, f32 much) {
    for (const Average& known : kAverages) {
        if (surface != known.surface) continue;
        const LinearColor c = colorFromHex(hex), &a = known.color;
        const auto one = [&](f32 wanted, f32 is) { return lerp(1.0f, min(wanted / is, 5.0f), much); };
        return {one(c.r, a.r), one(c.g, a.g), one(c.b, a.b), 1};
    }
    return {1, 1, 1, 1};
}

constexpr Vec2 kSailSize{8.4f, 4.5f}; // meters that the picture of a sail covers
f32 flagWide(const ShipPlan& plan) { return plan.kind == ShipKind::GreatShip ? 1.7f : plan.kind == ShipKind::FishingBoat ? 0.75f : 1.4f; } // at the top of the mast

} // namespace

// --- The kit ------------------------------------------------------------------------------------------------------------------------

u32 ShipKit::versions(ShipKind kind) { return kind == ShipKind::GreatShip ? kShipVersions : kVesselVersions; }

bool ShipKit::make(Engine& engine, models::ModelLibrary* library, u32 version, ShipKind kind) {
    m_engine = &engine, m_library = library, m_version = clamp(version, 1u, versions(kind)), m_ready = false;
    m_shape.reset(), m_surfaces.clear(), extras.clear();
    render::Scene* const scene = engine.headless() ? nullptr : &engine.scene();
    if (scene) {
        const auto textures = [&](const basics::SurfaceTextures& surface, render::MaterialDesc& desc) {
            desc.roughness = 1.0f;
            desc.baseColorTexture = scene->addTexture(surface.color, true);
            desc.normalTexture = scene->addTexture(surface.normal, false);
            desc.metalRoughTexture = scene->addTexture(surface.metalRough, false);
        };
        // Pictures of boards, wood and sailcloth, for all colors
        const basics::SurfaceTextures planks = basics::makePlanks(1024, 8, {0.80f, 0.76f, 0.70f, 1}, {0.34f, 0.29f, 0.24f, 1}, 0.35f);
        const basics::SurfaceTextures sailcloth = basics::makeCanvas(512, 5, {0.93f, 0.9f, 0.83f, 1});
        textures(planks, base.boards);
        textures(basics::makeWood(512, {0.82f, 0.77f, 0.70f, 1}, {0.4f, 0.34f, 0.28f, 1}), base.wood);
        base.side.roughness = base.sail.roughness = 1.0f;
        const u32 high = static_cast<u32>(1024.0f * kStripeHeight / kStripeLength);
        base.planks = pieced(planks.color, 1024, high, {1.0f, 0.5f}); // four boards from the deck to the rail
        base.side.normalTexture = scene->addTexture(pieced(planks.normal, 1024, high, {1.0f, 0.5f}), false);
        base.side.metalRoughTexture = scene->addTexture(pieced(planks.metalRough, 1024, high, {1.0f, 0.5f}), false);
        base.canvas = pieced(sailcloth.color, 1024, 512, {2, 1});
        base.sail.normalTexture = scene->addTexture(pieced(sailcloth.normal, 1024, 512, {2, 1}), false);
        base.sail.metalRoughTexture = scene->addTexture(pieced(sailcloth.metalRough, 1024, 512, {2, 1}), false);
        base.sail.doubleSided = true;
        m_figures.clear(), m_patches.clear();
        for (u32 i = 0; i < figureNames().size(); ++i) m_figures.push(render::kInvalidMesh);
        hammer = scene->addMesh(buildHammer(), "Hammer"), barrel = scene->addMesh(buildBarrel(), "Cannon");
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
    if (!library) return makeOwn();
    if (!engine.assets().hasLoader<ShipShape>()) engine.assets().registerLoader<ShipShape>({
        .load =
            [](ShipShape& shape, asset::LoadContext& context) {
                // Models/Ship/SideLeft_2.glb, and with it all others of version 2
                const StringView path = context.path();
                const usize end = path.find(".glb");
                if (end == StringView::kNotFound || end == 0) return context.fail("a ship is made from its SideLeft, a vessel from its Hull");
                const char number = path[static_cast<u32>(end) - 1];
                const auto file = [&](StringView name, Array<u8>& out) {
                    Span<const u8> bytes;
                    if (!context.file(name, bytes)) return false;
                    out.reserve(static_cast<u32>(bytes.size()));
                    for (const u8 b : bytes) out.push(b);
                    return true;
                };
                String error;
                bool read = true;
                Array<geometry::ModelData> files;
                const auto add = [&](const String& name) { read = geometry::loadModel(name.view(), file, files.emplace(), &error) && read; };
                ShipKind kind = ShipKind::GreatShip;
                for (u32 k = 1; k < static_cast<u32>(ShipKind::Count); ++k) {
                    if (path.find(String::format("/%s%s_", shipName(static_cast<ShipKind>(k)), kVesselLines).view()) != StringView::kNotFound) kind = static_cast<ShipKind>(k);
                }
                if (kind == ShipKind::GreatShip) {
                    for (const char* const name : kShipFiles) add(String::format("%s_%c.glb", name, number));
                } else {
                    for (u32 i = 0; i < kVesselFileCount[static_cast<u32>(kind)]; ++i) add(String::format("%s%s_%c.glb", shipName(kind), kVesselFiles[i], number));
                    add(String::format("%s%s_%c_solid.glb", shipName(kind), kVesselLines, number)), add(String::format("RepairPatch_%c.glb", number));
                }
                if (context.waiting()) return false;
                if (!read) return context.fail("%s", error.cStr());
                if (kind != ShipKind::GreatShip) return readVessel(kind, files.span(), shape) ? true : context.fail("the parts do not make a vessel");
                return readShip(files.span(), shape) ? true : context.fail("the parts do not make a ship");
            },
        .finish =
            [](ShipShape& shape, void* user) {
                Engine& e = *static_cast<Engine*>(user);
                shape.model.show(e.headless() ? nullptr : &e.scene(), {});
                return true;
            },
        .user = &engine,
    });
    const String first = kind == ShipKind::GreatShip ? String(kShipFiles[0]) : String::format("%s%s", shipName(kind), kVesselLines);
    m_shape = engine.assets().load<ShipShape>(String::format("Models/Ship/%s_%u.glb", first.cStr(), m_version).view());
    return true;
}

// Of the program's own shapes
bool ShipKit::makeOwn() {
    ShipParts parts;
    buildShip(parts, plan);
    describeVessel(plan, vessel);
    render::Scene* const scene = m_engine->headless() ? nullptr : &m_engine->scene();
    Array<render::MaterialId> usual;
    if (scene) {
        for (u32 i = 0; i < plan.repairs.size(); ++i) m_patches.push(render::kInvalidMesh);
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
        wheel = scene->addMesh(buildWheel(), "Wheel"), rudder = scene->addMesh(buildRudder(), "Rudder");
        for (u32 d = 0; d < 2; ++d) doors[d] = scene->addMesh(buildDoor(plan.doors[d].side), "Door");
        usual.push(scene->addMaterial({}));
    }
    return m_ready = model.build(scene, parts.parts, {}, 0.03f, usual.span());
}

bool ShipKit::update() {
    if (m_ready || !m_library) return m_ready;
    if (m_shape.state() == asset::AssetState::Failed) {
        NT_LOG_WARNING("Ship", "The models of the ship are not there: a simpler one takes its place");
        m_shape.reset(), m_library = nullptr;
        return makeOwn();
    }
    const ShipShape* const shape = m_shape.get();
    if (!shape) return false;
    if (m_engine->headless()) {
        take(*shape);
        return m_ready = true;
    }
    if (m_surfaces.empty()) {
        const auto want = [&](StringView name) {
            if (name.empty()) return;
            for (const Surface& known : m_surfaces) {
                if (known.name.view() == name) return;
            }
            Surface& one = m_surfaces.emplace();
            one.name = String(name), one.file = m_engine->assets().load<RenderMaterial>(String::format("Materials/%s.material", one.name.cStr()).view());
        };
        for (const ShipShape::Look& look : shape->looks) want(look.surface.view());
        want("Gold"), want("WoodPainted"); // figures
    }
    for (const Surface& surface : m_surfaces) {
        if (!surface.file.get() && surface.file.state() != asset::AssetState::Failed) return false;
    }
    take(*shape);
    return m_ready = true;
}

void ShipKit::take(const ShipShape& shape) {
    plan = shape.plan;
    describeVessel(plan, vessel);
    if (m_engine->headless()) return;
    render::Scene& scene = m_engine->scene();
    for (u32 i = 0; i < plan.repairs.size(); ++i) m_patches.push(render::kInvalidMesh);
    for (u32 i = 0; i < kSails; ++i) yards[i] = bundles[i] = render::kInvalidMesh;
    wheel = rudder = oars[0] = oars[1] = line = rudders[0] = rudders[1] = doors[0] = doors[1] = render::kInvalidMesh;
    if (!plan.lines.empty()) line = scene.addMesh(geometry::makeCylinder(1.0f, 1.0f, 6).toMesh(), "Rope");
    for (const ShipShape::Piece& piece : shape.pieces) {
        const StringView name = piece.name.view();
        if (name == "patch") continue; // cut for each place
        const render::MeshId mesh = scene.addMesh(piece.mesh, "Ship", piece.lods.span());
        const u32 last = static_cast<u32>(name[name.size() - 1] - '0');
        if (name == "wheel") wheel = mesh;
        else if (name == "rudder") rudder = mesh;
        else if (name.startsWith("rudder") && last < 2) rudders[last] = mesh;
        else if (name == "oar0") oars[0] = mesh;
        else if (name == "oar1") oars[1] = mesh;
        else if (name.startsWith("yard") && last < kSails) yards[last] = mesh;
        else if (name.startsWith("spars") && last < kSails) yards[last] = mesh;
        else if (name.startsWith("bundle") && last < kSails) bundles[last] = mesh;
        else if (name.startsWith("rigging") && last < kMasts) rigging[last] = mesh;
        else if (name.startsWith("door") && last < 2) doors[last] = mesh;
        else if (name.startsWith("on")) {
            u32 part = 0;
            for (u32 i = 2; i < name.size() && name[i] >= '0' && name[i] <= '9'; ++i) part = part * 10 + static_cast<u32>(name[i] - '0');
            if (part < plan.repairs.size()) extras.push(Extra{mesh, part});
        }
    }
}

const BreakableModel& ShipKit::hull() const { return shape() ? shape()->model : model; }

bool ShipKit::surface(StringView name, const LinearColor& tint, render::MaterialDesc& out) const {
    for (const Surface& known : m_surfaces) {
        if (known.name.view() != name || !known.file.get()) continue;
        out = known.file.get()->desc;
        out.baseColor = {out.baseColor.r * tint.r, out.baseColor.g * tint.g, out.baseColor.b * tint.b, out.baseColor.a};
        return true;
    }
    return false;
}

asset::AssetHandle<Model> ShipKit::figureModel(Figure which) const {
    static constexpr const char* kFiles[] = {"Eagle", "Dragon", "Lion", "Horse", "Serpent", "Swan", "Skull", "SeaKing", "Spirit"};
    if (!m_library || !shape() || which >= Figure::None) return {};
    const u32 kind = models::findKind(String::format("Ship/Figure%s", kFiles[static_cast<u32>(which)]).view());
    return m_library->load(kind, models::versionBy(kind, m_version));
}

render::MeshId ShipKit::figure(Figure which) const {
    if (which == Figure::None || m_figures.empty()) return render::kInvalidMesh;
    render::MeshId& mesh = m_figures[static_cast<u32>(which)];
    if (mesh != render::kInvalidMesh) return mesh;
    const geometry::Mesh sculpture = sculptFigure(which);
    Array<geometry::MeshLod> lods;
    geometry::makeModelLods(sculpture, lods);
    mesh = m_engine->scene().addMesh(sculpture, "Figurehead", lods.span());
    return mesh;
}

render::MeshId ShipKit::patch(u32 part) const {
    if (part >= m_patches.size() || plan.repairs[part].how != ShipPlan::Mending::Boards) return render::kInvalidMesh;
    if (m_patches[part] == render::kInvalidMesh && shape()) {
        for (const ShipShape::Piece& piece : shape()->pieces) {
            if (!(piece.name == "patch")) continue;
            const ShipPlan::Repair& repair = plan.repairs[part];
            const Vec3 size{2.0f * repair.size.x / 1.2f, 2.0f * (repair.size.y + 0.09f) / 0.56f, 1.0f};
            geometry::Mesh boards;
            boards.append(piece.mesh, repair.patch.toMat4() * Transform{{}, {}, size}.toMat4());
            if (repair.inside) boards.append(piece.mesh, repair.patch.toMat4() * Transform{{0, 0, -0.09f}, about({1, 0, 0}, kPi), size}.toMat4());
            return m_patches[part] = m_engine->scene().addMesh(boards, "Patch");
        }
    }
    if (m_patches[part] == render::kInvalidMesh) m_patches[part] = m_engine->scene().addMesh(buildPatch(plan, part), "Patch");
    return m_patches[part];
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

void Ship::dress(const ShipLook& look) {
    if (!m_engine) return;
    const ShipShape* const shape = m_kit->shape();
    const ShipLook before = m_look;
    m_look = look;
    if (m_engine->headless()) return;
    render::Scene& scene = m_engine->scene();
    const bool first = m_painted != m_kit;
    if (first) {
        m_painted = m_kit;
        m_materials.clear();
        for (u32 i = 0; i < kStuffs; ++i) m_materials.push(scene.addMaterial({}));
        m_plain = scene.addMaterial({}), m_emblem = scene.addMaterial({}), m_bundle = scene.addMaterial({}), m_flag = scene.addMaterial({});
        for (u32 i = kStuffs; shape && i < shape->looks.size(); ++i) m_materials.push(shape->looks[i].sail ? m_bundle : scene.addMaterial({}));
        for (render::TextureId& picture : m_pictures) picture = render::kNoTexture;
    }
    const WoodKind& kind = woodKinds()[look.wood % woodKinds().size()];
    const SidePaint& paint = sidePaints()[look.paint % sidePaints().size()];
    const SailDesign& design = sailDesigns()[look.sails % sailDesigns().size()];
    const SailDesign& banner = flagDesigns()[look.flag % flagDesigns().size()];
    const CannonFinish& cannon = cannonFinishes()[look.cannons % cannonFinishes().size()];
    const FigureFinish& finish = figureFinishes()[look.finish % figureFinishes().size()];
    const auto tinted = [&](u32 stuff, render::MaterialDesc desc, u32 color, f32 brighter = 1.35f) {
        const LinearColor tint = colorFromHex(color);
        desc.baseColor = {tint.r * brighter, tint.g * brighter, tint.b * brighter, 1};
        scene.setMaterial(m_materials[stuff], desc);
    };
    const auto plain = [&](u32 stuff, u32 color, f32 roughness, f32 metallic) {
        render::MaterialDesc desc;
        desc.baseColor = colorFromHex(color), desc.roughness = roughness, desc.metallic = metallic;
        scene.setMaterial(m_materials[stuff], desc);
    };
    tinted(kHull, m_kit->base.boards, kind.hull), tinted(kBottom, m_kit->base.boards, kind.bottom), tinted(kDeck, m_kit->base.boards, kind.deck);
    tinted(kTimber, m_kit->base.wood, kind.timber), tinted(kDark, m_kit->base.wood, kind.dark);
    tinted(kPaint, m_kit->base.boards, paint.ground), tinted(kSplit, m_kit->base.boards, 0xB88A55), tinted(kPatch, m_kit->base.boards, kind.patch, 1.5f);
    tinted(kCarriage, m_kit->base.wood, cannon.carriage ? cannon.carriage : kind.timber);
    plain(kGold, paint.metal, 0.3f, 1.0f), plain(kIron, 0x2B2D31, 0.42f, 0.85f), plain(kRope, 0x5E4B33, 0.95f, 0.0f);
    plain(kGun, cannon.barrel, cannon.roughness, cannon.metallic), plain(kGunTrim, cannon.rings, 0.28f, 1.0f), plain(kFigure, finish.color, finish.roughness, finish.metallic);
    render::MaterialDesc glass;
    glass.baseColor = {0.5f, 0.32f, 0.1f, 1}, glass.roughness = 0.12f, glass.emissive = {1.0f, 0.55f, 0.18f, 1}, glass.emissiveIntensity = 1400.0f;
    scene.setMaterial(m_materials[kGlass], glass);
    if (shape) {
        // The same colors on the surfaces of the library. Guns, glass and the band keep the program's own.
        const u32 colors[] = {kind.hull, kind.bottom, 0, kind.deck, kind.timber, kind.dark, paint.metal, 0, 0, 0xB88A55, 0, paint.ground, 0, 0, 0, finish.color, kind.patch};
        static_assert(sizeof(colors) / sizeof(colors[0]) == kStuffs);
        for (u32 i = 0; i < shape->looks.size(); ++i) {
            const ShipShape::Look& piece = shape->looks[i];
            const u32 stuff = piece.stuff;
            if (piece.sail || stuff == kBand || stuff == kGlass || stuff == kCarriage || stuff == kGun || stuff == kGunTrim) continue;
            const StringView surface = stuff == kFigure ? StringView(finish.metallic > 0.5f ? "Gold" : "WoodPainted") : piece.surface.view();
            LinearColor tint{1, 1, 1, 1};
            if (piece.cloth) tint = against(surface, paint.ground, 0.85f);
            else if (stuff < kStuffs && colors[stuff]) tint = against(surface, colors[stuff], stuff == kPaint || stuff == kFigure ? 1.0f : 0.8f);
            render::MaterialDesc desc;
            if (m_kit->surface(surface, tint, desc)) scene.setMaterial(m_materials[i], desc);
        }
    }

    // What is painted takes a moment, so only what is new
    const auto picture = [&](u32 slot, render::MaterialId material, render::MaterialDesc desc, const asset::Image& image) {
        const render::TextureId old = m_pictures[slot];
        desc.baseColorTexture = m_pictures[slot] = scene.addTexture(image, true);
        scene.setMaterial(material, desc);
        if (old != render::kNoTexture) scene.removeTexture(old);
    };
    if (first || before.paint != look.paint) picture(0, m_materials[kBand], m_kit->base.side, paintStripe(paint, m_kit->base.planks));
    if (first || before.sails != look.sails) {
        const f32 aspect = kSailSize.x / kSailSize.y;
        picture(1, m_plain, m_kit->base.sail, paintSail(design, m_kit->base.canvas, 1024, 512, aspect, false));
        picture(2, m_emblem, m_kit->base.sail, paintSail(design, m_kit->base.canvas, 1024, 512, aspect, true));
        render::MaterialDesc rolled = m_kit->base.sail;
        rolled.baseColor = colorFromHex(design.cloth);
        scene.setMaterial(m_bundle, rolled);
    }
    if (first || before.flag != look.flag) {
        render::MaterialDesc desc;
        desc.roughness = 0.9f, desc.doubleSided = true;
        picture(3, m_flag, desc, paintSail(banner, m_kit->base.canvas, 384, 256, 1.5f, true));
    }
    if (m_figureShown < m_hung.size() && m_engine->world().alive(m_hung[m_figureShown].entity)) {
        if (shape) {
            if (before.figure != look.figure) showFigure();
        } else {
            MeshRenderer* const shown = m_engine->world().getMut<MeshRenderer>(m_hung[m_figureShown].entity);
            shown->mesh = m_kit->figure(static_cast<Figure>(look.figure % figureNames().size()));
            shown->visible = shown->mesh != render::kInvalidMesh;
        }
    }
}

// One of the library, all of it of kFigure
void Ship::showFigure() {
    ModelAsset model(m_kit->figureModel(static_cast<Figure>(m_look.figure % figureNames().size())));
    for (u32 i = 0; i < 4; ++i) model.looks.push(m_materials[kFigure]);
    m_engine->world().add(m_hung[m_figureShown].entity, move(model));
}

u32 Ship::hang(render::MeshId mesh, u32 part, Transform place, Entity parent) {
    ecs::World& world = m_engine->world();
    MeshRenderer shown;
    shown.mesh = mesh;
    shown.materials = m_materials;
    shown.visible = mesh != render::kInvalidMesh;
    const Entity made = world.create(LocalTransform{place}, move(shown));
    ecs::setParent(world, made, parent.isNull() ? entity : parent);
    m_hung.push({made, part, place, !parent.isNull()});
    return m_hung.size() - 1;
}

void Ship::create(Engine& engine, const ShipKit& kit, Vec3 at, f32 facing, const ShipLook& look) {
    destroy();
    m_engine = &engine, m_kit = &kit;
    m_hung.clear();
    dress(look);
    orders = {};
    m_wheel = m_set = m_brace = m_swing = m_door = m_row = m_stroke = m_out = 0.0f, m_lost = 0, m_velocity = {}, m_spin = 0.0f;
    for (f32& a : m_angles) a = 0.0f;
    for (Gun& gun : guns) gun = {};
    m_place = m_next = Transform{at, about(kUp, facing), Vec3{1.0f}};
    m_random = Pcg32(17 + look.sails * 5);
    m_version = m_patched = 0, m_mended = 0.0f, m_job = kMaxU32;
    m_damaged.clear();

    Breakable breakable;
    breakable.model = &kit.hull();
    breakable.materials = m_materials;
    breakable.desc.density = 520.0f;
    breakable.desc.toughness = 9000.0f;
    breakable.desc.crackRadius = 1.0f;
    breakable.desc.material.friction = 0.7f;
    breakable.desc.material.restitution = 0.05f;
    static u32 ships = 0;
    m_group = 0x5EA00000u + ++ships % 0xFFFFFu;
    breakable.desc.filter.mask = ~ShipKit::kDoorLayer;
    breakable.desc.filter.group = m_group;
    breakable.desc.debrisMass = 90.0f;
    breakable.desc.debrisFilter.layers = ShipKit::kDebrisLayer;
    ecs::World& world = engine.world();
    entity = world.create(LocalTransform{m_place}, move(breakable), SailingVessel{.desc = &kit.vessel, .skin = &kit.plan.skin, .dry = &kit.plan.dry});

    const ShipPlan& plan = kit.plan;
    const bool great = plan.kind == ShipKind::GreatShip;
    for (u32 i = 0; i < plan.sailCount; ++i) {
        const ShipPlan::SailSpot& spot = plan.sails[i];
        m_yards[i] = hang(kit.yards[i], spot.part, Transform::fromTranslation(spot.pivot));
        m_bundles[i] = hang(kit.bundles[i], spot.part, Transform{{}, spot.lean, Vec3{1.0f}}, m_hung[m_yards[i]].entity);
        if (!kit.shape()) {
            world.getMut<MeshRenderer>(m_hung[m_bundles[i]].entity)->materials.clear();
            world.getMut<MeshRenderer>(m_hung[m_bundles[i]].entity)->materials.push(m_bundle);
        }
        m_sails[i] = makeUnique<Cloth>();
        // The picture on two of them, in the middle; the others show only its cloth
        const f32 wide = 2.0f * max(spot.corners[3].x, spot.corners[1].x) / kSailSize.x;
        const auto uv = [&](Vec3 p, f32 u, f32 v) { return spot.square ? Vec2{0.5f + (u - 0.5f) * min(wide, 1.0f), v} : Vec2{(p.x + p.z) / kSailSize.x, -p.y / kSailSize.y}; };
        makeCloth(*m_sails[i], spot.columns, spot.rows, i == 1 || i == 2 || !great ? m_emblem : m_plain, uv, [&](f32 u, f32 v) { return corner(i, u, v, 1.0f); }, 0.5f);
        world.getMut<SoftBody>(m_sails[i]->entity)->tears = true;
    }
    if (great) {
        for (u32 m = 0; m < plan.mastCount; ++m) m_rigging[m] = hang(kit.rigging[m], plan.masts[m].lower, Transform{});
    } else {
        m_wheelShown = m_rudderShown = m_figureShown = kMaxU32;
        for (u32 i = 0; i < plan.rudders.size() && i < 2; ++i) m_ruddersShown[i] = hang(kit.rudders[i], plan.rudders[i].part, plan.rudders[i].place);
        m_oarsShown = m_hung.size();
        for (const ShipPlan::Oar& oar : plan.oars) hang(kit.oars[oar.bank], plan.oarPart, Transform::fromTranslation(oar.lock));
        m_linesShown = m_hung.size();
        for (u32 i = 0; i < plan.lines.size(); ++i) {
            const u32 rope = hang(kit.line, plan.masts[0].upper, Transform{});
            if (m_materials.empty()) continue;
            Array<render::MaterialId>& materials = world.getMut<MeshRenderer>(m_hung[rope].entity)->materials;
            materials.clear(), materials.push(m_materials[kRope]);
        }
    }
    for (u32 g = 0; g < plan.gunCount; ++g) m_barrels[g] = hang(kit.barrel, plan.guns[g].part, Transform::fromTranslation(plan.guns[g].at));
    if (great) m_wheelShown = hang(kit.wheel, plan.helmPart, Transform::fromTranslation(plan.helm)), m_rudderShown = hang(kit.rudder, plan.rudderPart, Transform::fromTranslation(plan.rudder));
    for (u32 d = 0; d < plan.doorCount; ++d) m_doorsShown[d] = hang(kit.doors[d], plan.doors[d].part, Transform::fromTranslation(plan.doors[d].hinge));
    for (const ShipKit::Extra& extra : kit.extras) hang(extra.mesh, extra.part, Transform{});
    if (const ShipShape* const shape = kit.shape()) {
        // Lanterns in the cabin and below the deck
        for (u32 i = 0; i < shape->lights.size(); ++i) {
            LightSource glow;
            glow.light.color = {1, 0.76f, 0.46f, 1}, glow.light.range = 6.5f, glow.light.intensity = 110.0f, glow.light.castShadows = false;
            const Entity lamp = world.create(LocalTransform{Transform::fromTranslation(shape->lights[i])}, glow, LightFlicker{.intensity = 110.0f, .amount = 0.4f, .phase = static_cast<f32>(i) * 17.0f});
            ecs::setParent(world, lamp, entity);
        }
    }
    if (great) m_figureShown = hang(kit.shape() ? render::kInvalidMesh : kit.figure(static_cast<Figure>(look.figure % figureNames().size())), plan.figurePart, Transform{plan.figure, {}, Vec3{1.25f}});
    if (great && !m_materials.empty()) {
        Array<render::MaterialId>& materials = world.getMut<MeshRenderer>(m_hung[m_figureShown].entity)->materials;
        materials.clear(), materials.push(m_materials[kFigure]);
        if (kit.shape()) showFigure();
    }
    for (u32 f = 0; f < plan.flagCount; ++f) {
        m_flags[f] = makeUnique<Cloth>();
        const Vec3 foot = plan.flags[f] + (f == 0 ? Vec3{0, 0.15f, 0} : Vec3{0, 1.0f, 0.36f});
        const f32 wide = f == 0 ? flagWide(plan) : 1.9f;
        makeCloth(*m_flags[f], 11, 8, m_flag, [](Vec3, f32 u, f32 v) { return Vec2{u, v}; }, [&](f32 u, f32 v) { return foot + Vec3{0, (1.0f - v) * wide * 0.62f, u * wide + (f == 1 ? (1.0f - v) * 0.36f : 0.0f)}; }, 0.12f);
    }
    // What it leaves on the water
    const auto wake = [&](Vec3 where, const Wake& how) { ecs::setParent(world, world.create(LocalTransform{Transform::fromTranslation(where)}, how), entity); };
    if (great) {
        wake({0, 0, 9.3f}, {.width = 1.7f, .spreads = 0.16f, .strength = 0.75f, .speed = 5.0f, .seconds = 22.0f});
        wake({0, 0, -8.4f}, {.width = 1.6f, .spreads = 0.95f, .strength = 0.8f, .speed = 4.5f, .seconds = 9.0f, .hollow = true});
    } else {
        // As wide as she is where the water leaves her, and where her bow opens it
        const f32 bow = plan.table.box.min.z, stern = plan.table.box.max.z, full = plan.width(0.0f, 0.0f);
        wake({0, 0, stern - 0.9f}, {.width = 0.5f * full, .spreads = 0.1f, .strength = 0.7f, .speed = 4.5f, .seconds = plan.kind == ShipKind::FishingBoat ? 13.0f : 18.0f});
        wake({0, 0, lerp(bow, stern, 0.14f)}, {.width = plan.width(0.0f, lerp(bow, stern, 0.14f)) + 0.15f, .spreads = 0.5f + 0.15f * full, .strength = 0.7f, .speed = 4.5f, .seconds = 7.0f, .hollow = true});
    }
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
    carryPeople(false);
    for (physics::BodyId& leaf : m_leaves) {
        if (m_engine->physics().alive(leaf)) m_engine->physics().destroyBody(leaf);
        leaf = {};
    }
    if (world.alive(entity)) world.destroyRecursive(entity);
    m_engine = nullptr;
}

void Ship::makeCloth(Cloth& cloth, u32 columns, u32 rows, render::MaterialId material, FunctionRef<Vec2(Vec3 p, f32 u, f32 v)> uv, FunctionRef<Vec3(f32 u, f32 v)> at, f32 weight) {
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
            shown.uvs.push(uv(p, u, v));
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
    const bool sails = m_kit->plan.sailCount > 0;
    if (ship && sails && orders.trims) wanted = ship->bestAngle(min(2u, m_kit->plan.sailCount - 1));
    if (ship && sails) m_brace = towards(m_brace, clamp(wanted, -m_kit->vessel.sails[0].mostAngle, m_kit->vessel.sails[0].mostAngle), 0.32f * dt);
    if (ship) {
        const Vec3 felt = conjugate(m_place.rotation).rotate(ship->wind());
        m_swing = towards(m_swing, clamp(felt.x * 0.12f, -0.42f, 0.42f), 0.5f * dt); // away from the wind
        ship->rudder = m_wheel;
    }
    turnDoors(dt);
    carryPeople();
    const ShipPlan& plan = m_kit->plan;
    for (u32 i = 0; i < plan.sailCount; ++i) sail(i, dt);
    row(dt);
    for (u32 f = 0; f < plan.flagCount; ++f) {
        Cloth& flag = *m_flags[f];
        const Vec3 foot = m_kit->plan.flags[f] + (f == 0 ? Vec3{0, 0.15f, 0} : Vec3{0, 1.0f, 0.36f});
        const f32 high = (f == 0 ? flagWide(plan) : 1.9f) * 0.62f;
        const Transform at = f == 0 ? carrier(plan.masts[plan.flagMast].upper) : m_next;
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
    if (thing && thing->version() != m_version) survey();
    if (ship) ship->pump = lost ? 0.0f : pumps;
    if (!m_works) m_mended = 0.0f, m_job = kMaxU32;
    m_works = false;
    if (thing && !thing->intact()) {
        for (Hung& hung : m_hung) {
            if (hung.loose || thing->groupOf(hung.part) == 0) continue;
            const Entity piece = m_engine->pieceOf(entity, hung.part);
            if (piece.isNull() || !world.alive(hung.entity)) continue;
            hung.loose = true;
            hung.place.translation -= thing->data().pieces()[hung.part].center;
            ecs::setParent(world, hung.entity, piece);
            world.getMut<LocalTransform>(hung.entity)->value.translation -= thing->data().pieces()[hung.part].center;
        }
        for (u32 m = 0; m < plan.mastCount && plan.kind == ShipKind::GreatShip; ++m) {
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

// The middle of a leaf. Open, it stands along the ship, inside.
Transform Ship::leaf(u32 door) const {
    const ShipPlan::Door& spot = m_kit->plan.doors[door];
    const Quat turned = about(kUp, spot.side * 1.65f * smoothstep(0.0f, 1.0f, m_door));
    return Transform{spot.hinge + turned.rotate({-spot.side * kDoorWide * 0.5f, kDoorHigh * 0.5f, 0}), turned, Vec3{1.0f}};
}

void Ship::turnDoors(f32 dt) {
    m_door = towards(m_door, orders.door ? 1.0f : 0.0f, 1.2f * dt);
    physics::World& physics = m_engine->physics();
    for (u32 d = 0; d < m_kit->plan.doorCount; ++d) {
        const bool there = physics.alive(m_leaves[d]);
        if (!holds(m_kit->plan.doors[d].part)) { // it has gone with the wall
            if (there) physics.destroyBody(m_leaves[d]);
            continue;
        }
        if (!there) {
            physics::BodyDesc body;
            body.type = physics::BodyType::Kinematic;
            body.shape = physics::Shape::makeBox({kDoorWide * 0.5f - 0.01f, kDoorHigh * 0.5f - 0.01f, 0.03f});
            body.filter.layers = ShipKit::kDoorLayer;
            const Transform now = m_place * leaf(d);
            body.position = now.translation, body.rotation = now.rotation;
            body.userData = entity.bits();
            m_leaves[d] = physics.createBody(body);
        }
        const Transform at = m_next * leaf(d);
        physics.moveKinematic(m_leaves[d], physics::Pose{at.translation, at.rotation}, dt);
    }
}

// Characters are capsules that nothing can push away. They find their way around the parts of the ship by themselves and rest
// on it with their weight; but where they touch it nevertheless, because it rolls, they would tip it over and break it.
void Ship::carryPeople(bool exists) {
    physics::World& physics = m_engine->physics();
    m_engine->world().each<const Character>([&](Entity who, const Character& character) {
        const physics::CharacterController* const controller = m_engine->characterOf(who);
        if (!controller || !physics.alive(controller->body())) return;
        const physics::BodyId id = controller->body();
        physics::CollisionFilter filter = physics.body(id).filter;
        const Vec3 at = physics.body(id).position, p = toShip(at);
        const bool near = exists && abs(p.x) < 7.0f && abs(p.y) < 18.0f && abs(p.z) < 16.0f;
        u32 group = filter.group;
        if (near && (group == character.desc.filter.group || aboard(at))) group = m_group; // or it belongs to the ship beside this one
        else if (!near && group == m_group) group = character.desc.filter.group;
        if (group == filter.group) return;
        filter.group = group;
        physics.setFilter(id, filter);
    });
}

bool Ship::nearDoor(Vec3 feet, f32 reach) const {
    const Vec3 p = toShip(feet), hinge = m_kit->plan.doors[0].hinge;
    return m_kit->plan.doorCount > 0 && length(p - Vec3{0, hinge.y, hinge.z}) < reach && (holds(m_kit->plan.doors[0].part) || holds(m_kit->plan.doors[1].part));
}

// A rope from the sail or its yard to the hull, in one piece: it goes along with both
void Ship::showLines() {
    const ShipPlan& plan = m_kit->plan;
    const ShipPlan::SailSpot& spot = plan.sails[0];
    ecs::World& world = m_engine->world();
    const bool stands = mastStands(0);
    for (u32 i = 0; i < plan.lines.size(); ++i) {
        const Entity rope = m_hung[m_linesShown + i].entity;
        if (!world.alive(rope)) continue;
        const ShipPlan::Line& line = plan.lines[i];
        MeshRenderer* const shown = world.getMut<MeshRenderer>(rope);
        shown->visible = shown->mesh != render::kInvalidMesh && stands && (line.from >= 4 || m_set > 0.06f);
        if (!shown->visible) continue;
        const Vec3 from = line.from < 4 ? corner(0, line.from % 2 ? 1.0f : 0.0f, line.from / 2 ? 1.0f : 0.0f, m_set)
                                        : spot.pivot + about(kUp, m_angles[0]).rotate(line.from == 4 ? spot.corners[0] : spot.corners[1]) + Vec3{0, 0.05f, 0};
        const Vec3 way = line.to - from;
        const f32 size = length(way);
        world.getMut<LocalTransform>(rope)->value = Transform{(from + line.to) * 0.5f, Quat::fromTo(kUp, way / max(size, 1e-3f)), {0.013f, size, 0.013f}};
    }
}

void Ship::stroke(f32 phase, f32 height, f32 length, f32& ahead, f32& down) {
    constexpr f32 kPull = 0.42f, kReach = 0.46f;
    const f32 p = phase - floor(phase);
    const bool pulls = p < kPull;
    const f32 t = pulls ? p / kPull : (p - kPull) / (1.0f - kPull);
    ahead = kReach * (pulls ? cos(kPi * t) : -cos(kPi * t));
    // Below the water while it pulls, in and out at the ends, and well above it on the way back
    const f32 under = pulls ? 0.3f * smoothstep(0.0f, 0.18f, t) * (1.0f - smoothstep(0.86f, 1.0f, t)) : -0.42f * sin(kPi * t);
    down = asin(clamp((height + under) / max(length, 0.5f), -0.9f, 0.9f));
}

// How hard they pull, and what that does. (Astern the voyage does it, for all ships alike.)
void Ship::row(f32 dt) {
    const ShipPlan& plan = m_kit->plan;
    physics::Vessel* const ship = vessel();
    if (plan.oars.empty()) return;
    const f32 wanted = sunk() ? 0.0f : clamp(orders.row, -1.0f, 1.0f);
    m_out = towards(m_out, plan.rowsAlways || plan.oarsOnly() || abs(wanted) > 0.02f ? 1.0f : 0.0f, 0.8f * dt);
    m_row = towards(m_row, m_out < 0.9f ? 0.0f : wanted, 0.7f * dt);
    const Rowing how = rowingOf(plan.kind);
    const f32 before = m_stroke;
    m_stroke += (m_row < 0.0f ? -1.0f : 1.0f) * saturate(abs(m_row) * 3.0f) * lerp(0.55f, 1.0f, abs(m_row)) / how.seconds * dt;
    if (ship) ship->push = m_row > 0.0f ? m_row * how.power * saturate((how.speed - ship->speed()) / (0.4f * how.speed)) : 0.0f;
    if (abs(m_row) < 0.05f || floor(before) == floor(m_stroke) || m_engine->headless()) return;
    // The blades go in: rings of foam, not one for each, since the water has room for a hundred only
    for (u32 i = 0; i < plan.oars.size(); ++i) {
        const ShipPlan::Oar& oar = plan.oars[i];
        if ((plan.oars.size() > 6 && (oar.bank > 0 || i % 5 != 0)) || (plan.paddled && !(manned >> i & 1))) continue;
        const Vec3 blade = plan.paddled ? Vec3{oar.side * 0.2f, 0, -0.5f} : Vec3{oar.side * plan.oarLength[oar.bank] * 0.9f, 0, plan.oarsOnly() ? -0.6f : -0.9f};
        m_engine->foam({.at = toWorld(oar.lock + blade), .radius = 0.28f, .spreads = 0.35f, .strength = 0.6f, .seconds = 1.6f});
    }
    m_engine->playAt(toWorld({0, 0, 0}), m_kit->splashes[0], 0.13f, 1.35f + 0.2f * m_random.nextFloat(), 7.0f);
}

Transform Ship::oar(u32 index) const {
    const ShipPlan& plan = m_kit->plan;
    if (plan.paddled) return paddle(index);
    const f32 works = saturate(abs(m_row) * 3.0f), out = smoothstep(0.0f, 1.0f, m_out);
    const ShipPlan::Oar& oar = plan.oars[index];
    // Nobody pulls exactly as the one beside them
    const f32 own = plan.oarsOnly() ? 0.0f : 0.012f * sin(static_cast<f32>(index) * 2.399f);
    f32 ahead = 0.0f, down = 0.0f;
    const f32 long_ = plan.oarLength[oar.bank];
    stroke(m_stroke + own + 0.05f * static_cast<f32>(oar.bank), oar.lock.y, long_, ahead, down);
    // The side to which she turns pulls less
    ahead *= 1.0f - 0.55f * max(0.0f, -m_wheel * oar.side);
    const f32 rests = asin(clamp((oar.lock.y - 0.3f) / long_, -0.5f, 0.5f));
    if (plan.oarsOnly() && index < 2) ahead *= reaches[index], down = lerp(rests, down, reaches[index]); // and dips less deep
    ahead = lerp(0.0f, ahead, works), down = lerp(rests, down, works);
    // Taken in: they lie along the edge, their blades toward the stern
    const f32 aft = atan2(1.8f, plan.width(oar.lock.y - 0.15f, min(oar.lock.z + 1.8f, plan.table.box.max.z - 0.1f)) - plan.width(oar.lock.y - 0.15f, oar.lock.z));
    ahead = lerp(-aft, ahead, out), down = lerp(-0.03f, down, out);
    return {oar.lock, about(kUp, oar.side > 0.0f ? ahead : kPi - ahead) * about({0, 0, 1}, -down), Vec3{1.0f}};
}

// Both hands are on it. The blade goes in ahead, aft along the side, out behind them and forward again above the water, swung outwards
Transform Ship::paddle(u32 index) const {
    const ShipPlan& plan = m_kit->plan;
    const ShipPlan::Oar& oar = plan.oars[index];
    const f32 s = oar.side;
    Vec3 at, way;
    if (!(manned >> index & 1)) at = {s * 0.1f, plan.deck + 0.07f, oar.lock.z}, way = {s * 0.05f, 0.0f, 1.0f};
    else {
        constexpr f32 kPull = 0.52f;
        const f32 p = m_stroke - floor(m_stroke);
        const bool pulls = p < kPull;
        const f32 t = pulls ? p / kPull : (p - kPull) / (1.0f - kPull), eased = t * t * (3.0f - 2.0f * t), aft = pulls ? eased : 1.0f - eased, high = pulls ? 0.0f : sin(kPi * t);
        const f32 far = index < 2 ? reaches[index] : 1.0f, tilt = lerp(0.6f, -0.5f, aft) * far;
        at = oar.lock + Vec3{s * 0.06f * high, 0.28f * high, lerp(-0.24f, 0.2f, aft)} * far;
        way = {s * (0.34f + 0.45f * high), -cos(tilt), -sin(tilt)};
        // While they rest it lies across the boat, before them
        const f32 works = saturate(abs(m_row) * 3.0f);
        at = lerp(Vec3{s * 0.22f, oar.lock.y + 0.05f, oar.lock.z}, at, works), way = lerp(Vec3{s, -0.05f, -0.12f}, way, works);
    }
    const Vec3 x = normalize(way), behind = abs(x.z) > 0.95f ? kUp : Vec3{0, 0, 1}, z = normalize(behind - x * dot(behind, x));
    return {at, Quat::fromMat3(Mat3::fromColumns(x, cross(z, x), z)), Vec3{1.0f}};
}

void Ship::showOars(f32) {
    ecs::World& world = m_engine->world();
    for (u32 i = 0; i < m_kit->plan.oars.size(); ++i) {
        const Entity shown = m_hung[m_oarsShown + i].entity;
        if (!world.alive(shown) || m_hung[m_oarsShown + i].loose) continue;
        world.getMut<LocalTransform>(shown)->value = oar(i);
    }
}

void Ship::update(f32 dt) {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    const auto place = [&](u32 index, Quat rotation, Vec3 shift = {}) {
        const Hung& hung = m_hung[index];
        if (!world.alive(hung.entity)) return;
        LocalTransform* const local = world.getMut<LocalTransform>(hung.entity);
        local->value.translation = hung.place.translation + shift;
        local->value.rotation = rotation;
    };
    const ShipPlan& plan = m_kit->plan;
    for (u32 i = 0; i < plan.sailCount; ++i) {
        place(m_yards[i], about(kUp, m_angles[i]));
        const f32 rolled = 1.0f - m_set;
        if (LocalTransform* const local = world.getMut<LocalTransform>(m_hung[m_bundles[i]].entity)) local->value.scale = Vec3{1.0f, 0.3f + 0.7f * rolled, 0.3f + 0.7f * rolled};
    }
    if (plan.kind != ShipKind::GreatShip) {
        // A blade that swings to the left takes the bow to the left; the tiller goes the other way
        for (u32 i = 0; i < plan.rudders.size() && i < 2; ++i) place(m_ruddersShown[i], plan.rudders[i].place.rotation * about(kUp, -m_wheel * 0.55f));
        showOars(dt), showLines();
        for (u32 d = 0; d < plan.doorCount; ++d) place(m_doorsShown[d], leaf(d).rotation);
        return;
    }
    place(m_wheelShown, about({0, 0, 1}, m_wheel * 4.2f));
    place(m_rudderShown, about(kUp, m_wheel * 0.6f));
    for (u32 d = 0; d < 2; ++d) place(m_doorsShown[d], leaf(d).rotation);
    for (u32 g = 0; g < kGuns; ++g) {
        const f32 side = m_kit->plan.guns[g].side;
        const Quat turned = about(kUp, -side * kHalfPi + guns[g].turn) * about({1, 0, 0}, guns[g].elevation);
        place(m_barrels[g], turned, turned.rotate({0, 0, guns[g].recoil}));
    }
}

// --- Patching -----------------------------------------------------------------------------------------------------------------------

void Ship::survey() {
    const physics::Destructible& thing = *m_engine->destructibleOf(entity);
    m_version = thing.version(), m_lost = 0;
    m_damaged.clear();
    // Those that touch the ship, or others that can come back before them
    Array<bool> there;
    for (u32 i = 0; i < m_kit->plan.repairs.size(); ++i) {
        there.push(thing.groupOf(i) == 0);
        m_lost += thing.groupOf(i) != 0;
    }
    if (m_lost == 0) return;
    for (bool more = true; more;) {
        more = false;
        for (const auto& bond : thing.data().bonds()) {
            if (there[bond.a] == there[bond.b]) continue;
            const u32 part = there[bond.a] ? bond.b : bond.a;
            if (m_kit->plan.repairs[part].how == ShipPlan::Mending::No) continue;
            there[part] = more = true;
            m_damaged.push(part);
        }
    }
}

Ship::Damage Ship::damage(Vec3 feet) const {
    Damage best;
    if (!m_engine || m_damaged.empty() || sunk()) return best;
    const Vec3 p = toShip(feet);
    if (!aboard(feet + Vec3{0, 0.2f, 0})) return best;
    const physics::Destructible* const thing = m_engine->destructibleOf(entity);
    if (!thing) return best;
    f32 nearest = 1.3f;
    // Below their feet they reach whatever is at their side of the ship
    const ShipPlan& plan = m_kit->plan;
    const bool lower = plan.rooms && p.y < plan.deck - 1.0f, edge = plan.width(lower ? p.y + 0.5f : max(p.y, plan.deck), p.z) - abs(p.x) < 1.5f;
    for (const u32 part : m_damaged) {
        const ShipPlan::Repair& repair = m_kit->plan.repairs[part];
        const Aabb& box = repair.box;
        const Vec3 middle = (box.min + box.max) * 0.5f;
        const bool below = box.max.y < p.y + 0.1f && middle.y < (!lower ? plan.deck : plan.floors.empty() ? kLowerDeck : plan.floors[max(plan.deckOf(p.y + 0.1f), 1u) - 1]) - 0.05f, leaks = m_kit->plan.skin[part] > 0.0f;
        Vec3 off = p + Vec3{0, 0.5f, 0};
        off -= clamp(off, box.min, box.max);
        if (below) {
            if (!edge || (abs(middle.x) > 0.3f && middle.x * p.x < 0.0f)) continue;
            off.x = 0.0f, off.y *= 0.05f;
        } else {
            off.y = max(abs(off.y) - 1.3f, 0.0f);
        }
        // The one that has been begun, then where the water comes in
        const f32 away = length(off);
        const f32 counts = away - (leaks ? 1.0f : 0.0f) - (part == m_job ? 3.0f : 0.0f);
        if (away > 1.3f || counts >= nearest) continue;
        bool touches = false; // the ship, as it is now
        for (const auto& bond : thing->data().bonds()) touches = touches || (bond.a == part && thing->groupOf(bond.b) == 0) || (bond.b == part && thing->groupOf(bond.a) == 0);
        if (!touches) continue;
        nearest = counts;
        best = {part, clamp(p + Vec3{0, 0.5f, 0}, box.min, box.max), leaks};
        if (below) best.at.x = middle.x;
    }
    return best;
}

bool Ship::mend(Vec3 feet, f32 dt) {
    const Damage next = damage(feet);
    if (!next) return false;
    if (next.part != m_job) m_job = next.part, m_mended = 0.0f;
    m_works = true;
    m_mended += dt, m_knock -= dt;
    const Vec3 at = toWorld(next.at);
    if (m_knock <= 0.0f) {
        m_knock = 0.32f + 0.1f * m_random.nextFloat();
        m_engine->playAt(at, m_kit->knock, 0.75f, 1.5f + 0.25f * m_random.nextFloat(), 6.0f);
    }
    if (m_mended < kMendTime) return true;
    m_mended = 0.0f, m_job = kMaxU32;
    const u32 part = next.part;
    Array<render::MaterialId> fresh;
    if (!m_materials.empty()) {
        for (u32 i = 0; i < kStuffs; ++i) fresh.push(m_materials[kPatch]);
    }
    if (m_engine->mend(entity, {&part, 1}, fresh.span()) == 0) return true;
    ++m_patched;
    nailOver(part);
    survey();
    m_engine->playAt(at, m_kit->knock, 1.0f, 0.95f, 8.0f);
    return true;
}

void Ship::nailOver(u32 part) {
    if (m_materials.empty()) return;
    // The boards of the last time have come back along with it.
    ecs::World& world = m_engine->world();
    const render::MeshId mesh = m_kit->patch(part);
    if (mesh == render::kInvalidMesh) return;
    for (const Hung& hung : m_hung) {
        if (hung.part != part || !world.alive(hung.entity)) continue;
        if (const MeshRenderer* const shown = world.get<MeshRenderer>(hung.entity); shown && shown->mesh == mesh) return;
    }
    hang(mesh, part, Transform{});
}

f32 Ship::yaw() const {
    const Vec3 ahead = m_place.rotation.rotate({0, 0, -1});
    return atan2(-ahead.x, -ahead.z);
}

bool Ship::sunk() const {
    const physics::Vessel* const ship = vessel();
    return ship && (ship->sunk() || ship->flooded() > 0.8f);
}

bool Ship::mastStands(u32 mast) const { return mast < m_kit->plan.mastCount && holds(m_kit->plan.masts[mast].lower) && holds(m_kit->plan.masts[mast].upper); }

bool Ship::aboard(Vec3 at) const {
    const Vec3 p = toShip(at);
    if (const ShipPlan& plan = m_kit->plan; plan.kind != ShipKind::GreatShip) {
        // On a galley's walks beyond the hull, too
        const f32 beyond = plan.rowsAlways ? 0.75f : 0.35f;
        if (p.y < plan.deck - (plan.deck > 0.5f ? 0.6f : 0.1f)) return abs(p.x) < plan.width(p.y, p.z);
        return p.z > plan.front && p.z < plan.back && p.y < 16.0f && abs(p.x) < plan.width(max(p.y, plan.deck), clamp(p.z, plan.front + 1.6f, plan.back - 1.6f)) + beyond;
    }
    // Below the deck only who is within the planks: others swim beside them.
    if (p.y < kDeckHeight - 0.6f) return p.z > -9.5f && p.z < 9.0f && abs(p.x) < hullWidth(p.y, p.z);
    return p.z > -11.5f && p.z < 10.8f && p.y < 16.0f && abs(p.x) < hullWidth(clamp(p.y, kDeckHeight, kQuarterdeck + 0.9f), p.z) + 0.3f;
}

bool Ship::sheltered(Vec3 feet) const {
    const ShipPlan& plan = m_kit->plan;
    const Vec3 p = toShip(feet);
    if (plan.kind == ShipKind::GreatShip) return p.y < kDeckHeight - 0.9f || (p.z > kQuarterFront + 0.1f && p.y < kQuarterdeck - 1.0f);
    if (plan.floors.empty()) return false;
    return p.y < plan.deck - 0.9f || (plan.hasCabin && p.z > plan.cabin.z + 0.1f && p.y < plan.deck + 1.2f && p.z < plan.back);
}

bool Ship::astern(Vec3 feet) const {
    const ShipPlan& plan = m_kit->plan;
    const Vec3 p = toShip(feet);
    return plan.rowsAlways && p.y > plan.deck - 0.3f && p.z > plan.helmFeet.z - 3.5f;
}

Vec3 Ship::way(Vec3 from, Vec3 to) const {
    const ShipPlan& plan = m_kit->plan;
    if (plan.ways.empty()) return to;
    const Vec3 a = toShip(from), b = toShip(to);
    const u32 here = plan.deckOf(a.y);
    Vec3 goal = b;
    if (plan.hasCabin) {
        // Up to the castle and down from it: whoever is high enough is on it, or on its stair
        const Vec3 foot = plan.castle.foot, top = plan.castle.top;
        const bool on = abs(a.x - foot.x) < 0.62f && a.z > foot.z + 0.1f && a.z < top.z - 0.1f && a.y > plan.deck - 0.2f;
        const auto up = [&](Vec3 p) { return p.y > (plan.deck + top.y) * 0.5f; };
        if (on && (a.y > plan.deck + 0.07f || up(b))) return toWorld(up(b) ? top : foot);
        if (up(a) != up(b)) {
            if (up(a)) return toWorld(abs(a.x - top.x) < 0.35f && abs(a.z - top.z) < 0.4f ? foot : top);
            if (here == 0 && abs(a.x - foot.x) < 0.35f && abs(a.z - foot.z) < 0.4f) return toWorld(top);
            goal = foot;
        } else if (up(a)) return to;
        // Beside its foot: toward the middle first, for the stair stands in the way aft
        const f32 inward = foot.x < 0.0f ? 1.0f : -1.0f;
        if (here == 0 && !up(b) && b.z > a.z && a.z > foot.z - 0.3f && a.z < top.z && (a.x - foot.x) * inward < 0.7f) return toWorld({foot.x + inward * 0.83f, a.y, foot.z});
        // In and out by the door
        const auto in = [&](Vec3 p) { return p.z > plan.cabin.z && p.y > plan.deck - 0.5f && !up(p); };
        if (here == 0 && in(a) != in(goal)) {
            const f32 side = in(a) ? 1.0f : -1.0f;
            const Vec3 before{0, plan.deck, plan.cabin.z + side * 0.65f}, behind{0, plan.deck, plan.cabin.z - side * 0.8f};
            if (abs(a.x) < 0.35f && abs(a.z - plan.cabin.z) < 0.95f) return toWorld(behind);
            goal = before;
        } else if (in(a)) return toWorld(goal);
    }
    const Vec3 wanted = goal;
    const u32 below = plan.deckOf(goal.y);
    const auto flat = [](Vec3 p, Vec3 q) { return length(Vec2{p.x - q.x, p.z - q.z}); };
    // On a stair: up it, or down it to the end
    for (u32 i = 0; i < plan.ways.size(); ++i) {
        const ShipPlan::Way& stair = plan.ways[i];
        const f32 dir = stair.foot.z > stair.top.z ? 1.0f : -1.0f, gone = (a.z - stair.top.z) * dir;
        if (abs(a.x - stair.top.x) < 0.62f && gone > 0.1f && gone < abs(stair.foot.z - stair.top.z) - 0.3f && a.y < stair.top.y + 0.2f && a.y > stair.foot.y + 0.12f) return toWorld(below <= i ? stair.top : stair.foot);
        // Just come down: out from under the opening before anything else
        if (here == i + 1 && below > i && abs(a.x - stair.top.x) < 0.62f && gone > abs(stair.foot.z - stair.top.z) - 1.5f && gone < abs(stair.foot.z - stair.top.z) - 0.85f) return toWorld(stair.foot);
    }
    // The first leads from the main deck to the one below, and so on
    if (here != below) {
        const ShipPlan::Way& stair = plan.ways[min(below > here ? here : here - 1, plan.ways.size() - 1)];
        const Vec3 begin = below > here ? stair.top : stair.foot, end = below > here ? stair.foot : stair.top;
        const f32 run = flat(begin, end), done = dot(Vec2{a.x - begin.x, a.z - begin.z}, Vec2{end.x - begin.x, end.z - begin.z}) / max(run * run, 1e-3f);
        if (abs(a.x - begin.x) < 0.4f && done > -0.1f && done < 0.5f) return toWorld(end); // right before it
        goal = begin;
    }
    // Below, between benches and cargo, everybody keeps to the middle until they are beside what they want
    const bool along = here > 0 && abs(goal.z - a.z) > 0.5f;
    bool level = false; // with something that stands in the middle
    if (along) goal.x = clamp(goal.x, -0.4f, 0.4f);
    // Around the openings in this deck, and the mast
    const auto around = [&](Vec3 middle, f32 wide, f32 deep) {
        const Vec2 d{goal.x - a.x, goal.z - a.z};
        level = level || abs(a.z - middle.z) < deep + 0.05f;
        // Does the way cross it?
        f32 t0 = 0.0f, t1 = 1.0f;
        const f32 lowX = middle.x - wide - a.x, highX = middle.x + wide - a.x, lowZ = middle.z - deep - a.z, highZ = middle.z + deep - a.z;
        const auto clip = [&](f32 low, f32 high, f32 move) {
            if (abs(move) < 1e-4f) return low < 0.0f && high > 0.0f;
            const f32 u = low / move, v = high / move;
            t0 = max(t0, min(u, v)), t1 = min(t1, max(u, v));
            return t0 < t1;
        };
        if (!clip(lowX, highX, d.x) || !clip(lowZ, highZ, d.y)) return false;
        // By the side that is nearer to both ends, or where they already are beside it
        const f32 from_ = a.x - middle.x, side = (abs(from_) > 0.8f * wide && abs(a.z - middle.z) < deep + 0.05f ? from_ : from_ + 2.0f * (goal.x - middle.x)) >= 0.0f ? 1.0f : -1.0f, x = middle.x + side * (wide + 0.12f);
        const bool beside = (a.x - middle.x) * side > wide - 0.05f;
        // Past the end that lies ahead; to somebody on the other side, past the one that is nearer to both
        const bool across = abs(goal.z - middle.z) < deep && (goal.x - middle.x) * side < 0.0f;
        const f32 ahead = (across ? a.z + goal.z > 2.0f * middle.z : goal.z > a.z) ? 1.0f : -1.0f;
        // Straight up to it first, since benches may stand beside the way; then aside; then past it
        const f32 edge = clamp(a.z, middle.z - deep - 0.1f, middle.z + deep + 0.1f);
        goal = beside ? Vec3{x, a.y, middle.z + ahead * (deep + 0.15f)} : abs(a.z - edge) > 0.15f ? Vec3{clamp(a.x, middle.x - 0.45f, middle.x + 0.45f), a.y, edge} : Vec3{x, a.y, edge};
        return true;
    };
    for (const ShipPlan::Way& stair : plan.ways) {
        const u32 above = plan.deckOf(stair.top.y);
        if (above != here && above + 1 != here) continue;
        // On its deck the coaming, with the way in before the top; on the one below the stair itself, with the way out at its foot
        const f32 dir = stair.foot.z > stair.top.z ? 1.0f : -1.0f, first = stair.top.z + dir * 0.5f, last = stair.foot.z - dir * (above == here ? 0.3f : 1.1f);
        if (around({stair.top.x, 0, (first + last) * 0.5f}, 1.05f, abs(last - first) * 0.5f + (above == here ? 0.32f : 0.15f))) return toWorld(goal);
    }
    if (around({0, 0, plan.masts[0].foot.z}, plan.masts[0].radius + 0.29f, 0.5f)) return toWorld(goal);
    if (along && !level && abs(a.x) > 0.55f) goal = {clamp(a.x, -0.4f, 0.4f), a.y, a.z};
    return toWorld(Vec3{goal.x, goal == wanted ? wanted.y : a.y, goal.z});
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
    if (holds(plan.helmPart)) offer(Kind::Helm, 0, plan.helmFeet, 0.0f);
    offer(Kind::Ropes, 0, plan.ropes, 0.0f);
    for (u32 g = 0; g < plan.gunCount; ++g) {
        if (usable(g)) offer(Kind::Gun, g, {plan.guns[g].at.x - plan.guns[g].side * 0.95f, kDeckHeight, plan.guns[g].at.z + 0.78f}, -plan.guns[g].side * kHalfPi); // beside it: it runs back
    }
    return best;
}

bool Ship::usable(u32 gun) const {
    if (!m_engine || gun >= m_kit->plan.gunCount || !holds(m_kit->plan.guns[gun].part)) return false;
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
    shot.mesh = m_kit->ball, shot.material = m_materials.empty() ? 0 : m_materials[kIron];
    shot.owner = entity, shot.kind = ShipKit::kCannonball;
    m_engine->shots().fire(shot);
    if (!m_engine->headless()) m_engine->effects().play(m_kit->blast, Transform{at, Quat::fromTo(kUp, way), Vec3{1.0f}}.toMat4());
    m_engine->playAt(at, m_kit->shots[m_random.nextU32() % 3], 1.0f, 0.93f + 0.14f * m_random.nextFloat(), 14.0f);
    return true;
}

} // namespace nt::packs::seafaring
