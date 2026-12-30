// Sculpt.cjs: the shapes of animals, written as soft limbs and balls and built by the modeling program of 3D Builds. See BEASTS.md, "From a sculpture".
//
//   const S = require('<this file>');
//   S.build('<folder of this animal>', {                       // makes <folder>/<part>.stl for each part, and shape.json for BeastShape.py pack
//       skin: { shapes: [S.limb([[0, 400, 700], [0, -300, 850]], [[500, 300, 480], [520, 320, 560]]), ...], detail: 6, triangles: 40000 },
//       claws: { shapes: [...], detail: 2, triangles: 900 } }, { mouths: [{ line: [[y, z], ...] }] });
//
// Millimeters; the animal looks along -y, z is up, its left side is +x, the feet stand on z = 0. { pair: true }: also mirrored to the other side.
// CAD: the script that starts the program (it checks the program's checksum each time).
const fs = require('fs'), path = require('path'), { spawnSync } = require('child_process');
const n = v => String(Math.round(v * 10) / 10), mm = v => v === 0 ? '0' : n(v) + ' mm', p = a => '[' + a.map(mm).join(', ') + ']';
const more = q => Object.entries(q || {}).map(([k, v]) => `, ${k}: ` + (k === 'turn' ? '[' + v.map(x => x === 0 ? '0' : x + ' deg').join(', ') + ']' : k === 'at' ? p(v) : typeof v === 'boolean' ? v : typeof v === 'number' ? mm(v) : v)).join('');
// ball: middle, and how wide, long and high it is ([x, y, z] or one number). blend: how softly it runs into what is there already
const ball = (at, d, q) => `ball(${p(at)}, d: ${Array.isArray(d) ? p(d) : mm(d)}${more(q)})`;
// limb: a soft body along points; at each point how thick it is (one number, or [x, y, z] for one that is not round)
const limb = (points, d, q) => `limb([${points.map(p).join(', ')}], d: [${(Array.isArray(d) ? d : points.map(() => d)).map(x => Array.isArray(x) ? p(x) : mm(x)).join(', ')}]${more(q)})`;
const cut = (shape, q) => `cut(${shape}${more(q)})`, keep = (shape, q) => `keep(${shape}${more(q)})`, group = (shapes, q) => `group([${shapes.join(', ')}]${more(q)})`;
// plate: a flat outline with a thickness, for ears, fins, membranes and scutes: points [u, v] on the plane 'xy', 'xz' or 'yz'
const plate = (points, thick, on, q) => `slab(polygon([${points.map(p).join(', ')}]), ${mm(thick)}, on: ${on}${more(q)})`;
const floor = (z = 0) => cut(`slab(rect(6000 mm, 6000 mm), 400 mm, on: xy, at: [0, 0, ${mm(z - 200)}])`, { blend: 1 }); // flat soles

function build(folder, parts, { mouths = [], only = null } = {}) {
    const cad = process.env.CAD; if (!cad) throw new Error('CAD must name the script that starts the modeling program');
    fs.mkdirSync(folder, { recursive: true });
    for (const [name, part] of Object.entries(parts)) {
        if (only && !only.includes(name)) continue;
        const dir = path.join(folder, 'cad', name, 'project'); fs.mkdirSync(dir, { recursive: true });
        fs.writeFileSync(path.join(dir, 'main.part.txt'), `partdown 3\npart "${name}" {\n  material "Clay" (density: 1000 kg/m3)\n  color "#7a5238"\n  made by "digital sculpting"\n  shape = sculpt([\n    ${part.shapes.flat(9).join(',\n    ')}\n  ], blend: ${mm(part.blend ?? 40)}, detail: ${mm(part.detail ?? 6)})\n}\n`);
        const stl = path.join(folder, name + '.stl'), slash = q => q.replace(/\\/g, '/'), run = (call, json) => { const r = spawnSync('bash', [slash(cad), call, slash(dir), JSON.stringify(json)], { encoding: 'utf8', maxBuffer: 1 << 28 }); return (r.stdout || '') + (r.stderr || '') + (r.error || ''); };
        let said = ''; fs.rmSync(stl, { force: true });
        if (!fs.existsSync(path.join(dir, 'manifest.txt'))) said += run('design.start', { title: name, units: 'metric', couldInjure: false, hideNote: true, risks: [] });
        said += run('model.export', { file: slash(stl) });
        if (!fs.existsSync(stl)) { const e = said.split('\n').filter(l => /error/i.test(l)); console.log(`## ${name}: NOT BUILT\n` + (e.length ? e : said.split('\n').slice(-12)).join('\n').slice(0, 2500)); process.exitCode = 1; continue; }
        const b = fs.readFileSync(stl), count = b.readUInt32LE(80), lo = [1e9, 1e9, 1e9], hi = [-1e9, -1e9, -1e9]; if (b.length !== 84 + count * 50) throw new Error(stl + ' is no binary STL');
        for (let i = 0; i < count; i++) for (let c = 0; c < 9; c++) { const v = b.readFloatLE(84 + i * 50 + 12 + c * 4); lo[c % 3] = Math.min(lo[c % 3], v); hi[c % 3] = Math.max(hi[c % 3], v); }
        console.log(`## ${name}: ${count} triangles, x ${n(lo[0])} … ${n(hi[0])}, y ${n(lo[1])} … ${n(hi[1])}, z ${n(lo[2])} … ${n(hi[2])}`);
    }
    fs.writeFileSync(path.join(folder, 'shape.json'), JSON.stringify({ parts: Object.fromEntries(Object.entries(parts).map(([k, v]) => [k, v.triangles ?? 1000])), mouths }, null, 1));
}
module.exports = { ball, limb, cut, keep, group, plate, floor, build };
