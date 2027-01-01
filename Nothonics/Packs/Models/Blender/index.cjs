// Writes what the program knows about the models before it loads them (../Source/Index.inl), and the colliders of buildings
// (<Kind>_<n>.collider): node index.cjs, after models have changed.
const fs = require('fs'), path = require('path');
const root = path.join(__dirname, '../Assets/Models');
const TYPES = {5120: [Int8Array, 127], 5121: [Uint8Array, 255], 5122: [Int16Array, 32767], 5123: [Uint16Array, 65535]};
const multiply = (a, b) => { const m = Array(16).fill(0); for (let c = 0; c < 4; ++c) for (let r = 0; r < 4; ++r) for (let k = 0; k < 4; ++k) m[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k]; return m; };
const local = n => {
    if (n.matrix) return n.matrix;
    const [x, y, z, w] = n.rotation || [0, 0, 0, 1], [a, b, c] = n.scale || [1, 1, 1], [p, q, r] = n.translation || [0, 0, 0];
    return [a * (1 - 2 * (y * y + z * z)), a * 2 * (x * y + z * w), a * 2 * (x * z - y * w), 0, b * 2 * (x * y - z * w), b * (1 - 2 * (x * x + z * z)), b * 2 * (y * z + x * w), 0,
        c * 2 * (x * z + y * w), c * 2 * (y * z - x * w), c * (1 - 2 * (x * x + y * y)), 0, p, q, r, 1];
};
function boundsOf(file) {
    const bytes = fs.readFileSync(file), json = JSON.parse(bytes.subarray(20, 20 + bytes.readUInt32LE(12)));
    const low = [Infinity, Infinity, Infinity], high = [-Infinity, -Infinity, -Infinity];
    const visit = (index, above) => {
        const node = json.nodes[index], m = node.skin === undefined ? multiply(above, local(node)) : [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1];
        for (const p of node.mesh === undefined ? [] : json.meshes[node.mesh].primitives) {
            const a = json.accessors[p.attributes.POSITION];
            if (!a.min || !a.max) throw Error(file + ': positions without min and max');
            const by = a.normalized ? 1 / TYPES[a.componentType][1] : 1;
            for (let corner = 0; corner < 8; ++corner) {
                const v = [0, 1, 2].map(i => (corner >> i & 1 ? a.max : a.min)[i] * by);
                for (let i = 0; i < 3; ++i) {
                    const w = m[i] * v[0] + m[4 + i] * v[1] + m[8 + i] * v[2] + m[12 + i];
                    low[i] = Math.min(low[i], w), high[i] = Math.max(high[i], w);
                }
            }
        }
        for (const child of node.children || []) visit(child, m);
    };
    const children = new Set((json.nodes || []).flatMap(n => n.children || []));
    (json.nodes || []).forEach((_, i) => { if (!children.has(i)) visit(i, [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]); });
    return [...low, ...high];
}
const kinds = [], boxes = [];
for (const group of fs.readdirSync(root).sort()) {
    const folder = path.join(root, group);
    if (!fs.statSync(folder).isDirectory()) continue;
    const files = new Set(fs.readdirSync(folder)), names = new Map();
    for (const f of files) {
        const m = /^(.+)_(\d+)\.glb$/.exec(f);
        if (m) names.set(m[1], Math.max(names.get(m[1]) || 0, +m[2]));
    }
    for (const [name, count] of [...names].sort((a, b) => a[0] < b[0] ? -1 : 1)) {
        kinds.push([`${group}/${name}`, count, boxes.length]);
        for (let i = 1; i <= count; ++i) {
            if (!files.has(`${name}_${i}.glb`)) throw Error(`${group}/${name}_${i} is missing`);
            const box = boundsOf(path.join(folder, `${name}_${i}.glb`));
            const has = suffix => files.has(`${name}_${i}_${suffix}.glb`);
            boxes.push([...box.map((v, k) => (k < 3 ? Math.floor : Math.ceil)(+(v * 100).toFixed(3))), has('far') | has('inside') << 1 | has('solid') << 2 | has('shards') << 3]);
            const collider = path.join(folder, `${name}_${i}.collider`), text = `{"model": "@Models/${group}/${name}_${i}_solid.glb", "shape": "mesh"}\n`;
            if (files.has(`${name}_${i}_solid.glb`) && !(fs.existsSync(collider) && fs.readFileSync(collider, 'utf8') === text)) fs.writeFileSync(collider, text);
        }
    }
}
const lines = [];
for (let i = 0; i < boxes.length; i += 5) lines.push('    ' + boxes.slice(i, i + 5).map(b => `{${b.join(', ')}},`).join(' '));
fs.writeFileSync(path.join(__dirname, '../Source/Index.inl'), `// Made by Blender/index.cjs from the models\n// name, versions, its first box\nconstexpr KindRow kKinds[] = {\n${kinds.map(k => `    {"${k[0]}", ${k[1]}, ${k[2]}},`).join('\n')}\n};\n// Centimeters: low x, y, z, high x, y, z; has: 1 far, 2 inside, 4 solid, 8 shards\nconstexpr i16 kBoxes[][7] = {\n${lines.join('\n')}\n};\n`);
// What people's parts cover (Wear in ../Source/Wardrobe.cpp)
const parts = JSON.parse(fs.readFileSync(path.join(root, 'People/Parts.json'), 'utf8')), HIDES = {BodyTorso: 1, BodyArms: 2, BodyLegs: 4, BodyFeet: 8, BodyHands: 16};
const bits = p => p.hides.reduce((all, one) => all | HIDES[one], 0) | (p.hair === 'hide') << 5 | !!p.hidesFace << 6 | (p.hair === false) << 7 | (p.ears === false) << 8 | !!p.long << 9 | (p.sleeves === 'wide') << 10 | !!p.floating << 11 | (p.ears === 'hide') << 12 | (p.hair === 'flat') << 13;
fs.writeFileSync(path.join(__dirname, '../Source/Wear.inl'), `// Made by Blender/index.cjs from People/Parts.json\nconstexpr WearRow kWear[] = {\n${Object.keys(parts).filter(k => bits(parts[k])).map(k => `    {"${k}", ${bits(parts[k])}},`).join('\n')}\n};\n`);
// The words that the bones of beasts were made with (Beast in ../Source/Wardrobe.cpp)
const beasts = [], cap = w => w[0].toUpperCase() + w.slice(1);
for (const [name] of kinds) {
    if (!name.startsWith('Beasts/')) continue;
    const bytes = fs.readFileSync(path.join(root, `${name}_1.glb`)), w = JSON.parse(bytes.subarray(20, 20 + bytes.readUInt32LE(12))).extras.words;
    beasts.push(`    {"${name}", Head::${cap(w.head)}, Tail::${cap(w.tail || 'none')}, ${!!w.squat}, ${!!w.longNeck}, ${!!w.wings}, ${w.heads || 1}, ${w.tails || 1}${w.own ? `, {${w.own.map(q => typeof q === 'number' ? `${q}${Number.isInteger(q) ? '.0' : ''}f` : q).join(', ')}}` : ''}},`);
}
fs.writeFileSync(path.join(__dirname, '../Source/Breeds.inl'), `// Made by Blender/index.cjs from the models\n// kind, head, tail, squat, long neck, wings, heads, tails, its own proportions (CreatureLook::Proportions)\nconstexpr Beast kBeasts[] = {\n${beasts.join('\n')}\n};\n`);
// Creatures whose bones lie elsewhere than their plan puts them (Joints in ../Source/Wardrobe.cpp): the file says "own" in its extras (Body.own in Creatures_flesh.py)
const own = [], places = [];
for (const [name] of kinds) {
    if (!name.startsWith('Creatures/')) continue;
    const bytes = fs.readFileSync(path.join(root, `${name}_1.glb`)), j = JSON.parse(bytes.subarray(20, 20 + bytes.readUInt32LE(12))), x = j.extras && j.extras.own;
    if (!x) continue;
    own.push(`    {"${name}", ${!!x.tucks}, ${places.length}, ${x.joints.length}},`), places.push(...x.joints);
}
const number = q => { const t = String(+q.toFixed(4)); return (t.includes('.') ? t : t + '.0') + 'f'; };
fs.writeFileSync(path.join(__dirname, '../Source/Joints.inl'), `// Made by Blender/index.cjs from the models\n// kind, folded wings of their own, first of its places, how many\nconstexpr Joints kJoints[] = {\n${own.length ? own.join('\n') : '    {"", false, 0, 0},'}\n};\n// Meters, in the engine\'s axes\nconstexpr Vec3 kPlaces[] = {\n${places.length ? places.map(p => `    {${p.map(number).join(', ')}},`).join('\n') : '    {0.0f, 0.0f, 0.0f},'}\n};\n`);
// Where eyes, lips and all else lie in the heads for people with a configuration (Face in ../Source/People/Head.h): People_OwnHeads.py writes it into the files
const faces = [], text = v => Array.isArray(v) ? `{${v.map(text).join(', ')}}` : number(v), order = ['eye', 'ball', 'lid', 'half', 'tilt', 'out', 'up', 'low', 'brow', 'browHalf', 'lips', 'lipTop', 'lipLow', 'noseRoot', 'noseBridge', 'noseTip', 'noseBase', 'wing', 'nostril', 'chin', 'chinLow', 'jaw', 'cheekbone', 'cheek', 'temple', 'ear', 'hairline', 'crown', 'back', 'nape', 'snout'];
for (const [name, count] of kinds) {
    if (!name.startsWith('People/HeadOwn')) continue;
    for (let i = 1; i <= count; ++i) {
        const bytes = fs.readFileSync(path.join(root, `${name}_${i}.glb`)), face = {snout: 0, ...JSON.parse(bytes.subarray(20, 20 + bytes.readUInt32LE(12))).extras.face};
        for (const key of order) if (face[key] === undefined || JSON.stringify(face[key]).includes('null')) throw Error(`${name}_${i} has no ${key}`);
        faces.push(`    {"${name.slice(7)}", ${i}, {${order.map(key => text(face[key])).join(', ')}}},`);
    }
}
fs.writeFileSync(path.join(__dirname, '../Source/People/Faces.inl'), `// Made by Blender/index.cjs from the models: ${order.join(', ')}\n// Meters from the joint of the head, on the right side\nconstexpr FaceRow kFaces[] = {\n${faces.length ? faces.join('\n') : '    {"", 0, {}},'}\n};\n`);
console.log(`${kinds.length} kinds, ${boxes.length} models`);
