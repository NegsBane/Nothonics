"""People: hair and beards, as many flat locks that grow over the skull and fall. bl.sh People_Hair.py HairLong_1 Beard … (beginnings of names)
Hair sits on the skull that all human-like heads share; beards sit on a rather broad jaw. The locks are cards of the own material People_Hair, painted strands with clear gaps (`People_Hair.py paint` makes it): eight columns, thick ones first, the root on top.
What lies below them, and braids, is Hair@hair."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleFace import *
from PeopleBody import body

MID = np.array([0, -.008, .118])
_HL = np.array([(0, .1700), (20, .1710), (36, .1675), (50, .1520), (60, .1320), (70, .100), (78, .088), (84, .110), (96, .128), (108, .118), (120, .080), (135, .036), (155, .016), (180, .010)], float)
def line_z(th, lift=0.): return np.interp(np.abs(th), _HL[:, 0], _HL[:, 1]) + lift
class Head:
    """What hair grows on, and what it must not go through."""
    def __init__(s, F=False, back=.016):
        s.q = dict(BASE, F=F, jaw=.95 if F else 1.); s.c = face(s.q); s.c.fine = None; s.b = body('M', feet=False); s.back = back; s.behind = 1.
    def __call__(s, P):
        d = s.c(P); low_ = np.nonzero(P[:, 2] < 1.60)[0]
        if len(low_): d[low_] = np.minimum(d[low_], s.b(P[low_]) - s.back * smooth(-P[low_, 2], -1.52, -1.44))
        return d
    def grad(s, P, e=.003): return Clay.grad(s, P, e)
    def ray(s, th, el):
        """On the skull, th degrees from the front around the head, el: 0 at the hairline to 1 at the crown."""
        th = np.radians(np.asarray(th, float)); z0 = line_z(np.degrees(th)); a = np.stack([np.sin(th) * .078, np.cos(th) * .092, z0 - MID[2]], 1); a /= np.linalg.norm(a, axis=1, keepdims=True); c = np.array([0, -.40, 1.]); c /= np.linalg.norm(c); w = np.asarray(el, float)[:, None]; om = np.arccos(np.clip(a @ c, -1, 1))[:, None]; D = (np.sin((1 - w) * om) * a + np.sin(w * om) * c) / np.maximum(np.sin(om), 1e-6); P = HO + MID + D * .05
        for _ in range(30): P = P + D * np.clip(-s.c(P), -.01, .02)[:, None]
        return P
def grow(H, P, flow, length, n=9, off=.004, lift=.0, fall=0., stick=.6, wave=0., curl=0., seed=0, side=None, tuck=None):
    """Lines of hair from the points P: they run along the head with the flow, then fall. length and off may differ for each."""
    m = len(P); length = np.broadcast_to(np.asarray(length, float), (m,)); off = np.broadcast_to(np.asarray(off, float), (m,)); fall = np.broadcast_to(np.asarray(fall, float), (m,)); P = P + H.grad(P) * off[:, None] * .5; out = [P]; ph = np.random.RandomState(seed).uniform(0, 6.3, m); sub = 3
    v0 = None
    for i in range(1, n * sub):
        t = i / (n * sub - 1); G = H.grad(P); d = H(P); v = np.asarray(flow(P - HO, t), float); v = np.broadcast_to(v, (m, 3)).copy(); g = np.clip(fall * t * 1.6, 0, 1)[:, None]; v = v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-9); back_ = smooth(-P[:, 2], -1.60, -1.50) * smooth(np.abs(P[:, 0]), .035, .075) * H.behind; v = v * (1 - g) + np.stack([-np.sign(P[:, 0]) * .75 * back_, -1.1 * back_, 0 * back_ - 1.], 1) * g; near = smooth(-d, -.035, -.012)[:, None]; v = v - G * (v * G).sum(1)[:, None] * near
        if wave: s_ = np.cross(G, v); v = v + s_ * (wave * np.sin(ph + t * 11))[:, None]
        v /= np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-9)
        if v0 is not None: v = .55 * v0 + .45 * v; v /= np.linalg.norm(v, axis=1, keepdims=True)
        v0 = v; P = P + v * (length / (n * sub - 1))[:, None]; o_ = off * (.35 + .65 * float(smooth(np.array(t), 0., .22))) + lift * np.sin(np.pi * min(1, t * 1.15)); d = H(P); P = P + G * (np.maximum(o_ - d, 0) - stick * np.maximum(d - o_, 0) * (d < .03) * (1 - g[:, 0]))[:, None]
        out.append(P)
    out = np.stack(out, 1); out = out[:, np.unique(np.round(np.linspace(0, 1, n) ** 1.3 * (out.shape[1] - 1)).astype(int))] # closer points at the root, where hair bends most
    for _ in range(2): out[:, 1:-1] = (out[:, :-2] + out[:, 2:] + 2 * out[:, 1:-1]) / 4
    for j in range(1, out.shape[1]): d = H(out[:, j]); out[:, j] += H.grad(out[:, j]) * np.maximum(off * .8 - d, 0)[:, None]
    if curl:
        N = np.stack([H.grad(out[:, k]) for k in range(out.shape[1])], 1); T = np.gradient(out, axis=1); T /= np.maximum(np.linalg.norm(T, axis=2, keepdims=True), 1e-9); S = np.cross(N, T); a = ph[:, None] + np.arange(out.shape[1])[None] * 1.5; r = curl * np.linspace(.2, 1, out.shape[1])[None]; out = out + S * (np.sin(a) * r)[..., None] + N * ((np.cos(a) + 1) * r)[..., None]
    return out
CARD = 'People_Hair@hair'
def paint_hair():
    """The strands: eight columns of 128 x 1024 points, four thick, two loose, two thin ones."""
    from PlantKit import png; from People_Heads import save
    S = 1024; w = 128; C = np.full((S, S, 3), .62); A = np.zeros((S, S)); N = np.ones((S, S, 3)) * [.5, .5, 1.]; O = np.ones((S, S, 3)) * [1, .5, 0]; r = np.random.RandomState(7); t = np.arange(S) / (S - 1)
    for col in range(7):
        cnt = (96, 90, 84, 78, 44, 38, 20, 13)[col]; k = (4, 5, 3, 6, 4, 5, 3, 3)[col]; mids = w * (np.arange(k) + .5 + r.uniform(-.22, .22, k)) / k; order = np.linspace(0, 1, cnt)
        for i in range(cnt):
            x0 = r.uniform(5, w - 5); m = mids[np.argmin(abs(mids - x0))]; pull = r.uniform(.25, .85); x = x0 + (m - x0) * pull * smooth(t, .35, 1.) + (4.5 if col < 6 else 9) * np.sin(t * r.uniform(2, 6) + r.uniform(0, 6)) * smooth(t, 0, .3) + r.uniform(-7, 7) * t; edge = abs(m - x0) / (w / k); end = r.uniform(.66, 1.) if i % 3 else r.uniform(.45, .85); start = r.uniform(0, .045) if i % 4 else r.uniform(0, .16); fat = r.uniform(1.3, 2.7) * (1 if col < 6 else .8)
            half = fat * smooth(t, end, end - .30) ** .7 * (.55 + .45 * smooth(t, start, start + .05)); on = (t > start) & (t < end) & (half > .25); lum = (.42 + .50 * order[i]) * r.uniform(.86, 1.14); x = np.clip(x, 3, w - 4)
            for d in range(-3, 4):
                px = np.round(x).astype(int) + d; off = (px - x) / np.maximum(half, .3); hit = on & (np.abs(off) < 1.) & (px > 1) & (px < w - 2); y = np.nonzero(hit)[0]; X = px[y] + col * w; o = off[y]
                C[y, X] = (lum * (1 - .22 * o ** 2) * (1 + .05 * np.sin(t[y] * 30 + i)))[:, None] * np.array([1., .985, .96]); A[y, X] = 1; N[y, X] = np.stack([.5 + .30 * o, .5 + 0 * o, .5 + .5 * np.sqrt(1 - .36 * o ** 2)], 1); O[y, X, 0] = .55 + .45 * order[i]; O[y, X, 1] = .46 + .12 * r.uniform()
    def stroke(x, y, w0, lum): # a fine hair along points, thin at its end
        for j in np.linspace(0, 1, int(max(abs(x[-1] - x[0]), abs(y[-1] - y[0])) * 2) + 2):
            cx = np.interp(j, np.linspace(0, 1, len(x)), x); cy = np.interp(j, np.linspace(0, 1, len(y)), y); h = max(w0 * (1 - .75 * j), .55); X, Y = np.meshgrid(np.arange(int(cx - h), int(cx + h) + 2), np.arange(int(cy - h), int(cy + h) + 2)); ok = (np.hypot(X - cx, Y - cy) <= h) & (X >= 7 * w + 1) & (X < S - 1) & (Y >= 0) & (Y < S); C[Y[ok], X[ok]] = lum * np.array([1., .985, .96]); A[Y[ok], X[ok]] = 1; O[Y[ok], X[ok]] = [1, .6, 0]
    half = lambda t: np.interp(t, [0, .05, .16, .42, .75, 1], [.18, .46, .70, .74, .40, .04]); mid = lambda t: .16 - .10 * np.sin(t * 3.1) # a brow: from the nose (top) outwards, up is to the left
    for i in range(330): t = r.uniform(0, .97) ** 1.05; a = r.uniform(-1, 1); l = r.uniform(.07, .13) * (1 - .4 * t); lean = np.interp(t, [0, .25, 1], [.75, .30, .0]); e = min(1., t + l); at_ = lambda t_, a_: 7 * w + 64 + 60 * (a_ * half(t_) + mid(t_) - .06); x0, x1 = at_(t, a), at_(e, a * .8 - lean * .7 * (1 if a > -.6 else .2)); stroke([x0, (x0 + x1) / 2 + 2 * (x0 - x1) / 60, x1], [6 + 498 * t, 6 + 498 * (t + e) / 2, 6 + 498 * e], r.uniform(1.1, 1.7), r.uniform(.42, .72))
    for i in range(74): y = 518 + 498 * (i + r.uniform(-.3, .3)) / 74; l = r.uniform(70, 122) * np.interp(i / 74, [0, .15, 1], [.45, .8, 1]); d = r.uniform(4, 22); stroke([7 * w + 1, 7 * w + l * .55, 7 * w + l], [y, y - d * .3, y - d], 2.0, .5) # lashes: the lid is on the left, the outer corner on top
    A[512:1023, 7 * w + 1:7 * w + 9] = 1; C[512:1023, 7 * w + 1:7 * w + 9] = .45
    for c in range(8): # clear points take the color of their column, so that no pale edges appear
        q = slice(c * w, (c + 1) * w); a = A[:, q]; C[:, q][a < .5] = C[:, q][a > .5].mean(0)
    d = os.path.join(ASSETS, 'Materials', 'People_Hair'); os.makedirs(d, exist_ok=True); g = np.where(C < .0031308, C * 12.92, 1.055 * np.clip(C, 1e-9, 1) ** (1 / 2.4) - .055); png(os.path.join(d, 'Color.png'), np.concatenate([np.round(np.clip(g, 0, 1) * 63) * 4, A[..., None] * 255], 2).astype(np.uint8)); save('People_Hair', 'Normal', N[::-1], True); save('People_Hair', 'ORM', O[::-1], True)
    json.dump({'meters': 1, 'tintable': True, 'alphaTest': True, 'doubleSided': True}, open(os.path.join(d, 'material.json'), 'w'))
def locks(H, L, width, thick=.0045, back=False, tip=.12, root=.55, N=None, full=.35, roll=0., more=None, seed=0, kinds=None):
    """A lock along each line: `more` cards of strands (two for soft hair) that lie a little beside and over each other."""
    L = np.asarray(L, float); m, n = L.shape[:2]; more = (2 if m < 60 else 1) if more is None else more; q = np.random.RandomState(m * 7 + n + seed); width = np.broadcast_to(np.asarray(width, float), (m,)); t = np.linspace(0, 1, n); V = []; F = []; U = []; NN = []; sh = []
    for i in range(m):
        P0 = L[i]; T = np.gradient(P0, axis=0); T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9); G = H.grad(P0) if N is None else N(P0); G = G - (G * T).sum(1)[:, None] * T; G /= np.maximum(np.linalg.norm(G, axis=1, keepdims=True), 1e-9)
        for _ in range(3): G[1:-1] = (G[:-2] + G[2:] + 2 * G[1:-1]) / 4; G /= np.linalg.norm(G, axis=1, keepdims=True)
        S0 = np.cross(T, G)
        for c in range(more):
            a = roll * math.sin(i * 2.7 + c * 2) + (q.uniform(-.10, .10) if c else 0); g, S = G * math.cos(a) + S0 * math.sin(a), S0 * math.cos(a) - G * math.sin(a); w = width[i] * (.72 if c == 0 else .60) * np.interp(t, [0, .3, .7, 1], [max(root, .8), 1, .95, max(.45, tip)]); P = P0 + S * ((q.uniform(-.55, .55) * width[i] if c else 0) * np.interp(t, [0, .4, 1], [.5, .9, 1.15]))[:, None] + g * (thick * (.10 + .75 * c) * np.interp(t, [0, .25, 1], [.2, 1, .8]))[:, None]
            k = kinds[q.randint(len(kinds))] if kinds else (q.randint(4) if c == 0 else q.randint(1, 6)); u0 = (k + .02) / 8; du = .96 / 8; flip = q.randint(2); b = len(V); e = q.uniform(.92, 1.) if c == 0 else q.uniform(.86, 1.); tone = q.uniform(.88, 1.10)
            wide_ = ((-1, 0), (0, 1), (1, 0)) if c == 0 else ((-1, .5), (1, .5)); z = len(wide_)
            for j in range(n):
                for x, h in wide_: V.append(P[j] + S[j] * w[j] * x + g[j] * (h * w[j] * .20)); NN.append(g[j] + S[j] * x * .55); sh.append((.60 + .40 * smooth(np.array(t[j]), 0, .35)) * tone * (.94 + .06 * h) * (1 if c else .92))
            uv = lambda j, x: (u0 + du * ((1 - x) if flip else x), 1 - e * t[j])
            for j in range(n - 1):
                for x in range(z - 1): d_ = 1 / (z - 1); F.append((b + j * z + x, b + j * z + x + 1, b + j * z + x + z + 1, b + j * z + x + z)); U += [uv(j, x * d_), uv(j, x * d_ + d_), uv(j + 1, x * d_ + d_), uv(j + 1, x * d_)]
    o = new('locks', V, F, CARD, U); f = o.data.polygons[(len(F) // len(L)) // 2]
    if np.dot(np.array(f.normal), NN[f.vertices[0]] + NN[f.vertices[2]]) < 0: o.data.flip_normals()
    set_normals(o, np.array(NN)); paint(o, np.clip(np.array(sh), 0, 1.15)); return o
def finer(o, k=3.):
    """The strands of the shared material, smaller."""
    d = o.data.uv_layers.active.data; a = np.empty(len(d) * 2, np.float32); d.foreach_get('uv', a); d.foreach_set('uv', a * k); return o
def cap(H, lift=.0, thick=.0035, tris=300, seed=0, cut_=None, fine=1.):
    """Hair close to the skull, below the locks."""
    f = lambda P: H.c(P) - thick - .0016 * fine * np.sin(np.arctan2(P[:, 0], P[:, 1] - HO[1] + .03) * 60 + 3 * noise(P * 30, seed)); o = surface(f, HO + [-.10, -.13, -.03], HO + [.10, .12, .25], .005, 'cap')
    def keep(P): p = P - HO; th = np.degrees(np.arctan2(p[:, 0], p[:, 1] + .008)); d = (p[:, 2] - line_z(th, lift) - .0035 + .0025 * noise(p * 170, seed)) * .8; return np.minimum(d, cut_(p)) if cut_ else d
    o = trim_to(o, keep); l = low(o, tris, name='cap'); bpy.data.objects.remove(o); l.data.materials.append(mat('Hair@hair')); c = co(l); me = l.data; lay = me.uv_layers.new(name='UVMap').data; p = c - HO - MID
    for q in me.polygons: v = [me.loops[k].vertex_index for k in q.loop_indices]; a = np.arctan2(p[v, 0], p[v, 1] * .93 + p[v, 2] * .37); a = np.where(a - a[0] > math.pi, a - math.tau, np.where(a - a[0] < -math.pi, a + math.tau, a)); [setattr(lay[k], 'uv', (x * .24, z * 3)) for k, x, z in zip(q.loop_indices, a.tolist(), (-.09 * np.arccos(np.clip((p[v, 2] * .93 - p[v, 1] * .37) / np.linalg.norm(p[v], axis=1), -1, 1))).tolist())]
    paint(l, np.full(len(c), .56)); return l
def spread(ths, els, jitter=.0, seed=0): r = np.random.RandomState(seed); T, E_ = np.meshgrid(ths, els, indexing='ij'); T, E_ = T.ravel().astype(float), E_.ravel().astype(float); return T + r.uniform(-1, 1, len(T)) * jitter, np.clip(E_ + r.uniform(-1, 1, len(T)) * jitter * .006, .0, .98)
def hair_weights(P):
    """Hair moves with the head; what hangs below the neck stays more with the chest."""
    W = np.zeros((len(P), 17)); c = smooth(-P[:, 2], -1.53, -1.38) * .82; W[:, JOINTS.index('head')] = 1 - c; W[:, JOINTS.index('chest')] = c * .7; W[:, JOINTS.index('neck')] = c * .3; return W
def plait(way, r, turns, taper=.5, sides=6, name='braid', dirs=(0, 1, 0)):
    """Three strands around each other along a line."""
    C = np.array([list(v) for v in curve(way, 10)]); C = np.stack([np.interp(np.linspace(0, 1, int(turns * 7) + 2), np.linspace(0, 1, len(C)), C[:, i]) for i in range(3)], 1); n = len(C); sides = min(sides, 5); T = np.gradient(C, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); d = np.array(dirs, float); A = np.cross(T, d); A /= np.linalg.norm(A, axis=1, keepdims=True); B = np.cross(A, T); o = []; t = np.linspace(0, 1, n)
    for k in range(3): a = t * turns * math.tau + k * math.tau / 3; R = r * (1 - taper * t); o.append(tube([list(q) for q in C + A * (np.sin(a) * R * .85)[:, None] + B * (np.sin(2 * a) * R * .42)[:, None]], list(R * .78), sides, 'Hair@hair', name))
    j = join(o); V = co(j); Cn = nearest_line(V, C); out = V - C[Cn]; h = np.linalg.norm(out, axis=1) / np.maximum(r * (1 - taper * t[Cn]) * 1.5, 1e-6); paint(j, .45 + .6 * smooth(h, .35, 1.)); return finer(j)
def nearest_line(V, C): return np.argmin(((V[:, None] - C[None]) ** 2).sum(2), 1)
def tie(at_, r, axis=(0, 0, 1), material='Leather'): o = lathe([(r * .9, -.006), (r * 1.1, -.004), (r * 1.12, 0), (r * 1.1, .004), (r * .9, .006)], 9, mat=material, name='tie'); o.data.transform(Matrix.Translation(at_) @ Vector((0, 0, 1)).rotation_difference(Vector(axis)).to_matrix().to_4x4()); paint(o, np.ones(len(o.data.vertices))); return o
def tail(H, start, way, n, w, r, seed=0, tip=.12, curl=0., wave=.004):
    """A bundle of locks along a line: ponytails."""
    C = np.array([list(v) for v in curve(way, 4)]); k = len(C); t = np.linspace(0, 1, k); T = np.gradient(C, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); A = np.cross(T, [1., 0, 0]); A /= np.linalg.norm(A, axis=1, keepdims=True); B = np.cross(T, A); L = []; bulge = np.interp(t, [0, .25, .6, 1], [.35, 1, .95, .35]); q = np.random.RandomState(seed)
    for i in range(n): a = i / n * math.tau; g = q.uniform(-1, 1); L.append(C + (A * math.cos(a) + B * math.sin(a)) * (r * bulge)[:, None] + B * (np.sin(t * 7 + g * 3) * wave)[:, None] + T * (t * g * .02)[:, None])
    L = np.array(L); return locks(H, L, w, .0055, back=True, tip=tip, root=.5, N=lambda P: P - C[:len(P)] + 1e-6, full=.3)

def crown(H, n, l, off=.012, w=.026, k=9, seg=8, fall=.6, **a):
    """Locks from the highest point of the head to the back, where partings and rows leave it bare."""
    th = np.linspace(75, 285, k); return locks(H, grow(H, H.ray(th, np.full(k, .95)), lambda p, t: np.stack([p[:, 0] * 7, -.8 - .3 * t + 0 * p[:, 0], np.where(p[:, 1] < -.05, -1., -.2)], 1), l, seg, off, .001, fall=fall, seed=n + 5, **a), w, .004, tip=.3)
def ship_hair(name, objs, W=None):
    o = join(objs, 'Hair'); skin(o, W=(W or hair_weights)(co(o)), soften_=1); ship(name, [o], floor=.42, reach=.05, head=True, budget=2500)
DOWN = np.array([0, 0, -1.])
def flow_part(x0=0., side=.9, back=.25, crown=-.05):
    """Away from a parting at x0, down and a little to the back."""
    return lambda p, t: np.stack([np.where(p[:, 0] > x0, 1, -1) * side * (1 - .5 * t) * smooth(p[:, 1], crown - .05, crown + .03), np.full(len(p), -back), np.full(len(p), -1.)], 1)

def Short(n):
    H = Head(back=0.); R = np.random.RandomState(n)
    if n == 1: # combed back and to a side
        o = [cap(H)]; fl = lambda p, t: np.stack([.5 + 0 * p[:, 0] - 2.2 * np.maximum(-p[:, 0] - .02, 0) / .05, np.full(len(p), -1.1), np.where(p[:, 1] < .0, -1.3, -.25)], 1)
        for el, l, off, w, cnt in ((.02, .075, .005, .019, 15), (.22, .085, .0075, .020, 14), (.48, .085, .010, .022, 10)): th = np.linspace(-68, 68, cnt) + R.uniform(-3, 3, cnt); P = H.ray(th, np.full(cnt, el)); o.append(locks(H, grow(H, P, fl, l * R.uniform(.85, 1.15, cnt), 6, off, .001, seed=n), w))
        th, el = spread([70, 84, 98, 114, 130, 146, 163, 180, 197, 214, 230, 246, 262, 276, 290], [.05, .32, .62], 4, n); ok = ~((np.minimum(th, 360 - th) > 80) & (np.minimum(th, 360 - th) < 141) & (el < .12)); th, el = th[ok], el[ok]; a = np.minimum(th, 360 - th); o.append(locks(H, grow(H, H.ray(th, el), lambda p, t: np.stack([0 * p[:, 0], -.9 + 0 * p[:, 0], -1 + 0 * p[:, 0]], 1), np.interp(a, [70, 100, 130, 180], [.020, .026, .044, .050]) + .034 * el, 5, .0035 + .004 * el), .019)); o.append(crown(H, n, .085, .0095, .022, 8, 6, .1))
    if n == 2: # cropped, brushed forward
        o = [cap(H, thick=.0045, tris=700, fine=1.2)]; fl = lambda p, t: np.stack([.25 * np.sign(p[:, 0]), 1.0 - 1.4 * (p[:, 1] < -.03), np.where(p[:, 1] > .05, -.45, -.8)], 1); th, el = spread(np.arange(-180, 180, 24), [.12, .32, .52, .72, .92], 7, n); o.append(locks(H, grow(H, H.ray(th, el), fl, R.uniform(.026, .036, len(th)), 5, .0042 + .002 * el, .002, seed=2), .0165, tip=.2))
        th = np.linspace(-50, 50, 13); o.append(locks(H, grow(H, H.ray(th, np.full(13, .14)), lambda p, t: np.stack([.2 + 0 * p[:, 0], 1 + 0 * p[:, 0], -1.2 + 0 * p[:, 0]], 1), .030, 5, .006), .015, tip=.15))
    if n == 3: # tousled, with a fringe
        o = [cap(H, thick=.006)]; fl = lambda p, t: np.stack([.7 * np.sin(p[:, 1] * 60 + 2) + np.sign(p[:, 0]) * .4, np.where(p[:, 1] > -.02, .9, -.5), -.7 - 0 * p[:, 0]], 1)
        for el, l, off, cnt in ((.10, .042, .005, 15), (.34, .056, .008, 15), (.60, .062, .011, 12), (.86, .064, .013, 8)): th = np.linspace(-180, 180, cnt, endpoint=False) + R.uniform(-8, 8, cnt); o.append(locks(H, grow(H, H.ray(th, np.full(cnt, el)), fl, l * R.uniform(.8, 1.25, cnt), 6, off, .004, seed=n, wave=.25, stick=.7), .021, .005, roll=.18))
    ship_hair(f'HairShort_{n}', o)
def Long(n):
    H = Head(True); R = np.random.RandomState(20 + n); o = [cap(H)]; x0 = (0., -.026, .0)[n - 1]
    if n < 3:
        fl = flow_part(x0, 1.0 if n == 1 else .9, .35, -.06); wave = (.10, .42)[n - 1]
        for el, l, off, w, cnt in ((.04, .34, .005, .026, 15), (.30, .37, .008, .028, 14), (.62, .40, .011, .030, 12)):
            th = np.concatenate([np.linspace(62 if el < .2 else 40, 298 if el < .2 else 320, cnt)]) + R.uniform(-3, 3, cnt); o.append(locks(H, grow(H, H.ray(th, np.full(cnt, el)), fl, l * R.uniform(.88, 1.1, cnt), 10, off, .003, fall=.75, wave=wave, seed=n), w, .005, back=False, tip=.10, roll=.12))
        for s_ in (-1, 1): # the front locks from the parting, past the cheeks
            k = 7; y = np.linspace(.055, -.055, k); P = np.stack([x0 - s_ * .005 + 0 * y, y, 0 * y + .3], 1) + HO
            for _ in range(40): P[:, 2] -= np.clip(H.c(P), -.01, .02)
            fr = lambda p, t, s_=s_: np.stack([np.full(len(p), s_ * 1.5 * (1 - t)), -.55 * smooth(np.full(len(p), t), 0, .35) + .1, np.full(len(p), -1.)], 1); o.append(locks(H, grow(H, P, fr, np.linspace(.36, .42, k) * R.uniform(.92, 1.06, k), 10, .011 + .002 * R.uniform(-1, 1, k), .002, fall=.75, wave=wave, seed=n + s_), .030, .0065, tip=.10, roll=.1))
        o.append(crown(H, n, .38, .0125, .028, 9, 9, .75, wave=wave))
    else: # smooth, brushed back from the forehead, two thin braids meet behind
        fl = lambda p, t: np.stack([.15 * np.sign(p[:, 0]), np.full(len(p), -1.2 * (1 - t)), np.where(p[:, 1] > -.03, -.12, -1.)], 1)
        for el, l, off, cnt in ((.02, .42, .006, 13), (.30, .42, .010, 11), (.62, .42, .013, 9)): th = np.linspace(-74, 74, cnt) + R.uniform(-2, 2, cnt); o.append(locks(H, grow(H, H.ray(th, np.full(cnt, el)), fl, l * R.uniform(.92, 1.06, cnt), 10, off, .004, fall=.8, wave=.08, seed=n), .027, .0055, tip=.10))
        th, el = spread(np.linspace(86, 274, 13), [.06, .4], 3, n); o.append(locks(H, grow(H, H.ray(th, el), lambda p, t: np.stack([0 * p[:, 0], -.6 + 0 * p[:, 0], -1 + 0 * p[:, 0]], 1), .31, 10, .005 + .003 * el, fall=.8), .028, .006))
        for s_ in (-1, 1): Q = [np.array(q) * [s_, 1, 1] for q in ((.058, .058, .165), (.080, .015, .168), (.080, -.045, .158), (.045, -.108, .135), (.006, -.128, .105))]; Q = [q + HO for q in Q]; o.append(plait(Q, .0085, 7, .25, 5, dirs=(0, 0, 1)))
    ship_hair(f'HairLong_{n}', o)
def Bob(n):
    H = Head(True); R = np.random.RandomState(40 + n); o = [cap(H)]; x0 = (0., .028, -.02)[n - 1]; fl = flow_part(x0, 1., .12, -.09); ln = (.150, .135, .165)[n - 1]; wave = (.0, .15, .55)[n - 1]
    for el, l, off, cnt in ((.04, ln * .62, .006, 15), (.32, ln * .95, .011, 15), (.66, ln * 1.12, .016, 12)): th = np.linspace(58 if el < .2 else 34, 302 if el < .2 else 326, cnt) + R.uniform(-3, 3, cnt); o.append(locks(H, grow(H, H.ray(th, np.full(cnt, el)), fl, l * R.uniform(.95, 1.05, cnt), 8, off * .85, .003, fall=.55, wave=wave, seed=n, curl=.004 if n == 3 else 0), .029, .0065, tip=.45 if n < 3 else .2, roll=.08))
    k = 7; th = np.linspace(-44, 44, 11)
    if n != 3: o.append(locks(H, grow(H, H.ray(th, np.full(11, .40)), lambda p, t: np.stack([.25 * (n - 1) + .15 * np.sign(p[:, 0]), .8 + 0 * p[:, 0], -1 + 0 * p[:, 0]], 1), (.070 if n == 1 else .078) * R.uniform(.96, 1.04, 11), 7, .009, .004), .023, tip=.55)) # a fringe
    for s_ in (-1, 1): y = np.linspace(.050 if n == 3 else .02, -.06, k); P = np.stack([x0 + s_ * .003 + 0 * y, y, 0 * y + .3], 1) + HO; [P.__setitem__((slice(None), 2), P[:, 2] - np.clip(H.c(P), -.01, .02)) for _ in range(40)]; o.append(locks(H, grow(H, P, lambda p, t, s_=s_: np.stack([np.full(len(p), s_ * 1.6 * (1 - t)), np.full(len(p), -.10), np.full(len(p), -1.)], 1), ln * 1.32 * R.uniform(.96, 1.04, k), 9, .0135, .002, fall=.55, wave=wave, seed=n), .029, .0065, tip=.45 if n < 3 else .2))
    o.append(crown(H, n, ln * 1.05, .0145, .028, 9, 8, .5, wave=wave)); ship_hair(f'HairBob_{n}', o)
def swept(H, o, R, to, off=(.005, .008, .011), length=.17, w=.024, waves=.0, front=True):
    """All hair drawn towards a point behind or above: for buns, tails and braids."""
    to = np.array(to)
    def fl(p, t): v = to - p; return v / np.linalg.norm(v, axis=1, keepdims=True)
    for el, of, cnt in zip((.02, .30), off, (30, 22)):
        th = np.linspace(-180, 180, cnt, endpoint=False) + R.uniform(-2, 2, cnt); P = H.ray(th, np.full(cnt, el)); d = np.linalg.norm(P - HO - to, axis=1) * 1.12; o.append(locks(H, grow(H, P, fl, d, 7, of, .003, wave=waves), w, .0048, tip=.5, root=.7))
def Bun(n):
    H = Head(True, 0.); R = np.random.RandomState(60 + n); o = [cap(H)]; to = ((0, -.085, .200), (0, -.118, .095), (0, -.09, .19))[n - 1]; swept(H, o, R, to, waves=.12 if n == 2 else 0.); c = np.array(to) + ((0, -.018, .022), (0, -.020, -.004), (0, -.0, .0))[n - 1]
    def knob(c, r, turns, ax, k=9, seed=0): # locks wound around a ball
        L = []; ax = np.array(ax, float); ax /= np.linalg.norm(ax); u = np.cross(ax, [1, 0, .01]); u /= np.linalg.norm(u); v = np.cross(ax, u)
        for i in range(k): e = -1.15 + 2.3 * i / (k - 1); a = np.linspace(0, math.tau * turns, 13) + i * 1.9; b = e + .30 * np.sin(np.linspace(0, math.pi, 13)); L.append([HO + c + r * (np.cos(b_) * (u * np.cos(a_) + v * np.sin(a_)) + ax * np.sin(b_)) for a_, b_ in zip(a, b)])
        return locks(H, np.array(L), r * .62, .007, tip=.5, root=.5, N=lambda P: P - HO - c)
    if n < 3: core = Clay(sym=False); core.egg(HO + c, .029 if n == 1 else .033, .01); q = low(surface(core, HO + c - .05, HO + c + .05, .008), 90); q.data.materials.append(mat('Hair@hair')); finer(smart_uv(q)); paint(q, np.full(len(q.data.vertices), .5)); o += [q, knob(c, .033 if n == 1 else .036, .62, (0, -.5, 1) if n == 1 else (0, -1, .1))]
    else: # a braid laid around the crown
        a = np.linspace(0, math.tau, 26, endpoint=False); P = HO + np.stack([.080 * np.sin(a), -.012 + .097 * np.cos(a), .158 + .022 * np.cos(a)], 1); P = project(P, lambda q: H.c(q) - .013, 12, .02); P = np.concatenate([P, P[:2]]); o.append(decimate(plait([list(p) for p in P], .0115, 13, 0., 5, dirs=(0, 0, 1)), 1300))
    if n == 2: th = np.array([-52, 52, -58, 58.]); o.append(locks(H, grow(H, H.ray(th, np.full(4, .05)), lambda p, t: np.stack([.3 * np.sign(p[:, 0]), .15 + 0 * p[:, 0], -1 + 0 * p[:, 0]], 1), [.10, .09, .07, .075], 8, .005, .004, wave=.6), .009, .003, tip=.1)) # loose strands
    ship_hair(f'HairBun_{n}', o)
def Braids(n):
    H = Head(True); R = np.random.RandomState(80 + n); o = [cap(H)]
    if n == 1: # two in front of the shoulders
        fl = flow_part(0., 1.2, .10, -.12); cnt = 24
        for el, of in ((.03, .005), (.35, .008), (.70, .011)): th = np.linspace(-172, 172, cnt); P = H.ray(th, np.full(cnt, el)); S_ = np.sign(P[:, 0]); g = np.stack([S_ * .083, 0 * S_ - .015, 0 * S_ + .052], 1); d = np.linalg.norm(P - HO - g, axis=1) * 1.15; o.append(locks(H, grow(H, P, lambda p, t, g=g: (g - p) + np.stack([S_ * .06 * (1 - t), 0 * S_, 0 * S_], 1), d, 8, of, .004), .025, tip=.5))
        for s_ in (-1, 1): Q = [np.array(q) * [s_, 1, 1] + HO for q in ((.082, -.015, .058), (.092, -.004, .0), (.100, .035, -.075), (.098, .108, -.17), (.092, .132, -.27), (.090, .134, -.33))]; Q = away(H, Q, .030); o += [plait(Q, .0175, 6, .42), tie(Q[-1], .0085, Vector(Q[-1]) - Vector(Q[-2])), brush(H, Q, .012, .055)]
    if n == 2: # one heavy braid down the back
        swept(H, o, R, (0, -.112, .062), length=.2); Q = [np.array(q) + HO for q in ((0, -.108, .070), (0, -.122, .02), (0, -.132, -.06), (0, -.160, -.16), (0, -.165, -.27), (.01, -.150, -.38), (.015, -.145, -.45))]; Q = away(H, Q, .034); o += [plait(Q, .0235, 7, .45, 7, dirs=(1, 0, 0)), tie(Q[-1], .0105, Vector(Q[-1]) - Vector(Q[-2])), brush(H, Q, .015, .07)]
    if n == 3: # many thin ones, tied behind
        th, el = spread(np.linspace(-165, 165, 15), [.04, .42], 2, 3); L = grow(H, H.ray(th, el), lambda p, t: np.stack([.2 * np.sign(p[:, 0]) * (p[:, 1] > 0), -1.0 + 0 * p[:, 0], np.where(p[:, 1] < -.04, -1.3, -.15)], 1), .30 * R.uniform(.9, 1.12, len(th)), 9, .010, .002, fall=.8)
        for i in range(len(L)): o.append(plait([list(q) for q in L[i]], .0065, 9, .3, 4, dirs=(.1, 1, .2)))
        o = [o[0]] + [decimate(x, 90) for x in o[1:]]
    ship_hair(f'HairBraids_{n}', o)
def away(H, Q, r):
    """Moves a line out of the body."""
    P = np.array(Q, float)
    for _ in range(8): d = H(P); P = P + H.grad(P) * np.maximum(r - d, 0)[:, None] * .7
    return [list(p) for p in P]
def brush(H, Q, r, l): a, b = np.array(Q[-2]), np.array(Q[-1]); v = (b - a) / np.linalg.norm(b - a); L = np.array([[b + v * t * l + (np.array([math.cos(k), math.sin(k), 0]) * r * math.sin(min(1, t * 1.3) * 2.6)) for t in np.linspace(0, 1, 5)] for k in np.linspace(0, math.tau, 5, endpoint=False)]); return locks(H, L, r * 1.5, .003, back=True, tip=.1, N=lambda P: P - b - v * .5 * l)
def Curly(n):
    H = Head(back=.01); R = np.random.RandomState(100 + n); o = [cap(H, thick=.006)]; ln, cu, off = ((.060, .0085, .009), (.150, .0095, .012), (.045, .0070, .014))[n - 1]
    for el, cnt in ((.05, 17), (.30, 16), (.56, 13), (.84, 8)): th = np.linspace(-180, 180, cnt, endpoint=False) + R.uniform(-7, 7, cnt); 
    fl = lambda p, t: np.stack([p[:, 0] * 9 + .5 * np.sin(p[:, 1] * 70), p[:, 1] * 5 - .15, -.55 - .9 * t + 0 * p[:, 0]], 1); T, E_ = [], []
    for el, cnt in ((.05, 17), (.30, 16), (.56, 13), (.84, 8)): T += list(np.linspace(-180, 180, cnt, endpoint=False) + R.uniform(-7, 7, cnt)); E_ += [el] * cnt
    T, E_ = np.array(T), np.array(E_); front = (np.abs(T) < 48) & (E_ < .2); l = ln * R.uniform(.8, 1.2, len(T)) * np.where(front, .55 if n == 2 else .8, 1.); o.append(locks(H, grow(H, H.ray(T, E_), fl, l, 9, off + .012 * E_, .008, fall=.5 if n == 2 else .1, curl=cu, seed=n, stick=.2), .024 if n != 3 else .021, .0085, tip=.35, root=.7, roll=.5)); ship_hair(f'HairCurly_{n}', o)
def Ponytail(n):
    H = Head(True); R = np.random.RandomState(120 + n); o = [cap(H)]; to = np.array(((0, -.100, .165), (0, -.112, .070), (0, -.075, .215))[n - 1]); swept(H, o, R, to, waves=.15 if n == 2 else 0.)
    way = (((0, -.095, .165), (0, -.140, .175), (0, -.165, .120), (0, -.160, .02), (0, -.165, -.09), (.01, -.165, -.19)), ((0, -.108, .072), (0, -.130, .045), (.01, -.135, -.02), (.02, -.150, -.10), (.03, -.160, -.20), (.035, -.155, -.27)), ((0, -.072, .213), (0, -.100, .262), (0, -.165, .250), (0, -.195, .15), (0, -.185, .02), (0, -.180, -.10)))[n - 1]; Q = away(H, [np.array(q) + HO for q in way], .016)
    o += [tail(H, None, Q, 9 if n != 2 else 7, .032 if n != 2 else .026, .021 if n != 2 else .014, n, wave=(.004, .012, .006)[n - 1]), tie(np.array(Q[0]) * .6 + np.array(Q[1]) * .4, .0135 if n != 2 else .0115, Vector(Q[1]) - Vector(Q[0]))]
    if n != 3: th = np.array([-50, 50, -40, 43.]); o.append(locks(H, grow(H, H.ray(th, np.full(4, .06)), lambda p, t: np.stack([.5 * np.sign(p[:, 0]), .5 - .6 * t + 0 * p[:, 0], -1 + 0 * p[:, 0]], 1), [.11, .10, .08, .075], 8, .006, .005, wave=.3), .011, .003, tip=.1))
    ship_hair(f'HairPonytail_{n}', o)
def Mohawk(n):
    H = Head(back=.01); R = np.random.RandomState(140 + n); wide = (.020, .024, .030)[n - 1]; o = [cap(H, tris=300, cut_=lambda p: wide - np.abs(p[:, 0]) + .003 * noise(p * 90, n))]; k = (15, 13, 14)[n - 1]; s = np.linspace(-.02, 1, k); y = .080 - .19 * s; L = []
    for i in range(k):
        for j, x in enumerate((-.6, 0, .6) if n != 2 else (-.35, .35)):
            a = .52 + 2.05 * s[i]; d = np.array([0, math.cos(a), math.sin(a) if a < 2.2 else math.sin(a)]); P = HO + np.array([0, -.012, .130]) + d * .05
            for _ in range(30): P = P + d * float(np.clip(-H.c(P[None])[0], -.01, .02))
            P = P + [x * wide, 0, -.002]; h = ((.070, .035, .115)[n - 1]) * (.75 + .5 * math.sin(min(1, .25 + s[i]) * math.pi) ** 1.) * R.uniform(.88, 1.1); lean = np.array([x * (.25 if n != 3 else .9) + R.uniform(-.12, .12), -.55 - (.4 if n == 3 else 0), .15]); q = [P]
            for t in np.linspace(0, 1, 7)[1:]: v = d * (1 - .5 * t) + lean * t + (np.array([.9 * np.sign(x + .01), -.3, -2.2]) * t ** 2 if n == 3 else 0); q.append(q[-1] + v / np.linalg.norm(v) * h / 6)
            L.append(q)
    o.append(locks(H, np.array(L), .021 if n != 2 else .019, .006, back=True, tip=.10, root=.8, N=lambda P: np.repeat(np.sign(P[:1, :1] - 0.0001) * np.array([[1., .15, 0]]), len(P), 0), full=.3))
    if n == 3: o.append(tail(H, None, away(H, [HO + np.array(q) for q in ((0, -.10, .10), (0, -.13, .06), (0, -.14, -.03), (0, -.16, -.13))], .014), 6, .024, .013, 5))
    ship_hair(f'HairMohawk_{n}', o)
def Wild(n):
    H = Head(back=.012); R = np.random.RandomState(160 + n); o = [cap(H, thick=.007)]; ln = (.095, .200, .130)[n - 1]; T, E_ = [], []
    for el, cnt in ((.05, 18), (.30, 16), (.58, 12), (.86, 7)): T += list(np.linspace(-180, 180, cnt, endpoint=False) + R.uniform(-9, 9, cnt)); E_ += [el] * cnt
    T, E_ = np.array(T), np.array(E_); front = (np.abs(T) < 55) & (E_ < .45); up = (1.0, .15, .5)[n - 1]
    fl = lambda p, t: np.stack([p[:, 0] * 11 + .6 * np.sin(p[:, 1] * 80 + 9 * p[:, 2]), p[:, 1] * 9 - .5, up * (1 - t) - .8 * t - .25 + 0 * p[:, 0]], 1); l = ln * R.uniform(.7, 1.3, len(T)) * np.where(front, .6, 1.); o.append(locks(H, grow(H, H.ray(T, E_), fl, l, 9, .007 + .010 * E_, .024 if n != 2 else .012, fall=.25 if n != 2 else .6, wave=.7, seed=n, stick=.12), .024, .0065, back=True, tip=.06, roll=.7)); ship_hair(f'HairWild_{n}', o)

# ---------------------------------------------------------------- beards
class Jaw(Head):
    def __init__(s): s.q = dict(BASE, jaw=1.10, chin=1.2, chinf=.004, flesh=1.2, wide=1.05); s.c = face(s.q); s.c.fine = None; s.b = body('M', feet=False); s.back = .026; s.behind = 0.
def jaw_points(H, ths, zs):
    """On the lower face: th from the middle to the side in degrees, z above the chin."""
    th = np.radians(np.asarray(ths, float)); z = np.asarray(zs, float); D = np.stack([np.sin(th), np.cos(th), 0 * th], 1); P = HO + np.stack([0 * z, 0 * z + .015, z], 1) + D * .02
    for _ in range(30): P = P + D * np.clip(-H.c(P), -.01, .02)[:, None]
    return P
def beard_weights(P): W = np.zeros((len(P), 17)); c = smooth(-P[:, 2], -1.50, -1.36) * .6; W[:, JOINTS.index('head')] = 1 - c; W[:, JOINTS.index('chest')] = c; return W
def moustache(H, l=.045, w=.012, droop=0., k=4, off=.004, curl=0.):
    L = []
    for s_ in (-1, 1):
        for i in range(k): x = .003 + .0045 * i; P = jaw_points(H, [s_ * 6 * (i + .3)], [.0640 - .0012 * i]); L.append(grow(H, P, lambda p, t, s_=s_: np.array([[s_ * 1.4, 0, -.75 - droop * t + curl * smooth(np.array(t), .55, 1.) * 3.2]]), l * (1 - .08 * i), 8, off + .0008 * i, .003, stick=.5)[0])
    return locks(H, np.array(L), w, .0050, tip=.10, root=.5, full=.3)
def beard_shell(H, top, thick, tris=420, low_z=-.03):
    """Close hair on the jaw: top(th) is its upper border."""
    f = lambda P: H.c(P) - thick - .0014 * np.sin(P[:, 0] * 900 + 6 * noise(P * 45, 3)); o = surface(f, HO + [-.10, -.05, -.05], HO + [.10, .14, .13], .0045, 'shell')
    def keep(P): p = P - HO; th = np.degrees(np.arctan2(np.abs(p[:, 0]), p[:, 1] - .015)); lip = np.hypot(p[:, 0] / .030, (p[:, 2] - .0475) / .0155) - 1; return np.minimum.reduce([top(th) - p[:, 2] + .003 * noise(p * 150, 4), lip * .02 + 9 * (p[:, 1] < .06), p[:, 2] - low_z - .35 * np.maximum(.06 - p[:, 1], 0), p[:, 1] + .004])
    o = trim_to(o, keep); l = low(o, tris, name='shell'); bpy.data.objects.remove(o); l.data.materials.append(mat('Hair@hair')); finer(wrap_uv(l, .08)); paint(l, np.full(len(l.data.vertices), .62)); return l
def Beard(kind, n):
    H = Jaw(); R = np.random.RandomState(200 + n); fl = lambda p, t: np.stack([p[:, 0] * 3 * (1 - t), .35 * (1 - t) + 0 * p[:, 0], -1 + 0 * p[:, 0]], 1); side = lambda th: np.interp(th, [0, 14, 30, 48, 66, 90], [.030, .034, .052, .060, .075, .105])
    def rows(ths, zs, l, w, off, n_=8, fall=.6, curl=0., wave=.15, tip=.1): th = np.concatenate([np.asarray(ths)] * len(zs)); z = np.concatenate([np.full(len(ths), z_) + .55 * np.maximum(np.abs(ths) - 22, 0) * .0011 for z_ in zs]); lz = np.concatenate([np.asarray(l) * (1 - .12 * i) if hasattr(l, '__len__') else np.full(len(ths), l * (1 - .12 * i)) for i in range(len(zs))]); return locks(H, grow(H, jaw_points(H, th, z), fl, lz * R.uniform(.9, 1.1, len(th)), n_, off, .004, fall=fall, wave=wave, curl=curl, seed=n), w, .006, tip=tip, roll=.15)
    if kind == 'Small':
        if n == 1: o = [beard_shell(H, side, .0045, 700), rows(np.linspace(-38, 38, 11), [.022, .008], .030, .014, .005, 5), moustache(H, .034, .010)]                      # short all around
        if n == 2: o = [beard_shell(H, lambda th: np.where(th < 26, .032, -.05), .005, 160), rows(np.linspace(-20, 20, 7), [.024, .010], .055, .014, .006, 7), moustache(H, .046, .010, k=3, curl=.3)] # a goatee
        if n == 3: o = [moustache(H, .080, .015, droop=1.4, k=5, off=.005), rows([-6, 0, 6], [.030], .018, .008, .003, 4)]                                               # a hanging moustache
        if n == 4: o = [beard_shell(H, side, .0070, 620), rows(np.linspace(-60, 60, 15), [.026, .006], .042, .017, .0085, 6), moustache(H, .040, .013)]                    # thick and round
    if kind == 'Full':
        l = [(.15), (.24), (.12), (.30)][n - 1]; ths = np.linspace(-66, 66, 15); lens = l * np.interp(np.abs(ths), [0, 30, 66], [1, .82, .42]) if n != 3 else l * np.interp(np.abs(ths), [0, 30, 66], [1, .95, .6])
        o = [beard_shell(H, side, .008, 460), rows(ths, [.034, .018, .002], lens, .025, .011, 9, .75, .003 if n == 3 else 0., (.12, .30, .5, .10)[n - 1]), rows(np.linspace(-30, 30, 9), [.026], l * 1.08, .023, .018, 9, .75, .003 if n == 3 else 0., (.12, .30, .5, .10)[n - 1]), moustache(H, (.055, .085, .05, .09)[n - 1], .017, droop=(.2, 1.2, .2, 1.6)[n - 1], k=5, off=.008, curl=(0, 0, 0, 0)[n - 1])]
    if kind == 'Braided':
        o = [beard_shell(H, side, .008, 440), rows(np.linspace(-62, 62, 13), [.030, .010], .055 if n != 2 else .09, .022, .011, 6), moustache(H, .070, .016, droop=1., k=5, off=.008)]
        def br(x, y0, l, r, t=5): Q = away(H, [HO + np.array(q) for q in ((x * .8, .088, -.004), (x, .108, -.035), (x * 1.1, .118, -.035 - l * .4), (x * 1.1, .122, -.035 - l * .75), (x * 1.05, .120, -.035 - l))], r + .012); return [plait(Q, r, t, .35), tie(Q[-1], r * .72, Vector(Q[-1]) - Vector(Q[-2]), 'Gold'), brush(H, Q, r * .7, .035)]
        o += {1: lambda: br(0, 0, .16, .019), 2: lambda: br(-.034, 0, .13, .0135) + br(.034, 0, .13, .0135), 3: lambda: br(0, 0, .20, .016, 7) + br(-.045, 0, .10, .010) + br(.045, 0, .10, .010), 4: lambda: br(-.026, 0, .19, .012, 7) + br(.026, 0, .19, .012, 7) + [x for s_ in (-1, 1) for x in side_ring(H, s_)]}[n]()
    ship_hair(f'Beard{kind}_{n}', o, beard_weights)
def side_ring(H, s_): Q = away(H, [HO + np.array(q) * [s_, 1, 1] for q in ((.030, .095, .046), (.044, .092, .020), (.050, .098, -.02), (.052, .108, -.06))], .010); return [plait(Q, .0065, 5, .2, 5), tie(Q[-1], .006, Vector(Q[-1]) - Vector(Q[-2]), 'Silver')]
KINDS = {**{'Hair' + f.__name__: (f, 3) for f in (Short, Long, Bob, Braids, Bun, Curly, Ponytail, Mohawk, Wild)}, **{'Beard' + k: ((lambda n, k=k: Beard(k, n)), 4) for k in ('Small', 'Full', 'Braided')}}
if __name__ == '__main__':
    if ARGS == ['paint']: reset(); paint_hair()
    for k, (f, n) in KINDS.items():
        for i in range(1, n + 1):
            if any(f'{k}_{i}'.startswith(a) for a in ARGS):
                try: reset(i); f(i)
                except Exception: import traceback; print('Error', k, i, traceback.format_exc()[-700:])
