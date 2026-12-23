#include <Nothonics/Core/Hash.h>
#include <Nothonics/Core/Json.h>
#include <Nothonics/Core/Time.h>
#include <Nothonics/Editor/NavigationEditor.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Navigation/NavDebug.h>
#include <Nothonics/Platform/FileSystem.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/LevelGround.h>
#include <Nothonics/Runtime/Model.h>

namespace nt::editor {

using namespace navigation;
using platform::Key;
using Kind = NavigationEditor::Kind;
using Source = NavMeshSource;

static constexpr u64 kMerge = 0x4E61760000000000ull;
static constexpr f64 kCalm = 0.3; // seconds without a change before the ground is looked for

String newNavigation() {
    Source source;
    source.generate = true;
    source.areas.push({"Ground"});
    String text;
    writeNavMeshSource(source, text);
    return text;
}

NavigationEditor::~NavigationEditor() {
    if (m_job) jobs::waitForCounter(m_job->counter);
}
void NavigationEditor::dispose() { deleteObject(heapAllocator(), this); }

String NavigationEditor::groundFile() const {
    return platform::pathJoin(platform::pathParent(path()), (String("_") + String(platform::pathStem(path())) + ".navmesh").view());
}

bool NavigationEditor::read(Span<const u8> file, String* error) {
    if (!isAssetText(file)) {
        if (error) *error = "This is ground that the editor has found: open the file that it belongs to";
        return false;
    }
    State state;
    if (!readNavMeshSource(file, state, error)) return false;
    m_history.reset(move(state));
    m_pick = {};
    m_fresh = true;
    m_groundKey.clear();
    m_savedGround.clear();
    m_groundChanged = false;
    if (ofScene()) platform::readFile(platform::pathJoin(m_work.folder(), groundFile()).cStr(), m_savedGround);
    ++m_version;
    return true;
}

bool NavigationEditor::write(Array<u8>& file, String*) {
    Source copy = source();
    if (!ofScene()) copy.mesh.clear();
    else if (!m_encoded.empty()) copy.mesh = String("@") + groundFile();
    String text;
    writeNavMeshSource(copy, text);
    file.resize(text.size());
    __builtin_memcpy(file.data(), text.data(), text.size());
    return true;
}

bool NavigationEditor::writeOthers(String* error) {
    if (!ofScene()) return true;
    // What is saved is the ground for the settings that are saved.
    if (m_wanted && !m_level.isNull()) begin();
    if (m_job) {
        jobs::waitForCounter(m_job->counter);
        finish();
    }
    if (m_encoded.empty() || !m_groundChanged) return true;
    if (platform::writeFileAtomic(platform::pathJoin(m_work.folder(), groundFile()).cStr(), m_encoded.data(), m_encoded.size()) == platform::FileError::None) return true;
    if (error) *error = String::format("%s cannot be written", groundFile().cStr());
    return false;
}

void NavigationEditor::saved() {
    m_history.markSaved();
    if (m_groundChanged) m_savedGround = m_encoded;
    m_groundChanged = false;
}

// --- Changes ------------------------------------------------------------------------------------------------------------------------

void NavigationEditor::changed() {
    ++m_version;
    const u32 count = m_pick.kind == Kind::Zone ? source().zones.size() : source().links.size();
    if (m_pick.index >= count) m_pick = {};
}
void NavigationEditor::change(const Source& next, StringView label, u64 merge) {
    m_history.push(State(next), label, merge);
    changed();
}
void NavigationEditor::undo() {
    if (m_history.undo()) changed();
}
void NavigationEditor::redo() {
    if (m_history.redo()) changed();
}

void NavigationEditor::addLink(Vec3 from, Vec3 to) {
    Source next = source();
    Source::Link& link = next.links.emplace();
    link.from = from;
    link.to = to;
    change(next, "Add a link");
    m_pick = {Kind::To, next.links.size() - 1};
}

void NavigationEditor::addZone(Vec3 center) {
    Source next = source();
    Source::Zone& zone = next.zones.emplace();
    zone.center = center;
    if (next.areas.size() > 1) zone.area = next.areas[1].name; // the first one is that of all ground
    change(next, "Add a zone");
    m_pick = {Kind::Zone, next.zones.size() - 1};
}

void NavigationEditor::addArea(StringView name) {
    Source next = source();
    if (next.areas.empty()) next.areas.push({"Ground"});
    if (next.areas.size() >= NavMesh::kMaxAreas) return m_work.say("There are too many areas");
    String own(name);
    const auto taken = [&] {
        for (const Source::Area& a : next.areas) {
            if (a.name == own) return true;
        }
        return false;
    };
    for (u32 i = 2; taken(); ++i) own = String::format("%.*s %u", static_cast<int>(name.size()), name.data(), i);
    next.areas.push({move(own), 2.0f});
    change(next, "Add an area");
}

void NavigationEditor::renameArea(u32 area, StringView name) {
    if (area >= source().areas.size() || name.empty()) return;
    for (const Source::Area& a : source().areas) {
        if (a.name == name) return;
    }
    Source next = source();
    const String before = next.areas[area].name;
    next.areas[area].name = name;
    for (Source::Zone& z : next.zones) z.area = z.area == before ? String(name) : z.area;
    for (Source::Link& l : next.links) l.area = l.area == before ? String(name) : l.area;
    change(next, "Name an area", kMerge + 0x100 + area);
}

void NavigationEditor::removeArea(u32 area) {
    if (area >= source().areas.size()) return;
    Source next = source();
    const String name = next.areas[area].name;
    next.areas.removeAt(area);
    for (Source::Zone& z : next.zones) z.area = z.area == name ? String() : z.area;
    for (Source::Link& l : next.links) l.area = l.area == name ? String() : l.area;
    change(next, "Remove an area");
}

void NavigationEditor::removePicked() {
    if (m_pick.kind == Kind::None) return;
    Source next = source();
    if (m_pick.kind == Kind::Zone) next.zones.removeAt(m_pick.index);
    else next.links.removeAt(m_pick.index);
    const StringView label = m_pick.kind == Kind::Zone ? "Remove a zone" : "Remove a link";
    m_pick = {};
    change(next, label);
}

// --- The ground ---------------------------------------------------------------------------------------------------------------------

void NavigationEditor::show() {
    m_stage.engine().setEditing(true);
    m_groundKey.clear();
    m_scene = {};
    m_model = {};
    loadLevel();
}

void NavigationEditor::hide() {
    if (m_job) {
        jobs::waitForCounter(m_job->counter);
        m_job.reset();
        m_wanted = true;
    }
    m_stage.clear();
    m_level = {};
    m_scene = {};
    m_model = {};
    m_stage.engine().setEditing(false);
    m_stage.showSun(true);
}

void NavigationEditor::loadLevel() {
    ecs::World& world = m_stage.world();
    if (world.alive(m_level)) world.destroyRecursive(m_level);
    m_level = {};
    m_scene = {};
    m_model = {};
    m_look = 0;
    asset::AssetManager& assets = m_stage.engine().assets();
    if (ofScene()) {
        m_scene = assets.load<runtime::SceneData>(source().scene.view());
        m_level = world.create(ecs::LocalTransform{}, runtime::SceneAsset{m_scene});
    } else if (!source().model.empty()) {
        m_model = assets.load<runtime::Model>(assetOf(source().model).view());
        m_level = world.create(ecs::LocalTransform{}, runtime::ModelAsset(m_model));
    }
    m_stage.showSun(!ofScene());
}

u64 NavigationEditor::lookOfLevel() const {
    ecs::World& world = m_stage.world();
    u64 look = 1;
    const auto add = [&](const auto& value) { look = hash64(&value, sizeof(value), look); };
    // The order in which they are found does not matter.
    u64 all = 0;
    world.query(ecs::QueryDesc().read<runtime::Collider>()).each<const runtime::Collider>([&](ecs::Entity entity, const runtime::Collider& collider) {
        look = entity.bits();
        for (ecs::Entity e = entity; !e.isNull(); e = ecs::parentOf(world, e)) {
            const auto* const local = world.get<ecs::LocalTransform>(e);
            if (!local) continue;
            add(local->value.translation);
            add(local->value.rotation);
            add(local->value.scale);
        }
        const physics::Shape& shape = collider.shape;
        add(shape.type);
        add(collider.trigger);
        switch (shape.type) {
        case physics::Shape::Type::Sphere: add(shape.sphere.radius); break;
        case physics::Shape::Type::Box: add(shape.box.halfExtents); break;
        case physics::Shape::Type::Capsule: add(shape.capsule.halfHeight), add(shape.capsule.radius); break;
        case physics::Shape::Type::ConvexHull: add(reinterpret_cast<usize>(shape.hull)); break;
        case physics::Shape::Type::TriangleMesh: add(reinterpret_cast<usize>(shape.mesh)); break;
        case physics::Shape::Type::Heightfield: add(reinterpret_cast<usize>(shape.heightfield.heights)); break;
        case physics::Shape::Type::Compound: add(reinterpret_cast<usize>(shape.compound)); break;
        }
        if (const auto* seen = world.get<runtime::Primitive>(entity)) {
            const StringView material = seen->material.path();
            look = hash64(material.data(), material.size(), look);
        }
        all += look;
    });
    world.query(ecs::QueryDesc().read<runtime::TerrainSurface>()).each<const runtime::TerrainSurface>([&](ecs::Entity entity, const runtime::TerrainSurface& surface) {
        look = entity.bits();
        add(reinterpret_cast<usize>(surface.field));
        add(surface.collides);
        if (surface.field) add(surface.field->origin());
        if (const auto* from = world.get<runtime::TerrainAsset>(entity)) add(from->terrain.version());
        all += look;
    });
    return all | 1;
}

void NavigationEditor::Work::run(void* data) {
    Work& work = *static_cast<Work*>(data);
    const Stopwatch watch;
    if (work.source.scene.empty()) {
        const auto load = [&](StringView path, Array<u8>& out) {
            const StringView file = path.startsWith("@") ? path.removePrefix(1) : path;
            return platform::readFile(platform::pathJoin(work.folder, file).cStr(), out) == platform::FileError::None;
        };
        work.good = buildNavGround(work.source, load, work.ground, &work.error);
    } else if (work.level.indices.empty()) {
        work.error = "Nothing in the scene is solid: only what has a collider and is not moved by physics is ground";
    } else {
        work.good = NavMeshBuilder(work.source.settings, work.level).build(work.ground);
        if (!work.good) work.error = "There is no ground with enough room to walk on";
    }
    work.seconds = static_cast<f32>(watch.elapsed().seconds());
}

void NavigationEditor::begin() {
    m_wanted = false;
    m_job = makeUnique<Work>();
    Work& work = *m_job;
    work.source = source();
    work.folder = m_work.folder();
    if (ofScene()) {
        const auto areaOf = [&](StringView material) { return source().areaNamed(material); };
        runtime::GroundOptions options{max(source().settings.cellSize, 0.5f), areaOf};
        runtime::collectGround(m_stage.world(), work.level, options);
        source().addZones(work.level);
    }
    jobs::submit({&Work::run, &work, "find the ground", jobs::Priority::Low}, &work.counter);
}

void NavigationEditor::finish() {
    m_ground = move(m_job->ground);
    m_error = m_job->good ? String() : move(m_job->error);
    m_seconds = m_job->seconds;
    m_encoded.clear();
    if (m_job->good && !m_job->source.scene.empty()) {
        m_ground.setAreas({}); // those are in the text
        encodeNavMesh(m_ground, m_encoded);
    }
    m_job.reset();
    m_groundChanged = !m_encoded.empty() && (m_encoded.size() != m_savedGround.size() || __builtin_memcmp(m_encoded.data(), m_savedGround.data(), m_encoded.size()) != 0);
    m_area = 0.0f;
    for (const NavPolygon& p : m_ground.polygons()) {
        const u32* const corners = m_ground.corners().data() + p.first;
        for (u32 i = 2; i < p.count; ++i) {
            m_area += 0.5f * length(cross(m_ground.positions()[corners[i - 1]] - m_ground.positions()[corners[0]], m_ground.positions()[corners[i]] - m_ground.positions()[corners[0]]));
        }
    }
    if (m_fresh) {
        m_fresh = false;
        view.show(bounds());
    }
    applyGround();
}

void NavigationEditor::applyGround() {
    source().nameAreas(m_ground);
    setNavLinks(source(), m_ground);
    m_lostLinks = 0;
    for (const NavLink& link : m_ground.links()) m_lostLinks += link.fromPolygon == NavMesh::kNone || link.toPolygon == NavMesh::kNone ? 1 : 0;
    m_world = makeUnique<NavWorld>();
    if (!m_ground.polygons().empty()) m_world->add(m_ground);
    m_world->update();
    findParts();
    if (m_tries) tryWay(m_from, m_to);
}

// Which polygons are connected, by edges or links in any direction
void NavigationEditor::findParts() {
    const u32 count = m_ground.polygons().size();
    m_partOf.clear();
    m_partOf.reserve(count);
    for (u32 i = 0; i < count; ++i) m_partOf.push(i);
    const auto rootOf = [&](u32 p) {
        while (m_partOf[p] != p) p = m_partOf[p] = m_partOf[m_partOf[p]];
        return p;
    };
    const auto join = [&](u32 a, u32 b) {
        a = rootOf(a), b = rootOf(b);
        m_partOf[max(a, b)] = min(a, b);
    };
    for (u32 i = 0; i < count; ++i) {
        const NavPolygon& p = m_ground.polygons()[i];
        for (u32 e = 0; e < p.count; ++e) {
            if (const u32 other = m_ground.neighbors()[p.first + e]; other != NavMesh::kNone) join(i, other);
        }
    }
    for (const NavLink& link : m_ground.links()) {
        if (link.fromPolygon != NavMesh::kNone && link.toPolygon != NavMesh::kNone) join(link.fromPolygon, link.toPolygon);
    }
    // Numbered from 0
    m_parts = 0;
    for (u32 i = 0; i < count; ++i) m_partOf[i] = m_partOf[i] == i ? m_parts++ : m_partOf[m_partOf[i]];
}

void NavigationEditor::tryWay(Vec3 from, Vec3 to) {
    m_from = from;
    m_to = to;
    m_tries = true;
    m_way.clear();
    if (m_world) m_finder.find(*m_world, m_world->nearest(from), m_world->nearest(to), m_way);
}

void NavigationEditor::update(f64 deltaSeconds) {
    m_calm += deltaSeconds;
    if (m_seenVersion != m_version || m_groundKey.empty()) {
        m_seenVersion = m_version;
        const String level = ofScene() ? source().scene : source().model.empty() ? String() : assetOf(source().model);
        if ((ofScene() ? m_scene.path() : m_model.path()) != level.view()) {
            loadLevel();
            m_fresh = true;
        }
        // Links and what areas cost change nothing about where the ground is.
        Source shape = source();
        shape.links.clear();
        shape.mesh.clear();
        for (Source::Area& a : shape.areas) a.cost = 1.0f;
        String key;
        writeNavMeshSource(shape, key);
        if (key != m_groundKey) {
            m_groundKey = move(key);
            m_wanted = true;
            m_calm = 0.0;
        } else if (!m_job && !m_wanted) {
            applyGround();
        }
    }
    // The level has changed, or more of it is loaded.
    if (ofScene()) {
        if (const u64 look = lookOfLevel(); look != m_look) {
            m_look = look;
            m_wanted = true;
            m_calm = 0.0;
        }
    } else if (m_model.version() != m_modelVersion) {
        m_modelVersion = m_model.version();
        m_wanted = true;
        m_calm = 0.0;
    }
    if (m_job && m_job->counter.value() == 0) finish();
    const bool there = ofScene() ? m_scene.get() != nullptr && !m_stage.engine().sceneRootOf(m_level).isNull() : m_model.get() != nullptr;
    if (m_wanted && !m_job && !m_gizmo.held()) {
        if (m_level.isNull()) {
            m_wanted = false;
            m_ground.clear();
            m_encoded.clear();
            m_error.clear();
            m_area = 0.0f;
            applyGround();
        } else if (there && m_calm >= kCalm) {
            begin();
        }
    }
    draw();
}

// --- The mouse and the keyboard ---------------------------------------------------------------------------------------------------------

bool NavigationEditor::groundAt(Vec2 mouse, Vec3& place) const {
    const Ray ray = view.ray(mouse);
    f32 nearest = kMaxF32;
    for (const NavPolygon& p : m_ground.polygons()) {
        const u32* const corners = m_ground.corners().data() + p.first;
        const Vec3 a = m_ground.positions()[corners[0]];
        for (u32 i = 2; i < p.count; ++i) {
            const Vec3 b = m_ground.positions()[corners[i - 1]], c = m_ground.positions()[corners[i]];
            const Vec3 normal = cross(b - a, c - a);
            const f32 facing = dot(normal, ray.direction);
            if (facing == 0.0f) continue;
            const f32 t = dot(normal, a - ray.origin) / facing;
            if (!(t > 0.0f) || t >= nearest) continue;
            const Vec3 hit = ray.at(t);
            if (dot(cross(b - a, hit - a), normal) < 0.0f || dot(cross(c - b, hit - b), normal) < 0.0f || dot(cross(a - c, hit - c), normal) < 0.0f) continue;
            nearest = t;
            place = hit;
        }
    }
    return nearest < kMaxF32;
}

Transform NavigationEditor::pivot() const {
    if (m_pick.kind == Kind::Zone) {
        const Source::Zone& zone = source().zones[m_pick.index];
        const bool turned = tools && (tools->local || tools->mode == GizmoMode::Scale);
        return {zone.center, turned ? Quat::fromAxisAngle({0, 1, 0}, zone.turn * kDegreesToRadians) : Quat{}, {1, 1, 1}};
    }
    if (m_pick.kind == Kind::None) return {};
    const Source::Link& link = source().links[m_pick.index];
    return Transform::fromTranslation(m_pick.kind == Kind::From ? link.from : link.to);
}
bool NavigationEditor::hasHandle() const {
    if (tool != Tool::Select || !tools || tools->mode == GizmoMode::Select || m_pick.kind == Kind::None) return false;
    return m_pick.kind == Kind::Zone || tools->mode == GizmoMode::Move;
}

void NavigationEditor::moveTo(const Transform& place) {
    Source next = m_before;
    if (m_pick.kind == Kind::Zone) {
        Source::Zone& zone = next.zones[m_pick.index];
        zone.center = place.translation;
        zone.size = max(abs(zone.size * place.scale), Vec3{0.1f});
        const Vec3 ahead = place.rotation.rotate({1, 0, 0}); // they stand upright
        zone.turn = atan2(-ahead.z, ahead.x) * kRadiansToDegrees;
        return change(next, "Move a zone", kMerge + 1);
    }
    (m_pick.kind == Kind::From ? next.links[m_pick.index].from : next.links[m_pick.index].to) = place.translation;
    change(next, "Move a link", kMerge + 2);
}

bool NavigationEditor::press(Vec2 mouse, u8) {
    m_mouse = mouse;
    Vec3 place;
    if (tool != Tool::Select) {
        m_draws = groundAt(mouse, place);
        if (!m_draws) return true;
        m_begins = m_ends = place;
        if (tool == Tool::Way) tryWay(place, place);
        return true;
    }
    if (hasHandle()) {
        m_history.seal();
        m_before = source();
        m_start = m_pick.kind == Kind::Zone ? Transform{source().zones[m_pick.index].center, Quat::fromAxisAngle({0, 1, 0}, source().zones[m_pick.index].turn * kDegreesToRadians), {1, 1, 1}} : pivot();
        if (m_gizmo.begin(view, mouse, tools->mode, pivot())) return true;
    }
    f32 nearest = 14.0f * view.scale;
    Pick found;
    const auto look = [&](Vec3 at, Kind kind, u32 index) {
        Vec2 pixel;
        if (!view.project(at, pixel) || length(pixel - mouse) >= nearest) return;
        nearest = length(pixel - mouse);
        found = {kind, index};
    };
    for (u32 i = 0; i < source().links.size(); ++i) {
        look(source().links[i].from, Kind::From, i);
        look(source().links[i].to, Kind::To, i);
    }
    for (u32 i = 0; i < source().zones.size(); ++i) look(source().zones[i].center, Kind::Zone, i);
    if (found.kind != Kind::None) m_pick = found;
    return true;
}

void NavigationEditor::drag(Vec2 mouse, u8) {
    const Vec2 step = mouse - m_mouse;
    m_mouse = mouse;
    if (m_draws) {
        Vec3 place;
        if (!groundAt(mouse, place)) return;
        m_ends = place;
        if (tool == Tool::Way) tryWay(m_begins, m_ends);
        return;
    }
    if (m_gizmo.held()) return moveTo(m_gizmo.drag(mouse, tools->snap).apply(m_start));
    view.orbit(step);
}

void NavigationEditor::release(Vec2, u8) {
    if (m_draws && tool == Tool::Link && length(m_ends - m_begins) > 0.1f) addLink(m_begins, m_ends);
    m_draws = false;
    m_gizmo.end();
    m_history.seal();
}

void NavigationEditor::cancel() {
    if (m_gizmo.held()) change(m_before, "Move", kMerge + (m_pick.kind == Kind::Zone ? 1 : 2));
    m_gizmo.end();
    m_draws = false;
}

bool NavigationEditor::key(Key key, u8 modifiers) {
    if (modifiers & (platform::kModifierControl | platform::kModifierAlt)) return false;
    switch (key) {
    case Key::T: tool = tool == Tool::Way ? Tool::Select : Tool::Way; return true;
    case Key::L: tool = tool == Tool::Link ? Tool::Select : Tool::Link; return true;
    case Key::Escape:
        if (tool == Tool::Select) return false;
        tool = Tool::Select;
        return true;
    case Key::Delete: removePicked(); return true;
    default: return false;
    }
}

// --- What the user sees ---------------------------------------------------------------------------------------------------------------------

Aabb NavigationEditor::bounds() const {
    if (m_ground.polygons().empty()) return {{-5, 0, -5}, {5, 2, 5}};
    return {m_ground.bounds().min, m_ground.bounds().max + Vec3{0, 2, 0}};
}

ui::Color NavigationEditor::colorOf(u32 polygon) const {
    static constexpr u32 kColors[] = {0x3FA9F5, 0xF2A93B, 0x8BC34A, 0xE0647A, 0xB56BE0, 0x3FC7C7, 0xD9D34A, 0xFF7F50};
    const u32 number = showParts ? m_partOf[polygon] : static_cast<u32>(m_ground.polygons()[polygon].area);
    return ui::Color::hex(kColors[number % 8]);
}

void NavigationEditor::draw() {
    if (m_stage.headless()) return;
    render::DebugDraw& lines = m_stage.engine().debugDraw();
    const Vec3 lift{0, 0.04f, 0};
    // Only what is near in large levels
    const f32 far = view.kind == ViewKind::Perspective ? max(view.distance * 3.0f, 60.0f) : view.height * 2.0f;
    for (u32 i = 0; i < m_ground.polygons().size(); ++i) {
        const NavPolygon& p = m_ground.polygons()[i];
        const u32* const corners = m_ground.corners().data() + p.first;
        const auto at = [&](u32 k) { return m_ground.positions()[corners[k % p.count]] + lift; };
        const Vec3 away = at(0) - view.focus;
        if (length(Vec2{away.x, away.z}) > far) continue;
        LinearColor color = colorOf(i).toLinear();
        color.a = 0.35f;
        for (u32 k = 2; k < p.count; ++k) lines.triangle(at(0), at(k - 1), at(k), color);
        color.a = 0.5f;
        for (u32 k = 0; k < p.count; ++k) {
            const bool border = m_ground.neighbors()[p.first + k] == NavMesh::kNone;
            if (border || corners[k] < corners[(k + 1) % p.count]) lines.line(at(k), at(k + 1), border ? LinearColor{1, 1, 1, 0.9f} : color);
        }
    }
    const auto chosen = [&](Kind kind, u32 i) { return m_pick.index == i && (m_pick.kind == kind || (kind == Kind::From && m_pick.kind == Kind::To)); };
    for (u32 i = 0; i < source().zones.size(); ++i) {
        const Source::Zone& z = source().zones[i];
        lines.box(Transform{z.center, Quat::fromAxisAngle({0, 1, 0}, z.turn * kDegreesToRadians), z.size}.toMat4(), chosen(Kind::Zone, i) ? LinearColor{1, 0.75f, 0.2f, 1} : LinearColor{0.7f, 0.7f, 0.8f, 0.8f}, 0.0f, false);
    }
    const auto arc = [&](Vec3 from, Vec3 to, LinearColor color, bool twoWay) {
        const f32 height = 0.3f + length(to - from) * 0.15f;
        Vec3 last = from;
        for (u32 s = 1; s <= 16; ++s) {
            const f32 t = static_cast<f32>(s) / 16.0f;
            const Vec3 next = lerp(from, to, t) + Vec3{0, 4.0f * t * (1.0f - t) * height, 0};
            if (s == 16) lines.arrow(last, next, color, 0.25f, 0.0f, false);
            else if (s == 1 && twoWay) lines.arrow(next, last, color, 0.25f, 0.0f, false);
            else lines.line(last, next, color, 0.0f, false);
            last = next;
        }
    };
    for (u32 i = 0; i < source().links.size(); ++i) {
        const Source::Link& l = source().links[i];
        const bool lost = i < m_ground.links().size() && (m_ground.links()[i].fromPolygon == NavMesh::kNone || m_ground.links()[i].toPolygon == NavMesh::kNone);
        const LinearColor color = lost ? LinearColor{1, 0.1f, 0.1f, 1} : chosen(Kind::From, i) ? LinearColor{1, 0.75f, 0.2f, 1} : LinearColor{0.7f, 0.3f, 1, 1};
        arc(l.from, l.to, color, l.twoWay);
        lines.circle(l.from, {0, 1, 0}, l.radius, color, 24, 0.0f, false);
        lines.circle(l.to, {0, 1, 0}, l.radius, color, 24, 0.0f, false);
    }
    if (m_draws && tool == Tool::Link) arc(m_begins, m_ends, {1, 0.75f, 0.2f, 1}, true);
    for (u32 i = 0; m_tries && i + 1 < m_way.points.size(); ++i) {
        const LinearColor color = m_way.complete ? LinearColor{0.2f, 1, 0.3f, 1} : LinearColor{1, 0.5f, 0.1f, 1};
        // The rest of it is drawn in overlay(), as a broad line
        if (m_way.points[i].link != Handle{}) arc(m_way.points[i].position, m_way.points[i + 1].position, color, false);
    }
}

void NavigationEditor::overlay(ui::Context& ui, ui::DrawList& list) {
    const f32 unit = view.scale;
    const ui::TextStyle style{ui.fontFamily(), 13.0f * unit};
    const auto write = [&](Vec2 at, StringView text, ui::Color color) {
        list.text(at + Vec2{unit}, style, text, ui::Color::hex(0x000000, 180));
        list.text(at, style, text, color);
    };
    const auto handle = [&](Vec3 at, bool chosen, StringView name) {
        Vec2 pixel;
        if (!view.project(at, pixel)) return;
        list.circle(pixel, (chosen ? 5.0f : 4.0f) * unit, chosen ? ui.style().accent : ui::Color::hex(0xFFFFE0, 200));
        if (!name.empty()) write(pixel + Vec2{9, -9} * unit, name, chosen ? ui.style().text : ui.style().textDim);
    };
    for (u32 i = 0; i < source().links.size(); ++i) {
        handle(source().links[i].from, m_pick.kind == Kind::From && m_pick.index == i, {});
        handle(source().links[i].to, m_pick.kind == Kind::To && m_pick.index == i, {});
    }
    for (u32 i = 0; i < source().zones.size(); ++i) {
        const Source::Zone& z = source().zones[i];
        handle(z.center, m_pick.kind == Kind::Zone && m_pick.index == i, !z.area.empty() ? z.area.view() : source().areas.empty() ? StringView("Ground") : source().areas[0].name.view());
    }
    if (m_tries) {
        const ui::Color color = m_way.complete ? ui::Color::hex(0x5CFF7A) : ui::Color::hex(0xFFA040);
        for (u32 i = 0; i + 1 < m_way.points.size(); ++i) {
            Vec2 a, b;
            if (m_way.points[i].link != Handle{} || !view.project(m_way.points[i].position, a) || !view.project(m_way.points[i + 1].position, b)) continue;
            list.line(a, b, ui::Color::hex(0x000000, 120), 5.0f * unit);
            list.line(a, b, color, 3.0f * unit);
        }
        handle(m_from, true, "Start");
        handle(m_to, true, m_way.empty() ? String("No ground here") : m_way.complete ? String::format("%.1f m, costs %.1f", static_cast<f64>(m_way.length()), static_cast<f64>(m_way.cost)) : String("Cannot be reached"));
    }
    if (hasHandle()) m_gizmo.draw(list, view, m_mouse, tools->mode, pivot());
    const Vec2 at{view.rect.min.x + 8.0f * unit, view.rect.max.y - 24.0f * unit};
    const bool failed = m_scene.state() == asset::AssetState::Failed || m_model.state() == asset::AssetState::Failed;
    if (m_level.isNull()) write(at, "Choose the scene or the model whose ground it is", ui.style().text);
    else if (failed) write(at, "It cannot be loaded. The console says why.", ui.style().error);
    else if (working()) write(at, "Finding the ground...", ui.style().text);
    else if (!m_error.empty()) write(at, m_error, ui.style().error);
    else if (tool == Tool::Way) write(at, "Press where a way begins, and draw to where it ends. Escape: done", ui.style().text);
    else if (tool == Tool::Link) write(at, "Press where a link begins, and draw to where it ends. Escape: done", ui.style().text);
    else write(at, String::format("%.0f m2 in %u polygons", static_cast<f64>(m_area), static_cast<u32>(m_ground.polygons().size())), ui.style().text);
}

bool NavigationEditor::areaField(ui::Context& ui, String& area) const {
    bool edited = false;
    const StringView first = source().areas.empty() ? StringView("Ground") : source().areas[0].name.view();
    if (ui.beginCombo("Area", area.empty() ? first : area.view())) {
        for (const Source::Area& a : source().areas) {
            if (ui.selectable(a.name, a.name == (area.empty() ? first : area.view()))) area = a.name, edited = true;
        }
        ui.endCombo();
    }
    return edited;
}

void NavigationEditor::groundPanel(ui::Context& ui) {
    Source next = source();
    bool edited = false;
    String scene = next.scene.empty() ? String() : String("@") + next.scene;
    if (pickFile(ui, "Scene", scene, ".scene")) {
        next.scene = scene.empty() ? String() : assetOf(scene);
        if (ofScene() != !next.scene.empty()) next.mesh.clear();
        if (!next.scene.empty()) next.model.clear(), next.node.clear(), next.generate = true;
        edited = true;
    }
    ui.tooltip("Its ground is what has colliders and stands still, and its terrain");
    if (next.scene.empty()) {
        if (pickFile(ui, "Or a model", next.model, ".glb .gltf .model")) edited = true;
        if (!next.model.empty()) {
            edited |= ui.textField("Only its part", next.node);
            bool exact = !next.generate;
            if (ui.checkbox("It is the ground itself", exact)) next.generate = !exact, edited = true;
            ui.tooltip("Its triangles are where one can walk, as they were drawn. Otherwise it is a level, in which the ground is found");
        }
    }
    if (next.generate) {
        NavMeshSettings& s = next.settings;
        edited |= ui.drag("Radius", s.agentRadius, 0.01f, 0.05f, 10.0f);
        ui.tooltip("Of those who walk there: the ground ends this far from walls and edges");
        edited |= ui.drag("Height", s.agentHeight, 0.01f, 0.1f, 50.0f);
        edited |= ui.drag("Highest step", s.climb, 0.01f, 0.0f, 10.0f);
        edited |= ui.slider("Steepest slope", s.maxSlope, 0.0f, 85.0f, "%.0f");
        if (ui.section("Exactness", false)) {
            edited |= ui.drag("Cells", s.cellSize, 0.005f, 0.05f, 2.0f);
            ui.tooltip("The level is looked at in cells of this size, in meters. Half the radius is good; smaller ones take longer");
            edited |= ui.drag("Borders", s.borderError, 0.01f, 0.02f, 5.0f);
            ui.tooltip("How far borders may be from where they are. More: fewer polygons, faster searches");
            edited |= ui.drag("Heights", s.heightError, 0.01f, 0.02f, 5.0f);
            edited |= ui.drag("Smallest place", s.smallestArea, 0.05f, 0.0f, 1000.0f);
            ui.tooltip("Smaller places that lead nowhere are left out, in square meters");
            edited |= ui.checkbox("Things are solid", s.solid);
            ui.tooltip("Off for levels where one can walk below roofs that only have an upper side");
        }
    } else if (!next.model.empty()) {
        edited |= ui.slider("Steepest slope", next.maxSlope, 0.0f, 89.0f, "%.0f");
    }
    if (edited) change(next, "Ground", kMerge + 0x10);
    if (working()) return ui.label("Finding the ground...", ui.style().textDim);
    if (!m_error.empty()) return ui.label(m_error, ui.style().error);
    if (m_ground.polygons().empty()) return;
    ui.label(String::format("%.0f m2 in %u polygons, found in %.2f s", static_cast<f64>(m_area), static_cast<u32>(m_ground.polygons().size()), static_cast<f64>(m_seconds)), ui.style().textDim);
    if (m_groundChanged && !m_history.modified()) ui.label("The scene has changed since this was saved", ui.style().warning);
    if (m_parts > 1) ui.label(String::format("%u parts that no way connects", m_parts), ui.style().warning);
    ui.checkbox("Show the parts", showParts);
    ui.tooltip("Each in its own color, instead of the areas");
}

void NavigationEditor::areaPanel(ui::Context& ui) {
    for (u32 i = 0; i < source().areas.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        String name = source().areas[i].name;
        if (ui.textField(i == 0 ? "All ground" : "Name", name)) renameArea(i, name);
        ui.tooltip(i == 0 ? "What is nothing else" : "Of a zone, or of a material: \"Water\" is for all that has Water.material, or a material with this name in a model");
        Source next = source();
        bool edited = false;
        const f32 widths[] = {0.4f, 0.3f, 0.3f};
        if (i > 0) ui.row(widths);
        ui.beginDisabled(next.areas[i].blocked);
        edited |= ui.drag("Cost", next.areas[i].cost, 0.02f, 1.0f, 1000.0f);
        ui.tooltip("Of a meter there. 3: a way around that is up to three times as long is better");
        ui.endDisabled();
        if (i > 0) {
            edited |= ui.checkbox("Blocked", next.areas[i].blocked);
            ui.tooltip("Nobody can walk there");
            if (ui.button("Remove")) {
                removeArea(i);
                ui.row(1);
                ui.popId();
                return;
            }
            ui.row(1);
        }
        ui.popId();
        if (edited) change(next, "Area", kMerge + 0x20 + i);
    }
    if (ui.button("Add an area")) addArea("Water");
}

void NavigationEditor::zonePanel(ui::Context& ui) {
    for (u32 i = 0; i < source().zones.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        const Source::Zone& z = source().zones[i];
        if (ui.selectable(String::format("%u: %s", i + 1, z.area.empty() ? "all ground" : z.area.cStr()), m_pick.kind == Kind::Zone && m_pick.index == i)) m_pick = {Kind::Zone, i};
        ui.popId();
    }
    if (ui.button("Add a zone")) addZone(view.focus);
    ui.tooltip("A box in the middle of the picture. The ground inside of it has another area");
    if (m_pick.kind != Kind::Zone || m_pick.index >= source().zones.size()) return;
    Source next = source();
    Source::Zone& z = next.zones[m_pick.index];
    bool edited = areaField(ui, z.area);
    edited |= ui.drag("Center", z.center);
    if (ui.drag("Size", z.size)) z.size = max(z.size, Vec3{0.1f}), edited = true;
    edited |= ui.drag("Turned by", z.turn, 0.5f, -360.0f, 360.0f, "%.0f");
    if (edited) change(next, "Zone", kMerge + 0x11);
    if (ui.button("Remove")) removePicked();
}

void NavigationEditor::linkPanel(ui::Context& ui) {
    if (m_lostLinks > 0) ui.label(String::format("%u do not begin and end on the ground", m_lostLinks), ui.style().error);
    const bool isLink = m_pick.kind == Kind::From || m_pick.kind == Kind::To;
    for (u32 i = 0; i < source().links.size(); ++i) {
        ui.pushId(static_cast<u64>(i));
        const Source::Link& l = source().links[i];
        if (ui.selectable(String::format("%u: %.1f m%s", i + 1, static_cast<f64>(length(l.to - l.from)), l.twoWay ? "" : ", one way"), isLink && m_pick.index == i)) m_pick = {Kind::To, i};
        ui.popId();
    }
    bool drawing = tool == Tool::Link;
    if (ui.checkbox("Draw links (L)", drawing)) tool = drawing ? Tool::Link : Tool::Select;
    ui.tooltip("Jumps, ladders, doors: from one place on the ground to another");
    if (!isLink || m_pick.index >= source().links.size()) return;
    Source next = source();
    Source::Link& l = next.links[m_pick.index];
    bool edited = ui.drag("From", l.from);
    edited |= ui.drag("To", l.to);
    edited |= ui.drag("Within", l.radius, 0.01f, 0.05f, 20.0f);
    ui.tooltip("How near one has to be to use it, in meters");
    edited |= areaField(ui, l.area);
    ui.tooltip("The game can see it there: \"Ladder\" plays another animation than \"Jump\"");
    edited |= ui.checkbox("In both directions", l.twoWay);
    if (edited) change(next, "Link", kMerge + 0x12);
    if (ui.button("Remove")) removePicked();
}

void NavigationEditor::panel(ui::Context& ui) {
    if (ui.section("Ground")) groundPanel(ui);
    if (ui.section("Areas")) areaPanel(ui);
    if (source().generate && ui.section("Zones")) zonePanel(ui);
    if (ui.section("Links")) linkPanel(ui);
    if (ui.section("Try a way")) {
        bool trying = tool == Tool::Way;
        if (ui.checkbox("Draw ways (T)", trying)) tool = trying ? Tool::Way : Tool::Select;
        if (m_tries) {
            ui.label(m_way.empty() ? String("There is no ground at its start") : String::format("%.2f m, costs %.2f, %u corners, through %u polygons", static_cast<f64>(m_way.length()), static_cast<f64>(m_way.cost), m_way.points.size(), m_way.polygons.size()));
            if (!m_way.empty() && !m_way.complete) ui.label("The goal cannot be reached from there", ui.style().warning);
            if (ui.button("Forget it")) m_tries = false, m_way.clear();
        }
    }
}

} // namespace nt::editor
