"""What a horse wears: saddles with stirrups, bridles, bags, blankets, armor. All of it lies on the skin of a grown Beast.
bl.sh BeastTack.py [Saddle_1 …] writes the pieces alone, as Mounts/…, on the skin and the bones of the horse (AnimalsHorses.py). A beast with b.pt says places of its
sheet: the bridle is laid by those."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastTools import *

def on_skin(b, y, th, axis=1.08, off=.0):
    """The point of the trunk at angle th (degrees from the top, + is right) and how it looks outward."""
    a = math.radians(th); d = Vector((math.sin(a), 0, math.cos(a))); o = Vector((0, y, axis)); h = b.tree.ray_cast(o + d * .8, -d, .8)
    if h[0] is None: return np.array(o + d * .1), np.array(d)
    n = unit(np.array(d) * .7 + np.array(h[1]) * .5); return np.array(h[0]) + n * off, n
def sheet(b, y0, y1, th0, th1, ny, nt, off, thick, mat, node, edge=None, color=(1, 1, 1), bone=None, axis=1.08, wave=0., hang=None, uvk=1.):
    """A cloth or a plate around the trunk. edge(u, v): moves (y, angle); wave: how uneven its lower edge is. hang(P, v): moves points."""
    G = np.zeros((ny, nt, 3)); N = np.zeros((ny, nt, 3))
    for i in range(ny):
        for j in range(nt):
            u, v = i / (ny - 1), j / (nt - 1); y, th = y0 + (y1 - y0) * u, th0 + (th1 - th0) * v
            if edge: y, th = edge(u, v, y, th)
            G[i, j], N[i, j] = on_skin(b, y, th, axis, off)
    for _ in range(2): G[1:-1, 1:-1] = G[1:-1, 1:-1] * .5 + (G[:-2, 1:-1] + G[2:, 1:-1] + G[1:-1, :-2] + G[1:-1, 2:]) * .125
    if hang: G = hang(G, N)
    if wave: v = np.abs(np.linspace(-1, 1, nt)) if th0 < 0 < th1 else np.linspace(0, 1, nt); G += N * (np.sin(np.arange(ny) * 1.9 + 1)[:, None] * wave * v[None] ** 2)[..., None]
    T = G + N * thick; V = np.concatenate([T.reshape(-1, 3), G.reshape(-1, 3)]); I = lambda i, j, k=0: k * ny * nt + i * nt + j; F = []
    for i in range(ny - 1):
        for j in range(nt - 1): F += [(I(i, j), I(i, j + 1), I(i + 1, j + 1)), (I(i, j), I(i + 1, j + 1), I(i + 1, j))]
    s = np.cross(V[F[0][1]] - V[F[0][0]], V[F[0][2]] - V[F[0][0]]) @ N[0, 0]; F = F if s > 0 else [f[::-1] for f in F]; run = [(i, 0) for i in range(ny)] + [(ny - 1, j) for j in range(1, nt)] + [(i, nt - 1) for i in range(ny - 2, -1, -1)] + [(0, j) for j in range(nt - 2, 0, -1)]; R = []
    for k in range(len(run)): p, q = run[k], run[(k + 1) % len(run)]; R += [(I(*p), I(*p, 1), I(*q, 1)), (I(*p), I(*q, 1), I(*q))]
    R = R if s > 0 else [f[::-1] for f in R]; nn = np.concatenate([N.reshape(-1, 3), -N.reshape(-1, 3)]); fn = np.zeros_like(V); FA = np.array(F); cr = np.cross(V[FA[:, 1]] - V[FA[:, 0]], V[FA[:, 2]] - V[FA[:, 0]])
    for k in range(3): fn[:, k] = np.bincount(FA.ravel(), np.repeat(cr[:, k], 3), len(V))
    nn[:ny * nt] = unit(fn[:ny * nt]); al = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(G[ny // 2], axis=0), axis=1))]); uv = np.stack([np.tile(al, ny), G[..., 1].ravel()], 1) * uvk; uv = np.concatenate([uv, uv + .02]); O, RR, S = b.O, b.R, b.S; b.frame(); cc = np.array(color(V) if callable(color) else np.tile(color, (len(V), 1)), float); b.bit(V, F + R, mat, bone, cc, uv, nn, node); b.O, b.R, b.S = O, RR, S; return G, N
def strap(b, pts, wide=.022, thick=.004, mat='LeatherDark', node='Saddle', bone=None, snap=True, steps=5, off=.003, color=(1, 1, 1), closed=False, bones=None):
    """A leather strap through these points, laid on the skin."""
    P = np.array([tuple(q) for q in curve(pts, max(1, round(steps * .8)))]); N = np.zeros_like(P)
    for i, p in enumerate(P): h = b.tree.find_nearest(Vector(p)); N[i] = np.array(h[1]); P[i] = np.array(h[0]) + N[i] * off if snap else p
    for _ in range(2): N[1:-1] = unit(N[1:-1] * .5 + N[:-2] * .25 + N[2:] * .25); P[1:-1] = P[1:-1] * .6 + P[:-2] * .2 + P[2:] * .2 if snap else P[1:-1]
    if snap and hasattr(b, 'pt'): # nowhere under the skin, also where that is round
        for _ in range(2):
            for i, p in enumerate(P): h = b.tree.find_nearest(Vector(p)); d = (p - np.array(h[0])) @ np.array(h[1]); P[i] = p + np.array(h[1]) * max(0, off - d)
    T = unit(np.gradient(P, axis=0)); W = unit(np.cross(T, N)); N = unit(np.cross(W, T)); w = wide / 2; V = np.stack([P - W * w, P - W * w * .85 + N * thick, P + W * w * .85 + N * thick, P + W * w], 1); n = len(P); run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); VV = []; F = []; UV = []
    for (a, c), nm in (((0, 1), -W * .8 + N * .5), ((1, 2), N), ((2, 3), W * .8 + N * .5), ((3, 0), -N))[:3 if snap else 4]: # its back is not seen on the skin
        b0 = len(VV) * 0 + sum(len(x) for x in VV); VV.append(np.concatenate([V[:, a], V[:, c]])); UV.append(np.concatenate([np.stack([np.full(n, (a if a < 3 else 0) * wide / 3), run], 1), np.stack([np.full(n, (a if a < 3 else 0) * wide / 3 + wide / 3), run], 1)]))
        for i in range(n - 1): F += [(b0 + i, b0 + n + i, b0 + n + i + 1), (b0 + i, b0 + n + i + 1, b0 + i + 1)]
    V = np.concatenate(VV); F = np.array(F); NN = np.concatenate([np.concatenate([x, x]) for x in (unit(-W * .8 + N * .5), N, unit(W * .8 + N * .5), -N)[:3 if snap else 4]]); s = (np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]) * NN[F[:, 0]]).sum(); O, RR, S = b.O, b.R, b.S; b.frame(); b.bit(V, F if s > 0 else F[:, ::-1], mat, bone, color, np.concatenate(UV), NN, node); b.O, b.R, b.S = O, RR, S; return P, N
def ring(b, at, r, thick, out, mat='Brass', node='Saddle', bone=None, sides=9, squash=1.):
    n = unit(out); u = unit(np.cross(n, (0, .2, 1.))); w = np.cross(n, u); o = tube([Vector(np.array(at) + u * r * math.cos(a) + w * r * squash * math.sin(a)) for a in np.arange(sides) / sides * math.tau], thick, 4, mat, closed=True); bone_of(b, o, bone, node, at)
def bone_of(b, o, bone, node, at=None):
    O, RR, S = b.O, b.R, b.S; b.frame(); b.thing(o, bone or b.near_bone(at), node); b.O, b.R, b.S = O, RR, S
def mirrored(fn): [fn(s) for s in (1, -1)]
HP = -.74 # how the head of the horse is held
def head_points(b, L, pts, m=1): b.frame(b.p('head0'), 0, HP, L); r = [b.w((p[0] * m, p[1], p[2])) for p in pts]; b.frame(); return r
def lift_of(b, y=.08, was=1.305):
    """How much higher the back is than that of the lean horse which the saddles were first cut for: they are lifted by that."""
    h = b.tree.ray_cast(Vector((0, y, 3)), Vector((0, 0, -1)), 3)[0]; d = 0. if h is None else h[2] - was; return d if d > .02 else 0.
def wide_of(b, y=-.30, z=1.08, was=.25):
    """And how much wider it is there: the bags move out by that."""
    h = b.tree.ray_cast(Vector((1, y, z)), Vector((-1, 0, 0)), 1)[0]; d = 0. if h is None else h[0] - was; return d if d > .015 else 0.
def dress(b, style=1, head=1., m=1., bridle=True, blanket=True, node='Saddle'):
    """A saddle on its blanket, girth, stirrups, breast strap, and the bridle with reins."""
    dark = style in (2, 4); L1, L2 = ('LeatherDark', 'Leather') if dark else ('Leather', 'LeatherDark'); metal = {1: 'Iron', 2: 'Steel', 3: 'Iron', 4: 'Brass'}[style]; low = np.interp(style, [1, 2, 3, 4], [1.02, .97, 1.0, .93])
    if blanket:
        f = lambda P, N: np.minimum(np.minimum(P[:, 1] + .27 + .02 * np.sin(P[:, 2] * 25), .43 - P[:, 1]), P[:, 2] - low) * 1.
        if style == 3: b.shell(f, .010, .012, 'FurPale', node, (.95, .92, .85), wave=.008)
        else: b.shell(f, .009, .006, 'Cloth@main', node); b.shell(lambda P, N: np.minimum(f(P, N), .03 - f(P, N)), .016, .009, 'Cloth@trim', node, soften_=1)
    b.shell(lambda P, N: np.minimum(1.0, .17 - np.sqrt(((P[:, 1] - .13) / 1.25) ** 2 + (np.maximum((1.28 if hasattr(b, 'pt') else 1.20) - P[:, 2], 0) * (.95 if style != 4 else .8)) ** 2)), .030 if hasattr(b, 'pt') else .020, .010, L1, node, (.92,) * 3)
    hi = {1: 0, 2: .075, 3: .02, 4: .045}[style]; b.find(); lift = lift_of(b) + (.012 if hasattr(b, 'pt') else 0.); O = b.O.copy()
    def seat():
        b.loft('body', [(-.185, 1.40 + hi, 1.33, .07), (-.15, 1.425 + hi, 1.30, .155), (-.10, 1.40 + hi * .5, 1.28, .185), (-.03, 1.36, 1.27, .185), (.08, 1.338, 1.27, .155), (.19, 1.348, 1.29, .12), (.28, 1.385 + hi * .3, 1.31, .10), (.335, 1.425 + hi * .8, 1.33, .075), (.365, 1.41 + hi * .6, 1.35, .04)], k=.03)
        b.line('body', [(-.17, -.10, 1.375 + hi * .4), (-.13, -.155, 1.425 + hi), (0, -.18, 1.45 + hi * 1.1), (.13, -.155, 1.425 + hi), (.17, -.10, 1.375 + hi * .4)], .016, .02); b.line('body', [(-.095, .30, 1.36 + hi * .3), (-.05, .345, 1.43 + hi * .8), (0, .355, 1.455 + hi), (.05, .345, 1.43 + hi * .8), (.095, .30, 1.36 + hi * .3)], .014, .02)
        if style == 1: b.cone('body', (0, .35, 1.44), .022, (0, .37, 1.50), .016, .02); b.ball('body', (0, .374, 1.508), (.03, .03, .017), .012)
        b.line('body', [(0, .30, 1.40), (0, .1, 1.35), (0, -.1, 1.42)], .008, .02, op='groove', amp=.006)
    b.O = O + (0, 0, lift); b.carve(seat, 950, 'Velvet@main' if style == 4 else L1, 'body', node, paint=lambda P, N: np.where(((P[:, 2] > 1.405 + hi * .6 + lift))[:, None], .62, .95) * np.ones((1, 3))); b.O = O
    if style in (2, 4): # nails along the edges
        for x, y, z in [(-.15, -.14, 1.40), (-.10, -.172, 1.44), (-.04, -.19, 1.455), (.04, -.19, 1.455), (.10, -.172, 1.44), (.15, -.14, 1.40)]: o = nail((x, y - .012, z + hi * .9 + lift), (0, -1, .2), .011, metal); bone_of(b, o, 'body', node)
    b.shell(lambda P, N: np.minimum(np.minimum(P[:, 1] - .315, .385 - P[:, 1]), 1.16 - P[:, 2]), .005, .006, L2, node, soften_=2) # girth
    for s in (1, -1):
        ry, rz = (.10, .10) if hasattr(b, 'pt') else (0., 0.); top, _ = on_skin(b, .20 + ry * .5, s * 62, off=.026); x = s * .335 * m; strap(b, [top, (x, .20 + ry, 1.02 + rz), (x, .205 + ry, .86 + rz)], .03, .006, L2, node, 'body', snap=False); strap(b, [(x + s * .008, .206 + ry, .90 + rz), (x + s * .012, .206 + ry, .98 + rz), (x + s * .006, .20 + ry, 1.06 + rz)], .028, .005, L2, node, 'body', snap=False)
        P = [(x, .205 + ry + .062 * a, .72 + rz + h) for a, h in ((-1, 0), (-1, .035), (-.8, .085), (-.35, .12), (0, .135), (.35, .12), (.8, .085), (1, .035), (1, 0))]; bone_of(b, tube([Vector(q) for q in P], .0065, 6, metal), 'body', node); bone_of(b, board((.05, .135, .012), (x, .205 + ry, .72 + rz), mat=metal, bevel=.004, wear=0), 'body', node); bone_of(b, board((.012, .035, .04), (x + s * .012, .21 + ry, .915 + rz), mat=metal, bevel=.003, wear=0, cuts=0), 'body', node)
    side = lambda s: [(s * .2, .42, 1.16), (s * .2, .58, 1.10), (s * .12, .73, 1.07)]
    strap(b, side(1) + [(0, .78, 1.05)] + side(-1)[::-1], .03, .005, L2, node, steps=9 if hasattr(b, 'pt') else 6, off=.014 if hasattr(b, 'pt') else .004)
    if style in (2, 4): ring(b, np.array(on_front(b)) + (0, .012, 0), .024, .006, (0, 1, 0), metal, node); [strap(b, [(s * .14, -.18, 1.31), (s * .13, -.45, 1.345), (s * .07, -.66, 1.24), (0, -.76, 1.14)] if not hasattr(b, 'pt') else [(s * .14, -.18, 1.45), (s * .13, -.36, 1.50), (s * .07, -.52, 1.47), (s * .02, -.60, 1.41)], .024, .004, L2, node, steps=6 if not hasattr(b, 'pt') else 9, off=.004 if not hasattr(b, 'pt') else .009) for s in (1, -1)]
    if bridle: bridle_on(b, style, head, node, metal, L2)
def on_front(b): h = b.tree.ray_cast(Vector((0, 2, 1.05)), Vector((0, -1, 0)), 3); return h[0]
def bridle_on(b, style, L, node, metal='Iron', lea='LeatherDark'):
    if hasattr(b, 'pt'): return bridle_new(b, style, node, metal, lea)
    q = lambda *p: head_points(b, L, p); w = .017 * L
    for s in (1, -1):
        strap(b, q((0, -.062, .09), (s * .055, -.045, .07), (s * .083, .0, .02), (s * .088, .10, -.02), (s * .066, .24, -.035), (s * .052, .335, -.062)), w, .004, lea, node, off=.004, steps=5); strap(b, q((s * .088, .045, .03), (s * .07, .055, .085), (0, .06, .104)), w, .004, lea, node, steps=5, off=.0045); strap(b, q((s * .084, .01, .0), (s * .07, .0, -.10), (0, .02, -.155)), w * .8, .0035, lea, node, steps=5, off=.004)
        strap(b, q((0, .262, .068), (s * .05, .258, .03), (s * .05, .25, -.06), (0, .24, -.115)), w * 1.1, .004, lea, node, steps=5, off=.005)
        c = np.array(q((s * .056, .345, -.066))[0]); c = c + (s * .008, 0, 0); ring(b, c, .023 * L, .0042, (1, 0, 0), metal, node, 'head0'); 
        if style in (2, 4): [bone_of(b, nail(np.array(p) + (s * .006, 0, 0), (s, .2, .2), .011, metal), 'head0', node) for p in q((s * .0885, .045, .03), (s * .062, .255, -.0))]
        t = np.array([s * .05, .39, 1.425]); mid = [(s * .13, .90, 1.44), (s * .165, .72, 1.34), (s * .13, .52, 1.36)]; P = [c + (s * .004, -.015, -.01)] + mid + [t]; out = []
        for p in curve(P, 5): h = b.tree.find_nearest(p); d = (p - h[0]).dot(h[1]); out.append(np.array(p + h[1] * max(0, .012 - d)))
        strap(b, out, .014, .0035, lea, node, snap=False, steps=1)
    if style == 4: ring(b, np.array(q((0, .10, .115))[0]), .018, .006, (0, .5, .6), metal, node, 'head0')
    if style == 3: # with tassels
        A = [np.array(p) for s in (1, -1) for p in q((s * .086, .05, .02), (s * .084, .05, -.02), (s * .062, .258, .0))] + [np.array(p) for p in q((.022, .075, .108), (-.022, .075, .108), (0, .08, .110))]; A = np.repeat(np.array(A), 5, 0); q_ = np.random.RandomState(3); O = np.concatenate([np.tile((s, .2, 0), (15, 1)) for s in (1, -1)] + [np.tile((0, .7, .5), (15, 1))]); b.locks(A + O * .008, O, np.tile((0, .1, -1.), (len(A), 1)) + q_.normal(size=A.shape) * .12, .085, .022, 'Beasts_Fur@main', 2, .3, (4, 5, 6), .7, 1., lift=None, bones='head0', node=node)
BRIDLE = dict( # places (x in millimeters, u, v) on the horse's sheet, see AnimalsHorses.py: each strap, and the middle of the ring at the bit
    head=[(0, .190, .955), (45, .191, .935), (78, .181, .888), (95, .152, .840), (76, .122, .780), (60, .097, .738)], brow=[(78, .181, .890), (84, .150, .903), (55, .128, .918), (0, .121, .910)], throat=[(72, .188, .880), (86, .190, .830), (62, .197, .768), (0, .201, .750)],
    nose=[(0, .031, .790), (42, .045, .779), (58, .062, .766), (62, .082, .751), (50, .102, .722), (0, .112, .704)], bit=(62, .087, .715), reins=[(98, .200, .650), (150, .310, .632), (170, .400, .690), (120, .475, .765), (45, .535, .800)])
def bridle_new(b, style, node, metal, lea):
    """The bridle on a head whose places are known (b.pt)."""
    B = getattr(b, 'bridle', BRIDLE); q = lambda n, s: [b.pt(s * p[0], *p[1:]) for p in B[n]]; w = .021
    for s in (1, -1):
        strap(b, q('head', s), w, .004, lea, node, off=.004, steps=5); strap(b, q('brow', s), w, .004, lea, node, off=.0045, steps=5); strap(b, q('throat', s), w * .75, .0035, lea, node, off=.004, steps=5); strap(b, q('nose', s), w, .004, lea, node, off=.005, steps=5)
        c = b.pt(s * B['bit'][0], *B['bit'][1:]); h = b.tree.find_nearest(Vector(c)); c = np.array(h[0]) + np.array(h[1]) * .010; ring(b, c, .028, .0046, (s, 0, 0), metal, node, 'head0')
        if style in (2, 4): [bone_of(b, nail(np.array(h[0]) + np.array(h[1]) * .010, tuple(h[1]), .011, metal), 'head0', node) for p in (B['head'][2], B['nose'][2]) for h in [b.tree.find_nearest(Vector(b.pt(s * p[0], *p[1:])))]]
        out = []
        for p in curve([c + (s * .004, -.012, -.012)] + q('reins', s), 5): h = b.tree.find_nearest(p); d = (p - h[0]).dot(h[1]); out.append(np.array(p + h[1] * max(0, .012 - d)))
        strap(b, out, .016, .0035, lea, node, snap=False, steps=1)
    if style == 3: # with tassels
        A = np.repeat(np.array([np.array(h[0]) + np.array(h[1]) * .012 for s in (1, -1) for p in (B['head'][2], B['nose'][2], B['brow'][2]) for h in [b.tree.find_nearest(Vector(b.pt(s * p[0], *p[1:])))]]), 5, 0); O = np.array([b.tree.find_nearest(Vector(a))[1] for a in A]); q_ = np.random.RandomState(3); b.locks(A, O, np.tile((0, .1, -1.), (len(A), 1)) + q_.normal(size=A.shape) * .12, .085, .022, 'Beasts_Fur@main', 2, .3, (4, 5, 6), .7, 1., lift=None, bones='head0', node=node)
def bags(b, style=1, m=1., node='Saddlebags'):
    """Two bags behind the saddle, and what is tied on top."""
    lea, dk = {1: ('Leather', 'LeatherDark'), 2: ('LeatherDark', 'Leather'), 3: ('Canvas', 'LeatherDark')}[style]; W, H = {1: (.17, .30), 2: (.15, .27), 3: (.20, .36)}[style]; y = -.30; x0 = .235 * m
    b.shell(lambda P, N: np.minimum(np.minimum(P[:, 1] - (y - .09), (y + .09) - P[:, 1]), P[:, 2] - (1.20 if hasattr(b, 'pt') else 1.12)), .019 if hasattr(b, 'pt') else .006, .009, dk, node, soften_=2)
    b.find(); lift = lift_of(b, y, 1.343); x0 += wide_of(b, y); top = 1.20 + lift
    def bag():
        for s in (1,): b.ball('body', (x0 + .055, y, top - H * .5), (.075, W, H * .52), .02, mir=True); b.cone('body', (x0 + .055, y - W * .72, top - H * .85), .06, (x0 + .055, y + W * .72, top - H * .85), .06, .05, mir=True); b.cone('body', (x0 + .045, y - W * .70, top - H * .22), .05, (x0 + .045, y + W * .70, top - H * .22), .05, .05, mir=True)
        if style == 3: [b.line('body', [(x0 + .12, y - W * .8, top - H * (.3 + .22 * i)), (x0 + .14, y, top - H * (.36 + .22 * i)), (x0 + .12, y + W * .8, top - H * (.28 + .22 * i))], .006, .02, op='groove', amp=.010, mir=True) for i in range(3)]
        else: b.line('body', [(x0 + .10, y - W * .55, top - H * .95), (x0 + .13, y - W * .6, top - H * .6)], .006, .014, op='groove', amp=.006, mir=True)
    b.carve(bag, 640, lea, 'body', node, vox=.008)
    for s in (1, -1): # the lid, its straps and buckles
        G = [[(s * (x0 + .02 + .118 * math.sin(v * 1.5)), y + u * W * (1.02 - .10 * v * v), top + .03 - H * .60 * v ** 1.6 + .022 * math.sin(v * 3)) for u in np.linspace(-1, 1, 7)] for v in np.linspace(0, 1, 6)]; V = [p for r in G for p in r]; F = [q for i in range(5) for j in range(6) for a in [i * 7 + j] for q in ((a, a + 1, a + 8), (a, a + 8, a + 7))]; o = new('lid', V, F, dk if style != 2 else lea); modify(o, 'SOLIDIFY', thickness=.009, offset=1. if s < 0 else -1.); grain_uv(o); soften(o, 50); bone_of(b, o, 'body', node)
        for u in (-.5, .5): z = top - H * .5; bone_of(b, board((.007, .026, H * .42), (s * (x0 + .152), y + u * W, z), mat=dk if style != 2 else 'Leather', bevel=.002, wear=.002, along='z'), 'body', node); ring(b, (s * (x0 + .160), y + u * W, z - H * .08), .018, .0035, (1, 0, 0), 'Brass' if style != 3 else 'Iron', node, 'body', 8)
    if style != 1: # a rolled blanket on top
        h = b.tree.ray_cast(Vector((0, y + .015, 3)), Vector((0, 0, -1)), 3)[0]; Z = 1.405 + lift if any(q['node'] == 'Saddle' for q in b.bits) or h is None else h[2] + .076; r = .072; o = lathe([(0, -.27), (r * .8, -.272), (r, -.255), (r * .97, -.11), (r * .86, -.10), (r * .97, -.09), (r, .0), (r * .97, .09), (r * .86, .10), (r * .97, .11), (r, .255), (r * .8, .272), (0, .27)], 14, (0, y + .015, Z), (0, 90, 0), 'Wool@accent' if style == 2 else 'Tartan@main', wobble=.05); bone_of(b, o, 'body', node)
        for u in (-.10, .10): o = tube([Vector((u, y + .015 + r * .93 * math.cos(a), Z + r * .93 * math.sin(a))) for a in np.arange(12) / 12 * math.tau], .008, 5, 'LeatherDark', closed=True); bone_of(b, o, 'body', node)
def blanket(b, style=1, node='Blanket'):
    if style == 1: f = lambda P, N: np.minimum(np.minimum(P[:, 1] + .30, .44 - P[:, 1]), P[:, 2] - .98)
    elif style == 2: f = lambda P, N: np.minimum(np.minimum(P[:, 1] + .745, .50 - P[:, 1] + .25 * (P[:, 2] - 1.2)), P[:, 2] - .90 - .02 * np.abs(np.sin(P[:, 1] * 16)))
    else: f = lambda P, N: np.minimum(np.minimum(P[:, 1] + .36 - .7 * (1.3 - P[:, 2]), .46 - P[:, 1]), P[:, 2] - .93)
    b.shell(f, .006 if style > 1 else .003, .008, 'Cloth@main' if style != 3 else 'Tartan@main', node, wave=.012 if style == 2 else .003); b.shell(lambda P, N: np.minimum(f(P, N), .035 - f(P, N)), .0125 if style > 1 else .009, .010, 'Cloth@trim' if style != 3 else 'Wool@trim', node, soften_=1, wave=.012 if style == 2 else .003)
    if style == 2: b.shell(lambda P, N: np.minimum(f(P, N) - .055, .070 - f(P, N)), .0125, .009, 'Cloth@accent', node, soften_=1, wave=.012)
    if style == 3: # fringes at the lower edge
        q = np.random.RandomState(4); P, N, near = b.spots(lambda P, N: (np.abs(P[:, 2] - .945) < .015) * (np.abs(P[:, 1]) < .5) * (f(P, N) > -.03), 90, 3); b.locks(P + N * .01, N, np.tile((0, 0, -1.), (len(P), 1)), .06, .035, 'Beasts_Fur@trim', 2, .5, (4, 5, 6), .8, 1., lift=0, node=node)
def armor(b, style=1, L=1., node='HorseArmor'):
    """Plates for head, neck, chest and flanks. 1: steel; 2: leather with scales of steel, over cloth."""
    met = ('Steel', 'LeatherDark', 'Cloth@main')[style - 1]; rim = ('Brass', 'Steel', 'Leather')[style - 1]; R = spin((math.degrees(-.89 if hasattr(b, 'pt') else HP), 0, 0)); hd = b.pt(0, .108, .853) - R @ np.array((0, .131, .046)) if hasattr(b, 'pt') else b.p('head0'); Q = lambda P: ((P - hd) @ R) / L
    def face(P, N): H = Q(P); e = np.sqrt(((H[:, 1] - .131) / 1.5) ** 2 + (H[:, 2] - .045) ** 2) - .034; return np.where(np.linalg.norm(P - hd, axis=1) < .52 * L, np.minimum.reduce([H[:, 2] + .035 - .10 * np.maximum(H[:, 1] - .2, 0), H[:, 1] + .0, .43 - H[:, 1], np.where(np.abs(H[:, 0]) > .03, e, 1)]), -1)
    b.shell(face, *((.014, .007) if hasattr(b, 'pt') else (.008, .006)), met, node, soften_=3 if hasattr(b, 'pt') else 6); b.shell(lambda P, N: np.minimum(face(P, N), .011 - face(P, N)), .018 if hasattr(b, 'pt') else .010, .007, rim, node, soften_=2)
    n0 = b.p('n0.0'); way = unit(b.p('head0') - n0); T = lambda P: (P - n0) @ way; up = np.array((0, -way[2], way[1]))
    if hasattr(b, 'pt'): # one plate along the crest: its skin has too few points for narrow rings
        crest = lambda P, N: np.where((P[:, 1] > .45) & (P[:, 2] > 1.2), np.minimum.reduce([T(P) - .06, .60 - T(P), (P - n0) @ up + .055]), -1); b.shell(crest, .014, .007, met, node, soften_=3); b.shell(lambda P, N: np.minimum(crest(P, N), .012 - crest(P, N)), .019, .008, rim, node, soften_=1)
    for i in range(0 if hasattr(b, 'pt') else 6): # rings along the crest
        a = .06 + .083 * i; g = lambda P, N, a=a: np.where((P[:, 1] > .5) & (P[:, 2] > 1.2), np.minimum.reduce([T(P) - a, a + .098 - T(P), (P - n0) @ up + .055 + (.02 if i % 2 else 0)]), -1); b.shell(g, .010 + .004 * (i % 2), .005, met, node, soften_=2); b.shell(lambda P, N: np.minimum(g(P, N), .010 - g(P, N)), .012 + .004 * (i % 2), .006, rim, node, soften_=1)
    chest = lambda P, N: np.where((T(P) < .16) & (P[:, 2] < 1.33), np.minimum.reduce([P[:, 1] - .43 - .15 * np.maximum(1.05 - P[:, 2], 0), P[:, 2] - .905 - .03 * np.cos(P[:, 0] * 22), 1.27 - P[:, 2], .15 - T(P)]), -1); b.shell(chest, .012, .007, met, node, soften_=5); b.shell(lambda P, N: np.minimum(chest(P, N), .018 - chest(P, N)), .018, .010, rim, node, soften_=1)
    rump = lambda P, N: np.minimum.reduce([-.24 - P[:, 1], P[:, 2] - .93 - .03 * np.cos(P[:, 1] * 20), P[:, 1] + .765, np.where((np.abs(P[:, 0]) < .07) & (P[:, 1] < -.62), (np.abs(P[:, 0]) - .06) * 2, 1)]); b.shell(rump, .012, .007, met, node, soften_=5); b.shell(lambda P, N: np.minimum(rump(P, N), .018 - rump(P, N)), .018, .010, rim, node, soften_=1)
    if style == 3: # quilted cloth, held by rows of studs
        for s_, f in ((0, chest), (1, rump)):
            P, N = b.V, b.N; g = f(P, N); k = [i for i in np.where((g > .025) & (N[:, 2] < .95))[0]]; seen = []
            for i in k:
                u = P[i]
                if all(np.linalg.norm(u - x) > .11 for x in seen): seen.append(u); bone_of(b, nail(u + N[i] * .019, tuple(N[i]), .010, 'Brass'), None, node, u)
    elif style == 2:
        for s_, f in ((0, chest), (1, rump)):
            P, N, near = b.spots(lambda P, N, f=f: f(P, N) > .03, 105, 5 + s_)
            for p, n in zip(P, N): o = lathe([(0, .012), (.020, .009), (.028, 0)], 6, mat='Steel'); o.data.transform(Matrix.Translation(p + n * .021) @ Vector((0, 0, 1)).rotation_difference(Vector(n)).to_matrix().to_4x4()); bone_of(b, o, None, node, p)
    if style != 2: # a boss with a ridge on the forehead and chest
        at, n = np.array(b.w((0, 0, 0))), None; c = on_front(b); o = lathe([(0, .035), (.012, .03), (.03, .012), (.05, .008), (.055, 0)], 14, mat='Brass'); o.data.transform(Matrix.Translation(np.array(c) + (0, .022, 0)) @ Vector((0, 0, 1)).rotation_difference(Vector((0, 1, 0))).to_matrix().to_4x4()); bone_of(b, o, 'body', node)
MAKE = {**{f'Saddle_{i}': ('dress', i) for i in (1, 2, 3, 4)}, 'Bridle_1': ('bridle', 1), 'Bridle_2': ('bridle', 4), 'Bridle_3': ('bridle', 3), **{f'Saddlebags_{i}': ('bags', i) for i in (1, 2, 3)}, **{f'Blanket_{i}': ('blanket', i) for i in (1, 2, 3)}, 'HorseArmor_1': ('armor', 1), 'HorseArmor_2': ('armor', 2), 'HorseArmor_3': ('armor', 3)}
def make(n):
    import AnimalsHorses; what, i = MAKE[n]; b = AnimalsHorses.horse(None, **{**AnimalsHorses.MAKE['Horse_1'], 'saddle': 0, 'bags': 0, 'mane_': 'none', 'tail': 0, 'bake': False})
    if what == 'dress': dress(b, i, bridle=False, blanket=False, node='Saddle')
    elif what == 'bridle': bridle_on(b, i, 1., 'Bridle', 'Brass' if i == 4 else 'Iron', 'LeatherDark' if i == 1 else 'Leather')
    elif what == 'bags': bags(b, i)
    elif what == 'blanket': blanket(b, i)
    else: armor(b, i)
    b.write('Mounts/' + n, body=False)
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
