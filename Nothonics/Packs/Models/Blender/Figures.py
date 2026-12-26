"""Old figures of stone, sculpted and then baked like the boulders: Statue, Idol.  bash bl.sh Figures.py Statue_3"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from RockTools import *
from Boulder import fine, bake, granite
from Monuments import bx, poly, arc

def limb(points, radii, sides=14, steps=6):
    P = curve(points, steps); R = np.interp(np.linspace(0, len(points) - 1, len(P)), range(len(points)), radii); t = tube(P, [float(r) for r in R], sides, 'StoneRough'); return [t, ball(float(R[0]), P[0], sub=3), ball(float(R[-1]), P[-1], sub=3)]
def blob(size, at, turn=(0, 0, 0)): return ball(size, at, turn, 4)
def drape(rows, folds=9, seed=0, sides=180, steps=14, sway=.35, sharp=.7):
    """Cloth that hangs: rows of (z, half width, half depth, x, y, how deep the folds are)."""
    R = np.array(rows, float); T = np.linspace(0, len(R) - 1, (len(R) - 1) * steps + 1); a = np.arange(sides) / sides * math.tau; V = []; F = []; g = lambda t, k: np.interp(t, range(len(R)), R[:, k])
    f = lambda t: t - .12 * math.sin(math.tau * t) * 0
    for t in T:
        z, w, d, x, y, m = [g(t, k) for k in range(6)]; ph = a * folds + sway * math.sin(z * 2.1 + seed) * 2 + 1.2 * np.sin(a * 2 + seed) + .8 * np.sin(a * 3 + z * 1.5 + seed); wave = np.abs(np.sin(ph / 2)) ** sharp * (.65 + .35 * np.sin(a * 5 + seed * 2)); r = 1 - m * wave
        for j in range(sides): V.append((x + w * r[j] * math.cos(a[j]), y + d * r[j] * math.sin(a[j]), z))
    n = len(T)
    for i in range(n - 1):
        for j in range(sides): k = (j + 1) % sides; F.append((i * sides + j, i * sides + k, (i + 1) * sides + k, (i + 1) * sides + j))
    F += [tuple(reversed(range(sides))), tuple(range((n - 1) * sides, n * sides))]; return new('drape', V, F, 'StoneRough')
def solid(parts, vox=.012, soft=3, factor=.5):
    P = [];
    for x in parts: P += x if isinstance(x, list) else [x]
    o = join(P); remesh(o, vox)
    if soft: c, _ = smoothed(o, soft, factor); put(o, c)
    return o
def engrave(o, lines, width, depth):
    """Presses lines into a dense shape; a depth below 0 raises them."""
    c, n = co(o), nrm(o); best = np.full(len(c), 9.)
    for l in lines:
        P = np.array([tuple(q) for q in l], float); lo, hi = P.min(0) - width * 3, P.max(0) + width * 3; near = np.nonzero(np.all((c > lo) & (c < hi), 1))[0]; q = c[near]; d = np.full(len(near), 9.)
        for a, b in zip(P[:-1], P[1:]): v = b - a; t = np.clip(((q - a) @ v) / max(v @ v, 1e-9), 0, 1); d = np.minimum(d, np.linalg.norm(q - a - t[:, None] * v, axis=1))
        best[near] = np.minimum(best[near], d)
    return put(o, c - n * (depth * np.exp(-(best / width) ** 2))[:, None])
def onto(o, lines):
    """Throws lines from the front against a shape."""
    T = BVHTree.FromPolygons([v.co for v in o.data.vertices], [tuple(p.vertices) for p in o.data.polygons]); out_ = []
    for l in lines: P = [T.ray_cast(Vector((q[0], -5, q[1])), Vector((0, 1, 0)))[0] for q in l]; P = [q for q in P if q is not None]; out_ += [P] if len(P) > 1 else []
    return out_
def ringed(cx, cz, r, n=26): return [(cx + r * math.cos(a), cz + r * math.sin(a)) for a in np.linspace(0, math.tau, n)]
def head(at, s=1., turn=(0, 0, 0)):
    """A calm face, about .26 high: skull, jaw, nose, brow, lips, ears."""
    p = [blob((.088, .108, .115), (0, .01, .02)), blob((.07, .078, .085), (0, -.022, -.055)), blob((.034, .03, .028), (0, -.078, -.115)), blob((.012, .02, .036), (0, -.108, -.012), (-16, 0, 0)), blob((.017, .015, .012), (0, -.12, -.04)), blob((.062, .02, .014), (0, -.09, .035)), blob((.026, .012, .008), (0, -.1, -.073)), blob((.021, .012, .008), (0, -.097, -.087))]
    p += [blob((.022, .016, .011), (s_ * .034, -.087, .008)) for s_ in (-1, 1)] + [blob((.025, .03, .03), (s_ * .045, -.06, -.035)) for s_ in (-1, 1)] + [blob((.012, .022, .032), (s_ * .088, .01, -.01)) for s_ in (-1, 1)]; return [place(place(o, turn=turn), at, scale=s) for o in p]
def hand(at, s=1., turn=(0, 0, 0)): return [place(place(o, turn=turn), at, scale=s) for o in [blob((.04, .022, .05), (0, 0, 0))] + [x for i in range(4) for x in limb([(-.028 + .019 * i, 0, -.03), (-.03 + .02 * i, -.008, -.075), (-.028 + .019 * i, -.022, -.105)], [.0115, .0105, .009], 7, 3)] + limb([(.036, -.005, .01), (.055, -.02, -.03), (.05, -.03, -.06)], [.013, .012, .01], 7, 3)]
def plinth(n):
    if n == 1: return [bx((1.08, 1.08, .16), (0, 0, .08)), bx((.86, .86, .34), (0, 0, .33)), bx((.98, .98, .1), (0, 0, .53))]
    if n == 2: return [bx((1.08, 1.08, .2), (0, 0, .1)), bx((.94, .94, .2), (0, 0, .28))]
    if n == 3: return [lathe([(0, 0), (.54, 0), (.54, .12), (.44, .2), (.42, .24), (.42, .46), (.46, .5), (.5, .54), (.5, .6), (0, .6)], 40)]
    if n == 4: return [lathe([(0, 0), (.57, 0), (.57, .15), (.47, .17), (.47, .46), (.55, .5), (.55, .58), (0, .58)], 8, turn=(0, 0, 22.5), angle=20)]
    return [bx((1.04, 1.04, .14), (0, 0, .07)), bx((.84, .84, .36), (0, 0, .3)), bx((.94, .94, .1), (0, 0, .52))]

def statue(n):
    B = .57; p = [plinth(n)]; lines = []; m = 'gray'; mo = .45
    if n == 1:  # hooded, hands in the sleeves
        p.append(drape([(B, .36, .33, 0, 0, .17), (B + .35, .29, .25, 0, 0, .17), (B + .8, .235, .19, 0, 0, .13), (B + 1.12, .245, .17, 0, .01, .07), (B + 1.32, .26, .155, 0, .015, .04), (B + 1.44, .19, .135, 0, .01, .03), (B + 1.52, .1, .1, 0, 0, 0)], 13, 2))
        for s in (-1, 1): p += [limb([(s * .235, .01, B + 1.33), (s * .3, -.02, B + 1.1), (s * .24, -.15, B + .97), (s * .08, -.225, B + .99)], [.085, .09, .1, .1])] ; p.append(drape([(B + .68, .05, .075, s * .15, -.19, .2), (B + .85, .07, .085, s * .14, -.19, .15), (B + 1.02, .075, .08, s * .13, -.19, 0)], 5, s + 3, 40, 6))
        h = [blob((.155, .17, .2), (0, .01, B + 1.66)), blob((.13, .15, .13), (0, .06, B + 1.56)), blob((.07, .1, .1), (0, .09, B + 1.77), (-30, 0, 0))]; hood = solid(h, .012, 6); c = co(hood); q = (c[:, 0] / .098) ** 2 + ((c[:, 2] - B - 1.635) / .14) ** 2; k = smooth(-q, -1.15, -.75) * smooth(-c[:, 1], .02, .06); c[:, 1] += .13 * k; put(hood, c); p += [hood, head((0, .015, B + 1.63), .8)]
    if n == 2:  # a beast that sits and watches: hound, lion and ram in one
        z = .37; p += [blob((.25, .31, .3), (0, .16, z + .3), (0, 0, 0)), blob((.24, .25, .44), (0, -.02, z + .68), (-20, 0, 0)), blob((.21, .2, .26), (0, -.13, z + .92))]
        for s in (-1, 1):
            p += [limb([(s * .15, -.12, z + .82), (s * .165, -.2, z + .45), (s * .16, -.22, z + .1)], [.12, .08, .062]), blob((.08, .12, .055), (s * .16, -.28, z + .05)), blob((.13, .25, .22), (s * .23, .1, z + .22), (-12, 0, 0)), limb([(s * .26, .16, z + .12), (s * .27, -.05, z + .06), (s * .27, -.14, z + .05)], [.08, .06, .055])] + [blob((.022, .045, .032), (s * .16 + d * .042, -.37, z + .035)) for d in (-1, 0, 1)] + [blob((.02, .04, .028), (s * .27 + d * .036, -.2, z + .03)) for d in (-1, 0, 1)]
            p += [limb([(s * .07, -.14, z + 1.42), (s * .14, -.02, z + 1.47), (s * .19, .08, z + 1.38), (s * .2, .08, z + 1.24), (s * .2, -.02, z + 1.15), (s * .215, -.12, z + 1.18), (s * .225, -.14, z + 1.27)], [.06, .062, .056, .048, .038, .026, .013], 12, 7), blob((.03, .05, .07), (s * .15, -.12, z + 1.24), (0, s * 60, 0))]
        p += [blob((.145, .165, .15), (0, -.2, z + 1.3)), blob((.082, .19, .062), (0, -.37, z + 1.245), (7, 0, 0)), blob((.06, .15, .034), (0, -.35, z + 1.165), (9, 0, 0)), blob((.04, .028, .026), (0, -.55, z + 1.28)), blob((.05, .1, .03), (0, -.33, z + 1.31), (18, 0, 0)), blob((.045, .05, .024), (.06, -.31, z + 1.365), (10, 20, -20)), blob((.045, .05, .024), (-.06, -.31, z + 1.365), (10, -20, 20)), limb([(.1, .4, z + .08), (.32, .36, z + .06), (.42, .1, z + .06), (.38, -.12, z + .08)], [.06, .05, .045, .055])] + [blob((.035, .02, .024), (s * .075, -.325, z + 1.315)) for s in (-1, 1)]
        for r in range(5):  # locks of the mane
            for i in range(9): a = math.radians(-160 + i * 40 / 1.0 * .87 + r * 13); q = .2 + .012 * r; w = Vector((q * math.sin(a), -.1 - q * .8 * math.cos(a) * 1.0, z + 1.2 - r * .1)); p.append(blob((.045, .035, .085), w, (math.degrees(math.cos(a)) * .3, 0, math.degrees(a))))
        m = 'brown'
    if n == 3:  # a woman who brings water
        z = .6; p += [drape([(z, .3, .27, 0, .02, .17), (z + .3, .235, .2, 0, .015, .17), (z + .62, .185, .155, 0, 0, .13), (z + .8, .165, .13, 0, 0, .1), (z + .98, .122, .098, 0, .0, .05), (z + 1.14, .148, .112, 0, -.005, .04), (z + 1.28, .15, .1, 0, .01, .02), (z + 1.36, .09, .07, 0, .015, 0)], 12, 5, sway=.6), limb([(0, .015, z + 1.3), (0, .005, z + 1.46)], [.055, .05]), head((0, -.01, z + 1.56), .84, (0, 0, -14)), blob((.1, .1, .1), (0, .045, z + 1.6)), blob((.062, .06, .058), (.015, .15, z + 1.63))]
        p += [limb([(.155, .01, z + 1.27), (.27, .03, z + 1.36), (.31, -.0, z + 1.5), (.25, -.05, z + 1.62)], [.052, .043, .036, .03]), hand((.24, -.055, z + 1.6), .85, (150, 20, 30)), limb([(-.155, .01, z + 1.27), (-.29, .05, z + 1.08), (-.25, -.05, z + .92), (-.17, -.12, z + .87)], [.052, .044, .037, .03]), hand((-.15, -.13, z + .85), .85, (40, 50, 0))]
        j = lathe([(0, 0), (.055, 0), (.06, .02), (.125, .12), (.14, .2), (.115, .28), (.055, .33), (.045, .37), (.07, .41), (.05, .41), (.035, .37), (0, .36)], 28); place(j, (.2, .02, z + 1.34), (0, -10, 0)); p += [j, limb([(.3, .03, z + 1.72), (.36, .03, z + 1.72), (.36, .03, z + 1.6), (.3, .03, z + 1.52)], [.014] * 4, 8)]; p.append(drape([(z + .86, .168, .135, 0, 0, .08), (z + 1.0, .131, .106, 0, 0, .06), (z + 1.03, .128, .103, 0, 0, .04)], 16, 1)); m = 'pale'; mo = .3
    if n == 4:  # an elder with a long beard, a staff in his hand
        z = .58; p += [drape([(z, .33, .29, 0, 0, .18), (z + .4, .26, .22, 0, 0, .17), (z + .85, .215, .17, 0, 0, .12), (z + 1.2, .235, .155, 0, .01, .06), (z + 1.36, .215, .13, 0, .015, .03), (z + 1.45, .09, .08, 0, .01, 0)], 11, 8), head((0, -.03, z + 1.62), .95), blob((.1, .1, .1), (0, .02, z + 1.67)), drape([(z + .92, .018, .015, .02, -.215, .2), (z + 1.05, .06, .035, .01, -.2, .25), (z + 1.25, .09, .045, 0, -.165, .22), (z + 1.42, .085, .05, 0, -.13, .16), (z + 1.53, .07, .05, 0, -.09, .05)], 9, 1, 90, 8), limb([(-.055, -.135, z + 1.555), (0, -.15, z + 1.57), (.055, -.135, z + 1.555)], [.01, .018, .01], 8)]
        p += [drape([(z + 1.36, .07, .05, 0, .1, .1), (z + 1.5, .1, .06, 0, .075, .1), (z + 1.66, .1, .07, 0, .05, .05)], 9, 2, 60, 5), limb([(-.2, .01, z + 1.34), (-.31, -.02, z + 1.12), (-.33, -.16, z + 1.08), (-.33, -.24, z + 1.14)], [.085, .08, .07, .045]), hand((-.335, -.25, z + 1.17), 1., (-80, 0, 20)), limb([(.2, .01, z + 1.34), (.3, -.02, z + 1.1), (.2, -.17, z + 1.0), (.09, -.21, z + 1.02)], [.085, .085, .075, .045]), hand((.06, -.215, z + 1.03), 1., (0, 80, 0)), drape([(z + .72, .04, .06, .22, -.13, .2), (z + 1.0, .07, .07, .21, -.13, .1)], 5, 1, 40, 6), drape([(z + .78, .04, .06, -.33, -.12, .2), (z + 1.06, .07, .07, -.33, -.12, .1)], 5, 4, 40, 6)]
        p += [limb([(-.35, -.28, z - .02), (-.34, -.275, z + .9), (-.35, -.27, z + 1.62)], [.026, .024, .024], 9), limb([(-.35, -.27, z + 1.6), (-.41, -.27, z + 1.74), (-.35, -.27, z + 1.86), (-.27, -.27, z + 1.8), (-.29, -.27, z + 1.71)], [.026, .026, .024, .02, .014], 9)]; mo = .5
    if n == 5:  # only the feet and the hem still stand; the head lies below
        o = drape([(B, .33, .28, 0, 0, .18), (B + .3, .27, .23, 0, 0, .18), (B + .75, .22, .18, 0, 0, .14), (B + 1.2, .2, .17, 0, 0, .1)], 12, 4); remesh(o, .02); c = ball(3, sub=6); q = co(c); q[:, 2] = np.where(q[:, 2] < 0, B + .62 + .35 * q[:, 0] + .1 * chips(q * [3, 3, 0] + 4, 5) + .05 * fbm(q * [5, 5, 0], 3, 6), 6); put(c, q); cut(o, c); p += [o, blob((.05, .09, .04), (.09, -.27, B + .03)), blob((.05, .09, .04), (-.09, -.28, B + .03))]
        h = head((0, 0, 0), 1.2) + [blob((.1, .1, .1), (0, .05, .06))] + limb([(0, .02, -.1), (0, .03, -.24)], [.07, .075]); h = solid(h, .012, 2); place(h, (.3, -.56, .13), (62, 30, 40)); p.append(h); q = limb([(-.36, -.6, .06), (-.12, -.66, .07)], [.05, .04]); p += [q, hand((-.06, -.67, .07), 1.1, (0, 90, -14))]; mo = .6
    if n == 5:
        q = boulders((.32, .26, .2), 5, .02); c = co(q); put(q, c + [-.5, -.42, 0]); p.append(q)
    o = solid(p, .0095, 2, .5); return o, m, mo
def idol(n):
    m = ('gray', 'brown', 'slate', 'pale')[n - 1]; mo = (.55, .5, .4, .62)[n - 1]; L = []; D = []
    if n == 1:  # the round one with owl's eyes, hands on its belly
        p = [bx((.96, .9, .2), (0, 0, .1)), blob((.46, .4, .62), (0, .02, .72)), blob((.42, .36, .46), (0, .02, 1.42)), blob((.05, .09, .12), (0, -.36, 1.36), (14, 0, 0))]
        for s in (-1, 1): p += [limb([(s * .43, .0, 1.08), (s * .5, -.12, .8), (s * .34, -.36, .66), (s * .14, -.42, .68)], [.1, .1, .085, .075]), blob((.12, .17, .09), (s * .23, -.36, .24)), limb([(s * .2, 0, 1.76), (s * .3, .0, 1.88), (s * .33, .0, 1.98)], [.12, .08, .035]), blob((.085, .05, .085), (s * .17, -.31, 1.5))] + [limb([(s * .16, -.43, .72 - .05 * k), (s * .05, -.44, .73 - .05 * k)], [.024, .02], 8) for k in range(3)] + [blob((.03, .05, .035), (s * .23 + d * .07, -.5, .2)) for d in (-1, 0, 1)]
        L = [ringed(s * .17, 1.5, r) for s in (-1, 1) for r in (.095, .145)] + [[(-.2 + .05 * i, 1.16 + .03 * (i % 2)) for i in range(9)]] + [[(x * (.34 - .03 * k), 1.0 - k * .075 + .05 * x * x) for x in np.linspace(-1, 1, 12)] for k in range(3)]
    if n == 2:  # a post with a long face and a crown of branches
        p = [lathe([(0, 0), (.42, 0), (.4, .14), (.27, .22), (.25, .3), (.27, .9), (.31, 1.25), (.29, 1.5), (.2, 1.62), (0, 1.64)], 40), blob((.05, .1, .27), (0, -.29, 1.14), (6, 0, 0)), blob((.2, .08, .05), (0, -.27, 1.4)), blob((.12, .07, .07), (0, -.27, .8))]
        for s in (-1, 1): p += [limb([(s * .13, 0, 1.52), (s * .3, .0, 1.68), (s * .42, -.02, 1.86), (s * .4, -.03, 2.0)], [.075, .065, .05, .025]), limb([(s * .3, 0, 1.68), (s * .22, -.03, 1.84), (s * .2, -.04, 1.97)], [.055, .042, .022]), limb([(s * .38, 0, 1.8), (s * .5, 0, 1.82)], [.045, .022]), blob((.05, .04, .07), (s * .13, -.27, 1.24))]
        L = [ringed(s * .13, 1.25, .085) for s in (-1, 1)] + [[(x, .72 - .4 * abs(x)) for x in np.linspace(-.12, .12, 9)]] + [[(.2 * math.sin(k * .5 + j), .32 + .33 * k / 30) for k in range(30)] for j in (0, 2.1, 4.2)] + [[(s * (.05 + .035 * k), 1.6), (s * (.05 + .035 * k), 1.45)] for s in (-1, 1) for k in range(5)]
    if n == 3:  # a coiled one with a wide mouth
        S = [(r * math.cos(a), r * math.sin(a), z) for a, r, z in ((t * .62 - 1.57, .34 - .006 * t, .14 + t * .036) for t in range(26))]; e = S[-1]; S += [(e[0] * .4, e[1] * .5, e[2] + .16), (0, .02, e[2] + .34), (0, -.06, e[2] + .55)]; R = [.05 + .1 * min(1, i / 5) for i in range(26)] + [.15, .15, .15]; z = e[2] + .6
        p = [limb(S, R, 16, 4), blob((.3, .28, .5), (0, .02, .45)), lathe([(0, 0), (.48, 0), (.46, .1), (0, .12)], 9, angle=20), blob((.25, .24, .15), (0, -.12, z)), blob((.27, .26, .075), (0, -.17, z - .1)), blob((.24, .22, .06), (0, -.17, z + .0))] + [blob((.075, .07, .075), (s * .15, -.18, z + .13)) for s in (-1, 1)] + [limb([(s * .15, .02, z + .1), (s * .24, .14, z + .2), (s * .22, .24, z + .32)], [.055, .045, .015]) for s in (-1, 1)]
        L = [[(x, z - .065 + .07 * abs(x / .26) ** 2) for x in np.linspace(-.26, .26, 20)]] + [ringed(s * .15, z + .13, .038, 16) for s in (-1, 1)]
    if n == 4:  # the sitting mountain: broad shoulders, small deep face, moss for hair
        o = boulders((.98, .84, 1.7), 77, .025, soft=.04, cuts=10, lo=.8, big=.07, small=.05); p = [o, blob((.24, .22, .28), (0, -.14, 1.6)), blob((.17, .07, .045), (0, -.31, 1.69)), bx((.92, .86, .12), (0, -.06, .06)), blob((.055, .08, .11), (0, -.37, 1.57)), blob((.16, .08, .06), (0, -.31, 1.42))]
        for s in (-1, 1): p += [limb([(s * .38, -.02, 1.32), (s * .48, -.16, .95), (s * .36, -.38, .72), (s * .3, -.46, .52)], [.17, .13, .115, .1]), blob((.12, .1, .13), (s * .28, -.46, .45)), blob((.17, .3, .2), (s * .27, -.28, .25))] + [limb([(s * .28 + d * .055, -.53, .48), (s * .28 + d * .058, -.56, .36)], [.03, .024], 8) for d in (-1.5, -.5, .5, 1.5)]
        L = [[(s * .06, 1.61), (s * .15, 1.6)] for s in (-1, 1)] + [[(-.1, 1.45), (0, 1.44), (.1, 1.45)]] + [[(r * math.cos(a), 1.06 + r * math.sin(a)) for r, a in ((.02 + .012 * k, k * .38) for k in range(16))]]
    o = solid(p, .011, 4, .5); engrave(o, onto(o, L), .016, .03); return o, m, mo

def make(kind, f):
    def g(n):
        o, m, mo = f(n); z = float(co(o)[:, 2].min()); fine(o, 60 + n * 7 + (kind == 'Idol') * 40, cracks=(2 if kind == 'Statue' else 3), bed=.002, moss=mo, rough=.32); c = co(o); c[:, 2] += .1 + z; put(o, c); o.data.materials.clear(); o.data.materials.append(granite(m, .68)); print('##', len(o.data.vertices), [round(q, 2) for q in o.dimensions]); low = bake(o, f'{kind}{n}', 5600 if kind == 'Statue' else 4200, vox=.011); export(f'Rocks/{kind}_{n}', [low], reach=.4, floor=.62)
    return g
run({'Statue': (make('Statue', statue), 5), 'Idol': (make('Idol', idol), 4)}, 1300)
