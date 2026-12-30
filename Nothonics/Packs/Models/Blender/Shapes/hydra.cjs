// The hydra with five heads, and the zmey, the same animal with three, after hydra.webp: node Shapes/hydra.cjs hydra|zmey [skin,claws]
// Every head sits on the bones of the engine: BeastHydra.py has the same roots, and CURVE there is the line of NECK here. Shapes/hydra.npz and zmey.npz were made by an older state of the necks, which was lost;
// these were measured on them (nearly everywhere within 2 mm, at the root of a neck up to 25). Pack over them only to change the animal, and then make its models and their picture anew.
const { ball, limb, cut, floor, loft, foot, group, build, P } = require('./scaled.cjs');
const KIND = process.argv[2] === 'zmey' ? 'zmey' : 'hydra', OUT = require('./scaled.cjs').out(KIND);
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
// the S of a neck: how far along it, how far it stands out to the throat, how wide it is and how thick. Those of five are slimmer: they have less room
const NECK = KIND === 'zmey' ? [[-0.34, 0, 250, 255], [-0.14, 38, 235, 238], [0.06, 67, 250, 263], [0.24, 82, 215, 240], [0.43, 59, 192, 196], [0.61, -20, 182, 188], [0.77, -78, 160, 170], [0.90, -70, 152, 165], [1, -18, 150, 166]]
    : [[-0.34, -2, 249, 254], [-0.14, 102, 247, 244], [0.06, 66, 228, 243], [0.24, 76, 185, 212], [0.43, 59, 153, 156], [0.61, -20, 140, 146], [0.77, -78, 160, 170], [0.90, -70, 152, 165], [1, -18, 150, 166]];
const neck = up => { const JF = Math.cos(up) * L, JZ = Math.sin(up) * L, n = [Math.sin(up), -Math.cos(up)], q = (t, s) => p(0, JF * t + n[0] * s, JZ * t + n[1] * s), h = (x, f, z) => p(x, JF + f, JZ + z);
    const loftH = (rows, qq) => limb(rows.map(([f, t, b]) => h(0, f, (t + b) / 2)), rows.map(([, t, b, w], i) => [w * 2, i === rows.length - 1 ? 22 : 60, t - b]), qq);
    return [
        limb([...NECK.map(([t, s]) => q(t, s)), h(0, 60, -4)], [...NECK.map(([, , w, d]) => [w, d, d]), [150, 120, 160]], { blend: 60 }),
        loftH([[-20, 66, -84, 66], [40, 86, -92, 86], [90, 93, -92, 93], [135, 87, -91, 83], [180, 62, -91, 67], [225, 27, -93, 54], [262, 11, -94, 47], [290, 0, -90, 42], [308, -24, -76, 27]], { blend: 26 }),
        ...two(s => limb([h(s * 62, 45, 66), h(s * 74, 105, 60), h(s * 64, 158, 45), h(s * 42, 202, 24), h(s * 32, 226, 14)], [[20, 40, 18], [38, 56, 36], [38, 46, 28], [22, 34, 17], [10, 20, 8]], { blend: 16 })), // brows
        ...two(s => limb([h(s * 68, 45, 6), h(s * 78, 95, 14), h(s * 60, 160, 0), h(s * 45, 222, -24), h(s * 36, 268, -40)], [[18, 40, 18], [36, 50, 34], [28, 40, 24], [18, 34, 18], [11, 26, 12]], { blend: 20 })), // the cheek, down to the lip
        ...two(s => limb([h(s * 66, 45, -48), h(s * 70, 105, -52), h(s * 52, 170, -66), h(s * 34, 240, -76)], [[18, 40, 20], [30, 50, 34], [22, 40, 24], [11, 26, 13]], { blend: 22 })), // the edge of the lower jaw
        limb([h(0, 80, 90), h(0, 150, 74), h(0, 212, 32), h(0, 262, 10)], [[32, 60, 24], [30, 50, 20], [31, 40, 15], [24, 24, 11]], { blend: 9 }), // the ridge of the nose
        ...two(s => ball(h(s * 25, 276, -4), [32, 38, 29], { blend: 8 })), ...two(s => cut(limb([h(s * 35, 281, -6), h(s * 24, 287, -9)], [[12, 16, 11], [7, 10, 7]]), { blend: 2.5 })), // nostrils
        ...two(s => cut(ball(h(s * 70, 178, 28), [30, 42, 27]), { blend: 4 })),
        ...two(s => limb([h(s * 68, 160, 27), h(s * 69, 178, 17), h(s * 58, 196, 21)], [[7, 10, 7], [8, 11, 8], [7, 10, 7]], { blend: 3 })),
    ]; };
const CH = 310 * .55, half = 361, RZ = 740, HEADS = KIND === 'zmey' ? [[.825, .85], [0, 1.10], [-.825, .85]] : [[1.1, .85], [.55, 1.10], [0, .85], [-.55, 1.10], [-1.1, .85]]; // each: turned how far to the side, and how steep
const root = yaw => [Math.sin(yaw) * CH, -(half + 310 * .12)], all = HEADS.map(([yaw, up]) => group(neck(up), { at: [...root(yaw), RZ], turn: [0, 0, yaw * 180 / Math.PI], blend: KIND === 'zmey' ? 58 : 49 }));
const mouths = HEADS.map(([yaw, up]) => ({ line: line.map(([f, z]) => [root(yaw)[1] - Math.cos(up) * L - f, RZ + Math.sin(up) * L + z]), wide: 260, thick: 3, at: root(yaw), yaw: yaw * 180 / Math.PI }));
build(OUT, { skin: { shapes: [trunk, ...chest, leg, arm, ...palms, ...F.skin, ...B.skin, ...all, floor()], detail: 7, triangles: 56000 }, claws: { shapes: [...F.claws, ...B.claws], detail: 3, triangles: 900 } }, { mouths, only: process.argv[3] && process.argv[3].split(',') });
