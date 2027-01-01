// What hair and beards lie on, as numbers for Source/People/HairSkull.inl: how far the skin is from the middle of the head, by direction,
// and from a line down through neck and trunk, by height and direction. From the finished models, a man's and a woman's.
//   node skull.cjs > ../Source/People/HairSkull.inl
const fs = require('fs'), path = require('path');
const dir = path.join(__dirname, '../Assets/Models/People');

function load(name) {
    const b = fs.readFileSync(path.join(dir, name + '.glb')), l = b.readUInt32LE(12), j = JSON.parse(b.slice(20, 20 + l)), bin = b.slice(28 + l), out = {};
    const read = (i) => {
        const a = j.accessors[i], v = j.bufferViews[a.bufferView], n = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4 }[a.type], size = { 5126: 4, 5125: 4, 5123: 2, 5121: 1 }[a.componentType], stride = v.byteStride || n * size, r = [];
        for (let k = 0; k < a.count; ++k) for (let c = 0; c < n; ++c) {
            const at = (v.byteOffset || 0) + (a.byteOffset || 0) + k * stride + c * size;
            r.push(a.componentType === 5126 ? bin.readFloatLE(at) : a.componentType === 5125 ? bin.readUInt32LE(at) : a.componentType === 5123 ? bin.readUInt16LE(at) : bin.readUInt8(at));
        }
        return r;
    };
    for (const n of j.nodes) if (n.mesh !== undefined) {
        const t = [];
        for (const p of j.meshes[n.mesh].primitives) {
            const P = read(p.attributes.POSITION);
            for (const i of read(p.indices)) t.push([P[i * 3], P[i * 3 + 1], P[i * 3 + 2]]);
        }
        out[n.name] = t;
    }
    return out;
}
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
function hit(tris, o, d, most) { // the farthest one
    let far = 0;
    for (let i = 0; i < tris.length; i += 3) {
        const e1 = sub(tris[i + 1], tris[i]), e2 = sub(tris[i + 2], tris[i]), p = cross(d, e2), det = dot(e1, p);
        if (Math.abs(det) < 1e-12) continue;
        const s = sub(o, tris[i]), u = dot(s, p) / det, q = cross(s, e1), v = dot(d, q) / det, t = dot(e2, q) / det;
        if (u < -1e-4 || v < -1e-4 || u + v > 1.0001 || t < 0 || t > most) continue;
        far = Math.max(far, t);
    }
    return far;
}
const rad = Math.PI / 180, W = 48, H = 25, middle = [0, 1.68, 0.012], levels = 28, low = 0.86, step = 0.03;
const fill = (row, open) => row.map((x, a) => { if (x) return x; if (open) return 0.27; let l = 1, r = 1; while (!row[(a + W * 4 - l) % W]) ++l; while (!row[(a + r) % W]) ++r; return (row[(a + W * 4 - l) % W] * r + row[(a + r) % W] * l) / (l + r); });
const print = (name, w, rows) => console.log(`constexpr u16 ${name}[][${w}] = { // tenths of a millimeter\n${rows.map((r) => '    {' + r.map((x) => Math.round(x * 1e4)).join(', ') + '},').join('\n')}\n};`);
console.log('// Made by Blender/skull.cjs from the models HeadM, HeadF, BodyM and BodyF\nconstexpr u32 kAround = ' + W + ', kUp = ' + H + ', kLevels = ' + levels + ';\nconstexpr Vec3 kMiddle{0.0f, 1.68f, 0.012f};\nconstexpr f32 kLow = ' + low + 'f, kStep = ' + step + 'f, kAxisZ = 0.02f;');
for (const sex of ['M', 'F']) {
    const head = load('Head' + sex + '_1').Head, body = Object.entries(load('Body' + sex + '_1')).filter(([n]) => /Torso|Legs/.test(n)).flatMap(([, t]) => t), rows = [], trunk = [];
    const both = body.concat(head);
    // From straight down to straight up; around from the front (-z) to their right (+x) and on
    for (let e = 0; e < H; ++e) {
        const el = (-90 + 180 * e / (H - 1)) * rad;
        rows.push(Array.from({ length: W }, (_, a) => { const az = a * 360 / W * rad; const d = [Math.sin(az) * Math.cos(el), Math.sin(el), -Math.cos(az) * Math.cos(el)]; return hit(head, middle, d, 1) || hit(both, middle, d, 0.17) || 0.05; })); // the neck goes on in the body
    }
    for (let l = 0; l < levels; ++l) trunk.push(fill(Array.from({ length: W }, (_, a) => { const az = a * 360 / W * rad; return hit(both, [0, low + l * step, 0.02], [Math.sin(az), 0, -Math.cos(az)], 0.26); }), low + l * step > 1.3));
    print('kSkull' + sex, W, rows), print('kTrunk' + sex, W, trunk);
}
