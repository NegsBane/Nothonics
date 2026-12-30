"""Doors and ways: Door, DoorReinforced, DoorIron, Portcullis, Gate, DoorFrame, Arch, StairsUp, StairsDown, Hatch, Ladder. bl.sh BuildDoors.py [Door:2 …]

The opening in a wall is 2.0 wide and 2.6 high and has two leaves. A leaf hangs at its origin and reaches to x = 0.99; both of its sides
look the same, so the other one is this leaf turned half around."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from WorksKit import *
L0, L1, Z0, Z1 = .02, .99, .03, 2.56

def both(f):
    """f(s) makes what is on the side s: -1 is the front."""
    for s in (-1, 1): f(s)
def flat(p, q, y, w, t=.012, mat='Iron', n=0, r=.015, nails=None, c=.003, tap=1.):
    """An iron band on a leaf from (x, z) to (x, z), on the side that y tells."""
    s = -1 if y < 0 else 1; a, b = Vector((p[0], y + s * t / 2, p[1])), Vector((q[0], y + s * t / 2, q[1])); up = abs(b.z - a.z) > abs(b.x - a.x) * 20; bm(a, b, w if up else t, t if up else w, mat, c=c, cuts=0, wear=.0015, **({'taper': tap} if up else {'tap2': tap})); [nailh(a + (b - a) * ((i + .5) / n) + Vector((0, s * t / 2, 0)), (0, s, 0), r, nails or mat) for i in range(n)]
def leafboards(n, mat, t=.06, x0=L0, x1=L1, z0=Z0, z1=Z1, c=.008, wild=1.): planks((x0, 0, z0), (x1, 0, z0), (x1, 0, z1), (x0, 0, z1), n, mat, t, .004, wild * .5, c_=c, cuts=2)
def ringpull(x, z, y, r=.065, mat='Iron', plate=True):
    s = -1 if y < 0 else 1
    if plate: disc(.05, .014, (x, y, z), mat, 10, (90 if s < 0 else -90, 0, 0), c=.004)
    rod([(x, y, z), (x, y + s * .035, z)], .012, 6, mat); ring(r, .01, (x, y + s * .036, z - r * .92), (84 if s < 0 else 96, 0, 0), mat, 12, 5)
def hinge(z, y, L=.8, w=.075, mat='Iron', curl=True):
    """A long band with a split end."""
    flat((.0, z), (L, z), y, w, .014, mat, 4, .016, tap=.6); s = -1 if y < 0 else 1; yy = y + s * .008
    if curl:
        for k in (-1, 1): rod(curve([(L - .04, yy, z), (L + .06, yy, z + k * .03), (L + .09, yy, z + k * .085), (L + .04, yy, z + k * .105), (L + .015, yy, z + k * .075)], 3), [.015] * 4 + [.013] * 5 + [.01] * 4, 5, mat)
        for k in (-1, 1): rod(curve([(.3, yy, z + k * .02), (.38, yy, z + k * .1), (.34, yy, z + k * .15), (.29, yy, z + k * .12)], 3), .011, 5, mat)
def barrels(zs, mat='Iron'): [lat([(0, -.07), (.026, -.07), (.026, .07), (0, .07)], 9, (0.0, 0, z), mat=mat, angle=30) for z in zs]
def lock(x, z, y, mat='Iron', w=.13, h=.18): s = -1 if y < 0 else 1; bx((w, .016, h), (x, y + s * .008, z), mat=mat, c=.005, cuts=0); disc(.012, .004, (x, y + s * .016, z - .02), 'Coal', 8, (90 if s < 0 else -90, 0, 0), c=.001); bx((.01, .004, .04), (x, y + s * .018, z - .045), mat='Coal', c=0, cuts=0); [nailh((x + a * w * .36, y + s * .017, z + b * h * .4), (0, s, 0), .01, mat) for a in (-1, 1) for b in (-1, 1)]

def Door(v):
    with part('leaf', (0, 0, 0)):
        if v == 1: leafboards(5, 'WoodOak'); barrels((.5, 1.3, 2.12)); both(lambda s: ([hinge(z, s * .031) for z in (.5, 2.12)], flat((.0, 1.3), (.5, 1.3), s * .031, .06, n=3, tap=.6), ringpull(.86, 1.22, s * .031)))
        if v == 2: leafboards(5, 'WoodOld', .045, wild=1.6); barrels((.4, 2.15), 'IronRust'); both(lambda s: ([bx((.9, .035, .15), (.5, s * .04, z), mat='WoodOld', cuts=2, wear=.006) for z in (.42, 1.3, 2.17)], [bm((.1, s * .038, a), (.88, s * .038, b), .03, .12, 'WoodOld', cuts=1, wear=.006) for a, b in ((.5, 1.22), (1.38, 2.09))], [nailh((x, s * .058, z), (0, s, 0), .012, 'IronRust') for x in (.12, .31, .5, .69, .88) for z in (.42, 1.3, 2.17)], flat((.0, 2.17), (.55, 2.17), s * .057, .055, .01, 'IronRust', 3, tap=.6), flat((.0, .42), (.55, .42), s * .057, .055, .01, 'IronRust', 3, tap=.6), bx((.05, .05, .24), (.9, s * .065, 1.12), mat='WoodDark', c=.012, cuts=0)))
        if v == 3: # frames and panels
            for x in (.09, .92): bx((.14, .08, Z1 - Z0), (x, 0, (Z0 + Z1) / 2), mat='WoodRed', c=.01, cuts=2, wear=.002)
            for z, h in ((.15, .24), (1.16, .16), (2.0, .12), (2.48, .16)): bx((.70, .078, h), (.505, 0, z), mat='WoodRed', c=.01, cuts=1, wear=.002)
            bx((.1, .076, .84), (.505, 0, .67), mat='WoodRed', c=.01, cuts=0); bx((.1, .076, .72), (.505, 0, 1.6), mat='WoodRed', c=.01, cuts=0)
            for x0, x1, z0, z1 in ((.15, .465, .26, 1.09), (.545, .86, .26, 1.09), (.15, .465, 1.23, 1.95), (.545, .86, 1.23, 1.95), (.15, .86, 2.05, 2.41)): bx((x1 - x0, .03, z1 - z0), ((x0 + x1) / 2, 0, (z0 + z1) / 2), mat='WoodRed', along='z', c=0, cuts=0, wear=0); bx((x1 - x0 - .08, .06, z1 - z0 - .08), ((x0 + x1) / 2, 0, (z0 + z1) / 2), mat='WoodRed', along='z', c=.018, cuts=0, wear=0)
            barrels((.4, 1.3, 2.2), 'Brass'); both(lambda s: (bx((.075, .012, .26), (.92, s * .045, 1.14), mat='Brass', c=.004, cuts=0), lat([(0, 0), (.016, 0), (.014, .03), (.034, .045), (.036, .065), (.02, .08), (0, .082)], 10, (.92, s * .05, 1.2), (90 if s < 0 else -90, 0, 0), 'Brass')))
        if v == 4: # with a barred window
            for x0, x1, z0, z1, n in ((L0, .31, Z0, Z1, 2), (.70, L1, Z0, Z1, 2), (.312, .698, Z0, 1.55, 2), (.312, .698, 2.06, Z1, 2)): leafboards(n, 'WoodDark', .06, x0, x1, z0, z1)
            [rod([(x, 0, 1.5), (x, 0, 2.1)], .013, 6, 'Iron') for x in (.4, .505, .61)]; barrels((.5, 2.3)); both(lambda s: ([flat(p, q, s * .031, .055, .014, n=n) for p, q, n in (((.3, 1.53), (.71, 1.53), 3), ((.3, 2.08), (.71, 2.08), 3), ((.31, 1.53), (.31, 2.08), 2), ((.70, 1.53), (.70, 2.08), 2))], [flat((.0, z), (.95, z), s * .031, .08, n=5, r=.02, tap=.8) for z in (.5, 1.28, 2.3)], [nailh((x, s * .032, z), (0, s, 0), .018) for x in (.13, .36, .62, .87) for z in (.75, 1.02)], ringpull(.87, 1.12, s * .031, .06)))
        if v == 5: # painted; the boards run aslant in a frame
            for x in (.08, .93): bx((.12, .075, Z1 - Z0), (x, 0, (Z0 + Z1) / 2), mat='WoodPainted@main', c=.01, cuts=2, wear=.003)
            for z in (.12, 1.28, 2.47): bx((.73, .073, .17), (.505, 0, z), mat='WoodPainted@main', c=.01, cuts=1, wear=.003)
            for z0, z1, k in ((.2, 1.2, 1), (1.36, 2.39, -1)):
                H = z1 - z0; n = 9 # boards at 45 degrees, cut to the field
                for i in range(n):
                    a, b = -.73 + (H + .73) * i / n, -.73 + (H + .73) * (i + 1) / n - .008; P = [(u, a + u) for u in (0, .73)] + [(u, b + u) for u in (.73, 0)]
                    def clip(P, z, keep):
                        out = []
                        for q in range(len(P)):
                            p, r = P[q - 1], P[q]
                            if keep(p[1]) != keep(r[1]): t = (z - p[1]) / (r[1] - p[1]); out.append((p[0] + t * (r[0] - p[0]), z))
                            if keep(r[1]): out.append(r)
                        return out
                    P = clip(clip(P, 0, lambda z: z >= 0), H, lambda z: z <= H)
                    if len(P) > 2: prism([((.14 + u) if k > 0 else (.87 - u), z0 + w) for u, w in P], .036, mat='WoodPainted@main', angle=20)
            barrels((.35, 1.28, 2.25), 'Iron'); both(lambda s: ([flat((.0, z), (.36, z), s * .038, .06, n=2, tap=.7) for z in (.12, 2.47)], ringpull(.92, 1.2, s * .038, .055, 'Brass'), lat([(0, 0), (.05, 0), (.045, .012), (.02, .02), (0, .03)], 8, (.505, s * .037, 1.28), (90 if s < 0 else -90, 0, 0), 'Brass')))
def DoorReinforced(v):
    with part('leaf', (0, 0, 0)):
        leafboards(5, ('WoodDark', 'WoodOak', 'WoodOld')[v - 1], .075); m = ('Iron', 'Iron', 'IronRust')[v - 1]
        if v == 1: barrels((.35, 1.3, 2.25)); both(lambda s: ([flat((.0, z), (L1, z), s * .038, .1, .016, m, 6, .022) for z in (.3, .82, 1.34, 1.86, 2.36)], [flat((x, Z0), (x, Z1), s * .04, .06, .013, m) for x in (.05, .96)], lock(.86, 1.12, s * .038, m), ringpull(.72, 1.18, s * .04, .06, m)))
        if v == 2: barrels((.35, 1.3, 2.25)); both(lambda s: ([flat(p, q, s * .038, .085, .016, m, n, .02) for p, q, n in (((.06, Z0), (.06, Z1), 9), ((.95, Z0), (.95, Z1), 9), ((.0, .08), (L1, .08), 4), ((.0, 2.51), (L1, 2.51), 4), ((.0, 1.3), (L1, 1.3), 5))], [flat(p, q, s * .038, .07, .02, m, 5, .018) for p, q in (((.1, .13), (.92, 1.24)), ((.1, 1.24), (.92, .13)), ((.1, 1.36), (.92, 2.46)), ((.1, 2.46), (.92, 1.36)))], disc(.09, .03, (.51, s * .038, .69), m, 12, (90 if s < 0 else -90, 0, 0)), disc(.09, .03, (.51, s * .038, 1.91), m, 12, (90 if s < 0 else -90, 0, 0)), ringpull(.86, 1.3, s * .054, .065, m)))
        if v == 3: barrels((.35, 1.3, 2.25), m); both(lambda s: ([lat([(.034, 0), (.0, .034)], 4, (.13 + .185 * i, s * .037, .2 + .24 * j), (90 if s < 0 else -90, 0, 0), m, angle=20) for i in range(5) for j in range(10) if not (2 <= i <= 2 and 6 <= j <= 7) and not (i == 4 and j == 4)], [flat((.0, z), (.9, z), s * .037, .09, .014, m, 0, tap=.6) for z in (.44, 2.24)], bx((.26, .02, .2), (.5, s * .045, 1.76), mat=m, c=.005, cuts=0), bx((.18, .008, .05), (.5, s * .056, 1.77), mat='Coal', c=0, cuts=0), lock(.87, 1.16, s * .037, m, .16, .24), rod(curve([(.70, s * .04, 1.3), (.70, s * .1, 1.26), (.70, s * .1, 1.06), (.70, s * .04, 1.02)], 3), .014, 6, m)))
def DoorIron(v):
    m = ('Iron', 'IronRust', 'Steel')[v - 1]
    with part('leaf', (0, 0, 0)):
        if v == 1: # plates and rivets
            bx((L1 - L0, .05, Z1 - Z0), ((L0 + L1) / 2, 0, (Z0 + Z1) / 2), mat=m, c=.006, cuts=1, wear=0); barrels((.4, 1.3, 2.2)); both(lambda s: ([bx((.88, .014, .72), (.505, s * .03, .46 + .83 * i), mat=m, along='z', c=.004, cuts=0, wear=0) for i in range(3)], [flat((.0, z), (L1, z), s * .036, .1, .014, m, 9, .018) for z in (.05 + .03, .88, 1.71, 2.51)], [flat((x, Z0), (x, Z1), s * .034, .07, .012, m, 0) for x in (.055, .955)], ringpull(.84, 1.3, s * .037, .075, m)))
        if v == 2: # with a grating
            for x0, x1, z0, z1 in ((L0, L1, Z0, 1.5), (L0, .22, 1.5, 2.2), (.79, L1, 1.5, 2.2), (L0, L1, 2.2, Z1)): bx((x1 - x0, .045, z1 - z0), ((x0 + x1) / 2, 0, (z0 + z1) / 2), mat=m, along='z', c=0, cuts=1, wear=0)
            [rod([(x, 0, 1.46), (x, 0, 2.24)], .016, 6, m) for x in (.3, .4, .505, .61, .71)]; rod([(.2, 0, 1.85), (.81, 0, 1.85)], .014, 6, m); barrels((.4, 1.3, 2.35), m); both(lambda s: ([flat(p, q, s * .0225, .07, .016, m, n, .015) for p, q, n in (((.18, 1.48), (.83, 1.48), 5), ((.18, 2.22), (.83, 2.22), 5), ((.2, 1.48), (.2, 2.22), 4), ((.81, 1.48), (.81, 2.22), 4), ((.0, .1), (L1, .1), 7), ((.0, 1.12), (L1, 1.12), 7), ((.05, Z0), (.05, Z1), 10), ((.96, Z0), (.96, Z1), 10))], flat((.1, .16), (.9, 1.06), s * .0225, .06, .012, m, 5, .014), lock(.86, 1.3, s * .024, 'Iron', .14, .2)))
        if v == 3: # with a wheel that moves four bolts
            bx((L1 - L0, .07, Z1 - Z0), ((L0 + L1) / 2, 0, (Z0 + Z1) / 2), mat=m, c=.01, cuts=1, wear=0); barrels((.45, 1.3, 2.15), 'Iron')
            def side(s):
                t = (90 if s < 0 else -90, 0, 0); [flat(p, q, s * .036, .1, .02, 'Iron', n, .02, 'Brass') for p, q, n in (((.07, Z0), (.07, Z1), 10), ((.94, Z0), (.94, Z1), 10), ((.0, .09), (L1, .09), 5), ((.0, 2.5), (L1, 2.5), 5))]; disc(.27, .03, (.505, s * .035, 1.3), 'Iron', 20, t); disc(.2, .02, (.505, s * .063, 1.3), 'Brass', 18, t)
                for a in (45, 135, 225, 315): c, d = math.cos(math.radians(a)), math.sin(math.radians(a)); rod([(.505 + .2 * c, s * .06, 1.3 + .2 * d), (.505 + .4 * c * .9, s * .055, 1.3 + .8 * d)], .022, 7, 'Steel'); bx((.09, .05, .06), (.505 + .36 * c * .9, s * .05, 1.3 + .7 * d), mat='Iron', c=.006, cuts=0)
                rod([(.505, s * .05, 1.3), (.505, s * .15, 1.3)], .025, 8, 'Steel'); ring(.15, .014, (.505, s * .14, 1.3), (90, 0, 0), 'Brass', 18, 6); [rod([(.505, s * .14, 1.3), (.505 + .15 * math.cos(a), s * .14, 1.3 + .15 * math.sin(a))], .01, 5, 'Brass') for a in [math.tau * i / 5 for i in range(5)]]
            both(side)
def Portcullis(v):
    """It goes up as a whole."""
    m = ('Iron', 'WoodDark', 'IronRust')[v - 1]
    with part('gate', (0, 0, 0)):
        if v == 1:
            for i in range(8): x = -.91 + .26 * i; bm((x, 0, .16), (x, 0, 2.58), .06, .04, m, c=.006, cuts=1, wear=.002); lat([(.04, 0), (.0, .17)], 4, (x, 0, .17), (180, 0, 45), m, angle=20)
            for i in range(7): z = .32 + .36 * i; bm((-.98, -.028, z), (.98, -.028, z), .025, .06, m, c=.004, cuts=0, wear=.002); [nailh((-.91 + .26 * k, -.041, z), (0, -1, 0), .02, m) for k in range(8)]; [nailh((-.91 + .26 * k, .021, z), (0, 1, 0), .016, m) for k in range(8)]
        if v == 2:
            for i in range(6): x = -.88 + .352 * i; bm((x, 0, .2), (x, 0, 2.58), .12, .08, m, c=.012, cuts=2, wear=.006); lat([(.075, 0), (.07, .05), (.0, .22)], 4, (x, 0, .22), (180, 0, 45), 'Iron', angle=20); flat((x, .2), (x, .3), -.042, .125, .01, 'Iron', 1); flat((x, .2), (x, .3), .042, .125, .01, 'Iron', 1)
            for i in range(5): z = .44 + .5 * i; bm((-.98, -.06, z), (.98, -.06, z), .05, .11, m, c=.01, cuts=2, wear=.006); [nailh((-.88 + .352 * k, -.086, z), (0, -1, 0), .028, 'Iron') for k in range(6)]; [nailh((-.88 + .352 * k, .041, z), (0, 1, 0), .02, 'Iron') for k in range(6)]
        if v == 3:
            for i in range(11): x = -.94 + .188 * i; rod([(x, 0, .02), (x, 0, .16), (x + (.03 if i in (4, 7) else 0), (-.06 if i == 4 else 0), 1.2), (x, 0, 2.58)], [.003, .021, .021, .021], 6, m)
            for z in (.3, .95, 1.6, 2.25): [bm((-.98, s * .026, z), (.98, s * .026, z), .012, .07, m, c=.003, cuts=0, wear=.002) for s in (-1, 1)]; [nailh((-.94 + .188 * 2 * k + .09, s * .032, z), (0, s, 0), .018, m) for k in range(5) for s in (-1, 1)]
            bm((-.98, 0, 2.54), (.98, 0, 2.54), .1, .1, 'WoodOld', cuts=2, wear=.008); [ring(.06, .014, (x, 0, 2.6 - .02), (0, 90, 0), m, 10, 5) for x in (-.6, .6)]
def Gate(v):
    """Two leaves that hang at x = -1 and x = 1."""
    for k, s in enumerate((-1, 1)):
        with part('leaf%d' % (k + 1), (s, 0, 0)), at((s, 0, 0), (0, 0, 0), (-s, 1, 1)): # made to the right, mirrored for the other
            if v == 1:
                leafboards(5, 'WoodOld', .06, wild=1.4); barrels((.4, 2.2)); both(lambda t: ([bx((.92, .05, .16), (.5, t * .052, z), mat='WoodDark', c=.012, cuts=1) for z in (.35, 1.3, 2.25)], bm((.1, t * .05, .45), (.9, t * .05, 1.22), .045, .14, 'WoodDark', cuts=1), bm((.1, t * .05, 1.4), (.9, t * .05, 2.15), .045, .14, 'WoodDark', cuts=1), [flat((.0, z), (.75, z), t * .077, .06, n=4, tap=.6) for z in (.35, 2.25)], [nailh((x, t * .078, 1.3), (0, t, 0), .02) for x in (.15, .35, .55, .75)], ringpull(.88, 1.3, t * .077, .08)))
            if v == 2: # iron bars with curls
                [bm((x, 0, Z0), (x, 0, Z1), .05, .05, 'Iron', c=.006, cuts=0, wear=0) for x in (.045, .965)]; [bx((.9, .035, .055), (.505, 0, z), mat='Iron', c=.005, cuts=0, wear=0) for z in (.12, .95, 2.05, 2.5)]; [rod([(x, 0, .1), (x, 0, 2.5)], .012, 6, 'Iron') for x in (.2, .352, .505, .658, .81)]; barrels((.35, 2.2))
                [rod(curve([(x, y, .95 + .03), (x + .1 * d, y, 1.12), (x + .06 * d, y, 1.24), (x, y, 1.17), (x + .035 * d, y, 1.12)], 3), .011, 5, 'Iron') for x in (.276, .582) for d in (-.7, .7) for y in (0,)]; [ring(.066, .01, (.121 + .153 * i, 0, 2.275), (90, 0, 0), 'Iron', 10, 5) for i in range(6)]; [ring(.066, .01, (.121 + .153 * i, 0, 2.275 - .15), (90, 0, 0), 'Iron', 10, 5) for i in range(6)]; [ball(.022, (x, 0, 1.55), 'Brass', 7) for x in (.2, .352, .505, .658, .81)]; bx((.1, .06, .2), (.9, 0, 1.1), mat='Iron', c=.008, cuts=0) if s < 0 else None
            if v == 3: # clad with iron scales and big knobs
                leafboards(4, 'WoodRed', .08); barrels((.4, 1.3, 2.2), 'Bronze'); both(lambda t: ([flat(p, q, t * .041, .1, .014, 'Bronze', n, .018, 'Bronze') for p, q, n in (((.06, Z0), (.06, Z1), 0), ((.95, Z0), (.95, Z1), 0), ((.0, .08), (L1, .08), 0), ((.0, 2.5), (L1, 2.5), 0), ((.0, .9), (L1, .9), 0), ((.0, 1.72), (L1, 1.72), 0))], [lat([(.045, 0), (.05, .01), (.035, .035), (.0, .045)], 9, (.28 + .235 * i, t * .04, z), (90 if t < 0 else -90, 0, 0), 'Bronze') for i in range(3) for z in (.3, .5, .7, 1.1, 1.3 + .0, 1.5, 1.92, 2.11, 2.3)], ringpull(.8, 1.4, t * .055, .1, 'Bronze')))
def DoorFrame(v):
    """Around the opening of 2.0 x 2.6 in a wall of 0.5 to 0.6 m: it covers the edges and stands out a little."""
    D = .74
    if v == 1: # dressed stones, a straight arch
        for s in (-1, 1): [blk((w, D + (.03 if w > .4 else 0), .5), (s * (.985 + w / 2), 0, .25 + .505 * i), mat='StoneCut', c=.025, rough=.008) for i, w in enumerate((.46, .34, .46, .34, .46))]
        for i in range(7): a, b = [-1.3 + 2.6 * q / 7 for q in (i, i + 1)]; k = .10; prism([(a * (1 - k * .0) + (.01), 2.605), (b - .01, 2.605), (b * 1.12 - .01, 3.0 + (.12 if i == 3 else 0)), (a * 1.12 + .01, 3.0 + (.12 if i == 3 else 0))], D + (.08 if i == 3 else 0), mat='StoneCut' if i != 3 else 'StonePale', c=.02)
        [blk((.6, D + .1, .1), (s * 1.25, 0, .02), mat='StoneCut', c=.02) for s in (-1, 1)]
    if v == 2: # timber
        for s in (-1, 1): bm((s * 1.125, 0, 0), (s * 1.125, 0, 2.62), .27, D, 'WoodDark', c=.022, cuts=3, wear=.008)
        bx((2.95, D + .04, .32), (0, 0, 2.775), mat='WoodDark', c=.025, cuts=3, wear=.01); bx((3.0, D + .12, .07), (0, 0, 2.97), mat='WoodOak', c=.01, cuts=2)
        for y in (-1, 1): [bm((s * 1.4, y * (D / 2 - .03), 1.9), (s * 1.4, y * (D / 2 - .03), 2.65), .12, .09, 'WoodDark', cuts=0) for s in (-1, 1)]; [nailh((s * x, y * (D / 2 + .02), 2.775), (0, y, 0), .03, 'Iron') for s in (-1, 1) for x in (1.08, 1.2)]; [flat((s * 1.02, .32), (s * 1.24, .32), y * D / 2, .07, .012, 'Iron', 2) for s in (-1, 1)]
    if v == 3: # rich: steps in the stone and a ledge on small brackets
        for y in (-1, 1):
            for w, x, t in ((.36, 1.165, .06), (.2, 1.09, .1)): [bm((s * x, y * (.3 + t / 2), 0), (s * x, y * (.3 + t / 2), 2.62 + w * .8), w, t, 'StonePale', c=.014, cuts=1, wear=.002, end='StonePale') for s in (-1, 1)]; bx((2 * x + w, t + .001, w), (0, y * (.3 + t / 2), 2.605 + w / 2), mat='StonePale', c=.014, cuts=2, wear=.002, end='StonePale')
            bx((2.9, .2, .11), (0, y * .38, 3.07), mat='StonePale', c=.025, cuts=2, wear=.002, end='StonePale'); [prism([(-.07, 0), (.07, 0), (.09, .2), (-.09, .2)], .16, mat='StonePale', c=.012, p=(s * 1.15, y * .37, 2.83)) for s in (-1, 1)]; lat([(0, 0), (.11, 0), (.12, .02), (.07, .035), (.05, .06), (0, .065)], 12, (0, y * .4, 2.82), (90 if y < 0 else -90, 0, 0), 'StonePale'); [blk((.42, .16, .3), (s * 1.17, y * .36, .15), mat='StoneCut', c=.02, rough=.004) for s in (-1, 1)]
        for s in (-1, 1): bx((.05, .6, 2.6), (s * 1.012, 0, 1.3), mat='StonePale', along='z', c=0, cuts=1, wear=0)
        bx((2.1, .6, .05), (0, 0, 2.63), mat='StonePale', c=0, cuts=1, wear=0)
def sill():
    """The worn stones between the feet of an arch: they lie a thumb's breadth over the ground, and people walk over them."""
    x = -.93
    for w in (.58, .7, .56): blk((w, .44 + rnd(-.03, .03), .12), (x + w / 2, rnd(-.02, .02), -.025), mat='StoneRough', c=.02, rough=.008); x += w + .01
def Arch(v):
    """3.0 x 3.15 x 0.55 with a way of 2.1 through it."""
    if v == 1:
        for s in (-1, 1): [blk((w, .5 + (.04 if w > .4 else 0), .385), (s * (1.05 + w / 2), 0, .19 + .39 * i), mat='StoneCut', c=.03, rough=.014) for i, w in enumerate((.44, .36, .44, .36, .44))]; blk((.5, .58, .1), (s * 1.26, 0, 1.98), mat='StoneCut', c=.02)
        archstones(1.03, .30, .5, (0, 0, 1.80), 11, 'StoneCut', key=1.05, gap=.014, keymat='StonePale'); [blk((.3, .46, .3), (s * 1.3, 0, 2.2), mat='StoneCut', c=.03) for s in (-1, 1)]
    if v == 2: # pointed, slim shafts in front
        for s in (-1, 1): core(.42, .42, 1.75, (s * 1.27, 0, .12), 'StoneBlocks', rough=.006); blk((.5, .55, .14), (s * 1.25, 0, .06), mat='StoneDark', c=.02, rough=.004); blk((.5, .55, .12), (s * 1.25, 0, 1.9), mat='StoneDark', c=.025, rough=.004); [lat([(.075, .12), (.075, .2), (.05, .24), (.05, 1.62), (.08, 1.8), (.08, 1.86)], 10, (s * 1.08, y, 0), mat='StonePale') for y in (-.2, .2)]
        r = 1.5; c = r - 1.05 # two arcs that meet over the middle
        for s in (-1, 1):
            top = math.degrees(math.acos(c / r)); n = 6
            for i in range(n): a, b = [math.radians(top * q / n) for q in (i, i + 1)]; b -= .008; P = [(s * (R * math.cos(q) - c), .78 * R * math.sin(q) + 1.96) for R, q in ((r, a), (r + .28, a), (r + .28, b), (r, b))]; prism(P, .46, mat='StoneCut', c=.016)
        prism([(-.12, 2.95), (.12, 2.95), (.15, 3.15), (-.15, 3.15)], .55, mat='StoneDark', c=.015)
    if v == 3: # timber
        for s in (-1, 1): bm((s * 1.24, 0, .1), (s * 1.24, 0, 2.7), .34, .4, 'WoodDark', c=.03, cuts=3, wear=.012); blk((.5, .54, .16), (s * 1.24, 0, .08), mat='StoneCut', c=.03); [bm((s * 1.1, y, 1.85), (s * .5, y, 2.68), .12, .14, 'WoodOak', cuts=1) for y in (-.12, .12)]; [flat((s * 1.24, 2.2), (s * 1.24, 3.05), y * .21, .1, .014, 'Iron', 4) for y in (-1, 1)]
        bx((3.0, .46, .34), (0, 0, 2.84), mat='WoodDark', c=.03, cuts=3, wear=.014); bx((2.7, .55, .1), (0, 0, 3.07), mat='WoodOak', c=.015, cuts=2); lat([(0, -.03), (.13, -.03), (.15, 0), (.13, .03), (0, .03)], 12, (0, -.24, 2.84), (90, 0, 0), 'Bronze'); [rod([(x, -.23, 2.66), (x, -.24, 2.5)], .005, 4, 'Rope') for x in (-.8, .8)]
    if v == 4: # two raw stones and one that lies on them
        for s in (-1, 1): core(.5, .56, 2.62, (s * 1.27, 0, -.04), 'StoneRough', .42, .46, rough=.06, seg=.3, shift=(s * -.02, 0), rc=.09, caps=(False, True))
        with at((0, 0, 2.86), (0, 1.5, 0)), at(turn=(0, 90, 0)): core(.56, .55, 2.98, (0, 0, -1.49), 'StoneRough', .5, .5, rough=.07, seg=.3, rc=.1, caps=(True, True))
        [lat([(.07, 0), (.075, .008), (.055, .012)], 12, (s * 1.25, -.275, 1.5 + .35 * k), (90, 0, 0), 'StoneDark') for s in (-1, 1) for k in (-1, 0, 1)]; [rk(rnd(.12, .24), (s * rnd(1.05, 1.4), -.3, 0), mat='StoneRough', tris=50) for s in (-1, 1) for _ in range(2)]
    if v == 5: # an old one: mossy, a stone has slipped
        for s in (-1, 1): [blk((w, .5 + rnd(-.03, .04), .375), (s * (1.05 + w / 2) + rnd(-.012, .012), rnd(-.02, .02), .19 + .385 * i), mat=('StoneMossy', 'StoneRough', 'StoneMossy')[(i + (s > 0)) % 3], c=.045, rough=.03) for i, w in enumerate((.45, .38, .42, .36, .44) if s < 0 else (.42, .45, .36, .44, .38))]
        r = 1.05
        for i in range(9): a, b = [math.pi * q / 9 for q in (i, i + 1)]; d = -.09 if i == 5 else 0; prism([(R * math.cos(q), 1.93 + d + (R * math.sin(q)) * .88) for R, q in ((r, a + .008), (r + .33, a + .008), (r + .33, b - .008), (r, b - .008))], .5 + rnd(-.04, .04), mat='StoneMossy' if i % 3 else 'StoneRough', c=.03)
        [rk((.36, .3, .24), (x, y, 0), mat='StoneMossy', tris=70) for x, y in ((-1.3, -.2), (1.38, -.18))]; straws(24, lambda: ((pick(-1, 1) * rnd(1.05, 1.45), -.26, 0), (0, -.2, 1)), .2, .009, 'Moss')
    sill()
def StairsUp(v):
    """Five steps, 0.24 high and 0.5 deep, from y = -1.35 to 1.15. People walk on them: the tops must stay where they are."""
    def top(i): return .24 * (i + 1)
    def y0(i): return -1.35 + .5 * i
    if v in (1, 4): # stone slabs on a wall
        m = 'StoneCut' if v == 1 else 'Marble'
        for i in range(5):
            n = 3 if i % 2 else 2; e = [-1.2, -.38 + .1 * (i % 3), .46, 1.2] if n == 3 else [-1.2, -.14 + .13 * i, 1.2]
            for a, b in zip(e, e[1:]): bx((b - a - .012, .56 if i < 4 else .5, .11 if v == 1 else .07), ((a + b) / 2, y0(i) + (.25 if i == 4 else .28) - (.025 if v == 4 else 0), top(i) - (.055 if v == 1 else .035)), mat=m, along='x', c=.018, cuts=2, wear=0, end=m)
            for a, b in ((-1.19, -.4), (-.39, .42), (.43, 1.19)): blk((b - a - .012, .3, .14 if v == 1 else .18), ((a + b) / 2, y0(i) + .18, top(i) - .17), mat='StoneRough' if v == 1 else 'MarbleDark', c=.015, rough=.006)
        for s in (-1, 1): [bx((.1, 2.5 - .5 * i - .06, .23), (s * 1.13, .25 * i + .02 - .1, .117 + .24 * i), mat='StoneBlocks' if v == 1 else 'Marble', along='y', c=0, cuts=0, wear=0) for i in range(5)]
        if v == 4: # low walls with balls at the sides stay beside the way
            [bx((1.1, .5, .012), (0, y0(i) + .22, top(i) + .004), mat='Carpet@accent', c=.003, cuts=0, wear=0) or bx((1.1, .012, .235), (0, y0(i) - .03, top(i) - .118), mat='Carpet@accent', c=0, cuts=0, wear=0) or rod([(-.58, y0(i) + .478, top(i) + .012), (.58, y0(i) + .478, top(i) + .012)], .009, 5, 'Brass') for i in range(5)]
    if v == 2: # timber
        for i in range(5): [bx((2.4 + rnd(-.02, .0), .265, .06), (0, y0(i) + .1 + .27 * k, top(i) - .03), mat='WoodOak', c=.012, cuts=2, wear=0) for k in range(2)]; bx((2.26, .03, .185), (0, y0(i) + .03, top(i) - .15), mat='WoodOld', c=.004, cuts=1); [nailh((s * 1.08, y0(i) + .1 + .27 * k, top(i) + .001), (0, 0, 1), .012) for s in (-1, 1) for k in range(2)]
        for x in (-1.13, 0, 1.13): P = [(-1.32, 0)] + [q for i in range(5) for q in ((-1.32 + .5 * i, top(i) - .06), (-1.32 + .5 * (i + 1), top(i) - .06))] + [(1.15, 0), (.8, 0)]; P = [(a, b) for a, b in P]; P = [(min(a, 1.12), b) for a, b in P]; prism(P[:-2] + [(1.12, 0)], .07, mat='WoodDark', p=(x, 0, 0), turn=(0, 0, 90))
        bx((2.3, .04, 1.1), (0, 1.12, .57), mat='WoodOld', c=0, cuts=0)
    if v == 3: # worn field stones
        for i in range(5):
            x = -1.2
            while x < 1.18: w = min(rnd(.36, .62), 1.2 - x); w = 1.2 - x if 1.2 - x - w < .25 else w; d = .54 if i < 4 else .5; bx((w - .02, d, .24), (x + w / 2, y0(i) + d / 2, top(i) - .12), mat=('StoneRough', 'StoneMossy', 'StoneRough', 'RockGranite')[rng.randint(4)], along='x', c=.04, cuts=0, wear=0, end='StoneRough'); x += w
            if i: core(2.34, .44, .24 * i, (0, y0(i) + .27, 0), 'StoneRubble', rough=.01, caps=(False, True))
        [rk(rnd(.14, .3), (s * rnd(1.12, 1.2), y, 0), mat='StoneMossy', tris=60) for s in (-1, 1) for y in (-1.0, -.3, .5)]; straws(30, lambda: ((pick(-1, 1) * 1.2, rnd(-1.2, 1.1), 0), (0, 0, 1)), .16, .008, 'Moss')
def shaft(v):
    """There is no hole in the floor, so the way down is drawn as a relief: every step is less wide, less deep and darker than the one before, the walls
    beside them come together, and at the end is a black opening. All of it lies between the floor and the top of the low walls."""
    n = 8; g = .84; d0 = 1.74 * (1 - g) / (1 - g ** n); Y = [-1.15 + d0 * (1 - g ** i) / (1 - g) for i in range(n + 1)]; half = lambda y: 1.09 - .5 * min(1., (y + 1.15) / 1.74); low = lambda y: .058 - .044 * (y + 1.15) / 1.74
    def light(x, y, z):
        if abs(x) > 1.135 or y > 1.135 or y < -1.152: return 1.
        t = max(0., min(1., (y + 1.15) / 1.74)); h = (y - .6) / .53
        if y > .595: return .02 if abs(x) < .562 and (h < .43 or (x / .56) ** 2 + ((h - .42) / .46) ** 2 < 1.03) else .42
        if abs(x) > half(y) + .012 or z > low(y) + .02: return (1 - .8 * t ** .8) * (.45 + 1.1 * max(0., z))
        i = max(0, sum(q <= y + .004 for q in Y) - 1); u = (y - Y[i]) / max(.01, Y[min(i + 1, n)] - Y[i]); return (1 - .94 * t ** .75) * (1.05 if u < .2 else 1 - .75 * max(0., min(1., u)))
    dim[0] = light; tread = ('StoneCut', 'WoodOak', 'Marble', 'StoneRough')[v - 1]; side_ = ('StoneBlocks', 'WoodOld', 'Marble', 'StoneBlocksMossy')[v - 1]
    for i in range(n):
        y0, y1 = Y[i], Y[i + 1] - .012 * g ** i; z = low(y0); s = (rnd(0, 7), rnd(0, 7)); C = [y0, y0 + (y1 - y0) * .12, y0 + (y1 - y0) * .5, y1]; X = [-1, -.4 + rnd(-.2, .2), .4 + rnd(-.2, .2), 1]
        for p, q in zip(C, C[1:]):
            for m_, k in zip(X, X[1:]): P = [(m_ * half(p), p, z), (k * half(p), p, z), (k * half(q), q, z - (.004 if q == y1 else 0)), (m_ * half(q), q, z - (.004 if q == y1 else 0))]; add(P, [(0, 1, 2, 3)], [(x + s[0], y + s[1]) for x, y, _ in P], tread, 30.)
        add([(-half(y0), y0, .004), (half(y0), y0, .004), (half(y0), y0, z), (-half(y0), y0, z)], [(0, 1, 2, 3)], [(0, 0), (2, 0), (2, z), (0, z)], tread, 30.)
    add([(-1.15, -1.15, .005), (1.15, -1.15, .005), (1.15, .62, .005), (-1.15, .62, .005)], [(0, 1, 2, 3)], [(0, 0), (1, 0), (1, 1), (0, 1)], 'Coal')
    top = (.42, .13, .1, .3)[v - 1]
    for e in (-1, 1): surf(lambda u, w: (e * (half(-1.15 + 1.76 * u) + (1.16 - half(-1.15 + 1.76 * u)) * w), -1.15 + 1.76 * u, low(-1.15 + 1.76 * u) - .01 + (top - low(-1.15 + 1.76 * u)) * w), 9, 4, side_, 0, 80., flip=e > 0)
    # the opening at the end leans at the back wall
    H = (.47, .43, .43, .47)[v - 1]; lean = lambda x, h: (x, .6 + .53 * h, .012 + (H - .012) * h); arch = [(.56, 0), (.56, .42)] + [(.56 * math.cos(q), .42 + .46 * math.sin(q)) for q in [math.radians(t) for t in (22, 45, 68, 90, 112, 135, 158)]] + [(-.56, .42), (-.56, 0)]
    add([lean(*q) for q in arch], [tuple(range(len(arch)))], [(q[0], q[1]) for q in arch], 'StoneDark'); out = [(1.14, 0), (1.14, .42), (1.14, .7), (1.14, 1), (.5, 1), (0, 1), (-.5, 1), (-1.14, 1), (-1.14, .7), (-1.14, .42), (-1.14, 0)]
    V = [lean(*q) for q in arch] + [lean(*q) for q in out]; F = [(i, i + 11, i + 12, i + 1) for i in range(10)]; add(V, F, [(x * 1., y * .9) for x, y in [(arch + out)[i] for f in F for i in f]], side_, 30.)
    for i in range(10): p, q = arch[i], arch[i + 1]; k = 1.17; P = [lean(*p), lean(p[0] * k, p[1] * (1.1 if p[1] > .42 else 1)), lean(q[0] * k, q[1] * (1.1 if q[1] > .42 else 1)), lean(*q)]; P = [(x, y - .012, z + .014) for x, y, z in P]; add(P, [(0, 1, 2, 3)], [(0, 0), (.1, 0), (.1, .2), (0, .2)], ('StonePale', 'WoodDark', 'MarbleDark', 'StoneCut')[v - 1], 30.)
def StairsDown(v):
    """2.7 x 0.5 x 2.65: low walls or rails around a way down. In front it is open."""
    shaft(v)
    if v == 1:
        for s in (-1, 1): stonewall(2.6, .4, .2, p=(s * 1.25, 0, 0), turn=(0, 0, 90), rows=2, sizes=(.4, .6), mats=['StoneCut'], rough=.008); [bx((.27, .86, .1), (s * 1.25, -.87 + .87 * i, .45), mat='StoneCut', c=.02, cuts=0, wear=.004, end='StoneCut') for i in range(3)]
        stonewall(2.3, .4, .2, p=(0, 1.25, 0), rows=2, sizes=(.4, .6), mats=['StoneCut'], rough=.008); [bx((.89, .27, .1), (-.9 + .9 * i, 1.24, .455), mat='StoneCut', c=.02, cuts=0, wear=.004, end='StoneCut') for i in range(3)]
    if v == 2: # wooden rails on a low kerb
        for s in (-1, 1): bx((.2, 2.6, .12), (s * 1.25, 0, .06), mat='WoodDark', c=.012, cuts=2); [bm((s * 1.25, y, .1), (s * 1.25, y, .5), .1, .1, 'WoodDark', cuts=0) for y in (-1.22, 0, 1.22)]; bx((.1, 2.6, .07), (s * 1.25, 0, .43), mat='WoodOak', c=.012, cuts=2); bx((.05, 2.5, .05), (s * 1.25, 0, .26), mat='WoodOak', c=.008, cuts=1)
        bx((2.5, .2, .12), (0, 1.25, .06), mat='WoodDark', c=.012, cuts=2); bx((2.5, .1, .07), (0, 1.25, .43), mat='WoodOak', c=.012, cuts=2); bx((2.4, .05, .05), (0, 1.25, .26), mat='WoodOak', c=.008, cuts=1); bx((2.3, .1, .05), (0, -1.2, .03), mat='WoodDark', c=.008, cuts=1)
    if v == 3: # marble with small balusters
        for s in (-1, 1): bx((.24, 2.65, .09), (s * 1.24, 0, .045), mat='Marble', c=.015, cuts=1, wear=0); bx((.22, 2.65, .08), (s * 1.24, 0, .46), mat='Marble', c=.02, cuts=1, wear=0); [lat([(.05, .09), (.03, .12), (.055, .2), (.06, .25), (.03, .35), (.05, .42)], 9, (s * 1.24, -1.1 + .275 * i, 0), mat='Marble') for i in range(9)]; [bx((.2, .2, .34), (s * 1.24, y, .25), mat='MarbleDark', along='z', c=.012, cuts=0, wear=0) for y in (-1.23, 1.22)]
        bx((2.3, .22, .09), (0, 1.22, .045), mat='Marble', c=.015, cuts=1, wear=0); bx((2.3, .2, .08), (0, 1.22, .46), mat='Marble', c=.02, cuts=1, wear=0); [lat([(.05, .09), (.03, .12), (.055, .2), (.06, .25), (.03, .35), (.05, .42)], 9, (-.96 + .275 * i, 1.22, 0), mat='Marble') for i in range(8)]
    if v == 4: # broken, mossy
        for s in (-1, 1): stonewall(2.6, .5, .24, p=(s * 1.24, 0, 0), turn=(0, 0, 90), rows=2, sizes=(.3, .55), mats=['StoneMossy', 'StoneRough'], rough=.03, c=.045, hole=lambda a, b, z0, z1, s=s: z0 > .15 and (a * s < -.3 if s > 0 else a < -.75))
        stonewall(2.25, .48, .24, p=(0, 1.23, 0), rows=2, sizes=(.3, .55), mats=['StoneMossy', 'StoneRough'], rough=.03, c=.045); [rk(rnd(.14, .28), (x, y, .02), mat='StoneMossy', tris=60) for x, y in ((-.95, -.7), (1.0, -1.05), (.85, -.5))]; straws(30, lambda: ((pick(-1, 1) * rnd(1.0, 1.35), rnd(-1.25, 1.2), .02), (0, 0, 1)), .18, .009, 'Moss')
def Hatch(v):
    """1.6 x 1.6 in the floor, the lid turns at the back."""
    m = ('WoodOak', 'WoodOld', 'Iron', 'WoodDark')[v - 1]
    if v != 3: [bx((1.6, .12, .09), (0, s * .74, .04), mat='WoodDark' if v != 4 else 'StoneCut', c=.012, cuts=1) for s in (-1, 1)]; [bx((.12, 1.36, .09), (s * .74, 0, .04), mat='WoodDark' if v != 4 else 'StoneCut', c=.012, cuts=1) for s in (-1, 1)]
    else: [bx((1.6, .1, .08), (0, s * .75, .035), mat='IronRust', c=.008, cuts=0) for s in (-1, 1)]; [bx((.1, 1.4, .08), (s * .75, 0, .035), mat='IronRust', c=.008, cuts=0) for s in (-1, 1)]
    bx((1.38, 1.38, .01), (0, 0, .012), mat='Coal', c=0, cuts=0)
    with part('lid', (0, .68, .07)):
        def pull(x, y, z, mm='Iron'): ring(.075, .012, (x, y - .03, z + .012), mat=mm, n=12, sides=5); rod([(x - .035, y + .04, z), (x - .035, y + .04, z + .025), (x + .035, y + .04, z + .025), (x + .035, y + .04, z)], .012, 5, mm)
        if v in (1, 2): planks((-.675, -.675, .075), (.675, -.675, .075), (.675, .675, .075), (-.675, .675, .075), 6 if v == 1 else 5, m, .045, .005, .6 if v == 1 else 1.5, cuts=1)
        if v == 1: [bx((1.3, .09, .014), (0, y, .103), mat='Iron', c=.003, cuts=0) for y in (-.42, .42)]; [nailh((-.55 + .22 * i, y, .11), (0, 0, 1), .018) for i in range(6) for y in (-.42, .42)]; pull(0, -.56, .1); [rod([(x - .08, .68, .1), (x + .08, .68, .1)], .022, 7, 'Iron') for x in (-.42, .42)]
        if v == 2: [bx((1.24, .13, .035), (0, y, .112), (0, 0, a), 'WoodOld', c=.006, cuts=1) for y, a in ((-.4, 1), (.4, -1.5))]; bm((-.55, -.32, .112), (.55, .32, .112), .11, .03, 'WoodOld', cuts=1); [nailh((-.5 + .25 * i, y, .131), (0, 0, 1), .014, 'IronRust') for i in range(5) for y in (-.4, .4)]; rope([(-.09, -.58, .09), (-.05, -.6, .16), (.05, -.6, .16), (.09, -.58, .09)], .015); [bx((.09, .3, .012), (x, .56, .102), mat='IronRust', c=.003, cuts=0) for x in (-.45, .45)]
        if v == 3: # a grate
            [bx((1.38, .07, .035), (0, s * .65, .07), mat=m, c=.005, cuts=0) for s in (-1, 1)]; [bx((.07, 1.3, .035), (s * .65, 0, .07), mat=m, c=.005, cuts=0) for s in (-1, 1)]; [bx((.028, 1.28, .03), (-.53 + .1325 * i, 0, .07), mat=m, c=.004, cuts=0) for i in range(9)]; [bx((1.28, .03, .02), (0, y, .06), mat=m, c=0, cuts=0) for y in (-.33, 0, .33)]; pull(0, -.6, .088); [rod([(x - .07, .68, .075), (x + .07, .68, .075)], .024, 7, 'IronRust') for x in (-.42, .42)]
        if v == 4: # a disc of iron in a square of boards
            planks((-.675, -.675, .07), (.675, -.675, .07), (.675, .675, .07), (-.675, .675, .07), 7, m, .04, .004, .5, cuts=1); disc(.5, .02, (0, 0, .085), 'Iron', 22, c=.008); [bx((1.0, .08, .014), (0, 0, .108), (0, 0, a), 'Iron', c=.004, cuts=0) for a in (45, 135)]; [nailh((.43 * math.cos(a), .43 * math.sin(a), .106), (0, 0, 1), .02, 'Brass') for a in [math.tau * i / 12 for i in range(12)]]; disc(.1, .03, (0, 0, .106), 'Brass', 12); pull(0, -.02, .135, 'Brass')
def Ladder(v):
    """4 m high, a rung every third of a meter up to the floor at 3 m."""
    Z = [i / 3 for i in range(1, 10)]
    if v == 1: [bm((s * .3, 0, 0), (s * .3, 0, 4.0), .08, .085, 'WoodDark', cuts=4, wear=.005) for s in (-1, 1)]; [rod([(-.35, 0, z), (.35, 0, z)], [.026, .026], 8, 'WoodOak') for z in Z]
    if v == 2: [log((s * .3, 0, 0), (s * .28, 0, 4.0), .05, .042, 'BarkBirch', 8, .012, 5) for s in (-1, 1)]; [log((-.36, -.03, z), (.36, -.03, z + rnd(-.01, .01)), .03, .028, 'BarkOak', 7, n=1) for z in Z]; [ring(.066, .012, (s * .3, -.012, z + .02 * k - .01), (12, 0, 0), 'Rope', 8, 4) for s in (-1, 1) for z in Z for k in range(2)]
    if v == 3: [bm((s * .3, 0, 0), (s * .3, 0, 4.0), .045, .06, 'Iron', c=.006, cuts=1, wear=.002) for s in (-1, 1)]; [rod([(-.3, 0, z), (.3, 0, z)], .017, 7, 'Iron') for z in Z]; [bm((s * .3, .02, z), (s * .3, .16, z), .04, .02, 'Iron', cuts=0, c=.003) for s in (-1, 1) for z in (.75, 2.0, 3.25)]; [nailh((s * .323, 0, z), (s, 0, 0), .014) for s in (-1, 1) for z in Z]
    if v == 4: # boards with nailed treads, one mended
        [bm((s * .3, 0, 0), (s * .3, 0, 4.0), .05, .12, 'WoodOld', cuts=4, wear=.008) for s in (-1, 1)]; [bx((.72, .035, .09), (0, -.07, z), (0, rnd(-1.5, 1.5), 0), 'WoodOld' if i != 3 else 'WoodPale', c=.006, cuts=1) for i, z in enumerate(Z)]; [nailh((s * .3 + rnd(-.01, .01), -.088, z + k * .02), (0, -1, 0), .01, 'IronRust') for s in (-1, 1) for z in Z for k in (-1, 1)]; bx((.045, .1, .7), (-.25, 0, 1.7), mat='WoodPale', cuts=0)

B = 'Buildings'
run({'Door': (B, Door, 5), 'DoorReinforced': (B, DoorReinforced, 3), 'DoorIron': (B, DoorIron, 3), 'Portcullis': (B, Portcullis, 3), 'Gate': (B, Gate, 3), 'DoorFrame': (B, DoorFrame, 3), 'Arch': (B, Arch, 5), 'StairsUp': (B, StairsUp, 4), 'StairsDown': (B, StairsDown, 4), 'Hatch': (B, Hatch, 4), 'Ladder': (B, Ladder, 4)})
