"""The owl, a great horned one, from its sheet, sculpted in 3D Builds (Shapes/owl.cjs): bl.sh Creatures_owl.py [Owl_1 …]. Made as Creatures_crow.py.

1: as on the sheet. 2: a heavy one with a broad head and long ears. 3: a slim one with short ears. All have the same picture (Assets/Materials/Creatures_Owl), in the sheet's own colors.
It stands with folded wings, as on the sheet; in the air the spread ones are there instead (BirdWing.py)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BirdWing import *
PIC = 'Creatures_Owl'; SCALE = .72; MOVE = (0, 0, 0)
at = lambda x, y, z: (-x * SCALE / 1000 + MOVE[0], -y * SCALE / 1000 + MOVE[1], z * SCALE / 1000 + MOVE[2]) # a place of the sculpture, in meters of the game's body: its left is -x
# Where its joints lie, on the sculpture: body, neck (3), left leg (3), right leg (3), tail (2), left wing (2), right wing (2)
leg = lambda m: [(m * 100, 40, 262), (m * 92, 54, 150), (m * 110, -12, 30)]; SPAN = 1.0; WRIST = .44; wing = lambda m: [(m * 140, -50, 590), (m * (140 + SPAN / SCALE * 1000 * WRIST), -50 - .09 * SPAN / SCALE * 1000, 590)]
JOINTS = [(0, 0, 500), (0, -70, 680), (0, -100, 745), (0, -125, 805), *leg(1), *leg(-1), (0, 300, 270), (0, 415, 160), *wing(1), *wing(-1)]
EYE, ACROSS = np.array((74, -235, 823.)), A(.848, .530, 0) # the lens of the eye on the sculpture, and which way it is wide
def owl(n):
    B = Body('bird', .006, 170 + n, own={i: at(*p) for i, p in enumerate(JOINTS)}, tucks=True); S = Shape(B, 'owl', SCALE, MOVE); S.near = .012; S.paper = (.94, .985); S.lit = .10; S.power = 7.; S.dense = {'skin side': 1.25, 'skin front': 1.7, 'eyes': 5., 'tufts': 1.2}
    neck = {'chain': [0, 1, 2, 3], 'soft': 1.}; side = lambda l, r: lambda p: np.where((p[:, 0] < 0)[:, None], B.weights(p, l), B.weights(p, r))
    # soft shapes that say what moves the skin
    B.egg(at(0, 40, 430), (.14, .17, .19), skin=0).egg(at(0, 240, 230), (.09, .12, .07), skin=0).tube([at(0, -60, 600), at(0, -90, 690), at(0, -120, 770), at(0, -140, 860)], [.14, .13, .12, .11], k=.03, skin=neck)
    for q, l in ((1, 4), (-1, 7)): B.tube([at(q * 100, 45, 270), at(q * 92, 40, 180)], [.06, .045], k=.02, skin=l)
    S.part('skin', 4700, None, keep=[(at(q * 90, -230, 815), .12, .95) for q in (1, -1)]); S.part('tufts', 460, None, 3); S.part('beak', 240, None, 3, rough=.35); S.part('eyes', 420, None, 3, rough=.30)
    S.part('wing', 1900, None, side(B.folded[0], B.folded[1])); S.part('tail', 760, None, {'chain': [10, 11], 'soft': 1.}); S.part('feet', 1500, None, side({'chain': [4, 5, 6], 'soft': .3}, {'chain': [7, 8, 9], 'soft': .3}), rough=.6); S.part('claws', 480, None, side(6, 9), rough=.3)
    S.views['top'].r = S.views['top'].r * .82 # that view is drawn too narrow for its length
    def allow(part, view, P):
        q = S.back(P); w = np.ones(len(P))
        if view == 'bottom' or part == 'eyes' or (view == 'top' and part not in ('skin', 'wing', 'tail')): return w * 0
        if view == 'front' and part != 'tail': w *= 1 - .97 * smooth(q[:, 1], 30, 150)
        if view == 'back': w *= 1 - .97 * smooth(-q[:, 1], 30, 170) * (q[:, 2] < 780)
        if view in ('left', 'right') and part == 'skin': d = np.hypot((np.abs(q[:, 0]) - 90) / 90, (q[:, 2] - 814) / 90); w *= 1 - .97 * (1 - smooth(d, .85, 1.05)) * (q[:, 1] < -120) # the discs of the face belong to the view from the front
        return w
    S.allow = allow; both = lambda a, b: [(at(m * a[0], *a[1:]), (m * b[0], b[1])) for m in (1, -1)]
    S.marks = {'front': [(at(0, -309, 706), (0, 702)), (at(0, -312, 797), (0, 797)), *both((74, -240, 823), (74, 826)), *both((152, -158, 815), (155, 820)), *both((93, -218, 888), (100, 889)), *both((97, -214, 741), (106, 742))]}; S.soft = 45.
    def mottled(u, v, size=78., seed=5):
        """The mottled feathers beside the nape, laid on in patches that run into each other: no seam, nothing repeats."""
        C, T = np.zeros((len(u), 3)), np.zeros(len(u)); i0, j0 = np.floor(u / size), np.floor(v / size); z = np.zeros(len(u), np.int64)
        for di in (-1, 0, 1, 2):
            for dj in (-1, 0, 1, 2):
                i, j = i0 + di, j0 + dj; r = [kit._h(i.astype(np.int64), j.astype(np.int64), z, seed + k) for k in range(4)]; a, b = u - (i + .5 * r[0]) * size, v - (j + .5 * r[1]) * size; w = np.exp(-((a * a + b * b) / (.62 * size) ** 2) * 2.2) ** 2; y, h = np.clip(-42 + 26 * (r[2] - .5) + a, -105, 22), np.clip(765 + 70 * (r[3] - .5) + b, 665, 880); C += ref.linear(S.views['left'].sample(np.stack([0 * y, y, h], 1), core=2)[0]) * w[:, None]; T += w
        return C / np.maximum(T, 1e-9)[:, None]
    def other(part, P, N, C, sure):
        if part == 'skin':
            q = S.back(P); h = 1 - smooth(sure, .15, .5) # what the folded wings hide
            if (h > 0).any(): C = C * (1 - h)[:, None] + mottled(q[:, 1] + .8 * np.abs(q[:, 0]), q[:, 2] - .3 * np.abs(q[:, 0])) * h[:, None]; sure = np.maximum(sure, h)
            # the discs of the face: the view from the front, also on the walls beside the eyeballs; never the eye itself
            x, z = np.abs(q[:, 0]) * 1.03, q[:, 2] + 1; x0 = np.abs(q[:, 0]) - 90; d = np.hypot(x0 / np.where(x0 < 0, 130, 88), (q[:, 2] - 814) / 102); k = (1 - smooth(d, .80, .98)) * (q[:, 1] < -100) * (N[:, 1] > -.7); a, b = x - 74, z - 826; r = np.hypot(a, b); f = np.maximum(r, 41.) / np.maximum(r, 1e-6)
            c = ref.linear(S.views['front'].sample(np.stack([74 + a * f, 0 * a - 250, 826 + b * f], 1), core=1)[0])
            a, b = q[:, 1] + 235, q[:, 2] - 821; r = np.hypot(a, b); f = np.maximum(r, 38.) / np.maximum(r, 1e-6); w = (smooth(N[:, 0], .60, .85) * (np.abs(q[:, 0]) < 62))[:, None]; c = c * (1 - w) + w * ref.linear(S.views['left'].sample(np.stack([0 * a, np.minimum(-235 + a * f, -262), 821 + b * f], 1), core=1)[0]) # the walls beside the beak: the view from the side
            C = C * (1 - k)[:, None] + c * k[:, None]; e = np.stack([np.abs(q[:, 0]), q[:, 1], q[:, 2]], 1) - EYE; lid = (smooth(-np.hypot(e @ ACROSS * .92, e[:, 2]), -37, -34) * (e @ A(.530, -.848, 0) > -7))[:, None]; return C * (1 - lid) + np.array((.012, .010, .009)) * lid, np.maximum(sure, k)
        if part == 'tail': # its bars as seen from behind, on under the wings as well: down from the tips, there and back
            q = S.back(P); s = np.maximum(q[:, 2] - 46, 0); s = 74 - np.abs(74 - np.mod(s, 148)); return ref.linear(S.views['back'].sample(np.stack([np.clip(q[:, 0], -128, 128), 0 * s, 46 + s], 1), core=2)[0]) * np.where(N[:, 2] < -.15, .62, 1.)[:, None], np.ones(len(P))
        if part != 'eyes': return C, sure
        # the eye of the sheet, painted on the lens: a black pupil, a wide yellow ring, a thin dark rim, a small light
        q = S.back(P); q[:, 0] = np.abs(q[:, 0]); a, b = (q - EYE) @ ACROSS / 36.5, (q - EYE)[:, 2] / 34; g = np.hypot(a, b); ring = np.stack([np.interp(g, [.45, .60, .80, .95], c) for c in ((.60, .80, .84, .55), (.36, .56, .58, .30), (.035, .05, .06, .02))], 1) * (1 + .045 * np.sin(np.arctan2(b, a) * 34) * smooth(g, .45, .6))[:, None] * (1 - .5 * smooth(b, .30, .85))[:, None]
        dark = (np.maximum(1 - smooth(g, .43, .48), smooth(g, .84, .90)))[:, None]; spot = (1 - smooth(np.hypot(a + .12, b - .24), .07, .11))[:, None]; C = ring * (1 - dark) + np.array((.006, .006, .007)) * dark; return C * (1 - spot) + .8 * spot, np.ones(len(P))
    S.other = other
    q = patch(S, 'left', [(150, 400), (400, 262), (380, 224), (130, 350)]); c = patch(S, 'left', [(-150, 600), (260, 440), (210, 340), (-130, 440)])
    Q = quills(q, .06, rib=.30, bars=(5.2, .52)); C_ = coverts(c, edge=((.30, .25, .19), .22)); buff = lambda a, b: np.array((.40, .30, .205)) * (.92 + .08 * np.sin(7 * a + 11 * b))[:, None]; below = lambda t, s, k, q: (C_(t, s, k, q) * .35 + np.array((.40, .32, .23)) * .7) * (1 - .45 * smooth(np.sin((t * 1.6 + .1 * q) * math.tau), .3, .7))[:, None]
    W = Wing(S, at(-140, -50, 590), SPAN, .40, WRIST, primaries=10, secondaries=11, long=.42, wide=.112, fingers=.22, sweep=.09, quill=Q, covert=C_, quill_under=quills(buff, .05, rib=.2, bars=(5.2, .74)), covert_under=below, seed=6, thick=.040); W.put()
    S.bake(PIC, crisp=.25, even=False) if n == 1 else S.reuse(PIC)
    if n > 1: S.bend(BUILD[n], [x for x in S.order if not x.startswith('spread')])
    S.put(); B.finish('Creatures/Owl_%d' % n, reach=.12, floor=.5)
HEAD = np.array(at(0, -140, 800)); EAR = np.array(at(105, -200, 905)) * (-1, 1, 1)
def ears(P, k, out):
    """Ears k times as long, that lean further out."""
    P = P.copy(); m = np.where(P[:, 0] < 0, -1., 1.); q = P * np.stack([m, 0 * m + 1, 0 * m + 1], 1); up = np.maximum(q[:, 2] - EAR[2], 0) * smooth(q[:, 0], .040, .066); P[:, 2] += up * (k - 1); P[:, 0] += m * up * out; return P
def heavy(P): P = ears(P, 1.45, .25); body = smooth(P[:, 2], .16, .30); P[:, 0] *= 1 + .09 * body; d = np.linalg.norm((P - HEAD) * (1, 1, .8), axis=1)[:, None]; return P + (P - HEAD) * (.09, .05, .03) * (1 - smooth(d, .13, .26))
def slim(P): P = ears(P, .60, -.12); body = smooth(P[:, 2], .15, .28); P[:, 0] *= 1 - .11 * body; P[:, 2] += .05 * smooth(P[:, 2], .24, .50) * (1 - .0 * body); P[:, 1] -= .02 * smooth(-P[:, 1], .16, .36); return P
BUILD = {2: heavy, 3: slim}
if __name__ == '__main__':
    if ARGS and ARGS[0] == 'compare': compare('owl', ['Creatures/Owl_%s' % a for a in (ARGS[2:] or ['1'])], ARGS[1], SCALE, MOVE, hide=(12, 13, 14, 15))
    else:
        for n in (1, 2, 3):
            if not ARGS or 'Owl_%d' % n in ARGS: owl(n)
