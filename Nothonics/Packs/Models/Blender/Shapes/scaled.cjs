// scaled.cjs: shared helpers of croc, lizard, dragon, drake, hydra, ape, tortoise, toad and seal beside it. Millimeters, as in ../Sculpt.cjs. How to build one again:
//   CAD=<the script that starts the modeling program> SHAPES=<a folder for the pieces> node Shapes/toad.cjs; bash bl.sh BeastShape.py pack toad <that folder>/toad
const S = require('../Sculpt.cjs'), path = require('path'), { ball, limb, cut } = S;
const out = kind => path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), kind);
// loft: along the animal, rows [y, z of the upper line, z of the lower line, half width]; ends rounded off by `end` mm
const loft = (rows, q, end = 40, mid = 150) => limb(rows.map(([y, t, b]) => [0, y, (t + b) / 2]), rows.map(([, t, b, w], i) => [w * 2, i && i < rows.length - 1 ? mid : end, t - b]), q);
// foot: toes from a palm at [x, y]; toes: [degrees to the outside, how long, how thick]; o: palm (radius), h (height of the knuckles), claw (long, thick, hook), first (how many have claws)
const foot = (x, y, toes, o = {}) => { const { palm = 46, h = 42, claw = 34, thick = .58, hook = .5, turn = 0, blend = 9 } = o, skin = [], claws = [];
    for (const [a, long, d, z = 0] of toes) { const s = Math.sin((a + turn) * Math.PI / 180), c = Math.cos((a + turn) * Math.PI / 180), q = (r, zz) => [x + s * r, y - c * r, zz], e = palm + long, top = d * .5;
        skin.push(limb([q(palm * .3, h * .85), q(palm * .85, h), q(palm + long * .42, Math.max(h * .92, top)), q(palm + long * .78, d * .52), q(e, d * .42)], [d * 1.25, d * 1.14, d, d * .96, d * .74], { pair: true, blend }));
        claws.push(limb([q(e - d * .22, d * .55), q(e + claw * .35, d * .62 + claw * .10 * hook), q(e + claw * .85, d * .36), q(e + claw, 3)], [[d * thick, d * thick, d * thick], [d * thick * .82, d * thick * .82, d * thick * .82], [d * thick * .45, d * thick * .45, d * thick * .45], [4, 4, 5]], { pair: true, blend: .1 })); }
    return { skin, claws }; };
// lips: the groove along the closed mouth. line: [y, z] in mm from the corner to beyond the nose
const lips = (line, wide = 3.5, across = 600, blend = 3, at) => cut(`slab(stroke([${line[0].map(q => q.toFixed(1) + ' mm').join(', ')}], spline([${line.slice(1).map(([y, z]) => `[${y.toFixed(1)} mm, ${z.toFixed(1)} mm]`).join(', ')}]), width: ${wide} mm), ${across} mm, on: yz${at ? `, at: [${at.map(q => q === 0 ? '0' : q.toFixed(1) + ' mm').join(', ')}]` : ''})`, { blend });
module.exports = { ...S, out, loft, foot, lips, P: { pair: true } };
