"""Wood: planed, old, painted, cut ends, boards. The grain runs along v."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *

def wood(u, v, s=1, rings=64, wave=.2, knots=5, knot=.013, fibre=1.):
    """The figure of a sawn board on any places. Gives late (dark part of a ring), fib (fibres, -1 to 1), kn (inside of a knot), near (around one), tone (of each ring), and the bent u."""
    r = rs(s + 3); kn = np.zeros_like(u); near = np.zeros_like(u); kt = np.zeros_like(u); push = np.zeros_like(u); kx, ky = spread(max(knots, 1), s + 9)
    for i in range(knots):
        k = knot * r.uniform(.45, 1.25); dx = (u - kx[i] + .5) % 1 - .5; dy = (v - ky[i] + .5) % 1 - .5; dx = dx + .004 * perlin(u, v, 25, 25, s + i); e = np.sqrt(dx * dx + (dy * .72) ** 2); w = np.sqrt(dx * dx + (dy * .3) ** 2)
        push -= dx * .8 * np.exp(-(w / (k * 2.1)) ** 2); m = 1 - smooth(e, k * .85, k * 1.05); kt = np.where(m > 0, e / k * 5 + .3 * perlin(u, v, 40, 40, s + 4), kt); kn = np.maximum(kn, m); near = np.maximum(near, np.exp(-(e / (k * 1.7)) ** 2))
    q = u + push; t = rings * (q + wave * fbm(q, v, 3, 1, 3, s, .32) + .012 * fbm(q, v, 14, 2, 3, s + 20)); t = t + .5 * fbm(q, v, rings // 6, 2, 2, s + 31)
    n = np.floor(t).astype(np.int64) % rings; f = t - np.floor(t); late = smooth(f, .1, .82) * (1 - smooth(f, .86, 1.)); thick = np.abs(t - np.roll(t, 1, 1)) * (u.shape[0] / 1024); late = mix(late, .4, smooth(thick, .3, .7)) # rings too close to be seen
    late *= .35 + .65 * pick(n, s); kl = .5 + .5 * np.sin(kt * TAU); late = mix(late, .45 + .4 * kl, kn); fq = q + .004 * fbm(q, v, 8, 2, 2, s + 40)
    fib = .6 * fbm(fq, v, 170, 5, 2, s + 50) + .4 * fbm(fq, v, 60, 3, 2, s + 51); return dict(late=late, fib=fib * fibre * (1 - .8 * kn), kn=kn, near=near, tone=pick(n + 500, s), q=fq, s=s)
KEPT = {}
def dashes(s, count, long, wide, bend=.02, n=1024):
    """Short lines along the grain, thin at their ends. long, wide: from and to, in shares of the picture."""
    if (k := (s, count, long, wide)) not in KEPT:
        r = rs(s); x, y = spread(count, s); t = r.rand(count); KEPT[k] = np.clip(Strewn(n).lay(x, y, r.normal(0, .02, count), long[0] + (long[1] - long[0]) * t ** 2, wide[0] + (wide[1] - wide[0]) * r.rand(count) * (.4 + .6 * t), 0, lambda a, b, i: np.clip((1 - a * a) * 1.15 - np.abs(b), 0, 1) * 1.8 * (.5 + .5 * t[i]), r.normal(0, bend, count)).H, 0, 1)
    return KEPT[k]
def pores(w, v, s, many=9000): return sample(dashes(s + 60, many, (.002, .010), (.0006, .0011)), w['q'], v) * (1.15 - .75 * w['late']) * (1 - w['kn'])
def cracks(w, v, s, many=60, long=(.02, .16), wide=(.0008, .0028)): return sample(dashes(s + 70, many, long, wide), w['q'] + .0022 * fbm(w['q'], v, 20, 14, 3, s + 71), v) * (1 - w['kn'])

def oak(u, v, s=1, cols=('5E4227', '8A6540', 'AD885C'), late='4A301A', worn=.5, many=9000, split=40, **k):
    w = wood(u, v, s, **k); p = pores(w, v, s, many); big = fbm(u, v, 3, 2, 4, s + 80); c = ramp(np.clip(.55 + .28 * big + .30 * w['fib'] + .16 * (w['tone'] - .5), 0, 1), *cols)
    c = mix(c, rgb(late), .66 * w['late']); c = mix(c, rgb(late) * .7, .5 * p); c = mix(c, rgb(late) * .8, .62 * w['kn'] + .28 * w['near'] * (1 - w['kn'])); ray = cover(perlin(w['q'], v, 70, 60, s + 90), .05, .05) * smooth(big, -.2, .5); c = mix(c, rgb(cols[2]) * 1.06, .3 * ray)
    cr = cracks(w, v, s, split); c = mix(c, rgb(late) * .35, .85 * cr); dirt = smooth(fbm(u, v, 5, 3, 5, s + 95), .12, .6); c = tone(c, 1 - .22 * dirt * worn)
    h = .00035 * w['late'] + .00022 * w['fib'] - .0004 * p - .003 * cr + .0009 * fbm(u, v, 7, 3, 2, s + 96) + .0005 * w['near'] - .0006 * smooth(w['kn'], .1, .5) * (1 - smooth(w['kn'], .5, .9))
    return c, h, .66 + .1 * w['late'] + .16 * p - .1 * worn * smooth(big, 0, .5) + .1 * dirt, w
def gray_wood(u, v, s=1, cols=('4C4740', '7C766B', 'A39C8F'), warm='7A5B3C', split=120, **k):
    """Long out in the rain: silver, split, the hard rings stand out."""
    w = wood(u, v, s, **k); cr = cracks(w, v, s, split); cr2 = cracks(w, v, s + 7, split * 7, (.01, .06), (.0005, .0012)); big = fbm(u, v, 3, 2, 4, s + 80); c = ramp(np.clip(.52 + .3 * big + .42 * w['fib'] + .2 * (w['tone'] - .5) + .08 * w['late'], 0, 1), *cols); c = tone(c, 1 - .3 * w['late'])
    c = mix(c, rgb(warm), .5 * smooth(fbm(u, v, 5, 2, 4, s + 81), .05, .6)); c = mix(c, rgb('57604A'), .28 * smooth(fbm(u, v, 6, 5, 5, s + 82), .22, .6)); c = mix(c, rgb('2B2620'), .55 * w['kn'] + .25 * w['near'] * (1 - w['kn'])); c = mix(c, rgb('17130F'), np.maximum(.88 * cr, .6 * cr2))
    h = .0011 * w['late'] + .0007 * w['fib'] - .005 * cr - .0018 * cr2 + .0015 * fbm(u, v, 6, 3, 3, s + 96) + .001 * w['near']; return c, h, .9 - .06 * w['late'], w

@material
def WoodOak():
    c, h, r, _ = oak(*grid(), 3); save('WoodOak', h, c, r, bump=1.5)
@material
def WoodDark():
    c, h, r, _ = oak(*grid(), 11, ('2B1A10', '46301F', '644731'), '1E120B', rings=60, knots=4); save('WoodDark', h, c, r - .06, bump=1.5)
@material
def WoodRed():
    c, h, r, _ = oak(*grid(), 23, ('5A3524', '83533B', 'A67658'), '482417', rings=80, wave=.16, knots=2); save('WoodRed', h, c, r - .1, bump=1.3)
@material
def WoodPale():
    c, h, r, _ = oak(*grid(), 31, ('A27B4C', 'C6A272', 'DDC094'), '94683A', rings=48, wave=.25, knots=7, many=3000, split=15, knot=.011); save('WoodPale', h, c, r, bump=1.3)
@material
def WoodOld():
    c, h, r, _ = gray_wood(*grid(), 41, rings=64, knots=6); save('WoodOld', h, c, r, bump=1.4)
@material
def WoodPainted():
    U, V = grid(); c, h, r, w = gray_wood(U, V, 51, ('57483A', '7E6A55', '9C876E'), rings=60, knots=5); a, b = warp(U, V, .012, 14, 5)
    p = .75 * fbm(a, b, 9, 3, 5, 52) + .5 * fbm(a, b, 40, 12, 4, 53) + .35 * w['fib'] + .5 * w['late']; m = cover(p, .87, .012); edge = np.clip(blur(m, 3) - .2, 0, 1) * m
    paint = np.stack([.88 + .05 * fbm(U, V, 4, 3, 5, 54) + .04 * fbm(w['q'], V, 90, 4, 3, 59)] * 3, -1) * np.array([1, .99, .97], F); paint = tone(paint, 1 - .10 * smooth(w['fib'], 0, .8) - .10 * smooth(fbm(U, V, 6, 4, 5, 58), .1, .6)); fine = np.abs(fbm(a, b, 34, 11, 3, 55)); fine = (1 - smooth(fine, .0, .03)) * smooth(fbm(U, V, 5, 4, 3, 56), -.1, .5); paint = mix(paint, rgb('7D6E5E'), .5 * fine)
    c = mix(c, paint, m); h = mix(h * 1.2, h * .35 + .0011 + .0005 * (1 - edge) + .0003 * fbm(U, V, 60, 9, 2, 57), m) - .0005 * fine * m; save('WoodPainted', h, c, mix(r, .55, m), bump=1.3, tint=.68)
@material
def WoodEnd():
    """Rings around two middles, at (0, 0) and at (0.25, 0.25) m."""
    U, V = grid(1024); a, b = warp(U, V, .016, 4, 3, 4); d = np.sqrt(np.sin(np.pi * a) ** 2 + np.sin(np.pi * b) ** 2) / np.pi; e = np.sqrt(np.cos(np.pi * a) ** 2 + np.cos(np.pi * b) ** 2) / np.pi; t = d * 100 + .35 * fbm(U, V, 6, 6, 4, 4); f = t - np.floor(t); n = np.floor(t).astype(int)
    late = smooth(f, .05, .85) * (1 - smooth(f, .88, 1)) * (.45 + .55 * pick(n, 5)); near = np.minimum(d, e); first = d < e
    sx, sy = np.where(first, np.sin(TAU * a), -np.sin(TAU * a)), np.where(first, np.sin(TAU * b), -np.sin(TAU * b)); ang = np.arctan2(sy, sx) / TAU + .5; flat = smooth(near, .02, .06)
    ray = perlin(ang, near, 90, 4, 6) * flat; r = rs(7); k = 18; m = np.arange(k) % 2 * .5; q = r.rand(k) * TAU; L = r.uniform(.03, .13, k) * (r.rand(k) > .3) + .025; o = L * r.uniform(.75, 1.25, k)
    split = np.clip(Strewn(1024).lay(m - np.sin(q) * o, m + np.cos(q) * o, q, L, r.uniform(.0012, .0030, k), 0, lambda a, b, i: np.clip((1 - a * a) * 1.1 - np.abs(b), 0, 1) * 1.6, r.normal(0, .05, k)).H, 0, 1); split = sample(split, U + .004 * fbm(U, V, 18, 18, 3, 8), V + .004 * fbm(U, V, 18, 18, 3, 9))
    saw = fbm(U * 1 + .0 * V, V, 3, 130, 2, 12); dots = cover(perlin(U, V, 250, 250, 13) - .5 * late, .14, .1); big = fbm(U, V, 3, 3, 4, 14); c = ramp(np.clip(.5 + .3 * big + .10 * ray + .12 * saw + .15 * (pick(n + 99, 5) - .5), 0, 1), '7C5733', 'A27A4C', 'C19A69')
    c = mix(c, rgb('63411F'), .62 * late); c = mix(c, rgb('5A3A1E'), .35 * dots); c = mix(c, rgb('4B2F18'), .5 * (1 - smooth(near, .004, .03))); c = mix(c, rgb('1D120A'), .9 * split); c = tone(c, 1 - .2 * smooth(fbm(U, V, 5, 5, 5, 15), .1, .5))
    save('WoodEnd', .0002 * late - .0022 * split + .00016 * saw - .0002 * dots + .00012 * ray, c, .82, meters=.5, bump=1.3)

def planks(meters, count, s, look, gap=.006, n=1024, ends=2, nails=True, uneven=.18, worn=.5):
    """Boards along v, side by side, with joints, nails and rounded edges."""
    U, V = grid(n); R = Rows(V, U, 1 + uneven * (rs(s).rand(count) * 2 - 1), [ends] * count, meters, s, .5); i = R.id; ou, ov = pick(i, s) * 5, pick(i, s + 1) * 5; k = meters
    c, h, r, w = look(U * k + ou + .0008 * fbm(U, V, 9, 9, 2, s), V * k + ov); e = R.edge + .0012 * fbm(U, V, 50, 20, 3, s + 2); on = smooth(e, gap * .35, gap * .6); rim = 1 - smooth(e, gap * .5, gap * 2.6); lean = (pick(i, s + 3) - .5) * (R.y - .5) * .006 + (pick(i, s + 4) - .5) * .004
    c = tone(c, .82 + .36 * pick(i, s + 5)); c = mix(c, c * np.array([1.06, .98, .88], F), pick(i, s + 6)); c = tone(c, 1 - .25 * rim); path = smooth(fbm(U, V, 3, 3, 4, s + 7), -.1, .5); c = tone(c, 1 + .10 * worn * path); c = mix(rgb('0E0A07') * np.ones_like(c), c, on); h = h * k * .6 + lean - .003 * rim ** 2 - .012 * (1 - on)
    if nails:
        long = R.sides; x = (R.y - .5); y = np.abs(np.abs(x) - .28) * (meters / count); q = np.hypot(y, long - .035) / .0068; m = 1 - smooth(q, .85, 1.05); c = tone(c, 1 - .5 * np.exp(-np.maximum(q - 1, 0) * 1.1) * (1 - m)); c = mix(c, ramp(level(fbm(U, V, 60, 60, 3, s + 8)), '1A1614', '4A3226'), m); h = h + m * (.0012 - .0012 * q * q); r = mix(r, .55, m)
    return c, h, r, R, (U, V)
@material
def Planks():
    c, h, r, _, _ = planks(2, 9, 61, lambda u, v: oak(u, v, 62, ('5C3D22', '83593A', '9F7751'), rings=50, knots=5)); save('Planks', h, c, r + .04, meters=2, bump=1.2)
if __name__ == '__main__': run()
