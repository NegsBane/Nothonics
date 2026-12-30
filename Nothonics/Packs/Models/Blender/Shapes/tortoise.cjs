// The tortoise after tortoise.webp: the animal, and its shell as a part of its own. H = 720 mm: y = (.76 - u) * H, z = v * H
const { ball, limb, cut, floor, loft, foot, lips, group, build, P } = require('./scaled.cjs');
const OUT = require('./scaled.cjs').out('tortoise');
const H = 720, Y = u => (.76 - u) * H, at = (x, u, v) => [x, Y(u), v * H], row = r => r.map(([u, t, b, w]) => [Y(u), t * H, b * H, w]), deg = 180 / Math.PI;
// ---- the upper shell is made by tortoiseshell.cjs; here the lower one
const plastron = [ball(at(0, .77, .335), [610, 700, 150], { blend: 20 }), limb([at(0, 1.10, .335), at(0, 1.30, .37), at(0, 1.43, .405)], [[260, 160, 60], [170, 120, 44], [84, 60, 26]], { blend: 16 }), limb([at(0, .30, .325), at(0, .17, .315)], [[300, 160, 60], [210, 90, 30]], { blend: 16 })];
const shell = [...plastron, limb([at(-300, .74, .385), at(300, .74, .385)], [[90, 420, 90], [90, 420, 90]], { blend: 30 })];
// ---- the animal
const body = [ball(at(0, 1.10, .455), [540, 300, 170]), ball(at(0, .36, .40), [500, 330, 130], { blend: 30 })];
const neck = limb([at(0, 1.05, .46), at(0, 1.24, .525), at(0, 1.38, .575), at(0, 1.49, .612), at(0, 1.56, .626)], [[250, 200, 190], [176, 150, 176], [142, 130, 152], [134, 120, 144], [140, 110, 144]], { blend: 40 });
const folds = [.0, .06, .12].map(d => limb([at(58, 1.28 + d, .50 + d * .3), at(76, 1.33 + d, .56 + d * .3), at(60, 1.36 + d, .62 + d * .3)], [[14, 20, 24], [18, 18, 28], [14, 18, 24]], { pair: true, blend: 14 })); // of the neck
const arm = limb([at(150, 1.13, .43), at(238, 1.235, .415), at(292, 1.30, .28), at(292, 1.305, .15), at(284, 1.30, .05)], [[170, 180, 160], [168, 170, 176], [158, 142, 160], [146, 132, 130], [152, 146, 74]], { pair: true, blend: 36 });
const leg = limb([at(150, .40, .42), at(222, .31, .35), at(250, .262, .22), at(252, .225, .12), at(252, .222, .05)], [[170, 200, 150], [160, 176, 170], [144, 150, 150], [142, 148, 120], [150, 154, 74]], { pair: true, blend: 36 });
const nails = [[-34, 10, 44], [-11, 16, 48], [12, 16, 48], [35, 10, 44]], o = { palm: 58, h: 40, claw: 40, thick: .72, hook: .2, blend: 10 }, F = foot(284, Y(1.305), nails, o), K = foot(252, Y(.225), nails, { ...o, turn: 8 });
const studs = [[284, 1.392, .33, 40], [330, 1.372, .355, 36], [262, 1.375, .27, 36], [312, 1.40, .265, 42], [354, 1.355, .285, 40], [286, 1.398, .20, 42], [340, 1.385, .205, 42], [366, 1.33, .215, 36], [262, 1.38, .15, 34], [316, 1.395, .14, 40], [358, 1.36, .14, 36], [368, 1.30, .28, 34], [372, 1.29, .17, 34]].map(([x, u, v, d]) => ball(at(x * .985, u - .006, v), [d, d * .62, d * 1.2], { pair: true, blend: 5 })); // the great scales of the forelegs
const tail = limb([at(0, .20, .42), at(0, .12, .385), at(0, .055, .335), at(0, .012, .306)], [[110, 90, 90], [74, 70, 66], [40, 44, 36], [8, 14, 10]], { blend: 24 });
const line = [[1.612, .600], [1.65, .5975], [1.69, .605], [1.725, .609], [1.755, .604], [1.80, .600]];
const head = [
    loft(row([[1.50, .70, .505, 62], [1.555, .727, .512, 76], [1.61, .731, .522, 82], [1.665, .727, .540, 77], [1.71, .713, .552, 62], [1.742, .697, .565, 46], [1.762, .675, .592, 31]]), { blend: 26 }, 20, 50),
    ball(at(56, 1.585, .610), [64, 90, 96], { pair: true, blend: 20 }), // the cheeks
    limb([at(44, 1.62, .708), at(57, 1.68, .699), at(46, 1.73, .684)], [[20, 34, 14], [26, 40, 20], [18, 30, 14]], { pair: true, blend: 18 }), // brows
    limb([at(62, 1.62, .612), at(58, 1.68, .616), at(36, 1.735, .620), at(0, 1.757, .622), at(-36, 1.735, .620), at(-58, 1.68, .616), at(-62, 1.62, .612)], [[16, 24, 18], [18, 26, 20], [18, 24, 20], [20, 18, 24], [18, 24, 20], [18, 26, 20], [16, 24, 18]], { blend: 10 }), // the horny edge of the beak
    cut(ball(at(66, 1.685, .673), [34, 38, 30], P), { blend: 5 }), limb([at(58, 1.663, .673), at(64, 1.685, .690), at(54, 1.709, .673)], [[7, 9, 7], [9, 11, 8], [7, 9, 7]], { pair: true, blend: 3 }), limb([at(59, 1.663, .672), at(66, 1.685, .6555), at(55, 1.709, .672)], [[7, 9, 7], [9, 11, 8], [7, 9, 7]], { pair: true, blend: 3 }),
    cut(ball(at(9, 1.767, .668), [7, 10, 7], P), { blend: 2 }), lips(line.map(([u, v]) => [Y(u), v * H]), 4, 400, 2.5),
];
build(OUT, { skin: { shapes: [...body, neck, ...folds, arm, leg, tail, ...F.skin, ...K.skin, ...studs, ...head, floor()], detail: 4, triangles: 30000 }, plastron: { shapes: shell, detail: 6, triangles: 5000 }, claws: { shapes: [...F.claws, ...K.claws], detail: 2, triangles: 800 } }, { only: process.argv[2] && process.argv[2].split(',') });
require('./tortoiseshell.cjs'); const j = path => JSON.parse(require('fs').readFileSync(path)); const p_ = OUT + '/shape.json', d_ = j(p_); d_.parts.shell = 26000; require('fs').writeFileSync(p_, JSON.stringify(d_, null, 1));
