// node FarTrees.cjs: writes ../Source/FarTrees.inl, what places::Backdrop knows of the trees that it shows by the thousand.
//
// The pack Models has a simple version of every tree for the distance (Assets/Models/Trees/<Kind>_<n>_far.glb): a trunk, and
// two pictures of the crown that stand crosswise, both from the one picture Plants_TreesFar. A backdrop puts thousands of
// them into one mesh, so it needs where those pictures are and how large they stand. Run this again after the trees or
// their picture were made anew (Blender/Trees.py there); the test Backdrop.KnowsTheTreesAsTheyAre says when that is due.
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const models = path.join(__dirname, '../../Models/Assets');
const kinds = ['Oak', 'Beech', 'Birch', 'Pine', 'Spruce', 'Cedar', 'Palm', 'Willow', 'SwampTree', 'DeadTree', 'SnowPine', 'FruitTree'];

// A PNG with 8 bits a channel: its alpha only
const alphaOf = file => {
    const b = fs.readFileSync(file);
    let o = 8, w = 0, h = 0, type = 0;
    const parts = [];
    while (o < b.length) {
        const n = b.readUInt32BE(o), t = b.toString('ascii', o + 4, o + 8), d = b.subarray(o + 8, o + 8 + n);
        if (t === 'IHDR') w = d.readUInt32BE(0), h = d.readUInt32BE(4), type = d[9];
        else if (t === 'IDAT') parts.push(d);
        o += 12 + n;
    }
    if (type !== 6) throw new Error('the picture of the distant trees has no alpha');
    const raw = zlib.inflateSync(Buffer.concat(parts)), s = w * 4, alpha = new Uint8Array(w * h);
    let prev = Buffer.alloc(s);
    for (let y = 0; y < h; y++) {
        const f = raw[y * (s + 1)], line = Buffer.from(raw.subarray(y * (s + 1) + 1, (y + 1) * (s + 1)));
        for (let i = 0; i < s; i++) {
            const a = i >= 4 ? line[i - 4] : 0, u = prev[i], q = i >= 4 ? prev[i - 4] : 0;
            let v = 0;
            if (f === 1) v = a;
            else if (f === 2) v = u;
            else if (f === 3) v = (a + u) >> 1;
            else if (f === 4) { const p = a + u - q, pa = Math.abs(p - a), pb = Math.abs(p - u), pc = Math.abs(p - q); v = pa <= pb && pa <= pc ? a : pb <= pc ? u : q; }
            line[i] = (line[i] + v) & 255;
        }
        for (let x = 0; x < w; x++) alpha[y * w + x] = line[x * 4 + 3];
        prev = line;
    }
    return { w, h, alpha };
};

// The parts of a .glb: for each, the name of its material, its points and where they are in the picture
const partsOf = file => {
    const b = fs.readFileSync(file), length = b.readUInt32LE(12), j = JSON.parse(b.subarray(20, 20 + length).toString()), bin = b.subarray(20 + length + 8);
    const read = index => {
        const a = j.accessors[index], v = j.bufferViews[a.bufferView], n = { VEC2: 2, VEC3: 3 }[a.type], size = a.componentType === 5126 ? 4 : 2;
        const out = [];
        for (let k = 0; k < a.count; k++) {
            const at = (v.byteOffset || 0) + (a.byteOffset || 0) + (v.byteStride || n * size) * k, one = [];
            for (let c = 0; c < n; c++) one.push(a.componentType === 5126 ? bin.readFloatLE(at + c * 4) : bin.readUInt16LE(at + c * 2) / 65535);
            out.push(one);
        }
        return out;
    };
    return j.meshes.flatMap(m => m.primitives.map(p => ({ material: j.materials[p.material].name, points: read(p.attributes.POSITION), uvs: read(p.attributes.TEXCOORD_0) })));
};

const picture = alphaOf(path.join(models, 'Materials/Plants_TreesFar/Color.png'));
const solid = (u, v) => picture.alpha[Math.min(picture.h - 1, Math.floor(v * picture.h)) * picture.w + Math.min(picture.w - 1, Math.floor(u * picture.w))] > 200;
const f = v => (Math.round(v * 10000) / 10000).toString() + 'f';
const lines = [];
for (const kind of kinds) {
    const versions = [];
    for (let n = 1; n <= 4; n++) {
        const parts = partsOf(path.join(models, `Models/Trees/${kind}_${n}_far.glb`));
        const cards = parts.find(p => p.material.startsWith('Plants_TreesFar')), bark = parts.find(p => !p.material.startsWith('Plants_TreesFar'));
        if (!cards || cards.points.length !== 16) throw new Error(`${kind}_${n}: not two pictures`);
        // Each picture is there twice, for its two sides: the first four points of each pair are enough
        const card = (first, axis) => {
            const p = cards.points.slice(first, first + 4), t = cards.uvs.slice(first, first + 4);
            const low = p.reduce((a, b) => (b[axis] + b[1] < a[axis] + a[1] ? b : a)), high = p.reduce((a, b) => (b[axis] + b[1] > a[axis] + a[1] ? b : a));
            return [low[axis], high[axis], low[1], high[1], ...t[p.indexOf(low)], ...t[p.indexOf(high)]];
        };
        const a = card(0, 0), b = card(8, 2);
        // The trunk below the crown: how thick it is near the ground, and a spot of the first picture that has no hole, for its color
        const foot = bark ? bark.points.filter(p => p[1] > 0.4 && p[1] < 1.8) : [];
        const thick = foot.length ? Math.max(...foot.map(p => Math.hypot(p[0], p[2]))) : 0.04 * a[3];
        let spot = null;
        for (let r = 0; r < 0.5 && !spot; r += 0.02) {
            for (let k = 0; k < 16 && !spot; k++) {
                const u = a[4] + (a[6] - a[4]) * (0.5 + r * Math.cos(k * 0.39)), v = a[5] + (a[7] - a[5]) * (0.5 + r * Math.sin(k * 0.39));
                if (solid(u, v) && solid(u + 0.0015, v) && solid(u - 0.0015, v) && solid(u, v + 0.0015) && solid(u, v - 0.0015)) spot = [u, v];
            }
        }
        if (!spot) throw new Error(`${kind}_${n}: its picture is all holes`);
        versions.push(`{{${a.map(f).join(', ')}}, {${b.map(f).join(', ')}}, ${f(Math.min(Math.max(thick, 0.15), 0.6))}, ${f(spot[0])}, ${f(spot[1])}}`);
    }
    lines.push(`    {"Trees/${kind}", {${versions.join(',\n        ')}}},`);
}
const text = `// Written by Tools/FarTrees.cjs from the distant trees of the pack Models: do not change it by hand.
// For each kind and each of its four versions: the two pictures of the crown that stand crosswise, the first along x and
// the second along z (from, to, bottom, top in meters; then where the lower corner and the upper one are in the picture
// Plants_TreesFar), how thick the trunk is at the ground, and a spot of the picture without a hole.
${lines.join('\n')}
`;
fs.writeFileSync(path.join(__dirname, '../Source/FarTrees.inl'), text);
console.log(`${kinds.length} kinds of trees`);
