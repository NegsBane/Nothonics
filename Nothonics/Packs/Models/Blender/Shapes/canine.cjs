// canine.cjs: shared helpers of the animals beside it (wolf.cjs and so on), for four-legged ones after a sheet. Places are (u, v) of the sheet's right view, in
// thousandths: at(u, v, x) -> [x, y, z] mm; the animal is 1000 mm high. How to build one again (see BEASTS.md, "From a sculpture"):
//   CAD=<the script that starts the modeling program> SHAPES=<a folder for the pieces> node Shapes/wolf.cjs; bash bl.sh BeastShape.py pack wolf <that folder>/wolf
const S = require('../Sculpt.cjs'), path = require('path'), out = kind => path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), kind);
module.exports = (mid) => {
    const at = (u, v, x = 0) => [x, mid - u, v];                                   // u, v, x in mm (thousandths of the height)
    // rows: [u, v, x, wide, along, high]
    const L = (rows, q) => S.limb(rows.map(r => at(r[0], r[1], r[2])), rows.map(r => r.length > 4 ? [r[3], r[4], r[5]] : r[3]), q);
    const B = (u, v, x, d, q) => S.ball(at(u, v, x), d, q), pair = (blend, more) => ({ pair: true, blend, ...more });
    // a paw: tip of the middle toes at u, middle at x, wide; toes, claws. The toes are long and begin where the leg ends: the outer ones, further back, hide the heel
    const paw = ({ u, x, wide, long = wide * 1.25, high = 48, toe = wide * .33, claw = 8, ct = 1 }) => {
        const T = [[-.35, .36], [-.125, 0], [.125, 0], [.35, .36]].map(([a, k]) => ({ x: x + a * wide, k: x + a * wide * .80, u: u - k * long, l: long * (k ? .56 : .66) })), w = toe * 1.0;
        const skin = [L([[u - long * .80, high * .78, x, wide * .60, long * .40, high * .92], [u - long * .62, high * .46, x, wide * .72, long * .44, high * .84], [u - long * .42, high * .34, x, wide * .66, long * .36, high * .58]], pair(22)), L([[u - long * .84, high * .34, x, wide * .56, long * .30, high * .64], [u - long * .55, high * .33, x, wide * .70, long * .40, high * .64]], pair(10)),
            ...T.map(t => L([[t.u - t.l, high * .66, t.k, w * .94, w, high * .60], [t.u - t.l * .52, high * .56, (t.k + t.x) / 2, w * 1.06, w * 1.1, high * .74], [t.u - toe * .42, high * .30, t.x, w * .92, w * .80, high * .50]], pair(7)))];
        const claws = T.map(t => L([[t.u - toe * .42, high * .33, t.x, 10 * ct, 12 * ct, 10 * ct], [t.u - toe * .02, high * .29, t.x, 8 * ct, 9 * ct, 9 * ct], [t.u + claw * .75, high * .12, t.x, 3, 4, 4]], pair(.1)));
        return { skin, claws, T };
    };
    // an ear: height h, wide, at its foot; open to the front; turn in degrees; tip: how blunt; deep: how thick the shell is
    const ear = ({ at: [u, v, x], h, wide, thick = wide * .5, turn = [0, 0, 0], tip = .14, belly = .92, blend = 10, hollow = 1, bend = 0 }) => {
        const c = [[0, 0, -h * .12], [0, 0, h * .30], [bend * .4, 0, h * .68], [bend, 0, h * .97 - wide * tip * .5]], d = [[wide * .95, thick, h * .4], [wide * belly, thick * .85, h * .5], [wide * belly * .62, thick * .52, h * .34], [wide * tip, thick * .26, wide * tip]];
        const i = [[0, -thick * .52, h * .10], [0, -thick * .44, h * .34], [bend * .4, -thick * .30, h * .66], [bend, -thick * .16, h * .88]], e = [[wide * .52, thick * .62, h * .24], [wide * belly * .70, thick * .70, h * .44], [wide * belly * .42, thick * .42, h * .30], [wide * tip * .4, thick * .12, h * .06]];
        return S.group([S.limb(c, d), S.cut(S.limb(i, e), { blend: 4 * hollow })], { at: at(u, v, x), turn, pair: true, blend });
    };
    return { S, at, L, B, pair, paw, ear, out };
};
// small hands and feet: toes from the palm at (u, v, x) to their tips; out: degrees the foot looks outward
module.exports.toes = ({ L, S }) => ({ u, v = 34, x, long, wide, d = 24, n = 4, out = 0, fan = 1, claw = 14, tip = 14 }) => {
    const c = Math.cos(out * Math.PI / 180), s = Math.sin(out * Math.PI / 180), at = (a, b) => [u + a * c - b * s, x + a * s + b * c], skin = [], claws = [];
    for (let i = 0; i < n; i++) {
        const k = i / (n - 1) - .5, r = long * (1 - .9 * k * k), b = k * wide, e = k * wide * (1 + fan), [u0, x0] = at(0, b * .7), [u1, x1] = at(r * .5, (b + e) / 2), [u2, x2] = at(r, e), [u3, x3] = at(r + claw, e * 1.06);
        skin.push(L([[u0, v, x0, d * 1.15], [u1, v * .98, x1, d], [u2, tip, x2, d * .86]], { pair: true, blend: 6 })); claws.push(L([[u2 + d * .2, tip + 3, x2, d * .42], [u3, tip * .35, x3, 3]], { pair: true, blend: .1 }));
    }
    return { skin, claws };
};
// a long leaf-shaped ear, narrow at its foot
module.exports.leaf = ({ at, S }) => ({ at: [u, v, x], to, yaw, wide, thick = wide * .42, foot = .5 }) => {
    // to: where its tip is; yaw: degrees its opening looks outward
    let d3 = [to[2] - x, u - to[0], to[1] - v]; const n = Math.hypot(...d3), h = n * 1.02, g = yaw * Math.PI / 180; d3 = d3.map(q => q / n); d3 = [d3[0] * Math.cos(g) + d3[1] * Math.sin(g), -d3[0] * Math.sin(g) + d3[1] * Math.cos(g), d3[2]]; const deg = 180 / Math.PI, turn = [-Math.asin(d3[1]) * deg, Math.atan2(d3[0], d3[2]) * deg, yaw];
    const z = [-.06, .10, .32, .60, .82, .95], w = [foot, foot * 1.05, .84, 1, .72, .30], c = z.map(q => [0, 0, q * h]), d = w.map((q, i) => [wide * q, thick * (i < 2 ? 1 : q), h * .14 * (i > 3 ? .8 : 1)]);
    const iz = [.10, .32, .60, .84], iw = [foot * .5, .62, .76, .42]; return S.group([S.limb(c, d), S.cut(S.limb(iz.map(q => [0, -thick * .46, q * h]), iw.map((q, i) => [wide * q, thick * .72 * (i ? 1 : .6), h * .13])), { blend: 5 })], { at: at(u, v, x), turn, pair: true, blend: 10 });
};
