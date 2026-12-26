"""Farm and store: Bin, Granary, Shed, Stable, Coop, Beehives, Trough, Haystack, Woodpile, CharcoalPile, Rack. bl.sh WorksFarm.py [Shed:2 …]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from WorksKit import *
import RoomKit
def front(x=0., y=-1.75):
    """One can go in: also writes the file with what people bump into."""
    mark('door', (x, y, 0)); RoomKit.store['in'] = ([], [])

def hay(rx, ry, h, p=(0, 0, 0), n=60, mat='Hay', power=2.2, rough=.14):
    mound(rx, ry, h, p, mat, 5, 16, rough, power)
    def w(): a = rnd(0, 6.283); r = rnd(.2, .98); return (p[0] + rx * r * math.cos(a), p[1] + ry * r * math.sin(a), p[2] + h * (1 - r ** power) - .02), (math.cos(a) * r, math.sin(a) * r, .5)
    straws(n, w, .16, .006, 'Straw')
def Bin(v):
    if v < 4: # of boards with posts; higher at the back
        m = ('WoodOld', 'WoodOak', 'WoodDark')[v - 1]
        for x in (-.88, .88): bm((x, -.56, 0), (x, -.56, .82), .1, .1, 'WoodDark'); bm((x, .56, 0), (x, .56, 1.12), .1, .1, 'WoodDark'); planks((x * .98, -.55 * (1 if x > 0 else -1), .06), (x * .98, .55 * (1 if x > 0 else -1), .06), (x * .98, .55 * (1 if x > 0 else -1), 1.06 if x > 0 else .76), (x * .98, -.55 * (1 if x > 0 else -1), .76 if x > 0 else 1.06), 5, m, .035, cuts=1)
        [bx((1.76, .035, .175), (0, -.56, .13 + .185 * i), (0, rnd(-1, 1), 0), m, c=.006, cuts=2, wear=.007) for i in range(4)]; [bx((1.76, .035, .175), (0, .56, .13 + .185 * i), mat=m, c=.006, cuts=1) for i in range(6)]
        if v == 1: # ore
            mound(.84, .54, .42, (0, 0, .6), 'RockDark', 4, 14, .15); [rk(rnd(.16, .34), (x, y, .92 - .32 * (x * x / .6 + y * y / .25) ** .8 + rnd(-.04, .02)), mat=('OreIron', 'OreCopper', 'OreIron', 'RockDark')[i % 4], tris=60) for i, (x, y) in enumerate([(rnd(-.66, .66), rnd(-.4, .4)) for _ in range(24)])]; [rk(rnd(.12, .2), (x, -.72, 0), mat='OreIron', tris=50) for x in (-.5, .1, .7)]
        if v == 2: # stones for building
            mound(.84, .54, .3, (0, 0, .5), 'StoneRough', 4, 14, .1); [blk((rnd(.28, .42), rnd(.2, .28), rnd(.16, .22)), (x, y, .66 + .1 * j), (rnd(-8, 8), rnd(-8, 8), rnd(0, 180)), 'StoneCut', c=.02) for j in range(3) for x, y in [(rnd(-.6, .6) * (1 - .22 * j), rnd(-.34, .34) * (1 - .3 * j)) for _ in range(6 - j)]]; blk((.4, .25, .2), (.6, -.76, .1), (0, 0, 20), 'StoneCut')
        if v == 3: # grain under a lid that stands open
            mound(.84, .53, .24, (0, 0, .62), 'Hay', 4, 14, .06); planks((-.95, .52, 1.12), (.95, .52, 1.12), (.95, .62, 1.62), (-.95, .62, 1.62), 5, 'WoodDark', .035); [bx((.07, .04, .46), (x, .55, 1.36), (-11, 0, 0), 'WoodOld', cuts=0) for x in (-.7, .7)]; sack((.55, -.78, 0), .2, .46, open='Hay'); bx((.3, .16, .02), (-.2, -.1, .84), (20, 10, 30), 'WoodPale'); rod([(-.1, -.02, .86), (.2, .16, 1.1)], .018, 6, 'WoodPale')
    else: # woven, full of roots and gourds
        P = lambda f, z: [(math.copysign(abs(math.cos(a)) ** .6, math.cos(a)) * .9 * f, math.copysign(abs(math.sin(a)) ** .6, math.sin(a)) * .58 * f, z) for a in [i / 24 * math.tau for i in range(24)]]
        loft([P(.94, 0), P(1.0, .25), P(1.03, .5), P(1.05, .78)], 'Wicker', (False, False)); loft([P(1.0, .76), P(.96, .4)], 'Wicker', (False, False)); [rod([Vector(q) for q in P(1.03, z)], .028, 5, 'Wicker', closed=True) for z in (.78, .4)]
        for q in P(1.03, 0)[::2]: log(q, (q[0] * 1.02, q[1] * 1.03, .9 + rnd(-.04, .05)), .026, .022, 'BarkOak', 6, n=1)
        mound(.86, .54, .2, (0, 0, .62), 'Soil', 3, 14, .15)
        for i in range(22): x, y = rnd(-.68, .68), rnd(-.4, .4); z = .76 - .12 * (x * x / .5 + y * y / .2) ** .8; (lat([(0, -.02), (.09, .01), (.12, .07), (.09, .13), (0, .14)], 9, (x, y, z), (rnd(-30, 30), rnd(-30, 30), 0), 'Glaze@accent', angle=80) if i % 3 == 0 else rod([(x, y, z + .03), (x + rnd(-.1, .1), y + rnd(-.1, .1), z + .06), (x + rnd(-.16, .16), y + rnd(-.16, .16), z + .02)], [.045, .035, .006], 7, 'Clay'))
def Granary(v):
    if v == 1: # round, of boards, under thatch
        for i in range(8): a = math.radians(22.5 + 45 * i); lat([(0, 0), (.13, 0), (.09, .34), (0, .34)], 9, (.95 * math.cos(a), .95 * math.sin(a), 0), mat='StoneCut'); lat([(0, .32), (.19, .34), (.21, .39), (.13, .45), (0, .46)], 10, (.95 * math.cos(a), .95 * math.sin(a), 0), mat='StoneCut')
        disc(1.22, .1, (0, 0, .46), 'WoodDark', 18); q = 24
        for i in range(q): a = math.tau * i / q; bx((.045, 2 * math.pi * 1.14 / q - .012, 1.75), (1.14 * math.cos(a), 1.14 * math.sin(a), 1.42), (0, 0, math.degrees(a)), 'WoodOak' if i % 5 else 'WoodOld', c=.006, cuts=1, wear=.006)
        [hoop(1.17, .08, .014, (0, 0, z), 'IronRust', 24) for z in (.75, 1.95)]; cone(1.5, 1.05, 2.18, t=.16, sides=20, rows=3, n=60)
        bx((.62, .05, 1.05), (0, -1.19, 1.35), mat='WoodDark', c=.012); [bx((.5, .02, .07), (-.02, -1.22, z), mat='Iron', c=.003, cuts=0) for z in (1.05, 1.65)]; ring(.045, .01, (.2, -1.23, 1.35), (90, 0, 0), n=8, sides=4); [bx((.09, .1, 1.2), (s * .36, -1.17, 1.35), mat='WoodDark', cuts=0) for s in (-1, 1)]; ladder((.0, -1.42, 0), (.0, -1.24, .82), .4, .026, .24)
    if v == 2: # a wooden house on mushroom stones
        for x in (-.95, .95):
            for y in (-.95, .95): blk((.24, .24, .42), (x, y, .21), mat='StoneRough', c=.03, taper=.7); lat([(0, .4), (.24, .42), (.26, .47), (.12, .55), (0, .56)], 10, (x, y, 0), mat='StoneCut')
        [bx((2.5, .18, .18), (0, y, .63), mat='WoodDark', c=.02) for y in (-.95, .95)]; [bx((.18, 2.5, .18), (x, 0, .72), mat='WoodDark', c=.02) for x in (-.95, .95)]
        n = 8
        for i in range(n): z = .9 + .17 * i; [log((-1.2, y, z), (1.2, y, z), .09, .085, 'WoodOld', 8, n=1) for y in (-1.0, 1.0)]; [log((x, -1.2, z + .085), (x, 1.2, z + .085), .09, .085, 'WoodOld', 8, n=1) for x in (-1.0, 1.0)]
        for s in (-1, 1): add([(s * 1.0, -1.0, 2.2), (s * 1.0, 1.0, 2.2), (s * 1.0, 0, 3.1)], [(0, 1, 2) if s > 0 else (1, 0, 2)], [(0, 0), (0, 2), (1, 1)], 'WoodOld'); bm((s * 1.02, 0, 2.2), (s * 1.02, 0, 3.05), .09, .06, 'WoodOld', cuts=0)
        shingles((-1.42, -1.38, 2.05), (1.42, -1.38, 2.05), (1.42, 0, 3.22), (-1.42, 0, 3.22), 7, 12, 'WoodOld', .024, gone=0); shingles((1.42, 1.38, 2.05), (-1.42, 1.38, 2.05), (-1.42, 0, 3.22), (1.42, 0, 3.22), 7, 12, 'WoodOld', .024, gone=0); [bm((-1.45, t * .07, 3.25), (1.45, t * .07, 3.25), .17, .03, 'WoodOld', roll=t * 40, cuts=1) for t in (-1, 1)]; [bm((x, s * 1.36, 2.0), (x, 0, 3.17), .09, .07, 'WoodDark', cuts=0) for x in (-1.34, 1.34) for s in (-1, 1)]
        bx((.62, .06, .95), (0, -1.1, 1.42), mat='WoodDark'); [bx((.09, .1, 1.15), (s * .36, -1.09, 1.42), mat='WoodOak', cuts=0) for s in (-1, 1)]; bx((.86, .1, .1), (0, -1.1, 1.97), mat='WoodOak', cuts=0); [bx((.5, .02, .06), (0, -1.14, z), mat='Iron', c=.003, cuts=0) for z in (1.15, 1.7)]; [blk((.8, .3, .2), (0, -1.35 - .0, .1), mat='StoneCut'), blk((.7, .26, .2), (0, -1.24, .3), mat='StoneCut')]
    if v == 3: # plastered clay in the shape of a jar, with a lid of straw
        [blk((.36, .36, .34), (.8 * math.cos(a), .8 * math.sin(a), .17), (0, 0, math.degrees(a)), 'StoneRough', c=.03) for a in [math.radians(30 + 60 * i) for i in range(6)]]; [log((-1.2, y, .4), (1.2, y, .4), .07, .065, 'BarkOak', 8, n=1) for y in (-.7, -.25, .25, .7)]
        lat([(0, .46), (1.0, .46), (1.16, .62), (1.24, 1.1), (1.2, 1.6), (1.0, 2.05), (.72, 2.3), (.66, 2.4)], 22, mat='PlasterOld', wob=.02, angle=80); cone(1.05, .95, 2.32, t=.15, sides=18, rows=3, n=50); [lat([(1.245 - .02, z), (1.275, z + .03), (1.235, z + .07)], 22, mat='Clay', wob=.02) for z in (1.05, 1.5)]
        bx((.52, .08, .52), (0, -1.22, 1.62), (8, 0, 0), 'WoodDark'); [bx((.09, .12, .66), (s * .3, -1.21, 1.62), (8, 0, 0), 'WoodOld', cuts=0) for s in (-1, 1)]; [bx((.7, .13, .08), (0, -1.21 + .0, z), (8, 0, 0), 'WoodOld', cuts=0) for z in (1.32, 1.93)]; ladder((.0, -1.45, 0), (.0, -1.28, 1.3), .4, .026, .27)
def slab_roof(w, d, z0, z1, mat='WoodOld', n=9, over=.0): planks((-w / 2, -d / 2, z0), (w / 2, -d / 2, z0), (w / 2, d / 2, z1), (-w / 2, d / 2, z1), n, mat, .03, wild=1.4, cuts=1)
def Shed(v):
    """Three walls and a roof, open to the front; 2.2 m high and free in its front half."""
    shed(v); lift(.95, 1.6, (.2, .32, .32, .26)[v - 1]); front(); h = 2.1
    for s in (-1, 1): sol((.16, 2.35, h), (s * 1.34, 0, h / 2)); sol((.17, .17, h + .2), (s * 1.28, -1.08, h / 2 + .1))
    sol((2.8, .2, h), (0, 1.14, h / 2)); [hexa([(-1.5, y0, z0), (1.5, y0, z0), (1.5, y1, z1), (-1.5, y1, z1), (-1.5, y0, z0 + .15), (1.5, y0, z0 + .15), (1.5, y1, z1 + .15), (-1.5, y1, z1 + .15)]) for y0, z0, y1, z1 in ([(-1.4, 2.5, 1.36, 2.15)] if v in (1, 4) else [(-1.3, 2.25, 0, 2.8), (0, 2.8, 1.3, 2.25)])]
    for a, b in ([((.9, .6, .9), (-.1, .73, .45)), ((.6, .7, .55), (.88, .5, .28))], [((1.7, 1.2, .75), (.05, .4, .38))], [((.7, .6, .85), (-.75, .75, .42)), ((1.5, .6, .85), (.6, .78, .42))], [((1.1, .8, .32), (-.5, .5, .16)), ((.65, .55, .45), (.72, .62, .22)), ((.4, .4, .25), (.2, .8, .12))])[v - 1]: sol(a, b)
def shed(v):
    P = [(-1.28, -1.08), (1.28, -1.08), (-1.28, 1.08), (1.28, 1.08)]
    if v == 1: # boards, a sloping roof of planks
        for x, y in P: bm((x, y, 0), (x, y, 2.28 if y < 0 else 1.96), .13, .13, 'WoodDark', cuts=2)
        for i in range(8): z = .15 + .225 * i; bx((2.6, .035, .215), (0, 1.1, z), (0, rnd(-.6, .6), 0), 'WoodOld', c=.005, cuts=1, wear=.006); [bx((.035, 2.2, .215), (s * 1.31, 0, z), (rnd(-.6, .6), 0, 0), 'WoodOld', c=.005, cuts=1, wear=.006) for s in (-1, 1) if not (s > 0 and i == 6)]
        bx((2.9, .12, .14), (0, -1.1, 2.24), mat='WoodDark', cuts=2); bx((2.9, .12, .14), (0, 1.1, 1.94), mat='WoodDark'); [bm((x, -1.4, 2.35), (x, 1.36, 1.98), .08, .1, 'WoodDark', cuts=0) for x in (-1.3, -.43, .43, 1.3)]
        for i in range(8): y = -1.36 + 2.72 * (i + .5) / 8; bx((3.0 + rnd(-.05, .05), .37, .03), (0, y, 2.45 - (y + 1.4) * .134), (-7.6 - 2, 0, rnd(-.5, .5)), 'WoodOld', c=.005, cuts=2, wear=.007)
        [bm((s * 1.28, -1.1, 1.7), (s * .85, -1.1, 2.18), .09, .09, 'WoodDark', cuts=0) for s in (-1, 1)]; barrel((-.85, .62, 0), .28, .8); crate((.7, .55, .5), (.1, .72, 0), (0, 0, 5), open=False); crate((.5, .42, .36), (.12, .7, .53), (0, 0, -12), 'WoodOak', fill='Hay'); sack((.82, .7, 0), .24, .58); sack((.95, .3, 0), .22, .5, open='Linen'); [rod([(1.18, .1 + .16 * i, 0), (1.24, .16 + .16 * i, 1.6 - .1 * i)], .018, 6, 'WoodPale') for i in range(2)]
    if v == 2: # logs and thatch, hay inside
        for x, y in P: log((x, y, 0), (x, y, 1.98), .085, .075, 'BarkOak', 9, .015)
        for i in range(10): z = .1 + .175 * i; log((-1.42, 1.08, z), (1.42, 1.08, z), .09, .08, 'BarkPine', 8, n=1); [log((s * 1.28, -1.0 if i > 5 else -.95, z + .08), (s * 1.28, 1.25, z + .08), .09, .08, 'BarkPine', 8, n=1) for s in (-1, 1)] if i < 9 else None
        [log((-1.45, y, 2.0), (1.45, y, 2.0), .08, .075, 'BarkOak', 8) for y in (-1.08, 1.08)]; log((-1.45, 0, 2.52), (1.45, 0, 2.52), .07, .07, 'BarkOak', 8)
        thatch((-1.5, -1.27, 1.92), (1.5, -1.27, 1.92), (1.5, 0, 2.58), (-1.5, 0, 2.58), .2, 3, 10, n=50); thatch((1.5, 1.27, 1.92), (-1.5, 1.27, 1.92), (-1.5, 0, 2.58), (1.5, 0, 2.58), .2, 3, 10, n=20); rod([(-1.52, 0, 2.68), (-.5, .02, 2.66), (.5, -.02, 2.68), (1.52, 0, 2.66)], .12, 9, 'RoofThatch', 'Straw'); [rod([(x, -.3, 2.62), (x, 0, 2.81), (x, .3, 2.62)], .02, 5, 'BarkOak') for x in (-1.2, -.6, 0, .6, 1.2)]
        hay(1.05, .85, .85, (.05, .3, 0), 80); [log((.95, -.5, .0), (.6, .2, 1.45), .02, .017, 'WoodPale', 6)]; [rod([(.6 + s * .07, .2, 1.42), (.6 + s * .08, .26, 1.6), (.6 + s * .06, .3, 1.75)], .009, 4, 'WoodPale') for s in (-1, 0, 1)]
    if v == 3: # for carts and tools: stone sides, shingles
        [stonewall(2.3, 1.15, .28, p=(s * 1.3, .0, 0), turn=(0, 0, 90), mats=['StoneRough', 'StoneRough', 'RockGranite'], rows=4, sizes=(.35, .6), c=.04, rough=.03) for s in (-1, 1)]; stonewall(2.4, 1.15, .26, p=(0, 1.14, 0), rows=4, sizes=(.4, .65), c=.04, rough=.03, mats=['StoneRough', 'RockGranite'])
        for s in (-1, 1): [bm((s * 1.3, y, 1.1), (s * 1.3, y, 1.98 if y else 2.32), .12, .12, 'WoodOak', cuts=0) for y in (-1.05, 0, 1.08)]; bx((.13, 2.4, .13), (s * 1.3, 0, 2.0), mat='WoodOak'); [bm((s * 1.3, t * 1.2, 1.95), (s * 1.3, 0, 2.5), .09, .1, 'WoodOak', cuts=0) for t in (-1, 1)]; planks((s * 1.28, -s * 1.0, 1.14), (s * 1.28, s * 1.0, 1.14), (s * 1.28, s * 1.0, 1.96), (s * 1.28, -s * 1.0, 1.96), 8, 'WoodOld', .025, gone=(3,) if s < 0 else (), cuts=0)
        bx((2.7, .13, .15), (0, -1.08, 2.02), mat='WoodOak', cuts=2); bx((2.7, .1, .12), (0, 1.1, 2.0), mat='WoodOak'); bx((2.8, .08, .12), (0, 0, 2.52), mat='WoodOak'); shingles((-1.52, -1.42, 1.86), (1.52, -1.42, 1.86), (1.52, 0, 2.56), (-1.52, 0, 2.56), 6, 13, 'WoodOld', .022); shingles((1.52, 1.42, 1.86), (-1.52, 1.42, 1.86), (-1.52, 0, 2.56), (1.52, 0, 2.56), 6, 11, 'WoodOld', .022); [bm((-1.54, t * .06, 2.6), (1.54, t * .06, 2.6), .15, .028, 'WoodOld', roll=t * 40, cuts=1) for t in (-1, 1)]
        planks((-1.1, .98, 1.18), (1.1, .98, 1.18), (1.1, .98, 1.9), (-1.1, .98, 1.9), 9, 'WoodOld', .025, cuts=0); wheel(.42, .06, 8, p=(-.7, .72, .42), turn=(0, 12, 78)); bx((1.2, .4, .06), (.55, .75, .62), mat='WoodOak'); [bx((.07, .36, .6), (.55 + x, .75, .3), mat='WoodDark', cuts=0) for x in (-.5, .5)]; bucket((.3, .72, .65), .12, .22); coil(.15, (.75, .74, .65), .018, 4); pot((1.0, .7, .65), .08, .16)
    if v == 4: # woven walls, a roof of turf that hangs through
        for x, y in P: log((x, y, 0), (x, y, 2.16 if y < 0 else 1.9), .08, .07, 'BarkBirch', 9, .02)
        def wattle(a, b, h, k=9): # rods that weave between stakes
            a, b = Vector(a), Vector(b); n = 6; o = (b - a).cross(Vector((0, 0, 1))).normalized() * .035
            for i in range(n + 1): log(a.lerp(b, i / n), a.lerp(b, i / n) + Vector((0, 0, h + rnd(-.05, .08))), .022, .018, 'BarkOak', 5, n=1)
            for j in range(k): z = Vector((0, 0, .06 + (h - .1) * j / (k - 1))); rod([a.lerp(b, i / n) + z + o * (1 if (i + j) % 2 else -1) for i in range(n + 1)], (h / k) * .46, 5, 'Wicker')
        wattle((-1.28, 1.08, 0), (1.28, 1.08, 0), 1.6, 12); wattle((-1.28, -1.0, 0), (-1.28, 1.05, 0), 1.45, 11); wattle((1.28, -1.0, 0), (1.28, 1.05, 0), 1.45, 11); [log((-1.45, y, z), (1.45, y, z + .02), .08, .07, 'BarkBirch', 8, .02) for y, z in ((-1.1, 2.12), (1.1, 1.88))]; [log((x, -1.4, 2.22), (x, 1.36, 1.92), .05, .045, 'BarkBirch', 7, n=1) for x in (-1.25, -.75, -.25, .25, .75, 1.25)]
        surf(lambda u, w: (-1.5 + 3 * u, -1.42 + 2.8 * w, 2.42 - .31 * w - .1 * 4 * u * (1 - u) * (.4 + w * (1 - w)) + .035 * float(noise([(u * 6, w * 6, 1)], 3)[0])), 12, 9, 'Moss', .15, back='Soil'); straws(90, lambda: ((rnd(-1.45, 1.45), y := rnd(-1.4, 1.35), 2.27 - .11 * (y + 1.42) + .06), (0, 0, 1)), .16, .008, 'Moss')
        hay(.7, .5, .35, (-.5, .45, 0), 30); crate((.6, .5, .42), (.72, .62, 0), (0, 0, -8), fill='Straw'); basket((.2, .8, 0), .2, .24)
def Stable(v):
    """One stall with hay, open to the front; 2.2 m high."""
    stable(v); lift(1.0, 1.7, .28); front(.6 if v == 2 else 0); h = 2.2
    for s in (-1, 1): sol((.2 if v != 2 else .28, 2.45, h), (s * 1.33, 0, h / 2)); 
    sol((2.8, .2 if v != 2 else .3, h), (0, 1.2, h / 2)); [hexa([(-1.5, y0, z0), (1.5, y0, z0), (1.5, y1, z1), (-1.5, y1, z1), (-1.5, y0, z0 + .15), (1.5, y0, z0 + .15), (1.5, y1, z1 + .15), (-1.5, y1, z1 + .15)]) for y0, z0, y1, z1 in ((-1.35, 2.3, 0, 2.9), (0, 2.9, 1.35, 2.3))]
    for a, b in ([((2.2, .5, .6), (0, .85, 1.6)), ((.3, .3, .28), (.95, -.85, .14))], [((1.25, .08, 1.1), (-.62, -1.18, .55)), ((.12, .14, h), (.02, -1.15, h / 2)), ((.95, .5, .55), (-.65, .82, .28)), ((.9, .7, .6), (.7, .7, .3))], [((1.6, .5, .6), (-.3, .85, .3))])[v - 1]: sol(a, b)
def stable(v):
    r = v
    for x in (-1.3, 1.3): [bm((x, y, 0), (x, y, 2.05), .15, .15, ('WoodOak', 'WoodDark', 'BarkOak')[r - 1] if r != 3 else 'WoodOld', cuts=2, wear=.009) for y in (-1.15, 1.15)]
    if v == 1: # half high boards, thatch, a rack for hay at the back
        for s in (-1, 1): [bx((.04, 2.2, .24), (s * 1.3, 0, .16 + .25 * i), mat='WoodOak', c=.007, cuts=1, wear=.007) for i in range(5)]; bx((.13, 2.45, .13), (s * 1.3, 0, 2.05), mat='WoodDark'); bx((.1, 2.2, .08), (s * 1.3, 0, 1.35), mat='WoodDark')
        [bx((2.6, .04, .24), (0, 1.17, .16 + .25 * i), mat='WoodOak', c=.007, cuts=1, wear=.007) for i in range(8)]; [bx((2.9, .13, .13), (0, y, 2.1), mat='WoodDark') for y in (-1.15, 1.15)]
        thatch((-1.5, -1.29, 2.06), (1.5, -1.29, 2.06), (1.5, 0, 2.72), (-1.5, 0, 2.72), .2, 3, 10, n=50); thatch((1.5, 1.29, 2.06), (-1.5, 1.29, 2.06), (-1.5, 0, 2.72), (1.5, 0, 2.72), .2, 3, 10, n=20); rod([(-1.52, 0, 2.8), (0, .02, 2.78), (1.52, 0, 2.8)], .12, 9, 'RoofThatch', 'Straw')
        for i in range(11): x = -1.0 + 2.0 * i / 10; rod([(x, 1.08, .95), (x, .62, 1.55)], .018, 5, 'WoodPale')
        [bx((2.15, .07, .07), (0, y, z), mat='WoodOak', cuts=0) for y, z in ((1.06, .95), (.62, 1.55))]; hay(.95, .3, .35, (0, .86, 1.22), 50); hay(1.15, .95, .14, (0, .1, 0), 50, 'Straw', 3); bm((1.17, -1.24, .0), (1.13, -1.24, 2.1), .06, .08, 'WoodPale', cuts=1); [bx((.06, .1, .16), (s * 1.22, -1.17, .95), mat='Iron', cuts=0, c=.006) for s in (-1, 1)]; bucket((.95, -.85, 0), .15, .28, fill='Works_Water')
    if v == 2: # stone and timber, shingles, a door in two halves that stands open
        [stonewall(2.3, 1.0, .26, p=(s * 1.32, 0, 0), turn=(0, 0, 90), rows=4, sizes=(.35, .6), mats=['StoneRough', 'StoneCut'], c=.035, rough=.025) for s in (-1, 1)]; stonewall(2.5, 1.0, .26, p=(0, 1.2, 0), rows=4, sizes=(.4, .65), mats=['StoneRough', 'StoneCut'], c=.035, rough=.025)
        for s in (-1, 1): planks((s * 1.3, -s * 1.1, 1.02), (s * 1.3, s * 1.1, 1.02), (s * 1.3, s * 1.1, 2.0), (s * 1.3, -s * 1.1, 2.0), 9, 'WoodRed', .03, cuts=0); bx((.14, 2.5, .14), (s * 1.3, 0, 2.06), mat='WoodDark'); [bm((s * 1.3, t * 1.25, 2.05), (s * 1.3, 0, 2.6), .09, .1, 'WoodDark', cuts=0) for t in (-1, 1)]; prism([(-1.2, 2.0), (1.2, 2.0), (0, 2.58)], .03, mat='WoodRed', p=(s * 1.3, 0, 0), turn=(0, 0, 90))
        planks((-1.25, 1.16, 1.02), (1.25, 1.16, 1.02), (1.25, 1.16, 2.0), (-1.25, 1.16, 2.0), 10, 'WoodRed', .03, cuts=0); [bx((2.8, .13, .14), (0, y, 2.08), mat='WoodDark') for y in (-1.15, 1.15)]
        shingles((-1.5, -1.45, 1.96), (1.5, -1.45, 1.96), (1.5, 0, 2.68), (-1.5, 0, 2.68), 6, 13, 'WoodOld'); shingles((1.5, 1.45, 1.96), (-1.5, 1.45, 1.96), (-1.5, 0, 2.68), (1.5, 0, 2.68), 6, 11, 'WoodOld'); [bm((-1.52, t * .06, 2.72), (1.52, t * .06, 2.72), .15, .028, 'WoodOld', roll=t * 40, cuts=1) for t in (-1, 1)]
        planks((-1.22, -1.18, .12), (-.02, -1.18, .12), (-.02, -1.18, 1.05), (-1.22, -1.18, 1.05), 6, 'WoodRed', .035, cuts=0); [bx((1.18, .03, .1), (-.62, -1.215, z), mat='WoodDark', cuts=0) for z in (.25, .92)]; bm((-1.12, -1.215, .3), (-.12, -1.215, .87), .09, .025, 'WoodDark', cuts=0); bm((.02, -1.15, 0), (.02, -1.15, 2.05), .1, .12, 'WoodDark', cuts=1); hay(1.15, .95, .16, (0, .1, 0), 50, 'Straw', 3); hay(.55, .45, .75, (.7, .65, 0), 40)
        with at((-.65, .82, 0)): trough_wood(.9, .42, .42, 'Hay')
    if v == 3: # poor: old boards, half the roof patched, a manger
        for s in (-1, 1): [bx((.035, 2.35, .23), (s * 1.31, rnd(-.03, .03), .16 + .245 * i), (rnd(-1.5, 1.5), 0, 0), 'WoodOld', c=.005, cuts=1, wear=.01) for i in range(8) if not (s > 0 and i in (3, 6))]; bx((.12, 2.5, .12), (s * 1.3, 0, 2.05), mat='WoodOld')
        [bx((2.62, .035, .23), (0, 1.18, .16 + .245 * i), (0, rnd(-1.2, 1.2), 0), 'WoodOld', c=.005, cuts=1, wear=.01) for i in range(8)]; [bx((2.8, .12, .12), (0, y, 2.1), mat='WoodOld', cuts=2, wear=.012) for y in (-1.15, 1.15)]; log((-1.4, 0, 2.56), (1.4, 0, 2.5), .07, .06, 'BarkOak', 8)
        for s in (-1, 1): [bm((x, s * 1.35, 2.04), (x, 0, 2.6), .07, .08, 'WoodOld', cuts=0) for x in (-1.35, -.45, .45, 1.35)]; [bx((3.0 + rnd(-.12, .06), .3, .026), (rnd(-.04, .04), s * (1.38 - .27 * i), 2.1 + .113 * i), (-s * 24, 0, rnd(-1.2, 1.2)), 'WoodOld' if (i + s) % 4 else 'WoodPale', c=.004, cuts=2, wear=.01) for i in range(6) if not (s < 0 and i == 3)]
        surf(lambda u, w: (-.3 + .95 * u, -.85 + .6 * w, 2.36 + .25 * w + .012 * math.sin(u * 14)), 8, 3, 'Canvas', .012); bm((-1.45, 0, 2.7), (1.45, 0, 2.66), .16, .05, 'WoodOld', cuts=2)
        with at((-.3, .85, 0)): trough_wood(1.5, .45, .55, 'Hay')
        hay(1.2, 1.0, .12, (0, 0, 0), 50, 'Straw', 3); rope([(1.22, -1.15, 1.5), (1.14, -1.2, 1.1), (1.22, -1.24, 1.0)], .014); coil(.12, (1.2, -1.26, 1.3), .013, 3, (90, 0, 0)); [bm((s * 1.3, -1.15, 1.65), (s * .85, -1.15, 2.05), .08, .08, 'WoodOld', cuts=0) for s in (-1, 1)]
def trough_wood(L, w, h, fill, mat='WoodOld'):
    b = h * .45; [bx((.07, w * .9, .08), (s * L * .4, 0, h * .35), mat='WoodDark', cuts=0) for s in (-1, 1)]; [bm((s * L * .4, t * w * .42, 0), (s * L * .4, t * w * .3, h), .07, .06, 'WoodDark', cuts=0) for s in (-1, 1) for t in (-1, 1)]; bx((L, w * .6, .035), (0, 0, b), mat=mat, cuts=1); [bx((L, .035, h - b + .05), (0, t * w * .4, (h + b) / 2 + .02), (-t * 14, 0, 0), mat, cuts=2, c=.006, wear=.006) for t in (-1, 1)]; [prism([(-w * .3, 0), (w * .3, 0), (w * .46, h - b), (-w * .46, h - b)], .035, mat=mat, p=(s * (L / 2 - .02), 0, b), turn=(0, 0, 90)) for s in (-1, 1)]
    if fill == 'Hay': hay(L * .47, w * .4, .22, (0, 0, h - .08), 24)
    elif fill: bx((L - .06, w * .74, .02), (0, 0, h - .07), mat=fill, c=0, cuts=0)
def Coop(v):
    if v == 1: # on legs, with a ramp
        for x in (-.62, .62): [bm((x, y, 0), (x, y, 1.2), .08, .08, 'WoodDark', cuts=1) for y in (-.45, .45)]
        planks((-.68, -.5, .55), (.68, -.5, .55), (.68, .5, .55), (-.68, .5, .55), 6, 'WoodOld', .03, cuts=0); [bx((1.24, .025, .15), (0, .46, .64 + .155 * i), mat='WoodOak', c=.004, cuts=0) for i in range(4)]; [bx((.025, .9, .15), (s * .63, 0, .64 + .155 * i), mat='WoodOak', c=.004, cuts=0) for s in (-1, 1) for i in range(4)]
        [bx((.46, .025, .15), (.38, -.46, .64 + .155 * i), mat='WoodOak', c=.004, cuts=0) for i in range(4)]; [rod([(x, -.46, .56), (x, -.46, 1.18)], .011, 5, 'WoodPale') for x in (-.58, -.52, -.05, .02, .08, .14)]; bx((.42, .03, .05), (-.3, -.46, 1.05), mat='WoodDark', cuts=0); prism([(-.18, 0), (.18, 0), (.18, .42), (-.18, .42)], .02, mat='Coal', p=(-.3, -.42, .57))
        for s in (-1, 1): add([(s * .63, -.46, 1.18), (s * .63, .46, 1.18), (s * .63, 0, 1.6)], [(0, 1, 2) if s > 0 else (1, 0, 2)], [(0, 0), (.9, 0), (.45, .5)], 'WoodOak')
        shingles((-.85, -.68, 1.05), (.85, -.68, 1.05), (.85, 0, 1.68), (-.85, 0, 1.68), 4, 7, 'WoodOld', .02); shingles((.85, .68, 1.05), (-.85, .68, 1.05), (-.85, 0, 1.68), (.85, 0, 1.68), 4, 7, 'WoodOld', .02); [bm((-.87, t * .05, 1.7), (.87, t * .05, 1.7), .12, .025, 'WoodOld', roll=t * 42, cuts=0) for t in (-1, 1)]
        bm((-.3, -1.25, .02), (-.3, -.5, .56), .28, .03, 'WoodOld', cuts=1); [bx((.26, .03, .025), (-.3, -1.2 + .15 * i, .08 + .108 * i), (36, 0, 0), 'WoodPale', c=0, cuts=0) for i in range(5)]; hay(.5, .3, .12, (.1, 0, .57), 16, 'Straw')
        for x, y in ((.45, -.75), (.55, -.68)): ball(.028, (x, y, .03), 'Bone', 7, 1.3)
    if v == 2: # a long hutch with a yard of wattle and nests
        with at((-.35, .25, 0)):
            for i in range(3): log((-.7, .4, .12 + .2 * i), (.7, .4, .12 + .2 * i), .1, .1, 'BarkPine', 8, n=1); [log((s * .62, -.5, .12 + .2 * i), (s * .62, .5, .12 + .2 * i), .1, .1, 'BarkPine', 8, n=1) for s in (-1, 1)]
            [log((.1 + .0, -.4, .12 + .2 * i), (.7, -.4, .12 + .2 * i), .1, .1, 'BarkPine', 8, n=1) for i in range(3)]; thatch((-.92, -.72, .58), (.92, -.72, .58), (.92, 0, 1.15), (-.92, 0, 1.15), .13, 2, 8, n=30); thatch((.92, .72, .58), (-.92, .72, .58), (-.92, 0, 1.15), (.92, 0, 1.15), .13, 2, 8, n=12); rod([(-.94, 0, 1.2), (.94, 0, 1.2)], .08, 8, 'RoofThatch', 'Straw'); hay(.5, .35, .14, (0, 0, 0), 20, 'Straw')
        P = [(.3, -.95), (.62, -.98), (.98, -.85), (1.1, -.5), (1.12, -.1), (1.08, .3), (.95, .62), (.6, .8)]; [log((x, y, 0), (x, y, .72 + rnd(-.05, .05)), .022, .018, 'BarkOak', 5, n=1) for x, y in P]; [rod([(x * (1 + .03 * (1 if (i + j) % 2 else -1)), y * (1 + .03 * (1 if (i + j) % 2 else -1)), .08 + .085 * j) for i, (x, y) in enumerate(P)], .04, 5, 'Wicker') for j in range(7)]
        with at((.55, .1, 0)): basket((0, 0, 0), .19, .1, fill='Straw'); [ball(.028, (rnd(-.07, .07), rnd(-.07, .07), .13), 'Bone', 7, 1.3) for _ in range(4)]
        disc(.14, .05, (.5, -.5, 0), 'Terracotta', 10, top='Works_Water')
def Beehives(v):
    def skep(p, r=.24, h=.4, turn=0):
        with at(p, (0, 0, turn)):
            n = 7
            for i in range(n): t = i / n; R = r * (1 - t ** 2.6) ** .5 * (1.02 if i == 1 else 1); ring(max(.03, R - .02), .034, (0, 0, .034 + h * t * .95), mat='Straw', n=14, sides=6)
            lat([(r * .95, .0), (r * .93, h * .4), (r * .6, h * .8), (.05, h * .97), (0, h)], 12, mat='Straw'); ball(.03, (0, 0, h + .02), 'Straw', 6); prism([(.045 * math.cos(a), .045 * math.sin(a)) for a in [i / 8 * math.tau for i in range(8)]], .03, mat='Coal', p=(0, -r - .008, .06))
    if v == 1: # skeps on a bench under a small roof
        for x in (-.8, .8): bm((x, .22, 0), (x, .22, 1.5), .09, .08, 'WoodOld'); bm((x, -.24, 0), (x, -.24, .55), .08, .08, 'WoodOld', cuts=0); bm((x, -.32, .52), (x, .3, .52), .07, .07, 'WoodOld', cuts=0); bm((x, -.36, 1.36), (x, .42, 1.56), .06, .07, 'WoodOld', cuts=0)
        [bx((1.9, .28, .045), (0, -.16 + .3 * i, .58), mat='WoodOak') for i in range(2)]; shingles((-1.0, -.42, 1.38), (1.0, -.42, 1.38), (1.0, .5, 1.62), (-1.0, .5, 1.62), 4, 9, 'WoodOld', .02); [skep((x, -.02, .6), .22 + .02 * (i == 1), .38 + .04 * (i % 2), a) for i, (x, a) in enumerate(((-.54, 6), (0, -4), (.55, 10)))]
    if v == 2: # hollow trunks that stand upright, with hats of bark
        for x, y, h, r, t in ((-.55, .1, 1.05, .23, 3), (.05, -.12, .8, .21, -4), (.6, .15, 1.2, .24, 2)):
            with at((x, y, 0), (t, t, rnd(-20, 20))): log((0, 0, .08), (0, 0, h), r, r * .93, 'BarkOak', 12, .0, 3); [blk((.2, .2, .12), (a, b, .05), mat='StoneRough', c=.02) for a, b in ((-.12, .1), (.12, .1), (0, -.12))]; cone(r * 1.5, .3, h - .02, t=.07, rows=2, sides=12, n=14); bx((.03, .02, .3), (0, -r - .0, h * .6), mat='Coal', c=0, cuts=0); bx((.16, .1, .02), (0, -r - .04, h * .42), mat='WoodPale', cuts=0, c=.004)
    if v == 3: # boxes painted in colors, a jar of honey
        for i, (x, m, n) in enumerate(((-.56, 'WoodPainted@main', 2), (.02, 'WoodPainted@trim', 3), (.6, 'WoodPainted@accent', 2))):
            with at((x, .05 * (i % 2), 0), (0, 0, (4, -3, 6)[i])):
                [bm((a * .2, b * .2, 0), (a * .17, b * .17, .3), .05, .05, 'WoodDark', cuts=0) for a in (-1, 1) for b in (-1, 1)]; bx((.54, .62, .04), (0, -.05, .31), mat='WoodOld', cuts=0)
                for k in range(n): bx((.46, .46, .235), (rnd(-.008, .008), rnd(-.008, .008), .45 + .245 * k), (0, 0, rnd(-1.5, 1.5)), m, along='x', c=.008, cuts=0); bx((.13, .03, .035), (0, -.235, .5 + .245 * k), mat='WoodDark', c=.006, cuts=0)
                bx((.54, .54, .05), (0, 0, .355 + .245 * n), (3, 0, 0), 'WoodOld', cuts=0); bx((.24, .012, .03), (0, -.234, .355), mat='Coal', c=0, cuts=0); i == 1 and rk((.2, .16, .1), (.05, 0, .38 + .245 * n), mat='RockGranite', tris=50)
        lat([(0, 0), (.07, 0), (.08, .03), (.08, .12), (.06, .14)], 10, (.3, -.42, 0), mat='Glass@trim'); disc(.065, .02, (.3, -.42, .14), 'Linen', 10)
def Trough(v):
    if v == 1: trough_wood(1.7, .55, .5, 'Works_Water')
    if v == 2: # hollowed out of a stone
        R = lambda f, g, z: [(math.copysign(abs(math.cos(a)) ** .5, math.cos(a)) * .85 * f, math.copysign(abs(math.sin(a)) ** .5, math.sin(a)) * .36 * g, z) for a in [i / 20 * math.tau for i in range(20)]]
        loft([R(.92, .86, 0), R(1, 1, .06), R(1.02, 1.03, .42), R(1, 1, .47), R(.9, .78, .47), R(.86, .7, .43), R(.84, .66, .2)], 'StoneMossy', (False, False), angle=50); loft([R(.89, .75, .38), R(.001, .001, .385)], 'Works_Water', (False, False)); [rk(rnd(.12, .2), (s * rnd(.8, .95), rnd(-.4, .3), 0), mat='StoneRough', tris=40, flat=.15) for s in (-1, 1) for _ in range(2)]
    if v == 3: # half a trunk, for food
        n = 9; P = [(-math.cos(a) * .3, .52 - .32 * math.sin(a)) for a in [math.pi * i / 8 for i in range(n)]]; Q = [(-math.cos(a) * .23, .52 - .24 * math.sin(a)) for a in [math.pi * i / 8 for i in range(n)]]; loft([[(x, y, z) for y, z in P + Q[::-1]] for x in (-.8, -.3, .3, .8)], 'BarkOak', cap='WoodEnd', angle=50); [prism([(y, z) for y, z in Q], .06, mat='WoodPale', p=(x, 0, 0), turn=(0, 0, 90)) for x in (-.74, .74)]; surf(lambda u, w: (-.72 + 1.44 * u, -.21 + .42 * w, .44 + .03 * math.sin(u * 17) * math.sin(w * 9)), 9, 4, 'Hay'); straws(26, lambda: ((rnd(-.7, .7), rnd(-.18, .18), .44), (0, 0, 1)), .12)
        for x in (-.5, .5): [bm((x + s * .0, s * .3, 0), (x, -s * .2, .44), .07, .07, 'WoodOld', cuts=0) for s in (-1, 1)]
def Haystack(v):
    def stalks(f, n=110): straws(n, f, .24, .008, 'Straw')
    if v == 1: # round with a pole
        lat([(1.1, -.02), (1.2, .3), (1.22, .75), (1.05, 1.25), (.7, 1.7), (.3, 2.05), (.06, 2.25), (0, 2.26)], 18, mat='Hay', wob=.05, ragged=.05, angle=90); log((0, 0, 2.1), (.03, 0, 2.6), .04, .03, 'BarkBirch', 7, n=1); [rope([(1.0 * math.cos(a), 1.0 * math.sin(a), 1.36), (.5 * math.cos(a), .5 * math.sin(a), 1.95), (.04, 0, 2.3)], .014) for a in (.6, 2.2, 3.7, 5.3)]; [rk(.13, (1.07 * math.cos(a), 1.07 * math.sin(a), 1.2), mat='StoneRough', tris=40) for a in (.6, 2.2, 3.7, 5.3)]
        def w(): a = rnd(0, 6.283); z = rnd(.05, 1.6); r = 1.2 - max(0, z - .8) * .62; return (r * math.cos(a), r * math.sin(a), z), (math.cos(a), math.sin(a), -.5)
        stalks(w); hay(1.45, 1.4, .16, (0, 0, 0), 30)
    if v == 2: # a long stack like a loaf, one end cut
        R = lambda x, f: [(x + rnd(-.03, .03), .85 * f * c * (1 + rnd(-.03, .03)), 1.55 * s * (.96 + .04 * f)) for c, s in ((-.92, 0), (-1, .25), (-1.0, .5), (-.78, .78), (-.4, .96), (0, 1.02), (.4, .96), (.78, .78), (1, .5), (1, .25), (.92, 0))]; loft([R(1.25, .8), R(1.05, .96), R(.5, 1), R(0, 1.03), R(-.5, 1), R(-.9, 1)], 'Hay', angle=80); bx((.5, 1.55, .34), (-1.12, 0, .17), mat='Hay', c=.04, wear=.04)
        stalks(lambda: ((rnd(-.9, 1.15), (s := pick(-1, 1)) * rnd(.4, .82), 1.2 * rnd(.05, 1) * (1.2 if s else 1)), (0, 0, 1)), 40); stalks(lambda: ((x := rnd(-.9, 1.1), (s := pick(-1, 1)) * .85, rnd(.1, .8)), (0, s, -.4)), 70); [log((x, -.98, .95), (x, 0, 1.66), .03, .03, 'BarkBirch', 6, n=1) or log((x, .98, .95), (x, 0, 1.66), .03, .03, 'BarkBirch', 6, n=1) for x in (-.55, .1, .75)]; log((-.85, -.75, 0), (-.7, -.72, 1.25), .02, .017, 'WoodPale', 6, n=1); hay(1.5, 1.1, .12, (0, 0, 0), 20)
    if v == 3: # sheaves that lean on each other
        for i in range(9):
            a = math.tau * i / 9 + rnd(-.1, .1); c, s = math.cos(a), math.sin(a); r = .62 if i % 2 else .72; b = Vector((c * r, s * r, 0)); t = Vector((c * .14, s * .14, 1.15 + rnd(-.08, .08))); rod([b, b.lerp(t, .3), b.lerp(t, .62), b.lerp(t, .8), t], [.17, .16, .09, .13, .2], 8, 'Straw', 'Straw', wob=.08); ring(.098, .016, b.lerp(t, .62), (math.degrees(.45) * -s, math.degrees(.45) * c, 0), 'Rope', 8, 4); straws(8, lambda t=t, c=c, s=s: (t + Vector((rnd(-.12, .12), rnd(-.12, .12), -.02)), (c * .4, s * .4, 1)), .2, .008, 'Straw')
        hay(1.0, 1.0, .08, (0, 0, 0), 24)
def split(p, L, r, ax=0, turn=0, mat='BarkOak'):
    """A split piece of firewood: one round side with bark, two flat ones."""
    q = [(0, 0)] + [(r * 1.5 * math.cos(a), r * 1.5 * math.sin(a)) for a in (.0, .38, .78, 1.18, 1.57)]; m = np.mean(q, 0); q = [((x - m[0]), (z - m[1])) for x, z in q]
    with at(p, (0, turn, 0)): prism(q, L, mat='WoodEnd', side=mat, angle=20); prism([(q[0][0] - .004, q[0][1] - .004), (q[1][0], q[1][1] - .004), (q[5][0] - .004, q[5][1])], L * .996, mat='WoodPale', angle=20)
def Woodpile(v):
    def row(w, h, L, y=0, r=.085, f=lambda x: 1, kinds=('BarkOak', 'BarkOak', 'BarkBirch')):
        z = r; i = 0
        while z < h:
            n = int(w / (2.05 * r)) - i % 2
            for k in range(n):
                x = -w / 2 + r + (i % 2) * r + 2.05 * r * k
                if z > h * f(x): continue
                p = (x + rnd(-.01, .01), y + rnd(-.03, .03), z); split(p, L * rnd(.93, 1.04), r * .92, turn=rnd(0, 360), mat=kinds[rng.randint(len(kinds))]) if rnd(0, 1) < .6 else log((p[0], p[1] - L / 2, z), (p[0], p[1] + L / 2, z), r * .98, r * .92, kinds[rng.randint(len(kinds))], 8, n=1)
            z += 1.8 * r; i += 1
    if v == 1: row(1.7, 1.0, .5); [log((s * .92, 0, 0), (s * .9, 0, 1.12), .045, .04, 'BarkOak', 7, n=1) for s in (-1, 1)]; [log((-.95, y, .0), (.95, y, .0), .05, .05, 'BarkOak', 7, n=1) for y in (-.15, .15)]
    if v == 2: # with a roof and a chopping block
        with at((-.15, .15, .0)): row(1.45, .9, .5, r=.09); [bm((x, y, 0), (x, y, 1.12 if y < 0 else 1.32), .07, .07, 'WoodOld', cuts=1) for x in (-.8, .8) for y in (-.27, .27)]; planks((-.95, -.48, 1.12), (.95, -.48, 1.12), (.95, .42, 1.4), (-.95, .42, 1.4), 6, 'WoodOld', .025, wild=1.4, cuts=0)
        log((.55, -.62, 0), (.55, -.62, .4), .2, .19, 'BarkOak', 12, n=1); [split((x, y, .06), .4, .08, turn=t) for x, y, t in ((.05, -.6, 20), (-.2, -.7, 200))]; [bx((.08, .02, .012), (.4 + rnd(-.3, .4), -.65 + rnd(-.2, .2), .01), (0, 0, rnd(0, 180)), 'WoodPale', c=0, cuts=0) for _ in range(10)]
    if v == 3: # long trunks in a pyramid between stakes
        for i, n in enumerate((4, 3, 2)):
            for k in range(n): r = .16 + rnd(-.015, .015); log((-1.15 + rnd(-.12, .12), -.5 + .165 * i + .33 * k, .16 + .285 * i), (1.15 + rnd(-.12, .12), -.5 + .165 * i + .33 * k, .16 + .285 * i), r, r * .88, ('BarkPine', 'BarkOak', 'BarkBirch')[(i + k) % 3], 11, .015)
        [log((x, s * .72, 0), (x, s * .7, .5), .04, .035, 'BarkOak', 6, n=1) for x in (-.7, .7) for s in (-1, 1)]
def CharcoalPile(v):
    if v == 1: # a covered pile that smolders
        lat([(1.3, -.02), (1.25, .3), (1.05, .75), (.72, 1.15), (.35, 1.38), (.2, 1.42), (.17, 1.3), (0, 1.28)], 18, mat='Soil', wob=.05, ragged=.04, angle=80)
        for i in range(16): a = i / 16 * math.tau + rnd(-.1, .1); log((1.42 * math.cos(a), 1.42 * math.sin(a), 0), (1.02 * math.cos(a), 1.02 * math.sin(a), .85), .055, .045, 'BarkBirch' if i % 3 else 'BarkOak', 7, n=1)
        [prism([(.07 * math.cos(a), .05 * math.sin(a)) for a in [k / 7 * math.tau for k in range(7)]], .1, mat='Ember', p=(1.17 * math.sin(b), -1.17 * math.cos(b), .42), turn=(-25, 0, math.degrees(b))) for b in (-.55, .1, .62, 2.6)]; [mound(.3, .24, .12, (1.1 * math.cos(a), 1.1 * math.sin(a), .5), 'Moss', 2, 9, .3) for a in (.4, 2.2, 3.9)]; ladder((.5, -1.3, 0), (.22, -.55, 1.3), .32, .025); mark('smoke', (0, 0, 1.45)); mark('fire', (0, 0, 1.3))
    if v == 2: # opened: coal, sacks and a rake
        mound(1.2, .95, .55, (0, .15, 0), 'Coal', 5, 18, .2); [rk(rnd(.1, .24), (rnd(-.95, .95), rnd(-.65, .75), rnd(.0, .3)), mat='Coal', tris=50) for _ in range(30)]
        for i in range(7): a = math.radians(20 + 22 * i); log((1.3 * math.cos(a), .2 + 1.05 * math.sin(a), 0), (.85 * math.cos(a), .2 + .72 * math.sin(a), .8 + rnd(-.15, .15)), .055, .045, 'BarkDead', 7, n=1)
        mound(.5, .35, .3, (.95, .5, .25), 'Soil', 3, 11, .25); sack((-.95, -.7, 0), .22, .52, 'LinenDirty', open='Coal'); sack((-.55, -.85, 0), .2, .46, 'LinenDirty'); log((.2, -1.0, .02), (.7, -.1, .75), .018, .015, 'WoodPale', 6, n=1); bx((.4, .05, .03), (.18, -1.02, .05), (0, 0, 28), 'WoodOld', cuts=0); [rod([(.18 + dx, -1.02 + dx * .5, .05), (.18 + dx, -1.02 + dx * .5, .0)], .008, 4, 'Iron') for dx in (-.15, -.05, .05, .15)]
def Rack(v):
    """2.4 wide, 1.5 high: to dry and store."""
    if v == 1: # for timber: boards and beams on arms
        for x in (-1.0, 1.0): [bm((x, y, 0), (x, y * .8, 1.5), .1, .09, 'WoodDark') for y in (-.24, .24)]; [bx((.09, .62, .08), (x, 0, z), mat='WoodDark', cuts=0) for z in (.16, .68, 1.18)]
        for z, k in ((.23, 0), (.75, 1), (1.25, 2)):
            if k == 0: [log((-1.2 + rnd(0, .06), -.14 + .27 * i, z + .1), (1.15 + rnd(-.05, .06), -.14 + .27 * i, z + .1), .105, .1, ('BarkPine', 'BarkOak')[i], 9, n=2) for i in range(2)]
            else: [bx((2.35 + rnd(-.15, .08), .16, .045), (rnd(-.05, .05), -.15 + .17 * i + rnd(-.01, .01), z + .02 + .052 * j), (0, 0, rnd(-1, 1)), ('WoodPale', 'WoodOak', 'WoodRed')[(i + j + k) % 3], c=.005, cuts=1) for i in range(3) for j in range(2) if rnd(0, 1) > .12]
    if v == 2: # fish and herbs on lines
        for x in (-1.1, 1.1): [log((x, s * .3, 0), (x + rnd(-.02, .02), -s * .05, 1.52), .035, .03, 'BarkBirch', 7, n=1) for s in (-1, 1)]
        log((-1.2, 0, 1.42), (1.2, 0, 1.4), .035, .03, 'BarkBirch', 7); [log((-1.15, s * .2, .55), (1.15, s * .2, .56), .026, .022, 'BarkBirch', 6) for s in (-1, 1)]; [rope([(-1.1, s * .1, 1.05), (1.1, s * .1, 1.05)], .008, sag=.04, sides=4) for s in (-1, 1)]
        for i in range(9): # split fish
            x = -.92 + .23 * i; z = 1.38
            with at((x, rnd(-.02, .02), z), (0, 0, rnd(-25, 25))): prism([(-.02, .0), (-.05, .06), (-.02, .03), (.02, .03), (.05, .06), (.02, 0), (.055, -.1), (.05, -.22), (.0, -.34), (-.05, -.22), (-.055, -.1)][::-1], .02, mat='Scales@light' if i % 3 else 'Scales@coat', angle=20)
        for i in range(8): x = -.95 + .27 * i; s = -1 if i % 2 else 1; [rod([(x, s * .1, 1.02), (x + dx, s * .1 + dy, .74)], [.008, .035], 5, 'Moss' if i % 3 else 'Hay') for dx, dy in ((-.03, 0), (.03, .02), (0, -.03))]
        hay(.95, .22, .12, (0, 0, .53), 26); [log((-1.05 + .3 * i, -.24, .52), (-1.05 + .3 * i, .24, .52), .014, .012, 'BarkBirch', 5, n=1) for i in range(8)]
    if v == 3: # frames with trays of fruit and mushrooms
        for x in (-1.12, 0, 1.12): [bm((x, y, 0), (x, y, 1.5 if x else 1.42), .07, .07, 'WoodOld') for y in (-.26, .26)]
        for j, z in enumerate((.3, .72, 1.14)):
            [bx((2.3, .035, .08), (0, y, z), (0, rnd(-.5, .5), 0), 'WoodOld', cuts=1) for y in (-.27, .27)]
            for k, x in enumerate((-.56, .56)):
                bx((1.02, .5, .012), (x, 0, z + .045), mat='Wicker', c=0, cuts=0); [bx((1.04, .025, .05), (x, y, z + .065), mat='WoodPale', c=0, cuts=0) for y in (-.25, .25)]; [bx((.025, .5, .05), (x + a, 0, z + .065), mat='WoodPale', c=0, cuts=0) for a in (-.51, .51)]
                for _ in range(16): lat([(0, 0), (.035, .008), (.045, .03), (.03, .05), (0, .055)], 7, (x + rnd(-.44, .44), rnd(-.2, .2), z + .05), (rnd(-20, 20), 0, 0), ('Glaze@accent', 'LeatherPale', 'Glaze@trim')[(j + k) % 3], angle=80)
        bx((2.5, .72, .03), (0, 0, 1.49), (2, 0, 0), 'WoodOld', c=.005, cuts=2, wear=.01)

W = 'Works'
run({'Bin': (W, Bin, 4), 'Granary': (W, Granary, 3), 'Shed': (W, Shed, 4), 'Stable': (W, Stable, 3), 'Coop': (W, Coop, 2), 'Beehives': (W, Beehives, 3), 'Trough': (W, Trough, 3), 'Haystack': (W, Haystack, 3), 'Woodpile': (W, Woodpile, 3), 'CharcoalPile': (W, CharcoalPile, 2), 'Rack': (W, Rack, 3)})
