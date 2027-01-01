// Lines and areas for designs (make.cjs): paths as SVG has them, put together from curves, brush strokes and simple shapes.
// A path is a list of pieces: {from: [x, y], to: [[c1, c2, p] or [p], …], closed}. All in a square from -50 to 50, y down.
const add = (a, b) => [a[0] + b[0], a[1] + b[1]], sub = (a, b) => [a[0] - b[0], a[1] - b[1]], mul = (a, k) => [a[0] * k, a[1] * k], len = a => Math.hypot(a[0], a[1]);
const polar = (r, a, c = [0, 0]) => [c[0] + r * Math.cos(a), c[1] + r * Math.sin(a)];
const RAD = Math.PI / 180;

const line = (...p) => [{ from: p[0], to: p.slice(1).map(q => [q]), closed: false }];
const poly = (...p) => [{ from: p[0], to: p.slice(1).map(q => [q]), closed: true }];
// A smooth curve through points
function curve(p, closed = false, k = 1) {
    const n = p.length, at = i => closed ? p[(i + n) % n] : p[Math.max(0, Math.min(n - 1, i))], to = [];
    for (let i = 0; i < (closed ? n : n - 1); i++) to.push([add(at(i), mul(sub(at(i + 1), at(i - 1)), k / 6)), sub(at(i + 1), mul(sub(at(i + 2), at(i)), k / 6)), at(i + 1)]);
    return [{ from: p[0], to, closed }];
}
const oval = (x, y, rx, ry = rx) => { const c = .5523; return [{ from: [x + rx, y], to: [[[x + rx, y + ry * c], [x + rx * c, y + ry], [x, y + ry]], [[x - rx * c, y + ry], [x - rx, y + ry * c], [x - rx, y]], [[x - rx, y - ry * c], [x - rx * c, y - ry], [x, y - ry]], [[x + rx * c, y - ry], [x + rx, y - ry * c], [x + rx, y]]], closed: true, dot: rx == ry && rx < 3.4 ? [x, y, rx] : 0 }]; };
const arc = (x, y, r, a, b, ry = r) => { const n = Math.max(2, Math.ceil(Math.abs(b - a) / 30)), t = i => (a + (b - a) * i / n) * RAD, h = 4 / 3 * Math.tan((b - a) * RAD / n / 4), p = i => [x + r * Math.cos(t(i)), y + ry * Math.sin(t(i))], d = i => [-r * Math.sin(t(i)) * h, ry * Math.cos(t(i)) * h], to = []; for (let i = 0; i < n; i++) to.push([add(p(i), d(i)), sub(p(i + 1), d(i + 1)), p(i + 1)]); return [{ from: p(0), to, closed: false }]; };
const star = (n, r, inner, turn = -90, x = 0, y = 0) => poly(...Array.from({ length: n * 2 }, (_, i) => polar(i % 2 ? inner : r, (turn + i * 180 / n) * RAD, [x, y])));
const shape = (n, r, turn = -90, x = 0, y = 0) => poly(...Array.from({ length: n }, (_, i) => polar(r, (turn + i * 360 / n) * RAD, [x, y])));
const join = (...all) => all.flat();
// Moved: turned (degrees), scaled, mirrored in x, then shifted
function put(path, { r = 0, s = 1, x = 0, y = 0, flip = false, sy = s } = {}) {
    const c = Math.cos(r * RAD), d = Math.sin(r * RAD), m = p => { const a = (flip ? -p[0] : p[0]) * s, b = p[1] * sy; return [a * c - b * d + x, a * d + b * c + y]; };
    return path.map(q => ({ from: m(q.from), to: q.to.map(t => t.map(m)), closed: q.closed, dot: q.dot && s == sy ? [...m(q.dot), q.dot[2] * s] : 0 }));
}
const both = path => join(path, put(path, { flip: true }));
const round = (path, n, turn = 0, x = 0, y = 0) => join(...Array.from({ length: n }, (_, i) => put(path, { r: turn + i * 360 / n, x, y })));

// Points along a smooth curve, evenly
function points(p, n, closed = false) {
    const c = curve(p, closed)[0], all = [c.from]; let a = c.from;
    for (const [b, d, e] of c.to) { for (let i = 1; i <= 24; i++) { const t = i / 24, u = 1 - t; all.push([0, 1].map(k => a[k] * u ** 3 + 3 * b[k] * u * u * t + 3 * d[k] * u * t * t + e[k] * t ** 3)); } a = e; }
    const way = [0]; for (let i = 1; i < all.length; i++) way.push(way[i - 1] + len(sub(all[i], all[i - 1])));
    return Array.from({ length: n }, (_, i) => { const w = way.at(-1) * i / (n - 1); let k = 1; while (k < all.length - 1 && way[k] < w) k++; const t = (w - way[k - 1]) / Math.max(way[k] - way[k - 1], 1e-9); return add(all[k - 1], mul(sub(all[k], all[k - 1]), t)); });
}
// A stroke of a brush along points: widths from its beginning to its end. A width of 0 at an end is a point
function brush(p, widths, n = 0) {
    n = n || Math.min(18, p.length < 4 ? p.length * 2 : p.length * 3); const q = points(p, n), w = t => { const a = t * (widths.length - 1), i = Math.min(widths.length - 2, Math.floor(a)); const f = a - i, g = f * f * (3 - 2 * f); return widths[i] + (widths[i + 1] - widths[i]) * g; };
    const side = s => q.map((a, i) => { const d = sub(q[Math.min(i + 1, n - 1)], q[Math.max(i - 1, 0)]), l = len(d) || 1; return add(a, mul([-d[1] / l, d[0] / l], s * w(i / (n - 1)) / 2)); });
    const l = side(1), r = side(-1).reverse(), a = curve(l)[0], b = curve(r)[0];
    return [{ from: a.from, to: [...a.to, [b.from], ...b.to], closed: true }];
}
// A leaf from its foot to its tip
const leaf = (x, y, long, turn, wide = .36, bend = 0) => put(join([{ from: [0, 0], to: [[[long * .2, -long * wide * .9], [long * .7, -long * wide * .7 + bend], [long, bend]], [[long * .7, long * wide * .55 + bend], [long * .25, long * wide * .8], [0, 0]]], closed: true }]), { r: turn, x, y });
const spiral = (x, y, r, turns, from = 0, way = 1, inner = .06, n = 0) => Array.from({ length: n || Math.ceil(turns * 9) + 1 }, (_, i, a) => { const t = i / ((n || Math.ceil(turns * 9) + 1) - 1); return polar(r * (inner + (1 - inner) * t), (from + way * 360 * turns * t) * RAD, [x, y]); });

// A design: layers in the order in which they are drawn. 1 and 2 are its colors, 0 takes away
class Design {
    constructor() { this.layers = []; }
    put(color, how, path) { if (path.length) this.layers.push(color + how + text(path)); return this; }
    area(path, c = 1) { return this.put(c, 'f', path); }          // holes where it lies over itself
    all(path, c = 1) { // no holes. Small dots are lines of no length, which is shorter
        const dots = {}; for (const q of path) if (q.dot) (dots[num(q.dot[2] * 2)] ||= []).push({ from: q.dot, to: [] });
        for (const w in dots) this.put(c, 's' + w, dots[w].map(q => ({ ...q, from: q.from.slice(0, 2) }))); return this.put(c, 'n', path.filter(q => !q.dot));
    }
    line(path, w = 2, c = 1) { return this.put(c, 's' + num(w), path); }
    clear(path, w) { return w ? this.put(0, 's' + num(w), path) : this.put(0, 'n', path); }
    // An outline that hides what is behind it, with a shade in it
    solid(path, w = 1.6, shade = 0) { this.clear(path); if (shade) this.all(path, 2); return this.line(path.map(q => ({ ...q, closed: true })), w); }
    toString() { return this.layers.join(';'); }
}
const num = v => String(Math.round(v * 10) / 10).replace('-0.', '-.').replace(/^0\./, '.').replace(/^-?0$/, '0');
const text = path => path.map(q => { let last = '', s = 'M' + q.from.map(num).join(' '); for (const t of q.to) { const c = t.length == 1 ? 'L' : 'C'; s += (c == last ? ' ' : c) + t.flat().map(num).join(' '); last = c; } return s + (q.closed ? 'Z' : ''); }).join('');
module.exports = { add, sub, mul, len, polar, RAD, line, poly, curve, oval, arc, star, shape, join, put, both, round, points, brush, leaf, spiral, Design };
