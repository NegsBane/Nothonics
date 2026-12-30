"""Paints the tufts of a coat for drawn art styles (ArtStyle::Anime): bl.sh DrawnFur.py Beasts_Boar [Beasts_Wolf …], then node materials.cjs
An artist does not draw hairs, but tufts that overlap like shingles, each in one tone; their points make the borders between
light and dark. This lays them along the hairs of the material's Color.jpg, as dark or light as the coat is there, and
writes Materials/<name>/Tufts.png: red how light a tuft is, green chance (the same all over a tuft), blue the line at its point.
Scales, feathers, short hair, bare skin and coats with marks: HIDES says how each is painted.
The picture can be painted over by hand: nothing else is made from it."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
LONG, WIDE, STEP = 58., 8.5, (22., 10.)  # of a tuft, in points of a picture 1024 wide; how far apart their roots are, along and across

def picture(path):
    o = bpy.data.images.load(path); o.colorspace_settings.name = 'Non-Color'; w, h = o.size; a = np.empty(w * h * 4, np.float32); o.pixels.foreach_get(a); return a.reshape(h, w, 4)[::-1, :, :3].astype(float)

def soft(a, r):
    """Blurred by r points (three boxes)."""
    k = max(int(round(r)), 1)
    for _ in range(3):
        for x in (0, 1):
            p = np.concatenate([np.repeat(a.take([0], x), k + 1, x), a, np.repeat(a.take([-1], x), k, x)], x).cumsum(x); n = a.shape[x]; a = (p.take(range(2 * k + 1, 2 * k + 1 + n), x) - p.take(range(0, n), x)) / (2 * k + 1)
    return a

def parts(folder, w, h):
    """The places of the picture: (x0, y0, x1, y1, where hair points to, how large tufts are)."""
    f = os.path.join(folder, 'atlas.json'); places = json.load(open(f)).get('places') if os.path.exists(f) else None
    if not isinstance(places, dict): return [(0, 0, w, h, (-.5, 1.), 1.)]
    out = []
    for name, (x, y, a, b, *_) in places.items():
        to = (-.6, 1.) if name.endswith(('side', 'inner')) else (0., 1.) if name.endswith(('front', 'back')) else (-1., 0.)
        out.append((int(x * w), int((1 - y - b) * h), int(math.ceil((x + a) * w)), int(math.ceil((1 - y) * h)), to, .62 if name.startswith('head') else .72 if name.startswith(('fore', 'hind')) else 1.))
    return out

def tufts(name):
    folder = os.path.join(ASSETS, 'Materials', name); C = picture(os.path.join(folder, 'Color.jpg')); h, w = C.shape[:2]; k = w / 1024; q = np.random.RandomState(11)
    L = np.log2(np.maximum(C @ (.3, .6, .1), .02)); fine = soft(L, 1 * k)
    # How the hairs lie: across them the brightness changes most
    gy, gx = np.gradient(fine); r = 7 * k; xx, yy, xy = soft(gx * gx, r), soft(gy * gy, r), soft(gx * gy, r); A = .5 * np.arctan2(2 * xy, xx - yy) + math.pi / 2; dx, dy = np.cos(A), np.sin(A)
    tone = soft(L, 7 * k); R = np.full((h, w), .5); G = np.full((h, w), .5); B = np.zeros((h, w)); count = 0
    for x0, y0, x1, y1, to, size in parts(folder, w, h):
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, w), min(y1, h); s = size * k
        t = tone[y0:y1, x0:x1]; lo, hi = np.percentile(t, 8), np.percentile(t, 92); hi = max(hi, lo + .8); mid = (np.median(t) - lo) / (hi - lo)
        R[y0:y1, x0:x1] = .5; along, across = STEP[0] * s, STEP[1] * s; tx, ty = np.array(to) / np.hypot(*to)
        roots = [(x + q.uniform(-.5, .5) * across * 1.3, y + q.uniform(-.5, .5) * along) for y in np.arange(y0 - along, y1 + along, along) for x in np.arange(x0 - across, x1 + across, across)]
        big = {}  # patches that several tufts share, as an artist puts tufts together
        def patch(x, y):
            u, v = x / (52 * s), y / (52 * s); i, j = int(math.floor(u)), int(math.floor(v)); f, g = u - i, v - j; f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g); c = lambda a, b: big.setdefault((a, b), q.uniform(-1, 1))
            return (c(i, j) * (1 - f) + c(i + 1, j) * f) * (1 - g) + (c(i, j + 1) * (1 - f) + c(i + 1, j + 1) * f) * g
        roots.sort(key=lambda p: -(p[0] * tx + p[1] * ty) + q.uniform(-.5, .5) * along)  # the ends of a tuft lie over the roots of the next
        for X, Y in roots:
            n = 14; long = LONG * s * q.uniform(.7, 1.25); wide = WIDE * s * q.uniform(.75, 1.3); P = [(X, Y)]; ox, oy = tx, ty
            for _ in range(n):
                i, j = int(np.clip(P[-1][1], y0, y1 - 1)), int(np.clip(P[-1][0], x0, x1 - 1)); a, b = dx[i, j], dy[i, j]
                if a * ox + b * oy < 0: a, b = -a, -b
                ox, oy = ox * .6 + a * .4, oy * .6 + b * .4; m = math.hypot(ox, oy) or 1.; ox, oy = ox / m, oy / m; P.append((P[-1][0] + ox * long / n, P[-1][1] + oy * long / n))
            P = np.array(P); a0, b0 = np.floor(P.min(0) - wide - 2).astype(int); a1, b1 = np.ceil(P.max(0) + wide + 3).astype(int); a0, b0, a1, b1 = max(a0, x0), max(b0, y0), min(a1, x1), min(b1, y1)
            if a1 <= a0 or b1 <= b0: continue
            gx_, gy_ = np.meshgrid(np.arange(a0, a1) + .5, np.arange(b0, b1) + .5); best = np.full(gx_.shape, 1e9); T = np.zeros(gx_.shape)
            for i in range(n):  # the nearest point of the middle line
                (px, py), (ex, ey) = P[i], P[i + 1] - P[i]; f = np.clip(((gx_ - px) * ex + (gy_ - py) * ey) / max(ex * ex + ey * ey, 1e-6), 0, 1); d = np.hypot(gx_ - px - f * ex, gy_ - py - f * ey); near = d < best; best[near] = d[near]; T[near] = (i + f[near]) / n
            half = wide * np.minimum((T / .22) ** .5, 1) * np.clip((1 - T) / .8, 0, 1) ** .75; cover = np.clip(half - best + .5, 0, 1)
            if cover.max() <= 0: continue
            v = (t[int(np.clip(Y, y0, y1 - 1)) - y0, int(np.clip(X, x0, x1 - 1)) - x0] - lo) / (hi - lo); v = float(np.clip(.52 + (v - mid) * .75 + patch(X, Y) * .30 + q.uniform(-1, 1) * .07, 0, 1)); g = q.uniform(0, 1)
            z = (slice(b0, b1), slice(a0, a1)); under = R[z]; step = lambda a: (a > .62) * 1. + (a > .38) + (a > .16)
            line = cover * np.clip(1.9 * k - (half - best), 0, 1) * (T > .35) * (step(under) != step(v)) * np.clip((T - .35) * 5, 0, 1)
            R[z] = under * (1 - cover) + v * cover; G[z] = G[z] * (1 - cover) + g * cover; B[z] = B[z] * (1 - cover) + line; count += 1
    o = bpy.data.images.new('Tufts', w, h); o.colorspace_settings.name = 'Non-Color'; p = np.ones((h, w, 4), np.float32); p[..., 0], p[..., 1], p[..., 2] = R, G, B; p[..., :3] = np.round(np.clip(p[..., :3], 0, 1) * 25) / 25; o.pixels.foreach_set(p[::-1].ravel())  # few steps: a small file
    o.filepath_raw = os.path.join(folder, 'Tufts.png'); o.file_format = 'PNG'; o.save()
    print(f'## {name}: {count} tufts, {os.path.getsize(o.filepath_raw) // 1024} KB, tones {np.histogram(R, [0, .16, .38, .62, 1.01])[0] / R.size}')

# --- All other hides ------------------------------------------------------------------------------------------------------
# The first four coats above are of one kind: long hair of one color. Whatever has marks, short hair, feathers, scales or bare
# skin is painted whole: red says how bright each place is drawn, in steps (paintedHair in AnimeTexture.slang gives it the hue
# of the Color.jpg), so that stripes, eyes and scales keep sharp borders and what lies between them is flat. A half
# transparent picture says that it is one of these.

class Hide:
    """How a material is painted. Lengths are points of a picture 1024 wide.
    long, wide: of a tuft, 0: none; play: how much tufts differ from each other, in stops; fray: how far they fray the border of a shadow;
    flat: how much of the picture's own light and dark stays; step: between two tones, in stops; brush: the smallest shape;
    line, fine, least: how dark lines are drawn where the picture has them, how fine, and how clear they must be there;
    head: how large tufts are on heads; gain: lighter or darker as a whole; bare: places without hair; to: where hair points to; tile: the picture goes on at its other side;
    smooth: bare skin, with one border between light and shadow; even: how much of the difference between the views of the body
    (back and flank) is taken away, or their edge shows on one plain color; calm: what is no further than this from the middle tone, in
    stops, becomes it: a face keeps its eyes, brows and hair, but no patches, and only what is turned away from the light is dark"""
    def __init__(s, long=44., wide=7., play=.55, fray=.8, flat=.85, step=.55, brush=4., line=.7, fine=1.6, least=.30, head=.6, gain=.18, bare=(), to=None, tile=False, smooth=False, even=0., calm=0.):
        s.long, s.wide, s.play, s.fray, s.flat, s.step, s.brush, s.line, s.fine, s.least, s.head, s.gain, s.bare, s.to, s.tile, s.smooth, s.even, s.calm = long, wide, play, fray, flat, step, brush, line, fine, least, head, gain, bare, to, tile, smooth, even, calm

SHAGGY, SLEEK = dict(long=54., wide=8.5, play=.7, fray=1.), dict(long=26., wide=4.6, play=.30, fray=.35, flat=.7)
BARE = dict(long=0., fray=0.); NAKED = dict(BARE, smooth=True, step=.7); SCALY = dict(BARE, line=1.1, fine=.9, least=.12, brush=1.4, flat=.9); PLUMED = dict(BARE, line=1., fine=.9, least=.11, brush=1.6, flat=.95)
HIDES = {
    'Beasts_Bull': SLEEK, 'Beasts_Cow': SLEEK, 'Beasts_Horse': SLEEK, 'Beasts_Mule': SLEEK, 'Beasts_Pony': SLEEK, 'Beasts_Lamassu': SLEEK, 'Beasts_Sphinx': SLEEK, 'Beasts_Griffin': dict(SLEEK, line=.9, least=.2),
    'Beasts_Pig': dict(NAKED, even=.8, flat=.55, brush=7.), 'Beasts_Dog': dict(long=34., wide=6., play=.4), 'Beasts_Cat': dict(long=24., wide=4.6, play=.25), 'Beasts_Lynx': dict(long=26., wide=5., play=.3), 'Beasts_SabreCat': dict(long=30., wide=5.4, play=.4),
    'Beasts_Lion': dict(long=40., wide=6.5, play=.35), 'Beasts_Chimera': dict(long=40., wide=6.5, play=.35), 'Beasts_Manticore': dict(long=40., wide=6.5, play=.45), 'Beasts_Cerberus': dict(SLEEK, play=.35), 'Beasts_HellHound': dict(SLEEK, play=.2, fray=.15),
    'Beasts_Fox': {}, 'Beasts_FoxLight': {}, 'Beasts_Kitsune': {}, 'Beasts_KitsuneLight': {}, 'Beasts_Hare': dict(long=36., wide=6.), 'Beasts_HareLight': dict(long=36., wide=6.), 'Beasts_Jackalope': dict(long=36., wide=6.), 'Beasts_JackalopeLight': dict(long=36., wide=6.),
    'Beasts_Rat': dict(long=36., wide=6.), 'Beasts_Porcupine': SHAGGY, 'Beasts_Mammoth': dict(SHAGGY, long=70.), 'Beasts_Goat': dict(long=40., wide=6.5), 'Beasts_ChimeraGoat': dict(long=40., wide=6.5), 'Beasts_Stag': dict(long=34., wide=6., play=.4), 'Beasts_Peryton': dict(long=34., wide=6., play=.4),
    'Beasts_Sheep': dict(long=26., wide=9., play=.5, flat=.8), 'Beasts_Seal': dict(NAKED, flat=.8), 'Beasts_Elephant': dict(NAKED, even=.7, flat=.5, brush=7., least=.16), 'Beasts_Rhino': dict(NAKED, even=.7, flat=.6, brush=6., least=.16),
    'Beasts_Croc': SCALY, 'Beasts_Dragon': SCALY, 'Beasts_Drake': SCALY, 'Beasts_Hydra': SCALY, 'Beasts_Lizard': SCALY, 'Beasts_Toad': SCALY, 'Beasts_Tortoise': SCALY, 'Beasts_DragonWing': SCALY,
    'Creatures_Angler': dict(NAKED, step=.55), 'Creatures_Catfish': dict(NAKED, step=.55), 'Creatures_Crab': BARE, 'Creatures_Ray': dict(NAKED, flat=.8), 'Creatures_Whale': dict(NAKED, flat=.7, brush=5.), 'Creatures_FlyingHead': dict(NAKED, flat=.9, brush=5., step=.8, calm=1.1, line=.9, fine=1.6, least=.42), 'Creatures_Cockatrice': PLUMED,
    'Creatures_Crow': PLUMED, 'Creatures_Eagle': PLUMED, 'Creatures_EagleTwoHeaded': PLUMED, 'Creatures_Owl': PLUMED, 'Creatures_Phoenix': PLUMED,     'Creatures_Vulture': PLUMED,
    # Pictures that repeat, for many kinds, and what is cut out: manes and single feathers
    'FurShort': dict(line=0., long=130., wide=19., play=.6, flat=.5, tile=True, to=(0., 1.)), 'FurLong': dict(line=0., long=190., wide=24., play=.7, flat=.5, tile=True, to=(0., 1.)), 'Feathers': dict(PLUMED, line=1.2, fine=3., brush=5., tile=True), 'Scales': dict(SCALY, brush=3., fine=2., tile=True), 'Hide': dict(NAKED, line=.5, least=.2, tile=True), 'Chitin': dict(BARE, line=.3, fine=3., least=.12, brush=9., tile=True), 'Slime': dict(NAKED, line=.4, brush=5., tile=True),
    'Creatures_Wing': dict(BARE, brush=6., line=.9, fine=2.5, least=.2), 'Creatures_Fin': dict(BARE, brush=6., step=.6), 'Creatures_Rag': dict(BARE, brush=9., step=.6, line=0.),
    'Beasts_Fur': dict(long=230., wide=15., play=.8, flat=.5, to=(0., 1.), line=.0), 'Beasts_Feather': dict(BARE, brush=6., step=.4, line=.6, least=.15), 'Creatures_Feather': dict(BARE, brush=6., step=.4, line=.6, least=.15),
}

def shapes(L, r):
    """The picture as a painter lays it down: of eight sides of each place, the calmest ones say its tone, so that borders stay and grain goes."""
    a, b = soft(L, r * .55), soft(L * L, r * .55); s, W = 0., 0.; h, w = L.shape
    for i in range(8):
        dy, dx = int(round(math.sin(i * math.pi / 4) * r)), int(round(math.cos(i * math.pi / 4) * r)); y, x = np.clip(np.arange(h) + dy, 0, h - 1), np.clip(np.arange(w) + dx, 0, w - 1); m = a[y][:, x]; v = 1 / (np.maximum(b[y][:, x] - m * m, 0) + 4e-4) ** 3; s = s + m * v; W = W + v
    return s / W

def steps(a, step):
    """In steps with clean borders, a point wide."""
    f = a / step; whole = np.floor(f); gy, gx = np.gradient(f); return (whole + np.clip((f - whole - .5) / np.maximum(np.hypot(gx, gy), 1e-3) + .5, 0, 1)) * step

def save_small(path, R, G, A):
    """A picture of few colors with a palette, as small as it gets. (Blender writes four times as much.)"""
    import zlib, struct
    c = (R.astype(np.uint32) << 16) | (G.astype(np.uint32) << 8); known, at = np.unique(c, return_inverse=True); at = at.reshape(R.shape); h, w = R.shape; chunk = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
    assert len(known) <= 256, f'{path}: {len(known)} colors'
    lines = np.zeros((h, w + 1), np.uint8); lines[:, 1:] = at; pal = b''.join(bytes((v >> 16 & 255, v >> 8 & 255, 0)) for v in known.tolist())
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0)) + chunk(b'PLTE', pal) + chunk(b'tRNS', bytes([A] * len(known))) + chunk(b'IDAT', zlib.compress(lines.tobytes(), 9)) + chunk(b'IEND', b''))

def drawn(name, only=None):
    s = Hide(**HIDES[name]); folder = os.path.join(ASSETS, 'Materials', name); C = picture(glob_color(folder)); h, w = C.shape[:2]; k = w / 1024; q = np.random.RandomState(11)
    lum = np.where(C <= .04045, C / 12.92, ((C + .055) / 1.055) ** 2.4) @ np.array((.2126, .7152, .0722)); edge_ = int(s.long * 1.6 + 40) if s.tile else 0
    if s.tile: lum, C = (np.pad(a, [(edge_, edge_)] * 2 + [(0, 0)] * (a.ndim - 2), 'wrap') for a in (lum, C)); h, w = lum.shape
    W0, H0 = w - 2 * edge_, h - 2 * edge_; L = np.log2(np.maximum(lum, .002)); G = np.full((h, w), .5)
    places = parts(folder, w, h); names = part_names(folder); T = np.zeros((h, w)); P = shapes(shapes(L, s.brush * k), s.brush * k * .7)
    fine = soft(L, 1 * k); gy, gx = np.gradient(fine); r = 6 * k; xx, yy, xy = soft(gx * gx, r), soft(gy * gy, r), soft(gx * gy, r); A = .5 * np.arctan2(2 * xy, xx - yy) + math.pi / 2; dx, dy = np.cos(A), np.sin(A)
    sure = np.hypot(xx - yy, 2 * xy) / (xx + yy + 2e-4); root = soft(P, 2.5 * k); middle = np.median(P[P > -7.]); count = 0; lines = soft(L, s.fine * k) - soft(L, s.fine * 2.6 * k)
    for (x0, y0, x1, y1, to, size), part in zip(places, names):
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, w), min(y1, h); z = (slice(y0, y1), slice(x0, x1)); seen = P[z] > -7.; mid = np.median(P[z][seen]) if seen.any() else 0.; head = part.startswith('head'); to = s.to or to
        tone = lambda a: mid + np.sign(a - mid) * np.maximum(np.abs(a - mid) - s.calm, 0) * s.flat
        T[z] = steps(tone(P[z]) - mid, s.step) + mid + (middle - mid) * s.even
        if s.long and not part.startswith(s.bare):
            m = (s.head / .6 * .6 if head else .75 if part.startswith(('fore', 'hind', 'elbow', 'tail')) else 1.) * k; along, across = s.long * .38 * m, s.wide * 1.18 * m; spread = s.long * .9 * m
            if s.tile: along, across, spread = H0 / round(H0 / along), W0 / round(W0 / across), W0 / round(W0 / spread)
            tx, ty = np.array(to) / np.hypot(*to); big = {}
            def patch(x, y):  # tufts are put together, as an artist does
                u, v = x / spread, y / spread; i, j = int(math.floor(u)), int(math.floor(v)); f, g = u - i, v - j; f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g); n = round(W0 / spread) if s.tile else 1 << 30; c = lambda a, b: big.setdefault((a % n, b % n), q.uniform(-1, 1))
                return (c(i, j) * (1 - f) + c(i + 1, j) * f) * (1 - g) + (c(i, j + 1) * (1 - f) + c(i + 1, j + 1) * f) * g
            def root_at(x, y): X, Y = x + q.uniform(-.5, .5) * across * 1.3, y + q.uniform(-.5, .5) * along; return X, Y, X * tx + Y * ty + q.uniform(-.5, .5) * along, s.play * (patch(X, Y) + q.uniform(-.25, .25)), q.uniform(0, 1), s.long * m * q.uniform(.7, 1.25), s.wide * m * q.uniform(.75, 1.3)
            if s.tile:
                roots = [root_at(edge_ + (i + .5) * across, edge_ + (j + .5) * along) for j in range(round(H0 / along)) for i in range(round(W0 / across))]
                roots = [(X + a * W0, Y + b * H0, z_ + a * W0 * tx + b * H0 * ty, *more) for X, Y, z_, *more in roots for a in (-1, 0, 1) for b in (-1, 0, 1) if -edge_ < X + a * W0 < w and -edge_ < Y + b * H0 < h]
            else: roots = [root_at(x, y) for y in np.arange(y0 - along, y1 + along, along) for x in np.arange(x0 - across, x1 + across, across)]
            for X, Y, _, own, g, long, wide in sorted(roots, key=lambda p: -p[2]):
                ry, rx = int(np.clip(Y, y0, y1 - 1)), int(np.clip(X, x0, x1 - 1))
                if P[ry, rx] < -7.5: continue  # beside the animal
                n = 9; W = [(X, Y)]; ox, oy = tx, ty
                for _ in range(n):
                    i, j = int(np.clip(W[-1][1], y0, y1 - 1)), int(np.clip(W[-1][0], x0, x1 - 1)); a, b, f = dx[i, j], dy[i, j], .5 * sure[i, j]
                    if a * ox + b * oy < 0: a, b = -a, -b
                    ox, oy = ox * (1 - f) + a * f, oy * (1 - f) + b * f; l = math.hypot(ox, oy) or 1.; ox, oy = ox / l, oy / l; W.append((W[-1][0] + ox * long / n, W[-1][1] + oy * long / n))
                W = np.array(W); a0, b0 = np.floor(W.min(0) - wide - 2).astype(int); a1, b1 = np.ceil(W.max(0) + wide + 3).astype(int); a0, b0, a1, b1 = max(a0, x0), max(b0, y0), min(a1, x1), min(b1, y1)
                if a1 <= a0 or b1 <= b0: continue
                gx_, gy_ = np.meshgrid(np.arange(a0, a1) + .5, np.arange(b0, b1) + .5); best = np.full(gx_.shape, 1e9); O = np.zeros(gx_.shape)
                for i in range(n):
                    (px, py), (ex, ey) = W[i], W[i + 1] - W[i]; f = np.clip(((gx_ - px) * ex + (gy_ - py) * ey) / max(ex * ex + ey * ey, 1e-6), 0, 1); d = np.hypot(gx_ - px - f * ex, gy_ - py - f * ey); near = d < best; best[near] = d[near]; O[near] = (i + f[near]) / n
                half = wide * np.minimum((O / .22) ** .5, 1) * np.clip((1 - O) / .8, 0, 1) ** .75; cover = np.clip(half - best + .5, 0, 1)
                if cover.max() <= 0: continue
                v = round((tone(root[ry, rx]) - mid + own) / s.step) * s.step + mid; y = (slice(b0, b1), slice(a0, a1)); under = T[y]
                edge = cover * np.clip(1.6 * k - (half - best), 0, 1) * np.clip((O - .35) * 5, 0, 1) * (np.abs(under - v) > s.step * .5) * .45  # a line along its point, where the tone changes
                T[y] = under * (1 - cover) + v * cover - edge; G[y] = G[y] * (1 - cover) + g * cover; count += 1
        # Lines where the picture has clear ones: eyes, nostrils, folds, the borders of scales
        ink = np.clip((-lines[z] - s.least * (1.6 if s.long else 1.)) / .12, 0, 1); T[z] -= ink * s.line
    if s.tile: T, G = (a[edge_:edge_ + H0, edge_:edge_ + W0] for a in (T, G))
    T[T == 0] = np.median(T[T != 0]); R = np.clip(np.round((T + s.gain + 7.5) * 8) * 4, 0, 255); R = np.where(R < 96, np.round(R / 12) * 12, R); G = np.round((.5 + (G - .5) * s.fray) * 4) / 4 * 255
    file = os.path.join(folder, 'Tufts.png'); save_small(file, R.astype(np.uint8), G.astype(np.uint8), 32 if s.calm else 64 if s.smooth else 128); print(f'## {name}: {count} tufts, {os.path.getsize(file) // 1024} KB, {R.min():.0f} to {R.max():.0f}')

def glob_color(folder): return next(p for p in (os.path.join(folder, 'Color' + e) for e in ('.jpg', '.png')) if os.path.exists(p))
def part_names(folder):
    f = os.path.join(folder, 'atlas.json'); places = json.load(open(f)).get('places') if os.path.exists(f) else None; return list(places) if isinstance(places, dict) else ['']

FIRST = ('Beasts_Ape', 'Beasts_Bear', 'Beasts_Boar', 'Beasts_Wolf')
if __name__ == '__main__':
    reset()
    for a in ARGS: tufts(a) if a in FIRST else drawn(a)
