"""Worms, slugs and snails. Names as arguments make only those: bl.sh Creatures_worms.py Worm_1"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *
from Creatures_serpents import spine, along

def rings(B, P, R, tail, neck, material, step, bulge, sides=20, belly=None, C=.9, flat=1., wide=1., ridge=None, floor=True, hold=None):
    """A body of rings like an earthworm's."""
    X = bend(P, 14); l = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(X, axis=0), axis=1))]); n = int(l[-1] / step) * 3; s = np.linspace(0, l[-1], n); X = np.stack([np.interp(s, l, X[:, i]) for i in range(3)], 1); t = s / s[-1]; r = np.interp(t, np.linspace(0, 1, len(R)), R); ph = np.arange(n) % 3; amp = np.array([1 - bulge, 1 + bulge * .6, 1 + bulge * .25])[ph]; k = np.arange(n) // 3; amp = amp * (1 + .035 * np.cos(k * 2.3))
    if floor: X[:, 2] = np.where(X[:, 1] < .02, np.minimum(X[:, 2] * 0 + r * flat * .97, r * flat * .97), X[:, 2])
    sk = along(B, tail, neck); sec = (lambda a, i: amp[i] * (1 + (ridge(a, t[i], k[i]) if ridge else 0))); o, rows, c, at = sweep(B, X, r, material, sk, None, sides, wide=wide, thin=flat, section=sec, C=lambda a, i: C * np.array([.5, 1., .88])[ph[i]] * (.72 + .28 * smooth(np.abs((a + math.pi) % math.tau - math.pi), .4, 2.4)) * (1 + .12 * noise(np.stack([np.sin(a) * 2, np.cos(a) * 2, np.full(len(a), t[i] * 14)], 1), 3)))
    if belly: val = np.abs((rows[1] + math.pi) % math.tau - math.pi) - 2.15; cutline(o, lambda q, m: val, belly); e = len(o.data.vertices) - len(c); c = np.concatenate([c, np.full(e, .8)]); Q = co(o)[len(at):]; at = np.concatenate([at, X[np.array([np.abs(X - q).sum(1).argmin() for q in Q], int)]]) if e else at
    B.part(o, sk, c, at); return X, r, t, sk

def worm(n):
    B = Body('worm', .0075, 310 + n); J = B.J; neck = [1, 2, 3, 4, 5]; tail = list(range(6, 16)); H = J[5]; d = unit(J[5] - J[4]); u = unit(np.cross((1, 0, 0), d)); u = u if u[2] > 0 else -u; M = {1: 'SkinRough@coat', 2: 'Hide@coat', 3: 'Chitin@coat'}[n]; T = B.heap('Bone'); K = B.heap('Horn'); face = unit(A(0, 1, .18)); w = A(1, 0, 0); v = unit(np.cross(w, face)); v = v if v[2] > 0 else -v; q = np.random.RandomState(n)
    P = np.concatenate([spine(B, tail, neck[:-1], None), [H - face * .08]]); R = {1: [.03, .1, .14, .165, .185, .2, .205, .205, .2, .19, .18, .185, .2], 2: [.012, .05, .09, .13, .165, .185, .19, .185, .17, .15, .14, .145, .15], 3: [.02, .08, .13, .165, .19, .2, .205, .2, .195, .185, .175, .175, .18]}[n]
    X, r, t, sk = rings(B, P, np.array(R), tail, neck, M, {1: .05, 2: .07, 3: .085}[n], {1: .055, 2: .03, 3: .07}[n], 20, belly=M.replace('coat', 'light') if n != 1 else None, ridge={1: None, 2: lambda a, t_, k: .1 * np.exp(-(((a + math.pi) % math.tau - math.pi) / .22) ** 2) * (k % 2), 3: lambda a, t_, k: .05 * np.exp(-((np.abs((a + math.pi) % math.tau - math.pi) - .8) / .2) ** 2)}[n]); G = np.gradient(X, axis=0); G /= np.linalg.norm(G, axis=1, keepdims=True); up = A(0, 0, 1.); ups = []
    for g_ in G: up = unit(up - g_ * (up @ g_)); ups.append(up)
    c = H + face * .05
    if n in (1, 3):  # a round maw with rows of teeth that point inwards
        k = 1. if n == 1 else .92; B.egg(H + face * .0, (.215 * k, .215 * k, .2), k=.03, skin=5).egg(H - d * .08, (.19, .19, .19), k=.05, skin=(4, 5)); m = 12; lips = 6 if n == 1 else 4
        for i in range(lips): a = i / lips * math.tau + (.5 if n == 3 else 0); o_ = w * math.sin(a) + v * math.cos(a); B.tube([H + o_ * .15 + face * .06, H + o_ * .19 + face * .16, H + o_ * (.155 if n == 1 else .13) + face * (.24 if n == 1 else .27)], [.075, .06, .035 if n == 1 else .02], k=.035, skin=5, steps=3)
        B.tube([H + face * .4, H + face * .18, H - face * .02, H - d * .14], [.17, .145, .115, .05], k=.02, skin=5, op='cut', steps=3); mouth = B.prims[-1]['d']
        for ring_, (y, rr, cnt, L, s_) in enumerate(((.17, .148, 16, .075, .0145), (.095, .135, 14, .065, .013), (.02, .118, 12, .055, .012))):
            for i in range(cnt): a = (i + .5 * ring_) / cnt * math.tau; o_ = w * math.sin(a) + v * math.cos(a); p = H + face * y + o_ * rr; T.spike([p + o_ * .02, p + face * .02 - o_ * L * .5, p - face * .015 - o_ * L], s_, 5, 5, C=np.linspace(.65, 1.1, 5), steps=2)
        if n == 3:  # four hooked jaws, bristles
            for i in range(4): a = i * math.pi / 2 + math.pi / 4; o_ = w * math.sin(a) + v * math.cos(a); K.spike([H + o_ * .19 + face * .06, H + o_ * .27 + face * .2, H + o_ * .2 + face * .37, H + o_ * .05 + face * .42], .045, 8, 5, C=np.linspace(.6, .12, 13), power=.65)
            for i in range(6, len(X) - 6, 6):
                for s in (-1, 1): sd = np.cross(ups[i], G[i]) * s; o_ = unit(sd * .9 + ups[i] * .35); K.spike([X[i] + o_ * r[i] * .97, X[i] + o_ * (r[i] + .035) - G[i] * .03, X[i] + o_ * (r[i] + .05) - G[i] * .08], .017, 5, sk, X[i], C=np.linspace(.7, .2, 5), steps=2)
        else: hp = [X[i] + (np.cross(ups[i], G[i]) * math.sin(a) + ups[i] * math.cos(a)) * r[i] for i in range(8, len(X) - 4, 2) for a in q.uniform(-1.8, 1.8, 3)]; ih = [X[i] for i in range(8, len(X) - 4, 2) for _ in range(3)]; B.heap('Horn').hairs(hp, [unit(a - b) for a, b in zip(hp, ih)], .035, .0022, (0, -.3, 0), sk, C=.4)
        E_ = B.heap('Glaze@eyes')
        if n == 1: [B.egg(H + (w * math.sin(a) + v * math.cos(a)) * .2 + face * .02, .035, k=.02, skin=5) for a in np.arange(9) * .7]
    else:  # an old head like an eel's, with nine gill holes on each side
        g = lambda x, y, z: H + w * x + face * y + v * z; B.egg(g(0, .02, .0), (.14, .16, .12), k=.04, skin=5).egg(H - d * .08, (.145, .145, .15), k=.06, skin=(4, 5)).tube([g(0, .1, .02), g(0, .25, .01), g(0, .36, -.01)], [.12, .095, .06], k=.04, skin=5, steps=3, flat=((0, 0, 1), .75)).tube([g(0, .02, -.07), g(0, .18, -.115), g(0, .31, -.13)], [.1, .08, .05], k=.03, skin=5, steps=3, flat=((0, 0, 1), .6)).tube([g(0, .1, -.05), g(0, .25, -.06), g(0, .45, -.065)], [.085, .085, .075], k=.008, skin=5, op='cut', flat=((0, 0, 1), .42), steps=3); mouth = B.prims[-1]['d']; E = B.heap('Glow@eyes')
        for s in (-1, 1):
            B.tube([g(s * .05, .0, .125), g(s * .1, .09, .105), g(s * .06, .2, .07)], [.025, .036, .02], k=.03, skin=5, steps=3).egg(g(s * .105, .1, .06), (.03, .035, .025), k=.012, skin=5, op='cut'); E.eye(g(s * .098, .1, .058), .027, w * s * .9 + face * .5, 5, pupil=.5, slit=.25)
            for i in range(9): t_ = i / 8; k = min(range(len(X)), key=lambda j: np.linalg.norm(X[j] - mix(H - d * .1, J[2], t_))); sd = np.cross(ups[k], G[k]) * s; p = X[k] + unit(sd + ups[k] * .12) * r[k] * .985; B.heap('Creatures_Flesh').loft([p + ups[k] * z for z in (-.036, -.02, 0, .02, .036)], np.array([.004, .014, .018, .014, .004]), 6, sk, X[k], C=.5, wide=.5); B.heap('SkinRough@coat').leaf(p + G[k] * .022 + sd * .004, -G[k] + sd * .55, sd, .055, .085, 2, sk, X[k], C=.9, shape=(1, .8, .3))
            for i in range(9): x = .07 - .0035 * i; y = .13 + .026 * i; T.spike([g(s * x, y, -.02), g(s * x, y + .01, -.045), g(s * x * .92, y, -.075 - .02 * (i in (2, 6)))], .009, 5, 5, C=np.linspace(.7, 1.1, 5), steps=2); T.spike([g(s * x * .9, y - .015, -.1), g(s * x * .9, y - .008, -.075), g(s * x * .82, y - .015, -.05)], .0085, 5, 5, C=np.linspace(.7, 1.1, 5), steps=2)
            for i in range(3): L = B.heap(M); L.loft(bend([g(s * (.06 + .02 * i), .22 - .08 * i, -.13), g(s * (.1 + .03 * i), .24 - .08 * i, -.2), g(s * (.08 + .04 * i), .2 - .08 * i, -.28)], 3), np.linspace(.011, .002, 7), 5, 5, C=.8)
        for i in range(6, len(X) - 8, 3): F = B.heap('Creatures_Fin@coat'); F.card(X[i] + ups[i] * r[i] * .95, ups[i] - G[i] * .7, np.cross(ups[i], G[i]), .1 + .05 * math.sin(i), .13, 1, sk, X[i], C=np.repeat([.7, 1.], 2))
    B.carve({1: 4200, 2: 4600, 3: 4400}[n], M, lambda c_, m: c_ + m * (.005 * fbm(c_ * 13, 4, 3) - .006 * np.exp(-(np.sin(((c_ - H) @ d) * 70 + noise(c_ * 5, 4)) / .3) ** 2) * (n == 1) + (.005 * smooth(cells(c_ * 18, 5)[1], 0, .3) if n != 1 else 0))[:, None], lambda c_, m: .72 + .2 * fbm(c_ * 7, 3, 2) + .1 * m[:, 2], split=[('Creatures_Flesh', lambda c_, m: .012 - mouth(c_))], cavity=.5)
    B.finish('Creatures/Worm_%d' % n, reach=.3)

def slug(n, shell=0):
    B = Body('slug', .0075, 320 + n + shell * 5); J = B.J; neck = [1, 2, 3]; tail = [4, 5, 6, 7]; H = J[3]; sk = along(B, tail, neck); M = 'Slime@coat' if n != 2 or shell else 'Slime@coat'; q = np.random.RandomState(n); leech = n == 2 and not shell; E = B.heap('Glaze@eyes'); L_ = 'Slime@light'
    if not leech:
        B.tube([J[7] + (0, -.14, -.21), J[7] + (0, .02, -.16), J[6] + (0, 0, -.09), J[5] + (0, 0, -.04), J[4] + (0, 0, -.0), J[0], J[1] + (0, .02, 0), J[2], H], [.02, .07, .13, .175, .21, .22, .19, .155, .13], k=.05, skin=sk, steps=5, flat=((1, 0, 0), 1.08)); B.egg((0, -.3, .035), (.27, .75, .04), k=.05, skin=sk).egg((0, .22, .05), (.2, .2, .045), k=.06, skin=sk).egg(H + (0, .05, -.03), (.12, .13, .1), k=.05, skin=3).egg((0, .23, .16), (.13, .12, .13), k=.09, skin=sk)
        if n != 2 and not shell: B.egg((0, -.1, .36), (.19, .27, .12), (-6, 0, 0), k=.02, skin=0)  # the mantle
        B.egg(H + (0, .17, -.06), (.055, .06, .035), k=.02, skin=3, op='cut'); mouth = B.prims[-1]['d']
        for s in (-1, 1):
            tip = H + A(s * .16, .16, .27); B.tube([H + A(s * .06, .06, .06), H + A(s * .1, .1, .17), tip], [.042, .026, .024], k=.03, skin=3, steps=4).egg(tip, .038, k=.015, skin=3); E.eye(tip + A(s * .008, .016, .008), .032, (s * .35, 1, .1), 3, pupil=.5, slit=.3); B.tube([H + A(s * .06, .13, -.02), H + A(s * .1, .22, .0), H + A(s * .13, .28, -.05)], [.026, .017, .016], k=.02, skin=3, steps=3)
    else:  # a leech rears up on its hind sucker: a round mouth with three saws of teeth
        B.tube([J[7] + (0, -.02, -.2), J[7] + (0, .02, -.13), J[6] + (0, 0, -.05), J[5] + (0, 0, .0), J[4], J[0], J[1], J[2], H, H + (0, .08, .02)], [.12, .08, .13, .19, .225, .22, .185, .15, .135, .15], k=.03, skin=sk, steps=5, flat=((1, 0, 0), 1.25)).egg(H + (0, .15, .02), (.14, .12, .125), k=.02, skin=3, op='cut'); mouth = B.prims[-1]['d']; T = B.heap('Bone'); hf = A(0, 1, .1)
        for j in range(3):
            a = j * 2.094; o_ = A(math.sin(a), 0, math.cos(a)); c = H + (0, .06, .02); [T.spike([c + o_ * (.03 + .013 * i), c + o_ * (.03 + .013 * i) * .8 + A(0, .045 + .01 * math.sin(i * .5), 0)], .009, 4, 3, C=[.7, 1.1], steps=1) for i in range(7)]; B.heap('Creatures_Flesh').loft([c + o_ * .02 - (0, .01, 0), c + o_ * .07 + (0, .012, 0), c + o_ * .12 - (0, .0, 0)], [.018, .025, .015], 6, 3)
        [T.spike([H + A(math.sin(a) * .145, .09, .02 + math.cos(a) * .13), H + A(math.sin(a) * .12, .13, .02 + math.cos(a) * .105)], .011, 4, 3, C=[.6, 1.], steps=1) for a in np.arange(18) * .349]; [E.eye(H + A(x, .03 + .02 * abs(x) * 5, .125 - abs(x) * .25), .013, (x * 3, .7, 1), 3, pupil=.4) for x in (-.09, -.04, .04, .09)]
    axis = lambda c: c[:, 1]
    def shape(c, m):
        sd = np.abs(c[:, 0]); low = smooth(.09 - c[:, 2], 0, .05); f1, f2, _ = cells(c * [15, 9, 15], 3); d = .004 * fbm(c * 12, 3, 2)
        if leech: d = d + .009 * np.sin(c[:, 1] * 105 + .8 * noise(c * 6, 2)) * smooth(c[:, 2], .02, .08)
        elif n == 3 and not shell: d = d + .02 * smooth(.42 - f1, 0, .3) * smooth(m[:, 2], -.2, .4)
        else: d = d + (.008 * smooth(f2, 0, .3) - .005) * (1 - low) * (1 - .8 * (np.abs(c[:, 1] + .1) < .24) * (c[:, 2] > .33) * (n != 2)) + .003 * np.sin(c[:, 1] * 60) * low
        return c + m * d[:, None]
    B.carve({0: 7600, 1: 6200}[min(1, shell)], M, shape, lambda c, m: (.5 + .5 * smooth(-m[:, 2], -.7, .5)) * (1 + .25 * fbm(c * [8, 3, 8], 3, 5)), split=[('Creatures_Flesh', lambda c, m: .008 - mouth(c)), (L_, lambda c, m: np.where(c[:, 2] < .085, .075 - c[:, 2] + .012 * np.sin(c[:, 1] * 30), -1))] + ([('Slime@accent', lambda c, m: np.where(m[:, 2] > -.2, .32 - np.abs(np.sin(np.abs(c[:, 0]) * 24 + .6 * noise(c * [4, 7, 4], 3))) - .02, -1))] if leech or n == 1 and not shell else []), cavity=.45); o = B.last
    if n == 3 and not shell:  # soft horns with stings on the back
        S = B.heap('Skin@light')
        for a, m in zip(*scatter(o, 62, lambda c, m: (m[:, 2] > .15) * (c[:, 1] < .12) * (c[:, 2] > .15), 4, .07)): L = q.uniform(.08, .17); w = unit(m + A(0, -.5, .3)); S.loft(bend([a - m * .02, a + w * L * .5, a + w * L + A(0, 0, .02)], 3), np.interp(np.linspace(0, 1, 7), [0, .4, .8, 1], [.022, .017, .012, .002]), 6, None, a, C=np.linspace(.5, 1.1, 7))
    if n == 1 and not shell or n == 3:  # slime that drips and strings
        Dr = B.heap('Slime@light'); [Dr.loft(bend([H + A(x, .17, -.075), H + A(x, .19, -.12), H + A(x, .18, -.17 - .06 * abs(x) * 10)], 2), [.01, .004, .005, .01, .003], 5, 3) for x in (-.04, .0, .035)]; [Dr.loft([(x, y, .002), (x, y, .012), (x, y, .02)], [r_, r_ * .8, r_ * .1], 8, 0, wide=1.6) for x, y, r_ in [(q.uniform(-.3, .3), q.uniform(-1., .3), q.uniform(.03, .07)) for _ in range(9)]]
    if shell:
        S = 'Shell@light'; turns = {1: 3.1, 2: 2.6, 3: 3.5}[shell]; N_ = 74; V = []; F = []; U = []; C = []; m = 16; c0 = A(0, -.2, .47)
        for i in range(N_):
            t = i / (N_ - 1); a = t * turns * math.tau; k = math.exp(-1.02 * t * turns / 1.35); R_ = .29 * k; r_ = (.185, .185, .225)[shell - 1] * k * (1 + .035 * (i % 3 == 0) + .02 * math.sin(i * 1.9)); s = 1; cx = .0 + .16 * (1 - k); c = c0 + A(cx * (1.4, 2.6, 2.7)[shell - 1], math.cos(a - .9) * R_, math.sin(a - .9) * R_)
            for j in range(m): b = j / m * math.tau; o_ = A(0, math.cos(a - .9), math.sin(a - .9)); rr = r_ * (1 + (.12 * max(0, math.cos(b)) ** 6 if shell == 2 else 0)); V.append(c + o_ * math.cos(b) * rr + A(1, 0, 0) * math.sin(b) * rr * 1.02); U.append((b * r_, a * R_)); C.append((.65 + .35 * (i % 3 != 0)) * (.75 + .3 * noise(np.array([[b * 1.2, a * 2.2, 0]]), 3)[0]))
        for i in range(N_ - 1):
            for j in range(m): F.append((i * m + j, (i + 1) * m + j, (i + 1) * m + (j + 1) % m, i * m + (j + 1) % m))
        F.append(tuple(range((N_ - 1) * m, N_ * m))[::-1]); H_ = B.heap('Shell@shell'); H_.put(V, F, U, C, 0); lip = [mix(V[j], np.mean(V[:m], 0), -.06) for j in range(m)]; H_.loft(np.array(lip + lip[:1]), .024, 6, 0, C=1.1)
        if shell == 2: K = B.heap('Horn'); [K.spike([c0 + A(0, math.cos(a) * .44, math.sin(a) * .44), c0 + A(.0, math.cos(a - .1) * .53, math.sin(a - .1) * .53), c0 + A(.0, math.cos(a - .25) * .59, math.sin(a - .25) * .59)], .032, 6, 0, C=np.linspace(.8, .3, 5), steps=2) for a in np.linspace(.35, 2.9, 7)]
        if shell == 3:  # the shell is old: grown over with barnacles and weed
            Rg = B.heap('Moss'); Bn = B.heap('Bone')
            for i in range(26): r_, j = q.randint(3, 34), q.randint(m); p = V[r_ * m + j]; d_ = unit(p - np.mean(V[r_ * m:r_ * m + m], 0)); (Bn.loft([p - d_ * .02, p + d_ * .02, p + d_ * .034, p + d_ * .014], [.034, .026, .018, .008], 7, 0, C=[.6, .9, 1., .25]) if i % 2 else [Rg.leaf(p, d_ * .3 + A(q.uniform(-.5, .5), q.uniform(-.5, .5), -.8), d_, .17, .034, 3, 0, C=.8, both=True) for _ in range(3)])
        T = B.heap('Slime@accent')  # long hairy feelers around its mouth, from the old tale
        for i in range(8): a = (i - 3.5) * .3; s = 1 if i % 2 else -1; T.loft(bend([H + A(math.sin(a) * .09, .12, -.07), H + A(math.sin(a) * .2, .3, -.12 + .02 * s), H + A(math.sin(a) * .34, .44, -.27), H + A(math.sin(a) * .5, .5 + .05 * s, -.41 + .02 * i % 3), H + A(math.sin(a) * .62, .62, -.42)], 4), np.linspace(.026, .004, 17), 6, 3, C=np.linspace(.6, 1., 17))
    B.finish('Creatures/%s_%d' % (('Snail', shell) if shell else ('Slug', n)), reach=.3)

MAKE = {'Worm': (worm, 3), 'Slug': (slug, 3), 'Snail': (lambda i: slug(1, i), 3)}
if __name__ == '__main__':
    for k, (f, c) in MAKE.items():
        for i in range(1, c + 1):
            if not ARGS or k in ARGS or '%s_%d' % (k, i) in ARGS: f(i)
