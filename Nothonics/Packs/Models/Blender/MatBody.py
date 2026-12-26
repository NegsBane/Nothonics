"""What covers people, beasts and monsters. Hairs, feathers and scales lie towards -v: their free ends are below."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *
from MatCloth import fur

@material
def Skin():
    U, V = grid(); s = 3; K = Cells(*warp(U, V, .004, 40, s), 130, 130, s, 1.); K2 = Cells(*warp(U, V, .006, 24, s + 1), 60, 60, s + 1, 1.); pore = np.clip(1 - 3.2 * K.d, 0, 1) * (pick(K.id, s) > .35); net = smooth(K2.edge, 0, .18); big = fbm(*warp(U, V, .06, 4, s), 4, 4, 5, s + 2); red = smooth(fbm(U, V, 9, 9, 5, s + 3), -.05, .55); F1 = Cells(U, V, 40, 40, s + 4, 1.); freck = (1 - smooth(F1.d, .10, .26)) * (pick(F1.id, s) > .84)
    c = np.stack([.94 + .02 * big, .925 + .025 * big, .915 + .03 * big], -1); c = mix(c, c * np.array([1.0, .90, .87], F), .8 * red); c = mix(c, c * np.array([.86, .74, .64], F), .55 * freck); c = tone(c, 1 - .05 * pore - .025 * (1 - net)); save('Skin', -.00016 * pore + .00012 * net + .0009 * big, c, .52 + .10 * big + .08 * pore, meters=.5, tint=.78, sink=.1)
@material
def SkinRough():
    """Thick, warty: trolls, giants, toads."""
    U, V = grid(); s = 13; a, b = warp(U, V, .02, 8, s, 4); K = Cells(a, b, 44, 44, s, .95); K2 = Cells(a, b, 17, 17, s + 1, 1.); size = .16 + .34 * pick(K2.id, s) ** 2; wart = np.sqrt(np.clip(1 - (K2.d / size) ** 2, 0, 1)) * (pick(K2.id, s + 2) > .55); net = smooth(K.edge, 0, .26); fold = np.exp(-np.abs(fbm(a, b, 5, 4, 3, s + 3)) / .03); big = fbm(a, b, 3, 3, 5, s + 4); c = np.stack([.90 + .06 * big, .89 + .06 * big, .87 + .06 * big], -1); c = tone(c, (.76 + .24 * net) * (1 - .18 * fold)); c = mix(c, c * np.array([.96, .87, .80], F), .6 * smooth(fbm(U, V, 7, 7, 5, s + 5), 0, .5)); c = tone(c, 1 - .16 * wart * (K2.d > size * .6) + .06 * wart); save('SkinRough', .0012 * net + .0045 * wart - .0015 * fold + .004 * big, c, .68 + .14 * (1 - net) - .1 * wart, meters=.5, tint=.64)
def overlap(n, rows, count, s, tall=1.5, jitter=.12, shape=None, wide=.62):
    """Round plates in shifted rows, the upper over the lower. a: -1 to 1 along, 1 is the free end; b across; id; H 0 to 1."""
    U, V = grid(n); best = np.full((n, n), -9., F); out = {k: np.zeros((n, n), F) for k in ('a', 'b', 'id')}; p, q = U * count + .06 * fbm(U, V, 6, 6, 3, s), V * rows + .06 * fbm(U, V, 6, 6, 3, s + 1); j0 = np.floor(q).astype(int)
    for dj in range(-1, int(np.ceil(tall * 2)) + 1):
        j = j0 + dj; o = .5 * (j % 2); i0 = np.floor(p - o).astype(int)
        for di in (-1, 0, 1):
            i = i0 + di; t = (j % rows) * count + i % count; x = p - o - i - .5 - (pick(t, s) - .5) * jitter; y = (j + 1 - q) - (pick(t, s + 1) - .5) * jitter; a = y / tall - 1 + (.0); b = x / wide; w = shape(a, b, t) if shape else 1 - np.where(a > 0, a * a, 0) - b * b; m = (w > 0) & (a > -1.2) & (a < 1); z = a * .5 + (pick(t, s + 2) - .5) * .05 - .10 * b * b; z = np.where(m, z + .0 * w, -9); h = z > best
            best = np.where(h, z, best); [out.__setitem__(k, np.where(h, v, out[k])) for k, v in dict(a=a, b=b, id=t).items()]
    return out['a'], out['b'], out['id'].astype(int), np.maximum(best, -.8), U, V
@material
def Scales():
    s = 23; a, b, i, z, U, V = overlap(1024, 26, 26, s, 1.05); e = 1 - np.where(a > 0, a * a, 0) - b * b; rim = 1 - smooth(e, .0, .22); keel = np.exp(-(b / .10) ** 2) * smooth(a, -.6, .1) * (1 - smooth(a, .5, .9)); big = fbm(U, V, 3, 3, 5, s); ribs = fbm(U, V, 100, 20, 2, s + 1); d = dents(z, 9); g = np.clip(.80 + .10 * big + .14 * (pick(i, s) - .5) - .14 * rim + .06 * keel + .03 * ribs, 0, 1); c = np.stack([g, g * .99, g * .97], -1); c = tone(c, 1 - .5 * np.maximum(d, 0)); save('Scales', blur(z, .7) * .0045 + .0007 * keel - .0009 * rim + .00015 * ribs, c, .42 + .2 * rim + .12 * (pick(i, 3) - .5), meters=.5, tint=.60)
@material
def Hide():
    """Wrinkled like an elephant, with a few bristles."""
    U, V = grid(); s = 33; a, b = warp(U, V, .02, 7, s, 4); K = Cells(a, b, 34, 44, s, .95); K2 = Cells(*warp(a, b, .008, 24, s + 1), 74, 84, s + 1, .95); l1, l2 = smooth(K.edge, 0, .2), smooth(K2.edge, 0, .22); fold = np.exp(-np.abs(fbm(a, b, 3, 6, 3, s + 2)) / .03) * smooth(fbm(U, V, 4, 4, 3, s + 3), -.2, .3); big = fbm(a, b, 3, 3, 5, s + 4); r = rs(s); k = 900; T = Strewn(1024).lay(r.rand(k), r.rand(k), r.normal(0, .5, k), r.uniform(.006, .016, k), .0008, 0, lambda a, b, i: 1 - b * b, r.normal(0, .4, k)); g = np.clip(.86 + .12 * big + .07 * (pick(K.id, s) - .5), 0, 1); c = np.stack([g, g * .975, g * .95], -1); c = tone(c, (.72 + .28 * l1) * (.85 + .15 * l2) * (1 - .35 * fold)); c = mix(c, rgb('6A6058'), .6 * np.clip(blur(T.on.astype(F), .4), 0, 1)); save('Hide', .0016 * l1 + .0006 * l2 - .003 * fold + .004 * big + .0004 * T.on, c, .8 - .1 * l1, meters=.5, tint=.62)
PALE = ('A8A098', 'CFC9C1', 'EBE7E1', 'F8F6F2')
@material
def FurShort(): fur('FurShort', 43, PALE, 16000, (.014, .026), (.0009, .0016), tint=.66, clumps=20, mess=.10, tips=.25, curl=.1, under=.30, thick=.0018)
@material
def FurLong(): fur('FurLong', 53, PALE, 6500, (.06, .13), (.0013, .0026), tint=.60, clumps=15, mess=.20, tips=.4, curl=.5, under=.55, thick=.0055)
@material
def Hair():
    """Fine strands in soft locks, for heads, manes and beards."""
    s = 63; n = 1024; U, V = grid(n); a = U + .007 * fbm(U, V, 4, 1, 2, s) + .0012 * fbm(U, V, 24, 3, 2, s + 1); unit = lambda x: np.clip(x / x.std(), -2.5, 2.5) / 2.5; one = sample(unit(blur(white(n, s) - .5, .75, 55)), a, V); few = sample(unit(blur(white(n, s + 1) - .5, 3., 90)), a, V); lock = sample(unit(blur(white(n, s + 2) - .5, 14., 150)), a, V)
    g = np.clip(.78 + .13 * one + .12 * few + .10 * lock, 0, 1); c = np.stack([g, g * .985, g * .965], -1); save('Hair', .00055 * one + .0011 * few + .0030 * lock, c, .45 + .07 * one, meters=.5, tint=.62)
@material
def Feathers():
    s = 73; f = lambda a, b, t: 1 - np.where(a > .2, ((a - .2) / .8) ** 2.4, 0) - (b / (.96 - .12 * a)) ** 2; a, b, i, z, U, V = overlap(1024, 14, 14, s, 1.9, .22, f, .66); e = f(a, b, i); B = np.abs(b); t = a * 8.5 - B * 4.2 + pick(i, 1) + .25 * fbm(U, V, 40, 40, 2, s); barb = np.sin(t * TAU * 1.6) * .5 + .5; quill = np.exp(-(b / .045) ** 2) * (1 - smooth(a, .8, .97)); beside = np.exp(-((B - .10) / .05) ** 2) * (1 - smooth(a, .8, .97))
    split = (1 - smooth(np.abs(perlin(t * .06, pick(i, 3) + np.sign(b) * .2, 22, 13, s + 1)), .0, .10)) * smooth(B, .35, .8); rim = 1 - smooth(e, 0, .22); d = dents(z, 12); g = np.clip(.72 + .14 * (pick(i, s) - .5) + .13 * (barb - .5) + .15 * rim + .10 * smooth(B, .1, .8) - .12 * beside + .16 * quill + .07 * fbm(U, V, 3, 3, 4, s + 2), 0, 1)
    c = np.stack([g, g * .985, g * .96], -1); c = tone(c, (1 - .55 * np.maximum(d, 0)) * (1 - .3 * split)); save('Feathers', blur(z, .8) * .007 + .0004 * barb + .0010 * quill - .0016 * b * b - .0007 * split, c, .62 - .12 * quill, meters=.5, tint=.60)
@material
def Chitin():
    """The wing case of a beetle: soft ribs along v with rows of little pits between them, glossy."""
    U, V = grid(); s = 83; k = 30; t = U * k + .55 * fbm(U, V, 5, 3, 3, s); j = np.floor(t).astype(int) % k; x = t - np.floor(t) - .5; rib = np.cos(x * np.pi) ** .7; y = V * 64 + pick(j, s) * 9 + .4 * fbm(U, V, 20, 20, 2, s + 1); pi = np.floor(y); y = (y - pi - .5) * k / 64; side = np.minimum(x + .5, .5 - x); size = .16 + .10 * pick(pi.astype(int) % 64 * 40 + j, s + 2); pit = np.clip(1 - (side ** 2 + y ** 2) / size ** 2, 0, 1); K = Cells(*warp(U, V, .03, 5, s + 3), 6, 4, s + 4, .9); dome = smooth(K.edge, 0, .4); big = fbm(*warp(U, V, .05, 4, s + 5), 4, 4, 5, s + 6); f = fbm(U, V, 90, 90, 3, s + 7)
    g = np.clip(.82 + .16 * big + .06 * f + .07 * (rib - .7) + .05 * dome, 0, 1); c = np.stack([g, g * .985, g * .965], -1); c = tone(c, 1 - .30 * pit); save('Chitin', .0011 * rib - .0007 * pit + .0045 * dome + .002 * big, c, np.clip(.26 + .12 * big + .06 * f + .25 * pit, .1, 1), meters=.5, tint=.60)
@material
def Slime():
    U, V = grid(512); s = 93; a, b = warp(U, V, .09, 3, s, 4); w = blur(fbm(a, b, 5, 4, 3, s + 1), 3); r = rs(s); k = 240; x, y = spread(k, s); B = Strewn(512).lay(x, y, 0, q := r.uniform(.004, .020, k) ** 1.0, q, 0, lambda a, b, i: np.sqrt(np.clip(1 - a * a - b * b, 0, 1)) - .01); ring = B.on * smooth(np.hypot(B.a, B.b), .6, .95); g = np.clip(.84 + .22 * w + .08 * B.H - .16 * ring, 0, 1); c = np.stack([g * .97, g, g * .95], -1); save('Slime', .012 * w + .0035 * B.H, c, .08 + .08 * smooth(w, 0, .5), meters=.5, tint=.66, sink=.15)
@material
def Shell():
    """Tortoise and sea shells: ridges that grow around the plates."""
    U, V = grid(); s = 103; a, b = warp(U, V, .012, 6, s, 3); K = Cells(a, b, 5, 6, s, .62, .5); e = K.edge; rings = e * 26 + .5 * fbm(U, V, 10, 10, 3, s + 1); f = rings - np.floor(rings); line = smooth(f, 0, .75) * (1 - smooth(f, .85, 1)); seam = 1 - smooth(e, .01, .04); ang = np.arctan2(K.y, K.x) / TAU + .5; ray = perlin(ang, K.d, 16, 3, s + 2); big = fbm(a, b, 3, 3, 5, s + 3); g = np.clip(.78 + .12 * line + .16 * ray * smooth(e, .02, .3) + .10 * big + .1 * (pick(np.floor(rings).astype(int) + K.id * 31, s) - .5), 0, 1); c = np.stack([g, g * .975, g * .94], -1); c = tone(c, 1 - .5 * seam); save('Shell', .010 * smooth(e, 0, .45) + .0007 * line - .002 * seam, c, .36 + .2 * line * .5 + .3 * seam, meters=.5, tint=.60)
@material
def Eye():
    """An eye that fills the picture once (0 to 1): the iris is in the middle, a quarter of the width. White around it, with fine veins."""
    n = 512; U, V = grid(n); s = 113; x, y = U - .5, V - .5; r = np.hypot(x, y); ang = np.arctan2(y, x) / TAU + .5; R = .125; f = perlin(ang, r * 2, 90, 6, s) * .6 + perlin(ang, r * 2, 34, 4, s + 1) * .5; k = np.clip(r / R, 0, 1); iris = ramp(np.clip(.25 + .5 * k + .3 * f, 0, 1), '3A2A14', '7A5A2A', 'B08A46', '8C7A4A'); iris = tone(iris, 1 - .75 * smooth(k, .82, 1.)); pupil = 1 - smooth(r, R * .40, R * .46); iris = mix(iris, rgb('060606'), pupil)
    a, b = warp(U, V, .05, 8, s, 4); vein = np.exp(-np.abs(fbm(a, b, 5, 5, 3, s + 2)) / .012) * smooth(r, .22, .5); c = ramp(np.clip(r * 1.6, 0, 1), 'ECE8E2', 'E6DDD4', 'D8BFB2'); c = mix(c, rgb('B0483E'), .55 * vein); on = 1 - smooth(r, R * .97, R * 1.05); save('Eye', .004 * np.sqrt(np.clip(1 - (r / (R * 1.25)) ** 2, 0, 1)), mix(c, iris, on), .07, meters=1, sink=0.)
if __name__ == '__main__': run()
