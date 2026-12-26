"""Figureheads for the bow of the ship, two of each kind: bl.sh Figureheads.py [Eagle_1 Dragon …]
In the engine's axes -z is ahead, and the origin is where the figure is fixed; about 1.3 m high (the game shows them 1.25 times as large).
Each has a soft body that is melted together, and crisp pieces carved upon it. Slot: @figure."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from SeaTools import *

class Carving:
    def __init__(s): s.body = Piece(); s.skin = Piece(); s.skin.angle = 48; s.brush = []; s.more = []; s.shapes = []
    def egg(s, at, r, turn=ONE, sides=14): s.body.ball(at, 1., 'M', sides, r, turn); s.shapes.append((np.array(at, float), np.array(r, float), np.array(turn)))
    def limb(s, path, r, sides=12, steps=3):
        P = soft(path, steps); R = np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, len(r)), r); s.body.tube(P, list(R), 'M', sides); s.body.ball(P[0], R[0], 'M', 8); s.body.ball(P[-1], R[-1], 'M', 8); s.shapes += [(P[i], R[i], None) for i in range(len(P))]; return P
    def push(s, at, r, by, mirror=True):
        """Like a thumb in clay: moves what is near `at`."""
        s.brush.append((V3(*at), np.array([r] * 3 if isinstance(r, (int, float)) else r, float), V3(*by)))
        if mirror and abs(at[0]) > 1e-4: s.brush.append((V3(-at[0], at[1], at[2]), s.brush[-1][1], V3(-by[0], by[1], by[2])))
    def surface(s, o, d):
        """The outermost place of the body from o along d."""
        t = np.arange(.6, 0, -.004); q = np.asarray(o, float) + np.outer(t, d); hit = np.zeros(len(t), bool)
        for at, r, turn in s.shapes: hit |= ((((q - at) @ turn) / r) ** 2).sum(1) < 1 if turn is not None else ((q - at) ** 2).sum(1) < r * r
        i = np.argmax(hit); return q[i] if hit.any() else np.asarray(o, float)
    def plumage(s, axis, flow, rows, around, reach, long, wide, front=(0, 0, -1), curl=-.08):
        """Feathers in rows that cover each other, all around an axis. reach: how far to each side of the front, in radians."""
        P = soft(axis, 6)
        for i in range(rows):
            t = i / (rows - 1); at = P[int(t * (len(P) - 1))]; d = unit(flow if flow is not None else P[min(int(t * (len(P) - 1)) + 1, len(P) - 1)] - P[max(int(t * (len(P) - 1)) - 1, 0)]); f = unit(np.asarray(front, float) - d * (np.asarray(front) @ d)); x = np.cross(d, f); k = 1 if np.ndim(long) == 0 else lerp(long[0], long[1], t); m = around + i % 2; l = long if np.ndim(long) == 0 else k
            for j in range(m): a = ((j + .5) / m * 2 - 1) * reach; o = f * math.cos(a) + x * math.sin(a); q = s.surface(at, o); feather(s.skin, q - o * .004, d + o * .15, o, l * rnd(.92, 1.08), l * wide, curl, .012)
    def make(s, name, mat, triangles=4200, voxel=.011, melt=6, chisel=.0022):
        o = s.body.make('body'); remesh(o, voxel); modify(o, 'SMOOTH', factor=.5, iterations=melt); c = co(o); e = np.column_stack([c[:, 0], c[:, 2], -c[:, 1]])
        for at, r, by in s.brush: e = e + by * np.exp(-(((e - at) / r) ** 2).sum(1))[:, None]
        c = np.column_stack([e[:, 0], -e[:, 2], e[:, 1]]); put(o, c); n = nrm(o); put(o, c + n * (chisel * chips(c * 22, 5))[:, None]); decimate(o, triangles); o.data.materials.clear(); grain_uv(o, 'z'); a = s.skin
        parts = [o] + ([a.make('skin')] if a.n else []) + s.more
        for q in parts: q.data.materials.clear(); q.data.materials.append(mat_(mat))
        o = join(parts, name); soften(o, 48); return o
def mat_(name): return kit.mat(name)

def feather(p, root, way, up, long, wide, curl=0., thick=.012, n=3, tip=.35):
    """One feather, leaf or scale: a ridge in the middle, thin at its edges. up: where its upper side looks."""
    root = np.asarray(root, float); d = unit(way); up = np.asarray(up, float); up = unit(up - d * (up @ d)); s = np.cross(d, up); R = []
    for i in range(n + 1):
        t = i / n; w = wide * (.45 + .55 * math.sin(math.pi * min(t * 1.25, .5 + (t - .4) * .5)) if t < .75 else tip + (1 - tip) * (1 - t) / .25 * .8) / 2 if i < n else wide * tip * .35; c = root + d * long * t + up * curl * long * t * t; k = thick * (1 - .6 * t); R.append([c - s * w, c + up * k, c + s * w, c - up * k * .5])
    p.loft(R, 'M')
def lock(p, path, r, sides=5, flat=.75, steps=2):
    """A strand of hair, thick in the middle."""
    P = soft(path, steps); n = len(P); p.tube(P, [max(r * math.sin(math.pi * (.12 + .86 * i / (n - 1))) ** .8, .002) for i in range(n)], 'M', sides, flat=flat)
def tress(p, path, ups, wide, thick):
    """A flat strand of carved hair that lies on something: two ridges with a groove between them, and a point."""
    P = np.asarray(path, float); n = len(P); R = []
    for i in range(n):
        t = i / (n - 1); d = unit(P[min(i + 1, n - 1)] - P[max(i - 1, 0)]); u = np.asarray(ups[i], float); u = unit(u - d * (u @ d)); x = np.cross(d, u); w = wide * max(.55 + .6 * t if t < .4 else .79 * (1 - ((t - .4) / .6) ** 2.2), .05); k = thick * (.7 + .3 * (1 - t))
        R.append([P[i] + x * a * w + u * h * k for a, h in ((-1, 0), (-.5, 1), (0, .45), (.5, 1), (1, 0), (0, -.7))])
    p.loft(R, 'M')
def horn(p, path, r, rings=0, sides=7):
    P = soft(path, 4); n = len(P); p.tube(P, [max(r * (1 - i / (n - 1)) ** .8 * (1.12 if rings and i % 2 else 1), .003) for i in range(n)], 'M', sides)
def scroll(p, at, turn, r, thick, turns=1.5, tail=(), n=14):
    P = [V3(math.cos(a) * r * (.16 + .84 * t), math.sin(a) * r * (.16 + .84 * t), 0) for t, a in [(i / n, i / n * turns * math.tau) for i in range(n + 1)]] + [V3(*q, 0) for q in tail]; m = len(P); p.tube([np.asarray(at) + turn @ q for q in P], [thick * (.5 + .6 * math.sin(math.pi * (.1 + .85 * i / (m - 1)))) for i in range(m)], 'M', 6); p.ball(at, thick * 1.3, 'M', 6)
def wing(p, side, root, bones, counts, size=1., out=.1, spread=1., curl=.12):
    """bones: shoulder, wrist and end of the hand; feathers in three rows, the long ones in a fan. x is mirrored by side."""
    A, B, C = [np.asarray(root) + V3(*b) * size for b in bones]; mir = V3(side, 1, 1); face = unit(np.cross(C - A, B - A) + 1e-9); face = face if face[0] > 0 else -face; arm = soft([A, B, C], 8); m = len(arm)
    def f(at, way, long, wide, lift, k): feather(p, (at + face * lift) * mir, way * mir, face * mir, long, wide, k, .014 * size, 4 if long > .3 * size else 3)
    n = counts[0]
    for i in range(n): # long ones
        t = i / (n - 1); at = arm[int(t * (m - 1))]; a = lerp(1.35, .08, t ** .9) * spread; d = unit(C - B); down = unit(V3(0, -1, .55)); way = unit(down * math.sin(a) + d * math.cos(a)); f(at, way, lerp(.42, .82, math.sin(min(t * 1.3, 1) * math.pi / 2)) * size, .15 * size, -.004 + .002 * (i % 2) + .006 * t, -curl)
    for row, (q, long, wide, lift) in enumerate(((counts[1], .34, .13, .02), (counts[2], .2, .105, .034), (counts[2], .115, .085, .045))):
        for i in range(q): t = (i + .5 * (row % 2)) / (q - .5); at = arm[min(int(t * (m - 1)), m - 1)]; a = lerp(1.3, .25, t) * spread; way = unit(unit(V3(0, -1, .55)) * math.sin(a) + unit(C - B) * math.cos(a)); f(at, way, long * size * rnd(.92, 1.08), wide * size, lift * size, -curl * .6)
    p.tube([(q + face * .02) * mir for q in arm], [.046 * size * (1 - .55 * i / (m - 1)) for i in range(m)], 'M', 8); p.ball(arm[-1] * mir + face * mir * .02, .027 * size, 'M', 6)
def eye(p, at, r, out, lid=.3, turn=0.):
    at = np.asarray(at, float); F = facing(out); p.ball(at, r, 'M', 8)
    for q, h in ((1, .45), (-1, .35)): p.tube([at + F @ V3(math.cos(a) * r * 1.25, q * math.sin(a) * r * h * 2 + turn * math.cos(a) * r, math.sin(a) * r * .75 + r * .1) for a in np.linspace(0, math.pi, 6)], [r * .12, r * lid, r * lid * 1.2, r * lid * 1.2, r * lid, r * .12], 'M', 5)
    p.lathe([(r * .3, 0), (r * .34, r * .1), (r * .2, r * .12), (0, 0.02 * r)], 'M', at + unit(out) * r * .94, upto(unit(out)), 7)
def base_scrolls(c, q=1.):
    """What the figure grows out of: leaves and a volute at each side."""
    for s in (-1, 1):
        for i in range(7): t = i / 6; at = c.surface((0, -.3 - .1 * t, .1 + .62 * t), unit(V3(s, -.15, 0))); feather(c.skin, at - V3(s * .02, 0, .02), V3(s * (.5 - .2 * t), .55 - .75 * t, .9), V3(s, .25, -.35), .3 * q * (1 - .35 * t), .15 * q, -.3, .02, 5); lock(c.skin, [at, at + V3(s * .06, .03 - .05 * t, .1), at + V3(s * .08, .02 - .1 * t, .2)], .011)
        at = c.surface((0, -.3, .0), V3(s, 0, 0)) ; scroll(c.skin, at + V3(s * .012, 0, 0), about((0, 1, 0), s * math.pi / 2), .1 * q, .03 * q, 1.7)

# ---------------------------------------------------------------- heads of people
def head(age=0., size=.145):
    """A head that looks along -z, its middle at the origin. age: 0 young, 1 old."""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=6, radius=1); o = bpy.context.object; c = co(o); p = np.column_stack([c[:, 0], c[:, 2], -c[:, 1]])
    p[:, 0] *= .76 * (1 - .30 * smooth(-p[:, 1], .1, 1.0)); p[:, 2] *= .92 - .06 * smooth(-p[:, 1], 0, 1); front = p[:, 2] < 0; p[:, 2] = np.where(front, p[:, 2] * (1 - .06 * np.exp(-(p[:, 0] / .4) ** 2)), p[:, 2])
    B = [((.29, .1, -.8), (.19, .12, .4), (0, 0, .13)), ((.27, .25, -.85), (.26, .07, .4), (0, 0, -.05 - .05 * age)), ((0, .24, -.9), (.12, .1, .4), (0, 0, .02)), ((0, .07, -.88), (.075, .17, .4), (0, 0, -.13)), ((0, -.1, -.95), (.085, .13, .4), (0, 0, -.15)), ((0, -.19, -1.05), (.1, .065, .4), (0, -.01, -.13 - .03 * age)), ((.085, -.2, -.95), (.055, .055, .4), (.01, 0, -.08)), ((0, -.27, -.95), (.14, .04, .4), (0, 0, .03)),
         ((0, -.375, -.88), (.18, .035, .4), (0, 0, -.06)), ((0, -.43, -.88), (.23, .017, .4), (0, 0, .055)), ((0, -.49, -.86), (.15, .038, .4), (0, 0, -.065)), ((0, -.59, -.84), (.18, .04, .4), (0, 0, .03)), ((0, -.76, -.7), (.17, .13, .5), (0, -.02, -.1)), ((.4, -.08, -.65), (.17, .15, .4), (.03, 0, -.07 - .02 * age)), ((.36, -.33, -.65), (.13, .16, .4), (-.01, 0, .05 + .05 * age)), ((.2, -.26, -.85), (.05, .14, .4), (0, 0, .035 * age)), ((.72, .02, .05), (.12, .2, .16), (.1, 0, .03))]
    for at, r, by in B:
        for s in (-1, 1) if at[0] else (1,): p = p + np.array(by) * [s, 1, 1] * np.exp(-(((p - np.array(at) * [s, 1, 1]) / r) ** 2).sum(1))[:, None]
    p *= size; put(o, np.column_stack([p[:, 0], -p[:, 2], p[:, 1]])); decimate(o, 3400); grain_uv(o, 'z'); q = Piece()
    for s in (-1, 1): eye(q, V3(s * .285, .1, -.66) * size, .125 * size, (s * .22, 0, -1), .3, -s * .15); lock(q, [V3(s * x, h, z) * size for x, h, z in ((.1, .24, -.9), (.26, .3, -.86), (.45, .22, -.7))], (.035 + .03 * age) * size, 5)
    return join([o, q.make('eyes')], 'head')
def set_head(c, at, turn=ONE, size=.145, age=0.):
    h = head(age, size); T = np.eye(4); X = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]], float); T[:3, :3] = X @ turn @ X.T; T[:3, 3] = X @ np.asarray(at, float); h.data.transform(Matrix(T.tolist())); c.more.append(h)
    return lambda *q: np.asarray(at, float) + turn @ (V3(*q) * size)
def hand(c, at, way, up, size=.05):
    """A hand that lies flat: the palm away from `up`."""
    at = np.asarray(at, float); F = np.stack([unit(np.cross(way, up)), unit(up), unit(way)], 1); c.body.ball(at + F @ V3(0, 0, .5 * size), 1, 'M', 8, (.62 * size, .3 * size, .75 * size), F)
    for i in range(4): x = (-.45 + .3 * i) * size; l = (1.0, 1.2, 1.12, .85)[i] * size; c.skin.tube([at + F @ V3(x, 0, 1.0 * size), at + F @ V3(x * 1.05, .03 * size, 1.0 * size + l * .55), at + F @ V3(x * 1.05, -.25 * size, 1.0 * size + l)], [.17 * size, .155 * size, .1 * size], 'M', 6)
    c.skin.tube([at + F @ V3(.5 * size, 0, .3 * size), at + F @ V3(.85 * size, 0, .8 * size), at + F @ V3(.8 * size, -.1 * size, 1.25 * size)], [.2 * size, .17 * size, .1 * size], 'M', 6)

# ---------------------------------------------------------------- the figures
def Eagle(n):
    c = Carving(); b, k = c.body, c.skin; X = (1, 0, 0)
    turn = about((0, 1, 0), 0 if n == 1 else .7); H = V3(0, .53, -.33) if n == 1 else V3(0, .6, -.2); hd = lambda *q: H + turn @ V3(*q)
    c.egg((0, 0, 0), (.17, .35, .2), about(X, -.55 if n == 1 else -.25)); c.limb([(0, .12, -.08), (0, .32, -.17 if n == 1 else -.12), H], [.15, .105, .082]); c.egg(hd(0, .01, -.01), (.082, .078, .108), turn); c.limb([hd(0, 0, -.07), hd(0, -.005, -.14)], [.052, .036]); c.limb([(0, -.2, .1), (0, -.35, .4), (0, -.38, .75)], [.13, .1, .04])
    P = [hd(0, .012, -.1), hd(0, .01, -.17), hd(0, -.03, -.225), hd(0, -.095, -.235)]; k.tube(soft(P, 3), list(np.interp(np.linspace(0, 1, 10), (0, .4, .8, 1), (.05, .042, .022, .004))), 'M', 8); k.tube([hd(0, -.04, -.1), hd(0, -.055, -.16), hd(0, -.06, -.19)], [.036, .025, .006], 'M', 7)
    for s in (-1, 1):
        eye(k, hd(s * .062, .025, -.07), .018, turn @ V3(s, .05, -.55), .3); feather(k, hd(s * .035, .058, -.115), turn @ V3(s * .4, .12, 1), turn @ V3(s * .5, 1, 0), .13, .05, .05, .014)
        for i in range(3): feather(k, hd(s * (.05 + .01 * i), .03 - .04 * i, -.02), turn @ V3(s * .15, -.15 - .25 * i, 1), turn @ V3(s, .1, 0), .11, .045, -.1, .012)
        if n == 1: wing(k, s, (.1, .16, .02), [(0, 0, 0), (.2, .32, .34), (.3, .5, .62)], (14, 14, 12), 1.05)
        else: wing(k, s, (.09, .16, .06), [(0, 0, 0), (.22, .42, .1), (.36, .86, .34)], (15, 14, 13), .95, spread=1.05)
        T = V3(s * .1, -.34, -.16 if n == 1 else -.1); c.limb([(s * .09, -.2, 0), T + V3(0, .05, .05), T], [.085, .06, .035])
        for a in (-.5, 0, .5): d = V3(math.sin(a), -.35, -math.cos(a)); k.tube(soft([T, T + d * .06 + V3(0, .02, 0), T + d * .1, T + d * .115 + V3(0, -.035, 0)], 2), [.022, .021, .019, .019, .013, .009, .003], 'M', 6)
    c.plumage([H + turn @ V3(0, .0, .0), (0, .2, -.12), (0, .02, -.02), (0, -.22, .08)], None, 13, 11, 2.6, (.085, .14), .72)
    for i in range(7): a = (i - 3) * .16; feather(k, (0, -.33, .5), V3(math.sin(a), -.16 - .1 * abs(a), math.cos(a)), (0, 1, 0), .5, .09, .05, .012, 4)
    return c
def Dragon(n):
    c = Carving(); k = c.skin; N = [(0, -.42, .42), (0, -.3, .14), (0, -.06, -.06), (0, .18, -.17), (0, .38, -.33), (0, .46, -.5)] if n == 1 else [(0, -.45, .5), (0, -.42, .1), (0, -.15, -.18), (0, .18, -.12), (0, .45, -.14), (0, .56, -.36), (0, .5, -.55)]
    R = [.2, .19, .165, .14, .115, .1] if n == 1 else [.19, .2, .16, .125, .11, .1, .09]; P = c.limb(N, R, 14, 4); r = np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, len(R)), R); H = V3(*N[-1]); q = lambda *v: H + V3(*v)
    c.egg(q(0, .005, -.07), (.108, .092, .16)); c.limb([q(0, -.0, -.16), q(0, -.03, -.32), q(0, -.045, -.46)], [.082, .062, .052]); c.limb([q(0, -.08, -.04), q(0, -.17, -.2), q(0, -.215, -.37)], [.062, .045, .032])
    for i in range(3): c.push(q(.05, .03, -.24 - .07 * i), (.035, .03, .02), (0, .014, 0))
    c.push(q(.07, .02, -.17), .04, (-.02, -.012, 0))
    for s in (-1, 1):
        c.egg(q(s * .034, -.005, -.485), (.03, .032, .034)); k.tube(soft([q(s * .05, .03, -.47), q(s * .055, .04, -.52), q(s * .035, .02, -.54)], 2), [.006, .012, .013, .01, .005], 'M', 5); eye(k, q(s * .078, .035, -.165), .023, (s, .25, -.6), .34, -s * .2); horn(k, [q(s * .03, .06, -.2), q(s * .075, .085, -.14), q(s * .11, .07, -.06)], .024, 0, 6)
        for i in range(6): z = -.24 - .042 * i; horn(k, [q(s * (.053 - .003 * i), -.045 - .006 * i, z), q(s * .054, -.075 - .006 * i, z - .004), q(s * .05, -.1 - .006 * i, z + .004)], .0125, 0, 5)
        for i in range(5): t = i / 4; at = mix(q(0, -.12, -.14), q(0, -.19, -.35), t); horn(k, [at + V3(s * .04, .02, 0), at + V3(s * .042, .06, -.006)], .011, 0, 5)
        if n == 1:
            horn(k, [q(s * .06, .07, -.02), q(s * .12, .17, .1), q(s * .15, .25, .28), q(s * .13, .25, .44)], .042, 1); horn(k, [q(s * .1, .0, 0), q(s * .16, .02, .1), q(s * .2, .0, .18)], .028)
            for i in range(3): a = -.3 - .4 * i; feather(k, q(s * .09, -.04 - .02 * i, .0), V3(s * .6, math.sin(a), .8), V3(s, .4, -.3), .2 - .03 * i, .07, -.1, .012)
            # wings of skin between long fingers, folded back
            W = [V3(s * .12, .02, .08), V3(s * .24, .33, .28), V3(s * .3, .52, .5)]; k.tube(soft(W, 3), [.06, .055, .05, .042, .038, .034, .036], 'M', 8); horn(k, [W[2], W[2] + V3(s * .02, .09, -.03), W[2] + V3(s * .02, .13, .02)], .03); T = []
            for i in range(5): t = i / 4; e = V3(s * (.4 + .12 * t), .5 - .72 * t, 1.1 - .2 * t * t); F = soft([W[2], mix(W[2], e, .5) + V3(s * .05, .06, 0), e], 4); T.append(F); k.tube(F, list(np.linspace(.026, .007, len(F))), 'M', 6)
            for A, B in zip(T, T[1:]):
                L = [[A[i], mix(A[i], B[i], .5) + V3(-s * .035 * i / len(A), 0, -.05 * (i / len(A)) ** 3), B[i]] for i in range(len(A))]; k.loft([[v[0], v[1] + V3(s * .006, 0, 0), v[2], v[1] - V3(s * .006, 0, 0)] for v in L], 'M')
        else: # of the sea: fins with rays, and long whiskers
            for f, (at, d0, d1, l, m) in enumerate(((q(s * .085, -.01, .0), (.6, .75, .55), (.8, -.6, .6), .3, 6), (V3(s * .14, -.12, -.1), (.55, .5, .8), (.6, -.5, .9), .46, 7))):
                F = []
                for i in range(m): t = i / (m - 1); d = unit(mix(d0, d1, t)) * V3(s, 1, 1); ll = l * (.75 + .45 * math.sin(t * math.pi)); F.append([at + d * ll * u + V3(0, .06 * u * u, 0) for u in (0, .33, .66, 1)]); k.tube(F[-1], [.014, .012, .009, .004], 'M', 5)
                for A, B in zip(F, F[1:]): k.loft([[A[i], mix(A[i], B[i], .5) * 1. - unit(A[-1] - at) * .05 * (i / 3) ** 2 + V3(s * .004, 0, 0), B[i], mix(A[i], B[i], .5) - unit(A[-1] - at) * .05 * (i / 3) ** 2 - V3(s * .004, 0, 0)] for i in range(4)], 'M')
            horn(k, [q(s * .05, -.03, -.46), q(s * .15, -.02, -.52), q(s * .22, -.12, -.42), q(s * .27, -.1, -.28)], .014, 0, 5); horn(k, [q(s * .05, .07, -.03), q(s * .09, .17, .05), q(s * .06, .27, .12)], .03, 1); horn(k, [q(s * .075, .15, .03), q(s * .13, .19, .08), q(s * .15, .25, .13)], .016)
    k.tube(soft([q(0, -.12, -.12), q(0, -.1, -.28), q(0, -.13, -.42), q(0, -.1, -.5)], 3), [.03, .03, .028, .026, .024, .021, .018, .014, .009, .003], 'M', 6, flat=.5)
    m = len(P)
    for i in range(1, m - 1): # scales in rows, plates in front, a crest behind
        t = unit(P[min(i + 1, m - 1)] - P[i - 1]); back = unit(np.cross(V3(1, 0, 0), t)); back = back if back @ V3(0, .5, 1) > 0 else -back; r0 = r[i]; front = -back
        k.loft([[P[i] + front * r0 * (1 + .04 * (1 - abs(u))) * math.cos(u * .85) + V3(math.sin(u * .85) * r0 * 1.02, 0, 0) + t * v + front * o for v, o in ((.034, 0), (.0, .018), (-.034, .022), (-.034, -.01))] for u in np.linspace(-1, 1, 6)], 'M')
        for j in range(5):
            for s in (-1, 1): a = 1.02 + .42 * j + (.21 if i % 2 else 0); o = front * math.cos(a) + V3(s * math.sin(a), 0, 0); feather(k, P[i] + o * r0 * .97 + t * .02, -t + o * .12, o, .085, .078, -.1, .013, 3, .5)
        if n == 1: horn(k, [P[i] + back * r0 * .9, P[i] + back * (r0 + .06) - t * .02, P[i] + back * (r0 + .1) - t * .07], .034, 0, 6)
        else: feather(k, P[i] + back * r0 * .8, back * .8 - t * .7, V3(1, 0, 0), .2, .11, 0, .012); feather(k, P[i] + back * r0 * .8, back * .8 - t * .7, V3(-1, 0, 0), .2, .11, 0, .012)
    c.push(q(0, .05, -.12), (.03, .05, .1), (0, .015, 0)); return c
def Lion(n):
    c = Carving(); k = c.skin; X = (1, 0, 0); H = V3(0, .3, -.3) if n == 1 else V3(0, .2, -.36); q = lambda *v: H + V3(*v) * S; S = 1. if n == 1 else 1.28
    c.egg((0, -.08, .1), (.2, .34, .25), about(X, -.6)); c.egg(H, (.125 * S, .14 * S, .14 * S)); c.limb([H + V3(0, 0, .05), (0, .12, -.05), (0, -.1, .1)], [.15, .19, .2]); c.egg(q(0, -.045, -.125), (.072 * S, .056 * S, .082 * S)); c.limb([q(0, .05, -.1), q(0, .015, -.19)], [.036 * S, .03 * S])
    c.egg(q(0, -.135, -.12), (.052 * S, .03 * S, .066 * S))
    for s in (-1, 1): c.egg(q(s * .034, -.055, -.165), (.04 * S, .034 * S, .046 * S)); c.egg(q(s * .055, .068, -.095), (.04 * S, .02 * S, .04 * S)); c.push(q(s * .052, .035, -.13), .026 * S, (0, 0, .02), False); c.egg(q(s * .105, .15, -.03), (.04 * S, .046 * S, .03 * S)); c.push(q(s * .105, .145, -.062), .022 * S, (0, 0, .024), False)
    k.lathe([(.001, -.02), (.034, -.012), (.03, .008), (0, .014)], 'M', q(0, .012, -.215), about(X, -.3) @ np.diag([S, S, S * .8]), 7); k.box((.004 * S, .05 * S, .01), 'M', q(0, -.03, -.212))
    for s in (-1, 1):
        eye(k, q(s * .052, .036, -.122), .0165 * S, (s * .4, .05, -1), .3, -s * .25); horn(k, [q(s * .03, -.075, -.19), q(s * .031, -.1, -.195), q(s * .029, -.12, -.185)], .0115 * S, 0, 5); horn(k, [q(s * .028, -.115, -.165), q(s * .028, -.09, -.17)], .01 * S, 0, 5)
        for i in range(3): k.ball(q(s * (.03 + .013 * i), -.05 - .008 * i, -.208 + .008 * i), .0045 * S, 'M', 5)
        for i in range(4): horn(k, [q(s * (.008 + .009 * i), -.082, -.202 + .006 * i), q(s * (.008 + .009 * i), -.095, -.2 + .006 * i)], .006 * S, 0, 4)
    k.tube(soft([q(0, -.11, -.08), q(0, -.108, -.16), q(0, -.125, -.2)], 2), [.02 * S, .024 * S, .024 * S, .018 * S, .006 * S], 'M', 6, flat=.45)
    # The mane: a full shape all around the head and down the chest, and on it flat tresses that cover each other from the face backward.
    M, R = H + V3(0, -.03, .12) * S, V3(.235, .275, .2) * S; B, Q = H + V3(0, -.25, .15) * S, V3(.185, .24, .17) * S; c.egg(M, R * .97); c.egg(B, Q * .97)
    def on(C, r, t, a, up): d = V3(math.sin(t) * math.sin(a), math.sin(t) * math.cos(a), -math.cos(t)); m = unit(d / r); return C + d * r + m * up * S, m
    def down(C, r, h, a, up): d = V3(math.sqrt(max(1 - h * h, .01)) * math.sin(a), h, -math.sqrt(max(1 - h * h, .01)) * math.cos(a)); m = unit(d / r); return C + d * r + m * up * S, m
    for row in (2, 1, 0): # on the chest, down to a point
        m = (11, 12, 9)[row]
        for i in range(m): b0 = ((i + .5 * (row % 2) + .25) / m * 2 - 1) * 2.5; h = (.45, .02, -.42)[row]; wave = rnd(-.1, .1); q5 = [down(B, Q, max(h - .17 * j * (1.1 - .1 * abs(b0)), -.99), b0 * (1 - .07 * j) + wave * math.sin(j * 1.5), (-.012, .012, .02, .022, .034)[j]) for j in range(5)]; tress(k, [v[0] for v in q5], [v[1] for v in q5], .062 * S, .024 * S)
    for row in range(5, -1, -1):
        m = (13, 16, 17, 16, 13, 8)[row]; t0 = (.86, 1.15, 1.47, 1.8, 2.14, 2.5)[row]; long = (.62, .7, .74, .74, .7, .5)[row]
        for i in range(m):
            a0 = math.tau * (i + .5 * (row % 2)) / m; bend = rnd(.8, 1.2); T5 = []
            for j in range(6): v = j / 5; a = a0 + (.34 * v * math.sin(a0) + .1 * math.sin(v * 5.5) * bend) * (1 if row else .6); T5.append(on(M, R, min(t0 + long * v * rnd(.99, 1.01), 3.05), a, (-.014, .012, .022, .022, .024, .044 + .01 * bend)[j]))
            tress(k, [v[0] for v in T5], [v[1] for v in T5], (.056, .062, .066, .066, .062, .056)[row] * S, .027 * S)
    for s in (-1, 1):
        if n == 1: # leaning forward on its paws
            c.limb([(s * .13, -.1, 0), (s * .18, -.28, -.18), (s * .15, -.21, -.44)], [.1, .07, .05]); c.egg((s * .15, -.21, -.5), (.062, .045, .075))
            for i in range(4): x = s * .15 + (-.045 + .03 * i); c.egg((x, -.222, -.56), (.018, .024, .03)); horn(k, [(x, -.215, -.58), (x, -.232, -.603), (x, -.25, -.6)], .009, 0, 5)
            for i in range(3): lock(k, [(s * (.19 + .01 * i), -.24 + .05 * i, -.12 + .04 * i), (s * .22, -.3 + .05 * i, -.06 + .04 * i), (s * .23, -.34 + .05 * i, .02 + .04 * i)], .02)
    if n == 1: c.limb([(0, -.25, .25), (0, -.38, .5), (0, -.4, .8)], [.18, .12, .05]); base_scrolls(c)
    else: # a crown, and leaves that it looks out of
        for i in range(12): a = i / 12 * math.tau; o = V3(math.sin(a) * .1, 0, math.cos(a) * .1) * S; feather(k, q(0, .145, .0) + o, V3(o[0], .42 if i % 2 else .3, o[2]), o, .12 if i % 2 else .085, .05, .15, .012); k.ball(q(0, .15, 0) + o * 1.08, .012, 'M', 5)
        k.ring(.105 * S, .017, 'M', q(0, .14, 0), sides=20, around=6)
        for s in (-1, 1):
            for i in range(6): t = i / 5; feather(k, (s * .12, -.25 - .05 * t, -.05 + .15 * i), V3(s * (.55 - .3 * t), .5 - .9 * t, .8), V3(s, .3, -.4), .42 - .1 * t, .19, -.25, .022, 5); lock(k, [(s * .12, -.25 - .05 * t, -.05 + .15 * i), (s * .2, -.2 - .1 * t, .06 + .15 * i), (s * .3, -.15 - .3 * t, .2 + .15 * i)], .012)
        c.limb([(0, -.2, .15), (0, -.36, .45), (0, -.38, .85)], [.2, .14, .05]); base_scrolls(c, 1.1)
    return c
def fish_tail(c, path, r, up=(0, 1, 0), fan=.34, rows=True):
    """A tail with scales, and a fin at its end."""
    k = c.skin; P = c.limb(path, r, 12, 4); R = np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, len(r)), r); m = len(P)
    for i in range(1, m - 1):
        t = unit(P[i + 1] - P[i - 1]); u = unit(np.cross(t, V3(1, 0, 0) if abs(t[0]) < .8 else V3(0, 1, 0))); w = np.cross(t, u); q = max(7, int(R[i] * 75))
        for j in range(q): a = (j + .5 * (i % 2)) / q * math.tau; o = u * math.cos(a) + w * math.sin(a); feather(k, P[i] + o * R[i] * .98 - t * .02, t + o * .1, o, .09, R[i] * 6.6 / q, -.1, .011, 3, .55)
    e = P[-1]; d = unit(P[-1] - P[-2]); u = unit(np.asarray(up) - d * (np.asarray(up) @ d))
    for s in (-1, 1):
        for i in range(5): a = s * (.12 + .24 * i); w = unit(d * math.cos(a) + u * math.sin(a)); feather(k, e - d * .03, w, np.cross(d, u), fan * (.62 + .12 * i), .09, .1 * s, .015, 4); feather(k, e - d * .03, w, -np.cross(d, u), fan * (.62 + .12 * i), .09, -.1 * s, .015, 4)
def Horse(n):
    c = Carving(); k = c.skin; N = [(0, -.3, .3), (0, -.14, .05), (0, .12, -.12), (0, .38, -.24), (0, .52, -.32)] if n == 1 else [(0, -.35, .25), (0, -.2, -.08), (0, .08, -.2), (0, .36, -.16), (0, .56, -.2)]
    c.limb(N, [.21, .2, .155, .115, .09]); H = V3(*N[-1]); T = about((1, 0, 0), 0 if n == 1 else .55); q = lambda *v: H + T @ V3(*v); c.egg(q(0, .0, -.05), (.078, .092, .11), T); c.limb([q(0, -.02, -.1), q(0, -.12, -.2), q(0, -.225, -.3)], [.07, .05, .042]); c.egg(q(0, -.24, -.325), (.045, .04, .048), T); c.limb([q(0, -.085, -.06), q(0, -.17, -.17), q(0, -.255, -.285)], [.055, .034, .028])
    for s in (-1, 1):
        c.egg(q(s * .042, -.06, -.06), (.035, .06, .06), T); c.push(q(s * .04, -.23, -.355), .014, (0, .01, .012), False); k.ring(.013, .005, 'M', q(s * .036, -.228, -.355), T @ about((0, 0, 1), s * .9) @ about((1, 0, 0), 1.2), 8, 4); eye(k, q(s * .064, .0, -.125), .02, T @ V3(s, .1, -.5), .3, -s * .3)
        feather(k, q(s * .04, .075, -.03), T @ V3(s * .15, 1, .1), T @ V3(s * .3, 0, -1), .13, .05, .1, .02); lock(k, [q(s * .075, -.02, -.1), q(s * .06, -.1, -.17), q(s * .05, -.18, -.25)], .008); lock(k, [q(s * .01, -.255, -.36), q(s * .036, -.262, -.33), q(s * .044, -.25, -.29)], .006, 4)
    crest = [np.array([np.interp(t, np.linspace(0, 1, 5), [v[a] for v in N[::-1]]) for a in range(3)]) + V3(0, .055 - .03 * t, .055 + .075 * t) for t in np.linspace(.02, .92, 9)]; c.limb(crest, [.03, .045, .05, .05, .04], 8, 2)
    for i in range(15): # the mane flies back in one wave, tress upon tress
        t = i / 14; at = V3(*[np.interp(t, np.linspace(0, 1, 9), [v[a] for v in crest]) for a in range(3)]); l = (.8 + .35 * math.sin(math.pi * t)) * rnd(.94, 1.08); y = lambda v: .05 * math.sin(v * 5.2 + .5) - .05 * v - .02 * t
        for s in (-1, 1): z = np.linspace(0, 1, 7); tress(k, [at + V3(s * (.012 + .05 * math.sin(math.pi * min(v * 1.3, 1)) + .012 * v), (y(v) - y(0)) * l + (.012 if s > 0 else 0), (.42 * v - .02) * l) for v in z], [V3(s, .35, 0)] * 7, .062, .026)
    for i in range(5): s = (i - 2) * .02; lock(k, [q(s * .5, .09, .0), q(s, .1, -.08), q(s * 1.6, .03, -.15), q(s * 2, -.02 - .01 * i, -.17)], .019)
    for s in (-1, 1):
        L = [(s * .1, -.12, -.08), (s * .16, -.02, -.34), (s * .15, -.24, -.42), (s * .15, -.33, -.38)] if (n == 1 or s > 0) else [(s * .1, -.15, -.1), (s * .16, -.2, -.36), (s * .15, -.42, -.36), (s * .15, -.48, -.29)]
        c.limb(L[:2], [.085, .052], 10); c.limb(L[1:3], [.05, .03], 8); c.limb(L[2:], [.03, .038], 8); f = V3(*L[3]); k.lathe([(.047, -.035), (.036, .02), (.03, .03)], 'M', f, about((1, 0, 0), .5), 8)
        for i in range(4): a = (i - 1.5) * .5; feather(k, f + V3(0, .03, .015), V3(s * .3 + math.sin(a) * .5, .25, 1), V3(s, .3, 0), .13, .05, .1, .012) # little fins for fetlocks
        for i in range(5): a = .9 - .4 * i; feather(k, (s * .16, -.12, .1), V3(s * .5, math.sin(a), 1.2), V3(s, .2, -.4), .36 - .02 * abs(i - 2), .1, -.12, .014, 4)
    fish_tail(c, [(0, -.26, .22), (0, -.44, .5), (0, -.42, .85), (0, -.2, 1.02), (0, -.02, .95)] if n == 1 else [(0, -.3, .2), (0, -.44, .45), (0, -.36, .8), (0, -.4, 1.05)], [.2, .17, .11, .07, .04] if n == 1 else [.21, .17, .1, .045], (0, 0, 1) if n == 1 else (0, 1, 0)); return c
def Serpent(n):
    c = Carving(); k = c.skin
    if n == 1: N = [(0, -.55, .75), (0, -.42, .42), (0, -.12, .24), (0, .12, .02), (0, .02, -.2), (0, -.16, -.36), (0, -.12, -.56), (0, .1, -.68), (0, .3, -.7), (0, .43, -.78)]; R = [.17, .165, .155, .145, .135, .125, .11, .1, .088, .08]
    else: N = [(0, -.5, .85), (.02, -.42, .5), (.17, -.3, .2), (.06, -.2, -.12), (-.17, -.08, .02), (-.1, .06, .26), (.13, .18, .16), (.1, .3, -.12), (0, .44, -.28), (0, .56, -.42)]; R = [.14, .14, .135, .13, .125, .12, .11, .1, .088, .08]
    P = c.limb(N, R, 12, 4); r = np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, len(R)), R); H = V3(*N[-1]); q = lambda *v: H + V3(*v); m = len(P); c.egg(q(0, .01, -.1), (.094, .058, .14)); c.limb([q(0, 0, -.16), q(0, -.015, -.27), q(0, -.03, -.32)], [.058, .042, .03]); c.limb([q(0, -.05, -.08), q(0, -.13, -.18), q(0, -.17, -.29)], [.046, .03, .02])
    for s in (-1, 1):
        eye(k, q(s * .066, .04, -.15), .019, (s, .3, -.5), .34, -s * .3); horn(k, [q(s * .03, -.035, -.29), q(s * .032, -.08, -.305), q(s * .03, -.125, -.285)], .012, 0, 6); horn(k, [q(s * .02, -.15, -.26), q(s * .02, -.11, -.27)], .009, 0, 5); feather(k, q(s * .03, .055, -.22), V3(s * .35, .1, 1), V3(s * .4, 1, 0), .16, .05, .06, .015); k.ball(q(s * .02, .0, -.335), .008, 'M', 5)
        if n == 1: # a frill of rays
            F = []
            for i in range(6): a = .1 + .52 * i; d = unit(V3(s * math.sin(a), math.cos(a), .75)); e = q(0, 0, .0) + V3(s * math.sin(a), math.cos(a), 0) * .055; l = .27 if i % 2 == 0 else .23; F.append([e, e + d * l * .5, e + d * l + V3(0, 0, .03)]); k.tube(F[-1], [.016, .012, .004], 'M', 5)
            for A, B in zip(F, F[1:]): k.loft([[A[i], mix(A[i], B[i], .5) + V3(0, 0, .035 * i / 2 + .005), B[i], mix(A[i], B[i], .5) + V3(0, 0, .035 * i / 2 - .005)] for i in range(3)], 'M')
        else: # ribs of a hood
            for i in range(9): t = i / 8; at = mix(q(0, .03, -.02), (.06, .28, -.1), t); w = .17 * math.sin(math.pi * (.15 + .8 * t)); lock(k, [at + V3(s * .04, 0, .0), at + V3(s * (.05 + w * .6), .02, .0), at + V3(s * (.04 + w), -.03, .02)], .02, 5, .6)
    if n == 2:
        for t, w in ((.15, .1), (.4, .165), (.62, .17), (.82, .13)): c.egg(mix(q(0, .0, .02), (.07, .28, -.09), t), (w, .045, .1), facing(V3(.07, .28, -.09) - q(0, 0, 0)))
    k.tube(soft([q(0, -.06, -.16), q(0, -.07, -.3), q(0, -.05, -.4)], 2), [.014, .013, .012, .01, .008], 'M', 5, flat=.5)
    for s in (-1, 1): horn(k, [q(0, -.05, -.39), q(s * .02, -.045, -.43), q(s * .045, -.06, -.47)], .008, 0, 4)
    for i in range(1, m - 2):
        t = unit(P[i + 1] - P[i - 1]); u = unit(np.cross(V3(1, 0, 0), t) if n == 1 else V3(0, 1, 0) - t * t[1]); u = u if n == 2 or i > 0 and u @ V3(0, 1, .4) > 0 or True else -u; w = np.cross(t, u); r0 = r[i]
        for j in range(9): a = (j - 4 + .5 * (i % 2)) * .5; o = u * math.cos(a) + w * math.sin(a); feather(k, P[i] + o * r0 * .975 + t * .03, -t + o * .1, o, .1, r0 * .62, -.08, .011, 3, .5)
        k.loft([[P[i] - u * r0 * 1.0 * math.cos(b) + w * math.sin(b) * r0 * 1.0 + t * v - u * o_ for v, o_ in ((.03, 0), (0, .012), (-.03, .016), (-.03, -.01))] for b in np.linspace(-.8, .8, 5)], 'M')
        if n == 1 and i % 2 == 0: horn(k, [P[i] + u * r0 * .9, P[i] + u * (r0 + .05), P[i] + u * (r0 + .085) - t * .05], .028, 0, 6)
    return c
def Swan(n):
    c = Carving(); k = c.skin; c.egg((0, -.16, .2), (.2, .22, .38), about((1, 0, 0), .3)); N = [(0, -.12, -.08), (0, .0, -.32), (0, .2, -.4), (0, .4, -.3), (0, .58, -.3), (0, .63, -.42)] if n == 1 else [(0, -.1, -.05), (0, .04, -.3), (0, .22, -.42), (0, .36, -.54), (0, .44, -.72)]
    P = c.limb(N, [.15, .105, .075, .06, .054, .052] if n == 1 else [.15, .11, .08, .062, .055], 12); H = V3(*N[-1]) + V3(0, -.005, -.05); q = lambda *v: H + V3(*v); D = V3(0, -.42, -.9) if n == 1 else V3(0, -.25, -.97); c.egg(H, (.052, .053, .078)); k.tube([H + D * t + V3(0, h, 0) for t, h in ((.04, .005), (.1, 0), (.17, -.004), (.215, -.012))], [.036, .031, .025, .008], 'M', 8, flat=1.15); k.ball(H + D * .07 + V3(0, .032, 0), .02, 'M', 7)
    for s in (-1, 1):
        eye(k, q(s * .042, .014, -.025), .0115, (s, .1, -.4), .35); lock(k, [H + D * .05 + V3(s * .034, -.002, 0), H + D * .13 + V3(s * .028, -.006, 0), H + D * .2 + V3(s * .014, -.01, 0)], .004, 4)
        if n == 1: wing(k, s, (.13, .06, .04), [(0, 0, 0), (.14, .22, .3), (.2, .2, .62)], (13, 13, 12), 1.12, spread=1.)
        else: wing(k, s, (.12, .04, .06), [(0, 0, 0), (.2, .36, .18), (.34, .72, .5)], (15, 14, 13), 1.08, spread=1.)
    c.plumage([(0, .0, -.25), (0, -.1, -.05), (0, -.16, .2), (0, -.2, .5)], None, 12, 13, 3.1, (.1, .17), .72)
    for i in range(7): a = (i - 3) * .2; feather(k, (0, -.22, .42), V3(math.sin(a), .1 - .1 * abs(a), math.cos(a)), (0, 1, 0), .42, .1, .1, .014, 4)
    C = V3(0, .09, -.365) if n == 1 else V3(0, .06, -.31); F = facing((0, .8, -.3) if n == 1 else (0, .7, -.5))[:, [0, 2, 1]] * V3(1, 1, -1) # a crown around its neck
    k.ring(.112, .015, 'M', C, F, 20, 6)
    for i in range(9): a = i / 9 * math.tau; o = V3(math.cos(a), 0, math.sin(a)); k.ball(C + F @ (o * .127), .012, 'M', 5); feather(k, C + F @ (o * .112), F @ (o * .35 + V3(0, 1, 0)), F @ o, .085, .045, .1, .012); k.ball(C + F @ (o * .145 + V3(0, .09, 0)), .011, 'M', 5)
    c.limb([(0, -.25, .3), (0, -.4, .55), (0, -.42, .85)], [.17, .12, .05]); base_scrolls(c); return c
def Skull(n):
    c = Carving(); k = c.skin; J = 0. if n == 1 else .055; c.egg((0, .22, -.34), (.215, .23, .26)); c.egg((0, .06, -.47), (.125, .11, .11)); c.egg((0, .3, -.5), (.16, .1, .09))
    for s in (-1, 1):
        c.limb([(s * .11, .11, -.52), (s * .175, .105, -.42), (s * .19, .13, -.28)], [.036, .03, .022]); c.limb([(s * .03, .275, -.592), (s * .1, .285, -.58), (s * .165, .22, -.5)], [.02, .034, .028]); c.limb([(s * .17, .1, -.26), (s * .155, -.04 - J, -.3), (s * .1, -.12 - J, -.44), (0, -.13 - J, -.525)], [.035, .038, .036, .042])
        c.push((s * .088, .192, -.6), (.055, .052, .12), (0, 0, .17), False); c.push((s * .2, .2, -.4), (.05, .1, .08), (-s * .035, 0, 0), False); c.push((s * .022, .095, -.6), (.017, .035, .07), (0, 0, .07), False); c.push((s * .1, .0, -.5), (.03, .035, .05), (-s * .02, 0, .02), False)
        for i in range(5): # teeth
            x = .013 + .026 * i; z = -.573 + 3.4 * x * x; k.lathe([(.009, -.006), (.0125, .012), (.0105, .036), (.006, .042)], 'M', (s * x, -.043, z), about((0, 1, 0), -s * x * 4), 6, (1, .75)); k.lathe([(.008, .04), (.0115, .025), (.0095, 0), (.006, -.004)], 'M', (s * x * .95, -.083 - J, z + .014), about((0, 1, 0), -s * x * 4), 6, (1, .75))
    c.push((0, .13, -.6), (.012, .03, .06), (0, 0, .05)); cr = [V3(.02, .44, -.42), V3(.05, .39, -.52), V3(.035, .36, -.555), V3(.07, .32, -.578)]; k.tube([v + V3(0, .004, 0) for v in cr], [.002, .004, .004, .002], 'M', 4)
    if n == 1: # bones behind it, and a scarf that flies back
        for s in (-1, 1):
            for up in (1, -1):
                a, b = V3(-s * .02, -.02, -.1), V3(s * .5, .38 if up > 0 else -.36, .05); d = unit(b - a); w = unit(np.cross(d, (0, 0, 1))); k.tube([mix(a, b, t) for t in (0, .35, .75, 1.)], [.034, .03, .032, .044], 'M', 9)
                for e in (-1, 1): k.ball(b + d * .03 + w * e * .042, .046, 'M', 8)
        for i in range(5): h = .3 + .032 * i; r = [.218, .219, .214, .2, .175][i]; k.tube([(math.sin(a) * r * 1.02, h + .06 * math.cos(a) + .008 * math.sin(a * 5 + i), -.34 - math.cos(a) * r * 1.22) for a in np.linspace(0, math.tau, 22, endpoint=False)], .025, 'M', 6, closed=True)
        k.ball((.06, .31, -.06), .05, 'M', 8)
        for x, h, l in ((.05, .28, .62), (.1, .2, .5), (.02, .22, .4)): Q = soft([(x, .3, -.06), (x + .05, h, .1), (x + .02, h + .05, .1 + l * .5), (x + .09, h - .02, .1 + l)], 4); k.beam(Q, (0, 1, .2), .1, .016, 'M', OCT(.2), taper=[.45 + .55 * i / (len(Q) - 1) for i in range(len(Q))])
        c.limb([(0, -.05, -.18), (0, -.3, .15), (0, -.42, .6)], [.12, .13, .05]); base_scrolls(c, .9)
    else: # a crown, and rope and weed around it
        for i in range(10): a = i / 10 * math.tau; o = V3(math.sin(a), 0, math.cos(a)); at = V3(0, .355, -.34) + o * V3(.195, 0, .235); feather(k, at, o * .3 + V3(0, 1, 0), o, .19 if i % 2 else .12, .095, .08, .016); k.ball(at + o * .02 + V3(0, .02, 0), .017, 'M', 6); k.ball(at + o * .06 + V3(0, .2 if i % 2 else .125, 0), .017, 'M', 6)
        k.tube([(math.sin(a) * .205, .35, -.34 + math.cos(a) * .245) for a in np.linspace(0, math.tau, 26, endpoint=False)], .022, 'M', 6, closed=True)
        for j in range(3): k.tube([(math.sin(a) * (.17 + .02 * j) + .012 * math.sin(a * 9 + j), -.24 - .055 * j + .012 * math.cos(a * 9 + j), -.3 + math.cos(a) * (.19 + .02 * j) + .1 * j) for a in np.linspace(0, math.tau, 44, endpoint=False)], .024, 'M', 5, closed=True)
        for s in (-1, 1):
            for i in range(9): t = i / 8; lock(k, [(s * .16, -.12 - .2 * t, -.2 + .1 * i), (s * (.24 + .05 * math.sin(i)), -.16 - .2 * t, -.05 + .1 * i), (s * .2, -.24 - .12 * t, .1 + .1 * i), (s * .3, -.2 - .16 * t, .25 + .09 * i)], .032, 5, .55)
        c.limb([(0, .0, -.25), (0, -.25, -.1), (0, -.4, .3), (0, -.42, .7)], [.12, .15, .14, .05])
    return c
def folds(c, top, bottom, r0, r1, count, wave=.1, spread=math.tau, turn0=0.):
    """The folds of a long robe, from the belt down."""
    for i in range(count):
        a = turn0 + spread * i / count; o0, o1 = V3(math.sin(a), 0, -math.cos(a)), V3(math.sin(a + rnd(-.1, .1)), 0, -math.cos(a)); A, B = np.asarray(top) + o0 * r0, np.asarray(bottom) + o1 * r1; m1, m2 = mix(A, B, .35) + o0 * .025, mix(A, B, .7) + o1 * .01 + V3(rnd(-.02, .02), 0, 0); lock(c.skin, [A, m1, m2, B, B + V3(0, -.02, wave)], rnd(.026, .04), 5, .8, 4)
def Spirit(n):
    """A spirit of the sea in a long robe, her hair like waves."""
    c = Carving(); k = c.skin; lean = -.2; W, C, H = V3(0, -.12, .06), V3(0, .16, -.1), V3(0, .47, -.25)
    c.limb([(0, -.55, .62), (0, -.42, .3), W, (0, .04, -.03), C], [.09, .17, .135, .118, .14], 14); c.egg(C + V3(0, .04, 0), (.17, .115, .118), about((1, 0, 0), lean)); c.limb([C + V3(0, .1, -.02), H + V3(0, -.1, .04)], [.062, .05], 10)
    folds(c, W + V3(0, .0, 0), (0, -.55, .5), .125, .13, 13, .16); k.tube([W + V3(math.sin(a) * .15, .035 * math.cos(a) + .02, -math.cos(a) * .15) for a in np.linspace(0, math.tau, 20, endpoint=False)], .017, 'M', 6, closed=True)
    for i in range(7): t = (i - 3) / 3; lock(k, [C + V3(t * .17, .1 - .02 * abs(t), -.05 - .07 * (1 - t * t)), C + V3(t * .1, .0, -.125 - .01 * (1 - t * t)), C + V3(t * .06, -.12, -.1), W + V3(t * .06, .06, -.13)], .024, 5, .7) # the robe is gathered at the belt
    k.tube([C + V3(math.sin(a) * .125, .105 + .02 * math.cos(a), -.02 - math.cos(a) * .1) for a in np.linspace(0, math.tau, 18, endpoint=False)], .016, 'M', 6, closed=True)
    at = set_head(c, H, about((1, 0, 0), -.12 if n == 1 else .1), .13)
    if n == 1: # her arms are folded around a shell
        for s in (-1, 1): c.limb([C + V3(s * .165, .06, -.0), C + V3(s * .23, -.09, -.06), C + V3(s * .12, -.1, -.19)], [.056, .046, .036], 10); hand(c, C + V3(s * .115, -.1, -.195), V3(-s, .22, -.25), V3(0, .15, -1), .048); [lock(k, [C + V3(s * .16, .1, .0), C + V3(s * (.2 + .02 * i), 0, -.03 + .02 * i), C + V3(s * .235, -.1, -.03 + .03 * i), C + V3(s * .22, -.2, .05 + .04 * i)], .022, 5) for i in range(3)]
        S = C + V3(0, -.055, -.225)
        for i in range(9): a = (i - 4) * .3; feather(k, S + V3(0, -.06, .0), V3(math.sin(a), math.cos(a), -.1), (0, .1, -1), .125, .04, .12, .018)
    else: # her arms reach back, and hold a wide veil
        for s in (-1, 1):
            E, F = C + V3(s * .26, -.02, .16), C + V3(s * .34, .02, .42); c.limb([C + V3(s * .16, .06, .01), E, F], [.056, .044, .032], 10); hand(c, F, V3(s * .25, .1, 1), V3(0, 1, 0), .046)
            for i in range(9): t = i / 8; a0 = mix(C + V3(s * .17, .06, .03), F, t); lock(k, [a0, a0 + V3(s * .03, -.12 - .05 * math.sin(i), .06), a0 + V3(s * .01, -.26, .16), a0 + V3(s * .05, -.38 - .05 * t, .3)], .034, 5, .6, 4)
    for i in range(34): # hair
        a = lerp(-2.0, 2.0, i / 33); s = 1 if a > 0 else -1; o = V3(math.sin(a), math.cos(a), 0); R = at(o[0] * .72, .12 + o[1] * .86, -.42 + .35 * abs(math.sin(a))); l = rnd(.85, 1.2); w = .06 * math.sin(i * 2.1); low = max(0, -o[1])
        ph = i * 1.9; lock(k, [R, at(o[0] * .98, .1 + o[1] * 1.08, .3), at(o[0] * 1.02, -.35 + o[1] * .8, 1.0) + V3(w * .4, 0, 0), H + V3(o[0] * .19 * l + w * .6, -.19 + o[1] * .07 + .02 * math.sin(ph), .2 * l), H + V3(o[0] * .24 - w * .6, -.27 + o[1] * .09 - .03 * math.sin(ph), .33 * l), H + V3(o[0] * .24 + w * .5, -.27 + o[1] * .13 + .03 * math.sin(ph), .47 * l), H + V3(o[0] * .29 - w * .4, -.33 + o[1] * .15, .6 * l), H + V3(o[0] * .26 + w * .5, -.27 + o[1] * .16 + .04 * math.sin(ph), .68 * l)], .034, 5, .75, 2)
    for i in range(7): a = (i - 3) * .36; feather(k, at(math.sin(a) * .66, .62 + .2 * math.cos(a), -.55 + .2 * abs(a)), V3(math.sin(a) * .5, 1, -.1), V3(math.sin(a) * .4, 0, -1), (.1, .075)[i % 2], .035, .1, .01); k.ball(at(math.sin(a) * .7, .62 + .2 * math.cos(a), -.6 + .2 * abs(a)), .011, 'M', 5)
    for s in (-1, 1):
        for i in range(4): scroll(k, (s * (.13 + .02 * i), -.4 - .03 * i, .1 + .19 * i), about((0, 1, 0), s * math.pi / 2), .075, .022, 1.3, [(.02, -.085), (-.05, -.115), (-.13, -.1), (-.2, -.05)]) # waves at her feet
    return c
def SeaKing(n):
    c = Carving(); k = c.skin; C, H = V3(0, .08, -.06), V3(0, .4, -.24)
    c.limb([(0, -.5, .6), (0, -.42, .25), (0, -.18, .05), C], [.1, .2, .17, .18], 14); c.egg(C + V3(0, .06, 0), (.24, .14, .15), about((1, 0, 0), -.25)); c.limb([C + V3(0, .1, -.02), H + V3(0, -.08, .03)], [.09, .075], 10); at = set_head(c, H, about((1, 0, 0), -.1 if n == 1 else -.02) @ about((0, 1, 0), 0 if n == 1 else .3), .15, 1.)
    for i in range(30): # hair
        a = lerp(-2.1, 2.1, i / 29); o = V3(math.sin(a), math.cos(a), 0); w = .05 * math.sin(i * 1.7); l = rnd(.85, 1.15); lock(k, [at(o[0] * .74, .12 + o[1] * .86, -.35 + .3 * abs(math.sin(a))), at(o[0] * .98, .1 + o[1] * 1.05, .3), at(o[0] * 1.02, -.3 + o[1] * .85, 1.) + V3(w, 0, 0), H + V3(o[0] * .24 + w, -.12 + o[1] * .1, .32 * l), H + V3(o[0] * .27 - w, -.1 + o[1] * .14, .48 * l)], .036, 5, .75)
    for row in range(4): # a beard like falling water
        m = 11 - row
        for i in range(m): t = (i / (m - 1) - .5) * 2; R = at(t * (.6 - .08 * row), -.42 - .12 * row - .16 * (1 - t * t), -.42 - .33 * (1 - t * t)); w = .025 * math.sin(i * 2.3 + row); l = (.34 - .05 * row) * (1 - .3 * abs(t)) * rnd(.9, 1.1); lock(k, [R, R + V3(t * .03 + w, -.3 * l, -.04), R + V3(t * .06 - w, -.68 * l, -.02), R + V3(t * .05 + w, -l, .01), R + V3(t * .05 + w * 2.4, -l * 1.06, -.035)], .026, 5, .8, 4)
    for s in (-1, 1): [lock(k, [at(s * .04, -.31, -1.0), at(s * .25, -.33 - .05 * j, -.95), at(s * .42, -.5 - .1 * j, -.8), at(s * .52, -.44 - .16 * j, -.74)], .017, 5) for j in range(2)]
    k.tube([at(math.sin(a) * .8, .56, math.cos(a) * .9) for a in np.linspace(0, math.tau, 22, endpoint=False)], .018, 'M', 6, closed=True)
    for i in range(9): # a crown of shells and coral
        a = math.pi + (i - 4) * .5; o = V3(math.sin(a), 0, math.cos(a)); q0 = at(o[0] * .82, .58, o[2] * .92)
        if i % 2 == 0: [feather(k, q0, V3(o[0] * .3 + math.cos(a) * e * .5, 1, o[2] * .3 - math.sin(a) * e * .5), o, .125 - .02 * abs(e), .045, .1, .012) for e in (-1, 0, 1)]
        else: horn(k, [q0, q0 + V3(o[0] * .03, .08, o[2] * .03), q0 + V3(o[0] * .02 + .02, .15, o[2] * .03)], .018); horn(k, [q0 + V3(0, .05, 0), q0 + V3(.035, .1, 0)], .012, 0, 5)
    if n == 1: # his arms are crossed
        for s in (-1, 1): z = -.2 - (.055 if s > 0 else 0); h = -.12 + (.05 if s > 0 else 0); c.limb([C + V3(s * .23, .07, .0), C + V3(s * .3, -.12, -.08), C + V3(s * .02, h, z)], [.085, .068, .05], 10); hand(c, C + V3(-s * .02, h, z), V3(-s, .1, .15), V3(0, .1, -1), .06); [k.tube([C + V3(s * x + math.cos(a) * .0, h * .9 + math.cos(a) * .062, z * .92 + math.sin(a) * .062) for a in np.linspace(0, math.tau, 10, endpoint=False)], .013, 'M', 5, closed=True) for x in (.11, .14)]
    else: # he blows into a great shell
        A, B = C + V3(.23, .07, 0), at(.0, -.5, -1.15); c.limb([A, C + V3(.33, .0, -.2), B + V3(.07, -.03, -.05)], [.085, .066, .045], 10); hand(c, B + V3(.08, -.03, -.04), V3(-.8, .2, -.5), V3(.3, .1, -1), .055); d = unit(V3(-.3, .25, -.9)); u = unit(np.cross(d, (0, 1, 0))); v = np.cross(u, d); Q = [B + d * .34 * t + (u * math.cos(t * 16) + v * math.sin(t * 16)) * .03 * t for t in np.linspace(0, 1, 20)]
        line = [(.0, 0), (.014, .005), (.018, .05)]
        for t in np.linspace(0, 1, 7): line += [(.02 + .06 * t, .07 + .21 * t), (.034 + .085 * t, .09 + .21 * t), (.026 + .07 * t, .1 + .21 * t)]
        k.lathe(line[:-1] + [(.11, .33), (.135, .37), (.12, .365), (.07, .3), (0, .27)], 'M', B, upto(d), 13); c.limb([C + V3(-.23, .07, 0), C + V3(-.33, -.1, .1), C + V3(-.26, -.24, .3)], [.085, .066, .045], 10); hand(c, C + V3(-.26, -.24, .3), V3(.1, -.4, 1), V3(-1, .1, 0), .055)
        for i in range(12): o = u * math.cos(i * 1.05) + v * math.sin(i * 1.05); e = B + d * (.09 + .018 * i) + o * (.032 + .0072 * i); horn(k, [e, e + o * .03 + d * .012, e + o * .05 + d * .035], .013, 0, 5)
    for i in range(9): t = (i - 4) / 4; lock(k, [C + V3(t * .24, .13 - .03 * abs(t), -.02 - .06 * (1 - t * t)), C + V3(t * .2, .0, -.13 - .02 * (1 - t * t)), C + V3(t * .13, -.18, -.12), (t * .12, -.28, -.1)], .034, 5, .7) # his cloak
    fish_tail(c, [(0, -.2, .05), (0, -.42, .2), (0, -.5, .55), (0, -.34, .92), (0, -.42, 1.08)], [.18, .2, .16, .08, .04], (0, 1, 0), .36); return c

KINDS = dict(Eagle=Eagle, Dragon=Dragon, Lion=Lion, Horse=Horse, Serpent=Serpent, Swan=Swan, Skull=Skull, Spirit=Spirit, SeaKing=SeaKing)
if __name__ == '__main__':
    for name, f in KINDS.items():
        for n in (1, 2):
            if ARGS and not any(a in (name, f'{name}_{n}') for a in ARGS): continue
            reset(70 + n); c = f(n); o = c.make('figure', 'Gold@figure' if n == 1 else 'WoodPale@figure'); shaded([o], 24, .16, .25); save(f'Ship/Figure{name}_{n}', [o])
