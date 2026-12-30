"""Camps, markets, fences and roads: Tent, MarketStall, Campfire, CookSpit, Watchtower, StoneWatchtower, Palisade, Fence, FenceGate, StoneFence, Posts, Pier, Cart, Wagon, Wheelbarrow, Fountain, Pond, Milestone, Signpost, Spikes, Bones, Skeleton, Cage, Stocks."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from WorksKit import *
import RoomKit
def front(x=0., y=-1.75):
    """One can go in: also writes the file with what people bump into."""
    if y is not None: mark('door', (x, y, 0))
    RoomKit.store['in'] = ([], [])
def leaning(x0, z0, x1, z1, y0, y1, t=.06):
    """A cloth or roof that slopes from side to side, to bump into."""
    if x0 > x1: x0, z0, x1, z1 = x1, z1, x0, z0
    hexa([(x0, y0, z0), (x1, y0, z1), (x1, y1, z1), (x0, y1, z0), (x0, y0, z0 + t), (x1, y0, z1 + t), (x1, y1, z1 + t), (x0, y1, z0 + t)])

def peg(p, d=(0, 0, 0)): p = Vector(p); log(p + Vector((0, 0, .1)) + Vector(d) * .1, p - Vector((0, 0, .05)), .016, .008, 'WoodPale', 5, n=1)
def Tent(v):
    """One can stand in 1, 2 and 5. 3 is laced up, 4 is a roof to lie under."""
    tent(v)
    if v == 1:
        reshape(lambda V: V * np.array([1.12, 1.1, 1.32])); front(-.1)
        for s in (-1, 1): leaning(s * 1.55, 0, s * .06, 2.9, -1.4, 1.4); sol((.4, .06, 1.0), (s * 1.3, -1.4, .5))
        RoomKit.poly_y([(-1.5, 0), (1.5, 0), (0, 2.9)], 1.4, 1.46)
        sol((.1, .1, 2.9), (0, 1.43, 1.45)); sol((.85, 1.75, .3), (.95, .25, .15))
    if v == 2:
        lift(.1, 1.25, .75); front(); n = 12
        for i in range(n):
            if i in (8, 9): continue
            a, b = math.tau * i / n, math.tau * (i + 1) / n; p = lambda r, q, z: (r * math.cos(q), r * math.sin(q), z); hexa([p(r, q, z) for z in (0, 2.3) for r, q in ((1.28, a), (1.36, a), (1.36, b), (1.28, b))])
        sol((.09, .09, 3.2), (0, 0, 1.6))
    if v == 4: front(-.6); hexa([(-1.3, -1.15, 2.1), (1.3, -1.15, 2.05), (1.25, 1.15, .78), (-1.25, 1.15, .8), (-1.3, -1.15, 2.2), (1.3, -1.15, 2.15), (1.25, 1.15, .88), (-1.25, 1.15, .9)]); sol((1.9, 1.0, .3), (0, .4, .15)); sol((.55, .45, .4), (.95, -.6, .2)); [sol((.08, .08, 2.2), (x, -1.15, 1.1)) for x in (-1.3, 1.3)]; hexa([(-1.3, 1.1, 0), (1.3, 1.1, 0), (1.3, 1.25, 0), (-1.3, 1.25, 0), (-1.3, 1.1, .8), (1.3, 1.1, .8), (1.3, 1.25, .8), (-1.3, 1.25, .8)])
    if v == 5:
        lift(.55, 1.25, .8); front(0, -2.0)
        for s in (-1, 1): sol((.06, 2.25, 2.1), (s * 1.34, 0, 1.05)); sol((.8, .08, 2.6), (s * .92, -1.12, 1.3)); sol((.07, .07, 2.3), (s * .64, -1.42, 1.15)); leaning(s * 1.43, 2.1, 0, 3.05, -1.22, 1.22)
        sol((2.7, .06, 2.2), (0, 1.12, 1.1)); sol((.66, .5, .36), (.97, .55, .18)); sol((.75, 1.2, .42), (-.93, .3, .21))
def tent(v):
    c = 'Canvas'
    if v == 1: # a ridge tent, open in front, with a band of color
        for y in (-1.3, 1.3): log((0, y, 0), (0, y, 2.3), .04, .035, 'BarkBirch', 8)
        log((0, -1.42, 2.22), (0, 1.42, 2.22), .035, .035, 'BarkBirch', 8)
        for s in (-1, 1):
            f = lambda u, w, s=s: (s * (.03 + 1.32 * w + .0), -1.28 + 2.56 * u, 2.24 - 2.2 * w - .12 * math.sin(math.pi * w) - .05 * math.sin(math.pi * u) * math.sin(math.pi * w) + .012 * math.sin(u * 25) * w); surf(f, 9, 6, c, .02, flip=s < 0)
            surf(lambda u, w, s=s: tuple(Vector(f(u, .02 + .16 * w, s)) + Vector((s * .012, 0, .012))), 9, 2, 'Cloth@main', flip=s < 0)
            surf(lambda u, w, s=s: (s * (1.28 * u * (.12 + .88 * w) + .01), 1.26 + .03 * math.sin(u * 8), 2.16 * (1 - w)), 5, 6, c, .015, flip=s > 0)
            surf(lambda u, w, s=s: (s * (.03 + 1.28 * w) * (.72 + .28 * u), -1.27 - .10 * math.sin(math.pi * u) - .06 * (1 - u) * w, 2.1 * (1 - w)), 5, 6, c, .015, flip=s < 0)
            for y in (-1.25, 0, 1.25): q = (s * 1.42, y * 1.08, 0); rope([(s * 1.33, y, .06), q], .008, sides=4); peg(q, (s, 0, 0))
        for y in (-1, 1): rope([(0, y * 1.38, 2.2), (.3 * y, y * 1.46, .04)], .009, sides=4)
        mound(.42, .82, .12, (.84, .2, 0), 'Straw', 3, 14, .15); bx((.68, 1.55, .06), (.83, .2, .12), mat='Wool@accent', c=.02, cuts=1, along='y'); rod([(.53, .85, .2), (1.08, .85, .2)], .08, 8, 'Wool@accent')
    if v == 2: # round, with a pointed roof and stripes, like at a fair
        R = 1.3; n = 12
        for i in range(n):
            a, b = math.tau * i / n, math.tau * (i + 1) / n; m = 'Cloth@main' if i % 2 else 'Cloth@light'; P = lambda t, r, z: ((1 - t) * r * math.cos(a) + t * r * math.cos(b), (1 - t) * r * math.sin(a) + t * r * math.sin(b), z)
            surf(lambda u, w: P(u, max(.03, 1.42 * (1 - w) ** 1.0), 1.55 + .85 * w - .14 * math.sin(math.pi * w)), 2, 5, m); surf(lambda u, w: P(u, 1.42 + .01, 1.55 - (.2 if i not in (8, 9) else .1) * w * (.55 + .45 * math.sin(math.pi * u))), 4, 1, m, .008, flip=True)
            if i not in (8, 9): surf(lambda u, w: P(u, R + .06 * (1 - w), 1.56 * w + .0), 2, 3, m)
        lat([(1.42 * (1 - w), 1.52 + .85 * w - .14 * math.sin(math.pi * w)) for w in (.97, .8, .6, .4, .2, .01)], n, mat='Cloth@light', angle=60)
        for i in range(n):
            if i not in (8, 9): a, b = math.tau * i / n, math.tau * (i + 1) / n; V = [(1.285 * math.cos(q), 1.285 * math.sin(q), z) for q, z in ((a, 1.54), (b, 1.54), (b, 0), (a, 0))]; add(V, [(0, 1, 2, 3)], [(0, 1.5), (.7, 1.5), (.7, 0), (0, 0)], 'Cloth@light')
        for a in (8, 10): q = math.tau * a / n; b = math.tau * 9 / n; surf(lambda u, w, q=q, s=1 if a == 10 else -1: ((R + .03 + .05 * math.sin(u * 14)) * math.cos(q - s * .42 * u * (1 - .55 * (1 - abs(w - .4)))), (R + .03 + .05 * math.sin(u * 14)) * math.sin(q - s * .42 * u * (1 - .55 * (1 - abs(w - .4)))), 1.5 * w), 6, 5, 'Cloth@accent', .012, flip=a == 10)
        rod([(0, 0, 0), (0, 0, 2.62)], .035, 8, 'WoodPale'); ball(.05, (0, 0, 2.64), 'Gold', 8); surf(lambda u, w: (.03 + .42 * u, .05 * math.sin(u * 6), 2.58 - .07 * u - (.18 - .13 * u) * w), 6, 1, 'Cloth@accent', .006)
        for i in range(0, n, 2): a = math.tau * (i + .0) / n; rope([(1.42 * math.cos(a), 1.42 * math.sin(a), 1.5), (1.46 * math.cos(a), 1.46 * math.sin(a), .03)], .008, sides=4); peg((1.45 * math.cos(a), 1.45 * math.sin(a), 0), (math.cos(a), math.sin(a), 0))
        disc(1.0, .02, (0, 0, 0), 'Carpet@accent', 16)
    if v == 3: # hides over poles that cross at the top
        n = 11; tips = []
        for i in range(n): a = math.tau * (i + .5) / n; q = Vector((-.16 * math.cos(a), -.16 * math.sin(a), 2.42 + rnd(-.1, .06))); log((1.3 * math.cos(a), 1.3 * math.sin(a), 0), q, .035, .022, 'BarkBirch', 6, .01)
        def skin(u, w):
            a = math.radians(-90 + 26 + 308 * u); f = 1 - w; r = .12 + 1.22 * f + .02 * math.sin(a * n) - .06 * math.sin(math.pi * f); return (r * math.cos(a), r * math.sin(a), .03 + 2.05 * w)
        surf(skin, 22, 6, 'LeatherPale@coat', .014); [surf(lambda u, w, a0=a0, w0=w0, s=s: tuple(Vector(skin(a0 + s * u, w0 + s * 1.7 * w + .01 * math.sin(u * 9))) * 1.012), 3, 3, m, .006) for a0, w0, s, m in ((.12, .15, .13, 'Leather'), (.45, .3, .11, 'FurBrown'), (.72, .12, .15, 'LeatherDark'), (.88, .42, .08, 'Leather'), (.3, .5, .1, 'LeatherPale@light'))]
        door_ = lambda u, w: ((.13 + 1.25 * (1 - w)) * math.cos(math.radians(-60 - 60 * u)), (.13 + 1.25 * (1 - w)) * math.sin(math.radians(-60 - 60 * u)) - .02 * math.sin(math.pi * u), .03 + 2.0 * w); surf(door_, 4, 6, 'Leather', .014, flip=True); [log(Vector(door_(.86, .1 + .15 * i)) + Vector((-.13, -.04, 0)), Vector(door_(.86, .1 + .15 * i)) + Vector((.13, -.04, .02)), .014, .01, 'WoodPale', 6, n=1) for i in range(5)] # shut, with pegs through the hides
        ring(.19, .02, (0, 0, 2.1), mat='Rope', n=10, sides=4); ring(.18, .02, (0, 0, 2.14), mat='Rope', n=10, sides=4)
        [rk(rnd(.14, .22), (1.4 * math.cos(a), 1.4 * math.sin(a), 0), mat='StoneRough', tris=40) for a in [math.tau * i / 11 for i in range(11)] if abs(a - 4.71) > .4]; bx((1.0, 1.6, .06), (.1, .2, .03), mat='FurBrown', c=.02, along='y')
    if v == 4: # a tilt on four poles, low at the back, with a bed of straw
        P = [(-1.3, -1.15, 2.4), (1.3, -1.15, 2.32), (1.25, 1.1, .75), (-1.25, 1.1, .8)]; [log((x, y, 0), (x, y, z + .12), .035, .03, 'BarkOak', 7) for x, y, z in P]; A = [Vector(p) for p in P]
        f = lambda u, w: tuple(A[0].lerp(A[1], u).lerp(A[3].lerp(A[2], u), w) + Vector((0, 0, -.22 * (4 * u * (1 - u)) * (.35 + math.sin(math.pi * w) * .65) + .02 * math.sin(u * 13 + w * 5)))); surf(f, 10, 8, c, .02); surf(lambda u, w: (-1.27 + 2.54 * u, 1.11 + .16 * w + .02 * math.sin(u * 17), .77 * (1 - w) - .12 * 4 * u * (1 - u) * (1 - w)), 9, 3, c, .015)
        surf(lambda u, w: tuple(Vector(f(.55 + .25 * u, .3 + .25 * w)) + Vector((0, 0, .012))), 3, 3, 'Linen', .004); surf(lambda u, w: tuple(Vector(f(.12 + .14 * u, .62 + .2 * w)) + Vector((0, 0, .012))), 2, 2, 'Cloth@main', .004)
        for (x, y, z), s in zip(P, (-1, 1, 1, -1)): q = (x + s * .14, y * 1.24, 0); rope([(x, y, z + .06), q], .009, sides=4); peg(q, (s, 0, 0))
        mound(.95, .55, .16, (0, .35, 0), 'Straw', 3, 14, .15); surf(lambda u, w: (-.75 + 1.3 * u, .02 + .7 * w, .19 + .04 * math.sin(u * 5) * math.sin(w * 3) - .1 * (2 * w - 1) ** 2), 7, 4, 'Wool@main', .03); rod([(.62, .1, .2), (.66, .62, .2)], .1, 8, 'Linen'); crate((.5, .4, .36), (.95, -.6, 0), (0, 0, 15), open=False); pot((.95, -.6, .4), .07, .14, 'Iron')
    if v == 5: # a large one of a captain: walls, a ridge, an awning over the door
        w, d, h = 1.32, 1.1, 1.35
        for s in (-1, 1):
            surf(lambda u, t, s=s: (s * (w + .02 * math.sin(u * 20)), -d + 2 * d * u, h * (1 - t)), 10, 3, c, .015, flip=s < 0)
            surf(lambda u, t, s=s: (s * 1.42 * t, -1.22 + 2.44 * u, 2.3 - .98 * t - .1 * math.sin(math.pi * t) - .03 * math.sin(math.pi * u)), 8, 5, 'Cloth@main', .015, flip=s < 0); surf(lambda u, t, s=s: (s * 1.43, -1.22 + 2.44 * u, 1.33 - .16 * t * (.6 + .4 * abs(math.sin(u * 8 * math.pi)))), 24, 1, 'Cloth@trim', .008, flip=s < 0)
            surf(lambda u, t, s=s: (s * (.54 + (w - .54) * u), -d - .03 * math.sin(u * 14), h * (1 - t) + (1 - t) * .85 * (1 - (.54 + (w - .54) * u) / 1.42)), 6, 5, c, .012, flip=s < 0); rod([(s * .64, -1.42, 0), (s * .64, -1.42, 1.5)], .028, 7, 'WoodPale'); ball(.04, (s * .64, -1.42, 1.52), 'Brass', 7)
            surf(lambda u, t, s=s: (s * (.54 + .12 * u * abs(math.sin(math.pi * (.15 + .7 * t)))), -d - .02 - .06 * u, 1.45 * (1 - t)), 3, 6, 'Cloth@accent', .015, flip=s < 0)
            for y in (-1.2, 1.2): q = (s * 1.46, y * 1.18, 0); rope([(s * 1.41, y, 1.33), q], .009, sides=4); peg(q, (s, 0, 0))
        surf(lambda u, t: (-w + 2 * w * u, d, h * (1 - t) + (1 - t) * .95 * (1 - abs(2 * u - 1) * w / 1.42)), 8, 3, c, .012, flip=False); surf(lambda u, t: (-.7 + 1.4 * u, -1.12 - .36 * t, 1.75 - .27 * t - .04 * math.sin(math.pi * t)), 5, 3, 'Cloth@main', .012, flip=True); surf(lambda u, t: (-.7 + 1.4 * u, -1.485, 1.47 - .13 * t * (.6 + .4 * abs(math.sin(u * 4 * math.pi)))), 12, 1, 'Cloth@trim', .008, flip=False)
        surf(lambda u, t: (.6 - 1.2 * u, -d + .01, 1.7 + t * (.57 - .66 * abs(.6 - 1.2 * u) + .02)), 6, 2, c, .012, flip=False) # the gable over the door
        for y in (-1.2, 1.2): rod([(0, y, 2.2), (0, y, 2.5)], .025, 7, 'WoodPale'); ball(.045, (0, y, 2.52), 'Brass', 8)
        log((0, -1.26, 2.31), (0, 1.26, 2.31), .035, .035, 'WoodPale', 7); bx((.66, 1.8, .015), (0, -.1, .012), mat='Carpet@accent', c=.004, along='y'); bx((.66, .5, .36), (.97, .55, .18), mat='WoodRed', c=.02, cuts=0); bx((.72, 1.7, .3), (-.94, .15, .15), mat='WoodDark', cuts=0); bx((.68, 1.66, .12), (-.94, .15, .36), mat='Linen', c=.04, cuts=0, along='y'); bx((.7, 1.1, .05), (-.94, -.1, .43), mat='Wool@accent', c=.02, cuts=0, along='y'); bx((.5, .28, .1), (-.94, .8, .46), mat='Linen', c=.04, cuts=0)
def goods(kind, x, z, w=1.0, d=.6, y=0):
    """Something to sell, within w x d around x, on z."""
    if kind == 'fish':
        crate((w * .9, d, .13), (x, y, z), mat='WoodPale', fill=None); bx((w * .84, d - .07, .02), (x, y, z + .08), mat='Snow', c=0, cuts=0)
        for i in range(9): prism([(.0, .03), (.03, 0), (.1, -.045), (.2, -.035), (.27, -.005), (.32, -.05), (.33, .05), (.27, .012), (.2, .045), (.1, .05)], .05, mat='Scales@light' if i % 3 else 'Scales@accent', c=.016, p=(x - w * .36 + w * .72 * (i % 5) / 4 + rnd(-.02, .02), y - d * .36 + (.02 if i < 5 else d * .4) + .1, z + .12 + .03 * (i // 5)), turn=(-90 + rnd(-8, 8), 0, 65 + rnd(-10, 10)))
    if kind == 'greens':
        for k, (cx, m) in enumerate(((x - w * .25, 'Glaze@accent'), (x + w * .25, 'Moss'))): basket((cx, y, z), w * .21, .16, fill='Soil'); [ball(rnd(.04, .055) * (1.3 if k else 1), (cx + rnd(-1, 1) * w * .12, y + rnd(-1, 1) * w * .12, z + .17 + rnd(0, .04)), m, 7, .85, 4) for _ in range(9)]
        [rod([(x - .05 + .035 * i, y - d * .42, z + .03), (x - .05 + .035 * i, y - d * .2, z + .035)], [.007, .022], 6, 'Terracotta') for i in range(5)]
    if kind == 'cloth':
        for i in range(5): rod([(x - w * .4 + .18 * i * w, y - d * .4, z + .07), (x - w * .4 + .18 * i * w, y + d * .4, z + .07)], .068, 9, ('Cloth@main', 'Wool@accent', 'Linen', 'Velvet@trim', 'Tartan@main')[i], 'WoodPale')
        for i in range(4): rod([(x - w * .31 + .18 * i * w, y - d * .38, z + .185), (x - w * .31 + .18 * i * w, y + d * .38, z + .185)], .064, 9, ('Velvet@accent', 'Cloth@trim', 'Wool@main', 'Linen')[i], 'WoodPale')
    if kind == 'pots': [pot((x + (q - 1.5) * w * .25 + rnd(-.02, .02), y - d * .28 + r * d * .5, z), rnd(.07, .1) * (1.15 if r else .9), rnd(.14, .2) * (1.4 if r else .9), ('Terracotta', 'Glaze@main', 'Clay', 'Glaze@trim')[(q + r) % 4], neck=rnd(.4, .75)) for q in range(4) for r in range(2)]
    if kind == 'bread': bx((w * .85, d * .9, .015), (x, y, z + .008), mat='Linen', c=0, cuts=0); [ball(rnd(.07, .085), (x + (i % 4 - 1.5) * w * .2, y + (i // 4 - .7) * d * .32, z + .06), 'LeatherPale@trim', 9, .62, 5) for i in range(8)]; [rod([(x - .16 + .05 * i, y + d * .3, z + .05), (x + .02 + .05 * i, y + d * .3, z + .3 + .02 * i)], [.022, .03], 7, 'LeatherPale@trim') for i in range(4)]
    if kind == 'cheese': [disc(.12, .09, (x - w * .3 + .27 * i, y + d * .15, z), 'Wax', 12, c=.02) for i in range(3)]; disc(.11, .08, (x - w * .15, y + d * .15, z + .09), 'Leather', 12, c=.02); [disc(.06, .05, (x - w * .3 + .15 * i, y - d * .25, z), 'Wax', 9, c=.012) for i in range(5)]
def Stall(v):
    """The counter looks to the front; goods on top, the seller stands behind it."""
    def table(w=2.7, z=.88, d=.8, y=-.5, m='WoodOak', skirt=None):
        planks((-w / 2, y - d / 2, z), (w / 2, y - d / 2, z), (w / 2, y + d / 2, z), (-w / 2, y + d / 2, z), 9, m, .04, cuts=0); bx((w, .04, .09), (0, y - d / 2 + .03, z - .06), mat='WoodDark'); bx((w, .04, .09), (0, y + d / 2 - .03, z - .06), mat='WoodDark'); [bm((sx * (w / 2 - .12), y + s * (d / 2 - .1), 0), (sx * (w / 2 - .12), y + s * (d / 2 - .1), z - .03), .08, .08, 'WoodDark', cuts=1) for sx in (-1, 1) for s in (-1, 1)]
        if skirt: surf(lambda u, w_: ((u - .5) * w * 1.0, y - d / 2 - .02 - .025 * math.sin(u * 40) * w_, z + .01 - (z - .12) * w_), 26, 2, skirt, .008, flip=True)
    def poles(front, back, m='WoodDark', r=.08, x=1.38): [bm((s * x, y, 0), (s * x, y, h), r, r, m, cuts=2) for s in (-1, 1) for y, h in ((-.95, front), (.95, back))]; [bx((2 * x + .16, .07, .08), (0, y, h - .06), mat=m, cuts=1) for y, h in ((-.95, front), (.95, back))]; [bm((s * x, -.95, front - .05), (s * x, .95, back - .05), .07, .07, m, cuts=0) for s in (-1, 1)]
    def awning(front, back, a='Cloth@main', b='Cloth@light', n=10, w=3.0, y0=-1.15, y1=1.05, sag=.1):
        for i in range(n):
            x0 = -w / 2 + w * i / n; m = a if i % 2 else b; surf(lambda u, t: (x0 + w / n * u, y0 + (y1 - y0) * t, front + (back - front) * t - sag * math.sin(math.pi * t) + .015 * math.sin(math.pi * u)), 2, 5, m, .01); surf(lambda u, t: (x0 + w / n * u, y0 - .005, front - .22 * t * (.45 + .55 * math.sin(math.pi * u))), 4, 1, m, .008, flip=True)
    if v == 1: poles(2.2, 2.55); awning(2.24, 2.58); table(skirt=None); goods('fish', -.85, .9, .9, .6, -.5); goods('fish', .1, .9, .9, .6, -.5); goods('greens', .95, .9, .75, .6, -.5); barrel((-.95, .5, 0), .26, .66, open=True, fill='Works_Water'); [rod([(x, -.95, 2.1), (x, -.95, 2.0)], .004, 4, 'Rope') or prism([(-.02, .0), (-.05, .06), (.05, .06), (.02, 0), (.055, -.1), (.0, -.32), (-.055, -.1)], .03, mat='Scales@light', c=.008, p=(x, -.95, 1.95)) for x in (-.6, -.35, -.1)]
    if v == 2: # on trestles, a peaked roof, vegetables in steps
        poles(1.95, 1.95, 'WoodOld'); bx((3.0, .08, .08), (0, 0, 2.5), mat='WoodOld'); [bm((s * 1.38, 0, 1.9), (s * 1.38, 0, 2.5), .07, .07, 'WoodOld', cuts=0) for s in (-1, 1)]; [surf(lambda u, t, s=s: (-1.5 + 3 * u, s * 1.15 * (1 - t), 1.97 + .57 * t - .06 * math.sin(math.pi * t) + .012 * math.sin(u * 19)), 12, 4, 'Cloth@accent' if s < 0 else 'Cloth@accent', .012, flip=s > 0) for s in (-1, 1)]; [surf(lambda u, t, s=s: (-1.5 + 3 * u, s * 1.155, 1.97 - .16 * t * (.5 + .5 * abs(math.sin(u * 9 * math.pi)))), 36, 1, 'Cloth@light', .008, flip=s < 0) for s in (-1, 1)]
        table(2.7, .62, .55, -.68, 'WoodOld'); table(2.7, .95, .45, -.2, 'WoodOld')
        for i, (m, r) in enumerate((('Glaze@accent', .05), ('Moss', .08), ('Glaze@trim', .05), ('Terracotta', .045))): x = -1.0 + .67 * i; crate((.6, .45, .15), (x, -.7, .64), mat='WoodPale'); mound(.27, .2, .1, (x, -.7, .72), m if m != 'Moss' else 'Moss', 2, 9, .2); [ball(r, (x + rnd(-.2, .2), -.7 + rnd(-.14, .14), .8 + rnd(0, .03)), m, 7, .9, 4) for _ in range(9)]
        for i, m in enumerate(('Clay', 'Glaze@accent', 'Hay')): basket((-.85 + .85 * i, -.2, .97), .2, .15, fill=m)
        sack((1.05, .55, 0), .2, .45, open='Clay'); sack((.65, .7, 0), .2, .5); [ball(.13, (-1.0 + .26 * i, -1.12, .1), 'Terracotta', 10, .75) for i in range(3)]
    if v == 3: # cloth and wool, hung up at the back
        poles(2.25, 2.4, 'WoodRed'); awning(2.28, 2.45, 'Cloth@trim', 'Cloth@main', 6, sag=.16); table(2.7, .85, .75, -.5, 'WoodRed', 'Velvet@accent'); goods('cloth', -.6, .87, 1.2, .62, -.5); goods('cloth', .72, .87, 1.0, .62, -.5)
        for i, m in enumerate(('Tartan@accent', 'Cloth@main', 'Carpet@accent', 'Wool@trim', 'Velvet@main')): x = -1.08 + .54 * i; surf(lambda u, t: (x + (u - .5) * .46, .93 + .025 * math.sin(u * 16) * t, 2.32 - 1.45 * t), 6, 5, m, .012, flip=True)
    if v == 4: # pots; the roof is of boards
        poles(2.1, 2.45, 'WoodOld'); planks((-1.5, -1.15, 2.12), (1.5, -1.15, 2.12), (1.5, 1.05, 2.5), (-1.5, 1.05, 2.5), 11, 'WoodOld', .025, wild=1.3, cuts=0); table(2.7, .8, .7, -.55, 'WoodOld'); goods('pots', -.7, .82, 1.2, .6, -.55); goods('pots', .65, .82, 1.2, .6, -.55); [bx((2.6, .28, .03), (0, .85, z), mat='WoodOld', cuts=1) for z in (1.0, 1.5)]
        [pot((-1.1 + .37 * i, .85, z + .015), rnd(.08, .11), rnd(.18, .3), ('Clay', 'Terracotta', 'Glaze@trim', 'Glaze@main')[(i + k) % 4], neck=rnd(.35, .7)) for k, z in enumerate((1.0, 1.5)) for i in range(7)]; [pot((x, y, 0), r, h, 'Terracotta', neck=.5) for x, y, r, h in ((-1.05, -1.05, .17, .5), (.95, -1.08, .14, .32), (.62, -1.15, .1, .22))]; [rope([(x, -1.0, 2.08), (x, -1.0, 1.8)], .005, sides=4) or pot((x, -1.0, 1.66), .06, .14, 'Glaze@main') for x in (-.7, 0, .7)]
    if v == 5: # a baker's cart with a half round tilt
        [wheel(.42, .06, 8, 'WoodRed', p=(s * 1.22, -.1, .42)) for s in (-1, 1)]; rod([(-1.2, -.1, .42), (1.2, -.1, .42)], .035, 7, 'WoodDark'); bx((2.1, 1.3, .06), (0, -.15, .72), mat='WoodRed', c=.01); [bx((2.1, .035, .24), (0, y, .86), mat='WoodPainted@main', cuts=1) for y in (-.8, .5)]; [bx((.035, 1.3, .24), (s * 1.04, -.15, .86), mat='WoodPainted@main', cuts=0) for s in (-1, 1)]; [bm((s * .9, -.7, 0), (s * .9, -.7, .7), .07, .07, 'WoodDark', cuts=0) for s in (-1, 1)]; [rod([(s * .75, .5, .72), (s * .7, 1.1, .8)], .03, 7, 'WoodPale') for s in (-1, 1)]
        planks((-1.05, -.85, .98), (1.05, -.85, .98), (1.05, -.2, 1.02), (-1.05, -.2, 1.02), 7, 'WoodPale', .03, cuts=0); goods('bread', -.5, 1.02, 1.0, .58, -.5); goods('cheese', .55, 1.02, .9, .55, -.5)
        for s in (-1, 1): [bm((s * 1.02, y, .75), (s * 1.02, y, 1.85), .05, .05, 'WoodDark', cuts=0) for y in (-.8, .5)]
        for i in range(8): surf(lambda u, t: (-1.18 + 2.36 * (i + u) / 8, -.15 - .85 * math.cos(math.pi * t), 1.82 + .62 * math.sin(math.pi * t) ** .8), 1, 9, 'Cloth@accent' if i % 2 else 'Cloth@light', .01, flip=False); surf(lambda u, t: (-1.18 + 2.36 * (i + u) / 8, -1.005, 1.82 - .16 * t * (.4 + .6 * math.sin(math.pi * u))), 4, 1, 'Cloth@accent' if i % 2 else 'Cloth@light', .008, flip=True)
        basket((1.0, -.95, 0), .2, .22, fill='LeatherPale@trim', handle=True); sack((-1.0, -.98, 0), .19, .44, open='Linen')
    if v == 6: # on the ground: a big sunshade, a carpet, baskets and jugs
        bx((2.7, 1.7, .02), (0, -.2, .012), mat='Carpet@accent', c=.004, cuts=1); rod([(.0, .35, 0), (.0, .3, 2.5)], .035, 8, 'WoodPale'); n = 10
        for i in range(n): a, b = math.tau * i / n, math.tau * (i + 1) / n; m = 'Cloth@main' if i % 2 else 'Cloth@light'; P = lambda t, r, z: ((1 - t) * r * math.cos(a) * 1.18 + t * r * math.cos(b) * 1.18, .3 + (1 - t) * r * math.sin(a) + t * r * math.sin(b), z); surf(lambda u, w: P(u, max(.02, 1.28 * (1 - w)), 2.02 + .5 * w - .05 * math.sin(math.pi * w)), 2, 4, m, .008); surf(lambda u, w: P(u, 1.285, 2.02 - .17 * w * (.45 + .55 * math.sin(math.pi * u))), 4, 1, m, .008, flip=True); rod([(0, .3, 1.75), (1.15 * 1.18 * math.cos(a), .3 + 1.15 * math.sin(a), 2.0)], .01, 4, 'WoodPale')
        [disc(.33, .4, (x, y, 0), 'WoodOak', 12) or None for x, y in ()]; bx((1.3, .6, .06), (-.55, -.35, .38), mat='WoodOak'); [bx((.06, .5, .36), (-.55 + s * .5, -.35, .18), mat='WoodDark', cuts=0) for s in (-1, 1)]; goods('cheese', -.55, .41, 1.2, .5, -.35)
        [basket((x, y, .02), r, h, fill=m) for x, y, r, h, m in ((.45, -.75, .22, .2, 'Glaze@trim'), (.95, -.65, .2, .24, 'Terracotta'), (.5, -.2, .2, .18, 'Hay'), (1.0, -.1, .23, .2, 'Clay'), (-1.05, -.92, .17, .16, 'Glaze@accent'))]; [pot((x, y, .02), r, h, m) for x, y, r, h, m in ((-.6, -.92, .11, .26, 'Terracotta'), (-.3, -.98, .09, .2, 'Glaze@main'), (.95, .4, .16, .46, 'Clay'), (-1.05, .45, .15, .4, 'Terracotta'))]; bx((.45, .45, .12), (-.3, .62, .07), mat='Velvet@accent', c=.05, cuts=0)
def Campfire(v):
    def ringof(n, r, s, mats=('StoneRough', 'RockGranite', 'StoneRough')):
        for i in range(n): a = math.tau * i / n + rnd(-.06, .06); q = s * rnd(.85, 1.15); rk((q, q * .85, q * .72), (r * math.cos(a), r * math.sin(a), 0), (rnd(-10, 10), rnd(-10, 10), rnd(0, 360)), mats[i % 3], 80, .12)
    def bed(r): mound(r, r, .08, (0, 0, 0), 'Coal', 3, 12, .3); mound(r * .55, r * .55, .11, (0, 0, .01), 'Ember', 3, 10, .4); [rk(rnd(.04, .09), (rnd(-r, r) * .7, rnd(-r, r) * .7, .04), mat='Ember' if i % 2 else 'Coal', tris=40) for i in range(12)]
    if v == 1: ringof(10, .56, .26); bed(.46); [log((.42 * math.cos(a), .42 * math.sin(a), .06), (.05 * math.cos(a + 2), .05 * math.sin(a + 2), .5), .05, .04, 'BarkDead' if i % 2 else 'BarkOak', 8, .01, cap='Coal') for i, a in enumerate([math.tau * k / 6 for k in range(6)])]
    if v == 2: bed(.5); [log((-.36, -.2 + .4 * i, .1), (.36, -.2 + .4 * i + .04, .1), .065, .06, 'BarkOak', 9) for i in range(2)]; [log((-.2 + .4 * i, -.34, .21), (-.17 + .4 * i, .34, .21), .06, .055, 'BarkDead', 9) for i in range(2)]; [log((-.3, -.14 + .28 * i, .31), (.3, -.14 + .28 * i, .31), .05, .045, 'BarkDead', 8, cap='Coal') for i in range(2)]; ringof(8, .6, .2, ('RockDark',) * 3); [log((x, y, .05), (x + .28, y + .1, .05), .045, .04, 'BarkBirch', 7, n=1) for x, y in ((.42, .5), (.4, .62))]
    if v == 3: # with a kettle on a tripod
        ringof(9, .52, .24); bed(.42); [log((.3 * math.cos(a), .3 * math.sin(a), .07), (-.2 * math.cos(a + .4), -.2 * math.sin(a + .4), .14), .045, .04, 'BarkDead', 7, cap='Coal') for a in (0, 1.2, 2.4, 3.9, 5)]; [log((.68 * math.cos(a), .68 * math.sin(a), 0), (-.05 * math.cos(a), -.05 * math.sin(a), 1.42), .028, .022, 'BarkBirch', 6, .01) for a in (.5, 2.6, 4.7)]; ring(.05, .014, (0, 0, 1.32), mat='Rope', n=8, sides=4); chain((0, 0, 1.3), (0, 0, .83), .08, .008); rod([(.16 * math.cos(a), 0, .6 + .23 * math.sin(a)) for a in [math.pi * i / 8 for i in range(9)]], .009, 5, 'Iron'); lat([(0, .32), (.1, .33), (.18, .42), (.19, .5), (.15, .59), (.175, .62), (.155, .62), (.14, .57)], 14, mat='Iron'); lat([(.145, .57), (0, .57)], 14, mat='Clay')
    if v == 4: # burned down, with logs to sit on
        ringof(11, .48, .2, ('RockDark', 'StoneRough', 'RockDark')); bed(.4); log((-.3, -.1, .08), (.32, .14, .12), .055, .035, 'BarkDead', 8, .02, cap='Coal'); log((-.12, .28, .07), (.2, -.26, .16), .045, .03, 'BarkDead', 8, .02, cap='Coal'); [rod([(.62 * math.cos(a), .62 * math.sin(a), 0), (.36 * math.cos(a), .36 * math.sin(a), .42)], .01, 5, 'WoodPale') or [ball(.035, (.62 * math.cos(a) * k, .62 * math.sin(a) * k, h), 'LeatherPale@trim', 6) for k, h in ((.62, .38), (.69, .3))] for a in (1.0, 1.35)]; mound(.62, .62, .03, (0, 0, 0), 'Soil', 2, 14, .2)
    mark('fire', (0, 0, .2)); mark('smoke', (0, 0, .7))
def CookSpit(v):
    mound(.5, .4, .07, mat='Coal', rings=3, sides=12, rough=.3); mound(.3, .22, .1, mat='Ember', rings=2, sides=9, rough=.4); [log((-.35 + .1 * i, -.2, .08), (-.2 + .1 * i, .22, .1), .04, .035, 'BarkDead', 7, n=1, cap='Coal') for i in range(5)]
    if v == 1:
        for s in (-1, 1): log((s * .72, 0, 0), (s * .7, 0, .82), .035, .03, 'BarkOak', 7); [log((s * .7, 0, .8), (s * .7 + 0, t * .1, .98), .022, .018, 'BarkOak', 6, n=1) for t in (-1, 1)]
        with part('spit', (0, 0, .88)):
            rod([(-.86, 0, .88), (.95, 0, .88), (.96, 0, .7), (1.06, 0, .7)], .014, 6, 'Iron'); rod([(-.3, 0, .88), (-.24, 0, .88), (-.1, 0, .885), (.1, 0, .88), (.24, 0, .87), (.31, 0, .88)], [.04, .1, .15, .155, .11, .03], 10, 'Leather'); [rod([(x, y * .1, .84), (x * 1.25, y * .16, .76), (x * 1.2, y * .13, .68)], [.05, .035, .018], 7, 'Leather') or ball(.024, (x * 1.19, y * .13, .67), 'Bone', 6) for x in (-.2, .2) for y in (-1, 1)]; [rod([(s * .42, -.05, .88), (s * .42, .05, .88)], .01, 4, 'Iron') for s in (-1, 1)]
        [rk(rnd(.16, .24), (.6 * math.cos(a), .48 * math.sin(a), 0), mat='StoneRough', tris=50, flat=.1) for a in [math.tau * i / 10 for i in range(10)]]; pot((.5, -.75, 0), .1, .18, 'Clay')
    if v == 2: # iron: a grate with pans, a hook with a kettle
        [bm((x, y, 0), (x, y, .52), .03, .03, 'Iron', cuts=0) for x in (-.45, .45) for y in (-.3, .3)]; [bx((.96, .03, .03), (0, y, .52), mat='Iron', c=0, cuts=0) for y in (-.3, .3)]; [rod([(-.42 + .105 * i, -.31, .54), (-.42 + .105 * i, .31, .54)], .009, 5, 'Iron') for i in range(9)]; lat([(0, .55), (.13, .55), (.16, .6), (.145, .6), (.12, .565), (0, .565)], 14, (-.2, -.05, 0), mat='Iron'); rod([(-.33, -.12, .59), (-.62, -.3, .63)], .012, 6, 'Iron'); [ball(.035, (-.2 + x, -.05 + y, .585), 'LeatherPale@trim', 7, .6) for x, y in ((-.05, .03), (.05, .02), (0, -.05))]
        bm((.72, .1, 0), (.72, .1, 1.35), .05, .05, 'Iron', cuts=0); rod([(.72, .1, 1.3), (.5, .1, 1.38), (.22, .1, 1.3)], .016, 6, 'Iron'); chain((.22, .1, 1.29), (.22, .1, 1.0), .07, .008); rod([(.22 + .13 * math.cos(a), .1, .82 + .18 * math.sin(a)) for a in [math.pi * i / 6 for i in range(7)]], .008, 5, 'Iron'); lat([(0, .57), (.09, .58), (.15, .66), (.155, .74), (.13, .82), (.145, .84), (.125, .84), (.118, .8)], 12, (.22, .1, 0), mat='Copper'); lat([(.12, .81), (0, .81)], 12, (.22, .1, 0), mat='Clay')
        for i in range(12): a = math.tau * i / 12; blk((.24, .16, .14), (.68 * math.cos(a), .55 * math.sin(a), .07), (0, 0, math.degrees(a) + 90), 'Brick', c=.012)
    mark('fire', (0, 0, .15)); mark('smoke', (0, 0, .6))
def Watchtower(v):
    """Open below: legs at x, y = 1.3; the floor is at 3.27, the roof reaches 6.75. One goes up by the ladder and steps through the gap in the rail."""
    watchtower(v); lift(4.3, 4.44, .9); front(y=None); k = 1 if v != 2 else -1; L = 1.3; F = 3.27
    with at(turn=(0, 0, 0 if v != 2 else 180)):
        mark('ladder1_a', (0, 2.4, 0), 0); mark('ladder1_b', (0, .85, F), 0); mark('door', (0, 2.7, 0)); hexa([(-.3, 1.9, 0), (.3, 1.9, 0), (.3, 2.0, 0), (-.3, 2.0, 0), (-.3, 1.5, 4.1), (.3, 1.5, 4.1), (.3, 1.6, 4.1), (-.3, 1.6, 4.1)]); [sol((.95, .14, 1.05), (s * .99, 1.42, F + .5)) for s in (-1, 1)]; sol((3.1, .14, 1.05), (0, -1.42, F + .5)); [sol((.14, 3., 1.05), (s * 1.42, 0, F + .5)) for s in (-1, 1)]
    sol((3.1, 3.1, .3), (0, 0, F - .15)); [sol((.24, .24, 5.5), (sx * L, sy * L, 2.75)) for sx in (-1, 1) for sy in (-1, 1)]
def watchtower(v):
    m = ('WoodDark', 'WoodOld', 'WoodOak')[v - 1]; L = 1.3 # (the third of peeled poles: on something so thin bark looks like a wall of stones)
    def leg(x, y, h, r=.2): bm((x, y, 0), (x, y, h), r, r, m, cuts=4, wear=.012, c=.022) if v != 3 else log((x, y, 0), (x, y, h), r * .55, r * .48, m, 10, .015, 4)
    [leg(sx * L, sy * L, 4.75 if v != 2 else 4.6) for sx in (-1, 1) for sy in (-1, 1)]; [blk((.42, .42, .16), (sx * L, sy * L, .05), mat='StoneRough', c=.03) for sx in (-1, 1) for sy in (-1, 1)]
    beam = (lambda p, q, r=.13: bm(p, q, r, r, m, cuts=1, wear=.008)) if v != 3 else (lambda p, q, r=.13: log(p, q, r * .5, r * .45, m, 8, .01))
    for s in (-1, 1): # braces above the heads of those who walk through
        beam((-1.5, s * L, 3.05), (1.5, s * L, 3.05), .16); beam((s * L, -1.5, 3.02 if v != 3 else 2.93), (s * L, 1.5, 3.02 if v != 3 else 2.93), .16)
        for t in (-1, 1): beam((t * L, s * L, 2.1), (t * .5, s * L, 3.0), .1); beam((s * L, t * L, 2.1), (s * L, t * .5, 2.95), .1)
    planks((-1.5, -1.5, 3.24), (1.5, -1.5, 3.24), (1.5, 1.5, 3.24), (-1.5, 1.5, 3.24), 12, 'WoodOld' if v != 1 else 'WoodOak', .06, wild=1.1, cuts=1)
    if v == 1: # boards around, a roof of shingles with four sides
        for s in (-1, 1): [bx((q, .04, .2), (x, s * 1.4, 3.42 + .23 * i), (0, rnd(-.4, .4), 0), 'WoodOak', cuts=1, wear=.007) for i in range(4) for q, x in ([(2.9, 0)] if s < 0 else [(.92, -.99), (.92, .99)])]; s > 0 and [bx((.09, .12, 1.0), (x, 1.4, 3.75), mat=m, cuts=0) for x in (-.5, .5)]; [bx((.04, 2.8, .2), (s * 1.4, 0, 3.42 + .23 * i), mat='WoodOak', cuts=1, wear=.007) for i in range(4)]
        [bx((q, .14, .07), (x, s * 1.4, 4.25), mat=m) for s, q, x in ((-1, 3.1, 0), (1, 1.0, -1.05), (1, 1.0, 1.05))]; [bx((.14, 2.8, .07), (s * 1.4, 0, 4.25), mat=m) for s in (-1, 1)]; [beam((-1.55, s * L, 4.8), (1.55, s * L, 4.8), .13) for s in (-1, 1)]; [beam((s * L, -1.55, 4.72), (s * L, 1.55, 4.72), .13) for s in (-1, 1)]
        for a in range(4):
            with at((0, 0, 0), (0, 0, 90 * a)): V = [Vector((-1.95, -1.95, 4.62)), Vector((1.95, -1.95, 4.62)), Vector((0, 0, 5.8))]; [add([tuple(q - Vector((0, 0, d))) for q in V], [f], [((-1.95, 0), (1.95, 0), (0, 2.3))[k] for k in f], 'WoodOld') for f, d in (((0, 1, 2), .03), ((2, 1, 0), .06))]; [shingles(V[0].lerp(V[2], i / 7), V[1].lerp(V[2], i / 7), V[1].lerp(V[2], (i + 1) / 7), V[0].lerp(V[2], (i + 1) / 7), 1, max(2, 12 - 2 * i + (i % 2)), 'WoodOld', .026) for i in range(7)]; bm(V[1] + Vector((0, 0, .05)), V[2] + Vector((0, 0, .03)), .13, .05, 'WoodOld', cuts=1)
        ball(.09, (0, 0, 5.85), m, 7, 1.2)
    if v == 2: # thatch, a railing with crosses
        for s in (-1, 1):
            for ax in (0, 1):
                with at(turn=(0, 0, 90 * ax)): way = ax == 0 and s < 0; [(bx((q, .1, .1), (x, s * 1.36, 4.2), mat=m), bx((q, .08, .09), (x, s * 1.36, 3.4), mat=m, cuts=1)) for q, x in ([(2.75, 0)] if not way else [(.92, -.92), (.92, .92)])]; [(bm((-1.3 + .87 * i, s * 1.36, 3.42), (-.43 + .87 * i, s * 1.36, 4.16), .07, .05, m, cuts=0), bm((-1.3 + .87 * i, s * 1.36, 4.16), (-.43 + .87 * i, s * 1.36, 3.42), .07, .05, m, cuts=0), bm((-.43 + .87 * i, s * 1.36, 3.3), (-.43 + .87 * i, s * 1.36, 4.2), .08, .08, m, cuts=0) if i < 2 else None) for i in range(3) if not (way and i == 1)]; way and bm((.44, s * 1.36, 3.3), (.44, s * 1.36, 4.2), .08, .08, m, cuts=0); beam((-1.5, s * L, 4.62), (1.5, s * L, 4.62), .13)
        cone(2.12, 1.28, 4.5, t=.2, rows=4, sides=20, n=90)
    if v == 3: # logs and hides, a fire basket on the roof edge, half open
        for s in (-1, 1): [log((a, s * 1.42, 3.4 + .2 * i), (b, s * 1.42, 3.4 + .2 * i), .1, .09, m, 8, .01) for i in range(4) for a, b in ([(-1.5, 1.5)] if s < 0 else [(-1.5, -.5), (.5, 1.5)])]; [log((s * 1.42, -1.5, 3.5 + .2 * i), (s * 1.42, 1.5, 3.5 + .2 * i), .1, .09, m, 8, .01) for i in range(4)]
        [log((-1.6, y, z), (1.6, y, z), .08, .07, m, 8, .01) for y, z in ((-1.3, 4.78), (1.3, 4.78), (0, 5.5))]; [log((s * 1.3, 0, 4.7), (s * 1.3, 0, 5.5), .07, .06, m, 7) for s in (-1, 1)]; [log((s * L, -1.4, 4.7), (s * L, 1.4, 4.7), .07, .065, m, 7) for s in (-1, 1)]
        for s in (-1, 1): [log((x, s * 1.95, 4.5), (x, -s * .12, 5.66), .045, .04, 'BarkBirch', 6, n=2) for x in (-1.5, -.75, 0, .75, 1.5)]; surf(lambda u, w, s=s: (-1.75 + 3.5 * u, s * 1.95 * (1 - w), 4.58 + 1.05 * w - .05 * abs(math.sin(u * math.pi * 4)) + .02 * math.sin(w * 11 + u * 3)), 16, 6, 'LeatherPale@coat' if s < 0 else 'Leather', .02, flip=s > 0)
        for (x, w), mm in zip(((.2, .2), (.62, .45), (.4, .6)), ('Leather', 'FurBrown', 'LeatherDark')): surf(lambda u, t: (-1.75 + 3.5 * (x + .16 * u), -1.95 * (1 - w - .25 * t) - .015, 4.6 + 1.05 * (w + .25 * t) + .0), 3, 3, mm, .012)
        rod([(1.45, -1.45, 4.3), (1.62, -1.62, 4.75)], .03, 6, 'Iron')
    ladder((.0, 1.95 if v != 2 else -1.95, 0), (.0, 1.55 if v != 2 else -1.55, 4.1), .5, .035, .3)
def StoneWatchtower(v):
    """Four stone piers with an arch on each side, so that one walks through below as between the legs of the timber one; a wooden top with its floor at 3.3.
    The ladder stands before the right pier, not in an arch. 1: dressed stone, battlements and shingles; 2: field stones and thatch; 3: an old one, mended with boards."""
    F = 3.3; L = 1.19; r = .86; z0 = 1.56; body, trim = (('StoneBlocks', 'StoneCut'), ('StoneRubble', 'StoneRough'), ('StoneBlocksMossy', 'StoneMossy'))[v - 1]; wood = ('WoodDark', 'WoodOak', 'WoodOld')[v - 1]
    for sx in (-1, 1):
        for sy in (-1, 1):
            core(.64, .64, 3.06, (sx * L, sy * L, 0), body, .62, .62, rough=.012 if v == 1 else .025, seg=.3, caps=(False, True)); blk((.76, .76, .24), (sx * L, sy * L, .1), mat=trim, c=.03); blk((.7, .7, .12), (sx * L, sy * L, z0), mat=trim, c=.02)
            sol((.72, .72, 3.0), (sx * L, sy * L, 1.5))
    for q in range(4):
        with at(turn=(0, 0, 90 * q)):
            A = [math.pi * i / 10 for i in range(11)]; prism([(-(r + .1) * math.cos(a), z0 + (r + .1) * math.sin(a)) for a in A] + [(.96, 3.06), (-.96, 3.06)], .5, mat=body, p=(0, -L - .03, 0))
            for i in range(9): a, b = [math.pi * k / 9 for k in (i, i + 1)]; R = r + (.3 if i == 4 else .24); prism([(R_ * math.cos(t), z0 + R_ * math.sin(t)) for R_, t in ((r, a + .01), (R, a + .01), (R, b - .01), (r, b - .01))], .58 + rnd(-.02, .02), mat=trim, c=.018, p=(0, -L - .03, 0))
            n = 5
            for i in range(n): blk((3.16 / n - .015, .34, .17), (-1.58 + 3.16 * (i + .5) / n, -1.42, 3.14), mat=trim, c=.02)
    planks((-1.5, -1.5, F - .03), (1.5, -1.5, F - .03), (1.5, 1.5, F - .03), (-1.5, 1.5, F - .03), 12, 'WoodOld' if v != 1 else 'WoodOak', .06, wild=1.1, cuts=1); [bm((x, -1.3, 3.13), (x, 1.3, 3.13), .14, .14, wood, cuts=1) for x in (-.7, 0, .7)]
    # The breastwork: open where the ladder comes up, x from .72 to 1.28 at the front
    runs = lambda q: [(-1.5, .7), (1.3, 1.5)] if q == 0 else [(-1.24, 1.24)] if q % 2 else [(-1.5, 1.5)]
    for q in range(4):
        with at(turn=(0, 0, 90 * q)):
            for a, b in runs(q):
                l = b - a; sol((l, .26, 1.0), ((a + b) / 2, -1.37, F + .5))
                if v == 3 and q in (1, 2): # it fell down there: a rail of beams instead
                    [bm((a, -1.37, z), (b, -1.37, z), .1, .08, 'WoodOak', cuts=1) for z in (F + .45, F + .92)]; [bm((x, -1.37, F - .05), (x, -1.37, F + 1.0), .1, .1, 'WoodOak', cuts=1) for x in np.linspace(a + .1, b - .1, 4)]; [rk((.3, .22, .2), (a + l * k, -1.36, F), mat='StoneMossy', tris=60) for k in (.15, .6)]; continue
                for row in range(3):
                    n = max(1, round(l / .5)); e = [a + l * (i + (.25 if row % 2 and 0 < i < n else 0)) / n for i in range(n + 1)]
                    [blk((y - x - .012, .26 + rnd(-.02, .02), .255), ((x + y) / 2, -1.37, F + .13 + .265 * row), mat=trim if v != 1 or (row + i) % 3 == 0 else 'StoneRough', c=.02) for i, (x, y) in enumerate(zip(e, e[1:]))]
                if v == 1 and l > 1: n = 3 if q else 2; [blk((.46, .28, .3), (a + l * (i + .5) / n, -1.37, F + .95), mat=trim, c=.02) for i in range(n)]
                elif l > 1: bm((a, -1.37, F + .83), (b, -1.37, F + .83), .3, .07, wood, cuts=2)
    [bm((sx * 1.2, sy * 1.2, F - .05), (sx * 1.2, sy * 1.2, 5.62), .15, .15, wood, cuts=2, wear=.008) for sx in (-1, 1) for sy in (-1, 1)]
    for s in (-1, 1): bm((-1.5, s * 1.2, 5.6), (1.5, s * 1.2, 5.6), .14, .14, wood, cuts=1); bm((s * 1.2, -1.5, 5.5), (s * 1.2, 1.5, 5.5), .14, .14, wood, cuts=1); [bm((s * 1.2, t * 1.2, 5.0), (s * 1.2, t * .7, 5.46), .08, .08, wood, cuts=0) for t in (-1, 1)]; [bm((t * 1.2, s * 1.2, 5.0), (t * .7, s * 1.2, 5.52), .08, .08, wood, cuts=0) for t in (-1, 1)]
    if v == 1:
        for a in range(4):
            with at(turn=(0, 0, 90 * a)): V = [Vector((-1.85, -1.85, 5.5)), Vector((1.85, -1.85, 5.5)), Vector((0, 0, 6.85))]; [add([tuple(q - Vector((0, 0, d))) for q in V], [f], [((-1.85, 0), (1.85, 0), (0, 2.3))[k] for k in f], 'WoodOld') for f, d in (((0, 1, 2), .03), ((2, 1, 0), .06))]; [shingles(V[0].lerp(V[2], i / 7), V[1].lerp(V[2], i / 7), V[1].lerp(V[2], (i + 1) / 7), V[0].lerp(V[2], (i + 1) / 7), 1, max(2, 12 - 2 * i + (i % 2)), 'WoodOld', .026) for i in range(7)]; bm(V[1] + Vector((0, 0, .05)), V[2] + Vector((0, 0, .03)), .13, .05, 'WoodOld', cuts=1)
        ball(.09, (0, 0, 6.9), wood, 7, 1.2)
    if v == 2: cone(2.08, 1.35, 5.42, t=.2, rows=4, sides=20, n=90)
    if v == 3:
        for s in (-1, 1): planks((s * 1.8, s * -1.95, 5.38), (s * -1.8, s * -1.95, 5.38), (s * -1.8, 0, 6.35), (s * 1.8, 0, 6.35), 13, 'WoodOld', .035, wild=1.4, cuts=1); bm((s * 1.2, 0, 5.55), (s * 1.2, 0, 6.28), .1, .1, wood, cuts=0); bm((-1.85, s * .09, 6.4), (1.85, s * .09, 6.4), .2, .035, 'WoodOak', roll=s * 27, cuts=1); [bm((x, s * 1.9, 5.36), (x, 0, 6.29), .08, .08, wood, cuts=0) for x in (-1.3, 0, 1.3)]
        straws(40, lambda: ((pick(-1, 1) * rnd(.85, 1.5), pick(-1, 1) * 1.56, 0), (0, 0, 1)), .16, .008, 'Moss')
    ladder((1.0, -1.98, 0), (1.0, -1.62, 4.3), .44, .035, .3); front(y=None)
    with at(turn=(0, 0, 180)): mark('ladder1_a', (-1.0, 2.4, 0), 0); mark('ladder1_b', (-1.0, .85, F), 0); mark('door', (0, 2.7, 0)); hexa([(-1.25, 1.93, 0), (-.75, 1.93, 0), (-.75, 2.03, 0), (-1.25, 2.03, 0), (-1.25, 1.57, 4.3), (-.75, 1.57, 4.3), (-.75, 1.67, 4.3), (-1.25, 1.67, 4.3)])
    sol((3.1, 3.1, .3), (0, 0, F - .15)); [sol((1.7, .5, .5), (0, s * L, 2.76)) for s in (-1, 1)]; [sol((.5, 1.7, .5), (s * L, 0, 2.76)) for s in (-1, 1)]
def Palisade(v):
    """3 m along x."""
    n = 11
    def point(x, h, r, mat, lean=0): log((x, 0, -.05), (x + lean, 0, h), r, r * .95, mat, 8, n=2, cap='WoodPale'); lat([(r * .95, 0), (.012, .3), (0, .3)], 8, (x + lean, 0, h - .004), mat='WoodPale')
    if v == 1: [point(-1.5 + 3 * (i + .5) / n, rnd(1.8, 2.1), .138, 'BarkPine') for i in range(n)]; [log((-1.5, -.16, z), (1.5, -.16, z), .05, .05, 'BarkPine', 7) for z in (.6, 1.5)]; [ring(.17, .014, (-1.5 + 3 * (i + .5) / n, -.03, z + rnd(-.01, .02)), (12, 0, 0), 'Rope', 8, 4) for i in range(0, n, 2) for z in (.6, 1.5)]
    if v == 2: # split trunks, a beam of iron
        for i in range(12): x = -1.5 + .25 * (i + .5); h = rnd(1.85, 2.2); bm((x, rnd(-.02, .02), -.05), (x, 0, h), .24, .13, 'WoodOld', cuts=2, wear=.012, c=.02, end='WoodPale'); prism([(-.115, 0), (.115, 0), (rnd(-.04, .04), .24)], .12, mat='WoodOld', side='WoodPale', p=(x, 0, h - .01))
        [bx((3.0, .07, .14), (0, .09, z), mat='WoodDark', cuts=2) for z in (.55, 1.5)]; [bx((3.0, .012, .08), (0, -.075, z), mat='IronRust', c=.003, cuts=0) for z in (.55, 1.5)]; [nailh((-1.5 + .25 * (i + .5), -.08, z), (0, -1, 0), .025, 'IronRust') for i in range(12) for z in (.55, 1.5)]
    if v == 3: # thin poles, woven with branches, a bank of soil
        [point(-1.5 + 3 * (i + .5) / 15 + rnd(-.02, .02), rnd(1.6, 2.15), .075, ('BarkOak', 'BarkBirch', 'BarkPine')[i % 3], rnd(-.05, .05)) for i in range(15)]; [rod([(-1.5 + .2 * i, .085 * (1 if (i + j) % 2 else -1), .55 + .09 * j) for i in range(16)], .035, 5, 'Wicker') for j in range(9)]; prism([(-.42, -.02), (.42, -.02), (.3, .16), (.14, .28), (-.1, .3), (-.28, .2)], 3.0, mat='Soil', turn=(0, 0, 90), angle=61)
    if v == 4: # with a step to look over, two blocks to get up, and stakes that point out
        front(.6, 1.6); sol((3.0, .3, 2.0), (0, 0, 1.0)); sol((3.0, .62, .9), (0, .46, .45)); sol((.8, .4, .6), (.6, .97, .3)); sol((.8, .4, .3), (.6, 1.37, .15)); [bx((.8, .4, .3 * (2 - i)), (.6, .97 + .4 * i, .15 * (2 - i)), mat='WoodOld', c=.02, cuts=1) for i in range(2)]
        [point(-1.5 + 3 * (i + .5) / n, 2.0 + .12 * (i % 2), .138, 'BarkOak') for i in range(n)]; [bm((x, .6, 0), (x, .6, .85), .1, .1, 'WoodOld', cuts=0) for x in (-1.2, 0, 1.2)]; [bx((3.0, .2, .045), (0, .24 + .21 * i, .88), mat='WoodOld', cuts=2) for i in range(3)]; bx((3.0, .08, .12), (0, .17, 1.6), mat='WoodOld', cuts=2)
        for x in (-1.15, -.55, .05, .65, 1.25): log((x, .1, .15), (x + .05, -.85, .95), .05, .04, 'BarkOak', 7, n=1); lat([(.04, 0), (.004, .2), (0, .2)], 7, (x + .05, -.85, .95), (50, 0, 0), 'WoodPale')
def Fence(v):
    """3 m along x; a post at each end, so that the next piece shares it."""
    if v == 1: # posts and two rails
        [bm((x, 0, -.05), (x, 0, 1.12), .13, .12, 'WoodOld', cuts=2, wear=.009, c=.018) for x in (-1.5, 0, 1.5)]; [bm((x0, rnd(-.01, .01), z + rnd(-.02, .02)), (x0 + 1.5, 0, z + rnd(-.02, .02)), .045, .13, 'WoodOld', cuts=2, wear=.009) for x0 in (-1.5, 0) for z in (.45, .86)]
    if v == 2: # pales
        [bm((x, .05, -.05), (x, .05, 1.0), .1, .1, 'WoodOak', cuts=1) for x in (-1.5, 1.5)]; [bx((3.0, .045, .09), (0, 0, z), mat='WoodOak', cuts=2) for z in (.3, .8)]
        for i in range(19):
            x = -1.5 + 3 * i / 18; h = rnd(.98, 1.06)
            if i == 12: continue
            prism([(-.055, .05), (.055, .05), (.055, h - .06), (0, h + .02), (-.055, h - .06)], .025, mat='WoodPainted@light', p=(x, -.035, 0), turn=(0, rnd(-1.5, 1.5) if i != 5 else 5, 0))
    if v == 3: # wattle
        [log((-1.5 + .375 * i, 0, -.05), (-1.5 + .375 * i + rnd(-.02, .02), 0, 1.05 + rnd(-.06, .1)), .032, .026, 'BarkOak', 6, n=1) for i in range(9)]; [rod([(-1.55 + .1875 * i, .045 * math.cos(math.pi * (i / 2 + j)) , .08 + .077 * j + rnd(-.008, .008)) for i in range(0, 18)], .036, 5, 'Wicker') for j in range(12)]
    if v == 4: # rails that lie in a zigzag
        for i, (a, b) in enumerate(((-1.5, -.0), (0, 1.5))): [log((a - .09, (-.0 if i == 0 else .28) , .1 + .23 * j + .05 * i), (b + .09, (.28 if i == 0 else 0), .1 + .23 * j + .05 * i), .06, .055, 'BarkBirch' if j % 2 else 'BarkOak', 7, .01, n=2) for j in range(4)]
        [log((x, y + s * .11, -.05), (x, y - s * .1, 1.15), .035, .03, 'BarkOak', 6, n=1) for x, y in ((-1.5, 0), (0, .28), (1.5, 0)) for s in (-1, 1)]
    if v == 5: # iron on a low wall
        stonewall(3.0, .32, .3, mats=['StoneCut'], rows=1, sizes=(.5, .7)); [bm((x, 0, 0), (x, 0, 1.2), .05, .05, 'Iron', cuts=0) for x in (-1.5, 1.5)]; [ball(.045, (x, 0, 1.23), 'Iron', 7) for x in (-1.5, 1.5)]; [bx((3.0, .02, .035), (0, 0, z), mat='Iron', c=0, cuts=0) for z in (.44, .98)]
        for i in range(1, 16): x = -1.5 + 3 * i / 16; rod([(x, 0, .32), (x, 0, 1.08)], .011, 5, 'Iron'); lat([(.011, 0), (.028, .03), (.002, .12), (0, .12)], 5, (x, 0, 1.07), mat='Iron')
def FenceGate(v):
    if v == 1:
        [bm((s * 1.5, 0, -.05), (s * 1.5, 0, 1.3), .15, .15, 'WoodOld', cuts=1, c=.02) for s in (-1, 1)]
        with part('leaf', (-1.42, 0, 0)): [bx((2.8, .04, .11), (0, 0, z), mat='WoodOld', cuts=2, wear=.007) for z in (.25, .55, .85, 1.1)]; [bx((.09, .06, 1.0), (x, -.0, .68), mat='WoodOld', cuts=0) for x in (-1.36, 1.36, 0)]; bm((-1.32, -.03, .28), (1.32, -.03, 1.08), .09, .03, 'WoodOld', cuts=1); [bx((.2, .075, .05), (-1.38, 0, z), mat='IronRust', cuts=0, c=.004) for z in (.3, 1.05)]
        ring(.1, .012, (1.46, 0, 1.12), (0, 20, 0), 'Rope', 9, 4)
    if v == 2: # pales, with a small roof over it
        [bm((s * 1.5, 0, -.05), (s * 1.5, 0, 2.3), .14, .14, 'WoodOak', cuts=2, c=.02) for s in (-1, 1)]; bx((3.2, .1, .13), (0, 0, 2.3), mat='WoodOak'); [bm((s * 1.5, 0, 1.75), (s * 1.0, 0, 2.28), .08, .08, 'WoodOak', cuts=0) for s in (-1, 1)]; [bm((s * 1.45, -.45, 2.3), (s * 1.45, .45, 2.3), .08, .08, 'WoodOak', cuts=0) for s in (-1, 1)]; shingles((-1.75, -.55, 2.3), (1.75, -.55, 2.3), (1.75, 0, 2.72), (-1.75, 0, 2.72), 3, 13, 'WoodOld', gone=0); shingles((1.75, .55, 2.3), (-1.75, .55, 2.3), (-1.75, 0, 2.72), (1.75, 0, 2.72), 3, 13, 'WoodOld', gone=0); [bm((-1.78, t * .05, 2.75), (1.78, t * .05, 2.75), .12, .025, 'WoodOld', roll=t * 40, cuts=1) for t in (-1, 1)]
        for k, s in enumerate((-1, 1)):
            with part('leaf%d' % (k + 1), (s * 1.42, 0, 0)): [bx((1.36, .04, .09), (s * .72, 0, z), mat='WoodOak', cuts=1) for z in (.3, .85)]; [prism([(-.07, .08), (.07, .08), (.07, 1.0 - .12 * abs(i - 3.5) / 3.5), (0, 1.08 - .12 * abs(i - 3.5) / 3.5), (-.07, 1.0 - .12 * abs(i - 3.5) / 3.5)], .025, mat='WoodPainted@main', p=(s * (.12 + .172 * i), -.035, 0)) for i in range(8)]
def StoneFence(v):
    if v == 1: stonewall(3.0, .95, .42, mats=['StoneRough', 'StoneRough', 'RockGranite'], rows=4, sizes=(.28, .55), c=.045, rough=.035, w2=.8); [rk((rnd(.3, .42), .42, rnd(.16, .22)), (-1.32 + .33 * i, 0, .9), (0, 0, rnd(-20, 20)), 'StoneRough', 70) for i in range(9)]
    if v == 2: core(3.0, .4, .85, mat='StoneBlocks', rough=.012, d2=.36, rc=.0); [blk((.74, .5, .13), (-1.125 + .75 * i, 0, .915), mat='StoneCut', c=.03) for i in range(4)]
    if v == 3: # mossy, fallen in the middle
        stonewall(3.0, .9, .45, mats=['StoneMossy', 'StoneRough', 'StoneMossy'], rows=4, sizes=(.28, .5), c=.045, rough=.035, w2=.8, hole=lambda a, b, y0, y1: y0 > .2 and abs((a + b) / 2 - .35) < .25 + (y0 - .2) * .9); [rk((rnd(.26, .4), rnd(.24, .32), rnd(.16, .24)), (.35 + rnd(-.6, .6), rnd(-.45, -.3), 0), mat='StoneMossy' if i % 2 else 'StoneRough', tris=70) for i in range(5)]; straws(40, lambda: ((rnd(-1.4, 1.4), pick(-1, 1) * .24, 0), (0, 0, 1)), .17, .008, 'Moss')
    if v == 4: # thin slabs that stand upright, capped by others
        for i in range(22): x = -1.5 + 3 * (i + .5) / 22; blk((.15, .3 + rnd(-.04, .04), rnd(.5, .62)), (x, rnd(-.02, .02), .28), (0, rnd(-5, 5) - 6, 0), ('StoneDark', 'StoneRough', 'StoneMossy')[i % 3], c=.02)
        blk((1.55, .4, .1), (-.74, 0, .61), (0, 1, 0), 'StoneRough', c=.03, cuts=1); blk((1.5, .4, .1), (.76, 0, .61), (0, -1, 0), 'StoneRough', c=.03, cuts=1); [blk((.14, .32, rnd(.2, .28)), (-1.5 + 3 * (i + .5) / 21, 0, .75), (0, 14 + rnd(-6, 6), 0), ('StoneRough', 'StoneMossy')[i % 2], c=.02) for i in range(21)]
def Posts(v):
    """Two posts at opposite corners of a cell, as at a landing."""
    for i, s in enumerate((-1, 1)):
        x, y = s * 1.35, -s * 1.35
        if v == 1: log((x, y, -.3), (x, y, .92), .12, .115, 'BarkOak', 10, n=2); hoop(.125, .05, .01, (x, y, .8), 'IronRust', 10); [ring(.135, .02, (x, y, .5 + .04 * k), mat='Rope', n=11, sides=5) for k in range(4)]
        if v == 2: bm((x, y, -.3), (x, y, .85), .2, .2, 'WoodOld', c=.03, cuts=2, wear=.012); lat([(.15, .85), (.05, 1.0), (0, 1.0)], 4, (x, y, 0), (0, 0, 45), 'WoodOld', angle=20); rope([(x, y, .6), (x - s * .5, y - s * .4, .2), (x - s * 1.0, y - s * .3, .02)], .02) if i == 0 else ring(.09, .014, (x, y - .11, .62), (90, 0, 0), 'IronRust', 10, 5)
        if v == 3: [log((x + dx, y + dy, -.3), (x + dx * .7, y + dy * .7, .75 + .13 * k), .085, .08, 'BarkPine', 9, n=1) for k, (dx, dy) in enumerate(((-.09, .05), (.09, .05), (0, -.1)))]; [ring(.19, .022, (x, y, .55 + .042 * k), mat='Rope', n=11, sides=5) for k in range(3)]
def Pier(v):
    """A piece of deck, 3 x 3 m, at the height of the ground; what holds it is below."""
    m = ('WoodOld', 'WoodOak', 'WoodOld')[v - 1]; n = 11; w = rng.uniform(.85, 1.15, n); e = np.cumsum(np.r_[0, w]); e = -1.5 + 3 * e / e[-1]
    for i in range(n):
        if v == 3 and i == 6: bx((1.7, e[i + 1] - e[i] - .015, .05), (-.62, (e[i] + e[i + 1]) / 2, .025), (0, 2, 1), m, cuts=2, wear=.01); continue
        bx((3.0 + (rnd(-.08, .05) if v != 2 else 0), e[i + 1] - e[i] - .015, .06), (rnd(-.02, .02) if v != 2 else 0, (e[i] + e[i + 1]) / 2, .03 + rnd(-.004, .004)), (0, rnd(-.3, .3), rnd(-.3, .3) if v != 2 else 0), m if not (v == 3 and i in (2, 9)) else 'WoodPale', c=.008, cuts=3, wear=.007); [nailh((x, (e[i] + e[i + 1]) / 2 + rnd(-.03, .03), .062), (0, 0, 1), .014, 'IronRust') for x in (-1.2, 1.2)]
    [bx((.16, 3.0, .18), (x, 0, -.09), mat='WoodDark', cuts=1) for x in (-1.2, 0, 1.2)]; [log((x, y, -1.6), (x, y, (.75 if v == 2 and x > 0 or v == 3 and x < 0 and y > 0 else -.0)), .12, .115, 'BarkOak', 10, n=2) for x in (-1.33, 1.33) for y in (-1.1, 1.1)]; [bm((x, -1.1, -1.3), (x, 1.1, -.25), .08, .08, 'WoodDark', cuts=0) for x in (-1.33, 1.33)]
    if v == 2: rope([(1.33, -1.5, .66), (1.33, -1.1, .62)], .022); rope([(1.33, -1.1, .62), (1.33, 1.1, .62)], .022, sag=.14); rope([(1.33, 1.1, .62), (1.33, 1.5, .66)], .022); [ring(.135, .02, (1.33, y, .6 + .04 * k), mat='Rope', n=10, sides=4) for y in (-1.1, 1.1) for k in range(2)]
    if v == 3: [ring(.13, .02, (-1.33, 1.1, .35 + .04 * k), mat='Rope', n=10, sides=4) for k in range(4)]; coil(.18, (-1.0, .75, .06), .022, 4)
def bed(w, l, z, mat, n=6, h=.0, side='WoodDark'):
    planks((-w / 2, -l / 2, z), (w / 2, -l / 2, z), (w / 2, l / 2, z), (-w / 2, l / 2, z), n, mat, .04, cuts=1); [bx((.08, l + .1, .1), (s * w * .32, 0, z - .07), mat=side, cuts=1) for s in (-1, 1)]
def cartside(l, z, h, x, mat, n=3, slat=False, lean=.08, iron='Iron'):
    s = 1 if x > 0 else -1; [bm((x + s * lean * k / n, -l / 2, z + h * (k + .5) / n), (x + s * lean * k / n, l / 2, z + h * (k + .5) / n), .03, h / n * (.85 if not slat else .45), mat, cuts=1, wear=.006) for k in range(n)]; [bm((x + s * .02, y, z - .05), (x + s * (.03 + lean), y, z + h + .06), .05, .05, 'WoodDark', cuts=0) for y in (-l * .45, 0, l * .45)]
def Cart(v):
    """Two wheels; the shafts lie to the front (-y)."""
    m = ('WoodOak', 'WoodOld', 'WoodPainted@main', 'WoodDark')[v - 1]; tilt = {1: 0, 2: 0, 3: 0, 4: 0}[v]; y0 = .45
    for k, s in enumerate((-1, 1)):
        with part('wheel%d' % (k + 1), (s * .68, y0, .48)): wheel(.48, .07, (10, 8, 12, 8)[v - 1], ('WoodOak', 'WoodOld', 'WoodRed', 'WoodDark')[v - 1], ('Iron', 'IronRust', 'Iron', 'Iron')[v - 1], (s * .68, y0, .48), (0, 0, 0 if s > 0 else 180), broken=(3,) if v == 2 and s > 0 else ())
    rod([(-.66, y0, .48), (.66, y0, .48)], .045, 8, 'WoodDark'); [bx((.09, .2, .14), (s * .42, y0, .56), mat='WoodDark', cuts=0) for s in (-1, 1)]
    with at((0, y0, .68)): bed(1.0, 1.75, 0, m if v != 3 else 'WoodOak', 6)
    [rod([(s * .42, y0 + .7, .62), (s * .42, -.5, .62), (s * .4, -1.1, .66), (s * .36, -1.5, .74)], [.045, .045, .038, .03], 7, 'WoodDark') for s in (-1, 1)]; bx((.86, .06, .06), (0, -.62, .64), mat='WoodDark', cuts=0); [bm((s * .38, -.6, .02), (s * .4, -.5, .62), .05, .05, 'WoodDark', cuts=0) for s in (-1, 1)]
    if v != 4:
        with at((0, y0, 0)): [cartside(1.7, .7, .42 if v != 3 else .34, s * .5, m, 3 if v != 2 else 4, slat=v == 2, lean=.1) for s in (-1, 1)]; [bx((1.04, .035, .13), (0, .85, .78 + .15 * i), mat=m, cuts=0) for i in range(2 if v != 2 else 0)]; [bx((1.04, .035, .13), (0, -.85, .78 + .15 * i), mat=m, cuts=0) for i in range(3)]
    if v == 1: # hay
        with at((0, y0, .72)): mound(.52, .86, .62, mat='Hay', rings=5, sides=14, rough=.12, power=3.2); straws(70, lambda: ((x := rnd(-.45, .45), y := rnd(-.75, .75), .55 * (1 - abs(x) ** 3 * 4) - .02), (x, y * .5, .5)), .18, .007)
        log((.25, .1, 1.2), (.42, 1.45, 1.5), .018, .015, 'WoodPale', 6)
    if v == 2: [rk((rnd(.2, .34), rnd(.2, .3), rnd(.14, .24)), (rnd(-.3, .3), y0 + rnd(-.6, .6), .71 + (.14 if i > 7 else 0)), mat='StoneRough', tris=60) for i in range(12)]
    if v == 3: barrel((-.22, y0 - .4, .71), .22, .56); barrel((.24, y0 - .38, .71), .22, .56, 'WoodDark'); crate((.6, .5, .4), (.1, y0 + .35, .71), (0, 0, 6), open=False); sack((-.32, y0 + .3, .71), .17, .4); [bx((1.02, .02, .05), (0, y0 + .865, z), mat='WoodPainted@trim', c=0, cuts=0) for z in (.74, 1.0)]
    if v == 4: # flat, with trunks tied down
        [bm((s * .47, y0 + y, .7), (s * .5, y0 + y, 1.15), .06, .06, 'WoodDark', cuts=0) for s in (-1, 1) for y in (-.7, .7)]; [log((-.33 + .22 * k + .11 * (j % 2), -.75 + rnd(-.08, .08), .8 + .19 * j), (-.33 + .22 * k + .11 * (j % 2), 1.6 + rnd(-.1, .1), .8 + .19 * j), .105, .095, ('BarkPine', 'BarkBirch', 'BarkOak')[(j + k) % 3], 9, .01, n=2) for j, n_ in enumerate((4, 3, 2)) for k in range(n_)]; [rope([(-.5, y, .72), (-.42, y, 1.02), (-.0, y, 1.34), (.42, y, 1.02), (.5, y, .72)], .014, sides=5, steps=3) for y in (.0, .95)]
def home():
    """Painted, to live in. The house stands over the wheels and is wider there; its door is at the back, away from the pole."""
    K = RoomKit; paint, trim, edge = 'WoodPainted@main', 'WoodPainted@trim', 'WoodPainted@accent'; Z0, Z1, Z2 = .9, 1.24, 3.0; A, B, L = .66, 1.02, 1.42; F = [-.95, -.8, -.6, -.35, -.12, .12, .35, .6, .8, .95]
    arch = lambda r, h, z=Z2: lambda x: z + h * math.sqrt(max(0, 1 - (x / r) ** 2)); D = (-.5, .5); H = 2.1
    with at(turn=(0, 0, 180)):
        for k in (0, 180): # the two ends
            with at(turn=(0, 0, k)), at((0, -L, 0)):
                K.wall(2 * B, Z2 + .4 - Z1, [(*D, Z1, Z0 + H)] if not k else [], paint, arch(B, .36), .05, Z1, bend=F); [bx((w, .05, Z1 - Z0 + .06), (x, .025, (Z0 + Z1) / 2 - .03), mat=paint, c=0, cuts=0) for w, x in (((A - .5, -(A + .5) / 2), (A - .5, (A + .5) / 2)) if not k else ((2 * A, 0),))]
                bx((2 * B + .06, .05, .07), (0, -.02, Z2), mat=trim, c=.006, cuts=0) if k else [bx((B - .56, .05, .07), (s * (B + .56) / 2, -.02, Z2), mat=trim, c=.006, cuts=0) for s in (-1, 1)]; [bx((.07, .07, Z2 - Z1), (s * (B - .01), .0, (Z1 + Z2) / 2), mat=trim, c=.01, cuts=0) for s in (-1, 1)]
                if k: [bx((q, .05, w), (0, -.02, 2.1 + z), mat=trim, c=.006, cuts=0) for q, w, z in ((.9, .07, -.36), (.9, .07, .36))]; [bx((.07, .05, .72), (x, -.02, 2.1), mat=trim, c=.006, cuts=0) for x in (-.42, 0, .42)]; bx((.8, .03, .68), (0, -.005, 2.1), mat='Works_Pane', c=0, cuts=0)
        for s in (-1, 1): # the long sides: below between the wheels, above over them
            with at(turn=(0, 0, 90 * s)):
                bx((2 * L, .05, Z1 - Z0 + .06), (0, -A, (Z0 + Z1) / 2 - .03), mat=paint, c=0, cuts=0); bx((2 * L, B - A + .02, .05), (0, -(A + B) / 2, Z1 - .02), mat='WoodDark', c=0, cuts=0)
                with at((0, -B, 0)): K.wall(2 * L, Z2 + .05 - Z1, [], paint, None, .05, Z1)
                [bx((2 * L + .04, .05, .06), (0, -B - .012, z), mat=trim, c=.006, cuts=0) for z in (Z1 + .04, 1.72, Z2 - .02)]; [bx((.05, .03, .44), (x, -B - .008, 1.5), mat=trim, c=0, cuts=0) for x in (-1.0, -.5, 0, .5, 1.0)]
                for x in (-.68, .68): bx((.5, .03, .7), (x, -B - .004, 2.3), mat='Works_Pane', c=0, cuts=0); [bx((.56, .05, .05), (x, -B - .02, 2.3 + z), mat=trim, c=.006, cuts=0) for z in (-.36, 0, .36)]; [bx((.05, .05, .74), (x + q, -B - .02, 2.3), mat=trim, c=.006, cuts=0) for q in (-.26, .26)]; [bx((.24, .03, .74), (x + q, -B - .02, 2.3), mat=edge, c=.008, cuts=0) or ball(.035, (x + q, -B - .04, 2.3), 'Gold', 6, .6, 4) for q in (-.41, .41)]
                [bm((x, -A, Z0), (x, -B, Z1 - .04), .06, .06, trim, cuts=0) for x in (-.35, .35)]
        n = 12; f = lambda q: (1.16 * math.cos(math.pi * q), Z2 - .02 + .46 * math.sin(math.pi * q)); surf(lambda u, w: (f(w)[0], -1.72 + 3.44 * u, f(w)[1]), 5, n, edge, .045); [rod([(f(i / n)[0], y, f(i / n)[1] - .02) for i in range(n + 1)], .03, 6, trim) for y in (-1.72, 1.72)]
        lat([(.07, 0), (.07, .5), (.11, .52), (.03, .62), (0, .62)], 10, (.72, .35, 3.2), mat='Iron'); mark('smoke', (.72, .35, 3.9))
        with at((0, -L, 0)): K.door(0, 1.0, H, 'WoodRed', .05, z=Z0); opens[-1].update(used=True); marks[:] = [m for m in marks if m[0] != 'door']; [bx((.07, .07, H), (s * .535, -.01, Z0 + H / 2), mat=trim, c=.008, cuts=0) for s in (-1, 1)]; bx((1.2, .08, .08), (0, -.01, Z0 + H + .04), mat=trim, c=.008, cuts=0)
        bx((1.36, .46, .05), (0, -L - .23, Z0 - .035), mat='WoodDark', cuts=1); [bm((s * .6, -L - .4, Z0 - .05), (s * .6, -L + .1, .55), .06, .06, 'WoodDark', cuts=0) for s in (-1, 1)]; [bx((.95, .3, .045), (0, -L - .61 - .28 * i, Z0 - .24 - .22 * i), mat='WoodOak', c=.01, cuts=1) for i in range(3)]; [bm((s * .49, -L - .46, Z0 - .05), (s * .49, -L - 1.4, .04), .05, .16, 'WoodDark', cuts=0) for s in (-1, 1)]
        mark('door', (0, -L - 2.0, 0))
        with K.within():
            sol((1.4, .48, .2), (0, -L - .23, Z0 - .1)); hexa([(-.5, -L - 1.5, 0), (.5, -L - 1.5, 0), (.5, -L - .46, 0), (-.5, -L - .46, 0), (-.5, -L - 1.5, .02), (.5, -L - 1.5, .02), (.5, -L - .46, Z0 - .01), (-.5, -L - .46, Z0 - .01)]); sol((2 * A, 2 * L, .3), (0, 0, Z0 - .15))
            for s in (-1, 1): sol((B - A + .06, 2 * L, .36), (s * (A + B) / 2, 0, Z1 - .1)); sol((.06, 2 * L, Z2 - Z1 + .1), (s * B, 0, (Z1 + Z2) / 2)); sol((B - .5, .07, H + .3), (s * (B + .5) / 2, -L + .02, Z0 + H / 2 + .15)); hexa([(min(0, s * 1.1), -L, 3.38 if s > 0 else Z2), (max(0, s * 1.1), -L, Z2 if s > 0 else 3.38), (max(0, s * 1.1), L, Z2 if s > 0 else 3.38), (min(0, s * 1.1), L, 3.38 if s > 0 else Z2), (min(0, s * 1.1), -L, 3.48 if s > 0 else Z2 + .1), (max(0, s * 1.1), -L, Z2 + .1 if s > 0 else 3.48), (max(0, s * 1.1), L, Z2 + .1 if s > 0 else 3.48), (min(0, s * 1.1), L, 3.48 if s > 0 else Z2 + .1)])
            sol((2 * B, .07, 2.3), (0, L - .02, Z0 + 1.1)); sol((2 * B, .72, .75), (0, L - .4, Z0 + .37)); sol((.42, .4, .75), (.78, .3, Z1 + .4))
            with K.on(0, Z0):
                w, b, l = A - .03, B - .03, L - .05; S = K.sheet; wood = 'WoodPale'; S([(-w, -l, Z0), (w, -l, Z0), (w, l, Z0), (-w, l, Z0)], (0, 0, 1), 'Planks'); g = arch(b, .33, Z2 - .02); G = [-b, *F, b]
                for s in (-1, 1):
                    S([(s * w, -l, Z0), (s * w, l, Z0), (s * w, l, Z1), (s * w, -l, Z1)], (-s, 0, 0), 'WoodRed'); bx((b - w + .03, 2 * l, .04), (s * (w + b) / 2 - s * .015, 0, Z1), mat='WoodOak', c=.008, cuts=1); S([(s * b, -l, Z1), (s * b, l, Z1), (s * b, l, Z2), (s * b, -l, Z2)], (-s, 0, 0), wood)
                    for y in (-.68, .68): bx((.02, .5, .68), (s * (b - .008), y, 2.3), mat=K.PANE, c=0, cuts=0); [bx((.04, .56, .05), (s * (b - .015), y, 2.3 + z), mat=trim, c=0, cuts=0) for z in (-.36, 0, .36)]; [bx((.04, .05, .74), (s * (b - .015), y + q, 2.3), mat=trim, c=0, cuts=0) for q in (-.26, .26)]; [surf(lambda u, t: (s * (b - .05 - .02 * math.sin(u * 13)), y + q * (.36 - .14 * u), 2.72 - .85 * t), 5, 3, 'Cloth@accent', .008) for q in (-1, 1)]
                for a_, b_ in zip(G, G[1:]): S([(a_, -l, g(a_)), (b_, -l, g(b_)), (b_, l, g(b_)), (a_, l, g(a_))], (0, 0, -1), wood)
                [rod([(x, y, g(x) - .015) for x in G], .025, 5, trim) for y in (-.95, 0, .95)]
                for k in (0, 180):
                    with at(turn=(0, 0, k)), at((0, l, 0)): K.wall(2 * b, Z2 + .35 - Z0, [(*D, Z0, Z0 + H)] if k else [], wood, g, .05, Z0, bend=F); k or [bx(q, (x, y, 2.1 + z), mat=m, c=0, cuts=0) for q, x, y, z, m in [((.84, .02, .7), 0, -.008, 0, K.PANE)] + [((.9, .05, .06), 0, -.015, z, trim) for z in (-.36, .36)] + [((.06, .05, .72), x, -.015, 0, trim) for x in (-.42, 0, .42)]]
                # across the end: the bed over cupboards; a stove, a shelf and pegs
                bx((2 * b - .02, .74, .06), (0, l - .37, Z0 + .74), mat='WoodOak', c=.01, cuts=1); [bx((.62, .03, .6), (-.64 + .64 * i, l - .72, Z0 + .4), mat='WoodPainted@main', c=.01, cuts=0) or ball(.025, (-.64 + .64 * i + .22, l - .75, Z0 + .42), 'Brass', 6, 1, 4) for i in range(3)]; bx((2 * b - .1, .66, .14), (0, l - .36, Z0 + .84), mat='Linen', c=.04, cuts=1); bx((1.3, .69, .06), (.25, l - .36, Z0 + .92), mat='Wool@accent', c=.025, cuts=1); bx((.36, .55, .13), (-.72, l - .36, Z0 + .96), (0, -8, 0), 'Linen', c=.05, cuts=0)
                bx((.36, .34, .4), (.78, .3, Z1 + .25), mat='Iron', c=.02, cuts=0); [bx((.05, .05, .08), (.78 + x, .3 + y, Z1 + .05), mat='Iron', c=0, cuts=0) for x in (-.14, .14) for y in (-.13, .13)]; bx((.02, .18, .16), (.595, .3, Z1 + .24), mat='Ember', c=0, cuts=0); rod([(.78, .3, Z1 + .44), (.78, .3, 3.3)], .05, 8, 'Iron'); pot((.72, .2, Z1 + .46), .07, .12, 'Copper'); mark('fire', (.6, .3, Z1 + .24))
                bx((.2, 1.0, .03), (-.88, -.0, 1.78), mat='WoodOak', c=.006, cuts=0); [pot((-.88, y, 1.8), .05, .12, m) for y, m in ((-.35, 'Clay'), (-.1, 'Copper'), (.2, 'Glaze@accent'))]; basket((-.8, -.95, Z1 + .02), .15, .18); [bx((.34, .5, .07), (s * .8, y, Z1 + .05), mat='Cloth@main', c=.03, cuts=0) for s, y in ((-1, -.3), (-1, .3), (1, -.55), (1, -1.05))]; bx((.6, 1.3, .015), (0, -.35, Z0 + .01), mat='Carpet@accent', c=.004, along='y')
                RoomKit.lantern(0, -.2, g(0), .1)
def Wagon(v):
    """Four wheels, the pole to the front."""
    r1, r2 = .44, .56; m = ('WoodOak', 'WoodRed', 'WoodOld')[v - 1]
    for k, (x, y, r) in enumerate(((-.78, -1.0, r1), (.78, -1.0, r1), (-.78, 1.0, r2), (.78, 1.0, r2))):
        with part('wheel%d' % (k + 1), (x, y, r)): wheel(r, .075, 10 if r == r2 else 8, m, 'Iron' if v != 3 else 'IronRust', (x, y, r), (0, 0, 0 if x > 0 else 180))
    [rod([(-.76, y, r), (.76, y, r)], .05, 8, 'WoodDark') for y, r in ((-1.0, r1), (1.0, r2))]; bx((.9, .14, .3), (0, -1.0, .62), mat='WoodDark', cuts=0); bx((.9, .14, .18), (0, 1.0, .67), mat='WoodDark', cuts=0); bx((.1, 2.6, .1), (0, 0, .6), mat='WoodDark'); bm((0, -1.0, .5), (0, -2.35, .55), .08, .08, 'WoodDark', cuts=1); rod([(-.42, -2.05, .56), (.42, -2.05, .56)], .03, 6, 'WoodDark')
    bed(1.15, 2.9, .82, m, 7)
    if v == 1: # covered
        [cartside(2.85, .84, .5, s * .57, m, 3, lean=.12) for s in (-1, 1)]; [bx((1.2, .035, .15), (0, y, .92 + .16 * i), mat=m, cuts=0) for y in (-1.43, 1.43) for i in range(2)]; f = lambda t, y, k=1: (-.74 * math.cos(math.pi * t) * k, y, 1.35 + .92 * math.sin(math.pi * t) ** .75 * k)
        surf(lambda u, w: tuple(Vector(f(w, -1.55 + 3.1 * u)) + Vector((0, 0, -.045 * math.sin(math.pi * ((u * 4) % 1)) * math.sin(math.pi * w)))), 12, 12, 'Canvas', .015, flip=True); [rod([f(i / 10, y, .985) for i in range(11)], .02, 5, 'WoodPale') for y in (-1.5, -.75, 0, .75, 1.5)]
        barrel((0, 1.62, .55), .2, .5); crate((.6, .5, .42), (.0, .9, .85), (0, 0, 5), open=False); bx((1.0, .34, .05), (0, -1.25, 1.18), mat='WoodDark', cuts=0)
        [rope([(s * .7, y, 1.4), (s * .72, y, 1.15)], .008, sides=4) for s in (-1, 1) for y in (-1.5, -.75, 0, .75, 1.5)]
    if v == 2: home()
    if v == 3: # open rails, full of barrels, a torn cover
        [cartside(2.85, .84, .55, s * .57, m, 3, slat=True, lean=.14) for s in (-1, 1)]; [bx((1.25, .035, .1), (0, y, .92 + .2 * i), mat=m, cuts=0) for y in (-1.43, 1.43) for i in range(3)]; [barrel((x, y, .85), .25, .68, 'WoodOak' if i % 2 else 'WoodDark') for i, (x, y) in enumerate(((-.27, -1.05), (.27, -1.0), (-.27, -.5), (.27, -.45)))]; [sack((x, y, .85), .23, .48, 'LinenDirty', (rnd(-10, 10), 0, rnd(0, 90))) for x, y in ((-.28, .2), (.28, .15), (0, .55))]; surf(lambda u, w: (-.72 + 1.44 * u, .25 + 1.15 * w, 1.42 + .1 * math.sin(math.pi * u) - .22 * w + .04 * math.sin(u * 11 + w * 7) - (.35 * (2 * u - 1) ** 6)), 9, 7, 'Canvas', .015)
def Wheelbarrow(v):
    m = ('WoodOak', 'WoodOld', 'WoodRed')[v - 1]
    with part('wheel', (0, -.78, .22)): wheel(.22, .055, 6 if v != 2 else 5, m, 'Iron' if v != 2 else 'IronRust', (0, -.78, .22), felloes=True) if v != 3 else lat([(0, -.03), (.21, -.03), (.225, -.02), (.225, .02), (.21, .03), (0, .03)], 14, (0, -.78, .22), (0, 90, 0), 'WoodOak')
    [rod([(s * .1, -.8, .22), (s * .24, -.3, .34), (s * .3, .3, .46), (s * .31, .75, .55)], [.028, .032, .03, .022], 7, 'WoodDark') for s in (-1, 1)]; rod([(-.13, -.78, .22), (.13, -.78, .22)], .015, 6, 'Iron'); [bm((s * .27, .22, 0), (s * .28, .15, .42), .045, .045, 'WoodDark', cuts=0) for s in (-1, 1)]
    B = lambda f, g, z: [(-.27 * f, -.45 * g, z), (.27 * f, -.45 * g, z), (.27 * f, .32 * f, z), (-.27 * f, .32 * f, z)]
    if v != 3:
        planks((-.27, -.45, .36), (.27, -.45, .36), (.29, .32, .47), (-.29, .32, .47), 4, m, .025, cuts=0); [bm((s * .3, -.5, .46 + .12 * i), (s * .34, .33, .56 + .12 * i), .025, .115, m, cuts=0) for s in (-1, 1) for i in range(2)]; [bx((.58, .025, .12), (0, -.5 - .03 * i, .46 + .12 * i), (-15, 0, 0), m, cuts=0) for i in range(2)]
    else: planks((-.3, -.5, .36), (.3, -.5, .36), (.33, .4, .47), (-.33, .4, .47), 5, m, .03, cuts=0); bm((-.3, -.5, .38), (-.3, -.56, .85), .04, .04, m, cuts=0); bm((.3, -.5, .38), (.3, -.56, .85), .04, .04, m, cuts=0); [bx((.64, .03, .07), (0, -.52 - .02 * i, .5 + .15 * i), mat=m, cuts=0) for i in range(3)]
    if v == 1: mound(.29, .38, .22, (0, -.08, .56), 'Soil', 3, 12, .15); log((.05, .1, .7), (.1, -.05, 1.35), .016, .014, 'WoodPale', 6, n=1)
    if v == 2: [rk((rnd(.16, .24), rnd(.16, .22), rnd(.12, .18)), (rnd(-.16, .16), rnd(-.35, .2), .5 + .08 * (i // 5)), mat='StoneRough', tris=50) for i in range(10)]
    if v == 3: sack((0, -.28, .41), .2, .44, 'Linen', (-6, 0, 0)); sack((.02, .12, .45), .19, .42, 'LinenDirty', (-6, 0, 40))
def Fountain(v):
    """2.8 m wide; the surface of the water is of the material Water."""
    def basin(R, h, mat='StoneCut', n=16, rim='StoneCut', water=.12): lat([(R * .97, 0), (R, .05), (R * .96, .1), (R * .93, h * .55), (R * .97, h - .1)], 28, mat=mat, angle=35); courses(R + .02, .12, h - .12, .26, n, 1, rim, c=.025, rough=.008); lat([(R - .22, h - .05), (R - .26, .05)], 28, mat=mat); lat([(R - .2, h - water), (0, h - water)], 28, mat='Works_Water')
    if v == 1: # two bowls above each other
        basin(1.38, .52); lat([(.42, .3), (.4, .46), (.25, .54), (.16, .66), (.2, .82), (.15, .95), (.13, 1.12), (.3, 1.2), (.6, 1.3), (.68, 1.38), (.64, 1.4), (.55, 1.36), (.2, 1.33)], 20, mat='StoneCut'); lat([(.58, 1.37), (0, 1.38)], 20, mat='Works_Water'); lat([(.14, 1.3), (.09, 1.42), (.08, 1.6), (.16, 1.66), (.3, 1.73), (.33, 1.78), (.28, 1.79), (.08, 1.76)], 16, mat='StoneCut'); lat([(.27, 1.775), (0, 1.78)], 16, mat='Works_Water'); lat([(.07, 1.75), (.1, 1.84), (.06, 1.94), (.02, 2.0), (0, 2.02)], 10, mat='StoneCut'); spill(.67, 1.39, .42, 8, .3)
    if v == 2: # eight sides, a column with four spouts, mossy
        P = [math.tau * (i + .5) / 8 for i in range(8)]
        for i in range(8): a = math.tau * i / 8; blk((.24, 1.08, .56), (1.27 * math.cos(a), 1.27 * math.sin(a), .28), (0, 0, math.degrees(a)), 'StoneMossy' if i % 3 == 0 else 'StoneRough', c=.03, cuts=1); blk((.34, 1.14, .1), (1.25 * math.cos(a), 1.25 * math.sin(a), .6), (0, 0, math.degrees(a)), 'StoneRough' if i % 3 else 'StoneMossy', c=.025, cuts=1)
        lat([(1.22, .47), (0, .47)], 8, turn=(0, 0, 22.5), mat='Works_Water'); core(.55, .55, .5, (0, 0, 0), 'StoneMossy', rough=.01); core(.42, .42, 1.0, (0, 0, .5), 'StoneRough', .36, .36, rough=.012); core(.54, .54, .12, (0, 0, 1.48), 'StoneRough', caps=(True, True), rough=.008); lat([(.3, 1.6), (.02, 1.95), (0, 1.95)], 4, turn=(0, 0, 45), mat='StoneMossy', angle=20)
        for a in range(4):
            with at(turn=(0, 0, 90 * a)): ball(.09, (0, -.2, 1.12), 'BronzeGreen', 9); rod([(0, -.2, 1.12), (0, -.36, 1.1), (0, -.4, 1.06)], [.04, .03, .035], 7, 'BronzeGreen'); rod(curve([(0, -.4, 1.05), (0, -.52, .95), (0, -.6, .75), (0, -.64, .47)], 3), [.02] * 6 + [.028] * 4, 6, 'Works_Water')
    if v == 3: # marble, a bowl shaped like a shell, gold on the rim
        basin(1.38, .48, 'Marble', 14, 'Marble'); lat([(.5, .2), (.46, .5), (.3, .58), (.2, .8), (.24, .98), (.34, 1.05)], 16, mat='Marble'); n = 24; q = lambda r, z, k: [(r * (1 + k * math.cos(8 * a)) * math.cos(a), r * (1 + k * math.cos(8 * a)) * math.sin(a), z) for a in [math.tau * i / 48 for i in range(48)]]; loft([q(.2, 1.0, 0), q(.45, 1.1, .03), q(.7, 1.26, .05), q(.8, 1.4, .06), q(.77, 1.42, .06), q(.6, 1.32, .05)], 'Marble', (False, False)); lat([(.68, 1.36), (0, 1.36)], 24, mat='Works_Water'); lat([(.12, 1.3), (.07, 1.45), (.09, 1.55), (.05, 1.65), (.12, 1.72), (.1, 1.84), (0, 1.9)], 12, mat='Marble'); ball(.07, (0, 0, 1.95), 'Gold', 10); spill(.82, 1.4, .36, 8, .28, True); ring(1.395, .018, (0, 0, .42), mat='Gold', n=28, sides=5)
    if v == 4: # against the wall: a stone face without a face: a wheel of spouts over a half round basin
        core(2.6, .4, 1.75, (0, 1.15, 0), 'StoneBlocks', rough=.012); [core(.4, .52, 1.8, (s * 1.15, 1.12, 0), 'StoneCut', rough=.01) for s in (-1, 1)]; core(2.9, .58, .14, (0, 1.12, 1.76), 'StoneCut', caps=(True, True), rough=.01)
        for i in range(11):
            a = math.pi + math.pi * (i + .5) / 11; blk((.24, .345, .5), (1.18 * math.cos(a), 1.0 + 1.18 * math.sin(a) * 1.1, .25), (0, 0, math.degrees(a)), 'StoneCut', c=.03)
        surf(lambda u, w: (1.1 * math.cos(math.pi * (1 + u)) * w, 1.0 + 1.2 * math.sin(math.pi * (1 + u)) * w, .4), 14, 1, 'Works_Water', flip=True)
        for x in (-.55, 0, .55): lat([(0, 0), (.12, 0), (.14, .03), (.1, .06), (0, .07)], 12, (x, .95, 1.05 + .15 * (x == 0)), (90, 0, 0), 'Bronze'); z = 1.05 + .15 * (x == 0); rod(curve([(x, .9, z), (x, .72, z - .04), (x, .6, z - .3), (x, .55, .4)], 3), [.022] * 6 + [.03] * 4, 6, 'Works_Water')
    if v == 5: # dry and broken
        courses(1.4, .5, 0, .28, 13, 2, p=(0, 0, 0), mats=['StoneMossy', 'StoneRough'], miss=.3, c=.03, rough=.025); lat([(1.18, .1), (0, .12)], 18, mat='Mud'); lat([(.4, 0), (.36, .3), (.2, .4), (.17, .75), (.12, .82), (.1, .7), (0, .72)], 12, mat='StoneMossy', ragged=.03); lat([(.1, 0), (.3, .08), (.58, .2), (.64, .28), (.5, .24), (.1, .1)], 14, (.62, -.35, .16), (62, 20, 30), 'StoneRough'); [rk(rnd(.12, .26), (rnd(-.9, .9), rnd(-.9, .9), .08), mat='StoneMossy', tris=60) for _ in range(7)]; straws(50, lambda: ((rnd(-.9, .9), rnd(-.9, .9), .1), (0, 0, 1)), .22, .009, 'Moss')
    if v != 5: mark('water', (0, 0 if v != 4 else .9, 1.4))
def spill(r, z, z2, n, w, thin=False): # water that runs over a rim
    for i in range(n): a = math.tau * (i + (.0 if thin else .5)) / n; surf(lambda u, t: ((r + .02 + .1 * t ** .6) * math.cos(a + (u - .5) * w * (1 - .4 * t)), (r + .02 + .1 * t ** .6) * math.sin(a + (u - .5) * w * (1 - .4 * t)), z + (z2 - z) * t ** 1.4), 2, 6, 'Works_Water', .008, flip=True)
def Pond(v): # a rim around water, 3 x 3
    if v == 1: 
        for i in range(20): a = math.tau * i / 20; r = 1.25 + .1 * math.sin(3 * a); q = rnd(.34, .46); rk((q, q * .8, q * .6), (r * math.cos(a), r * .95 * math.sin(a), 0), (rnd(-8, 8), rnd(-8, 8), rnd(0, 360)), ('StoneRough', 'StoneMossy', 'RockGranite')[i % 3], 80, .3)
        lat([(1.3, .06), (0, .06)], 20, mat='Works_Water'); [disc(rnd(.08, .13), .01, (rnd(-.7, .7), rnd(-.7, .7), .062), 'Moss', 9) for _ in range(7)]
    if v == 2: courses(1.45, .28, 0, .3, 18, 1, 'StoneCut', c=.03); courses(1.5, .09, .27, .38, 14, 1, 'StonePale', c=.02); lat([(1.2, .2), (0, .2)], 24, mat='Works_Water'); [disc(rnd(.08, .13), .01, (rnd(-.7, .7), rnd(-.7, .7), .202), 'Moss', 9) for _ in range(6)]
def Milestone(v):
    if v == 1: R = [(-.2, 0), (.2, 0), (.2, .62)] + [(.2 * math.cos(a), .62 + .2 * math.sin(a)) for a in [math.pi * i / 8 for i in range(1, 8)]] + [(-.2, .62)]; prism(R, .24, mat='StoneRough', c=.03); [disc(.022, .012, (-.07 + .07 * i, -.118, .62), 'StoneDark', 8, (90, 0, 0), c=.004) for i in range(3)]; [rk(rnd(.08, .15), (rnd(-.3, .3), rnd(-.25, -.12), 0), mat='StoneRough', tris=40) for _ in range(4)]
    if v == 2: lat([(.24, 0), (.24, .14), (.17, .18), (.16, .9), (.19, .94), (.19, 1.0), (.1, 1.08), (0, 1.1)], 14, mat='StonePale', wob=.01); hoop(.165, .04, .006, (0, 0, .72), 'Bronze', 14); [lat([(0, 0), (.03, 0), (.026, .012), (0, .016)], 8, (.163 * math.sin(a), -.163 * math.cos(a), .52), (90, 0, math.degrees(a)), 'Bronze') for a in (-.45, 0, .45)]
    if v == 3: core(.36, .3, .85, (0, 0, 0), 'StoneMossy', .24, .2, rough=.03, seg=.2); [rk((.36 - .06 * i, .32 - .05 * i, .12), (.34, -.1, .1 * i), mat='StoneRough', tris=60) for i in range(4)]; straws(30, lambda: ((rnd(-.3, .4), rnd(-.3, .1), 0), (0, 0, 1)), .18, .008, 'Moss')
def Signpost(v):
    """Arrows without writing."""
    def arrow(z, a, L=.75, h=.18, mat='WoodOak', r=.07):
        with at((0, 0, z), (0, rnd(-2, 2), a)): prism([(-.16, -h / 2), (L - .14, -h / 2), (L - .13, -h * .72), (L, 0), (L - .13, h * .72), (L - .14, h / 2), (-.16, h / 2), (-.11, 0)], .03, mat=mat, p=(0, -r, 0)); [nailh((0, -r - .016, k * h * .28), (0, -1, 0), .013) for k in (-1, 1)]; bx((L * .45, .006, .018), (L * .36, -r - .016, 0), mat='WoodDark', c=0, cuts=0)
    if v == 1: bm((0, 0, -.05), (0, 0, 2.25), .12, .12, 'WoodDark', cuts=3, c=.018, wear=.008); lat([(.1, 2.25), (.0, 2.4)], 4, turn=(0, 0, 45), mat='WoodDark', angle=20); [arrow(z, a) for z, a in ((1.95, 8), (1.68, 188), (1.4, -60))]; [rk(rnd(.14, .22), (.2 * math.cos(a), .2 * math.sin(a), 0), mat='StoneRough', tris=50) for a in (.4, 1.6, 2.8, 4.1, 5.3)]
    if v == 2: log((0, 0, -.05), (.03, 0, 2.1), .075, .06, 'BarkBirch', 9, .02, 4); [arrow(z, a, .7, .2, 'WoodOld') for z, a in ((1.85, -12), (1.55, 165))]; log((0, 0, 1.6), (.12, .05, 2.25), .03, .02, 'BarkBirch', 6, n=1); bucket((.35, -.1, 0), .12, .22, 'WoodOld'); ring(.075, .01, (0, 0, 1.15), mat='Rope', n=8, sides=4)
    if v == 3: core(.5, .5, .3, mat='StoneCut', rough=.01); core(.36, .36, .12, (0, 0, .3), 'StoneCut', rough=.01); rod([(0, 0, .4), (0, 0, 2.35)], .035, 8, 'Iron'); ball(.06, (0, 0, 2.38), 'Brass', 9); [arrow(z, a, .72, .17, 'WoodPainted@main', .04) for z, a in ((2.08, 0), (1.84, 90), (1.6, 200))]; rod(curve([(0, 0, 1.3), (-.25, 0, 1.42), (-.42, 0, 1.32)], 4), .014, 5, 'Iron'); lat([(0, 0), (.07, 0), (.07, .02), (.055, .03)], 8, (-.42, 0, 1.0), mat='Iron'); lat([(.052, .03), (.06, .1), (.05, .18)], 8, (-.42, 0, 1.0), mat='Glow@light'); lat([(.055, .18), (.08, .19), (.02, .26), (0, .3)], 8, (-.42, 0, 1.0), mat='Iron'); mark('light', (-.42, 0, 1.1))
def Spikes(v):
    """2.3 x 2.3 m of stakes, 0.4 high."""
    def stake(x, y, h, r, m='BarkOak', tip='WoodPale'): a, b = rnd(-.07, .07), rnd(-.07, .07); log((x, y, -.03), (x + a * .5, y + b * .5, h * .55), r, r * .92, m, 7, n=1, cap=tip); q = (x + a * .5, y + b * .5, h * .545); rod([q, (x + a, y + b, h)], [r * .92, .004], 7, tip)
    if v == 1: surf(lambda u, w: (-1.15 + 2.3 * u, -1.15 + 2.3 * w, .02 + .03 * float(noise([(u * 6, w * 6, 2)], 3)[0]) * math.sin(math.pi * u) * math.sin(math.pi * w)), 8, 8, 'Soil'); [stake(-.88 + .44 * i + rnd(-.06, .06), -.88 + .44 * j + rnd(-.06, .06), rnd(.34, .44), .04) for i in range(5) for j in range(5)]
    if v == 2: [bx((2.3, .12, .07), (0, y, .035), mat='WoodDark', cuts=1) for y in (-.95, -.32, .32, .95)]; [bx((.12, 2.2, .06), (x, 0, .03), mat='WoodDark', cuts=1) for x in (-1.0, 1.0)]; [lat([(.045, 0), (.05, .02), (.025, .05), (.022, .12), (.002, .34), (0, .34)], 6, (-.95 + .27 * i + (.13 if j % 2 else 0), y, .06), (rnd(-5, 5), rnd(-5, 5), 0), 'IronRust', angle=20) for j, y in enumerate((-.95, -.32, .32, .95)) for i in range(7 if j % 2 else 8)]
    if v == 3: # broken floor boards above, stakes of bone and wood
        surf(lambda u, w: (-1.15 + 2.3 * u, -1.15 + 2.3 * w, .015), 4, 4, 'Mud'); [stake(rnd(-.95, .95), rnd(-.95, .95), rnd(.28, .42), .035, 'BarkDead' if i % 3 else 'Bone', 'WoodPale' if i % 3 else 'Bone') for i in range(26)]; [bx((L, .17, .03), (x, y, .03), (0, rnd(-4, 4), a), 'WoodOld', cuts=1, wear=.012) for L, x, y, a in ((.7, -.75, -.7, 12), (.6, .8, .6, 80), (.8, .3, -1.0, -4))]
def bone(p, q, r=.022, mat='Bone', ends=1.7):
    p, q = Vector(p), Vector(q); d = q - p; rod([p, p + d * .04, p + d * .16, p + d * .5, p + d * .84, p + d * .96, q], [r * ends * .6, r * ends, r * 1.05, r * .85, r * 1.05, r * ends, r * ends * .6], 7, mat); x, y, z = frame_(d); [ball(r * ends * .8, tuple(e + x * s * r * .9), mat, 6, rows=4) for e in (p + d * .03, q - d * .03) for s in (-1, 1)]
def skull(p, turn=(0, 0, 0), s=1., jaw=True, mat='Bone'):
    """Of a person or a small animal; looks to -y."""
    with at(p, turn, s):
        R = lambda z, x, y0, y1: [(x * math.cos(a), (y0 + y1) / 2 + (y1 - y0) / 2 * math.sin(a), z) for a in [math.tau * i / 12 for i in range(12)]]
        loft([R(.0, .035, -.05, .06), R(.03, .055, -.085, .085), R(.07, .068, -.088, .10), R(.11, .074, -.08, .108), R(.145, .066, -.06, .10), R(.175, .042, -.03, .07), R(.185, .01, .0, .03)], mat); [ball(.021, (x * .029, -.064, .078), 'Coal', 8, .95) for x in (-1, 1)]; prism([(-.010, 0), (.010, 0), (0, .026)], .02, mat='Coal', p=(0, -.083, .035)); [bx((.009, .012, .016), (-.027 + .009 * i, -.078 + abs(i - 3) * .003, .0), mat='Horn@light', c=0, cuts=0) for i in range(7)]
        [ball(.016, (x * .056, -.058, .048), mat, 6) for x in (-1, 1)]
        if jaw: rod([(-.056, .0, .02), (-.05, -.03, -.03), (-.025, -.075, -.045), (.025, -.075, -.045), (.05, -.03, -.03), (.056, .0, .02)], [.011, .014, .015, .015, .014, .011], 6, mat)
def rib(p, r, turn=(0, 0, 0), mat='Bone', a1=200, t=.011):
    with at(p, turn): rod([(r * math.cos(math.radians(a)), 0, r * 1.15 * math.sin(math.radians(a))) for a in np.linspace(90, a1, 7)], [t * 1.3, t * 1.2, t, t, t, t, t * .6], 5, mat)
def Bones(v):
    if v == 1: skull((-.3, -.2, .045), (0, 12, 25)); [bone(p, q, r) for p, q, r in (((-.05, -.35, .03), (.4, -.25, .03), .022), ((.1, .1, .03), (.35, .42, .03), .022), ((-.5, .15, .03), (-.2, .38, .03), .018), ((.0, -.1, .06), (.28, -.42, .03), .016), ((-.55, -.35, .02), (-.35, -.5, .02), .012))]; [rib((rnd(-.2, .4), rnd(-.1, .3), .02), .13, (88, 0, rnd(0, 360)), a1=170) for _ in range(6)]
    if v == 2: # of a large animal: ribs that still stand
        for i in range(8): y = -.6 + .19 * i; r = .42 * (1 - .10 * abs(i - 3)); [rod([(s * r * math.cos(a) * .95, y + .05 * math.cos(a), max(.0, .02 + r * 1.35 * math.sin(a))) for a in np.radians(np.linspace(84, -5 if (i, s) not in ((2, 1), (6, -1), (5, 1)) else 42, 8))], [.028, .026, .024, .023, .022, .02, .018, .01], 6, 'Bone') for s in (-1, 1)]; ball(.05, (0, y, r * 1.36 + .01), 'Bone', 7, .9); bx((.022, .05, .12), (0, y, r * 1.36 + .08), (-20, 0, 0), 'Bone', c=.006, cuts=0)
        with at((.1, -1.0, .02), (0, 0, 14)): loft([[(x * math.cos(a), y, max(0, z * (1 + math.sin(a)))) for a in [math.tau * k / 10 for k in range(10)]] for y, x, z in ((.18, .06, .07), (.1, .13, .12), (-.02, .125, .13), (-.16, .08, .09), (-.34, .055, .055), (-.42, .03, .035))], 'Bone'); [ball(.036, (s * .105, -.03, .16), 'Coal', 7) for s in (-1, 1)]; [rod(curve([(s * .11, .06, .2), (s * .3, .08, .26), (s * .42, -.02, .4)], 4), [.035, .034, .032, .03, .026, .022, .017, .011, .004], 7, 'Horn@coat') for s in (-1, 1)]
        [bone(p, q, .032) for p, q in (((-.6, -.3, .04), (-.55, .3, .04)), ((.55, .35, .04), (.85, -.1, .04)))]
    if v == 3: # a heap
        mound(.42, .36, .12, mat='Soil', rings=3, sides=12, rough=.2); [bone((x := rnd(-.3, .3), y := rnd(-.25, .25), z := rnd(.08, .2)), (x + rnd(-.32, .32), y + rnd(-.32, .32), z + rnd(-.06, .08)), rnd(.013, .022)) for _ in range(13)]; skull((.05, -.18, .2), (8, -10, -20)); skull((-.25, .08, .17), (0, 30, 60), jaw=False); skull((.3, .12, .12), (0, -40, 200), .92, jaw=False); [rib((rnd(-.3, .3), rnd(-.25, .25), rnd(.1, .18)), .12, (rnd(40, 90), 0, rnd(0, 360)), a1=170) for _ in range(6)]
    if v == 4: # of small beasts and fish by a cold place
        [bone((x := rnd(-.4, .4), y := rnd(-.35, .35), .014), (x + rnd(-.16, .16), y + rnd(-.16, .16), .014), .009) for _ in range(12)]
        with at((-.2, -.15, .012), (90, 0, 20)): rod([(-.2, 0, 0), (0, 0, .012), (.2, 0, 0)], .007, 5, 'Bone'); [rod([(-.15 + .04 * i, 0, s * .005), (-.13 + .04 * i, 0, s * (.075 - .006 * abs(i - 3)))], [.005, .002], 4, 'Bone') for i in range(8) for s in (-1, 1)]; prism([(-.19, -.035), (-.28, 0), (-.19, .04)], .02, mat='Bone', c=.004); prism([(.19, 0), (.27, .05), (.25, 0), (.27, -.05)], .008, mat='Bone')
        with at((.25, .1, .01), (0, 0, -40), .55): skull((0, 0, .04), (0, 0, 0), 1, False); [rod([(s * .045, .02, .19), (s * .09, .0, .29), (s * .05, -.03, .37)], [.014, .011, .003], 5, 'Horn@coat') for s in (-1, 1)]
        [rk(rnd(.05, .1), (rnd(-.4, .4), rnd(-.4, .4), 0), mat='StoneDark', tris=40) for _ in range(5)]
def Skeleton(v):
    """Sits against a wall at +y; plain, in what is left of its clothes."""
    b = lambda *a, **k: bone(*a, **k)
    if v == 1: hip, chest, head, tilt = (0, .22, .1), (.03, .36, .55), (.09, .3, .67), (14, 16, -18)
    else: hip, chest, head, tilt = (0, .2, .1), (-.12, .34, .5), (-.24, .28, .6), (20, -30, 24)
    H, C = Vector(hip), Vector(chest); sp = curve([H, (H + C) / 2 + Vector((0, .05, 0)), C, Vector(head)], 4); [ball(.024, tuple(p), 'Bone', 6, .9, 4) for p in sp]; rod(sp, .013, 5, 'Bone')
    [loft([[(s * (.03 + .1 * k) + .04 * math.cos(a), hip[1] + .035 * math.sin(a) + .02 * k, hip[2] - .06 + .12 * k + .01) for a in [math.tau * i / 8 for i in range(8)]][::1] for k in (0, .4, .8, 1)], 'Bone') for s in (-1, 1)]
    ax = (C - H).normalized()
    for i in range(7): p = H + (C - H) * (.38 + .1 * i) + Vector((0, .02, 0)); r = .135 - .012 * abs(i - 3); [rod([p + Vector((s * r * math.sin(a), .03 - r * .95 * (1 - math.cos(a)), -.05 * a / 2.4)) for a in np.linspace(.1, 2.5, 7)], [.009] * 6 + [.005], 5, 'Bone') for s in (-1, 1)]
    bx((.035, .02, .2), (C.x * .8, C.y - .22, C.z - .12), (12, -8 if v == 1 else 10, 0), 'Bone', c=.006, cuts=0); sh = [C + Vector((s * .17, -.02, -.03)) for s in (-1, 1)]; [rod([C + Vector((0, -.09, -.03)), sh[k]], .011, 5, 'Bone') for k in (0, 1)]
    skull(head, tilt, 1.02)
    if v == 1:
        for s, kn, ft in ((-1, (-.16, -.2, .36), (-.2, -.5, .03)), (1, (.3, -.24, .06), (.36, -.68, .03))): b((s * .1, .2, .09), kn, .021); b(kn, ft, .017); [rod([(ft[0] + dx, ft[1], .02), (ft[0] + dx * 1.7, ft[1] - .13, .015)], .008, 5, 'Bone') for dx in (-.025, -.008, .01, .027)]
        el = [(-.34, .1, .28), (.36, .12, .3)]; ha = [(-.24, -.12, .32), (.44, -.12, .03)]
    else:
        for s, kn, ft in ((-1, (-.28, -.24, .05), (-.24, -.7, .03)), (1, (.12, -.3, .05), (.34, -.62, .03))): b((s * .1, .18, .09), kn, .021); b(kn, ft, .017); [rod([(ft[0] + dx, ft[1], .02), (ft[0] + dx * 1.7, ft[1] - .13, .015)], .008, 5, 'Bone') for dx in (-.025, -.008, .01, .027)]
        el = [(-.42, .2, .24), (.16, .08, .26)]; ha = [(-.52, -.04, .02), (.02, -.08, .14)]
    for k in (0, 1): b(tuple(sh[k]), el[k], .016); b(el[k], ha[k], .013); [rod([ha[k], (ha[k][0] + dx, ha[k][1] - .1, max(.012, ha[k][2] - .02))], [.009, .006], 5, 'Bone') for dx in (-.03, -.01, .01, .03)]
    surf(lambda u, w: (C.x * (1 - w) + (u - .5) * (.42 + .12 * w), C.y + .02 - (.16 - .3 * (2 * u - 1) ** 2 * .5) * (.3 + w * .7) - .06 * w * math.sin(u * 9), C.z - .07 - .36 * w + .02 * math.sin(u * 23)), 9, 5, 'LinenDirty', .01, flip=True) if v == 2 else surf(lambda u, w: (-.22 + .44 * u, .34 - .55 * w, .17 + .06 * math.sin(math.pi * u) - .1 * w + .02 * math.sin(u * 13) + .02 * math.sin(w * 9)), 8, 6, 'LinenDirty', .01)
    if v == 1: lat([(.075, 0), (.08, .03), (.06, .06), (.055, .12), (.05, .12), (.05, .06), (0, .05)], 10, (.5, -.02, .0), mat='Clay'); rod([(-.2, -.13, .3), (-.24, -.16, .28)], .02, 6, 'Leather')
    else: bx((.24, .16, .06), (.46, .2, .05), (0, 0, 24), 'Leather', c=.02, cuts=0); bx((.23, .15, .035), (.46, .2, .05), (0, 0, 24), 'Parchment', c=0, cuts=0)
def Cage(v):
    """1 hangs from a post, 2 stands on the ground, 3 (for birds) hangs from a stand."""
    with at((0, 0, (2.75, 1.89, 1.7)[v - 1])): cage(v)
    if v == 1: bm((0, .8, 0), (0, .8, 3.05), .16, .16, 'WoodOld', cuts=3); bm((0, .95, 2.85), (0, -.12, 2.85), .13, .15, 'WoodOld', cuts=1); bm((0, .76, 2.1), (0, .2, 2.78), .1, .1, 'WoodOld', cuts=0); [bm((s * .5, .8, .03), (s * .04, .8, .6), .1, .1, 'WoodOld', cuts=0) for s in (-1, 1)]; bx((1.2, .16, .1), (0, .8, .05), mat='WoodOld'); bx((.12, 1.3, .1), (0, .35, .045), mat='WoodOld')
    if v == 3: disc(.24, .035, (0, .12, 0), 'WoodDark', 16); rod(curve([(0, .33, .02), (0, .34, .9), (0, .33, 1.6), (0, .2, 1.84), (0, .03, 1.8), (0, 0, 1.7)], 4), .016, 7, 'Bronze'); [rod([(.2 * math.cos(q), .12 + .2 * math.sin(q), .0), (0, .33, .2)], .012, 5, 'Bronze') for q in (-.5, 1.6, 3.6)]
def cage(v):
    """Hangs from the top ring at z = 0."""
    if v == 1: # like a bell
        ring(.06, .014, (0, 0, -.07), (90, 0, 0), n=10); lat([(0, -.18), (.12, -.17), (.1, -.14), (0, -.13)], 12, mat='Iron'); R = .42; P = [(.1, -.16), (.3, -.26), (R, -.55), (R, -1.75), (R * .8, -1.95)]; [rod([(r * math.cos(a), r * math.sin(a), z) for r, z in P], .013, 6, 'Iron') for a in [math.tau * i / 12 for i in range(12)]]; [hoop(R - .008, .05, .02, (0, 0, z), 'Iron', 20, both=True) for z in (-.6, -1.18, -1.76)]; lat([(0, -1.98), (R * .85, -1.98), (R * .85, -1.94), (0, -1.94)], 16, mat='Iron', angle=30); bx((.1, .06, .14), (0, -R - .01, -1.15), mat='Iron', cuts=0)
    if v == 2: # square and rusty, the door hangs open
        ring(.06, .013, (0, 0, -.3), (90, 0, 0), 'IronRust', 10); [rod([(0, 0, -.35), (sx * .4, sy * .4, -.6)], .013, 5, 'IronRust') for sx in (-1, 1) for sy in (-1, 1)]
        for z in (-.6, -1.2, -1.85): [bx((.86, .035, .05), (0, s * .41, z), mat='IronRust', c=.005, cuts=0) for s in (-1, 1)]; [bx((.035, .8, .05), (s * .41, 0, z), mat='IronRust', c=.005, cuts=0) for s in (-1, 1)]
        [rod([(x, y, -.6), (x, y, -1.85)], .012, 5, 'IronRust') for i in range(5) for x, y in ((-.41 + .205 * i, .41), (-.41, -.41 + .205 * i), (.41, -.41 + .205 * i))]; planks((-.42, -.42, -1.85), (.42, -.42, -1.85), (.42, .42, -1.85), (-.42, .42, -1.85), 5, 'WoodOld', .035, cuts=0); planks((-.44, -.44, -.58), (.44, -.44, -.58), (.44, .44, -.58), (-.44, .44, -.58), 5, 'WoodOld', .025, gone=(2,), cuts=0)
        with part('door', (-.41, -.41, -1.2)), at((-.41, -.41, 0), (0, 0, -62)): [bx((.8, .025, .04), (.4, 0, z), mat='IronRust', c=.004, cuts=0) for z in (-.68, -1.24, -1.78)]; [rod([(.02 + .19 * i, 0, -.66), (.02 + .19 * i, 0, -1.8)], .011, 5, 'IronRust') for i in range(5)]
        straws(26, lambda: ((rnd(-.35, .35), rnd(-.35, .35), -1.8), (0, 0, .4)), .2, .006)
    if v == 3: # for birds or something small, of brass, with a perch
        ring(.05, .01, (0, 0, -.05), (90, 0, 0), 'Brass', 10, 5); [rod([(.26 * math.sin(t) * math.cos(a), .26 * math.sin(t) * math.sin(a), -.12 - .26 * (1 - math.cos(t))) for t in np.linspace(.05, 1.57, 5)] + [(.26 * math.cos(a), .26 * math.sin(a), -.85)], .006, 5, 'Brass') for a in [math.tau * i / 16 for i in range(16)]]; [ring(.26, .009, (0, 0, z), mat='Brass', n=20, sides=5) for z in (-.38, -.62, -.85)]; lat([(0, -.92), (.24, -.92), (.28, -.88), (.28, -.84), (.25, -.84), (.24, -.88), (0, -.88)], 20, mat='Bronze', angle=35); rod([(-.25, 0, -.6), (.25, 0, -.6)], .012, 6, 'WoodPale'); ball(.03, (0, 0, -.11), 'Brass', 8)
        with part('door', (-.08, -.25, -.7)): [rod([(x, -.262, -.8), (x, -.262, -.62)], .006, 4, 'Brass') for x in (-.07, 0, .07)]; [rod([(-.08, -.264, z), (.08, -.264, z)], .007, 4, 'Brass') for z in (-.8, -.62)]
def Stocks(v):
    if v == 1: # for feet and hands, with a bench
        [bm((s * .85, 0, -.05), (s * .85, 0, .95), .14, .14, 'WoodDark', cuts=1, c=.02) for s in (-1, 1)]
        for z, h in ((.32, .2), (.53, .2)): bx((1.62, .09, h), (0, 0, z), mat='WoodOak', c=.012, cuts=2)
        [lat([(0, 0), (.062, 0), (.062, .1), (0, .1)], 10, (x, .05, .425), (90, 0, 0), 'Coal', angle=30) for x in (-.5, -.22, .22, .5)]; [bx((.05, .11, .5), (s * .74, -.0, .45), mat='Iron', c=.006, cuts=0) for s in (-1, 1)]; bx((.1, .06, .12), (.74, -.09, .62), mat='IronRust', c=.01, cuts=0); bx((1.5, .3, .06), (0, .62, .42), mat='WoodOld', cuts=2); [bx((.07, .26, .4), (s * .6, .62, .2), mat='WoodOld', cuts=0) for s in (-1, 1)]
    if v == 2: # to stand in, on a platform
        planks((-.9, -.6, .28), (.9, -.6, .28), (.9, .6, .28), (-.9, .6, .28), 8, 'WoodOld', .05, cuts=0); [bx((1.8, .1, .22), (0, y, .13), mat='WoodDark') for y in (-.52, .52)]; bx((.8, .3, .13), (0, -.78, .065), mat='WoodOld', cuts=0); [bm((s * .62, 0, .28), (s * .62, 0, 1.95), .13, .13, 'WoodDark', cuts=2, c=.018) for s in (-1, 1)]; [bm((s * .62, t * .4, .3), (s * .62, 0, .85), .08, .08, 'WoodDark', cuts=0) for s in (-1, 1) for t in (-1, 1)]
        for z in (1.32, 1.51): bx((1.3, .08, .18), (0, -.03, z), mat='WoodOak', c=.012, cuts=2)
        lat([(0, 0), (.09, 0), (.09, .1), (0, .1)], 12, (0, .02, 1.415), (90, 0, 0), 'Coal', angle=30); [lat([(0, 0), (.045, 0), (.045, .1), (0, .1)], 9, (x, .02, 1.415), (90, 0, 0), 'Coal', angle=30) for x in (-.34, .34)]; bx((1.6, .16, .07), (0, 0, 1.98), mat='WoodDark'); bx((.05, .1, .42), (.56, -.03, 1.415), mat='Iron', c=.006, cuts=0); chain((.56, -.09, 1.2), (.56, -.09, .85), .07, .008)

W = 'Works'
run({'Tent': (W, Tent, 5), 'MarketStall': (W, Stall, 6), 'Campfire': (W, Campfire, 4), 'CookSpit': (W, CookSpit, 2), 'Watchtower': (W, Watchtower, 3), 'StoneWatchtower': (W, StoneWatchtower, 3), 'Palisade': (W, Palisade, 4), 'Fence': (W, Fence, 5), 'FenceGate': (W, FenceGate, 2), 'StoneFence': (W, StoneFence, 4), 'Posts': (W, Posts, 3), 'Pier': (W, Pier, 3), 'Cart': (W, Cart, 4), 'Wagon': (W, Wagon, 3), 'Wheelbarrow': (W, Wheelbarrow, 3), 'Fountain': (W, Fountain, 5), 'Pond': (W, Pond, 2), 'Milestone': (W, Milestone, 3), 'Signpost': (W, Signpost, 3), 'Spikes': (W, Spikes, 3), 'Bones': (W, Bones, 4), 'Skeleton': (W, Skeleton, 2), 'Cage': (W, Cage, 3), 'Stocks': (W, Stocks, 2)})
