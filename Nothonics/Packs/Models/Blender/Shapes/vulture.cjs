// vulture: sculpted after its sheet. How to build it again: bird.cjs beside this
const { S, out, both, L, B, foot, tail } = require('./bird.cjs');
const F = foot({ shank: [[120, 160, 200, 50], [119, 132, 130, 45], [118, 113, 80, 43], [116, 103, 48, 46]], root: [116, 98, 42], d: 41, claw: 46, toes: [[[132, -66]], [[62, -14], .92, .95], [[208, 8], .92, .95], [[108, 178], .95, 1]] });
// the ruff: a soft collar around the foot of the neck, high behind it and open in front, and tufts of down on it. t: 0 behind, 1 in front
const RING = [[0, -92, 782], [46, -98, 778], [80, -118, 752], [92, -138, 710], [86, -154, 662], [62, -164, 618], [26, -168, 582]];
const NEAR = [[0, -128, 800], [42, -132, 794], [70, -150, 762], [78, -166, 714], [72, -178, 664], [50, -184, 622], [22, -184, 590]]; // the same, close to the neck
const on = (t, RING) => { const k = Math.min(Math.max(t, 0), .9999) * (RING.length - 1), i = Math.floor(k), f = k - i; return RING[i].map((q, j) => q * (1 - f) + RING[i + 1][j] * f); };
const luck = i => { const s = Math.sin(i * 127.1 + 11.7) * 43758.5453; return s - Math.floor(s); }, tufts = [];
[[19, 0, 1, 0, RING], [18, .5, .92, 6, RING], [18, .25, .95, 4, NEAR], [16, .6, .74, 8, NEAR]].forEach(([n, off, len, back, ring], row) => {
    for (let i = 0; i < n; i++) {
        const t = (i + off) / n * .90, p = on(t, ring), h = luck(i * 3 + row * 50), g = luck(i * 7 + row * 31 + 3), front = Math.max(0, (t - .5) / .5), c = [0, -190, p[2]], o = [p[0] - c[0], p[1] - c[1]], m = Math.hypot(...o) || 1;
        // behind they stand up and back, at the sides out, in front they fall down to the breast
        const d = [o[0] / m * (.85 - .35 * front), (o[1] / m) * .75 * (1 - front) - .12 * front, (1.15 - 1.0 * Math.min(1, t / .5)) - 1.1 * front + (h - .5) * .45], k = Math.hypot(...d), u = d.map(q => q / k), l = (94 - 26 * Math.min(1, t / .45) + 6 * front) * len * (.85 + .4 * g), w = 20 + 7 * h;
        const at = a => [Math.max(p[0] + u[0] * (a * l - back * .4), 2), p[1] + u[1] * (a * l - back * .4), p[2] + u[2] * (a * l - back * .4) - 10 * a * a];
        tufts.push(L([[...at(-.25), w * .9], [...at(.25), w], [...at(.62), w * .74], [...at(1), w * .30]], both(4)));
    }
});
const rings = [0, 1, 2, 3, 4, 5, 6].map(i => { const z = 706 + i * 21, y = -206 - i * 2.4, w = 61 - (i > 1 && i < 5 ? 3 : 0), l = 64; return S.limb([0, 45, 90, 135, 180, 225, 270, 315, 360].map(a => { const r = a * Math.PI / 180; return [Math.sin(r) * w * .97, y - Math.cos(r) * l * .97, z - 10 * Math.cos(r)]; }), 9, { blend: 9 }); });
const gape = [[-446, 849], [-420, 858], [-385, 869], [-345, 879], [-312, 881]];
S.build(out('vulture'), {
    skin: { detail: 4, blend: 45, triangles: 26000, shapes: [
        L([[0, -55, 672, 290, 220, 262], [0, 30, 592, 372, 420, 402], [0, 130, 494, 384, 470, 440], [0, 300, 410, 310, 380, 384], [0, 440, 322, 210, 260, 222], [0, 540, 262, 140, 180, 100]]),
        L([[0, -95, 650, 150, 140, 130], [0, -194, 690, 128, 172, 130], [0, -218, 752, 120, 142, 120], [0, -222, 830, 124, 144, 120]], { blend: 40 }),        // the neck, bent like an S
        L([[0, -236, 900, 146, 178, 186], [0, -262, 910, 146, 176, 176]], { blend: 40 }), L([[0, -318, 900, 122, 110, 132], [0, -366, 890, 86, 60, 98]], { blend: 40 }), // skull and face
        L([[42, -270, 868, 62, 120, 84], [40, -330, 864, 50, 90, 54], [33, -374, 866, 34, 40, 38]], both(24)),                                                                            // cheeks
        S.cut(S.ball([64, -303, 929], [22, 36, 32], { pair: true }), { blend: 8 }), L([[31, -362, 930, 20, 30, 15], [50, -324, 946, 22, 40, 16], [64, -276, 954, 16, 40, 16]], both(14)), // the eye under a heavy brow
        S.cut(S.ball([75, -238, 905], [16, 12, 10], { pair: true }), { blend: 4 }), L([[40, -384, 879, 12, 26, 9], [56, -350, 888, 12, 30, 9], [64, -314, 890, 9, 24, 8]], both(6)), rings,
        L([[116, 150, 350, 140, 220, 220], [124, 162, 262, 116, 176, 150], [126, 168, 200, 88, 140, 100]], both(50)),                                         // thighs
        [[92, 150, 150], [118, 118, 160], [128, 206, 140], [152, 170, 146], [112, 236, 146], [150, 222, 150], [128, 90, 176]].map(([x, y, z]) => L([[x * .5 + 62, y * .5 + 84, 210, 50], [x * .8 + 24, y * .8 + 34, z + 26, 34], [x, y, z, 12]], both(12))),
        L([[0, 520, 262, 150, 180, 70], [0, 600, 196, 120, 120, 34]], { blend: 40 }) ] },
    ruff: { detail: 2.6, blend: 16, triangles: 12000, shapes: [L(RING.map((p, i) => [...p, 54 - i * 3]), { pair: true }), L(NEAR.map((p, i) => [...p, 50 - i * 3]), { pair: true }), tufts,
        L([[116, -128, 622, 44, 40, 56], [82, -152, 598, 46, 40, 58], [40, -164, 566, 40, 36, 60], [12, -164, 528, 26, 30, 60]], both(10))] },
    beak: { detail: 1.6, blend: 6, triangles: 1700, shapes: [
        L([[0, -362, 900, 78, 50, 90], [0, -408, 894, 62, 60, 80], [0, -440, 881, 45, 52, 70], [0, -457, 858, 29, 28, 50], [0, -461, 836, 15, 16, 30], [0, -458, 822, 5, 7, 8]]),
        L([[0, -350, 859, 70, 50, 38], [0, -396, 855, 50, 60, 25], [0, -432, 851, 31, 30, 14]], { blend: 3 }),
        S.cut(L(gape.slice(0, 4).map(([y, z], i) => [[24, 32, 42, 48][i], y, z, 30, 44, 3.4]), { pair: true }), { blend: 2 }),
        S.cut(L([[27, -392, 924, 14, 8, 8], [27, -402, 908, 14, 8, 10]], { pair: true }), { blend: 2 })] },
    eyes: { detail: 1, triangles: 500, shapes: [S.ball([53, -303, 929], 30, { pair: true })] },
    wing: { detail: 4, blend: 30, triangles: 9000, shapes: [
        L([[196, -106, 640, 108, 120, 180], [209, -20, 600, 118, 230, 286], [208, 100, 540, 122, 290, 330], [186, 230, 470, 122, 310, 336], [152, 360, 392, 112, 290, 290], [106, 480, 328, 82, 230, 196], [74, 580, 276, 54, 160, 106]], { pair: true }),
        L([[104, 16, 706, 150, 190, 134], [90, 140, 656, 168, 260, 144], [64, 262, 590, 146, 260, 144], [50, 372, 508, 122, 230, 122], [44, 450, 440, 100, 190, 94]], { pair: true, blend: 36 }),   // shoulder feathers over the back
        L([[60, 470, 388, 110, 200, 96], [50, 560, 316, 90, 160, 66], [44, 610, 278, 60, 90, 40]], { pair: true, blend: 16 }),
        L([[70, 580, 254, 46, 200, 66], [54, 650, 206, 32, 130, 40], [42, 698, 180, 12, 34, 14]], { pair: true, blend: 12 }), L([[86, 560, 226, 34, 180, 40], [68, 640, 172, 24, 110, 26], [58, 688, 148, 10, 30, 10]], { pair: true, blend: 8 }) ] },
    tail: { detail: 3, blend: 2, triangles: 2600, shapes: [tail({ at: [0, 456, 256], long: 300, thick: 11, wide: 76, n: 4, spread: 11, drop: 37, side: 102, short: .10 })] },
    feet: { detail: 2, blend: 8, triangles: 5200, shapes: F.skin }, claws: { detail: 1.2, blend: 1, triangles: 1300, shapes: F.claws },
}, { only: process.argv[2] ? process.argv.slice(2) : null });
