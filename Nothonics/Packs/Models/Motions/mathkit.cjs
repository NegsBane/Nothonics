// Small vector and quaternion helpers for the motion tools. Quaternions are [x, y, z, w].
const V = {
    add: (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]], sub: (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], mul: (a, s) => [a[0] * s, a[1] * s, a[2] * s],
    dot: (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], cross: (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]],
    len: a => Math.hypot(a[0], a[1], a[2]), norm: a => { const l = Math.hypot(a[0], a[1], a[2]) || 1; return [a[0] / l, a[1] / l, a[2] / l]; },
    lerp: (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t]
};
const Q = {
    id: () => [0, 0, 0, 1],
    mul: (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]],
    inv: q => [-q[0], -q[1], -q[2], q[3]],
    norm: q => { const l = Math.hypot(q[0], q[1], q[2], q[3]) || 1; return [q[0] / l, q[1] / l, q[2] / l, q[3] / l]; },
    rot: (q, v) => { const u = [q[0], q[1], q[2]], t = V.mul(V.cross(u, v), 2); return V.add(V.add(v, V.mul(t, q[3])), V.cross(u, t)); },
    axis: (axis, angle) => { const s = Math.sin(angle / 2), a = V.norm(axis); return [a[0] * s, a[1] * s, a[2] * s, Math.cos(angle / 2)]; },
    // The shortest turn that takes direction a to direction b
    fromTo: (a, b) => {
        a = V.norm(a), b = V.norm(b); const d = V.dot(a, b);
        if (d > 0.999999) return [0, 0, 0, 1];
        if (d < -0.999999) { const o = Math.abs(a[0]) < 0.9 ? [1, 0, 0] : [0, 1, 0]; return Q.axis(V.cross(a, o), Math.PI); }
        const c = V.cross(a, b); return Q.norm([c[0], c[1], c[2], 1 + d]);
    },
    slerp: (a, b, t) => {
        let d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; if (d < 0) b = [-b[0], -b[1], -b[2], -b[3]], d = -d;
        if (d > 0.9995) return Q.norm([a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t, a[3] + (b[3] - a[3]) * t]);
        const th = Math.acos(d), s = Math.sin(th), wa = Math.sin((1 - t) * th) / s, wb = Math.sin(t * th) / s;
        return [a[0] * wa + b[0] * wb, a[1] * wa + b[1] * wb, a[2] * wa + b[2] * wb, a[3] * wa + b[3] * wb];
    },
    // Euler angles in degrees, applied in the order given ('ZXY': Z first as written in a BVH, i.e. R = Rz * Rx * Ry)
    euler: (order, angles) => { let q = [0, 0, 0, 1]; for (let i = 0; i < order.length; i++) q = Q.mul(q, Q.axis(order[i] === 'X' ? [1, 0, 0] : order[i] === 'Y' ? [0, 1, 0] : [0, 0, 1], angles[i] * Math.PI / 180)); return q; },
    yaw: q => { const f = Q.rot(q, [0, 0, 1]); return Math.atan2(f[0], f[2]); },
    angle: (a, b) => { const d = Math.abs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]); return 2 * Math.acos(Math.min(1, d)); }
};
module.exports = { V, Q };
