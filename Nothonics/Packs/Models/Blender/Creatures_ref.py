"""Working from a sheet of views: one picture of a creature seen from six sides on white (upper row: top, front, back; lower row: bottom, left, right).

    V = views('catfish')                              # {'left': View …}: its colors, where the creature is, where it was in the sheet
    F = frames(V, {'left': ((0, -1, 0), (0, 0, 1), 1.78, (0, -.11, .5))})   # which way is right and up in each view, how long that is, what is in its middle
    F['left'].outline(24)                             # the upper and lower edge along the view, in meters
    colors, sure = project(F, points, normals)        # what the sheet shows at places on a model

As a program it makes pictures:
    bl.sh Creatures_ref.py cut catfish out.png                    the views as they were found, with a grid of 10 cm … if the frames are known
    bl.sh Creatures_ref.py compare Catfish out.png [n=1,2,3]      each version in the views of the sheet, beside the sheet

The sheets are looked for in the folder that the environment variable SHEETS names, else in Sheets/ beside this file.
A creature's script says how its views lie: SHEET = {...} as for frames(), and this file reads it from there (KINDS below).
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import glob, tempfile, importlib, kit
SHEETS = os.environ.get('SHEETS') or os.path.join(HERE, 'Sheets')
ORDER = (('top', 'front', 'back'), ('bottom', 'left', 'right'))
# kind of model: (its sheet, the script that has SHEET)
KINDS = {'Catfish': ('catfish', 'Creatures_catfish'), 'Angler': ('angler', 'Creatures_angler'), 'Crab': ('crab', 'Creatures_crab'), 'Cockatrice': ('cockatrice', 'Creatures_cockatrice'), 'ClothSpirit': ('clothspirit', 'Creatures_cloth')}

def picture(path):
    """The colors of a picture file, the top row first: h x w x 3, as they are stored (sRGB)."""
    im = bpy.data.images.load(path); w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(h, w, 4)[::-1, :, :3].astype(float)
def save(path, a, quality=90):
    """Writes h x w x 3 or 4 as a .png or .jpg, the top row first."""
    a = np.clip(np.asarray(a, np.float32), 0, 1); h, w = a.shape[:2]; px = np.ones((h, w, 4), np.float32); px[..., :a.shape[2]] = a[::-1]; im = bpy.data.images.new('out', w, h, alpha=a.shape[2] == 4); im.pixels.foreach_set(px.ravel())
    im.filepath_raw = os.path.abspath(path); im.file_format = 'JPEG' if path.lower().endswith('.jpg') else 'PNG'; im.save(quality=quality); bpy.data.images.remove(im)
def flood(free, seeds):
    """Which of the free places can be reached from the seeds, going up, down, left and right."""
    h, w = free.shape; f = free.ravel(); got = np.zeros(h * w, bool); cur = np.flatnonzero(seeds.ravel() & f); got[cur] = True
    while len(cur):
        nb = np.concatenate([cur - w, cur + w, cur[cur % w > 0] - 1, cur[cur % w < w - 1] + 1]); nb = nb[(nb >= 0) & (nb < h * w)]; nb = np.unique(nb[f[nb] & ~got[nb]]); got[nb] = True; cur = nb
    return got.reshape(h, w)
def grow(m, r=1):
    """Wider by r pixels all around (r < 0: narrower)."""
    for _ in range(abs(r)):
        p = np.pad(m, 1, constant_values=r < 0); q = [p[1:-1, 1:-1], p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:], p[:-2, :-2], p[:-2, 2:], p[2:, :-2], p[2:, 2:]]; m = np.any(q, 0) if r > 0 else np.all(q, 0)
    return m
def blur(a, r):
    """Soft over r pixels, three times a box."""
    a = np.asarray(a, float)
    for _ in range(3):
        for ax in (0, 1): c = np.cumsum(np.concatenate([np.repeat(np.take(a, [0], ax), r + 1, ax), a, np.repeat(np.take(a, [-1], ax), r, ax)], ax), ax); n = a.shape[ax]; a = (np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), ax) - np.take(c, np.arange(n), ax)) / (2 * r + 1)
    return a

class View:
    """One view of the sheet: rgb, solid (where the creature is, without thin lines), ink (all that is not paper), box (x0, y0, x1, y1 in the sheet)."""
    def __init__(s, name, rgb, solid, ink, box): s.name = name; s.rgb = rgb; s.solid = solid; s.ink = ink; s.box = box; s.h, s.w = solid.shape
def views(sheet, thin=1, lines=None):
    """Cuts a sheet into its six views. thin: lines of up to twice this many pixels are no part of the creature (the lines that measure it).
    lines: plain grey lighter than this is paper too, where thick grey lines join the views."""
    f = next(p for e in ('.webp', '.png', '.jpg') for p in [os.path.join(SHEETS, sheet + e)] if os.path.exists(p)); a = picture(f); h, w = a.shape[:2]
    paper = (a.min(2) > (lines or .92)) & (a.max(2) - a.min(2) < (.05 if not lines else .03)); edge = np.zeros((h, w), bool); edge[0] = edge[-1] = edge[:, 0] = edge[:, -1] = True; ink = ~flood(paper, edge); solid = grow(grow(ink, -thin), thin) & ink
    left = solid.copy(); found = []
    while left.any():
        i = np.flatnonzero(left.ravel())[0]; seed = np.zeros((h, w), bool); seed.ravel()[i] = True; one = flood(left, seed); left &= ~one; ys, xs = np.nonzero(one)
        if len(ys) > 2500: found.append((one, (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1), xs.mean(), ys.mean()))
    found = sorted(found, key=lambda q: -q[0].sum())[:6]; assert len(found) == 6, 'found %d views in %s: %s' % (len(found), sheet, [q[1] for q in found]); mid = np.mean([q[3] for q in found]); out = {}
    for row, up in zip(ORDER, (True, False)):
        for name, (one, box, _, _) in zip(row, sorted([q for q in found if (q[3] < mid) == up], key=lambda q: q[2])):
            x0, y0, x1, y1 = [int(v) for v in box]; pad = 6; x0, y0, x1, y1 = max(x0 - pad, 0), max(y0 - pad, 0), min(x1 + pad, w), min(y1 + pad, h); m = one[y0:y1, x0:x1]; near = flood(ink[y0:y1, x0:x1], m)  # thin things that hang on it: whiskers, feelers
            out[name] = View(name, a[y0:y1, x0:x1], m, near & ~(grow(m, 2) ^ m if False else np.zeros_like(m)), (x0, y0, x1, y1))
    return out

class Frame:
    """How one view lies on the model: right and up are directions of the model, scale is pixels for a meter, and `at` is the place of the model in the middle of the view's solid part."""
    def __init__(s, view, right, up, long, at, fit='w'):
        s.v = view; s.r = np.asarray(right, float); s.u = np.asarray(up, float); s.to = np.cross(s.r, s.u); ys, xs = np.nonzero(view.solid); s.x0, s.x1, s.y0, s.y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
        s.scale = ((s.x1 - s.x0) if fit == 'w' else (s.y1 - s.y0)) / long; s.cx = (s.x0 + s.x1) / 2; s.cy = (s.y0 + s.y1) / 2; s.at = np.asarray(at, float); s.keep = np.ones(view.solid.shape); s.cores = {}
    def pixels(s, P):
        """Where places of the model are in the view: x, y."""
        d = np.asarray(P, float) - s.at; return s.cx + (d @ s.r) * s.scale, s.cy - (d @ s.u) * s.scale
    def place(s, x, y, deep=0.):
        """The place of the model at a pixel of the view."""
        return s.at + np.multiply.outer((np.asarray(x, float) - s.cx) / s.scale, s.r) + np.multiply.outer(-(np.asarray(y, float) - s.cy) / s.scale, s.u) + s.to * deep
    def sample(s, P, what=None, core=0):
        """The colors of the view at places of the model, between the pixels; and how much of it is the creature there. core: … and not within so many pixels of its edge, where paper shines through."""
        x, y = s.pixels(P); a = s.v.rgb if what is None else what; h, w = a.shape[:2]; x = np.clip(x - .5, 0, w - 1.001); y = np.clip(y - .5, 0, h - 1.001); i, j = x.astype(int), y.astype(int); fx, fy = (x - i), (y - j)
        def at(b): b = b if b.ndim == 3 else b[..., None].astype(float); return (b[j, i] * ((1 - fx) * (1 - fy))[:, None] + b[j, i + 1] * (fx * (1 - fy))[:, None] + b[j + 1, i] * ((1 - fx) * fy)[:, None] + b[j + 1, i + 1] * (fx * fy)[:, None])
        if core and core not in s.cores: s.cores[core] = grow(s.v.solid, -core)
        return at(a), at(s.cores[core] if core else s.v.solid)[:, 0]
    def blot(s, poly):
        """What the view shows within these places of the model is not to be laid on a body: a fin in front of it, a mouth with teeth."""
        x, y = s.pixels(np.asarray(poly, float)); X, Y = np.meshgrid(np.arange(s.v.w) + .5, np.arange(s.v.h) + .5); inside = np.zeros(X.shape, bool)
        for i in range(len(x)): x0, y0, x1, y1 = x[i - 1], y[i - 1], x[i], y[i]; c = ((y0 > Y) != (y1 > Y)) & (X < x0 + (Y - y0) * (x1 - x0) / (y1 - y0 + 1e-12)); inside ^= c
        s.keep[grow(inside, 2)] = 0; return s
    def outline(s, n=None, across=False, mask=None):
        """Along the view from left to right: the place along `right`, and the upper and lower edge along `up`, in meters. across: from top to bottom, the left and right edge."""
        m = s.v.solid if mask is None else mask; m = m.T if across else m; cols = np.flatnonzero(m.any(0)); top = np.array([np.flatnonzero(m[:, c])[0] for c in cols]); bot = np.array([np.flatnonzero(m[:, c])[-1] + 1 for c in cols])
        if across: t = s.at @ s.u - (cols + .5 - s.cy) / s.scale; a = s.at @ s.r + (top - s.cx) / s.scale; b = s.at @ s.r + (bot - s.cx) / s.scale
        else: t = s.at @ s.r + (cols + .5 - s.cx) / s.scale; a = s.at @ s.u - (top - s.cy) / s.scale; b = s.at @ s.u - (bot - s.cy) / s.scale
        if n: k = np.linspace(0, len(cols) - 1, n).round().astype(int); t, a, b = t[k], a[k], b[k]
        return t, a, b
def frames(V, how):
    """how: {'left': (right, up, how long the solid part is along right in meters, the place in its middle[, 'h': the length is its height])}"""
    return {k: Frame(V[k], *q) for k, q in how.items()}

def project(F, P, N, sharp=3., only=None, hidden=None):
    """What the sheet shows at places P of a model with the normals N: colors (sRGB as stored), and how sure (0: no view sees it).
    Each view counts the more the straighter it looks at the place. hidden(view name, P) -> True where something else of the model is in front."""
    P = np.asarray(P, float); N = np.asarray(N, float); C = np.zeros((len(P), 3)); W = np.zeros(len(P))
    for k, f in F.items():
        if only and k not in only: continue
        w = np.clip(N @ f.to, 0, 1) ** sharp; m = w > 1e-3
        if not m.any(): continue
        c, a = f.sample(P[m], core=2); w[m] *= np.clip(a * 2 - 1, 0, 1) ** 2 * (f.sample(P[m], f.keep)[0][:, 0] > .5)  # not at the very edge, where paper shines through
        if hidden is not None: w[m] *= ~hidden(k, P[m])
        C[m] += c * w[m, None]; W += np.where(m, w, 0)
    return C / np.maximum(W, 1e-9)[:, None], W
def linear(c): c = np.asarray(c, float); return np.where(c < .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
def stored(c): c = np.clip(np.asarray(c, float), 0, None); return np.where(c < .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)

# ---------------------------------------------------------------- a body from its outlines
def soft(x, v, at):
    """Values between stations (x rising), softly and without swinging over."""
    x = np.asarray(x, float); v = np.asarray(v, float); h = np.diff(x); d = np.diff(v) / h; m = np.zeros(len(x)); m[0], m[-1] = d[0], d[-1]
    for i in range(1, len(x) - 1):
        if d[i - 1] * d[i] > 0: a, b = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]; m[i] = (a + b) / (a / d[i - 1] + b / d[i])
    at = np.clip(at, x[0], x[-1]); i = np.clip(np.searchsorted(x, at, 'right') - 1, 0, len(h) - 1); s = (at - x[i]) / h[i]
    return (2 * s ** 3 - 3 * s * s + 1) * v[i] + (s ** 3 - 2 * s * s + s) * h[i] * m[i] + (3 * s * s - 2 * s ** 3) * v[i + 1] + (s ** 3 - s * s) * h[i] * m[i + 1]
def line(P, a):
    """Places along a line of points, a from 0 to 1 by the count of its points."""
    P = np.asarray(P, float); x = np.clip(np.asarray(a, float), 0, 1) * (len(P) - 1); i = np.minimum(x.astype(int), len(P) - 2); f = (x - i)[..., None]; return P[i] * (1 - f) + P[i + 1] * f
class Loft:
    """A body along y, as its side and top views show it: at the stations y its upper edge, its lower edge and half its width.
    n: how boxy its section is (2: an ellipse). low: where between the lower and the upper edge it is widest. One number or one for each station.
    Angles around it: 0 on the back, +-pi under the belly, positive on the side of +x."""
    def __init__(s, y, top, bot, half, n=2.2, low=.5): s.y = np.asarray(y, float); s.top, s.bot, s.half = [np.asarray(q, float) for q in (top, bot, half)]; s.n = np.broadcast_to(np.asarray(n, float), s.y.shape); s.low = np.broadcast_to(np.asarray(low, float), s.y.shape)
    def at(s, y): t, b = soft(s.y, s.top, y), soft(s.y, s.bot, y); zc = b + (t - b) * soft(s.y, s.low, y); return soft(s.y, s.half, y), zc, t - zc, zc - b, soft(s.y, s.n, y)
    def d(s, p):
        """About how far outside (inside: below 0)."""
        y = p[..., 1]; w, zc, hu, hl, n = s.at(y); dz = p[..., 2] - zc; h = np.where(dz > 0, hu, hl); a = ((np.abs(p[..., 0]) / w) ** n + (np.abs(dz) / h) ** n) ** (1 / n); d = (a - 1) * np.minimum(w, h); out = np.maximum(s.y[0] - y, y - s.y[-1]); return np.where(out > 0, np.hypot(np.maximum(d, 0), out) + np.minimum(d, 0) * (out < 1e-9), d)
    def angle(s, p):
        w, zc, hu, hl, n = s.at(p[..., 1]); dz = p[..., 2] - zc; h = np.where(dz > 0, hu, hl); x = p[..., 0]; return np.arctan2(np.sign(x) * (np.abs(x) / w) ** (n / 2), np.sign(dz) * (np.abs(dz) / h) ** (n / 2))
    def surf(s, y, a):
        """The place on its skin at y and the angle a, and which way the skin looks there."""
        y = np.asarray(y, float); a = np.asarray(a, float); w, zc, hu, hl, n = s.at(y); c, sn = np.cos(a), np.sin(a); h = np.where(c > 0, hu, hl); e = 2 / n
        P = np.stack([w * np.sign(sn) * np.abs(sn) ** e, y, zc + h * np.sign(c) * np.abs(c) ** e], -1); N = np.stack([np.sign(sn) * np.abs(sn) ** (2 - e) / w, np.zeros_like(y), np.sign(c) * np.abs(c) ** (2 - e) / h], -1); return P, N / np.maximum(np.linalg.norm(N, axis=-1, keepdims=True), 1e-9)
    def lo(s): return np.array([-s.half.max(), s.y[0], s.bot.min()])
    def hi(s): return np.array([s.half.max(), s.y[-1], s.top.max()])

# ---------------------------------------------------------------- a picture of a kind's own
class Atlas:
    """One picture for all versions of a kind: charts side by side in 0 to 1. A chart is filled from the sheet and belongs to one tint (coat, light …), or to none: then it keeps the sheet's colors, for materials named without @.
    The usual color of that tint in the sheet is taken out of its charts, so that the game's color times the picture gives the creature again, and another color another one.

        A = Atlas('Creatures_Catfish', 1024, 512); A.chart('back', (0, .4, 1, 1), 'coat', f)     # f(a, b) -> colors of the sheet (as stored), how sure; a to the right, b upwards, 0 to 1
        A.uv('back', a, b)                                                                        # texture coordinates for the model
        A.bake()                                                                                  # writes Assets/Materials/Creatures_Catfish
    """
    def __init__(s, name, w=1024, h=512, pad=3): s.name = name; s.w = w; s.h = h; s.pad = pad; s.charts = {}
    def chart(s, key, box, tint, f=None, rough=.6): s.charts[key] = dict(box=box, tint=tint, f=f, rough=rough); return s
    def uv(s, key, a, b):
        u0, v0, u1, v1 = s.charts[key]['box']; pu, pv = s.pad / s.w, s.pad / s.h; return np.stack([u0 + pu + np.clip(a, 0, 1) * (u1 - u0 - 2 * pu), v0 + pv + np.clip(b, 0, 1) * (v1 - v0 - 2 * pv)], -1)
    def folder(s): return os.path.join(ASSETS, 'Materials', s.name)
    def tints(s):
        """The colors that the sheet has for each tint, as #rrggbb: what the game would have to say to get the sheet."""
        f = os.path.join(s.folder(), 'material.json'); return json.load(open(f)).get('sheet', {}) if os.path.exists(f) else {}
    def bake(s, bump=.6, most=.88, quality=90):
        w, h = s.w, s.h; lin = np.zeros((h, w, 3)); sure = np.zeros((h, w)); zone = np.full((h, w), -1); rough = np.full((h, w), .6); names = sorted({c['tint'] for c in s.charts.values() if c['tint']}); boxes = []  # a chart without a tint keeps the sheet's own colors
        for key, c in s.charts.items():
            u0, v0, u1, v1 = c['box']; x0, x1 = int(round(u0 * w)), int(round(u1 * w)); y0, y1 = int(round((1 - v1) * h)), int(round((1 - v0) * h)); nx, ny = x1 - x0, y1 - y0; boxes.append((x0, x1, y0, y1))
            a = (np.arange(nx) + .5 - s.pad) / (nx - 2 * s.pad); b = 1 - (np.arange(ny) + .5 - s.pad) / (ny - 2 * s.pad); A_, B_ = np.meshgrid(a, b); inside = (A_ >= 0) & (A_ <= 1) & (B_ >= 0) & (B_ <= 1)
            col, sr = c['f'](np.clip(A_.ravel(), 0, 1), np.clip(B_.ravel(), 0, 1)); lin[y0:y1, x0:x1] = linear(col).reshape(ny, nx, 3); sure[y0:y1, x0:x1] = np.reshape(sr, (ny, nx)) * inside; zone[y0:y1, x0:x1] = names.index(c['tint']) if c['tint'] else -2; rough[y0:y1, x0:x1] = c['rough']
        ref = {}
        for i, n in enumerate(names):
            m = (zone == i) & (sure > .5); r = np.percentile(lin[m], most * 100, axis=0); ref[n] = r; lin[zone == i] = lin[zone == i] / r
        for (x0, x1, y0, y1) in boxes:  # where no view was sure: as its surroundings in the same chart
            c = lin[y0:y1, x0:x1]; k = np.clip(sure[y0:y1, x0:x1], 0, 1); out = c * k[..., None]; got = k.copy()
            for r in (1, 2, 4, 8, 16, 32, 64):
                if got.min() > .999: break
                bw = blur(k, r); bc = blur(c * k[..., None], r) / np.maximum(bw, 1e-6)[..., None]; t = np.clip(bw * 4, 0, 1) * (1 - got); out += bc * t[..., None]; got += t
            lin[y0:y1, x0:x1] = out / np.maximum(got, 1e-6)[..., None] if got.min() > 0 else np.where(got[..., None] > 0, out / np.maximum(got, 1e-6)[..., None], np.median(c[k > .5], 0) if (k > .5).any() else .5)
        lin = np.clip(lin, 0, 1); pale = stored(lin); f = s.folder(); os.makedirs(f, exist_ok=True); save(os.path.join(f, 'Color.jpg'), pale, quality)
        g = pale.mean(2); hgt = (g - blur(g, 5)) * 9 * bump; gy, gx = np.gradient(hgt); n = np.stack([-gx, gy, np.ones_like(gx)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); save(os.path.join(f, 'Normal.jpg'), n * .5 + .5, 86)
        save(os.path.join(f, 'ORM.jpg'), np.stack([np.ones((h, w)), np.clip(rough - .25 * (g - blur(g, 5)), .05, 1), np.zeros((h, w))], -1), 80)
        hexes = {n: '#%02x%02x%02x' % tuple(int(round(float(q) * 255)) for q in stored(np.clip(r, 0, 1))) for n, r in ref.items()}; json.dump({'meters': 1, 'tintable': True, 'sheet': hexes}, open(os.path.join(f, 'material.json'), 'w'), indent=1)
        print('##', s.name, 'picture', w, 'x', h, ', '.join('%s %d KB' % (q, os.path.getsize(os.path.join(f, q)) // 1024) for q in ('Color.jpg', 'Normal.jpg', 'ORM.jpg')), hexes, flush=True); return hexes
def lay_uv(o, f, only):
    """Gives the corners of faces whose material's name begins with `only` their place in the kind's picture: f(material name, places, which face) -> uv."""
    me = o.data; l = me.uv_layers.get('UVMap') or me.uv_layers.new(name='UVMap'); nL = len(me.loops); lv = np.empty(nL, np.int64); me.loops.foreach_get('vertex_index', lv); nP = len(me.polygons); tot = np.empty(nP, np.int64); me.polygons.foreach_get('loop_total', tot); mi = np.empty(nP, np.int64); me.polygons.foreach_get('material_index', mi)
    face = np.repeat(np.arange(nP), tot); lm = mi[face]; uv = np.empty(nL * 2, np.float32); l.data.foreach_get('uv', uv); uv = uv.reshape(-1, 2); c = co(o)[lv]
    for i, m in enumerate(me.materials):
        k = lm == i
        if m and m.name.startswith(only) and k.any(): uv[k] = f(m.name, c[k], face[k])
    l.data.foreach_set('uv', uv.ravel())
def fan(H, root, edge, thick, skin, uv, C=1., m=4, rim=.15, at=None, ridge=.0, sides=(1, -1)):
    """A fin: from a line of points on the body to the points of its rim, one ray for each pair. Thick at the body, thin at the rim, with both its sides.
    uv(a, b): where it is in the kind's picture, a along the body, b outwards. ridge: how much thicker every other ray is."""
    R = np.asarray(root, float); E = np.asarray(edge, float); n = len(R); t = np.linspace(0, 1, m + 1); P = R[:, None] + (E - R)[:, None] * t[None, :, None]; nn = np.cross(R[-1] - R[0], E.mean(0) - R.mean(0)); nn /= np.linalg.norm(nn)
    th = thick * ((1 - t) * (1 - rim) + rim) * np.where(t > .999, .25, 1.); th = th[None, :] * (1 + ridge * (np.arange(n) % 2 == 0))[:, None] * np.where((np.arange(n) == 0) | (np.arange(n) == n - 1), .5, 1.)[:, None]
    a = np.repeat(np.linspace(0, 1, n), m + 1); b = np.tile(t, n); U = uv(a, b); F = [(i * (m + 1) + j, (i + 1) * (m + 1) + j, (i + 1) * (m + 1) + j + 1, i * (m + 1) + j + 1) for i in range(n - 1) for j in range(m)]; C = np.broadcast_to(np.asarray(C, float), (n * (m + 1),) + np.shape(C)[1:]) if np.ndim(C) else C
    for sd in sides:  # one side alone: for another picture on the other
        V = (P + nn * (sd * th / 2)[..., None]).reshape(-1, 3); q = F[0]; up = np.cross(V[q[1]] - V[q[0]], V[q[3]] - V[q[0]]) @ nn * sd > 0; H.put(V, F if up else [f[::-1] for f in F], U, C, skin, P.reshape(-1, 3) if at is None else at)

def _rings(P, R, wide, up):
    P = np.asarray(P, float); n = len(P); each = lambda q: np.interp(np.linspace(0, 1, n), np.linspace(0, 1, np.size(q)), np.ravel(q)) if np.size(q) > 1 else np.full(n, float(np.ravel(q)[0])); T = np.gradient(P, axis=0); T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); u = np.asarray(up, float); U = []; W = []
    for i in range(n): u = u - T[i] * (u @ T[i]); u = u / max(np.linalg.norm(u), 1e-9); U.append(u); W.append(np.cross(T[i], u))
    return P, n, each(R), each(wide), np.array(U), np.array(W), run / max(run[-1], 1e-9)
def pipe(H, P, R, sides, skin, uv, C=1., wide=1., up=(0, 0, 1), caps=(True, True), at=None):
    """A tube along P whose picture goes once around it without a break: uv(along, around), both 0 to 1 -> texture coordinates. Its seam lies opposite `up`.
    R: radii along `up`; wide: how many times wider it is across. C: one shade, or one for each point of P."""
    P, n, R, wide, U, W, run = _rings(P, R, wide, up); a = math.pi + np.arange(sides + 1) / sides * math.tau; m = sides + 1; V = np.concatenate([P[i] + np.outer(np.cos(a) * R[i], U[i]) + np.outer(np.sin(a) * R[i] * wide[i], W[i]) for i in range(n)])
    F = [(i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j) for i in range(n - 1) for j in range(sides)]; q = F[len(F) // 2]; mid = V[list(q)].mean(0); out = np.cross(V[q[1]] - V[q[0]], V[q[3]] - V[q[0]]) @ (mid - P[min(len(F) // 2 // sides, n - 1)]) > 0; F = F if out else [f[::-1] for f in F]
    al = np.repeat(run, m); ar = np.tile(np.arange(m) / sides, n); C = np.repeat(np.broadcast_to(np.asarray(C, float), (n,)), m) if np.ndim(C) else C
    for end, i in ((0, 0), (1, n - 1)):
        if not caps[end]: continue
        k = len(V); V = np.concatenate([V, P[i][None]]); al = np.append(al, .07 if end == 0 else .93); ar = np.append(ar, .5)  # the middle of a cap lies a little further in along the picture, so that the cap is no smear
        C = np.append(C, C[i * m]) if np.ndim(C) else C; F +=[((i * m + j + 1, i * m + j, k) if (end == 0) == out else (i * m + j, i * m + j + 1, k)) for j in range(sides)]
    H.put(V, F, uv(al, ar), C, skin, at)
def shell(H, P, R, skin, uv, side=1, C=1., wide=1., up=(0, 0, 1), cols=5, at=None):
    """Half of a tube along P, the half on the side of `up` (side -1: the other): for things with another picture above than below. uv(along 0 to 1, across -1 to 1)."""
    P, n, R, wide, U, W, run = _rings(P, R, wide, up); a = np.linspace(-math.pi / 2, math.pi / 2, cols); V = np.concatenate([P[i] + np.outer(np.cos(a) * R[i] * side, U[i]) + np.outer(np.sin(a) * R[i] * wide[i], W[i]) for i in range(n)])
    F = [(i * cols + j, i * cols + j + 1, (i + 1) * cols + j + 1, (i + 1) * cols + j) for i in range(n - 1) for j in range(cols - 1)]; q = F[len(F) // 2]; out = np.cross(V[q[1]] - V[q[0]], V[q[3]] - V[q[0]]) @ (U[n // 2] * side) > 0
    H.put(V, F if out else [f[::-1] for f in F], uv(np.repeat(run, cols), np.tile(np.sin(a), n)), np.repeat(np.broadcast_to(np.asarray(C, float), (n,)), cols) if np.ndim(C) else C, skin, at)

# ---------------------------------------------------------------- pictures
def lay(tiles, cols, gap=4, back=.5):
    """Pictures side by side, each row as high as its highest."""
    rows = [tiles[i:i + cols] for i in range(0, len(tiles), cols)]; W = max(sum(t.shape[1] + gap for t in r) for r in rows); H = sum(max(t.shape[0] for t in r) + gap for r in rows); out = np.full((H, W, 3), back); y = 0
    for r in rows:
        x = 0
        for t in r: out[y:y + t.shape[0], x:x + t.shape[1]] = t[..., :3]; x += t.shape[1] + gap
        y += max(t.shape[0] for t in r) + gap
    return out
def gridded(f, k=1, step=.1):
    """A view with lines every 10 cm of the model (darker at 0 and every half meter), k times larger."""
    v = f.v; a = np.repeat(np.repeat(np.where(v.ink[..., None], v.rgb, 1.), k, 0), k, 1); h, w = a.shape[:2]; P = f.place((np.arange(w) + .5) / k, np.zeros(w)); t = P @ f.r; P = f.place(np.zeros(h), (np.arange(h) + .5) / k); u = P @ f.u
    for arr, ax in ((t, 1), (u, 0)):
        i = np.floor(arr / step); cut = np.flatnonzero(np.diff(i) != 0) + 1
        for c in cut:
            n = int(round(max(i[c], i[c - 1]))); d = .45 if n % 5 == 0 else .8; d = .15 if n == 0 else d
            if ax == 1: a[:, c] = a[:, c] * d + (0, 0, .4 * (1 - d))
            else: a[c, :] = a[c, :] * d + (0, 0, .4 * (1 - d))
    return a
def seen(objs, f, pad=6, samples=12, k=1):
    """A picture of these objects as the view shows the creature: the same size, the same place. Returns h x w x 4."""
    s = bpy.context.scene; cam = bpy.data.objects.get('refcam')
    if not cam: cam = bpy.data.objects.new('refcam', bpy.data.cameras.new('refcam')); s.collection.objects.link(cam); cam.data.type = 'ORTHO'
    s.camera = cam; w, h = f.v.w * k, f.v.h * k; s.render.resolution_x, s.render.resolution_y = w, h; s.render.film_transparent = True; s.cycles.samples = samples; mid = f.place(f.v.w / 2, f.v.h / 2); cam.location = Vector(mid + f.to * 30); cam.data.ortho_scale = max(f.v.w, f.v.h) / f.scale; cam.data.clip_end = 100
    cam.rotation_euler = Matrix((f.r, f.u, f.to)).transposed().to_euler(); p = os.path.join(tempfile.mkdtemp(), 'v.png'); s.render.filepath = p; s.render.image_settings.color_mode = 'RGBA'; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(p); a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(h, w, 4)[::-1]
def light(sun=3.6, sky=.9):
    """Soft light from above and from the front left, for pictures that are laid beside a sheet."""
    s = bpy.context.scene; W = bpy.data.worlds.new('w'); s.world = W; W.use_nodes = True; W.node_tree.nodes['Background'].inputs[0].default_value = (.9, .93, 1, 1); W.node_tree.nodes['Background'].inputs[1].default_value = sky; s.cycles.use_denoising = True; s.view_settings.view_transform = 'Standard'
    l = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN')); s.collection.objects.link(l); l.data.energy = sun; l.data.angle = .3; l.rotation_euler = Vector((-.45, .5, .8)).to_track_quat('Z', 'Y').to_euler(); return l
def sheet_of(kind):
    name, script = KINDS[kind]; m = importlib.import_module(script); V = views(name, getattr(m, 'THIN', 1), getattr(m, 'LINES', None)); return frames(V, m.SHEET)

def hexes(colors): return {k: tuple(float(q) for q in linear([int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)])) for k, h in colors.items()}
def compare(kind, out, files, k=1, game=False, only=None, samples=12):
    """Each of these files in the six views of the sheet, under the sheet, with the sheet's outline drawn over it in red.
    The colors are those that the sheet has (the material's own note of them), or with game: those of the monsters of the game."""
    F = sheet_of(kind); names = [n for n in sum(ORDER, ()) if n in F and (not only or n in only)]; rows = [[np.repeat(np.repeat(np.where(F[n].v.ink[..., None], F[n].v.rgb, 1.), k, 0), k, 1) for n in names]]; looks = json.load(open(os.path.join(HERE, 'Creatures_looks.json'))).get(kind, {}).get('colors', [{}])
    for f in files:
        reset(); no = int(os.path.basename(f)[:-4].rpartition('_')[2]) if os.path.basename(f)[:-4].rpartition('_')[2].isdigit() else 1; bpy.ops.import_scene.gltf(filepath=f); objs = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.name.startswith('Icosphere')]
        tint = dict(looks[(no - 1) % len(looks)]) if game else {}
        if not game:
            for o in objs:
                for sl in o.material_slots:
                    j = os.path.join(ASSETS, 'Materials', sl.material.name.split('@')[0].split('.')[0], 'material.json') if sl.material else ''
                    if os.path.exists(j): tint.update(json.load(open(j)).get('sheet', {}))
            tint = {**looks[(no - 1) % len(looks)], **tint}
        kit.TINTS.update(hexes(tint))
        for o in objs:
            for sl in o.material_slots:
                if sl.material: n = sl.material.name; sl.material.name = '_' + n; sl.material = mat(n.split('.')[0])
        light(); row = []
        for n in names:
            a = seen(objs, F[n], samples=samples, k=k); rgb = a[..., :3] * a[..., 3:] + (1 - a[..., 3:]); m = np.repeat(np.repeat(F[n].v.solid, k, 0), k, 1); e = m & ~grow(m, -1); rgb[e] = (1, 0, 0); row.append(rgb)
        rows.append(row)
    save(out, lay(sum(rows, []), len(names), back=.55)); print('##', out)

if __name__ == '__main__' and ARGS:
    opt = dict(a.split('=') for a in ARGS if '=' in a); words = [a for a in ARGS if '=' not in a]
    if words[0] == 'cut':
        reset(); V = views(words[1], int(opt.get('thin', 1)), float(opt['lines']) if 'lines' in opt else None); k = int(opt.get('k', 2)); mod = next((m for n, (sh, m) in KINDS.items() if sh == words[1]), None); F = None
        try: F = frames(V, importlib.import_module(mod).SHEET)
        except Exception as e: print('no frames yet:', e)
        tiles = []
        for name in sum(ORDER, ()):
            v = V[name]; print('##', name, 'box', v.box, 'solid', tuple(int(q) for q in (np.nonzero(v.solid.any(0))[0][[0, -1]].tolist() + np.nonzero(v.solid.any(1))[0][[0, -1]].tolist())))
            tiles.append(gridded(F[name], k) if F and name in F else np.repeat(np.repeat(np.where(v.solid[..., None], v.rgb, np.where(v.ink[..., None], v.rgb * .5 + (.5, 0, 0), 1.)), k, 0), k, 1))
        only = opt.get('only'); tiles = [t for t, n in zip(tiles, sum(ORDER, ())) if not only or n in only.split(',')]; save(words[2], lay(tiles, int(opt.get('cols', 3)), back=.6))
    if words[0] == 'compare':
        fs = [q if os.path.exists(q) else os.path.join(ASSETS, 'Models', 'Creatures', q + '.glb') for q in opt['files'].split(',')] if 'files' in opt else [os.path.join(ASSETS, 'Models', 'Creatures', '%s_%s.glb' % (words[1], n)) for n in opt.get('n', '1,2,3').split(',')]
        compare(words[1], words[2], fs, int(opt.get('k', 1)), opt.get('game') == '1', opt['only'].split(',') if 'only' in opt else None, int(opt.get('samples', 12)))
