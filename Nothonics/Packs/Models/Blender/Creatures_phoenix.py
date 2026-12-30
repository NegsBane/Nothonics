"""The phoenix, from its sheet, sculpted in 3D Builds (Shapes/phoenix.cjs), in the way of the crow (Creatures_crow.py): bl.sh Creatures_phoenix.py [Phoenix_1 …]

1: as on the sheet. 2: an old one: a higher crest, a longer tail, heavier. 3: a slender young one with a small crest. All have the same picture (Assets/Materials/Creatures_Phoenix), in the sheet's own
colors; what is golden in it glows a little (Emissive.jpg). It stands with folded wings, as on the sheet; in the air the spread ones are there instead (BirdWing.py)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BirdWing import *
PIC = 'Creatures_Phoenix'; SCALE = .76; MOVE = (0, -.063, 0); MM = SCALE / 1000
at = lambda x, y, z: (-x * MM + MOVE[0], -y * MM + MOVE[1], z * MM + MOVE[2]) # a place of the sculpture, in meters of the game's body: its left is -x
# Where its joints lie, on the sculpture: body, neck (3), left leg (3), right leg (3), tail (2), left wing (2), right wing (2)
leg = lambda m: [(m * 80, -62, 335), (m * 93, -24, 165), (m * 100, -84, 28)]; SPAN = 1.12; WRIST = .42; wing = lambda m: [(m * 122, -140, 560), (m * (122 + SPAN / MM * WRIST), -140 - .10 * SPAN / MM, 560)]
JOINTS = [(0, -83, 480), (0, -235, 650), (0, -252, 745), (0, -285, 832), *leg(1), *leg(-1), (0, 200, 300), (0, 480, 190), *wing(1), *wing(-1)]
RED, ORANGE, GOLD = [np.array(q) for q in ((.40, .030, .014), (.78, .17, .022), (.93, .43, .07))]
def fire(t): t = np.clip(np.asarray(t, float), 0, 1)[..., None]; return np.where(t < .5, RED + (ORANGE - RED) * t * 2, ORANGE + (GOLD - ORANGE) * (t * 2 - 1))
def quill(under=False):
    """A flight feather: red at its root, orange, golden at its tip and along its rims, with a darker rib and fine barbs."""
    def f(t, s, k, q): g = np.sin((t * 24 - np.abs(s) * 5 + q * 9) * math.tau) * .5 + np.sin((t * 57 - np.abs(s) * 11 + q * 3) * math.tau) * .5; c = fire(smooth(t, .42, 1.04) * .92 + .22 * smooth(np.abs(s), .5, 1.) * smooth(t, .2, .7) - .06 + .10 * q); return c * ((1 + .10 * g * smooth(np.abs(s), .05, .25)) * (1 - .42 * np.exp(-(s / .07) ** 2) * (1 - .6 * t)) * (.80 + .25 * smooth(t, .1, .6)) * (.78 if under else 1.))[:, None]
    return f
def glow(part, P, c):
    """Light of its own where the sheet is golden: soft, so that the day shows the sheet's colors."""
    if part in ('beak', 'feet', 'claws'): return np.zeros_like(c)
    gold = smooth(c[:, 1] / np.maximum(c[:, 0], 1e-4), .16, .46) * smooth(c[:, 0], .25, .75); return c * (gold * (.28 if part != 'eyes' else .22) + .035)[:, None]
def phoenix(n):
    B = Body('bird', .006, 170 + n, own={i: at(*p) for i, p in enumerate(JOINTS)}, tucks=True); S = Shape(B, 'phoenix', SCALE, MOVE); S.near = .03; S.paper = (.80, .92); S.lit = .10; S.power = 6.
    neck = {'chain': [0, 1, 2, 3], 'soft': 1.}; side = lambda l, r: lambda p: np.where((p[:, 0] < 0)[:, None], B.weights(p, l), B.weights(p, r))
    B.egg(at(0, -90, 470), (.12, .19, .15), skin=0).egg(at(0, 170, 340), (.08, .15, .08), skin=0).tube([at(0, -190, 570), at(0, -240, 670), at(0, -258, 765), at(0, -300, 838), at(0, -380, 830)], [.11, .08, .07, .06, .045], k=.03, skin=neck)
    for q, l in ((1, 4), (-1, 7)): B.tube([at(q * 80, -66, 340), at(q * 92, -30, 200)], [.055, .035], k=.02, skin=l)
    S.part('skin', 4300, None, keep=[(at(0, -340, 840), .10, .9)]); S.part('crest', 1300, None, 3); S.part('beak', 520, None, 3, rough=.4); S.part('eyes', 160, None, 3, rough=.12); S.part('wing', 1800, None, side(B.folded[0], B.folded[1]))
    S.part('tail', 1000, None, {'chain': [10, 11], 'soft': 1.}); S.part('feet', 1200, None, side({'chain': [4, 5, 6], 'soft': .3}, {'chain': [7, 8, 9], 'soft': .3}), rough=.5); S.part('claws', 420, None, side(6, 9), rough=.35)
    def allow(part, view, P):
        one = np.ones(len(P))
        if view == 'bottom': return one * (part == 'tail')
        if view == 'top': return one * (part in ('skin', 'wing', 'tail')) * np.where(P[:, 2] > at(0, 0, 720)[2], .0, 1.) # the head is seen better from the side
        if view == 'front': return one * (part != 'tail') * (1 - .97 * smooth(-P[:, 1], .05, .13))
        if view == 'back': return one * np.where(part in ('feet', 'claws', 'tail'), 0., 1.) * (1 - .97 * smooth(P[:, 1], .0, .10) * (P[:, 2] < at(0, 0, 700)[2]))
        return one
    S.allow = allow
    def other(part, P, N, C, a):
        if part in ('beak', 'claws', 'eyes', 'feet'): return C, a
        m = C.max(1); pale = smooth(C[:, 2] / np.maximum(m, 1e-4), .20, .32) * smooth(m, .22, .36); a = a * (1 - pale) # paper that shines through at the edges: nothing in its feathers is pale without being golden
        if part == 'skin': k = (1 - a) * smooth(np.maximum(-N[:, 2], -N[:, 0]), .3, .6); C = C * (1 - k)[:, None] + np.array((.19, .022, .012)) * (.85 + .3 * noise(P * 45, 3))[:, None] * k[:, None]; a = np.maximum(a, k) # below and between the legs nobody sees it on the sheet
        return C, a
    def clean(part, P, N, C, a): # the crest has thin blades, where ink and paper of the sheet's outline came through as grey flecks: they get the red and gold of a blade, by its height
        C, a = other(part, P, N, C, a)
        if part == 'crest':
            m = C.max(1); grey = 1 - smooth((m - C.min(1)) / np.maximum(m, 1e-4), .62, .80); up = smooth(np.linalg.norm(P - np.array(at(0, -230, 900)), axis=1), .05, .16)[:, None]; blade = np.array((.52, .055, .012)) * (1 - up) + np.array((.86, .26, .035)) * up; C = C * (1 - grey)[:, None] + blade * grey[:, None]; a = np.maximum(a, grey)
        return C, a
    S.other = clean
    S.marks = {'front': [(at(m * 38, -354, 833), (m * 42, 818)) for m in (1, -1)] + [(at(m * 54, -340, 795), (m * 48, 779)) for m in (1, -1)] + [(at(0, -451, 751), (0, 729)), (at(0, -400, 836), (0, 825))]}; S.soft = 45.
    W = Wing(S, at(-122, -140, 560), SPAN, .42, WRIST, primaries=10, secondaries=11, long=.44, wide=.092, fingers=.8, sweep=.10, quill=quill(), quill_under=quill(True), covert=coverts(patch(S, 'left', [(-225, 575), (120, 480), (90, 395), (-215, 440)]), edge=(ORANGE * .5 + GOLD * .5, .60)),
             covert_under=coverts(lambda a, b: fire(.28 + .35 * b), edge=(GOLD, .35)), rows=(.64, .48, .33, .19), seed=4, thick=.036, dense=.75, point=.09); W.put(segments=7)
    S.bake(PIC, crisp=.2, even=False, glow=glow) if n == 1 else S.reuse(PIC)
    if n > 1: S.bend(BUILD[n][0], [x for x in S.order if x != 'tail' and not x.startswith('spread')]); S.bend(BUILD[n][1], ['tail'])
    S.put(); B.finish('Creatures/Phoenix_%d' % n, reach=.12, floor=.5)
HEAD, CROWN = np.array(at(0, -290, 838)), np.array(at(0, -290, 885))
def crest(P, k): # what rises behind and above the crown, k times as long
    d = P - CROWN; w = smooth(d @ np.array((0, -.6, .8)), .0, .05) * (np.linalg.norm(d, axis=1) < .20) * (P[:, 2] > HEAD[2] - .02); return P + (d * (1.05, 1., 1.)) * ((k - 1) * w)[:, None]
def tail(k, wide, lift): # how long and wide it is, and how much its end rises
    def f(P): P = P.copy(); b = np.maximum(at(0, 215, 0)[1] - P[:, 1], 0); P[:, 1] -= b * (k - 1); P[:, 2] += b * (k - 1) * .30 + lift * b ** 2; P[:, 0] *= 1 + (wide - 1) * smooth(b, 0, .25); return P
    return f
def broad(k): return lambda P: P * np.stack([1 + (k - 1) * smooth(P[:, 2], .16, .30) * (1 - smooth(P[:, 2], .50, .62)), np.ones(len(P)), np.ones(len(P))], 1)
def old(P): return broad(1.09)(crest(P, 1.42))
def young(P): return broad(.90)(crest(P, .66))
BUILD = {2: (old, tail(1.42, 1.30, .10)), 3: (young, tail(.76, .82, 0.))}
if __name__ == '__main__':
    if ARGS and ARGS[0] == 'compare': compare('phoenix', ['Creatures/Phoenix_%s' % a for a in (ARGS[2:] or ['1'])], ARGS[1], SCALE, MOVE, hide=(12, 13, 14, 15))
    else:
        for n in (1, 2, 3):
            if not ARGS or 'Phoenix_%d' % n in ARGS: phoenix(n)
