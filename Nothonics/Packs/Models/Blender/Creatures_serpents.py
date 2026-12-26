"""Creatures without legs: serpents (also with wings), worms, slugs, snails. Names as arguments make only those: bl.sh Creatures_serpents.py Serpent_2"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *

def spine(B, tail, neck, R, tip=.012):
    """The line of a long body from the end of its tail to its head, lying on the ground, with radii at both ends of it and between."""
    J = B.J; pts = [J[tail[-1]] + A(0, -.1, 0)] + [J[j] for j in tail[::-1]] + [J[0]] + [J[j] for j in neck]; return np.array(pts)
def along(B, tail, neck):
    t, k = [0] + tail, [0] + neck
    def f(p): W = B.weights(p, {'chain': t}); m = p[:, 1] > .0; W[m] = B.weights(p[m], {'chain': k}); return W
    return f
def long_body(B, P, R, tail, neck, coat='Scales@coat', light='Scales@light', wide=1., thin=1., back=None, belly=None, sides=16, steps=.034, open_=1.12, mark=None, saw=.05, floor=True, coat_uv=.6, skin=None):
    """Back and flanks in one, and the plates of the belly as overlapping steps."""
    L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); n = int(L[-1] / steps); s = np.linspace(0, L[-1], n); X = bend(P, 12); l = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(X, axis=0), axis=1))]); X = np.stack([np.interp(s, l * L[-1] / l[-1], X[:, i]) for i in range(3)], 1); t = s / s[-1]; r = np.interp(t, np.linspace(0, 1, len(R)), R); lat = np.interp(t, np.linspace(0, 1, len(np.atleast_1d(wide))), np.atleast_1d(wide)); th = np.interp(t, np.linspace(0, 1, len(np.atleast_1d(thin))), np.atleast_1d(thin))
    if floor: X[:, 2] = np.maximum(X[:, 2], r * th * .97)
    skin = skin or along(B, tail, neck); h = math.pi - open_; a = np.linspace(-h - .1, h + .1, sides)
    o, rows, c, at = sweep(B, X, r, coat, skin, a, wide=lat, thin=th, section=back, C=lambda a, i: (.4 + .6 * smooth(np.abs(a), .35, 2.)) * (1 + .1 * noise(np.stack([a * 2, np.full(len(a), i * .3), a * 0], 1), 4)), scale=coat_uv)
    if mark:
        val = mark(rows[0], rows[1], t, rows[2]); cutline(o, lambda c_, n_: val, coat.split('@')[0] + '@accent'); k = len(at); C2 = co(o); idx = np.array([np.abs(C2[:k] - q).sum(1).argmin() for q in C2[k:]], int); c = np.concatenate([c, c[idx]]); at = np.concatenate([at, at[idx]])
    B.part(o, skin, c, at)
    q = np.repeat(np.arange(n), 2); Xb = X[q].copy(); Tg = np.gradient(X, axis=0); Tg /= np.linalg.norm(Tg, axis=1, keepdims=True); Xb[1::2] += Tg * steps * .96; f = np.tile([1 + saw, 1.0], n); ab = np.linspace(h - .1, math.tau - h + .1, 7); o2, rw, c2, at2 = sweep(B, Xb[1:-1], (r[q] * f)[1:-1], light, skin, ab, wide=lat[q][1:-1], thin=th[q][1:-1], section=belly, C=lambda a, i: np.full(len(a), .97 if i % 2 else .66)); B.part(o2, skin, c2, at2); return X, r, t, skin, lat, th
def mouth_line(B, H, f, n, r, h, side_far, lower, C=.95, skin=None, back=.25, up=1):
    """A row of teeth along the jaw: f(t) -> the place, t -1 to 1."""
    T = B.heap('Bone')
    for i in range(n):
        t = -1 + 2 * (i + .5) / n; p = f(t); k = h * rnd(.7, 1.15); T.spike([p - A(0, 0, up * k * .15), p + A(0, -back * k * .3, up * k * .55), p + A(0, -back * k, up * k)], r, 5, skin, C=np.linspace(.55, 1, 5), steps=2)

def snake_head(B, H, neck_joint, jaw, kind, size=1.):
    """Sculpts a serpent's head at H, looking to +y, with an open mouth. kind: viper, cobra, sea, tusks."""
    z = size; g = lambda x, y, z_: H + A(x, y, z_) * z; e = lambda *r: tuple(q * z for q in r); j = jaw; h = neck_joint; w = {'viper': 1.2, 'cobra': .95, 'sea': .95, 'tusks': 1.15}[kind]; long = {'viper': 1., 'cobra': .92, 'sea': 1.32, 'tusks': 1.05}[kind]
    B.egg(g(0, .0, .015), e(.088 * w, .125, .07), k=.02 * z, skin=h).tube([g(0, .06, .012), g(0, .15 * long, .004), g(0, .235 * long, -.012)], e(.074 * w, .064 * w, .046 * w), k=.03 * z, skin=h, flat=((0, 0, 1), .72), steps=3)
    for m in (-1, 1):
        B.egg(g(m * .082 * w, -.03, -.02), e(.052, .095, .052), (0, 0, m * 14), k=.03 * z, skin=h)  # muscles of the jaw
        B.tube([g(m * .055 * w, -.02, .072), g(m * .08 * w, .06, .066), g(m * .058 * w, .15 * long, .035), g(m * .03 * w, .225 * long, .02)], e(.012, .022, .014, .01), k=.014 * z, skin=h, steps=3)  # brow
        B.egg(g(m * .079 * w, .088, .034), e(.03, .032, .026), k=.008 * z, skin=h, op='cut')
        B.egg(g(m * .03 * w, .27 * long, .012), e(.009, .012, .007), k=.005, skin=h, op='cut')
        B.tube([g(m * .088 * w, -.05, -.042), g(m * .077 * w, .06, -.034), g(m * .06 * w, .16 * long, -.032), g(m * .03 * w, .262 * long, -.03)], e(.018, .016, .014, .012), k=.01 * z, skin=h, steps=3)  # lip
    op = math.radians(17); jp = B.J[jaw]; d = lambda x, y, z_: jp + (A(x, y * math.cos(op) + z_ * math.sin(op), -y * math.sin(op) + z_ * math.cos(op))) * z
    B.tube([d(0, -.06, -.02), d(0, .06, -.022), d(0, .15 * long, -.022), d(0, .225 * long, -.012)], e(.07 * w, .068 * w, .054 * w, .034 * w), k=.012 * z, skin=j, flat=((0, 0, 1), .42), steps=3)
    for m in (-1, 1): B.tube([d(m * .08 * w, -.03, .006), d(m * .072 * w, .06, .002), d(m * .054 * w, .15 * long, .0), d(m * .022 * w, .232 * long, .006)], e(.013, .013, .012, .011), k=.01 * z, skin=j, steps=3)
    wedge = dict(P=[mix(g(0, -.01, -.045), d(0, .0, .012), .5), mix(g(0, .1 * long, -.036), d(0, .1 * long, .008), .5), mix(g(0, .2 * long, -.032), d(0, .2 * long, .008), .5), mix(g(0, .32 * long, -.03), d(0, .32 * long, .01), .5)]); 
    B.tube(wedge['P'], e(.05, .05, .042, .036), k=.004, skin=h, op='cut', flat=((0, 0, 1), .55), steps=3); inside = B.prims[-1]['d']
    E = B.heap('Glaze@eyes'); rows = lambda s_, y0, y1, z_, wd, f: (lambda t: f(math.copysign(1, t) * wd * w * (1 - .55 * (1 - abs(t)) ** 1.6) if abs(t) > .001 else 0, y0 + (y1 - y0) * (1 - abs(t)) ** .75, z_))
    for m in (-1, 1): E.eye(g(m * .07 * w, .088, .033), .025 * z, (m * .9, .42, .12), h, pupil=.62, slit=.22, sides=12)
    mouth_line(B, H, rows(1, .05, .262 * long, -.044, .068, g), 18, .0065 * z, .027 * z, 0, 0, skin=h, up=-1); mouth_line(B, H, rows(1, .05, .225 * long, .012, .06, d), 16, .006 * z, .023 * z, 0, 0, skin=j)
    T = B.heap('Bone'); 
    for m in (-1, 1):
        L = {'viper': .115, 'cobra': .07, 'sea': .075, 'tusks': .05}[kind]; T.spike([g(m * .042 * w, .205 * long, -.03), g(m * .044 * w, .222 * long, -.04 - L * .5), g(m * .042 * w, .192 * long, -.045 - L)], .0125 * z, 7, h, C=np.linspace(.7, 1.1, 9))
        T.spike([d(m * .034 * w, .2 * long, .0), d(m * .036 * w, .21 * long, .03), d(m * .034 * w, .19 * long, .055)], .009 * z, 6, j, C=np.linspace(.7, 1.1, 9))
    K = B.heap('Creatures_Flesh'); K.loft(bend([d(0, .02, .006), d(0, .12, .012), d(0, .2 * long, .014), d(0, .27 * long, .002)], 3), e(.016, .017, .013, .008), 6, j, C=.8, wide=1.6, up=(0, 0, 1))
    for m in (-1, 1): K.loft(bend([d(0, .265 * long, .003), d(m * .012, .31 * long, -.008), d(m * .034, .35 * long, .004)], 3), e(.0065, .005, .0015), 5, j, C=.6)
    return inside, g, d
def head_shape(kind, H, size):
    def shape(c, n):
        q = (c - H) / size; up = smooth(n[:, 2], -.2, .5); f1, f2, _ = cells(q * [30, 24, 30], 7); d = (.0028 * smooth(f2, 0, .35) - .0014) * smooth(np.abs(n[:, 2]) + np.abs(n[:, 0]), .3, .7)
        if kind in ('sea', 'tusks'): d += .003 * fbm(q * 14, 3, 2)
        return c + n * d[:, None] * size
    return shape

def serpent(n, wings=False):
    B = Body('serpentwings' if wings else 'serpent', .005, 30 + n); J = B.J; neck = [1, 2, 3, 4, 5]; tail = list(range(7, 17)); H = J[5] + A(0, .02, .015); kind = ['viper', 'cobra', 'sea', 'tusks'][n - 1]; size = {1: 1.12, 2: 1.0, 3: 1.1, 4: 1.2}[n]
    coil = n == 2 and not wings; rise = [H + A(0, -.07, -.045), H]; skin = None
    if coil:  # lies in two rounds, one upon the other, and rises out of them
        y = np.linspace(-2.08, -.78, 16); a = np.radians(np.linspace(-90, 720, 48)); f = np.linspace(0, 1, 48); q = .37 - .22 * f ** 1.1; P = np.concatenate([np.stack([-.15 * np.sin((y + .62) / .85 * math.tau) * smooth(y, -2.2, -1.7), y, y * 0], 1), np.stack([np.cos(a) * q, -.17 + np.sin(a) * q, .225 * smooth(f, .3, .62) + .11 * smooth(f, .82, 1.)], 1)[1:], [(.12, -.05, .37), (.05, .07, .43), (.01, .17, .5), (0, .27, .59)], rise]); R_ = [.004, .02, .034, .046, .058, .068, .078, .086, .093, .098, .1, .1, .1, .098, .094, .088, .08, .072]
        def skin(p): W = B.weights(p, {'chain': [0] + tail}); k = smooth(-p[:, 1], .5, .95)[:, None]; Z = np.zeros_like(W); Z[:, 0] = 1; W = W * k + Z * (1 - k); m = (p[:, 2] > .36) & (p[:, 1] > -.15); W[m] = B.weights(p[m], {'chain': [0] + neck}); return W
    else:
        amp = {1: .2, 2: .17, 3: .17, 4: .19}[n]; y = np.linspace(-2.1, -.12, 30); P = np.concatenate([np.stack([amp * np.sin((y + .1) / {1: .86, 2: .9, 3: 1.05, 4: .98}[n] * math.tau) * smooth(-y, .1, .5) * (.45 + .55 * smooth(y, -2.3, -1.3)), y, y * 0], 1), [(0, -.02, .28 if wings else .02), (0, .075, .33 if wings else .2)], J[neck[1:-1]] + (A(0, 0, .06) if wings else 0), rise])
    ins, g, d = snake_head(B, H, 5, 6, kind, size); B.tube([J[4], H + A(0, -.06, -.04)], [.09, .085], k=.05, skin=(4, 5))
    R = {1: [.003, .016, .034, .055, .078, .098, .112, .12, .12, .115, .108, .1, .09, .068], 2: [.004, .025, .045, .065, .085, .1, .112, .118, .118, .112, .105, .096, .088, .072], 3: [.012, .035, .055, .075, .093, .108, .12, .126, .126, .12, .114, .106, .096, .08], 4: [.012, .04, .068, .095, .118, .135, .148, .152, .15, .142, .134, .124, .11, .088]}[n]; R = R_ if coil else R
    wide = [1.06] * 20; thin = [.98] * 20
    if n == 2: L = np.linalg.norm(np.diff(P, axis=0), axis=1).sum(); x = np.linspace(0, 1, 160); h = (1 - x) * L; wide = 1.03 + 1.75 * np.exp(-((h - .31) / .13) ** 2); thin = 1 - .42 * np.exp(-((h - .31) / .14) ** 2)
    if n == 3: x = np.linspace(0, 1, 60); wide = .82 + .16 * smooth(x, .35, .65); thin = 1.14 - .1 * smooth(x, .35, .65)
    keel = {1: .05, 2: .0, 3: .1, 4: .1}[n]; bumps = {1: 0, 2: 0, 3: .03, 4: .05}[n]
    back = lambda a, i: 1 + keel * np.exp(-(a / .16) ** 2) + bumps * np.maximum(0, np.cos(i * 1.57)) * (np.abs(np.cos(a * 4)) ** 3)
    def mark(i, a, t, run):
        s = run[i]; b = np.abs(a)
        if n == 1: tri = np.abs((s / .19) % 1 - .5) * 2; return .3 + .62 * tri - np.abs(a - .32 * np.sign(np.sin(s / .19 * math.pi)) * (1 - tri) * 1.2) - .1
        if n == 2: return np.where(s > run[-1] - .75, -.1, .55 - 1.35 * np.abs((s / .24) % 1 - .5) * 2 + .28 * np.cos(b * 2) - .08)
        if n == 3: return .62 - b + .3 * np.sin(s * 31) * np.exp(-(b - .7) ** 2 * 5)
        return fbm(np.stack([s * 7, a * 1.6, a * 0], 1), 3, 4) - .12
    X, r, t, skin, lat, th = long_body(B, P, R, tail, neck, wide=wide, thin=thin, back=back, mark=mark, sides=14 if n != 2 else 16, steps=.045 if not coil else .05, skin=skin)
    keepm = lambda c, m: (.46 + .54 * smooth(-m[:, 2], -.55, .5)) * (1 - .25 * np.exp(-((c[:, 0]) / .02) ** 2)); belly = lambda c, m: np.minimum(-m[:, 2] - .25, .05 - np.abs(c[:, 1] - H[1] - .06) * .0)
    B.carve({1: 3000, 2: 2800, 3: 3400, 4: 3400}[n], 'Scales@coat', head_shape(kind, H, size), keepm, split=[('Scales@light', belly), ('Creatures_Flesh', lambda c, m: .0055 - ins(c))], scale=1.5, keep=1)
    Q = B.heap('Horn'); S = B.heap('Scales@coat'); up = lambda i: unit(np.cross(np.cross(np.gradient(X, axis=0)[i], (0, 0, 1) if abs(np.gradient(X, axis=0)[i][2]) < .025 else (0, -1, .4)), np.gradient(X, axis=0)[i]))
    G = np.gradient(X, axis=0); G /= np.linalg.norm(G, axis=1, keepdims=True); ups = []; u = A(0, 0, 1.)
    for i in range(len(X)): u = A(0, 0, 1) - A(0, 1.5, 0) * max(0, G[i][2]); u = unit(u - G[i] * (u @ G[i])); ups.append(u)
    ups = np.array(ups); side = np.cross(ups, G)
    if n == 1:
        for m in (-1, 1): Q.spike([g(m * .076, .07, .062), g(m * .092, .055, .11), g(m * .1, .01, .165)], .017, 6, 5, C=np.linspace(1, .4, 9)); Q.spike([g(m * .07, .11, .06), g(m * .08, .11, .09), g(m * .085, .095, .115)], .01, 5, 5, C=.8)
        for i in range(4, len(X) - 3, 1):  # keeled scales on the back
            for q in ((0,) if i % 2 else (-.42, .42)): p = X[i] + ups[i] * r[i] * math.cos(q) * 1.02 + side[i] * r[i] * math.sin(q) * 1.02; S.leaf(p + G[i] * .02, -G[i] * 1. + unit(p - X[i]) * .22, unit(p - X[i]), .055 * (.5 + 3 * r[i]), .34 * r[i] + .008, 2, skin, X[i], C=.78, curl=-.15, shape=(.6, 1, .1), fold=.35)
    if n == 2:
        for i in range(len(X)):  # a paler edge of ribs under the hood
            if lat[i] > 1.5 and i % 2 == 0:
                for m in (-1, 1): p = X[i]; Q0 = B.heap('Scales@light'); Q0.loft(bend([p - ups[i] * r[i] * th[i] * .86 + side[i] * m * r[i] * .35, p - ups[i] * r[i] * th[i] * .62 + side[i] * m * r[i] * lat[i] * .72, p + side[i] * m * r[i] * lat[i] * 1.0], 3), [.012, .011, .005], 5, skin, X[i], C=.85)
        for m in (-1, 1): Q.spike([g(m * .05, -.06, .07), g(m * .06, -.13, .1), g(m * .062, -.2, .1)], .014, 6, 5, C=np.linspace(1, .4, 9))
    if n == 3:
        W = B.heap('Creatures_Fin@accent'); idx = np.arange(3, len(X) - 6)  # a fin along the back, on spines
        hgt = lambda i: (.05 + .12 * math.sin(math.pi * min(1, (i / len(X)) * 1.1)) ** 1.5) * (1 + .18 * math.sin(i * 1.05)); V = []; F = []; U = []; at = []
        for k, i in enumerate(idx): b = X[i] + ups[i] * r[i] * th[i] * 1.02; V += [b, b + ups[i] * hgt(i) * (1 if i % 3 == 0 else .74) - G[i] * (.05 + .3 * hgt(i))]; U += [(k * .09, 0), (k * .09, 1)]; at += [X[i]] * 2
        for k in range(len(idx) - 1): F.append((2 * k, 2 * k + 1, 2 * k + 3, 2 * k + 2))
        W.put(V, F, U, np.tile([.7, 1.], len(idx)), skin, at)
        for k, i in enumerate(idx):
            if i % 3 == 0: b = X[i] + ups[i] * r[i] * th[i]; Q.spike([b, b + ups[i] * hgt(i) * .6 - G[i] * .03, b + ups[i] * hgt(i) * 1.12 - G[i] * (.06 + .32 * hgt(i))], .009, 4, skin, X[i], C=.55, steps=2)
        for m in (-1, 1):  # frills at the cheeks, whiskers, horns
            root = g(m * .09, -.05, -.01); tips = [root + unit(A(m * 1., -.55 + .1 * q, .75 - .42 * q)) * (.2 - .018 * abs(q - 1.5)) for q in range(5)]
            for q in range(5): Q.spike([root + A(0, 0, .03 - .016 * q), mix(root, tips[q], .55) + A(m * .012, 0, .0), tips[q]], .008, 4, 5, C=.6, steps=2)
            for q in range(4): W.put([root + A(0, 0, .03 - .016 * q), tips[q], mix(root, mix(tips[q], tips[q + 1], .5), .8), tips[q + 1], root + A(0, 0, .014 - .016 * q)], [(0, 1, 2), (0, 2, 4), (4, 2, 3)], [(.1, 0), (0, 1), (.5, .8), (1, 1), (.9, 0)], [.7, 1, .8, 1, .7], 5)
            Q.spike([g(m * .055, -.03, .07), g(m * .09, -.12, .13), g(m * .085, -.24, .14), g(m * .1, -.32, .2)], .02, 7, 5, C=np.linspace(1, .35, 13)); B.heap('Skin@accent').loft(bend([g(m * .035, .33, -.02), g(m * .1, .42, -.01), g(m * .15, .4, -.1), g(m * .22, .46, -.16)], 5), np.linspace(.008, .0015, 16), 5, 5, C=.9)
        W2 = B.heap('Creatures_Fin@accent')  # the end of the tail
        for s_ in (-1, 1): W2.card(X[4], unit(A(0, -1, .75 * s_)), (1, 0, 0), .34, .2, 3, skin, X[1], C=.9, curl=0, widths=(.3, .9, 1, .5))
    if n == 4:
        for m in (-1, 1):
            Q0 = B.heap('Bone'); Q0.spike([g(m * .055, .19, -.045), g(m * .105, .27, -.085), g(m * .12, .39, -.05), g(m * .095, .47, .05)], .026, 9, 5, C=np.linspace(.6, 1.1, 17), steps=5, power=.6)
            for q in range(4): Q.spike([g(m * (.062 + .012 * q), .02 - .05 * q, .062 - .012 * q), g(m * (.085 + .014 * q), -.03 - .05 * q, .1 - .015 * q), g(m * (.1 + .016 * q), -.09 - .05 * q, .115 - .02 * q)], .02 - .002 * q, 6, 5, C=np.linspace(.9, .4, 9))
        Sh = B.heap('Horn@accent')
        for i in range(6, len(X) - 4, 2):  # plates on the back
            for q in ((0,) if i % 4 else (-.62, .62)): k = unit(ups[i] * math.cos(q) + side[i] * math.sin(q)); p = X[i] + k * r[i] * 1.0; Sh.leaf(p + G[i] * .045 - k * .006, -G[i] + k * .16, k, .15 * (.4 + 4 * r[i]), .75 * r[i], 3, skin, X[i], C=1., curl=-.35, shape=(.7, 1, .75, .15), fold=.42)
    if wings:
        for s_, (a, b) in ((-1, (17, 18)), (1, (19, 20))): leather_wing(B, J[a], J[b], s_, a, b, 1.0, .62, 'Creatures_Fin@accent', 'Scales@coat', fingers=4 + n % 2, fan=(-15, 88), droop=.38, bone='Scales@light')
    B.finish(('Creatures/SerpentWinged_%d' % {3: 1, 2: 2, 1: 3}[n]) if wings else 'Creatures/Serpent_%d' % n)

def leather_wing(B, a, b, m, ja, jb, span, deep, skin_mat, arm_mat, fingers=4, feather=False, thick=.03, claw=True, C=.9, fan=(8, 126), droop=0., bone=None):
    """A wing of skin between long fingers: from a over the wrist b outwards. m: which side."""
    out = A(m, 0, 0); H = B.heap(arm_mat); wrist = b + A(0, .06, .03); H.loft(bend([a, mix(a, wrist, .5) + A(0, .035, .01), wrist], 4), thick * np.array([1.25, 1.1, .85, .7, .62, .6, .62, .8]), 7, ja, C=.8)
    tips = []; n = fingers; H = B.heap(bone or arm_mat); root = a + A(0, -.02, -.01)
    for i in range(n): t = i / (n - 1); an = math.radians(fan[0] + (fan[1] - fan[0]) * t ** 1.1); L = span * (.6 - .12 * t) + deep * .12 * t; tips.append(wrist + A(m * math.cos(an) * L, -math.sin(an) * L * (deep / .55 if not droop else 1), .02 - .05 * t - droop * L))
    B_ = [bend([wrist, mix(wrist, q, .5) + A(0, .035 * (1 - i / n), .035 + .16 * droop), q], 5) for i, q in enumerate(tips)]
    for i, q in enumerate(B_): H.loft(q, thick * np.linspace(.62, .16, len(q)) * (1 + .45 * np.exp(-((np.linspace(0, 1, len(q)) - .42) / .06) ** 2)), 6, jb, C=np.linspace(1., .7, len(q)))
    if claw: B.heap('Horn').spike([wrist + A(0, .01, .0), wrist + A(m * .01, .06, .02), wrist + A(m * .025, .085, -.03)], thick * .55, 6, jb, C=np.linspace(.9, .4, 9))
    M = B.heap(skin_mat); k = 11; back = bend([a + A(0, 0, 0), root + A(m * .02, -deep * .4, -.01 - deep * droop * .5), root + A(m * .03, -deep * .62, -.02 - deep * droop * 1.1)], 5)
    def web(P, Q, sk, c=.0, sag=.03, edge=.18, steps=4, w1=None):
        V = []; U = []; F = []; n_ = len(P); W = []
        for i in range(n_):
            for s in range(steps + 1): t = s / steps; f = i / (n_ - 1); p = mix(P[i], Q[i], t); mid = 4 * t * (1 - t); in_ = mix(P[0], Q[0], t) - p; p = p + in_ * mid * edge * f ** 3 + A(0, 0, -sag * mid * f); V.append(p); U.append((t, f * .9)); W.append(sk(p))
        for i in range(n_ - 1):
            for s in range(steps): a_ = i * (steps + 1) + s; F.append((a_, a_ + 1, a_ + steps + 2, a_ + steps + 1))
        M.put(V, F, U, C * np.array([.75 + .25 * (1 - abs(2 * u - 1)) * v + .1 * (1 - v) for u, v in U]), jb if sk is None else W_(sk), V)
    W_ = lambda sk: (lambda p: arm(p))
    def arm(p): t = np.clip(((p - a) @ out) / max((wrist - a) @ out, 1e-6), 0, 1.6); f = smooth(t, .55, 1.1); W = np.zeros((len(p), B.n)); W[:, ja] = 1 - f; W[:, jb] = f; return W
    for i in range(n - 1): web(B_[i], B_[i + 1], lambda p: 0)
    line = bend([wrist, mix(wrist, a, .5) + A(0, .03, .005), a], 5); web(B_[-1], back, lambda p: 0, sag=.04, edge=.12); M.put(list(line) + [wrist, a + A(0, -.02, 0)], [(i, i + 1, len(line) + 1) for i in range(len(line) - 1)] , [(i * .1, 0) for i in range(len(line))] + [(0, .1), (1, .1)], .8, arm)
    if feather: pass
    return B_, wrist

MAKE = {'Serpent': (serpent, (1, 2, 3, 4)), 'SerpentWinged': (lambda i: serpent({1: 3, 2: 2, 3: 1}[i], True), (1, 2, 3))}
if __name__ == '__main__':
    for k, (f, c) in MAKE.items():
        for i in c:
            if not ARGS or k in ARGS or '%s_%d' % (k, i) in ARGS: f(i)
