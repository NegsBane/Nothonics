"""Tools for the works and the buildings: everything is gathered as plain arrays and becomes one mesh for each named part.

    from WorksKit import *
    begin(3)                                  # empty, luck number 3
    bm((0, 0, 0), (0, 0, 2), .2, .2)          # a beam from point to point
    with at((0, 0, 1), turn=(0, 0, 30)): ...  # moves all that is made inside
    with part('wheel', (0, 0, 1)): ...        # a node of its own that turns around this point
    done('Works/Forge_1')
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import kit
from contextlib import contextmanager

class Bag:
    def __init__(b, name, pivot=(0, 0, 0)): b.name, b.pivot, b.V, b.C, b.K, b.U, b.M, b.A, b.n, b.solid = name, pivot, [], [], [], [], [], [], 0, True
far = [False]; dim = [None]; bags = []; marks = []; T = [Matrix.Identity(4)]; now = [None]; stones = {}; solids = []; opens = []; finish = [None]

def begin(seed=1):
    dim[0] = None; reset(seed); bags.clear(); marks.clear(); stones.clear(); solids.clear(); opens.clear(); T[:] = [Matrix.Identity(4)]; now[0] = Bag('body'); bags.append(now[0])
@contextmanager
def at(p=(0, 0, 0), turn=(0, 0, 0), scale=1.):
    s = (scale,) * 3 if isinstance(scale, (int, float)) else scale
    T.append(T[-1] @ Matrix.Translation(p) @ Euler([math.radians(q) for q in turn]).to_matrix().to_4x4() @ Matrix.Diagonal((*s, 1)))
    try: yield
    finally: T.pop()
@contextmanager
def part(name, pivot):
    """pivot: in the space where it is made."""
    old = now[0]; now[0] = Bag(name, tuple(T[-1] @ Vector(pivot))); bags.append(now[0])
    try: yield
    finally: now[0] = old
def mark(name, p, turn=None):
    """turn: also says where the front looks, 0 is -y."""
    marks.append((name, tuple(T[-1] @ Vector(p))) if turn is None else (name, tuple(T[-1] @ Vector(p)), math.atan2(T[-1][1][0], T[-1][0][0]) + math.radians(turn)))
def hexa(P):
    """Something that people bump into (see RoomKit.py): four corners below, against the clock from above, then the four over them; or as many of both."""
    n = len(P) // 2; far[0] or solids.append(([tuple(T[-1] @ Vector(q)) for q in P], [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))] + [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]))
def sol(size, p=(0, 0, 0), turn=(0, 0, 0)):
    """A box of that sort around p."""
    x, y, z = [q / 2 for q in size]
    with at(p, turn): hexa([(a * x, b * y, c * z) for c in (-1, 1) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])

def reshape(f):
    """Moves every point made so far, also of what people bump into. f: takes and gives points as n x 3."""
    g = lambda p: tuple(float(q) for q in f(np.array([p], float))[0])
    for b in bags: b.V[:] = [f(np.array(v, float)) for v in b.V]; b.pivot = g(b.pivot)
    marks[:] = [(m[0], g(m[1]), *m[2:]) for m in marks]; solids[:] = [([g(p) for p in P], F) for P, F in solids]
def lift(a, b, dz):
    """Makes room for heads: what is higher than b goes up by dz, and what is between a and b gets longer."""
    reshape(lambda V: V + np.array([0, 0, 1.]) * (dz * np.clip((V[:, 2:] - a) / (b - a), 0, 1)))

def add(V, F, U, mat, angle=61., M=None):
    """V: n x 3. F: tuples of points, against the clock from outside. U: one uv for each corner. M: a matrix before the present place."""
    b = now[0]; m = T[-1] @ M if M is not None else T[-1]; m = np.array(m); V = np.asarray(V, float).reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]; c = [i for f in F for i in f]; k = [len(f) for f in F]; U = np.asarray(U, float).reshape(-1, 2)
    if np.linalg.det(m[:3, :3]) < 0: # a mirror turns the faces around
        o = 0; q = []
        for n in k: q += list(range(o + n - 1, o - 1, -1)); o += n
        c = [c[i] for i in q]; U = U[q]
    b.V.append(V); b.C.append(np.asarray(c) + b.n); b.K += k; b.U.append(U); b.M += [mat] * len(k); b.A += [angle] * len(k); b.n += len(V)
def boxed(V, F, s=None):
    """uvs in meters, laid on from the side that a face looks at."""
    s = s or (rnd(0, 7), rnd(0, 7)); V = np.asarray(V, float); U = []
    for f in F:
        p = V[list(f)]; n = np.cross(p[1] - p[0], p[2] - p[0]); k = int(np.argmax(np.abs(n))); u, v = [(1, 2), (0, 2), (0, 1)][k]; U += [(q[u] + s[0], q[v] + s[1]) for q in p]
    return U

# ---------------------------------------------------------------- beams, boards, blocks
def frame_(d):
    z = Vector(d).normalized(); x = Vector((1, 0, 0)) if abs(z.z) > .999 else z.cross(Vector((0, 0, 1))).normalized(); return x, z.cross(x), z
def ends(mat): return 'WoodEnd' if mat.startswith(('Wood', 'Bark')) and '@' not in mat else mat
def bar(L, w, h, mat, M, c=.01, wear=.004, cuts=1, taper=1., bend=(0, 0), end=None, tap2=None):
    """Along its own z, from 0 to L. c: how much the edges are cut away; 0 makes a plain and cheap one."""
    if far[0]:
        if sorted((L, w, h))[1] < .12: return
        c = 0; cuts = 0
    c = min(c, w * .3, h * .3); s = (rnd(0, 7), rnd(0, 7)); end = end or (ends(mat) if min(w, h) > .045 else mat); hw, hh = w / 2, h / 2
    def ring(i): k = c - i; return [(hw - i, -hh + c), (hw - i, hh - c), (hw - c, hh - i), (-hw + c, hh - i), (-hw + i, hh - c), (-hw + i, -hh + c), (-hw + c, -hh + i), (hw - c, -hh + i)]
    if c > 0: R = [(0, np.array(ring(c * .9))), (c, np.array(ring(0.)))]; n = 8
    else: R = [(0, np.array([(hw, -hh), (hw, hh), (-hw, hh), (-hw, -hh)]))]; n = 4
    full = R[-1][1]; z = [r[0] for r in R]; mid = []
    if cuts > 0:
        e = min(.12, L * .22); mid = [e, L - e] if cuts > 1 or L > .5 else []; k = cuts - 1 if L > .5 else 0; mid = sorted(mid + [L * (i + 1) / (k + 1) for i in range(k)])
    Z = z + mid + [L - q for q in reversed(z)]; S = [r[1] for r in R] + [full] * len(mid) + [r[1] for r in reversed(R)]; V = []; per = np.concatenate([[0], np.cumsum(np.linalg.norm(np.roll(full, -1, 0) - full, axis=1))])
    for i, (q, r) in enumerate(zip(Z, S)):
        t = q / L; f = 1 + (taper - 1) * t; g = 1 + ((tap2 if tap2 is not None else taper) - 1) * t; j = rng.uniform(-wear, wear, (4, 2)); j = np.repeat(j, 2, 0)[[7, 0, 1, 2, 3, 4, 5, 6]] if n == 8 else j; b = 4 * t * (1 - t)
        V += [(a[0] * f + d[0] + bend[0] * b, a[1] * g + d[1] + bend[1] * b, q) for a, d in zip(r, j)]
    F = []; U = []; m = len(Z)
    for i in range(m - 1):
        for j in range(n): k = (j + 1) % n; F.append((i * n + j, i * n + k, i * n + n + k, i * n + n + j)); U += [(per[j] + s[0], Z[i] + s[1]), (per[j + 1] + s[0], Z[i] + s[1]), (per[j + 1] + s[0], Z[i + 1] + s[1]), (per[j] + s[0], Z[i + 1] + s[1])]
    a = 61. if c > 0 else 30.; add(V, F, U, mat, a, M); lo = V[:n]; hi = V[-n:]; ce = (0, 0) if end != mat else s
    add(lo + hi, [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))], [(lo[i][0] + ce[0], lo[i][1] + ce[1]) for i in range(n - 1, -1, -1)] + [(q[0] + ce[0], q[1] + ce[1]) for q in hi], end, a, M)
def bm(p, q, w, h=None, mat='WoodOak', roll=0, **k):
    """A beam between two points: w wide to the side, h thick the other way (upright ones: w along x, h along y)."""
    p, q = Vector(p), Vector(q); x, y, z = frame_(q - p); r = Matrix((x, y, z)).transposed().to_4x4(); bar((q - p).length, w, h or w, mat, Matrix.Translation(p) @ r @ Matrix.Rotation(math.radians(roll), 4, 'Z'), **k)
def bx(size, p=(0, 0, 0), turn=(0, 0, 0), mat='WoodOak', along=None, **k):
    """A box around p. The grain runs along the longest side."""
    a = 'xyz'.index(along) if along else int(np.argmax(size)); o = [(1, 2, 0), (2, 0, 1), (0, 1, 2)][a]; R = Matrix.Identity(4)
    for i, q in enumerate(o):
        for r in range(4): R[r][i] = 1. if r == q else 0.
    bar(size[a], size[o[0]], size[o[1]], mat, Matrix.Translation(p) @ Euler([math.radians(q) for q in turn]).to_matrix().to_4x4() @ R @ Matrix.Translation((0, 0, -size[a] / 2)), **k)
def blk(size, p, turn=(0, 0, 0), mat='StoneCut', c=.02, rough=.014, **k):
    """A stone that somebody dressed: no corner is like the other."""
    bx(size, p, tuple(t + rnd(-1.2, 1.2) for t in turn), mat, c=min(c, min(size) * .2), wear=min(rough, min(size) * .12), cuts=k.pop('cuts', 0), end=mat, **k)
def prism(P, d, M=None, mat='Iron', c=0., side=None, angle=35., p=(0, 0, 0), turn=(0, 0, 0)):
    """An outline (x, z) as seen from the front (-y), d thick around y = 0. c: cut edges (for round or bulging outlines)."""
    P = np.asarray(P, float); q = np.roll(P, -1, 0); P = P if (P[:, 0] * q[:, 1] - q[:, 0] * P[:, 1]).sum() > 0 else P[::-1]; n = len(P); s = (rnd(0, 7), rnd(0, 7)); mid = P.mean(0); lay = [(-d / 2, 1.), (d / 2, 1.)]
    if c > 0: k = 1 - c / max(1e-6, np.abs(P - mid).max()); lay = [(-d / 2, k), (-d / 2 + c, 1.), (d / 2 - c, 1.), (d / 2, k)]
    V = [(*(mid + (q - mid) * k), y) for y, k in lay for q in P]; V = [(v[0], v[2], v[1]) for v in V]; per = np.concatenate([[0], np.cumsum(np.linalg.norm(np.roll(P, -1, 0) - P, axis=1))]); F = []; U = []; m = len(lay)
    for i in range(m - 1):
        for j in range(n): k = (j + 1) % n; F.append((i * n + j, (i + 1) * n + j, (i + 1) * n + k, i * n + k)); U += [(per[j] + s[0], lay[i][0]), (per[j] + s[0], lay[i + 1][0]), (per[j + 1] + s[0], lay[i + 1][0]), (per[j + 1] + s[0], lay[i][0])]
    M = (Matrix.Translation(p) @ Euler([math.radians(q) for q in turn]).to_matrix().to_4x4()) if M is None else M
    add(V, F, U, side or mat, angle if c <= 0 else 61., M); lo = V[:n]; hi = V[-n:]
    add(lo + hi, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))], [(q[0] + s[0], q[2] + s[1]) for q in lo] + [(q[0] + s[0], q[2] + s[1]) for q in reversed(hi)], mat, angle if c <= 0 else 61., M)

# ---------------------------------------------------------------- round things
def rod(P, r, sides=8, mat='WoodOld', cap=None, closed=False, caps=True, wob=0.):
    """Round, along a line. r: one or one for each point."""
    if far[0]:
        if (r if isinstance(r, (int, float)) else max(r)) < .07: return
        sides = min(sides, 5)
    P = [Vector(q) for q in P]; n = len(P); R = [r] * n if isinstance(r, (int, float)) else list(r); s = (rnd(0, 7), rnd(0, 7)); V = []; F = []; U = []; runs = []; run = 0; u = None; cap = cap or ends(mat)
    for i in range(n):
        t = ((P[(i + 1) % n] - P[i - 1]) if closed else (P[min(i + 1, n - 1)] - P[max(i - 1, 0)])).normalized(); u = t.orthogonal().normalized() if u is None else (u - t * u.dot(t)).normalized(); w = t.cross(u); run += (P[i] - P[i - 1]).length if i else 0; runs.append(run)
        for j in range(sides): a = j / sides * math.tau; q = R[i] * (1 + (rnd(-wob, wob) if wob else 0)); V.append(tuple(P[i] + (u * math.cos(a) + w * math.sin(a)) * q))
    big = max(R)
    for i in range(n if closed else n - 1):
        m = (i + 1) % n; e = runs[m] if m else run + (P[0] - P[-1]).length
        for j in range(sides): k = (j + 1) % sides; F.append((i * sides + j, i * sides + k, m * sides + k, m * sides + j)); a, b = j / sides * math.tau * big + s[0], (j + 1) / sides * math.tau * big + s[0]; U += [(a, runs[i] + s[1]), (b, runs[i] + s[1]), (b, e + s[1]), (a, e + s[1])]
    add(V, F, U, mat, 91. if sides < 6 else 61.)
    if caps and not closed:
        c = [(math.cos(j / sides * math.tau), math.sin(j / sides * math.tau)) for j in range(sides)]
        add(V[:sides] + V[-sides:], [tuple(range(sides - 1, -1, -1)), tuple(range(sides, 2 * sides))], [(q[0] * R[0], q[1] * R[0]) for q in reversed(c)] + [(q[0] * R[-1], q[1] * R[-1]) for q in c], cap, 50.)
def log(p, q, r, r2=None, mat='BarkOak', sides=9, bend=.0, n=3, cap=None):
    p, q = Vector(p), Vector(q); d = (q - p); o = d.orthogonal().normalized() * bend; r2 = r2 or r * .9; o.rotate(Quaternion(d.normalized(), rnd(0, 6)))
    rod([p + d * t + o * 4 * t * (1 - t) for t in [i / n for i in range(n + 1)]], [r + (r2 - r) * i / n for i in range(n + 1)], sides, mat, cap, wob=.06)
def lat(prof, sides=16, p=(0, 0, 0), turn=(0, 0, 0), mat='Clay', wob=0., angle=50., arc=None, ragged=0.):
    """Turns (radius, height) around z. The profile runs so that the outside is on its right: up on the outside, down on the inside."""
    if far[0]:
        if max(a for a, _ in prof) < .14: return
        sides = min(sides, 12)
    q = [(max(a, 0.), b) for a, b in prof]; V = []; F = []; U = []; ring = []; run = [0]; big = max(a for a, _ in q); ph = rnd(0, 9); s = (rnd(0, 7), rnd(0, 7))
    for i, (r, z) in enumerate(q):
        if i: run.append(run[-1] + math.hypot(r - q[i - 1][0], z - q[i - 1][1]))
        if r < 1e-6: V.append((0, 0, z)); ring.append([len(V) - 1] * sides); continue
        ring.append([])
        for j in range(sides):
            a = j / sides * math.tau; f = r * (1 + wob * math.sin(2 * a + ph + 1.3 * z / big) + (wob * .5 * math.sin(5 * a + ph * 2) if wob else 0)); V.append((f * math.cos(a), f * math.sin(a), z + (rnd(-ragged, ragged) if ragged else 0))); ring[-1].append(len(V) - 1)
    for i in range(len(q) - 1):
        for j in range(sides):
            k = (j + 1) % sides; f = []; g = []
            for v, uv in ((ring[i][j], (j, i)), (ring[i][k], (j + 1, i)), (ring[i + 1][k], (j + 1, i + 1)), (ring[i + 1][j], (j, i + 1))):
                if v not in f: f.append(v); g.append((uv[0] / sides * math.tau * big + s[0], run[uv[1]] + s[1]))
            if len(f) > 2: F.append(tuple(f)); U += g
    add(V, F, U, mat, angle, Matrix.Translation(p) @ Euler([math.radians(x) for x in turn]).to_matrix().to_4x4())
def ball(r, p, mat, sides=8, flat=1., rows=5, **k): lat([(r * math.sin(math.pi * i / rows), -r * flat * math.cos(math.pi * i / rows)) for i in range(rows + 1)], sides, p, mat=mat, angle=80, **k)
def disc(r, h, p, mat, sides=14, turn=(0, 0, 0), c=.008, top=None, **k):
    """A flat cylinder on p."""
    c = min(c, h * .4); lat([(0, 0), (r - c, 0), (r, c), (r, h - c), (r - c, h)] + ([(0, h)] if not top else []), sides, p, turn, mat, **k)
    if top: lat([(r - c, h), (0, h)], sides, p, turn, top)
def nailh(p, out=(0, -1, 0), r=.014, mat='Iron'):
    if far[0]: return
    x, y, z = frame_(out); V = [tuple(Vector(p) + (x * math.cos(a) + y * math.sin(a)) * r - z * r * .3) for a in [i / 5 * math.tau for i in range(5)]] + [tuple(Vector(p) + z * r * .6)]; F = [(i, (i + 1) % 5, 5) for i in range(5)]; add(V, F, [(0, 0)] * 15, mat, 80.)

# ---------------------------------------------------------------- stones, heaps, cloth
def rk(size, p=(0, 0, 0), turn=None, mat='RockGranite', tris=90, flat=0., kind=None):
    """A broken stone of about this size with its lowest point at p. They are cut from a few that are made once."""
    if far[0]: return
    kind = kind if kind is not None else rng.randint(5); key = (kind, tris)
    if key not in stones:
        keep = rng.get_state(); o = rock((1, 1, 1), 11 + kind * 7, tris, 'RockGranite'); me = o.data; stones[key] = (co(o), [tuple(f.vertices) for f in me.polygons]); bpy.data.objects.remove(o); rng.set_state(keep)
    V, F = stones[key]; V = V - [0, 0, .5]; t = turn if turn is not None else (rnd(-25, 25), rnd(-25, 25), rnd(0, 360)); size = (size,) * 3 if isinstance(size, (int, float)) else size
    m = np.array(Euler([math.radians(q) for q in t]).to_matrix()); V = V @ m.T * np.array(size); V[:, 2] -= V[:, 2].min() + flat * size[2]; add(V + np.array(p), F, boxed(V, F), mat, 33.)
def surf(f, nu, nv, mat, thick=0., angle=70., back=None, flip=False, uv=None):
    """A sheet: f(u, v) for u, v in 0 to 1 gives a point. Its outside is where u x v points. thick: it gets a back and a rim. uv: meters across and along."""
    P = np.array([[f(i / nu, j / nv) for i in range(nu + 1)] for j in range(nv + 1)], float); s = (rnd(0, 7), rnd(0, 7)); w = nu + 1
    a = np.concatenate([np.zeros((nv + 1, 1)), np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=2), 1)], 1); b = np.concatenate([np.zeros((1, nu + 1)), np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=2), 0)], 0); a = a - a.mean(1, keepdims=True); q = np.stack([a + s[0], b + s[1]], 2).reshape(-1, 2)
    F = [(j * w + i, j * w + i + 1, j * w + w + i + 1, j * w + w + i) for j in range(nv) for i in range(nu)]
    if flip: F = [f[::-1] for f in F]
    U = [q[i] for f in F for i in f]; V = P.reshape(-1, 3)
    if not thick: return add(V, F, U, mat, angle)
    du = np.gradient(P, axis=1); dv = np.gradient(P, axis=0); n = np.cross(du, dv); n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9); B = (P - n * thick * (-1 if flip else 1)).reshape(-1, 3); add(V, F, U, mat, angle)
    G = [f[::-1] for f in F]; add(B, G, [q[i] for f in G for i in f], back or mat, angle)
    rim = [j * w for j in range(nv, 0, -1)] + list(range(nu)) + [j * w + nu for j in range(nv)] + [nv * w + i for i in range(nu, 0, -1)]; k = len(rim); H = []; R = []
    for i in range(k): x, y = i, (i + 1) % k; f = (x, x + k, y + k, y); f = f if not flip else f[::-1]; H.append(f); R += [(q[rim[i if v % k == x else (i + 1) % k]] + ((0, thick) if v >= k else (0, 0))) for v in f]
    add(np.concatenate([V[rim], B[rim]]), H, R, mat, 40.)
def mound(rx, ry, h, p=(0, 0, 0), mat='Soil', rings=5, sides=16, rough=.1, power=1.6, seed=None):
    """A heap that ends in the ground."""
    s = rng.randint(999) if seed is None else seed; V = [(0, 0, h)]; F = []
    for i in range(1, rings + 1):
        t = i / rings
        for j in range(sides): a = (j + .5 * (i % 2)) / sides * math.tau; V.append((rx * t * math.cos(a), ry * t * math.sin(a), h * (1 - t ** power) - (.03 if i == rings else 0)))
    V = np.array(V); n = np.stack([noise(V * 2.1 / max(rx, .4) + s + 5 * k, s + k) for k in range(3)], 1) * [rx * .5, ry * .5, h]; V = V + n * rough * np.array([[1, 1, 1 if q[2] > 0 else 0] for q in V])
    for j in range(sides): F.append((0, 1 + j, 1 + (j + 1) % sides))
    for i in range(1, rings):
        o, u = 1 + (i - 1) * sides, 1 + i * sides
        for j in range(sides):
            k = (j + 1) % sides
            if i % 2: F += [(o + j, u + j, u + k), (o + j, u + k, o + k)]
            else: F += [(o + j, u + j, o + k), (o + k, u + j, u + k)]
    add(V + np.array(p), F, [(q[0] + s % 7, q[1]) for f in F for q in V[list(f)]], mat, 70.)
def straws(n, where, l=.25, r=.006, mat='Straw', out=None):
    """Single stalks that stick out: where() gives a point and a direction."""
    if far[0]: return
    for _ in range(n):
        p, d = where(); p = Vector(p); d = (Vector(d) + Vector((rnd(-.4, .4), rnd(-.4, .4), rnd(-.4, .4)))).normalized(); x, y, z = frame_(d); q = l * rnd(.6, 1.3); b = Vector((0, 0, -q * .15)); V = [tuple(p + (x * math.cos(a) + y * math.sin(a)) * r) for a in (0, 2.1, 4.2)] + [tuple(p + d * q + b)]; add(V, [(0, 1, 3), (1, 2, 3), (2, 0, 3)], [(0, 0), (r * 2, 0), (r, q)] * 3, mat, 20.)

# ---------------------------------------------------------------- things of iron and rope
def chain(p, q, link=.1, r=.011, mat='Iron', sag=0., sides=4):
    p, q = Vector(p), Vector(q); d = q - p; n = max(2, round(d.length / (link * .74))); P = [p + d * ((i + .5) / n) - Vector((0, 0, sag * 4 * ((i + .5) / n) * (1 - (i + .5) / n))) for i in range(n)]
    for i in range(n):
        z = (P[min(i + 1, n - 1)] - P[max(i - 1, 0)]).normalized(); x, y, _ = frame_(z); x = x if i % 2 else y; w = link * .3; h = link * .5
        rod([P[i] + x * a * w + z * b * h for a, b in ((1, -.45), (1, .45), (.5, 1), (-.5, 1), (-1, .45), (-1, -.45), (-.5, -1), (.5, -1))], r, sides, mat, closed=True)
def rope(P, r=.018, mat='Rope', sag=0., steps=6, sides=6, cap=None):
    P = [Vector(q) for q in P]
    if len(P) == 2 and sag: P = [P[0], (P[0] + P[1]) / 2 - Vector((0, 0, sag)), P[1]]
    rod(curve(P, steps) if len(P) > 2 else P, r, sides, mat, cap or mat)
def coil(R, p, r=.02, turns=4, turn=(0, 0, 0), mat='Rope', spread=.0, step=None):
    """Rope that is wound around z, standing on p."""
    with at(p, turn): rod([((R + spread * t / 14) * math.cos(t / 14 * math.tau), (R + spread * t / 14) * math.sin(t / 14 * math.tau), r + t / 14 * (2 * r if step is None else step)) for t in range(int(14 * turns) + 1)], r, 5, mat, mat)
def ring(R, r, p, turn=(0, 0, 0), mat='Iron', n=14, sides=6):
    """A ring that lies flat, unless it is turned."""
    with at(p, turn): rod([(R * math.cos(i / n * math.tau), R * math.sin(i / n * math.tau), 0) for i in range(n)], r, sides, mat, closed=True)
def hoop(R, w, t, p=(0, 0, 0), mat='Iron', sides=18, turn=(0, 0, 0), R2=None, both=False):
    """A flat band of iron around a barrel or a wheel, w high."""
    q = R2 or R; lat([(R, 0), (R + t, 0), (q + t, w), (q, w)] + ([(R, 0)] if both else []), sides, p, turn, mat, angle=30)
def gear(teeth, radius, deep=.13, mat='Iron', spokes=None, hub='Brass', style=0, p=(0, 0, 0), turn=(0, 0, 0), hole=.0, detail=1):
    """Flat around y = 0. The teeth fit those of the game's machines: one tooth looks along +x."""
    tooth = math.pi * radius / teeth; rim = min(radius * .2, .11); root = radius - tooth * .62; tip = radius + tooth * .55; inner = root - rim; sec = math.tau / teeth; hb = min(radius * .24, .14); c = min(.012, tooth * .12)
    with at(p, turn):
        prof = [(root, -.5), (root, -.27), (tip, -.13), (tip, .13), (root, .27)]; O = [(r, sec * (i + q)) for i in range(teeth) for r, q in prof]; n = len(O); V = []; F = []; U = []; mids = [q[1] for q in O]
        lay = [(-deep / 2 + c * 1.5, 0), (-deep / 2, 1), (deep / 2, 1), (deep / 2 - c * 1.5, 0)]
        for y, k in ((-deep / 2, c), (-deep / 2 + c, 0), (deep / 2 - c, 0), (deep / 2, c)): V += [((r - k) * math.cos(a), y, (r - k) * math.sin(a)) for r, a in O]
        for y, k in ((deep / 2, 0), (-deep / 2, 0)): V += [((inner + k) * math.cos(a), y, (inner + k) * math.sin(a)) for _, a in O]
        for i in range(6):
            j2 = (i + 1) % 6
            for j in range(n): k = (j + 1) % n; F.append((i * n + k, i * n + j, j2 * n + j, j2 * n + k)); U += [(V[q][0] + V[q][1] * .5, V[q][2] + V[q][1] * .5) for q in F[-1]]
        add(V, F, U, mat, 40.); k = spokes or (6 if teeth >= 18 else 4)
        for i in range(k if style != 3 else 0):
            a = math.tau * i / k + (sec * .5 if k == 6 else 0); w = max(radius * .12, .05); d = Vector((math.cos(a), 0, math.sin(a))); s = Vector((-math.sin(a), 0, math.cos(a)))
            if style == 1: rod(curve([d * hb * .8, d * (inner + hb) / 2 + s * radius * .16, d * (inner + rim * .3)], 4), [w * .62, w * .5, w * .45, w * .42, w * .4, w * .42, w * .45, w * .5, w * .6], 6, mat, mat)
            elif style == 2: bm(d * hb * .8, d * (inner + rim * .3), deep * .45, w * 1.3, mat, taper=1, c=.008, cuts=0, wear=.001); bm(d * (inner - w * .9), d * (inner + rim * .3), deep * .44, w * 2.4, mat, c=.012, cuts=0, wear=.001)
            else: bm(d * hb * .8, d * (inner + rim * .3), deep * .55, w * 1.2, mat, tap2=.75, c=.01, cuts=0, wear=.001)
        if style == 3: # a plate with holes
            m = k; g = 24
            lat([(hb * .8, -deep * .2), (inner + rim * .3, -deep * .2), (inner + rim * .3, deep * .2), (hb * .8, deep * .2)], 24, turn=(90, 0, 0), mat=mat, angle=30)
            for i in range(m): a = math.tau * (i + .5) / m; q = ((hb + inner) / 2 * math.cos(a), 0, (hb + inner) / 2 * math.sin(a)); lat([(0, -deep * .27), (radius * .1, -deep * .27), (radius * .1, deep * .27), (0, deep * .27)], 10, q, (90, 0, 0), hub, angle=30)
        h = deep * .62; lat([(0, -h), (hb * .75, -h), (hb, -h * .72), (hb, h * .72), (hb * .75, h), (0, h)], 14, turn=(90, 0, 0), mat=hub); lat([(0, -h * 1.25), (hb * .36, -h * 1.25), (hb * .36, h * 1.25), (0, h * 1.25)], 8, turn=(90, 0, 0), mat='Steel' if hub != 'Steel' else 'Iron', angle=30)
        for i in range(4 if detail else 0):
            a = math.tau * (i + .5) / 4
            for y in (-1, 1): nailh((hb * .7 * math.cos(a), y * h * .86, hb * .7 * math.sin(a)), (0, y, 0), hb * .13, 'Iron')

# ---------------------------------------------------------------- small things that stand around
def wheel(r, w=.07, spokes=8, mat='WoodOak', tire='Iron', p=(0, 0, 0), turn=(0, 0, 0), dish=.0, broken=(), hubr=None, felloes=True):
    """A cart's wheel that turns around its x axis."""
    h = hubr or r * .19; f = r * .16
    with at(p, turn), at(turn=(0, 90, 0)):
        lat([(0, -w * 1.25), (h * .55, -w * 1.25), (h * .72, -w * .9), (h, -w * .4), (h, w * .4), (h * .72, w * .9), (h * .55, w * 1.3), (0, w * 1.3)], 10, mat=mat)
        for z in (-w * .95, w * .7): hoop(h * .74, w * .25, .008, (0, 0, z), sides=10)
        for i in range(spokes):
            if i in broken: continue
            a = math.tau * (i + .5) / spokes; d = Vector((math.cos(a), math.sin(a), 0)); bm(d * h * .8 + Vector((0, 0, dish)), d * (r - f * .7), r * .085, r * .07, mat, c=.006, cuts=0, tap2=.8, taper=.8)
        n = spokes * 2; lat([(r - f, -w * .42), (r - f + .008, -w / 2), (r - .012, -w / 2), (r - .012, w / 2), (r - f + .008, w / 2), (r - f, w * .42), (r - f, -w * .42)], max(16, n), mat=mat, angle=40)
        if tire: lat([(r - .013, -w * .56), (r, -w * .56), (r, w * .56), (r - .013, w * .56)], max(16, n), mat=tire, angle=30)
def bucket(p, r=.14, h=.26, mat='WoodOak', turn=(0, 0, 0), fill=None, handle=True, iron='Iron', full=.8, up=True):
    with at(p, turn):
        s = 10; lat([(0, .015), (r * .82, .015), (r * .82, 0), (r * .9, 0), (r * 1.06, h), (r * .94, h), (r * .78, .03), (0, .03)], s, mat=mat, angle=30)
        for z in (.15, .72): hoop(r * (.9 + .16 * z), h * .1, .006, (0, 0, h * z), iron, s, R2=r * (.9 + .16 * (z + .1)))
        if fill: lat([(r * (.8 + .13 * full), h * full), (0, h * full + (0 if fill == 'Works_Water' else .02))], s, mat=fill)
        if handle: rod([(r * 1.04 * math.cos(a), 0, h * .92 + r * 1.15 * math.sin(a) * (1 if up else .15)) if up else (r * 1.04 * math.cos(a), -r * 1.1 * math.sin(a), h * .92 - .02 * math.sin(a)) for a in [math.pi * i / 6 for i in range(7)]], .007, 4, iron)
def barrel(p, r=.28, h=.8, mat='WoodOak', turn=(0, 0, 0), open=False, fill=None, sides=14, lid=True):
    if tuple(turn) == (0, 0, 0): sol((r * 1.7, r * 1.7, h), (p[0], p[1], p[2] + h / 2))
    with at(p, turn):
        q = [r * (.82 + .18 * math.sin(math.pi * t)) for t in (0, .25, .5, .75, 1)]; pr = [(0, .02), (q[0] * .9, .02), (q[0] * .9, 0)] + [(q[i], h * i / 4) for i in range(5)] + [(q[4] * .9, h), (q[4] * .88, h - (.04 if not open else h * .3)), (0, h - (.04 if not open else h * .3))]; lat(pr, sides, mat=mat, angle=40)
        for a, b in ((.05, .12), (.27, .33), (.67, .73), (.88, .95)): f = lambda t: r * (.82 + .18 * math.sin(math.pi * t)); hoop(f(a), h * (b - a), .007, (0, 0, h * a), sides=sides, R2=f(b))
        if fill: lat([(q[4] * .89, h * .9), (0, h * .92)], sides, mat=fill)
def crate(size, p, turn=(0, 0, 0), mat='WoodOld', fill=None, open=True):
    x, y, z = size
    with at(p, turn):
        t = .022; bx((x - .02, y - .02, t), (0, 0, .03), mat=mat, c=0, cuts=0); n = max(2, round(z / .16))
        for i in range(n):
            q = (i + .5) * z / n; h = z / n - .012
            for s in (-1, 1): bx((x, t, h), (0, s * (y / 2 - t / 2), q), mat=mat, c=.004, cuts=0, wear=.003); bx((t, y - 2 * t, h), (s * (x / 2 - t / 2), 0, q), mat=mat, c=.004, cuts=0, wear=.003)
        for sx in (-1, 1):
            for sy in (-1, 1): bx((.05, .05, z - .01), (sx * (x / 2 - t - .02), sy * (y / 2 - t - .02), z / 2), mat='WoodOak', c=0, cuts=0)
        if fill: bx((x - .05, y - .05, .02), (0, 0, z * .72), mat=fill, c=0, cuts=0)
        if not open: bx((x + .02, y + .02, .025), (0, 0, z + .012), mat=mat, c=.005, cuts=0)
def sack(p, r=.2, h=.5, mat='Linen', turn=(0, 0, 0), open=None, sides=10):
    """open: what it is full of."""
    with at(p, turn, (1, rnd(.75, .95), 1)):
        if open: lat([(0, 0), (r * .8, 0), (r, h * .12), (r * 1.04, h * .4), (r * .9, h * .7), (r * .84, h * .84), (r * .96, h * .86), (r * .98, h * .93), (r * .8, h * .92), (r * .7, h * .8), (0, h * .86)], sides, mat=mat, wob=.05); lat([(r * .78, h * .82), (r * .4, h * .92), (0, h * .96)], sides, mat=open)
        else: lat([(0, 0), (r * .8, 0), (r, h * .12), (r * 1.05, h * .4), (r * .9, h * .66), (r * .5, h * .82), (r * .2, h * .88), (r * .34, h * .97), (r * .3, h), (0, h * .97)], sides, mat=mat, wob=.05); ring(r * .22, .012, (0, 0, h * .88), mat='Rope', n=8, sides=4)
def basket(p, r=.22, h=.24, mat='Wicker', fill=None, handle=False, sides=14):
    with at(p):
        lat([(0, 0), (r * .8, 0), (r * .92, h * .4), (r, h), (r * .9, h), (r * .72, .03), (0, .03)], sides, mat=mat); ring(r * .96, .014, (0, 0, h), mat=mat, n=sides, sides=5)
        if fill: lat([(r * .9, h * .8), (r * .5, h * 1.0), (0, h * 1.08)], sides, mat=fill)
        if handle: rod([(r * .95 * math.cos(a), 0, h + r * math.sin(a)) for a in [math.pi * i / 6 for i in range(7)]], .012, 5, mat)
def pot(p, r=.12, h=.24, mat='Terracotta', sides=12, neck=.55, turn=(0, 0, 0)): lat([(0, 0), (r * .6, 0), (r, h * .42), (r * .92, h * .62), (r * neck, h * .85), (r * neck * 1.25, h), (r * neck, h), (r * neck * .8, h * .84), (0, h * .8)], sides, p, turn, mat)
def ladder(p, q, w=.5, r=.03, step=.3, mat='WoodOld', rung='WoodPale', side=(1, 0, 0), till=1e9):
    """till: no rungs above that height, where one steps through between the rails."""
    p, q, s = Vector(p), Vector(q), Vector(side) * w / 2; n = max(2, int((q - p).length / step))
    for k in (-1, 1): log(p + s * k, q + s * k, r * 1.15, r, mat, 7, n=2)
    for i in range(n):
        c = p + (q - p) * ((i + .6) / n) + Vector((0, 0, rnd(-.01, .01)))
        if c.z > till: rnd(0, 7), rnd(0, 7) # the chance that a rung takes, so that nothing after it changes
        else: rod([c - s * 1.15, c + s * 1.15], r * .72, 6, rung)

# ---------------------------------------------------------------- roofs
def shingles(a, b, c, d, rows, cols, mat='WoodOld', t=.022, gone=.03, wild=.5, over=.35, mats=None):
    """Single boards on a plane: a to b is its lower edge, d to c the upper one, seen from outside a is on the left."""
    a, b, c, d = map(Vector, (a, b, c, d)); n = (b - a).cross(d - a).normalized()
    for i in range(rows):
        k = cols + (i % 2)
        for j in range(k):
            if rnd(0, 1) < gone: continue
            u0, u1 = [max(0, min(1, (j + q - .5 * (i % 2)) / cols)) for q in (0, 1)]
            if u1 - u0 < .2 / cols: continue
            v0 = (i - rnd(0, .12) * wild) / rows; v1 = min(1.02, (i + 1 + over) / rows); P = lambda u, v: a.lerp(b, u).lerp(d.lerp(c, u), v); p = P((u0 + u1) / 2, v0) + n * (t * 1.6 + rnd(0, t) * wild); q = P((u0 + u1) / 2, v1) + n * t * .3; w = (P(u1, v0) - P(u0, v0)).length * rnd(.9, .985); z = (q - p); x = (b - a).normalized(); y = z.normalized().cross(x)
            M = Matrix((x, y, z.normalized())).transposed().to_4x4(); bar(z.length, w, t, mats[rng.randint(len(mats))] if mats else mat, Matrix.Translation(p) @ M @ Matrix.Rotation(math.radians(rnd(-1.5, 1.5) * wild), 4, 'Z'), c=0, cuts=0, wear=.003 * wild, end=mat)
def planks(a, b, c, d, n, mat='WoodOld', t=.03, gap=.006, wild=1., gone=(), cuts=1, c_=.005, mats=None):
    """Boards side by side that run from the line a-b to the line d-c."""
    a, b, c, d = map(Vector, (a, b, c, d)); q = np.cumsum(np.r_[0, rng.uniform(1 - .3 * min(wild, 1.5), 1 + .3 * min(wild, 1.5), n)]); q /= q[-1]; nn = (b - a).cross(d - a).normalized()
    for i in range(n):
        if i in gone: continue
        m = (q[i] + q[i + 1]) / 2; p = a.lerp(b, m); r = d.lerp(c, m); w = (b - a).length * (q[i + 1] - q[i]) - gap; z = (r - p); p = p - z.normalized() * rnd(0, .03) * wild; r = r + z.normalized() * rnd(0, .03) * wild; z = r - p; x = (b - a) - z * ((b - a).dot(z) / z.length_squared); x.normalize(); y = z.normalized().cross(x)
        bar(z.length, w, t, mats[rng.randint(len(mats))] if mats else mat, Matrix.Translation(p + nn * rnd(-.004, .004) * wild) @ Matrix((x, y, z.normalized())).transposed().to_4x4(), c=c_, cuts=cuts, wear=.004 * wild, end=mat)
def thatch(a, b, c, d, t=.2, rows=3, nu=10, mat='RoofThatch', rag=.06, seed=0, edge='Straw', sag=.0, n=24):
    """Bundles of straw in layers on a plane: a to b is its lower edge, d to c the upper one."""
    if far[0]: nu = 2
    a, b, c, d = map(Vector, (a, b, c, d)); N = (b - a).cross(d - a).normalized(); s = rng.randint(999); up = ((d + c) - (a + b)).normalized()
    for i in range(rows):
        v0, v1 = i / rows, min(1., (i + 1.25) / rows); hi = t * (1. if i == 0 else .62); jag = rng.uniform(-rag, rag, nu + 1)
        def f(u, v):
            k = min(nu, int(round(u * nu))); w = v0 + (v1 - v0) * max(0, (v - .3) / .7); p = a.lerp(b, u).lerp(d.lerp(c, u), w); e = p + up * (jag[k] * (1 - v) if .01 < v < .9 else 0) - N * (.022 if v < .01 else 0); n_ = float(noise([(p.x * 1.3 + s, p.y * 1.3 + i * 3, p.z * 1.3)], 3)[0]) * .03; h = hi * (v / .3 if v < .3 else 1 - .45 * max(0, (v - .3) / .7)) if v < .999 else 0; x = N * (h + n_ * (v > .1)) - Vector((0, 0, sag * 4 * u * (1 - u))); return e + x - up * (.05 * math.sin(math.pi * min(1, v / .3)) if v < .3 else 0)
        surf(f, nu, 6, mat, 0., 75.)
        # ends of the layer and its underside at the eave
        for u, fl in ((0, True), (1, False)):
            P = [f(u, v) for v in (0, .17, .34, .5, .67, .84, 1)]; Q = [a.lerp(b, u).lerp(d.lerp(c, u), v0 + (v1 - v0) * max(0, (v - .3) / .7)) - N * .02 - Vector((0, 0, 0)) for v in (0, .17, .34, .5, .67, .84, 1)]; V = [tuple(q) for q in P + Q]; F = [(j, j + 1, j + 8, j + 7) for j in range(6)]; F = F if fl else [g[::-1] for g in F]; add(V, F, boxed(V, F), edge, 30.)
    # what is seen from below
    q = [a - N * .02, d - N * .02, c - N * .02, b - N * .02]; add([tuple(x) for x in q], [(0, 1, 2, 3)], [(0, 0), (0, (d - a).length), ((b - a).length, (c - b).length), ((b - a).length, 0)], edge, 30.); L = (b - a).length
    def w(): u = rnd(0, 1); return a.lerp(b, u) + N * rnd(.02, t * .8), -up
    straws(n, w, .16, .006, 'Straw')
def cone(r, h, z, p=(0, 0, 0), mat='RoofThatch', t=.12, rows=3, sides=18, rag=.03, tip=.05, n=40, edge='Straw'):
    """A round roof of straw: skirts above each other. z: height of the eave."""
    with at(p):
        for i in range(rows):
            a, b = 1 - i / rows, max(tip, 1 - (i + 1.3) / rows); k = t if i == 0 else t * .7; R = lambda q: tip * r + (r - tip * r) * q; H = lambda q: z + h * (1 - q); lat([(R(a) - k * .35, H(a) - k * .45), (R(a) + .02, H(a) - k * .15), (R(a), H(a) + k * .7), (R(b), H(b) + k * .35)], sides, mat=mat, wob=.012, angle=70, ragged=rag * .5)
        lat([(r * .06, z + h * .9), (r * .94, z - t * .2)], sides, mat=edge); lat([(tip * r + .05, z + h - .05), (tip * r + .06, z + h + .02), (.05, z + h + .14), (0, z + h + .15)], 10, mat=mat, wob=.05)
        for q in (z + h * .86,): ring(tip * r + (r - tip * r) * .14 + t * .5, .014, (0, 0, q), mat='Rope', n=12, sides=4)
        def w(): a = rnd(0, 6.283); return (r * math.cos(a), r * math.sin(a), z), (math.cos(a) * .7, math.sin(a) * .7, -.7)
        straws(n, w, .13)
def courses(R, h, z=0., t=.24, n=12, rows=3, mat='StoneCut', p=(0, 0, 0), gap=.012, mats=None, arc=(0, 360), batter=0., miss=0., c=.022, rough=.012, lean=.0):
    """A round wall of dressed stones. R: outside."""
    a0, a1 = math.radians(arc[0]), math.radians(arc[1]); q = h / rows
    for i in range(rows):
        r = R - batter * i
        for j in range(n):
            if miss and i == rows - 1 and rnd(0, 1) < miss: continue
            s = (a1 - a0) / n; u = a0 + s * (j + (.5 * (i % 2) if arc[1] - arc[0] > 359 else 0)) + gap / r / 2; v = u + s - gap / r; o = rnd(-.012, .012); y0, y1 = z + q * i + (rnd(0, .006)), z + q * (i + 1) - gap * .6
            P = [(k * math.cos(w), k * math.sin(w)) for w, k in ((u, r + o - t), (u, r + o), ((u + v) / 2, r + o + .003), (v, r + o), (v, r + o - t), ((u + v) / 2, r + o - t))]; m = np.mean(P, 0); V = []
            for zz, k in ((y0, .97), (y0 + c, 1), (y1 - c, 1), (y1, .95)): V += [(*(m + (np.array(x) - m) * k + rng.uniform(-rough, rough, 2) * .5), zz + rnd(-rough, rough) * .4) for x in P]
            F = [(l * 6 + x, l * 6 + (x + 1) % 6, l * 6 + 6 + (x + 1) % 6, l * 6 + 6 + x) for l in range(3) for x in range(6)] + [(5, 4, 3, 2, 1, 0), (18, 19, 20, 21, 22, 23)]; add(np.array(V) + np.array(p), F, boxed(V, F), mats[rng.randint(len(mats))] if mats else mat, 61.)
def stonewall(L, h, t, z=0., mat='StoneRough', sizes=(.28, .5), rows=None, p=(0, 0, 0), turn=(0, 0, 0), gap=.012, top=0., mats=None, c=.025, rough=.02, hole=None, w2=None):
    """A straight wall of single stones along x, around y = 0. hole: a function (x0, x1, z0, z1) that says where none are. w2: width of the top against the foot."""
    rows = rows or max(1, round(h / .24)); e = np.cumsum(np.r_[0, rng.uniform(.8, 1.2, rows)]); e = e / e[-1] * h
    with at(p, turn):
        for i in range(rows):
            x = -L / 2; f = 1 if w2 is None else 1 + (w2 - 1) * (i + .5) / rows; first = True
            while x < L / 2 - .02:
                w = rnd(*sizes) * (.6 if first and i % 2 else 1); first = False
                if L / 2 - (x + w) < sizes[0] * .6: w = L / 2 - x
                y0, y1 = z + e[i], z + e[i + 1]
                if not (hole and hole(x, x + w, y0, y1)): blk((w - gap, t * f + rnd(-.03, .03), y1 - y0 - gap * .7 + (rnd(-top, 0) if i == rows - 1 else 0)), (x + w / 2, rnd(-.01, .01), (y0 + y1) / 2), (0, 0, 0), mats[rng.randint(len(mats))] if mats else mat, c, rough)
                x += w
def archstones(r, t, d, p=(0, 0, 0), n=9, mat='StoneCut', a0=0., a1=180., key=1.12, gap=.012, point=0., keymat=None):
    """The wedges of an arch around p that opens downwards; r: inner radius. point: how much each half moves over the middle, for a pointed one."""
    for i in range(n):
        a, b = [math.radians(a0 + (a1 - a0) * q) for q in (i / n, (i + 1) / n)]; g = gap / (r + t) / 2; a += g; b -= g; k = key if i == n // 2 and n % 2 else 1.; o = lambda w: -point if math.cos(w) > 0 else point; m = o((a + b) / 2) if not (n % 2 and i == n // 2) else 0; e = rnd(-.012, .012)
        P = [((r + (.0 if k == 1 else -.02)) * math.cos(a) + m, (r) * math.sin(a)), ((r + t) * k ** .5 * math.cos(a) + m, (r + t) * math.sin(a) * k), ((r + t) * k ** .5 * math.cos(b) + m, (r + t) * math.sin(b) * k), (r * math.cos(b) + m, r * math.sin(b))]
        prism(P, d * (1.12 if k != 1 else 1) + e, mat=(keymat if keymat and k != 1 else mat), c=.018, p=p)

# ---------------------------------------------------------------- walls and shells
def loft(rings, mat, caps=(True, True), cap=None, angle=61., uv=None):
    """Joins rings of points (each against the clock seen from above, or from where the line goes)."""
    P = np.asarray(rings, float); m, n = P.shape[:2]; s = (rnd(0, 7), rnd(0, 7)); w = np.linalg.norm(np.roll(P, -1, 1) - P, axis=2); per = np.concatenate([[0], np.cumsum(w.max(0))]); run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=2).max(1))]); F = []; U = []
    for i in range(m - 1):
        for j in range(n): k = (j + 1) % n; F.append((i * n + j, i * n + k, i * n + n + k, i * n + n + j)); U += [(per[j] + s[0], run[i] + s[1]), (per[j + 1] + s[0], run[i] + s[1]), (per[j + 1] + s[0], run[i + 1] + s[1]), (per[j] + s[0], run[i + 1] + s[1])]
    V = P.reshape(-1, 3); add(V, F, U, mat, angle)
    for on, r, f in ((caps[0], P[0], tuple(range(n - 1, -1, -1))), (caps[1], P[-1], tuple(range(n)))):
        if on: add(r, [f], boxed(r, [f]), cap or mat, angle)
def core(w, d, h, p=(0, 0, 0), mat='StoneBlocks', w2=None, d2=None, seg=.4, rough=.02, caps=(False, True), cap=None, shift=(0, 0), rows=None, curve=1., rc=.03):
    """A built block whose sides are a little uneven: w and d at the foot, w2 and d2 at the top. curve: how it narrows."""
    w2, d2 = w2 or w, d2 or d; nx, ny, nz = max(1, round(w / seg)), max(1, round(d / seg)), rows or max(1, round(h / seg)); s = rng.randint(999); R = []
    for i in range(nz + 1):
        t = i / nz; f = t ** curve; a, b = (w + (w2 - w) * f) / 2, (d + (d2 - d) * f) / 2; q = [(-a + rc + (2 * a - 2 * rc) * j / nx, -b) for j in range(nx + 1)] + [(a, -b + rc + (2 * b - 2 * rc) * j / ny) for j in range(ny + 1)] + [(a - rc - (2 * a - 2 * rc) * j / nx, b) for j in range(nx + 1)] + [(-a, b - rc - (2 * b - 2 * rc) * j / ny) for j in range(ny + 1)]
        c = np.array([(x + p[0] + shift[0] * f, y + p[1] + shift[1] * f, p[2] + h * t) for x, y in q]); n = np.stack([noise(c * 2.3 + s + 9 * k, s + k) for k in range(2)], 1) * rough; c[:, :2] += n; R.append(c)
    loft(R, mat, caps, cap, 50.)

# ---------------------------------------------------------------- finishing
def _mesh(b):
    V = np.concatenate(b.V) - np.array(b.pivot); C = np.concatenate(b.C).astype(np.int32); K = np.array(b.K, np.int32); U = np.concatenate(b.U); me = bpy.data.meshes.new(b.name); me.vertices.add(len(V)); me.vertices.foreach_set('co', V.astype(np.float32).ravel()); me.loops.add(len(C)); me.loops.foreach_set('vertex_index', C); me.polygons.add(len(K)); me.polygons.foreach_set('loop_start', np.r_[0, np.cumsum(K)[:-1]].astype(np.int32))
    names = sorted(set(b.M))
    for n in names: me.materials.append(mat(n))
    ix = {n: i for i, n in enumerate(names)}; me.polygons.foreach_set('material_index', np.array([ix[m] for m in b.M], np.int32)); me.polygons.foreach_set('use_smooth', np.ones(len(K), bool)); l = me.uv_layers.new(name='UVMap'); l.data.foreach_set('uv', U.astype(np.float32).ravel()); me.update(calc_edges=True); me.validate(clean_customdata=False)
    o = bpy.data.objects.new(b.name, me); bpy.context.scene.collection.objects.link(o); o.location = b.pivot; N = np.empty(len(me.polygons) * 3, np.float32); me.polygons.foreach_get('normal', N); N = N.reshape(-1, 3); le = np.empty(len(me.loops), np.int32); me.loops.foreach_get('edge_index', le); lt = np.empty(len(me.polygons), np.int32); me.polygons.foreach_get('loop_total', lt); face = np.repeat(np.arange(len(lt)), lt)
    order = np.argsort(le, kind='stable'); e = le[order]; f = face[order]; two = np.nonzero(e[1:] == e[:-1])[0]; A = np.array(b.A)[:len(N)] if len(N) == len(b.A) else np.full(len(N), 50.); sharp = np.ones(len(me.edges), bool); d = (N[f[two]] * N[f[two + 1]]).sum(1); sharp[e[two]] = d < np.cos(np.radians(np.minimum(A[f[two]], A[f[two + 1]]))); at_ = me.attributes.new('sharp_edge', 'BOOLEAN', 'EDGE') if 'sharp_edge' not in me.attributes else me.attributes['sharp_edge']; at_.data.foreach_set('value', sharp)
    return modify(o, 'WEIGHTED_NORMAL', keep_sharp=True, weight=50)
def soft_shade(objs, rays=26, reach=.7, ground=True, floor=.3):
    """Like the kit's shade(), but points inside another piece take the light of their neighbors, so that no beam gets dark because its end is in a wall."""
    V = []; F = []
    for o in objs:
        b = len(V); o.data.calc_loop_triangles(); m = o.matrix_world; V += [m @ v.co for v in o.data.vertices]; F += [tuple(b + i for i in t.vertices) for t in o.data.loop_triangles]
    n0 = len(F)
    if ground: b = len(V); V += [Vector(q) for q in ((-50, -50, -.002), (50, -50, -.002), (50, 50, -.002), (-50, 50, -.002))]; F += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    tree = BVHTree.FromPolygons(V, F); g = (1 + 5 ** .5) / 2; D = [Vector((math.cos(math.tau * i / g) * math.sqrt(1 - z * z), math.sin(math.tau * i / g) * math.sqrt(1 - z * z), z)) for i in range(rays) for z in [1 - (i + .5) / rays]]; tot = sum(d.z for d in D)
    for o in objs:
        me = o.data; m = o.matrix_world; n = len(me.vertices); a = np.zeros(n); inside = np.zeros(n, bool)
        for i, v in enumerate(me.vertices):
            nn = v.normal if v.normal.length else Vector((0, 0, 1)); q = Vector((0, 0, 1)).rotation_difference(nn); w = m @ v.co + nn * .005; s = 0.; back = 0
            for d in D:
                r = q @ d; h = tree.ray_cast(w, r, reach)
                if h[0] is None: s += d.z
                else: s += d.z * (h[3] / reach) ** .7; back += h[1].dot(r) > 0 and h[2] < n0
            a[i] = floor + (1 - floor) * s / tot; inside[i] = back > rays * .55 or (ground and w.z < -.01)
        if inside.any():
            e = np.empty(len(me.edges) * 2, np.int32); me.edges.foreach_get('vertices', e); e = e.reshape(-1, 2)
            for _ in range(3):
                su = np.zeros(n); c = np.zeros(n); ok = ~inside
                for x, y in ((0, 1), (1, 0)): k = ok[e[:, y]]; np.add.at(su, e[k, x], a[e[k, y]]); np.add.at(c, e[k, x], 1)
                do = inside & (c > 0); a[do] = su[do] / c[do] * .82; inside = inside & ~do
        if dim[0]: a *= [dim[0](*(m @ v.co)) for v in me.vertices]
        l = me.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); a = a.astype(np.float32); l.data.foreach_set('color', np.stack([a, a, a, np.ones_like(a)], 1).ravel()); me.color_attributes.active_color = l
    return objs
def done(path, **k):
    """Makes the meshes, darkens the corners and writes the file."""
    objs = [_mesh(b) for b in bags if b.V]; bpy.context.view_layer.update(); soft_shade(objs, **k); E = [(empty(*m[:2]), m[2:]) for m in marks]; [setattr(e.rotation_euler, 'z', m[0]) for e, m in E if m]; f = export(path, objs + [e for e, _ in E], shaded=False); P = np.concatenate([np.concatenate(b.V) for b in bags if b.V]); s = P.max(0) - P.min(0); lo = P.min(0)
    print('     %.2f wide, %.2f high, %.2f deep; from x %.2f, y %.2f, z %.2f' % (s[0], s[2], s[1], *lo), 'nodes:', ' '.join([b.name for b in bags if b.V][1:] + sorted({m[0] for m in marks}))); return f
def run(kinds):
    """kinds: {'Forge': (group, function, versions)}. Makes all, or those named on the command line: Forge, or Forge:2.
    A fourth value in kinds: also makes the plain _far of each. pic=C:/x.png makes a picture of them afterwards, with the other options of shots.py; pic=… look=1 only the picture."""
    want = {}; opt = [a for a in ARGS if '=' in a]; o = dict(a.split('=', 1) for a in opt); names = [a for a in ARGS if '=' not in a]; files = []
    for a in names: n, _, v = a.partition(':'); want.setdefault(n, []).extend([int(q) for q in v.split(',')] if v else [])
    for n, (g, fn, count, *more) in kinds.items():
        if names and n not in want: continue
        for v in range(1, count + 1):
            if want.get(n) and v not in want[n]: continue
            files.append(f'{g}/{n}_{v}')
            if 'look' not in o: far[0] = False; begin(v * 13 + len(n)); r = fn(v); (finish[0] or done)(files[-1], **(r or {}))
            if 'look' not in o and more: far[0] = True; begin(v * 13 + len(n)); r = fn(v); done(files[-1] + '_far', **(r or {})); far[0] = False
            if more and 'far' in o: files.append(files[-1] + '_far')
    if 'pic' in o: kit.ARGS = [o['pic']] + [a for a in opt if not a.startswith(('pic=', 'look=', 'far='))] + files; exec(compile(open(os.path.join(HERE, 'shots.py')).read(), 'shots.py', 'exec'), {'__file__': os.path.join(HERE, 'shots.py'), '__name__': 'shots'})
