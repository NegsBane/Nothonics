"""Tools for the ship, the boats and the harbor: solid pieces made of points, and the lines of the ship's hull.

Everything here is in the engine's axes: x to the right, y up, -z ahead (the bow), in meters. Piece.make() turns it into Blender's.
Every shape that is added to a Piece is closed, so that it can break off, float and be hit.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import json, struct
from kit import *
import kit

# What the game calls the colors, and how they look in the pictures here (white: the wood as it is)
kit.TINTS.update(hull=(1, .95, .88), bottom=(.62, .6, .55), deck=(1, 1, 1), timber=(1, .95, .85), dark=(1, 1, 1), split=(1, 1, 1), patch=(1.1, 1.05, .95), stripe=(.13, .22, .40), paint=(.13, .22, .40),
                 metal=(1, 1, 1), glass=(1, .72, .35), figure=(1, 1, 1), sail=(.9, .86, .76), weed=(.2, .3, .1), net=(.45, .5, .4), light=(1, .72, .35), boat=(.12, .32, .36), cargo=(.5, .38, .24), fish=(.5, .56, .6), sea=(.1, .25, .32), clear=(.75, .85, .82), bill=(.85, .6, .15))

def V3(*a): return np.array(a, float)
def unit(v): v = np.asarray(v, float); return v / max(np.linalg.norm(v), 1e-12)
def mix(a, b, t): return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t
def about(axis, angle):
    """Turns around an axis, in radians, as a 3 x 3 matrix."""
    return np.array(Matrix.Rotation(angle, 3, Vector(axis)))
def facing(z, up=(0, 1, 0)):
    """x, y, z of something that looks along z."""
    z = unit(z); x = np.cross(up, z); x = unit(x) if np.linalg.norm(x) > 1e-6 else V3(1, 0, 0); return np.stack([x, np.cross(z, x), z], 1)
def upto(d): return np.array(Vector((0, 1, 0)).rotation_difference(Vector(d)).to_matrix())
ONE = np.eye(3)
OCT = lambda c: [(-.5, -.5 + c), (-.5 + c, -.5), (.5 - c, -.5), (.5, -.5 + c), (.5, .5 - c), (.5 - c, .5), (-.5 + c, .5), (-.5, .5 - c)]
CAPRAIL = [(-.5, -.12), (-.36, -.5), (.36, -.5), (.5, -.12), (.5, .2), (.38, .5), (-.38, .5), (-.5, .2)]

class Piece:
    def __init__(s, name='piece', rough=.0): s.name = name; s.V = []; s.F = []; s.U = []; s.M = []; s.n = 0; s.L = []; s.rough = rough; s.angle = 50; s.lights = []
    def raw(s, V, F, U, M, L=None):
        """V: points, F: faces, U: a list of uv for each face, M: a material, or one for each face. L: up to which angle a face is round
        together with its neighbors (0: as the piece says). Turned outside if it is inside out."""
        V = np.asarray(V, float); vol = 0.
        for f in F:
            a = V[f[0]]
            for i in range(1, len(f) - 1): vol += np.dot(a, np.cross(V[f[i]], V[f[i + 1]]))
        if vol < 0: F = [tuple(reversed(f)) for f in F]; U = [list(reversed(u)) for u in U]
        s.V.append(V); s.F += [tuple(i + s.n for i in f) for f in F]; s.U += U; s.M += [M] * len(F) if isinstance(M, str) else list(M); s.L += [L or 0] * len(F) if not isinstance(L, list) else L; s.n += len(V); return s
    def loft(s, rings, mat, caps=None, shift=None, us=None, mats=None, uv=None, closed=False, round_=0):
        """Skin over rings of equally many points. caps: material of the ends; mats: one for each side; uv(point): own coordinates."""
        R = np.asarray(rings, float); n, k, _ = R.shape; sh = shift or (rnd(0, 5), rnd(0, 5)); mid = R.mean(1); run = [0.]
        for i in range(1, n + (1 if closed else 0)): run.append(run[-1] + np.linalg.norm(R[i % n] - R[i - 1], axis=1).max())
        r = R[n // 2]; arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.roll(r, -1, 0) - r, axis=1))]); off = us or [0.] * k; F = []; U = []; M = []
        for i in range(n if closed else n - 1):
            for j in range(k):
                q = (j + 1) % k; m = (i + 1) % n; f = (i * k + j, i * k + q, m * k + q, m * k + j); F.append(f); ma = mats[j] if mats else mat; M.append(ma)
                U.append([uv(R[a // k, a % k]) for a in f] if uv and ma.startswith(uv.only) else [(arc[j] + sh[0] + off[j], run[i] + sh[1] + off[j] * 1.7), (arc[j + 1] + sh[0] + off[j], run[i] + sh[1] + off[j] * 1.7), (arc[j + 1] + sh[0] + off[j], run[i + 1] + sh[1] + off[j] * 1.7), (arc[j] + sh[0] + off[j], run[i + 1] + sh[1] + off[j] * 1.7)])
        if not closed:
            for i, order in ((0, list(range(k - 1, -1, -1))), (n - 1, list(range(k)))):
                P = R[i]; c = P.mean(0); x = P[1 % k] - P[0]; x = unit(x if np.linalg.norm(x) > 1e-9 else V3(1, 0, 0)); nn = np.zeros(3)
                for j in range(k): nn += np.cross(P[j] - c, P[(j + 1) % k] - c)
                y = np.cross(unit(nn), x); F.append(tuple(i * k + j for j in order)); U.append([(float((P[j] - c) @ x) + sh[1], float((P[j] - c) @ y) + sh[0]) for j in order]); M.append(caps or mat)
        return s.raw(R.reshape(-1, 3), F, U, M, [round_] * (len(F) - (0 if closed else 2)) + [0] * (0 if closed else 2))
    def box(s, size, mat, at=(0, 0, 0), turn=ONE, edge=.012, caps=None, wear=None, ends=False, bend=0., steps=0, along=None):
        """A beam with its long edges taken off, uneven by `wear`; ends: those edges too."""
        size = np.asarray(size, float); a = int(np.argmax(size)) if along is None else 'xyz'.index(along); b, c = [(1, 2), (2, 0), (0, 1)][a]; w, h, L = size[b], size[c], size[a]; e = min(edge, min(w, h) * .3)
        wear = s.rough if wear is None else wear; wear = min(wear, min(w, h) * .2)
        def ring(t, grow=0.):
            p = np.zeros((8, 3)); ew, eh = e / w, e / h
            for i, (x, y) in enumerate([(-.5, -.5 + eh), (-.5 + ew, -.5), (.5 - ew, -.5), (.5, -.5 + eh), (.5, .5 - eh), (.5 - ew, .5), (-.5 + ew, .5), (-.5, .5 - eh)]): p[i, b] = x * (w - grow); p[i, c] = y * (h - grow)
            p[:, a] = t * L; p[:, c] += bend * 4 * (.25 - t * t); sh = np.zeros(3); sh[b], sh[c] = rnd(-1, 1) * wear, rnd(-1, 1) * wear
            if wear: p += sh + rng.uniform(-.35, .35, p.shape) * wear * (np.arange(3) != a)
            return p
        ts = [-.5 + i / (steps + 1) for i in range(steps + 2)]; R = [ring(t) for t in ts]
        if ends: d = min(e / L, .2); R[0] = ring(-.5 + d); R[-1] = ring(.5 - d); R = [ring(-.5, 2 * e)] + R + [ring(.5, 2 * e)]
        R = np.array(R) @ np.asarray(turn).T + np.asarray(at, float); return s.loft(R, mat, caps)
    def slab(s, size, mat, at=(0, 0, 0), turn=ONE, edge=.012, along=None): return s.box(size, mat, at, turn, edge, ends=True, along=along)
    def plain(s, size, mat, at=(0, 0, 0), turn=ONE, along=None):
        """A box without any edges taken off: small bars, glass."""
        size = np.asarray(size, float); a = int(np.argmax(size)) if along is None else 'xyz'.index(along); b, c = [(1, 2), (2, 0), (0, 1)][a]; R = []
        for t in (-.5, .5):
            p = np.zeros((4, 3))
            for i, (x, y) in enumerate(((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5))): p[i, b] = x * size[b]; p[i, c] = y * size[c]; p[i, a] = t * size[a]
            R.append(p)
        return s.loft(np.array(R) @ np.asarray(turn).T + np.asarray(at, float), mat)
    def between(s, a, b, wide, high, mat, up=(0, 1, 0), edge=.012, **k):
        """A beam from a to b."""
        a, b = np.asarray(a, float), np.asarray(b, float); d = b - a; return s.box((wide, high, np.linalg.norm(d)), mat, (a + b) / 2, facing(d, up), edge, along='z', **k)
    def beam(s, path, across, wide, high, mat, shape=None, caps=None, taper=None):
        """A beam of this section along a path; `high` is at a right angle to `across`."""
        P = np.asarray(path, float); n = len(P); shape = shape or OCT(.16); R = []
        for i in range(n):
            t = unit(P[min(i + 1, n - 1)] - P[max(i - 1, 0)]); ac = np.asarray(across, float); x = unit(ac - t * (ac @ t)); y = unit(np.cross(t, x)); k = taper[i] if taper else 1.
            R.append([P[i] + x * u * wide * k + y * v * high * k for u, v in shape])
        return s.loft(R, mat, caps)
    def tube(s, path, r, mat, sides=6, closed=False, flat=1., caps=None):
        P = np.asarray(path, float); n = len(P); r = [r] * n if isinstance(r, (int, float)) else r; u = None; R = []
        for i in range(n):
            t = unit(P[(i + 1) % n] - P[i - 1] if closed else P[min(i + 1, n - 1)] - P[max(i - 1, 0)])
            if u is None: u = unit(np.cross(t, (0, 1, 0) if abs(t[1]) < .9 else (1, 0, 0)))
            u = unit(u - t * (u @ t)); w = np.cross(t, u); R.append([P[i] + (u * math.cos(a) + w * math.sin(a) * flat) * r[i] for a in [j / sides * math.tau for j in range(sides)]])
        return s.loft(R, mat, caps, closed=closed, round_=360 / sides + 6)
    def rod(s, a, b, ra, rb, mat, sides=8, caps=None, belly=0., steps=0):
        n = steps + 2; return s.tube([mix(a, b, i / (n - 1)) for i in range(n)], [ra + (rb - ra) * i / (n - 1) + belly * math.sin(math.pi * i / (n - 1)) for i in range(n)], mat, sides, caps=caps)
    def rope(s, a, b, r=.015, sag=0., steps=1, sides=5, mat='Rope'):
        return s.tube([mix(a, b, i / steps) - V3(0, sag * 4 * (i / steps) * (1 - i / steps), 0) for i in range(steps + 1)], r, mat, sides)
    def lathe(s, line, mat, at=(0, 0, 0), turn=ONE, sides=12, squash=(1, 1), half=False):
        """Turns (radius, height) around y; begins and ends on the axis."""
        P = [(max(r, 0), y) for r, y in line]
        if P[0][0] > 1e-6: P = [(0, P[0][1])] + P
        if P[-1][0] > 1e-6: P = P + [(0, P[-1][1])]
        V = []; F = []; U = []; ring = []; run = 0.; big = max(r for r, _ in P); sh = (rnd(0, 5), rnd(0, 5))
        for i, (r, y) in enumerate(P):
            if r < 1e-6: V.append((0, y, 0)); ring.append([len(V) - 1])
            else: ring.append(list(range(len(V), len(V) + sides))); V += [(r * math.cos(a) * squash[0], y, r * math.sin(a) * squash[1]) for a in [j / sides * math.tau for j in range(sides)]]
        for i in range(len(P) - 1):
            step = math.hypot(P[i + 1][0] - P[i][0], P[i + 1][1] - P[i][1]); A, B = ring[i], ring[i + 1]
            for j in range(sides):
                q = (j + 1) % sides; u0, u1 = j / sides * math.tau * big + sh[0], (j + 1) / sides * math.tau * big + sh[0]; v0, v1 = run + sh[1], run + step + sh[1]
                if len(A) == 1 and len(B) == 1: continue
                if len(A) == 1: F.append((A[0], B[q], B[j])); U.append([((u0 + u1) / 2, v0), (u1, v1), (u0, v1)])
                elif len(B) == 1: F.append((A[j], A[q], B[0])); U.append([(u0, v0), (u1, v0), ((u0 + u1) / 2, v1)])
                else: F.append((A[j], A[q], B[q], B[j])); U.append([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
            run += step
        return s.raw(np.array(V) @ np.asarray(turn).T + np.asarray(at, float), F, U, mat, max(50, 360 / sides + 3))
    def ball(s, at, r, mat, sides=8, squash=(1, 1, 1), turn=ONE):
        n = max(3, sides // 2); s.lathe([(math.sin(i / n * math.pi), -math.cos(i / n * math.pi)) for i in range(n + 1)], mat, sides=sides); v = s.V[-1]; s.V[-1] = (v * np.array(squash) * r) @ np.asarray(turn).T + np.asarray(at, float); return s
    def prism(s, outline, thick, mat, at=(0, 0, 0), turn=ONE, edge=0., side=None):
        """A flat shape in x and y, `thick` along z; its edges taken off if `edge`."""
        O = np.asarray(outline, float); a = 0.
        for i in range(len(O)): a += O[i - 1][0] * O[i][1] - O[i][0] * O[i - 1][1]
        if a < 0: O = O[::-1]
        def inset(d):
            out = []
            for i in range(len(O)):
                p, q, r = O[i - 1], O[i], O[(i + 1) % len(O)]; n1 = unit([-(q - p)[1], (q - p)[0]]); n2 = unit([-(r - q)[1], (r - q)[0]]); m = n1 + n2; k = max(m @ m / 2, .35); out.append(q + m / 2 / k * d)
            return np.array(out)
        L = [(O, -thick / 2), (O, thick / 2)] if not edge else [(inset(edge), -thick / 2), (O, -thick / 2 + edge), (O, thick / 2 - edge), (inset(edge), thick / 2)]
        R = np.array([np.column_stack([o, np.full(len(o), z)]) for o, z in L]); k = len(O); sh = (rnd(0, 5), rnd(0, 5)); V = R.reshape(-1, 3); F = []; U = []; M = []; arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.roll(O, -1, 0) - O, axis=1))])
        for i in range(len(L) - 1):
            for j in range(k): q = (j + 1) % k; F.append((i * k + j, i * k + q, (i + 1) * k + q, (i + 1) * k + j)); U.append([(L[i][1] + sh[0], arc[j] + sh[1]), (L[i][1] + sh[0], arc[j + 1] + sh[1]), (L[i + 1][1] + sh[0], arc[j + 1] + sh[1]), (L[i + 1][1] + sh[0], arc[j] + sh[1])]); M.append(side or mat)
        for i, order in ((0, range(k - 1, -1, -1)), (len(L) - 1, range(k))): order = list(order); F.append(tuple(i * k + j for j in order)); U.append([(R[i][j][0] + sh[0], R[i][j][1] + sh[1]) for j in order]); M.append(mat)
        s.raw(V @ np.asarray(turn).T + np.asarray(at, float), F, U, M); s.flat = True; return s
    def ring(s, r, thick, mat, at=(0, 0, 0), turn=ONE, sides=24, around=8, flat=1.):
        """A torus around y."""
        P = [V3(math.cos(a) * r, 0, math.sin(a) * r) for a in [i / sides * math.tau for i in range(sides)]]; R = [[p + unit(p) * math.cos(b) * thick + V3(0, math.sin(b) * thick * flat, 0) for b in [j / around * math.tau for j in range(around)]] for p in P]
        return s.loft(np.array(R) @ np.asarray(turn).T + np.asarray(at, float), mat, closed=True, round_=360 / around + 6)
    def studs(s, points, out, r=.018, mat='Iron', sides=6):
        for p in points: s.lathe([(r, -.005), (0, r * .6)], mat, p, upto(out), sides)
        return s
    def add(s, other, at=(0, 0, 0), turn=ONE, scale=1.):
        V = np.concatenate(other.V) * np.asarray(scale) @ np.asarray(turn).T + np.asarray(at, float); s.V.append(V); s.F += [tuple(i + s.n for i in f) for f in other.F]; s.U += other.U; s.M += other.M; s.L += other.L; s.n += len(V); return s
    def normals(s, B):
        """One for each corner of each face: large faces count more, so that broken edges look round and flat sides flat."""
        N = np.empty((len(s.F), 3)); at = [[] for _ in range(len(B))]; first = 0; out = np.empty((sum(map(len, s.F)), 3))
        for i, f in enumerate(s.F):
            q = B[list(f)]; r = np.roll(q, -1, 0); N[i] = (np.dot(q[:, 1], r[:, 2]) - np.dot(q[:, 2], r[:, 1]), np.dot(q[:, 2], r[:, 0]) - np.dot(q[:, 0], r[:, 2]), np.dot(q[:, 0], r[:, 1]) - np.dot(q[:, 1], r[:, 0]))
            for j, v in enumerate(f): at[v].append((i, first + j))
            first += len(f)
        A = np.linalg.norm(N, axis=1); D = N / np.maximum(A, 1e-15)[:, None]; C = [math.cos(math.radians(min(l or s.angle, 175))) for l in s.L]
        for q in at:
            left = list(q)
            while left: # those that belong together
                group = [left.pop()]
                for g in group:
                    for h in [h for h in left if A[h[0]] < 1e-12 or A[g[0]] < 1e-12 or D[g[0]] @ D[h[0]] > max(C[g[0]], C[h[0]])]: left.remove(h); group.append(h)
                n = sum(N[i] for i, _ in group); l = np.linalg.norm(n); n = n / l if l > 1e-12 else D[group[0][0]]
                for _, c in group: out[c] = n
        return out
    def make(s, name=None, at=(0, 0, 0)):
        """A Blender object, built around its own origin; `at` (engine axes) is where it stands and turns."""
        name = name or s.name; V = np.concatenate(s.V); at = np.asarray(at, float); B = np.column_stack([V[:, 0], -V[:, 2], V[:, 1]]); me = bpy.data.meshes.new(name); me.from_pydata(B.tolist(), [], s.F); names = sorted(set(s.M))
        for n in names: me.materials.append(mat(n))
        me.polygons.foreach_set('material_index', [names.index(m) for m in s.M]); me.polygons.foreach_set('use_smooth', [True] * len(s.F)); l = me.uv_layers.new(name='UVMap'); l.data.foreach_set('uv', np.array([c for u in s.U for c in u], np.float32).ravel())
        me.update(); me.normals_split_custom_set(s.normals(B).tolist()); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); o.location = (at[0], -at[2], at[1]); return o
def spot(name, at, parent=None): return empty(name, (at[0], -at[2], at[1]), parent)
def bez(a, b, c, d, n=8): return [mix(mix(mix(a, b, t), mix(b, c, t), t), mix(mix(b, c, t), mix(c, d, t), t), t) for t in [i / n for i in range(n + 1)]]
def soft(points, steps=4): return [np.array(p) for p in curve([tuple(p) for p in points], steps)]
def shaded(objs, rays=20, reach=.55, floor=.3): bpy.context.view_layer.update(); return shade(objs, rays=rays, reach=reach, ground=False, floor=floor)
def save(path, objs): f = export(path, objs, shaded=False); print('   packed', pack(f), 'KB', flush=True); return f
def pack(f, fine=False):
    """Makes a file smaller: normals and shadows as bytes (fine: normals as shorts), all numbers of one sort in one block."""
    b = open(f, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); body = b[28 + n:]; old = j['accessors']; views = j['bufferViews']; blocks = {}; new = []; done = {}
    if 'KHR_mesh_quantization' in j.get('extensionsRequired', []): return round(len(b) / 1024)
    def put(i, kind):
        if (i, kind) in done: return done[i, kind]
        a = old[i]; w = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]; t = {5121: '<u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}[a['componentType']]; v = views[a['bufferView']]; x = np.frombuffer(body, t, a['count'] * w, v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(-1, w); c = dict(count=a['count'], type=a['type'], componentType=a['componentType'])
        if kind == 'NORMAL': k = 32767 if fine else 127; q = np.zeros((len(x), 4), '<i2' if fine else 'i1'); q[:, :3] = np.round(x / np.maximum(np.linalg.norm(x, axis=1), 1e-9)[:, None] * k); x = q; c.update(componentType=5122 if fine else 5120, normalized=True)
        elif kind == 'COLOR_0': x = np.round(x.astype(float) / (65535 if a['componentType'] == 5123 else 255 if a['componentType'] == 5121 else 1) * 255).astype('u1'); c.update(componentType=5121, normalized=True)
        elif kind == 'POSITION': c.update(min=[float(str(q)) for q in x.min(0)], max=[float(str(q)) for q in x.max(0)])
        d = blocks.setdefault((kind, x.dtype.str), [x.strides[0], []]); size = sum(map(len, d[1])); c['bufferView'] = list(blocks).index((kind, x.dtype.str)); d[1].append(x.tobytes()); d[1].append(b'\0' * (-len(d[1][-1]) % 4))
        if size: c['byteOffset'] = size
        new.append(c); done[i, kind] = len(new) - 1; return len(new) - 1
    for q in j['nodes']: q['name'] = q['name'].split('.')[0] # several files of one scene
    for m in j['meshes']:
        m.pop('name', None)
        for p in m['primitives']: p['attributes'] = {k: put(i, k) for k, i in p['attributes'].items()}; p['indices'] = put(p['indices'], 'indices')
    out = b''; vs = []
    for (k, _), (stride, parts) in blocks.items(): x = b''.join(parts); vs.append(dict(buffer=0, byteOffset=len(out), byteLength=len(x), target=34963 if k == 'indices' else 34962, **({} if k == 'indices' else {'byteStride': stride}))); out += x
    j.update(accessors=new, bufferViews=vs, buffers=[dict(byteLength=len(out))], extensionsUsed=sorted(set(j.get('extensionsUsed', []) + ['KHR_mesh_quantization'])), extensionsRequired=sorted(set(j.get('extensionsRequired', []) + ['KHR_mesh_quantization']))); head = json.dumps(j, separators=(',', ':')).encode(); head += b' ' * (-len(head) % 4)
    open(f, 'wb').write(struct.pack('<4sII', b'glTF', 2, 28 + len(head) + len(out)) + struct.pack('<I4s', len(head), b'JSON') + head + struct.pack('<I4s', len(out), b'BIN\0') + out); return round((28 + len(head) + len(out)) / 1024)

def picture(out, objs=None, turn=-35, tilt=14, close=1., px=900, lo=None, hi=None, samples=20, ground=False):
    """Of what is in the scene right now. turn 0: from the stern (engine +z). lo, hi in the engine's axes."""
    if 'cam' not in bpy.data.objects: studio(px, samples, ground=ground)
    c, l = bpy.data.objects['cam'], bpy.data.objects['sun']; bpy.context.view_layer.update()
    if lo is None: P = np.array([o.matrix_world @ Vector(q) for o in (objs or [o for o in bpy.context.scene.objects if o.type == 'MESH' and o.name != 'studio']) for q in o.bound_box]); lo, hi = P.min(0), P.max(0)
    else: a, b = np.array(lo, float), np.array(hi, float); lo, hi = np.minimum((a[0], -a[2], a[1]), (b[0], -b[2], b[1])), np.maximum((a[0], -a[2], a[1]), (b[0], -b[2], b[1]))
    look(c, l, lo, hi, out, turn, tilt, close)

# ---------------------------------------------------------------- the lines of the ship's hull, as in the Seafaring pack
DECK, QUARTER, FORE, LOWER = 1.3, 3.6, 2.15, -1.05
QUARTERFRONT, FOREEND, LOWEREND = 4.5, -6.6, 6.
HATCHES = ((-5.55, -4.64), (-4.45, -1.77), (1.18, 2.22)); HATCH = .6 # along the ship, and half as wide; the second one is the companionway
DOOR = (.8, 2.12) # each half of the cabin's
PLANK, BEAM = .09, 3.15
RAILTOP, AFTTOP, FORETOP = DECK + 1.05, QUARTER + .92, FORE + .85
sat = lambda x: min(max(x, 0.), 1.)
def step(a, b, x): t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t)
def lerp(a, b, t): return a + (b - a) * t
def keelAt(s): return -1.75 + 1.15 * max(0, 1 - s / .18) ** 2 + .4 * max(0, (s - .72) / .28) ** 2
def bowAt(y): return -10.1 - .42 * y
def sternAt(y): return 9.5 + .22 * y
def along(z, y): return (z - bowAt(y)) / (sternAt(y) - bowAt(y))
def widthAt(s, h):
    fore, aft = sat(s / .38), sat((s - .55) / .45); plan = math.sin(math.pi / 2 * fore) ** .72 * (1 - .27 * aft * aft)
    full = lerp(1.55, .6, step(0, 1, fore)) if s < .5 else lerp(.6, 1.75, step(0, 1, aft)); w = BEAM * plan * math.sin(math.pi / 2 * sat(h)) ** full
    if h > 1: w *= 1 + (h - 1) * lerp(.13, -.045, sat(s / .25))
    return max(w, .13)
def hullAt(side, s, h):
    k = keelAt(s); y = k + (DECK - k) * (1 - math.cos(math.pi / 2 * max(h, 0))) if h < 1 else DECK + h - 1
    return V3(side * widthAt(s, h), y, lerp(bowAt(y), sternAt(y), s))
def outward(side, s, h):
    s0, s1, h0 = max(s - .01, 0), min(s + .01, 1), max(h - .03, 0); n = np.cross(hullAt(side, s1, h) - hullAt(side, s0, h), hullAt(side, s, h + .03) - hullAt(side, s, h0))
    if n[0] * side < 0: n = -n
    n[0] += side * 1e-5; return unit(n)
def heightParam(y): return 1 + y - DECK
def hullWidth(y, z):
    s = sat(along(z, y)); k = keelAt(s)
    if y <= k: return 0.
    return widthAt(s, heightParam(y) if y > DECK else math.acos(min(max(1 - (y - k) / (DECK - k), -1), 1)) / (math.pi / 2))
