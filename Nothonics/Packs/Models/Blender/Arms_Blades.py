"""Swords, daggers and other blades, one model for each: bl.sh Arms_Blades.py [Name …]. Places are (y, z): y along the blade, z up; the edge is at -z."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ArmsKit import *

# ---- Tools of this set ---------------------------------------------------------------------------------------------------
BRIGHT = 'Silver'
SEC = {'two': [(0, 0), (.22, .74), (.5, 1), (.78, .74), (1, 0)], 'flat': [(0, 0), (.2, 1), (.8, 1), (1, 0)], 'spike': [(0, 0), (.5, 1), (1, 0)], 'one': [(0, .55), (.05, 1), (.34, 1), (.66, .92), (1, 0)], 'bar': [(0, .6), (.12, 1), (.88, 1), (1, .6)], 'thin': [(0, 0), (.09, .7), (.24, 1), (.76, 1), (.91, .7), (1, 0)]}
RIM = {'two': (0, 3), 'flat': (0, 2), 'spike': (), 'one': (3,), 'bar': (), 'thin': (0, 4)}
def steel(rows, sec='two', mat='Steel', edge=BRIGHT, groove=None, steps=1, name='blade'):
    """A blade between two lines: rows of (y of the back, z of the back, y of the edge, z of the edge, half the thickness). steps > 1: a soft line through them; a row given
    twice stays a corner. sec: 'two' edges, 'flat' with two, 'spike', 'one' edge, a 'bar' without. edge: the material of the ground facets.
    groove: (from, to: parts of the length; its middle and half its width, parts of the breadth; how deep; its material)."""
    L = np.array(rows, float)
    if steps > 1:
        out = []
        for i in range(len(L) - 1):
            a, b, c, d = L[max(i - 1, 0)], L[i], L[i + 1], L[min(i + 2, len(L) - 1)]
            if np.allclose(b, c): continue
            out += [.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for t in np.arange(steps) / steps]
        L = np.array(out + [L[-1]])
    P = [(s, k, 0) for s, k in SEC[sec]]; rims = [(SEC[sec][i][0], SEC[sec][i + 1][0]) for i in RIM[sec]]; gm = None
    if groove:
        g0, g1, mid, h, deep, gm = groove; k = lambda s: float(np.interp(s, *zip(*SEC[sec]))); P = sorted([p for p in P if abs(p[0] - mid) > h * 1.5] + [(mid + q * h * 1.5, k(mid + q * h * 1.5), 0) for q in (-1, 1)] + [(mid + q * h, k(mid), deep) for q in (-1, 1)])
    n = len(L); p = len(P); m = 2 * p; V = []; run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff((L[:, :2] + L[:, 2:4]) / 2, axis=0), axis=1))]); run /= run[-1]
    for i, (ya, za, yb, zb, t) in enumerate(L):
        t = min(t, .42 * math.hypot(ya - yb, za - zb) + .0002); on = groove and g0 <= run[i] <= g1; r = [(t * k * (1 - (d if on else 0)), ya + (yb - ya) * s, za + (zb - za) * s) for s, k, d in P]; V += r + [(-x, y, z) for x, y, z in r[::-1]]
    names = [mat, edge or mat] + ([gm or mat] if groove else []); F = []; M = []
    for i in range(n - 1):
        for j in range(m):
            F.append((i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j)); f = j if j < p - 1 else (m - 2 - j if p <= j < m - 1 else -1); a = 0
            if f >= 0:
                s = (P[f][0] + P[f + 1][0]) / 2; a = 1 if any(u < s < v for u, v in rims) else 0
                if groove and P[f][2] and P[f + 1][2] and g0 <= run[i] and run[i + 1] <= g1: a = 2
            M.append(a)
    F += [tuple(range(m))[::-1], tuple(range((n - 1) * m, n * m))]; M += [0, 0]; o = new(name, V, F); used = list(dict.fromkeys(names))
    for q in used: o.data.materials.append(globals()['mat'](q))
    for f, a in zip(o.data.polygons, M): f.material_index = used.index(names[a])
    return clean(o, 'y', 3.)
def way(points, up, low, t, steps=4, corner=False):
    """Rows along any line (y, z): up and low say how far the back and the edge lie from it."""
    C = np.array(curve([(0, *q) for q in points], steps))[:, 1:]; n = len(C); k = np.linspace(0, len(points) - 1, n); at = lambda v: np.interp(k, range(len(points)), [v] * len(points) if isinstance(v, (int, float)) else v); u, l, h = at(up), at(low), at(t); D = np.gradient(C, axis=0); D /= np.linalg.norm(D, axis=1)[:, None]; N = np.stack([-D[:, 1], D[:, 0]], 1)
    return [(*(C[i] + N[i] * u[i]), *(C[i] - N[i] * l[i]), h[i]) for i in range(n)]
def plate(outline, thick, mat='Steel', edge=.0, bevel=.0012, name='plate'):
    """The kit's plate, for outlines with hollows too: its faces need their normals before they are cut into triangles."""
    P = np.array(outline, float); n = len(P); P = P if sum(P[i - 1, 0] * P[i, 1] - P[i, 0] * P[i - 1, 1] for i in range(n)) > 0 else P[::-1]; bm = bmesh.new(); h = thick / 2; A = P - np.roll(P, 1, 0); B = np.roll(P, -1, 0) - P; A /= np.linalg.norm(A, axis=1)[:, None]; B /= np.linalg.norm(B, axis=1)[:, None]; N = np.stack([-A[:, 1] - B[:, 1], A[:, 0] + B[:, 0]], 1); N /= np.maximum(np.linalg.norm(N, axis=1), 1e-6)[:, None]
    r = [[bm.verts.new((x, *p)) for p in S] for x, S in (((h, P + N * edge), (0, P), (-h, P + N * edge)) if edge else ((h, P), (-h, P)))]; bm.faces.new(r[0][::-1]); bm.faces.new(r[-1])
    for a, b in zip(r, r[1:]):
        for i in range(n): bm.faces.new((a[i - 1], a[i], b[i], b[i - 1]))
    bm.normal_update(); bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4]); me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); me.materials.append(globals()['mat'](mat))
    if bevel and not edge: modify(o, 'BEVEL', width=bevel, segments=1, limit_method='ANGLE', angle_limit=.6)
    return clean(o, 'y', 26)
def rows_(line): return [(y, a, y, b, t) for y, a, b, t in line]
def bent(rows, start, r):
    """The same rows laid on a circle: from `start` on they turn upward around a middle that is r above."""
    out = []
    for ya, za, yb, zb, t in rows:
        q = []
        for y, z in ((ya, za), (yb, zb)): a = max(0, y - start) / r; q += [min(y, start) + (r - z) * math.sin(a), r - (r - z) * math.cos(a)]
        out.append((*q, t))
    return out
def fine(rows, n):
    """Rows at n even places between these."""
    L = np.array(rows, float); m = (L[:, 0] + L[:, 2]) / 2; y = np.unique(np.concatenate([np.linspace(m[0], m[-1], n), m])); return [tuple(np.interp(q, m, L[:, i]) for i in range(5)) for q in y]
def leaf(p, q, w, t=.003, mat='Steel', curl=0., edge=None, full=.3, root=.5, n=7, sec='two', groove=None):
    """A flame, feather, thorn or ray from p to q, w half its breadth; curl: how far its middle stands aside."""
    p, q = np.array(p, float), np.array(q, float); d = q - p; long = np.linalg.norm(d); d /= long; u = np.array([-d[1], d[0]]); out = []; C = []
    for k in np.linspace(0, 1, n): C.append(p + d * long * k + u * curl * math.sin(math.pi * k) ** 1.)
    for i, k in enumerate(np.linspace(0, 1, n)):
        e = C[min(i + 1, n - 1)] - C[max(i - 1, 0)]; e /= np.linalg.norm(e); v = np.array([-e[1], e[0]]); h = w * (root + (1 - root) * math.sin(math.pi / 2 * k / full) if k < full else math.cos(math.pi / 2 * (k - full) / (1 - full)) ** .8); h = max(h, .0003); out.append((*(C[i] + v * h), *(C[i] - v * h), t * (1 - .5 * k)))
    return steel(out, sec, mat, edge, groove)
def line(points, r, mat='Steel', sides=8, steps=4, x=0., flat=None):
    """A bar through these places; r: one, or one for each of them. flat: how thick it is along x beside that."""
    P = [(q[2] if len(q) > 2 else x, q[0], q[1]) for q in points]; R = [r] * len(P) if isinstance(r, (int, float)) else list(r); C = curve(P, steps) if steps > 1 else P; k = np.linspace(0, len(P) - 1, len(C)); o = tube(C, list(np.interp(k, range(len(P)), R)), sides, mat)
    if flat: c = co(o); c[:, 0] = x + (c[:, 0] - x) * flat; put(o, c)
    return o
def band(points, wide, thick=.003, mat='Steel', steps=4):
    """A strip of sheet metal through these places, so wide along x (one, or one for each)."""
    C = np.array([(0, *q) for q in points], float); W = [wide] * len(C) if isinstance(wide, (int, float)) else wide; C = np.array(curve(C, steps)); W = np.interp(np.linspace(0, len(W) - 1, len(C)), range(len(W)), W) / 2; V = []; n = len(C)
    for i in range(n):
        d = C[min(i + 1, n - 1)] - C[max(i - 1, 0)]; u = np.array([0, -d[2], d[1]]); u *= thick / 2 / np.linalg.norm(u); w = np.array([W[i], 0, 0]); V += [C[i] - w - u, C[i] + w - u, C[i] + w * .97 + u, C[i] - w * .97 + u]
    F = [(i * 4 + j, i * 4 + (j + 1) % 4, i * 4 + 4 + (j + 1) % 4, i * 4 + 4 + j) for i in range(n - 1) for j in range(4)] + [(3, 2, 1, 0), tuple(range(n * 4 - 4, n * 4))]; return clean(new('band', V, F, mat), 'y', 35)
def slab(p, q, w, h, mat, x=0.):
    """A small block from p to q, w broad, h thick along x to both sides."""
    p, q = np.array(p, float), np.array(q, float); d = (q - p) / np.linalg.norm(q - p); u = np.array([-d[1], d[0]]) * w / 2; p, q = p - d * w * .3, q + d * w * .3; V = [(x + s * h, *c) for s in (-1, 1) for c in (p - u, q - u, q + u, p + u)]; return grain_uv(clean(new('slab', V, [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], mat), 'y', 20), 'y')
GLYPH = [[(0, 0, 0, 1), (0, 1, .5, .72), (0, .62, .5, .34)], [(-.4, 0, -.4, 1), (.4, 0, .4, 1), (-.4, .66, .4, .34)], [(0, 0, 0, 1), (0, .45, .45, .9), (0, .45, -.45, .9)], [(-.3, 1, .3, .68), (.3, .68, -.3, .36), (-.3, .36, .3, 0)], [(0, 0, 0, 1), (0, 1, .45, .66), (0, 1, -.45, .66)], [(0, 1, .4, .66), (0, 1, -.4, .66), (.4, .66, -.4, 0), (-.4, .66, .4, 0)], [(0, 0, 0, 1), (0, .8, .42, .5), (.42, .5, 0, .2)]]
def runes(y0, y1, count, w, h, mat='Glow@glow', z=0., thick=.0028, fill=.62, first=0):
    """Written along the blade, on both of its sides."""
    s = (y1 - y0) / count; return [slab((y0 + s * i + b * s * fill, z + a * w), (y0 + s * i + d * s * fill, z + c * w), thick, h, mat) for i in range(count) for a, b, c, d in GLYPH[(i + first) % 7]]
def gem(r, at=(0, 0), mat='Glow@glow', flat=.6, sides=8, long=1., x=0.):
    """A cut stone that looks to both sides."""
    o = lathe([(0, -r * flat), (r * .55, -r * flat), (r, -r * .1), (r, r * .1), (r * .55, r * flat), (0, r * flat)], sides, mat=mat, angle=5); o.data.transform(Matrix.Rotation(math.pi / 2, 4, 'Y')); c = co(o); c[:, 1] *= long; return put(o, c + np.array([x, *at]))
def hoop(r, thick, at, mat='Steel', sides=6, n=20, flat=1., rz=None):
    """A ring that looks to x."""
    o = tube([(0, at[0] + r * math.cos(a), at[1] + (rz or r) * math.sin(a)) for a in np.linspace(0, math.tau, n, False)], thick, sides, mat, closed=True); c = co(o); c[:, 0] *= flat; return put(o, c)
def round2(r, n=20, at=(0, 0), rz=None, turn=0.): return [(at[0] + r * math.cos(a + turn), at[1] + (rz or r) * math.sin(a + turn)) for a in np.linspace(0, math.tau, n, False)]
def star(n, R, r, at=(0, 0), turn=0.): return [(at[0] + (r if i % 2 else R) * math.cos(math.pi * i / n + turn), at[1] + (r if i % 2 else R) * math.sin(math.pi * i / n + turn)) for i in range(2 * n)]
def moon(R, r, d, at, t, turn=0., mat='Silver', edge=None, n=19):
    """A crescent with horns toward +y: a circle R, less a circle r that lies d further on; t: half its thickness."""
    x = (d * d + R * R - r * r) / (2 * d); A = math.acos(x / R); B = math.acos((x - d) / r); c, s = math.cos(turn), math.sin(turn); g = lambda y, z: (at[0] + y * c - z * s, at[1] + y * s + z * c); out = []
    for k in np.linspace(0, 1, n): a = A + (math.tau - 2 * A) * k; b = B + (math.tau - 2 * B) * k; out.append((*g(R * math.cos(a), R * math.sin(a)), *g(d + r * math.cos(b), r * math.sin(b)), t))
    return steel(out, 'two' if edge else 'bar', mat, edge)
def pierce(o, outline):
    """A hole of this outline through a blade."""
    return clean(cut(o, plate(outline, .06, 'Steel', bevel=0)), 'y', 3.)
def collar(y0, y1, r, mat='Brass', flat=.6, sides=12): return rod([(r * .9, y0), (r, y0 + .001), (r, y1 - .001), (r * .9, y1)], sides, mat, flat)
def skull(y, z, r, mat='Bone', eyes='Iron@black'):
    """Seen from both sides, its crown toward the point."""
    o = rod([(0, y - r * .95), (r * .42, y - r * .92), (r * .52, y - r * .45), (r * .86, y - r * .2), (r, y + r * .3), (r * .8, y + r * .8), (r * .4, y + r * 1.04), (0, y + r * 1.08)], 12, mat, .8, 30, (0, 0, z)); out = [o]
    for s in (-1, 1):
        x = s * r * .62; out += [gem(r * .27, (y + r * .1, z + q * r * .38), eyes, .8, 7, 1., x) for q in (-1, 1)] + [slab((y - r * .38, z), (y - r * .18, z), r * .16, .001, 'Iron@black', s * r * .55)] + [slab((y - r * .9, z + q * r * .2), (y - r * .62, z + q * r * .2), r * .05, .001, 'Iron@black', s * r * .405) for q in (-1, 0, 1)]
    return out
def tsuka(y0, y1, r=.0145, under='LeatherPale', cord='Cloth@black', turns=7, flat=.72):
    """The grip of a Japanese sword: ray skin, and a cord wound crosswise so that diamonds of it stay seen."""
    o = [rod([(r * .9, y0), (r, y0 + .003), (r * .94, (y0 + y1) / 2), (r, y1 - .003), (r * .9, y1)], 12, under, flat)]; n = turns * 10
    for s in (-1, 1):
        for h in (0, math.pi):
            c = tube([((r + .0006) * flat * math.sin(s * a / 2 + h), y0 + .004 + (y1 - y0 - .008) * i / n, (r + .0006) * math.cos(s * a / 2 + h)) for i in range(n + 1) for a in [i / 10 * math.tau]], .0026, 4, cord); o.append(c)
    return o
def scales(y0, y1, z0, z1, mat='WoodDark', t=.011, pins=3, swell=.003, pin='Brass'):
    """A handle of two plates on a flat tang, with pins; z0 and z1: its lower and upper side."""
    y = np.linspace(y0, y1, 9); up = [(a, z1 + swell * math.sin(math.tau * (a - y0) / (y1 - y0) * 1.)) for a in y]; lo = [(a, z0 - swell * math.sin(math.pi * (a - y0) / (y1 - y0))) for a in y]
    return [plate(up[::-1] + lo, 2 * t, mat, bevel=.004)] + [disc(.0035, 2 * t + .003, pin, 8, (0, a, (z0 + z1) / 2)) for a in np.linspace(y0 + .018, y1 - .018, pins)]
def tassel(at, long=.10, mat='Cloth@crimson', drift=.35):
    """A cord with a tassel that hangs back from the pommel."""
    y, z = at; k = [(y, z), (y - long * .3, z - .006), (y - long * .5, z - .014)]; e = (y - long * .5, z - .014); return [line(k, .0022, mat, 5, 3), rod([(.003, e[0] + .004), (.0065, e[0]), (.0065, e[0] - .008), (.005, e[0] - .011), (.0085, e[0] - long * .3), (.0095, e[0] - long * .5), (.004, e[0] - long * .52)], 9, mat, .8, 30, (0, 0, e[1]))]

# ---- Swords for one hand -----------------------------------------------------------------------------------------------------
@arm
def Longsword():
    return [steel(rows_(straight(.086, .925, .0275, .0185, .0045, .003, .13)), groove=(0, .66, .5, .065, .55, 'Iron')), guard(.115, .080, .0085, 'Steel', .010, 1.3), rod([(.017, .068), (.0195, .077), (.014, .094)], 12, 'Steel', .7), grip(-.095, .070, .0145), collar(-.10, -.092, .0135, 'Steel', .85), *wheel(-.121, .027, .021)]
@arm
def Shortsword():
    """Broad at the hilt and all taper: a fourteenth-century arming sword for the crowded fight."""
    return [steel(rows_(straight(.080, .60, .036, .013, .0052, .003, .06)), groove=(0, .5, .5, .07, .5, 'Iron')), guard(.082, .070, .0085, 'Iron', .030, 1.0), *[disc(.0125, .014, 'Iron', 10, (0, .101, q * .083)) for q in (-1, 1)], rod([(.018, .060), (.021, .070), (.013, .086)], 12, 'Iron', .7), grip(-.062, .062, .0145, 'Leather'), collar(-.068, -.060, .0135, 'Iron', .85),
            rod([(.012, -.068), (.030, -.080), (.032, -.088), (.024, -.098), (.0, -.108)], 6, 'Iron', .55, 5)]
@arm
def Broadsword():
    """The basket hilt of the Highlands: its bars go around the hand, open toward the wrist."""
    o = [steel(rows_(straight(.086, .88, .0315, .0265, .0048, .0036, .07, sharp=1.5)), groove=(0, .72, .5, .10, .5, 'Iron')), grip(-.075, .070, .015, 'LeatherDark'), knob(-.097, .023, 'Steel', .9)]; R = lambda a, r, y: (r * .80 * math.sin(a), y, -r * math.cos(a)); I = 'Steel'
    prof = [(.018, .084), (.044, .076), (.060, .046), (.064, .005), (.056, -.040), (.034, -.074), (.015, -.092)]
    for a in np.radians((-125, -75, -25, 25, 75, 125)): o.append(tube(curve([R(a, *q) for q in prof], 2), .0050, 6, I))
    for y, r in ((.050, .0588), (-.036, .0572)): o.append(tube([R(a, r, y) for a in np.radians(np.linspace(-126, 126, 15))], .0036, 6, I))
    for a in np.radians((-100, -50, 0, 50, 100)): c = disc(.0200, .004, I, 12); c.data.transform(Matrix.Translation(R(a, .0632, .006)) @ Matrix.Rotation(math.pi / 2 + a, 4, 'Y') @ Matrix.Rotation(math.pi / 2, 4, 'Y').inverted() @ Matrix.Rotation(math.pi / 2, 4, 'Y')); o.append(c)
    for a in np.radians((-100, -50, 0, 50, 100)): o += [tube([R(a - .43 * s, .0638, .040), R(a, .0638, .006), R(a + .43 * s, .061, -.030)], .003, 5, I) for s in (-1, 1)]
    return o + [rod([(.012, .070), (.043, .0715), (.0550, .046), (.0530, .044), (.040, .066), (.012, .066), (.012, .070)], 16, 'Cloth@crimson', .8), rod([(.012, .070), (.046, .074), (.048, .078), (.016, .086)], 16, I, .8)]
@arm
def Scimitar():
    """A kilij: thin at the hilt, then a broad end with a second edge on its back."""
    r = [(.080, .017, .080, -.017, .0046), (.30, .016, .30, -.019, .0044), (.50, .016, .50, -.024, .004), (.575, .017, .575, -.027, .004), (.60, .027, .60, -.029, .004), (.70, .026, .70, -.031, .0036), (.78, .021, .78, -.026, .003), (.84, .013, .84, -.012, .002), (.875, .0045, .875, .004, .001)]
    return [steel(bent(fine(r, 26), .12, 1.30), 'one', groove=(.02, .62, .22, .07, .5, 'Iron')), guard(.078, .070, .0075, 'Brass', .0, .9), *[place(knob(0, .012, 'Brass', 1.1, 10), (0, .070, q * .082)) for q in (-1, 1)], plate([(.112, 0), (.088, .014), (.070, .012), (.052, .008), (.040, 0), (.052, -.008), (.070, -.012), (.088, -.014)], .019, 'Brass', bevel=.002),
            line([(.062, 0), (.02, .001), (-.03, .0), (-.07, -.006), (-.098, -.022), (-.108, -.040)], (.0145, .0155, .0145, .016, .018, .013), 'WoodDark', 10, 4, 0, .8), gem(.007, (-.086, -.014), 'Brass', 2.2, 10), rivet((.0112, .03, 0), (1, 0, 0), .005, 'Brass'), rivet((-.0112, .03, 0), (-1, 0, 0), .005, 'Brass'), rivet((.0112, -.03, 0), (1, 0, 0), .005, 'Brass'), rivet((-.0112, -.03, 0), (-1, 0, 0), .005, 'Brass')]
@arm
def Falchion():
    """A straight back and a belly like a cleaver's."""
    r = [(.080, .019, .080, -.020, .005), (.30, .019, .30, -.024, .0046), (.50, .020, .50, -.038, .0042), (.63, .021, .635, -.054, .0038), (.69, .022, .705, -.058, .0036), (.69, .022, .705, -.058, .0036), (.725, .004, .755, -.049, .003), (.765, -.012, .790, -.036, .0022), (.812, -.020, .812, -.0205, .001)]
    return [steel(r, 'one', steps=4, groove=(.0, .62, .16, .06, .5, 'Iron')), guard(.085, .072, .009, 'Iron', .0, 1.25, 1.), rod([(.017, .062), (.021, .070), (.015, .088)], 8, 'Iron', .75, 10), grip(-.066, .064, .0155, 'Leather'), collar(-.072, -.064, .0145, 'Iron', .85), plate([(-.068, .014), (-.068, -.014), (-.085, -.026), (-.108, -.030), (-.112, 0), (-.108, .030), (-.085, .026)], .018, 'Iron', bevel=.003), disc(.007, .023, 'Brass', 10, (0, -.092, 0))]
@arm
def Sabre():
    r = [(.080, .0155, .080, -.0165, .0044), (.40, .0145, .40, -.016, .004), (.70, .012, .70, -.0145, .0034), (.80, .010, .80, -.012, .0028), (.86, .006, .86, -.006, .002), (.900, .0025, .900, .002, .0008)]
    bow = [(.076, .010), (.080, -.030), (.066, -.058), (.02, -.066), (-.04, -.056), (-.084, -.030), (-.096, -.004)]
    return [steel(bent(fine(r, 24), .10, 2.35), 'one', groove=(.02, .74, .26, .11, .5, 'Iron')), line(bow, (.006, .0075, .006, .0055, .0055, .0055, .006), 'Brass', 8, 4), line([(.074, .008), (.076, .040), (.068, .062)], (.0075, .006, .005), 'Brass', 8), place(knob(0, .010, 'Brass', 1., 10), (0, .064, .068)), line([(.078, -.004, .0), (.070, -.030, .026), (.04, -.054, .034), (.0, -.062, .026), (-.03, -.060, .004)], .0042, 'Brass', 6, 4),
            plate([(.096, 0), (.082, .018), (.070, .018), (.066, 0), (.070, -.020), (.082, -.020)], .022, 'Brass', bevel=.002), line([(.066, .0), (.0, .002), (-.05, .0), (-.080, -.006)], (.0145, .0155, .0145, .014), 'LeatherDark', 10, 3, 0, .8), line([(.068, .013), (.0, .0165), (-.05, .014), (-.082, .008)], (.005, .005, .006, .008), 'Brass', 6, 3), rod([(.012, -.078), (.018, -.084), (.018, -.094), (.010, -.103), (0, -.105)], 12, 'Brass', .8, 40, (0, 0, -.004))]
@arm
def Katana():
    r = [(.080, .0155, .080, -.0165, .0040), (.45, .0135, .45, -.0155, .0038), (.745, .0115, .745, -.0135, .0034), (.752, .0115, .760, -.0128, .0033), (.785, .0105, .785, -.0065, .0026), (.812, .0092, .812, .0087, .001)]
    g = 'Gold'; return [steel(bent(fine(r, 20), .10, 5.0), 'one'), collar(.074, .108, .0178, g, .34), rod([(.004, .066), (.036, .066), (.0385, .067), (.0385, .0725), (.036, .0735), (.004, .0735)], 24, 'Iron@black', .92), tube([(.0355 * math.sin(a), .0698, .0386 * math.cos(a)) for a in np.linspace(0, math.tau, 24, False)], .0022, 6, g, closed=True), *tsuka(-.170, .058, .0143, 'LeatherPale', 'Cloth@black', 9), collar(.056, .067, .0172, 'Iron@black', .74), rod([(.0165, -.166), (.0172, -.170), (.0165, -.180), (.010, -.185), (0, -.186)], 12, 'Iron@black', .74),
            line([(.012, .004, .0110), (-.020, -.003, .0110)], (.0022, .0028), g, 5, 2), line([(.012, .004, -.0110), (-.020, -.003, -.0110)], (.0022, .0028), g, 5, 2)]
@arm
def Tachi():
    """Worn hanging, for riders: longer and bent deep near the hilt; gilded fittings and a red cord."""
    r = [(.076, .0175, .076, -.0185, .0044), (.40, .015, .40, -.0165, .004), (.80, .0105, .80, -.0125, .0032), (.86, .010, .86, -.0105, .0028), (.900, .0088, .900, -.002, .002), (.925, .0078, .925, .0073, .001)]
    g = 'Gold'; o = [steel(bent(fine(r, 26), .06, 2.05), 'one', groove=(.05, .80, .22, .07, .5, 'Iron')), collar(.070, .102, .0195, g, .36)]; t = plate([(R * math.cos(a) * 1, R * math.sin(a)) for a in np.linspace(0, math.tau, 40, False) for R in [.034 + .0075 * math.cos(4 * a)]], .007, 'Iron@black', bevel=.0015); t.data.transform(Matrix.Translation((0, .066, 0)) @ Matrix.Rotation(math.pi / 2, 4, 'Z')); o.append(t)
    t = plate([(R * math.cos(a), R * math.sin(a)) for a in np.linspace(0, math.tau, 32, False) for R in [.023 + .004 * math.cos(4 * a)]], .012, g, bevel=.0015); t.data.transform(Matrix.Translation((0, .066, 0)) @ Matrix.Rotation(math.pi / 2, 4, 'Z')); o.append(t)
    h = [*tsuka(-.190, .052, .0143, 'LeatherPale', 'Cloth@crimson', 7), collar(.048, .064, .0175, g, .74), collar(-.100, -.090, .0185, g, .74), rod([(.0165, -.176), (.018, -.180), (.0185, -.206), (.013, -.215), (0, -.217)], 12, g, .76), line([(-.198, .0), (-.206, -.026), (-.225, -.022), (-.222, .0)], .0028, 'Cloth@crimson', 5, 4)]
    for q in h: c = co(q); k = np.maximum(0, .02 - c[:, 1]); c[:, 2] += k * k / 2.6 * 1.; put(q, c)
    return o + h + [q for q in tassel((-.214, .004), .12)]
@arm
def Rapier():
    cup = [(.007, .112), (.026, .110), (.046, .100), (.058, .083), (.062, .068), (.0645, .066), (.0645, .070), (.061, .086), (.048, .1035), (.027, .1135), (.007, .1155), (.007, .112)]
    S = 'Steel'; return [steel(rows_(straight(.078, .950, .0105, .0052, .0046, .0026, .07)), 'spike'), slab((.105, 0), (.155, 0), .016, .0045, S), rod(cup, 24, S, 1., 35), *[rod([(.0635, .064), (.0665, .0665), (.0635, .069)], 24, S)], line([(.060, -.150), (.060, -.075), (.060, 0), (.060, .075), (.060, .150)], (.0045, .005, .0062, .005, .0045), S), *[place(knob(0, .0098, S, 1., 10), (0, .060, q * .152)) for q in (-1, 1)], line([(.060, -.006), (.050, -.052), (.0, -.062), (-.060, -.045), (-.095, -.006)], (.005, .0045, .0045, .0045, .004), S, 7, 5), slab((.052, 0), (.112, 0), .022, .010, S),
            grip(-.080, .056, .0128, 'Steel@black', 18), rod([(.010, -.080), (.013, -.086), (.009, -.090), (.0205, -.108), (.0175, -.124), (.006, -.131), (.0065, -.137), (0, -.140)], 14, S)]
@arm
def Estoc():
    """No edge at all: a four-sided spike for the gaps in plate."""
    r = [(.130, .0165, .130, -.0165, .0130), (.50, .0115, .50, -.0115, .0095), (.90, .0046, .90, -.0046, .0042), (.95, .0004, .95, -.0004, .0004)]; I = 'Iron'
    return [steel(fine(r, 8), 'spike', 'Steel'), rod([(.012, .076), (.0125, .080), (.0125, .122), (.019, .126), (.019, .134), (.013, .139)], 8, I, .85, 10), rod([(.012, .064), (.043, .066), (.047, .069), (.047, .074), (.043, .077), (.012, .080)], 8, I, 1., 8), guard(.095, .086, .0068, I, -.022, .7, 1.), *[line([(.086, q * .0), (.112, q * .030), (.130, q * .017)], .0045, I, 6) for q in (-1, 1)],
            grip(-.155, .066, .0145, 'LeatherDark'), *[collar(y - .004, y + .004, .0162, I, .88) for y in (-.048, -.150)], rod([(.011, -.150), (.015, -.160), (.031, -.188), (.031, -.194), (.022, -.199), (0, -.201)], 8, I, .6, 8)]
@arm
def Gladius():
    r = [(.074, .034, .074, -.034, .0056), (.12, .031, .12, -.031, .0054), (.27, .0255, .27, -.0255, .005), (.42, .030, .42, -.030, .0046), (.475, .031, .475, -.031, .0044), (.475, .031, .475, -.031, .0044), (.55, .018, .55, -.018, .0036), (.64, .0004, .64, -.0004, .0006)]
    p = [(.0125, -.052)] + [q for i in range(4) for q in ((.0168, -.040 + i * .026), (.0128, -.027 + i * .026))]; return [steel(r, 'spike', steps=4, edge=None), rod([(.012, .062), (.036, .062), (.042, .056), (.040, .050), (.013, .047)][::-1], 16, 'WoodPale', .62), rod([(.012, .062), (.044, .063), (.044, .070), (.036, .075), (.012, .076)], 16, 'Brass', .60), rod(p, 8, 'Bone', .88, 20), rod([(.010, -.050), (.0225, -.056), (.031, -.072), (.031, -.080), (.022, -.097), (.008, -.103)], 16, 'WoodPale', .92), knob(-.106, .0065, 'Brass', 1., 8)]
@arm
def Cutlass():
    r = [(.080, .021, .080, -.022, .005), (.30, .021, .30, -.026, .0046), (.48, .021, .48, -.031, .0042), (.58, .020, .58, -.034, .004), (.645, .017, .645, -.029, .003), (.695, .009, .695, -.012, .002), (.725, .001, .725, .0004, .001)]; I = 'Iron'
    shell = lathe([(.006, .012), (.034, .009), (.056, -.002), (.066, -.018), (.0685, -.0165), (.058, .002), (.035, .013), (.006, .016), (.006, .012)], 20, mat=I, angle=40); shell.data.transform(Matrix.Rotation(-math.pi / 2, 4, 'X')); c = co(shell); c[:, 0] *= .92; put(shell, c + np.array([0, .066, -.008]))
    return [steel(bent(fine(r, 18), .16, 3.4), 'one', groove=(.0, .70, .20, .06, .5, 'Iron')), shell, band([(.074, -.040), (.052, -.066), (.0, -.068), (-.045, -.054), (-.082, -.018), (-.086, .004)], (.050, .062, .050, .036, .024, .020), .0035, I), grip(-.076, .078, .0155, 'WoodOld', 9, .85, .08, False), rod([(.016, -.074), (.020, -.080), (.019, -.090), (.010, -.097), (0, -.098)], 12, I, .85), line([(.070, .030), (.078, .066), (.070, .078)], (.009, .007, .008), I, 8, 3), *[rivet((x, -.004, -.0705), (0, 0, -1), .0045, 'Brass') for x in (-.014, .014)]]

# ---- Swords for one hand, with something of their own ------------------------------------------------------------------------------
@arm
def Demonblade():
    """Grown rather than forged: hooks along a black blade, horns for a guard, and an eye that looks around."""
    K = 'Steel@black'; r = [(.080, .030, .080, -.030, .0060), (.20, .023, .20, -.024, .0058), (.40, .026, .40, -.028, .0054), (.60, .032, .60, -.036, .005), (.72, .030, .74, -.034, .0044), (.83, .012, .82, -.024, .0034), (.905, -.012, .905, -.0125, .001)]
    hooks = [leaf((y, z * .75), (y + d, z * 1.0 + s * w), .017, .0042, K, s * -.010, 'Steel@crimson', .15, .9, 6) for y, z, s, w, d in ((.22, .024, 1, .042, .085), (.42, .027, 1, .048, .095), (.60, .032, 1, .044, .100), (.30, -.026, -1, .044, .090), (.52, -.033, -1, .050, .100))]
    horn = [line([(.070, s * .010), (.066, s * .050), (.090, s * .088), (.140, s * .100), (.178, s * .084)], (.015, .0145, .011, .0065, .0008), 'Horn', 8, 4) for s in (-1, 1)]
    return [steel(r, 'two', K, 'Steel@crimson', (.10, .80, .5, .045, .5, 'Glow@blood'), 4), *hooks, *horn, rod([(.014, .050), (.024, .058), (.030, .076), (.024, .098), (.012, .108)], 8, K, .72, 10), gem(.0165, (.078, 0), 'Glow@blood', 1.35, 12, .8), *[gem(.0045, (.078, 0), 'Iron@black', .9, 4, 2.9, s * .0190) for s in (-1, 1)],
            grip(-.075, .056, .0155, 'Scales@black', 9), *[line([(-.066, 0, 0), (-.088, .020 * math.sin(a), .024 * math.cos(a)), (-.118, .016 * math.sin(a), .020 * math.cos(a)), (-.138, .003 * math.sin(a), .004 * math.cos(a))], (.009, .008, .006, .001), K, 6, 3) for a in np.radians((0, 90, 180, 270))], gem(.013, (-.110, 0), 'Glow@blood', .9, 8)]
def spindle(y0, y1, w, n=9): return [(y, w * math.sin(math.pi * (y - y0) / (y1 - y0)) ** .7) for y in np.linspace(y0, y1, n)] + [(y, -w * math.sin(math.pi * (y - y0) / (y1 - y0)) ** .7) for y in np.linspace(y1, y0, n)[1:-1]]
@arm
def Soulblade():
    """A soul drifts in the open heart of the blade; the pommel is the cage where it sleeps."""
    r = [(.078, .020, .078, -.020, .0050), (.18, .024, .18, -.024, .005), (.32, .043, .32, -.043, .005), (.46, .041, .46, -.041, .0046), (.66, .022, .66, -.022, .004), (.80, .015, .80, -.015, .003), (.900, .0004, .900, -.0004, .001)]; B = pierce(steel(r, 'two', 'Steel', 'Silver', None, 4), spindle(.16, .62, .0270)); y = np.linspace(.150, .628, 15); S = 'Silver'
    wisp = [line([(a, s * .0165 * math.sin((a - .150) / .478 * math.tau * 1.5) * math.sin(math.pi * (a - .150) / .478) ** .5) for a in y], [.001 + .0038 * math.sin(math.pi * k / 14) for k in range(15)], 'Glow@glow', 6, 2) for s in (-1, 1)]
    wing = [leaf((.076, s * .008), (.076 + d, s * w), h, .0045, S, -s * c, S, .3, .8, 7, 'bar') for s in (-1, 1) for d, w, h, c in ((.018, .100, .010, .014), (-.012, .082, .008, .012))]
    cage = [line([(-.080, .0, .0), (-.092, .019 * math.sin(a), .019 * math.cos(a)), (-.112, .024 * math.sin(a), .024 * math.cos(a)), (-.132, .017 * math.sin(a), .017 * math.cos(a)), (-.144, 0, 0)], .0030, S, 6, 3) for a in np.linspace(0, math.tau, 6, False)]
    return [B, *wisp, *wing, rod([(.012, .060), (.018, .066), (.020, .078), (.012, .092)], 10, S, .75, 20), grip(-.072, .064, .0140, 'LeatherDark', 14), collar(-.086, -.070, .0145, S, .9), *cage, gem(.0125, (-.112, 0), 'Glow@glow', 1.05, 8), rod([(.005, -.140), (.0085, -.146), (.004, -.156), (0, -.160)], 8, S), rod([(.0050, -.127), (.0050, -.124)], 6, S)]
@arm
def FlameForgedSword():
    """Still hot from the forge: hammered, its guard an anvil, embers in its cracks and along its edge."""
    I = 'Iron'; q = [(.086, .034), (.20, .031), (.26, .034), (.36, .030), (.44, .0335), (.55, .030), (.64, .034), (.74, .031), (.815, .033)]; e = [(.086, -.034), (.17, -.032), (.28, -.034), (.34, -.030), (.47, -.034), (.57, -.031), (.66, -.034), (.72, -.030), (.80, -.0325)]
    r = [(a, b, c, d, .0060) for (a, b), (c, d) in zip(q, e)] + [(.885, .0004, .885, -.0004, .0016)]; crack = [(.13, -.004), (.19, .009), (.235, -.006), (.30, .010), (.345, .000), (.41, -.012), (.47, .006), (.54, -.005), (.60, .009), (.67, .000)]; side = [((.19, .009), (.215, .021)), ((.30, .010), (.335, .021)), ((.41, -.012), (.435, -.022)), ((.235, -.006), (.250, -.020)), ((.54, -.005), (.570, -.021)), ((.47, .006), (.505, .020))]
    anvil = [(.060, -.026), (.060, .026), (.071, .032), (.071, .060), (.090, .064), (.100, .064), (.100, -.040), (.099, -.075), (.094, -.108), (.086, -.080), (.076, -.050), (.069, -.034)]
    return [steel(r, 'thin', 'Iron', 'Glow@fire'), *[slab(a, b, .0036 * (1 - .06 * i), .0067, 'Glow@fire') for i, (a, b) in enumerate(zip(crack, crack[1:]))], *[slab(a, b, .0024, .0066, 'Glow@fire') for a, b in side], plate(anvil, .036, 'IronRust', bevel=.003), gem(.0068, (.084, .046), 'Glow@fire', 2.9, 6), grip(-.080, .062, .0160, 'Leather', 9), *[collar(y - .005, y + .005, .0175, I, .9) for y in (.056, -.076)], plate([(-.082, -.024), (-.082, .024), (-.090, .030), (-.114, .030), (-.122, .024), (-.122, -.024), (-.114, -.030), (-.090, -.030)], .034, 'IronRust', bevel=.004), *[slab((-.108, -.012), (-.096, .012), .003, .0185, 'Glow@fire')]]
@arm
def VorpalSword():
    """Made to take heads: a hooked bill as sharp inside as outside, and the jaws and the eye of what it slew."""
    r = [(.080, .019, .080, -.019, .0050), (.26, .017, .26, -.018, .0048), (.42, .018, .42, -.020, .0046), (.56, .026, .56, -.024, .0044), (.68, .042, .655, -.028, .004), (.78, .046, .725, -.022, .0036), (.862, .030, .775, -.012, .003), (.905, -.012, .800, -.022, .0026), (.900, -.052, .800, -.050, .002), (.858, -.086, .795, -.078, .0014), (.800, -.0985, .799, -.0983, .0008)]
    G = 'Steel@greenish'; back = [leaf((y, .012), (y + .062, z), .015, .004, 'Steel', .008, 'Silver', .15, .9, 6) for y, z in ((.50, .056), (.60, .076))]; jaw = lambda s: [line([(.064, s * .004), (.070, s * .040), (.098, s * .062), (.134, s * .058)], (.014, .0135, .010, .003), G, 8, 4), *[leaf((.076 + .020 * i, s * (.047 + .008 * i)), (.092 + .017 * i, s * (.029 + .008 * i)), .0055, .0035, 'Bone', 0, None, .1, 1., 4, 'spike') for i in range(3)]]
    return [steel(r, 'two', 'Steel', 'Silver', (.0, .50, .5, .08, .55, G), 3), *back, *jaw(1), *jaw(-1), rod([(.013, .050), (.021, .060), (.022, .076), (.013, .092)], 8, G, .8, 10), gem(.0105, (.070, 0), 'Glow@glow', 1.9, 10), grip(-.078, .056, .0150, 'Scales@greenish', 10), line([(-.070, .0), (-.100, .0), (-.122, -.014), (-.126, -.040), (-.108, -.052)], (.0145, .013, .010, .0065, .001), G, 8, 4)]
@arm
def MoonriseBlade():
    """The moon has just come over the guard: its horns hold the blade, its full face shines at the root."""
    S = 'Silver'; r = [(.075, .017, .075, -.017, .0046), (.20, .017, .20, -.017, .0046), (.40, .0205, .40, -.0205, .0044), (.60, .0225, .60, -.0225, .004), (.76, .0165, .76, -.0165, .0032), (.920, .0004, .920, -.0004, .0008)]
    return [steel(r, 'two', 'Steel@blued', S, None, 4), moon(.092, .083, .038, (.142, 0), .0072), disc(.0320, .0165, S, 24, (0, .128, 0), .001), disc(.0268, .0200, 'Glow@moon', 24, (0, .128, 0), .001), *[disc(q, .0235, S, 9, (0, .128 + a, b)) for q, a, b in ((.0062, .008, .007), (.0040, -.010, .010), (.0050, -.007, -.010))],
            *[plate(star(4, a, a * .33, (y, z)), .0106, 'Glow@moon', bevel=0) for y, z, a in ((.235, .002, .0125), (.330, -.004, .0085), (.405, .005, .0100), (.480, -.002, .0065))], grip(-.075, .052, .0140, 'Cloth@blued', 14), collar(.040, .056, .0155, S, .85), collar(-.082, -.070, .0150, S, .85), moon(.030, .024, .018, (-.108, 0), .0072, math.pi)]
@arm
def DawnlitBlade():
    """Sunrise: half a sun stands on the guard, and its middle ray is the blade."""
    G = 'Gold'; r = [(.080, .020, .080, -.020, .0050), (.30, .024, .30, -.024, .005), (.52, .029, .52, -.029, .0046), (.70, .034, .70, -.034, .004), (.70, .034, .70, -.034, .004), (.79, .020, .79, -.020, .003), (.900, .0004, .900, -.0004, .001)]; rays = [leaf((.072 + .024 * math.cos(a), .024 * math.sin(a)), (.072 + R * math.cos(a), R * math.sin(a)), .0095, .0046, G, 0, None, .2, .8, 4, 'spike') for a, R in [(math.radians(q), .092 if i % 2 else .118) for i, q in enumerate((-90, -68, -46, -25))] for a in (a, -a)]
    sun = [(.066, -.044)] + [(.070 + .044 * math.cos(a), .044 * math.sin(a)) for a in np.linspace(-math.pi / 2, math.pi / 2, 13)] + [(.066, .044)]
    return [steel(r, 'two', 'Steel', G, (.12, .88, .5, .07, .5, 'Glow@holy'), 3), *rays, plate(sun, .020, G, bevel=.003), plate([(y * .62 + .0285, z * .62) for y, z in sun], .0245, 'Glow@holy', bevel=.001), line([(.064, -.066), (.062, 0), (.064, .066)], (.006, .009, .006), G, 8, 2), grip(-.072, .058, .0145, 'LeatherPale', 12), collar(-.080, -.066, .0155, G, .85), plate(star(10, .029, .019, (-.106, 0)), .012, G, bevel=.001), disc(.0165, .018, G, 14, (0, -.106, 0), .003)]
@arm
def Runeblade():
    """A northern sword, broad and even, its fuller full of runes."""
    I = 'Steel'; bar_ = lambda y, h, t, k: rod([(0, -h), (.0092, -h + .003), (.0125, -h * .5), (.0132, 0), (.0125, h * .5), (.0092, h - .003), (0, h)], 10, I, 1., 25); o = []
    for y, h in ((.074, .058), (-.066, .044)): b = bar_(y, h, 0, 0); b.data.transform(Matrix.Rotation(math.pi / 2, 4, 'X')); c = co(b); c[:, 1] += y; put(b, c); o.append(b)
    o += [disc(R, .021, I, 14, (0, y, z), .002) for R, y, z in ((.0175, -.086, 0), (.0125, -.080, .024), (.0125, -.080, -.024))] + [slab((y, z - .0032), (y, z + .0032), .020, .0138, 'Brass') for y, h in ((.074, .058), (-.066, .044)) for z in (-h * .62, -h * .30, h * .30, h * .62)]
    r = [(.082, .034, .082, -.034, .0054), (.40, .033, .40, -.033, .005), (.72, .031, .72, -.031, .0044), (.80, .0285, .80, -.0285, .004), (.845, .020, .845, -.020, .003), (.872, .0004, .872, -.0004, .0012)]
    return [steel(fine(r, 8), 'flat', 'Steel@blued', 'Silver', (.0, .82, .5, .20, .42, 'Steel@black')), *runes(.125, .715, 9, .019, .0036, 'Glow@glow', 0, .0040, .66), *o, grip(-.055, .062, .0150, 'LeatherDark', 10)]
@arm
def SingingSword():
    """A tuning fork with edges, on a lyre; struck, it hums. Its foot has the holes of a flute."""
    G = 'Gold'; B = steel(rows_(straight(.080, .920, .0300, .0285, .0052, .0036, .10)), 'two', 'Steel', 'Silver'); B = cut(B, plate([(y, z) for y, z in spindle(.330, .400, .0135, 5)[:3]] + [(.55, .0135), (.95, .0115), (.95, -.0115), (.55, -.0135)] + [(y, -z) for y, z in spindle(.330, .400, .0135, 5)[1:3][::-1]], .06, bevel=0))
    for y, q in ((.150, .0062), (.192, .0066), (.234, .0070), (.276, .0074)): B = cut(B, plate(round2(q, 10, (y, 0)), .06, bevel=0))
    B = clean(B, 'y', 3.); lyre = [line([(.070, 0), (.066, s * .030), (.078, s * .062), (.115, s * .070), (.150, s * .056), (.172, s * .066), (.170, s * .082)], (.009, .0085, .008, .007, .006, .005, .0062), G, 8, 4) for s in (-1, 1)]
    return [B, *lyre, *[line([(.078, s * z), (.150 - .3 * abs(z - .04), s * z)], .0011, 'Silver', 4, 1) for s in (-1, 1) for z in (.036, .044, .052)], *[line([(.146, s * .024), (.150, s * .057)], .0035, G, 6, 2) for s in (-1, 1)], *[hoop(q + .0012, .0022, (y, 0), G, 5, 12, 2.6) for y, q in ((.150, .0062), (.192, .0066), (.234, .0070), (.276, .0074))], rod([(.013, .056), (.019, .064), (.019, .076), (.013, .090)], 12, G, .8), grip(-.075, .058, .0140, 'WoodRed', 9, twist=False), collar(-.082, -.070, .0150, G, .85),
            rod([(.011, -.080), (.013, -.086), (.024, -.112), (.030, -.124), (.031, -.127), (.026, -.126), (.010, -.112), (0, -.108)], 16, G, 1., 35)]
@arm
def FlamestrikeSword():
    """A flamberge that is fire itself: a waving edge that ends in tongues."""
    n = 42; y = np.linspace(.080, .80, n); k = (y - .08) / .72; w = np.interp(k, (0, .12, .8, 1), (.024, .022, .021, .018)); s = .0105 * np.sin(k * math.tau * 4.5) * np.clip(k * 7, 0, 1); r = [(a, b + d, a, -b + d, .0052 * (1 - .35 * q)) for a, b, d, q in zip(y, w, s, k)]; e = s[-1]; C = 'Copper'
    tongues = [leaf((.77, e * .8), (.930, .012), .020, .0036, 'Steel', -.012, C, .12, .92, 8), leaf((.72, .006), (.868, .054), .014, .0034, 'Steel', -.012, C, .2, .8, 7), leaf((.70, -.006), (.835, -.052), .014, .0034, 'Steel', .012, C, .2, .8, 7)]
    fl = [leaf((.070, q * .010), (.070 + d, q * z), h, .0075, C, -q * c, None, .25, .75, 8, 'spike') for q in (-1, 1) for d, z, h, c in ((.058, .092, .013, .016), (.082, .052, .010, .010), (-.004, .078, .010, .010))]
    return [steel(r, 'two', 'Steel', C, (.02, .97, .5, .075, .5, 'Glow@fire')), *tongues, *fl, rod([(.013, .054), (.021, .062), (.022, .076), (.014, .092)], 8, C, .8, 10), gem(.0105, (.072, 0), 'Glow@fire', 1.9, 8), grip(-.075, .058, .0150, 'LeatherDark', 11), collar(-.082, -.070, .0155, C, .85), *[leaf((-.076, q * .006), (-.140 + abs(q) * .022, q * .030), .0125, .010 - abs(q) * .003, C, q * .006, None, .3, .7, 7, 'spike') for q in (-1, 0, 1)]]
@arm
def VoidBlade():
    """A piece is missing in the world where its heart should be; the blade stands around it in splinters."""
    K = 'Steel@black'; V_ = 'Glow@shadow'; q = [(.080, .017), (.19, .020), (.27, .040), (.27, .040), (.285, .026), (.34, .035), (.42, .056), (.50, .054), (.545, .032), (.60, .046), (.60, .046), (.615, .026), (.70, .038), (.70, .038), (.715, .019), (.80, .014), (.905, .0004)]; e = [(.080, -.017), (.16, -.019), (.215, -.036), (.215, -.036), (.235, -.024), (.33, -.034), (.40, -.058), (.49, -.056), (.56, -.030), (.655, -.044), (.655, -.044), (.668, -.024), (.745, -.034), (.745, -.034), (.758, -.015), (.82, -.010), (.905, -.0004)]
    B = pierce(steel([(a, b, c, d, .0056 * (1 - .4 * i / 16)) for i, ((a, b), (c, d)) in enumerate(zip(q, e))], 'two', K, 'Steel@violet'), round2(.0350, 18, (.450, 0))); sh = lambda p, z, h: leaf(p, z, h, .0060, K, 0, 'Steel@violet', .3, .5, 4, 'two')
    return [B, hoop(.0350, .0040, (.450, 0), V_, 6, 24, 1.5), rod([(0, -.030), (.012, -.027), (.022, -.018), (.0275, -.006), (.0275, .006), (.022, .018), (.012, .027), (0, .030)], 14, 'MarbleDark', .75, 40, (0, .450, 0)), *[line([(.450 + .024 * math.cos(a), .024 * math.sin(a)), (.450 + .036 * math.cos(a), .036 * math.sin(a))], (.0036, .0022), K, 5, 1) for a in np.radians((20, 140, 260))], *[slab((y, z), (v, w), .0026, .0056, V_) for y, z, v, w in ((.130, .0, .215, .004), (.215, .004, .270, -.006), (.270, -.006, .345, .0), (.345, 0, .413, 0), (.488, 0, .565, .006), (.565, .006, .640, -.004), (.640, -.004, .730, .002))],
            sh((.070, .004), (.096, .108), .015), sh((.070, -.004), (.052, -.092), .015), sh((.076, .010), (.146, .060), .010), sh((.066, -.010), (.120, -.070), .010), rod([(.013, .050), (.021, .060), (.020, .078), (.012, .092)], 6, K, .8, 8), grip(-.078, .056, .0148, 'LeatherDark', 12), rod([(.013, -.072), (.024, -.092), (.017, -.108), (0, -.136)], 5, K, .8, 8), gem(.0078, (-.092, 0), V_, 2.2, 6)]
@arm
def EtherealBlade():
    """Hardly there: two ribbons of clear crystal wind around a thread of light."""
    n = 40; y = np.linspace(.078, .900, n); k = (y - .078) / .822; A = .036 * np.sin(k * math.pi * 4 + .0) * np.clip(1 - k, 0, 1) ** .35; w = .0135 * (1 - k ** 3) + .0004; o = []; C = 'CrystalClear@silvery'
    for s in (-1, 1):
        r = []
        for i in range(n): a = max(i - 1, 0); b = min(i + 1, n - 1); d = np.array([y[b] - y[a], s * (A[b] - A[a])]); d /= np.linalg.norm(d); r.append((y[i] - d[1] * w[i], s * A[i] + d[0] * w[i], y[i] + d[1] * w[i], s * A[i] - d[0] * w[i], .0042 - .001 * s * math.cos(k[i] * math.pi * 4)))
        o.append(steel(r, 'spike', C, C))
    S = 'Silver'; wing = [leaf((.070 - .004 * i, s * .008), (.128 - .034 * i, s * (.112 - .014 * i)), .0125 - .0012 * i, .0040, S if i % 2 else C, -s * (.020 - .004 * i), None, .35, .6, 8, 'spike') for s in (-1, 1) for i in range(3)]
    return [*o, line([(.075, 0), (.45, 0), (.86, 0)], (.0040, .0030, .0010), 'Glow@glow', 6, 3), *wing, rod([(.012, .050), (.018, .058), (.0185, .076), (.010, .094)], 10, S, .8, 20), grip(-.070, .054, .0135, 'LeatherPale', 15), rod([(.011, -.066), (.0165, -.074), (.0165, -.082), (.010, -.090)], 10, S, .8), rod([(.008, -.086), (.0165, -.104), (.0120, -.124), (0, -.150)], 6, C, .85, 8)]

# ---- For two hands, and what is odd ----------------------------------------------------------------------------------------------------
@arm
def Greatsword():
    """A landsknecht's: leather around the unsharpened foot, hooks to catch a pike, rings beside the long cross."""
    r = [(.260, .0290, .260, -.0290, .0056), (.70, .0265, .70, -.0265, .005), (1.10, .0235, 1.10, -.0235, .004), (1.17, .016, 1.17, -.016, .003), (1.225, .0004, 1.225, -.0004, .001)]; I = 'Iron'
    lug = [leaf((.252, s * .012), (.330, s * .070), .0135, .0055, 'Steel', -s * .006, 'Silver', .3, .9, 7) for s in (-1, 1)]; ends = [line([(.082, s * .150), (.092, s * .188), (.112, s * .196), (.118, s * .180), (.106, s * .172)], (.0078, .0072, .0062, .0052, .0040), I, 8, 4) for s in (-1, 1)]
    return [steel(fine(r, 8), 'two', 'Steel', 'Silver', (0, .55, .5, .07, .5, I)), steel([(.080, .0185, .080, -.0185, .0070), (.262, .0190, .262, -.0190, .0066)], 'bar', 'LeatherDark', None), *[slab((y, -.0125), (y, .0125), .005, .0080, 'Leather') for y in (.110, .150, .190, .230)], *lug, line([(.080, -.155), (.080, 0), (.080, .155)], (.0078, .0098, .0078), I, 8, 4), *ends, *[tube([(s * (.006 + .034 * math.sin(a)), .080 + .004 * math.sin(a), .036 * math.cos(a)) for a in np.linspace(0, math.pi, 9)], .0045, 6, I) for s in (-1, 1)], rod([(.015, .062), (.021, .070), (.021, .088), (.015, .096)], 10, I, .8, 20),
            grip(-.115, .064, .0155, 'LeatherDark', 14), grip(-.300, -.125, .0150, 'Leather', 14), rod([(.0165, -.128), (.019, -.120), (.0165, -.112)], 12, I, .9), rod([(.013, -.296), (.017, -.304), (.026, -.330), (.027, -.340), (.020, -.354), (.008, -.360), (.007, -.368), (0, -.370)], 8, I, .85, 10)]
@arm
def Claymore():
    """The arms of its cross slope toward the point and end in four rings each."""
    I = 'Iron'; r = [(.092, .0310, .092, -.0310, .0056), (.50, .0280, .50, -.0280, .005), (.98, .0235, .98, -.0235, .004), (1.07, .017, 1.07, -.017, .003), (1.140, .0004, 1.140, -.0004, .001)]; arms = []
    for s in (-1, 1):
        a = steel(way([(.074, 0), (.100, s * .070), (.128, s * .142)], (.0105, .0085, .0075), (.0105, .0085, .0075), .0075, 2), 'spike', I, None); arms.append(a); e = np.array([.137, s * .166]); d = np.array([.37, s * .93]); u = np.array([-d[1], d[0]])
        for q in (d, u, -u, -d): c = e + q * .0125; arms.append(tube([(0, c[0] + .0088 * math.cos(w), c[1] + .0088 * math.sin(w)) for w in np.linspace(0, math.tau, 12, False)], .0036, 6, I, closed=True))
    return [steel(fine(r, 8), 'two', 'Steel', 'Silver', (0, .30, .5, .06, .5, I)), *arms, plate([(.056, -.016), (.056, .016), (.080, .021), (.142, 0), (.080, -.021)], .021, I, bevel=.003), grip(-.255, .062, .0150, 'WoodDark', 9, twist=False, waist=.25), *[rod([(.014, y - .005), (.0185, y - .002), (.0185, y + .002), (.014, y + .005)], 12, I, .88) for y in (-.095, -.250)], rod([(.010, -.250), (.016, -.258), (.030, -.274), (.0335, -.290), (.030, -.306), (.016, -.322), (0, -.326)], 16, I, .55), disc(.012, .042, 'Brass', 10, (0, -.290, 0), .001), knob(-.329, .0075, 'Brass', 1., 8)]
@arm
def BastardSword():
    """A hand and a half: an S for a cross, a ring for the finger, a long pommel shaped like the stopper of a flask."""
    S = 'Steel'; r = [(.086, .0265, .086, -.0265, .0052), (.40, .0235, .40, -.0235, .005), (.80, .0165, .80, -.0165, .0042), (.93, .0115, .93, -.0115, .0034), (1.020, .0004, 1.020, -.0004, .001)]
    return [steel(fine(r, 9), 'flat', 'Steel', 'Silver'), slab((.10, 0), (.30, 0), .009, .0053, 'Iron'), line([(.040, -.122), (.052, -.112), (.074, -.075), (.080, 0), (.086, .075), (.108, .112), (.120, .122)], (.0088, .0080, .0070, .0088, .0070, .0080, .0088), 'Iron', 8, 4), *[place(knob(0, .0115, 'Iron', 1., 10), (0, y, z)) for y, z in ((.036, -.126), (.124, .126))], tube([(.004 + .040 * math.sin(a), .080, .036 * math.cos(a)) for a in np.linspace(0, math.pi, 11)], .0042, 6, 'Iron'), rod([(.014, .062), (.0195, .070), (.020, .086), (.014, .096)], 10, 'Iron', .8, 20),
            grip(-.075, .064, .0155, 'LeatherDark', 11), rod([(.0165, -.084), (.019, -.077), (.0165, -.070)], 12, 'Brass', .85), grip(-.182, -.080, .0135, S, 18, waist=-.12), rod([(.011, -.180), (.0145, -.186), (.013, -.192), (.022, -.226), (.0215, -.240), (.012, -.250), (.008, -.256), (0, -.259)], 8, 'Iron', .85, 10)]
@arm
def SoulReaper():
    """The blade of a scythe on the grip of a sword; the skull of its first harvest holds it."""
    K = 'Steel@black'; P = [(.105, 0), (.30, .030), (.52, .046), (.74, .010), (.90, -.085), (.985, -.215), (1.000, -.350)]; w = way(P, (.016, .021, .030, .036, .034, .020, .0004), (.016, .026, .038, .048, .042, .022, .0004), (.0070, .0068, .0062, .0056, .0048, .0036, .001), 5); q = lambda i, a, b, h: leaf(((w[i][0] * .8 + w[i][2] * .2), (w[i][1] * .8 + w[i][3] * .2)), (w[i][0] + a, w[i][1] + b), h, .0045, K, 0, 'Silver', .1, .9, 5)
    ribs = [line([(.082 - i * .004, s * .008), (.085 + i * .026, s * (.052 + .010 * i)), (.128 + i * .030, s * (.050 + .012 * i))], (.0085, .0065, .0010), 'Bone', 7, 4) for s in (-1, 1) for i in (0, 1)]
    return [steel(w, 'one', K, 'Silver', (.06, .90, .30, .050, .5, 'Glow@death')), q(10, .085, .050, .015), q(15, .105, .045, .017), q(20, .105, .020, .016), *skull(.092, 0, .034, 'Bone', 'Glow@death'), *ribs, rod([(.012, .046), (.019, .052), (.017, .066), (.012, .072)], 10, 'Bone', .85, 20), grip(-.085, .050, .0150, 'LeatherDark', 11),
            *[rod([(.009, y - .013), (.0165, y - .009), (.0125, y), (.0165, y + .009), (.009, y + .013)], 8, 'Bone', .85, 20) for y in (-.096, -.121, -.146)], *[leaf((y, .006), (y - .012, .030), .0065, .0040, 'Bone', 0, None, .2, .9, 4, 'spike') for y in (-.096, -.121, -.146)], leaf((-.150, 0), (-.245, -.018), .0135, .0110, K, .006, None, .2, .8, 7, 'spike')]

# ---- One of a pair -----------------------------------------------------------------------------------------------------------------------
@arm
def TwinBlades():
    """A butterfly sword: short, broad, with a bow for the knuckles and a hook to catch with."""
    r = [(.074, .0225, .074, -.0225, .0054), (.20, .0225, .20, -.0260, .005), (.33, .0225, .33, -.0340, .0046), (.395, .0210, .395, -.0330, .004), (.445, .0165, .445, -.0170, .003), (.475, .0105, .475, .0098, .001)]; B = 'Brass'
    return [steel(r, 'one', 'Steel', 'Silver', (0, .62, .18, .06, .5, 'Iron'), 4), line([(.066, .008), (.066, -.040), (.052, -.066), (.0, -.070), (-.050, -.062), (-.074, -.034), (-.078, .006)], (.0085, .0085, .0080, .0075, .0075, .0075, .0080), B, 8, 4, 0, .75), line([(.066, .0), (.066, .036), (.086, .052), (.128, .047)], (.0090, .0085, .0075, .0045), B, 8, 4), plate([(.056, -.027), (.056, .027), (.078, .027), (.090, 0), (.078, -.027)], .018, B, bevel=.002), grip(-.072, .060, .0155, 'WoodRed', 8, twist=False), rod([(.010, -.070), (.0175, -.077), (.0175, -.086), (.010, -.093), (0, -.094)], 12, B, .85)]
@arm
def PairedSwords():
    """Hook swords, never carried but in pairs: a crook at the end, a moon before the fist, a spike behind."""
    P = [(.080, 0), (.42, 0), (.70, .002), (.79, -.004), (.838, -.034), (.838, -.076), (.806, -.102), (.770, -.092)]; w = way(P, (.0165, .0165, .0165, .0170, .0165, .0150, .0110, .0010), (.0165, .0165, .0165, .0160, .0140, .0125, .0100, .0010), (.0048, .0046, .0044, .0042, .004, .0036, .003, .001), 6); I = 'Iron'
    return [steel(w, 'two', 'Steel', 'Silver', (.0, .62, .5, .08, .5, I)), moon(.095, .090, .038, (-.004, -.034), .0036, math.pi / 2, 'Steel', 'Silver', 23), *[line([(y, .0), (y * 1.02, -.040), (y * 1.02, -.092)], (.0085, .0062, .0062), I, 7, 3) for y in (.066, -.074)], rod([(.012, .054), (.0185, .060), (.0185, .074), (.012, .086)], 10, I, .7, 20), grip(-.068, .058, .0145, 'Cloth@crimson', 12), rod([(.010, -.064), (.0165, -.070), (.0165, -.080), (.010, -.086)], 10, I, .8, 20), leaf((-.082, 0), (-.175, 0), .0120, .0060, 'Steel', 0, 'Silver', .15, .85, 6)]
@arm
def DoubleScimitars():
    """A shamshir: hardly more than a claw of steel, bent like the new moon, with a lion's-head grip."""
    G = 'Gold'; r = [(.080, .0165, .080, -.0170, .0046), (.35, .0165, .35, -.0165, .0044), (.60, .0135, .60, -.0140, .0038), (.78, .008, .78, -.0085, .003), (.910, .0004, .910, -.0004, .001)]
    return [steel(bent(fine(r, 28), .10, .82), 'one', 'Steel@blued', 'Silver', (.06, .72, .30, .06, .5, G)), line([(.072, -.060), (.070, 0), (.072, .060)], (.0050, .0085, .0050), G, 8, 3), *[place(knob(0, .0105, G, 1., 8), (0, .072, s * .064)) for s in (-1, 1)], plate([(.128, 0), (.096, .010), (.078, .013), (.062, .013), (.040, 0), (.062, -.013), (.078, -.013), (.096, -.010)], .021, G, bevel=.002), line([(.060, 0), (.02, .001), (-.03, .0), (-.066, -.004), (-.086, -.016)], (.0145, .0150, .0140, .0145, .0160), 'Bone', 10, 4, 0, .8),
            line([(-.074, -.006), (-.092, -.024), (-.096, -.044), (-.090, -.058)], (.0175, .0185, .0150, .0060), G, 9, 4, 0, .85), *[gem(.0032, (-.090, -.036), 'Glow@blood', .8, 6, 1., s * .0140) for s in (-1, 1)], hoop(.0100, .0022, (-.112, -.022), G, 5, 10), *tassel((-.120, -.022), .09, 'Cloth@blued')]
@arm
def DualDaggers():
    """Bent once this way and once that; an S across, a ring to spin it by."""
    P = [(.066, .0), (.12, -.010), (.19, -.012), (.26, .008), (.335, .048)]; B = 'Steel@blued'
    return [steel(way(P, (.0135, .0125, .0140, .0120, .0004), (.0150, .0150, .0195, .0150, .0004), (.0050, .0048, .0044, .0036, .001), 5), 'two', B, 'Silver', None), line([(.100, -.060), (.082, -.054), (.066, -.030), (.062, 0), (.058, .030), (.042, .054), (.024, .060)], (.0025, .0052, .0066, .0076, .0066, .0052, .0025), B, 8, 4), rod([(.012, .048), (.0175, .054), (.0175, .066), (.012, .078)], 8, B, .75, 10), grip(-.066, .052, .0140, 'Cloth@black', 11), hoop(.0190, .0050, (-.088, 0), B, 8, 18), collar(-.074, -.060, .0145, B, .85)]

# ---- Daggers -------------------------------------------------------------------------------------------------------------------------------
@arm
def Dagger():
    r = [(.066, .0190, .066, -.0190, .0048), (.17, .0170, .17, -.0170, .0044), (.25, .0110, .25, -.0110, .0036), (.310, .0004, .310, -.0004, .001)]; I = 'Iron'
    return [steel(r, 'two', 'Steel', 'Silver', (0, .55, .5, .08, .5, I), 3), line([(.062, -.052), (.062, 0), (.062, .052)], (.0062, .0076, .0062), I, 8, 3), *[place(knob(0, .0098, I, 1., 10), (0, .062, s * .055)) for s in (-1, 1)], rod([(.013, .048), (.018, .054), (.018, .066), (.012, .074)], 10, I, .75, 20), grip(-.056, .052, .0140, 'Leather', 9), *wheel(-.074, .0200, .0180, I)]
@arm
def Dirk():
    """Highland: no cross at all, a grip carved in knots, and a long single-edged taper."""
    r = [(.060, .0185, .060, -.0200, .0056), (.18, .0150, .18, -.0180, .005), (.30, .0100, .30, -.0125, .0042), (.385, .0030, .385, .0024, .001)]; k = [(.010, -.062), (.0140, -.058), (.0125, -.046), (.0146, -.030), (.0153, -.012), (.0148, .006), (.0130, .022), (.0150, .034), (.0195, .046), (.0205, .058), (.0170, .063), (.010, .064)]
    x = [tube([(.84 * float(np.interp(y, [b for a, b in k], [a for a, b in k])) * math.sin(s * a + p), y, float(np.interp(y, [b for a, b in k], [a for a, b in k])) * math.cos(s * a + p)) for a in np.linspace(0, math.tau, 17) for y in [-.034 + .054 * a / math.tau]], .0019, 4, 'WoodDark') for s in (-1, 1) for p in (0, math.pi)]
    return [steel(fine(r, 8), 'one', 'Steel', 'Silver', (0, .80, .20, .06, .5, 'Iron')), rod(k, 12, 'WoodDark', .84), collar(.050, .066, .0212, 'Brass', .84), *x, *[rivet((s * .0126, y, 0), (s, 0, 0), .0036, 'Brass') for s in (-1, 1) for y in (-.030, -.007, .016)], rod([(.012, -.060), (.0235, -.066), (.0245, -.078), (.0215, -.083), (.0, -.084)], 14, 'Brass', .84, 25), rod([(.0110, -.082), (.0100, -.088), (.005, -.092), (0, -.092)], 8, 'CrystalClear@violet', .84, 5)]
@arm
def Stiletto():
    """A needle: three fingers of turned steel and nothing to cut with."""
    S = 'Steel'; r = [(.076, .0072, .076, -.0072, .0066), (.20, .0054, .20, -.0054, .0050), (.395, .0004, .395, -.0004, .0004)]
    return [steel(fine(r, 6), 'spike', S, None), rod([(.006, .064), (.0105, .068), (.0085, .074), (.0110, .080), (.0070, .086)], 10, S), line([(.060, -.046), (.060, 0), (.060, .046)], (.0040, .0062, .0040), S, 8, 2), *[place(knob(0, .0088, S, 1., 12), (0, .060, s * .048)) for s in (-1, 1)], rod([(.008, -.056), (.0105, -.052), (.0085, -.046), (.0095, -.042), (.0138, -.016), (.0142, .0), (.0138, .016), (.0095, .042), (.0085, .046), (.0110, .052), (.008, .058)], 14, 'Steel@black', 1., 30), *[rod([(.0125, y - .003), (.0152, y), (.0125, y + .003)], 14, S) for y in (-.018, .0, .018)], knob(-.066, .0135, S, 1., 14), knob(-.080, .0050, S, 1., 8)]
@arm
def Kris():
    """Seven waves, a foot that spreads to one side, and a grip like a pistol's."""
    n = 32; k = np.linspace(0, 1, n); y = .082 + .298 * k; s = .0105 * np.sin(k * math.tau * 3.5) * np.clip(k * 6, 0, 1) * (1 - .35 * k); w = .0165 * (1 - k ** 2.2 * .55) * np.clip((1 - k) * 7, .02, 1); r = [(a, b + c, a, b - c, .0046 * (1 - .4 * q)) for a, b, c, q in zip(y, s, w, k)]
    foot = [(.066, -.046), (.066, .030), (.074, .026), (.092, .0150), (.100, .0), (.092, -.0165), (.084, -.030), (.078, -.050)]; G = 'Gold'
    return [steel(r, 'two', 'Steel@black', 'Silver'), plate(foot, .0110, 'Steel@black', bevel=.002), rod([(.008, .046), (.0155, .052), (.0185, .058), (.0155, .064), (.009, .068)], 12, G, .85), line([(.054, 0), (.03, .003), (.0, .004), (-.03, .0), (-.055, -.012), (-.072, -.032), (-.076, -.050)], (.0110, .0135, .0140, .0150, .0175, .0150, .0080), 'WoodRed', 10, 4, 0, .85), line([(-.066, -.024), (-.074, -.038), (-.078, -.054)], (.0165, .0150, .0085), G, 10, 3, 0, .86), collar(.040, .048, .0140, G, .85)]
@arm
def ParryingDagger():
    """A sword breaker: the other man's blade goes between its teeth, and does not come out whole."""
    S = 'Steel'; o = [(.066, .0175), (.066, -.0230)]; y = .092; o.append((.090, -.0230))
    for i in range(9): o += [(y, -.0040), (y + .0085, -.0040), (y + .0075, -.0235 + i * .0006), (y + .0190, -.0255 + i * .0006), (y + .0200, -.0190 + i * .0006)]; y += .0225
    o += [(y, -.0040), (y + .004, -.0160), (y + .040, -.0110), (.375, .0110), (y + .020, .0175)]
    return [plate(o, .0090, S, bevel=.0014), slab((.090, .0095), (.300, .0095), .0040, .0052, 'Iron'), line([(.098, -.098), (.076, -.076), (.062, -.040), (.062, 0), (.062, .040), (.076, .076), (.098, .098)], (.0046, .0056, .0064, .0076, .0064, .0056, .0046), 'Iron', 8, 4), *[place(knob(0, .0088, 'Iron', 1., 10), (0, .102, s * .100)) for s in (-1, 1)], tube([(.004 + .038 * math.sin(a), .064, .034 * math.cos(a)) for a in np.linspace(0, math.pi, 11)], .0042, 6, 'Iron'), rod([(.013, .046), (.019, .053), (.019, .068), (.013, .076)], 10, 'Iron', .75, 20), grip(-.060, .050, .0140, S, 16), rod([(.009, -.058), (.0145, -.064), (.0210, -.078), (.0180, -.090), (.0, -.096)], 8, 'Iron', .9, 10)]
@arm
def PoisonedFangDagger():
    """A serpent bites its own hilt: the fang comes out of the open mouth, its groove full of venom."""
    G = 'Scales@greenish'; F = [(.070, .004), (.13, .012), (.20, .010), (.27, -.012), (.330, -.058)]; R = (.0170, .0165, .0135, .0085, .0006); top = line([(.050, .012), (.078, .026), (.112, .036), (.134, .030)], (.0170, .0175, .0110, .0050), G, 9, 4, 0, .95); low = line([(.050, -.010), (.074, -.026), (.100, -.040), (.118, -.046)], (.0150, .0120, .0085, .0040), G, 9, 4, 0, .95)
    coil = tube([(.0092 * math.sin(a) * .9, -.082 + .132 * i / 60, .0092 * math.cos(a)) for i in range(61) for a in [i / 60 * math.tau * 5]], .0085, 7, G); tail = line([(-.076, .008), (-.096, .010), (-.116, -.002), (-.118, -.022), (-.104, -.028), (-.098, -.018)], (.0090, .0085, .0070, .0055, .0038, .0010), G, 7, 4)
    return [line(F, R, 'Bone', 9, 5, 0, .72), *[line([(y, z + .001, s * x) for (y, z), x in zip(F[:4], (.0122, .0119, .0098, .0062))], (.0022, .0024, .0020, .0008), 'Glow@death', 5, 5) for s in (-1, 1)], top, low, *[line([(.116, .032, s * .007), (.124, .018, s * .007), (.120, .008, s * .006)], (.0042, .0030, .0004), 'Bone', 6, 3) for s in (-1, 1)], *[gem(.0050, (.082, .031), 'Glow@star', .7, 7, 1.3, s * .0135) for s in (-1, 1)], rod([(.012, .036), (.0195, .044), (.0190, .060), (.012, .068)], 10, G, .9), coil, rod([(.0085, -.080), (.0110, -.060), (.0110, .030), (.0085, .050)], 8, 'LeatherDark', .9), tail, *[rod([(0, -.0085), (.0036, -.0050), (.0034, -.0010), (.0004, .0075)], 7, 'Glow@death', 1., 40, (0, .322, -.058))]]
@arm
def ShadowDagger():
    """Darkness that keeps its shape only toward the point; behind, it blows away."""
    K = 'Steel@black'; V_ = 'Glow@shadow'; r = [(.064, .0150, .064, -.0150, .0050), (.12, .0190, .12, -.0170, .0050), (.20, .0180, .20, -.0170, .0046), (.28, .0110, .28, -.0125, .0036), (.375, -.0040, .375, -.0046, .001)]; wisp = lambda p, q, h, c: leaf(p, q, h, .0042, K, c, 'Steel@violet', .25, .9, 9)
    return [steel(r, 'two', K, 'Steel@violet', (.06, .84, .5, .05, .5, V_), 4), wisp((.215, .008), (.110, .062), .0125, -.018), wisp((.150, .008), (.042, .074), .0120, -.022), wisp((.185, -.008), (.086, -.058), .0115, .018), wisp((.120, -.006), (.018, -.070), .0110, .022), rod([(.013, .040), (.019, .050), (.018, .066), (.011, .080)], 6, K, .75, 8), gem(.0070, (.060, 0), V_, 2.1, 6), grip(-.066, .044, .0138, 'Cloth@black', 12), line([(-.060, 0), (-.084, .002), (-.108, -.012), (-.112, -.034), (-.096, -.044), (-.084, -.034)], (.0130, .0125, .0090, .0065, .0040, .0008), K, 8, 4), collar(-.070, -.060, .0148, 'Steel@violet', .85)]
@arm
def BloodlettingKnife():
    """A surgeon's fleam grown long: lancets on its side open the vein, a channel leads what flows to a bowl at the grip."""
    B = 'Brass'; r = [(.062, .0110, .062, -.0110, .0050), (.16, .0100, .16, -.0105, .0046), (.26, .0085, .26, -.0095, .004), (.325, .0055, .325, -.0060, .003), (.365, .0004, .365, -.0004, .001)]; thorn = [plate([(y - .030, -.006), (y + .016, -.006), (y + .010, -.020), (y - .004, -h), (y - .016, -.024)], .0075, 'Steel', .0045) for y, h in ((.150, .050), (.215, .043), (.275, .035))]
    bowl = rod([(.006, .054), (.020, .056), (.030, .066), (.0325, .078), (.0305, .078), (.028, .068), (.019, .060), (.006, .058), (.006, .054)], 16, B, .85, 35)
    return [steel(fine(r, 7), 'two', 'Steel', 'Silver', (.0, .86, .5, .13, .6, 'Steel@crimson')), *thorn, bowl, rod([(.004, .066), (.0275, .0672), (.004, .0690), (.004, .066)], 16, 'Steel@crimson', .85), *scales(-.088, .054, -.0125, .0125, 'Bone', .0100, 3, .0035, B), *[rod([(0, -.0060), (.0030, -.0030), (.0026, .0005), (.0003, .0065)], 6, 'Glow@blood', 1., 40, (0, y - .004, -h + .001)) for y, h in ((.150, .050),)], rod([(.008, .046), (.0165, .048), (.0165, .055), (.008, .058)], 12, B, .8), rod([(.012, -.094), (.0170, -.090), (.0170, -.084), (.012, -.080)], 12, B, .75), hoop(.0085, .0022, (-.100, 0), B, 5, 10)]
@arm
def RitualKnife():
    """Chipped from black glass for an altar: a golden sun looks on, feathers hang from the grip."""
    n = 15; y = np.linspace(.070, .335, n); w = [.0315 * math.sin(math.pi * (.18 + .82 * k)) ** .8 * (1 - .15 * k) for k in np.linspace(0, 1, n)]; r = [(a + rnd(-.003, .003), h + (rnd(-.0038, .0012) if h > .004 else 0), a + rnd(-.003, .003), -h - (rnd(-.0038, .0012) if h > .004 else 0), .0078 * (.75 + .25 * (i % 2))) for i, (a, h) in enumerate(zip(y, w))]; r[-1] = (.342, .0004, .342, -.0004, .001); G = 'Gold'
    o = [steel(r, 'two', 'MarbleDark', 'CrystalClear@black'), plate(star(12, .036, .0265, (.062, 0)), .0150, G, bevel=.0015), disc(.0225, .0215, G, 18, (0, .062, 0), .002)]
    for s in (-1, 1): x = s * .0135; o += [gem(.0038, (.067, q * .0085), 'CrystalClear@greenish', .6, 7, 1., x) for q in (-1, 1)] + [slab((.0535, -.0070), (.0535, .0070), .0032, .0012, 'Iron@black', x * .93), slab((.058, 0), (.066, 0), .0034, .0014, G, x)]
    o += [line([(.050, 0), (.02, .002), (-.02, .001), (-.060, -.004), (-.078, -.006)], (.0125, .0140, .0145, .0150, .0165), 'WoodRed', 10, 3, 0, .86), *[place(collar(a, a + .007, .0168, G, .88), (0, 0, z)) for a, z in ((.030, .0012), (-.054, -.0032))], rod([(.012, -.074), (.0195, -.078), (.0200, -.090), (.012, -.096), (0, -.097)], 12, G, .85, 25, (0, 0, -.006))]
    return o + [leaf((-.086, -.006 + z), (-.086 - L, -.010 + z * 3.4), .0105, .0016, m, c, None, .5, .3, 7, 'spike') for z, L, m, c in ((-.008, .100, 'Cloth@crimson', .008), (.0, .125, 'Cloth@greenish', .0), (.008, .095, 'Cloth@crimson', -.008))]
@arm
def FrostbiteDagger():
    """Broken out of a glacier; it never thaws, and the hand that holds it needs the fur."""
    C = 'CrystalClear@frost'; I = 'Steel@silvery'; r = [(.066, .0200, .066, -.0180, .0125), (.13, .0245, .115, -.0205, .0130), (.21, .0165, .235, -.0185, .0105), (.30, .0100, .285, -.0100, .0070), (.385, -.0010, .385, -.0016, .001)]; shard = lambda p, q, h, t: leaf(p, q, h, t, C, 0, None, .55, .75, 5, 'spike')
    return [steel(r, 'spike', C, C), steel([(.100, .0026, .100, -.0026, .0132), (.20, .0022, .20, -.0022, .0118), (.335, .0004, .335, -.0004, .0052)], 'bar', 'Glow@frost', None), shard((.064, .010), (.180, .052), .0125, .0095), shard((.064, -.010), (.152, -.054), .0115, .0090), shard((.060, .008), (.100, .076), .0095, .0080), shard((.060, -.008), (.080, -.074), .0090, .0080), shard((.068, .020), (.045, .042), .0062, .0055), shard((.068, .040), (.048, .062), .0050, .0045), shard((.068, -.020), (.043, -.042), .0062, .0055), shard((.066, -.040), (.048, -.062), .0050, .0045),
            rod([(.012, .042), (.0200, .050), (.0215, .066), (.014, .082)], 7, I, .85, 8), grip(-.062, .046, .0148, 'FurBrown', 6, .9, .1, False), collar(-.072, -.060, .0160, I, .88), shard((-.066, 0), (-.128, .0), .0145, .0120), shard((-.066, .006), (-.100, .024), .0080, .0070), shard((-.066, -.006), (-.096, -.022), .0075, .0070)]
@arm
def Katars():
    """The fist holds the bars, and the blade goes where the fist goes."""
    I = 'Iron'; G = 'Brass'; r = [(.066, .0400, .066, -.0400, .0056), (.15, .0310, .15, -.0310, .0054), (.29, .0185, .29, -.0185, .0056), (.29, .0185, .29, -.0185, .0060), (.33, .0135, .33, -.0135, .0058), (.385, .0004, .385, -.0004, .001)]
    side = [plate([(-.165, s * .0520), (-.165, s * .0640), (-.02, s * .0555), (.074, s * .0555), (.080, s * .0400), (.060, s * .0400), (.050, s * .0465), (-.02, s * .0465)], .0110, I, bevel=.002) for s in (-1, 1)]
    return [steel(r, 'two', 'Steel', 'Silver', (.04, .66, .5, .05, .5, I)), *side, plate([(.052, -.0520), (.052, .0520), (.074, .0520), (.092, .020), (.112, 0), (.092, -.020), (.074, -.0520)], .0150, G, bevel=.002), *[line([(y, -.049), (y, -.030), (y, 0), (y, .030), (y, .049)], (.0062, .0072, .0098, .0072, .0062), G, 10, 3) for y in (-.012, .012)], *[place(knob(0, .0085, G, 1., 10), (0, -.166, s * .058)) for s in (-1, 1)], *[rivet((x * .0055, y, s * .0510), (x, 0, 0), .0040, G) for s in (-1, 1) for x in (-1, 1) for y in (-.012, .012, -.080)]]
@arm
def Sai():
    """Three prongs, all blunt but for their points: made to catch a sword and twist."""
    I = 'Iron'; S = 'Steel'; return [rod([(.0100, .050), (.0108, .074), (.0090, .16), (.0072, .30), (.0050, .375), (0, .398)], 8, S, 1., 10), line([(.150, -.066), (.122, -.056), (.092, -.049), (.070, -.034), (.062, 0), (.070, .034), (.092, .049), (.122, .056), (.150, .066)], (.0015, .0058, .0070, .0078, .0098, .0078, .0070, .0058, .0015), S, 8, 4), rod([(.0110, .044), (.0170, .052), (.0175, .066), (.0110, .080)], 8, S, .85, 10), grip(-.080, .048, .0128, 'Cloth@crimson', 12, .95), rod([(.0100, -.078), (.0140, -.084), (.0170, -.096), (.0120, -.106), (0, -.110)], 8, S, 1., 10)]
@arm
def Kama():
    """A small sickle for rice and for soldiers: a wooden handle, the blade square across its end."""
    P = [(.262, .016), (.266, -.030), (.264, -.085), (.246, -.140), (.212, -.186)]; I = 'Iron'
    return [steel(way(P, (.0150, .0140, .0125, .0095, .0004), (.0150, .0180, .0185, .0130, .0004), (.0050, .0046, .0042, .0034, .001), 5), 'one', 'Steel', 'Silver'), line([(-.175, .004), (-.10, .0), (0, .0), (.10, .0), (.20, .0), (.288, .002)], (.0165, .0150, .0145, .0145, .0150, .0155), 'WoodPale', 10, 3, 0, .82), rod([(.0165, .232), (.0180, .235), (.0180, .247), (.0165, .250)], 12, I, .84), rod([(.0165, .276), (.0180, .279), (.0180, .290), (.0120, .295), (0, .295)], 12, I, .84), rivet((.0140, .262, 0), (1, 0, 0), .0055, I), rivet((-.0140, .262, 0), (-1, 0, 0), .0055, I), grip(-.065, .062, .0155, 'Rope', 13, .85, .0), rod([(0, -.186), (.0160, -.184), (.0185, -.178), (.0175, -.166), (.0150, -.163)], 12, I, .84, 40, (0, 0, .004))]
@arm
def ThrowingKnives():
    """One piece of steel, heavy toward its point, a cord around its tail."""
    r = [(.036, .0090, .036, -.0090, .0036), (.075, .0085, .075, -.0085, .0036), (.135, .0165, .135, -.0165, .0036), (.175, .0205, .175, -.0205, .0034), (.205, .0165, .205, -.0165, .003), (.255, .0004, .255, -.0004, .001)]; S = 'Steel'
    return [steel(r, 'two', S, 'Silver', None, 4), steel([(-.070, .0085, -.070, -.0085, .0036), (.0, .0100, .0, -.0100, .0036), (.040, .0090, .040, -.0090, .0036)], 'bar', S, None, None, 3), hoop(.0125, .0042, (-.080, 0), S, 8, 16, .85), grip(-.056, .046, .0112, 'Cloth@black', 12, .62), *[disc(.0045, .0076, 'Iron', 10, (0, y, 0)) for y in (.150, .172)], *[leaf((.058, s * .004), (.086, s * .024), .0062, .0034, S, 0, 'Silver', .2, .8, 4) for s in (-1, 1)]]
@arm
def Shuriken():
    """Four hooked points; it is held between the fingers, so its middle lies beyond them."""
    P = []; c = (.070, 0)
    for i in range(4):
        a = math.pi / 2 * i; P += [(c[0] + R * math.cos(a + d), R * math.sin(a + d)) for R, d in ((.0640, .0), (.0420, .20), (.0290, .46), (.0245, .80), (.0275, 1.10), (.0400, 1.36))]
    return [plate(P, .0056, 'Steel', .0052), disc(.0200, .0072, 'Iron@black', 20, (0, *c), .0004, .0085), hoop(.0088, .0022, c, 'Steel', 6, 18), hoop(.0200, .0014, c, 'Steel', 5, 20, 2.4), *[disc(.0026, .0088, 'Brass', 7, (0, c[0] + .0145 * math.cos(a), .0145 * math.sin(a))) for a in np.radians((45, 135, 225, 315))]]
@arm
def Chakram():
    """A ring with its edge outside, held where a strap spares the fingers."""
    c = .134; o = lathe([(.106, .0024), (.110, .0036), (.121, .0036), (.1370, 0), (.121, -.0036), (.110, -.0036), (.106, -.0024), (.106, .0024)], 48, mat='Steel', angle=8)
    for p in o.data.polygons:
        if math.hypot(p.center.x, p.center.y) > .124: p.material_index = 1
    o.data.materials.append(mat('Silver')); o.data.transform(Matrix.Rotation(math.pi / 2, 4, 'Y')); place(o, (0, c, 0)); w = [(c - .1185 * math.cos(a), .1185 * math.sin(a)) for a in np.linspace(-.42, .42, 25)]; h = line(w, [.0158 * (1 + .07 * math.cos(math.pi * i)) for i in range(25)], 'LeatherDark', 8, 1, 0, .50)
    return [o, h, *[line([(c - .1185 * math.cos(a) - .016 * math.cos(a), .1185 * math.sin(a) + .016 * math.sin(a)), (c - .1185 * math.cos(a) + .016 * math.cos(a), .1185 * math.sin(a) - .016 * math.sin(a))], .0052, 'Brass', 8, 1, 0, 1.6) for a in (-.44, .44)], hoop(.1150, .0014, (c, 0), 'Brass', 5, 48, 3.0), *[disc(.0040, .0096, 'Brass', 8, (0, c - .1150 * math.cos(a), .1150 * math.sin(a))) for a in np.linspace(.9, math.tau - .9, 9)]]
@arm
def BrokenBottle():
    """What is left after a word too many in a tavern."""
    n = 18; jag = [.055, .012, -.006, .020, .044, .010, -.012, .004, .030, .078, .040, .006, -.010, .018, .050, .016, -.004, .024]; p = [(.0150, -.082), (.0180, -.080), (.0180, -.068), (.0145, -.064), (.0140, .020), (.0175, .044), (.0300, .070), (.0400, .092), (.0420, .112), (.0420, .140), (.0392, .140), (.0392, .112), (.0370, .094), (.0275, .073), (.0145, .046), (.0105, .020), (.0105, -.082), (.0150, -.082)]
    o = lathe(p, n, mat='Glass@greenish', angle=20); c = co(o); a = np.arctan2(c[:, 1], c[:, 0]); k = np.round(a / math.tau * n).astype(int) % n; top = c[:, 2] > .13; c[top, 2] += np.array(jag)[k[top]]; put(o, c); o.data.transform(Matrix.Rotation(-math.pi / 2, 4, 'X')); return [clean(o, 'y', 18), grip(-.052, .036, .0170, 'Linen', 6, .97, .04), line([(-.050, .010), (-.066, .020), (-.090, .019), (-.108, .026)], (.0035, .0050, .0060, .0020), 'Linen', 5, 3, 0, .6)]
@arm
def HuntingKnife():
    """A broad clipped point, a saw on its back, and a grip of antler."""
    r = [(.066, .0190, .066, -.0190, .0050), (.082, .0190, .082, -.0200, .0050)]; y = .082
    for i in range(7): r += [(y + .0095, .0190, y + .0095, -.0200 - .0004 * i, .0048), (y + .0100, .0140, y + .0100, -.0200 - .0004 * i, .0048)]; y += .0110
    r += [(y + .002, .0190, y + .002, -.0235, .0046), (.195, .0185, .200, -.0250, .0044), (.225, .0085, .235, -.0205, .0036), (.255, .0020, .262, -.0110, .0026), (.290, .0010, .290, .0004, .001)]; B = 'Brass'
    return [steel(r, 'one', 'Steel', 'Silver'), plate([(.054, -.0360), (.054, .0220), (.066, .0220), (.066, -.0300), (.074, -.0400), (.068, -.0450)], .0165, B, bevel=.002), line([(.056, .0), (.03, .001), (.0, -.001), (-.03, .0), (-.055, .004), (-.078, .010)], (.0145, .0132, .0150, .0142, .0165, .0215), 'Bone', 9, 3, 0, .80), *[line([(y0, z, x), (y1, z * .7, x)], (.0022, .0010), 'Leather', 5, 2) for y0, y1, z, x in ((.036, -.010, .005, .0086), (.010, -.050, -.004, .0098), (.030, -.040, .004, -.0088), (-.004, -.056, -.006, -.0098))], collar(.044, .056, .0152, B, .82), rod([(0, -.088), (.0150, -.086), (.0185, -.080), (.0215, -.076)], 9, 'Bone', .80, 30, (0, 0, .010))]
run()
