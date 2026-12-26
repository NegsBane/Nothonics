"""Creatures of the sea and one of the swamp: fish, whales, rays, krakens, jellies, man-eating blooms. Names as arguments make only those: bl.sh Creatures_waters.py Shark_1"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *

def blade(H, lead, trail, thick, skin, at=None, C=1., ragged=0., rays=0, steps=3, cols=5):
    """A fin: between its front edge and its rear edge, thick in front, with a frayed end."""
    lead, trail = bend(lead, steps), bend(trail, steps); n = min(len(lead), len(trail)); lead = lead[np.linspace(0, len(lead) - 1, n).round().astype(int)]; trail = trail[np.linspace(0, len(trail) - 1, n).round().astype(int)]; nn = unit(np.cross(trail[0] - lead[0], lead[-1] - lead[0])); V = []; U = []; c = []; F = []; m = cols * 2
    for i in range(n):
        t = i / (n - 1); a, b = lead[i], trail[i] + (lead[i] - trail[i]) * (ragged * (rng.rand() if 0 < i < n - 1 else 0)); th = thick * (1 - .85 * t)
        for sd in (1, -1):
            for j in range(cols): s = j / (cols - 1); s = s if sd > 0 else 1 - s; w = math.sin(math.pi * min(1, s ** .6)) * (1 if s < .98 else 0); r = 1 + .25 * rays * math.cos(s * rays * math.tau) * 0; V.append(a + (b - a) * s + nn * sd * th * w * r); U.append((np.linalg.norm(b - a) * s, np.linalg.norm(lead[i] - lead[0]))); c.append((.95 - .35 * s * t) * (1 if not rays or int(s * (cols - 1)) % 2 else .75))
    for i in range(n - 1):
        for j in range(m): k = (j + 1) % m; F.append((i * m + j, i * m + k, (i + 1) * m + k, (i + 1) * m + j))
    F.append(tuple(range((n - 1) * m, n * m))); P = np.array(V); f = F[0]; o = np.cross(P[f[1]] - P[f[0]], P[f[2]] - P[f[0]]); F = F if o @ nn > 0 else [f_[::-1] for f_ in F]; H.put(V, F, U, np.array(c) * C, skin, at)
def webbed(H, roots, tips, skin, C=1., edge=.8):
    """A thin fin of skin between spines."""
    for i in range(len(roots) - 1): a, b, c, d = [np.asarray(q, float) for q in (roots[i], tips[i], tips[i + 1], roots[i + 1])]; m = mix(mix(a, d, .5), mix(b, c, .5), edge); H.put([a, b, m, c, d, mix(a, d, .5)], [(0, 1, 2, 5), (5, 2, 3, 4)], [(.1, .0), (.02, .98), (.1, .8), (.18, .98), (.1, 0), (.1, 0)], C * np.array([.65, 1, .9, 1, .65, .65]), skin)

def fish(form, n):
    B = Body(form.lower(), .0085 if form in ('Whale', 'Makara') else .0075, 160 + n + len(form)); J = B.J; ray, whale, angler, cat, dolph, shark, mak = [form == x for x in ('Ray', 'Whale', 'Angler', 'Catfish', 'Dolphin', 'Shark', 'Makara')]; tl = [0, 4, 5, 6, 7]; hd = [0, 1, 2]; H = J[2]; jp = J[3]; fins = [(8, 9), (10, 11)]; sk = lambda p: np.where((p[:, 1] > J[0][1])[:, None], B.weights(p, {'chain': hd}), B.weights(p, {'chain': tl})); q = np.random.RandomState(n); T = B.heap('Bone'); E = B.heap('Glaze@eyes'); z0 = .5; b = lambda x, y, z: A(x, y, z0 + z)
    C1 = {'Shark': 'SkinRough@coat', 'Catfish': 'Hide@coat', 'Angler': 'Hide@coat', 'Whale': 'SkinRough@coat', 'Dolphin': 'Skin@coat', 'Ray': 'Hide@coat', 'Makara': 'Scales@coat'}[form]; C2 = C1.replace('coat', 'light'); D = B.heap(C1); L2 = B.heap(C2); cut = []; mouths = []
    if form == 'Whale' and n == 2: return ghost_whale(B, sk)
    def body(pts, k=.05, flat=None):  # y, z, half width, half height
        for i in range(len(pts) - 1):
            for t in (0, .5) if i < len(pts) - 2 else (0, .5, 1): p = mix(pts[i], pts[i + 1], t); d = abs(pts[i + 1][0] - pts[i][0]); B.egg(b(0, p[0], p[1]), (p[2], d * .75, p[3]), k=k, skin=sk)
    if shark:
        body([(.62, .02, .1, .1), (.42, .01, .155, .165), (.15, 0, .19, .215), (-.12, .0, .175, .195), (-.4, .01, .115, .125), (-.65, .02, .06, .065), (-.82, .03, .035, .045)]); B.tube([b(0, .55, .04), b(0, .8, .05), b(0, .93, .055)], [.125, .075, .022], k=.05, skin=2, flat=((0, 0, 1), .7), steps=3)
        if n == 3: B.tube([b(-.35, .75, .05), b(-.2, .83, .05), b(0, .87, .05), b(.2, .83, .05), b(.35, .75, .05)], [.05, .06, .064, .06, .05], k=.05, skin=2, flat=((0, 0, 1), .62), steps=4)
        B.tube([jp + (0, -.12, -.03), jp + (0, .06, -.045), jp + (0, .15, -.03)], [.11, .09, .045], k=.02, skin=3, flat=((0, 0, 1), .45), steps=3); B.tube([b(0, .42, -.075), b(0, .6, -.085), b(0, .73, -.06)], [.1, .1, .05], k=.01, skin=2, op='cut', flat=((0, 0, 1), .42), steps=3); mouths.append(B.prims[-1]['d'])
        for s in (-1, 1):
            for i in range(5): B.tube([b(s * .16, .33 - .045 * i, .07), b(s * .2, .3 - .045 * i, -.0), b(s * .165, .32 - .045 * i, -.075)], [.007, .011, .007], k=.012, skin=sk, op='cut', steps=2)
            blade(D, [b(s * .13, .2, -.07), b(s * .3, .12, -.12), b(s * .46, -.06, -.17)], [b(s * .13, .0, -.08), b(s * .26, -.0, -.12), b(s * .44, -.1, -.17)], .026, {'chain': fins[(s + 1) // 2], 'soft': 1.}, C=.95, ragged=.12 * (n == 2)); E.eye(b(s * .112, .6, .06) if n < 3 else b(s * .352, .76, .05), .02 if n < 3 else .026, (s, .35, .05), 2, pupil=.75, slit=.6); blade(D, [b(s * .06, -.35, -.09), b(s * .13, -.45, -.14)], [b(s * .06, -.45, -.085), b(s * .12, -.5, -.14)], .012, sk, C=.9)
        blade(D, [b(0, .12, .19), b(0, .0, .36), b(0, -.14, .47 + .1 * (n == 3))], [b(0, -.17, .17), b(0, -.15, .3), b(0, -.21, .45 + .1 * (n == 3))], .028, sk, ragged=.2 * (n == 2)); blade(D, [b(0, -.5, .09), b(0, -.6, .17)], [b(0, -.62, .07), b(0, -.67, .16)], .012, sk); blade(D, [b(0, -.75, .04), b(0, -.9, .2), b(0, -1.08, .42)], [b(0, -.84, .0), b(0, -.92, .1), b(0, -1.1, .4)], .024, sk, ragged=.1); blade(D, [b(0, -.75, .02), b(0, -.86, -.1), b(0, -.96, -.24)], [b(0, -.84, .03), b(0, -.88, -.03), b(0, -.97, -.22)], .02, sk)
        for r_ in range(2):
            for i in range(17): t = -1 + 2 * (i + .5) / 17; x, y = math.sin(t * 1.35) * .088, .47 + .235 * math.cos(t * 1.35) - .03 * r_; T.spike([b(x, y, -.05), b(x * .95, y + .005, -.075), b(x * .9, y - .012, -.105 + .012 * r_)], .0115, 4, 2, C=np.linspace(.8, 1.1, 5), steps=2, wide=1.5); (r_ == 0) and T.spike([jp + A(x * .82, y - .565, -.03), jp + A(x * .8, y - .56, .005), jp + A(x * .75, y - .575, .025)], .0105, 4, 3, C=np.linspace(.8, 1.1, 5), steps=2, wide=1.5)
        cut = [(C2, lambda c, m: -(c[:, 2] - z0) - .035 + .012 * noise(c * 9, 2) + .05 * smooth(c[:, 1], .4, .8))]
    if cat:
        body([(.6, -.02, .2, .1), (.42, .0, .235, .165), (.15, .02, .195, .19), (-.12, .01, .135, .16), (-.4, .0, .09, .13), (-.65, -.0, .055, .1), (-.86, .0, .022, .07)]); B.tube([b(0, .55, .01), b(0, .72, -.005)], [.18, .13], k=.05, skin=2, flat=((0, 0, 1), .5)); B.tube([jp + (0, -.15, -.04), jp + (0, .06, -.05), jp + (0, .14, -.035)], [.18, .17, .11], k=.02, skin=3, flat=((0, 0, 1), .32), steps=3); B.tube([b(0, .45, -.055), b(0, .62, -.058), b(0, .85, -.055)], [.15, .18, .15], k=.008, skin=2, op='cut', flat=((0, 0, 1), .2), steps=3); mouths.append(B.prims[-1]['d'])
        for s in (-1, 1):
            E.eye(b(s * .135, .62, .072), .02, (s * .7, .5, .6), 2, pupil=.5); [L2.loft(bend([b(s * a, y, z), b(s * (a + .08), y + .12, z + .03 + u), b(s * (a + .22), y + .1, z + .02 + u * 2), b(s * (a + .3), y - .06, z - .02 + u * 3)], 5), np.linspace(r_, .002, 16), 6, k, C=.8) for a, y, z, u, r_, k in ((.13, .7, .0, .06, .017, 2), (.09, .73, .0, .01, .011, 2), (.1, .66, -.1, -.03, .012, 3), (.05, .7, -.1, -.05, .01, 3))]
            F = B.heap('Creatures_Fin@coat'); r0 = [b(s * .17, .22 - .035 * i, -.09) for i in range(5)]; tp = [b(s * (.42 - .025 * i), .16 - .075 * i, -.13 - .02 * i) for i in range(5)]; webbed(F, r0, tp, {'chain': fins[(s + 1) // 2], 'soft': 1.}, .9); [T.spike([r0[i], mix(r0[i], tp[i], .5), tp[i] + unit(tp[i] - r0[i]) * .03], .011 if i == 0 else .006, 4, {'chain': fins[(s + 1) // 2], 'soft': 1.}, C=.55, steps=1) for i in range(5)]
        F = B.heap('Creatures_Fin@coat'); ys = np.linspace(.12, -.1, 6); r0 = [b(0, y, .19) for y in ys]; tp = [b(0, y - .06, .19 + .19 * (1 - .12 * i)) for i, y in enumerate(ys)]; webbed(F, r0, tp, sk); [T.spike([r0[i], tp[i], tp[i] + (0, -.01, .03)], .009, 4, sk, C=.55, steps=1) for i in range(6)]
        ang = np.linspace(.35, math.pi - .35, 12); path = [b(0, -.2 - .06 * i, .13 - .012 * i) for i in range(11)] + [b(0, -.88, .0)] + [b(0, -.2 - .06 * i, -.13 + .012 * i) for i in range(10, -1, -1)]; tp = [p + unit(A(0, -.55 - max(0, .6 - abs(i - 11) * .1), (1 if i < 11 else -1 if i > 11 else 0) * 1.)) * (.09 + .09 * math.exp(-((i - 11) / 4) ** 2)) for i, p in enumerate(path)]; webbed(F, path, tp, sk, .95)
        for i in range(40): t = -1 + 2 * (i + .5) / 40; T.spike([b(math.sin(t * 1.5) * .17, .5 + .25 * math.cos(t * 1.5), -.03), b(math.sin(t * 1.5) * .165, .5 + .245 * math.cos(t * 1.5), -.06)], .0055, 4, 2, C=.9, steps=1)
        cut = [(C2, lambda c, m: -(c[:, 2] - z0) - .07 + .03 * noise(c * 7, 2))]
        if n == 3:
            K = B.heap('Horn@accent')
            for i in range(15):
                t = i / 14; y = .5 - 1.22 * t; ww, hh = np.interp(-y, [-.6, -.42, -.15, .12, .4, .65, .86], [.21, .245, .205, .145, .1, .065, .03]), np.interp(-y, [-.6, -.42, -.15, .12, .4, .65, .86], [.115, .175, .2, .17, .14, .11, .08]); K.shield(b(0, y + .05, 0), b(0, y - .055, 0), ww * .98, hh * .98, skin=sk, arc=1.35, cols=9, C=.9)
                if i % 2: [K.spike([b(s * ww, y, .01), b(s * (ww + .035), y - .02, .015), b(s * (ww + .055), y - .06, .03)], .017, 5, sk, C=np.linspace(1., .5, 9)) for s in (-1, 1)]
        if n == 2: cut.append(('Hide@accent', lambda c, m: np.where(m[:, 2] > -.3, fbm(c * 7, 3, 5) - .22, -1)))
    if angler:
        body([(.45, .02, .2, .24), (.2, .02, .29, .31), (-.05, .02, .27, .29), (-.3, .02, .16, .19), (-.55, .02, .07, .1), (-.75, .02, .03, .06)], .08); B.tube([b(-.19, .42, .06), b(-.1, .62, .13), b(.1, .62, .13), b(.19, .42, .06)], [.05, .055, .055, .05], k=.05, skin=2, steps=4); B.tube([jp + A(-.23, -.2, .06), jp + A(-.15, .1, -.02), jp + A(0, .2, -.03), jp + A(.15, .1, -.02), jp + A(.23, -.2, .06)], [.05, .06, .066, .06, .05], k=.05, skin=3, steps=4).egg(jp + (0, -.04, -.1), (.2, .24, .1), k=.05, skin=3)
        B.egg(b(0, .52, .0), (.17, .24, .11), (6, 0, 0), k=.03, skin=2, op='cut'); mouths.append(B.prims[-1]['d']); lower = lambda t: jp + A(math.sin(t * 1.6) * .19, -.02 + .2 * math.cos(t * 1.6), .015); upper = lambda t: b(math.sin(t * 1.5) * .165, .45 + .175 * math.cos(t * 1.5), .085)
        for i in range(21): t = -1 + 2 * (i + .5) / 21; L_ = q.uniform(.06, .15) * (1.1 - .5 * abs(t)); p = lower(t); T.spike([p - (0, 0, .02), p + A(0, .02, L_ * .5), p + A(math.sin(t) * -.02, -.02, L_)], .0095, 5, 3, C=np.linspace(.65, 1.15, 7), steps=3); p = upper(t); L_ = q.uniform(.05, .11) * (1.1 - .5 * abs(t)); T.spike([p + (0, 0, .015), p + A(0, .02, -L_ * .5), p + A(0, -.015, -L_)], .0085, 5, 2, C=np.linspace(.65, 1.15, 7), steps=3)
        F = B.heap('Creatures_Fin@coat')
        for s in (-1, 1):
            E.eye(b(s * .16, .42, .175), .042, (s * .75, .65, .3), 2, pupil=.55); B.egg(b(s * .15, .4, .17), .055, k=.03, skin=2); r0 = [b(s * .26, .05 - .03 * i, -.05 - .015 * i) for i in range(5)]; tp = [b(s * (.44 - .02 * i), -.02 - .05 * i, -.0 - .05 * i) for i in range(5)]; webbed(F, r0, tp, {'chain': fins[(s + 1) // 2], 'soft': 1.}); [T.spike([r0[i], tp[i]], .006, 4, {'chain': fins[(s + 1) // 2], 'soft': 1.}, C=.5, steps=1) for i in range(5)]
        lp = bend([b(0, .3, .3), b(0, .4, .5), b(0, .62, .56), b(0, .8, .44), b(0, .84, .33)], 5); D.loft(lp, np.linspace(.024, .007, len(lp)), 7, 2, C=.8); G = B.heap('Glow@glow')
        for x_, yy, zz in ((-1, .62, .42), (1, .5, .66)) if n == 3 else (): l3 = bend([b(x_ * .1, .28, .29), b(x_ * .2, .34, zz * .9), b(x_ * .27, yy, zz)], 5); D.loft(l3, np.linspace(.017, .005, len(l3)), 6, 2, C=.8); G.loft([l3[-1] + A(0, .0, -.032 * math.cos(x)) for x in np.linspace(0, math.pi, 6)], np.maximum(.03 * np.sin(np.linspace(0, math.pi, 6)), .002), 8, 2)
        if n == 3: [T.spike([p, p + d * .5 + (0, -.03, 0), p + d + (0, -.1, 0)], .014, 5, sk, C=np.linspace(.4, .9, 9)) for i in range(26) for a, y in [(i * 2.4, .28 - .022 * i)] for d in [unit(A(math.sin(a), -.2, .4 + math.cos(a))) * q.uniform(.1, .2)] for p in [b(math.sin(a) * .25 * (1 - .5 * i / 26), y, .24 * (.4 + .6 * math.cos(a)) * (1 - .45 * i / 26))]]; f = np.linspace(0, math.pi, 7); G.loft([lp[-1] + (0, .005, -.045 * math.cos(x) * -1 - .03) for x in f], np.maximum(.042 * np.sin(f), .003), 9, 2); [G.loft(bend([lp[-1] - (0, 0, .05), lp[-1] + A(math.sin(a) * .04, math.cos(a) * .04, -.11), lp[-1] + A(math.sin(a) * .07, math.cos(a) * .07, -.17)], 2), [.006, .005, .004, .003, .002], 4, 2, C=.8) for a in (0, 1.3, 2.6, 3.9, 5.2)]
        for y0, y1, z1, k in ((-.05, -.42, 1, .2), (-.3, -.5, -1, .12)): ys = np.linspace(y0, y1, 7); r0 = [b(0, y, z1 * (.29 - .55 * abs(y + .05) ** 1.2)) for y in ys]; tp = [p + A(0, -.05, z1 * k * q.uniform(.6, 1.1)) for p in r0]; webbed(F, r0, tp, sk); [T.spike([a, c], .007, 4, sk, C=.5, steps=1) for a, c in zip(r0, tp)]
        an = np.linspace(-1.05, 1.05, 8); r0 = [b(0, -.76, .02 + .05 * math.sin(a)) for a in an]; tp = [p + A(0, -math.cos(a) * .24, math.sin(a) * .26) * q.uniform(.85, 1.1) for p, a in zip(r0, an)]; webbed(F, r0, tp, sk); [T.spike([a, c], .007, 4, sk, C=.5, steps=1) for a, c in zip(r0, tp)]
        cut = [(C2, lambda c, m: np.where(c[:, 2] < z0 - .05, -m[:, 2] - .45 + .3 * noise(c * 8, 3), -1))]
    if whale:
        if n == 3: body([(.9, .06, .15, .2), (.7, .05, .21, .26)], .09)
        body([(.75, -.02, .13, .13), (.55, .0, .24, .26), (.25, .01, .3, .32), (-.05, .0, .28, .3), (-.35, .01, .19, .2), (-.62, .02, .1, .11), (-.84, .03, .045, .05)], .09); B.tube([jp + (0, -.2, -.05), jp + (0, .08, -.05), jp + (0, .28, .0)], [.21, .19, .09], k=.02, skin=3, flat=((0, 0, 1), .62), steps=3); B.tube([b(-.27, .3, .0), b(-.22, .55, -.065), b(0, .92, -.02), b(.22, .55, -.065), b(.27, .3, .0)], [.012, .02, .022, .02, .012], k=.012, skin=2, op='cut', steps=5); mouths.append(B.prims[-1]['d'])
        for s in (-1, 1): B.egg(b(s * .245, .45, .0), (.03, .045, .03), k=.03, skin=2); E.eye(b(s * .262, .45, .0), .02, (s, .2, .05), 2, pupil=.6); blade(D, [b(s * .22, .16, -.14), b(s * .4, .1, -.23), b(s * .52, -.1, -.28)], [b(s * .22, .02, -.14), b(s * .34, -.02, -.22), b(s * .5, -.14, -.28)], .03, {'chain': fins[(s + 1) // 2], 'soft': 1.}, ragged=.06); blade(D, [b(s * .01, -.76, .03), b(s * .2, -.86, .04), b(s * .4, -1.06, .05)], [b(s * .01, -.93, .03), b(s * .2, -.98, .04), b(s * .38, -1.09, .05)], .024, sk, ragged=.12)
        for s in (-1, 1): B.tube([b(s * .02, .5, .27), b(s * .035, .44, .275)], [.012, .014], k=.02, skin=sk, op='cut')
        blade(D, [b(0, -.32, .2), b(0, -.42, .27)], [b(0, -.47, .16), b(0, -.48, .24)], .02, sk); Ba = B.heap('Bone'); G = [(b(math.sin(a) * .1 * r, .66 + .08 * r * math.cos(a), .2), r) for a, r in [(i * 2.4, (i / 16) ** .5) for i in range(16)]] + [(b(s * .24, .3 + .05 * i, -.12), 1) for i in range(5) for s in (-1, 1)]; whale_ = Ba, G
        cut = [(C2, lambda c, m: -(c[:, 2] - z0) - .1 + .02 * noise(c * 6, 2))]
    if dolph:
        body([(.6, .0, .1, .11), (.42, .01, .15, .17), (.15, 0, .175, .195), (-.12, .0, .155, .175), (-.4, .01, .1, .11), (-.65, .01, .055, .06), (-.82, .02, .03, .035)]); ln = (.3, .17, .09)[n - 1]; B.egg(b(0, .6, .06), (.09, .09, .085), k=.05, skin=2); B.tube([b(0, .62, -.005), b(0, .72, -.02), b(0, .7 + ln, -.028 if n == 1 else -.02)], [.06, .034, .017], k=.03, skin=2, steps=3).tube([jp + (0, .0, .0), jp + (0, .14, -.0), jp + (0, .13 + ln, .008)], [.055, .03, .014], k=.02, skin=3, steps=3); B.tube([b(0, .58, -.038), b(0, .75, -.042), b(0, .9 + ln, -.034)], [.04, .034, .03], k=.004, skin=2, op='cut', flat=((0, 0, 1), .16), steps=3); mouths.append(B.prims[-1]['d'])
        for s in (-1, 1):
            E.eye(b(s * .098, .585, .0), .013, (s, .3, .0), 2, pupil=.75); B.tube([b(s * .085, .64, .028), b(s * .1, .58, .032), b(s * .1, .52, .02)], [.009, .014, .009], k=.02, skin=2, steps=2); blade(D, [b(s * .12, .26, -.09), b(s * .24, .18, -.13), b(s * .36, .02, -.17)], [b(s * .12, .12, -.1), b(s * .22, .08, -.13), b(s * .34, -.02, -.17)], .02, {'chain': fins[(s + 1) // 2], 'soft': 1.}); blade(D, [b(s * .0, -.76, .02), b(s * .14, -.84, .025), b(s * .28, -.98, .03)], [b(s * .0, -.88, .02), b(s * .13, -.91, .025), b(s * .27, -1.0, .03)], .018, sk); [T.spike([p, p + A(0, -.003, -.018 * u)], .0055, 4, k, C=1., steps=1) for i in range(12) for p, u, k in ((b(s * (.026 - .0013 * i), .7 + (ln - .02) / 12 * i, -.034), 1, 2), (jp + A(s * (.024 - .0012 * i), .13 + (ln - .02) / 12 * i, .012), -1, 3))]
        if n < 3: blade(D, [b(0, .06, .185), b(0, -.06, .28), b(0, -.16, .32)] if n == 2 else [b(0, .06, .185), b(0, -.08, .235), b(0, -.2, .23)], [b(0, -.16, .16), b(0, -.15, .24), b(0, -.19, .31)] if n == 2 else [b(0, -.3, .13), b(0, -.27, .18), b(0, -.24, .22)], .024, sk)
        if n == 3: h_ = bend([b(.02, .74, .05), b(.03, 1.0, .085), b(.02, 1.42, .13)], 14); B.heap('Horn').loft(h_, np.linspace(.024, .003, len(h_)), 9, 2, C=np.linspace(.75, 1.1, len(h_)), form=lambda a, i, t: 1 + .2 * np.cos(2 * a - i * .85)); B.heap('Skin@coat').loft([b(.02, .69, .045), b(.021, .76, .052)], [.036, .028], 9, 2, C=.6)
        cut = [(C2, lambda c, m: -(c[:, 2] - z0) - .05 + .02 * np.sin(c[:, 1] * 9))] + ([('Skin@accent', lambda c, m: np.where(m[:, 2] > .1, .27 - cells(c * 13, 3)[0], -1))] if n == 3 else [])
    if ray:
        B.egg(b(0, .1, .0), (.2, .36, .085), k=.03, skin=sk).egg(b(0, .3, -.0), (.13, .17, .07), k=.06, skin=sk).tube([b(0, -.12, .01), b(0, -.35, .0), b(0, -.62, .0), b(0, -.95, .02)], [.055, .03, .018, .006], k=.05, skin=sk, steps=3).egg(jp + (0, .02, -.01), (.09, .11, .03), k=.01, skin=3).egg(b(0, .45, -.045), (.075, .1, .014), k=.006, skin=2, op='cut'); mouths.append(B.prims[-1]['d']); M = B.heap(C1); K = B.heap('Horn')
        for s, w in zip((-1, 1), fins):  # wide wings of skin
            V = []; U = []; F = []; C = []; R1, R2 = 13, 9; edge = []
            for i in range(R1):
                t = i / (R1 - 1); x = s * (.1 + (.78 if n < 3 else .98) * t); f_ = (.2 if n == 3 else 0) * math.sin(3.1 * t ** 1.4) * -1 + .42 * (1 - t) ** .8 + (.05 if n == 1 else -.02) * math.sin(t * 9) * (n == 1) - .2 * t * t; r_ = -.3 * (1 - t) ** .75 - .28 * t ** 1.4 - .03 * math.sin(t * 14) * (n == 1)
                for j in range(R2): u_ = j / (R2 - 1); y = f_ + (r_ - f_) * u_; z = .055 * (1 - t) ** .8 * math.sin(math.pi * (.12 + .8 * u_)) + (.06 if n < 3 else .2) * t * t + .012 * math.sin(t * 8 + u_ * 5); V.append(b(x, y, z)); U.append((x, y)); C.append(.85 + .15 * noise(np.array([[x * 7, y * 7, 0]]), 3)[0] - .2 * abs(u_ - .5))
                edge += [(V[-R2], A(s * .25, .9, 0)), (V[-1], A(s * .35, -1, 0))]
            V = np.array(V); lo = V - A(0, 0, 1) * (.022 + .05 * (1 - np.repeat(np.arange(R1), R2) / (R1 - 1)))[:, None]; lo[np.tile((np.arange(R2) == 0) | (np.arange(R2) == R2 - 1), R1)] += (0, 0, .018)
            for i in range(R1 - 1):
                for j in range(R2 - 1): q_ = (i * R2 + j, i * R2 + j + 1, (i + 1) * R2 + j + 1, (i + 1) * R2 + j); F.append(q_ if s > 0 else q_[::-1])
            k = {'chain': [0] + list(w), 'soft': 1.}; M.put(V, F, U, C, k); L2.put(lo, [f[::-1] for f in F], U, np.array(C) * .85, k); rim = [i * R2 for i in range(R1)] + [(i + 1) * R2 - 1 for i in range(R1 - 1, -1, -1)]; nr = len(rim); M.put(np.concatenate([V[rim], lo[rim]]), [(i, i + 1, nr + i + 1, nr + i) if s > 0 else (i, nr + i, nr + i + 1, i + 1) for i in range(nr - 1)], [(i * .06, z) for z in (0, .04) for i in range(nr)], 2., k)
            for i, (p, d) in enumerate(edge):
                if n == 1 and i > 1: d = unit(d + A(s * .3 * i / 26, 0, 0)); K.spike([p - d * .01 - (0, 0, .01), p + d * .04, p + d * .075 - (0, 0, .035)], .0115, 5, k, C=np.linspace(.8, .25, 5), steps=2)  # claws all around, as a flayed hide
            stalk = .06 if n == 1 else .0; B.tube([b(s * .07, .4, .05), b(s * .085, .43, .08 + stalk)], [.03, .025], k=.03, skin=2); E.eye(b(s * .09, .44, .085 + stalk), .025, (s * .7, .7, .4), 2, pupil=.55, slit=.4)
            if n == 3: K.spike([b(s * .01, -.5, .015), b(s * .05, -.66, .05), b(s * .11, -.86, .07)], .013, 6, sk, C=np.linspace(.8, .3, 9)); [K.spike([b(s * (.07 + .02 * i), .44 - .05 * i, .06), b(s * (.1 + .03 * i), .4 - .06 * i, .12), b(s * (.12 + .035 * i), .32 - .06 * i, .14)], .013, 5, sk, C=np.linspace(.9, .4, 9)) for i in range(4)]
            if n == 2: D.loft(bend([b(s * .05, .47, .0), b(s * .1, .6, .0), b(s * .06, .7, -.02)], 3), np.linspace(.03, .008, 7), 7, 2, C=.8, wide=.4)
        for i in range(9): p = b(0, .1 - .07 * i, .085 - .008 * i if i < 5 else .03 - .003 * i); K.spike([p - (0, 0, .02), p + (0, -.015, .03), p + (0, -.045, .045)], .011, 5, sk, C=np.linspace(.8, .3, 5), steps=2)
        K.spike([b(0, -.55, .015), b(0, -.68, .06), b(0, -.85, .09)], .014, 6, sk, C=np.linspace(.8, .3, 9)); [T.spike([b(math.sin(a) * .06, .39 + .11 * math.cos(a), -.03), b(math.sin(a) * .055, .38 + .11 * math.cos(a), -.062)], .006, 4, 2, C=1., steps=1) for a in np.linspace(-1.3, 1.3, 11)]
        cut = [(C2, lambda c, m: -m[:, 2] - .4)] + ([('Hide@light', lambda c, m: np.where(m[:, 2] > .2, .3 - cells(c * 11, 3)[0] if n == 2 else .1 - np.abs(cells(c * 8, 3)[0] - .3), -1))] if n >= 2 else [])
    if mak:
        body([(.55, .02, .13, .13), (.38, .02, .175, .19), (.12, 0, .195, .215), (-.14, .0, .165, .185), (-.4, .01, .11, .125), (-.65, .03, .06, .075), (-.82, .06, .035, .05)]); g = lambda x, y, z: H + A(x, y, z)
        B.tube([g(0, .0, .05), g(0, .14, .05), g(0, .3, .045)], [.105, .085, .062], k=.05, skin=2, flat=((0, 0, 1), .75), steps=3); tr = [g(0, .27, .06), g(0, .36, .04), g(0, .43, .05), g(0, .45, .085)] if n == 3 else [g(0, .27, .06), g(0, .4, .05), g(0, .5, .1), g(0, .5, .21), g(0, .4, .23), g(0, .38, .165)] if n == 1 else [g(0, .27, .06), g(0, .4, .09), g(0, .46, .2), g(0, .4, .31), g(0, .31, .29)]; B.tube(tr, np.linspace(.055, .017, len(tr)), k=.03, skin=2, steps=5)
        B.tube([jp + (0, -.08, -.01), jp + (0, .12, -.04), jp + (0, .3, -.045)], [.085, .068, .042], k=.02, skin=3, flat=((0, 0, 1), .6), steps=3).tube([g(0, .02, -.055), g(0, .2, -.05), g(0, .42, -.05)], [.05, .06, .055], k=.006, skin=2, op='cut', flat=((0, 0, 1), .7), steps=3); mouths.append(B.prims[-1]['d']); K = B.heap('Horn'); F = B.heap('Creatures_Fin@accent')
        for s in (-1, 1):
            B.tube([g(s * .05, .13, .1), g(s * .085, .07, .115), g(s * .095, -.0, .09)], [.014, .024, .016], k=.02, skin=2, steps=3); E.eye(g(s * .082, .075, .085), .026, (s * .9, .5, .15), 2, pupil=.5, slit=.35); T.spike([g(s * .06, .27, .01), g(s * .1, .36, -.03), g(s * .115, .44, .04)] if n < 3 else [g(s * .06, .22, .01), g(s * .14, .34, -.06), g(s * .17, .5, .0), g(s * .12, .6, .13)], .018 if n < 3 else .025, 7, 2, C=np.linspace(.7, 1.1, 9 if n < 3 else 13)); K.spike([g(s * .06, -.02, .11), g(s * .1, -.13, .18), g(s * .08, -.27, .19), g(s * .1, -.35, .25)] if n == 1 else [g(s * .06, -.02, .11), g(s * .13, -.08, .2), g(s * .1, -.13, .32)], .026, 7, 2, C=np.linspace(1, .4, 13))
            [T.spike([p, p + A(0, 0, -.02 * u), p + A(0, -.01, -.038 * u)], .0085, 5, k, C=np.linspace(.75, 1.1, 5), steps=2) for i in range(9) for p, u, k in ((g(s * (.07 - .0035 * i), .08 + .027 * i, -.01), 1, 2), (jp + A(s * (.06 - .003 * i), .1 + .024 * i, -.02), -1, 3))]
            r0 = [g(s * .1, -.08, .07 - .04 * i) for i in range(5)]; tp = [g(s * (.23 - .02 * abs(i - 2)), -.24 + .01 * i, .16 - .1 * i) for i in range(5)]; webbed(F, r0, tp, 1); [K.spike([a, c], .008, 4, 1, C=.6, steps=1) for a, c in zip(r0, tp)]; r0 = [b(s * .16, .2 - .035 * i, -.08) for i in range(6)]; tp = [b(s * (.48 - .03 * i), .12 - .075 * i, -.12 - .02 * i) for i in range(6)]; k_ = {'chain': fins[(s + 1) // 2], 'soft': 1.}; webbed(F, r0, tp, k_); [K.spike([a, c], .009, 4, k_, C=.6, steps=1) for a, c in zip(r0, tp)]
        ys = np.linspace(.3, -.7, 14); r0 = [b(0, y, .2 - .16 * max(0, -y) ** 1.1) for y in ys]; tp = [p + A(0, -.08, (.17 if n == 1 else .1) * (1 + .25 * math.cos(i * 2)) * (1 - .035 * i)) for i, p in enumerate(r0)]; webbed(F, r0, tp, sk); [K.spike([a, c + (c - a) * .1], .009, 4, sk, C=.6, steps=1) for a, c in zip(r0, tp)]
        for lay in range(2):
            an = np.linspace(-1.2, 1.2, 9); r0 = [b(0, -.8 + .02 * lay, .06 + .05 * math.sin(a)) for a in an]; tp = [p + A(0, -math.cos(a) * .3, math.sin(a) * .34 + .06) * (1 - .3 * lay) for p, a in zip(r0, an)]; webbed(F, r0, tp, sk, 1 - .15 * lay); [K.spike([a, mix(a, c, .5) + (0, 0, .015), c], .009, 4, sk, C=.6, steps=1) for a, c in zip(r0, tp)] if lay == 0 else None
        for i in range(4, 24):  # large scales on the flanks
            t = i / 27; y = .3 - 1.05 * t; hh = np.interp(-y, [-.38, -.12, .14, .4, .65, .82], [.19, .215, .185, .125, .075, .05]); ww = hh * .9; zc = .01 + .05 * max(0, t - .7)
            for j in range(7): a = (j - 3 + .5 * (i % 2)) * .42; k = A(math.sin(a) * ww, 0, math.cos(a) * hh); D.leaf(b(0, y, zc) + k * .985, A(0, -1, 0) + unit(k) * .2, unit(k), .075 * (1 - .45 * t), .33 * hh + .012, 1, sk, C=.95, shape=(1, .25), fold=.25) if abs(a) > .12 or True else None
        cut = [(C2, lambda c, m: -(c[:, 2] - z0) - .1 + .02 * noise(c * 9, 3))]
    lump = {'Shark': .0015, 'Catfish': .003, 'Angler': .009, 'Whale': .004, 'Dolphin': .0008, 'Ray': .004, 'Makara': .003}[form]
    def shape(c, m):
        d = lump * fbm(c * 13, 3, 2)
        if angler: d = d + .009 * smooth(.42 - cells(c * 15, 3)[0], 0, .3) - .006 * np.exp(-(noise(c * [6, 13, 6], 9) / .1) ** 2)
        if whale: d = d - .009 * np.exp(-(np.sin(c[:, 0] * 95) / .35) ** 2) * smooth(-m[:, 2], .1, .5) * smooth(c[:, 1], -.1, .1) - .005 * np.exp(-(noise(c * [3, 9, 14], 5) / .04) ** 2)
        if shark or dolph: d = d - .005 * np.exp(-(noise(c * [5, 11, 14], 7 + n) / .035) ** 2) * (noise(c * 4, 4) > (.1 if n == 2 or shark else .6))
        if n == 2 and cat: d = d + .004 * smooth(.4 - cells(c * 22, 3)[0], 0, .3)
        return c + m * d[:, None]
    B.carve({'Whale': 7000, 'Angler': 7000, 'Makara': 6500, 'Ray': 3600}.get(form, 5600), C1, shape, lambda c, m: (.42 + .58 * smooth(-m[:, 2] - 1.2 * (c[:, 2] - z0), -.8, .4)) * (1 + .14 * fbm(c * 6, 3, 4)) * (1 if n == 1 or not (shark or dolph) else 1 - .22 * (fbm(c * 5, 3, 9) > .15)), split=cut + [('Creatures_Flesh', lambda c, m: .006 - np.min([f(c) for f in mouths], 0))], keep=1 if not whale else 2, scale=1.2, cavity=.3)
    if whale:
        Ba, G = whale_; tr = BVHTree.FromObject(B.last, bpy.context.evaluated_depsgraph_get())
        for p, r_ in G: h = tr.find_nearest(Vector(p)); a = np.array(h[0]); m = np.array(h[1]); r = q.uniform(.012, .026); Ba.loft([a - m * .006, a + m * r * .7, a + m * r, a + m * r * .6], r * np.array([1.2, .8, .5, .3]), 7, sk, C=[.55, .9, 1., .25])
        BL = B.heap('Horn@light')  # whalebone, or teeth
        if n == 3: [T.spike([jp + A(s * (.15 - .008 * i), -.12 + .042 * i, -.0), jp + A(s * (.155 - .008 * i), -.12 + .042 * i, .045), jp + A(s * (.145 - .008 * i), -.13 + .042 * i, .08)], .015, 6, 3, C=np.linspace(.7, 1.1, 5), steps=2) for i in range(9) for s in (-1, 1)]; [BL.leaf(b(0, -.3 - .07 * i, .21 - .035 * i), (0, -.7, .5), (0, .5, .7), .08, .06, 1, sk, C=.6, both=True) for i in range(6)]
        for i in range(26 if n < 3 else 0): t = -1 + 2 * (i + .5) / 26; x, y = math.sin(t * 1.3) * .2, .45 + .4 * math.cos(t * 1.3); BL.leaf(b(x, y - .03, -.035), (0, -.1, -1), (math.cos(t * 1.3), math.sin(t), 0), .07, .035, 1, 2, C=.7, both=True)
    B.finish('Creatures/%s_%d' % (form, n), ground=False, reach=.25)

def ghost_whale(B, sk):
    """The bones of a whale that swims, with rags of old skin: a ghost from Japanese tales."""
    J = B.J; b = lambda x, y, z: A(x, y, .5 + z); H = B.heap('Bone'); q = np.random.RandomState(3); jp = J[3]
    B.tube([b(0, .42, .06), b(0, .6, .06), b(0, .8, .03), b(0, 1.02, -.03)], [.13, .14, .08, .02], k=.05, skin=2, flat=((0, 0, 1), .75), steps=3).egg(b(0, .44, .1), (.17, .12, .11), k=.05, skin=2)
    for s in (-1, 1): B.tube([b(s * .15, .42, .02), b(s * .2, .56, .0), b(s * .12, .8, -.02), b(s * .03, 1.0, -.04)], [.03, .035, .028, .018], k=.02, skin=2, steps=4).egg(b(s * .165, .56, .07), (.05, .07, .055), k=.015, skin=2, op='cut').egg(b(s * .06, .72, .1), (.022, .08, .04), k=.015, skin=2, op='cut').tube([jp + A(s * .19, -.15, .03), jp + A(s * .22, .08, -.03), jp + A(s * .13, .32, -.03), jp + A(s * .015, .46, .0)], [.028, .036, .028, .02], k=.01, skin=3, steps=4)
    B.carve(4200, 'Bone', lambda c, m: c + m * (.005 * fbm(c * 11, 4, 3) - .006 * np.exp(-(noise(c * [8, 3, 8], 5) / .07) ** 2))[:, None], lambda c, m: .82 + .2 * fbm(c * 6, 3, 2), keep=3, cavity=.6, scale=1.); E = B.heap('Glow@eyes'); [E.eye(b(s * .16, .565, .07), .026, (s, .4, .1), 2, pupil=.3) for s in (-1, 1)]
    for i in range(24):  # the backbone, ribs
        t = i / 23; y = .36 - 1.2 * t; z = .11 * (1 - t) ** .5 + .02; r = .038 * (1 - .62 * t); p = b(0, y, z); H.loft([p + (0, .02, 0), p + (0, .012, 0), p, p - (0, .012, 0), p - (0, .02, 0)], r * np.array([1.05, .85, .72, .85, 1.05]), 8, sk, C=[.7, .95, .8, .95, .7]); H.spike([p + (0, 0, r * .5), p + (0, -.015, r * 1.8), p + (0, -.035, r * 2.1 + .07 * math.sin(math.pi * min(1, t + .15)))], r * .42, 5, sk, C=.9, steps=2, power=.4, tip=.35, wide=.5)
        for s in (-1, 1):
            H.spike([p + A(s * r * .5, 0, 0), p + A(s * (r + .055 * (1 - t)), -.01, -.005)], r * .4, 5, sk, C=.85, steps=1, power=.4, tip=.4)
            if i < 13: k = 1.05 * math.sin(math.pi * (.25 + .62 * i / 13)); broken = .55 if (i * 7 + (s > 0) * 3) % 9 == 0 else 1.; P = [p + A(s * r, 0, -.0), p + A(s * .17 * k, -.02, -.02), p + A(s * .245 * k, -.05, -.16 * k - .02), p + A(s * .19 * k, -.09, -.31 * k), p + A(s * .07 * k, -.12, -.39 * k)]; L = bend(P, 4); L = L[:max(4, int(len(L) * broken))]; H.loft(L, np.linspace(.0165, .009, len(L)), 6, sk, C=np.linspace(.95, .7, len(L)), wide=1.3)
    R = B.heap('Creatures_Rag@coat'); M = B.heap('Creatures_Wing@coat')
    for s, w in zip((-1, 1), ((8, 9), (10, 11))):  # hands of bone, once fins
        k = {'chain': w, 'soft': 1.}; a = b(s * .17, .15, -.1); H.loft(bend([a, b(s * .25, .1, -.13), b(s * .32, .04, -.15)], 3), [.026, .02, .018, .018, .019, .022, .024], 7, k, C=.9)
        for i in range(4): f = (i - 1.2) * .28; d = unit(A(s * math.cos(f), -.75 - math.sin(f), -.22)); P = bend([b(s * .32, .04, -.15), b(s * .32, .04, -.15) + d * .13, b(s * .32, .04, -.15) + d * .27], 4); H.loft(P, .012 * (1 + .3 * np.cos(np.arange(9) * math.pi * .66)), 5, k, C=.9)
        M.card(b(s * .2, .1, -.14), unit(A(s * .9, -.75, -.2)), (0, 0, 1), .38, .2, 3, k, C=.7, widths=(.4, .9, 1, .7))
        H.loft(bend([b(0, -.84, .02), b(s * .13, -.94, .03), b(s * .28, -1.05, .03)], 3), np.linspace(.018, .006, 7), 5, sk, C=.8); M.card(b(s * .0, -.88, .02), unit(A(s, -.55, 0)), (0, 0, 1), .33, .2, 3, sk, C=.75, widths=(.5, .9, .8, .3))
    for i in range(24): y = q.uniform(-.75, .3); s = q.choice([-1, 1]); f = q.uniform(.2, 1.); k = 1 if y > -.2 else .5; R.card(b(s * .22 * k * math.sin(f * 2.4), y, .12 - .3 * f * k), unit(A(s * .25, -.7, -.6)), (s, 0, .4), q.uniform(.14, .32), q.uniform(.1, .18), 2, sk, C=q.uniform(.6, .9), curl=q.uniform(-.8, .8))
    B.finish('Creatures/Whale_2', ground=False, reach=.25)

def tentacle(B, l, r, mat_, light, C=1., curl=1., suck=True, sides=9, warts=0., tip_up=True, spikes=0, seed=0):
    """An arm of a kraken: thick, tapering, its end rolled up, with two rows of suckers below."""
    J = B.J; P = J[l]; d = unit(A(P[-1][0] - P[0][0], P[-1][1] - P[0][1], 0)); v = np.cross(d, (0, 0, 1)); q = np.random.RandomState(seed); sg = 1 if seed % 2 else -1; pts = [P[0] - d * .1 + (0, 0, .07)] + [P[i] + v * sg * .045 * math.sin(i * 1.5) + A(0, 0, [.03, .035, .0, -.03, -.03, .01][i]) for i in range(len(l))]; e = pts[-1]; k = curl
    for i in range(7): a = .1 + i * .72; rr = .1 * k * (1 - .1 * i); pts.append(pts[-1] + (d * math.cos(a) + (A(0, 0, 1) * .8 + v * sg * .6) * math.sin(a)) * rr * .8)
    L = bend(pts, 4); n = len(L); t = np.linspace(0, 1, n); R = r * np.interp(t, [0, .1, .5, .8, 1], [1.12, 1.0, .58, .26, .06]); H = B.heap(mat_); sk = {'chain': [0] + l, 'soft': 1.}; at = np.clip(L, None, None)
    H.loft(L, R, sides, sk, C=C * (.78 + .2 * np.sin(np.arange(n) * 1.3) * .4 + .1), form=lambda a, i, t_: np.where(np.cos(a) < -.55, .8, 1.) * (1 + warts * np.cos(a * 3 + i * 1.7)), up=(0, 0, 1))
    if suck:
        S = B.heap(light); T = np.gradient(L, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); u = A(0, 0, 1.); run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]); us = []
        for i in range(n): u = unit(u - T[i] * (u @ T[i])); us.append(u)
        s = .12
        while s < run[-1] * .93:
            i = min(n - 2, np.searchsorted(run, s) - 1); f = (s - run[i]) / max(run[i + 1] - run[i], 1e-6); p = mix(L[i], L[i + 1], f); r_ = R[i]; w = np.cross(us[i], T[i])
            for sd in (-1, 1): o = unit(-us[i] * .85 + w * sd * .62); c = p + o * r_ * .8 + T[i] * sd * r_ * .2; z = max(r_ * .36, .006); S.loft([c, c + o * z * .5, c + o * z * .62, c + o * z * .25], z * np.array([.8, 1.0, .74, .4]), 6, sk, p, C=[.7, 1., 1.05, .35], caps=(False, True))
            s += max(r_ * .92, .022)
    if spikes:
        for i in range(3, n - 8, 2): B.heap('Horn').spike([L[i] + (0, 0, R[i] * .7), L[i] + A(0, 0, R[i] * 1.3) + d * .01, L[i] + A(0, 0, R[i] * 1.9) - d * .02], R[i] * .3, 5, sk, L[i], C=np.linspace(.9, .3, 5), steps=2)
    return L, R

def kraken(n):
    B = Body('kraken', .0095, 180 + n); J = B.J; H = J[2]; arms = [list(range(3 + 6 * i, 9 + 6 * i)) for i in range(8)]; g = lambda x, y, z: H + A(x, y, z); M = 'Slime@coat' if n != 3 else 'Hide@coat'
    B.egg((0, 0, .4), (.27, .27, .2), k=.05, skin=0)
    for i, l in enumerate(arms): p = J[l[0]]; d = unit(A(p[0], p[1], 0)); B.tube([(0, 0, .42), p + (0, 0, .06), p + d * .14 + (0, 0, .035)], [.14, .115, .09], k=.06, skin={'chain': [0] + l[:2], 'soft': 1.})
    if n == 1: B.egg(g(0, -.1, .14), (.27, .33, .33), (-18, 0, 0), k=.1, skin=(1, 2)).egg(g(0, -.22, .02), (.23, .24, .22), k=.1, skin=(1, 2)).egg(g(0, .04, -.17), (.2, .17, .16), k=.08, skin=(1, 2))
    if n == 2: B.tube([g(0, .02, -.18), g(0, -.03, .02), g(0, -.12, .3), g(0, -.25, .62)], [.2, .235, .2, .03], k=.08, skin=(1, 2), steps=5).egg(g(0, .05, -.17), (.215, .15, .14), k=.06, skin=(1, 2))
    if n == 3: B.egg(g(0, -.05, .1), (.29, .29, .32), k=.08, skin=(1, 2)).egg(g(0, .06, -.14), (.24, .2, .17), k=.08, skin=(1, 2)); [B.tube([g(s * .12, -.0, .28), g(s * .24, -.06, .42), g(s * .26, -.2, .52)], [.085, .055, .012], k=.07, skin=2, steps=4) for s in (-1, 1)]; [B.egg(g(math.sin(i * 2.4) * .2, -.1 + math.cos(i * 2.4) * .16, .1 + .04 * i), rnd(.05, .09), k=.05, skin=2) for i in range(8)]
    for s in (-1, 1): B.tube([g(s * .09, .17, -.04), g(s * .185, .13, -.06), g(s * .24, .0, -.1)], [.034, .05, .03], k=.04, skin=2, steps=3).egg(g(s * .185, .15, -.155), (.075, .055, .055), k=.02, skin=2, op='cut').tube([g(s * .11, .2, -.21), g(s * .19, .16, -.225), g(s * .24, .06, -.18)], [.02, .03, .02], k=.03, skin=2, steps=3)
    B.egg((0, .25, .44), (.1, .1, .085), k=.03, skin=0, op='cut'); mouth = B.prims[-1]['d']
    def shape(c, m): f1, f2, id_ = cells(c * (13 if n != 3 else 9), 3); up = smooth(c[:, 2], .35, .6); d = up * ({1: .012, 2: .006, 3: .022}[n] * smooth(.45 - f1, 0, .35)) + .006 * fbm(c * 9, 4, 4) - .008 * np.exp(-(noise(c * [5, 5, 9], 8) / .08) ** 2) * up; return c + m * d[:, None]
    B.carve(7200, M, shape, lambda c, m: (.6 + .3 * smooth(c[:, 2], 1.3, .4)) * (1 + .35 * fbm(c * 5, 3, 6)), split=[('Creatures_Flesh', lambda c, m: .01 - mouth(c))], cavity=.45); E = B.heap('Glaze@eyes')
    for s in (-1, 1): E.eye(g(s * .172, .12, -.155), .058, (s * .72, .75, .0), 2, pupil=.62, slit=.35, sides=14)
    K = B.heap('Horn'); K.spike([(0, .2, .5), (0, .31, .5), (0, .37, .43), (0, .355, .37)], .058, 8, 0, C=np.linspace(.5, .15, 13), power=.7); K.spike([(0, .2, .38), (0, .3, .375), (0, .335, .42)], .045, 7, 0, C=np.linspace(.4, .15, 9))
    for i, l in enumerate(arms): tentacle(B, l, {1: .1, 2: .078, 3: .105}[n], M, 'Skin@light' if False else 'Creatures_Flesh', C=.85, curl=[1., 1.25, .8][i % 3], warts=.06 if n == 3 else .0, spikes=n == 3, seed=i)
    if n == 2:
        for s in (-1, 1): blade(B.heap(M), [g(s * .1, -.1, .22), g(s * .3, -.13, .36), g(s * .16, -.21, .56)], [g(s * .08, -.13, .26), g(s * .16, -.17, .4), g(s * .05, -.22, .58)], .03, 2, C=.85)
        for i in range(8): F = B.heap('Creatures_Fin@coat'); a, b_ = J[arms[i][0]], J[arms[(i + 1) % 8][0]]; a1, b1 = J[arms[i][1]], J[arms[(i + 1) % 8][1]]; F.put([a + (0, 0, .05), b_ + (0, 0, .05), mix(b_, b1, .9), mix(mix(a, b_, .5), mix(a1, b1, .5), .45), mix(a, a1, .9)], [(0, 1, 2, 3), (0, 3, 4)], [(.1, .1), (.9, .1), (.9, .7), (.5, .6), (.1, .7)], [.6, .6, .9, .8, .9], None)
    B.finish('Creatures/Kraken_%d' % n, reach=.35)

def jelly(n):
    B = Body('jelly', .0085, 190 + n); J = B.J; arms = [[3 + 4 * i + k for k in range(4)] for i in range(8)]; q = np.random.RandomState(n); c0 = A(0, 0, .78); G = B.heap('Glow@light'); S = B.heap('Slime@coat'); rx, rz = {1: (.36, .3), 2: (.4, .24), 3: (.28, .36)}[n]; Rg = 24
    prof = [(0, 1.), (.25, .97), (.5, .87), (.72, .7), (.89, .46), (.985, .16), (1.0, -.08), (.96, -.24), (.88, -.3), (.8, -.24), (.74, -.05), (.62, .2), (.35, .36), (.02, .4)]; lob = {1: 16, 2: 8, 3: 4}[n]; V = []; F = []; U = []; C = []
    for i, (r, z) in enumerate(prof):
        for j in range(Rg * 2): a = j / (Rg * 2) * math.tau; low = smooth(np.array([.3 - z]), 0, .5)[0] if i < 9 else .5; w = 1 + (.05 if n != 3 else .1) * low * math.cos(a * lob); V.append(c0 + A(math.sin(a) * r * rx * w, math.cos(a) * r * rx * w, z * rz + .035 * low * math.cos(a * lob) * (i < 10))); U.append((a * rx, i * .06)); C.append((1.05 - .4 * min(1, i / 6)) * (.88 + .12 * math.cos(a * lob * 2)) if i < 9 else .5)
    m = Rg * 2; [F.append((i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j)) for i in range(len(prof) - 1) for j in range(m)]; S.put(V, F, U, C, 0)
    P = lambda a, t: c0 + A(math.sin(a) * rx * np.interp(t, range(9), [p[0] for p in prof[:9]]), math.cos(a) * rx * np.interp(t, range(9), [p[0] for p in prof[:9]]), rz * np.interp(t, range(9), [p[1] for p in prof[:9]]))
    for i in range(lob if n != 2 else 16):  # shining veins and organs
        a = i / (lob if n != 2 else 16) * math.tau + .2; G.loft([P(a, t) * 1.0 + unit(P(a, t) - c0) * .003 for t in np.linspace(.8 if n != 3 else .4, 6.3, 9)], np.linspace(.008, .0035, 9), 4, 0, C=np.linspace(1, .5, 9))
    if n == 1: [G.loft([P(a + .5 * math.cos(x), 1.5 + .75 * math.sin(x)) + (0, 0, .004) for x in np.linspace(-.3, math.pi + .3, 7)], .015, 5, 0) for a in np.arange(4) * math.pi / 2 + .4]
    if n == 3:
        E = B.heap('Glow@eyes'); [E.eye(P(a, 4.6) + unit(P(a, 4.6) - c0) * -.01, .038, A(math.sin(a), math.cos(a), .1), 0, pupil=.4) for a in np.arange(4) * math.pi / 2]; K = B.heap('Horn@light'); [K.spike([P(a, 5.7), P(a, 5.7) + A(math.sin(a), math.cos(a), -.3) * .07, P(a, 5.7) + A(math.sin(a), math.cos(a), -1.6) * .11], .02, 6, 0, C=np.linspace(.6, 1.1, 9)) for a in np.arange(8) * math.pi / 4]
    if n != 3: E = B.heap('Glow@eyes'); [E.eye(P(a, 5.0) - unit(P(a, 5.) - c0) * .012, .032 - .012 * abs(k), A(math.sin(a), math.cos(a), .0), 0, pupil=.35, slit=.6) for k, a in ((0, .32), (0, -.32), (1, .62), (-1, -.62))]
    Rb = B.heap('Creatures_Rag@light'); T = B.heap('Slime@light' if n != 2 else 'Slime@coat')
    for i, l in enumerate(arms):
        p = J[l]; a0 = math.atan2(p[0][0], p[0][1]); k = {'chain': [0] + l, 'soft': 1.}
        for j in range({1: 3, 2: 9, 3: 2}[n]):  # stinging threads
            a = a0 + (j / {1: 3, 2: 9, 3: 2}[n] - .4) * .8; r = rx * (.9 if n != 2 else q.uniform(.35, .92)); w = q.uniform(.0, .08); ln = q.uniform(.75, 1.15) * (1 if n != 3 else 1.1); pts = [A(math.sin(a + w * math.sin(t * 7 + j) * 1.3) * r * (1 - .25 * t), math.cos(a + w * math.sin(t * 7 + j) * 1.3) * r * (1 - .25 * t), .74 - .75 * ln * t + .0) for t in np.linspace(0, 1, 8)]; pts = [A(x, y, max(z, -.12)) for x, y, z in pts]; L_ = bend(pts, 2); T.loft(L_, np.linspace(.0085 if n != 3 else .024, .0025, len(L_)) * (1 + (.35 if n == 1 else 0) * np.cos(np.arange(len(L_)) * 2.2)), 4 if n != 3 else 7, k, C=np.linspace(.7, 1.05, len(L_)))
        if i % (2 if n != 1 else 2) == 0 and n != 3 or n == 3 and i % 2 == 0:  # frilled arms of the mouth
            a = a0; V = []; F = []; U = []; C = []; N_ = 16
            for t in np.linspace(0, 1, N_):
                r = .11 * (1 - .4 * t) + .02 * math.sin(t * 9 + i); c = A(math.sin(a + t * 1.1) * r, math.cos(a + t * 1.1) * r, .74 - .78 * t); s_ = np.cross(A(math.sin(a + t), math.cos(a + t), 0), (0, 0, 1))
                for x in (-1, -.35, .35, 1): V.append(c + s_ * x * .065 * (1 - .55 * t) + A(math.sin(a), math.cos(a), 0) * .028 * abs(x) * math.sin(t * 34 + x * 2)); U.append(((x + 1) / 2, .1 + .6 * t if abs(x) < .5 else .66 + .02 * math.sin(t * 40))); C.append(.7 + .3 * abs(x))
            [F.append((4 * h + x, 4 * h + x + 1, 4 * h + x + 5, 4 * h + x + 4)) for h in range(N_ - 1) for x in range(3)]; Rb.put(V, F, U, C, k)
    B.egg((0, 0, .72), (.12, .12, .12), k=.03, skin=0); [B.egg((math.sin(a) * .1, math.cos(a) * .1, .7), (.075, .075, .06), k=.03, skin=0) for a in np.arange(5) * 1.257]; B.carve(900, 'Creatures_Flesh', lambda c, m: c + m * .01 * fbm(c * 14, 3, 2)[:, None], None); B.finish('Creatures/Jelly_%d' % n, ground=False, reach=.2, floor=.5)

def bloom(n):
    B = Body('bloom', .0062, 200 + n); J = B.J; H = J[5]; jp = J[6]; vines = [[7 + 4 * i + k for k in range(4)] for i in range(6)]; nk = [0, 1, 2, 3, 4, 5]; q = np.random.RandomState(n); St = B.heap('Hide@accent'); Lf = B.heap('Hide@accent'); K = B.heap('Horn'); g = lambda x, y, z: H + A(x, y, z); d = lambda x, y, z: jp + A(x, y, z); Pt = 'Skin@coat'
    L = bend([(0, 0, -.02), (0, -.01, .2), (0, -.09, .5), (0, -.05, .82), (0, .02, .96), H], 5); st = {'chain': nk, 'soft': 1.}; St.loft(L, np.interp(np.linspace(0, 1, 26), [0, .12, .5, .9, 1], [.12, .085, .055, .06, .1]), 10, st, C=np.linspace(.6, 1, 26), form=lambda a, i, t: 1 + .1 * np.cos(a * 5 + i * .3)); [K.spike([L[i] + e * .045, L[i] + e * .08 + (0, 0, .012), L[i] + e * .115 + (0, 0, .045)], .013, 5, st, C=np.linspace(.9, .4, 5), steps=2) for i in range(3, 22) for e in [unit(A(math.sin(i * 2.4), math.cos(i * 2.4), .1))]]
    f = np.linspace(.1, math.pi, 7); B.heap('Bark' + 'Oak@accent').loft([(0, 0, .1 - .11 * math.cos(x) * -1 - .02) for x in f], .17 * np.sin(f) + .01, 11, 0, C=.7, form=lambda a, i, t: 1 + .1 * np.cos(a * 4 + i)); [St.loft(bend([A(math.sin(a) * .1, math.cos(a) * .1, .08), A(math.sin(a) * .2, math.cos(a) * .2, .05), A(math.sin(a + .3) * .33, math.cos(a + .3) * .33, -.02)], 3), np.linspace(.05, .008, 7), 6, 0, C=.6) for a in np.arange(7) * .9]
    if n == 1:  # a trap of two lobes
        for up in (1, -1):
            c = (lambda x, y, z: g(x, y, z)) if up > 0 else (lambda x, y, z: d(x, y, z)); k = 5 if up > 0 else 6; t_ = 22 * up; B.egg(c(0, .13, .075 * up), (.24, .25, .13), (t_, 0, 0), k=.02, skin=k).egg(c(0, .17, -.025 * up), (.245, .265, .11), (t_, 0, 0), k=.02, skin=k, op='cut')
            for i in range(19): a = -1.75 + 3.5 * i / 18; M = turned(t_, 0, 0); p = c(0, .13, .055 * up) + M @ A(math.sin(a) * .232, math.cos(a) * .243, .0); o = M @ unit(A(math.sin(a), math.cos(a), -.75 * up)); K.spike([p - o * .01, p + o * .075, p + o * .13 + M @ A(-math.sin(a) * .03, -math.cos(a) * .03, -.04 * up)], .0135, 5, k, C=np.linspace(.85, 1.1, 7) * [1.], steps=3)
        T = B.heap('Creatures_Flesh'); T.loft(bend([d(0, -.02, .02), d(0, .12, .0), d(0, .26, .03), d(0, .36, -.03), d(.03, .42, -.12)], 4), np.array([.035, .04, .04, .036, .03, .022, .012]), 8, 6, wide=1.5, C=.9); eyes = [(g(s * .13, .17, .19), .032, 5) for s in (-1, 1)] + [(g(s * .19, .07, .165), .02, 5) for s in (-1, 1)]; inner = lambda c, m: np.where((c[:, 1] > H[1] - .03), smooth(-m[:, 2], .0, .3) * (c[:, 2] > H[2] - .02) + smooth(m[:, 2], 0, .3) * (c[:, 2] <= H[2] - .02) - .5, -1.)
    if n == 2:  # a great flower with a throat full of teeth
        B.egg(g(0, .02, .02), (.13, .16, .13), k=.04, skin=5).egg(d(0, .06, -.05), (.115, .15, .07), k=.04, skin=6); B.egg(g(0, .17, .0), (.1, .14, .085), k=.02, skin=5, op='cut'); D = B.heap(Pt)
        for ring, (cnt, ln, wd, op) in enumerate(((7, .36, .25, .25), (6, .26, .2, .75))):
            for i in range(cnt):
                a = i / cnt * math.tau + .45 * ring; o = A(math.sin(a), .0, math.cos(a)); base = g(0, .06 + .03 * ring, 0) + o * .1; w = unit(o + A(0, op, 0)); D.leaf(base, w, A(0, 1, 0) - o * .3, ln, wd, 6, 5 if o[2] > -.4 else 6, C=1. - .15 * ring, curl=-1.1 if ring == 0 else -.6, shape=(.35, .8, 1, .95, .6, .06), fold=-.22, both=True)
                m = base + w * ln * .5; [K.spike([m + np.cross(w, (0, 1, 0)) * x * wd * .3 + (0, .01, 0), m + np.cross(w, (0, 1, 0)) * x * wd * .32 + (0, .05, 0)], .009, 4, 5 if o[2] > -.4 else 6, C=.9, steps=1) for x in (-.6, .6)] if ring else None
        for r_, cnt, y in ((.092, 14, .16), (.07, 11, .12)):
            for i in range(cnt): a = i / cnt * math.tau; o = A(math.sin(a), 0, math.cos(a) * .85); p = g(0, y, .0) + o * r_; K.spike([p, p + A(0, .045, 0) - o * .015, p + A(0, .07, 0) - o * .05], .0125, 5, 5 if o[2] > -.2 else 6, C=np.linspace(.8, 1.1, 5), steps=2)
        T = B.heap('Creatures_Flesh'); [T.loft(bend([g(0, .08, -.02), g(x * .3, .24, .01 + .02 * i), g(x, .36, .06 - .05 * i), g(x * 1.5, .42, -.02 + .06 * i)], 3), np.linspace(.017, .007, 10), 6, 6, C=.9) for i, x in enumerate((-.08, .0, .09))]; eyes = [(g(s * .075, .12, .105), .024, 5) for s in (-1, 1)] + [(g(0, .115, .125), .017, 5)]; inner = lambda c, m: ((c[:, 0]) ** 2 + (c[:, 2] - H[2]) ** 2 < .0095) * (c[:, 1] > H[1] + .02) - .5
    if n == 3:  # a pitcher with a lid
        B.tube([g(0, -.02, -.02), g(0, .05, -.18), g(0, .13, -.22), g(0, .19, -.1), g(0, .21, .02)], [.05, .11, .15, .135, .15], k=.04, skin=6, steps=4).egg(g(0, .22, .05), (.125, .12, .15), k=.012, skin=6, op='cut'); D = B.heap(Pt)
        w_ = unit(A(0, .6, .9)); u_ = unit(A(0, -.6, 1) - w_ * (A(0, -.6, 1) @ w_)); lid = [g(0, .05, .06)]; d_ = w_
        for i in range(7): lid.append(lid[-1] + d_ * .4 / 7); d_ = unit(d_ - u_ * 1.1 / 7)  # the middle line of the lid, for what sits on it
        D.leaf(lid[0], w_, A(0, -.6, 1), .4, .36, 7, 5, C=1., curl=-1.1, shape=(.25, .75, 1, .95, .7, .3, .03), fold=.3, both=True); rim = [g(math.sin(a) * .148, .21 + math.cos(a) * .135, .04 + .03 * math.cos(a) * -1) for a in np.linspace(0, math.tau, 25)[:-1]]; o = tube(rim, .02, 7, 'Creatures_Flesh', closed=True); B.part(o, 6, .9)
        for i in range(24): p = rim[i]; c = g(0, .21, .02); o_ = unit(p - c); K.spike([p, p - o_ * .035 - (0, 0, .015), p - o_ * .05 - (0, 0, .07)], .011, 5, 6, C=np.linspace(1., .7, 5), steps=2)
        for i in range(9): x = (i - 4) * .035; e_ = mix(lid[6], lid[4], abs(x) / .14) + A(x, 0, -.012 - .1 * abs(x)); K.spike([e_ + (0, 0, .015), e_ + (0, .012, -.055)], .0095, 4, 5, C=1., steps=1)
        eyes = [(lid[4] + A(s * .07, 0, .012), .027, 5) for s in (-1, 1)]; inner = lambda c, m: ((c[:, 0]) ** 2 + (c[:, 1] - H[1] - .21) ** 2 < .017) * (c[:, 2] > H[2] - .13) * 1. - .5; Dr = B.heap('Slime@light'); [Dr.loft(bend([g(x, .33, .02), g(x, .35, -.04), g(x, .35, -.1 - .05 * (i % 2))], 3), [.012, .006, .004, .006, .011, .012, .004], 6, 6, C=.9) for i, x in enumerate((-.07, .0, .06))]
    E = B.heap('Glow@eyes'); [E.eye(p, r, unit(p - H + A(0, .15, 0)), k, pupil=.3, slit=.35) for p, r, k in eyes]; spot = lambda c, m: np.where((m[:, 2] > -.2), .27 - cells(c * 15, 4)[0], -1.)
    for p, r, k in eyes: B.egg(p - unit(p - H) * r * .5, r * 1.2, k=.03, skin=k)
    B.carve(5600, Pt, lambda c, m: c + m * (.004 * fbm(c * 12, 3, 2) - .005 * np.exp(-(np.sin(np.arctan2(c[:, 0], c[:, 1] - H[1] + .1) * 9) / .3) ** 2))[:, None], lambda c, m: .75 + .25 * fbm(c * 7, 3, 3) + .15 * m[:, 2], split=[('Skin@light', spot), ('Creatures_Flesh', inner)], keep=4 if n != 3 else 8, cavity=.4)
    for i, l in enumerate(vines):
        P = J[l]; o = unit(A(P[3][0], P[3][1], 0)); k = {'chain': [0] + l, 'soft': 1.}
        if (i % 2 == 0) == (n != 3) or n == 1:  # a jagged leaf
            m = bend([P[0] - o * .05, P[1] + (0, 0, .06), P[2] + (0, 0, .03), P[3] + o * .06 - (0, 0, .03)], 4); wd = np.sin(np.linspace(.12, 1., 13) * math.pi) ** .7 * .125; v = np.cross(o, (0, 0, 1)); V = []; U = []; F = []; C = []
            for j in range(13):
                for x in (-1, -.5, 0, .5, 1): V.append(m[j] + v * x * wd[j] * (1.25 if j % 2 and abs(x) == 1 else 1) + A(0, 0, .035 * abs(x) - .01 * (abs(x) == .5)) - o * (.03 if j % 2 == 0 and abs(x) == 1 else 0)); U.append((x * wd[j], j * .06)); C.append(.95 if abs(x) == .5 else .7 if x else .55)
            [F.append((5 * j + x, 5 * j + x + 1, 5 * j + x + 6, 5 * j + x + 5)) for j in range(12) for x in range(4)]; Lf.put(V, F, U, C, k); Lf.put(np.array(V) - (0, 0, .004), [f_[::-1] for f_ in F], U, np.array(C) * .6, k); St.loft(m, np.linspace(.022, .005, 13), 5, k, C=.75)
        if n != 1 and i % 2 or n == 3 or n == 1 and i in (0, 5):  # a grasping vine with thorns
            s = 1 if i % 2 else -1; v = np.cross(o, (0, 0, 1)) * s; L = bend([P[0], P[1] + (0, 0, .1) + v * .05, P[2] + (0, 0, .12) - v * .03, P[3] + (0, 0, .1), P[3] + o * .1 + (0, 0, .17), P[3] + o * .08 + (0, 0, .27) + v * .02, P[3] + (0, 0, .27) + v * .04, P[3] + o * .01 + (0, 0, .2) + v * .06], 4); St.loft(L, np.linspace(.032, .006, len(L)), 7, k, C=np.linspace(.7, 1, len(L))); [K.spike([L[j], L[j] + e * .035, L[j] + e * .06 + (0, 0, .015)], .0095, 4, k, C=np.linspace(.9, .4, 5), steps=2) for j in range(3, 24, 2) for e in [unit(A(math.sin(j * 2.4), math.cos(j * 2.4), .4))]]
    B.finish('Creatures/Bloom_%d' % n, reach=.25)

MAKE = {k: ((lambda n, k=k: fish(k, n)), 3) for k in ('Shark', 'Catfish', 'Angler', 'Whale', 'Dolphin', 'Ray', 'Makara')}; MAKE.update({'Kraken': (kraken, 3), 'Jelly': (jelly, 3), 'Bloom': (bloom, 3)})
if __name__ == '__main__':
    for k, (f, c) in MAKE.items():
        for i in range(1, c + 1):
            if not ARGS or k in ARGS or '%s_%d' % (k, i) in ARGS: f(i)
