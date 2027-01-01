"""Heads for people with a configuration of their own: one net of triangles for all human-like faces, laid over the clay of each.

Every point of the net has the same place in every face: rings around the eyes, rows along the lips, the holes of the nose. So
all of these heads share one picture (texture coordinates) and one list of landmarks, lids and lips can open and close, and a
muzzle is only a second position for each point. The net is made once, in a flat map of the right half of the head: the angle
from the ear is the distance from the middle of the map, so the line that halves the face is a circle.
See People_OwnHeads.py for the heads themselves, OwnFaces.py for their picture and ../Source/People/Head.h for who uses them."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleFace import *
from PeopleVisage import *
from mathutils.geometry import delaunay_2d_cdt
import tempfile
TMP = os.path.join(tempfile.gettempdir(), 'nt-people'); os.makedirs(TMP, exist_ok=True)

# ---------------------------------------------------------------- the map
MID = np.array([0, -.010, .095])
def flat(p): d = p - MID; d = d / np.linalg.norm(d, axis=1, keepdims=True); a = np.arccos(np.clip(d[:, 0], -1, 1)); s = np.hypot(d[:, 1], d[:, 2]); s = np.where(s < 1e-9, 1, s); return np.stack([a * d[:, 1] / s, a * d[:, 2] / s], 1)
def ways(Q): a = np.linalg.norm(Q, axis=1); b = np.where(a < 1e-9, 1, a); return np.stack([np.cos(a), np.sin(a) * Q[:, 0] / b, np.sin(a) * Q[:, 1] / b], 1)
def cast(F, Q, far=.24, n=170):
    """The first place where one leaves the head from its middle: HO is taken off."""
    D = ways(Q); T = np.linspace(.024, far, n); out = np.full(len(Q), np.nan); left = np.arange(len(Q)); f0 = np.full(len(Q), -1.); t0 = np.full(len(Q), T[0])
    for t in T:
        if not len(left): break
        f = F(HO + MID + D[left] * t); hit = f >= 0; i = left[hit]; a, b = t0[i].copy(), np.full(hit.sum(), t); fa, fb = f0[i].copy(), f[hit].copy()
        for _ in range(9):
            m = a - fa * (b - a) / np.where(np.abs(fb - fa) < 1e-12, 1, fb - fa); m = np.clip(m, a + .02 * (b - a), b - .02 * (b - a)); g = F(HO + MID + D[i] * m[:, None]) if len(i) else m; up = g >= 0; b = np.where(up, m, b); fb = np.where(up, g, fb); a = np.where(up, a, m); fa = np.where(up, fa, g)
        out[i] = (a + b) / 2; f0[left] = f; t0[left] = t; left = left[~hit]
    return MID + D * out[:, None]
def neck_end(F, n=41):
    """Along the lower end of the neck, from the front to the back."""
    a = np.concatenate([np.linspace(0, math.pi, n)]); d = np.stack([np.sin(a), np.cos(a)], 1); r = np.full(n, .055); z = np.full(n, -.09)
    for _ in range(30):
        p = np.stack([d[:, 0] * r, d[:, 1] * r - .022, z], 1); z = z - .45 * neck_line(p + HO, .022)
        lo, hi = np.full(n, .02), np.full(n, .14)
        for _ in range(18): m = (lo + hi) / 2; f = F(np.stack([d[:, 0] * m, d[:, 1] * m - .022, z], 1) + HO); hi = np.where(f > 0, m, hi); lo = np.where(f > 0, lo, m)
        r = (lo + hi) / 2
    return np.stack([d[:, 0] * r, d[:, 1] * r - .022, z], 1)

# ---------------------------------------------------------------- the lines that all faces have
NU, NM = 14, 13 # points of the opening of an eye on each side of its corners, and of the mouth from its middle to its corner
def rim_u(): t = np.linspace(0, math.pi, NU + 1); return -np.cos(t) * (1 - .06 * np.sin(t) ** 2)
def mouth_t(): return np.linspace(0, 1, NM) ** (.92 if NM < 20 else 1.)
def marks_of(q, F):
    """Lines of points with the same meaning in each face: name -> points (n x 3), in the space of the head."""
    if 'marks' in q: return q['marks'](q, F)
    L = lm(q); N = nose_points(q); u = rim_u(); up, lo = lid_lines(q, u); R = L['lid']; M = {}
    M['rim'] = np.concatenate([on_ball(q, u, up, R), on_ball(q, u[-2:0:-1], lo[-2:0:-1], R)])
    v = np.linspace(-1.06, 1.12, 15); U, O = lid_lines(q, np.clip(v, -1, 1)); k = on_ball(q, v, U + fold_over(q, v), R); M['fold'] = on_front(F, k[:, 0], k[:, 2]); M['under'] = on_ball(q, v[1:-1], O[1:-1] - .0034, R)
    x = mouth_t() * L['mw']; t, zm, hi, lo_ = lip_lines(q, x); M['mouth'] = on_front(F, x, zm); M['top'] = on_front(F, x[:-1], hi[:-1]); M['low'] = on_front(F, x[:-1], lo_[:-1]); k = slice(0, -2); M['topm'] = on_front(F, x[k], zm[k] + .42 * (hi - zm)[k]); M['lowm'] = on_front(F, x[k], zm[k] - .48 * (zm - lo_)[k])
    a = np.linspace(0, math.tau, 10, endpoint=False); wr = q['nosew'] ** .8; h = N['hole']; ring = h + np.stack([np.cos(a) * .0038 * wr, np.sin(a) * .0062 + 0 * a, 0 * a - .0012], 1) @ rot(12, 0, 18).T; M['hole'] = ring
    M['nose'] = np.stack([N['root'] + [0, .006, 0], N['mid'] + [0, .006, 0], N['tip'], N['tip'] + [0, -.0045, -.0060], N['base']]); w = N['wing']; k = np.array([list(v) for v in curve([tuple(p) for p in alar(N)], 2)]); p = on_front(F, k[:, 0], k[:, 2]); M['wing'] = np.where(p[:, 1:2] > k[:, 1:2] - .004, p, k); M['side'] = np.stack([N['tip'] + [.0085 * wr, -.006, .001]])
    b = brow_line(q)[::2]; M['brow'] = on_front(F, b[:, 0], b[:, 2]); M['fore'] = on_front(F, [0., .03], [.158, .158]); M['between'] = on_front(F, [0.], [own_of(q)['brow'] + q['browz']])
    M['chin'] = on_front(F, [0., .012 * q['chin']], [L['cz'] + .001] * 2); M['groove'] = on_front(F, [0.], [lo_[0] - .0050]); M['bone'] = on_front(F, [.047 * q['wide']], [height(q, .0850)]); M['cheek'] = on_front(F, [.038 * q['wide']], [height(q, .055)])
    return M

def polygon(P, X):
    """Whether points lie inside a closed line."""
    x, y = X.T; c = np.zeros(len(X), bool); j = len(P) - 1
    for i in range(len(P)):
        a, b = P[i], P[j]; k = (a[1] > y) != (b[1] > y); d = b[1] - a[1]; c ^= k & (x < (b[0] - a[0]) * (y - a[1]) / (d if abs(d) > 1e-15 else 1) + a[0]); j = i
    return c
def spread(P, h):
    """Points along a line so that their distances follow h(points): keeps both ends. P: many points."""
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P[:, :3], axis=0), axis=1))]); k = 1 / h(P); w = np.concatenate([[0], np.cumsum((k[1:] + k[:-1]) / 2 * np.diff(s))]); n = max(int(round(w[-1])), 1); t = np.interp(np.linspace(0, w[-1], n + 1), w, s); return np.stack([np.interp(t, s, P[:, i]) for i in range(P.shape[1])], 1)
class Net:
    """Points in the map and triangles between them. at: where each line of marks has its points."""
    def __init__(s, F, M, size, holes=('rim',), slit='mouth', lines=('fold', 'top', 'low', 'topm', 'lowm', 'hole', 'wing'), seed=3, times=90):
        arc = lambda a, b, n=1500: np.stack([np.cos(np.linspace(a, b, n)), np.sin(np.linspace(a, b, n))], 1) * math.pi / 2
        neck_ = neck_end(F); K = flat(neck_); front = math.atan2(K[0, 1], K[0, 0]); back = math.atan2(K[-1, 1], K[-1, 0]); back = back + math.tau if back < front else back; h = size
        # The outline: up the face, over the crown and down the neck behind, then along the end of the neck
        ang = lambda p: math.atan2(p[1], p[0]) % math.tau; stops = [front] + sorted([ang(flat(M[n][:1])[0]) - (math.tau if ang(flat(M[n][:1])[0]) > math.pi * 1.2 else 0) for n in (slit, 'top', 'low', 'topm', 'lowm') if n in M]) + [back]; rim_ = []
        for a, b in zip(stops[:-1], stops[1:]): A = arc(a, b); P3 = cast(F, A * .9999); q3 = spread(np.concatenate([P3, A], 1), lambda X: h(X[:, :3])); rim_.append(q3[:-1, 3:])
        rim_ = np.concatenate(rim_); rim_ *= (math.pi / 2) / np.linalg.norm(rim_, axis=1, keepdims=True); low = flat(spread(np.concatenate([neck_[:, :3]], 1)[::-1], lambda X: h(X)))
        low[0] = [math.cos(back) * math.pi / 2, math.sin(back) * math.pi / 2]; low[-1] = rim_[0]; V = [rim_, low[:-1]]; n = len(rim_) + len(low) - 1; E = [(i, (i + 1) % n) for i in range(n)]; outline = np.concatenate(V); s.at = {'outline': np.arange(len(rim_)), 'neck': np.arange(len(rim_), n)}; hole = []
        near = lambda p: int(np.argmin(np.linalg.norm(outline - p, axis=1)))
        for name, m in M.items():
            if name in holes or name == slit or name in lines:
                Q = flat(m); ids = np.arange(n, n + len(Q)); start = 0
                if name in (slit, 'top', 'low', 'topm', 'lowm'): ids = np.concatenate([[near(Q[0])], np.arange(n, n + len(Q) - 1)]); Q = Q[1:]
                V.append(Q); n += len(Q); s.at[name] = ids; closed = name in holes or name == 'hole'; E += [(ids[i], ids[(i + 1) % len(ids)]) for i in range(len(ids) if closed else len(ids) - 1)]
                if name in holes: hole.append(np.concatenate(V)[ids] if False else flat(m))
        V = np.concatenate(V); fixed = len(V); r = np.random.RandomState(seed)
        # Points between them, as close together as the size says, pushed apart until they lie evenly
        G = np.stack(np.meshgrid(np.linspace(-1.75, 1.75, 420), np.linspace(-1.75, 1.75, 420)), -1).reshape(-1, 2); inside = lambda X: polygon(outline, X) & ~np.any([polygon(k, X) for k in hole], axis=0); G = G[inside(G)]; P3 = cast(F, G); ok = np.isfinite(P3[:, 0]); G, P3 = G[ok], P3[ok]
        grid = 3.5 / 419; look = {tuple(k): i for i, k in enumerate(np.round((G + 1.75) / grid).astype(int).tolist())}
        def field(A):
            """A on the grid -> a function of places in the map."""
            T = np.full((421, 421), np.nan); T[tuple(np.round((G + 1.75) / grid).astype(int).T)] = A
            for _ in range(12): m = np.isnan(T); B = np.stack([np.roll(T, d, a) for d in (1, -1) for a in (0, 1)]); c = np.isfinite(B).sum(0); T = np.where(m & (c > 0), np.nansum(B, 0) / np.maximum(c, 1), T)
            T = np.where(np.isnan(T), np.nanmean(T), T)
            def f(X): u = np.clip((X + 1.75) / grid, 0, 419.99); i = u.astype(int); t = u - i; return (T[i[:, 0], i[:, 1]] * (1 - t[:, 0]) + T[i[:, 0] + 1, i[:, 1]] * t[:, 0]) * (1 - t[:, 1]) + (T[i[:, 0], i[:, 1] + 1] * (1 - t[:, 0]) + T[i[:, 0] + 1, i[:, 1] + 1] * t[:, 0]) * t[:, 1]
            return f
        X, Y, Zz = [field(P3[:, i]) for i in range(3)]; three = lambda Q: np.stack([X(Q), Y(Q), Zz(Q)], 1); e = .012; J = np.stack([(three(G + [e, 0]) - three(G - [e, 0])) / (2 * e), (three(G + [0, e]) - three(G - [0, e])) / (2 * e)], 2); area = np.linalg.norm(np.cross(J[:, :, 0], J[:, :, 1]), axis=1); H3 = h(P3); want = field(H3 / np.sqrt(np.maximum(area, 1e-6))); dens = area / H3 ** 2 / .866 * grid ** 2; I = G[r.uniform(size=len(G)) < dens]
        d0 = np.array([np.linalg.norm(V - p, axis=1).min() for p in I]); I = I[d0 > .55 * want(I)]; P = np.concatenate([V, I]); mesh = lambda P: s.tri(P, E, inside)
        for it in range(times):
            T = mesh(P); ed = np.unique(np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1), axis=0); v = P[ed[:, 0]] - P[ed[:, 1]]; mid = (P[ed[:, 0]] + P[ed[:, 1]]) / 2; J1 = (three(mid + v * .5) - three(mid - v * .5)); l2 = np.linalg.norm(v, axis=1); l3 = np.maximum(np.linalg.norm(J1, axis=1), 1e-7); w3 = h(three(mid)) * 1.18; f = np.maximum(w3 - l3, 0) / l3 * l2; f = np.minimum(f, l2 * .6); D = np.zeros_like(P); np.add.at(D, ed[:, 0], v / l2[:, None] * f[:, None]); np.add.at(D, ed[:, 1], -v / l2[:, None] * f[:, None]); D[:fixed] = 0; P = P + .2 * D
            if it % 8 == 7 and it < times - 12: # too close to a line, or beyond it
                I = P[fixed:]; d0 = np.array([np.linalg.norm(P[:fixed] - p, axis=1).min() for p in I]); keep = inside(I) & (d0 > .50 * want(I)); P = np.concatenate([P[:fixed], I[keep]])
        I = P[fixed:]; P = np.concatenate([P[:fixed], I[inside(I)]]); s.P = P; s.T = mesh(P); s.E = E; s.fixed = fixed; s.outline = outline; s.neck = neck_
    @staticmethod
    def tri(P, E, inside):
        r = delaunay_2d_cdt([Vector(p) for p in P.tolist()], [tuple(int(k) for k in e) for e in E], [], 0, 1e-9, True); back = np.array([k[0] if k else -1 for k in r[3]]); T = back[np.array(r[2])]; T = T[(T >= 0).all(1)]; c = P[T].mean(1); T = T[inside(c)]; a = P[T]; s = (a[:, 1, 0] - a[:, 0, 0]) * (a[:, 2, 1] - a[:, 0, 1]) - (a[:, 1, 1] - a[:, 0, 1]) * (a[:, 2, 0] - a[:, 0, 0]); T = np.where((s < 0)[:, None], T[:, ::-1], T); return T[np.abs(s) > 1e-10]

# ---------------------------------------------------------------- the net over a face
MEAN = dict(OWN, man=.5, eye=1.02, nose=.95, nosew=.92, lipu=1.1, lipl=1.1)
def human_size(p):
    """How far apart the points of the net are, in meters: close at lids, lips and nose, far apart on the skull."""
    L = lm(MEAN); E = L['E']; N = nose_points(MEAN); x, y, z = p.T; d = lambda c, s=(1, 1, 1): np.linalg.norm((p - c) * s, axis=1)
    h = np.full(len(p), .0120); h = np.minimum(h, .0070 + .11 * np.maximum(d((.0, .085, .075), (.9, 1, .75)) - .055, 0)) # the front
    h = np.minimum(h, .0015 + .20 * np.maximum(d(E, (.72, 1, 1)) - .0085, 0)); h = np.minimum(h, .0030 + .16 * np.maximum(d(E + [.001, .01, .018], (.45, 1, 1)) - .007, 0))
    h = np.minimum(h, .0016 + .17 * np.maximum(d((0, .1, L['mz']), (.45, 1, 1)) - .0085, 0)); h = np.minimum(h, .0018 + .19 * np.maximum(d((0, .110, N['tip'][2] - .004), (.75, .6, 1)) - .0110, 0)); h = np.minimum(h, .0028 + .16 * np.maximum(d((0, .09, .095), (1, 1, .55)) - .010, 0))
    h = np.minimum(h, .0042 + .14 * np.maximum(d((.026, .085, .050), (1, 1, .8)) - .010, 0)); h = np.minimum(h, .0060 + .12 * np.maximum(along_jaw(p) - .012, 0)); return np.where(z < -.03, np.minimum(h, .011), h)
def along_jaw(p):
    """How far from the edge of the jaw."""
    J = np.array([(0, .090, .010), (.022, .070, .012), (.040, .040, .023), (.050, .004, .042), (.055, -.004, .070)]); best = np.full(len(p), 9.)
    for a, b in zip(J[:-1], J[1:]): k = np.clip((p - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1); best = np.minimum(best, np.linalg.norm(p - a - k[:, None] * (b - a), axis=1))
    return best
def thin_plate(A, B, k=1e-7):
    """A smooth map of the plane that takes the points A to B. The circle in the middle of the face stays one."""
    away = lambda Q: Q * ((math.pi / np.maximum(np.linalg.norm(Q, axis=1), 1e-9)) - 1)[:, None]; m = np.linalg.norm(A, axis=1) < math.pi / 2 - 1e-4; A2 = np.concatenate([A, away(A[m])]); B2 = np.concatenate([B, away(B[m])]); f = lambda X, Y: (lambda r2: r2 * np.log(r2 + 1e-12))(((X[:, None] - Y[None]) ** 2).sum(2)); n = len(A2)
    M = np.zeros((n + 3, n + 3)); M[:n, :n] = f(A2, A2) + np.eye(n) * k; M[:n, n] = M[n, :n] = 1; M[:n, n + 1:] = A2; M[n + 1:, :n] = A2.T; W = np.linalg.solve(M, np.concatenate([B2 - A2, np.zeros((3, 2))])); return lambda X: X + f(X, A2) @ W[:n] + W[n] + X @ W[n + 1:]
class Own:
    """What does not differ between heads: the net with its lips parted, both halves, texture coordinates."""
    def __init__(s, net, marks):
        s.net = net; s.marks = marks; at = net.at; P, T = net.P, net.T; n = len(P); s.n = n; line = at['mouth']; c = P[T].mean(1); L = P[line][::-1]; low = np.isin(T, line[:-1]).any(1) & (c[:, 1] < np.interp(c[:, 0], L[:, 0], L[:, 1])); new_ = {int(k): n + i for i, k in enumerate(line[:-1])}; T = T.copy()
        for i in np.nonzero(low)[0]: T[i] = [new_.get(int(k), int(k)) for k in T[i]]
        s.low = np.array([new_[int(k)] for k in line[:-1]] + [int(line[-1])]); s.up = line; s.T = T; s.half = n + len(line) - 1
        r = np.linalg.norm(P, axis=1); m = np.zeros(s.half, bool); m[at['outline']] = True; m[at['neck'][0]] = True; m[s.low[0]] = True; s.mid = m
def rows(first, k, n, base, flip=False, closed=False):
    """Triangles between a line of points (their numbers) and k further rows of n that are numbered from base on."""
    R = [np.asarray(first)] + [base + np.arange(n) + i * n for i in range(k)]; T = []
    for a, b in zip(R[:-1], R[1:]):
        for i in range(n if closed else n - 1): j = (i + 1) % n; T += [(a[i], a[j], b[j]), (a[i], b[j], b[i])]
    T = np.array(T); return T[:, ::-1] if flip else T
def mirrored_mesh(V, T, mid):
    """Both halves of what was made for the right one; mid: the points that both share."""
    n = len(V); m = np.where(mid, np.arange(n), n + np.cumsum(~mid) - 1); V2 = np.concatenate([V, V[~mid] * [-1, 1, 1]]); return V2, np.concatenate([T, m[T][:, ::-1]]), np.concatenate([np.arange(n), np.nonzero(~mid)[0]]), np.concatenate([np.ones(n), -np.ones((~mid).sum())])
def lay(own, q, F):
    """The points of the net on a face: V of the right half, how many triangles lie the wrong way."""
    M = marks_of(q, F); net = own.net; A = []; B = []
    for k, m in own.marks.items():
        if k == 'neck': continue
        A.append(flat(m)); B.append(flat(M[k]))
    A.append(net.P[net.at['neck']]); nk = neck_end(F); B.append(flat(np.stack([np.interp(np.linspace(0, 1, 200), np.linspace(0, 1, len(nk)), nk[:, i]) for i in range(3)], 1))[[0]] if False else flat(neck_like(own.net.neck, nk, own.net.P[net.at['neck']])))
    still = np.array([[0, .3], [-.3, .4], [-.8, .5], [-.7, -.2], [.0, 1.1], [-.6, 1.1], [-1.1, .6], [-1.2, 0.]]); A.append(still); B.append(still); A, B = np.concatenate(A), np.concatenate(B); keep = np.unique(np.round(A, 4), axis=0, return_index=True)[1]; W = thin_plate(A[keep], B[keep]); Q = W(net.P); o = net.at['outline']; Q[o] *= (math.pi / 2) / np.linalg.norm(Q[o], axis=1, keepdims=True)
    P = Q[net.T]; s = (P[:, 1, 0] - P[:, 0, 0]) * (P[:, 2, 1] - P[:, 0, 1]) - (P[:, 1, 1] - P[:, 0, 1]) * (P[:, 2, 0] - P[:, 0, 0]); bad = int((s <= 0).sum()); V = cast(F, Q); V[net.at['neck']] = neck_like(own.net.neck, nk, net.P[net.at['neck']]); V[net.at['neck'][-1]] = V[net.at['neck'][-1]]
    V[o[0]] = nk[0]; V[o, 0] = 0; V[net.at['neck'][0], 0] = 0; V[net.at['rim']] = M['rim']; line = M['mouth'].copy(); line[0, 0] = 0; V[net.at['mouth']] = line
    if 'relief' in q: V = q['relief'](q, V, F.grad(V + HO, .004), F); V[o, 0] = 0; line = V[net.at['mouth']]
    return np.concatenate([V, line[:-1]]), M, bad
def neck_like(was, now, P):
    """Points on the end of one neck -> the same place on another one: by the share of the way around."""
    f = flat(was); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(f, axis=0), axis=1))]); i = np.argmin(((P[:, None] - f[None]) ** 2).sum(2), 1); t = np.empty(len(P))
    for k, p in enumerate(P):
        best = 9
        for a in range(len(f) - 1): d = f[a + 1] - f[a]; u = np.clip((p - f[a]) @ d / (d @ d), 0, 1); e = np.linalg.norm(p - f[a] - u * d); (best, t[k]) = (e, a + u) if e < best else (best, t[k])
    return np.stack([np.interp(t, np.arange(len(now)), now[:, j]) for j in range(3)], 1)
def geometry_normals(V, T, key=None):
    a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; n = np.cross(b - a, c - a); N = np.zeros_like(V); k = T if key is None else key[T]
    for i in range(3): u, v = V[T[:, (i + 1) % 3]] - V[T[:, i]], V[T[:, (i + 2) % 3]] - V[T[:, i]]; w = np.arctan2(np.linalg.norm(np.cross(u, v), axis=1), (u * v).sum(1)); np.add.at(N, k[:, i], n / np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None] * w[:, None])
    N = N if key is None else N[key]; return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
def complete(own, q, V):
    """Edges of the lids and the inner side of the lips, both halves. Gives points, triangles, from which point of the net each comes, its side, and rows for the mouth."""
    L = lm(q); at = own.net.at; R = L['lid']; ball = L['ball']; u = rim_u(); up, lo = lid_lines(q, u); k = np.clip((up - lo) / .0012, 0, 1); V = [V]; T = [own.T]; src = [np.arange(own.half)]; n = own.half; rim_ = at['rim']
    for r, d in ((R - .0008, .00030), (ball - .0008, .00055)): V.append(np.concatenate([on_ball(q, u, up - d * k, r), on_ball(q, u[-2:0:-1], (lo + d * k)[-2:0:-1], r)])); src.append(rim_)
    m = len(rim_); T.append(rows(rim_, 2, m, n, closed=True)); n += 2 * m; line = V[0][own.up]; d = np.gradient(line, axis=0); out = np.stack([.45 * line[:, 0], np.full(NM, .06), 0 * line[:, 0]], 1) if 'places' not in q else np.stack([-d[:, 1], d[:, 0], 0 * d[:, 0]], 1); out[0, 0] = 0; out /= np.linalg.norm(out, axis=1, keepdims=True); w = (1 - mouth_t() ** 3)[:, None]; inner = {}
    for name, s_, ids in (('up', 1, own.up), ('low', -1, own.low)): V += [line - out * .0032 + np.array([0, 0, .0010 * s_]) * w, line - out * .0062 + np.array([0, 0, .0036 * s_]) * w] if 'places' not in q else [line - out * .0045 + np.array([0, 0, .0006 * s_]) * w, line - out * .0100 + np.array([0, 0, .0022 * s_]) * w]; src += [ids, ids]; T.append(rows(ids, 2, NM, n, flip=s_ < 0)); inner[name] = n + NM + np.arange(NM); n += 2 * NM
    V = np.concatenate(V); T = np.concatenate(T); src = np.concatenate(src); mid = np.zeros(len(V), bool); mid[:own.half] = own.mid; a = own.half + 2 * m; mid[[a, a + NM, a + 2 * NM, a + 3 * NM]] = True; V[mid, 0] = 0; return V, T, src, mid, inner, out
def throat(q, line, inner, out):
    """The inside of a mouth behind the lips: a bag with a roof and a floor, open to the front. Right half."""
    w = (1 - mouth_t() ** 4)[:, None]; V = []; T = []; n = 0; x = line[:, :1]; snout = 'places' in q; y = lambda k, to: line[:, 1:2] * k + to * (1 - k)
    for s_ in (1, -1):
        R = [inner[s_], line - out * .0135 + [0, 0, .0080 * s_] * w, np.concatenate([x * .60, y(.90, .03), line[:, 2:] + (.0120 if s_ > 0 else -.0110) * w], 1), np.concatenate([x * .52, y(.60, .03), line[:, 2:] + (.0130 if s_ > 0 else -.0110) * w], 1), np.concatenate([x * .40, y(.0, .028), line[:, 2:] * .5 + line[-1:, 2:] * .5 + .0008 * s_ * w], 1)] if snout else [inner[s_], line - out * .0085 + [0, 0, .0085 * s_] * w, line - out * .0160 + [0, 0, (.0120 if s_ > 0 else .0125) * s_] * w, np.concatenate([x * .92, line[:, 1:2] - .030, line[:, 2:] + (.0165 if s_ > 0 else -.0135) * w], 1), np.concatenate([x * .80, line[:, 1:2] - .050, line[:, 2:] + (.0140 if s_ > 0 else -.0125) * w], 1), np.concatenate([x * .45, line[:, 1:2] * 0 + .012, line[:, 2:] + .0008 * s_ * w], 1)]
        V += R; T.append(rows(n + np.arange(NM), len(R) - 1, NM, n + NM, flip=s_ < 0)); n += len(R) * NM
    V = np.concatenate(V); T = np.concatenate(T); mid = np.zeros(len(V), bool); mid[::NM] = True; V[mid, 0] = 0; return V, T, mid
def the_net(name='human', make=None):
    """The net from the folder for temporary files, or a new one."""
    global NM; NM = 34 if name == 'dragon' else 13 # the mouth of a dragon is long
    f = os.path.join(TMP, f'net-{name}.pkl'); import pickle
    if make is None and os.path.exists(f): return pickle.load(open(f, 'rb'))
    if name == 'dragon': import PeopleDragon as D; q = D.MEAN; F = D.drake(q); size = D.size; slits = dict(lines=('fold', 'hole'))
    else: q = MEAN; F = visage(q); size = human_size; slits = {}
    M = marks_of(q, F); net = Net(F, M, size, **slits); own = Own(net, M); V, _, bad = lay(own, q, F); own.V = V; pickle.dump(own, open(f, 'wb')); print('## net:', len(net.P), 'points and', len(net.T), 'triangles on each side,', bad, 'wrong'); return own
