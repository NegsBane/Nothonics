#include <Nothonics/Physics/World.h>

#include "Collision.h"

namespace nt::physics {

bool World::accepts(const QueryFilter& filter, u32 index) const {
    const Body& body = m_bodies[index];
    if ((body.filter.layers & filter.layers) == 0 || (body.trigger && !filter.triggers)) return false;
    if (filter.ignore.index == index && filter.ignore.generation == body.generation) return false;
    for (const BodyId id : filter.ignoreAlso) {
        if (id.index == index && id.generation == body.generation) return false;
    }
    if (filter.ignoreGroup != 0 && body.filter.group == filter.ignoreGroup) return false;
    switch (body.type) {
    case BodyType::Static: return filter.statics;
    case BodyType::Kinematic: return filter.kinematics;
    case BodyType::Dynamic: return filter.dynamics;
    }
    return false;
}

bool World::raycast(Vec3 origin, Vec3 direction, f32 maxDistance, RayHit& hit, const QueryFilter& filter) const {
    u32 best = BodyId::kInvalid;
    collision::RayResult nearest{maxDistance, {}, 0};
    auto visit = [&](u32 index, f32 tMax) {
        collision::RayResult r;
        if (!accepts(filter, index) || !collision::raycastShape(m_bodies[index].shape, m_bodies[index].pose(), origin, direction, tMax, r)) return tMax;
        // Equal distances: the lower index, so that the answer does not depend on the tree.
        if (best == BodyId::kInvalid || r.t < nearest.t || (r.t == nearest.t && index < best)) {
            best = index;
            nearest = r;
        }
        return max(r.t, 1e-20f);
    };
    if (filter.statics) m_staticTree.raycast(origin, direction, maxDistance, {}, visit);
    if (filter.kinematics || filter.dynamics) m_movingTree.raycast(origin, direction, best == BodyId::kInvalid ? maxDistance : nearest.t, {}, visit);
    if (best == BodyId::kInvalid) return false;
    hit = RayHit{idOf(best), nearest.t, origin + direction * nearest.t, nearest.normal, nearest.child};
    return true;
}

void World::raycastAll(Vec3 origin, Vec3 direction, f32 maxDistance, FunctionRef<void(const RayHit&)> visit, const QueryFilter& filter) const {
    auto test = [&](u32 index, f32 tMax) {
        collision::RayResult r;
        if (accepts(filter, index) && collision::raycastShape(m_bodies[index].shape, m_bodies[index].pose(), origin, direction, maxDistance, r)) {
            visit(RayHit{idOf(index), r.t, origin + direction * r.t, r.normal, r.child});
        }
        return tMax;
    };
    m_staticTree.raycast(origin, direction, maxDistance, {}, test);
    m_movingTree.raycast(origin, direction, maxDistance, {}, test);
}

bool World::shapeCast(const Shape& shape, const Pose& start, Vec3 displacement, ShapeHit& hit, const QueryFilter& filter) const {
    const Aabb box = shape.bounds(start);
    u32 best = BodyId::kInvalid;
    collision::CastResult nearest{1.0f, {}, {}};
    auto visit = [&](u32 index, f32 tMax) {
        collision::CastResult r;
        if (!accepts(filter, index) || !collision::castShape(shape, start, displacement, m_bodies[index].shape, m_bodies[index].pose(), r)) return tMax;
        if (best == BodyId::kInvalid || r.t < nearest.t || (r.t == nearest.t && index < best)) {
            best = index;
            nearest = r;
        }
        return max(min(tMax, r.t), 1e-20f);
    };
    // The displacement as the ray's direction: distances along it are fractions.
    const Vec3 extents = box.halfExtents() + Vec3{2e-3f};
    m_staticTree.raycast(box.center(), displacement, 1.0f, extents, visit);
    m_movingTree.raycast(box.center(), displacement, best == BodyId::kInvalid ? 1.0f : max(nearest.t, 1e-20f), extents, visit);
    if (best == BodyId::kInvalid) return false;
    hit = ShapeHit{idOf(best), nearest.t, nearest.position, nearest.normal};
    return true;
}

void World::overlapBounds(const Aabb& box, FunctionRef<void(BodyId)> visit, const QueryFilter& filter) const {
    auto test = [&](u32 index) {
        if (accepts(filter, index) && nt::overlaps(m_bodies[index].bounds, box)) visit(idOf(index));
        return true;
    };
    m_staticTree.query(box, test);
    m_movingTree.query(box, test);
}

void World::overlap(const Shape& shape, const Pose& pose, FunctionRef<void(const OverlapHit&)> visit, const QueryFilter& filter, f32 margin) const {
    overlapBounds(shape.bounds(pose).inflated(margin), [&](BodyId id) {
        const Body& body = m_bodies[id.index];
        collision::ManifoldSet set;
        collision::collide(body.shape, body.pose(), shape, pose, margin, set);
        for (u32 i = 0; i < set.count; ++i) {
            const collision::Manifold& m = set.items[i];
            u32 deepest = 0;
            for (u32 k = 1; k < m.count; ++k) {
                if (m.points[k].separation < m.points[deepest].separation) deepest = k;
            }
            visit(OverlapHit{id, m.normal, -m.points[deepest].separation, m.points[deepest].position});
        }
    }, filter);
}

bool World::overlaps(const Shape& shape, const Pose& pose, const QueryFilter& filter) const {
    bool any = false;
    overlap(shape, pose, [&](const OverlapHit&) { any = true; }, filter);
    return any;
}

} // namespace nt::physics
