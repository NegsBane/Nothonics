"""Clay, glass, wax, bone, earth, moss, snow, water, webs and what glows."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *
from MatStone import moss
import MatRock

def potter(U, V, s, k=26):
    """Rings of the wheel, around the pot."""
    return fbm(U, V + .004 * fbm(U, V, 5, 5, 3, s), 2, k, 4, s + 1)
def clay(name, s, cols, dark, rough=.85, soot=.3, n=1024, meters=1.):
    U, V = grid(n); w = potter(U, V, s); big = fbm(*warp(U, V, .05, 4, s), 3, 3, 5, s + 2); f = fbm(U, V, 100, 100, 3, s + 3); K = Cells(U, V, 60, 60, s + 4, 1.); grit = (K.d < .16) * (pick(K.id, s) > .6); pit = cover(fbm(U, V, 80, 80, 3, s + 5), .03, .04); c = ramp(np.clip(.5 + .4 * big + .15 * w + .12 * f, 0, 1), *cols); c = mix(c, rgb(cols[-1]) * 1.1, .4 * grit); c = mix(c, rgb(dark), .6 * pit + soot * smooth(fbm(*warp(U, V, .05, 4, s + 6), 3, 3, 6, s + 7), .08, .6)); save(name, .0011 * w + .0004 * f - .0012 * pit + .002 * fbm(U, V, 4, 4, 3, s + 8), c, rough + .08 * pit, meters=meters, bump=1.3)
@material
def Clay(): clay('Clay', 3, ('7A5640', '9A7156', 'B58D70'), '3A2C24')
@material
def Terracotta(): clay('Terracotta', 13, ('94492E', 'B4623F', 'C97F58'), '5A3423', .8, .2)
@material
def Glaze():
    U, V = grid(); s = 23; w = potter(U, V, s, 18); run = fbm(U, V + .01 * w, 16, 3, 5, s + 1); K = Cells(*warp(U, V, .012, 16, s + 2, 4), 26, 26, s + 3, 1.); cr = (1 - smooth(K.edge, .0, .018)) * smooth(fbm(U, V, 4, 4, 3, s + 4), -.2, .3); pin = cover(fbm(U, V, 90, 90, 2, s + 5), .012, .02); k = np.clip(.62 + .5 * run + .2 * fbm(U, V, 4, 4, 5, s + 6), 0, 1); c = ramp(k, 'C4C2BC', 'E4E2DD', 'F6F5F2'); c = mix(c, rgb('8C8378'), .4 * cr + .5 * pin); save('Glaze', .0010 * w + .0004 * run - .0004 * pin, c, .12 + .1 * smooth(run, .1, .6) + .25 * cr, meters=.5, tint=.72, sink=.1)
@material
def Glass():
    U, V = grid(512); s = 33; w = fbm(*warp(U, V, .1, 2, s), 3, 2, 4, s + 1); r = rs(s); k = 170; x, y = spread(k, s); B = Strewn(512).lay(x, y, r.normal(0, .2, k), r.uniform(.003, .010, k), r.uniform(.002, .005, k), 0, lambda a, b, i: np.sqrt(np.clip(1 - a * a - b * b, 0, 1)) - .01).H; c = np.stack([.90 + .04 * w + .06 * B, .915 + .03 * w + .05 * B, .91 + .04 * w + .05 * B], -1); save('Glass', .003 * w + .0008 * B, c, .06 + .05 * smooth(w, 0, .6), meters=.5, tint=.74, sink=0.)
@material
def Wax():
    U, V = grid(512); s = 43; run = fbm(U, V, 14, 2, 4, s); big = fbm(U, V, 3, 3, 4, s + 1); c = ramp(np.clip(.55 + .4 * big + .3 * run, 0, 1), 'CDB585', 'E2D0A6', 'EFE3C4'); c = tone(c, 1 - .06 * cover(fbm(U, V, 40, 40, 3, s + 2), .05, .05)); save('Wax', .0022 * smooth(run, -.1, .5) + .0006 * big, c, .45 + .1 * big, meters=.5)
@material
def Bone():
    U, V = grid(); s = 53; g = fbm(U, V, 90, 9, 4, s, .6); big = fbm(*warp(U, V, .05, 4, s), 3, 3, 5, s + 1); K = Cells(*warp(U, V, .03, 8, s + 2, 4), 7, 3, s + 3, 1.); cr = (1 - smooth(K.edge, .002, .016)) * smooth(fbm(U, V, 5, 4, 3, s + 4), -.05, .35); r = rs(s); k = 1700; x, y = spread(k, s + 5); P = Strewn(1024).lay(x, y, r.normal(0, .3, k), r.uniform(.0015, .005, k), r.uniform(.001, .002, k), 0, lambda a, b, i: np.clip(1 - a * a - b * b, 0, 1) - .001).H * smooth(fbm(U, V, 5, 5, 4, s + 6), -.1, .35)
    c = ramp(np.clip(.55 + .45 * big + .16 * g, 0, 1), 'A48F68', 'CDBC96', 'E2D7BA', 'ECE4CF'); c = mix(c, rgb('5B4A32'), .7 * cr + .55 * P); c = mix(c, rgb('8A7450'), .4 * smooth(fbm(*warp(U, V, .05, 5, s), 4, 4, 5, s + 8), .1, .6)); save('Bone', .0004 * g + .002 * big - .0014 * cr - .0011 * P, c, .62 + .15 * smooth(big, -.3, .3), meters=.5, bump=1.2)
@material
def Horn():
    U, V = grid(); s = 63; w = fbm(U, V + .008 * fbm(U, V, 6, 3, 3, s), 2, 16, 4, s + 1); g = fbm(U, V, 110, 5, 4, s + 2, .6); streak = fbm(U, V, 14, 2, 4, s + 3); c = ramp(np.clip(.5 + .5 * streak + .22 * g - .16 * smooth(-w, 0, .5) + .15 * w, 0, 1), 'A59A8C', 'D3C9BB', 'F0EADF'); save('Horn', .0022 * w + .0004 * g, c, .38 + .2 * smooth(w, .1, -.3) + .1 * g, meters=.5, tint=.66, bump=1.2)

# ---------------------------------------------------------------- ground stuff that also lies on models
def crumbs(U, V, n, meters, s, sizes=((26, 1.), (55, .5), (110, .3))):
    """Lumps of earth of several sizes, half sunk."""
    h = 0; ids = 0
    for k, (f, a) in enumerate(sizes): f = int(f * meters); K = Cells(*warp(U, V, .25 / f, f, s + k), f, f, s + k, 1.); q = pick(K.id, s + k); h = np.maximum(h, a * np.clip(1 - 2.6 * K.d / (.45 + .75 * q), 0, 1) ** .6 * (q > .3)); ids = ids + q * a
    return h, ids
def earth(U, V, s, cols, meters, stones=.0, deep=.02, wet=0.):
    h, q = crumbs(U, V, U.shape[0], meters, s); big = fbm(*warp(U, V, .05, 4, s), 3, 3, 6, s + 5); f = fbm(U, V, int(70 * meters), None, 3, s + 6, .6); k = np.clip(.40 + .32 * big + .22 * h + .16 * f + .16 * (q - .9), 0, 1); return ramp(k, *cols), deep * (.45 * h + .55 * big + .08 * f), .97 - wet * smooth(-big, .1, .6)
@material
def Soil():
    U, V = grid(); s = 73; c, h, r = earth(U, V, s, ('2E2117', '4C3826', '6A5139', '846A4D'), 1); rr = rs(s); k = 260; T = Strewn(1024, -9.).lay(rr.rand(k), rr.rand(k), rr.rand(k) * 6.3, rr.uniform(.01, .045, k), rr.uniform(.0008, .0017, k), 0, lambda a, b, i: 1 - b * b, rr.normal(0, .4, k)); c = mix(c, ramp(pick(T.id, 1), '7A6143', 'A88F68'), .75 * T.on); save('Soil', h + .0015 * T.on, c, r, meters=1)
@material
def Mud():
    U, V = grid(); s = 83; a, b = warp(U, V, .06, 4, s, 5); big = fbm(a, b, 3, 3, 5, s + 1); soft = blur(fbm(a, b, 9, 9, 4, s + 2, ridge=True), 3); f = fbm(U, V, 60, 60, 4, s + 3); h = .020 * big + .012 * soft + .0012 * f; wet = 1 - smooth(h, np.percentile(h, 22), np.percentile(h, 40)); h = np.maximum(h, np.percentile(h, 24)); c = ramp(np.clip(.5 + .5 * big + .2 * soft + .1 * f, 0, 1), '34281C', '54422F', '6E5941'); c = tone(c, 1 - .35 * wet); save('Mud', h, c, mix(.72 + .1 * f, .16, wet), meters=1)
def mossy(U, V, s, meters, cols=('1F2A0E', '3F5219', '637A28', '8A9A45'), sprigs=9000):
    """Cushions with thousands of little sprigs."""
    n = U.shape[0]; f = int(9 * meters); K = Cells(*warp(U, V, .3 / f, f, s), f, f, s, 1.); K2 = Cells(*warp(U, V, .1 / f, f * 3, s + 1), f * 3, f * 3, s + 1, 1.); base = .6 * np.sqrt(np.clip(1 - 1.5 * K.d ** 2, 0, 1)) + .3 * np.sqrt(np.clip(1 - 1.5 * K2.d ** 2, 0, 1)); r = rs(s); k = int(sprigs * meters * meters); x, y = r.rand(k), r.rand(k); T = Strewn(n, 0.).lay(x, y, r.rand(k) * 6.3, r.uniform(.005, .011, k) / meters, r.uniform(.0018, .0032, k) / meters, r.rand(k) * .5, lambda a, b, i: np.where(np.abs(b) < 1 - .7 * np.abs(a), .35 - .2 * b * b + .35 * np.abs(a), -1)); i = T.id
    H = base * .035 + blur(T.H, .5) * .006; d = dents(H, 16); c = ramp(np.clip(.12 + .5 * pick(i, s) * T.on + .32 * base + .22 * T.H + .22 * fbm(U, V, 4, 4, 4, s + 3) - .2 * np.maximum(d, 0), 0, 1), *cols); return c, H
@material
def Moss(): U, V = grid(); c, h = mossy(U, V, 93, 1); save('Moss', h, c, .97, meters=1, bump=.8)
@material
def Snow():
    U, V = grid(); s = 103; a, b = warp(U, V, .06, 3, s, 4); big = fbm(a, b, 3, 3, 4, s + 1); f = fbm(U, V, 60, 60, 4, s + 2, .6); g = white(1024, s); h = .018 * big + .0011 * f; c = ramp(np.clip(.6 + .5 * big + .12 * f, 0, 1), 'D3DEEB', 'E6ECF3', 'F2F4F6'); save('Snow', h, tone(c, 1 + .03 * (g > .985)), np.clip(.72 - .3 * (g > .985) + .06 * f, 0, 1), meters=1, sink=.12)
@material
def Glow():
    U, V = grid(256); q = fbm(*warp(U, V, .1, 3, 1), 3, 3, 4, 2); save('Glow', .0002 * q, np.stack([.93 + .05 * q] * 3, -1), .6, meters=1, tint=.80, sink=0., emissive=[1, 1, 1])
@material
def Water():
    U, V = grid(); s = 113; a, b = warp(U, V, .05, 3, s, 3); w = 0
    for k, (f, m) in enumerate(((4, 1.), (9, .5), (17, .25), (31, .10))): w = w + m * np.clip(1 - np.abs(perlin(*warp(a, b, .25 / f, f, s + k), f, int(f * .8), s + k + 5)), 0, 1) ** 1.6
    w = blur(w, 1.6); big = fbm(U, V, 2, 2, 4, s + 9); save('Water', .011 * w, ramp(np.clip(.5 + .5 * big + .25 * (w - 1), 0, 1), '3B5355', '4F6968', '738A85'), .10, meters=2, sink=0.)
@material
def Web():
    """One web that fills the picture, with threads that go on to the next."""
    n = 1024; U, V = grid(n); r = rs(123); x, y = (U - .49) * 1.0, (V - .53); ang = np.arctan2(y, x); rad = np.hypot(x, y); k = 19; A = np.sort((np.arange(k) + r.uniform(-.28, .28, k)) / k * TAU - np.pi); near = np.full((n, n), 9., F)
    for t in A: p = x * np.cos(t) + y * np.sin(t); q = np.abs(-x * np.sin(t) + y * np.cos(t)); near = np.minimum(near, np.where(p > 0, q, rad))
    j = np.searchsorted(A, ang.ravel()).reshape(n, n); a0 = np.where(j > 0, A[(j - 1) % k], A[-1] - TAU); a1 = np.where(j < k, A[j % k], A[0] + TAU); t = (ang - a0) / (a1 - a0); j = j % k; sag = 1 + .30 * t * (1 - t) * 1.0 * (a1 - a0) / .33; e = rad * sag * (1 + .02 * pick(j, 1)); turn = e * 27 + (ang / TAU) + .5; f = np.abs(turn - np.floor(turn) - .5) / 27; ring = np.floor(turn); torn = (pick(ring * k + j, 3) < .10) | (e > .47 + .05 * pick(j, 9)) | (ring < 1)
    w1, w2 = 1.9 / n, 1.35 / n; m = np.maximum(1 - smooth(near, w1 * .7, w1 * 1.5), np.where(torn, 0, 1 - smooth(f, w2 * .7, w2 * 1.6))); cx = np.exp(-(rad / .012) ** 2); m = np.maximum(m, smooth(cx, .3, .6)); drop = cover(perlin(U, V, 120, 120, 5), .05, .03) * (blur(m, 1.5) > .22); m = np.maximum(m, drop); c = np.stack([.86 + .08 * m] * 3, -1) * np.array([1, 1, .98], F); save('Web', blur(m, 1) * .001, c, .5, meters=1, alpha=m, sink=0., doubleSided=True, alphaTest=.35)
if __name__ == '__main__': run()
