#include "Solver.h"

#include <Nothonics/Math/Scalar.h>

namespace nt::physics {

Quat rotated(Quat q, Vec3 turn) {
    const f32 angleSquared = lengthSquared(turn);
    f32 s, c; // sin(angle / 2) / angle, cos(angle / 2)
    if (angleSquared < 0.04f) {
        const f32 h = angleSquared * 0.25f;
        s = 0.5f * (1.0f - h / 6.0f + h * h / 120.0f);
        c = 1.0f - h * 0.5f + h * h / 24.0f;
    } else {
        const f32 angle = sqrt(angleSquared);
        sinCos(0.5f * angle, s, c);
        s /= angle;
    }
    return normalize(Quat{turn.x * s, turn.y * s, turn.z * s, c} * q);
}

namespace {

f32 inverseEffectiveMass(const SolverBody& a, const SolverBody& b, Vec3 rA, Vec3 rB, Vec3 n) {
    const Vec3 rnA = cross(rA, n), rnB = cross(rB, n);
    return a.inverseMass + b.inverseMass + dot(rnA, a.inverseInertia * rnA) + dot(rnB, b.inverseInertia * rnB);
}
f32 invert(f32 x) { return x > 0.0f ? 1.0f / x : 0.0f; }

Vec3 relativeVelocity(const SolverBody& a, const SolverBody& b, Vec3 rA, Vec3 rB) {
    return b.velocity + cross(b.angularVelocity, rB) - a.velocity - cross(a.angularVelocity, rA);
}

// Finds impulses total >= 0 that change the normal velocities by error, or more where total is 0.
// `error` is for the current `total`.
void solveNormals(const f32 (&coupling)[4][4], const f32 (&error)[4], f32 (&total)[4], u32 count) {
    f32 change[4] = {};
    for (u32 sweep = 0, sweeps = count > 1 ? 6u : 1u; sweep < sweeps; ++sweep) {
        for (u32 i = 0; i < count; ++i) {
            f32 rest = error[i];
            for (u32 j = 0; j < count; ++j) rest -= coupling[i][j] * change[j];
            const f32 next = max(total[i] + rest / coupling[i][i], 0.0f);
            change[i] += next - total[i];
            total[i] = next;
        }
    }
}

} // namespace

// --- Contacts ---------------------------------------------------------------------------------------------

void prepareContact(Manifold& m, SolverBody* bodies, f32 dt, f32 restingSpeed) {
    const SolverBody& a = bodies[m.a];
    const SolverBody& b = bodies[m.b];
    orthonormalBasis(m.normal, m.tangents[0], m.tangents[1]);
    m.approachSpeed = 0.0f;
    bool touching = false;
    for (u32 i = 0; i < m.count; ++i) {
        ManifoldPointState& p = m.points[i];
        p.rA = a.rotation.rotate(p.localA);
        p.rB = b.rotation.rotate(p.localB);
        for (u32 k = 0; k < 2; ++k) {
            p.tangentMass[k] = invert(inverseEffectiveMass(a, b, p.rA, p.rB, m.tangents[k]));
            p.tangentImpulse[k] = dot(p.frictionImpulse, m.tangents[k]);
        }
        const f32 approach = -dot(relativeVelocity(a, b, p.rA, p.rB), m.normal);
        m.approachSpeed = max(m.approachSpeed, approach);
        touching |= p.separation <= 0.0f;
        // Points still apart may close their gap, but no more; touching ones bounce.
        if (p.separation > 0.0f) {
            p.targetVelocity = -p.separation / dt;
        } else {
            p.targetVelocity = approach > restingSpeed ? m.restitution * approach : 0.0f;
        }
    }
    // A fast approach is left to touch first, so that the impact (and its bounce) is not softened.
    m.active = touching || m.approachSpeed <= restingSpeed;
    if (!m.active) {
        for (u32 i = 0; i < m.count; ++i) {
            m.points[i].normalImpulse = 0.0f;
            m.points[i].tangentImpulse[0] = m.points[i].tangentImpulse[1] = 0.0f;
        }
        m.rollingImpulse = {};
        return;
    }
    for (u32 i = 0; i < m.count; ++i) {
        ManifoldPointState& p = m.points[i];
        const Vec3 armA = cross(p.rA, m.normal), armB = cross(p.rB, m.normal);
        p.turnA = a.inverseInertia * armA;
        p.turnB = b.inverseInertia * armB;
        for (u32 j = 0; j <= i; ++j) {
            m.coupling[i][j] = m.coupling[j][i] = a.inverseMass + b.inverseMass + dot(armA, m.points[j].turnA) + dot(armB, m.points[j].turnB);
        }
    }
    if (m.rollingFriction > 0.0f) {
        const Mat3 &ia = a.inverseInertia, &ib = b.inverseInertia;
        m.rollingMass = invert(max(ia(0, 0) + ib(0, 0), max(ia(1, 1) + ib(1, 1), ia(2, 2) + ib(2, 2))));
    } else {
        m.rollingImpulse = {};
    }
}

void warmStartContact(Manifold& m, SolverBody* bodies) {
    if (!m.active) return;
    SolverBody& a = bodies[m.a];
    SolverBody& b = bodies[m.b];
    for (u32 i = 0; i < m.count; ++i) {
        const ManifoldPointState& p = m.points[i];
        const Vec3 impulse = m.normal * p.normalImpulse + m.tangents[0] * p.tangentImpulse[0] + m.tangents[1] * p.tangentImpulse[1];
        a.applyImpulse(-impulse, p.rA);
        b.applyImpulse(impulse, p.rB);
    }
    if (m.rollingFriction > 0.0f) {
        if (a.dynamic) a.angularVelocity -= a.inverseInertia * m.rollingImpulse;
        if (b.dynamic) b.angularVelocity += b.inverseInertia * m.rollingImpulse;
    }
}

void solveContactVelocity(Manifold& m, SolverBody* bodies) {
    if (!m.active) return;
    SolverBody& a = bodies[m.a];
    SolverBody& b = bodies[m.b];
    if (m.rollingFriction > 0.0f) {
        f32 load = 0.0f;
        for (u32 i = 0; i < m.count; ++i) load += m.points[i].normalImpulse;
        const Vec3 old = m.rollingImpulse;
        Vec3 total = old - (b.angularVelocity - a.angularVelocity) * m.rollingMass;
        const f32 limit = m.rollingFriction * load, size = length(total);
        if (size > limit) total = total * (limit / size);
        m.rollingImpulse = total;
        const Vec3 impulse = total - old;
        if (a.dynamic) a.angularVelocity -= a.inverseInertia * impulse;
        if (b.dynamic) b.angularVelocity += b.inverseInertia * impulse;
    }
    // Friction first: the normal constraints matter more, and the last word counts most.
    for (u32 i = 0; i < m.count; ++i) {
        ManifoldPointState& p = m.points[i];
        const Vec3 v = relativeVelocity(a, b, p.rA, p.rB);
        f32 x = p.tangentImpulse[0] - dot(v, m.tangents[0]) * p.tangentMass[0];
        f32 y = p.tangentImpulse[1] - dot(v, m.tangents[1]) * p.tangentMass[1];
        const f32 limit = m.friction * p.normalImpulse;
        const f32 size = x * x + y * y;
        if (size > limit * limit) {
            const f32 scale = limit / sqrt(size);
            x *= scale;
            y *= scale;
        }
        const Vec3 impulse = m.tangents[0] * (x - p.tangentImpulse[0]) + m.tangents[1] * (y - p.tangentImpulse[1]);
        p.tangentImpulse[0] = x;
        p.tangentImpulse[1] = y;
        a.applyImpulse(-impulse, p.rA);
        b.applyImpulse(impulse, p.rB);
    }
    // The normal impulses together: the points of a face contact depend on each other strongly.
    f32 error[4], total[4];
    for (u32 i = 0; i < m.count; ++i) {
        const ManifoldPointState& p = m.points[i];
        error[i] = p.targetVelocity - dot(relativeVelocity(a, b, p.rA, p.rB), m.normal);
        total[i] = p.normalImpulse;
    }
    solveNormals(m.coupling, error, total, m.count);
    f32 sum = 0.0f;
    Vec3 turnA{}, turnB{};
    for (u32 i = 0; i < m.count; ++i) {
        ManifoldPointState& p = m.points[i];
        const f32 change = total[i] - p.normalImpulse;
        p.normalImpulse = total[i];
        sum += change;
        turnA += p.turnA * change;
        turnB += p.turnB * change;
    }
    if (a.dynamic) {
        a.velocity -= m.normal * (sum * a.inverseMass);
        a.angularVelocity -= turnA;
    }
    if (b.dynamic) {
        b.velocity += m.normal * (sum * b.inverseMass);
        b.angularVelocity += turnB;
    }
}

void finishContact(Manifold& m) {
    for (u32 i = 0; i < m.count; ++i) {
        ManifoldPointState& p = m.points[i];
        p.frictionImpulse = m.tangents[0] * p.tangentImpulse[0] + m.tangents[1] * p.tangentImpulse[1];
    }
}

void solveContactPosition(const Manifold& m, SolverBody* bodies) {
    if (!m.active) return;
    SolverBody& a = bodies[m.a];
    SolverBody& b = bodies[m.b];
    // The same for a small displacement in place of the velocities.
    f32 coupling[4][4];
    f32 error[4], total[4] = {};
    Vec3 armA[4], armB[4], turnA[4], turnB[4];
    bool any = false;
    for (u32 i = 0; i < m.count; ++i) {
        const ManifoldPointState& p = m.points[i];
        const Vec3 rA = a.rotation.rotate(p.localA), rB = b.rotation.rotate(p.localB);
        const f32 separation = dot(b.center + rB - a.center - rA, m.normal);
        error[i] = clamp(-0.4f * (separation + kPenetrationSlop), -0.2f, 0.2f);
        any |= error[i] > 0.0f;
        armA[i] = cross(rA, m.normal);
        armB[i] = cross(rB, m.normal);
        turnA[i] = a.inverseInertia * armA[i];
        turnB[i] = b.inverseInertia * armB[i];
        for (u32 j = 0; j <= i; ++j) coupling[i][j] = coupling[j][i] = a.inverseMass + b.inverseMass + dot(armA[i], turnA[j]) + dot(armB[i], turnB[j]);
    }
    if (!any) return;
    solveNormals(coupling, error, total, m.count);
    f32 sum = 0.0f;
    Vec3 angularA{}, angularB{};
    for (u32 i = 0; i < m.count; ++i) {
        sum += total[i];
        angularA += turnA[i] * total[i];
        angularB += turnB[i] * total[i];
    }
    if (a.dynamic) {
        a.center -= m.normal * (sum * a.inverseMass);
        a.rotation = rotated(a.rotation, -angularA);
    }
    if (b.dynamic) {
        b.center += m.normal * (sum * b.inverseMass);
        b.rotation = rotated(b.rotation, angularB);
    }
}

// --- Joints -----------------------------------------------------------------------------------------------

namespace {

void swingTwist(Quat q, f32& twist, f32& swingY, f32& swingZ) {
    if (q.w < 0.0f) q = -q;
    const f32 l = sqrt(q.x * q.x + q.w * q.w);
    const Quat t = l > 1e-6f ? Quat{q.x / l, 0, 0, q.w / l} : Quat{};
    twist = 2.0f * atan2(t.x, t.w);
    const Quat s = q * conjugate(t);
    swingY = 4.0f * atan2(s.y, 1.0f + s.w);
    swingZ = 4.0f * atan2(s.z, 1.0f + s.w);
}

// The inverse of swingTwist().
Quat fromSwingTwist(f32 twist, f32 swingY, f32 swingZ) {
    const f32 y = tan(swingY * 0.25f), z = tan(swingZ * 0.25f), l2 = y * y + z * z;
    const Quat swing{0.0f, 2.0f * y / (1.0f + l2), 2.0f * z / (1.0f + l2), (1.0f - l2) / (1.0f + l2)};
    return swing * Quat{sin(twist * 0.5f), 0.0f, 0.0f, cos(twist * 0.5f)};
}

struct RowBuilder {
    f32 dt; // 0: for the position pass (violated limits and locks only)
    JointRows& out;

    JointRow& add(Vec3 linear, Vec3 angularA, Vec3 angularB, u32 slot) {
        JointRow& r = out.rows[out.count++];
        r = JointRow{};
        r.linear = linear;
        r.angularA = angularA;
        r.angularB = angularB;
        r.slot = slot;
        r.lower = -kMaxF32;
        r.upper = kMaxF32;
        return r;
    }
    void lock(Vec3 linear, Vec3 angularA, Vec3 angularB, u32 slot, f32 error) { add(linear, angularA, angularB, slot).error = error; }
    void limit(Vec3 linear, Vec3 angularA, Vec3 angularB, u32 slot, f32 x, f32 lower, f32 upper) {
        const f32 aboveLower = x - lower, belowUpper = upper - x;
        const bool atLower = aboveLower < belowUpper;
        const f32 gap = atLower ? aboveLower : belowUpper;
        if (dt == 0.0f && gap >= 0.0f) return;
        JointRow& r = add(linear, angularA, angularB, slot);
        r.error = atLower ? min(gap, 0.0f) : -min(gap, 0.0f);
        if (gap > 0.0f && dt > 0.0f) r.bias = (atLower ? gap : -gap) / dt; // may close the gap, but no more
        if (atLower) r.lower = 0.0f;
        else r.upper = 0.0f;
    }
    void spring(JointRow& r, f32 error, f32 frequency, f32 damping) {
        r.error = error;
        r.frequency = frequency;
        r.dampingRatio = damping;
    }
    void motor(const JointAxis& axis, Vec3 linear, Vec3 angularA, Vec3 angularB, u32 slot, f32 x) {
        if (!axis.motor || dt == 0.0f) return;
        JointRow& r = add(linear, angularA, angularB, slot);
        r.bias = -axis.targetVelocity;
        if (axis.frequency > 0.0f) spring(r, x - axis.targetPosition, axis.frequency, axis.dampingRatio);
        if (axis.maxForce < kMaxF32) {
            r.upper = axis.maxForce * dt;
            r.lower = -r.upper;
        }
    }
};

void buildRows(const Joint& joint, const SolverBody& a, const SolverBody& b, f32 dt, JointRows& out) {
    const JointDesc& d = joint.desc;
    out.count = 0;
    RowBuilder rows{dt, out};
    const Vec3 rA = a.rotation.rotate(joint.localFrameA.position), rB = b.rotation.rotate(joint.localFrameB.position);
    const Vec3 offset = b.center + rB - a.center - rA;
    if (d.type == JointType::Distance) {
        const f32 l = length(offset);
        const Vec3 n = l > 1e-6f ? offset / l : Vec3{0, 1, 0};
        const Vec3 angularA = cross(rA, n), angularB = cross(rB, n);
        if (d.frequency > 0.0f) {
            const f32 error = l - clamp(l, d.minDistance, d.maxDistance);
            if (dt > 0.0f && (error != 0.0f || d.minDistance == d.maxDistance)) rows.spring(rows.add(n, angularA, angularB, 0), error, d.frequency, d.dampingRatio);
        } else if (d.minDistance == d.maxDistance) {
            rows.lock(n, angularA, angularB, 0, l - d.minDistance);
        } else {
            rows.limit(n, angularA, angularB, 0, l, d.minDistance, d.maxDistance);
        }
        return;
    }
    const Quat frameA = a.rotation * joint.localFrameA.rotation, frameB = b.rotation * joint.localFrameB.rotation;
    const Mat3 axes = frameA.toMat3();
    const Vec3 arm = rA + offset; // the linear axes turn with body a
    Vec3 linearA[3], linearB[3];
    f32 position[3];
    for (u32 i = 0; i < 3; ++i) {
        linearA[i] = cross(arm, axes.columns[i]);
        linearB[i] = cross(rB, axes.columns[i]);
        position[i] = dot(axes.columns[i], offset);
    }
    Quat relative = conjugate(frameA) * frameB;
    if (relative.w < 0.0f) relative = -relative;
    Vec3 turnAxes[3] = {axes.columns[0], axes.columns[1], axes.columns[2]};
    f32 angle[3];
    const bool rigid = d.angular[0].motion == JointMotion::Locked && d.angular[1].motion == JointMotion::Locked && d.angular[2].motion == JointMotion::Locked;
    if (rigid) {
        angle[0] = 2.0f * relative.x;
        angle[1] = 2.0f * relative.y;
        angle[2] = 2.0f * relative.z;
    } else {
        swingTwist(relative, angle[0], angle[1], angle[2]);
        const Vec3 twistB = frameB.rotate(Vec3{1, 0, 0});
        const f32 alignment = 1.0f + dot(axes.columns[0], twistB);
        if (alignment > 0.1f) turnAxes[0] = (axes.columns[0] + twistB) / alignment;
    }
    // Motors, then limits, then locks: what is solved last holds best.
    // Three equal springs act as one, along the shortest way to the target rotation: axis by axis they
    // would work against each other at large angles.
    bool together = !rigid;
    for (const JointAxis& x : d.angular) together = together && x.motor && x.frequency > 0.0f && x.frequency == d.angular[0].frequency;
    Vec3 springAxes[3] = {turnAxes[0], turnAxes[1], turnAxes[2]};
    f32 springAngle[3] = {angle[0], angle[1], angle[2]};
    if (together) {
        Quat error = relative * conjugate(fromSwingTwist(d.angular[0].targetPosition, d.angular[1].targetPosition, d.angular[2].targetPosition));
        if (error.w < 0.0f) error = -error;
        Vec3 axis;
        f32 turn;
        error.toAxisAngle(axis, turn);
        for (u32 i = 0; i < 3; ++i) {
            springAxes[i] = axes.columns[i];
            springAngle[i] = axis[i] * turn + d.angular[i].targetPosition; // motor() subtracts it again
        }
    }
    for (u32 i = 0; i < 3; ++i) {
        rows.motor(d.angular[i], {}, springAxes[i], springAxes[i], 9 + i, springAngle[i]);
        rows.motor(d.linear[i], axes.columns[i], linearA[i], linearB[i], 6 + i, position[i]);
    }
    const bool cone = d.cone && d.angular[1].motion == JointMotion::Limited && d.angular[2].motion == JointMotion::Limited;
    if (cone) {
        const f32 ly = max(d.angular[1].upper, 0.01f), lz = max(d.angular[2].upper, 0.01f);
        const f32 y = angle[1] / ly, z = angle[2] / lz;
        const f32 e = sqrt(y * y + z * z); // 1 on the cone
        if (e > 1e-3f) {
            const Vec2 gradient{y / (ly * e), z / (lz * e)};
            const f32 g = length(gradient);
            const Vec3 axis = (axes.columns[1] * gradient.x + axes.columns[2] * gradient.y) / g;
            rows.limit({}, axis, axis, 4, (e - 1.0f) / g, -kMaxF32, 0.0f);
        }
    }
    for (u32 i = 0; i < 3; ++i) {
        const JointAxis& x = d.angular[i];
        if (x.motion == JointMotion::Limited && !(cone && i > 0)) rows.limit({}, turnAxes[i], turnAxes[i], 3 + i, angle[i], x.lower, x.upper);
        if (d.linear[i].motion == JointMotion::Limited) rows.limit(axes.columns[i], linearA[i], linearB[i], i, position[i], d.linear[i].lower, d.linear[i].upper);
    }
    for (u32 i = 0; i < 3; ++i) {
        if (d.angular[i].motion == JointMotion::Locked) rows.lock({}, turnAxes[i], turnAxes[i], 3 + i, angle[i]);
    }
    for (u32 i = 0; i < 3; ++i) {
        if (d.linear[i].motion == JointMotion::Locked) rows.lock(axes.columns[i], linearA[i], linearB[i], i, position[i]);
    }
}

void applyRow(const JointRow& r, f32 impulse, SolverBody& a, SolverBody& b) {
    if (a.dynamic) {
        a.velocity -= r.linear * (impulse * a.inverseMass);
        a.angularVelocity -= a.inverseInertia * (r.angularA * impulse);
    }
    if (b.dynamic) {
        b.velocity += r.linear * (impulse * b.inverseMass);
        b.angularVelocity += b.inverseInertia * (r.angularB * impulse);
    }
}

} // namespace

void jointCoordinates(const Pose& frameA, const Pose& frameB, Vec3& linear, Vec3& angular) {
    linear = frameA.toLocal(frameB.position);
    swingTwist(conjugate(frameA.rotation) * frameB.rotation, angular.x, angular.y, angular.z);
}

void warmStartJoint(JointRows& rows, SolverBody& a, SolverBody& b) {
    for (u32 i = 0; i < rows.count; ++i) applyRow(rows.rows[i], rows.rows[i].impulse, a, b);
}

namespace {

// The rows of a joint are solved together. (One by one they converge very slowly when a light or thin
// body hangs on a long arm.) Locked rows are eliminated exactly; limits, motors and springs are then
// solved in turn on what freedom remains.
void factorize(JointRows& rows, const SolverBody& a, const SolverBody& b) {
    const u32 n = rows.count;
    u32 m = 0, bounded = n;
    for (u32 i = n; i-- > 0;) {
        const JointRow& r = rows.rows[i];
        if (r.lower == -kMaxF32 && r.upper == kMaxF32 && r.frequency == 0.0f) rows.order[m++] = static_cast<u8>(i);
        else rows.order[--bounded] = static_cast<u8>(i);
    }
    rows.lockedCount = m;
    const f32 inverseMass = a.inverseMass + b.inverseMass;
    for (u32 i = 0; i < n; ++i) { // J M^-1 J^T, lower triangle
        const JointRow& r = rows.rows[rows.order[i]];
        const Vec3 responseA = a.inverseInertia * r.angularA, responseB = b.inverseInertia * r.angularB;
        for (u32 j = 0; j <= i; ++j) {
            const JointRow& q = rows.rows[rows.order[j]];
            rows.k[i][j] = dot(r.linear, q.linear) * inverseMass + dot(responseA, q.angularA) + dot(responseB, q.angularB);
        }
        rows.k[i][i] += 1e-12f;
    }
    // LDL^T of the locked block; the other rows go along, and k becomes their Schur complement.
    for (u32 i = 0; i < n; ++i) {
        const f32 diagonal = rows.k[i][i];
        for (u32 j = 0; j < min(i, m); ++j) {
            f32 sum = rows.k[i][j];
            for (u32 c = 0; c < j; ++c) sum -= rows.l[i][c] * rows.d[c] * rows.l[j][c];
            rows.l[i][j] = sum / rows.d[j];
        }
        for (u32 j = m; j <= i; ++j) {
            for (u32 c = 0; c < m; ++c) rows.k[i][j] -= rows.l[i][c] * rows.d[c] * rows.l[j][c];
        }
        if (i < m) {
            f32 pivot = diagonal;
            for (u32 c = 0; c < i; ++c) pivot -= rows.l[i][c] * rows.l[i][c] * rows.d[c];
            rows.d[i] = max(pivot, 1e-6f * diagonal);
        } else {
            rows.k[i][i] = max(rows.k[i][i], 1e-6f * diagonal);
        }
    }
}

// `residual(row)` is the velocity to remove.
template <typename Residual>
void solveBlock(JointRows& rows, SolverBody& a, SolverBody& b, Residual&& residual) {
    const u32 n = rows.count, m = rows.lockedCount;
    f32 x[kJointRows] = {};
    f32 y[kJointRows];
    for (u32 i = 0; i < n; ++i) {
        y[i] = -residual(rows.rows[rows.order[i]]);
        for (u32 j = 0; j < min(i, m); ++j) y[i] -= rows.l[i][j] * y[j];
    }
    for (u32 sweep = 0, sweeps = n - m > 1 ? 4u : 1u; sweep < sweeps; ++sweep) {
        for (u32 i = m; i < n; ++i) {
            const JointRow& r = rows.rows[rows.order[i]];
            f32 rest = y[i];
            for (u32 j = m; j < n; ++j) rest -= (j <= i ? rows.k[i][j] : rows.k[j][i]) * x[j];
            x[i] = clamp(r.impulse + x[i] + rest / rows.k[i][i], r.lower, r.upper) - r.impulse;
        }
    }
    for (u32 i = m; i-- > 0;) {
        f32 sum = y[i] / rows.d[i];
        for (u32 c = i + 1; c < n; ++c) sum -= rows.l[c][i] * x[c];
        x[i] = sum;
    }
    for (u32 i = 0; i < n; ++i) {
        JointRow& r = rows.rows[rows.order[i]];
        applyRow(r, x[i], a, b);
        r.impulse += x[i];
    }
}

f32 rowVelocity(const JointRow& r, const SolverBody& a, const SolverBody& b) {
    return dot(r.linear, b.velocity - a.velocity) + dot(r.angularB, b.angularVelocity) - dot(r.angularA, a.angularVelocity);
}

} // namespace

void prepareJoint(const Joint& joint, u32 a, u32 b, SolverBody* bodies, f32 dt, JointRows& out) {
    buildRows(joint, bodies[a], bodies[b], dt, out);
    factorize(out, bodies[a], bodies[b]);
    for (u32 i = 0; i < out.count; ++i) {
        JointRow& r = out.rows[out.order[i]];
        if (r.frequency > 0.0f) {
            // A damped spring, integrated implicitly: stable at any stiffness. The mass it moves is what
            // the locked rows leave free.
            const f32 mass = 1.0f / out.k[i][i], omega = kTwoPi * r.frequency;
            const f32 stiffness = mass * omega * omega, resistance = 2.0f * mass * r.dampingRatio * omega;
            r.softness = invert(dt * (resistance + dt * stiffness));
            r.bias += r.error * dt * stiffness * r.softness;
            out.k[i][i] += r.softness;
        }
        r.impulse = clamp(joint.impulses[r.slot], r.lower, r.upper);
    }
}

void solveJointVelocity(JointRows& rows, SolverBody& a, SolverBody& b) {
    solveBlock(rows, a, b, [&](const JointRow& r) { return rowVelocity(r, a, b) + r.bias + r.softness * r.impulse; });
}

void solveJointPosition(const Joint& joint, SolverBody& a, SolverBody& b) {
    JointRows rows;
    buildRows(joint, a, b, 0.0f, rows);
    factorize(rows, a, b);
    // Solve for a small displacement in place of the velocities, then apply it.
    SolverBody da = a, db = b;
    da.velocity = da.angularVelocity = db.velocity = db.angularVelocity = Vec3{};
    solveBlock(rows, da, db, [&](const JointRow& r) { return clamp(r.error, -0.2f, 0.2f); });
    if (a.dynamic) {
        a.center += da.velocity;
        a.rotation = rotated(a.rotation, da.angularVelocity);
    }
    if (b.dynamic) {
        b.center += db.velocity;
        b.rotation = rotated(b.rotation, db.angularVelocity);
    }
}

// --- Presets ----------------------------------------------------------------------------------------------

namespace {

// A rotation whose x axis is `axis`.
Quat frameWithX(Vec3 axis) {
    const Vec3 x = normalize(axis);
    Vec3 y, z;
    orthonormalBasis(x, y, z);
    return Quat::fromMat3(Mat3::fromColumns(x, y, z));
}

JointDesc makeJoint(JointType type, BodyId a, BodyId b, const Pose& frame) {
    JointDesc d;
    d.type = type;
    d.a = a;
    d.b = b;
    d.frameA = d.frameB = frame;
    return d;
}

} // namespace

JointDesc JointDesc::fixed(BodyId a, BodyId b, Vec3 anchor) { return makeJoint(JointType::Fixed, a, b, Pose{anchor, {}}); }
JointDesc JointDesc::hinge(BodyId a, BodyId b, Vec3 anchor, Vec3 axis) {
    JointDesc d = makeJoint(JointType::Hinge, a, b, Pose{anchor, frameWithX(axis)});
    d.angular[0].free();
    return d;
}
JointDesc JointDesc::ballAndSocket(BodyId a, BodyId b, Vec3 anchor) {
    JointDesc d = makeJoint(JointType::BallAndSocket, a, b, Pose{anchor, {}});
    for (JointAxis& axis : d.angular) axis.free();
    return d;
}
JointDesc JointDesc::slider(BodyId a, BodyId b, Vec3 anchor, Vec3 axis) {
    JointDesc d = makeJoint(JointType::Slider, a, b, Pose{anchor, frameWithX(axis)});
    d.linear[0].free();
    return d;
}
JointDesc JointDesc::distance(BodyId a, BodyId b, Vec3 anchorA, Vec3 anchorB) {
    JointDesc d = makeJoint(JointType::Distance, a, b, Pose{anchorA, {}});
    d.frameB.position = anchorB;
    d.minDistance = d.maxDistance = nt::distance(anchorA, anchorB);
    d.collideConnected = true;
    return d;
}
JointDesc JointDesc::coneTwist(BodyId a, BodyId b, Vec3 anchor, Vec3 twistAxis, f32 swingY, f32 swingZ, f32 twistLower, f32 twistUpper) {
    JointDesc d = makeJoint(JointType::ConeTwist, a, b, Pose{anchor, frameWithX(twistAxis)});
    d.angular[0].limit(twistLower, twistUpper);
    d.angular[1].limit(-swingY, swingY);
    d.angular[2].limit(-swingZ, swingZ);
    d.cone = true;
    return d;
}
JointDesc JointDesc::sixDof(BodyId a, BodyId b, const Pose& frame) { return makeJoint(JointType::SixDof, a, b, frame); }

} // namespace nt::physics
