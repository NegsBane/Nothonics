"""Bows, crossbows, whips and chains, what is worn on the hand, and what is thrown or carried: see ArmsKit.py for how a thing must lie.
On the hand: the engine's fist (Humanoid.cpp, addHand) has its four fingers in a row along y, thumb side at +y (.058), finger bends toward -z (-.035), and the
forearm leaves toward +z. A blow goes toward +y. So what is worn here sits around that fist, the same for the right and the left hand, and strikes toward +y."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ArmsKit import *

# ---- Tools of this set ---------------------------------------------------------------------------------------------------
OVAL = [(math.cos(a), math.sin(a)) for a in np.linspace(0, math.tau, 8, False)]; DIAMOND = [(1, 0), (0, 1), (-1, 0), (0, -1)]; SLAB = [(1, .45), (.62, 1), (-.62, 1), (-1, .45), (-1, -.45), (-.62, -1), (.62, -1), (1, -.45)]
DSHAPE = [(1, .15), (.8, 1), (-.8, 1), (-1, .15), (-.75, -.6), (-.3, -1), (.3, -1), (.75, -.6)] # flat toward the front, round toward the string
def sweep(P, A, B, mat='WoodDark', side=(1, 0, 0), shape=OVAL, angle=40, closed=False):
    """A section along a line: A is its half size along `side`, B its half size across that (v = 1 is toward -z for a line along +y)."""
    P = [Vector(p) for p in P]; n = len(P); A = [A] * n if isinstance(A, (int, float)) else A; B = [B] * n if isinstance(B, (int, float)) else B; m = len(shape); V = []; F = []; U = []; run = [0.]; R = []
    for i in range(n):
        t = ((P[(i + 1) % n] - P[i - 1]) if closed else P[min(i + 1, n - 1)] - P[max(i - 1, 0)]).normalized(); s = Vector(side); s = s - t * s.dot(t); s = s.normalized() if s.length > 1e-5 else t.orthogonal().normalized(); w = t.cross(s); R.append([P[i] + s * (u * A[i]) + w * (v * B[i]) for u, v in shape]); V += R[-1]
        if i: run.append(run[-1] + (P[i] - P[i - 1]).length)
    f = [[0.] for _ in R]
    for i, r in enumerate(R):
        for j in range(m): f[i].append(f[i][-1] + (r[(j + 1) % m] - r[j]).length)
    for i in range(n if closed else n - 1):
        k = (i + 1) % n; e = run[k] if k else run[-1] + (P[0] - P[-1]).length
        for j in range(m): q = (j + 1) % m; F.append((i * m + j, i * m + q, k * m + q, k * m + j)); g = [(f[i][x] + f[k][x]) / 2 for x in (j, j + 1)]; U += [(g[0], run[i]), (g[1], run[i]), (g[1], e), (g[0], e)]
    if not closed:
        F += [tuple(range(m))[::-1], tuple(range((n - 1) * m, n * m))]
        for r, ids in ((0, range(m - 1, -1, -1)), (n - 1, range(m))): U += [(shape[j][0] * A[r], shape[j][1] * B[r]) for j in ids]
    return soften(new('sweep', V, F, mat, U), angle)
def fine(pts, steps, *lists):
    """A soft line through the points, and the lists of numbers for its places."""
    P = curve(pts, steps); t = np.linspace(0, len(pts) - 1, len(P)); return [P] + [np.interp(t, range(len(pts)), [l] * len(pts) if isinstance(l, (int, float)) else l) for l in lists]
def soft(pts, A, B, mat='WoodDark', steps=4, **k): P, a, b = fine(pts, steps, A, B); return sweep(P, list(a), list(b), mat, **k)
def rope(pts, r, mat='Rope', steps=5, sides=6): P, q = fine(pts, steps, r); return tube(P, list(q), sides, mat)
FEATHER = [(0, .3), (.18, .8), (.45, 1), (.72, .8), (.9, .42), (1, .02)]; FLAME = [(0, .55), (.18, 1), (.4, .8), (.65, .45), (.85, .2), (1, .01)]; FANG = [(0, 1), (.3, .86), (.6, .6), (.85, .28), (1, .01)]; KITE = [(0, .15), (.35, 1), (1, .02)]
def leaf(at, to, w, t, mat, bend=(0, 0, 0), prof=FEATHER, side=(1, 0, 0), shape=DIAMOND, angle=20, wave=0.):
    """A flat pointed thing from here to there, w wide in all and t thick; bend: how far its middle stands aside; wave: how far it winds, as a flame."""
    a, b, d = Vector(at), Vector(to), Vector(bend); c = (b - a).cross(Vector(side)).normalized(); P = [a + (b - a) * k + d * (4 * k * (1 - k)) + c * (wave * math.sin(k * math.tau)) for k, _ in prof]; return sweep(P, [max(t / 2 * min(1, q * 1.3), .0003) for _, q in prof], [max(w / 2 * q, .0003) for _, q in prof], mat, side, shape, angle)
def aim(o, at, to):
    """Turns what stands on z = 0 so that it points there, and puts it at its place."""
    o.data.transform(Matrix.Translation(at) @ Vector((0, 0, 1)).rotation_difference(Vector(to)).to_matrix().to_4x4()); o.data.update(); return o
def crystal(at, to, r, mat='CrystalClear@frost', sides=6, foot=.0):
    d = Vector(to) - Vector(at); l = d.length; return aim(lathe([(0, -foot), (r * .72, -foot), (r, l * .18), (r * .82, l * .66), (0, l)], sides, mat=mat, angle=5), at, d)
def gem(at, r, mat='Glow@glow', long=1.4, to=(0, 1, 0), sides=6): return aim(lathe([(0, -r * long), (r, -r * .2), (r, r * .2), (0, r * long)], sides, mat=mat, angle=5), at, to)
def spike(at, to, r, mat='Steel', sides=6, neck=.0): d = Vector(to) - Vector(at); l = d.length; return aim(lathe([(r * .9, -neck), (r, 0), (r * .5, l * .55), (0, l)], sides, mat=mat, angle=30), at, d)
def ball(at, r, mat='Iron', sides=12, squash=1., to=(0, 0, 1)): return aim(lathe([(r * math.sin(a), -r * squash * math.cos(a)) for a in np.linspace(0, math.pi, max(5, sides // 2 + 1))], sides, mat=mat), at, to)
def star(n, R, r, at, h=.008, mat='Gold', turn=0., wide=None, x=0.):
    """A star in the y-z plane whose rays have an edge along their middle; wide: other lengths for every second ray."""
    V = [(x + h, *at), (x - h, *at)]
    for i in range(2 * n): q = r if i % 2 else (wide if wide and i % 4 else R); a = turn + math.pi * i / n; V.append((x, at[0] + q * math.cos(a), at[1] + q * math.sin(a)))
    F = []
    for i in range(2 * n): a, b = 2 + i, 2 + (i + 1) % (2 * n); F += [(0, a, b), (1, b, a)]
    return clean(new('star', V, F, mat), 'y', 3)
def band(y0, y1, r, mat='Brass', sides=14, at=(0, 0, 0), flat=1.): return rod([(r * .8, y0), (r, y0 + (y1 - y0) * .2), (r, y0 + (y1 - y0) * .8), (r * .8, y1)], sides, mat, flat, 40, at)
def link(at, to, turn, l=.03, w=.018, r=.0028, mat='Iron', sides=5):
    """One link of a chain that runs that way."""
    h = l / 2 - w / 2; P = [(w / 2 * math.cos(a), 0, w / 2 * math.sin(a) + (h if math.sin(a) >= 0 else -h)) for a in np.radians((0, 60, 120, 180, 180.01, 240, 300, 359.99))]; o = tube(P, r, sides, mat, closed=True); o.data.transform(Matrix.Rotation(turn, 4, 'Z')); return aim(o, at, to)
def even(pts, gap):
    """Places along the soft line through the points, each so far from the last."""
    P = curve(pts, 14); L = np.concatenate([[0], np.cumsum([(P[i + 1] - P[i]).length for i in range(len(P) - 1)])]); n = max(2, round(L[-1] / gap)); s = np.linspace(0, L[-1], n + 1); A = np.array([list(p) for p in P]); return [Vector([np.interp(q, L, A[:, k]) for k in range(3)]) for q in s]
def chain(pts, l=.03, w=.018, r=.0028, mat='Iron', sides=5): P = even(pts, l - 2.1 * r); return [link((P[i] + P[i + 1]) / 2, P[i + 1] - P[i], (i % 2) * math.pi / 2 + .3, l, w, r, mat, sides) for i in range(len(P) - 1)]
def sheet(outline, thick, mat='Steel', edge=0., x=0.):
    """As plate() of ArmsKit, also for shapes with hollows (that one fills them)."""
    P = np.array(outline, float); P = P if sum(P[i - 1, 0] * P[i, 1] - P[i, 0] * P[i - 1, 1] for i in range(len(P))) > 0 else P[::-1]; n = len(P); h = thick / 2; Q = P
    if edge:
        A = P - np.roll(P, 1, 0); A /= np.linalg.norm(A, axis=1)[:, None]; B = np.roll(A, -1, 0); N = np.stack([-(A + B)[:, 1], (A + B)[:, 0]], 1); N /= np.linalg.norm(N, axis=1)[:, None]; Q = P + N * edge / np.maximum((N * np.stack([-A[:, 1], A[:, 0]], 1)).sum(1), .5)[:, None]
    from mathutils.geometry import tessellate_polygon; T = [t if (Q[t[1], 0] - Q[t[0], 0]) * (Q[t[2], 1] - Q[t[0], 1]) > (Q[t[1], 1] - Q[t[0], 1]) * (Q[t[2], 0] - Q[t[0], 0]) else t[::-1] for t in tessellate_polygon([[Vector((*p, 0)) for p in Q]])]
    L = [(h, Q), (0, P), (-h, Q)] if edge else [(h, P), (-h, P)]; V = [(x + a, *p) for a, S in L for p in S]; k = len(L) - 1; F = [tuple(t) for t in T] + [tuple(k * n + i for i in t[::-1]) for t in T] + [(a * n + i, (a + 1) * n + i, (a + 1) * n + (i + 1) % n, a * n + (i + 1) % n) for a in range(k) for i in range(n)]
    return clean(new('sheet', V, F, mat), 'y', 20)

# ---- Bows ------------------------------------------------------------------------------------------------------------------
class Limbs:
    """Both limbs of a bow: half has (y, z) from its middle to its upper tip, A and B its half width (x) and half thickness there."""
    def __init__(s, half, A, B, steps=5): s.P, s.a, s.b = fine([(0, y, z) for y, z in half], steps, A, B); s.n = len(s.P)
    def both(s, P, a, b): f = lambda p: Vector((p[0], -p[1], p[2])); return [f(p) for p in P[:0:-1]] + list(P), list(a[:0:-1]) + list(a), list(b[:0:-1]) + list(b)
    def body(s, mat, shape=OVAL, e=0., out=0., **k):
        """out: this layer lies so far before the middle one."""
        P = [p + s.across(i) * (out * float(np.clip((p.y - .05) / .03, -.4, 1))) for i, p in enumerate(s.P)]; thin = [.80 + .20 * float(np.clip((abs(p.y) - .044) / .02, 0, 1)) for p in s.P]; P, a, b = s.both(P, (s.a + e) * thin, (s.b + e) * thin); return sweep(P, a, b, mat, shape=shape, **k)
    def across(s, i): t = (s.P[min(i + 1, s.n - 1)] - s.P[max(i - 1, 0)]).normalized(); return Vector((0, t.z, -t.y)) # toward the front
    def at(s, t): """The place t (0 to 1) along the upper limb: point, half width, half thickness, direction, the way to the front."""; q = t * (s.n - 1); i = min(int(q), s.n - 2); f = q - i; return s.P[i].lerp(s.P[i + 1], f), s.a[i] + (s.a[i + 1] - s.a[i]) * f, s.b[i] + (s.b[i + 1] - s.b[i]) * f, (s.P[i + 1] - s.P[i]).normalized(), s.across(i).lerp(s.across(i + 1), f).normalized()
    def wrap(s, t0, t1, mat='Rope', e=.0014, turns=4):
        """Cord or metal around both limbs."""
        o = []; q = [s.at(t) for t in np.linspace(t0, t1, 2 * turns + 1)]; w = [e if i % 2 else e * .35 for i in range(len(q))]; a = [x[1] + d for x, d in zip(q, w)]; b = [x[2] + d for x, d in zip(q, w)]
        for m in (1, -1): o.append(sweep([(p[0].x, m * p[0].y, p[0].z) for p in q], a, b, mat, angle=30))
        return o
def two(f): return [x for m in (1, -1) for x in f(m)]
def cord(y, z, mat='Linen'): return tube([(0, -y, z), (0, y, z)], .0022, 6, mat)

@arm
def Shortbow():
    l = Limbs([(0, 0), (.07, .001), (.18, .014), (.30, .052), (.40, .110), (.455, .158)], [.013, .0135, .015, .014, .011, .007], [.012, .012, .0105, .009, .0075, .006]); p = l.P[-1]
    return [l.body('WoodOak', DSHAPE), grip(-.055, .055, .0162, 'Leather', 8, 1.), *l.wrap(.16, .20, 'Rope', .0018, 3), *l.wrap(.44, .54, 'Rope', .0018, 5), *l.wrap(.86, .92, 'Rope', .0018, 3), cord(.437, .146), *two(lambda m: [soft([(0, m * .445, .148), (0, m * .468, .172), (0, m * .478, .192)], [.0085, .007, .003], [.0075, .006, .003], 'Bone', 3)]),
            leaf((.012, -.075, -.004), (.026, -.20, -.045), .028, .003, 'Feathers@silvery', (0, 0, -.01)), leaf((.012, -.075, .0), (.012, -.185, -.075), .024, .003, 'Feathers@crimson', (0, 0, -.008)), tube([(.013, -.068, 0), (.014, -.085, -.008)], .003, 6, 'Rope')]
@arm
def Longbow():
    h = [(0, 0), (.10, .001), (.28, .020), (.46, .062), (.61, .117), (.69, .155)]; A = [.0145, .0145, .0145, .013, .010, .007]; l = Limbs(h, A, [.0125, .0125, .0125, .011, .0085, .0065], 5)
    return [l.body('WoodRed', DSHAPE), l.body('WoodPale', SLAB, -.0008, .0055), grip(-.055, .055, .0162, 'LeatherDark', 9, 1.), cord(.680, .154), *l.wrap(.13, .15, 'Rope', .0015, 2), *two(lambda m: [soft([(0, m * .668, .142), (0, m * .695, .160), (0, m * .712, .166), (0, m * .72, .156)], [.0095, .0085, .006, .002], [.009, .0085, .005, .002], 'Bone', 3)])]
@arm
def RecurveBow():
    l = Limbs([(0, 0), (.06, 0), (.13, -.010), (.25, .012), (.37, .078), (.455, .134), (.515, .138), (.555, .098), (.570, .048)], [.014, .015, .019, .023, .022, .019, .016, .013, .009], [.013, .013, .012, .009, .008, .007, .007, .007, .006])
    return [l.body('WoodDark', SLAB), l.body('WoodPale', SLAB, -.0015, .0045), grip(-.052, .052, .0162, 'Leather', 8, 1.), cord(.488, .1465), *two(lambda m: [soft([(0, m * .055, 0), (0, m * .085, -.006), (0, m * .125, -.012), (0, m * .19, -.004), (0, m * .23, .006)], [.0155, .019, .021, .022, .018], [.014, .024, .024, .015, .010], 'WoodRed', 3, shape=SLAB)]),
            *l.wrap(.355, .385, 'Brass', .0014, 1), *l.wrap(.70, .73, 'Brass', .0014, 1), *l.wrap(.955, .985, 'Brass', .0014, 1)]
@arm
def ElvenBow():
    l = Limbs([(0, 0), (.06, .0), (.15, -.040), (.27, -.046), (.42, .020), (.55, .102), (.635, .137), (.69, .112), (.712, .060), (.700, .030)], [.0125, .0135, .0150, .0155, .0145, .013, .012, .010, .008, .002], [.0125, .0135, .0150, .0145, .013, .0115, .0105, .009, .007, .002]); o = [l.body('WoodPale', OVAL), cord(.632, .1455, 'Silver'), grip(-.05, .05, .0162, 'LeatherPale@greenish', 8, 1.)]
    for m in (1, -1):
        for t, k, w in ((.17, .170, .052), (.30, .165, .046), (.44, .145, .040), (.57, .115, .034)):
            p, a, b, d, f = l.at(t); q = p + f * b * .3; e = q + d * k * .86 + f * k * .42; g = lambda v: (v[0], m * v[1], v[2]); o.append(leaf(g(q), g(e), w, .009, 'Gold' if t in (.30, .57) else 'Steel@greenish', g(f * .014)))
        o.append(tube([(1.18 * a * math.cos(u), m * (p.y + f.y * 1.18 * b * math.sin(u)), p.z + f.z * 1.18 * b * math.sin(u)) for t, u in zip(np.linspace(.13, .92, 60), np.linspace(0, 6 * math.tau, 60)) for p, a, b, d, f in [l.at(t)]], .0024, 5, 'Gold'))
        o += [band(m * .058 - .006, m * .058 + .006, .0165, 'Gold'), gem((0, m * .080, -.022), .009, 'Glow@glow', 1.5)]
    return o
@arm
def CompositeBow():
    l = Limbs([(0, .0), (.05, .0), (.10, -.032), (.18, -.056), (.28, -.028), (.36, .045), (.405, .118), (.428, .140)], [.013, .014, .016, .020, .021, .019, .014, .011], [.013, .0125, .0115, .010, .009, .009, .009, .009])
    return [l.body('Horn@black', SLAB), l.body('LeatherPale@star', SLAB, -.001, .0045), grip(-.047, .047, .0162, 'LeatherPale@crimson', 7, 1.), cord(.436, .1500), *l.wrap(.20, .25, 'Linen', .0016, 3), *l.wrap(.50, .55, 'Linen', .0016, 3), *l.wrap(.82, .97, 'Linen', .0018, 6),
            *two(lambda m: [soft([(0, m * .405, .118), (0, m * .435, .142), (0, m * .485, .122), (0, m * .545, .086), (0, m * .568, .074)], [.0095, .010, .0085, .007, .005], [.010, .012, .012, .010, .006], 'Bone', 3, shape=SLAB, angle=25), soft([(0, m * .548, .096), (0, m * .566, .102), (0, m * .582, .094)], [.006, .005, .002], [.006, .005, .002], 'Bone', 3)])]
@arm
def MagicalBow():
    c = Limbs([(0, 0), (.08, 0), (.18, -.020), (.32, .010), (.45, .075), (.53, .130)], .01, .01, 8); o = [cord(.535, .137, 'Silver'), grip(-.052, .052, .0162, 'LeatherPale@violet', 8, 1.)]; tt = np.linspace(.15, 1, 44); R = lambda k: .003 + .021 * abs(math.sin(k * math.pi * 3)) ** .8 * (1 - .45 * k)
    for m in (1, -1):
        o += [soft([(0, m * .045, 0), (0, m * .07, 0), (0, m * .10, -.004)], [.015, .020, .011], [.015, .020, .011], 'Gold', 3)]
        for s, mm in ((1, 'Steel@violet'), (-1, 'Gold')):
            P = []
            for k, t in zip(np.linspace(0, 1, 44), tt): p, a, b, d, f = c.at(t); r = s * R(k) * (1 if int(k * 3 - 1e-6) % 2 == 0 else -1); P.append((.006 * s * math.cos(k * math.pi * 3), m * (p.y + f.y * r), p.z + f.z * r))
            o.append(tube(P, [.0105 - .0040 * k for k in np.linspace(0, 1, 44)], 7, mm))
        for k, r in ((1 / 6, .0155), (.5, .0135), (5 / 6, .010)): p, a, b, d, f = c.at(.15 + .85 * k); o.append(gem((0, m * p.y, p.z), r, 'Glow@glow', 1.7, (d.x, m * d.y, d.z)))
        S = [(0, m * (.585 + (.058 - .0065 * u) * -math.cos(u)), .118 - (.058 - .0065 * u) * math.sin(u - .25)) for u in np.linspace(0, 1.45 * math.tau * .85, 30)]; o += [tube([(0, m * .515, .122)] + S[1:], [.0085 - .0045 * k for k in np.linspace(0, 1, 30)], 7, 'Gold')]
    return o
@arm
def BowOfFire():
    l = Limbs([(0, 0), (.065, 0), (.15, -.020), (.28, -.004), (.41, .056), (.50, .120), (.56, .150)], [.013, .013, .012, .011, .010, .008, .006], [.012, .012, .015, .013, .011, .008, .006]); o = [l.body('Iron', SLAB), grip(-.052, .052, .0162, 'Leather', 8, 1.), cord(.545, .150, 'Copper')]
    for m in (1, -1):
        g = lambda v: (v[0], m * v[1], v[2])
        for i, t in enumerate(np.linspace(.20, .92, 7)):
            p, a, b, d, f = l.at(t); k = .165 - .012 * i; q = p - f * b * .2 - d * .02; e = q + d * k + f * k * (.50 if i % 2 else .34); o.append(leaf(g(q), g(e), .050 - .003 * i, .014, 'Steel@crimson' if i % 2 else 'Gold', g(f * .014), FLAME, wave=.008 * m))
            if i % 2 == 0 and i < 6: e = q + d * k * .62 + f * k * .40; o.append(leaf(g(q + f * .012), g(e), .022, .017, 'Glow@fire', g(f * .010), FLAME, wave=.004 * m))
        p, a, b, d, f = l.at(1.); o += [leaf(g(p - d * .03), g(p + d * .105 - f * .015), .036, .015, 'Glow@fire', g(f * .012), FLAME, wave=.007 * m), leaf(g(p - d * .04 + f * .006), g(p + d * .07 + f * .045), .030, .012, 'Steel@crimson', g(f * .01), FLAME)]
        o += [tube([(s * (a + .0005), m * p.y, p.z) for t in np.linspace(.17, .95, 22) for p, a, b, d, f in [l.at(t)]], .0026, 5, 'Glow@fire') for s in (1, -1)] + [soft([(0, m * .05, 0), (0, m * .072, 0), (0, m * .10, -.007)], [.015, .020, .013], [.015, .020, .014], 'Gold', 3)]
    return o
@arm
def BowOfFrost():
    l = Limbs([(0, 0), (.07, 0), (.17, .006), (.30, .036), (.42, .092), (.51, .150)], [.013, .013, .012, .011, .009, .007], [.012, .012, .011, .010, .008, .007]); o = [l.body('Steel@silvery', SLAB), grip(-.052, .052, .0162, 'LeatherPale@blued', 8, 1.), cord(.492, .145, 'Silver')]
    for m in (1, -1):
        g = lambda v: (v[0], m * v[1], v[2])
        for i, t in enumerate((.17, .27, .37, .48, .59, .70, .81)):
            p, a, b, d, f = l.at(t); k = (.075, .125, .085, .115, .075, .09, .06)[i]; s = (0, 1, -1, 1, -1, 1, 0)[i]; e = p + d * k * .52 + f * k * .85 + Vector((s * .014, 0, 0)); o.append(crystal(g(p), g(e), .0175 - .0012 * i, 'CrystalClear@frost', 6, .004))
            e = p + d * k * .15 + f * k * .5 - Vector((s * .02 + .004, 0, 0)); o.append(crystal(g(p), g(e), .010, 'CrystalClear@silvery', 5, .003))
        p, a, b, d, f = l.at(1.); o += [crystal(g(p - d * .05), g(p + d * .16), .016, 'CrystalClear@frost'), crystal(g(p - d * .02), g(p + d * .055 + f * .06), .011, 'CrystalClear@silvery'), crystal(g(p - d * .02), g(p + d * .06 - f * .035), .009, 'CrystalClear@silvery')]
        o += [soft([(0, m * .05, 0), (0, m * .070, 0), (0, m * .095, .001)], [.015, .020, .013], [.015, .020, .013], 'Silver', 3), gem((0, m * .072, -.020), .009, 'Glow@frost', 1.3)]
        o += [tube([(s * (a + .0006), m * p.y, p.z) for t in np.linspace(.18, .93, 16) for p, a, b, d, f in [l.at(t)]], .0020, 5, 'Glow@frost') for s in (1, -1)]
    return o
def zigzag(pts, w):
    """The outline of a line with sharp corners: w is its half width at each point."""
    P = np.array(pts, float); n = len(P); D = np.diff(P, axis=0); D /= np.linalg.norm(D, axis=1)[:, None]; N = np.stack([-D[:, 1], D[:, 0]], 1); M = []
    for i in range(n): a, b = N[max(i - 1, 0)], N[min(i, n - 2)]; q = a + b; q /= max(np.linalg.norm(q), 1e-6); M.append(q / max(float(q @ a), .45))
    M = np.array(M); w = np.array(w)[:, None]; return [tuple(p) for p in P + M * w] + [tuple(p) for p in (P - M * w)[::-1]]
@arm
def BowOfLightning():
    z = [(.060, 0), (.200, -.062), (.190, .012), (.365, -.030), (.350, .052), (.505, .040), (.495, .118), (.650, .150)]; w = [.016, .021, .020, .018, .017, .015, .013, .006]; o = [grip(-.052, .052, .0162, 'LeatherDark', 8, 1.), rod([(.012, -.07), (.013, -.05), (.013, .05), (.012, .07)], 8, 'Steel@blued'), cord(.512, .131, 'Silver')]
    for m in (1, -1):
        f = lambda P: [(m * y, q) for y, q in P]; o += [sheet(f(zigzag(z, w)), .020, 'Steel@blued', .0055), sheet(f(zigzag(z, [q * .28 for q in w])), .0235, 'Glow@lightning'), leaf((0, m * .640, .148), (0, m * .705, .162), .020, .016, 'Steel@blued', prof=FANG)]
        o += [soft([(0, m * .045, 0), (0, m * .066, -.002), (0, m * .09, -.012)], [.015, .021, .013], [.016, .022, .014], 'Brass', 3, shape=SLAB, angle=25)]
        o += [leaf((0, m * .195, -.055), (0, m * .27, -.115), .022, .010, 'Steel@blued', prof=FANG), leaf((0, m * .355, -.025), (0, m * .425, -.080), .018, .009, 'Steel@blued', prof=FANG), leaf((0, m * .50, .045), (0, m * .565, .005), .015, .008, 'Steel@blued', prof=FANG)]
    return o
def skull(at, s=1., mat='Bone', eyes='Glow@arcane'):
    """A small one that looks to -z, its crown toward +y."""
    c = lambda x, y, z: (at[0] + x * s, at[1] + y * s, at[2] + z * s); o = [ball(c(0, .006, .010), .030 * s, mat, 14, 1.05, (0, 1, 0)), soft([c(0, -.012, .004), c(0, -.026, -.006), c(0, -.042, -.010)], [.020 * s, .017 * s, .012 * s], [.018 * s, .014 * s, .009 * s], mat, 2, shape=SLAB, angle=30)]
    for m in (1, -1): o += [ball(c(m * .0115, -.001, -.0170), .0078 * s, 'Horn@black', 8, .6), ball(c(m * .0115, -.001, -.0205), .0040 * s, eyes, 6, .8), ball(c(m * .021, -.012, -.006), .0085 * s, mat, 8)]
    return o + [leaf(c(0, -.008, -.018), c(0, -.021, -.021), .008 * s, .006 * s, 'Horn@black', side=(0, 0, 1), prof=KITE)] + [board((.0052 * s, .010 * s, .004 * s), c(x, -.040, -.0175), (0, 0, 0), mat, 'y', .001, 0, 0) for x in (-.009, -.003, .003, .009)]
@arm
def SoulstringBow():
    l = Limbs([(0, 0), (.06, 0), (.15, -.028), (.28, -.016), (.41, .040), (.50, .105), (.56, .148)], [.011, .012, .012, .011, .009, .008, .006], [.011, .012, .012, .011, .009, .008, .006]); o = [l.body('Bone'), grip(-.048, .048, .0162, 'LeatherDark', 8, 1.), cord(.548, .143, 'Glow@arcane'), *skull((0, 0, -.058), 1.25), tube([(0, .0, -.005), (0, 0, -.04)], .010, 8, 'Bone')]
    for m in (1, -1):
        g = lambda v: (v[0], m * v[1], v[2])
        for i, t in enumerate(np.linspace(.17, .92, 8)):
            p, a, b, d, f = l.at(t); k = 1.3 - .075 * i; r = .0165 * k; v = lathe([(r * .55, -.014 * k), (r, -.011 * k), (r * .68, 0), (r, .011 * k), (r * .55, .014 * k)], 7, mat='Bone', angle=30); o.append(aim(v, g(p), g(d))); o.append(leaf(g(p + f * r * .4 - d * .004), g(p + f * .054 * k + d * .030 * k), .017 * k, .008, 'Bone', g(d * -.004), FANG))
            for s in (1, -1) if i % 2 == 0 else (): o.append(leaf(g(p + Vector((s * r * .5, 0, 0))), g(p + Vector((s * .032 * k, 0, 0)) + d * .012 * k - f * .008), .010 * k, .006, 'Bone', prof=FANG, side=f))
        o += [soft([g((0, .535, .130)), g((0, .575, .160)), g((0, .615, .150)), g((0, .640, .105))], [.0095, .0115, .009, .001], [.0095, .0115, .008, .001], 'Horn@black', 4), band(m * .056 - .008, m * .056 + .008, .0155, 'Iron')]
    return o
def crescent(tip, back, outer, inner, t, mat, shape, n=33):
    """A moon whose points are at y = -tip and tip, z = back, its outer line at z = outer and its inner one at z = inner in the middle."""
    def arc(z, ys): s = back - z; R = (tip * tip + s * s) / (2 * s); return [(y, z + R - math.sqrt(R * R - y * y)) for y in ys]
    y = np.sin(np.linspace(-math.pi / 2, math.pi / 2, n)) * tip; A = np.array(arc(outer, y)); B = np.array(arc(inner, y)); w = np.linalg.norm(B - A, axis=1) / 2; return sweep([(0, *p) for p in (A + B) / 2], list(t * np.minimum(1, .15 + w / .012)), list(np.maximum(w, .0006)), mat, (1, 0, 0), shape, 20)
@arm
def Moonbow():
    o = [crescent(.64, .155, -.170, -.066, .0085, 'Silver', [(.12, 1), (1, .72), (1, -.72), (.12, -1), (-.12, -1), (-1, -.72), (-1, .72), (-.12, 1)]), crescent(.44, .020, -.142, -.096, .0100, 'Steel@blued', [(1, .9), (1, -.9), (-1, -.9), (-1, .9)]), cord(.612, .142, 'Silver'), grip(-.054, .054, .0162, 'LeatherPale@blued', 8, 1.)]
    o += [rope([(0, .150, -.066), (0, .112, -.030), (0, .075, -.002), (0, .035, 0), (0, -.035, 0), (0, -.075, -.002), (0, -.112, -.030), (0, -.150, -.066)], [.007, .010, .012, .011, .011, .012, .010, .007], 'Silver', 4, 8)]
    f = lambda y: -.119 + (y / .44) ** 2 * .135
    for y, r in ((0, .021), (.085, .016), (-.085, .016), (.160, .013), (-.160, .013), (.228, .0095), (-.228, .0095)): o.append(disc(r, .023 if y else .026, 'Glow@moon' if y == 0 or abs(y) > .2 else 'Silver', 16, (0, y, f(y)), .001))
    for m in (1, -1): o += [disc(.0115, .025, 'Glow@moon', 14, (0, m * .085, f(.085)), .001), disc(.0065, .025, 'Glow@moon', 10, (0, m * .160, f(.160)), .001)]
    return o
@arm
def Starbow():
    N = [(.075, 0), (.185, -.075), (.330, -.035), (.455, .045), (.600, .142)]; o = [grip(-.052, .052, .0162, 'LeatherPale@blued', 8, 1.), rod([(.011, -.08), (.012, 0), (.011, .08)], 8, 'Steel@blued'), cord(.598, .142, 'Silver')]
    o += [star(8, .092, .030, (0, -.088), .013, 'Gold', 0, .055), disc(.017, .030, 'Glow@star', 12, (0, 0, -.088), .001), tube([(0, -.075, 0), (0, -.040, -.075)], .0055, 6, 'Steel@blued'), tube([(0, .075, 0), (0, .040, -.075)], .0055, 6, 'Steel@blued')]
    for m in (1, -1):
        for i in range(4):
            a, b = N[i], N[i + 1]; r = .0085 - .001 * i
            for s in (1, -1): o.append(tube([(s * .0062, m * a[0], a[1]), (s * .0062, m * b[0], b[1])], r, 6, 'Steel@blued'))
        for i, (R, q) in enumerate(((0, 0), (.058, .3), (.046, .9), (.042, .1), (.056, .5))):
            if R: o += [star(5 if i < 4 else 4, R, R * (.42 if i < 4 else .26), (m * N[i][0], N[i][1]), .015, 'Gold', q * m + (0 if m > 0 else math.pi)), disc(R * .22, .027, 'Glow@star', 10, (0, m * N[i][0], N[i][1]), .001)]
        o += [band(m * .072 - .010, m * .072 + .010, .019, 'Gold'), tube([(0, m * .185, -.075), (0, m * .070, -.088)], .0035, 6, 'Steel@blued')]
    return o
@arm
def PhoenixFeatherBow():
    l = Limbs([(0, 0), (.065, 0), (.15, -.022), (.28, -.012), (.41, .040), (.50, .100), (.555, .148)], [.012, .012, .012, .011, .010, .008, .007], [.012, .012, .012, .011, .009, .008, .007]); o = [l.body('Gold'), grip(-.05, .05, .0162, 'LeatherPale@crimson', 8, 1.), cord(.543, .1445, 'Gold')]
    for m in (1, -1):
        g = lambda v: (v[0], m * v[1], v[2])
        for i, t in enumerate(np.linspace(.17, .90, 10)):
            p, a, b, d, f = l.at(t); k = .185 - .011 * i; e = p + d * k * (.62 + .035 * i) + f * k * (.74 - .05 * i); s = (.004 if i % 2 else -.004); q = p + Vector((s, 0, 0)); o.append(leaf(g(q), g(e + Vector((s, 0, 0))), .044 - .0018 * i, .0065, ('Feathers@crimson', 'Feathers@fire')[i % 2], g(f * .014)))
            o.append(leaf(g(p + Vector((-s, 0, 0))), g(p + (e - p) * .55), .024, .012, 'Feathers@holy', g(f * .008)))
            if i % 3 == 0: c = p + (e - p) * .82 + f * .008; o.append(gem(g(c), .0062, 'Glow@fire', 1.6, g(e - p)))
        o.append(soft([g((0, .045, 0)), g((0, .072, -.002)), g((0, .10, -.010))], [.015, .020, .013], [.015, .020, .014], 'Gold', 3))
    # The head at the upper end, the tail at the lower one
    o += [soft([(0, .530, .125), (0, .565, .150), (0, .600, .150), (0, .625, .132), (0, .640, .108)], [.008, .011, .017, .016, .007], [.008, .011, .018, .018, .009], 'Feathers@crimson', 3), soft([(0, .630, .120), (0, .642, .092), (0, .634, .066)], [.0085, .006, .001], [.010, .007, .001], 'Gold', 3)]
    o += [leaf((0, .612, .152), (0, .612 + y, .152 + z), .016, .006, c, (0, .01, .006), FLAME) for y, z, c in ((.095, .010, 'Feathers@fire'), (.078, .045, 'Glow@fire'), (.045, .062, 'Feathers@fire'))] + [ball((s * .0155, .622, .132), .0045, 'Glow@fire', 8) for s in (1, -1)]
    o += [leaf((x, -.535, .130), (x * 2, -.535 - y, .130 + z), .034, .006, c, (0, 0, .015)) for x, y, z, c in ((0, .180, .020, 'Feathers@crimson'), (.005, .160, -.040, 'Feathers@fire'), (-.005, .135, .065, 'Feathers@fire'))] + [gem((0, -.690, .150), .008, 'Glow@fire', 1.5)]
    return o

# ---- Crossbows: +y up, the butt toward +z, the bolt flies toward -z --------------------------------------------------------------
def stock(rows, mat='WoodDark', shape=((1, .55), (.7, 1), (-.7, 1), (-1, .55), (-1, -.5), (-.6, -1), (.6, -1), (1, -.5)), angle=28, bevel=0):
    """A body along z: rows have (z, bottom, top, half width)."""
    V = [(w * u, (a + b) / 2 + (b - a) / 2 * v, z) for z, a, b, w in rows for u, v in shape]; m = len(shape); n = len(rows); F = [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for i in range(n - 1) for j in range(m)] + [tuple(range(m))[::-1], tuple(range((n - 1) * m, n * m))]; return clean(new('stock', V, F, mat), 'z', angle)
def prod(pts, A, B, mat='WoodPale', steps=5, shape=SLAB, **k):
    """The bow that lies across: pts from the middle to the right end; A is how high, B how thick (half)."""
    P, a, b = fine(pts, steps, A, B); f = lambda p: Vector((-p[0], p[1], p[2])); return sweep([f(p) for p in P[:0:-1]] + P, list(a[:0:-1]) + list(a), list(b[:0:-1]) + list(b), mat, (0, 1, 0), shape, **k)
def drawn(tip, nut, mat='Linen'): x, y, z = tip; return tube([(-x, y, z), (-.012, nut[0], nut[1]), (.012, nut[0], nut[1]), (x, y, z)], .0022, 6, mat)
def bolt(z0, z1, y, r=.0045, head='Steel', fins='Feathers@crimson', wood='WoodPale', big=1.):
    o = [tube([(0, y, z0), (0, y, z1 + .03)], r, 8, wood), aim(lathe([(r * .9, -.012), (r * 1.35, -.010), (r * 1.35, 0), (r * 2.1 * big, .010 * big), (0, .052 * big)], 4, mat=head, angle=10), (0, y, z1 + .045 * big), (0, 0, -1))]; return o + [leaf((r * .5 * math.cos(a), y + r * .5 * math.sin(a), z0 - .085), (r * 3.6 * math.cos(a), y + r * 3.6 * math.sin(a), z0 - .004), .016, .002, fins, side=(-math.sin(a), math.cos(a), 0), prof=[(0, .1), (.4, .7), (.85, 1), (1, .5)]) for a in (math.radians(90), math.radians(205), math.radians(335))]
def nut(y, z, r=.014, w=.012, mat='Bone'): return [disc(r, w * 2, mat, 14, (0, y, z), .0005), disc(.004, w * 3.4, 'Iron', 8, (0, y, z))]
def plates(y, z, w, l=.05, h=.026, mat='Steel'): return [stock([(z - l, y - h * .15, y + h * .15, w), (z - l * .55, y - h * .5, y + h * .5, w), (z + l * .55, y - h * .5, y + h * .5, w), (z + l, y - h * .15, y + h * .15, w)], mat)]
def lace(y0, y1, w, z0, z1, mat='Rope', n=3, r=.0040):
    """Cord wound around the end of the stock, that holds the bow to it."""
    return [tube([(w * u, (y0 + y1) / 2 + (y1 - y0) / 2 * v, z) for u, v in ((1, 1), (-1, 1), (-1, -1), (1, -1))], r, 6, mat, closed=True) for z in np.linspace(z0, z1, n)]
@arm
def LightCrossbow():
    o = [stock([(-.335, .034, .056, .011), (-.30, .026, .060, .016), (-.16, .022, .061, .017), (-.05, .016, .062, .019), (.05, .014, .061, .019), (.12, .018, .058, .016), (.24, .008, .054, .015), (.34, -.014, .050, .015), (.365, -.016, .048, .013)], 'WoodOak'), prod([(0, .050, -.312), (.10, .050, -.308), (.20, .052, -.272), (.27, .054, -.215), (.305, .056, -.165)], [.015, .015, .012, .009, .006], [.009, .0085, .0075, .006, .005], 'WoodPale')]
    o += [drawn((.296, .0615, -.176), (.066, -.028)), *nut(.060, -.030), *bolt(-.045, -.395, .068), *lace(.020, .066, .021, -.292, -.268), tube([(-.022, .064, -.30), (.022, .032, -.33)], .0042, 6, 'Rope'), tube([(.022, .064, -.30), (-.022, .032, -.33)], .0042, 6, 'Rope')]
    o += [tube(curve([(0, .020, .060), (0, -.010, .075), (0, -.024, .13), (0, -.030, .215)], 4), .0052, 7, 'Iron'), *plates(.040, -.03, .0205, .045, .024, 'Iron'), stock([(.355, -.020, .053, .017), (.372, -.020, .053, .017)], 'Bone'), *two(lambda m: [soft([(m * .290, .054, -.190), (m * .305, .056, -.165), (m * .318, .058, -.150)], [.008, .008, .005], [.007, .007, .004], 'Bone', 2, side=(0, 1, 0))])]
    o += [tube([(.016, .018, .175), (.020, .001, .176), (0, -.008, .177), (-.020, .001, .176), (-.016, .018, .175)], .003, 6, 'Leather')]
    return o
@arm
def HeavyCrossbow():
    o = [stock([(-.345, .010, .066, .022), (-.30, .004, .072, .026), (-.14, .006, .072, .025), (-.03, .010, .073, .026), (.05, .012, .073, .026), (.13, .010, .070, .023), (.26, -.004, .066, .022), (.36, -.014, .064, .024), (.40, -.014, .064, .024)], 'WoodDark'), prod([(0, .052, -.322), (.11, .052, -.320), (.21, .054, -.292), (.285, .057, -.240), (.325, .060, -.190)], [.022, .022, .020, .016, .012], [.0105, .010, .009, .0075, .006], 'Steel', angle=25)]
    o += [drawn((.314, .075, -.206), (.079, -.028), 'Rope'), *nut(.070, -.030, .018, .015), *bolt(-.045, -.405, .083, .0058, 'Iron', 'LeatherPale@star', 'WoodOak', 1.35)]
    o += [tube(curve([(.020, .030, -.340), (.030, .030, -.365), (.052, .030, -.420), (.046, .030, -.452), (0, .030, -.458), (-.046, .030, -.452), (-.052, .030, -.420), (-.030, .030, -.365), (-.020, .030, -.340)], 3), .0062, 7, 'Iron'), stock([(-.349, .002, .076, .029), (-.300, -.002, .078, .031)], 'Iron'), *two(lambda m: [board((.012, .060, .030), (m * .030, .050, -.318), (0, 0, 0), 'Iron', 'y', .003, 0, 0)])]
    o += [*plates(.040, -.03, .0275, .070, .034, 'Brass'), *plates(.034, .20, .0245, .055, .018, 'Bone'), tube(curve([(0, .014, .060), (0, -.014, .078), (0, -.026, .13), (0, -.034, .235)], 4), .0062, 7, 'Iron')]
    # The windlass at the butt: a drum with two cranks, cords and the block that has the string
    o += [stock([(.325, .050, .100, .030), (.405, .050, .100, .030)], 'Iron'), tube([(-.070, .092, .372), (.070, .092, .372)], .0075, 8, 'Steel'), tube([(-.052, .092, .372), (-.034, .092, .372)], .016, 10, 'Rope'), tube([(.034, .092, .372), (.052, .092, .372)], .016, 10, 'Rope')]
    for m in (1, -1): o += [tube([(m * .070, .092, .372), (m * .076, .092 + m * .062, .372 + m * .022)], .0058, 7, 'Steel'), tube([(m * .070, .092 + m * .060, .372 + m * .021), (m * .125, .092 + m * .060, .372 + m * .021)], .0060, 7, 'Steel'), rod([(.009, -.024), (.0125, -.012), (.0125, .012), (.009, .024)], 8, 'WoodRed'), tube([(m * .043, .106, .366), (m * .020, .092, .075)], .0032, 6, 'Rope')]; q = o[-2]; q.data.transform(Matrix.Rotation(math.pi / 2, 4, 'Z')); place(q, (m * .108, .092 + m * .060, .372 + m * .021))
    o += [disc(.017, .044, 'Brass', 14, (0, .092, .070), .001), tube([(0, .090, .062), (0, .092, .010), (0, .084, -.010)], .0055, 7, 'Iron')]
    return o
@arm
def HandCrossbow():
    o = [stock([(-.185, .044, .064, .010), (-.165, .036, .070, .014), (-.06, .034, .071, .015), (.02, .030, .071, .016), (.055, .036, .070, .014), (.080, .046, .064, .008)], 'WoodRed'), prod([(0, .058, -.172), (.05, .058, -.172), (.105, .059, -.146), (.140, .060, -.108), (.152, .061, -.085)], [.011, .011, .009, .007, .005], [.0055, .0055, .005, .004, .0035], 'Steel', 4)]
    g = rod([(.009, -.075), (.0155, -.068), (.0165, -.050), (.0145, -.02), (.0150, .02), (.016, .044)], 10, 'WoodRed', .9); c = co(g); c[:, 2] += (c[:, 1] - .04) * -.16; put(g, c)
    o += [g, grip(-.045, .020, .0162, 'LeatherDark', 6, twist=False), rod([(0, -.090), (.011, -.086), (.0175, -.076), (.017, -.066), (.010, -.060)], 12, 'Brass', 1, 40, (0, 0, .016)), drawn((.147, .0725, -.093), (.0755, -.006)), *nut(.070, -.007, .010, .009), *bolt(-.018, -.225, .0785, .0036, 'Steel', 'Feathers@crimson', 'WoodDark', .8)]
    o += [tube(curve([(0, .036, -.045), (0, .012, -.052), (0, -.018, -.040), (0, -.030, -.016)], 4), .0032, 6, 'Brass'), tube([(0, .036, -.026), (0, .018, -.031), (0, .008, -.025)], .003, 6, 'Steel'), *plates(.052, -.015, .0168, .032, .022, 'Brass'), stock([(-.188, .032, .074, .017), (-.158, .030, .075, .018)], 'Brass')]
    o += [tube([(.003 * math.cos(a), .058 + .016 * math.sin(a), .092 + .016 * math.cos(a)) for a in np.linspace(0, math.tau, 12, False)], .0032, 6, 'Brass', closed=True)] + two(lambda m: [ball((m * .153, .061, -.082), .0062, 'Brass', 8)])
    return o
@arm
def RepeatingCrossbow():
    o = [stock([(-.335, .020, .050, .012), (-.31, .016, .054, .016), (-.02, .012, .054, .018), (.10, .014, .054, .017), (.28, .010, .052, .015), (.33, .008, .052, .016)], 'WoodRed'), prod([(0, .036, -.300), (.10, .036, -.300), (.20, .038, -.276), (.275, .040, -.232), (.310, .041, -.200)], [.015, .015, .013, .010, .007], [.0065, .0065, .0055, .0045, .004], 'WoodPale'), prod([(0, .036, -.288), (.08, .036, -.288), (.17, .038, -.270)], [.012, .012, .008], [.0065, .006, .004], 'WoodOak', 4)]
    o += [tube([(-.302, .0595, -.210), (0, .0620, -.150), (.302, .0595, -.210)], .0022, 6, 'Linen'), *lace(.012, .058, .020, -.316, -.296, 'Rope', 2)]
    # The box of bolts above, that the lever pushes to and fro
    o += [stock([(-.225, .066, .080, .021), (.030, .066, .080, .021)], 'WoodDark')]
    for m in (1, -1): o += [board((.0055, .030, .255), (m * .0190, .094, -.0975), (0, 0, 0), 'WoodPale', 'z', .0015, 0, 0), board((.0055, .040, .255), (m * .0190, .172, -.0975), (0, 0, 0), 'WoodPale', 'z', .0015, 0, 0)]
    o += [board((.042, .118, .010), (0, .134, z), (0, 0, 0), 'WoodDark', 'y', .002, 0, 0) for z in (-.224, .029)] + [board((.050, .012, .275), (0, .198, -.0975), (0, 0, 0), 'WoodRed', 'z', .003, 0, 0), board((.014, .012, .10), (0, .208, -.0975), (0, 0, 0), 'Brass', 'z', .003, 0, 0)]
    for k, y in enumerate((.088, .104, .120, .136, .152)): o += [tube([(x, y, .020), (x, y, -.190)], .0056, 6, 'WoodOak') for x in (-.0085, .0085)] + [aim(lathe([(.0055, 0), (.006, .004), (0, .026)], 5, mat='Iron', angle=10), (x, y, -.192), (0, 0, -1)) for x in (-.0085, .0085)]
    for m in (1, -1): o += [sweep([(m * .0275, .024, -.055), (m * .0275, .060, -.025), (m * .0275, .125, .040), (m * .0275, .185, .125), (m * .0275, .205, .175)], [.0045] * 5, [.013, .012, .011, .010, .010], 'WoodOak', (1, 0, 0), SLAB), disc(.0085, .010, 'Iron', 10, (m * .031, .030, -.050), .002), disc(.0075, .010, 'Iron', 10, (m * .031, .116, .030), .002)]
    o += [tube([(-.040, .203, .172), (.040, .203, .172)], .0105, 10, 'WoodRed'), tube([(-.026, .030, -.050), (.026, .030, -.050)], .005, 7, 'Iron'), tube(curve([(-.068, .038, .372), (-.045, .034, .350), (0, .030, .338), (.045, .034, .350), (.068, .038, .372)], 3), .0135, 8, 'WoodRed')]
    return o
@arm
def DragonboneCrossbow():
    o = [stock([(-.30, .022, .052, .014), (-.24, .016, .058, .018), (-.12, .020, .058, .014), (-.03, .012, .062, .020), (.05, .012, .062, .019), (.13, .020, .056, .013), (.24, .012, .056, .014), (.33, -.006, .058, .020), (.37, -.004, .050, .016)], 'Bone', angle=35), *nut(.060, -.030, .015, .014, 'Horn@black'), *bolt(-.045, -.46, .0705, .005, 'Bone', 'Scales@crimson', 'Horn@black', 1.3)]
    o += [prod([(0, .040, -.255), (.06, .042, -.262), (.14, .050, -.262), (.22, .056, -.222), (.285, .060, -.155), (.318, .062, -.090)], [.020, .021, .018, .014, .009, .002], [.017, .018, .015, .011, .007, .002], 'Horn@star', 4, OVAL), drawn((.297, .0665, -.150), (.068, -.030), 'Leather')]
    for m in (1, -1):
        for x, z, k in ((.075, -.278, .050), (.135, -.276, .046), (.190, -.252, .038), (.238, -.218, .028)): o.append(leaf((m * x, .049, z + .006), (m * (x + k * .55), .055, z - k), .020, .012, 'Bone', (0, 0, -.003), FANG, (0, 1, 0), OVAL, 40))
        o += [soft([(m * .024, .050, -.315), (m * .042, .072, -.275), (m * .058, .094, -.215), (m * .056, .112, -.150)], [.010, .010, .007, .001], [.010, .010, .007, .001], 'Horn@black', 3), soft([(m * .026, .034, -.312), (m * .046, .034, -.275), (m * .058, .036, -.230)], [.007, .006, .001], [.007, .006, .001], 'Horn@black', 3), ball((m * .0215, .052, -.350), .0062, 'Glow@fire', 8, 1), leaf((m * .012, .060, -.375), (m * .032, .066, -.325), .014, .010, 'Bone', prof=FANG, side=(0, 1, 0)), leaf((m * .010, .026, -.335), (m * .010, .010, -.445), .014, .014, 'Bone', prof=FANG, shape=OVAL, angle=40)]
        o += [spike((m * x, .036, z), (m * x * 1.05, .018, z - .004), .0040, 'Bone', 5) for x, z in ((.013, -.450), (.017, -.425), (.020, -.400), (.022, -.375))] + [spike((m * .009, .018, z), (m * .009, .034, z), .003, 'Bone', 5) for z in (-.425, -.405, -.385)]
    # The skull: a snout over the lower jaw; the bolt goes over it
    o += [stock([(-.478, .036, .050, .008), (-.465, .034, .055, .014), (-.42, .034, .056, .018), (-.38, .032, .058, .022), (-.345, .026, .064, .028), (-.31, .020, .062, .026), (-.27, .022, .056, .016)], 'Bone', angle=30), stock([(-.455, .008, .016, .008), (-.43, .006, .018, .013), (-.36, .008, .024, .018), (-.31, .012, .032, .020), (-.29, .020, .040, .014)], 'Bone', angle=30)]
    o += [leaf((0, .055, z), (0, .055 + h, z + .030), .024, .011, 'Bone', prof=FANG, side=(1, 0, 0)) for z, h in ((.065, .034), (.110, .032), (.155, .030), (.200, .028), (.245, .026), (.290, .024))] + [tube(curve([(0, .018, .060), (0, -.010, .078), (0, -.020, .13), (0, -.014, .200)], 4), [.0065] * 9 + [.005, .004, .003, .001], 7, 'Horn@black')]
    o += [tube([(1.12 * w * u, .037 + .0265 * v, z) for u, v in OVAL], .0032, 5, 'LeatherDark', closed=True) for z, w in ((-.115, .0145), (-.105, .0145), (-.095, .0150), (.135, .0135), (.145, .0135), (.155, .0135))]
    return o
@arm
def RuneFiredCrossbow():
    o = [stock([(-.32, .030, .052, .012), (-.28, .014, .062, .020), (-.10, .018, .062, .017), (-.04, .010, .064, .022), (.05, .010, .064, .022), (.10, .022, .060, .014), (.22, .018, .060, .014), (.27, -.010, .062, .018), (.37, -.024, .056, .018), (.385, -.012, .046, .010)], 'Steel@blued', shape=((1, 0), (.72, 1), (-.72, 1), (-1, 0), (-.72, -1), (.72, -1)), angle=10)]
    R, y0, z0 = .062, .072, -.345; ring = lambda r, n=28: [(r * math.sin(a), y0 + r * math.cos(a), z0) for a in np.linspace(0, math.tau, n, False)]
    o += [sweep(ring(R), .010, .0055, 'Steel@black', (0, 0, 1), SLAB, 30, True), sweep(ring(R), .0055, .0066, 'Glow@glow', (0, 0, 1), SLAB, 30, True), stock([(-.362, -.004, .030, .012), (-.30, .010, .046, .016)], 'Steel@black')]
    for a in np.linspace(0, math.tau, 8, False): c, s = math.cos(a), math.sin(a); o.append(gem(((R + .010) * s, y0 + (R + .010) * c, z0), .0075, 'Gold', 1.9, (s, c, 0), 4))
    for m in (1, -1):
        o += [sweep([(m * x, y, z) for x, y, z in ((.012, .044, -.290), (.085, .050, -.330), (.165, .054, -.285), (.225, .057, -.215), (.255, .058, -.150))], [.017, .016, .013, .011, .008], [.013, .012, .010, .008, .006], 'Steel@black', (0, 1, 0), DIAMOND, 10), sweep([(m * x, y + .0165 - .0085 * k, z) for k, (x, y, z) in zip((0, .1, .4, .65), ((.040, .046, -.305), (.085, .050, -.330), (.165, .054, -.285), (.225, .057, -.215)))], .0030, .0030, 'Glow@glow', (0, 1, 0), DIAMOND)]
        o += [crystal((m * .252, .058, -.165), (m * .285, .062, -.075), .0125, 'CrystalClear@arcane'), sweep([(m * .250, .058, -.170), (m * .262, .059, -.135)], [.012, .013], [.012, .013], 'Gold', (0, 1, 0)), leaf((m * .150, .054, -.290), (m * .205, .056, -.345), .024, .010, 'Steel@black', prof=FANG, side=(0, 1, 0))]
        for z, k in ((.255, 0), (.300, 1), (.345, 0)): o += [sweep([(m * .0168, .020 + dy, z + dz) for dy, dz in P], .0028, .0022, 'Glow@glow', (1, 0, 0), DIAMOND) for P in ((((.018, 0), (-.022, 0)), ((.018, 0), (.004, .016), (-.004, 0))) if k == 0 else (((.018, -.010), (-.022, .010)), ((.018, .010), (-.022, -.010))))]
        o += [sweep([(m * w, y, z) for w, y, z in ((.0190, .040, -.265), (.0172, .040, -.19), (.0170, .042, -.10))], .0026, .0030, 'Glow@glow', (1, 0, 0), DIAMOND)]
    o += [drawn((.249, .072, -.170), (.0725, -.026), 'Glow@glow'), *nut(.064, -.028, .013, .012, 'Gold'), tube([(0, .078, -.040), (0, .078, -.330)], .0050, 6, 'Steel@silvery'), crystal((0, .078, -.325), (0, .078, -.420), .0125, 'Glow@glow', 4), *plates(.036, .005, .0235, .042, .022, 'Gold')]
    o += [tube(curve([(0, .016, .058), (0, -.012, .072), (0, -.026, .115), (0, -.024, .170)], 4), .0052, 6, 'Gold')]
    return o

# ---- Whips and chains: +y is away from the hand, -z is down ---------------------------------------------------------------------------
def haft(y0, y1, r=.0145, wrap='LeatherDark', knobs='Brass', turns=None): return [grip(y0 + .012, y1 - .012, r, wrap, turns), rod([(0, y0 - .014), (r * .8, y0 - .012), (r * 1.4, y0 - .002), (r * 1.3, y0 + .008), (r * .8, y0 + .016)], 12, knobs), rod([(r * .9, y1 - .016), (r * 1.22, y1 - .010), (r * 1.15, y1), (r * .6, y1 + .010)], 12, knobs)]
@arm
def LeatherWhip():
    # Forward out of the handle, then three rounds of a coil that hangs, and the rest of the lash away from it
    c = (.330, -.235); C = [(.030 * math.cos(u * .5) + .010 * (u / math.tau - 1.5), c[0] + (.140 - .010 * u / math.tau) * math.sin(u), c[1] + (.140 - .010 * u / math.tau) * math.cos(u)) for u in np.linspace(-.6, 3.12 * math.tau + .5, 72)]
    P = curve([(0, .125, 0), (0, .165, .004), (0, .215, -.020)], 4) + [Vector(p) for p in C] + curve([C[-1], (.045, c[0] + .175, c[1] - .020), (.050, .615, -.330), (.030, .680, -.440), (.0, .760, -.480), (-.02, .850, -.455)], 5)[1:]; n = len(P)
    return [*haft(-.115, .120, .0148, 'LeatherDark', 'Leather', 15), tube(P, [.0105 - .0075 * i / n for i in range(n)], 7, 'Leather'), rope([(0, -.128, 0), (0, -.142, -.012), (0, -.145, -.040), (0, -.128, -.058), (0, -.115, -.045), (0, -.120, -.012)], .0032, 'LeatherDark', 4),
            rod([(.012, .125), (.0155, .130), (.0155, .142), (.011, .148)], 12, 'Leather'), *[leaf((-.02, .847, -.456), (-.02 + x, .885 + y, -.44 + z), .006, .003, 'Rope', prof=FEATHER) for x, y, z in ((0, .015, .012), (.010, .005, -.004), (-.012, .008, -.018))]]
@arm
def CatONineTails():
    o = [*haft(-.12, .125, .0165, 'LeatherPale@crimson', 'LeatherDark', 14), rod([(.012, .125), (.021, .132), (.022, .150), (.016, .160), (.010, .166)], 12, 'LeatherDark'), rope([(0, -.13, .0), (0, -.15, -.02), (0, -.145, -.05), (0, -.125, -.03), (0, -.128, 0)], .0035, 'Leather', 4)]
    for i in range(9):
        k = (i - 4) / 4; s = (i % 3 - 1); a = .30 + .062 * s; P = [(.009 * k, .150, .002 * s), (.030 * k, .215, -.004 + .010 * s), (.085 * k, .300 + .03 * s, -.060 + .012 * s), (.120 * k + rnd(-.01, .01), .390 + .07 * s, -.180 + .03 * s), (.125 * k + rnd(-.02, .02), .430 + .10 * s, -.330 + .02 * s), (.135 * k, .455 + .125 * s + rnd(-.02, .02), -.460 + .035 * s)]
        o.append(rope(P, [.0062, .0055, .005, .0045, .0042, .0040], 'Leather', 4, 5)); Q = curve(P, 6)
        for j in (17, 23, len(Q) - 1): o.append(ball(Q[j], .0098 if j < 28 else .0110, 'LeatherDark', 7, 1.25, Q[j] - Q[j - 1]))
    return o
@arm
def ChainWhip():
    P = even([(0, .125, 0), (0, .235, .012), (0, .340, -.050), (.01, .415, -.170), (.01, .490, -.300), (0, .600, -.370), (0, .730, -.335), (0, .800, -.260)], .098); o = [*haft(-.095, .105, .0145, 'LeatherPale@crimson', 'Steel', 12)]; n = len(P) - 1
    for i in range(n):
        a, b = P[i], P[i + 1]; d = (b - a).normalized(); L = (b - a).length; r = .0066
        if i == n - 1: o += [aim(lathe([(.003, 0), (.008, .004), (.0095, .014), (.007, .020), (.016, .032), (.0125, .060), (0, .112)], 4, mat='Steel', angle=12), a + d * .010, d)]
        else: o += [aim(lathe([(.0035, 0), (r * 1.35, .003), (r * 1.35, .009), (r, .012), (r, L - .032), (r * 1.35, L - .029), (r * 1.35, L - .023), (.0035, L - .020)], 8, mat='Steel'), a + d * .010, d)]
        o += [link(a, d, i * 1.3, .030, .016, .0026, 'Iron')]
    for i in (3, n - 1): # flags of cloth, as the real ones have
        a = P[i] + (P[i + 1] - P[i]) * .22; o += [leaf(a, a + Vector((x, y, z)), .038, .003, 'Cloth@crimson', (0, .012, 0), [(0, .3), (.3, .75), (.7, 1), (1, .85)], wave=.006) for x, y, z in ((.016, .030, -.100), (-.016, -.022, -.088))]
    return o
@arm
def FlamingWhip():
    pts = [(0, .115, 0), (0, .20, .030), (0, .33, .025), (.01, .445, -.075), (.015, .47, -.215), (.0, .535, -.335), (-.01, .67, -.345), (0, .765, -.250), (.0, .860, -.215)]; Q, r = fine(pts, 7, [.0125, .0125, .0115, .0105, .0095, .0085, .0070, .0055, .002]); n = len(Q); o = [tube(Q, list(r), 7, 'LeatherDark'), *[tube([Q[j] + (lambda d, u: (u * math.cos(j * .75 + s) + d.cross(u) * math.sin(j * .75 + s)) * (r[j] * .92))((Q[min(j + 1, n - 1)] - Q[max(j - 1, 0)]).normalized(), (Q[min(j + 1, n - 1)] - Q[max(j - 1, 0)]).normalized().cross(Vector((1, 0, 0)))) for j in range(1, n - 1)], [max(r[j] * .38, .0012) for j in range(1, n - 1)], 5, 'Glow@fire') for s in (0, math.pi)], *haft(-.105, .100, .0150, 'LeatherDark', 'Iron', 12), rod([(.012, .098), (.024, .104), (.027, .114), (.014, .128)], 8, 'Iron@black'), *[leaf((0, .112, 0), (.045 * math.cos(a), .150, .045 * math.sin(a)), .016, .010, 'Iron@black', prof=FANG, side=(-math.sin(a), 0, math.cos(a))) for a in np.radians((0, 90, 180, 270))]]
    for i in range(3, n - 1, 2):
        d = (Q[i + 1] - Q[i - 1]).normalized(); k = 1 - .55 * i / n; s = .5 if i % 4 == 1 else -.5; up = Vector((s * .5, 0, 1)); up = (up - d * up.dot(d) * .6).normalized(); L = (.105 if i % 4 == 1 else .078) * k; o.append(leaf(Q[i] - up * .003, Q[i] + up * L + d * L * .55, .036 * k, .016 * k, 'Glow@fire' if i % 4 == 1 else 'Ember', d * -.010, FLAME, side=up.cross(d), wave=.005))
    for i in range(6, n - 2, 6): d = (Q[i + 1] - Q[i]).normalized(); o.append(aim(lathe([(r[i] * .8, -.006), (r[i] * 1.35, -.003), (r[i] * 1.35, .003), (r[i] * .8, .006)], 8, mat='Iron@black'), Q[i], d))
    return o + [leaf(Q[-3], Q[-1] + Vector((0, .045, .030)), .034, .014, 'Glow@fire', (0, 0, -.01), FLAME)]
def thorns(at, r, long, mat='Steel', to=(0, 0, 1), n=8):
    """An iron ball with spikes all around."""
    o = [ball(at, r, 'Iron', 12)]; q = Vector((0, 0, 1)).rotation_difference(Vector(to))
    for i in range(n): z = 1 - (i + .5) * 2 / n; a = i * 2.4; d = q @ Vector((math.sqrt(1 - z * z) * math.cos(a), math.sqrt(1 - z * z) * math.sin(a), z)); o.append(spike(Vector(at) + d * r * .8, Vector(at) + d * (r + long), r * .36, mat, 5))
    return o
@arm
def SpikedChain():
    pts = [(0, .070, -.004), (0, .160, -.010), (0, .285, -.085), (.01, .370, -.235), (.01, .470, -.360), (0, .600, -.385), (0, .720, -.320)]; o = chain(pts, .043, .027, .0044, 'Iron@black'); P = even(pts, .043 - 2.1 * .0044)
    # Each second link has thorns; at its end a blade, at the hand a ring that is wound with leather
    for i in range(3, len(P) - 2, 3):
        d = (P[i + 1] - P[i]).normalized(); c = (P[i] + P[i + 1]) / 2; o.append(aim(lathe([(.007, -.012), (.0135, -.008), (.0135, .008), (.007, .012)], 8, mat='Iron'), c, d)); u = d.orthogonal().normalized(); w = d.cross(u)
        for a in np.radians((20, 110, 200, 290)): v = u * math.cos(a) + w * math.sin(a); o.append(spike(c + v * .009, c + v * .050, .0068, 'Steel', 5))
    e = P[-1]; d = (P[-1] - P[-2]).normalized(); o += [leaf(e - d * .008, e + d * .155, .052, .015, 'Steel', prof=[(0, .28), (.12, .30), (.20, 1), (.45, .72), (.8, .32), (1, .01)]), *two(lambda m: [leaf(e + d * .022, e + d * .002 + Vector((0, -d.z, d.y)) * .048 * m, .018, .010, 'Steel', prof=FANG)]), *haft(-.075, .062, .0145, 'LeatherDark', 'Iron', 9)]
    S = [(0, -.085, 0), (0, -.115, -.02), (0, -.135, -.085), (.0, -.120, -.165)]; o += chain(S, .043, .027, .0044, 'Iron@black') + thorns((0, -.116, -.190), .021, .024, 'Steel', (0, .1, -1), 9)
    return o
@arm
def WeightedChain():
    big = lambda at, d, k=1.: [aim(lathe([(0, -.004), (.014 * k, 0), (.027 * k, .010), (.030 * k, .024), (.030 * k, .082 * k), (.024 * k, .098 * k), (0, .102 * k)], 6, mat='Iron', angle=15), at, d), aim(lathe([(.031 * k, .036), (.0335 * k, .040), (.0335 * k, .050), (.031 * k, .054)], 6, mat='Brass', angle=15), at, d)]
    a = [(0, .055, 0), (0, .170, .014), (0, .310, -.030), (0, .400, -.170), (0, .425, -.340), (0, .430, -.420)]; b = [(0, -.055, 0), (0, -.105, -.030), (0, -.125, -.110), (0, -.125, -.190)]; o = chain(a, .032, .020, .0032, 'Steel') + chain(b, .032, .020, .0032, 'Steel')
    o += [link((0, .430, -.430), (0, 0, -1), 0, .042, .030, .0040, 'Iron'), link((0, -.125, -.200), (0, 0, -1), 0, .042, .030, .0040, 'Iron'), *big((0, .430, -.445), (0, .0, -1), 1.15), *big((0, -.125, -.215), (0, 0, -1), 1.15), *haft(-.050, .050, .0140, 'Rope', 'Steel', 7)]
    return o
@arm
def Bolas():
    o = [grip(-.045, .045, .0145, 'Leather', 7), rod([(.010, .040), (.018, .046), (.018, .058), (.009, .064)], 10, 'LeatherDark'), rope([(0, -.045, 0), (0, -.075, -.010), (0, -.090, -.035), (0, -.072, -.050), (0, -.055, -.030), (0, -.050, -.004)], .0042, 'Rope', 4)]
    for (x, y, z), r in (((-.115, .285, -.390), .046), ((.110, .420, -.310), .043), ((.0, .185, -.520), .050)):
        e = Vector((x, y, z)); a = Vector((x * .06, .055, 0)); P = [a, a + Vector((x * .3, y * .22, .004)), Vector((x * .8, .055 + (y - .055) * .72, z * .38)), e + Vector((-x * .05, -.004, r * 1.05))]; o += [rope(P, [.0055, .005, .0045, .0045], 'Rope', 6, 6), ball(e, r, 'StoneRough', 16)]
        o += [tube([e + Vector((r * 1.03 * math.sin(u) * math.cos(b), r * 1.03 * math.sin(u) * math.sin(b), r * 1.03 * math.cos(u))) for u in np.linspace(0, math.tau, 18, False)], .0052, 5, 'LeatherDark', closed=True) for b in (.4, .4 + math.pi / 2)] + [tube([e + Vector((r * 1.03 * math.cos(u), r * 1.03 * math.sin(u), 0)) for u in np.linspace(0, math.tau, 18, False)], .0046, 5, 'LeatherDark', closed=True), ball(e + Vector((0, 0, r * 1.08)), .012, 'LeatherDark', 8)]
    return o
@arm
def Net():
    # A cloth of cords, gathered in the fist, that falls and opens; stones or leads at its rim
    n, rows = 12, 8; o = [grip(-.040, .040, .0150, 'Rope', 6), rod([(.012, .030), (.021, .040), (.024, .058), (.014, .070)], 10, 'Rope')]
    def at(i, j):
        k = j / rows; a = math.tau * (i + .5 * (j % 2)) / n; f = 1 + .20 * math.sin(3 * a + 2.5 * k); c = Vector((0, .055 + .215 * math.sin(k * 1.75) + .06 * k, .004 - .47 * k ** 1.7)); w = .014 + .150 * k ** .9; return c + Vector((w * f * math.cos(a) * 1.05, w * f * math.sin(a) * (.95 - .15 * k), w * f * math.sin(a) * .42 * (1 - .5 * k)))
    G = [[at(i, j) for i in range(n)] for j in range(rows + 1)]
    for j in range(rows):
        for i in range(n):
            for q in ((i, (i + 1) % n) if j % 2 else ((i - 1) % n, i)): o.append(tube([G[j][i], G[j + 1][q]], .0030, 4, 'Rope', caps=False))
            if j: o.append(ball(G[j][i], .0062, 'Rope', 4))
    o.append(tube(G[rows], .0045, 5, 'Rope', closed=True))
    for i in range(n): p = G[rows][i]; o.append(aim(lathe([(.004, -.004), (.0125, .002), (.0145, .020), (.010, .032), (0, .034)], 7, mat='Iron'), p, (0, 0, -1)))
    return o
@arm
def Sling():
    c = Vector((0, .215, -.420)); o = [grip(-.040, .040, .0138, 'Leather', 6), rope([(0, -.040, 0), (0, -.065, -.006), (0, -.078, -.030), (0, -.060, -.045), (0, -.046, -.020), (0, -.042, 0)], .0036, 'Rope', 4)]
    for m in (1, -1): # both cords, from the fist to the ends of the cradle
        P = [(m * .006, .040, 0), (m * .012, .085, -.004), (m * .018, .150 + m * .010, -.080), (m * .016, .195 + m * .050, -.230), (m * .004, c.y + m * .102, c.z + .066), (0, c.y + m * .092, c.z + .048)]; o += [rope(P, .0040, 'Rope', 6, 6), ball(P[-1], .0105, 'Rope', 8)]
    # The cradle: a wide leaf of leather, bent around the stone
    rows = []; T = np.linspace(-1, 1, 15)
    for t in T: a = t * 1.25; q = Vector((0, c.y + .098 * math.sin(a), c.z + .050 - .098 * math.cos(a) + .030)); rows.append((q, .046 * (1 - t * t) ** .6 + .005))
    V = []; m = 6
    for q, w in rows:
        for s, e in ((0, 1), (1, 0)):
            for u in (np.linspace(-1, 1, m) if e else np.linspace(1, -1, m)): d = Vector((0, c.y - q.y, c.z + .075 - q.z)).normalized(); V.append(q + Vector((w * u, 0, 0)) + d * (.016 * abs(u) ** 2 * (w / .05) + (.0022 if e else -.0022)))
    k = 2 * m; F = [(i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k, (i + 1) * k + j) for i in range(len(rows) - 1) for j in range(k)] + [tuple(range(k))[::-1], tuple(range((len(rows) - 1) * k, len(rows) * k))]; o.append(clean(new('cradle', V, F, 'Leather'), 'y', 45))
    s = rock((.075, .080, .066), 5, 260, 'StoneRough'); o.append(place(s, (0, c.y, c.z - .006))); return o
@arm
def SlingPouchForStones():
    c = (0, .070, -.205); o = [grip(-.045, .045, .0140, 'Rope', 7)]; b = lathe([(0, -.110), (.050, -.106), (.082, -.080), (.092, -.040), (.082, .005), (.056, .045), (.036, .064), (.030, .074), (.040, .088), (.058, .104), (.056, .106), (.034, .092), (0, .080)], 20, mat='Leather', angle=60); q = co(b); a = np.arctan2(q[:, 1], q[:, 0]); r = 1 + .06 * np.cos(9 * a) * np.clip((q[:, 2] - .0) / .06, 0, 1) + .05 * np.sin(2 * a + 1) + .03 * np.sin(5 * a) * (q[:, 2] < 0); q[:, 0] *= r * .82; q[:, 1] *= r; o.append(place(put(b, q), c))
    o += [tube([(.0315 * math.cos(u), c[1] + .035 * math.sin(u), c[2] + .074 + .002 * math.sin(3 * u)) for u in np.linspace(0, math.tau, 16, False)], .0052, 6, 'Rope', closed=True), rope([(.010, .035, 0), (.012, .070, -.030), (.024, .078, -.090), (.026, .080, -.128)], .0042), rope([(-.010, .035, 0), (-.012, .062, -.030), (-.024, .062, -.090), (-.026, .062, -.128)], .0042)]
    # Stones that look out of its mouth, a flap, and a sling around it all that hangs down
    for i, (x, y, z, r) in enumerate(((.0, .030, .100, .046), (.022, -.018, .104, .040), (-.024, -.004, .108, .038))): o.append(place(rock((r, r * 1.1, r * .85), 11 + i, 90, ('StoneRough', 'StoneDark', 'StoneRough')[i]), (x * .8, c[1] + y * .7, c[2] + z - .004)))
    o += [sweep([(.0792 * math.cos(u) * 1.0, c[1] + .0960 * math.sin(u), c[2] - .030) for u in np.linspace(0, math.tau, 28, False)], .008, .0035, 'LeatherDark', (0, 0, 1), SLAB, 40, True), place(board((.034, .008, .040), (0, 0, 0), (0, 0, 0), 'Brass', 'x', .003, 0, 0), (0, c[1] + .098, c[2] - .030))]
    o += [rope([(.030, c[1] + .080, c[2] - .030), (.040, c[1] + .098, c[2] - .100), (.034, c[1] + .070, c[2] - .185)], .0035), rope([(-.030, c[1] + .080, c[2] - .030), (-.022, c[1] + .102, c[2] - .100), (.006, c[1] + .076, c[2] - .180)], .0035), leaf((.036, c[1] + .070, c[2] - .160), (.000, c[1] + .078, c[2] - .235), .050, .006, 'LeatherDark', (.02, 0, -.03), [(0, .2), (.25, .9), (.5, 1), (.75, .9), (1, .2)], (0, 1, 0))]
    return o

# ---- On the hand ---------------------------------------------------------------------------------------------------------------------
def around(rx, ry, z, n=20, power=2.6, at=(0, .006)):
    """An oval that is a little square, around the hand."""
    f = lambda v: math.copysign(abs(v) ** (2 / power), v); return [(at[0] + rx * f(math.cos(a)), at[1] + ry * f(math.sin(a)), z) for a in np.linspace(0, math.tau, n, False)]
def cuff(rows, mat, n=20, thick=.004, angle=35):
    """A shell around z, open at both ends: rows have (z, rx, ry)."""
    R = [around(rx, ry, z, n) for z, rx, ry in rows] + [around(rx - thick, ry - thick, z, n) for z, rx, ry in rows[::-1]]; V = [p for r in R for p in r]; m = len(R); F = [(i * n + j, i * n + (j + 1) % n, (i + 1) % m * n + (j + 1) % n, (i + 1) % m * n + j) for i in range(m) for j in range(n)]; return clean(new('cuff', V, F, mat), 'z', angle)
def mitten(mat, k=1., low=-.043):
    """What covers the closed fist, below (toward -z) round and shut, open to the wrist."""
    rows = [(low + .000, .030, .036), (low + .006, .048, .050), (low + .020, .058, .058), (.005, .063, .062), (.030, .058, .061), (.052, .047, .054)]; R = [around(rx * k, ry * k, z) for z, rx, ry in rows] + [around(rx * k - .004, ry * k - .004, z) for z, rx, ry in rows[:0:-1]]; n = 20; V = [p for r in R for p in r]; m = len(R); F = [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(m - 1) for j in range(n)] + [tuple(range(n))[::-1], tuple(range((m - 1) * n, m * n))]; return clean(new('mitten', V, F, mat), 'y', 35)
@arm
def BrassKnuckles():
    # A plate with four holes for the fingers, bumps before them, and the bar that lies in the palm; the foremost bump looks to +y
    Y = [-.036, -.0125, .0110, .0345]; o = []
    for i, y in enumerate(Y): o.append(tube([(0, y + .0150 * math.cos(a), -.004 + .0165 * math.sin(a)) for a in np.linspace(0, math.tau, 14, False)], .0062, 8, 'Brass', closed=True)); o.append(aim(lathe([(.0105, -.004), (.0125, .004), (.0110, .012), (.0060, .019), (0, .021)], 10, mat='Brass'), (0, y, -.0215), (0, .12 * (y / .03), -1)))
    o += [aim(lathe([(.0110, -.004), (.0130, .004), (.0115, .014), (.0065, .022), (0, .025)], 10, mat='Brass'), (0, .0530, -.008), (0, 1, -.35)), rope([(0, -.056, .000), (0, -.050, .022), (0, -.030, .034), (0, 0, .037), (0, .030, .034), (0, .050, .022), (0, .056, -.002)], [.0060, .0080, .0095, .010, .0095, .0080, .0060], 'Brass', 4, 8)]
    o += [tube([(0, y, .010), (0, y, .034)], .0062, 8, 'Brass') for y in (-.0245, -.0008, .0228)]
    for q in o: c = co(q); c[:, 0] *= 1.25; put(q, c)
    return o
def tine(x, z, long, r, bend, mat, base=(.050, .030), side=(1, 0, 0), shape=DIAMOND, w=1.0, back=.02):
    """A claw from the front of the hand: it goes out toward +y, a little up, and hooks down."""
    y, zb = base; return soft([(x, y - back, zb), (x * 1.06, y + long * .28, zb + z + long * .06), (x * 1.12, y + long * .62, zb + z + long * .02), (x * 1.16, y + long * .88, zb + z - bend * .45), (x * 1.18, y + long, zb + z - bend)], [r, r, r * .8, r * .5, .0006], [r * 1.5 * w, r * 1.6 * w, r * 1.35 * w, r * .8 * w, .0006], mat, 4, side=side, shape=shape, angle=20)
@arm
def IronClaws():
    o = [sweep(around(.034, .048, .036), .013, .0030, 'Iron', (0, 0, 1), SLAB, 30, True), sweep(around(.033, .046, .070), .010, .0028, 'LeatherDark', (0, 0, 1), SLAB, 30, True), board((.104, .012, .030), (0, .056, .036), (0, 0, 0), 'Iron', 'x', .003, .0005, 1)]
    for i, x in enumerate((-.041, -.0137, .0137, .041)): o += [tine(x, .0, .235 - .016 * abs(x) / .041, .0052, .075, 'Iron', (.060, .036), shape=OVAL, w=.72), rivet((x, .0625, .046), (0, 1, 0), .0052, 'Steel'), rivet((x, .0625, .026), (0, 1, 0), .0052, 'Steel')]
    o += [tube([(0, -.044, .030), (0, -.046, .004), (0, -.030, .000), (0, .030, .000), (0, .052, .004), (0, .056, .028)], .0075, 8, 'WoodDark')]
    o += [sweep([(s * .034, .040, z) for z in (.036, .053, .070)], .009, .0028, 'LeatherDark', (0, 1, 0), SLAB) for s in (1, -1)]
    return o
@arm
def HiddenClaws():
    # The tiger's claws of India: a bar with a ring at each end, short hooks that fold into the palm
    o = [soft([(0, .060, -.046), (0, .064, -.020), (0, .065, .010), (0, .062, .044)], [.0080, .0095, .0095, .0080], [.0045, .0050, .0050, .0045], 'Steel@black', 3, shape=SLAB, angle=25)]
    for z in (-.058, .056): o.append(tube([(0, .056 + .0145 * math.cos(a), z + .0145 * math.sin(a)) for a in np.linspace(0, math.tau, 16, False)], .0040, 7, 'Steel@black', closed=True))
    for i, z in enumerate((-.036, -.012, .012, .036)):
        L = .088 + (.012 if i in (1, 2) else 0); o += [soft([(0, .058, z), (0, .058 + L * .45, z + .012), (0, .058 + L * .85, z + .001), (0, .058 + L, z - .026)], [.0042, .0044, .0032, .0005], [.0085, .0080, .0055, .0005], 'Steel', 4, shape=DIAMOND, angle=20), rivet((.0095, .064, z), (1, 0, 0), .0045, 'Brass'), rivet((-.0095, .064, z), (-1, 0, 0), .0045, 'Brass')]
    o += [sweep(around(.036, .050, z), .0065, .0024, 'LeatherDark', (0, 0, 1), SLAB, 30, True) for z in (.034, .050)] + [sweep([(0, .056, .030), (0, .058, .044), (0, .056, .056)], .0075, .0035, 'LeatherDark', (1, 0, 0), SLAB), rope([(0, .058, -.044), (0, .020, -.046), (0, -.030, -.040), (0, -.048, -.010), (0, -.047, .034)], .0040, 'LeatherDark', 4, 6)]
    return o
@arm
def SpikedGauntlets():
    o = [mitten('Steel'), cuff([(.038, .043, .053), (.056, .041, .050), (.085, .045, .051), (.125, .056, .060), (.150, .062, .066)], 'Steel'), sweep(around(.0635, .0675, .149), .0045, .0035, 'Brass', (0, 0, 1), SLAB, 30, True), sweep(around(.0435, .0530, .050), .0050, .0045, 'Brass', (0, 0, 1), SLAB, 30, True)]
    for z, k in ((-.024, 1.), (-.003, 1.), (.018, .965)): o.append(sweep(around((.0605 if z < -.01 else .0650) * k, .0630 * k, z), .0048, .0030, 'Steel@black', (0, 0, 1), SLAB, 30, True)) # the edges of its plates
    for x in (-.030, 0, .030):
        for z, l in ((-.014, .062), (.012, .070)): o += [spike((x, .058, z), (x * 1.25, .064 + l, z * 1.1), .0095, 'Steel@silvery', 6, .010)]
    o += [spike((x, y, -.040), (x * 1.3, y * 1.15, -.082), .0085, 'Steel@silvery', 6, .006) for x in (-.018, .018) for y in (-.026, .004, .034)]
    for s in (1, -1): o += [spike((s * .060, y, .004), (s * .094, y * 1.1, .004), .0080, 'Steel@silvery', 6, .008) for y in (-.018, .024)] + [spike((s * .054, y, .120), (s * .080, y * 1.2, .132), .0065, 'Steel@silvery', 6, .006) for y in (-.012, .026)]
    return o
@arm
def RazorClaws():
    o = [mitten('LeatherDark', .985), sweep(around(.041, .053, .054), .011, .0032, 'Leather', (0, 0, 1), SLAB, 30, True), sweep(around(.0425, .0545, .054), .0040, .0036, 'Silver', (0, 0, 1), SLAB, 30, True), board((.092, .010, .052), (0, .066, .000), (0, 0, 0), 'Steel@black', 'x', .003, .0, 1)]
    for x in (-.034, 0, .034): # thin and broad as razors: a straight edge below, a back that falls to the point
        L = .285 if x == 0 else .255; b = sheet([(.060, .013), (.095, .018), (L * .62, .020), (L * .86, .010), (L + .030, -.017), (L * .8, -.015), (.110, -.012), (.085, -.004), (.060, -.010)], .0042, 'Steel@silvery', .0055); c = co(b); c[:, 0] += x + (c[:, 1] - .06) * x * .55; o.append(put(b, c)); o += [board((.014, .034, .034), (x * 1.02, .076, .002), (0, 0, 0), 'Steel', 'y', .003, 0, 0), rivet((x, .0725, .021), (0, .3, 1), .0045, 'Silver')]
    return o
@arm
def DragonClaws():
    o = [mitten('Scales@crimson', 1.03), cuff([(.036, .046, .056), (.058, .043, .052), (.090, .048, .054), (.120, .056, .061)], 'Scales@crimson'), sweep(around(.0585, .0640, .121), .0060, .0045, 'Gold', (0, 0, 1), SLAB, 30, True), sweep(around(.0455, .0555, .050), .0055, .0045, 'Gold', (0, 0, 1), SLAB, 30, True)]
    for i, x in enumerate((-.040, -.0135, .0135, .040)): # toes of its paw with talons as thick as fingers
        L = .185 if i in (1, 2) else .160; o += [ball((x, .060, .004), .0190, 'Scales@crimson', 10, 1.25, (0, 1, 0)), aim(lathe([(.0165, -.006), (.0200, -.002), (.0200, .005), (.0165, .009)], 10, mat='Gold'), (x * 1.03, .080, .006), (0, 1, .05)), tine(x * 1.03, .0, L, .0158, .078, 'Horn@black', (.082, .006), shape=OVAL, w=.80, back=.006)]
    for s in (1, -1): o += [soft([(s * .050, .020, .010), (s * .078, .040, .008), (s * .090, .080, -.004), (s * .080, .115, -.030)], [.0110, .0110, .0075, .0006], [.0110, .0110, .0075, .0006], 'Horn@black', 4)]
    o += [leaf((0, y, -.040), (0, y - .022, -.074), .026, .012, 'Horn@black', prof=FANG) for y in (.036, .010, -.016)] + [leaf((s * .053, -.010, z), (s * .078, -.024, z + .022), .020, .010, 'Horn@black', prof=FANG, side=(0, 1, 0)) for s in (1, -1) for z in (.070, .098)]
    return o

# ---- Thrown and carried ------------------------------------------------------------------------------------------------------------------
@arm
def Boomerang():
    mid = curve([(-.070, 0, 0), (.05, .004, 0), (.18, .014, 0), (.270, .002, 0), (.318, -.055, 0), (.325, -.140, 0), (.318, -.260, 0), (.300, -.345, 0)], 5); n = len(mid); w = np.interp(np.linspace(0, 7, n), range(8), [.017, .0165, .024, .031, .034, .031, .027, .019]); P = [(0, p.x, p.y) for p in mid]
    o = [sweep(P, [.0085] * n, list(w), 'WoodOak', (1, 0, 0), [(.15, 1), (.8, .55), (1, .1), (.55, -.6), (.1, -1), (-.55, -.6), (-1, .1), (-.8, .55)], 25)]
    for a, b, m, e in ((9, 11, 'WoodPainted@crimson', .0012), (12, 13, 'WoodPale', .0014), (23, 25, 'WoodPainted@crimson', .0012), (26, 27, 'WoodPale', .0014), (30, 33, 'WoodPainted@black', .0012)): o.append(sweep(P[a:b + 1], [.0085 + e] * (b - a + 1), [q + e for q in w[a:b + 1]], m, (1, 0, 0), [(.15, 1), (.8, .55), (1, .1), (.55, -.6), (.1, -1), (-.55, -.6), (-1, .1), (-.8, .55)], 25))
    return o + [star(4, .017, .006, (.300, -.018), .0115, 'WoodPale', .8), grip(-.052, .045, .0150, 'Rope', 9, .80)]
@arm
def Blowgun():
    o = [rod([(.007, -.262), (.0195, -.264), (.0205, -.256), (.0135, -.236), (.012, -.225)], 12, 'WoodDark')]; r = lambda y: .0142 - .0018 * (y + .24) / 1.2; K = [-.235, -.085, .085, .270, .455, .635, .805, .935]
    q = [(.007, -.236)]
    for a, b in zip(K[:-1], K[1:]): q += [(r(a), a + .003), (r(a) * .97, a + .012), (r(b) * .97, b - .010), (r(b) * 1.0, b - .004), (r(b) * 1.17, b - .001), (r(b) * 1.17, b + .001)]
    o += [rod(q + [(r(.935), .938), (r(.94), .955), (.0075, .955), (.0065, .940), (0, .930)], 10, 'WoodPale'), grip(-.060, .060, .0152, 'Rope', 11, 1.), *[band(y - .005, y + .005, r(y) * 1.22, 'WoodPainted@crimson', 10) for y in (.30, .315 + .02)], band(.915, .930, r(.92) * 1.25, 'Rope', 10)]
    # Darts in a small quiver under it, and feathers that hang
    o += [aim(lathe([(0, 0), (.0135, .002), (.0150, .09), (.0165, .115), (.0135, .116), (.012, .100), (0, .098)], 10, mat='LeatherDark'), (0, .115, -.030), (0, 1, .02)), *[tube([(0, y, .012), (.017, y, -.004), (.014, y, -.036), (0, y, -.046), (-.014, y, -.036), (-.017, y, -.004)], .0028, 5, 'Leather', closed=True) for y in (.135, .205)]]
    for x, z in ((.005, -.024), (-.006, -.027), (.001, -.036)): o += [tube([(x, .20, z), (x, .245, z)], .0016, 5, 'WoodPale'), aim(lathe([(.0015, 0), (.0072, .018), (.0055, .026), (0, .028)], 7, mat='Feathers@crimson'), (x, .243, z), (0, 1, 0))]
    o += [leaf((s * .010, .925, -.008), (s * .024, .925 + d, -.120 - abs(d)), .028, .003, m, (0, .012, 0)) for s, d, m in ((1, .025, 'Feathers@silvery'), (-1, -.020, 'Feathers@greenish'), (.2, .002, 'Feathers@crimson'))]
    return o
@arm
def ExplodingPotion():
    c = .128; b = [(.0155, -.052), (.0175, -.049), (.0175, -.042), (.0135, -.036), (.0135, .040), (.017, .054), (.036, .070), (.054, .092), (.061, .118), (.058, .146), (.045, .172), (.026, .186), (0, .188)]; o = [rod(b[:8] + [(.050, .0865), (.0, .0865)], 18, 'Glass@silvery'), rod([(0, .084), (.0490, .0855), (.0540, .092), (.061, .118), (.058, .146), (.0530, .157), (0, .158)], 18, 'Glow@fire'), rod([(0, .155), (.0545, .1555), (.045, .172), (.026, .186), (0, .188)], 18, 'Glass@silvery')]
    o += [rod([(0, -.076), (.0125, -.075), (.0135, -.060), (.0125, -.044), (0, -.043)], 10, 'WoodOld'), rope([(0, -.072, 0), (0, -.092, -.004), (0, -.106, -.020), (.004, -.110, -.044)], [.0035, .0032, .003, .0026], 'Rope'), leaf((.004, -.108, -.040), (.004, -.124, -.012 - .075), .020, .014, 'Glow@fire', prof=FLAME, wave=.003), star(4, .018, .006, (-.111, -.046), .006, 'Glow@fire', .4)]
    # An iron cage around it, that flies apart with it
    P = [(.0200, .052), (.0385, .069), (.0565, .091), (.0638, .118), (.0608, .147), (.0475, .174), (.026, .1895), (0, .191)]
    for a in np.radians((0, 60, 120, 180, 240, 300)): o.append(sweep([(r * math.cos(a), y, r * math.sin(a)) for r, y in P], [.0042] * 8, [.0020] * 8, 'Iron', (-math.sin(a), 0, math.cos(a)), SLAB, 30))
    o += [rod([(.0605, .108), (.0660, .110), (.0660, .126), (.0610, .128)], 18, 'Iron'), rod([(.0150, .046), (.0225, .050), (.0215, .060), (.0150, .062)], 12, 'Iron'), rod([(0, .196), (.012, .194), (.0135, .188)], 8, 'Iron'), *[rivet((.066 * math.cos(a), .118, .066 * math.sin(a)), (math.cos(a), 0, math.sin(a)), .0055, 'Brass') for a in np.radians((30, 90, 150, 210, 270, 330))]]
    return o
@arm
def GreekFire():
    prof = [(0, .048), (.030, .049), (.036, .054), (.062, .080), (.0790, .118), (.0790, .148), (.062, .184), (.036, .206), (.029, .218), (.030, .232), (.042, .242), (.042, .248), (.030, .250), (.024, .240), (0, .236)]; o = [rod(prof, 20, 'Clay'), rod([(.0785, .126), (.0815, .129), (.0815, .137), (.0785, .140)], 20, 'WoodPainted@black')]
    R = lambda y: float(np.interp(y, [q[1] for q in prof[:9]], [q[0] for q in prof[:9]]))
    for i in range(6): # the rope around it, from the fist to its neck
        a = i * math.pi / 3; o.append(rope([(.011 * math.cos(a), .030, .011 * math.sin(a))] + [((R(y) + .0035) * math.cos(a + (.30 if (j + i) % 2 else -.30) * (1 if 0 < j < 5 else 0)), y, (R(y) + .0035) * math.sin(a + (.30 if (j + i) % 2 else -.30) * (1 if 0 < j < 5 else 0))) for j, y in enumerate((.053, .085, .118, .150, .184, .212))], .0040, 'Rope', 3, 5))
    o += [tube([(.0350 * math.cos(a), .213, .0350 * math.sin(a)) for a in np.linspace(0, math.tau, 16, False)], .0050, 6, 'Rope', closed=True), grip(-.060, .040, .0150, 'Rope', 8), rod([(.008, -.078), (.018, -.070), (.019, -.060), (.010, -.052)], 10, 'Rope')]
    for s in (1, -1): o.append(tube(curve([(0, .222, s * .030), (0, .226, s * .054), (0, .200, s * .070), (0, .180, s * .062)], 4), .0068, 7, 'Clay'))
    o += [leaf((.012 * math.cos(a), .236, .012 * math.sin(a)), (.040 * math.cos(a), .262 + .018 * (i % 2), .040 * math.sin(a)), .034, .006, 'LinenDirty', prof=[(0, .8), (.4, 1), (.8, .8), (1, .3)], side=(math.cos(a), .4, math.sin(a))) for i, a in enumerate(np.radians((20, 95, 165, 240, 310)))] + [ball((0, .252, 0), .022, 'Ember', 10)]
    return o + [leaf((.010 * math.cos(a), .250, .010 * math.sin(a)), (.022 * math.cos(a + .6), .250 + l, .022 * math.sin(a + .6) + l * .25), w, w * .55, 'Glow@fire', prof=FLAME, side=(math.cos(a), 0, math.sin(a)), wave=.006) for a, l, w in ((.3, .135, .036), (2.4, .100, .030), (4.4, .085, .030))]
@arm
def BallistaBolt():
    o = [tube([(0, y, 0) for y in (-.800, -.60, -.46, -.36, -.08, .08, .20, .60, .90)], [.0190, .0190, .0150, .0150, .0150, .0150, .0215, .0225, .0215], 10, 'WoodOak'), grip(-.060, .060, .0168, 'LeatherDark', 9, 1.), grip(-.47, -.37, .0168, 'LeatherDark', 8, 1.)]
    o += [rod([(.022, .855), (.0290, .860), (.0290, .885), (.0240, .892), (.0190, .930), (.0260, .945)], 10, 'Iron'), aim(lathe([(.0230, -.012), (.0600, .020), (.0540, .040), (0, .165)], 4, mat='Iron', angle=12), (0, .935, 0), (0, 1, 0)), *[band(y - .012, y + .012, .0255, 'Iron', 10) for y in (.24, .55)], band(-.805, -.770, .0225, 'Iron', 10), band(-.585, -.565, .0220, 'Iron', 10)]
    for a in np.radians((90, 210, 330)): c, s = math.cos(a), math.sin(a); o.append(sweep([(c * r, y, s * r) for y, r in ((-.795, .052), (-.745, .053), (-.670, .043), (-.590, .018))], [.0035] * 4, [.048, .049, .036, .004], 'WoodPainted@crimson', (-s, 0, c), SLAB, 20))
    return o
@arm
def CatapultStone():
    c = .158; s = rock((.196, .196, .190), 3, 620, 'StoneRough'); q = co(s); q -= (q.max(0) + q.min(0)) / 2; put(s, q + [0, c, 0]); n = q / np.linalg.norm(q, axis=1)[:, None]; L = np.linalg.norm(q, axis=1); far = lambda d: float(np.max(L[(n @ d) > .97])); o = [s, grip(-.050, .045, .0155, 'Rope', 7), rod([(.012, .034), (.023, .042), (.024, .056), (.016, .066)], 10, 'Rope')]
    def on(d, e=.0045): d = Vector(d).normalized(); return Vector((0, c, 0)) + d * (far(np.array(d)) + e)
    for a in np.radians((15, 75, 135)): o.append(tube([on((math.sin(u) * math.cos(a), -math.cos(u), math.sin(u) * math.sin(a))) for u in np.linspace(0, math.tau, 26, False)], .0066, 6, 'Rope', closed=True))
    for v in (-.42, .42): r = math.sqrt(1 - v * v); o.append(tube([on((r * math.cos(u), v, r * math.sin(u))) for u in np.linspace(0, math.tau, 24, False)], .0062, 6, 'Rope', closed=True))
    o += [ball(on((0, 1, 0), .004), .015, 'Rope', 8)] + [ball(on((r * math.cos(a + t), v, r * math.sin(a + t)), .005), .0098, 'Rope', 7) for a in np.radians((15, 75, 135)) for t in (0, math.pi) for v, r in ((-.42, .907), (.42, .907))]
    return o + [tube(curve([(0, -.048, 0), (0, -.078, -.006), (0, -.098, -.032), (0, -.080, -.054), (0, -.055, -.036), (0, -.050, -.006)], 3), .0055, 6, 'Rope')]
@arm
def ArcaneOrb():
    c = Vector((0, .105, .028)); o = [ball(c, .036, 'Glow@glow', 14), grip(-.050, .036, .0140, 'LeatherPale@violet', 7), rod([(0, -.070), (.010, -.066), (.016, -.056), (.010, -.046)], 10, 'Gold')]; u = Vector((0, .105, .028)).normalized()
    for i, (n, r) in enumerate((((1, 0, 0), .066), ((.2, .9, .35), .061), ((.3, -.35, .9), .061))): # an armillary sphere: rings that cross each other
        n = Vector(n).normalized(); a = n.orthogonal().normalized(); b = n.cross(a); o.append(sweep([c + a * r * math.cos(t) + b * r * math.sin(t) for t in np.linspace(0, math.tau, 28, False)], .0050, .0028, ('Gold', 'Silver', 'Gold')[i], n, SLAB, 30, True))
    o += [soft([(0, .028, 0), (0, .040, .004), c - u * .070, c - u * .058], [.0125, .019, .014, .009], [.0125, .019, .014, .009], 'Gold', 3), gem(c + Vector((0, .5, .87)) * .068, .0085, 'CrystalClear@arcane', 1.9, (0, .5, .87)), gem(c + Vector((0, .87, -.5)) * .068, .0085, 'CrystalClear@arcane', 1.9, (0, .87, -.5))]
    for a in np.linspace(0, math.tau, 4, False) + .785: # four claws that hold the core
        v = Vector((1, 0, 0)) * math.cos(a) + u.cross(Vector((1, 0, 0))) * math.sin(a); o.append(soft([c - u * .064, c - u * .048 + v * .030, c - u * .012 + v * .046, c + u * .022 + v * .034], [.0048, .0044, .0036, .0010], [.0048, .0044, .0036, .0010], 'Gold', 4))
    return o
@arm
def CrystalWand():
    o = [tube([(0, y, 0) for y in (-.085, -.05, .05, .13, .235)], [.0118, .0095, .0095, .0095, .0080], 8, 'WoodPale'), grip(-.052, .046, .0140, 'LeatherPale@blued', 8), rod([(0, -.112), (.009, -.106), (.0165, -.094), (.0155, -.082), (.009, -.074)], 8, 'Silver')]
    o += [tube([((.0128 - .012 * max(y - .05, 0) * 1.4 + .001) * math.cos(a), y, (.0128 - .012 * max(y - .05, 0) * 1.4 + .001) * math.sin(a)) for y, a in ((.055 + .175 * k, 4 * math.tau * k + s) for k in np.linspace(0, 1, 40))], .0026, 5, 'Silver') for s in (0, math.pi)] + [rod([(.009, .222), (.0175, .230), (.0190, .240), (.012, .250)], 10, 'Silver')]
    o += [crystal((0, .235, 0), (0, .405, 0), .0225, 'CrystalClear@arcane', 6), crystal((0, .240, 0), (0, .372, 0), .0100, 'Glow@glow', 6)]
    for i, a in enumerate(np.radians((10, 80, 150, 225, 300))): l = (.075, .055, .082, .060, .050)[i]; c, s = math.cos(a), math.sin(a); o.append(crystal((.010 * c, .236, .010 * s), ((.010 + l * .55) * c, .236 + l, (.010 + l * .55) * s), .0100, ('CrystalClear@silvery', 'CrystalClear@arcane')[i % 2], 6))
    return o + [soft([(.015 * math.cos(a), .232, .015 * math.sin(a)), (.029 * math.cos(a), .252, .029 * math.sin(a)), (.0275 * math.cos(a), .285, .0275 * math.sin(a)), (.0200 * math.cos(a), .305, .0200 * math.sin(a))], [.0035, .0035, .0028, .0008], [.0035, .0035, .0028, .0008], 'Silver', 3) for a in np.radians((45, 115, 188, 262, 335))]
@arm
def WitchFlame():
    c = Vector((0, .074, .020)); u = Vector((0, .62, .78)).normalized(); x = Vector((1, 0, 0)); w = u.cross(x); s = rock((.062, .062, .052), 8, 200, 'Coal'); q = co(s); q[:, 2] -= .026; put(s, q + np.array(c)); o = [s]; way = lambda a: x * math.cos(a) + w * math.sin(a); six = [(1, 0), (.45, .7), (0, 1), (-.45, .7), (-1, 0), (-.45, -.7), (0, -1), (.45, -.7)]
    # Embers in its cracks, one tall tongue with a pale heart, five lower ones around it that lean out, and sparks of flame at the foot
    o += [ball(c + (way(a) * .026 + u * h), r, 'Ember', 7) for a, h, r in ((.5, .004, .009), (1.9, -.010, .010), (3.0, .006, .009), (4.1, -.008, .010), (5.4, -.002, .010))]
    o += [leaf(c + u * .008, c + u * .175 + w * .012, .042, .030, 'Glow@fire', w * -.012, FLAME, wave=.010, shape=six, angle=30), leaf(c + u * .010 - w * .013, c + u * .085 - w * .020, .022, .020, 'Glow@holy', w * -.004, FLAME, shape=six, angle=30)]
    for i, (a, l, g, k) in enumerate(((.25, .105, .030, .052), (1.45, .085, .027, .058), (2.75, .120, .031, .050), (4.0, .078, .026, .060), (5.15, .098, .029, .054))): v = way(a); o.append(leaf(c + v * .022 - u * .004, c + v * k + u * l, g, g * .5, 'Glow@fire', v * .010, FLAME, side=v, wave=.007 * (1 if i % 2 else -1)))
    return o + [leaf(c + way(a) * .024 - u * .012, c + way(a) * .058 + u * .018, .017, .010, 'Glow@fire', u * -.006, FLAME, side=u.cross(way(a))) for a in (.9, 2.1, 3.4, 4.6, 5.7)]
@arm
def Lute():
    # Held at the neck, close to the body, which is before the hand; the head is behind it. The strings look to -x
    H = [(.058, .017), (.080, .026), (.115, .052), (.160, .088), (.210, .118), (.260, .136), (.305, .140), (.350, .129), (.390, .100), (.415, .062), (.425, .020)]; Y = np.linspace(0, len(H) - 1, 21); H = [(float(np.interp(t, range(len(H)), [h[0] for h in H])), float(np.interp(t, range(len(H)), [h[1] for h in H]))) for t in Y]; n = len(H); k = 10; V = []; F = []; M = []
    for y, w in H: V += [(w * .66 * math.sin(a), y, w * math.cos(a)) for a in np.linspace(0, math.pi, k)]
    for i in range(n - 1):
        for j in range(k - 1): F.append((i * k + j, (i + 1) * k + j, (i + 1) * k + j + 1, i * k + j + 1)); M.append(j % 2)
        F.append((i * k, i * k + k - 1, (i + 1) * k + k - 1, (i + 1) * k)); M.append(0)
    F += [tuple(range(k))[::-1], tuple(range((n - 1) * k, n * k))]; M += [0, 0]; b = new('bowl', V, F, 'WoodRed'); b.data.materials.append(mat('WoodDark'))
    for p, m in zip(b.data.polygons, M): p.material_index = m
    clean(b, 'y', 12); out = [(y, w + .003) for y, w in H] + [(y, -w - .003) for y, w in H[::-1]]; o = [b, place(plate(out, .0050, 'WoodPale'), (-.0015, 0, 0)), tube([(-.002, y, z) for y, z in out], .0038, 6, 'WoodDark', closed=True)]
    o += [disc(.036, .0085, 'WoodDark', 24, (-.0018, .205, 0)), tube([(-.0060, .205 + .038 * math.cos(a), .038 * math.sin(a)) for a in np.linspace(0, math.tau, 28, False)], .0024, 5, 'Bone', closed=True), star(6, .034, .015, (.205, 0), .0070, 'WoodPale', 0, x=-.0010), board((.010, .012, .100), (-.0075, .345, 0), (0, 0, 0), 'WoodDark', 'z', .002, 0, 0)]
    o += [sweep([(.004, y, 0) for y in (.075, .058, -.02, -.12, -.215)], [.0100, .0105, .0095, .0095, .0095], [.0190, .0175, .0165, .0165, .0170], 'WoodRed', (1, 0, 0), [(1, 0), (.75, .7), (0, 1), (-1, 1), (-1, -1), (0, -1), (.75, -.7)], 45), board((.0040, .300, .033), (-.0068, -.065, 0), (0, 0, 0), 'WoodDark', 'y', .001, 0, 0), board((.0085, .007, .036), (-.0075, -.216, 0), (0, 0, 0), 'Bone', 'z', .001, 0, 0)]
    o += [tube([(-.0095, y, .0175), (-.0095, y, -.0175), (.008, y, -.0165), (.0145, y, 0), (.008, y, .0165)], .0012, 4, 'Rope', closed=True) for y in (-.185, -.155, -.128, -.102, -.078)]
    o += [tube([(-.0115, .342, z), (-.0125, -.216, z * .36)], .0009, 4, 'Linen') for z in (-.036, -.0216, -.0072, .0072, .0216, .036)] + [sweep([(x, y, 0) for x, y in ((-.006, -.214), (.016, -.222), (.060, -.234), (.112, -.248), (.128, -.246))], [.0165, .0165, .0150, .0130, .010], [.010, .011, .010, .009, .006], 'WoodDark', (0, 0, 1), SLAB, 28)]
    for i, x in enumerate((.022, .042, .062, .082, .100)): y = -.224 - .26 * (x - .02); o += [tube([(x, y, -.030), (x, y, .030)], .0036, 6, 'Bone')] + [ball((x, y, s * .038), .0095, 'WoodRed', 8, .55, (1, 0, 0)) for s in (1, -1)]
    return o
@arm
def Spellbook():
    # Its back lies in the fist, along y; the leaves hang down before it
    H, W, T = .120, .168, .0235; o = [board((.0055, 2 * H, W), (s * T, 0, -W / 2 - .004), (0, 0, 0), 'LeatherPale@violet', 'y', .002, .0004, 1) for s in (1, -1)] + [board((2 * T - .005, 2 * H - .014, W - .012), (0, 0, -W / 2 - .003), (0, 0, 0), 'Parchment', 'y', .002, .0006, 2)]
    o.append(sweep([(0, y, -.006) for y in (-H, -.04, .04, H)], T + .0025, .0150, 'LeatherPale@violet', (1, 0, 0), [(1, .3), (.35, .3), (-.35, .3), (-1, .3), (-.9, -.45), (-.45, -.95), (.45, -.95), (.9, -.45)], 50)); o += [tube([(x, y, z) for x, z in ((T + .0035, -.010), (T + .001, .001), (.012, .0085), (-.012, .0085), (-T - .001, .001), (-T - .0035, -.010))], .0034, 6, 'Gold') for y in (-.100, -.066, .066, .100)]
    for s in (1, -1):
        x = s * (T + .0034)
        for a, b in ((-1, 0), (-1, 1), (1, 0), (1, 1)): z = -.010 if b == 0 else -W - .001; d = -1 if b == 0 else 1; P = [(a * (H + .002), z), (a * (H - .040), z), (a * (H - .030), z + d * .014), (a * (H - .014), z + d * .030), (a * (H + .002), z + d * .040)]; o += [sheet(P, .0040, 'Brass', 0., x), rivet((x + s * .002, a * (H - .010), z + d * .010), (s, 0, 0), .0052, 'Gold')]
        c = (0, -.088); o += [tube([(x, .046 * math.cos(a), c[1] + .046 * math.sin(a)) for a in np.linspace(0, math.tau, 28, False)], .0032, 6, 'Gold', closed=True), star(8, .043, .016, c, .0055, 'Gold', 0, .028, x), gem((x + s * .003, 0, c[1]), .012, 'Glow@glow', .75, (1, 0, 0), 8)]
    for y in (-.062, .062): o += [sweep([(T + .003, y, -W + .030), (T + .005, y, -W - .004), (T - .004, y, -W - .0095), (-T + .004, y, -W - .0095), (-T - .005, y, -W - .004), (-T - .003, y, -W + .030)], .0100, .0020, 'LeatherDark', (0, 1, 0), SLAB, 40), board((.018, .026, .008), (0, y, -W - .0115), (0, 0, 0), 'Brass', 'y', .002, 0, 0), *[rivet((s * (T + .0045), y, -W + .022), (s, 0, 0), .0060, 'Gold') for s in (1, -1)]]
    return o + [leaf((.004, -H + .008, -.050), (.006, -H - .062, -.062), .012, .002, 'Cloth@crimson', (0, 0, -.006), [(0, .9), (.5, 1), (.9, 1), (1, .3)])]
@arm
def Torch():
    o = [shaft(-.18, .30, .0155, 'WoodOld', .95), grip(-.050, .050, .0170, 'Leather', 8, 1.), rod([(0, -.186), (.014, -.184), (.018, -.176), (.0165, -.160)], 10, 'Iron')]; q = [(.016, .262)]
    for i in range(9): a = .268 + .0148 * i; r = .0285 + .0125 * math.sin(math.pi * (i + 1.2) / 10); q += [(r * .86, a), (r, a + .0074), (r * .86, a + .0146)]
    h = rod(q + [(.020, .404), (0, .404)], 14, 'Rope', 1, 50); c = co(h); c[:, 1] += np.arctan2(c[:, 0], c[:, 2]) / math.tau * .0074 * (c[:, 1] < .398) * (c[:, 1] > .270); o.append(put(h, c)); b = ball((0, .405, 0), .034, 'Ember', 12, .95, (0, 1, 0)); c = co(b); k = 1 + .12 * noise(c * 60 + 5, 3); o.append(put(b, (c - [0, .405, 0]) * k[:, None] + [0, .405, 0]))
    for a in np.radians((0, 90, 180, 270)): c, s = math.cos(a), math.sin(a); o.append(sweep([(r * c, y, r * s) for r, y in ((.0165, .235), (.0195, .258), (.0370, .290), (.0445, .335), (.0425, .390), (.0340, .425))], [.0048] * 5 + [.002], [.0022] * 6, 'Iron', (-s, 0, c), SLAB, 30))
    o += [rod([(.016, .232), (.0205, .236), (.0205, .250), (.016, .254)], 12, 'Iron'), tube([(.0455 * math.cos(a), .345, .0455 * math.sin(a)) for a in np.linspace(0, math.tau, 20, False)], .0032, 6, 'Iron', closed=True)]
    return o + [leaf((.012 * math.cos(a), .415, .012 * math.sin(a)), (.020 * math.cos(a + .5), y, .020 * math.sin(a + .5)), .022, .012, 'Glow@fire', prof=FLAME, side=(math.cos(a), 0, math.sin(a)), wave=.003) for a, y in ((.4, .462), (2.5, .456), (4.5, .450))]
run()
