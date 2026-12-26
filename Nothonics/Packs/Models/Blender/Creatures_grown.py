"""Creatures that grew or oozed: angry trees, and mounds of moss, slime, tar and earth. Names as arguments make only those: bl.sh Creatures_grown.py Tree_2"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *
Body.counter = .1

def skull(B, at, size, way, skin, C=.9, jaw=True):
    """A small human-like skull of bone, half hidden in something."""
    H = B.heap('Bone'); M = np.array(Vector((0, 1, 0)).rotation_difference(Vector(unit(way))).to_matrix()); p = lambda x, y, z: A(*at) + M @ (A(x, y, z) * size); f = np.linspace(0, math.pi, 7)
    H.loft([p(0, -.5 * math.cos(x), .12 + .0 * x) for x in f], size * np.maximum(.44 * np.sin(f), .02), 10, skin, C=C, wide=.86, up=M @ A(0, 0, 1)); H.loft(bend([p(0, .2, -.05), p(0, .43, -.12), p(0, .46, -.36)], 2), size * np.array([.3, .3, .27, .23, .17]), 8, skin, C=C * .95, up=M @ A(0, 1, 0))
    D = B.heap('Coal')
    for m in (-1, 1): D.loft([p(m * .15, .3, .0), p(m * .17, .462, -.02)], size * np.array([.1, .115]), 7, skin, C=.25)
    D.loft([p(0, .4, -.18), p(0, .485, -.2)], size * np.array([.04, .06]), 4, skin, C=.25)
    for i in range(5): H.spike([p(-.12 + .06 * i, .44, -.34), p(-.12 + .06 * i, .45, -.46)], size * .034, 4, skin, C=C, steps=1, power=.3, tip=.6)
    if jaw: H.loft(bend([p(-.24, .05, -.3), p(-.17, .36, -.58), p(.17, .36, -.58), p(.24, .05, -.3)], 3), size * .065, 5, skin, C=C * .85)
def mushroom(B, at, r, way=(0, 0, 1), skin=None, mat_='Creatures_Flesh', C=1.):
    w = unit(way); H = B.heap(mat_); at = np.asarray(at, float); B.heap('Bone').loft([at - w * r * .4, at + w * r * 1.1], [r * .28, r * .2], 5, skin, at, C=.8); H.loft([at + w * r * q for q in (.95, 1.0, 1.3, 1.6, 1.75)], r * np.array([.7, 1.0, .85, .45, .06]), 8, skin, at, C=np.array([.45, .8, 1, 1, 1]) * C)

def tree(n):
    B = Body('tree', .0105, 50 + n); J = B.J; H = J[2]; legs = [[7, 8, 9], [14, 15, 16]]; arms = [[3, 4, 5, 6], [10, 11, 12, 13]]; f = {1: 1.12, 2: .86, 3: .92, 4: 1.35}[n]; hold = [2]
    B.tube([(0, 0, .68), (.01, -.01, .95), (.02 * (n - 2), -.02, 1.25), (0, 0, 1.55), (0, -.02, 1.86)], f * A(.2, .19, .175, .2, .15), k=.05, skin=(0, 1, 2), steps=5)
    q = np.random.RandomState(40 + n)
    for i in range(6 if n != 2 else 5):  # ropes of wood that wind around the trunk
        a = i * 1.05 + q.uniform(-.2, .2); r = f * .185; B.tube([A(math.sin(a + t * 1.3) * r * (1.15 - .25 * t * (1 - t) * 4), math.cos(a + t * 1.3) * r * (1.1 - .2 * t), .66 + 1.1 * t) for t in np.linspace(0, 1, 6)], [.07 * f, .055 * f, .045 * f, .04 * f, .05 * f, .06 * f], k=.03, skin=(0, 1, 2), steps=3)
    for s, l in zip((-1, 1), legs):
        h, kn, ft = J[l]; out = A(s, 0, 0); sk = {'chain': l, 'soft': .5}
        for i in range(3 if n != 4 else 4): a = i * 2.1 + s; w = A(math.sin(a), math.cos(a), 0) * .055 * f; w2 = A(math.sin(a + 1.6), math.cos(a + 1.6), 0) * .06 * f; w3 = A(math.sin(a + 3), math.cos(a + 3), 0) * .055 * f; B.tube([h + w * 1.1 + A(-s * .04, 0, .12), h + w, mix(h, kn, .55) + w2, kn + w2 * .8, mix(kn, ft, .5) + w3, ft + w3 + (0, 0, .05)], f * A(.085, .085, .07, .06, .058, .07), k=.025, skin=sk, steps=4)
        B.egg(kn + (0, .03, .0), (.085 * f, .08 * f, .075), k=.04, skin=sk)
        for i in range(7):  # toes of root
            a = i * .9 + .2 * s; L = q.uniform(.2, .34) * (1.25 if n == 4 else 1); d = A(math.sin(a), math.cos(a), 0); e = np.cross(d, (0, 0, 1)) * q.uniform(-.08, .08); B.tube([ft + (0, 0, .07), ft + d * L * .42 + e + (0, 0, .055), ft + d * L * .75 - e * .5 + (0, 0, .012), ft + d * L - (0, 0, .035)], [.062 * f, .046 * f, .028, .009], k=.03, skin=l[2], steps=3)
    for s, l in zip((-1, 1), arms):
        P = J[l]; sk = {'chain': l, 'soft': .6}; t = {1: 1., 2: .8, 3: .75, 4: 1.3}[n]; B.tube([A(s * .08, 0, 1.36), P[0] + (0, 0, .02), mix(P[0], P[1], .6) + (0, 0, .045), P[1] + (0, 0, .01), mix(P[1], P[2], .6) - (0, .0, .025), P[2], P[3]], t * A(.12, .1, .078, .082, .06, .064, .055), k=.035, skin=sk, steps=4)
        for i in range(2): a = i * 3.14 + s; o = A(0, math.sin(a), math.cos(a)); B.tube([P[0] + o * .055 * t, mix(P[0], P[1], .5) - o * .05 * t + (0, 0, .03), P[1] + o * .05 * t, P[2] - o * .035 * t, P[3]], t * A(.045, .034, .03, .028, .022), k=.02, skin=sk, steps=4)
        d = unit(P[3] - P[2]); v = np.cross(d, (0, 0, 1)); L = {1: 1., 2: 1.45, 3: 1.25, 4: .9}[n]
        for i in range(5):  # fingers of twigs
            a = (i - 1.6) * .42; w = d * math.cos(a) + v * math.sin(a) * s * -1; k = P[3] + w * .02; j = L * (.17 if i else .13); w = w if i else unit(w - (0, 0, .5)); B.tube([k, k + w * j * .55 + (0, 0, .03), k + w * j - (0, 0, .01), k + w * j * 1.5 - A(0, 0, .09 * L)], t * A(.034, .026, .017, .006), k=.012, skin=l[3], steps=3)
        for i in range(3): p = mix(P[i // 2], P[i // 2 + 1], .4 + .3 * (i % 2)); e = unit(A(s * .4, q.uniform(-.8, .2), 1)); B.tube([p, p + e * .1, p + e * .2 + A(s * .05, -.03, .02)], [.026 * t, .015 * t, .005], k=.015, skin=sk, steps=2)
    # the crown's boughs
    tips = []; bough = {1: 7, 2: 8, 3: 6, 4: 4}[n]
    for i in range(bough):
        a = i * 2.4 + n; o = A(math.sin(a), math.cos(a), 0); up = {1: .42, 2: .62, 3: .36, 4: .2}[n] * q.uniform(.75, 1.15); w = {1: .36, 2: .42, 3: .3, 4: .24}[n] * q.uniform(.8, 1.2); b = A(0, -.02, 1.74) + o * .06; m = b + o * w * .45 + (0, 0, up * .35); e = b + o * w + (0, 0, up); r = f * (.075 if n != 2 else .06); B.tube([b - (0, 0, .08), m, mix(m, e, .5) + np.cross(o, (0, 0, 1)) * .05, e], [r, r * .66, r * .4, r * .14], k=.04, skin=2, steps=4); tips += [e, m]
        for j in range(2 if n != 4 else 1): c = mix(m, e, .35 + .4 * j); d = unit(o * .6 + A(q.uniform(-.7, .7), q.uniform(-.7, .7), .8)); L = w * q.uniform(.4, .7); g = c + d * L; B.tube([c, mix(c, g, .5) + (0, 0, .02), g], [r * .4, r * .22, r * .07], k=.015, skin=2, steps=3); tips.append(g)
    # the face, in the bark
    y = .2 * f; e = lambda x, yy, z: A(x, y + yy, 1.52 + z); wide = {1: 1., 2: .9, 3: .9, 4: 1.2}[n]
    B.egg((0, .06 * f, 1.5), (.155 * f, .14 * f, .22), k=.05, skin=2)
    for m in (-1, 1):
        B.tube([e(m * .165 * wide, -.09, .13 if n != 3 else .06), e(m * .1 * wide, .0, .105), e(m * .035, .035, .055)], [.03, .04, .034], k=.02, skin=2, steps=3)  # brows, drawn down
        B.tube([e(m * .15 * wide, -.075, -.03), e(m * .1 * wide, -.0, -.03), e(m * .055, .015, -.075)], [.025, .03, .02], k=.03, skin=2, steps=3)
        B.egg(e(m * .078 * wide, .0, .035), (.046, .06, .03), (0, m * 20, 0), k=.012, skin=2, op='cut')
        B.tube([e(m * .15 * wide, -.07, -.2), e(m * .12 * wide, -.01, -.12)], [.04, .02], k=.03, skin=2)
    B.tube([e(0, .0, .07), e(.0, .055, -.01), e(.012, .1 if n != 2 else .15, -.055), e(.02, .11 if n != 2 else .24, -.07)], [.03, .038, .03, .02], k=.018, skin=2, steps=3)  # a broken branch for a nose
    B.tube([e(-.12 * wide, -.05, -.235), e(-.06, .03, -.27), e(.06, .03, -.27), e(.12 * wide, -.05, -.235)], [.03, .04, .04, .03], k=.03, skin=2, steps=3)
    mo = [e(-.12 * wide, .0, -.17 + .015 * (n == 3)), e(-.05, .03, -.155), e(.03, .03, -.16), e(.12 * wide, .0, -.175)]; B.tube(mo, [.018, .036, .04, .014], k=.008, skin=2, op='cut', steps=4, flat=((0, 1, 0), 2.2)); mouth = B.prims[-1]['d']
    if n == 2: B.egg((.02, .19, 1.06), (.07, .12, .14), k=.02, skin=0, op='cut'); hole = B.prims[-1]['d']
    if n == 4: B.egg((-.1, .24, 1.05), (.06, .1, .07), k=.02, skin=0, op='cut'); hole = B.prims[-1]['d']
    def shape(c, nn):
        w = c + .035 * np.stack([noise(c * 3.5, 1), noise(c * 3.5, 2), noise(c * 3.5, 3)], 1); lim = smooth(np.abs(c[:, 0]), .24, .34) * smooth(c[:, 2], .8, .95) * smooth(1.75 - c[:, 2], 0, .1); g1 = noise(w * [17, 17, 3.2], 5); g2 = noise(w * [3.4, 15, 15], 5); g = g1 * (1 - lim) + g2 * lim; cut_ = np.exp(-(g / .16) ** 2); fine = fbm(c * 24, 3, 3); d = -.017 * cut_ + .006 * np.abs(g) + .0035 * fine; face = np.exp(-(((c - e(0, 0, -.03)) / [.13, .12, .16]) ** 2).sum(1)); return c + nn * (d * (1 - .55 * face) * smooth(c[:, 2], -.02, .1) * {1: 1., 2: .9, 3: .7, 4: 1.2}[n])[:, None]
    moss = lambda c, m: np.where(c[:, 2] > .02, m[:, 2] - {1: .62, 2: 1.5, 3: .8, 4: .42}[n] + .45 * fbm(c * 5, 3, 6) - .3 * np.exp(-(((c - e(0, 0, 0)) / .2) ** 2).sum(1)), -1)
    dark = lambda c, m: np.where(mouth(c) < .012, .4, 1.) * (.78 + .16 * fbm(c * 4, 3, 9) + .1 * smooth(c[:, 2], 0, 1.5)) * (1 if n not in (2, 4) else np.where(hole(c) < .01, .3, 1.))
    B.carve({1: 11500, 2: 12500, 3: 11500, 4: 12500}[n], 'BarkDead@coat' if n == 2 else 'BarkOak@coat', shape, dark, split=[] if n == 2 else [('Moss', moss)], cavity=.45, scale=1.)
    E = B.heap('Glow@eyes')
    for m in (-1, 1): E.eye(e(m * .078 * wide, -.018, .032), .03, (m * .15, 1, -.05), 2, pupil=.22, slit=.6)
    T = B.heap('WoodPale')  # splinters for teeth
    for i in range(11):
        t = (i + .5) / 11; p = np.array([np.interp(t, np.linspace(0, 1, 4), np.array(mo)[:, k]) for k in range(3)]); w = .036 * math.sin(math.pi * t) + .012; k = 1 if i % 2 else -1; T.spike([p + A(0, .0, k * w * 1.05), p + A(q.uniform(-.008, .008), .008, -k * w * .55)], .0115, 4, 2, C=np.linspace(.4, .9, 2), steps=1, wide=.6)
    L = B.heap('Creatures_Leaves@light')
    def clump(c, r, k, C, droop=.0, size=.3, skin=2):
        for i in range(k): d = unit(q.normal(size=3) + A(0, 0, .35)); p = c + d * r * q.uniform(.35, .95); w = unit(d + q.normal(size=3) * .45 + A(0, 0, -droop)); L.card(p - w * size * .35, w, unit(np.cross(w, q.normal(size=3))), size * q.uniform(.8, 1.2), size * .95, 2, skin, C=C * (.62 + .38 * smooth(d[2], -.6, .8)) * q.uniform(.85, 1.1), curl=q.uniform(-.7, .3))
    if n == 1:
        for t in tips: clump(t, .2, 15, 1., size=.33)
        clump(A(0, -.05, 2.05), .3, 40, .75, size=.36)
        for s, l in zip((-1, 1), arms): clump(mix(J[l[1]], J[l[2]], .3) + (0, -.03, .14), .09, 7, .9, size=.22, skin=l[1])
        for i in range(3): mushroom(B, (.2 * f * math.sin(2.4 + i * .5), .2 * f * math.cos(2.4 + i * .5), 1. + .07 * i), .03, unit(A(math.sin(2.4 + i * .5), math.cos(2.4 + i * .5), .5)), 0)
    if n == 2:
        for i in range(6): a = -.9 + i * .16; mushroom(B, (.185 * math.sin(a - .7), .185 * math.cos(a - .7), .92 + .06 * i), .026 + .008 * (i % 3), unit(A(math.sin(a - .7), math.cos(a - .7), .6)), 0)
        W = B.heap('Creatures_Rag@accent')  # old webs and moss in the boughs
        for i in range(7): W.card(tips[i * 2 + 1] + (0, 0, .01), (q.uniform(-.2, .2), q.uniform(-.2, .2), -1), unit(A(q.uniform(-1, 1), 1, 0)), q.uniform(.22, .4), .16, 3, 2, C=.8, curl=.2)
        for i in range(5): L.card(tips[i * 3], unit(q.normal(size=3) + (0, 0, .3)), (0, 1, .2), .15, .13, 1, 2, C=.7)
        E.loft([A(.02, .13, 1.06 + .05 * math.cos(x)) for x in np.linspace(0, math.pi, 5)], np.maximum(.04 * np.sin(np.linspace(0, math.pi, 5)), .002), 7, 0, C=.7)
    if n == 3:  # a willow: hair of hanging leaves
        clump(A(0, -.05, 1.98), .2, 34, .85, size=.27)
        for i in range(64):
            a = i * 2.4; r = .1 + .32 * (i / 64) ** .5; b = A(math.sin(a) * r, math.cos(a) * r - .03, 2.12 - r * .55 + q.uniform(-.05, .05)); o = A(math.sin(a), math.cos(a), 0)
            if o[1] > .35 and abs(o[0]) < .62 and r > .22: b[2] += .12; Lh = q.uniform(.22, .34)
            else: Lh = q.uniform(.6, 1.05)
            m = b + o * .13 + (0, 0, .02); L.card(b, unit(o + (0, 0, .5)), o + A(0, 0, .1), Lh, .17, 5, 2, C=q.uniform(.65, 1.), curl=-2.2, widths=(.7, 1, 1, .8, .5))
        for s, l in zip((-1, 1), arms):
            for i in range(9): p = mix(J[l[0]], J[l[3]], .15 + .09 * i) + (0, 0, .0); L.card(p, unit(A(s * .1, q.uniform(-.3, .3), -1)), (0, 1, 0), q.uniform(.2, .42), .13, 2, l[min(3, i // 3)], C=.8, curl=.3)
    if n == 4:
        for t in tips: clump(t, .12, 7, .9, size=.24)
        V = B.heap('BarkCedar')
        for i in range(4): a0 = i * 1.6; V.loft(bend([A(math.sin(a0 + t * 4) * (.285 + .02 * math.sin(t * 9)), math.cos(a0 + t * 4) * .28, .7 + .95 * t) for t in np.linspace(0, 1, 7)], 3), np.linspace(.016, .007, 19), 5, (0, 1, 2), C=.8)
        for i in range(34): a = i * 2.4; z = .72 + .95 * i / 34; o = A(math.sin(a), math.cos(a) * .95, 0); (abs(o[0]) > .55 or o[1] < 0 or z < 1.25) and L.card(o * .29 + (0, 0, z), unit(o * .4 + A(0, 0, -.8)), o, .15, .13, 1, (0, 1, 2), C=.8)
        for i in range(5): a = 1.9 + i * .22; mushroom(B, (.3 * math.sin(a), .29 * math.cos(a), .86 + .09 * i), .05 - .005 * i, unit(A(math.sin(a), math.cos(a), .7)), 0)
        rk = B.heap('RockGranite')  # stones that its roots carry
        for s, l in zip((-1, 1), legs): o = rock((.17, .15, .12), 3 + s, 160); place(o, J[l[2]] + A(s * .06, .12, .015)); B.part(o, l[2], .9)
    B.finish('Creatures/Tree_%d' % n, reach=.5)

def mound(n):
    B = Body('mound', .009, 60 + n); J = B.J; H = J[2]; arms = [[3, 4, 5, 6], [7, 8, 9, 10]]; q = np.random.RandomState(60 + n); e = lambda x, y, z: H + A(x, y, z)
    moss, slime, tar, earth = n == 1, n == 2, n == 3, n == 4
    B.egg((0, -.02, .2), (.52, .5, .3) if not slime else (.5, .48, .27), k=.05, skin=0).egg((0, 0, .5), (.4, .37, .38), k=.12, skin=0).egg(e(0, 0, 0), (.25, .24, .22), k=.14, skin=(1, 2)).egg((0, -.12, .75), (.26, .22, .2), k=.1, skin=(0, 1))
    for i in range(15 if not slime else 11): a = i * 2.4; r = q.uniform(.08, .15); B.egg((math.sin(a) * .46, math.cos(a) * .43, .06 + .03 * i), (r * 1.15, r, r * .85), k=.06, skin=0)
    for s, l in zip((-1, 1), arms):
        P = J[l]; t = {1: 1., 2: .85, 3: .9, 4: 1.12}[n]; sk = {'chain': [0] + l, 'soft': .9}; B.tube([(s * .2, .05, .56), P[0], P[1] - (0, 0, .02), P[2], P[3]], t * A(.17, .15, .115, .115, .12), k=.08, skin=sk, steps=4)
        for i in range(4): a = (i - 1.5) * .42; d = unit(P[3] - P[2]); v = np.cross(d, (0, 0, 1)); w = d * math.cos(a) + v * math.sin(a); b = P[3] + w * .05; L = .17 * (1.25 if slime or tar else 1); B.tube([b, b + w * L * .6, b + w * L - (0, 0, .06), b + w * L * 1.12 - A(0, 0, .15 if slime or tar else .1)], t * A(.052, .042, .034, .014), k=.025, skin=l[3], steps=3)
        if slime or tar:
            for i in range(5): p = mix(P[i // 2], P[min(3, i // 2 + 1)], (i % 2) * .5 + .2) - A(0, 0, .09); L = q.uniform(.08, .22); B.tube([p, p - (0, 0, L * .7), p - (0, 0, L)], [.03, .011, .02], k=.035, skin=l[min(3, i // 2)], steps=3)
    if slime or tar:
        for i in range(17): a = i * .77; r = q.uniform(.46, .72); B.egg((math.sin(a) * r, math.cos(a) * r, .0), (q.uniform(.1, .2), q.uniform(.1, .2), .035), k=.05, skin=0)  # the puddle around it
        for i in range(12): a = i * 2.4; z = .72 - .03 * i; r = .31 + .012 * i; p = A(math.sin(a) * r, math.cos(a) * r - .02, z); B.tube([p + (0, 0, .1), p, p + A(math.sin(a) * .04, math.cos(a) * .04, -.14), p + A(math.sin(a) * .07, math.cos(a) * .07, -.22)], [.02, .034, .026, .034], k=.05, skin=0, steps=3)
    brow = .17 if not tar else .15
    if not tar:
        for m in (-1, 1): B.tube([e(m * .17, .13, .1), e(m * .1, .215, .09), e(m * .03, .23, .055)], [.03, .045, .035], k=.03, skin=2, steps=3).egg(e(m * .09, .235, .03), (.055, .06, .045), k=.02, skin=2, op='cut')
        mo = [e(-.14, .16, -.09), e(-.06, .23, -.1), e(.06, .23, -.1), e(.14, .16, -.085)]; B.tube(mo, [.03, .06, .062, .03], k=.02, skin=2, op='cut', steps=3, flat=((0, 1, 0), 1.8)); mouth = B.prims[-1]['d']
    else:
        mo = [(-.2, .3, .5), (-.08, .37, .47), (.08, .37, .47), (.2, .3, .5)]; B.tube(mo, [.03, .07, .07, .03], k=.02, skin=0, op='cut', steps=3, flat=((0, 1, 0), 1.8)); mouth = B.prims[-1]['d']; ey = [(e(-.09, .2, .05), .05), (e(.075, .215, .02), .036), (e(.01, .2, .12), .03), (e(.15, .15, .1), .026), (A(-.24, .3, .7), .032), (A(.3, .22, .66), .04), (e(-.17, .12, .13), .022), (A(-.4, .28, .3), .036), (A(.33, .37, .28), .028), (A(.02, .43, .3), .024)]
        for p, r in ey: d = unit(p - A(0, 0, p[2] - .05)); B.egg(p - d * r * .15, (r * 1.55,) * 3, k=.02, skin=2 if p[2] > .8 else 0).egg(p + d * r * .55, (r * 1.02,) * 3, k=.01, skin=0, op='cut')
    def shape(c, nn):
        up = smooth(nn[:, 2], -.2, .6)
        if moss: d = .022 * np.abs(noise(c * 9, 2)) + .014 * fbm(c * 22, 3, 4) + .012 * smooth(cells(c * 12, 3)[1], 0, .35)
        elif slime: d = .012 * noise(c * [5, 5, 2.4], 2) + .004 * noise(c * 14, 4)
        elif tar: d = .014 * noise(c * [7, 7, 2.2], 2) - .008 * np.exp(-(noise(c * [9, 9, 3], 7) / .15) ** 2)
        else: d = .05 * smooth(cells(c * 5.5 + 3, 3)[1], .0, .3) - .03 + .016 * chips(c * 11, 5) + .009 * fbm(c * 20, 3, 4)
        return c + nn * (d * smooth(c[:, 2], -.03, .06))[:, None]
    tone = lambda c, m: np.where(mouth(c) < .012, .35, 1.) * {1: .78 + .3 * fbm(c * 7, 3, 2), 2: .6 + .4 * smooth(c[:, 2] + .3 * noise(c * 4, 2), .0, .9), 3: .55 + .3 * smooth(m[:, 2], -.2, 1), 4: .8 + .3 * fbm(c * 5, 3, 2)}[n]
    soil = lambda c, m: .28 * fbm(c * 5 + 2, 3, 3) - m[:, 2] * .55 + .12 - .5 * np.maximum(c[:, 2] - .5, 0); crack = lambda c, m: .07 - cells(c * 5.5 + 3, 3)[1] - .06 * smooth(c[:, 2], .0, 1.2) + .04 * noise(c * 6, 4) - np.where(c[:, 2] < .06, 1, 0)
    split = {1: [('Soil', soil)], 2: [], 3: [], 4: [('Moss', lambda c, m: m[:, 2] - .72 + .5 * fbm(c * 4, 3, 8)), ('Glow@eyes', crack)]}[n]
    if not tar: split = split + ([('Soil', lambda c, m: .012 - mouth(c))] if moss else [])
    else: split = [('Creatures_Flesh', lambda c, m: .01 - mouth(c))]
    B.carve({1: 7000, 2: 8000, 3: 8500, 4: 9000}[n], {1: 'Moss@coat', 2: 'Slime@coat', 3: 'Slime@coat', 4: 'RockDark@coat'}[n], shape, tone, split=split, cavity=.3); o = B.last
    E = B.heap('Glow@eyes') if n in (1, 4) else B.heap('Glaze@eyes')
    if not tar:
        for m in (-1, 1): E.eye(e(m * .09, .195, .028), .038 if not slime else .05, (m * .15, 1, .02), 2, pupil=.25 if n != 2 else .5, slit=.5)
    else:
        for p, r in ey: E.eye(p + unit(p - A(0, 0, p[2] - .05)) * r * .3, r, unit(p - A(0, -.3, p[2] - .05)), 2 if p[2] > .8 else 0, pupil=.45, slit=.35 if r > .03 else 1)
    Bn = B.heap('Bone')
    if moss:
        G = B.heap('Creatures_Leaves@coat'); p, m = scatter(o, 330, lambda c, m: (c[:, 2] > .08) * (.3 + smooth(m[:, 2], -.2, .7)) * (((c - e(0, .2, 0)) ** 2).sum(1) > .03), 4)
        for a, b in zip(p, m): w = unit(b * .5 + A(0, 0, .65) + q.normal(size=3) * .3); L = q.uniform(.09, .2); G.card(a - b * .015, w, unit(b + q.normal(size=3) * .4), L, L * .8, 1, None, C=q.uniform(.7, 1.1), curl=-.8)
        S = B.heap('Straw')
        for a, b in zip(*scatter(o, 90, lambda c, m: (c[:, 2] > .15) * smooth(m[:, 2], 0, .7), 9)): w = unit(b + A(0, 0, .8) + q.normal(size=3) * .3); S.leaf(a, w, np.cross(w, q.normal(size=3)), q.uniform(.1, .22), .009, 2, None, C=.75, curl=.9, shape=(1, .8, .05))
        for s in (-1, 1):  # ribs that the moss has not yet covered
            for i in range(4): b = A(s * .05, .36 + .01 * i, .56 - .075 * i); Bn.spike([b, b + A(s * .13, .06, .01), b + A(s * .27, -.03, -.045), b + A(s * .33, -.14, -.06)], .019, 6, 0, C=np.linspace(.95, .6, 13), power=.4, tip=.3)
        Bn.loft(bend([(0, .35, .62), (0, .4, .48), (0, .42, .28)], 4), .026 * (1 + .25 * np.cos(np.arange(9) * math.pi)), 6, 0, C=.8); skull(B, (.35, .24, .2), .17, (.7, 1, .15), 0); skull(B, (-.3, .06, .74), .14, (-1, .55, .4), 0, jaw=False)
        for s, l in zip((-1, 1), arms):
            for i in range(4): a = (i - 1.5) * .4; d = unit(J[l[3]] - J[l[2]]); v = np.cross(d, (0, 0, 1)); w = d * math.cos(a) + v * math.sin(a); b = J[l[3]] + w * .13 - A(0, 0, .01); Bn.spike([b, b + w * .08 + (0, 0, .01), b + w * .15 - A(0, 0, .05)], .015, 5, l[3], C=np.linspace(.9, .5, 9))
        for a, b in zip(*scatter(o, 9, lambda c, m: (c[:, 2] > .3) * (m[:, 2] > .3), 14, .1)): mushroom(B, a, q.uniform(.02, .038), unit(b + (0, 0, 1)), None)
    if slime:
        skull(B, (.19, .31, .42), .19, (.4, 1, -.1), 0); skull(B, (-.33, .22, .27), .16, (-.9, .8, .5), 0, jaw=False)
        for p, d in (((-.2, .32, .5), (-.5, .5, .6)), ((.3, -.1, .6), (.8, -.2, .6)), ((-.1, -.33, .55), (-.2, -1, .4)), ((.42, .2, .15), (.6, .6, .35))): p = A(*p); d = unit(d); Bn.loft([p - d * .06, p - d * .02, p + d * .08, p + d * .15, p + d * .17], [.028, .02, .017, .026, .02], 6, 0, C=.85)
        Bu = B.heap('Slime@coat')
        for a, b in zip(*scatter(o, 34, lambda c, m: (c[:, 2] > .05) * (m[:, 2] > -.1) * (((c - e(0, .2, 0)) ** 2).sum(1) > .035), 5, .06)): r = q.uniform(.014, .042); f = np.linspace(.1, math.pi / 1.7, 5); Bu.loft([a + b * r * math.cos(x) for x in f][::-1], (r * np.sin(f))[::-1], 8, None, a, C=np.linspace(.6, 1.35, 5))
        for i in range(6): x = -.1 + .04 * i; Bu.loft(bend([e(x, .22 + .02 * math.cos(i), -.035), e(x + .004, .23, -.09), e(x, .22, -.155)], 3), [.011, .004, .012], 5, 2, C=1.1)
    if tar:
        T = Bn; w = np.array(mo)
        for i in range(17): t = (i + .5) / 17; p = np.array([np.interp(t, np.linspace(0, 1, 4), w[:, k]) for k in range(3)]); h = .055 * math.sin(math.pi * t) + .02; k = 1 if i % 2 else -1; T.spike([p + A(0, .01, k * h * 1.1), p + A(0, .03, k * h * .3), p + A(0, .015, -k * h * .45)], .015, 5, 0, C=np.linspace(.5, 1.05, 5), steps=2)
        for i in range(6): a = i * 1.05 + .5; b = A(math.sin(a) * .3, math.cos(a) * .25 - .1, .78); o_ = A(math.sin(a), math.cos(a), 0); B.heap('Slime@coat').loft(bend([b - o_ * .05, b + o_ * .1 + (0, 0, .13), b + o_ * .16 + (0, 0, .27), b + o_ * .28 + (0, 0, .3)], 4), np.linspace(.05, .008, 13), 7, (0, 1), C=.7)
    if earth:
        W = B.heap('BarkOak')
        for i in range(9): a = i * 2.4; z = .25 + .06 * i; r = .43 - .015 * i; b = A(math.sin(a) * r, math.cos(a) * r, z); o_ = A(math.sin(a), math.cos(a), 0); s_ = np.cross(o_, (0, 0, 1)); W.loft(bend([b - s_ * .18 - o_ * .06, b - s_ * .07 + o_ * .05, b + s_ * .06 + o_ * .055 + (0, 0, .03), b + s_ * .2 - o_ * .05 - (0, 0, .03)], 4), np.linspace(.024, .012, 13), 6, 0, C=.8)
        for i in range(11): a = i * 2.4 + .7; k = q.uniform(.1, .22); r_ = rock((k * 1.2, k, k), 20 + i, 130, 'RockGranite'); z = .02 + .062 * i; r = .47 - .02 * i if i < 9 else .2; place(r_, (math.sin(a) * r, math.cos(a) * r - .03, z + (.15 if i > 8 else 0)), (q.uniform(-30, 30), q.uniform(-30, 30), i * 50)); B.part(r_, None, .85)
        for s, l in zip((-1, 1), arms):
            for j in range(3): r_ = rock((.15, .13, .12), 40 + j, 110, 'RockGranite'); place(r_, J[l[j]] + A(s * .03, 0, .05), (j * 40, 20, 30)); B.part(r_, l[j], .85)
        G = B.heap('Creatures_Leaves@coat')
        for a, b in zip(*scatter(o, 70, lambda c, m: (m[:, 2] > .55) * (c[:, 2] > .3), 4)): w = unit(b * .5 + A(0, 0, .8) + q.normal(size=3) * .3); L = q.uniform(.1, .18); G.card(a - b * .01, w, unit(b + q.normal(size=3) * .5), L, L * .7, 1, None, C=q.uniform(.6, 1.), curl=-.6)
    B.finish('Creatures/Mound_%d' % n, reach=.4)

MAKE = {'Tree': (tree, 4), 'Mound': (mound, 4)}
if __name__ == '__main__':
    for k, (f, c) in MAKE.items():
        for i in range(1, c + 1):
            if not ARGS or k in ARGS or '%s_%d' % (k, i) in ARGS: f(i)
