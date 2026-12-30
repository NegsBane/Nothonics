// ray: a stingray, sculpted after its sheet (CreatureShape.py grid ray). 1000 mm long, looks along -y, its left is +x; its belly lies on z = 0. How to build it again: whale.cjs beside this
const S = require('../Sculpt.cjs'), path = require('path'), out = path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), 'ray'), two = (blend, more) => ({ pair: true, blend, ...more });
// the body along its middle: y, upper edge, lower edge, half its width
const BODY = [[-452, 92, 52, 40], [-420, 111, 34, 66], [-385, 133, 20, 82], [-345, 147, 11, 96], [-305, 160, 4, 104], [-260, 164, 1, 106], [-205, 163, 1, 102], [-145, 159, 2, 94], [-89, 151, 5, 87], [-38, 141, 10, 82], [14, 129, 17, 73], [65, 118, 29, 57], [110, 108, 43, 42], [155, 100, 55, 30], [210, 96, 60, 25], [270, 92, 62, 21], [330, 90, 65, 17], [390, 88, 69, 12.5], [440, 86, 71, 10], [475, 85, 73, 7.5], [493, 82, 75, 4]];
const trunk = S.limb(BODY.map(([y, a, b]) => [0, y, (a + b) / 2]), BODY.map(([y, a, b, w]) => [w * 2, 30, a - b]));
// the disc, one slice after the other outward: x, its front and rear edge, height of its middle, thickness
const DISC = [[0, -500, 60, 72, 44], [30, -486, 66, 69, 50], [60, -473, 72, 65, 56], [90, -456, 76, 62, 60], [117, -437, 77, 60, 60], [146, -417, 68, 60, 53], [174, -396, 50, 60, 46], [205, -377, 21, 61, 38], [244, -356, -28, 65, 30], [278, -337, -70, 71, 23], [314, -315, -114, 78, 17], [342, -294, -143, 83, 13], [364, -273, -165, 86, 10], [383, -251, -182, 88, 8], [392, -232, -200, 89, 6]];
const disc = S.limb(DISC.map(([x, a, b, z]) => [x, (a + b) / 2, z]), DISC.map(([x, a, b, z, t]) => [10, b - a, t]), two(34));
const pelvic = S.group([S.plate([[-20, -46], [30, -40], [66, -22], [92, 0], [101, 16], [96, 36], [80, 54], [54, 66], [20, 70], [-14, 58], [-24, 10]].map(([x, y]) => [x * .93, y * .93]), 9, 'xy', { round: '9 mm' })], { at: [28, 94, 50], turn: [-20, 20, 0], ...two(12) });
S.build(out, {
    skin: {
        blend: 26, detail: 3, triangles: 40000, shapes: [trunk, disc, S.limb([[92, -300, 92], [96, -200, 92], [84, -90, 88], [66, 10, 80]], [[90, 90, 70], [100, 90, 72], [90, 90, 66], [60, 80, 50]], two(50)), pelvic,
            S.limb([[56, -300, 128], [52, -250, 133], [44, -200, 133]], [[70, 60, 50], [72, 70, 50], [60, 70, 40]], two(30)), // the two swellings behind the eyes
            S.limb([[48, -388, 122], [53, -362, 137], [57, -338, 139]], [[34, 40, 36], [42, 42, 38], [36, 34, 32]], two(18)), S.limb([[58, -374, 146], [64, -356, 152], [66, -338, 147]], [[14, 18, 10], [16, 20, 11], [12, 16, 9]], two(7)), // the eyes stand up
            S.cut(S.ball([76, -355, 141], [18, 30, 25], { pair: true }), { blend: 4 }),
            S.limb([[88, -342, 112], [96, -320, 97], [92, -290, 118], [80, -292, 145]], [[18, 14, 12], [18, 20, 12], [18, 14, 14], [14, 14, 12]], two(14)), S.cut(S.group([S.ball([0, 0, 0], [50, 27, 46])], { at: [92, -317, 124], turn: [-34, -18, 0], pair: true }), { blend: 6 }), // spiracles
            S.limb([[0, -230, 163], [0, -100, 154], [0, 40, 124], [0, 160, 100], [0, 280, 93]], [[7, 20, 7], [7, 20, 7], [7, 20, 7], [6, 20, 6], [5, 20, 5]], { blend: 8 }), // the line of the back
            S.cut(S.limb([[30, -384, 14], [27, -372, 10], [16, -366, 8], [0, -368, 7]], [[7, 10, 9], [7, 8, 9], [8, 8, 9], [8, 8, 9]], { pair: true }), { blend: 6 }), S.cut(S.ball([43, -398, 19], [12, 10, 12], { pair: true }), { blend: 4 })], // mouth and nostrils
    },
    eyes: { blend: 1, detail: 1, triangles: 700, shapes: [S.ball([64, -355, 141], [27, 27, 26], { pair: true })] },
    sting: { blend: 1.5, detail: .8, triangles: 420, shapes: [S.limb([[0, 268, 88], [1, 300, 96], [5, 335, 105], [10, 368, 115], [13, 386, 120]], [[7, 10, 6], [6, 10, 6], [5.4, 10, 5], [4, 8, 4], [2, 4, 2]]), S.limb([[5, 345, 104], [9, 350, 105]], [3, 1.6]), S.limb([[7, 358, 108], [11, 362, 109]], [3, 1.6])] },
}, { only: process.argv[2] ? process.argv.slice(2) : null });
