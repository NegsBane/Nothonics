"""Tools for people: clay that is mixed from round shapes, the engine's skeleton, weights, clothes and faces.

People are not turned to the kit's -y rule: they stand in the engine's bind pose and look towards +y in Blender, which is the
engine's -z, exactly like the body that `NtModel out.glb --folk={...}` writes: 1.8 m high, arms 0.9 rad and legs 0.12 rad from the
body, 17 joints. The left side is at -x. All parts of the group People share this skeleton, place and scale.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeoplePack import pack
from kit import *
import openvdb

# ---------------------------------------------------------------- the skeleton, as makeHumanSkeleton() has it
ARM, LEG = .9, .12
_J = [('hips', None, (0, 0, .96)), ('spine', 'hips', (0, -.005, 1.08)), ('chest', 'spine', (0, -.01, 1.26)), ('neck', 'chest', (0, -.015, 1.49)), ('head', 'neck', (0, -.005, 1.58)),
      ('shoulder.l', 'chest', (-.185, -.01, 1.425)), ('elbow.l', 'shoulder.l', (-.185, -.01, 1.14)), ('wrist.l', 'elbow.l', (-.185, -.01, .885)),
      ('shoulder.r', 'chest', (.185, -.01, 1.425)), ('elbow.r', 'shoulder.r', (.185, -.01, 1.14)), ('wrist.r', 'elbow.r', (.185, -.01, .885)),
      ('thigh.l', 'hips', (-.095, 0, .92)), ('knee.l', 'thigh.l', (-.095, 0, .5)), ('ankle.l', 'knee.l', (-.095, 0, .085)),
      ('thigh.r', 'hips', (.095, 0, .92)), ('knee.r', 'thigh.r', (.095, 0, .5)), ('ankle.r', 'knee.r', (.095, 0, .085))]
JOINTS = [j[0] for j in _J]
_REST = {n: np.array(p, float) for n, _, p in _J}; PARENT = {n: p for n, p, _ in _J}
def _lean(a): return np.array([[math.cos(a), 0, -math.sin(a)], [0, 1, 0], [math.sin(a), 0, math.cos(a)]]) # about y; a > 0 lifts the right side outwards
FRAME = {} # joint: (place, axes): x to the right, y forward, z up along the limb, so that arms and legs go down their -z
for _n, _p, _at in _J:
    turn = {'shoulder.r': ARM, 'shoulder.l': -ARM, 'thigh.r': LEG, 'thigh.l': -LEG}.get(_n, 0.)
    if _p is None: FRAME[_n] = (np.array(_at, float), np.eye(3))
    else: o, r = FRAME[_p]; FRAME[_n] = (o + r @ (_REST[_n] - _REST[_p]), r @ _lean(turn))
def at(joint, *p):
    """Points of a joint's space in the world: x right, y forward, z up along the limb."""
    o, r = FRAME[joint]; return o + np.asarray(p if len(p) == 3 else p[0], float) @ r.T
def into(joint, P): o, r = FRAME[joint]; return (P - o) @ r

def skeleton():
    a = bpy.data.objects.get('Armature')
    if a: return a
    a = bpy.data.objects.new('Armature', bpy.data.armatures.new('Armature')); bpy.context.scene.collection.objects.link(a); act(a); bpy.ops.object.mode_set(mode='EDIT')
    for n, p, _ in _J:
        b = a.data.edit_bones.new(n); o, r = FRAME[n]; b.head = o; b.tail = o + r[:, 2] * .1
        m = np.stack([r[:, 0], r[:, 2], -r[:, 1]], 1); b.matrix = Matrix.Translation(o) @ Matrix(m.tolist()).to_4x4() # the engine's axes: y up, -z forward
        if p: b.parent = a.data.edit_bones[p]
    bpy.ops.object.mode_set(mode='OBJECT'); return a

_BONES = [('hips', (0, .1, 0), .14), ('spine', (0, .17, 0), .14), ('chest', (0, .2, 0), .16), ('neck', (0, .08, 0), .06), ('head', (0, .2, 0), .075)]
for _s in 'lr': _BONES += [('shoulder.' + _s, (0, -.285, 0), .052), ('elbow.' + _s, (0, -.255, 0), .042), ('wrist.' + _s, (0, -.12, 0), .034), ('thigh.' + _s, (0, -.42, 0), .082), ('knee.' + _s, (0, -.415, 0), .052), ('ankle.' + _s, (0, -.05, -.08), .05)]
def weigh(P, joints=None):
    """The engine's own weights (weighHuman in Figure.cpp), which the bodies of `NtModel --folk` have: n x 17."""
    W = np.zeros((len(P), 17))
    for j, end, r in _BONES:
        if joints and j not in joints: continue
        q = into(j, P); e = np.array([end[0], -end[2], end[1]]); t = np.clip(q @ e / (e @ e), 0, 1); d = np.linalg.norm(q - t[:, None] * e, axis=1) / r; w = 1 / (.05 + d ** 8)
        side = P[:, 0] * (1 if j.endswith('.r') else -1)
        if j[:4] in ('thig', 'knee', 'ankl'): w = w * smooth(side, -.02, .02)
        elif j[:4] in ('shou', 'elbo', 'wris'): q = into('shoulder.' + j[-1], P); w = w * smooth(side, .05, .12) * smooth(np.hypot(q[:, 0], q[:, 1] * .8), .155, .080) # not the ribs below the arm
        W[:, JOINTS.index(j)] = w
    return W / np.maximum(W.sum(1, keepdims=True), 1e-9)
def weigh_skirt(P, knees=.45):
    """Cloth below the hips: both legs carry it, each on its side; long cloth follows the shins a little."""
    W = weigh(P); low = smooth(-P[:, 2], -1.0, -.77) * .94; right = smooth(P[:, 0], -.10, .10); k = smooth(-P[:, 2], -.62, -.25) * knees; S = np.zeros_like(W)
    S[:, 0] = 1 - low
    for s, q in (('l', 1 - right), ('r', right)): S[:, JOINTS.index('thigh.' + s)] = low * q * (1 - k); S[:, JOINTS.index('knee.' + s)] = low * q * k
    m = smooth(-P[:, 2], -1.05, -.93)[:, None]; return W * (1 - m) + S * m
def edges(o): e = np.empty(len(o.data.edges) * 2, np.int64); o.data.edges.foreach_get('vertices', e); return e.reshape(-1, 2)
def relax(o, A, times=5, k=.5):
    """Smooths numbers over a mesh."""
    e = edges(o); n = np.bincount(e.ravel(), minlength=len(A)).astype(float); A = A.astype(float).copy(); two = A.ndim > 1
    for _ in range(times):
        s = np.zeros_like(A); np.add.at(s, e[:, 0], A[e[:, 1]]); np.add.at(s, e[:, 1], A[e[:, 0]]); m = s / np.maximum(n, 1)[:, None] if two else s / np.maximum(n, 1); A += k * (m - A)
    return A
def skin(o, W=None, rigid=None, joints=None, soften_=6):
    """Ties a mesh to the skeleton: by the engine's weights, or all to one joint."""
    if rigid: W = np.zeros((len(o.data.vertices), 17)); W[:, JOINTS.index(rigid)] = 1
    elif W is None: W = weigh(co(o), joints)
    if soften_ and not rigid: W = relax(o, W, soften_)
    low = np.sort(W, 1)[:, -4][:, None]; W = np.where((W >= low) & (W > .004), W, 0); W /= W.sum(1, keepdims=True); o.vertex_groups.clear()
    a = np.zeros(len(W) * 17, np.float32); a = W
    for j, n in enumerate(JOINTS):
        g = o.vertex_groups.new(name=n); i = np.nonzero(a[:, j])[0]
        for w in np.unique(np.round(a[i, j], 3)): g.add(i[np.round(a[i, j], 3) == w].tolist(), float(w), 'REPLACE')
    s = skeleton(); o.parent = s; m = o.modifiers.new('Armature', 'ARMATURE'); m.object = s; return o

# ---------------------------------------------------------------- clay
def smin(a, b, k): h = np.maximum(k - np.abs(a - b), 0) / k; return np.minimum(a, b) - h * h * k * .25
def rot(x=0, y=0, z=0): return np.array(Euler([math.radians(q) for q in (x, y, z)]).to_matrix())
class Clay:
    """Round shapes that melt together. sym: made for x > 0 and mirrored. Each op: k is how softly it joins; cut=True takes away."""
    def __init__(self, sym=True): self.ops = []; self.sym = sym; self.soft = 0.; self.bend = None; self.fine = None; self.margin = .001
    def add(self, f, c, R, k, cut): self.ops.append((f, np.asarray(c, float), R, max(k, 1e-5), cut)); return self
    def egg(self, c, r, k=.02, turn=None, frame=None, cut=False):
        r = np.asarray((r,) * 3 if isinstance(r, (int, float)) else r, float); M = np.eye(3) if turn is None else (rot(*turn) if len(np.shape(turn)) == 1 else np.asarray(turn))
        if frame: c = at(frame, c); M = FRAME[frame][1] @ M
        c = np.asarray(c, float)
        def f(P): q = (P - c) @ M; a = np.sqrt(((q / r) ** 2).sum(1)); b = np.sqrt(((q / (r * r)) ** 2).sum(1)); return np.where(a < 1e-6, -r.min(), a * (a - 1) / np.maximum(b, 1e-9))
        return self.add(f, c, r.max(), k, cut)
    def cone(self, a, b, ra, rb=None, k=.02, frame=None, cut=False, flat=None):
        """From a to b. flat: (direction, factor) makes it thinner that way."""
        rb = ra if rb is None else rb
        if frame: a, b = at(frame, a), at(frame, b)
        a, b = np.asarray(a, float), np.asarray(b, float); ba = b - a; l = ba @ ba; c = (a + b) / 2; n = None
        if flat: n = np.asarray(flat[0], float); n = FRAME[frame][1] @ n if frame else n; n = n / np.linalg.norm(n); g = 1 / flat[1] - 1
        def f(P):
            q = P - a; t = np.clip(q @ ba / max(l, 1e-12), 0, 1); e = q - t[:, None] * ba
            if n is not None: e = e + (e @ n * g)[:, None] * n
            d = np.linalg.norm(e, axis=1) - (ra + (rb - ra) * t); return d * (flat[1] ** .5 if n is not None else 1)
        return self.add(f, c, math.sqrt(l) / 2 + max(ra, rb), k, cut)
    def line(self, pts, radii, k=.01, steps=4, frame=None, cut=False, inner=None):
        """A soft line of one thickness after another, as one shape."""
        P0 = [at(frame, p) for p in pts] if frame else [np.asarray(p, float) for p in pts]; Q = np.array([list(v) for v in curve(P0, steps)]); r = np.interp(np.linspace(0, 1, len(Q)), np.linspace(0, 1, len(P0)), radii if hasattr(radii, '__len__') else [radii] * len(P0)); c = (Q.max(0) + Q.min(0)) / 2; R = np.linalg.norm(Q - c, axis=1).max() + r.max()
        def f(P):
            d = np.full(len(P), 1e3)
            for i in range(len(Q) - 1):
                ba = Q[i + 1] - Q[i]; q = P - Q[i]; t = np.clip(q @ ba / max(ba @ ba, 1e-12), 0, 1); d = np.minimum(d, np.sqrt(((q - t[:, None] * ba) ** 2).sum(1)) - (r[i] + (r[i + 1] - r[i]) * t))
            return d
        return self.add(f, c, R, k, cut)
    def fn(self, f, c, R, k=.005, cut=False): return self.add(f, c, R, k, cut)
    def plane(self, p, n, k=.002, frame=None):
        """Takes away what lies beyond p in the direction n."""
        if frame: p = at(frame, p); n = FRAME[frame][1] @ np.asarray(n, float)
        p = np.asarray(p, float); n = np.asarray(n, float); n = n / np.linalg.norm(n); return self.add(lambda P: -((P - p) @ n), (0, 0, 0), 1e6, k, True)
    def __call__(self, P):
        P = np.asarray(P, float)
        if self.bend: P = self.bend(P)
        if self.sym: P = P.copy(); a = np.abs(P[:, 0]); e = self.soft; P[:, 0] = np.where(a < e, a * a / (2 * e) + e / 2, a) if e else a # soft: no crease where both halves meet
        d = np.full(len(P), 1e3)
        for f, c, R, k, cut in self.ops:
            if R > 1e5: i = slice(None); Q = P
            else:
                lb = np.sqrt(((P - c) ** 2).sum(1)) - R; i = np.nonzero(lb < (-d if cut else d) + k + self.margin)[0] if not cut else np.nonzero(lb < k - d + .0)[0]
                if not len(i): continue
                Q = P[i]
            e = f(Q); d[i] = -smin(-d[i], e, k) if cut else smin(d[i], e, k)
        if self.fine: d = d - self.fine(P)
        return d
    def grad(self, P, e=.0012):
        g = np.zeros((len(P), 3))
        for s in ((1, 1, 1), (1, -1, -1), (-1, 1, -1), (-1, -1, 1)): s = np.array(s, float); g += self(P + s * e)[:, None] * s
        return g / np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-12)
def project(P, F, times=3, far=.004):
    for _ in range(times):
        e = .0008; d = F(P); G = np.zeros((len(P), 3))
        for s in ((1, 1, 1), (1, -1, -1), (-1, 1, -1), (-1, -1, 1)): s = np.array(s, float); G += F(P + s * e)[:, None] * s
        G /= 4 * e; P = P - np.clip(d / np.maximum((G * G).sum(1), .25), -far, far)[:, None] * G
    return P
def surface(F, lo, hi, h, name='clay', fine=0, material=None):
    """The skin of a clay between two corners, as a mesh with edges of about h; fine: how often it is divided and pressed onto the shape."""
    lo, hi = np.asarray(lo, float), np.asarray(hi, float); m = 6; N = np.ceil((hi - lo) / (h * m)).astype(int) + 1; ax = [lo[i] + np.arange(N[i] + 1) * h * m for i in range(3)]
    C = np.stack(np.meshgrid(*ax, indexing='ij'), -1).reshape(-1, 3); D = F(C).reshape(N + 1); near = np.zeros(N, bool); lim = h * m * 1.9
    cor = np.stack([D[i:N[0] + i, j:N[1] + j, k:N[2] + k] for i in (0, 1) for j in (0, 1) for k in (0, 1)]); near = (np.abs(cor).min(0) < lim) | ((cor.min(0) < 0) & (cor.max(0) > 0)); inside = cor.mean(0) < 0
    A = np.where(np.repeat(np.repeat(np.repeat(inside, m, 0), m, 1), m, 2), -1., 1.).astype(np.float32) * h * 3; idx = np.argwhere(near); o = np.stack(np.meshgrid(*[np.arange(m)] * 3, indexing='ij'), -1).reshape(-1, 3)
    for s in range(0, len(idx), 4000): g = (idx[s:s + 4000, None] * m + o[None]).reshape(-1, 3); A[g[:, 0], g[:, 1], g[:, 2]] = np.clip(F(lo + g * h), -h * 3, h * 3)
    A[0] = A[-1] = h; A[:, 0] = A[:, -1] = h; A[:, :, 0] = A[:, :, -1] = h
    G = openvdb.FloatGrid(h * 3); G.copyFromArray(A); V, Q = G.convertToQuads(0.); V = V * h + lo
    e = np.array(V); me = bpy.data.meshes.new(name); me.from_pydata(e.tolist(), [], Q.astype(int).tolist()); me.update()
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    q = Q.astype(int)[::max(1, len(Q) // 400)]; n = np.cross(e[q[:, 2]] - e[q[:, 0]], e[q[:, 3]] - e[q[:, 1]]); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12); m = e[q].mean(1)
    if (F(m + n * h * .3) - F(m - n * h * .3)).sum() < 0: me.flip_normals()
    put(o, project(relax(o, co(o), 1, .4), F))
    for _ in range(fine): act(o); modify(o, 'SUBSURF', levels=1, subdivision_type='SIMPLE'); put(o, project(co(o), F, 2))
    o.data.shade_smooth()
    if material: o.data.materials.append(mat(material))
    return o

# ---------------------------------------------------------------- meshes
def arrays(o):
    """Points and triangles."""
    o.data.calc_loop_triangles(); t = np.empty(len(o.data.loop_triangles) * 3, np.int64); o.data.loop_triangles.foreach_get('vertices', t); return co(o), t.reshape(-1, 3)
def build(name, V, T, material=None):
    o = new(name, V, T.tolist() if hasattr(T, 'tolist') else T); o.data.shade_smooth()
    if material: o.data.materials.append(mat(material))
    return o
def split(V, T, f, *more):
    """Cuts triangles along f = 0, with new points on the line. Gives points, triangles, f, a True for each triangle where f > 0, and `more` numbers of each point."""
    f = np.where(np.abs(f) < 1e-7, 1e-7, f); s = f > 0; c = s[T].sum(1); keep = T[(c == 0) | (c == 3)]; X = T[(c == 1) | (c == 2)]
    odd = np.where((s[X].sum(1) == 1)[:, None], s[X], ~s[X]).argmax(1); r = np.arange(len(X)); a, b, d = X[r, odd], X[r, (odd + 1) % 3], X[r, (odd + 2) % 3]
    E = np.concatenate([np.stack([a, b], 1), np.stack([a, d], 1)]); K, inv = np.unique(np.sort(E, 1), axis=0, return_inverse=True); inv = inv.ravel(); t = (f[K[:, 0]] / (f[K[:, 0]] - f[K[:, 1]]))[:, None]
    mix = lambda A: np.concatenate([A, (A[K[:, 0]] * (1 - t) + A[K[:, 1]] * t) if A.ndim > 1 else A[K[:, 0]] * (1 - t[:, 0]) + A[K[:, 1]] * t[:, 0]])
    p = len(V) + inv[:len(X)]; q = len(V) + inv[len(X):]; T2 = np.concatenate([keep, np.stack([a, p, q], 1), np.stack([p, b, d], 1), np.stack([p, d, q], 1)]); V2 = mix(V); f2 = np.concatenate([f, np.zeros(len(K))])
    up = f2[T2].sum(1) > 0; return (V2, T2, f2, up) + tuple(mix(np.asarray(m, float)) for m in more)
def tidy(V, T, *more):
    """Without points that no triangle uses."""
    u, i = np.unique(T, return_inverse=True); return (V[u], i.reshape(-1, 3)) + tuple(np.asarray(m)[u] for m in more)
def trim_to(o, *fs):
    """Keeps only what is where all f(points) > 0, with a clean edge."""
    V, T = arrays(o); ms = list(o.data.materials); n = o.name; bpy.data.objects.remove(o)
    for f in fs: V, T, _, up = split(V, T, f(V)); V, T = tidy(V, T[up])
    o = build(n, V, T); [o.data.materials.append(m) for m in ms]; return weld(o, 1e-4)
def weld(o, d=1e-5): bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=d); bmesh.ops.dissolve_degenerate(bm, dist=1e-6, edges=bm.edges); bm.to_mesh(o.data); bm.free(); o.data.update(); return o
def tree(o): V, T = arrays(o); return BVHTree.FromPolygons(V.tolist(), T.tolist()), V, T
def nearest(o, P):
    """For each point: the triangle of o that is nearest, and where on it (three shares)."""
    b, V, T = tree(o); r = [b.find_nearest(Vector(p)) for p in P]; i = np.array([q[2] if q[2] is not None else 0 for q in r]); h = np.array([q[0] if q[0] is not None else (0, 0, 0) for q in r], float); A, B, C = V[T[i, 0]], V[T[i, 1]], V[T[i, 2]]
    v0, v1, v2 = B - A, C - A, h - A; d00, d01, d11, d20, d21 = [(x * y).sum(1) for x, y in ((v0, v0), (v0, v1), (v1, v1), (v2, v0), (v2, v1))]; den = np.maximum(d00 * d11 - d01 * d01, 1e-18); v = (d11 * d20 - d01 * d21) / den; w = (d00 * d21 - d01 * d20) / den
    return T[i], np.clip(np.stack([1 - v - w, v, w], 1), 0, 1), h
def share(A, near): T, w, _ = near; return (A[T] * (w[..., None] if A.ndim > 1 else w)).sum(1)
def set_normals(o, N): o.data.shade_smooth(); N = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); o.data.normals_split_custom_set_from_vertices(N.tolist()); return o
def low(high, triangles, normals=True, name=None, sym=False):
    """A light copy that keeps the light of the fine one. sym: both halves are alike and meet at x = 0."""
    if sym:
        h = copy(high); V, T = arrays(h); bpy.data.objects.remove(h); V, T, _, up = split(V, T, V[:, 0]); V, T = tidy(V, T[up]); V[np.abs(V[:, 0]) < 1e-6, 0] = 0; l = build(name or high.name, V, T); decimate(l, triangles // 2); c = co(l); c[c[:, 0] < 4e-4, 0] = 0; put(l, c); modify(l, 'MIRROR', use_axis=(True, False, False), merge_threshold=1e-4); weld(l, 1e-5)
        for m in high.data.materials: l.data.materials.append(m)
    else: l = decimate(copy(high), triangles); l.name = l.data.name = name or high.name
    if normals: set_normals(l, share(nrm(high), nearest(high, co(l))))
    return l
def rim(o, thick=.005, depth=.05, N=None):
    """Gives open cloth a thickness that shows: its edges turn over, and a lining goes in as far as depth. o: triangles; the points keep their order."""
    V, T = arrays(o); N = nrm(o) if N is None else N; e = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1); d = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); u, i, c = np.unique(e, axis=0, return_inverse=True, return_counts=True); b = d[c[i.ravel()] == 1]
    far = np.full(len(V), 1e3); far[np.unique(b)] = 0
    for _ in range(40):
        q = np.minimum(far[d[:, 0]], far[d[:, 1]] + np.linalg.norm(V[d[:, 0]] - V[d[:, 1]], axis=1)); w = far.copy(); np.minimum.at(w, d[:, 0], q); np.minimum.at(w, d[:, 1], far[d[:, 0]] + np.linalg.norm(V[d[:, 0]] - V[d[:, 1]], axis=1))
        if np.allclose(w, far): break
        far = w
    inn = T[(far[T] < depth).all(1)]; ids = np.unique(np.concatenate([inn.ravel(), b.ravel()])); m = np.full(len(V), -1); m[ids] = len(V) + np.arange(len(ids)); V2 = np.concatenate([V, V[ids] - N[ids] * thick]); a, c = b[:, 0], b[:, 1]
    T2 = np.concatenate([T, m[inn][:, ::-1], np.stack([c, a, m[a]], 1), np.stack([c, m[a], m[c]], 1)]); mats = np.zeros(len(T), int); o.data.calc_loop_triangles(); g = np.array([t.material_index for t in o.data.loop_triangles]); lin = g[(far[T] < depth).all(1)]; G = np.concatenate([g, lin, np.zeros(2 * len(b), int)]); ms = list(o.data.materials); n = o.name; bpy.data.objects.remove(o)
    k = build(n, V2, T2); [k.data.materials.append(x) for x in ms]; k.data.polygons.foreach_set('material_index', G.astype(np.int32)); k.data.update(); N2 = np.concatenate([N, -N[ids]]); set_normals(k, N2); return k
def wrap_uv(o, size=None):
    """Lays cloth around arms, legs or the trunk, in meters: u goes around, v along. No seam lies across a triangle."""
    c = co(o); me = o.data; l = me.uv_layers.get('UVMap') or me.uv_layers.new(name='UVMap'); W = weigh(c); arms = [sum(W[:, JOINTS.index(j + s)] for j in ('shoulder.', 'elbow.', 'wrist.')) for s in 'lr']; U = np.empty((4, len(c), 2))
    for k, (f, R) in enumerate((('shoulder.l', .06), ('shoulder.r', .06), (None, .15))): q = into(f, c) if f else c; U[k, :, 0] = np.arctan2(q[:, 0], q[:, 1] + (0 if f else .0)) * (size or R); U[k, :, 1] = q[:, 2]
    P = [(size or (.06 if k < 2 else .15)) * math.tau for k in range(3)]; loop = np.empty(len(me.loops), np.int32); me.loops.foreach_get('vertex_index', loop); out = np.empty((len(loop), 2), np.float32)
    for p in me.polygons:
        i = list(p.loop_indices); v = loop[i]; a = [arms[0][v].mean(), arms[1][v].mean()]; k = 0 if a[0] > .55 else 1 if a[1] > .55 else 2; u = U[k, v].copy(); u[:, 0] = np.where(u[0, 0] - u[:, 0] > P[k] / 2, u[:, 0] + P[k], np.where(u[:, 0] - u[0, 0] > P[k] / 2, u[:, 0] - P[k], u[:, 0])); out[i] = u
        if abs(p.normal.z) > .8 and k == 2: out[i] = c[v][:, :2]
    l.data.foreach_set('uv', out.ravel()); return o
def paint(o, C):
    """Colors for each point, which are multiplied with the soft shadows when the part is shipped."""
    l = o.data.color_attributes.get('Paint') or o.data.color_attributes.new('Paint', 'FLOAT_COLOR', 'POINT'); C = np.asarray(C, float); C = np.repeat(C[:, None], 3, 1) if C.ndim == 1 else C; l.data.foreach_set('color', np.concatenate([C, np.ones((len(C), 1))], 1).astype(np.float32).ravel()); return o
_join = join
def join(objs, name=None):
    if any('Paint' in o.data.color_attributes for o in objs): [paint(o, np.ones(len(o.data.vertices))) for o in objs if 'Paint' not in o.data.color_attributes]
    o = _join(objs)
    if name:
        for d in (bpy.data.objects, bpy.data.meshes):
            q = d.get(name)
            if q and q not in (o, o.data): q.name = 'old'
        o.name = o.data.name = name
    return o
def grown(P):
    """Heads are modeled a little small; at the end they and all that sits on them grow, but not the neck."""
    o = FRAME['head'][0]; p = np.asarray(P, float) - o; return o + p * (1 + .06 * smooth(p[:, 2:3], -.055, .005))
def corner_normals(o): n = np.empty(len(o.data.loops) * 3, np.float32); o.data.corner_normals.foreach_get('vector', n); return n.reshape(-1, 3).astype(float)
def outward(o):
    """Closed pieces that are inside out are turned, as the engine does not draw the back of a face."""
    V, T = arrays(o); _, key = np.unique(np.round(V, 5), axis=0, return_inverse=True); key = key.ravel(); K = key[T]; part = np.arange(key.max() + 1)
    while True: # the pieces: points that hang together
        q = part[K].min(1); w = part.copy(); [np.minimum.at(w, K[:, i], q) for i in range(3)]; w = w[w]
        if (w == part).all(): break
        part = w
    e = np.concatenate([K[:, [0, 1]], K[:, [1, 2]], K[:, [2, 0]]]); u, i, c = np.unique(np.sort(e, 1), axis=0, return_inverse=True, return_counts=True); open_ = np.zeros(len(part), bool); np.logical_or.at(open_, part[u[:, 0]], c < 2); t = part[K[:, 0]]; A, B, C = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; m = np.zeros((len(part), 3)); n = np.maximum(np.bincount(t, minlength=len(part)), 1)[:, None]; np.add.at(m, t, (A + B + C) / 3); m = (m / n)[t]
    vol = np.bincount(t, (np.cross(A - m, B - m) * (C - m)).sum(1), len(part)); bad = (vol < -1e-12) & ~open_
    if not bad.any(): return 0
    CN = corner_normals(o); me = o.data; CN2 = CN.copy()
    for p in me.polygons:
        if bad[part[key[p.vertices[0]]]]: was = {v: CN[k] for v, k in zip(p.vertices, p.loop_indices)}; p.flip(); [CN2.__setitem__(k, -was[me.loops[k].vertex_index]) for k in p.loop_indices]
    me.update(); me.normals_split_custom_set(CN2.tolist()); return int(bad.sum())
def slim(o, triangles):
    """Fewer triangles, where they are missed least. The light of the fine mesh stays, with its hard edges."""
    o.data.calc_loop_triangles()
    if len(o.data.loop_triangles) <= triangles: return o
    act(o); m = o.modifiers.get('Armature'); arm = m.object if m else None
    if m: o.modifiers.remove(m)
    modify(o, 'TRIANGULATE', keep_custom_normals=True); V, T = arrays(o); CN = corner_normals(o); loops = np.array([p.loop_indices[:] for p in o.data.polygons]); vi = np.empty(len(o.data.loops), np.int64); o.data.loops.foreach_get('vertex_index', vi); T = vi[loops]; b = BVHTree.FromPolygons(V.tolist(), T.tolist()); decimate(o, triangles)
    c = co(o); me = o.data; vi = np.empty(len(me.loops), np.int64); me.loops.foreach_get('vertex_index', vi); N = np.zeros((len(vi), 3))
    for p in me.polygons:
        k = list(p.loop_indices); Q = c[vi[k]]; mid = Q.mean(0); pn = np.array(p.normal)
        for j, q in zip(k, Q):
            q = q * .85 + mid * .15; best = None
            for h, n, i, d in b.find_nearest_range(Vector(q), .012): # the fine triangle that lies near and looks the same way
                s = d + .02 * (1 - float(np.dot(n, pn)))
                if best is None or s < best[0]: best = (s, i, h)
            if best is None: N[j] = pn; continue
            i, h = best[1], np.array(best[2]); w = 1 / (np.linalg.norm(V[T[i]] - h, axis=1) + 1e-5); n = (CN[loops[i]] * w[:, None]).sum(0); N[j] = n if n @ pn > .1 * np.linalg.norm(n) else pn
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); order = np.argsort(vi, kind='stable'); at_ = np.concatenate([[0], np.nonzero(np.diff(vi[order]))[0] + 1, [len(vi)]])
    for a, z in zip(at_[:-1], at_[1:]): # corners of a point that look almost the same way get one direction, so that the point stays one
        k = list(order[a:z])
        while k: near_ = [j for j in k if N[j] @ N[k[0]] > .72]; q = N[near_].sum(0); N[near_] = q / max(np.linalg.norm(q), 1e-9); k = [j for j in k if j not in near_]
    for lay in me.uv_layers: # the same for places in the picture
        U = np.empty(len(vi) * 2, np.float32); lay.data.foreach_get('uv', U); U = U.reshape(-1, 2)
        for a, z in zip(at_[:-1], at_[1:]):
            k = list(order[a:z])
            while k: near_ = [j for j in k if abs(U[j] - U[k[0]]).max() < .006]; U[near_] = U[near_].mean(0); k = [j for j in k if j not in near_]
        lay.data.foreach_set('uv', U.ravel())
    me.normals_split_custom_set((N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)).tolist())
    if arm: m = o.modifiers.new('Armature', 'ARMATURE'); m.object = arm
    return o
def ship(path, objs, floor=.5, reach=.14, rays=32, others=(), head=False, budget=None):
    """Shades, joins the skeleton and writes People/<path>. others: what is worn below it and only throws shadows. budget: the most triangles for all."""
    [outward(o) for o in objs]
    if budget:
        cnt = [len(arrays(o)[1]) for o in objs]; k = budget / max(sum(cnt), 1)
        if k < 1: [slim(o, max(int(c * k), 60)) for o, c in zip(objs, cnt)]
    shade(list(objs) + list(others), rays=rays, reach=reach, ground=False, floor=floor)
    for o in objs:
        if head: put(o, grown(co(o)))
        p = o.data.color_attributes.get('Paint'); c = o.data.color_attributes['Color']
        if p: a = np.empty(len(o.data.vertices) * 4, np.float32); b = a.copy(); p.data.foreach_get('color', a); c.data.foreach_get('color', b); c.data.foreach_set('color', a * b); o.data.color_attributes.remove(p)
        a = o.data.color_attributes; a.active_color = a['Color']; a.render_color_index = a.active_color_index
        n_ = o.name.split('.')[0]
        for d in (bpy.data.objects, bpy.data.meshes):
            q = d.get(n_)
            if q and q not in (o, o.data): q.name = 'old'
        o.name = o.data.name = n_
        if not o.vertex_groups: skin(o)
    f = export('People/' + path, [*objs, skeleton()], shaded=False); pack(f); return f

def pose(turns, arm=None):
    """Turns joints for looking at: {'elbow.r': (x, y, z)} in degrees about right, forward and up of the joint. {} is the bind pose; REST has the arms down."""
    a = arm or skeleton()
    for b in a.pose.bones: b.rotation_mode = 'QUATERNION'; r = Euler([math.radians(q) for q in turns.get(b.name, (0, 0, 0))]).to_matrix(); C = Matrix(((1, 0, 0), (0, 0, 1), (0, -1, 0))); b.rotation_quaternion = (C @ r @ C.transposed()).to_quaternion(); b.location = turns.get('at', (0, 0, 0)) if b.name == 'hips' else (0, 0, 0)
    bpy.context.view_layer.update()
D = math.degrees
REST = {'shoulder.r': (6, D(ARM) - 8, 0), 'shoulder.l': (6, -D(ARM) + 8, 0), 'elbow.r': (18, 0, 0), 'elbow.l': (18, 0, 0), 'thigh.r': (0, D(LEG) - 2, 0), 'thigh.l': (0, -D(LEG) + 2, 0)}

def fatten(P, wide=1., belly=0.):
    """How the game makes broad and big-bellied people: the same rule for body, clothes and all that is worn, on the points of the bind pose. Heads, hands and feet stay."""
    P = np.asarray(P, float).copy(); x, y, z = P.T; w = wide - 1; trunk = smooth(z, .55, .9) * (1 - smooth(z, 1.42, 1.53)); mid = np.exp(-((z - 1.1) / .17) ** 2); front = smooth(y, -.06, .10); near = 1 - smooth(np.abs(x), .16, .30)
    y2 = y * (1 + w * trunk * near * .9) + belly * mid * front * near * (.13 - .9 * np.minimum(np.abs(x), .14) ** 2 * 4); x2 = x * (1 + (w * .75 * trunk + belly * .22 * mid) * near); P[:, 0] = np.where(near > 0, x2, x); P[:, 1] = y2
    return P
