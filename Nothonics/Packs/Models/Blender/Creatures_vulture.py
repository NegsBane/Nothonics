"""The vulture, from its sheet, sculpted in 3D Builds (Shapes/vulture.cjs): bl.sh Creatures_vulture.py [Vulture_1 …]. The crow's pattern (Creatures_crow.py).

1: as on the sheet. 2: a large heavy one: a stout neck, a deep beak, a great ruff. 3: a lean one: a thin longer neck, a small head, a slim body. All have the same picture (Assets/Materials/Creatures_Vulture), in the sheet's own colors.
It stands with folded wings, as on the sheet; in the air the spread ones are there instead (BirdWing.py)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BirdWing import *
PIC = 'Creatures_Vulture'; SCALE = .78; MOVE = (0, 0, 0)
at = lambda x, y, z: (-x * SCALE / 1000 + MOVE[0], -y * SCALE / 1000 + MOVE[1], z * SCALE / 1000 + MOVE[2]) # a place of the sculpture, in meters of the game's body: its left is -x
# Where its joints lie, on the sculpture: body, neck (3, along its bend: its foot in the ruff, its middle, the skull), left leg (3), right leg (3), tail (2), left wing (2), right wing (2)
leg = lambda m: [(m * 114, 120, 350), (m * 119, 142, 170), (m * 116, 96, 30)]; SPAN = 1.22; WRIST = .44; U = 1000 / SCALE; wing = lambda m: [(m * 150, -40, 660), (m * (150 + SPAN * U * WRIST), -40 - .09 * SPAN * U, 660)]
JOINTS = [(0, 0, 540), (0, -150, 660), (0, -222, 765), (0, -238, 878), *leg(1), *leg(-1), (0, 440, 290), (0, 600, 170), *wing(1), *wing(-1)]
def vulture(n):
    B = Body('bird', .006, 80 + n, own={i: at(*p) for i, p in enumerate(JOINTS)}, tucks=True); S = Shape(B, 'vulture', SCALE, MOVE); S.near = .012; S.lit = .15; S.power = 7.; dark = (.60, .74); S.paper = dict(wing=dark, tail=dark, feet=(.74, .86), claws=(.5, .62), beak=(.88, .95), skin=(.88, .95))
    side = lambda l, r: lambda p: np.where((p[:, 0] < 0)[:, None], B.weights(p, l), B.weights(p, r)); neck = {'chain': [0, 1, 2, 3], 'soft': 1.}
    # soft shapes that say what moves the skin
    B.egg(at(0, 80, 540), (.16, .22, .18), skin=0).egg(at(0, 320, 380), (.11, .17, .10), skin=0).tube([at(0, -60, 640), at(0, -160, 670), at(0, -210, 720), at(0, -224, 800), at(0, -238, 880), at(0, -330, 895)], [.12, .062, .050, .048, .060, .045], k=.02, skin=neck)
    for q, l in ((1, 4), (-1, 7)): B.tube([at(q * 114, 140, 380), at(q * 124, 165, 200)], [.065, .035], k=.02, skin=l)
    S.part('skin', 4300, None, keep=[(at(0, -290, 890), .13, .95), (at(0, -210, 740), .11, .7)]); S.part('ruff', 1950, None, lambda p: B.weights(p, {'chain': [0, 1], 'soft': 1.}) * .75 + B.weights(p, 0) * .25); S.part('beak', 460, None, 3, rough=.4); S.part('eyes', 140, None, 3, rough=.12)
    S.part('wing', 1600, None, side(B.folded[0], B.folded[1]), keep=[(at(q * 215, -70, 640), .13, .6) for q in (1, -1)] + [(at(q * 50, 660, 190), .09, .6) for q in (1, -1)]); S.part('tail', 520, None, {'chain': [10, 11], 'soft': 1.}); S.part('feet', 1150, None, side({'chain': [4, 5, 6], 'soft': .3}, {'chain': [7, 8, 9], 'soft': .3}), rough=.55); S.part('claws', 320, None, side(6, 9), rough=.35)
    def allow(part, view, P):
        x, y, z = (S.back(P)).T; w = np.ones(len(P))
        if view == 'bottom': return w * 0
        if view == 'top': return w * (part in ('skin', 'wing', 'tail', 'ruff')) * (1 - (part == 'skin') * (z > 770) * smooth(y, -330, -300))
        if view == 'front': return w * (part != 'tail') * (1 - .97 * smooth(y, 40, 160)) if part not in ('feet', 'claws') else w
        if view == 'back': return w * (1 - .97 * smooth(-y, 60, 170) * (z < 900)) if part not in ('feet', 'claws') else w
        return w
    S.allow = allow; breast = patch(S, 'front', [(-85, 490), (85, 490), (85, 330), (-85, 330)]); cream = np.array((.60, .52, .42))
    def other(part, P, N, C, sure):
        x, y, z = (S.back(P)).T; l = C.mean(1)
        if part == 'skin': # the flank under the folded wing, which the sheet hides: feathers of the breast
            k = (1 - smooth(sure, .1, .5)) * smooth(y, -170, -110) * smooth(780 - z, 0, 40); C = C * (1 - k)[:, None] + breast(y / 170 + .3, z / 160) * .8 * k[:, None]; sure = np.maximum(sure, k)
        if part == 'ruff': # down is cream all over; the side and the back views show wing and back through it
            k = (1 - smooth(l, .10, .26)) * smooth(z, 575, 640); g = .62 + .30 * noise(np.stack([x, y, z], 1) / 9., 3) * .5 + .28 * smooth(z, 640, 820); C = C * (1 - k)[:, None] + cream * (g * k)[:, None]; sure = np.maximum(sure, k)
        if part == 'claws': C = np.array((.030, .030, .034)) * (.8 + .5 * smooth(N[:, 2], .2, .9))[:, None]; sure = np.ones(len(P))
        if part == 'eyes': # dark, a brown ring around the pupil; the shine is the game's
            g = N @ unit_(np.array((1., .30, .04))); ring = smooth(g, .55, .68) * (1 - smooth(g, .86, .92)); C = np.array((.010, .008, .008)) + np.array((.13, .075, .045)) * ring[:, None]; sure = np.ones(len(P))
        if part == 'skin': k = (1 - smooth(l, .14, .28)) * smooth(z, 944, 958) * smooth(y, -372, -355); C = C * (1 - k)[:, None] + np.array((.56, .40, .40)) * k[:, None] # no specks of the brow's shadow on the bare crown
        if part == 'tail': k = np.maximum(1 - smooth(sure, .2, .6), smooth(-N[:, 2], .1, .4)); C = C * (1 - k)[:, None] + np.array((.036, .033, .030)) * (.8 + .4 * noise(np.stack([x / 5., y / 60., z / 60.], 1), 5))[:, None] * k[:, None]; sure = np.ones(len(P))
        return C, sure
    S.other = other
    S.marks = {'front': [(at(q * 53, -314, 929), (q * 50, 926)) for q in (1, -1)] + [(at(0, -460, 822), (0, 816)), (at(0, -410, 934), (0, 940)), (at(0, -262, 640), (0, 632))]}
    q = patch(S, 'left', [(150, 372), (560, 268), (520, 236), (130, 340)]); c = patch(S, 'left', [(-110, 690), (300, 610), (330, 500), (-40, 500)]); Q = quills(q, .07, rib=.30); C_ = coverts(c, edge=((.36, .28, .22), .42)); down = lambda f, k: lambda *a: f(*a) * k
    W = Wing(S, at(-150, -40, 660), SPAN, .44, WRIST, primaries=10, secondaries=13, long=.46, wide=.095, fingers=1., sweep=.09, quill=Q, covert=C_, quill_under=down(Q, .85), covert_under=down(C_, .55), seed=6, thick=.040, dense=.72, taper=.75); W.put(segments=5)
    S.bake(PIC, crisp=.25, even=False) if n == 1 else S.reuse(PIC)
    if n > 1: S.bend(BUILD[n], [x for x in S.order if not x.startswith('spread')])
    S.put(); B.finish('Creatures/Vulture_%d' % n, reach=.12, floor=.5)
BASE = np.array(at(0, -150, 660)); HEAD = np.array(at(0, -250, 900))
def old(P):
    P = P.copy(); d = np.linalg.norm(P - HEAD, axis=1); up = smooth(P[:, 2], BASE[2] + .02, BASE[2] + .10) * smooth(P[:, 1], .10, .14); P[:, 0] *= 1 + .16 * up * smooth(d, .05, .10); beak = smooth(P[:, 1], at(0, -350, 0)[1], at(0, -410, 0)[1]) * (P[:, 2] > .55); P[:, 2] = P[:, 2] + (P[:, 2] - HEAD[2] + .02) * .22 * beak; P[:, 1] += .018 * beak
    r = np.exp(-(((P - at(0, -120, 730)) / (.12, .06, .10)) ** 2).sum(1)) * (np.abs(P[:, 0]) > .02); P[:, 0] *= 1 + .16 * r; P[:, 2] += .012 * r * (P[:, 2] > at(0, 0, 760)[2]); body = smooth(P[:, 2], .20, .34) * (1 - up); P[:, 0] *= 1 + .07 * body; return P
def lean(P):
    P = P.copy(); up = smooth(P[:, 2], BASE[2] - .01, BASE[2] + .09) * smooth(P[:, 1], .11, .15); P[:, 2] += .035 * up; P[:, 1] += .012 * up; H = HEAD + (0, .012, .035); d = np.linalg.norm(P - H, axis=1)[:, None]; k = 1 - smooth(d, .10, .19); P = P + (P - H) * -.08 * k; body = smooth(P[:, 2], .20, .34) * (1 - up); P[:, 0] *= 1 - .10 * body - .12 * up * (1 - k[:, 0]); return P
BUILD = {2: old, 3: lean}
if __name__ == '__main__':
    if ARGS and ARGS[0] == 'compare': compare('vulture', ['Creatures/Vulture_%s' % a for a in (ARGS[2:] or ['1'])], ARGS[1], SCALE, MOVE, hide=(12, 13, 14, 15))
    else:
        for n in (1, 2, 3):
            if not ARGS or 'Vulture_%d' % n in ARGS: vulture(n)
