#include "Collision.h"

#include <Nothonics/Math/Intersection.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::physics::collision {

namespace {

// In the shape's own space.
bool raycastLocal(const Shape& shape, Vec3 origin, Vec3 direction, f32 maxT, RayResult& out) {
    out.child = 0;
    const Ray ray{origin, direction};
    f32 t;
    switch (shape.type) {
    case Shape::Type::Sphere: {
        if (!nt::raycast(ray, Sphere{{}, shape.sphere.radius}, t) || t > maxT) return false;
        out.t = t;
        out.normal = t > 0.0f ? normalize(ray.at(t)) : -direction;
        return true;
    }
    case Shape::Type::Capsule: {
        const Vec3 end{0, shape.capsule.halfHeight, 0};
        if (!nt::raycast(ray, Capsule{-end, end, shape.capsule.radius}, t) || t > maxT) return false;
        const Vec3 p = ray.at(t);
        out.t = t;
        out.normal = t > 0.0f ? normalize(p - Vec3{0, clamp(p.y, -end.y, end.y), 0}) : -direction;
        return true;
    }
    case Shape::Type::Box:
    case Shape::Type::ConvexHull: {
        f32 enter = 0.0f, leave = maxT;
        Vec3 normal = -direction;
        auto plane = [&](Vec3 n, f32 offset) {
            const f32 distance = dot(n, origin) - offset, speed = dot(n, direction);
            if (speed == 0.0f) return distance <= 0.0f;
            const f32 hit = -distance / speed;
            if (speed < 0.0f) {
                if (hit > enter) {
                    enter = hit;
                    normal = n;
                }
            } else {
                leave = min(leave, hit);
            }
            return enter <= leave;
        };
        if (shape.type == Shape::Type::Box) {
            for (u32 axis = 0; axis < 3; ++axis) {
                Vec3 n{};
                n[axis] = 1.0f;
                if (!plane(n, shape.box.halfExtents[axis]) || !plane(-n, shape.box.halfExtents[axis])) return false;
            }
        } else {
            for (const HullFace& face : shape.hull->faces()) {
                if (!plane(face.normal, face.offset)) return false;
            }
        }
        out.t = enter;
        out.normal = normal;
        return true;
    }
    case Shape::Type::TriangleMesh: {
        auto intersect = [&](u32 triangle, f32 tMax) {
            Vec3 p[3];
            shape.mesh->triangle(triangle, p);
            if (dot(cross(p[1] - p[0], p[2] - p[0]), direction) >= 0.0f) return kMaxF32; // from behind
            f32 hit;
            return nt::raycast(ray, Triangle{p[0], p[1], p[2]}, hit) && hit < tMax ? hit : kMaxF32;
        };
        u32 triangle;
        if (!shape.mesh->bvh().raycast(origin, direction, maxT, intersect, t, triangle)) return false;
        Vec3 p[3];
        shape.mesh->triangle(triangle, p);
        out.t = t;
        out.normal = normalize(cross(p[1] - p[0], p[2] - p[0]));
        out.child = triangle;
        return true;
    }
    case Shape::Type::Heightfield: {
        // Walk the cells under the ray.
        const HeightfieldShape& f = shape.heightfield;
        const Aabb box{Vec3{0, f.minHeight, 0}, Vec3{static_cast<f32>(f.columns - 1) * f.spacing, f.maxHeight, static_cast<f32>(f.rows - 1) * f.spacing}};
        f32 t0 = 0.0f, t1 = maxT;
        for (u32 axis = 0; axis < 3; ++axis) {
            if (direction[axis] == 0.0f) {
                if (origin[axis] < box.min[axis] || origin[axis] > box.max[axis]) return false;
                continue;
            }
            const f32 a = (box.min[axis] - origin[axis]) / direction[axis], b = (box.max[axis] - origin[axis]) / direction[axis];
            t0 = max(t0, min(a, b));
            t1 = min(t1, max(a, b));
        }
        if (t0 > t1 + 1e-4f) return false;
        const Vec3 start = ray.at(t0);
        i32 x = static_cast<i32>(clamp(floor(start.x / f.spacing), 0.0f, static_cast<f32>(f.columns - 2)));
        i32 z = static_cast<i32>(clamp(floor(start.z / f.spacing), 0.0f, static_cast<f32>(f.rows - 2)));
        const i32 stepX = direction.x > 0.0f ? 1 : -1, stepZ = direction.z > 0.0f ? 1 : -1;
        auto crossing = [&](i32 cell, i32 step, f32 o, f32 d) { return d == 0.0f ? kMaxF32 : (static_cast<f32>(cell + (step > 0 ? 1 : 0)) * f.spacing - o) / d; };
        for (;;) {
            f32 best = kMaxF32;
            auto visit = [&](const Vec3(&p)[3], u8) {
                const Vec3 n = cross(p[1] - p[0], p[2] - p[0]);
                f32 hit;
                if (dot(n, direction) < 0.0f && nt::raycast(ray, Triangle{p[0], p[1], p[2]}, hit) && hit < best) {
                    best = hit;
                    out.normal = normalize(n);
                }
            };
            const Vec3 cell{(static_cast<f32>(x) + 0.5f) * f.spacing, 0.0f, (static_cast<f32>(z) + 0.5f) * f.spacing};
            heightfieldTriangles(f, Aabb{Vec3{cell.x, -kMaxF32, cell.z}, Vec3{cell.x, kMaxF32, cell.z}}, visit);
            if (best <= maxT) {
                out.t = best;
                return true;
            }
            const f32 nextX = crossing(x, stepX, origin.x, direction.x), nextZ = crossing(z, stepZ, origin.z, direction.z);
            if (min(nextX, nextZ) > t1) return false;
            if (nextX < nextZ) x += stepX;
            else z += stepZ;
            if (x < 0 || z < 0 || x > static_cast<i32>(f.columns) - 2 || z > static_cast<i32>(f.rows) - 2) return false;
        }
    }
    case Shape::Type::Compound: {
        const Span<const CompoundData::Child> children = shape.compound->children();
        bool hit = false;
        auto intersect = [&](u32 child, f32 tMax) {
            RayResult r;
            if (!raycastShape(children[child].shape, children[child].pose, origin, direction, tMax, r)) return kMaxF32;
            if (!hit || r.t < out.t) {
                hit = true;
                out.t = r.t;
                out.normal = r.normal;
                out.child = child;
            }
            return r.t;
        };
        u32 child;
        shape.compound->bvh().raycast(origin, direction, maxT, intersect, t, child);
        return hit;
    }
    }
    return false;
}

// Conservative advancement: b moves by displacement; a stands still.
bool castConvex(const Convex& a, const Convex& b, Vec3 displacement, f32 maxT, bool oneSided, CastResult& out) {
    const f32 radii = a.radius + b.radius;
    const f32 travel = length(displacement);
    constexpr f32 kTarget = 1e-3f; // stop this far away
    f32 t = 0.0f;
    GjkResult g;
    for (u32 iteration = 0; iteration < 64; ++iteration) {
        const Vec3 offset = displacement * t;
        gjk(a, b, offset, kMaxF32, g);
        const f32 gap = g.distance - radii;
        const bool touching = g.overlap || gap <= kTarget;
        if (touching && iteration == 0) {
            // In contact already: a hit unless the shapes move apart.
            Manifold m;
            if (oneSided) {
                if (!collideTriangle(a, 7, b, kTarget, m)) return false;
            } else if (!collideConvex(a, b, kTarget, m)) {
                return false;
            }
            if (m.depth() <= 0.0f && dot(m.normal, displacement) >= 0.0f) return false;
            out = CastResult{0.0f, m.normal, m.points[0].position};
            return true;
        }
        if (touching && g.overlap) return true; // `out` holds the last separated state
        const Vec3 n = (g.b - g.a) / g.distance;
        const f32 closing = -dot(n, displacement);
        if (oneSided && dot(a.normals[0], n) < 0.0f && closing > 0.0f && dot(a.normals[0], b.center + offset - a.points[0]) < 0.0f) return false;
        out = CastResult{t, n, g.a + n * a.radius};
        if (touching) return closing > 0.0f;
        if (closing <= 1e-7f * travel) return false;
        t += (gap - 0.5f * kTarget) / closing;
        if (t > maxT) return false;
    }
    return true; // grazing: close enough
}

void castAny(const Shape& moving, const Pose& start, Vec3 displacement, const Shape& target, const Pose& targetPose, CastResult& best, bool& found) {
    const f32 limit = found ? best.t : 1.0f;
    auto keep = [&](const CastResult& r) {
        if (!found || r.t < best.t) {
            best = r;
            found = true;
        }
    };
    CastResult r;
    if (target.convex()) {
        if (castConvex(Convex(target, targetPose), Convex(moving, start), displacement, limit, false, r)) keep(r);
        return;
    }
    const Pose relative = inverse(targetPose) * start;
    Aabb box = moving.bounds(relative);
    const Vec3 local = conjugate(targetPose.rotation).rotate(displacement);
    box.expand(Aabb{box.min + local, box.max + local});
    box = box.inflated(2e-3f);
    if (target.type == Shape::Type::Compound) {
        auto visit = [&](u32 child) {
            const CompoundData::Child& c = target.compound->children()[child];
            castAny(moving, start, displacement, c.shape, targetPose * c.pose, best, found);
        };
        target.compound->bvh().query(box, visit);
        return;
    }
    const Convex mover(moving, start);
    auto triangle = [&](const Vec3(&p)[3]) {
        const Convex c(targetPose.toWorld(p[0]), targetPose.toWorld(p[1]), targetPose.toWorld(p[2]));
        if (castConvex(c, mover, displacement, found ? best.t : 1.0f, true, r)) keep(r);
    };
    if (target.type == Shape::Type::TriangleMesh) {
        auto visit = [&](u32 t) {
            Vec3 p[3];
            target.mesh->triangle(t, p);
            triangle(p);
        };
        target.mesh->bvh().query(box, visit);
    } else {
        auto visit = [&](const Vec3(&p)[3], u8) { triangle(p); };
        heightfieldTriangles(target.heightfield, box, visit);
    }
}

} // namespace

bool raycastShape(const Shape& shape, const Pose& pose, Vec3 origin, Vec3 direction, f32 maxT, RayResult& out) {
    const Quat toLocal = conjugate(pose.rotation);
    if (!raycastLocal(shape, toLocal.rotate(origin - pose.position), toLocal.rotate(direction), maxT, out)) return false;
    out.normal = pose.rotation.rotate(out.normal);
    return true;
}

bool castShape(const Shape& moving, const Pose& start, Vec3 displacement, const Shape& target, const Pose& targetPose, CastResult& out) {
    NT_ASSERT(moving.convex(), "Only convex shapes can be cast");
    const Vec3 origin = start.position;
    bool found = false;
    castAny(moving, Pose{{}, start.rotation}, displacement, target, Pose{targetPose.position - origin, targetPose.rotation}, out, found);
    if (found) out.position += origin;
    return found;
}

} // namespace nt::physics::collision
