// feline.cjs: shared shapes of cats and of what has a cat's body or stands on hooves beside them (lion.cjs and so on). Places are read off the sheet's side view: x and
// thickness, u along it, v up, all in parts of the height H. How to build one again (see BEASTS.md, "From a sculpture"):
//   CAD=<the script that starts the modeling program> SHAPES=<a folder for the pieces> node Shapes/lion.cjs [parts]; bash bl.sh BeastShape.py pack lion <that folder>/lion
const S = require('../Sculpt.cjs'), path = require('path'), out = kind => path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), kind);
module.exports = (H, U0) => {
    const at = (x, u, v) => [x * H, -(u - U0) * H, v * H], D = d => Array.isArray(d) ? d.map(q => q * H) : d * H, B = q => { q = { ...(q || {}) }; if (q.blend != null) q.blend = q.blend * H; return q; };
    const F = { H, U0, at, D, S, out };
    const ball = F.ball = (p, d, q) => S.ball(at(...p), D(d), B(q)), limb = F.limb = (ps, d, q) => S.limb(ps.map(p => at(...p)), (Array.isArray(d) ? d : ps.map(() => d)).map(D), B(q)), cut = F.cut = (s, q) => S.cut(s, B(q)), P = { pair: true };
    F.group = (shapes, p, turn, q) => S.group(shapes, { at: at(...p), turn, ...B(q) }); // shapes around 0, given in millimeters
    // rows of a trunk or neck: [u, top, bottom, width, reach along]
    F.rows = (rows, q) => limb(rows.map(r => [0, r[0], (r[1] + r[2]) / 2]), rows.map(r => [r[3], r[4] ?? .2, r[1] - r[2]]), q);
    // rows of a leg: [x, u of its back edge, u of its front edge, v, width, height of this row]
    F.leg = (rows, q) => limb(rows.map(r => [r[0], (r[1] + r[2]) / 2, r[3]]), rows.map(r => [r[4], r[2] - r[1], r[5] ?? .1]), { ...P, ...q });
    // a cat's paw. x, heel, tip: u of its back and of its longest toe; wide, high; back: how much the outer toes stand back (inner, outer)
    F.paw = o => {
        const { x, heel, tip, wide, high, back = [.024, .030], turn = .06, dew = 0, claw = 1, r = wide * .158 } = o, s = [], c = [], toes = [[-.375, back[0]], [-.128, 0], [.128, .002], [.375, back[1]]];
        s.push(limb([[x, heel + high * .42, high * .44], [x, tip - wide * .72, high * .52]], [[wide * .74, high * .95, high * .88], [wide * .90, wide * .7, high * 1.0]], { ...P, blend: o.soft ?? .034 }));
        for (const [k, b] of toes) {
            const X = x + k * wide, e = tip - b, t = k * turn, w = r * 2;
            s.push(limb([[x + k * wide * .72, e - wide * .62, high * .62], [X - t * .5 * wide, e - r * 2.25, high * .66], [X + t * .2 * wide, e - r * 1.05, r * 1.18]], [[w * 1.0, w * 1.1, high * .62], [w * 1.12, w * 1.1, high * .66], [w * 1.0, w * 1.0, w * 1.1]], { ...P, blend: .0065 }));
            const g = r * claw, o = r * (1 - claw) * .35 + r * .42; // smaller ones lie deeper between the toes; all are set into them
            c.push(limb([[X + t * .2 * wide, e - g * .55 - o, g * 1.30], [X + t * .3 * wide, e + g * .16 - o * .7, g * .95], [X + t * .3 * wide, e + g * .22 - o * .7, g * .36]], [[g * .52, g * .8, g * .8], [g * .42, g * .6, g * .6], [g * .10, g * .14, g * .14]], { ...P, blend: .0001 }));
        }
        if (dew) { s.push(limb([[x - wide * .36, dew[0], dew[1] + .012], [x - wide * .44, dew[0] + .012, dew[1] - .012]], [r * 1.5, r * 1.3], { ...P, blend: .008 })); c.push(limb([[x - wide * .45, dew[0] + .016, dew[1] - .010], [x - wide * .47, dew[0] + .024, dew[1] - .024]], [r * .5, r * .12], { ...P, blend: .0001 })); }
        return { skin: s, claws: c };
    };
    // a cloven hoof: its tip at u, L long, W wide, h high at the front of its upper edge, standing on the floor at x. steep: where that edge lies, in parts of L behind the tip;
    // heel: how high the edge still is behind; dew: { u, v, x, w, h }: small claws, half sunk in the skin, pointing down
    F.hoof = (u, x, L, W, h, { spread = .06, heel = .5, steep = .36, gap = .05, dew = null } = {}) => [-1, 1].map(s => {
        const w = W * (.5 - gap / 2), c = x + s * W * (.25 + gap / 4), side = [[u - L * .95, -.02], [u + .02, -.02], [u + .004, h * .10], [u - L * steep, h], [u - L * (steep + .3), h * (1 - (1 - heel) * .42)], [u - L * 1.0, h * heel], [u - L * 1.0, h * heel * .5]];
        return S.group([limb([[c, u - L * .70, h * .15], [c + s * spread * W * .4, u - L * .42, h * .15], [c + s * (spread - .07) * W, u - L * .13, h * .12]], [[w * .98, L * .66, h * 2.7], [w, L * .56, h * 2.7], [w * .44, L * .26, h * 1.4]], { blend: .02 }),
            S.keep(S.plate(side.map(([a, b]) => [-(a - U0) * H, b * H]), 900, 'yz'), { blend: Math.min(h * .16, .02) * H })], { pair: true, blend: .1 });
    }).concat(dew ? [-1, 1].map(s => limb([[x + s * dew.x, dew.u + dew.w * .20, dew.v + dew.h * .28], [x + s * dew.x * 1.04, dew.u - dew.w * .05, dew.v - dew.h * .30]], [[dew.w, dew.w, dew.h * .5], [dew.w * .55, dew.w * .5, dew.h * .3]], { ...P, blend: .0001 })) : []);
    // the skin of the two toes above it: from the fetlock, whose middle is at (fu, fv) and which is fw wide, straight down into the hoof, nowhere wider than its upper edge
    F.toes = (u, x, L, W, h, fu, fv, fw, { steep = .36 } = {}) => [-1, 1].map(s => limb([[x + s * fw * .14, fu, fv], [x + s * W * .19, (fu + u - L * (steep + .36)) / 2, (fv + h) / 2], [x + s * W * .215, u - L * (steep + .36), h * .80], [x + s * W * .225, u - L * (steep + .30), h * .50]], [[fw * .66, fw * .84, fw * .5], [W * .47, (fw * .84 + L * .60) / 2, h * .7], [W * .43, L * .64, h * .6], [W * .39, L * .60, h * .46]], { ...P, blend: .010 }))
        .concat([cut(limb([[x, u - L * (steep - .02), h * .75], [x, u - L * (steep + .10), h * 1.35]], [[W * .06, L * .24, h * .6], [W * .03, L * .16, h * .5]], P), { blend: h * .12 })]);
    // round pads under it, a little below the sole so that the floor shows them
    // ---- hair that lies on a mass: locks whose points are laid onto the mass itself
    F.mass = list => { // list: [[points], [diameters]] as for limb, in parts of H; the distance to them
        const E = []; for (const [ps, ds] of list) for (let i = 0; i < ps.length - 1 || i === 0; i++) { const a = ps[i], b = ps[i + 1] || a, da = [].concat(ds[i], ds[i], ds[i]).slice(0, 3), db = [].concat(ds[i + 1] || ds[i], ds[i + 1] || ds[i], ds[i + 1] || ds[i]).slice(0, 3); for (let t = 0; t <= 1; t += .1) E.push([a.map((q, k) => q + (b[k] - q) * t), (Array.isArray(ds[i]) ? ds[i] : da).map((q, k) => (q + ((Array.isArray(ds[i + 1] || ds[i]) ? (ds[i + 1] || ds[i]) : db)[k] - q) * t) / 2)]); }
        const f = p => { let m = 9; for (const [c, r] of E) for (const s of c[0] ? [1, -1] : [1]) { const d = [p[0] - c[0] * s, p[1] - c[1], p[2] - c[2]], k0 = Math.hypot(d[0] / r[0], d[1] / r[1], d[2] / r[2]), k1 = Math.hypot(d[0] / r[0] ** 2, d[1] / r[1] ** 2, d[2] / r[2] ** 2); m = Math.min(m, k0 < 1e-6 ? -Math.min(...r) : k0 * (k0 - 1) / k1); } return m; };
        const grad = p => { const e = .002, g = [0, 1, 2].map(i => { const a = [...p], b = [...p]; a[i] += e; b[i] -= e; return f(a) - f(b); }), n = Math.hypot(...g) || 1; return g.map(q => q / n); };
        return { f, grad, on: (p, out = 0) => { p = [...p]; for (let i = 0; i < 12; i++) { const d = f(p) - out, g = grad(p); p = p.map((q, k) => q - g[k] * d * .9); } return p; } };
    };
    // a lock on a mass from p along way (a function of the place, or a direction), long, wide; out: how far its tip stands off
    F.lock = (m, p, way, long, wide, q = {}) => {
        const { out = .012, thick = .6, steps = 4, blend = .006, pair = true } = q, pts = [m.on(p, -wide * .25)]; let w = typeof way === 'function' ? way : () => way;
        for (let i = 1; i <= steps; i++) { const a = pts[i - 1], g = m.grad(a); let d = w(a); const k = d[0] * g[0] + d[1] * g[1] + d[2] * g[2]; d = d.map((x, j) => x - g[j] * Math.max(k, -9)); const n = Math.hypot(...d) || 1; pts.push(m.on(a.map((x, j) => x + d[j] / n * long / steps), -wide * .25 + (out + wide * .1) * (i / steps) ** 2)); }
        const taper = [.55, 1, .92, .62, .10]; return limb(pts, pts.map((_, i) => wide * taper[Math.round(i / steps * 4)]), { ...(pair ? P : {}), blend });
    };
    return F;
};
