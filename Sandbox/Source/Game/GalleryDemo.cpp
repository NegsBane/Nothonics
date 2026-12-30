#include <Game/GalleryDemo.h>

#include <Nothonics/Core/CVar.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Packs/Nature/Forest.h>
#include <Nothonics/Packs/Nature/Plants.h>
#include <Nothonics/Packs/Nature/Rocks.h>
#include <Nothonics/Packs/Seafaring/Looks.h>
#include <Nothonics/Packs/Seafaring/ShipModel.h>

namespace sandbox {

using namespace nt;
using namespace nt::runtime;
namespace models = nt::packs::models;
namespace medieval = nt::packs::medieval;
namespace seafaring = nt::packs::seafaring;
namespace nature = nt::packs::nature;
using Part = GalleryScreen::Part;
using State = GalleryScreen::Facts::State;

namespace {

CVar<String> gShow("sandbox.galleryShow", "Buildings/House", "Gallery demo: the model at the start, such as Trees/Oak, Medieval/Crate or Seafaring/Ship");
CVar<i32> gVersion("sandbox.galleryVersion", 1, "Gallery demo: which version of it");
CVar<f32> gYaw("sandbox.galleryYaw", 35.0f, "Gallery demo: where the camera stands around the model, degrees; 0 is in front of it");
CVar<f32> gPitch("sandbox.galleryPitch", 20.0f, "Gallery demo: how high above the horizon the camera stands, degrees; below it under 0");
CVar<f32> gZoom("sandbox.galleryZoom", 0.0f, "Gallery demo: the camera comes this many notches of the wheel closer");
CVar<bool> gTurn("sandbox.galleryTurn", true, "Gallery demo: the camera goes around the model by itself");
CVar<bool> gGrid("sandbox.galleryGrid", true, "Gallery demo: a grid on the ground, for scale");
CVar<bool> gPerson("sandbox.galleryPerson", false, "Gallery demo: a figure of 1.8 m beside the model, for scale");
CVar<bool> gSky("sandbox.gallerySky", true, "Gallery demo: the sky behind the model; 0: a plain wall");
CVar<i32> gPart("sandbox.galleryPart", 0, "Gallery demo: buildings: 0 from outside, 1 with rooms and furniture, 2 the simpler one for the distance");

constexpr const char* kLog = "Gallery";

// The files of a ship in the pack Models that stand in the ship's own space. (The yards, the wheel, the rudder and the door are
// made around the place where they turn, and the patch is cut for each hole: see them in the group Ship of the pack Models.)
constexpr const char* kShipFiles[] = {"SideLeft", "SideRight", "Bones", "Stern", "Decks", "Rooms", "Masts", "Fittings", "Cabin", "LowerDeck", "Rigging", "Extras"};

// The box around a box that stands somewhere
void grow(Aabb& all, const Aabb& box, const Transform& at) {
    if (box.isEmpty()) return;
    for (u32 corner = 0; corner < 8; ++corner) {
        all.expand(at.transformPoint({(corner & 1) ? box.max.x : box.min.x, (corner & 2) ? box.max.y : box.min.y, (corner & 4) ? box.max.z : box.min.z}));
    }
}

// All triangles of a material one after the other, so that the mesh has as few parts as it has materials
void gather(geometry::Mesh& mesh) {
    const Array<geometry::Submesh> before = mesh.resolvedSubmeshes();
    Array<u32> indices;
    Array<geometry::Submesh> after;
    u32 most = 0;
    for (const geometry::Submesh& part : before) most = max(most, part.material);
    for (u32 material = 0; material <= most; ++material) {
        geometry::Submesh all{indices.size(), 0, material};
        for (const geometry::Submesh& part : before) {
            if (part.material != material) continue;
            for (u32 i = 0; i < part.indexCount; ++i) indices.push(mesh.indices[part.firstIndex + i]);
        }
        all.indexCount = indices.size() - all.firstIndex;
        if (all.indexCount > 0) after.push(all);
    }
    mesh.indices = move(indices), mesh.submeshes = move(after);
}

} // namespace

// --- Beginning and end ----------------------------------------------------------------------------------------------------

bool GalleryDemo::build() {
    free = false; // the camera goes around the model
    engine().clearColor = colorFromSrgb8(14, 16, 24); // around the view: the color of the Sandbox
    setSun(0.85f, 0.9f, 90000.0f, 0xFFF4E2);
    m_hasModels = m_models.create(engine());
    if (!m_hasModels) NT_LOG_WARNING(kLog, "The files of the pack Models are not there: only what is built in code can be shown");

    // Somebody of 1.8 m, to compare with
    const render::MaterialId gray = plain(0xB9BEC8, 0.9f);
    m_person[0] = decor({}, capsule(0.2f, 0.575f), gray);
    m_person[1] = decor({}, sphere(0.13f), gray);

    m_screen.grid = gGrid.get(), m_screen.person = gPerson.get(), m_screen.turns = gTurn.get(), m_screen.sky = gSky.get();
    m_screen.closer = gZoom.get();
    m_screen.camera.yaw = gYaw.get() * kDegreesToRadians;
    m_screen.camera.pitch = clamp(gPitch.get() * kDegreesToRadians, -OrbitCamera::kSteepest, OrbitCamera::kSteepest);
    if (const GalleryCatalog::Place place = m_screen.catalog().find(gShow.get()); place.found()) m_screen.show(place, static_cast<u32>(max(gVersion.get(), 1)));
    else NT_LOG_WARNING(kLog, "There is no model '%s'", String(gShow.get()).cStr());
    m_screen.setPart(static_cast<Part>(clamp(gPart.get(), 0, static_cast<i32>(Part::Count) - 1)));
    return true;
}

void GalleryDemo::clear() {
    takeAway();
    m_models.clear();
}

void GalleryDemo::onEvent(DemoContext& context, const platform::Event& event) {
    WorldDemo::onEvent(context, event);
    m_screen.onEvent(event);
}

// --- Each frame -----------------------------------------------------------------------------------------------------------

void GalleryDemo::frame(f32 dt) {
    m_dt = dt;
    if (m_first || !(m_screen.shown() == m_shown)) change();
    if (m_hasModels) m_models.update(Vec3{}); // rooms are near

    // The files of what the library shows: here, on their way, or not to be read
    if (!m_files.empty()) {
        u32 here = 0, failed = 0;
        for (const asset::AssetHandle<Model>& file : m_files) {
            if (file.get()) ++here;
            else if (file.state() == asset::AssetState::Failed || file.state() == asset::AssetState::Empty) ++failed;
        }
        const bool all = here + failed == m_files.size();
        m_facts.state = !all ? State::Loading : here == 0 ? State::Failed : State::Ready;
        if (all && !m_counted) {
            m_counted = true;
            for (const asset::AssetHandle<Model>& file : m_files) {
                if (file.get()) m_facts.triangles += trianglesOf(*file.get());
            }
        }
    }
    m_waits = m_facts.state == State::Loading || engine().assets().loadingCount() > 0;

    if (m_screen.sky != m_sky) {
        m_sky = m_screen.sky;
        if (m_sky) engine().scene().clearSkybox();
        else dimSky(Vec3{2600.0f, 2800.0f, 3100.0f}, Vec3{900.0f, 950.0f, 1050.0f}); // a plain wall, lighter above
    }
    scale();
}

void GalleryDemo::follow(f32) {
    // Only in the view of the screen: its lists and panels are around it
    const Vec2 size = screenSize();
    const ui::Rect& view = m_screen.viewRect();
    CameraView& eyes = *world().getMut<CameraView>(eye());
    eyes.viewport = {view.min.x / size.x, view.min.y / size.y, view.width() / size.x, view.height() / size.y};
    eyes.lens.fovY = GalleryScreen::kFovY;
    eyes.lens.nearPlane = m_screen.camera.nearPlane();
    look = m_screen.camera.transform();
}

void GalleryDemo::overlay(ui::Context& ui) {
    // (What the mouse does in the lists it does not do to the world)
    m_screen.draw(ui, screenSize(), m_dt, m_facts);
}

void GalleryDemo::scale() {
    const Aabb& box = m_facts.bounds;
    if (m_screen.grid && !box.isEmpty()) {
        // Squares of 1 m; of 10 cm under small things, and of 5 m under very large ones
        const f32 wide = max(box.size().x, box.size().z), step = wide < 0.6f ? 0.1f : wide <= 40.0f ? 1.0f : 5.0f;
        const u32 cells = clamp(2 * static_cast<u32>(ceil((wide * 0.5f + step) / step)), 4u, 80u);
        const Vec3 middle{roundEven(box.center().x / step) * step, 0.0f, roundEven(box.center().z / step) * step};
        engine().debugDraw().grid(middle, static_cast<f32>(cells) * step, cells, {0.42f, 0.47f, 0.58f, 1.0f});
    }
    const Vec3 feet = GalleryScreen::personFeet(box);
    const f32 heights[] = {0.775f, 1.67f};
    for (u32 i = 0; i < 2; ++i) {
        world().getMut<LocalTransform>(m_person[i])->value.translation = feet + Vec3{0.0f, heights[i], 0.0f};
        world().getMut<MeshRenderer>(m_person[i])->visible = m_screen.person;
    }
}

// --- What is shown --------------------------------------------------------------------------------------------------------

void GalleryDemo::takeAway() {
    for (const Entity placed : m_placed) m_models.remove(placed);
    for (const Entity own : m_own) {
        if (world().alive(own)) world().destroyRecursive(own);
    }
    m_placed.clear(), m_own.clear(), m_files.clear();
}

void GalleryDemo::change() {
    takeAway();
    m_first = false;
    m_shown = m_screen.shown();
    m_facts = {};
    m_counted = false;
    const GalleryItem& item = m_screen.item();
    switch (item.source) {
    case GallerySource::Models: showKind(item.id, m_shown.version, m_shown.part); break;
    case GallerySource::ShipModels: showShipOfModels(m_shown.version); break;
    default: showMade(made(item, m_shown.version)); break;
    }
}

void GalleryDemo::showKind(u32 kind, u32 version, Part part) {
    m_facts.bounds = models::boundsOf(kind, version);
    m_facts.hasRooms = models::hasExtra(kind, version, models::Inside), m_facts.hasFar = models::hasExtra(kind, version, models::Far);
    if (!m_hasModels) {
        m_facts.state = State::Failed;
        return;
    }
    const bool far = part == Part::Far && m_facts.hasFar;
    models::Wish wish;
    wish.version = version;
    wish.collides = false; // nobody walks here
    wish.rooms = part == Part::WithRooms;
    wish.distant = far;
    m_models.farFrom = far ? -1e9f : 1e9f; // the simpler one at any distance, or never
    m_placed.push(m_models.place(kind, models::mixLuck(kind, version), Transform{}, wish));
    m_files.push(m_models.load(kind, version, far ? StringView("_far") : StringView()));
    if (part == Part::WithRooms && m_facts.hasRooms) m_files.push(m_models.load(kind, version, "_inside"));
    m_facts.state = State::Loading;
}

void GalleryDemo::showShipOfModels(u32 version) {
    if (!m_hasModels) {
        m_facts.state = State::Failed;
        return;
    }
    m_models.farFrom = 1e9f;
    for (const char* const name : kShipFiles) {
        const u32 kind = models::findKind(String::format("Ship/%s", name).view());
        if (kind == models::kNoKind || version > models::versionsOf(kind)) continue;
        models::Wish wish;
        wish.version = version;
        wish.collides = wish.rooms = wish.distant = false;
        m_placed.push(m_models.place(kind, version, Transform{}, wish)); // the same luck: the same colors on all of them
        m_files.push(m_models.load(kind, version));
        const Aabb box = models::boundsOf(kind, version);
        m_facts.bounds.expand(box.min), m_facts.bounds.expand(box.max);
    }
    m_facts.state = m_files.empty() ? State::Failed : State::Loading;
}

void GalleryDemo::showMade(const Made& made) {
    for (const Piece& piece : made.pieces) {
        MeshRenderer shown;
        shown.mesh = piece.mesh;
        shown.materials = piece.materials;
        m_own.push(world().create(LocalTransform{piece.at}, move(shown)));
    }
    m_facts.bounds = made.bounds, m_facts.triangles = made.triangles;
    m_facts.state = made.pieces.empty() ? State::Failed : State::Ready;
}

// --- What is built in code ------------------------------------------------------------------------------------------------

const GalleryDemo::Made& GalleryDemo::made(const GalleryItem& item, u32 version) {
    const u32 key = (static_cast<u32>(item.source) << 28) | (item.id << 8) | version;
    for (const UniquePtr<Made>& known : m_made) {
        if (known->key == key) return *known;
    }
    const Stopwatch watch;
    m_made.push(makeUnique<Made>());
    Made& out = *m_made.back();
    out.key = key;
    if (item.source == GallerySource::Breakable) makeBreakable(out, item.id);
    else if (item.source == GallerySource::Ship && item.id == 0) makeShip(out);
    else if (item.source == GallerySource::Ship) makeFigure(out, version - 1);
    else if (item.source == GallerySource::Nature) makeNature(out, static_cast<NatureThing>(item.id), version);
    NT_LOG_INFO(kLog, "%s built in %.0f ms", item.name.cStr(), watch.elapsed().seconds() * 1000.0);
    return out;
}

render::MaterialId GalleryDemo::plain(u32 srgb, f32 roughness, f32 metallic, bool bothSides) {
    for (const Paint& paint : m_paints) {
        if (paint.color == srgb && paint.roughness == roughness && paint.metallic == metallic && paint.bothSides == bothSides) return paint.id;
    }
    render::MaterialDesc desc;
    desc.baseColor = colorFromHex(srgb), desc.roughness = roughness, desc.metallic = metallic, desc.doubleSided = bothSides;
    m_paints.push(Paint{srgb, roughness, metallic, bothSides, engine().scene().addMaterial(desc)});
    return m_paints.back().id;
}

void GalleryDemo::add(Made& out, const geometry::Mesh& mesh, Span<const render::MaterialId> materials, const Transform& at) {
    if (mesh.indices.empty()) return;
    Piece& piece = out.pieces.emplace();
    piece.mesh = engine().scene().addMesh(mesh, "Gallery");
    for (const render::MaterialId material : materials) piece.materials.push(material);
    piece.at = at;
    grow(out.bounds, mesh.bounds(), at);
    out.triangles += mesh.triangleCount();
}

void GalleryDemo::makeBreakable(Made& out, u32 kind) {
    // All of them at once, as games have them: with the first that is asked for
    if (!m_breakables && !m_breakablesFailed) {
        m_breakables = makeUnique<medieval::BreakableKit>();
        if (!m_breakables->make(engine())) m_breakables.reset(), m_breakablesFailed = true;
    }
    if (!m_breakables || kind >= medieval::kKinds) return;
    const runtime::BreakableModel& model = m_breakables->model(static_cast<medieval::Kind>(kind));
    if (model.whole() == render::kInvalidMesh) return;
    Piece& piece = out.pieces.emplace();
    piece.mesh = model.whole(), piece.materials = model.materials();
    out.bounds = m_breakables->bounds(static_cast<medieval::Kind>(kind));
    out.triangles = trianglesOf(piece.mesh);
}

void GalleryDemo::makeShip(Made& out) {
    using namespace seafaring;
    ShipParts parts;
    ShipPlan plan;
    buildShip(parts, plan);

    // Plain colors of the first of each list that a player chooses from (Looks.h), by what the parts are made of
    const WoodKind& wood = woodKinds()[0];
    const SidePaint& paint = sidePaints()[0];
    const CannonFinish& cannon = cannonFinishes()[0];
    const FigureFinish& finish = figureFinishes()[0];
    render::MaterialId stuffs[kStuffs];
    for (render::MaterialId& stuff : stuffs) stuff = plain(wood.timber);
    stuffs[kHull] = plain(wood.hull), stuffs[kBottom] = plain(wood.bottom), stuffs[kBand] = stuffs[kPaint] = plain(paint.ground), stuffs[kDeck] = plain(wood.deck);
    stuffs[kDark] = plain(wood.dark), stuffs[kGold] = plain(paint.metal, 0.3f, 1.0f), stuffs[kIron] = plain(0x2B2D31, 0.42f, 0.85f), stuffs[kGlass] = plain(0xD9A050, 0.15f);
    stuffs[kSplit] = plain(0xB88A55), stuffs[kRope] = plain(0x5E4B33, 0.95f), stuffs[kCarriage] = plain(cannon.carriage ? cannon.carriage : wood.timber);
    stuffs[kGun] = plain(cannon.barrel, cannon.roughness, cannon.metallic), stuffs[kGunTrim] = plain(cannon.rings, 0.28f, 1.0f);
    stuffs[kFigure] = plain(finish.color, finish.roughness, finish.metallic), stuffs[kPatch] = plain(wood.patch);
    const render::MaterialId cloth = plain(0xEFE6D0, 0.95f, 0.0f, true);

    // The hull: all its planks, beams and spars in one
    geometry::Mesh hull;
    for (const geometry::FracturePart& part : parts.parts) {
        if (part.mesh) hull.append(*part.mesh, part.place);
    }
    gather(hull);
    add(out, hull, stuffs);
    // What hangs on it, where Ship::create puts it; the sails are taken in
    geometry::Mesh ropes;
    for (u32 mast = 0; mast < kMasts; ++mast) {
        buildRigging(plan, mast, ropes);
        add(out, ropes, stuffs);
    }
    for (u32 i = 0; i < kSails; ++i) {
        const ShipPlan::SailSpot& spot = plan.sails[i];
        const Transform at = Transform::fromTranslation(spot.pivot);
        if (spot.square) add(out, buildYard(spot.yard), stuffs, at), add(out, buildBundle(spot.yard), Span<const render::MaterialId>(&cloth, 1), at);
        else if (i == 4) add(out, buildSpars(spot), stuffs, at);
    }
    const geometry::Mesh barrel = buildBarrel();
    for (const ShipPlan::Gun& gun : plan.guns) add(out, barrel, stuffs, Transform{gun.at, Quat::fromAxisAngle({0, 1, 0}, -gun.side * kHalfPi), Vec3{1.0f}});
    add(out, buildWheel(), stuffs, Transform::fromTranslation(plan.helm));
    add(out, buildRudder(), stuffs, Transform::fromTranslation(plan.rudder));
    for (const ShipPlan::Door& door : plan.doors) add(out, buildDoor(door.side), stuffs, Transform::fromTranslation(door.hinge));
    add(out, sculptFigure(Figure::Eagle), Span<const render::MaterialId>(&stuffs[kFigure], 1), Transform{plan.figure, {}, Vec3{1.25f}});
}

void GalleryDemo::makeFigure(Made& out, u32 which) {
    const seafaring::FigureFinish& finish = seafaring::figureFinishes()[0];
    const render::MaterialId gilded = plain(finish.color, finish.roughness, finish.metallic);
    add(out, seafaring::sculptFigure(static_cast<seafaring::Figure>(which)), Span<const render::MaterialId>(&gilded, 1));
}

void GalleryDemo::makeNature(Made& out, NatureThing thing, u32 seed) {
    const render::MaterialId bark = plain(0x5B4632, 0.95f), leaves = plain(0x4E7A32, 0.85f, 0.0f, true), rock = plain(0x8A8782, 0.9f);
    switch (thing) {
    case NatureThing::OldTree: {
        const render::MaterialId looks[] = {bark, leaves};
        add(out, nature::makeOldTree(seed), looks);
        break;
    }
    case NatureThing::Log: {
        const render::MaterialId looks[] = {bark, plain(0xB89468, 0.8f), plain(0x5E7F34, 0.95f)};
        add(out, nature::makeLog(seed), looks);
        break;
    }
    case NatureThing::Fern: add(out, nature::makeFern(seed), Span<const render::MaterialId>(&leaves, 1)); break;
    case NatureThing::Mushrooms: {
        const render::MaterialId looks[] = {plain(0xE6DCC4, 0.8f), plain(0xB5482E, 0.6f)};
        add(out, nature::makeMushrooms(seed), looks);
        break;
    }
    case NatureThing::Boulder: add(out, nature::makeBoulder(0.8f, seed), Span<const render::MaterialId>(&rock, 1)); break;
    case NatureThing::Pine:
    case NatureThing::Oak: {
        const render::MaterialId looks[] = {plain(0x6A4E36, 0.95f), thing == NatureThing::Pine ? plain(0x3F6B3A, 0.85f, 0.0f, true) : leaves};
        add(out, nature::makeTree(thing == NatureThing::Pine ? nature::Tree::Pine : nature::Tree::Oak), looks);
        break;
    }
    case NatureThing::Palm: {
        const render::MaterialId looks[] = {plain(0x8A6E4E, 0.95f), leaves, plain(0x5A3E24, 0.7f)};
        add(out, nature::makePalm(seed), looks);
        break;
    }
    case NatureThing::FloatingIsland: {
        nature::FloatingIsland island;
        nature::makeFloatingIsland(6.0f, seed, island);
        const render::MaterialId grass = plain(0x5E9A3E, 0.95f);
        add(out, island.grass, Span<const render::MaterialId>(&grass, 1));
        add(out, island.rock, Span<const render::MaterialId>(&rock, 1));
        break;
    }
    case NatureThing::Crystal: {
        const render::MaterialId glass = plain(0x66D0E8, 0.15f);
        add(out, nature::makeCrystal(), Span<const render::MaterialId>(&glass, 1));
        break;
    }
    }
}

// --- How many triangles ---------------------------------------------------------------------------------------------------

u32 GalleryDemo::trianglesOf(render::MeshId mesh) {
    const render::MeshPool& pool = engine().scene().meshes();
    u32 count = 0;
    for (render::MeshId part = mesh; part != render::kInvalidMesh; part = pool.nextPart(part)) count += pool.mesh(part).indexCount / 3;
    return count;
}

u32 GalleryDemo::trianglesOf(const Model& model) {
    u32 count = 0;
    model.forEachRigidPart([&](render::MeshId mesh, Span<const render::MaterialId>, const Mat4&) { count += trianglesOf(mesh); });
    model.forEachSkinnedPart([&](StringView, u32, const geometry::Mesh& mesh, Span<const render::MaterialId>) { count += mesh.triangleCount(); });
    return count;
}

} // namespace sandbox
