"""Two small materials of their own for what is in houses: Furniture_Food (16 kinds of food, one field each) and Furniture_Drawn
(a globe, a map, pages, herbs, stars and a clock, all by hand and of no real place). homekit.py knows where the fields are."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
reset(); N = 1024; F = N // 4
y, x = [q.ravel() for q in np.mgrid[0:F, 0:F] / F]; P = lambda k, s=0, z=0.: np.stack([x * k, y * k, 0 * x + z + s], 1)
def mix(a, b, t): t = np.clip(t, 0, 1)[:, None]; return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t
def field(name):
    f = lambda k, s=0, o=4: fbm(P(k, s * 3.7), o, s); sp = lambda k, s=0: smooth(noise(P(k, s * 2.1), s), .35, .7); r = .7; h = f(8, 1) * .3
    if name in ('apple', 'greenapple'):
        c = mix((.38, .02, .02), (.50, .09, .035), .5 + 1.1 * f(3, 1)) if name == 'apple' else mix((.28, .36, .06), (.50, .45, .10), .5 + f(3, 1)); c = mix(c, (.66, .40, .12), .4 * smooth(noise(P(1) * [40, 3, 1], 5), .1, .8) * smooth(f(3, 7), -.1, .4)); c = mix(c, (.8, .65, .35), .22 * smooth(noise(P(60), 9), .5, .8)); r = .32
    elif name == 'pear': c = mix(mix((.42, .42, .08), (.62, .50, .12), .5 + f(3, 1)), (.45, .20, .06), .7 * smooth(f(2.5, 4), 0, .5)); c = mix(c, (.28, .18, .07), .6 * sp(50, 3)); r = .4
    elif name in ('plum', 'grape'): c = mix((.07, .02, .08), (.20, .04, .14), .5 + f(3, 1)) if name == 'plum' else mix((.10, .02, .06), (.22, .10, .18), .5 + f(4, 1)); c = mix(c, (.30, .28, .40), .45 * smooth(f(6, 4), 0, .5)); r = .4
    elif name == 'crust': c = mix((.33, .14, .035), (.62, .35, .12), .5 + 1.2 * f(4, 1)); c = mix(c, (.14, .05, .015), .6 * smooth(f(3, 3), .1, .5)); c = mix(c, (.82, .72, .55), .5 * smooth(f(9, 6), .12, .5)); h = f(14, 2) + .5 * f(5, 8); r = .75
    elif name == 'crumb': c = mix((.70, .55, .33), (.84, .72, .50), .5 + f(6, 1)); p = smooth(noise(P(24), 4), .2, .6); c = mix(c, (.48, .33, .16), .6 * p); h = -p; r = .95
    elif name == 'cheese': c = mix((.74, .47, .11), (.84, .62, .22), .5 + f(4, 1)); p = smooth(noise(P(7), 4), .42, .5); c = mix(c, (.45, .24, .04), .75 * p); h = -2 * p; r = .5
    elif name == 'rind': c = mix((.52, .30, .07), (.70, .46, .14), .5 + f(4, 1)); c = mix(c, (.26, .15, .05), .6 * smooth(f(7, 4), .1, .5)); h = f(20, 2) * .6; r = .55
    elif name == 'meat': c = mix((.23, .045, .025), (.42, .12, .06), .5 + f(4, 1)); c = mix(c, (.62, .42, .28), .8 * smooth(np.sin(y * 30 + 5 * f(3, 5)), .75, 1)); c = mix(c, (.09, .025, .015), .5 * smooth(f(5, 7), .1, .5)); r = .5
    elif name == 'fat': c = mix((.70, .56, .40), (.82, .72, .56), .5 + f(4, 1)); c = mix(c, (.45, .16, .09), .5 * smooth(f(5, 3), .2, .5)); r = .45
    elif name == 'carrot': c = mix((.60, .20, .03), (.76, .33, .06), .5 + f(4, 1)); g = smooth(noise(P(1) * [4, 40, 1], 6), .45, .7); c = mix(c, (.36, .12, .03), .6 * g); h = -g; r = .6
    elif name == 'cabbage':
        v = np.abs(np.sin(np.arctan2(y - .1, x - .5) * 9 + 1.2 * f(3, 2))); c = mix((.16, .26, .07), (.36, .45, .17), .5 + f(3, 1)); g = smooth(v, .16, .02) + .5 * smooth(np.abs(f(9, 6)), .05, .0); c = mix(c, (.62, .68, .42), .8 * g); h = g + f(6, 3); r = .55
    elif name == 'pumpkin': c = mix((.55, .20, .03), (.70, .32, .05), .5 + f(4, 1)); c = mix(c, (.75, .55, .25), .5 * sp(18, 5)); r = .5
    elif name == 'egg': c = mix((.72, .56, .42), (.82, .70, .58), .5 + f(3, 1)); c = mix(c, (.45, .28, .17), .5 * sp(40, 3)); r = .6
    elif name == 'onion': g = np.sin(x * 60 + 4 * f(2, 5)); c = mix((.50, .24, .08), (.70, .42, .17), .5 + .5 * g * .6 + f(5, 1)); h = g * .5; r = .4
    return c, h, np.full(len(x), r) + .1 * f(9, 9)
def save(folder, meters, col, h, rough, strength, extra={}):
    """col: n x n x 3 with the first row at the bottom."""
    n = col.shape[0]; d = os.path.join(ASSETS, 'Materials', folder); os.makedirs(d, exist_ok=True); gx = np.roll(h, -1, 1) - np.roll(h, 1, 1); gy = np.roll(h, -1, 0) - np.roll(h, 1, 0); nm = np.stack([-gx * strength, -gy * strength, np.ones_like(h)], 2); nm /= np.linalg.norm(nm, axis=2)[..., None]
    lin = np.clip(col, 0, 1); srgb = np.where(lin < .0031308, lin * 12.92, 1.055 * np.maximum(lin, 1e-9) ** (1 / 2.4) - .055)
    for name, a in (('Color', srgb), ('Normal', nm * .5 + .5), ('ORM', np.stack([np.ones_like(h), np.clip(rough, 0, 1), 0 * h], 2))):
        im = bpy.data.images.new(name, n, n, alpha=False); im.colorspace_settings.name = 'Non-Color'; im.pixels.foreach_set(np.concatenate([a, np.ones((n, n, 1))], 2).astype(np.float32).ravel()); im.file_format = 'JPEG'; im.filepath_raw = os.path.join(d, name + '.jpg'); im.save(quality=88)
    json.dump({'meters': 1, **extra}, open(os.path.join(d, 'material.json'), 'w')); print('##', folder, 'done')
FOOD = ['apple', 'greenapple', 'pear', 'plum', 'crust', 'crumb', 'cheese', 'rind', 'meat', 'fat', 'carrot', 'cabbage', 'pumpkin', 'grape', 'egg', 'onion']
C = np.zeros((N, N, 3)); H = np.zeros((N, N)); R = np.zeros((N, N))
for i, n in enumerate(FOOD):
    c, h, r = field(n); a, b = (3 - i // 4) * F, i % 4 * F; C[a:a + F, b:b + F] = c.reshape(F, F, 3); H[a:a + F, b:b + F] = h.reshape(F, F); R[a:a + F, b:b + F] = r.reshape(F, F)
save('Furniture_Food', 1, C, H, R, 1.6)
# --- drawings
yy, xx = np.mgrid[0:N, 0:N] / N; Q = np.stack([xx.ravel(), yy.ravel(), 0 * xx.ravel()], 1); g = lambda k, s=0, o=5: fbm(Q * k + s * 5.3, o, s).reshape(N, N)
paper = (np.array((.66, .53, .33)) * (1 + .22 * g(5, 1) + .10 * g(40, 2))[..., None]); ink = np.zeros((N, N)); C = paper.copy()
def blend(m, c, k=1.): global C; m = np.clip(m, 0, 1)[..., None] * k; C = C * (1 - m) + np.array(c) * m
def box(a, b, c, d): return (xx >= a) & (xx < c) & (yy >= b) & (yy < d)
def line(p, w, where, wob=.0, col=(.09, .045, .02), k=.9):
    p = np.array(p, float) * N; w = w * N; lo = np.maximum(np.floor(p.min(0) - 3 * w - 2), 0).astype(int); hi = np.minimum(np.ceil(p.max(0) + 3 * w + 2), N).astype(int); X, Y = np.meshgrid(np.arange(lo[0], hi[0]), np.arange(lo[1], hi[1])); d = np.full(X.shape, 1e9)
    for a, b in zip(p, p[1:]): v = b - a; t = np.clip(((X - a[0]) * v[0] + (Y - a[1]) * v[1]) / max(1e-9, v @ v), 0, 1); d = np.minimum(d, np.hypot(X - a[0] - t * v[0], Y - a[1] - t * v[1]))
    m = np.clip(w / 2 + .5 - d, 0, 1)[..., None] * k; s = (slice(lo[1], hi[1]), slice(lo[0], hi[0])); C[s] = C[s] * (1 - m) + np.array(col) * m
circle = lambda x, y, r, n=60: [(x + r * math.cos(i / n * math.tau), y + r * math.sin(i / n * math.tau)) for i in range(n + 1)]
# the globe: an invented world, that closes around
lon = xx * math.tau; lat = (yy - .75) / .25 * math.pi / 2; S = np.stack([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)], 2).reshape(-1, 3); hh = (fbm(S * 1.55 + 4.2, 6, 77) + .10 * np.abs(S[:, 2]) ** 3).reshape(N, N); top = yy >= .5; land = smooth(hh, .035, .05) * top
blend(top, (.20, .27, .25)); blend(top * (.5 + .5 * g(6, 3)), (.33, .36, .27), .6); blend(smooth(hh, -.05, .04) * top * (1 - land), (.40, .42, .30), .7); blend(land, (.58, .43, .21)); blend(land * smooth(hh, .15, .32), (.38, .24, .10), .8); blend(land * smooth(g(9, 8), .05, .3), (.30, .30, .12), .6); blend(top * smooth(np.abs(hh - .042), .010, .003), (.10, .05, .02), .9)
for i in range(12): line([(i / 12 + .001, .5), (i / 12 + .001, 1)], .0012, 0, k=.35)
for i in range(1, 6): line([(0, .5 + i / 12), (1, .5 + i / 12)], .0012 if i != 3 else .003, 0, k=.45)
# the map: an island with hills, a river and a way
m = box(0, 0, .5, .5); u, v = (xx - .25) / .19, (yy - .25) / .17; hh = 1 - np.hypot(u, v) + .9 * g(9, 5); land = smooth(hh, .16, .2) * m; blend(m * (1 - land) * (.6 + .4 * np.sin(yy * 500 + 5 * g(8, 6))), (.36, .42, .36), .45); blend(m * land, (.70, .56, .32), .6); blend(m * smooth(np.abs(hh - .18), .055, .015), (.10, .05, .02), .85); blend(m * smooth(np.abs(hh - .02), .03, .01), (.10, .05, .02), .3)
q = np.random.RandomState(4)
for i in range(26):
    a, b = q.uniform(.15, .27), q.uniform(.24, .35)
    if hh[int(b * N), int(a * N)] > .35: line([(a - .012, b), (a, b + .018), (a + .013, b)], .003, 0); line([(a, b + .018), (a + .003, b + .004)], .002, 0, k=.6)
for i in range(50):
    a, b = q.uniform(.24, .37), q.uniform(.13, .27)
    if hh[int(b * N), int(a * N)] > .35: line(circle(a, b, .0055, 8), .002, 0); line([(a, b - .006), (a, b - .012)], .002, 0)
way = [(.13 + i * .021, .22 + .025 * math.sin(i * .9) - i * .002) for i in range(12)]
for a, b in list(zip(way, way[1:]))[::1]: line([a, tuple(np.array(a) + (np.array(b) - a) * .55)], .004, 0, col=(.42, .06, .03))
for k in (-1, 1): line([(way[-1][0] - .012, way[-1][1] - .012 * k), (way[-1][0] + .012, way[-1][1] + .012 * k)], .005, 0, col=(.42, .06, .03))
for i in range(16): a = i * math.tau / 16; r = .042 if i % 4 == 0 else .025 if i % 2 == 0 else .016; line([(.42, .08), (.42 + r * math.sin(a), .08 + r * math.cos(a))], .003, 0)
line(circle(.42, .08, .019), .002, 0)
for k in (.012, .02): line([(k, k), (.5 - k, k), (.5 - k, .5 - k), (k, .5 - k), (k, k)], .0025, 0)
# pages: strokes that are no writing
def lines(a, b, c, d, seed):
    q = np.random.RandomState(seed); z = d
    while z > b: 
        s = a
        while s < c - .012: w = q.uniform(.008, .03); w = min(w, c - s); n = max(3, int(w / .0028)); line([(s + i * w / n, z + q.uniform(-.0022, .0022)) for i in range(n + 1)], .0017, 0, k=.75); s += w + .006
        z -= .0125
for k in (0, 1): lines(.515 + k * .122, .27, .615 + k * .122, .475 - (k == 0) * .035, 3 + k)
line([(.53, .465), (.56, .478), (.59, .462), (.61, .474)], .004, 0, col=(.42, .06, .03)); line(circle(.525, .468, .007), .003, 0, col=(.42, .06, .03))
def plant(x0, y0, h, s, col):
    q = np.random.RandomState(s); line([(x0, y0), (x0 + .004, y0 + h * .5), (x0 - .002, y0 + h)], .0032, 0, col=(.13, .17, .05))
    for i in range(7):
        z = y0 + h * (.25 + .1 * i); k = 1 if i % 2 else -1; w = .034 * (1 - .09 * i); p = [(x0, z), (x0 + k * w * .5, z + .017), (x0 + k * w, z + .013), (x0 + k * w * .5, z + .003), (x0, z)]; line(p, .0025, 0, col=(.13, .17, .05)); line([p[0], p[2]], .006, 0, col=(.22, .28, .08), k=.6)
    for i in range(8): a = i * .785; line([(x0, y0 + h), (x0 + .012 * math.cos(a), y0 + h + .012 * math.sin(a))], .005, 0, col=col, k=.8)
plant(.81, .30, .14, 1, (.45, .10, .06)); lines(.77, .262, .86, .285, 9); lines(.885, .27, .985, .33, 11); plant(.935, .345, .10, 2, (.16, .18, .42))
# stars
m = box(.5, 0, .75, .25); blend(m, (.035, .06, .12), .93); G = (.72, .55, .22)
for r in (.115, .085, .05): line(circle(.625, .125, r), .0022, 0, col=G)
for i in range(12): a = i * math.tau / 12; line([(.625 + .085 * math.cos(a), .125 + .085 * math.sin(a)), (.625 + .115 * math.cos(a), .125 + .115 * math.sin(a))], .002, 0, col=G)
q = np.random.RandomState(12)
for i in range(5):
    p = [np.array((.625, .125)) + .068 * np.array((math.cos(i * 1.256), math.sin(i * 1.256)))]
    for j in range(3): p.append(p[-1] + q.uniform(-.026, .026, 2))
    line(p, .0014, 0, col=G, k=.6)
    for z in p: line([z - [.004, 0], z + [.004, 0]], .003, 0, col=(.9, .85, .65)); line([z - [0, .004], z + [0, .004]], .003, 0, col=(.9, .85, .65))
line(circle(.625, .125, .012), .012, 0, col=G)
# the clock: strokes and a sun, no numbers
m = box(.75, 0, 1, .25); blend(m, (.74, .66, .48)); I = (.06, .04, .03); line(circle(.875, .125, .118), .004, 0, col=I); line(circle(.875, .125, .092), .0022, 0, col=I)
for i in range(60): a = i * math.tau / 60; r = .094 if i % 5 == 0 else .108; line([(.875 + r * math.cos(a), .125 + r * math.sin(a)), (.875 + .116 * math.cos(a), .125 + .116 * math.sin(a))], .007 if i % 5 == 0 else .002, 0, col=I)
for i in range(16): a = i * math.tau / 16; line([(.875 + .028 * math.cos(a), .125 + .028 * math.sin(a)), (.875 + (.07 if i % 2 else .055) * math.cos(a), .125 + (.07 if i % 2 else .055) * math.sin(a))], .006, 0, col=(.55, .30, .06))
line(circle(.875, .125, .014), .028, 0, col=(.62, .36, .08))
save('Furniture_Drawn', 1, C, g(60, 4), .85 + .05 * g(9, 2), .5)
