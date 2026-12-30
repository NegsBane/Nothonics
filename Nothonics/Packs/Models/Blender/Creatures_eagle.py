"""The bald eagle and the one with two heads, each from its sheet, sculpted in 3D Builds (Shapes/eagle.cjs, Shapes/eagletwoheaded.cjs): bl.sh Creatures_eagle.py [Eagle_1 EagleTwoHeaded …].
Made as the crow is (Creatures_crow.py). 1: as on the sheet. 2: an old heavy one with a large beak. 3: a slim young one with a long tail. Each kind has one picture, in the sheet's own colors.
    bl.sh Creatures_eagle.py compare Eagle out.png [1 2 3]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BirdWing import *
SCALE = .74; MOVE = (0, 0, 0); at = lambda x, y, z: (-x * SCALE / 1000, -y * SCALE / 1000, z * SCALE / 1000) # a place of the sculpture, in meters of the game's body: its left is -x
SPAN = 1.12; WRIST = .42; mm = 1000 / SCALE
class Kind:
    """What the two have different: heads: how far a head stands from the middle (0: one head), out and legs: how much further out wings and legs are than the eagle's."""
    def __init__(s, sheet, apart=0, out=0, legs=0, tris=(5300, 420, 160)):
        s.sheet, s.apart, s.out, s.legs, s.tris = sheet, apart, out, legs, tris; s.heads = 2 if apart else 1; k = 3 * s.heads
        neck = lambda x: [(x * .9, -120, 700), (x, -170, 800), (x, -220, 890)]; leg = lambda m: [(m * (110 + legs), 50, 330), (m * (114 + legs), 72, 170), (m * (113 + legs), 4, 36)]; s.shoulder = 146 + out; wing = lambda m: [(m * s.shoulder, -60, 620), (m * (s.shoulder + SPAN * mm * WRIST), -60 - .10 * SPAN * mm, 620)]
        s.joints = [(0, 0, 530), *(neck(0) if not apart else neck(apart) + neck(-apart)), *leg(1), *leg(-1), (0, 330, 292), (0, 510, 200), *wing(1), *wing(-1)]
        s.necks = [[1, 2, 3], [4, 5, 6]][:s.heads]; s.legs_ = [[1 + k, 2 + k, 3 + k], [4 + k, 5 + k, 6 + k]]; s.tail = [7 + k, 8 + k]; s.spread = tuple(range(9 + k, 13 + k))
KINDS = {'Eagle': Kind('eagle'), 'EagleTwoHeaded': Kind('eagletwoheaded', 130, 66, 16, (6500, 640, 280))}
def eagle(name, n):
    K = KINDS[name]; PIC = 'Creatures_' + name; B = Body('bird' if K.heads == 1 else 'bird2', .006, 70 + n, own={i: at(*p) for i, p in enumerate(K.joints)}, tucks=True); S = Shape(B, K.sheet, SCALE, MOVE); S.near = .012; S.lit = .15; S.power = 6.; S.dense = {'eyes': 5., 'tail': 1.3, 'beak': 1.5}; ax = K.apart * SCALE / 1000
    side = lambda l, r: lambda p: np.where((p[:, 0] < 0)[:, None], B.weights(p, l), B.weights(p, r)); heads = [K.apart, -K.apart][:K.heads]; at_head = K.necks[0][2] if K.heads == 1 else side(K.necks[0][2], K.necks[1][2])
    # soft shapes that say what moves the skin
    B.egg(at(0, 40, 510), (.17 if K.heads < 2 else .24, .21, .18), skin=0).egg(at(0, 300, 330), (.10, .16, .09), skin=0)
    for x, nk in zip(heads, K.necks): B.tube([at(x * .6, -40, 610), at(x, -140, 750), at(x, -195, 850), at(x, -290, 900)], [.13, .095, .085, .07], k=.03, skin={'chain': [0, *nk], 'soft': 1.})
    for q, l in zip((1, -1), K.legs_): B.tube([at(q * (108 + K.legs), 50, 340), at(q * (117 + K.legs), 76, 235), at(q * (116 + K.legs), 60, 150)], [.06, .05, .035], k=.02, skin={'chain': l, 'soft': .4})
    from_eye = lambda Q: np.min([np.linalg.norm((Q - (K.apart + m * 63, -292, 918)) * (1, 1, 1.15), axis=1) for m in ((1, -1) if K.apart else (1,))], 0)
    def within(P, N): # what of the folded wing lies in the body is never seen
        return np.array([(lambda h: (Vector(p) - h[0]).dot(h[1]) < -.016)(S.P['skin']['tree'].find_nearest(Vector(p))) for p in P])
    S.part('skin', K.tris[0], None, keep=[(at(x, -290, 890), .12, .9) for x in heads] + [(at(x, -170, 715), .15, .45) for x in heads], color=lambda P, N: 1 - .93 * (1 - smooth(from_eye(S.back(P * (np.where(P[:, 0] > 0, -1, 1)[:, None] * (1, 0, 0) + (0, 1, 1)))), 25, 30)) * smooth(N[:, 2], .12, .38)); S.part('beak', K.tris[1], None, at_head, rough=.4); S.part('eyes', K.tris[2], None, at_head, rough=.12)
    S.part('wing', 2750, None, side(B.folded[0], B.folded[1]), keep=[(at(q * 40, 620, 240), .10, .4) for q in (1, -1)] + [(at(q * (205 + K.out), -110, 560), .24, .72) for q in (1, -1)], cut=within); S.part('tail', 720, None, {'chain': K.tail, 'soft': 1.}); l, r = K.legs_
    S.part('feet', 1200, None, side({'chain': l, 'soft': .3}, {'chain': r, 'soft': .3}), rough=.5); S.part('claws', 340, None, side(l[2], r[2]), rough=.3)
    S.allow = lambda part, view, P: np.where(view == 'bottom', 0., 1.) * (1. if view != 'top' or part in ('skin', 'wing', 'tail') else 0.) * np.ones(len(P)) * (1 - .97 * (view == 'front') * smooth(P[:, 1], -.02, -.10)) * (1 - .97 * (view == 'back') * smooth(P[:, 1], .02, .12) * (P[:, 2] < .78 * SCALE)) * (1 - (view in ('front', 'back')) * smooth(P[:, 2], .915 * SCALE, .965 * SCALE))
    def other(part, P, N, C, sure):
        Q = S.back(P * (-1, 1, 1)) # the right half as the left one, on the sculpture
        seen = sure.copy()
        if K.heads > 1: # the inner side of a head stands behind the other head on the sheet: it is as the outer side
            m = (P[:, 0] < ax) & (P[:, 2] > at(0, 0, 745)[2]) & (P[:, 1] > at(0, -30, 0)[1]) if part in ('skin', 'beak', 'eyes') else np.zeros(len(P), bool)
            if m.any(): C[m], sure[m] = S.color(part, P[m] * (-1, 1, 1) + (2 * ax, 0, 0), N[m] * (-1, 1, 1))
        if part == 'eyes': return ball(P), np.ones(len(P))
        if part == 'tail': return fan(P, N), np.ones(len(P))
        # paper and white feathers that shine through at the edges of what is brown, yellow or black
        white = (P[:, 2] > at(0, 0, 640)[2]) | ((P[:, 1] < at(0, 235, 0)[1]) & (P[:, 2] < at(0, 0, 262)[2])) if part == 'skin' else np.zeros(len(P), bool); low = ref.stored(C.min(1)); sure = sure * (1 - (part == 'wing') * smooth(low, .24, .34) * (1 - smooth(ref.stored(C.max(1)) - low, .06, .11))); sure = sure * np.where(white, 1., 1 - smooth(low, *((.40, .54) if part in ('skin', 'wing') else (.56, .70))))
        if part == 'skin': # what the wings hide on the sheet: the feathers of the breast go on there
            k = (1 - sure) * ~white; C = mix_(C, breast(Q[:, 1] / 150, (Q[:, 2] + Q[:, 0]) / 170), k); sure = np.maximum(sure, k); r = from_eye(Q)
            if d: # between the heads: white down to the rim of the neck feathers (collar in Shapes/eagle.cjs), brown below
                x = Q[:, 0] - K.apart; y = Q[:, 1] + 168; a = np.arctan2(np.abs(x), -y) / math.pi; rim = 662 + 112 * np.clip((a - .22) / .55, 0, 1) ** 1.1 + 13 * np.sin(a * 17 * math.pi) + 125 * (1 - smooth(np.abs(Q[:, 0]), 8, 62)); m = (x < 0) & (Q[:, 2] > 610) & (Q[:, 1] < 20) & ((seen < .5) | ((np.abs(Q[:, 0]) < np.where(Q[:, 1] > -150, 130, 85)) & (Q[:, 2] > 715))); up = m & (Q[:, 2] > rim) & ((ref.stored(C.min(1)) < .5) | (sure < .5)); C[up] = np.array((.70, .67, .62)) * (.9 + .1 * np.sin(a[up] * 60))[:, None]; dn = m & (Q[:, 2] <= rim); C[dn] = breast(Q[dn, 1] / 150, (Q[dn, 2] + Q[dn, 0]) / 170); sure = np.where(up | dn, 1., sure)
            C = mix_(C, np.array((.035, .024, .016)) + (np.array((.46, .39, .30)) - .02) * smooth(r, 23, 32)[:, None], 1 - smooth(r, 29, 50)) # the bare skin around the eye
        if part == 'skin': k = .75 * smooth(Q[:, 2], 938, 958) * smooth(from_eye(Q), 30, 44); C = mix_(C, np.tile((.77, .75, .71), (len(P), 1)), k) # the crown: the views from ahead and above are lit differently
        else: # what no view shows
            t = smooth(-Q[:, 1], 340, 440)[:, None]; own = q(Q[:, 1] / 260, (Q[:, 2] + Q[:, 0]) / 130) if part == 'wing' else np.array((.74, .47, .10)) * (1 - t) + np.array((.66, .33, .05)) * t if part == 'beak' else np.tile((.50, .28, .055) if part == 'feet' else (.030, .030, .034), (len(P), 1)); C = mix_(C, own, 1 - sure); C = mix_(C, own, smooth(C[:, 0] - C[:, 2], .02, .06)) if part == 'claws' else C; sure = np.ones(len(P))
        return C, sure
    mix_ = lambda A, B, k: A * (1 - np.asarray(k, float))[:, None] + B * np.asarray(k, float)[:, None]
    breast = patch(S, 'front', [(-85, 590), (85, 590), (85, 420), (-85, 420)])
    def ball(P):
        """The eye: pale yellow, looking ahead and aside, as both views of the sheet show it."""
        Q = S.back(P * (-1, 1, 1)); m = np.where(Q[:, 0] < K.apart, -1., 1.); d = unit_(Q - np.stack([K.apart + m * 63, np.full(len(Q), -292.), np.full(len(Q), 918.)], 1)); a = np.degrees(np.arccos(np.clip((d * np.stack([m * .80, np.full(len(Q), -.60), np.full(len(Q), .02)], 1)).sum(1), -1, 1)))
        c = np.array((.80, .62, .20)) * (1.15 - .30 * smooth(a, 28, 58))[:, None]; dark = np.array((.012, .010, .008)); k = (1 - smooth(a, 25, 28) + smooth(a, 57, 64))[:, None]; c = c * (1 - k) + dark * k; g = unit_(np.stack([m * .62, np.full(len(Q), -.62), np.full(len(Q), .24)], 1)); s = (1 - smooth(np.degrees(np.arccos(np.clip((d * g).sum(1), -1, 1))), 4, 7))[:, None]; return c * (1 - s) + .85 * s
    def fan(P, N):
        """The tail: white feathers, each with a grey rim and a fine rib, the middle ones on top (below: the outer ones), as Shapes/eagle.cjs lays them."""
        Q = np.abs(S.back(P)) * (1, 1, 1); f = 3 if d else 0; C = np.full(len(P), .60); done = np.zeros(len(P), bool)
        for up in (True, False):
            for i in (range(6) if up else range(5, -1, -1)):
                k = i / 5; a = math.radians((9 + f) * k); x, y = Q[:, 0] - k * (112 + f), Q[:, 1] - 330; t = (x * math.sin(a) + y * math.cos(a)) / (398 * (1 - .24 * k * k) * .89); u = (x * math.cos(a) - y * math.sin(a)) / 42; on = (np.abs(u) < 1) & (t < 1.03) & ~done & ((N[:, 2] > -.25) == up); r = np.maximum(np.abs(u), 1 - (1 - t) * 9)
                C[on] = (.80 * (1 - .34 * smooth(r, .86, .97)) * (1 - .05 * np.exp(-(u / .06) ** 2)) * (.86 + .14 * smooth(t, .25, .7)) * (1. if up else .80))[on]; done |= on
        return C[:, None] * (1., .975, .93)
    S.other = other
    d = K.apart; S.marks = {'front': [(at(d + m * 63, -308, 918), (d + m * (57 if not d else 51), 913)) for m in (1, -1)] + [(at(d, -431, 818), (d + 1, 807)), (at(d, -390, 936), (d, 934))]}
    if d: S.marks['front'] += [(at(-p[0], p[1], p[2]), (-q[0], q[1])) for p, q in [((d + m * 63, -308, 918), (d + m * 51, 913)) for m in (1, -1)] + [((d, -431, 818), (d + 1, 807)), ((d, -390, 936), (d, 934))]]
    S.soft = 45.
    q = patch(S, 'left', [(90, 382), (330, 316), (312, 288), (80, 342)]); c = patch(S, 'left', [(-190, 625), (230, 590), (300, 440), (-120, 480)]); down = lambda f, k: lambda *a: f(*a) * k
    Q = quills(q, .08, rib=.30, edge=((.115, .072, .046), .55), dark_tip=.45); C_ = coverts(c, edge=((.20, .125, .080), .55))
    W = Wing(S, at(-K.shoulder, -60, 620), SPAN, .44, WRIST, primaries=10, secondaries=12, long=.46, wide=.100, fingers=1., sweep=.10, quill=Q, covert=C_, quill_under=down(Q, .85), covert_under=down(C_, .7), seed=5, thick=.042, rows=(.60, .45, .30), taper=.9, point=.15); W.put()
    S.bake(PIC, crisp=.3, even=False) if n == 1 else S.reuse(PIC)
    if n > 1: S.bend(lambda P: BUILD[n](P, ax), [x for x in S.order if not x.startswith('spread')])
    S.put(); B.finish('Creatures/%s_%d' % (name, n), reach=.12, floor=.5)
def about(P, ax): # from the middle of the nearest head
    c = np.array(at(0, -240, 890)); return P - c - np.stack([np.where(P[:, 0] >= 0, ax, -ax), 0 * P[:, 0], 0 * P[:, 0]], 1), smooth(P[:, 2], at(0, 0, 690)[2], at(0, 0, 780)[2]) * smooth(P[:, 1], at(0, -40, 0)[1], at(0, -90, 0)[1])
def old(P, ax):
    P = P.copy(); D, h = about(P, ax); tip = smooth(D[:, 1], .070, .125) * h; P[:, 1] += tip * (D[:, 1] - .070) * .30; P[:, 2] -= tip * (.010 + .05 * (D[:, 1] - .07)); P[:, 0] += D[:, 0] * tip * .22
    P = P + D * (h * .05)[:, None]; body = smooth(P[:, 2], .16, .30) * (1 - h); P[:, 0] *= 1 + .10 * body; P[:, 1] += .020 * np.exp(-(((P - at(0, -280, 560)) / (.16, .10, .12)) ** 2).sum(1)); return P
def young(P, ax):
    P = P.copy(); D, h = about(P, ax); body = smooth(P[:, 2], .14, .28) * (1 - h); P[:, 0] *= 1 - .10 * body; P = P - D * (h * .05)[:, None]; back = smooth(-P[:, 1], .24, .50); P[:, 1] -= .055 * back; P[:, 2] -= .012 * back; P[:, 2] += .022 * smooth(P[:, 2], .46, .60) * smooth(P[:, 1], .0, .08); return P
BUILD = {2: old, 3: young}
if __name__ == '__main__':
    if ARGS and ARGS[0] == 'compare': K = KINDS[ARGS[1]]; compare(K.sheet, ['Creatures/%s_%s' % (ARGS[1], a) for a in (ARGS[3:] or ['1'])], ARGS[2], SCALE, MOVE, hide=K.spread)
    else:
        for k in KINDS:
            for n in (1, 2, 3):
                if not ARGS or k in ARGS or '%s_%d' % (k, n) in ARGS: eagle(k, n)
