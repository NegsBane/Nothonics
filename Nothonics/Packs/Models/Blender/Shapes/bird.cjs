// bird.cjs: shared helpers of the birds beside it (crow.cjs and so on), sculpted after a sheet. Places are (x, y, z) in thousandths of the height of the sheet's side
// view, read off CreatureShape.py grid: y to the tail, z up, x to the bird's left; everything off the middle is made for both sides. How to build one again:
//   CAD=<the script that starts the modeling program> SHAPES=<a folder> node Shapes/crow.cjs [parts]; bash bl.sh CreatureShape.py look crow <folder>/crow out.png; … pack crow <folder>/crow
// Parts of every bird: skin (body, neck, head, thighs), beak, eyes, wing (folded, as on the sheet), tail, feet, claws. The spread wing is made by BirdWing.py.
const S = require('../Sculpt.cjs'), path = require('path');
const out = kind => path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), kind), both = (blend, more) => ({ pair: true, blend, ...more });
// rows: [x, y, z, wide, long, high]
const L = (rows, q) => S.limb(rows.map(r => r.slice(0, 3)), rows.map(r => r.length > 4 ? r.slice(3, 6) : r[3]), q), B = (r, q) => S.ball(r.slice(0, 3), r.length > 4 ? r.slice(3, 6) : r[3], q);
// a toe from its root to the start of its claw with pads, and the claw. to: [x, y], up: height of its middle, d: thick, claw: how long, hook: how far it bends down
const toe = ({ from, to, d, up = d * .55, claw, ct = d * .55, joints = 3, lift = .25 }) => {
    const v = [to[0] - from[0], to[1] - from[1]], n = Math.hypot(...v), u = v.map(q => q / n), at = (t, z) => [from[0] + v[0] * t, from[1] + v[1] * t, z], z0 = from[2] ?? up, rows = [[...at(0, z0), d * 1.05]];
    for (let i = 0; i < joints; i++) { const a = (i + .5) / joints, b = (i + 1) / joints; rows.push([...at(a, up + (z0 - up) * (1 - a) * .6 + d * .10), d * (.90 - .10 * a)], [...at(b * .97, up + (z0 - up) * (1 - b) * .4), d * (1.0 - .12 * b)]); }
    const e = at(1, up), p = (a, z) => [e[0] + u[0] * a, e[1] + u[1] * a, z];
    return { skin: L(rows, both(d * .25)), claw: L([[...p(-d * .35, up + d * .05), ct * 1.15], [...p(claw * .30, up + d * lift), ct], [...p(claw * .72, up + d * lift * .4), ct * .66], [...p(claw, Math.max(up - d * .45, 2)), ct * .16]], both(.1)) };
};
// a foot: toes: [[x, y] of the tip, how thick]; shank: rows from the thigh to the foot
const foot = ({ shank, root, toes, claw, d }) => { const T = toes.map(([to, k = 1, c = 1]) => toe({ from: root, to, d: d * k, claw: claw * c })); return { skin: [L(shank, both(d * .4)), B([...root, d * 1.7, d * 1.8, d * 1.3], both(d * .5)), ...T.map(t => t.skin)], claws: T.map(t => t.claw) }; };
// a feather lying as a thin blade: from its root to its tip, wide, seen from above (on xy) and then tipped: drop: degrees down to the back, roll: degrees its outer edge hangs
const feather = ({ at, long, wide, thick = 7, drop = 0, roll = 0, fan = 0, tip = .5, foot = .45 }, q) => {
    const w = wide / 2, P = [[-w * foot, 0], [w * foot, 0], [w * .85, long * .25], [w, long * .6], [w * .92, long * (1 - tip * .16)], [w * tip, long * .985], [0, long], [-w * tip, long * .985], [-w * .92, long * (1 - tip * .16)], [-w, long * .6], [-w * .85, long * .25]];
    return S.group([S.group([S.plate(P, thick, 'xy', { round: thick * .8 })], { turn: [-drop, roll, 0] })], { at, turn: [0, 0, -fan], ...q });
};
// the tail: n feathers on each side of the middle one, spread degrees to the outermost
const tail = ({ at, long, wide, n, spread, drop, arch = 14, short = .06, thick = 8, step = 3.5, side = 0 }) => { const out = []; for (let i = n; i >= 0; i--) { const k = i / Math.max(n, 1), q = { long: long * (1 - short * k * k), wide, thick, drop: drop + k * 2, roll: arch * k, fan: spread * k, blend: 2 }; out.push(feather({ ...q, at: [at[0] + side * k, at[1], at[2] - step * i - (1 - Math.cos(arch * k * .03)) * 20] }, i ? { pair: true, blend: 2 } : { blend: 2 })); } return out; };
module.exports = { S, out, both, L, B, toe, foot, feather, tail };
