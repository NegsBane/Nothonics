"""People: what is worn on heads. bl.sh People_Hats.py Circlet Hood_2 … (beginnings of names). Helmets are in People_Helmets.py.
All of it fits the skull that human-like heads share, with room for hair: see `hair` in Parts.json ('keep', or 'hide' if hair would poke through)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from People_Garments import *
from People_Hair import Head, locks, HO, face, BASE

RX, RY, CY = .0775, .0985, -.012 # the skull seen from above, where hats sit
SK = Clay(); [SK.egg(*a, frame='head') for a in (((0, -.012, .138), (.0765, .098, .086)), ((0, -.006, .098), (.0705, .062, .055), .02), ((0, .030, .148), (.0615, .0625, .056), .03))]; SK.egg((0, .02, .06), (.060, .068, .075), .03, frame='head'); SK.cone((0, -.03, 1.45), (0, -.012, 1.60), .062, .056, .03)
L = lambda P: P - HO
def turned(prof, mat_, n=36, wob=None, name='hat', ang=50, cy=CY, squash=1.):
    """A shape around the skull. prof: (distance from the skull sideways, height above the chin); -9 closes it in the middle. wob(phi, i, x) moves the points."""
    V = []; ring = []; run = [0]; m = len(prof)
    for i, (r, z) in enumerate(prof):
        a = np.arange(n) / n * math.tau
        if r < -5: P = np.array([[0, cy, z]])
        else: P = np.stack([(RX + r) * np.sin(a), cy + (RY + r) * squash * np.cos(a), np.full(n, z)], 1)
        if wob: P = wob(a if len(P) > 1 else np.zeros(1), i, P)
        if i: run.append(run[-1] + math.hypot(max(r, -RX) - max(prof[i - 1][0], -RX), z - prof[i - 1][1]))
        ring.append(list(range(len(V), len(V) + len(P))) if len(P) > 1 else [len(V)] * n); V += list(P + HO)
    F, U = [], []
    for i in range(m - 1):
        for j in range(n):
            k = (j + 1) % n; q = [(ring[i][j], j, i), (ring[i][k], j + 1, i), (ring[i + 1][k], j + 1, i + 1), (ring[i + 1][j], j, i + 1)]; f = []
            for x in q:
                if all(x[0] != y[0] for y in f): f.append(x)
            if len(f) > 2: F.append([x[0] for x in f][::-1]); U += [(x[1] / n * math.tau * .10, run[x[2]]) for x in f][::-1]
    o = new(name, V, F, mat_, U); act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT'); return soften(o, ang)
def band(z, h, out, mat_, n=36, thick=.003, wob=None, tilt=0.): f = lambda a, i, P: (P + np.stack([0 * a, 0 * a, tilt * np.cos(a)], 1)) if not wob else wob(a, i, P + np.stack([0 * a, 0 * a, tilt * np.cos(a)], 1)); return turned([(out, z), (out + thick, z + h * .1), (out + thick * 1.15, z + h * .5), (out + thick, z + h * .9), (out, z + h)], mat_, n, f, 'band')
def ring_pts(z, out, n=40, tilt=0.): a = np.arange(n) / n * math.tau; P = np.stack([(RX + out) * np.sin(a), CY + (RY + out) * np.cos(a), z + tilt * np.cos(a)], 1) + HO; N = np.stack([np.sin(a), np.cos(a), 0 * a], 1); return P, N
def gem(p, n, r=.008, mat_='Glass@accent', metal='Gold'):
    o = [lathe([(r * 1.25, -.001), (r * 1.3, r * .3), (r * 1.05, r * .55)], 10, mat=metal, name='setting'), lathe([(r * 1.1, r * .2), (r, r * .6), (r * .55, r * .95), (0, r * 1.02)], 8, mat=mat_, name='gem', angle=20)]; M_ = Matrix.Translation(p) @ Vector((0, 0, 1)).rotation_difference(Vector(n)).to_matrix().to_4x4(); [q.data.transform(M_) for q in o]; return o
def leaf(p, d, n, l=.030, w=.013, mat_='Moss', bend=.25):
    """A leaf from p along d, its upper side towards n."""
    p, d, n = [np.array(x, float) for x in (p, d, n)]; d /= np.linalg.norm(d); n = n - d * (n @ d); n /= np.linalg.norm(n); s = np.cross(d, n); V = []; 
    for t, k in ((0, .12), (.25, .8), (.5, 1.), (.78, .62), (1, .03)): c = p + d * l * t + n * (bend * l * math.sin(t * 2.6)); V += [c - s * w * k / 2 + n * w * .16 * k, c, c + s * w * k / 2 + n * w * .16 * k]
    F = [t for j in range(4) for a in (0, 1) for q in [(j * 3 + a, j * 3 + a + 1, j * 3 + a + 4, j * 3 + a + 3)] for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))]; o = build('leaf', np.array(V), np.array(F), mat_)
    if o.data.polygons[3].normal @ Vector(n) < 0: o.data.flip_normals()
    b = copy(o); b.data.flip_normals(); put(b, co(b) - n * .0006); return grain_uv(join([o, b]))
def ship_hat(name, objs, hair='keep', W=None, **k): o = join(objs, 'Hat'); skin(o, rigid='head') if W is None else skin(o, W=W(co(o)), soften_=2); ship(name, [o], budget=1800, floor=.42, reach=.06, head=True); note(name, hair=hair, hides=[], **k)
def noisy(a, amp, seed=0, f=2.): return amp * noise(np.stack([np.sin(a) * f, np.cos(a) * f, 0 * a + seed], 1), seed)

def Circlet(n):
    if n == 1: P, N = ring_pts(.156, .019, 44, .004); o = [ribbon(P, N, .011, 'Gold', 'band', .0028, closed=True)]; f = P[0] + N[0] * .002; o += gem(f + [0, 0, .004], N[0], .0085); o += [q for s in (-1, 1) for q in gem(P[4 * s] + N[4 * s] * .002, N[4 * s], .0045)]; o.append(tube(curve([P[-3] + N[-3] * .003, f + [-.012, .002, .012], f + [0, .002, .022], f + [.012, .002, .012], P[3] + N[3] * .003], 4), .0017, 5, 'Gold', 'wire'))
    if n == 2:
        o = []; m = 90; P, N = ring_pts(.156, .020, m, .006); up = np.array([0, 0, 1.]); a = np.arange(m) / m * math.tau * 14
        for k in (0, 1): o.append(tube([list(q) for q in P + N * (np.cos(a + k * math.pi) * .0028)[:, None] + up * (np.sin(a + k * math.pi) * .0028)[:, None]], .0024, 5, 'Silver', 'twist', closed=True))
        f = P[0] + N[0] * .003; o += [leaf(f, (s * .9, 0, z), (0, 1, .1), l, .012, 'Silver', .1) for s in (-1, 1) for z, l in ((.35, .034), (1.1, .026))] + gem(f, N[0], .0065, 'Glass@accent', 'Silver')
    if n == 3:
        a = np.arange(48) / 48 * math.tau; pts = lambda a: np.maximum(0, 1 - np.abs(((a / math.tau * 8 + .5) % 1) - .5) * 2.6); f = lambda a, i, P: P + np.stack([0 * a, 0 * a, (i in (3, 4)) * pts(a) * .030 + .003 * np.cos(a)], 1); o = [turned([(.016, .143), (.019, .143), (.0195, .156), (.021, .166), (.018, .166), (.0165, .156), (.016, .143)], 'Gold', 48, f, 'crown', 35)]
        for i in range(8): P, N = ring_pts(.156, .0195, 8, .003); o += gem(P[i], N[i], .0062 if i % 2 else .0078, 'Glass@accent' if i % 2 == 0 else 'Glass')
        o.append(tube([list(q) for q in ring_pts(.1445, .019, 44, .003)[0]], .0022, 5, 'Gold', 'edge', closed=True))
    ship_hat(f'Circlet_{n}', o)
def Headband(n):
    if n == 1:
        w = lambda a, i, P: P + np.stack([.0012 * np.sin(a * 9 + i * 2) * np.sin(a), .0012 * np.sin(a * 9 + i * 2) * np.cos(a), .002 * np.sin(a * 5 + i)], 1); o = [turned([(.013, .137), (.0195, .139), (.0185, .145), (.021, .151), (.019, .157), (.020, .163), (.013, .166)], 'Cloth@trim', 40, w)]; b = HO + [0.012, CY - RY - .022, .150]; c = Clay(sym=False); c.egg(b, (.015, .011, .013), .01); k = low(surface(c, b - .03, b + .03, .004), 120); k.data.materials.append(mat('Cloth@trim')); o += [smart_uv(k)] + [cloth_tail([b + np.array([s * .035 * t + .01 * math.sin(3 * t + s), -.012 * math.sin(t * 3) + .02 * t * t, -l * t]) for t in np.linspace(0, 1, 7)], [.018 + .012 * t for t in np.linspace(0, 1, 7)], (0, -1, .1), 'Cloth@trim', s) for s, l in ((-1, .17), (1, .13))]
    if n == 2: P, N = ring_pts(.150, .018, 40, .004); o = [ribbon(P, N, .026, 'Leather', 'band', .0032, closed=True)] + [nail(tuple(P[i] + N[i] * .0035), tuple(N[i]), .0052, 'Brass') for i in range(-10, 11, 2)]
    if n == 3:
        m = 80; P, N = ring_pts(.152, .021, m, .004); a = np.arange(m) / m * math.tau * 11; o = [tube([list(q) for q in P + np.array([0, 0, 1.]) * (np.sin(a + k * math.tau / 3) * .0062)[:, None] + N * (np.sin(2 * (a + k * math.tau / 3)) * .0026)[:, None]], .0042, 5, m_, 'plait', closed=True) for k, m_ in enumerate(('Cloth@trim', 'Linen', 'Cloth@trim'))]
    ship_hat(f'Headband_{n}', o)
def LeafCrown(n):
    r = np.random.RandomState(n); P, N = ring_pts(.158, .020, 60, .004); P = P + np.array([0, 0, 1]) * noisy(np.arange(60) / 60 * math.tau, .004, n)[:, None]; o = [tube([list(q) for q in P], .0032, 5, 'BarkOak' if n != 1 else 'Gold', 'twig', closed=True)]; T = np.roll(P, -1, 0) - P; T /= np.linalg.norm(T, axis=1, keepdims=True); m_ = ('Gold', 'People_Leaves', 'People_Leaves')[n - 1]; k = (26, 34, 26)[n - 1]
    for i in range(k):
        j = int(i / k * 60); s = 1 if j < 30 else -1; d = -T[j] * s if n == 1 else T[j] * r.uniform(-1, 1); up = (1 if i % 2 else -1) * .55 if n == 1 else r.uniform(-.5, 1.1); o.append(leaf(P[j] + N[j] * .002, d * (1 if n == 1 else .8) + [0, 0, up] + N[j] * r.uniform(.1, .5), N[j] + [0, 0, .4], (.032, .038, .030)[n - 1] * r.uniform(.85, 1.15), (.012, .022, .013)[n - 1], m_))
    if n == 2: o += [lathe([(0, .006), (.0055, .003), (.006, -.002), (0, -.007)], 7, at=tuple(P[j] + N[j] * .007 + [0, 0, -.004]), mat='Glaze@accent', name='berry') for j in (3, 5, 18, 31, 33, 47, 57)]
    if n == 3: # flowers
        for j in range(0, 60, 6): c = P[j] + N[j] * .008; o += [leaf(c, np.cross(N[j], [0, 0, 1]) * math.cos(a) + np.array([0, 0, 1]) * math.sin(a) + N[j] * .4, N[j], .013, .010, 'Cloth@accent' if j % 12 else 'Linen', .15) for a in np.linspace(0, math.tau, 5, endpoint=False)]; o.append(nail(tuple(c), tuple(N[j]), .0042, 'Gold'))
        o = [decimate(join(o), 2600)]
    ship_hat(f'LeafCrown_{n}', o)
def make_leaves(): # a small green picture for wreaths
    from People_Heads import save
    S = 256; y, x = np.mgrid[0:S, 0:S] / S; p = np.stack([x.ravel() * 6, y.ravel() * 6, 0 * x.ravel()], 1); f = fbm(p, 4, 3, .5, (6, 6, 6)).reshape(S, S); v = np.abs(np.sin(x * math.tau * 10 + y * math.tau * 4)) ** 8; C = np.stack([.20 + .10 * f, .34 + .12 * f, .11 + .05 * f], 2) * (1 + .15 * v[..., None]); save('People_Leaves', 'Color', np.clip(C, 0, 1)); save('People_Leaves', 'Normal', np.ones((8, 8, 3)) * [.5, .5, 1.], True); save('People_Leaves', 'ORM', np.ones((8, 8, 3)) * [1, .6, 0], True); json.dump({'meters': .12}, open(os.path.join(ASSETS, 'Materials', 'People_Leaves', 'material.json'), 'w'))
def crease(k, amp, seed): return lambda a, i, P: P
def WizardHat(n):
    bend = [(0, 0), (0, .01), (.004, .015), (.010, .005), (.022, -.02), (.045, -.06), (.080, -.09)]; H_ = (.36, .30, .42)[n - 1]; wide = (.105, .085, .070)[n - 1]; lean = (( .055, -.115), (-.10, -.05), (.0, -.03))[n - 1]; m_ = ('Wool@hat', 'Cloth@hat', 'Velvet@hat')[n - 1]
    prof = [(.020, .150), (.030, .1485), (wide * .6, .147), (wide, .144), (wide + .004, .147), (wide, .150), (wide * .6, .154), (.032, .160), (.026, .172)] + [(.026 - (RX + .026) * (t ** (1.05 if n != 2 else .85)) * .985, .172 + H_ * t) for t in np.linspace(.10, 1, 10)]
    def w(a, i, P):
        q = P.copy(); d = np.stack([np.sin(a), np.cos(a), 0 * a], 1); t = np.clip((P[:, 2] - .172) / H_, 0, 1)
        if 2 <= i <= 6: q[:, 2] += (.020 * np.sin(a * 2 + 1.1 * n) + .012 * np.sin(a * 3 + n) - .012) * ((i in (3, 4, 5)) * .6 + .4) + noisy(a, .006, n)
        k = np.sin(t * (17, 13, 9)[n - 1] + .8 * np.sin(a + n)) * (.007, .010, .003)[n - 1] * np.sin(np.minimum(t * 1.3, 1) * math.pi) + noisy(a, .006, n + 3, 1.6) * (t > 0) * (1 - t); q += d * k[:, None]; q[:, 0] += lean[0] * t ** 2 * (1 + .6 * t); q[:, 1] += lean[1] * t ** 2 * (1 + .6 * t); q[:, 2] -= (.09, .10, .0)[n - 1] * np.maximum(t - .5, 0) ** 1.4 * 2; return q
    o = [turned(prof, m_, 40, w, 'hat', 60)]; b = band(.160, (.024, .034, .020)[n - 1], .0285, ('Leather', 'Cloth@hatTrim', 'Gold')[n - 1]); o.append(b); P, N = ring_pts(.172, .032, 40)
    if n == 1: o += buckle(P[3] + N[3] * .001, N[3], .028, .030, 'Brass', side=N[13])
    if n == 2: k = tree_distance(Piece(*arrays(o[0]), arrays(o[0])[0])); o += [patch_on(o[0], HO + [.05, .11, .235], .022, .024, 'Canvas'), patch_on(o[0], HO + [-.055, .06, .27], .018, .018, 'Wool@accent')]
    if n == 3: o += [star for i in range(5) for star in gem(P[i * 8] + N[i * 8] * .002, N[i * 8], .0055, 'Glass@accent', 'Gold')]; o.append(tube([list(q) for q in hat_edge(o[0], 4, 40)], .0028, 5, 'Gold', 'edge', closed=True))
    ship_hat(f'WizardHat_{n}', o)
def hat_edge(o, i, n): return co(o)[i * n:(i + 1) * n]
def patch_on(o, p, w, h, mat_):
    """A patch that lies on a hat near p."""
    V, T = arrays(o); b = BVHTree.FromPolygons(V.tolist(), T.tolist()); q, nn, _, _ = b.find_nearest(Vector(p)); u = Vector((0, 0, 1)).cross(nn).normalized(); v = nn.cross(u); R_ = []
    for j in np.linspace(-1, 1, 4):
        for i in np.linspace(-1, 1, 4): c = q + u * (i * w) + v * (j * h); r, m_, _, _ = b.find_nearest(c); R_.append(list(r + m_ * .0022))
    F = [t for j in range(3) for i in range(3) for f in [(j * 4 + i, j * 4 + i + 1, j * 4 + i + 5, j * 4 + i + 4)] for t in ((f[0], f[1], f[2]), (f[0], f[2], f[3]))]; k = build('patch', np.array(R_), np.array(F), mat_)
    if k.data.polygons[8].normal @ nn < 0: k.data.flip_normals()
    return grain_uv(rim(k, .003, .01))
def TallHat(n):
    H_ = (.150, .165, .185)[n - 1]; top = (.018, .000, .034)[n - 1]; wide = (.058, .072, .055)[n - 1]; prof = [(.018, .152), (.030, .150), (wide * .8, .150), (wide + .002, .153), (wide, .157), (wide * .7, .158), (.028, .160), (.0235, .168)] + [(.023 + (top - .023) * t ** (1.4 if n == 3 else 1) - .006 * math.sin(t * math.pi) * (n != 1), .168 + H_ * t) for t in (.15, .35, .55, .75, .92)] + [(top + .001, .168 + H_), (top - .005, .172 + H_), (top - .03, .169 + H_), (-9, .167 + H_)]
    def w(a, i, P):
        t = np.clip((P[:, 2] - .168) / H_, 0, 1); q = P.copy(); d = np.stack([np.sin(a), np.cos(a), 0 * a], 1); q += d * ((.0015, .004, .010)[n - 1] * np.sin(t * 14 + 2 * np.sin(a + n)) * (t > 0))[:, None]; q[:, 2] += (np.abs(np.sin(a)) ** 3 * (.018, .006, .010)[n - 1]) * (2 <= i <= 5) + noisy(a, .004, n); q[:, 0] += (0, .006, .035)[n - 1] * t ** 1.5; q[:, 1] += (0, -.012, -.02)[n - 1] * t; return q
    o = [turned(prof, ('Velvet@hat', 'Wool@hat', 'Leather')[n - 1], 36, w, 'hat', 50), band(.163, (.026, .032, .022)[n - 1], .0262, ('Cloth@hatTrim', 'LeatherDark', 'Cloth@hatTrim')[n - 1])]; P, N = ring_pts(.179, .030, 40)
    if n == 2: o += buckle(P[0] + N[0] * .001, N[0], .036, .040, 'Brass')
    if n == 3: o += [plume(P[33] + N[33] * .002, (-.5, -.55, 1.), .17, 'Feathers@accent'), patch_on(o[0], HO + [.05, .1, .27], .02, .024, 'Canvas')]
    ship_hat(f'TallHat_{n}', o)
def plume(p, d, l, mat_='Feathers@accent', w=.035, bend=-.35):
    p, d = np.array(p, float), np.array(d, float); d /= np.linalg.norm(d); n = np.cross(d, [0, 1., .2]); n /= np.linalg.norm(n); s = np.cross(d, n); V = []; k = 9
    for i in range(k): t = i / (k - 1); c = p + d * l * t + s * bend * l * t * t; h = w / 2 * np.interp(t, [0, .12, .3, .8, 1], [.05, .1, .9, .8, .05]); V += [c - s * h - n * h * .3, c, c + s * h - n * h * .3]
    F = [t for j in range(k - 1) for a in (0, 1) for q in [(j * 3 + a, j * 3 + a + 1, j * 3 + a + 4, j * 3 + a + 3)] for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))]; o = build('plume', np.array(V), np.array(F), mat_); b = copy(o); b.data.flip_normals(); put(b, co(b) - n * .0008); q = [b, o, tube([list(V[i * 3 + 1]) for i in range(k - 1)], [.0016] * (k - 1), 4, 'Bone', 'quill')]; [grain_uv(x, 'z') for x in q]; return join(q)
def Straw(n):
    wide = (.115, .095, .120)[n - 1]
    if n < 3: prof = [(.018, .150), (.035, .149), (wide * .7, .147), (wide, .143), (wide + .003, .146), (wide, .149), (wide * .7, .153), (.034, .157), (.0245, .164), (.024, .185), (.020, .210), (.004, .236), (-.03, .247), (-9, .249)]
    else: prof = [(.010, .160), (.06, .135), (wide, .107), (wide + .003, .110), (wide - .01, .118), (.075, .145), (.045, .175), (.012, .208), (-.02, .240), (-.05, .268), (-.068, .284), (-9, .292)]
    def w(a, i, P):
        q = P.copy(); d = np.stack([np.sin(a), np.cos(a), 0 * a], 1); q += d * (.0016 * (-1) ** i + (noisy(a, .004, i) if n == 2 else noisy(a, .002, i)))[:, None]; e = (3 <= i <= 5) if n < 3 else (2 <= i <= 4); q[:, 2] += (.016 * np.sin(a * 2 + n) + .010 * np.cos(a)) * (2 <= i <= 6) * (n < 3) + noisy(a, .003, 9)
        if e: q += d * (noise(np.stack([a * 9, 0 * a, 0 * a], 1), n) * (.010 if n == 2 else .004))[:, None]
        return q
    o = [turned(prof, 'Straw', 44, w, 'hat', 30)]
    r = np.random.RandomState(n); edge = hat_edge(o[0], 4 if n < 3 else 3, 44)
    for i in range(0, 44, (4, 2, 6)[n - 1]): e = edge[i]; d = e - HO - [0, CY, e[2] - HO[2]]; d /= np.linalg.norm(d); o.append(tube([list(e - d * .01), list(e + d * r.uniform(.006, .022) + [r.uniform(-.008, .008), r.uniform(-.008, .008), r.uniform(-.006, .004)])], [.0011, .0005], 3, 'Straw', 'stalk', caps=False))
    if n == 1: o.append(band(.163, .024, .0262, 'Cloth@hatTrim')); P, N = ring_pts(.172, .03, 40); o += [cloth_tail([P[17] + N[17] * .004 + np.array([.012 * s * t, -.05 * t - .01, -.05 * t]) for t in np.linspace(0, 1, 5)], [.018] * 5, (0, -.4, 1), 'Cloth@hatTrim', s) for s in (-1, 1)]
    if n == 2: o += [tube([list(q) for q in ring_pts(.168, .027, 40)[0]], .0035, 5, 'Rope', 'cord', closed=True), patch_on(o[0], HO + [.05, .06, .225], .02, .018, 'Canvas')]
    if n == 3: o += [tube(curve([HO + [s * .080, .0, .125], HO + [s * .072, .02, .06], HO + [s * .035, .06, -.012], HO + [0, .072, -.022]], 5), .0022, 4, 'Leather', 'cord') for s in (-1, 1)]
    ship_hat(f'Straw_{n}', o)
def FlatCap(n):
    if n == 1: prof = [(.017, .148), (.0205, .148), (.0215, .160), (.021, .166), (.034, .176), (.048, .190), (.046, .204), (.026, .224), (-.02, .236), (-9, .240)]
    if n == 2: prof = [(.017, .150), (.0205, .150), (.021, .165), (.030, .176), (.034, .190), (.024, .212), (-.01, .234), (-9, .241)]
    if n == 3: prof = [(.017, .147), (.0205, .147), (.0215, .163), (.030, .172), (.058, .182), (.070, .196), (.060, .212), (.02, .231), (-9, .240)]
    def w(a, i, P): q = P.copy(); k = i >= 4; d = np.stack([np.sin(a), np.cos(a), 0 * a], 1); q += d * (k * .0045 * np.sin(a * 13 + 2 * np.sin(a * 2)) * (i < len(prof) - 2))[:, None]; q[:, 2] += k * ((-.030 * np.sin(a) if n == 1 else .016 * np.cos(a) if n == 2 else -.022 * np.sin(a) - .014 * np.cos(a)) * (.6 + .4 * (i < 7)) + noisy(a, .005, i)); q[:, 0] += k * (.010 if n != 2 else 0); return q
    o = [turned(prof, ('Wool@hat', 'Cloth@hat', 'Velvet@hat')[n - 1], 40, w, 'hat', 70)]
    if n == 2: # a small peak
        a = np.linspace(-1.05, 1.05, 13); rows = [np.stack([(RX + .021 + e) * np.sin(a), CY + (RY + .021 + e * 1.2 * np.cos(a * .9)) * np.cos(a), .155 - e * .35 + 0 * a], 1) + HO for e in (0, .02, .036)]; V = np.concatenate(rows); F = np.array([t for i in range(2) for j in range(12) for f in [(i * 13 + j, i * 13 + j + 1, (i + 1) * 13 + j + 1, (i + 1) * 13 + j)] for t in ((f[0], f[1], f[2]), (f[0], f[2], f[3]))]); p = build('peak', V, F, 'Cloth@hat'); p.data.flip_normals() if p.data.polygons[8].normal.z < 0 else None; o.append(grain_uv(rim(p, .004, .1))); o.append(nail(tuple(HO + [0, CY, .233]), (0, 0, 1), .009, 'Cloth@hat'))
    if n == 3: P, N = ring_pts(.158, .022, 40); o += [plume(P[35] + N[35] * .004, (-.35, -.9, .55), .20, 'Feathers@accent', .040, -.30)] + gem(P[35] + N[35] * .003, N[35], .008); o.append(band(.147, .015, .0212, 'Cloth@hatTrim', thick=.002))
    ship_hat(f'FlatCap_{n}', o)
def sk(out): return lambda P: SK(P) - out
def on_head(F, clips, tris, m_, thick=.004, depth=.03, h=.005, lo=(-.16, -.20, 1.38), hi=(.16, .17, 1.90), name='cloth', eps=.003): return shell(F, (lo, hi), clips, h, tris, m_, name, thick, depth, eps=eps)
def Cap(n):
    if n == 1: # a linen coif, tied below the chin
        F = lambda P: SK(P) - .0225 - .0012 * np.sin(np.arctan2(L(P)[:, 0], L(P)[:, 1]) * 22) * smooth(L(P)[:, 2], .15, .2) - .002 * fbm(P * 30, 2, 1); edge = lambda R: L(R)[:, 2] - np.interp(np.degrees(np.arctan2(np.abs(L(R)[:, 0]), L(R)[:, 1] + .01)), [0, 40, 70, 95, 130, 180], [.168, .160, .090, .050, .035, .028]); o = [on_head(F, [edge], 1100, 'Linen')]; o.append(shell(lambda P: F(P) - .002, ((-.16, -.20, 1.38), (.16, .17, 1.90)), [edge, lambda R: .010 - edge(R)], .005, 260, 'Linen', 'edge', .002, .01)); o += [cloth_tail(curve([HO + [s * .078, .030, .070], HO + [s * .062, .055, .02], HO + [s * .02, .072, -.022]], 3), [.009] * 7, (s, .3, 0), 'Linen', s, .002) for s in (-1, 1)]; hr = 'hide'
    if n == 2: # round, of fur
        F = lambda P: SK(P) - .026 - .010 * smooth(L(P)[:, 2], .175, .155) - .005 * fbm(P * [45, 45, 26], 3, 2); edge = lambda R: L(R)[:, 2] - .142 + .035 * smooth(-L(R)[:, 1], -.02, .08); o = [on_head(F, [edge, lambda R: .182 - L(R)[:, 2]], 700, 'FurBrown', .010), on_head(lambda P: SK(P) - .027 - .003 * np.abs(np.sin(np.arctan2(L(P)[:, 0], L(P)[:, 1] + .012) * 3)), [lambda R: L(R)[:, 2] - .170], 500, 'Wool@hat')]; P, N = ring_pts(.148, .034, 46); o.append(tufts(F, P + np.array([0, 0, 1]) * np.linspace(0, .02, 46)[:, None] * 0 + [0, 0, .008], (0, 0, -1.), .026, .024, 'FurBrown', .006, 3)); hr = 'keep'
    if n == 3: # a stocking cap that hangs to a side
        def w(a, i, P): t = max(0, (i - 5) / 9); q = P.copy(); d = np.stack([np.sin(a), np.cos(a), 0 * a], 1); q += d * (.0035 * np.sin(a * 11 + i) * (0 < t < 1) + .002 * (i in (2, 4)))[:, None]; c = np.array([.0, CY, 0]); f = np.array([.105 * t ** 1.6, -.075 * t ** 1.4, -.10 * max(0, t - .35) ** 1.3 * 2.3]); return q + f
        prof = [(.016, .140), (.022, .140), (.0255, .148), (.0225, .156), (.026, .164), (.024, .172)] + [(.024 - (RX + .012) * t ** 1.25, .172 + .150 * t) for t in (.12, .25, .4, .55, .7, .85, .96)] + [(-9, .325)]; o = [turned(prof, 'Wool@hat', 32, w, 'hat', 70)]; e = co(o[0])[-1]; c = Clay(sym=False); c.egg(e, .016, .01); c.fine = lambda P: .004 * noise(P * 160, 2); k = low(surface(c, e - .03, e + .03, .0045), 180); k.data.materials.append(mat('Wool@hatTrim')); o.append(smart_uv(k)); hr = 'keep'
    ship_hat(f'Cap_{n}', o, hr)
def Hood(n):
    dep = (.0, .012, .040)[n - 1]; c = Clay(); [c.ops.append(q) for q in SK.ops]; c.cone(HO + [0, -.05, .16], HO + [0, (-.12, -.19, -.115)[n - 1], (.185, .200, .19)[n - 1]], .062, (.028, .010, .035)[n - 1], .06); c.cone((0, -.03, 1.54), (0, -.02, 1.42), .085, .125, .05); c.cone((0, -.02, 1.455), (.17, -.02, 1.42), .072, .070, .05); c.egg(HO + [0, .055 + dep, .098], (.066, .055, .100), .03); B = body('M', feet=False); down = (1.405, 1.36, 1.38)[n - 1]
    F = lambda P: np.minimum(c(P), B(P) + .002) - .022 - .0035 * np.sin(np.arctan2(L(P)[:, 0], L(P)[:, 1] + .03) * 8 + 40 * L(P)[:, 2]) * smooth(-L(P)[:, 2], -.03, .06) - .0025 * fbm(P * 26, 2, n) - .002 * np.sin(L(P)[:, 1] * 160 + L(P)[:, 2] * 60) * smooth(np.abs(L(P)[:, 0]), .03, .07) * smooth(L(P)[:, 2], .02, .06); y0 = .060 + dep
    smoothf = lambda R: np.where(L(R)[:, 1] > .02, np.maximum((np.sqrt((L(R)[:, 0] / .064) ** 2 + ((L(R)[:, 2] - .090) / .098) ** 2) - 1) * .07, y0 - L(R)[:, 1]), 1.)
    bottom = lambda R: R[:, 2] - down - .02 * np.cos(np.arctan2(R[:, 0], R[:, 1]) * (2 if n != 2 else 6)) + .30 * np.maximum(np.abs(R[:, 0]) - .12, 0); box = ((-.30, -.26, 1.28), (.30, .24, 1.90)); m_ = ('Wool@hat', 'Wool@hat', 'Cloth@hat')[n - 1]; o = [shell(F, box, [smoothf, bottom], .0075, 1700, m_, 'hood', .005, .12)]; o.append(shell(lambda P: F(P) - .0025, box, [smoothf, bottom, lambda R: .016 - np.minimum(smoothf(R), bottom(R))], .0065, 520, 'Cloth@hatTrim' if n != 2 else 'Leather', 'border', .003, .012))
    if n != 2: p, nn = stud(lambda P: F(P) - .003, (0, .16, 1.445)); o += gem(p, nn, .011, 'Glass@accent', ('Silver', '', 'Gold')[n - 1])
    ship_hat(f'Hood_{n}', o, 'hide', W=lambda P: hood_weights(P))
def hood_weights(P): W = np.zeros((len(P), 17)); h = smooth(P[:, 2], 1.50, 1.60); c = smooth(-P[:, 2], -1.52, -1.45); W[:, 4] = h; W[:, 2] = c; W[:, 3] = np.maximum(0, 1 - h - c); return W / W.sum(1, keepdims=True)
def Scarf(n):
    if n == 1: # tied below the chin
        F = lambda P: SK(P) - .023 - .0022 * np.sin(L(P)[:, 1] * 210 + L(P)[:, 2] * 120) * smooth(np.abs(L(P)[:, 0]), .04, .07) - .002 * fbm(P * 26, 2, 3); edge = lambda R: np.where(L(R)[:, 1] > .0, np.maximum((np.sqrt((L(R)[:, 0] / .066) ** 2 + ((L(R)[:, 2] - .078) / .094) ** 2) - 1) * .07, .035 - L(R)[:, 1]), 1.); o = [on_head(F, [edge, lambda R: L(R)[:, 2] + .035 + .35 * np.maximum(L(R)[:, 1], -.05)], 1300, 'Cloth@hat')]; b = HO + [0, .070, -.032]; pts = [b]
        for s in (-1, 1): o += [cloth_tail([HO + [s * .056, .050, .012], HO + [s * .032, .074, -.014], b], [.045, .034, .020], (s * .3, 1, 0), 'Cloth@hat', s), cloth_tail([b + np.array([s * .035 * t, .008 + .02 * t, -.07 * t]) for t in np.linspace(0, 1, 5)], [.018, .03, .038, .036, .012], (0, 1, .1), 'Cloth@hat', 3 + s)]
        c = Clay(sym=False); c.egg(b + [0, .006, 0], (.013, .010, .012), .01); k = low(surface(c, b - .03, b + .03, .004), 100); k.data.materials.append(mat('Cloth@hat')); o.append(smart_uv(k))
    if n == 2: # around the hair, tied behind
        F = lambda P: SK(P) - .024 - .014 * smooth(-L(P)[:, 1], .02, .10) * smooth(L(P)[:, 2], .02, .12) - .0024 * np.sin(np.arctan2(L(P)[:, 2] - .11, L(P)[:, 1] + .13) * 26) - .002 * fbm(P * 24, 2, 5); edge = lambda R: L(R)[:, 2] - np.interp(L(R)[:, 1], [-.13, -.05, .02, .11], [.045, .085, .128, .150]); o = [on_head(F, [edge], 1100, 'Cloth@hat'), shell(lambda P: F(P) - .003, ((-.16, -.20, 1.38), (.16, .17, 1.90)), [edge, lambda R: .022 - edge(R)], .005, 320, 'Cloth@hatTrim', 'edge', .003, .01)]; b = HO + [0, -.148, .052]; o += [cloth_tail([b + np.array([s * .05 * t, .01 * math.sin(t * 3), -l * t]) for t in np.linspace(0, 1, 6)], [.016, .03, .036, .036, .03, .01], (0, -1, .1), 'Cloth@hatTrim', s) for s, l in ((-1, .13), (1, .10))]
    if n == 3: # wound around head and neck, for dry countries
        F = lambda P: SK(P) - .028 - .0065 * np.abs(np.sin((L(P)[:, 2] + .25 * L(P)[:, 0] * np.sign(np.sin(L(P)[:, 2] * 60)) + .10 * L(P)[:, 1]) * 95)) - .002 * fbm(P * 26, 2, 5); o = [on_head(F, [lambda R: L(R)[:, 2] - .142 + .5 * np.maximum(-L(R)[:, 1], 0)], 1300, 'Cloth@hat', eps=.002)]; c = Clay(); k = 1.; c.line([(0, .080, 1.485), (.060, .058, 1.500), (.092, .0, 1.522), (.074, -.066, 1.535), (0, -.095, 1.535)], [.028, .028, .026, .026, .028], .012, 5); G = lambda P: c(P) - .005 * np.sin((P[:, 2] + .05 * np.sin(np.arctan2(P[:, 0], P[:, 1]) * 2)) * 330) - .002 * fbm(P * 26, 2, 4); q = surface(G, (-.15, -.16, 1.42), (.15, .14, 1.60), .006); l = low(q, 700); bpy.data.objects.remove(q); l.data.materials.append(mat('Cloth@hat')); o.append(wrap_uv(l)); o.append(cloth_tail([(.07, .075, 1.49), (.095, .115, 1.42), (.10, .135, 1.33), (.098, .138, 1.24)], [.05, .075, .085, .08], (.2, 1, .1), 'Cloth@hat', 2))
    ship_hat(f'Scarf_{n}', o, 'hide', W=hood_weights)
def eye_slit(R, z=.106, h=.0065, w=.052, gap=.006): p = L(R); return np.where(p[:, 1] > .02, np.maximum(np.maximum(np.abs(p[:, 2] - z) - h * (1 - .45 * (np.abs(p[:, 0]) / w) ** 2), np.abs(p[:, 0]) - w), gap - np.abs(p[:, 0])), 1.)
KINDS = {f.__name__: (f, 3) for f in (Circlet, Headband, LeafCrown, WizardHat, TallHat, Straw, FlatCap, Cap, Hood, Scarf)}
def run(KINDS):
    import traceback
    for k, (f, n) in KINDS.items():
        for i in range(1, n + 1):
            if any(f'{k}_{i}'.startswith(a) for a in ARGS):
                reset(i * 7)
                try: f(i)
                except Exception: print('!!', k, i, traceback.format_exc()[-700:], flush=True)
if __name__ == '__main__':
    if 'leaves' in ARGS: reset(); make_leaves()
    run(KINDS)
