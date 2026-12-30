// herd.cjs: shared helpers of the hoofed animals and tuskers beside it (boar, cow, bull, pig, sheep, goat, elephant, rhino, mammoth). All numbers in parts of the
// height of the sheet's side view (places u, v), x to the animal's left. How to build one again (see BEASTS.md, "From a sculpture"):
//   CAD=<the script that starts the modeling program> SHAPES=<a folder for the pieces> node Shapes/boar.cjs; bash bl.sh BeastShape.py pack boar <that folder>/boar
// Names of parts behind it build only these. The shorn sheep: SHORN=1 node Shapes/sheep.cjs, which makes <that folder>/sheepshorn.
const S = require('../Sculpt.cjs'), path = require('path'), out = kind => path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), kind);
module.exports = (H, mid) => {
    const at = (u, v, x = 0) => [x * H, -(u - mid) * H, v * H], D = d => Array.isArray(d) ? d.map(q => q * H) : d * H, O = q => { const o = { ...q }; if ('blend' in o) o.blend = Math.max(.1, o.blend * H); if (o.at) o.at = at(...o.at); return o; };
    const P = { pair: true };
    const ball = (p, d, q = {}) => S.ball(at(...p), D(d), O(q));
    const limb = (ps, ds, q = {}) => S.limb(ps.map(p => at(...p)), Array.isArray(ds) ? ds.map(D) : D(ds), O(q));
    const cut = (s, blend = .01) => S.cut(s, { blend: Math.max(.1, blend * H) }), keep = (s, blend = .01) => S.keep(s, { blend: Math.max(.1, blend * H) });
    // rows of [u, top, bottom, width, length = .2]
    const trunk = (rows, q = {}) => limb(rows.map(r => [r[0], (r[1] + r[2]) / 2]), rows.map(r => [r[3], r[4] ?? .2, r[1] - r[2]]), q);
    // a shape in its own frame (x, y, z in parts of H, y backwards), put at a place and turned
    const loc = { ball: (p, d, q = {}) => S.ball(p.map(c => c * H), D(d), O(q)), limb: (ps, ds, q = {}) => S.limb(ps.map(p => p.map(c => c * H)), ds.map(D), O(q)) };
    const group = (shapes, p, turn, q = {}) => S.group(shapes, { ...O(q), at: at(...p), turn });
    // an ear that stands up along z with its hollow to the front; turn it to its place
    const ear = (p, w, h, t, turn, { hollow = 1, tip = .2, low = .6, wide = .45, blend = .012 } = {}) => group([
        loc.limb([[0, 0, -h * .06], [0, 0, h * wide * .62], [0, 0, h * (wide + .3)], [0, 0, h - w * tip * .5]], [[w * low, t * 1.7, w * .5], [w, t * 1.25, w * .7], [w * .72, t, w * .6], [w * tip, t * .7, w * tip]], {}),
        cut(loc.limb([[0, -t * .75, h * .16], [0, -t * .75, h * wide], [0, -t * .7, h * .80]], [[w * .42, t * 1.2, w * .4], [w * .72, t * 1.5 * hollow, w * .6], [w * .30, t * .9 * hollow, w * .3]]), .006)], p, turn, { pair: true, blend });
    // a cloven hoof: its tip at u, L long, W wide, h high at the front of the coronet, standing on the floor at x; spread: how far the tips part; steep: where the
    // front of the coronet lies, in parts of L behind the tip; heel: how high the coronet still is behind. dew: { u, v, x, w, h }: small claws, half sunk in the skin at u, pointing down
    const hoof = (u, x, L, W, h, { spread = .06, heel = .5, steep = .36, gap = .05, dew = null } = {}) => [-1, 1].map(s => {
        const w = W * (.5 - gap / 2), c = x + s * W * (.25 + gap / 4), y = q => -(q - mid) * H, side = [[u - L * .95, -.02], [u + .02, -.02], [u + .004, h * .10], [u - L * steep, h], [u - L * (steep + .3), h * (1 - (1 - heel) * .42)], [u - L * 1.0, h * heel], [u - L * 1.0, h * heel * .5]];
        return S.group([limb([[u - L * .70, h * .15, c], [u - L * .42, h * .15, c + s * spread * W * .4], [u - L * .13, h * .12, c + s * (spread - .07) * W]], [[w * .98, L * .66, h * 2.7], [w * 1.0, L * .56, h * 2.7], [w * .44, L * .26, h * 1.4]], { blend: .02 }),
            keep(S.plate(side.map(([a, b]) => [y(a), b * H]), 900, 'yz'), Math.min(h * .16, .02))], { pair: true, blend: .1 });
    }).concat(dew ? [-1, 1].map(s => limb([[dew.u + dew.w * .20, dew.v + dew.h * .28, x + s * dew.x], [dew.u - dew.w * .05, dew.v - dew.h * .30, x + s * dew.x * 1.04]], [[dew.w, dew.w, dew.h * .5], [dew.w * .55, dew.w * .5, dew.h * .3]], { pair: true, blend: .0001 })) : []);
    // the skin of the two toes above such a hoof: from the fetlock, whose middle is at (fu, fv) and which is fw wide, straight down into the hoof, nowhere wider than its upper rim
    const toes = (u, x, L, W, h, fu, fv, fw, { steep = .36 } = {}) => [-1, 1].map(s => limb([[fu, fv, x + s * fw * .14], [(fu + u - L * (steep + .36)) / 2, (fv + h) / 2, x + s * W * .19], [u - L * (steep + .36), h * .80, x + s * W * .215], [u - L * (steep + .30), h * .50, x + s * W * .225]], [[fw * .66, fw * .84, fw * .5], [W * .47, (fw * .84 + L * .60) / 2, h * .7], [W * .43, L * .64, h * .6], [W * .39, L * .60, h * .46]], { pair: true, blend: .010 }))
        .concat([cut(limb([[u - L * (steep - .02), h * .75, x], [u - L * (steep + .10), h * 1.35, x]], [[W * .06, L * .24, h * .6], [W * .03, L * .16, h * .5]], P), h * .12)]);
    // a closed outline with soft corners through points, n steps between each two
    const soft = (ps, n = 4) => ps.flatMap((p, i) => { const a = ps.at(i - 1), b = ps[(i + 1) % ps.length], c = ps[(i + 2) % ps.length]; return [...Array(n).keys()].map(k => { const t = k / n; return [0, 1].map(j => .5 * (2 * p[j] + (b[j] - a[j]) * t + (2 * a[j] - 5 * p[j] + 4 * b[j] - c[j]) * t * t + (3 * p[j] - a[j] - 3 * b[j] + c[j]) * t * t * t)); }); });
    // an ear that is a thin sheet: its outline [how far out from the root, v], standing at the root (u, x) and turned back by so many degrees
    const sheet = (outline, thick, u, x, back, q = {}) => S.group([S.plate(soft(outline).map(([a, v]) => [a * H, v * H]), thick * H, 'xz'), ...(q.more ?? [])], { at: at(u, 0, x), turn: [q.lean ?? 0, q.roll ?? 0, back], pair: true, blend: (q.blend ?? .01) * H });
    // nails along the front of a round foot
    const nails = (u, x, r, n, w, h, { wide = 105, out = .3, side = 1 } = {}) => [...Array(n).keys()].map(i => { const a = ((i / (n - 1) - .5) * wide) * Math.PI / 180; return ball([u + r[0] * Math.cos(a), h * .42, x + r[1] * Math.sin(a)], [w * (1 - .15 * Math.abs(i / (n - 1) - .5) * 2), w * .9, h * 1.25], { pair: true, blend: .0001 }); });
    // lumps of wool on a trunk: rows as above; n around; size, and how far they stand out
    const lumps = (rows, n, size, out, seed = 1, from = 0, to = Math.PI, blend = .022) => { let s = seed; const r = () => { s = (s * 16807) % 2147483647; return s / 2147483647; }, o = []; for (let i = 0; i < rows.length - 1; i++) for (let j = 0; j < n; j++) { const t = r(), a = from + (to - from) * (j + .15 + .7 * r()) / n, q = rows[i].map((v, k) => v + ((rows[i + 1][k] ?? v) - v) * t), z = size * (.75 + .5 * r()), k = 1 - (z * .5 - out) / (q[3] / 2), c = 1 - (z * .5 - out) / ((q[1] - q[2]) / 2); o.push(ball([q[0], (q[1] + q[2]) / 2 + (q[1] - q[2]) / 2 * Math.cos(a) * c, q[3] / 2 * Math.sin(a) * k], z, { pair: true, blend })); } return o; };
    const floor = S.floor(0);
    return { S, out, H, mid, at, P, ball, limb, cut, keep, trunk, loc, group, ear, hoof, toes, lumps, soft, sheet, nails, floor, line: ps => ps.map(([u, v]) => [Math.round(-(u - mid) * H), Math.round(v * H)]) };
};
