// Writes Assets/Customization/shapes.json: node make.cjs. With names after it (or "all") also a picture of them: node make.cjs all out.png [size] [columns]
const fs = require('fs'), path = require('path'), all = { ...require('./tattoos.cjs'), ...require('./signs.cjs'), ...require('./paint.cjs') }; delete all.RUNE;
// Those that go on beside themselves, all around an arm
const around = ['thorns', 'tribalBand', 'knotwork', 'runeRow', 'stripes', 'bands', 'scalesPattern', 'lace'];
const file = path.join(__dirname, '../Assets/Customization/shapes.json'), out = Object.fromEntries(Object.entries(all).map(([k, d]) => [k, String(d)]));
fs.writeFileSync(file, '{\n  "around": ' + JSON.stringify(around) + ',\n  "designs": {\n' + Object.entries(out).map(([k, v]) => `    ${JSON.stringify(k)}: ${JSON.stringify(v)}`).join(',\n') + '\n  }\n}\n');
const lists = JSON.parse(fs.readFileSync(path.join(__dirname, '../Assets/Customization/lists.json'))).lists.designs.map(d => d.id), spots = ['mole', 'beautyMark', 'birthmark', 'birthmarkLarge', 'portWine', 'bruise', 'scarBurn', 'scarBullet', 'own'];
console.log(Object.keys(out).length, 'designs,', (fs.statSync(file).size / 1024).toFixed(0), 'KB', 'missing:', lists.filter(k => !out[k] && !spots.includes(k)).join(' ') || 'none', 'not in the list:', Object.keys(out).filter(k => !lists.includes(k)).join(' ') || 'none');
const [what, picture, size = '150', columns = '12'] = process.argv.slice(2);
if (what) {
    // As Stamps.cpp draws them, four samples each way
    const S = +size, C = +columns, names = what == 'all' ? Object.keys(out) : what.split(','), R = Math.ceil(names.length / C), W = C * S, H = R * S, px = Buffer.alloc(W * H * 3, 236);
    const flat = p => { const t = p.match(/[MLCZ]|-?[\d.]+/g) || [], all = []; let i = 0, c = '', now; while (i < t.length) { if (/[MLCZ]/.test(t[i])) c = t[i++]; if (c == 'Z') { all.at(-1).push(all.at(-1)[0]); c = ''; continue; } const n = () => +t[i++]; if (c == 'M') { now = [n(), n()]; all.push([now]); c = 'L'; } else if (c == 'L') { now = [n(), n()]; all.at(-1).push(now); } else { const a = now, b = [n(), n()], d = [n(), n()], e = [n(), n()]; for (let k = 1; k <= 12; k++) { const u = k / 12, v = 1 - u; all.at(-1).push([0, 1].map(j => a[j] * v ** 3 + 3 * b[j] * v * v * u + 3 * d[j] * v * u * u + e[j] * u ** 3)); } now = e; } } return all; };
    names.forEach((name, at) => {
        const A = S * 3, one = new Float32Array(A * A), two = new Float32Array(A * A), k = A / 104, m = p => [(p[0] + 52) * k, (p[1] + 52) * k];
        for (const layer of out[name].split(';')) {
            const [, color, kind, w, rest] = layer.match(/^(\d)([sfn])([\d.]*)(M.*)$/s), hit = new Uint8Array(A * A), shapes = [];
            const paths = flat(rest).map(q => q.map(m));
            if (kind == 's') for (const q of paths) { const r = +w / 2 * k; q.forEach((p, i) => { shapes.push(Array.from({ length: 10 }, (_, j) => [p[0] + r * Math.cos(j * .6283), p[1] + r * Math.sin(j * .6283)])); if (i + 1 < q.length) { const d = [q[i + 1][0] - p[0], q[i + 1][1] - p[1]], l = Math.hypot(...d); if (l > 1e-6) { const n = [-d[1] / l * r, d[0] / l * r]; shapes.push([[p[0] + n[0], p[1] + n[1]], [q[i + 1][0] + n[0], q[i + 1][1] + n[1]], [q[i + 1][0] - n[0], q[i + 1][1] - n[1]], [p[0] - n[0], p[1] - n[1]]]); } } }); }
            const fill = (list, even) => { for (let y = 0; y < A; y++) { const x = []; for (const q of list) for (let i = 0; i < q.length; i++) { const a = q[i], b = q[(i + 1) % q.length]; if ((a[1] <= y + .5) != (b[1] <= y + .5)) x.push(a[0] + (b[0] - a[0]) * (y + .5 - a[1]) / (b[1] - a[1])); } x.sort((a, b) => a - b); for (let i = 0; i + 1 < x.length; i += 2) for (let j = Math.max(0, Math.ceil(x[i] - .5)); j < Math.min(A, x[i + 1] - .5); j++) hit[y * A + j] = 1; } };
            if (kind == 'f') fill(paths); else for (const q of kind == 's' ? shapes : paths) fill([q]);
            for (let i = 0; i < A * A; i++) if (hit[i]) one[i] = color == 1 ? 1 : 0, two[i] = color == 2 ? 1 : 0;
        }
        const ox = at % C * S, oy = Math.floor(at / C) * S;
        for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) { let a = 0, b = 0; for (let j = 0; j < 9; j++) { const i = (y * 3 + Math.floor(j / 3)) * A + x * 3 + j % 3; a += one[i] / 9; b += two[i] / 9; } const o = ((oy + y) * W + ox + x) * 3, face = ['F'], base = [236, 224, 212]; for (let c = 0; c < 3; c++) px[o + c] = base[c] * (1 - a - b) + [30, 36, 48][c] * a + [150, 146, 150][c] * b; }
    });
    const zlib = require('zlib'), crc = b => { let c = ~0; for (const v of b) { c ^= v; for (let k = 0; k < 8; k++) c = c >>> 1 ^ (c & 1 ? 0xEDB88320 : 0); } return ~c >>> 0; }, chunk = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), h = Buffer.alloc(4), e = Buffer.alloc(4); h.writeUInt32BE(d.length); e.writeUInt32BE(crc(b)); return Buffer.concat([h, b, e]); }, head = Buffer.alloc(13); head.writeUInt32BE(W, 0); head.writeUInt32BE(H, 4); head[8] = 8; head[9] = 2;
    const raw = Buffer.alloc((W * 3 + 1) * H); for (let y = 0; y < H; y++) px.copy(raw, y * (W * 3 + 1) + 1, y * W * 3, (y + 1) * W * 3); fs.writeFileSync(picture, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', head), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
