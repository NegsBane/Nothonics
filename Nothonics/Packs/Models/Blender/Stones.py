"""Stone as nature leaves it: Stone, Pebbles, Rubble, Stalagmite, Stalactite, CaveColumn, Cliff, FloatingRock.  bash bl.sh Stones.py Cliff Stone_2"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from RockTools import *

def single(n):
    m = ('RockGranite', 'RockDark', 'RockCliff', 'RockGranite', 'RockSandstone')[n - 1]; size = ((.42, .36, .27), (.38, .30, .36), (.50, .40, .15), (.46, .40, .30), (.36, .3, .2))[n - 1]
    o = boulders(size, 200 + n, .03, soft=(.12, .01, .012, .03, .06)[n - 1], cuts=(5, 18, 14, 10, 7)[n - 1], lo=(.86, .6, .68, .7, .8)[n - 1], big=(.03, .1, .06, .09, .05)[n - 1], small=(.015, .05, .04, .04, .02)[n - 1]); fit(o, size, .03)
    if n == 3: ledges(o, 4, .02, 34, (.1, 0, 1), .3)
    p = [coat(o, moss(4, .62, 7.), 'Moss', .012, 260, .015, rough=lambda c: .6 * fbm(c * 60, 3, 2))] if n == 4 else []; x = finish(o, m, 420)
    if n == 5: p += [stone((.17, .14, .11), (.24, -.12, 0), m=m), stone((.09, .08, .06), (.12, -.2, 0), m=m)]
    if n == 2: p += [stone((.13, .1, .07), (-.22, -.1, 0), m=m)]
    save(f'Rocks/Stone_{n}', [x] + p, name='Stone', reach=.25, floor=.45)
def pebbles(n):
    p = []; count = (24, 17, 30)[n - 1]; m = (('RockGranite', 'RockDark', 'StonePale'), ('RockCliff', 'RockGranite'), ('RockSandstone', 'StonePale', 'RockGranite'))[n - 1]; spots = []
    for i in range(count):
        s = rnd(.05, .12) * (1.7 if i < 3 else 1)
        for _ in range(60):
            a = rnd(0, math.tau); r = .72 * rnd(0, 1) ** (.8, 1.1, .6)[n - 1]; x, y = r * math.cos(a), r * math.sin(a) * .9
            if all(math.hypot(x - q[0], y - q[1]) > (s + q[2]) * .48 for q in spots): break
        spots.append((x, y, s)); p.append(stone((s, s * rnd(.65, .95), s * (rnd(.3, .5) if n == 2 else rnd(.45, .8))), (x, y, 0), m=pick(*m), tris=44, sink=.16))
    save(f'Rocks/Pebbles_{n}', p, name='Pebbles', reach=.12, rays=24, floor=.45)
_cuts = {}
def ashlar(size, at, turn, m, k=None, tris=130):
    """A dressed block that broke when it fell."""
    k = rng.randint(5) if k is None else k
    if k not in _cuts or _cuts[k].name not in bpy.data.objects:
        b = board((1, .62, .5), mat=m, wear=.02, bevel=.02); q = np.random.RandomState(k); c = co(b)
        if k: s = ball((.6, .6, .6), (.55 * q.choice([-1, 1]), .34 * q.choice([-1, 1]), .3), sub=3); cut(b, place(s, turn=(0, 0, 0)))
        weather(b, .022, 1.2, tris, m, k, size=.6); b.hide_render = True; _cuts[k] = b
    o = copy(_cuts[k], at, turn, (size[0], size[1] / .62, size[2] / .5)); o.hide_render = False; paint(o, m); box_uv(o); return o
def rubble(n):
    p = []; q = lambda s=.85: (rnd(-1, 1) * s, rnd(-1, 1) * s * .88)
    if n == 1:  # dressed blocks
        for s, a, t in (((.52, .34, .27), (-.45, .28, .1), (4, 14, 20)), ((.48, .32, .25), (.42, -.25, .1), (-16, 5, 70)), ((.44, .3, .24), (.12, .42, .1), (8, -8, -35)), ((.4, .28, .22), (-.1, -.12, .24), (12, 24, 105)), ((.36, .27, .2), (-.62, -.42, .06), (0, 9, -20)), ((.3, .24, .2), (.72, .4, .07), (20, 0, 45))): p.append(ashlar(s, a, t, 'StoneRough'))
        for i in range(24): x, y = q(); s = rnd(.07, .2); p.append(stone(s, (x, y, 0), m='StoneRough', tris=44))
    if n == 2:  # field stones and earth
        o = ball((.85, .72, .2), (0, 0, -.06), sub=5); c = co(o); put(o, c * (1 + .25 * fbm(c * 3, 4, 3)[:, None])); p.append(finish(o, 'Soil', 420))
        for i in range(44): x, y = q(.8); k = .5 if i < 10 else 1; x, y = x * k, y * k; r = math.hypot(x, y); s = rnd(.2, .4) if i < 16 else rnd(.07, .18); p.append(stone(s, (x, y, max(0, .15 * (1 - r)) ), m=pick('RockGranite', 'RockCliff', 'RockGranite'), tris=70 if i < 16 else 44))
    if n == 3:  # bricks, some still held together by mortar
        def bricks(at, turn, rows, cols):
            g = []
            for r in range(rows):
                for k in range(cols - r % 2): g.append(board((.235, .112, .062), ((k + r % 2 / 2 - cols / 2 + .5) * .25, 0, r * .075), (rnd(-1, 1), 0, rnd(-2, 2)), 'Brick', bevel=.008, wear=.004, cuts=0))
            g.append(board((cols * .25 - .06, .09, rows * .075 - .02), (0, 0, rows * .0375 - .04), mat='PlasterOld', cuts=2, wear=.01)); return [place(o, at, turn) for o in g]
        p += bricks((-.38, .2, .1), (74, 6, 24), 5, 3) + bricks((.45, -.18, .06), (12, -8, -50), 3, 2)
        for i in range(26): x, y = q(); p.append(board((.235 * pick(1, 1, .55), .112, .062), (x, y, .03 + (.05 if i % 4 == 0 else 0)), (rnd(-22, 22) * (i % 3 == 0), rnd(-25, 25) * (i % 4 == 0), rnd(0, 180)), 'Brick', bevel=.008, wear=.005, cuts=0))
        for i in range(16): x, y = q(); p.append(stone(rnd(.05, .11), (x, y, 0), m=pick('Brick', 'PlasterOld'), tris=44))
    if n == 4:  # a piece of the wall that lies in one, overgrown
        w = [board((.36, .3, .2), (x * .38 + (z % 2) * .19 - .5, 0, z * .21), (rnd(-2, 2), rnd(-2, 2), 0), 'StoneBlocks', wear=.02, bevel=.02) for z in range(3) for x in range(3 - z % 2)]; w = [place(weather(o, .02, 1.1, 150, 'StoneRough', i, size=.6, keep=True), (-.25, .1, .16), (78, 4, 16)) for i, o in enumerate(w)]; p += [coat(o, moss(3, .75, 3.), 'Moss', .02, 90, .02, rough=tuft) for o in w] + [finish(o, 'StoneRough', 150) for o in w]
        for s, a, t in (((.46, .32, .25), (.55, -.4, .09), (6, 12, 40)), ((.4, .3, .22), (.62, .25, .08), (-10, 4, 100))): p.append(ashlar(s, a, t, 'StoneRough'))
        for i in range(20): x, y = q(); p.append(stone(rnd(.07, .18), (x, y, 0), m='StoneRough', tris=44))
        p += [grass((x, y, 0), 9, .2) for x, y in ((-.8, -.3), (.2, -.65), (.85, 0))]; grass_material()
    for o in _cuts.values():
        try: bpy.data.objects.remove(o)
        except ReferenceError: pass
    _cuts.clear(); save(f'Rocks/Rubble_{n}', p, name='Rubble', reach=.3, rays=24)

def drip(points, seed, dense=.02, rings=13, wrap=1.):
    """Lime that water left behind: points are (x, y, z, radius) of balls strung together; one closed body with rings and runs."""
    p = []
    for line in points:
        P = curve([q[:3] for q in line], 7); R = np.interp(np.linspace(0, len(line) - 1, len(P)), range(len(line)), [q[3] for q in line]); p.append(tube(P, list(R), 14, 'StonePale'))
        for i in (0, -1): p.append(ball(float(R[i]), P[i], sub=3))
    o = join(p); remesh(o, dense); c, n = co(o), nrm(o); a = np.arctan2(c[:, 1], c[:, 0]); side = np.sqrt(np.clip(1 - n[:, 2] ** 2, 0, 1)); runs = np.abs(noise(np.stack([np.cos(a) * 2.6, np.sin(a) * 2.6, c[:, 2] * .5 + seed], 1), 5)); ring = (c[:, 2] * rings * .8 + 1.8 * fbm(c * 1.6 + seed, 3, 7)) % 1
    put(o, c + n * (side * (.02 * (np.sin(ring * math.pi) ** .6 - .5) * smooth(fbm(c * 2.1 + seed, 3, 27), -.35, .3) - .045 * (1 - runs) ** 4) * wrap + .05 * wrap * fbm(c * [3.2, 3.2, 1.6] + seed, 4, 8) + .008 * fbm(c * 11, 3, 9))[:, None]); return o
def stalagmite(n):
    L = [[[(0, 0, 0, .25), (.02, .01, .35, .2), (0, .02, .8, .13), (.02, 0, 1.3, .08), (.02, 0, 1.78, .02)], [(.2, -.1, 0, .11), (.21, -.11, .3, .07), (.21, -.11, .55, .015)]],
         [[(-.06, 0, 0, .22), (-.07, 0, .7, .15), (-.06, .02, 1.25, .12), (-.06, .02, 1.6, .09)], [(.16, -.04, 0, .15), (.17, -.05, .5, .1), (.17, -.05, .95, .05)], [(.02, -.2, 0, .11), (.02, -.21, .38, .05)]],
         [[(0, 0, 0, .27), (0, 0, .28, .23), (0, 0, .3, .13), (.01, 0, .68, .15), (.01, 0, .72, .09), (.02, 0, 1.1, .11), (.02, 0, 1.15, .06), (.02, 0, 1.7, .025)]],
         [[(-.1, .05, 0, .2), (-.02, .03, .5, .14), (.08, 0, 1.0, .09), (.13, 0, 1.5, .05), (.13, 0, 1.78, .012)], [(.18, .08, 0, .12), (.2, .1, .4, .06), (.2, .1, .72, .012)], [(-.2, -.12, 0, .1), (-.22, -.13, .3, .05), (-.22, -.13, .5, .012)], [(.08, -.2, 0, .09), (.09, -.21, .22, .03)]]][n - 1]
    o = drip(L, n * 5., .016); base = ball((.33, .31, .07), (0, 0, 0), sub=5); c = co(base); put(base, c * (1 + .2 * fbm(c * 5 + n, 3, 2)[:, None])); save(f'Rocks/Stalagmite_{n}', [finish(o, 'StonePale', 1700, 75), finish(base, 'RockCliff', 200)], name='Stalagmite', reach=.4)
def stalactite(n):
    L = [[[(0, 0, 0, .25), (0, .01, -.4, .17), (.01, 0, -.95, .1), (.0, 0, -1.75, .015)], [(-.17, .06, 0, .12), (-.18, .07, -.4, .06), (-.18, .07, -.8, .012)]],
         [[(.1 * i - .22, .05 * math.sin(i * 1.7), 0, .11), (.1 * i - .22, .05 * math.sin(i * 1.7), -(.5, .9, 1.7, 1.15, .6)[i] * .6, .055), (.1 * i - .22, .05 * math.sin(i * 1.7), -(.5, .9, 1.7, 1.15, .6)[i], .012)] for i in range(5)],
         [[(0, 0, 0, .28), (0, 0, -.3, .24), (0, 0, -.62, .19), (0, 0, -.68, .1), (.01, 0, -1.2, .07), (.01, 0, -1.6, .015)], [(.14, .1, -.4, .07), (.15, .11, -1.0, .014)], [(-.15, .05, -.4, .08), (-.16, .05, -1.2, .012)], [(.0, -.16, -.4, .07), (.0, -.18, -.95, .012)]],
         [[(.05, 0, 0, .2), (.04, 0, -.5, .11), (.03, 0, -1.1, .05), (.03, 0, -1.4, .01)], [(-.15, -.08, 0, .13), (-.15, -.08, -.55, .06), (-.15, -.08, -.98, .01)], [(.2, .13, 0, .1), (.2, .13, -.35, .05), (.2, .13, -.62, .01)], [(-.05, .17, 0, .09), (-.05, .17, -.4, .012)]]][n - 1]
    w = lambda q: q[3] * 1.12 if q[2] == 0 else q[3]
    L = [[(*q[:3], w(q)) for q in l] for l in L]; o = drip(L, n * 7. + 2, .016); c = co(o); k = smooth(c[:, 2], -.34, .02); c[:, :2] *= (1 + .35 * k ** 2)[:, None]; c[:, 2] = np.minimum(c[:, 2], .04 + .1 * (c[:, 2] - .04) * (c[:, 2] > .04)); put(o, c); save(f'Rocks/Stalactite_{n}', [finish(o, 'StonePale', 1800, 75)], name='Stalactite', reach=.4, ground=False)
def cavecolumn(n):
    if n == 1: L = [[(0, 0, 0, .48), (0, 0, .5, .3), (.02, 0, 1.3, .17), (.02, 0, 1.75, .19), (0, 0, 2.4, .32), (0, 0, 3, .5)]]
    if n == 2: L = [[(.2 * math.cos(a), .2 * math.sin(a), 0, .26), (.15 * math.cos(a + .3), .15 * math.sin(a + .3), 1.0, .15), (.13 * math.cos(a + .6), .13 * math.sin(a + .6), 1.9, .14), (.24 * math.cos(a + .8), .24 * math.sin(a + .8), 3, .26)] for a in (0, 1.3, 2.5, 3.8, 5.1)]
    if n == 3: L = [[(-.05, 0, 0, .55), (-.05, 0, .35, .5), (-.04, 0, .4, .34), (-.03, 0, 1.0, .36), (-.03, 0, 1.05, .24), (0, 0, 1.9, .2), (0, 0, 2.5, .26), (0, 0, 3, .42)], [(.36, -.1, 0, .2), (.38, -.12, .5, .1), (.38, -.12, .9, .02)], [(.3, .1, 3, .16), (.33, .1, 2.4, .08), (.33, .1, 1.8, .015)], [(-.32, -.16, 3, .15), (-.34, -.17, 2.5, .07), (-.34, -.17, 2.1, .015)]]
    o = drip(L, n * 3., .026, 8, 1.7); c = co(o); c[:, 2] = np.clip(c[:, 2], -.08, 3.05); put(o, c); save(f'Rocks/CaveColumn_{n}', [finish(o, 'StonePale', 3400, 75)], name='CaveColumn', reach=.7)

# of each cliff: masses of rock from left to right (where one ends, how far it stands out, how high it is, its steps: height and how much more stands out below it),
# clefts (where, half width, depth, lean, from which height)
CLIFFS = {1: ([(-.95, .30, .12, [(1.5, .35), (3.3, -.40)]), (.75, -.42, -.55, [(1.0, .55), (2.7, .30)]), (9, .38, .28, [(2.1, -.45), (3.7, .40)])], [(-.95, .30, .85, .10, .3), (1.55, .16, .45, -.12, 1.6)]),
          2: ([(-.35, -.25, -.35, [(1.3, .70), (2.9, .45)]), (1.25, .20, .30, [(1.9, .50), (3.4, -.50)]), (9, -.30, -.10, [(1.0, .45), (3.0, .50)])], [(1.25, .24, .75, -.08, .9), (-1.3, .15, .5, .14, 1.4)]),
          3: ([(-1.2, -.20, -.15, [(2.4, .55)]), (1.15, .42, .32, [(2.45, -.95), (3.75, .35)]), (9, -.32, -.60, [(1.4, .50), (2.9, .35)])], [(-1.2, .26, .8, -.10, .0), (.35, .13, .45, .16, 2.2)])}
def cliff(n):
    """Great masses of rock with steps, overhangs and clefts between them. Both ends have the same line in all versions, so that any two fit together."""
    nx, ns = 300, 340; X, S = np.meshgrid(np.linspace(-3.04, 3.04, nx), np.linspace(0, 1, ns)); s = S.ravel(); x = X.ravel(); t = np.clip(s / .8, 0, 1); u = np.clip((s - .8) / .2, 0, 1); h = 5.18 * t - .28; o0 = 0 * x
    e = smooth(np.abs(x), 2.0, 2.98); q = np.stack([x, o0, h], 1); w = q + .22 * np.stack([fbm(q * .8 + i * 9 + n, 3, 20 + i) for i in range(3)], 1); masses, clefts = CLIFFS[n]
    d = o0.copy(); top = o0.copy(); left = -9.; a = w[:, 0] + .05 * (h - 2)
    for right, out_, high, steps in masses:
        here = smooth(a, left - .06, left + .06) * (1 - smooth(a, right - .06, right + .06)); v = out_ + o0
        for z, more in steps: l = w[:, 2] - z + .16 * (a - left if left > -9 else a - right) * (1 if more > 0 else -1); v = v + more * (1 - smooth(l, -.07, .07))
        d += here * v; top += here * high; left = right
    d += .75 * (chips(w * [.6, .6, .42] + n * 7, 41, 90.) - .27) + .1 * (chips(w * 1.35 + n, 60, 90.) - .27)
    for at_, half, deep, lean, low in clefts: g = np.clip(1 - np.abs(w[:, 0] - at_ - lean * (h - 2)) / half, 0, 1) * smooth(h, low, low + .9); d -= deep * g; top -= .55 * g
    top += .45 * (chips(np.stack([x * 1.25 + n * 5, o0, o0], 1), 77, 90.) - .27); same = np.stack([o0, o0, h], 1)
    line = np.interp(h, [0, 1.2, 1.35, 2.6, 2.75, 3.9, 4.05, 4.9], [.32, .26, .02, .06, .24, .16, -.12, -.06]) + .3 * (chips(same * .9, 43, 90.) - .27)
    d = np.clip(d, -1., .8) * (1 - e) + line * e; y = np.minimum(np.interp(t, [0, .4, 1], [-.75, -.55, -.12]) - d, .72); z = -.4 + (5.18 + top * (1 - e)) * t
    r = np.sin(np.pi * u) * (.1 + (1 - e) * .12 * fbm(np.stack([x, 2 * u, o0], 1) * 1.3 + n, 3, 6)); o = new('Cliff', np.stack([x, y * (1 - u) + 1.0 * u, z * (1 - u) + 5. * u + r], 1), (lambda I: np.stack([I[:-1, :-1], I[:-1, 1:], I[1:, 1:], I[1:, :-1]], -1).reshape(-1, 4).tolist())(np.arange(nx * ns).reshape(ns, nx)))
    k = smoothed(o, 3)[0]; put(o, co(o) * e[:, None] + k * (1 - e[:, None])) if np.all(np.isfinite(k)) else None
    g = coat(o, lambda c, m: smooth(m[:, 2] + .35 * fbm(c * 1.6 + n, 4, 17) + .25 * smooth(c[:, 2], 4.0, 4.7), .86, 1.), grass_material(), .035, 1300, .05, rough=tuft, uv=1.)
    c = co(g); m = nrm(g); top = [i for i in range(len(c)) if m[i, 2] > .8]; p = [grass(c[pick(*top)], 6, rnd(.16, .34), .08) for _ in range(34)] if top else []
    p += [stone(rnd(.25, .6), (rnd(-1.9, 1.9), rnd(-1.75, -1.35), 0), m='RockGranite', tris=70) for _ in range(5)]
    save(f'Rocks/Cliff_{n}', [finish(o, 'RockGranite', 4900, 36, 2.6), g] + p, name='Cliff', reach=1.2, rays=32, floor=.3)
def floating(n):
    o = ball(1, sub=8); c = co(o); a = np.arctan2(c[:, 1], c[:, 0]); r = np.hypot(c[:, 0], c[:, 1]); rim = 2.45 * (1 + .12 * noise(np.stack([np.cos(a) * 1.4 + n * 3, np.sin(a) * 1.4, 0 * a], 1), 3) + .05 * noise(np.stack([np.cos(a) * 4 + n, np.sin(a) * 4, 0 * a], 1), 4)); t = np.clip(-c[:, 2], 0, 1); up = c[:, 2] > 0
    long = (2.9, 2.2, 3.6)[n - 1]; prof = np.interp(t, [0, .12, .35, .6, .85, 1], [(1, 1.0, .82, .55, .28, 0), (1, 1.02, .9, .72, .42, 0), (1, .98, .7, .42, .2, 0)][n - 1]); rr = np.where(up, r, prof); P = np.stack([np.cos(a) * rr * rim, np.sin(a) * rr * rim * .86, np.where(up, 0 * t, -t * long)], 1); P[:, 0] += .35 * t ** 2 * (1, -1.4, .5)[n - 1]; put(o, P); remesh(o, .045)
    c, m = co(o), nrm(o); under = smooth(-c[:, 2], .12, .7); w = c + .2 * np.stack([fbm(c * 1.1 + k * 9, 3, 20 + k) for k in range(3)], 1); spike = chips(w * [1.5, 1.5, .55] + n, 45); put(o, c + m * (under * (.75 * spike + .2 * chips(w * 2.4 + n, 60) + .06 * chips(w * 5, 70) - .2))[:, None]); c = co(o); c[:, 2] += (1 - under) * (.12 * fbm(np.stack([c[:, 0], c[:, 1], 0 * c[:, 0]], 1) * .9 + n, 3, 6)) - under * .7 * np.maximum(0, spike) * smooth(-c[:, 2], .5, 1.6); put(o, c)
    if n == 3: remesh(o, .045)
    g = coat(o, lambda c, m: smooth(c[:, 2] + .16 * fbm(c * [2.2, 2.2, .4], 4, 12) + .1 * noise(c * [7, 7, 1], 13), -.5, -.4) * smooth(m[:, 2], -.75, -.3), grass_material(), .045, 2400, .06, rough=lambda c: .9 * fbm(c * 7, 3, 22)); p = [g]; c = co(g); m = nrm(g); top = [i for i in range(len(c)) if m[i, 2] > .8]; p += [grass(c[pick(*top)], 6, rnd(.15, .34), .09) for _ in range(40)]
    for i in range((9, 6, 12)[n - 1]):  # roots that hang in the air
        a = rnd(0, math.tau); r = rnd(1.5, 2.0); x, y = r * math.cos(a), r * math.sin(a) * .86; l = rnd(.6, 1.5); p.append(tube(curve([(x, y, -.25), (x * 1.08, y * 1.08, -.25 - l * .35), (x * 1.0 + rnd(-.2, .2), y * 1.02 + rnd(-.2, .2), -.25 - l * .7), (x + rnd(-.25, .25), y + rnd(-.25, .25), -.25 - l)], 3), [.035 * (1 - j / 10) + .004 for j in range(10)], 5, 'BarkDead'))
    for i in range(3): a = rnd(0, 6.28); r = rnd(.5, 1.6); p.append(stone(rnd(.3, .6), (r * math.cos(a), r * math.sin(a) * .8, .03), m='RockCliff', tris=200, sink=.2))
    if n != 2:
        for i in range(4): a = rnd(0, 6.28); r = rnd(.6, 1.3); s = rnd(.15, .4); q = stone((s, s * .8, s * 1.3), (r * math.cos(a), r * math.sin(a), -long - rnd(-.4, .35)), m='RockCliff', tris=90); p.append(q)
    save(f'Rocks/FloatingRock_{n}', [finish(o, 'RockCliff', 4200, 42, 2.)] + p, name='FloatingRock', reach=1., rays=32, ground=False, floor=.3)

run({'Stone': (single, 5), 'Pebbles': (pebbles, 3), 'Rubble': (rubble, 4), 'Stalagmite': (stalagmite, 4), 'Stalactite': (stalactite, 4), 'CaveColumn': (cavecolumn, 3), 'Cliff': (cliff, 3), 'FloatingRock': (floating, 3)})
