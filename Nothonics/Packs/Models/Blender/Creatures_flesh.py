"""Tools for bodies with bones: soft shapes that melt together, horns and plates, and who moves what. Used by Creatures_*.py.

Creatures look towards +y here (-z in the engine), as the engine's own bodies do: these are new skins for the same bones.
The joints are in Creatures_bones.json, in Blender's axes: [parent, x, y, z], named j000, j001 …

    B = Body('spider', .008)
    B.egg((0, .1, .4), (.1, .2, .1), skin=1)          # soft shapes: melt together over k meters
    B.finish('Creatures/Spider_1', ...)

A skin says which joints move a point: 3 (that joint alone), (3, 4, 5) (a chain: bends softly along it), or None (as the body near it).
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
from kit import _h
import kit, openvdb
from mathutils.kdtree import KDTree
BONES = json.load(open(os.path.join(HERE, 'Creatures_bones.json')))
A = lambda *p: np.array(p, float)
def unit(v): v = np.asarray(v, float); return v / max(np.linalg.norm(v), 1e-9)
def rot(axis, deg): return np.array(Matrix.Rotation(math.radians(deg), 3, Vector(unit(axis))))
def turned(x=0, y=0, z=0): return np.array(Euler([math.radians(q) for q in (x, y, z)]).to_matrix())
def bend(points, steps=6): return np.array([tuple(p) for p in curve([tuple(q) for q in points], steps)])
def mix(a, b, t): return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t
def cells(p, s=0):
    """Cells around scattered points: how far to the nearest, how far to the border, and a number of each cell."""
    p = np.asarray(p, float); f = np.floor(p); a = np.full(len(p), 9.); b = a.copy(); w = np.zeros(len(p))
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                c = f + [dx, dy, dz]; i, j, k = c.T; q = p - c - np.stack([_h(i, j, k, s + n) for n in range(3)], 1) * .8 - .1; d = np.sqrt((q * q).sum(1)); n = d < a
                b = np.where(n, a, np.minimum(b, d)); w = np.where(n, _h(i, j, k, s + 9), w); a = np.minimum(a, d)
    return a, b - a, w

# how many triangles at most, by the bones; the others: 9000
MOST = {'kraken': 12500, 'tree': 12000, 'mound': 11000, 'serpent': 10500, 'serpentwings': 11500, 'bird': 6900, 'bird2': 8000}
class Body:
    counter = .3  # how much darker the back is than the belly
    def __init__(s, bones, voxel=.01, seed=1, own=None, tucks=False):
        """own: {joint: place} for a kind whose joints lie elsewhere than the plan of its body puts them (all versions the same; index.cjs tells the engine).
        tucks: a bird whose folded wings are a shape of their own, on two joints more: the last two, left (-x) and right. The spread ones, on the usual joints, are not seen while it stands."""
        reset(seed); s.most = MOST.get(bones, 9000); s.fixed = set(); b = BONES[bones]; b = [list(q) for q in (BONES[b] if isinstance(b, str) else b)]
        for i, p in (own or {}).items(): b[i][1:] = [float(q) for q in p]
        s.own = own is not None or tucks; s.tucks = tucks; s.small = set()
        if tucks: w = len(b) - 4; b += [[0, *b[w][1:]], [0, *b[w + 2][1:]]]; s.small = {w, w + 2}; s.spread = [(w, w + 1), (w + 2, w + 3)]; s.folded = [len(b) - 2, len(b) - 1]
        s.parent = [q[0] for q in b]; s.J = np.array([q[1:] for q in b], float); s.n = len(b); s.v = voxel; s.prims = []; s.parts = []; s.heaps = {}; s.W = {}
    # ---- who moves what
    def weights(s, p, skin, soft=1.):
        """n x joints. For a chain, joint i moves what lies between i and i + 1."""
        p = np.asarray(p, float); W = np.zeros((len(p), s.n))
        if isinstance(skin, (int, np.integer)): W[:, skin] = 1; return W
        if callable(skin): return skin(p)
        if isinstance(skin, dict): soft = skin.get('soft', 1.); skin = skin['chain']
        c = list(skin); Q = s.J[c]
        if len(c) == 1: W[:, c[0]] = 1; return W
        L = np.linalg.norm(np.diff(Q, axis=0), axis=1); run = np.concatenate([[0], np.cumsum(L)]); best = np.full(len(p), 1e9); at = np.zeros(len(p))
        for i in range(len(c) - 1):
            d = Q[i + 1] - Q[i]; t = ((p - Q[i]) @ d) / max(L[i] ** 2, 1e-12); lo = -9 if i == 0 else 0; hi = 9 if i == len(c) - 2 else 1; t = np.clip(t, lo, hi); e = np.linalg.norm(p - Q[i] - t[:, None] * d, axis=1); m = e < best - 1e-9; best[m] = e[m]; at[m] = run[i] + t[m] * L[i]
        # joint i takes over at its own place, softly
        for i, j in enumerate(c):
            r = soft * .5 * min(L[max(i - 1, 0)], L[min(i, len(L) - 1)]); up = smooth(at, run[i] - r, run[i] + r) if i else np.ones(len(p)); r2 = soft * .5 * min(L[min(i, len(L) - 1)], L[min(i + 1, len(L) - 1)]); down = 1 - smooth(at, run[i + 1] - r2, run[i + 1] + r2) if i + 1 < len(c) else np.ones(len(p)); W[:, j] += up * down
        return W / np.maximum(W.sum(1, keepdims=True), 1e-9)
    def flesh(s, p, sharp=.02):
        """As the soft shapes near these points."""
        p = np.asarray(p, float); D = []; Ws = []
        for q in s.prims:
            if q['skin'] is None or q['op'] != 'add': continue
            D.append(q['d'](p)); Ws.append(q['skin'])
        D = np.stack(D); g = np.exp(-(D - D.min(0)) / sharp); W = np.zeros((len(p), s.n))
        for k, q in enumerate(Ws):
            m = g[k] > .004
            if m.any(): W[m] += g[k][m, None] * s.weights(p[m], q)
        return W / W.sum(1, keepdims=True)
    # ---- soft shapes
    def add(s, d, lo, hi, k=.02, skin=0, op='add'): s.prims.append(dict(d=d, lo=np.asarray(lo, float), hi=np.asarray(hi, float), k=k, skin=skin, op=op)); return s
    def egg(s, c, r, turn=None, k=.02, skin=0, op='add'):
        c = np.asarray(c, float); r = np.asarray(r, float) if np.ndim(r) else np.full(3, float(r)); M = np.eye(3) if turn is None else (np.asarray(turn) if np.shape(turn) == (3, 3) else turned(*turn))
        def d(p): q = (p - c) @ M; a = np.sqrt(((q / r) ** 2).sum(-1)); b = np.sqrt(((q / r ** 2) ** 2).sum(-1)); return a * (a - 1) / np.maximum(b, 1e-6)
        e = np.sqrt(((M * r) ** 2).sum(1)); return s.add(d, c - e, c + e, k, skin, op)
    def tube(s, P, R, k=.02, skin=0, op='add', flat=None, steps=0):
        """A round thing along a line. flat: (direction, factor): thinner or wider that way."""
        P = np.asarray(P, float); R = np.full(len(P), float(R)) if not np.ndim(R) else np.asarray(R, float)
        if steps: n = len(P); P = bend(P, steps); R = np.interp(np.linspace(0, n - 1, len(P)), np.arange(n), R)
        u, f = (unit(flat[0]), flat[1]) if flat else (None, 1.)
        def d(p):
            sh = p.shape[:-1]; p = p.reshape(-1, 3); o = np.full(len(p), 9.)
            for i in range(len(P) - 1):
                r = max(R[i], R[i + 1]) * max(f, 1) + pad; lo = np.minimum(P[i], P[i + 1]) - r; hi = np.maximum(P[i], P[i + 1]) + r; m = ((p > lo) & (p < hi)).all(1)
                if not m.any(): continue
                q = p[m] - P[i]; b = P[i + 1] - P[i]; t = np.clip(q @ b / max(b @ b, 1e-12), 0, 1); q = q - t[:, None] * b
                if u is not None: q = q + u * ((q @ u) * (1 / f - 1))[:, None]
                o[m] = np.minimum(o[m], (np.sqrt((q * q).sum(1)) - R[i] - t * (R[i + 1] - R[i])) * min(1., f if u is not None else 1.))
            return o.reshape(sh)
        pad = max(k * 1.2, .1); r = R.max() * max(f, 1); return s.add(d, P.min(0) - r, P.max(0) + r, k, skin, op)
    def cone(s, a, b, ra, rb, k=.02, skin=0, op='add', flat=None): return s.tube([a, b], [ra, rb], k, skin, op, flat)
    def both(s, f):
        """Does the same on the left and on the right: f(side), side -1 or 1."""
        for m in (-1, 1): f(m)
    def field(s):
        ps = s.prims; pad = .06; lo = np.min([q['lo'] for q in ps if q['op'] == 'add'], 0) - pad; hi = np.max([q['hi'] for q in ps if q['op'] == 'add'], 0) + pad; N = np.ceil((hi - lo) / s.v).astype(int) + 1; F = np.full(N, 1., np.float32); ax = [lo[i] + np.arange(N[i]) * s.v for i in range(3)]
        for q in ps:
            e = q['k'] + 4 * s.v; a = np.clip(np.floor((q['lo'] - e - lo) / s.v).astype(int), 0, N); b = np.clip(np.ceil((q['hi'] + e - lo) / s.v).astype(int) + 1, 0, N)
            if (b <= a).any(): continue
            sl = tuple(slice(i, j) for i, j in zip(a, b)); G = np.stack(np.meshgrid(*[ax[i][sl[i]] for i in range(3)], indexing='ij'), -1); D = q['d'](G); f = F[sl].astype(float); k = max(q['k'], 1e-5)
            if q['op'] == 'cut': D = -D; h = np.maximum(k - np.abs(f - D), 0) / k; F[sl] = np.maximum(f, D) + h * h * k * .25
            else: h = np.maximum(k - np.abs(f - D), 0) / k; F[sl] = np.minimum(f, D) - h * h * k * .25
        return F, lo
    def carve(s, triangles, material, shape=None, paint=None, uv=None, split=None, name='flesh', scale=1., cavity=.35, keep=1, skin=None, hold=None, crease=180):
        """Makes the soft shapes a surface. shape(c, n) -> new places, on the fine one. paint(c, n) -> colors to multiply.
        split: [(material, f)]: where f(c, n) > 0 it is of that material, with a clean border. uv: a chain of joints to wrap around, or None."""
        F, lo = s.field(); g = openvdb.FloatGrid(); g.background = 1.; g.copyFromArray(F); P, Q = g.convertToQuads(isovalue=0.)[:2]; P = np.asarray(P, float) * s.v + lo; Q = np.asarray(Q); del F
        # the largest pieces only
        o = raw(name, P, Q); c = co(o); e = nrm(o)
        if ((c - c.mean(0)) * e).sum() < 0: o.data.flip_normals(); e = -e
        if keep: islands(o, keep)
        c = co(o); c0 = c.copy()
        if shape: put(o, shape(c, nrm(o)))
        c = co(o); n = nrm(o); E = np.empty(len(o.data.edges) * 2, np.int64); o.data.edges.foreach_get('vertices', E); E = E.reshape(-1, 2); L = np.zeros_like(c); K = np.bincount(E.ravel(), minlength=len(c))[:, None]
        def around(x):
            r = np.zeros_like(x)
            for q in range(x.shape[1]): r[:, q] = np.bincount(E[:, 0], x[E[:, 1], q], len(x)) + np.bincount(E[:, 1], x[E[:, 0], q], len(x))
            return r / np.maximum(K, 1)
        d = c.copy()
        for i in range(4): d = around(d)
        cav = -((d - c) * n).sum(1)[:, None]
        for i in range(3): cav = around(cav)
        cav = np.clip(cav[:, 0] / max(cav.std(), 1e-9) / 2, -1, 1); fine = o; low = copy(o); low.name = low.data.name = name; decimate(low, triangles); tree = KDTree(len(c))
        for i, q in enumerate(c): tree.insert(q, i)
        tree.balance()
        low.data.materials.clear(); low.data.materials.append(mat(material))
        for m, f in split or []: cutline(low, f, m)
        lc = co(low); near = np.array([tree.find(q)[1] for q in lc]); ln = n[near]; rgb = np.ones((len(lc), 3)) if paint is None else np.asarray(paint(lc, ln), float); rgb = rgb if rgb.ndim == 2 else np.repeat(np.broadcast_to(rgb, (len(lc),))[:, None], 3, 1); rgb = np.clip(rgb * (1 + cavity * cav[near])[:, None], 0, 1.4)
        wrap_uv(s, low, uv, scale); act(low, fine); bpy.context.view_layer.objects.active = low; low.data.polygons.foreach_set('use_smooth', [True] * len(low.data.polygons)); fine.data.polygons.foreach_set('use_smooth', [True] * len(fine.data.polygons))
        m = low.modifiers.new('n', 'DATA_TRANSFER'); m.object = fine; m.use_loop_data = True; m.data_types_loops = {'CUSTOM_NORMAL'}; m.loop_mapping = 'POLYINTERP_NEAREST'; bpy.ops.object.modifier_apply(modifier=m.name); bpy.data.objects.remove(fine)
        W = s.flesh(c0[near]) if skin is None else s.weights(c0[near], skin)
        if hold: W = hold(c0[near], W)
        s.keep(low, rgb, W); s.last = low; return low
    # ---- hard things, collected by material
    def heap(s, material): return s.heaps.setdefault(material, Heap(s, material))
    def keep(s, o, rgb, W): s.parts.append(o); s.W[o.name] = (rgb, W); return o
    def blaze(s, base, way, up, length, width, skin=None, curl=0., side=0., heat=1., n=6):
        """A tongue of fire: red, orange within it, gold in the middle. heat: how much gold."""
        w = unit(way); u = unit(np.asarray(up, float) - w * (np.asarray(up, float) @ w)); v = np.cross(w, u); p = np.asarray(base, float).copy(); d = w.copy(); P = [p]; D = [d]
        for i in range(n): p = p + d * length / n; d = unit(d + u * curl / n + v * side / n); P.append(p); D.append(d)
        P = np.array(P); D = np.array(D); t = np.linspace(0, 1, n + 1); at = lambda q, X: np.stack([np.interp(q, t, X[:, k]) for k in range(3)], 1)
        for m, a, b, wd, off, k in (('Red', 0., 1.05, 1., 0, 4), ('Orange', .05, .72 + .14 * heat, .72, 1, 3), ('Gold', .1, .42 + .2 * heat, .46, -1, 2)):
            q = np.linspace(a, b, k + 1); c = at(q, P) + (D[-1] * length * .05 * (q > 1)[:, None]) + np.cross(v, at(q, D)) * off * .004; h = v * width * wd / 2; V = np.stack([c - h, c + h], 1).reshape(-1, 3); U = [(x, y) for y in np.linspace(0, 1, k + 1) for x in (0, 1)]; s.heap('Creatures_Fire' + m).thin().put(V, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(k)], U, 1., skin, np.asarray(base))
    def part(s, o, skin=None, rgb=1., at=None):
        """Any mesh made otherwise. at: points whose movement it takes (one for all, or one for each point)."""
        c = co(o); p = c if at is None else np.broadcast_to(np.asarray(at, float), c.shape); W = s.flesh(p) if skin is None else s.weights(p, skin); rgb = rgb(c, nrm(o)) if callable(rgb) else rgb; rgb = np.asarray(rgb, float); rgb = np.repeat(rgb[:, None], 3, 1) if rgb.ndim == 1 and len(rgb) == len(c) else np.broadcast_to(rgb, (len(c), 3)).copy(); return s.keep(o, rgb, W)
    def lighten(s):
        """Takes triangles from the hard things until there are not too many. Hairs, leaves and the flesh stay."""
        count = lambda o: sum(len(p.vertices) - 2 for p in o.data.polygons); loose = [o for o in s.parts if o.name not in s.fixed and not o.data.has_custom_normals]; T = sum(map(count, s.parts)); L = sum(map(count, loose)); T > s.most and print('   ', T, 'triangles, to lighten:', L)
        if T <= s.most or not L: return
        r = max(.36, 1 - (T - s.most) / L)
        for o in loose:
            k = count(o)
            if k < 60: continue
            tree = KDTree(len(o.data.vertices)); [tree.insert(q, i) for i, q in enumerate(co(o))]; tree.balance(); decimate(o, int(k * r)); near = np.array([tree.find(q)[1] for q in co(o)]); rgb, W = s.W[o.name]; s.W[o.name] = (rgb[near], W[near])
    # ---- the end
    def finish(s, path, smooth_weights=0, ground=True, reach=.35, floor=.3, dirt=0.):
        for m, h in s.heaps.items(): h.done()
        s.heaps = {}; s.lighten(); ob = [o for o in s.parts]; shade([o for o in ob], rays=28, reach=reach, floor=floor, ground=ground, dirt=dirt)
        arm = bpy.data.armatures.new('bones'); rig = bpy.data.objects.new('bones', arm); bpy.context.scene.collection.objects.link(rig); act(rig); bpy.ops.object.mode_set(mode='EDIT'); E = []
        for i in range(s.n): e = arm.edit_bones.new('j%03d' % i); e.head = s.J[i]; e.tail = s.J[i] + [0, 0, .05]; e.roll = 0; e.parent = E[s.parent[i]] if s.parent[i] >= 0 else None; E.append(e)
        for e in E: e.align_roll(Vector((0, -1, 0)))
        bpy.ops.object.mode_set(mode='OBJECT')
        for o in ob:
            rgb, W = s.W[o.name]; l = o.data.color_attributes['Color']; a = np.empty(len(o.data.vertices) * 4, np.float32); l.data.foreach_get('color', a); a = a.reshape(-1, 4); glow = o.data.materials[0].name.startswith('Glow'); dark = 1 if glow or 'eyes' in o.data.materials[0].name else (1 - s.counter * smooth(nrm(o)[:, 2], -.35, .75))[:, None]; a[:, :3] = np.clip((1 if glow else a[:, :3]) * rgb * dark, 0, 1); l.data.foreach_set('color', a.ravel())
            t = -np.sort(-W, 1)[:, 3:4] if W.shape[1] > 4 else 0; W = np.where(W >= t, W, 0); W = np.where(W < .02, 0, W); W /= W.sum(1, keepdims=True)
            for j in np.nonzero(W.sum(0))[0]:
                g = o.vertex_groups.new(name='j%03d' % j); q = np.round(W[:, j] * 255).astype(int)
                for v in np.unique(q[q > 0]): g.add(np.nonzero(q == v)[0].tolist(), v / 255, 'REPLACE')
        o = join(ob, 'body'); o.parent = rig; m = o.modifiers.new('bones', 'ARMATURE'); m.object = rig
        f = os.path.join(ASSETS, 'Models', *path.split('/')) + '.glb'; os.makedirs(os.path.dirname(f), exist_ok=True); act(rig, o); ms = [q for q in o.data.materials if q]
        bpy.ops.export_scene.gltf(filepath=f, export_format='GLB', use_selection=True, export_image_format='NONE', export_materials='EXPORT', export_normals=True, export_tangents=False, export_vertex_color='ACTIVE', export_all_vertex_colors=False, export_active_vertex_color_when_no_material=True, export_apply=False, export_skins=True, export_animations=False, export_yup=True, export_rest_position_armature=True, export_def_bones=False)
        slim(f, s); o.data.calc_loop_triangles(); print('##', path, len(o.data.loop_triangles), 'triangles,', round(os.path.getsize(f) / 1024), 'KB,', ', '.join(sorted({m.name for m in ms})), flush=True); return f

def raw(name, P, Q, material=None):
    me = bpy.data.meshes.new(name); Q = np.asarray(Q); me.vertices.add(len(P)); me.vertices.foreach_set('co', np.asarray(P, np.float32).ravel()); k = Q.shape[1]; me.loops.add(Q.size); me.loops.foreach_set('vertex_index', Q.astype(np.int32).ravel()); me.polygons.add(len(Q)); me.polygons.foreach_set('loop_start', np.arange(0, Q.size, k, dtype=np.int32)); me.update(calc_edges=True); me.validate(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    if material: me.materials.append(mat(material))
    return o
def islands(o, keep=1):
    """Keeps only the largest pieces."""
    n = len(o.data.vertices); E = np.empty(len(o.data.edges) * 2, np.int64); o.data.edges.foreach_get('vertices', E); a, b = E.reshape(-1, 2).T; lab = np.arange(n)
    while True:
        m = np.minimum(lab[a], lab[b]); new_ = lab.copy(); np.minimum.at(new_, a, m); np.minimum.at(new_, b, m); np.minimum.at(new_, lab[a], m); np.minimum.at(new_, lab[b], m); new_ = new_[new_]
        if (new_ == lab).all(): break
        lab = new_
    u, c = np.unique(lab, return_counts=True)
    if len(u) <= keep: return
    good = set(u[np.argsort(-c)[:keep]].tolist()); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[v for v in bm.verts if int(lab[v.index]) not in good], context='VERTS'); bm.to_mesh(o.data); bm.free()
def cutline(o, f, material):
    """Where f > 0 the faces get that material: the triangles are cut along the border."""
    me = o.data; me.materials.append(mat(material)); k = len(me.materials) - 1; bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.triangulate(bm, faces=[q for q in bm.faces if len(q.verts) > 3]); bm.verts.ensure_lookup_table(); bm.normal_update()
    val = f(np.array([v.co for v in bm.verts]), np.array([v.normal for v in bm.verts])); l = bm.verts.layers.float.new('cut'); span = np.abs(val).max() + 1e-9
    for v, x in zip(bm.verts, val): v[l] = float(x)
    for e in list(bm.edges):
        a, b = e.verts
        if a[l] * b[l] < 0:
            t = a[l] / (a[l] - b[l])
            if t < .12: a[l] = 0.
            elif t > .88: b[l] = 0.
            else: _, v = bmesh.utils.edge_split(e, a, t); v[l] = 0.
    for q in list(bm.faces):
        z = [v for v in q.verts if v[l] == 0.]
        if len(q.verts) > 3 and len(z) >= 2:
            for i in range(len(z)):
                for j in range(i):
                    if q.is_valid and z[i] in q.verts and z[j] in q.verts and bm.edges.get((z[i], z[j])) is None:
                        try: bmesh.utils.face_split(q, z[i], z[j])
                        except ValueError: pass
    bmesh.ops.triangulate(bm, faces=[q for q in bm.faces if len(q.verts) > 3])
    for q in bm.faces:
        if sum(v[l] for v in q.verts) > 1e-9: q.material_index = k
    bm.verts.layers.float.remove(l); bm.to_mesh(me); bm.free(); return o
def wrap_uv(s, o, chain=None, scale=1.):
    """Texture coordinates in meters: around a chain of joints or a line of points, or from the sides."""
    me = o.data; l = me.uv_layers.get('UVMap') or me.uv_layers.new(name='UVMap'); me.calc_loop_triangles(); c = co(o); nL = len(me.loops); lv = np.empty(nL, np.int64); me.loops.foreach_get('vertex_index', lv); nP = len(me.polygons); st = np.empty(nP, np.int64); me.polygons.foreach_get('loop_start', st); tot = np.empty(nP, np.int64); me.polygons.foreach_get('loop_total', tot); lp = np.repeat(np.arange(nP), tot)
    if chain is None:
        n = nrm(o); w = np.zeros_like(n); E = np.empty(len(me.edges) * 2, np.int64); me.edges.foreach_get('vertices', E); a, b = E.reshape(-1, 2).T
        for i in range(8): w = n.copy(); np.add.at(w, a, n[b]); np.add.at(w, b, n[a]); n = w / np.maximum(np.linalg.norm(w, axis=1, keepdims=True), 1e-9)
        fn = np.zeros((nP, 3)); np.add.at(fn, lp, n[lv]); k = np.abs(fn * [1, .95, .9]).argmax(1)[lp]; p = c[lv]; uv = np.stack([np.where(k == 0, p[:, 1], p[:, 0]), np.where(k == 2, p[:, 1], p[:, 2])], 1) + (k * .37)[:, None]
    else:
        Q = np.asarray(chain, float) if np.ndim(chain) == 2 else s.J[list(chain)]; d = np.diff(Q, axis=0); L = np.linalg.norm(d, axis=1); run = np.concatenate([[0], np.cumsum(L)]); best = np.full(len(c), 1e9); at = np.zeros(len(c)); ang = np.zeros(len(c)); up = unit(d[0]); u = unit(np.cross(up, [1, 0, 0]) if abs(up[0]) < .8 else np.cross(up, [0, 1, 0])); rad = 0
        for i in range(len(d)):
            t_ = d[i] / L[i]; u = unit(u - t_ * (u @ t_)); w = np.cross(t_, u); t = (c - Q[i]) @ t_; t = np.clip(t, -9 if i == 0 else 0, 9 if i == len(d) - 1 else L[i]); q = c - Q[i] - t[:, None] * t_; e = np.linalg.norm(q, axis=1); m = e < best; best[m] = e[m]; at[m] = run[i] + t[m]; ang[m] = np.arctan2(q[m] @ w, q[m] @ u)
        r = np.percentile(best, 75); x = ang[lv]; first = x[st][lp]; x = first + (x - first + math.pi) % math.tau - math.pi; uv = np.stack([x * r, at[lv]], 1)
    l.data.foreach_set('uv', (uv * scale).astype(np.float32).ravel())

class Heap:
    """Many small hard things of one material."""
    def __init__(s, body, material): s.b = body; s.m = material; s.V = []; s.F = []; s.U = []; s.C = []; s.W = []; s.n = 0; s.S = []; s.keep = False
    def thin(s):
        """Leaves, feathers and hairs are kept apart: these are never made simpler."""
        h = s.b.heaps.setdefault(s.m + '#', Heap(s.b, s.m)); h.keep = True; return h
    def put(s, V, F, U, C=1., skin=None, at=None, flat=False):
        """V: points, F: faces (lists), U: one uv for each point, C: colors, at: points whose movement it takes."""
        V = np.asarray(V, float); n = len(V); C = np.asarray(C, float); C = np.repeat(C[:, None], 3, 1) if C.ndim == 1 and len(C) == n and n != 3 else np.broadcast_to(C, (n, 3)); s.V.append(V); s.F += [tuple(int(i) + s.n for i in f) for f in F]; s.S += [not flat] * len(F); s.U.append(np.asarray(U, float)); s.C.append(C); s.W.append((skin, V if at is None else np.broadcast_to(np.asarray(at, float), V.shape))); s.n += n
    def loft(s, P, R, sides=7, skin=None, at=None, C=1., wide=None, up=None, caps=(True, True), form=None, twist=0., scale=1.):
        """Along a line. R: radii. wide: factors across `up` for each point. form(angles, i, t) -> factors of the radius."""
        P = np.asarray(P, float); n = len(P); R = np.full(n, float(R)) if not np.ndim(R) else np.asarray(R, float); R = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(R)), R); T = np.gradient(P, axis=0) if n > 2 else np.repeat((P[1] - P[0])[None], 2, 0); T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9); wide = np.ones(n) if wide is None else np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(wide)), wide) if np.ndim(wide) else np.full(n, wide)
        u = np.asarray(up, float) if up is not None else (np.array([0, 0, 1.]) if abs(T[0][2]) < .9 else np.array([0, 1., 0])); a = np.arange(sides) / sides * math.tau; V = []; U = []; run = 0; CC = []; big = R.max(); C = np.asarray(C, float); C = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(C)), C) if C.ndim == 1 and len(C) not in (1, 3, n) else C
        for i in range(n):
            u = unit(u - T[i] * (u @ T[i])); w = np.cross(T[i], u); run += np.linalg.norm(P[i] - P[i - 1]) if i else 0; q = a + twist * i; r = R[i] * (form(a, i, i / (n - 1)) if form else np.ones(sides)); V.append(P[i] + np.outer(np.cos(q) * r, u) + np.outer(np.sin(q) * r * wide[i], w)); U.append(np.stack([a / math.tau * math.tau * big, np.full(sides, run)], 1) * scale); CC.append(np.broadcast_to(C[i] if C.ndim and len(C) == n else C, (sides, 3)) if C.ndim != 1 or len(C) != n else np.full((sides, 3), C[i]))
        V = np.concatenate(V); F = []
        for i in range(n - 1):
            for j in range(sides): k = (j + 1) % sides; F.append((i * sides + j, i * sides + k, (i + 1) * sides + k, (i + 1) * sides + j))
        if caps[0]: F.append(tuple(range(sides))[::-1])
        if caps[1]: F.append(tuple(range((n - 1) * sides, n * sides)))
        s.put(V, F, np.concatenate(U), np.concatenate(CC), skin, at)
    def spike(s, P, r, sides=5, skin=None, at=None, C=1., steps=4, power=.8, tip=.04, wide=None, up=None):
        """Horns, teeth, claws: pointed, along a bent line."""
        P = bend(P, steps) if len(P) > 2 else np.asarray(P, float); n = len(P); t = np.linspace(0, 1, n); s.loft(P, r * np.maximum((1 - t) ** power, tip), sides, skin, at, C, wide, up, (False, False))
    def shield(s, a, b, rx, rz, up=(0, 0, 1), skin=None, at=None, C=1., arc=1.75, cols=11, flare=.06, form=None, rings=(0, .12, .5, .88, 1.), rise=(.82, .95, 1., 1.03, 1.06), rx2=None, rz2=None, lip=.86):
        """A bent plate over the back from a to b, its rear edge raised so that it overlaps the next. form(angles, t) -> factors."""
        a, b = np.asarray(a, float), np.asarray(b, float); T = unit(b - a); u = unit(np.asarray(up, float) - T * (np.asarray(up, float) @ T)); w = np.cross(T, u); ang = np.linspace(-arc, arc, cols); V = []; U = []; c = []; R = list(zip(rings, rise)) + [(rings[-1] - .04, rise[-1] * lip)]; L = np.linalg.norm(b - a); C = np.asarray(C, float)
        for t, k in R: f = k * (form(ang, t) if form else 1.); X = rx + ((rx2 or rx) - rx) * t; Z = rz + ((rz2 or rz) - rz) * t; V.append(a + (b - a) * t + np.outer(np.sin(ang) * X * f, w) + np.outer(np.cos(ang) * Z * f, u)); U.append(np.stack([ang * (rx + rz) / 2, np.full(cols, t * L)], 1)); c.append(np.full(cols, 1.) * np.interp(t, [0, .3, .85, 1], [.5, .85, 1, 1.15]))
        F = [(i * cols + j, (i + 1) * cols + j, (i + 1) * cols + j + 1, i * cols + j + 1) for i in range(len(R) - 1) for j in range(cols - 1)]; V = np.concatenate(V); n = np.cross(V[F[0][1]] - V[F[0][0]], V[F[0][3]] - V[F[0][0]]); mid = V[F[0][0]] - (a + b) / 2
        if n @ (V[F[cols // 2][0]] - a) < 0 and np.cross(V[F[cols // 2][1]] - V[F[cols // 2][0]], V[F[cols // 2][3]] - V[F[cols // 2][0]]) @ u < 0: F = [f[::-1] for f in F]
        s.put(V, F, np.concatenate(U), np.concatenate(c) * C, skin, at)
    def eye(s, at_, r, way, skin=None, pupil=.45, slit=1., dark='Glaze', lid=None, sides=10):
        """An eyeball that looks along `way`. slit < 1: a narrow pupil."""
        w = unit(way); u = unit(A(0, 0, 1) - w * w[2]) if abs(w[2]) < .95 else A(1, 0, 0); v = np.cross(w, u); a = np.arange(sides) / sides * math.tau; V = []; C = []; U = []; at_ = np.asarray(at_, float)
        rings = [(0, 0), (pupil * .98, 0), (pupil, 1), (pupil * 1.45, 1), (1.05, .55), (1.45, .35), (1.95, .25)]
        for q, c in rings: b = a; k = (slit if q <= pupil else 1); V.append(at_ + r * (math.cos(q) * w + math.sin(q) * (np.outer(np.cos(b), u) + np.outer(np.sin(b) * k, v)))); C.append(np.full((sides, 3), c)); U.append(np.stack([np.cos(b), np.sin(b)], 1) * q * .1 + .2)
        F = [(i * sides + j, (i + 1) * sides + j, (i + 1) * sides + (j + 1) % sides, i * sides + (j + 1) % sides) for i in range(len(rings) - 1) for j in range(sides)]; s.put(np.concatenate(V), F, np.concatenate(U), np.concatenate(C), skin, np.asarray(at_))
    def leaf(s, base, way, up, length, width, n=3, skin=None, at=None, C=1., curl=0., shape=None, fold=.15, notch=0, both=False):
        """A feather, leaf or scale: a bent, folded blade. shape: widths along it."""
        w = unit(way); u = unit(np.asarray(up, float) - w * (np.asarray(up, float) @ w)); v = np.cross(w, u); sh = shape or (.55, 1, .8, .05); V = []; U = []; F = []; t = np.linspace(0, 1, n + 1); wd = np.interp(t, np.linspace(0, 1, len(sh)), sh) * width / 2; p = np.asarray(base, float).copy(); d = w.copy(); C = np.asarray(C, float); cc = []
        for i in range(n + 1):
            if i: p = p + d * length / n; d = unit(d + u * curl / n)
            uu = unit(np.cross(v, d)) * 1.; uu = uu if uu @ u > 0 else -uu; V += [p - v * wd[i] - uu * fold * wd[i], p, p + v * wd[i] - uu * fold * wd[i]]; U += [(.5 - wd[i], t[i] * length), (.5, t[i] * length), (.5 + wd[i], t[i] * length)]; cc += [C * (.72 + .28 * t[i]) * q for q in (.9, 1, .9)]
            if i: k = 3 * i; F += [(k - 3, k - 2, k + 1, k), (k - 2, k - 1, k + 2, k + 1)]
        if np.dot(np.cross(np.subtract(V[1], V[0]), np.subtract(V[3], V[0])), u) < 0: F = [f[::-1] for f in F]
        s = s.thin(); s.put(V, F, U, np.broadcast_to(np.array(cc, float).reshape(len(V), -1), (len(V), 3)), skin, np.asarray(base) if at is None else at)
        if both: s.put(np.asarray(V) - u * .001, [f[::-1] for f in F], U, .6 * np.broadcast_to(np.array(cc, float).reshape(len(V), -1), (len(V), 3)), skin, np.asarray(base) if at is None else at)
    def card(s, base, way, up, length, width, n=2, skin=None, at=None, C=1., curl=0., side=0., v0=0., v1=1., widths=None):
        """A flat picture of 0 to 1, bent: for materials with holes."""
        w = unit(way); u = unit(np.asarray(up, float) - w * (np.asarray(up, float) @ w)); v = np.cross(w, u); V = []; U = []; F = []; p = np.asarray(base, float).copy(); d = w.copy()
        for i in range(n + 1):
            t = i / n; q = width / 2 * (np.interp(t, np.linspace(0, 1, len(widths)), widths) if widths else 1)
            if i: p = p + d * length / n; d = unit(d + u * curl / n + v * side / n)
            V += [p - v * q, p + v * q]; U += [(0, v0 + (v1 - v0) * t), (1, v0 + (v1 - v0) * t)]
            if i: k = 2 * i; F.append((k - 2, k - 1, k + 1, k))
        s.thin().put(V, F, U, C, skin, np.asarray(base) if at is None else at)
    def hairs(s, p, n, length, r, lean=(0, -1, -.3), skin=None, C=.8, wild=.35, seed=1, bow=0.):
        """Bristles at these places, along the normals, combed by `lean`. length: one for all or one for each."""
        C = np.reshape(C, (-1, 4)) if np.ndim(C) else C; f = np.random.RandomState(seed + 5).rand(len(p)) < .58; f = f if len(p) > 60 else f | True; p, n = np.asarray(p, float)[f], np.asarray(n, float)[f]; length = np.asarray(length)[f] if np.ndim(length) else length; C = C[f].ravel() if np.ndim(C) else C; r = r * (1.3 if not f.all() else 1); q = np.random.RandomState(seed); m = len(p); d = np.asarray(n) + np.asarray(lean, float) * (1 if np.ndim(lean) == 1 else 1) + q.normal(0, wild, (m, 3)); d /= np.linalg.norm(d, axis=1, keepdims=True); L = (np.asarray(length) * q.uniform(.6, 1.25, m))[:, None]; u = np.cross(d, q.normal(size=(m, 3))); u /= np.linalg.norm(u, axis=1, keepdims=True); v = np.cross(d, u); b = p - np.asarray(n) * r
        V = np.stack([b + (u * math.cos(a) + v * math.sin(a)) * r for a in (0, 2.094, 4.189)] + [b + d * L + np.asarray(lean, float) * bow * L], 1).reshape(-1, 3); i = np.arange(m) * 4; F = np.concatenate([np.stack([i + a, i + b_, i + 3], 1) for a, b_ in ((0, 1), (1, 2), (2, 0))]); U = np.tile([[0, 0], [.02, 0], [.04, 0], [.02, .1]], (m, 1)) + np.repeat(q.rand(m, 2), 4, 0); c = np.tile([.6, .6, .6, 1.15], m) * np.repeat(q.uniform(.75, 1.1, m), 4) * C
        s.thin().put(V, F, U, np.repeat(c[:, None], 3, 1), skin, np.repeat(p, 4, 0))
    def done(s, angle=50):
        if not s.V: return None
        o = new('h_' + s.m, np.concatenate(s.V), s.F, s.m, None); U = np.concatenate(s.U); lv = np.empty(len(o.data.loops), np.int64); o.data.loops.foreach_get('vertex_index', lv); l = o.data.uv_layers.new(name='UVMap'); uv = U[lv]
        # around a tube the last column goes back to 0: put it one round further
        st = np.empty(len(o.data.polygons), np.int64); o.data.polygons.foreach_get('loop_start', st); tot = np.empty_like(st); o.data.polygons.foreach_get('loop_total', tot); l.data.foreach_set('uv', uv.astype(np.float32).ravel()); o.data.polygons.foreach_set('use_smooth', s.S)
        W = np.concatenate([s.b.flesh(p) if k is None else s.b.weights(p, k) for k, p in s.W]); s.keep and s.b.fixed.add(o.name); return s.b.keep(o, np.concatenate(s.C), W)

def scatter(o, count, mask=None, seed=5, apart=0.):
    """Places on a surface: points, normals. mask(c, n) -> how likely."""
    me = o.data; me.calc_loop_triangles(); T = np.empty(len(me.loop_triangles) * 3, np.int64); me.loop_triangles.foreach_get('vertices', T); T = T.reshape(-1, 3); c = co(o); n = nrm(o); a, b, d = c[T[:, 0]], c[T[:, 1]], c[T[:, 2]]; ar = np.linalg.norm(np.cross(b - a, d - a), axis=1) / 2; w = ar * (np.maximum(mask((a + b + d) / 3, n[T].mean(1)), 0) if mask else 1); q = np.random.RandomState(seed); i = q.choice(len(T), count * (4 if apart else 1), p=w / w.sum()); r, s = q.rand(2, len(i)); f = r + s > 1; r[f], s[f] = 1 - r[f], 1 - s[f]; p = a[i] + r[:, None] * (b - a)[i] + s[:, None] * (d - a)[i]; m = n[T[i]].mean(1); m /= np.maximum(np.linalg.norm(m, axis=1, keepdims=True), 1e-9)
    if apart:
        k = []; tree = []
        for j in range(len(p)):
            if len(k) >= count: break
            if not k or np.min(np.linalg.norm(p[k] - p[j], axis=1)) > apart: k.append(j)
        p, m = p[k], m[k]
    return p, m

def slim(f, body):
    """Smaller numbers in the file: normals, colors and weights as bytes. And the bones exactly where they belong."""
    import struct
    b = open(f, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); d = b[28 + n:]; V = j['bufferViews']; Acc = j['accessors']; T = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}; K = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}
    def get(i): a = Acc[i]; v = V[a['bufferView']]; o = v.get('byteOffset', 0) + a.get('byteOffset', 0); k = K[a['type']]; return np.frombuffer(d, T[a['componentType']], a['count'] * k, o).reshape(-1, k)
    out = []; views = []; acc = []; done = {}
    def put(x, ctype, typ, target=None, norm=False, bounds=False):
        x = np.ascontiguousarray(x); raw_ = x.tobytes(); raw_ += b'\0' * (-len(raw_) % 4); views.append({'buffer': 0, 'byteOffset': sum(map(len, out)), 'byteLength': len(raw_)}); 
        if target: views[-1]['target'] = target
        if typ == 'VEC3' and ctype == 5120: views[-1]['byteStride'] = 4
        out.append(raw_); a = {'bufferView': len(views) - 1, 'componentType': ctype, 'count': len(x), 'type': typ}
        if norm: a['normalized'] = True
        if bounds: a['min'] = x.min(0).tolist(); a['max'] = x.max(0).tolist()
        acc.append(a); return len(acc) - 1
    for m in j['meshes']:
        for p in m['primitives']:
            q = p['attributes']; N = {}; N['POSITION'] = put(get(q['POSITION']), 5126, 'VEC3', 34962, bounds=True); x = np.round(np.clip(get(q['NORMAL']), -1, 1) * 127).astype(np.int8); N['NORMAL'] = put(np.concatenate([x, np.zeros((len(x), 1), np.int8)], 1), 5120, 'VEC3', 34962, True); N['TEXCOORD_0'] = put(get(q['TEXCOORD_0']), 5126, 'VEC2', 34962)
            if 'COLOR_0' in q:
                x = get(q['COLOR_0']); x = x.astype(float) / {5121: 255, 5123: 65535}.get(Acc[q['COLOR_0']]['componentType'], 1); x = np.concatenate([x[:, :3], np.ones((len(x), 1))], 1); N['COLOR_0'] = put(np.round(x * 255).astype(np.uint8), 5121, 'VEC4', 34962, True)
            if 'JOINTS_0' in q:
                w = get(q['WEIGHTS_0']).astype(float); w = np.round(w / np.maximum(w.sum(1, keepdims=True), 1e-9) * 255).astype(int); w[np.arange(len(w)), w.argmax(1)] += 255 - w.sum(1); N['JOINTS_0'] = put(get(q['JOINTS_0']).astype(np.uint8), 5121, 'VEC4', 34962); N['WEIGHTS_0'] = put(w.astype(np.uint8), 5121, 'VEC4', 34962, True)
            i = get(p['indices']); p['indices'] = put(i.astype(np.uint16 if i.max() < 65535 else np.uint32), 5123 if i.max() < 65535 else 5125, 'SCALAR', 34963); p['attributes'] = N
    if body:
        idx = {n_['name']: i for i, n_ in enumerate(j['nodes'])}; J = body.J[:, [0, 2, 1]] * [1, 1, -1]
        for i in range(body.n):
            q = j['nodes'][idx['j%03d' % i]]; r = q.get('rotation', [0, 0, 0, 1]); assert abs(abs(r[3]) - 1) < 1e-3, 'the bones are turned: ' + str(r)
            for k in ('rotation', 'scale', 'matrix'): q.pop(k, None)
            q['translation'] = [round(float(x), 5) for x in (J[i] - (J[body.parent[i]] if body.parent[i] >= 0 else 0))]
            if i in getattr(body, 'small', ()): q['scale'] = [.001] * 3 # not seen at rest: see Body, tucks
        if getattr(body, 'own', False): j['extras'] = {**j.get('extras', {}), 'own': {'tucks': body.tucks, 'joints': [[round(float(x), 5) for x in q] for q in J]}}
        for sk in j['skins']: M = np.tile(np.eye(4), (len(sk['joints']), 1, 1)); M[:, 3, :3] = [-J[int(j['nodes'][q]['name'][1:])] for q in sk['joints']]; sk['inverseBindMatrices'] = put(M.reshape(-1, 16).astype(np.float32), 5126, 'MAT4')
    j['bufferViews'] = views; j['accessors'] = acc; D = b''.join(out); j['buffers'] = [{'byteLength': len(D)}]; j['extensionsUsed'] = sorted(set(j.get('extensionsUsed', [])) | {'KHR_mesh_quantization'}); j['extensionsRequired'] = ['KHR_mesh_quantization']; t = json.dumps(j, separators=(',', ':')).encode(); t += b' ' * (-len(t) % 4); open(f, 'wb').write(struct.pack('<III', 0x46546C67, 2, 28 + len(t) + len(D)) + struct.pack('<II', len(t), 0x4E4F534A) + t + struct.pack('<II', len(D), 0x004E4942) + D)

def sweep(B, P, R, material, skin, arc=None, sides=18, wide=1., thin=1., section=None, C=None, scale=1., name='sweep', up=None, closed=None):
    """A long body along the line P. R: radii. arc: angles from the back (0) over the left; None: all around. wide, thin: factors sideways and up, for each point.
    section(a, i) -> factors. C(a, i) -> colors. Returns the object, with .rows: which ring and angle each point has."""
    P = np.asarray(P, float); n = len(P); R = np.broadcast_to(R, (n,)); wide = np.broadcast_to(wide, (n,)); thin = np.broadcast_to(thin, (n,)); T = np.gradient(P, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); closed = arc is None if closed is None else closed; a = np.arange(sides) / sides * math.tau if arc is None else np.asarray(arc, float); m = len(a); u = np.asarray(up if up is not None else (0, 0, 1), float); V = []; C_ = []; run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); big = R.max()
    for i in range(n): u = A(0, 0, 1) - A(0, 1.5, 0) * max(0, T[i][2]) if up is None else u; u = unit(u - T[i] * (u @ T[i])); w = np.cross(u, T[i]); f = section(a, i) if section else 1.; V.append(P[i] + np.outer(np.cos(a) * R[i] * f * thin[i], u) + np.outer(np.sin(a) * R[i] * f * wide[i], w)); C_.append(np.broadcast_to(np.asarray(C(a, i) if C else 1., float), (m,)))
    F = []; U = []
    for i in range(n - 1):
        for j in range(m if closed else m - 1): k = (j + 1) % m; F.append((i * m + j, (i + 1) * m + j, (i + 1) * m + k, i * m + k)); x = [a[j], a[j], a[j + 1] if j + 1 < m else a[j] + math.tau / m, 0]; x[3] = x[2]; U += [(x[0] * big, run[i]), (x[1] * big, run[i + 1]), (x[2] * big, run[i + 1]), (x[3] * big, run[i])]
    o = new(name, np.concatenate(V), F, material, np.array(U) * scale); o.data.polygons.foreach_set('use_smooth', [True] * len(F)); rows = (np.repeat(np.arange(n), m), np.tile(a, n), run); c = np.concatenate(C_); at = np.repeat(P, m, 0); return o, rows, c, at
def shut(B, o, C, at, skin): return B.part(o, skin, C, at)
