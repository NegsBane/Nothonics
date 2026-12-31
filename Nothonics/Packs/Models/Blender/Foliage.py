"""Paints the leaf sheets of the plants: twigs, needles, fronds and flowers are modeled leaf by leaf and photographed.
    bash bl.sh Foliage.py [OakLeaf …]
CELL holds where each picture is, so that the scripts for trees and plants can cut them out."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PlantKit import *
Q4 = [(0, 0, .5, .5), (.5, 0, 1, .5), (0, .5, .5, 1), (.5, .5, 1, 1)]
C4 = [(i / 4, 0, i / 4 + .25, 1) for i in range(4)]
T8 = [(i % 4 / 4, i // 4 / 2, i % 4 / 4 + .25, i // 4 / 2 + .5) for i in range(8)]
Q16 = [(i % 4 / 4, i // 4 / 4, i % 4 / 4 + .25, i // 4 / 4 + .25) for i in range(16)]
CELL = {**{k: Q4 for k in ('OakLeaf', 'BeechLeaf', 'BirchLeaf', 'FruitLeaf', 'Blossom', 'PineNeedle', 'SpruceNeedle', 'CedarNeedle', 'SnowNeedle', 'BushLeaf', 'Heath', 'Climber', 'Crop')},
        'PalmLeaf': C4, 'WillowLeaf': C4, 'Frond': C4, 'Reed': C4, 'Grain': C4, 'Herb': T8, 'Bloom': Q16,
        'Bare': [(0, 0, .25, 1), (.25, 0, .5, 1), (.5, 0, 1, .5), (.5, .5, 1, 1)],
        'Grass': [(i / 4, 0, i / 4 + .25, .5) for i in range(4)] + [(0, .5, .5, .75), (.5, .5, 1, .75), (0, .75, .5, 1), (.5, .75, 1, 1)],
        'Water': [(0, 0, .5, .5), (.5, 0, 1, .5), (0, .5, .25, 1), (.25, .5, .5, 1), (.5, .5, .75, .75), (.75, .5, 1, .75), (.5, .75, .75, 1), (.75, .75, 1, 1)],
        'Cactus': [(0, 0, .5, 1), (.5, 0, 1, .5), (.5, .5, .75, .75), (.75, .5, 1, .75), (.5, .75, .75, 1), (.75, .75, 1, 1)]}
LIME = (.165, .32, .075); BROWN = (.15, .10, .06); STEM = (.12, .16, .04)

def line(a, b, n=8, wob=.02, bow=0.):
    """A slightly crooked line in the plane of the sheet."""
    a, b = A3(a), A3(b); t = np.linspace(0, 1, n); d = b - a; s = np.array([-d[1], d[0], 0.]); p = a + d * t[:, None] + s * (bow * np.sin(t * math.pi))[:, None]; k = rnd(0, 99); w = np.stack([noise(np.stack([t * 3 + k, t * 0 + q, t * 0], 1), 5) for q in range(3)], 1) * wob; return p + w * t[:, None]
def twig(S, leaves, size=.2, shoots=6, per=5, col=LIME, spread=52, lean=48, stem=BROWN, reach=.42, r=.009, by=.2, rough=.55, end=True, bow=.05, top=.9, start=.16, flat=.45, stalk=.12, sub=0, airy=0.):
    """A twig that stands up, with side shoots and leaves on both sides."""
    ax = line((0, 0, 0), (rnd(-.06, .06), top, .02), 12, .04, rnd(-bow, bow)); S.tube(ax, np.linspace(r, r * .4, 12), stem); at = lambda P, t: A3([np.interp(t, np.linspace(0, 1, len(P)), P[:, k]) for k in range(3)]); lines = [(ax, 0., .5)]; side = pick(-1, 1)
    for i in range(shoots):
        t = lerp(start, .92, (i + rnd(-.2, .2)) / max(shoots - 1, 1)); t = min(max(t, .08), .95); side = -side; a = math.radians(spread + rnd(-10, 10)) * side; p = at(ax, t); L = reach * (1 - .5 * t) * rnd(.8, 1.1) * (1.0 if t > .25 else .8); q = p + np.array([math.sin(a), math.cos(a), rnd(-.12, .2)]) * L; P = line(p, q, 7, .02, -.12 * side); S.tube(P, np.linspace(r * .6, r * .3, 7), stem, 5); lines.append((P, a, 0.))
        for j in range(sub): # and shoots of the shoots
            u = lerp(.3, .85, (j + rnd(.2, .8)) / sub); b = a + math.radians(rnd(32, 55)) * (1 if j % 2 else -1); m = at(P, u); Q = line(m, m + np.array([math.sin(b), math.cos(b), rnd(-.1, .15)]) * L * rnd(.35, .55), 6, .015); S.tube(Q, np.linspace(r * .4, r * .22, 6), stem, 4); lines.append((Q, b, 0.))
    todo = []
    for P, a, t0 in lines:
        for i in range(per): todo.append((P, a, t0 + (1 - t0) * (i + .6) / per, 1 if i % 2 else -1))
        if end: todo.append((P, a, 1., 0))
    air = {id(P): rnd(.72, 1.3) for P, _, _ in lines}
    for i in rng.permutation(len(todo)):
        if airy and rng.rand() < airy: continue
        P, a, t, s = todo[i]; p = at(P, t); d = at(P, min(t + .1, 1)) - at(P, max(t - .1, 0)); g = math.atan2(d[0], d[1]) + math.radians(lean + rnd(-14, 14)) * s; z = size * rnd(.72, 1.12) * (1 if s else 1.1); k = p + np.array([math.sin(g), math.cos(g), .2]) * z * stalk
        if stalk > .05: S.tube([p, k], r * .3, stem, 4)
        S.leaf(pick(*leaves), k + [0, 0, rnd(0, .07)], g, z, rnd(-flat, flat) + .1, rnd(-flat, flat), vary(col, by) * air[id(P)], rough)
def needles(S, P, n, size, lean=55, width=.0035, col=(.07, .12, .035), by=.25, up=.5, tip=1.3, curl=0.):
    """Needles all around a shoot; tip: how much lighter their ends are."""
    P = A3(P); t = np.sort(rng.uniform(0, 1, n)); x = np.linspace(0, 1, len(P)); at = np.stack([np.interp(t, x, P[:, k]) for k in range(3)], 1); T = unit(np.stack([np.interp(t, x, np.gradient(P[:, k])) for k in range(3)], 1)); s = np.where(rng.rand(n) < .5, -1., 1.); sd = np.stack([-T[:, 1], T[:, 0], T[:, 2] * 0], 1); a = np.radians(lean) * rng.uniform(.65, 1.15, n) * (1 - .55 * t ** 6)
    e = rng.uniform(-.5, 1, n) * up; d = unit(T * np.cos(a)[:, None] + (sd * s[:, None] * np.cos(e * 1.5)[:, None] + np.array([0, 0, 1.]) * np.sin(e * 1.5)[:, None]) * np.sin(a)[:, None]); L = size * rng.uniform(.7, 1.1, n)[:, None]; w = unit(np.cross(d, [0, 0, 1.])) * width; m = at + d * L * .5 + [0, 0, width * .8] + np.array([0, 0, 1.]) * curl * L * .3; q = at + d * L - np.array([0, 0, 1.]) * curl * L * .2
    V = np.stack([at + w * .7, at - w * .7, m + w, m - w, q], 1).reshape(-1, 3); k = np.arange(n) * 5; F = np.concatenate([np.stack([k, k + 1, k + 3], 1), np.stack([k, k + 3, k + 2], 1), np.stack([k + 2, k + 3, k + 4], 1)]); c = A3(col) * (1 + rng.uniform(-by, by, (n, 1))) * (1 + rng.uniform(-by, by, (n, 3)) * .4); S.add(V, F, np.stack([c * .7, c * .7, c, c, c * tip], 1).reshape(-1, 3), .5)
def spray(S, shoots=9, size=.075, col=(.07, .12, .035), spread=48, reach=.42, dens=170, width=.004, up=.45, stem=(.14, .09, .05), sub=2, top=.95, lean=55, tip=1.35, droop=0., taper=.75, shoot=None):
    """A flat branch of a conifer; returns its shoots."""
    ax = line((0, 0, 0), (rnd(-.04, .04), top, 0), 12, .03); S.tube(ax, np.linspace(.011, .004, 12), stem); all_ = [ax[2:]]; side = 1
    for i in range(shoots * 2):
        t = lerp(.06, .93, (i + rnd(-.3, .3)) / (shoots * 2 - 1)); t = min(max(t, .04), .96); side = -side; p = A3([np.interp(t, np.linspace(0, 1, 12), ax[:, k]) for k in range(3)]); a = math.radians(spread + rnd(-8, 8)) * side; L = reach * (1 - taper * t) * rnd(.8, 1.12) * min(1, .55 + t * 2.4); q = p + A3([math.sin(a), math.cos(a), rnd(-.15, .1)]) * L; P = line(p, q, 7, .02, -.14 * side); S.tube(P, np.linspace(.005, .0025, 7), stem, 4); all_.append(P)
        for j in range(sub):
            u = lerp(.3, .75, (j + rnd(.1, .9)) / sub); b = a + math.radians(rnd(35, 50)) * (1 if j % 2 else -1); p2 = A3([np.interp(u, np.linspace(0, 1, 7), P[:, k]) for k in range(3)]); all_.append(line(p2, p2 + A3([math.sin(b), math.cos(b), rnd(-.1, .12)]) * L * rnd(.3, .5), 5, .01)); S.tube(all_[-1], .0022, stem, 4)
    for P in all_: L = np.linalg.norm(P[-1] - P[0]); needles(S, P, max(int(L * dens), 8), size, lean, width, vary(col, .15), up=up, tip=tip)
    return all_
def tufts(S, P, n=3, size=.2, count=60, col=(.07, .12, .04), width=.0032):
    """Long needles in bundles at the end of a shoot, as pines have."""
    for t in np.linspace(.55, 1, n): p = P[int(t * (len(P) - 1))]; q = p + unit(P[-1] - P[0]) * size * .35; needles(S, [p, (p + q) / 2, q], count, size, 62, width, vary(col, .15), up=.9, tip=1.25)
def blades(S, n, w, h, width=.012, col=(.28, .38, .09), bend=.35, by=.25, dry=0., foot=.25):
    """Grass from one foot."""
    for i in range(n):
        x = rnd(-1, 1); L = h * rnd(.45, 1.); b = x * bend * rnd(.5, 1.5) * h * .9 + rnd(-.1, .1) * h; t = np.linspace(0, 1, 9); X = x * w * foot + b * t ** 2.1; Y = L * (t - .22 * abs(b) / h * t ** 3); W = width * rnd(.7, 1.2) * np.maximum((1 - t ** 2.2), .03) * (.6 + .4 * np.minimum(1, t * 5)); z = rnd(-.05, .05); c = vary(col, by)
        if rng.rand() < dry: c = vary((.42, .33, .14), .15)
        d = unit(np.stack([np.gradient(Y), -np.gradient(X)], 1)); V = np.concatenate([np.stack([X + d[:, 0] * W * q, Y + d[:, 1] * W * q, z + abs(q) * W * .5 + .02 * t], 1) for q in (-1, 0, 1)]); k = np.arange(8); F = np.concatenate([np.stack([k + 9 * j, k + 9 * j + 9, k + 9 * j + 10, k + 9 * j + 1], 1)[:, ::-1] for j in (0, 1)]); f = np.tile(.62 + .55 * t, 3) * np.repeat([1.05, .82, 1.05], 9); S.add(V, F, f[:, None] * c, .6)
def ball(S, at, r, col, rough=.4, n=10, squash=1., light=1.):
    a, b = np.meshgrid(np.linspace(0, math.pi, n + 1), np.linspace(0, math.tau, 2 * n + 1), indexing='ij'); V = np.stack([np.sin(a) * np.cos(b), np.sin(a) * np.sin(b) * squash, np.cos(a)], -1).reshape(-1, 3) * r + A3(at); i, j = np.meshgrid(np.arange(n), np.arange(2 * n), indexing='ij'); k = 2 * n + 1; q = (i * k + j).ravel(); S.add(V, np.stack([q, q + 1, q + k + 1, q + k], 1), A3(col) * (1 + .15 * noise(V * 90, 6))[:, None], rough)
def petals(S, at, n, half, size, col, rings=1, pitch=.4, ph=None, vein=.2, rough=.5, curl=.3, turn=0.):
    ph = rnd(0, 6) if ph is None else ph
    for k in range(rings):
        for i in range(n): S.leaf(shape(half, 1, 10, 4, .15, curl, 0, vein), A3(at) + [0, 0, .02 * k], ph + turn + (i + .5 * k) / n * math.tau, size * (1 - .22 * k) * rnd(.93, 1.05), pitch + .3 * k, 0, vary(col, .06), rough)

oval = lambda w, p=.9, sharp=1.: lambda t: w * max(math.sin(math.pi * min(t, 1) ** p), 0) ** sharp
def oakhalf(t): return .02 if t < .06 else max(.02 * (1 - t), .31 * math.sin(math.pi * ((t - .06) / .94) ** 1.25) ** .7 * (.74 + .26 * math.cos((t - .2) * math.tau * 4.1)))
def saw(f, n=12, d=.12): return lambda t: f(t) * (1 - d * ((t * n) % 1))
def palmr(lobes, deep, back=.35, sharp=1.): return lambda a: (lambda x: (1 - deep * (.5 - .5 * math.cos(x * math.pi * (lobes - 1) / 2.45)) ** sharp) * (1 - (1 - back) * (abs(a) / math.pi) ** 2.2) * (1 - .75 * math.exp(-((abs(a) - math.pi) / .22) ** 2)))(a)

def OakLeaf():
    S = Sheet('Plants_OakLeaf'); l = [shape(oakhalf, 1, 30, 5, rnd(.1, .3), rnd(-.2, .15), 4.1, .5, .05) for _ in range(4)]
    for i, c in enumerate(Q4): S.cell(*c); twig(S, l, .118, 9 + i % 2, 6, LIME, 54, 48, reach=.62, top=.88, sub=3, stalk=.08, by=.32, airy=.42)
    S.paint()
def BeechLeaf():
    S = Sheet('Plants_BeechLeaf'); l = [shape(oval(.31, .85), 1, 22, 5, rnd(.1, .25), rnd(-.2, .1), 8, .32, .05) for _ in range(4)]
    for i, c in enumerate(Q4): S.cell(*c); twig(S, l, .098, 10, 7, (.16, .31, .075), 52, 50, (.17, .12, .08), .60, .007, top=.90, sub=3, by=.32, airy=.42)
    S.paint()
def BirchLeaf():
    S = Sheet('Plants_BirchLeaf'); f = lambda t: .36 * (min(t / .22, 1) ** .7) * (1 - t) ** .85 * (1.22 if t < .3 else 1.22 - .1 * (t - .3)); l = [shape(saw(f, 11, .16), 1, 33, 4, rnd(.05, .2), rnd(-.2, .1), 6, .3, .03) for _ in range(4)]
    for i, c in enumerate(Q4): S.cell(*c); twig(S, l, .070, 11, 8, (.215, .39, .105), 40, 58, (.10, .055, .035), .60, .005, top=.94, stalk=.3, sub=3, by=.32, airy=.45)
    S.paint()
def FruitLeaf():
    S = Sheet('Plants_FruitLeaf'); l = [shape(saw(oval(.29, .85), 14, .08), 1, 30, 5, rnd(.15, .4), rnd(-.3, .05), 6, .35, .08) for _ in range(4)]
    for i, c in enumerate(Q4): S.cell(*c); twig(S, l, .135, 9, 5, (.17, .32, .08), 52, 48, (.16, .11, .075), .56, .009, top=.86, stalk=.2, sub=2, by=.3, airy=.38)
    S.paint()
def Blossom():
    S = Sheet('Plants_Blossom')
    for i, c in enumerate(Q4):
        S.cell(*c); ax = line((0, 0, 0), (.03, .85, 0), 12, .05); S.tube(ax, np.linspace(.012, .005, 12), (.10, .06, .045)); pts = [ax[k] for k in range(2, 12)]
        for j in range(9): a = (-1) ** j * math.radians(rnd(35, 62)); p = ax[2 + j]; L = rnd(.2, .4) * (1.1 - j * .05); P = line(p, p + A3([math.sin(a), math.cos(a), .03]) * L, 7, .02, -.1 * (-1) ** j); S.tube(P, .004, (.10, .06, .045), 5); pts += [P[k] for k in (1, 2, 3, 4, 5, 6)]
        for p in pts:
            for _ in range(3):
                q = p + rng.normal(size=3) * [.03, .03, .012] + [0, 0, .03]; petals(S, q, 5, oval(.42, .62), .043 * rnd(.8, 1.15), (.82, .60, .66) if rng.rand() < .7 else (.84, .74, .76), 1, rnd(.05, .9), vein=.12); ball(S, q + [0, 0, .008], .008, (.70, .30, .32), .7, 4)
            if rng.rand() < .16: S.leaf(shape(oval(.27), 1, 12, 4, .3, -.1, 5), p, rnd(-1.4, 1.4), .09, .2, 0, (.42, .5, .25))
    S.paint(dark=.4)
def wander(p, az, el, L, n, wa=.07, we=.05):
    """A shoot that wanders a little: its points, and the direction (around, up) at each. Around is measured from +y."""
    P = [A3(p)]; D = []; va = ve = oe = 0.
    for i in range(n): va = .7 * va + rng.normal() * wa; ve = .7 * ve + rng.normal() * we; az += va; oe = .9 * oe + ve; e = (el(( i + .5) / n) if callable(el) else el) + oe; D.append((az, e)); P.append(P[-1] + A3([-math.sin(az) * math.cos(e), math.cos(az) * math.cos(e), math.sin(e)]) * L / n)
    return A3(P), D
def along(P, D, t): x = min(max(t, 0), .9999) * (len(P) - 1); i = int(x); return P[i] + (P[i + 1] - P[i]) * (x - i), D[i]
def cedar_spray(few=9, long=(.016, .026), step=(.0065, .0115), wide=(.0022, .003), around=0., shoots=(.018, .032), reach=1.):
    """One spray of a cedar: short shoots that each carry a rosette of needles. around: 1 = needles that stand around the shoot and point forward, as on a spruce. Gives points, faces and how young each needle is."""
    V = []; Y = []; W = []; L = rnd(.30, .38); main, md = wander((0, 0, 0), 0, lambda t: .05 + .15 * t, L, 8, .05, .04); twigs = [(main, md, L, .0032)]; s = .02; side = 1
    while s < L * .93: t = s / L; q, (a, e) = along(main, md, t); l = (rnd(.055, .10) * (1.25 - .75 * t) + .01) * reach; twigs.append((*wander(q, a + side * rnd(.65, 1.05), e + rnd(-.1, .4), l, 4, .08, .07), l, .002)); side = -side; s += rnd(*shoots)
    for P, D, l, r in twigs:
        W.append((P, r)); s = rnd(.002, .01)
        while s < l:
            q, (a, e) = along(P, D, s / l); T = A3([-math.sin(a) * math.cos(e), math.cos(a) * math.cos(e), math.sin(e)]); lat = unit(np.cross([0, 0, 1.], T)); ph = rng.normal() * .95; ax = unit(np.cross(T, lat) * math.cos(ph) + lat * math.sin(ph) + T * .25); ax = unit(ax * (1 - around) + T * around); n = few + rng.randint(4); c = rng.uniform(.05 + .30 * around, .97 - .15 * around, n); f = rng.uniform(0, 6.28, n); k = np.sqrt(1 - c * c); e1 = unit(np.cross(ax, T)); e2 = np.cross(ax, e1); d = ax * c[:, None] + e1 * (k * np.cos(f))[:, None] + e2 * (k * np.sin(f))[:, None]; b = q + ax * .004; ln = rng.uniform(*long, n)[:, None]; w = rng.uniform(*wide, n)[:, None]; sd = unit(np.cross(d, rng.normal(size=(n, 3)))); V.append(np.stack([b - sd * w * .4, b + sd * w * .4, b + d * ln * .55 + sd * w * .5, b + d * ln * .55 - sd * w * .5, b + d * ln], 1).reshape(-1, 3)); Y.append(np.repeat(.55 * s / l + .35 * q[1] / L + rng.normal() * .12 - (.9 if rng.rand() < .015 else 0) + rng.normal(size=n) * .08, 5)); s += rnd(*step)
    return np.concatenate(V), np.concatenate(Y), W
def young(v, stops=((0, (.13, .10, .045)), (.05, (.050, .082, .052)), (.40, (.078, .130, .078)), (.75, (.140, .205, .105)), (1, (.225, .285, .135)))):
    return np.stack([np.interp(v, [p for p, _ in stops], [c[i] for _, c in stops]) for i in range(3)], 1)
def boughs(name, protos, stops=None, bark=(.13, .10, .075), gap=1., snow=0., hang=0., lit=1.4, **paint):
    """Four ends of side branches with all their sprays. gap: between the sprays; snow: how much lies on them; hang: how far the shoots droop."""
    S = Sheet(name); own = [stops] if stops else []
    def put_(p, a, e, z, tint):
        V, Y, W = protos[rng.randint(len(protos))]; m = np.array(Matrix.Rotation(a, 3, 'Z') @ Matrix.Rotation(e, 3, 'X') @ Matrix.Rotation(rng.normal() * .28, 3, 'Y')) * z; n = len(V) // 5; k = np.arange(n) * 5; S.add(V @ m.T + p, np.concatenate([np.stack([k, k + 1, k + 2], 1), np.stack([k, k + 2, k + 3], 1), np.stack([k + 3, k + 2, k + 4], 1)]), young(np.clip(.22 + .42 * Y + .55 * (tint + rng.normal() * .13), 0, 1), *own) * lit, .5); [S.tube(P @ m.T + p, np.linspace(r, r * .55, len(P)) * z, bark, 4) for P, r in W[:1]]
        for P, r in W if snow else ():
            for q in P[1::2] @ m.T + p:
                if noise(np.array([[q[0] * 7, q[1] * 7, 3.]]), 2)[0] > .25 - snow: ball(S, q + [rnd(-.006, .006), rnd(-.006, .006), .03], rnd(.011, .024), (.80, .84, .90), .6, 5, rnd(.7, 1.3))
    def third(p, a, e, L, tint):
        P, D = wander(p, a, e + rnd(0, .1) - hang, L, 5); S.tube(P, np.linspace(.003 + .005 * L, .0025, 6), bark, 4); s = rnd(.02, .08); side = pick(-1, 1)
        while s < L: q, (b, f) = along(P, D, s / L); put_(q, b + side * rnd(.45, 1.05), f + rnd(0, .5), rnd(.72, 1.08), tint); side = -side; s += rnd(.075, .125) * gap
        put_(P[-1], *D[-1], rnd(.85, 1.15), tint + .1)
    for i, c in enumerate(Q4):
        S.cell(*c); L = 1.0; P, D = wander((0, 0, 0), 0, .05, L, 7, .05, .04); S.tube(P, np.linspace(.013, .005, 8), bark, 6); s = .10; side = pick(-1, 1)
        while s < L: t = s / L; q, (a, e) = along(P, D, t); third(q, a + side * rnd(.65, 1.1), e + rnd(-.05, .3), (.17 + .40 * (1 - t) ** .75) * rnd(.75, 1.15), rng.normal() * .08); side = -side; s += rnd(.085, .13) * (1 + (gap - 1) * .5)
        third(P[-1], *D[-1], .2, 0.); S.fit(); print('cell', i, S.n)
    S.paint(**{'ao': .03, **paint})
def CedarNeedle(): boughs('Plants_CedarNeedle', [cedar_spray() for _ in range(7)], lit=1.3)
def PineNeedle():
    """Long needles in brushes."""
    boughs('Plants_PineNeedle', [cedar_spray(13, (.045, .070), (.014, .022), (.0026, .0036), .45, (.05, .08), 1.1) for _ in range(7)], ((0, (.15, .11, .05)), (.05, (.055, .090, .040)), (.40, (.095, .150, .070)), (.75, (.160, .225, .100)), (1, (.235, .290, .130))), (.20, .12, .07), 1.5)
def SpruceNeedle():
    """Short needles all around each shoot."""
    boughs('Plants_SpruceNeedle', [cedar_spray(9, (.017, .026), (.0050, .0080), (.0024, .0032), .85, (.022, .036), 1.25) for _ in range(7)], ((0, (.12, .09, .04)), (.05, (.036, .066, .034)), (.40, (.060, .108, .052)), (.75, (.105, .170, .075)), (1, (.190, .260, .105))), (.12, .08, .05), 1.1)
def SnowNeedle(): boughs('Plants_SnowNeedle', [cedar_spray(8, (.017, .026), (.0060, .0095), (.0024, .0032), .85, (.022, .036), 1.25) for _ in range(6)], ((0, (.12, .09, .04)), (.05, (.036, .064, .040)), (.40, (.058, .100, .060)), (.75, (.095, .150, .085)), (1, (.150, .210, .115))), (.12, .08, .05), 1.15, .45, lit=1.25, dark=.3)
def BushLeaf():
    S = Sheet('Plants_BushLeaf'); box = [shape(oval(.3, .8, .7), 1, 10, 4, .2, .05, 5, .25) for _ in range(3)]; hazel = [shape(saw(oval(.41, .8, .75), 9, .13), 1, 28, 5, .15, -.15, 6, .4) for _ in range(3)]; laurel = [shape(oval(.17, .9), 1, 16, 4, .4, -.2, 9, .25) for _ in range(3)]
    S.cell(*Q4[0]); twig(S, box, .072, 12, 10, (.165, .31, .08), 48, 50, reach=.60, r=.007, rough=.4, stalk=.02, flat=.7, sub=3, by=.32, airy=.38)
    S.cell(*Q4[1]); twig(S, hazel, .112, 9, 6, (.17, .31, .075), 54, 50, reach=.60, rough=.7, sub=3, by=.32, airy=.42)
    S.cell(*Q4[2]); twig(S, laurel, .145, 10, 6, (.155, .30, .075), 50, 40, reach=.56, rough=.4, sub=2, by=.3, airy=.35)
    S.cell(*Q4[3]) # leaves over all of it, for the inside of clipped hedges
    for _ in range(1500): S.leaf(pick(*box), (rnd(0, 1), rnd(0, 1), rnd(0, .16)), rnd(-3, 3), rnd(.055, .08), rnd(-.2, .9), rnd(-.8, .8), vary((.23, .35, .08), .3), .45)
    S.fit(0, center=True, full=True); S.paint()
def Heath():
    S = Sheet('Plants_Heath')
    S.cell(*Q4[0]) # heather: many upright sprigs with small bells
    for k in range(13):
        x = rnd(-1, 1); P = line((x * .05, 0, 0), (x * .42, rnd(.6, .95), rnd(-.05, .08)), 9, .04, -x * .15); S.tube(P, np.linspace(.006, .003, 9), (.16, .09, .06), 5); needles(S, P, 110, .03, 50, .0035, (.13, .17, .07))
        for t in np.linspace(.42, 1, 26): p = P[0] + 0; p = A3([np.interp(t, np.linspace(0, 1, 9), P[:, q]) for q in range(3)]) + rng.normal(size=3) * [.014, .006, .01] + [0, 0, .012]; ball(S, p, rnd(.009, .013), vary((.55, .22, .46), .2), .6, 4, 1.4)
    S.cell(*Q4[1]); g = [shape(oval(.2, .9, .8), 1, 8, 3, .3, 0, 3, .2)]; twig(S, g, .06, 14, 9, (.36, .37, .24), 38, 45, (.33, .26, .18), .55, .008, rough=.85, stalk=.0, flat=.8) # gray desert shrub
    S.cell(*Q4[2]) # thorny dry twig
    for k in range(9):
        x = rnd(-1, 1); P = line((x * .04, 0, 0), (x * .45, rnd(.55, .95), 0), 10, .1, -x * .2); S.tube(P, np.linspace(.010, .003, 10), vary((.30, .23, .16), .1), 5)
        for j in range(3, 10):
            for s in (-1, 1): a = math.atan2(x * .4, .8) + s * rnd(.5, 1.0); q = P[j] + A3([math.sin(a), math.cos(a), rnd(-.1, .2)]) * rnd(.05, .22); S.tube(line(P[j], q, 5, .02), np.linspace(.005, .0015, 5), vary((.33, .26, .18), .1), 4)
    S.cell(*Q4[3]); y = [shape(oval(.045, .5, .8), 1, 14, 3, .8, -.12, 0, .1, tip=.3)] # a rosette of sharp leaves
    for k in range(34): a = rnd(-1.35, 1.35); S.leaf(y[0], (a * .03, .02, rnd(-.05, .1)), a, rnd(.7, .98), rnd(-.2, .4), 0, vary((.27, .34, .17), .15), .5)
    S.paint()
def Climber():
    S = Sheet('Plants_Climber'); ivy = [palmate(palmr(5, .42, .55), 60, 6, 5, 2.4, .5) for _ in range(3)]; vine = [palmate(lambda a: palmr(5, .30, .6)(a) * (1 - .1 * ((abs(a) * 5.5) % 1)), 90, 7, 5, 2.4, .4) for _ in range(3)]
    for c, l, z, n, col in ((Q4[0], ivy, .078, 85, (.18, .27, .07)), (Q4[1], ivy, .068, 100, (.20, .29, .075)), (Q4[2], vine, .115, 40, (.22, .32, .07)), (Q4[3], vine, .10, 46, (.24, .33, .07))):
        S.cell(*c)
        for k in range(7): x = rnd(-.25, .25); S.tube(line((x * .4, 0, 0), (x * 1.6, rnd(.6, .95), 0), 10, .12, rnd(-.2, .2)), np.linspace(.009, .004, 10), (.17, .12, .07), 5)
        for k in range(n): y = rng.rand() ** .85; w = .47 * math.sin(math.pi * min(.12 + y * .85, 1)) ** .6; x = rnd(-w, w); S.leaf(pick(*l), (x, .04 + y * .9, .03 + rnd(0, .09)), math.pi * .5 * x + math.pi + rnd(-.7, .7), z * rnd(.7, 1.15), rnd(-.35, .5), rnd(-.5, .5), vary(col, .22), .45)
    S.paint(tintable=True)
def Crop():
    S = Sheet('Plants_Crop'); S.cell(*Q4[0]); S.leaf(shape(lambda t: .10 + .36 * math.sin(math.pi * min(t, 1) ** .75) ** .6 * (1 + .06 * math.sin(t * 40)) if t > .03 else .08, 1, 60, 12, .1, .15, 6, .5, .5, edge=.25), (0, 0, 0), 0, 1, 0, 0, (.27, .40, .22), .45) # cabbage
    S.cell(*Q4[1])
    for k in range(11): # carrots: feathers
        a = rnd(-.55, .55); L = rnd(.6, .95); P = line((a * .05, 0, 0), (math.sin(a) * L, math.cos(a) * L, rnd(-.05, .1)), 14, .03, -a * .2); S.tube(P, np.linspace(.008, .003, 14), (.24, .36, .10), 5); c = vary((.18, .32, .06), .15)
        for j in range(4, 14):
            for s in (-1, 1):
                b = a + s * .95; l = .17 * math.sin(math.pi * (j - 2.5) / 12.5) + .03; q = P[j]; e = q + A3([math.sin(b), math.cos(b), .1]) * l; needles(S, line(q, e, 5, .01), 26, .05, 48, .006, c, up=.5)
    S.cell(*Q4[2]); S.tube(line((0, 0, 0), (0, .42, 0), 8, .03), .016, (.26, .36, .12)); S.leaf(palmate(lambda a: palmr(5, .18, .75)(a) * (1 - .05 * ((abs(a) * 7) % 1)), 110, 9, 5, 2.4, .5, .2), (0, .45, .05), 0, .5, 0, 0, (.20, .32, .08), .75) # pumpkin
    S.cell(*Q4[3]); l = [shape(lambda t: .42 * (min(t / .2, 1) ** .6) * (1 - t) ** .7 * 1.15, 1, 18, 5, .15, -.2, 5, .35)]; P = line((0, 0, 0), (0, .95, 0), 16, .1); S.tube(P, .008, (.24, .34, .10), 5) # beans
    for k in range(34):
        j = rng.randint(1, 16); a = rnd(-2.2, 2.2); q = P[j] + A3([math.sin(a), math.cos(a), .2]) * rnd(.05, .24)
        S.tube([P[j], q], .004, (.24, .34, .10), 4); S.leaf(l[0], q + [0, 0, rnd(0, .05)], a + rnd(-.4, .4), rnd(.14, .2), rnd(-.3, .3), rnd(-.4, .4), vary((.20, .33, .07), .18), .6)
    for k in range(9): p = P[rng.randint(3, 15)] + [rnd(-.2, .2), -.02, .14]; S.tube(p + A3([(0, 0, 0), (.006, -.06, .01), (.004, -.13, .01), (-.006, -.19, 0)]), [.004, .012, .012, .003], (.30, .45, .12), 6, .4)
    S.paint()
def PalmLeaf():
    S = Sheet('Plants_PalmLeaf'); l = shape(lambda t: .042 * math.sin(math.pi * min(.06 + t * .94, 1) ** .55) ** .8, 1, 12, 2, 1.2, -.22, 0, .3, tip=.35)
    for i, c in enumerate(C4):
        S.cell(*c); P = line((0, 0, 0), (rnd(-.03, .03), 4., 0), 40, .02, .01); g = (.24, .30, .09) if i < 3 else (.36, .26, .13); S.tube(P, np.linspace(.05, .008, 40), A3(g) * 1.25, 6)
        for k in range(100):
            t = .1 + .9 * k / 99
            for s in (-1, 1):
                if (i == 3 and rng.rand() < .22) or (i == 2 and rng.rand() < .1): continue
                p = A3([np.interp(t, np.linspace(0, 1, 40), P[:, q]) for q in range(3)]); L = .62 * math.sin(math.pi * (.10 + .8 * t)) ** .6 * rnd(.88, 1.06); a = s * math.radians(lerp(62, 26, t ** 1.4) + rnd(-5, 5)); S.leaf(l, p + [0, 0, .02], a, L * 1.05, rnd(-.12, .12), s * .6, vary(g, .16), .45)
    S.fit(full=True); S.paint()
def WillowLeaf():
    S = Sheet('Plants_WillowLeaf'); l = [shape(oval(.085, .8), 1, 10, 3, .3, rnd(-.3, .1), 0, .25) for _ in range(3)]
    for i, c in enumerate(C4):
        S.cell(*c)
        for k in range(7):
            x = rnd(-1, 1); L = rnd(2.6, 3.95) if k else 3.95; P = line((x * .12, 0, rnd(-.05, .05)), (x * .36, L, 0), 30, .12, rnd(-.03, .03)); S.tube(P, np.linspace(.011, .004, 30), (.30, .28, .10), 5); n = int(L * 11)
            for j in range(n): t = (j + 1) / n; p = A3([np.interp(t, np.linspace(0, 1, 30), P[:, q]) for q in range(3)]); S.leaf(pick(*l), p, (1 if j % 2 else -1) * rnd(.3, .75) if j < n - 1 else 0, rnd(.22, .32), rnd(-.3, .3), rnd(-.6, .6), vary((.29, .37, .10), .18), .5)
    S.fit(); S.paint()
def Bare():
    S = Sheet('Plants_Bare')
    for c in CELL['Bare'][:2]: # moss that hangs in long beards
        S.cell(*c)
        locks = [(x + rnd(-.12, .12), rnd(.35, 1.) * (1 - .35 * abs(x))) for x in np.linspace(-1, 1, 6)]; locks[rng.randint(2, 4)] = (rnd(-.2, .2), 1.)
        for k in range(66):
            x, L = locks[k % 6]; x += rng.normal() * .10; L *= 4 * rnd(.55, 1); n = 34; t = np.linspace(0, 1, n); q = rnd(0, 99); X = x * (.20 + .16 * np.sin(np.minimum(t * L / 4 * 5, 1.57))) * (1 - .10 * t) + .07 * noise(np.stack([t * 5 + q, t * 0, t * 0], 1), 3) + .03 * np.sin(t * 40 + q); c0 = vary((.30, .33, .22), .22); S.tube(np.stack([X, t * L, rnd(-.1, .1) + .04 * np.cos(t * 40 + q)], 1), np.linspace(.013, .006, n), c0, 4, .95)
            for j in range(2, n, 2): a = rnd(-1.2, 1.2); p = A3([X[j], t[j] * L, 0]); S.tube(p + A3([(0, 0, 0), (math.sin(a) * .05, .05, .02), (math.sin(a) * .06, .13, 0)]), [.008, .007, .004], c0, 3, .95)
    for c in CELL['Bare'][2:]: # bare twigs
        S.cell(*c)
        def grow(p, a, L, r, d):
            P = line(p, p + A3([math.sin(a), math.cos(a), rnd(-.1, .1)]) * L, 8, .05, rnd(-.1, .1)); S.tube(P, np.linspace(r, r * .55, 8), vary((.17, .14, .11), .1), 6, .9)
            if d:
                for j, s in ((3, -1), (5, 1), (7, -1), (7, 1)) if d > 1 else ((3, 1), (5, -1), (7, .4)): grow(P[j], a + s * rnd(.35, .75), L * rnd(.5, .75), r * .55, d - 1)
        grow(A3([0, 0, 0]), rnd(-.1, .1), .36, .020, 4)
    S.paint()
def Frond():
    S = Sheet('Plants_Frond'); l = shape(lambda t: .13 * (1 - t) ** .8 * (.72 + .28 * math.cos(t * math.tau * 8)) + .004, 1, 40, 3, .2, -.12, 8, .3); g = shape(saw(oval(.30, .75), 9, .22), 1, 36, 5, .25, -.2, 7, .45)
    for i, c in enumerate((C4[0], C4[1], C4[3])):
        S.cell(*c); P = line((0, 0, 0), (rnd(-.1, .1), 4, 0), 30, .05, .02); col = [(.16, .28, .055), (.19, .31, .06), (.33, .22, .09)][i]; S.tube(P, np.linspace(.03, .008, 30), (.20, .19, .07), 6)
        for k in range(46):
            t = .13 + .87 * k / 45; L = .52 * (math.sin(math.pi * (.16 + .84 * t) ** .9) ** .8 if t < .97 else .12) + .02; p = A3([np.interp(t, np.linspace(0, 1, 30), P[:, q]) for q in range(3)])
            for s in (-1, 1): S.leaf(l, p + [0, .02 * s, 0], s * math.radians(rnd(68, 76) - 26 * t ** 3), L * rnd(.93, 1.05), rnd(-.1, .15), 0, vary(col, .12), .65)
    S.cell(*C4[2]); P = line((0, 0, 0), (.03, 3.9, 0), 20, .06); S.tube(P, np.linspace(.03, .012, 20), (.20, .27, .08), 6) # nettle
    for k in range(15):
        t = .06 + .93 * k / 14; p = A3([np.interp(t, np.linspace(0, 1, 20), P[:, q]) for q in range(3)]); L = .52 * (1 - .62 * t)
        for s in (-1, 1): S.leaf(g, p, s * rnd(1.0, 1.45), L * rnd(.9, 1.1), rnd(-.2, .3), rnd(-.3, .3), vary((.13, .25, .05), .15), .7)
        if k % 2 == 0: S.leaf(g, p + [0, 0, .05], rnd(-.5, .5) + math.pi * (k % 4 == 0), L * .6, .5, 0, vary((.15, .27, .05), .15), .7)
        if k > 6:
            for s in (-1, 1): S.tube(line(p, p + A3([s * .24, -.13, .05]), 6, .05), .016, (.33, .38, .17), 5)
    S.fit(full=False); S.paint()
def Reed():
    S = Sheet('Plants_Reed'); lf = shape(lambda t: .035 * math.sin(math.pi * min(.1 + t * .9, 1) ** .6) ** .8, 1, 16, 2, .8, -.1, 0, .2, tip=.2)
    S.fit(full=True); S.cell(*C4[0]) # reeds with plumes
    for k in range(5):
        x = rnd(-1, 1); H = rnd(3., 3.95); P = line((x * .16, 0, 0), (x * .3, H, 0), 20, .05); S.tube(P, np.linspace(.018, .008, 20), (.35, .36, .15), 6)
        for j in range(5): t = rnd(.15, .75); p = P[int(t * 19)]; S.leaf(lf, p, pick(-1, 1) * rnd(.25, .6), rnd(.8, 1.3), rnd(-.2, .2), 0, vary((.27, .33, .11), .2), .6)
        for j in range(60): t = rnd(.82, 1); p = P[-1] * t + [0, 0, 0]; a = rnd(-.7, .7); S.tube([p, p + A3([math.sin(a) * .12, .13, rnd(-.03, .05)]), p + A3([math.sin(a) * .2, .17, 0])], [.004, .012, .004], vary((.34, .24, .17), .2), 4, .95)
    S.fit(full=True); S.cell(*C4[1]) # cattails
    blades(S, 14, .8, 3.7, .035, (.20, .30, .10), .12, .18, .08, .3)
    for k in range(3): x = (k - 1) * .22 + rnd(-.05, .05); H = rnd(3.1, 3.9); P = line((x * .5, 0, .06), (x, H, .06), 16, .03); S.tube(P, .014, (.28, .33, .13), 6); S.tube([P[-1] - A3([0, z, 0]) for z in (.95, .92, .85, .5, .33, .30)], [.015, .045, .06, .06, .045, .012], (.17, .085, .04), 10, .95)
    S.fit(full=True); S.cell(*C4[2]); blades(S, 20, .9, 3.7, .04, (.22, .32, .10), .16, .2, .12, .3)
    S.fit(full=True); S.cell(*C4[3]); blades(S, 26, .9, 3.6, .022, (.34, .33, .14), .2, .2, .4, .3)
    S.fit(full=True); S.paint()
def Grain():
    S = Sheet('Plants_Grain'); lf = shape(lambda t: .03 * math.sin(math.pi * min(.15 + t * .85, 1) ** .6), 1, 12, 2, .5, -.2, 0, .1)
    def ear(p, a, beard, col, L=.42):
        for j in range(18):
            y = L * j / 17
            for s in (-1, 0, 1): q = A3(p) + A3([math.sin(a), math.cos(a), 0]) * y + A3([math.cos(a), -math.sin(a), 0]) * s * .028 + [0, 0, .02 * (s == 0)]; ball(S, q, .021 * (1 - .4 * (j / 17) ** 3), vary(col, .13), .7, 4, 1.7); beard and S.tube([q, q + A3([math.sin(a + s * .2), math.cos(a + s * .2), .02]) * beard], [.004, .001], A3(col) * 1.1, 3)
    for i, c in enumerate(C4):
        S.fit(full=True); S.cell(*c); col = [(.52, .36, .13), (.47, .35, .13), (.56, .44, .20), (.42, .33, .16)][i]
        for k in range(10 if i < 3 else 7):
            x = rnd(-1, 1); H = rnd(2.7, 3.4); bent = i == 3; P = line((x * .3, 0, rnd(-.05, .05)), (x * .4 + (rnd(-.1, .1) if bent else 0), H, 0), 16, .06, rnd(-.03, .03)); S.tube(P, .012, vary(A3(col) * .85, .1), 5)
            for j in range(3): S.leaf(lf, P[rng.randint(2, 12)], pick(-1, 1) * rnd(.3, .9), rnd(.6, 1.1), 0, 0, vary((.42, .36, .14), .15), .8)
            ear(P[-1], x * .15 + rnd(-.25, .25) * (1 + (i == 2)), .55 if i == 2 else .12, col, rnd(.38, .5))
    S.fit(full=True); S.paint()
def Grass():
    S = Sheet('Plants_Grass')
    for i, c in enumerate(CELL['Grass']):
        S.cell(*c)
        if i < 4:
            blades(S, 36, .8, 1.7, .014, (.29, .38, .10), .22, .22, .12, .5)
            for k in range(3 + i % 2 * 5):
                x = rnd(-1, 1); H = rnd(1.4, 1.95); P = line((x * .3, 0, .04), (x * .42, H, .04), 12, .05, rnd(-.05, .05)); S.tube(P, .005, (.34, .33, .15), 4)
                for j in range(24): t = rnd(.72, 1); p = P[0] * (1 - t) + P[-1] * t; a = rnd(-.8, .8); q = p + A3([math.sin(a) * .06, .06, 0]); S.tube([p, q], [.0015, .0015], (.4, .34, .18), 3); ball(S, q, .010, vary((.44, .36, .2), .2), .8, 3, 1.9)
        else: blades(S, 60, 1.9, .95, .015, (.28, .39, .10), .42, .25, .05, .42)
    S.paint()
def Herb():
    S = Sheet('Plants_Herb'); sage = shape(oval(.2, .8, .8), 1, 16, 4, .3, -.25, 6, .4); mint = shape(saw(oval(.3, .75), 8, .15), 1, 24, 4, .25, -.2, 5, .45); long_ = shape(oval(.11, .8), 1, 14, 3, .4, -.35, 0, .25)
    def stand(n, leaf, size, col, pairs=6, H=1.85, a0=1.1, sp=.35, st=STEM):
        out = []
        for k in range(n):
            x = (k - (n - 1) / 2) / max(n / 2, 1) + rnd(-.1, .1); P = line((x * .06, 0, 0), (x * sp, H * rnd(.75, 1), 0), 14, .04, -x * .1); S.tube(P, np.linspace(.011, .005, 14), st, 5); out.append(P)
            for j in range(pairs):
                t = .06 + .86 * j / pairs; p = A3([np.interp(t, np.linspace(0, 1, 14), P[:, q]) for q in range(3)])
                for s in (-1, 1): S.leaf(leaf, p, s * rnd(a0 - .3, a0 + .2), size * rnd(.8, 1.15) * (1 - .45 * t), rnd(-.2, .4), rnd(-.4, .4), vary(col, .18), .7)
        return out
    S.cell(*T8[0]); stand(4, long_, .5, (.19, .30, .07), 6)
    S.cell(*T8[1]); stand(3, mint, .34, (.17, .29, .07), 6)
    S.cell(*T8[2]); blades(S, 20, .8, 1.8, .018, (.20, .31, .08), .25)
    S.cell(*T8[3]); stand(5, sage, .42, (.32, .37, .25), 7, 1.6)
    S.cell(*T8[4]); stand(5, mint, .27, (.14, .27, .06), 9, 1.7)
    S.cell(*T8[5]) # chamomile
    for P in stand(6, long_, .16, (.19, .31, .08), 9, 1.6, .7, .42):
        for e in (P[-1], P[-1] + [rnd(-.2, .2), -.22, .05]): petals(S, e + [0, 0, .08], 13, oval(.16, .6, .6), .10, (.80, .80, .74), 1, .1, vein=.1); ball(S, e + [0, 0, .10], .036, (.75, .47, .05), .8, 6)
    S.cell(*T8[6]) # lavender
    for P in stand(9, long_, .3, (.27, .33, .2), 5, 1.75, .5, .42):
        for t in np.linspace(0, 1, 42): p = P[-1] - A3([0, .5 * t, 0]) + rng.normal(size=3) * [.017, .008, .01]; ball(S, p, rnd(.015, .024), vary((.33, .22, .62), .2), .7, 4, 1.3)
    S.cell(*T8[7]); bell = lambda p, z: (S.tube(p + A3([(0, 0, 0), (0, -.03, .02), (0, -.09, .045), (0, -.125, .06)]) * z, A3([.012, .03, .036, .05]) * z, (.62, .24, .48), 9, .5)) # foxglove
    for P in stand(2, sage, .5, (.21, .32, .12), 5, 1.5, 1.1, .2):
        S.tube([P[-1], P[-1] + [0, .42, 0]], [.01, .005], STEM, 5); [bell(P[-1] + A3([s * .05 * (1 - t * .7), -.25 + t * .65, .03 + .03 * (s == 0)]), 1.25 - .8 * t) for t in np.linspace(0, 1, 9) for s in (-1, 0, 1)]
    S.paint()
def Bloom():
    """Heads of flowers in their own colors; the white ones are good to tint: 0-3 daisies and stars, 4-7 poppies and cups, 8-11 bells and spikes, 12-15 roses, umbels, buds, petals."""
    S = Sheet('Plants_Bloom'); W = (.78, .76, .72); G = (.24, .32, .12); D = (.30, .20, .08)
    def eye(z, r, c=D):
        for k in range(60): a, q = k * 2.4, r * math.sqrt(k / 60); ball(S, (q * math.cos(a), q * math.sin(a), z), r * .16, vary(c, .2), .9, 3)
    INK = [(.80, .78, .74), (.85, .42, .04), (.10, .20, .72), (.86, .62, .05), (.72, .035, .02), (.38, .12, .60), (.75, .08, .16), (.88, .60, .08), (.20, .13, .66), (.72, .15, .42), (.17, .22, .74), (.75, .22, .34), (.74, .13, .24), (.80, .80, .72), (.50, .30, .74), (.62, .05, .025)]
    def head(i):
        W = INK[i]
        if i == 0: petals(S, (0, 0, 0), 21, oval(.10, .6, .5), 1, W, 1, .1); eye(.1, .26, (.55, .42, .12))
        elif i == 1: petals(S, (0, 0, 0), 14, oval(.15, .6, .5), 1, W, 2, .15); eye(.15, .24, (.35, .14, .03))
        elif i == 2: petals(S, (0, 0, 0), 8, oval(.26, .55, .7), 1, W, 1, .15, vein=.35); eye(.12, .2, (.8, .6, .12))
        elif i == 3: petals(S, (0, 0, 0), 5, oval(.42, .5, .7), 1, W, 1, .2, vein=.3); eye(.12, .14, (.8, .6, .12))
        elif i in (4, 5): petals(S, (0, 0, 0), 4 + i % 2 * 2, oval(.52, .5, .5), 1, W, 2, .35, vein=.35); eye(.25, .2, (.12, .09, .08))
        elif i in (6, 7): # a cup from the side
            S.tube([(0, -.5, 0), (0, 0, 0)], .035, G, 6)
            for z, xs in ((-.1, (-.32, .32)), (.05, (0,)), (.1, (-.17, .17))):
                for x in xs: S.leaf(shape(oval(.36 if i == 6 else .22, .75, .8), 1, 12, 5, .3, -.1, 0, .3), (x * .35, 0, z), x * (.55 if i == 6 else 1.6), 1, .1, 0, vary(W, .08), .5)
        elif i in (8, 9): # a spike
            S.tube([(0, -.2, 0), (0, 1.6, 0)], [.03, .012], G, 6)
            for t in np.linspace(0, 1, 26):
                for s in (-1, 0, 1): r = .20 * (1 - t) ** .6 + .04; (petals(S, (s * r, t * 1.6, .1 * (s == 0)), 4, oval(.4, .6, .7), r * .85, W, 1, .4, vein=.3) if i == 8 else ball(S, (s * r * .8, t * 1.6, .1 * (s == 0)), r * .55, vary(W, .14), .6, 6, 1.4))
        elif i == 10: # bells on a bowed stalk
            P = curve([(0, -.6, 0), (0, .3, 0), (.2, .75, 0), (.55, .8, 0)], 6); S.tube(P, .022, G, 6)
            for j in (8, 11, 14, 18): p = A3(P[j]); S.tube(p + A3([(0, 0, 0), (.02, -.09, .02), (.03, -.24, .04), (.04, -.36, .05), (.04, -.42, .05)]), [.02, .10, .12, .14, .19], W, 12, .5)
        elif i == 11: # a bud
            S.tube([(0, -.5, 0), (0, 0, 0)], .05, G, 6); ball(S, (0, .3, 0), .27, W, .5, 10, 1.5); [S.leaf(shape(oval(.2, .6), 1, 10, 3, .3, -.1, 0), (0, -.02, .15 + .05 * (s == 0)), s * .4, .5, .25, 0, G) for s in (-1, 1, 0)]
        elif i == 12: # a rose
            for k, (n, z, pt) in enumerate(((7, 1, .1), (7, .82, .4), (6, .66, .7), (5, .5, 1.0), (4, .36, 1.25))): petals(S, (0, 0, .1 * k), n, oval(.42, .5, .5), z, A3(W) * (1 - .07 * k), 1, pt, vein=.2, curl=.45)
        elif i == 13: # an umbel
            for k in range(110): a, q = k * 2.4, math.sqrt(k / 110); petals(S, (q * math.cos(a), q * math.sin(a), .25 * (1 - q * q) + rnd(0, .05)), 5, oval(.42, .6, .7), .085, W, 1, .2)
        elif i == 14: # a round cloud of small ones
            for k in range(170): d = rdir(); d[2] = abs(d[2]); petals(S, d * rnd(.75, 1), 4, oval(.42, .6, .7), .15, vary(W, .1), 1, .3)
        else: S.leaf(shape(oval(.4, .65, .8), 1, 30, 10, .2, -.05, 0, .0), (0, 0, 0), 0, 1, 0, 0, W, .35); S.C[-1][:, :3] += np.clip(fbm(S.V[-1] * [38, 3, 1], 4, 6), 0, 1)[:, None] * A3((.35, .30, .03)) # the skin of a red fruit
    for i, c in enumerate(Q16): S.cell(*c); head(i); S.fit(.012, center=True)
    S.paint(dark=.45)
def Water():
    S = Sheet('Plants_Water', 1024); c = CELL['Water']; pad = lambda a: (1 + .012 * math.sin(a * 13)) * (1 if abs(abs(a) - math.pi) > .16 else .25 + .75 * (abs(abs(a) - math.pi) / .16) ** .6)
    for i in (0, 1): # pads from above, the notch below
        S.cell(*c[i]); v, f, q = palmate(pad, 160, 26, 17, 3.1, .35, .03); r = np.hypot(v[:, 0], v[:, 1]); k = np.clip((r - .8) / .2, 0, 1)[:, None] * (.35 + .65 * i); g = q * A3((.17, .30, .06)) * (1 - k) + q * A3((.33, .16, .07)) * k; g *= (1 + .25 * fbm(v * 4 + i * 9, 4, 8))[:, None]; S.add(v, f, g, .3); S.fit(.012, center=True)
    for i in (2, 3): # ribbons of seaweed
        S.cell(*c[i])
        for k in range(7 if i == 2 else 5):
            x = rnd(-1, 1); H = rnd(1.35, 1.95); n = 40; t = np.linspace(0, 1, n); X = x * .1 + x * .28 * t + .05 * np.sin(t * 9 + k); w = (.055 if i == 2 else .03) * np.sin(math.pi * np.clip(.1 + .9 * t, 0, 1) ** .7) ** .6 + .003; col = vary((.20, .19, .05) if i == 2 else (.13, .25, .07), .22); V = np.concatenate([np.stack([X + w * q * (1 + .22 * np.sin(t * 60 + q)), H * t, rnd(-.05, .05) + abs(q) * .02 * np.sin(t * 50 + k + q * 2)], 1) for q in (-1, -.4, 0, .4, 1)]); j = np.arange(n - 1); F = np.concatenate([np.stack([j + n * q, j + n * q + n, j + n * q + n + 1, j + n * q + 1], 1)[:, ::-1] for q in range(4)]); S.add(V, F, np.repeat([1.15, .9, 1.3, .9, 1.15], n)[:, None] * col * np.tile(.7 + .5 * t, 5)[:, None], .3)
            if i == 3:
                for j in range(4, 38, 2): a = (-1) ** (j // 2) * rnd(.5, .9); S.leaf(shape(oval(.09, .7), 1, 10, 2, .1, 0, 0), (X[j], H * t[j], 0), a, .26 * (1 - .5 * t[j]), .1, 0, col, .3)
    for i in (4, 5): S.cell(*c[i]); [petals(S, (0, 0, .06 * k), 9, oval(.2, .75, .8), 1 - .2 * k, (.80, .74, .76), 1, .25 + .3 * k, k * .35, vein=.2) for k in range(3 + i % 2)]; [ball(S, (.12 * math.cos(q * 2.4) * math.sqrt(q / 30), .12 * math.sin(q * 2.4) * math.sqrt(q / 30), .45), .03, (.8, .55, .1), .7, 4) for q in range(30)]; S.fit(.01, center=True)
    S.cell(*c[6]); S.leaf(shape(oval(.21, .75, .8), 1, 20, 7, .3, 0, 0, .25), (0, 0, 0), 0, 1, 0, 0, (.86, .62, .70)); S.cell(*c[7]); [ball(S, (rnd(-.5, .5), rnd(0, 1), 0), .05, vary((.2, .36, .08), .2), .3, 6) for _ in range(90)]
    S.paint()
def Cactus():
    S = Sheet('Plants_Cactus'); c = CELL['Cactus']; sp = lambda p, n, L, col=(.62, .52, .34): [S.tube([p, A3(p) + A3([math.cos(a), math.sin(a), .5]) * L * rnd(.6, 1)], [L * .035, L * .008], vary(col, .15), 4, .5) for a in rng.uniform(0, 6.3, n)]
    S.cell(*c[0]); x, y = np.meshgrid(np.linspace(0, 1, 90), np.linspace(0, 2, 180), indexing='ij'); v = np.stack([x, y, 0 * x], -1).reshape(-1, 3); f = 1 + .22 * fbm(np.stack([x * 5, y * 5, x * 0], -1).reshape(-1, 3), 5, 3) + .10 * noise(v * [60, 14, 1], 5); ridge = np.exp(-((v[:, 0] - .5) / .09) ** 2); q = f[:, None] * A3((.17, .27, .10)) * (1 - .3 * ridge[:, None]) + ridge[:, None] * A3((.10, .10, .04)); i, j = np.meshgrid(np.arange(89), np.arange(179), indexing='ij'); k = (i * 180 + j).ravel(); S.add(v, np.stack([k, k + 180, k + 181, k + 1], 1), q, .55) # skin of one rib
    for k in range(8): p = (.5, .125 + k * .25, .01); ball(S, p, .035, (.55, .48, .36), .95, 6); sp(p, 9, .13)
    S.fit(0, full=True, center=True)
    S.cell(*c[1]); v, f, q = palmate(lambda a: 1 - .12 * math.cos(a) ** 2 + .0 * a, 90, 26, 3, 9, 0, -.05); v[:, 1] = v[:, 1] * 1.12 + .95; f2 = 1 + .2 * fbm(v * 3, 5, 4); S.add(v, f, f2[:, None] * A3((.18, .29, .12)), .5) # a paddle
    for a in np.arange(-5, 6):
        for b in np.arange(-6, 7):
            p = A3([a * .2 + (b % 2) * .1, .95 + b * .17, .03])
            if math.hypot(p[0], (p[1] - .95) / 1.1) < .9: ball(S, p, .022, (.6, .5, .34), .9, 5); sp(p, 5, .09)
    for i in (2, 3): S.cell(*c[i]); sp((0, 0, 0), 16 + 8 * i, 1.); S.fit(.01, center=True)
    S.cell(*c[4]); [petals(S, (0, 0, .08 * k), 11, oval(.17, .7, .7), 1 - .17 * k, [(.75, .20, .38), (.80, .30, .42), (.85, .5, .45)][k], 1, .3 + .3 * k, vein=.2) for k in range(3)]; ball(S, (0, 0, .4), .12, (.8, .65, .2), .8, 8); S.fit(.01, center=True)
    S.cell(*c[5]); S.leaf(shape(lambda t: .16 * (1 - t) ** .6 + .004, 1, 30, 6, .5, .1, 0, .12, tip=.8), (0, 0, 0), 0, 1, 0, 0, (.22, .32, .20), .45)
    S.paint(step=4)

def Mushroom():
    """No holes: 0 red cap with warts and 1 pale streaked cap (from above), 2 gills (from below), 3 stem."""
    n = 512; g = (np.arange(n) + .5) / n * 2 - 1; X, Y = np.meshgrid(g, g); R = np.hypot(X, Y); A = np.arctan2(Y, X); p = np.stack([X, Y, 0 * X], -1).reshape(-1, 3); N = lambda f, o=5, s=0: fbm(p * f, o, s).reshape(n, n); ring = lambda f, s: noise(np.stack([np.cos(A) * f, np.sin(A) * f, R * 1.5], -1).reshape(-1, 3), s).reshape(n, n); ring2 = ring(26, 3) + .5 * ring(55, 4); out = []
    wart = np.zeros((n, n)); r2 = np.random.RandomState(5)
    for k in range(70): a, q = k * 2.4, math.sqrt((k + .5) / 70); z = r2.uniform(.03, .075) * (1.1 - .45 * q); d = np.hypot(X - q * math.cos(a) - r2.normal() * .03, Y - q * math.sin(a) - r2.normal() * .03) * (1 + .35 * N(9, 3, k % 5)); wart = np.maximum(wart, smooth(z - d, 0, .02))
    rim = smooth(R, .8, 1.); cols = []; hs = []
    f = 1.0 * (1 + .22 * N(3) + .06 * ring2) * (1 - .25 * rim); cols.append(f[..., None] * (A3((.62, .06, .025)) + .20 * smooth(R, .55, 1.)[..., None] * A3((.5, .6, .1))) * (1 - wart[..., None]) + wart[..., None] * A3((.95, .92, .84)) * (.8 + .25 * N(20))[..., None]); hs.append(wart * .035 + .004 * N(20))
    f = .60 * (1 + .22 * N(4, 5, 7) + .16 * ring2 * smooth(R, .1, .7)) * (1 - .3 * rim) * (1 - .3 * smooth(.3 - R, 0, .3)); cols.append(f[..., None] * A3((1, .95, .88))); hs.append(.012 * ring2 * R + .008 * N(12))
    gl = np.abs(((A / math.tau * 72 + .25 * ring(6, 9)) % 1) * 2 - 1) * smooth(R, .12, .4) + (1 - smooth(R, .12, .4)) * .6; f = .16 + .52 * gl; cols.append(f[..., None] * A3((1, .88, .72)) * (1 + .15 * N(3, 4, 11))[..., None]); hs.append(.03 * gl)
    fi = fbm(np.stack([X * 14, Y * 1.6, 0 * X], -1).reshape(-1, 3), 5, 13).reshape(n, n); f = .55 * (1 + .38 * fi + .2 * N(3, 4, 14)); cols.append(f[..., None] * A3((1, .93, .80))); hs.append(.02 * fi)
    four = lambda q: np.concatenate([np.concatenate(q[:2], 1), np.concatenate(q[2:], 1)], 0); H = [h * n / 2 for h in hs]; nor = four([unit(np.stack([-np.gradient(h, axis=1), -np.gradient(h, axis=0), np.ones_like(h)], -1)) * .5 + .5 for h in H]); occ = four([np.clip(.75 + (h - h.mean()) / (h.std() + 1e-6) * .12, .3, 1)[..., None] for h in hs]); library('Plants_Mushroom', four(cols), None, nor, occ, np.full((2 * n, 2 * n, 1), .55), double=False)
    f = os.path.join(ASSETS, 'Materials', 'Plants_Mushroom', 'material.json')

# ---------------------------------------------------------------- winter
def winter(paint, keep=(), heaps=0., few=False, rime=0.):
    """The same sheet for a country under snow, as Plants_<Name>Winter: every leaf and flower in its place, but dry and brown, and with snow on
    whatever looks up. So the models stay as they are and only change their picture (ModelLibrary::frost). A color for all of it could not do
    that: whatever makes green leaves white makes lavender glow. keep: cells that stay as they are, such as red berries; heaps: snow inside of
    the outline too, for flowers that are seen from above; few: little of it, and on the heads, for what is thin and close; rime: how white the stalks
    themselves are, instead of snow that lies on them."""
    global Sheet; plain = Sheet; own = np.random.RandomState(7); SNOW = A3((.80, .84, .90))
    class Frozen(plain):
        def __init__(s, name, size=1024): super().__init__(name + 'Winter', size); s.at = -1; s.white = False
        def add(s, v, f, c, rough=.7):
            c = A3(c)
            if not s.white and s.at not in keep: # what was light is straw, what was green or purple is brown
                l = np.minimum((c * [.3, .55, .15]).sum(-1, keepdims=True) * 1.05 + .03, .50); c = lerp(lerp(l * A3((1.22, 1.0, .74)), c, .06), SNOW * .75, rime)
            super().add(v, f, c, rough)
        def cell(s, *box): super().cell(*box); s.at += 1
        def fit(s, *a, **k):
            if s.start < len(s.V) and s.at not in keep and not rime: s.snow()
            super().fit(*a, **k)
        def snow(s):
            v = np.concatenate(s.V[s.start:]); v = v if heaps else v[v[:, 1] >= 0]; lo, hi = v.min(0), v.max(0); n = 24 if heaps else 40; d = (hi - lo)[:2].max() / n; q = ((v[:, :2] - lo[:2]) / d).astype(int); g = np.zeros((n + 3, n + 3), bool); g[q[:, 0], q[:, 1]] = True
            deep = np.full((n + 3, n + 3), -9.); np.maximum.at(deep, (q[:, 0], q[:, 1]), v[:, 2]); s.white = True
            for i, j in np.argwhere(g):
                edge = not g[i, j + 1]; lies = noise(np.array([[i * .23, j * .23, s.at * 3.]]), 3)[0]
                if j < n * .08 or few and (j < n * .5 or lies < .1) or not (edge and lies > -.3 or heaps and lies > .5 - heaps * j / n): continue
                here = v[(q[:, 0] == i) & (q[:, 1] == j)]; top = here[np.argmax(here[:, 1])]; r = d * own.uniform(.75, 1.25) * (.7 if few else 1); x, y = np.clip(top[:2] + [0, -r * .15], lo[:2] + r, hi[:2] - r * .6) # it sits on the highest point of what is there
                ball(s, (x, y, deep[i, j] + r * .5), r, SNOW * own.uniform(.94, 1.04), .6, 6, .6)
            s.white = False
    Sheet = Frozen
    try: paint()
    finally: Sheet = plain
def HerbWinter(): winter(Herb)
def HeathWinter(): winter(Heath)
def ReedWinter(): winter(Reed, few=True)
def GrainWinter(): winter(Grain, few=True)
def GrassWinter(): winter(Grass, rime=.6)
def FrondWinter(): winter(Frond)
def BloomWinter(): winter(Bloom, keep=(15,), heaps=.9)

def TreesFarWinter():
    """All trees in the distance (Trees.py paints them) with snow on their leaves: one color for greens, pink blossoms and bark made lilac of the last two."""
    import shutil; to = os.path.join(ASSETS, 'Materials', 'Plants_TreesFarWinter'); of = os.path.join(ASSETS, 'Materials', 'Plants_TreesFar'); os.makedirs(to, exist_ok=True)
    i = bpy.data.images.load(os.path.join(of, 'Color.png')); i.colorspace_settings.name = 'Non-Color'; i.alpha_mode = 'CHANNEL_PACKED'; w, h = i.size; p = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(p); p = p.reshape(h, w, 4); a = p[..., 3:]; q = p[..., :3]; c = np.where(q <= .04045, q / 12.92, ((q + .055) / 1.055) ** 2.4)
    def wide(x, n=40): # the mean of what is around
        for k in (0, 1): s = np.cumsum(np.concatenate([np.zeros_like(np.take(x, [0], k)), x], k), k); m = x.shape[k]; j = np.arange(m); hi, lo = np.minimum(j + n, m), np.maximum(j - n, 0); x = np.take(s, hi, k) - np.take(s, lo, k)
        return x
    l = (c * [.3, .6, .1]).sum(-1, keepdims=True); shade = np.clip(l / np.maximum(wide(l * a) / np.maximum(wide(a), 1e-3), 1e-3), .45, 1.35); r, g = c[..., :1], c[..., 1:2]
    wood = np.clip((r / np.maximum(g, 1e-4) - 1.02) / .12, 0, 1) * np.clip((.22 - l) / .08, 0, 1); white = A3((.60, .64, .70)) * shade; c = c * (1 - .85 * (1 - .65 * wood)) + white * .85 * (1 - .65 * wood)
    png(os.path.join(to, 'Color.png'), np.concatenate([np.round(srgb(c) * 255 / 6) * 6, a * 255], 2)[::-1].clip(0, 255).astype(np.uint8))
    for f in ('Normal.jpg', 'ORM.jpg', 'material.json'): shutil.copyfile(os.path.join(of, f), os.path.join(to, f))
    print('## Plants_TreesFarWinter')

if __name__ == '__main__':
    skip = ('line', 'twig', 'needles', 'spray', 'tufts', 'blades', 'wander', 'along', 'cedar_spray', 'boughs', 'young', 'ball', 'petals', 'saw', 'palmr', 'oakhalf'); todo = ARGS or [k for k in list(CELL) + ['Mushroom', 'HerbWinter', 'HeathWinter', 'ReedWinter', 'GrainWinter', 'GrassWinter', 'FrondWinter', 'BloomWinter', 'TreesFarWinter']]
    for i, k in enumerate(todo): reset(seed=11 + sum(map(ord, k.replace('Winter', '')))); globals()[k]() # (in winter the same leaves)
