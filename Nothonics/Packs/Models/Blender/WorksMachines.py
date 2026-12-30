"""Machines, wells and what belongs to mines: Crane, Mine, Well, Pump, Vent, Machine, gears, Winch, Lever, WallLever, Lift, Press, Millstone, Support, Rail, Minecart. bl.sh WorksMachines.py [Well:2 …]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from WorksKit import *

def crank(p, side=1, r=.22, mat='Iron', grip=.16):
    """A handle at the end of an axle along x."""
    with at(p, (0, 0, 0), (side, 1, 1)): rod([(0, 0, 0), (.05, 0, 0), (.06, 0, -r), (.07, 0, -r)], .014, 6, mat); rod([(.06, 0, -r), (.06 + grip, 0, -r)], .02, 7, 'WoodPale'); nailh((.06 + grip, 0, -r), (1, 0, 0), .02, mat)
def bolts(ps, out=(0, -1, 0), r=.018, mat='Iron'): [nailh(p, out, r, mat) for p in ps]
def strap(p, q, w=.06, t=.012, mat='Iron', n=2):
    """A flat iron on wood, with bolts, that looks to -y."""
    bm(p, q, w, t, mat, c=.003, cuts=0, wear=.002); p, q = Vector(p), Vector(q); bolts([p + (q - p) * ((i + .5) / n) - Vector((0, t / 2, 0)) for i in range(n)])

def Crane(v):
    if v == 1: # a mast with an arm, stays and a treadle drum
        for a in (0, 90): bx((2.3, .16, .16), (0, 0, .08 + (.02 if a else 0)), (0, 0, a + 45), 'WoodDark', c=.02, cuts=2)
        bm((0, 0, .1), (0, 0, 3.3), .2, .2, 'WoodOak', cuts=3, wear=.01, c=.025, taper=.85); [bm((.95 * math.cos(a), .95 * math.sin(a), .12), (.06 * math.cos(a), .06 * math.sin(a), 1.15), .1, .1, 'WoodDark', cuts=0) for a in [math.radians(45 + 90 * i) for i in range(4)]]
        with at((0, 0, 0), (0, 0, -22)):
            bm((-.75, 0, 3.12), (1.6, 0, 3.4), .16, .18, 'WoodOak', cuts=3, wear=.01, c=.02); bm((0, 0, 1.75), (1.05, 0, 3.25), .11, .11, 'WoodDark'); bm((0, 0, 2.3), (-.6, 0, 3.08), .09, .09, 'WoodDark', cuts=0); lat([(0, -.04), (.13, -.04), (.1, 0), (.13, .04), (0, .04)], 12, (1.5, 0, 3.24), (90, 0, 0), 'IronRust'); [bx((.2, .02, .24), (1.5, s * .06, 3.28), mat='Iron', c=.006, cuts=0) for s in (-1, 1)]
            rope([(1.62, 0, 3.2), (1.62, 0, 1.45)], .016); rope([(1.42, 0, 3.32), (.2, -.12, 2.4), (.05, -.34, .95)], .016)
            blk((.75, .5, .42), (1.62, 0, .92), (0, 4, 10), 'StoneCut', c=.03); [rope([(1.62 + s * .3, 0, 1.13), (1.62, 0, 1.47)], .014) for s in (-1, 1)]; [rope([(1.62 + s * .22, y1, z1), (1.62 + s * .22, y2, z2)], .014) for s in (-1, 1) for y1, z1, y2, z2 in ((-.26, .7, -.26, 1.13), (-.26, 1.13, .26, 1.14), (.26, .7, .26, 1.13))]
            with part('drum', (0, -.34, .85)): rod([(-.3, -.34, .85), (.42, -.34, .85)], .09, 10, 'WoodPale'); coil(.105, (-.12, -.34, .85), .016, 6, (0, 90, 0)); crank((.42, -.34, .85), 1, .3); crank((-.3, -.34, .85), -1, .3)
            for x in (-.24, .32): bm((x, -.34, .1), (x, -.34, 1.0), .08, .1, 'WoodDark', cuts=0); bm((x, -.34, .75), (x * .3, 0, .75), .06, .06, 'WoodDark', cuts=0)
        for i in range(5): rk((rnd(.2, .4), rnd(.2, .35), rnd(.15, .3)), ((-1.1, .85, 0), (-.8, 1.05, 0), (-1.2, -.6, 0), (.4, 1.1, 0), (-.95, .9, .2))[i], mat='RockGranite', tris=60)
    if v == 2: # two legs that lean, a winch between them, a block on a sledge
        for s in (-1, 1): log((s * 1.05, .45, 0), (s * .1, -.35, 3.35), .1, .08, 'BarkPine', 9, .02)
        log((0, 1.45, 0), (.02, -.3, 3.42), .085, .07, 'BarkPine', 9, .03); coil(.17, (0, -.36, 3.02), .02, 4, (12, 0, 0))
        with part('drum', (0, .16, 1.0)): rod([(-.86, .16, 1.0), (.86, .16, 1.0)], .085, 10, 'WoodPale'); coil(.1, (-.2, .16, 1.0), .017, 10, (0, 90, 0)); [bm((s * .6 - dx, .16 - dy, 1.0 - dz), (s * .6 + dx, .16 + dy, 1.0 + dz), .045, .045, 'WoodOld', cuts=0) for s in (-1, 1) for dx, dy, dz in ((0, .36, .1), (0, -.1, .36))]
        for s in (-1, 1): bx((.1, .16, .2), (s * .8, .2, 1.0), mat='WoodDark', cuts=0); ring(.1, .016, (s * .72, .18, 1.0), (0, 90, 0), 'Rope', 10, 4)
        rod([(0, -.4, 3.0), (0, -.4, 2.75)], .02, 6, 'Iron'); [bx((.04, .2, .3), (s * .06, -.4, 2.66), mat='WoodDark', c=.012, cuts=0) for s in (-1, 1)]; lat([(0, -.035), (.12, -.035), (.09, 0), (.12, .035), (0, .035)], 12, (0, -.4, 2.62), (0, 90, 0), 'WoodPale')
        rope([(0, -.52, 2.62), (0, -.5, 1.22)], .016); rope([(0, -.28, 2.62), (0, -.05, 1.9), (0, .1, 1.1)], .016); rod([(.0, -.5, 1.22), (.02, -.5, 1.1), (.07, -.5, 1.04), (.02, -.5, .98), (-.05, -.5, 1.02)], [.012, .014, .014, .012, .006], 6, 'Iron')
        for s in (-1, 1): bm((s * .34, -1.05, .1), (s * .34, .3, .1), .1, .14, 'WoodOld'); 
        [bx((.9, .12, .06), (0, y, .19), mat='WoodOld', cuts=0) for y in (-.85, -.45, -.05)]; blk((.72, .72, .5), (0, -.45, .48), (0, 0, 6), 'StonePale', c=.03); [rope([(sx * .32, -.45 + sy * .3, .73), (.0, -.5, 1.02)], .013) for sx in (-1, 1) for sy in (-1, 1)]
        ladder((.9, .75, 0), (.42, .02, 2.2), .36, .025); [rk(rnd(.15, .35), (rnd(.9, 1.35) * s, rnd(-.9, -.3), 0), mat='StonePale', tris=60) for s in (-1, 1) for _ in range(2)]
def Mine(v):
    """An entrance in the rock. Its back is at +y. One can step into 1 and 3, as far as the light goes; 2 is locked, 4 is boarded up."""
    if v in (1, 3): # what people bump into: the rock at both sides, behind and above
        import RoomKit; w = .62 if v == 1 else .76; y1 = .78 if v == 1 else .34; mark('door', (0, -1.6, 0)); RoomKit.store['in'] = ([], []); [sol((1.5 - w, y1 + .5, 2.6), (s * (1.5 + w) / 2, (y1 - .5) / 2, 1.3)) for s in (-1, 1)]; sol((3., .9 - y1 + .2, 2.6), (0, (.9 + y1) / 2 + .1, 1.3)); sol((3., y1 + .5, .7), (0, (y1 - .5) / 2, 2.55))
        for s in (-1, 1): # a lining of boards
            [bx((.05, y1 + .42, .255), (s * (w + .025), (y1 - .38) / 2, .13 + .27 * i), (rnd(-.7, .7), 0, 0), 'WoodOld', c=.005, cuts=1, wear=.008) for i in range(8)]; [bx((.1, .1, 2.16), (s * (w - .03), y, 1.08), mat='WoodDark', c=.012, cuts=1) for y in (y1 - .1,)]
        [bx((2 * w + .1, .2, .05), (0, -.36 + (y1 + .36) * (i + .5) / 5, 2.19), mat='WoodOld', c=.005, cuts=1) for i in range(5)]; bx((2 * w, .1, .12), (0, y1 - .1, 2.12), mat='WoodDark', c=.012, cuts=0)
        sheet_ = [(-w, y1, 0), (w, y1, 0), (w, y1, 2.2), (-w, y1, 2.2)]; add(sheet_, [(0, 1, 2, 3)], [(q[0], q[2]) for q in sheet_], 'Coal'); sheet_ = [(-w, -.4, .012), (w, -.4, .012), (w, y1, .012), (-w, y1, .012)]; add(sheet_, [(0, 1, 2, 3)], [q[:2] for q in sheet_], 'Soil')
    def rockface(seed, mat='RockCliff', w=1.55, h=3.2, back=.92, front=-.55):
        q = np.random.RandomState(seed); L = [] # stones around the hole, large ones below
        for s in (-1, 1): L += [((1.0, 1.15, 1.5), (s * 1.05, .3, 0)), ((.85, 1.1, 1.3), (s * 1.12, .34, 1.1)), ((.6, .7, .8), (s * 1.22, -.3, 0)), ((.9, 1.0, .9), (s * .95, .36, 2.0))]
        L += [((1.5, 1.05, .85), (0, .36, 2.3)), ((.9, .8, .6), (-.35, .42, 2.62)), ((.7, .7, .5), (.5, .4, 2.62))]
        for (a, b, c), (x, y, z) in L: rk((a * q.uniform(.95, 1.15), b * q.uniform(.95, 1.1), c * q.uniform(.95, 1.1)), (x + q.uniform(-.05, .05), y, max(0, z + q.uniform(-.06, .06))), (0, 0, q.uniform(0, 360)), mat, 170, .04 if z == 0 else 0)
    def hole(w=.78, h=2.05): prism([(-w, 0), (w, 0), (w, h), (-w, h)], .04, mat='Coal', p=(0, .3 if v != 3 else -.37, 0))
    if v in (1, 2, 4): rockface(v)
    if v in (2, 4): hole()
    if v == 1:
        for s in (-1, 1): log((s * .98, -.42, 0), (s * .88, -.38, 2.25), .14, .125, 'BarkOak', 10, .015); log((s * .74, -.2, 0), (s * .73, -.2, 2.24), .1, .09, 'BarkOak', 8)
        log((-1.32, -.4, 2.39), (1.34, -.4, 2.43), .15, .135, 'BarkOak', 10, .015); [bm((s * .9, -.42, 1.9), (s * .6, -.42, 2.32), .1, .1, 'WoodOld', cuts=0) for s in (-1, 1)]; [ring(.16, .016, (s * .89, -.39, 2.24 - .03 * k), (3, 0, 0), 'Rope', 12, 4) for s in (-1, 1) for k in range(3)]
        for x in (-.42, .42): bm((x, -.92, .06), (x, .74, .06), .05, .06, 'IronRust', cuts=1)
        for y in (-.75, -.3, .12, .5): bx((1.15, .14, .05), (0, y, .02), (0, 0, rnd(-3, 3)), 'WoodOld', cuts=0)
        rod([(1.02, -.6, 2.36), (1.02, -.62, 1.98)], .006, 4, 'Iron'); lat([(0, 0), (.06, 0), (.06, .02), (.045, .03), (.045, .14), (.065, .15), (.02, .2), (0, .2)], 8, (1.02, -.62, 1.78), mat='Iron'); lat([(.048, .035), (.05, .08), (.048, .135)], 8, (1.02, -.62, 1.78), mat='Glow@light'); mark('light', (1.02, -.62, 1.86)); [rk(rnd(.12, .28), (s * rnd(.75, 1.3), rnd(-.92, -.6), 0), mat='RockCliff', tris=50) for s in (-1, 1) for _ in range(3)]
    if v == 2: # with a gate of iron bars, stone jambs
        for s in (-1, 1): [blk((.36 + (.08 if i % 2 else 0), .5, .42), (s * (.98 + (.03 if i % 2 else 0)), -.36, .21 + .425 * i), mat='StoneCut', c=.03, rough=.02) for i in range(5)]
        blk((2.7, .54, .4), (0, -.36, 2.34), mat='StoneCut', c=.04, rough=.03, cuts=2); prism([(-.18, -.15), (.18, -.15), (.24, .3), (-.24, .3)], .62, mat='StoneDark', c=.03, p=(0, -.36, 2.33)); [bx((.04, .04, 2.05), (-.72 + .16 * i, -.2, 1.05), mat='IronRust', c=.006, cuts=0) for i in range(10)]; [bx((1.56, .02, .07), (0, -.23, z), mat='IronRust', c=.004, cuts=0) for z in (.3, 1.05, 1.85)]; bx((.03, .06, 2.06), (0, -.22, 1.05), mat='Iron', c=0, cuts=0); bx((.2, .07, .2), (.12, -.25, 1.05), mat='Iron', c=.012, cuts=0); chain((-.1, -.26, 1.12), (.12, -.29, 1.0), .07, .009, sag=.12); [rk(rnd(.15, .35), (s * rnd(.85, 1.3), rnd(-.92, -.72), 0), mat='RockCliff', tris=50) for s in (-1, 1) for _ in range(2)]
    if v == 3: # dug into a bank of soil, boarded sides, a turf roof
        def bank(u, w):
            a = math.pi * u; r = 1 + .06 * math.sin(a * 5 + 2); return (-1.62 * math.cos(a) * r * (1 - .1 * w), -.35 + 1.25 * w, max(-.04, 3.05 * math.sin(a) ** .55 * r * (1 - .72 * w ** 2.2)))
        surf(bank, 16, 6, 'Moss', angle=75); q = [bank(i / 16, 0) for i in range(17)]; A = [math.atan2(max(0, p[2]), p[0]) for p in q]; e = []
        for a in A: k = min(.8 / max(1e-6, abs(math.cos(a))), 2.2 / max(1e-6, math.sin(a))); e.append([k * math.cos(a), -.35, k * math.sin(a)])
        for x in (-.8, .8): e[min(range(17), key=lambda i: abs(A[i] - math.atan2(2.2, x)))] = [x, -.35, 2.2]
        add(q + e, [(i + 17, i + 18, i + 1, i) for i in range(16)], [(p[0], p[2]) for i in range(16) for p in (e[i], e[i + 1], q[i + 1], q[i])], 'Soil', 30.) # the soil around the hole
        for s in (-1, 1): bm((s * .92, -.5, 0), (s * .9, -.5, 2.2), .2, .2, 'WoodOld', c=.02, cuts=2, wear=.01); [bx((.5, .05, .28), (s * 1.24, -.42, .15 + .3 * i), (0, rnd(-2, 2), 0), 'WoodOld', cuts=0) for i in range(7 if s < 0 else 6)]
        bm((-1.3, -.5, 2.32), (1.32, -.5, 2.3), .22, .24, 'WoodOld', c=.025, cuts=3, wear=.012); [strap((s * .9, -.61, 2.0), (s * .9, -.61, 2.42), .07) for s in (-1, 1)]; planks((-1.45, -.92, 2.42), (1.45, -.92, 2.42), (1.45, -.3, 2.72), (-1.45, -.3, 2.72), 9, 'WoodOld', .03, wild=1.6, cuts=0); [bm((x, -.88, 2.38), (x, -.4, 2.55), .06, .07, 'WoodOld', cuts=0) for x in (-1.2, 0, 1.2)]
        [rk(rnd(.2, .45), (s * rnd(1.1, 1.4), rnd(-.85, -.55), 0), mat='RockGranite', tris=60) for s in (-1, 1) for _ in range(3)]; straws(30, lambda: (bank(rnd(.05, .95), rnd(.0, .7)), (0, -.3, 1)), .16, .008, 'Moss'); mound(.4, .3, .18, (-1.1, -.85, 0), 'Soil', 3, 10, .25)
    if v == 4: # fallen in and boarded up, one prop broken
        log((-.95, -.42, 0), (-.9, -.38, 2.22), .14, .13, 'BarkDead', 10, .02); log((.98, -.42, 0), (.92, -.36, 1.2), .14, .13, 'BarkDead', 10, .02); log((.7, -.55, 1.42), (.98, -.3, 2.25), .13, .12, 'BarkDead', 10, .02); log((-1.3, -.4, 2.36), (1.2, -.38, 2.22), .15, .13, 'BarkDead', 10, .03); [bx((2.0, .04, .22), (rnd(-.05, .05), -.58 - .02 * i, z), (0, r, 0), 'WoodOld', c=.006, wear=.008) for i, (z, r) in enumerate(((.55, 4), (1.0, -9), (1.55, 14)))]; bolts([(s * .88, -.62, z) for s in (-1, 1) for z in (.55, 1.02, 1.5)], r=.022)
        [rk((rnd(.3, .6), rnd(.3, .5), rnd(.25, .5)), (rnd(-.6, .6), rnd(-.3, .1), rnd(0, .25)), mat='RockCliff', tris=80) for _ in range(7)]; [rk(rnd(.12, .3), (rnd(-1.2, 1.2), rnd(-.95, -.7), 0), mat='RockCliff', tris=50) for _ in range(6)]
def Well(v):
    def bucket_(x, z, y=0, mat='WoodOak', top=1.75, r=.12):
        with part('bucket', (x, y, top)): rope([(x, y, top), (x, y, z + .4)], .013); bucket((x, y, z), r, .24, mat)
    def roller(z, x=.8, r=.07, side=1, mat='WoodPale', ends_=.1):
        with part('crank', (0, 0, z)): rod([(-x - ends_, 0, z), (x + ends_, 0, z)], r, 10, mat); coil(r + .012, (-.2, 0, z), .014, 9, (0, 90, 0)); crank((side * (x + ends_), 0, z), side, .24)
    if v == 1: # stone, a gabled roof of shingles
        courses(.86, .76, n=13, rows=3, t=.24, mats=['StoneCut', 'StoneRough', 'StoneCut'], miss=0); courses(.93, .12, .76, n=11, rows=1, t=.34, mat='StoneCut', c=.03); lat([(.66, .55), (0, .55)], 14, mat='Works_Water')
        for s in (-1, 1): bm((s * .8, 0, .7), (s * .8, 0, 2.25), .13, .13, 'WoodDark', cuts=2, c=.016); bm((s * .8, -.5, 2.06), (s * .8, .5, 2.06), .08, .09, 'WoodDark', cuts=0); [bm((s * .8, t * .5, 2.04), (s * .8, 0, 2.62), .08, .09, 'WoodDark', cuts=0) for t in (-1, 1)]; [bm((s * .8, 0, 1.75), (s * .8, t * .36, 2.02), .06, .06, 'WoodDark', cuts=0) for t in (-1, 1)]
        bm((-1.0, 0, 2.62), (1.0, 0, 2.62), .09, .1, 'WoodDark'); 
        for t in (-1, 1): shingles(*[(x * 1.08 * -t, y * t * -1, z) for x, y, z in ((1, .68, 1.93), (-1, .68, 1.93), (-1, 0, 2.66), (1, 0, 2.66))], 5, 10, 'WoodOld', .022) if t > 0 else shingles((-1.08, -.68, 1.93), (1.08, -.68, 1.93), (1.08, 0, 2.66), (-1.08, 0, 2.66), 5, 10, 'WoodOld', .022)
        [bm((-1.1, t * .07, 2.68), (1.1, t * .07, 2.68), .15, .03, 'WoodOld', roll=t * 45, cuts=1) for t in (-1, 1)]; roller(1.5); bucket_(.1, .98, top=1.44)
    if v == 2: # thatched, on round posts, field stones
        courses(.88, .8, n=11, rows=3, t=.28, mats=['StoneRough', 'StoneMossy', 'RockGranite'], rough=.035, c=.05, gap=.02); lat([(.64, .5), (0, .5)], 14, mat='Works_Water')
        for i in range(3): a = math.radians(90 + 120 * i); log((.78 * math.cos(a), .78 * math.sin(a), .6), (.74 * math.cos(a), .74 * math.sin(a), 2.0), .055, .05, 'BarkOak', 8, .015)
        ring(.76, .05, (0, 0, 1.98), mat='BarkOak', n=12, sides=6); cone(1.22, .82, 1.88, rows=3, sides=18, t=.13); log((-.66, -.02, 1.9), (.66, .38 - .4, 1.9), .045, .04, 'BarkOak', 7)
        with part('crank', (0, 0, 1.9)): lat([(0, -.03), (.13, -.03), (.1, 0), (.13, .03), (0, .03)], 12, (0, 0, 1.72), (0, 90, 0), 'WoodPale'); [bx((.02, .06, .28), (s * .05, 0, 1.78), mat='Iron', c=.004, cuts=0) for s in (-1, 1)]
        bucket_(0, .84, -.13, 'WoodOld', 1.72); rope([(0, .13, 1.72), (.05, .3, 1.2), (.1, .86, .85), (.25, .92, .4)], .013); coil(.14, (.4, -1.0, 0), .014, 3)
        rk((.5, .4, .25), (-.85, -.75, 0), mat='StoneMossy', tris=80)
    if v == 3: # of brick, wide, with an iron arch and lamp
        lat([(.88, 0), (.88, .1), (.82, .14), (.82, .7), (.6, .7), (.6, .4)], 24, mat='Brick', angle=30); courses(.92, .13, .68, n=12, rows=1, t=.34, mat='StonePale', c=.03); lat([(.61, .5), (0, .5)], 16, mat='Works_Water'); 
        P = curve([(-.8, 0, .7), (-.82, 0, 1.4), (-.7, 0, 2.1), (-.35, 0, 2.5), (0, 0, 2.62), (.35, 0, 2.5), (.7, 0, 2.1), (.82, 0, 1.4), (.8, 0, .7)], 4); rod(P, .034, 7, 'Iron'); rod([(-.79, 0, 1.68), (.79, 0, 1.68)], .02, 6, 'Iron')
        for s in (-1, 1): disc(.08, .05, (s * .8, 0, .8), 'Iron', 10); [rod([(s * .8 + 0, 0, 1.3 + .0)] + [(s * (.8 - .24 * t + 0 * t), 0, 1.3 + .38 * t + .06 * math.sin(6 * t)) for t in (.3, .6, 1)], .014, 5, 'Iron')]; rod([(s * (.2 - .12 * t) * 1, 0, 2.56 - .22 * math.sin(3.0 * t)) for t in (0, .25, .5, .75, 1)], .012, 5, 'Iron')
        lat([(0, -.02), (.03, 0), (.04, .06), (.015, .12), (0, .16)], 8, (0, 0, 2.62), mat='Brass'); roller(1.52, .7, .055, -1, 'WoodRed', .14); bucket_(.1, .95, top=1.46, r=.13); [rod([(s * .72, 0, 1.64), (s * .72, 0, 1.45)], .025, 6, 'Iron') for s in (-1, 1)]
    if v == 4: # square, with a long pole that swings
        for i in range(4):
            for s in (-1, 1): log((-.92, s * .7, .12 + .22 * i), (.92, s * .7, .12 + .22 * i), .1, .1, 'BarkPine', 9, n=2) if i % 1 == 0 else None; log((s * .7, -.92, .23 + .22 * i), (s * .7, .92, .23 + .22 * i), .1, .1, 'BarkPine', 9, n=2) if i < 3 else None
        bx((1.3, 1.3, .02), (0, 0, .5), mat='Works_Water', c=0, cuts=0); planks((-.95, -1.0, .92), (.95, -1.0, .92), (.95, -.5, .92), (-.95, -.5, .92), 1, 'WoodOld', .05)
        log((-1.05, .35, 0), (-.95, .3, 2.0), .1, .08, 'BarkOak', 9, .02); [log((-.95, .3, 1.9), (-.95 + .0, .3 + s * .22, 2.28), .05, .045, 'BarkOak', 7, n=1) for s in (-1, 1)]; rod([(-.95, .1, 2.14), (-.95, .5, 2.14)], .022, 6, 'Iron')
        with part('crank', (-.95, .3, 2.14)): log((-1.25, .42, 1.92), (.1, 0, 2.75), .075, .04, 'BarkBirch', 8, .01, 3); rk((.3, .24, .3), (-1.2, .4, 1.66), mat='StoneRough', tris=60); [ring(.1, .014, (-1.16 + .05 * k, .39, 1.96 + .03 * k), (0, 58, -17), 'Rope', 10, 4) for k in range(3)]
        with part('bucket', (.08, 0, 2.7)): rod([(.08, 0, 2.7), (.1, -.05, 1.4)], .014, 5, 'WoodPale'); bucket((.1, -.05, .98), .14, .27, 'WoodOak', fill='Works_Water')
    if v == 5: # old and broken: half the roof gone, moss, a bucket on its side
        courses(.88, .84, n=12, rows=3, t=.26, mats=['StoneMossy', 'StoneRough'], rough=.03, c=.04, miss=.3, gap=.018); lat([(.66, .3), (0, .3)], 14, mat='Mud'); [rk((.36, .3, .26), p, mat='StoneMossy', tris=70) for p in ((-.95, -.8, 0), (-.6, -1.02, 0), (1.05, -.4, 0))]
        bm((-.78, 0, .5), (-.82, .03, 2.25), .13, .13, 'WoodOld', cuts=2, wear=.012); bm((.78, 0, .5), (.8, -.02, 1.55), .13, .13, 'WoodOld', cuts=1, wear=.012, tap2=.4); bm((-.85, 0, 2.3), (.45, -.05, 2.02), .09, .1, 'WoodOld', cuts=2); [bm((-.82, 0, 1.75), (-.82, t * .4, 2.05), .06, .07, 'WoodOld', cuts=0) for t in (-1, 1)]; shingles((-1.05, -.6, 1.82), (.15, -.6, 1.6), (.15, 0, 2.18), (-1.05, 0, 2.42), 4, 5, 'WoodOld', .022, gone=.28, wild=1.3); shingles((.0, .6, 1.62), (-1.05, .6, 1.82), (-1.05, 0, 2.42), (.0, 0, 2.18), 4, 4, 'WoodOld', .022, gone=.4, wild=1.4)
        with part('crank', (0, 0, 1.4)): rod([(-.86, 0, 1.42), (.88, 0, 1.36)], .06, 9, 'WoodOld'); coil(.07, (-.1, 0, 1.39), .013, 5, (0, 92, 0)); crank((-.86, 0, 1.42), -1, .22, 'IronRust')
        with part('bucket', (.62, -.95, 0)): bucket((.62, -.95, .13), .13, .25, 'WoodOld', (90, 0, 30), up=False, iron='IronRust'); rope([(.66, -1.1, .13), (.85, -1.15, .01), (1.0, -.95, .015), (.8, -.8, .015)], .012)
def Pump(v):
    if v == 1: # iron, on a stone plate
        blk((.75, .75, .14), (-.05, 0, .07), mat='StoneCut', c=.02); lat([(0, .1), (.2, .1), (.2, .14), (.13, .2), (.11, .3), (.11, .82), (.14, .84), (.14, .9), (.125, .92), (.125, 1.12), (.15, 1.13), (.15, 1.18), (.08, 1.24), (0, 1.26)], 14, (-.05, 0, 0), mat='Iron'); bolts([(-.05 + .17 * math.cos(a), .17 * math.sin(a), .14) for a in (.8, 2.4, 3.9, 5.5)], (0, 0, 1), .02)
        rod(curve([(.03, 0, .72), (.2, 0, .76), (.32, 0, .72), (.36, 0, .6)], 4), [.045] * 12 + [.055], 9, 'Iron'); lat([(.03, 0), (.05, 0), (.05, .03), (.03, .03)], 9, (.36, 0, .57), mat='Brass')
        with part('lever', (-.17, 0, 1.12)): rod(curve([(.0, 0, 1.24), (-.16, 0, 1.2), (-.4, 0, 1.13), (-.62, 0, .85), (-.68, 0, .72)], 4), [.018] * 14 + [.024] * 3, 7, 'Iron')
        rod([(-.05, 0, 1.2), (-.05, 0, 1.4)], .016, 6, 'Steel'); bucket((.38, 0, 0), .15, .28, fill='Works_Water')
    if v == 2: # a hollow trunk with a wooden lever and a trough
        log((-.35, 0, 0), (-.35, 0, 1.2), .16, .14, 'BarkOak', 11, .0, 3); [hoop(r, .05, .01, (-.35, 0, z), 'IronRust', 11) for z, r in ((.3, .158), (.98, .15))]; rod([(-.24, 0, .78), (.05, 0, .72)], .05, 8, 'WoodPale', 'Coal'); bm((-.35, .0, 1.1), (-.35, 0, 1.42), .05, .12, 'WoodDark', cuts=0)
        with part('lever', (-.35, 0, 1.36)): bm((-.95, 0, 1.12), (.0, 0, 1.45), .05, .07, 'WoodOak', taper=.8); rod([(-.05, 0, 1.43), (-.12, 0, 1.0)], .012, 5, 'Iron')
        with at((.4, 0, 0)): prism([(-.42, .42), (-.34, .1), (.34, .1), (.42, .42)], .52, mat='WoodOld', side='WoodOld'); bx((.72, .42, .02), (0, 0, .425), mat='Works_Water', c=0, cuts=0); [bx((.04, .56, .1), (s * .4, 0, .4), mat='WoodOld', cuts=0) for s in (-1, 1)]; [bx((.84, .05, .1), (0, s * .25, .4), mat='WoodOld', cuts=0) for s in (-1, 1)]; [bx((.12, .5, .12), (x, 0, .06), mat='WoodDark', cuts=0) for x in (-.25, .25)]
    if v == 3: # brass and copper, with a wheel
        blk((.95, .7, .12), (0, 0, .06), mat='StoneDark', c=.02); [lat([(0, .12), (.13, .12), (.13, .16), (.1, .18), (.1, .74), (.13, .76), (.13, .8), (.05, .86), (0, .86)], 14, (x, .08, 0), mat='Copper') for x in (-.3, .02)]; [hoop(.1, .03, .012, (x, .08, z), 'Brass', 14) for x in (-.3, .02) for z in (.34, .58)]; rod(curve([(-.3, .08, .86), (-.28, .08, 1.0), (-.14, .08, 1.06), (0, .08, 1.0), (.02, .08, .86)], 4), .028, 7, 'Brass'); rod(curve([(.1, .05, .5), (.28, -.02, .52), (.4, -.1, .46), (.42, -.12, .34)], 4), .035, 8, 'Brass'); bm((.36, .12, .12), (.36, .12, .92), .06, .06, 'Iron', cuts=0)
        with part('lever', (.36, 0, .85)): wheel(.3, .035, 6, 'Iron', 'Brass', (.36, 0, .85), (0, 0, 90)); rod([(.36, -.05, 1.08), (.36, -.2, 1.08)], .018, 6, 'WoodRed')
        lat([(0, .0), (.075, .0), (.085, .02), (.085, .05), (.07, .07), (0, .07)], 12, (-.14, .02, 1.12), (70, 0, 0), 'Brass'); lat([(.07, 0), (0, 0)], 12, (-.14, -.045, 1.15), (70, 0, 0), 'Glass'); rod([(-.14, .08, 1.05), (-.14, .06, 1.12)], .015, 6, 'Brass'); lat([(0, .12), (.2, .12), (.24, .3), (.22, .3), (.18, .16), (0, .16)], 14, (.42, -.12, 0), mat='Copper'); bucket((.42, -.12, .0), .14, .26, 'WoodRed', fill='Works_Water')
def Vent(v):
    if v == 1: # boarded, with an iron grate on top
        for x in (-.46, .46):
            for y in (-.46, .46): bm((x, y, 0), (x, y, 1.38), .1, .1, 'WoodDark')
        for i in range(6): z = .13 + .225 * i; [bx((.9, .035, .21), (0, s * .47, z), (0, rnd(-1, 1), 0), 'WoodOld', c=.005, cuts=1) for s in (-1, 1)]; [bx((.035, .9, .21), (s * .47, 0, z), (rnd(-1, 1), 0, 0), 'WoodOld', c=.005, cuts=1) for s in (-1, 1)]
        bx((.88, .88, .02), (0, 0, 1.2), mat='Coal', c=0, cuts=0); [bx((1.1, .1, .07), (0, s * .5, 1.4), mat='WoodDark', cuts=1) for s in (-1, 1)]; [bx((.1, .9, .07), (s * .5, 0, 1.4), mat='WoodDark', cuts=0) for s in (-1, 1)]; [rod([(-.48 + .12 * i, -.48, 1.42), (-.48 + .12 * i, .48, 1.42)], .014, 5, 'Iron') for i in range(1, 8)]; [rod([(-.48, y, 1.405), (.48, y, 1.405)], .012, 5, 'Iron') for y in (-.24, 0, .24)]
    if v == 2: # a stone shaft with an iron cap that turns with the wind
        core(1.0, 1.0, .8, mat='StoneBlocks', w2=.92, d2=.92, caps=(False, False)); quoins2(1.0, 1.0, .8); core(1.08, 1.08, .1, (0, 0, .78), 'StoneCut', caps=(True, True), rough=.01); lat([(.3, .86), (.3, 1.1), (.34, 1.1), (.34, 1.14), (.24, 1.14), (.24, .9)], 14, mat='IronRust', angle=30); lat([(.23, 1.05), (0, 1.05)], 14, mat='Coal'); [bm((.3 * math.cos(a), .3 * math.sin(a), 1.05), (.3 * math.cos(a), .3 * math.sin(a), 1.32), .03, .02, 'Iron', cuts=0) for a in (.8, 2.4, 3.9, 5.5)]; lat([(0, 1.26), (.42, 1.26), (.44, 1.28), (.28, 1.4), (.05, 1.46), (.04, 1.52), (0, 1.54)], 14, mat='IronRust', angle=30)
    if v == 3: # a crooked wooden chute on beams, with a lid held open
        [bx((1.1, .14, .14), (0, s * .4, .07), mat='WoodDark') for s in (-1, 1)]
        with at((0, 0, .14), (0, 3, 6)): [planks(*q, 4, 'WoodOld', .035, wild=1.2, cuts=1) for q in (((-.45, -.45, 0), (.45, -.45, 0), (.4, -.4, 1.05), (-.4, -.4, 1.05)), ((.45, .45, 0), (-.45, .45, 0), (-.4, .4, 1.05), (.4, .4, 1.05)), ((.45, -.45, 0), (.45, .45, 0), (.4, .4, 1.05), (.4, -.4, 1.05)), ((-.45, .45, 0), (-.45, -.45, 0), (-.4, -.4, 1.05), (-.4, .4, 1.05)))]; bx((.78, .78, .02), (0, 0, .8), mat='Coal', c=0, cuts=0); [core(.95 - .06 * z, .95 - .06 * z, .06, (0, 0, z), 'IronRust', rough=0, caps=(True, True), rc=.01) for z in (.2, .8)]
        with at((0, .42, 1.17), (32, 0, 6)): planks((-.48, -.95, 0), (.48, -.95, 0), (.48, 0, 0), (-.48, 0, 0), 4, 'WoodOld', .035, cuts=0); [bx((.9, .06, .035), (0, y, .035), mat='WoodDark', cuts=0) for y in (-.75, -.2)]
        bm((.36, -.36, 1.1), (.34, -.34, 1.6), .03, .03, 'WoodPale', cuts=0)
def quoins2(w, d, h, rows=3):
    e = h / rows
    for sx in (-1, 1):
        for sy in (-1, 1):
            for i in range(rows): a, b = (.3, .18) if (i + (sx * sy > 0)) % 2 else (.18, .3); blk((a, b, e - .012), (sx * (w / 2 + .01 - .03 * i / rows - a / 2), sy * (d / 2 + .01 - .03 * i / rows - b / 2), e * (i + .5)), mat='StoneCut', c=.02)
def gauge(p, r=.09, turn=(90, 0, 0)):
    with at(p, turn): lat([(0, 0), (r, 0), (r * 1.08, r * .2), (r * 1.08, r * .5), (r * .9, r * .5), (r * .88, r * .35)], 12, mat='Brass'); lat([(r * .9, r * .36), (0, r * .36)], 12, mat='Parchment'); bx((r * .08, r * .9, .004), (0, r * .2, r * .4), (0, 0, 30), 'Iron', c=0, cuts=0)
def Machine(v):
    def base(w=1.9, d=1.5, m='StoneDark', h=.18): core(w, d, h, mat=m, caps=(False, True), rough=.012); [bolts([(s * (w / 2 - .1), t * (d / 2 - .1), h)], (0, 0, 1), .035) for s in (-1, 1) for t in (-1, 1)]
    def G(i, teeth, r, x, z, y=-.62, mat='Brass', style=1, axle=.5, deep=.07, turn=0):
        with part('gear%d' % i, (x, y, z)): gear(teeth, r, deep, mat, style=style, p=(x, y, z), turn=(0, turn, 0), hub='Iron' if mat != 'Iron' else 'Brass', detail=0); rod([(x, y, z), (x, y + axle, z)], .03, 7, 'Steel')
    if v == 1: # a cabinet of iron with a train of gears in front
        base(); core(1.5, .9, 1.25, (0, .1, .18), 'IronRust', rough=.006, caps=(True, True)); [bx((.09, .96, 1.27), (s * .72, .1, .82), mat='Iron', c=.012, cuts=0) for s in (-1, 1)]; [bx((1.56, .05, .09), (0, -.37, z), mat='Iron', c=.01, cuts=0) for z in (.26, 1.4)]; bolts([(-.65 + .163 * i, -.4, z) for i in range(9) for z in (.26, 1.4)], r=.022)
        G(1, 24, .42, -.22, .82, -.46, 'Brass', 1); G(2, 14, .245, .42, .97, -.46, 'Iron', 2, turn=6); G(3, 10, .175, .38, .56, -.46, 'Brass', 0, turn=0); lat([(.3, 0), (.32, .05), (.32, .5), (.22, .62), (.12, .66), (.12, .8), (.16, .8), (.16, .86), (.08, .86)], 16, (.35, .15, 1.43), mat='Copper'); [hoop(.32, .04, .012, (.35, .15, 1.43 + z), 'Brass', 16) for z in (.08, .4)]; rod(curve([(-.45, .2, 1.4), (-.45, .2, 1.75), (-.3, .2, 1.95), (-.1, .18, 1.9), (.1, .16, 1.75)], 4), .05, 8, 'Copper'); gauge((-.42, -.05, 1.62), .1); bx((.2, .1, .22), (-.42, .03, 1.52), mat='Iron', c=.01, cuts=0); mark('smoke', (.35, .15, 2.32))
        with part('lever', (.62, -.42, .3)): rod([(.62, -.42, .4), (.68, -.55, .95)], .016, 6, 'Steel'); ball(.035, (.68, -.55, .97), 'WoodRed', 8)
    if v == 2: # a sphere of rings on a pedestal: it follows the stars
        base(1.5, 1.4, 'StoneDark'); lat([(.55, .18), (.55, .28), (.42, .36), (.26, .46), (.2, .62), (.26, .74), (.42, .8), (.42, .9), (0, .9)], 10, mat='MarbleDark', angle=35); 
        with part('gear1', (0, 0, .94)), at((0, 0, .94), (90, 0, 0)): gear(24, .5, .06, 'Brass', style=1, detail=0)
        for i, (r, t, m) in enumerate(((.66, (90, 0, 20), 'Brass'), (.57, (60, 40, 0), 'Copper'), (.48, (25, -30, 60), 'Brass'))):
            with part('gear%d' % (i + 2), (0, 0, 1.62)), at((0, 0, 1.62), t): lat([(r - .035, -.022), (r, -.022), (r, .022), (r - .035, .022), (r - .035, -.022)], 28, mat=m, angle=30); [ball(.035, (r * math.cos(a) * .99, r * math.sin(a) * .99, 0), 'Steel', 6) for a in (0, 2.1 + i, 4.2)]; rod([(-r * .98, 0, 0), (-.13, 0, 0)], .01, 5, 'Steel'); rod([(r * .98, 0, 0), (.13, 0, 0)], .01, 5, 'Steel')
        ball(.15, (0, 0, 1.62), 'Glow@glow', 12, rows=7); [rod(curve([(s * .3, 0, .9), (s * .6, 0, 1.1), (s * .72, 0, 1.4), (s * .69, 0, 1.62)], 4), [.04] * 5 + [.03] * 8, 7, 'Bronze') for s in (-1, 1)]; mark('light', (0, 0, 1.62))
        with at((.5, -.52, .18)): bx((.3, .24, .5), (0, 0, .25), (0, 0, 0), 'Bronze', c=.02, cuts=0); gauge((-.0, -.12, .36), .08); 
    if v == 3: # a clockwork tower in a wooden frame with a weight and a drum
        base(1.7, 1.3, 'WoodDark', .16)
        for x in (-.72, .72):
            for y in (-.42, .42): bm((x, y, .1), (x * .92, y * .85, 2.12), .12, .11, 'WoodRed', cuts=2)
        for z in (.32, 1.18, 2.08): f = 1 - .08 * z / 2.1; [bx((1.6 * f, .09, .11), (0, s * .42 * f, z), mat='WoodRed', cuts=1) for s in (-1, 1)]; [bx((.09, .84 * f, .11), (s * .72 * f, 0, z), mat='WoodRed', cuts=0) for s in (-1, 1)]
        G(1, 24, .46, -.12, 1.52, -.12, 'Brass', 1, .3); G(2, 10, .19, .44, 1.17 + .02, -.12, 'Iron', 0, .3, turn=9); G(3, 14, .27, -.3, .84, -.12, 'Brass', 2, .3, turn=4); G(4, 10, .19, .13, .72, -.1, 'Iron', 0, .3)
        rod([(-.7, .18, .8), (.7, .18, .8)], .12, 12, 'WoodPale'); coil(.135, (-.3, .18, .8), .015, 9, (0, 90, 0)); rope([(.45, .3, .8), (.45, .3, .5)], .014); lat([(0, 0), (.1, 0), (.1, .22), (.03, .26), (0, .26)], 10, (.45, .3, .25), mat='IronRust')
        with at((0, 0, 2.14)): lat([(.27, 0), (.28, .02), (.22, .08), (.17, .2), (.12, .27), (.04, .3), (0, .31)][:7], 14, mat='Bronze'); ring(.05, .012, (0, 0, .33), (90, 0, 0), 'Iron', 8, 4)
    if v == 4: # a boiler lying down, with a flywheel
        base(1.9, 1.3, 'StoneCut', .16); 
        with at((0, .18, .82), (0, 90, 0)): lat([(0, -.78), (.2, -.76), (.36, -.68), (.42, -.58), (.42, .58), (.36, .68), (.2, .76), (0, .78)], 18, mat='Copper'); [hoop(.42, .06, .014, (0, 0, z), 'Brass', 18) for z in (-.55, -.2, .16, .5)]
        [core(.16, .6, .5, (x, .18, .14), 'Iron', rough=0, w2=.12, d2=.75) for x in (-.5, .5)]; lat([(.12, 0), (.1, .1), (.09, .85), (.14, .9), (.15, 1.02), (.1, 1.05), (.08, .9)], 12, (-.45, .22, 1.18), mat='Iron'); hoop(.1, .04, .014, (-.45, .22, 1.7), 'Brass', 12); lat([(0, 0), (.13, 0), (.14, .04), (.12, .14), (.05, .2), (.02, .27), (0, .28)], 12, (.15, .18, 1.22), mat='Brass'); gauge((-.2, -.27, .98), .11); gauge((.14, -.26, .92), .07); disc(.17, .05, (-.8, .18, .82), 'Iron', 12, (0, -90, 0))
        G(1, 24, .42, .5, .66, -.48, 'Iron', 1, .35); G(2, 10, .175, -.09, .56, -.48, 'Brass', 0, .35, turn=9); rod([(.5, -.53, .92), (.1, -.53, 1.05), (-.35, -.4, 1.02)], .018, 6, 'Steel'); rod([(-.35, -.42, 1.02), (-.62, -.3, 1.02)], .05, 9, 'Brass'); core(.5, .3, .28, (-.6, -.48, .14), 'Brick', rough=.008); prism([(-.12, 0), (.12, 0), (.12, .14), (0, .2), (-.12, .14)], .03, mat='Ember', p=(-.6, -.635, .18)); mark('smoke', (-.45, .22, 2.28)); mark('fire', (-.6, -.65, .28))
def GearLarge(v): gear(24, .9 - .099 * 0, .13, ('Iron', 'Brass', 'IronRust')[v - 1], style=(0, 1, 3)[v - 1], hub=('Brass', 'Iron', 'Bronze')[v - 1])
def GearMiddle(v): gear(14, .525, .13, ('Brass', 'Iron', 'BronzeGreen')[v - 1], style=(0, 2, 1)[v - 1], hub=('Iron', 'Brass', 'Iron')[v - 1])
def GearSmall(v): gear(10, .375, .13, ('Iron', 'Brass', 'IronRust')[v - 1], style=(0, 3, 2)[v - 1], hub=('Brass', 'Iron', 'IronRust')[v - 1])
def Winch(v):
    """On a wall: its back is at y = 0, the drum looks to -y. The origin is in the middle."""
    if v == 1:
        [bx((.19, .04, .62), (s * .0975, -.02, 0), mat='WoodOak', c=.006) for s in (-1, 1)]; [prism([(-.07, -.07), (.05, -.07), (.08, 0), (.05, .07), (-.07, .07)], .03, Matrix(((0, 1, 0, s * .15), (-1, 0, 0, -.14), (0, 0, 1, 0), (0, 0, 0, 1))), 'Iron', c=.004) for s in (-1, 1)]; bolts([(x, -.04, z) for x in (-.14, .14) for z in (-.26, .26)], r=.016)
        with part('drum', (0, -.17, 0)): rod([(-.135, -.17, 0), (.135, -.17, 0)], .055, 10, 'WoodPale'); coil(.066, (-.075, -.17, 0), .013, 5, (0, 90, 0)); crank((.165, -.17, 0), 1, -.16, grip=.12); rod([(-.17, -.17, 0), (.17, -.17, 0)], .016, 6, 'Iron')
        rope([(.03, -.235, 0), (.03, -.225, -.3), (.05, -.2, -.42)], .013)
    if v == 2:
        prism([(-.2, -.3), (.2, -.3), (.24, -.1), (.24, .1), (.2, .3), (-.2, .3), (-.24, .1), (-.24, -.1)], .03, mat='Iron', c=.006, p=(0, -.015, 0)); bolts([(x, -.03, z) for x in (-.17, .17) for z in (-.25, .25)], r=.02, mat='Brass'); [bx((.025, .22, .16), (s * .15, -.13, 0), mat='Iron', c=.006, cuts=0) for s in (-1, 1)]
        with part('drum', (0, -.17, 0)): rod([(-.14, -.17, 0), (.14, -.17, 0)], .05, 10, 'Steel'); [lat([(0, -.008), (.1, -.008), (.1, .008), (0, .008)], 14, (s * .1, -.17, 0), (0, 90, 0), 'Iron', angle=30) for s in (-1, 1)]; [ring(.066 + .004 * (i % 2), .014, (-.075 + .03 * i, -.17, 0), (0, 90, 0), 'Iron', 10, 4) for i in range(6)]; gear(14, .1, .025, 'Brass', style=2, p=(.19, -.17, 0), turn=(0, 0, 90), detail=0); crank((.21, -.17, 0), 1, -.17, grip=.11)
        chain((0, -.24, -.02), (0, -.24, -.42), .07, .008)
    if v == 3:
        bx((.44, .06, .16), (0, -.03, .16), mat='WoodDark', c=.012); bx((.44, .06, .16), (0, -.03, -.16), mat='WoodDark', c=.012); [bm((s * .16, -.04, .0), (s * .16, -.3, 0), .05, .1, 'WoodDark', cuts=0) for s in (-1, 1)]; [bm((s * .16, -.04, -.22), (s * .16, -.24, -.03), .045, .05, 'WoodDark', cuts=0) for s in (-1, 1)]; [bx((.06, .05, .46), (s * .16, -.03, 0), mat='WoodDark', cuts=0) for s in (-1, 1)]
        with part('drum', (0, -.21, 0)): rod([(-.24, -.21, 0), (.24, -.21, 0)], .05, 10, 'WoodPale'); coil(.062, (-.09, -.21, 0), .015, 6, (0, 90, 0)); [bm((x, -.21 - dy, -dz), (x, -.21 + dy * .0, dz * .0), .03, .03, 'WoodPale', cuts=0, taper=1) for x in (.24,) for dy, dz in ((.2, 0), (-.16, .0), (0, .2), (0, -.2))]
        rope([(.03, -.285, 0), (.02, -.28, -.35)], .015); rod([(.02, -.28, -.35), (.02, -.28, -.42), (.05, -.28, -.46), (.02, -.28, -.5), (-.02, -.28, -.46)], [.01, .01, .01, .009, .004], 5, 'Iron')
def Lift(v):
    """The platform hangs; corner guides reach to 4 m."""
    if v == 1: # iron chains, an iron floor
        with part('platform', (0, 0, 0)):
            planks((-1.1, -1.1, .07), (1.1, -1.1, .07), (1.1, 1.1, .07), (-1.1, 1.1, .07), 9, 'WoodOld', .05, cuts=1); [bx((2.4, .09, .1), (0, s * 1.13, .05), mat='Iron', c=.01, cuts=1) for s in (-1, 1)]; [bx((.09, 2.2, .1), (s * 1.13, 0, .05), mat='Iron', c=.01, cuts=1) for s in (-1, 1)]
            for sx in (-1, 1):
                for sy in (-1, 1): ring(.05, .014, (sx * 1.1, sy * 1.1, .14), (90, 0, 45), 'Iron', 8, 5); chain((sx * 1.1, sy * 1.1, .18), (sx * 1.1, sy * 1.1, 4.0), .17, .018)
            for sx in (-1, 1): bm((sx * 1.1, -1.05, 1.0), (sx * 1.1, 1.05, 1.0), .04, .04, 'Iron', cuts=0); [rod([(sx * 1.1, y, .1), (sx * 1.1, y, 1.0)], .014, 5, 'Iron') for y in (-.7, -.35, 0, .35, .7)]
    if v == 2: # a cage of wood in guides, ropes
        for sx in (-1, 1):
            for sy in (-1, 1): bm((sx * 1.12, sy * 1.12, 0), (sx * 1.12, sy * 1.12, 4.0), .13, .13, 'WoodDark', cuts=3, wear=.01)
        [bx((2.4, .12, .14), (0, s * 1.12, 3.9), mat='WoodDark') for s in (-1, 1)]; [bx((.12, 2.2, .14), (s * 1.12, 0, 3.9), mat='WoodDark') for s in (-1, 1)]; rod([(-1.1, 0, 3.75), (1.1, 0, 3.75)], .07, 10, 'WoodPale'); [lat([(0, -.05), (.18, -.05), (.14, 0), (.18, .05), (0, .05)], 14, (x, 0, 3.75), (0, 90, 0), 'WoodOak') for x in (-.5, .5)]
        with part('platform', (0, 0, 0)):
            planks((-.98, -.98, .09), (.98, -.98, .09), (.98, .98, .09), (-.98, .98, .09), 8, 'WoodOak', .05); [bx((2.0, .1, .09), (0, y, .045), mat='WoodDark') for y in (-.8, 0, .8)]; [bm((sx * .94, sy * .94, .1), (sx * .94, sy * .94, 2.3), .08, .08, 'WoodOak') for sx in (-1, 1) for sy in (-1, 1)]; [bx((1.96, .07, .08), (0, .94, z), mat='WoodOak', cuts=1) for z in (.6, 1.05, 2.3)]; [bx((.07, 1.9, .08), (s * .94, 0, z), mat='WoodOak', cuts=1) for s in (-1, 1) for z in (.6, 1.05, 2.3)]; bx((1.96, .07, .08), (0, -.94, 2.3), mat='WoodOak')
            for x in (-.5, .5): bx((.1, 1.95, .1), (x, 0, 2.38), mat='WoodDark'); rope([(x, -.0, 2.4), (x, -.18, 3.75)], .024); rope([(x, .18, 3.75), (x, .6, 4.0)], .02)
    if v == 3: # brass and iron: a round cage with a crown of gears
        with part('platform', (0, 0, 0)):
            lat([(0, 0), (1.12, 0), (1.18, .03), (1.18, .09), (1.12, .11), (0, .11)], 24, mat='Iron', angle=30); lat([(1.0, .112), (.8, .118), (.78, .112)], 24, mat='Brass'); lat([(.4, .112), (.3, .12), (0, .12)], 16, mat='Brass')
            for i in range(12):
                a = math.tau * (i + .5) / 12
                if abs(math.degrees(a) - 270) < 34: continue
                rod([(1.1 * math.cos(a), 1.1 * math.sin(a), .1), (1.1 * math.cos(a), 1.1 * math.sin(a), 2.35), (.7 * math.cos(a), .7 * math.sin(a), 2.75), (.2 * math.cos(a), .2 * math.sin(a), 2.9)], .02, 6, 'Iron')
            for z in (1.0, 2.35): P = [(1.1 * math.cos(math.radians(d)), 1.1 * math.sin(math.radians(d)), z) for d in range(-54, 235, 18)]; rod(P, .024, 6, 'Brass')
            lat([(.26, 2.84), (.26, 2.94), (.12, 3.0), (.06, 3.12), (0, 3.12)], 12, mat='Brass'); chain((0, 0, 3.1), (0, 0, 4.0), .2, .024)
        for a in (45, 135, 225, 315): c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); rod([(1.42 * c * .86, 1.42 * s * .86, 0), (1.42 * c * .86, 1.42 * s * .86, 4.0)], .045, 8, 'Iron'); [disc(.09, .06, (1.42 * c * .86, 1.42 * s * .86, z), 'Brass', 10) for z in (0, 2.0, 3.94)]
def Press(v):
    if v == 1: # a screw press for grapes
        blk((1.5, 1.2, .22), (0, 0, .11), mat='StoneCut', c=.03, cuts=2); lat([(0, .22), (.58, .22), (.6, .3), (.54, .3), (.52, .25), (0, .25)], 18, mat='StoneDark'); [bm((s * .72, 0, 0), (s * .72, 0, 1.95), .17, .2, 'WoodDark', cuts=2, c=.02) for s in (-1, 1)]; bx((1.85, .26, .26), (0, 0, 1.8), mat='WoodDark', c=.03, cuts=2, wear=.01); [bx((.05, .3, .2), (s * .86, 0, 1.8), mat='Iron', c=.006, cuts=0) for s in (-1, 1)]
        for i in range(18): a = math.tau * i / 18; bx((.03, .12, .72), (.44 * math.cos(a), .44 * math.sin(a), .64), (0, 0, math.degrees(a)), 'WoodOak', c=.006, cuts=0)
        [hoop(.462, .06, .012, (0, 0, z), 'Iron', 18) for z in (.4, .82)]; disc(.42, .1, (0, 0, .92), 'WoodOak', 14); bx((.8, .16, .12), (0, 0, 1.07), mat='WoodDark', cuts=0)
        with part('screw', (0, 0, 1.4)): rod([(0, 0, 1.1), (0, 0, 2.25)], .06, 10, 'WoodPale'); coil(.062, (0, 0, 1.16), .014, 8, mat='WoodPale', step=.1); bm((-.62, .06, 1.34), (.62, -.06, 1.34), .07, .07, 'WoodOak'); disc(.1, .12, (0, 0, 1.28), 'Iron', 10)
        surf(lambda u, w: (-.06 + .12 * u, -.56 - .2 * w, .3 - .06 * w - .03 * math.sin(math.pi * u)), 3, 1, 'StoneDark', .03, flip=True); bucket((0, -.82, 0), .17, .24, fill='Glaze@accent'); mound(.38, .38, .06, (0, 0, .86), 'Glaze@accent', 2, 12, .2)
    if v == 2: # a beam press for oil, with a hanging stone
        bm((-1.1, 0, 0), (-1.1, 0, 1.75), .2, .2, 'WoodOld', cuts=2, wear=.01); bm((-1.1, .0, .1), (-.7, 0, .1), .2, .16, 'WoodOld', cuts=0); [bx((.12, .7, .14), (-1.1, 0, .07), mat='WoodOld', cuts=0)]
        with part('beam', (-1.1, 0, 1.45)): log((-1.35, 0, 1.42), (1.3, 0, 1.72), .13, .1, 'BarkOak', 10, .02, 4)
        rod([(-1.1, -.2, 1.45), (-1.1, .2, 1.45)], .03, 7, 'Iron'); lat([(0, 0), (.5, 0), (.52, .05), (.52, .42), (.45, .44), (.43, .36), (0, .36)], 16, (-.3, 0, 0), mat='StoneRough', wob=.02); [lat([(0, 0), (.33, 0), (.36, .045), (.33, .09), (0, .09)], 14, (-.3 + rnd(-.015, .015), rnd(-.015, .015), .36 + .095 * i), mat='Wicker') for i in range(7)]; disc(.35, .1, (-.3, 0, 1.03), 'WoodOak', 14); bx((.2, .3, .28), (-.3, 0, 1.27), mat='WoodOak', cuts=0)
        rope([(1.15, 0, 1.75), (1.15, 0, .82)], .03); lat([(0, 0), (.22, 0), (.27, .06), (.27, .45), (.2, .52), (0, .54)], 10, (1.15, 0, .22), mat='StoneRough', wob=.04); [rope([(1.15 + .25 * s, 0, .3), (1.15 + .27 * s, 0, .6), (1.15 + .04 * s, 0, .85)], .018) for s in (-1, 1)]; bm((.7, .28, 0), (1.05, .05, 1.6), .08, .08, 'WoodOld', cuts=0); bm((.7, -.28, 0), (1.05, -.05, 1.6), .08, .08, 'WoodOld', cuts=0) ; bx((.1, .2, .06), (-.3, -.56, .32), mat='StoneRough', cuts=0); pot((-.3, -.8, 0), .16, .3, 'Terracotta'); [pot((x, y, 0), r, h, 'Terracotta') for x, y, r, h in ((-.72, -.72, .14, .4), (.3, -.62, .12, .34))]
def Millstone(v):
    def stone(r, h, mat, z=0, p=(0, 0), hole=.09): lat([(hole, z + h * .95), (hole, z), (r - .02, z), (r, z + .03), (r * .995, z + h - .03), (r - .03, z + h), (hole + .03, z + h), (hole, z + h * .95)][::1], 20, (*p, 0), mat=mat, wob=.008, angle=45); [bx((r - hole - .1, .025, .012), ((r + hole) / 2 * math.cos(a) + p[0], (r + hole) / 2 * math.sin(a) + p[1], z + h - .002), (0, 0, math.degrees(a) + 14), 'StoneDark', c=0, cuts=0) for a in [i / 9 * math.tau for i in range(9)]]
    if v == 1: # a hand mill: two stones and a spout, on a table of stone
        [blk((.3, .9, .5), (s * .42, 0, .25), mat='StoneRough', c=.03) for s in (-1, 1)]; blk((1.4, 1.2, .14), (0, 0, .57), mat='StoneCut', c=.03, cuts=2); stone(.55, .18, 'StoneRough', .64)
        with part('stone', (0, 0, .9)): stone(.5, .16, 'StoneRough', .825); rod([(.4, 0, .98), (.4, 0, 1.28)], .025, 7, 'WoodPale'); bx((.3, .06, .03), (0, 0, .985), mat='Iron', c=.006, cuts=0)
        mound(.09, .09, .06, (0, 0, .95), 'Hay', 2, 8, .1); surf(lambda u, w: (-.09 + .18 * u, -.5 - .22 * w, .68 - .05 * w + .03 * abs(2 * u - 1)), 4, 1, 'WoodOak', .02); sack((.12, -.82, 0), .19, .42, open='Linen'); sack((.62, -.68, 0), .2, .5)
    if v == 2: # worn ones, set aside against each other
        with at((-.1, .1, .0), (72, 0, 12)): stone(.72, .2, 'StoneRough', -.1, (0, .72))
        with at((.35, -.55, 0), (0, 0, 40)): stone(.6, .18, 'StoneMossy', 0); mound(.22, .16, .06, (.2, .1, .17), 'Moss', 2, 9, .3)
        blk((.4, .3, .22), (-.62, -.12, .1), (0, 0, 20), 'StoneRough', c=.03); [rk(rnd(.1, .2), (rnd(-.9, .9), rnd(-1.0, -.6), 0), mat='StoneRough', tris=40) for _ in range(4)]
def Support(v):
    if v == 1: # squared timber
        for s in (-1, 1): bm((s * .98, 0, 0), (s * .95, 0, 2.95), .28, .28, 'WoodDark', c=.022, cuts=3, wear=.012); bm((s * .84, 0, 2.3), (s * .42, 0, 2.94), .15, .15, 'WoodDark', cuts=0, c=.015); strap((s * .95, -.15, 2.7), (s * .95, -.15, 3.2), .1, .015, n=3); blk((.4, .34, .1), (s * .98, 0, .05), mat='StoneCut')
        bx((2.6, .32, .3), (0, 0, 3.1), mat='WoodDark', c=.025, cuts=3, wear=.014)
    if v == 2: # trunks
        for s in (-1, 1): log((s * 1.02, 0, 0), (s * .93, 0, 2.98), .16, .14, 'BarkOak', 11, .02, 4); [ring(.155, .017, (s * .94, 0, 2.72 + .034 * k), mat='Rope', n=12, sides=4) for k in range(4)]; bm((s * .9, .0, 2.2), (s * .45, 0, 2.95), .11, .11, 'WoodOld', cuts=0); [bm((s * .95, y, 2.9), (s * .95, y, 3.28), .03, .03, 'IronRust', cuts=0) for y in (-.16, .16)]
        log((-1.32, 0, 3.1), (1.32, 0, 3.12), .16, .14, 'BarkOak', 11, .02, 4); mound(.3, .22, .12, (1.0, 0, 0), 'Soil', 3, 10, .2); [rk(rnd(.1, .2), (x, y, 0), mat='RockDark', tris=40) for x, y in ((-1.1, -.12), (-.8, .1), (1.2, -.1))]
    if v == 3: # bending under its load, mended with a second beam
        bm((-1.0, 0, 0), (-.95, 0, 2.95), .26, .26, 'WoodOld', c=.02, cuts=3, wear=.014, bend=(.03, 0)); bm((1.02, 0, 0), (.94, 0, 2.93), .26, .26, 'WoodOld', c=.02, cuts=3, wear=.014, bend=(-.06, 0)); bar(2.6, .32, .28, 'WoodOld', Matrix.Translation((-1.3, 0, 3.12)) @ Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1))), c=.02, cuts=5, wear=.012, bend=(0, -.07)); bm((.3, -.02, 0), (.18, 0, 2.95), .15, .15, 'WoodPale', cuts=2); bx((.4, .24, .07), (.18, 0, 2.94), (0, 2, 0), 'WoodPale', cuts=0); bx((.1, .16, .06), (.3, -.04, .03), (0, 8, 0), 'WoodPale', cuts=0); [ring(.2, .02, (1.0, 0, 1.3 + .042 * k), (0, 0, 45), 'Rope', 8, 4) for k in range(4)]; bm((-.86, 0, 2.35), (-.45, 0, 2.95), .13, .13, 'WoodOld', cuts=0)
    if v == 4: # with a lantern and planks that hold back the roof
        for s in (-1, 1): bm((s * .97, .02, 0), (s * .97, .02, 2.9), .22, .24, 'WoodOak', c=.02, cuts=3, wear=.01); bm((s * .97, -.02, 1.98), (s * .97, -.02, 2.02), .3, .3, 'Iron', cuts=0, c=.008); bx((.5, .3, .16), (s * .85, .02, 2.92), mat='WoodOak', c=.03, cuts=0)
        bx((2.6, .26, .24), (0, .02, 3.12), mat='WoodOak', c=.02, cuts=3, wear=.01); [bx((rnd(2.3, 2.6), .11, .035), (0, -.12 + .12 * i, 3.255), (0, 0, rnd(-1, 1)), 'WoodOld', cuts=1) for i in range(3)]; rod([(.35, 0, 3.0), (.35, 0, 2.78)], .007, 4, 'Iron'); lat([(0, 0), (.075, 0), (.075, .025), (.055, .035)], 8, (.35, 0, 2.52), mat='Iron'); lat([(.055, .035), (.06, .1), (.055, .175)], 8, (.35, 0, 2.52), mat='Glow@light'); lat([(.055, .175), (.08, .18), (.03, .24), (0, .26)], 8, (.35, 0, 2.52), mat='Iron'); [rod([(.35 + .065 * math.cos(a), .065 * math.sin(a), 2.55), (.35 + .065 * math.cos(a), .065 * math.sin(a), 2.7)], .006, 4, 'Iron') for a in (.8, 2.4, 3.9, 5.5)]; mark('light', (.35, 0, 2.62))
def Rail(v):
    """Along y, 3 m; the rails are 0.9 m apart and fit end to end."""
    m = ('Iron', 'Steel', 'IronRust')[v - 1]
    for x in (-.45, .45):
        if v == 2: prism([(-.05, 0), (.05, 0), (.05, .015), (.012, .025), (.012, .06), (.03, .065), (.03, .085), (-.03, .085), (-.03, .065), (-.012, .06), (-.012, .025), (-.05, .015)], 3.0, Matrix.Translation((x, 0, .045)), m, angle=30)
        else: bm((x, -1.5, .092), (x, 1.5, .092), .07 if v == 1 else .06, .075, m, c=.006, cuts=4 if v == 3 else 1, wear=0 if v != 3 else .0)
    for i in range((4, 5, 4)[v - 1]):
        n = (4, 5, 4)[v - 1]; y = -1.5 + 3 * (i + .5) / n; t = rnd(-3, 3) * (1 if v != 2 else .3)
        if v == 3 and i == 2: bx((.7, .17, .07), (-.38, y, .025), (0, 3, t + 6), 'WoodOld', wear=.01); bx((.6, .16, .07), (.42, y + .02, .025), (0, -4, t - 5), 'WoodOld', wear=.01); continue
        bx((1.5 + rnd(-.05, .05), .2 if v != 2 else .16, .08), (rnd(-.02, .02), y, .025), (0, 0, t), ('WoodDark', 'WoodOak', 'WoodOld')[v - 1], c=.012, cuts=2, wear=.008, end='WoodEnd'); [nailh((x + s * .055, y + .03 * s, .066), (0, 0, 1), .02, 'IronRust') for x in (-.45, .45) for s in (-1, 1)]
    if v != 2: [rk(rnd(.05, .11), (rnd(-.8, .8), rnd(-1.45, 1.45), 0), mat='RockGranite', tris=40, flat=.2) for _ in range(9)]
    if v == 3: straws(30, lambda: ((rnd(-.7, .7), rnd(-1.4, 1.4), 0), (0, 0, 1)), .13, .007, 'Moss')
def Minecart(v):
    iron = ('Iron', 'Iron', 'Brass', 'IronRust')[v - 1]; box = ('WoodOak', 'IronRust', 'WoodDark', 'WoodOld')[v - 1]
    for x in (-.32, .32): bm((x, -.66, .27), (x, .66, .27), .08, .09, 'WoodDark' if v != 4 else 'WoodOld', cuts=1)
    for i, y in enumerate((-.4, .4)):
        rod([(-.5, y, .2), (.5, y, .2)], .025, 6, 'Steel'); [bx((.1, .12, .12), (s * .32, y, .21), mat='Iron', c=.01, cuts=0) for s in (-1, 1)]
        for k, s in enumerate((-1, 1)):
            x = s * .455; y_ = y
            with part('wheel%d' % (i * 2 + k + 1), (x, y, .2)), at((x, y_, .2 + (0 if not (v == 4 and i == 0 and k == 1) else 0)), (0, 0, 90 if s < 0 else -90)), at(turn=(90, 0, 0)):
                lat([(0, -.05), (.05, -.05), (.05, -.025), (.12, -.015), (.13, -.04), (.17, -.04), (.17, .015), (.2, .015), (.2, .035), (.05, .04), (.05, .055), (0, .055)], 16, mat='Iron' if v != 4 else 'IronRust', angle=30)
    B = lambda w, d, z: [(-w, -d, z), (w, -d, z), (w, d, z), (-w, d, z)]
    if v == 2: # of iron plates, rounded below
        R = lambda f, z, k=1.: [(x * f, y * k, z) for x, y in ((-.5, -.62), (0, -.63), (.5, -.62), (.5, 0), (.5, .62), (0, .63), (-.5, .62), (-.5, 0))]; loft([R(.55, .32, .8), R(.85, .42, .92), R(1.0, .6), R(1.08, .93, 1.05)], box, (True, False), angle=30); loft([R(1.04, .93, 1.02), R(.9, .62, .9)], 'Iron', (False, False), angle=30); [bx((1.12, .035, .06), (0, s * .655, .91), mat='Iron', c=.006, cuts=0) for s in (-1, 1)]; [bx((.035, 1.34, .06), (s * .545, 0, .91), mat='Iron', c=.006, cuts=0) for s in (-1, 1)]; [bolts([(s * .53 + s * .0, y, z)], (s, 0, .1), .018) for s in (-1, 1) for y in (-.5, -.17, .17, .5) for z in (.68, .82)]; bolts([(x, -.65, z) for x in (-.42, 0, .42) for z in (.66, .84)], r=.018)
    else:
        for i in range(4):
            z = .4 + .145 * i; f = 1 + .05 * i / 3
            if v == 4 and i == 3: bx((.72, .045, .13), (-.18, -.62 * f, z), (0, 0, 0), box, c=.006, wear=.01); bx((.045, 1.2, .135), (-.5 * f, 0, z), mat=box, c=.006); bx((1.0, .045, .135), (0, .62 * f, z), mat=box, c=.006); continue
            [bx((1.0 * f, .045, .14), (0, s * .62 * f, z), mat=box, c=.006, cuts=1) for s in (-1, 1)]; [bx((.045, 1.24 * f, .14), (s * .5 * f, 0, z), mat=box, c=.006, cuts=1) for s in (-1, 1)]
        bx((.98, 1.22, .04), (0, 0, .34), mat=box, cuts=0)
        for sx in (-1, 1):
            for sy in (-1, 1): bm((sx * .53, sy * .655, .32), (sx * .555, sy * .68, .93), .06, .012, iron, cuts=0, c=.003); bm((sx * .535, sy * .64, .32), (sx * .56, sy * .665, .93), .012, .06, iron, cuts=0, c=.003); bolts([(sx * .54, sy * .665, z) for z in (.42, .62, .84)], (0, sy, 0), .015)
        [bm((s * .54, y, .32), (s * .56, y, .92), .014, .07, iron, cuts=0, c=.003) for s in (-1, 1) for y in (-.0,)]
        if v != 4: [bx((1.12, .05, .04), (0, s * .655, .93), mat=iron, c=.005, cuts=0) for s in (-1, 1)]; [bx((.05, 1.34, .04), (s * .54, 0, .93), mat=iron, c=.005, cuts=0) for s in (-1, 1)]
    if v == 2: mound(.5, .6, .26, (0, 0, .72), 'OreIron', 3, 12, .25); [rk(rnd(.16, .3), (rnd(-.32, .32), rnd(-.42, .42), .8 + rnd(0, .06)), mat='OreIron', tris=60) for _ in range(14)]
    if v == 3: mound(.47, .58, .22, (0, 0, .72), 'RockDark', 3, 12, .25); [rk(rnd(.14, .26), (rnd(-.32, .32), rnd(-.42, .42), .8 + rnd(0, .06)), mat='OreGold' if i % 4 else 'Gold', tris=60) for i in range(15)]
    if v == 4: mound(.42, .5, .1, (.0, 0, .35), 'Soil', 3, 10, .2); straws(20, lambda: ((rnd(-.35, .35), rnd(-.45, .45), .4), (0, 0, 1)), .3, .009, 'Moss')
    for s in (-1, 1): bx((.16, .06, .12), (0, s * .7, .28), mat='Iron', c=.012, cuts=0)
    rod([(-.03, -.72, .28), (0, -.8, .26), (.04, -.78, .3)], .012, 5, 'Iron'); ring(.045, .01, (0, .76, .26), (0, 90, 0), n=8, sides=4)

def lever_arm(p, to, r=.02, mat='Iron', grip='WoodPale', knob=None):
    """The handle of a lever, the node `handle`, which turns around p: a rod from p to `to` with a grip at its end."""
    p, to = Vector(p), Vector(to); g = p + (to - p) * .78
    with part('handle', tuple(p)): rod([p, g], r, 8, mat); rod([g, to], r * 1.55, 8, grip); ball(r * 1.9, tuple(to), knob or mat, 8)
def Lever(v):
    """Stands on the floor, 0.5 wide. The node `handle` stands upright and turns around x at its foot: a game leans it back (+y) while nobody
    has pulled it, and to the front (-y) when somebody has."""
    if v == 1: # a block of oak with two cheeks of iron
        bx((.5, .34, .1), (0, 0, .05), mat='WoodOak', c=.012, cuts=2); [prism([(-.17, 0), (.17, 0), (.15, .1), (.08, .17), (-.08, .17), (-.15, .1)], .014, mat='Iron', c=.003, p=(s * .05, 0, .1), turn=(0, 0, 90)) for s in (-1, 1)]
        rod([(-.085, 0, .2), (.085, 0, .2)], .02, 8, 'Iron'); bolts([(x, y, .1) for x in (-.2, .2) for y in (-.12, .12)], out=(0, 0, 1), r=.018); lever_arm((0, 0, .2), (0, 0, 1.05))
    if v == 2: # two dressed stones with a slot between them, a handle of wood with a crossbar
        [blk((.17, .4, .24), (s * .135, 0, .12), mat='StoneCut', c=.02) for s in (-1, 1)]; blk((.1, .4, .08), (0, 0, .04), mat='StoneCut', c=.01); rod([(-.21, 0, .16), (.21, 0, .16)], .018, 8, 'IronRust')
        with part('handle', (0, 0, .16)): bm((0, 0, .1), (0, 0, .98), .06, .05, 'WoodDark', c=.01, cuts=1); [bx((.075, .065, .03), (0, 0, z), mat='IronRust', c=.003, cuts=0) for z in (.2, .9)]; rod([(-.1, 0, .98), (.1, 0, .98)], .024, 8, 'WoodPale')
    if v == 3: # all of iron: a plate, an arc to hold it, a knob of brass
        bx((.44, .3, .025), (0, 0, .0125), mat='Iron', c=.004, cuts=0); bolts([(x, y, .025) for x in (-.18, .18) for y in (-.11, .11)], out=(0, 0, 1), r=.02, mat='Brass'); [bx((.02, .1, .15), (s * .05, 0, .1), mat='Iron', c=.004, cuts=0) for s in (-1, 1)]; rod([(-.075, 0, .14), (.075, 0, .14)], .018, 8, 'Steel')
        A = [math.radians(a) for a in range(-60, 61, 15)]; rod([(.09, -.2, .02)] + [(.09, .27 * math.sin(a), .14 + .27 * math.cos(a)) for a in A] + [(.09, .2, .02)], .012, 6, 'Iron'); lever_arm((0, 0, .14), (0, 0, 1.0), .018, 'Steel', 'Steel', 'Brass')
def WallLever(v):
    """On a wall: its back is at y = 0 and the origin in its middle. The node `handle` points straight out (-y) and turns around x where it leaves
    the plate: a game lifts it while nobody has pulled it, and lowers it when somebody has."""
    if v == 1: # a board of oak with two cheeks of iron
        bx((.26, .04, .5), (0, -.02, 0), mat='WoodOak', c=.008, cuts=1); bolts([(x, -.04, z) for x in (-.09, .09) for z in (-.2, .2)], r=.016)
        [prism([(0, -.11), (-.09, -.05), (-.09, .05), (0, .11)], .014, mat='Iron', c=.003, p=(s * .045, -.04, 0), turn=(0, 0, 90)) for s in (-1, 1)]; rod([(-.07, -.09, 0), (.07, -.09, 0)], .016, 8, 'Iron'); lever_arm((0, -.09, 0), (0, -.56, 0), .018)
    if v == 2: # a plate of iron with two rails, a knob of brass
        prism([(-.13, -.27), (.13, -.27), (.16, -.21), (.16, .21), (.13, .27), (-.13, .27), (-.16, .21), (-.16, -.21)], .02, mat='Iron', c=.004, p=(0, -.01, 0)); bolts([(x, -.02, z) for x in (-.11, .11) for z in (-.21, .21)], r=.02, mat='Brass')
        [bx((.02, .07, .42), (s * .045, -.055, 0), mat='Iron', c=.004, cuts=0) for s in (-1, 1)]; rod([(-.07, -.065, 0), (.07, -.065, 0)], .015, 8, 'Steel'); lever_arm((0, -.065, 0), (0, -.52, 0), .016, 'Steel', 'Steel', 'Brass')
    if v == 3: # stones set into the wall with a slot between them, a handle of wood with a crossbar
        [blk((.14, .1, .48), (s * .115, -.05, 0), mat='StoneCut', c=.015) for s in (-1, 1)]; [blk((.37, .1, .1), (0, -.05, s * .29), mat='StoneCut', c=.015) for s in (-1, 1)]; bx((.1, .02, .48), (0, -.01, 0), mat='Coal', c=0, cuts=0); rod([(-.1, -.06, 0), (.1, -.06, 0)], .016, 8, 'IronRust')
        with part('handle', (0, -.06, 0)): bm((0, -.03, 0), (0, -.5, 0), .05, .045, 'WoodDark', c=.008, cuts=1); rod([(-.085, -.5, 0), (.085, -.5, 0)], .022, 8, 'WoodPale')

W = 'Works'
run({'Crane': (W, Crane, 2), 'Mine': (W, Mine, 4), 'Well': (W, Well, 5), 'Pump': (W, Pump, 3), 'Vent': (W, Vent, 3), 'Machine': (W, Machine, 4), 'GearLarge': (W, GearLarge, 3), 'GearMiddle': (W, GearMiddle, 3), 'GearSmall': (W, GearSmall, 3), 'Winch': (W, Winch, 3), 'Lift': (W, Lift, 3), 'Press': (W, Press, 2), 'Millstone': (W, Millstone, 2), 'Support': (W, Support, 4), 'Rail': (W, Rail, 3), 'Minecart': (W, Minecart, 4), 'Lever': (W, Lever, 3), 'WallLever': (W, WallLever, 3)})
