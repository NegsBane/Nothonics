"""Stone, walls, floors, plaster and roofs."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *

def face(u, v, s, cols=('6F695F', '8D867A', 'A9A294'), rough=1., spots=.35, stain=.5, lichen=.0, f=1):
    """The skin of a stone: clouds, grains, pits, stains. Color, height and pits (1 inside)."""
    a, b = warp(u, v, .03 / f, 4 * f, s); big = fbm(a, b, 3 * f, 3 * f, 5, s + 1); mid = fbm(a, b, 14 * f, 14 * f, 4, s + 2); fine = fbm(u, v, 90 * f, 90 * f, 3, s + 3, .7); grain = perlin(u, v, 260, 260, s + 4)
    pit = cover(fbm(u, v, 70 * f, 70 * f, 3, s + 5), .06, .05); c = ramp(np.clip(.5 + .42 * big + .24 * mid + .22 * fine, 0, 1), *cols); c = mix(c, c * np.array([1.07, 1., .88], F), smooth(fbm(a, b, 5 * f, 5 * f, 4, s + 6), -.2, .5))
    c = tone(c, 1 + spots * .22 * np.where(grain > .45, 1, np.where(grain < -.5, -1.2, 0))); c = tone(c, 1 - .24 * pit); drip = smooth(fbm(u, v, 7 * f, 2 * f, 5, s + 7), .1, .6); c = tone(c, 1 - .22 * stain * drip)
    if lichen: c = moss_spots(c, u, v, s + 8, lichen, f)
    return c, rough * (.0045 * big + .0022 * mid + .0011 * fine - .0022 * pit), pit
def moss_spots(c, u, v, s, much, f=1):
    """Flat round patches of lichen."""
    k = Cells(*warp(u, v, .006 / f, 30 * f, s), 9 * f, 9 * f, s, .9); size = .08 + .24 * pick(k.id, s) ** 2; on = (1 - smooth(k.d + .06 * fbm(u, v, 50 * f, 50 * f, 3, s + 1), size * .6, size)) * (pick(k.id, s + 1) < much * .7); col = np.where((pick(k.id, s + 2) > .4)[..., None], rgb('A3A488'), rgb('B59A55')); return mix(c, col * (.8 + .3 * smooth(k.d / size, 0, 1))[..., None], .42 * on * smooth(fbm(u, v, 110, 110, 2, s + 3), -.6, .1))
def moss(c, h, r, u, v, s, much, meters, cols=('28300F', '46502A', '6A7042'), thick=.006, where=None):
    """Cushions of moss that begin in the dents."""
    d = dents(h, .03 / meters * u.shape[0]) if where is None else where; q = .55 * d + .9 * fbm(u, v, 4, 4, 5, s + 1); on = cover(q, much, .16); f = int(60 * meters); k = Cells(*warp(u, v, .3 / f, f, s + 2), f, f, s + 3, 1.); puff = np.clip(1 - 1.3 * k.d ** 2, 0, 1); fuzz = fbm(u, v, int(150 * meters), None, 2, s + 4)
    m = ramp(np.clip(.15 + .6 * puff + .28 * fuzz + .25 * fbm(u, v, 5, 5, 3, s + 5) + .25 * (pick(k.id, s) - .5), 0, 1), *cols); edge = smooth(on, 0, .4); return mix(c, m, edge), h + edge * thick * (.35 + .5 * puff + .3 * fuzz), mix(r, .98, edge), edge
def joints(edge, wide, round_, rough=0): return smooth(edge + rough, wide * .5, wide * .5 + round_)

# ---------------------------------------------------------------- plain stones, to be put on models
def chisel(n, s, count, meters, turn=.7):
    r = rs(s); x, y = spread(count, s); return Strewn(n).lay(x, y, turn + r.normal(0, .16, count), r.uniform(.012, .03, count) / meters, r.uniform(.0028, .005, count) / meters, r.rand(count) * .3, lambda a, b, i: np.clip(1 - b * b, 0, 1) * np.clip(1.6 * (1 - a * a), 0, 1)).H
@material
def StoneCut():
    U, V = grid(); c, h, p = face(U, V, 3, ('7A7366', '968F80', 'B0A999'), .55, lichen=.05); m = chisel(1024, 5, 4200, 2); soft = smooth(fbm(U, V, 4, 4, 4, 6), -.35, .4); c = tone(c, 1 - .16 * m * soft); save('StoneCut', h - .0016 * m * soft, c, .86 + .06 * p, meters=2, bump=1.3)
@material
def StoneRough():
    U, V = grid(); a, b = warp(U, V, .02, 6, 3); c, h, p = face(U, V, 13, ('5F5A51', '7F796E', '9E978A'), 1., lichen=.12); k = facets(a, b, 11, 14) * .035 + facets(a, b, 26, 15) * .012; e = dents(k, 7); c = tone(c, 1 - .22 * np.maximum(e, 0) + .16 * np.maximum(-e, 0)); save('StoneRough', h + k, c, .92, meters=2)
@material
def StoneDark():
    U, V = grid(); a, b = warp(U, V, .02, 6, 23); c, h, p = face(U, V, 24, ('2C2C2E', '414143', '59585A'), .9, lichen=.04); k = facets(a, b, 9, 25) * .022 + facets(a, b, 24, 26) * .008; m = chisel(1024, 27, 2500, 2, -.6); e = dents(k, 7); c = tone(c, 1 - .2 * np.maximum(e, 0) + .28 * np.maximum(-e, 0) - .1 * m); save('StoneDark', h + k - .0012 * m, c, .8, meters=2)
@material
def StoneMossy():
    U, V = grid(); a, b = warp(U, V, .02, 6, 33); c, h, p = face(U, V, 34, ('55524A', '737065', '908C80'), 1., lichen=.2); k = facets(a, b, 10, 35) * .035 + facets(a, b, 26, 36) * .010; h = h + k; c, h, r, on = moss(c, h, .92, U, V, 37, .42, 2); save('StoneMossy', h, c, r, meters=2)
@material
def StonePale():
    U, V = grid(); a, b = warp(U, V, .012, 5, 43); c, h, p = face(U, V, 44, ('A79C85', 'C3B9A3', 'D8D0BD'), .6, spots=.12, stain=.7, lichen=.03); beds = fbm(a, b, 2, 26, 4, 45); c = tone(c, 1 + .07 * beds); r = rs(46); x, y = spread(500, 46)
    f = Strewn(1024).lay(x, y, r.rand(500) * 6.3, r.uniform(.002, .008, 500), r.uniform(.0015, .0045, 500), 0, lambda a, b, i: np.clip(1 - a * a - b * b, 0, 1) - .001, r.uniform(-.6, .6, 500)).H; c = tone(c, 1 - .2 * f); save('StonePale', h - .003 * f + .002 * beds, c, .88, meters=2, bump=1.2)
def marble(name, s, cols, vein, meters=2, fine='FFFFFF', much=1.):
    U, V = grid(); a, b = warp(U, V, .07, 3, s, 5); a2, b2 = warp(a, b, .02, 12, s + 1); big = fbm(a, b, 3, 2, 5, s + 2); c = ramp(np.clip(.55 + .6 * big + .1 * fbm(U, V, 40, 40, 3, s + 3), 0, 1), *cols)
    for f, w, k, q in ((2, .035, .8, 4), (4, .020, .6, 5), (9, .02, .38, 6)): x = np.abs(perlin(a2 + .35 * b2 * 0, b2, f, f, s + q)); m = smooth(fbm(U, V, 4, 4, 3, s + q + 9), -.35, .4); c = mix(c, rgb(vein), k * much * m * (np.exp(-x / w) * .75 + .25 * np.exp(-x / (w * 5)))); 
    x = np.abs(perlin(a, b, 5, 5, s + 12)); c = mix(c, rgb(fine), .5 * np.exp(-x / .012) * smooth(big, -.3, .3)); worn = smooth(fbm(U, V, 5, 5, 5, s + 13), -.1, .5); c = tone(c, 1 - .05 * worn); save(name, .0006 * fbm(U, V, 6, 6, 3, s + 14) + .0001 * fbm(U, V, 80, 80, 2, s), c, .22 + .22 * worn + .05 * fbm(U, V, 30, 30, 3, s), meters=meters)
@material
def Marble(): marble('Marble', 53, ('BDB9B2', 'D6D3CC', 'E4E2DC'), '6F6C6E')
@material
def MarbleDark(): marble('MarbleDark', 63, ('121614', '1E2523', '323B37'), '7F8B82', fine='A9B0A6', much=.75)

# ---------------------------------------------------------------- walls
def blocks(n, meters, heights, counts, s, cols, joint=.014, round_=.02, mortar='7E776A', depth=.016, uneven=.3, rough=1., tint=.30, chipped=1., lichen=.06, cut=0, warpy=.004, shifts=None):
    U, V = grid(n); a, b = U + warpy / meters * 2 * fbm(U, V, 10, 10, 4, s), V + warpy / meters * 2 * fbm(U, V, 10, 10, 4, s + 1); R = Rows(a, b, heights, counts, meters, s, uneven, shifts); i = R.id; q = pick(i, s); w = pick(i, s + 1); ou, ov = pick(i, s + 2), pick(i, s + 3)
    c, h, p = face(U + ou, V + ov, s + 4, cols, rough, lichen=lichen, f=max(1, int(meters / 2))); chip = .010 * chipped * smooth(fbm(U, V, 18, 18, 4, s + 5), .05, .6); e = R.edge - chip + .002 * fbm(U, V, 60, 60, 2, s + 6)
    on = joints(e, joint, .005); dome = smooth(e, joint * .5, joint * .5 + round_); lean = ((pick(i, s + 7) - .5) * (R.x - .5) + (pick(i, s + 8) - .5) * (R.y - .5)) * .012 * rough; c = tone(c, 1 - tint / 2 + tint * q); c = mix(c, c * np.array([1.10, .97, .82], F), .8 * w); c = tone(c, 1 - .20 * (1 - smooth(e, joint * .5, joint * .5 + round_ * 1.6)) + .10 * dome * (1 - smooth(e, joint * .5 + round_, joint * .5 + round_ * 2.5)))
    if cut: m = chisel(n, s + 9, int(1100 * meters * meters), meters, .8); c = tone(c, 1 - .12 * m); h = h - cut * m
    g = fbm(U, V, 110, 110, 3, s + 10); m = tone(np.ones_like(c) * rgb(mortar), 1 + .18 * g + .22 * fbm(U, V, 7, 7, 4, s + 11)); h = depth * .5 * dome + depth * .5 * on + on * (h + lean + (pick(i, s + 12) - .5) * .006) + (1 - on) * (.0012 * g + .002 * fbm(U, V, 16, 16, 3, s + 13)); return mix(m, c, on), h, mix(.97, .88, on), R, on, U, V
WALL = dict(heights=(.36, .26, .33, .24, .38, .3), counts=(3, 5, 4, 6, 3, 5), s=73, cols=('756E62', '918A7C', 'ABA495'), cut=.0011)
@material
def StoneBlocks(): c, h, r, *_ = blocks(1024, 2, **WALL); save('StoneBlocks', h, c, r, meters=2, bump=1.1)
@material
def StoneBlocksMossy():
    c, h, r, R, on, U, V = blocks(1024, 2, **{**WALL, 's': 83, 'cols': ('625E54', '7F7A6D', '9A9588'), 'lichen': .3}); d = .9 * (1 - on) + .5 * smooth(R.y, .75, 1.) + .2 * dents(h, 12); c, h, r, _ = moss(c, h, r, U, V, 84, .30, 2, where=d * 1.5); save('StoneBlocksMossy', h, c, r, meters=2, bump=1.1)
def rubble(n, meters, f, s, cols, joint=.10, mortar='857D6E', depth=.05, jitter=.75, aspect=1.35, round_=.32, tint=.4, rough=1., warpy=.012):
    U, V = grid(n); a, b = warp(U, V, warpy, 9, s, 4); K = Cells(a, b, f, int(f * aspect), s, jitter); i = K.id; ou, ov = pick(i, s + 2), pick(i, s + 3); c, h, p = face(U + ou, V + ov, s + 4, cols, rough, lichen=.1, f=max(1, int(meters / 2)))
    size = meters / f; e = K.edge + .02 * fbm(U, V, 40, 40, 3, s + 5) - .05 * pick(i, s + 6); on = smooth(e, joint * .5, joint * .5 + .035); t = np.clip((e - joint * .5) / round_, 0, 1); dome = np.sqrt(1 - (1 - t) ** 2); lean = ((pick(i, s + 7) - .5) * K.x + (pick(i, s + 8) - .5) * K.y) * depth * .9
    c = tone(c, 1 - tint / 2 + tint * pick(i, s)); c = mix(c, c * np.array([1.13, .96, .78], F), pick(i, s + 1) ** 2); c = tone(c, .78 + .22 * smooth(t, 0, .5)); k = facets(U + ou, V + ov, int(f * 2.5), s + 9) * size * .12 * rough
    g = fbm(U, V, 100, 100, 3, s + 10); m = tone(np.ones_like(c) * rgb(mortar), 1 + .2 * g + .2 * fbm(U, V, 7, 7, 4, s + 11)); h = on * (depth * (.25 + .75 * dome) + lean + h * .7 + k + (pick(i, s + 12) - .5) * depth * .3) + (1 - on) * (.0015 * g); return mix(m, c, on), h, mix(.97, .87, on), K, on, U, V
@material
def StoneRubble(): c, h, r, *_ = rubble(1024, 2, 8, 93, ('69635A', '88816F', 'A59D8B')); save('StoneRubble', h, c, r, meters=2)
@material
def Cobbles():
    c, h, r, K, on, U, V = rubble(1024, 2, 15, 103, ('57544F', '75716A', '928D84'), .12, '4B4336', .035, .62, 1.0, .42, .35, .5, .006); shine = on * smooth(K.edge, .2, .45); save('Cobbles', h, tone(c, 1 + .06 * shine), r - .22 * shine, meters=2)
@material
def Flagstones(): c, h, r, *_ = blocks(1024, 2, (.4, .3, .36, .46, .34), (4, 5, 3, 4, 5), 113, ('6B665D', '89837A', 'A59F94'), .016, .016, '4F4739', .014, .4, .8, .32, 1.4, .08, 0, .008); save('Flagstones', h, c, r - .06, meters=2, bump=1.1)
def bricks(n, meters, rows, count, s, cols, mortar, joint=.012, tint=.45, flaws=1.):
    U, V = grid(n); a, b = U + .002 / meters * fbm(U, V, 30, 30, 3, s), V + .003 / meters * fbm(U, V, 14, 14, 3, s + 1); R = Rows(a, b, [1] * rows, [count] * rows, meters, s, .08, [.5 * (k % 2) / count + .1 for k in range(rows)]); i = R.id; ou, ov = pick(i, s + 2), pick(i, s + 3)
    fine = fbm(U + ou, V + ov, 60, 60, 4, s + 4, .6); mid = fbm(U + ou, V + ov, 14, 20, 3, s + 5); q = pick(i, s + 6); c = ramp(np.clip(q * .8 + .1 + .2 * mid + .2 * fine, 0, 1), *cols); burnt = pick(i, s + 7) > .9; c = tone(c, np.where(burnt, .55, 1.)); chip = .009 * flaws * smooth(fbm(U + ou, V, 24, 24, 4, s + 8), .15, .6)
    pit = cover(fbm(U, V, 90, 90, 3, s + 9), .08, .05); e = R.edge - chip + .0018 * fbm(U, V, 70, 70, 2, s + 10); on = joints(e, joint, .003); dome = smooth(e, joint * .5, joint * .5 + .012); g = fbm(U, V, 120, 120, 3, s + 11); m = tone(np.ones_like(c) * rgb(mortar), 1 + .2 * g + .16 * fbm(U, V, 6, 6, 4, s + 12)); smear = cover(fbm(U, V, 9, 9, 5, s + 13), .12 * flaws, .1); c = mix(c, m, .55 * smear * smooth(g, -.4, .3)); c = tone(c, 1 - .3 * pit - .15 * (1 - dome))
    lean = ((pick(i, s + 14) - .5) * (R.x - .5) + (pick(i, s + 15) - .5) * (R.y - .5)) * .006; h = on * (.005 + .004 * dome + lean + .0012 * fine - .002 * pit + .001 * mid + (pick(i, s + 16) - .5) * .003) + (1 - on) * .0014 * g; c = mix(m, c, on); return tone(c, 1 - .18 * smooth(fbm(U, V, 5, 3, 5, s + 17), .05, .55)), h, .92, R, on, U, V
@material
def Brick(): c, h, r, *_ = bricks(1024, 1.5, 18, 6, 123, ('6E3323', '8E4630', 'A7603F', 'B0785A'), '9B9282'); save('Brick', h, c, r, meters=1.5, bump=1.1)
def plaster(U, V, s, cols, meters=2):
    a, b = warp(U, V, .03, 5, s); big = fbm(a, b, 3, 3, 5, s + 1); r = rs(s); k = 900; x, y = spread(k, s); T = Strewn(U.shape[0]).lay(x, y, r.rand(k) * 6.3, r.uniform(.05, .12, k) / meters, r.uniform(.03, .06, k) / meters, r.rand(k) * .6, lambda a, b, i: np.clip(1 - a * a - b * b, 0, 1) ** .5 * .5 + .25 * b - .02, r.uniform(-.4, .4, k)); t = blur(T.H, 2.5) # strokes of a trowel
    fine = fbm(U, V, 100, 100, 3, s + 2); c = ramp(np.clip(.5 + .4 * big + .16 * (t - .8) + .1 * fine, 0, 1), *cols); return c, .0035 * t + .003 * fbm(U, V, 6, 6, 3, s + 3) + .0005 * fine
@material
def Plaster(): U, V = grid(); c, h = plaster(U, V, 133, ('BFB299', 'D0C5AD', 'DED5C1')); c = tone(c, 1 - .10 * smooth(fbm(U, V, 7, 2, 5, 134), .1, .6)); save('Plaster', h, c, .93, meters=2)
@material
def PlasterOld():
    """Has cracks, and in places it has come off the bricks."""
    U, V = grid(); c, h = plaster(U, V, 143, ('A89A80', 'C0B296', 'D2C7AF')); a, b = warp(U, V, .012, 16, 144, 4); q = fbm(a, b, 4, 4, 5, 145); off = cover(q, .13, .012); near = cover(q, .24, .2); K = Cells(*warp(U, V, .025, 8, 146, 4), 6, 6, 147, .95); cr = (1 - smooth(K.edge, .004, .022)) * smooth(fbm(U, V, 5, 5, 3, 148), -.05, .35) * (1 - off)
    bc, bh, _, *_ = bricks(1024, 2, 24, 8, 149, ('6E3A2A', '8B5038', 'A06A4C'), '91866F', flaws=1.4); c = tone(c, 1 - .16 * smooth(fbm(U, V, 8, 2, 5, 150), .0, .5)); c = mix(c, c * rgb('D8C8A4') * 1.05, near); c = mix(c, rgb('4B4132'), .8 * cr); rim = np.clip(blur(off, 5) - .12, 0, 1) * (1 - off); c = mix(c, rgb('DDD3BE'), .5 * rim); save('PlasterOld', mix(h + .014 - .003 * cr + .002 * near, bh * .8, off), mix(c, bc * .92, off), .93, meters=2)

# ---------------------------------------------------------------- roofs: v goes up the slope
def lapped(n, meters, rows, count, s, thick, wide=1.0, jitter=.25, below=.35):
    """Tiles that lie over each other: x 0 to 1 across, y 0 at the lower end that is seen, edge: to the sides in meters."""
    U, V = grid(n); b = V * rows; j = np.floor(b).astype(np.int32); best = None
    for up in (1, 0, -1): # the lower ends hang down or stop short by chance: the row above or below may be seen here
        jj = j + up; st = .5 * (jj % 2) + pick(jj % rows, s) * jitter * .3; a = U * count + st + .01 * perlin(U, V, 20, 20, s); i = np.floor(a).astype(np.int32) % count; t = (jj % rows) * count + i; low = (pick(t, s + 1) - .5) * jitter; y = b - jj - low; x = a - np.floor(a); w = 1 - (1 - wide) * (.5 + pick(t, s + 2))
        cur = dict(id=t, x=x, y=y, edge=(np.minimum(x, 1 - x) - (1 - w) * .5) * meters / count)
        if best is None: best = cur; top = y >= 0
        else: best = {k: np.where(top, best[k], cur[k]) for k in cur}; top = top | (y >= 0)
    best['h'] = thick * (1 - .85 * np.clip(best['y'], 0, 1.4) / 1.2); return best, U, V
@material
def RoofTile():
    """Flat clay tiles with a round lower end."""
    n, m, rows, cnt, s = 1024, 2, 12, 12, 153; U, V = grid(n); b = V * rows; j = np.floor(b).astype(np.int32); D = {}
    for up in (2, 1, 0):
        jj = j + up; a = U * cnt + .5 * (jj % 2) + .008 * perlin(U, V, 16, 16, s); i = np.floor(a).astype(np.int32) % cnt; t = (jj % rows) * cnt + i; x = a - np.floor(a) - .5 + (pick(t, s + 1) - .5) * .05; low = (pick(t, s + 2) - .5) * .16; y = b - jj - low + .55 * 1 + (pick(t, s + 3) - .5) * .35 * x
        e = np.minimum(.485 - np.abs(x), 9) * m / cnt; r = np.hypot(x, np.minimum(y - .40, 0) * .95 * cnt / rows * 1.0); d = np.minimum(e, (.485 - r) * m / cnt); on = (d > 0) & (y > -.6)
        if not D: D = dict(id=t, x=x, y=y, d=np.where(on, d, 0), on=on, h=np.zeros_like(U)); lay = np.where(on, 2, 0)
        else: q = ~D['on'] & on; D = {k: np.where(q, v, D[k]) for k, v in dict(id=t, x=x, y=y, d=d, on=on | D['on'], h=D['h']).items()}
    i = D['id']; ou, ov = pick(i, s + 4), pick(i, s + 5); fine = fbm(U + ou, V + ov, 70, 70, 4, s + 6, .6); mid = fbm(U + ou, V + ov, 9, 9, 4, s + 7); c = ramp(np.clip(.1 + .75 * pick(i, s + 8) + .3 * mid + .2 * fine, 0, 1), '6B3324', '8A4630', 'A55C3D', 'B27B58'); c = tone(c, 1 - .3 * (1 - smooth(D['d'], 0, .012)) * .8); wear = smooth(D['y'], .0, 1.3); c = tone(c, 1.06 - .22 * wear)
    h = .016 * (1 - np.clip(D['y'], 0, 1.6) * .55) - .006 * (1 - smooth(D['d'], 0, .007)) - .003 * (2 * D['x']) ** 2 + .0012 * fine + .002 * mid + (pick(i, s + 9) - .5) * .006; h = np.where(D['on'], h, -.012); c = np.where(D['on'][..., None], c, rgb('1E1613')); c = moss_spots(c, U, V, s + 10, .25); c, h, r, _ = moss(c, h, .88, U, V, s + 11, .07, m, where=dents(h, 10)); save('RoofTile', h, c, r, meters=m)
@material
def RoofSlate():
    D, U, V = lapped(1024, 2, 12, 9, 163, .018, .97, .28); i = D['id']; s = 163; ou, ov = pick(i, 1), pick(i, 2); a, b = warp(U + ou, V + ov, .02, 8, s); split = facets(a, b, 22, s + 1); fine = fbm(U + ou, V + ov, 60, 60, 4, s + 2); e = D['edge'] + .004 * fbm(U, V, 50, 50, 3, s + 3); on = smooth(e, .001, .004); low = 1 - smooth(D['y'] + .05 * fbm(U, V, 40, 10, 3, s + 4), 0, .06)
    c = ramp(np.clip(.1 + .8 * pick(i, 3) + .2 * fine + .25 * split, 0, 1), '34383F', '4C525A', '636A70', '6F6C66'); c = mix(c, rgb('6B5542'), .4 * (pick(i, 4) > .82) * smooth(fbm(a, b, 6, 6, 4, s + 5), -.3, .4)); c = tone(c, 1 - .22 * low); c = moss_spots(c, U, V, s + 6, .3); h = D['h'] + .004 * split + .0009 * fine - .003 * low + (pick(i, 5) - .5) * .004; save('RoofSlate', np.where(on > .5, h, h - .008), mix(rgb('15161A'), c, on), .72 - .1 * smooth(fine, 0, .5), meters=2)
@material
def RoofShingle():
    import MatWood
    D, U, V = lapped(1024, 2, 10, 15, 173, .022, .93, .34); i = D['id']; s = 173; c, h, r, w = MatWood.gray_wood(U * 2 + pick(i, 1) * 3, V * 2 + pick(i, 2) * 3, s, ('4A4239', '796E60', '9C9080'), '7E5434', rings=50, knots=3, split=60); e = D['edge'] + .002 * fbm(U, V, 60, 20, 3, s + 1); on = smooth(e, .0005, .004); low = 1 - smooth(D['y'] + .04 * perlin(U, V, 90, 10, s + 2), 0, .05)
    c = tone(c, .72 + .5 * pick(i, 3)); c = mix(c, c * np.array([1.18, .98, .8], F), pick(i, 4)); c = tone(c, 1 - .35 * low - .15 * smooth(D['y'], .5, 1.1)); H = D['h'] + h + (pick(i, 5) - .5) * .008 + (pick(i, 6) - .5) * .012 * (D['x'] - .5); H = np.where(on > .5, H, H - .012); c = mix(rgb('120F0C'), c, on); c, H, r, _ = moss(c, H, .92, U, V, s + 7, .08, 2, where=dents(H, 10)); save('RoofShingle', H, c, r, meters=2)
def thatch(n, meters, s, rows, cols, count=16000):
    r = rs(s); x = r.rand(count); lay = np.sort(r.rand(count))[::-1]; y = (np.floor(lay * rows) + r.beta(1.2, 2.5, count)) / rows; L = r.uniform(.07, .16, count) / meters; T = Strewn(n); T.lay(x, y + L * .8, r.normal(0, .07, count), L, r.uniform(.0025, .0045, count) / meters, r.rand(count) * .6 - 1.2 * (y * rows % 1), lambda a, b, i: (1 - b * b) * .3 + .5 - .55 * a, r.normal(0, .05, count)); return T
@material
def RoofThatch():
    U, V = grid(); s = 183; T = thatch(1024, 2, s, 5, None); i = np.maximum(T.id, 0); c = ramp(np.clip(.05 + .9 * pick(i, 1) + .15 * fbm(U, V, 4, 4, 4, s), 0, 1), '5B4A30', '8A7247', 'AB9160', 'C2AB7C'); H = blur(T.H, .7); d = dents(H, 9); c = tone(c, 1 - .5 * np.maximum(d, 0)); c = tone(c, 1 - .24 * (T.b ** 2)); c = np.where(T.on[..., None], c, rgb('2A2014')); c = mix(c, rgb('6E6858'), .4 * smooth(fbm(U, V, 5, 3, 5, s + 1), .0, .5)); H = H * .022; c, H, r, _ = moss(c, H, .95, U, V, s + 2, .05, 2, where=d); save('RoofThatch', H, c, r, meters=2)
if __name__ == '__main__': run()
