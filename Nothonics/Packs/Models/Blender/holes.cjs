// Looks at finished buildings as somebody who walks around them does: node holes.cjs [Buildings/House …] [-v] [--root=<other Models folder>]
// He stands wherever the sky is open above him, up to 5 m from the building, with his eyes 1.7 m over the ground, and looks everywhere, a degree apart.
// As in the engine, he does not see faces that look away from him (unless their material has two sides). Two things must never happen:
//  - he sees a face of <Kind>_<n>_inside.glb: the outside has a hole there (a floor without its underside, a slit between two floors, something that pokes out);
//  - he looks at the back of the outside before he sees any front: a floor or a wall is missing, also when the inside is not loaded.
// Only what is at least 2 x 2 degrees wide from one place counts, so a hair's breadth beside a door leaf is not found, and neither is anything
// narrower than about 4 cm or seen only from above, from a floor upstairs or from more than 5 m away. An open doorway without a leaf is reported: if it is
// meant to be open, the kind goes into OPEN below. Without names, all that has a <Kind>_<n>_solid.glb is looked at: also ruins, shrines and mines, whose backs
// are found too where they are meant to stand in a hill. Thin things with one side (vine leaves, the fringe of thatch, scales that overlap) are reported as
// backs: a picture tells whether they matter. Nobody stands under a roof, so what is seen only from inside a porch or an open hall is not found, and
// neither is anything in <Kind>_<n>_far.glb. Where a face of the inside lies within 2 cm of one of the outside (window frames), it does not count as seen.
const fs = require('fs'), path = require('path');
const args = process.argv.slice(2), loud = args.includes('-v'), only = args.filter(a => a[0] !== '-');
const ROOT = (args.find(a => a.startsWith('--root=')) || '').slice(7) || path.join(__dirname, '../Assets/Models'), LIB = path.join(__dirname, '../Assets/Materials');
const EYE = 1.7, STEP = 1.5, FAR = 5, DEG = 1, LOW = -25, HIGH = 85, CELL = .5, FEW = 12;
const OPEN = /^(Landmarks\/Camp|Works\/Wagon)_/; // tents with an open front and a wagon with an open back: what is in them is meant to be seen

// ---------------------------------------------------------------- reading
const sides = new Map(), twoSided = name => {
    const n = name.split('@')[0].replace(/\.\d+$/, '');
    if (!sides.has(n)) { const f = path.join(LIB, n, 'material.json'); sides.set(n, fs.existsSync(f) && !!JSON.parse(fs.readFileSync(f, 'utf8')).doubleSided); }
    return sides.get(n);
};
const multiply = (a, b) => { const m = Array(16).fill(0); for (let c = 0; c < 4; ++c) for (let r = 0; r < 4; ++r) for (let k = 0; k < 4; ++k) m[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k]; return m; };
const local = n => {
    if (n.matrix) return n.matrix;
    const [x, y, z, w] = n.rotation || [0, 0, 0, 1], [a, b, c] = n.scale || [1, 1, 1], [p, q, r] = n.translation || [0, 0, 0];
    return [a * (1 - 2 * (y * y + z * z)), a * 2 * (x * y + z * w), a * 2 * (x * z - y * w), 0, b * 2 * (x * y - z * w), b * (1 - 2 * (x * x + z * z)), b * 2 * (y * z + x * w), 0,
        c * 2 * (x * z + y * w), c * 2 * (y * z - x * w), c * (1 - 2 * (x * x + y * y)), 0, p, q, r, 1];
};
// Adds the triangles of a file to T: nine numbers each, and whose they are
function load(file, inside, T) {
    const b = fs.readFileSync(file), L = b.readUInt32LE(12), j = JSON.parse(b.subarray(20, 20 + L)), bin = 28 + L;
    const read = i => {
        const a = j.accessors[i], v = j.bufferViews[a.bufferView], n = {SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4}[a.type], t = a.componentType, w = t === 5126 || t === 5125 ? 4 : t === 5123 || t === 5122 ? 2 : 1;
        const o = bin + (v.byteOffset || 0) + (a.byteOffset || 0), s = v.byteStride || n * w, out = new Float64Array(a.count * n);
        for (let k = 0; k < a.count; ++k) for (let c = 0; c < n; ++c) { const p = o + k * s + c * w; out[k * n + c] = t === 5126 ? b.readFloatLE(p) : t === 5125 ? b.readUInt32LE(p) : t === 5123 ? b.readUInt16LE(p) : b[p]; }
        return out;
    };
    const visit = (index, above) => {
        const node = j.nodes[index], m = multiply(above, local(node));
        for (const p of node.mesh === undefined ? [] : j.meshes[node.mesh].primitives) {
            if (p.mode !== undefined && p.mode !== 4) continue;
            const P = read(p.attributes.POSITION), I = p.indices === undefined ? null : read(p.indices), n = I ? I.length : P.length / 3, name = p.material === undefined ? '' : j.materials[p.material].name || '';
            const two = name ? twoSided(name) : true, flip = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[4] * (m[1] * m[10] - m[2] * m[9]) + m[8] * (m[1] * m[6] - m[2] * m[5]) < 0;
            for (let k = 0; k + 2 < n; k += 3) {
                for (const q of flip ? [0, 2, 1] : [0, 1, 2]) { const i = (I ? I[k + q] : k + q) * 3, x = P[i], y = P[i + 1], z = P[i + 2]; T.v.push(m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13], m[2] * x + m[6] * y + m[10] * z + m[14]); }
                T.inside.push(inside); T.two.push(two); T.what.push((node.name || '') + ', ' + name);
            }
        }
        for (const c of node.children || []) visit(c, m);
    };
    const kids = new Set(j.nodes.flatMap(n => n.children || []));
    j.nodes.forEach((_, i) => kids.has(i) || visit(i, [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]));
}

// ---------------------------------------------------------------- a tree of boxes over the triangles, so that a ray meets few of them
function tree(T) {
    const n = T.inside.length, v = T.v, E = new Float64Array(n * 9), C = new Float64Array(n * 3), order = new Int32Array(n), box = [], kids = [], first = [], count = [];
    for (let i = 0; i < n; ++i) { order[i] = i; for (let k = 0; k < 3; ++k) { E[i * 9 + k] = v[i * 9 + k]; E[i * 9 + 3 + k] = v[i * 9 + 3 + k] - v[i * 9 + k]; E[i * 9 + 6 + k] = v[i * 9 + 6 + k] - v[i * 9 + k]; C[i * 3 + k] = (v[i * 9 + k] + v[i * 9 + 3 + k] + v[i * 9 + 6 + k]) / 3; } }
    const build = (a, b) => {
        const me = count.length, lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9], cl = [1e9, 1e9, 1e9], ch = [-1e9, -1e9, -1e9];
        for (let i = a; i < b; ++i) { const t = order[i]; for (let k = 0; k < 3; ++k) { for (let q = 0; q < 9; q += 3) { const x = v[t * 9 + q + k]; if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; } const c = C[t * 3 + k]; if (c < cl[k]) cl[k] = c; if (c > ch[k]) ch[k] = c; } }
        box.push(...lo, ...hi); kids.push(0, 0); first.push(a); count.push(0);
        const axis = ch[0] - cl[0] > ch[1] - cl[1] ? (ch[0] - cl[0] > ch[2] - cl[2] ? 0 : 2) : ch[1] - cl[1] > ch[2] - cl[2] ? 1 : 2;
        if (b - a <= 4 || ch[axis] - cl[axis] < 1e-6) { count[me] = b - a; return me; }
        const part = Array.from(order.subarray(a, b)).sort((p, q) => C[p * 3 + axis] - C[q * 3 + axis]); order.set(part, a); const mid = (a + b) >> 1;
        kids[me * 2] = build(a, mid); kids[me * 2 + 1] = build(mid, b); return me;
    };
    build(0, n);
    return {E, order, box: Float64Array.from(box), kids: Int32Array.from(kids), first: Int32Array.from(first), count: Int32Array.from(count), two: Uint8Array.from(T.two), inside: Uint8Array.from(T.inside)};
}
const stack = new Int32Array(256), hit = {out: 0, in: 0, inI: -1, back: 0, backI: -1};
// The nearest faces that are seen, of the outside and of the inside, and the nearest back of the outside, which is not seen. any: is anything at all in the way, up to `far`?
function trace(B, ox, oy, oz, dx, dy, dz, far, any) {
    const {E, order, box, kids, first, count, two, inside} = B, ix = 1 / (dx || 1e-12), iy = 1 / (dy || 1e-12), iz = 1 / (dz || 1e-12); let seen = far, ins = Infinity, ii = -1, back = Infinity, bi = -1, sp = 0; stack[sp++] = 0;
    while (sp) {
        const n = stack[--sp], o = n * 6; let t0 = (box[o] - ox) * ix, t1 = (box[o + 3] - ox) * ix, a, c;
        if (t0 > t1) { a = t0; t0 = t1; t1 = a; }
        a = (box[o + 1] - oy) * iy; c = (box[o + 4] - oy) * iy; if (a > c) { const s = a; a = c; c = s; } if (a > t0) t0 = a; if (c < t1) t1 = c;
        a = (box[o + 2] - oz) * iz; c = (box[o + 5] - oz) * iz; if (a > c) { const s = a; a = c; c = s; } if (a > t0) t0 = a; if (c < t1) t1 = c;
        if (t1 < 0 || t0 > t1 || t0 > seen) continue;
        if (!count[n]) { stack[sp++] = kids[n * 2]; stack[sp++] = kids[n * 2 + 1]; continue; }
        for (let k = first[n], e = k + count[n]; k < e; ++k) {
            const t = order[k], q = t * 9, ax = E[q + 3], ay = E[q + 4], az = E[q + 5], bx = E[q + 6], by = E[q + 7], bz = E[q + 8];
            const px = dy * bz - dz * by, py = dz * bx - dx * bz, pz = dx * by - dy * bx, det = ax * px + ay * py + az * pz;
            if (det > -1e-12 && det < 1e-12) continue;
            const inv = 1 / det, sx = ox - E[q], sy = oy - E[q + 1], sz = oz - E[q + 2], u = (sx * px + sy * py + sz * pz) * inv;
            if (u < 0 || u > 1) continue;
            const qx = sy * az - sz * ay, qy = sz * ax - sx * az, qz = sx * ay - sy * ax, w = (dx * qx + dy * qy + dz * qz) * inv;
            if (w < 0 || u + w > 1) continue;
            const d = (bx * qx + by * qy + bz * qz) * inv;
            if (d < 1e-4) continue;
            if (any) { if (d < far) return true; continue; }
            if (det > 0 || two[t]) { if (inside[t]) { if (d < ins) { ins = d; ii = t; } } else if (d < seen) seen = d; } else if (!inside[t] && d < back) { back = d; bi = t; }
        }
    }
    if (any) return false;
    hit.out = seen; hit.in = ins; hit.inI = ii; hit.back = back; hit.backI = bi; return ii >= 0 || bi >= 0;
}

// ---------------------------------------------------------------- looking
const rad = Math.PI / 180, AZ = Math.round(360 / DEG), EL = Math.round((HIGH - LOW) / DEG) + 1, dirs = new Float64Array(AZ * EL * 3);
for (let i = 0; i < AZ; ++i) for (let k = 0; k < EL; ++k) { const a = (i + .37) * DEG * rad, e = (LOW + k * DEG + .21) * rad, o = (i * EL + k) * 3; dirs[o] = Math.cos(a) * Math.cos(e); dirs[o + 1] = Math.sin(e); dirs[o + 2] = Math.sin(a) * Math.cos(e); }
const KINDS = ['the inside is seen from outside', 'the back of the outside is seen: a floor or a wall is missing'];
function look(name) {
    const T = {v: [], inside: [], two: [], what: []}; load(path.join(ROOT, name + '.glb'), 0, T);
    if (fs.existsSync(path.join(ROOT, name + '_inside.glb'))) load(path.join(ROOT, name + '_inside.glb'), 1, T);
    const open = OPEN.test(name), B = tree(T), lo = B.box.subarray(0, 3), hi = B.box.subarray(3, 6), flag = new Uint8Array(AZ * EL), at = new Float32Array(AZ * EL * 3), cells = new Map(); let eyes = 0;
    for (let ex = lo[0] - FAR + .31; ex < hi[0] + FAR; ex += STEP) for (let ez = lo[2] - FAR + .43; ez < hi[2] + FAR; ez += STEP) {
        if (trace(B, ex, .05, ez, 0, 1, 0, 1e9, true)) continue; // under a roof, or in something
        let free = true; for (let i = 0; i < 8 && free; ++i) for (const h of [.6, 1.2, EYE]) if (trace(B, ex, h, ez, Math.cos(i * Math.PI / 4), 0, Math.sin(i * Math.PI / 4), .35, true)) { free = false; break; }
        if (!free) continue;
        ++eyes; flag.fill(0);
        for (let r = 0; r < AZ * EL; ++r) {
            const o = r * 3, dx = dirs[o], dy = dirs[o + 1], dz = dirs[o + 2];
            if (!trace(B, ex, EYE, ez, dx, dy, dz, 1e9, false)) continue;
            // a back counts when nothing is seen for 5 cm behind it, the inside when it is 2 cm before the outside: window frames of both lie in each other
            const k = hit.back + .05 < Math.min(hit.out, hit.in) ? 2 : hit.in + .02 < hit.out && !open ? 1 : 0;
            if (!k) continue;
            const d = k === 2 ? hit.back : hit.in; flag[r] = k; at[o] = ex + dx * d; at[o + 1] = EYE + dy * d; at[o + 2] = ez + dz * d; hits[r] = k === 2 ? hit.backI : hit.inI;
        }
        for (let i = 0; i < AZ; ++i) for (let k = 0; k + 1 < EL; ++k) {
            const a = i * EL + k, b = ((i + 1) % AZ) * EL + k, f = flag[a] & 3;
            if (!f || (flag[a + 1] & 3) !== f || (flag[b] & 3) !== f || (flag[b + 1] & 3) !== f) continue;
            for (const r of [a, a + 1, b, b + 1]) if (!(flag[r] & 4)) {
                flag[r] |= 4; const o = r * 3, key = `${f},${Math.floor(at[o] / CELL)},${Math.floor(at[o + 1] / CELL)},${Math.floor(at[o + 2] / CELL)}`; let c = cells.get(key);
                if (!c) cells.set(key, c = {n: 0, what: new Map(), eyes: new Map(), lo: [1e9, 1e9, 1e9], hi: [-1e9, -1e9, -1e9]});
                ++c.n; const w = T.what[hits[r]]; c.what.set(w, (c.what.get(w) || 0) + 1); const e = `${ex.toFixed(1)}, ${(-ez).toFixed(1)}`; c.eyes.set(e, (c.eyes.get(e) || 0) + 1);
                for (let q = 0; q < 3; ++q) { c.lo[q] = Math.min(c.lo[q], at[o + q]); c.hi[q] = Math.max(c.hi[q], at[o + q]); }
            }
        }
    }
    // cells that touch are one place
    const keys = [...cells.keys()], group = new Map(keys.map(k => [k, k])), find = k => { while (group.get(k) !== k) k = group.get(k); return k; };
    for (const k of keys) { const [f, x, y, z] = k.split(',').map(Number); for (let a = -1; a < 2; ++a) for (let b = -1; b < 2; ++b) for (let c = -1; c < 2; ++c) { const q = `${f},${x + a},${y + b},${z + c}`; if (cells.has(q)) group.set(find(q), find(k)); } }
    const places = new Map();
    for (const k of keys) {
        const g = find(k), c = cells.get(k); let p = places.get(g);
        if (!p) places.set(g, p = {kind: +k[0], n: 0, what: new Map(), eyes: new Map(), lo: [1e9, 1e9, 1e9], hi: [-1e9, -1e9, -1e9]});
        p.n += c.n; for (const [w, m] of c.what) p.what.set(w, (p.what.get(w) || 0) + m); for (const [w, m] of c.eyes) p.eyes.set(w, (p.eyes.get(w) || 0) + m);
        for (let q = 0; q < 3; ++q) { p.lo[q] = Math.min(p.lo[q], c.lo[q]); p.hi[q] = Math.max(p.hi[q], c.hi[q]); }
    }
    const most = m => [...m].sort((a, b) => b[1] - a[1])[0][0], span = (a, b) => Math.abs(a - b) < .15 ? ((a + b) / 2).toFixed(2) : `${Math.min(a, b).toFixed(2)} to ${Math.max(a, b).toFixed(2)}`;
    const found = [...places.values()].filter(p => p.n >= FEW).sort((a, b) => b.n - a.n);
    found.slice(0, loud ? 99 : 6).forEach(p => console.log(`${name}: ${KINDS[p.kind - 1]} at x ${span(p.lo[0], p.hi[0])}, y ${span(-p.lo[2], -p.hi[2])}, z ${span(p.lo[1], p.hi[1])} (${most(p.what)}), best from ${most(p.eyes)}, ${p.n} looks`));
    if (found.length > 6 && !loud) console.log(`${name}: and ${found.length - 6} more places`);
    if (loud) console.log(`  ${name}: ${T.inside.length} triangles, ${eyes} places to stand`);
    return found.length;
}
const hits = new Int32Array(AZ * EL);
let bad = 0, files = 0;
for (const g of fs.readdirSync(ROOT).sort()) {
    if (!fs.statSync(path.join(ROOT, g)).isDirectory()) continue;
    for (const f of fs.readdirSync(path.join(ROOT, g)).sort()) {
        if (!f.endsWith('_solid.glb')) continue;
        const name = g + '/' + f.slice(0, -10);
        if (only.length && !only.some(o => name.startsWith(o))) continue;
        ++files; bad += look(name);
    }
}
console.log(`${files} buildings, ${bad} holes`); process.exitCode = bad ? 1 : 0;
