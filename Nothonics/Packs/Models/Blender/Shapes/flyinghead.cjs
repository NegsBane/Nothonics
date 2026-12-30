// flyinghead: a man's head without a body, sculpted after its sheet. Places are read off the grid of CreatureShape.py: the head is 1000 mm high and looks along -y.
//   CAD=<the script that starts the modeling program> SHAPES=<a folder for the pieces> node Shapes/flyinghead.cjs; bash bl.sh CreatureShape.py pack flyinghead <that folder>/flyinghead
const S = require('../Sculpt.cjs'), path = require('path'), out = path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), 'flyinghead');
const { limb, ball, cut, group, plate } = S, P = (blend, q) => ({ pair: true, blend, ...q }), raise = (shape, by, blend) => `raise(${shape}, by: ${by} mm, blend: ${blend} mm)`;
// the plane of the cut through the neck: from (y -59, z 16) in front up to (y 316, z 180) behind
const TILT = 23.6, below = (z = 0, blend = 3) => cut(`slab(rect(900 mm, 900 mm), 400 mm, on: xy, at: [0, 0, 0], turn: [${TILT} deg, 0, 0])`.replace('at: [0, 0, 0]', `at: [0, ${128 + 200 * Math.sin(TILT * Math.PI / 180)} mm, ${98 + z - 200 * Math.cos(TILT * Math.PI / 180)} mm]`), { blend });
const MID = [0, 152, 108];
const skin = [
    // skull and face
    ball([0, 45, 700], [492, 620, 536]), ball([0, -112, 700], [404, 400, 420], { blend: 60 }), limb([[0, -90, 600], [0, -95, 480], [0, -120, 370], [0, -140, 270]], [[448, 420, 220], [410, 390, 200], [340, 350, 180], [250, 300, 150]], { blend: 60 }),
    // jaw and chin
    ball([0, 100, 480], [446, 420, 330], { blend: 50 }), limb([[186, 0, 410], [170, -10, 320], [110, -120, 236], [44, -215, 205]], [[80, 130, 120], [76, 110, 90], [84, 110, 84], [100, 120, 100]], P(50)), ball([0, -240, 205], [140, 128, 112], { blend: 40 }), ball([26, -267, 196], [56, 70, 60], P(24)),
    // neck, with the tendons that run from behind the ear to its front
    limb([[0, 95, 380], [0, 95, 240], [0, 172, 130], [0, 200, 20]], [[390, 380, 200], [396, 372, 160], [430, 290, 120], [476, 300, 120]], { blend: 40 }), limb([[0, 60, 240], [0, 52, 120], [0, 60, 10]], [[320, 300, 120], [290, 240, 100], [310, 240, 100]], { blend: 110 }), ball([0, -120, 178], [150, 130, 70], { blend: 40 }), limb([[165, 110, 340], [120, 20, 200], [66, -52, 60]], [70, 66, 60], P(40)), limb([[140, 210, 320], [165, 205, 200], [180, 200, 100]], [100, 90, 80], P(60)), ball([0, -84, 118], [70, 60, 80], { blend: 36 }),
    // cheekbones, the hollows under them, temples
    limb([[128, -222, 492], [186, -165, 492], [212, -70, 528]], [[80, 70, 66], [66, 100, 60], [40, 110, 50]], P(44)), cut(ball([214, -205, 378], [96, 130, 120], { pair: true }), { blend: 60 }), cut(ball([262, -150, 660], [70, 170, 150], { pair: true }), { blend: 50 }),
    // the folds beside the nose, the mound of the mouth
    limb([[62, -268, 408], [98, -250, 350], [112, -214, 290]], [[54, 60, 56], [50, 60, 60], [40, 56, 50]], P(30)), ball([0, -240, 322], [220, 150, 130], { blend: 40 }), limb([[0, -304, 392], [0, -308, 374], [0, -306, 356]], [[84, 56, 40], [92, 58, 40], [100, 56, 36]], { blend: 26 }),
    // brow
    limb([[22, -302, 604], [92, -300, 622], [168, -252, 626], [214, -180, 596]], [[54, 56, 48], [66, 62, 50], [62, 64, 46], [40, 60, 40]], P(24)), ball([0, -296, 640], [90, 60, 80], { blend: 40 }),
    // sockets
    cut(ball([112, -306, 566], [132, 122, 70], { pair: true }), { blend: 22 }), cut(ball([52, -300, 560], [50, 60, 50], { pair: true }), { blend: 26 }),
    // nose
    limb([[0, -286, 588], [0, -314, 545], [0, -342, 490], [0, -356, 442]], [[42, 56, 50], [48, 58, 50], [50, 62, 52], [66, 70, 64]], { blend: 22 }), limb([[0, -290, 560], [0, -300, 470]], [[80, 60, 60], [100, 70, 80]], { blend: 30 }), limb([[40, -334, 426], [48, -306, 430], [44, -280, 424]], [[32, 44, 44], [36, 44, 50], [26, 40, 40]], P(18)), ball([0, -362, 424], [44, 48, 44], { blend: 14 }), limb([[0, -346, 416], [0, -322, 408]], [[30, 34, 26], [28, 34, 26]], { blend: 20 }),
    cut(limb([[26, -334, 398], [27, -322, 412]], [[24, 40, 16], [18, 28, 18]], { pair: true }), { blend: 6 }),
    // the mouth: open, and its lips
    cut(limb([[-106, -228, 313], [-55, -290, 314], [0, -322, 315], [55, -290, 314], [106, -228, 313]], [[10, 60, 5], [40, 120, 22], [50, 140, 27], [40, 120, 22], [10, 60, 5]]), { blend: 5 }),
    limb([[102, -230, 315], [66, -274, 335], [24, -314, 346], [0, -314, 342]], [[5, 12, 6], [22, 32, 20], [22, 34, 24], [20, 32, 22]], P(8)), limb([[100, -230, 310], [62, -268, 290], [26, -297, 284], [0, -302, 285]], [[5, 12, 6], [26, 32, 22], [30, 36, 26], [30, 36, 26]], P(8)), cut(limb([[-50, -318, 250], [0, -332, 247], [50, -318, 250]], [26, 30, 26]), { blend: 26 }),
    // lids
    limb([[70, -244, 562], [94, -266, 588], [128, -266, 590], [160, -236, 568]], [12, 17, 17, 12], P(7)), limb([[70, -244, 560], [98, -264, 550], [130, -262, 550], [160, -236, 566]], [12, 15, 15, 12], P(7)), limb([[78, -262, 530], [120, -262, 522], [164, -232, 538]], [12, 16, 12], P(24)),
    // the frown and the folds beside nose and mouth; finer wrinkles are in the picture
    cut(limb([[15, -338, 664], [17, -346, 616]], [[8, 22, 20], [8, 26, 20]], { pair: true }), { blend: 16 }), cut(limb([[78, -302, 420], [102, -272, 380], [112, -262, 350]], [[9, 22, 20], [7, 16, 20], [2, 4, 8]], { pair: true }), { blend: 22 }),
    // horns: small, from under the hairline
    limb([[150, -214, 738], [162, -222, 768], [175, -216, 798], [181, -208, 820]], [[58, 50, 48], [42, 40, 36], [21, 21, 22], [7, 7, 8]], P(11)),
    // ears: drawn flat as the side view has them, turned out until the front view fits; hollow outside, with a rim
    group([
        plate([[-4, -30], [-4, -76], [4, -96], [20, -105], [38, -103], [58, -92], [94, -62], [136, -14], [170, 48], [188, 104], [199, 150], [194, 153], [150, 145], [84, 131], [36, 112], [8, 86], [-4, 40]], 26, 'yz', { round: '22 mm' }),
        cut(limb([[20, 40, -30], [22, 44, 40], [22, 86, 92], [18, 140, 122]], [[34, 56, 70], [42, 74, 84], [38, 74, 60], [26, 44, 24]]), { blend: 8 }), limb([[2, 40, 60], [4, 72, 40], [2, 96, 0], [0, 60, -56]], [[14, 16, 18], [15, 16, 18], [14, 16, 18], [10, 14, 14]], { blend: 8 }), cut(ball([14, 34, -16], [30, 36, 50]), { blend: 6 }), ball([8, 2, -16], [24, 26, 34], { blend: 8 }),
    ], { at: [246, 38, 486], turn: [0, 12, -20], pair: true, blend: 10 }),
    below(0, 8), cut(ball(MID, [348, 306, 90], { turn: [TILT, 0, 0] }), { blend: 5 }),
];
// hair: a cap a finger thick within the hairline of the side view, and low long ridges on it that show the way of the hair; the picture has the strands
const cap = [ball([0, 48, 706], [540, 640, 556]), ball([0, -80, 756], [476, 436, 412], { blend: 60 }), ball([0, -126, 806], [452, 330, 324], { blend: 40 }), limb([[0, 170, 560], [0, 168, 420], [0, 162, 350]], [[490, 350, 240], [420, 290, 200], [366, 230, 90]], { blend: 50 }), limb([[232, 40, 640], [236, 0, 575]], [[70, 170, 160], [44, 110, 110]], P(30)),
    cut(plate([[-520, 60], [-520, 838], [-270, 842], [-190, 842], [-128, 806], [-104, 690], [-66, 606], [-36, 528], [18, 506], [34, 590], [96, 640], [176, 596], [170, 420], [214, 336], [300, 306], [560, 300], [560, 60]], 900, 'yz'), { blend: 6 })];
let seed = 7; const rnd = (a, b) => (seed = (seed * 16807) % 2147483647, a + (b - a) * seed / 2147483647);
const C = [0, 45, 712], R = [268, 335, 284], norm = v => { const l = Math.hypot(...v); return v.map(q => q / l); };
// a place on the cap: way from its middle, how far out
const HULL = [[0, 48, 706, 270, 320, 278], [0, -80, 756, 238, 218, 206], [0, -126, 806, 226, 165, 162], [0, 170, 560, 245, 175, 120], [0, 168, 420, 210, 145, 100], [0, 162, 350, 183, 115, 45]]; // the balls of the cap
const far = n => Math.max(...HULL.map(([x, y, z, a, b, c]) => { const o = [(C[0] - x) / a, (C[1] - y) / b, (C[2] - z) / c], d = [n[0] / a, n[1] / b, n[2] / c], A = d[0] ** 2 + d[1] ** 2 + d[2] ** 2, B = o[0] * d[0] + o[1] * d[1] + o[2] * d[2], E = o[0] ** 2 + o[1] ** 2 + o[2] ** 2 - 1, D = B * B - A * E; return D < 0 ? 0 : (-B + Math.sqrt(D)) / A; }));
const on = (d, lift = 0) => { const n = norm(d), r = far(n); return n.map((q, i) => C[i] + q * (r + lift)); };
// a low ridge on the cap from the way a to the way b (ways from the middle). tip: how far its end stands off; end: how thick that is
const ridge = (a, b, { w = 50, h = 17, tip = -3, end = 6, up = 0, bow = 0, blend = 12 } = {}) => { const n = 6, pts = [], d = []; for (let i = 0; i <= n; i++) { const t = i / n, m = a.map((q, k) => q * (1 - t) + b[k] * t); m[0] += bow * Math.sin(t * 3.14); const s = Math.min(1, .55 + t * 1.6) * (1 - t ** 2.2) ** .8, v = Math.max(end, w * s), g = Math.max(end, h * Math.min(1, s * 1.2)); pts.push(on(m, up + (tip - up) * t ** 2.2 - 1)); d.push([(v + g) / 2, (v + g) / 2, g]); } return limb(pts, d, { blend }); };
const locks = [], CROWN = [.72, .62];
// around the whorl at the crown: long ridges, each ring over the one before; they wind a little
const way = (r, a) => { const x = Math.sin(a), y = Math.cos(a); return [x * Math.sin(r), CROWN[0] * Math.cos(r) + y * Math.sin(r) * CROWN[1], CROWN[1] * Math.cos(r) - y * Math.sin(r) * CROWN[0]]; };
for (let ring = 0; ring < 7; ring++) { const u = .10 + ring * .30, n = Math.round(9 + 14 * Math.sin(Math.min(1.57, u + .25))); for (let i = 0; i < n; i++) {
    const a = (i + .5 * (ring % 2)) / n * 2 * Math.PI + rnd(-.07, .07), p = way(u, a), l = rnd(.62, .84), q = way(u + l, a + .16 + rnd(-.05, .05));
    if (p[2] < -1.05 || (p[1] < .02 && p[2] < .12) || (q[1] < -.42 && q[2] < .34) || (q[1] < -.05 && q[2] < -.28) || q[2] < -1.4) continue; locks.push(ridge(p, q, { w: rnd(54, 82), h: rnd(20, 27), tip: rnd(-4, 9), bow: rnd(-.10, .10) }));
} }
// over the brow: up and forward from the crown, then swept to the sides; broad ends that lie on each other at the hairline, a few of them points
for (const [x, x1, z, w, end, tip] of [[-.62, -.86, .34, 66, 16, 6], [-.50, -.76, .38, 70, 20, 9], [-.40, -.64, .33, 72, 9, 12], [-.30, -.54, .40, 74, 22, 14], [-.22, -.42, .35, 74, 20, 14], [-.13, -.31, .39, 72, 8, 15], [-.05, -.19, .34, 70, 20, 12], [.01, -.07, .30, 64, 9, 8], [.08, .06, .33, 66, 18, 10], [.15, .20, .37, 72, 20, 14], [.23, .34, .33, 74, 9, 14], [.32, .47, .39, 74, 22, 14], [.41, .59, .34, 72, 20, 12], [.51, .72, .38, 70, 9, 9], [.62, .85, .34, 66, 16, 6]]) locks.push(ridge([x, -.34, .96], [x1, -.95 + .22 * x1 * x1, z], { w, h: 32, tip, up: 6, end, bow: .05 * Math.sign(x), blend: 12 }));
// what stands out of the outline on the sheet: fine, tapered. [root], [tip], how far the tip stands off
const FLICKS = [[[-.2, -.5, .8], [-.36, -.90, .74], 40], [[-.05, -.55, .85], [-.12, -.92, .82], 30], [[.25, -.5, .8], [.36, -.90, .66], 30], [[-.36, -.5, .7], [-.56, -.82, .52], 24], [[.02, -.2, .98], [.14, -.55, 1.0], 28], [[-.25, 0, .96], [-.38, -.32, .98], 36], [[.3, .1, .92], [.52, -.16, .92], 30], [[-.4, .2, .85], [-.72, 0, .76], 34], [[.5, .2, .8], [.80, .05, .62], 32], [[.62, .1, .6], [.96, -.05, .30], 30], [[-.62, .1, .6], [-.96, -.05, .32], 30], [[.7, .15, .3], [.96, .05, -.02], 20], [[-.7, .15, .3], [-.96, .05, -.02], 20], [[0, .5, .85], [.06, .84, .74], 26], [[.2, .6, .7], [.26, .98, .42], 26], [[-.2, .6, .7], [-.28, .98, .40], 28], [[-.1, .2, 1], [-.14, -.12, 1.05], 28], [[.12, .4, .92], [.26, .22, 1.02], 26]];
for (const [a, b, tip] of FLICKS) locks.push(ridge(a, b, { w: 44, h: 24, tip: tip * 1.25, end: 6, blend: 7 }));
// the lower edge: temples, before the ears, behind them, the nape: points of uneven length, one beside the other
for (const [x, y, z, x1, y1, z1, w] of [[238, -92, 760, 230, -130, 690, 50], [244, -70, 720, 236, -104, 640, 48], [250, -46, 680, 240, -70, 590, 50], [252, -24, 640, 241, -44, 534, 48], [252, 4, 620, 240, -14, 505, 46], [252, 18, 600, 241, 14, 516, 40]]) locks.push(limb([[x, y, z], [(x + x1) / 2 + 4, (y + y1) / 2 + 2, (z + z1) / 2], [x1, y1, z1]], [[w * .5, w * .8, 50], [w * .46, w * .85, 50], [8, 10, 18]], P(9)));
for (let i = -9; i <= 9; i++) { const t = i / 9 + rnd(-.03, .03), x = 216 * Math.sin(t * 1.45), y = 60 + 226 * Math.cos(t * 1.25) ** .8, z1 = 292 + 95 * Math.abs(t) ** 2.4 + rnd(-14, 26), lean = rnd(-14, 14); locks.push(limb([[x * 1.02, y + 8, z1 + 170], [x, y + 6, z1 + 80], [x * .95 + lean * .6, y - 8, z1 + 26], [x * .92 + lean, y - 18, z1]], [[44, 40, 60], [50, 38, 60], [34, 26, 40], [9, 9, 14]], { blend: 14 })); }
// four thin strands that fall onto the forehead
for (const [p, w] of [[[[-88, -268, 868], [-112, -304, 822], [-112, -311, 762], [-92, -318, 706]], 17], [[[80, -270, 868], [101, -306, 822], [98, -314, 766], [70, -323, 702]], 16], [[[-150, -238, 860], [-172, -266, 820], [-186, -262, 782]], 14], [[[22, -284, 866], [10, -314, 818], [-6, -318, 786]], 17]]) locks.push(limb(p, p.map((q, i) => Math.max(5, w * (1 - i / (p.length - 1) * .75))), { blend: 4 }));
const teeth = [...[9, 28, 45].map((x, i) => ball([x, -304 + i * 6 + (i > 1 ? 4 : 0), 322], [18, 14, 28 - i * 2], P(.5))), limb([[61, -282, 334], [61, -294, 306], [59, -300, 281]], [[22, 22, 22], [20, 20, 22], [5, 5, 7]], P(.5)), ...[10, 30].map((x, i) => ball([x, -290 + i * 7, 299], [17, 13, 14], P(.5)))];
const parts = {
    skin: { shapes: skin, detail: 5, blend: 30, triangles: 46000 }, hair: { shapes: [...cap, ...locks], detail: 4, blend: 8, triangles: 40000 },
    eyes: { shapes: [ball([113, -222, 568], [84, 80, 80], P(.1))], detail: 3, triangles: 1200 }, teeth: { shapes: teeth, detail: 2, blend: .5, triangles: 1500 },
    // what one sees of the neck from below: a bowl
    stump: { shapes: [ball(MID, [354, 312, 96], { turn: [TILT, 0, 0] }), cut(ball(MID, [338, 296, 80], { turn: [TILT, 0, 0] }), { blend: 1 }), below(2, 1)], detail: 4, blend: 2, triangles: 3000 },
};
S.build(out, parts, { only: process.argv[2] ? process.argv.slice(2) : null });
