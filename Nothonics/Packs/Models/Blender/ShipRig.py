"""What hangs on the ship's parts and does not break by itself: ropes, yards, furled sails, wheel, rudder and more carving.

  Rigging_n  rigging0 … rigging2 (space of the ship; each hangs on its mast's lower part)
  Yards_n    yard0 … yard3, spars4 and bundle0 … bundle3, around the pivots of the sails
  Extras_n   on<part>_<what>, in the space of the ship: hangs on that part, only to look at
  Cabin_n    on<part>_<what> and `light`, beside the parts from ShipHull.py;  LowerDeck_n  the same, with light1 … light3
  Door_n     door0 (left), door1 (right): the cabin's door, each around its hinge
  Wheel_n    wheel, turns around z;  Rudder_n  rudder, turns around y
"""
from ShipHull import *

FEET = (FORETOP - .2, DECK + .98, AFTTOP - .25)
def deadeye(p, at, d, r=.06):
    """A block of wood with rope around it; d: along the rope."""
    p.lathe([(r * .6, -.026), (r * .95, 0), (r * .6, .026)], 'WoodDark@dark', at, upto(unit(np.cross(d, (0, 0, 1)))), 7)
def rigging(n, m):
    y = Yard(n); z, deck, joint, top, r = LOOKS[m]; p = Piece('rigging%d' % m); foot = FEET[m]; old = n == 3
    for side in (-1, 1):
        low, high = [], []
        for i in range(5):
            zz = z - .15 + .42 * i; a = V3(side * (hullWidth(foot, zz) + .22), foot + .04, zz); b = V3(side * (r + .02), joint - .35, z + .02 * i); low.append(a); high.append(b); d = unit(b - a); L = np.linalg.norm(b - a)
            lo, hi = a + d * .07, a + d * .42; deadeye(p, lo, d); deadeye(p, hi, d); p.rope(hi, b, .019, sides=5)
            for q in (-1, 0, 1): o = V3(0, 0, q * .03); p.tube([lo + o, hi + o], .008, 'Rope', 3)
            p.tube([a - d * .02, lo], .02, IRON, 4)
        rungs = int((joint - foot - .8) / .36)
        for k in range(1, rungs):
            t = k / (rungs + 1)
            if t < .09 or (old and rng.rand() < .08): continue
            c = [mix(low[i], high[i], t) for i in range(5)]; e = unit(c[-1] - c[0]) * .035; P = [c[0] - e]
            for i in range(5):
                P.append(c[i])
                if i < 4: P.append((c[i] + c[i + 1]) / 2 - V3(0, .02 if not old else rnd(.015, .06), 0))
            p.tube(P + [c[-1] + e], .0105, 'Rope', 3)
        wide = .92 if m == 1 else .62
        for i in range(3): p.rope((side * wide * .9, joint, z + .25 * i), (side * .06, top - 1.1, z), .014, sides=4)
        T = [.18, .34, .5, .64]
        for t in T: # ratlines of the topmast
            c = [mix((side * wide * .9, joint, z + .25 * i), (side * .06, top - 1.1, z), t) for i in range(3)]; p.tube(c, .009, 'Rope', 3)
        a, b = V3(side * (hullWidth(foot, z + 1.9) + .1), foot, z + 1.9), V3(side * .05, top - .5, z); p.rope(a, b, .014, sides=4); block(p, mix(a, b, .06), b - a)
    if m == 0:
        a, b = V3(0, joint - .2, z - .1), V3(0, 3.75, -12.2); p.rope(a, b, .024, .04, 4); block(p, mix(a, b, .94), b - a, 1.5); p.rope((0, top - .4, z), (0, 4.6, -14.9), .016, .1, 6); p.rope(b, (0, .55, bowAt(.55) - .2), .022)
        for q in (-1, 1): p.rope((0, 3.7, -12.1), (q * hullWidth(2.4, -9.7), 2.4, -9.7), .016); block(p, mix((0, 3.7, -12.1), (q * hullWidth(2.4, -9.7), 2.4, -9.7), .92), (q, -.5, 1))
    else:
        zb, db, jb = LOOKS[m - 1][:3]; a, b = V3(0, joint - .2, z - .1), V3(0, db + (.6 if m == 1 else 3.5), zb + .25); p.rope(a, b, .024, .12, 7); block(p, mix(a, b, .95), b - a, 1.5); p.lathe([(LOOKS[m - 1][4] + .015, -.03), (LOOKS[m - 1][4] + .035, 0), (LOOKS[m - 1][4] + .015, .03)], 'Rope', (0, b[1], zb), sides=12); p.rope((0, top - .4, z), (0, jb + .3, zb + .1), .016, .12, 6)
    p.lathe([(r * .82 + .02, -.09), (r * .82 + .05, -.05), (r * .82 + .05, .05), (r * .82 + .02, .09)], 'Rope', (0, joint - .4, z), sides=12) # where the shrouds go around the mast
    return p.make()
def block(p, at, d, size=1.):
    """A pulley in its wooden shell."""
    t = facing(d); at = np.asarray(at, float)
    for q in (-1, 1): p.lathe([(.02, -.075), (.04, -.05), (.048, 0), (.04, .05), (.02, .075)], 'WoodOak@timber', at + t @ V3(q * .018 * size, 0, 0), t @ about((1, 0, 0), math.pi / 2) @ np.diag([.45 * size, size, size]), 6)
    p.lathe([(.034 * size, -.012), (.034 * size, .012)], IRON, at, t @ about((0, 0, 1), math.pi / 2), 8)

SAILS = ((0, 7.5, -8.02, 3.5), (0, 11.7, -8.02, 2.4), (0, 8.2, -.8, 4.2), (0, 13.3, -.8, 2.8))
def yard(n, i):
    half = SAILS[i][3]; w = STYLES[n]; p = Piece('yard%d' % i); X = (0, -.05, .1, .3, .6, 1.); B = w['timber']; at = V3(*SAILS[i][:3])
    ts = [-1, -.8, -.5, -.25, 0, .25, .5, .8, 1]; bow = .03 if n == 3 else 0; p.tube([(t * half, bow * (t * t - .3), 0) for t in ts], [.05, .066, .088, .098, .1, .098, .088, .066, .05], B, 10)
    if n == 2:
        for k in range(8): a = k / 8 * math.tau; p.box((1.5, .03, .05), B, (0, math.sin(a) * .098, math.cos(a) * .098), about((1, 0, 0), -a + math.pi / 2), .008, along='x')
    for t in (-.93, -.62, -.2, .2, .62, .93) if n != 1 else (-.93, -.3, .3, .93): r = .1 - .05 * abs(t) ** 1.7; p.lathe([(r + .004, -.025), (r + .012, -.02), (r + .012, .02), (r + .004, .025)], IRON, (t * half, bow * (t * t - .3), 0), about((0, 0, 1), math.pi / 2), 10)
    c = int(half * 2.2)
    for k in range(c): x = lerp(-half * .9, half * .9, k / (c - 1)); r = .104 - .05 * abs(x / half) ** 1.7; p.lathe([(r, -.024), (r + .013, 0), (r, .024)], 'Rope', (x, bow * ((x / half) ** 2 - .3), 0), about((0, 0, 1), math.pi / 2), 8)
    p.box((.2, .05, .34), IRON, (0, .055, .14), edge=.012); p.box((.2, .05, .34), IRON, (0, -.055, .14), edge=.012); p.lathe([(.12, -.05), (.135, 0), (.12, .05)], 'Rope', (0, 0, .02), about((0, 0, 1), math.pi / 2), 10)
    U = half * .42 + .3
    for q in (-1, 1): # lifts, blocks, and the rope that men stand on
        a, b = V3(q * half * .95, .05, 0), V3(0, U, .2); p.rope(a, b, .012, sides=4); block(p, mix(a, b, .04), b - a); block(p, (q * half * .97, -.1, 0), (0, 1, .2), .9); H = [V3(q * half * t, -.06 - h, .1) for t, h in ((.08, 0), (.2, .52), (.45, .66), (.7, .6), (.95, .02))]; p.tube(soft(H, 3), .011, 'Rope', 4)
        for t, h in ((.33, .6), (.6, .64)): p.tube([(q * half * t, 0, .09), (q * half * t, -h - .03, .1)], .008, 'Rope', 3)
        p.lathe([(.05, 0), (.058, .02), (.03, .05), (0, .055)], IRON, (q * half, bow * .7, 0), about((0, 0, 1), -q * math.pi / 2), 8)
    return p.make(at=(0, 0, 0)), at
def bundle(n, i):
    """Cloth in folds, tied up below the yard."""
    half = SAILS[i][3]; p = Piece('bundle%d' % i); steps = int(half * 8.5); k = 10; R = []; sh = rnd(0, 9); gap = {1: .55, 2: .46, 3: .62}[n]; h = half * .93; ties = []
    for s in range(steps + 1):
        x = lerp(-h, h, s / steps); t = s / steps; tie = abs(math.sin(x * math.pi / gap)); ends = math.sqrt(sat(8 * min(t, 1 - t))); r = (.085 + .085 * tie ** .6) * (.35 + .65 * ends) * (1 + .1 * math.sin(x * 2.3 + sh)); loose = (.05 * max(0, math.sin(x * 1.7 + sh)) ** 3 if n == 3 else .0); ring = []
        for j in range(k): a = j / k * math.tau; fold = 1 + .13 * math.sin(a * 3 + x * 4 + sh) + .08 * math.sin(a * 5 - x * 7 + sh); ring.append((x, -.12 - r * .6 + math.cos(a) * r * fold - (loose * (1 - math.cos(a)) if True else 0), math.sin(a) * r * .9 * fold))
        R.append(ring)
    p.loft(R, 'Canvas@sail'); p.angle = 70; m = int(h / gap)
    for q in range(-m, m + 1): # gaskets
        x = q * gap; p.tube([(x + .012 * math.sin(a), -.075 + math.cos(a) * .135, math.sin(a) * .13) for a in [j / 9 * math.tau for j in range(9)]], .012, 'Rope', 3, closed=True); p.rope((x, -.2, .05), (x + rnd(-.03, .03), -.2 - rnd(.1, .25), .07), .008, sides=3)
    return p.make(), V3(*SAILS[i][:3])
def spars(n):
    w = STYLES[n]; p = Piece('spars4'); at = V3(0, 8.3, 6.95); C = [V3(0, 0, 0), V3(0, 1.7, 3.6), V3(0, -2.45, 0), V3(0, -2.2, 4.5)]
    for a, b, r in ((C[0] + V3(0, .07, 0), C[1] + V3(0, .07, 0), .065), (C[2] - V3(0, .12, 0), C[3] - V3(0, .12, 0), .075)):
        d = unit(b - a); a, b = a - d * .1, b + d * .35; p.tube([mix(a, b, t) for t in (0, .3, .7, 1)], [r, r * 1.05, r * .85, r * .6], w['timber'], 10)
        for q in (-1, 1): p.tube([a + d * .1 + V3(q * .06, 0, 0), a + V3(q * .13, 0, -.06), a - d * .16 + V3(q * .15, 0, 0)], [.03, .04, .025], w['dark'], 5) # jaws around the mast
        for t in (.12, .5, .86, .97): rr = r * lerp(1.04, .66, t); p.lathe([(rr + .003, -.022), (rr + .011, -.018), (rr + .011, .018), (rr + .003, .022)], IRON if t != .5 else 'Rope', mix(a, b, t), upto(d), 10)
        p.ball(b, r * .75, w['metal'], 7); block(p, mix(a, b, .8) + V3(0, .12, 0), (0, 1, .1))
    return p.make(), at

def wheel(n):
    w = STYLES[n]; p = Piece('wheel'); B = w['timber']; M = w['metal']; k = {1: 8, 2: 10, 3: 8}[n]; F = about((1, 0, 0), math.pi / 2)
    rr = [(-.5, -.5), (.5, -.5), (.5, -.2), (.36, 0), (.5, .2), (.5, .5), (-.5, .5), (-.36, 0)]
    for i in range(k): # the rim, of pieces that are pegged together
        A = np.linspace(i / k, (i + 1) / k, 5) * math.tau + math.pi / k; e = .006; A[0] += e; A[-1] -= e; mt = PATCH if n == 3 and i == 2 else B; p.loft([[V3(math.cos(a) * (.488 + x * .085), math.sin(a) * (.488 + x * .085), z * .066) for x, z in rr] for a in A], mt)
        for z in (-1, 1): p.lathe([(.011, 0), (.009, .005)], M, V3(math.cos(A[1]) * .488, math.sin(A[1]) * .488, z * .032), F if z > 0 else F.T, 6)
    p.ring(.425, .014, M, turn=F, sides=36, around=6); line = [(.026, .08), (.02, .1), (.03, .16), (.034, .22), (.018, .3), (.024, .33), (.018, .36), (.026, .43), (.026, .54), (.016, .55), (.024, .59), (.029, .65), (.024, .72), (.014, .755), (0, .76)]
    if n == 2: line = [(.028, .08), (.028, .12), (.018, .14), (.036, .24), (.018, .33), (.028, .35), (.018, .37), (.026, .43), (.026, .54), (.015, .55), (.03, .6), (.022, .67), (.03, .73), (.012, .758), (0, .76)]
    for i in range(k):
        t = about((0, 0, 1), -i / k * math.tau)
        if n == 3 and i == 5: p.lathe(line[:9] + [(.015, .6), (0, .575)], B, turn=t, sides=8); continue
        p.lathe(line, 'WoodRed@timber' if n == 2 and i == 0 else B, turn=t, sides=8)
        if i == 0: p.lathe([(.031, .5), (.033, .52), (.031, .54)], 'Rope' if n != 2 else M, turn=t, sides=8) # so that the hand knows where the rudder is straight
    p.lathe([(.06, -.055), (.115, -.05), (.12, -.03), (.12, .03), (.115, .05), (.09, .055), (.085, .07), (.05, .075), (.04, .095), (0, .1)], M, turn=F, sides=16); p.studs([(math.cos(a) * .1, math.sin(a) * .1, .052) for a in [i / 6 * math.tau for i in range(6)]], (0, 0, 1), .01, IRON); return p.make()
def rudder(n):
    w = STYLES[n]; p = Piece('rudder', w['wob']); cuts = [(0, .3), (.3, .58), (.58, .87)] if n != 2 else [(0, .22), (.22, .43), (.43, .64), (.64, .87)] # planks that stand side by side
    out = lambda y_: np.interp(y_, (-2.55, -2.45, -1.3, -.5, .7), (.7, .85, .8, .42, .3))
    for i, (a, b) in enumerate(cuts):
        top = .7 if a < .25 else float(np.interp(-a, (-.8, -.42, -.3), (-1.3, -.5, .7))); hs = np.linspace(-2.55 + .1 * (a > .3), top, 6); L = [(a + .004, h) for h in hs] + [(max(min(b - .004, out(h)), a + .04), h) for h in hs[::-1]]; p.prism([(q[0], q[1]) for q in L], .12 - .012 * (i % 2), w['bottom'], turn=about((0, 1, 0), -math.pi / 2), edge=.012)
    for h in (.2, -.7, -1.7): l = float(out(h)) * .95; p.box((.15, .075, l + .1), IRON, (0, h, l / 2 - .1), edge=.01, along='z'); p.rod((0, h - .11, -.05), (0, h + .09, -.05), .03, .03, IRON, 8); p.studs([(q * .075, h, l * t) for q in (-1, 1) for t in (.3, .8)][:2], (-1, 0, 0), .017); p.studs([(.075, h, l * t) for t in (.3, .8)], (1, 0, 0), .017)
    if n == 2: 
        for q in (-1, 1): carve(p, w['trim'], V3(q * .062, .48, .1), about((0, 1, 0), q * math.pi / 2), -q, .3, False)
    if n == 3:
        for _ in range(9): p.lathe([(.035, 0), (.028, .02), (.012, .035)], 'StonePale', (.055, rnd(-2.3, -.9), rnd(.1, .6)), about((0, 0, 1), -math.pi / 2), 5)
    return p.make(), V3(0, 1., sternAt(1.) + .3)

def coil(p, at, r, turn=ONE, n=4, thick=.014):
    """Rope hung up in loops."""
    at = np.asarray(at, float)
    for i in range(n): a0 = rnd(-.1, .1); q = r * rnd(.85, 1.08); p.tube([at + turn @ V3(math.sin(a) * q * .55 + a0 * .1, math.cos(a) * q - q, .012 * i + .01 * math.sin(3 * a)) for a in [j / 10 * math.tau for j in range(10)]], thick, 'Rope', 3, closed=True)
    p.box((.12, .03, .012 * n + .035), 'Rope', at + turn @ V3(0, -.09, .006 * n), turn, .01)
def extras(n):
    y = Yard(n); w = y.w; T, D, B, M = w['trim'], w['dark'], w['timber'], w['metal']; out = []
    def done(p, part, name): p.name = f'on{part}_{name}'; out.append(p.make())
    fig = V3(0, 2.88, bowAt(2.88) - 1.15); p = Piece() # head rails: from the sides of the bow to the figurehead, with a grating between
    for q in (-1, 1):
        curves = []
        for (h0, h1, r, dx) in ((3.0, 2.98, .09, .16), (2.45, 2.72, .07, .13)) if n != 3 or q < 0 else ((3.0, 2.98, .09, .16),):
            a = V3(q * (hullWidth(h0, -9.55) + .02), h0, -9.55); e = V3(q * dx, h1, fig[2] + .28); P = bez(a, a + V3(q * .12, -.42, -.75), e + V3(q * .16, -.52, 1.0), e, 12); curves.append(P); p.beam(P, V3(q, 0, .5), r * .75, r * 1.25, T, OCT(.24))
        if len(curves) == 2:
            for i in (3, 6, 9): p.beam([curves[0][i] + V3(-q * .01, .03, 0), mix(curves[0][i], curves[1][i], .5) + V3(q * .02, 0, 0), curves[1][i] - V3(0, .05, 0)], (0, 0, 1), .07, .06, D, OCT(.2))
        carve(p, T, curves[0][0] + V3(q * .03, -.05, -.12), about((0, 1, 0), q * math.pi / 2), q, .32, False)
    for i in range(6): z = -10.6 - .24 * i; x = .5 - .06 * i; p.box((2 * x, .035, .09), w['deck'], (0, 2.63 + .0 * i, z), edge=.01)
    done(p, 446, 'headrails')
    for q, part in ((-1, 295), (1, 295)): # the corners of the stern
        p = Piece(); 
        for i, (h, r) in enumerate(((1.95, .10), (2.4, .085), (2.9, .1))):
            pass
        xs = [(h, hullWidth(h, sternAt(h) - .05)) for h in np.linspace(2.02, AFTTOP - .06, 8)]; p.beam([V3(q * (x + .0), h, sternAt(h) + .03) for h, x in xs], (1, 0, 0), .15, .13, T if n != 3 else D, OCT(.28))
        for h in (2.06, 3.2, AFTTOP - .12): x = hullWidth(h, sternAt(h) - .05); p.box((.21, .07, .19), T, (q * x, h, sternAt(h) + .03), edge=.02)
        x = hullWidth(1.86, sternAt(1.86) - .05); p.lathe([(.02, -.38), (.05, -.3), (.04, -.24), (.1, -.1), (.105, 0), (.07, .06)], T, (q * x, 2.02, sternAt(2.02) + .03), sides=8)
        if n != 3: s = V3(q * (hullWidth(3.0, 9.6) + .06), 2.9, sternAt(2.9) - .3); carve(p, T, s, about((0, 1, 0), q * math.pi / 2), -q, .7 if n == 1 else .85)
        done(p, part, 'corner' + ('left' if q < 0 else 'right'))
    for part, z0 in ((117, -1.95), (242, -1.95), (118, 2.3), (243, 2.3)): # pins inside of the rail, and ropes on them
        side = -1 if part < 125 else 1; p = Piece(); P = []; h = RAILTOP - .16
        for z in np.linspace(z0 - .7, z0 + .7, 5): P.append(on_side(side, z, h, -PLANK - .12)[0])
        p.beam(P, (1, 0, 0), .13, .05, B, OCT(.2))
        for i in range(5):
            c = mix(P[0], P[-1], .1 + .2 * i); c[0] = np.interp(c[2], [v[2] for v in P], [v[0] for v in P])
            if n == 3 and i == 3: continue
            p.lathe([(.011, -.16), (.014, -.1), (.013, .02), (.02, .03), (.016, .06), (.023, .11), (.012, .145), (0, .15)], w['timber'], c, sides=6)
            if i != 1: coil(p, c + V3(-side * .05, .05, 0), rnd(.17, .22), about((0, 1, 0), -side * math.pi / 2), 3)
        done(p, part, 'pinrail')
    for q, k in ((-1, 0), (1, 1)): # rails at the stairs to the quarterdeck
        x = q * (1.95 - .455); z1 = QUARTERFRONT - .1; a, b = V3(x, DECK + .24, 2.33), V3(x, QUARTER - .05, z1 - .12); p = Piece(); up = V3(0, .82, 0)
        for c in (a - V3(0, .24, 0), b - V3(0, .14, 0)): t = 1.0 if c[1] < 1.4 else .92; p.box((.09, t, .09), D, c + V3(0, t / 2, 0), edge=.016); p.lathe([(.05, 0), (.055, .02), (.03, .035), (.045, .07), (.03, .105), (0, .115)], T, c + V3(0, t, 0), sides=8)
        p.between(a + up, b + up - V3(0, .06, 0), .08, .06, T, edge=.02)
        for i in range(1, 8):
            c = mix(a, b, i / 8); l = .74 - .015 * i
            if n == 3 and i == 4: continue
            p.lathe([(.026, 0), (.026, .06), (.016, .1), (.036, .24), (.016, .5), (.024, .6), (.024, l + .06)] if n != 3 else [(.022, 0), (.022, l + .06)], PAINT if n != 3 else B, c, sides=6)
        done(p, f'{STAIRS + k}', 'stairrail')
    return out
STAIRS = 385

def small(p, at, n, metal, size=.62): q = Piece(); lantern(q, V3(0, 0, 0), n, metal); p.add(q, at, scale=size)
def door(n, k):
    """Half of the cabin's door, around its hinge; as it stands it is closed. k: 0 left, 1 right."""
    w = STYLES[n]; T, D, B, M = w['trim'], w['dark'], w['timber'], w['metal']; p = Piece('door%d' % k, w['wob'] * .4); s = 1 if k == 0 else -1; W, H, f = DOOR[0] - .012, DOOR[1] - .02, .11; at = lambda x, y, z=0.: V3(s * (x + .006), y + .01, z)
    if n == 3: # boards, with a small window
        for i in range(4):
            x = W * (i + .5) / 4; m = PATCH if i == 1 and k == 0 else B
            for a, b in ((0, 1.2), (1.66, H)) if i in (1, 2) else ((0, H),): p.box((W / 4 - .002, b - a, .044 - .006 * (i % 2)), m, at(x, (a + b) / 2), edge=.008, along='y')
        p.plain((W / 2 - .01, .47, .018), GLASS, at(W / 2, 1.43)); [p.plain(z, D, at(W / 2, 1.43)) for z in ((.024, .47, .034), (W / 2, .024, .034))]
        for o in (-1, 1):
            for h in (.22, 1.1, 1.9): p.box((W - .05, .11, .016), D, at(W / 2, h, o * .024), edge=.006)
        for h in (.22, 1.9): p.box((W * .8, .04, .008), IRON, at(W * .4, h, -.034), edge=.003); p.studs([at(W * x, h, -.036) for x in (.12, .4, .7)], (0, 0, -1), .013)
    else:
        for x in (f / 2, W - f / 2): p.box((f, H, .05), B, at(x, H / 2), edge=.008, along='y')
        for h, b in ((f / 2 + .02, f + .04), (.95, f), (1.86, f), (H - f / 2, f)): p.box((W - 2 * f + .01, b, .046), B, at(W / 2, h), edge=.008, along='x')
        w0 = W - 2 * f; p.box((w0 + .01, .78, .02), PAINT if n == 1 else D, at(W / 2, .52), edge=.004); p.box((w0 * .72, .58, .04), PAINT, at(W / 2, .53), edge=.014, along='y'); p.box((w0 + .01, .1, .02), PAINT if n == 1 else D, at(W / 2, 1.95), edge=.004); p.plain((w0 + .01, .82, .016), GLASS, at(W / 2, 1.405))
        if n == 1:
            m = 4; dy = .8 / m
            for i in range(-2, m): # lozenges of lead
                for q in (0, 1):
                    P = [(x * w0, 1.005 + dy * (i + (2 * x if q else 2 - 2 * x))) for x in np.linspace(0, 1, 41)]; P = [v for v in P if 1.003 <= v[1] <= 1.807]
                    if len(P) > 4: p.between(at(f + P[0][0], P[0][1]), at(f + P[-1][0], P[-1][1]), .014, .03, D, (0, 0, 1), .003)
        else:
            p.plain((.024, .8, .04), T, at(W / 2, 1.405)); [p.plain((w0, .024, .04), T, at(W / 2, 1.405 + q * .133)) for q in (-1, 1)]
            for o in (-1, 1): carve(p, T, at(W / 2 - s * .02, .56, o * .024), about((0, 1, 0), 0 if o > 0 else math.pi), 1, .28, False)
        for h in (.3, 1.05, 1.95): p.rod(at(-.002, h - .05, -.022), at(-.002, h + .05, -.022), .012, .012, M, 6); p.box((.13, .05, .008), M, at(.07, h, -.026), edge=.003)
    for o in (-1, 1): F = about((1, 0, 0), o * math.pi / 2); p.lathe([(.036, 0), (.036, .006), (.012, .01), (.012, .032), (.03, .04), (.032, .052), (.018, .062), (0, .064)], M if n != 3 else IRON, at(W - .055, 1.05, o * .024), F, 9)
    return p.make(), V3(-s * DOOR[0], DECK, QUARTERFRONT + .02)

def interior(n):
    """What hangs and lies in the cabin and on the lower deck, by file; and the places of the lights."""
    y = Yard(n); w = y.w; T, D, B, M = w['trim'], w['dark'], w['timber'], w['metal']; cloth = 'Cloth@cloth'; Cabin, Lower = [], []; from Boats import sack
    def done(L, p, part, name): p.name = f'on{part}_{name}'; L.append(p.make())
    p = Piece(); c = V3(-.28, DECK + .006, 8.05); a, b = .86, .62 # rug
    if n == 3: p.prism([(math.cos(q) * a * .75, math.sin(q) * b * .95) for q in [i / 18 * math.tau for i in range(18)]], .014, 'Carpet@cloth', c, about((1, 0, 0), -math.pi / 2))
    else:
        p.box((2 * a, .014, 2 * b), 'Carpet@cloth', c, edge=.004, along='x')
        for q in (-1, 1): [p.plain((.05, .006, .012), 'Linen', c + V3(q * (a + .022), -.002, -b + .03 + .058 * i)) for i in range(21)]
    done(Cabin, p, 328, 'rug')
    p = Piece(); c = V3(1.4, DECK + .81, 7.95) # on the table: dividers, a compass, rolled charts, ink and quill, a book
    for q in (-1, 1): p.rod(c + V3(-.1, .01, -.1), c + V3(-.24 - .03 * q, .008, .06 + .05 * q), .006, .003, M, 5)
    p.ball(c + V3(-.1, .012, -.1), .012, M, 6); p.lathe([(.055, 0), (.06, .005), (.06, .022), (.05, .026), (.046, .018), (0, .018)], M, c + V3(.18, .002, .2), sides=14); p.prism([(0, -.04), (.007, 0), (0, .04), (-.007, 0)], .003, IRON, c + V3(.18, .024, .2), about((1, 0, 0), -math.pi / 2) @ about((0, 0, 1), .7))
    for i, (x, z, t) in enumerate(((.37, -.45, .05), (.44, -.4, -.03), (.4, -.42, .1))): v = V3(math.sin(t), 0, math.cos(t)) * .26; o = c + V3(x, .025 + (.045 if i == 2 else 0), z); p.rod(o - v, o + v, .024, .024, 'Parchment', 8); p.lathe([(.026, -.012), (.026, .012)], cloth, o, upto(unit(v)), 8)
    p.lathe([(.03, 0), (.034, .02), (.02, .05), (.022, .055)], 'Glaze', c + V3(.38, -.006, .1), sides=8); p.tube([c + V3(.38, .04, .1), c + V3(.4, .13, .12), c + V3(.44, .21, .13)], [.003, .014, .002], 'Feathers', 5, flat=.25)
    t = about((0, 1, 0), .3); p.plain((.2, .04, .27), 'Leather', c + V3(.3, .014, .5), t); p.plain((.19, .03, .262), 'Paper', c + V3(.306, .014, .5), t); done(Cabin, p, 492, 'charts')
    p = Piece(); h, z = 3.12, sternAt(3.12) - .17; p.rod((-2.16, h, z), (2.16, h, z), .014, .014, M, 6) # curtains
    for q in (-1, 1):
        [p.ring(.024, .005, M, (q * (1.75 + .06 * i), h, z), about((0, 0, 1), math.pi / 2), 8, 4) for i in range(6)]; R = []
        for g in np.linspace(0, 1, 7): yy = lerp(h - .02, 1.86, g); s = 1 - .45 * math.exp(-((g - .62) / .16) ** 2); R.append([(q * (2.12 - .4 * s * (1 - u)), yy, z + (sternAt(yy) - sternAt(h)) + .035 * s * math.sin(u * 19) + o) for u, o in [(u, .012) for u in np.linspace(0, 1, 15)] + [(u, -.012) for u in np.linspace(1, 0, 15)]])
        p.loft(R, cloth); g = 1.86 + (h - 1.88) * .38; p.tube([(q * (2.01 + .115 * math.cos(a)), g, z + sternAt(g) - sternAt(h) + .05 * math.sin(a)) for a in [i / 10 * math.tau for i in range(10)]], .012, 'Rope' if n == 3 else T, 5, closed=True)
    done(Cabin, p, 295, 'curtains')
    p = Piece(); o = V3(1.4, 2.8, 7.9); small(p, o, n, M, .8); p.tube([o + V3(0, .5, 0), V3(1.4, 3.4, 7.9), V3(1.4, QUARTER - .08, 7.9)], .009, IRON, 5); p.lathe([(.05, -.015), (.05, 0)], IRON, (1.4, QUARTER - .068, 7.9), sides=8); done(Cabin, p, 362, 'lantern')
    p = Piece(); c = V3(1.275, DECK + 1.5, QUARTERFRONT + .1); p.box((.74, .54, .012), 'Parchment', c, edge=.003, along='x') # a map at the wall
    for q in (-1, 1): p.box((.8, .035, .03), T, c + V3(0, q * .28, 0), edge=.008); p.box((.035, .56, .03), T, c + V3(q * .385, 0, 0), edge=.008)
    done(Cabin, p, 378, 'map')
    p = Piece(); c = V3(-1.275, DECK + 1.62, QUARTERFRONT + .09); p.box((.7, .08, .03), D, c, edge=.008) # a coat on its hook
    for i in range(3): x = -.25 + .25 * i; p.tube([c + V3(x, .0, .01), c + V3(x, -.02, .07), c + V3(x, .03, .09)], .008, IRON, 5)
    R = [[c + V3(-.25 + math.cos(a) * r * 1.1 * (1 + .12 * math.sin(4 * a + g)), g, .085 + math.sin(a) * r * .45) for a in [i / 12 * math.tau for i in range(12)]] for g, r in ((.02, .03), (-.05, .09), (-.3, .13), (-.7, .15), (-1.0, .17))]; p.loft(R, cloth); done(Cabin, p, 375, 'coat')
    # lower deck
    for k, (x, z0, z1, part) in enumerate(((-1.6, -1.6, 1.3, 270), (1.6, -1.6, 1.3, 270), (1.6, -4.5, -1.6, 265))):
        p = Piece(); H, c = 1.1, V3(x, .28, (z0 + z1) / 2); half = 1.; R = []
        for i in range(13):
            t = -1 + i / 6; r = .27 * (1 - abs(t) ** 3 * .82); y0 = c[1] + .22 * t * t; ring = []
            for u, o in [(u, 0) for u in np.linspace(-1, 1, 9)] + [(u, .02) for u in np.linspace(1, -1, 9)]: ring.append((c[0] + math.sin(u * 1.35) * r, y0 + (1 - math.cos(u * 1.35)) * r * .95 + o + .008 * math.sin(i * 2 + u * 5), c[2] + t * half))
            R.append(ring)
        p.loft(R, 'Canvas'); L = np.linspace(-1, 1, 7)
        for e in (-1, 1): # its strings, a ring, and the rope to the beam
            g = V3(x, .72, c[2] + e * 1.24); hook = V3(x, H + .03, z0 + .1 if e < 0 else z1 - .1); y0 = c[1] + .22; r = .27 * .18
            for u in L[::2]: p.rope((x + math.sin(u * 1.35) * r, y0 + (1 - math.cos(u * 1.35)) * r, c[2] + e * .99), g, .006, sides=3)
            p.ring(.03, .008, IRON, g, about((0, 0, 1), math.pi / 2), 8, 4); p.rope(g, hook, .013, sides=5)
        if k != 1: q = Piece(); q.box((.36, .09, .26), 'Linen', edge=.035, ends=True, wear=.01, steps=1); p.add(q, (x, c[1] + .16, c[2] + .68), about((1, 0, 0), -.3)); B2 = [[(c[0] + math.sin(u * 1.3) * r_, c[1] + .22 * t * t + (1 - math.cos(u * 1.3)) * r_ + o, c[2] + t) for u, o in [(u, .03) for u in np.linspace(-.8, .8, 7)] + [(u, .07) for u in np.linspace(.8, -.8, 7)]] for t in np.linspace(-.75, .3, 7) for r_ in [.26 * (1 - abs(t) ** 3 * .8)]]; p.loft(B2, cloth)
        done(Lower, p, part, 'hammock')
    lights = [V3(-1.2, .68, 4.2), V3(1.28, .68, 1.3), V3(-1.25, .68, -4.5)]
    for o, part in zip(lights, (280, 275, 265)): p = Piece(); small(p, o, n if n != 2 else 1, M); p.tube([o + V3(0, .39, 0), V3(o[0], 1.14, o[2])], .008, IRON, 5); done(Lower, p, part, 'lantern')
    g = LOWER + .002
    p = Piece(); sack(p, (1.42, g, 5.25), about((0, 1, 0), .4), .95); sack(p, (1.12, g, 5.6), about((0, 1, 0), 1.4), .85, 'Linen'); done(Lower, p, 483, 'sacks')
    p = Piece(); sack(p, (-1.32, g, 5.2), about((0, 1, 0), 1.2), 1.); sack(p, (-1.15, g, 5.7), about((0, 1, 0), .2), .85, 'Linen'); done(Lower, p, 469, 'sacks')
    p = Piece(); [p.ring(.2 - .035 * (i % 2), .021, 'Rope', (-1.3, g + .02 + .036 * i, -5.45), about((0, 0, 1), rnd(-.05, .05)), 16, 5) for i in range(6)]; c = V3(-1.4, g, -4.75); p.lathe([(.12, .0), (.155, .26), (.143, .26), (.112, .03), (0, .03)], B, c, sides=12); [p.lathe([(r, -.012), (r + .005, .012)], IRON, c + V3(0, h, 0), sides=12) for h, r in ((.05, .129), (.2, .151))]; p.tube([c + V3(math.cos(a) * .15, .25 + math.sin(a) * .13, 0) for a in np.linspace(0, math.pi, 9)], .008, 'Rope', 4); done(Lower, p, 467, 'coil')
    for part, q, e in ((487, -1, -1), (490, 1, 1)): # rope on pegs at the end walls
        p = Piece(); z = e * (LOWEREND - .035)
        for i in range(3): x = q * (.35 + .4 * i); p.rod((x, .95, z + e * .02), (x, .98, z - e * .11), .014, .012, B, 6); i != 1 and coil(p, (x, .99, z - e * .035), .2, ONE if e < 0 else about((0, 1, 0), math.pi), 4)
        c = V3(q * .75, .95, z - e * .06); p.lathe([(.0, 0), (.09, -.02), (.11, -.12), (.1, -.13), (0, -.03)][1:4], 'Iron', c, about((1, 0, 0), e * .25), 10); done(Lower, p, part, 'pegs')
    p = Piece() # ropes to hold on to at the stair
    for q in (-1, 1): a, b = V3(q * .585, 1.08, -3.75), V3(q * .585, LOWER + .95, -2.17); p.rope(a, b, .015, .05, 6); p.box((.06, .97, .06), B, b - V3(0, .475, 0), edge=.012); p.lathe([(.035, 0), (.045, .02), (.03, .05), (0, .06)], T if n != 3 else B, b + V3(0, .01, 0), sides=8)
    done(Lower, p, 459, 'handrope')
    return dict(Cabin=Cabin, LowerDeck=Lower), dict(Cabin=dict(light=V3(1.4, 2.8 + .22 * .8, 7.9)), LowerDeck={f'light{i + 1}': o + V3(0, .22 * .62, 0) for i, o in enumerate(lights)})
