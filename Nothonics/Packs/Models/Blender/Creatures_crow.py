"""The crow, from its sheet, sculpted in 3D Builds (Shapes/crow.cjs): bl.sh Creatures_crow.py [Crow_1 …]. The pattern for the other birds.

1: as on the sheet. 2: a raven's build: larger beak, shaggy throat, heavier. 3: a slim young one. All have the same picture (Assets/Materials/Creatures_Crow), in the sheet's own colors.
It stands with folded wings, as on the sheet; in the air the spread ones are there instead (BirdWing.py)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BirdWing import *
PIC = 'Creatures_Crow'; SCALE = .70; MOVE = (0, 0, 0)
at = lambda x, y, z: (-x * SCALE / 1000 + MOVE[0], -y * SCALE / 1000 + MOVE[1], z * SCALE / 1000 + MOVE[2]) # a place of the sculpture, in meters of the game's body: its left is -x
# Where its joints lie, on the sculpture: body, neck (3), left leg (3), right leg (3), tail (2), left wing (2), right wing (2)
leg = lambda m: [(m * 100, 60, 335), (m * 120, 122, 195), (m * 148, 8, 26)]; SPAN = .98; WRIST = .42; wing = lambda m: [(m * 128, -50, 640), (m * (128 + SPAN / SCALE * 1000 * WRIST), -50 - .10 * SPAN / SCALE * 1000, 640)]
JOINTS = [(0, 0, 545), (0, -130, 720), (0, -185, 800), (0, -235, 875), *leg(1), *leg(-1), (0, 380, 335), (0, 610, 250), *wing(1), *wing(-1)]
def spread(S, **more):
    """The spread wings, and how they are painted."""
    q = patch(S, 'left', [(250, 408), (610, 300), (590, 268), (230, 372)]); c = patch(S, 'left', [(-130, 640), (420, 470), (400, 370), (-60, 520)])
    Q = quills(q, .07, rib=.30); C_ = coverts(c, edge=((.05, .056, .068), .25)); down = lambda f, k: lambda *a: f(*a) * k
    Wing(S, at(-128, -50, 640), SPAN, .36, WRIST, primaries=10, secondaries=10, long=.46, wide=.095, fingers=.75, sweep=.10, quill=Q, covert=C_, quill_under=down(Q, .8), covert_under=down(C_, .6), seed=4, thick=.034, taper=1.).put(**more)
def crow(n):
    B = Body('bird', .006, 70 + n, own={i: at(*p) for i, p in enumerate(JOINTS)}, tucks=True); S = Shape(B, 'crow', SCALE, MOVE); S.near = .012; S.paper = (.42, .56); S.lit = .12; S.power = 7.
    neck = {'chain': [0, 1, 2, 3], 'soft': 1.}; side = lambda l, r: lambda p: np.where((p[:, 0] < 0)[:, None], B.weights(p, l), B.weights(p, r)); m = SCALE / 1000
    # soft shapes that say what moves the skin
    B.egg(at(0, 60, 520), (.14, .20, .16), skin=0).egg(at(0, 300, 380), (.09, .16, .08), skin=0).tube([at(0, -60, 620), at(0, -150, 760), at(0, -215, 860), at(0, -300, 890)], [.13, .10, .08, .06], k=.03, skin=neck)
    for q, l in ((1, (4, 5, 6)), (-1, (7, 8, 9))): B.tube([at(q * 96, 60, 350), at(q * 114, 122, 230)], [.055, .03], k=.02, skin=l[0])
    S.part('skin', 5000, None, keep=[(at(0, -290, 890), .11, .9)]); S.part('beak', 420, None, 3, rough=.4); S.part('eyes', 160, None, 3, rough=.12); S.part('wing', 2000, None, side(B.folded[0], B.folded[1]), keep=[(at(q * 40, 700, 280), .10, .6) for q in (1, -1)])
    S.part('tail', 620, None, {'chain': [10, 11], 'soft': 1.}); S.part('feet', 1500, None, side({'chain': [4, 5, 6], 'soft': .3}, {'chain': [7, 8, 9], 'soft': .3}), rough=.5); S.part('claws', 420, None, side(6, 9), rough=.35)
    S.allow = lambda part, view, P: np.where(view in ('bottom',), 0., 1.) * (1. if view != 'top' or part in ('skin', 'wing', 'tail') else 0.) * np.ones(len(P)) * (1 - .97 * (view == 'front') * smooth(P[:, 1], -.02, -.10)) * (1 - .97 * (view == 'back') * smooth(P[:, 1], .02, .12) * (P[:, 2] < .78 * SCALE))
    S.marks = {'front': [(at(-78, -300, 918), (-70, 912)), (at(0, -534, 861), (0, 855)), (at(-78 * -1, -300, 918), (70, 912))]}
    spread(S)
    S.bake(PIC, crisp=.3, even=False) if n == 1 else S.reuse(PIC)
    if n > 1: S.bend(BUILD[n], [x for x in S.order if not x.startswith('spread')])
    S.put(); B.finish('Creatures/Crow_%d' % n, reach=.12, floor=.5)
HEAD = np.array(at(0, -250, 900))
def raven(P):
    P = P.copy(); d = np.linalg.norm(P - HEAD, axis=1); beak = smooth(P[:, 1], at(0, -330, 0)[1], at(0, -400, 0)[1]) * (P[:, 2] > .5); P[:, 1] += .06 * beak * (P[:, 1] - at(0, -330, 0)[1]) / .14; P[:, 2] = np.where(beak > 0, HEAD[2] - .02 + (P[:, 2] - HEAD[2] + .02) * (1 + .19 * beak), P[:, 2])
    th = np.exp(-(((P - at(0, -300, 770)) / (.09, .06, .07)) ** 2).sum(1)); P[:, 1] += .028 * th; P[:, 2] -= .010 * th; body = smooth(P[:, 2], .22, .36); P[:, 0] *= 1 + .08 * body * (d > .1); return P
def young(P): P = P.copy(); body = smooth(P[:, 2], .20, .34); P[:, 0] *= 1 - .09 * body; d = np.linalg.norm(P - HEAD, axis=1)[:, None]; k = 1 - smooth(d, .08, .20); P = P + (P - HEAD) * .05 * k; P[:, 1] -= .03 * smooth(-P[:, 1], .24, .55); return P
BUILD = {2: raven, 3: young}
if __name__ == '__main__':
    if ARGS and ARGS[0] == 'compare': compare('crow', ['Creatures/Crow_%s' % a for a in (ARGS[2:] or ['1'])], ARGS[1], SCALE, MOVE, hide=(12, 13, 14, 15))
    else:
        for n in (1, 2, 3):
            if not ARGS or 'Crow_%d' % n in ARGS: crow(n)
