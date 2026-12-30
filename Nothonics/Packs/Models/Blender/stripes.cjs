// Finds textures that are smeared into stripes or squeezed thin, in finished models: node stripes.cjs [Trees Plants/Log …]
// node stripes.cjs --test tries it on tubes that are right and wrong.
// check.cjs asks it too. Nobody has to look at a picture for this.
//
// For each triangle it works out how fast the texture moves over the surface: along the way it moves fastest, and across that.
// Both are compared with what is usual for the same material in the same model (the median, by area).
//   stripes:  one way the texture stands almost still (STILL times slower than usual), so one row or column of the picture is
//             drawn out over the whole face. A mirrored texture does this when it turns back inside a face instead of at a point
//             (the bark of all trees once did), and so does a texture that is laid on from the side along a face.
//   squeezed: the texture runs FAST times faster than usual: a face that goes the wrong way around a seam holds the whole picture.
// A triangle whose corners all sit at one place in the texture has one color on purpose and is left out.
// Only what covers at least SHARE of a material's surface in a model, and at least AREA m², is said.
// It cannot see the picture: on a plain material (iron, a glow) stripes are true but nobody sees them.
const fs = require('fs'), path = require('path');
const STILL = 50, FAST = 8, SHARE = {stripes: .02, squeezed: .06}, AREA = .01;
const SIZE = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}, COUNT = {SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4};
const READ = {5120: 'readInt8', 5121: 'readUInt8', 5122: 'readInt16LE', 5123: 'readUInt16LE', 5125: 'readUInt32LE', 5126: 'readFloatLE'}, ONE = {5120: 127, 5121: 255, 5122: 32767, 5123: 65535};
const multiply = (a, b) => { const m = Array(16).fill(0); for (let c = 0; c < 4; ++c) for (let r = 0; r < 4; ++r) for (let k = 0; k < 4; ++k) m[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k]; return m; };
const local = n => {
    if (n.matrix) return n.matrix;
    const [x, y, z, w] = n.rotation || [0, 0, 0, 1], [a, b, c] = n.scale || [1, 1, 1], [p, q, r] = n.translation || [0, 0, 0];
    return [a * (1 - 2 * (y * y + z * z)), a * 2 * (x * y + z * w), a * 2 * (x * z - y * w), 0, b * 2 * (x * y - z * w), b * (1 - 2 * (x * x + z * z)), b * 2 * (y * z + x * w), 0,
        c * 2 * (x * z + y * w), c * 2 * (y * z - x * w), c * (1 - 2 * (x * x + y * y)), 0, p, q, r, 1];
};
function numbers(json, bin, index) {
    const a = json.accessors[index], n = COUNT[a.type], out = new Float64Array(a.count * n);
    if (a.bufferView === undefined) return out;
    const view = json.bufferViews[a.bufferView], size = SIZE[a.componentType], step = view.byteStride || size * n, at = (view.byteOffset || 0) + (a.byteOffset || 0);
    const read = READ[a.componentType], by = a.normalized ? 1 / ONE[a.componentType] : 1;
    for (let i = 0; i < a.count; ++i) for (let c = 0; c < n; ++c) out[i * n + c] = bin[read](at + i * step + c * size) * by;
    return out;
}
// Every triangle that has a texture: {material, area (m²), fast, slow (texture units for each meter, the two ways)}.
function triangles(bytes) {
    const length = bytes.readUInt32LE(12), json = JSON.parse(bytes.subarray(20, 20 + length)), bin = bytes.subarray(28 + length), out = [], placed = new Map();
    const visit = (index, above) => {
        const node = json.nodes[index], m = node.skin === undefined ? multiply(above, local(node)) : above;
        if (node.mesh !== undefined && !placed.has(node.mesh)) placed.set(node.mesh, m);
        for (const child of node.children || []) visit(child, m);
    };
    const children = new Set((json.nodes || []).flatMap(n => n.children || []));
    (json.nodes || []).forEach((_, i) => children.has(i) || visit(i, [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]));
    for (const [index, mesh] of (json.meshes || []).entries()) for (const p of mesh.primitives) {
        if ((p.mode ?? 4) !== 4 || p.attributes.TEXCOORD_0 === undefined || p.attributes.POSITION === undefined) continue;
        const P = numbers(json, bin, p.attributes.POSITION), U = numbers(json, bin, p.attributes.TEXCOORD_0), m = placed.get(index);
        const I = p.indices === undefined ? Float64Array.from({length: P.length / 3}, (_, i) => i) : numbers(json, bin, p.indices);
        const material = p.material === undefined ? '' : json.materials[p.material].name;
        const edge = (a, b) => { const d = [0, 1, 2].map(k => P[b * 3 + k] - P[a * 3 + k]); return m ? [0, 1, 2].map(i => m[i] * d[0] + m[4 + i] * d[1] + m[8 + i] * d[2]) : d; };
        for (let t = 0; t + 2 < I.length; t += 3) {
            const a = I[t], b = I[t + 1], c = I[t + 2], e = edge(a, b), f = edge(a, c), long = Math.hypot(...e);
            if (long < 1e-9) continue;
            const x = e.map(q => q / long), fx = f[0] * x[0] + f[1] * x[1] + f[2] * x[2], fy = Math.hypot(f[0] - fx * x[0], f[1] - fx * x[1], f[2] - fx * x[2]), area = long * fy / 2;
            if (area < 1e-10) continue;
            // The texture's steps along x and y of the face: J * [[long, fx], [0, fy]] = [u(b) - u(a), u(c) - u(a)]. Its two stretches are what is wanted.
            const u1 = U[b * 2] - U[a * 2], v1 = U[b * 2 + 1] - U[a * 2 + 1], u2 = U[c * 2] - U[a * 2], v2 = U[c * 2 + 1] - U[a * 2 + 1];
            const j00 = u1 / long, j10 = v1 / long, j01 = (u2 - j00 * fx) / fy, j11 = (v2 - j10 * fx) / fy;
            const s = (j00 * j00 + j01 * j01 + j10 * j10 + j11 * j11) / 2, d = j00 * j11 - j01 * j10, q = Math.sqrt(Math.max(s * s - d * d, 0));
            out.push({material, area, fast: Math.sqrt(s + q), slow: Math.sqrt(Math.max(s - q, 0))});
        }
    }
    return out;
}
// What is wrong in one file: [{material, what: 'stripes' or 'squeezed', share (0 to 1 of the material's surface), area (m²)}].
function smears(bytes) {
    const by = new Map(), out = [];
    for (const t of triangles(bytes)) (by.get(t.material) || by.set(t.material, []).get(t.material)).push(t);
    for (const [material, all] of by) {
        const whole = all.reduce((a, t) => a + t.area, 0), live = all.filter(t => t.fast > 1e-9).sort((a, b) => a.fast - b.fast), half = live.reduce((a, t) => a + t.area, 0) / 2;
        let usual = 0, sum = 0;
        for (const t of live) if ((sum += t.area) >= half) { usual = t.fast; break; }
        const tests = {stripes: t => t.fast > 1e-9 && t.slow < usual / STILL, squeezed: t => t.fast > usual * FAST};
        for (const what in tests) {
            const area = all.filter(tests[what]).reduce((a, t) => a + t.area, 0);
            if (area >= AREA && area >= whole * SHARE[what]) out.push({material, what, share: area / whole, area});
        }
    }
    return out;
}
const words = s => s.what === 'stripes' ? `${s.material}: the texture is smeared into stripes on ${Math.round(s.share * 100)}% of it (${s.area.toFixed(2)} m²)`
    : `${s.material}: the texture is squeezed thin on ${Math.round(s.share * 100)}% of it (${s.area.toFixed(2)} m²)`;
module.exports = {triangles, smears, words};
// A tube of 2 m around which the texture lies as place(j) says, j = 0 … sides; welded: the last points are the first ones again.
function tube(sides, place, welded = false) {
    const k = welded ? sides : sides + 1, P = [], U = [], I = [];
    for (const y of [0, 2]) for (let j = 0; j < k; ++j) P.push(Math.cos(j / sides * 2 * Math.PI), y, Math.sin(j / sides * 2 * Math.PI)), U.push(place(j), y);
    for (let j = 0; j < sides; ++j) { const a = j, b = (j + 1) % k; I.push(a, b, b + k, a, b + k, a + k); }
    const bin = Buffer.concat([Buffer.from(new Float32Array(P).buffer), Buffer.from(new Float32Array(U).buffer), Buffer.from(new Uint16Array(I).buffer)]), views = [P.length * 4, U.length * 4, I.length * 2];
    let json = JSON.stringify({asset: {version: '2.0'}, scene: 0, scenes: [{nodes: [0]}], nodes: [{mesh: 0}], materials: [{name: 'Bark'}], buffers: [{byteLength: bin.length}],
        meshes: [{primitives: [{attributes: {POSITION: 0, TEXCOORD_0: 1}, indices: 2, material: 0}]}], bufferViews: views.map((n, i) => ({buffer: 0, byteOffset: views.slice(0, i).reduce((a, b) => a + b, 0), byteLength: n})),
        accessors: [{bufferView: 0, componentType: 5126, count: 2 * k, type: 'VEC3'}, {bufferView: 1, componentType: 5126, count: 2 * k, type: 'VEC2'}, {bufferView: 2, componentType: 5123, count: I.length, type: 'SCALAR'}]});
    json += ' '.repeat(-json.length & 3);
    const head = Buffer.alloc(20); head.writeUInt32LE(0x46546C67, 0), head.writeUInt32LE(2, 4), head.writeUInt32LE(28 + json.length + bin.length, 8), head.writeUInt32LE(json.length, 12), head.writeUInt32LE(0x4E4F534A, 16);
    const mid = Buffer.alloc(8); mid.writeUInt32LE(bin.length, 0), mid.writeUInt32LE(0x004E4942, 4);
    return Buffer.concat([head, Buffer.from(json), mid, bin]);
}
// node stripes.cjs --test: does it find what it is for, and nothing in what is right?
function test() {
    const around = n => j => j / n * 2 * Math.PI, inside = n => j => Math.abs(((j / n + .25) % 1) * 2 - 1) * Math.PI; // the second is how bark was once laid on
    const atPoints = n => j => { const h = n >> 1, k = (j + n - ((n + 2) >> 2)) % n; return (k <= h ? k / h : (n - k) / (n - h)) * Math.PI; }; // mirrored() of PlantKit.py
    const cases = [['a texture once around', tube(12, around(12)), ''], ['mirrored, turning at points, 14 sides', tube(14, atPoints(14)), ''], ['mirrored, turning at points, 9 sides', tube(9, atPoints(9)), ''],
        ['mirrored, turning inside a face', tube(14, inside(14)), 'stripes 14%'], ['mirrored, 12 sides, where the old way was right', tube(12, inside(12)), ''], ['welded where the texture starts again', tube(12, around(12), true), 'squeezed 8%']];
    let bad = 0;
    for (const [name, bytes, want] of cases) {
        const got = smears(bytes).map(s => `${s.what} ${Math.round(s.share * 100)}%`).join(', ');
        console.log(`${got === want ? 'ok  ' : 'BAD '} ${name}: ${got || 'nothing'}${got === want ? '' : ', but it should be: ' + (want || 'nothing')}`); bad += got !== want;
    }
    process.exitCode = bad ? 1 : 0;
}
if (require.main === module && process.argv[2] === '--test') test();
else if (require.main === module) {
    const root = path.join(__dirname, '../Assets/Models'), only = process.argv.slice(2);
    const walk = d => fs.readdirSync(d, {withFileTypes: true}).flatMap(e => e.isDirectory() ? walk(path.join(d, e.name)) : e.name.endsWith('.glb') ? [path.join(d, e.name)] : []);
    let files = 0, bad = 0;
    for (const f of walk(root)) {
        const n = path.relative(root, f).replace(/\\/g, '/').slice(0, -4);
        if (only.length && !only.some(o => n.startsWith(o)) || n.endsWith('_solid')) continue;
        const found = smears(fs.readFileSync(f)); files++; bad += found.length ? 1 : 0;
        for (const s of found) console.log(`${n}: ${words(s)}`);
    }
    console.log(`${files} models, ${bad} with smeared or squeezed textures`); process.exitCode = bad ? 1 : 0;
}
