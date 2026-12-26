"""Walls in three versions each. All versions of one have the same average color."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *
from MatStone import face, moss, blocks, rubble, plaster, bricks, chisel
from MatRock import granite, cliff, crystal
import MatWood, MatGround
N = 1024
def versions(name, *each, **common):
    for k, f in enumerate(each):
        def one(f=f, k=k): h, c, r, *more = f(); save(f'{name}_{k + 1}', h, c, r, **{**dict(meters=2, bump=1.), **common, **(more[0] if more else {})})
        one.__name__ = f'{name}_{k + 1}'; material(one)
def damp(t, mean, green=0., wet=0., s=0, thick=.005):
    """Stains that run down, moss in the joints, wet places."""
    c, h, r, R, on, U, V = t; run = smooth(fbm(U, V, 13, 2, 5, s + 70), .02, .5); c = tone(c, 1 - .20 * run); w = wet * smooth(fbm(U, V, 7, 2, 4, s + 71), -.05, .4); c = tone(c, 1 - .28 * w); r = mix(r, .28, w)
    if green: c, h, r, _ = moss(c, h, r, U, V, s + 72, green, 2, ('27301A', '48552A', '6A7640'), thick, where=1.1 * (1 - on) + .5 * run + .2 * dents(h, 12))
    return h, c, r, dict(mean=mean)
M = dict(joint=.014, round_=.02, cut=.0011, lichen=.06); MC = ('7C7466', '989081', 'B2AA9A')
versions('Wall_Masonry', lambda: damp(blocks(N, 2, (.36, .26, .33, .24, .38, .3), (3, 5, 4, 6, 3, 5), 3, MC, **M), '918879', s=3), lambda: damp(blocks(N, 2, (1,) * 6, (4,) * 6, 13, MC, uneven=.05, shifts=(0, .125) * 3, **{**M, 'round_': .045, 'depth': .03, 'cut': .0016, 'joint': .012}), '918879', s=13), lambda: damp(blocks(N, 2, (.3, .2, .34, .22, .26, .2, .3), (4, 6, 3, 5, 4, 7, 4), 23, MC, uneven=.5, rough=1.6, chipped=2.2, mortar='8A806F', warpy=.008, **{**M, 'joint': .022}), '918879', .05, s=23))
D = dict(joint=.018, mortar='3E3A33', rough=1.5, chipped=2., lichen=.04, tint=.36); DC = ('4F4B45', '6A655C', '868074')
versions('Wall_Dungeon', lambda: damp(blocks(N, 2, (.5, .42, .56, .46), (3, 4, 3, 4), 33, DC, round_=.035, depth=.026, **D), '5C574E', .08, .6, 33), lambda: damp(blocks(N, 2, (.3, .36, .28, .34, .3, .4), (5, 4, 6, 4, 5, 4), 43, DC, round_=.022, uneven=.45, **D), '5C574E', .16, .8, 43), lambda: damp(rubble(N, 2, 6, 53, DC, .08, '3E3A33', .05, .85, 1.4, .2, .4), '5C574E', .10, .5, 53))
TC = ('4F3520', '7A5433', '9C734A')
def timber(s, count, look, ends=1, beams=0, **k):
    """Upright boards; beams: rails across, with nails."""
    c, h, r, R, (U, V) = MatWood.planks(2, count, s, look, ends=ends, nails=not beams, **k)
    if beams:
        t = V * beams; y = np.abs(t - np.floor(t) - .5) / beams * 2; y = y + .003 * fbm(U, V, 12, 4, 3, s + 20); on = 1 - smooth(y, .080, .086); bc, bh, br, _ = look(V + .31, U * 2 + .17); e = np.clip((.083 - y) / .012, 0, 1); shadow = np.exp(-np.maximum(y - .084, 0) / .018) * (1 - on); c = tone(c, 1 - .45 * shadow); c = mix(c, tone(bc, .92 * (.72 + .28 * smooth(e, 0, 1))), on); h = mix(h, .045 - .008 * (1 - e) ** 2 + bh, on); r = mix(r, br, on)
        x = (U * count) % 1 - .5; x2 = x / count * 2; q = np.hypot(x2 - .035, y * np.sign(np.sin(np.floor(U * count) * 2.4 + .1)) - .02) / .011; m = 1 - smooth(q, .85, 1.05); c = mix(tone(c, 1 - .35 * np.exp(-np.maximum(q - 1, 0) * 1.2) * on), ramp(level(fbm(U, V, 50, 50, 3, s + 21)), '1C1917', '4C382A'), m); h = h + m * .006 * (1 - np.clip(q, 0, 1) ** 2); r = mix(r, .55, m)
    return h, c, r + .03, dict(mean='74522F')
def logs(s, count=8):
    """Whole trunks, one on the other, with moss and clay between them."""
    U, V = grid(N); t = V * count + .10 * fbm(U, V, 3, 4, 3, s); j = np.floor(t); y = (t - j) * 2 - 1; j = j.astype(int) % count; dome = np.sqrt(np.clip(1 - y * y, 0, 1)); c, h, r, w = MatWood.oak(np.arcsin(np.clip(y, -1, 1)) * .10 + pick(j, s) * 3, U * 2 + pick(j, s + 1) * 3, s + 2, TC, rings=48, knots=7, split=130); c = tone(c, (.82 + .3 * pick(j, s + 3)) * (.45 + .55 * smooth(dome, .1, .75))); on = smooth(dome, .30, .42); f = fbm(U, V, 70, 50, 4, s + 4); mud = ramp(np.clip(.5 + .7 * f, 0, 1), '6A5A42', '8C7A5C', 'A5946F'); c = mix(mud, c, on); return mix(.035 + .004 * f, .125 * dome + h, on) * .7, c, mix(.96, r, on), dict(mean='74522F')
versions('Wall_Timber', lambda: timber(63, 9, lambda u, v: MatWood.oak(u, v, 64, TC, rings=50, knots=6, split=80), 1, 2, uneven=0.), lambda: logs(73), lambda: timber(83, 11, lambda u, v: MatWood.gray_wood(u, v, 84, ('4A3A28', '7A624A', 'A08A6C'), '7E522C', rings=50, knots=6, split=90), 2, uneven=.4, gap=.009))
def plates(s, cols, rows, rust=.16, straps=False, turned=False):
    """Iron sheets with rivets along their edges."""
    U, V = grid(N); st = .5 * (np.floor(V * rows).astype(int) % 2) * turned; a = U * cols + st; b = V * rows; i, j = np.floor(a).astype(int) % cols, np.floor(b).astype(int); id = j * cols + i; x, y = (a - np.floor(a) - .5) / cols * 2, (b - j - .5) / rows * 2; hx, hy = 1 / cols, 1 / rows; dx, dy = hx - np.abs(x), hy - np.abs(y); e = np.minimum(dx, dy); on = smooth(e, .0015, .005);
    K = Cells(*warp(U, V, .01, 16, s), 26, 26, s, 1.); ham = blur(np.clip(K.d, 0, .7) ** 2, 1.5) * .004; big = fbm(*warp(U, V, .03, 5, s), 4, 4, 6, s + 1); f = fbm(U, V, 100, 100, 3, s + 2); bulge = .006 * fbm(U + pick(id, 1), V + pick(id, 2), 4, 4, 3, s + 3); px, py = hx * 2 / max(2, round(hx * 2 / .12)), hy * 2 / max(2, round(hy * 2 / .12)); rx = np.abs((x + hx) / px % 1 - .5) * px; ry = np.abs((y + hy) / py % 1 - .5) * py; q = np.minimum(np.hypot(rx, dy - .028), np.hypot(ry, dx - .028)) / .0115; m = 1 - smooth(q, .9, 1.02); dome = np.sqrt(np.clip(1 - q * q, 0, 1))
    h = on * (.006 + bulge * smooth(e, 0, .1) + ham) + .007 * dome * m; run = 0
    for k, w in ((8, .6), (22, .35), (50, .2)): run = run + w * np.roll(np.exp(-np.maximum(q - 1, 0) * 1.3) * (q > .9), -k, 0)
    run = blur(run, 1.2, 9); d = dents(h, 12); rusty = cover(.9 * big + .5 * d + .9 * run + .25 * f + .5 * (1 - smooth(e, 0, .012)), rust, .22); c = ramp(np.clip(.5 + .4 * big - .2 * d + .1 * f + .3 * (pick(id, 5) - .5), 0, 1), '46484C', '64676C', '86898D'); g = ramp(np.clip(.5 + .5 * fbm(U, V, 30, 30, 4, s + 6) + .2 * f, 0, 1), '38241A', '5E3E2A', '7E583A'); c = tone(c, .55 + .45 * on); return h + rusty * .0006 * f, mix(c, g, rusty * .92), mix(np.clip(.42 + .16 * big + .1 * f, .2, 1), .9, rusty), dict(metal=1 - rusty, mean='5E5C5B', bump=1.2)
versions('Wall_Iron', lambda: plates(93, 2, 2), lambda: plates(103, 2, 3, .22, turned=True), lambda: plates(113, 4, 2, .30))
RC = ('5C5449', '7B7163', '9A907F')
def rough(t, s, green=.08): U, V = grid(N); c, h = t(U, V); c, h, r, _ = moss(c, h, .92, U, V, s + 60, green, 2, thick=.006) if green else (c, h, .92, 0); return h, c, r, dict(mean='766C5D', bump=.95)
versions('Wall_Rock', lambda: rough(lambda U, V: granite(U, V, 123, RC, deep=1.2, lichen=.2, speck=.6), 123, 0), lambda: rough(lambda U, V: cliff(U, V, 133, RC, 8, .15), 133, .05), lambda: rough(lambda U, V: granite(U, V, 143, RC, deep=1.5, lichen=.35, speck=.5), 143, .13))
def roots(s, thick=26, thin=150, green=.12):
    """Roots that come out of the rock and creep down over it, the thin ones over and under the thick."""
    U, V = grid(N); c, h = granite(U, V, s, RC, deep=.8, lichen=.1, speck=.5); r = rs(s); T = Strewn(N, -9.)
    def creep(count, wide, steps, z, wander, step=.022):
        x, y, t = r.rand(count), r.rand(count), r.normal(0, .35, count); w0 = r.uniform(*wide, count)
        for k in range(steps): q = k / steps; w = w0 * (1 - .75 * q); t = t * .86 + r.normal(0, wander, count); L = step * .75; T.lay(x, y, t, L, w, z * w * N / 10, lambda a, b, i: np.sqrt(np.clip(1 - b * b, 0, 1)) * w[i] * N / 10); x = x + np.sin(t) * step; y = y - np.cos(t) * step
    creep(thick, (.009, .020), 34, .0, .24); mid = T.count; creep(thin, (.0022, .0060), 26, .9, .36); H = blur(np.where(T.on, T.H, 0), .8) * 10 / N * 2; f = fbm(U, V, 90, 60, 4, s + 9, .6); i = T.id; fib = np.sin(T.b * 9 + 3 * fbm(U, V, 20, 20, 3, s + 10)); rc = ramp(np.clip(.35 + .4 * pick(i // 26, s) + .25 * f + .12 * fib - .3 * np.abs(T.b) ** 3, 0, 1), '3A2A1C', '644C34', '8C7252', 'A58D69'); near = np.clip(blur(T.on.astype(F), 9), 0, 1); c = tone(c, 1 - .55 * near); c, h, rr, _ = moss(c, h, .93, U, V, s + 11, green, 2, where=near * 2 + .8 * dents(h, 12)); c = np.where(T.on[..., None], rc, c); return np.where(T.on, np.maximum(h, 0) * .3 + .012 + H * .9 + .0012 * f, h), c, np.where(T.on, .88, rr), dict(mean='6A5D4B')
versions('Wall_Roots', lambda: roots(153), lambda: roots(163, 44, 90, .06), lambda: roots(173, 14, 260, .20))
def warped(s, kind):
    """Stone that magic has turned: it flows, and light runs through it."""
    U, V = grid(N); a, b = U, V
    for k, (f, m) in enumerate(((2, .16), (4, .07), (9, .025))): a, b = warp(a, b, m, f, s + k * 5, 2)
    big = fbm(a, b, 3, 3, 5, s + 20); vein = np.abs(fbm(a, b, 4, 4, 3, s + 21)); bands = np.sin((a * 9 + 1.4 * big + b * 3 * 0) * TAU) * .5 + .5; f = fbm(U, V, 60, 60, 4, s + 22)
    if kind == 0: h = .030 * bands + .02 * big; line = np.exp(-vein / .020)
    elif kind == 1: K = Cells(a, b, 9, 9, s + 23, 1.); h = .040 * smooth(K.edge, 0, .35) - .02 * np.clip(1 - 3 * K.d, 0, 1); line = np.maximum(np.exp(-K.edge / .03) * .8 * smooth(big, -.35, .2), np.clip(1 - 5 * K.d, 0, 1) * (pick(K.id, s) > .55)); bands = .5 + .5 * np.cos(K.d * 22)
    else: q = facets(a, b, 9, s + 24); h = .10 * q + .012 * bands; line = np.exp(-np.abs(fbm(a, b, 6, 6, 2, s + 25)) / .014) * smooth(big, -.3, .2)
    c = ramp(np.clip(.42 + .32 * (bands - .5) + .35 * big + .10 * f, 0, 1), '231A36', '43315F', '66508A', '7D7FA6'); c = mix(c, rgb('B49BE0'), np.clip(line, 0, 1) * .75); glow = np.clip(line * (.65 + .5 * fbm(U, V, 5, 5, 3, s + 26)), 0, 1); return h + .0012 * f, c, np.clip(.38 + .2 * f + .15 * (1 - bands), .1, 1), dict(heat=np.stack([glow ** 1.5 * .75, glow ** 2 * .7, glow], -1), emissive=[.55, .3, 1.], mean='4E3D70')
versions('Wall_Warped', lambda: warped(183, 0), lambda: warped(193, 1), lambda: warped(203, 2))
def panes(s, kind):
    """Small panes in lead. Tints and thickness differ from pane to pane."""
    U, V = grid(N); a, b = warp(U, V, .0015, 20, s, 2)
    if kind == 0: p, q = a * 6 + b * 4, a * 6 - b * 4; i, j = np.floor(p), np.floor(q); x, y = p - i - .5, q - j - .5; e = (.5 - np.maximum(np.abs(x), np.abs(y))) * .17; id = ((i - j).astype(int) % 8) * 16 + (i + j).astype(int) % 12
    elif kind == 1: R = Rows(a, b, (1,) * 6, (8,) * 6, 1, s, 0., (0,) * 6); e, id, x, y = np.minimum(R.sides, R.ends), R.id, R.x - .5, R.y - .5
    else:
        k = 7; p, q = a * k, b * k * 1.0; i, j = np.floor(p), np.floor(q); x, y = p - i - .5, q - j - .5; r_ = np.hypot(x, y); e = np.where(r_ < .46, .46 - r_, np.minimum(r_ - .46, .5 - 0 * r_)) / k; id = np.where(r_ < .46, (j.astype(int) % k) * k + i.astype(int) % k, 900 + (np.floor(q + .5).astype(int) % k) * k + np.floor(p + .5).astype(int) % k)
    lead = 1 - smooth(e, .0045, .0065); w = fbm(U + pick(id, 1), V + pick(id, 2), 9, 9, 3, s + 3); K = Cells(U, V, 90, 90, s + 4, 1.); bub = np.clip(1 - 6 * K.d, 0, 1) * (pick(K.id, s) > .85); c = ramp(np.clip(.5 + .7 * (pick(id, s) - .5) + .35 * w, 0, 1), '7FAECB', '9CC7EA', 'B9DCF2'); c = mix(c, c * np.array([.92, 1.02, .96], F), pick(id, 6)); swirl = np.sin(np.hypot(x, y) * 40) * .0006 if kind == 2 else 0; c = tone(c, 1 - .18 * (1 - smooth(e, .006, .03))); lc = ramp(np.clip(.5 + .8 * fbm(U, V, 40, 40, 4, s + 5), 0, 1), '3A3D40', '5C6064', '7C8082'); dome = np.sqrt(np.clip(1 - (e / .0065) ** 2, 0, 1))
    return .004 * w * (1 - lead) + swirl + .0012 * bub + ((pick(id, 7) - .5) * x + (pick(id, 8) - .5) * y) * .01 + lead * .007 * dome, mix(c, lc, lead), mix(.05 + .05 * bub, .55, lead), dict(metal=lead * .8, mean='8FB5D0', sink=.15)
versions('Wall_Glass', lambda: panes(213, 0), lambda: panes(223, 1), lambda: panes(233, 2))
def gems(s, f, deep): U, V = grid(N); g, h, K, e = crystal(U, V, s, f); c = ramp(np.clip((g - .55) / .5, 0, 1), '7FB3C8', 'B4DBE8', 'D6EFF6', 'EEF8FA'); return h * deep, c, np.clip(.08 + .2 * (1 - g) + .1 * e, .05, 1), dict(mean='BFE0EA', sink=.2, emissive=[.02, .03, .035])
versions('Wall_Crystal', lambda: gems(243, 9, 2.), lambda: gems(253, 14, 1.6), lambda: gems(263, 6, 2.6))
def plastered(s, kind):
    U, V = grid(N); c, h = plaster(U, V, s, ('BFB299', 'D2C7AE', 'E0D7C2')); r = .94; stain = smooth(fbm(U, V, 9, 2, 5, s + 30), .05, .55); c = tone(c, 1 - .12 * stain); K = Cells(*warp(U, V, .03, 7, s + 31, 5), 4, 4, s + 32, 1.); cr = (1 - smooth(K.edge, .002, .010)) * smooth(fbm(U, V, 4, 4, 3, s + 33), .05, .4)
    if kind == 1: q = fbm(*warp(U, V, .015, 14, s + 34, 4), 4, 4, 5, s + 35); off = cover(q, .06, .01); bc, bh, *_ = bricks(N, 2, 24, 8, s + 36, ('6E3A2A', '8B5038', 'A06A4C'), '91866F', flaws=1.3); c = mix(c, bc, off); h = mix(h + .012, bh * .8, off); rim = np.clip(blur(off, 5) - .12, 0, 1) * (1 - off); c = mix(c, rgb('E4DBC8'), .5 * rim)
    if kind == 2: wash = fbm(*warp(U, V, .06, 5, s + 37, 5), 9, 9, 5, s + 38); thin = cover(wash, .40, .30); c = mix(c, c * np.array([.95, .92, .86], F), thin); h = h - .0012 * thin
    return h - .002 * cr, mix(c, rgb('6A5E4A'), .7 * cr), r, dict(mean='CFC3AA')
versions('Wall_Plaster', lambda: plastered(273, 0), lambda: plastered(283, 1), lambda: plastered(293, 2))
if __name__ == '__main__': run()
