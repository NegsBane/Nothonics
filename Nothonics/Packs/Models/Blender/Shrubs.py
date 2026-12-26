"""Bushes, grass, ferns, flowers, cactuses, ivy and mushrooms. Paint the leaves first with Foliage.py.
    bash bl.sh Shrubs.py [Bush Fern_2 …]
Slots: @leaf, @grass, @bloom (white flowers), @fruit (berries), @cap, @glow."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Trees import *
VERSIONS = dict(Bush=4, BerryBush=4, Hedge=3, Fern=4, GrassTuft=6, TallGrass=4, Reeds=4, Cattail=4, Cactus=5, DesertShrub=4, Heather=4, Ivy=3, Flowers=6, Herbs=4, Nettle=4, WaterLily=3, Fungus=5, Mushrooms=5, Seaweed=3)
LEAF = 'Plants_BushLeaf@leaf'; GRASS = 'Plants_Grass@grass'
flat = lambda a: A3([math.cos(a), math.sin(a), 0])
def out_(kind, n, B, **k): save(f'Plants/{kind}_{n}', {kind.lower(): B}, **k)
def clump(B, m, cells, n, R, size, lean=.3, bend=.2, rows=2, soft=.6, foot=.9, tone=.15, spread=1., at=(0, 0, 0), color=1., jitter=.5, sink=0.):
    """Cards around one foot that lean out: grass, reeds, stalks. size: (width, height) for the largest."""
    was = B.twin; B.twin = True
    for i in range(n):
        q = math.sqrt((i + .5) / n); a = i * 2.39996 + rnd(-.3, .3); d = flat(a); z = rnd(.72, 1.05) * (1 - .22 * q); up = Z + d * lean * q * rnd(.5, 1.4) + rng.normal(size=3) * [.06, .06, 0]; f = d + flat(rnd(0, 6.3)) * jitter; k = rnd(1 - tone, 1 + tone * .5); B.card(m, cells[rng.randint(len(cells))], A3(at) + d * R * q * [1, spread, 1], up, f, (size[0] * rnd(.85, 1.1), size[1] * z), rnd(.3, 1) * bend, unit(d * .5 * q + Z), max(soft, .85), color * k, rows, sink=sink)
    B.twin = was
def cover(B, c, m, cells, n, size, rough=.6, soft=.85, low=.05, along=.4, tone=.08, aspect=1.):
    """Twigs all over some heaps of leaves; c is a Crown."""
    was = B.twin; B.twin = True; n = int(n * 1.45); size *= .82; k = rng.choice(len(c.p), 4 * n, p=(lambda w: w / w.sum())(c.p[:, 3] * c.p[:, 4])); d = unit(rng.normal(size=(4 * n, 3))); P = c.p[k, :3] + d * c.p[k][:, [3, 3, 4]] * .86; ok = (c.depth(P) > .72) & (P[:, 2] > low); P = P[ok][:n]; O = c.out(P); K = c.light(P)
    for p, o, s in zip(P, O, K):
        t = unit(np.cross(o, rng.normal(size=3))); up = o * along + t * rough + Z * .35; z = size * rnd(.75, 1.2); B.card(m, cells[rng.randint(len(cells))], p - o * z * rnd(.1, .4), up, o + rng.normal(size=3) * .55, (z * aspect, z), rnd(.05, .25), c.out, soft, min(1., (s + .12) * rnd(1 - tone, 1 + tone * .4)))
    B.twin = was
def stems(B, c, n, r, bark='BarkOak', foot=.12):
    for i in range(n): p = c.p[i % len(c.p)]; a = i * 2.4; q = A3([math.cos(a) * foot * rnd(.2, 1), math.sin(a) * foot * rnd(.2, 1), -.06]); e = p[:3] + rng.normal(size=3) * p[3] * .3; B.tube(curve([q, lerp(q, e, .5) + Z * .08 + rng.normal(size=3) * .04, e], 3), np.linspace(r * rnd(.7, 1), r * .35, 7), bark, 5, color=.75)
def berries(B, c, n, r, m='Plants_Bloom@fruit', low=.15):
    """Small round fruit on the outside of a bush."""
    u0, v0, u1, v1 = C_('Bloom')[15]; u, v = (u0 + u1) / 2, (v0 + v1) / 2; k = 0
    while k < n:
        q = c.p[rng.randint(len(c.p))]; d = unit(rng.normal(size=3)); p = q[:3] + d * q[[3, 3, 4]] * rnd(.98, 1.1)
        if p[2] < low or c.depth([p])[0] < .93: continue
        for _ in range(rng.randint(1, 4)): k += 1; w = p + rng.normal(size=3) * r * 1.3; z = r * rnd(.8, 1.1); V = A3([(1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]); B.put(m, w + V * z, V, [(u + a * .03, v + b * .04) for a, b in ((1, 0), (0, 1), (-1, 0), (0, -1), (0, 1), (0, -1))], [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4), (1, 0, 5), (2, 1, 5), (3, 2, 5), (0, 3, 5)], [1, 1, 1, 1, 1.0, .55], True)
def Bush(n):
    B = Build(); cells = C_('BushLeaf')
    if n == 1: c = Crown([(0, 0, .72, .62, .52), (.5, .1, .5, .45, .40), (-.45, .2, .55, .5, .42), (.05, -.45, .5, .45, .40)]); N, s, k = 430, .42, [cells[1]]
    if n == 2: c = Crown([(0, 0, .85, .5, .62), (.35, -.2, .6, .42, .5), (-.35, .15, .6, .45, .5), (.1, .4, .5, .4, .4)]); N, s, k = 460, .40, [cells[2]]
    if n == 3: c = Crown([(-.5, 0, .42, .5, .36), (.4, .1, .48, .55, .42), (0, -.3, .4, .5, .34), (.9, -.05, .34, .36, .28)]); N, s, k = 560, .30, [cells[0]]
    if n == 4: c = Crown([(.2, 0, 1.05, .45, .45), (-.35, .2, .8, .42, .4), (.55, -.25, .7, .38, .35), (-.1, -.4, .6, .4, .35), (-.6, -.1, .5, .3, .28)]); N, s, k = 420, .40, [cells[1], cells[2]]
    stems(B, c, 8, .026); cover(B, c, LEAF, k, N, s); clump(B, GRASS, C_('Grass')[4:], 7, .6, (.5, .26), .4, rows=1); out_('Bush', n, B)
def BerryBush(n):
    B = Build(); cells = C_('BushLeaf'); c = Crown([[(0, 0, .75, .55, .5), (.45, .1, .5, .42, .38), (-.42, -.1, .55, .45, .4)], [(0, 0, .5, .6, .4), (.55, .2, .4, .42, .32), (-.5, .1, .42, .45, .34), (.1, -.45, .38, .42, .3)], [(0, 0, 1.0, .45, .45), (.2, .1, .6, .5, .45), (-.35, -.1, .7, .4, .4)], [(-.3, 0, .6, .5, .45), (.4, -.1, .75, .42, .42), (.75, .1, .45, .34, .3)]][n - 1]); stems(B, c, 7, .022); cover(B, c, LEAF, [[cells[1]], [cells[0]], [cells[2]], [cells[1], cells[0]]][n - 1], [380, 460, 400, 400][n - 1], [.38, .28, .36, .34][n - 1]); berries(B, c, [70, 110, 60, 80][n - 1], [.022, .016, .026, .02][n - 1]); out_('BerryBush', n, B)
def Hedge(n):
    B = Build(); u0, v0, u1, v1 = C_('BushLeaf')[3]; e = .05; X, Y, H = 1.45, .55, 2.9; ph = rnd(0, 50); round_ = [.06, .28, .12][n - 1]
    lump = lambda p: .035 * fbm(np.stack(np.broadcast_arrays(p[0] * 1.3 + ph, p[1] * 1.3, p[2] * 1.3), -1).reshape(-1, 3), 3, 2).reshape(np.broadcast(*p).shape)
    top = lambda y: H - .05 - round_ * np.abs(y / Y) ** 3
    # what one sees between the twigs: dark leaves; the ends are flat, so that hedges stand side by side
    d = .075
    for sx in range(4):
        x0, x1 = -X + 2 * X * sx / 4, -X + 2 * X * (sx + 1) / 4; uv = lambda a, b: (lerp(u0 + e, u1 - e, np.abs(a * 2 - 1) if sx % 2 else a), lerp(v0 + e, v1 - e, np.abs((b * 4) % 2 - 1)))
        for s in (-1, 1): B.patch(LEAF, lambda a, b: (lerp(x0, x1, a), s * (Y - d + lump((lerp(x0, x1, a), s * 5, b * H))), b * (top(Y) - d)), 3, 8, uv, lambda a, b: .42 + .22 * b, True, flip=s > 0)
        B.patch(LEAF, lambda a, b: (lerp(x0, x1, a), (b * 2 - 1) * (Y - d), top((b * 2 - 1) * Y) - d), 3, 4, lambda a, b: (lerp(u0 + e, u1 - e, a), lerp(v0 + e, v1 - e, b)), .7, True)
    for s in (-1, 1): B.patch(LEAF, lambda a, b: (s * X, (a * 2 - 1) * (Y - d), b * (top((a * 2 - 1) * Y) - d)), 2, 8, lambda a, b: (lerp(u0 + e, u1 - e, a * .5), lerp(v0 + e, v1 - e, np.abs((b * 4) % 2 - 1))), lambda a, b: .5 + .25 * b, True, flip=s < 0)
    N = [900, 820, 860][n - 1]; bare = Crown([(rnd(-1, 1), pick(-.5, .5), rnd(.1, .5), .3, .3) for _ in range(3)])
    for i in range(N):
        s = pick(-1, 1); t = rng.rand() < .17; x = rnd(-X, X); y = rnd(-Y, Y) if t else s * (Y - .10); z = top(y) - .10 if t else rnd(.02, H - .06); o = Z if t else unit([0, s, .15 + (round_ * 2 * (z > H - .3))]); p = A3([x, y, z]); w = rnd(.22, .34)
        if n == 2 and not t and bare.depth([p])[0] < 1: continue
        up = unit(np.cross(o, rng.normal(size=3)) * .9 + o * rnd(.25, .8) + Z * .4)
        if abs(x + up[0] * w) > X - .02: up[0] *= -1
        if abs(x) > X - w * .5: x = math.copysign(X - w * .5, x); p[0] = x; up[0] = 0
        k = (.70 + .30 * smooth(z, 0, 1.8)) * rnd(.84, 1.05); B.card(LEAF, C_('BushLeaf')[0], p, up, o + rng.normal(size=3) * [.12, .35, .35], w, .08, o, .72, k)
    for i in range(7): x = lerp(-1.25, 1.25, i / 6) + rnd(-.1, .1); B.tube([(x, 0, -.05), (x + rnd(-.1, .1), rnd(-.3, .3), .5)], [.045, .03], 'BarkOak', 5, color=.6)
    if n == 3: # bindweed in it
        for i in range(70): s = pick(-1, 1); x = rnd(-1.3, 1.3); z = rnd(.3, 2.8) ** 1.; B.card('Plants_Bloom', C_('Bloom')[3 + i % 2], (x, s * (Y + .045), z), Z + flat(rnd(0, 6)) * .4, (rnd(-.4, .4), s, .4), .11, .1, (0, s, .5), .5, 1.)
        for i in range(12): s = pick(-1, 1); B.card('Plants_Climber@leaf', C_('Climber')[i % 2], (rnd(-.8, .8), s * (Y + .01), rnd(0, 1.9)), Z, (0, s, .2), (.7, .9), .02, (0, s, .4), .7, .9)
    out_('Hedge', n, B)
def Fern(n):
    B = Build(); L, m, el = [(.85, 18, .75), (.62, 14, .55), (1.1, 21, .95), (.75, 14, .7)][n - 1]
    for at, k in (((0, 0, 0), 1.),) if n != 4 else (((-.25, .1, 0), 1.), ((.35, -.1, 0), .75)):
        for i in range(m):
            t = (i + .5) / m; a = i * 2.39996 + rnd(-.2, .2); d = flat(a); e = lerp(1.25, el * .6, t); l = L * k * rnd(.85, 1.1) * (.75 + .25 * t); u = d * math.cos(e) + Z * math.sin(e); f = Z * math.cos(e) - d * math.sin(e); dry = n in (2, 3) and i == m - 1; B.card('Plants_Frond', C_('Frond')[3 if dry else i % 2], A3(at) + d * .03, u, f, (l * .30, l), .32 + .2 * t, unit(d * .5 + Z), .5, (1. - .25 * t) * rnd(.9, 1.1), 5, .22)
        for i in range(3): a = rnd(0, 6.3); d = flat(a); q = np.linspace(0, 1, 9); B.tube(A3(at) + d * .04 + Z * (q * .3 * k)[:, None] + d * (.05 * np.maximum(np.sin(q * 5.2 - 1.2), 0) * q)[:, None], .008 * (1 - .4 * q), 'BarkPalm', 4) # young ones, still rolled
    out_('Fern', n, B)
def GrassTuft(n):
    B = Build(); c = C_('Grass'); k = [(6, .13, (.62, .34), .45), (5, .09, (.55, .30), .35), (7, .2, (.66, .32), .6), (5, .08, (.24, .56), .35), (7, .26, (.58, .27), .5), (6, .12, (.5, .42), .7)][n - 1]; clump(B, GRASS, c[:4] if n == 4 else c[4:], k[0], k[1], k[2], k[3], .3, 2, foot=.8); out_('GrassTuft', n, B)
def TallGrass(n):
    B = Build(); k = [(13, .22, (.5, 1.05), .4), (18, .42, (.5, .95), .35), (12, .2, (.55, 1.35), .5), (15, .3, (.48, 1.1), .9)][n - 1]; clump(B, GRASS, C_('Grass')[:4], *k, .3, 3); clump(B, GRASS, C_('Grass')[4:], 6, k[1] * 1.3, (.7, .4), .5, .2, 1); out_('TallGrass', n, B)
def Reeds(n):
    B = Build(); c = C_('Reed'); k = [(13, .4, (.52, 2.05), .22), (18, .65, (.5, 1.8), .25), (11, .32, (.55, 2.4), .3), (14, .45, (.5, 1.7), .7)][n - 1]; clump(B, 'Plants_Reed', [c[0], c[0], c[2]] if n != 4 else [c[0], c[3], c[3]], *k, .14, 3, soft=.4); clump(B, 'Plants_Reed', [c[2], c[3]], 8, k[1] * 1.1, (.42, .95), .5, .25, 2, soft=.4); out_('Reeds', n, B)
def Cattail(n):
    B = Build(); c = C_('Reed'); k = [(9, .28, (.48, 1.8), .2), (14, .5, (.46, 1.6), .25), (8, .22, (.5, 2.1), .3), (11, .4, (.45, 1.5), .45)][n - 1]; clump(B, 'Plants_Reed', [c[1], c[1], c[2]], *k, .12, 3, soft=.4)
    for i in range([5, 8, 4, 6][n - 1]): # round ones in front
        a = i * 2.4 + .7; d = flat(a); q = d * rnd(.05, k[1]); h = k[2][1] * rnd(.72, 1.0); l = d * rnd(.03, .2) * k[3] * 2; P = curve([q, q + l * .3 + Z * h * .5, q + l + Z * h], 2); B.tube(P, .008, 'Plants_Mushroom', 4, color=(.42, .5, .18), uv=.0, shift=.7, v0=.7); t = unit(P[-1] - P[-2]); e = A3(P[-1]); B.tube([e - t * .34, e - t * .33, e - t * .13, e - t * .12, e], [.008, .021, .021, .007, .004], 'Plants_Mushroom', 7, color=(.24, .11, .05), uv=.0, shift=.7, v0=.7)
    clump(B, 'Plants_Reed', [c[2]], 6, k[1] * 1.2, (.4, .8), .5, .25, 2, soft=.4); out_('Cattail', n, B)
# ---------------------------------------------------------------- dry land
def ribbed(B, pts, radii, ribs=10, deep=.16, per=3, color=1.):
    """A column of cactus: every rib shows one strip of the skin with its row of spines."""
    P = A3(pts); n = len(P); R = np.broadcast_to(A3(radii), (n,)); T = unit(np.gradient(P, axis=0)); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); u = A3([0, 1., 0]) if abs(T[0][1]) < .8 else A3([1., 0, 0]); k = np.linspace(0, 1, per + 1); W = R.max() * math.tau / ribs
    for i in range(n): u = unit(u - T[i] * u.dot(T[i])); (fr := fr + [(u, np.cross(T[i], u))]) if i else (fr := [(u, np.cross(T[i], u))])
    V = np.zeros((ribs, n, per + 1, 3))
    for r in range(ribs):
        for i in range(n): a = (r + k) / ribs * math.tau; q = R[i] * (1 - deep * (1 - np.sin(k * math.pi) ** .8)); V[r, i] = P[i] + (fr[i][0] * np.cos(a)[:, None] + fr[i][1] * np.sin(a)[:, None]) * q[:, None]
        g = V[r]; N = unit(np.cross(np.gradient(g, axis=1), np.gradient(g, axis=0))); N = unit(N + unit(g - P[:, None]) * .3); U = np.stack([np.broadcast_to(.004 + k * .492, (n, per + 1)), np.broadcast_to((L / W * .5 + r * .11)[:, None], (n, per + 1))], -1); i, j = np.meshgrid(np.arange(n - 1), np.arange(per), indexing='ij'); q = (i * (per + 1) + j).ravel(); w = per + 1; B.put('Plants_Cactus', g.reshape(-1, 3), N.reshape(-1, 3), U.reshape(-1, 2), np.concatenate([np.stack([q, q + 1, q + w + 1], 1), np.stack([q, q + w + 1, q + w], 1)]), np.broadcast_to(color * (.62 + .38 * np.sin(k * math.pi)), (n, per + 1)).reshape(-1), True)
    return fr
def column(B, pts, r, ribs=10, spines=26):
    P = A3(curve(pts, 5)); n = len(P); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); e = L[-1] - L; R = r * np.sqrt(np.clip(1 - (1 - np.clip(e / (r * 1.3), 0, 1)) ** 2, .0004, 1)) * (.86 + .14 * smooth(L, 0, r * 3)); extra = [P[-1] - unit(P[-1] - P[-2]) * r * q for q in (.75, .4, .15)]
    P2 = np.concatenate([P[e > r], extra, P[-1:]]); e2 = np.concatenate([e[e > r], [r * .75, r * .4, r * .15, 0]]); R = r * np.sqrt(np.clip(1 - (1 - np.clip(e2 / (r * 1.2), 0, 1)) ** 2, .0004, 1)); L2 = L[-1] - e2; R *= .84 + .16 * smooth(L2, 0, r * 3); fr = ribbed(B, P2, R, ribs)
    for i in range(spines): j = rng.randint(1, len(P2) - 1); a = rng.randint(ribs) / ribs * math.tau + math.pi / ribs; t = unit(P2[j + 1] - P2[j - 1]); d = fr[j][0] * math.cos(a) + fr[j][1] * math.sin(a); s = r * .42; B.card('Plants_Cactus', C_('Cactus')[2 + i % 2], P2[j] + d * R[j] * 1.02 - t * s / 2, t, d, s, 0, d, .5, 1.)
def flower(B, at, o, s, slot=None):
    o = unit(o); t = unit(np.cross(o, [.3, .2, .9])); B.card('Plants_Cactus', C_('Cactus')[4], A3(at) - t * s / 2, t, o, s, 0, o, .5, 1., 2)
def Cactus(n):
    B = Build()
    if n == 1: column(B, [(0, 0, -.1), (.02, 0, 1.2), (0, .02, 2.55)], .20, 12, 50); column(B, [(.12, 0, 1.05), (.50, .02, 1.10), (.60, .02, 1.45), (.60, .0, 2.05)], .125, 9); column(B, [(-.12, 0, .75), (-.42, -.03, .82), (-.50, -.03, 1.15), (-.49, -.02, 1.55)], .115, 9); [flower(B, (.05 * math.cos(a), .05 * math.sin(a), 2.56), flat(a) * .7 + Z, .13) for a in (0, 2.1, 4.2)]
    if n == 2:
        for i in range(8): a = i * 2.4; q = flat(a) * (.13 * math.sqrt(i) + .02); h = 1.9 - .16 * i + rnd(-.15, .15); column(B, [q * .6 - Z * .1, q * 1.3 + Z * h * .4, q * 1.5 + Z * h], .10 - .004 * i, 8, 16)
    if n == 3:
        for x, y, r in ((0, 0, .36), (.48, .12, .23), (-.40, .22, .20), (.16, -.42, .16)):
            s = np.linspace(.12, 1, 11); th = s * math.pi; ribbed(B, [(x, y, r * .82 - math.cos(q) * r * .95) for q in th], np.maximum(np.sin(th), .01) * r, 14, .2)
            for i in range(int(90 * r)): a = rng.randint(14) / 14 * math.tau + math.pi / 14; q = rnd(.35, .92) * math.pi; d = A3([math.cos(a) * math.sin(q), math.sin(a) * math.sin(q), -math.cos(q)]); t = unit(Z - d * d[2] + 1e-6); B.card('Plants_Cactus', C_('Cactus')[2 + i % 2], A3([x, y, r * .82]) + d * r * .98 - t * .05, t, d, .10, 0, d, .5, 1.)
            for k in range(6 if r > .2 else 3): a = k * 1.05; flower(B, (x + math.cos(a) * r * .3, y + math.sin(a) * r * .3, r * 1.71), flat(a) * .6 + Z, r * .33)
    if n == 4: # paddles that grow out of paddles
        cu, cv = .75, .25
        def pad(p, d, f, s, depth):
            d = unit(d); f = unit(f - d * np.dot(f, d)); x = np.cross(d, f); p = A3(p)
            for g in (1, -1): B.patch('Plants_Cactus', lambda a, b: (lambda R, A: np.stack([p[q] + x[q] * R * np.sin(A) * s * .42 + d[q] * (s * .5 + R * np.cos(A) * s * .5) + f[q] * g * s * .085 * np.sqrt(np.maximum(1 - R * R, 0)) for q in range(3)], -1))(a, b * math.tau), 3, 10, lambda a, b: (cu + g * .205 * a * np.sin(b * math.tau), cv + .222 * a * np.cos(b * math.tau)), lambda a, b: .92 - .2 * a ** 3, True, flip=g > 0)
            if depth:
                for e in [rnd(-1.0, -.5), rnd(.35, 1.0)] + ([rnd(-.2, .2)] if rng.rand() < .4 else []): q = p + d * s * (.5 + .46 * math.cos(e)) + x * s * .40 * math.sin(e); pad(q, d * math.cos(e * .8) + x * math.sin(e * .8) + Z * .25, f + rng.normal(size=3) * .5, s * rnd(.68, .86), depth - 1)
            else:
                for e in (-.4, .3): q = p + d * s * (.5 + .5 * math.cos(e)) + x * s * .42 * math.sin(e); rng.rand() < .55 and flower(B, q + d * .02, d + f * .4, .13)
        for a, s in ((.2, .52), (2.2, .46), (4.1, .42)): pad(flat(a) * .12 - Z * .04, Z + flat(a) * .45, flat(a + 1.3), s, 2)
    if n == 5: column(B, [(0, 0, -.1), (.08, 0, 1.3), (.22, 0, 3.0)], .19, 11, 46); column(B, [(.10, .02, 1.4), (.30, .30, 1.5), (.36, .40, 1.8), (.38, .42, 2.2)], .11, 9, 20); column(B, [(.0, -.1, .9), (-.05, -.32, .95), (-.06, -.38, 1.12)], .10, 8, 12); column(B, [(-.45, .2, -.1), (-.5, .22, .5), (-.48, .2, .95)], .12, 9, 16)
    out_('Cactus', n, B)
def DesertShrub(n):
    B = Build(); c = C_('Heath')
    if n in (1, 2): k = Crown([(0, 0, .42, .42, .34), (.38, .1, .32, .32, .24), (-.35, -.1, .34, .34, .26)] if n == 1 else [(0, 0, .32, .38, .24), (.5, -.1, .26, .3, .2), (-.45, .2, .28, .3, .2), (.05, -.45, .22, .28, .18)]); stems(B, k, 9, .016, 'BarkDead', .08); clump(B, 'Plants_Heath', [c[2]], 9, .1, (.75, .72), 1.1, .1, 1); cover(B, k, 'Plants_Heath', [c[1]], [210, 260][n - 1], .30, tone=.2)
    if n == 3: clump(B, 'Plants_Heath', [c[2]], 26, .12, (.85, .8), 1.5, .12, 1, soft=.3); [B.tube(curve([(0, 0, -.05), flat(i * 1.1) * .15 + Z * .2, flat(i * 1.1) * rnd(.3, .5) + Z * rnd(.35, .7)], 3), np.linspace(.022, .006, 7), 'BarkDead', 5) for i in range(7)]
    if n == 4: # rosettes of sharp leaves, one in flower
        for x, y, s in ((0, 0, 1.), (.42, .22, .62), (-.38, .15, .5)):
            for i in range(int(34 * s) + 6): t = (i + .5) / (34 * s + 6); a = i * 2.39996; e = lerp(1.45, .12, t ** .8); d = flat(a); L = .58 * s * rnd(.85, 1.1); B.card('Plants_Cactus', C_('Cactus')[5], A3([x, y, .02]) + d * .03 * s, d * math.cos(e) + Z * math.sin(e), Z * math.cos(e) - d * math.sin(e), (L * .34, L), rnd(-.06, .12), unit(d + Z), .3, (1 - .3 * t) * rnd(.85, 1.1), 2, .35)
        B.tube([(0, 0, .1), (.03, .02, .8), (.02, .03, 1.45)], [.02, .015, .006], 'BarkPalm', 5); [B.card('Plants_Bloom', C_('Bloom')[7], (.02, .02, .75 + .7 * i / 15), flat(i * 2.4) * .9 + Z * .5, Z - flat(i * 2.4) * .5, .15 * (1.2 - i / 15 * .6), .1, Z, .3, 1.) for i in range(16)]
    out_('DesertShrub', n, B)
def Heather(n):
    B = Build(); B.twin = True; c = [Crown([(0, 0, .14, .42, .2), (.35, .1, .12, .3, .16), (-.33, .12, .12, .3, .15)]), Crown([(0, 0, .18, .32, .24)]), Crown([(-.4, 0, .12, .36, .18), (.1, .25, .14, .36, .2), (.5, -.1, .1, .34, .16), (0, -.3, .1, .3, .14)]), Crown([(0, 0, .2, .38, .26), (.4, 0, .12, .24, .15)])][n - 1]
    for i in range([85, 60, 120, 85][n - 1]): p = c.p[rng.randint(len(c.p))]; a = i * 2.4; q = math.sqrt(rng.rand()); d = flat(a); at = p[:3] * [1, 1, 0] + d * p[3] * q * .8; h = .30 * rnd(.8, 1.15) * (1.1 - .35 * q) * (p[4] / .2) ** .5; B.card('Plants_Heath', C_('Heath')[0], at, Z + d * q * .7 + rng.normal(size=3) * .12, d + flat(rnd(0, 6.3)) * .6, (h * 1.05, h), rnd(0, .2), unit(d * q + Z), .7, rnd(.8, 1.08))
    out_('Heather', n, B)
def Ivy(n):
    """Flat on a wall at y = 0; the leaves look to -y."""
    B = Build(); w, lo, hi = [(1.2, 0, 2.7), (1.25, .75, 3.0), (.55, 0, 2.9)][n - 1]; T = Tree(); T.line([(0, -.02, -.05), (.05, -.02, .3)] if n != 2 else [(0, -.02, 3.0), (.1, -.02, 2.9)]); k = 700; x = rng.uniform(-1, 1, k); z = rng.rand(k)
    if n == 2: L = .35 + .65 * np.abs(noise(np.stack([x * 2.6 + 9, x * 0, x * 0], 1), 3)) ** .6; food = np.stack([x * w, x * 0 - .03, hi - z * (hi - lo) * L * 1.2 + 0], 1); food = food[food[:, 2] > lo]
    else: edge = np.sin(math.pi * np.clip(.18 + z * .84, 0, 1)) ** .7 * (1 + .25 * noise(np.stack([z * 4, np.sign(x) * 3, z * 0], 1), 4)); food = np.stack([x * w * edge + (.18 * np.sin(z * 5) if n == 3 else 0), x * 0 - .03, z * hi], 1)
    T.colonize(food, .1, .13, 3., .22, .04 if n != 2 else -.1); T.radii(.032 if n != 2 else .02, .003); P = A3(T.P); P[:, 1] = -.02 - rng.rand(len(P)) * .01; T.P = list(P); wood(B, T, 'BarkOak', .0055, (6, 5, 4, 4, 3), None, .012); ids = rng.permutation(len(P))[:[300, 330, 210][n - 1]]
    for i in ids: p, d = P[i], unit(P[i] - P[T.par[i]]) if i else Z; s = rnd(.26, .40); up = d * [1, 0, 1] * .5 + Z * (-.5 if n == 2 else .3) + rng.normal(size=3) * [.6, .04, .4]; B.card('Plants_Climber@leaf', C_('Climber')[i % 2], p - [0, rnd(.02, .11), 0], up, (rnd(-.35, .35), -1, rnd(0, .5)), s, rnd(.0, .12), (up[0] * .3, -1, .35), .7, rnd(.72, 1.05), sink=.3)
    out_('Ivy', n, B)
# ---------------------------------------------------------------- flowers and herbs
def head(B, at, o, cell, s, slot, side=False):
    m = 'Plants_Bloom' + ('@bloom' if cell in (0, 13) else ''); c = C_('Bloom')[cell]
    if side:
        for a in (0, math.pi / 2): f = flat(a + rnd(-.3, .3)); B.card(m, c, A3(at) - Z * s * .35, Z + o * .2, f, s, 0, Z + f * .4, .5, 1.)
    else: o = unit(o); t = unit(np.cross(o, flat(rnd(0, 6.3)) + Z * .1)); B.card(m, c, A3(at) - t * s / 2, t, o, s, .0, Z * .5 + o, .4, rnd(.88, 1.05), 1 if s < .09 else 2, bend=0 if s < .09 else .12) if False else B.card(m, c, A3(at) - t * s / 2, t, o, s, .0 if s < .09 else .08, Z * .5 + o, .4, rnd(.88, 1.05))
def Flowers(n):
    B = Build(); B.twin = True; kinds = [[(0, .085, 'bloom', 0), (4, .11, 'bloom2', 0), (2, .08, 'bloom3', 0)], [(4, .13, 'bloom', 0), (5, .11, 'bloom', 0), (13, .15, 'bloom2', 0)], [(8, .30, 'bloom3', 1), (9, .26, 'bloom', 1), (0, .07, 'bloom2', 0)], [(10, .18, 'bloom3', 1), (3, .08, 'bloom2', 0), (1, .09, 'bloom', 0)], [(6, .15, 'bloom', 1), (7, .14, 'bloom2', 1), (6, .13, 'bloom3', 1)], [(14, .12, 'bloom', 0), (13, .17, 'bloom2', 0), (2, .09, 'bloom3', 0), (0, .07, 'bloom2', 0)]][n - 1]
    for i in range(34): x, y = rnd(-.95, .95), rnd(-.85, .85); d = flat(rnd(0, 6.3)); B.card(GRASS, C_('Grass')[4 + i % 4], (x, y, 0), Z + d * .2, d, (.5, rnd(.2, .3)), .2, Z + d * .2, .8, rnd(.75, 1.02), 1)
    spots = [(rnd(-.7, .7), rnd(-.62, .62), rng.randint(len(kinds))) for _ in range(9)]
    for i in range(62):
        x0, y0, k = spots[rng.randint(9)]; x, y = x0 + rng.normal() * .2, y0 + rng.normal() * .18
        if abs(x) > .95 or abs(y) > .85: continue
        c, s, slot, side = kinds[k]; h = rnd(.24, .42) if c not in (8, 9) else rnd(.20, .30); d = flat(rnd(0, 6.3)); up = unit(Z + d * rnd(0, .25)); p = A3([x, y, 0]); e = p + up * h; B.card('Plants_Herb', C_('Herb')[(k + n) % 3], p, up, flat(rnd(0, 6.3)), (h * .5, h * 1.02), .0, Z + d * .2, .7, rnd(.8, 1.05)); head(B, e, d * rnd(.2, .7) + Z, c, s * rnd(.85, 1.15), slot, side)
    out_('Flowers', n, B)
def bed(B, X, Y, h=.12, rows=0, m='Soil', lump=.035, ph=None):
    """Dug earth, higher in the middle or in rows along x."""
    ph = rnd(0, 50) if ph is None else ph
    def f(a, b): x, y = (a * 2 - 1) * X, (b * 2 - 1) * Y; e = np.clip((1 - np.abs(a * 2 - 1)) * X / .14, 0, 1) * np.clip((1 - np.abs(b * 2 - 1)) * Y / .12, 0, 1); z = h * (.55 + .45 * (np.cos((b * rows) * math.tau + math.pi) if rows else 1)); q = np.stack([x * 5 + ph, y * 5, 0 * x], -1).reshape(-1, 3); return (x + noise(q, 3).reshape(x.shape) * .03, y + noise(q, 4).reshape(x.shape) * .03, e ** .6 * (z + lump * fbm(q, 3, 5).reshape(x.shape)) - .015)
    B.patch(m, f, 16, max(rows * 6, 12), lambda a, b: (a * 2 * X, b * 2 * Y), 1.)
def Herbs(n):
    B = Build(); B.twin = True; bed(B, .8, .75, .09); H = C_('Herb'); rows = [[3, 5, 6], [4, 7, 5], [6, 3, 4, 5], [7, 6, 5, 3]][n - 1]
    if n in (1, 3): # stones around it
        for i in range(22): a = i / 22 * math.tau; q = max(abs(math.cos(a)) / .76, abs(math.sin(a)) / .70); B.take(stone((rnd(.17, .24), rnd(.12, .16), rnd(.10, .15)), i, at=(math.cos(a) / q, math.sin(a) / q, -.02), turn=math.degrees(a) + 90))
    if n == 2:
        for s in (-1, 1): B.take(board((1.6, .05, .17), (0, s * .72, .07), (0, 0, rnd(-1, 1)), 'WoodOld'), board((.05, 1.42, .17), (s * .77, 0, .07), (0, 0, rnd(-1, 1)), 'WoodOld', 'y')); [B.take(board((.06, .06, .3), (s * .80, t * .75, .08), mat='WoodOak', along='z')) for t in (-1, 1)]
    if n == 4: B.take(*[place(tube(curve([(x, y, .0), (x * .98, y * .98, .13)], 2), .018, 6, 'BarkOak'), (0, 0, 0)) for i in range(26) for a in [i / 26 * math.tau] for q in [max(abs(math.cos(a)) / .77, abs(math.sin(a)) / .72)] for x, y in [(math.cos(a) / q, math.sin(a) / q)]]); R = [(math.cos(a) / q, math.sin(a) / q) for i in range(105) for a in [i / 104 * math.tau * 2] for q in [max(abs(math.cos(a)) / .77, abs(math.sin(a)) / .72)]]; B.take(tube([(x * (1 + .022 * math.sin(i / 104 * math.tau * 26)), y * (1 + .022 * math.sin(i / 104 * math.tau * 26)), .035 + .07 * (i > 52)) for i, (x, y) in enumerate(R)], .010, 4, 'Wicker'))
    B.dim(.3, 20)
    for r, k in enumerate(rows):
        for j in range(5):
            x = lerp(-.60, .60, r / (len(rows) - 1)) + rnd(-.04, .04); y = lerp(-.55, .55, j / 4) + rnd(-.05, .05); h = [0, 0, 0, .42, .50, .55, .62, .84][k] * rnd(.85, 1.1)
            for i in range(5): d = flat(i * 2.4 + j); B.card('Plants_Herb', H[k], (x + d[0] * .05, y + d[1] * .05, .06), Z + d * rnd(.05, .35), d + flat(rnd(0, 6)) * .3, (h * .62, h * rnd(.85, 1.05)), .08, Z + d * .6, .7, rnd(.85, 1.05), 2)
    out_('Herbs', n, B)
def Nettle(n):
    B = Build(); B.twin = True; m, R, h = [(13, .3, 1.0), (20, .5, .85), (9, .2, 1.25), (15, .4, 1.0)][n - 1]
    for i in range(m):
        q = math.sqrt((i + .5) / m); d = flat(i * 2.4); up = Z + d * rnd(.02, .28) * q + rng.normal(size=3) * .05; z = h * rnd(.7, 1.1); a = rnd(0, 3)
        for k in range(2): B.card('Plants_Frond', C_('Frond')[2], d * R * q, up, flat(a + k * math.pi / 2), (z * .30, z), .05, Z + d * .5, .6, rnd(.8, 1.05), 2)
    out_('Nettle', n, B)
def WaterLily(n):
    B = Build(); W = C_('Water'); pads = [[(0, 0, .30), (.52, .1, .25), (-.45, .28, .27), (.12, .55, .22), (-.2, -.52, .28), (.42, -.42, .20), (-.68, -.2, .16)], [(0, 0, .36), (.6, -.2, .28), (-.6, -.1, .30), (.25, .6, .30), (-.35, .6, .20), (.1, -.6, .24), (.75, .35, .18), (-.6, -.6, .18), (.62, -.65, .14)], [(-.1, 0, .26), (.38, .2, .2), (-.1, .48, .18), (.2, -.4, .22)]][n - 1]
    for i, (x, y, r) in enumerate(pads): # pads: flat, with a rim that rises a little
        u0, v0, u1, v1 = W[i % 2]; t = rnd(0, 6.3); c, s = math.cos(t), math.sin(t); z0 = .008 + .006 * (i % 3); ph = rnd(0, 6); B.patch('Plants_Water', lambda a, b: (lambda X, Y: (x + r * (X * c - Y * s), y + r * (X * s + Y * c), z0 + .06 * r * np.maximum(np.hypot(X, Y) - .75, 0) * 4 * (1 + np.sin(np.arctan2(Y, X) * 3 + ph)) * .7))(a * 2 - 1, b * 2 - 1), 4, 4, lambda a, b: (lerp(u0, u1, a), lerp(v0, v1, b)), 1., True)
    for x, y, s in [[(.22, .28, .17), (-.42, -.12, .14)], [(.3, .22, .19), (-.3, .28, .16), (.35, -.45, .13)], [(.14, .1, .16)]][n - 1]:
        for k, (m, e, l) in enumerate(((9, .25, 1.), (8, .65, .88), (6, 1.05, .72))):
            for i in range(m): d = flat((i + k * .5) / m * math.tau); B.card('Plants_Water@bloom', W[6], A3([x, y, .015]) + d * s * .08, d * math.cos(e) + Z * math.sin(e), Z * math.cos(e) - d * math.sin(e), (s * .72 * l, s * l), -.22, Z + d * .3, .3, 1. - .10 * (2 - k), 2, .0)
        B.card('Plants_Water', W[5], (x - s * .3, y, .03 + s * .42), (1, 0, 0), Z, s * .6, 0, Z, .5, (1, .8, .3))
    for i in range(16 if n == 2 else 9): p = flat(i * 2.4) * rnd(.3, .85); B.card('Plants_Water', W[7], p + Z * .004, flat(rnd(0, 6)), Z, rnd(.14, .26), 0, Z, .9, 1.)
    out_('WaterLily', n, B)
def Seaweed(n):
    B = Build(); W = C_('Water'); k = [(10, .22, (.42, 1.5), .35), (13, .4, (.36, 1.0), .5), (9, .18, (.5, 2.1), .3)][n - 1]; clump(B, 'Plants_Water', [W[2]] if n != 2 else [W[3], W[3], W[2]], *k, .25, 4, soft=.4); o = rock((.36, .3, .14), 7 + n, 90, 'RockDark'); place(o, (0, 0, -.05)); B.take(o); out_('Seaweed', n, B)
# ---------------------------------------------------------------- mushrooms
def shroom(B, x, y, H, R, h, top=0, slot='@cap', bend=.06, sr=.2, seg=16, bell=1., rg=None, z=0., tone=1., glow=False, lean=None, skin_=None):
    a = rnd(0, 6.3); d = (flat(a) if lean is None else unit(A3([*lean, 0]))) * bend; s = np.linspace(0, 1, 6); P = np.stack([x + d[0] * s ** 1.6 * H, y + d[1] * s ** 1.6 * H, z - .02 + s * (H - h * .7)], 1); w = R * sr * (1.15 - .4 * s + .5 * np.exp(-s * 6)); stem(B, P, w, 8 if R > .06 else 6, rg, tone); t = (rnd(-10, 10) + d[1] * -40, rnd(-10, 10) + d[0] * 40); cap(B, P[-1], R, h, .28, t, top, slot, seg=seg, bell=bell, tone=tone, skin_=(1, 1, 1) if not top else skin_ or SKINS[0])
    if glow: # drops of light on the hat and under it
        for k in range(glow): b = k * 2.4; q = .25 + .6 * math.sqrt((k + .5) / glow); e = P[-1] + A3([math.cos(b) * R * q, math.sin(b) * R * q, h * (1 - q ** 2.1) + R * .015]); r = R * rnd(.05, .10); V = A3([(1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (0, 0, .7)]); B.put('Glow@glow', e + V * r, V + Z * .3, V[:, :2], [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)])
        B.patch('Glow@glow', lambda a, b: (P[-1][0] + R * (.5 - .32 * a) * np.cos(b * math.tau), P[-1][1] + R * (.5 - .32 * a) * np.sin(b * math.tau), P[-1][2] + R * (.10 * a) - R * .01), 1, seg, lambda a, b: (a, b))
def Fungus(n):
    B = Build(); g = 9 if n in (1, 3, 5) else 0; S = [[(0, .05, .95, .42, .26), (.45, -.15, .62, .28, .18), (-.42, .1, .7, .32, .2), (.1, -.42, .38, .2, .12), (-.3, -.35, .28, .15, .1), (.62, .28, .3, .16, .1), (-.66, -.2, .22, .11, .08)], [(-.15, .1, .66, .55, .16), (.45, .05, .42, .38, .11), (-.52, -.18, .34, .28, .09), (.2, -.38, .26, .24, .08), (.62, -.34, .16, .15, .05)], [(0, 0, 1.05, .20, .42), (.22, .12, .8, .16, .34), (-.24, .08, .72, .15, .32), (.08, -.24, .55, .13, .27), (-.22, -.25, .4, .10, .2), (.42, -.12, .42, .10, .2), (-.5, .05, .34, .08, .17), (.55, .2, .24, .07, .13)], [(.1, .1, .8, .5, .30), (-.45, .0, .5, .32, .2), (.35, -.35, .3, .2, .13)], [(-.3, .1, .85, .3, .22), (.3, .15, 1.0, .34, .24), (.02, -.25, .5, .22, .15), (.6, -.15, .4, .18, .12), (-.65, -.1, .4, .19, .12)]][n - 1]
    for i, (x, y, H, R, h) in enumerate(S): shroom(B, x, y, H, R, h, [0, 1, 1, 0, 1][n - 1], '@cap', .16, [.24, .22, .34, .3, .22][n - 1], 18 if R > .2 else 12, .75 if n == 3 else 1., None if n == 3 else .7 if n in (1, 4) else None, glow=(g if R > .14 else 4) if g else False, skin_=SKINS[n])
    for i in range(16): d = flat(i * 2.4) * rnd(.25, .72); r = rnd(.025, .05); shroom(B, d[0], d[1] * .8, rnd(.07, .16), r, r * .8, 1, '@cap', .1, .24, 7, skin_=SKINS[n])
    if n == 4: # shelves on a stump
        T = Build(); T.tube([(-.05, .32, -.05), (-.05, .34, .3), (0, .36, .62), (0, .37, .74)], [.26, .2, .18, .15], 'BarkDead', 10, flare(4, .15, .4)); B.join(T); [cap(B, (.0 + .20 * math.sin(a), .34 - .20 * math.cos(a), z), r, .08, .2, (rnd(-6, 6), rnd(-6, 6)), 1, seg=12, skin_=SKINS[2]) for a, z, r in ((-.5, .28, .15), (.2, .42, .17), (.9, .55, .13), (-1., .5, .11))]
    B.put('Moss', *(lambda q: (q, Z, q[:, :2], [(0, i, i % 14 + 1) for i in range(1, 15)]))(A3([(0, 0, .035)] + [(math.cos(a) * .72 * w, math.sin(a) * .52 * w, -.005) for i in range(14) for a in [i / 14 * math.tau] for w in [rnd(.8, 1.05)]])), .8); B.dim(.25, 20, .4); out_('Fungus', n, B)
def Mushrooms(n):
    B = Build(); k = [(9, .055, .13, .7, 0, .16, 1.), (13, .035, .15, .9, 1, .14, .85), (7, .085, .11, .45, 1, .26, 1.), (16, .028, .11, 1.0, 0, .16, .8), (6, .06, .22, .8, 1, .22, 1.)][n - 1]
    for i in range(k[0]): q = math.sqrt((i + .3) / k[0]); d = flat(i * 2.4 + rnd(-.3, .3)) * q * (.22 if n != 4 else .14); s = rnd(.6, 1.25) * (1.15 - .4 * q); shroom(B, d[0], d[1], k[2] * s, k[1] * s, k[1] * s * k[3], k[4], '@cap', .14 + .1 * q, k[5], 12, k[6], .72 if n in (1, 5) and s > .8 else None, lean=d[:2] + 1e-4, skin_=SKINS[n])
    B.dim(.08, 20, .45); clump(B, GRASS, C_('Grass')[4:], 6, .24, (.28, .12), .5, .2, 1); out_('Mushrooms', n, B)

if __name__ == '__main__':
    for a in ARGS or list(VERSIONS):
        k, _, v = a.partition('_')
        for n in ([int(v)] if v else range(1, VERSIONS[k] + 1)): reset(seed=50 * n + sum(map(ord, k))); globals()[k](n)
