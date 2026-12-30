// eagle: a bald eagle, sculpted after its sheet; with two heads: eagletwoheaded.cjs, which calls this. How to build it again: bird.cjs beside this
const { S, out, both, L, B, foot, feather } = require('./bird.cjs');
// The white feathers of the neck end in points that lie on the brown: around the neck at angle a (0 in front, 1 behind) their tips are at z
const collar = (apart) => {
    const rim = a => 662 + 112 * Math.min(1, Math.max(0, (a - .22) / .55)) ** 1.1, all = [];
    const n = 17; for (let i = 0; i <= n; i++) {
        const a = i / n, t = a * Math.PI, s = Math.sin(t), c = -Math.cos(t), z = rim(a) + [0, 14, -6, 9, -10, 12][i % 6], p = (h, k) => [k * 132 * s, -168 + k * 136 * c, h];
        for (const m of !apart ? [1] : i && i < n && (i < 5 || i > 15) ? [1, -1] : [1]) all.push(S.limb([p(z + 100, 1), p(z + 54, 1.02), p(z + 20, 1.05), p(z - 5, 1.07)].map(q => [apart + m * q[0], q[1], q[2]]), [[8, 8, 20], [30, 30, 44], [27, 27, 34], [5, 5, 12]], apart || (i && i < n) ? { pair: true } : {}));
    }
    return S.group(all, { on_surface: -4.5, blend: 6 });
};
const head = {
    skin: (k = 1) => [
        L([[0, -166, 750, 258 * k, 266, 250], [0, -194, 842, 234 * k, 256, 240], [0, -217, 906, 210 * k, 232, 188]]),
        L([[0, -288, 912, 128, 130, 140], [0, -328, 902, 88, 80, 104]], { blend: 44 }), L([[44, -290, 852, 60, 110, 70], [66, -226, 850, 80, 120, 110]], both(40)),
        S.cut(L([[64, -293, 918, 45], [98, -318, 918, 50]], { pair: true }), { blend: 3 }),                                                      // the eye fills its socket
        L([[34, -360, 921, 16, 26, 16], [54, -339, 929, 24, 34, 19], [73, -307, 939, 28, 38, 21], [80, -262, 946, 18, 50, 16], [78, -226, 946, 8, 30, 8]], both(16)) ],                               // the stern brow
    beak: () => [
        L([[0, -328, 904, 84, 60, 84], [0, -376, 899, 70, 70, 86], [0, -411, 880, 48, 62, 74], [0, -430, 850, 27, 30, 48], [0, -431, 824, 7, 9, 18]]),
        L([[0, -326, 862, 76, 60, 38], [0, -372, 857, 58, 50, 27], [0, -400, 858, 30, 30, 15]], { blend: 3 }),
        L([[76, -276, 875, 12, 18, 13], [64, -312, 873, 22, 40, 19], [40, -352, 870, 30, 50, 25]], both(9)),                                    // the yellow gape, back to under the eye
        S.cut(L([[92, -284, 873, 26, 30, 2.6], [80, -314, 870, 36, 50, 3.2], [52, -364, 864, 40, 50, 3.4], [30, -400, 860, 34, 40, 3]], { pair: true }), { blend: 2 }), // where it opens
        S.cut(L([[36, -392, 913, 12, 9, 7], [36, -374, 905, 12, 9, 7]], { pair: true }), { blend: 3 }) ],                                      // the nostrils
    eyes: () => [S.ball([63, -292, 918], 42, { pair: true })],
};
// heads: 1 or 2; apart: how far a head stands from the middle; out: how much further out the wings lie; wide: of the body; legs: how much further out they stand
module.exports = (kind, { heads = 1, apart = 0, wing = 0, wide = 1, legs = 0, fan = 0, slim = 1 } = {}, only = null) => {
    const each = (f, blend) => S.group(f(), heads > 1 ? { at: [apart, 0, 0], pair: true, blend } : { blend }), l = legs, o = wing, w = q => q * wide;
    const F = foot({ shank: [[112 + l, 62, 165, 62], [112 + l, 40, 120, 48], [113 + l, 20, 78, 46]], root: [113 + l, 2, 44], d: 41, claw: 58, toes: [[[158 + l, -128]], [[70 + l, -112], .92], [[212 + l, -52], .94], [[96 + l, 82], .98, 1.05]] });
    S.build(out(kind), {
        skin: { detail: 5, blend: 45, triangles: heads > 1 ? 34000 : 28000, shapes: [
            L([...(heads > 1 ? [] : [[0, -150, 720, 270, 270, 240]]), [0, -95, 618, w(340), 402, 380], [0, 4, 500, w(364), 446, 404], [0, 130, 420, w(324), 400, 300], [0, 270, 352, w(230), 320, 200], [0, 380, 312, w(140), 200, 110]]), B([118 + o, -80, 690, 110, 170, 110], both(50)),
            L([[0, 170, 300, 200, 180, 130], [0, 300, 268, 160, 240, 90], [0, 420, 232, 120, 160, 56]]),                                     // the feathers under the tail
            ...(heads > 1 ? [L([[apart * .7, -110, 690, 250, 330, 260], [apart * .5, 0, 560, 260, 360, 300]], both(60))] : []),
            L([[112 + l, 54, 330, 156, 224, 220], [118 + l, 78, 246, 128, 176, 160], [117 + l, 68, 178, 96, 122, 100]], both(46)),            // feathered trousers
            L([[92 + l, 96, 172, 40, 44, 70], [94 + l, 104, 130, 12, 14, 20]], both(16)), L([[132 + l, 70, 168, 34, 44, 60], [134 + l, 76, 126, 10, 14, 18]], both(16)), L([[112 + l, 24, 170, 40, 36, 60], [112 + l, 22, 134, 14, 12, 16]], both(16)),
            each(() => head.skin(slim), heads > 1 ? 18 : 34), collar(heads > 1 ? apart : 0) ] },
        beak: { detail: 1.6, blend: 6, triangles: 1800 * heads, shapes: [each(head.beak, 1)] },
        eyes: { detail: 1.2, triangles: 500 * heads, shapes: [each(head.eyes, 1)] },
        wing: { detail: 4, blend: 30, triangles: 10000, shapes: [
            L([[192 + o, -126, 604, 112, 170, 180], [210 + o, -40, 556, 112, 270, 290], [208 + o, 80, 496, 114, 300, 312], [184 + o * .9, 210, 432, 112, 300, 262], [144 + o * .72, 340, 376, 98, 280, 196], [104 + o * .55, 450, 322, 68, 230, 130]], { pair: true }),
            L([[118 + o, -10, 660, 130 + o * .6, 210, 100], [90 + o * .6, 110, 620, 156 + o, 260, 122], [70 + o * .6, 240, 536, 136 + o, 270, 118], [56 + o * .6, 370, 432, 110 + o * .8, 260, 96], [48 + o * .5, 480, 346, 92 + o * .5, 180, 60]], { pair: true, blend: 40 }), // the inner feathers cover the back
            L([[84 + o * .7, 470, 320, 46, 200, 62], [58 + o * .5, 580, 264, 36, 180, 38], [34 + o * .3, 650, 238, 14, 60, 14]], { pair: true, blend: 16 }), // the long ones of the hand, in two layers
            L([[92 + o * .7, 460, 278, 40, 200, 50], [66 + o * .5, 570, 226, 30, 170, 34], [44 + o * .3, 640, 194, 12, 50, 12]], { pair: true, blend: 14 }) ] },
        tail: { detail: 3, blend: 2, triangles: 3000, shapes: [5, 4, 3, 2, 1, 0].map(i => { const k = i / 5; return feather({ at: [k * (112 + fan), 330, 306 - i * 3 - 46 * k * k], long: 398 * (1 - .24 * k * k), wide: 84, thick: 8, tip: .45, drop: 27 + 2 * k, roll: 22 * k, fan: (9 + fan) * k }, { ...(i ? { pair: true } : {}), blend: 2 }); }) },
        feet: { detail: 2, blend: 8, triangles: 5600, shapes: F.skin }, claws: { detail: 1.2, blend: 1, triangles: 1400, shapes: F.claws },
    }, { only });
};
if (require.main === module) module.exports('eagle', {}, process.argv[2] ? process.argv.slice(2) : null);
