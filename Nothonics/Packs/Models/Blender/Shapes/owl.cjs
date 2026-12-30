// owl: a great horned owl, sculpted after its sheet. How to build it again: bird.cjs beside this
// The sheet's view from above is drawn a fifth too narrow for its length: widths are those of the front and the back view.
const { S, out, both, L, B, foot, feather } = require('./bird.cjs');
const F = foot({ shank: [[90, 38, 190, 100, 112, 110], [90, 22, 135, 84, 100, 90], [94, 2, 85, 76, 88, 74], [106, -14, 48, 74, 84, 56]], root: [112, -18, 32], d: 42, claw: 46, toes: [[[150, -148], 1.02], [[70, -130], .95], [[190, -72], .95], [[100, 58], .95]] });
// The disc of a face lies on a plane that looks half aside: c its middle, u outward along it. on(a, b, out): a along u, b up, out: before the plane
const c = [93, -218, 814], u = [.70, .714], n = [.714, -.70], on = (a, b, o = 0) => [c[0] + u[0] * a + n[0] * o, c[1] + u[1] * a + n[1] * o, c[2] + b];
const ring = (r0, r1, from, to, k, o) => Array.from({ length: k }, (_, i) => { const t = (from + (to - from) * i / (k - 1)) * Math.PI / 180; return on(r0 * Math.cos(t), r1 * Math.sin(t), o); });
// The eye is a flat lens that looks half aside, so that it is as wide as on the sheet from the front and from the side. lid: along its edge: [outwards, up, how thick]
const lid = (rows, o) => L(rows.map(([a, b, d]) => [74 + .848 * a + .530 * o, -235 + .530 * a - .848 * o, 823 + b, d]), both(6));
const dish = d => S.group([S.ball([0, 0, 0], d)], { at: on(4, 0, 26), turn: [0, 0, 45.6], pair: true });
S.build(out('owl'), {
    skin: { detail: 5, blend: 45, triangles: 28000, shapes: [
        L([[0, -112, 610, 372, 384, 340], [0, -44, 492, 390, 444, 380], [0, 30, 382, 388, 450, 346], [0, 106, 288, 372, 384, 272], [0, 200, 224, 250, 290, 168], [0, 280, 206, 190, 170, 110], [0, 322, 156, 110, 80, 60]]),
        L([[0, -132, 690, 378, 356, 260], [0, -134, 780, 366, 330, 270], [0, -140, 812, 344, 306, 268]], { blend: 50 }),
        B([70, -120, 846, 190, 220, 170], both(40)), B([0, -226, 862, 206, 160, 120], { blend: 40 }),
        L([[0, -262, 790, 120, 90, 120], [0, -276, 740, 110, 60, 90]], { blend: 40 }),                                                       // the middle of the face, down to the chin
        S.cut(dish([184, 78, 154]), { blend: 22 }), lid([[-41, 1, 12], [-29, 15, 15], [-9, 25, 17], [14, 31, 17], [32, 26, 15], [42, 6, 11]], 7), lid([[-40, -8, 9], [-23, -29, 10], [0, -37, 10], [23, -30, 10], [41, -6, 9]], -2),                                                                                          // two shallow dishes
        L(ring(80, 73, 118, -112, 11, 0).map(p => [...p, 24, 24, 20]), both(14)),                                                            // with a rim around them
        L([[0, -306, 836, 34, 30, 26], [36, -290, 858, 28, 32, 24], [74, -264, 886, 24, 36, 22], [100, -226, 902, 24, 40, 20]], both(22)),    // the brow, a V up to the ears
        L([[102, 66, 256, 180, 230, 190], [92, 42, 190, 124, 144, 120]], both(50)),                                                           // thighs
        ] },
    tufts: { detail: 2.5, blend: 10, triangles: 1400, shapes: [
        L([[72, -266, 880, 20, 22, 18], [94, -240, 893, 40, 40, 30], [116, -206, 906, 60, 58, 46], [132, -180, 934, 54, 58, 60], [154, -150, 970, 36, 42, 50], [172, -124, 1000, 9, 14, 14]], { pair: true }),
        L([[140, -176, 900, 38, 56, 50], [162, -144, 934, 30, 44, 50], [180, -116, 966, 9, 14, 20]], { pair: true }),
        L([[96, -202, 916, 34, 50, 50], [106, -182, 946, 26, 40, 46], [122, -160, 980, 8, 14, 18]], { pair: true }) ] },
    beak: { detail: 1.4, blend: 8, triangles: 700, shapes: [
        L([[0, -292, 800, 40, 48, 40], [0, -312, 772, 41, 42, 46], [0, -317, 744, 30, 32, 42], [0, -312, 716, 12, 14, 22], [0, -309, 706, 5, 6, 8]]),
        L([[0, -288, 752, 40, 40, 26], [0, -298, 736, 24, 24, 20]], { blend: 4 }) ] },
    eyes: { detail: 1.2, triangles: 900, shapes: [S.group([S.ball([0, 0, 0], [76, 34, 70])], { at: [74, -235, 823], turn: [0, 0, 32], pair: true })] },
    wing: { detail: 4, blend: 30, triangles: 10000, shapes: [
        L([[186, -122, 565, 118, 146, 170], [196, -40, 512, 124, 240, 300], [190, 70, 440, 134, 290, 300], [166, 200, 372, 134, 300, 240], [136, 300, 312, 112, 210, 160], [100, 362, 268, 84, 110, 80]], { pair: true }),
        L([[112, 40, 632, 190, 220, 160], [92, 124, 562, 184, 250, 156], [78, 208, 468, 160, 230, 140], [64, 316, 350, 124, 160, 130], [64, 366, 284, 112, 96, 90]], { pair: true, blend: 36 }),
        // the long feathers of the hand end in steps under the rounded ones of the arm
        L([[150, 200, 268, 40, 160, 50], [118, 320, 222, 32, 130, 44], [92, 392, 196, 26, 60, 34], [82, 412, 188, 14, 14, 14]], { pair: true, blend: 10 }),
        L([[120, 270, 262, 30, 150, 60], [84, 370, 222, 26, 120, 48], [56, 428, 192, 22, 50, 32], [48, 450, 182, 12, 12, 12]], { pair: true, blend: 5 }),
        L([[90, 300, 280, 26, 150, 70], [52, 400, 224, 24, 120, 50], [26, 468, 180, 20, 50, 30], [18, 494, 164, 10, 10, 10]], { pair: true, blend: 5 }) ] },
    tail: { detail: 2.5, blend: 2, triangles: 3200, shapes: [5, 4, 3, 2, 1, 0].map(i => feather({ at: [26 * i, 318 - 15 * i, 288 - 13 * i], long: [322, 318, 310, 300, 288, 274][i], wide: 64, thick: 11, drop: 49, roll: 4 + 7 * i, fan: 1.2 * i, tip: .62 }, i ? { pair: true, blend: 2 } : { blend: 2 })) },
    feet: { detail: 2.5, blend: 10, triangles: 5200, shapes: F.skin }, claws: { detail: 1.4, blend: 1, triangles: 1300, shapes: F.claws },
}, { only: process.argv[2] ? process.argv.slice(2) : null });
