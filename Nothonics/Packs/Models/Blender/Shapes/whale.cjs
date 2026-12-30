// whale: sculpted after its sheet (CreatureShape.py grid whale). 1000 mm long, looks along -y, its left is +x; the side view's lowest point (the tip of a flipper) lies on z = 0.
//   CAD=<the script that starts the modeling program> SHAPES=<a folder for the pieces> node Shapes/whale.cjs; bash bl.sh CreatureShape.py pack whale <that folder>/whale
const S = require('../Sculpt.cjs'), path = require('path'), out = path.join(process.env.SHAPES || path.join(require('os').tmpdir(), 'shapes'), 'whale'), two = (blend, more) => ({ pair: true, blend, ...more });
// the body as the side and top views have it: y, upper edge, lower edge, half its width. Fin, flippers and flukes come after it
const BODY = [[-479, 172, 128, 24], [-454, 182, 116, 38], [-409, 194, 103, 54], [-364, 205, 91, 67], [-316, 219, 78, 80], [-271, 228, 65, 92], [-227, 236, 57, 98], [-182, 246, 55, 101], [-114, 254, 56, 102], [-69, 257, 57, 101], [-24, 258, 60, 99], [24, 256, 67, 93], [69, 253, 77, 84], [114, 249, 86, 74], [159, 243, 93, 63], [204, 234, 100, 53], [249, 221, 104, 44], [294, 206, 103, 35], [341, 187, 103, 27], [380, 164, 106, 20], [415, 144, 112, 13]];
const trunk = S.limb(BODY.map(([y, a, b]) => [0, y, (a + b) / 2]), BODY.map(([y, a, b, w], i) => [w * 2, i ? 34 : 30, a - b]));
// a flipper along its own length (u from the shoulder), lying in a plane that falls outward: middle, chord, thickness
const FLIPPER = [[-28, -164, 74, 34], [0, -162, 74, 29], [30, -145, 75, 22], [62, -129, 74, 18], [95, -118, 68, 15], [130, -99, 58, 12], [160, -76, 46, 9], [179, -58, 30, 7]];
const flipper = S.group([S.limb(FLIPPER.map(([u, y]) => [u, y, 0]), FLIPPER.map(([u, y, c, t]) => [18, c, t]))], { at: [99, 0, 128], turn: [0, 42, 0], ...two(16) });
// one side of the flukes: leading edge to the tip and back along the hollow rear edge
const FLUKE = [[0, 372], [24, 376], [58, 399], [98, 430], [128, 458], [149, 482], [156, 508], [142, 509], [122, 494], [96, 486], [62, 483], [30, 476], [8, 464], [0, 460]].map(([x, y]) => [x, y - 420]);
const flukes = S.group([S.plate(FLUKE, 11, 'xy', { round: '11 mm' }), S.limb([[0, -40, 0], [50, 0, 0], [105, 38, 0]], [[30, 60, 22], [34, 52, 15], [30, 34, 9]], { blend: 12 })], { at: [0, 420, 117], turn: [-17, 3, 0], ...two(18) });
const fin = S.plate([[96, 236], [118, 250], [142, 254], [166, 261], [183, 266], [190, 263], [186, 253], [184, 244], [192, 234], [204, 224]], 13, 'yz', { round: '10 mm', blend: 14 });
S.build(out, {
    skin: {
        blend: 20, detail: 3, triangles: 42000, shapes: [trunk, fin, flipper, flukes,
            // the ridge along the snout and the guard before the blowhole
            S.limb([[0, -478, 168], [0, -450, 182], [0, -400, 197], [0, -345, 212], [0, -312, 222]], [[5, 14, 8], [7, 20, 9], [9, 20, 10], [14, 24, 12], [26, 24, 14]], { blend: 16 }), S.limb([[13, -314, 220], [13, -294, 223], [11, -268, 224]], [[14, 24, 14], [13, 22, 13], [8, 18, 8]], two(18)),
            S.cut(S.limb([[0, -300, 231], [6, -282, 231]], [[5, 10, 12], [6, 12, 10]], { pair: true }), { blend: 5 }),
            // the lower lip stands out beyond the upper jaw and rises to the eye
            S.limb([[6, -489, 152], [26, -474, 156], [42, -440, 158], [56, -390, 161], [68, -345, 163], [77, -315, 157], [87, -292, 143]], [[14, 12, 22], [16, 16, 20], [18, 22, 20], [18, 24, 22], [16, 24, 22], [14, 22, 24], [10, 20, 24]], two(12)),
            // brow and lid of the eye
            S.limb([[88, -294, 163], [93, -276, 168], [96, -256, 163]], [[14, 18, 12], [14, 18, 11], [10, 16, 9]], two(9)), S.limb([[91, -290, 149], [95, -275, 146], [97, -259, 150]], [[10, 14, 7], [10, 14, 7], [8, 12, 6]], two(7)), S.cut(S.ball([102, -275, 156], [14, 20, 13], { pair: true }), { blend: 4 })],
    },
    eyes: { blend: 1, detail: 1, triangles: 500, shapes: [S.ball([92, -275, 156], [17, 17, 15], { pair: true })] },
}, { mouths: [{ line: [[-261, 135], [-272, 139], [-284, 150], [-296, 163], [-312, 171], [-334, 174], [-385, 171], [-440, 167], [-520, 163]], thick: 2.4, wide: 300 }], only: process.argv[2] ? process.argv.slice(2) : null });
