"""The head that flies without its body, sculpted in 3D Builds after its sheet of views (Shapes/flyinghead.cjs): bl.sh Creatures_flyinghead.py [compare=out.png] [FlyingHead_2 …]

1: as the sheet shows it. 2: a heavier one: a broad jaw, larger horns. 3: a longer, thinner one with longer ears. All have the picture that 1 makes (Assets/Materials/Creatures_FlyingHead),
in the sheet's own colors: eyes and the veins of the cut neck glow. The smoke around the neck is of the material Creatures_Wisp."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from CreatureShape import *
PIC = 'Creatures_FlyingHead'; SCALE, MOVE = .6, (0, 0, .899); HEAD = 36
# Places of the sculpture (millimeters), and where the sheet's grid shows them: x, z from the front (the half with x < 0, which both sides share); y, z from the side
FRONT = [((-113, -260, 568), (-116, 571)), ((-70, -244, 562), (-73, 564)), ((-160, -236, 567), (-155, 571)), ((0, -384, 424), (0, 424)), ((-62, -300, 426), (-62, 424)), ((-106, -226, 313), (-106, 316)), ((0, -318, 346), (0, 348)), ((0, -304, 280), (0, 280)), ((-60, -300, 281), (-59, 283)), ((0, -300, 160), (0, 157)),
         ((-346, 216, 632), (-342, 633)), ((-240, 60, 384), (-246, 398)), ((-180, -208, 818), (-178, 817)), ((-150, -230, 738), (-152, 742)), ((-92, -320, 624), (-92, 618))]
SIDE = [((-113, -258, 568), (-248, 561)), ((-106, -226, 313), (-238, 303)), ((0, -390, 426), (-390, 428)), ((-60, -300, 281), (-274, 281)), ((-62, -310, 426), (-318, 424)), ((-346, 216, 632), (216, 634)), ((-240, 60, 384), (62, 386)), ((-180, -208, 818), (-195, 811)), ((-150, -230, 738), (-192, 738)), ((-300, 60, 560), (60, 568)), ((0, -300, 200), (-306, 200))]
STUMP = np.array((229., 650.)), np.array((66., 31.)) # the cut neck in the sheet's view from below: its middle and half its size, in points of the sheet
def smear(H, P, w, up, k0=.9):
    """A ribbon of smoke along the points P, w: its width there; it lies square to `up`."""
    P = bend(P, 5); n = len(P); T = np.gradient(P, axis=0); w = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(w)), w); s = unit_(np.cross(T, np.broadcast_to(up, T.shape))); V = np.stack([P - s * w[:, None] / 2, P + s * w[:, None] / 2], 1).reshape(-1, 3); U = [(x, y) for y in np.linspace(0, 1, n) for x in (0, 1)]
    H.put(V, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(n - 1)], U, k0, HEAD)
class Head(Shape):
    marks = {'front': FRONT, 'right': SIDE}; soft = 55.; dense = {'skin front': 1.9, 'skin side': 1.3, 'skin back': .8, 'hair side': .9, 'eyes front': 2.2, 'teeth front': 1.6, 'stump under': .8, 'skin under': .5, 'hair under': .3, 'hair inner': .3}; near = .004
    def _ways(s, q): # the roof of the eye sockets lies behind the brow from the front: it has its place elsewhere in the picture
        half, way = super()._ways(q); A = q['V'][q['F']]; n = np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]); n = unit_(n); c = s.back(A.mean(1)); x = np.abs(c[:, 0]); way = way.copy(); way[(way == 'front') & (x > 30) & (x < 185) & (c[:, 2] > 566) & (c[:, 2] < 616) & (c[:, 1] > -318) & (n[:, 2] < -.35)] = 'inner'; return half, way
    def allow(s, part, view, P):
        if view in ('top', 'bottom') or part == 'stump': return 0. # the sheet's head is tipped there
        if part in ('eyes', 'teeth'): return 1. * (view == 'front')
        if part == 'skin' and view == 'right': # its eye lies a little elsewhere than the front view's
            Q = s.back(P); off = lambda y, z, r, to: 1 - smooth(np.hypot(Q[:, 1] - y, (Q[:, 2] - z) * 1.3), r, to); return 1 - off(-232, 565, 38, 75)
        return 1.
    def color(s, part, P, N, hide=True): return super().color(part, P, N, hide and part != 'hair') # locks do not hide each other
    def other(s, part, P, N, C, sure):
        F = s.views; Q = s.back(P)
        if part == 'stump':
            f = F['bottom'].v; x = np.clip(Q[:, 0] / 172, -1, 1); t = np.clip((Q[:, 1] - 152) / 140, -1, 1); u = STUMP[0] + np.stack([x, t], 1) * STUMP[1] * .93 - f.box[:2]; i, j = np.clip(u[:, 0].astype(int), 0, f.w - 2), np.clip(u[:, 1].astype(int), 0, f.h - 2); a, b = (u[:, 0] - i)[:, None], (u[:, 1] - j)[:, None]; g = f.rgb; c = (g[j, i] * (1 - a) + g[j, i + 1] * a) * (1 - b) + (g[j + 1, i] * (1 - a) + g[j + 1, i + 1] * a) * b; return ref.linear(c), np.ones(len(P))
        if part == 'hair': # skin, an ear or paper where the model has hair, and places that no view sees well: strands that run away from the whorl, in the sheet's color
            k = np.maximum(smooth(C.mean(1), .085, .14), smooth(C[:, 0] - C[:, 2], .032, .055)); k = np.maximum(k, 1 - smooth(np.minimum(sure, np.maximum(np.abs(N[:, 0]), np.abs(N[:, 1]))), .60, .84)); k = np.maximum(k, smooth(Q[:, 1], 170, 230) * (1 - smooth(np.abs(Q[:, 0]), 120, 170)) * smooth(Q[:, 2], 600, 660)); k = np.maximum(k, smooth(-Q[:, 1], 120, 180) * (1 - smooth(np.abs(Q[:, 0]), 60, 120)) * smooth(Q[:, 2], 815, 840)) # and the curl at the back and the locks over the brow, which mirrored would be a ring and a chevron
            return C * (1 - k)[:, None] + strands(Q) * k[:, None], np.ones(len(P))
        if part == 'teeth': return C * 1.5, sure
        if part == 'skin': # what looks up or down: as the front or the side shows it
            k = 1 - np.clip(sure * 1.5 - .2, 0, 1); under = smooth(-N[:, 2], .12, .42) * (1 - smooth(Q[:, 2], 215, 260)); Q = Q + np.stack([0 * under, .55 * np.abs(Q[:, 0]) * under, 34 * under], 1); ahead = smooth(-Q[:, 1], 60, 170) * (1 - under); c, a = F['front'].sample(Q, core=2); d, b = F['right'].sample(Q, core=2); w = ahead * a; v = (1 - ahead) * b + 1e-4; e = ref.linear((c * w[:, None] + d * v[:, None]) / (w + v)[:, None]) * (1 - .3 * smooth(-N[:, 2], .2, .8))[:, None]; k = np.maximum(k, under) * np.clip((w + v) * 1.5 - .3, 0, 1); C = C * (1 - k)[:, None] + e * k[:, None]; sure = np.maximum(sure, k)
            here = s.back(P); y, z = here[:, 1], here[:, 2]; x = np.abs(here[:, 0]); roof = smooth(-N[:, 2], .15, .45) * smooth(x, 26, 40) * (1 - smooth(x, 165, 190)) * smooth(z, 558, 572) * (1 - smooth(z, 612, 624)) * (y < -190); C = C * (1 - roof)[:, None] + np.minimum(C, (.050, .034, .032)) * roof[:, None]; # the sockets are dark up to the brow
            scalp = np.maximum(smooth(z, 822, 836) * (1 - smooth(np.abs(here[:, 0]), 130, 150)), smooth(z - np.interp(y, [-190, -118, -104, -66, -30, 18, 60, 170, 214, 300], [838, 812, 712, 628, 560, 540, 660, 600, 360, 330]), 0, 14) * (y > -190) * (1 - smooth(np.abs(here[:, 0]), 262, 270))); C = C * (1 - scalp)[:, None] + strands(here) * .7 * scalp[:, None]; sure = np.maximum(sure, scalp) # under the hair: no bald skin in the gaps
            rim = (1 - smooth(here[:, 2] - 16 - .437 * (here[:, 1] + 59), 56, 82)) * smooth(np.abs(N[:, 0]), .12, .3) * smooth(N[:, 2], -.92, -.75); c, a = F['right'].sample(here + (0, 0, 78), core=2); rim = rim * a; C = C * (1 - rim)[:, None] + ref.linear(c) * rim[:, None]; sure = np.maximum(sure, rim) # the side view looks a little into the cut: no dark band on the skin over it
            ear = smooth(np.abs(Q[:, 0]), 256, 270) * (Q[:, 2] > 370) * (Q[:, 2] < 645) * (1 - smooth(C[:, 0], .05, .10)) * (Q[:, 1] > 34); E_ = Q.copy(); E_[:, 1:] += (np.array((105, 505)) - Q[:, 1:]) * .30; c = ref.linear(F['right'].sample(E_, core=2)[0]); return C * (1 - ear)[:, None] + c * ear[:, None], np.maximum(sure, ear) # no hair on the ears
        return C, sure
def strands(Q):
    """Hair as the sheet has it, in its own middle color, at places of the sculpture: it runs from the whorl at the crown outwards."""
    n = unit_((Q - (0, 45, 712)) / (260, 320, 274)); c = np.array((0, .758, .652)); r = np.arccos(np.clip(n @ c, -1, 1)); a = np.arctan2(n[:, 0], n @ np.array((0, .652, -.758))) - .22 * r; w = np.maximum(np.sin(r), .15)
    line = lambda f, g, k: noise(np.stack([np.cos(a) * f, np.sin(a) * f, r * g + 9], 1), k); t = .50 * line(16, 1.6, 3) + .62 * line(38, 2.2, 5) * smooth(w, .2, .5) + .40 * line(80, 3., 7) * smooth(w, .4, .8) + .25 * noise(Q / 90., 4)
    return np.array((.0298, .0238, .0182)) * np.exp(1.5 * t)[:, None]
def glow(part, P, C):
    cyan = smooth(np.minimum(C[:, 1], C[:, 2]) - C[:, 0], .04, .22)[:, None]
    if part == 'eyes': return C * smooth(C.mean(1), .10, .5)[:, None] * 1.4
    return C * cyan * {'stump': .9, 'skin': .3}.get(part, 0.)
def around(P, c, r, to, k): c = np.array(c, float); w = (1 - smooth(np.linalg.norm(P - c, axis=1), r, to))[:, None]; return P + (P - c) * (np.array(k, float) - 1) * w
def both(P, f): m = np.where(P[:, :1] >= 0, 1, -1) * (1, 0, 0) + (0, 1, 1); return f(P * m) * m # f: for the half with x > 0
at = lambda *p: np.array(p, float) * (1, -1, 1) * SCALE / 1000 + MOVE # places of the sculpture, on the half with x > 0
def heavy(P):
    """A broad jaw and neck, a low brow, large horns."""
    P = P.copy(); z = (P[:, 2] - MOVE[2]) / SCALE * 1000; P[:, 0] *= 1 + .10 * (1 - smooth(z, 480, 700)) + .03; P[:, 2] -= .018 * smooth(z, 560, 900)
    return both(P, lambda Q: around(around(Q, at(165, -205, 735), .030, .062, (1.5, 1.6, 1.9)), at(0, -330, 440), .03, .08, (1.22, 1., .96)))
def gaunt(P):
    """Long and thin, with a long nose."""
    P = P.copy(); z = (P[:, 2] - MOVE[2]) / SCALE * 1000; P[:, 0] *= 1 - .09 * (1 - smooth(z, 600, 900)) - .03; P[:, 2] -= .035 * (1 - smooth(z, 180, 520)); P[:, 2] += .012 * smooth(z, 700, 950)
    return both(P, lambda Q: around(Q, at(0, -345, 440), .035, .09, (.95, 1.16, 1.12)))
def ears(by):
    """Longer ears: only what stands off the head moves."""
    def f(Q): r = at(248, 45, 500); w = (smooth(Q[:, 0], .143, .172) * smooth(Q[:, 2], at(0, 0, 350)[2], at(0, 0, 385)[2]) * (1 - smooth(Q[:, 2], at(0, 0, 660)[2], at(0, 0, 690)[2])))[:, None]; return Q + (Q - r) * (np.array(by) - 1) * w
    return lambda P: both(P, f)
def head(n):
    B = Body('k_head', .0055, 280 + n); s = Head(B, 'flyinghead', SCALE, MOVE); m = lambda *p: s.at(p)[0]; q = np.random.RandomState(n)
    s.part('skin', 4700, tint=None, skin=HEAD, rough=.55, keep=[(m(0, -290, 420), .17, .8), (m(113, -250, 560), .045, 1.), (m(-113, -250, 560), .045, 1.), (m(0, -290, 315), .075, 1.), (m(100, -290, 620), .05, .8), (m(-100, -290, 620), .05, .8), (m(170, -210, 780), .04, .9), (m(-170, -210, 780), .04, .9)])
    s.part('hair', 3400, tint=None, skin=HEAD, rough=.92); s.part('eyes', 200, tint=None, skin=HEAD, rough=.2); s.part('teeth', 330, tint=None, skin=HEAD, rough=.3); s.part('stump', 160, tint=None, skin=HEAD, rough=.6)
    if n == 1: s.bake(PIC, glow=glow, crisp=.25)
    else:
        s.reuse(PIC)
        if n == 3: s.bend(ears((1.35, 1.3, 1.4)), ['skin']); s.bend(lambda P: (P - at(0, 152, 112)) * .93 + at(0, 152, 112), ['stump']) # the stretched neck would let it through
        s.bend(heavy if n == 2 else gaunt)
    s.put()
    # the smoke: two long curls on each side of the neck, as on the sheet, and wisps below
    H = B.heap('Creatures_Wisp').thin(); g = (1.12, 1.12, 1.) if n == 2 else (.93, .96, 1.1) if n == 3 else (1, 1, 1); p = lambda *x: (m(*x) - m(0, 100, 150)) * g + m(0, 100, 150)
    for k in (1, -1):
        smear(H, [p(k * 40, -40, -28), p(k * 118, 10, 18), p(k * 210, 70, 92), p(k * 286, 130, 150), p(k * 268, 170, 226), p(k * 246, 190, 280)], np.array([.012, .05, .062, .055, .036, .008]) * (1.1 if k > 0 else 1.), (0, -1, .15))
        smear(H, [p(k * 150, -30, 118), p(k * 215, 40, 120), p(k * 262, 150, 140), p(k * 230, 290, 190), p(k * 170, 380, 236), p(k * 176, 420, 300)], [.010, .034, .046, .046, .03, .006], (k, 0, .1))
        smear(H, [p(k * 60, 190, 60), p(k * 90, 270, 50), p(k * 128, 330, 96), p(k * 110, 400, 150)], [.012, .046, .046, .008], (k * .8, .2, .6))
    for i in range(5): a = i * 2.4 + n; x, y = 60 * math.sin(a), 140 + 60 * math.cos(a); L = q.uniform(110, 190); smear(H, [p(x, y, 90), p(x * 1.5, y + 20, 40 - L * .3), p(x * 1.1 + 20, y + 50, 40 - L * .7), p(x * 1.6, y + 80, 40 - L)], [.03, .055, .042, .006], (math.cos(a), math.sin(a), 0))
    B.finish('Creatures/FlyingHead_%d' % n, ground=False, reach=.10, floor=.55)
if __name__ == '__main__':
    opt = dict(a.split('=') for a in ARGS if '=' in a)
    if 'compare' in opt: compare('flyinghead', ['Creatures/FlyingHead_%s' % n for n in opt.get('n', '1').split(',')], opt['compare'], SCALE, MOVE, views=('front', 'left', 'back', 'right'), k=int(opt.get('k', 1)))
    else: [head(n) for n in (1, 2, 3) if not ARGS or 'FlyingHead_%d' % n in ARGS]
