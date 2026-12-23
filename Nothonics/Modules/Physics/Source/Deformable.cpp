#include <Nothonics/Core/Algorithm.h>
#include <Nothonics/Core/HashMap.h>
#include <Nothonics/Geometry/Bvh.h>
#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>
#include <Nothonics/Physics/Deformable.h>

#include "Collision.h"

namespace nt::physics {

// --- Building ---------------------------------------------------------------------------------------------

void Deformable::clear() {
    ++m_version;
    m_positions.clear();
    m_previous.clear();
    m_velocities.clear();
    m_rest.clear();
    m_inverseMass.clear();
    m_distances.clear();
    m_tetrahedra.clear();
    m_triangles.clear();
    m_attachments.clear();
    m_normals.clear();
    m_collisions.clear();
    m_nearPairs.clear();
    m_limbs.clear();
    m_limbsBefore.clear();
    m_nearLimbs.clear();
}

u32 Deformable::addParticle(Vec3 position, f32 mass) {
    m_positions.push(position);
    m_previous.push(position);
    m_velocities.push(Vec3{});
    m_inverseMass.push(mass > 0.0f ? 1.0f / mass : 0.0f);
    return m_positions.size() - 1;
}

void Deformable::addDistance(u32 a, u32 b, f32 compliance) { m_distances.push(Distance{a, b, distance(m_positions[a], m_positions[b]), compliance}); }

void Deformable::addStrut(u32 a, u32 b, f32 least, f32 compliance) { m_distances.push(Distance{a, b, least, compliance, 0.0f, true}); }

void Deformable::addVolume(u32 a, u32 b, u32 c, u32 d, f32 compliance) {
    const Vec3 p = m_positions[a];
    m_tetrahedra.push(Tetrahedron{{a, b, c, d}, dot(cross(m_positions[b] - p, m_positions[c] - p), m_positions[d] - p), compliance});
}

void Deformable::finish() { m_rest = m_positions; }

void Deformable::release(u32 particle) {
    for (u32 i = 0; i < m_attachments.size(); ++i) {
        if (m_attachments[i].particle != particle) continue;
        m_inverseMass[particle] = m_attachments[i].inverseMass;
        m_attachments.removeAt(i);
        return;
    }
}

void Deformable::pin(u32 particle) { pinTo(particle, m_positions[particle]); }

void Deformable::pinTo(u32 particle, Vec3 position) {
    for (Attachment& a : m_attachments) {
        if (a.particle != particle || a.body.valid()) continue;
        a.point = position;
        return;
    }
    release(particle);
    m_attachments.push(Attachment{particle, {}, position, m_inverseMass[particle]});
    m_inverseMass[particle] = 0.0f;
}

void Deformable::attach(u32 particle, const World& world, BodyId body) {
    release(particle);
    m_attachments.push(Attachment{particle, body, world.pose(body).toLocal(m_positions[particle]), m_inverseMass[particle]});
    m_inverseMass[particle] = 0.0f;
}

u32 Deformable::tear(Vec3 point, f32 radius) {
    u32 kept = 0;
    const u32 before = m_triangles.size();
    for (u32 t = 0; t + 2 < before; t += 3) {
        const u32 a = m_triangles[t], b = m_triangles[t + 1], c = m_triangles[t + 2];
        if (distanceSquared((m_positions[a] + m_positions[b] + m_positions[c]) / 3.0f, point) < radius * radius) continue;
        m_triangles[kept++] = a, m_triangles[kept++] = b, m_triangles[kept++] = c;
    }
    if (kept == before) return 0;
    m_triangles.resize(kept);
    ++m_version;
    return (before - kept) / 3;
}

f32 Deformable::crossing(Vec3 from, Vec3 to) const {
    f32 first = 2.0f;
    const Vec3 way = to - from;
    if (!overlaps(bounds().inflated(0.01f), Aabb{min(from, to), max(from, to)})) return first;
    for (u32 t = 0; t + 2 < m_triangles.size(); t += 3) {
        const Vec3 a = m_positions[m_triangles[t]], u = m_positions[m_triangles[t + 1]] - a, v = m_positions[m_triangles[t + 2]] - a;
        const Vec3 p = cross(way, v), s = from - a, q = cross(s, u);
        const f32 det = dot(u, p);
        if (abs(det) < 1e-9f) continue;
        const f32 x = dot(s, p) / det, y = dot(way, q) / det, part = dot(v, q) / det;
        if (x >= 0.0f && y >= 0.0f && x + y <= 1.0f && part >= 0.0f && part <= 1.0f) first = min(first, part);
    }
    return first;
}

void Deformable::applyImpulse(u32 particle, Vec3 impulse) { m_velocities[particle] += impulse * m_inverseMass[particle]; }

void Deformable::translate(Vec3 offset) {
    for (Vec3& p : m_positions) p += offset;
    for (Vec3& p : m_previous) p += offset;
    for (Attachment& a : m_attachments) {
        if (!a.body.valid()) a.point += offset;
    }
    for (RoundedCone& c : m_limbs) c.a += offset, c.b += offset;
    for (RoundedCone& c : m_limbsBefore) c.a += offset, c.b += offset;
}

void Deformable::place(Span<const Vec3> positions) {
    const u32 count = min(m_positions.size(), static_cast<u32>(positions.size()));
    for (u32 i = 0; i < count; ++i) {
        m_positions[i] = m_previous[i] = positions[i];
        m_velocities[i] = {};
    }
    for (Attachment& a : m_attachments) {
        if (!a.body.valid()) a.point = m_positions[a.particle];
    }
    m_limbsBefore.clear();
}

void Deformable::setLimbs(Span<const RoundedCone> limbs) {
    m_limbs.clear();
    for (const RoundedCone& c : limbs) m_limbs.push(c);
}

// --- Simulation -------------------------------------------------------------------------------------------

Aabb Deformable::bounds() const {
    Aabb box = Aabb::empty();
    for (const Vec3& p : m_positions) box.expand(p);
    return box;
}

void Deformable::findCollisions(const World& world, f32 dt) {
    m_collisions.clear();
    if (!settings.collideWorld) return;
    // Bodies near the particles' paths; each particle gets a plane at the closest surface.
    Aabb box = bounds();
    f32 fastest = 0.0f;
    for (const Vec3& v : m_velocities) fastest = max(fastest, lengthSquared(v));
    const f32 reach = settings.thickness + sqrt(fastest) * dt + ::nt::length(world.gravity()) * dt * dt;
    box = box.inflated(reach);
    QueryFilter filter;
    filter.layers = settings.filter.mask;
    filter.ignoreGroup = settings.filter.group;
    filter.ignore = settings.ignore;
    world.overlapBounds(box, [&](BodyId id) {
        const Body& body = world.body(id);
        if ((body.filter.mask & settings.filter.layers) == 0) return;
        const Aabb near = body.bounds;
        for (u32 i = 0; i < m_positions.size(); ++i) {
            if (m_inverseMass[i] == 0.0f) continue;
            const f32 margin = max(::nt::length(m_velocities[i] - body.velocityAt(m_positions[i])) * dt, 0.5f * settings.thickness) + 1e-3f;
            const Vec3 p = m_positions[i];
            if (!near.inflated(margin + settings.thickness).contains(p)) continue;
            collision::ManifoldSet set;
            collision::collide(body.shape, body.pose(), Shape::makeSphere(settings.thickness), Pose{p, {}}, margin, set);
            for (u32 m = 0; m < set.count; ++m) {
                const collision::Manifold& manifold = set.items[m];
                const Vec3 surface = manifold.points[0].position - manifold.normal * (0.5f * manifold.points[0].separation);
                m_collisions.push(Collision{i, manifold.normal, dot(manifold.normal, surface) + settings.thickness, body.velocityAt(surface),
                                            body.type == BodyType::Dynamic ? id : BodyId{}});
            }
        }
    }, filter);
}

bool pushOut(const RoundedCone& cone, f32 margin, Vec3& point, Vec3* normal, f32* along) {
    const Vec3 axis = cone.b - cone.a;
    const f32 size = lengthSquared(axis), t = size > 0.0f ? saturate(dot(point - cone.a, axis) / size) : 0.0f;
    const Vec3 center = cone.a + axis * t, out = point - center;
    const f32 radius = nt::lerp(cone.radiusA, cone.radiusB, t) + margin, d2 = lengthSquared(out);
    if (d2 >= radius * radius) return false;
    const f32 d = sqrt(d2);
    const Vec3 n = d > 1e-6f ? out / d : Vec3{0, 1, 0};
    point = center + n * radius;
    if (normal) *normal = n;
    if (along) *along = t;
    return true;
}

// Which particles could touch which limbs during this step.
void Deformable::findLimbs(f32 dt) {
    m_nearLimbs.clear();
    if (m_limbsBefore.size() != m_limbs.size()) m_limbsBefore = m_limbs;
    for (u32 l = 0; l < m_limbs.size(); ++l) {
        const RoundedCone &from = m_limbsBefore[l], &to = m_limbs[l];
        const f32 radius = max(max(from.radiusA, from.radiusB), max(to.radiusA, to.radiusB)) + settings.thickness;
        Aabb box = Aabb::empty();
        box.expand(from.a), box.expand(from.b), box.expand(to.a), box.expand(to.b);
        box = box.inflated(radius);
        for (u32 i = 0; i < m_positions.size(); ++i) {
            if (m_inverseMass[i] > 0.0f && box.inflated(::nt::length(m_velocities[i]) * dt + 0.02f).contains(m_positions[i])) m_nearLimbs.push(NearLimb{i, l});
        }
    }
}

void Deformable::findSelfCollisions(f32 dt) {
    m_nearPairs.clear();
    if (!settings.selfCollision) return;
    const f32 cell = settings.thickness * 2.0f;
    const f32 inverse = 1.0f / cell;
    // Particles sorted by grid cell.
    struct Entry {
        u64 key;
        u32 particle;
    };
    Array<Entry> entries;
    entries.reserve(m_positions.size());
    auto keyOf = [](i32 x, i32 y, i32 z) {
        return (static_cast<u64>(static_cast<u32>(x + (1 << 20)) & 0x1FFFFFu) << 42) | (static_cast<u64>(static_cast<u32>(y + (1 << 20)) & 0x1FFFFFu) << 21) |
               (static_cast<u32>(z + (1 << 20)) & 0x1FFFFFu);
    };
    auto cellOf = [&](f32 x) { return static_cast<i32>(floor(x * inverse)); };
    for (u32 i = 0; i < m_positions.size(); ++i) {
        const Vec3 p = m_positions[i];
        entries.push(Entry{keyOf(cellOf(p.x), cellOf(p.y), cellOf(p.z)), i});
    }
    sort(entries.span(), [](const Entry& a, const Entry& b) { return a.key != b.key ? a.key < b.key : a.particle < b.particle; });
    const f32 thickness = settings.thickness;
    for (const Entry& e : entries) {
        const Vec3 p = m_positions[e.particle];
        const i32 cx = cellOf(p.x), cy = cellOf(p.y), cz = cellOf(p.z);
        for (i32 x = cx - 1; x <= cx + 1; ++x) {
            for (i32 y = cy - 1; y <= cy + 1; ++y) {
                // The three cells along z are consecutive keys.
                const u64 first = keyOf(x, y, cz - 1), last = keyOf(x, y, cz + 1);
                u32 low = 0, high = entries.size();
                while (low < high) {
                    const u32 middle = (low + high) / 2;
                    if (entries[middle].key < first) low = middle + 1;
                    else high = middle;
                }
                for (; low < entries.size() && entries[low].key <= last; ++low) {
                    const u32 other = entries[low].particle;
                    if (other <= e.particle) continue;
                    // Neighbors in the cloth are closer than this from the start.
                    if (!m_rest.empty() && distanceSquared(m_rest[e.particle], m_rest[other]) < square(1.5f * thickness)) continue;
                    const f32 reach = thickness + ::nt::length(m_velocities[e.particle] - m_velocities[other]) * dt;
                    if (distanceSquared(p, m_positions[other]) < reach * reach) m_nearPairs.push(NearPair{e.particle, other});
                }
            }
        }
    }
}

void Deformable::step(World& world, f32 dt) {
    if (dt <= 0.0f || m_positions.empty()) return;
    findCollisions(world, dt);
    findSelfCollisions(dt);
    findLimbs(dt);
    m_time = modulo(m_time + dt, 1000.0f);
    const u32 substeps = max(settings.substeps, 1u);
    const f32 h = dt / static_cast<f32>(substeps);
    const f32 keep = 1.0f / (1.0f + settings.damping * h);
    const Vec3 gravity = world.gravity();
    const u32 count = m_positions.size();
    // Dynamic bodies respond within the step, so that light ones do not get more of a push than it takes.
    // Their changes are handed to the world at the end.
    struct Mover {
        BodyId body;
        Vec3 center, velocity, angularVelocity; // velocities at the start of the step
        f32 inverseMass;
        Mat3 inverseInertia;
        f32 contacts = 0.0f; // particles sharing its mass
        Vec3 shift{}, turn{};                   // moved so far
        Vec3 impulse{}, moment{};
        Vec3 displacement(Vec3 point) const { return shift + cross(turn, point - center); }
        f32 inverseMassAt(Vec3 point, Vec3 n) const {
            const Vec3 arm = cross(point - center, n);
            return inverseMass + dot(arm, inverseInertia * arm);
        }
        void push(Vec3 j, Vec3 point, f32 h) {
            const Vec3 m = cross(point - center, j);
            impulse += j;
            moment += m;
            shift += j * (inverseMass * h);
            turn += inverseInertia * m * h;
        }
    };
    Array<Mover> movers;
    HashMap<u32, u32> moverOf;
    auto mover = [&](BodyId id) -> u32 {
        if (!id.valid() || !world.alive(id) || world.body(id).type != BodyType::Dynamic) return kMaxU32;
        const auto result = moverOf.insert(id.index, movers.size());
        if (result.inserted) {
            const Body& body = world.body(id);
            const Mat3 r = body.rotation.toMat3();
            Mover m;
            m.body = id;
            m.center = body.centerOfMass();
            m.velocity = body.velocity;
            m.angularVelocity = body.angularVelocity;
            m.inverseMass = body.inverseMass;
            m.inverseInertia = r * body.inverseInertia * transpose(r);
            movers.push(m);
        }
        return *result.value;
    };
    Array<u32> collisionMover, attachmentMover;
    for (const Collision& c : m_collisions) {
        const u32 m = mover(c.body);
        collisionMover.push(m);
    }
    Array<Vec3> attachmentStart, attachmentPush;
    attachmentPush.resize(m_attachments.size());
    for (const Attachment& a : m_attachments) {
        const u32 m = mover(a.body);
        attachmentMover.push(m);
        if (m != kMaxU32) {
            movers[m].contacts += 1.0f;
            m_positions[a.particle] = world.pose(a.body).toWorld(a.point);
        }
        attachmentStart.push(m_positions[a.particle]);
    }
    // Six times the volume, and how it changes with each corner.
    auto volumeGradient = [&](const Tetrahedron& c, Vec3 (&g)[4]) {
        const Vec3 p0 = m_positions[c.v[0]], p1 = m_positions[c.v[1]] - p0, p2 = m_positions[c.v[2]] - p0, p3 = m_positions[c.v[3]] - p0;
        g[1] = cross(p2, p3);
        g[2] = cross(p3, p1);
        g[3] = cross(p1, p2);
        g[0] = -(g[1] + g[2] + g[3]);
        return dot(g[3], p3);
    };

    for (u32 s = 0; s < substeps; ++s) {
        // Wind pushes on the triangles facing it.
        if (settings.airResistance > 0.0f && settings.wind != Vec3{}) {
            for (u32 t = 0; t + 2 < m_triangles.size(); t += 3) {
                const u32 a = m_triangles[t], b = m_triangles[t + 1], c = m_triangles[t + 2];
                Vec3 air = settings.wind - (m_velocities[a] + m_velocities[b] + m_velocities[c]) / 3.0f;
                if (settings.turbulence > 0.0f) {
                    // Whirls that drift along: a few waves that never meet in the same way
                    const Vec3 p = m_positions[a];
                    const f32 w = m_time * kTwoPi, strength = settings.turbulence * ::nt::length(air);
                    air += Vec3{sin(p.x * 3.1f + p.y * 5.3f + p.z * 2.3f + w * 1.31f) + sin(p.y * 9.7f - p.z * 4.1f - w * 2.17f),
                                0.4f * sin(p.x * 4.7f - p.y * 3.9f + w * 1.73f),
                                sin(p.z * 3.7f + p.y * 4.9f - p.x * 2.9f + w * 1.57f) + sin(p.x * 8.3f + p.y * 6.1f - w * 2.41f)} * (0.5f * strength);
                }
                const Vec3 scaled = cross(m_positions[b] - m_positions[a], m_positions[c] - m_positions[a]); // twice the area
                const f32 size = ::nt::length(scaled);
                if (size <= 0.0f) continue;
                const Vec3 impulse = scaled * (dot(air, scaled) / size * 0.5f * settings.airResistance * h / 3.0f);
                m_velocities[a] += impulse * m_inverseMass[a];
                m_velocities[b] += impulse * m_inverseMass[b];
                m_velocities[c] += impulse * m_inverseMass[c];
            }
        }
        for (u32 i = 0; i < count; ++i) {
            m_previous[i] = m_positions[i];
            if (m_inverseMass[i] == 0.0f) continue;
            m_velocities[i] = (m_velocities[i] + gravity * h) * keep;
            m_positions[i] += m_velocities[i] * h;
        }
        const f32 t = static_cast<f32>(s + 1) / static_cast<f32>(substeps);
        for (Mover& m : movers) {
            m.shift += (m.velocity + m.impulse * m.inverseMass + gravity * (h * static_cast<f32>(s + 1))) * h;
            m.turn += (m.angularVelocity + m.inverseInertia * m.moment) * h;
        }
        for (u32 i = 0; i < m_attachments.size(); ++i) {
            const Attachment& a = m_attachments[i];
            if (attachmentMover[i] != kMaxU32) {
                // Goes with the body, and stands for a share of its mass while the constraints are solved.
                const Mover& m = movers[attachmentMover[i]];
                const Vec3 arm = attachmentStart[i] - m.center;
                m_positions[a.particle] = attachmentStart[i] + m.displacement(attachmentStart[i]);
                m_inverseMass[a.particle] = (m.inverseMass + lengthSquared(arm) * (m.inverseInertia.columns[0].x + m.inverseInertia.columns[1].y + m.inverseInertia.columns[2].z) / 3.0f) * m.contacts;
                continue;
            }
            const Vec3 target = a.body.valid() && world.alive(a.body) ? world.pose(a.body).toWorld(a.point) : (a.body.valid() ? m_positions[a.particle] : a.point);
            m_positions[a.particle] = lerp(attachmentStart[i], target, t);
        }
        const f32 inverseH2 = 1.0f / (h * h);
        // Forwards, then backwards: in one direction only, the order of the constraints would pump
        // energy into stiff cloth.
        auto solveDistance = [&](Distance& c) {
            const f32 wa = m_inverseMass[c.a], wb = m_inverseMass[c.b];
            const Vec3 d = m_positions[c.b] - m_positions[c.a];
            const f32 l = ::nt::length(d);
            if (l <= 0.0f || wa + wb == 0.0f || (c.least && l >= c.rest)) return;
            const f32 alpha = c.compliance * inverseH2;
            const f32 change = (l - c.rest - alpha * c.lambda) / (wa + wb + alpha);
            c.lambda += change;
            const Vec3 move = d * (change / l);
            m_positions[c.a] += move * wa;
            m_positions[c.b] -= move * wb;
        };
        auto solveVolume = [&](Tetrahedron& c) {
            Vec3 g[4];
            const f32 volume6 = volumeGradient(c, g);
            const f32 alpha = c.compliance * inverseH2;
            f32 w = alpha;
            for (u32 k = 0; k < 4; ++k) w += m_inverseMass[c.v[k]] * lengthSquared(g[k]);
            if (w <= 0.0f) return;
            const f32 change = (c.rest - volume6 - alpha * c.lambda) / w;
            c.lambda += change;
            for (u32 k = 0; k < 4; ++k) m_positions[c.v[k]] += g[k] * (change * m_inverseMass[c.v[k]]);
        };
        for (Distance& c : m_distances) {
            c.lambda = 0.0f;
            solveDistance(c);
        }
        for (Tetrahedron& c : m_tetrahedra) {
            c.lambda = 0.0f;
            solveVolume(c);
        }
        for (u32 i = m_tetrahedra.size(); i-- > 0;) solveVolume(m_tetrahedra[i]);
        for (u32 i = m_distances.size(); i-- > 0;) solveDistance(m_distances[i]);
        for (u32 i = 0; i < m_attachments.size(); ++i) {
            if (attachmentMover[i] == kMaxU32) continue;
            const u32 particle = m_attachments[i].particle;
            Mover& m = movers[attachmentMover[i]];
            const Vec3 moved = m_positions[particle] - attachmentStart[i] - m.displacement(attachmentStart[i]);
            if (m_inverseMass[particle] > 0.0f) attachmentPush[i] = moved / (m_inverseMass[particle] * h);
            m_inverseMass[particle] = 0.0f;
        }
        for (u32 i = 0; i < m_attachments.size(); ++i) {
            if (attachmentMover[i] != kMaxU32) movers[attachmentMover[i]].push(attachmentPush[i], attachmentStart[i], h);
        }
        for (const NearPair& pair : m_nearPairs) {
            const Vec3 d = m_positions[pair.b] - m_positions[pair.a];
            const f32 l = ::nt::length(d), wa = m_inverseMass[pair.a], wb = m_inverseMass[pair.b];
            if (l >= settings.thickness || l <= 0.0f || wa + wb == 0.0f) continue;
            const Vec3 move = d * ((settings.thickness - l) / (l * (wa + wb)));
            m_positions[pair.a] -= move * wa;
            m_positions[pair.b] += move * wb;
        }
        for (const NearLimb& near : m_nearLimbs) {
            const RoundedCone &from = m_limbsBefore[near.limb], &to = m_limbs[near.limb];
            const auto at = [&](f32 when) { return RoundedCone{nt::lerp(from.a, to.a, when), nt::lerp(from.b, to.b, when), nt::lerp(from.radiusA, to.radiusA, when), nt::lerp(from.radiusB, to.radiusB, when)}; };
            Vec3& p = m_positions[near.particle];
            const Vec3 before = p;
            Vec3 normal;
            f32 along = 0.0f;
            if (!pushOut(at(t), settings.thickness, p, &normal, &along)) continue;
            // It drags the cloth along by friction.
            const Vec3 carried = nt::lerp(to.a - from.a, to.b - from.b, along) / static_cast<f32>(substeps);
            Vec3 sliding = p - m_previous[near.particle] - carried;
            sliding -= normal * dot(sliding, normal);
            const f32 slides = ::nt::length(sliding), holds = settings.friction * ::nt::length(p - before);
            if (slides > 0.0f) p -= sliding * min(1.0f, holds / slides);
        }
        for (u32 i = 0; i < m_collisions.size(); ++i) {
            const Collision& c = m_collisions[i];
            Mover* m = collisionMover[i] == kMaxU32 ? nullptr : &movers[collisionMover[i]];
            Vec3& p = m_positions[c.particle];
            const Vec3 surfaceMove = m ? m->displacement(p) : c.surfaceVelocity * (h * static_cast<f32>(s + 1));
            const f32 depth = c.offset + dot(c.normal, surfaceMove) - dot(c.normal, p);
            if (depth <= 0.0f) continue;
            const f32 w = m_inverseMass[c.particle];
            if (w <= 0.0f) continue;
            const f32 push = depth / (w + (m ? m->inverseMassAt(p, c.normal) : 0.0f));
            // Friction: take back the sliding, up to a fraction of the push.
            const Vec3 surfaceVelocity = m ? m->velocity + m->impulse * m->inverseMass + cross(m->angularVelocity + m->inverseInertia * m->moment, p - m->center) : c.surfaceVelocity;
            Vec3 sliding = p - m_previous[c.particle] - surfaceVelocity * h;
            sliding -= c.normal * dot(sliding, c.normal);
            const f32 distance = ::nt::length(sliding);
            Vec3 total = c.normal * push;
            if (distance > 0.0f) {
                const Vec3 direction = sliding / distance;
                total -= direction * min(settings.friction * push, distance / (w + (m ? m->inverseMassAt(p, direction) : 0.0f)));
            }
            const Vec3 at = p;
            p += total * w;
            if (m) m->push(total / -h, at, h);
        }
        for (u32 i = 0; i < count; ++i) m_velocities[i] = (m_positions[i] - m_previous[i]) / h;
    }
    m_limbsBefore = m_limbs;
    for (const Mover& m : movers) {
        // A body at rest is not woken by the weight of a cloth lying on it.
        const Body& body = world.body(m.body);
        const f32 small = 0.2f * ::nt::length(gravity) * dt;
        if (!body.awake && ::nt::length(m.impulse) * body.inverseMass < small) continue;
        world.applyImpulse(m.body, m.impulse);
        world.applyAngularImpulse(m.body, m.moment);
        // The world will move it by its final velocity for the whole step. Make it end up where the
        // cloth holds it: stiff cloth would otherwise jerk it back every time.
        if (m.contacts > 0.0f) {
            const Vec3 velocity = m.velocity + m.impulse * m.inverseMass + gravity * dt;
            world.nudge(m.body, m.shift - velocity * dt, m.turn - (m.angularVelocity + m.inverseInertia * m.moment) * dt);
        }
    }
}

// --- Results ----------------------------------------------------------------------------------------------

Span<const Vec3> Deformable::normals() {
    m_normals.resize(m_positions.size());
    for (Vec3& n : m_normals) n = {};
    for (u32 t = 0; t + 2 < m_triangles.size(); t += 3) {
        const u32 a = m_triangles[t], b = m_triangles[t + 1], c = m_triangles[t + 2];
        const Vec3 n = cross(m_positions[b] - m_positions[a], m_positions[c] - m_positions[a]);
        m_normals[a] += n;
        m_normals[b] += n;
        m_normals[c] += n;
    }
    for (Vec3& n : m_normals) n = normalize(n);
    return m_normals.span();
}

f32 Deformable::volume() const {
    f32 sum = 0.0f;
    for (const Tetrahedron& t : m_tetrahedra) {
        const Vec3 p = m_positions[t.v[0]];
        sum += dot(cross(m_positions[t.v[1]] - p, m_positions[t.v[2]] - p), m_positions[t.v[3]] - p);
    }
    return sum / 6.0f;
}
f32 Deformable::restVolume() const {
    f32 sum = 0.0f;
    for (const Tetrahedron& t : m_tetrahedra) sum += t.rest;
    return sum / 6.0f;
}
f32 Deformable::length(u32 index) const { return distance(m_positions[m_distances[index].a], m_positions[m_distances[index].b]); }

// --- Cloth ------------------------------------------------------------------------------------------------

void makeClothGrid(Deformable& out, u32 columns, u32 rows, f32 spacing, f32 massPerArea, const Pose& pose, f32 bendCompliance) {
    NT_ASSERT(columns >= 2 && rows >= 2, "A cloth needs at least 2 x 2 particles");
    out.clear();
    const f32 mass = massPerArea * spacing * spacing;
    for (u32 y = 0; y < rows; ++y) {
        for (u32 x = 0; x < columns; ++x) out.addParticle(pose.toWorld(Vec3{static_cast<f32>(x) * spacing, -static_cast<f32>(y) * spacing, 0}), mass);
    }
    auto at = [&](u32 x, u32 y) { return y * columns + x; };
    for (u32 y = 0; y < rows; ++y) {
        for (u32 x = 0; x < columns; ++x) {
            if (x + 1 < columns) out.addDistance(at(x, y), at(x + 1, y));
            if (y + 1 < rows) out.addDistance(at(x, y), at(x, y + 1));
            if (x + 1 < columns && y + 1 < rows) { // shear, and the surface
                out.addDistance(at(x, y), at(x + 1, y + 1), 1e-5f);
                out.addDistance(at(x + 1, y), at(x, y + 1), 1e-5f);
                out.addTriangle(at(x, y), at(x, y + 1), at(x + 1, y + 1));
                out.addTriangle(at(x, y), at(x + 1, y + 1), at(x + 1, y));
            }
            if (x + 2 < columns) out.addDistance(at(x, y), at(x + 2, y), bendCompliance);
            if (y + 2 < rows) out.addDistance(at(x, y), at(x, y + 2), bendCompliance);
        }
    }
    out.finish();
}

void makeClothMesh(Deformable& out, Span<const Vec3> positions, Span<const u32> indices, f32 massPerArea, f32 bendCompliance) {
    out.clear();
    Array<f32> mass;
    mass.resize(static_cast<u32>(positions.size()));
    for (u32 t = 0; t + 2 < indices.size(); t += 3) {
        const Vec3 a = positions[indices[t]], b = positions[indices[t + 1]], c = positions[indices[t + 2]];
        const f32 third = length(cross(b - a, c - a)) * 0.5f * massPerArea / 3.0f;
        for (u32 k = 0; k < 3; ++k) mass[indices[t + k]] += third;
    }
    for (u32 i = 0; i < positions.size(); ++i) out.addParticle(positions[i], mass[i]);
    HashMap<u64, u32> edges; // edge -> the opposite vertex of its first triangle
    auto key = [](u32 a, u32 b) { return (static_cast<u64>(min(a, b)) << 32) | max(a, b); };
    for (u32 t = 0; t + 2 < indices.size(); t += 3) {
        out.addTriangle(indices[t], indices[t + 1], indices[t + 2]);
        for (u32 k = 0; k < 3; ++k) {
            const u32 a = indices[t + k], b = indices[t + (k + 1) % 3], opposite = indices[t + (k + 2) % 3];
            const auto result = edges.insert(key(a, b), opposite);
            if (result.inserted) out.addDistance(a, b);
            else if (*result.value != opposite) out.addDistance(*result.value, opposite, bendCompliance);
        }
    }
    out.finish();
}

// --- Soft bodies ------------------------------------------------------------------------------------------

namespace {

// Builds the solid cells of a lattice: particles at the used corners, five tetrahedra per cell
// (mirrored in every other cell, so that their edges match), and the outer faces as triangles.
struct Lattice {
    u32 nx, ny, nz;
    Vec3 origin;
    Vec3 size; // of a cell
    Array<u8> solid;
    Array<u32> corner; // particle at each corner

    bool filled(i32 x, i32 y, i32 z) const {
        return x >= 0 && y >= 0 && z >= 0 && x < static_cast<i32>(nx) && y < static_cast<i32>(ny) && z < static_cast<i32>(nz) &&
               solid[(static_cast<u32>(z) * ny + static_cast<u32>(y)) * nx + static_cast<u32>(x)] != 0;
    }
    u32 cornerIndex(u32 x, u32 y, u32 z) const { return (z * (ny + 1) + y) * (nx + 1) + x; }

    void build(Deformable& out, f32 mass, f32 compliance, const Pose& pose) {
        corner.clear();
        corner.resize((nx + 1) * (ny + 1) * (nz + 1));
        for (u32& c : corner) c = kMaxU32;
        // Each particle gets the mass of an eighth of the cells around it.
        u32 cells = 0;
        for (u8 s : solid) cells += s;
        const f32 eighth = mass / static_cast<f32>(max(cells, 1u) * 8);
        for (u32 z = 0; z <= nz; ++z) {
            for (u32 y = 0; y <= ny; ++y) {
                for (u32 x = 0; x <= nx; ++x) {
                    u32 around = 0;
                    for (u32 k = 0; k < 8; ++k) {
                        around += filled(static_cast<i32>(x) - static_cast<i32>(k & 1), static_cast<i32>(y) - static_cast<i32>((k >> 1) & 1), static_cast<i32>(z) - static_cast<i32>(k >> 2)) ? 1u : 0u;
                    }
                    if (around == 0) continue;
                    const Vec3 p = origin + size * Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)};
                    corner[cornerIndex(x, y, z)] = out.addParticle(pose.toWorld(p), eighth * static_cast<f32>(around));
                }
            }
        }
        constexpr u8 kTets[2][5][4] = {{{0, 1, 2, 4}, {3, 2, 1, 7}, {5, 4, 7, 1}, {6, 7, 4, 2}, {1, 2, 4, 7}},
                                       {{1, 3, 0, 5}, {2, 0, 3, 6}, {4, 6, 5, 0}, {7, 5, 6, 3}, {0, 5, 3, 6}}};
        constexpr u8 kEdges[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
        HashSet<u64> edges;
        for (u32 z = 0; z < nz; ++z) {
            for (u32 y = 0; y < ny; ++y) {
                for (u32 x = 0; x < nx; ++x) {
                    const i32 ix = static_cast<i32>(x), iy = static_cast<i32>(y), iz = static_cast<i32>(z);
                    if (!filled(ix, iy, iz)) continue;
                    u32 c[8];
                    for (u32 k = 0; k < 8; ++k) c[k] = corner[cornerIndex(x + (k & 1), y + ((k >> 1) & 1), z + (k >> 2))];
                    for (const u8(&t)[4] : kTets[(x + y + z) & 1]) {
                        out.addVolume(c[t[0]], c[t[1]], c[t[2]], c[t[3]], 0.0f);
                        for (const u8(&e)[2] : kEdges) {
                            const u32 a = c[t[e[0]]], b = c[t[e[1]]];
                            if (edges.insert((static_cast<u64>(min(a, b)) << 32) | max(a, b))) out.addDistance(a, b, compliance);
                        }
                    }
                    auto quad = [&](u32 p, u32 q, u32 r, u32 s) {
                        out.addTriangle(c[p], c[q], c[r]);
                        out.addTriangle(c[p], c[r], c[s]);
                    };
                    if (!filled(ix + 1, iy, iz)) quad(1, 3, 7, 5);
                    if (!filled(ix - 1, iy, iz)) quad(0, 4, 6, 2);
                    if (!filled(ix, iy + 1, iz)) quad(2, 6, 7, 3);
                    if (!filled(ix, iy - 1, iz)) quad(0, 1, 5, 4);
                    if (!filled(ix, iy, iz + 1)) quad(4, 5, 7, 6);
                    if (!filled(ix, iy, iz - 1)) quad(0, 2, 3, 1);
                }
            }
        }
        out.finish();
    }
};

} // namespace

void makeSoftBox(Deformable& out, Vec3 halfExtents, u32 cells, f32 mass, const Pose& pose, f32 compliance) {
    out.clear();
    cells = max(cells, 1u);
    Lattice lattice{cells, cells, cells, -halfExtents, halfExtents * (2.0f / static_cast<f32>(cells)), {}, {}};
    lattice.solid.resize(cells * cells * cells);
    for (u8& s : lattice.solid) s = 1;
    lattice.build(out, mass, compliance, pose);
}

bool makeSoftMesh(Deformable& out, Span<const Vec3> positions, Span<const u32> indices, u32 resolution, f32 mass, f32 compliance, Array<SoftBinding>* binding) {
    out.clear();
    if (positions.empty() || indices.size() < 12) return false;
    Aabb box = Aabb::fromPoints(positions.data(), positions.size());
    const f32 cell = maxComponent(box.size()) / static_cast<f32>(max(resolution, 2u));
    if (cell <= 0.0f) return false;
    const Vec3 size = box.size();
    Lattice lattice{static_cast<u32>(ceil(size.x / cell - 1e-3f)), static_cast<u32>(ceil(size.y / cell - 1e-3f)), static_cast<u32>(ceil(size.z / cell - 1e-3f)), {}, Vec3{cell}, {}, {}};
    lattice.nx = max(lattice.nx, 1u);
    lattice.ny = max(lattice.ny, 1u);
    lattice.nz = max(lattice.nz, 1u);
    lattice.origin = box.center() - Vec3{static_cast<f32>(lattice.nx), static_cast<f32>(lattice.ny), static_cast<f32>(lattice.nz)} * (0.5f * cell);
    lattice.solid.resize(lattice.nx * lattice.ny * lattice.nz);
    // A cell is solid when its center is inside: count the surface crossings along +x (slightly
    // skewed, to miss edges and corners).
    geometry::Bvh bvh;
    geometry::buildTriangleBvh(bvh, positions, indices);
    const Vec3 direction = normalize(Vec3{1.0f, 0.00137f, 0.00091f});
    u32 filled = 0;
    for (u32 z = 0; z < lattice.nz; ++z) {
        for (u32 y = 0; y < lattice.ny; ++y) {
            for (u32 x = 0; x < lattice.nx; ++x) {
                const Vec3 p = lattice.origin + Vec3{static_cast<f32>(x) + 0.5f, static_cast<f32>(y) + 0.5f, static_cast<f32>(z) + 0.5f} * cell;
                u32 crossings = 0;
                Vec3 from = p;
                geometry::RayHit hit;
                while (crossings < 64 && geometry::raycastTriangles(bvh, positions, indices, from, direction, kMaxF32, hit)) {
                    ++crossings;
                    from += direction * (hit.t + cell * 1e-3f);
                }
                if ((crossings & 1) == 0) continue;
                lattice.solid[(z * lattice.ny + y) * lattice.nx + x] = 1;
                ++filled;
            }
        }
    }
    if (filled == 0) return false;
    lattice.build(out, mass, compliance, Pose{});
    if (!binding) return true;
    // Tie each vertex to a corner of the nearest solid cell and that corner's three neighbors in the cell.
    binding->clear();
    for (const Vec3& v : positions) {
        const Vec3 g = (v - lattice.origin) / cell;
        i32 best[3] = {};
        f32 nearest = kMaxF32;
        const i32 bx = static_cast<i32>(floor(g.x)), by = static_cast<i32>(floor(g.y)), bz = static_cast<i32>(floor(g.z));
        for (i32 reach = 1; reach <= static_cast<i32>(max(lattice.nx, max(lattice.ny, lattice.nz))) + 1 && nearest == kMaxF32; ++reach) {
            for (i32 z = bz - reach; z <= bz + reach; ++z) {
                for (i32 y = by - reach; y <= by + reach; ++y) {
                    for (i32 x = bx - reach; x <= bx + reach; ++x) {
                        if (!lattice.filled(x, y, z)) continue;
                        const Vec3 low{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)};
                        const f32 d = distanceSquared(clamp(g, low, low + Vec3{1.0f}), g);
                        if (d >= nearest) continue;
                        nearest = d;
                        best[0] = x;
                        best[1] = y;
                        best[2] = z;
                    }
                }
            }
        }
        const Vec3 f = g - Vec3{static_cast<f32>(best[0]), static_cast<f32>(best[1]), static_cast<f32>(best[2])};
        // The nearest corner and its three neighbors span the cell: v = c + sum (n_i - c) w_i.
        const u32 flip = (f.x > 0.5f ? 1u : 0u) | (f.y > 0.5f ? 2u : 0u) | (f.z > 0.5f ? 4u : 0u);
        auto particle = [&](u32 k) { return lattice.corner[lattice.cornerIndex(static_cast<u32>(best[0]) + (k & 1), static_cast<u32>(best[1]) + ((k >> 1) & 1), static_cast<u32>(best[2]) + (k >> 2))]; };
        const Vec3 w{(flip & 1) ? 1.0f - f.x : f.x, (flip & 2) ? 1.0f - f.y : f.y, (flip & 4) ? 1.0f - f.z : f.z};
        binding->push(SoftBinding{{particle(flip), particle(flip ^ 1), particle(flip ^ 2), particle(flip ^ 4)}, {1.0f - w.x - w.y - w.z, w.x, w.y, w.z}});
    }
    return true;
}

void deformMesh(const Deformable& body, Span<const SoftBinding> binding, Span<Vec3> positions) {
    const Span<const Vec3> particles = body.positions();
    for (u32 i = 0; i < binding.size(); ++i) {
        Vec3 p{};
        for (u32 k = 0; k < 4; ++k) p += particles[binding[i].particles[k]] * binding[i].weights[k];
        positions[i] = p;
    }
}

} // namespace nt::physics
