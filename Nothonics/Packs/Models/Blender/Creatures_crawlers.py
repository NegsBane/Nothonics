"""Creatures that crawl on many legs: spiders, scorpions, crabs, insects and centipedes. Names as arguments make only those: bl.sh Creatures_crawlers.py Spider_2"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *

def limb(B, joints, thick, mat_, swell=(1, 1.1, .8, .95, .62, .7, .4, .42, .3), bow=.05, sides=8, C=1., claws=True, soft=.14, band=None):
    """A leg of an insect or spider over the bones hip, knee, foot: segments that swell and narrow, with a bent shin and claws."""
    h, k, f = B.J[joints]; out = unit(A(f[0] - h[0], f[1] - h[1], 0)); H = B.heap(mat_); skin = {'chain': joints, 'soft': soft}
    th = bend([h - out * .02, mix(h, k, .3) + A(0, 0, bow * .7), mix(h, k, .72) + A(0, 0, bow * .55), k], 4); n = len(th); t = np.linspace(0, 1, n); r = thick * np.interp(t, [0, .06, .14, .2, .5, .85, .95, 1], [1.0, 1.15, .72, 1.0, 1.32, .98, .66, .74]); H.loft(th, r, sides, skin, C=C * np.interp(t, [0, .16, .2, .55, .6, .8, .85, 1], [.7, .5, .95, 1.1, .62, .6, 1.05, .6]))
    kn = [k - out * .012 + A(0, 0, .006), k + out * .03 + A(0, 0, .004), mix(k, f, .1) + out * .028]; H.loft(bend(kn, 3), thick * np.array([.7, .92, 1.0, .95, .8, .62, .6]), sides, skin, C=C * .92)
    m = mix(k, f, .55) + out * bow * 1.3; sh = bend([mix(k, f, .09) + out * .024, mix(k, f, .3) + out * bow * 1.1, m], 4); H.loft(sh, thick * np.array([.5, .8, .9, .84, .7, .58, .44, .36, .42]), sides, skin, C=C * np.array([.55, 1, 1.15, 1.1, .6, .55, 1., .9, .5]))
    ta = bend([m, mix(k, f, .8) + out * bow * .75, f + A(0, 0, .012) + out * .012], 4); H.loft(ta, thick * np.array([.42, .46, .38, .32, .26, .3, .27, .22, .14]), max(sides - 1, 5), skin, C=C * np.linspace(.8, .5, 9))
    if claws:
        N = B.heap('Horn'); s = np.cross(out, (0, 0, 1))
        for q in (-1, 1): N.spike([f + A(0, 0, .016), f + out * .03 + s * q * .012 + A(0, 0, .014), f + out * .045 + s * q * .016 - A(0, 0, .008)], thick * .24, 4, joints[2], C=.35, steps=2)
    return th, sh, ta, out
def leg_hairs(B, limbs, mat_, count, length, r, seed=1, C=.8):
    H = B.heap(mat_); q = np.random.RandomState(seed)
    for i, ((th, sh, ta, out), joints, thick) in enumerate(limbs):
        P = []; N = []
        for line, n, k in ((th, count, 1.), (sh, count, .75), (ta, count // 2, .45)):
            t = q.uniform(.12, .97, n) * (len(line) - 1); a = np.floor(t).astype(int); d = unit(line[-1] - line[0]); u = unit(np.cross(d, (.3, .1, 1))); v = np.cross(d, u); f = q.uniform(0, math.tau, n); m = np.cos(f)[:, None] * u + np.sin(f)[:, None] * v; P.append(line[a] + (line[a + 1] - line[a]) * (t - a)[:, None] + m * thick * k * .85); N.append(m)
        H.hairs(np.concatenate(P), np.concatenate(N), length, r, out * .5 - A(0, 0, .45), {'chain': joints, 'soft': .14}, C, seed=seed + i)

def spider(n):
    B = Body('spider', .0065, 10 + n); legs = [[5 + 3 * i, 6 + 3 * i, 7 + 3 * i] for i in range(8)]; hc = B.J[2]; an = A(0, -.33, .45)
    hairy, glossy = n in (1, 4), n in (2, 3); main = 'FurShort@coat' if n == 1 else 'Chitin@coat'; sh = 'Chitin@coat'
    # the front body: a shield with grooves, a raised head with eyes, jaws
    w = {1: 1.08, 2: .82, 3: 1., 4: .95}[n]; B.egg((0, .03, .375), (.135 * w, .165, .078), k=.02, skin=0).egg((0, -.01, .405), (.085 * w, .1, .06), k=.03, skin=0).egg((0, .17, .39), (.088 * w, .11, .075), (12, 0, 0), k=.035, skin=(1, 2)).egg((0, .03, .325), (.1 * w, .15, .045), k=.02, skin=0)
    for m in (-1, 1): B.egg((m * .036, .268, .346), (.04, .05, .072), (-18, 0, 0), k=.006, skin=2)  # the base of the fangs
    B.tube([(0, -.13, .39), (0, -.19, .4)], [.035, .032], k=.015, skin=(0, 3))
    for i, j in enumerate(legs): h = B.J[j[0]]; o = unit(B.J[j[1]] - h) * [1, 1, 0]; B.cone(h * [.6, 1, 1] - A(0, 0, .012), h + o * .045, .034, .03, k=.012, skin=0)
    if n == 1: B.egg(an, (.17, .245, .155), (-6, 0, 0), k=.02, skin=3).egg(an + (0, -.1, -.01), (.13, .16, .12), k=.05, skin=(3, 4))
    if n == 2: B.egg(an + (0, .01, .035), (.225, .235, .235), k=.015, skin=3).egg(an + (0, -.17, -.05), (.09, .1, .1), k=.09, skin=(3, 4))
    if n == 3: B.egg(an + (0, .02, 0), (.27, .2, .1), k=.015, skin=3).egg(an + (0, -.08, .02), (.2, .16, .115), k=.05, skin=3).egg(an + (0, .0, -.06), (.14, .15, .09), k=.05, skin=3)
    if n == 4:
        B.egg(an + (0, -.02, .02), (.2, .27, .19), k=.02, skin=3).egg(an + (0, -.16, -.07), (.17, .17, .15), k=.09, skin=(3, 4))
        for i in range(9): a = i * 2.4; B.egg(an + A(math.sin(a) * .15, -.05 + math.cos(a) * .17, .07 + .05 * math.sin(i * 1.7)), rnd(.05, .085), k=.035, skin=3)
    for m in (-1, 0, 1): B.cone(an + A(m * .022, -.25, -.06), an + A(m * .035, -.31 - .02 * (m == 0), -.075), .022, .008, k=.01, skin=4)  # spinnerets
    def shape(c, nn):
        d = np.zeros(len(c)); front = smooth(c[:, 1], -.14, -.1); a = np.arctan2(c[:, 0], c[:, 1] + .01); r = np.hypot(c[:, 0], c[:, 1] + .01)
        d -= front * .010 * np.exp(-(np.sin(a * 4) / .22) ** 2) * smooth(r, .03, .07) * smooth(.15 - r, 0, .05) * (nn[:, 2] > .2)  # rays of the shield
        d -= front * .012 * np.exp(-((c[:, 0]) / .008) ** 2) * smooth(-np.abs(c[:, 1] + .01) + .05, 0, .03) * (nn[:, 2] > .3); back = 1 - front
        d += .0022 * fbm(c * 26, 3, n)
        if n == 1: d += back * .006 * fbm(c * 14, 3, 5)
        if n == 2: d += back * -.004 * np.exp(-((np.sin((c[:, 1]) * 42)) / .3) ** 2) * smooth(c[:, 2], .4, .55) * .6
        if n == 3: s = c * [9, 12, 9]; f1, f2, _ = cells(s, 3); d += back * (.012 * smooth(f2, 0, .25) - .006); d += front * .004 * smooth(cells(c * 30, 5)[1], 0, .3)
        if n == 4: d += back * (.007 * fbm(c * 11, 3, 5) - .007 * np.exp(-(fbm(c * 7 + 9, 3, 8) / .07) ** 2))
        return c + nn * d[:, None]
    marks = []
    if n == 1: marks = [('FurShort@accent', lambda c, m: np.where((c[:, 1] < -.13) & (m[:, 2] > .1), .02 + .012 * np.cos((c[:, 1] + 1.1 * np.abs(c[:, 0])) * 78) - .035 * np.abs(c[:, 0]) / .16 - .012, -.05))]
    if n == 2: marks = [('Chitin@accent', lambda c, m: np.where(c[:, 1] < -.2, .012 + .045 * np.abs(c[:, 1] + .335) / .1 * (np.abs(c[:, 1] + .335) < .1) - np.abs(c[:, 0]) - 9. * np.maximum(0, np.abs(c[:, 1] + .335) - .1), -.05))]
    if n == 3: marks = [('Chitin@accent', lambda c, m: np.where((c[:, 1] < -.16) & (m[:, 2] > .25), .012 - np.abs(np.hypot(c[:, 0] * .75, (c[:, 1] + .34)) - .115) + .008 * noise(c * 20, 3), -.05))]
    if n == 4: marks = [('Chitin@accent', lambda c, m: np.where((c[:, 1] < -.13) & (m[:, 2] > -.1), fbm(c * 6.5 + 3, 3, 4) - .16, -.05))]
    pale = lambda c, m: (.62 + .3 * smooth(-m[:, 2], -.5, .8) + .12 * fbm(c * 9, 3, 2)) * (1 - .25 * smooth(c[:, 1], .1, .3))
    B.carve({1: 4200, 2: 4200, 3: 4600, 4: 5200}[n], main, shape, pale, split=marks, scale=1.6, crease=60)
    E = B.heap('Glaze@eyes')
    for m in (-1, 1):  # eight eyes: two large ones in front, the others around
        for x, y, z, r in ((.024, .268, .418, .0195 if n != 2 else .015), (.056, .249, .414, .0125), (.034, .238, .446, .0135), (.062, .212, .442, .0115)): p = A(m * x * w, y, z); E.eye(p, r, A(m * (.25 if x < .03 else .9), 1, .35), 2, pupil=.5)
    F = B.heap('Horn'); L = {1: 1., 2: 1.15, 3: 1.05, 4: 1.25}[n]
    for m in (-1, 1): F.spike([(m * .037, .29, .3), (m * .055, .325, .255), (m * .045, .325, .2), (m * .018, .3, .2 - .055 * L)], .025, 7, 2, C=np.linspace(.32, .1, 13), steps=4, power=.7)
    limbs = []; T = {1: .033, 2: .0215, 3: .028, 4: .03}[n]
    for i, j in enumerate(legs): t = T * (1.12 if i < 2 else 1.); limbs.append((limb(B, j, t, sh if n != 1 else main, bow={1: .045, 2: .07, 3: .05, 4: .055}[n], C=.72 if n != 2 else .62), j, t))
    for m in (-1, 1):  # feelers
        P = bend([(m * .062, .235, .35), (m * .11, .31, .385), (m * .1, .37, .33), (m * .075, .395, .24)], 4); B.heap(main).loft(P, T * np.interp(np.linspace(0, 1, 13), [0, .3, .36, .45, .7, .8, .95, 1], [.8, .85, .6, .85, .7, .75, .7, .25]), 7, 2, C=.7)
        if n in (1, 4): B.heap(sh).hairs(P[2:], np.tile(A(m, .3, .2), (len(P) - 2, 1)), .035, .0022, (0, 0, -.3), 2)
    o = B.last; hb = B.heap(sh)
    if n == 1:
        p, q = scatter(o, 1350, lambda c, m: np.where(c[:, 1] < -.13, 1.2, .55) * (.25 + (m[:, 2] > -.4)), 3); hb.hairs(p, q, np.where(p[:, 1] < -.13, .06, .03), .0028, (0, -.9, -.1), C=.8); leg_hairs(B, limbs, sh, 46, .045, .0029, 5)
    if n == 2: p, q = scatter(o, 160, None, 3); hb.hairs(p, q, .022, .0018, (0, -.8, 0), C=.7); leg_hairs(B, limbs, sh, 16, .024, .0017, 5)
    if n == 3:
        K = B.heap('Horn@accent')
        for m in (-1, 1):
            for a, l, z in ((1.35, .2, .05), (2.05, .15, .09), (.75, .13, .04), (2.7, .1, .05)): b = an + A(m * math.sin(a) * .235, math.cos(a) * .17, .01); d = unit(A(m * math.sin(a), math.cos(a) * .8, .35)); K.spike([b - d * .03, b + d * l * .5 + A(0, 0, z * .2), b + d * l + A(0, 0, z)], .034, 7, 3, C=np.linspace(1, .22, 9), power=.75)
            K.spike([an + A(m * .07, -.02, .1), an + A(m * .085, -.05, .18), an + A(m * .1, -.11, .24)], .025, 6, 3, C=np.linspace(1, .22, 9))
        for (th, shn, ta, out), j, t in limbs:
            for q in range(3): P = mix(th[4 + q * 4], th[5 + q * 4 - (q == 2)], .5); K.spike([P + (0, 0, t * .6), P + A(0, 0, t * .6 + .03) - out * .01], .0095, 4, {'chain': j, 'soft': .14}, C=.6, steps=1)
            for q in (2, 5): K.spike([shn[q] + out * t * .4, shn[q] + out * (t * .4 + .035) - (0, 0, .012)], .008, 4, {'chain': j, 'soft': .14}, C=.6, steps=1)
        p, q = scatter(o, 220, None, 3); hb.hairs(p, q, .02, .002, (0, -.7, 0), C=.7); leg_hairs(B, limbs, sh, 14, .025, .0019, 5)
    if n == 4:
        S = B.heap('Linen'); q = np.random.RandomState(4)  # egg sacs in silk on her back
        for i in range(8):
            a = i * 2.4; c = an + A(math.sin(a) * .1 * (i / 7) ** .5, -.06 + math.cos(a) * .14 * (i / 7) ** .5, .19 - .05 * i / 7); r = q.uniform(.045, .07); f = np.linspace(0, math.pi, 8); S.loft([c + A(0, 0, r * 1.1 * math.cos(x)) for x in f], np.maximum(r * np.sin(f), .002) * (1 + .08 * np.sin(f * 5)), 9, 3, C=.9)
            for _ in range(3): b = q.uniform(0, 6.28); e = c + A(math.cos(b) * .17, math.sin(b) * .17, -.09); S.loft(bend([c + A(0, 0, r * .7), mix(c, e, .5) + (0, 0, .03), e], 3), .004, 3, 3, C=.95)
        p, q = scatter(o, 700, None, 3); hb.hairs(p, q, np.where(p[:, 1] < -.13, .05, .03), .0029, (0, -.8, -.1), C=.7); leg_hairs(B, limbs, sh, 32, .05, .0026, 5)
    B.finish('Creatures/Spider_%d' % n)

def pincer(B, l, s, size, material, tip, n, fat=1., teeth=7, up=0., bumps=.004):
    """The claw at the end of an arm: a swollen hand, a fixed finger and a movable one, sculpted. s: which side."""
    P = B.J[l[2]]; d = unit(A(s * .16, 1, .02 + up)); w = unit(np.cross(d, (0, 0, 1))) * s; u = np.cross(w * s, d); g = lambda x, y, z: P + (w * x + d * y + u * z) * size; e = lambda *r: tuple(size * q for q in r); K = np.stack([w, d, u], 1); k = l[2]
    B.egg(g(.02, .34, 0), e(.2 * fat, .38, .17 * fat), K, k=.02, skin=k).cone(g(0, -.05, 0), g(.0, .12, 0), .1 * size, .15 * size * fat, k=.03, skin=k)
    fa = [g(.13 * fat, .55, 0), g(.2 * fat, .8, .0), g(.15 * fat, 1.05, .01), g(.02, 1.24, .02)]; fb = [g(-.08 * fat, .5, .0), g(-.15 * fat, .72, .0), g(-.13 * fat, .98, .0), g(-.02, 1.16, .01)]
    B.tube(fa, e(.115 * fat, .1 * fat, .068 * fat, .014), k=.02, skin=k, steps=4).tube(fb, e(.095 * fat, .08 * fat, .055 * fat, .012), k=.012, skin=k, steps=4)
    T = B.heap(tip); la, lb = bend(fa, 6), bend(fb, 6)
    for i in range(teeth):
        t = .3 + .6 * i / teeth
        for line, o in ((la, -1), (lb, 1)): p = line[int(t * (len(line) - 1))]; r = size * (.09 if o < 0 else .07) * fat * (1.12 - .85 * t); T.spike([p + w * o * r * .6, p + w * o * (r + .034 * size)], .022 * size * (1.2 - .5 * t), 4, k, C=.8, steps=1, power=.4, tip=.3)
    return g
def arm(B, l, s, r, material, tip=None, seg=(1.15, .8, 1.25, .75), n=1):
    """Upper and lower part of an arm, each swollen in the middle."""
    a, b, c = B.J[l]; H = B.heap(material); H.loft(bend([a - unit(b - a) * .06, mix(a, b, .35), mix(a, b, .75), b], 3), r * np.interp(np.linspace(0, 1, 10), [0, .5, .85, 1], [.9, seg[0], 1.05, .7]), 9, l[0], C=np.linspace(.6, 1, 10)); H.loft(bend([b - unit(c - b) * .02, mix(b, c, .3), mix(b, c, .75), c + unit(c - b) * .015], 3), r * np.interp(np.linspace(0, 1, 10), [0, .15, .55, .9, 1], [.62, .85, seg[2], 1, .7]), 9, l[1], C=np.linspace(.6, 1, 10))
    if tip:
        T = B.heap(tip)
        for i in range(4): t = .25 + .2 * i; p = mix(b, c, t); T.spike([p + A(-s * .3, .1, .9) * r * .9, p + A(-s * .4, .3, 1.1) * r * 1.75], r * .2, 5, l[1], C=np.linspace(.8, .4, 2), steps=1)

def scorpion(n):
    B = Body('scorpion', .0062, 100 + n); J = B.J; legs = [[9 + 3 * i, 10 + 3 * i, 11 + 3 * i] for i in range(6)]; arms = [[27, 28, 29], [30, 31, 32]]; tl = list(range(3, 9)); M = 'Chitin@coat'; T = 'Chitin@accent'; H = B.heap(M); K = B.heap('Horn'); wd = {1: 1., 2: 1.12, 3: 1.08}[n]
    # head shield, belly, plates of the back
    B.egg((0, .24, .245), (.155 * wd, .15, .082), k=.02, skin=0).egg((0, .33, .24), (.12 * wd, .08, .06), k=.03, skin=(1, 2)).egg((0, 0, .205), (.16 * wd, .3, .065), k=.03, skin=0).egg((0, -.25, .225), (.11, .13, .065), k=.03, skin=0)
    for s in (-1, 1): B.egg((s * .04, .395, .235), (.034, .06, .032), k=.008, skin=2).tube([(s * .03, .42, .23), (s * .045, .47, .225), (s * .02, .49, .21)], [.02, .015, .005], k=.008, skin=2)
    for i in range(7): t = i / 6; y = .17 - .078 * i; w_ = (.178 * math.sin(math.pi * (.42 + .44 * t))) * wd * (1.02 if i < 5 else 1.0); ridge = (lambda a, tt: 1 + .05 * np.exp(-(a / .12) ** 2) + .04 * np.exp(-((np.abs(a) - .75) / .13) ** 2) * tt + (.05 * (np.cos(a * 9) > .3) * (tt > .9) if n == 3 else 0)); H.shield((0, y, .24), (0, y - .098, .244 + .003 * i), w_, .098 - .004 * i + .012 * (n == 3), skin=0, C=.92, form=ridge, arc=1.62, cols=15)
    # tail: five ridged segments and the sting
    q = {1: 1.22, 2: .82, 3: 1.15}[n]; form = lambda a, i, t: 1 + .13 * np.maximum(np.cos(a * 3), 0) ** 3 * math.sin(math.pi * min(1, max(.02, t)))
    for i in range(5):
        a, b = J[tl[i]], J[tl[i + 1]]; d = unit(b - a); r = (.075 - .0065 * i) * q; H.loft([a + d * x * .19 for x in (-.1, .0, .1, .35, .65, .86, .97, 1.06)], r * np.array([.62, .84, .95, 1.0, 1.05, 1.1, 1.0, .7]), 12, tl[i], C=[.25, .5, .85, .95, 1, 1.05, .8, .3], form=form, wide=.94 + .1 * (n == 2))
        for s in (-1, 1): [K.spike([a + d * .19 * x + A(s * r * .55, 0, r * .78), a + d * .19 * (x + .06) + A(s * r * .75, 0, r * (1.18 + .3 * (n == 3)))], .011 * q, 5, tl[i], C=[.7, .3], steps=1) for x in ((.4, .85) if n != 2 else (.85,))]
        if n == 1: hp = [a + d * .19 * rnd(.1, .95) + r * unit(A(math.sin(f), .2, math.cos(f))) for f in np.arange(9) * .7]; H.hairs(hp, [unit(p - mix(a, b, .5)) for p in hp], .05, .0022, (0, -.2, 0), tl[i], C=.7, seed=i)
    a = J[tl[5]]; d = unit(J[tl[5]] - J[tl[4]]); u = unit(np.cross((1, 0, 0), d)); u = u if u[2] > 0 else -u; f = 1.25 if n != 2 else 1.; H.loft([a + d * x * f + u * z * f for x, z in ((-.03, 0), (.0, -.004), (.035, -.012), (.075, -.012), (.115, .0), (.15, .02))], f * np.array([.02, .042, .06, .064, .05, .026]), 12, tl[5], C=[.5, .8, 1, 1, .9, .7]); K.spike([a + (d * .14 + u * .015) * f, a + (d * .2 + u * .035) * f, a + (d * .235 + u * .085) * f, a + (d * .235 + u * .15) * f], .027 * f, 8, tl[5], C=np.linspace(.6, .12, 13), power=.75)
    if n == 3: K.spike([a + (d * .1 + u * .05) * f, a + (d * .14 + u * .09) * f, a + (d * .15 + u * .14) * f], .018, 6, tl[5], C=np.linspace(.6, .15, 9))
    # legs, arms, claws
    for i, l in enumerate(legs):
        th, sh, ta, out = limb(B, l, (.0235 if n != 2 else .026) * (1 - .04 * (i // 2)), M, bow=.035, C=.8)
        if n == 1: leg_hairs(B, [((th, sh, ta, out), l, .022)], M, 10, .035, .002, i)
        for p in (th[5], th[10]): K.spike([p + A(0, 0, .02), p + A(0, 0, .055) + out * .01], .008, 4, {'chain': l, 'soft': .14}, C=.5, steps=1)
    for s, l in zip((-1, 1), arms): sz = {1: .2, 2: .275, 3: .235}[n]; arm(B, l, s, {1: .032, 2: .05, 3: .042}[n], M, 'Horn' if n != 1 else None); pincer(B, l, s, sz, M, 'Horn', n, fat={1: .72, 2: 1.35, 3: 1.}[n], teeth=8)
    claws = lambda c: smooth(c[:, 1], .5, .56)
    def shape(c, m): f1, f2, _ = cells(c * (46 if n != 2 else 34), 5); d = .0013 * fbm(c * 30, 3, 2) + claws(c) * ((.005 if n == 2 else .0025) * smooth(.42 - f1, 0, .3) ) + (1 - claws(c)) * .003 * smooth(.35 - f1, 0, .3) * (m[:, 2] > 0) - .008 * np.exp(-(c[:, 0] / .007) ** 2) * (1 - claws(c)) * (m[:, 2] > .3) * smooth(c[:, 1], .1, .14); return c + m * d[:, None]
    B.carve(6200, M, shape, lambda c, m: (.68 + .28 * smooth(m[:, 2], -.6, .6)) * (1 - .55 * smooth(c[:, 1], J[29][1] + .16, J[29][1] + .3)), split=[('Chitin@light', lambda c, m: np.where(c[:, 1] < .4, -m[:, 2] - .45, -1.))], keep=3, scale=1.5, crease=50)
    E = B.heap('Glaze@eyes')
    for s in (-1, 1): E.eye((s * .03, .275, .328), .0165, (s * .8, .5, .6), 2, pupil=.5); [E.eye((s * (.092 - .008 * i) * wd, .345 - .017 * i, .272 + .004 * i), .0095, (s, .6, .3), 2, pupil=.5) for i in range(3)]
    if n == 3:
        for i in range(6):
            for s in (-1, 1): K.spike([(s * .13 * wd, .12 - .08 * i, .315 - .005 * i), (s * .16 * wd, .1 - .08 * i, .35), (s * .2 * wd, .055 - .08 * i, .375)], .016, 5, 0, C=np.linspace(.8, .3, 9))
    B.finish('Creatures/Scorpion_%d' % n, reach=.2)

def crab(n):
    B = Body('crab', .0066, 110 + n); J = B.J; legs = [[9 + 3 * i, 10 + 3 * i, 11 + 3 * i] for i in range(6)]; arms = [[27, 28, 29], [30, 31, 32]]; M = 'Shell@coat'; K = B.heap('Horn' if n != 2 else 'Horn@coat'); q = np.random.RandomState(n)
    B.egg((0, .0, .255), (.37, .27, .125), k=.02, skin=0).egg((0, -.02, .32), (.27, .2, .09), k=.08, skin=0).egg((0, .02, .2), (.26, .2, .07), k=.05, skin=0); pts = []
    for s in (-1, 1): B.egg((s * .24, .05, .285), (.1, .13, .07), k=.05, skin=0)
    for i in range(9):  # the toothed edge in front
        a = (-1 + 2 * i / 8) * 1.45; p = A(math.sin(a) * .365, math.cos(a) * .262, .265); o_ = unit(A(math.sin(a), math.cos(a) * 1.1, .12)); L = (.05 if n != 2 else .1) * (1.2 if abs(i - 4) > 2 else .7); (i != 4) and B.cone(p - o_ * .02, p + o_ * L, .03 if n != 2 else .036, .004, k=.02, skin=0)
    if n == 1:  # the angry face that people see in the shell of these crabs
        f = lambda x, y: A(x, y, .255 + .165 * math.sqrt(max(0, 1 - (x / .38) ** 2 - ((y + .0) / .3) ** 2)))
        for s in (-1, 1):
            B.tube([f(s * .025, .045), f(s * .09, .07), f(s * .17, .125)], [.026, .036, .018], k=.02, skin=0, steps=3).egg(f(s * .092, .028), (.05, .024, .035), (0, 0, s * 18), k=.015, skin=0, op='cut').egg(f(s * .125, -.05), (.05, .045, .025), k=.03, skin=0).tube([f(s * .02, -.045), f(s * .035, -.06)], [.02, .012], k=.015, skin=0)
        B.tube([f(0, .05), f(0, -.045)], [.018, .03], k=.02, skin=0).tube([f(-.095, -.115), f(-.05, -.095), f(0, -.1), f(.05, -.095), f(.095, -.115)], [.01, .018, .02, .018, .01], k=.012, skin=0, op='cut', steps=3).tube([f(-.11, -.15), f(0, -.14), f(.11, -.15)], [.014, .024, .014], k=.02, skin=0, steps=3)
        for s in (-1, 1): B.tube([f(s * .03, -.078), f(s * .1, -.085), f(s * .15, -.13)], [.012, .013, .008], k=.012, skin=0, steps=3)
    for s, l in zip((-1, 1), arms):
        big = {1: .23, 2: .33, 3: .4 if s > 0 else .2}[n]; arm(B, l, s, {1: .045, 2: .06, 3: .062 if s > 0 else .04}[n], M, 'Horn' if n == 2 else None); pincer(B, l, s, big, M, 'Bone', n, fat=1.25, teeth=7, up=.12)
    def shape(c, m): f1, f2, _ = cells(c * (24 if n != 2 else 16), 5); up = smooth(m[:, 2], -.1, .5); d = .003 * fbm(c * 18, 3, 2) + ((.0055 if n != 2 else .012) * smooth(.45 - f1, 0, .35) * up) * (1 - (n == 1) * .75 * np.exp(-(((c - (0, 0, .4)) / (.2, .2, .1)) ** 2).sum(1))); return c + m * d[:, None]
    B.carve(7600, M, shape, lambda c, m: (.72 + .25 * smooth(m[:, 2], -.6, .6)) * (1 - .3 * fbm(c * 6, 3, 4)) * (1 - .4 * smooth(c[:, 1], .62, .9)), split=[('Shell@light', lambda c, m: -m[:, 2] - .3 + .15 * noise(c * 9, 2))], keep=3, scale=1.3, crease=50); o = B.last
    for i, l in enumerate(legs):
        th, sh, ta, out = limb(B, l, .034 * (1 - .06 * (i // 2)), M, bow=.03, C=.85, claws=False); K.spike([ta[-2], mix(ta[-2], ta[-1], .6), ta[-1] - (0, 0, .012)], .013, 5, l[2], C=np.linspace(.5, .2, 9))
        if n == 2: [K.spike([p + (0, 0, .025), p + out * .012 + (0, 0, .085)], .012, 5, {'chain': l, 'soft': .14}, C=[1., .4], steps=1) for p in (th[4], th[8], th[12])]
        leg_hairs(B, [((th, sh, ta, out), l, .03)], M, 7, .03, .0028, i, C=.5)
    E = B.heap('Glaze@eyes'); St = B.heap(M)
    for s in (-1, 1): p = J[2] + A(s * .075, -.045, .06); e = p + A(s * .02, .03, .11); St.loft(bend([p - (0, .03, .03), p + (0, .01, .05), e], 3), [.02, .015, .014, .016, .018, .02, .022], 7, 2, C=.8); E.eye(e + (0, .004, .014), .029, (s * .25, 1, .15), 2, pupil=.4 if n == 1 else .6, slit=1 if n == 1 else .3); [K.spike([J[2] + A(s * .03, .0, .02), J[2] + A(s * .06, .1, .07), J[2] + A(s * (.14 + .05 * k), .2, .1 - .05 * k)], .005, 4, 2, C=.5) for k in range(2)]
    for s in (-1, 1): St.loft(bend([J[2] + A(s * .06, -.08, -.03), J[2] + A(s * .055, -.02, -.02), J[2] + A(s * .02, .01, -.05)], 3), [.03, .034, .034, .03, .026, .02, .012], 7, 2, C=.7); [St.loft(bend([J[2] + A(s * (.02 + .02 * k), .0, -.03), J[2] + A(s * (.024 + .02 * k), .035, -.05), J[2] + A(s * (.014 + .016 * k), .03, -.1)], 2), [.012, .011, .009, .007, .003], 5, 2, C=.8) for k in range(3)]
    if n == 2:
        for a, m in zip(*scatter(o, 40, lambda c, m: (m[:, 2] > .35) * (c[:, 1] < .28) * (np.abs(c[:, 1]) < .25), 6, .075)): K.spike([a - m * .02, a + m * .06, a + m * .11 - A(0, .03, 0)], .024, 6, 0, C=np.linspace(1.1, .4, 9))
    if n == 3:  # overgrown: barnacles, weed, a coral
        Ba = B.heap('Bone')
        for a, m in zip(*scatter(o, 36, lambda c, m: (m[:, 2] > .1) * 1., 6, .045)): r = q.uniform(.013, .03); f = lambda an, i, t: 1 + .1 * np.cos(an * 4); Ba.loft([a - m * .01, a + m * r * .8, a + m * r * 1.15, a + m * r * .7], r * np.array([1.15, .75, .5, .32]), 8, None, a, C=[.6, .9, 1.05, .25], form=f)
        W = B.heap('Creatures_Rag@accent')
        for a, m in zip(*scatter(o, 24, lambda c, m: (m[:, 2] > -.2) * (c[:, 1] < .1) * 1., 9, .06)): d = unit(A(a[0], a[1] - .3, -.35)); W.card(a, unit(m + d * .5), unit(m), q.uniform(.12, .26), .06, 3, None, C=.9, curl=-1.6)
        Co = B.heap('Horn@accent')
        for i in range(8): a = i * 2.4; b = A(-.12 + .04 * math.sin(a), -.08 + .04 * math.cos(a), .38); d = unit(A(math.sin(a) * .7, math.cos(a) * .7, 1)); L = q.uniform(.1, .19); e = b + d * L; Co.loft(bend([b, mix(b, e, .5) + A(.01, 0, 0), e], 2), [.018, .015, .013, .012, .015], 6, 0, C=np.linspace(.6, 1.1, 5)); Co.loft([mix(b, e, .5), mix(b, e, .7) + np.cross(d, (0, 0, 1)) * .07 + (0, 0, .03)], [.011, .011], 5, 0, C=[.8, 1.1])
    B.finish('Creatures/Crab_%d' % n, reach=.25)

def insect(form, n):
    mantis, hornet, beetle, ant, fly = [form == x for x in ('Mantis', 'Hornet', 'Beetle', 'Ant', 'Firefly')]; B = Body(form.lower() if (mantis or hornet) else 'ant', .0055, 120 + n + len(form)); J = B.J; H = J[2]; legs = [[6 + 3 * i, 7 + 3 * i, 8 + 3 * i] for i in range(6)]; M = 'Chitin@coat'; y = J[0][2]; K = B.heap('Horn'); D = B.heap(M); g = lambda a, b, c: H + A(a, b, c); tl = [3, 4, 5]; t0 = J[3]; f = {'Ant': 1.25, 'Beetle': 1.15, 'Mantis': 1.0, 'Hornet': 1.12, 'Firefly': 1.0}[form]
    accent = 'Chitin@accent'
    # thorax
    if mantis: B.tube([(0, -.13, y - .01), (0, .06, y + .02), (0, .18, y + .16), J[1] + (0, .01, .06), H - (0, .02, .06)], [.07, .085, .055, .06, .034], k=.03, skin=(0, 1, 2), steps=4).tube([J[1] + (0, -.05, -.06), J[1] + (0, -.0, .09)], [.065, .05], k=.03, skin=(0, 1), flat=((0, 1, 0), .6))
    elif ant: B.egg((0, .09, y + .035), (.085, .095, .085), k=.02, skin=0).egg((0, -.03, y + .01), (.07, .1, .07), k=.03, skin=0).tube([(0, .12, y + .03), H - (0, .06, .02)], [.04, .035], k=.02, skin=(0, 1, 2)).egg((0, -.14, y + .03), (.035, .035, .055), k=.012, skin=0)
    else: B.egg((0, .02, y + .01), (.125 if beetle or fly else .115, .16, .11), k=.02, skin=0).tube([(0, .14, y + .01), H - (0, .04, .02)], [.055, .045], k=.03, skin=(0, 1, 2))
    # head
    if mantis:
        B.egg(g(0, .02, .0), (.062, .042, .055), k=.02, skin=2).cone(g(0, .035, -.02), g(0, .05, -.085), .036, .014, k=.02, skin=2)
        for s in (-1, 1): B.egg(g(s * .075, .02, .035), (.04, .036, .05), (0, s * 28, 0), k=.008, skin=2)
    elif ant:
        B.egg(g(0, .01, .01), (.115 * f, .1, .09), k=.02, skin=2).egg(g(0, .08, -.02), (.07, .05, .05), k=.03, skin=2)
        for s in (-1, 1): B.egg(g(s * .065, -.03, .03), (.065, .07, .065), k=.03, skin=2)
    elif hornet:
        B.egg(g(0, .01, .005), (.105, .062, .095), k=.02, skin=2).egg(g(0, .05, -.035), (.05, .035, .05), k=.02, skin=2)
    else: B.egg(g(0, .02, -.01), (.09, .085, .062), k=.02, skin=2).egg(g(0, .09, -.015), (.055, .045, .035), k=.02, skin=2)
    # abdomen
    if ant or hornet:
        at_ = [(0, -.17, y + .03), (0, -.25, y + .04), (0, -.38, y + .035), (0, -.5, y), (0, -.6, y - .055)]; r = np.array([.025, .115, .15, .115, .02]) * (1.05 if ant else 1.); L = bend(at_, 5); rr = np.interp(np.linspace(0, 1, 21), np.linspace(0, 1, 5), r); cuts = 6
        for i in range(cuts):  # rings that overlap
            t = np.linspace(i / cuts, (i + 1.12) / cuts, 5); t = np.minimum(t, .995); P = np.stack([np.interp(t, np.linspace(0, 1, 21), L[:, k]) for k in range(3)], 1); R_ = np.interp(t, np.linspace(0, 1, 21), rr); band = hornet and i % 2 == (0 if n == 1 else 1); B.heap(accent if band else M).loft(P, R_ * np.array([.93, 1.0, 1.03, 1.05, .97]), 14, {'chain': tl, 'soft': 1.}, C=[.55, .9, 1, 1.05, .6], wide=1.06)
        K.spike([L[-1] + (0, .015, 0), L[-1] - (0, .05, .03), L[-1] - (0, .09, .085)], .015 if hornet else .008, 6, 5, C=np.linspace(.4, .15, 9))
        if ant and n == 2: D.hairs(*(lambda p: (p, [unit(x - (0, -.38, y)) for x in p]))([L[8] + r_ * .15 for r_ in [unit(A(math.sin(i * 2.4), math.cos(i * 1.7) * .8, .3 + math.cos(i * 2.4))) for i in range(120)]]), .04, .002, (0, -.5, 0), {'chain': tl}, C=.8)
    if mantis:
        at_ = [(0, -.1, y - .01), (0, -.25, y + .02), (0, -.45, y + .03), (0, -.62, y + .0), (0, -.74, y - .03)]; L = bend(at_, 5); rr = np.interp(np.linspace(0, 1, 21), [0, .3, .7, 1], [.06, .1, .085, .012]) * (1.12 if n == 2 else 1); D2 = B.heap('Chitin@light')
        for i in range(8): t = np.minimum(np.linspace(i / 8, (i + 1.1) / 8, 4), .995); P = np.stack([np.interp(t, np.linspace(0, 1, 21), L[:, k]) for k in range(3)], 1); D2.loft(P, np.interp(t, np.linspace(0, 1, 21), rr) * np.array([.95, 1.02, 1.05, .96]), 12, {'chain': tl, 'soft': 1.}, C=[.6, .95, 1, .6])
        W = B.heap('Creatures_Leaves@coat' if n == 2 else 'Chitin@coat')  # wing covers like a leaf
        for s in (-1, 1): b = A(s * .025, -.06, y + .085); (D.leaf(b, A(s * .07, -1, .06), A(s * .45, 0, 1), .72, .19, 7, {'chain': [0] + tl, 'soft': 1.}, C=.95, curl=-.22, shape=(.35, .8, 1, .95, .7, .3, .03), fold=.25, both=True))
        if n == 2: [D.leaf(J[l[1]], unit(J[l[2]] - J[l[1]]) * .3 + A(0, 0, .6), (1, 0, 0), .11, .1, 3, l[0], C=.8, both=True) for l in legs]; D.leaf(J[1] + (0, -.03, .07), (0, -1, .5), (0, 1, 1), .16, .24, 4, (0, 1), C=.9, shape=(.6, 1, .8, .05), both=True)
    if beetle or fly:  # wing cases
        S = B.heap('Shell@light' if beetle else M); wide = .235 if beetle else .16; dome = .19 if beetle else .13; Lb = .58 if beetle else .43
        for s in (-1, 1):
            V = []; U = []; F = []; C = []; R1, R2 = 13, 9
            for i in range(R1):
                t = i / (R1 - 1); y_ = .1 - Lb * t; env = max(.0, math.sin(math.pi * min(1, .2 + .8 * t)) ** .55 if t > .45 else math.sin(math.pi * (.2 + .8 * t)) ** .4); env = max(env, .04)
                for j in range(R2): a = j / (R2 - 1) * 1.78; groove = 1 - .018 * (math.cos(j * math.pi) > 0) * (0 < i < R1 - 1); V.append(A(s * (.004 + math.sin(a) * wide * env * groove), y_ - .02 * (1 - math.cos(a)), y - .01 + math.cos(a) * dome * env * groove + .045 * (1 - t))); U.append((a * wide, t * Lb)); C.append((.72 + .3 * math.cos(a)) * (.8 + .2 * (j % 2)))
            for i in range(R1 - 1):
                for j in range(R2 - 1): q = (i * R2 + j, i * R2 + j + 1, (i + 1) * R2 + j + 1, (i + 1) * R2 + j); F.append(q if s > 0 else q[::-1])
            F = [f_[::-1] for f_ in F]; S.put(V, F, U, C, {'chain': [0, 3], 'soft': .5} if fly else 0)
        B.egg((0, -.16, y - .04), (wide * .85, .27 if beetle else .24, .09), k=.03, skin=0)
        D.shield((0, .19, y + .005), (0, .06, y + .012), .15 if beetle else .125, .135 if beetle else .11, skin=0, C=1., cols=15, arc=1.6, rise=(.7, .92, 1.02, 1.03, .98), form=lambda a, t: 1 + .03 * np.cos(a * 4))
        if fly:
            G = B.heap('Glow@glow')
            for i in range(3): G.loft([(0, -.26 - .062 * i, y - .055), (0, -.275 - .062 * i, y - .058), (0, -.31 - .062 * i, y - .056), (0, -.318 - .062 * i, y - .05)], np.array([.09, .108, .1, .085]) * (1 - .17 * i), 10, {'chain': tl, 'soft': .6}, C=[.5, 1, 1, .5], wide=1.25)
    # jaws, horns, feelers
    for s in (-1, 1):
        if ant or hornet: k = (1.35 if n == 2 else 1.) * (1 if ant else .72); K.spike([g(s * .05, .1, -.045), g(s * .095 * k, .1 + .09 * k, -.055), g(s * .06 * k, .1 + .17 * k, -.06), g(s * .008, .1 + .185 * k, -.06)], .028, 7, 2, C=np.linspace(.4, .08, 13), wide=.6, power=.6); [K.spike([g(s * (.074 - .012 * i) * k, .1 + (.12 + .025 * i) * k, -.058), g(s * (.045 - .012 * i) * k, .1 + (.125 + .025 * i) * k, -.06)], .009, 4, 2, C=.35, steps=1) for i in range(3)]
        if beetle and n == 1:  # the antlers of a stag beetle
            P = [g(s * .045, .1, -.0), g(s * .13, .2, .015), g(s * .125, .34, .03), g(s * .035, .45, .04)]; K.spike(P, .036, 8, 2, C=np.linspace(.42, .1, 13), wide=.75, power=.55); l = bend(P, 8); [K.spike([l[i], l[i] + A(-s * .07 * k, .02, .0)], .014, 5, 2, C=[.3, .1], steps=1) for i, k in ((9, 1.), (17, .6), (13, .5))]
        if beetle and n == 2 or fly: K.spike([g(s * .03, .12, -.03), g(s * .05, .16, -.035), g(s * .01, .19, -.035)], .014, 5, 2, C=.4)
        if mantis: K.spike([g(s * .015, .05, -.08), g(s * .028, .065, -.11), g(s * .004, .06, -.125)], .01, 5, 2, C=.4)
        fe = {'Ant': [(.04, .08, .05), (.1, .13, .16), (.12, .28, .13), (.13, .38, .03)], 'Hornet': [(.03, .05, .05), (.06, .12, .1), (.1, .2, .06), (.12, .25, -.02)], 'Beetle': [(.06, .08, .01), (.14, .12, .04), (.17, .2, .03), (.19, .24, .0)], 'Mantis': [(.018, .035, .05), (.05, .09, .15), (.11, .2, .22), (.2, .34, .2)], 'Firefly': [(.03, .09, .02), (.08, .17, .1), (.14, .28, .1), (.2, .36, .04)]}[form]; L_ = bend([g(s * a, b, c) for a, b, c in fe], 4); B.heap(M).loft(L_, np.interp(np.linspace(0, 1, 13), [0, .1, .4, .42, 1], [.013, .009, .009, .013, .005] if not mantis else [.007, .005, .0035, .003, .0015]) * (1 + .22 * (np.arange(13) % 2)), 6, 2, C=.55)
    if beetle and n == 2: K.spike([g(0, .09, .03), g(0, .2, .06), g(0, .29, .16), g(0, .28, .31)], .042, 8, 2, C=np.linspace(.5, .12, 13), power=.6); K.spike([(0, .1, y + .14), (0, .22, y + .22), (0, .36, y + .27), (0, .46, y + .22)], .036, 8, 0, C=np.linspace(.5, .12, 13), power=.65); [K.spike([g(0, .285, .2), g(s * .035, .33, .3)], .016, 5, 2, C=.4, steps=1) for s in (-1, 1)]
    if n == 3:
        if ant: [K.spike([(s * .07, .1 - .12 * i, y + .06), (s * (.12 + .02 * i), .06 - .15 * i, y + .15), (s * (.14 + .02 * i), -.04 - .16 * i, y + .2)], .022, 6, 0, C=np.linspace(.6, .15, 9)) for s in (-1, 1) for i in range(2)]; [K.spike([g(s * .07, .1, -.03), g(s * .1, .24, -.025), g(s * .085, .4, -.02), g(s * .03, .44, -.02)], .024, 7, 2, C=np.linspace(.4, .1, 13), wide=.7, power=.5) for s in (-1, 1)]
        if beetle: [K.spike([(s * .1, .12, y + .1), (s * .17, .26, y + .17), (s * .13, .42, y + .2), (s * .06, .5, y + .16)], .034, 8, 0, C=np.linspace(.5, .12, 13), power=.6) for s in (-1, 1)]; K.spike([g(0, .08, .02), g(0, .17, .08), g(0, .2, .22)], .032, 7, 2, C=np.linspace(.5, .12, 9)); [K.spike([(s * (.05 + .06 * (i % 2)), .02 - .085 * i, y + .165 - .012 * i), (s * (.06 + .075 * (i % 2)), -.01 - .085 * i, y + .215 - .012 * i), (s * (.06 + .08 * (i % 2)), -.05 - .085 * i, y + .235 - .012 * i)], .017, 5, 0, C=np.linspace(.6, .2, 5), steps=2) for s in (-1, 1) for i in range(5)]
        if mantis: K.spike([g(0, .0, .05), g(0, -.03, .13), g(0, -.09, .2)], .026, 6, 2, C=np.linspace(.7, .3, 9)); [K.spike([L[4 + 2 * i] + (s * rr[4 + 2 * i] * .8, 0, .02), L[4 + 2 * i] + (s * (rr[4 + 2 * i] + .05), -.05, .06)], .016, 5, {'chain': tl}, C=[.8, .3], steps=1) for s in (-1, 1) for i in range(7)]; [D.leaf(mix(J[l[0]], J[l[1]], .6), (0, -.3, -1), out_, .13, .1, 3, l[0], C=.85, both=True) for l in legs for out_ in [unit(A(J[l[2]][0], 0, 0))]]
        if hornet: [K.loft(bend([L[-1] + (x * .004, .03, 0), L[-1] + (x * .012, -.16, .03), L[-1] + (x * .02, -.36, -.06)], 4), np.linspace(.008, .002, 9), 5, 5, C=.35) for x in (-1, 0, 1)]
        if fly: [B.heap('Creatures_Wing@light').card((s * .05, .06 - .05 * i, y + .1), (s, -.5 - .5 * i, .32), (0, 0, 1), .55 - .12 * i, .2, 3, 0, C=1., widths=(.3, 1, 1, .5)) for s in (-1, 1) for i in range(2)]; [K.spike([g(s * (.05 + .035 * i), .1 + .06 * i, .03 + .03 * i), g(s * (.05 + .035 * i) + s * .05, .1 + .06 * i, .09 + .03 * i)], .0045, 4, 2, C=.5, steps=1) for s in (-1, 1) for i in range(5)]
    E = B.heap('Glaze@eyes')
    for s in (-1, 1):
        if mantis: E.eye(g(s * .08, .035, .04), .036, (s * .7, .9, .15), 2, pupil=.17)
        elif hornet: [E.eye(g(s * (.075 - .008 * i), .042 - .004 * abs(i - 1), .045 - .03 * i), .034 - .004 * abs(i - 1), (s * .8, .8, .1), 2, pupil=.1) for i in range(3)]
        elif ant: E.eye(g(s * .098 * f, .035, .04), .025, (s, .5, .35), 2, pupil=.02); B.tube([g(s * .13, -.01, .075), g(s * .1, .06, .07), g(s * .045, .1, .045)], [.02, .024, .016], k=.02, skin=2, steps=3)
        else: E.eye(g(s * .08, .06, .01), .021, (s, .6, .3), 2, pupil=.02)
    if hornet or ant: [E.eye(g(x, .05, .09 - abs(x) * .3), .0085, (0, .4, 1), 2, pupil=.1) for x in (-.02, .02)]
    # arms of the mantis: folded blades with spines
    if mantis:
        for s, l in zip((-1, 1), ([24, 25, 26], [27, 28, 29])):
            a, b, c = J[l]; D.loft(bend([a - unit(b - a) * .06, mix(a, b, .5), b], 4), [.03, .036, .034, .032, .032, .034, .03, .026, .02], 9, l[0], C=np.linspace(.7, 1, 9)); D.loft(bend([b - unit(c - b) * .03, mix(b, c, .35) - (0, 0, .012), mix(b, c, .8), c + unit(c - b) * .01], 4), [.02, .035, .045, .048, .047, .043, .038, .033, .028, .025, .023, .021, .014], 9, l[1], C=np.linspace(.75, 1.05, 13), wide=.62)
            bl = [c + (0, .0, .005), c + A(0, .03, -.09), c + A(0, -.03, -.2), c + A(0, -.15, -.3)]; D.loft(bend(bl[:3] + [c + A(0, -.075, -.245)], 4), [.022, .024, .025, .024, .022, .021, .02, .018, .016, .014, .012, .01, .009], 7, l[2], C=np.linspace(1, .7, 13), wide=.6); K.spike([c + A(0, -.05, -.225), c + A(0, -.11, -.28), c + A(0, -.19, -.29)], .013, 6, l[2], C=np.linspace(.5, .15, 9)); L_ = bend(bl, 5)
            for i in range(6): p = L_[2 + i * 2]; K.spike([p - (0, .012, 0), p + A(s * -.006, -.05, -.012 - .004 * i)], .0065, 4, l[2], C=[.6, .25], steps=1); q_ = mix(b, c, .25 + .11 * i) - A(0, 0, .035); K.spike([q_, q_ + A(-s * .008, .012, -.045 - .012 * (i % 2))], .0075, 4, l[1], C=[.6, .25], steps=1)
    if hornet:
        for s, (a, b) in zip((-1, 1), ([24, 25], [26, 27])):  # clear wings with veins
            W = B.heap('Creatures_Wing@light'); P = J[a]; sk = {'chain': (a, b), 'soft': 1.}
            for dy, L_, w_, z_ in ((0, .72, .2, .012), (-.045, .5, .16, -.004)): W.card(P + A(s * -.02, dy, z_), A(s, -.12 - 3 * -dy, .03), (0, 0, 1), L_, w_, 4, sk, C=1., widths=(.25, .75, 1, .95, .45), side=-s * .25, v1=.9); K.loft(bend([P + A(0, dy + .02, z_ + .003), P + A(s * L_ * .5, dy + .055 - .06 * -dy, z_ + .02), P + A(s * L_ * .93, dy - .02, z_ + .01)], 3), np.linspace(.008, .002, 7), 4, sk, C=.4)
        p, m = np.array([[math.sin(i * 2.4) * .1, .02 + math.cos(i * 1.3) * .12, y + .1 * abs(math.cos(i * 2.4))] for i in range(220)]), None; m = np.array([unit(x - (0, .02, y)) for x in p]); B.heap('FurShort@coat').hairs((0, .02, y) + m * (.12, .16, .108), m, .032, .0025, (0, -.5, 0), 0, C=.9)
    for i, l in enumerate(legs): th, sh, ta, out = limb(B, l, {'Ant': .02, 'Beetle': .026, 'Mantis': .0165, 'Hornet': .0165, 'Firefly': .015}[form] * (1.12 if i > 3 else 1), M, bow=.05, C=.75); leg_hairs(B, [((th, sh, ta, out), l, .02)], 'Horn', 9 if form != 'Beetle' else 6, .022, .0022, i, C=.4)
    shape = lambda c, m: c + m * (.002 * fbm(c * 22, 3, 2) - .005 * np.exp(-(c[:, 0] / .006) ** 2) * (m[:, 2] > .2) + .0016 * smooth(cells(c * 60, 3)[1], 0, .4))[:, None]
    B.carve(3600 if not beetle else 4200, M, shape, lambda c, m: .66 + .3 * smooth(m[:, 2], -.6, .6), split=[('Chitin@light', lambda c, m: -m[:, 2] - .5)] + ([(accent, lambda c, m: np.where((c[:, 1] < .12), .035 - np.abs(np.abs(c[:, 0]) - .05) - .01, -1))] if hornet else []), scale=1.6, crease=50)
    B.finish('Creatures/%s_%d' % (form, n), reach=.18)

def centipede(n):
    B = Body('centipede', .006, 140 + n); J = B.J; H = J[4]; tl = list(range(5, 14)); line = [J[t] for t in tl[::-1]] + [J[0]] + [J[i] for i in (1, 2, 3, 4)]; ids = tl[::-1] + [0, 1, 2, 3, 4]; X = np.array(line); M = 'Chitin@coat'; S = B.heap(M); K = B.heap('Horn'); L = B.heap('Chitin@accent'); per = 2; segs = []; q = np.random.RandomState(n); wd = {1: 1., 2: .82, 3: 1.18}[n]
    for i in range(len(X) - 1): segs += [(mix(X[i], X[i + 1], k / per), mix(X[i], X[i + 1], (k + 1) / per), (ids[i], ids[i + 1])) for k in range(per)]
    N = len(segs); sk_t = B.weights
    chain_t, chain_n = [0] + tl, [0, 1, 2, 3, 4]; both_ = lambda p: np.where((p[:, 1] > .0)[:, None], B.weights(p, {'chain': chain_n, 'soft': .6}), B.weights(p, {'chain': chain_t, 'soft': .6}))
    for i, (a, b, _) in enumerate(segs):
        t = i / (N - 1); r = (.07 + .072 * smooth(np.array([t]), 0, .3)[0]) * wd * (1 if t < .95 else .92); d = unit(b - a); m_ = mix(a, b, .5); ridge = {1: lambda a_, tt: 1 + .03 * np.cos(a_ * 6), 2: lambda a_, tt: 1 + .07 * np.exp(-(a_ / .2) ** 2), 3: lambda a_, tt: 1 + .08 * np.exp(-((np.abs(a_) - .9) / .16) ** 2) + .06 * np.exp(-(a_ / .12) ** 2)}[n]
        S.shield(b + d * .015, a - d * .012, r, r * {1: .55, 2: .68, 3: .62}[n], skin=both_, at=m_, C=(1. if i % 2 else .82), form=ridge, cols=11, arc=1.72, rise=(.86, .97, 1., 1.04, 1.09)); B.heap('Chitin@light').loft([a, mix(a, b, .5), b], [r * .8, r * .9, r * .8], 8, both_, m_, C=[.45, .85, .45], wide=1., form=lambda a_, i_, t_: np.where(np.cos(a_) > 0, .3, .52))
        for s in (-1, 1):  # legs: thin, bent, running in a wave
            w = np.cross(d, (0, 0, 1)) * s; w = unit(w); ph = math.sin(i * 1.1 + (0 if s > 0 else 1.2)); ln = {1: .3, 2: .42, 3: .26}[n] * (.65 + .5 * math.sin(math.pi * min(1, .15 + t))); back = -d * (.05 + .1 * (1 - t) + .035 * ph); h = m_ + w * r * .85 - (0, 0, .012); gnd = .0 if a[1] < .05 else max(0, m_[2] - .2); kn = h + w * ln * .42 + back * .4 + A(0, 0, .07 + .02 * ph); ft = h + w * ln + back * 1.3; ft[2] = gnd + .004 + .02 * max(0, ph)
            if i == 0: kn = h - d * .2 + w * .06 + (0, 0, .06); ft = h - d * .42 + w * .1 + (0, 0, .0)
            L.loft(bend([h, mix(h, kn, .6) + (0, 0, .015), kn, mix(kn, ft, .55) + w * .012, ft], 2), np.array([.017, .02, .014, .017, .0125, .0125, .009, .006, .0025]) * (1.25 if n == 3 else .85 if n == 2 else 1.), 5, both_, m_, C=[.6, 1, .7, 1, .7, 1, .8, .5, .3])
            if n == 3: K.spike([m_ + w * r * .88 + (0, 0, .02), m_ + w * (r + .05) - d * .03 + (0, 0, .035)], .013, 5, both_, m_, C=[.8, .3], steps=1)
    g = lambda x, y, z: H + A(x, y, z); u = unit(J[4] - J[3])
    B.egg(g(0, .02, .0), (.13 * wd, .13, .05), (8, 0, 0), k=.02, skin=4).egg(g(0, .11, -.01), (.085 * wd, .05, .03), k=.03, skin=4); [B.tube([g(s * .11 * wd, -.03, .035), g(s * .09 * wd, .07, .04), g(s * .04, .13, .02)], [.014, .02, .012], k=.015, skin=4, steps=3) for s in (-1, 1)]
    for s in (-1, 1): B.egg(g(s * .075 * wd, .0, -.035), (.06, .08, .038), k=.02, skin=4)
    B.carve(2200, 'Chitin@accent', lambda c, m: c + m * (.0022 * fbm(c * 24, 3, 3) - .006 * np.exp(-((c[:, 0]) / .006) ** 2) * (m[:, 2] > .2))[:, None], lambda c, m: .7 + .3 * smooth(m[:, 2], -.5, .6), cavity=.4, crease=50); E = B.heap('Glaze@eyes')
    for s in (-1, 1):
        k = {1: 1., 2: .85, 3: 1.35}[n]; K.spike([g(s * .1 * wd, .03, -.045), g(s * .155 * k, .13 * k, -.055), g(s * .1 * k, .23 * k, -.06), g(s * .012, .25 * k, -.065)], .034 * k ** .5, 8, 4, C=np.linspace(.4, .06, 13), power=.65)
        for i in range(2): K.spike([g(s * (.03 + .02 * i), .13, -.03), g(s * (.045 + .02 * i), .17, -.035), g(s * .012, .19, -.04)], .011, 5, 4, C=.35)
        ln = {1: 1., 2: 1.6, 3: .8}[n]; fe = bend([g(s * .045, .12, .02), g(s * .12, .24 * ln, .13), g(s * .24, .38 * ln, .13), g(s * .36, .46 * ln, .02)], 6); L.loft(fe, np.linspace(.0135, .004, 19) * (1 + .25 * (np.arange(19) % 2)), 6, 4, C=.8)
        [E.eye(g(s * (.075 + .02 * (i % 2)) * wd, .075 - .024 * (i // 2), .035 - .006 * (i % 2)), .0145 - .002 * (i // 2), (s * .8, .7, .5), 4, pupil=.42) for i in range(4)]
    B.finish('Creatures/Centipede_%d' % n, reach=.18)

MAKE = {'Spider': (spider, 4), 'Scorpion': (scorpion, 3), 'Centipede': (centipede, 3)}  # the crab: Creatures_crab.py
MAKE.update({k: ((lambda n, k=k: insect(k, n)), 3) for k in ('Ant', 'Beetle', 'Mantis', 'Hornet', 'Firefly')})
if __name__ == '__main__':
    for k, (f, c) in MAKE.items():
        for i in range(1, c + 1):
            if not ARGS or k in ARGS or '%s_%d' % (k, i) in ARGS: f(i)
