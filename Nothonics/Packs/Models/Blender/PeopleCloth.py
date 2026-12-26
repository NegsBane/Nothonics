"""Clothes for People: cut around the body as clay, hung on it by a cloth simulation, then hemmed, lined and made light."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleBody import *

SR, SL, ER, EL = 'shoulder.r', 'shoulder.l', 'elbow.r', 'elbow.l'
def profile(z, pts): a = np.array(sorted(pts), float); return [np.interp(z, a[:, 0], a[:, i]) for i in range(1, a.shape[1])]
def skirt(c, pts, pleats=0, depth=0., k=.03, y0=0., seed=0, slant=0., back=0.):
    """Cloth below the waist: pts are (z, half width, half depth). pleats: how many folds hang at the hem, depth: how deep."""
    lo, hi = min(p[0] for p in pts), max(p[0] for p in pts); wide = max(p[1] for p in pts)
    def f(P):
        z = np.clip(P[:, 2], lo - .02, hi + .02); rx, ry = profile(z, pts); a = np.arctan2(P[:, 0], P[:, 1] - y0); t = np.clip((hi - z) / max(hi - lo, .01), 0, 1); m = 1.
        if pleats: w = a * pleats + 1.9 * np.sin(a * 2 + seed) + 1.1 * np.sin(a * 3 + 1.7 * seed + 1) + slant * t; m = 1 + depth * t ** .8 * (np.sin(w) + .35 * np.sin(2 * w + 1)) + .5 * depth * t * np.sin(a * 3 + seed)
        x, y = P[:, 0] / (rx * m), (P[:, 1] - y0 + back * t) / (ry * m); r = np.sqrt(x * x + y * y); d = (r - 1) * np.minimum(rx, ry) * .95; return np.maximum(d, np.maximum(P[:, 2] - hi, lo - P[:, 2]))
    return c.fn(f, (0, 0, (lo + hi) / 2), math.hypot(wide * 1.4, (hi - lo) / 2) + .05, k)
def sleeve(c, r, drop=0., end=0., k=.02, flat=1.):
    """r: thickness at the shoulder, above the elbow, below it and at the wrist; None ends it before. drop: how far the opening hangs down."""
    n = [x for x in r if x]
    c.cone((0, 0, -.045), (0, 0, -.27), min(r[0] * .9, .066), r[1], k, SR)
    if len(n) > 2: c.cone((0, .002, .0), (0, .004, -.235 - end), r[2], r[3], k, ER)
    if drop: c.cone((-.004, 0, -.10), (-drop * .55, -drop * .1, -.225 - end), r[2] * .9, r[3] * .95, .05, ER)
def arm_length(P): 
    """How far along the arm, from the shoulder: 0 to .285 is the upper arm, .54 the wrist. Points of the trunk have less than 0."""
    out = np.full(len(P), -1.)
    for s, e, x in ((SL, EL, -1), (SR, ER, 1)): q = into(s, P); a = np.where(-q[:, 2] > .285, .285 - into(e, P)[:, 2], -q[:, 2]); out = np.where((P[:, 0] * x > .19) & (np.abs(q[:, 0]) < .24), a, out)
    return out

class Piece:
    """Cloth on the way: points V, triangles T and where each point lay before it was hung (R)."""
    def __init__(s, V, T, R): s.V, s.T, s.R = V, T, R
    def cut(s, f):
        """Keeps where f(R) > 0; gives the rest."""
        V, T, _, up, R = split(s.V, s.T, f(s.R), s.R); a = tidy(V, T[up], R); b = tidy(V, T[~up], R); s.V, s.T, s.R = a; return Piece(*b)
    def copy(s): return Piece(s.V.copy(), s.T.copy(), s.R.copy())
    def normals(s):
        n = np.cross(s.V[s.T[:, 1]] - s.V[s.T[:, 0]], s.V[s.T[:, 2]] - s.V[s.T[:, 0]]); N = np.zeros_like(s.V); [np.add.at(N, s.T[:, i], n) for i in range(3)]; return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
    def over(s, layers, gap=.0055):
        """Pushed out of what is worn below it."""
        for q in layers:
            b = BVHTree.FromPolygons(q.V.tolist(), q.T.tolist()); N = q.normals()
            for _ in range(2):
                push = np.zeros((len(s.V), 3))
                for i, p in enumerate(s.V):
                    h, n, j, d = b.find_nearest(Vector(p), .035)
                    if h is None: continue
                    n = N[q.T[j]].sum(0); n = n / max(np.linalg.norm(n), 1e-9); k = float((p - np.array(h)) @ n)
                    if k < gap and np.linalg.norm(p - np.array(h) - k * n) < .004: push[i] = n * (gap - k)
                s.V = s.V + push
        return s
    def puff(s, d): s.V = s.V + s.normals() * (d(s.R)[:, None] if callable(d) else d); return s
    def mesh(s, name, material, triangles, thick=.004, depth=.04, W=None, lining=True, normals=True):
        """A light mesh with hems. W: weights as a function of the points before they were hung."""
        V, T, R = tidy(s.V, islands(s.V, s.T, 70 if triangles > 500 else 1), s.R); s = Piece(V, T, R); h = build('h', s.V, s.T); h = weld(h, 2e-5); l = low(h, triangles, name=name, normals=False); near = nearest(h, co(l)); N = share(nrm(h), near); bpy.data.objects.remove(h); set_normals(l, N); l.data.materials.append(mat(material)); r = Piece(s.V, s.T, s.R)
        hh = build('h', s.V, s.T); R = share(s.R, nearest(hh, co(l))); bpy.data.objects.remove(hh); w = (W or cloth_weights)(R if W is not weigh else co(l)) # tight things are tied where they lie now
        if lining: n = len(R); V0 = co(l); l = rim_n(l, thick, depth); idx = nearest_points(co(l), V0); w = w[idx]
        wrap_uv(l); skin(l, W=w, soften_=2); return l
def nearest_points(A, B):
    """For each point of A the nearest of B."""
    from mathutils.kdtree import KDTree
    k = KDTree(len(B)); [k.insert(Vector(p), i) for i, p in enumerate(B)]; k.balance(); return np.array([k.find(Vector(p))[1] for p in A])
def rim_n(o, thick, depth):
    n = np.empty(len(o.data.loops) * 3, np.float32); o.data.corner_normals.foreach_get('vector', n); l = np.empty(len(o.data.loops), np.int32); o.data.loops.foreach_get('vertex_index', l); N = np.zeros((len(o.data.vertices), 3)); np.add.at(N, l, n.reshape(-1, 3)); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); return rim(o, thick, depth, N=N)
def cloth_weights(R):
    """Skirts follow the legs; sleeves follow only the arm, also where they hang far down from it."""
    W = weigh_skirt(R); a = arm_length(R); m = smooth(a, .05, .14)[:, None]; S = np.zeros_like(W); e = smooth(a, .235, .335)
    for s, k in (('l', R[:, 0] < 0), ('r', R[:, 0] >= 0)): S[k, JOINTS.index('shoulder.' + s)] = 1 - e[k]; S[k, JOINTS.index('elbow.' + s)] = e[k]
    return W * (1 - m) + S * m
def islands(V, T, least=70):
    """Without small loose shreds."""
    part = np.arange(len(V))
    while True:
        q = part[T].min(1); w = part.copy(); [np.minimum.at(w, T[:, i], q) for i in range(3)]; w = w[w]
        if (w == part).all(): break
        part = w
    n = np.bincount(part[T[:, 0]], minlength=len(V)); keep = n[part[T[:, 0]]] >= min(least, n.max()); return T[keep]

def hem_low(clips): # a skirt: something is left in front of the thighs, between the legs
    return len(clips) > 0 and bool(min(f(np.array([[0., .15, .90]]))[0] for f in clips) > 0)
def hang(F, sex, h=.011, clips=(), pins=None, frames=40, shrink=-.03, box=None, keep=.0035, still=False, bend=.4, press=0., lo=0.55, under=None, room=.014):
    """The skin of the clay F, cut by clips, hung on the body. pins: how firmly each point is held (0 to 1). room: what skirts leave for the trousers below."""
    B0 = body(sex); B = (lambda P: B0(P) - room * smooth(-P[:, 2], -1.065, -1.015) - min(room, .020) * smooth(-P[:, 2], -.62, -.47)) if hem_low(clips) else B0
    lo_, hi_ = box or ((-.72, -.34, lo), (.72, .34, 1.60)); o = surface(F, lo_, hi_, h, 'cloth'); o = trim_to(o, *clips); act(o); R = co(o)
    if not still:
        b = under or surface(B, (-.72, -.22, -.02), (.72, .25, 1.62), .014, 'body'); b.modifiers.new('c', 'COLLISION'); b.collision.thickness_outer = .004; b.collision.cloth_friction = 12; b.collision.damping = .5; act(o)
        s = bpy.context.scene; s.frame_start = 1; s.frame_end = frames; g = o.vertex_groups.new(name='pin'); p = pins(R) if pins else np.zeros(len(R))
        for a in range(11): i = np.nonzero(np.round(p * 10) == a)[0]; g.add(i.tolist(), a / 10, 'REPLACE')
        m = o.modifiers.new('Cloth', 'CLOTH'); c = m.settings; c.quality = 6; c.mass = .3; c.air_damping = 3; c.tension_stiffness = c.compression_stiffness = 14; c.shear_stiffness = 6; c.bending_stiffness = bend; c.tension_damping = c.compression_damping = 8; c.shear_damping = 5; c.bending_damping = .6; c.vertex_group_mass = 'pin'; c.pin_stiffness = 1; c.shrink_min = shrink; m.collision_settings.collision_quality = 3; m.collision_settings.distance_min = .003; m.collision_settings.use_self_collision = False; m.point_cache.frame_start = 1; m.point_cache.frame_end = frames
        for f in range(1, frames + 1): s.frame_set(f)
        e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()); q = np.empty(len(R) * 3, np.float32); e.data.vertices.foreach_get('co', q); q = q.reshape(-1, 3).astype(float); bad = ~np.isfinite(q).all(1) | (np.linalg.norm(q - R, axis=1) > .3); q[bad] = R[bad]
        if not under: bpy.data.objects.remove(b)
        o.modifiers.clear(); o.vertex_groups.clear(); put(o, relax(o, q, 2, .5)); s.frame_set(1)
    q = co(o)
    if keep:
        for _ in range(3): d = B(q); n = Clay.grad(B, q, .002); q = q + n * np.clip(keep - d, 0, .03)[:, None]
    V, T = arrays(put(o, q)); bpy.data.objects.remove(o); return Piece(V, T, R)

# ---------------------------------------------------------------- things on clothes
def loops_of(V, T):
    """The open edges, as rings of point numbers in order."""
    d = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); key = np.sort(d, 1); u, i, c = np.unique(key, axis=0, return_inverse=True, return_counts=True); b = d[c[i.ravel()] == 1]; nxt = {a: e for a, e in b.tolist()}; out = []
    while nxt:
        a, e = nxt.popitem(); r = [a]
        while e != r[0] and e in nxt: r.append(e); e = nxt.pop(e)
        out.append((np.array(r), e == r[0]))
    return out
def even(P, step, closed=False, smooth_=3):
    """A line with equal steps, a little smoother."""
    P = np.asarray(P, float); Q = np.concatenate([P, P[:1]]) if closed else P; s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]); n = max(3, int(round(s[-1] / step))); t = np.linspace(0, s[-1], n + (0 if not closed else 1)); R = np.stack([np.interp(t, s, Q[:, i]) for i in range(3)], 1); R = R[:-1] if closed else R
    for _ in range(smooth_):
        A = (np.roll(R, 1, 0) + np.roll(R, -1, 0)) / 2; R = np.where(True, .5 * R + .5 * A, R) if closed else np.concatenate([R[:1], (.5 * R + .5 * A)[1:-1], R[-1:]])
    return R
def bead(V, T, r, material, step=.02, sides=5, name='bead', least=.1, W=None):
    """A round edge along all openings: rolled plate, cord, piping."""
    out = []
    for ring, closed in loops_of(V, T):
        P = V[ring]; L = np.linalg.norm(np.diff(P, axis=0), axis=1).sum()
        if L < least: continue
        out.append(tube(even(P, step, closed), r, sides, material, name, closed=closed))
    return out
def ribbon(P, N, width, material, name='strap', thick=.004, up=None, closed=False, edge=True):
    """A flat strap along the points P, lying with its back against the directions N."""
    P, N = np.asarray(P, float), np.asarray(N, float); n = len(P); T = np.stack([(P[(i + 1) % n] - P[i - 1]) if closed else P[min(i + 1, n - 1)] - P[max(i - 1, 0)] for i in range(n)]); T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9); N = N - (N * T).sum(1)[:, None] * T; N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); S = np.cross(T, N); w = np.asarray(width if hasattr(width, '__len__') else [width] * n)[:, None] / 2
    prof = ((-1, 0), (-1, .75), (-.78, 1.), (.78, 1.), (1, .75), (1, 0)) if edge else ((-1, 0), (-.9, 1), (.9, 1), (1, 0)); rows = [P + S * w * a + N * thick * b for a, b in prof]; V = np.concatenate(rows); F = []; U = []; run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); run = np.append(run, run[-1] + np.linalg.norm(P[0] - P[-1])); ph = rnd(0, 5)
    for a in range(len(prof) - 1):
        for i in range(n if closed else n - 1): j = (i + 1) % n; F.append((a * n + i, a * n + j, (a + 1) * n + j, (a + 1) * n + i)); u0, u1 = prof[a][0] * w[0, 0], prof[a + 1][0] * w[0, 0]; U += [(u0 + ph, run[i]), (u0 + ph, run[i + 1]), (u1 + ph, run[i + 1]), (u1 + ph, run[i])]
    if not closed: m = len(prof); F += [tuple(a * n for a in range(m)), tuple(a * n + n - 1 for a in range(m - 1, -1, -1))]; U += [(prof[a][0] * w[0, 0] + ph, prof[a][1] * thick) for a in range(m)] + [(prof[a][0] * w[0, 0] + ph, prof[a][1] * thick) for a in range(m - 1, -1, -1)]
    o = new(name, V, F, material, U); o.data.update()
    if len(o.data.polygons) and np.dot(np.array(o.data.polygons[2 * (n if closed else n - 1) + 1].normal), N[1]) < 0: o.data.flip_normals()
    return soften(o, 50)
def around(piece, z, wide=0., out=.0, n=48, tilt=0., sag=0., only=None, k=5):
    """A ring that lies on clothes at the height z (before hanging): what a belt goes along. Gives points and directions outwards. tilt: lower at the right side, sag: lower in front."""
    V = piece.V; a = np.linspace(0, math.tau, n, endpoint=False); d = np.stack([np.sin(a), np.cos(a), 0 * a], 1); zz = z + tilt * d[:, 0] - sag * np.maximum(d[:, 1], 0); trunk = arm_length(piece.R) < 0; r = np.zeros(n)
    ang = np.arctan2(V[:, 0], V[:, 1]); rad = np.hypot(V[:, 0], V[:, 1])
    for i in range(n): m = trunk & (np.abs(V[:, 2] - zz[i]) < wide / 2 + .012) & (np.abs((ang - a[i] + math.pi) % math.tau - math.pi) < math.pi / n * 1.6); r[i] = np.max(rad[m]) if m.any() else 0
    r = np.where(r == 0, r[r > 0].mean() if (r > 0).any() else .14, r)
    for _ in range(k): r = np.maximum(r, (np.roll(r, 1) + np.roll(r, -1)) / 2) * .5 + .5 * (np.roll(r, 1) + np.roll(r, -1)) / 2
    P = d * (r + out)[:, None]; P[:, 2] = zz; return P, d
def buckle(at_, out, size=.05, high=None, material='Brass', side=(1, 0, 0), kind=0):
    """A frame with a pin. at_: its middle, out: away from the body."""
    out = np.array(out, float); out /= np.linalg.norm(out); u = np.array(side, float); u -= out * (u @ out); u /= np.linalg.norm(u); v = np.cross(out, u); h = (high or size * 1.1) / 2; w = size / 2; at_ = np.array(at_) + out * .005; p = lambda a, b, c=0.: at_ + u * a + v * b + out * c; r = size * .072
    if kind == 0: ring = [p(-w, -h), p(0, -h * 1.05), p(w, -h), p(w * 1.05, 0), p(w, h), p(0, h * 1.05), p(-w, h), p(-w * 1.05, 0)]
    else: ring = [p(w * 1.05 * math.cos(a), h * math.sin(a)) for a in np.linspace(0, math.tau, 12, endpoint=False)]
    return [tube([list(q) for q in ring], r, 6, material, 'buckle', closed=True, angle=80), tube([list(p(-w * .9, 0, .001)), list(p(0, 0, r * 1.2)), list(p(w * .98, 0, r * 1.1))], r * .62, 5, material, 'pin')]
def pouch(at_, out, size=(.085, .045, .095), material='Leather', seed=0, flap=True, stud='Brass'):
    """A bag that hangs from a belt. at_: where its upper edge touches."""
    w, d, h = size; c = Clay(sym=False); c.egg((0, d * .42, -h * .60), (w * .50, d * .55, h * .44), .02); c.egg((0, d * .36, -h * .25), (w * .43, d * .40, h * .26), .03); c.plane((0, .001, 0), (0, -1, 0), .004); n_ = lambda P: .0016 * fbm(P * 38 + seed, 2, seed) + .0022 * np.sin(P[:, 0] * 260 + seed) * smooth(P[:, 2], -h * .45, -h * .15); c.fine = n_
    o = low(surface(c, (-w * .7, -.01, -h * 1.15), (w * .7, d * 1.2, .02), .0045), 260); o.data.materials.append(mat(material)); smart_uv(o); out_ = [o]
    if flap:
        rows = []
        for y, z, k in ((.002, .004, .98), (d * .45, .010, 1.), (d * .86, -h * .10, 1.), (d * 1.02, -h * .30, .98), (d * 1.05, -h * .46, .62)): rows.append([(x * w * .5 * k, y * (1 - .16 * abs(x) ** 3), z - .004 * abs(x) ** 2) for x in np.linspace(-1, 1, 7)])
        V = np.array(rows).reshape(-1, 3); F = [(i * 7 + j, i * 7 + j + 1, (i + 1) * 7 + j + 1, (i + 1) * 7 + j) for i in range(4) for j in range(6)]; p = build('flap', V, np.array([t for f in F for t in ((f[0], f[1], f[2]), (f[0], f[2], f[3]))]), material)
        if p.data.polygons[20].normal.y < 0: p.data.flip_normals()
        p = rim(p, .003, .02); smart_uv(p); out_ += [p, nail((0, d * 1.07, -h * .37), (0, 1, 0), .007, stud)]
    out = np.array(out, float); a = math.degrees(math.atan2(-out[0], out[1]))
    for q in out_: place(q, at_, (0, 0, a))
    return out_
def sash(piece, z, wide=.06, material='Cloth@belt', ends=.28, side=.05, seed=0, folds=3, sway=.02):
    """A cloth belt with a knot and hanging ends."""
    P, N = around(piece, z, wide, .002, 40); out = []; rows = []; m = folds * 3 + 1
    for j in range(m): t = j / (m - 1) * 2 - 1; q = P.copy(); q[:, 2] += t * wide / 2 * (1 - .28 * np.exp(-((np.arange(40) - 1) / 3.) ** 2)) + .003 * np.sin(np.arange(40) * .5 + j); q += N * (.004 + .0035 * (j % 3 == 1) + .003 * (1 - t * t)); rows.append(q)
    V = np.concatenate(rows); F = [(a * 40 + i, a * 40 + (i + 1) % 40, (a + 1) * 40 + (i + 1) % 40, (a + 1) * 40 + i) for a in range(m - 1) for i in range(40)]; o = build('sash', V, np.array([t for f in F for t in ((f[0], f[1], f[2]), (f[0], f[2], f[3]))]), material)
    if o.data.polygons[4].normal @ Vector(N[1]) < 0: o.data.flip_normals()
    wrap_uv(o); out.append(rim(o, .004, .01)); wrap_uv(out[0]); f = np.array([side, np.interp(side, P[np.argsort(P[:, 0])][:, 0], np.where(P[np.argsort(P[:, 0])][:, 1] > 0, P[np.argsort(P[:, 0])][:, 1], .1)), z]); i = np.argmin(np.linalg.norm(P - [side, 1, z], axis=1) + 9 * (P[:, 1] < 0)); f = P[i] + N[i] * .012
    c = Clay(sym=False); c.egg((0, 0, 0), (wide * .34, .016, wide * .30), .01, (0, 18, 0)); c.cone((-wide * .1, .012, wide * .25), (wide * .05, .012, -wide * .28), wide * .14, wide * .13, .008); k = low(surface(c, (-.05, -.04, -.05), (.05, .05, .05), .004), 160); k.data.materials.append(mat(material)); place(smart_uv(k), f); out.append(k)
    for s, l in ((-1, ends), (1, ends * .82)):
        if not ends: break
        Q = [f + np.array([s * (.006 + .018 * t + sway * math.sin(t * 3 + seed + s) * t), .004 + .012 * math.sin(t * 2.2) - .01 * t, -t * l]) for t in np.linspace(0, 1, 8)]; out.append(cloth_tail(Q, [wide * (.42 + .30 * t) for t in np.linspace(0, 1, 8)], (0, 1, 0), material, s + seed))
    return out
def cloth_tail(Q, w, out, material, seed=0, thick=.003):
    """A hanging end of cloth with soft folds across."""
    Q = np.asarray(Q); n = len(Q); S = np.linspace(-1, 1, 7); V = np.array([q + np.array([1, 0, 0]) * s * w[i] / 2 + np.array(out) * .006 * math.sin(s * 4 + seed + i * .15) for i, q in enumerate(Q) for s in S]); F = np.array([t for i in range(n - 1) for j in range(6) for a in [(i * 7 + j, i * 7 + j + 1, (i + 1) * 7 + j + 1, (i + 1) * 7 + j)] for t in ((a[0], a[1], a[2]), (a[0], a[2], a[3]))]); o = build('tail', V, F, material)
    if o.data.polygons[len(F) // 2].normal @ Vector(out) < 0: o.data.flip_normals()
    o = rim(o, thick, 9); return wrap_uv(o)
def stitches(P, N, material='Linen', step=.012, size=.006, r=.0011):
    """Thread along a line."""
    P = even(P, step, False, 0); out = []
    for i in range(0, len(P) - 1): d = P[i + 1] - P[i]; d = d / np.linalg.norm(d); a = P[i] + d * step * .2; b = a + d * size; m = (a + b) / 2 + N[min(i, len(N) - 1)] * r; out.append(tube([list(a), list(m), list(b)], r, 3, material, 'thread', caps=False))
    return out

# ---------------------------------------------------------------- plates and straps, and things of which there are two
K, A_, T_, W_ = 'knee.r', 'ankle.r', 'thigh.r', 'wrist.r'
def fold(P): Q = P.copy(); Q[:, 0] = np.abs(Q[:, 0]); return Q
def half(o, *more):
    """The other side, mirrored."""
    out = [o, *more]
    for q in list(out):
        m = copy(q); c = co(m); c[:, 0] *= -1; n = np.empty(len(q.data.vertices) * 3, np.float32); put(m, c); m.data.flip_normals(); out.append(m)
    return out
def paired(objs, name, W=None, rigid=None):
    """Makes the left one too and ties both. rigid: the joint without its side."""
    r = join(objs, name); m = copy(r); N = corner(r); c = co(m); c[:, 0] *= -1; put(m, c); m.data.flip_normals(); set_normals(m, N * [-1, 1, 1])
    for o, s in ((r, 'r'), (m, 'l')): skin(o, rigid=f'{rigid}.{s}') if rigid else skin(o, W=(W or weigh)(co(o)), soften_=2)
    return join([r, m], name)
def corner(o):
    n = np.empty(len(o.data.loops) * 3, np.float32); o.data.corner_normals.foreach_get('vector', n); l = np.empty(len(o.data.loops), np.int32); o.data.loops.foreach_get('vertex_index', l); N = np.zeros((len(o.data.vertices), 3)); np.add.at(N, l, n.reshape(-1, 3)); return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
def shell(F, box, clips, h, tris, material, name='part', thick=.003, depth=.03, line=True, weights=None, eps=.0025):
    """A thin thing on the shape F: cut out, made light, with turned edges."""
    o = surface(F, *box, h, name); o = trim_to(o, *clips) if clips else o; l = low(o, tris, name=name); bpy.data.objects.remove(o); N = Clay.grad(F, co(l), eps); set_normals(l, N); l.data.materials.append(mat(material))
    if line: l = rim(l, thick, depth, N=N)
    return wrap_uv(l)
def plate(F, box, clips, h, tris, material, r=.0032, name='plate', thick=.004, bead_mat=None, depth=.05):
    """A hammered plate with a rolled edge."""
    G = lambda P: F(P) - .0006 * fbm(P * 45, 2, 8); o = surface(G, *box, h, name); o = trim_to(o, *clips); V, T = arrays(o); b = bead(V, T, r, bead_mat or material, .016) if r else []; l = low(o, tris, name=name); bpy.data.objects.remove(o); N = Clay.grad(G, co(l), .003); set_normals(l, N); l.data.materials.append(mat(material)); l = rim(l, thick, depth, N=N); return [wrap_uv(l), *b]
def strap_round(F, joint, z, w, out=.002, material='LeatherDark', closed=True, r=.10, tilt=0., n=20, metal='Iron', angle=200, y=0.):
    a = np.linspace(0, math.tau, n, endpoint=False); q = np.array([at(joint, (r * math.sin(x), r * math.cos(x) + y, z + tilt * math.cos(x))) for x in a]); q = project(q, lambda P: F(P) - out, 12, .03); N = Clay.grad(F, q, .004); i = int(angle / 360 * n) % n; return [ribbon(q, N, w, material, 'strap', .003, closed=True)] + buckle(q[i] + N[i] * .002, N[i], w * 1.2, w * 1.3, metal, side=q[(i + 1) % n] - q[i])
def stud(F, p): q = project(np.array([p]), F, 12, .03); return tuple(q[0]), tuple(Clay.grad(F, q, .003)[0])
def finish(objs, joint=None, W=None):
    """Joins small things and ties them: rigid to a joint, or softly like cloth."""
    o = join(objs)
    return skin(o, rigid=joint) if joint else skin(o, W=(W or cloth_weights)(co(o)), soften_=1)
