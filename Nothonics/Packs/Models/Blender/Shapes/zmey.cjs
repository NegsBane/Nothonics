// The zmey: the hydra after hydra.webp, with three heads. Its body, legs, claws and heads are those of Shapes/zmey.npz and Shapes/hydra.npz (five heads); the necks of both were
// made longer and more curved later (CURVE in BeastHydra.py has their line), by a state of this script that is lost. So keep those two files: packed over them, this would make other
// animals, whose picture and weights do not fit.
const { ball, limb, cut, floor, loft, foot, group, build, P } = require('./scaled.cjs');
const OUT = require('./scaled.cjs').out('zmey');
const H = 1700, Y = u => (.8 - u) * H, at = (x, u, v) => [x, Y(u), v * H], row = r => r.map(([u, t, b, w]) => [Y(u), t * H, b * H, w]);
const trunk = loft(row([[1.15, .455, .33, 150], [1.08, .485, .255, 205], [1.0, .495, .213, 235], [.92, .49, .192, 250], [.84, .48, .192, 264], [.76, .468, .205, 260], [.68, .452, .212, 226], [.6, .42, .21, 184], [.52, .368, .202, 150], [.44, .298, .172, 118], [.36, .232, .12, 94], [.28, .17, .082, 72], [.2, .124, .064, 54], [.12, .101, .062, 36], [.04, .088, .068, 16], [.012, .082, .072, 8]]), {}, 34);
const chest = [ball(at(0, 1.055, .40), [410, 280, 360], { blend: 120 }), ball(at(214, 1.01, .355), [216, 290, 290], { pair: true, blend: 70 })];
const arm = limb([at(225, 1.005, .335), at(312, .975, .27), at(348, .938, .21), at(359, .975, .13), at(362, 1.022, .06)], [[200, 240, 260], [182, 205, 215], [172, 182, 178], [142, 160, 148], [138, 138, 112]], { pair: true, blend: 45 });
const leg = limb([at(165, .645, .31), at(256, .665, .27), at(310, .692, .195), at(320, .612, .16), at(322, .558, .125), at(322, .574, .07), at(322, .59, .04)], [[230, 300, 330], [232, 285, 295], [182, 190, 192], [146, 156, 152], [114, 122, 120], [122, 126, 120], [130, 132, 88]], { pair: true, blend: 45 });
const toes = [[-36, 52, 50], [-11, 68, 55], [13, 68, 55], [38, 54, 50]], o = { palm: 62, h: 62, claw: 54, thick: .64, hook: .9, blend: 10 }, F = foot(362, Y(1.078), toes, o), B = foot(322, Y(.635), toes, o);
const palms = [limb([at(362, 1.02, .055), [362, Y(1.085), 50]], [[140, 132, 96], [160, 120, 78]], { pair: true, blend: 22 }), limb([[322, Y(.585), 50], [322, Y(.645), 48]], [[138, 136, 94], [156, 120, 76]], { pair: true, blend: 22 })];
// ---- one neck with its head, in its own place: f forward from its root, z up from there. up: how steep (the bones of the engine), L: how long
const L = 770, two = fn => [fn(1), fn(-1)], p = (x, f, z) => [x, -f, z];
const line = [[85, 18], [115, 8], [145, -8], [175, -22], [205, -34], [235, -44], [265, -54], [290, -60], [312, -63], [345, -64]];
const neck = up => { const JF = Math.cos(up) * L, JZ = Math.sin(up) * L, n = [Math.sin(up), -Math.cos(up)], q = (t, s) => p(0, JF * t + n[0] * s, JZ * t + n[1] * s), h = (x, f, z) => p(x, JF + f, JZ + z);
    const bow = 1 - (up - .85); // the steeper neck bends less
    const loftH = (rows, qq) => limb(rows.map(([f, t, b]) => h(0, f, (t + b) / 2)), rows.map(([, t, b, w], i) => [w * 2, i === rows.length - 1 ? 22 : 60, t - b]), qq);
    return [
        limb([q(-.22, 0), q(0, 18 * bow), q(.2, 40 * bow), q(.42, 26 * bow), q(.65, -14 * bow), q(.85, -26 * bow), q(1.0, -8), h(0, 60, -4)], [[250, 260, 250], [226, 226, 226], [196, 200, 200], [178, 182, 182], [166, 172, 172], [158, 168, 168], [150, 150, 164], [150, 120, 160]], { blend: 60 }),
        loftH([[-20, 66, -84, 66], [40, 86, -92, 86], [90, 93, -92, 93], [135, 87, -91, 83], [180, 62, -91, 67], [225, 27, -93, 54], [262, 11, -94, 47], [290, 0, -90, 42], [308, -24, -76, 27]], { blend: 26 }),
        ...two(s => limb([h(s * 62, 45, 66), h(s * 74, 105, 60), h(s * 64, 158, 45), h(s * 42, 202, 24), h(s * 32, 226, 14)], [[20, 40, 18], [38, 56, 36], [38, 46, 28], [22, 34, 17], [10, 20, 8]], { blend: 16 })), // brows
        ...two(s => limb([h(s * 68, 45, 6), h(s * 78, 95, 14), h(s * 60, 160, 0), h(s * 45, 222, -24), h(s * 36, 268, -40)], [[18, 40, 18], [36, 50, 34], [28, 40, 24], [18, 34, 18], [11, 26, 12]], { blend: 20 })), // the cheek, down to the lip
        ...two(s => limb([h(s * 66, 45, -48), h(s * 70, 105, -52), h(s * 52, 170, -66), h(s * 34, 240, -76)], [[18, 40, 20], [30, 50, 34], [22, 40, 24], [11, 26, 13]], { blend: 22 })), // the edge of the lower jaw
        limb([h(0, 80, 90), h(0, 150, 74), h(0, 212, 32), h(0, 262, 10)], [[32, 60, 24], [30, 50, 20], [31, 40, 15], [24, 24, 11]], { blend: 9 }), // the ridge of the nose
        ...two(s => ball(h(s * 25, 276, -4), [32, 38, 29], { blend: 8 })), ...two(s => cut(limb([h(s * 35, 281, -6), h(s * 24, 287, -9)], [[12, 16, 11], [7, 10, 7]]), { blend: 2.5 })), // nostrils
        ...two(s => cut(ball(h(s * 70, 178, 28), [30, 42, 27]), { blend: 4 })),
        ...two(s => limb([h(s * 68, 160, 27), h(s * 69, 178, 17), h(s * 58, 196, 21)], [[7, 10, 7], [8, 11, 8], [7, 10, 7]], { blend: 3 })),
    ]; };
const CH = 310 * .55, half = 361, RZ = 740, spread = .825, all = [];
for (const [k, up] of [[1, .85], [0, 1.10], [-1, .85]]) all.push(group(neck(up), { at: [Math.sin(k * spread) * CH, -(half + 310 * .12), RZ], turn: [0, 0, k * spread * 180 / Math.PI], blend: 46 }));
const mouths = [[1, .85], [0, 1.10], [-1, .85]].map(([k, up]) => ({ line: line.map(([f, z]) => [-(half + 310 * .12) - Math.cos(up) * L - f, RZ + Math.sin(up) * L + z]), wide: 260, thick: 3, at: [Math.sin(k * spread) * CH, -(half + 310 * .12)], yaw: k * spread * 180 / Math.PI }));
build(OUT, { skin: { shapes: [trunk, ...chest, leg, arm, ...palms, ...F.skin, ...B.skin, ...all, floor()], detail: 7, triangles: 56000 }, claws: { shapes: [...F.claws, ...B.claws], detail: 3, triangles: 900 } }, { mouths, only: process.argv[2] && process.argv[2].split(',') });
