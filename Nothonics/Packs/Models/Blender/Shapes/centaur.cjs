// The horse's part of the centaur: the horse's own body and legs (horse/sculpt.cjs, its places), with a waist where the neck would begin
// node Shapes/centaur.cjs <an empty folder>; bl.sh BeastShape.py pack centaur <that folder>
const S = require('../Sculpt.cjs'); const { limb } = S; const { at, trunk, shoulder, fore, hind, hoof } = require('./horse.cjs');
S.build(process.argv[2], {
    skin: { shapes: [...trunk, ...shoulder, ...fore, ...hind, limb([at(0, .470, .620), at(0, .440, .700), at(0, .430, .765), at(0, .428, .835)], [[330, 380, 300], [330, 330, 240], [296, 262, 160], [280, 236, 120]], { blend: 90 })], detail: 6, triangles: 40000 },
    hooves: { shapes: [...hoof(.4425, 126), ...hoof(1.087, 122)], detail: 3, triangles: 640 } });
