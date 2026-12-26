"""Animals side by side, posed as the game does: bl.sh BeastShow.py out.png [pose=walk|stand|bite|dead|run] [turn=-60] [px=1400] [cols=4] [gap=.5] [close=1] [of=head] Beasts/Wolf_1 …
A name with * takes all that fit."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import glob, struct
from BeastTools import Beast

def read(f):
    b = open(f, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); B = b[28 + n:]
    def get(i): a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; t = {5126: np.float32, 5120: np.int8, 5121: np.uint8, 5123: np.uint16, 5125: np.uint32}[a['componentType']]; c = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]; s = v.get('byteStride', 0) // np.dtype(t).itemsize or c; x = np.frombuffer(B, t, a['count'] * s, v.get('byteOffset', 0)).reshape(-1, s)[:, :c]; return x / np.iinfo(t).max if a.get('normalized') else x
    return j, get
def rx(a): c, s = math.cos(a), math.sin(a); return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
def rz(a): c, s = math.cos(a), math.sin(a); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
def ry(a): c, s = math.cos(a), math.sin(a); return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
def between(a, b): return np.array(Vector(a).rotation_difference(Vector(b)).to_matrix())
def pose(b, how, phase):
    """The same moves as Creature::pose, for one moment. Gives a turn and a place for each bone."""
    n = len(b.at); L = [np.eye(3) for _ in range(n)]; T = [b.at[i] - (b.at[b.parent[i]] if b.parent[i] >= 0 else 0) for i in range(n)]; hit = how == 'bite'; dead = how == 'dead'; go = how in ('walk', 'run')
    if hit: T[0] = T[0] + (0, .1, 0); L[0] = rx(-.05)
    if dead: L[0] = ry(1.5); T[0] = np.array([0, 0, b.body * .9])
    wind = 1. if how == 'bite' else 0.
    for k in range(b.heads):
        J = [f'n{k}.{i}' for i in range(b.necks)] + [f'head{k}']
        for i, q in enumerate(J): L[b.id[q]] = rx((-.35 * wind if i == len(J) - 1 else .42 * wind / (len(J) - 1)) - (.35 / len(J) if dead else 0)) @ rz(.04 * math.sin(phase * 6 + i) + (.12 if how == 'walk' and k == 0 else 0) * math.sin(phase * 3))
        if f'jaw{k}' in b.id: L[b.id[f'jaw{k}']] = rx(-(.6 * wind + .03 + (.2 if dead else 0)))
    for i in range(b.tails):
        for k in range(5):
            if f't{i}.{k}' in b.id: L[b.id[f't{i}.{k}']] = rz(.11 * math.sin(phase * 5 + i * .7 - k * .55))
    for m, c in ((-1, 'l'), (1, 'r')):
        if b.wings:
            o = 0. if how != 'fly' else 1.; fold = 1 - o; L[b.id[f'w{c}.in']] = rz(-m * 1.12 * fold) @ ry(-m * (.12 + .55 * o + .12 * fold)); L[b.id[f'w{c}.out']] = rz(-m * .25 * fold) @ ry(-m * (.3 * o - .18 * fold))
    G = [None] * n; X = [None] * n
    def run():
        for i in range(n): p = b.parent[i]; G[i] = L[i] if p < 0 else G[p] @ L[i]; X[i] = T[i] if p < 0 else X[p] + G[p] @ T[i]
    run(); stride = b.leg * 1.25 * (.62 + .13 * (1.4 if how == 'walk' else 4)); st = .6 if how != 'run' else .45
    for c, m in (('l', -1), ('r', 1)):
        for e in 'FB':
            h, kn, ft = [b.id[f'{e}{c}.{q}'] for q in ('hip', 'knee', 'foot')]; stand = b.at[ft]; tgt = stand.copy(); mid = (b.at[h] + b.at[ft]) / 2; pole = b.at[kn] + (b.at[kn] - mid) * 6
            if go:
                ph = ((0 if e == 'F' else .45) + (.12 if m > 0 else 0)) if how == 'run' else (.5 if (e == 'F') == (m > 0) else 0.); t = (phase + ph) % 1
                if t < st: al, lift = .5 - t / st, 0
                else: s = (t - st) / (1 - st); al = -.5 + s * s * (3 - 2 * s); lift = math.sin(math.pi * s) * .13 * .85
                tgt = tgt + (0, al * stride, lift)
            if dead: tgt = X[0] + G[0] @ (stand - b.at[0]); pole = X[0] + G[0] @ (pole - b.at[0])
            a, k0, f0 = X[h], X[kn], X[ft]; l1 = np.linalg.norm(k0 - a); l2 = np.linalg.norm(f0 - k0); d = tgt - a; D = min(max(np.linalg.norm(d), .05), (l1 + l2) * .999); u = d / np.linalg.norm(d); ca = (l1 * l1 + D * D - l2 * l2) / (2 * l1 * D); ca = max(-1, min(1, ca)); pv = pole - a; pv = pv - u * (pv @ u); pv = pv / max(np.linalg.norm(pv), 1e-9); k1 = a + u * l1 * ca + pv * l1 * math.sqrt(1 - ca * ca); f1 = a + u * D
            Ga = between(k0 - a, k1 - a) @ G[h]; G[h] = Ga; G[kn] = between(Ga @ T[ft], f1 - k1) @ Ga; X[kn] = k1; X[ft] = f1; G[ft] = G[0] if dead else np.eye(3)
    return G, X
def load(f, how, phase):
    j, get = read(f); w = j['extras']['words']; b = Beast(**{k: v for k, v in w.items() if k != 'plan'}); G, X = pose(b, how, phase); G = np.array(G); X = np.array(X); A = np.array(b.at); objs = []
    for nd in j['nodes']:
        if 'mesh' not in nd: continue
        for p in j['meshes'][nd['mesh']]['primitives']:
            a = p['attributes']; zup = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1).astype(float); V = zup(get(a['POSITION'])); N = zup(get(a['NORMAL'])); J = get(a['JOINTS_0']).astype(int); W = get(a['WEIGHTS_0']); I = get(p['indices']).reshape(-1, 3); P = np.zeros_like(V); M = np.zeros_like(N)
            for q in range(4): g = G[J[:, q]]; P += W[:, q:q + 1] * (np.einsum('nij,nj->ni', g, V - A[J[:, q]]) + X[J[:, q]]); M += W[:, q:q + 1] * np.einsum('nij,nj->ni', g, N)
            name = j['materials'][p['material']]['name']; uv = get(a['TEXCOORD_0']); uv = np.stack([uv[:, 0], 1 - uv[:, 1]], 1); o = new(nd['name'], P, I, name, uv[I.ravel()]); c = get(a['COLOR_0']); at = o.data.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); at.data.foreach_set('color', c.astype(np.float32).ravel()); o.data.polygons.foreach_set('use_smooth', [True] * len(I))
            o.data.normals_split_custom_set_from_vertices([tuple(x) for x in M / np.maximum(np.linalg.norm(M, axis=1, keepdims=True), 1e-9)]); objs.append(o)
    return objs, b
def show(args):
    args = list(args); opt = dict(a.split('=') for a in args[1:] if '=' in a); names = [a for a in args[1:] if '=' not in a]; files = []
    for n in names: files += sorted(glob.glob(os.path.join(ASSETS, 'Models', n + '.glb')))
    reset(); how = opt.get('pose', 'walk'); cols = int(opt.get('cols', 4)); gap = float(opt.get('gap', .5)); turn = float(opt.get('turn', -120)); x = z = 0.; row = []; tall = 0; hexc = lambda h: tuple((lambda v: v / 12.92 if v < .04045 else ((v + .055) / 1.055) ** 2.4)(int(h[i:i + 2], 16) / 255) for i in (1, 3, 5))
    for k in ('coat', 'light', 'mane', 'eyes', 'horn', 'accent', 'wings'):
        if k in opt: TINTS[k] = hexc('#' + opt[k])
    TINTS.setdefault('eyes', hexc('#f2b030')); TINTS.setdefault('horn', hexc('#cbbd9c')); TINTS.setdefault('mane', hexc('#2a1c14')); TINTS.setdefault('wings', hexc('#7a4a34')); TINTS.setdefault('shell', hexc('#5a6a3a'))
    px = int(opt.get('px', 1400)); c, l = studio(px, int(opt.get('samples', 24))); y, p = math.radians(turn), math.radians(float(opt.get('tilt', 12))); d = Vector((math.sin(y) * math.cos(p), -math.cos(y) * math.cos(p), math.sin(p))); right = Vector((math.cos(y), math.sin(y), 0)); c.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler(); M = c.rotation_euler.to_matrix(); l.rotation_euler = (M @ Vector((-.75, .8, .5))).to_track_quat('Z', 'Y').to_euler(); c.data.type = 'ORTHO'; back = Vector((-d.x, -d.y, 0)).normalized(); rows = []; cur = []
    for i, f in enumerate(files):
        objs, b = load(f, how, .13 + .31 * i); P = np.concatenate([co(o) for o in objs])
        if opt.get('of') == 'head': h = b.p('head0'); r = b.skull * 2.2 + b.muzzle; P = np.array([h - r, h + r])
        cur.append((objs, P))
        if len(cur) == cols or i == len(files) - 1: rows.append(cur); cur = []
    # each row is one picture strip: laid out along the picture
    up = np.array(M @ Vector((0, 1, 0))); rt = np.array(M @ Vector((1, 0, 0))); y0 = 0.; boxes = []
    for r in rows:
        x0 = 0.; hi = max((P @ up).max() for _, P in r); lo = min((P @ up).min() for _, P in r)
        for objs, P in r:
            a, e = (P @ rt).min(), (P @ rt).max(); dx = x0 - a; x0 += e - a + gap * (.1 if opt.get('of') else .3); off = Vector(rt * dx) + (Vector((0, 0, 1)) * 0)
            for o in objs: o.location = off
        y0 += 0; boxes.append((x0 - gap * .3, lo, hi))
    sheets = []; import tempfile; tmp = tempfile.mkdtemp()
    for i, r in enumerate(rows):
        for k, q in enumerate(rows):
            for objs, _ in q:
                for o in objs: o.hide_render = k != i
        w, lo, hi = boxes[i]; H = (hi - lo) * 1.06; W = max(b[0] for b in boxes) * 1.02; s = bpy.context.scene; s.render.resolution_x = px; s.render.resolution_y = max(64, int(px * H / W)); c.data.ortho_scale = max(W, H); ctr = rt * (max(b[0] for b in boxes) / 2) + up * (lo + hi) / 2 ; ctr = Vector(ctr); c.location = ctr + d * 30; c.data.clip_end = 200; f = os.path.join(tmp, f'{i}.png'); s.render.filepath = f; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(f); a = np.empty(im.size[0] * im.size[1] * 4, np.float32); im.pixels.foreach_get(a); sheets.append(a.reshape(im.size[1], im.size[0], 4))
    A = np.concatenate(sheets[::-1]); o = bpy.data.images.new('s', A.shape[1], A.shape[0]); o.pixels.foreach_set(A.ravel()); o.filepath_raw = os.path.abspath(args[0]); o.file_format = 'PNG'; o.save(); print('##', len(files), 'animals', A.shape)
if __name__ == '__main__': show(ARGS)
