"""Animals whose shape was sculpted elsewhere (in 3D Builds, after a picture) made ready for the game: fewer triangles, the bones that the
game moves, and the fur of the picture. BeastBears.py is the pattern.

    bash bl.sh BeastShape.py pack bear <folder of the sculpture>   # once: keeps the sculpted parts in Shapes/bear.npz, small enough for the repository

    b = Beast('bear', 'stub', tris=9000); hang(b, 'bear', scale=.91, move=(0, .14, 0))   # the skin of the sculpture on the bones
    f = Fur(b, 'bear', marks, 'Beasts_Bear'); f.lay(bake=True)                            # the picture's own fur

The way the picture is laid on: each part of the animal (trunk, head, each leg) is seen flat from the side, the front, the back, above and
below, and each such look has its own place in the texture. Nothing is unrolled around a bone, so nothing smears. It needs a shape that agrees
with the picture to within a few hundredths, which a sculpture has and soft shapes do not. Both sides of the animal share one half."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *
import BeastRef as R

SHAPES = os.path.join(HERE, 'Shapes')
def read_stl(f):
    """Points and faces, with equal points made one."""
    d = open(f, 'rb').read(); n = struct.unpack_from('<I', d, 80)[0]; a = np.frombuffer(d, np.dtype([('n', '<f4', 3), ('v', '<f4', (3, 3)), ('x', '<u2')]), n, 84)['v'].reshape(-1, 3)
    _, i, j = np.unique(np.round(a * 200).astype(np.int64), axis=0, return_index=True, return_inverse=True); F = j.reshape(-1, 3); return a[i].astype(float), F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
def mesh(V, F, name='shape'):
    o = new(name, V[:0], []); me = bpy.data.meshes.new(name); me.from_pydata(np.asarray(V).tolist(), [], np.asarray(F).tolist()); me.update(); o.data = me; return o
def fewer(V, F, n):
    o = mesh(V, F); modify(o, 'DECIMATE', ratio=min(1., n / len(F)), use_collapse_triangulate=True); v, f = co(o), np.array([tuple(q.vertices) for q in o.data.polygons]); bpy.data.objects.remove(o); return v, f
def slit(V, F, line, thick=4., wide=300., at=(0, 0), yaw=0.):
    """Cuts a mouth: a thin gap through the head along line, (y, z) from the corner to beyond the nose, in millimeters.
    For a head that looks aside: yaw, how many degrees around the place at = (x, y), to its left; line and wide as if it looked ahead from there."""
    n = len(line); h = [thick * .15] + [thick / 2] * (n - 1); C = np.array([(at[0] + x, y, z + s * k) for x in (-wide / 2, wide / 2) for (y, z), k in zip(line, h) for s in (-1, 1)], float); ix = lambda e, i, s: e * 2 * n + i * 2 + s
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); d = C[:, :2] - at; C[:, 0], C[:, 1] = at[0] + d[:, 0] * c - d[:, 1] * s, at[1] + d[:, 0] * s + d[:, 1] * c
    Q = [q for i in range(n - 1) for q in ((ix(0, i, 0), ix(0, i, 1), ix(0, i + 1, 1), ix(0, i + 1, 0)), (ix(1, i, 0), ix(1, i + 1, 0), ix(1, i + 1, 1), ix(1, i, 1)), (ix(0, i, 0), ix(0, i + 1, 0), ix(1, i + 1, 0), ix(1, i, 0)), (ix(0, i, 1), ix(1, i, 1), ix(1, i + 1, 1), ix(0, i + 1, 1)))] + [(ix(0, 0, 0), ix(1, 0, 0), ix(1, 0, 1), ix(0, 0, 1)), (ix(0, n - 1, 0), ix(0, n - 1, 1), ix(1, n - 1, 1), ix(1, n - 1, 0))]
    o, k = mesh(V, F), new('cut', C.tolist(), Q)
    bm = bmesh.new(); bm.from_mesh(k.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(k.data); bm.free(); modify(o, 'BOOLEAN', operation='DIFFERENCE', object=k, solver='EXACT')
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=.05); bm.to_mesh(o.data); bm.free(); v, t = co(o), np.array([tuple(q.vertices) for q in o.data.polygons]); bpy.data.objects.remove(o); bpy.data.objects.remove(k); print(f'## a mouth: {len(F)} triangles before the cut, {len(t)} after'); return v, t
def pack(kind, folder):
    """Keeps a sculpture (its folder, as Sculpt.cjs leaves it) in Shapes/<kind>.npz: each part with at most as many triangles as shape.json
    says, the mouths cut open. Millimeters stay millimeters, in steps of 0.02."""
    d = json.load(open(os.path.join(folder, 'shape.json'))); out = {}
    for name, n in d['parts'].items():
        v, t = fewer(*read_stl(os.path.join(folder, name + '.stl')), n)
        for m in d.get('mouths', []) if name == 'skin' else []: v, t = slit(v, t, **m)
        out[name + '_v'] = np.round(v * 50).astype(np.int32); out[name + '_f'] = t.astype(np.int32); print(f'## {name}: {len(t)} triangles')
    os.makedirs(SHAPES, exist_ok=True); f = os.path.join(SHAPES, kind + '.npz'); np.savez_compressed(f, **out); print(f'## {f}: {os.path.getsize(f) // 1024} KB')
def part(kind, name):
    d = np.load(os.path.join(SHAPES, kind + '.npz')); return d[name + '_v'] / 50., d[name + '_f'].astype(int)
class Place:
    """From the sculpture (millimeters, looking along -y) to the beast (meters, looking along +y)."""
    def __init__(s, scale=1., move=(0, 0, 0)): s.scale = scale; s.move = np.array(move, float)
    def __call__(s, V): return np.atleast_2d(np.asarray(V, float)) * (-s.scale / 1000, -s.scale / 1000, s.scale / 1000) + s.move
def bend(b, warp):
    """Another build of the same animal: moves every point of the finished one, claws, eyes and hair too. warp(points): where they go, in meters.
    Last of all, before write: so all builds have the same faces in the same places of the picture. Made one by one, their patches would not meet."""
    def go(V, N):
        V = np.asarray(V, float); W = warp(V); e = 1e-4; J = np.stack([(warp(V + np.eye(3)[i] * e) - W) / e for i in range(3)], 2) # how the place is stretched there: the directions turn with it
        return W, unit(np.linalg.solve(np.swapaxes(J, 1, 2), np.asarray(N, float)[..., None])[..., 0])
    b.V, b.N = go(b.V, b.N)
    for q in b.bits: q['V'], q['N'] = go(q['V'], q['N'])
    b.find()

def hang(b, kind, place, tris, keep=(), soft=None, guide=None, jaw=None):
    """The skin of the sculpture with about `tris` triangles, on the bones of b. keep: (middle, how far, how much finer 0..1), in meters, of the beast.
    guide(b): soft shapes near the bones; they are not seen, they only say which bone moves what.
    jaw: (joint, how much of each point the jaw moves, degrees), or a list of these for several heads, with a fourth number: how many degrees that
    head looks to the left. The mouth is opened while triangles are taken away and closed again, else the lips grow together. b.jaw: that share
    for the points that are left; b.jaws: for each jaw."""
    V, F = part(kind, 'skin'); p = place(V); o = mesh(p, F, 'fine'); N = nrm(o)
    if (N * (p - p.mean(0))).sum() < 0: o.data.flip_normals(); N = nrm(o)
    faces = np.array([tuple(q.vertices) for q in o.data.polygons]); fine = BVHTree.FromPolygons([Vector(x) for x in p], [tuple(q) for q in faces]); E = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]]); el = np.linalg.norm(p[E[:, 0]] - p[E[:, 1]], axis=1).mean(); bend = ((b.blur(p, E, 6) - p) * N).sum(1) / el; opened = []
    for q in [] if not jaw else jaw if isinstance(jaw, list) else [jaw]:
        side = spin((0, 0, q[3] if len(q) > 3 else 0)); opened.append((np.array(q[0], float), q[1](p), side @ spin((-q[2], 0, 0)) @ side.T))
    if opened:
        for hinge, share, turn in opened: p = p * (1 - share)[:, None] + ((p - hinge) @ turn.T + hinge) * share[:, None]
        put(o, p); fine = BVHTree.FromPolygons([Vector(x) for x in p], [tuple(q) for q in faces])
    low = copy(o); g = low.vertex_groups.new(name='w'); w = np.zeros(len(p))
    for c, r, x in keep: w = np.maximum(w, x * (1 - smooth(np.linalg.norm(p - np.array(c), axis=1), r * .7, r)))
    for lv in range(10):
        i = np.where((w * 9.99).astype(int) == lv)[0]
        if len(i): g.add(i.tolist(), 1 - .62 * lv / 9., 'REPLACE')
    modify(low, 'DECIMATE', ratio=min(1., tris / len(faces)), use_collapse_triangulate=True, vertex_group='w', vertex_group_factor=1.); b.V = co(low); b.F = np.array([tuple(q.vertices) for q in low.data.polygons]); near = [fine.find_nearest(Vector(x)) for x in b.V]; fi = np.array([q[2] for q in near])
    c3 = p[faces[fi]]; w3 = 1 / (np.linalg.norm(c3 - b.V[:, None], axis=2) + 1e-5); w3 /= w3.sum(1, keepdims=True); b.jaws = [(q[1][faces[fi]] * w3).sum(1) for q in opened]; b.jaw = sum(b.jaws, np.zeros(len(b.V)))
    for (hinge, _, turn), s in reversed(list(zip(opened, b.jaws))): M = np.eye(3)[None] * (1 - s)[:, None, None] + turn[None] * s[:, None, None]; b.V = np.linalg.solve(M, (b.V - (hinge - turn @ hinge) * s[:, None])[..., None])[..., 0] # closed again
    if opened: put(low, b.V)
    b.N = unit(unit((N[faces[fi]] * w3[..., None]).sum(1)) * .6 + nrm(low) * .4); b.bend = (bend[faces[fi]] * w3).sum(1); b.low, b.fine, b.fine_n = low, o, len(p); b.find()
    was = b.prims; b.prims = []; guide(b); b.weigh(soft); b.prims = was; b.color = np.ones((len(b.V), 3)); b.fmat = np.array(['FurShort@coat'] * len(b.F), dtype=object); return b
def add(b, kind, name, place, mat, bone, color=(1, 1, 1), uv=40., ao=True):
    """Another part of the sculpture (claws, a nose). bone: its name, or a function of the middles of its loose pieces that names one for each."""
    V, F = part(kind, name); P = place(V); o = mesh(P, F); N = nrm(o); lab = np.arange(len(P))
    if (np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]) * N[F[:, 0]]).sum() < 0: N = -N
    while True: # the loose pieces
        m = lab[F].min(1); l2 = lab.copy(); np.minimum.at(l2, F.ravel(), np.repeat(m, 3))
        if (l2 == lab).all(): break
        lab = l2
    bpy.data.objects.remove(o); col = color if callable(color) else np.array(color, float)
    for k in np.unique(lab):
        i = np.where(lab == k)[0]; to = np.full(len(P), -1); to[i] = np.arange(len(i)); f = to[F[lab[F[:, 0]] == k]]
        if len(f): b.bit(P[i], f, mat, bone if isinstance(bone, str) else bone(P[i].mean(0)), col(P[i]) if callable(col) else col, P[i][:, :2] * uv, N[i], ao=ao)

def pale(C, ref, high, top):
    """As BeastRef.pale, but only the brightness is squeezed: a pale muzzle stays warm and does not turn grey."""
    x = np.asarray(C, float) / np.maximum(ref, 1e-4); l = np.maximum(x.mean(1, keepdims=True), 1e-5); return np.clip(x * (R.pale(l, np.ones(1), high, top) / l), 0, 1)
class Fur:
    exact = False # True: a version with other triangles than the one that baked still finds its places in the picture
    """The fur of the sheet on b. marks: for each view, places of the head on the sheet and on the model (see BeastRef.Fit): three from the
    right side, eight from the front. top: (from, to) along the animal, as parts of its length, where the sheet's view from above is used."""
    mirror = False # True: beside what the version that baked shows, the picture goes on as fur, not as bars, for builds that reach further
    PARTS = ('trunk', 'head', 'fore', 'hind', 'tail', 'wing')
    WAYS = {'side': (1, 0, 0), 'inner': (-1, 0, 0), 'front': (0, 1, 0), 'back': (0, -1, 0), 'top': (0, 0, 1), 'under': (0, 0, -1)}
    # what is right and what is up in each look
    PLANES = {'side': ((0, 1, 0), (0, 0, 1)), 'inner': ((0, 1, 0), (0, 0, 1)), 'front': ((1, 0, 0), (0, 0, 1)), 'back': ((1, 0, 0), (0, 0, 1)), 'top': ((0, 1, 0), (1, 0, 0)), 'under': ((0, 1, 0), (1, 0, 0))}
    outer = False # where two layers of the skin share a place in the picture (a socket behind the brow), the outer one gets it
    power = 3. # how much a view that looks straight at the skin counts more than others: larger keeps the hair of a mane sharp where two views meet
    nape = 0. # how far the view from behind counts on the head: 1 for one with a headdress
    allow_top = None # the same for the view from above: allow_top(points)
    allow = None # allow('front' or 'back', points of the right half): how far that view may be used there, 0..1: a front view with a mane must not color the thighs
    def __init__(s, b, kind, marks, name, head=2.2, wide=.80, dark=1.):
        s.b = b; s.kind = kind; s.name = name; s.head = head; s.wide = wide; s.under = (.06, .9); F = {f.name: f for f in R.fits(b, kind, ('right', 'front', 'back', 'top'), {}, .0, marks)}; s.fits = F; s.near = R.head_part(b); s.dark = dark; far = b.words.get('tail') not in (None, 'stub'); s.ends = (np.percentile(b.V[s.near < .1, 1], 97), -np.percentile(b.V[s.near < .1, 1], 3))
        r = np.array([{'F': 'fore', 'B': 'hind', 'h': 'head', 'j': 'head', 'n': 'trunk', 't': 'tail' if far else 'trunk', 'b': 'trunk', 'w': 'wing'}[k[0]] for k in b.id]); G = [q for q in s.PARTS if (r == q).any()]; w = np.stack([b.W[:, r == g].sum(1) for g in G], 1); g = w[b.F].mean(1).argmax(1)
        s.part = np.array(G)[g]; A = b.V[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); sn = unit(b.soft(3)[b.F].mean(1) + fn * .7); sx = np.where(A.mean(1)[:, 0] >= 0, 1., -1.); sn = sn * np.stack([sx, np.ones_like(sx), np.ones_like(sx)], 1); s.sx = sx
        ways = list(s.WAYS); d = sn @ np.array([s.WAYS[q] for q in ways], float).T; d[:, 0] += .10; d[:, ways.index('under')] -= .1 # the side views show the fur best
        d[(s.part == 'trunk') | (s.part == 'head'), ways.index('inner')] = -9; s.way = np.array(ways)[d.argmax(1)]
        s.layout = None
    # under: how far above the edge of the belly its underside takes its hair from the side view (at once, and more towards the middle): less for one with patches
    def flat(s, m, way): r, u = [np.array(q, float) for q in s.PLANES[way]]; P = s.b.V[s.b.F[m]] * np.stack([s.sx[m], np.ones(m.sum()), np.ones(m.sum())], 1)[:, None]; return np.stack([P @ r, P @ u], 2)
    def charts(s): return [(f'{p} {w}', (s.part == p) & (s.way == w), w) for p in s.PARTS for w in s.WAYS if ((s.part == p) & (s.way == w)).any()]
    def places(s, fresh, pad=.005):
        """A place in the picture for every look; the version that bakes chooses them, the others take the same."""
        b = s.b; f = os.path.join(ASSETS, 'Materials', s.name, 'atlas.json'); U = np.zeros((len(b.F), 3, 2)); C = s.charts(); Q = {n: s.flat(m, w) for n, m, w in C}
        if fresh:
            size = {n: (np.ptp(q[..., 0]) * k, np.ptp(q[..., 1]) * k) for n, q in Q.items() for k in [s.head if n.startswith(('head', 'jaw')) else .7 if n.endswith(('under', 'inner')) else 1.]}; order = sorted(size, key=lambda n: -size[n][1])
            def rows(z):
                x = y = hi = 0.; out = {}
                for n in order:
                    w, h = size[n][0] * z + 2 * pad, size[n][1] * z + 2 * pad
                    if x + w > 1: x = 0.; y += hi; hi = 0.
                    out[n] = [x + pad, y + pad, w - 2 * pad, h - 2 * pad]; x += w; hi = max(hi, h)
                return out, y + hi
            lo, hi = .01, 10.
            for _ in range(40): z = (lo + hi) / 2; lo, hi = (z, hi) if rows(z)[1] <= 1 and max(size[n][0] * z + 2 * pad for n in order) <= 1 else (lo, z)
            s.layout = {n: [*q, *Q[n].min((0, 1)).tolist(), *Q[n].max((0, 1)).tolist()] for n, q in rows(lo)[0].items()}
        else: s.kept = json.load(open(f)); s.layout = s.kept['places']
        for n, m, w in C:
            n0 = n if n in s.layout else next((k for k in s.layout if k.startswith(n.split()[0])), next(iter(s.layout))); x, y, w_, h_ = s.layout[n0][:4]; q = Q[n]; lo_, hi_ = q.min((0, 1)), q.max((0, 1)); lo_, hi_ = (np.array(s.layout[n0][4:6]), np.array(s.layout[n0][6:8])) if s.exact and n0 == n else (lo_, hi_); U[m] = (q - lo_) / np.maximum(hi_ - lo_, 1e-6) * (w_, h_) + (x, y)
        s.U = U; b.UVs = U; b.baked = s.name; b.own_uv = lambda usual: U; b.hue = dict(coat=(1., 1., 1.)); return U
    # ------------------------------------------------ colors
    def look(s, P, N, h, leg):
        """The sheet's colors (linear) at places of the right half with the directions N of the skin. h: how much each belongs to the head; leg: 1 on legs."""
        b = s.b; F = s.fits; side = lambda P: F['right'].look(P, None, h); n = N; C = np.zeros((len(P), 3)); t = np.zeros(len(P))
        def put_(w, c, f=None, Q=None):
            nonlocal C, t
            if f is not None: w = w * np.clip(f.inside(P if Q is None else Q, h), 0, 1)
            C += c * w[:, None]; t += w
        out = np.abs(n[:, 0]); put_(np.maximum(np.where(leg > .5, out, n[:, 0]), 0) ** s.power * 1.3, side(P) * np.where((leg > .5) & (n[:, 0] < 0), .8, 1.)[:, None], F['right'])
        low = np.maximum(-n[:, 2], 0); chest = smooth(P[:, 1], s.ends[0] * .55, s.ends[0]) * (1 - h) * (1 - leg); rump = smooth(-P[:, 1], s.ends[1] * .7, s.ends[1]) * (1 - h) * (1 - leg) # the slopes under the chest and the tail belong to the views from the front and from behind
        ok = s.allow or (lambda name, P: 1.); fr = np.maximum(n[:, 1] + .9 * low * chest, 0) ** s.power; bk = np.maximum(-n[:, 1] + .9 * low * rump, 0) ** s.power * (1 - h * (1 - s.nape)); af, ab = ok('front', P), ok('back', P); put_(fr * (1 - af) + bk * (1 - ab), side(P)); put_(fr * af, F['front'].look(P, None, h) * s.front, F['front']); put_(bk * ab, F['back'].look(P * (-1, 1, 1), None, h) * s.back, F['back'])
        # from above: the sheet's own view of the back, whose animal is drawn wider
        up = np.maximum(n[:, 2], 0) ** s.power; T = F['top']; Q = P * (1 / s.wide, 1, 1); at = 1. if s.allow_top is None else s.allow_top(P); put_(up * (1 - leg) * at, T.look(Q) * s.above); put_(up * (1 - (1 - leg) * at), side(P))
        # from below nothing on the sheet fits: the hair of the flank next to it, darker
        dn = low ** 3 * (1 - .92 * np.maximum(chest, rump)) + .004; Q = P.copy(); Q[:, 2] += np.where(leg > .5, .02, s.under[0] + s.under[1] * np.maximum(.24 - np.abs(P[:, 0]), 0)); put_(dn, side(Q) * .72); return C / np.maximum(t, 1e-6)[:, None]
    def same(s):
        """The views are lit differently: how much each must be brightened to agree with the side view where both see the skin."""
        b = s.b; N = b.soft(4); P = b.V * (np.where(b.V[:, 0] >= 0, 1, -1)[:, None] * (1, 0, 0) + (0, 1, 1)); n = N * (np.where(b.V[:, 0] >= 0, 1, -1)[:, None] * (1, 0, 0) + (0, 1, 1)); a = s.fits['right'].look(P, None, s.near)
        def ratio(f, d, Q, only): m = (n[:, 0] > .45) & (n @ np.array(d, float) > .45) & only & (f.inside(Q, s.near) > .5); return np.clip(np.median(a[m].mean(1)) / np.median(f.look(Q, None, s.near)[m].mean(1)), .4, 2.) if m.sum() > 20 else 1.
        s.front = ratio(s.fits['front'], (0, 1, 0), P, np.ones(len(P), bool)); s.back = ratio(s.fits['back'], (0, -1, 0), P * (-1, 1, 1), s.near < .1); s.above = ratio(s.fits['top'], (0, 0, 1), P * (1 / s.wide, 1, 1), s.near < .5); print(f'## light: front x {s.front:.2f}, back x {s.back:.2f}, above x {s.above:.2f}')
    def lay(s, bake=False, size=1024, high=.80, top=2.4, lit=.35, q=84, after=None, bumps=1.5, at=86, face=.5, chroma=1., cool=1., own=None, deep=1., crisp=0.):
        """Gives every face of the skin its material and its place in the picture; bake makes the picture (Assets/Materials/<name>). chroma < 1: the picture has less color of its own, so that black legs stay black, not blue, under a pale coat. cool < 1: only what is bluer than the coat loses that, and stays as light.
        own: the color that the game gives this kind ('76543f'): the picture is made so that both together show the sheet's color, else a brown picture under a brown color turns orange. deep > 1: what is darker than the coat becomes darker still (black patches, dark hair). crisp > 0: single hairs stand out more from those beside them."""
        b = s.b; b.V, b.N = np.asarray(b.V, float), np.asarray(b.N, float); U = s.places(bake); s.same(); b.fmat[:] = s.name + '@coat'; soft = b.soft(2); legw = 1. * np.array([str(q).startswith(('fore', 'hind')) for q in s.part])
        half = lambda P, N: (P * (np.where(P[:, 0] >= 0, 1, -1)[:, None] * (1, 0, 0) + (0, 1, 1)), N * (np.where(P[:, 0] >= 0, 1, -1)[:, None] * (1, 0, 0) + (0, 1, 1)))
        lg = np.zeros(len(b.V)); np.maximum.at(lg, b.F.ravel(), np.repeat(legw, 3)); V = s.look(*half(b.V, soft), s.near, lg)
        if not bake: s.ref, s.high, s.top = np.array(s.kept['ref']), s.kept['high'], s.kept['top']; return V
        T = np.stack([U[..., 0] * size, (1 - U[..., 1]) * size], 2); order = np.arange(len(T)) if not s.outer else np.argsort((b.V[b.F].mean(1) * np.stack([s.sx, np.ones(len(T)), np.ones(len(T))], 1) * np.array([s.WAYS[q] for q in s.way], float)).sum(1), kind='stable'); m, tri, bary = R.raster(T[order], size, size, True); ti = order[tri[m]]; w = bary[m].astype(float); fv = b.F[ti]; P = (b.V[fv] * w[..., None]).sum(1); N = unit((soft[fv] * w[..., None]).sum(1)); P, Nh = half(P, N); h = (s.near[fv] * w).sum(1); C = s.look(P, Nh, h, legw[ti])
        C = C * np.exp(-lit * Nh[:, 2])[:, None] # the sheet is lit from above, and the game lights the animal again
        s.tri = ti # which face each point of the picture lies on, for `after`
        if after: C = after(C, P, Nh, h)
        l = C.mean(1); k = (np.percentile(l[h < .1], 70) / np.percentile(l[h > .8], 70)) ** face; C = C * (1 + (k - 1) * h)[:, None]; print(f'## the head is {k ** (-1 / face):.2f} times as bright as the coat; {face:.0%} of that taken out')
        ref = R.coat_color(C[h < .2], at); ref = ref if own is None else (lambda t: t / t.mean() * ref.mean())(np.array(R.hexc(own))); C = C if deep == 1 else C * np.clip(C.mean(1, keepdims=True) / ref.mean(), 1e-3, 1) ** (deep - 1); s.ref, s.high, s.top = ref, high, top; C = pale(C, ref, high, top); g_ = C.mean(1, keepdims=True); C = np.clip(g_ + (np.minimum(C[:, :1], g_) - g_) * (1 - chroma) + (C - g_) * (chroma if chroma >= 1 else chroma * smooth(C[:, :1] - C[:, 2:], -.12, .06)), 0, 1); C = C if cool >= 1 else (lambda g, k: g + (C - g) * (cool + (1 - cool) * k))(C.mean(1, keepdims=True), smooth(C[:, :1] - C[:, 2:], -.10, .05)); img = np.zeros((size, size, 3)); img[m] = C; full = np.zeros((size, size), bool)
        for x, y, w_, h_ in [v[:4] for v in s.layout.values()]:
            x0, x1, y0, y1 = max(0, int(x * size) - 4), int((x + w_) * size) + 5, max(0, int((1 - y - h_) * size) - 4), int((1 - y) * size) + 5; k = m[y0:y1, x0:x1]
            if k.any(): img[y0:y1, x0:x1] = R.fill_mirror(img[y0:y1, x0:x1], k) if s.mirror else R.fill_out(img[y0:y1, x0:x1], k, 60, 0)
            full[y0:y1, x0:x1] = True
        if crisp: g_ = img.mean(2) + .004; e = np.log(g_); o = e.copy(); r_ = 5; e = np.pad(e, r_, mode='edge'); e = np.cumsum(np.cumsum(np.pad(e, ((1, 0), (1, 0))), 0), 1); n_ = 2 * r_ + 1; e = (e[n_:, n_:] - e[:-n_, n_:] - e[n_:, :-n_] + e[:-n_, :-n_]) / n_ ** 2; img = np.clip(img * np.exp(np.clip((o - e) * crisp, -.9, .7))[..., None], 0, 1)
        img = R.srgb(img); img[~full] = R.srgb(high * .5); d = os.path.join(ASSETS, 'Materials', s.name); os.makedirs(d, exist_ok=True); kb = R.save_picture(d, 'Color', img, q=q); g = img.mean(2); e = g.copy()
        for _ in range(3): p = np.pad(e, 1, mode='edge'); e = (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:] + p[1:-1, 1:-1]) / 5
        gy, gx = np.gradient((g - e) * full); n = np.stack([-gx * bumps * 6, gy * bumps * 6, np.ones_like(gx)], 2); n = n / np.linalg.norm(n, axis=2, keepdims=True) * .5 + .5; kb += R.save_picture(d, 'Normal', R.resize(n.astype(np.float32), size // 2, size // 2), True, 78)
        json.dump({'meters': 1, 'tintable': True}, open(os.path.join(d, 'material.json'), 'w'), indent=1); json.dump(dict(places=s.layout, ref=ref.tolist(), high=high, top=top), open(os.path.join(d, 'atlas.json'), 'w')); print(f'## {s.name}: {size} x {size}, {kb} KB; the sheet\'s own color as a tint is #' + ''.join('%02x' % int(min(1, x) * 255) for x in R.srgb(ref / high)) + '; run node materials.cjs', flush=True); return V
    def hair(s, V, zones, seed=3):
        """Loose hair with the colors of the skin under it (V, from lay): see BeastParts.fur."""
        b = s.b; was = b.color; b.color = np.clip(pale(V, s.ref, s.high, s.top) / .55, 0, 1); fur(b, zones, seed); b.color = was

if __name__ == '__main__' and ARGS and ARGS[0] == 'pack': reset(); pack(ARGS[1], ARGS[2])
