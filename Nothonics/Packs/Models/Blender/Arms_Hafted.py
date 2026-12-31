"""Axes, maces, hammers, polearms and staves: what has a haft. ArmsKit.py says how they lie; the striking side is down (-z)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ArmsKit import *
from ArmsKit import grip as _grip

# ---- Tools of this set ------------------------------------------------------------------------------------------------
def solid(V, F, mat, angle=20, along='y', edge=None, sharp=()):
    """A closed shape from its corners. edge: the material of the faces whose numbers are in `sharp`."""
    o = new('solid', V, F, mat)
    if edge:
        o.data.materials.append(globals()['mat'](edge))
        for i in sharp: o.data.polygons[i].material_index = 1
    return clean(o, along, angle)
def plate(outline, thick, mat='Steel', edge=.0, along='y', bevel=.0012):
    """As that of ArmsKit, but it also fills shapes with deep notches (there some triangles go across the notch)."""
    from mathutils.geometry import tessellate_polygon
    P = np.array(outline, float); n = len(P); P = P if sum(P[i - 1, 0] * P[i, 1] - P[i, 0] * P[i - 1, 1] for i in range(n)) > 0 else P[::-1]; A = P - np.roll(P, 1, 0); B = np.roll(P, -1, 0) - P; A /= np.linalg.norm(A, axis=1)[:, None]; B /= np.linalg.norm(B, axis=1)[:, None]
    N = np.stack([-A[:, 1] - B[:, 1], A[:, 0] + B[:, 0]], 1); N /= np.maximum(np.linalg.norm(N, axis=1), 1e-6)[:, None]; h = thick / 2; e = edge or bevel or .0002; t = .0003 if edge else h - min(e, h * .6); Q = P + N * e; V = [(x, *p) for x, S in ((h, Q), (t, P), (-t, P), (-h, Q)) for p in S]; T = tessellate_polygon([[(p[0], p[1], 0) for p in Q]])
    return solid(V, [tuple(q) for q in T] + [tuple(3 * n + i for i in q[::-1]) for q in T] + [(k * n + i, k * n + (i + 1) % n, k * n + n + (i + 1) % n, k * n + n + i) for k in range(3) for i in range(n)], mat, 20, along)
def gear(y, z, out, hole, teeth, deep, thick, mat='Brass'):
    """A cogwheel that looks to x, with a round hole."""
    n = teeth * 4; a = [(i // 4 + (-.27, -.16, .16, .27)[i % 4]) * math.tau / teeth for i in range(n)]; h = thick / 2; V = [(x, y + r * math.cos(q), z + r * math.sin(q)) for x, inner in ((h, 0), (-h, 0), (-h, 1), (h, 1)) for i, q in enumerate(a) for r in [hole if inner else out - deep * (i % 4 in (0, 3))]]
    return solid(V, [(k * n + i, k * n + (i + 1) % n, (k + 1) % 4 * n + (i + 1) % n, (k + 1) % 4 * n + i) for k in range(4) for i in range(n)], mat, 25)
def spread(points, n):
    """n places on a soft line through these, evenly by the numbers of the points."""
    P = np.array([(*p, 0)[:3] for p in points], float); C = np.array([tuple(q) for q in curve([Vector(p) for p in P], 8)]); k = np.linspace(0, len(C) - 1, n); return np.stack([np.interp(k, range(len(C)), C[:, i]) for i in range(3)], 1)[:, :2]
def wedge(top, low, bulge=.02, thick=(.010, .0035), bevel=.10, mat='Iron', edge='Steel', n=6, m=10):
    """The head of an axe: top and low are its two outlines (y, z) from the haft to the horns of its edge, which stands out by `bulge`.
    thick: half of it at the haft and before the edge; the last part (bevel) is ground bright."""
    k = np.append(np.linspace(0, 1 - bevel, n), 1.); A, B = [np.stack([np.interp(k, np.linspace(0, 1, 40), S[:, i]) for i in (0, 1)], 1) for S in (spread(top, 40), spread(low, 40))]; u = np.linspace(0, 1, m); V = []; r = len(k)
    for i in range(r):
        d = A[i] - B[i]; p = np.array((d[1], -d[0])) / np.linalg.norm(d); t = .0006 if i == r - 1 else thick[0] + (thick[1] - thick[0]) * (k[i] / (1 - bevel)) ** .7; q = B[i] + d * u[:, None] + p * (bulge * k[i] ** 1.5 * 4 * u * (1 - u))[:, None]; V += [(t, *a) for a in q] + [(-t, *a) for a in q]
    F = []; S = []
    for i in range(r - 1):
        a, b = i * 2 * m, (i + 1) * 2 * m
        for j in range(m - 1): S += [len(F), len(F) + 1] if i == r - 2 else []; F += [(a + j, a + j + 1, b + j + 1, b + j), (a + m + j + 1, a + m + j, b + m + j, b + m + j + 1)]
        F += [(a, b, b + m, a + m), (a + m - 1, a + 2 * m - 1, b + 2 * m - 1, b + m - 1)]
    e = (r - 1) * 2 * m; F += [(j, m + j, m + j + 1, j + 1) for j in range(m - 1)] + [(e + j, e + j + 1, e + m + j + 1, e + m + j) for j in range(m - 1)]
    return solid(V, F, mat, 14, 'y', edge, S)
def saber(back, width, t=.0035, side=-1, mat='Steel', n=16, edge=None, bevel=.45, angle=8):
    """A blade with one edge that follows any line: back (y, z) from its foot to its point; side: on which side of that line the edge is
    (-1: to the right as one goes along it, which is -z for a line along +y)."""
    P = spread(back, n); T = np.gradient(P, axis=0); T /= np.linalg.norm(T, axis=1)[:, None]; N = np.stack([-T[:, 1], T[:, 0]], 1) * side; W = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(width)), width); V = []
    for i in range(n):
        a = P[i]; h = t * (1 if i < n - 4 else (n - i) / 5); w = max(W[i], .0012); b = a + N[i] * w * (1 - bevel); c = a + N[i] * w; s = a + N[i] * w * .12
        V += [(h * .55, *a), (h, *s), (h, *b), (.0003, *c), (-.0003, *c), (-h, *b), (-h, *s), (-h * .55, *a)]
    m = 8; F = [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for i in range(n - 1) for j in range(m)]; S = [i for i in range(len(F)) if i % m in (2, 4)]; F += [tuple(range(m))[::-1], tuple(range((n - 1) * m, n * m))]; return solid(V, F, mat, angle, 'y', edge, S)
def shard(outline, mid, h=(.0096, .0084, .0008), inner=.62, mat='Steel@blued', edge='Steel'):
    """A flat piece with a jagged rim, which gets thinner from its middle; every point of the rim must be seen from there."""
    P = np.array(outline, float); n = len(P); M = np.array(mid, float); Q = M + (P - M) * inner; V = [(s * t, *q) for s in (1, -1) for t, R in ((h[1], Q), (h[2], P)) for q in R] + [(h[0], *M), (-h[0], *M)]; F = []; S = []
    for i in range(n):
        j = (i + 1) % n
        for s in (0, 2 * n): S.append(len(F)); F += [(s + i, s + j, s + n + j, s + n + i), (4 * n + (s > 0), s + i, s + j)]
        F.append((n + i, n + j, 3 * n + j, 3 * n + i))
    return solid(V, F, mat, 6, 'y', edge, S)
def flip(o):
    """The same on the other side of the haft (z turned over)."""
    n = o.copy(); n.data = o.data.copy(); bpy.context.scene.collection.objects.link(n); c = co(n); c[:, 2] *= -1; put(n, c); n.data.flip_normals(); return n
def about(o, y, a, z=0.):
    """Turned by a degrees around the axis x through (y, z)."""
    o.data.transform(Matrix.Translation((0, y, z)) @ Matrix.Rotation(math.radians(a), 4, 'X') @ Matrix.Translation((0, -y, -z))); return o
def roll(o, a): o.data.transform(Matrix.Rotation(math.radians(a), 4, 'Y')); return o
def aim(o, at, to):
    """What stands on z = 0 stands at `at` and points to `to`."""
    o.data.transform(Matrix.Translation(at) @ Vector((0, 0, 1)).rotation_difference(Vector(to).normalized()).to_matrix().to_4x4()); return o
def spike(at, to, r, long, mat='Iron', sides=6, foot=.006, fat=1.): return aim(lathe([(0, -foot), (r, -foot), (r * fat, long * .12), (r * .5 * fat, long * .58), (0, long)], sides, mat=mat, angle=12), at, to)
def gem(at, to, r, long, mat='CrystalClear@frost', sides=6, neck=.55, tip=.32):
    """A crystal, thin at its foot, with a slanting point."""
    o = lathe([(0, 0), (r * neck, 0), (r, long * .35), (r * .94, long * (1 - tip)), (r * .12, long), (0, long)], sides, mat=mat, angle=3); c = co(o); k = (c[:, 2] > long * .9); c[k, 0] += r * .3; put(o, c); grain_uv(o, 'z'); return aim(o, at, to)
def ball(r, at=(0, 0, 0), mat='Iron', sides=14, tall=1., angle=40): a = np.linspace(-90, 90, max(5, sides // 2 + 1)); return rod([(r * math.cos(math.radians(q)) if abs(q) < 89 else 0, r * tall * math.sin(math.radians(q))) for q in a], sides, mat, 1., angle, at)
def haft(points, r, flat=.82, mat='WoodOak', sides=10, steps=5):
    """A handle along a soft line of (y, z) or (y, z, x); r: one, or one for each point."""
    P = curve([(p[2] if len(p) > 2 else 0, p[0], p[1]) for p in points], steps); R = [r] * len(P) if isinstance(r, (int, float)) else list(np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, len(r)), r)); o = tube(P, R, sides, mat); c = co(o); c[:, 0] *= flat; return put(o, c)
def band(y0, y1, r, mat='Iron', flat=1., sides=12, lip=.0016): return rod([(r * .8, y0), (r, y0 + lip), (r, y1 - lip), (r * .8, y1)], sides, mat, flat, 30)
def block(y, z, size, mat='Iron', x=0., bevel=.004, turn=0.): return board(size, (x, y, z), (turn, 0, 0), mat, 'z', bevel, 0, 0)
def stroke(a, b, w, h, mat='Glow@glow'):
    """A line from a to b (y, z) that goes through a flat thing and is seen on both sides; h: half its length along x, one number or h(y, z)."""
    a, b = np.array(a, float), np.array(b, float); d = (b - a) / np.linalg.norm(b - a); n = np.array((-d[1], d[0])) * w / 2; H = h if callable(h) else (lambda y, z: h); V = [(s * H(*p), *(p + n * q)) for p in (a - d * w * .3, b + d * w * .3) for s in (1, -1) for q in (1, -1)]
    return solid(V, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], mat)
GLYPHS = [[((0, .5), (1, .5)), ((1, .5), (.62, 1)), ((.68, .5), (.32, 1))], [((0, .1), (1, .1)), ((1, .1), (.5, .9)), ((.5, .9), (0, .1))], [((0, .5), (1, .5)), ((1, .5), (.6, 0)), ((1, .5), (.6, 1))], [((0, .1), (1, .1)), ((0, .9), (1, .9)), ((.35, .1), (.7, .9))],
          [((0, 0), (.5, .8)), ((.5, .8), (1, 0))], [((0, .1), (1, .9)), ((0, .9), (1, .1))], [((0, .2), (1, .2)), ((1, .2), (.7, .9)), ((.7, .9), (.45, .2)), ((.45, .2), (0, .9))]]
def runes(at, step, which, size, h, w=.004, mat='Glow@glow'):
    """Signs beside each other: the first at `at` (y, z), each next one `step` further; size: how tall (along y) and how wide (along z)."""
    o = []
    for i, g in enumerate(which):
        for a, b in GLYPHS[g]: o.append(stroke(*[(at[0] + step[0] * i + (p[0] - .5) * size[0], at[1] + step[1] * i + (p[1] - .5) * size[1]) for p in (a, b)], w, h, mat))
    return o
def zigzag(points, w, h, mat): return [stroke(points[i], points[i + 1], w, h, mat) for i in range(len(points) - 1)]
def spiral(y0, y1, r, turns, thick, mat, start=0., n=14, r1=None, sides=5, tip=None):
    """A line that winds around the haft."""
    k = np.linspace(0, 1, int(abs(turns) * n) + 2); R = r + ((r1 or r) - r) * k; a = math.radians(start) + k * turns * math.tau; q = [thick * (1 if tip is None else 1 + (tip - 1) * j) for j in k]; return tube([(s * math.sin(b), y0 + (y1 - y0) * j, s * math.cos(b)) for s, b, j in zip(R, a, k)], q, sides, mat)
def chain(points, long=.026, r=.0026, mat='Iron', wide=.62):
    """Links along a line, each turned to the next."""
    P = [Vector(p) for p in curve([Vector(p) for p in points], 12)]; run = [0.]; o = []
    for a, b in zip(P, P[1:]): run.append(run[-1] + (b - a).length)
    n = max(1, round(run[-1] / (long - 3.0 * r))); at = lambda s: Vector([np.interp(s, run, [p[i] for p in P]) for i in range(3)])
    for i in range(n):
        s = run[-1] * (i + .5) / n; d = (at(s + .004) - at(s - .004)).normalized(); u = Vector((1, 0, 0)); u = (u - d * u.dot(d)).normalized(); u = d.cross(u) if i % 2 else u; h = long / 2 - r; w = h * wide; c = at(s)
        o.append(tube([c + d * (h * math.sin(a) + (h - w) * .4 * (1 if math.sin(a) > .1 else -1 if math.sin(a) < -.1 else 0)) + u * w * math.cos(a) for a in np.linspace(0, math.tau, 8, False)], r, 5, mat, closed=True))
    return o
def sheet(rows, thick=.003, mat='Iron', m=9, edge=None, angle=35):
    """Bent metal that looks to z: rows of (y, half its width, z of its middle, how far its sides stand up)."""
    V = []; n = len(rows); s = np.linspace(-1, 1, m)
    for y, w, z, c in rows: V += [(w * q, y, z + c * q * q + thick / 2) for q in s] + [(w * q, y, z + c * q * q - thick / 2) for q in s]
    F = []
    for i in range(n - 1):
        a, b = i * 2 * m, (i + 1) * 2 * m
        for j in range(m - 1): F += [(a + j, a + j + 1, b + j + 1, b + j), (a + m + j + 1, a + m + j, b + m + j, b + m + j + 1)]
        F += [(a, b, b + m, a + m), (a + m - 1, a + 2 * m - 1, b + 2 * m - 1, b + m - 1)]
    e = (n - 1) * 2 * m; F += [(j, m + j, m + j + 1, j + 1) for j in range(m - 1)] + [(e + j, e + j + 1, e + m + j + 1, e + m + j) for j in range(m - 1)]; return solid(V, F, mat, angle)
def leaf(at, to, long=.05, wide=.024, mat='Cloth@greenish', up=(0, 0, 1), curl=.2, thick=.0012):
    """A leaf, folded along its middle, its tip bent back."""
    d = Vector(to).normalized(); u = Vector(up); u = (u - d * u.dot(d)); u = u.normalized() if u.length > .05 else d.orthogonal().normalized(); s = d.cross(u); at = Vector(at); V = []
    for k, w, h in ((0, .10, 0), (.3, .85, .08), (.6, .8, .05), (.85, .38, -.4 * curl), (1, .03, -curl)):
        c = at + d * long * k + u * long * h * .6; q = s * wide / 2 * w; e = u * wide * .16 * w; V += [c + q + e, c, c - q + e, c - q + e - u * thick * 1.2, c - u * thick * 2, c + q + e - u * thick * 1.2]
    F = [(i * 6 + j, i * 6 + (j + 1) % 6, i * 6 + 6 + (j + 1) % 6, i * 6 + 6 + j) for i in range(4) for j in range(6)] + [(5, 4, 3, 2, 1, 0), tuple(range(24, 30))]; return solid(V, F, mat, 25)
def feather(at, to, long=.10, wide=.026, mat='Feathers', up=(1, 0, 0)): return leaf(at, to, long, wide, mat, up, .12, .0012)
def lump(parts, holes=(), size=.004, triangles=900, mat='Bone', angle=30, along='y'):
    """Several shapes grown into one, with hollows."""
    o = join(parts, 'lump'); remesh(o, size)
    for h in holes: cut(o, h)
    decimate(o, triangles); o.data.materials.clear(); o.data.materials.append(globals()['mat'](mat)); return clean(o, along, angle)
def egg(at, size, turn=(0, 0, 0)): bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12, radius=1); return place(bpy.context.object, at, turn, tuple(s / 2 for s in size))
def ribbon(points, wide=.03, mat='Cloth@crimson', thick=.0016, n=9):
    """A strip of cloth that hangs: (y, z, x) of its middle; it is broad along x."""
    P = curve([(p[2] if len(p) > 2 else 0, p[0], p[1]) for p in points], 4); V = []
    for i, p in enumerate(P):
        d = (P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]).normalized(); w = wide / 2 * (1 + .25 * i / len(P)); s = Vector((1, 0, 0)); u = d.cross(s).normalized() * thick / 2; V += [p + s * w + u, p - s * w + u, p - s * w - u, p + s * w - u]
    m = len(P); return solid(V, [(i * 4 + j, i * 4 + (j + 1) % 4, i * 4 + 4 + (j + 1) % 4, i * 4 + 4 + j) for i in range(m - 1) for j in range(4)] + [(3, 2, 1, 0), tuple(range(m * 4 - 4, m * 4))], mat, 40)

def grip(y0, y1, r=.0166, mat='LeatherDark', turns=None, flat=.93, waist=.03, twist=True): return globals()['_grip'](y0, y1, r, mat, turns, flat, waist, twist)

# ---- Axes, one hand ----------------------------------------------------------------------------------------------------
@arm
def Handaxe(): # the bearded axe of the north: a straight top, a square beard
    return [haft([(-.15, 0), (0, 0), (.30, .002), (.60, 0)], [.0148, .0148, .0150, .0165], .84, 'WoodOak'), wedge([(.578, .006), (.580, -.05), (.590, -.118)], [(.500, .006), (.497, -.030), (.478, -.052), (.405, -.066), (.392, -.112)], .010, (.0125, .003), .13), block(.539, .010, (.031, .082, .040), 'Iron'), grip(-.095, .065, .0162, 'LeatherDark', 9), band(-.152, -.138, .0185, 'Iron', .84), rod([(.010, .596), (.013, .600), (.006, .606)], 8, 'WoodPale', .5)]
@arm
def Hatchet(): # for firewood: a bent handle of ash with a knob, a small bit, a hammer at its back
    return [haft([(-.150, -.020), (-.125, -.008), (-.06, .001), (.03, .000), (.20, -.007), (.36, 0), (.545, .002)], [.021, .0175, .0150, .0148, .0140, .0145, .0150], .80, 'WoodPale'), wedge([(.545, .012), (.536, -.045), (.538, -.075), (.566, -.112)], [(.475, .012), (.484, -.045), (.478, -.075), (.446, -.112)], .012, (.0135, .0035), .16, 'IronRust'),
            block(.510, .030, (.032, .070, .050), 'IronRust', bevel=.006), block(.510, .058, (.036, .050, .014), 'Iron', bevel=.004), stroke((.549, .002), (.549, -.002), .012, .003, 'Iron')]
@arm
def Battleaxe(): # a wide crescent, a beak at the back, a point on top, iron straps down the haft
    o = [haft([(-.17, 0), (.2, 0), (.70, 0)], .0148, .86, 'WoodDark'), wedge([(.665, 0), (.668, -.040), (.715, -.085), (.790, -.112)], [(.555, 0), (.552, -.040), (.505, -.085), (.425, -.112)], .058, (.012, .0032), .13, 'Iron'), saber([(.635, .012), (.632, .060), (.590, .118)], [.040, .026, .001], .007, 1, 'Iron', 8), band(.548, .672, .0225, 'Iron', .9, 8), spike((0, .672, 0), (0, 1, 0), .013, .090, 'Steel', 4)]
    return o + [block(.46, s * .0150, (.012, .19, .004), 'Iron', bevel=.001) for s in (1, -1)] + [rivet((0, y, s * .017), (0, 0, s), .0045, 'Steel') for y in (.39, .46, .53) for s in (1, -1)] + [grip(-.110, .075, .0165, 'LeatherDark', 10), knob(-.178, .023, 'Iron')]
@arm
def DoubleBladedAxe(): # the labrys: two equal wings on a hub of bronze
    w = wedge([(.655, 0), (.660, -.035), (.700, -.085), (.765, -.120)], [(.585, 0), (.580, -.035), (.540, -.085), (.475, -.120)], .034, (.011, .003), .14, 'Steel', 'Steel@silvery')
    return [haft([(-.16, 0), (.2, 0), (.72, 0)], .0148, .9, 'WoodRed'), w, flip(w), rod([(.017, .555), (.024, .560), (.024, .572), (.019, .578), (.019, .662), (.024, .668), (.024, .680), (.017, .685)], 12, 'Bronze'), disc(.027, .046, 'Bronze', 16, (0, .62, 0), .002), disc(.013, .056, 'Brass', 10, (0, .62, 0), .002), rod([(.016, .705), (.021, .714), (.012, .735), (.017, .748), (0, .775)], 10, 'Bronze'), spiral(.10, .55, .0150, 7, .0028, 'Bronze'), grip(-.115, .080, .0162, 'Leather', 11), rod([(0, -.196), (.020, -.180), (.022, -.165), (.014, -.150)], 10, 'Bronze')]
@arm
def ThrowingAxe(): # the francisca: its head is an arch that sweeps up past the end of the haft
    return [haft([(-.13, .003), (0, 0), (.20, -.004), (.455, .010)], [.0175, .0155, .0135, .0145], .80, 'WoodOak'), wedge([(.452, .040), (.462, -.010), (.500, -.062), (.590, -.108)], [(.375, .036), (.392, -.015), (.402, -.065), (.392, -.130)], .012, (.0125, .003), .12, 'Iron'), block(.416, .014, (.031, .080, .038), 'Iron', bevel=.006, turn=6), *[place(band(y, y + .015, .0172, 'LeatherPale', .84), (0, 0, z)) for y, z in ((.322, .0020), (.344, .0032))]]
@arm
def RuneEtchedAxe(): # a broad blade like a tablet, with a line of signs in it
    h = lambda y, z: .0112 + (.0032 - .0112) * min(1, max(0, -z / .150)) ** .7 + .0014
    o = [haft([(-.16, 0), (.2, 0), (.695, 0)], .0148, .88, 'WoodDark'), wedge([(.665, 0), (.667, -.05), (.690, -.10), (.735, -.150)], [(.560, 0), (.556, -.035), (.505, -.060), (.440, -.085), (.435, -.150)], .018, (.012, .0032), .12, 'Steel@blued', 'Steel@silvery'), band(.545, .680, .0225, 'Steel@blued', .92, 8), block(.612, .030, (.026, .060, .035), 'Steel@blued'), *runes((.500, -.103), (.054, 0), [0, 3, 2, 1], (.040, .036), h, .0055)]
    return o + [band(y, y + .012, .0185, 'Silver', .9) for y in (.10, .30, .50)] + [q for y, g in ((.155, 4), (.205, 6), (.255, 5), (.355, 2), (.405, 0), (.455, 3)) for q in runes((y, 0), (0, 0), [g], (.030, .014), .0145, .0034)] + [grip(-.115, .080, .0165, 'LeatherDark', 11), knob(-.168, .021, 'Silver'), rod([(.015, .690), (.019, .697), (0, .725)], 8, 'Silver')]
@arm
def WarshoutAxe(): # a screaming head: two jaws with teeth are its edges, a war horn grows from its back
    up = wedge([(.695, .010), (.712, -.045), (.765, -.095), (.800, -.150)], [(.610, .010), (.628, -.045), (.652, -.090), (.650, -.158)], .012, (.013, .0035), .16, 'Bronze', 'Steel'); lo = wedge([(.600, .010), (.590, -.045), (.565, -.085), (.538, -.135)], [(.520, .010), (.500, -.045), (.465, -.090), (.410, -.120)], .012, (.013, .0035), .16, 'Bronze', 'Steel')
    o = [haft([(-.16, 0), (.2, 0), (.70, 0)], .0148, .88, 'WoodDark'), up, lo, band(.505, .705, .0235, 'Bronze', .92, 8), disc(.010, .030, 'Glow@fire', 8, (0, .695, -.052), .001), stroke((.700, -.030), (.714, -.080), .008, .0142, 'Iron')]
    o += [spike((0, y, z), (0, d, -.25), .0075, l, 'Bone', 5) for y, z, d, l in ((.655, -.146, -1, .054), (.656, -.120, -1, .040), (.656, -.094, -1, .038), (.534, -.126, 1, .052), (.549, -.103, 1, .040), (.561, -.079, 1, .036))]
    horn = curve([(0, .610, .012), (0, .605, .060), (0, .625, .110), (0, .680, .150)], 4); o.append(tube(horn, list(np.interp(np.linspace(0, 1, len(horn)), [0, .6, .85, 1], [.013, .019, .028, .044])), 12, 'Brass')); d = (horn[-1] - horn[-2]).normalized(); o += [aim(lathe([(.0435, -.004), (.048, 0), (.044, .004), (.034, .002), (.018, -.012), (0, -.014)], 12, mat='Brass'), horn[-1], d), aim(lathe([(.019, -.005), (.0245, -.003), (.0245, .003), (.019, .005)], 12, mat='Iron'), horn[7], horn[8] - horn[6])]
    return o + [grip(-.115, .080, .0165, 'Leather', 9), spike((0, -.160, 0), (0, -1, 0), .017, .045, 'Bronze', 6), band(-.166, -.148, .020, 'Bronze'), feather((0, .49, .018), (.25, -1, .45), .11), feather((0, .49, .018), (-.35, -1, .30), .095), band(.480, .500, .0195, 'LeatherPale', .9)]
@arm
def ThunderAxe(): # a blade torn into bolts, a hammer at its back
    return [haft([(-.16, 0), (.2, 0), (.70, 0)], .0148, .88, 'WoodDark'), shard([(.70, .01), (.725, -.045), (.690, -.052), (.780, -.115), (.745, -.122), (.835, -.205), (.700, -.182), (.715, -.200), (.600, -.186), (.610, -.205), (.440, -.165), (.525, -.118), (.485, -.110), (.575, -.055), (.545, -.050), (.565, .01)], (.630, -.085)), *zigzag([(.705, -.012), (.665, -.042), (.685, -.066), (.630, -.090), (.655, -.118), (.605, -.160)], .010, .0118, 'Glow@lightning'),
            band(.545, .715, .0235, 'Steel@black', .95, 8), block(.632, .045, (.042, .078, .050), 'Steel@black'), block(.632, .083, (.062, .100, .030), 'Steel@blued', bevel=.008), block(.632, .066, (.052, .088, .006), 'Glow@lightning', bevel=.001), spike((0, .715, 0), (0, 1, 0), .013, .06, 'Steel@blued', 4), *[band(y, y + .010, .0185, 'Brass', .9) for y in (.12, .14, .50, .52)], grip(-.115, .080, .0165, 'LeatherDark', 11), rod([(0, -.200), (.019, -.182), (.019, -.170), (.013, -.150)], 6, 'Brass', 1, 5)]
@arm
def StormAxe(): # two blades that whirl around a core, like a storm seen from above
    b = saber([(.650, .022), (.700, -.045), (.690, -.120), (.625, -.165), (.530, -.150)], [.045, .072, .075, .050, .002], .0075, 1, 'Steel@violet', 16, 'Steel@silvery', .3); s = saber([(.640, -.030), (.610, -.075), (.555, -.085), (.505, -.060)], [.030, .032, .022, .001], .006, 1, 'Steel@violet', 10, 'Steel@silvery', .4)
    o = [haft([(-.16, 0), (.2, 0), (.58, 0)], .0148, .88, 'WoodOld'), b, s, *[about(copy(q), .63, 180) for q in (b, s)], disc(.050, .034, 'Steel@black', 18, (0, .63, 0), .002), band(.520, .590, .0215, 'Steel@violet', 1, 8)]
    for x in (1, -1): o.append(tube([(x * .0185, .63 + (.040 - .0030 * i) * math.cos(i * .62), (.040 - .0030 * i) * math.sin(i * .62)) for i in range(12)], [.0042 - .00022 * i for i in range(12)], 5, 'Glow@frost'))
    return o + [spiral(.12, .52, .0150, 3.5, .0042, 'Silver', tip=.8), grip(-.115, .080, .0165, 'LeatherDark', 11), knob(-.170, .021, 'Steel@violet')]
@arm
def TwinAxes(): # slim and quick: a long beard to hook with, a thorn at the back, a ring with a red ribbon
    o = [haft([(-.13, 0), (-.04, 0), (.06, 0), (.30, .010), (.585, -.006)], [.0140, .0145, .0145, .0135, .0145], .84, 'WoodRed'), wedge([(.560, 0), (.566, -.045), (.605, -.088)], [(.500, 0), (.497, -.028), (.455, -.050), (.330, -.072)], .016, (.011, .0028), .16, 'Steel@black', 'Steel'), block(.530, .002, (.029, .068, .036), 'Steel@black'), saber([(.548, .014), (.552, .050), (.525, .092)], [.030, .020, .001], .006, 1, 'Steel@black', 8), grip(-.095, .085, .0160, 'Leather', 13), band(.092, .104, .0175, 'Brass', .85), band(.470, .482, .0175, 'Brass', .85)]
    o += [tube([(0, -.150 + .022 * math.cos(a), .022 * math.sin(a)) for a in np.linspace(0, math.tau, 12, False)], .0042, 6, 'Brass', closed=True), ribbon([(-.168, .004), (-.195, -.020), (-.235, -.022), (-.275, -.050)], .024), ribbon([(-.168, .006, .004), (-.190, -.030, .010), (-.215, -.055, .012), (-.240, -.095, .018)], .020)]; return o
@arm
def GreatAxe(): # for two hands: a pierced blade as long as a forearm
    w = wedge([(.800, 0), (.845, -.050), (.885, -.130), (.905, -.215)], [(.640, 0), (.600, -.040), (.500, -.075), (.415, -.190)], .040, (.0145, .0042), .10, 'Iron', 'Steel', 7, 14)
    cut(w, saber([(.560, -.092), (.640, -.078), (.720, -.070), (.810, -.085)], [.004, .040, .060, .052, .004], .06, -1, 'Iron', 14, None, .1, 60)); cut(w, disc(.011, .06, 'Iron', 12, (0, .845, -.125))) # it is lighter so, and a hand can hold it there
    o = [haft([(-.40, 0), (0, 0), (.4, 0), (.84, 0)], [.0150, .0150, .0185, .0195], .9, 'WoodDark'), w, band(.625, .815, .0265, 'Iron', .92, 8), block(.72, .045, (.044, .085, .050), 'Iron'), block(.72, .078, (.062, .105, .026), 'Iron', bevel=.007), *[spike((x, .72 + y, .090), (0, 0, 1), .013, .022, 'Steel', 4) for x in (-.015, .015) for y in (-.030, 0, .030)], spike((0, .835, 0), (0, 1, 0), .0165, .070, 'Steel', 4), band(.818, .842, .0215, 'Iron')]
    o += [block(.53, s * .0165, (.014, .23, .005), 'Iron', bevel=.001) for s in (1, -1)] + [rivet((0, y, s * .019), (0, 0, s), .0055, 'Steel') for y in (.44, .51, .58) for s in (1, -1)] + [grip(-.300, .090, .0170, 'LeatherDark', 20), band(-.312, -.298, .0195, 'Iron'), band(.088, .102, .0195, 'Iron'), rod([(0, -.455), (.022, -.430), (.026, -.405), (.017, -.385)], 8, 'Iron', 1, 10)]; return o

# ---- Maces and what is swung in one hand -------------------------------------------------------------------------------
@arm
def Mace(): # seven flanges of steel
    o = [rod([(.0125, -.13), (.0125, .085), (.0125, .40), (.0135, .60)], 12, 'Steel'), grip(-.105, .080), rod([(0, -.150), (.020, -.143), (.022, -.133), (.013, -.122)], 14, 'Steel'), rod([(.012, .086), (.028, .092), (.028, .098), (.012, .104)], 16, 'Steel'), band(.27, .30, .0165, 'Steel'), band(.455, .475, .020, 'Steel'), rod([(.013, .470), (.024, .480), (.026, .600), (.016, .620), (.020, .628), (.014, .650), (0, .672)], 14, 'Steel')]
    return o + [roll(plate([(.488, -.018), (.500, -.034), (.520, -.052), (.548, -.071), (.566, -.071), (.590, -.048), (.604, -.018)], .009, 'Steel', .0036), i * 360 / 7) for i in range(7)]
@arm
def Morningstar(): # a ball of iron full of thorns on a haft of wood
    o = [haft([(-.16, 0), (.1, 0), (.60, 0)], [.0148, .0150, .0185], .95, 'WoodOak'), grip(-.120, .080, mat='Leather'), knob(-.165, .021, 'Iron'), band(.505, .530, .0225, 'Iron'), band(.44, .452, .0205, 'Iron'), band(.10, .112, .018, 'Iron'), ball(.058, (0, .610, 0), 'Iron', 16)]
    g = [(0, 1, 0)] + [(math.cos(e) * math.sin(a), math.sin(e), math.cos(e) * math.cos(a)) for e, n, q in ((.72, 5, 0), (0, 8, .4), (-.72, 5, .63)) for a in np.linspace(0, math.tau, n, False) + q]
    return o + [spike(tuple(np.array((0, .610, 0)) + np.array(d) * .054), d, .0125, .050 if d[1] < 1 else .070, 'Steel', 4) for d in g]
@arm
def Flail(): # the ball hangs from its chain and swings forward
    e = (0, .575, -.185); o = [haft([(-.16, 0), (.1, 0), (.395, 0)], [.0148, .0150, .0165], .95, 'WoodDark'), grip(-.120, .080), knob(-.165, .021, 'Iron'), rod([(.018, .335), (.021, .340), (.021, .350), (.0185, .354), (.0185, .392), (.021, .396), (.021, .406), (.010, .415), (0, .417)], 12, 'Iron'), tube([(0, .428 + .014 * math.cos(a), .014 * math.sin(a)) for a in np.linspace(0, math.tau, 10, False)], .0036, 6, 'Iron', closed=True)]
    o += chain([(0, .436, -.002), (0, .485, -.020), (0, .535, -.070), (0, .565, -.130), e], .034, .0036, 'Steel'); d = Vector((0, .15, -1)).normalized(); c = Vector(e) + d * .050; o += [place(ball(.050, (0, 0, 0), 'Iron', 16), c), aim(lathe([(.012, -.004), (.020, -.002), (.017, .008), (.007, .012)], 10, mat='Iron'), Vector(e) + d * .004, -d)]
    u = d.orthogonal().normalized(); v = d.cross(u)
    for h, n, q in ((1, 1, 0), (.62, 5, 0), (-.05, 7, .4), (-.62, 4, .2)):
        for a in np.linspace(0, math.tau, n, False) + q: k = d * h + (u * math.cos(a) + v * math.sin(a)) * math.sqrt(1 - h * h); o.append(spike(c + k * .046, k, .0115, .040, 'Steel', 5))
    return o
@arm
def Scepter(): # of a king: an orb in a crown of leaves
    o = [rod([(0, -.165), (.012, -.158), (.019, -.140), (.015, -.120), (.010, -.112), (.0135, -.100), (.0135, .080), (.022, .090), (.022, .100), (.0115, .112), (.0105, .30), (.0105, .43), (.017, .440), (.020, .450), (.011, .462), (.012, .478), (.022, .500), (.013, .510)], 12, 'Gold', 1, 30), ball(.036, (0, .555, 0), 'CrystalClear@crimson', 12, 1, 5), spiral(.115, .430, .0110, 5, .0030, 'Silver'), spiral(-.095, .075, .0132, 7, .0022, 'Silver'), rod([(.012, .584), (.018, .590), (.018, .598), (.008, .604), (.0095, .614), (0, .618)], 10, 'Gold')]
    for i in range(6): a = i * math.tau / 6; s, c = math.sin(a), math.cos(a); o += [tube([(r * s, y, r * c) for r, y in ((.016, .502), (.040, .524), (.0425, .556), (.033, .586), (.012, .597))], [.0045, .0048, .0044, .0038, .0034], 6, 'Gold'), spike((.041 * s, .545, .041 * c), (s, .75, c), .0075, .034, 'Gold', 4)]
    return o + [stroke((.606, 0), (.672, 0), .0095, .0046, 'Gold'), stroke((.643, -.020), (.643, .020), .0095, .0046, 'Gold'), *[block(y, z, (.012, .013, .013), 'Gold', bevel=.002) for y, z in ((.676, 0), (.643, -.025), (.643, .025))], disc(.0065, .013, 'CrystalClear@crimson', 6, (0, .642, 0), .002)]
@arm
def Tonfa(): # a stick with a handle across it
    o = [rod([(0, -.170), (.013, -.166), (.0155, -.155), (.0155, .05), (.0165, .11), (.0170, .13), (.0175, .30), (.0195, .52), (.0175, .540), (0, .546)], 10, 'WoodRed', 1, 25), aim(lathe([(.0145, 0), (.0125, .030), (.0135, .070), (.0125, .110), (.0175, .118), (.0185, .130), (.0145, .140), (0, .143)], 10, mat='WoodRed', angle=25), (0, .130, -.008), (0, 0, -1)), aim(lathe([(.0165, 0), (.022, .004), (.022, .012), (.0155, .016)], 10, mat='Brass'), (0, .130, -.010), (0, 0, -1))]
    return o + [grip(-.085, .070, .0170, 'LeatherDark', 9)] + [band(y, y + .010, r, 'Brass') for y, r in ((.098, .0180), (.155, .0186), (.480, .0208), (.500, .0210))]
@arm
def Nunchaku(): # one stick in the fist, the other flies on its cord
    s = lambda: rod([(0, -.002), (.0125, 0), (.0140, .010), (.0145, .08), (.0165, .240), (.0165, .270), (.0135, .278), (0, .280)], 8, 'WoodDark', 1, 20); a = place(s(), (0, .150, 0), (180, 0, 0)); d = Vector((0, .80, -.60)).normalized(); p = Vector((0, .270, -.075)); b = s(); b.data.transform(Vector((0, 1, 0)).rotation_difference(d).to_matrix().to_4x4()); place(b, p)
    ring = lambda at, to: aim(lathe([(.0130, -.006), (.0165, -.004), (.0165, .004), (.0130, .006)], 10, mat='Steel'), at, to)
    o = [a, b, ring((0, .140, 0), (0, 1, 0)), ring(p + d * .012, d), ring((0, .110, 0), (0, 1, 0)), ring(p + d * .045, d), ring((0, -.105, 0), (0, 1, 0)), ring(p + d * .255, d), *[tube([(0, .1520 + .008 * math.cos(q), .008 * math.sin(q)) for q in np.linspace(0, math.tau, 8, False)], .0026, 5, 'Steel', closed=True)]]
    return o + chain([(0, .158, 0), (0, .195, .004), (0, .240, -.025), tuple(p + d * .004)], .024, .0028, 'Steel')
@arm
def ChairLeg(): # turned on a lathe, torn out of a chair with a piece of the rail in it
    o = [rod([(0, -.170), (.013, -.168), (.017, -.155), (.0165, -.140), (.0120, -.128), (.0135, -.115), (.0150, 0), (.0160, .10), (.0135, .125), (.0225, .140), (.0225, .152), (.0130, .165), (.0150, .180), (.0235, .225), (.0260, .265), (.0195, .310), (.0130, .325), (.0210, .336), (.0210, .346), (.0160, .356), (.0240, .372)], 12, 'WoodRed', 1, 30), block(0, 0, (.052, .16, .052), 'WoodRed', bevel=.005)]; place(o[1], (0, .445, 0))
    o += [spike((x, .518, z), (x * 6, 1, z * 5), r, l, 'WoodPale', 4, .01) for x, z, r, l in ((.012, .012, .013, .070), (-.012, -.010, .012, .050), (.010, -.013, .011, .032), (-.013, .013, .010, .026))]
    r = block(0, 0, (.022, .040, .070), 'WoodRed', bevel=.003); place(r, (0, .455, -.055)); o += [r] + [spike((x, .455 + y, -.086), (0, y * 8, -1), .0095, l, 'WoodPale', 4, .01) for x, y, l in ((0, .009, .050), (.004, -.010, .028))]
    return o + [place(block(0, 0, (.066, .022, .022), 'WoodRed', bevel=.003), (.026, .420, 0)), spike((.055, .420, 0), (1, .3, .1), .0100, .024, 'WoodPale', 4, .006), tube([(0, .490, .024), (0, .494, .044), (0, .500, .052)], .0024, 5, 'Iron'), nail((0, .5005, .053), (0, .3, .9), .006, 'Iron')]
@arm
def FryingPan(): # its bottom strikes
    p = lathe([(0, 0), (.092, 0), (.100, .004), (.118, .040), (.1225, .046), (.1205, .049), (.1155, .046), (.0975, .009), (.090, .0055), (0, .0055)], 26, mat='Iron', angle=30); place(p, (0, .500, -.022)); h = curve([(0, .395, .012), (0, .330, .010), (0, .230, .002), (0, .120, 0)], 4)
    s = tube(h, [.0150, .0145, .0130, .0125, .0120, .0115, .0115, .0115, .0115, .0115, .0115, .0125, .0125][:len(h)], 8, 'Iron'); c = co(s); c[:, 0] *= 1.0; put(s, c)
    return [p, s, rod([(.0110, -.110), (.0150, -.105), (.0165, -.06), (.0150, 0), (.0160, .07), (.0140, .120), (.0105, .128)], 10, 'WoodDark'), band(.112, .130, .0165, 'Iron'), rod([(0, -.128), (.0135, -.124), (.0135, -.108), (.010, -.104)], 10, 'Iron'), tube([(.012 * math.sin(a), -.138 + .013 * math.cos(a), 0) for a in np.linspace(0, math.tau, 10, False)], .0034, 6, 'Iron', closed=True), *[rivet((x, .404, -.002), (0, .5, 1), .006, 'Iron') for x in (-.009, .009)]]
@arm
def Shovel(): # its back strikes; a T of wood at the end of the handle
    o = [haft([(-.215, .010), (-.1, 0), (.05, 0), (.25, 0), (.360, -.004)], [.0145, .0150, .0150, .0155, .0160], 1, 'WoodPale'), tube([(-.058, -.215, .010), (-.030, -.217, .010), (0, -.218, .010), (.030, -.217, .010), (.058, -.215, .010)], [.0125, .0145, .0150, .0145, .0125], 9, 'WoodPale'), band(-.208, -.190, .0185, 'Iron')]; o[-1].data.transform(Matrix.Translation((0, 0, .008)))
    b = sheet([(.450, .075, -.018, .016), (.470, .100, -.020, .020), (.540, .104, -.022, .022), (.620, .102, -.021, .022), (.690, .088, -.017, .018), (.740, .060, -.011, .010), (.775, .022, -.005, .003), (.782, .004, -.003, 0)], .0045, 'IronRust')
    return o + [b, rod([(.0185, .335), (.0205, .340), (.0205, .350), (.0190, .354), (.0200, .470), (.0155, .560), (.0060, .640), (0, .645)], 12, 'IronRust', 1, 30, (0, 0, -.006)), *[rivet((0, y, .0135), (0, 0, 1), .0048, 'Iron') for y in (.38, .42)], *[tube([(s * .030, .4515, -.013), (s * .060, .4525, -.005), (s * .074, .4545, -.002)], .0055, 6, 'IronRust') for s in (1, -1)]]
@arm
def Crowbar(): # one bar of iron: a goose neck with a split claw, a chisel at the other end
    P = curve([(0, -.165, 0), (0, 0, 0), (0, .25, 0), (0, .47, .002), (0, .555, .012), (0, .610, .002), (0, .630, -.040), (0, .605, -.085)], 5); b = tube(P, .0118, 6, 'Steel@black', angle=20)
    o = [b, sheet([(-.225, .017, .003, 0), (-.200, .0165, .002, 0), (-.160, .0110, 0, 0)], .010, 'Steel@black', 3)]; c = co(o[1]); k = np.clip((c[:, 1] + .225) / .06, .12, 1); c[:, 2] = c[:, 2] * k; put(o[1], c)
    for s in (1, -1): o.append(tube([(s * .003, .612, -.076), (s * .008, .596, -.096), (s * .0135, .570, -.118), (s * .0145, .545, -.130)], [.0095, .0092, .0070, .0022], 5, 'Steel@black', angle=20))
    return o + [grip(-.080, .075, .0140, 'Cloth@crimson', 11, 1), band(-.094, -.080, .0140, 'Cloth@crimson'), band(.075, .089, .0140, 'Cloth@crimson')]

# ---- Hammers for two hands ---------------------------------------------------------------------------------------------
@arm
def Warhammer(): # against armor: a small toothed face, a long beak, a point on top, straps down the haft
    o = [haft([(-.44, 0), (0, 0), (.80, 0)], [.0148, .0150, .0165], .92, 'WoodRed'), block(.815, 0, (.046, .062, .050), 'Steel', bevel=.007), block(.815, -.045, (.030, .036, .050), 'Steel'), board((.050, .052, .040), (0, .815, -.083), (0, 0, 0), 'Steel', 'z', .009, 0, 0)]
    o += [spike((x, .815 + y, -.100), (0, 0, -1), .0125, .020, 'Steel', 4) for x in (-.013, .013) for y in (-.013, .013)] + [saber([(.838, .015), (.838, .070), (.822, .130), (.775, .190)], [.046, .036, .024, .001], .010, 1, 'Steel', 11), spike((0, .845, 0), (0, 1, 0), .0145, .125, 'Steel', 4), band(.840, .856, .021, 'Brass')]
    o += [block(.655, s * .0165, (.013, .27, .004), 'Steel', bevel=.001) for s in (1, -1)] + [rivet((0, y, s * .0185), (0, 0, s), .005, 'Brass') for y in (.56, .65, .74) for s in (1, -1)]
    return o + [grip(-.285, .085, .0166, 'LeatherDark', 24), rod([(.012, .088), (.034, .094), (.034, .100), (.012, .106)], 16, 'Steel'), band(-.300, -.285, .0185, 'Brass'), rod([(0, -.470), (.013, -.455), (.020, -.440), (.016, -.425)], 10, 'Steel')]
@arm
def Maul(): # a log with hoops, to drive in posts, and heads
    h = lathe([(0, -.150), (.066, -.150), (.074, -.143), (.076, -.06), (.077, 0), (.076, .06), (.074, .143), (.066, .150), (0, .150)], 14, mat='WoodOak', wobble=.02, angle=30); place(h, (0, .800, 0)); o = [haft([(-.42, 0), (0, 0), (.5, .004), (.885, 0)], [.0150, .0150, .0200, .0210], .92, 'WoodPale'), h]
    for z in (-.122, .122, -.040, .040): r = .0785; o.append(place(lathe([(r - .008, -.014), (r, -.014), (r + .002, -.012), (r + .002, .012), (r, .014), (r - .008, .014)], 14, mat='Iron'), (0, .800, z)))
    o += [rivet((.080 * math.sin(a), .8 + .080 * math.cos(a), z), (math.sin(a), math.cos(a), 0), .008, 'Iron') for z in (-.122, .122) for a in np.linspace(0, math.tau, 7, False) + .22]
    return o + [stroke((.884, -.010), (.884, .010), .016, .004, 'Iron'), band(.700, .728, .0275, 'Iron'), haft([(-.42, 0), (-.448, 0), (-.460, 0)], [.0150, .0220, .0180], 1, 'WoodPale'), grip(-.275, .080, .0166, 'Rope', 20)]
@arm
def Bonecrusher(): # a thigh bone with a skull for its head: the brow is capped with iron, the horns are its beak
    c = (0, .800, -.010); hol = [egg((s * .052, .822, -.075), (.050, .046, .060)) for s in (1, -1)] + [egg((0, .765, -.118), (.026, .034, .040))]
    sk = lump([egg((0, .815, .015), (.140, .130, .165)), egg((0, .800, -.060), (.112, .096, .110)), egg((0, .765, -.085), (.084, .062, .080)), egg((s := .046, .785, -.045), (.050, .050, .080)), egg((-s, .785, -.045), (.050, .050, .080))], hol, .0055, 1100, 'Bone', 28)
    o = [rod([(.0150, -.36), (.0145, -.2), (.0145, .1), (.0155, .40), (.0210, .62), (.0300, .72), (.0260, .77)], 10, 'Bone', .95, 40), ball(.026, (.013, -.385, 0), 'Bone', 10), ball(.026, (-.013, -.385, 0), 'Bone', 10), sk]
    o += [spike((x, .738, -.104 + abs(x) * .5), (0, -1, -.18), .0078, .030, 'Bone', 5, .012) for x in (-.027, -.009, .009, .027)] + [lathe([(0, -.022), (.047, -.022), (.052, -.006), (.050, .004), (.036, .013), (0, .015)], 8, mat='Iron', angle=10)]; aim(o[-1], (0, .850, -.062), (0, .75, -1)); f = Vector((0, .75, -1)).normalized(); u = Vector((1, 0, 0)); w = f.cross(u); o += [spike(Vector((0, .850, -.062)) + f * .010 + u * .024 * math.cos(a) + w * .024 * math.sin(a), f, .0135, .026, 'Iron', 4) for a in (.785, 2.356, 3.927, 5.498)]
    for s in (1, -1): P = curve([(s * .050, .835, .040), (s * .105, .850, .070), (s * .125, .890, .120), (s * .095, .945, .150)], 4); o.append(tube(P, list(np.linspace(.0185, .002, len(P))), 8, 'Horn'))
    return o + [*[ball(.0130, (s * .037, .818, -.080), 'Glow@blood', 8) for s in (1, -1)], band(.655, .700, .0315, 'Leather', 1, 10), grip(-.275, .085, .0166, 'Leather', 18), tube([(0, .660, .030), (0, .630, .040), (0, .590, .034)], .0025, 5, 'Leather'), spike((0, .596, .035), (0, -1, -.1), .007, .040, 'Bone', 5)]
@arm
def SiegeHammer(): # a battering ram for one: a block of stone in an iron frame, a ram's head of bronze before it
    y = .790; o = [haft([(-.44, 0), (0, 0), (.45, 0), (.90, 0)], [.0150, .0150, .0205, .0215], .95, 'WoodDark'), board((.120, .135, .190), (0, y, .040), (0, 0, 0), 'StoneRough', 'z', .012, .003, 2)]
    for z in (-.045, .125): o += [block(y + q * .070, z, (.136, .012, .026), 'Iron', bevel=.002) for q in (1, -1)] + [block(y, z, (.012, .150, .026), 'Iron', x=q * .064, bevel=.002) for q in (1, -1)] + [rivet((q * .070, y + p * .045, z), (q, 0, 0), .007, 'Steel') for q in (1, -1) for p in (1, -1)]
    o += [lump([egg((0, y + .010, -.085), (.094, .110, .110)), egg((0, y - .012, -.135), (.066, .074, .100)), egg((0, y - .018, -.172), (.050, .046, .050))], [], .005, 300, 'Bronze', 12), *[ball(.0085, (s * .034, y + .014, -.140), 'Steel@black', 8) for s in (1, -1)], board((.050, .040, .030), (0, y + .052, -.110), (30, 0, 0), 'Bronze', 'x', .006, 0, 0)]
    for s in (1, -1): a = np.linspace(-1.2, 4.6, 17); o.append(tube([(s * (.044 + .016 * i / 16 + .010 * math.sin(i / 16 * math.pi)), y + .012 + (.052 - .0020 * i) * math.cos(q) * .95, -.082 + (.052 - .0020 * i) * math.sin(q)) for i, q in enumerate(a)], [(.0195 - .00095 * i) * (1.06 if i % 2 else .94) for i in range(17)], 8, 'Bronze', angle=25))
    o += [block(y + .087, z, (.110, .030, .030), 'StoneRough', bevel=.004) for z in (-.030, .040, .110)] + [band(.665, .715, .030, 'Iron'), band(.480, .500, .0245, 'Iron')]
    return o + chain([(0, .700, .115), (0, .640, .105), (0, .575, .060), (0, .505, .026)], .034, .0042, 'Iron') + [grip(-.290, .085, .0166, 'LeatherDark', 24), rod([(0, -.485), (.021, -.470), (.026, -.450), (.022, -.430), (.014, -.425)], 8, 'Iron', 1, 10)]

# ---- Polearms ----------------------------------------------------------------------------------------------------------
def pole(y0, y1, mat='WoodOak', r=.0142, top=None): return haft([(y0, 0), (-.42, 0), (0, 0), ((y1 + .1) / 2, .002), (y1, 0)], [r * .95, r, r, r, top or r * .92], .96, mat, 10, 3)
def leafblade(rows, mat='Steel', fuller=None): return blade([(y, w, -w, t) for y, w, t in rows], 'both', fuller, mat)
def tassel(y, mat='Cloth@crimson', r=.017, long=.07, n=9): return [band(y - .008, y + .008, r + .004, mat)] + [spike((r * math.sin(a) * .9, y - .004, r * math.cos(a) * .9), (math.sin(a) * .28, -1, math.cos(a) * .28), .0062, long * rnd(.85, 1.1), mat, 4) for a in np.linspace(0, math.tau, n, False)]
@arm
def Spear(): # a leaf of steel on ash
    return [pole(-.78, 1.01, 'WoodOak'), leafblade([(1.095, .010, .008), (1.120, .013, .0078), (1.150, .030, .0072), (1.185, .042, .0064), (1.220, .0435, .0056), (1.280, .034, .0048), (1.350, .017, .0038), (1.410, .0004, .0004)]), rod([(.0160, .980), (.0185, .985), (.0185, .995), (.0170, 1.0), (.0125, 1.09), (.0110, 1.125), (.006, 1.150)], 12, 'Steel'), rivet((.0165, 1.02, 0)), rivet((-.0165, 1.02, 0), (-1, 0, 0)),
            *[tube([(.0175 * math.cos(a), y + a / math.tau * .008, .0175 * math.sin(a)) for a in np.linspace(0, math.tau * 4, 40)], .0026, 5, 'LeatherPale') for y in (.90,)], ribbon([(.905, .017), (.860, .034), (.800, .030)], .012, 'Leather'), ribbon([(.905, -.017), (.870, -.038), (.825, -.036)], .012, 'Leather'), grip(-.10, .10), grip(-.50, -.34), rod([(0, -.815), (.010, -.800), (.0175, -.780), (.0175, -.740), (.013, -.735)], 10, 'Iron')]
@arm
def Javelin(): # after the Roman one: a thin iron neck with a barbed point, a block of wood at its foot, a loop to throw it by
    o = [haft([(-.60, 0), (0, 0), (.50, 0)], [.0090, .0125, .0125], 1, 'WoodPale'), rod([(.012, .40), (.021, .420), (.024, .50), (.019, .545), (.010, .550)], 4, 'WoodPale', 1, 10), tube([(0, .50, 0), (0, .75, 0), (0, .93, 0)], [.0066, .0054, .0050], 8, 'Iron'), spike((0, .925, 0), (0, 1, 0), .0125, .075, 'Steel', 4)]
    o += [spike((0, .940, s * .006), (0, -1, s * .62), .0050, .034, 'Steel', 4) for s in (1, -1)] + [rod([(.0245, y - .007), (.0262, y - .005), (.0262, y + .005), (.0245, y + .007)], 4, 'Iron', 1, 10) for y in (.455, .500)] + [grip(-.055, .065, .0138, 'Leather', 10)]
    return o + [tube([(0, .190, -.010), (0, .170, -.034), (0, .125, -.046), (0, .085, -.034), (0, .078, -.010)], .0026, 5, 'LeatherDark'), *[plate([(-.585, s * .006), (-.555, s * .030), (-.470, s * .030), (-.430, s * .008)], .002, 'Feathers') for s in (1, -1)], band(.070, .086, .0145, 'Rope'), band(.182, .198, .0145, 'Rope'), band(-.440, -.425, .0125, 'Rope'), band(-.592, -.580, .0110, 'Rope')]
@arm
def Pike(): # longer than anything else: a narrow point, irons far down the shaft, a pennon
    o = [pole(-.82, 1.74, 'WoodPale', .0150, .0118), leafblade([(1.745, .008, .008), (1.765, .0085, .008), (1.790, .0165, .0085), (1.815, .0165, .0080), (1.860, .0085, .0055), (1.900, .0004, .0004)], 'Steel'), rod([(.0132, 1.655), (.0155, 1.660), (.0150, 1.70), (.0105, 1.76), (.006, 1.775)], 8, 'Steel', 1, 15)]
    o += [block(1.50, s * .0132, (.011, .34, .004), 'Steel', bevel=.001) for s in (1, -1)] + [rivet((0, y, s * .0152), (0, 0, s), .0045, 'Iron') for y in (1.36, 1.47, 1.58) for s in (1, -1)]
    P = [(1.625, -.012), (1.650, -.10), (1.612, -.20), (1.632, -.285), (1.560, -.215), (1.500, -.275), (1.512, -.19), (1.475, -.10), (1.465, -.012)]; f = plate(P, .0022, 'Cloth@crimson', bevel=0); modify(f, 'SUBSURF', levels=1, subdivision_type='SIMPLE'); c = co(f); c[:, 0] += .012 * np.sin(c[:, 2] * 30) * np.clip(-c[:, 2] * 8, 0, 1); put(f, c); o += [clean(f, 'y', 40), band(1.462, 1.476, .0160, 'Rope'), band(1.614, 1.628, .0150, 'Rope')]
    return o + [grip(-.10, .12), grip(-.50, -.34), rod([(0, -.850), (.006, -.838), (.0165, -.800), (.0165, -.750), (.013, -.745)], 8, 'Iron', 1, 15)]
@arm
def Halberd(): # axe, hook and spike in one
    o = [pole(-.76, 1.20, 'WoodRed'), wedge([(1.225, 0), (1.232, -.050), (1.262, -.105), (1.310, -.165)], [(1.110, 0), (1.100, -.050), (1.062, -.105), (1.010, -.140)], .022, (.0095, .0030), .13, 'Steel', 'Steel@silvery'), saber([(1.185, .010), (1.192, .055), (1.175, .105), (1.115, .150)], [.058, .050, .036, .001], .0070, 1, 'Steel', 11), band(1.090, 1.245, .0215, 'Steel', .95, 8), leafblade([(1.235, .013, .010), (1.260, .013, .0095), (1.275, .019, .009), (1.300, .017, .0085), (1.450, .011, .0060), (1.560, .006, .004), (1.600, .0004, .0004)])]
    cut(o[1], disc(.0085, .05, 'Steel', 10, (0, 1.150, -.090))); cut(o[1], disc(.0085, .05, 'Steel', 10, (0, 1.185, -.090)))
    return o + [block(.965, s * .0148, (.012, .27, .004), 'Steel', bevel=.001) for s in (1, -1)] + [rivet((0, y, s * .0170), (0, 0, s), .005, 'Brass') for y in (.87, .96, 1.05) for s in (1, -1)] + tassel(.815) + [grip(-.10, .10), grip(-.50, -.34), rod([(0, -.800), (.0175, -.765), (.0175, -.735), (.013, -.73)], 8, 'Steel', 1, 15)]
@arm
def Glaive(): # a great knife with a hook at its back
    return [pole(-.76, 1.06, 'WoodDark'), saber([(1.050, .024), (1.150, .036), (1.300, .038), (1.440, .022), (1.590, -.045)], [.044, .066, .092, .098, .075, .002], .0060, -1, 'Steel', 20, 'Steel@silvery', .34), saber([(1.215, .030), (1.255, .060), (1.310, .078)], [.050, .026, .001], .0052, 1, 'Steel', 8), rod([(.0155, .905), (.0200, .912), (.0200, .925), (.0175, .930), (.0180, 1.03), (.0235, 1.045), (.0235, 1.060), (.012, 1.075)], 12, 'Brass'), stroke((1.13, .013), (1.40, .002), .0055, .0066, 'Brass'),
            *[rivet((s * .0180, y, 0), (s, 0, 0), .0045, 'Steel') for y in (.95, 1.0) for s in (1, -1)], spiral(.60, .90, .0150, 6, .0028, 'Brass'), grip(-.10, .10), grip(-.50, -.34), ball(.0215, (0, -.775, 0), 'Brass', 12)]
@arm
def Naginata(): # a sword's curved blade with its guard, on a lacquered pole
    b = saber([(1.040, .015), (1.200, .010), (1.350, .018), (1.480, .044), (1.585, .092)], [.029, .029, .032, .036, .030, .001], .0042, -1, 'Steel', 20, 'Steel@silvery', .36)
    o = [haft([(-.80, 0), (0, 0), (1.005, 0)], [.0150, .0152, .0148], .86, 'WoodPainted@crimson'), b, rod([(.012, 1.015), (.0165, 1.018), (.0165, 1.060), (.012, 1.064)], 10, 'Brass', .5), rod([(.012, 1.004), (.038, 1.004), (.041, 1.0065), (.041, 1.0105), (.038, 1.013), (.012, 1.013)], 16, 'Steel@black', .82), band(.900, 1.004, .0175, 'Steel@black', .88)]
    o += [band(y, y + .012, .0188, 'Brass', .88) for y in (.900, .945, .990)] + [grip(.62, .88, .0168, 'Linen', 20, .9), grip(-.12, .12, .0165, 'LeatherDark', 18, .92), grip(-.52, -.32, .0165, 'LeatherDark', 15, .92), rod([(0, -.850), (.013, -.842), (.0175, -.815), (.0175, -.770), (.013, -.766)], 10, 'Steel@black', .9)]
    return o + tassel(.600, 'Cloth', .015, .055, 7)
@arm
def Bardiche(): # a long moon of an axe that is fastened at two places, with a gap for the hand behind it
    b = saber([(.800, -.004), (.860, -.032), (.980, -.056), (1.140, -.056), (1.280, -.046), (1.400, -.056), (1.500, -.092)], [.014, .034, .070, .094, .100, .090, .062, .001], .0075, -1, 'Iron', 24, 'Steel', .30)
    return [pole(-.74, 1.235, 'WoodOak', .0152, .0170), b, block(1.165, -.034, (.017, .080, .056), 'Iron', bevel=.003), band(1.110, 1.220, .0225, 'Iron', .95, 8), band(.780, .835, .0205, 'Iron', .95, 8), *[disc(.0075, .022, 'Iron', 10, (0, y, z)) for y, z in ()], *[rivet((s * .0150, y, 0), (s, 0, 0), .006, 'Steel') for y in () for s in (1, -1)], *[rivet((s * .0070, y, -.105), (s, 0, 0), .0085, 'Brass') for y in (1.00, 1.09, 1.18, 1.27) for s in (1, -1)],
            grip(-.10, .10), grip(-.50, -.34), spiral(.20, .74, .0150, 6, .0034, 'LeatherDark'), rod([(0, -.815), (.0165, -.770), (.0180, -.735), (.013, -.73)], 6, 'Iron', 1, 10), rod([(.017, 1.225), (.019, 1.235), (.010, 1.252), (0, 1.254)], 10, 'Iron')]
@arm
def Trident(): # of the sea: three barbed points of bronze that grow out of a shell
    o = [pole(-.78, 1.12, 'WoodOld'), rod([(.0155, .985), (.020, .990), (.020, 1.005), (.0165, 1.012), (.0170, 1.08), (.0260, 1.105), (.0280, 1.125), (.0170, 1.150), (.0100, 1.165)], 12, 'Bronze')]
    def tip(y, z, l): return [plate([(y, z - .0060), (y - .022, z - .0290), (y + l * .45, z - .0130), (y + l, z), (y + l * .45, z + .0130), (y - .022, z + .0290), (y, z + .0060)], .011, 'Bronze', .0042)]
    o += [tube(curve([(0, 1.115, s * .012), (0, 1.140, s * .055), (0, 1.185, s * .092), (0, 1.260, s * .100), (0, 1.400, s * .098)], 4), [.0125] * 6 + [.0115, .011, .0105, .010, .0095, .009, .0085, .0082, .008, .0078, .0076], 8, 'Bronze') for s in (1, -1)] + [tube([(0, 1.13, 0), (0, 1.30, 0), (0, 1.455, 0)], [.0140, .0105, .0085], 8, 'Bronze')] + [q for y, z, l in ((1.450, 0, .110), (1.392, .098, .095), (1.392, -.098, .095)) for q in tip(y, z, l)]
    o += [spike((0, 1.170, s * .083), (0, -.55, s), .0085, .045, 'Bronze', 5) for s in (1, -1)]
    return o + [grip(-.10, .10, mat='Scales@greenish'), grip(-.50, -.34, mat='Scales@greenish'), spiral(.55, .97, .0150, 7, .0034, 'Rope'), rod([(0, -.830), (.012, -.805), (.0185, -.780), (.0185, -.750), (.013, -.745)], 10, 'Bronze')]
@arm
def Lance(): # for riders: thick before its bell, thin at its point, striped
    n = 34; k = np.linspace(0, 1, n); s = 12; V = []; F = []; R = .0430 + (.0105 - .0430) * k ** .85; Y = .150 + (1.490 - .150) * k
    for i in range(n): V += [(R[i] * math.sin((j - i) / s * math.tau), Y[i], R[i] * math.cos((j - i) / s * math.tau)) for j in range(s)]
    F = [(i * s + j, (i + 1) * s + j, (i + 1) * s + (j + 1) % s, i * s + (j + 1) % s) for i in range(n - 1) for j in range(s)] + [tuple(range(s)), tuple(range(n * s - 1, (n - 1) * s - 1, -1))]; o = new('cone', V, F, 'WoodPainted@crimson'); o.data.materials.append(globals()['mat']('WoodPale'))
    for i, p in enumerate(o.data.polygons):
        if i < (n - 1) * s: a, b = divmod(i, s); p.material_index = int(b < s / 2)
    clean(o, 'y', 50)
    return [o, rod([(.013, .060), (.030, .062), (.070, .076), (.108, .112), (.112, .116), (.109, .121), (.076, .098), (.050, .100), (.052, .125), (.049, .170), (.030, .173)], 22, 'Steel', 1, 35), rod([(.108, .108), (.1155, .110), (.1155, .118), (.108, .122)], 22, 'Brass'), rod([(0, -.700), (.018, -.694), (.031, -.670), (.031, -.640), (.024, -.560), (.0160, -.500), (.0150, -.470), (.0150, .070)], 12, 'WoodRed'), grip(-.075, .058), grip(-.480, -.350), band(-.500, -.482, .0190, 'Brass'),
            rod([(.0105, 1.460), (.0145, 1.465), (.0150, 1.480), (.0125, 1.490), (.0120, 1.510)], 8, 'Steel', 1, 15), spike((0, 1.505, 0), (0, 1, 0), .0150, .095, 'Steel', 4), *[rivet((.078 * math.sin(a), .0825, .078 * math.cos(a)), (math.sin(a) * .4, -1, math.cos(a) * .4), .0055, 'Brass') for a in np.linspace(0, math.tau, 8, False)]]
@arm
def DragonSlayingSpear(): # wings of iron for its guard, claws of a dragon beside a blade with a burning vein
    b = leafblade([(1.115, .020, .0105), (1.150, .024, .0110), (1.200, .043, .0110), (1.250, .052, .0100), (1.330, .046, .0090), (1.430, .031, .0075), (1.530, .013, .0055), (1.600, .0004, .0004)], 'Steel'); o = [pole(-.76, 1.12, 'WoodDark'), b]; o += zigzag([(1.150, 0), (1.230, .0085), (1.300, -.0075), (1.370, .0055), (1.460, 0)], .0062, .0118, 'Glow@fire')
    w = shard([(1.080, .008), (1.135, .040), (1.205, .092), (1.235, .165), (1.165, .150), (1.120, .185), (1.085, .128), (1.035, .140), (1.030, .080), (.985, .068), (1.020, .008)], (1.090, .070), (.0085, .0070, .0008), .70, 'Steel@black', 'Steel@crimson'); o += [w, flip(w)]
    for s in (1, -1): o += [tube(curve([(0, 1.150, s * .016), (0, 1.215, s * .062), (0, 1.290, s * .074), (0, 1.350, s * .056)], 4), list(np.linspace(.0155, .0015, 13)), 7, 'Horn', angle=25)]
    o += [rod([(.0160, .930), (.0215, .936), (.0215, .950), (.0190, .955), (.0215, 1.04), (.0300, 1.090), (.0280, 1.120), (.0150, 1.150)], 8, 'Steel@black', 1, 15), *[band(y, y + .010, .0245, 'Steel@crimson', 1, 8) for y in (.965, .990)]]
    return o + [spiral(.18, .92, .0142, 7, .0052, 'Scales@crimson', sides=6), grip(-.10, .11, mat='Scales@crimson'), grip(-.50, -.34, mat='Scales@crimson'), spike((0, -.755, 0), (0, -1, 0), .0185, .085, 'Horn', 6), band(-.765, -.735, .0200, 'Steel@black', 1, 8)]
@arm
def SoulPiercer(): # two threads of steel wind around a caught soul and end in one needle
    n = 26; o = [pole(-.76, 1.02, 'WoodDark')]
    for h in (0, 180): k = np.linspace(0, 1, n); r = .006 + .044 * np.sin(np.pi * k ** .72) ** 1.0 * (1 - .25 * k); a = k * 1.5 * math.tau + math.radians(h); o.append(tube([(r[i] * math.sin(a[i]), 1.030 + .385 * k[i], r[i] * math.cos(a[i])) for i in range(n)], [.0090 - .0040 * q for q in k], 5, 'Steel@violet', angle=10))
    o += [rod([(0, 1.090), (.012, 1.120), (.0190, 1.165), (.0150, 1.220), (.0070, 1.290), (.0035, 1.370), (0, 1.400)], 8, 'Glow@moon', 1, 10), rod([(0, 1.030), (.0050, 1.032), (.0045, 1.110), (0, 1.112)], 6, 'Steel@silvery'), leafblade([(1.385, .0060, .0060), (1.400, .0105, .0100), (1.425, .0115, .0090), (1.500, .0065, .0055), (1.600, .0004, .0004)], 'Steel@silvery'), rod([(.0155, .900), (.0200, .906), (.0200, .920), (.0170, .926), (.0185, 1.000), (.0260, 1.015), (.0220, 1.030), (.010, 1.045), (0, 1.046)], 8, 'Steel@black', 1, 12)]
    for a in np.linspace(0, math.tau, 4, False): o.append(tube([(q * math.sin(a), y, q * math.cos(a)) for q, y in ((.018, 1.005), (.046, 1.000), (.064, 1.030), (.067, 1.075))], [.0080, .0072, .0050, .0010], 5, 'Steel@black', angle=20))
    return o + [spiral(.30, .88, .0148, 4.5, .0036, 'Silver'), spiral(.30, .88, .0148, 4.5, .0036, 'Silver', 180), grip(-.10, .10), grip(-.50, -.34), gem((0, -.735, 0), (0, -1, 0), .0165, .085, 'CrystalClear@moon', 6), band(-.760, -.735, .0185, 'Steel@black')]
@arm
def MagicInfusedJavelin(): # its point is a crystal, its flight three splinters; a line of light runs around it
    o = [haft([(-.58, 0), (0, 0), (.72, 0)], [.0100, .0128, .0125], 1, 'WoodPale'), gem((0, .725, 0), (0, 1, 0), .0310, .275, 'CrystalClear@arcane', 6, .42, .62), rod([(.0125, .640), (.0165, .645), (.0165, .655), (.0145, .660), (.0190, .720), (.0215, .745), (.0150, .752)], 8, 'Silver', 1, 15)]
    for i in range(3): a = i * math.tau / 3; s, c = math.sin(a), math.cos(a); o += [gem((.012 * s, .722, .012 * c), (s * .55, 1, c * .55), .0095, .080, 'CrystalClear@arcane', 5), tube([(q * s, y, q * c) for q, y in ((.015, .700), (.036, .728), (.034, .770), (.026, .800))], [.0060, .0055, .0040, .0015], 5, 'Silver')]; f = plate([(-.560, .006), (-.605, .050), (-.500, .040), (-.400, .006)], .0060, 'CrystalClear@arcane', .0024); o.append(roll(f, math.degrees(a)))
    return o + [spiral(.10, .640, .0135, 4, .0032, 'Glow@glow', n=16), grip(-.070, .070, .0142, 'LeatherPale', 11), band(.070, .084, .0152, 'Silver'), band(-.084, -.070, .0152, 'Silver'), band(-.400, -.385, .0130, 'Silver'), rod([(0, -.625), (.0125, -.600), (.0125, -.580), (.009, -.572)], 6, 'Silver', 1, 12)]
@arm
def Pitchfork(): # from the hay: three long thin tines on a crooked pole
    P = lambda s: curve([(0, 1.075, s * .010), (0, 1.095, s * .070), (.006, 1.150, s * .102), (.016, 1.300, s * .108), (.002, 1.480, s * .100)], 4); o = [haft([(-.78, 0), (-.40, 0), (0, 0), (.45, .010), (.80, -.006), (1.05, 0)], [.0165, .0150, .0150, .0155, .0150, .0150], 1, 'WoodOld')]
    o += [tube(P(s), [.0098] * 9 + list(np.linspace(.0090, .0022, 8)), 7, 'IronRust') for s in (1, -1)] + [tube([(0, 1.05, 0), (.004, 1.150, 0), (.016, 1.300, 0), (.002, 1.500, 0)], [.0110, .0090, .0078, .0022], 7, 'IronRust'), rod([(.0165, .945), (.0190, .950), (.0180, 1.030), (.0135, 1.075), (0, 1.085)], 10, 'IronRust'), rivet((.0175, .985, 0), r=.0055), rivet((-.0175, .985, 0), (-1, 0, 0), .0055)]
    return o + [tube([(.0175 * math.cos(a), .60 + a / math.tau * .0085, .009 + .0175 * math.sin(a)) for a in np.linspace(0, math.tau * 6, 60)], .0044, 5, 'Rope'), spike((0, .30, .012), (.6, .7, .8), .0085, .022, 'WoodOld', 5), spike((0, -.22, -.008), (-.5, .7, -.8), .0085, .020, 'WoodOld', 5)]
@arm
def Scythe(): # a blade as long as an arm across the end of a bent pole
    b = saber([(1.165, .016), (1.225, -.060), (1.235, -.200), (1.180, -.380), (1.040, -.580)], [.040, .078, .082, .074, .058, .034, .001], .0052, -1, 'Steel@black', 24, 'Steel', .32); rib = tube([(0, p[0], p[1]) for p in spread([(1.165, .016), (1.225, -.060), (1.235, -.200), (1.180, -.380), (1.055, -.560)], 16)], list(np.linspace(.0085, .0030, 16)), 6, 'Steel@black')
    o = [haft([(-.78, .070), (-.60, .022), (-.42, 0), (0, 0), (.40, .010), (.80, .050), (1.05, .045), (1.21, .006)], [.0160, .0155, .0150, .0150, .0155, .0165, .0170, .0165], 1, 'WoodOld'), b, rib, band(1.130, 1.165, .0215, 'Iron')]; place(o[-1], (0, 0, .020)); o.append(place(band(1.180, 1.215, .0205, 'Iron'), (0, 0, .008)))
    for y, z in ((.200, .002),): o += [tube([(0, y, z - .010), (0, y + .012, z - .070), (0, y + .012, z - .125)], [.0110, .0125, .0140], 8, 'WoodPale'), place(band(y - .016, y + .016, .0190, 'Iron'), (0, 0, z))]
    return o + [grip(-.11, .11), grip(-.50, -.34), spiral(.93, 1.12, .0185, 5, .0036, 'Rope')][:-1] + [place(band(-.785, -.755, .0185, 'Iron'), (0, 0, .066))]

# ---- Staves ------------------------------------------------------------------------------------------------------------
def tongue(at, long, r, lean=(0, 0), mat='Glow@fire', sides=5, n=7):
    """A flame: thick low down, its tip bent; lean: how far (x, z) the tip is to the side."""
    k = np.linspace(0, 1, n); return tube([(at[0] + lean[0] * q ** 1.6 + .10 * long * math.sin(q * 5 + at[0] * 90), at[1] + long * q, at[2] + lean[1] * q ** 1.6 + .10 * long * math.sin(q * 5 + 1 + at[2] * 90)) for q in k], [max(.0006, r * (1 - q) ** .8 * (.55 + 1.5 * q if q < .3 else 1)) for q in k], sides, mat, angle=12)
def root(points, r0, r1, mat='BarkOak', sides=7, steps=4): P = curve([Vector(p) for p in points], steps); return tube(P, [r0 + (r1 - r0) * i / (len(P) - 1) for i in range(len(P))], sides, mat, angle=45)
@arm
def WoodenStaff(): # a stick as it grew, with a curl at its head
    a = np.linspace(-1.35, 4.5, 15); curl = [(.845 + (.068 - .0026 * i) * math.sin(q), -.012 - (.068 - .0026 * i) * math.cos(q) * 1.0) for i, q in enumerate(a)]
    o = [haft([(-.75, .010), (-.36, 0), (0, 0), (.25, .004), (.45, .020), (.60, .008), (.70, -.012), (.755, -.024)][:-1] + [(p[0], p[1] + .0) for p in curl[::2]], [.0125, .0142, .0142, .0150, .0165, .0175, .0190, .0185, .0170, .0150, .0125, .0080], 1, 'BarkOak', 9, 4)]
    for y, z, d in ((.46, .020, (.5, .7, .9)), (.33, .006, (-.8, .5, -.5)), (.62, .004, (.3, .6, 1)), (-.18, 0, (.7, -.3, .5)), (-.55, .004, (-.4, .5, -.8))): o.append(spike((0, y, z), d, .0125, .030 if y > 0 else .021, 'BarkOak', 6))
    return o + [grip(-.085, .085, .0166, 'Leather', 9), *[tube([(.0195 * math.cos(q), .575 + q / math.tau * .0075, .010 + .0205 * math.sin(q)) for q in np.linspace(0, math.tau * 5, 45)], .0036, 5, 'Rope')], ribbon([(.585, .032), (.540, .046), (.490, .042)], .010, 'Leather'), ball(.0095, (0, .482, .042), 'WoodRed', 8), band(-.765, -.735, .0155, 'Iron')]
@arm
def Quarterstaff(): # the same at both ends: eight-sided oak, shod with iron
    o = [rod([(.0135, -.76), (.0142, -.42), (.0142, .06), (.0150, .40), (.0145, .92)], 8, 'WoodOak', 1, 5)]
    for y, s in ((-.80, 1), (.95, -1)): o.append(rod(sorted([(0, y), (.0150, y + s * .002), (.0200, y + s * .010), (.0200, y + s * .110), (.0150, y + s * .116)], key=lambda p: p[1]), 8, 'Iron', 1, 5)); o += [rod([(.016, y + s * q - .007), (.0225, y + s * q - .005), (.0225, y + s * q + .005), (.016, y + s * q + .007)], 8, 'Steel', 1, 5) for q in (.022, .098)]; o += [rivet((s2 * .0190, y + s * .060, 0), (s2, 0, 0), .0055, 'Steel') for s2 in (1, -1)]
    return o + [grip(-.46, -.26, .0168, 'LeatherDark', 14), grip(-.10, .10, .0168, 'LeatherDark', 14), grip(.42, .58, .0168, 'LeatherDark', 12), *[band(y, y + .010, .0178, 'Brass', 1, 8) for y in (.215, .295)]]
@arm
def ArcaneStaff(): # two moons of gold hold a stone of light, a tilted ring runs around it
    c = .800; o = [rod([(.0125, -.72), (.0140, -.36), (.0140, .10), (.0145, .60)], 12, 'WoodDark'), rod([(0, .672), (.0100, .682), (.0125, .666), (.0230, .640), (.0230, .630), (.0165, .618), (.0165, .575), (.0215, .568), (.0215, .558), (.013, .550)][::-1], 12, 'Gold')]
    m = saber([(.655, -.006), (.690, -.062), (.775, -.096), (.870, -.078), (.945, -.018)], [.010, .022, .030, .022, .001], .0060, 1, 'Gold', 16, None, .4); o += [m, flip(m)]
    o += [rod([(0, c - .062), (.030, c - .010), (.030, c + .010), (0, c + .062)], 6, 'Glow@glow', 1, 3), rod([(.0060, .672), (.0080, .720), (.0150, .742), (.0130, .750), (0, .745)], 6, 'Gold', 1, 15)]; R = tube([(.058 * math.cos(a), 0, .058 * math.sin(a)) for a in np.linspace(0, math.tau, 24, False)], .0032, 6, 'Silver', closed=True); R.data.transform(Matrix.Translation((0, c, 0)) @ Matrix.Rotation(math.radians(24), 4, 'X')); o.append(R)
    for s in (1, -1): a = math.radians(24); o += [tube([(0, c + s * .055 * -math.sin(a) * -1, s * .055 * math.cos(a)), (0, c + s * .022, s * .078)], .0030, 5, 'Silver'), tube([(s * .056, c, 0), (s * .024, c, 0)], .0024, 5, 'Silver')]
    return o + [spiral(.10, .55, .0142, 2.5, .0032, 'Gold'), spiral(.10, .55, .0142, 2.5, .0032, 'Gold', 180), grip(-.090, .090, .0162, 'Cloth@violet', 13), grip(-.45, -.27, .0162, 'Cloth@violet', 13), *[band(y, y + .010, .0178, 'Gold') for y in (-.460, -.270, -.100, .090)], rod([(0, -.775), (.0090, -.760), (.0175, -.735), (.0175, -.715), (.013, -.705)], 8, 'Gold', 1, 15), *[stroke((y, -.0065), (y + .013, .0065), .0040, .0160, 'Glow@glow') for y in (.19, .28, .37, .46)]]
@arm
def CrystalStaff(): # crystals break out of the wood and stand together in a crown
    v = 'CrystalClear@violet'; p = 'CrystalClear'; o = [haft([(-.73, 0), (-.36, 0), (0, 0), (.35, .006), (.72, 0)], [.0130, .0142, .0142, .0160, .0230], 1, 'WoodOld', 9), gem((0, .700, 0), (.03, 1, -.03), .0330, .250, v, 6, .75, .26)]
    for i, (a, l, r, t) in enumerate(((.3, .150, .0200, .42), (1.45, .120, .0165, .62), (2.5, .165, .0190, .38), (3.6, .110, .0175, .66), (4.6, .145, .0180, .46), (5.6, .105, .0150, .70))): o.append(gem((.012 * math.sin(a), .690, .012 * math.cos(a)), (math.sin(a) * t, 1, math.cos(a) * t), r, l, p if i % 2 else v, 6, .7))
    for y, a, l in ((.655, .9, .060), (.640, 3.2, .070), (.560, 5.2, .048), (.470, 2.0, .040), (.380, 4.2, .032), (.250, .5, .026)): o.append(gem((.010 * math.sin(a), y, .010 * math.cos(a) + .003), (math.sin(a), .75, math.cos(a)), .0095, l, v if y > .45 else p, 5, .8))
    return o + [tube([(.027 * math.sin(a), .672 + .008 * math.sin(3 * a), .027 * math.cos(a)) for a in np.linspace(0, math.tau, 18, False)], .0062, 6, 'Silver', closed=True), grip(-.090, .090, .0166, 'LeatherPale', 13), grip(-.45, -.27, .0166, 'LeatherPale', 13), gem((0, -.720, 0), (0, -1, 0), .0150, .080, v), band(-.745, -.715, .0175, 'Silver')]
@arm
def FireStaff(): # an iron basket with embers in it, and it burns
    o = [haft([(-.72, 0), (0, 0), (.62, 0)], [.0135, .0142, .0150], 1, 'WoodDark'), rod([(.0150, .560), (.0200, .566), (.0200, .600), (.0160, .606), (.0230, .640), (.0400, .668), (.0430, .680), (.0360, .684), (0, .680)], 10, 'Iron', 1, 15), rod([(0, .672), (.034, .682), (.040, .712), (.030, .742), (0, .752)], 9, 'Ember', 1, 12)]
    for i in range(6): a = i * math.tau / 6; s, c = math.sin(a), math.cos(a); o.append(tube([(q * s, y, q * c) for q, y in ((.034, .668), (.058, .700), (.066, .745), (.058, .795), (.066, .835))], [.0070, .0068, .0060, .0048, .0010], 5, 'Iron', angle=15))
    o.append(tube([(.0635 * math.sin(a), .742, .0635 * math.cos(a)) for a in np.linspace(0, math.tau, 18, False)], .0045, 5, 'Iron', closed=True))
    o += [tongue((0, .728, 0), .220, .030, (.0, -.030)), tongue((0, .720, .020), .150, .021, (.006, .034)), tongue((.004, .715, -.024), .135, .020, (-.004, -.040)), tongue((.022, .715, 0), .120, .017, (.026, .004)), tongue((-.022, .715, .004), .135, .017, (-.024, .006))]
    return o + [spiral(.12, .55, .0135, 3.5, .0050, 'Ember', tip=1.2), grip(-.090, .090, .0166, 'LeatherDark', 13), grip(-.45, -.27, .0166, 'LeatherDark', 13), band(.092, .106, .0185, 'Iron'), rod([(0, -.780), (.0165, -.735), (.0180, -.710), (.013, -.700)], 6, 'Iron', 1, 10)]
@arm
def IceStaff(): # a snowflake as large as a hand, icicles below it
    ice = 'CrystalClear@frost'; c = .830; o = [haft([(-.72, 0), (0, 0), (.70, 0)], [.0135, .0142, .0165], 1, 'WoodPale'), rod([(0, c - .036), (.030, c - .018), (.030, c + .018), (0, c + .036)], 6, 'Glow@frost', 1, 3)]
    for i in range(6):
        a = i * math.tau / 6; d = np.array((math.cos(a), math.sin(a))); e = np.array((-d[1], d[0])); P = lambda u, v=0.: tuple(np.array((c, 0)) + d * u + e * v); o.append(plate([P(.014, -.0080), P(.060, -.0075), P(.092, -.0115), P(.120), P(.092, .0115), P(.060, .0075), P(.014, .0080)], .016, ice, .0060))
        for u, l in ((.046, .030), (.072, .024)):
            for s in (1, -1): o.append(plate([P(u - .006, 0), P(u + l * .62 - .004, s * l * .82), P(u + l * .95, s * l), P(u + l * .60 + .008, s * l * .60), P(u + .008, 0)], .011, ice, .0032))
    for a, r, l in ((.2, .017, .110), (1.3, .016, .070), (2.4, .017, .090), (3.4, .016, .125), (4.5, .017, .060), (5.5, .016, .095)): o.append(spike((r * math.sin(a), .690, r * math.cos(a)), (math.sin(a) * .22, -1, math.cos(a) * .22), .0100, l, ice, 5, .012))
    o += [rod([(.0150, .655), (.0240, .675), (.0280, .700), (.0210, .722), (.0110, .735), (0, .737)], 7, ice, 1, 5), spiral(.12, .60, .0135, 2.5, .0062, ice, tip=1.5, sides=4)]
    return o + [grip(-.090, .090, .0166, 'Cloth@blued', 13), grip(-.45, -.27, .0166, 'Cloth@blued', 13), *[band(y, y + .010, .0180, 'Silver') for y in (-.460, -.270, -.100, .090)], gem((0, -.700, 0), (0, -1, 0), .0165, .095, ice)]
@arm
def EarthStaff(): # roots hold a boulder; there is moss on it, and a vein of green stone
    st = rock((.150, .160, .150), 5, 260, 'StoneRough', .7); st.data.transform(Matrix.Rotation(-math.pi / 2, 4, 'X')); q = co(st); q -= (q.max(0) + q.min(0)) / 2; put(st, q + np.array((0, .830, 0))); grain_uv(st, 'y'); soften(st, 14)
    o = [haft([(-.74, .006), (-.36, 0), (0, 0), (.30, -.006), (.50, .006), (.70, 0)], [.0135, .0142, .0142, .0170, .0200, .0260], 1, 'BarkOak', 9), st]
    for i in range(5): a = i * math.tau / 5 + .3; f = lambda r, y, t=0.: (r * math.sin(a + t), y, r * math.cos(a + t)); o.append(root([f(.014, .62), f(.040, .715), f(.079, .785, .12), f(.083, .850, .30), f(.055, .905 + .012 * (i % 2), .55)], .0150, .0035))
    for a, y, l in ((.62, .855, .075), (.95, .815, .055), (3.45, .860, .070), (3.75, .820, .050), (5.0, .845, .062)): o.append(gem((.060 * math.sin(a), y, .060 * math.cos(a)), (math.sin(a), .45, math.cos(a)), .0165, l, 'CrystalClear@greenish', 5, .9))
    o += [lump([egg((x, y, z), s) for x, y, z, s in ((0, .902, 0, (.098, .026, .090)), (.030, .890, .025, (.060, .030, .050)), (-.032, .888, -.020, (.055, .030, .055)))], (), .006, 260, 'Moss', 40), root([(0, .20, .004), (.022, .30, .010), (.006, .40, .024), (-.020, .50, .010), (0, .60, -.018)], .0050, .0080), root([(0, .62, .010), (-.030, .565, .030), (-.028, .510, .046)], .0090, .0020), root([(0, .60, -.010), (.026, .555, -.030), (.022, .490, -.040)], .0085, .0020)]
    return o + [grip(-.090, .090, .0168, 'Leather', 12), grip(-.45, -.27, .0168, 'Leather', 12), root([(0, -.700, .005), (.010, -.750, .016), (.014, -.785, .030)], .0110, .0025), root([(0, -.700, .005), (-.012, -.750, -.006), (-.020, -.780, -.018)], .0105, .0025), leaf((0, .908, .010), (.4, 1, .5), .042, .020), leaf((0, .908, .010), (-.5, 1, .2), .034, .018)]
@arm
def StaffOfNecromancy(): # a dead man's head on his own spine, ribs around it
    y = .845; sk = lump([egg((0, y + .010, .012), (.096, .098, .118)), egg((0, y - .022, -.030), (.074, .062, .062)), egg((0, y - .046, -.034), (.050, .040, .050)), egg((.028, y - .012, -.030), (.032, .026, .046)), egg((-.028, y - .012, -.030), (.032, .026, .046))], [egg((s * .0205, y - .004, -.060), (.028, .026, .040)) for s in (1, -1)] + [egg((0, y - .027, -.064), (.012, .018, .024))], .0038, 1000, 'Bone', 32)
    o = [haft([(-.72, 0), (0, 0), (.60, 0)], [.0135, .0142, .0150], 1, 'WoodDark'), sk] + [ball(.0098, (s * .0205, y - .003, -.043), 'Glow@death', 8) for s in (1, -1)] + [block(y - .070, -.040, (.0066, .0150, .0070), 'Bone', x, .0015) for x in (-.0165, -.0082, 0, .0082, .0165)]
    for i in range(6): h = .600 + .0290 * i; o += [rod([(.0100, h), (.0185, h + .004), (.0165, h + .012), (.0185, h + .020), (.0100, h + .024)], 8, 'Bone', 1, 20), spike((0, h + .012, .014), (0, -.35, 1), .0070, .026, 'Bone', 4)]
    for h, l in ((.640, 1.), (.690, 1.12), (.735, 1.0)):
        for s in (1, -1): P = curve([(s * .012, h, .008), (s * .052 * l, h + .012, .010), (s * .070 * l, h + .042, -.034), (s * .038 * l, h + .064, -.076)], 4); o.append(tube(P, list(np.linspace(.0066, .0022, len(P))), 6, 'Bone', angle=40))
    return o + [band(.575, .600, .0190, 'Steel@black', 1, 8), grip(-.090, .090, .0166, 'Cloth@black', 13), grip(-.45, -.27, .0166, 'Cloth@black', 13), *zigzag([(.20, .004), (.27, -.005), (.33, .005), (.41, -.004), (.50, .002)], .0040, .0162, 'Glow@death'), ribbon([(.590, .018), (.540, .034), (.480, .026), (.410, .040)], .030, 'Cloth@black'), spike((0, -.700, 0), (0, -1, 0), .0170, .100, 'Bone', 6), band(-.722, -.695, .0190, 'Steel@black', 1, 8)]
@arm
def StaffOfLife(): # two young stems that grew together; between them opens a bud
    n = 34; k = np.linspace(0, 1, n); o = [haft([(-.75, .004), (-.36, 0), (0, 0), (.16, 0)], [.0110, .0142, .0142, .0120], 1, 'WoodPale', 9)]
    for h in (0, 180): r = .0095 + .058 * smooth(k, .55, .82) * (1 - .82 * smooth(k, .84, 1.)); a = math.radians(h) + math.tau * 1.75 * np.clip(k / .60, 0, 1) + .25; o.append(tube([(r[i] * math.sin(a[i]) * (1 if k[i] < .5 else 1), .06 + .885 * k[i], r[i] * math.cos(a[i])) for i in range(n)], list(np.interp(k, [0, .5, 1], [.0125, .0120, .0045])), 7, 'WoodPale', angle=50))
    b = .800; o += [root([(0, .580, 0), (0, .680, .003), (0, .765, 0)], .0085, .0055, 'WoodPale'), ball(.0215, (0, b, 0), 'Glow@holy', 8, 1.5, 5)]
    for i in range(6): a = i * math.tau / 6; s, c = math.sin(a), math.cos(a); o.append(leaf((.006 * s, .762, .006 * c), (s * .62, 1, c * .62), .072, .034, 'Cloth', (-s, .5, -c), .5))
    up = np.array((0., 1., 0.))
    for i, (t, h, l) in enumerate(((.60, 0, .055), (.68, 180, .058), (.74, 0, .068), (.76, 180, .064), (.82, 0, .070), (.84, 180, .072), (.90, 0, .066), (.92, 180, .066), (.97, 0, .058), (.98, 180, .060), (.99, 0, .050), (.99, 180, .050), (.30, 0, .046), (.40, 180, .050), (.22, 180, .040), (.50, 0, .046))):
        r = .0095 + .058 * float(smooth(np.array(t), .55, .82)) * (1 - .82 * float(smooth(np.array(t), .84, 1.))); a = math.radians(h) + math.tau * 1.75 * min(1, t / .60) + .25; d = np.array((math.sin(a), 0, math.cos(a))); q = np.array((d[2], 0, -d[0])) * (1 if i % 4 < 2 else -1); o.append(leaf(tuple(d * r * 1.02 + up * (.06 + .885 * t)), tuple(d * .8 + q * .7 + up * rnd(.1, .9)), l * 1.3, l * .78, 'Cloth@greenish', tuple(d * -.3 + up), .35))
    return o + [grip(-.090, .070, .0168, 'LeatherPale', 11), root([(0, -.300, .010), (.0165, -.265, .004), (0, -.215, -.017), (-.017, -.165, 0), (0, -.11, .015)], .0040, .0034, 'Cloth@greenish', 5), leaf((.016, -.262, .004), (.8, .5, .2), .034, .019), leaf((-.016, -.165, 0), (-.8, .5, .2), .034, .019), root([(0, -.72, .004), (.014, -.765, .012)], .0085, .0020, 'WoodPale'), root([(0, -.72, .004), (-.010, -.770, -.008)], .0085, .0020, 'WoodPale')]
@arm
def StaffOfTime(): # an hourglass that hangs in a wheel of clockwork
    c = .810; w = gear(c, 0, .134, .097, 14, .017, .016); o = [w, haft([(-.72, 0), (0, 0), (.66, 0)], [.0135, .0142, .0150], 1, 'WoodRed'), tube([(0, .690, 0), (0, .730, 0)], .0085, 8, 'Brass'), rod([(.0145, .600), (.0205, .606), (.0205, .622), (.0170, .630), (.0230, .670), (.0230, .690), (.0120, .702), (0, .706)], 10, 'Brass', 1, 20)]
    o += [tube([(s * .0095, c + .101 * math.cos(a), .101 * math.sin(a)) for a in np.linspace(0, math.tau, 28, False)], .0040, 5, 'Gold', closed=True) for s in (1, -1)] + [stroke((c + .104 * math.cos(a), .104 * math.sin(a)), (c + .092 * math.cos(a), .092 * math.sin(a)), .0060, .0115, 'Steel@black') for a in np.linspace(0, math.tau, 12, False)]
    g = [(0, -.064), (.030, -.062), (.037, -.048), (.034, -.030), (.018, -.010), (.0062, 0), (.018, .010), (.034, .030), (.037, .048), (.030, .062), (0, .064)]; o += [rod([(r, c + y) for r, y in g], 12, 'Glass', 1, 40), rod([(0, c - .0595), (.026, c - .058), (.031, c - .046), (.022, c - .032), (0, c - .022)], 10, 'Glow@star', 1, 20), rod([(0, c + .006), (.012, c + .013), (.021, c + .024), (0, c + .026)], 10, 'Glow@star', 1, 20)]
    for s in (1, -1): o += [rod(sorted([(0, c + s * .062), (.044, c + s * .062), (.046, c + s * .066), (.046, c + s * .074), (.030, c + s * .080), (.010, c + s * .098), (0, c + s * .099)], key=lambda p: p[1]), 12, 'Gold', 1, 20)]
    o += [tube([(.040 * math.sin(a), c - .066, .040 * math.cos(a)), (.040 * math.sin(a), c + .066, .040 * math.cos(a))], .0036, 6, 'Gold') for a in np.linspace(0, math.tau, 4, False) + .785]
    y = .535; o += [gear(y, .020, .036, .006, 9, .010, .034, 'Steel'), disc(.0090, .042, 'Brass', 10, (0, y, .020), .002)]
    return o + [grip(-.090, .090, .0166, 'LeatherDark', 13), grip(-.45, -.27, .0166, 'LeatherDark', 13), *[band(q, q + .010, .0180, 'Brass') for q in (-.460, -.270, -.100, .090, .30, .32)], rod([(0, -.780), (.0100, -.770), (.0060, -.755), (.0180, -.735), (.0180, -.705), (.013, -.700)], 10, 'Brass', 1, 20)]
@arm
def StaffOfTheNinthTower(): # a tower of white stone with a light in its windows, nine rings below it
    o = [rod([(.0130, -.72), (.0140, -.36), (.0140, .10), (.0140, .62)], 8, 'MarbleDark', 1, 10), rod([(.0140, .590), (.0190, .600), (.0300, .650), (.0420, .668), (.0420, .680), (.0330, .684), (.0290, .800), (.0300, .806), (.0400, .820), (.0400, .834), (0, .834)], 12, 'StonePale', 1, 15)]
    o += [roll(place(block(0, 0, (.0135, .018, .0095), 'StonePale', bevel=.0015), (0, .842, .0350)), i * 45) for i in range(8)] + [rod([(.0225, .830), (.0215, .872), (.0265, .878), (0, .878)], 10, 'StonePale', 1, 15), rod([(0, .876), (.0310, .876), (.0290, .884), (.0120, .925), (0, .950)], 10, 'Cloth@blued', 1, 12)]
    for i in range(4): a = i * math.tau / 4 + .785; s, c = math.sin(a), math.cos(a); o += [rod([(.004, .655), (.0110, .690), (.0110, .752), (.0140, .758), (.0140, .764), (0, .764)], 8, 'StonePale', 1, 15, (.0390 * s, 0, .0390 * c)), rod([(0, .762), (.0155, .762), (0, .800)], 8, 'Cloth@blued', 1, 12, (.0390 * s, 0, .0390 * c))]
    for y, h, r in ((.700, .018, .0322), (.755, .018, .0305), (.846, .015, .0215)): o += [roll(place(block(0, 0, (.0085, h, .0060), 'Glow@glow', bevel=.001), (0, y + h / 2, r)), i * 90) for i in range(4)]
    for i in range(9): y = .555 - i * .046; q = .0245 - .0008 * i; o.append(rod([(.0125, y - .0055), (q, y - .0040), (q, y + .0040), (.0125, y + .0055)], 14, 'Gold' if i else 'Glow@glow', 1, 30))
    return o + [grip(-.090, .090, .0164, 'Cloth@blued', 13), grip(-.45, -.27, .0164, 'Cloth@blued', 13), band(.092, .106, .0180, 'Gold'), band(-.106, -.092, .0180, 'Gold'), rod([(0, -.785), (.0190, -.760), (.0190, -.735), (.0240, -.728), (.0240, -.712), (.0125, -.705)], 8, 'StonePale', 1, 12)]
@arm
def LightningStaff(): # a fork of copper with balls at its ends; the bolt stands between them
    o = [haft([(-.72, 0), (0, 0), (.64, 0)], [.0135, .0142, .0150], 1, 'WoodDark'), rod([(.0145, .590), (.0210, .596), (.0210, .640), (.0270, .652), (.0270, .668), (.0150, .682), (0, .684)], 10, 'Steel@black', 1, 15)]
    for s in (1, -1): o += [tube(curve([(0, .660, s * .010), (0, .690, s * .060), (0, .750, s * .088), (0, .840, s * .072), (0, .895, s * .078)], 4), [.0105] * 6 + list(np.linspace(.0102, .0062, 11)), 7, 'Copper'), ball(.0170, (0, .908, s * .079), 'Steel', 10), *[aim(lathe([(.009, -.0035), (.0165, -.0025), (.0165, .0025), (.009, .0035)], 10, mat='Copper'), (0, y, s * z), (0, 1, d * s)) for y, z, d in ((.745, .0868, .1), (.768, .0868, -.1), (.791, .083, -.2))]]
    o += zigzag([(.908, .079), (.862, .040), (.888, .016), (.800, -.018), (.832, -.040), (.908, -.079)], .0115, .0052, 'Glow@lightning') + zigzag([(.800, -.018), (.768, .016), (.752, -.010), (.678, .000)], .0100, .0048, 'Glow@lightning')
    return o + [spiral(.36, .585, .0158, 13, .0050, 'Copper', n=10), *[band(y, y + .012, .0225, 'Steel@black', 1, 8) for y in (.345, .585)], *zigzag([(.120, 0), (.165, -.0075), (.180, .0065), (.240, -.0065), (.255, .0070), (.325, 0)], .0045, .0156, 'Copper'), grip(-.090, .090, .0166, 'Leather', 13), grip(-.45, -.27, .0166, 'Leather', 13), band(.092, .106, .0185, 'Copper'), ball(.0190, (0, -.735, 0), 'Copper', 10), band(-.722, -.702, .0185, 'Steel@black', 1, 8)]
@arm
def DruidsStaff(): # antlers over a sickle moon, feathers, beads and ivy
    o = [haft([(-.75, .008), (-.36, 0), (0, 0), (.28, .008), (.50, -.006), (.690, 0)], [.0125, .0142, .0142, .0165, .0180, .0250], 1, 'BarkOak', 9), ball(.031, (0, .700, 0), 'BarkOak', 9, .9, 25)]
    for s in (1, -1):
        o.append(root([(0, .690, s * .012), (.004, .730, s * .070), (.010, .800, s * .118), (.004, .880, s * .118), (-.012, .945, s * .088)], .0125, .0030, 'Bone', 7))
        for a, b, r in (((.004, .738, s * .078), (.024, .800, s * .062), .0085), ((.009, .800, s * .117), (.016, .835, s * .165), .0080), ((.004, .868, s * .119), (.022, .925, s * .150), .0070), ((.002, .720, s * .055), (.010, .690, s * .098), .0070)): m = (Vector(a) + Vector(b)) / 2 + Vector((.004, -.010, 0)); o.append(root([a, m, b], r, .0018, 'Bone', 6, 3))
    o += [saber([(.868, -.044), (.812, -.052), (.772, 0), (.812, .052), (.868, .044)], [.001, .017, .026, .017, .001], .0055, 1, 'Silver', 13, None, .4), disc(.0120, .064, 'Glow@glow', 7, (0, .700, 0), .002), tube([(0, .715, 0), (0, .782, 0)], .0085, 6, 'BarkOak')]
    vine = curve([(.016, .16, 0), (0, .24, .024), (-.020, .32, .006), (0, .40, -.016), (.021, .48, 0), (0, .56, .022), (-.024, .63, 0), (0, .69, -.030)], 4); o.append(tube(vine, .0032, 5, 'Cloth@greenish'))
    for i in range(2, len(vine) - 1, 3): p = vine[i]; d = Vector((p.x, .012, p.z)).normalized(); o.append(leaf(tuple(p), tuple(d + Vector((0, .5 if i % 2 else -.4, 0))), .036, .026, 'Cloth@greenish', (0, 1, 0), .3))
    for z, x, l in ((.030, .012, .13), (.034, -.012, .11), (-.030, .010, .12)): o += [tube([(x, .660, z * .7), (x, .615, z * 1.1)], .0022, 5, 'Leather'), ball(.0080, (x, .612, z * 1.1), 'WoodRed' if x > 0 else 'Copper', 7), feather((x, .610, z * 1.1), (x * 4, -1, z * 3.), l, .030)]
    return o + [*[tube([(.0225 * math.cos(q), .640 + q / math.tau * .0065, .0225 * math.sin(q)) for q in np.linspace(0, math.tau * 4, 40)], .0032, 5, 'Rope')], grip(-.090, .090, .0168, 'FurBrown', 10), grip(-.45, -.27, .0168, 'Leather', 12), root([(0, -.70, .007), (.012, -.755, .018)], .0105, .0030), root([(0, -.70, .007), (-.012, -.760, -.004)], .0105, .0030)]
run()
