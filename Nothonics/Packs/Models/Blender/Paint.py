"""Tools for painting the materials of this pack: fields of n x n numbers that repeat at the edge.

    from Paint import *
    @material
    def WoodOak(): ...; save('WoodOak', height, color, rough, meters=1)

Row 0 is v = 0. Heights are in meters, colors are as on the screen (sRGB, 0 to 1). U and V run from 0 to 1 over the picture.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import ASSETS, ARGS
import json, time, inspect
import numpy as np
import OpenImageIO as oiio

TAU = 2 * np.pi; F = np.float32
def grid(n=1024): a = (np.arange(n, dtype=F) + .5) / n; V, U = np.meshgrid(a, a, indexing='ij'); return U, V

# ---------------------------------------------------------------- numbers
def rs(s): return np.random.RandomState(int(s) % 2 ** 31)
def smooth(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def mix(a, b, t):
    """Works for fields and colors."""
    a, b = np.asarray(a, F), np.asarray(b, F)
    if isinstance(t, np.ndarray) and t.ndim == 2 and (a.ndim in (1, 3) or b.ndim in (1, 3)): t = t[..., None]
    return a + (b - a) * t
def level(x, lo=1, hi=99): a, b = np.percentile(x[::4, ::4], (lo, hi)); return np.clip((x - a) / (b - a + 1e-9), 0, 1).astype(F)
def cover(x, share, soft=.05):
    """1 on this share of the picture, where x is highest."""
    q = x[::4, ::4]; return smooth(x, *np.percentile(q, (max(0, 100 * (1 - share - soft / 2)), min(100, 100 * (1 - share + soft / 2))))) if 0 < share < 1 else np.full_like(x, share)
def pick(ids, s=0, n=8191): return rs(s + 77).rand(n).astype(F)[np.asarray(ids).astype(np.int64) % n]
def rgb(h): return np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)], F)
def ramp(t, *stops):
    """ramp(t, '302010', '806040', …) evenly spaced, or (place, color) pairs."""
    s = [q if isinstance(q, tuple) else (i / (len(stops) - 1), q) for i, q in enumerate(stops)]; x = [q[0] for q in s]; c = np.array([rgb(q[1]) for q in s])
    return np.stack([np.interp(t, x, c[:, k]).astype(F) for k in range(3)], -1)
def tone(c, k): return c * (k[..., None] if isinstance(k, np.ndarray) else k)
def gray(c): return c @ np.array([.3, .59, .11], F)
def lin(c): return np.where(c <= .04045, c / 12.92, ((np.maximum(c, 0) + .055) / 1.055) ** 2.4)
def srgb(c): return np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - .055)

# ---------------------------------------------------------------- noise
def perlin(u, v, fu, fv, s=0):
    """About -1 to 1; fu and fv cells over the picture. The same number both ways: the cells lie aslant, so that no rows can be seen."""
    fu, fv = max(1, int(fu)), max(1, int(fv))
    if fu == fv: return aslant(u, v, max(1, round(fu / 5 ** .5 + .2)), s)
    a = rs(s * 7919 + fu * 31 + fv * 17).rand(fu * fv).astype(F) * TAU; gx, gy = np.cos(a), np.sin(a)
    x, y = u * fu, v * fv; i, j = np.floor(x), np.floor(y); x = x - i; y = y - j; i = i.astype(np.int32) % fu; j = j.astype(np.int32) % fv; i1 = (i + 1) % fu; j1 = (j + 1) % fv
    a = x * x * x * (x * (x * 6 - 15) + 10); b = y * y * y * (y * (y * 6 - 15) + 10); g = lambda p, q, dx, dy: (lambda k: gx[k] * dx + gy[k] * dy)(q * fu + p)
    lo = g(i, j, x, y); lo = lo + (g(i1, j, x - 1, y) - lo) * a; hi = g(i, j1, x, y - 1); hi = hi + (g(i1, j1, x - 1, y - 1) - hi) * a
    return ((lo + (hi - lo) * b) * 1.5).astype(F)
def aslant(u, v, f, s):
    m = 5 * f; a = rs(s * 7919 + f * 48).rand(m * m).astype(F) * TAU; gx, gy = np.cos(a), np.sin(a); x, y = (2 * u + v) * f, (2 * v - u) * f; i, j = np.floor(x), np.floor(y); x = x - i; y = y - j; i = i.astype(np.int32); j = j.astype(np.int32)
    a = x * x * x * (x * (x * 6 - 15) + 10); b = y * y * y * (y * (y * 6 - 15) + 10); r = []
    for q in (0, 1):
        for p in (0, 1): k = ((2 * (i + p) - (j + q)) % m) * m + (i + p + 2 * (j + q)) % m; r.append(gx[k] * (x - p) + gy[k] * (y - q))
    lo = r[0] + (r[1] - r[0]) * a; hi = r[2] + (r[3] - r[2]) * a; return ((lo + (hi - lo) * b) * 1.5).astype(F)
def fbm(u, v, fu, fv=None, o=5, s=0, gain=.5, ridge=False):
    fv = fv or fu; r = 0; m = 1.; t = 0; top = u.shape[0] / 2
    for q in range(o):
        if q and max(fu, fv) * 2 ** q > top: break
        x = perlin(u, v, fu * 2 ** q, fv * 2 ** q, s + q * 13); r = r + m * ((1 - 2 * np.abs(x)) if ridge else x); t += m; m *= gain
    return (r / t).astype(F)
def warp(u, v, amount, f, s=0, o=3, fv=None): return u + amount * fbm(u, v, f, fv, o, s + 501), v + amount * fbm(u, v, f, fv, o, s + 733)
def white(n, s=0): return rs(s).rand(n, n).astype(F)
def blur(x, px, py=None):
    """Gaussian, across the edge. px in u, py in v, in pixels."""
    if x.ndim == 3: return np.stack([blur(x[..., k], px, py) for k in range(x.shape[2])], -1)
    n, m = x.shape; py = px if py is None else py; fx = np.fft.rfftfreq(m); fy = np.fft.fftfreq(n)[:, None]
    return np.fft.irfft2(np.fft.rfft2(x) * np.exp(-2 * np.pi ** 2 * ((fx * px) ** 2 + (fy * py) ** 2)), (n, m)).astype(F)
def even(x, px=160, much=.7):
    """Takes out large bright and dark places, which would show that the picture repeats."""
    b = blur(x, px); return x - much * (b - b.mean((0, 1)))
def sample(x, u, v):
    """The value of a finished field at any places."""
    n = x.shape[0]; a, b = u * n - .5, v * n - .5; i, j = np.floor(a), np.floor(b); a = (a - i).astype(F); b = (b - j).astype(F); i = i.astype(np.int64) % n; j = j.astype(np.int64) % n; k, l = (i + 1) % n, (j + 1) % n
    return (x[j, i] * (1 - a) + x[j, k] * a) * (1 - b) + (x[l, i] * (1 - a) + x[l, k] * a) * b
def half(x): return x.reshape(x.shape[0] // 2, 2, x.shape[1] // 2, 2, *x.shape[2:]).mean((1, 3))
def double(x): return blur(np.repeat(np.repeat(x, 2, 0), 2, 1), .8)

# ---------------------------------------------------------------- cells: stones, plates, cracks, scales
class Cells:
    """d: distance to the middle, edge: to the border (both in cells), id: a number of each cell, x and y: from the middle."""
    def __init__(self, u, v, nu, nv, s=0, jitter=.8, stagger=0.):
        nu, nv = int(nu), int(nv); r = rs(s * 131 + nu * 7 + nv); jx = ((r.rand(nv, nu) - .5) * jitter).astype(F); jy = ((r.rand(nv, nu) - .5) * jitter).astype(F); jx += stagger * (np.arange(nv) % 2)[:, None].astype(F)
        px, py = u * nu, v * nv; i, j = np.floor(px).astype(np.int32), np.floor(py).astype(np.int32); best = np.full(u.shape, 9e9, F); bx = by = bi = bj = np.zeros_like(best)
        def at(ii, jj): a = ii % nu; b = jj % nv; return ii + .5 + jx[b, a] - px, jj + .5 + jy[b, a] - py
        R = (-1, 0, 1); wide = (-2, -1, 0, 1, 2) if stagger else R
        for dj in R:
            for di in wide:
                x, y = at(i + di, j + dj); d = x * x + y * y; m = d < best; best = np.where(m, d, best); bx = np.where(m, x, bx); by = np.where(m, y, by); bi = np.where(m, i + di, bi); bj = np.where(m, j + dj, bj)
        bi = bi.astype(np.int32); bj = bj.astype(np.int32); e = np.full(u.shape, 9e9, F)
        for dj in (-2, -1, 0, 1, 2):
            for di in (-2, -1, 0, 1, 2):
                if (di or dj) and abs(di) + abs(dj) < 4: x, y = at(bi + di, bj + dj); ex, ey = x - bx, y - by; l = np.sqrt(ex * ex + ey * ey) + 1e-6; e = np.minimum(e, ((x + bx) * ex + (y + by) * ey) * .5 / l)
        self.d = np.sqrt(best); self.x, self.y = -bx, -by; self.edge = np.maximum(e, 0); self.id = (bj % nv) * nu + bi % nu
def facets(u, v, f, s=0, soft=14.):
    """Broken faces: every cell leans its own way."""
    r = rs(s * 17 + f); T = r.rand(5, f, f).astype(F); px, py = u * f, v * f; i, j = np.floor(px).astype(np.int32), np.floor(py).astype(np.int32); val = tot = 0
    for dj in (-1, 0, 1):
        for di in (-1, 0, 1):
            a, b = (i + di) % f, (j + dj) % f; x, y = px - i - di - T[0][b, a], py - j - dj - T[1][b, a]; g = np.exp(-soft * (x * x + y * y)); val = val + g * (x * (T[2][b, a] * 2 - 1) + y * (T[3][b, a] * 2 - 1) + .5 * T[4][b, a]); tot = tot + g
    return (val / (tot + 1e-20)).astype(F)
class Rows:
    """Courses of blocks along u. heights: shares of the picture; each row has its own number of blocks. edge: distance to the joint in meters; x, y: 0 to 1 inside of a block."""
    def __init__(self, u, v, heights, counts, meters, s=0, uneven=.25, shifts=None):
        r = rs(s + 5); h = np.cumsum([0] + list(heights)); h = h / h[-1]; v = v % 1; j = np.clip(np.searchsorted(h, v.ravel(), 'right') - 1, 0, len(heights) - 1).reshape(v.shape); lo, hi = h[j], h[j + 1]
        self.id = np.zeros(u.shape, np.int32); self.x = np.zeros_like(u); a = np.zeros_like(u); b = np.zeros_like(u)
        for k, c in enumerate(counts):
            m = j == k; w = 1 + uneven * (r.rand(c) * 2 - 1); e = np.concatenate([[0], np.cumsum(w)]) / w.sum(); q = (u[m] + (shifts[k] if shifts is not None else r.rand())) % 1
            i = np.clip(np.searchsorted(e, q, 'right') - 1, 0, c - 1); self.id[m] = k * 64 + i; a[m] = q - e[i]; b[m] = e[i + 1] - q; self.x[m] = (q - e[i]) / (e[i + 1] - e[i])
        self.row = j; self.y = ((v - lo) / (hi - lo)).astype(F); self.sides = np.minimum(a, b) * meters; self.ends = (np.minimum(v - lo, hi - v) * meters).astype(F); r0 = .02
        x, y = np.maximum(r0 - self.sides, 0), np.maximum(r0 - self.ends, 0); self.edge = np.where((x > 0) & (y > 0), r0 - np.sqrt(x * x + y * y), np.minimum(self.sides, self.ends)).astype(F)

# ---------------------------------------------------------------- strewn things: blades, straws, leaves, pebbles, hairs
class Strewn:
    """Lays many small things on top of each other. n: size of the picture. H: height, id: which thing, a and b: -1 to 1 along and across it, on: something is there."""
    def __init__(self, n, base=0.):
        self.n = n; self.H = np.full((n, n), base, F) if np.isscalar(base) else base.astype(F).copy(); self.id = np.full((n, n), -1, np.int32); self.a = np.zeros((n, n), F); self.b = np.zeros((n, n), F); self.count = 0
    def lay(self, x, y, turn, long, wide, z, shape, bend=None, over=False):
        """All in shares of the picture: long and wide are half sizes; turn: 0 lies along v. shape(a, b, i) gives the height above z, below 0 where there is nothing."""
        n = self.n; k = len(x); long, wide, z, turn = [np.broadcast_to(q, k) for q in (long, wide, z, turn)]; bend = np.broadcast_to(0. if bend is None else bend, k)
        for i in range(k):
            c, s = np.cos(turn[i]), np.sin(turn[i]); L, W = long[i] * n, max(wide[i] * n, .5); B = W + abs(bend[i]) * L; ex, ey = abs(s) * L + abs(c) * B + 1, abs(c) * L + abs(s) * B + 1; cx, cy = x[i] * n, y[i] * n
            X = np.arange(int(cx - ex), int(cx + ex) + 2); Y = np.arange(int(cy - ey), int(cy + ey) + 2); dx = (X - cx)[None, :]; dy = (Y - cy)[:, None]; a = (dy * c - dx * s) / L; b = (dx * c + dy * s - bend[i] * L * a * a) / W
            h = shape(a, b, i); m = (np.abs(a) <= 1) & (np.abs(b) <= 1) & (h >= 0); q = np.ix_(Y % n, X % n); h = h + z[i]; m &= True if over else h > self.H[q]
            if m.any():
                for A, w in ((self.H, h), (self.id, self.count + i), (self.a, a), (self.b, b)): t = A[q]; t[m] = w[m] if isinstance(w, np.ndarray) else w; A[q] = t
        self.count += k; self.on = self.id >= 0; return self
def spread(k, s=0):
    """k places, evenly spread but not in rows."""
    r = rs(s); g = int(np.ceil(np.sqrt(k))); i, j = np.meshgrid(np.arange(g), np.arange(g)); x = (i.ravel() + r.rand(g * g)) / g; y = (j.ravel() + r.rand(g * g)) / g; o = r.permutation(g * g); return x[o][:k], y[o][:k]

# ---------------------------------------------------------------- finishing
def normals(h, meters, bump=1.):
    k = bump * h.shape[0] / meters / 2; x = (np.roll(h, 1, 1) - np.roll(h, -1, 1)) * k; y = (np.roll(h, 1, 0) - np.roll(h, -1, 0)) * k; l = np.sqrt(x * x + y * y + 1); return np.stack([x / l, y / l, 1 / l], -1) * .5 + .5
def occlusion(h, meters, bump=1., reach=.06):
    """How much of the sky each place sees, 0 to 1, from the heights around."""
    n = h.shape[0]; k = bump * n / meters; far = max(4, reach * n / meters); ds = sorted({max(1, int(round(far ** (i / 5)))) for i in range(6)}); o = 0
    for a in range(8):
        m = np.zeros_like(h); c, s = np.cos(a * TAU / 8), np.sin(a * TAU / 8)
        for d in ds: dx, dy = int(round(c * d)), int(round(s * d)); m = np.maximum(m, (np.roll(h, (-dy, -dx), (0, 1)) - h) * k / max(1, np.hypot(dx, dy)))
        o = o + m / np.sqrt(1 + m * m)
    return (1 - o / 8).astype(F)
def dents(h, px): d = blur(h, px) - h; return np.clip(d / (d.std() * 3 + 1e-12), -1, 1) # 1 deep down, -1 on the edges
def write(path, a, quality=85, sub='4:2:0', most=165, least=64):
    """most: KB. Pictures full of fine things get a lower quality, where nobody sees it. Tells whether it fits."""
    a = np.ascontiguousarray((np.clip(a[::-1], 0, 1) * 255 + .5).astype(np.uint8)); jpg = path.endswith('.jpg')
    while True:
        s = oiio.ImageSpec(a.shape[1], a.shape[0], a.shape[2], 'uint8')
        if jpg: s.attribute('Compression', f'jpeg:{quality}'); s.attribute('jpeg:subsampling', sub)
        o = oiio.ImageOutput.create(path); ok = o and o.open(path, s) and o.write_image(a); o and o.close()
        if not ok: raise RuntimeError(path)
        if not jpg or os.path.getsize(path) <= most * 1024: return True
        if quality <= least: return False
        quality = max(least, quality - 4)
def save(name, height, color, rough, metal=0., meters=1., bump=1., reach=.06, sink=.35, tint=None, alpha=None, heat=None, mean=None, **info):
    """tint: the mean brightness (linear) that a tintable material shall have. sink: how much the color darkens in the dents. heat: what glows, a color.
    mean: the average color that all versions of a thing share."""
    if not all(np.isfinite(np.sum(q)) for q in (height, color, rough, metal)): raise ValueError(name + ' has holes in its numbers')
    n = height.shape[0]; d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True); small = half(height) if n > 512 else height; ao = occlusion(small, meters, bump, reach); big = double(ao) if n > 512 else ao
    c = np.broadcast_to(color, (n, n, 3)) * mix(1, big, sink)[..., None]; c = lin(np.clip(c, 0, 1))
    if mean is not None:
        k = lin(rgb(mean)) / c.mean((0, 1)); b = float(gray(lin(rgb(mean))) / gray(c.mean((0, 1)))); c = c * b * (k / b) ** .4 # the same brightness, and nearly the same hue: what grows on it keeps its color
        for _ in range(5): c = np.clip(c * float(gray(lin(rgb(mean))) / gray(c.mean((0, 1)))), 0, .85)
    if tint:
        for _ in range(6): c = c * (tint / float(gray(c).mean())); c = np.where(c > .6, .6 + .25 * np.tanh((c - .6) / .25), c)
    c = np.clip(c, .012, .85 if not np.any(metal) else .93); q = srgb(c); f = os.path.join(d, 'Color.png' if alpha is not None else 'Color.jpg')
    write(f, np.concatenate([q, alpha[..., None]], -1) if alpha is not None else q)
    if not write(g := os.path.join(d, 'Normal.jpg'), normals(height, meters, bump), 85, '4:4:4', 140, 76) and n > 512: write(g, normals(small, meters, bump), 88, '4:4:4', 115, 74) # fine things: half the size
    f = lambda x: half(np.broadcast_to(np.asarray(x, F), (n, n))) if n > 512 else np.broadcast_to(np.asarray(x, F), (n, n)); write(os.path.join(d, 'ORM.jpg'), np.stack([np.clip(ao, 0, 1), np.clip(f(rough), .04, 1), np.clip(f(metal), 0, 1)], -1), 80, '4:4:4', 42)
    if heat is not None: write(os.path.join(d, 'Emissive.jpg'), half(heat) if n > 512 else heat, 82, '4:4:4', 60)
    if tint: info['tintable'] = True
    if alpha is not None: info.setdefault('alphaTest', .5)
    json.dump({'meters': meters, **info}, open(os.path.join(d, 'material.json'), 'w', newline='\n'), indent=1); kb = sum(os.path.getsize(os.path.join(d, x)) for x in os.listdir(d)) / 1024
    print(f'## {name} {kb:.0f} KB, brightness {float(gray(c).mean()):.2f}, slope {float(np.abs(normals(height, meters, bump)[..., :2] * 2 - 1).mean()):.2f}, light {float(ao.mean()):.2f}', flush=True)

LIST = {}
def material(f): LIST[f.__name__] = f; return f
def run():
    """Paints what the arguments name (Wood* takes all that begin so), or everything of the script."""
    for k, f in list(LIST.items()):
        if f.__module__ != '__main__': continue
        if not ARGS or any(k == a or a.endswith('*') and k.startswith(a[:-1]) for a in ARGS): t = time.time(); f(); print(f'   {time.time() - t:.1f} s', flush=True)
