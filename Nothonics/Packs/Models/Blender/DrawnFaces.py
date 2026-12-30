"""Paints the faces of People for drawn art styles (ArtStyle::Anime): bl.sh DrawnFaces.py [People_FacesA …], then node materials.cjs
An artist draws a face with few lines on plain skin: lids, brow of the eye, nostrils, the line of the mouth, and folds when it is old.
Where they are is known from the numbers of each head (People_Heads.py); this lays them onto the finished heads and writes
Materials/<name>/Tufts.png. Red and green are distances, so that lines stay sharp from near: 0.5 is the edge of a line (red) or of
the lips (green), one step of the picture REACH / 255 m. Blue is a second tone: above 0.5 a blush, below it the shade of a beard.
Smooth.png is a normal map that turns the normals of a head into those of a simpler one, so that light ends on it in one clean curve."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from People_Heads import *
import struct
REACH = .008

def head_mesh(n):
    """Points and normals of the head as People_Heads works with them, texture coordinates and triangles, from its .glb."""
    b = open(os.path.join(ASSETS, 'Models', 'People', n + '.glb'), 'rb').read(); size = struct.unpack_from('<I', b, 12)[0]; j = json.loads(b[20:20 + size]); data = b[28 + size:]
    def read(i):
        a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; t = {5126: '<f4', 5123: '<u2', 5125: '<u4', 5121: 'u1', 5120: 'i1', 5122: '<i2'}[a['componentType']]; k = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]; w = np.dtype(t).itemsize * k; step = v.get('byteStride', w); at_ = v.get('byteOffset', 0) + a.get('byteOffset', 0)
        return np.stack([np.frombuffer(data, t, k, at_ + s * step) for s in range(a['count'])])
    for m in j['meshes']:
        for p in m['primitives']:
            if j['materials'][p['material']]['name'].startswith('People_Faces'): turned = lambda A: np.stack([A[:, 0], -A[:, 2], A[:, 1]], 1); return turned(read(p['attributes']['POSITION']).astype(float)), turned(read(p['attributes']['NORMAL'])[:, :3].astype(float)), read(p['attributes']['TEXCOORD_0']).astype(float), read(p['indices']).reshape(-1, 3).astype(int)

def places(V, U, T, S):
    """For each point of a picture S wide: what the points of the head have there (V, any number of columns); not a number where nothing is."""
    out = np.full((S, S, V.shape[1]), np.nan); X = U * S - .5
    for t in T:
        a, b, c = X[t]; lo = np.maximum(np.floor(X[t].min(0)) - 1, 0).astype(int); hi = np.minimum(np.ceil(X[t].max(0)) + 2, S).astype(int); d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-9 or (hi <= lo).any(): continue
        x, y = np.meshgrid(np.arange(lo[0], hi[0]), np.arange(lo[1], hi[1])); u = ((b[1] - c[1]) * (x - c[0]) + (c[0] - b[0]) * (y - c[1])) / d; v = ((c[1] - a[1]) * (x - c[0]) + (a[0] - c[0]) * (y - c[1])) / d; k = (u > -.03) & (v > -.03) & (u + v < 1.03)
        out[y[k], x[k]] = u[k][:, None] * V[t[0]] + v[k][:, None] * V[t[1]] + (1 - u - v)[k][:, None] * V[t[2]]
    return out

def along(p, Q):
    """Distance from points to a line of points, and how far along it (0 to 1) the nearest one is."""
    Q = np.asarray(Q, float); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]); best = np.full(len(p), 9.); at_ = np.zeros(len(p))
    for i in range(len(Q) - 1): b = Q[i + 1] - Q[i]; s = np.clip((p - Q[i]) @ b / max(b @ b, 1e-12), 0, 1); d = np.linalg.norm(p - Q[i] - s[:, None] * b, axis=1); k = d < best; best[k] = d[k]; at_[k] = ((L[i] + s * (L[i + 1] - L[i])) / L[-1])[k]
    return best, at_

def features(q, P):
    """Lines, lips and tone for points of the finished head."""
    p = P.copy()
    for _ in range(8): p += P - grown(crooked(q, p)) # as it was before the face became crooked, and larger
    p = p - HO; x, y, z = p.T; ax = np.abs(x); L = lm(q); A = np.stack([ax, z], 1); S = np.stack([ax, y, z], 1); front = y > .035; ink = np.full(len(p), -1.); age = q['age']
    def line(d, half, on=True): ink[:] = np.where(front & on, np.maximum(ink, half - d), ink)
    def stroke(Q, half, taper=(.25, 1., .25), on=True): d, t = along(A, Q); line(d, half * np.interp(t, [0, .5, 1], taper), on)
    for q_ in eyes_of(q):
        l = lm(q_); u, v, d = eye_uv(q_, S); up, lo = lid_lines(q_, u); ball = l['half'] / .0161; close = (np.linalg.norm(d, axis=1) < l['lid'] * 1.7) & (d[:, 1] > -.004); lash = min(.7 + .35 * q_['lash'], 1.5) * ball ** .5
        over = np.interp(u, [-.92, -.75, -.2, .6, 1.02, 1.16], [.0002, .0010, .0018, .0025, .0020, .0002]) * lash; end = np.maximum(np.abs(u - .12) - 1.02, 0) * l['half']
        line(np.maximum(np.maximum(v - up - over, lo - .0002 + (up - lo) * .8 * smooth(-u, .35, .75) - v), end), 0, close) # the opening and the upper lid: dark, behind the eye itself
        line(np.where((u > -.55) & (u < .95), np.abs(v - up - .0034 * ball - .0006 * (1 - u)), 9), .00022 + .00022 * smooth(u, -.5, .3), close) # the fold above it
        line(np.where((u > .05) & (u < 1.02), np.abs(v - lo + .0002), 9), .00045 * smooth(u, .0, .6), close) # the lower lid, outside
        if age > .25: line(np.where((u > -.75) & (u < .7), np.abs(v - lo + .0052 * ball), 9), .0004 * age, close)
    # The nose: its holes, and where its side meets the cheek
    nw = q['nosew'] ** .72; ny = L['ny']; nz = L['nz']; hole = np.array([.0066 * nw, ny - .0100, nz - .0080]); line(np.where(y > ny - .020, np.linalg.norm((S - hole) * [1, .45, 1.35], axis=1), 9), .0024 * q['nosew'] ** .5)
    side = .0165 * nw * (.7 + .3 * nw); stroke([(side * .93, nz + .0042), (side * 1.06, nz - .0005), (side * .94, nz - .0056)], .00055 * min(q['nosew'], 1.3), (.1, 1., .3), y > ny - .032) if not q.get('beak') else None
    # The mouth: one line, darker in its corners, and the shade below the lower lip
    t, zm, hi_, lo_ = lips_at(q, ax); mw = L['mw']; mouth = (ax < mw * 1.03) & (y > .06); line(np.where(mouth, np.abs(z - zm), 9), np.interp(ax / mw, [0, .3, .8, .97, 1.03], [.00055, .00042, .0004, .0008, .0001]))
    line(np.where(ax < mw * .36, np.abs(z - (L['mz'] - lo_ - .0016)), 9), .0004 * smooth(ax, mw * .36, mw * .1), y > .06)
    if age > .4 and not q.get('beak'):
        w = max(.0325, mw + .0045); stroke([(.0172 * nw + .004, nz - .007), (.0255, .0620), (w, L['mz'] + .001), (w + .001, L['mz'] - .013)], .0006 * min(age + .2, 1), (.6, 1., .1))
        if age > .5: [stroke([(.004, h), (.020, h + .0022), (.040, h - .0005)], .00045 * age, (.8, 1., .1)) for h in (.146, .1545)]; stroke([(.0052, .112), (.0062, .124)], .0005 * age)
    if q['scar']:
        for a, b, w in q['scar']: a, b = np.array(a), np.array(b); s = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1); line(np.linalg.norm(p - a - s[:, None] * (b - a), axis=1), w * .7 * np.sin(np.pi * np.clip(s, .06, .94)))
    lips = np.where((y > .055) & (ax < mw * 1.3), np.minimum(np.minimum(zm + hi_ - z, z - zm + lo_), (mw - ax) * .8), -1.) if q['F'] or q['lips'] > .6 else np.where((y > .055) & (ax < mw * .8), np.minimum(np.minimum(zm - z, z - zm + lo_ * .9), (mw * .8 - ax) * .5), -1.)
    if not q['F'] and q['lips'] <= .6: lips = lips - .001
    g = lambda c, r: np.exp(-(((S - c) / r) ** 2).sum(1)); blush = np.clip(q['red'] * (.8 * g((.040, .070, .072), (.016, .030, .012)) + .45 * g((0, .116, nz), (.012, .014, .010))), 0, 1); tone = .5 + .5 * blush
    if q['stubble'] > .25: jaw = smooth(z - .62 * np.maximum(ax - .018, 0), .062, .050) * smooth(z, -.030, -.018) * smooth(y, -.012, .006); must = smooth(np.abs(z - L['mz'] - .0135), .0085, .0055) * smooth(ax, .030, .024) * smooth(y, .07, .08); tone -= .5 * np.clip(np.maximum(jaw, must) - (lips > -.0008), 0, 1) * min(q['stubble'] * 1.2, 1)
    return np.stack([np.clip(.5 + ink / REACH, 0, 1), np.clip(.5 + lips / REACH, 0, 1), np.clip(tone, 0, 1)], 1)

def unit(a): return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-9)
def simpler(V, N, U, T):
    """Normals of a simpler head, and how the texture lies: for each point N, along u, and the new normal."""
    _, key = np.unique(np.round(V, 5), axis=0, return_inverse=True); key = key.ravel(); m = key.max() + 1; sum_ = lambda A: np.stack([np.bincount(key, A[:, i], m) for i in range(3)], 1); n0 = unit(sum_(N)); at_ = sum_(V) / np.bincount(key, minlength=m)[:, None]
    E = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); E = key[E]; E = np.concatenate([E, E[:, ::-1]]); w = 1 / np.maximum(np.linalg.norm(at_[E[:, 0]] - at_[E[:, 1]], axis=1), 1e-4); n = n0.copy()
    for _ in range(60): n = unit(.5 * n + .5 * unit(np.stack([np.bincount(E[:, 0], n[E[:, 1], i] * w, m) for i in range(3)], 1)))
    p = at_ - HO; ball = unit((p - [0, -.004, .098]) / np.square([.078, .100, .105])); head = smooth(p[:, 2], .0, .055)[:, None]; n = unit(n * (1 - .6 * head) + ball * .6 * head)
    nose = np.exp(-(((p - [0, .118, .085]) / [.015, .020, .017]) ** 2).sum(1))[:, None]; n = unit(n + (n0 - n) * .6 * nose); neck_ = smooth(p[:, 2], -.075, -.035)[:, None]; n = unit(n0 + (n - n0) * neck_)
    a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; q, r = U[T[:, 1]] - U[T[:, 0]], U[T[:, 2]] - U[T[:, 0]]; d = q[:, 0] * r[:, 1] - r[:, 0] * q[:, 1]; d = np.where(np.abs(d) < 1e-12, 1e-12, d)[:, None]; t = ((b - a) * r[:, 1:] - (c - a) * q[:, 1:]) / d; X = np.zeros_like(V)
    for i in range(3): np.add.at(X, T[:, i], unit(t) * np.linalg.norm(np.cross(b - a, c - a), axis=1)[:, None])
    return np.concatenate([unit(N), unit(X - N * (X * unit(N)).sum(1)[:, None]), n[key]], 1)

def paint_faces(name):
    S = TILE * 2; R = np.zeros((S, S, 3)); R[..., 2] = .5; M = np.ones((S, S, 3)) * [.5, .5, 1]
    for n in ORDER:
        if place_of(n)[0] != name: continue
        V, N, U, T = head_mesh(n); W = places(V, U, T, S); k = np.isfinite(W[..., 0]); R[k] = features(HEADS[n], W[k]); Z = places(simpler(V, unit(N), U, T), U, T, S)[k]; a, t, g = unit(Z[:, :3]), Z[:, 3:6], unit(Z[:, 6:]); t = unit(t - a * (t * a).sum(1)[:, None]); b = np.cross(a, t); M[k] = .5 + .5 * np.stack([(g * t).sum(1), (g * b).sum(1), np.maximum((g * a).sum(1), 0)], 1)
        print('##', name, n, int(k.sum()), 'points', flush=True)
    for kind, A, steps in (('Tufts', R, 127), ('Smooth', M, 255)): # a .glb counts texture coordinates from the top, a picture of Blender from the bottom
        o = bpy.data.images.new(kind, S, S); o.colorspace_settings.name = 'Non-Color'; p = np.ones((S, S, 4), np.float32); p[..., :3] = np.round(A * steps) / steps; o.pixels.foreach_set(p[::-1].ravel()); o.filepath_raw = os.path.join(ASSETS, 'Materials', name, kind + '.png'); o.file_format = 'PNG'; o.save(); print(f'## {name}: {kind} {os.path.getsize(o.filepath_raw) // 1024} KB')

if __name__ == '__main__':
    reset()
    for a in ARGS or ['People_Faces' + c for c in 'ABCDEFGHIJKL']: paint_faces(a)
