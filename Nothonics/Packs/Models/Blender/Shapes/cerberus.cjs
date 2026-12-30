// cerberus: sculpted after its sheet. How to build it again: canine.cjs beside this
const { S, at, L, B, pair, paw, out } = require('./canine.cjs')(780);
const fp = paw({ u: 1196, x: 172, wide: 96, long: 128, high: 60, toe: 34, claw: 13, ct: 1.25 }), hp = paw({ u: 378, x: 166, wide: 86, long: 112, high: 56, toe: 31, claw: 12, ct: 1.2 });
// a head around its joint: places (u, v, x) of the sheet's middle head; both sides are written out, so that the whole can be turned
const J = [1300, 790], loc = (u, v, x) => [x, J[0] - u, v - J[1]], b = (u, v, x, d, q) => S.ball(loc(u, v, x), d, q), l = (rows, q) => S.limb(rows.map(r => loc(r[0], r[1], r[2])), rows.map(r => [r[3], r[4], r[5]]), q);
const two = f => [f(1), f(-1)], cutl = (rows, d, q) => S.cut(l(rows.map((r, i) => [...r, ...d[i]])), q);
const ear = s => { const h = 142, w = 78, t = 40, c = [[0, 0, -16], [0, 0, h * .3], [0, 0, h * .68], [0, 0, h * .95]], d = [[w, t, 50], [w * .84, t * .85, 60], [w * .48, t * .5, 48], [9, 8, 14]], i = [[0, -t * .5, 14], [0, -t * .42, h * .34], [0, -t * .26, h * .66]], e = [[w * .5, t * .6, 34], [w * .56, t * .66, 60], [w * .28, t * .36, 40]];
    return S.group([S.limb(c, d), S.cut(S.limb(i, e), { blend: 4 })], { at: loc(1306, 862, 88 * s), turn: [-8, 0, 44 * s], blend: 10 }); };
const head = [b(1345, 815, 0, [196, 190, 190], { blend: 30 }), b(1420, 825, 0, [168, 120, 140], { blend: 30 }), ...two(s => b(1360, 755, 66 * s, [110, 160, 150], { blend: 24 })),
    l([[1440, 755, 0, 134, 100, 140], [1500, 745, 0, 124, 66, 126], [1542, 740, 0, 102, 46, 98]], { blend: 20 }), l([[1375, 712, 0, 130, 100, 76], [1440, 698, 0, 98, 60, 52], [1516, 686, 0, 72, 46, 36]], { blend: 16 }),
    ...two(s => l([[1436, 720, 46 * s, 40, 50, 50], [1490, 712, 46 * s, 42, 50, 54], [1534, 718, 28 * s, 38, 34, 48]], { blend: 10 })), ...two(s => l([[1468, 848, 26 * s, 38, 36, 28], [1450, 848, 54 * s, 34, 36, 24], [1428, 836, 80 * s, 28, 36, 26]], { blend: 10 })),
    ...two(s => cutl([[1459, 814, 47 * s], [1447, 818, 60 * s], [1430, 821, 72 * s]], [[17, 20, 13], [30, 26, 22], [14, 18, 13]], { blend: 5 })), ear(1), ear(-1)];
const X = 260, U = 1287, V = 730, YAW = 37.24, SIDE = { at: at(U, V, X), turn: [0, 0, YAW], pair: true }; // where the bones have the outer heads (see CERB in AnimalsDogs.py: fan, apart, lift)
const skin = [
    L([[400, 555, 0, 260, 140, 260], [480, 590, 0, 310, 200, 316], [590, 614, 0, 292, 220, 296], [700, 590, 0, 324, 230, 344], [800, 572, 0, 384, 240, 378], [910, 572, 0, 430, 230, 420], [1010, 582, 0, 452, 210, 446], [1080, 600, 0, 430, 180, 430]], { blend: 40 }),
    B(1150, 500, 0, [330, 190, 230], { blend: 50 }), B(1150, 470, 92, [150, 140, 180], pair(30)), B(1080, 700, 110, [230, 220, 230], pair(50)),
    L([[1070, 640, 0, 300, 240, 350], [1190, 716, 0, 244, 200, 300], [1300, 786, 0, 212, 150, 240]], { blend: 40 }), B(1240, 640, 0, [140, 130, 140], { blend: 40 }),
    L([[1040, 600, 86, 250, 250, 330], [1130, 652, 150, 226, 230, 290], [1212, 696, 212, 200, 200, 250], [1272, 726, 252, 186, 180, 212]], pair(34)),
    L([[380, 645, 0, 96, 80, 80], [335, 634, 0, 78, 74, 78], [288, 580, 0, 70, 66, 90], [252, 490, 0, 64, 60, 100], [214, 408, 0, 58, 54, 80], [156, 340, 0, 50, 54, 56], [82, 302, 0, 38, 60, 38], [8, 285, 0, 10, 20, 10]], { blend: 20 }),
    L([[1050, 600, 136, 146, 236, 270], [1100, 470, 172, 138, 224, 226], [1056, 372, 168, 110, 158, 140], [1062, 272, 166, 88, 108, 116], [1068, 174, 165, 75, 78, 96], [1084, 108, 166, 77, 70, 74], [1112, 58, 168, 84, 76, 64]], pair(20)), B(1094, 520, 196, [76, 150, 170], pair(16)),
    L([[446, 548, 112, 160, 256, 276], [468, 432, 146, 148, 226, 222], [392, 312, 158, 108, 160, 150], [298, 222, 163, 70, 96, 104], [282, 134, 165, 60, 66, 92], [308, 60, 166, 70, 74, 64]], pair(20)), B(446, 486, 176, [70, 170, 200], pair(18)), L([[276, 250, 163, 38, 44, 58], [264, 218, 163, 42, 46, 44]], pair(14)),
    ...fp.skin, ...hp.skin,
    ...head.map(s => s), // the middle head, in its place below
];
const mid = S.group(head, { at: at(J[0], J[1], 0), blend: 26 }); skin.splice(skin.length - head.length, head.length, mid, S.group(head, { ...SIDE, blend: 26 }), S.floor());
const nose_ = [l([[1548, 774, 0, 58, 34, 36], [1564, 766, 0, 54, 28, 36]], { blend: 6 }), l([[1566, 750, 0, 14, 12, 14], [1558, 738, 0, 6, 8, 10]], { blend: 5 }), ...two(s => cutl([[1580, 767, 15 * s], [1565, 765, 22 * s]], [[15, 18, 12], [11, 14, 9]], { blend: 3 }))];
const nose = [S.group(nose_, { at: at(J[0], J[1], 0), blend: .1 }), S.group(nose_, { ...SIDE, blend: .1 })];
// collars (their studs: AnimalsDogs.py): a flat band of three rings around each neck
const ring = (c, dir, a, h, q) => { const n = Math.hypot(...dir), d = dir.map(v => v / n), g = Math.hypot(d[0], d[1]), e1 = [d[1] / g, -d[0] / g, 0], e2 = [d[1] * e1[2] - d[2] * e1[1], d[2] * e1[0] - d[0] * e1[2], d[0] * e1[1] - d[1] * e1[0]];
    return [-13, 0, 13].map(o => S.limb(Array.from({ length: 19 }, (_, i) => { const w = i / 18 * 2 * Math.PI; return [0, 1, 2].map(j => c[j] + d[j] * o + e1[j] * a * Math.cos(w) + e2[j] * h * Math.sin(w)); }), 21, q)); };
const collar = [...ring(at(1205, 726, 0), [0, -110, 85], 128, 156, { blend: 5 }), ...ring(at(1208, 694, 212), [105, -140, 73], 114, 138, { pair: true, blend: 5 })];
const spike = (u, v, x, du, dv, dx) => L([[u, v, x, 13, 13, 13], [u + du * .5, v + dv * .5, x + dx * .5, 8, 8, 8], [u + du, v + dv, x + dx, 2, 2, 2]], { blend: .1 });
const spines = [[130, 344, 0, -14, 34, 0], [98, 326, 0, -14, 32, 0], [64, 308, 0, -14, 26, 0], [112, 296, 0, -10, -28, 0], [76, 286, 0, -10, -24, 0]].map(q => spike(...q)).concat([[120, 322, 20, -12, 0, 28], [84, 304, 15, -12, 0, 26]].flatMap(q => [spike(...q), spike(q[0], q[1], -q[2], q[3], q[4], -q[5])]));
const claws = [...fp.claws, ...hp.claws];
const line = [[780 - 1420, 708], [780 - 1450, 702], [780 - 1490, 695], [780 - 1525, 697], [780 - 1574, 712]];
// the side heads' mouths: the same line, moved to where the head would be if it looked ahead from its joint
const sideLine = line.map(([y, z]) => [y - (780 - J[0]) + (780 - U), z + V - J[1]]);
S.build(out('cerberus'), { skin: { shapes: skin, detail: 5, triangles: 60000 }, claws: { shapes: claws, detail: 1.6, triangles: 900 }, nose: { shapes: nose, detail: 2.2, triangles: 600 }, collar: { shapes: collar, detail: 4, triangles: 1300 }, spines: { shapes: spines, detail: 2, triangles: 260 } },
    { mouths: [{ line, thick: 3, wide: 200 }, { line: sideLine, thick: 3, wide: 200, at: [X, 780 - U], yaw: YAW }, { line: sideLine, thick: 3, wide: 200, at: [-X, 780 - U], yaw: -YAW }], only: process.argv[2] ? process.argv.slice(2) : null });
