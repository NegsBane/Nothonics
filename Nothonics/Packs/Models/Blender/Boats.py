"""Boats and wrecks: bl.sh Boats.py [RowBoat Raft_2 …]
The front of a boat is its bow (engine +z); it stands on its keel at 0. The empty `water` is as high as the water reaches when it swims.
Nodes: oar1, oar2, paddle1 … turn where they are held; rudder turns around y; the rest is `boat`. Empties: seat1 …, light."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from SeaTools import *
from ShipRig import block, coil
import Figureheads as FH

class Hull:
    """The lines of a boat: t from the stern (-1) to the bow (1), v from the keel (0) to the edge (1)."""
    def __init__(s, L, B, D, full=2.2, k=.42, sheer=(.12, .22), rise=(.05, .1), rake=(.05, .22), stern=-1., ends=1.05, post=.03, aft=None):
        s.L, s.B, s.D, s.full, s.k, s.sheer, s.rise, s.rake, s.stern, s.ends, s.post, s.aft = L, B, D, full, k, sheer, rise, rake, stern, ends, post, aft or full
        q = np.linspace(0, 1, 60); mid = np.array([s.at(0, v, 1) for v in q]); s.arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(mid, axis=0), axis=1))]); s.arc /= s.arc[-1]; s.q = q
    def half(s, t): return max(s.B / 2 * max(0, 1 - abs(t) ** (s.full if t > 0 else s.aft)) ** .8, 0) + s.post
    def keel(s, t): return s.rise[1 if t > 0 else 0] * abs(t) ** 4
    def top(s, t): return s.D + s.sheer[1 if t > 0 else 0] * t * t
    def at(s, t, v, side, d=0.):
        k = lerp(s.k, s.ends, abs(t) ** 2.5); w = s.half(t) * max(v, 0) ** k if v > 0 else 0; y = lerp(s.keel(t), s.top(t), v); z = s.L / 2 * t + s.rake[1 if t > 0 else 0] * abs(t) ** 6 * (v - .5) * (1 if t > 0 else -1); p = V3(side * w, y, z)
        return p + s.out(t, v, side) * d if d else p
    def out(s, t, v, side):
        a, b = s.at(min(t + .02, 1), v, side) - s.at(max(t - .02, -1), v, side), s.at(t, min(v + .04, 1), side) - s.at(t, max(v - .04, 0), side); n = np.cross(a, b); n = n if n[0] * side > 0 else -n; return unit(n + V3(side * 1e-6, 0, 0))
    def v(s, share): return float(np.interp(share, s.arc, s.q)) # by the length around, so that all planks are equally wide
    def rim(s, t): return s.at(t, 1, 1)[0]
    def inside(s, t, y, thick=.03):
        """Half the width there."""
        q = np.linspace(0, 1, 40); return float(np.interp(y, [s.at(t, v, 1)[1] for v in q], [s.at(t, v, 1)[0] for v in q])) - thick

def strakes(p, h, m, mats, thick=.022, lap=.016, steps=14, wob=0., holes=(), t1=1., splinter=0., nails=False, seam=.007):
    """Planks from end to end. mats(i): of each. holes: (side, strake, from, to): what is missing."""
    for side in (-1, 1):
        for i in range(m):
            va, vb = h.v(i / m) , h.v((i + 1) / m); runs = [(h.stern, t1)]
            for sd, j, a, b in holes:
                if sd == side and j == i: runs = [q for (u, w) in runs for q in ((u, min(w, a)), (max(u, b), w)) if q[1] - q[0] > .04]
            for a, b in runs:
                n = max(3, int(steps * (b - a) / 2 + .5)); R = []; sh = rnd(-1, 1) * wob
                for q in range(n + 1):
                    t = lerp(a, b, q / n); cut = splinter and ((q == 0 and a > h.stern + .01) or (q == n and b < t1 - .01)); d = sh + rnd(-.3, .3) * wob; low = va - (.03 / m if lap and i else 0)
                    f = lambda v, d: h.at(max(-1, min(1, t + (rnd(-1, 1) * splinter if cut else 0))), v, side, d)
                    e = (vb - va) * .06; R.append([f(low, (lap if i else 0) + d - seam), f(low + e, (lap if i else 0) + d), f(vb - e, d), f(vb, d - seam), f(vb, d - thick), f(low, (lap if i else 0) + d - thick)])
                p.loft(R, mats(i, side))
                if nails:
                    for q in range(1, 2 * n): t = lerp(a, b, (q) / (2 * n)); v = h.v((i + .12) / m); o = h.out(t, v, side); p.studs([h.at(t, v, side, lap + sh + .001)], o, .008, 'Iron', 5)
def stem(p, h, mat, wide=.07, deep=.11, top=(.12, .1), ends=(1,), t1=.97):
    """Keel and posts. top: how far they rise above the edge, at the stern and the bow."""
    K = [h.at(t, 0, 1) - V3(0, deep * .3, 0) for t in np.linspace(max(h.stern, -.97), t1, 9)]; p.beam([q * V3(0, 1, 1) for q in K], (1, 0, 0), wide, deep, mat, OCT(.15))
    for e in ends:
        o = V3(0, 0, deep * .3 * e); P = [h.at(e, v, 1) * V3(0, 1, 1) + o for v in np.linspace(0, 1, 5)]; P[0] -= V3(0, deep * .5, deep * .7 * e); P.append(P[-1] + V3(0, top[1 if e > 0 else 0], h.rake[1 if e > 0 else 0] * .25 * e)); p.beam(P, (1, 0, 0), wide, deep, mat, OCT(.2))
def transom(p, h, mat, thick=.04, notch=False):
    t = h.stern; O = [h.at(t, v, 1) for v in np.linspace(0, 1, 7)]; R = [(q[0], q[1]) for q in O] + [(-q[0], q[1]) for q in O[::-1]]; R[0] = (.02, R[0][1]); R[-1] = (-.02, R[-1][1]); mid = [(O[-1][0] * .3, O[-1][1] + .05), (-O[-1][0] * .3, O[-1][1] + .05)]; p.prism(R[:7] + mid + R[7:], thick, mat, (0, 0, h.at(t, .5, 1)[2]), edge=.008)
def ribs(p, h, ts, mat, wide=.05, high=.035, thick=.024, v0=0., v1=.99):
    for t in ts:
        for side in (-1, 1): p.beam([h.at(t, v, side, -thick - high / 2) for v in np.linspace(v0 + .004, v1, 7)], (0, 0, 1), wide, high, mat, OCT(.15))
def gunwale(p, h, mat, wide=.06, high=.05, steps=12, t1=1., up=0., off=0., wob=0.):
    for side in (-1, 1): p.beam([h.at(t, 1, side) + V3(-side * off, up + rnd(-1, 1) * wob, 0) for t in np.linspace(h.stern, t1, steps + 1)], (1, 0, 0), wide, high, mat, OCT(.22))
def thwart(p, h, t, y, wide, mat, thick=.035, knees=None):
    z = h.L / 2 * t; w = min(h.inside(t - .03, y), h.inside(t + .03, y)); p.box((2 * w, thick, wide), mat, (0, y, z), edge=.01, along='x', ends=True)
    if knees:
        for s in (-1, 1): p.prism([(0, 0), (.16, 0), (.05, .06), (.0, h.top(t) - y - .02)], .035, knees, (s * w, y + thick / 2, z), about((0, 1, 0), math.pi if s > 0 else 0), .006)
    return V3(0, y + thick / 2, z)
def floor(p, h, y, t0, t1, n, mat, thick=.022, gap=.012, keep=1.):
    for i in range(n):
        x = (i - (n - 1) / 2); wide = 2 * (h.inside(0, y) - .02) / n; X = x * wide; L = [t for t in np.linspace(t0, t1, 25) if h.inside(t, y) > abs(X) + wide / 2]
        if len(L) < 2 or rng.rand() > keep: continue
        a, b = L[0], L[-1]; p.box((wide - gap, thick, (b - a) * h.L / 2), mat, (X, y, (a + b) / 2 * h.L / 2), about((0, 1, 0), rnd(-.008, .008)), .006, along='z', steps=1)
def oar(name, L=2.4, at=(0, 0, 0), way=(1, -.15, .3), mat='WoodPale', blade='WoodPale', handle=.28, broken=False):
    """Its blade towards `way`; the origin where it lies in its lock."""
    p = Piece(name); f = facing(way); inn = L * handle; ln = lambda z: f @ V3(0, 0, z); end = L - inn
    p.tube([ln(z) for z in (-inn, -inn + .05, -inn + .16, -inn + .18, 0, end * .55, end - .1)], [.015, .019, .017, .026, .027, .024, .017], mat, 8); p.lathe([(.031, -.09), (.035, -.07), (.035, .07), (.031, .09)], 'Leather', (0, 0, 0), upto(f[:, 2]), 8)
    R = []
    for z, w, t in ((end - .62, .02, .018), (end - .5, .05, .015), (end - .3, .075, .01), (end - .04, .08, .007), (end, .065, .005)): R.append([f @ V3(x * w, y * t, z) for x, y in ((-1, 0), (-.25, 1), (.25, 1), (1, 0), (.25, -1), (-.25, -1))])
    p.loft(R, blade); return p.make(at=at) if not at is None else p
def rowlock(p, at, side, mat='Iron'):
    p.box((.05, .03, .16), 'WoodOak', at + V3(0, .02, 0), edge=.008)
    if mat == 'Iron': p.tube([at + V3(0, .035, 0), at + V3(0, .06, 0)], .009, 'Iron', 6); p.tube([at + V3(0, h, z) for z, h in ((-.042, .13), (-.04, .09), (-.022, .066), (0, .06), (.022, .066), (.04, .09), (.042, .13))], .008, 'Iron', 5)
    else: [p.rod(at + V3(0, .02, z), at + V3(0, .15, z), .014, .011, mat, 6) for z in (-.045, .045)]
def pail(p, at, r=.13, h=.22, turn=ONE):
    at = np.asarray(at, float); p.lathe([(0, .02), (r * .8, 0), (r * .82, 0), (r, h), (r * .9, h), (r * .74, .03), (0, .03)][1:], 'WoodPale', at, turn, 12); [p.lathe([(r * k + .002, y), (r * k + .008, y + .004), (r * (k + .02) + .008, y + .024), (r * (k + .02) + .002, y + .028)], 'Iron', at, turn, 12) for k, y in ((.86, .03), (.95, h - .06))]; p.tube([at + turn @ V3(math.cos(a) * r, h - .02 + math.sin(a) * r * .9, .0) for a in np.linspace(0, math.pi, 7)], .007, 'Iron', 4)
def netheap(p, at, r, high, seed=0, floats=5):
    """A net thrown down: soft heaps with rope and floats."""
    at = np.asarray(at, float)
    for k in range(3): q = 1 - .24 * k; p.lathe([(r * q, 0), (r * q * 1.02, high * .16), (r * q * .8, high * .42), (r * q * .35, high * .56), (0, high * .58)], 'Rope@net', at + V3(rnd(-.12, .12) * r, high * .22 * k, rnd(-.12, .12) * r), about((0, 1, 0), rnd(0, 6)), 11, (1, rnd(.75, 1.)))
    for i in range(12):
        a0 = rnd(0, 6.28); q = r * rnd(.4, .98); P = [at + V3(math.cos(a0 + t * 2) * q * (1 - .25 * t), high * (.62 - .4 * (q / r) ** 2) + .02 * math.sin(t * 9), math.sin(a0 + t * 2) * q * (1 - .25 * t)) for t in np.linspace(0, 1, 7)]; p.tube(P, .011, 'Rope', 4)
    for i in range(floats): a = rnd(0, 6.28); q = r * rnd(.55, .95); p.ball(at + V3(math.cos(a) * q, high * .42, math.sin(a) * q), .05, 'WoodPainted@accent' if i % 2 else 'WoodPale', 7, (1, .75, 1))

def finish(path, objs, spots, extra=()):
    """objs: Blender objects; the first is what the others stand on."""
    shaded(objs, 22, .4, .3); save(path, list(objs) + [spot(k, v) for k, v in spots.items()])

def RowBoat(n):
    q = Piece('boat', .003); objs = []; S = {}
    if n == 1: # planks that overlap, painted
        h = Hull(4., 1.42, .52, stern=-.82, sheer=(.08, .2)); strakes(q, h, 6, lambda i, s: 'WoodPainted@main' if i < 5 else 'WoodPainted@trim', nails=False); stem(q, h, 'WoodOak'); transom(q, h, 'WoodOak'); ribs(q, h, np.linspace(-.66, .72, 8), 'WoodOak'); gunwale(q, h, 'WoodOak'); floor(q, h, .1, -.72, .6, 5, 'WoodPale'); w = 'WoodOak'
    elif n == 2: # a flat skiff of wide boards
        h = Hull(3.9, 1.36, .5, k=.2, full=2.6, stern=-.9, sheer=(.04, .12), rise=(.06, .14), rake=(.1, .3), ends=.5); strakes(q, h, 5, lambda i, s: 'WoodPale' if i < 4 else 'WoodPainted@main', lap=0, thick=.03, seam=.012, wob=.003); stem(q, h, 'WoodOak', .06, .07); transom(q, h, 'WoodPale', .05); ribs(q, h, np.linspace(-.72, .66, 5), 'WoodOak', .07, .05); gunwale(q, h, 'WoodPainted@trim', .09, .045); w = 'WoodPale'
        q.box((.05, .16, .5), 'WoodOak', (0, -.0, -1.55), edge=.012, along='z')
    elif n == 3: # pointed at both ends, light, with high posts
        h = Hull(4.3, 1.24, .42, full=1.9, k=.55, sheer=(.34, .4), rise=(.12, .14), rake=(.35, .4), post=.02); strakes(q, h, 4, lambda i, s: 'WoodOak' if i < 3 else 'WoodRed', thick=.02, lap=.02, steps=16, nails=True); stem(q, h, 'WoodDark', .055, .09, (.22, .26), (-1, 1)); ribs(q, h, np.linspace(-.6, .6, 5), 'WoodPale', .045, .045); gunwale(q, h, 'WoodDark', .045, .05, 16); w = 'WoodPale'
        for e in (-1, 1): p0 = h.at(e, 1, 1) * V3(0, 1, 1) + V3(0, .3 if e > 0 else .26, .1 * e); [q.tube([p0 + V3(s * .028, -.02 + math.sin(a) * r, math.cos(a) * r * -e) for a, r in [(u * 8, .012 + .055 * u) for u in np.linspace(0, 1, 12)]], .012, 'WoodDark', 5) for s in (-1, 1)]; q.lathe([(.075, -.03), (.082, 0), (.075, .03)], 'WoodDark', p0, about((0, 0, 1), math.pi / 2), 12)
    else: # old, mended with what there was
        h = Hull(4., 1.46, .5, stern=-.84, sheer=(.06, .17), full=2.); strakes(q, h, 5, lambda i, s: ('WoodOld', 'WoodPainted@main', 'WoodOld', 'WoodOld', 'WoodPainted@main')[(i + (s > 0)) % 5], wob=.008, holes=((1, 3, -.1, .24),), splinter=.05); stem(q, h, 'WoodOld', .08, .12); transom(q, h, 'WoodOld'); ribs(q, h, (-.62, -.42, -.2, 0, .22, .43, .64), 'WoodOak', .05, .04); gunwale(q, h, 'WoodOld', .065, .05, wob=.008); floor(q, h, .1, -.72, .55, 4, 'WoodOld', keep=.8); w = 'WoodOld'
        o = h.out(.07, .72, 1); F = facing(o); c = h.at(.07, h.v(.72), 1, .03); [q.box((.86, .15, .022), 'WoodPale', c + F @ V3(0, u, .0), F @ about((0, 0, 1), r), .005, along='x') for u, r in ((-.07, .05), (.07, -.06))]; q.studs([c + F @ V3(x, u, .012) for x in (-.37, .37) for u in (-.09, .08)], o, .012)
    for i, (t, y) in enumerate({1: ((-.62, .36), (-.08, .34), (.42, .38)), 2: ((-.7, .34), (-.02, .33), (.55, .36)), 3: ((-.46, .33), (.05, .3), (.48, .34)), 4: ((-.62, .34), (-.04, .33), (.42, .36))}[n]): S[f'seat{i + 1}'] = thwart(q, h, t, y, .26 if n != 3 else .2, w, knees='WoodOak' if n in (1, 4) else None)
    tL = {1: .12, 2: .2, 3: .24, 4: .16}[n]
    for s in (-1, 1): a = h.at(tL, 1, s) + V3(0, .02, 0); rowlock(q, a, s, 'Iron' if n in (1, 4) else 'WoodDark')
    if n == 1: q.ring(.055, .009, 'Iron', h.at(1, .8, 1) * V3(0, 1, 1) + V3(0, 0, .12), about((0, 0, 1), math.pi / 2), 12, 5); coil(q, V3(.05, .2, 1.35), .15, about((1, 0, 0), -1.3), 3)
    if n == 2: [q.tube(soft([(.12 * math.cos(a) * (1 + .06 * k), .1 + .012 * k, 1.05 + .16 * math.sin(a)) for a in np.linspace(0, 5.6, 7)], 2), .013, 'Rope', 4) for k in range(3)]; pail(q, (-.3, .06, -.85))
    if n == 4: pail(q, (.28, .12, -.75), turn=about((0, 0, 1), .06)); q.rope(h.at(.98, 1, 1) * V3(0, 1, 1) + V3(0, .1, 0), (.12, .14, 1.1), .013, .1, 5); netheap(q, (-.12, .11, .85), .3, .26, floats=3)
    objs.append(q.make())
    for i, s in enumerate((-1, 1)): a = h.at(tL, 1, s) + V3(0, .105, 0); objs.append(oar(f'oar{i + 1}', 2.45, a, (s, -.13, .1 * (1 if n != 4 else -1.5)) if n != 3 else (s, -.12, -.2), 'WoodPale' if n != 4 else 'WoodOld', ('WoodPainted@trim', 'WoodPale', 'WoodRed', 'WoodOld')[n - 1]))
    S['water'] = (0, .2, 0); finish(f'Boats/RowBoat_{n}', objs, S)

def lash(p, a, b, r, mat='Rope', turns=3, thick=.012, away=(0, 1, 0)):
    """Rope wound around a round thing from a to b."""
    a, b = np.asarray(a, float), np.asarray(b, float); d = unit(b - a); u = unit(np.cross(d, (0, 1, .01))); v = np.cross(d, u); m = int(turns * 8); p.tube([mix(a, b, i / m) + (u * math.cos(i / 8 * math.tau) + v * math.sin(i / 8 * math.tau)) * r for i in range(m + 1)], thick, mat, 4)
def log(p, a, b, r, bark='BarkOak', sides=9, wob=.06, caps='WoodEnd'):
    a, b = np.asarray(a, float), np.asarray(b, float); m = 5; p.tube([mix(a, b, i / m) + (V3(*rng.uniform(-1, 1, 3)) * r * wob * 2 if 0 < i < m else 0) for i in range(m + 1)], [r * rnd(1 - wob, 1 + wob) for _ in range(m + 1)], bark, sides, caps=caps)

def Raft(n):
    q = Piece('raft', .006); S = {}
    if n == 1: # logs
        for i in range(9): x = (i - 4) * .3; log(q, (x, .15 + rnd(-.01, .01), -1.6 + rnd(-.18, .14)), (x + rnd(-.03, .03), .15 + rnd(-.01, .01), 1.6 + rnd(-.14, .2)), rnd(.138, .156), 'BarkOak' if i % 3 else 'WoodOld')
        for z in (-1.1, 0, 1.1):
            log(q, (-1.34, .345, z), (1.36, .345, z + rnd(-.06, .06)), .062, 'WoodOak', 7)
            for i in range(9): x = (i - 4) * .3; q.tube([(x + math.cos(a) * .1 , .345 + math.sin(a) * .1 - .03, z + math.sin(a * 1.) * .055 * (1 if i % 2 else -1)) for a in np.linspace(0, math.tau, 9)[:-1]], .014, 'Rope', 4, closed=True)
        for i in range(5): q.box((.2, .03, 1.7), 'WoodOld', (-.5 + .24 * i, .415, .02 + rnd(-.1, .1)), about((0, 1, 0), rnd(-.03, .03)), .008)
        q.tube(soft([(-1.0, .35, -1.05), (-1.02, .9, -1.1), (-1.0, 1.35, -1.08)], 2), [.045, .042, .04, .036, .03], 'WoodOak', 7); lash(q, (-1.0, .36, -1.05), (-1.02, .5, -1.06), .055); coil(q, V3(-.96, 1.25, -1.03), .16)
    elif n == 2: # boards over barrels
        for x in (-.95, 0, .95):
            for z in (-1.15, 0, 1.15):
                from ShipHull import cask, STYLES
                cask(q, V3(x, .24, z - .41), about((1, 0, 0), math.pi / 2), 1.12, STYLES[1], 1)
        for x in (-1.15, -.45, .45, 1.15): q.box((.12, .1, 3.3), 'WoodOak', (x, .54, 0), edge=.014, steps=1)
        for i in range(14): z = -1.56 + .24 * i; q.box((2.7 + rnd(-.08, .08), .045, .215), ('WoodPale', 'WoodOak', 'WoodOld')[rng.randint(3)], (rnd(-.03, .03), .612, z), about((0, 1, 0), rnd(-.012, .012)), .008, steps=1); q.studs([(s * 1.15, .632, z + .05) for s in (-1, 1)], (0, 1, 0), .013, sides=5)
        for x in (-.95, 0, .95):
            for z in (-1.15, 0, 1.15): q.tube([(x + math.cos(a) * .3, .28 + math.sin(a) * .29, z) for a in np.linspace(0, math.tau, 14)[:-1]], .016, 'Rope', 4, closed=True)
        for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1)): q.box((.1, .85, .1), 'WoodOak', (s * 1.2, 1.0, t * 1.5), edge=.016, along='y', ends=True); q.lathe([(.07, 0), (.07, .03), (0, .06)], 'WoodOak', (s * 1.2, 1.42, t * 1.5), sides=8)
        for a, b in (((-1.2, 1.3, -1.5), (-1.2, 1.3, 1.5)), ((1.2, 1.3, -1.5), (1.2, 1.3, 1.5)), ((-1.2, 1.3, -1.5), (1.2, 1.3, -1.5))): q.rope(a, b, .017, .13, 8)
    else: # bundles of reed, their ends bent up, and a low roof of mats
        for i in range(5):
            x = (i - 2) * .5; P = soft([(x * .55, .75, -2.15), (x * .8, .42, -1.8), (x, .22, -1.1), (x, .2, 0), (x, .22, 1.1), (x * .8, .45, 1.8), (x * .5, .85, 2.2)], 3); m = len(P); R = [.055 + .2 * math.sin(math.pi * (.06 + .88 * i_ / (m - 1))) ** .6 for i_ in range(m)]; q.tube(P, R, 'Straw', 10)
            for j in range(2, m - 2, 2): r = R[j] + .006; d = unit(P[j + 1] - P[j - 1]); u = unit(np.cross(d, (1, 0, 0))); q.tube([P[j] + V3(math.cos(a), 0, 0) * r + u * math.sin(a) * r for a in np.linspace(0, math.tau, 11)[:-1]], .015, 'Rope', 4, closed=True)
        for i in range(9): q.box((2.1, .03, .2), 'WoodPale', (0, .475 + rnd(0, .01), -.95 + .24 * i), about((0, 1, 0), rnd(-.03, .03)), .01)
        for z in (-1., -.35, .3): q.tube([(math.cos(a) * .85, .46 + math.sin(a) * 1.0, z) for a in np.linspace(0, math.pi, 9)], .025, 'WoodOak', 6)
        R = [[(math.cos(a) * r, .48 + math.sin(a) * (r + .16), z + .02 * math.sin(a * 7)) for a in np.linspace(.12, math.pi - .12, 11)] for r, z in ((.9, -1.08), (.93, -.35), (.9, .4))]; q.loft([r + [V3(*v) * V3(.96, .985, 1) for v in r[::-1]] for r in R], 'Wicker'); [q.tube([V3(*v) * V3(1.012, 1.008, 1) for v in r], .02, 'Rope', 5) for r in (R[0], R[2])]
    o = oar('oar1', 3., (.0, .52, -1.7) if n != 3 else (.25, .62, -1.85), (.12, -.32, -1), 'WoodOak'); S['seat1'] = {1: (.1, .43, .2), 2: (0, .635, 0), 3: (0, .49, .8)}[n]; S['water'] = {1: (0, .2, 0), 2: (0, .3, 0), 3: (0, .2, 0)}[n]; z = -1.62 if n != 3 else -1.8
    q.rod((-.1 if n != 3 else .15, .3, z), (-.1 if n != 3 else .15, .68, z), .026, .022, 'WoodOak', 6); q.rod((.1 if n != 3 else .35, .3, z), (.1 if n != 3 else .35, .68, z), .026, .022, 'WoodOak', 6); finish(f'Boats/Raft_{n}', [q.make(), o], S)

def furled(p, a, b, r=.12, mat='Canvas@sail', gap=.5, below=.0):
    """A sail that is rolled up along a spar from a to b."""
    a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a); F = facing(b - a); m = int(L * 9); sh = rnd(0, 9); R = []
    for i in range(m + 1): t = i / m; s = t * L; k = r * (.62 + .4 * abs(math.sin(s * math.pi / gap)) ** .6) * (.3 + .7 * math.sqrt(sat(7 * min(t, 1 - t)))); R.append([mix(a, b, t) + F @ V3(math.cos(x) * k * (1 + .12 * math.sin(3 * x + s * 4 + sh)), math.sin(x) * k * (1 + .12 * math.sin(4 * x - s * 5)) - below, 0) for x in [j / 11 * math.tau for j in range(11)]])
    p.loft(R, mat)
    for i in range(1, int(L / gap)): c = mix(a, b, i * gap / L); p.tube([c + F @ V3(math.cos(x) * r * .74, math.sin(x) * r * .74 - below, 0) for x in [j / 9 * math.tau for j in range(9)]], .012, 'Rope', 4, closed=True)
def mast(p, at, high, r, mat='WoodOak', rake=0.):
    at = np.asarray(at, float); top = at + V3(0, high, -rake * high); p.tube([mix(at, top, t) for t in (0, .3, .65, 1)], [r, r * .97, r * .8, r * .5], mat, 10); p.ball(top + V3(0, r * .4, 0), r * .75, mat, 8); [p.lathe([(r * k + .004, -.03), (r * k + .012, -.02), (r * k + .012, .02), (r * k + .004, .03)], 'Iron', mix(at, top, t), sides=10) for t, k in ((.14, 1.), (.9, .62))]; return top
def basket(p, at, r, h, turn=ONE, mat='Wicker', fish=False):
    at = np.asarray(at, float); p.lathe([(r * .75, 0), (r * .82, h * .1), (r, h * .7), (r * .97, h), (r * .88, h), (r * .86, h * .6), (0, h * .55)], mat, at, turn, 12); p.ring(r * .95, .02, mat, at + turn @ V3(0, h, 0), turn, 14, 5); [p.tube([at + turn @ V3(s * r * .93, h * .9, -.06), at + turn @ V3(s * r * 1.05, h * 1.22, 0), at + turn @ V3(s * r * .93, h * .9, .06)], .014, mat, 5) for s in (-1, 1)]
    if fish: [afish(p, at + turn @ V3(rnd(-.4, .4) * r, h * .72 + .03 * i, rnd(-.4, .4) * r), rnd(0, 6), r * 1.1) for i in range(6)]
def afish(p, at, a, L=.3, turn=None, mat='Scales@fish'):
    """A fish that lies on its side."""
    T = about((0, 1, 0), a) if turn is None else turn; at = np.asarray(at, float); R = []
    for z, w, t in ((-.5, .02, .3), (-.42, .09, .8), (-.25, .15, 1.), (0, .16, 1.), (.25, .09, .7), (.38, .035, .35), (.44, .06, .16), (.5, .13, .08)): R.append([at + T @ (V3(x * w, y * .055 * t, z) * L) for x, y in ((-1, 0), (-.5, .9), (.5, .9), (1, 0), (.5, -.9), (-.5, -.9))])
    p.loft(R, mat); p.ball(at + T @ (V3(.03, .045, -.4) * L), .014 * L, 'Eye' if False else 'Horn', 5)

def FishingBoat(n):
    q = Piece('boat', .004); S = {}; objs = []
    h = {1: Hull(7., 2.3, 1.05, stern=-.86, sheer=(.12, .42), rise=(.1, .2), rake=(.1, .4)), 2: Hull(7.2, 2.2, .95, full=1.9, sheer=(.35, .5), rise=(.16, .2), rake=(.4, .5)), 3: Hull(6.8, 2.4, 1.1, stern=-.84, sheer=(.1, .36), rise=(.06, .18), full=2.4, rake=(.1, .4))}[n]; old = n == 3
    strakes(q, h, {1: 8, 2: 7, 3: 7}[n], {1: lambda i, s: 'WoodPainted@main' if i in (5, 6) else 'WoodPainted@trim' if i == 7 else 'WoodDark', 2: lambda i, s: 'WoodOak' if i < 6 else 'WoodPainted@main', 3: lambda i, s: ('WoodOld', 'WoodOld', 'WoodPainted@main')[(i * 2 + (s > 0)) % 3] if i > 2 else 'WoodDark'}[n], .035, .024 if n != 3 else 0, 16, .008 if old else .002, seam=.012)
    stem(q, h, 'WoodDark', .12, .2, (.25, .3), (1,) if n != 2 else (-1, 1)); ribs(q, h, np.linspace(h.stern + .12, .78, 9), 'WoodOak', .08, .06, .036); gunwale(q, h, 'WoodDark' if n != 2 else 'WoodOak', .13, .08, 14)
    if n != 2: transom(q, h, 'WoodOak' if n == 1 else 'WoodOld', .07)
    floor(q, h, .3, h.stern + .06, .7, 7, 'WoodOld' if old else 'WoodPale', .035, keep=.92)
    for i, t in enumerate((-.62, -.1, .36)): S[f'seat{i + 1}'] = thwart(q, h, t, .68, .3, 'WoodOak', .05, 'WoodDark')
    P = [t for t in np.linspace(.52, .9, 7)]
    for a, b in zip(P, P[1:]): z0, z1 = h.L / 2 * a, h.L / 2 * b; y = h.D - .06 + .2 * a; w0, w1 = h.inside(a, y), h.inside(b, y); q.prism([(-w0, -z0), (w0, -z0), (w1, -z1 + .012), (-w1, -z1 + .012)], .04, 'WoodPale' if not old else 'WoodOld', (0, y, 0), about((1, 0, 0), -math.pi / 2) , .006) # a little deck at the bow
    t = .53; hs = np.linspace(.28, h.D - .06 + .2 * t - .02, 6); z = h.L / 2 * t; q.prism([(h.inside(t, k, .04), k) for k in hs] + [(-h.inside(t, k, .04), k) for k in hs[::-1]], .04, 'WoodPale' if not old else 'WoodOld', (0, 0, z), edge=.006); c = V3(0, (hs[0] + hs[-1]) / 2 + .03, z - .03) # a locker below it
    q.box((.5, .34, .03), 'WoodOak', c, edge=.01, along='x'); [q.box((.05, .34, .02), 'WoodDark', c + V3(s * .17, 0, -.02), edge=.005) for s in (-1, 1)]; q.ring(.03, .006, 'Iron', c + V3(0, .06, -.03), about((1, 0, 0), math.pi / 2), 8, 4)
    mz = {1: .75, 2: .3, 3: 1.}[n]; m = V3(0, .25, mz); top = mast(q, m, {1: 5.2, 2: 5.6, 3: 4.6}[n], .085, 'WoodOak' if not old else 'WoodOld', .04)
    if n == 1: # a gaff and a boom, the sail rolled between them
        q.tube([(0, 1.75, mz - .1), (0, 1.8, mz - 1.8), (0, 1.86, mz - 3.6)], [.05, .055, .035], 'WoodOak', 8); furled(q, (0, 1.98, mz - .2), (0, 2.08, mz - 3.3), .15); q.tube([(0, 2.2, mz - .1), (0, 2.28, mz - 3.)], [.04, .028], 'WoodOak', 7); q.rope(top - V3(0, .5, 0), (0, 2.3, mz - 2.7), .012)
    elif n == 2: q.tube([(-2.3, 3.6, mz + .2), (0, 3.72, mz + .17), (2.3, 3.6, mz + .2)], [.035, .065, .035], 'WoodOak', 8); furled(q, (-2.1, 3.48, mz + .2), (2.1, 3.48, mz + .2), .14); [q.rope(top - V3(0, .3, 0), (s * 2.1, 3.64, mz + .19), .011) for s in (-1, 1)]; [q.tube([(s * 2.2, 3.55, mz + .2), (s * h.rim(-.3) * .96, h.top(-.3), -1.1)], .01, 'Rope', 4) for s in (-1, 1)]
    else: # a derrick that lifts the nets, and a sail that has seen much
        q.tube([(0, 1.5, mz + .1), (.5, 2.6, mz - .9), (1.15, 3.7, mz - 1.95)], [.05, .052, .035], 'WoodOld', 7); block(q, (1.13, 3.5, mz - 1.93), (0, 1, 0), 1.6); q.rope(top - V3(0, .3, 0), (1.13, 3.7, mz - 1.93), .013); q.rope((1.13, 3.4, mz - 1.93), (1.13, 2.3, mz - 1.93), .013); q.tube([(1.13 + math.sin(a) * .05, 2.24 - math.cos(a) * .06, mz - 1.93) for a in np.linspace(-.5, 3.6, 7)], .012, 'Iron', 5)
        H = [[(1.13 + math.cos(a) * r * (1 + .1 * math.sin(a * 3)), y, mz - 1.93 + math.sin(a) * r) for a in np.linspace(0, math.tau, 9)[:-1]] for y, r in ((2.22, .04), (2.0, .12), (1.7, .19), (1.45, .17), (1.36, .06))]; q.loft(H, 'Rope@net'); q.tube([(-.95, 1.35, .9), (-.9, 1.42, -.6), (-.95, 1.38, -1.9)], [.04, .05, .03], 'WoodOld', 7); furled(q, (-.92, 1.5, .8), (-.93, 1.52, -1.7), .11, 'LinenDirty')
    for s in (-1, 1): # what holds the mast
        for t in (.02, -.1) if n != 2 else (-.05, .2): a = h.at(t, 1, s) + V3(0, .05, 0); q.rope(a, top - V3(0, .25, 0), .012); block(q, mix(a, top, .06), (top - a), 1.1)
    q.rope(h.at(1, 1, 1) * V3(0, 1, 1) + V3(0, .25, 0), top - V3(0, .2, 0), .013); netheap(q, (.0, .32, -1.35), .62, .5, floats=8); [basket(q, (x, .32, z), .24, .32, fish=k == 0) for k, (x, z) in enumerate(((-.52, .3), (.5, .42), (-.1, 1.5))[:2 if n != 3 else 3])]
    coil(q, V3(.35, .92, 2.1) if n != 2 else V3(.3, .95, 2.2), .2, about((1, 0, 0), -1.5), 4); objs.append(q.make())
    z = h.at(h.stern, .8, 1)[2]; r = Piece('rudder'); y = h.top(h.stern); r.prism([(0, -y + .12), (.42, -y + .15), (.36, -y + .7), (.14, -.12), (.12, .22), (0, .22)], .055, 'WoodDark', turn=about((0, 1, 0), math.pi / 2), edge=.01); [r.box((.08, .05, .26), 'Iron', (0, k, -.08), edge=.006) for k in (-.15, -.55)]; r.tube([(0, .14, -.1), (0, .22, .4), (0, .2, 1.05)], [.035, .03, .02], 'WoodPale', 7); r.box((.09, .1, .22), 'WoodOak', (0, .14, -.06), edge=.012)
    objs.append(r.make(at=(0, y + .02, z - (.05 if n != 2 else .12))))
    if n == 1: from ShipHull import lantern; b = Piece('lamp'); q2 = V3(0, h.top(-.86) + .05, z + .1); b.rod(q2, q2 + V3(0, .55, 0), .025, .02, 'Iron', 6); lantern(b, q2 + V3(0, .6, 0), 3, 'Brass@metal'); objs.append(b.make()); S['light'] = q2 + V3(0, .82, 0)
    S['water'] = (0, .5, 0); finish(f'Boats/FishingBoat_{n}', objs, S)

def Canoe(n):
    q = Piece('canoe'); S = {}
    if n == 1: # a hollow trunk, cut with an adze
        def ring(t, k): z = 2.2 * t; w = .36 * (1 - abs(t) ** 3.2) ** .7 + .03; b = .1 * abs(t) ** 4 + .0; top = .5 + .1 * t * t; return z, w, b, top
        R = []
        for t in np.linspace(-1, 1, 23):
            z, w, b, top = ring(t, 0); i = max(w - .055, .01) if abs(t) < .86 else .01; d = top - .01 if abs(t) >= .86 else lerp(b + .1, top - .06, sat((abs(t) - .68) / .18)); j = lambda: rnd(-.008, .008)
            R.append([(math.cos(a) * w * 1.04 + j(), lerp(top, b, math.sin(a) ** .8) + j() * .6, z) for a in np.linspace(0, math.pi, 11)] + [(-math.cos(a) * i, lerp(top + .004, d, math.sin(a) ** .8) + j() * .5, z) for a in np.linspace(0, math.pi, 9)])
        q.loft(R, 'WoodOak', mats=['WoodOak'] * 10 + ['WoodPale'] * 10); q.angle = 26
        for t in (-.45, .4): q.box((.62, .035, .2), 'WoodPale', (0, .44, 2.2 * t), edge=.01, ends=True); S[f'seat{len(S) + 1}'] = (0, .46, 2.2 * t)
        for e in (-1, 1): q.lathe([(.05, -.05), (.06, 0), (.05, .05)], 'WoodOak', (0, .56, 2.13 * e), about((0, 0, 1), math.pi / 2), 9); [FH.scroll(q, (s * .055, .42, 2.05 * e), about((0, 1, 0), s * math.pi / 2), .06, .012, 1.5) for s in (-1, 1)]
        for F in range(len(q.M)): q.M[F] = 'WoodOak' if q.M[F] == 'M' else q.M[F]
        w = .16
    elif n == 2: # bark over thin ribs, sewn
        h = Hull(4.4, .92, .38, full=2.6, k=.38, sheer=(.24, .24), rise=(.05, .05), rake=(-.12, -.12), post=.012); strakes(q, h, 3, lambda i, s: 'BarkBirch', .012, 0, 16, .003, seam=.002); ribs(q, h, np.linspace(-.8, .8, 13), 'WoodPale', .05, .012, .012); gunwale(q, h, 'WoodPale', .035, .035, 16)
        for s in (-1, 1): [q.box((.05, .05, .02), 'Rope', h.at(t, 1, s), edge=.008) for t in np.linspace(-.93, .93, 26)]
        for e in (-1, 1): P = [h.at(e, v, 1) * V3(0, 1, 1) + V3(0, 0, .012 * e) for v in np.linspace(0, 1, 6)]; q.tube(P, .016, 'WoodDark', 5); [q.box((.045, .015, .05), 'Rope', mix(a, b, .5), edge=.004) for a, b in zip(P, P[1:])]
        for s in (-1, 1): # dark seams of resin
            for t in (-.5, .02, .52): q.tube([h.at(t, v, s, .003) for v in np.linspace(.04, .97, 7)], .011, 'WoodDark', 4)
        for i, t in enumerate((-.55, .5)): w_ = h.inside(t, .3, .01); q.box((2 * w_, .02, .2), 'Wicker', (0, .3, 2.2 * t), edge=.006); [q.box((2 * w_, .03, .03), 'WoodPale', (0, .3, 2.2 * t + k * .1), edge=.006) for k in (-1, 1)]; S[f'seat{i + 1}'] = (0, .32, 2.2 * t)
        q.box((2 * h.rim(0), .03, .06), 'WoodPale', (0, h.D - .01, 0), edge=.008); w = .12
    else: # a slender one with a float at its side
        h = Hull(5., .66, .52, full=2.4, k=.45, sheer=(.22, .34), rise=(.12, .16), rake=(.3, .42)); strakes(q, h, 4, lambda i, s: ('WoodDark', 'WoodDark', 'WoodRed', 'WoodPainted@main')[i], .025, 0, 16, .002, seam=.006); gunwale(q, h, 'WoodPale', .05, .045, 16); stem(q, h, 'WoodRed', .05, .08, (.2, .3), (-1, 1)); ribs(q, h, (-.55, -.2, .2, .55), 'WoodPale', .04, .035)
        P = soft([(1.55, .42, -1.75), (1.55, .16, -1.35), (1.55, .1, 0), (1.55, .16, 1.35), (1.55, .45, 1.8)], 4); q.tube(P, [.035 + .06 * math.sin(math.pi * i / (len(P) - 1)) ** .5 for i in range(len(P))], 'WoodPale', 8)
        for z in (-.85, .85):
            q.tube(soft([(-.42, .62, z), (.3, .66, z), (1.0, .56, z), (1.52, .3, z), (1.56, .17, z)], 3), [.03] * 13, 'WoodOak', 7); lash(q, (1.35, .42, z), (1.5, .33, z), .035, turns=3); [q.tube([(s * h.rim(z / 2.5) + math.cos(a) * .05, .59 + math.sin(a) * .07, z + .03 * math.sin(2 * a)) for a in np.linspace(0, math.tau, 9)[:-1]], .012, 'Rope', 4, closed=True) for s in (-1, 1)]
            q.rod((1.55, .12, z), (1.5, .5, z + .12), .014, .012, 'WoodOak', 5)
        for i, t in enumerate((-.4, .1, .5)): S[f'seat{i + 1}'] = thwart(q, h, t, .42, .18, 'WoodPale', .03)
        w = .2
    objs = [q.make()]
    for i in range(2):
        p = Piece(f'paddle{i + 1}'); T = facing((.2 - .4 * i, .04, 1)); L = 1.5; p.tube([T @ V3(0, 0, z) for z in (-.72, -.3, .25)], [.015, .017, .014], 'WoodPale', 7); p.box((.12, .03, .035), 'WoodPale', T @ V3(0, 0, -.73), T, .01); R = [[T @ V3(x * a, y * b, z) for x, y in ((-1, 0), (0, 1), (1, 0), (0, -1))] for z, a, b in ((.2, .016, .015), (.3, .06, .012), (.5, .085, .009), (.68, .06, .006), (.76, .02, .004))]; p.loft(R, 'WoodPale' if n != 3 else 'WoodRed'); objs.append(p.make(at=(.1 - .2 * i, {1: .53, 2: .42, 3: .5}[n], -.35 + .5 * i)))
    S['water'] = (0, w, 0); finish(f'Boats/Canoe_{n}', objs, S)

def plankside(p, L, H, x, mats, rows=3, thick=.09, rake=.0, ends=(.9, .9), low=.3):
    """The side of a flat boat: straight, its ends rising."""
    for i in range(rows):
        a, b = H * i / rows, H * (i + 1) / rows; R = []
        for z in np.linspace(-L / 2, L / 2, 13):
            t = 2 * z / L; up = low * max(0, (abs(t) - .62) / .38) ** 1.6; f = lambda y: lerp(up, H + low * .28 * max(0, (abs(t) - .5) / .5) ** 2, y / H); o = rnd(-.004, .004); s = 1 if x > 0 else -1; e = .012; R.append([(x + s * (o - .012), f(a), z), (x + s * o, f(a) + e, z), (x + s * o, f(b) - e, z), (x + s * (o - .012), f(b), z), (x - s * thick, f(b), z), (x - s * thick, f(a), z)])
        p.loft(R, mats(i))
def flatboat(q, L, B, H, main, old=False, low=.42, deck=None):
    plankside(q, L, H, B / 2, main, low=low); plankside(q, L, H, -B / 2, main, low=low); up = lambda t: low * max(0, (abs(t) - .62) / .38) ** 1.6; n = int(L / .3)
    for i in range(n): z = -L / 2 + L * (i + .5) / n; t = 2 * z / L; d = up(min(t + .02, 1)) - up(max(t - .02, -1)); q.box((B - .12, .06, L / n - .006), 'WoodDark', (0, up(t) + .035, z), about((1, 0, 0), -math.atan2(d, .02 * L)), .01, along='x')
    for s in (-1, 1): q.beam([(s * (B / 2 - .02), H + low * .28 * max(0, (abs(t) - .5) / .5) ** 2 + .04, t * L / 2) for t in np.linspace(-1, 1, 13)], (1, 0, 0), .2, .08, 'WoodOak' if not old else 'WoodOld', CAPRAIL)
    for e in (-1, 1):
        q.box((B + .04, .26, .14), 'WoodDark', (0, H + low * .28 - .02, e * (L / 2 - .02)), edge=.025, along='x', steps=2); h0, h1 = low - .01, H + low * .28 - .1; m = max(1, round((h1 - h0) / .2))
        for i in range(m): q.box((B - .1, (h1 - h0) / m - .006, .07), main(min(i + 1, 2)), (0, h0 + (h1 - h0) * (i + .5) / m, e * (L / 2 - .05)), edge=.012, along='x', steps=2)
def sack(p, at, turn=ONE, size=1., mat='LinenDirty', lying=False):
    T = turn @ (about((1, 0, 0), math.pi / 2) if lying else ONE); at = np.asarray(at, float) + (V3(0, .16 * size, 0) if lying else 0); sh = rnd(0, 6); R = []
    for y, r in ((0, .13), (.02, .2), (.15, .235), (.35, .225), (.5, .17), (.58, .07), (.62, .045), (.68, .085), (.7, .08)): R.append([at + T @ (V3(math.cos(a) * r * 1.05 * (1 + .05 * math.sin(3 * a + sh + y * 6)), y - (.3 if lying else 0), math.sin(a) * r * .78 * (1 + .05 * math.sin(2 * a - sh))) * size) for a in [j / 11 * math.tau for j in range(11)]])
    p.loft(R, mat); p.tube([at + T @ (V3(math.cos(a) * .058, .615 - (.3 if lying else 0), math.sin(a) * .048) * size) for a in [j / 7 * math.tau for j in range(7)]], .012 * size, 'Rope', 4, closed=True)
def Barge(n):
    from ShipHull import cask, crate, lantern, STYLES
    F = .45; extra = [] # the floor lies as high as the water
    q = Piece('barge', .005); S = {}; L, B, H = (10.5, 3., 1.05) if n == 1 else (11.5, 3.2, 1.15); old = n == 2; flatboat(q, L, B, H, (lambda i: ('WoodDark', 'WoodOak', 'WoodPainted@main')[i]) if n == 1 else (lambda i: ('WoodDark', 'WoodOld', 'WoodOld')[i]), old); w = STYLES[1 if n == 1 else 3]
    for e in (-1, 1): # decks at both ends
        for i in range(7): z = e * (L / 2 - .2 - .22 * i); q.box((B - .26, .05, .212), 'WoodPale' if not old else 'WoodOld', (0, H + .02 + .1 * max(0, 1 - i / 5), z), edge=.008, along='x', steps=1)
        for s in (-1, 1): q.lathe([(.1, 0), (.09, .3), (.075, .34), (.11, .38), (.11, .43), (0, .47)], 'WoodDark', (s * .85, H + .08, e * (L / 2 - .45)), sides=9)
    for e in (-1, 1): # walls below the decks: nobody has to look for something there
        for i in range(8): c = (B - .24) / 8; q.box((c - .004, H - F + .04, .05), 'WoodOak' if not old else 'WoodOld', (-B / 2 + .12 + c * (i + .5), (H + F) / 2 - .02, e * (L / 2 - 1.6)), edge=.008, along='y')
    m = round((L - 3.2) / .3)
    for i in range(m): q.box((B - .24, .05, (L - 3.2) / m - .006), 'WoodOak' if not old else 'WoodOld', (0, F - .025, -L / 2 + 1.6 + (L - 3.2) * (i + .5) / m), edge=.008, along='x', steps=1)
    for z in np.linspace(-L * .3, L * .3, 6): [q.box((.1, H - .1, .12), 'WoodOak', (s * (B / 2 - .13), H / 2 + .05, z), edge=.015, along='y') for s in (-1, 1)]
    if n == 1: # goods under the open sky
        for i, (x, z, k) in enumerate(((-.85, 2.1, 0), (-.2, 2.2, 0), (.6, 2.1, 1), (-.8, 1.3, 1), (.1, 1.35, 1), (.85, 1.3, 0), (-.7, -.2, 2), (0, -.1, 2), (.7, -.25, 2), (-.4, .35, 2), (.3, .4, 2), (.95, .35, 2), (-.9, -1.1, 1), (-.05, -1.15, 1), (.8, -1.1, 1), (-.85, -2., 0), (-.2, -1.95, 0), (.45, -2.05, 0), (1.05, -1.9, 0))):
            c = V3(x, F + .005, z); T = about((0, 1, 0), rnd(-.2, .2)); [cask(q, c, T, 1.15, w, 1), crate(q, c, T, (.75, .62, .7), w, 1)][k] if k == 9 else None
            if k == 0: cask(q, c, T, 1.2, w, 1)
            elif k == 1: crate(q, c, T, (.74, .62, .7), w, 1 + i % 2)
            else: sack(q, c, T, 1.25, lying=False)
        sack(q, (-.3, F + .64, .1), about((0, 1, 0), .4), 1.1, lying=True); crate(q, V3(.4, F + .64, -1.1), about((0, 1, 0), -.2), (.66, .5, .6), w, 2); crate(q, V3(-.75, F + .64, -1.15), about((0, 1, 0), .15), (.6, .45, .6), w, 1); crate(q, V3(.1, F + .64, 1.4), about((0, 1, 0), .3), (.5, .4, .5), w, 1)
        for s in (-1, 1): q.box((.6, .3, .3), 'WoodOak', (.8, F + .15, s * (L / 2 - 1.8)), edge=.015, along='x') # a step
        q.box((.16, 1.9, .16), 'WoodOak', (0, 1.0, 3.3), edge=.03, along='y', ends=True); q.ring(.1, .015, 'Iron', (0, 1.85, 3.41), about((1, 0, 0), math.pi / 2), 12, 5); coil(q, V3(.0, 1.6, 3.4), .22); S['seat1'] = (0, H + .1, -4.6)
    else: # a house over the hold: people of two meters can stand in it
        z0, z1, x, y1, top = -2.9, 2.9, 1.12, F + 1.9, F + 1.96; ridge = lambda u: y1 + .32 * (1 - abs(u) / x)
        for s in (-1, 1):
            for i in range(5): q.box((.05, (y1 - F) / 5 - .006, z1 - z0), 'WoodPainted@main' if i != 1 else 'WoodPainted@trim', (s * x, F + (y1 - F) * (i + .5) / 5, 0), edge=.012, along='z', steps=3)
            for z in (-1.6, 0., 1.6):
                q.plain((.066, .36, .5), 'Glass@glass', (s * x, F + 1.35, z))
                for o in (-1, 1): X = s * x + o * .035; [q.box((.04, .05, .6), 'WoodPale', (X, F + 1.35 + k * .2, z), edge=.01) for k in (-1, 1)]; [q.box((.04, .42, .05), 'WoodPale', (X, F + 1.35, z + k * .275), edge=.01) for k in (-1, 0, 1)]
        q.prism([(-x, F - .02), (x, F - .02), (x, y1), (0, y1 + .32), (-x, y1)], .06, 'WoodPainted@main', (0, 0, z1), edge=.01)
        for s in (-1, 1): q.prism([(s * x, F - .02), (s * .43, F - .02), (s * .43, ridge(.43)), (s * x, y1)], .06, 'WoodPainted@main', (0, 0, z0), edge=.01); q.box((.07, top - F + .06, .11), 'WoodPale', (s * .445, F + (top - F) / 2 + .02, z0), edge=.012, along='y')
        q.prism([(-.43, top), (.43, top), (.43, ridge(.43)), (0, y1 + .32), (-.43, ridge(.43))], .06, 'WoodPainted@main', (0, 0, z0), edge=.01); q.box((1., .07, .12), 'WoodPale', (0, top + .035, z0), edge=.012)
        d = Piece('door', .004) # around its hinge at the left; closed as it stands
        for i in range(4): d.box((.198, top - F - .03, .036 - .005 * (i % 2)), 'WoodOak', (.105 + .2 * i, (top - F) / 2, 0), edge=.007, along='y')
        for o in (-1, 1): [d.box((.76, .1, .02), 'WoodDark', (.405, h, o * .025), edge=.006) for h in (.2, 1., 1.75)]; d.ball((.73, 1., o * .055), .024, 'Brass', 7)
        extra.append(d.make(at=(-.405, F + .01, z0)))
        for i in range(2): h = .24 * (2 - i); q.box((.95, h, .3), 'WoodOak', (0, F + h / 2, -L / 2 + 1.63 + .16 + .3 * i), edge=.015, along='x') # steps down from the deck
        for s in (-1, 1):
            for i in range(4): t0, t1 = i / 4, (i + 1) / 4; a, b = V3(s * lerp(x + .16, 0, t0), lerp(y1 - .03, y1 + .35, t0), 0), V3(s * lerp(x + .16, 0, t1), lerp(y1 - .03, y1 + .35, t1), 0); d = b - a; q.box((np.linalg.norm(d) + .05, .03, z1 - z0 + .3), 'WoodOld', (a + b) / 2 + V3(0, .015 * i, 0), about((0, 0, 1), math.atan2(d[1], d[0])), .008, along='z', steps=3)
        q.box((.14, .06, z1 - z0 + .34), 'WoodDark', (0, y1 + .4, 0), edge=.015)
        # in the house: a bed, a bench, a stove with its pipe, goods and a lantern; the middle stays free
        q.box((.62, .36, 1.95), 'WoodDark', (-.77, F + .18, 1.85), edge=.015); q.box((.58, .12, 1.88), 'Linen', (-.77, F + .42, 1.85), edge=.035, steps=2, ends=True); q.box((.61, .04, 1.2), 'Cloth@main', (-.77, F + .49, 1.6), edge=.015, steps=3, wear=.006); q.box((.5, .1, .3), 'Linen', (-.77, F + .52, 2.6), edge=.04, ends=True); q.box((.04, .5, 1.95), 'WoodOak', (-.45, F + .25, 1.85), edge=.01)
        q.box((.42, .05, 1.7), 'WoodPale', (.86, F + .45, -.3), edge=.012); [q.box((.36, .43, .05), 'WoodOak', (.86, F + .215, z), edge=.01) for z in (-1., .4)]; S['seat2'] = (.84, F + .48, -.3)
        q.lathe([(.2, 0), (.21, .04), (.19, .1), (.21, .3), (.19, .52), (.22, .54), (.22, .58), (.07, .6)], 'Iron', (.78, F + .06, 2.35), sides=12); [q.rod((.78 + .13 * math.cos(a), F, 2.35 + .13 * math.sin(a)), (.78 + .1 * math.cos(a), F + .08, 2.35 + .1 * math.sin(a)), .02, .025, 'Iron', 5) for a in (.8, 2.4, 3.9, 5.5)]; q.box((.02, .16, .2), 'Iron', (.575, F + .28, 2.35), edge=.006); q.rod((.78, F + .6, 2.35), (.78, y1 + .62, 2.35), .06, .06, 'Iron', 9); q.lathe([(.06, 0), (.1, .02), (.1, .07), (.06, .1)], 'Iron', (.78, y1 + .6, 2.35), sides=9); S['smoke'] = (.78, y1 + .78, 2.35)
        cask(q, V3(-.8, F + .005, .55), ONE, .95, w, 1); crate(q, V3(-.8, F + .005, -.2), about((0, 1, 0), .06), (.55, .5, .6), w, 1); sack(q, (-.8, F + .005, -.95), about((0, 1, 0), 1.3), 1.)
        g = Piece(); lantern(g, V3(0, 0, 0), 3, 'Iron'); o = V3(-.62, F + 1.45, .1); q.add(g, o, scale=.62); q.tube([o + V3(0, .39, 0), V3(-.62, ridge(.62), .1)], .007, 'Iron', 4); S['light'] = o + V3(0, .14, 0)
        S['seat1'] = (0, H + .1, -4.8); cask(q, V3(-.9, H + .06, 4.4), ONE, .9, w, 1); sack(q, (.7, H + .06, 4.5), ONE, 1.); coil(q, V3(.2, H + .16, 4.9), .24, about((1, 0, 0), -1.5), 5)
    r = Piece('rudder'); y = H + .5; r.tube([(0, .25, .9), (0, .1, 0), (0, -.35, -1.3), (0, -.62, -2.1)], [.03, .05, .05, .04], 'WoodOak', 8); R = [[V3(x_ * a, 0, 0) + mix((0, -.45, -1.6), (0, -1.05, -3.4), t) + V3(0, y_ * .03, 0) for x_, y_ in ((-1, 0), (0, 1), (1, 0), (0, -1))] for t, a in ((0, .05), (.2, .17), (.9, .26), (1, .22))]; r.loft(R, 'WoodOak'); q.rod((0, H, -L / 2 + .1), (0, y + .02, -L / 2 + .1), .05, .035, 'Iron', 7)
    S['water'] = (0, .45, 0); finish(f'Boats/Barge_{n}', [q.make(), r.make(at=(0, y, -L / 2 + .1))] + extra, S)

def RiverFerry(n):
    from ShipHull import lantern
    q = Piece('ferry', .006); S = {}; objs = []; L, B, H = 8., 3.8, .7; old = n == 2; flatboat(q, L, B, H, lambda i: 'WoodDark' if i == 0 else 'WoodOak' if n == 1 else 'WoodPainted@main', old, .36); m = int((L - 1.2) / .24)
    for i in range(m): z = -L / 2 + .6 + (L - 1.2) * (i + .5) / m; q.box((B - .22, .055, .232), ('WoodPale', 'WoodOak')[rng.randint(5) == 0], (rnd(-.01, .01), H - .04, z), edge=.008, along='x', steps=2, wear=.006); q.studs([(s * 1.4, H - .012, z) for s in (-1, 1)], (0, 1, 0), .015, sides=5) if i % 2 else None
    for e in (-1, 1): # ramps, that are let down at the shore
        p = Piece(f'ramp{1 if e > 0 else 2}', .005)
        for i in range(6): p.box((B - .5, .05, .23), 'WoodOak', (0, 0, e * (.13 + .235 * i)), edge=.01, along='x', steps=2)
        for x in (-1.2, 0, 1.2): p.box((.12, .07, 1.5), 'WoodDark', (x, -.055, e * .75), edge=.012); p.box((.09, .012, 1.3), 'Iron', (x, .03, e * .68), edge=.004)
        for i in range(2, 6, 1): p.box((B - .8, .025, .04), 'WoodDark', (0, .035, e * (.02 + .235 * i)), edge=.006)
        T = about((1, 0, 0), -e * .62); p.V = [v @ T.T for v in p.V]; objs.append(p.make(at=(0, H, e * (L / 2 - .1)))); [q.rope((s * 1.72, 1.75, e * 3.05), (s * 1.6, H + .82, e * (L / 2 + 1.05)), .014) for s in (-1, 1)]
    X = B / 2 - .16
    for s in (-1, 1):
        for i in range(5): z = -3. + 1.5 * i; hh = 1.1 if i not in (0, 4) else 1.4; q.box((.12, hh, .12), 'WoodOak', (s * X, H + hh / 2 - .05, z), edge=.02, along='y', ends=True)
        for y in (.55, 1.) if n == 1 else (1.,): q.tube([(s * X, H + y + rnd(-.015, .015), z) for z in np.linspace(-3., 3., 6)], .042, 'WoodOak' if not old else 'WoodOld', 7) if n == 1 else q.beam([(s * X, H + y, z) for z in np.linspace(-3., 3., 6)], (1, 0, 0), .16, .07, 'WoodDark', CAPRAIL)
        if n == 2: [q.rod((s * X, H, z), (s * X, H + 1., z + .0), .022, .018, 'WoodPale', 6) for z in np.linspace(-2.8, 2.8, 17)]
    x = B / 2 - .05
    if n == 1: # pulled along a rope across the river
        for z in (-2.4, 2.4): q.box((.18, 2.1, .18), 'WoodDark', (x, 1.5, z), edge=.025, along='y', ends=True); q.box((.4, .1, .12), 'WoodDark', (x + .14, 2.35, z), edge=.02); q.lathe([(.05, -.05), (.15, -.045), (.11, 0), (.15, .045), (.05, .05)], 'WoodPale', (x + .24, 2.2, z), about((1, 0, 0), math.pi / 2), 12); q.rod((x + .24, 2.2, z - .09), (x + .24, 2.2, z + .09), .02, .02, 'Iron', 6); q.box((.04, .3, .03), 'Iron', (x + .24, 2.28, z + .08), edge=.006)
        q.rope((x + .24, 2.33, -5.2), (x + .24, 2.33, 5.2), .024, 0, 6); q.box((.3, .06, 1.2), 'WoodPale', (-X + .25, H + .45, 0), edge=.014); [q.box((.26, .42, .07), 'WoodOak', (-X + .25, H + .22, z), edge=.012) for z in (-.45, .45)]; S['seat1'] = (-X + .25, H + .48, 0); S['seat2'] = (-X + .25, H + .48, .4)
        a = V3(-X, H + 1.25, 3.); q.box((.05, .5, .05), 'Iron', a + V3(0, .1, 0), along='y'); lantern(q, a + V3(0, .35, 0), 3, 'Iron'); S['light'] = a + V3(0, .57, 0)
    else: # a drum that winds up a chain, and a roof for travelers
        c = V3(x - .35, H + .75, 0); [q.prism([(-.35, -.75), (.35, -.75), (.12, .15), (-.12, .15)], .1, 'WoodDark', c + V3(0, 0, z), edge=.016) for z in (-.55, .55)]; q.lathe([(.05, -.7), (.05, -.5), (.24, -.48), (.24, -.42), (.15, -.4), (.15, .4), (.24, .42), (.24, .48), (.05, .5), (.05, .7)], 'WoodOak', c, about((1, 0, 0), math.pi / 2), 14)
        for i in range(9): q.ring(.165, .022, 'IronRust', c + V3(0, 0, -.34 + .085 * i), about((1, 0, 0), math.pi / 2), 14, 5)
        p = Piece('crank'); [p.box((.05, .05, .5), 'Iron', V3(0, 0, 0) + about((0, 0, 1), a) @ V3(0, .22, 0), about((0, 0, 1), a) @ about((1, 0, 0), math.pi / 2), .008) for a in (0, math.pi)]; [p.rod(about((0, 0, 1), a) @ V3(0, .45, 0), about((0, 0, 1), a) @ V3(0, .45, 0) + V3(0, 0, .3), .022, .025, 'WoodPale', 7) for a in (0, math.pi)]; objs.append(p.make(at=c + V3(0, 0, .72)))
        for z in (-3.3, 3.3): q.lathe([(.03, -.05), (.12, -.045), (.08, 0), (.12, .045), (.03, .05)], 'Iron', (x + .05, H + .2, z), about((0, 0, 1), math.pi / 2), 10)
        for sg in (-1, 1): # chain
            for i in range(40):
                z = sg * (.36 + .11 * i); q.tube([V3(x + (-.2 if i < 3 else 0) + (.0), H + (.92 if i < 1 else lerp(.88, .33, min(i / 26, 1))), z) + (V3(math.cos(a) * .035, 0, math.sin(a) * .075) if i % 2 else V3(0, math.cos(a) * .035, math.sin(a) * .075)) for a in np.linspace(0, math.tau, 7)[:-1]], .011, 'IronRust', 4, closed=True)
        for s in (0, 1):
            for z in (-1.7, 1.7): q.box((.1, 2.2, .1), 'WoodOak', (-X + .05 + s * 1.5, H + 1.07, z), edge=.016, along='y')
        for z in (-1.7, 1.7): q.box((1.75, .1, .1), 'WoodOak', (-X + .8, H + 2.2, z), edge=.016)
        for k in range(8): t = k / 7; q.box((.27, .035, 4.), 'RoofShingle', (-X - .1 + 1.8 * t, H + 2.3 + .34 * t, 0), about((0, 0, 1), .22), .01, along='z', steps=4)
        q.box((.4, .06, 2.8), 'WoodPale', (-X + .3, H + .45, 0), edge=.014, steps=1); [q.box((.34, .42, .08), 'WoodOak', (-X + .3, H + .22, z), edge=.014) for z in (-1.2, 0, 1.2)]
        for i in range(3): S[f'seat{i + 1}'] = (-X + .3, H + .48, -.9 + .9 * i)
        q.box((.05, .05, .5), 'WoodOak', (-X + .8, H + 2.2, 1.95), edge=.01); q.rope((-X + .8, H + 2.18, 2.12), (-X + .8, H + 1.88, 2.12), .01); lantern(q, V3(-X + .8, H + 1.3, 2.12), 3, 'Iron'); S['light'] = (-X + .8, H + 1.52, 2.12)
    S['water'] = (0, .3, 0); finish(f'Boats/RiverFerry_{n}', [q.make()] + objs, S)

def CityBoat(n):
    from ShipHull import carve
    q = Piece('boat', .002); S = {}; h = Hull(8.6, 1.42, .6, full=2.3, k=.34, sheer=(.62, .7), rise=(.32, .36), rake=(.7, .8), post=.015, ends=.75); strakes(q, h, 5, (lambda i, s: 'WoodPainted@main' if i < 4 else 'WoodDark') if n == 1 else (lambda i, s: 'WoodRed' if i < 4 else 'WoodPainted@main'), .025, 0, 22, .001, seam=.006); gunwale(q, h, 'WoodPainted@trim' if n == 1 else 'WoodDark', .055, .05, 22); ribs(q, h, np.linspace(-.7, .7, 9), 'WoodOak', .04, .03); floor(q, h, .12, -.55, .6, 5, 'WoodPale')
    for e in (-1, 1): # ends that curl up
        a = h.at(e, 1, 1) * V3(0, 1, 1); b = h.at(e, 0, 1) * V3(0, 1, 1); P = [b + V3(0, -.03, -.1 * e), mix(b, a, .5) + V3(0, 0, .02 * e), a, a + V3(0, .26, .12 * e), a + V3(0, .5, .1 * e), a + V3(0, .6, -.04 * e), a + V3(0, .53, -.15 * e), a + V3(0, .43, -.12 * e), a + V3(0, .44, -.05 * e)]; P = soft(P, 4); m = len(P); q.tube(P, [lerp(.05, .035, i / m) if i < m - 3 else .05 for i in range(m)], 'WoodDark' if n == 1 else 'WoodPainted@trim', 8); M = 'Brass@metal'
        for t in (.36, .44, .52): i = int(t * m); q.lathe([(.05, -.02), (.062, 0), (.05, .02)], M, P[i], upto(unit(P[i + 1] - P[i - 1])), 9)
        w = [t * e for t in np.linspace(.66, .95, 7)]
        for t0, t1 in zip(w, w[1:]): y0, y1 = h.top(t0) - .02, h.top(t1) - .02; w0, w1 = h.rim(t0) - .03, h.rim(t1) - .03; z0, z1 = h.at(t0, 1, 1)[2], h.at(t1, 1, 1)[2]; q.loft([[(-w0, y0, z0), (w0, y0, z0), (w0, y0 - .025, z0), (-w0, y0 - .025, z0)], [(-w1, y1, z1 - .008 * e), (w1, y1, z1 - .008 * e), (w1, y1 - .025, z1 - .008 * e), (-w1, y1 - .025, z1 - .008 * e)]], 'WoodDark')
        for s in (-1, 1): o = h.out(.62 * e, .75, s); carve(q, 'WoodPainted@trim', h.at(.55 * e, .72, s, .01), facing(o), s * e, .62)
    for i, z in enumerate((-.5, .75)): # seats with cushions
        w = h.inside(z / 4.3, .4) - .01; q.box((2 * w - .06, .12, .42), 'WoodDark', (0, .37, z), edge=.012, along='x')
        for x in (-.5, .5): q.lathe([(.5, 0), (.56, .03), (.55, .09), (.4, .12), (0, .125)], 'Velvet@main', (x * w, .43, z), sides=12, squash=(w * .92, .4))
        S[f'seat{2 * i + 1}'], S[f'seat{2 * i + 2}'] = (-w / 2, .55, z), (w / 2, .55, z)
        if i == 0: q.prism([(-w, 0), (w, 0), (w, .36), (w * .5, .5), (0, .56), (-w * .5, .5), (-w, .36)], .05, 'WoodDark', (0, .45, z - .26), about((1, 0, 0), -.16), .012); q.prism([(-w * .85, 0), (w * .85, 0), (w * .85, .3), (w * .45, .42), (0, .47), (-w * .45, .42), (-w * .85, .3)], .06, 'Velvet@main', (0, .5, z - .222), about((1, 0, 0), -.16), .025)
    q.box((.78, .012, 1.9), 'Carpet@accent', (0, .142, .15), edge=.004)
    if n == 2: # a roof of cloth on slender posts
        z0, z1 = -.85, 1.15; y = 1.85; X = .56
        for s in (-1, 1):
            for z in (z0, z1): q.lathe([(.022, 0), (.022, .1), (.014, .2), (.014, 1.05), (.026, 1.1), (.014, 1.16), (.018, 1.3)], 'WoodPainted@trim', (s * X, .57, z), sides=7)
        R = []
        for z in np.linspace(z0 - .12, z1 + .12, 7): sag = .03 * math.cos((z - .15) * 3.1); top = [(x, y + .3 * (1 - (x / .66) ** 2) ** .8 - .0 + sag * (1 - abs(x) / .66), z) for x in np.linspace(-.655, .655, 9)]; R.append(top + [(x, yy - .015, z) for x, yy, _ in top[::-1]])
        q.loft(R, 'Velvet@main'); q.angle = 50
        for s in (-1, 1): # its edge, cut in tongues
            m = 9
            for i in range(m): z = lerp(z0 - .12, z1 + .12, (i + .5) / m); d = (z1 - z0 + .24) / m / 2; q.prism([(-d, .02), (d, .02), (d, -.1), (0, -.17), (-d, -.1)], .012, 'Velvet@main' if i % 2 else 'Cloth@trim', (s * .66, y + .0, z), about((0, 1, 0), math.pi / 2)); q.ball((s * .66, y - .18, z), .014, 'Brass@metal', 5)
            for z in (z0, z1): R = [[(s * X + math.cos(a) * r * (1 + .25 * math.sin(a * 4)), yy, z + math.sin(a) * r) for a in np.linspace(0, math.tau, 13)[:-1]] for yy, r in ((1.83, .09), (1.5, .07), (1.22, .03), (1.0, .06), (.66, .085))]; q.loft(R, 'Cloth@trim'); q.ring(.04, .014, 'Rope', (s * X, 1.22, z), sides=9, around=5)
    from ShipHull import lantern
    a = V3(0, h.top(.72) + .0, h.at(.72, 1, 1)[2]); q.rod(a, a + V3(0, .3, 0), .02, .016, 'Brass@metal', 6); lantern(q, a + V3(0, .33, 0), 2, 'Brass@metal'); S['light'] = a + V3(0, .55, 0); q.prism([(-.05, 0), (.05, 0), (.03, .12), (.055, .2), (.05, .3), (-.0, .24), (-.04, .3), (-.035, .14)], .05, 'WoodOak', (h.rim(-.5) , h.top(-.5) + .03, -2.1), about((0, 1, 0), math.pi / 2), .008)
    S['stand'] = (0, h.top(-.72) , h.at(-.72, 1, 1)[2]); S['water'] = (0, .24, 0); finish(f'Boats/CityBoat_{n}', [q.make(), oar('oar1', 4.2, (h.rim(-.5), h.top(-.5) + .3, -2.1), (.42, -.42, -.5), 'WoodPale', 'WoodPale', .36)], S)

def dragon_head(p, at, size, mat, n):
    """Carved of one great beam: it looks along +z."""
    T = np.diag([1., 1, -1]) # the figureheads look along -z
    class C: pass
    k = Piece(); H = V3(0, 0, 0); q = lambda *v: H + V3(*v)
    sec = [(0, -.04, .2, .16, .13), (0, .02, .05, .17, .17), (0, .05, -.12, .15, .15), (0, .035, -.3, .1, .095), (0, .03, -.46, .075, .07), (0, .045, -.55, .06, .055)] # upper jaw and brow
    k.loft([[q(math.cos(a) * w * (1 if abs(math.cos(a)) < .8 else .95), y + math.sin(a) * h * (1. if math.sin(a) > 0 else .7), z) for a in np.linspace(0, math.tau, 11)[:-1]] for x, y, z, w, h in sec], 'M')
    k.loft([[q(math.cos(a) * w, y + math.sin(a) * h, z) for a in np.linspace(0, math.tau, 9)[:-1]] for y, z, w, h in ((-.12, .12, .12, .07), (-.17, -.05, .1, .06), (-.23, -.24, .07, .04), (-.25, -.42, .045, .03), (-.21, -.5, .02, .02))], 'M')
    for s in (-1, 1):
        FH.eye(k, q(s * .125, .1, -.13), .035, (s, .25, -.35), .32, -s * .2); FH.scroll(k, q(s * .055, .06, -.52), about((0, 1, 0), s * math.pi / 2), .045, .016, 1.3); FH.scroll(k, q(s * .15, -.03, .08), about((0, 1, 0), s * math.pi / 2), .08, .02, 1.6); FH.horn(k, [q(s * .1, .13, .02), q(s * .16, .24, .12), q(s * .15, .3, .3)], .05, 1)
        for i in range(7): FH.horn(k, [q(s * (.085 - .006 * i), -.02, -.22 - .05 * i), q(s * (.082 - .006 * i), -.075, -.225 - .05 * i)], .019, 0, 5); (FH.horn(k, [q(s * (.075 - .006 * i), -.19 - .008 * i, -.2 - .045 * i), q(s * (.075 - .006 * i), -.13 - .008 * i, -.205 - .045 * i)], .016, 0, 5) if i < 5 else None)
        FH.lock(k, [q(s * .1, .19, -.1), q(s * .13, .2, -.18), q(s * .1, .16, -.26)], .03)
    k.tube(soft([q(0, -.1, -.1), q(0, -.09, -.35), q(0, -.14, -.55), q(0, -.08, -.66)], 3), [.04, .04, .038, .034, .03, .027, .022, .018, .012, .005], 'M', 6, flat=.5)
    for i in range(4): FH.horn(k, [q(0, .16 - .03 * i, .06 + .07 * i), q(0, .27 - .02 * i, .14 + .08 * i), q(0, .28 - .03 * i, .24 + .08 * i)], .035, 0, 6)
    k.M = [mat] * len(k.M); p.add(k, at, T, size)
    f = len(k.F); p.F[-f:] = [tuple(reversed(x)) for x in p.F[-f:]]; p.U[-f:] = [list(reversed(x)) for x in p.U[-f:]]
def LongShip(n):
    q = Piece('ship', .003); S = {}; objs = []; h = Hull(15., 3.1, 1.05, full=2.3, k=.42, sheer=(.95, 1.05), rise=(.32, .35), rake=(1.1, 1.2), post=.03); strakes(q, h, 7, (lambda i, s: 'WoodOak' if i < 5 else ('WoodPainted@main' if i == 5 else 'WoodOak')) if n == 1 else (lambda i, s: 'WoodDark' if i != 6 else 'WoodPainted@accent'), .035, .03, 26, .002, seam=.01); gunwale(q, h, 'WoodDark' if n == 1 else 'WoodOak', .09, .07, 24); ribs(q, h, np.linspace(-.78, .78, 13), 'WoodOak', .08, .06, .036, v1=.9); floor(q, h, .34, -.72, .72, 7, 'WoodPale', .035)
    D = 'WoodDark' if n == 1 else 'WoodRed'; K = [h.at(t, 0, 1) * V3(0, 1, 1) - V3(0, .05, 0) for t in np.linspace(-.97, .97, 13)]; q.beam(K, (1, 0, 0), .13, .2, D, OCT(.15))
    for e in (-1, 1): # the high posts
        a, b = h.at(e, 1, 1) * V3(0, 1, 1), h.at(e, 0, 1) * V3(0, 1, 1); N = [b + V3(0, -.05, -.25 * e), mix(b, a, .45) + V3(0, 0, .08 * e), a + V3(0, 0, .06 * e), a + V3(0, .55, .2 * e), a + V3(0, 1.0, .1 * e), a + V3(0, 1.3, .0)]
        if e < 0: N = N[:4] + [a + V3(0, 1.0, .18 * e), a + V3(0, 1.4, -.02 * e), a + V3(0, 1.45, -.38 * e), a + V3(0, 1.15, -.5 * e), a + V3(0, .98, -.28 * e), a + V3(0, 1.1, -.14 * e)] if n == 1 else N[:4] + [a + V3(0, 1.1, .05 * e), a + V3(0, 1.55, -.3 * e), a + V3(0, 1.95, -.35 * e)]
        P = soft(N, 4); m = len(P); q.beam(P, (1, 0, 0), .17, .26, D, OCT(.26), taper=[lerp(1.05, .92 if e > 0 else .35, (i / (m - 1)) ** 1.5) for i in range(m)])
        for s in (-1, 1): # carved bands that wind along them
            Z = [P[int(t)] + V3(s * .088, math.sin(t * 1.1) * .055, 0) for t in np.linspace(m * .42, m - 3, 16)]; q.tube(Z, .017, 'WoodPainted@trim', 5); Z = [P[int(t)] + V3(s * .088, -math.sin(t * 1.1) * .055, 0) for t in np.linspace(m * .42, m - 3, 16)]; q.tube(Z, .014, 'WoodPainted@trim', 5)
        if e > 0: dragon_head(q, P[-1] + V3(0, .1, .06), 1.35, D, n)
        elif n == 2: [FH.feather(q, P[-1] - V3(0, .1, 0), (0, math.sin(a), math.cos(a)), (s, 0, 0), .5, .16, 0, .03, 4) for a in (.5, 1.1, 1.7, 2.3) for s in (-1, 1)]; [q.M.__setitem__(i, D) for i, v in enumerate(q.M) if v == 'M']
    for i, t in enumerate(np.linspace(-.6, .6, 9)): b = thwart(q, h, t, .74, .24, 'WoodPale', .045); w = h.inside(t, .74) * .55; S[f'seat{2 * i + 1}'], S[f'seat{2 * i + 2}'] = (-w, b[1], b[2]), (w, b[1], b[2])
    q.box((.5, .3, 1.7), D, (0, .5, .1), edge=.05, along='z', ends=True); top = mast(q, (0, .4, .1), 7.2, .13, 'WoodOak'); y = 2.55 if n == 1 else 5.9
    q.tube([(-3.2, y, .28), (0, y + .04, .26), (3.2, y, .28)] if n == 2 else [(.35, y, -4.3), (.3, y + .02, 0), (.35, y, 4.3)], [.05, .09, .05], 'WoodOak', 8)
    if n == 2: furled(q, (-3., y - .16, .28), (3., y - .16, .28), .19, 'Wool@sail', .6); [q.rope(top - V3(0, .5, 0), (s * 3., y + .05, .27), .015) for s in (-1, 1)]; [q.rope((s * 3.1, y - .05, .27), h.at(-.45, 1, s), .013) for s in (-1, 1)]
    else: # the yard is down: a tent of cloth lies over it at night
        for e in (-1, 1): [q.box((.1, 2.3, .07), 'WoodPale', (s * .55, 1.6, e * 3.), about((0, 0, 1), s * .46), .014, along='y', ends=True) for s in (-1, 1)]
        for s in (-1, 1):
            R = []
            for z in np.linspace(-3.6, 3.6, 13): c = .06 * math.sin(z * 4.2) ** 2 * (1 if abs(z) < 3.5 else .3); L_ = [(.35 * (1 if s > 0 else .2) if False else .33 * 0 + .35 - (.35 - s * .02) * 0, y + .1, z)] ; A, B_ = V3(.33, y + .1, z), V3(s * 1.45, 1.42, z); V = [mix(A, B_, t) + V3(-s * (.16 * math.sin(math.pi * t) + c * t), -.08 * math.sin(math.pi * t), 0) for t in (0, .25, .5, .75, 1)]; R.append(V + [v + V3(-s * .012, -.02, 0) for v in V[::-1]])
            q.loft(R, 'Wool@sail', mats=['Wool@sail'] * 10); [q.rope((s * 1.45, 1.44, z), h.at(z / 7.5, 1, s), .01) for z in (-3.5, -1.75, 0, 1.75, 3.5)]
        q.angle = 40
    for s in (-1, 1): [q.rope(h.at(t, 1, s), top - V3(0, .4, 0), .015) for t in (-.12, .0, .1)]
    q.rope(h.at(.97, 1, 1) * V3(0, 1, 1) + V3(0, .3, 0), top - V3(0, .3, 0), .017); q.rope(h.at(-.95, 1, 1) * V3(0, 1, 1) + V3(0, .3, 0), top - V3(0, .3, 0), .017)
    for s in (-1, 1): # oars, drawn in, and holes for them
        for i, t in enumerate(np.linspace(-.55, .55, 8)): o = h.at(t, h.v(.93), s, .012); q.lathe([(.05, -.012), (.075, -.01), (.075, .012), (.05, .015)], D, o, upto(h.out(t, .9, s)), 8)
        for j in range(4): q.tube([(s * (.62 + .06 * j), .82 + .07 * (j % 2), -3.3 + .12 * j), (s * (.62 + .06 * j), .84 + .07 * (j % 2), .8 + .12 * j)], [.03, .024], 'WoodPale', 6); q.box((.17, .02, .75), 'WoodPale', (s * (.62 + .06 * j), .84 + .07 * (j % 2), 1.1 + .12 * j), edge=.008, along='z')
    for x, z in ((-.55, 4.3), (.5, 4.2), (0, -4.6)): q.box((.62, .34, .42), 'WoodOak', (x, .53, z), about((0, 1, 0), rnd(-.2, .2)), .02, ends=True); q.box((.66, .08, .46), 'WoodDark', (x, .72, z), edge=.03, ends=True); [q.box((.04, .4, .44), 'Iron', (x + k * .2, .55, z), edge=.006, along='y') for k in (-1, 1)]
    objs.append(q.make()); t = -.74; a = h.at(t, 1, 1) + V3(.1, .02, 0); r = Piece('rudder'); L = [(0, .7, .07, .05), (0, .1, .08, .06), (0, -.5, .1, .05), (0, -1.1, .2, .035), (0, -1.75, .22, .025), (0, -1.85, .16, .02)]; r.loft([[(x * b, y_, z * w - (.08 if y_ < -.6 else 0)) for x, z in ((0, -1), (1, -.3), (1, .3), (0, 1), (-1, .3), (-1, -.3))] for _, y_, w, b in L], 'WoodOak'); r.tube([(0, .6, 0), (-.4, .62, .1), (-.95, .6, .15)], [.035, .03, .024], 'WoodPale', 7); r.box((.14, .16, .16), 'Leather', (0, .0, 0), edge=.03); objs.append(r.make(at=a)); S['steer'] = (.4, h.top(t) - .3, a[2] + .3); S['water'] = (0, .62, 0); finish(f'Boats/LongShip_{n}', objs, S)

def Wreck(n):
    from ShipHull import cask, STYLES
    q = Piece('wreck', .008); M = lambda i, s: ('WoodOld', 'WoodOld', 'WoodDark', 'WoodOld')[rng.randint(4)]; T = ONE; at = V3(0, 0, 0)
    def debris(k, r=3.):
        for _ in range(k): a = rnd(0, 6.28); d = rnd(r * .6, r); q.box((rnd(.7, 1.9), .05, rnd(.16, .26)), 'WoodOld', V3(math.cos(a) * d, .02, math.sin(a) * d * 1.4) - at, about((0, 1, 0), rnd(0, 3)) @ about((0, 0, 1), rnd(-.06, .06)), .01, steps=1, wear=.015)
    if n == 1: # ribs like those of a whale, a few planks left
        h = Hull(11., 3.8, 2.1, full=2.2, k=.4, sheer=(.5, .8), rise=(.2, .3), rake=(.4, 1.), stern=-.9); H = [(s, i, a, b) for s in (-1, 1) for i in range(7) for a, b in ([(-.95, -.9 + rnd(0, .7)), (rnd(.1, .75), 1.02)] if i < 3 else [(-1, .55 + rnd(-.1, .35))] if i < 5 else [(-1, 1.1)])]; strakes(q, h, 7, M, .06, 0, 20, .02, H, splinter=.05)
        for t in np.linspace(-.84, .86, 14):
            for s in (-1, 1):
                v1 = rnd(.45, 1.) if rng.rand() < .55 else 1.; P = [h.at(t, v, s, -.1) for v in np.linspace(.004, v1, 8)]; q.beam(P, (0, 0, 1), .17, .15, 'WoodOld', OCT(.18), taper=[1, 1, 1, 1, .95, .9, .85, .6 if v1 < 1 else .8])
        q.beam([h.at(t, 0, 1) * V3(0, 1, 1) + V3(0, .02, 0) for t in np.linspace(-.92, .97, 11)], (1, 0, 0), .28, .34, 'WoodDark', OCT(.15)); P = [h.at(1, v, 1) * V3(0, 1, 1) + V3(0, 0, .08) for v in np.linspace(0, 1, 6)]; P.append(P[-1] + V3(0, .7, .28)); q.beam(P, (1, 0, 0), .25, .32, 'WoodOld', OCT(.2)); q.beam([h.at(-.9, v, 1) * V3(0, 1, 1) for v in np.linspace(0, .8, 4)], (1, 0, 0), .22, .25, 'WoodOld', OCT(.2)); T = about((0, 0, 1), .17); at = V3(0, -.35, 0)
    elif n == 2: # the bow, thrown upon the beach, its deck open
        h = Hull(12., 3.9, 2.3, full=2.3, k=.42, sheer=(.3, .9), rise=(.1, .4), rake=(.4, 1.2), stern=-.12); H = [(s, i, -.2, rnd(-.08, .25)) for s in (-1, 1) for i in range(8)] + [(1, 5, .35, .62), (1, 4, .42, .58)]; strakes(q, h, 8, lambda i, s: 'WoodPainted@main' if i == 6 else M(i, s), .06, .0, 24, .012, H, splinter=.04, seam=.016); stem(q, h, 'WoodDark', .26, .34, (.3, .55)); ribs(q, h, np.linspace(-.06, .84, 8), 'WoodOld', .16, .13, .07); gunwale(q, h, 'WoodOld', .18, .12, 12)
        for i in range(9):
            t = .3 + .065 * i; y = 1.95 + .3 * t * t; w = h.inside(t, y, .08)
            if w > .15 and i not in (1, 3): q.box((2 * w, .06, .33), 'WoodOld', (rnd(-.03, .03), y, 6 * t), about((0, 0, 1), rnd(-.02, .02)), .012, along='x', steps=2)
        a, b = V3(0, 2.5, 3.6), V3(0, 4.9, 8.6); q.tube([mix(a, b, t) for t in (0, .5, 1)], [.17, .15, .1], 'WoodOak', 10); q.tube([mix(a, b, 1.) + V3(*rng.uniform(-.04, .04, 3)), mix(a, b, 1.05), mix(a, b, 1.09) + V3(.03, .03, 0)], [.095, .05, .008], 'WoodPale', 6); [q.rope(mix(a, b, .85), h.at(.9, 1, s), .018, .12, 5) for s in (-1, 1)]; T = about((0, 0, 1), -.3) @ about((1, 0, 0), .06); at = V3(0, -.45, -2.6)
    elif n == 3: # upside down
        h = Hull(8.4, 2.9, 1.35, full=2.2, k=.4, sheer=(.12, .3), rise=(.1, .2), rake=(.2, .6), stern=-.88); H = [(1, 2, -.1, .3), (1, 3, .02, .42), (-1, 4, -.6, -.25), (1, 1, .1, .22), (-1, 1, .4, .66), (-1, 0, .45, .58)]; strakes(q, h, 7, M, .045, .02, 20, .012, H, splinter=.045); stem(q, h, 'WoodDark', .16, .22, (.1, .2)); transom(q, h, 'WoodOld', .07); ribs(q, h, np.linspace(-.75, .8, 9), 'WoodOak', .1, .08, .05); gunwale(q, h, 'WoodOld', .12, .09, 14); T = about((0, 0, 1), math.pi - .3); at = V3(0, 1.75, 0)
    else: # the stern, half sunk, with the stump of its mast
        h = Hull(13., 4.2, 2.7, full=2.4, k=.42, sheer=(.8, .2), rise=(.3, .1), rake=(.5, .3), stern=-.94, aft=11); H = [(s, i, rnd(-.12, .2), 1.1) for s in (-1, 1) for i in range(9)] + [(1, 6, -.6, -.35), (1, 5, -.55, -.42), (-1, 7, -.3, -.1)]; strakes(q, h, 9, lambda i, s: 'WoodPainted@main' if i == 7 else M(i, s), .07, 0, 24, .014, H, splinter=.05, seam=.016); transom(q, h, 'WoodDark', .09); ribs(q, h, np.linspace(-.84, .12, 8), 'WoodOld', .17, .14, .08); gunwale(q, h, 'WoodOld', .2, .13, 10, -.05); stem(q, h, 'WoodDark', .28, .36, ends=(), t1=.2)
        z = h.at(-.94, .8, 1)[2]
        for x in (-.7, 0, .7): q.box((.6, .1, .1), 'WoodPainted@trim', (x, 2.05, z - .05), edge=.02); q.box((.6, .1, .1), 'WoodPainted@trim', (x, 2.72, z - .05), edge=.02); [q.box((.09, .75, .1), 'WoodPainted@trim', (x + s * .26, 2.4, z - .05), edge=.02, along='y') for s in (-1, 0, 1)]; q.plain((.48, .58, .03), 'WoodDark', (x, 2.38, z - .06))
        for i in range(13):
            t = -.86 + .068 * i; y = 2.25; w = h.inside(t, y, .1)
            if i not in (3, 7, 8, 11): q.box((2 * w - (.9 if i > 9 else 0), .065, .4), 'WoodOld', (-.45 if i > 9 else 0, y, 6.5 * t), about((0, 0, 1), rnd(-.015, .015)), .012, along='x', steps=2)
        q.tube([(0, .2, -1.6), (.02, 2.4, -1.6), (.08, 4.2, -1.65)], [.2, .19, .17], 'WoodOak', 11); [FH.horn(q, [(.08 + math.cos(a) * .09, 4.12, -1.65 + math.sin(a) * .09), (.1 + math.cos(a) * .12, 4.6 + .3 * (i % 2), -1.68 + math.sin(a) * .12)], .075, 0, 5) for i, a in enumerate(np.linspace(0, 5.2, 6))]; q.M = ['WoodPale' if m == 'M' else m for m in q.M]
        q.tube([(.3, 2.35, -1.2), (1.9, 1.9, 1.2), (3.2, .9, 3.4)], [.13, .12, .06], 'WoodOak', 9); q.rope((.08, 4.1, -1.6), (1.9, 2.0, 1.2), .02, .3, 7); T = about((0, 0, 1), .24) @ about((1, 0, 0), .16); at = V3(0, -.75, 1.6)
    if n in (2, 4): # the sea has filled it with sand, almost up to the deck
        R = []; ends = np.linspace(-.14, .9, 14) if n == 2 else np.linspace(.2, -.9, 14); up = T @ V3(0, 1, 0)
        for i, u in enumerate(ends):
            top = lerp(.35, 1.42 if n == 2 else 1.6, step(0, .4, i / 13)) + rnd(-.04, .04); K = [[h.at(u, v, s, -.13) for v in np.linspace(.01, .97, 40)] for s in (-1, 1)]; mid = K[0][0] * V3(0, 0, 1) + V3(0, max(top, K[0][0][1] + .15), 0); level = (T @ mid)[1]; side = []
            for k in K: ks = [p for p in k if (T @ p)[1] <= level]; side.append([ks[int(j)] for j in np.linspace(0, len(ks) - 1, 6)] if ks else [k[0]] * 6)
            a, b = side[0][-1], side[1][-1]; R.append(side[0][::-1] + side[1][1:] + [mix(b, a, j / 6) + V3(0, .06 * math.sin(j / 6 * math.pi) + rnd(-.03, .03), 0) for j in range(1, 6)])
        q.loft(R, 'Ground_Sand_1')
    v = np.concatenate(q.V)
    for _ in range(70 if n != 3 else 40): # weed and shells
        w = v[rng.randint(len(v))]; o = unit(w * V3(1, 0, 0) + V3(0, -.3 if n != 3 else .6, 0)); (q.lathe([(.05, 0), (.04, .03), (.015, .05)], 'StonePale', w, upto(o), 5) if rng.rand() < .6 else q.lathe([(.16, -.01), (.13, .02), (.05, .035)], 'Moss', w, upto(o), 7))
    for i in range(9): w = v[rng.randint(len(v))]; FH.lock(q, [w, w + V3(.05, -.2, .03), w + V3(-.04, -.45, .06), w + V3(.03, -.7, .0)], .035, 4, .35)
    q.M = ['Moss' if m == 'M' else m for m in q.M]; q.V = [np.concatenate(q.V) @ T.T + at]; 
    k = Piece('x', .01); debris_at = at; at = V3(0, 0, 0); debris(9 if n != 3 else 6, 3.4 if n != 3 else 2.8); cask(q, V3(2.6, .02, 1.7), about((0, 1, 0), .5) @ about((1, 0, 0), 1.45), 1.1, STYLES[3], 3)
    finish(f'Boats/Wreck_{n}', [q.make()], {})

KINDS = dict(RowBoat=(RowBoat, 4), Raft=(Raft, 3), FishingBoat=(FishingBoat, 3), Canoe=(Canoe, 3), Barge=(Barge, 2), RiverFerry=(RiverFerry, 2), CityBoat=(CityBoat, 2), LongShip=(LongShip, 2), Wreck=(Wreck, 4))
if __name__ == '__main__':
    for name, (f, m) in KINDS.items():
        for n in range(1, m + 1):
            if ARGS and not any(a in (name, f'{name}_{n}') for a in ARGS): continue
            reset(100 + n); f(n)
