"""The catfish, from its sheet of views: bl.sh Creatures_catfish.py [bake] [Catfish_2 …]

1: a river catfish as the sheet shows it, with a forked tail. 2: a stocky, blotched one with a broad head and a round tail. 3: an old giant: a huge flat head, long whiskers,
a small fin on its back and one long fin below that runs to the tail. All have the same picture (Assets/Materials/Creatures_Catfish, made by `bake` from the sheet).
`tiles` makes the first with the library's materials and the sheet's colors painted on its points instead, as Catfish_9, to compare.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
# How the six views of the sheet lie on the model (see Creatures_ref.py): right, up, how long, the place in the middle
SHEET = {'left': ((0, -1, 0), (0, 0, 1), 1.8, (0, -.1, .52)), 'right': ((0, 1, 0), (0, 0, 1), 1.8, (0, -.1, .52)), 'top': ((0, -1, 0), (1, 0, 0), 1.8, (0, -.1, .5)), 'bottom': ((0, -1, 0), (-1, 0, 0), 1.8, (0, -.1, .5)),
         'front': ((-1, 0, 0), (0, 0, 1), .726, (0, 0, .52), 'h'), 'back': ((1, 0, 0), (0, 0, 1), .726, (0, 0, .52), 'h')}
from Creatures_flesh import *
import Creatures_ref as ref
PIC = 'Creatures_Catfish'; deg = math.radians; BACK, BELLY = deg(140), deg(85)  # how far the two charts of the body reach around it, from the back and from the belly
P_ = lambda *q: np.array(q, float)
# From the tail to the snout: y, upper edge, lower edge, half width. The first is read from the left and the top view of the sheet.
BODY = {1: [(-.72, .580, .428, .020), (-.68, .587, .421, .026), (-.6, .592, .418, .039), (-.5, .618, .40, .058), (-.4, .64, .373, .079), (-.3, .651, .344, .10), (-.2, .66, .316, .121), (-.1, .668, .291, .143), (0, .675, .28, .163), (.1, .683, .277, .175),
            (.2, .692, .28, .184), (.3, .675, .288, .189), (.4, .649, .305, .197), (.5, .623, .33, .193), (.6, .592, .356, .177), (.7, .555, .393, .139), (.76, .53, .42, .09), (.795, .505, .455, .035)],
        2: [(-.66, .59, .41, .024), (-.62, .60, .40, .032), (-.54, .615, .385, .05), (-.44, .645, .355, .078), (-.34, .67, .315, .108), (-.24, .69, .28, .135), (-.14, .705, .255, .158), (-.04, .715, .24, .178), (.06, .72, .235, .192), (.16, .715, .24, .205),
            (.26, .70, .25, .215), (.36, .675, .27, .225), (.46, .64, .30, .23), (.56, .60, .335, .22), (.66, .56, .375, .185), (.73, .53, .41, .125), (.765, .505, .445, .05)],
        3: [(-.78, .555, .455, .016), (-.72, .565, .44, .022), (-.62, .58, .42, .034), (-.5, .60, .395, .05), (-.38, .62, .365, .07), (-.26, .64, .335, .095), (-.14, .655, .305, .125), (-.02, .665, .285, .155), (.1, .67, .275, .185), (.2, .668, .275, .205),
            (.3, .655, .285, .225), (.4, .635, .30, .245), (.5, .61, .325, .25), (.6, .58, .35, .24), (.7, .55, .385, .205), (.78, .525, .415, .14), (.83, .50, .445, .055)]}
# The fins of the sheet, the left one of a pair: where they sit on the body, and their rim
DORSAL = P_((.042, .882), (.02, .875), (.008, .84), (.005, .80), (.005, .76), (.01, .72), (.035, .69)); ADIPOSE = (P_((-.39, .643), (-.42, .638), (-.46, .63), (-.49, .622)), P_((-.40, .652), (-.45, .662), (-.50, .655), (-.538, .635)))
FORK = P_((-.264, .218), (-.245, .196), (-.21, .136), (-.175, .076), (-.145, .026), (-.135, -.004), (-.142, -.034), (-.165, -.084), (-.195, -.144), (-.22, -.194), (-.23, -.233)); ROUND = P_(*[(-.12 - .13 * math.cos(a), .2 * math.sin(a)) for a in np.linspace(1.25, -1.25, 11)])
ANAL = P_((-.205, .30), (-.24, .268), (-.30, .246), (-.387, .229), (-.466, .25), (-.533, .305), (-.575, .365), (-.585, .415)); PECTORAL = P_((-.39, .226, .37), (-.395, .205, .365), (-.37, .193, .36), (-.33, .195, .365), (-.28, .207, .375), (-.225, .24, .39))
PELVIC = P_((-.17, .0, .22), (-.215, -.06, .19), (-.225, -.12, .18), (-.19, -.16, .20), (-.12, -.13, .26))
def loft(n): b = np.array(BODY[n]); t = np.linspace(0, 1, len(b)); return ref.Loft(b[:, 0], b[:, 1], b[:, 2], b[:, 3], n=2. + .5 * t, low=.5 - .07 * t)
def fins(n, L):
    """name: (points on the body, points of the rim, how thick, the view of the sheet that shows it best). Each version has the sheet's fins, larger, smaller or of another cut."""
    top = lambda y: ref.soft(L.y, L.top, y) - .012; bot = lambda y: ref.soft(L.y, L.bot, y) + .012; yt = L.y[0]; hd = L.y[-1] - .795; side = lambda y, a, off: np.array([L.surf(np.array(q), np.array(deg(a)))[0] + off for q in y]); out = {}
    def on(ys, zs, rim, k, edge): r = np.array([(0, y, edge(y)) for y in ys]); return r, r + np.stack([0 * rim[:, 0], rim[:, 0] - ys, rim[:, 1] - zs], 1) * k
    ys = np.linspace(.222, .058, 7); out['dorsal'] = (*on(ys, .68, DORSAL, {1: 1., 2: .8, 3: .5}[n], top), .022, 'left'); out['adipose'] = (*on(ADIPOSE[0][:, 0], ADIPOSE[0][:, 1], ADIPOSE[1], {1: 1., 2: 1.5, 3: .8}[n], top), .026, 'left')
    e = {1: FORK, 2: ROUND, 3: ROUND * .6}[n]; zm = (top(yt) + bot(yt)) / 2; out['caudal'] = (np.array([(0, yt + .006, z) for z in np.linspace(top(yt) + .012, bot(yt) - .012, 11)]), np.array([(0, yt + q[0], zm + q[1]) for q in e]), .03, 'left')
    if n == 3: t = np.linspace(0, 1, 12); r = np.array([(0, y, bot(y)) for y in np.linspace(-.1, yt + .02, 12)]); out['anal'] = (r, r + np.stack([0 * t, -.03 - .05 * t, -.1 * np.sin(np.pi * np.minimum(1, (t + .02) * 1.6) ** .7) ** .6 * (1 - .45 * t) - .012], 1), .02, 'left')
    else: ys = np.linspace(-.195, -.58, 8); out['anal'] = (*on(ys + (.04 if n == 2 else 0), np.linspace(.33, .437, 8), ANAL + ((.04, 0) if n == 2 else (0, 0)), 1.15 if n == 2 else 1., bot), .02, 'left')
    ys = np.linspace(.375, .27, 6); r = side(ys + hd, -108, (.012, 0, 0)); out['pectoral'] = (r, r + (PECTORAL - np.stack([0 * ys - .19, ys, 0 * ys + .41], 1)) * {1: 1., 2: .85, 3: 1.2}[n], .02, 'top')
    ys = np.linspace(.025, -.05, 5); r = side(ys, -150, (.006, 0, .01)); out['pelvic'] = (r, r + (PELVIC - np.stack([0 * ys - .085, ys, 0 * ys + .30], 1)) * (.9 if n == 3 else 1.), .016, 'bottom'); return out
def atlas(F=None):
    """The picture of all catfish: the back with the flanks, the belly, each fin, a patch for the whiskers. F: the views of the sheet, to fill it."""
    A = ref.Atlas(PIC, 1024, 512); L = loft(1); f1 = fins(1, L); y0, y1 = L.y[0], L.y[-1]
    def body(a, b, mid, reach): P, N = L.surf(y0 + a * (y1 - y0), mid + (b - .5) * 2 * reach); c, w = ref.project(F, P, N, 2.5, only=('left', 'right', 'top', 'bottom')); return c, w > .04
    def fin(name):
        root, edge, _, view = f1[name]
        def f(a, b): P = ref.line(root, a) * (1 - b)[:, None] + ref.line(edge, a) * b[:, None]; c, k = F[view].sample(P); return c, k > .9
        return f
    A.chart('back', (0, .42, 1, 1), 'coat', lambda a, b: body(a, b, 0., BACK), .42).chart('belly', (0, .2, 1, .42), 'light', lambda a, b: body(a, b, math.pi, BELLY), .38)
    for name, x0, x1 in (('caudal', 0, .2), ('dorsal', .2, .36), ('anal', .36, .6), ('pectoral', .6, .74), ('pelvic', .74, .86), ('adipose', .86, .94)): A.chart(name, (x0, 0, x1, .2), 'coat', fin(name), .5)
    A.chart('whisker', (.94, 0, 1, .2), 'coat', lambda a, b: (np.tile([[.30, .31, .27]], (len(a), 1)) * (.9 + .2 * b[:, None]), np.ones(len(a))), .5); return A

def catfish(n, tiles=False):
    B = Body('catfish', .0075, 160 + n); J = B.J; B.counter = .0 if not tiles else .15; L = loft(n); A = atlas(); y0, y1 = L.y[0], L.y[-1]; pair = [(8, 9), (10, 11)]
    C1, C2 = (PIC + '@coat', PIC + '@light') if not tiles else ('Hide@coat', 'Hide@light'); E = B.heap('Glaze@eyes'); surf = lambda y, a: L.surf(np.array(float(y)), np.array(deg(a)))
    yc = y1 - .085; wm = float(L.at(yc)[0]) * .9; zm = float(ref.soft(L.y, L.bot, yc) + .42 * (ref.soft(L.y, L.top, yc) - ref.soft(L.y, L.bot, yc))); hinge = J[3]
    def sk(p):  # the head by the neck, the rest by the tail, and what is under the mouth by the jaw
        W = np.where((p[:, 1] > J[0][1])[:, None], B.weights(p, {'chain': [0, 1, 2]}), B.weights(p, {'chain': [0, 4, 5, 6, 7]})); j = smooth(p[:, 1], hinge[1] - .05, hinge[1] + .09) * smooth(zm + (p[:, 1] - yc) * .1 - p[:, 2], -.012, .03); W = W * (1 - j)[:, None]; W[:, 3] += j; return W
    B.add(L.d, L.lo(), L.hi(), .03, sk).egg((0, y1 - .012, zm + .02), (.04, .03, .032), k=.03, skin=2).egg((0, y0 - .005, (L.top[0] + L.bot[0]) / 2), (.017, .04, (L.top[0] - L.bot[0]) * .47), k=.02, skin=sk)
    arc = lambda dz, dy, k=1.: [(wm * k * math.sin(f), yc + dy + (y1 - yc) * max(math.cos(f), 0) ** .8, zm + dz + .012 * math.cos(f)) for f in np.linspace(-math.pi / 2, math.pi / 2, 9)]
    B.tube(arc(.016, .0), .016, k=.012, skin=2).tube(arc(-.017, -.012, .96), .0155, k=.012, skin=3).egg((0, yc + .02, zm + .006), (wm * .97, y1 - yc + .012, .013), k=.006, skin=sk, op='cut'); mouth = B.prims[-1]['d']
    for s in (-1, 1): p, nn = surf(y1 - .165, s * 58); B.egg(p - nn * .014, .031, k=.02, skin=2); E.eye(p + nn * .004, .02, unit(nn + (0, .25, .1)), 2, pupil=.5)
    def shape(c, m):
        d = .0018 * fbm(c * 14, 3, 2); gy = y1 - .40; yg = gy - 5.5 * (c[:, 2] - .53) ** 2; s_ = c[:, 1] - yg; side = smooth(np.abs(c[:, 0]), .05, .1) * smooth(c[:, 2], .40, .44) * (1 - smooth(c[:, 2], .60, .63)); d = d + side * np.where(s_ > 0, .007 * np.exp(-(s_ / .04) ** 2), -.006 * np.exp(-(s_ / .012) ** 2))
        if n == 3: d = d + .006 * smooth(.4 - cells(c * 17, 3)[0], 0, .3) * smooth(c[:, 1], .2, .45) * (m[:, 2] > 0)  # warts on the old one's head
        return c + m * d[:, None]
    F = ref.sheet_of('Catfish') if tiles else None; refs = ref.hexes(A.tints()) if tiles else {}
    def paint(c, m):
        if tiles: col, w = ref.project(F, c, m, 2.5, only=('left', 'right', 'top', 'bottom')); th = np.abs(L.angle(c)); zone = np.where((th > deg(112))[:, None], refs['light'], refs['coat']); return np.where((w > .04)[:, None], np.clip(ref.linear(col) / zone, 0, 1.2), .8)
        back = smooth(m[:, 2], -.2, .5)
        if n == 2: return 1 - .42 * back * smooth(fbm(c * 6.5, 3, 5), .02, .25)  # dark blotches
        if n == 3: return (1 - .22 * back * smooth(np.abs(fbm(c * 4, 3, 7)), .25, .0)) * (1 - .3 * np.exp(-(noise(c * [9, 3, 9], 4) / .03) ** 2) * back)  # marbled, with old scars
        return np.ones(len(c))
    belly = lambda c, m: np.abs(L.angle(c)) - deg(112) - deg(9) * np.sin((c[:, 1] - y0) * 5) - .05 * noise(c * 9, 3)
    o = B.carve(5200, C1, shape, paint, split=[(C2, belly), ('Creatures_Flesh', lambda c, m: .005 - mouth(c))], keep=1, scale=1.2, cavity=.25)
    def body_uv(name, c, face):
        th = L.angle(c); t = (c[:, 1] - y0) / (y1 - y0)
        return A.uv('belly', t, (th % math.tau - math.pi) / BELLY * .5 + .5) if name.endswith('@light') else A.uv('back', t, th / BACK * .5 + .5)
    if not tiles: ref.lay_uv(o, body_uv, PIC)
    M = B.heap(C1).thin(); W = B.heap(C1); whisk = {1: 1., 2: .8, 3: 1.6}[n]
    for name, (root, edge, thick, view) in fins(n, L).items():
        uv = (lambda a, b, name=name: A.uv(name, a, b)) if not tiles else (lambda a, b, root=root, edge=edge, view=view: (ref.line(root, a) * (1 - b)[:, None] + ref.line(edge, a) * b[:, None])[:, [1, 2] if view == 'left' else [0, 1]] * 1.2)
        paired = name in ('pectoral', 'pelvic'); C = 1.
        if tiles: col, k = F[view].sample((root[:, None] + (edge - root)[:, None] * np.linspace(0, 1, 5)[None, :, None]).reshape(-1, 3)); C = np.where((k > .8)[:, None], np.clip(ref.linear(col) / refs['coat'], 0, 1.2), .7)
        for s in ((-1, 1) if paired else (-1,)): mir = np.array((-1., 1, 1)) if s > 0 else np.ones(3); ref.fan(M, root * mir, edge * mir, thick, {'chain': pair[s > 0], 'soft': 1.} if name == 'pectoral' else sk, uv, C, 4, ridge=.25)
    def whisker(P, r, skin, sides=5): P = bend(P, 3); m = len(P); W.loft(P, np.linspace(r, .0025, m), sides, skin, C=np.linspace(.85, 1., m))
    for s in (-1, 1):
        c = A_(s * wm, yc, zm); whisker([c, c + A_(s * .095, -.04, -.05) * whisk, c + A_(s * .195, -.12, -.15) * whisk, c + A_(s * .255, -.205, -.25) * whisk, c + A_(s * .27, -.27, -.3) * whisk], .013, 2)
        p, nn = surf(y1 - .09, s * 28); whisker([p - nn * .01, p + nn * .03 + (0, .015, 0), p + A_(s * .01, .03, .05) * whisk, p + A_(s * .022, .045, .075) * whisk], .0065, 2)
        for x, ln in ((.035, .13), (.09, .1)): c = A_(s * x, yc - .005 + .03 * (x < .05), float(ref.soft(L.y, L.bot, yc)) + .012); whisker([c, c + A_(s * .01, .01, -.05) * whisk, c + A_(s * .02, .04, -ln) * whisk], .0075, 3)
    if not tiles:  # the whiskers lie in a little chart of their own: once around across it, along it upwards
        for i, u in enumerate(W.U): W.U[i] = A.uv('whisker', u[:, 0] / max(u[:, 0].max() * 1.25, 1e-6), u[:, 1] / max(u[:, 1].max(), 1e-6))
    B.finish('Creatures/Catfish_%d' % (9 if tiles else n), ground=False, reach=.25)
A_ = lambda *p: np.array(p, float)

if __name__ == '__main__':
    if 'bake' in ARGS: reset(); atlas(ref.sheet_of('Catfish')).bake()
    if 'tiles' in ARGS: catfish(1, True)
    elif 'only' not in ARGS:
        for n in (1, 2, 3):
            if not [a for a in ARGS if a != 'bake'] or 'Catfish_%d' % n in ARGS: catfish(n)
