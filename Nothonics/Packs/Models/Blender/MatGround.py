"""Grounds in three versions each. All versions of one have the same average color, so that they can lie side by side."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *
from MatStone import face, moss, blocks, rubble, moss_spots
from MatRock import granite
from MatOther import crumbs, earth, mossy
import MatWood

def versions(name, *each, **common):
    """Registers name_1, name_2 …; each is a function that gives height, color, rough and more for save()."""
    for k, f in enumerate(each):
        def one(f=f, k=k): h, c, r, *more = f(); save(f'{name}_{k + 1}', h, c, r, **{**dict(meters=2, bump=1.), **common, **(more[0] if more else {})})
        one.__name__ = f'{name}_{k + 1}'; material(one)
N = 1024
# ---------------------------------------------------------------- things that lie around
LEAVES = [lambda a, b, i: np.where(np.abs(b) < np.sqrt(np.clip(1 - a * a, 0, 1)) * (1 - .25 * a), .25 + .3 * a * a - .12 * np.abs(b) + .10 * (np.abs(b) < .06), -1),
          lambda a, b, i: np.where(np.abs(b) < np.sqrt(np.clip(1 - a * a, 0, 1)) * (.72 + .28 * np.cos(a * 15)) * (.8 + .3 * a), .25 + .35 * a * a + .10 * (np.abs(b) < .05), -1),
          lambda a, b, i: np.where(np.abs(b) < (1 - np.abs(a)) ** .7 * (1 - .3 * a), .22 + .5 * b * b + .10 * (np.abs(b) < .06), -1)]
def litter(T, count, s, meters, z, long=(.018, .042), wide=.55, kind=None, col=None):
    """Fallen leaves."""
    r = rs(s); k = r.randint(0, 3, count) if kind is None else np.full(count, kind); L = r.uniform(*long, count) / meters; return T.lay(r.rand(count), r.rand(count), r.rand(count) * 6.3, L, L * wide * r.uniform(.7, 1.1, count), z + r.rand(count) * .5, lambda a, b, i: LEAVES[k[i]](a, b, i), r.normal(0, .18, count))
def twigs(T, count, s, meters, z, long=(.02, .10), wide=(.001, .0035)): r = rs(s); return T.lay(r.rand(count), r.rand(count), r.rand(count) * 6.3, r.uniform(*long, count) / meters, r.uniform(*wide, count) / meters, z, lambda a, b, i: (1 - b * b) * .5, r.normal(0, .18, count))
def stones(T, count, s, meters, size=(.005, .02), z=0., power=2.5, sink=.25):
    """Round pebbles, more small ones than large ones. The height is in half stones."""
    r = rs(s); x, y = spread(count, s); q = size[0] + (size[1] - size[0]) * r.rand(count) ** power; T.sizes = getattr(T, 'sizes', np.zeros(0)); T.sizes = np.concatenate([T.sizes, q]); lx, ly, p = r.normal(0, .3, count), r.normal(0, .3, count), r.uniform(2., 3.4, count)
    return T.lay(x, y, r.rand(count) * 6.3, q / meters, q * r.uniform(.6, .95, count) / meters, z, lambda a, b, i: q[i] * (np.clip(1 - np.abs(a) ** p[i] - np.abs(b) ** p[i], 0, 1) ** .5 * (1 + lx[i] * a + ly[i] * b) - sink) - np.where(np.abs(a) ** p[i] + np.abs(b) ** p[i] >= 1, 9, 0))
def on_ground(h, count, s, meters, size, **k): T = Strewn(h.shape[0], h); return stones(T, count, s, meters, size, h_at(h, count, s), **k)
def h_at(h, count, s): x, y = spread(count, s); n = h.shape[0]; return h[(y * n).astype(int) % n, (x * n).astype(int) % n]
def stone_color(T, U, V, s, cols, dry=1.): i = np.maximum(T.id, 0); f = fbm(U + pick(i, 1), V + pick(i, 2), 60, 60, 4, s, .6); c = ramp(np.clip(.1 + .8 * pick(i, s) + .25 * f, 0, 1), *cols); c = mix(c, c * np.array([1.12, .97, .82], F), pick(i, s + 3) ** 2); return tone(c, 1 - .35 * (np.hypot(T.a, T.b) ** 4))
def grass(U, V, s, meters, base, basec, count, cols, long=(.018, .05), wide=(.0011, .0024), dry=0., patch=None, thick=.02, mess=1.2, f=9):
    """Blades seen from above, in tufts. patch: where it grows, 0 to 1."""
    n = U.shape[0]; r = rs(s); k = int(count * meters * meters); x, y = r.rand(k), r.rand(k); f = int(f * meters); K = rs(s + 1); g = f * f; tx, ty, tq = K.rand(g), K.rand(g), K.rand(g); ci, cj = np.floor(x * f).astype(int), np.floor(y * f).astype(int); t = cj * f + ci; dx, dy = x * f - ci - tx[t], y * f - cj - ty[t]; ang = np.arctan2(-dx, dy) + r.normal(0, mess, k); L = r.uniform(*long, k) * (.7 + .5 * tq[t]) / meters
    ix = ((y * n).astype(int) % n, (x * n).astype(int) % n); keep = np.ones(k, bool) if patch is None else patch[ix] > r.rand(k); L = np.where(keep, L, L * .0 + 1 / n); lay = np.sort(r.rand(k)); T = Strewn(n, 0.).lay(x, y, ang, L, r.uniform(*wide, k) / meters, np.where(keep, lay, -5), lambda a, b, i: np.where(np.abs(b) < 1 - .9 * np.clip(a, 0, 1) ** 2, .32 + .22 * (1 - a * a) - .10 * np.abs(b) + .06 * a, -1), r.normal(0, .28, k)); i = np.maximum(T.id, 0)
    H = blur(T.H, .5); d = dents(H, 9); q = np.clip(.10 + .5 * pick(i, s) + .3 * lay[i] + .22 * T.a + .20 * (tq[t[i]] - .5) + .22 * fbm(U, V, 3, 3, 4, s + 2), 0, 1); c = ramp(q, *cols); c = mix(c, ramp(pick(i, s + 5), '8F8448', 'B5A566'), .85 * (pick(i, s + 4) < dry + .5 * dry * fbm(U, V, 4, 4, 4, s + 6))); c = tone(c, (.55 + .45 * smooth(lay[i], .1, .8)) * (1 - .35 * np.maximum(d, 0)) * (1 - .12 * T.b)); m = T.on[..., None]; return np.where(m, c, basec * .7), base + H * thick, T, H
GREEN = ('2A3D14', '456020', '65852F', '8CA64A')
def lawn(s, count=9000, dry=.03, extra=None, bare=0., cols=GREEN, long=(.018, .05), mean='5C7A36', thick=.02, **k):
    U, V = grid(N); ec, eh, _ = earth(U, V, s + 50, ('30241A', '4A3828', '67513A'), 2); patch = None if not bare else 1 - cover(fbm(*warp(U, V, .04, 6, s), 5, 5, 5, s + 7), bare, .25) * .93; c, h, T, H = grass(U, V, s, 2, eh * .3, ec, count, cols, long, dry=dry, patch=patch, thick=thick, **k)
    if extra: c, h = extra(U, V, c, h, H)
    return h, c, np.where(T.on, .82, .97), dict(mean=mean, bump=.8, sink=.45)
def clover(U, V, c, h, H, s=5, count=420):
    r = rs(s); w = fbm(U, V, 3, 3, 4, s); x, y = r.rand(count * 5), r.rand(count * 5); keep = w[(y * N).astype(int), (x * N).astype(int)] > .12; x, y = x[keep][:count], y[keep][:count]; k = len(x); q = r.uniform(.0045, .009, k); t = r.rand(k) * TAU; T = Strewn(N, blur(H, 2) * .6 - .1)
    for m in range(3): T.lay(x - np.sin(t + m * TAU / 3) * q * 1.0, y + np.cos(t + m * TAU / 3) * q * 1.0, t + m * TAU / 3, q, q * .9, .75 + r.rand(k) * .5, lambda a, b, i: np.where(np.hypot(a, b) < 1 - .25 * (a > .5) * (np.abs(b) < .3), .3 - .15 * b * b - .08 * (np.abs(b) < .10), -1))
    g = ramp(np.clip(.2 + .6 * pick(T.id % max(k, 1), 3) + .3 * (np.hypot(T.a, T.b) < .5), 0, 1), '3A5A22', '557A30', '7C9C52'); return np.where(T.on[..., None], g, c), np.where(T.on, h + .006, h)
def flowers(U, V, c, h, H, s=9, count=80, cols=('F0EDE2', 'E8CF4E', 'C9A8D8')):
    r = rs(s); x, y = r.rand(count), r.rand(count); q = r.uniform(.0035, .006, count); T = Strewn(N); p = 6
    for m in range(p): t = m * TAU / p + x * 9; T.lay(x - np.sin(t) * q, y + np.cos(t) * q, t, q, q * .5, .5, lambda a, b, i: .4 - .2 * a * a - np.where(a * a + b * b > 1, 9, 0))
    col = np.array([rgb(q) for q in cols])[(np.maximum(T.id, 0) % count) % len(cols)]; T2 = Strewn(N).lay(x, y, 0, q * .5, q * .5, 1, lambda a, b, i: 1 - a * a - b * b); c = np.where(T.on[..., None], col, c); c = np.where(T2.on[..., None], rgb('D8A92C'), c); return c, np.where(T.on | T2.on, h + .006, h)
versions('Ground_Grass', lambda: lawn(3), lambda: lawn(13, extra=lambda U, V, c, h, H: flowers(U, V, *clover(U, V, c, h, H), H)), lambda: lawn(23, 8000, .16, bare=.10, long=(.02, .065), mess=.8, f=6))
DRY = ('6B5B2C', '94803F', 'B8A259', 'D3C07E')
versions('Ground_GrassDry', lambda: lawn(33, 7000, 0, cols=DRY, bare=.05, mean='A28E52'), lambda: lawn(43, 6000, 0, cols=DRY, bare=.12, long=(.02, .07), mess=.8, f=6, mean='A28E52'), lambda: lawn(53, 8000, 0, cols=('5E5A2A', '8C7E3C', 'B09A52', 'D0BC7A'), bare=.12, long=(.015, .045), mean='A28E52'))
def forest(s, leaves=2600, needles=0, twig=90, mossd=0., ferns=0):
    U, V = grid(N); c, h, r = earth(U, V, s, ('211811', '3A2B1D', '584430'), 2, deep=.03); T = Strewn(N, -9.)
    if needles: rr = rs(s + 1); T.lay(rr.rand(needles), rr.rand(needles), rr.rand(needles) * 6.3, rr.uniform(.008, .022, needles) / 2, rr.uniform(.0007, .0012, needles) / 2, rr.rand(needles) * .8, lambda a, b, i: .3 - .1 * b * b, rr.normal(0, .15, needles))
    a0 = T.count; litter(T, leaves, s + 2, 2, .2 + .6 * (needles > 0)); a1 = T.count; twigs(T, twig, s + 3, 2, 1.); i = np.maximum(T.id, 0); H = blur(np.maximum(T.H, 0), .5); d = dents(H, 10)
    lc = ramp(np.clip(.05 + .9 * pick(i, s) + .18 * T.a, 0, 1), '3E2716', '6B4322', '8F5E2E', 'A97F48', '7A6A4A'); lc = tone(lc, 1 - .22 * (np.abs(T.b) < .07) * (i >= a0) - .15 * T.b ** 2); nc = ramp(pick(i, s + 4), '5A3A1E', '85582E', 'A67A48'); tc = ramp(np.clip(pick(i, s + 5) - .3 * T.b, 0, 1), '3A2C20', '6A5644', '8A7862'); lc = np.where((i < a0)[..., None], nc, np.where((i >= a1)[..., None], tc, lc)); c = np.where(T.on[..., None], tone(lc, 1 - .5 * np.maximum(d, 0)), tone(c, .75)); H2 = h + H * .009 * T.on
    if mossd: mc, mh = mossy(U, V, s + 7, 2, sprigs=6000); m = cover(fbm(*warp(U, V, .05, 6, s), 4, 4, 5, s + 8) - .25 * (H > .6), mossd, .08); c = mix(c, mc, m); H2 = mix(H2, h + .012 + mh * .5, m)
    return H2, c, .92, dict(mean='5A4228', bump=.9, sink=.45)
versions('Ground_ForestFloor', lambda: forest(63, 3600), lambda: forest(73, 700, 16000, 160, .09), lambda: forest(83, 2000, 4000, 240, .05))

# ---------------------------------------------------------------- sand, snow, ice
def sand(s, ripples=11, deep=.007, pebbles=0, shells=0, wander=.7):
    U, V = grid(N); a, b = warp(U, V, .02, 4, s, 4); big = fbm(a, b, 3, 3, 4, s + 1); h = .022 * big; w = 0
    if ripples: t = V * ripples + wander * fbm(U, V, 2, 3, 3, s + 2) + .25 * fbm(U, V, 7, 5, 3, s + 3); f = t - np.floor(t); w = np.where(f < .68, smooth(f, 0, .68), 1 - smooth(f, .68, 1.)) * (.45 + .55 * smooth(fbm(U, V, 3, 4, 3, s + 4), -.5, .3)); w = blur(w, 2); h = h + deep * w
    g = white(N, s) - .5; f = fbm(U, V, 130, 130, 2, s + 5); c = ramp(np.clip(.5 + .35 * big + .18 * (w - .5) + .30 * blur(g, .6) + .08 * f, 0, 1), 'B99B66', 'D3B983', 'E5D2A4'); h = h + .0006 * f + .0009 * blur(g, .8)
    if pebbles: T = on_ground(h, pebbles, s + 6, 2, (.003, .013), sink=.35); c = np.where(T.on[..., None], stone_color(T, U, V, s, ('8C7C62', 'B0A084', 'D0C4AA', '77695A')), c); h = T.H
    if shells: r = rs(s); x, y = spread(shells, s + 7); q = r.uniform(.008, .015, shells); T = Strewn(N, -9.).lay(x, y, r.rand(shells) * 6.3, q / 2, q * .8 / 2, 0, lambda a, b, i: np.where(a * a + b * b < 1, .3 + .5 * np.sqrt(np.clip(1 - a * a - b * b, 0, 1)) + .10 * np.cos(np.arctan2(b, a + 1.05) * 24), -1)); c = np.where(T.on[..., None], ramp(pick(T.id, 2), 'E8DECB', 'D8B49A', 'C9BEB0') * (.8 + .2 * np.cos(np.arctan2(T.b, T.a + 1.05) * 24))[..., None], c); h = np.where(T.on, h + .006 * T.H, h)
    return h, c, .95, dict(mean='D0B47E')
versions('Ground_Sand', lambda: sand(93), lambda: sand(103, 0, pebbles=380), lambda: sand(113, 17, .004, 90, 26, 1.1))
def snow(s, mode=0):
    U, V = grid(N); a, b = warp(U, V, .05, 3, s, 4); big = blur(fbm(a, b, 3, 3, 4, s + 1), 3); f = fbm(U, V, 80, 80, 4, s + 2, .6); g = white(N, s); h = .030 * big + .0009 * f
    if mode == 1: t = b * 5 + 1.2 * fbm(U, V, 3, 2, 4, s + 3); q = t - np.floor(t); h = h + .012 * blur(q * (1 - smooth(q, .9, 1)), 2) * smooth(fbm(U, V, 4, 3, 3, s + 4), -.4, .3)
    if mode == 2: h = h + .006 * crumbs(U, V, N, 2, s + 5, ((9, 1.), (22, .5)))[0] * smooth(fbm(U, V, 3, 3, 4, s + 6), -.1, .4)
    k = dents(h, 24); c = ramp(np.clip(.62 + .22 * big - .22 * k + .10 * f, 0, 1), 'C9D7E8', 'E2EAF3', 'F4F6F8')
    if mode == 2: r = rs(s); T = Strewn(N, -9.); m = 260; T.lay(r.rand(m), r.rand(m), r.rand(m) * 6.3, r.uniform(.006, .022, m), r.uniform(.0006, .0011, m), 0, lambda a, b, i: .4 - .2 * b * b, r.normal(0, .3, m)); c = np.where(T.on[..., None], ramp(pick(T.id, 1), '8A7A54', 'B5A67C'), c); h = np.where(T.on, h + .003, h)
    return h, tone(c, 1 + .04 * (g > .985)), np.clip(.74 - .35 * (g > .985), 0, 1), dict(mean='E2E8EF', sink=.12)
versions('Ground_Snow', lambda: snow(123), lambda: snow(133, 1), lambda: snow(143, 2))
def ice(s, cracked=1., dust=.12, f=3):
    U, V = grid(N); a, b = warp(U, V, .03, 5, s, 5); big = fbm(*warp(U, V, .08, 3, s + 1), 3, 3, 5, s + 2); c = ramp(np.clip(.5 + .6 * big, 0, 1), '6F9FB8', '9CC3D4', 'C3DEE8'); cr = np.zeros_like(U); h = .0025 * big
    for k, (g, w) in enumerate(((f, .010), (f * 2 + 1, .007), (f * 5, .006))): K = Cells(*warp(a, b, .02 / (k + 1), 9 * (k + 1), s + 3 + k, 3), g, g, s + 5 + k, 1.); m = smooth(fbm(U, V, 4, 4, 3, s + 9 + k), .15 - .35 * cracked, .5 - .3 * cracked); cr = np.maximum(cr, (np.exp(-K.edge / w) + .35 * np.exp(-K.edge / (w * 7))) * m * (1 - .25 * k)); c = tone(c, 1 + .10 * (pick(K.id, s) - .5) / (k + 1))
    r = rs(s); n = 420; x, y = spread(n, s); B = Strewn(N).lay(x, y, 0, q := r.uniform(.0015, .007, n), q, 0, lambda a, b, i: 1 - a * a - b * b); B = B.on * smooth(np.hypot(B.a, B.b), .3, 1) * smooth(fbm(U, V, 4, 4, 3, s + 14), 0, .3); c = mix(c, rgb('EAF4F7'), np.clip(.75 * cr + .4 * B, 0, 1)); d = cover(fbm(*warp(U, V, .06, 4, s + 15, 5), 4, 4, 6, s + 16), dust, .3); c = mix(c, rgb('E9EFF4'), .85 * d); return h - .0015 * cr + .002 * d, c, mix(.10 + .3 * np.clip(cr, 0, 1), .75, d), dict(mean='A8CBDA', sink=.1)
versions('Ground_Ice', lambda: ice(153), lambda: ice(163, .6, .20, 2), lambda: ice(173, 1.5, .06, 4))

# ---------------------------------------------------------------- earth, gravel, mud
def dirt(s, pebbles=500, cracked=0, tufts=0.):
    U, V = grid(N); a, b = warp(U, V, .04, 5, s, 5); big = fbm(a, b, 3, 3, 5, s + 1); lump, q = crumbs(U, V, N, 2, s + 2, ((18, 1.), (45, .5), (90, .3))); f = fbm(U, V, 120, 120, 3, s + 3, .6); hard = smooth(big, -.2, .3); h = .020 * big + .009 * lump * (1 - .75 * hard) + .0008 * f; c = ramp(np.clip(.42 + .3 * big + .14 * lump * (1 - hard) + .14 * f, 0, 1), '5C4830', '836A47', 'A38A62')
    if cracked: K = Cells(*warp(U, V, .025, 8, s + 4, 4), 9, 9, s + 5, 1.); K2 = Cells(*warp(U, V, .012, 16, s + 6, 4), 21, 21, s + 7, 1.); m = smooth(fbm(U, V, 3, 3, 4, s + 8), -.35, .15); cr = np.maximum((1 - smooth(K.edge, .015, .06)), .7 * (1 - smooth(K2.edge, .015, .07))) * m; h = h - .010 * cr + .004 * smooth(K.edge, .0, .3) * m; c = tone(c, (1 - .6 * cr) * (1 + .12 * (pick(K.id, s) - .5)))
    T = on_ground(h, pebbles, s + 9, 2, (.003, .016), sink=.35); c = np.where(T.on[..., None], stone_color(T, U, V, s, ('6E6252', '8E8270', 'AFA38E')), c); h = T.H
    if tufts: patch = cover(fbm(*warp(U, V, .04, 7, s), 5, 5, 5, s + 11), tufts, .12); c, h, G, _ = grass(U, V, s + 12, 2, h, c / .7, 5000, ('4A5526', '6E7A3A', '94994F', 'B3A867'), (.012, .035), patch=patch, thick=.010)
    return h, c, .96, dict(mean='846D4A')
versions('Ground_Dirt', lambda: dirt(183), lambda: dirt(193, 220, 1), lambda: dirt(203, 320, 0, .14))
def gravel(s, count=5200, size=(.008, .034), cols=('6A655C', '918B80', 'B3ADA1', '7C7468'), power=2.2):
    U, V = grid(N); T = Strewn(N, -.02); r = rs(s); stones(T, count, s, 2, size, r.uniform(-.004, .006, 1)[0], power, 0.); stones(T, count * 2, s + 1, 2, (size[0] * .5, size[0] * 1.3), -.004, 1.2, 0.); h = np.maximum(T.H, -.006); d = dents(h, 9); e = earth(U, V, s + 5, ('3E352A', '5C5143', '776B5A'), 2)[0]; f = fbm(U, V, 110, 110, 2, s + 6); c = np.where((T.on & (T.H > -.004))[..., None], stone_color(T, U, V, s, cols), e); c = tone(c, (1 - .5 * np.maximum(d, 0)) * (1 + .1 * f)); return h + .0006 * f, c, .88, dict(mean='8E887D', sink=.45)
versions('Ground_Gravel', lambda: gravel(213), lambda: gravel(223, 11000, (.005, .018)), lambda: gravel(233, 2600, (.012, .055), power=1.8))
def field(s, rows=6, clod=1., stubble=0, sprout=0):
    """Ploughed: the furrows run along v."""
    U, V = grid(N); t = U * rows + .10 * fbm(U, V, 4, 5, 3, s) + .05 * fbm(U, V, 14, 14, 3, s + 1); f = t - np.floor(t); ridge = .5 - .5 * np.cos(f * TAU); ridge = ridge ** .8; lump, q = crumbs(U, V, N, 2, s + 2, ((13, 1.), (30, .6), (65, .35))); fine = fbm(U, V, 110, 110, 3, s + 3, .6); big = fbm(U, V, 3, 3, 5, s + 4); h = .050 * ridge + .024 * clod * lump * (.6 + .4 * ridge) + .001 * fine; c = ramp(np.clip(.22 + .34 * ridge + .18 * lump + .12 * fine + .2 * big, 0, 1), '34241A', '553D2A', '785A3E'); r = rs(s)
    if stubble: k = stubble; T = Strewn(N, -9.).lay((np.floor(r.rand(k) * rows) + .5 + r.normal(0, .07, k)) / rows, r.rand(k), r.normal(0, .8, k), r.uniform(.006, .018, k), r.uniform(.0009, .0016, k), 0, lambda a, b, i: .5 - .3 * b * b); c = np.where(T.on[..., None], ramp(np.clip(pick(T.id, 1) - .2 * T.b, 0, 1), '8E7440', 'B89D60', 'D3BC84'), c); h = np.where(T.on, h + .004, h)
    if sprout:
        k = sprout; x = (np.floor(r.rand(k) * rows) + .5 + r.normal(0, .04, k)) / rows; y = np.floor(r.rand(k) * 26) / 26 + r.normal(0, .004, k); T = Strewn(N, -9.); t = r.rand(k) * 6.3
        for m in range(4): w = t + m * TAU / 4 + r.normal(0, .3, k); L = r.uniform(.006, .012, k); T.lay(x - np.sin(w) * L, y + np.cos(w) * L, w, L, L * .38, r.rand(k) * .3, lambda a, b, i: np.where(np.abs(b) < np.sqrt(np.clip(1 - a * a, 0, 1)), .4 - .2 * b * b - .1 * (np.abs(b) < .1), -1))
        c = np.where(T.on[..., None], ramp(np.clip(pick(T.id, 1) + .3 * (np.abs(T.b) < .12), 0, 1), '4C6A26', '6E8F36', '95B055'), c); h = np.where(T.on, h + .008, h)
    return h, c, .97, dict(mean='58422E')
versions('Ground_Soil', lambda: field(243), lambda: field(253, 5, 1.35, 700), lambda: field(263, 7, .8, 0, 260))
def cave(s, deep=.7, pebbles=220, wet=.08, cols=('4E463C', '6C6356', '8A8071')):
    U, V = grid(N); c, h = granite(U, V, s, cols, deep=deep, lichen=0, speck=.5); T = on_ground(h, pebbles, s + 12, 2, (.005, .03), sink=.3); c = np.where(T.on[..., None], stone_color(T, U, V, s, ('544C42', '756B5E', '938979')), c); h = blur(T.H, .6); low = np.percentile(h, 100 * wet); w = 1 - smooth(h, low, low + .012); sandy = smooth(-h, -np.percentile(h, 40), -np.percentile(h, 12)); c = mix(c, rgb('6E6048'), .3 * sandy); c = tone(c, 1 - .35 * w); return np.maximum(h, low), c, mix(.9, .16, w ** 2), dict(mean='6A6054')
versions('Ground_Cave', lambda: cave(273), lambda: cave(283, .45, 700, .08), lambda: cave(293, .85, 90, .18))
def swamp(s, water=.35, weed=.4, leaves=260, tufts=.12):
    U, V = grid(N); a, b = warp(U, V, .06, 4, s, 5); big = fbm(a, b, 3, 3, 5, s + 1); f = fbm(U, V, 60, 60, 4, s + 2); mc, mh = mossy(U, V, s + 3, 2, ('1E240F', '3A431C', '58612A', '7A7E3C'), 5000); h = .045 * big + .003 * f; low = np.percentile(h, 100 * water); m = cover(fbm(a, b, 6, 6, 5, s + 4) + .8 * big, .42, .15); c = ramp(np.clip(.5 + .4 * big + .2 * f, 0, 1), '2A2217', '43372399'[:6], '5D4E34'); c = mix(c, mc, m); h = h + m * mh * .45
    T = Strewn(N, -9.); litter(T, leaves, s + 5, 2, 0.); c = np.where(T.on[..., None], ramp(pick(T.id, s), '3E2E18', '6B4E26', '7E6A3C'), c); h = np.where(T.on, h + .003, h); patch = cover(big + .4 * f, tufts, .1); c, h, _, _ = grass(U, V, s + 6, 2, h, c / .7, 4500, ('38461A', '586A28', '7C8A3C', 'A09A54'), (.02, .06), patch=patch, thick=.012); w = 1 - smooth(h, low, low + .004); wc = mix(rgb('1C2214'), rgb('2E3620'), smooth(f, -.5, .5)); c = mix(tone(c, 1 - .3 * (1 - smooth(h, low, low + .02))), wc, .85 * w); h = np.maximum(h, low); r = mix(.9, .06, w)
    r2 = rs(s + 8); k = int(9000 * weed); x, y = r2.rand(k), r2.rand(k); D = fbm(*warp(U, V, .07, 4, s + 9, 4), 5, 5, 4, s + 10); ix = ((y * N).astype(int), (x * N).astype(int)); ok = (D[ix] > .02) & (w[ix] > .8); q = r2.uniform(.0011, .0026, k); W = Strewn(N, -9.).lay(x[ok], y[ok], 0, q[ok], q[ok], 0, lambda a, b, i: 1.2 - a * a - b * b - np.where(a * a + b * b > 1, 9, 0)); c = np.where(W.on[..., None], ramp(pick(W.id, 3), '55702A', '7A9440', '98AC58'), c); r = np.where(W.on, .6, r); return h + .0006 * W.on, c, r, dict(mean='454627')
versions('Ground_Swamp', lambda: swamp(303), lambda: swamp(313, .5, .8, 120, .08), lambda: swamp(323, .22, .3, 500, .2))
def lava(s, f=5, hot=.5, smoothy=0.):
    """Black crust that floats on the glow. What shines is in Emissive.jpg."""
    U, V = grid(N); a, b = warp(U, V, .035, 5, s, 5); K = Cells(a, b, f, f, s, 1.); K2 = Cells(*warp(a, b, .012, 14, s + 1, 4), f * 3, f * 3, s + 2, 1.); q = pick(K.id, s); gap = .02 + .05 * hot * (.4 + q); m = smooth(fbm(U, V, 4, 4, 4, s + 3), -.15, .35); e2 = K2.edge + .10 * (1 - m); e = np.minimum(K.edge + .02 * fbm(U, V, 30, 30, 3, s + 4), e2 * .5); crust = smooth(e, gap * .4, gap * 1.3); rope = fbm(a + .03 * fbm(U, V, 6, 6, 3, s + 5), b, 4, 30, 4, s + 6); k = facets(a, b, 14, s + 7); f_ = fbm(U, V, 80, 80, 4, s + 8, .6); h = .035 * smooth(e, 0, .22) + crust * (.008 * k + .006 * smoothy * rope + .0018 * f_ + .012 * (q - .5))
    heat = np.clip((1 - crust) * (.75 + .5 * fbm(U, V, 9, 9, 4, s + 9)) + .32 * np.exp(-e / (gap * 1.2)) * crust + .16 * cover(fbm(U, V, 40, 40, 4, s + 10), .10, .1) * smooth(.25 - e, 0, .2), 0, 1); c = ramp(np.clip(.4 + .5 * k + .25 * f_ + .2 * (q - .5), 0, 1), '1A1514', '2E2624', '4A3F3A'); c = mix(c, rgb('C0401A'), np.clip(heat * 1.1, 0, 1)); return h, c, mix(.92, .5, heat), dict(heat=np.stack([np.clip(heat * 1.2, 0, 1), np.clip(heat, 0, 1) ** 1.8 * .8, np.clip(heat, 0, 1) ** 4 * .5], -1), emissive=[1., .45, .15], mean='3E2A22')
versions('Ground_Lava', lambda: lava(333), lambda: lava(343, 4, .75, 1.), lambda: lava(353, 7, .35, .3))

# ---------------------------------------------------------------- floors
SAND, WINE, INK, CREAM, SEA = [rgb(q) for q in ('CDB083', '8A4A34', '4A4540', 'E0D2B0', '6E8480')]
def star(U, V):
    p, q = (U * 4) % 1 - .5, (V * 4) % 1 - .5; r = np.hypot(p, q); a = np.arctan2(q, p); w = .30 * (1 + .32 * np.cos(8 * a)); c = np.where((r < w)[..., None], WINE, CREAM); c = np.where((r < w * .55)[..., None], SAND, c); c = np.where((r < .06)[..., None], INK, c); d = .5 - np.maximum(np.abs(p), np.abs(q)); c = np.where((d < .055)[..., None], SAND, c); return np.where((np.abs(d - .07) < .013)[..., None], INK, c)
def fans(U, V):
    rows, cnt = 8, 5; out = np.broadcast_to(SAND, U.shape + (3,)).copy(); done = np.zeros(U.shape, bool)
    for dj in (0, 1, 2):
        j = np.floor(V * rows).astype(int) - dj + 0; x = (U * cnt + .5 * (j % 2)) % 1 - .5; y = V * rows - j; r = np.hypot(x, y * cnt / rows); on = (r < .56) & (y >= 0) & ~done; k = np.floor(r / .56 * 6).astype(int); col = np.array([WINE, CREAM, SAND, CREAM, SEA, INK])[np.clip(k, 0, 5)]; out = np.where(on[..., None], col, out); done |= on
    return out
def waves(U, V):
    t = V * 4; j = np.floor(t).astype(int); y = t - j; w = .5 + .16 * np.sin(TAU * (U * 4 + .5 * (j % 2))); d = np.abs(y - w); c = np.where((d < .07)[..., None], INK, np.where((d < .16)[..., None], SEA, CREAM)); e = np.abs(y - (1 - w) ); c = np.where(((e < .06) & (d > .09))[..., None], WINE, c); g = np.minimum(y, 1 - y); return np.where((g < .10)[..., None], SAND, np.where((np.abs(g - .125) < .02)[..., None], INK, c))
def mosaic(s, pattern, k=80):
    U, V = grid(N); a, b = U + .0011 * fbm(U, V, 40, 40, 3, s), V + .0011 * fbm(U, V, 40, 40, 3, s + 1); i, j = np.floor(a * k), np.floor(b * k); id = (j.astype(int) % k) * k + i.astype(int) % k; x, y = a * k - i - .5, b * k - j - .5; col = pattern((i % k + .5) / k, (j % k + .5) / k); q = pick(id, s); t = (q - .5) * .35; x, y = x * np.cos(t) - y * np.sin(t), x * np.sin(t) + y * np.cos(t); e = .5 - np.maximum(np.abs(x), np.abs(y)) - .05 * pick(id, s + 1); on = smooth(e, .02, .09); gone = (pick(id, s + 2) < .012 + .10 * smooth(fbm(U, V, 4, 4, 4, s + 3), .25, .6)); on = on * ~gone
    f = fbm(U, V, 90, 90, 3, s + 4); c = tone(col, .82 + .3 * pick(id, s + 5)); c = tone(c, 1 + .08 * f); worn = smooth(fbm(*warp(U, V, .05, 4, s), 3, 3, 5, s + 6), -.2, .5); c = mix(c, rgb('A89878'), .22 * worn); g = tone(np.broadcast_to(rgb('8E8068'), c.shape), .8 + .2 * f); lean = ((pick(id, s + 7) - .5) * x + (pick(id, s + 8) - .5) * y) * .003; return .0035 * on + lean * on + .0008 * (q - .5) * on + .004 * fbm(U, V, 3, 3, 3, s + 9), mix(g, c, on), mix(.95, .38 + .25 * worn, on), dict(mean='AE9570')
versions('Ground_Mosaic', lambda: mosaic(363, star), lambda: mosaic(373, fans), lambda: mosaic(383, waves))
PAVE = dict(joint=.012, round_=.012, mortar='5E5545', depth=.012, rough=.55, tint=.22, chipped=1.1, lichen=.05, cut=.0006, warpy=.003)
def walked(t, mean, shine=.18, green=0., s=0):
    c, h, r, R, on, U, V = t; w = smooth(fbm(*warp(U, V, .05, 4, s), 3, 3, 5, s + 90), -.3, .4) * on; c = tone(c, 1 + .07 * w)
    if green: c, h, r, _ = moss(c, h, r, U, V, s + 91, green, 2, where=1.4 * (1 - on) + .1 * dents(h, 10), thick=.004)
    return h, c, r - shine * w, dict(mean=mean)
versions('Ground_Paving', lambda: walked(blocks(N, 2, (1, 1, 1, 1), (4, 4, 4, 4), 393, ('8C8371', 'A99F8A', 'C2B9A5'), uneven=.0, shifts=(0, .125, 0, .125), **PAVE), 'A39884', s=393), lambda: walked(blocks(N, 2, (.7, 1.3, .7, 1.3), (5, 3, 5, 3), 403, ('8C8371', 'A99F8A', 'C2B9A5'), uneven=.05, **PAVE), 'A39884', s=403), lambda: walked(blocks(N, 2, (1, 1, 1, 1, 1), (5,) * 5, 413, ('8C8371', 'A99F8A', 'C2B9A5'), uneven=.0, shifts=(0, .1, 0, .1, 0.05), **{**PAVE, 'chipped': 2.2}), 'A39884', green=.05, s=413))
FLAG = dict(joint=.02, round_=.018, mortar='544C3E', depth=.018, rough=.95, tint=.32, chipped=1.6, lichen=.08, warpy=.009); FC = ('7A7467', '989182', 'B5AE9F')
versions('Ground_Flags', lambda: walked(blocks(N, 2, (.4, .3, .36, .46, .34), (4, 5, 3, 4, 5), 423, FC, uneven=.45, **FLAG), '918A7C', s=423), lambda: walked(rubble(N, 2, 5, 433, FC, .07, '544C3E', .018, .85, 1.1, .12, .3, .8, .012), '918A7C', s=433), lambda: walked(blocks(N, 2, (.5, .4, .55, .45), (3, 4, 3, 4), 443, FC, uneven=.5, **FLAG), '918A7C', green=.10, s=443))
CC = ('5A5750', '7A766D', '98938A')
versions('Ground_Cobbles', lambda: walked(rubble(N, 2, 16, 453, CC, .12, '4A4336', .035, .62, 1.0, .42, .35, .5, .006), '6F6B62', s=453), lambda: walked(rubble(N, 2, 13, 463, CC, .13, '4A4336', .045, .85, 1.0, .40, .4, .6, .008), '6F6B62', green=.12, s=463), lambda: walked(blocks(N, 2, (1,) * 14, (12, 13) * 7, 473, CC, uneven=.25, joint=.016, round_=.035, mortar='4A4336', depth=.028, rough=.7, tint=.4, chipped=.5, lichen=.03, warpy=.006), '6F6B62', s=473))
def deck(s, count, look, ends=2, **k): c, h, r, R, (U, V) = MatWood.planks(2, count, s, look, ends=ends, **k); return h, c, r + .04, dict(mean='7C5C3C')
OAK = ('5C4128', '83603C', 'A58058')
versions('Ground_Planks', lambda: deck(483, 9, lambda u, v: MatWood.oak(u, v, 484, OAK, rings=50, knots=5)), lambda: deck(493, 6, lambda u, v: MatWood.oak(u, v, 494, OAK, rings=44, knots=8, split=90), 1, uneven=.35, gap=.009), lambda: deck(503, 12, lambda u, v: MatWood.gray_wood(u, v, 504, ('57442F', '846A4C', 'A68C6A'), '7A4F2C', rings=54, knots=4, split=60), 3, gap=.007))
def road(s, deep=.045, stony=700, green=.5, puddle=0.):
    """Two ruts along v, 1.3 m apart; between them grows what the wheels leave."""
    U, V = grid(N); u = U + .012 * fbm(U, V, 2, 3, 3, s); d = np.minimum(np.abs((u - .175 + .5) % 1 - .5), np.abs((u - .825 + .5) % 1 - .5)); rut = (1 - smooth(d, .03, .115 + .02 * fbm(U, V, 4, 6, 3, s + 1))) * (1 + .35 * fbm(U, V, 2, 5, 3, s + 9)); mid = 1 - smooth(np.abs((u - .5)), .08, .22); a, b = warp(U, V, .04, 5, s, 4); big = fbm(a, b, 3, 3, 5, s + 2); lump, _ = crumbs(U, V, N, 2, s + 3, ((20, 1.), (48, .5), (90, .3))); f = fbm(U, V, 120, 120, 3, s + 4, .6); drag = fbm(U, V, 60, 3, 3, s + 5) * rut
    h = -deep * rut + .014 * big + .010 * lump * (1 - .8 * rut) + .012 * mid + .002 * drag + .0008 * f; c = ramp(np.clip(.45 + .28 * big + .15 * lump * (1 - rut) + .14 * f + .1 * drag - .08 * rut, 0, 1), '59472F', '806947', 'A08962'); T = on_ground(h, stony, s + 6, 2, (.004, .022), sink=.4); c = np.where(T.on[..., None], stone_color(T, U, V, s, ('6E6354', '8F8472', 'B0A591')), c); h = T.H; r = np.full_like(U, .96)
    if green: patch = np.clip(mid * green * smooth(fbm(*warp(U, V, .05, 6, s + 10), 7, 7, 5, s + 7), -.3, .35) * 1.2, 0, 1); c, h, G, _ = grass(U, V, s + 8, 2, h, c / .7, 6500, ('4B5826', '6C7A38', '8F984E', 'B0A868'), (.014, .04), patch=patch, thick=.012)
    if puddle: low = np.percentile(h, 100 * puddle); w = 1 - smooth(h, low, low + .012); h = np.maximum(h, low); c = tone(c, 1 - .30 * w); r = mix(r, .07, w)
    return h, c, r, dict(mean='7E6A48')
versions('Ground_Road', lambda: road(513), lambda: road(523, .06, 400, .25, .10), lambda: road(533, .03, 1800, .7))
if __name__ == '__main__': run()
