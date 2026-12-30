// The antlers of the peryton after peryton.jpg (its body is the stag's, on its own places). (u, v): the sheet's LEFT view
// node Shapes/peryton.cjs <an empty folder>; bl.sh BeastShape.py pack perytonhorns <that folder>; bl.sh AnimalsDeer.py shape
const S = require('../Sculpt.cjs'); const { limb } = S; const H = 2050, C = .578;
const tine = (p, d) => limb(p.map(([x, u, v]) => [x, (u - C) * H, v * H]), d, { pair: true, blend: 9 });
S.build(process.argv[2], { horns: { detail: 4, triangles: 1700, shapes: [
    tine([[60, .156, .764], [82, .159, .778], [112, .167, .799], [168, .196, .823], [250, .226, .846], [325, .242, .878], [362, .250, .912], [388, .254, .955], [398, .248, 1.0]], [44, 47, 45, 42, 40, 38, 31, 22, 8]), limb([[56, (.155 - C) * H, .764 * H], [66, (.156 - C) * H, .772 * H]], [[58, 58, 24], [60, 60, 26]], { pair: true, blend: 5 }),
    tine([[104, .165, .802], [122, .130, .824], [134, .101, .840], [136, .085, .862], [130, .082, .887]], [33, 28, 24, 19, 7]), tine([[136, .178, .812], [166, .153, .845], [181, .137, .872], [178, .129, .903]], [30, 24, 18, 7]),
    tine([[300, .237, .868], [398, .212, .888], [440, .190, .918], [450, .173, .953]], [32, 26, 20, 7]), tine([[350, .249, .895], [334, .272, .915], [305, .285, .945], [284, .287, .980]], [31, 25, 18, 7]),
] } });
