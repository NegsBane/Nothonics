"""What the miners look for: Crystal, GlowCrystal, OreIron, OreGold, OreCopper, OreSilver, OreGem.  bash bl.sh Crystals.py Crystal_1"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from RockTools import *

def cluster(at, list_, m, small=8, spread=.3, s=.35):
    """Crystals that grow out of one place. list_: (radius, height, tilt, direction)."""
    p = [lean(crystal(r, h, m=m), (at[0] + .12 * tilt / 40 * math.cos(math.radians(w)), at[1] + .12 * tilt / 40 * math.sin(math.radians(w)), at[2]), tilt, w) for r, h, tilt, w in list_]
    for i in range(small): w = rnd(0, 360); d = rnd(.5, 1.) * spread; h = rnd(.4, 1.) * s; p.append(lean(crystal(h * rnd(.16, .24), h, m=m, bevel=0), (at[0] + d * math.cos(math.radians(w)), at[1] + d * math.sin(math.radians(w)), at[2] - .02), rnd(15, 55), w))
    return p
def bed(size, seed, m, tris=900, hollow=None):
    o = boulders(size, seed, .025, cuts=10, big=.09, small=.06, foot=.25)
    if hollow: c = co(o); d = np.hypot(c[:, 0] - hollow[0], c[:, 1] - hollow[1]); c[:, 2] -= hollow[3] * np.exp(-(d / hollow[2]) ** 2) * smooth(c[:, 2], 0, size[2] * .5); put(o, c)
    return finish(o, m, tris)
def crystals(n):
    m = 'CrystalClear@main'
    if n == 1: p = [bed((1.55, 1.2, .5), 301, 'RockDark')] + cluster((0, 0, .2), [(.24, 2.02, 4, 60), (.17, 1.45, 24, 10), (.18, 1.35, 22, 190), (.13, 1.05, 34, 270), (.13, 1.1, 30, 110), (.1, .8, 48, 330), (.1, .75, 46, 215)], m, 14, .48)
    if n == 2: p = [bed((1.8, 1.25, .62), 302, 'RockGranite')] + cluster((-.38, .1, .3), [(.22, 1.8, 14, 200), (.15, 1.2, 34, 160), (.12, .8, 36, 250)], m, 7, .3) + cluster((.45, -.08, .28), [(.18, 1.4, 20, 0), (.14, 1.0, 40, 330), (.11, .8, 32, 80), (.1, .7, 26, 240)], m, 8, .3)
    if n == 3:  # a round stone that broke open
        o = boulders((1.8, 1.25, 1.4), 303, .025, soft=.05, cuts=6, lo=.86, big=.05, small=.04, foot=.05); c = co(o); d = ((c[:, 0] / .66) ** 2 + ((c[:, 2] - .86) / .5) ** 2) ** .5; c[:, 1] += .75 * smooth(-d, -1.05, -.35) * smooth(-c[:, 1], -.1, .3); put(o, c); remesh(o, .025); p = [finish(o, 'RockDark', 1700)]
        for i in range(34):
            a = rnd(0, 6.28); r = rnd(.1, 1.) ** .6; x, z = .56 * r * math.cos(a), .86 + .43 * r * math.sin(a); y = .13 - .42 * r ** 3; h = rnd(.28, .5) * (1.15 - .4 * r); q = crystal(h * rnd(.17, .25), h * 1.25, m=m, bevel=.05 if h > .35 else 0); v = Vector((-x * .75, -.55, (.86 - z) * .75 + .05)).normalized(); q.data.transform(Matrix.Translation((x, y + .05, z)) @ Vector((0, 0, 1)).rotation_difference(v).to_matrix().to_4x4()); p.append(q)
        p += cluster((.62, -.34, .0), [(.11, .62, 28, 300), (.08, .42, 40, 20)], m, 3, .12, .25) + cluster((-.1, .2, 1.05), [(.17, 1.1, 10, 100), (.13, .8, 32, 190), (.12, .75, 30, 20)], m, 4, .2, .3)
    if n == 4:  # one great one, and one that fell
        p = [bed((1.45, 1.2, .45), 304, 'RockCliff')] + cluster((.12, .12, .15), [(.33, 2.0, 9, 20), (.15, .95, 30, 330), (.13, .8, 34, 60), (.12, .9, 26, 120)], m, 9, .5); f = crystal(.2, 1.35, m=m); place(f, (-.1, -.42, .3), (0, -82, 14)); p.append(f); p += [stone((.3, .24, .18), (-.72, .12, 0), m='RockCliff'), stone((.2, .2, .14), (.75, -.42, 0), m='RockCliff')]
        for i in range(5): p.append(crystal(rnd(.03, .05), rnd(.14, .24), (rnd(-.85, .8), rnd(-.62, -.5), .03), (rnd(75, 95), 0, rnd(0, 360)), m, bevel=0))
    save(f'Rocks/Crystal_{n}', p, name='Crystal', reach=.6, rays=32, floor=.45)
def glowing(n):
    global crystal; plain = crystal; m = 'CrystalClear@glow'; h = 1.; crystal = lambda *a, **k: plain(*a, **{'bevel': .06, **k, 'rim': 'Glow@glow', 'deep': .5, 'm': m if k.get('bevel', 1) else 'Glow@glow'}) # the edges shine
    if n == 1: p = [bed((1.2, 1.1, .34), 311, 'RockDark', 700)] + cluster((0, 0, .15), [(.13, 1.3, 5, 80), (.1, .9, 24, 0), (.1, .85, 26, 180), (.08, .6, 36, 280), (.07, .55, 38, 120)], m, 10, .32, .22); h = .8
    if n == 2: p = [bed((1.15, 1.0, .75), 312, 'RockGranite', 900)] + cluster((-.06, 0, .55), [(.1, .92, 6, 200), (.08, .65, 30, 150), (.085, .7, 28, 330)], m, 4, .16, .2) + cluster((.36, -.26, .2), [(.075, .5, 42, 320), (.06, .36, 52, 10)], m, 4, .1, .18) + cluster((-.4, -.24, .18), [(.07, .46, 44, 215), (.05, .3, 50, 260)], m, 4, .1, .18); h = .95
    if n == 3:  # thin needles
        p = [bed((1.15, 1.05, .3), 313, 'RockDark', 700)]
        for i in range(24): w = i * 137.5; r = (i / 24) ** .5; p.append(lean(crystal(rnd(.035, .055), 1.32 * (1 - .62 * r) * rnd(.85, 1.08), m=m, sides=5), (.34 * r * math.cos(math.radians(w)), .34 * r * math.sin(math.radians(w)), .14), 34 * r, w))
        h = .75
    if n == 4:  # broad blades from the split of a stone
        p = [bed((1.2, .55, .8), 314, 'RockCliff', 700), place(bed((1.1, .5, .55), 315, 'RockCliff', 600), (0, -.29, 0), (12, 0, 0))]; p[0].data.transform(Matrix.Translation((0, .27, 0)))
        for i, (x, l, t) in enumerate(((-.38, .75, -24), (-.2, 1.05, -12), (.02, 1.32, -2), (.22, 1.0, 11), (.4, .7, 26), (-.08, .8, 6), (.12, .62, 30))): q = crystal(.12, l, m=m, bevel=.05); place(q, scale=(1, .5, 1)); p.append(place(q, (x, -.02 + .05 * (i % 2), .14), (rnd(-6, 6), t, rnd(-15, 15))))
        h = .9
    save(f'Rocks/GlowCrystal_{n}', p, empty('light', (0, 0, h)), name='GlowCrystal', reach=.5, rays=32, floor=.5); crystal = plain

def veins(seed, count=4, wide_=.075, steep=.5):
    """Where the ore runs: bent planes through the rock, thick here and thin there. Gives how deep inside a vein each point is."""
    q = np.random.RandomState(seed); L = []
    for i in range(count): a = q.normal(size=3); a[2] = a[2] * .35 + steep * q.choice([-1, 1]); a /= np.linalg.norm(a); L.append((a, q.uniform(-.28, .28)))
    def f(c, grow=0.):
        best = np.zeros(len(c)) - 9; p = c - [0, 0, .75]
        for i, (a, d) in enumerate(L): w = wide_ * (.55 + 1.1 * smooth(fbm(c * 1.7 + i * 5, 3, 3), -.4, .5)) + grow; best = np.maximum(best, (w - np.abs(p @ a - d + .16 * fbm(c * 1.3 + i * 7, 3, 4) + .035 * fbm(c * 6, 3, 5))) / .03)
        return best
    return f
ORES = {'OreIron': ('RockGranite', 'OreIron', 'IronRust', .085, None), 'OreGold': ('RockGranite', 'OreGold', 'Gold', .06, None), 'OreCopper': ('RockCliff', 'OreCopper', 'Copper', .07, 'BronzeGreen'), 'OreSilver': ('RockDark', 'StonePale', 'Silver', .06, None), 'OreGem': ('RockDark', 'StonePale', None, .05, None)}
def ore(kind):
    rock_, halo, metal, w, patina = ORES[kind]; j = list(ORES).index(kind)
    def make(n):
        size = ((2.5, 2.1, 1.75), (2.3, 1.9, 2.0), (2.6, 2.1, 1.3))[n - 1]; sd = 330 + j * 10 + n; o = boulders(size, sd, .026, soft=.01, cuts=(15, 12, 13)[n - 1], lo=.68, big=(.09, .07, .1)[n - 1], small=.055); f = veins(sd, (4, 3, 4)[n - 1], w, (.35, .15, .7)[n - 1]); p = []
        lump = lambda c: 1.4 * chips(c * 8, 12) + .5 * fbm(c * 11, 3, 13)
        a = coat(o, lambda c, m: smooth(f(c, .055), 0, 1.6), halo, .015, 700, .05, rough=lambda c: chips(c * 6, 9)); p.append(a)
        if metal: p.append(coat(o, lambda c, m: smooth(f(c), 0, 1.5) * smooth(fbm(c * 2.4 + 9, 3, 6), -.32, -.12), metal, .042, 1050, .05, rough=lump, angle=30))
        if patina: p.append(coat(o, lambda c, m: smooth(f(c, .02), 0, 1.5) * smooth(fbm(c * 3.1 + 2, 3, 26), .02, .16), patina, .035, 450, .05, rough=lump))
        c, m = co(o), nrm(o); k = f(c); good = np.nonzero((k > .3) & (c[:, 2] > .15) & (m[:, 2] > -.35))[0]; spots = []
        for i in range((26 if metal else 60)):
            if not len(good): break
            v = good[rng.randint(len(good))]; q = c[v]; big = metal is None and len(spots) < 16
            if any(np.linalg.norm(q - s) < (.2 if big else .11) for s in spots): continue
            spots.append(q); to = Vector((0, 0, 1)).rotation_difference(Vector(m[v] + np.array([rnd(-.3, .3), rnd(-.3, .3), rnd(0, .4)])).normalized()).to_matrix().to_4x4()
            if metal: s = rnd(.07, .17); g = stone((s, s * .8, s * .7), (0, 0, 0), m=metal, tris=44, sink=.3); soften(g, 25)
            else: h = rnd(.2, .42) if big else rnd(.09, .16); g = crystal(h * rnd(.24, .34), h, m='CrystalClear@main', bevel=.07 if big else 0, tip=.45); g.data.transform(Matrix.Translation((0, 0, -.04)))
            g.data.transform(Matrix.Translation(q) @ to); p.append(g)
        for i in range(7):  # broken off at its foot
            a = rnd(-2.9, -.25) if i < 5 else rnd(0, 3); s = rnd(.12, .32); x, y = size[0] * .5 * math.cos(a), size[1] * .52 * math.sin(a); p.append(stone(s, (x, y, 0), m=rock_ if i % 3 else halo, tris=60)); 
            if metal and i % 2: p.append(stone(s * .35, (x + .02, y - s * .4, 0), m=metal, tris=44))
        save(f'Rocks/{kind}_{n}', [finish(o, rock_, 1700)] + p, name=kind, reach=.6, rays=32, floor=.4)
    return make
run({'Crystal': (crystals, 4), 'GlowCrystal': (glowing, 4), **{k: (ore(k), 3) for k in ORES}}, 500)
