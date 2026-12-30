"""Centaurs: bl.sh AnimalsCentaur.py [Centaur_1 …]. Nodes: body, Clothes.
Below, the horse of AnimalsHorses.py: its sculpture with a waist where the neck would begin (Shapes/centaur.npz), in the proportions of the sheet
centaur.webp, with the horse's picture. Above, a man of the pack People: his head, hair, beard, hands and clothes, from the waist up, on the bones of the
creature. So he looks like the other people of the game. No weapons."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsHorses import *

SIZE = .852 # of the horse; the man stands in the game's own size of people, a little taller
class Half(Steed):
    KIND = 'centaur'; ROW = dict(leg=.80 * SIZE, body=.21 * SIZE, chest=.85, length=1.18 * SIZE, skull=.10, muzzle=0., limb=.045 * SIZE, tail=.636, drop=-4., sinks=0., dock=.348 * SIZE)
    def __init__(s, tris): Steed.__init__(s, tris, 'centaur', 'bushy'); s.r = SIZE; s.at = Place(SIZE, np.array(Steed.MOVE) * SIZE)
EVEN = float(os.environ.get('EVEN', '.21')) # how evenly the triangles are spread over the horse
BELT = 1.005 # how high the belt of the People is, in meters: from here up he is a man
GARB = ('Armor', 'Vest', 'Tunic')
def lap(b, layers, waist, ring, seed=1):
    """A short skirt from the belt down that lies on the horse: closed all around, so that nobody looks between the man and the horse. ring(a): how far
    the clothes are from the middle of the waist at the angle a (0 in front). layers: dicts with mat, long (front, side, back), and off (how far from the horse),
    slits (angles; there the leather opens toward the hem), folds (how deep), color, trim (the color of the hem). Gives a function: how far out it is at (a, z)."""
    c = np.array((waist[0], waist[1])); prof = None
    def with_horse(P): # at the belt it goes with the man, and lower with the skin of the horse under it
        W = np.zeros((len(P), len(b.at))); lo = smooth(waist[2] - P[:, 2], .02, .12); W[:, b.id['n0.0']] = 1 - lo
        for i, x in enumerate(P): f = b.F[b.tree.find_nearest(Vector(x))[2]]; k = 1 / (np.linalg.norm(b.V[f] - x, axis=1) + 1e-4); W[i] += lo[i] * (b.W[f] * (k / k.sum())[:, None]).sum(0)
        return W
    for li, l in enumerate(layers):
        n, rows = l.get('n', 60), l.get('rows', 7); a = np.arange(n) / n * math.tau; sl = np.array(l.get('slits', ())); d2 = np.stack([np.sin(a), np.cos(a)], 1); r = ring(a) + .004 + .004 * li; f, s_, k = l['long']; co_ = np.cos(a); L = s_ + np.where(co_ > 0, (f - s_), (k - s_)) * co_ ** 2 * 1.
        if len(sl): near = np.abs((a[:, None] - sl[None] + math.pi) % math.tau - math.pi); cut_ = near.min(1)
        P = np.concatenate([c + d2 * r[:, None], np.full((n, 1), waist[2] + .035)], 1); G = [P.copy()]; P = P + (0, 0, -.035); P[:, :2] += d2 * .003; G.append(P.copy()); D = np.concatenate([d2 * .20, np.full((n, 1), -1.)], 1); D = unit(D); gap = l['off']
        for i in range(rows):
            Q = P + D * (L / rows)[:, None]
            for turn_ in range(3):
                h = [b.tree.find_nearest(Vector(x)) for x in Q]; X = np.array([tuple(x[0]) for x in h]); N = np.array([tuple(x[1]) for x in h]); s = ((Q - X) * N).sum(1); on = s < gap; Q = np.where(on[:, None], Q + N * (gap - s)[:, None], Q); Q = Q * .5 + (np.roll(Q, 1, 0) + np.roll(Q, -1, 0)) * .25
            step = Q - P; ln = np.linalg.norm(step, axis=1, keepdims=True); Q = P + step / np.maximum(ln, 1e-6) * np.maximum(ln, (L / rows)[:, None]); h = [b.tree.find_nearest(Vector(x)) for x in Q]; X = np.array([tuple(x[0]) for x in h]); N = np.array([tuple(x[1]) for x in h]); s = ((Q - X) * N).sum(1); Q = Q + N * np.maximum(gap - s, 0)[:, None]
            on = (s < gap + .012)[:, None]; want = np.concatenate([d2 * .20, np.full((n, 1), -1.)], 1); t = want + np.concatenate([d2 * .6, np.zeros((n, 1))], 1); t = t - N * np.minimum((t * N).sum(1, keepdims=True), 0); D = unit(np.where(on, t, want)); P = Q; G.append(P.copy())
        G = np.array(G); m = len(G); t = np.linspace(0, 1, m)[:, None]
        if l.get('folds'): w = l['folds'] * np.sin(a * 11 + seed + .7 * np.sin(a * 3)) ; G[..., :2] += d2[None] * (np.maximum(w, -.2 * l['folds'])[None] * t ** 1.3)[..., None]
        if prof is None or li == len(layers) - 1: prof = (a, G.copy())
        if l.get('under'): # the edge of a shirt looks out below
            u = l['under']; Y = G[-1] - unit(np.cross(np.roll(G[-1], -1, 0) - np.roll(G[-1], 1, 0), G[-1] - G[-2])) * 0; dn = unit(G[-1] - G[-2]); nr = unit(np.cross(np.roll(G[-1], -1, 0) - np.roll(G[-1], 1, 0), dn)); nr *= np.sign((nr[:, :2] * d2).sum(1) + nr[:, 2] * .5)[:, None]; X = np.concatenate([G[-1] - nr * .009 - dn * .02, G[-1] - nr * .008 + dn * u['more'] * .55, G[-1] - nr * .010 + dn * u['more'], G[-1] - nr * .016 + dn * u['more'] * .6]); F = np.array([f_ for i in range(3) for j in range(n) for j2 in [(j + 1) % n] for f_ in ((i * n + j, (i + 1) * n + j, (i + 1) * n + j2), (i * n + j, (i + 1) * n + j2, i * n + j2))]); fn = np.cross(X[F[:, 1]] - X[F[:, 0]], X[F[:, 2]] - X[F[:, 0]]); F = F if (fn[:n * 2] * (X[F[:n * 2, 0]] - (*c, X[F[:n * 2, 0]][:, 2].mean()))).sum() > 0 else F[:, ::-1]; W = with_horse(X); b.bit(X, F, u['mat'], None, np.concatenate([np.tile(np.array(u['color']) * q_, (n, 1)) for q_ in (.4, 1., .85, .4)]), np.stack([np.tile(np.arange(n) / n * 3, 4), np.repeat((0, .06, .1, .14), n)], 1), None, 'Clothes', W, ao=False)
        T = l.get('thick', .006); down = unit(G[-1] - G[-2]); nr = unit(np.cross(np.roll(G[-1], -1, 0) - np.roll(G[-1], 1, 0), down)); nr *= np.sign((nr[:, :2] * d2).sum(1) + nr[:, 2] * .5)[:, None]; G = np.concatenate([G, [G[-1] - nr * T], [G[-1] - nr * T - down * .03]]); M = len(G)
        if len(sl): # the leather opens a little toward the hem and stands up beside the slit
            q = 1 - smooth(cut_, .0, .16); G[1:m, :, :2] += d2[None] * (.007 * q[None] * t[1:])[..., None]
        V = G.reshape(-1, 3); col = np.array(l.get('color', (1., 1., 1.))); C = np.tile(col, (M * n, 1)).reshape(M, n, 3); C[m - 1:] *= .55; C[m - 2] *= .88; tr = l.get('trim')
        if tr is not None: C[m - 1:] = np.array(tr) * .8; C[m - 2] = np.array(tr)
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(ring(a)[:, None] * d2, axis=0), axis=1))]); F = []; f_uv = 2.2
        def quad(i, j):
            j2 = (j + 1) % n; q = [i * n + j, (i + 1) * n + j, (i + 1) * n + j2, i * n + j2]; return [(q[0], q[1], q[2]), (q[0], q[2], q[3])]
        F = np.array([f_ for i in range(M - 1) for j in range(n) for f_ in quad(i, j)]); fn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); mid = V[F].mean(1); o = np.concatenate([mid[:, :2] - c, np.zeros((len(mid), 1))], 1); top = F.min(1) < (m - 1) * n
        if (fn[top] * o[top]).sum() < 0: F = F[:, ::-1]
        U = np.stack([np.tile(a * .22, M), np.repeat(-np.arange(M) * float(L.mean()) / rows, n)], 1) * f_uv # one seam at the back would show: the picture goes around a whole number of times
        U[:, 0] = np.tile(np.arange(n) / n * round(math.tau * .22 * f_uv * 2) / 2, M); W = with_horse(V)
        # the last quads around go back to 0 in the picture: they get points of their own
        e = (F % n == 0).any(1) & (F % n == n - 1).any(1); add_ = {}; Vx, Ux, Cx, Wx = [V], [U], [C.reshape(-1, 3)], [W]; k_ = len(V)
        for q in np.where(e)[0]:
            for i in range(3):
                g = int(F[q, i])
                if g % n == 0:
                    if g not in add_: add_[g] = k_; k_ += 1; Vx.append(V[g:g + 1]); u = U[g:g + 1].copy(); u[0, 0] = round(math.tau * .22 * f_uv * 2) / 2; Ux.append(u); Cx.append(C.reshape(-1, 3)[g:g + 1]); Wx.append(W[g:g + 1])
                    F[q, i] = add_[g]
        V = np.concatenate(Vx); fn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); N = np.stack([np.bincount(F.ravel(), np.repeat(fn[:, j], 3), len(V)) for j in range(3)], 1)
        for g, k in add_.items(): N[g] += N[k]; N[k] = N[g]
        b.bit(V, F, l['mat'], None, np.concatenate(Cx), np.concatenate(Ux), unit(N), 'Clothes', np.concatenate(Wx), ao=False)
        if len(sl): # a dark seam where one piece of leather lies over the next, with its edge
            for x in sl:
                j = int(round(x / math.tau * n)) % n; A = G[1:m, j]; o3 = np.concatenate([d2[j], [0]]); si = np.array((o3[1], -o3[0], 0)); w = np.interp(np.linspace(0, 1, m - 1), [0, 1], [.0015, l.get('open', .012)]); X = np.concatenate([A + o3 * .0035 + si * w[:, None], A + o3 * .0035 - si * w[:, None]]); k = m - 1; F = np.array([f_ for i in range(k - 1) for f_ in ((i, i + 1, k + i + 1), (i, k + i + 1, k + i))]); fn = np.cross(X[F[:, 1]] - X[F[:, 0]], X[F[:, 2]] - X[F[:, 0]]); F = F if (fn @ o3).sum() > 0 else F[:, ::-1]; W = with_horse(X); b.bit(X, F, l['mat'], None, np.array(l.get('color', (1., 1., 1.))) * .22, X[:, [0, 2]] * 2, np.tile(unit(o3 + (0, 0, .2)), (len(X), 1)), 'Clothes', W, ao=False)
    a, G = prof
    def out(P):
        t = np.arctan2(P[:, 0] - c[0], P[:, 1] - c[1]) % math.tau; j = np.round(t / math.tau * len(a)).astype(int) % len(a); R_ = np.linalg.norm(G[..., :2] - c, axis=2); return np.array([np.interp(-z, -G[:, i, 2], R_[:, i]) - R_[1, i] for z, i in zip(P[:, 2], j)])
    return out
def person(b, pieces, big=1.075, waist=(0, .555, 1.285), out=20., bent=24., keep={}, slots={}, colors={}, skirt=()):
    """Pieces of People, posed (arms: how far out, elbows: how far bent, degrees), on the bones of the neck and the head."""
    n = [b.id[f'n0.{i}'] for i in range(3)] + [b.id['head0']]; zs = [b.at[i][2] for i in n]
    around = []; hangs = [] # the points of the clothes at the belt; what hangs from the belt over the skirt
    for name in pieces:
        j, get = R.read_glb(os.path.join(ASSETS, 'Models', 'People', name + '.glb')); sk = j['skins'][0]; J = sk['joints']; up = {c: i for i, q in enumerate(j['nodes']) for c in q.get('children', [])}; ibm = get(sk['inverseBindMatrices']).reshape(-1, 4, 4).transpose(0, 2, 1); G = {}
        def world(i):
            if i in G: return G[i]
            q = j['nodes'][i]; M = np.eye(4); M[:3, 3] = q.get('translation', (0, 0, 0)); nm = q.get('name', ''); sd = -1 if nm.endswith('.l') else 1
            if nm.startswith('shoulder'): M[:3, :3] = spin((0, 0, sd * out)) @ spin((8, 0, 0))
            if nm.startswith('elbow'): M[:3, :3] = spin((bent, 0, -sd * out * .35))
            G[i] = (world(up[i]) if i in up else np.eye(4)) @ M; return G[i]
        S_ = np.stack([world(i) @ m for i, m in zip(J, ibm)])
        for nd in j['nodes']:
            if 'mesh' not in nd: continue
            for p in j['meshes'][nd['mesh']]['primitives']:
                a = p['attributes']; V = get(a['POSITION']).astype(float); N = get(a['NORMAL']).astype(float); rest = V[:, 1].copy(); w = get(a['WEIGHTS_0']).astype(float); w /= np.maximum(w.sum(1, keepdims=True), 1e-9); jo = get(a['JOINTS_0']).astype(int); T = np.einsum('ni,nijk->njk', w, S_[jo]); V = np.einsum('nij,nj->ni', T[:, :3, :3], V) + T[:, :3, 3]; N = unit(np.einsum('nij,nj->ni', T[:, :3, :3], N)); z = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1); V, N = z(V), z(N); F = get(p['indices']).reshape(-1, 3).astype(int); uv = get(a['TEXCOORD_0']).astype(float); uv = np.stack([uv[:, 0], 1 - uv[:, 1]], 1); C = get(a['COLOR_0'])[:, :3].astype(float); mat_ = j['materials'][p['material']]['name']; m0, _, slot = mat_.partition('@')
                low = V[F].min(1)[:, 2] if name.startswith(('Body',)) else V[F].max(1)[:, 2]; F = F[low > (BELT - .02 if name.startswith('Body') else BELT + .045 if skirt and name.startswith(GARB) and nd['name'] != 'Belt' else 0)]
                if skirt and name.startswith('Armor') and nd['name'] != 'Belt': F = F[V[F][:, :, 2].min(1) > BELT - .030] # without its strips of leather
                if not len(F) or (name.startswith('Bracers') and m0 == 'LeatherDark'): continue # the laces would stand off
                want = keep.get(nd['name'], keep.get(name.split('_')[0].rstrip('MF'), 1.)) if nd['name'] in ('Brows', 'Eyes') else keep.get(name.split('_')[0].rstrip('MF'), 1.); cards = m0 == 'People_Hair'
                if cards and want < 1: # whole locks fall away, not parts of them
                    lab = np.arange(len(V))
                    while True:
                        m = lab[F].min(1); l2 = lab.copy(); np.minimum.at(l2, F.ravel(), np.repeat(m, 3))
                        if (l2 == lab).all(): break
                        lab = l2
                    q = np.random.RandomState(3); u = np.unique(lab[F]); gone = set(u[q.rand(len(u)) > want]); F = F[[lab[f[0]] not in gone for f in F]]
                elif want < 1 and len(F) > 60:
                    o = new('part', V, F.tolist(), mat_, uv[F.ravel()]); at = o.data.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); at.data.foreach_set('color', np.concatenate([C, np.ones((len(C), 1))], 1).astype(np.float32).ravel()); modify(o, 'WELD', merge_threshold=.0002); modify(o, 'DECIMATE', ratio=want, use_collapse_triangulate=True); me = o.data; me.calc_loop_triangles(); L = np.array([t.loops[:] for t in me.loop_triangles]); vi = np.array([l.vertex_index for l in me.loops]); lu = np.array([tuple(q.uv) for q in me.uv_layers.active.data]); cc = np.array([tuple(q.color)[:3] for q in me.color_attributes['Color'].data]); P0 = co(o); t0 = BVHTree.FromPolygons([Vector(x) for x in V], [tuple(f) for f in F.tolist()]); i = L.ravel(); V2 = P0[vi[i]]; near = [t0.find_nearest(Vector(x)) for x in P0]; nv = []
                    for x, h in zip(P0, near): f = F[h[2]]; k = 1 / (np.linalg.norm(V[f] - x, axis=1) + 1e-5); nv.append(unit((N[f] * k[:, None]).sum(0)))
                    N, C, uv, V, F = np.array(nv)[vi[i]], cc[vi[i]], lu[i], V2, np.arange(len(i)).reshape(-1, 3); bpy.data.objects.remove(o)
                new_ = slots.get(mat_, {'hair': m0 + '@mane', 'skin': m0 + '@skin', 'eyes': m0 + '@eyes'}.get(slot, m0)); C = C * np.array(colors.get(mat_, (1., 1., 1.))); sleeve = m0 in ('Linen', 'Cloth', 'Wool') and name.startswith(GARB); tight = smooth(np.abs(V[:, 0]), .15, .19) * (.007 if name.startswith('Armor') else 0.) + (.006 * (1 - smooth(np.abs(V[:, 0]), .20, .26)) * smooth(rest, 1.10, 1.14) if m0 == 'Linen' and name.startswith('Vest') else 0.) + (.009 * smooth(np.abs(V[:, 0]), .22, .26) * (1 - smooth(rest, 1.27, 1.30)) if any(q.startswith('Bracers') for q in pieces) else 0.) if sleeve else 0. # the shirt stays under the leather
                P = (V + N * (.011 if name.startswith('Bracers') else 0.) - N * np.reshape(tight, (-1, 1)) - (0, 0, BELT)) * big + waist
                if skirt and name.startswith(GARB) and nd['name'] != 'Belt': # what hangs below the belt gives way to the skirt
                    P[:, 2] = np.maximum(P[:, 2], waist[2] - .012)
                W = np.zeros((len(P), len(b.at))); t = np.interp(P[:, 2], zs, [0, 1, 2, 3]); i = np.minimum(t.astype(int), 2); f = t - i; arm = name.startswith(('Hands', 'Bracers')) | (np.abs(V[:, 0]) > .20); r = np.arange(len(P)); t = np.where(arm, 1.4, t); i = np.minimum(t.astype(int), 2); f = t - i; W[r, np.array(n)[i]] = 1 - f; W[r, np.array(n)[i + 1]] += f
                if name.startswith(('Head', 'Hair', 'Beard')): h = smooth(P[:, 2], b.at[n[3]][2] - .075, b.at[n[3]][2] + .01)[:, None]; W *= 1 - h; W[:, n[3]] += h[:, 0]
                low = smooth(waist[2] - P[:, 2], .02, .16)[:, None]; W *= 1 - low; W[:, 0] += low[:, 0]
                if nd['name'] == 'Belt': around.append(P[(P[:, 2] < waist[2] + .085) & (P[:, 2] > waist[2] + .005)])
                b.bit(P, F, new_, None, C, uv, N, 'Clothes' if name.startswith(('Armor', 'Vest', 'Tunic', 'Bracers', 'Shoulder', 'Belt', 'Pouches')) else 'body', W, ao=False)
                if nd['name'] == 'Belt' or name.startswith('Pouches'): hangs.append(b.bits[-1])
    if skirt:
        q = np.concatenate(around) - waist; t = np.arctan2(q[:, 0], q[:, 1]) % math.tau; r = np.linalg.norm(q[:, :2], axis=1); n = 48; R_ = np.array([(lambda s: np.percentile(s, 25) if len(s) else 0)(r[np.abs((t - x + math.pi) % math.tau - math.pi) < .16]) for x in np.arange(n) / n * math.tau]); R_[R_ == 0] = R_[R_ > 0].mean(); R_ = (R_ * 2 + np.roll(R_, 1) + np.roll(R_, -1)) / 4
        out = lap(b, skirt, waist, lambda a: np.interp(np.asarray(a) / math.tau * n, np.arange(n + 1), np.append(R_, R_[0])))
        for o in hangs:
            P = o['V']; k = out(np.minimum(P, (9, 9, waist[2]))) * (P[:, 2] < waist[2]); d = unit(np.concatenate([P[:, :2] - np.array(waist[:2]), np.zeros((len(P), 1))], 1)); o['V'] = P + d * (k + .010 * smooth(waist[2] - P[:, 2], 0, .03))[:, None]
def centaur(name, seed=1, pieces=(), warp=None, hue=None, socks=(), feather=0., dapple=0., tail=1., bush=1., tris=7600, keep={}, slots={}, colors={}, **k):
    S = Half(tris); b = S.b; b.steed = S; b.pt = S.pt; m = S.pt; X = b.hoofy; k_ = SIZE; q = np.random.RandomState(seed)
    def guide(b):
        b.ball('body', m(0, .6486, .55), np.array((.24, .36, .36)) * k_, .1); b.ball('body', m(0, .942, .576), np.array((.25, .36, .33)) * k_, .1); t = b.p('t0.0'); b.cone('t0.0', t + (0, .05, .02), .05, b.p('t0.1'), .03, .05); b.ball('body', m(0, .47, .66), (.18, .18, .16), .1); b.cone('n0.0', m(0, .43, .78), .13, m(0, .43, .86), .12, .05)
        for e, top, el in (('Fr', m(150, .455, .56), m(150, .468, .40)), ('Br', m(140, 1.02, .58), m(148, 1.04, .42))):
            kn, f = b.p(e + '.knee'), b.p(e + '.foot'); fet = np.array((X, *(m(148, .483 if e == 'Fr' else 1.12, .095)[1:]))); top[0] = el[0] = X; b.cone(e + '.hip', top, .095, el, .078, .05, mir=True); b.cone(e + '.hip', el, .078, kn, .047, .05, mir=True); b.cone(e + '.knee', kn, .047, fet + (0, 0, .03), .035, .04, mir=True); b.cone(e + '.foot', fet - (0, 0, .035), .035, f, .043, .03, mir=True)
    feet = [(np.array((x, *m(0, u, v)[1:])), r, kk) for x in (X, -X) for u, v, r, kk in ((.47, .06, .13, .45), (.482, .24, .10, .25), (1.10, .06, .13, .45), (1.105, .265, .11, .25))]
    hang(b, 'centaur', S.at, tris, [(m(0, .75, .5), 2.5, EVEN), *feet], guide=guide); add(b, 'centaur', 'hooves', S.at, 'Horn', lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot', lambda P: np.array((.105, .088, .076)) * (.85 + .35 * smooth(P[:, 2], .0, .05))[:, None])
    V = b.V; b.V = V / SIZE; b.find(); f = Fur(b, 'horse', {}, Steed.SKIN); clean(f, .72); HorseBare.bare('horse'); c_ = b.V[b.F].mean(1); br = ((f.way == 'front') & (c_[:, 2] > .80)) | ((f.part == 'fore') & (c_[:, 2] > .78)) | ((f.part != 'hind') & (f.part != 'fore') & (c_[:, 1] > .25) & (f.way != 'under')) | ((f.part == 'hind') & (f.way != 'side') & (f.way != 'back') & (c_[:, 2] > .85)); f.part[br], f.way[br] = 'trunk', 'side'; f.way[(f.part == 'fore') & (f.way == 'front') & (c_[:, 2] > .62)] = 'side'; hip = (f.part == 'hind') & (c_[:, 2] > .74) & (f.way != 'back') & (np.abs(c_[:, 0]) > .07); f.way[hip] = 'side'; f.part[hip & (c_[:, 2] > .86)] = 'trunk'; q_ = ((f.part == 'tail') & (c_[:, 1] > -.66)) | ((f.part == 'trunk') & (f.way == 'top') & (c_[:, 1] < -.46)); f.part[q_], f.way[q_] = 'trunk', 'side';  f.lay(bake=False); q_ = f.layout['trunk side']; on_ = (f.part == 'trunk') & (f.way == 'side'); x, y = np.abs(b.V[b.F][..., 0]), b.V[b.F][..., 1]; b.UVs[..., 0] -= np.where(on_[:, None], (np.maximum(y - .30, 0) * 1.75 + np.maximum(.24 - x, 0) * smooth(y, .32, .50) * .9) * q_[2] / (q_[6] - q_[4]), 0.); b.V = V; b.find() # it lies where the horse's coat lies in the picture; around the breast it goes on, and back over the shoulder
    b.own_uv = lambda usual: np.where(np.array([str(x).startswith(Steed.SKIN) for x in b.fmat])[:, None, None], b.UVs, usual * 6.); b.hue = dict(coat=hue or (1., 1., 1.))
    if dapple: d = noise(b.V * 17 + 3, 5); b.color *= (1 - dapple * smooth(-d, -.25, .15) * smooth(b.V[:, 2], .60, .82))[:, None]
    for i, (sx, sy) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        if i in socks: top = .20 + .13 * ((i * 7 + seed) % 3) / 2; patch(b, lambda P: np.minimum.reduce([P[:, 0] * sx - .02, P[:, 1] * sy, top + .02 * noise(P * 30, 7) - P[:, 2]]), 'FurShort@light', .95)
    a = m(0, 1.094, .700); hang_tail(b, a, [a + np.array(q_) * k_ for q_ in ((0, -.080, -.045), (0, -.150, -.22), (0, -.165, -.22 - .42 * tail), (0, -.150, -.22 - .74 * tail))], 56, (.30 + .72 * tail) * k_, .078 * k_ * bush, seed + 60)
    if warp: bend(b, lambda P: warp(P / SIZE) * SIZE)
    person(b, pieces, keep=keep, slots=slots, colors=colors, **k)
    if name is None: return b
    b.write('Beasts/' + name)
SLOTS = {'Leather@belt': 'LeatherDark', 'LeatherDark@belt': 'LeatherDark', 'Cloth@main': 'Cloth', 'Cloth@trim': 'Cloth', 'Wool@main': 'Wool', 'Wool@trim': 'Wool'}
KEEP = dict(Head=.42, HandsOpen=.36, HairLong=.70, Pouches=.6, HairShort=.80, HairWild=.80, BeardFull=.55, BeardSmall=.55, BeardBraided=.45, Body=.5) # clothes keep all their triangles: with fewer their layers open
FLAP = dict(mat='Leather', long=(.235, .215, .175), off=.018, slits=(.0, .95, 2.1, math.tau - 2.1, math.tau - .95), color=(.80, .74, .70), trim=(.36, .32, .30))
heavy = lambda P: deeper(wider(legs(P, 1.16), 1.08), .030)
lean = lambda P: wider(legs(P, .93), .94)
MAKE = {
    'Centaur_1': dict(seed=1, pieces=('ArmorM_3', 'HeadM_3', 'HairLong_1', 'BeardSmall_1', 'HandsOpenM_1', 'Bracers_1', 'Pouches_1'), keep=KEEP, skirt=(dict(FLAP, under=dict(mat='Linen', more=.022, color=(.80, .74, .62))),), slots={**SLOTS, 'Cloth@main': 'Linen'}, colors={'Cloth@main': (.80, .74, .62)}), # as on the sheet: brown leather over a linen shirt
    'Centaur_2': dict(seed=2, warp=heavy, pieces=('VestM_2', 'HeadM_5', 'HairLong_3', 'BeardBraided_1', 'HandsOpenM_1', 'Bracers_1'), keep=KEEP, skirt=(dict(FLAP, long=(.29, .27, .20), slits=(0., 1.5, math.tau - 1.5), trim=(.25, .22, .20)),), slots=SLOTS, hue=(.42, .40, .44), socks=(2, 3), bush=1.15), # a heavy, dark one in a leather vest
    'Centaur_3': dict(seed=3, warp=lean, pieces=('TunicM_1', 'HeadM_6', 'HairShort_1', 'HandsOpenM_1', 'Bracers_1'), keep=KEEP, skirt=(dict(mat='Cloth', long=(.27, .25, .20), off=.012, folds=.013, n=88, color=(.16, .20, .15), trim=(.30, .24, .14)),), slots=SLOTS, colors={'Cloth@main': (.16, .20, .15), 'Cloth@trim': (.30, .24, .14)}, hue=(1., .95, .88), dapple=.22, socks=(0, 1, 2, 3), tail=.9), # a lean one in a green tunic
}
BUILD = dict(Centaur=centaur)
def make(n): centaur(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
