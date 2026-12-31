#include <Nothonics/Packs/Places/Place.h>
#include <Nothonics/Packs/Places/Pond.h>

#include <Nothonics/Math/Scalar.h>

#include "Seams.h"
#include "Walls.h"

namespace nt::packs::places {

using namespace runtime;
i32 brokenAs(u32 cell);

namespace {
constexpr f32 kThin = 0.25f; // half of a wall of a house
constexpr f32 kWallAbove = 1.2f, kEaves = 0.45f; // walls outdoors are higher than a room, and roofs reach out over them
constexpr u32 kSteps = 5; // of a stair: from the front, m
constexpr f32 kStepFront = 1.35f, kStepDeep = 0.5f, kStepHigh = 0.24f;
constexpr i32 kGapMost = 2; // cells: a wall that is open further is no wall any more
constexpr f32 kSeaBed = -7.0f;   // m: under a town that stands in the sea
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
    // A piece of ground, with light on it as on the pieces beside it
    void ground(render::MaterialId material, const Relief::Quad& q) {
        const u32 first = mesh.positions.size();
        const bool level = abs(q.normal[0].y) > 0.6f;
        const Vec3 along = level ? Vec3{1, 0, 0} : normalize(cross(Vec3{0, 1, 0}, q.normal[0])), up = level ? Vec3{0, 0, 1} : Vec3{0, -1, 0};
        for (u32 i = 0; i < 4; ++i) {
            const Vec3 t = normalize(along - q.normal[i] * dot(along, q.normal[i]));
            mesh.positions.push(q.at[i]), mesh.normals.push(q.normal[i]), mesh.uvs.push(Vec2{dot(q.at[i], along), dot(q.at[i], up)}), mesh.tangents.push(Vec4{t.x, t.y, t.z, level ? -1.0f : 1.0f});
        }
        Array<u32>& into = of(material);
        const bool front = dot(cross(q.at[1] - q.at[0], q.at[2] - q.at[0]), q.normal[0]) > 0.0f;
        for (u32 i = 1; i < 3; ++i) {
            if (lengthSquared(cross(q.at[i] - q.at[0], q.at[i + 1] - q.at[0])) < 1e-8f) continue;
            if (front) into.pushAll(first, first + i, first + i + 1);
            else into.pushAll(first, first + i + 1, first + i);
        }
    }
    // A piece of it where others meet it (Seams.h): the colors of its vertices say how much there is of each
    void seam(render::MaterialId material, const SeamPiece& piece) {
        const u32 first = mesh.positions.size();
        while (piece.seam() && mesh.colors.size() < first) mesh.colors.push(Vec4{1, 1, 1, 1});
        for (u32 i = 0; i < 4; ++i) {
            const Vec3 t = normalize(Vec3{1, 0, 0} - piece.normal[i] * piece.normal[i].x);
            mesh.positions.push(piece.at[i]), mesh.normals.push(piece.normal[i]), mesh.uvs.push(Vec2{piece.at[i].x, piece.at[i].z}), mesh.tangents.push(Vec4{t.x, t.y, t.z, -1.0f});
            if (piece.seam()) mesh.colors.push(Vec4{1.0f - piece.much[i][1], 1.0f - piece.much[i][2], 1, 1});
        }
        Array<u32>& into = of(material);
        for (u32 i = 1; i < 3; ++i) {
            const Vec3 side = cross(piece.at[i] - piece.at[0], piece.at[i + 1] - piece.at[0]);
            if (lengthSquared(side) < 1e-8f) continue;
            if (side.y > 0.0f) into.pushAll(first, first + i, first + i + 1);
            else into.pushAll(first, first + i + 1, first + i);
        }
    }
    // The face of a wall (Walls.h). dirty: the same material with dirt, where some lies on it
    void skin(render::MaterialId material, render::MaterialId dirty, const WallSkin& skin, Vec3 normal) {
        const Vec3 along = normalize(cross(Vec3{0, 1, 0}, normal));
        const u32 first = mesh.positions.size();
        bool any = false;
        for (const WallSkin::Vertex& v : skin.vertices) any = any || v.dirt > 0.0f;
        while (any && mesh.colors.size() < first) mesh.colors.push(Vec4{1, 1, 1, 1});
        for (const WallSkin::Vertex& v : skin.vertices) {
            const Vec3 t = normalize(along - v.normal * dot(along, v.normal));
            mesh.positions.push(v.at), mesh.normals.push(v.normal), mesh.uvs.push(Vec2{dot(v.at, along), -v.at.y}), mesh.tangents.push(Vec4{t.x, t.y, t.z, 1.0f});
            if (any) mesh.colors.push(Vec4{1.0f - v.dirt, 1, 1, 1});
        }
        for (u32 i = 0; i + 2 < skin.indices.size(); i += 3) {
            const bool dirt = skin.vertices[skin.indices[i]].dirt + skin.vertices[skin.indices[i + 1]].dirt + skin.vertices[skin.indices[i + 2]].dirt > 0.0f;
            of(dirt ? dirty : material).pushAll(first + skin.indices[i], first + skin.indices[i + 1], first + skin.indices[i + 2]);
        }
    }
    // A flat strip that lies on the ground: a, b, c, d around it as it does, from so far above it to so far
    void strip(render::MaterialId material, const Vec3 (&p)[4], f32 low, f32 high) {
        const Vec3 up{0, 1, 0};
        quad(material, p[0] + up * high, p[1] + up * high, p[2] + up * high, p[3] + up * high, up);
        const Vec3 middle = (p[0] + p[1] + p[2] + p[3]) * 0.25f;
        for (u32 i = 0; i < 4; ++i) {
            const Vec3 a = p[i], b = p[(i + 1) % 4], along = normalize(b - a), out = normalize(cross(along, up));
            quad(material, a + up * low, b + up * low, b + up * high, a + up * high, dot(out, a - middle) > 0.0f ? out : -out);
        }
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
    // under: of what of it lies under water
    void bank(render::MaterialId material, render::MaterialId under, const PondBank& bank, f32 y) {
        const u32 first = mesh.positions.size();
        for (u32 i = 0; i < bank.at.size(); ++i) mesh.positions.push(bank.at[i] + Vec3{0, y, 0}), mesh.normals.push(bank.normals[i]), mesh.uvs.push(Vec2{bank.at[i].x, bank.at[i].z}), mesh.tangents.push(Vec4{1, 0, 0, -1.0f});
        for (u32 i = 0; i + 2 < bank.indices.size(); i += 3) {
            const u32 *const t = &bank.indices[i];
            const bool sunk = under != render::kInvalidId && max(bank.at[t[0]].y, max(bank.at[t[1]].y, bank.at[t[2]].y)) < kPondLevel;
            of(sunk ? under : material).pushAll(first + t[0], first + t[1], first + t[2]);
        }
    }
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
        if (!mesh.colors.empty()) {
            while (mesh.colors.size() < mesh.positions.size()) mesh.colors.push(Vec4{1, 1, 1, 1});
            Array<geometry::Submesh> all = move(mesh.submeshes); // (which it does not keep)
            geometry::deduplicateVertices(mesh);                 // pieces of a border share their corners
            mesh.submeshes = move(all);
        }
        MeshRenderer shown;
        shown.mesh = engine.scene().addMesh(mesh, "Place"), shown.materials = move(materials);
        own.push(shown.mesh);
        return engine.world().create(LocalTransform{}, move(shown));
    }
};

// What somebody has laid: in a house things stand on it, and it makes a room of four walls. Of bare earth only the floor is
bool laid(u32 cell) {
    static const u32 dirt = placeCell("dirt");
    const Ground g = groundOf(cell);
    return g == Ground::Flags || g == Ground::Planks || g == Ground::Mosaic || g == Ground::Cobbles || g == Ground::Paving || cell == dirt;
}
bool solidRim(u32 cell) { // a pond that somebody has built, in whatever ground
    static const u32 built = placeCell("ornamental_pond");
    return cell == built;
}
bool arch(StringView name) { return name == "exit" || name == "entrance" || name == "tunnel"; }
bool solid(StringView name) { return name == "rock" || name == "masonry" || name == "warped"; }
bool treeLike(StringView name) { return name == "tree" || name == "ornamental_tree" || name == "pine" || name == "palm" || name == "fruit_tree"; }
bool fenceLike(StringView name) { return name == "hedge" || name == "fence" || name == "stone_fence"; }
// Of what people walk over or through, what needs a level cell all the same
bool upright(StringView name) { return arch(name) || name == "stairs_up" || name == "stairs_down" || name == "hatch_up" || name == "hatch_down" || name == "elevator_up" || name == "elevator_down" || name == "rail" || name == "minecart"; }
// What stands on any slope as it is. All else gets level ground
bool onSlopes(StringView name) { return treeLike(name) || fenceLike(name) || name == "flowers" || name == "rubble" || name == "meadow" || name == "mist" || name == "lantern_post" || name == "signpost" || name == "berry_bushes" || name == "shrubs" || name == "cactus" || name == "reeds" || name == "drift"; }
} // namespace

// A web that was turned as chance would have it hung in the air
Place::Web Place::webOn(i32 x, i32 y) const {
    Web web;
    const u32 luck = luckOf(x, y);
    const Vec3 middle = at(x, y);
    const bool high = StringView(placeCellName(m_plan.at(x, y))) == "cobwebs";
    constexpr f32 kWide = 2.62f, kTall = 2.25f, kFirst = -1.316f; // of the round web: how wide and tall it is, and where its left side is

    // From wall to wall, across the narrower way
    i32 from = 0, cells = 3;
    bool alongX = true;
    for (u32 axis = 0; axis < 2 && !high; ++axis) {
        const i32 dx = axis ? 0 : 1, dy = axis ? 1 : 0;
        i32 before = 0, after = 0;
        while (before < 2 && !wallish(x - dx * (before + 1), y - dy * (before + 1))) ++before;
        while (after < 2 && !wallish(x + dx * (after + 1), y + dy * (after + 1))) ++after;
        if (before + after + 1 < cells) cells = before + after + 1, from = -before, alongX = !axis;
    }
    if (cells < 3) {
        const f32 width = static_cast<f32>(cells) * kCell + 0.16f, off = (static_cast<f32>(from) + 0.5f * static_cast<f32>(cells - 1)) * kCell; // a little into both walls
        const f32 tall = (m_plan.inside ? min(ceiling(x, y) - middle.y - 0.2f, 3.1f) : 2.6f) / kTall;
        const Vec3 spot = middle + (alongX ? Vec3{off, 0, 0} : Vec3{0, 0, off});
        const Quat turned = alongX ? Quat{} : Quat::fromAxisAngle({0, 1, 0}, kHalfPi);
        const f32 scale = width / kWide;
        web.at = Transform{Vec3{spot.x, m_relief.at(spot.x, spot.z) - 0.05f, spot.z} - turned.rotate({(kFirst + 0.5f * kWide) * scale, 0, 0}), turned, Vec3{scale, max(tall, 0.8f), 1.0f}};
        web.on = Web::On::Walls;
        return web;
    }
    // Across the corner of two walls, right below the ceiling: the model has its corner at its right, behind and at the top
    for (u32 k = 0; k < 4; ++k) {
        if (!wallish(x + kAround[k][0], y + kAround[k][1]) || !wallish(x + kAround[(k + 1) % 4][0], y + kAround[(k + 1) % 4][1])) continue;
        const Quat into = Quat::fromAxisAngle({0, 1, 0}, atan2(-static_cast<f32>(kAround[k][0]), -static_cast<f32>(kAround[k][1])));
        const f32 over = m_plan.inside ? ceiling(x, y) : middle.y + tall();
        web.at = Transform{Vec3{middle.x, over - 2.21f, middle.z} + into.rotate({0.03f, 0, -0.76f}), into, Vec3{1.0f}};
        web.version = luck % 4 ? 2u : 4u, web.on = Web::On::Corner;
        return web;
    }
    // On the wall beside it, or on the ground
    for (u32 k = 0; k < 4; ++k) {
        if (!wallish(x + kAround[k][0], y + kAround[k][1])) continue;
        const Vec3 out{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])};
        web.at = Transform{middle + out * (0.5f * kCell - 0.09f), Quat::fromAxisAngle({0, 1, 0}, atan2(-out.x, -out.z)), Vec3{1.0f}};
        web.on = Web::On::Wall;
        return web;
    }
    const Quat flat = Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(luck % 628) * 0.01f) * Quat::fromAxisAngle({1, 0, 0}, -kHalfPi);
    web.at = Transform{middle + Vec3{0, 0.03f, 0} - flat.rotate({0, 0.5f * kTall, 0}), flat, Vec3{1.0f}};
    return web;
}

bool Place::wallish(i32 x, i32 y) const { return whatIs(m_plan.at(x, y)) == What::Wall; }
bool Place::joinsAtCorner(i32 x, i32 y, i32 dx, i32 dy) const {
    static const u32 rock = placeCell("rock"); // (boulders are no wall)
    const auto stands = [&](i32 ax, i32 ay) { return wallish(ax, ay) && m_plan.at(ax, ay) != rock; };
    const auto shut = [&](i32 ax, i32 ay) { const What w = whatIs(m_plan.at(ax, ay)); return w == What::Wall || w == What::Door; };
    return !m_plan.inside && stands(x, y) && stands(x + dx, y + dy) && !shut(x + dx, y) && !shut(x, y + dy);
}

// From where people walk to where they walk on, which under the sky is also the open country beyond the plan, and between what
// stands at both sides. A gate of several cells is one: beside each other they are no way
bool Place::wayAlongX(i32 x, i32 y) const {
    const u32 self = m_plan.at(x, y);
    const auto way = [&](i32 dx, i32 dy) {
        u32 good = 0;
        for (i32 side = -1; side <= 1; side += 2) {
            const u32 on = m_plan.at(x + side * dx, y + side * dy), beside = m_plan.at(x + side * dy, y + side * dx);
            if (on != self) good += walkable(on) ? 5u : !m_plan.inside && whatIs(on) == What::Nothing ? 3u : 0u;
            good += beside == self || whatIs(beside) == What::Wall || whatIs(beside) == What::Door ? 1u : 0u;
        }
        return good;
    };
    return way(1, 0) > way(0, 1);
}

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
        if (section.ground) m_retired.push(Retired{move(section.ground), 4});
    }
    for (const Stood& stood : m_stood) {
        for (const Entity e : stood.entities) drop(e);
    }
    m_stood.clear();
    m_homes.clear(), m_taken.clear(), m_lots.clear(), m_relief.clear(), m_bent.clear(), m_leveled.clear(), m_ceiling.clear();
    for (Roof& roof : m_roofs) dropRoof(roof);
    for (const Mist& mist : m_mists) {
        if (mist.effect != render::kInvalidEffect) m_engine->effects().remove(mist.effect);
    }
    m_mists.clear(), m_misty = false, m_mistStale = true, m_mistDue = 0.0f;
    for (const Entity e : m_others) drop(e);
    drop(m_marks), m_marks = {}, drop(m_bottom), m_bottom = {};
    for (Plan& plan : m_plans) dropPlan(plan);
    for (const Leaving& gone : m_leaving) drop(gone.entity);
    m_plans.clear(), m_leaving.clear();
    for (const Door& door : m_doors) drop(door.bolt);
    m_sections.clear(), m_doors.clear(), m_roofs.clear(), m_others.clear(), m_routes.clear(), m_locked.clear(), m_chests.clear();
    m_spikes.clear(), m_sprung.clear();
    m_levers.clear(), m_openings.clear(), m_house.clear(), m_looks.clear(), m_gaps.clear();
    // The panes and bars of a door go with the door, before anybody asks for their meshes: nobody draws any of them now
    for (const render::MeshId mesh : m_meshes) m_engine->scene().meshes().remove(mesh);
    m_meshes.clear();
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
    if (m_plan.heights.size() != m_plan.cells.size()) m_plan.heights.clear();
    findHouses(), levelHomes(), bend(), vault();
    const f32 deepest = m_relief.low(), highest = m_relief.high();
    if (!plan.inside) { // the land goes on
        Parts land;
        const render::MaterialId grass = kit.ground(openSea() ? Ground::Sand : plan.around, 0, plan.seed);
        if (openSea()) { // the sea itself, with its bed far below, and not a plate of water with straight edges
            WaterSurface water;
            water.look.size = 1400.0f, water.look.resolution = 256, water.look.scattering = {0.008f, 0.068f, 0.085f, 1};
            water.depth = 40.0f, water.sea.length = 14.0f, water.sea.height = 0.12f, water.floats = false; // nobody gets in
            m_others.push(world.create(LocalTransform{Transform::fromTranslation({size.x * 0.5f, kPondLevel - 0.08f, size.z * 0.5f})}, water));
        }
        const f32 low = openSea() ? kSeaBed : plan.around >= Ground::Water ? -0.22f : 0.0f; // as deep as cells of it
        const f32 kFar = plan.beyond, rim = m_relief.beyond() ? static_cast<f32>(Relief::kMargin) * kCell : 0.0f;
        land.flat(grass, -kFar, -kFar, size.x + kFar, -rim, low), land.flat(grass, -kFar, size.z + rim, size.x + kFar, size.z + kFar, low), land.flat(grass, -kFar, -rim, -rim, size.z + rim, low), land.flat(grass, size.x + rim, -rim, size.x + kFar, size.z + rim, low);
        if (m_relief.beyond()) { // ground that is higher or lower at the edge comes back to that beyond it
            Array<Relief::Quad> quads;
            const i32 w = static_cast<i32>(plan.width), h = static_cast<i32>(plan.height);
            for (i32 y = -Relief::kMargin; y < h + Relief::kMargin; ++y) {
                for (i32 x = -Relief::kMargin; x < w + Relief::kMargin; ++x) {
                    if (!plan.has(x, y)) m_relief.cell(x, y, quads, false);
                }
            }
            for (const Relief::Quad& q : quads) land.ground(grass, q);
        }
        m_others.push(land.show(engine, m_meshes));
    }
    layBottom();
    if (plan.inside) slab({size.x * 0.5f, highest + tall() + 1.0f, size.z * 0.5f}, {size.x * 0.5f, 1.0f, size.z * 0.5f}); // (lower ceilings have bodies of their own)
    // Nobody walks off the edge
    const auto edge = [&](Vec3 at, Vec3 half) {
        Collider wall{physics::Shape::makeBox(half), {}, {}, false};
        wall.filter.layers = kBarrierLayer;
        m_others.push(world.create(LocalTransform{Transform::fromTranslation(at)}, wall));
    };
    const f32 middle = 4.0f + 0.5f * (deepest + highest), tallest = 5.0f + 0.5f * (highest - deepest);
    edge({size.x * 0.5f, middle, -0.5f}, {size.x * 0.5f, tallest, 0.5f}), edge({size.x * 0.5f, middle, size.z + 0.5f}, {size.x * 0.5f, tallest, 0.5f}), edge({-0.5f, middle, size.z * 0.5f}, {0.5f, tallest, size.z * 0.5f}), edge({size.x + 0.5f, middle, size.z * 0.5f}, {0.5f, tallest, size.z * 0.5f});
    for (const u8 cell : m_plan.cells) m_misty = m_misty || hidden(cell);
    findWood();
    for (u32 i = 0; i < m_sections.size(); ++i) buildSection(i % m_across, i / m_across);
    if (!plan.inside) buildRoofs(), buildHomes();
}

// A whole house stands level, and its lot with it: on the lower side that is a wall under it, on the higher one it stands in the
// slope
void Place::levelHomes() {
    if (m_plan.heights.empty()) return;
    m_lots.resize(m_plan.cells.size());
    for (u8& l : m_lots) l = 0;
    for (const PlacePlan::Home& home : m_plan.homes) {
        if (home.kind == models::kNoKind || !m_plan.has(home.x, home.y) || !m_plan.has(home.x + home.w - 1, home.y + home.h - 1)) continue;
        const i32 across = (home.w - 1) / 2, down = (home.h - 1) / 2;
        const i32 fronts[4][2] = {{home.x + across, home.y + home.h}, {home.x + home.w, home.y + down}, {home.x + across, home.y - 1}, {home.x - 1, home.y + down}};
        const i32 front = m_plan.levelAt(fronts[home.door % 4][0], fronts[home.door % 4][1]);
        i32 sum = 0;
        for (i32 i = 0; i < home.w * home.h; ++i) sum += m_plan.levelAt(home.x + i % home.w, home.y + i / home.w);
        // As its lot lies on the whole, but one walks from the street to its door
        const i32 level = clamp(static_cast<i32>(floor(static_cast<f32>(sum) / static_cast<f32>(home.w * home.h) + 0.5f)), front - Relief::kWalkUp, front + Relief::kWalkUp);
        for (i32 y = home.y; y < home.y + home.h; ++y) {
            for (i32 x = home.x; x < home.x + home.w; ++x) m_plan.raise(static_cast<u32>(x), static_cast<u32>(y), level), m_lots[static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)] = 1;
        }
    }
}

void Place::bend() {
    if (m_plan.heights.empty()) return m_relief.clear();
    static const Array<u8> kMade = [] { // of each kind of cell, once
        Array<u8> made;
        for (u32 cell = 0; cell < placeCells(); ++cell) {
            const What what = whatIs(cell);
            const StringView name = placeCellName(cell);
            const bool level = what == What::Door || what == What::Hazard || (what == What::Wall && !solid(name)) || ((what == What::Thing || what == What::Ornament) && !onSlopes(name));
            made.push(static_cast<u8>((name == "steps" || name == "timber_steps" ? Relief::Stairs : level ? Relief::Level : Relief::Loose) | (walkable(cell) ? 0 : Relief::Shut)));
        }
        return made;
    }();
    Array<u8> kinds;
    kinds.resize(m_plan.cells.size());
    for (u32 i = 0; i < kinds.size(); ++i) {
        kinds[i] = kMade[min(static_cast<u32>(m_plan.cells[i]), kMade.size() - 1)];
        if (const What what = whatIs(m_plan.cells[i]); m_plan.inside && (what == What::Wall || what == What::Nothing)) kinds[i] = Relief::Block | Relief::Shut;
        // What people walk over lies on rough ground as that is: two level cells side by side would be a step that nobody gets up
        else if (m_plan.inside && what == What::Ornament && !upright(placeCellName(m_plan.cells[i]))) kinds[i] = Relief::Loose;
        // Floors of a house are level, and so is the lot of a whole one
        if (!m_lots.empty() && m_lots[i]) kinds[i] = Relief::Level | Relief::Shut;
        else if (((!m_house.empty() && m_house[i]) || (!m_gaps.empty() && m_gaps[i])) && !(kinds[i] & Relief::Stairs)) kinds[i] = static_cast<u8>(kinds[i] | Relief::Level);
    }
    // After a change nearly all of it is as it was
    bool whole = m_relief.flat() || m_bent.size() != kinds.size();
    for (u32 i = 0, changed = 0; i < kinds.size() && !whole; ++i) {
        if (kinds[i] == m_bent[i] && m_plan.heights[i] == m_leveled[i]) continue;
        whole = ++changed > 200 || !m_relief.change(static_cast<i32>(i % m_plan.width), static_cast<i32>(i / m_plan.width), m_plan.heights[i], kinds[i]);
    }
    if (whole) m_relief.make(m_plan.width, m_plan.height, m_plan.heights, kinds);
    m_bent = move(kinds), m_leveled = m_plan.heights;
}

// Each cell takes that of the highest floor within a few steps of it that is not behind a door. A door has its own, just above it
void Place::vault() {
    constexpr u32 kFar = 12; // cells: as long as rooms are, and not as far as a passage goes
    Array<f32> made;
    if (m_plan.inside && !m_relief.flat()) {
        const u32 all = m_plan.cells.size(), w = m_plan.width;
        const auto kindOf = [&](u32 i) { return whatIs(m_plan.cells[i]); };
        made.resize(all);
        i32 top = -128, bottom = 127;
        for (u32 i = 0; i < all; ++i) {
            made[i] = -1e6f;
            if (kindOf(i) == What::Wall || kindOf(i) == What::Nothing) continue;
            top = max(top, static_cast<i32>(m_plan.heights[i])), bottom = min(bottom, static_cast<i32>(m_plan.heights[i]));
            if (kindOf(i) == What::Door) made[i] = static_cast<f32>(m_plan.heights[i]) * Relief::kStep + tall();
        }
        Array<u32> front, next;
        for (i32 level = top; level >= bottom; --level) { // the highest first: whoever has a ceiling keeps it
            front.clear();
            const f32 high = static_cast<f32>(level) * Relief::kStep + tall();
            for (u32 i = 0; i < all; ++i) {
                if (m_plan.heights[i] == level && kindOf(i) != What::Wall && kindOf(i) != What::Nothing && kindOf(i) != What::Door) made[i] = max(made[i], high), front.push(i);
            }
            Array<u8> seen;
            seen.resize(all);
            for (u8& s : seen) s = 0;
            for (u32 step = 0; step < kFar && !front.empty(); ++step) {
                next.clear();
                for (const u32 i : front) {
                    for (const auto& side : kAround) {
                        const i32 nx = static_cast<i32>(i % w) + side[0], ny = static_cast<i32>(i / w) + side[1];
                        if (!m_plan.has(nx, ny)) continue;
                        const u32 n = static_cast<u32>(ny) * w + static_cast<u32>(nx);
                        const What what = kindOf(n);
                        if (seen[n] || what == What::Wall || what == What::Nothing || what == What::Door) continue;
                        seen[n] = 1, made[n] = max(made[n], high), next.push(n);
                    }
                }
                swap(front, next);
            }
        }
    }
    // What is over a cell can change by what somebody did some cells away: those pieces are made anew, with what is beside them
    if (!m_ceiling.empty() && m_ceiling.size() == made.size()) {
        for (u32 i = 0; i < made.size(); ++i) {
            if (made[i] == m_ceiling[i]) continue;
            for (u32 k = 0; k < 9; ++k) {
                const i32 nx = static_cast<i32>(i % m_plan.width + k % 3) - 1, ny = static_cast<i32>(i / m_plan.width + k / 3) - 1;
                if (m_plan.has(nx, ny)) m_sections[static_cast<u32>(ny) / kSection * m_across + static_cast<u32>(nx) / kSection].stale = true;
            }
        }
    }
    m_ceiling = move(made);
}

void Place::raise(u32 x, u32 y, i32 level) {
    if (!m_plan.has(static_cast<i32>(x), static_cast<i32>(y)) || m_plan.levelAt(static_cast<i32>(x), static_cast<i32>(y)) == level) return;
    const bool was = m_relief.flat();
    m_plan.raise(x, y, level);
    if (m_lots.empty()) m_lots.resize(m_plan.cells.size());
    bend(), vault();
    if (!m_plan.inside) buildRoofs();
    m_routes.clear();
    for (i32 dy = -2; dy <= 2; ++dy) {
        for (i32 dx = -2; dx <= 2; ++dx) {
            const i32 nx = static_cast<i32>(x) + dx, ny = static_cast<i32>(y) + dy;
            if (m_plan.has(nx, ny)) m_sections[static_cast<u32>(ny) / kSection * m_across + static_cast<u32>(nx) / kSection].stale = true;
        }
    }
    layBottom();
    if (!was) return;
    for (Section& section : m_sections) section.stale = true; // from now on the ground has bodies of its own
}

// Flat ground is this one body. Where it has heights each section has its own, and this is below all of them
void Place::layBottom() {
    drop(m_bottom);
    const Vec3 size{static_cast<f32>(m_plan.width) * kCell, 0, static_cast<f32>(m_plan.height) * kCell};
    const f32 top = m_relief.flat() ? 0.0f : m_relief.low() - 0.5f;
    m_bottom = m_engine->world().create(LocalTransform{Transform::fromTranslation({size.x * 0.5f, top - 1.0f, size.z * 0.5f})}, Collider{physics::Shape::makeBox({size.x * 0.5f + 8.0f, 1.0f, size.z * 0.5f + 8.0f}), {}, {}, false});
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
        const Vec3 lot{(static_cast<f32>(home.x) + 0.5f * static_cast<f32>(home.w)) * kCell, m_relief.floor(home.x, home.y), (static_cast<f32>(home.y) + 0.5f * static_cast<f32>(home.h)) * kCell};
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
        if (m_relief.flat() || m_relief.way(m.x, m.y) >= 0) {
            frames.box(glow, c + Vec3{-kOut, kLow, -kOut}, c + Vec3{kOut, kHigh, -kIn}, 0x1F), frames.box(glow, c + Vec3{-kOut, kLow, kIn}, c + Vec3{kOut, kHigh, kOut}, 0x1F);
            frames.box(glow, c + Vec3{-kOut, kLow, -kIn}, c + Vec3{-kIn, kHigh, kIn}, 0x1F), frames.box(glow, c + Vec3{kIn, kLow, -kIn}, c + Vec3{kOut, kHigh, kIn}, 0x1F);
            continue;
        }
        // On a slope it lies as the ground does
        const auto on = [&](f32 dx, f32 dz) { return Vec3{c.x + dx, m_relief.at(c.x + dx, c.z + dz), c.z + dz}; };
        constexpr f32 kSigns[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (u32 k = 0; k < 4; ++k) {
            const f32* const a = kSigns[k], *const b = kSigns[(k + 1) % 4];
            const Vec3 bar[4] = {on(a[0] * kOut, a[1] * kOut), on(b[0] * kOut, b[1] * kOut), on(b[0] * kIn, b[1] * kIn), on(a[0] * kIn, a[1] * kIn)};
            frames.strip(glow, bar, kLow, kHigh);
        }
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
    const auto stepsSide = [&](StringView steps) { return steps == "timber_steps" ? m_kit->library.material("WoodDark") : m_kit->wall(placeCell("masonry"), 0, m_plan.seed); };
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
    } else if (const StringView name = placeCellName(cell); !m_relief.flat() && (name == "steps" || name == "timber_steps")) { // the stairs, as high and turned as they would be
        Relief there;
        Array<i8> levels;
        Array<u8> kinds;
        for (i32 i = 0; i < 25; ++i) {
            const i32 cx = x + i % 5 - 2, cy = y + i / 5 - 2;
            levels.push(static_cast<i8>(m_plan.levelAt(cx, cy))), kinds.push(static_cast<u8>((i == 12 || m_relief.way(cx, cy) >= 0 ? Relief::Stairs : Relief::Loose) | (open(cx, cy) ? 0 : Relief::Shut)));
        }
        there.make(5, 5, levels, kinds);
        Array<Relief::Quad> quads;
        if (there.way(2, 2) >= 0) there.cell(2, 2, quads, false);
        Parts piece;
        for (Relief::Quad& q : quads) {
            if (q.x != 2 || q.y != 2) continue;
            for (Vec3& p : q.at) p += Vec3{static_cast<f32>(x - 2) * kCell, 0.04f, static_cast<f32>(y - 2) * kCell};
            piece.ground(q.skin == Relief::Skin::Tread ? m_kit->ground(groundOf(cell), 0, m_plan.seed) : stepsSide(name), q);
        }
        made.entities.push(piece.show(*m_engine, m_meshes));
    } else if (what == What::Floor || what == What::Hazard) { // a patch of that ground
        const Ground ground = groundOf(cell) == Ground::Count ? Ground::Flags : groundOf(cell);
        constexpr f32 kPatch = kCell * 0.5f - 0.3f;
        Parts piece;
        const auto on = [&](f32 dx, f32 dz) { return Vec3{middle.x + dx, m_relief.at(middle.x + dx, middle.z + dz), middle.z + dz}; };
        const Vec3 patch[4] = {on(-kPatch, -kPatch), on(kPatch, -kPatch), on(kPatch, kPatch), on(-kPatch, kPatch)};
        piece.strip(m_kit->ground(ground, 0, m_plan.seed), patch, 0.0f, 0.03f);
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
    if ((what != What::Thing && what != What::Ornament && !boulder) || brokenAs(was) >= 0 || hidden(was)) return;
    Section& section = m_sections[y / kSection * m_across + x / kSection];
    if (section.stale) return; // (changed twice in a moment: nothing of it is there yet)
    ecs::World& world = m_engine->world();
    const bool tree = treeLike(name);
    const f32 turn = static_cast<f32>(luckOf(static_cast<i32>(x), static_cast<i32>(y), 3) % 628) * 0.01f;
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

void Place::change(u32 x, u32 y, u32 cell, u32 under) {
    if (!m_plan.has(static_cast<i32>(x), static_cast<i32>(y))) return;
    const bool same = m_plan.at(static_cast<i32>(x), static_cast<i32>(y)) == cell;
    if (same && (!under || under == m_plan.underAt(static_cast<i32>(x), static_cast<i32>(y)))) return;
    // A chest is opened: its lid goes up, and everything else stays as it is. If somebody has smashed it, there is no lid
    if (const Section& section = m_sections[y / kSection * m_across + x / kSection]; !section.stale && cell == placeCell("open_chest") && m_plan.at(static_cast<i32>(x), static_cast<i32>(y)) == placeCell("chest")) {
        m_plan.set(x, y, cell);
        for (const Chest& chest : m_chests) {
            if (chest.x == static_cast<i32>(x) && chest.y == static_cast<i32>(y)) m_things->open(chest.entity);
        }
        for (Stood& stood : m_stood) {
            if (stood.x == static_cast<i32>(x) && stood.y == static_cast<i32>(y)) stood.cell = cell;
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
    // A trap goes off
    if (const u32 sprung = placeCell("sprung_trap"); !same && cell == sprung) {
        m_sprung.push(y * m_plan.width + x);
        if (!m_engine->headless()) m_engine->playAt(at(static_cast<i32>(x), static_cast<i32>(y)), m_things->knock, 1.0f, 1.5f);
    }
    // Where something is set up on free ground, dust rises: it is there all at once
    if (const What now = whatIs(cell); !same && !m_engine->headless() && !hidden(cell) && walkable(m_plan.at(static_cast<i32>(x), static_cast<i32>(y))) && (now == What::Thing || now == What::Wall || now == What::Door)) m_engine->effects().play(m_things->dust, at(static_cast<i32>(x), static_cast<i32>(y)) + Vec3{0, 0.5f, 0});
    if (!same) leave(x, y);
    for (u32 i = m_stood.size(); !same && i-- > 0;) { // what could be pushed goes with its cell, wherever it stands
        if (m_stood[i].x != static_cast<i32>(x) || m_stood[i].y != static_cast<i32>(y)) continue;
        for (const Entity e : m_stood[i].entities) drop(e);
        m_stood.removeAt(i);
    }
    const bool opens = hidden(m_plan.at(static_cast<i32>(x), static_cast<i32>(y))) && !hidden(cell);
    if (opens && !m_engine->headless()) m_engine->effects().play(m_kit->parting, at(static_cast<i32>(x), static_cast<i32>(y)));
    m_plan.set(x, y, cell), m_plan.lay(x, y, under);
    if (opens || hidden(cell)) m_misty = true, m_mistStale = true, m_mistDue = 0.0f;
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
        bend(), buildRoofs();
    } else if (!m_relief.flat()) bend(), vault();
    if (const u32 cellHere = y * m_plan.width + x; !m_taken.empty() && m_taken[cellHere] && !walkable(cell)) { // somebody builds there: the house makes room
        const u8 home = m_taken[cellHere];
        m_homes.remove(home - 1u);
        for (u8& t : m_taken) t = t == home ? u8{0} : t;
    }
    // Walls join those beside them, things stand on the ground of their neighbors, and the first trees in the mist are further in now
    // (and the line between two grounds is made on both sides of it)
    const i32 far = opens || hidden(cell) ? 3 : 2;
    for (i32 dy = -far; dy <= far; ++dy) {
        for (i32 dx = -far; dx <= far; ++dx) {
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

// A flight of stairs is a thing of its own: nothing beside it stands on its boards
static bool isStairs(u32 cell) { const StringView name = placeCellName(cell); return name == "steps" || name == "timber_steps"; }

// What lies below things that have no ground of their own is that of the nearest neighbor. Under the sky the land around goes
// on where the plan has nothing, and beyond it: a town has no rim of another look.
Ground Place::groundOn(i32 x, i32 y) const {
    const u32 cell = m_plan.at(x, y);
    const What what = whatIs(cell);
    if (what == What::Nothing) return m_plan.inside ? Ground::Count : m_plan.around;
    if (hidden(cell)) return m_plan.inside ? Ground::Cave : m_plan.around;
    const bool stands = what == What::Thing || what == What::Ornament;
    Ground own = groundOf(cell);
    if (const Ground floor = groundOf(m_plan.underAt(x, y)); stands && m_plan.underAt(x, y) && floor < Ground::Water) own = floor;
    else if (stands && (own == Ground::Count || own == Ground::Grass || own == Ground::Cave) && houseAt(x, y)) {
        // In a room with a floor: on that floor, of which there is most around it
        for (i32 r = 1; r < 5; ++r) {
            u32 votes[static_cast<u32>(Ground::Count)] = {}, most = 0;
            Ground best = Ground::Count;
            for (i32 i = 0; i < (2 * r + 1) * (2 * r + 1); ++i) {
                const i32 dx = i % (2 * r + 1) - r, dy = i / (2 * r + 1) - r;
                const u32 beside = m_plan.at(x + dx, y + dy);
                if (max(abs(dx), abs(dy)) != r || houseAt(x + dx, y + dy) != houseAt(x, y) || whatIs(beside) != What::Floor || !laid(beside) || isStairs(beside)) continue;
                const u32 g = static_cast<u32>(groundOf(beside));
                if ((votes[g] += dx == 0 || dy == 0 ? 3 : 2) > most) most = votes[g], best = groundOf(beside);
            }
            if (best != Ground::Count) return best;
        }
    }
    // Under the sky mushrooms and roots bring no cave with them
    if (stands && own == Ground::Cave && !m_plan.inside) own = Ground::Count;
    if (own != Ground::Count) {
        if (own != Ground::Grass || m_plan.inside) return own;
        // Under trees and hedges it is as white as beside them, and sand where they stand in nothing but sand, or in a sandy country
        bool grass = whatIs(cell) == What::Floor, sand = false;
        for (i32 i = 0; i < 9; ++i) {
            const u32 beside = m_plan.at(x + i % 3 - 1, y + i / 3 - 1);
            if (groundOf(beside) == Ground::Snow) return Ground::Snow;
            grass = grass || (groundOf(beside) == Ground::Grass && whatIs(beside) == What::Floor), sand = sand || groundOf(beside) == Ground::Sand;
        }
        return m_plan.around == Ground::Snow ? Ground::Snow : (sand || m_plan.around == Ground::Sand) && !grass ? Ground::Sand : own;
    }
    for (i32 r = 1; r < 5; ++r) {
        for (i32 dy = -r; dy <= r; ++dy) {
            for (i32 dx = -r; dx <= r; ++dx) {
                if (max(abs(dx), abs(dy)) != r) continue;
                const u32 beside = m_plan.at(x + dx, y + dy);
                Ground g = groundOf(beside);
                if ((r > 1 && wallish(x, y)) || isStairs(beside)) continue;
                if (!m_plan.inside) { // a tree beside it may stand in snow, and what is planted or grows in caves is no ground to go on
                    if (g == Ground::Grass) g = groundOn(x + dx, y + dy);
                    if (g == Ground::Soil || g == Ground::Cave) continue;
                }
                if (g < Ground::Water) return g;
            }
        }
    }
    return m_plan.inside ? Ground::Flags : m_plan.around < Ground::Water ? m_plan.around : Ground::Grass;
}

// A floor goes on straight under the wall beside it, up to the middle. Only in the corner of a room, where the wall goes on to
// both sides, is it the one across the corner
Ground Place::groundUnder(i32 x, i32 y, u32 corner) const {
    const i32 dx = corner & 1 ? 1 : -1, dy = corner & 2 ? 1 : -1;
    const auto free = [&](i32 ax, i32 ay) { // of the wall, and of the doors and gaps in it
        const What what = whatIs(m_plan.at(ax, ay));
        return what != What::Wall && what != What::Door && (m_gaps.empty() || !m_plan.has(ax, ay) || !m_gaps[static_cast<u32>(ay) * m_plan.width + static_cast<u32>(ax)]);
    };
    const bool side = free(x + dx, y), ahead = free(x, y + dy), across = free(x + dx, y + dy);
    if (side != ahead) return side ? groundOn(x + dx, y) : groundOn(x, y + dy);
    if (across) return groundOn(x + dx, y + dy);
    return side ? groundOn(x + dx, y) : Ground::Count;
}

f32 Place::toFloor(f32 x, f32 z) const {
    const i32 cx = static_cast<i32>(floor(x / kCell)), cy = static_cast<i32>(floor(z / kCell));
    f32 near = 99.0f;
    for (i32 y = cy - 1; y <= cy + 1; ++y) {
        for (i32 a = cx - 1; a <= cx + 1; ++a) {
            const u32 cell = m_plan.at(a, y);
            const What what = whatIs(cell);
            if (what == What::Nothing || what == What::Wall || what == What::Hazard) continue;
            const Ground g = what == What::Thing || what == What::Ornament ? groundOn(a, y) : Ground::Count; // (what lies under a table)
            if (!laid(cell) && !(g == Ground::Planks || g == Ground::Flags || g == Ground::Mosaic || g == Ground::Cobbles || g == Ground::Paving)) continue;
            const f32 left = static_cast<f32>(a) * kCell, top = static_cast<f32>(y) * kCell;
            near = min(near, length(Vec2{max(max(left - x, x - left - kCell), 0.0f), max(max(top - z, z - top - kCell), 0.0f)}));
        }
    }
    return near;
}

f32 Place::toPath(f32 x, f32 z) const {
    const i32 cx = static_cast<i32>(floor(x / kCell)), cy = static_cast<i32>(floor(z / kCell));
    f32 near = 99.0f;
    for (i32 y = cy - 1; y <= cy + 1; ++y) {
        for (i32 a = cx - 1; a <= cx + 1; ++a) {
            const Ground g = groundOf(m_plan.at(a, y));
            if (whatIs(m_plan.at(a, y)) != What::Floor || (g != Ground::Flags && g != Ground::Cobbles && g != Ground::Paving && g != Ground::Gravel && g != Ground::Dirt) || houseAt(a, y) || homeAt(a, y)) continue;
            const f32 left = static_cast<f32>(a) * kCell, top = static_cast<f32>(y) * kCell;
            near = min(near, length(Vec2{max(max(left - x, x - left - kCell), 0.0f), max(max(top - z, z - top - kCell), 0.0f)}));
        }
    }
    return near;
}

void Place::buildSection(u32 sx, u32 sy) {
    Section& section = m_sections[sy * m_across + sx];
    ecs::World& world = m_engine->world();
    for (const Entity e : section.entities) drop(e);
    section.entities.clear();
    if (section.ground) m_retired.push(Retired{move(section.ground), 4});
    section.stale = false;
    const i32 x0 = static_cast<i32>(sx * kSection), y0 = static_cast<i32>(sy * kSection), x1 = min(x0 + static_cast<i32>(kSection), static_cast<i32>(m_plan.width)), y1 = min(y0 + static_cast<i32>(kSection), static_cast<i32>(m_plan.height));
    for (u32 i = m_doors.size(); i-- > 0;) {
        if (m_doors[i].x < x0 || m_doors[i].x >= x1 || m_doors[i].y < y0 || m_doors[i].y >= y1) continue;
        drop(m_doors[i].bolt); // the door that is made anew gets one of its own: this one would stay in the way when that is unlocked
        m_doors.removeAtSwap(i);
    }
    for (u32 i = m_chests.size(); i-- > 0;) {
        if (m_chests[i].x >= x0 && m_chests[i].x < x1 && m_chests[i].y >= y0 && m_chests[i].y < y1) m_chests.removeAtSwap(i);
    }
    for (u32 i = m_levers.size(); i-- > 0;) {
        if (m_levers[i].x >= x0 && m_levers[i].x < x1 && m_levers[i].y >= y0 && m_levers[i].y < y1) m_levers.removeAtSwap(i);
    }
    for (u32 i = m_spikes.size(); i-- > 0;) {
        if (m_spikes[i].x >= x0 && m_spikes[i].x < x1 && m_spikes[i].y >= y0 && m_spikes[i].y < y1) m_spikes.removeAtSwap(i);
    }
    for (u32 i = m_openings.size(); i-- > 0;) {
        if (m_openings[i].x >= x0 && m_openings[i].x < x1 && m_openings[i].y >= y0 && m_openings[i].y < y1) m_openings.removeAtSwap(i);
    }
    const f32 high = tall();
    const u32 plain = placeCell("wall");
    Parts parts;
    geometry::Mesh waters; // the surfaces, which are drawn in their own way
    const auto groundAt = [&](i32 x, i32 y) { return groundOn(x, y); };
    const auto gapOn = [&](i32 x, i32 y) { return m_gaps.empty() || !m_plan.has(x, y) ? 0u : static_cast<u32>(m_gaps[static_cast<u32>(y) * m_plan.width + static_cast<u32>(x)]); };
    const auto wallOf = [&](u32 cell) { const StringView name = placeCellName(cell); return m_kit->wall(name == "wall_torch" ? plain : cell, name == "wall" || name == "wall_torch" || name == "rock" ? m_plan.walls : 0, m_plan.seed); };
    const auto collide = [&](Vec3 low, Vec3 up, u32 layer = 0) {
        Collider box{physics::Shape::makeBox((up - low) * 0.5f), {}, {}, false};
        if (layer) box.filter.layers = layer;
        section.entities.push(world.create(LocalTransform{Transform::fromTranslation((low + up) * 0.5f)}, box));
    };
    // A piece of wall from the middle of a cell to its corner. pillar: over that corner instead, as wide as it is long
    const auto slantwise = [&](render::MaterialId material, Vec3 from, i32 dx, i32 dy, f32 top, bool pillar = false) {
        const Vec3 way = normalize(Vec3{static_cast<f32>(dx), 0, static_cast<f32>(dy)}), side{-way.z, 0, way.x};
        const f32 far = pillar ? 0.6f : 0.5f * kCell * 1.41421356f, half = pillar ? 0.6f : kThin;
        const Vec3 near = pillar ? from - way * far : from, to = from + way * far, up{0, top, 0};
        const Vec3 a = near - side * half, b = to - side * half, c = to + side * half, d = near + side * half;
        if (pillar) parts.quad(material, a, b, b + up, a + up, -side), parts.quad(material, d, c, c + up, d + up, side);
        if (pillar) parts.quad(material, b, c, c + up, b + up, way), parts.quad(material, a, d, d + up, a + up, -way);
        parts.quad(material, a + up, b + up, c + up, d + up, {0, 1, 0});
        const Vec3 middle = (near + to + up) * 0.5f;
        section.entities.push(world.create(LocalTransform{Transform{middle, Quat::fromAxisAngle({0, 1, 0}, atan2(way.x, way.z)), Vec3{1.0f}}}, Collider{physics::Shape::makeBox({half, 0.5f * top, 0.5f * distance(near, to)}), {}, {}, false}));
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
    const bool hilly = !m_relief.flat();
    Array<Relief::Quad> quads;
    Array<Vec3> stood;
    Array<u32> standing;
    // Rock that breaks off is not even: it bulges between the corners of the cells, most at its foot, and stones lie before it
    const auto crag = [&](const Relief::Quad& q) {
        const render::MaterialId rock = m_kit->wall(placeCell("rock"), 0, m_plan.seed);
        const f32 high = max(q.at[3].y - q.at[0].y, q.at[2].y - q.at[1].y), wide = distance(Vec3{q.at[0].x, 0, q.at[0].z}, Vec3{q.at[1].x, 0, q.at[1].z});
        if (high < 0.5f || wide < 1.0f) return parts.ground(rock, q);
        constexpr u32 kAlong = 6, kUp = 3;
        Vec3 net[kUp + 1][kAlong + 1];
        for (u32 j = 0; j <= kUp; ++j) {
            for (u32 i = 0; i <= kAlong; ++i) {
                const f32 s = static_cast<f32>(i) / kAlong, t = static_cast<f32>(j) / kUp;
                const Vec3 p = lerp(lerp(q.at[0], q.at[1], s), lerp(q.at[3], q.at[2], s), t);
                const u32 own = chanceAt(static_cast<i32>(floor(p.x * 7.0f)), static_cast<i32>(floor(p.z * 7.0f)) + static_cast<i32>(floor(p.y * 5.0f)) * 911, m_plan.seed);
                const f32 bulge = sqrt(max(sin(kPi * s), 0.0f)) * (1.0f - t * t) * (0.12f + 0.3f * static_cast<f32>(own % 100) * 0.01f) * min(high, 1.0f);
                net[j][i] = p + q.normal[0] * bulge;
            }
        }
        for (u32 j = 0; j < kUp; ++j) {
            for (u32 i = 0; i < kAlong; ++i) {
                const Vec3 a = net[j][i], b = net[j][i + 1], c = net[j + 1][i + 1], d = net[j + 1][i];
                const Vec3 n = cross(c - a, d - b);
                if (lengthSquared(n) < 1e-9f) continue;
                parts.quad(rock, a, b, c, d, dot(n, q.normal[0]) > 0.0f ? normalize(n) : -normalize(n));
            }
        }
        const Vec3 foot = (q.at[0] + q.at[1]) * 0.5f, before = foot + q.normal[0] * 0.5f;
        const i32 bx = static_cast<i32>(floor(before.x / kCell)), by = static_cast<i32>(floor(before.z / kCell));
        if (m_engine->headless() || !open(bx, by) || whatIs(m_plan.at(bx, by)) != What::Floor || m_relief.way(bx, by) >= 0) return;
        const u32 luck = chanceAt((bx + m_plan.east) * 5 + static_cast<i32>(q.normal[0].x), (by + m_plan.south) * 5 + static_cast<i32>(q.normal[0].z), m_plan.seed + 41);
        for (u32 i = 0; i < luck % 3; ++i) {
            const u32 own = models::mixLuck(luck, 5 + i);
            const Vec3 spot = lerp(q.at[0], q.at[1], 0.1f + 0.008f * static_cast<f32>(own % 100)) + q.normal[0] * (0.12f + 0.004f * static_cast<f32>(own / 100 % 100));
            const f32 size = (0.26f + 0.003f * static_cast<f32>(own / 7 % 100)) * min(high, 1.4f);
            const char* const kind = m_plan.around == Ground::Snow ? "Rocks/SnowRock" : m_plan.around == Ground::Sand ? "Rocks/DesertRock" : "Rocks/Boulder";
            section.entities.push(m_kit->library.place(kind, own, Transform{{spot.x, m_relief.at(spot.x, spot.z) - 0.05f, spot.z}, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(own / 3 % 628) * 0.01f), Vec3{size}}, {.collides = false}));
        }
    };
    // The ground of a cell where the place has heights, and what holds it. Bodies stand on the same
    const auto bed = [&](i32 x, i32 y, render::MaterialId ground, bool shown, bool body) {
        quads.clear();
        m_relief.cell(x, y, quads, !m_plan.crags);
        for (const Relief::Quad& q : quads) {
            const bool top = q.skin == Relief::Skin::Ground, coping = q.skin == Relief::Skin::Coping, stairs = m_relief.way(q.x, q.y) >= 0;
            if (body && (!coping || stairs)) {
                const u32 first = stood.size();
                const bool front = dot(cross(q.at[1] - q.at[0], q.at[2] - q.at[0]), q.normal[0]) > 0.0f;
                for (const Vec3& p : q.at) stood.push(p);
                for (u32 i = 1; i < 3; ++i) {
                    if (lengthSquared(cross(q.at[i] - q.at[0], q.at[i + 1] - q.at[0])) < 1e-8f) continue;
                    if (front) standing.pushAll(first, first + i, first + i + 1);
                    else standing.pushAll(first, first + i + 1, first + i);
                }
            }
            if (!shown || (top && ground == render::kInvalidId)) continue;
            const u32 owner = m_plan.at(q.x, q.y);
            if (coping && !stairs && whatIs(owner) == What::Wall) continue; // (a wall stands on it)
            if (top) parts.ground(ground, q);
            else if (q.skin == Relief::Skin::Tread) parts.ground(m_kit->ground(groundOf(owner), 0, m_plan.seed), q);
            else if (stairs && StringView(placeCellName(owner)) == "timber_steps") parts.ground(m_kit->library.material("WoodDark"), q);
            else if (m_plan.crags && !stairs) crag(q);
            else parts.ground(m_kit->wall(placeCell("masonry"), 0, m_plan.seed), q);
        }
    };
    for (i32 y = hilly ? y0 - 1 : y1 + 1; y <= y1; ++y) { // (with those beside them: nobody catches on the seam between two sections)
        for (i32 x = x0 - 1; x <= x1; ++x) {
            if (x < x0 || y < y0 || x == x1 || y == y1) bed(x, y, render::kInvalidId, false, true);
        }
    }
    // What lies where, for the lines between two grounds: a quarter of a cell each, with those of the cells around the section
    const i32 wide = x1 - x0 + 2;
    Array<u8> lies;
    lies.resize(static_cast<u32>(wide * (y1 - y0 + 2)) * 4);
    const u32 fire = placeCell("campfire");
    const auto thinAt = [&](i32 x, i32 y) { const u32 cell = m_plan.at(x, y); return whatIs(cell) == What::Wall && !m_plan.inside && !solid(placeCellName(cell)); };
    for (i32 y = y0 - 1; y <= y1; ++y) {
        for (i32 x = x0 - 1; x <= x1; ++x) {
            u8* const at = &lies[static_cast<u32>((y - y0 + 1) * wide + x - x0 + 1) * 4];
            const u32 cell = m_plan.at(x, y);
            const What what = whatIs(cell);
            for (u32 q = 0; q < 4; ++q) {
                if (!m_plan.has(x, y)) at[q] = m_plan.inside ? SeamGround::kNone : m_plan.around < Ground::Water ? static_cast<u8>(SeamGround::kBeyond | static_cast<u32>(m_plan.around)) : SeamGround::kNone;
                else if (thinAt(x, y)) {
                    const Ground g = groundUnder(x, y, q);
                    at[q] = static_cast<u8>(g < Ground::Water ? g : m_plan.around < Ground::Water ? m_plan.around : Ground::Grass);
                } else if (what == What::Wall && (m_plan.inside || StringView(placeCellName(cell)) != "rock")) at[q] = SeamGround::kWall;
                else if (what == What::Nothing && m_plan.inside) at[q] = SeamGround::kWall;
                else if (q) at[q] = at[0];
                else at[q] = groundAt(x, y) < Ground::Water && m_relief.way(x, y) < 0 ? static_cast<u8>(groundAt(x, y)) : SeamGround::kNone;
                // Around a fire in the open the grass is trodden down, and the snow has melted
                if (cell == fire && !m_plan.inside && !houseAt(x, y) && (at[q] == static_cast<u8>(Ground::Grass) || at[q] == static_cast<u8>(Ground::Snow))) at[q] = static_cast<u8>(Ground::Dirt);
            }
        }
    }
    const auto liesOn = [&](i32 x, i32 y, u32 q) { return lies[static_cast<u32>((y - y0 + 1) * wide + x - x0 + 1) * 4 + q]; };
    // Dust and crumbs lie along the walls of a dungeon, grass comes up along those of a street, and rain keeps the earth bare under a wall
    // on a meadow. Rooms are swept
    const auto gathersOn = [&](i32 x, i32 y, u32 q) {
        const u8 own = liesOn(x, y, q);
        if (own >= SeamGround::kBeyond) return SeamGround::kNone;
        if (m_plan.inside) return SeamGround::kCrumbs;
        const i32 dx = q & 1 ? 1 : -1, dy = q & 2 ? 1 : -1;
        if (houseAt(x, y) || (thinAt(x, y) && (houseAt(x + dx, y) || houseAt(x, y + dy) || houseAt(x + dx, y + dy)))) return SeamGround::kNone;
        if (m_plan.around != Ground::Grass) return m_plan.around < Ground::Water ? static_cast<u8>(m_plan.around) : SeamGround::kNone;
        return static_cast<u8>(own == static_cast<u8>(Ground::Grass) ? Ground::Dirt : Ground::Grass);
    };
    const auto slantsOn = [&](i32 x, i32 y, u32 q) { return thinAt(x, y) && joinsAtCorner(x, y, q & 1 ? 1 : -1, q & 2 ? 1 : -1); };
    const SeamGround seams{liesOn, gathersOn, thinAt, slantsOn};
    Array<SeamPiece> pieces;
    // The ground of a cell as it is seen
    const auto pave = [&](i32 x, i32 y, u32 arms = 16) {
        pieces.clear();
        seamCell(x, y, m_relief, arms, seams, pieces);
        for (const SeamPiece& piece : pieces) {
            render::MaterialId of[3];
            for (u32 i = 0; i < 3; ++i) of[i] = piece.ground[i] == SeamGround::kNone ? render::kInvalidId : piece.ground[i] == SeamGround::kCrumbs ? m_kit->crumbs() : m_kit->ground(static_cast<Ground>(piece.ground[i]), static_cast<Ground>(piece.ground[i]) == Ground::Flags ? m_plan.floors : 0, m_plan.seed);
            u32 laid = 0, loose = 0, kinds = 0; // (what has been laid ends neatly at what else has been)
            for (u32 i = 0; i < 3; ++i) (seamLaid(piece.ground[i]) ? laid : loose) |= piece.ground[i] == SeamGround::kNone ? 0u : 1u << i, kinds |= piece.ground[i] == SeamGround::kNone ? 0u : seamRank(static_cast<Ground>(piece.ground[i])) << 4 * i;
            parts.seam(piece.seam() ? m_kit->seam(of, kinds, laid, loose ? 1.3f : 0.0f) : of[0], piece);
        }
    };
    // Walls: their faces, with what the years did to them
    WallSkin skin;
    const auto faceOn = [&](u32 cell, const WallFace& face) {
        const WallMake make = wallMake(cell, m_plan.seed);
        const render::MaterialId material = wallOf(cell);
        skin.clear(), wallFace(face, make, m_plan.seed, skin);
        const bool hard = make.kind == WallMake::Kind::Stone;
        const render::MaterialId of[3] = {material, m_kit->grime(make.kind != WallMake::Kind::Timber, m_plan.inside, m_plan.around, m_plan.seed), render::kInvalidId};
        parts.skin(material, make.kind == WallMake::Kind::Plain ? material : m_kit->seam(of, 13u | 14u << 4, hard ? 1u : 0u), skin, face.normal);
    };
    // The stones on top of a wall that has no roof: no two as high as each other, and here and there one is missing. from: on its top
    const auto cope = [&](Vec3 from, Vec3 way, f32 far, u32 luck) {
        const Vec3 side = Vec3{-way.z, 0, way.x} * (kThin + 0.035f), up{0, 1, 0};
        const render::MaterialId stone = m_kit->library.material("StoneCut");
        const u32 count = max(static_cast<u32>(far / 0.62f + 0.5f), 1u);
        f32 at = 0.0f;
        for (u32 i = 0; i < count; ++i) {
            const u32 own = models::mixLuck(luck, i);
            const f32 to = i + 1 == count ? far : far * (static_cast<f32>(i + 1) + 0.36f * (static_cast<f32>(own % 100) * 0.01f - 0.5f)) / static_cast<f32>(count);
            const Vec3 a = from + way * at, b = from + way * to;
            at = to;
            if (own / 128 % 17 == 0) continue;
            const f32 high = 0.09f + 0.0006f * static_cast<f32>(own / 64 % 100), tilt = 0.0003f * static_cast<f32>(own / 8192 % 100) - 0.015f;
            const Vec3 ha = up * (high + tilt), hb = up * (high - tilt), low = up * -0.02f;
            parts.quad(stone, a - side + ha, b - side + hb, b + side + hb, a + side + ha, up);
            parts.quad(stone, a - side + low, b - side + low, b - side + hb, a - side + ha, normalize(-side)), parts.quad(stone, a + side + low, b + side + low, b + side + hb, a + side + ha, normalize(side));
            parts.quad(stone, a - side + low, a + side + low, a + side + ha, a - side + ha, -way), parts.quad(stone, b - side + low, b + side + low, b + side + hb, b - side + hb, way);
        }
    };
    const u32 torched = placeCell("wall_torch");
    for (i32 y = y0; y < y1; ++y) {
        i32 run = -1; // of solid walls along x: one collider
        f32 runs = 0.0f; // how high the ground is under it
        for (i32 x = x0; x <= x1; ++x) {
            const u32 cell = x < x1 ? m_plan.at(x, y) : 0;
            const What what = x < x1 ? whatIs(cell) : What::Nothing;
            const bool block = what == What::Wall && (m_plan.inside || solid(placeCellName(cell)));
            if (run >= 0 && m_plan.inside && hilly && !block) { // from below all floors to above all ceilings
                collide({static_cast<f32>(run) * kCell, m_relief.low() - 1.0f, static_cast<f32>(y) * kCell}, {static_cast<f32>(x) * kCell, m_relief.high() + high, static_cast<f32>(y + 1) * kCell}), run = -1;
            } else if (run >= 0 && (!block || (hilly && !m_plan.inside && m_relief.floor(x, y) != runs))) collide({static_cast<f32>(run) * kCell, runs - (hilly ? 2.5f : 0.0f), static_cast<f32>(y) * kCell}, {static_cast<f32>(x) * kCell, runs + high, static_cast<f32>(y + 1) * kCell}), run = -1;
            if (x == x1 || (what == What::Nothing && m_plan.inside)) continue; // under the sky the land goes on where there is nothing
            const f32 l = static_cast<f32>(x) * kCell, t = static_cast<f32>(y) * kCell, r = l + kCell, b = t + kCell;
            // Walls stand on the level of their cell, whichever way the ground beside them goes
            const f32 base = hilly ? m_relief.floor(x, y) : 0.0f;
            const Vec3 middle = block || what == What::Wall ? Vec3{l + 0.5f * kCell, base, t + 0.5f * kCell} : at(x, y);
            if (block) {
                if (run < 0) run = x, runs = base;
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
                    if (hilly) bed(x, y, render::kInvalidId, true, true);
                    pave(x, y);
                    if (!sides || m_engine->headless()) continue;
                    const u32 luck = luckOf(x, y, 7);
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
                f32 foot = 0.0f, top = base + high + (m_plan.inside ? 0.0f : kWallAbove);
                if (hilly && m_plan.inside) { // from the lowest floor beside it up to the highest ceiling, whatever its own level is
                    foot = 1e6f, top = -1e6f;
                    for (u32 k = 0; k < 4; ++k) {
                        const i32 nx = x + kAround[k][0], ny = y + kAround[k][1];
                        if (!(sides >> k & 1)) continue;
                        for (u32 c = 0; c < 4; ++c) foot = min(foot, m_relief.corner(nx, ny, c));
                        foot = min(foot, m_relief.floor(nx, ny)), top = max(top, ceiling(nx, ny));
                    }
                    foot -= 0.3f;
                } else if (hilly) { // it goes down to the lowest ground beside it, and is seen above a lower piece of itself
                    bed(x, y, render::kInvalidId, true, true);
                    foot = base;
                    for (u32 k = 0; k < 4; ++k) {
                        foot = min(foot, min(m_relief.corner(x, y, k), m_relief.floor(x + kAround[k][0], y + kAround[k][1])));
                        if (m_relief.floor(x + kAround[k][0], y + kAround[k][1]) < base) sides |= 1u << k;
                    }
                    foot -= 0.3f;
                }
                if (sides & 16) parts.box(material, {l, foot, t}, {r, top, b}, 16);
                for (u32 k = 0; k < 4; ++k) {
                    if (!(sides >> k & 1)) continue;
                    const i32 fx = x + kAround[k][0], fy = y + kAround[k][1]; // the cell before it
                    const Vec3 way{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])}, right = Vec3{-way.z, 0, way.x} * (0.5f * kCell), rim = Vec3{middle.x, foot, middle.z} + way * (0.5f * kCell);
                    WallFace face{rim - right, rim + right, way, top, hilly ? max(m_relief.floor(fx, fy), foot) : base};
                    for (u32 e = 0; e < 2; ++e) {
                        const i32 ex = e ? -kAround[k][1] : kAround[k][1], ey = e ? kAround[k][0] : -kAround[k][0]; // the way to that end
                        const u32 next = m_plan.at(x + ex, y + ey);
                        if (sides >> (e ? (k + 1) % 4 : (k + 3) % 4) & 1) face.ends[e] = WallFace::End::Outer;
                        else if (const What ahead = whatIs(m_plan.at(fx + ex, fy + ey)); ahead == What::Wall || (ahead == What::Nothing && m_plan.inside)) face.ends[e] = WallFace::End::Inner;
                        else if (next != cell || hilly) face.ends[e] = WallFace::End::Stops;
                        // The corner itself: the three cells around it that are not this one
                        const u32 at = e ? (k + 1) % 4 : k; // of this cell, as Relief counts them
                        face.feet[e] = hilly ? max(m_relief.corner(fx, fy, e ? (at + 1) % 4 : (at + 3) % 4), max(m_relief.corner(x + ex, y + ey, e ? (at + 3) % 4 : (at + 1) % 4), m_relief.corner(fx + ex, fy + ey, (at + 2) % 4))) : base;
                    }
                    faceOn(cell, face);
                }
                for (i32 dx = -1; dx <= 1 && !m_plan.inside; dx += 2) { // two that touch at a corner: a pillar over it, from one to the other
                    const bool next = joinsAtCorner(x, y, dx, 1);
                    if (!next || !solid(placeCellName(m_plan.at(x + dx, y + 1)))) continue;
                    const f32 other = m_relief.floor(x + dx, y + 1), low = min(base, other) - (hilly ? 0.3f : 0.0f);
                    slantwise(material, {middle.x + 0.5f * kCell * static_cast<f32>(dx), low, middle.z + 0.5f * kCell}, dx, 1, max(base, other) - low + high + kWallAbove, true);
                }
                if (cell == torched) torchOn(x, y, 0.5f * kCell);
                continue;
            }
            if (m_plan.inside) {
                const f32 over = ceiling(x, y);
                parts.flat(m_kit->wall(placeCell("rock"), 0, m_plan.seed + 1), l, t, r, b, over, false);
                for (u32 k = 0; k < 4 && hilly; ++k) { // where the one beside it is lower, rock or the wall over a door comes down to that
                    const i32 nx = x + kAround[k][0], ny = y + kAround[k][1];
                    const What beside = whatIs(m_plan.at(nx, ny));
                    if (beside == What::Wall || beside == What::Nothing || ceiling(nx, ny) > over - 0.01f) continue;
                    const Vec3 way{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])}, side = Vec3{-way.z, 0, way.x} * (0.5f * kCell);
                    const Vec3 rim = Vec3{l + 0.5f * kCell, over, t + 0.5f * kCell} + way * (0.5f * kCell), down{0, over - ceiling(nx, ny), 0};
                    u32 of = placeCell("rock");
                    if (beside == What::Door) { // (of the wall that the door is in)
                        for (i32 to = -1; to <= 1; to += 2) {
                            if (const u32 one = m_plan.at(nx + to * kAround[k][1], ny + to * kAround[k][0]); whatIs(one) == What::Wall) of = one;
                        }
                    }
                    parts.quad(wallOf(of), rim - side, rim + side, rim + side - down, rim - side - down, -way);
                }
            }
            if (what == What::Wall) {
                // A house: thin walls that join their neighbors, on the ground of both sides
                const render::MaterialId material = wallOf(cell);
                if (hilly) bed(x, y, render::kInvalidId, true, true);
                const auto joins = [&](i32 ax, i32 ay, u32 along) { const What w = whatIs(m_plan.at(ax, ay)); return w == What::Wall || w == What::Door || gapOn(ax, ay) == along || (arch(placeCellName(m_plan.at(ax, ay))) && wayAlongX(ax, ay) == (along == 2)); }; // (over a gap the wall goes on, and it goes up to an arch)
                const bool n = joins(x, y - 1, 2), e = joins(x + 1, y, 1), s = joins(x, y + 1, 2), w = joins(x - 1, y, 1);
                pave(x, y, (n ? 1u : 0u) | (e ? 2u : 0u) | (s ? 4u : 0u) | (w ? 8u : 0u));
                const auto piece = [&](Vec3 low, Vec3 up) { parts.box(material, low, up, 16), collide(low, up); };
                const bool arms[4] = {n, e, s, w};
                const auto roomAt = [&](i32 dx, i32 dy) { return houseAt(x + dx, y + dy) != 0; };
                for (u32 k = 0; k < 4; ++k) {
                    const u32 to = (k + 1) % 4, back = (k + 3) % 4; // clockwise, and the other way
                    const auto toward = [&](u32 i) { return Vec3{static_cast<f32>(kAround[i][0]), 0, static_cast<f32>(kAround[i][1])}; };
                    const Vec3 way = toward(k), right = toward(to);
                    if (!arms[k]) { // the whole side of the wall, as far as it goes on both ways
                        WallFace face{middle + way * kThin - right * (arms[back] ? 0.5f * kCell : kThin), middle + way * kThin + right * (arms[to] ? 0.5f * kCell : kThin), way, base + high, base};
                        face.ends[0] = arms[back] ? WallFace::End::On : WallFace::End::Outer, face.ends[1] = arms[to] ? WallFace::End::On : WallFace::End::Outer;
                        face.feet[0] = face.feet[1] = base, face.swept = roomAt(kAround[k][0], kAround[k][1]);
                        faceOn(cell, face);
                        // Posts stand where boards meet
                        if (!arms[to] && StringView(placeCellName(cell)) == "timber_wall") {
                            const Vec3 post = middle + (way + right) * (kThin - 0.09f);
                            parts.box(m_kit->library.material("WoodDark"), post - Vec3{0.115f, 0, 0.115f}, post + Vec3{0.115f, high, 0.115f}, 0x1F);
                        }
                        continue;
                    }
                    if (arms[to]) { // they meet in a corner that is turned toward whoever looks
                        const Vec3 corner = middle + (way + right) * kThin;
                        const bool swept = roomAt(kAround[k][0] + kAround[to][0], kAround[k][1] + kAround[to][1]);
                        WallFace one{corner, corner + way * (0.5f * kCell - kThin), right, base + high, base}, other{corner, corner + right * (0.5f * kCell - kThin), way, base + high, base};
                        one.ends[0] = other.ends[0] = WallFace::End::Inner, one.swept = other.swept = swept;
                        faceOn(cell, one), faceOn(cell, other);
                    }
                    // And its end, where nothing as high and as thick goes on
                    const i32 nx = x + kAround[k][0], ny = y + kAround[k][1];
                    if (whatIs(m_plan.at(nx, ny)) == What::Door || (thinAt(nx, ny) && (!hilly || m_relief.floor(nx, ny) == base))) continue;
                    const Vec3 rim = middle + way * (0.5f * kCell), side = right * kThin, up{0, high, 0};
                    parts.quad(material, rim - side, rim + side, rim + side + up, rim - side + up, way);
                }
                piece({w ? l : middle.x - kThin, base, middle.z - kThin}, {e ? r : middle.x + kThin, base + high, middle.z + kThin});
                if (n) piece({middle.x - kThin, base, t}, {middle.x + kThin, base + high, middle.z - kThin});
                if (s) piece({middle.x - kThin, base, middle.z + kThin}, {middle.x + kThin, base + high, b});
                bool bare = wallMake(cell, m_plan.seed).kind == WallMake::Kind::Stone && !m_engine->headless(); // of a town, and not of a house
                for (i32 i = 0; i < 9 && bare; ++i) bare = houseAt(x + i % 3 - 1, y + i / 3 - 1) == 0;
                if (bare) {
                    const Vec3 top = middle + Vec3{0, high, 0};
                    const bool across = e || w;
                    if (across) cope(top - Vec3{w ? 0.5f * kCell : kThin, 0, 0}, {1, 0, 0}, (w ? 0.5f * kCell : kThin) + (e ? 0.5f * kCell : kThin), luckOf(x, y, 51));
                    const f32 off = across ? kThin + 0.035f : 0.0f; // (from the stones along the other way)
                    if (n) cope(top - Vec3{0, 0, 0.5f * kCell}, {0, 0, 1}, 0.5f * kCell - off, luckOf(x, y, 52));
                    if (s) cope(top + Vec3{0, 0, off}, {0, 0, 1}, 0.5f * kCell - off, luckOf(x, y, 53));
                }
                // Where the wall goes on slantwise, half of the way to the next piece of it. That one makes the other half
                bool slants = false;
                for (u32 q = 0; q < 4; ++q) {
                    const i32 dx = q & 1 ? 1 : -1, dy = q & 2 ? 1 : -1;
                    if (!joinsAtCorner(x, y, dx, dy)) continue;
                    slants = true;
                    slantwise(material, middle, dx, dy, high);
                    const Vec3 along = normalize(Vec3{static_cast<f32>(dx), 0, static_cast<f32>(dy)}), side{-along.z, 0, along.x};
                    for (f32 to = -1.0f; to < 2.0f; to += 2.0f) {
                        const Vec3 near = middle + side * (to * kThin);
                        WallFace face{near, near + along * (0.5f * kCell * 1.41421356f), side * to, base + high, base};
                        const bool besideX = side.x * to * static_cast<f32>(dx) > 0.0f; // the cell that it looks at
                        face.swept = besideX ? roomAt(dx, 0) : roomAt(0, dy);
                        faceOn(cell, face);
                    }
                    if (bare) cope(middle + Vec3{0, high, 0}, normalize(Vec3{static_cast<f32>(dx), 0, static_cast<f32>(dy)}), 0.5f * kCell * 1.41421356f, luckOf(x, y, 54 + q));
                }
                if (cell == torched) torchOn(x, y, kThin);
                // A window, where a wall has a room of a house on one side and the open on the other: not between two rooms, and
                // not in a wall that stands alone. All windows of a house are of one make and one color: see findHouses()
                const u32 one = (w && e && !n && !s) ? houseAt(x, y - 1) : (n && s && !w && !e) ? houseAt(x - 1, y) : 0u, other = (w && e && !n && !s) ? houseAt(x, y + 1) : (n && s && !w && !e) ? houseAt(x + 1, y) : 0u;
                if (const StringView name = placeCellName(cell); (one != 0) != (other != 0) && !slants && name != "glass_wall" && name != "crystal_wall" && name != "wall_torch" && luckOf(x, y) % 5 < 2) {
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
                const bool sea = openSea() && ground == Ground::Water && StringView(placeCellName(cell)) != "tar_pool";
                const bool wet = ground == Ground::Water && !sea && StringView(placeCellName(cell)) != "tar_pool"; // water with a bed under it
                const f32 deep = ground == Ground::Ice ? -0.03f : ground == Ground::Pit ? -2.5f : sea ? kSeaBed : wet ? kPondBed : -0.22f; // (a quay goes down to the ground)
                if (hilly) bed(x, y, render::kInvalidId, true, true);
                if (sea) parts.flat(m_kit->ground(Ground::Sand, 0, m_plan.seed), l, t, r, b, kSeaBed); // the water over it is one: see build()
                else if (wet) pondSurface(m_plan, x, y, middle.y + kPondLevel, m_plan.inside ? 0.0f : 0.28f, waters);
                else parts.flat(StringView(placeCellName(cell)) == "tar_pool" ? m_kit->plain(0x0B0A08, 0.16f) : m_kit->ground(ground, 0, m_plan.seed), l, t, r, b, middle.y + deep);
                const render::MaterialId mud = wet ? m_kit->ground(m_plan.inside ? Ground::Cave : solidRim(cell) ? Ground::Paving : Ground::Soil, 0, m_plan.seed) : render::kInvalidId;
                bool flat = wet; // its bed
                // Water in open ground is a pond with soft banks; beside what somebody has laid it has a wall of stone
                const bool pond = !m_plan.inside && ground == Ground::Water && !solidRim(m_plan.at(x, y));
                if (pond) {
                    PondBank bank;
                    pondBank(m_plan, x, y, bank);
                    flat = bank.indices.empty();
                    Ground shore = Ground::Count;
                    for (i32 i = 0; i < 9 && shore == Ground::Count; ++i) { // of the land that is nearest: straight on first
                        constexpr i32 kNear[9][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, 0}};
                        const i32 nx = x + kNear[i][0], ny = y + kNear[i][1];
                        if (shoreAt(m_plan, nx, ny) == Shore::Soft) shore = groundAt(nx, ny);
                    }
                    if (shore >= Ground::Water && !flat) flat = true, bank.indices.clear();
                    if (!flat) {
                        parts.bank(m_kit->ground(shore, 0, m_plan.seed), mud, bank, middle.y);
                        // A few stones lie along it
                        for (u32 i = 0; i < 5 && !m_engine->headless(); ++i) {
                            const u32 own = models::mixLuck(luckOf(x, y, 31), i);
                            const Vec3 spot = bank.at[own % bank.at.size()];
                            if (spot.y > -0.08f || spot.y < kPondLevel - 0.12f) continue;
                            const f32 size = 0.3f + 0.004f * static_cast<f32>(own / 131 % 100);
                            section.entities.push(m_kit->library.place("Rocks/Stone", own, Transform{spot + Vec3{0, middle.y - 0.03f, 0}, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(own / 7 % 628) * 0.01f), Vec3{size}}, {.collides = false}));
                        }
                    }
                }
                if (flat) parts.flat(mud, l, t, r, b, middle.y + deep);
                for (u32 k = 0; k < 4; ++k) {
                    const u32 beside = m_plan.at(x + kAround[k][0], y + kAround[k][1]);
                    if (!m_plan.inside && m_plan.around == ground && whatIs(beside) == What::Nothing) continue; // it goes on
                    if (groundOf(beside) == ground && whatIs(beside) == What::Hazard) continue;
                    const Vec3 way{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])}, side{-way.z, 0, way.x}, rim = middle + way * (kCell * 0.5f);
                    if (pond && shoreAt(m_plan, x + kAround[k][0], y + kAround[k][1]) != Shore::Hard) continue;
                    if (!m_plan.inside && ground == Ground::Water) { // the stones along its edge
                        const Vec3 one = rim - side * 1.5f - way * 0.28f, other = rim + side * 1.5f + way * 0.04f;
                        parts.box(m_kit->library.material("StoneCut"), min(one, other) + Vec3{0, deep, 0}, max(one, other) + Vec3{0, solidRim(m_plan.at(x, y)) ? 0.22f : 0.05f, 0}, 0x1F);
                        continue;
                    }
                    const Vec3 one = rim - side * 1.5f, other = rim + side * 1.5f, down{0, deep, 0};
                    if (wet) { // dry stone above, and below it where the water has reached: dark, and it shines
                        const Vec3 line{0, kPondLevel + 0.09f, 0};
                        parts.quad(m_kit->ground(Ground::Cave, 0, m_plan.seed), one, other, other + line, one + line, -way);
                        parts.quad(m_kit->wetStone(), one + line, other + line, other + down, one + down, -way);
                        continue;
                    }
                    parts.quad(m_kit->ground(Ground::Soil, 0, m_plan.seed), one, other, other + down, one + down, -way);
                }
                collide({l + 0.1f, middle.y, t + 0.1f}, {r - 0.1f, middle.y + 3.0f, b - 0.1f}, kBarrierLayer);
                if (ground == Ground::Lava && chanceAt(x, y, 3) % 4 == 0) {
                    LightSource light;
                    light.light.color = {1, 0.4f, 0.12f, 1}, light.light.range = 7.0f, light.light.intensity = 260.0f, light.light.castShadows = false;
                    section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + Vec3{0, 0.8f, 0})}, light));
                }
                continue;
            }
            if (hilly) bed(x, y, render::kInvalidId, true, true);
            pave(x, y);
            // A gap in the wall of a house is as high as a door. Above it the wall goes on, as it is beside the gap
            if (const u32 gap = gapOn(x, y)) {
                constexpr f32 kGap = 2.3f;
                u32 beside = placeCell("timber_wall");
                for (i32 far = 1; far <= 2 * kGapMost; ++far) { // the nearest one
                    const i32 off = far % 2 ? far / 2 + 1 : -far / 2;
                    if (const u32 one = m_plan.at(gap == 1 ? x + off : x, gap == 2 ? y + off : y); whatIs(one) == What::Wall) {
                        beside = one;
                        break;
                    }
                }
                const bool thick = solid(placeCellName(beside));
                const f32 half = thick ? 0.5f * kCell : kThin;
                const Vec3 low{gap == 1 ? l : middle.x - half, middle.y + kGap, gap == 2 ? t : middle.z - half}, up{gap == 1 ? r : middle.x + half, middle.y + high + (thick ? kWallAbove : 0.0f), gap == 2 ? b : middle.z + half};
                parts.box(wallOf(beside), low, up, 0x3F), collide(low, up);
            }
            if (what == What::Door) addDoor(section, x, y);
            else if (what != What::Floor && what != What::Nothing) addThing(section, x, y);
            // Torches along the walls of a dungeon, not too near to each other, and over what is low enough to have one over it
            const auto below = [&] {
                const StringView name = placeCellName(cell);
                if (what == What::Ornament) return !arch(name) && name != "stairs_up" && name != "cobwebs" && name != "support";
                if (what != What::Thing || name == "weapon_rack") return what == What::Floor;
                if (const i32 kind = brokenAs(cell); kind >= 0) return m_things->boundsOf(static_cast<medieval::Kind>(kind), luckOf(x, y)).max.y < 1.3f;
                return standsHigh(x, y, middle) < 1.3f;
            };
            if (m_plan.inside && x % 4 == static_cast<i32>(m_plan.seed % 4) && y % 3 == static_cast<i32>(m_plan.seed / 4 % 3) && below()) {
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
    // Ceilings that are lower than the highest one stop heads, arrows and the camera where they are seen
    for (i32 y = y0; y < y1 && hilly && m_plan.inside; ++y) {
        const f32 roof = m_relief.high() + high;
        const auto over = [&](i32 x) { const What what = x < x1 ? whatIs(m_plan.at(x, y)) : What::Nothing; return what == What::Wall || what == What::Nothing ? roof : ceiling(x, y); };
        for (i32 x = x0; x < x1;) {
            i32 to = x + 1;
            while (to < x1 && over(to) == over(x)) ++to;
            if (over(x) < roof - 0.01f) collide({static_cast<f32>(x) * kCell, over(x), static_cast<f32>(y) * kCell}, {static_cast<f32>(to) * kCell, roof + 0.5f, static_cast<f32>(y + 1) * kCell});
            x = to;
        }
    }
    if (!stood.empty()) {
        section.ground = makeUnique<physics::TriangleMeshData>();
        if (section.ground->build(stood, standing)) section.entities.push(world.create(LocalTransform{}, Collider{physics::Shape::makeTriangleMesh(*section.ground), {}, {}, false}));
    }
    section.entities.push(parts.show(*m_engine, m_meshes));
    if (!waters.indices.empty() && !m_engine->headless()) {
        MeshRenderer shown;
        shown.mesh = m_engine->scene().addMesh(waters, "Water"), shown.castShadows = false;
        shown.materials.push(m_kit->water(m_plan.inside ? PlaceKit::Water::Cave : PlaceKit::Water::Pond));
        m_meshes.push(shown.mesh);
        section.entities.push(world.create(LocalTransform{}, move(shown)));
    }
}

// Where a leaf hangs: on its hinges at one side of the opening, turned as far as it is open
Transform Place::hung(const Door& door, u32 side) const {
    const f32 m = side ? 1.0f : -1.0f, out = door.across ? -1.0f : 1.0f;
    const Vec3 hinge = door.across ? Vec3{0, 0, m} : Vec3{m, 0, 0};
    return {at(door.x, door.y) + hinge, Quat::fromAxisAngle({0, 1, 0}, (door.across ? -kHalfPi : 0.0f) + out * m * door.side * 1.5f * door.open), Vec3{1.0f}};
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
        constexpr f32 kFaces[] = {-1.0f, 1.0f};
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, across ? -kHalfPi : 0.0f);
        const auto put = [&](const char* model, const Transform& at, Entity parent = {}, u32 version = 0) { return m_kit->library.place(model, luck, at, {.version = version, .collides = false, .parent = parent}); };
        section.entities.push(put("Buildings/DoorFrame", Transform{middle, turn, Vec3{1.0f}}, {}, look.frame));
        if (name == "gate" || name == "portcullis") {
            door.rises = name == "portcullis";
            door.gate = put(kind, Transform{middle, turn, Vec3{1.0f}});
            section.entities.push(door.gate);
        } else {
            // And narrow stops at its frame and on its sill, where the leaves hang and where they end over the floor
            const render::MaterialId stop = m_kit->library.material(name == "iron_door" ? "Iron" : "WoodDark");
            Parts rim;
            for (const f32 face : kFaces) {
                const f32 near = min(0.03f * face, 0.055f * face), far = max(0.03f * face, 0.055f * face);
                for (const f32 at : kFaces) rim.box(stop, middle + min(turned({at, 0, near}), turned({at * 0.95f, 2.32f, far})), middle + max(turned({at, 0, near}), turned({at * 0.95f, 2.32f, far})));
                rim.box(stop, middle + min(turned({-1.0f, 2.25f, near}), turned({1.0f, 2.32f, far})), middle + max(turned({-1.0f, 2.25f, near}), turned({1.0f, 2.32f, far})));
            }
            rim.box(stop, middle + turned({-1.0f, 0, -0.06f}), middle + turned({1.0f, 0.028f, 0.06f}));
            section.entities.push(rim.show(*m_engine, m_meshes));
            for (u32 side = 0; side < 2; ++side) { // the second is the first, turned around
                door.leaf[side] = world.create(LocalTransform{hung(door, side)}); // at once: a part of a place may be made anew at any time
                put(kind, Transform{{}, Quat::fromAxisAngle({0, 1, 0}, side ? kPi : 0.0f), Vec3{1.0f}}, door.leaf[side]);
                // A strip along its free edge covers the slit between the two, one from inside and one from outside: no daylight
                // shines through a door that is shut
                Parts strip;
                const f32 to = side ? -1.0f : 1.0f; // where the free edge is
                strip.box(stop, {min(0.955f * to, 1.012f * to), 0.02f, side ? -0.05f : 0.028f}, {max(0.955f * to, 1.012f * to), 2.32f, side ? -0.028f : 0.05f});
                ecs::setParent(world, strip.show(*m_engine, m_meshes), door.leaf[side]);
                section.entities.push(door.leaf[side]);
            }
        }
    }
    const bool locked = door.locked;
    m_doors.push(move(door));
    if (locked) lock(static_cast<u32>(x), static_cast<u32>(y), true);
}

u32 Place::luckOf(i32 x, i32 y, u32 more) const { return chanceAt(x + m_plan.east, y + m_plan.south, m_plan.seed + more); }
u32 Place::luckOf(u32 cell, u32 more) const {
    return m_plan.grows() ? luckOf(static_cast<i32>(cell % m_plan.width), static_cast<i32>(cell / m_plan.width), more) : models::mixLuck(m_plan.seed, cell + more);
}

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

// Out in an eyeblink, there for a second, and then halfway back: whoever comes later sees what was here, and walks over it
static f32 spikesOut(f32 age) {
    constexpr f32 kRest = 0.42f;
    if (age < 0.09f) return 1.0f - (1.0f - age / 0.09f) * (1.0f - age / 0.09f);
    return lerp(1.0f, kRest, smoothstep(1.1f, 1.8f, age));
}
f32 Place::spikes(i32 x, i32 y) const {
    for (const Spikes& one : m_spikes) {
        if (one.x == x && one.y == y) return spikesOut(one.age);
    }
    return -1.0f;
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

Transform Place::leafOf(i32 x, i32 y, u32 side) const {
    for (const Door& door : m_doors) {
        if (door.x != x || door.y != y) continue;
        Transform leaf = hung(door, side);
        if (side) leaf.rotation = leaf.rotation * Quat::fromAxisAngle({0, 1, 0}, kPi); // the second is the first, turned around
        return leaf;
    }
    return {};
}

f32 Place::floorAt(Vec3 place, f32 radius) const {
    if (const u32 home = m_homes.at(place); home != models::Houses::kNone) return m_homes.floorAt(home, {place.x, max(place.y, m_relief.at(place.x, place.z)), place.z});
    const i32 x = static_cast<i32>(floor(place.x / kCell)), y = static_cast<i32>(floor(place.z / kCell));
    const f32 ground = m_relief.at(place.x, place.z, radius);
    if (StringView(placeCellName(m_plan.at(x, y))) != "stairs_up") return ground;
    f32 yaw = 0.0f;
    backed(x, y, yaw);
    const Vec3 on = Quat::fromAxisAngle({0, 1, 0}, -yaw).rotate(place - at(x, y));
    if (abs(on.x) > 1.2f + radius) return ground;
    // The highest step under any part of them
    const f32 step = floor((kStepFront - (on.z - radius)) / kStepDeep);
    return ground + (step < 0.0f ? 0.0f : kStepHigh * (min(step, static_cast<f32>(kSteps - 1)) + 1.0f));
}

// A door that is only seen, and nobody opens: on the face of a wall, with its frame. at: the middle of its sill
void Place::shutDoor(Section& section, i32 x, i32 y, Vec3 at, const Quat& turn) {
    if (m_engine->headless()) return;
    const Look look = lookAt(x, y);
    const Vec3 sill = at + turn.rotate({0, 0, 0.03f});
    section.entities.push(m_kit->library.place("Buildings/DoorFrame", look.luck, Transform{sill, turn, Vec3{1.0f}}, {.version = look.frame, .collides = false}));
    for (u32 side = 0; side < 2; ++side) section.entities.push(m_kit->library.place("Buildings/Door", look.luck, Transform{sill + turn.rotate({side ? 1.0f : -1.0f, 0, 0.02f}), turn * Quat::fromAxisAngle({0, 1, 0}, side ? kPi : 0.0f), Vec3{1.0f}}, {.collides = false}));
}

void Place::addThing(Section& section, i32 x, i32 y) {
    const u32 cell = m_plan.at(x, y);
    const StringView name = placeCellName(cell);
    const Vec3 middle = at(x, y);
    ecs::World& world = m_engine->world();
    const u32 luck = name == "pillar" ? models::mixLuck(m_plan.seed, 0x9111A3u) : luckOf(x, y); // (those of one place are a set)
    // With its back to a wall, if there is one
    f32 yaw = 0.0f;
    const bool backed = this->backed(x, y, yaw);
    const Vec3 back = backed ? Vec3{-sin(yaw), 0, -cos(yaw)} : Vec3{};
    const bool passes = whatIs(cell) == What::Ornament;
    if (arch(name) || (name == "support" && m_plan.inside)) yaw = wayAlongX(x, y) ? kHalfPi : 0.0f; // (props of a passage: people go through between them)
    if (name == "cart" || name == "wagon" || name == "wheelbarrow" || name == "haystack" || name == "trough" || name == "sacks" || name == "signpost" || name == "beehives") yaw = kHalfPi * static_cast<f32>(luck / 5 % 4) + 0.012f * static_cast<f32>(luck / 23 % 40) - 0.24f; // as somebody left it
    if ((name == "notice_board" && !backed) || name == "market_stall") { // its papers look to where people pass, and so do wares
        i32 best = -1;
        constexpr u32 kFirst[] = {2, 1, 3, 0};
        for (const u32 k : kFirst) {
            const u32 beside = m_plan.at(x + kAround[k][0], y + kAround[k][1]);
            if (const i32 good = walkable(beside) ? laid(beside) ? 2 : 1 : 0; good > best) best = good, yaw = atan2(static_cast<f32>(kAround[k][0]), static_cast<f32>(kAround[k][1]));
        }
    }
    if (name == "rail" || name == "minecart" || name == "bridge") yaw = walkable(m_plan.at(x - 1, y)) && walkable(m_plan.at(x + 1, y)) && !(walkable(m_plan.at(x, y - 1)) && walkable(m_plan.at(x, y + 1))) ? kHalfPi : 0.0f;
    const auto collide = [&](Vec3 half) {
        if (m_planning) return; // (a plan of it: it has no body)
        Collider body{physics::Shape::makeBox(half), {}, {}, false};
        body.filter.layers = models::ModelLibrary::kYieldingLayer; // (a trunk or a post: the camera passes it, and sees through it)
        section.entities.push(world.create(LocalTransform{Transform{middle + Vec3{0, half.y, 0}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}}, body));
    };
    const auto light = [&](Vec3 at, Vec3 color, f32 nits, f32 range) {
        if (m_planning) return;
        LightSource lamp;
        lamp.light.color = {color.x, color.y, color.z, 1}, lamp.light.range = range, lamp.light.intensity = nits, lamp.light.castShadows = false;
        section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + at)}, lamp));
    };
    const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
    const f32 behind = backed ? faceOf(x, y, yaw) : 0.0f; // from the middle to the face of the wall behind it

    if (hidden(cell)) {
        // Trees that stand close at its edge, half in the fog: behind the first rows nobody sees any. They are those that a tree
        // of this place on this cell would be, so that nothing changes where the cell opens and there is one. In a country
        // without trees nothing stands in the first row, where it would be missed, and dark shapes further in
        const u32 deep = mistAt(x, y);
        if (!m_planning && deep) section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + Vec3{0, 2.5f, 0})}, [&] {
            Collider stop{physics::Shape::makeBox({kCell * 0.5f, 2.5f, kCell * 0.5f}), {}, {}, false};
            stop.filter.layers = kBarrierLayer;
            return stop;
        }()));
        const u32 often = m_woodSeen ? (deep == 1 ? 55u : 80u) : deep == 1 ? 0u : deep == 2 ? 30u : 45u;
        if (m_plan.inside || !deep || luck / 7 % 100 >= often) return;
        const bool was = m_planning;
        m_plan.set(static_cast<u32>(x), static_cast<u32>(y), m_wood), m_planning = true; // (without bodies of their own)
        addThing(section, x, y);
        m_plan.set(static_cast<u32>(x), static_cast<u32>(y), cell), m_planning = was;
        return;
    }
    if (name == "shrubs" || name == "cactus" || name == "reeds" || name == "drift") {
        if (!m_planning) {
            Collider stop{physics::Shape::makeBox({1.35f, 1.5f, 1.35f}), {}, {}, false};
            stop.filter.layers = kBarrierLayer;
            section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + Vec3{0, 1.5f, 0})}, stop));
        }
        const bool sand = groundOn(x, y) == Ground::Sand;
        if (name == "drift") {
            PondBank heap;
            driftBank(m_plan, x, y, heap);
            Parts made;
            made.bank(m_kit->ground(sand ? Ground::Sand : Ground::Snow, 0, m_plan.seed), render::kInvalidId, heap, 0.0f);
            for (Vec3& p : made.mesh.positions) p = Vec3{p.x - middle.x, p.y + m_relief.at(p.x, p.z) - middle.y + 0.01f, p.z - middle.z}; // (around its middle: it sinks by itself when it is cleared)
            section.entities.push(made.show(*m_engine, m_meshes));
            if (LocalTransform* const stands = section.entities.back().isNull() ? nullptr : world.getMut<LocalTransform>(section.entities.back())) stands->value.translation = middle;
            return;
        }
        const auto put = [&](const char* kind, u32 own, f32 dx, f32 dz, f32 size) {
            const Vec3 spot{middle.x + dx, 0, middle.z + dz};
            section.entities.push(m_kit->library.place(kind, own, Transform{{spot.x, m_relief.at(spot.x, spot.z) - 0.04f, spot.z}, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(own / 3 % 628) * 0.01f), Vec3{size}}, {.collides = false}));
        };
        const f32 first = static_cast<f32>(luck % 628) * 0.01f;
        if (name == "shrubs") { // three that grow into each other
            for (u32 i = 0; i < 3; ++i) {
                const u32 own = models::mixLuck(luck, 61 + i);
                const f32 a = first + 2.1f * static_cast<f32>(i), far = 0.5f + 0.004f * static_cast<f32>(own % 100);
                put(sand ? "Plants/DesertShrub" : "Plants/Bush", own, far * sin(a), far * cos(a), 0.8f + 0.004f * static_cast<f32>(own / 100 % 100));
            }
        } else if (name == "cactus") { // a tall one, and young ones at its foot
            put("Plants/Cactus", luck, 0.2f * sin(first), 0.2f * cos(first), 1.0f + 0.003f * static_cast<f32>(luck / 7 % 100));
            for (u32 i = 0; i < 2; ++i) {
                const u32 own = models::mixLuck(luck, 67 + i);
                put(i ? "Plants/DesertShrub" : "Plants/Cactus", own, 1.0f * sin(first + 1.5f + 2.2f * static_cast<f32>(i)), 1.0f * cos(first + 1.5f + 2.2f * static_cast<f32>(i)), i ? 0.6f : 0.45f);
            }
        } else { // as thick as a wall
            for (u32 i = 0; i < 12; ++i) {
                const u32 own = models::mixLuck(luck, 71 + i);
                put(own / 13 % 4 == 0 ? "Plants/Cattail" : "Plants/Reeds", own, (static_cast<f32>(i % 4) - 1.5f) * 0.75f + 0.003f * static_cast<f32>(own % 100) - 0.15f, (static_cast<f32>(i / 4) - 1.0f) * 0.95f + 0.004f * static_cast<f32>(own / 100 % 100) - 0.2f, 0.95f + 0.004f * static_cast<f32>(own / 7 % 100));
            }
        }
        return;
    }
    if (name == "meadow") {
        // Tall grass, shoulder to shoulder, with flowers in it: it plainly could be cut
        const u32 grass = models::findKind("Plants/Meadow"), bloom = models::findKind("Plants/WildFlowers");
        const bool sand = groundOn(x, y) == Ground::Sand; // there it is dry and pale, and hardly anything blooms
        const models::Tint tint[] = {{Name("grass"), sand ? 0xC8B070u : 0x9EAD80u}};
        constexpr u32 kAcross = 4;
        for (u32 i = 0; i < kAcross * kAcross; ++i) {
            const u32 own = models::mixLuck(luck, 41 + i);
            const f32 off = kCell / static_cast<f32>(kAcross), jitter = off * 0.35f;
            Vec3 spot{(static_cast<f32>(i % kAcross) + 0.5f) * off - 0.5f * kCell + jitter * (static_cast<f32>(own % 200) * 0.01f - 1.0f), -0.03f, (static_cast<f32>(i / kAcross) + 0.5f) * off - 0.5f * kCell + jitter * (static_cast<f32>(own / 200 % 200) * 0.01f - 1.0f)};
            const bool flowers = !sand && own / 7 % 4 == 0;
            spot.y += m_relief.at(middle.x + spot.x, middle.z + spot.z) - middle.y;
            section.entities.push(m_kit->library.place(flowers ? bloom : grass, own, Transform{middle + spot, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(own / 3 % 628) * 0.01f), Vec3{1.35f, flowers ? 1.5f : 1.9f + 0.006f * static_cast<f32>(own / 11 % 100), 1.35f}}, {.tints = {tint, 1}, .collides = false}));
        }
        return;
    }
    if (treeLike(name)) {
        const bool small = name == "ornamental_tree" || name == "fruit_tree", white = groundOf(m_plan.at(x - 1, y)) == Ground::Snow || groundOf(m_plan.at(x + 1, y)) == Ground::Snow || m_plan.around == Ground::Snow;
        // Beside a house there is only room for a slender one
        bool narrow = false;
        for (i32 dy = -2; dy <= 2 && !narrow; ++dy) {
            for (i32 dx = -2; dx <= 2 && !narrow; ++dx) narrow = leansOn(m_plan.at(x + dx, y + dy));
        }
        const u32 kind = white && name != "palm" ? models::findKind("Trees/SnowPine") : narrow && name == "tree" ? models::findKind("Trees/Birch") : m_kit->kindFor(cell, luck);
        Vec3 at = middle + Vec3{0.4f * sin(static_cast<f32>(luck % 63)), 0, 0.4f * cos(static_cast<f32>(luck % 63))};
        at.y = m_relief.at(at.x, at.z) - 0.05f - 0.3f * length(m_relief.slope(at.x, at.z)); // (its foot is in the ground on the lower side as well)
        const f32 size = small ? 1.0f : (white || narrow ? 0.62f : 0.86f) + 0.002f * static_cast<f32>(luck / 63 % 100); // one can walk below them
        section.entities.push(m_kit->library.place(kind, luck, Transform{at, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(luck % 628) * 0.01f), Vec3{size}}, {.version = narrow && name == "tree" && !white ? 1u + luck % 3u : 0u, .collides = false, .yields = true}));
        return collide({0.35f, 2.0f, 0.35f});
    }
    if (fenceLike(name)) {
        // A line of them is one wall: each reaches to the next one, around corners too
        // All of one line look alike: chance is that of where the line begins
        i32 fx = x, fy = y;
        for (u32 i = 0; i < 96; ++i) {
            if (m_plan.at(fx - 1, fy) == cell) --fx;
            else if (m_plan.at(fx, fy - 1) == cell) --fy;
            else break;
        }
        const u32 first = luckOf(fx, fy);
        const u32 kind = m_kit->kindFor(cell, first);
        if (kind == models::kNoKind) return collide({kCell * 0.5f, 1.0f, 0.3f});
        const u32 version = models::versionBy(kind, first);
        const Aabb box = models::boundsOf(kind, version);
        const f32 length = max(box.max.x - box.min.x, 0.5f), deep = min(0.5f * (box.max.z - box.min.z), 0.6f);
        const auto joins = [&](i32 dx, i32 dy) { const u32 beside = m_plan.at(x + dx, y + dy); return beside == cell || whatIs(beside) == What::Wall || whatIs(beside) == What::Door; };
        const bool west = joins(-1, 0), east = joins(1, 0), north = joins(0, -1), south = joins(0, 1);
        const auto piece = [&](f32 from, f32 to, bool alongZ) {
            // It leans as the ground does, so that it meets the next one
            const auto on = [&](f32 far) { const Vec3 p = middle + (alongZ ? Vec3{0, 0, far} : Vec3{far, 0, 0}); return m_relief.at(p.x, p.z); };
            const f32 low = on(from * 0.999f), high = on(to * 0.999f), lean = atan2(high - low, to - from);
            const Vec3 off = alongZ ? Vec3{0, 0, 0.5f * (from + to)} : Vec3{0.5f * (from + to), 0, 0};
            const Quat turned = alongZ ? Quat::fromAxisAngle({1, 0, 0}, -lean) * Quat::fromAxisAngle({0, 1, 0}, kHalfPi) : Quat::fromAxisAngle({0, 0, 1}, lean);
            section.entities.push(m_kit->library.place(kind, luck, Transform{Vec3{middle.x + off.x, 0.5f * (low + high) - (lean != 0.0f ? 0.04f : 0.0f), middle.z + off.z}, turned, Vec3{(to - from) / length / cos(lean), 1, 1}}, {.version = version, .collides = !m_planning, .yields = true}));
        };
        const f32 half = kCell * 0.5f;
        const bool alongX = west || east, alongZ = north || south;
        if (alongX || !alongZ) piece(west || !alongZ ? -half : -deep, east || !alongZ ? half : deep, false);
        if (alongZ) piece(north || !alongX ? -half : -deep, south || !alongX ? half : deep, true);
        return;
    }
    // Several small things, each lying its own way
    struct Strewn {
        const char *name, *kinds[3];
        u32 few, more;       // so many at least, and at most so many more
        f32 far, small, big; // from the middle, m; how large they are
        bool hangs = false;  // from the ceiling
        bool stops = false;
    };
    static constexpr Strewn kStrewn[] = {
        {"bones", {"Works/Bones", "Works/Bones", "Works/Bones"}, 1, 0, 0.5f, 0.8f, 1.1f},
        {"skeleton", {"Works/Skeleton", "Works/Skeleton", "Works/Skeleton"}, 1, 0, 0.0f, 0.95f, 1.05f},
        {"pebbles", {"Rocks/Pebbles", "Rocks/Pebbles", "Rocks/Stone"}, 2, 2, 1.0f, 0.7f, 1.3f},
        {"mushrooms", {"Plants/Mushrooms", "Plants/Mushrooms", "Plants/Mushrooms"}, 3, 3, 1.05f, 1.0f, 2.2f},
        {"litter", {"Furniture/Bucket", "Furniture/Pitcher", "Furniture/Bucket"}, 1, 2, 0.9f, 0.9f, 1.1f},
        {"papers", {"Furniture/BookPile", "Furniture/Scrolls", "Furniture/ScrollSingle"}, 2, 2, 0.9f, 0.9f, 1.2f},
        {"candles", {"Furniture/CandleSmall", "Furniture/CandleSmall", "Furniture/CandleSmall"}, 3, 3, 0.8f, 1.1f, 1.8f},
        {"straw_mats", {"Furniture/Mat", "Furniture/Mat", "Furniture/Mat"}, 1, 1, 0.75f, 1.0f, 1.15f},
        {"stalactites", {"Rocks/Stalactite", "Rocks/Stalactite", "Rocks/Stalactite"}, 2, 3, 1.1f, 0.6f, 1.5f, true},
        {"stalagmites", {"Rocks/Stalagmite", "Rocks/Stalagmite", "Rocks/Stalagmite"}, 3, 2, 0.95f, 0.5f, 1.25f, false, true},
    };
    for (const Strewn& strewn : kStrewn) {
        if (name != strewn.name) continue;
        const u32 count = strewn.few + luck / 5 % (strewn.more + 1);
        const f32 first = static_cast<f32>(luck % 628) * 0.01f;
        for (u32 i = 0; i < count; ++i) { // around the middle, not on each other
            const u32 own = models::mixLuck(luck, 23 + i);
            const f32 a = first + (static_cast<f32>(i) + 0.003f * static_cast<f32>(own / 7 % 100)) * 2.0f * kPi / static_cast<f32>(count), far = strewn.far * (count == 1 ? 0.01f * static_cast<f32>(own % 100) : 0.6f + 0.004f * static_cast<f32>(own % 100));
            const f32 size = lerp(strewn.small, strewn.big, 0.01f * static_cast<f32>(own / 11 % 100));
            Vec3 spot = middle + Vec3{sin(a) * far, 0, cos(a) * far};
            spot.y = strewn.hangs ? ceiling(x, y) + 0.02f : m_relief.at(spot.x, spot.z) - 0.01f;
            models::Wish wish;
            wish.collides = false, wish.lit = !m_planning && i == 0;
            section.entities.push(m_kit->library.place(strewn.kinds[own / 3 % 3], own, Transform{spot, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(own / 3 % 628) * 0.01f), Vec3{size}}, wish));
        }
        if (strewn.stops) collide({1.0f, 1.0f, 1.0f});
        return;
    }
    if (name == "cobwebs" || name == "webbing" || name == "snare") {
        const Web web = webOn(x, y);
        if (name == "cobwebs" && web.on != Web::On::Corner) return; // high up in a corner, where there is one
        section.entities.push(m_kit->library.place("Plants/Web", luck, web.at, {.version = web.version, .collides = false}));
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
            const Vec3 spot = middle + Vec3{sin(a) * far, 0, cos(a) * far};
            section.entities.push(m_kit->library.place(kind, own, Transform{{spot.x, m_relief.at(spot.x, spot.z) - 0.02f, spot.z}, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(own / 3 % 628) * 0.01f), Vec3{size}}, {.collides = false}));
        }
        return;
    }
    if (name == "trap" || name == "sprung_trap" || name == "disarmed_trap") {
        // The three kinds fit each other, version by version; it lies as the walls do
        const u32 version = 1 + luck % 3;
        const Quat turned = Quat::fromAxisAngle({0, 1, 0}, kHalfPi * static_cast<f32>(luck / 3 % 4));
        const auto lay = [&](const char* kind, f32 lower) {
            section.entities.push(m_kit->library.place(kind, luck, Transform{middle - Vec3{0, lower, 0}, turned, Vec3{1.0f}}, {.version = version, .collides = false, .lit = false}));
            return section.entities.back();
        };
        lay("Works/FloorTrap", 0.0f);
        if (name == "disarmed_trap") lay("Works/TrapWedges", 0.0f);
        if (name != "sprung_trap" || m_planning) return;
        const u32 here = static_cast<u32>(y) * m_plan.width + static_cast<u32>(x);
        f32 age = 9.0f;
        for (u32 i = m_sprung.size(); i-- > 0;) {
            if (m_sprung[i] == here) m_sprung.removeAtSwap(i), age = 0.0f;
        }
        m_spikes.push(Spikes{x, y, lay("Works/TrapSpikes", 0.54f * (1.0f - spikesOut(age))), middle.y, age});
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
        const bool chest = which == medieval::Kind::Chest;
        // They stand already, and only what is around them has changed: nothing puts them back to where they were set down
        for (u32 i = m_stood.size(); i-- > 0;) {
            Stood& stood = m_stood[i];
            if (stood.x != x || stood.y != y) continue;
            if (stood.cell == cell && stood.floor == middle.y) {
                if (chest) m_chests.push(Chest{x, y, stood.entities.back()});
                return;
            }
            for (const Entity e : stood.entities) drop(e);
            m_stood.removeAt(i);
        }
        Stood stood{x, y, cell, middle.y, {}};
        const Aabb box = m_things->boundsOf(which, luck);
        const Vec3 size = box.max - box.min;
        const bool many = which == medieval::Kind::Crate || which == medieval::Kind::Barrel || which == medieval::Kind::Vase || which == medieval::Kind::Urn || which == medieval::Kind::Box;
        const Vec3 near = middle + (backed ? back * (behind + box.min.z - (chest ? 0.24f : 0.08f)) : Vec3{}); // (a lid needs room to go up)
        const u32 count = many ? 1 + luck % 3 : 1;
        for (u32 i = 0; i < count; ++i) {
            const f32 a = static_cast<f32>(i) * 2.2f + static_cast<f32>(luck % 7), out = many && count > 1 ? (which == medieval::Kind::Crate || which == medieval::Kind::Box ? 0.74f : 0.62f) * max(size.x, size.z) + 0.05f : 0.0f; // (corners need room)
            stood.entities.push(m_things->place(which, many ? middle + Vec3{sin(a) * out, 0, cos(a) * out} : near, many ? a : yaw, Aabb::empty(), luck + i * 31u));
        }
        // Below the earth there are many of them, and a ceiling close over each: through the gaps of its own basket a fire that casts
        // shadows drew bright wedges on that. It lights the room from over its rim instead, and costs less
        if (which == medieval::Kind::Brazier && m_plan.inside) {
            const Smashable* const fire = world.get<Smashable>(stood.entities.back());
            if (LightSource* const lamp = fire && !fire->light.isNull() ? world.getMut<LightSource>(fire->light) : nullptr) lamp->light.castShadows = false;
            if (LocalTransform* const over = fire && !fire->light.isNull() ? world.getMut<LocalTransform>(fire->light) : nullptr) over->value.translation.y = max(over->value.translation.y, 0.95f);
        }
        if (chest) { // it can be opened later: change()
            m_chests.push(Chest{x, y, stood.entities.back()});
            if (name == "open_chest") m_things->open(stood.entities.back(), 0.0f);
        }
        m_stood.push(move(stood));
        return;
    }
    if (const render::MeshId mesh = m_kit->drawn(cell); mesh != render::kInvalidMesh) {
        MeshRenderer shown;
        shown.mesh = mesh, shown.materials = m_kit->paints(), shown.yields = true;
        section.entities.push(world.create(LocalTransform{Transform{middle, turn, Vec3{1.0f}}}, move(shown)));
    }
    // The way out of a place under the earth is a door in the wall, if one is behind it. An arch that stands free in a room leads nowhere
    if (m_plan.inside && (name == "exit" || name == "entrance") && !m_planning) {
        for (const auto& side : kAround) {
            if (!wallish(x + side[0], y + side[1]) || !walkable(m_plan.at(x - side[0], y - side[1]))) continue;
            const Vec3 way{static_cast<f32>(side[0]), 0, static_cast<f32>(side[1])};
            const Quat out = Quat::fromAxisAngle({0, 1, 0}, atan2(-way.x, -way.z));
            shutDoor(section, x, y, middle + way * (0.5f * kCell), out);
            section.entities.push(m_kit->library.place(m_kit->kindFor(cell, luck), luck, Transform{middle + way * (0.5f * kCell - 0.16f), out, Vec3{1.0f}}, {.collides = false, .lit = true, .yields = true}));
            return;
        }
    }
    if (const u32 kind = m_kit->kindFor(cell, luck); kind != models::kNoKind) {
        models::Wish wish;
        wish.version = name == "notice_board" ? 1u + luck % 2u : models::versionBy(kind, luck); // (its third stands in the woods: papers on the trunk of a dead tree)
        const Aabb box = models::boundsOf(kind, wish.version);
        const bool slim = name == "lantern_post" || name == "banner" || name == "rally_point"; // arms and cloth are above everybody
        wish.collides = !m_planning && !slim && (!passes || models::hasExtra(kind, wish.version, models::Solid)) && name != "bedroll" && name != "clay_pit";
        wish.lit = !m_planning;
        wish.yields = true; // tents and arches, stalls and statues: none of them hides whom one leads, or takes the camera into its cloth
        const f32 room = m_plan.inside ? ceiling(x, y) - middle.y : tall(); // from the floor to what is over it
        wish.ceiling = m_plan.inside || houseAt(x, y) ? room - 0.02f : 0.0f; // under the earth or a roof no smoke rises: models::Wish
        Vec3 size{arch(name) ? 1.07f : 1.0f, 1.0f, 1.0f}; // (an arch reaches into the walls beside it: no slits)
        if (m_plan.inside && (name == "pillar" || name == "cave_pillar" || name == "support") && box.max.y > 0.1f) size.y = (room + 0.03f) / box.max.y; // they carry the ceiling
        else if (name == "giant_mushroom" || name == "boulder") size = Vec3{min(name == "boulder" ? 0.8f : 0.75f, 0.92f * room / max(box.max.y, 0.1f))};
        section.entities.push(m_kit->library.place(kind, luck, Transform{middle + (backed && leansOn(cell) ? back * (behind + box.min.z - 0.03f) : Vec3{}), turn, size}, wish));
        if (slim && !passes) collide({0.2f, 1.2f, 0.2f});
    } else if (!passes) collide({1.1f, 1.0f, 0.3f});
    if (name == "warding") light({0, 1.0f, 0}, {0.55f, 0.85f, 1}, 120.0f, 6.0f);
    if (name == "stairs_up" && !m_planning) { // steps to walk on
        for (u32 i = 0; i < kSteps; ++i) {
            const f32 high = 0.5f * kStepHigh * static_cast<f32>(i + 1);
            section.entities.push(world.create(LocalTransform{Transform{middle + turn.rotate({0, high, kStepFront - kStepDeep * (static_cast<f32>(i) + 0.5f)}), turn, Vec3{1.0f}}}, Collider{physics::Shape::makeBox({1.2f, high, 0.5f * kStepDeep}), {}, {}, false}));
        }
        // Under the earth they lead to a door in the wall behind them, with a landing before it: stairs that end at bare stone lead nowhere
        if (m_plan.inside && backed) {
            const f32 top = kStepHigh * static_cast<f32>(kSteps), last = kStepFront - kStepDeep * static_cast<f32>(kSteps), deep = 0.5f * (last + behind);
            Parts landing;
            const Vec3 one = middle + turn.rotate({-1.2f, -0.05f, last}), other = middle + turn.rotate({1.2f, top, -behind});
            landing.box(m_kit->library.material("StoneCut"), min(one, other), max(one, other), 0x1F);
            section.entities.push(landing.show(*m_engine, m_meshes));
            section.entities.push(world.create(LocalTransform{Transform{middle + turn.rotate({0, 0.5f * top, last - deep}), turn, Vec3{1.0f}}}, Collider{physics::Shape::makeBox({1.2f, 0.5f * top, deep}), {}, {}, false}));
            shutDoor(section, x, y, middle + turn.rotate({0, top, -behind}), turn);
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
// but a street, a yard or a field: it reaches the edge of the plan or of the place, has more bare ground than floor, is too large,
// or has more gaps than a quarter of its walls. Gaps count as walls where m_gaps has them. With a gap and a tree it is a yard
bool Place::room(i32 x, i32 y, Array<u8>& seen, Array<u32>& cells) const {
    const i32 w = static_cast<i32>(m_plan.width);
    const auto index = [&](i32 ax, i32 ay) { return static_cast<u32>(ay * w + ax); };
    const auto shut = [&](i32 ax, i32 ay) { const What what = whatIs(m_plan.at(ax, ay)); return what == What::Wall || what == What::Door; };
    u32 floors = 0, others = 0, walls = 0, gaps = 0;
    bool edge = false, grows = false;
    cells.clear();
    cells.push(index(x, y)), seen[index(x, y)] = 1;
    for (u32 i = 0; i < cells.size(); ++i) {
        const i32 cx = static_cast<i32>(cells[i]) % w, cy = static_cast<i32>(cells[i]) / w;
        const What here = whatIs(m_plan.at(cx, cy));
        const bool stands = here == What::Thing || here == What::Ornament;
        const u32 below = stands && m_plan.underAt(cx, cy) ? m_plan.underAt(cx, cy) : m_plan.at(cx, cy); // the floor counts, not what stands on it
        const Ground g = groundOf(below);
        floors += laid(below), others += g != Ground::Count && !laid(below);
        grows |= g == Ground::Grass && here == What::Thing;
        for (const auto& d : kAround) {
            const i32 nx = cx + d[0], ny = cy + d[1];
            if (!m_plan.has(nx, ny) || whatIs(m_plan.at(nx, ny)) == What::Nothing || hidden(m_plan.at(nx, ny))) {
                edge = true;
                continue;
            }
            const bool gap = m_gaps[index(nx, ny)] != 0, wall = shut(nx, ny);
            walls += wall, gaps += gap;
            if (seen[index(nx, ny)] || wall || gap) continue;
            seen[index(nx, ny)] = 1, cells.push(index(nx, ny));
        }
    }
    return !edge && floors > others && cells.size() <= 700 && walls >= 3 * gaps && !(gaps && grows);
}

// A gap in a wall: one or two cells wide, with the wall going on at both ends, and open on both of its sides. It is no gap but an
// alley or a narrow room, if it goes on as narrow before or behind it. Rubble is what is left of a wall that was broken
// through: that is a gap also in a narrow room, and beside a corner that is cut off. A way out is a gate and no gap
u32 Place::gapAt(i32 x, i32 y) const {
    const auto shut = [&](i32 ax, i32 ay) { const What what = whatIs(m_plan.at(ax, ay)); return what == What::Wall || what == What::Door; };
    // Trees, hedges and water stand in no wall
    const auto open = [&](i32 ax, i32 ay) { const u32 cell = m_plan.at(ax, ay); const What what = whatIs(cell); return what == What::Floor || what == What::Ornament || (what == What::Thing && groundOf(cell) == Ground::Count); };
    const StringView name = placeCellName(m_plan.at(x, y));
    if (arch(name)) return 0;
    const bool broken = name == "rubble";
    const auto narrow = [&](i32 ax, i32 ay, i32 dx, i32 dy, bool corners) {
        const auto ends = [&](i32 bx, i32 by) { return shut(bx, by) || (corners && (shut(bx + dy, by + dx) || shut(bx - dy, by - dx))); };
        if (!open(ax, ay)) return false;
        i32 wide = 1;
        for (i32 way = 1; way >= -1; way -= 2) {
            i32 far = 1;
            while (far <= kGapMost && open(ax + way * dx * far, ay + way * dy * far) && !ends(ax + way * dx * far, ay + way * dy * far)) ++far, ++wide;
            if (!ends(ax + way * dx * far, ay + way * dy * far)) return false;
        }
        return wide <= kGapMost;
    };
    for (u32 along = 1; along <= 2; ++along) {
        const i32 dx = along == 1, dy = along == 2;
        if (!narrow(x, y, dx, dy, broken) || shut(x + dy, y + dx) || shut(x - dy, y - dx)) continue;
        if (broken || !(narrow(x + dy, y + dx, dx, dy, false) || narrow(x - dy, y - dx, dx, dy, false))) return along;
    }
    return 0;
}

// Which rooms are one house, and what its windows and doors are. Rooms that share a wall or a door are one house: from the
// street it is one wall. Chance chooses for each house, from where its first room lies: the same plan gives the same houses.
// What is open to the street through a gap in its wall is looked at again with the gap shut: a house that somebody broke into
// stays the house it was
void Place::findHouses() {
    m_house.clear(), m_looks.clear(), m_gaps.clear();
    if (m_plan.inside) return;
    const i32 w = static_cast<i32>(m_plan.width), h = static_cast<i32>(m_plan.height);
    m_house.resize(m_plan.width * m_plan.height), m_gaps.resize(m_house.size());
    Array<u8> seen, gaps;
    seen.resize(m_house.size()), gaps.resize(m_house.size());
    for (u32 i = 0; i < m_house.size(); ++i) m_house[i] = 0, seen[i] = 0, m_gaps[i] = 0, gaps[i] = 0;
    const auto shut = [&](i32 x, i32 y) { const What what = whatIs(m_plan.at(x, y)); return what == What::Wall || what == What::Door; };
    Array<u32> first, cells, head; // first: where each room begins. Rooms count from 1
    u32 found = 0;
    const auto search = [&] {
        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                const u32 at = static_cast<u32>(y * w + x);
                if (seen[at] || shut(x, y) || m_gaps[at] || whatIs(m_plan.at(x, y)) == What::Nothing) continue;
                const bool is = room(x, y, seen, cells);
                found += is;
                for (const u32 c : cells) {
                    if (is) m_house[c] = found;
                    else gaps[c] = static_cast<u8>(gapAt(static_cast<i32>(c) % w, static_cast<i32>(c) / w));
                }
            }
        }
    };
    search();
    for (u32 i = 0; i < m_house.size(); ++i) seen[i] = m_house[i] != 0, m_gaps[i] = gaps[i];
    search();
    // They count from the top of the plan down, however they were found: the first room of a house names it
    Array<u32> number;
    number.resize(found + 1);
    for (u32& n : number) n = 0;
    head.push(0u);
    for (u32 i = 0; i < m_house.size(); ++i) {
        if (!m_house[i]) continue;
        u32& n = number[m_house[i]];
        if (!n) first.push(i), n = first.size(), head.push(n);
        m_house[i] = n;
    }
    // A house is called by its first room
    const auto top = [&](u32 r) {
        while (head[r] != r) r = head[r];
        return r;
    };
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (!shut(x, y) && !m_gaps[static_cast<u32>(y * w + x)]) continue;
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
    // A gap between two rooms is part of the house. One in a wall that has no room behind it is none
    for (u32 i = 0; i < m_gaps.size(); ++i) {
        if (!m_gaps[i]) continue;
        const i32 x = static_cast<i32>(i) % w, y = static_cast<i32>(i) / w, dx = m_gaps[i] == 2, dy = m_gaps[i] == 1;
        const u32 one = houseAt(x - dx, y - dy), other = houseAt(x + dx, y + dy);
        if (one && other) m_house[i] = one;
        if ((one != 0) == (other != 0)) m_gaps[i] = 0;
    }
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
        look.luck = luckOf(first[r - 1], 0x51EDu);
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
    look.luck = m_plan.inside ? models::mixLuck(m_plan.seed, 0xD00Eu) : luckOf(x, y);
    for (const auto& d : kAround) {
        if (const u32 house = houseAt(x + d[0], y + d[1])) return m_looks[house];
    }
    return look;
}

void Place::dropRoof(Roof& roof) {
    drop(roof.entity);
    for (const Entity e : roof.others) drop(e);
}

// Every house gets a roof that sits on its walls and rises evenly from its eaves, whatever its shape, and a ceiling below it.
// It is one roof over all rooms of the house (findHouses()), of one covering. The roof has the thickness of what it is covered
// with, and its edge is closed all around. After a change only the houses that are not as they were get another one
void Place::buildRoofs() {
    const i32 w = static_cast<i32>(m_plan.width), h = static_cast<i32>(m_plan.height);
    Array<u8> under; // the cells of the rooms that are roofed now
    under.resize(m_plan.width * m_plan.height);
    for (u8& u : under) u = 0;
    Array<Array<u32>> houses;
    houses.resize(m_looks.size());
    for (u32 c = 0; c < m_house.size(); ++c) {
        if (m_house[c]) houses[m_house[c]].push(c);
    }
    // What a roof depends on
    Array<u32> made;
    made.resize(houses.size());
    for (u32 house = 0; house < houses.size(); ++house) {
        u32 sum = 2166136261u;
        const auto mix = [&](u32 v) { sum = (sum ^ v) * 16777619u; };
        for (const u32 c : houses[house]) {
            mix(c), mix(StringView(placeCellName(m_plan.cells[c])) == "hearth"), mix(static_cast<u32>(m_plan.levelAt(static_cast<i32>(c) % w, static_cast<i32>(c) / w)));
            for (const auto& d : kAround) {
                const u32 beside = m_plan.at(static_cast<i32>(c) % w + d[0], static_cast<i32>(c) / w + d[1]);
                mix(whatIs(beside) == What::Wall ? solid(placeCellName(beside)) ? 2u : 1u : 0u);
            }
        }
        made[house] = sum;
    }
    for (u32 i = m_roofs.size(); i-- > 0;) {
        bool stays = false;
        for (u32 house = 1; house < houses.size() && !stays; ++house) {
            stays = made[house] == m_roofs[i].made && houses[house].size() == m_roofs[i].cells.size() && houses[house][0] == m_roofs[i].cells[0];
            if (stays) houses[house].clear();
        }
        if (!stays) dropRoof(m_roofs[i]), m_roofs[i] = move(m_roofs.back()), m_roofs.pop();
    }
    for (u32 house = 1; house < houses.size(); ++house) {
        {
            Array<u32>& cells = houses[house];
            if (cells.empty()) continue;
            Roof one;
            one.made = made[house];
            f32 foot = m_relief.floor(static_cast<i32>(cells[0]) % w, static_cast<i32>(cells[0]) / w); // the level it stands on: the highest of its rooms
            for (const u32 c : cells) foot = max(foot, m_relief.floor(static_cast<i32>(c) % w, static_cast<i32>(c) / w));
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
            const PlaceKit::Roofing look = m_kit->roofing(luckOf(cells[0], 0u));
            const render::MaterialId wood = m_kit->ground(Ground::Planks, 0, m_plan.seed), board = m_kit->library.material("WoodDark");
            // The eaves reach out over the walls. From there the roof rises evenly, and its boards lie on the outer edge of the walls
            constexpr f32 kBoard = 0.04f, kLip = 0.06f, kHang = 0.1f; // the board along the eaves; how far the covering reaches over it; how far it hangs below the roof
            const f32 over = blocks ? kEaves : kEaves - 0.5f * kCell + kThin; // from the edge of the cells out to the eaves
            const f32 eaves = foot + tall() + (blocks ? kWallAbove : 0.0f) - look.pitch * kEaves;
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
                one.others.push(m_kit->library.place("Buildings/Chimney", luckOf(cx, cy, 11), Transform{{stack.x, high - 0.55f, stack.z}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}, {.collides = false}));
            }
            const f32 edge = look.thick - look.pitch * (kBoard + kLip) + kHang; // from the lower edge of the board to the top of the covering
            // A ceiling of boards on beams, so that nobody inside looks at the sky. It reaches to the walls: thin ones stand in the
            // middle of their cells. And it is solid: nobody jumps through it, and a camera that follows somebody in the room
            // stays below its beams and comes nearer to them instead (Engine::cameraBlocked)
            const f32 ceiling = foot + tall() + (blocks ? 0.25f : -0.02f), reach = blocks ? 0.0f : 0.5f * kCell - kThin;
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
                one.others.push(m_engine->world().create(LocalTransform{Transform::fromTranslation({0.5f * (l + end), ceiling, 0.5f * (t + b)})}, Collider{physics::Shape::makeBox({0.5f * (end - l), 0.2f, 0.5f * (b - t)}), {}, {}, false}));
            }
            for (const u32 c : cells) under[c] = 0;
            one.edge = edge;
            one.entity = roof.show(*m_engine, m_meshes);
            one.cells = move(cells);
            m_roofs.push(move(one));
        }
    }
}

// --- What nobody has explored -------------------------------------------------------------------------------------------------------

// The trees there are most of in the plan, or those that such a country has
void Place::findWood() {
    constexpr const char* kWood[] = {"tree", "pine", "palm", "cactus"};
    u32 count[4] = {}, most = 0;
    u32 cells[4];
    for (u32 i = 0; i < 4; ++i) cells[i] = placeCell(kWood[i]);
    for (const u8 cell : m_plan.cells) {
        for (u32 i = 0; i < 4; ++i) count[i] += cell == cells[i];
    }
    for (u32 i = 1; i < 4; ++i) most = count[i] > count[most] ? i : most;
    m_woodSeen = count[most] > 0;
    m_wood = m_woodSeen ? placeCell(kWood[most]) : m_plan.wood ? m_plan.wood : placeCell(m_plan.around == Ground::Sand ? "cactus" : m_plan.around == Ground::Snow ? "pine" : "tree");
}

u32 Place::mistAt(i32 x, i32 y) const {
    if (!hidden(m_plan.at(x, y))) return 0;
    for (i32 r = 1; r <= 3; ++r) {
        for (i32 dy = -r; dy <= r; ++dy) {
            for (i32 dx = -r; dx <= r; ++dx) {
                const u32 beside = m_plan.at(x + dx, y + dy);
                if (max(abs(dx), abs(dy)) == r && whatIs(beside) != What::Nothing && !hidden(beside)) return static_cast<u32>(r);
            }
        }
    }
    return 0;
}

// Fog stands over the first rows of it, near whoever is seen. When a cell opens its fog is not cut off: it is no longer fed,
// and thins out over some seconds
void Place::updateMist(f32 dt, Vec3 seen) {
    if ((m_mistDue -= dt) > 0.0f || (!m_misty && m_mists.empty())) return;
    m_mistDue = 0.4f;
    constexpr f32 kNear = 66.0f, kLeft = 74.0f, kAll = 34.0f; // m: from here on it has fog, up to there it keeps it; farther off than the last, every other cell is enough
    const auto lift = [&](const Mist& mist) {
        if (mist.on && mist.effect != render::kInvalidEffect) m_engine->effects().stop(mist.effect);
    };
    if (m_mistStale) { // a cell has opened: others are at the edge now
        m_mistStale = false;
        const Array<Mist> before = move(m_mists);
        m_mists.clear();
        for (i32 y = 0; y < static_cast<i32>(m_plan.height); ++y) {
            for (i32 x = 0; x < static_cast<i32>(m_plan.width); ++x) {
                if (const u32 deep = mistAt(x, y); deep == 1 || deep == 2) m_mists.push(Mist{x, y, render::kInvalidEffect, false});
            }
        }
        u32 at = 0; // both go row after row
        for (const Mist& old : before) {
            while (at < m_mists.size() && (m_mists[at].y < old.y || (m_mists[at].y == old.y && m_mists[at].x < old.x))) ++at;
            if (at < m_mists.size() && m_mists[at].x == old.x && m_mists[at].y == old.y) m_mists[at] = old;
            else lift(old);
        }
    }
    for (Mist& mist : m_mists) {
        const Vec3 m = at(mist.x, mist.y);
        const f32 off = length(Vec2{m.x - seen.x, m.z - seen.z});
        if (mist.on && off > kLeft) lift(mist), mist.on = false;
        if (mist.on || off > kNear || ((mist.x + mist.y) % 2 && off > kAll)) continue;
        mist.on = true;
        mist.effect = m_engine->headless() ? render::kInvalidEffect : m_engine->effects().play(m_kit->mist, Mat4::translation(m), luckOf(mist.x, mist.y, 23));
    }
}

void Place::update(f32 dt, Span<const Vec3> walkers, Vec3 seen) {
    m_time += dt;
    m_kit->library.update(seen), m_things->update(), m_homes.update(dt, walkers);
    ecs::World& world = m_engine->world();
    for (u32 i = 0; i < m_sections.size(); ++i) {
        if (m_sections[i].stale) buildSection(i % m_across, i / m_across);
    }
    updateMist(dt, seen);
    for (u32 i = m_retired.size(); i-- > 0;) {
        if (m_retired[i].frames-- == 0) m_retired.removeAtSwap(i);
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
            world.getMut<LocalTransform>(door.leaf[side])->value = hung(door, side);
        }
    }
    for (Spikes& one : m_spikes) {
        if (one.age > 2.0f || !world.alive(one.entity)) continue;
        one.age += dt;
        world.getMut<LocalTransform>(one.entity)->value.translation.y = one.floor - 0.54f * (1.0f - spikesOut(one.age));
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
    i32 last[2][2] = {}; // the cells before, on both sides
    for (u32 i = 0; i <= count; ++i) {
        const Vec3 p = from + step * min(static_cast<f32>(i), far / 0.5f);
        for (u32 k = 0; k < 2; ++k) {
            const Vec3 q = p + side * (k ? 1.0f : -1.0f);
            const i32 x = static_cast<i32>(floor(q.x / kCell)), y = static_cast<i32>(floor(q.z / kCell));
            if (!m_relief.flat()) { // over no ledge, and not along the low wall beside stairs
                if (m_relief.onCheek(q.x, q.z) || (i && (last[k][0] != x || last[k][1] != y) && !m_relief.passes(last[k][0], last[k][1], x, y))) return false;
                last[k][0] = x, last[k][1] = y;
            }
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

void Place::find(Route& route, i32 fx, i32 fy, i32 tx, i32 ty, Vec3 to, bool asNear) {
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
    route.points.clear(), route.ends = false;
    u32 nearest = start; // to the goal, of all that can be reached
    f32 left = guess(fx, fy);
    while (!heap.empty()) {
        const Node node = pop();
        if (node.cell == goal) break;
        const i32 x = static_cast<i32>(node.cell % w), y = static_cast<i32>(node.cell / w);
        if (node.cost > best[node.cell] + guess(x, y) + 1e-3f) continue;
        if (const f32 off = guess(x, y); off < left) left = off, nearest = node.cell;
        for (i32 dy = -1; dy <= 1; ++dy) {
            for (i32 dx = -1; dx <= 1; ++dx) {
                if ((dx == 0 && dy == 0) || !open(x + dx, y + dy)) continue;
                if (dx != 0 && dy != 0 && (!open(x + dx, y) || !open(x, y + dy) || whatIs(m_plan.at(x + dx, y + dy)) == What::Door || whatIs(m_plan.at(x, y)) == What::Door)) continue;
                if (!m_relief.passes(x, y, x + dx, y + dy)) continue;
                // Slantwise past a ledge or stairs a body catches on them
                if (!m_relief.flat() && dx != 0 && dy != 0 && (m_relief.way(x, y) >= 0 || m_relief.way(x + dx, y + dy) >= 0 || !m_relief.passes(x, y, x + dx, y) || !m_relief.passes(x + dx, y, x + dx, y + dy) || !m_relief.passes(x, y, x, y + dy) || !m_relief.passes(x, y + dy, x + dx, y + dy))) continue;
                const u32 next = static_cast<u32>(y + dy) * w + static_cast<u32>(x + dx);
                const f32 cost = best[node.cell] + (dx != 0 && dy != 0 ? 1.41f : 1.0f);
                if (cost >= best[next]) continue;
                best[next] = cost, from[next] = node.cell;
                push({next, cost + guess(x + dx, y + dy)});
            }
        }
    }
    route.ends = best[goal] > 1e8f;
    if (route.ends && !asNear) return;
    Array<Vec3> back;
    if (!route.ends) back.push(to);
    else if (nearest == start) back.push(at(fx, fy));
    for (u32 c = route.ends ? nearest : goal; c != start; c = from[c]) back.push(at(static_cast<i32>(c % w), static_cast<i32>(c / w)));
    for (u32 i = back.size(); i-- > 0;) route.points.push(back[i]);
}

Vec3 Place::way(u32 who, Vec3 from, Vec3 to, f32 radius, bool asNear) {
    const u32 here = m_homes.at(from), there = m_homes.at(to);
    Vec3 next = to;
    if (here != models::Houses::kNone) { // through its rooms, or out of the door
        if (m_homes.way(here, from, here == there ? to : m_homes.gate(here), next)) return next;
        return here == there ? to : m_homes.gate(here);
    }
    if (there == models::Houses::kNone) return wayByCells(who, from, to, radius, asNear);
    const Vec3 gate = m_homes.gate(there);
    if (length(Vec3{gate.x - from.x, 0, gate.z - from.z}) < 0.8f && m_homes.way(there, from, to, next)) return next;
    return wayByCells(who, from, gate, radius, asNear);
}

Vec3 Place::wayByCells(u32 who, Vec3 from, Vec3 to, f32 radius, bool asNear) {
    if (clearLine(from, to, radius)) return to;
    i32 fx, fy, tx, ty;
    cellAt(from, fx, fy), cellAt(to, tx, ty);
    Route* route = nullptr;
    for (Route& r : m_routes) {
        if (r.who == who) route = &r;
    }
    if (!route) m_routes.emplace(), route = &m_routes.back(), route->who = who, route->toX = -1;
    if (route->toX != tx || route->toY != ty || route->age > 1.2f || (route->fromX != fx && route->fromY != fy && route->points.empty())) {
        if (route->toX != tx || route->toY != ty || route->age > 1.2f) find(*route, fx, fy, tx, ty, to, asNear);
        route->toX = tx, route->toY = ty, route->fromX = fx, route->fromY = fy, route->age = 0.0f;
    }
    // As near as one gets: they stand there, with room for others who came along
    if (route->ends && !route->points.empty() && distance(Vec3{route->points.back().x, 0, route->points.back().z}, Vec3{from.x, 0, from.z}) < 1.7f) return from;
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
        if (what == What::Nothing || hidden(cell)) return false;
        if (p.y + 0.3f < m_relief.at(p.x, p.z)) return false; // a hill or a ledge is between them
        // Two walls that are joined at the nearest corner of the cells: the piece between them reaches over that corner
        const i32 cx = static_cast<i32>(floor(p.x / kCell + 0.5f)), cy = static_cast<i32>(floor(p.z / kCell + 0.5f));
        for (i32 down = -1; down <= 1; down += 2) { // down to the right, and down to the left
            const f32 dx = p.x - static_cast<f32>(cx) * kCell, dz = p.z - static_cast<f32>(cy) * kCell;
            if (abs(dx - static_cast<f32>(down) * dz) < 0.55f && joinsAtCorner(down > 0 ? cx - 1 : cx, cy - 1, down, 1)) return false;
        }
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
