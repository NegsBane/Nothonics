#include <Nothonics/Geometry/Fracture.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Destructible.h>

namespace nt::physics {

bool DestructibleData::build(const geometry::Fracture& fracture, u32 maxHullVertices) {
    m_pieces.clear();
    m_bonds.clear();
    bool any = false;
    for (const geometry::FracturePiece& source : fracture.pieces) {
        Piece piece;
        piece.center = source.center;
        // (Hulls are never larger than the piece by much, but pieces of hollow things may be.)
        if (piece.hull.build(source.mesh.positions.span(), maxHullVertices)) piece.volume = source.volume;
        any = any || piece.volume > 0.0f;
        piece.bounds = source.mesh.bounds();
        piece.bounds.min += piece.center;
        piece.bounds.max += piece.center;
        m_pieces.push(static_cast<Piece&&>(piece));
    }
    f32 area = 0.0f;
    for (const geometry::FractureBond& bond : fracture.bonds) {
        m_bonds.push(Bond{bond.a, bond.b, bond.center, bond.area});
        area += bond.area;
    }
    // Where pieces barely touch, their neighbors help to hold: a tap does not crack those.
    m_smallestBond = m_bonds.empty() ? 0.0f : 0.5f * area / static_cast<f32>(m_bonds.size());
    return any;
}

namespace {

// Hits weaker than this part of a bond's strength leave no trace: nothing breaks under its own weight in time.
constexpr f32 kUnharmed = 0.2f;
// A piece just broken off is still wedged between its neighbors: their squeezing is no hit.
constexpr f32 kWedgedSeconds = 0.25f;

u32 findRoot(Array<u32>& parent, u32 i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
}

// How easily a push along n at the point moves the body: 1 / the mass felt there.
f32 yielding(const Body& body, Vec3 point, Vec3 n) {
    if (body.type != BodyType::Dynamic) return 0.0f;
    const Vec3 turn = conjugate(body.rotation).rotate(cross(point - body.centerOfMass(), n));
    return body.inverseMass + dot(turn, body.inverseInertia * turn);
}

} // namespace

Shape Destructible::shapeOf(const Array<u32>& pieces, UniquePtr<CompoundData>& out) const {
    out = makeUnique<CompoundData>();
    for (const u32 p : pieces) {
        const DestructibleData::Piece& piece = m_data.pieces()[p];
        if (piece.volume > 0.0f) out->add(Shape::makeConvexHull(piece.hull), Pose{piece.center, {}});
    }
    out->finish();
    return Shape::makeCompound(*out);
}

Destructible::Destructible(World& world, const DestructibleData& data, const DestructibleDesc& desc) : m_world(world), m_data(data), m_desc(desc) {
    m_damage.resize(data.bonds().size());
    Group whole;
    for (u32 i = 0; i < data.pieces().size(); ++i) {
        whole.pieces.push(i);
        m_groupOf.push(0);
        whole.anchored = whole.anchored || overlaps(data.pieces()[i].bounds, desc.anchors);
    }
    UniquePtr<CompoundData> compound;
    BodyDesc body;
    body.shape = shapeOf(whole.pieces, compound);
    body.type = whole.anchored ? BodyType::Static : BodyType::Dynamic;
    body.position = desc.pose.position;
    body.rotation = desc.pose.rotation;
    body.velocity = desc.velocity;
    body.angularVelocity = desc.angularVelocity;
    f32 volume = 0.0f;
    for (const DestructibleData::Piece& piece : data.pieces()) volume += piece.volume;
    body.mass = max(volume * desc.density, 1e-3f);
    body.material = desc.material;
    body.filter = desc.filter;
    body.userData = desc.userData;
    whole.body = world.createBody(body);
    m_groups.push(static_cast<Group&&>(whole));
    m_compounds.push(static_cast<UniquePtr<CompoundData>&&>(compound));
    separate(); // in case the pieces were not all connected
}

Destructible::~Destructible() {
    for (const Group& group : m_groups) {
        if (m_world.alive(group.body)) m_world.destroyBody(group.body);
    }
}

Pose Destructible::piecePose(u32 piece) const {
    const BodyId id = body(piece);
    const Pose whole = id.valid() && m_world.alive(id) ? m_world.pose(id) : Pose{};
    return whole * Pose{m_data.pieces()[piece].center, {}};
}

void Destructible::harm(u32 group, Vec3 point, f32 impulse, f32 radius) {
    for (u32 i = 0; i < m_data.bonds().size(); ++i) {
        const DestructibleData::Bond& bond = m_data.bonds()[i];
        if (m_damage[i] >= 1.0f || m_groupOf[bond.a] != group || m_groupOf[bond.b] != group) continue;
        const f32 away = max(distance(point, bond.center) - 0.5f * sqrt(bond.area), 0.0f);
        if (away >= radius) continue;
        const f32 part = impulse * square(1.0f - away / radius) / max(m_desc.toughness * max(bond.area, m_data.m_smallestBond), 1e-6f);
        if (part < kUnharmed) continue;
        m_damage[i] += part;
        if (m_damage[i] < 1.0f) continue;
        ++m_brokenBonds;
        m_changed = true;
    }
}

void Destructible::damage(Vec3 point, f32 impulse, f32 radius) {
    for (u32 g = 0; g < m_groups.size(); ++g) {
        if (m_world.alive(m_groups[g].body)) harm(g, m_world.pose(m_groups[g].body).toLocal(point), impulse, radius);
    }
    separate();
}

void Destructible::shatter() {
    for (f32& d : m_damage) {
        if (d >= 1.0f) continue;
        d = 1.0f;
        ++m_brokenBonds;
        m_changed = true;
    }
    separate();
}

void Destructible::separate() {
    if (m_brokenBonds > 0 && !m_changed) return;
    m_changed = false;
    Array<u32> parent;
    for (u32 i = 0; i < m_groupOf.size(); ++i) parent.push(i);
    for (u32 i = 0; i < m_data.bonds().size(); ++i) {
        const DestructibleData::Bond& bond = m_data.bonds()[i];
        if (m_damage[i] >= 1.0f || m_groupOf[bond.a] == kGone || m_groupOf[bond.b] == kGone) continue;
        const u32 a = findRoot(parent, bond.a), b = findRoot(parent, bond.b);
        parent[max(a, b)] = min(a, b);
    }
    const u32 before = m_groups.size();
    for (u32 g = 0; g < before; ++g) {
        // The parts of this group; the first piece of each is its root.
        Array<Group> parts;
        for (const u32 piece : m_groups[g].pieces) {
            const u32 root = findRoot(parent, piece);
            u32 index = 0;
            while (index < parts.size() && parts[index].pieces[0] != root) ++index;
            if (index == parts.size()) parts.push(Group{});
            parts[index].pieces.push(piece);
        }
        if (parts.size() < 2) continue;
        u32 largest = 0;
        f32 most = -1.0f;
        for (u32 i = 0; i < parts.size(); ++i) {
            f32 volume = 0.0f;
            for (const u32 p : parts[i].pieces) {
                volume += m_data.pieces()[p].volume;
                parts[i].anchored = parts[i].anchored || (m_groups[g].anchored && overlaps(m_data.pieces()[p].bounds, m_desc.anchors));
            }
            // What stays keeps the body, and with it whatever is attached.
            if (volume + (parts[i].anchored ? 1e6f : 0.0f) > most) {
                most = volume + (parts[i].anchored ? 1e6f : 0.0f);
                largest = i;
            }
        }
        const BodyId old = m_groups[g].body;
        const Body was = m_world.body(old);
        for (u32 i = 0; i < parts.size(); ++i) {
            Group& part = parts[i];
            UniquePtr<CompoundData> compound;
            f32 volume = 0.0f;
            for (const u32 p : part.pieces) volume += m_data.pieces()[p].volume;
            const u32 index = i == largest ? g : m_groups.size();
            for (const u32 p : part.pieces) m_groupOf[p] = index;
            if (volume <= 0.0f) { // nothing to collide with
                for (const u32 p : part.pieces) m_groupOf[p] = kGone;
                continue;
            }
            const f32 mass = max(volume * m_desc.density, 1e-3f);
            const BodyType type = part.anchored ? BodyType::Static : BodyType::Dynamic;
            const Shape shape = shapeOf(part.pieces, compound);
            if (i == largest) {
                part.body = old;
                m_world.setShape(old, shape);
                if (type != was.type || type == BodyType::Dynamic) m_world.setType(old, type, mass);
            } else {
                BodyDesc desc;
                desc.shape = shape;
                desc.type = type;
                desc.position = was.position;
                desc.rotation = was.rotation;
                desc.mass = mass;
                desc.material = m_desc.material;
                desc.filter = was.filter;
                desc.userData = m_desc.userData;
                part.body = m_world.createBody(desc);
            }
            if (type == BodyType::Dynamic) {
                const Vec3 center = m_world.body(part.body).centerOfMass();
                m_world.setVelocity(part.body, was.velocity + cross(was.angularVelocity, center - was.centerOfMass()));
                m_world.setAngularVelocity(part.body, was.angularVelocity);
                // What stood still took the hit for the pieces: now they feel it, as if they had been hit themselves.
                // (Something fixed takes a larger impulse than something that gives way: the hitter gets the rest back.)
                for (const Hit& hit : m_hits) {
                    if (was.type != BodyType::Static || !(hit.body == old)) continue;
                    f32 nearest = kMaxF32;
                    u32 piece = 0;
                    const Vec3 local = was.pose().toLocal(hit.point);
                    for (const Group& other : parts) {
                        for (const u32 p : other.pieces) {
                            if (const f32 d = distanceSquared(local, m_data.pieces()[p].center); d < nearest) {
                                nearest = d;
                                piece = p;
                            }
                        }
                    }
                    for (const u32 p : part.pieces) {
                        if (p != piece) continue;
                        f32 share = 1.0f;
                        if (m_world.alive(hit.other)) {
                            const Vec3 n = normalize(hit.impulse);
                            const f32 hitter = yielding(m_world.body(hit.other), hit.point, n);
                            if (hitter > 0.0f) share = hitter / (hitter + yielding(m_world.body(part.body), hit.point, n));
                            if (hitter > 0.0f) m_world.applyImpulseAt(hit.other, hit.impulse * (1.0f - share), hit.point);
                        }
                        m_world.applyImpulseAt(part.body, hit.impulse * share, hit.point);
                    }
                }
            }
            if (i == largest) {
                m_groups[g] = static_cast<Group&&>(part);
                m_compounds[g] = static_cast<UniquePtr<CompoundData>&&>(compound);
            } else {
                m_groups.push(static_cast<Group&&>(part));
                m_compounds.push(static_cast<UniquePtr<CompoundData>&&>(compound));
            }
        }
    }
}

bool Destructible::update(f32 dt) {
    m_hits.clear();
    for (Group& group : m_groups) group.age += dt;
    auto groupWith = [&](BodyId id) {
        if (m_world.body(id).userData == m_desc.userData) {
            for (u32 g = 0; g < m_groups.size(); ++g) {
                if (m_groups[g].body == id) return g;
            }
        }
        return kGone;
    };
    for (const Contact& contact : m_world.contacts()) {
        if (contact.pointCount == 0 || contact.impulse <= 0.0f) continue;
        const u32 groups[2] = {groupWith(contact.a), groupWith(contact.b)};
        if (groups[0] != kGone && groups[1] != kGone && min(m_groups[groups[0]].age, m_groups[groups[1]].age) < kWedgedSeconds) continue;
        for (u32 side = 0; side < 2; ++side) {
            const u32 g = groups[side];
            if (g == kGone || m_groups[g].pieces.size() < 2) continue;
            const BodyId id = m_groups[g].body;
            Vec3 point{};
            for (u32 k = 0; k < contact.pointCount; ++k) point += contact.points[k] / static_cast<f32>(contact.pointCount);
            m_hits.push({point, contact.normal * (side == 0 ? -contact.impulse : contact.impulse), id, side == 0 ? contact.b : contact.a});
            harm(g, m_world.pose(id).toLocal(point), contact.impulse, m_desc.crackRadius);
        }
    }
    const bool broke = m_changed;
    if (broke) separate();
    m_hits.clear();
    if (m_desc.debrisSeconds > 0.0f) {
        for (u32 g = 0; g < m_groups.size();) {
            Group& group = m_groups[g];
            if (group.anchored || group.pieces.size() != 1 || group.age < m_desc.debrisSeconds) {
                ++g;
                continue;
            }
            m_world.destroyBody(group.body);
            m_groupOf[group.pieces[0]] = kGone;
            m_groups.removeAtSwap(g);
            m_compounds.removeAtSwap(g);
            if (g < m_groups.size()) {
                for (const u32 p : m_groups[g].pieces) m_groupOf[p] = g;
            }
        }
    }
    return broke;
}

} // namespace nt::physics
