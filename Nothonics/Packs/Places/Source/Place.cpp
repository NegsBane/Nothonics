#include <Nothonics/Packs/Places/Place.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::places {

using namespace runtime;
i32 brokenAs(u32 cell);

namespace {
constexpr f32 kThin = 0.25f; // half of a wall of a house
constexpr f32 kWallAbove = 1.2f, kEaves = 0.45f; // walls outdoors are higher than a room, and roofs reach out over them
constexpr u32 kSteps = 5; // of a stair: from the front, m
constexpr f32 kStepFront = 1.35f, kStepDeep = 0.5f, kStepHigh = 0.24f;
constexpr i32 kAround[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
u32 chanceAt(i32 x, i32 y, u32 seed) {
    u32 h = static_cast<u32>(x) * 73856093u ^ static_cast<u32>(y) * 19349663u ^ seed * 83492791u;
    h ^= h >> 13, h *= 0x5BD1E995u, h ^= h >> 15;
    return h;
}

// Meshes by material, for one entity
struct Parts {
    geometry::Mesh mesh;
    Array<render::MaterialId> materials;
    struct Group {
        render::MaterialId material;
        Array<u32> indices;
    };
    Array<Group> groups;
    Array<u32>& of(render::MaterialId material) {
        for (Group& g : groups) {
            if (g.material == material) return g.indices;
        }
        groups.push(Group{material, {}});
        return groups.back().indices;
    }
    // a, b, c, d around it, seen from the side of the normal. sloped: its picture runs across the slope and down it, as courses
    // of tiles do, whichever way the slope looks
    void quad(render::MaterialId material, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 normal, bool sloped = false) {
        const u32 first = mesh.positions.size();
        const bool level = abs(normal.y) > (sloped ? 0.999f : 0.6f);
        const Vec3 along = level ? Vec3{1, 0, 0} : normalize(cross(Vec3{0, 1, 0}, normal));
        const Vec3 up = level ? Vec3{0, 0, 1} : sloped ? normalize(Vec3{0, -1, 0} + normal * normal.y) : Vec3{0, -1, 0};
        const Vec3 corners[] = {a, b, c, d};
        for (const Vec3& p : corners) mesh.positions.push(p), mesh.normals.push(normal), mesh.uvs.push(Vec2{dot(p, along), dot(p, up)}), mesh.tangents.push(Vec4{along.x, along.y, along.z, level ? -1.0f : 1.0f});
        Array<u32>& into = of(material);
        if (dot(cross(b - a, c - a), normal) > 0.0f) into.pushAll(first, first + 1, first + 2), into.pushAll(first, first + 2, first + 3);
        else into.pushAll(first, first + 2, first + 1), into.pushAll(first, first + 3, first + 2);
    }
    void flat(render::MaterialId material, f32 x0, f32 z0, f32 x1, f32 z1, f32 y, bool up = true) { quad(material, {x0, y, z0}, {x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {0, up ? 1.0f : -1.0f, 0}); }
    void box(render::MaterialId material, Vec3 low, Vec3 high, u32 sides = 0x3F) {
        if (sides & 1) quad(material, {low.x, low.y, low.z}, {high.x, low.y, low.z}, {high.x, high.y, low.z}, {low.x, high.y, low.z}, {0, 0, -1});
        if (sides & 2) quad(material, {high.x, low.y, low.z}, {high.x, low.y, high.z}, {high.x, high.y, high.z}, {high.x, high.y, low.z}, {1, 0, 0});
        if (sides & 4) quad(material, {low.x, low.y, high.z}, {high.x, low.y, high.z}, {high.x, high.y, high.z}, {low.x, high.y, high.z}, {0, 0, 1});
        if (sides & 8) quad(material, {low.x, low.y, low.z}, {low.x, low.y, high.z}, {low.x, high.y, high.z}, {low.x, high.y, low.z}, {-1, 0, 0});
        if (sides & 16) flat(material, low.x, low.z, high.x, high.z, high.y);
        if (sides & 32) flat(material, low.x, low.z, high.x, high.z, low.y, false);
    }
    Entity show(Engine& engine, Array<render::MeshId>& own) {
        if (groups.empty() || engine.headless()) return {};
        for (u32 i = 0; i < groups.size(); ++i) {
            mesh.submeshes.push(geometry::Submesh{mesh.indices.size(), groups[i].indices.size(), i});
            for (const u32 index : groups[i].indices) mesh.indices.push(index);
            materials.push(groups[i].material);
        }
        MeshRenderer shown;
        shown.mesh = engine.scene().addMesh(mesh), shown.materials = move(materials);
        own.push(shown.mesh);
        return engine.world().create(LocalTransform{}, move(shown));
    }
};

bool solid(StringView name) { return name == "rock" || name == "masonry" || name == "warped"; }
} // namespace

bool Place::wallish(i32 x, i32 y) const { return whatIs(m_plan.at(x, y)) == What::Wall; }
bool Place::isLocked(i32 x, i32 y) const { return m_locked.size() && [&] {
    for (const u32 c : m_locked) {
        if (c == static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)) return true;
    }
    return false;
}(); }
Place::Door* Place::doorAt(i32 x, i32 y) {
    for (Door& door : m_doors) {
        if (door.x == x && door.y == y) return &door;
    }
    return nullptr;
}

// With its mesh, if that was made for it alone
void Place::drop(Entity entity) {
    ecs::World& world = m_engine->world();
    if (entity.isNull() || !world.alive(entity)) return;
    const MeshRenderer* const shown = world.get<MeshRenderer>(entity);
    const render::MeshId mesh = shown ? shown->mesh : render::kInvalidMesh;
    world.destroyRecursive(entity);
    for (u32 i = 0; mesh != render::kInvalidMesh && i < m_meshes.size(); ++i) {
        if (m_meshes[i] != mesh) continue;
        m_engine->scene().meshes().remove(mesh);
        m_meshes[i] = m_meshes.back(), m_meshes.pop();
        break;
    }
}

void Place::clear() {
    if (!m_engine) return;
    const auto drop = [&](Entity entity) { this->drop(entity); };
    for (Section& section : m_sections) {
        for (const Entity e : section.entities) drop(e);
    }
    m_homes.clear(), m_taken.clear();
    for (Roof& roof : m_roofs) drop(roof.entity);
    for (const Entity e : m_others) drop(e);
    drop(m_marks), m_marks = {};
    for (Plan& plan : m_plans) dropPlan(plan);
    for (const Leaving& gone : m_leaving) drop(gone.entity);
    m_plans.clear(), m_leaving.clear();
    m_sections.clear(), m_doors.clear(), m_roofs.clear(), m_others.clear(), m_routes.clear(), m_locked.clear(), m_chests.clear();
    m_levers.clear(), m_openings.clear(), m_house.clear(), m_looks.clear();
    m_torches = 0;
}

void Place::build(Engine& engine, PlaceKit& kit, medieval::MedievalKit& things, const PlacePlan& plan) {
    clear();
    m_engine = &engine, m_kit = &kit, m_things = &things, m_plan = plan;
    kit.rest();
    m_time = 0.0f;
    engine.unseenLayers |= kBarrierLayer;
    m_across = (plan.width + kSection - 1) / kSection;
    m_sections.resize(m_across * ((plan.height + kSection - 1) / kSection));
    const Vec3 size{static_cast<f32>(plan.width) * kCell, 0, static_cast<f32>(plan.height) * kCell};
    ecs::World& world = engine.world();
    const auto slab = [&](Vec3 at, Vec3 half) { m_others.push(world.create(LocalTransform{Transform::fromTranslation(at)}, Collider{physics::Shape::makeBox(half), {}, {}, false})); };
    if (!plan.inside) { // the land goes on
        Parts land;
        const render::MaterialId grass = kit.ground(plan.around, 0, plan.seed);
        const f32 low = plan.around >= Ground::Water ? -0.22f : 0.0f; // as deep as cells of it
        const f32 kFar = plan.beyond;
        land.flat(grass, -kFar, -kFar, size.x + kFar, 0, low), land.flat(grass, -kFar, size.z, size.x + kFar, size.z + kFar, low), land.flat(grass, -kFar, 0, 0, size.z, low), land.flat(grass, size.x, 0, size.x + kFar, size.z, low);
        m_others.push(land.show(engine, m_meshes));
    }
    slab({size.x * 0.5f, -1.0f, size.z * 0.5f}, {size.x * 0.5f + 8.0f, 1.0f, size.z * 0.5f + 8.0f});
    if (plan.inside) slab({size.x * 0.5f, tall() + 1.0f, size.z * 0.5f}, {size.x * 0.5f, 1.0f, size.z * 0.5f});
    // Nobody walks off the edge
    const auto edge = [&](Vec3 at, Vec3 half) {
        Collider wall{physics::Shape::makeBox(half), {}, {}, false};
        wall.filter.layers = kBarrierLayer;
        m_others.push(world.create(LocalTransform{Transform::fromTranslation(at)}, wall));
    };
    edge({size.x * 0.5f, 4, -0.5f}, {size.x * 0.5f, 5, 0.5f}), edge({size.x * 0.5f, 4, size.z + 0.5f}, {size.x * 0.5f, 5, 0.5f}), edge({-0.5f, 4, size.z * 0.5f}, {0.5f, 5, size.z * 0.5f}), edge({size.x + 0.5f, 4, size.z * 0.5f}, {0.5f, 5, size.z * 0.5f});
    findHouses();
    for (u32 i = 0; i < m_sections.size(); ++i) buildSection(i % m_across, i / m_across);
    if (!plan.inside) buildRoofs(), buildHomes();
}

void Place::buildHomes() {
    m_homes.create(*m_engine, m_kit->library);
    if (m_plan.homes.empty()) return;
    m_taken.resize(m_plan.width * m_plan.height);
    for (u8& t : m_taken) t = 0;
    for (const PlacePlan::Home& home : m_plan.homes) {
        if (home.kind == models::kNoKind || !m_plan.has(home.x, home.y) || !m_plan.has(home.x + home.w - 1, home.y + home.h - 1) || m_homes.count() >= 255) continue;
        const bool sideways = home.door % 2 != 0;
        const f32 wide = static_cast<f32>(sideways ? home.h : home.w) * kCell, deep = static_cast<f32>(sideways ? home.w : home.h) * kCell;
        constexpr f32 kYard = 0.9f; // before the door; its gate is just outside of the lot then
        Array<u32> fitting;
        for (u32 v = 1; v <= models::versionsOf(home.kind); ++v) {
            const Aabb box = models::boundsOf(home.kind, v);
            if (box.max.x - box.min.x < wide - 0.2f && box.max.z - box.min.z + kYard < deep + 0.05f) fitting.push(v);
        }
        if (fitting.empty()) continue;
        const u32 version = fitting[models::mixLuck(home.luck, 0x401E) % fitting.size()];
        const Aabb box = models::boundsOf(home.kind, version);
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(home.door % 4) * kHalfPi);
        const Vec3 lot{(static_cast<f32>(home.x) + 0.5f * static_cast<f32>(home.w)) * kCell, 0, (static_cast<f32>(home.y) + 0.5f * static_cast<f32>(home.h)) * kCell};
        const Vec3 middle = lot + turn.rotate({-box.center().x, 0, deep * 0.5f - kYard - box.max.z});
        const u32 number = m_homes.add(home.kind, home.luck, Transform{middle, turn, Vec3{1.0f}}, {.version = version});
        for (i32 y = home.y; y < home.y + home.h; ++y) {
            for (i32 x = home.x; x < home.x + home.w; ++x) m_taken[static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)] = static_cast<u8>(number + 1);
        }
    }
}

void Place::mark(Span<const Mark> marks) {
    if (!m_engine) return;
    drop(m_marks), m_marks = {};
    Parts frames;
    for (const Mark& m : marks) {
        const Vec3 c = at(m.x, m.y);
        const render::MaterialId glow = m_kit->glow(m.color);
        constexpr f32 kOut = kCell * 0.5f - 0.08f, kIn = kOut - 0.09f, kLow = 0.02f, kHigh = 0.06f;
        frames.box(glow, c + Vec3{-kOut, kLow, -kOut}, c + Vec3{kOut, kHigh, -kIn}, 0x1F), frames.box(glow, c + Vec3{-kOut, kLow, kIn}, c + Vec3{kOut, kHigh, kOut}, 0x1F);
        frames.box(glow, c + Vec3{-kOut, kLow, -kIn}, c + Vec3{-kIn, kHigh, kIn}, 0x1F), frames.box(glow, c + Vec3{kIn, kLow, -kIn}, c + Vec3{kOut, kHigh, kIn}, 0x1F);
    }
    m_marks = frames.show(*m_engine, m_meshes);
    // What a mark shows stays while the mark is the same: a model takes a moment to come, and would flicker
    ecs::World& world = m_engine->world();
    const auto same = [](const Mark& a, const Mark& b) { return a.x == b.x && a.y == b.y && a.cell == b.cell && (a.done >= 0.0f) == (b.done >= 0.0f); };
    for (u32 i = m_plans.size(); i-- > 0;) {
        bool stays = false;
        for (const Mark& m : marks) stays = stays || same(m, m_plans[i].mark);
        if (!stays) dropPlan(m_plans[i]), m_plans.removeAtSwap(i);
    }
    for (const Mark& m : marks) {
        if ((!m.cell && m.done < 0.0f) || !m_plan.has(m.x, m.y)) continue;
        Plan* plan = nullptr;
        for (Plan& p : m_plans) plan = same(m, p.mark) ? &p : plan;
        if (!plan) {
            plan = &m_plans.emplace();
            plan->mark = m;
            if (m.cell && m.cell != m_plan.at(m.x, m.y)) showPlan(*plan);
            if (m.done >= 0.0f) {
                HealthBar bar;
                bar.offset = {0, 1.7f, 0}, bar.width = 1.1f, bar.full = bar.low = ui::Color::hex(m.color), bar.farthest = 24.0f, bar.behindWalls = true; // (the tree it is about would hide it)
                plan->bar = world.create(LocalTransform{Transform::fromTranslation(at(m.x, m.y))}, Health{0.0f, 1.0f}, move(bar));
            }
        }
        plan->mark = m;
        if (Health* const work = plan->bar.isNull() ? nullptr : world.getMut<Health>(plan->bar)) work->now = saturate(m.done);
    }
}

// What would stand on a cell, without a body: whoever plans it walks through it
void Place::showPlan(Plan& plan) {
    const i32 x = plan.mark.x, y = plan.mark.y;
    const u32 cell = plan.mark.cell, was = m_plan.at(x, y);
    const What what = whatIs(cell);
    const Vec3 middle = at(x, y);
    Section made;
    if (what == What::Wall || what == What::Door) {
        // Its outline, turned as its neighbors stand, in the color of its frame: one sees through a wall that is not there yet
        const auto joins = [&](i32 ax, i32 ay) { const What w = whatIs(m_plan.at(ax, ay)); return w == What::Wall || w == What::Door; };
        const bool alongZ = (joins(x, y - 1) || joins(x, y + 1)) && !joins(x - 1, y) && !joins(x + 1, y);
        const bool door = what == What::Door;
        const f32 half = door ? 1.0f : kCell * 0.5f - 0.05f, thick = m_plan.inside && !door ? half : kThin, high = door ? 2.3f : tall();
        const Vec3 reach = alongZ ? Vec3{thick, 0, half} : Vec3{half, 0, thick};
        const render::MaterialId glow = m_kit->glow(plan.mark.color);
        constexpr f32 kBar = 0.035f;
        Parts piece;
        for (u32 corner = 0; corner < 4; ++corner) { // four posts, and the edges between their tops
            const Vec3 foot = middle + Vec3{corner & 1 ? reach.x : -reach.x, 0, corner & 2 ? reach.z : -reach.z};
            piece.box(glow, foot - Vec3{kBar, 0, kBar}, foot + Vec3{kBar, high, kBar}, 0x1F);
        }
        const Vec3 top = middle + Vec3{0, high, 0};
        for (u32 i = 0; i < 2; ++i) {
            const f32 side = i ? 1.0f : -1.0f;
            piece.box(glow, top + Vec3{-reach.x, -kBar, side * reach.z - kBar}, top + Vec3{reach.x, kBar, side * reach.z + kBar});
            piece.box(glow, top + Vec3{side * reach.x - kBar, -kBar, -reach.z}, top + Vec3{side * reach.x + kBar, kBar, reach.z});
        }
        made.entities.push(piece.show(*m_engine, m_meshes));
    } else if (what == What::Floor || what == What::Hazard) { // a patch of that ground
        const Ground ground = groundOf(cell) == Ground::Count ? Ground::Flags : groundOf(cell);
        constexpr f32 kPatch = kCell * 0.5f - 0.3f;
        Parts piece;
        piece.flat(m_kit->ground(ground, 0, m_plan.seed), middle.x - kPatch, middle.z - kPatch, middle.x + kPatch, middle.z + kPatch, 0.03f);
        made.entities.push(piece.show(*m_engine, m_meshes));
    } else if (what != What::Nothing) { // the thing itself, as if it stood there
        m_plan.set(static_cast<u32>(x), static_cast<u32>(y), cell), m_planning = true;
        addThing(made, x, y);
        m_plan.set(static_cast<u32>(x), static_cast<u32>(y), was), m_planning = false;
        // A little smaller than it will be: beside the real one nobody takes it for that
        for (const Entity e : made.entities) {
            if (LocalTransform* const stands = e.isNull() ? nullptr : m_engine->world().getMut<LocalTransform>(e)) stands->value.scale = stands->value.scale * 0.88f;
        }
    }
    ecs::World& world = m_engine->world();
    for (const Entity e : made.entities) {
        const LocalTransform* const stands = e.isNull() ? nullptr : world.get<LocalTransform>(e);
        if (stands) plan.entities.push(e), plan.heights.push(stands->value.translation.y);
    }
}

void Place::dropPlan(Plan& plan) {
    for (const Entity e : plan.entities) drop(e);
    if (!plan.bar.isNull() && m_engine->world().alive(plan.bar)) m_engine->world().destroy(plan.bar);
    plan.entities.clear(), plan.heights.clear(), plan.bar = {};
}

// What stood on a cell is taken out of its section before that is made anew, and goes by itself: see update()
void Place::leave(u32 x, u32 y) {
    const u32 was = m_plan.at(static_cast<i32>(x), static_cast<i32>(y));
    const StringView name = placeCellName(was);
    const What what = whatIs(was);
    const bool boulder = !m_plan.inside && name == "rock";
    if ((what != What::Thing && what != What::Ornament && !boulder) || brokenAs(was) >= 0) return;
    Section& section = m_sections[y / kSection * m_across + x / kSection];
    if (section.stale) return; // (changed twice in a moment: nothing of it is there yet)
    ecs::World& world = m_engine->world();
    const bool tree = name == "tree" || name == "ornamental_tree" || name == "pine" || name == "palm";
    const f32 turn = static_cast<f32>(chanceAt(static_cast<i32>(x), static_cast<i32>(y), m_plan.seed + 3) % 628) * 0.01f;
    const f32 left = static_cast<f32>(x) * kCell, top = static_cast<f32>(y) * kCell;
    for (u32 i = section.entities.size(); i-- > 0;) {
        const Entity e = section.entities[i];
        if (i + 1 == section.entities.size() || e.isNull() || !world.alive(e)) continue; // (the last one is the ground of all of it)
        const LocalTransform* const stands = world.get<LocalTransform>(e);
        if (!stands || world.has<Collider>(e) || world.has<LightSource>(e)) continue;
        const Vec3 p = stands->value.translation;
        if (p.x < left || p.x >= left + kCell || p.z < top || p.z >= top + kCell) continue;
        m_leaving.push(Leaving{e, stands->value, tree ? Vec3{sin(turn), 0, cos(turn)} : Vec3{}, 0.0f});
        section.entities.removeAt(i);
    }
    // Chips fly where it stood, and dust rises
    const Vec3 middle = at(static_cast<i32>(x), static_cast<i32>(y));
    if (!m_engine->headless()) m_engine->effects().play(tree ? m_things->splinters : m_things->dust, middle + Vec3{0, tree ? 0.9f : 0.4f, 0}), m_engine->effects().play(m_things->cloud, middle + Vec3{0, 0.3f, 0});
}

void Place::change(u32 x, u32 y, u32 cell) {
    if (!m_plan.has(static_cast<i32>(x), static_cast<i32>(y)) || m_plan.at(static_cast<i32>(x), static_cast<i32>(y)) == cell) return;
    // A chest is opened: its lid goes up, and everything else stays as it is. If somebody has smashed it, there is no lid
    if (const Section& section = m_sections[y / kSection * m_across + x / kSection]; !section.stale && cell == placeCell("open_chest") && m_plan.at(static_cast<i32>(x), static_cast<i32>(y)) == placeCell("chest")) {
        m_plan.set(x, y, cell);
        for (const Chest& chest : m_chests) {
            if (chest.x == static_cast<i32>(x) && chest.y == static_cast<i32>(y)) m_things->open(chest.entity);
        }
        return;
    }
    // A lever is pulled: its handle goes over, and everything else stays as it is
    if (const u32 was = m_plan.at(static_cast<i32>(x), static_cast<i32>(y)), off = placeCell("lever"), on = placeCell("pulled_lever"); !m_sections[y / kSection * m_across + x / kSection].stale && ((was == off && cell == on) || (was == on && cell == off))) {
        m_plan.set(x, y, cell);
        for (Lever& lever : m_levers) {
            if (lever.x != static_cast<i32>(x) || lever.y != static_cast<i32>(y)) continue;
            lever.to = cell == on ? 1.0f : 0.0f, lever.set = false;
            if (const LocalTransform* const stands = m_engine->headless() ? nullptr : m_engine->world().get<LocalTransform>(lever.entity)) m_engine->playAt(stands->value.translation, m_things->knock, 0.4f, 0.8f), m_engine->playAt(stands->value.translation, m_things->creak, 0.5f, 0.7f);
        }
        return;
    }
    // Where something is set up on free ground, dust rises: it is there all at once
    if (const What now = whatIs(cell); !m_engine->headless() && walkable(m_plan.at(static_cast<i32>(x), static_cast<i32>(y))) && (now == What::Thing || now == What::Wall || now == What::Door)) m_engine->effects().play(m_things->dust, at(static_cast<i32>(x), static_cast<i32>(y)) + Vec3{0, 0.5f, 0});
    leave(x, y);
    m_plan.set(x, y, cell);
    m_routes.clear();
    if (!m_plan.inside) { // a house may have become another: its windows and doors are made anew, of its make
        const Array<u32> houses = move(m_house);
        const Array<Look> looks = move(m_looks);
        findHouses();
        for (u32 i = 0; i < m_house.size(); ++i) {
            const Look was = houses[i] ? looks[houses[i]] : Look{}, now = m_house[i] ? m_looks[m_house[i]] : Look{};
            if (was.window == now.window && was.frame == now.frame && was.luck == now.luck) continue;
            for (i32 dy = -1; dy <= 1; ++dy) {
                for (i32 dx = -1; dx <= 1; ++dx) {
                    const i32 nx = static_cast<i32>(i % m_plan.width) + dx, ny = static_cast<i32>(i / m_plan.width) + dy;
                    if (m_plan.has(nx, ny)) m_sections[static_cast<u32>(ny) / kSection * m_across + static_cast<u32>(nx) / kSection].stale = true;
                }
            }
        }
    }
    if (const u32 cellHere = y * m_plan.width + x; !m_taken.empty() && m_taken[cellHere] && !walkable(cell)) { // somebody builds there: the house makes room
        const u8 home = m_taken[cellHere];
        m_homes.remove(home - 1u);
        for (u8& t : m_taken) t = t == home ? u8{0} : t;
    }
    // Walls join those beside them
    for (i32 dy = -1; dy <= 1; ++dy) {
        for (i32 dx = -1; dx <= 1; ++dx) {
            const i32 nx = static_cast<i32>(x) + dx, ny = static_cast<i32>(y) + dy;
            if (m_plan.has(nx, ny)) m_sections[static_cast<u32>(ny) / kSection * m_across + static_cast<u32>(nx) / kSection].stale = true;
        }
    }
}

void Place::lock(u32 x, u32 y, bool locked) {
    const u32 cell = y * m_plan.width + x;
    for (u32 i = m_locked.size(); i-- > 0;) {
        if (m_locked[i] == cell) m_locked[i] = m_locked.back(), m_locked.pop();
    }
    if (locked) m_locked.push(cell);
    m_routes.clear();
    Door* const door = doorAt(static_cast<i32>(x), static_cast<i32>(y));
    if (!door) return;
    door->locked = locked;
    ecs::World& world = m_engine->world();
    if (locked && door->bolt.isNull()) door->bolt = world.create(LocalTransform{Transform::fromTranslation(at(door->x, door->y) + Vec3{0, 1.3f, 0})}, Collider{physics::Shape::makeBox(door->across ? Vec3{0.12f, 1.3f, 1.0f} : Vec3{1.0f, 1.3f, 0.12f}), {}, {}, false});
    if (!locked && !door->bolt.isNull()) world.destroy(door->bolt), door->bolt = {};
}

// What lies below things that have no ground of their own is that of the nearest neighbor. Under the sky the land around goes
// on where the plan has nothing, and beyond it: a town has no rim of another look.
Ground Place::groundOn(i32 x, i32 y) const {
    const u32 cell = m_plan.at(x, y);
    if (whatIs(cell) == What::Nothing) return m_plan.inside ? Ground::Count : m_plan.around;
    if (const Ground own = groundOf(cell); own != Ground::Count) {
        if (own != Ground::Grass || m_plan.inside) return own;
        // Under trees and hedges it is as white as beside them, and sand where they stand in nothing but sand
        bool grass = whatIs(cell) == What::Floor, sand = false;
        for (i32 i = 0; i < 9; ++i) {
            const u32 beside = m_plan.at(x + i % 3 - 1, y + i / 3 - 1);
            if (groundOf(beside) == Ground::Snow) return Ground::Snow;
            grass = grass || (groundOf(beside) == Ground::Grass && whatIs(beside) == What::Floor), sand = sand || groundOf(beside) == Ground::Sand;
        }
        return m_plan.around == Ground::Snow ? Ground::Snow : sand && !grass ? Ground::Sand : own;
    }
    for (i32 r = 1; r < 5; ++r) {
        for (i32 dy = -r; dy <= r; ++dy) {
            for (i32 dx = -r; dx <= r; ++dx) {
                if (max(abs(dx), abs(dy)) != r) continue;
                const Ground g = groundOf(m_plan.at(x + dx, y + dy));
                if (g < Ground::Water && !(r > 1 && wallish(x, y))) return g;
            }
        }
    }
    return m_plan.inside ? Ground::Flags : m_plan.around < Ground::Water ? m_plan.around : Ground::Grass;
}

void Place::buildSection(u32 sx, u32 sy) {
    Section& section = m_sections[sy * m_across + sx];
    ecs::World& world = m_engine->world();
    for (const Entity e : section.entities) drop(e);
    section.entities.clear();
    section.stale = false;
    const i32 x0 = static_cast<i32>(sx * kSection), y0 = static_cast<i32>(sy * kSection), x1 = min(x0 + static_cast<i32>(kSection), static_cast<i32>(m_plan.width)), y1 = min(y0 + static_cast<i32>(kSection), static_cast<i32>(m_plan.height));
    for (u32 i = m_doors.size(); i-- > 0;) {
        if (m_doors[i].x >= x0 && m_doors[i].x < x1 && m_doors[i].y >= y0 && m_doors[i].y < y1) m_doors[i] = move(m_doors.back()), m_doors.pop();
    }
    for (u32 i = m_chests.size(); i-- > 0;) {
        if (m_chests[i].x >= x0 && m_chests[i].x < x1 && m_chests[i].y >= y0 && m_chests[i].y < y1) m_chests.removeAtSwap(i);
    }
    for (u32 i = m_levers.size(); i-- > 0;) {
        if (m_levers[i].x >= x0 && m_levers[i].x < x1 && m_levers[i].y >= y0 && m_levers[i].y < y1) m_levers.removeAtSwap(i);
    }
    for (u32 i = m_openings.size(); i-- > 0;) {
        if (m_openings[i].x >= x0 && m_openings[i].x < x1 && m_openings[i].y >= y0 && m_openings[i].y < y1) m_openings.removeAtSwap(i);
    }
    const f32 high = tall();
    const u32 plain = placeCell("wall");
    Parts parts;
    const auto groundAt = [&](i32 x, i32 y) { return groundOn(x, y); };
    const auto wallOf = [&](u32 cell) { const StringView name = placeCellName(cell); return m_kit->wall(name == "wall_torch" ? plain : cell, name == "wall" || name == "wall_torch" || name == "rock" ? m_plan.walls : 0, m_plan.seed); };
    const auto collide = [&](Vec3 low, Vec3 up, u32 layer = 0) {
        Collider box{physics::Shape::makeBox((up - low) * 0.5f), {}, {}, false};
        if (layer) box.filter.layers = layer;
        section.entities.push(world.create(LocalTransform{Transform::fromTranslation((low + up) * 0.5f)}, box));
    };
    // A wall that is told to have a torch, `wall_torch`: one torch on its face, a head high, which looks away from the wall. It hangs
    // on the side of a room of a house if there is one, and else on the first side where the wall is free: a corridor, a street.
    // Its light casts no shadows, as that of all torches: many of them cost little
    const auto torchOn = [&](i32 x, i32 y, f32 half) {
        i32 side = -1;
        for (i32 k = 0; k < 4; ++k) {
            const i32 nx = x + kAround[k][0], ny = y + kAround[k][1];
            const What beside = whatIs(m_plan.at(nx, ny));
            if (beside == What::Wall || beside == What::Door || (beside == What::Nothing && (m_plan.inside || !m_plan.has(nx, ny)))) continue;
            if (houseAt(nx, ny)) {
                side = k;
                break;
            }
            side = side < 0 ? k : side;
        }
        if (side < 0) return;
        const Vec3 way{static_cast<f32>(kAround[side][0]), 0, static_cast<f32>(kAround[side][1])};
        section.entities.push(m_things->place(medieval::Kind::Torch, at(x, y) + way * half + Vec3{0, 1.75f, 0}, atan2(way.x, way.z), Aabb{{-0.2f, -0.4f, -0.05f}, {0.2f, 0.4f, 0.05f}}));
        ++m_torches;
    };
    const u32 torched = placeCell("wall_torch");
    for (i32 y = y0; y < y1; ++y) {
        i32 run = -1; // of solid walls along x: one collider
        for (i32 x = x0; x <= x1; ++x) {
            const u32 cell = x < x1 ? m_plan.at(x, y) : 0;
            const What what = x < x1 ? whatIs(cell) : What::Nothing;
            const bool block = what == What::Wall && (m_plan.inside || solid(placeCellName(cell)));
            if (!block && run >= 0) collide({static_cast<f32>(run) * kCell, 0, static_cast<f32>(y) * kCell}, {static_cast<f32>(x) * kCell, high, static_cast<f32>(y + 1) * kCell}), run = -1;
            if (x == x1 || (what == What::Nothing && m_plan.inside)) continue; // under the sky the land goes on where there is nothing
            const f32 l = static_cast<f32>(x) * kCell, t = static_cast<f32>(y) * kCell, r = l + kCell, b = t + kCell;
            const Vec3 middle = at(x, y);
            if (block) {
                if (run < 0) run = x;
                const render::MaterialId material = wallOf(cell);
                u32 sides = 0, bare = 0; // bare: towards nothing, which is open land under the sky
                for (u32 k = 0; k < 4; ++k) {
                    const u32 beside = m_plan.at(x + kAround[k][0], y + kAround[k][1]);
                    const What other = whatIs(beside);
                    if (other == What::Nothing && !m_plan.inside) bare |= 1u << k;
                    if (other == What::Nothing || (other == What::Wall && (m_plan.inside || solid(placeCellName(beside))))) continue;
                    sides |= 1u << k;
                }
                if (!m_plan.inside && StringView(placeCellName(cell)) == "rock") { // boulders, not a block. Those in the middle of many are not seen
                    parts.flat(m_kit->ground(groundAt(x, y), 0, m_plan.seed), l, t, r, b, 0);
                    if (!sides || m_engine->headless()) continue;
                    const u32 luck = chanceAt(x, y, m_plan.seed + 7);
                    const f32 big = 1.0f + 0.004f * static_cast<f32>(luck % 90), turn = static_cast<f32>(luck % 628) * 0.01f;
                    const auto lay = [&](u32 chance, Vec3 off, f32 size, f32 yaw) {
                        const char* const kind = m_plan.around == Ground::Snow ? "Rocks/SnowRock" : m_plan.around == Ground::Sand ? "Rocks/DesertRock" : "Rocks/Boulder";
                        section.entities.push(m_kit->library.place(kind, chance, Transform{middle + off, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{size}}, {.collides = false}));
                    };
                    lay(luck, {0, -0.05f, 0}, 1.35f * big, turn);
                    lay(luck / 3, {0.95f * sin(turn * 3.0f), -0.05f, 0.95f * cos(turn * 3.0f)}, 0.7f * big, turn + 1.7f);
                    continue;
                }
                if (!m_plan.inside) sides |= 16 | bare;
                if (sides) parts.box(material, {l, 0, t}, {r, high + (m_plan.inside ? 0.0f : kWallAbove), b}, sides);
                if (cell == torched) torchOn(x, y, 0.5f * kCell);
                continue;
            }
            if (m_plan.inside) parts.flat(m_kit->wall(placeCell("rock"), 0, m_plan.seed + 1), l, t, r, b, high, false);
            if (what == What::Wall) {
                // A house: thin walls that join their neighbors, on the ground of both sides
                const render::MaterialId material = wallOf(cell);
                for (u32 q = 0; q < 4; ++q) {
                    const i32 dx = q & 1 ? 1 : -1, dy = q & 2 ? 1 : -1;
                    Ground g = Ground::Count;
                    const i32 tries[3][2] = {{x + dx, y + dy}, {x + dx, y}, {x, y + dy}};
                    for (const i32* const c : tries) {
                        if (g == Ground::Count && !wallish(c[0], c[1])) g = groundAt(c[0], c[1]); // (where there is nothing: the land around)
                    }
                    if (g >= Ground::Water) g = Ground::Grass;
                    parts.flat(m_kit->ground(g, 0, m_plan.seed), dx < 0 ? l : middle.x, dy < 0 ? t : middle.z, dx < 0 ? middle.x : r, dy < 0 ? middle.z : b, 0);
                }
                const auto joins = [&](i32 ax, i32 ay) { const What w = whatIs(m_plan.at(ax, ay)); return w == What::Wall || w == What::Door; };
                const bool n = joins(x, y - 1), e = joins(x + 1, y), s = joins(x, y + 1), w = joins(x - 1, y);
                const auto piece = [&](Vec3 low, Vec3 up) { parts.box(material, low, up, 0x1F), collide(low, up); };
                piece({w ? l : middle.x - kThin, 0, middle.z - kThin}, {e ? r : middle.x + kThin, high, middle.z + kThin});
                if (n) piece({middle.x - kThin, 0, t}, {middle.x + kThin, high, middle.z - kThin});
                if (s) piece({middle.x - kThin, 0, middle.z + kThin}, {middle.x + kThin, high, b});
                if (cell == torched) torchOn(x, y, kThin);
                // A window, where a wall has a room of a house on one side and the open on the other: not between two rooms, and
                // not in a wall that stands alone. All windows of a house are of one make and one color: see findHouses()
                const u32 one = (w && e && !n && !s) ? houseAt(x, y - 1) : (n && s && !w && !e) ? houseAt(x - 1, y) : 0u, other = (w && e && !n && !s) ? houseAt(x, y + 1) : (n && s && !w && !e) ? houseAt(x + 1, y) : 0u;
                if (const StringView name = placeCellName(cell); (one != 0) != (other != 0) && name != "glass_wall" && name != "crystal_wall" && name != "wall_torch" && chanceAt(x, y, m_plan.seed) % 5 < 2) {
                    const Look& look = m_looks[one ? one : other];
                    const u32 kind = models::findKind("Buildings/Window");
                    const f32 out = kThin + 0.005f;
                    for (u32 side = 0; look.window && kind != models::kNoKind && side < 2; ++side) { // the same one on both faces
                        const f32 yaw = (w ? 0.0f : kHalfPi) + (side ? kPi : 0.0f);
                        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
                        section.entities.push(m_kit->library.place(kind, look.luck, Transform{middle + turn.rotate({0, 1.0f, out}), turn, Vec3{1.0f}}, {.version = look.window, .collides = false}));
                    }
                    if (look.window && kind != models::kNoKind) m_openings.push(Opening{x, y, kind, look.window, look.luck, false});
                }
                continue;
            }
            const Ground ground = groundAt(x, y);
            if (ground >= Ground::Water) {
                const f32 deep = ground == Ground::Ice ? -0.03f : ground == Ground::Pit ? -2.5f : -0.22f;
                parts.flat(m_kit->ground(ground, 0, m_plan.seed), l, t, r, b, deep);
                for (u32 k = 0; k < 4; ++k) {
                    const u32 beside = m_plan.at(x + kAround[k][0], y + kAround[k][1]);
                    if (!m_plan.inside && m_plan.around == ground && whatIs(beside) == What::Nothing) continue; // it goes on
                    if (groundOf(beside) == ground && whatIs(beside) == What::Hazard) continue;
                    const Vec3 way{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])}, side{-way.z, 0, way.x}, rim = middle + way * (kCell * 0.5f);
                    parts.quad(m_kit->ground(Ground::Soil, 0, m_plan.seed), rim - side * 1.5f, rim + side * 1.5f, rim + side * 1.5f + Vec3{0, deep, 0}, rim - side * 1.5f + Vec3{0, deep, 0}, -way);
                }
                collide({l + 0.1f, 0, t + 0.1f}, {r - 0.1f, 3.0f, b - 0.1f}, kBarrierLayer);
                if (ground == Ground::Lava && chanceAt(x, y, 3) % 4 == 0) {
                    LightSource light;
                    light.light.color = {1, 0.4f, 0.12f, 1}, light.light.range = 7.0f, light.light.intensity = 260.0f, light.light.castShadows = false;
                    section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + Vec3{0, 0.8f, 0})}, light));
                }
                continue;
            }
            parts.flat(m_kit->ground(ground, ground == Ground::Flags ? m_plan.floors : 0, m_plan.seed), l, t, r, b, 0);
            if (what == What::Door) addDoor(section, x, y);
            else if (what != What::Floor && what != What::Nothing) addThing(section, x, y);
            // Torches along the walls of a dungeon, not too near to each other
            if (m_plan.inside && what == What::Floor && x % 4 == static_cast<i32>(m_plan.seed % 4) && y % 3 == static_cast<i32>(m_plan.seed / 4 % 3)) {
                for (u32 k = 0; k < 4; ++k) {
                    const i32 wx = x + kAround[k][0], wy = y + kAround[k][1];
                    if (!wallish(wx, wy)) continue;
                    const Vec3 way{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])};
                    section.entities.push(m_things->place(medieval::Kind::Torch, middle + way * (kCell * 0.5f) + Vec3{0, 1.75f, 0}, atan2(-way.x, -way.z), Aabb{{-0.2f, -0.4f, -0.05f}, {0.2f, 0.4f, 0.05f}}));
                    ++m_torches;
                    break;
                }
            }
        }
    }
    section.entities.push(parts.show(*m_engine, m_meshes));
}

void Place::addDoor(Section& section, i32 x, i32 y) {
    const StringView name = placeCellName(m_plan.at(x, y));
    const Vec3 middle = at(x, y);
    const auto stands = [&](i32 ax, i32 ay) { return wallish(ax, ay); };
    const bool across = stands(x, y - 1) && stands(x, y + 1) && !(stands(x - 1, y) && stands(x + 1, y)); // people go along x
    const f32 high = tall(), half = kCell * 0.5f, thick = m_plan.inside ? 0.3f : kThin;
    ecs::World& world = m_engine->world();
    const render::MaterialId wall = m_kit->wall(placeCell(name == "gate" || name == "portcullis" ? "masonry" : m_plan.inside ? "masonry" : "timber_wall"));
    Parts frame;
    const auto turned = [&](Vec3 v) { return across ? Vec3{v.z, v.y, v.x} : v; };
    const auto piece = [&](Vec3 low, Vec3 up, bool blocks) {
        const Vec3 a = turned(low), b = turned(up);
        frame.box(wall, middle + a, middle + b);
        if (blocks) section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + (a + b) * 0.5f)}, Collider{physics::Shape::makeBox((b - a) * 0.5f), {}, {}, false}));
    };
    // Two people pass side by side
    piece({-half, 0, -thick}, {-1.0f, high, thick}, true), piece({1.0f, 0, -thick}, {half, high, thick}, true), piece({-1.0f, 2.3f, -thick}, {1.0f, high, thick}, true);
    section.entities.push(frame.show(*m_engine, m_meshes));
    Door door;
    door.x = x, door.y = y, door.across = across, door.bars = name == "gate" || name == "portcullis", door.locked = isLocked(x, y);
    // All doors of a house are of one make, with one kind of frame, and so are all of a place under the earth: see findHouses()
    const Look look = lookAt(x, y);
    const u32 luck = look.luck;
    const char* const kind = name == "portcullis" ? "Buildings/Portcullis" : name == "gate" ? "Buildings/Gate" : name == "iron_door" ? "Buildings/DoorIron" : name == "reinforced_door" ? "Buildings/DoorReinforced" : "Buildings/Door";
    if (const u32 model = models::findKind(kind); model != models::kNoKind) m_openings.push(Opening{x, y, model, models::versionBy(model, luck), luck, true});
    if (!m_engine->headless()) {
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, across ? -kHalfPi : 0.0f);
        const auto put = [&](const char* model, const Transform& at, Entity parent = {}, u32 version = 0) { return m_kit->library.place(model, luck, at, {.version = version, .collides = false, .parent = parent}); };
        section.entities.push(put("Buildings/DoorFrame", Transform{middle, turn, Vec3{1.0f}}, {}, look.frame));
        if (name == "gate" || name == "portcullis") {
            door.rises = name == "portcullis";
            door.gate = put(kind, Transform{middle, turn, Vec3{1.0f}});
            section.entities.push(door.gate);
        } else {
            for (u32 side = 0; side < 2; ++side) { // the second is the first, turned around
                door.leaf[side] = world.create(LocalTransform{Transform::fromTranslation(middle)});
                put(kind, Transform{{}, Quat::fromAxisAngle({0, 1, 0}, side ? kPi : 0.0f), Vec3{1.0f}}, door.leaf[side]);
                section.entities.push(door.leaf[side]);
            }
        }
    }
    const bool locked = door.locked;
    m_doors.push(move(door));
    if (locked) lock(static_cast<u32>(x), static_cast<u32>(y), true);
}

u32 Place::luckOf(i32 x, i32 y) const { return chanceAt(x, y, m_plan.seed); }

bool Place::backed(i32 x, i32 y, f32& yaw) const {
    for (const auto& side : kAround) {
        if (!wallish(x + side[0], y + side[1])) continue;
        yaw = atan2(static_cast<f32>(side[0]), static_cast<f32>(side[1])) + kPi;
        return true;
    }
    return false;
}

// Walls of a house stand thin in the middle of their cells; rock, masonry and all walls under the earth fill theirs
f32 Place::faceOf(i32 x, i32 y, f32 yaw) const {
    const f32 dx = -sin(yaw), dy = -cos(yaw);
    const u32 behind = m_plan.at(x + (dx > 0.5f ? 1 : dx < -0.5f ? -1 : 0), y + (dy > 0.5f ? 1 : dy < -0.5f ? -1 : 0));
    return m_plan.inside || solid(placeCellName(behind)) ? 0.5f * kCell : kCell - kThin;
}

f32 Place::pulled(i32 x, i32 y) const {
    for (const Lever& lever : m_levers) {
        if (lever.x == x && lever.y == y) return lever.at;
    }
    return -1.0f;
}

Entity Place::leverOn(i32 x, i32 y) const {
    for (const Lever& lever : m_levers) {
        if (lever.x == x && lever.y == y) return lever.entity;
    }
    return {};
}

f32 Place::floorAt(Vec3 place, f32 radius) const {
    if (const u32 home = m_homes.at(place); home != models::Houses::kNone) return m_homes.floorAt(home, place);
    const i32 x = static_cast<i32>(floor(place.x / kCell)), y = static_cast<i32>(floor(place.z / kCell));
    if (StringView(placeCellName(m_plan.at(x, y))) != "stairs_up") return 0.0f;
    f32 yaw = 0.0f;
    backed(x, y, yaw);
    const Vec3 on = Quat::fromAxisAngle({0, 1, 0}, -yaw).rotate(place - at(x, y));
    if (abs(on.x) > 1.2f + radius) return 0.0f;
    // The highest step under any part of them
    const f32 step = floor((kStepFront - (on.z - radius)) / kStepDeep);
    return step < 0.0f ? 0.0f : kStepHigh * (min(step, static_cast<f32>(kSteps - 1)) + 1.0f);
}

void Place::addThing(Section& section, i32 x, i32 y) {
    const u32 cell = m_plan.at(x, y);
    const StringView name = placeCellName(cell);
    const Vec3 middle = at(x, y);
    ecs::World& world = m_engine->world();
    const u32 luck = chanceAt(x, y, m_plan.seed);
    // With its back to a wall, if there is one
    f32 yaw = 0.0f;
    const bool backed = this->backed(x, y, yaw);
    const Vec3 back = backed ? Vec3{-sin(yaw), 0, -cos(yaw)} : Vec3{};
    const bool passes = whatIs(cell) == What::Ornament;
    if (name == "rail" || name == "minecart" || name == "bridge" || name == "entrance" || name == "exit" || name == "tunnel") yaw = walkable(m_plan.at(x - 1, y)) && walkable(m_plan.at(x + 1, y)) && !(walkable(m_plan.at(x, y - 1)) && walkable(m_plan.at(x, y + 1))) ? kHalfPi : 0.0f;
    const auto collide = [&](Vec3 half) {
        if (m_planning) return; // (a plan of it: it has no body)
        section.entities.push(world.create(LocalTransform{Transform{middle + Vec3{0, half.y, 0}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}}, Collider{physics::Shape::makeBox(half), {}, {}, false}));
    };
    const auto light = [&](Vec3 at, Vec3 color, f32 nits, f32 range) {
        if (m_planning) return;
        LightSource lamp;
        lamp.light.color = {color.x, color.y, color.z, 1}, lamp.light.range = range, lamp.light.intensity = nits, lamp.light.castShadows = false;
        section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + at)}, lamp));
    };
    const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
    // From the middle to a wall behind it: its face is at the edge of the cell, or for thin ones in the middle of the next
    const f32 behind = m_plan.inside ? kCell * 0.5f : kCell - kThin;

    if (name == "tree" || name == "ornamental_tree" || name == "pine" || name == "palm") {
        const bool small = name == "ornamental_tree", white = groundOf(m_plan.at(x - 1, y)) == Ground::Snow || groundOf(m_plan.at(x + 1, y)) == Ground::Snow || m_plan.around == Ground::Snow;
        // Beside a house there is only room for a slender one
        bool narrow = false;
        for (i32 dy = -2; dy <= 2 && !narrow; ++dy) {
            for (i32 dx = -2; dx <= 2 && !narrow; ++dx) narrow = leansOn(m_plan.at(x + dx, y + dy));
        }
        const u32 kind = white && name != "palm" ? models::findKind("Trees/SnowPine") : narrow && name == "tree" ? models::findKind("Trees/Birch") : m_kit->kindFor(cell, luck);
        const Vec3 at = middle + Vec3{0.4f * sin(static_cast<f32>(luck % 63)), -0.05f, 0.4f * cos(static_cast<f32>(luck % 63))};
        const f32 size = small ? 1.0f : (white || narrow ? 0.62f : 0.86f) + 0.002f * static_cast<f32>(luck / 63 % 100); // one can walk below them
        section.entities.push(m_kit->library.place(kind, luck, Transform{at, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(luck % 628) * 0.01f), Vec3{size}}, {.version = narrow && name == "tree" && !white ? 1u + luck % 3u : 0u, .collides = false}));
        return collide({0.35f, 2.0f, 0.35f});
    }
    if (name == "hedge" || name == "fence") {
        // A line of them is one wall: each reaches to the next one, around corners too
        // All of one line look alike: chance is that of where the line begins
        i32 fx = x, fy = y;
        for (u32 i = 0; i < 96; ++i) {
            if (m_plan.at(fx - 1, fy) == cell) --fx;
            else if (m_plan.at(fx, fy - 1) == cell) --fy;
            else break;
        }
        const u32 first = chanceAt(fx, fy, m_plan.seed);
        const u32 kind = m_kit->kindFor(cell, first);
        if (kind == models::kNoKind) return collide({kCell * 0.5f, 1.0f, 0.3f});
        const u32 version = models::versionBy(kind, first);
        const Aabb box = models::boundsOf(kind, version);
        const f32 length = max(box.max.x - box.min.x, 0.5f), deep = min(0.5f * (box.max.z - box.min.z), 0.6f);
        const auto joins = [&](i32 dx, i32 dy) { const u32 beside = m_plan.at(x + dx, y + dy); return beside == cell || whatIs(beside) == What::Wall || whatIs(beside) == What::Door; };
        const bool west = joins(-1, 0), east = joins(1, 0), north = joins(0, -1), south = joins(0, 1);
        const auto piece = [&](f32 from, f32 to, bool alongZ) {
            const Vec3 off = alongZ ? Vec3{0, 0, 0.5f * (from + to)} : Vec3{0.5f * (from + to), 0, 0};
            section.entities.push(m_kit->library.place(kind, luck, Transform{middle + off, Quat::fromAxisAngle({0, 1, 0}, alongZ ? kHalfPi : 0.0f), Vec3{(to - from) / length, 1, 1}}, {.version = version, .collides = !m_planning}));
        };
        const f32 half = kCell * 0.5f;
        const bool alongX = west || east, alongZ = north || south;
        if (alongX || !alongZ) piece(west || !alongZ ? -half : -deep, east || !alongZ ? half : deep, false);
        if (alongZ) piece(north || !alongX ? -half : -deep, south || !alongX ? half : deep, true);
        return;
    }
    if (name == "rubble") {
        // Where a wall came down: a heap or two, each lying its own way
        const u32 kind = m_kit->kindFor(cell, luck);
        if (kind == models::kNoKind) return;
        const u32 heaps = luck % 5 == 0 ? 0 : 1 + luck / 5 % 2;
        for (u32 i = 0; i < heaps; ++i) {
            const u32 own = models::mixLuck(luck, 17 + i);
            const f32 a = static_cast<f32>(own % 628) * 0.01f, far = (i ? 0.75f : 0.35f) + 0.004f * static_cast<f32>(own / 7 % 100), size = (i ? 0.5f : 0.8f) + 0.004f * static_cast<f32>(own / 11 % 100);
            section.entities.push(m_kit->library.place(kind, own, Transform{middle + Vec3{sin(a) * far, -0.02f, cos(a) * far}, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(own / 3 % 628) * 0.01f), Vec3{size}}, {.collides = false}));
        }
        return;
    }
    if (name == "lever" || name == "pulled_lever") {
        // At a wall it is mounted on it at the height of a hand and looks into the room; in the open it stands on the floor on
        // its foot. Its handle is on one side until somebody pulls it, and on the other from then on: see update()
        const u32 kind = models::findKind(backed ? "Works/WallLever" : "Works/Lever");
        if (kind == models::kNoKind) return;
        constexpr f32 kHand = 1.15f;
        const f32 own = backed ? yaw : kHalfPi * static_cast<f32>(luck % 4);
        const Transform stands{backed ? middle + back * faceOf(x, y, yaw) + Vec3{0, kHand, 0} : middle, Quat::fromAxisAngle({0, 1, 0}, own), Vec3{1.0f}};
        section.entities.push(m_kit->library.place(kind, luck, stands, {.collides = false, .lit = false}));
        if (m_planning) return;
        const f32 over = name == "pulled_lever" ? 1.0f : 0.0f;
        m_levers.push(Lever{x, y, section.entities.back(), over, over, backed, false});
        if (!backed) collide({0.14f, 0.5f, 0.14f}); // people go around its foot
        return;
    }
    if (const i32 kind = brokenAs(cell); kind == static_cast<i32>(medieval::Kind::Winch) && !m_planning) {
        // A winch hangs on the wall behind it at the height of a hand, held by its boards; in the open a post holds it
        constexpr f32 kHand = 1.1f;
        const Aabb held{{-0.21f, -0.33f, -0.03f}, {0.21f, 0.33f, 0.05f}};
        if (!backed) {
            Parts post;
            post.box(m_kit->library.material("WoodDark"), middle + Vec3{-0.09f, 0, -0.18f}, middle + Vec3{0.09f, 1.55f, 0}, 0x1F);
            section.entities.push(post.show(*m_engine, m_meshes));
            section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + Vec3{0, 0.775f, -0.09f})}, Collider{physics::Shape::makeBox({0.09f, 0.775f, 0.09f}), {}, {}, false}));
        }
        section.entities.push(m_things->place(medieval::Kind::Winch, (backed ? middle + back * faceOf(x, y, yaw) : middle) + Vec3{0, kHand, 0}, yaw, held, luck));
        return;
    }
    if (const i32 kind = brokenAs(cell); kind >= 0 && !m_planning) {
        // Things that break: one or a few of them
        const medieval::Kind which = static_cast<medieval::Kind>(kind);
        const Aabb box = m_things->boundsOf(which, luck);
        const Vec3 size = box.max - box.min;
        const bool many = which == medieval::Kind::Crate || which == medieval::Kind::Barrel || which == medieval::Kind::Vase || which == medieval::Kind::Urn || which == medieval::Kind::Box;
        const bool chest = which == medieval::Kind::Chest;
        const Vec3 near = middle + (backed ? back * (behind - size.z * 0.5f - (chest ? 0.24f : 0.08f)) : Vec3{}); // (a lid needs room to go up)
        const u32 count = many ? 1 + luck % 3 : 1;
        for (u32 i = 0; i < count; ++i) {
            const f32 a = static_cast<f32>(i) * 2.2f + static_cast<f32>(luck % 7), out = many && count > 1 ? 0.62f * max(size.x, size.z) + 0.05f : 0.0f;
            section.entities.push(m_things->place(which, many ? middle + Vec3{sin(a) * out, 0, cos(a) * out} : near, many ? a : yaw, Aabb::empty(), luck + i * 31u));
        }
        if (chest) { // it can be opened later: change()
            m_chests.push(Chest{x, y, section.entities.back()});
            if (name == "open_chest") m_things->open(section.entities.back(), 0.0f);
        }
        return;
    }
    if (const render::MeshId mesh = m_kit->drawn(cell); mesh != render::kInvalidMesh) {
        MeshRenderer shown;
        shown.mesh = mesh, shown.materials = m_kit->paints();
        section.entities.push(world.create(LocalTransform{Transform{middle, turn, Vec3{1.0f}}}, move(shown)));
    }
    if (const u32 kind = m_kit->kindFor(cell, luck); kind != models::kNoKind) {
        models::Wish wish;
        wish.version = models::versionBy(kind, luck);
        const Aabb box = models::boundsOf(kind, wish.version);
        const bool slim = name == "lantern_post" || name == "banner" || name == "rally_point"; // arms and cloth are above everybody
        wish.collides = !m_planning && !slim && (!passes || models::hasExtra(kind, wish.version, models::Solid)) && name != "bedroll" && name != "clay_pit";
        wish.lit = !m_planning;
        wish.ceiling = m_plan.inside || houseAt(x, y) ? tall() - 0.02f : 0.0f; // under the earth or a roof no smoke rises: models::Wish
        section.entities.push(m_kit->library.place(kind, luck, Transform{middle + (backed && leansOn(cell) ? back * (behind + box.min.z - 0.03f) : Vec3{}), turn, Vec3{1.0f}}, wish));
        if (slim && !passes) collide({0.2f, 1.2f, 0.2f});
    } else if (!passes) collide({1.1f, 1.0f, 0.3f});
    if (name == "warding") light({0, 1.0f, 0}, {0.55f, 0.85f, 1}, 120.0f, 6.0f);
    if (name == "stairs_up" && !m_planning) { // steps to walk on
        for (u32 i = 0; i < kSteps; ++i) {
            const f32 high = 0.5f * kStepHigh * static_cast<f32>(i + 1);
            section.entities.push(world.create(LocalTransform{Transform{middle + turn.rotate({0, high, kStepFront - kStepDeep * (static_cast<f32>(i) + 0.5f)}), turn, Vec3{1.0f}}}, Collider{physics::Shape::makeBox({1.2f, high, 0.5f * kStepDeep}), {}, {}, false}));
        }
    }
}

bool Place::roofed(Vec3 place) const {
    i32 x, y;
    cellAt(place, x, y);
    const u32 below = static_cast<u32>(y) * m_plan.width + static_cast<u32>(x);
    for (const Roof& roof : m_roofs) {
        for (const u32 c : roof.cells) {
            if (c == below) return true;
        }
    }
    return false;
}

f32 Place::roofEdge(Vec3 place) const {
    i32 x, y;
    cellAt(place, x, y);
    const u32 below = static_cast<u32>(y) * m_plan.width + static_cast<u32>(x);
    for (const Roof& roof : m_roofs) {
        for (const u32 c : roof.cells) {
            if (c == below) return roof.edge;
        }
    }
    return 0.0f;
}

// The cells of the room at x, y: all that is reached from there without passing a wall or a door. False: it is no room of a house
// but a street, a yard or a field: it reaches the edge of the plan or of the place, has more bare ground than floor, or is too large
bool Place::room(i32 x, i32 y, Array<u8>& seen, Array<u32>& cells) const {
    const i32 w = static_cast<i32>(m_plan.width);
    const auto index = [&](i32 ax, i32 ay) { return static_cast<u32>(ay * w + ax); };
    const auto shut = [&](i32 ax, i32 ay) { const What what = whatIs(m_plan.at(ax, ay)); return what == What::Wall || what == What::Door; };
    u32 floors = 0, others = 0;
    bool edge = false;
    cells.clear();
    cells.push(index(x, y)), seen[index(x, y)] = 1;
    for (u32 i = 0; i < cells.size(); ++i) {
        const i32 cx = static_cast<i32>(cells[i]) % w, cy = static_cast<i32>(cells[i]) / w;
        const Ground g = groundOf(m_plan.at(cx, cy));
        const bool laid = g == Ground::Flags || g == Ground::Planks || g == Ground::Mosaic || g == Ground::Cobbles || g == Ground::Paving;
        floors += laid, others += g != Ground::Count && !laid;
        for (const auto& d : kAround) {
            const i32 nx = cx + d[0], ny = cy + d[1];
            if (!m_plan.has(nx, ny) || whatIs(m_plan.at(nx, ny)) == What::Nothing) {
                edge = true;
                continue;
            }
            if (seen[index(nx, ny)] || shut(nx, ny)) continue;
            seen[index(nx, ny)] = 1, cells.push(index(nx, ny));
        }
    }
    return !edge && floors > others && cells.size() <= 700;
}

// Which rooms are one house, and what its windows and doors are. Rooms that share a wall or a door are one house: from the
// street it is one wall. Chance chooses for each house, from where its first room lies: the same plan gives the same houses
void Place::findHouses() {
    m_house.clear(), m_looks.clear();
    if (m_plan.inside) return;
    const i32 w = static_cast<i32>(m_plan.width), h = static_cast<i32>(m_plan.height);
    m_house.resize(m_plan.width * m_plan.height);
    Array<u8> seen;
    seen.resize(m_house.size());
    for (u32 i = 0; i < m_house.size(); ++i) m_house[i] = 0, seen[i] = 0;
    const auto shut = [&](i32 x, i32 y) { const What what = whatIs(m_plan.at(x, y)); return what == What::Wall || what == What::Door; };
    Array<u32> first, cells, head; // first: where each room begins. Rooms count from 1
    head.push(0u);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (seen[static_cast<u32>(y * w + x)] || shut(x, y) || whatIs(m_plan.at(x, y)) == What::Nothing || !room(x, y, seen, cells)) continue;
            first.push(cells[0]), head.push(first.size());
            for (const u32 c : cells) m_house[c] = first.size();
        }
    }
    // A house is called by its first room
    const auto top = [&](u32 r) {
        while (head[r] != r) r = head[r];
        return r;
    };
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (!shut(x, y)) continue;
            u32 one = 0;
            for (i32 i = 0; i < 9; ++i) {
                u32 r = houseAt(x + i % 3 - 1, y + i / 3 - 1);
                if (!r) continue;
                r = top(r);
                if (one && r != one) head[max(r, one)] = min(r, one);
                one = one ? min(r, one) : r;
            }
        }
    }
    for (u32& r : m_house) r = top(r);
    // What its walls are mostly made of, and whether it is shut with iron: a cell, a vault, a jail
    enum Made : u32 { Stone, Timber, Iron, Glass, Mades };
    struct Walls {
        u32 of[Mades] = {};
        bool barred = false;
    };
    Array<Walls> walls;
    walls.resize(head.size());
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            const u32 house = houseAt(x, y);
            for (u32 k = 0; house && k < 4; ++k) {
                const u32 beside = m_plan.at(x + kAround[k][0], y + kAround[k][1]);
                const StringView name = placeCellName(beside);
                if (whatIs(beside) == What::Wall) ++walls[house].of[name == "timber_wall" ? Timber : name == "iron_wall" ? Iron : name == "glass_wall" || name == "crystal_wall" ? Glass : Stone];
                if (name == "iron_door" || name == "portcullis") walls[house].barred = true;
            }
        }
    }
    const u32 window = models::findKind("Buildings/Window"), versions = window == models::kNoKind ? 0u : models::versionsOf(window);
    m_looks.resize(head.size());
    for (u32 r = 1; r < head.size(); ++r) {
        if (head[r] != r) continue;
        const Walls& made = walls[r];
        u32 most = Stone;
        for (u32 k = 0; k < Mades; ++k) most = made.of[k] > made.of[most] ? k : most;
        Look& look = m_looks[r];
        look.luck = models::mixLuck(m_plan.seed, first[r - 1] + 0x51EDu);
        const u32 pick = models::mixLuck(look.luck, 3);
        // The windows of the library: 1 of timber, 2 leaded in stone, 3 with a round head in pale stone, 4 small and barred,
        // 5 painted, with shutters and flowers. Its door frames: 1 of dressed stone, 2 of timber, 3 of pale stone with a ledge
        constexpr u32 kInStone[] = {1, 2, 3}, kInTimber[] = {1, 5};
        look.window = most == Glass ? 0u : made.barred || most == Iron ? 4u : most == Timber ? kInTimber[pick % 2] : kInStone[pick % 3];
        look.window = min(look.window, versions);
        look.frame = most == Timber ? 2u : pick / 6 % 2 ? 3u : 1u;
    }
}

// Of the house whose room lies beside this wall or door. A door in a wall that stands alone has its own; under the earth all
// of a place are of one make
Place::Look Place::lookAt(i32 x, i32 y) const {
    Look look;
    look.luck = m_plan.inside ? models::mixLuck(m_plan.seed, 0xD00Eu) : chanceAt(x, y, m_plan.seed);
    for (const auto& d : kAround) {
        if (const u32 house = houseAt(x + d[0], y + d[1])) return m_looks[house];
    }
    return look;
}

// Every house gets a roof that sits on its walls and rises evenly from its eaves, whatever its shape, and a ceiling below it.
// It is one roof over all rooms of the house (findHouses()), of one covering. The roof has the thickness of what it is covered
// with, and its edge is closed all around
void Place::buildRoofs() {
    const i32 w = static_cast<i32>(m_plan.width), h = static_cast<i32>(m_plan.height);
    Array<u8> under; // the cells of the rooms that are roofed now
    under.resize(m_plan.width * m_plan.height);
    for (u8& u : under) u = 0;
    for (u32 house = 1; house < m_looks.size(); ++house) {
        {
            Array<u32> cells;
            for (u32 c = 0; c < m_house.size(); ++c) {
                if (m_house[c] == house) cells.push(c);
            }
            if (cells.empty()) continue;
            // Walls of stone fill their cells and stand higher; thin ones stand in the middle of theirs
            u32 thick = 0, thin = 0;
            for (const u32 c : cells) {
                for (const auto& d : kAround) {
                    const u32 beside = m_plan.at(static_cast<i32>(c) % w + d[0], static_cast<i32>(c) / w + d[1]);
                    if (whatIs(beside) == What::Wall) ++(solid(placeCellName(beside)) ? thick : thin);
                }
            }
            const bool blocks = thick > thin;
            // With the walls around it
            i32 lx = w, ly = h, hx = 0, hy = 0;
            for (const u32 c : cells) lx = min(lx, static_cast<i32>(c) % w), hx = max(hx, static_cast<i32>(c) % w), ly = min(ly, static_cast<i32>(c) / w), hy = max(hy, static_cast<i32>(c) / w);
            --lx, --ly, ++hx, ++hy;
            const i32 cw = hx - lx + 1, ch = hy - ly + 1;
            Array<u8> covered;
            covered.resize(static_cast<u32>(cw * ch));
            for (u8& c : covered) c = 0;
            for (const u32 c : cells) {
                for (i32 dy = -1; dy <= 1; ++dy) {
                    for (i32 dx = -1; dx <= 1; ++dx) covered[static_cast<u32>((static_cast<i32>(c) / w + dy - ly) * cw + static_cast<i32>(c) % w + dx - lx)] = 1;
                }
            }
            // The roof is made twice as fine as the cells: over a room of one cell it comes to a point, and over one of three
            // to a ridge, not to a flat top. Over more than eight cells it is flat in the middle
            constexpr i32 kFine = 2, kRise = 4 * kFine;
            constexpr f32 kStep = kCell / static_cast<f32>(kFine);
            const i32 fw = cw * kFine, fh = ch * kFine;
            const auto is = [&](i32 a, i32 b) { return a >= 0 && b >= 0 && a < fw && b < fh && covered[static_cast<u32>(b / kFine * cw + a / kFine)]; };
            const auto corner = [&](i32 a, i32 b) { return static_cast<u32>(b * (fw + 1) + a); };
            Array<f32> heights; // how far each corner is from the edge, in cells
            heights.resize(static_cast<u32>((fw + 1) * (fh + 1)));
            Array<Vec2> outs; // for corners on the edge: the way out, towards whatever is open beside them
            outs.resize(heights.size());
            for (i32 b = 0; b <= fh; ++b) {
                for (i32 a = 0; a <= fw; ++a) {
                    i32 far = kRise;
                    for (i32 dy = -kRise; dy < kRise; ++dy) {
                        for (i32 dx = -kRise; dx < kRise; ++dx) {
                            if (!is(a + dx, b + dy)) far = min(far, max(dx < 0 ? -dx - 1 : dx, dy < 0 ? -dy - 1 : dy));
                        }
                    }
                    heights[corner(a, b)] = static_cast<f32>(far) / static_cast<f32>(kFine);
                    Vec2 out{};
                    for (i32 k = 0; k < 4; ++k) {
                        if (!is(a - 1 + k % 2, b - 1 + k / 2)) out += Vec2{k % 2 ? 1.0f : -1.0f, k / 2 ? 1.0f : -1.0f};
                    }
                    outs[corner(a, b)] = far == 0 ? Vec2{clamp(out.x, -1.0f, 1.0f), clamp(out.y, -1.0f, 1.0f)} : Vec2{};
                }
            }
            Parts roof;
            const PlaceKit::Roofing look = m_kit->roofing(models::mixLuck(m_plan.seed, cells[0]));
            const render::MaterialId wood = m_kit->ground(Ground::Planks, 0, m_plan.seed), board = m_kit->library.material("WoodDark");
            // The eaves reach out over the walls. From there the roof rises evenly, and its boards lie on the outer edge of the walls
            constexpr f32 kBoard = 0.04f, kLip = 0.06f, kHang = 0.1f; // the board along the eaves; how far the covering reaches over it; how far it hangs below the roof
            const f32 over = blocks ? kEaves : kEaves - 0.5f * kCell + kThin; // from the edge of the cells out to the eaves
            const f32 eaves = tall() + (blocks ? kWallAbove : 0.0f) - look.pitch * kEaves;
            const auto below = [&](i32 a, i32 b) { // the boards under the covering
                const u32 i = corner(a, b);
                return Vec3{static_cast<f32>(lx) * kCell + static_cast<f32>(a) * kStep + outs[i].x * over, eaves + (heights[i] == 0.0f ? 0.0f : look.pitch * (heights[i] * kCell + over)), static_cast<f32>(ly) * kCell + static_cast<f32>(b) * kStep + outs[i].y * over};
            };
            const auto above = [&](i32 a, i32 b) { // the covering: as far over them everywhere, and at the eaves it goes on over the board
                const u32 i = corner(a, b);
                const f32 reach = heights[i] == 0.0f ? kBoard + kLip : 0.0f;
                return below(a, b) + Vec3{outs[i].x * reach, look.thick - look.pitch * reach, outs[i].y * reach};
            };
            for (i32 b = 0; b < fh; ++b) {
                for (i32 a = 0; a < fw; ++a) {
                    if (!is(a, b)) continue;
                    // A corner that alone is higher or lower than the other three is the end of a hip or of a valley
                    const f32 hp = heights[corner(a, b)], hq = heights[corner(a + 1, b)], hr = heights[corner(a + 1, b + 1)], hs = heights[corner(a, b + 1)];
                    const bool alongPR = (hq == hs && (hp == hq) != (hr == hq)), alongQS = (hp == hr && (hq == hp) != (hs == hp));
                    for (u32 side = 0; side < 2; ++side) { // the covering, and the boards seen from below the eaves
                        const Vec3 p = side ? below(a, b) : above(a, b), q = side ? below(a + 1, b) : above(a + 1, b), r = side ? below(a + 1, b + 1) : above(a + 1, b + 1), s = side ? below(a, b + 1) : above(a, b + 1);
                        const auto face = [&](Vec3 i, Vec3 j, Vec3 k) {
                            const Vec3 n = cross(j - i, k - i);
                            if (length(n) < 1e-4f) return;
                            if (side) roof.quad(wood, i, k, j, j, -normalize(n));
                            else roof.quad(look.cover, i, j, k, k, normalize(n), true);
                        };
                        // Folded along the line that keeps the ridges sharp
                        if (alongPR || (!alongQS && abs(p.y - r.y) <= abs(q.y - s.y))) face(p, s, r), face(p, r, q);
                        else face(p, s, q), face(q, s, r);
                    }
                    // Its edge, where the roof ends: the cut side of the covering and what is seen of it from below, and under it
                    // the board along the eaves with its face, its lower edge and its back. Nothing is open, from wherever one looks
                    for (u32 k = 0; k < 4; ++k) {
                        if (is(a + kAround[k][0], b + kAround[k][1])) continue;
                        const i32 ax = a + (k == 1 ? 1 : 0), ay = b + (k == 2 ? 1 : 0), bx = a + (k == 3 ? 0 : 1), by = b + (k == 0 ? 0 : 1);
                        const Vec3 out{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])};
                        const Vec3 ua = below(ax, ay), ub = below(bx, by), ca = above(ax, ay), cb = above(bx, by);
                        const Vec3 fa = ua + Vec3{outs[corner(ax, ay)].x, 0, outs[corner(ax, ay)].y} * kBoard, fb = ub + Vec3{outs[corner(bx, by)].x, 0, outs[corner(bx, by)].y} * kBoard;
                        const f32 lip = ca.y - look.edgeHigh, low = eaves - kHang;
                        const auto level = [](Vec3 v, f32 height) { return Vec3{v.x, height, v.z}; };
                        roof.quad(look.edge, ca, cb, level(cb, lip), level(ca, lip), out);
                        roof.quad(look.edge, level(ca, lip), level(cb, lip), level(fb, lip), level(fa, lip), {0, -1, 0});
                        roof.quad(board, level(fa, low), level(fb, low), level(fb, lip), level(fa, lip), out);
                        roof.quad(board, level(ua, low), level(ub, low), level(fb, low), level(fa, low), {0, -1, 0});
                        roof.quad(board, level(ua, low), level(ub, low), ub, ua, -out);
                    }
                }
            }
            // Over a hearth a chimney stands on the roof, where the hearth's own goes up behind its fire. The smoke comes out
            // of it, and none rises in the room (models::Wish::ceiling)
            for (const u32 c : cells) {
                const i32 cx = static_cast<i32>(c) % w, cy = static_cast<i32>(c) / w;
                if (StringView(placeCellName(m_plan.at(cx, cy))) != "hearth") continue;
                f32 yaw = 0.0f;
                const Vec3 stack = at(cx, cy) + (backed(cx, cy, yaw) ? Vec3{-sin(yaw), 0, -cos(yaw)} * (kCell - kThin - 0.4f) : Vec3{});
                const f32 fx = clamp(stack.x / kStep - static_cast<f32>(lx * kFine), 0.0f, static_cast<f32>(fw) - 0.001f), fz = clamp(stack.z / kStep - static_cast<f32>(ly * kFine), 0.0f, static_cast<f32>(fh) - 0.001f);
                const i32 a = static_cast<i32>(fx), b = static_cast<i32>(fz);
                const f32 high = lerp(lerp(above(a, b).y, above(a + 1, b).y, fx - static_cast<f32>(a)), lerp(above(a, b + 1).y, above(a + 1, b + 1).y, fx - static_cast<f32>(a)), fz - static_cast<f32>(b));
                m_others.push(m_kit->library.place("Buildings/Chimney", chanceAt(cx, cy, m_plan.seed + 11), Transform{{stack.x, high - 0.55f, stack.z}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}, {.collides = false}));
            }
            const f32 edge = look.thick - look.pitch * (kBoard + kLip) + kHang; // from the lower edge of the board to the top of the covering
            // A ceiling of boards on beams, so that nobody inside looks at the sky. It reaches to the walls: thin ones stand in the
            // middle of their cells. And it is solid: nobody jumps through it, and a camera that follows somebody in the room
            // stays below its beams and comes nearer to them instead (Engine::cameraBlocked)
            const f32 ceiling = tall() + (blocks ? 0.25f : -0.02f), reach = blocks ? 0.0f : 0.5f * kCell - kThin;
            for (const u32 c : cells) under[c] = 1;
            const auto roomAt = [&](u32 c, i32 dx, i32 dy) { return under[static_cast<u32>(static_cast<i32>(c) + dy * w + dx)] != 0; }; // (a room with a roof never lies at the edge of the plan)
            const auto rowsOf = [&](u32 c) { return (roomAt(c, 0, -1) ? 1u : 0u) | (roomAt(c, 0, 1) ? 2u : 0u); };
            for (const u32 c : cells) {
                const f32 north = static_cast<f32>(c / m_plan.width) * kCell, middle = north + 0.5f * kCell;
                const f32 l = static_cast<f32>(c % m_plan.width) * kCell - (roomAt(c, -1, 0) ? 0.0f : reach), r = static_cast<f32>(c % m_plan.width + 1) * kCell + (roomAt(c, 1, 0) ? 0.0f : reach);
                const f32 t = north - (roomAt(c, 0, -1) ? 0.0f : reach), b = north + kCell + (roomAt(c, 0, 1) ? 0.0f : reach);
                roof.flat(wood, l, t, r, b, ceiling, false);
                roof.box(wood, {l, ceiling - 0.2f, middle - 0.09f}, {r, ceiling, middle + 0.09f}, 1 | 4 | 32);
                if (roomAt(c, -1, 0) && rowsOf(c - 1) == rowsOf(c)) continue; // one body for a run of them along x
                u32 last = c;
                while (roomAt(last, 1, 0) && rowsOf(last + 1) == rowsOf(c)) ++last;
                const f32 end = static_cast<f32>(last % m_plan.width + 1) * kCell + (roomAt(last, 1, 0) ? 0.0f : reach);
                m_others.push(m_engine->world().create(LocalTransform{Transform::fromTranslation({0.5f * (l + end), ceiling, 0.5f * (t + b)})}, Collider{physics::Shape::makeBox({0.5f * (end - l), 0.2f, 0.5f * (b - t)}), {}, {}, false}));
            }
            for (const u32 c : cells) under[c] = 0;
            Roof made;
            made.edge = edge;
            made.entity = roof.show(*m_engine, m_meshes);
            made.cells = move(cells);
            m_roofs.push(move(made));
        }
    }
}

void Place::update(f32 dt, Span<const Vec3> walkers, Vec3 seen) {
    m_time += dt;
    m_kit->library.update(seen), m_things->update(), m_homes.update(dt, walkers);
    ecs::World& world = m_engine->world();
    for (u32 i = 0; i < m_sections.size(); ++i) {
        if (m_sections[i].stale) buildSection(i % m_across, i / m_across);
    }
    // What is only planned hovers a little, so that nobody takes it for the thing itself
    for (const Plan& plan : m_plans) {
        const f32 lift = 0.07f + 0.05f * sin(m_time * 2.4f + static_cast<f32>(plan.mark.x + plan.mark.y));
        for (u32 i = 0; i < plan.entities.size(); ++i) {
            if (LocalTransform* const stands = world.alive(plan.entities[i]) ? world.getMut<LocalTransform>(plan.entities[i]) : nullptr) stands->value.translation.y = plan.heights[i] + lift;
        }
    }
    // What was taken away: a tree leans over and comes down, and everything goes into the ground at the end
    for (u32 i = m_leaving.size(); i-- > 0;) {
        Leaving& gone = m_leaving[i];
        gone.age += dt;
        const bool falls = lengthSquared(gone.over) > 0.0f;
        const f32 fall = falls ? 0.9f : 0.0f, sink = 0.55f, t = gone.age - fall;
        LocalTransform* const stands = world.alive(gone.entity) ? world.getMut<LocalTransform>(gone.entity) : nullptr;
        if (!stands || t >= sink) {
            drop(gone.entity), m_leaving.removeAtSwap(i);
            continue;
        }
        Transform now = gone.from;
        if (falls) { // around its foot, slowly at first
            const f32 part = saturate(gone.age / fall), angle = 1.45f * part * part;
            now.rotation = Quat::fromAxisAngle(cross(Vec3{0, 1, 0}, gone.over), angle) * gone.from.rotation;
        }
        if (t > 0.0f) now.translation.y -= (falls ? 0.8f : 2.2f) * t / sink, now.scale = gone.from.scale * (1.0f - 0.6f * t / sink);
        stands->value = now;
    }
    for (Door& door : m_doors) {
        const Vec3 middle = at(door.x, door.y);
        f32 wanted = 0.0f;
        for (const Vec3& walker : walkers) {
            const Vec3 off = walker - middle;
            if (door.locked || abs(off.x) > 2.3f || abs(off.z) > 2.3f) continue;
            wanted = 1.0f;
            if (door.open < 0.05f) door.side = (door.across ? off.x : off.z) > 0.0f ? -1.0f : 1.0f; // away from whoever comes
        }
        const f32 was = door.open;
        door.open += (wanted - door.open) * (1.0f - exp(-(wanted > 0.0f ? 9.0f : 3.0f) * dt));
        if (abs(door.open - was) < 1e-5f && m_time > 1.0f) continue;
        if (!door.gate.isNull() && world.alive(door.gate)) {
            if (door.rises) world.getMut<LocalTransform>(door.gate)->value.translation = middle + Vec3{0, 2.4f * door.open, 0};
            for (u32 side = 0; !door.rises && side < 2; ++side) {
                const Entity leaf = findByName(world, door.gate, side ? "leaf2" : "leaf1");
                const f32 m = side ? 1.0f : -1.0f;
                if (!leaf.isNull()) world.getMut<LocalTransform>(leaf)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, (door.across ? -1.0f : 1.0f) * m * door.side * 1.5f * door.open);
            }
        }
        for (u32 side = 0; side < 2; ++side) {
            if (door.leaf[side].isNull()) continue;
            const f32 m = side ? 1.0f : -1.0f;
            const Vec3 hinge = door.across ? Vec3{0, 0, m} : Vec3{m, 0, 0};
            const f32 rest = door.across ? -kHalfPi : 0.0f;
            world.getMut<LocalTransform>(door.leaf[side])->value = Transform{middle + hinge, Quat::fromAxisAngle({0, 1, 0}, rest + (door.across ? -1.0f : 1.0f) * m * door.side * 1.5f * door.open), Vec3{1.0f}};
        }
    }
    // The handle of a lever goes over in a third of a second, and stays. Its model may arrive later: it is set then
    for (Lever& lever : m_levers) {
        if (lever.set) continue;
        const f32 step = dt / 0.35f;
        lever.at = lever.at < lever.to ? min(lever.at + step, lever.to) : max(lever.at - step, lever.to);
        const Entity handle = world.alive(lever.entity) ? findByName(world, lever.entity, "handle") : Entity{};
        if (handle.isNull()) continue;
        // On a wall it points up until it is pulled down; on the floor it leans back until it is pulled to the front
        world.getMut<LocalTransform>(handle)->value.rotation = Quat::fromAxisAngle({1, 0, 0}, (lever.onWall ? 0.75f : 0.55f) * (2.0f * smoothstep(0.0f, 1.0f, lever.at) - 1.0f));
        lever.set = lever.at == lever.to;
    }
    i32 sx, sy;
    cellAt(seen, sx, sy);
    const u32 below = static_cast<u32>(sy) * m_plan.width + static_cast<u32>(sx);
    for (Roof& roof : m_roofs) {
        bool in = false;
        for (const u32 c : roof.cells) in |= c == below;
        if (whatIs(m_plan.at(sx, sy)) == What::Door) {
            for (const u32 c : roof.cells) in |= c == below - 1 || c == below + 1 || c == below - m_plan.width || c == below + m_plan.width;
        }
        roof.shown = in ? 0.0f : 1.0f;
    }
    for (u32 i = m_routes.size(); i-- > 0;) {
        if ((m_routes[i].age += dt) > 3.0f) m_routes[i] = move(m_routes.back()), m_routes.pop();
    }
}

// --- Ways ---------------------------------------------------------------------------------------------------------------------------

void Place::cellAt(Vec3 place, i32& x, i32& y) const {
    x = clamp(static_cast<i32>(floor(place.x / kCell)), 0, static_cast<i32>(m_plan.width) - 1), y = clamp(static_cast<i32>(floor(place.z / kCell)), 0, static_cast<i32>(m_plan.height) - 1);
    if (open(x, y)) return;
    // Beside a thin wall or a table: the nearest one that is free
    f32 best = 1e9f;
    const i32 cx = x, cy = y;
    for (i32 dy = -2; dy <= 2; ++dy) {
        for (i32 dx = -2; dx <= 2; ++dx) {
            if (!open(cx + dx, cy + dy)) continue;
            const Vec3 m = at(cx + dx, cy + dy);
            const f32 ax = max(abs(place.x - m.x) - kCell * 0.5f, 0.0f), az = max(abs(place.z - m.z) - kCell * 0.5f, 0.0f), off = ax * ax + az * az;
            if (off < best) best = off, x = cx + dx, y = cy + dy;
        }
    }
}

// Whether a body of that radius can go straight there
bool Place::clearLine(Vec3 from, Vec3 to, f32 radius) const {
    const Vec3 way = to - from;
    const f32 far = length(Vec3{way.x, 0, way.z});
    if (far < 0.05f) return true;
    const Vec3 step = Vec3{way.x, 0, way.z} * (0.5f / far), side = Vec3{-way.z, 0, way.x} * (radius / far);
    const u32 count = static_cast<u32>(far / 0.5f) + 1;
    for (u32 i = 0; i <= count; ++i) {
        const Vec3 p = from + step * min(static_cast<f32>(i), far / 0.5f);
        for (u32 k = 0; k < 2; ++k) {
            const Vec3 q = p + side * (k ? 1.0f : -1.0f);
            const i32 x = static_cast<i32>(floor(q.x / kCell)), y = static_cast<i32>(floor(q.z / kCell));
            if (open(x, y)) {
                if (whatIs(m_plan.at(x, y)) != What::Door) continue;
                // Through the opening, not through its frame
                const Vec3 m = at(x, y);
                const Door* const door = const_cast<Place*>(this)->doorAt(x, y);
                const f32 off = door && door->across ? abs(q.z - m.z) : abs(q.x - m.x), deep = door && door->across ? abs(q.x - m.x) : abs(q.z - m.z);
                if (off < 0.95f || deep > 0.3f + radius) continue;
                return false;
            }
            return false;
        }
    }
    return true;
}

void Place::find(Route& route, i32 fx, i32 fy, i32 tx, i32 ty, Vec3 to) {
    // A*: along the grid, and slantwise where both sides are free
    struct Node {
        u32 cell;
        f32 cost;
    };
    const u32 w = m_plan.width, all = w * m_plan.height;
    Array<f32> best;
    Array<u32> from;
    best.resize(all), from.resize(all);
    for (f32& b : best) b = 1e9f;
    Array<Node> heap;
    const auto push = [&](Node n) {
        heap.push(n);
        for (u32 i = heap.size() - 1; i > 0 && heap[(i - 1) / 2].cost > heap[i].cost; i = (i - 1) / 2) swap(heap[i], heap[(i - 1) / 2]);
    };
    const auto pop = [&] {
        const Node top = heap[0];
        heap[0] = heap.back(), heap.pop();
        for (u32 i = 0;;) {
            u32 k = i * 2 + 1;
            if (k >= heap.size()) break;
            if (k + 1 < heap.size() && heap[k + 1].cost < heap[k].cost) ++k;
            if (heap[i].cost <= heap[k].cost) break;
            swap(heap[i], heap[k]), i = k;
        }
        return top;
    };
    const auto guess = [&](i32 x, i32 y) { const f32 dx = static_cast<f32>(abs(x - tx)), dy = static_cast<f32>(abs(y - ty)); return max(dx, dy) + 0.41f * min(dx, dy); };
    const u32 start = static_cast<u32>(fy) * w + static_cast<u32>(fx), goal = static_cast<u32>(ty) * w + static_cast<u32>(tx);
    best[start] = 0.0f, from[start] = start;
    push({start, guess(fx, fy)});
    route.points.clear();
    while (!heap.empty()) {
        const Node node = pop();
        if (node.cell == goal) break;
        const i32 x = static_cast<i32>(node.cell % w), y = static_cast<i32>(node.cell / w);
        if (node.cost > best[node.cell] + guess(x, y) + 1e-3f) continue;
        for (i32 dy = -1; dy <= 1; ++dy) {
            for (i32 dx = -1; dx <= 1; ++dx) {
                if ((dx == 0 && dy == 0) || !open(x + dx, y + dy)) continue;
                if (dx != 0 && dy != 0 && (!open(x + dx, y) || !open(x, y + dy) || whatIs(m_plan.at(x + dx, y + dy)) == What::Door || whatIs(m_plan.at(x, y)) == What::Door)) continue;
                const u32 next = static_cast<u32>(y + dy) * w + static_cast<u32>(x + dx);
                const f32 cost = best[node.cell] + (dx != 0 && dy != 0 ? 1.41f : 1.0f);
                if (cost >= best[next]) continue;
                best[next] = cost, from[next] = node.cell;
                push({next, cost + guess(x + dx, y + dy)});
            }
        }
    }
    if (best[goal] > 1e8f) return;
    Array<Vec3> back;
    back.push(to);
    for (u32 c = goal; c != start; c = from[c]) back.push(at(static_cast<i32>(c % w), static_cast<i32>(c / w)));
    for (u32 i = back.size(); i-- > 0;) route.points.push(back[i]);
}

Vec3 Place::way(u32 who, Vec3 from, Vec3 to, f32 radius) {
    const u32 here = m_homes.at(from), there = m_homes.at(to);
    Vec3 next = to;
    if (here != models::Houses::kNone) { // through its rooms, or out of the door
        if (m_homes.way(here, from, here == there ? to : m_homes.gate(here), next)) return next;
        return here == there ? to : m_homes.gate(here);
    }
    if (there == models::Houses::kNone) return wayByCells(who, from, to, radius);
    const Vec3 gate = m_homes.gate(there);
    if (length(Vec3{gate.x - from.x, 0, gate.z - from.z}) < 0.8f && m_homes.way(there, from, to, next)) return next;
    return wayByCells(who, from, gate, radius);
}

Vec3 Place::wayByCells(u32 who, Vec3 from, Vec3 to, f32 radius) {
    if (clearLine(from, to, radius)) return to;
    i32 fx, fy, tx, ty;
    cellAt(from, fx, fy), cellAt(to, tx, ty);
    Route* route = nullptr;
    for (Route& r : m_routes) {
        if (r.who == who) route = &r;
    }
    if (!route) m_routes.emplace(), route = &m_routes.back(), route->who = who, route->toX = -1;
    if (route->toX != tx || route->toY != ty || route->age > 1.2f || (route->fromX != fx && route->fromY != fy && route->points.empty())) {
        if (route->toX != tx || route->toY != ty || route->age > 1.2f) find(*route, fx, fy, tx, ty, to);
        route->toX = tx, route->toY = ty, route->fromX = fx, route->fromY = fy, route->age = 0.0f;
    }
    // The farthest place on it that can be reached without a turn
    for (u32 i = route->points.size(); i-- > 0;) {
        if (clearLine(from, route->points[i], radius)) return route->points[i];
    }
    // In a corner: to the middle of the own cell
    const Vec3 home = at(fx, fy);
    return distance(Vec3{home.x, 0, home.z}, Vec3{from.x, 0, from.z}) > 0.4f ? home : route->points.empty() ? from : route->points[0];
}

bool Place::sees(Vec3 from, Vec3 to) const {
    const Vec3 way = to - from;
    if (m_homes.crosses(from, to)) { // their walls are where the model has them, not on cells
        physics::QueryFilter walls;
        walls.layers = ~kBarrierLayer, walls.kinematics = walls.dynamics = false;
        physics::RayHit hit;
        if (const f32 whole = length(way); whole > 1e-3f && m_engine->physics().raycast(from, way / whole, whole, hit, walls)) return false;
    }
    const f32 far = length(Vec3{way.x, 0, way.z});
    const u32 count = static_cast<u32>(far / 0.4f) + 1;
    for (u32 i = 0; i <= count; ++i) {
        const Vec3 p = from + way * (static_cast<f32>(i) / static_cast<f32>(count));
        const i32 x = static_cast<i32>(floor(p.x / kCell)), y = static_cast<i32>(floor(p.z / kCell));
        const u32 cell = m_plan.at(x, y);
        const What what = whatIs(cell);
        if (what == What::Nothing) return false;
        if (what == What::Wall) {
            if (m_plan.inside || solid(placeCellName(cell))) return false;
            const Vec3 m = at(x, y);
            if (abs(p.x - m.x) < 0.45f || abs(p.z - m.z) < 0.45f) return false;
        }
        if (what == What::Door) {
            const Door* const door = const_cast<Place*>(this)->doorAt(x, y);
            const Vec3 m = at(x, y);
            if (!door) continue;
            const f32 deep = door->across ? abs(p.x - m.x) : abs(p.z - m.z), off = door->across ? abs(p.z - m.z) : abs(p.x - m.x);
            if (deep < 0.4f && (off > 1.0f || (door->open < 0.3f && !door->bars))) return false;
        }
    }
    return true;
}

} // namespace nt::packs::places
