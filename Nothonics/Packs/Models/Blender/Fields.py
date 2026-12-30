"""Fallen wood, roots, fields, gardens, pots, garlands and webs. Paint the leaves first with Foliage.py.
    bash bl.sh Fields.py [Log Stump_2 …]
Slots: @leaf, @grass, @bloom, @cap, @main @accent (flags of the garlands)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Shrubs import *
VERSIONS = dict(Roots=4, Log=4, Stump=4, LogPile=4, Grain=4, Vegetables=5, Vines=3, MushroomBed=3, PottedPlant=5, Garland=4, Web=4, Seedling=2)
RIND = 'Plants_Mushroom'
# ---------------------------------------------------------------- wood on the ground
def trunk(B, pts, radii, bark, sides=14, lump=.06, ph=None, color=1.):
    ph = rnd(0, 9) if ph is None else ph; return B.tube(pts, radii, bark, sides, lambda a, l, p: 1 + lump * np.sin(3 * a + l * 1.7 + ph) + lump * .6 * np.sin(5 * a - l * 2.6 + ph * 2) + lump * .4 * np.sin(9 * a + l * 6), color)
def end(B, V, at, n, m='WoodEnd', hollow=0., color=1.):
    """Closes a trunk: a cut with rings, or a hollow one with a dark inside."""
    r = V[:-1]; at = A3(at); n = unit(n); x = unit(np.cross(n, [.1, .2, 1.])); y = np.cross(n, x); k = len(r); U = lambda q: np.stack([(q - at) @ x, (q - at) @ y], 1) + .5; F = lambda f: f if np.dot(np.cross(r[1] - r[0], at - r[0]), n) > 0 else f[:, ::-1]; j = np.arange(k); j1 = (j + 1) % k
    if not hollow: B.put(m, np.concatenate([r, [at + n * .004]]), n, np.concatenate([U(r), [[.5, .5]]]), F(np.stack([j, j1, j * 0 + k], 1)), color); return
    i = at + (r - at) * hollow; d = i * .8 + at * .2 - n * hollow * np.linalg.norm(r[0] - at) * 1.8; B.put(m, np.concatenate([r, i]), n, U(np.concatenate([r, i])), F(np.concatenate([np.stack([j, j1, j1 + k], 1), np.stack([j, j1 + k, j + k], 1)])), .8 * color); B.put('WoodDark', np.concatenate([i, d, [at - n * hollow * np.linalg.norm(r[0] - at) * 1.9]]), np.concatenate([unit(at - i), unit(at - d), [n]]), U(np.concatenate([i, d, [at]])), F(np.concatenate([np.stack([j, j1, j1 + k], 1), np.stack([j, j1 + k, j + k], 1), np.stack([j + k, j1 + k, j * 0 + 2 * k], 1)])), np.concatenate([np.full(k, .5), np.full(k, .16), [.1]]))
def splinters(B, V, at, n, L, m='WoodPale'):
    """The end of a trunk that broke."""
    r = V[:-1]; at = A3(at); n = unit(n); k = len(r)
    for j in range(k): a, b = r[j], r[(j + 1) % k]; q = L * rnd(.25, 1.) ** 2.2 + .03; t = (a + b) / 2 * .86 + at * .14 + n * q; c = (a + b) / 2 * .55 + at * .45 + n * q * .15; f = unit(np.cross(b - a, n)); f = f if np.dot(f, (a + b) / 2 - at) > 0 else -f; B.put(m, [a, b, t, c], [f, f, f, -f + n], [(0, 0), (.08, 0), (.04, q), (.04, 0)], [(0, 1, 2), (1, 0, 2), (1, 3, 2), (3, 0, 2)], [.8, .8, 1, .7])
    x = unit(np.cross(n, [.1, .2, 1.])); B.put(m, np.concatenate([r * .75 + at * .25, [at]]), n, np.concatenate([np.stack([(r - at) @ x, (r - at) @ np.cross(n, x)], 1), [[0, 0]]]), [q for i in range(k) for q in ((i, (i + 1) % k, k), ((i + 1) % k, i, k))], .55)
def along(P):
    """Texture coordinates for a grid of points, in meters along the surface both ways. Laid on from one side instead, a texture is
    smeared into stripes wherever the surface turns away from that side."""
    u = np.concatenate([np.zeros_like(P[:1, :, 0]), np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=-1), 0)]); v = np.concatenate([np.zeros_like(P[:, :1, 0]), np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=-1), 1)], 1); return np.stack([u, v], -1) + P[0, 0, :2]
def mossy(B, fn, nu, nv, seed, amount=.0, thick=.03, scale=2.4, m='Moss'):
    """Moss over a surface: it dips under the bark where it does not grow, so its rim is ragged. fn(u, v) gives points and normals."""
    a, b = np.meshgrid(np.linspace(0, 1, nu + 1), np.linspace(0, 1, nv + 1), indexing='ij'); P, N = fn(a, b); k = .75 * fbm(P.reshape(-1, 3) * scale + seed, 3, 5).reshape(a.shape) + amount + .35 * (N[..., 2] - .7) - .6 * smooth(np.abs(b * 2 - 1), .75, 1) - .75 * smooth(np.abs(a * 2 - 1), .5, 1); h = np.clip(k * 2.2, -1, 1) * thick; V = P + N * h[..., None]; keep = k > -.22; i, j = np.meshgrid(np.arange(nu), np.arange(nv), indexing='ij'); i, j = i.ravel(), j.ravel(); ok = keep[i, j] | keep[i + 1, j] | keep[i, j + 1] | keep[i + 1, j + 1]; i, j = i[ok], j[ok]
    if not len(i): return
    q = i * (nv + 1) + j; w = nv + 1; g = unit(np.cross(np.gradient(V, axis=0), np.gradient(V, axis=1))); g *= np.sign((g * N).sum(-1, keepdims=True)); F = np.concatenate([np.stack([q, q + w, q + w + 1], 1), np.stack([q, q + w + 1, q + 1], 1)]); v = V.reshape(-1, 3); e = np.cross(v[F[0, 1]] - v[F[0, 0]], v[F[0, 2]] - v[F[0, 0]]); F = F if np.dot(e, N.reshape(-1, 3)[F[0, 0]]) > 0 else F[:, ::-1]; B.put(m, v, unit(g + N).reshape(-1, 3), along(P).reshape(-1, 2), F, np.clip(.8 + .4 * k, .55, 1).reshape(-1))
def over(P, R, half_=1.15, lift=.0, lean=0.):
    """The upper side of a lying trunk, for mossy()."""
    P, R = A3(P), np.broadcast_to(A3(R), (len(P),)); x = np.linspace(0, 1, len(P))
    def fn(a, b): c = np.stack([np.interp(a, x, P[:, k]) for k in range(3)], -1); r = np.interp(a, x, R); T = unit(P[-1] - P[0]); s = unit(np.cross(Z, T)); u = np.cross(T, s); g = (b * 2 - 1) * half_ + lean; n = s * np.sin(g)[..., None] + u * np.cos(g)[..., None]; return c + n * (r + lift)[..., None], n
    return fn
def twigs(B, p, d, L, r, bark, k=0): P = curve([p, p + d * L * .5 + rng.normal(size=3) * L * .06, p + d * L + rng.normal(size=3) * L * .12], 2); V = B.tube(P, np.linspace(r, r * .5, 5), bark, 6, color=.9); end(B, V[-1], P[-1], P[-1] - P[-2], 'WoodPale')
def Log(n):
    B = Build(); bark = ['BarkOak', 'BarkBirch', 'BarkDead', 'BarkPine'][n - 1]; R0, R1 = [(.34, .27), (.20, .15), (.42, .34), (.27, .22)][n - 1]; x = np.linspace(-2, 2, 15); s = (x + 2) / 4; R = lerp(R0, R1, s) + (.10 * np.exp(-s * 12) if n != 4 else 0); y = .06 * np.sin(x * 1.1 + n); z = R * .86 + .02 * np.sin(x * 2 + n) - .02; P = np.stack([x, y, z], 1); V = trunk(B, P, R, bark, 14, .06 if n != 3 else .10)
    if n == 1: end(B, V[0], P[0], (-1, 0, 0)); splinters(B, V[-1], P[-1], (1, 0, .05), .45)
    if n == 2: splinters(B, V[0], P[0], (-1, 0, .1), .25); end(B, V[-1], P[-1], (1, 0, 0))
    if n == 3: end(B, V[0], P[0], (-1, 0, 0), 'WoodOld', .72); end(B, V[-1], P[-1], (1, 0, 0), 'WoodOld', .66)
    if n == 4: end(B, V[0], P[0], (-1, 0, 0)); end(B, V[-1], P[-1], (1, 0, 0))
    for q, a, L, r in [[(4, .8, .55, .09), (8, -1.0, .8, .08), (11, .1, .45, .06)], [(3, .9, .35, .04), (7, -.5, .5, .045), (9, .8, .6, .04), (12, -1.1, .4, .03)], [(6, 1.1, .35, .13), (10, -.3, .3, .10)], [(5, .5, .10, .06), (8, -.9, .10, .06), (11, .9, .09, .05)]][n - 1]: d = unit([.25, math.sin(a), math.cos(a)]); twigs(B, P[q] + d * R[q] * .8, d, L, r, bark)
    B.dim(.4, 24, .35)
    if n != 2: mossy(B, over(P, R, 1.5, .0, .15), 34, 12, 9 * n, [.02, 0, .12, -.12][n - 1], .035)
    else: mossy(B, over(P, R, 1.3, .0, -.2), 30, 8, 31, -.14, .025)
    if n in (1, 3): # shelf mushrooms and ferns
        for i in range(9): q = rng.randint(2, 13); a = rnd(.7, 1.5) * pick(-1, 1); d = A3([0, math.sin(a), math.cos(a)]); cap(B, P[q] + d * R[q] * 1.0 + [rnd(-.1, .1), 0, 0], rnd(.05, .10), .025, .2, (rnd(-9, 9), rnd(-9, 9)), 1, slot='', seg=10, skin_=SKINS[2])
    if n == 3:
        for i in range(7): d = flat(i * .9 + .3); B.card('Plants_Frond', C_('Frond')[i % 2], P[9] + Z * R[9] * .95, d * .8 + Z * .7, Z * .8 - d * .7, (.17, rnd(.4, .55)), .35, Z, .5, 1., 3, .2)
    for i in range(9): B.card(GRASS, C_('Grass')[4 + i % 4], (rnd(-1.9, 1.9), pick(-1, 1) * rnd(.25, .42) * R0 / .3, 0), Z, flat(rnd(0, 6)), (.42, .2), .1, Z, .8, .85)
    out_('Log', n, B)
def Stump(n):
    B = Build(); bark = ['BarkOak', 'BarkOak', 'BarkDead', 'BarkBirch'][n - 1]; H, R = [(.55, .36), (1.05, .34), (.75, .50), (.48, .20)][n - 1]; z = np.concatenate([[-.1, 0, .05, .12, .22], np.linspace(.34, H, 4)]) if H > .45 else np.linspace(-.1, H, 7); P = np.stack([.04 * z, .02 * np.sin(z * 3), z], 1); V = B.tube(P, R * (1 - .10 * z / H), bark, 20, flare(5, .20 + .1 * R, .75, .6, lump=.05)); top = P[-1]
    if n == 1: end(B, V[-1], top, (0, 0, 1)); B.take(place(board((.30, .10, .05), mat='WoodPale', wear=.012), (.15, .55, .02), (6, 4, 40)), place(board((.22, .08, .04), mat='WoodPale', wear=.012), (-.5, -.35, .015), (-4, 0, 130)))
    if n == 2: splinters(B, V[-1], top, (0, 0, 1), .55)
    if n == 3: end(B, V[-1], top, (0, 0, 1), 'WoodOld', .70)
    if n == 4: end(B, V[-1], top, (0, 0, 1))
    for i in range([6, 5, 8, 4][n - 1]): a = i * 1.15 + rnd(0, .4); d = flat(a); s = flat(a + 1.57); L = R * rnd(2.0, 3.0); B.tube(curve([d * R * .8 + Z * R * .55, d * R * 1.45 + Z * R * .20, d * L * .75 + s * rnd(-.12, .12) + Z * R * .06, d * L + s * rnd(-.2, .2) - Z * .1], 3), np.linspace(R * .34, R * .10, 10), bark, 7)
    B.dim(.4, 24, .35); a0 = rnd(0, 6)
    mossy(B, lambda a, b: (lambda A, h: (np.stack([.04 * h + np.cos(A) * R * (1 - .1 * h / H) * (1 + .5 * np.exp(-h / .25)), np.sin(A) * R * (1 - .1 * h / H) * (1 + .5 * np.exp(-h / .25)), h], -1), np.stack([np.cos(A), np.sin(A), .5 * np.ones_like(A)], -1) / 1.118))(a0 + a * 4.2, b * H * .95), 26, 10, 7 * n, .06, .035)
    if n == 4: # it grows again
        for i in range(5): d = flat(i * 1.3); q = d * R * .95 + Z * H * .85; B.tube([q, q + d * .1 + Z * .3, q + d * .13 + Z * .55], [.014, .01, .006], 'BarkBirch', 4); [B.card('Plants_BirchLeaf@leaf', C_('BirchLeaf')[k % 4], q + d * .06 + Z * .16 * k, Z + d * rnd(.2, .7) + rng.normal(size=3) * .3, d + Z * .3, .36, .1, d + Z, .7, 1.) for k in range(4)]
    if n in (2, 3): [shroom(B, *(flat(a)[:2] * R * rnd(1.35, 1.7)), rnd(.10, .17), .05, .045, n % 2, '@cap', .15, .2, 10) for a in (.3, .7, 2.9, 3.2, 4.6)]
    if n == 1: [cap(B, flat(a) * R * 1.02 + Z * h, r, .03, .2, (0, 0), 1, '', seg=10, skin_=SKINS[2]) for a, h, r in ((4.2, .26, .10), (4.5, .38, .12), (4.9, .30, .09))]
    for i in range(8): B.card(GRASS, C_('Grass')[4 + i % 4], flat(i * .8) * R * rnd(1.4, 1.9), Z, flat(rnd(0, 6)), (.42, .22), .1, Z, .8, .85)
    out_('Stump', n, B)
def Roots(n):
    """Thick roots that come up and go down again, 2.6 x 1.45 x 2."""
    B = Build(); bark = ['BarkOak', 'BarkDead', 'BarkOak', 'BarkPine'][n - 1]; m = [6, 5, 7, 6][n - 1]; bow = []
    for i in range(m):
        t = (i + .5) / m
        if n == 1: a, b = A3([rnd(-1.15, -.6), lerp(-.8, .8, t), -.15]), A3([rnd(.6, 1.15), lerp(.8, -.8, t) * rnd(.4, 1), -.15]); h = rnd(.45, 1.25); r = rnd(.11, .19)
        if n == 2: a = flat(i * 1.26) * [1.05, .82, 0] - Z * .15; b = -a * rnd(.3, .7) - Z * .1; h = [1.35, .7, .95, .5, .6][i]; r = [.21, .13, .16, .11, .12][i]
        if n == 3: a, b = A3([-1.15, lerp(-.75, .75, t), -.12]), A3([1.15, lerp(-.75, .75, t) + rnd(-.4, .4), -.12]); h = rnd(.25, .7); r = rnd(.08, .16)
        if n == 4: a = A3([rnd(-.2, .2), .75, rnd(.2, 1.1)]); b = A3([lerp(-1.1, 1.1, t), rnd(-.85, -.3), -.15]); h = rnd(.25, .5) + a[2]; r = rnd(.10, .18)
        s = np.cross(unit((b - a) * [1, 1, 0]), Z); P = A3(curve([a, lerp(a, b, .22) + Z * h * .75 + s * rnd(-.2, .2), lerp(a, b, .5) + Z * h + s * rnd(-.28, .28), lerp(a, b, .78) + Z * h * .55 + s * rnd(-.25, .25), b], 4)); P[:, 2] += .04 * np.sin(np.arange(len(P)) * 1.1 + i); R = r * (1.15 - .4 * np.linspace(0, 1, len(P))) * (1 + .1 * np.sin(np.arange(len(P)) * 1.7)); trunk(B, P, R, bark, 9, .07); bow.append((P, R))
        for k in range(2): # thinner ones that leave it
            q = rng.randint(4, len(P) - 4); d = unit(flat(rnd(0, 6.3)) * .9 - Z * .3); L = rnd(.4, .7); e = P[q] + d * L; e[2] = -.08; e[:2] = np.clip(e[:2], [-1.25, -.95], [1.25, .95]); B.tube(curve([P[q], P[q] + d * L * .4 + Z * .04, e], 4), np.linspace(R[q] * .55, .02, 9), bark, 5)
    for i in range(12): a = rnd(0, 6.3); p = flat(a) * [rnd(.7, 1.15), rnd(.6, .9), 0]; B.take(stone((rnd(.14, .34), rnd(.12, .28), rnd(.08, .2)), i, at=p - Z * .05, turn=rnd(0, 360)))
    B.patch('Soil', lambda a, b: (lambda A, q: (np.cos(A) * q * 1.25 * (1 + .1 * np.sin(A * 5)), np.sin(A) * q * .95 * (1 + .1 * np.sin(A * 4 + 1)), .13 * (1 - q ** 2) - .02 + .05 * fbm(np.stack([np.cos(A) * q * 3, np.sin(A) * q * 3, 0 * q], -1).reshape(-1, 3), 3, 6).reshape(q.shape) * (1 - q)))(b * math.tau, a), 6, 20, lambda a, b: (a * np.cos(b * math.tau) * 1.25, a * np.sin(b * math.tau) * .95), 1.); B.dim(.45, 24, .32)
    for i, (P, R) in enumerate(bow[:4]):
        if n != 4: mossy(B, over(P[4:-4], R[4:-4], 1.1), 14, 6, i * 5, .06, .025)
    for i in range(6): B.card(GRASS, C_('Grass')[4 + i % 4], flat(i * 1.1) * [rnd(.6, 1.), rnd(.5, .8), 0], Z, flat(rnd(0, 6)), (.42, .22), .1, Z, .8, .85)
    out_('Roots', n, B)
def LogPile(n):
    """Cut timber, 3.85 x 1.0 x 1.4, along x."""
    B = Build(); bark = ['BarkOak', 'BarkPine', 'BarkBirch', 'BarkOak'][n - 1]; logs = []
    def lay(y, z, r, L=3.85, x=0., t=0., sq=False):
        s = np.linspace(-.5, .5, 5); P = np.stack([x + s * L * math.cos(t), y + s * L * math.sin(t), z + .012 * np.sin(s * 7 + y * 9)], 1); q = rnd(.92, 1.0)
        if sq: B.take(board((L, r * 1.7, r * 1.7), (x, y, z), (rnd(-3, 3), 0, math.degrees(t)), 'WoodPale', bevel=.02, wear=.01)); return
        V = trunk(B, P if rng.rand() < .5 else P[::-1], np.linspace(r, r * q, 5), bark, 11, .035); [end(B, V[i], (lambda c: c)(V[i][:-1].mean(0)), unit(V[i][:-1].mean(0) - V[2][:-1].mean(0)), color=rnd(.85, 1.05)) for i in (0, -1)]
    if n == 1: # a stack between posts
        r = .165; rows = 5
        for k in range(rows): m = 4 - k % 2; [lay((i - (m - 1) / 2) * r * 2.02 * .92, r + k * r * 1.62, r * rnd(.88, 1.0), 3.85 * rnd(.95, 1), rnd(-.05, .05)) for i in range(m)]
        for x in (-1.35, 1.35):
            for s in (-1, 1): B.take(tube([(x, s * .56, -.1), (x + rnd(-.02, .02), s * .60, 1.45)], .045, 7, 'WoodOld'))
    if n == 2: # three great ones and a fourth
        for y, z, r in ((-.27, .26, .26), (.28, .27, .27), (.01, .74, .26)): lay(y, z, r)
        lay(-.40, 1.0, .0001) if False else None; lay(.02, 1.19, .19, 3.4, .1, .03); [B.take(place(board((.12, .16, .14), mat='WoodPale'), (x, s * .52, .06), (0, 0, 10))) for x in (-1.2, 1.2) for s in (-1, 1)]
        for x in (-1.0, 1.05): a = np.linspace(0, math.tau, 25)[:-1]; B.take(tube([(x + .01 * math.sin(q * 5), (.55 * math.cos(q) if abs(math.cos(q)) > .3 else .55 * math.cos(q)) * (1 - .32 * max(math.sin(q), 0) ** 2), .70 + .70 * math.sin(q)) for q in a], .018, 6, 'Rope', closed=True))
    if n == 3: # firewood logs laid crosswise at the ends
        for k in range(4):
            [lay((i - 2) * .20, .10 + k * .19, .095, 2.75) for i in range(5)]
        for s in (-1, 1):
            for k in range(6):
                if k % 2: [lay(q * .33, .10 + k * .185, .09, .56, s * 1.64) for q in (-1, 0, 1)]
                else:
                    for q in (-1, 1): P = [(s * 1.64 + q * .2, -.48, .10 + k * .185), (s * 1.64 + q * .2, 0, .10 + k * .185), (s * 1.64 + q * .2, .48, .10 + k * .185)]; V = trunk(B, P, .09, bark, 9, .03); end(B, V[0], P[0], (0, -1, 0)); end(B, V[-1], P[-1], (0, 1, 0))
        [lay((i - 1.5) * .20, .10 + 4 * .19, .09, 2.75) for i in range(4)]; [lay((i - 1) * .2, .10 + 5 * .19, .09, 2.7) for i in range(3)]
    if n == 4: # squared beams on sleepers, and round ones on top
        for x in (-1.3, 0, 1.3): B.take(board((.16, .98, .14), (x, 0, .07), (0, 0, rnd(-3, 3)), 'WoodOld', 'y'))
        for k in range(3): [lay((i - 1.5) * .245, .27 + k * .235, .13, 3.8 * rnd(.93, 1), rnd(-.05, .05), 0, True) for i in range(4)]
        for y in (-.24, .05, .32): lay(y, .99, .13, 3.6, rnd(-.1, .1), rnd(-.02, .02))
        lay(-.10, 1.21, .12, 3.5, .1, .02)
    B.dim(.35, 24, .3); [B.card(GRASS, C_('Grass')[4 + i % 4], (lerp(-1.8, 1.8, i / 11), pick(-1, 1) * .52, 0), Z, flat(rnd(0, 6)), (.4, .2), .1, Z, .8, .85) for i in range(12)]; out_('LogPile', n, B)
# ---------------------------------------------------------------- fields and gardens
def Grain(n):
    B = Build(); B.twin = True; cells = [[0, 1], [2, 2, 0], [0, 1, 3], [3, 0, 1]][n - 1]; H = [1.05, .95, 1.08, .95][n - 1]; rows = 9; cols = 11; ph = rnd(0, 9)
    for r in range(rows):
        for c in range(cols):
            x = lerp(-1.1, 1.1, c / (cols - 1)) + rnd(-.09, .09); y = lerp(-1.02, 1.02, r / (rows - 1)) + rnd(-.05, .05); h = H * rnd(.86, 1.04); w = A3([.10 * math.sin(x * 2 + ph), .08 * math.cos(y * 2 + ph), 0]); bend = .05; k = rnd(.82, 1.05)
            if n == 3 and rng.rand() < .10: continue
            if n == 4: # trampled: a path lies down through it
                q = y - .45 * math.sin(x * 1.6 + .6); f = math.exp(-(q / .5) ** 2); w = w + A3([1.0, math.copysign(.7, q) * .8, 0]) * f * 3.2; h *= 1 - .18 * f; k *= 1 - .15 * f
            for a in ((0, 1.35) if c % 2 else (.6,)): d = flat(a + rnd(-.3, .3) + math.pi / 2); up = unit(Z + w + rng.normal(size=3) * .05); B.card('Plants_Grain', C_('Grain')[cells[rng.randint(len(cells))]], (x, y, .0 if n != 4 else .02), up, d if n != 4 else d * .5 + Z, (h * .42, h), bend, Z + d * .25, .7, k, 2, sink=.02)
    if n == 3: [B.card('Plants_Bloom', C_('Bloom')[4], (rnd(-1.1, 1.1), rnd(-1, 1), rnd(.6, .85)), flat(rnd(0, 6)), flat(rnd(0, 6)) * .6 + Z, .10, .1, Z, .5, 1.) for _ in range(14)]
    out_('Grain', n, B)
def ball_(B, at, r, m, color, seg=10, squash=1., ribs=0, deep=.0, uv=(.75, .25), dent=0.):
    at = A3(at); B.patch(m, lambda a, b: (lambda q: (at[0] + r * np.sin(a * math.pi) * np.cos(b * math.tau) * q, at[1] + r * np.sin(a * math.pi) * np.sin(b * math.tau) * q, at[2] + r * squash * (np.cos(a * math.pi) - dent * np.exp(-(a * 5) ** 2))))(1 - deep * np.abs(np.cos(b * math.pi * ribs)) ** 3 if ribs else 1.), max(seg // 2, 4), seg if not ribs else ribs * 4, lambda a, b: (uv[0] + .235 * a * np.cos(b * math.tau), uv[1] + .235 * a * np.sin(b * math.tau)), color)
def Vegetables(n):
    B = Build(); K = C_('Crop'); rows = [4, 5, 2, 3, 4][n - 1]; bed(B, 1.1, 1.0, .11 if n != 3 else .06, rows, lump=.03); ys = [lerp(-1, 1, (i + .5) / rows) for i in range(rows)]
    def cabbage(x, y, s, t=(1, 1, 1)):
        ball_(B, (x, y, .08 + .11 * s), .115 * s, RIND, A3([.42, .60, .32]) * t, 9)
        for i in range(11): a = i * 2.4; e = lerp(1.25, .12, i / 10); d = flat(a); L = .25 * s * lerp(.75, 1.1, i / 10); B.card('Plants_Crop', K[0], A3([x, y, .09]) + d * .035 * s, d * math.cos(e) + Z * math.sin(e), Z * math.cos(e) - d * math.sin(e), (L * .92, L), -.22 if i < 6 else -.08, Z + d * .4, .4, A3(t) * lerp(.95, .8, i / 10) * rnd(.9, 1.1), 2, -.3)
    def tops(x, y, s, m=4): [B.card('Plants_Crop', K[1], (x, y, .08), Z + flat(i * 1.6) * .35, flat(i * 1.6 + .3), (s, s), .15, Z + flat(i * 1.6) * .5, .7, rnd(.85, 1.05), 2) for i in range(m)]
    if n == 1:
        for y in ys: [cabbage(x + rnd(-.04, .04), y, rnd(.8, 1.12), (1, 1, 1) if y < .3 else (.95, .62, 1.05)) for x in np.linspace(-.9, .9, 5)]
    if n == 2:
        for i, y in enumerate(ys):
            for x in np.linspace(-.98, .98, 10): tops(x + rnd(-.04, .04), y, rnd(.26, .36), 3); rng.rand() < .55 and B.tube([(x, y, .05), (x, y, .125), (x + .003, y, .14)], [.024, .021, .006], RIND, 6, color=(1.0, .38, .08), uv=0., shift=.7, v0=.7)
    if n == 3:
        for i, (x, y, r) in enumerate(((-.7, -.45, .20), (.05, -.6, .15), (.75, -.35, .23), (-.35, .5, .17), (.45, .55, .21), (-.95, .7, .12))):
            ball_(B, (x, y, .05 + r * .72), r, RIND, [(1.0, .42, .07), (.95, .5, .1), (1., .36, .05)][i % 3], 12, .78, 9, .13, dent=.35); p = A3([x, y, .05 + r * 1.28]); B.tube([p - Z * .03, p + Z * .03, p + [.03, .02, .08]], [.028, .018, .02], RIND, 6, color=(.45, .5, .2), uv=0., shift=.7, v0=.7)
        for i in range(3): B.tube(curve([(-1.05, lerp(-.7, .7, i / 2), .06), (-.3, lerp(-.2, .4, i / 2), .09), (.4, lerp(-.5, .2, i / 2), .06), (1.0, lerp(-.6, .8, i / 2), .07)], 5), .013, RIND, 4, color=(.4, .55, .2), uv=0., shift=.7, v0=.7)
        for i in range(34): x, y = rnd(-1, 1), rnd(-.9, .9); d = flat(rnd(0, 6.3)); s = rnd(.26, .40); h = rnd(.0, .06); B.card('Plants_Crop', K[2], (x, y, h), Z * 1.1 + d * .8, Z * .8 - d * .5, (s, s), .35, Z, .5, rnd(.8, 1.08), 2, .1)
    if n == 4: # beans on poles, not higher than the rest needs
        for y in ys:
            for x in (-.85, -.28, .28, .85):
                top = A3([x, y * .9, 1.75]); [B.take(tube([(x + dx, y + dy, -.05), tuple(top + [rnd(-.04, .04), rnd(-.04, .04), rnd(0, .15)])], .013, 5, 'WoodPale')) for dx, dy in ((-.16, -.12), (.16, -.12), (0, .16))]
                for i in range(11): z = lerp(.05, 1.35, i / 10); a = i * 2.2; d = flat(a); B.card('Plants_Crop', K[3], A3([x, y * lerp(1, .9, z / 1.7), z]) + d * .10 * (1 - z / 1.9), Z + rng.normal(size=3) * .25, d, (.36, .42), .08, d + Z * .5, .7, rnd(.82, 1.06))
            B.take(tube([(-1., y * .9, 1.68), (1., y * .9, 1.70)], .012, 5, 'WoodPale'))
    if n == 5:
        for i, y in enumerate(ys):
            if i == 0: [cabbage(x, y, .75, (1.15, 1.2, .8)) for x in np.linspace(-.9, .9, 6)]
            if i == 1: [tops(x, y, .30, 3) for x in np.linspace(-.95, .95, 9)]
            if i == 2: [B.card('Plants_Reed', C_('Reed')[2], (x + rnd(-.02, .02), y, .06), Z + flat(k * 2) * .3, flat(k * 2), (.11, .42), .15, Z, .6, (.75, 1.05, 1.0), 2) for x in np.linspace(-.97, .97, 14) for k in range(2)]
            if i == 3: [cabbage(x, y, .7, (1.0, .5, .75)) for x in np.linspace(-.9, .9, 6)]
    out_('Vegetables', n, B)
def Vines(n):
    """A row on a trellis, along x."""
    B = Build(); W = 1.45; xs = [-1.4, 0, 1.4] if n != 3 else [-1.4, -.47, .47, 1.4]
    if n != 3: B.take(*[place(board((.09, .09, 1.95), mat='WoodOld', along='z', cuts=3, wear=.01), (x, 0, .88), (rnd(-2, 2), rnd(-2, 2), rnd(0, 20))) for x in xs]); B.take(*[tube(curve([(-W, .0, z), (0, .02, z - .02), (W, 0, z)], 4), .014, 5, 'Rope' if n == 1 else 'WoodPale') for z in (.8, 1.25, 1.7)])
    else: B.take(*[place(board((.07, .07, 2.1), mat='WoodOak', along='z', cuts=3), (x, s * .32, .95), (s * -3, 0, 0)) for x in (-1.35, 0, 1.35) for s in (-1, 1)], *[board((2.9, .06, .06), (0, s * .28, 1.95), mat='WoodOak') for s in (-1, 1)], *[board((.05, .9, .04), (x, 0, 2.0), mat='WoodOak', along='y') for x in np.linspace(-1.3, 1.3, 6)])
    P0 = []
    for x in np.linspace(-1.0, 1.0, 3 if n != 2 else 4):
        q = [(x, 0, -.05), (x + .05, .03, .35), (x - .04, -.02, .75), (x + .03, 0, 1.2 if n != 3 else 1.9)]; B.tube(curve(q, 4), np.linspace(.045, .022, 13), 'BarkDead', 7, lambda a, l, p: 1 + .15 * np.sin(2 * a + l * 9))
        for z in ((.8, 1.25, 1.68) if n != 3 else (1.95,)):
            for s in (-1, 1): L = rnd(.45, .75); e = [(x, 0, z - .1), (x + s * L * .5, rnd(-.05, .05) if n != 3 else rnd(-.2, .2), z + .04), (x + s * L, rnd(-.06, .06) if n != 3 else rnd(-.3, .3), z + .02)]; B.tube(curve(e, 3), np.linspace(.016, .007, 7), 'BarkDead', 5)
    B.dim(.3, 16, .5); N = [120, 105, 135][n - 1]
    for i in range(N):
        s = pick(-1, 1); x = rnd(-1.38, 1.38)
        if n != 3: z = rnd(.55, 1.6); p = A3([x, s * rnd(.03, .16), z]); up = Z * rnd(-.3, .9) + A3([rnd(-.6, .6), s * .25, 0]); f = A3([rnd(-.3, .3), s, rnd(.1, .5)])
        else: p = A3([x, rnd(-.42, .42), rnd(1.92, 2.08)]); up = flat(rnd(0, 6.3)) + Z * rnd(-.7, .15); f = Z + flat(rnd(0, 6.3)) * .4
        B.card('Plants_Climber@leaf', C_('Climber')[2 + i % 2], p, up, f, rnd(.34, .5), .12, f + Z * .5, .7, rnd(.72, 1.05), sink=.4)
    col = [(.28, .10, .34), (.62, .70, .26), (.34, .08, .22)][n - 1]; V8 = A3([(1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]); F8 = [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4), (1, 0, 5), (2, 1, 5), (3, 2, 5), (0, 3, 5)]
    for i in range(9 if n != 2 else 12): # grapes
        s = pick(-1, 1); q = A3([rnd(-1.25, 1.25), s * rnd(.14, .20), pick(.72, 1.15, 1.55)]) if n != 3 else A3([rnd(-1.2, 1.2), rnd(-.3, .3), 1.86])
        for k in range(24): t = k / 23; r = .055 * (1 - t) ** .7 + .006; p = q + flat(k * 2.4) * r - Z * (.02 + .17 * t); B.put(RIND, p + V8 * .0175, V8, .25 + V8[:, :2] * .02, F8, A3(col) * rnd(.8, 1.25))
    out_('Vines', n, B)
def MushroomBed(n):
    B = Build(); X, Y = .8, .55
    if n == 1: B.take(*[board((2 * X, .05, .26), (0, s * Y, .13), (0, rnd(-.6, .6), 0), 'WoodOld') for s in (-1, 1)], *[board((.05, 2 * Y, .26), (s * X, 0, .13), mat='WoodOld', along='y') for s in (-1, 1)]); bed(B, X, Y, .20); base = .19
    if n == 2: # logs that carry mushrooms
        for i, (y, z, r) in enumerate(((-.36, .13, .13), (-.05, .14, .14), (.28, .13, .13), (.10, .37, .12))): P = np.stack([np.linspace(-.78, .78, 6), np.full(6, y), np.full(6, z)], 1); V = trunk(B, P, r, 'BarkOak', 11, .04); end(B, V[0], P[0], (-1, 0, 0)); end(B, V[-1], P[-1], (1, 0, 0)); [cap(B, (rnd(-.7, .7), y + math.sin(a) * r * 1.02, z + math.cos(a) * r * 1.02), rnd(.045, .08), .03, .2, (math.degrees(-a) * .45, 0), 1, seg=10, skin_=SKINS[5]) for a in rng.uniform(-1.3, 1.3, 9)]
        bed(B, .85, .6, .04); base = None
    if n == 3: B.take(*[stone((rnd(.22, .3), rnd(.16, .2), rnd(.18, .24)), i, 'RockDark', (math.cos(a) * X, math.sin(a) * Y, -.03), math.degrees(a) + 90) for i in range(15) for a in [i / 15 * math.tau]]); bed(B, .76, .52, .16); base = .12
    if base:
        for i in range([46, 0, 34][n - 1]): x, y = rnd(-X + .1, X - .1), rnd(-Y + .09, Y - .09); y = y if n == 1 or (x / X) ** 2 + (y / Y) ** 2 < .75 else y * .4; r = rnd(.03, .07); shroom(B, x, y, rnd(.08, .17), r, r * .7, 0 if n == 3 else 1, '@cap', .12, .24, 10, z=base, skin_=SKINS[5 if n == 1 else 3], glow=3 if n == 3 and i % 3 == 0 else False)
    B.dim(.2, 20, .4); out_('MushroomBed', n, B)
def Seedling(n):
    B = Build(); m = [(3, .34, .15), (1, .62, .0)][n - 1]
    B.patch('Soil', lambda a, b: (a * .22 * np.cos(b * math.tau), a * .22 * np.sin(b * math.tau), .06 * (1 - a ** 2) - .01), 3, 12, lambda a, b: (a * np.cos(b * math.tau) * .22, a * np.sin(b * math.tau) * .22), .9)
    if n == 1:
        for i in range(4): a = i * math.pi / 2 + .3; d = flat(a); B.card('Plants_Crop', C_('Crop')[0], d * .012 + Z * .20, d * .9 + Z * (.25 + .5 * (i % 2)), Z, (.085, .13), .12, Z, .4, 1., 2, .2)
        B.tube([(0, 0, 0), (.006, 0, .12), (0, 0, .215)], [.009, .007, .006], RIND, 6, color=(.45, .6, .22), uv=0., shift=.7, v0=.7)
    else:
        B.tube(curve([(0, 0, 0), (.02, 0, .25), (0, .01, .6)], 3), np.linspace(.012, .005, 7), 'BarkOak', 6); B.take(tube([(.07, .03, -.02), (.065, .03, .66)], .010, 5, 'WoodPale'), lathe([(.045, .30), (.045, .315)], 8, (.035, .015, 0), mat='Rope')); [B.card('Plants_BeechLeaf@leaf', C_('BeechLeaf')[i % 4], (0, 0, .16 + .055 * i), Z * .7 + flat(i * 2.4), Z + flat(i * 2.4) * .3, .24, .15, Z, .6, 1.) for i in range(9)]
    out_('Seedling', n, B)
def PottedPlant(n):
    B = Build(); pots = [([(0, .0), (.20, 0), (.25, .05), (.30, .34), (.335, .36), (.34, .42), (.30, .43), (.285, .38), (0, .38)], 'Terracotta'), ([(0, 0), (.17, 0), (.20, .03), (.31, .20), (.33, .34), (.26, .46), (.28, .50), (.25, .505), (.235, .45), (0, .44)], 'Glaze@main'), ([(0, 0), (.24, 0), (.27, .04), (.27, .26), (.30, .28), (.30, .33), (.265, .335), (.25, .30), (0, .29)], 'Clay'), ([(0, 0), (.16, 0), (.17, .04), (.11, .09), (.13, .13), (.28, .24), (.34, .38), (.37, .40), (.36, .43), (.32, .42), (.28, .37), (0, .36)], 'Glaze@main'), ([(0, 0), (.22, 0), (.26, .06), (.30, .40), (.33, .42), (.33, .47), (.29, .475), (.275, .43), (0, .42)], 'Terracotta')]; prof, m = pots[n - 1]; B.take(lathe(prof, 22, mat=m, wobble=.012)); top = prof[-1][1]; w = prof[-2][0]; B.patch('Soil', lambda a, b: (a * w * np.cos(b * math.tau), a * w * np.sin(b * math.tau), top + .035 * (1 - a) + .012 * np.sin(b * 40) * a), 2, 14, lambda a, b: (a * w * np.cos(b * math.tau), a * w * np.sin(b * math.tau)), .8)
    if n == 1: B.tube(curve([(0, 0, top), (.015, 0, .65), (0, 0, .95)], 3), .024, 'BarkOak', 7); clipped(B, (0, 0, 1.12), .30, .29, 270, cards=.13) # a clipped ball
    if n == 2: [B.card('Plants_Frond', C_('Frond')[i % 2], flat(i * 2.4) * .04 + Z * top, flat(i * 2.4) * math.cos(e) + Z * math.sin(e), Z * math.cos(e) - flat(i * 2.4) * math.sin(e), (.18, L), .45, Z + flat(i * 2.4) * .5, .5, rnd(.85, 1.08), 5, .2) for i in range(17) for e in [lerp(1.45, .75, i / 16)] for L in [rnd(.55, .78) * (1.1 - .25 * i / 16)]]
    if n == 3: # flowers
        [B.card('Plants_Herb', C_('Herb')[i % 3], flat(i * 2.4) * rnd(.02, .17) + Z * top, Z + flat(i * 2.4) * rnd(.1, .75), flat(i * 2.4) + Z * .2, (.24, rnd(.28, .42)), .15, Z + flat(i * 2.4) * .4, .7, rnd(.8, 1.05)) for i in range(26)]
        for i in range(24): d = flat(i * 2.4); q = math.sqrt((i + .5) / 24); p = d * q * .34 + Z * (top + .42 - .20 * q * q + rnd(-.03, .03)); head(B, p, Z + d * q, [12, 5, 14][i % 3], rnd(.10, .14), ['bloom', 'bloom2'][i % 3 == 2])
    if n == 4: # sharp leaves
        for i in range(30): t = (i + .5) / 30; d = flat(i * 2.39996); e = lerp(1.5, .5, t); L = rnd(.62, .9) * (1.05 - .3 * t); B.card('Plants_Cactus', C_('Cactus')[5], d * .03 + Z * top, d * math.cos(e) + Z * math.sin(e), Z * math.cos(e) - d * math.sin(e), (L * .26, L), .08 + .16 * t, unit(d + Z), .3, (1 - .25 * t) * rnd(.85, 1.1), 3, .35)
    if n == 5: # a small lemon tree
        P = [(0, 0, top), (.03, 0, .72), (-.01, .01, 1.0)]; B.tube(curve(P, 3), np.linspace(.03, .018, 7), 'BarkOak', 7); c = Crown([(0, 0, 1.16, .27, .24), (.13, .08, 1.06, .2, .17), (-.14, -.05, 1.08, .2, .17), (0, -.14, 1.1, .18, .16)]); stems_ = [B.tube([P[-1], c.p[k][:3]], [.014, .006], 'BarkOak', 5) for k in range(4)]; cover(B, c, 'Plants_FruitLeaf@leaf', C_('FruitLeaf'), 190, .24, along=.3)
        for i in range(11): d = unit(flat(i * 2.4) + Z * rnd(-.5, .5)); ball_(B, A3([0, 0, 1.1]) + d * [.30, .30, .22], .036, RIND, (1.05, .72, .08), 7, 1.25)
    B.dim(.2, 20, .45); out_('PottedPlant', n, B)
def Garland(n):
    """Hangs along x between two hooks 3 m apart, at 2.8 m."""
    B = Build(); K = [1, 2, 2, 3][n - 1]
    def at(x): s = ((x + 1.5) / 3 * K) % 1.0; s = 1. if x >= 1.4999 else s; return A3([x, 0, 2.8 - [.33, .26, .24, .2][n - 1] * 4 * s * (1 - s)])
    X = np.linspace(-1.5, 1.5, 37); P = A3([at(x) for x in X]); B.tube(P, .014 if n != 4 else .010, 'Rope', 6, color=.9)
    for x in np.linspace(-1.5, 1.5, K + 1): B.take(lathe([(0, -.03), (.022, -.01), (.022, .015), (0, .02)], 7, tuple(at(x) + Z * .0), mat='Iron')); n != 4 and [B.tube(curve([at(x), at(x) + [s * .03, -.03, -.1], at(x) + [s * .05, -.035, -.22]], 2), .008, 'Cloth@accent', 4) for s in (-1, 1)]
    leaf = [('Plants_BushLeaf@leaf', C_('BushLeaf')[2]), ('Plants_Climber@leaf', C_('Climber')[0]), ('Plants_BushLeaf@leaf', C_('BushLeaf')[0]), None][n - 1]
    if leaf:
        N = [120, 96, 130][n - 1]
        for i in range(N): x = lerp(-1.46, 1.46, (i + .5) / N); p = at(x); t = unit(at(min(x + .03, 1.49)) - at(max(x - .03, -1.49))); a = i * 2.4; d = Z * math.cos(a) + A3([0, math.sin(a), 0]); B.card(leaf[0], leaf[1], p, t * (.9 if i % 2 else -.9) + d * .75, d + rng.normal(size=3) * .3, rnd(.20, .27), .12, d, .6, (.78 + .22 * (d[2] > -.3)) * rnd(.85, 1.05))
        for i in range([13, 18, 22][n - 1]): x = lerp(-1.4, 1.4, i / [12, 17, 21][n - 1]); a = rnd(-.9, .9); d = unit([rnd(-.2, .2), -math.cos(a), math.sin(a)]) if i % 3 else unit([0, 1, .2]); head(B, at(x) + d * .09, d, [12, 3, 0][n - 1] if i % 2 else [5, 12, 14][n - 1], rnd(.10, .15), 'bloom' if i % 2 else 'bloom2')
    if n in (2, 4): # flags of cloth
        m = 10 if n == 2 else 15
        for i in range(m):
            x = lerp(-1.32, 1.32, i / (m - 1)); w = .085; p, q = at(x - w), at(x + w); h = .20 if n == 2 else .27; ph = rnd(0, 6); cut_ = i % 2 and n == 4
            f = lambda a, b: (lambda half_, X_: (lerp(p[0], q[0], .5 + (X_ - .5) * half_), .012 * np.sin(a * 4 + ph + X_ * 5) * a * 1.6 - .006, lerp(p[2], q[2], X_) - a * h * (1 - .28 * (1 - np.abs(X_ * 2 - 1)) * cut_)))(1 - a * (.98 if not cut_ else .12), b); [B.patch('Cloth@' + ('main' if i % 2 else 'accent'), f, 5, 4, lambda a, b: (b * .17 + i * .2, a * .27), lambda a, b: .85 + .15 * np.sin(a * 4 + ph + b * 5), flip=k) for k in (0, 1)]
    out_('Garland', n, B)
def Web(n):
    """Threads of a spider. The corner is at +x, +y and the top; 3 x 1.45 x 2.2."""
    B = Build(); m = 'Web'
    def silk(p, q, w=.004, sag=.0, k=1):
        p, q = A3(p), A3(q); s = np.linspace(0, 1, k + 1); V = lerp(p, q, s[:, None]) - Z * (sag * 4 * s * (1 - s))[:, None]; B.tube(V, w, 'Plants_Mushroom', 3, uv=.0, shift=.7, v0=.7, color=1.)
    def orb(c, ex, ey, R, spokes=17, turns=13, tear=0., w=.0022, edge=None):
        c, ex, ey = A3(c), unit(ex), unit(ey); a = np.sort(np.linspace(0, math.tau, spokes, endpoint=False) + rng.uniform(-.08, .08, spokes)); L = np.array([(edge(q) if edge else R) * rnd(.94, 1.06) for q in a]); D = np.outer(np.cos(a), ex) + np.outer(np.sin(a), ey); nn = unit(np.cross(ex, ey)); D = D + nn * .02
        for d, l in zip(D, L): silk(c, c + d * l, w * 1.3)
        for t in range(1, turns):
            for i in range(spokes):
                j = (i + 1) % spokes
                if rng.rand() < tear * (t / turns): continue
                f0, f1 = (t + i / spokes) / turns * .93, (t + (i + 1) / spokes) / turns * .93; silk(c + D[i] * L[i] * f0, c + D[j] * L[j] * f1, w, .012 * f0 * R, 2 if t > 5 else 1)
    def sheet(A, C, D, E, sag, k=8, uv=2.2): A, C, D, E = [A3(q) for q in (A, C, D, E)]; [B.patch(m, lambda a, b: np.stack([lerp(lerp(A[q], C[q], a), lerp(E[q], D[q], a), b) for q in range(3)], -1) - Z * (sag * 4 * a * (1 - a) * (1 - .6 * b))[..., None] , k, k, lambda a, b: (a * uv, b * uv), .95, flip=f) for f in (0, 1)]
    if n == 1: orb((0, 0, 1.15), (1, 0, 0), (0, 0, 1), 1.05, 19, 15, .08, edge=lambda q: min(1.45 / max(abs(math.cos(q)), 1e-3), 1.05 / max(abs(math.sin(q)), 1e-3), 1.35))
    if n == 2: # across the corner under the ceiling
        for z, s in ((2.18, 1.), (1.95, .8), (1.70, .6)): sheet((-1.4 * s + .1, .70, z), (1.45, -.72 * s, z), (1.47, .3, z + .02), (.4, .71, z + .02), .16 * s, 9)
        for i in range(16): t = rnd(0, 1); p = lerp(A3([-1.3, .70, 2.18]), A3([1.45, -.7, 2.18]), t) - Z * .1; silk(p, p - Z * rnd(.3, 1.3) + flat(rnd(0, 6)) * .15, .003, 0, 3)
        for i in range(9): silk((rnd(-1.4, 1.0), .72, rnd(1.2, 2.2)), (1.46, rnd(-.7, .5), rnd(.7, 2.2)), .003, .10, 4)
    if n == 3: orb((-.35, 0, 1.25), (1, .25, 0), (0, 0, 1), .85, 17, 13, .30, edge=lambda q: min(1.12 / max(abs(math.cos(q)), 1e-3), .92 / max(abs(math.sin(q)), 1e-3), 1.1)); [silk((rnd(-1.4, .8), rnd(-.05, .05), 2.18), (rnd(-1.4, .6), rnd(-.3, .3), rnd(.1, .7)), .003, 0, 3) for _ in range(9)]; [silk((1.45, rnd(-.6, .6), rnd(.4, 2.1)), (rnd(.1, .6), rnd(-.1, .2), rnd(.5, 2.0)), .003, .1, 4) for _ in range(8)]
    if n == 4: # old sheets that hang down, with a cocoon
        for i in range(5): x = lerp(-1.1, 1.1, i / 4); w = rnd(.35, .55); z = rnd(.5, 1.3); y = rnd(-.4, .4); sheet((x - w, y, 2.2), (x + w, y + rnd(-.2, .2), 2.2), (x + w * rnd(.2, .7), y + rnd(-.2, .2), z), (x - w * rnd(.2, .7), y, z + rnd(-.2, .2)), .06, 6, 1.4)
        B.patch(m, lambda a, b: (.45 + .17 * np.sin(a * math.pi) ** .7 * np.cos(b * math.tau), -.15 + .17 * np.sin(a * math.pi) ** .7 * np.sin(b * math.tau), 1.55 - .75 * a), 8, 10, lambda a, b: (b * .6, a * .6), .9); ball_(B, (.45, -.15, 1.18), .145, 'Linen', .8, 9, 2.3); silk((.45, -.15, 1.5), (.45, -.15, 2.2), .008, 0, 2); [silk((.45, -.15, rnd(.9, 1.5)), (rnd(-1.3, 1.4), rnd(-.6, .6), 2.2), .003, .05, 3) for _ in range(9)]
    out_('Web', n, B)

if __name__ == '__main__':
    for a in ARGS or list(VERSIONS):
        k, _, v = a.partition('_')
        for n in ([int(v)] if v else range(1, VERSIONS[k] + 1)): reset(seed=50 * n + sum(map(ord, k))); globals()[k](n)
