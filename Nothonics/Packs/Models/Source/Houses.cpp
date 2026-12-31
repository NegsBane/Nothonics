#include "HouseShape.h"

#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/Log.h>
#include <Nothonics/Navigation/NavMeshBuilder.h>
#include <Nothonics/Geometry/ModelFile.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Platform/Path.h>
#include <Nothonics/Runtime/Game.h>

namespace nt::packs::models {

using namespace runtime;
using ecs::Entity;

namespace {

constexpr f32 kApron = Houses::kAround + 1.6f; // ground around a building that belongs to its ways, m

Vec3 flat(Vec3 v) { return {v.x, 0, v.z}; }

// The way out: from the middle to the door, along the nearer axis
Vec3 outward(Vec3 door, const Aabb& box) {
    const Vec3 off = door - box.center(), half = box.halfExtents();
    return abs(off.z) / half.z >= abs(off.x) / half.x ? Vec3{0, 0, off.z < 0.0f ? -1.0f : 1.0f} : Vec3{off.x < 0.0f ? -1.0f : 1.0f, 0, 0};
}

void addBox(navigation::NavGeometry& level, const Aabb& box, const Mat4& place, u8 area) {
    Vec3 corners[8];
    for (u32 i = 0; i < 8; ++i) corners[i] = {i & 1 ? box.max.x : box.min.x, i & 2 ? box.max.y : box.min.y, i & 4 ? box.max.z : box.min.z};
    static constexpr u32 kFaces[] = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5, 2, 6, 7, 2, 7, 3, 0, 1, 5, 0, 5, 4};
    level.add(corners, kFaces, place, area);
}

// Whether a body has room all the way up there. leans: how far the way goes aside with each meter
bool freeAbove(const geometry::Mesh& walls, Vec3 at, f32 from, f32 to, Vec3 leans = {}, f32 room = 0.35f) {
    const auto upright = [&](Vec3 p) { return p - leans * (p.y - from); };
    for (u32 k = 0; k < 13; ++k) {
        const f32 turn = static_cast<f32>(k) * kTwoPi / 12.0f, x = at.x + (k < 12 ? room * sin(turn) : 0.0f), z = at.z + (k < 12 ? room * cos(turn) : 0.0f);
        for (u32 i = 0; i + 2 < walls.indices.size(); i += 3) {
            const Vec3 a = upright(walls.positions[walls.indices[i]]), b = upright(walls.positions[walls.indices[i + 1]]) - a, c = upright(walls.positions[walls.indices[i + 2]]) - a;
            const f32 area = b.x * c.z - c.x * b.z;
            if (abs(area) < 1e-9f) continue;
            const f32 u = ((x - a.x) * c.z - c.x * (z - a.z)) / area, v = (b.x * (z - a.z) - (x - a.x) * b.z) / area;
            if (u < 0.0f || v < 0.0f || u + v > 1.0f) continue;
            const f32 y = a.y + u * b.y + v * c.y;
            if (y > from && y < to) return false;
        }
    }
    return true;
}

// The ladder that is modeled before where somebody climbs: of all that is there, the pieces that hang together, and among them
// two long rails and what lies across between them
void findRungs(const geometry::ModelData& model, Vec3 ahead, HouseShape::Rungs& ladder) {
    const Vec3 right{-ahead.z, 0, ahead.x};
    const auto local = [&](Vec3 p) { const Vec3 off = p - ladder.foot; return Vec3{dot(off, right), off.y, dot(off, ahead)}; };
    Array<Vec3> points;
    Array<u32> corners;
    for (u32 n = 0; n < model.nodes.size(); ++n) {
        if (model.nodes[n].mesh < 0) continue;
        const Mat4 place = model.worldMatrix(static_cast<i32>(n));
        const geometry::Mesh& mesh = model.meshes[static_cast<u32>(model.nodes[n].mesh)];
        for (u32 i = 0; i + 2 < mesh.indices.size(); i += 3) {
            Vec3 p[3];
            bool near = true;
            for (u32 k = 0; k < 3; ++k) {
                p[k] = local(place.transformPoint(mesh.positions[mesh.indices[i + k]]));
                near = near && abs(p[k].x) < 0.5f && p[k].y > -0.2f && p[k].y < ladder.top.y - ladder.foot.y + 1.3f && p[k].z > -0.1f && p[k].z < 1.5f;
            }
            for (u32 k = 0; near && k < 3; ++k) corners.push(points.size()), points.push(p[k]);
        }
    }
    if (points.empty()) return;
    // What shares a point hangs together
    Array<u32> order, whole;
    for (u32 i = 0; i < points.size(); ++i) order.push(i), whole.push(i);
    const auto key = [&](u32 i) { return points[i]; };
    sort(order.span(), [&](u32 a, u32 b) { const Vec3 p = key(a), q = key(b); return p.x != q.x ? p.x < q.x : p.y != q.y ? p.y < q.y : p.z < q.z; });
    const auto root = [&](u32 i) { while (whole[i] != i) i = whole[i] = whole[whole[i]]; return i; };
    for (u32 i = 1; i < order.size(); ++i) {
        if (points[order[i]] == points[order[i - 1]]) whole[root(order[i])] = root(order[i - 1]);
    }
    for (u32 i = 0; i + 2 < corners.size(); i += 3) whole[root(corners[i + 1])] = root(corners[i]), whole[root(corners[i + 2])] = root(corners[i]);
    Array<Aabb> pieces;
    for (u32 i = 0; i < points.size(); ++i) pieces.push(Aabb::empty());
    for (u32 i = 0; i < points.size(); ++i) pieces[root(i)].expand(points[i]);
    Aabb rails[2];
    bool found[2]{};
    for (const Aabb& piece : pieces) {
        const Vec3 size = piece.max - piece.min, middle = piece.center();
        if (size.y < 1.4f || size.x > 0.16f || size.z > 1.0f || abs(middle.x) < 0.1f) continue;
        found[middle.x > 0.0f] = true, rails[middle.x > 0.0f] = piece;
    }
    if (!found[0] || !found[1]) return;
    const f32 low = max(rails[0].min.y, rails[1].min.y), high = min(rails[0].max.y, rails[1].max.y), thick = 0.03f;
    const auto plane = [&](f32 y) { return lerp(0.5f * (rails[0].min.z + rails[1].min.z) + thick, 0.5f * (rails[0].max.z + rails[1].max.z) - thick, (y - low) / (high - low)); };
    Array<Vec3> rungs;
    for (const Aabb& piece : pieces) {
        const Vec3 size = piece.max - piece.min, middle = piece.center();
        if (size.x > 0.25f && size.x < 0.9f && size.y < 0.09f && size.z < 0.09f && abs(middle.x) < 0.06f && abs(middle.z - plane(middle.y)) < 0.06f) rungs.push(middle);
    }
    if (rungs.size() < 3) return;
    sort(rungs.span(), [](Vec3 a, Vec3 b) { return a.y < b.y; });
    const auto back = [&](Vec3 p) { return ladder.foot + right * p.x + Vec3{0, p.y, 0} + ahead * p.z; };
    const f32 aside = 0.5f * (rails[0].center().x + rails[1].center().x);
    ladder.count = rungs.size(), ladder.width = rails[1].center().x - rails[0].center().x;
    ladder.rung = back(rungs[0]), ladder.next = (back(rungs.back()) - back(rungs[0])) * (1.0f / static_cast<f32>(rungs.size() - 1));
    ladder.ends = back({aside, high, plane(high)});
}

// How many floors have a place that can be reached from there, and how many such places there are
u32 floorsReached(const HouseShape& shape, Vec3 from, u32& places) {
    navigation::PathFinder finder;
    navigation::NavPath path;
    const navigation::NavPoint start = shape.ways.nearest(from, 1.0f);
    u32 reached = 0;
    places = 0;
    for (const Vec3& floor : shape.floors) {
        const u32 before = places;
        for (i32 i = 0; i < 17 * 17; ++i) {
            const navigation::NavPoint on = shape.ways.nearest(floor + Vec3{static_cast<f32>(i % 17 - 8), 0, static_cast<f32>(i / 17 - 8)} * 0.5f, 0.2f);
            if (!on.valid() || abs(on.position.y - floor.y) > 0.25f || !finder.find(shape.ways, start, on, path) || !path.complete) continue;
            ++places;
        }
        reached += places > before;
    }
    return reached;
}

} // namespace

bool readHouse(u32 kind, u32 version, const geometry::ModelData& outside, const geometry::ModelData& inside, const geometry::ModelData& solid, HouseShape& out) {
    const Aabb box = boundsOf(kind, version);
    const auto each = [](const geometry::ModelData& data, auto&& visit) {
        for (u32 n = 0; n < data.nodes.size(); ++n) visit(data.nodes[n], data.worldMatrix(static_cast<i32>(n)));
    };
    navigation::NavGeometry level;
    const geometry::Mesh walls = solid.flatten();
    level.add(walls);
    const Vec3 ground[] = {{box.min.x - kApron, 0, box.min.z - kApron}, {box.max.x + kApron, 0, box.min.z - kApron}, {box.max.x + kApron, 0, box.max.z + kApron}, {box.min.x - kApron, 0, box.max.z + kApron}};
    static constexpr u32 kGround[] = {0, 2, 1, 0, 3, 2};
    level.add(ground, kGround);

    // A leaf reaches from its hinge to the other side of the opening, and opens into the building. Those of barns open outwards.
    const bool outwards = kindName(kind).find("Barn") != StringView::kNotFound;
    each(outside, [&](const geometry::NodeInfo& node, const Mat4& place) {
        if (node.mesh < 0 || !node.name.view().startsWith("leaf")) return;
        const Vec3 hinge = place.columns[3].xyz(), along = flat(place.transformPoint(outside.meshes[static_cast<u32>(node.mesh)].bounds().center()) - hinge);
        const Vec3 middle = hinge + along, across = normalize(Vec3{along.z, 0, -along.x}); // where a turn to the left takes it
        const Vec3 in = -outward(middle, box) * (outwards ? -1.0f : 1.0f);
        HouseShape::Leaf& leaf = out.leaves.emplace();
        leaf.name = Name(node.name.view()), leaf.middle = middle, leaf.side = dot(across, in) < 0.0f ? -1.0f : 1.0f;
    });
    Array<Vec3> feet, tops;
    each(inside, [&](const geometry::NodeInfo& node, const Mat4& place) {
        const StringView name = node.name.view();
        const Vec3 at = place.columns[3].xyz();
        if (name.startsWith("floor")) out.floors.push(at);
        if (name.startsWith("ladder")) (name.endsWith("_a") ? feet : tops).push(at);
        if (!name.startsWith("put_")) return;
        // Furniture is another one each time: as large as the largest
        StringView thing = name.substr(4);
        if (const usize dot = thing.find("."); dot != StringView::kNotFound) thing = thing.substr(0, static_cast<u32>(dot));
        const u32 which = findKind(thing);
        Aabb all = Aabb::empty();
        for (u32 v = 1; v <= versionsOf(which); ++v) all.expand(boundsOf(which, v));
        if (which != kNoKind && all.max.y > 0.15f) addBox(level, all, place, navigation::NavGeometry::kBlocked);
    });
    for (u32 i = 0; i < min(feet.size(), tops.size()); ++i) {
        // One stands before the ladder, and goes up below its hatch: as far ahead as that needs
        const Vec3 ahead = normalize(flat(tops[i] - feet[i]));
        HouseShape::Rungs ladder{.foot = feet[i], .top = tops[i]};
        findRungs(inside, ahead, ladder);
        if (!ladder.count) findRungs(outside, ahead, ladder);
        Vec3 line = feet[i];
        bool found = false;
        if (ladder.count) {
            // As near to it as an arm wants it, and along with it as it leans, if there is room for them through the hatch: for
            // the feet and for the head, which are elsewhere on their way as they pass it
            const Vec3 slope = flat(ladder.next) * (1.0f / ladder.next.y), from = ladder.rung + slope * (feet[i].y - ladder.rung.y);
            const f32 deep = dot(from - feet[i], ahead);
            for (f32 off = 0.36f; !found && off < 0.5f; off += 0.02f) {
                const Vec3 at = feet[i] + ahead * (deep - off);
                found = true;
                for (f32 up = 0.0f; found && up < 1.9f; up += 0.45f) found = freeAbove(walls, at, feet[i].y + 0.2f + up, tops[i].y + up, slope, up > 1.7f ? 0.15f : 0.29f); // a head is less wide
                if (found) line = at, ladder.leans = dot(slope, ahead) * (tops[i].y - feet[i].y);
            }
        }
        for (f32 d = 0.0f; !found && d < 1.2f; d += 0.05f) {
            if (!freeAbove(walls, feet[i] + ahead * d, feet[i].y + 0.2f, tops[i].y + 1.7f)) continue;
            line = feet[i] + ahead * d;
            break;
        }
        ladder.foot = line;
        out.ladders.push(ladder);
        // Nobody walks through its rungs
        addBox(level, Aabb{{-0.35f, 0.05f, 0.3f}, {0.35f, 1.6f, 0.5f}}, Transform{line, Quat::fromAxisAngle({0, 1, 0}, atan2(ahead.x, ahead.z)), Vec3{1.0f}}.toMat4(), navigation::NavGeometry::kBlocked);
    }

    // As far from walls as the rooms allow: the largest distance that does not cost much of what can be reached
    static constexpr f32 kRadius[] = {0.3f, 0.35f};
    u32 all = 0;
    for (const f32 radius : kRadius) {
        const navigation::NavMeshSettings settings{.cellSize = 0.05f, .agentRadius = radius, .agentHeight = 1.9f, .climb = 0.35f, .maxSlope = 58.0f, .tileSize = 64.0f, .borderError = 0.03f, .heightError = 0.1f, .smallestArea = 0.4f};
        navigation::NavMesh mesh;
        if (!navigation::NavMeshBuilder(settings, level).build(mesh)) return false;
        Array<navigation::NavLink> links;
        for (const HouseShape::Rungs& ladder : out.ladders) links.push(navigation::NavLink{.from = ladder.foot, .to = ladder.top, .radius = 0.6f});
        mesh.setLinks(move(links));
        navigation::NavWorld before = move(out.ways);
        out.ways = navigation::NavWorld(navigation::NavWorldDesc{.agentRadius = radius});
        out.ways.add(mesh);
        out.ways.update();
        u32 places = 0;
        const u32 reached = floorsReached(out, Vec3{box.min.x - kApron * 0.5f, 0, box.min.z - kApron * 0.5f}, places);
        if (all && (reached < out.reached || places * 5 < all * 4)) {
            out.ways = move(before);
            break;
        }
        out.reached = reached, all = max(all, places);
    }
    return true;
}

void Houses::create(Engine& engine, ModelLibrary& library) {
    clear();
    m_engine = &engine, m_library = &library;
    if (engine.assets().hasLoader<HouseShape>()) return;
    engine.assets().registerLoader<HouseShape>({
        .load =
            [](HouseShape& shape, asset::LoadContext& context) {
                // Models/Buildings/House_3_solid.glb: also House_3.glb, and House_3_inside.glb if it has rooms
                const StringView path = context.path();
                const usize end = path.find("_solid.glb");
                if (end == StringView::kNotFound) return context.fail("a building is made from its _solid.glb");
                const StringView whole = path.substr(0, static_cast<u32>(end));
                u32 line = whole.size();
                while (line > 0 && whole[line - 1] != '_') --line;
                u32 version = 0;
                for (u32 i = line; i < whole.size(); ++i) version = version * 10 + static_cast<u32>(whole[i] - '0');
                const usize group = whole.find("Models/");
                const u32 first = group == StringView::kNotFound ? 0u : static_cast<u32>(group) + 7u;
                const u32 kind = findKind(whole.substr(first, line - 1 - first));
                if (kind == kNoKind) return context.fail("there is no such building");
                String error;
                const auto file = [&](StringView name, Array<u8>& out) {
                    Span<const u8> bytes;
                    if (!context.file(name, bytes)) return false;
                    for (const u8 b : bytes) out.push(b);
                    return true;
                };
                const String name = String(platform::pathFileName(whole));
                geometry::ModelData outside, inside, solid;
                const bool read = geometry::loadModel(String::format("%s.glb", name.cStr()).view(), file, outside, &error) &&
                                  (!hasExtra(kind, version, Inside) || geometry::loadModel(String::format("%s_inside.glb", name.cStr()).view(), file, inside, &error)) &&
                                  geometry::readModel(path, context.data(), file, solid, &error);
                if (context.waiting()) return false;
                if (!read) return context.fail("%s", error.cStr());
                return readHouse(kind, version, outside, inside, solid, shape) ? true : context.fail("nobody can walk there");
            },
    });
}

void Houses::clear() {
    for (u32 i = 0; i < m_houses.size(); ++i) remove(i);
    m_houses.clear();
}

u32 Houses::add(u32 kind, u32 luck, const Transform& at, const Wish& wish) {
    if (!m_library || kind == kNoKind) return kNone;
    House& house = m_houses.emplace();
    house.kind = kind, house.version = wish.version ? min(wish.version, versionsOf(kind)) : versionBy(kind, luck);
    house.at = at, house.back.rotation = conjugate(at.rotation), house.back.translation = house.back.rotation.rotate(-at.translation);
    house.box = boundsOf(kind, house.version);
    Wish same = wish;
    same.version = house.version;
    house.entity = m_library->place(kind, luck, at, same);
    if (hasExtra(kind, house.version, Solid)) house.shape = m_engine->assets().load<HouseShape>(String::format("Models/%s_%u_solid.glb", String(kindName(kind)).cStr(), house.version).view());
    return m_houses.size() - 1;
}

void Houses::remove(u32 house) {
    House& h = m_houses[house];
    if (!h.entity.isNull()) m_library->remove(h.entity);
    h = House{};
}

bool Houses::ready(u32 house) const { return m_houses[house].shape && m_houses[house].shape.get(); }

void Houses::update(f32 dt, Span<const Vec3> walkers) {
    if (!m_engine) return;
    ecs::World& world = m_engine->world();
    for (House& house : m_houses) {
        const HouseShape* const shape = house.shape ? house.shape.get() : nullptr;
        if (!shape || !world.alive(house.entity)) continue;
        if (!house.climbs) {
            house.climbs = true;
            for (const HouseShape::Rungs& ladder : shape->ladders) ecs::setParent(world, world.create(LocalTransform{}, Ladder{.foot = ladder.foot, .top = ladder.top, .reach = 0.28f, .leans = ladder.leans, .rungs = ladder.count, .rung = ladder.rung, .next = ladder.next, .ends = ladder.ends, .width = ladder.width}), house.entity);
        }
        for (u32 i = 0; i < min(shape->leaves.size(), 4u); ++i) {
            const HouseShape::Leaf& leaf = shape->leaves[i];
            bool wanted = false;
            for (const Vec3& walker : walkers) {
                const Vec3 off = house.back.transformPoint(walker) - leaf.middle;
                wanted = wanted || (length(flat(off)) < 1.9f && abs(off.y) < 1.4f);
            }
            f32& open = house.open[i];
            if (!wanted && open < 0.002f) continue;
            open += ((wanted ? 1.0f : 0.0f) - open) * (1.0f - exp(-(wanted ? 9.0f : 3.0f) * dt));
            if (open < 0.002f) open = 0.0f;
            const Entity shown = findByName(world, house.entity, leaf.name.view());
            if (!shown.isNull()) world.getMut<LocalTransform>(shown)->value.rotation = Quat::fromAxisAngle({0, 1, 0}, leaf.side * 1.6f * open);
        }
    }
}

u32 Houses::at(Vec3 place) const {
    for (u32 i = 0; i < m_houses.size(); ++i) {
        const House& house = m_houses[i];
        if (house.entity.isNull()) continue;
        const Vec3 p = house.back.transformPoint(place);
        if (p.x > house.box.min.x - kAround && p.x < house.box.max.x + kAround && p.z > house.box.min.z - kAround && p.z < house.box.max.z + kAround && p.y < house.box.max.y) return i;
    }
    return kNone;
}

bool Houses::inside(Vec3 place) const {
    const u32 house = at(place);
    if (house == kNone || !hasExtra(m_houses[house].kind, m_houses[house].version, Inside)) return false;
    // Eaves, steps and balconies are part of a building, but not under its roof
    const House& h = m_houses[house];
    const Vec3 p = h.back.transformPoint(place);
    const HouseShape* const shape = h.shape ? h.shape.get() : nullptr;
    const f32 front = shape && !shape->leaves.empty() && outward(shape->leaves[0].middle, h.box).z > 0.0f ? shape->leaves[0].middle.z : h.box.max.z - 0.6f;
    if (p.x < h.box.min.x + 0.6f || p.x > h.box.max.x - 0.6f || p.z < h.box.min.z + 0.6f || p.z > front) return false;
    // A platform or a gallery has a roof, but no walls
    physics::QueryFilter walls;
    walls.kinematics = walls.dynamics = false;
    u32 open = 0;
    for (u32 i = 0; i < 8; ++i) {
        const f32 a = (static_cast<f32>(i) + 0.3f) * kPi * 0.25f;
        physics::RayHit hit;
        open += !m_engine->physics().raycast(place + Vec3{0, 1.7f, 0}, {sin(a), 0, cos(a)}, 14.0f, hit, walls);
    }
    return open < 4;
}

Vec3 Houses::gate(u32 house) const {
    // Main doors look along +z (README of this pack)
    const House& h = m_houses[house];
    const HouseShape* const shape = h.shape ? h.shape.get() : nullptr;
    const Vec3 door = shape && !shape->leaves.empty() ? shape->leaves[0].middle : Vec3{h.box.center().x, 0, h.box.max.z};
    const Vec3 out = shape && !shape->leaves.empty() ? outward(door, h.box) : Vec3{0, 0, 1};
    const Vec3 local = out.x != 0.0f ? Vec3{(out.x > 0.0f ? h.box.max.x : h.box.min.x) + out.x * (kAround + 0.4f), 0, door.z} : Vec3{door.x, 0, (out.z > 0.0f ? h.box.max.z : h.box.min.z) + out.z * (kAround + 0.4f)};
    return h.at.transformPoint(local);
}

bool Houses::crosses(Vec3 from, Vec3 to) const {
    for (const House& house : m_houses) {
        if (house.entity.isNull()) continue;
        const Vec3 a = house.back.transformPoint(from), way = house.back.transformPoint(to) - a;
        f32 first = 0.0f, last = 1.0f;
        const auto cut = [&](f32 start, f32 go, f32 low, f32 high) {
            if (abs(go) < 1e-6f) return void(last = start < low || start > high ? -1.0f : last);
            const f32 p = (low - start) / go, q = (high - start) / go;
            first = max(first, min(p, q)), last = min(last, max(p, q));
        };
        cut(a.x, way.x, house.box.min.x, house.box.max.x), cut(a.z, way.z, house.box.min.z, house.box.max.z), cut(a.y, way.y, house.box.min.y, house.box.max.y);
        if (first <= last) return true;
    }
    return false;
}

bool Houses::way(u32 house, Vec3 from, Vec3 to, Vec3& next) {
    const House& h = m_houses[house];
    const HouseShape* const shape = h.shape ? h.shape.get() : nullptr;
    if (!shape) return false;
    const Vec3 a = h.back.transformPoint(from), b = h.back.transformPoint(to);
    const navigation::NavWorld& ways = shape->ways;
    const navigation::NavPoint goal = ways.nearest(b, 2.0f);
    if (!goal.valid()) return false;
    const auto far = [&](Vec3 start) {
        const navigation::NavPoint p = ways.nearest(start, 1.0f);
        return p.valid() && m_finder.find(ways, p, goal, m_path) && m_path.complete ? m_path.cost : 1e9f;
    };
    for (const HouseShape::Rungs& ladder : shape->ladders) { // already on it: up or down?
        const Vec3 ahead = normalize(flat(ladder.top - ladder.foot)), off = flat(a - ladder.foot);
        const f32 along = dot(off, ahead), deep = length(flat(ladder.top - ladder.foot));
        const f32 leant = ladder.leans * saturate((a.y - ladder.foot.y) / max(ladder.top.y - ladder.foot.y, 0.01f)); // the way up goes with the ladder
        if (length(off - ahead * along) > 0.35f || along - leant < -0.35f || a.y < ladder.foot.y + 0.1f || a.y > ladder.top.y + 0.15f) continue;
        if (a.y > ladder.top.y - 0.3f ? along > deep - 0.15f : along - leant > 0.45f) continue; // above it: over the hatch
        const bool up = far(ladder.top) < far(ladder.foot);
        next = h.at.transformPoint(ladder.foot + ahead * (up ? 2.0f : -2.0f));
        return true;
    }
    const navigation::NavPoint start = ways.nearest(a, 1.5f);
    if (!start.valid() || !m_finder.find(ways, start, goal, m_path) || !m_path.complete || m_path.empty()) return false;
    const Array<navigation::NavPathPoint>& points = m_path.points;
    next = to;
    // Beside the ground that is known, the way begins a little to the side: whoever is as far on as that does not turn back for it
    const f32 beside = length(flat(start.position - a));
    for (u32 i = 0; i < points.size(); ++i) {
        const bool near = length(flat(points[i].position - a)) < (points[i].link.valid() ? 0.22f : 0.1f + beside) && abs(points[i].position.y - a.y) < 0.6f;
        if (near && points[i].link.valid() && i + 1 < points.size()) { // here begins a ladder
            next = h.at.transformPoint(points[i + 1].position);
            return true;
        }
        if (near || i == 0) continue;
        next = h.at.transformPoint(points[i].position);
        return true;
    }
    return true;
}

f32 Houses::floorAt(u32 house, Vec3 place) const {
    const House& h = m_houses[house];
    const HouseShape* const shape = h.shape ? h.shape.get() : nullptr;
    if (!shape) return place.y;
    const Vec3 local = h.back.transformPoint(place);
    const navigation::NavPoint on = shape->ways.nearest(local, 1.5f);
    return on.valid() && length(flat(on.position - local)) < 0.5f ? h.at.transformPoint(on.position).y : place.y;
}

} // namespace nt::packs::models
