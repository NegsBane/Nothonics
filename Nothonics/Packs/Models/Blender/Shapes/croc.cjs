// The crocodile after croc.webp. H = 700 mm: a place (u, v) of the side view is y = (2.75 - u) * H, z = v * H
const S = require('./scaled.cjs'), { ball, limb, cut, plate, floor, group } = S;
const OUT = require('./scaled.cjs').out('croc');
const H = 700, at = (x, u, v) => [x, (2.75 - u) * H, v * H], P = { pair: true };
// ---- the trunk and the tail: u, upper line, lower line, half width
const rows = [[3.98, .84, .56, 120], [3.84, .875, .47, 176], [3.68, .885, .395, 204], [3.5, .885, .35, 210], [3.28, .895, .30, 225], [3.02, .93, .25, 268], [2.78, .955, .215, 300], [2.55, .955, .215, 308], [2.32, .93, .245, 268], [2.1, .87, .275, 214], [1.86, .785, .26, 176], [1.62, .68, .20, 164], [1.39, .57, .135, 146], [1.16, .465, .085, 122], [.93, .375, .05, 92], [.7, .30, .035, 64], [.46, .22, .03, 42], [.23, .135, .03, 26], [.03, .075, .035, 12]];
const trunk = limb(rows.map(([u, t, b]) => at(0, u, (t + b) / 2)), rows.map(([u, t, b, w]) => [w * 2, u < .1 ? 34 : 150, (t - b) * H]));
// ---- legs
const arm = limb([at(120, 3.32, .60), at(255, 3.27, .50), at(345, 3.215, .33), at(362, 3.33, .20), at(374, 3.425, .11)], [[170, 190, 230], [165, 165, 170], [128, 138, 140], [104, 112, 112], [88, 96, 82]], { pair: true, blend: 45 });
const leg = limb([at(110, 2.14, .60), at(240, 2.21, .56), at(345, 2.33, .43), at(372, 2.21, .25), at(382, 2.13, .13)], [[190, 260, 290], [205, 262, 285], [165, 185, 200], [128, 180, 150], [100, 118, 100]], { pair: true, blend: 45 });
// ---- feet: toes from a palm, each up over its knuckle and down to the claw. a: degrees to the outside
const foot = (x, u, v0, toes, palm) => { const out = [], claws = [], [, y] = at(0, u, 0);
    for (const [a, long, d, back = 0] of toes) { const s = Math.sin(a * Math.PI / 180), c = Math.cos(a * Math.PI / 180), q = (r, z) => [x + s * (r - back), y - c * (r - back), z];
        out.push(limb([q(palm * .35, 36), q(palm * .9, 42), q(palm + long * .45, 36), q(palm + long, 17)], [d * 1.25, d * 1.12, d, d * .72], { pair: true, blend: 9 }));
        claws.push(limb([q(palm + long * .93, 20), q(palm + long + 14, 17), q(palm + long + 34, 4)], [[d * .6, d * .6, d * .52], [d * .46, d * .46, d * .42], [5, 5, 5]], { pair: true, blend: .1 })); }
    return { out, claws }; };
const F = foot(378, 3.44, 0, [[-38, 62, 30], [-10, 84, 33], [17, 92, 34], [44, 84, 32], [74, 62, 28]], 46), B = foot(388, 2.20, 0, [[-14, 96, 36], [9, 124, 40], [31, 122, 38], [56, 92, 33]], 78);
const palms = [limb([at(376, 3.41, .085), [380, (2.75 - 3.47) * H, 34]], [[96, 100, 76], [112, 96, 56]], { pair: true, blend: 22 }), limb([[382, (2.75 - 2.10) * H, 36], [398, (2.75 - 2.30) * H, 36]], [[96, 118, 72], [124, 110, 58]], { pair: true, blend: 22 }),
    plate([[358, -(2.36 - 2.75) * H * 1], [420, (2.75 - 2.41) * H], [470, (2.75 - 2.37) * H], [505, (2.75 - 2.28) * H], [470, (2.75 - 2.20) * H], [380, (2.75 - 2.22) * H]].map(p => p), 14, 'xy', { at: [0, 0, 18], pair: true, blend: 12 })]; // the web of the hind foot
// ---- the head
const line = [[3.80, .705], [3.86, .742], [3.93, .752], [4.0, .712], [4.06, .672], [4.12, .656], [4.20, .656], [4.25, .672], [4.31, .640], [4.36, .624], [4.42, .636], [4.47, .660], [4.53, .640], [4.60, .634], [4.70, .636]];
const upper = [[3.66, .87, .70, 120], [3.82, .898, .665, 168], [4.0, .895, .66, 160], [4.12, .850, .65, 134], [4.25, .800, .650, 118], [4.36, .762, .625, 102], [4.47, .752, .648, 82], [4.55, .762, .634, 81], [4.60, .748, .638, 64], [4.63, .715, .650, 36]];
const lower = [[3.78, .74, .52, 186], [3.92, .75, .495, 180], [4.05, .69, .505, 152], [4.2, .668, .52, 116], [4.36, .632, .540, 90], [4.48, .655, .548, 74], [4.56, .640, .562, 62], [4.60, .636, .578, 46], [4.622, .632, .592, 24]];
const loft = (r, q) => limb(r.map(([u, t, b]) => at(0, u, (t + b) / 2)), r.map(([u, t, b, w]) => [w * 2, u > 4.54 ? 34 : 70, (t - b) * H]), q);
const head = [
    loft(lower, { blend: 30 }), loft(upper, { blend: 8 }),
    ball(at(0, 3.90, .868), [190, 230, 72], { blend: 22 }), // the flat roof of the skull
    ball(at(132, 3.87, .630), [150, 220, 170], { pair: true, blend: 26 }), // the muscle of the jaw
    cut(limb([at(208, 3.745, .72), at(214, 3.765, .64), at(205, 3.82, .55), at(180, 3.90, .497)], [[26, 11, 14], [26, 11, 14], [26, 13, 12], [20, 14, 10]], P), { blend: 9 }), // the fold behind it
    limb([at(30, 4.12, .845), at(24, 4.3, .785), at(20, 4.46, .757)], [[40, 40, 26], [30, 40, 18], [22, 30, 14]], { pair: true, blend: 16 }), // ridges along the snout
    ball(at(66, 4.28, .705), [96, 100, 76], { pair: true, blend: 26 }), // where the great teeth sit
    ball(at(0, 4.525, .757), [84, 74, 38], { blend: 26 }), // the bump of the nostrils
    ball(at(74, 4.045, .862), [74, 116, 78], { pair: true, blend: 24 }), // the eyes stand up
    limb([at(64, 3.94, .896), at(88, 4.04, .897), at(84, 4.105, .874)], [[24, 40, 18], [30, 40, 22], [18, 22, 14]], { pair: true, blend: 14 }), // brows
    cut(limb([at(112, 3.82, .826), at(112, 3.92, .822), at(104, 4.0, .838)], [[22, 26, 9], [22, 30, 11], [18, 20, 8]], P), { blend: 5 }), // the flap of the ear
    cut(ball(at(112, 4.07, .852), [36, 34, 25], P), { blend: 5 }),
    limb([at(99, 4.032, .851), at(107, 4.065, .872), at(98, 4.108, .857)], [[9, 9, 8], [11, 12, 9], [9, 9, 8]], { pair: true, blend: 3 }), limb([at(99, 4.032, .850), at(108, 4.07, .832), at(98, 4.108, .849)], [[9, 9, 8], [11, 12, 9], [9, 9, 8]], { pair: true, blend: 3 }), // lids
    cut(limb([at(20, 4.525, .781), at(15, 4.57, .770)], [[15, 24, 20], [10, 14, 14]], P), { blend: 5 }), // nostrils
];
const lips = cut(`slab(stroke([${line[0].map((q, i) => ((i ? q : 2.75 - q) * H).toFixed(1) + ' mm').join(', ')}], spline([${line.slice(1).map(([u, v]) => `[${((2.75 - u) * H).toFixed(1)} mm, ${(v * H).toFixed(1)} mm]`).join(', ')}]), width: 3.5 mm), 600 mm, on: yz)`, { blend: 3 });
const neck = [ball(at(0, 3.62, .60), [400, 260, 330], { blend: 60 }), limb([at(80, 3.66, .845), at(90, 3.45, .85)], [[90, 90, 40], [80, 80, 30]], { pair: true, blend: 30 })];
const skin = [trunk, ...neck, leg, arm, ...palms, ...F.out, ...B.out, ...head, lips, floor()];
S.build(OUT, { skin: { shapes: skin, detail: 6, triangles: 42000 }, claws: { shapes: [...F.claws, ...B.claws.slice(0, 3)], detail: 2, triangles: 900 } },
    { mouths: [{ line: line.map(([u, v]) => [(2.75 - u) * H, v * H]), wide: 640, thick: 3.6 }], only: process.argv[2] && process.argv[2].split(',') });
