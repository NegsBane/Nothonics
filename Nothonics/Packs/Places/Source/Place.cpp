#include <Nothonics/Packs/Places/Place.h>

#include <Nothonics/Math/Scalar.h>

namespace nt::packs::places {

using namespace runtime;
i32 brokenAs(u32 cell);

namespace {
constexpr f32 kThin = 0.25f; // half of a wall of a house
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
    // a, b, c, d around it, seen from the side of the normal
    void quad(render::MaterialId material, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 normal) {
        const u32 first = mesh.positions.size();
        const Vec3 along = abs(normal.y) > 0.6f ? Vec3{1, 0, 0} : normalize(cross(Vec3{0, 1, 0}, normal)), up = abs(normal.y) > 0.6f ? Vec3{0, 0, 1} : Vec3{0, -1, 0};
        const Vec3 corners[] = {a, b, c, d};
        for (const Vec3& p : corners) mesh.positions.push(p), mesh.normals.push(normal), mesh.uvs.push(Vec2{dot(p, along), dot(p, up)}), mesh.tangents.push(Vec4{along.x, along.y, along.z, abs(normal.y) > 0.6f ? -1.0f : 1.0f});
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
    for (Roof& roof : m_roofs) drop(roof.entity);
    for (const Entity e : m_others) drop(e);
    drop(m_marks), m_marks = {};
    m_sections.clear(), m_doors.clear(), m_roofs.clear(), m_others.clear(), m_routes.clear(), m_locked.clear();
    m_torches = 0;
}

void Place::build(Engine& engine, PlaceKit& kit, medieval::MedievalKit& things, const PlacePlan& plan) {
    clear();
    m_engine = &engine, m_kit = &kit, m_things = &things, m_plan = plan;
    m_time = 0.0f;
    engine.unseenLayers |= kBarrierLayer;
    m_across = (plan.width + kSection - 1) / kSection;
    m_sections.resize(m_across * ((plan.height + kSection - 1) / kSection));
    const Vec3 size{static_cast<f32>(plan.width) * kCell, 0, static_cast<f32>(plan.height) * kCell};
    ecs::World& world = engine.world();
    const auto slab = [&](Vec3 at, Vec3 half) { m_others.push(world.create(LocalTransform{Transform::fromTranslation(at)}, Collider{physics::Shape::makeBox(half), {}, {}, false})); };
    if (!plan.inside) { // the land goes on
        Parts land;
        const render::MaterialId grass = kit.ground(plan.around);
        const f32 low = plan.around >= Ground::Water ? -0.22f : 0.0f; // as deep as cells of it
        constexpr f32 kFar = 400.0f;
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
    for (u32 i = 0; i < m_sections.size(); ++i) buildSection(i % m_across, i / m_across);
    if (!plan.inside) buildRoofs();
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
}

void Place::change(u32 x, u32 y, u32 cell) {
    if (!m_plan.has(static_cast<i32>(x), static_cast<i32>(y)) || m_plan.at(static_cast<i32>(x), static_cast<i32>(y)) == cell) return;
    m_plan.set(x, y, cell);
    m_routes.clear();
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
    const f32 high = tall();
    const u32 plain = placeCell("wall");
    Parts parts;
    // What lies below things that have no ground of their own: that of the nearest neighbor
    const auto groundAt = [&](i32 x, i32 y) {
        if (const Ground own = groundOf(m_plan.at(x, y)); own != Ground::Count) {
            if (own != Ground::Grass || m_plan.inside) return own;
            // Under trees and hedges it is as white as beside them
            for (i32 i = 0; i < 9; ++i) {
                if (groundOf(m_plan.at(x + i % 3 - 1, y + i / 3 - 1)) == Ground::Snow) return Ground::Snow;
            }
            return m_plan.around == Ground::Snow ? Ground::Snow : own;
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
    };
    const auto wallOf = [&](u32 cell) { return m_kit->wall(StringView(placeCellName(cell)) == "wall_torch" ? plain : cell, StringView(placeCellName(cell)) == "wall" || StringView(placeCellName(cell)) == "rock" ? m_plan.walls : 0); };
    const auto collide = [&](Vec3 low, Vec3 up, u32 layer = 0) {
        Collider box{physics::Shape::makeBox((up - low) * 0.5f), {}, {}, false};
        if (layer) box.filter.layers = layer;
        section.entities.push(world.create(LocalTransform{Transform::fromTranslation((low + up) * 0.5f)}, box));
    };
    for (i32 y = y0; y < y1; ++y) {
        i32 run = -1; // of solid walls along x: one collider
        for (i32 x = x0; x <= x1; ++x) {
            const u32 cell = x < x1 ? m_plan.at(x, y) : 0;
            const What what = x < x1 ? whatIs(cell) : What::Nothing;
            const bool block = what == What::Wall && (m_plan.inside || solid(placeCellName(cell)));
            if (!block && run >= 0) collide({static_cast<f32>(run) * kCell, 0, static_cast<f32>(y) * kCell}, {static_cast<f32>(x) * kCell, high, static_cast<f32>(y + 1) * kCell}), run = -1;
            if (x == x1 || what == What::Nothing) continue;
            const f32 l = static_cast<f32>(x) * kCell, t = static_cast<f32>(y) * kCell, r = l + kCell, b = t + kCell;
            const Vec3 middle = at(x, y);
            if (block) {
                if (run < 0) run = x;
                const render::MaterialId material = wallOf(cell);
                u32 sides = 0;
                for (u32 k = 0; k < 4; ++k) {
                    const u32 beside = m_plan.at(x + kAround[k][0], y + kAround[k][1]);
                    const What other = whatIs(beside);
                    if (other == What::Nothing || (other == What::Wall && (m_plan.inside || solid(placeCellName(beside))))) continue;
                    sides |= 1u << k;
                }
                if (!m_plan.inside && StringView(placeCellName(cell)) == "rock") { // boulders, not a block. Those in the middle of many are not seen
                    parts.flat(m_kit->ground(groundAt(x, y)), l, t, r, b, 0);
                    if (!sides || m_engine->headless()) continue;
                    const u32 luck = chanceAt(x, y, m_plan.seed + 7);
                    const auto lay = [&](u32 which, Vec3 off, Vec3 size, f32 yaw) {
                        MeshRenderer shown(m_kit->boulders[which % 3], m_kit->stone);
                        shown.materials.push(m_kit->stone);
                        section.entities.push(world.create(LocalTransform{Transform{middle + off, Quat::fromAxisAngle({0, 1, 0}, yaw), size}}, move(shown)));
                    };
                    const f32 big = 1.0f + 0.004f * static_cast<f32>(luck % 90), turn = static_cast<f32>(luck % 628) * 0.01f;
                    lay(luck, {0, 0.35f, 0}, {1.65f, 1.7f * big, 1.6f}, turn);
                    lay(luck / 3, {0.95f * sin(turn * 3.0f), 0.1f, 0.95f * cos(turn * 3.0f)}, Vec3{0.75f * big}, turn + 1.7f);
                    continue;
                }
                if (!m_plan.inside) sides |= 16;
                if (sides) parts.box(material, {l, 0, t}, {r, high + (m_plan.inside ? 0.0f : 1.2f), b}, sides);
                continue;
            }
            if (m_plan.inside) parts.flat(m_kit->ground(Ground::Cave), l, t, r, b, high, false);
            if (what == What::Wall) {
                // A house: thin walls that join their neighbors, on the ground of both sides
                const render::MaterialId material = wallOf(cell);
                for (u32 q = 0; q < 4; ++q) {
                    const i32 dx = q & 1 ? 1 : -1, dy = q & 2 ? 1 : -1;
                    Ground g = Ground::Count;
                    const i32 tries[3][2] = {{x + dx, y + dy}, {x + dx, y}, {x, y + dy}};
                    for (const i32* const c : tries) {
                        if (g == Ground::Count && !wallish(c[0], c[1]) && whatIs(m_plan.at(c[0], c[1])) != What::Nothing) g = groundAt(c[0], c[1]);
                    }
                    if (g >= Ground::Water) g = Ground::Grass;
                    parts.flat(m_kit->ground(g), dx < 0 ? l : middle.x, dy < 0 ? t : middle.z, dx < 0 ? middle.x : r, dy < 0 ? middle.z : b, 0);
                }
                const auto joins = [&](i32 ax, i32 ay) { const What w = whatIs(m_plan.at(ax, ay)); return w == What::Wall || w == What::Door; };
                const bool n = joins(x, y - 1), e = joins(x + 1, y), s = joins(x, y + 1), w = joins(x - 1, y);
                const auto piece = [&](Vec3 low, Vec3 up) { parts.box(material, low, up, 0x1F), collide(low, up); };
                piece({w ? l : middle.x - kThin, 0, middle.z - kThin}, {e ? r : middle.x + kThin, high, middle.z + kThin});
                if (n) piece({middle.x - kThin, 0, t}, {middle.x + kThin, high, middle.z - kThin});
                if (s) piece({middle.x - kThin, 0, middle.z + kThin}, {middle.x + kThin, high, b});
                if (((w && e && !n && !s) || (n && s && !w && !e)) && chanceAt(x, y, m_plan.seed) % 5 < 2) { // a window
                    const bool alongX = w;
                    const Vec3 half = alongX ? Vec3{0.55f, 0.6f, kThin + 0.03f} : Vec3{kThin + 0.03f, 0.6f, 0.55f}, pane = alongX ? Vec3{0.46f, 0.5f, kThin + 0.045f} : Vec3{kThin + 0.045f, 0.5f, 0.46f}, bar = alongX ? Vec3{0.03f, 0.5f, kThin + 0.055f} : Vec3{kThin + 0.055f, 0.5f, 0.03f};
                    const Vec3 c = middle + Vec3{0, 1.75f, 0};
                    parts.box(m_kit->material(1), c - half, c + half), parts.box(m_kit->material(13), c - pane, c + pane), parts.box(m_kit->material(1), c - bar, c + bar);
                }
                continue;
            }
            const Ground ground = groundAt(x, y);
            if (ground >= Ground::Water) {
                const f32 deep = ground == Ground::Ice ? -0.03f : ground == Ground::Pit ? -2.5f : -0.22f;
                parts.flat(m_kit->ground(ground), l, t, r, b, deep);
                for (u32 k = 0; k < 4; ++k) {
                    const u32 beside = m_plan.at(x + kAround[k][0], y + kAround[k][1]);
                    if (!m_plan.inside && m_plan.around == ground && !m_plan.has(x + kAround[k][0], y + kAround[k][1])) continue; // it goes on
                    if (groundOf(beside) == ground && whatIs(beside) == What::Hazard) continue;
                    const Vec3 way{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])}, side{-way.z, 0, way.x}, rim = middle + way * (kCell * 0.5f);
                    parts.quad(m_kit->material(14), rim - side * 1.5f, rim + side * 1.5f, rim + side * 1.5f + Vec3{0, deep, 0}, rim - side * 1.5f + Vec3{0, deep, 0}, -way);
                }
                collide({l + 0.1f, 0, t + 0.1f}, {r - 0.1f, 3.0f, b - 0.1f}, kBarrierLayer);
                if (ground == Ground::Lava && chanceAt(x, y, 3) % 4 == 0) {
                    LightSource light;
                    light.light.color = {1, 0.4f, 0.12f, 1}, light.light.range = 7.0f, light.light.intensity = 260.0f, light.light.castShadows = false;
                    section.entities.push(world.create(LocalTransform{Transform::fromTranslation(middle + Vec3{0, 0.8f, 0})}, light));
                }
                continue;
            }
            parts.flat(m_kit->ground(ground, ground == Ground::Flags ? m_plan.floors : 0), l, t, r, b, 0);
            if (what == What::Door) addDoor(section, x, y);
            else if (what != What::Floor) addThing(section, x, y);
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
    piece({-half, 0, -thick}, {-1.0f, high, thick}, true), piece({1.0f, 0, -thick}, {half, high, thick}, true), piece({-1.0f, 2.6f, -thick}, {1.0f, high, thick}, true);
    section.entities.push(frame.show(*m_engine, m_meshes));
    Door door;
    door.x = x, door.y = y, door.across = across, door.iron = name == "gate" || name == "portcullis" || name == "iron_door", door.locked = isLocked(x, y);
    if (!m_engine->headless()) {
        const bool bars = name == "gate" || name == "portcullis";
        for (u32 side = 0; side < 2; ++side) {
            Parts leaf;
            const f32 m = side ? -1.0f : 1.0f; // from its hinge
            const render::MaterialId main = m_kit->material(door.iron ? 3 : 0), band = m_kit->material(3);
            if (bars) {
                for (u32 i = 0; i < 5; ++i) leaf.box(main, {m * (0.1f + 0.2f * static_cast<f32>(i)) - 0.025f, 0.05f, -0.025f}, {m * (0.1f + 0.2f * static_cast<f32>(i)) + 0.025f, 2.55f, 0.025f});
                for (u32 i = 0; i < 3; ++i) leaf.box(main, {min(0.0f, m), 0.3f + 0.95f * static_cast<f32>(i), -0.035f}, {max(0.0f, m), 0.38f + 0.95f * static_cast<f32>(i), 0.035f});
            } else {
                leaf.box(main, {min(0.02f * m, 0.99f * m), 0.03f, -0.045f}, {max(0.02f * m, 0.99f * m), 2.56f, 0.045f});
                for (u32 i = 0; i < 2; ++i) leaf.box(band, {min(0.02f * m, 0.9f * m), 0.45f + 1.5f * static_cast<f32>(i), -0.055f}, {max(0.02f * m, 0.9f * m), 0.57f + 1.5f * static_cast<f32>(i), 0.055f});
                leaf.box(band, {m * 0.86f - 0.03f, 1.15f, -0.09f}, {m * 0.86f + 0.03f, 1.3f, 0.09f});
            }
            door.leaf[side] = leaf.show(*m_engine, m_meshes);
            section.entities.push(door.leaf[side]);
        }
    }
    const bool locked = door.locked;
    m_doors.push(move(door));
    if (locked) lock(static_cast<u32>(x), static_cast<u32>(y), true);
}

void Place::addThing(Section& section, i32 x, i32 y) {
    const u32 cell = m_plan.at(x, y);
    const StringView name = placeCellName(cell);
    const Vec3 middle = at(x, y);
    ecs::World& world = m_engine->world();
    const u32 luck = chanceAt(x, y, m_plan.seed);
    // With its back to a wall, if there is one
    f32 yaw = 0.0f;
    bool backed = false;
    Vec3 back{};
    for (u32 k = 0; k < 4 && !backed; ++k) {
        if (!wallish(x + kAround[k][0], y + kAround[k][1])) continue;
        back = Vec3{static_cast<f32>(kAround[k][0]), 0, static_cast<f32>(kAround[k][1])}, yaw = atan2(back.x, back.z) + kPi, backed = true;
    }
    const bool passes = whatIs(cell) == What::Ornament;
    if (name == "fence") yaw = whatIs(m_plan.at(x, y - 1)) == What::Thing || whatIs(m_plan.at(x, y + 1)) == What::Thing ? kHalfPi : 0.0f;
    if (name == "rail" || name == "minecart" || name == "bridge" || name == "entrance" || name == "exit" || name == "tunnel") yaw = walkable(m_plan.at(x - 1, y)) && walkable(m_plan.at(x + 1, y)) && !(walkable(m_plan.at(x, y - 1)) && walkable(m_plan.at(x, y + 1))) ? kHalfPi : 0.0f;
    const auto collide = [&](Vec3 half) { section.entities.push(world.create(LocalTransform{Transform{middle + Vec3{0, half.y, 0}, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}}, Collider{physics::Shape::makeBox(half), {}, {}, false})); };
    const auto light = [&](Vec3 at, Vec3 color, f32 nits, f32 range, const render::EffectDesc* effect) {
        LightSource lamp;
        lamp.light.color = {color.x, color.y, color.z, 1}, lamp.light.range = range, lamp.light.intensity = nits, lamp.light.castShadows = false;
        const Entity e = world.create(LocalTransform{Transform::fromTranslation(middle + at)}, lamp);
        if (effect && !m_engine->headless()) world.add(e, EffectPlayer{effect}), world.add(e, LightFlicker{.intensity = nits, .phase = static_cast<f32>(luck % 100)});
        section.entities.push(e);
    };

    if (name == "tree" || name == "ornamental_tree" || name == "pine" || name == "palm") {
        if (!m_engine->headless()) {
            const bool pine = name == "pine" || (name == "tree" && luck % 3 == 0), palm = name == "palm";
            MeshRenderer shown(palm ? m_kit->palm : pine ? m_kit->pine : m_kit->oak, m_kit->bark);
            shown.materials.push(pine ? m_kit->needles : m_kit->leaf);
            section.entities.push(world.create(LocalTransform{Transform{middle + Vec3{0.4f * sin(static_cast<f32>(luck % 63)), 0, 0.4f * cos(static_cast<f32>(luck % 63))}, Quat::fromAxisAngle({0, 1, 0}, static_cast<f32>(luck % 628) * 0.01f), Vec3{0.85f + 0.004f * static_cast<f32>(luck % 100)}}}, move(shown)));
        }
        return collide({0.35f, 2.0f, 0.35f});
    }
    if (const i32 kind = brokenAs(cell); kind >= 0) {
        // Things that break: one or a few of them
        const medieval::Kind which = static_cast<medieval::Kind>(kind);
        const Aabb box = m_things->models.bounds(which);
        const Vec3 size = box.max - box.min;
        const bool many = which == medieval::Kind::Crate || which == medieval::Kind::Barrel || which == medieval::Kind::Vase || which == medieval::Kind::Urn || which == medieval::Kind::Box;
        const Vec3 near = middle + (backed ? back * (kCell * 0.5f - (m_plan.inside ? 0.0f : -kCell * 0.5f + kThin) - size.z * 0.5f - 0.08f) : Vec3{});
        const u32 count = many ? 1 + luck % 3 : 1;
        for (u32 i = 0; i < count; ++i) {
            const f32 a = static_cast<f32>(i) * 2.2f + static_cast<f32>(luck % 7), out = many && count > 1 ? 0.62f * max(size.x, size.z) + 0.05f : 0.0f;
            section.entities.push(m_things->place(which, many ? middle + Vec3{sin(a) * out, 0, cos(a) * out} : near, many ? a : yaw + (backed ? kPi : 0.0f)));
        }
        return;
    }
    if (const render::MeshId mesh = m_kit->model(cell); mesh != render::kInvalidMesh) {
        MeshRenderer shown;
        shown.mesh = mesh, shown.materials = m_kit->paints();
        section.entities.push(world.create(LocalTransform{Transform{middle, Quat::fromAxisAngle({0, 1, 0}, yaw), Vec3{1.0f}}}, move(shown)));
    }
    if (name == "campfire") light({0, 0.45f, 0}, {1, 0.6f, 0.3f}, 420.0f, 9.0f, &m_kit->fire);
    else if (name == "hearth" || name == "forge" || name == "kiln" || name == "smelter" || name == "glassworks") light({0, name == "forge" ? 1.1f : 0.7f, 0}, {1, 0.55f, 0.25f}, 360.0f, 8.0f, &m_kit->embers);
    else if (name == "lantern_post" || name == "candelabrum" || name == "altar" || name == "lantern_string" || name == "midwinter_lights") light({0, 2.0f, 0}, {1, 0.8f, 0.5f}, 170.0f, 7.0f, nullptr);
    else if (name == "glow_crystal" || name == "crystal_lamp" || name == "local_waystone" || name == "base_waystone" || name == "warding") light({0, 1.6f, 0}, {0.55f, 0.85f, 1}, 190.0f, 7.0f, nullptr);
    if (name == "stairs_up") { // steps to walk on
        const Quat turn = Quat::fromAxisAngle({0, 1, 0}, yaw);
        for (u32 i = 0; i < 5; ++i) {
            const f32 high = 0.12f * static_cast<f32>(i + 1);
            section.entities.push(world.create(LocalTransform{Transform{middle + turn.rotate({0, high, 1.1f - 0.5f * static_cast<f32>(i)}), turn, Vec3{1.0f}}}, Collider{physics::Shape::makeBox({1.2f, high, 0.25f}), {}, {}, false}));
        }
    }
    if (passes) return;
    const bool low = name == "bedroll" || name == "clay_pit";
    if (low) return;
    const bool wide = name == "counter" || name == "fence" || name == "hedge" || name == "stable" || name == "cart_shed" || name == "coop" || name == "barn" || name == "sawmill";
    const bool slim = name == "lantern_post" || name == "banner" || name == "candelabrum" || name == "pump" || name == "potted_plant" || name == "trophy" || name == "glow_crystal" || name == "crystal_lamp" || name == "weapon_rack" || name == "loom" || name == "tapestry" || name == "sign" || name == "guild_sign" || name == "grave";
    const bool flat = name == "bed" || name == "table" || name == "bench" || name == "counter" || name == "fence" || name == "campfire" || name == "hedge";
    if (name == "fence") return collide({1.5f, 0.55f, 0.08f});
    if (name == "counter") return collide({1.45f, 0.53f, 0.4f});
    if (name == "bench") return collide({1.0f, 0.24f, 0.23f});
    if (name == "campfire") return collide({0.55f, 0.15f, 0.55f});
    collide({wide ? 1.4f : slim ? 0.35f : 0.95f, flat ? 0.5f : 1.1f, wide ? 1.4f : slim ? 0.3f : 0.7f});
}

// Every house gets a roof that rises from its edges, whatever its shape
void Place::buildRoofs() {
    const i32 w = static_cast<i32>(m_plan.width), h = static_cast<i32>(m_plan.height);
    Array<u8> seen;
    seen.resize(m_plan.width * m_plan.height);
    for (u8& s : seen) s = 0;
    const auto index = [&](i32 x, i32 y) { return static_cast<u32>(y * w + x); };
    const auto shut = [&](i32 x, i32 y) { const What what = whatIs(m_plan.at(x, y)); return what == What::Wall || what == What::Door; };
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (seen[index(x, y)] || shut(x, y) || whatIs(m_plan.at(x, y)) == What::Nothing) continue;
            Array<u32> cells;
            u32 floors = 0, others = 0;
            bool edge = false;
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
            if (edge || floors <= others || cells.size() > 700) continue;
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
            const auto is = [&](i32 a, i32 b) { return a >= 0 && b >= 0 && a < cw && b < ch && covered[static_cast<u32>(b * cw + a)]; };
            Array<f32> heights;
            heights.resize(static_cast<u32>((cw + 1) * (ch + 1)));
            Array<Vec2> shifts;
            shifts.resize(heights.size());
            for (i32 b = 0; b <= ch; ++b) {
                for (i32 a = 0; a <= cw; ++a) {
                    f32 far = 4.0f;
                    for (i32 dy = -5; dy <= 4; ++dy) {
                        for (i32 dx = -5; dx <= 4; ++dx) {
                            if (!is(a + dx, b + dy)) far = min(far, static_cast<f32>(max(dx < 0 ? -dx - 1 : dx, dy < 0 ? -dy - 1 : dy)));
                        }
                    }
                    heights[static_cast<u32>(b * (cw + 1) + a)] = far;
                    const f32 left = is(a - 1, b - 1) || is(a - 1, b) ? 1.0f : 0.0f, right = is(a, b - 1) || is(a, b) ? 1.0f : 0.0f, up = is(a - 1, b - 1) || is(a, b - 1) ? 1.0f : 0.0f, down = is(a - 1, b) || is(a, b) ? 1.0f : 0.0f;
                    shifts[static_cast<u32>(b * (cw + 1) + a)] = far == 0.0f ? Vec2{right - left, down - up} * 0.85f : Vec2{};
                }
            }
            Parts roof;
            const auto point = [&](i32 a, i32 b) {
                const u32 i = static_cast<u32>(b * (cw + 1) + a);
                return Vec3{static_cast<f32>(lx + a) * kCell + shifts[i].x, tall() - 0.05f + heights[i] * 1.35f, static_cast<f32>(ly + b) * kCell + shifts[i].y};
            };
            for (i32 b = 0; b < ch; ++b) {
                for (i32 a = 0; a < cw; ++a) {
                    if (!is(a, b)) continue;
                    const Vec3 p = point(a, b), q = point(a + 1, b), r = point(a + 1, b + 1), s = point(a, b + 1);
                    // Folded along the line that keeps the ridges sharp
                    const auto face = [&](Vec3 i, Vec3 j, Vec3 k) {
                        const Vec3 n = cross(j - i, k - i);
                        if (length(n) < 1e-4f) return;
                        roof.quad(m_kit->roof, i, j, k, k, normalize(n));
                    };
                    if (abs(p.y - r.y) <= abs(q.y - s.y)) face(p, s, r), face(p, r, q);
                    else face(p, s, q), face(q, s, r);
                }
            }
            Roof made;
            made.entity = roof.show(*m_engine, m_meshes);
            made.cells = move(cells);
            m_roofs.push(move(made));
        }
    }
}

void Place::update(f32 dt, Span<const Vec3> walkers, Vec3 seen) {
    m_time += dt;
    ecs::World& world = m_engine->world();
    for (u32 i = 0; i < m_sections.size(); ++i) {
        if (m_sections[i].stale) buildSection(i % m_across, i / m_across);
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
        for (u32 side = 0; side < 2; ++side) {
            if (door.leaf[side].isNull()) continue;
            const f32 m = side ? 1.0f : -1.0f;
            const Vec3 hinge = door.across ? Vec3{0, 0, m} : Vec3{m, 0, 0};
            const f32 rest = door.across ? -kHalfPi : 0.0f;
            world.getMut<LocalTransform>(door.leaf[side])->value = Transform{middle + hinge, Quat::fromAxisAngle({0, 1, 0}, rest + (door.across ? -1.0f : 1.0f) * m * door.side * 1.5f * door.open), Vec3{1.0f}};
        }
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
        if (MeshRenderer* const shown = roof.entity.isNull() ? nullptr : world.getMut<MeshRenderer>(roof.entity)) shown->visible = !in;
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
            if (deep < 0.4f && (off > 1.0f || (door->open < 0.3f && !door->iron))) return false;
        }
    }
    return true;
}

} // namespace nt::packs::places
