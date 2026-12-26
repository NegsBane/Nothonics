"""What stands in a harbor and on a beach, and loose things of a ship: bl.sh Harbor.py [Dock Anchor_2 …]
Docks: their planks end at 0, the piles go down to -4; pieces of 3 x 3 m join at every side. Buoys float with the water at 0.
Nodes: arm (turns around y) and hook of the cranes, lid of chests, drum of the capstan (turns around y), wheel. Empties: light."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Boats import *
import ShipHull as SH, ShipRig as SR

def done(path, q, spots={}, more=()): finish(path, ([q.make()] if q is not None else []) + list(more), spots)
def pile(p, x, z, r=.13, top=-.1, low=-4., mat='BarkPine', weed=True):
    n = 6; p.tube([(x + rnd(-.02, .02), lerp(low, top, i / n), z + rnd(-.02, .02)) for i in range(n + 1)], [r * rnd(.94, 1.06) for _ in range(n + 1)], mat, 9, caps='WoodEnd')
    if weed: p.lathe([(r + .004, -1.6), (r + .02, -1.4), (r + .012, -1.15), (r + .024, -1.), (r + .004, -.8)], 'Moss', (x, 0, z), about((0, 1, 0), rnd(0, 6)), 9); [p.lathe([(.035, 0), (.028, .02), (.012, .032)], 'StonePale', (x + math.cos(a) * r, rnd(-1.5, -.9), z + math.sin(a) * r), upto((math.cos(a), 0, math.sin(a))), 5) for a in rng.uniform(0, 6.28, 4)]
def deck(p, mats, m=13, x0=-1.5, x1=1.5, z0=-1.5, z1=1.5, gone=(), wob=.006, thick=.06, nails=True):
    w = (z1 - z0) / m
    for i in range(m):
        if i in gone: continue
        a, b = x0 + (0 if wob < .008 else rnd(0, .03)), x1 - (0 if wob < .008 else rnd(0, .03)); z = z0 + w * (i + .5); p.box((b - a, thick, w - .014), mats(i), ((a + b) / 2, -thick / 2 + rnd(-.5, .1) * wob, z), about((0, 1, 0), rnd(-.4, .4) * wob), .01, along='x', steps=2, wear=wob)
        if nails: p.studs([(x + rnd(-.02, .02), -.002, z + s * w * .22) for x in (x0 + .32, x1 - .32) for s in (-1, 1)], (0, 1, 0), .013, sides=5)
def Dock(n):
    p = Piece('dock', .005); S = {}; old = n == 2; M = 'WoodOld' if old else 'WoodOak'
    deck(p, {1: lambda i: ('WoodOak', 'WoodOak', 'WoodPale')[rng.randint(3)], 2: lambda i: 'WoodPale' if i == 8 else 'WoodOld', 3: lambda i: ('WoodOld', 'WoodOld', 'WoodOak')[rng.randint(3)], 4: lambda i: 'WoodPale' if i % 2 else 'WoodOak'}[n], 13 if n != 4 else 11, gone=(3,) if old else (), wob=.004 if not old else .014)
    for x in (-1.18, 0, 1.18): p.box((.16, .2, 3.), 'WoodDark' if n != 2 else 'WoodOld', (x, -.16, 0), edge=.015, along='z', steps=2)
    for z in (-.75, .75):
        p.box((3.1 if n != 3 else 2.9, .2, .18), 'WoodDark', (0, -.36, z), edge=.018, along='x', ends=True, steps=2)
        for x in (-1.2, 1.2):
            pile(p, x, z, .135, -.26 if n != 3 else .62 if z > 0 else -.26, mat='BarkPine' if n != 4 else 'WoodDark')
            for q in (-1, 1): p.lathe([(.03, 0), (.028, .018), (0, .024)], 'Iron', (x, -.36, z + q * .09), about((1, 0, 0), q * math.pi / 2), 6)
        if n != 2 or z > 0: p.between((-1.2, -.55, z + .13), (1.2, -2.5, z + .13), .12, .06, 'WoodDark', (0, 0, 1)); p.between((1.2, -.55, z - .13), (-1.2, -2.5, z - .13), .12, .06, 'WoodDark', (0, 0, 1))
    if n == 1: p.box((.09, .1, 3.), 'WoodDark', (-1.45, .05, 0), edge=.02, along='z', steps=2); p.box((.09, .1, 3.), 'WoodDark', (1.45, .05, 0), edge=.02, along='z', steps=2)
    if n == 3: # a ladder down to the boats, ropes that soften a blow
        for s in (-1, 1): p.box((.07, 2.6, .07), 'WoodOak', (1.58, -.75, s * .24), edge=.014, along='y')
        [p.rod((1.58, -1.9 + .32 * i, -.24), (1.58, -1.9 + .32 * i, .24), .022, .022, 'WoodOak', 6) for i in range(7)]; [lash(p, (s * 1.2, .3, .75), (s * 1.2, .52, .75), .15, turns=5, thick=.02) for s in (-1, 1)]
        for z in (-1.15, 1.2): p.tube(soft([(1.5, -.04, z), (1.6, -.3, z), (1.6, -.6, z)], 2), .014, 'Rope', 4); p.lathe([(.02, 0), (.09, .05), (.11, .2), (.11, .42), (.08, .55), (.02, .6)], 'Rope', (1.62, -1.15, z), sides=9); [p.ring(.108, .014, 'Rope', (1.62, -1.15 + h, z), sides=9, around=4) for h in (.12, .24, .36, .48)]
    if n == 4: # a rail at one side
        for z in (-1.35, 0, 1.35): p.box((.11, 1.25, .11), 'WoodOak', (-1.4, .4, z), edge=.018, along='y', ends=True)
        p.box((.15, .06, 3.), 'WoodPale', (-1.4, 1.05, 0), edge=.016, along='z', steps=3); p.box((.05, .12, 3.), 'WoodOak', (-1.4, .56, 0), edge=.012, along='z', steps=3)
    done(f'Harbor/Dock_{n}', p)
def DockCorner(n):
    p = Piece('dock', .006); old = n == 2; m = 13; w = 3 / m
    for i in range(m): # planks that meet on the diagonal
        a = -1.5 + w * i
        for q in (0, 1):
            O = [(a, -1.5), (a + w - .014, -1.5), (a + w - .014, a + w - .014 - .008), (a, a - .008)]
            if old and i in (4, 9) and q: continue
            O = [(x, min(max(y, -1.5), 1.5)) for x, y in O]; T = about((1, 0, 0), -math.pi / 2)
            if i == 0: O = [(a, -1.5), (a + w - .014, -1.5), (a + w - .014, a + w - .03)]
            V = [(x, y) if q == 0 else (y, x) for x, y in O]; p.prism([(x, -y) for x, y in V], .06, ('WoodOld' if old else 'WoodOak') if (i * 3 + q) % 4 else 'WoodPale', (0, -.03 + rnd(-.003, .001) * (3 if old else 1), 0), T, .009)
    p.between((-1.5, -.16, -1.5), (1.5, -.16, 1.5), .18, .2, 'WoodDark')
    for x in (-1.18, 1.18): p.box((.16, .2, 3.), 'WoodDark', (x, -.16, 0), edge=.015, along='z', steps=2); p.box((3., .2, .16), 'WoodDark', (0, -.17, x), edge=.015, along='x', steps=2)
    for x in (-1.2, 1.2):
        for z in (-1.2, 1.2): pile(p, x, z, .15, -.26 if (x, z) != (1.2, 1.2) else .7)
    p.between((-1.2, -.5, 1.33), (1.2, -2.4, 1.33), .12, .06, 'WoodDark', (0, 0, 1)); p.between((1.33, -.5, -1.2), (1.33, -2.4, 1.2), .06, .12, 'WoodDark')
    if n == 1: p.lathe([(.16, 0), (.17, .03), (.1, .08), (0, .09)], 'Iron', (1.2, .69, 1.2), sides=10); S = None; lash(p, (1.2, .3, 1.2), (1.2, .5, 1.2), .165, turns=4, thick=.022)
    else: p.box((.1, 1.0, .1), 'WoodOak', (1.2, 1.1, 1.2), edge=.016, along='y'); SH.lantern(p, V3(1.2, 1.68, 1.2), 3, 'Iron'); p.rod((1.2, 1.55, 1.2), (1.2, 1.68, 1.2), .03, .03, 'Iron', 6)
    done(f'Harbor/DockCorner_{n}', p, {} if n == 1 else {'light': (1.2, 1.9, 1.2)})
def Bollard(n):
    p = Piece('bollard', .004)
    if n == 1: p.lathe([(.17, -.3), (.17, .0), (.155, .5), (.17, .56), (.17, .62), (.14, .67), (0, .69)], 'WoodDark', sides=18); lash(p, (0, .16, 0), (0, .4, 0), .185, turns=5, thick=.026); p.tube(soft([(.17, .17, .06), (.35, .05, .2), (.5, .025, .1), (.42, .025, -.15), (.6, .025, -.3)], 3), .025, 'Rope', 5); [p.lathe([(.172, h), (.182, h + .01), (.182, h + .045), (.172, h + .055)], 'Iron', sides=18) for h in (.02, .55)]
    elif n == 2: p.lathe([(.24, -.02), (.25, .03), (.19, .07), (.125, .13), (.115, .34), (.15, .42), (.215, .47), (.22, .52), (.17, .575), (0, .6)], 'Iron', sides=24); [p.lathe([(.022, 0), (.02, .018), (0, .026)], 'Iron', (math.cos(a) * .215, .045, math.sin(a) * .215), sides=6) for a in np.linspace(0, math.tau, 7)[:-1]]; p.ring(.135, .022, 'Rope', (0, .2, 0), sides=14, around=5); p.ring(.137, .022, 'Rope', (0, .245, .004), sides=14, around=5)
    elif n == 3: p.lathe([(.2, -.3), (.2, .04), (.165, .1), (.15, .42), (.19, .5), (.19, .6), (.13, .67), (0, .69)], 'StoneRough', sides=18); [p.ring(.17, .024, 'Rope', (0, .22 + .045 * i, 0), about((1, 0, 0), .06 * i), 14, 5) for i in range(3)]; p.ring(.08, .014, 'Iron', (0, .36, .235), about((1, 0, 0), .5), 12, 5); p.box((.05, .05, .1), 'Iron', (0, .44, .17), edge=.01)
    else:
        for s in (-1, 1): p.box((.2, 1., .2), 'WoodOak', (s * .32, .25, 0), about((0, 0, 1), -s * .06), .025, along='y', ends=True); p.box((.215, .07, .215), 'Iron', (s * .34, .66, 0), about((0, 0, 1), -s * .06), .01, along='x')
        p.box((1.15, .16, .15), 'WoodOak', (0, .42, 0), edge=.02, ends=True); P = []
        for i in range(49): t = i / 48 * math.tau * 3; P.append((.44 * math.sin(t), .2 + .035 * (i / 16) + .02 * math.sin(t * 2), .17 * math.sin(2 * t)))
        p.tube(P, .022, 'Rope', 5)
    done(f'Harbor/Bollard_{n}', p)
def hook_piece(at, length=.6, size=1.):
    k = Piece('hook'); k.rope((0, 0, 0), (0, -length, 0), .016); block(k, (0, -length - .06, 0), (0, 1, 0), 1.7 * size); k.tube([V3(0, -length - .2 - .02, 0) + V3(0, y, x) * size for x, y in ((0, .06), (0, -.02), (.05, -.08), (.045, -.15), (-.015, -.18), (-.06, -.14), (-.065, -.1))], [.016, .018, .02, .021, .019, .014, .005], 'Iron', 6); return k.make(at=at)
def HarborCrane(n):
    p = Piece('crane', .006); a = Piece('arm', .006); S = {}; W, D = 'WoodOak', 'WoodDark'
    if n == 1: # a tread wheel in a turning house
        for s in (-1, 1): p.box((.26, .26, 3.), D, (s * 1.0, .13, 0), edge=.03, along='z', ends=True); p.box((2.6, .24, .26), D, (0, .34, s * 1.1), edge=.03, along='x', ends=True)
        p.tube([(0, .2, 0), (0, 1.5, 0), (0, 2.9, 0)], [.24, .23, .2], W, 12); [p.between((s * 1.0, .4, t * 1.1), (s * .16, 1.9, t * .16), .16, .14, W) for s in (-1, 1) for t in (-1, 1)]; p.lathe([(.3, 0), (.34, .02), (.34, .1), (.3, .12)], 'Iron', (0, 2.82, 0), sides=14); at = V3(0, 2.95, 0)
        for s in (-1, 1): a.box((.18, .24, 4.6), W, (s * .42, .12, .1), edge=.025, along='z', ends=True); a.between((s * .42, .24, 1.9), (s * .12, 2.5, 3.6), .15, .17, W); a.between((s * .42, .24, .2), (s * .2, 1.95, 2.95), .11, .12, W)
        a.box((1.0, .16, .2), D, (0, .32, 1.85), edge=.02); a.box((1.0, .16, .2), D, (0, .32, .1), edge=.02); a.box((1., .16, .2), D, (0, .32, -2.05), edge=.02); a.rod((-.2, 2.5, 3.6), (.2, 2.5, 3.6), .05, .05, 'Iron', 8); a.lathe([(.04, -.06), (.18, -.05), (.14, 0), (.18, .05), (.04, .06)], D, (0, 2.5, 3.6), about((0, 0, 1), math.pi / 2), 14)
        c = V3(0, 1.38, -1.1)
        for s in (-1, 1):
            a.ring(1.1, .055, W, c + V3(s * .33, 0, 0), about((0, 0, 1), math.pi / 2), 24, 6, 1.4); [a.between(c + V3(s * .33, 0, 0) + about((1, 0, 0), k * math.pi / 4) @ V3(0, .08, 0), c + V3(s * .33, 0, 0) + about((1, 0, 0), k * math.pi / 4) @ V3(0, 1.08, 0), .08, .05, W, (1, 0, 0)) for k in range(8)]; a.between((s * .52, .24, -1.6), c + V3(s * .52, .12, 0), .14, .12, D, (1, 0, 0)); a.between((s * .52, .24, -.6), c + V3(s * .52, .12, 0), .14, .12, D, (1, 0, 0))
        for k in range(26): t = k / 26 * math.tau; a.box((.64, .025, .22), 'WoodPale', c + V3(0, math.cos(t) * 1.07, math.sin(t) * 1.07), about((1, 0, 0), t), .006)
        a.rod(c - V3(.6, 0, 0), c + V3(.6, 0, 0), .11, .11, W, 10); [a.ring(.125, .018, 'Rope', c + V3(-.12 + .04 * i, 0, 0), about((0, 0, 1), math.pi / 2), 12, 5) for i in range(7)]; a.rope(c + V3(0, .12, .02), (0, 2.66, 3.52), .018)
        for s in (-1, 1): a.box((.045, .05, 3.6), 'WoodPale', (s * .9, 3.05, -.6), about((0, 0, 1), -s * .7), .01, along='z'); [a.box((.5, .035, 3.5), 'WoodOld', (s * (.2 + .36 * i), 3.38 - .27 * i, -.6), about((0, 0, 1), -s * .64), .01, along='z', steps=3) for i in range(3)]
        for z in (-2.05, .85): [a.box((.12, 2.45, .12), W, (s * .72, 1.45, z), edge=.018, along='y') for s in (-1, 1)]; a.box((1.75, .12, .12), W, (0, 2.7, z), edge=.018); [a.between((s * .82, 2.72, z), (0, 3.42, z), .1, .1, W, (0, 0, 1)) for s in (-1, 1)]
        tip = V3(0, 2.32, 3.78)
    elif n == 2: # a swinging arm with a windlass
        p.box((.34, .5, .34), 'StoneRough', (0, .1, 0), edge=.04, along='y'); p.lathe([(.55, -.1), (.55, .12), (.48, .2), (0, .21)], 'StoneRough', sides=10); p.tube([(0, .2, 0), (0, 2.4, 0), (0, 4.4, 0)], [.17, .16, .13], W, 10); [p.lathe([(r, h), (r + .02, h + .01), (r + .02, h + .08), (r, h + .09)], 'Iron', sides=10) for r, h in ((.175, .4), (.165, 1.7), (.14, 4.1))]; at = V3(0, 1.75, 0)
        a.between((0, .15, .0), (0, 1.9, 2.9), .17, .19, W); a.between((0, 2.45, 0), (0, 1.95, 2.98), .12, .14, W); a.lathe([(.2, -.02), (.23, 0), (.23, .2), (.2, .22)], 'Iron', sides=12); a.lathe([(.17, 2.35), (.2, 2.37), (.2, 2.53), (.17, 2.55)], 'Iron', sides=12); a.between((0, 1.0, 1.4), (0, 2.25, 1.2), .1, .1, W); [a.box((.022, .3, .07), 'Iron', (s * .095, 1.9, 2.92), edge=.006, along='y') for s in (-1, 1)]; a.lathe([(.03, -.04), (.13, -.035), (.1, 0), (.13, .035), (.03, .04)], D, (0, 1.78, 3.05), about((0, 0, 1), math.pi / 2), 12)
        for s in (-1, 1): a.box((.09, .75, .1), D, (s * .3, -.55, -.32), edge=.015, along='y'); a.box((.08, .1, .5), D, (s * .3, -.35, -.12), edge=.015)
        a.rod((-.42, -.6, -.32), (.42, -.6, -.32), .035, .035, 'Iron', 8); a.rod((-.24, -.6, -.32), (.24, -.6, -.32), .1, .1, W, 10); [a.ring(.112, .016, 'Rope', (-.1 + .034 * i, -.6, -.32), about((0, 0, 1), math.pi / 2), 11, 5) for i in range(7)]; [a.box((.035, .5, .035), 'Iron', (s * .42, -.6 + s * .22, -.32), edge=.006, along='y') for s in (-1, 1)]; [a.rod((s * .42, -.6 + s * .45, -.32), (s * .68, -.6 + s * .45, -.32), .022, .025, 'WoodPale', 7) for s in (-1, 1)]; a.rope((0, -.5, -.22), (0, .3, .28), .015); a.rope((0, .3, .28), (0, 1.92, 2.98), .015); tip = V3(0, 1.72, 3.18)
    else: # three legs, one long spar, ropes and weights
        for k in range(3): t = k / 3 * math.tau + math.pi / 6; f = V3(math.cos(t) * 1.35, -.05, math.sin(t) * 1.35); p.tube([f, f * V3(.45, 0, .45) + V3(0, 1.9, 0), V3(math.cos(t) * -.08, 3.4, math.sin(t) * -.08)], [.12, .11, .08], 'BarkPine', 8); lash(p, f * V3(.12, 0, .12) + V3(0, 2.86, 0), f * V3(.05, 0, .05) + V3(0, 3.06, 0), .17, turns=2)
        for k in range(3): t, u = k / 3 * math.tau + math.pi / 6, (k + 1) / 3 * math.tau + math.pi / 6; p.rod((math.cos(t) * .86, 1.15, math.sin(t) * .86), (math.cos(u) * .86, 1.15 + rnd(-.05, .05), math.sin(u) * .86), .05, .05, 'WoodOak', 7)
        lash(p, (0, 2.9, 0), (0, 3.18, 0), .15, turns=5, thick=.02); at = V3(0, 3.42, 0); a.lathe([(.08, -.08), (.13, -.04), (.13, .02), (.09, .06)], 'Iron', sides=10); a.tube([(0, -.35, -2.2), (0, .14, 0), (0, .75, 2.9)], [.12, .11, .06], 'WoodOak', 9); lash(a, (0, .05, -.18), (0, .2, .2), .14, turns=4, thick=.018)
        R = [[(math.cos(b) * r, y, -1.95 + math.sin(b) * r) for b in [j / 9 * math.tau for j in range(9)]] for y, r in ((-.52, .05), (-.62, .22), (-.95, .33), (-1.25, .28), (-1.36, .1))]; a.loft(R, 'Canvas'); [a.tube([V3(math.cos(b) * .05, -.5, -1.95 + math.sin(b) * .05), V3(math.cos(b) * .24, -.62, -1.95 + math.sin(b) * .24), V3(math.cos(b) * .345, -.95, -1.95 + math.sin(b) * .345), V3(math.cos(b) * .27, -1.28, -1.95 + math.sin(b) * .27), V3(0, -1.38, -1.95)], .014, 'Rope', 4) for b in np.linspace(0, math.tau, 6)[:-1]]; a.rope((0, -.3, -1.95), (0, -.52, -1.95), .02); a.rope((0, .72, 2.75), (.25, -2.3, .85), .014, .05, 5); tip = V3(0, .7, 2.82)
    A = a.make(at=at); H = hook_piece(at + tip, {1: 1.6, 2: 1.0, 3: 1.4}[n]); done(f'Harbor/HarborCrane_{n}', p, {}, [A, H])

def net_over(p, h, half, cell=.17, r=.0085, low=.01, stretch=1.):
    """Ropes in squares that lie over things; h(x, z): how high these are."""
    def top(x, z): return max([h(x + a * .05, z + b * .05) for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1))])
    a, b = half; n = int(2 * a / cell); m = int(2 * b / cell)
    xs = np.linspace(-a, a, 17); zs = np.linspace(-b, b, 17); G = np.array([[top(x, z) for z in zs] for x in xs])
    for _ in range(3): Q = np.pad(G, 1, 'edge'); G = np.maximum(G, (Q[2:, 1:-1] + Q[:-2, 1:-1] + Q[1:-1, 2:] + Q[1:-1, :-2]) / 4) # it is stretched between what holds it up
    def at(x, z): i, j = np.interp(x, xs, range(17)), np.interp(z, zs, range(17)); i0, j0 = min(int(i), 15), min(int(j), 15); u, v = i - i0, j - j0; return V3(x, max(low, (G[i0, j0] * (1 - u) + G[i0 + 1, j0] * u) * (1 - v) + (G[i0, j0 + 1] * (1 - u) + G[i0 + 1, j0 + 1] * u) * v) + .012, z)
    for i in range(n + 1): x = -a + 2 * a * i / n; p.tube([at(x + .02 * math.sin(z * 9 + i), z) for z in np.linspace(-b, b, 13)], r, 'Rope', 3)
    for j in range(m + 1): z = -b + 2 * b * j / m; p.tube([at(x, z + .02 * math.sin(x * 8 + j)) for x in np.linspace(-a, a, 13)], r, 'Rope', 3)
    E = [(-a, t) for t in np.linspace(-b, b, 8)] + [(t, b) for t in np.linspace(-a, a, 8)] + [(a, -t) for t in np.linspace(-b, b, 8)] + [(-t, -b) for t in np.linspace(-a, a, 8)]; p.tube([at(*e) for e in E[:-1]], r * 2.2, 'Rope', 5, closed=True)
def CargoPile(n):
    p = Piece('cargo', .004); boxes = []; w = SH.STYLES[1 if n != 4 else 3]
    def crate(x, y, z, s, t=0., k=1): SH.crate(p, V3(x, y, z), about((0, 1, 0), t), s, w, k); boxes.append((x, z, max(s[0], .01) / 2, s[2] / 2, y + s[1]))
    def cask(x, y, z, k=1., lying=None):
        if lying is None: SH.cask(p, V3(x, y, z), about((0, 1, 0), rnd(0, 6)), k, w, 1); boxes.append((x, z, .22 * k, .22 * k, y + .72 * k))
        else: SH.cask(p, V3(x, y + .25 * k, z) - about((0, 1, 0), lying) @ V3(0, 0, .36 * k), about((0, 1, 0), lying) @ about((1, 0, 0), math.pi / 2), k, w, 1); boxes.append((x, z, .3 * k, .3 * k, y + .48 * k))
    def bag(x, y, z, k=1., lying=False, mat='LinenDirty'): sack(p, (x, y, z), about((0, 1, 0), rnd(0, 6)), k, mat, lying); boxes.append((x, z, .2 * k, .2 * k, y + (.32 if lying else .58) * k))
    if n == 1: crate(-.45, 0, -.3, (.85, .7, .8), .06, 2); crate(.42, 0, -.35, (.75, .6, .75), -.1); crate(-.1, .7, -.3, (.6, .5, .6), .25); cask(-.55, 0, .45, 1.1); cask(.0, 0, .5, 1.); bag(.5, 0, .4, 1.1); bag(.75, 0, .1, 1.); bag(.55, .6, -.3, .9, True)
    elif n == 2:
        for i in range(3): cask(-.62 + .62 * i, 0, -.1, 1.2, 0.)
        cask(-.31, .5, -.1, 1.2, 0.); cask(.31, .5, -.1, 1.2, 0.); [p.prism([(0, 0), (.22, 0), (0, .16)], .5, 'WoodOak', (s * .92, 0, -.1), about((0, 1, 0), 0 if s > 0 else math.pi)) for s in (-1, 1)]; crate(.85, 0, .62, (.5, .42, .5), .3); bag(-.8, 0, .65, .9)
    elif n == 3:
        for i, (x, z, y, l) in enumerate(((-.5, -.3, 0, 1), (0, -.35, 0, 1), (.5, -.3, 0, 1), (-.45, .2, 0, 1), (.05, .25, 0, 1), (.52, .22, 0, 1), (-.25, -.15, .3, 1), (.25, -.1, .3, 1), (.0, .15, .3, 1), (0, 0, .6, 1), (.75, .6, 0, 0), (-.7, .62, 0, 0))): bag(x, y, z, 1.15, bool(l), ('LinenDirty', 'Linen', 'Canvas')[i % 3])
    elif n == 4: crate(-.4, 0, 0, (1.1, .9, .9), .04, 2); crate(.62, 0, .1, (.7, .55, .7), -.2, 3); cask(.6, .55, .1, .9); cask(-.6, .9, 0, .85, .8); crate(.0, .9, .0, (.5, .4, .45), .3); p.box((2.1, .1, 1.3), 'WoodOld', (0, -.04, 0), edge=.02); bag(.5, 0, .72, 1.)
    else: # goods for far lands: bales, jars and a chest
        for i, (x, y, z, c) in enumerate(((-.5, 0, -.2, 'Cloth@cargo'), (.35, 0, -.25, 'Linen'), (-.1, .46, -.2, 'Cloth@main'))): p.box((.8, .46, .6), c, (x, y + .23, z), about((0, 1, 0), (.05, -.08, .15)[i]), .07, ends=True); [p.box((.045, .48, .625), 'Rope', V3(x, y + .23, z) + about((0, 1, 0), (.05, -.08, .15)[i]) @ V3(s * .22, 0, 0), about((0, 1, 0), (.05, -.08, .15)[i]), .012, along='y') for s in (-1, 1)]; p.box((.82, .48, .045), 'Rope', (x, y + .23, z), about((0, 1, 0), (.05, -.08, .15)[i]), .012, along='x'); boxes.append((x, z, .4, .3, y + .46))
        for x, z, k in ((-.75, .42, 1.), (-.35, .5, .85), (.05, .42, .95)): p.lathe([(.08, 0), (.17, .1), (.21, .3), (.17, .46), (.09, .53), (.085, .58), (.11, .62), (.08, .62), (.07, .55), (0, .54)], 'Terracotta', (x, 0, z), np.eye(3) * k, 14); p.lathe([(.085, .6), (.08, .66), (0, .68)], 'Linen', (x, 0, z), np.eye(3) * k, 9); boxes.append((x, z, .18, .18, .62))
        crate(.62, 0, .45, (.6, .42, .42), -.15, 2); bag(.9, 0, -.05, .95)
    if n != 3: net_over(p, lambda x, z: max([q[4] for q in boxes if abs(x - q[0]) < q[2] and abs(z - q[1]) < q[3]] + [0]), {1: (1.0, .85), 2: (1.15, .62), 4: (1.05, .75), 5: (1.05, .72)}[n], .2)
    done(f'Harbor/CargoPile_{n}', p)
def hangfish(p, at, k, L=.42, open_=True):
    """Split and hung by the tail."""
    at = np.asarray(at, float); T = about((0, 1, 0), k); q = L; R = []
    for y, w, t in ((0, .1, .01), (-.06, .03, .02), (-.2, .13, .05), (-.5, .2, .06), (-.8, .17, .05), (-.93, .09, .05), (-1., .03, .03)): R.append([at + T @ (V3(x * w * .75, y, z * t) * q) for x, z in ((-1, 0), (-.4, 1), (.4, 1), (1, 0), (.4, -.7), (-.4, -.7))])
    p.loft(R, 'Scales@fish')
def FishRack(n):
    p = Piece('rack', .004); W = 'WoodOld' if n != 1 else 'WoodOak'
    if n == 1:
        for x in (-1.1, 1.1): [p.between((x + rnd(-.03, .03), 0, s * .5), (x, 1.9, -s * .06), .07, .07, W, (1, 0, 0)) for s in (-1, 1)]; lash(p, (x, 1.7, 0), (x, 1.82, 0), .1, turns=3)
        for y, z in ((1.78, 0), (1.25, -.22), (1.25, .22)): p.rod((-1.3, y, z), (1.3, y + .02, z), .032, .028, W, 7); [hangfish(p, (x + rnd(-.02, .02), y - .02, z), rnd(-.4, .4), rnd(.36, .46)) for x in np.linspace(-.95, .95, 9)]
    elif n == 2: # a frame like a table, of thin sticks
        for x in (-1., 1.):
            for z in (-.45, .45): p.rod((x, 0, z), (x + rnd(-.03, .03), 1.05, z), .045, .036, W, 7)
        for z in (-.45, .45): p.rod((-1.15, .98, z), (1.15, .98, z), .035, .035, W, 7)
        for i in range(17): p.rod((-1.0 + .125 * i, 1.02, -.6), (-1.0 + .125 * i, 1.025, .6), .012, .01, 'WoodPale', 5)
        for i in range(14): afish(p, (-.85 + .28 * (i % 7) + rnd(-.03, .03), 1.05, -.24 + .48 * (i // 7)), rnd(-.3, .3), rnd(.36, .44))
        p.rod((-1., .35, -.45), (1., .75, -.45), .025, .025, W, 6)
    else: # poles against each other, over a small smoking fire
        for k in range(4): a = k / 4 * math.tau + .5; p.tube([(math.cos(a) * .9, 0, math.sin(a) * .9), (math.cos(a) * .1, 1.95, math.sin(a) * .1), (-math.cos(a) * .06, 2.3, -math.sin(a) * .06)], [.045, .04, .03], W, 7)
        lash(p, (0, 1.95, 0), (0, 2.15, 0), .12, turns=5, thick=.016)
        for y, r in ((1.0, .55), (1.45, .34)): P = [V3(math.cos(k / 4 * math.tau + .5) * r, y, math.sin(k / 4 * math.tau + .5) * r) for k in range(4)]; [p.rod(P[k] + (P[k] - P[(k + 1) % 4]) * .1, P[(k + 1) % 4] + (P[(k + 1) % 4] - P[k]) * .1, .02, .018, 'WoodPale', 6) for k in range(4)]; [hangfish(p, mix(P[k], P[(k + 1) % 4], t) - V3(0, .01, 0), k * 1.57 + rnd(-.3, .3), .33) for k in range(4) for t in ((.25, .5, .75) if r > .5 else (.35, .7))]
        [p.lathe([(.08, 0), (.1, .06), (.05, .12), (0, .13)], 'StoneRough', (math.cos(a) * .36, 0, math.sin(a) * .36), about((0, 1, 0), a), 7, (1, .8)) for a in np.linspace(0, math.tau, 10)[:-1]]; [log(p, (math.cos(a) * .25, .04, math.sin(a) * .25), (-math.cos(a) * .2, .1, -math.sin(a) * .2), .035, 'BarkOak', 6) for a in (0, 1.1, 2.2)]; p.lathe([(.24, .0), (.12, .05), (0, .06)], 'Ember', sides=9)
    done(f'Harbor/FishRack_{n}', p, {'smoke': (0, .3, 0)} if n == 3 else {})
def hung_net(p, a, b, drop, n=13, m=9, sag=.25, r=.0065, belly=.18, z=0., floats=True, mat='Rope@net', hem=None):
    """A net between two points of a pole; it falls in folds."""
    a, b = np.asarray(a, float), np.asarray(b, float); f = lambda u, v: mix(a, b, u) + V3(0, -sag * 4 * u * (1 - u) * (1 - v * .3) - drop * v * (1 + (.12 * math.sin(u * 7 + 1))), belly * v * math.sin(u * math.pi * 3.2) + z * v)
    for i in range(n + 1): p.tube([f(i / n + .02 * math.sin(v * 9 + i) * (0 < i < n), v) for v in np.linspace(0, 1, 9)], r, mat, 3)
    for j in range(m + 1): p.tube([f(u, j / m + .018 * math.sin(u * 14 + j) * (0 < j < m)) for u in np.linspace(0, 1, 14)], r * (2.2 if j in (0, m) else 1), mat if j not in (0, m) else 'Rope', 3 if j not in (0, m) else 5)
    if floats: [p.ball(f(u, 1), .05, ('WoodPale', 'WoodPainted@accent')[i % 2], 7, (.8, 1.15, .8)) for i, u in enumerate(np.linspace(.03, .97, 9))]
def NetsHanging(n):
    p = Piece('nets', .004)
    if n == 1:
        for x in (-1.6, 0, 1.6): p.tube([(x, -.1, 0), (x + rnd(-.03, .03), 1.1, 0), (x, 2.15, 0)], [.06, .055, .045], 'WoodOld', 8, caps='WoodEnd'); p.rod((x, 1.98, -.16), (x, 2.02, .16), .022, .02, 'WoodOld', 6)
        p.rod((-1.85, 2.08, 0), (1.85, 2.1, 0), .04, .036, 'WoodOld', 7); hung_net(p, (-1.55, 2.06, .06), (-.05, 2.08, .06), 1.45, sag=.12); hung_net(p, (.05, 2.08, -.06), (1.55, 2.08, -.06), 1.15, sag=.3, floats=False, z=-.15)
    elif n == 2: # laid over a wooden horse to be mended
        for x in (-1.1, 1.1): [p.between((x, 0, s * .48), (x, 1.25, -s * .05), .08, .07, 'WoodOak', (1, 0, 0)) for s in (-1, 1)]; p.box((.06, .07, .62), 'WoodOak', (x, .5, 0), edge=.012)
        p.tube([(-1.45, 1.22, 0), (0, 1.25, 0), (1.45, 1.22, 0)], .055, 'WoodOak', 8); [hung_net(p, (-1.2, 1.29, s * .05), (1.2, 1.29, s * .05), 1.05, 17, 7, .03, belly=.1, z=s * .32, floats=s > 0) for s in (-1, 1)]; netheap(p, (.9, 0, .75), .34, .3, floats=4); basket(p, (-.85, 0, .75), .22, .28)
    else: # from a tall mast like a bell
        p.tube([(0, -.1, 0), (0, 1.8, 0), (0, 3.3, 0)], [.09, .08, .055], 'WoodOak', 9); p.ball((0, 3.34, 0), .075, 'WoodDark', 8); [p.box((.09, .5, .06), 'WoodDark', (math.cos(a) * .12, .2, math.sin(a) * .12), about((0, 1, 0), -a + math.pi / 2), .014, along='y') for a in (0, 1.57, 3.14, 4.71)]; top = 3.05; m = 8; k = 18
        f = lambda a, v: V3(math.cos(a) * (.12 + 1.15 * v ** 1.6 * (1 + .1 * math.sin(3 * a))), top - 2.55 * v ** .85 + .1 * math.sin(3 * a) * v, math.sin(a) * (.12 + 1.15 * v ** 1.6 * (1 + .1 * math.sin(3 * a))))
        for i in range(k): a = i / k * math.tau * .86; p.tube([f(a + .03 * math.sin(v * 8 + i), v) for v in np.linspace(0, 1, 9)], .0075, 'Rope@net', 3)
        for j in range(1, m + 1): p.tube([f(a, j / m) for a in np.linspace(0, math.tau * .86, 22)], .0075 if j < m else .017, 'Rope@net' if j < m else 'Rope', 3 if j < m else 5)
        [p.ball(f(a, 1), .05, ('WoodPale', 'WoodPainted@accent')[i % 2], 7, (1, .75, 1)) for i, a in enumerate(np.linspace(0, math.tau * .86, 11))]; [p.rope((0, 3.15, 0), (math.cos(a) * 1.7, 0, math.sin(a) * 1.7), .012) for a in (.4, 2.5, 4.4)]; [p.box((.05, .4, .05), 'WoodOak', (math.cos(a) * 1.7, .08, math.sin(a) * 1.7), about((0, 0, 1), -.3 * math.cos(a)), .01, along='y') for a in (.4, 2.5, 4.4)]
    done(f'Harbor/NetsHanging_{n}', p)
def LobsterPot(n):
    p = Piece('pot', .002)
    if n == 1: # half round, of bent rods and net
        [p.box((.72, .025, .05), 'WoodPale', (0, .03, z), edge=.006, along='x') for z in np.linspace(-.2, .2, 5)]; [p.box((.045, .04, .5), 'WoodOak', (x, .02, 0), edge=.008, along='z') for x in (-.33, 0, .33)]
        for x in (-.33, 0, .33): p.tube([(x, .03 + math.sin(a) * .36, math.cos(a) * .22) for a in np.linspace(0, math.pi, 9)], .015, 'WoodPale', 6)
        for a in np.linspace(.35, math.pi - .35, 5): p.rod((-.36, .03 + math.sin(a) * .37, math.cos(a) * .23), (.36, .03 + math.sin(a) * .37, math.cos(a) * .23), .009, .009, 'WoodPale', 5)
        for i in range(13): x = -.33 + .055 * i; p.tube([(x + .02 * math.sin(a * 6), .035 + math.sin(a) * .352, math.cos(a) * .212) for a in np.linspace(0, math.pi, 11)], .0045, 'Rope@net', 3)
        for a in np.linspace(.15, math.pi - .15, 12): p.tube([(x, .035 + math.sin(a) * .352, math.cos(a) * .212) for x in np.linspace(-.33, .33, 5)], .0045, 'Rope@net', 3)
        for s in (-1, 1): [p.tube([(s * .33, .04 + math.sin(a) * r * 1.5 + .02, math.cos(a) * r) for a in np.linspace(0, math.pi, 7)], .0045, 'Rope@net', 3) for r in (.06, .12, .17)]; [p.rope((s * .33, .07, 0), (s * .33, .03 + math.sin(a) * .35, math.cos(a) * .21), .0045, sides=3) for a in np.linspace(.2, math.pi - .2, 7)]
        p.tube(soft([(-.33, .2, .2), (-.45, .1, .32), (-.3, .012, .42), (-.05, .012, .4)], 3), .012, 'Rope', 5)
    else: # woven like a basket
        T = ONE if n == 2 else about((0, 0, 1), 1.25); at = V3(0, 0, 0) if n == 2 else V3(.3, .235, 0); f = lambda a, y: at + T @ V3(math.cos(a) * np.interp(y, (0, .08, .3, .42, .46, .42), (.24, .29, .28, .17, .1, .06)), y, math.sin(a) * np.interp(y, (0, .08, .3, .42, .46), (.24, .29, .28, .17, .1)))
        [p.tube([f(a, y) for y in np.linspace(0, .46, 7)], .011, 'Wicker', 5) for a in np.linspace(0, math.tau, 19)[:-1]]
        for k in range(12): y = .015 + .04 * k; p.tube([f(a, y) + T @ V3(math.cos(a), 0, math.sin(a)) * .009 * (1 if (i + k) % 2 else -1) for i, a in enumerate(np.linspace(0, math.tau, 19)[:-1])], .012 if k not in (0, 6, 11) else .02, 'Wicker', 4, closed=True)
        p.lathe([(.23, -.01), (.23, .015)], 'Wicker', at, T, 14); p.lathe([(.1, .47), (.115, .46), (.07, .3), (.06, .3), (.085, .46)], 'WoodDark', at, T, 12) if False else p.ring(.1, .022, 'Wicker', at + T @ V3(0, .465, 0), T, 14, 5)
        p.tube(soft([f(.4, .3), f(.4, .3) + V3(.12, -.08, .1), V3(.42, .014, .3), V3(.2, .014, .42), V3(-.05, .014, .4)], 3), .012, 'Rope', 5); c = V3(-.08, .035, .42) if n == 2 else V3(-.3, .05, .3); p.ball(c, .05, 'WoodPainted@accent', 8, (1, 1.2, 1))
        if n == 3: # and the one who got out
            c = V3(-.35, .045, .12); M = 'Shell@accent'; p.loft([[c + V3(x * w, y * h + .005, z) for x, y in ((-1, 0), (-.6, .8), (0, 1), (.6, .8), (1, 0), (0, -.6))] for z, w, h in ((-.1, .02, .02), (-.05, .035, .035), (0, .038, .038), (.03, .03, .03), (.06, .027, .028), (.09, .024, .024), (.12, .03, .012), (.15, .035, .006))], M)
            for s in (-1, 1): p.tube([c + V3(s * .03, 0, -.06), c + V3(s * .08, .01, -.1), c + V3(s * .07, .01, -.15)], [.009, .01, .014], M, 5); [p.loft([[c + V3(s * .07 + x * w + s * k * .018 * t, .012 + y * .014, -.15 - .09 * t) for x, y in ((-1, 0), (0, 1), (1, 0), (0, -1))] for t, w in ((0, .012), (.45, .02 if k > 0 else .012), (1, .003))], M) for k in (-1, 1)]; [p.tube([c + V3(s * .03, 0, .0 + .025 * i), c + V3(s * .075, .02, .01 + .035 * i), c + V3(s * .095, -.035, .02 + .04 * i)], [.006, .005, .002], M, 4) for i in range(3)]; p.tube([c + V3(s * .012, .02, -.1), c + V3(s * .06, .09, -.2), c + V3(s * .14, .1, -.28)], [.004, .003, .001], M, 4)
    done(f'Harbor/LobsterPot_{n}', p)
def big_anchor(p, at, T, size, wood='WoodOak', mat='Iron', broken=False):
    q = Piece(); q.tube([(0, y, 0) for y in (0, .5, 1.1, 1.5)], [.075, .062, .05, .045], mat, 8); q.ring(.13, .024, mat, (0, 1.62, 0), about((1, 0, 0), math.pi / 2), 16, 7); A = [V3(math.sin(a) * .72, .72 - math.cos(a) * .74, 0) for a in np.linspace(-1.15, 1.15, 13)]; q.tube(A, [.022 + .055 * math.sin(math.pi * (i + .5) / 13) for i in range(13)], mat, 8)
    for s in (-1, 1):
        if broken and s > 0: continue
        c = A[10 if s > 0 else 2]; d = unit((A[12] - A[9]) if s > 0 else (A[0] - A[3])); F = np.stack([V3(0, 0, 1), d, np.cross(V3(0, 0, 1), d)], 1); q.prism([(0, .24), (.07, .12), (.13, -.04), (.08, -.15), (-.08, -.15), (-.13, -.04), (-.07, .12)], .035, mat, c + V3(-s * .05, .035, 0), F, .01)
    if wood: [q.box((.075, .15, 1.5), wood, (s * .04, 1.3, 0), edge=.03, along='z', ends=True) for s in (-1, 1)]; [q.box((.17, .165, .05), mat, (0, 1.3, z), edge=.012, along='x') for z in (-.55, -.25, .25, .55)]
    else: q.tube([(0, 1.3, -.62), (0, 1.3, .5), (0, 1.26, .62), (0, 1.16, .64)], .03, mat, 7); [q.ball((0, y, z), .05, mat, 7) for y, z in ((1.3, -.64), (1.14, .64))]
    p.add(q, at, T, size)
def Anchor(n):
    p = Piece('anchor')
    if n == 1: big_anchor(p, (0, .0, .1), about((1, 0, 0), -.0) @ about((0, 0, 1), -.62) if False else about((1, 0, 0), .0), 1., 'WoodOak'); P = []; [p.tube([V3(.0, 1.62, .02) + V3(math.sin(a) * .1, -.16 + math.cos(a) * .2, .05) for a in np.linspace(0, math.tau, 9)[:-1]], .02, 'Rope', 5, closed=True)]; p.tube(soft([(.05, 1.5, .08), (.3, .6, .3), (.55, .03, .45), (.2, .03, .7), (-.4, .03, .6), (-.7, .03, .25)], 3), .022, 'Rope', 5); p.lathe([(.5, -.06), (.46, .06), (.3, .1), (0, .11)], 'StoneRough', (0, -.02, .1), sides=11)
    elif n == 2: big_anchor(p, (0, .16, .7), about((1, 0, 0), -math.pi / 2 + .09) @ about((0, 1, 0), .5), 1.05, None, 'IronRust'); links = soft([(.0, .12, -1.0), (.25, .03, -1.15), (.6, .03, -.95), (.75, .03, -.5), (.62, .03, 0.), (.8, .03, .4)], 5); [p.tube([links[i] + about((0, 1, 0), math.atan2(*(links[i + 1] - links[i])[[0, 2]])) @ (V3(math.cos(a) * .035, .0, math.sin(a) * .07) if i % 2 else V3(0, math.cos(a) * .035 + .012, math.sin(a) * .07)) for a in np.linspace(0, math.tau, 9)[:-1]], .013, 'IronRust', 5, closed=True) for i in range(len(links) - 1)]
    else: # of old times: a stone in a wooden fork
        T = about((1, 0, 0), -.95); at = V3(0, .22, .55); f = lambda *v: at + T @ V3(*v); p.tube([f(0, 0, 0), f(0, .7, 0), f(0, 1.35, .02)], [.075, .06, .05], 'WoodOld', 8); [p.tube(soft([f(0, .05, 0), f(s * .25, .02, .0), f(s * .5, .26, .0), f(s * .6, .5, 0)], 2), [.075, .075, .068, .058, .046, .034, .012], 'WoodOld', 8) for s in (-1, 1)]; [lash(p, f(0, y, 0), f(0, y + .14, 0), .09, turns=4, thick=.017) for y in (.08, .9)]; p.lathe([(.12, -.42), (.17, -.3), (.18, 0), (.165, .3), (.11, .42)], 'StoneRough', f(0, .95, .09), T @ about((0, 0, 1), math.pi / 2), 8, (1, .7)); p.tube(soft([f(0, 1.3, .04), f(.02, 1.45, .05), V3(.25, .03, -.85), V3(.6, .03, -.5), V3(.5, .03, .0)], 3), .02, 'Rope', 5)
    done(f'Harbor/Anchor_{n}', p)
def Buoy(n):
    p = Piece('buoy'); S = {}
    if n == 1: # a cask with a pole and a lantern
        SH.cask(p, V3(0, -.42, 0), ONE, 1.5, SH.STYLES[1], 1); p.rod((0, .5, 0), (0, 1.9, 0), .045, .035, 'WoodOak', 8); [p.between((math.cos(a) * .3, .62, math.sin(a) * .3), (math.cos(a) * .03, 1.35, math.sin(a) * .03), .045, .04, 'WoodOak') for a in np.linspace(0, math.tau, 5)[:-1]]; SH.lantern(p, V3(0, 1.95, 0), 3, 'Iron'); S['light'] = (0, 2.17, 0); p.box((.012, .3, .42), 'Cloth@accent', (0, 1.55, .25), about((1, 0, 0), .06), .003, along='z')
    elif n == 2: # painted, of iron and wood
        p.lathe([(.1, -.9), (.34, -.45), (.62, -.1), (.64, .05), (.55, .15), (.2, .2), (0, .2)], 'WoodPainted@accent', sides=16); p.lathe([(.645, -.06), (.665, -.05), (.665, .02), (.645, .03)], 'Iron', sides=16); [p.tube([(math.cos(a) * .46, .15, math.sin(a) * .46), (math.cos(a) * .3, .9, math.sin(a) * .3), (math.cos(a) * .17, 1.5, math.sin(a) * .17)], .03, 'Iron', 6) for a in np.linspace(.4, math.tau + .4, 5)[:-1]]; [p.ring(r, .02, 'Iron', (0, y, 0), sides=14, around=5) for r, y in ((.33, .8), (.2, 1.42))]; p.lathe([(.22, 1.46), (.22, 1.5)], 'Iron', sides=12); SH.lantern(p, V3(0, 1.53, 0), 1, 'BronzeGreen@metal'); S['light'] = (0, 1.75, 0); p.lathe([(.02, 1.32), (.05, 1.3), (.09, 1.12), (.14, 1.0), (.12, 1.0), (0, 1.2)], 'Bronze', sides=12); p.ring(.06, .013, 'Iron', (0, -.96, 0), about((1, 0, 0), 1.57), 10, 5)
    else: # a fisherman's: floats of cork tied to a stick with a flag
        p.rod((0, -.8, 0), (.06, 1.7, 0), .022, .014, 'WoodPale', 6); [p.lathe([(.1, 0), (.19, .02), (.21, .08), (.19, .14), (.1, .16)], ('WoodPale', 'WoodPainted@accent', 'WoodPale')[i], (0, -.18 + .165 * i, 0), about((0, 0, 1), rnd(-.04, .04)), 11) for i in range(3)]; p.lathe([(.07, 0), (.09, .12), (.05, .22)], 'StoneRough', (0, -.95, 0), sides=7); lash(p, (0, .33, 0), (0, .45, 0), .035, turns=4, thick=.01); SH.lantern(p, V3(.16, .75, 0), 3, 'Iron') if False else None
        p.loft([[(.055 + .0, 1.62, 0), (.055, 1.3, 0), (.043, 1.3, 0), (.043, 1.62, 0)], [(.09, 1.6, .22), (.08, 1.28, .2), (.07, 1.28, .2), (.08, 1.6, .22)], [(.05, 1.52, .45), (.045, 1.36, .43), (.035, 1.36, .43), (.04, 1.52, .45)]], 'Cloth@accent'); p.tube([(.04, 1.0, 0), (.04, 1.05, -.12), (.05, 1.0, -.2)], .012, 'Iron', 5); p.lathe([(.02, 0), (.055, .02), (.06, .13), (.03, .17)], 'Glass@glass', (.05, .8, -.2), sides=8); p.lathe([(.065, 0), (.065, .02)], 'Iron', (.05, .785, -.2), sides=8); p.lathe([(.07, 0), (.02, .06), (0, .065)], 'Iron', (.05, .965, -.2), sides=8); S['light'] = (.05, .88, -.2)
    done(f'Harbor/Buoy_{n}', p, S)
def WallWheel(n):
    """An old ship's wheel for a wall: its back to -z."""
    w = SR.wheel(3 if n == 2 else 1); p = Piece('mount'); p.lathe([(.16, 0), (.16, .02), (.12, .035), (.06, .05), (.05, .12)], 'WoodDark', (0, 0, -.14), about((1, 0, 0), math.pi / 2), 14)
    if n == 2: coil(p, V3(.3, .28, .07), .22, about((0, 0, 1), -.1), 3); hung_net(p, (-.62, .3, -.08), (.62, .42, -.08), .75, 12, 7, .1, belly=.03, floats=True)
    finish(f'Harbor/ShipWheel_{n}', [p.make(), w], {})
def RopeCoil(n):
    p = Piece('rope')
    if n == 1: # flat, turn within turn
        P = []; [P.append((math.cos(i * .42) * (.06 + .0091 * i * .42 * 1.45 * 1.0), .024 + .004 * math.sin(i), math.sin(i * .42) * (.06 + .0091 * i * .42 * 1.45))) for i in range(int(math.tau * 7 / .42))]; r = lambda i: .06 + .045 * i * .42 / math.tau; p.tube([(math.cos(i * .42) * r(i), .023, math.sin(i * .42) * r(i)) for i in range(105)], .0235, 'Rope', 5); e = r(104); p.tube(soft([(math.cos(104 * .42) * e, .023, math.sin(104 * .42) * e), (.1, .023, .5), (.4, .023, .52)], 3), .0235, 'Rope', 5)
    elif n == 2: # high, as it is laid down for use
        P = [(math.cos(i * .5) * (.3 + .016 * math.sin(i * .37) - .03 * (i / 126)), .03 + .05 * (i * .5 / math.tau) * .92, math.sin(i * .5) * (.3 + .016 * math.cos(i * .53))) for i in range(100)]; p.tube(P, .028, 'Rope', 5); p.tube([(q[0] * .82, q[1], q[2] * .82) for q in P[:88]], .028, 'Rope', 5); p.tube(soft([P[-1], (.25, .4, .2), (.48, .12, .2), (.6, .028, .35), (.4, .028, .6)], 3), .028, 'Rope', 5)
    elif n == 3: # tied up in the middle, thrown down
        for i in range(7): b = rnd(-.12, .12); p.tube([(math.sin(a) * (.42 + .02 * i) + rnd(-.01, .01), .03 + .028 * i * (.45 + .55 * math.cos(a) ** 2) + .012 * abs(math.sin(a * 2)), math.cos(a) * (.13 + .012 * i) * (.5 + .5 * abs(math.sin(a))) + b * .3) for a in np.linspace(0, math.tau, 17)[:-1]], .021, 'Rope', 5, closed=True)
        [p.tube([(-.05 + .036 * k, .09 + math.sin(a) * .1, math.cos(a) * .115) for a in np.linspace(0, math.tau, 11)[:-1]], .021, 'Rope', 5, closed=True) for k in range(4)]
    else: # thick hawser on a peg board
        p.box((.5, .14, .06), 'WoodDark', (0, 1.5, -.03), edge=.016, ends=True); [p.tube([(x, 1.5, 0), (x, 1.52, .1), (x, 1.58, .16)], [.026, .024, .022], 'WoodOak', 7) for x in (-.12, .12)]
        for i in range(6): p.tube([(math.sin(a) * (.19 + .018 * i) + rnd(-.008, .008), 1.56 - .36 - .02 * i + math.cos(a) * (.37 + .014 * i), .045 + .02 * (i % 3) + .02 * math.cos(a * 2)) for a in np.linspace(0, math.tau, 17)[:-1]], .022, 'Rope', 5, closed=True)
        [p.tube([(math.cos(a) * .1, 1.42 - .045 * k, .06 + math.sin(a) * .07) for a in np.linspace(0, math.tau, 9)[:-1]], .02, 'Rope', 5, closed=True) for k in range(3)]
    done(f'Harbor/RopeCoil_{n}', p)
def Oars(n):
    q = Piece('oars')
    def add(at, way, L, blade, mat): # points of an oar, without a node of its own
        p = Piece('o'); f = facing(way); ln = lambda z: np.asarray(at, float) + f @ V3(0, 0, z); p.tube([ln(z) for z in (0, .05, .16, .18, L * .3, L - .6, L - .1)], [.015, .019, .017, .026, .027, .024, .017], mat, 7); p.lathe([(.031, -.09), (.035, -.07), (.035, .07), (.031, .09)], 'Leather', ln(L * .3), upto(f[:, 2]), 8); p.loft([[np.asarray(at, float) + f @ V3(x * w, y * t, z) for x, y in ((-1, 0), (-.25, 1), (.25, 1), (1, 0), (.25, -1), (-.25, -1))] for z, w, t in ((L - .62, .02, .018), (L - .5, .05, .015), (L - .3, .075, .01), (L - .04, .08, .007), (L, .065, .005))], blade); q.add(p)
    if n == 1: [add((x0, .0 if False else .02, .1), (x1 - x0, 2.2, -.26), 2.35 + .06 * i, c, 'WoodPale') for i, (x0, x1, c) in enumerate(((-.28, -.1, 'WoodPainted@main'), (-.02, -.05, 'WoodPale'), (.25, .12, 'WoodPainted@main')))]
    else: # on two brackets on a wall
        [q.box((.07, .55, .05), 'WoodDark', (x, 1.45, -.025), edge=.012, along='y') for x in (-.6, .6)]; [q.tube([(x, 1.32 + .3 * k, 0), (x, 1.3 + .3 * k, .1), (x, 1.36 + .3 * k, .17)], [.02, .022, .016], 'Iron', 6) for x in (-.6, .6) for k in (0, 1)]; add((-1.2, 1.355, .1), (1, .0, 0), 2.4, 'WoodRed', 'WoodOak'); add((1.15, 1.655, .1), (-1, .0, 0), 2.35, 'WoodRed', 'WoodOak'); coil(q, V3(.6, 1.35, .1), .18)
    done(f'Harbor/Oars_{n}', q)
def FishCrate(n):
    p = Piece('crate', .004); W = ('WoodPale', 'WoodOld', 'WoodOak')[n - 1]
    if n < 3:
        a, h, b = (.75, .26, .48) if n == 1 else (.68, .3, .5)
        for i in range(2): y = h * (i + .5) / 2 + .02; [p.box((a, h / 2 - .02, .02), W, (0, y, s * b / 2), edge=.005) for s in (-1, 1)]; [p.box((.02, h / 2 - .02, b), W, (s * a / 2, y, 0), edge=.005, along='z') for s in (-1, 1)]
        [p.box((a, .02, b / 4 - .012), W, (0, .02, b * (i + .5) / 4 - b / 2), edge=.004, along='x') for i in range(4)]; [p.box((.045, h + .02, .045), 'WoodDark', (s * (a / 2 - .03), h / 2 + .02, t * (b / 2 - .03)), edge=.008) for s in (-1, 1) for t in (-1, 1)]; p.box((a - .05, .02, b - .05), 'Straw', (0, h * .55, 0), edge=.006)
        for i in range(12 if n == 1 else 9): afish(p, (rnd(-.5, .5) * (a - .3), h * .62 + .022 * (i // 3), rnd(-.5, .5) * (b - .3)), rnd(-.5, .5) + math.pi / 2 + (math.pi if i % 2 else 0), rnd(.32, .42) if n == 1 else rnd(.25, .3), mat='Scales@fish' if n == 1 or i % 3 else 'Scales@accent')
        if n == 2: p.box((a + .02, .02, .13), 'WoodPale', (.05, h + .05, .12), about((0, 0, 1), .06), .005)
    else: # a tub with ice cold water, a big one and its tail
        p.lathe([(.0, 0), (.3, 0), (.34, .0), (.38, .34), (.35, .34), (.32, .06), (0, .05)][1:], W, sides=16); [p.lathe([(.342 + k * .115, k), (.35 + k * .115, k + .005), (.355 + k * .115, k + .035), (.345 + k * .115, k + .04)], 'Iron', sides=16) for k in (.04, .25)]; p.lathe([(.34, .24), (.345, .255), (0, .262)], 'Water', sides=16); afish(p, (0, .28, .02), .4, .62); afish(p, (-.1, .3, -.13), 1.1, .36); afish(p, (.12, .3, .16), 2.7, .34); T = about((1, 0, 0), -1.0); afish(p, (.2, .38, -.14), 0, .4, T); [p.box((.16, .035, .04), 'WoodDark', (s * .41, .3, 0), edge=.008) for s in (-1, 1)]
    done(f'Harbor/FishCrate_{n}', p)
def Seagull(n):
    c = FH.Carving(); k = c.skin; b = c.body
    if n == 1: # it stands and looks aside
        c.egg((0, .235, 0), (.062, .062, .125), about((1, 0, 0), -.28)); c.limb([(0, .27, .07), (0, .33, .1), (0, .375, .11)], [.05, .036, .034]); H = V3(0, .385, .115); T = about((0, 1, 0), .5); L = [(s * .028, .18, .0, .0) for s in (-1, 1)]
    else: # it sits on its belly
        c.egg((0, .085, 0), (.072, .068, .13), about((1, 0, 0), -.12)); c.limb([(0, .12, .08), (0, .165, .1), (0, .19, .1)], [.052, .04, .035]); H = V3(0, .2, .105); T = about((0, 1, 0), -.25); L = []
    q = lambda *v: H + T @ V3(*v); c.egg(q(0, .002, .008), (.034, .033, .044), T); bill = Piece(); bill.tube([q(0, -.004, .04), q(0, -.005, .07), q(0, -.012, .088), q(0, -.026, .092)], [.013, .011, .009, .002], 'Horn@bill', 7); [bill.ball(q(s * .029, .01, .026), .0055, 'WoodDark', 6) for s in (-1, 1)]
    y = .235 if n == 1 else .085; g = Piece(); up = -.28 if n == 1 else -.1
    for s in (-1, 1): # folded wings
        for i in range(6): t = i / 5; FH.feather(g, (s * (.05 + .012 * math.sin(t * 3)), y + .035 - .022 * t, .06 - .03 * t), (-s * .12, -.22 + up * .5 + .05 * t, -1), (s, .55, 0), .21 + .045 * (1 - t), .045, -.12, .006, 4)
        for i in range(5): t = i / 4; FH.feather(g, (s * (.056 + .005 * math.sin(t * 3)), y + .04 - .02 * t, .075 - .012 * t), (-s * .04, -.2 + up * .4, -1), (s, .5, 0), .11, .036, -.1, .006)
        FH.feather(bill, (s * .022, y + .012 + up * .13, -.12), (-s * .16, -.12 + up * .4, -1), (s, .5, 0), .13, .022, -.1, .005, 4)
    for i in range(5): FH.feather(k, (0, y - .005 + up * .1, -.09), (math.sin((i - 2) * .16), up * .55, -1), (0, 1, 0), .1, .034, 0, .005)
    for s, _, _, _ in [(1, 0, 0, 0), (-1, 0, 0, 0)] if n == 1 else []: bill.tube([(s * .026, .18, -.005), (s * .028, .09, -.012), (s * .028, .008, .0)], [.01, .006, .006], 'Horn@bill', 5); [bill.tube([(s * .028, .008, 0), (s * .028 + a * .03, .004, .035 if a else .045)], [.005, .003], 'Horn@bill', 4) for a in (-1, 0, 1)]; bill.prism([(-.024, .036), (0, .044), (.024, .036), (0, -.002)], .003, 'Horn@bill', (s * .028, .003, 0), about((1, 0, 0), math.pi / 2))
    o = c.make('gull', 'Feathers', 1300, .006, 5, .0); bill.M = ['WoodDark' if m == 'M' else m for m in bill.M]; g.M = ['Feathers@coat'] * len(g.M); o = join([o, bill.make('bill'), g.make('wings')], 'gull'); soften(o, 48); finish(f'Harbor/Seagull_{n}', [o], {})
def SeaChest(n):
    p = Piece('chest', .003); L = Piece('lid', .003); a, h, b = (.95, .42, .52) if n != 3 else (.8, .38, .46); W = ('WoodOak', 'WoodPainted@main', 'WoodOld')[n - 1]; M = ('Iron', 'Brass', 'IronRust')[n - 1]
    lean = .03 if n == 2 else 0.
    for i in range(3): y = .04 + h * (i + .5) / 3; g = lean * (1 - (i + .5) / 3); [p.box((a + 2 * g - .02, h / 3 - .005, .028), W, (0, y, s * (b / 2 - .014 + g)), about((1, 0, 0), -s * lean * 1.5), .006) for s in (-1, 1)]; [p.box((.028, h / 3 - .005, b + 2 * g - .05), W, (s * (a / 2 - .014 + g), y, 0), about((0, 0, 1), s * lean * 1.5), .006, along='z') for s in (-1, 1)]
    p.box((a + .06 + lean * 2, .06, b + .06 + lean * 2), 'WoodDark', (0, .05, 0), edge=.018, along='x', ends=True); p.box((a - .05, .02, b - .05), 'WoodPale', (0, .1, 0), edge=.004)
    for x in (-.3, .3) if n != 3 else (-.24, .24): [p.box((.045, h + .02, .01), M, (x * a, .05 + h / 2, s * (b / 2 + .003 + lean * .5)), about((1, 0, 0), -s * lean * 1.5), .003, along='y') for s in (-1, 1)]; p.studs([(x * a, y, b / 2 + .008 + lean * .5) for y in (.14, .27, .4)], (0, 0, 1), .009, M)
    for s in (-1, 1): # rope handles
        x = s * (a / 2 + lean * .5); p.box((.05, .07, .22), 'WoodDark', (x + s * .02, .32, 0), edge=.012, along='z'); p.tube([(x + s * .045, .315, z) if abs(z) > .1 else (x + s * .06, .22 + 1.8 * z * z, z) for z in np.linspace(-.11, .11, 9)], .013, 'Rope', 6); [p.ball((x + s * .045, .32, z), .02, 'Rope', 6) for z in (-.11, .11)]
    top = h + .045
    if n == 2: # a rounded lid
        R = [[(x, math.sin(t) * .15 + .02, b / 2 + math.cos(t) * (b / 2 + .012)) for t in np.linspace(0, math.pi, 9)] + [(x, .0, .0), (x, 0, b)][::1] for x in (-a / 2 - .01, 0, a / 2 + .01)]; L.loft(R, W); L.angle = 50; [L.beam([(x * a, math.sin(t) * .155 + .024, b / 2 + math.cos(t) * (b / 2 + .018)) for t in np.linspace(0, math.pi, 9)], (1, 0, 0), .045, .012, M, OCT(.2)) for x in (-.3, .3)]
    else: [L.box((a + .03, .035, b / 3 - .004 + .01), W, (0, .018, b * (i + .5) / 3), edge=.01, along='x', steps=1) for i in range(3)]; [L.box((.06, .025, b - .03), 'WoodDark', (x * a, .045, b / 2), edge=.008, along='z') for x in (-.42, .42)] if n == 1 else None; [L.box((.045, .01, b + .02), M, (x * a, .04, b / 2), edge=.003, along='z') for x in ((-.3, .3) if n == 1 else (-.24, .24))]
    L.box((a + .04, .05, .022), 'WoodDark', (0, .0, b + .012), edge=.007); L.prism([(-.025, .0), (.025, 0), (.022, -.11), (0, -.13), (-.022, -.11)], .012, M, (0, .02, b + .03), edge=.003); p.prism([(-.07, -.08), (.07, -.08), (.08, 0), (.07, .07), (-.07, .07), (-.08, 0)], .014, M, (0, h - .06, b / 2 + .006), edge=.004); p.ball((0, h - .075, b / 2 + .02), .011, 'WoodDark', 5)
    if n == 3: p.box((.4, .1, .02), 'WoodPale', (-.1, .2, b / 2 + .012), about((0, 0, 1), .08), .004); [L.lathe([(.03, 0), (.025, .015), (.01, .024)], 'StonePale', (x, .035, z), sides=5) for x, z in ((.3, .1), (.33, .16), (-.31, .35), (.27, .13))]
    if n == 1: FH.scroll(p, (-.18, .24, b / 2 + .008), ONE, .07, .01, 1.4, [(.02, -.09), (.12, -.07)]); FH.scroll(p, (.18, .24, b / 2 + .008), np.diag([-1., 1, 1]), .07, .01, 1.4, [(.02, -.09), (.12, -.07)]); p.M = ['WoodPainted@trim' if m == 'M' else m for m in p.M]
    lid = L.make(at=(0, top, -b / 2)); finish(f'Harbor/SeaChest_{n}', [p.make(), lid], {})
def clear_glass():
    """The library's glass is not clear. This one is mostly holes: only its streaks of light are there."""
    d = os.path.join(ASSETS, 'Materials', 'Harbor_Bottle'); os.makedirs(d, exist_ok=True); N = 256; g = np.random.default_rng(4); v, u = np.mgrid[0:N, 0:N] / N; a = np.zeros((N, N))
    for _ in range(9): c, w, q = g.random(), g.uniform(.006, .022), g.random(); x = np.abs((u - c + .012 * np.sin((v + q) * math.tau) + .5) % 1 - .5); a = np.maximum(a, (x < w * (.55 + .45 * np.sin((v * 2 + q) * math.tau))) * 1.)
    for _ in range(14): c, e, r = g.random(), g.random(), g.uniform(.004, .01); a = np.maximum(a, (np.hypot((u - c + .5) % 1 - .5, (v - e + .5) % 1 - .5) < r) * 1.)
    def write(name, px, kind):
        i = bpy.data.images.new(name, N, N, alpha=True); i.colorspace_settings.name = 'sRGB' if name == 'Color' else 'Non-Color'; i.pixels.foreach_set(px.astype(np.float32).ravel()); i.file_format = kind; i.filepath_raw = os.path.join(d, name + ('.png' if kind == 'PNG' else '.jpg')); i.save()
    one = np.ones((N, N)); write('Color', np.dstack([one * .82, one * .93, one * .88, a]), 'PNG'); write('Normal', np.dstack([one * .5, one * .5, one, one]), 'JPEG'); write('ORM', np.dstack([one, one * .12, one * 0, one]), 'JPEG')
    open(os.path.join(d, 'material.json'), 'w', newline='\n').write('{"meters": 0.25, "alphaTest": 0.5, "doubleSided": true}\n')
def ShipInBottle(n):
    p = Piece('bottle'); r = .07; T = about((1, 0, 0), math.pi / 2) if False else about((0, 0, 1), -math.pi / 2); c = V3(-.11, .105 if n == 1 else .1, 0)
    if n == 1: line = [(.03, 0), (.066, .006), (r, .02), (r, .17), (.055, .2), (.026, .225), (.021, .25), (.021, .29), (.026, .292), (.026, .305), (.019, .306)]
    else: line = [(.03, .0), (.06, .004), (.086, .04), (.09, .085), (.082, .13), (.05, .17), (.024, .19), (.02, .25), (.026, .255), (.026, .27), (.019, .271)]; r = .09
    [p.box((.02, .05, .13), 'WoodDark', (x, .027, 0), edge=.006, along='z') for x in (-.07, .06)]; [p.prism([(-.065, 0), (.065, 0), (.06, .03), (.02, .012), (-.02, .012), (-.06, .03)], .02, 'WoodDark', (x, .04, 0), about((0, 1, 0), math.pi / 2), .004) for x in (-.07, .06)]; p.box((.24, .016, .11), 'WoodDark', (-.005, .008, 0), edge=.005, along='x')
    x0 = -.09; w0 = c[1] - r * .52 # the sea and the ship within
    W = [[(x, w0 + .003 * math.sin(x * 170 + z * 40), z) for z in np.linspace(-.8, .8, 7) * r] + [(x, c[1] - math.sqrt(max((r * .95) ** 2 - z * z, 0)), z) for z in np.linspace(.8, -.8, 7) * r] for x in np.linspace(-.105 + .02, .055, 9)]; p.loft(W, 'Glaze@sea'); s = Piece(); L = .06
    s.loft([[(x, .022 * (1 + .25 * abs(x / L) ** 3), z * wd) for z in (-1, 1)][:1] + [(x, 0 + .006 * abs(x / L) ** 3, 0.)] + [(x, .022 * (1 + .25 * abs(x / L) ** 3), wd)] for x, wd in ((-L, .011), (-.03, .0155), (0, .016), (.035, .012), (.062, .001))], 'WoodRed'); m = (-.032, .0, .03) if n == 1 else (-.018, .02)
    for i, x in enumerate(m):
        t = (.074, .088, .078)[i] if n == 1 else (.1, .092)[i]; s.rod((x, .018, 0), (x, t, 0), .0012, .0008, 'WoodDark', 5)
        for y0, y1, w in ((.032, .052, .02), (.056, .073, .015)) if n == 1 else ((.034, .06, .022), (.064, .086, .015)): s.loft([[(x + .004 + .006 * math.sin(math.pi * v) * (1 - (z / w) ** 2 * .6), lerp(y0, y1, v), z * (1 - .15 * v)) for z in np.linspace(-w, w, 5)] + [(x + .003 + .006 * math.sin(math.pi * v) * (1 - (z / w) ** 2 * .6), lerp(y0, y1, v), z * (1 - .15 * v)) for z in np.linspace(w, -w, 5)] for v in np.linspace(0, 1, 4)], 'Linen')
    s.rod((.055, .024, 0), (.083, .036, 0), .0012, .0007, 'WoodDark', 5); s.loft([[(.03, .07, 0), (.034, .034, 0), (.033, .034, .0008), (.03, .07, .0008)], [(.079, .037, 0), (.079, .036, 0), (.079, .036, .0008), (.079, .037, .0008)]], 'Linen'); p.add(s, (-.02 if n == 1 else -.025, w0 - .004, 0)); p.lathe([(.0175, .0), (.0175, .03)], 'WoodPale', c + T @ V3(0, line[-1][1] - .02, 0), T, 9); [p.ring(line[6][0] + .003, .004, 'Rope', c + T @ V3(0, line[6][1] + .006 * i, 0), T, 12, 5) for i in range(4)]
    a, b = (3, 5) if n == 1 else (2, 6); g = Piece('glass'); g.angle = 60; g.lathe(line[:a], 'Glass@clear', c, T, 20); g.lathe(line[a - 1:b + 1], 'Harbor_Bottle', c, T, 28); g.lathe(line[b:], 'Glass@clear', c, T, 20); clear_glass(); finish(f'Harbor/ShipInBottle_{n}', [p.make(), g.make()], {})

# ---------------------------------------------------------------- loose things of the ship
def Capstan(n):
    p = Piece('base', .003); d = Piece('drum', .003); w = SH.STYLES[n]; D, B, M = w['dark'], w['timber'], w['metal']; p.lathe([(.56, 0), (.56, .06), (.5, .1), (.3, .12)], D, sides=14); [p.box((.09, .05, .16), IRON_, (math.cos(a) * .5, .11, math.sin(a) * .5), about((0, 1, 0), math.pi / 2 - a), .012, along='z') for a in np.linspace(0, math.tau, 9)[:-1]]
    d.lathe([(.3, .12), (.24, .2), (.2, .45), (.23, .68), (.26, .74)], B, sides=12); m = 6 if n != 2 else 8
    for i in range(m): a = i / m * math.tau; T = about((0, 1, 0), -a); d.prism([(.18, .13), (.36, .13), (.29, .25), (.255, .5), (.28, .72), (.18, .74)], .075, D, (0, 0, 0), T, .012)
    d.lathe([(.3, .73), (.4, .75), (.42, .78), (.42, .94), (.39, .97), (.1, .99), (0, .99)], D, sides=16); [d.box((.12, .09, .09), 'WoodDark', (math.cos(a) * .375, .86, math.sin(a) * .375), about((0, 1, 0), -a), .008) for a in np.linspace(0, math.tau, m + 1)[:-1]]; [d.lathe([(.42, h), (.43, h + .006), (.43, h + .03), (.42, h + .036)], IRON_ if n != 2 else M, sides=16) for h in (.775, .91)]; d.lathe([(.13, .98), (.12, 1.01), (.05, 1.03), (.05, 1.06), (0, 1.07)], M, sides=12)
    [d.ring(.29 - .02 * i, .021, 'Rope', (0, .3 + .044 * i, 0), sides=16, around=5) for i in range(3)]
    for a in ((0, math.pi) if n == 1 else np.linspace(0, math.tau, m + 1)[:-1] if n == 2 else (0, 1.047)): e = V3(math.cos(a), 0, math.sin(a)); d.tube([e * .3 + V3(0, .86, 0), e * 1.0 + V3(0, .865, 0), e * 1.75 + V3(0, .86, 0)], [.036, .038, .024], B if n != 2 else 'WoodPale', 7)
    if n == 3: p.box((.7, .05, .18), 'WoodPale', (.1, .12, .36), about((0, 1, 0), .3), .008)
    finish(f'Ship/Capstan_{n}', [p.make(), d.make()], {})
IRON_ = 'Iron'
def Bitts(n):
    p = Piece('bitts', .003); w = SH.STYLES[n]; D, B = w['dark'], w['timber']
    for s in (-1, 1):
        if n == 2: p.lathe([(.14, 0), (.14, .12), (.11, .16), (.11, .66), (.15, .72), (.16, .78), (.13, .86), (0, .89)], D, (s * .4, 0, 0), sides=10); p.lathe([(.165, .74), (.17, .75), (.17, .77), (.165, .78)], w['metal'], (s * .4, 0, 0), sides=10)
        else: p.box((.2, .92, .22), D, (s * .4, .46, 0), about((0, 0, 1), rnd(-.03, .03) if n == 3 else 0), .03, along='y', ends=True); p.prism([(-.11, 0), (-.42, 0), (-.11, .42)], .12, B, (s * .4, 0, 0), about((0, 1, 0), math.pi / 2), .015)
    p.box((1.35, .19, .17), B, (0, .5, .13 if n != 2 else 0), edge=.03, ends=True)
    for s in (-1, 1): P = [(s * .4 + math.sin(t) * (.2 + .012 * i), .3 + .042 * i + .03 * math.sin(t * 2), math.cos(t) * (.2 + .01 * i)) for i in range(3) for t in np.linspace(0, math.tau, 13)[:-1]]; p.tube(P, .02, 'Rope', 5) if not (n == 3 and s > 0) else p.tube(soft([(s * .4, .75, .14), (.6, .3, .25), (.4, .03, .4), (.0, .03, .35), (-.3, .03, .5)], 3), .02, 'Rope', 5)
    finish(f'Ship/Bitts_{n}', [p.make()], {})
def Binnacle(n): p = Piece('binnacle', .002); SH.binnacle(p, V3(0, 0, 0), SH.STYLES[n], n); SH.lantern(p, V3(.0, 1.2, 0), 3, 'Iron') if False else None; finish(f'Ship/Binnacle_{n}', [p.make()], {})
def Lantern(n):
    """To stand or, by its ring, to hang; the origin is its foot."""
    p = Piece('lantern'); SH.lantern(p, V3(0, .06, 0), n, SH.STYLES[n]['metal'])
    if n != 3: p.ring(.045, .007, SH.STYLES[n]['metal'], (0, .755, 0), about((1, 0, 0), math.pi / 2), 12, 5)
    p.lathe([(.11, 0), (.115, .015), (.07, .03)], SH.STYLES[n]['metal'] if n != 3 else 'Iron', sides=10); p.lathe([(.03, .1), (.03, .2), (0, .21)], 'Wax', sides=7); finish(f'Ship/Lantern_{n}', [p.make()], {'light': (0, .28, 0)})
def Bell(n):
    p = Piece('frame', .002); b = Piece('bell'); D = 'WoodDark' if n == 1 else 'WoodPainted@trim'
    if n == 1: [p.box((.09, 1.15, .1), D, (s * .3, .57, 0), edge=.016, along='y', ends=True) for s in (-1, 1)]; p.prism([(-.42, 0), (.42, 0), (.36, .1), (.12, .13), (0, .2), (-.12, .13), (-.36, .1)], .12, D, (0, 1.12, 0), edge=.015); [p.box((.12, .09, .4), D, (s * .3, .045, 0), edge=.018) for s in (-1, 1)]; y = 1.1
    else: # on a wall, by a bracket
        p.box((.14, .5, .05), D, (0, 1.05, -.18), edge=.014, along='y', ends=True); p.tube(soft([(0, .9, -.16), (0, .98, .02), (0, 1.15, .1), (0, 1.22, -.02), (0, 1.14, -.06)], 3), [.024, .024, .024, .022, .022, .02, .02, .018, .018, .016, .014, .012, .01], 'Iron', 6); p.box((.03, .03, .22), 'Iron', (0, 1.13, -.06), edge=.006); y = 1.12
    b.lathe([(.02, -.02), (.05, -.03), (.075, -.06), (.085, -.14), (.105, -.21), (.145, -.26), (.14, -.27), (.12, -.25), (.07, -.1), (0, -.09)], 'Brass', sides=18); b.tube([(math.sin(t) * .03, .0 + math.cos(t) * .03 - .01, 0) for t in np.linspace(0, math.tau, 9)[:-1]], .008, 'Brass', 5, closed=True); b.rod((0, -.09, 0), (0, -.25, 0), .008, .01, 'Iron', 6); b.ball((0, -.26, 0), .026, 'Iron', 8); b.tube([(0, -.28, 0), (0, -.4, .01), (0, -.52, 0)], .009, 'Rope', 5); b.ball((0, -.44, .005), .018, 'Rope', 6); b.ball((0, -.53, 0), .02, 'Rope', 6); finish(f'Ship/Bell_{n}', [p.make(), b.make(at=(0, y, 0))], {})
def RepairPatch(n):
    """New boards over a hole, 1.2 x 0.5 m: x along the hole, y across, its back at z = 0."""
    p = Piece('patch', .004); W = 'WoodPale@patch'
    def bt(x0, y0, x1, y1, z, wide): d = V3(x1 - x0, y1 - y0, 0); L = np.linalg.norm(d); T = about((0, 0, 1), math.atan2(d[1], d[0])); c = V3((x0 + x1) / 2, (y0 + y1) / 2, z + .018); p.box((L, wide, .034), W, c, T, .007, along='x', steps=1); p.studs([c + T @ V3(s * (L / 2 - .07), t * wide * .27, .017) for s in (-1, 1) for t in (-1, 1)], (0, 0, 1), .014, sides=6)
    if n == 1: [bt(x - l, -.26, x + l, .26, 0, .17) for x, l in ((-.42, .04), (-.02, -.05), (.4, .03))]; bt(-.55, -.08, .52, .11, .034, .15)
    elif n == 2: [bt(-.6 + rnd(0, .06), y + a, .6 - rnd(0, .06), y - a, 0, .15) for y, a in ((-.17, .012), (0, -.02), (.175, .01))]; [bt(x, -.25, x + a, .25, .034, .1) for x, a in ((-.45, .03), (.44, -.04))]
    elif n == 3: bt(-.56, -.2, .54, .2, 0, .17); bt(-.52, .2, .56, -.19, .034, .16); [bt(x, -.24, x, .24, 0, .12) for x in (-.5, .5)]
    else: # sheet of lead or copper, and one board
        p.prism([(-.42, -.24), (.38, -.26), (.45, .02), (.4, .23), (-.36, .25), (-.46, .04)], .008, 'Copper', (0, 0, .006)); E = [(-.42, -.24), (.38, -.26), (.45, .02), (.4, .23), (-.36, .25), (-.46, .04)]; [p.studs([(lerp(a[0], b[0], t) * .94, lerp(a[1], b[1], t) * .9, .01) for t in (.1, .35, .6, .85)], (0, 0, 1), .011, 'Iron', 5) for a, b in zip(E, E[1:] + E[:1])]; bt(-.6, .02, .58, -.05, .01, .14)
    finish(f'Ship/RepairPatch_{n}', [p.make()], {})
def splinter(p, x0, x1, wide, thick, mat, inner, at, T, n=5):
    """A board broken at one end or both: x0 whole, x1 torn into points."""
    m = 2 * n + 1; top = [(x0, -wide / 2)] + [(x1 + (rnd(-.02, .05) if i % 2 == 0 else rnd(-.2, -.07)), -wide / 2 + wide * i / (m - 1)) for i in range(m)] + [(x0, wide / 2)]; p.prism(top, thick, mat, at, T, 0, inner)
def BrokenPlanks(n):
    p = Piece('planks', .004); W, I = ('WoodOak', 'WoodOld', 'WoodPainted@stripe', 'WoodDark')[n - 1], 'WoodPale'; F = about((1, 0, 0), -math.pi / 2)
    for i in range({1: 6, 2: 8, 3: 5, 4: 7}[n]): L = rnd(.5, 1.5); splinter(p, -L / 2, L / 2, rnd(.16, .26), .045, W if i % 4 else 'WoodOak', I, V3(rnd(-.45, .45), .025 + .043 * i * .8, rnd(-.4, .4)), about((0, 1, 0), rnd(0, 6.28)) @ about((0, 0, 1), rnd(-.09, .09)) @ F)
    if n in (2, 4): P = [V3(-.8, .1, -.2), V3(-.1, .3, .05), V3(.75, .5, .3)]; p.beam(P, (0, 1, 0), .14, .16, 'WoodDark', OCT(.15)); FH.horn(p, [P[-1] - V3(.05, .02, 0), P[-1] + V3(.2, .06, .1)], .07, 0, 5)
    if n == 3: p.tube(soft([(-.6, .2, .3), (-.2, .28, .1), (.3, .2, -.2), (.7, .03, -.3), (.8, .03, .2)], 3), .018, 'Rope', 5); p.box((.05, .012, .6), 'Iron', (.1, .24, 0), about((0, 1, 0), .7), .003)
    for _ in range(14): s = rnd(.08, .3); FH.horn(p, [V3(rnd(-1, 1), .012, rnd(-.9, .9)), V3(0, 0, 0)][:1] * 1 + [], .01) if False else None; c = V3(rnd(-1, 1), .012, rnd(-.8, .8)); d = about((0, 1, 0), rnd(0, 6)) @ V3(s, 0, 0); p.loft([[c + d * t + V3(0, y * w, 0) + about((0, 1, 0), 1.57) @ unit(d) * x * w for x, y in ((-1, 0), (0, .7), (1, 0), (0, -.7))] for t, w in ((-.5, .003), (0, .014), (.5, .002))], I)
    p.studs([(rnd(-.5, .5), .06 + .03 * i, rnd(-.4, .4)) for i in range(5)], (0, 1, 0), .012); p.M = [I if m == 'M' else m for m in p.M]; finish(f'Ship/BrokenPlanks_{n}', [p.make()], {})
def DriftWood(n):
    p = Piece('driftwood'); W = 'WoodOld'; p.angle = 50
    def limb(P, R, sides=9):
        P = soft(P, 4); m = len(P); r = np.interp(np.linspace(0, 1, m), np.linspace(0, 1, len(R)), R); u = None; Q = []; ph = rnd(0, 6)
        for i in range(m):
            t = unit(P[min(i + 1, m - 1)] - P[max(i - 1, 0)]); u = unit(np.cross(t, (0, 1, .1))) if u is None else unit(u - t * (u @ t)); v = np.cross(t, u); Q.append([P[i] + (u * math.cos(a) + v * math.sin(a)) * r[i] * (1 + .16 * math.sin(a * 3 + ph + i * .35) + .08 * math.sin(a * 5 - i * .5)) for a in [j / sides * math.tau for j in range(sides)]])
        p.loft(Q, W); return P
    if n == 1: P = limb([(-1.1, .12, .1), (-.4, .16, -.05), (.3, .22, .05), (1.0, .42, -.1)], [.13, .15, .12, .03], 11); limb([P[7], P[7] + V3(.15, .2, .25), P[7] + V3(.4, .3, .55)], [.075, .05, .012], 7); limb([P[4], P[4] + V3(-.05, .22, -.2), P[4] + V3(.1, .5, -.4), P[4] + V3(.05, .65, -.55)], [.07, .05, .035, .008], 7); limb([P[9], P[9] + V3(.1, .18, -.15), P[9] + V3(.15, .35, -.18)], [.05, .035, .01], 6)
    elif n == 2: # a stump with its roots in the air
        limb([(0, .2, -.7), (0, .28, -.1), (.02, .38, .35)], [.16, .2, .26], 12)
        for i in range(9): a = i / 9 * math.tau + rnd(-.2, .2); d = V3(math.cos(a), math.sin(a) * .85, 0); c = V3(.02, .4, .33); l = rnd(.35, .62); limb([c + d * .1, c + d * .1 + d * l * .5 + V3(0, 0, .14), c + d * l + V3(rnd(-.1, .1), rnd(-.05, .12), .2 + rnd(0, .15)), c + d * l * 1.3 + V3(rnd(-.15, .15), rnd(-.1, .15), .15 + rnd(0, .3))], [.09, .055, .035, .008], 6)
        v = np.concatenate(p.V); p.V = [np.column_stack([v[:, 0], np.maximum(v[:, 1], -.04), v[:, 2]])]
    elif n == 3: # bleached branches that the sea has laid together
        for i in range(8): a = rnd(-.5, .5) + (math.pi if i % 2 else 0); L = rnd(.7, 1.5); c = V3(rnd(-.25, .25), .05 + .055 * i, rnd(-.3, .3)); d = V3(math.cos(a), rnd(-.05, .12), math.sin(a)) * L / 2; s = V3(rnd(-.1, .1), .02, rnd(-.12, .12)); P = limb([c - d, c + s, c + d * .7, c + d], [.05, .055, .035, .008], 7); limb([P[7], P[7] + V3(d[2] * .3, .1, -d[0] * .3), P[7] + V3(d[2] * .5, .12, -d[0] * .4)], [.028, .02, .005], 5)
    else: # an old beam with holes for pegs, half in the sand
        R = []
        for t in np.linspace(0, 1, 9): c = mix((-1.2, -.02, .1), (1.2, .26, -.1), t); T = about((1, 0, 0), .3 + .1 * t); w = .15 * (1 - .15 * abs(2 * t - 1) ** 3); R.append([c + T @ V3(0, y * w * rnd(.93, 1.04), x * w * rnd(.93, 1.04)) for x, y in ((-1, -.6), (-.6, -1), (.6, -1), (1, -.6), (1, .6), (.6, 1), (-.6, 1), (-1, .6))])
        p.loft(R, W); [p.lathe([(.03, -.03), (.028, .03 if i % 2 else .1), (0, .032 if i % 2 else .104)], 'WoodDark', mix((-1.2, -.02, .1), (1.2, .26, -.1), .15 + .18 * i) + about((1, 0, 0), .35) @ V3(0, .14, 0), about((1, 0, 0), .35), 7) for i in range(5)]; [p.lathe([(.04, 0), (.032, .025), (.012, .04)], 'StonePale', (-.9 + .13 * i, .13 + .016 * i, .24 - .02 * i), about((1, 0, 0), 1.2), 5) for i in range(5)]; p.lathe([(.2, 0), (.15, .03), (.05, .045)], 'Moss', (-.75, .15, .1), sides=8); limb([(.3, .0, .5), (.7, .05, .35), (1.1, .03, .55)], [.03, .04, .01], 6)
    finish(f'Ship/DriftWood_{n}', [p.make()], {})
def Blocks(n):
    """Pulleys that hang from the origin."""
    p = Piece('blocks'); p.rope((0, 0, 0), (0, -.4, 0), .015); block(p, (0, -.52, 0), (0, 1, 0), 2.2); [p.rope((s * .045, -.5, 0), (s * .035, -1.25, 0), .01, sides=4) for s in (-1, 1)]; block(p, (0, -1.33, 0), (0, 1, 0), 1.9); p.tube([(0, y, z) for z, y in ((0, -1.45), (0, -1.55), (.05, -1.62), (.04, -1.69), (-.02, -1.71), (-.06, -1.66))], [.013, .015, .018, .017, .014, .004], 'Iron', 6)
    if n == 2: coil(p, V3(.04, -.42, .06), .2, ONE, 4); p.lathe([(.06, -.25), (.075, -.2), (.06, -.15)], 'Rope', sides=9)
    finish(f'Ship/Blocks_{n}', [p.make()], {})

KINDS = dict(Dock=(Dock, 4), DockCorner=(DockCorner, 2), Bollard=(Bollard, 4), HarborCrane=(HarborCrane, 3), CargoPile=(CargoPile, 5), FishRack=(FishRack, 3), NetsHanging=(NetsHanging, 3), LobsterPot=(LobsterPot, 3), Anchor=(Anchor, 3), Buoy=(Buoy, 3), ShipWheel=(WallWheel, 2), RopeCoil=(RopeCoil, 4), Oars=(Oars, 2), FishCrate=(FishCrate, 3), Seagull=(Seagull, 2), SeaChest=(SeaChest, 3), ShipInBottle=(ShipInBottle, 2),
             Capstan=(Capstan, 3), Bitts=(Bitts, 3), Binnacle=(Binnacle, 3), Lantern=(Lantern, 3), Bell=(Bell, 2), RepairPatch=(RepairPatch, 4), BrokenPlanks=(BrokenPlanks, 4), DriftWood=(DriftWood, 4), Blocks=(Blocks, 2))
if __name__ == '__main__':
    for name, (f, m) in KINDS.items():
        for n in range(1, m + 1):
            if ARGS and not any(a in (name, f'{name}_{n}') for a in ARGS): continue
            reset(200 + n); f(n)
