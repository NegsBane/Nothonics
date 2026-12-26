"""Cloth, leather, fur, rope, straw, paper. Threads and hairs run along v."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *

def weave(U, V, nu, nv, s, over=1, step=1, slub=.25, wander=.25):
    """Threads over and under each other. over: how many it passes over; 1 is plain cloth, 2 is twill. up: the thread along v lies on top; t: number of the thread that is seen, x: across it, -1 to 1."""
    a = U * nu + wander * fbm(U, V, 9, 9, 3, s) + .10 * perlin(U, V, 40, 40, s + 1); b = V * nv + wander * fbm(U, V, 9, 9, 3, s + 2) + .10 * perlin(U, V, 40, 40, s + 3); i, j = np.floor(a), np.floor(b); x, y = (a - i) * 2 - 1, (b - j) * 2 - 1; i = i.astype(np.int64) % nu; j = j.astype(np.int64) % nv; T = 2 * over
    p = (i * step + j) % T; up = p < over; along = np.where(up, ((V * nv + i * step) % T - over / 2) / over * 2, ((U * nu * 1. + j) % T)); w1 = 1 - slub * pick(i, s) - slub * .7 * smooth(perlin(U, V, nu // 2, 9, s + 4), .2, .8); w2 = 1 - slub * pick(j, s + 5) - slub * .7 * smooth(perlin(U, V, 9, nv // 2, s + 6), .2, .8)
    hx = np.sqrt(np.clip(1 - (x / w1) ** 2, 0, 1)); hy = np.sqrt(np.clip(1 - (y / w2) ** 2, 0, 1)); ends = lambda q: 1 - .45 * np.abs(q) ** 2.5
    hv = hx * (np.where(up, ends(y) if over == 1 else 1 - .18 * y * y, .35)); hu = hy * (np.where(~up, ends(x) if over == 1 else 1 - .18 * x * x, .35)); top = hv > hu; return dict(h=np.maximum(hv, hu), t=np.where(top, i, j + 4000), top=top, x=np.where(top, x, y), along=np.where(top, V, U))
def folds(U, V, s, deep=.004): return deep * (fbm(*warp(U, V, .06, 3, s), 2, 2, 3, s + 1) + .35 * fbm(*warp(U, V, .05, 4, s + 2), 5, 5, 2, s + 3, ridge=True))
def cloth(name, s, cols, count=170, meters=.5, tint=None, over=1, dirt=.14, stain='7A6A50', thick=.0011, wrinkles=.004, fuzz=0, rough=.92, tonal=.25, slub=.25, n=1024, holes=.5, pattern=None):
    U, V = grid(n); W = weave(U, V, count, count, s, over, slub=slub); big = fbm(U, V, 3, 3, 5, s + 9); c = ramp(np.clip(.5 + .28 * big + tonal * (pick(W['t'], s) - .5) * 2 + .12 * fbm(U, V, 60, 60, 2, s + 8), 0, 1), *cols); c = tone(c, 1 - holes * (1 - smooth(W['h'], .05, .75))); h = blur(W['h'], .6) * thick + folds(U, V, s + 10, wrinkles)
    if pattern: c = tone(c, pattern(U, V, W))
    if dirt: q = smooth(fbm(*warp(U, V, .05, 4, s), 3, 3, 6, s + 12), .0, .6); c = mix(c, c * rgb(stain) * 1.7, dirt * q * (.55 + .45 * fbm(U, V, 14, 14, 4, s + 13)))
    if fuzz: r = rs(s); k = int(fuzz); x, y = r.rand(k), r.rand(k); T = Strewn(n).lay(x, y, r.rand(k) * 6.3, r.uniform(.008, .022, k), .6 / n, r.rand(k), lambda a, b, i: 1 - b * b, r.normal(0, .5, k)); m = np.clip(blur(T.on.astype(F), .5), 0, 1); c = mix(c, ramp(pick(T.id, 5), cols[0], cols[-1]), .55 * m); h = h + .0005 * m
    save(name, h, c, rough, meters=meters, tint=tint, bump=.9)
GREY = ('D2D2D2', 'E4E4E4', 'F2F2F2')
@material
def Linen(): cloth('Linen', 3, ('B7A98C', 'CFC3A8', 'E0D6BF'), 150, wrinkles=.005)
@material
def LinenDirty(): cloth('LinenDirty', 13, ('8F8064', 'AD9E80', 'C6B898'), 140, dirt=.75, stain='6E6048', wrinkles=.008, fuzz=500)
@material
def Canvas(): cloth('Canvas', 23, ('A3967A', 'BDB092', 'D0C4A8'), 96, thick=.0017, dirt=.22, wrinkles=.007, tonal=.18, slub=.15)
@material
def Cloth(): cloth('Cloth', 33, GREY, 200, tint=.76, over=2, dirt=0, thick=.0007, wrinkles=.006, tonal=.18, holes=.35, slub=.12, rough=.85)
@material
def Wool(): cloth('Wool', 43, GREY, 168, tint=.72, over=2, dirt=0, thick=.0008, wrinkles=.006, fuzz=9000, tonal=.16, holes=.28, slub=.15, rough=.97)
def sett(q):
    """How dark the stripes of a tartan are, for a coordinate from 0 to 1 that repeats."""
    q = np.abs((q % 1) * 2 - 1); r = np.zeros_like(q)
    for a, b, k in ((.0, .10, .75), (.16, .19, .55), (.24, .27, .55), (.42, .72, .45), (.55, .585, -.45), (.85, .87, .9)): r += k * ((q >= a) & (q < b))
    return r
@material
def Tartan(): cloth('Tartan', 53, ('E4E4E4', 'EDEDED', 'F6F6F6'), 144, tint=.55, over=2, dirt=0, thick=.0013, wrinkles=.005, fuzz=1500, tonal=.10, holes=.4, rough=.95, pattern=lambda U, V, W: 1 - .62 * np.where(W['top'], sett(np.floor(U * 144) / 72), sett(np.floor(V * 144) / 72)))
@material
def Velvet():
    U, V = grid(512); s = 63; q = fbm(*warp(U, V, .09, 3, s, 4), 3, 3, 5, s + 1); brush = fbm(U, V, 26, 5, 4, s + 2); pile = white(512, s) - .5; k = np.clip(.5 + .8 * q + .15 * brush, 0, 1); c = ramp(k, 'BEBEBE', 'DADADA', 'F4F4F4'); c = tone(c, 1 + .10 * blur(pile, .7) * 3); save('Velvet', folds(U, V, s + 4, .007) + .0004 * blur(pile, .8) + .0006 * brush, c, .8 + .12 * k, meters=.5, tint=.72)
@material
def Carpet():
    """Knots in rows, with a quiet pattern of lozenges and stars that is only lighter and darker."""
    n, m = 1024, 1.; U, V = grid(n); s = 73; k = 128; a = U * k + .15 * fbm(U, V, 12, 12, 3, s); b = V * k + .15 * fbm(U, V, 12, 12, 3, s + 1); i, j = np.floor(a), np.floor(b); x, y = a - i - .5, b - j - .5; p, q = (i + .5) / k, (j + .5) / k; id = (j.astype(int) % k) * k + i.astype(int) % k
    P, Q = np.abs((p * 4) % 1 - .5), np.abs((q * 4) % 1 - .5); d = P + Q; r = np.hypot(P, Q); star = np.minimum(P + .35 * Q, Q + .35 * P); g = np.ones_like(d); g = np.where(np.abs(d - .5) < .035, .50, g); g = np.where((d > .30) & (d < .36), .62, g); g = np.where(star < .075 , .55, g); g = np.where((r < .06), 1.06, g); E = np.abs(P - .5) + np.abs(Q - .5); g = np.where((E < .24) & (E > .17), .7, g); g = np.where(E < .09, .52, g); g = np.where((d > .42) & (d < .46), .86, g)
    dome = np.clip(1 - 2.4 * (x * x + y * y), 0, 1); worn = smooth(fbm(U, V, 3, 3, 5, s + 2), -.1, .6); c = np.stack([mix(g, .86, .25 * worn)] * 3, -1) * .93; c = tone(c, .86 + .2 * pick(id, s)); c = tone(c, .62 + .38 * smooth(dome, 0, .6)); fz = blur(white(n, s) - .5, .7) * 3; c = tone(c, 1 + .10 * fz); save('Carpet', .0030 * dome ** .5 * (.7 + .3 * pick(id, 5)) + .0005 * fz + .004 * fbm(U, V, 3, 3, 3, s + 5), c, .97, meters=m, tint=.58, bump=.8)

# ---------------------------------------------------------------- leather
def leather(name, s, cols, tint=None, wear=None, meters=.5, rough=.55, n=1024):
    U, V = grid(n); a, b = warp(U, V, .006, 20, s); K = Cells(a, b, 88, 88, s, .95); K2 = Cells(a, b, 36, 36, s + 1, .95); big = fbm(*warp(U, V, .05, 4, s), 3, 3, 5, s + 2); pebble = smooth(K.edge, .0, .32); fold = fbm(*warp(U, V, .04, 5, s + 3, 4), 5, 5, 4, s + 4); cr = np.exp(-np.abs(fbm(*warp(U, V, .012, 9, s + 5, 3), 4, 4, 2, s + 6)) / .012) * smooth(fbm(U, V, 4, 4, 3, s + 7), -.1, .4)
    h = .00035 * pebble + .0003 * smooth(K2.edge, 0, .3) - .0006 * cr + .003 * fold; sc = 0; r = rs(s); k = 160; x, y = spread(k, s); sc = Strewn(n).lay(x, y, r.rand(k) * 6.3, r.uniform(.01, .06, k), .0012, 0, lambda a, b, i: np.clip(1 - a * a - b * b * .8, 0, 1), r.normal(0, .15, k)).H
    c = ramp(np.clip(.48 + .45 * big + .12 * (pick(K.id, s) - .5) + .15 * fold, 0, 1), *cols); c = tone(c, .80 + .20 * pebble); c = tone(c, 1 - .22 * cr); w = smooth(fold + .5 * big, .15, .7); wc = rgb(wear) if wear else None
    if wear: c = mix(c, wc, .3 * w * pebble + .4 * sc)
    save(name, h - .0003 * sc, c, rough + .22 * (1 - pebble) - .12 * w + .14 * big, meters=meters, tint=tint, bump=1.2)
@material
def Leather(): leather('Leather', 83, ('4A2C1A', '6E4529', '8C5E3B'), wear='A67B52')
@material
def LeatherDark(): leather('LeatherDark', 93, ('231813', '38271E', '4E382B'), wear='6D5341', rough=.5)
@material
def LeatherPale(): leather('LeatherPale', 103, ('BFB4A4', 'DAD2C5', 'EFE9DF'), tint=.70, rough=.6)

# ---------------------------------------------------------------- hair, rope, straw
def fur(name, s, cols, count=9000, long=(.035, .06), wide=(.0012, .0024), meters=.5, tint=None, clumps=26, mess=.16, n=1024, tips=.5, curl=.25, under=.55, thick=.0045):
    """Hairs in tufts, one over the other; they lie towards -v, so the tips are below."""
    r = rs(s); U, V = grid(n); x, y = r.rand(count), np.sort(r.rand(count))[::-1]; k = clumps; g = r.rand(k * k); ci = (np.floor(y * k) * k + np.floor(x * k)).astype(int) % (k * k); cx = (ci % k + .5) / k; flow = r.normal(0, mess, k * k)[ci] + r.normal(0, mess * .5, count) + 2.2 * (x - cx) * k * mess; L = r.uniform(*long, count); T = Strewn(n)
    T.lay(x, y - L * .7, flow, L, r.uniform(*wide, count), (y * 12 % 1) * .5 + r.rand(count) * .7, lambda a, b, i: np.where(np.abs(b) < .25 + .75 * smooth(a, -1, -.1), (1 - b * b) * .5 + .3 - .35 * a, -1), r.normal(0, curl, count) * .3); i = np.maximum(T.id, 0); H = blur(T.H, .6)
    d = dents(H, 7 * n / 1024); big = fbm(U, V, 3, 3, 4, s + 1); q = np.clip(.12 + .55 * pick(i, s) + .25 * g[ci[i]] + .2 * big + tips * .35 * -T.a, 0, 1); c = ramp(q, *cols); c = tone(c, 1 - under * np.maximum(d, 0) - .15 * T.b ** 2); c = np.where(T.on[..., None], c, rgb(cols[0]) * .6); return save(name, H * thick, c, .85 - .1 * q, meters=meters, tint=tint, bump=1.)
@material
def FurBrown(): fur('FurBrown', 113, ('2C1D13', '4E3522', '77563A', 'A07E58'))
@material
def FurPale(): fur('FurPale', 123, ('A99F92', 'CFC7BB', 'E9E4DA', 'F6F3EC'), tint=.66, under=.45)
@material
def Rope():
    """Strands that wind around: works on any thin tube, as u goes around it."""
    n, m = 512, .24; U, V = grid(n); s = 133; k = 8; a = U * k + V * 5 + .10 * fbm(U, V, 6, 6, 3, s); i = np.floor(a).astype(int) % k; x = (a - np.floor(a)) * 2 - 1; round_ = np.sqrt(np.clip(1 - (x * .97) ** 2, 0, 1)); y = V * 6 - U * 8; yarn = (x * 2.4 + V * 46 + U * 10) ; j = np.floor(yarn); yx = (yarn - j) * 2 - 1; yh = np.sqrt(np.clip(1 - yx * yx * .9, 0, 1)); fib = fbm(U + V * .3, V, 60, 40, 3, s + 1)
    fine = perlin(x * .5 + V * 12, V * 1. + U, 24, 60, s + 2); c = ramp(np.clip(.5 + .3 * (pick(j.astype(int) % 997 + 0 * i, s) - .5) + .22 * fib + .3 * fbm(U, V, 3, 3, 4, s + 3), 0, 1), '7A6140', 'A2875C', 'C0A678', 'D2BC92'); c = tone(c, .28 + .72 * smooth(round_, .22, .85)); c = tone(c, .80 + .2 * yh); r = rs(s); q = 420; T = Strewn(n).lay(r.rand(q), r.rand(q), r.rand(q) * 6.3, r.uniform(.012, .04, q), .9 / n, 0, lambda a, b, i: 1 - b * b, r.normal(0, .5, q)); f = np.clip(blur(T.H, .4), 0, 1); c = mix(c, rgb('DCCAA2'), .5 * f); save('Rope', .0055 * round_ + .0009 * yh + .0003 * fib + .0005 * f, c, .95, meters=m, bump=1.)
def straw(name, s, cols, count, long, wide, meters=1., turn=None, n=1024, flat=False, green=0., thick=.009):
    r = rs(s); U, V = grid(n); x, y = r.rand(count), r.rand(count); ang = r.rand(count) * 6.3 if turn is None else r.normal(0, turn, count); T = Strewn(n).lay(x, y, ang, r.uniform(*long, count) / meters, r.uniform(*wide, count) / meters, np.sort(r.rand(count)) * 3, lambda a, b, i: (1 - b * b) * .35 + .12 * a, r.normal(0, .10 if not green else .3, count)); i = np.maximum(T.id, 0); H = blur(T.H, .5); d = dents(H, 8); deep = (T.id / count)
    c = ramp(np.clip(.08 + .8 * pick(i, s) + .2 * pick(i, s + 1) * T.a, 0, 1), *cols); c = tone(c, .45 + .55 * smooth(deep, .35, .98)); c = tone(c, 1 - .28 * np.maximum(d, 0) - .18 * T.b ** 2 + .10 * (pick(i, s + 3) > .5) * (np.abs(T.b) < .25)); node = np.exp(-((T.a - (pick(i, s + 4) - .5)) / .03) ** 2) * (pick(i, s + 5) > .6); c = tone(c, 1 - .35 * node); c = np.where(T.on[..., None], c, rgb(cols[0]) * .5)
    if green: c = mix(c, c * np.array([.72, 1.0, .55], F), green * pick(i, s + 6))
    save(name, H * thick / 3, c, .72, meters=meters, bump=1.)
@material
def Straw(): straw('Straw', 143, ('8A6A34', 'B8954F', 'D6B96F', 'E8D299'), 9000, (.05, .13), (.0015, .0028))
@material
def Hay(): straw('Hay', 153, ('6A5F30', '94854A', 'B5A565', 'CDBF87'), 15000, (.03, .10), (.0008, .0016), green=.7)
@material
def Wicker():
    """Willow rods: upright stakes, and thin ones woven around them."""
    n, m = 1024, .5; U, V = grid(n); s = 163; ku, kv = 12, 44; b = V * kv + .12 * fbm(U, V, 8, 8, 3, s); j = np.floor(b); y = (b - j) * 2 - 1; j = j.astype(int) % kv; a = U * ku; wave = np.cos(a * np.pi + np.pi * (j % 2)); rod = np.sqrt(np.clip(1 - (y * 1.02) ** 2, 0, 1)); hr = rod * .55 + .75 * wave; x = ((a + .5) % 1 - .5); i = np.floor(a + .5).astype(int) % ku; st = np.sqrt(np.clip(1 - (x / .17) ** 2, 0, 1)); hs = np.where(st > 0, st * .75 - .1, -9); top = hs > hr; H = np.maximum(np.maximum(hr, hs), -.7)
    t = np.where(top, i + 100, j); fib = np.where(top, fbm(U, V, 200, 10, 2, s + 1), fbm(U, V, 10, 200, 2, s + 1)); c = ramp(np.clip(.1 + .7 * pick(t, s) + .25 * fib + .25 * fbm(U, V, 5, 5, 4, s + 2), 0, 1), '5E4023', '8A6538', 'AD8751', 'C6A36C'); c = tone(c, .30 + .7 * smooth(H, -.7, .55)); c = tone(c, .75 + .25 * np.where(top, st, rod)); save('Wicker', blur(H, .8) * .0045 + .0002 * fib, c, .68, meters=m)
@material
def Parchment():
    U, V = grid(512); s = 173; a, b = warp(U, V, .05, 4, s, 5); q = fbm(a, b, 3, 3, 6, s); vein = np.exp(-np.abs(fbm(a, b, 5, 5, 4, s + 1)) / .02) * smooth(fbm(U, V, 4, 4, 3, s + 2), 0, .5); f = fbm(U, V, 70, 70, 3, s + 3); spot = cover(fbm(U, V, 40, 40, 3, s + 4), .02, .03); c = ramp(np.clip(.55 + .6 * q + .12 * f, 0, 1), 'B08F5C', 'D0B583', 'E0CBA0', 'EADBB8'); c = tone(c, 1 - .10 * vein - .22 * spot); save('Parchment', .0018 * q + .0003 * vein + .00012 * f, c, .8, meters=.5)
@material
def Paper():
    U, V = grid(512); s = 183; r = rs(s); k = 2500; T = Strewn(512).lay(r.rand(k), r.rand(k), r.rand(k) * 6.3, r.uniform(.01, .04, k), .0011, r.rand(k), lambda a, b, i: 1 - b * b, r.normal(0, .5, k)); f = blur(T.H, .8); q = fbm(U, V, 3, 3, 5, s); c = ramp(np.clip(.55 + .4 * q + .15 * (f - .5) * T.on, 0, 1), 'C9BFA4', 'DBD3BC', 'E6E0CD'); save('Paper', .00012 * f + .0012 * fbm(U, V, 3, 3, 3, s + 1), c, .9, meters=.5)
if __name__ == '__main__': run()
