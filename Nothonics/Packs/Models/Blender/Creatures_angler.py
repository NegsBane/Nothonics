"""The angler of the deep, from its sheet of views: bl.sh Creatures_angler.py [bake] [Angler_2 …]

1: as the sheet shows it: round, a gaping mouth of long teeth, a lure on its brow. 2: a lean one with a long rod that hangs its light before the mouth, needle teeth, small fins.
3: a fat, spiny one with a short rod that ends in a tuft of lights. All have the same picture (Assets/Materials/Creatures_Angler, made by `bake` from the sheet).
The mouth stands open as in the sheet; the game opens it further when it bites.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
# How the six views of the sheet lie on the model (see Creatures_ref.py): right, up, how long, the place in the middle
SHEET = {'left': ((0, -1, 0), (0, 0, 1), 1.5, (0, -.07, .61)), 'right': ((0, 1, 0), (0, 0, 1), 1.5, (0, -.07, .61)), 'top': ((0, -1, 0), (1, 0, 0), 1.527, (0, -.057, .5)), 'bottom': ((0, -1, 0), (-1, 0, 0), 1.527, (0, -.057, .5)),
         'front': ((-1, 0, 0), (0, 0, 1), .977, (0, 0, .61), 'h'), 'back': ((1, 0, 0), (0, 0, 1), .977, (0, 0, .61), 'h')}
from Creatures_flesh import *
import Creatures_ref as ref
PIC = 'Creatures_Angler'; deg = math.radians; BACK, BELLY = deg(150), deg(75); FRONT = .70  # the charts reach on to here, before the body: for the jaw
P_ = lambda *q: np.array(q, float)
# From the tail to the brow: y, upper edge, lower edge, half width, read from the left and the top view of the sheet
BODY = [(-.52, .646, .528, .020), (-.5, .65, .52, .022), (-.4, .706, .40, .061), (-.3, .759, .30, .13), (-.2, .807, .224, .195), (-.1, .855, .158, .26), (0, .881, .125, .305), (.1, .884, .125, .325), (.2, .877, .139, .32), (.3, .847, .156, .30), (.4, .772, .178, .265), (.48, .715, .20, .22), (.53, .68, .23, .17)]
BUILD = {1: (1., 1., 1.), 2: (.8, .84, 1.1), 3: (1.1, 1.06, .96)}  # of each version: how wide, how deep, how long
DORSAL = (P_((-.205, .80), (-.25, .78), (-.295, .757), (-.34, .735), (-.385, .71), (-.43, .685)), P_((-.218, .831), (-.27, .847), (-.336, .844), (-.40, .818), (-.455, .772), (-.468, .712))); ANAL = (P_((-.31, .376), (-.35, .40), (-.39, .43), (-.43, .46)), P_((-.336, .323), (-.40, .31), (-.468, .336), (-.475, .40)))
CAUDAL = P_((-.56, .706), (-.627, .736), (-.719, .732), (-.785, .686), (-.818, .567), (-.79, .46), (-.732, .409), (-.627, .429), (-.56, .488)); FAN = np.radians(np.linspace(62, -58, 8))
MOUTH = [(0, .33, .37), (0, .47, .60), (0, .535, .67), (0, .60, .62), (0, .72, .56), (0, .72, .41), (0, .66, .395), (0, .40, .39)]  # the open mouth with its teeth in the side views
def build(n): kw, kd, kl = BUILD[n]; return lambda *p: np.asarray(p if len(p) == 3 else p[0], float) * (kw, kl, kd) + (0, 0, .5 * (1 - kd))
def loft(n): kw, kd, kl = BUILD[n]; b = np.array(BODY); return ref.Loft(b[:, 0] * kl, .5 + (b[:, 1] - .5) * kd, .5 + (b[:, 2] - .5) * kd, b[:, 3] * kw, n=2.05, low=.5)
def fins(n, L):
    """name: (points on the body, points of the rim, how thick, the view that shows it, and where both are in that view if not there)."""
    g = build(n); kl = BUILD[n][2]; top = lambda y: ref.soft(L.y, L.top, y) - .012; bot = lambda y: ref.soft(L.y, L.bot, y) + .012; k = {1: 1., 2: .7, 3: 1.15}[n]; out = {}; flat = lambda q: np.stack([0 * q[:, 0], q[:, 0], q[:, 1]], 1)
    def on(pair, edge): r = np.array([(0, y * kl, edge(y * kl)) for y in pair[0][:, 0]]); return r, r + flat(pair[1] - pair[0]) * k, .02, 'left', flat(pair[0]), flat(pair[1])
    out['dorsal'] = on(DORSAL, top); out['anal'] = on(ANAL, bot); yt = L.y[0]; zs = np.linspace(top(yt) + .012, bot(yt) - .012, 9); r = np.stack([0 * zs, 0 * zs + yt + .006, zs], 1); cz = np.linspace(.64, .535, 9); cr = np.stack([0 * cz, 0 * cz - .515, cz], 1)
    out['caudal'] = (r, r + (flat(CAUDAL) - cr) * k, .026, 'left', cr, flat(CAUDAL)); c, nn = L.surf(np.array(-.03 * kl), np.array(deg(-72))); d = unit((-.8, -.6, 0)); ray = lambda o, way, R, up=A(0, 0, 1): np.array([o + R * (way * math.cos(f) + up * math.sin(f)) for f in FAN]); lean = unit((-.6, .15, .8))  # the fan leans out, so that it is seen from above too
    out['pectoral'] = (ray(c - nn * .01, d, .035, lean), ray(c - nn * .01, d, .17 * k, lean), .022, 'left', ray(A(0, -.007, .64), A(0, -1, 0), .035), ray(A(0, -.007, .64), A(0, -1, 0), .17)); return out
def atlas(F=None):
    """The picture of all anglers: the back with the flanks, the belly with the jaw, each fin, a patch for the rod. F: the views of the sheet, to fill it."""
    A_ = ref.Atlas(PIC, 1024, 512); L = loft(1); f1 = fins(1, L); y0 = L.y[0]
    if F:
        for v in ('left', 'right'): F[v].blot(MOUTH); F[v].blot([(0, -.007 - .19 * math.cos(f), .64 + .19 * math.sin(f)) for f in np.radians(np.linspace(75, -70, 12))] + [(0, .03, .64)])
        F['top'].blot([(-.3, .42, 0), (.3, .42, 0), (.3, .8, 0), (-.3, .8, 0)])
    def body(a, b, mid, reach): y = y0 + a * (FRONT - y0); P, N = L.surf(np.minimum(y, L.y[-1]), mid + (b - .5) * 2 * reach); P[:, 1] = y; c, w = ref.project(F, P, N, 2.5, only=('left', 'right', 'top', 'bottom')); return c, w > .04
    def fin(name):
        root, edge, view = f1[name][4], f1[name][5], f1[name][3]
        def f(a, b): P = ref.line(root, a) * (1 - b)[:, None] + ref.line(edge, a) * b[:, None]; c, k = F[view].sample(P); return c, k > .9
        return f
    A_.chart('back', (0, .4, 1, 1), 'coat', lambda a, b: body(a, b, 0., BACK), .55).chart('belly', (0, .2, 1, .4), 'light', lambda a, b: body(a, b, math.pi, BELLY), .5)
    for name, x0, x1 in (('caudal', 0, .3), ('dorsal', .3, .52), ('anal', .52, .68), ('pectoral', .68, .94)): A_.chart(name, (x0, 0, x1, .2), 'coat', fin(name), .5)
    A_.chart('rod', (.94, 0, 1, .2), 'coat', lambda a, b: (np.tile([[.2, .18, .17]], (len(a), 1)) * (.9 + .2 * b[:, None]), np.ones(len(a))), .5); return A_

def angler(n):
    B = Body('angler', .008, 170 + n); J = B.J; B.counter = .0; B.most = 10200; L = loft(n); At = atlas(); y0 = L.y[0]; pair = [(8, 9), (10, 11)]; g = build(n); kw, kd, kl = BUILD[n]; q = np.random.RandomState(n); hinge = J[3]
    C1, C2 = PIC + '@coat', PIC + '@light'; E = B.heap('Glaze@eyes'); T = B.heap('Bone'); K = B.heap('Horn'); G = B.heap('Glow@eyes'); surf = lambda y, a: L.surf(np.array(float(y) * kl), np.array(deg(a)))
    def jaw(p, W): j = smooth(p[:, 1], hinge[1] - .2, hinge[1] - .02) * smooth(g(0, 0, .42)[2] - p[:, 2], -.02, .06); W = W * (1 - j)[:, None]; W[:, 3] += j; return W
    sk = lambda p: jaw(p, np.where((p[:, 1] > J[0][1])[:, None], B.weights(p, {'chain': [0, 1, 2]}), B.weights(p, {'chain': [0, 4, 5, 6, 7]}))); head = lambda p: B.weights(p, 2); low = lambda p: jaw(p, B.weights(p, 2))
    B.add(L.d, L.lo(), L.hi(), .04, sk).egg(g(0, .56, .40), (.25 * kw, .26 * kl, .25 * kd), k=.02, skin=sk, op='cut'); cav1 = B.prims[-1]['d']
    B.egg(g(0, .44, .33), (.255 * kw, .245 * kl, .14 * kd), k=.03, skin=low); chin = B.prims[-1]['d']; B.egg(g(0, .50, .47), (.215 * kw, .24 * kl, .14 * kd), k=.012, skin=sk, op='cut'); cav2 = B.prims[-1]['d']; fs = np.linspace(-math.pi / 2, math.pi / 2, 9)
    upper = lambda f, r=.235: g(r * math.sin(f), .37 + .165 * math.cos(f), .40 + .255 * math.cos(f)); lower = lambda f, r=.24: g(r * math.sin(f), .42 + .265 * math.cos(f), .395 + .012 * math.cos(f))
    B.tube([upper(f) for f in fs], .025, k=.02, skin=head).tube([lower(f) for f in fs], .023, k=.02, skin=low); lips = [B.prims[-2]['d'], B.prims[-1]['d']]  # dark as the skin, not as the mouth
    for s in (-1, 1):
        p, nn = surf(.4, s * 50); B.egg(p - nn * .022, .046, k=.03, skin=2); E.eye(p + nn * .006, .03, unit(nn + (0, .5, 0)), 2, pupil=.8, sides=12); c, nn = surf(-.03, s * 72); B.egg(c + unit((s * .8, -.6, 0)) * .01, .05, k=.03, skin={'chain': pair[s > 0], 'soft': 1.})
    def shape(c, m): d = .005 * fbm(c * 13, 3, 2) + .008 * smooth(.42 - cells(c * 15, 3)[0], 0, .3) - .006 * np.exp(-(noise(c * [6, 13, 6], 9) / .1) ** 2) + (.012 * smooth(.4 - cells(c * 9, 5)[0], 0, .25) * (m[:, 2] > -.2) if n == 3 else 0); return c + m * d[:, None]
    belly = lambda c, m: np.abs(L.angle(c)) - deg(128) - deg(8) * np.sin((c[:, 1] - y0) * 6) - .06 * noise(c * 8, 3)
    o = B.carve(5600, C1, shape, None, split=[(C2, belly), ('Creatures_Flesh', lambda c, m: np.minimum(-np.minimum(np.maximum(cav1(c) - .008, .03 - chin(c)), cav2(c) - .008), np.minimum(lips[0](c), lips[1](c)) - .008))], keep=1, scale=1.2, cavity=.3)
    def body_uv(name, c, face): th = L.angle(c); t = (c[:, 1] - y0) / (FRONT * kl - y0); return At.uv('belly', t, (th % math.tau - math.pi) / BELLY * .5 + .5) if name.endswith('@light') else At.uv('back', t, th / BACK * .5 + .5)
    ref.lay_uv(o, body_uv, PIC); M = B.heap(C1).thin(); R = B.heap(C1); long = {1: 1., 2: 1.35, 3: .8}[n]
    for name, f in fins(n, L).items():
        for s in ((-1, 1) if name == 'pectoral' else (-1,)): mir = np.array((-1., 1, 1)) if s > 0 else np.ones(3); ref.fan(M, f[0] * mir, f[1] * mir, f[2], {'chain': pair[s > 0], 'soft': 1.} if name == 'pectoral' else sk, lambda a, b, name=name: At.uv(name, a, b), 1., 4, ridge=.5)
    for i, f in enumerate(np.linspace(-1.4, 1.4, 13)):  # long teeth below, shorter ones above, every other one small
        big = (1. if i % 2 == 0 else .45) * long * kd; p = lower(f, .222); h = (.05 + .1 * math.cos(f) ** 1.5) * big; T.spike([p - (0, 0, .02), p + A(0, .012, h * .5), p + A(-.03 * math.sin(f), -.02 * math.cos(f), h)], .0125 * (.6 + .4 * big), 5, low, C=np.linspace(.6, 1.1, 5), steps=2)
        p = upper(f * .93, .222); h = (.035 + .065 * math.cos(f)) * (1. if i % 2 else .5) * long * kd; T.spike([p + (0, 0, .015), p + A(0, .012, -h * .5), p + A(-.02 * math.sin(f), .0, -h)], .011, 5, head, C=np.linspace(.6, 1.1, 5), steps=2)
    rod = {1: [(0, .39, .79), (0, .43, .90), (0, .50, 1.0), (0, .575, 1.05)], 2: [(0, .39, .79), (0, .42, .98), (0, .55, 1.13), (0, .72, 1.1), (0, .8, .97)], 3: [(0, .39, .79), (0, .43, .88), (0, .5, .95)]}[n]; P = bend([g(*p) for p in rod], 4); R.loft(P, np.linspace(.022, .009, len(P)), 6, 2, C=np.linspace(.8, 1., len(P)))
    def lamp(c, way, r): f = np.linspace(0, math.pi, 7); G.loft([c - unit(way) * r * 1.25 * math.cos(x) for x in f], np.maximum(r * np.sin(f), .003), 9, 2)
    way = P[-1] - P[-2]; lamp(P[-1] + unit(way) * .03, way, .037 if n != 3 else .028)
    for a in (np.arange(4) * 1.57 + .5 if n == 3 else ()):  # the fat one's tuft of small lights
        d = unit(unit(way) + .9 * A(math.sin(a), 0, math.cos(a) * .6 + .2)); Q = bend([P[-1], P[-1] + d * .05, P[-1] + d * .1 + (0, 0, .015)], 2); R.loft(Q, np.linspace(.007, .004, len(Q)), 4, 2, C=.9); lamp(Q[-1] + d * .012, d, .013)
    spines = [(.2, 15, .055), (.3, 52, .04)] if n != 3 else [(.32 - .034 * i, (i * 137.5) % 150 - 75, .05 + .03 * q.rand()) for i in range(22)]
    for y, a, h in spines:
        for s in ((-1, 1) if n != 3 else (1,)): p, nn = surf(y, s * a); K.spike([p - nn * .012, p + nn * h * .5 + (0, -.006, 0), p + nn * h + (0, -.03, 0)], .013, 5, sk, C=np.linspace(.9, .45, 5), steps=2)
    for i, u in enumerate(R.U): R.U[i] = At.uv('rod', u[:, 0] / max(u[:, 0].max() * 1.25, 1e-6), u[:, 1] / max(u[:, 1].max(), 1e-6))  # the rod lies in a little chart of its own
    B.finish('Creatures/Angler_%d' % n, ground=False, reach=.25)

if __name__ == '__main__':
    if 'bake' in ARGS: reset(); atlas(ref.sheet_of('Angler')).bake()
    for n in (1, 2, 3):
        if 'only' not in ARGS and (not [a for a in ARGS if a != 'bake'] or 'Angler_%d' % n in ARGS): angler(n)
