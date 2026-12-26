"""Works of craftsmen: Forge, Kiln, Smelter, Glassworks, Loom, Tannery, Workbench, Sawmill. bl.sh WorksCrafts.py [Forge:2 Loom …]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from WorksKit import *

def anvil(p, turn=0, s=1., stump=True, mat='Iron'):
    with at(p, (0, 0, turn), s):
        z = 0
        if stump:
            z = .5; log((0, 0, 0), (0, 0, .5), .27, .25, 'BarkOak', 12, n=2); hoop(.262, .05, .008, (0, 0, .38), sides=12)
        for w, d, h, a, b in ((.34, .26, .05, 1, 1), (.30, .22, .05, .62, .6), (.19, .13, .08, 1, 1), (.19, .13, .05, 1.5, 1.35)): bar(h, w, d, mat, Matrix.Translation((0, 0, z)), c=.008, cuts=0, taper=a, tap2=b, wear=.002); z += h - .002
        bx((.40, .16, .1), (-.03, 0, z + .05), mat=mat, c=.008, cuts=0, wear=.002, end=mat); bx((.38, .15, .012), (-.03, 0, z + .105), mat='Steel', c=.004, cuts=0, wear=0, end='Steel')
        rod([(.15, 0, z + .055), (.24, 0, z + .062), (.33, 0, z + .072), (.42, 0, z + .088), (.455, 0, z + .095)], [.052, .05, .038, .018, .005], 8, mat)
    return z + .11
def hammer(p, turn=(0, 0, 0), L=.34, head=.13):
    with at(p, turn): rod([(0, 0, 0), (0, 0, L / 2), (0, 0, L)], [.013, .016, .012], 6, 'WoodPale'); bx((head, .04, .045), (0, 0, L - .02), mat='Iron', c=.007, cuts=0, end='Steel')
def tongs(p, turn=(0, 0, 0), L=.5):
    with at(p, turn):
        for s in (-1, 1): rod([(s * .05, 0, 0), (s * .03, 0, -L * .4), (0, s * .008, -L * .7), (-s * .035, 0, -L * .85), (0, 0, -L)], [.008, .008, .012, .009, .007], 5, 'Iron')
def bellows(p, turn=(0, 0, 0), s=1., L=1.0, open=.34, wood='WoodOak'):
    """Lies along y with the pipe at -y; the lower board at z = 0."""
    def drop(k, z, lift=0): return [(k * .34 * math.sin(a) * (1 - .55 * max(0, -math.cos(a)) ** 1.0), L * (.45 + .5 * math.cos(a) * (1 if math.cos(a) > 0 else 1.0)) * (.97 + .03 * k), z + lift * (.45 + .5 * math.cos(a))) for a in [i / 14 * math.tau for i in range(14)]][::-1]
    with at(p, turn, s):
        loft([drop(1.04, -.02), drop(1.04, .025)], wood); R = []
        for i in range(7): t = i / 6; R.append(drop(1.0 if i % 2 == 0 else .86, .025 + .02 * t, open * t))
        loft(R, 'Leather', (False, False), angle=30); loft([drop(1.04, .045, open), drop(1.04, .09, open)], wood)
        for i in range(8): a = math.tau * (i + .5) / 14 - .8; nailh((.34 * math.sin(a) * .95, L * (.45 + .5 * math.cos(a)) * .97, .09 + open * (.45 + .5 * math.cos(a))), (0, 0, 1), .014)
        rod([(0, .02, .03), (0, -.2, .03), (0, -.42, .02)], [.06, .04, .028], 8, 'Iron'); rod([(0, L * .9, .09 + open * .92), (0, L * 1.18, .12 + open * 1.05)], .022, 6, 'WoodDark')
def coals(w, d, z, p=(0, 0), n=16, hot=.6):
    with at((p[0], p[1], z)):
        mound(w / 2, d / 2, .1, mat='Ember', rings=3, sides=12, rough=.25, power=2)
        for i in range(n): a = rnd(0, 6.28); r = rnd(.5, 1) ** .6; rk(rnd(.07, .13), (w / 2 * r * math.cos(a), d / 2 * r * math.sin(a), rnd(0, .03) + .07 * (1 - r)), mat='Coal' if rnd(0, 1) > hot * (1 - r) * 1.6 else 'Ember', tris=40)
def rimstones(w, d, z, mat, h=.1, over=.05, n=None, inner=.2, p=(0, 0)):
    """Slabs around an opening."""
    n = n or max(2, round(w / .45)); q = d - 2 * inner + 2 * over; m = max(1, round(q / .45)) if q > .05 else 0
    for s in (-1, 1):
        for i in range(n): blk((w / n + (over * 2 / n) - .01, inner, h), (p[0] - w / 2 - over + (w + 2 * over) * (i + .5) / n, p[1] + s * (d / 2 - inner / 2 + over), z + h / 2), mat=mat, c=.02)
    for s in (-1, 1):
        for i in range(m): blk((inner, q / m - .01, h), (p[0] + s * (w / 2 - inner / 2 + over), p[1] - q / 2 + q * (i + .5) / m, z + h / 2), mat=mat, c=.02)
def quoins(w, d, h, p=(0, 0, 0), mat='StoneCut', rows=3, out=.02, long=.3, short=.17, corners=((-1, -1), (1, -1), (-1, 1), (1, 1))):
    e = h / rows
    for sx, sy in corners:
        for i in range(rows): a, b = (long, short) if (i + (sx * sy > 0)) % 2 else (short, long); blk((a, b, e - .012), (p[0] + sx * (w / 2 + out - a / 2), p[1] + sy * (d / 2 + out - b / 2), p[2] + e * (i + .5)), mat=mat, c=.02)

def Forge(v):
    if v == 1: # stone, with a stone hood
        with at((-.42, .08, 0)):
            core(1.34, 1.04, .8, mat='StoneRubble'); quoins(1.34, 1.04, .8, mat='StoneCut'); rimstones(1.34, 1.04, .8, 'StoneCut', .12); coals(.95, .66, .83)
            for x in (-.56, .56): core(.24, .5, .62, (x, .34, .9), 'StoneCut', rough=.015); blk((.3, .56, .12), (x, .33, 1.56))
            bx((1.5, .16, .2), (0, .04, 1.7), mat='WoodDark', c=.02, cuts=2, wear=.01); core(1.42, .72, .75, (0, .26, 1.74), 'StoneRubble', .62, .5, caps=(True, True), curve=.75, shift=(0, .06)); core(.62, .5, .42, (0, .32, 2.46), 'StoneRubble', .56, .46, rough=.02); rimstones(.6, .5, 2.86, 'StoneCut', .1, .03, 1, .16, (0, .32))
            core(1.1, .16, .85, (0, .5, .9), 'StoneDark')
        z = anvil((.82, -.3, 0), 0); hammer((.72, -.28, z + .022), (90, 0, 25)); bucket((.98, .38, 0), .16, .3, fill='Works_Water'); tongs((.18, -.06, 1.62)); tongs((.05, -.06, 1.62), L=.42)
        with at((-.42, -.62, 0)):
            for i in range(5): rk(rnd(.08, .15), (rnd(-.5, .5), rnd(-.06, .05), 0), mat='Coal', tris=40)
        mark('fire', (-.42, 0, .95)); mark('smoke', (-.42, .4, 2.95))
    if v == 2: # brick, a copper hood and a great pair of bellows overhead
        with at((-.35, .1, 0)):
            for s in (-1, 1): core(.3, .98, .55, (s * .52, 0, 0), 'Brick', rough=.01)
            core(.8, .1, .56, (0, .42, 0), 'Brick', rough=.0); archstones(.36, .14, .98, (0, 0, .36), 7, 'Brick', key=1.); core(1.36, .98, .22, (0, 0, .56), 'Brick', rough=.01, caps=(True, True)); rimstones(1.34, .98, .78, 'StoneDark', .1, .04, 3, .18); coals(.95, .6, .8, n=18); sack((-.05, -.02, 0), .2, .3, 'LinenDirty', open='Coal')
            core(1.2, .2, .9, (0, .42, .86), 'Brick', rough=.01)
            R = lambda w, d, z, y: [(-w, y - d, z), (0, y - d - .02, z), (w, y - d, z), (w, y + d, z), (0, y + d, z), (-w, y + d, z)]
            loft([R(.70, .42, 1.62, .08), R(.70, .42, 1.72, .08), R(.52, .34, 1.98, .14), R(.28, .24, 2.3, .22), R(.2, .18, 2.52, .27)], 'Copper', (False, False), angle=30); loft([R(.17, .15, 2.5, .27), R(.25, .21, 2.28, .22), R(.49, .31, 1.95, .14), R(.66, .39, 1.68, .08), R(.70, .42, 1.62, .08)], 'StoneDark', (False, False), angle=30)
            for w, z, y, d in ((.71, 1.67, .08, .43), (.21, 2.5, .27, .19)): [bx((2 * w, .02, .05), (0, y + s * d, z), mat='Brass', c=.004, cuts=0, wear=0) for s in (-1, 1)]; [bx((.02, 2 * d, .05), (s * w, y, z), mat='Brass', c=.004, cuts=0, wear=0) for s in (-1, 1)]
            for x in (-.6, -.3, 0, .3, .6): nailh((x, -.36, 1.67), r=.018, mat='Copper')
            lat([(.17, 0), (.17, .42), (.25, .44), (.25, .48), (.14, .48), (.14, .3)], 14, (0, .27, 2.5), mat='Copper')
            for x in (-.66, .66): bm((x, .45, .85), (x, .45, 1.72), .07, .07, 'Iron', cuts=0, wear=.002); bm((x, .45, 1.2), (x, -.25, 1.64), .035, .035, 'Iron', cuts=0, wear=.002)
        z = anvil((.84, -.32, 0), 8, 1.05)
        with at((.74, .42, 0)): core(.62, .42, .42, mat='StoneCut', rough=.01, seg=.6, caps=(False, False)); core(.5, .3, .02, (0, 0, .36), 'Works_Water', rough=0); rimstones(.62, .42, .42, 'StoneCut', .06, .01, 2, .08)
        tongs((.62, .27, .62), (12, 0, 0), .55); mark('fire', (-.35, 0, .92)); mark('smoke', (-.35, .37, 3.0))
    if v == 3: # of field stones, open, under a small roof of shingles
        with at((-.42, .05, 0)):
            courses(.66, .72, n=11, rows=3, t=.3, mats=['RockGranite', 'StoneRough', 'StoneMossy'], rough=.035, c=.05); mound(.52, .52, .16, (0, 0, .6), 'Coal', 3, 12, .2); coals(.72, .7, .68, n=12); lat([(.38, 0), (.6, 0), (.6, .02), (.38, .02)], 11, (0, 0, .7), mat='Mud')
        P = [(-1.1, .5), (.28, .5), (-1.1, -.5), (.28, -.5)]
        for i, (x, y) in enumerate(P): log((x, y, 0), (x * .98, y * .96, 2.1 if y < 0 else 2.35), .065, .055, 'BarkOak', 8, .02)
        for y, z in ((-.5, 2.08), (.5, 2.33)): log((-1.2, y, z), (.4, y, z + .02), .055, .05, 'BarkOak', 7)
        for x in (-1.1, -.42, .28): bm((x, -.66, 2.09), (x, .64, 2.44), .05, .06, 'WoodOld', cuts=0)
        planks((-1.22, -.66, 2.14), (.42, -.66, 2.14), (.42, .64, 2.49), (-1.22, .64, 2.49), 9, 'WoodOld', .025, wild=1.5, gone=(4,)); lat([(.16, 0), (.15, .7), (.2, .72), (.2, .76), (.1, .76), (.1, .5)], 10, (-.42, .1, 2.2), mat='IronRust', wob=.03); R = lambda w, z: [(-.42 + w * math.cos(a), .05 + w * math.sin(a), z) for a in [i / 10 * math.tau for i in range(10)]]; loft([R(.52, 1.62), R(.5, 1.68), R(.15, 2.2)], 'IronRust', (False, False), angle=30); loft([R(.14, 2.18), R(.49, 1.66), R(.52, 1.62)], 'StoneDark', (False, False), angle=30)
        for a in (45, 135, 225, 315): c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); chain((-.42 + .45 * c, .05 + .45 * s, 1.68), (-.42 + .62 * c, .05 + .4 * s, 2.15 + .1 * s), .12, .008)
        anvil((.84, -.3, 0), -12, .95); hammer((.70, -.2, .87), (90, 0, 25))
        log((.62, .45, .12), (1.18, .4, .12), .13, .12, 'BarkPine', 9, n=2); log((.7, .5, .33), (1.15, .42, .33), .1, .1, 'BarkPine', 9, n=2); tongs((-.1, -.52, 1.95)); tongs((.05, -.52, 1.95), L=.4); bucket((.42, -.5, 0), .13, .26, 'WoodOld', fill='Works_Water'); mark('fire', (-.42, .05, .85)); mark('smoke', (-.42, .1, 2.98))
    if v == 4: # a rich one: dark stone, banded with iron, a round chimney, the bellows beside it
        with at((-.3, .12, 0)):
            core(1.1, 1.0, .86, mat='StoneBlocks', w2=1.0, d2=.94); quoins(1.1, 1.0, .84, rows=4, mat='StoneDark', out=.01); rimstones(1.04, .96, .86, 'StoneDark', .1, .07, 3, .2); coals(.75, .6, .9, n=16)
            core(1.06, .2, .95, (0, .4, .94), 'StoneBlocks', rough=.01)
            for x in (-.44, .44): lat([(0, 0), (.11, 0), (.11, .07), (.08, .1), (.075, .56), (.12, .64), (.12, .7), (0, .7)], 10, (x, -.3, .95), mat='StoneDark')
            archstones(.36, .16, .24, (0, -.3, 1.62), 7, 'StoneDark', key=1.25); R = lambda w, d, z, y: [(-w, y - d, z), (-w * .3, y - d - .03, z), (w * .3, y - d - .03, z), (w, y - d, z), (w, y + d, z), (w * .3, y + d, z), (-w * .3, y + d, z), (-w, y + d, z)]
            loft([R(.62, .48, 1.9, .05), R(.62, .48, 2.02, .05), R(.44, .38, 2.25, .12), R(.27, .26, 2.55, .22)], 'StoneBlocks', (True, False), angle=40)
            for x in (-.5, .5): blk((.2, .8, .3), (x, .1, 1.77), mat='StoneDark')
            lat([(.27, 0), (.25, .4), (.33, .44), (.33, .52), (.2, .52), (.2, .3)], 12, (0, .22, 2.5), mat='StoneDark')
            for z, w, d in ((2.0, .63, .49),): [bx((2 * w + .02, .02, .06), (0, .05 + s * d - (.03 if s < 0 else 0), z), mat='Iron', c=.004, cuts=0) for s in (-1, 1)]
        with at((-1.02, .1, 0)):
            for x, y in ((-.12, -.36), (.12, -.36), (-.12, .4), (.12, .4)): bm((x, y, 0), (x, y, .62), .06, .06, 'WoodDark', cuts=0)
            for y in (-.36, .4): bm((-.17, y, .62), (.17, y, .62), .07, .06, 'WoodDark', cuts=0)
            bellows((0, -.4, .7), (0, 0, 0), .62, 1.3, .55, 'WoodRed')
        z = anvil((.86, -.28, 0), -4, 1.1); hammer((.9, -.26, z * 1.1 + .022), (90, 0, 60)); barrel((.92, .42, 0), .22, .52, open=True, fill='Works_Water'); tongs((.72, .28, .72), (-14, 0, 20), .5); mark('fire', (-.3, 0, 1.02)); mark('smoke', (-.3, .34, 3.05))

def mouth(r, p, mat='Brick', d=.3, t=.14, n=7, legs=.25, glow='Ember', turn=0):
    """An arched fire hole, seen from the front."""
    with at(p, (0, 0, turn)):
        archstones(r, t, d, (0, 0, legs), n, mat, key=1.1)
        for s in (-1, 1): blk((t, d, legs), (s * (r + t / 2), 0, legs / 2), mat=mat, c=.02)
        P = [(-r, 0), (r, 0)] + [(r * math.cos(a), legs + r * math.sin(a)) for a in [math.pi * i / 8 for i in range(9)]]; prism(P, .03, mat='Coal', p=(0, d * .3, 0)); mound(r * .85, d * .3, .12, (0, d * .02, .02), glow, 3, 10, .2)
        for i in range(5): rk(rnd(.06, .1), (rnd(-r, r) * .8, rnd(-.1, .05), .0), mat='Coal' if i % 2 else glow, tris=40)
def Kiln(v):
    if v == 1: # a beehive of bricks
        courses(1.0, .32, n=16, rows=2, t=.22, mat='StoneRough', c=.03); lat([(.96, .3), (.98, .7), (.93, 1.1), (.8, 1.5), (.58, 1.82), (.34, 2.02), (.26, 2.1)], 22, mat='Brick', wob=.012, ragged=.012, angle=60)
        lat([(.28, 2.05), (.27, 2.6), (.33, 2.66), (.33, 2.78), (.2, 2.78), (.2, 2.4)], 12, mat='Brick', wob=.015)
        for z, r in ((.75, .985), (1.32, .87)): hoop(r, .07, .016, (0, 0, z), 'IronRust', 22, R2=r - .02)
        mouth(.27, (0, -.98, .0), 'Brick', .4, .15, 7, .3); archstones(.17, .1, .2, (0, -.83, 1.35), 5, 'Brick', key=1.); prism([(-.17, -.12), (.17, -.12)] + [(.17 * math.cos(a), .17 * math.sin(a)) for a in [math.pi * i / 6 for i in range(7)]], .1, mat='Coal', p=(0, -.8, 1.35), turn=(-15, 0, 0))
        for x, y, r, h, m in ((.86, -.72, .13, .28, 'Terracotta'), (1.0, -.45, .1, .2, 'Clay'), (.72, -.92, .08, .14, 'Glaze@main')): pot((x, y, 0), r, h, m)
        for i in range(4): log((-1.0 + rnd(-.03, .03), -.95 + .13 * (i % 2 + (i // 2) * .5) , .06 + .11 * (i // 2)), (-.62, -.88 + .13 * (i % 2 + (i // 2) * .5), .06 + .11 * (i // 2)), .055, mat='BarkBirch', sides=7, n=1)
        mark('fire', (0, -.95, .25)); mark('smoke', (0, 0, 2.85))
    if v == 2: # square, of field stones, with a shelf of pots that dry
        core(1.8, 1.7, 1.5, (0, .15, 0), 'StoneRubble', 1.6, 1.5, rough=.04); quoins(1.74, 1.64, 1.45, (0, .15, 0), 'StoneRough', 5, .0, .4, .24, ((-1, -1), (1, -1))); core(1.62, 1.52, .14, (0, .15, 1.48), 'StoneCut', caps=(True, True)); lat([(.72, 1.6), (.68, 1.85), (.5, 2.15), (.3, 2.32), (.25, 2.4)], 16, (0, .15, 0), mat='Clay', wob=.03, ragged=.02); lat([(.24, 2.3), (.22, 2.72), (.28, 2.76), (.28, 2.92), (.16, 2.92), (.16, 2.6)], 10, (0, .15, 0), mat='Clay', wob=.03)
        mouth(.3, (-.25, -.72, 0), 'StoneRough', .4, .2, 7, .32); bx((.62, .3, .05), (.56, -.86, .78), mat='WoodOak', cuts=1); [bm((x, -.72, .5), (x, -.96, .76), .05, .05, 'WoodDark', cuts=0) for x in (.36, .78)]
        for x, r, h, m in ((.36, .08, .17, 'Clay'), (.55, .1, .22, 'Terracotta'), (.76, .075, .13, 'Clay')): pot((x, -.87, .805), r, h, m)
        for i in range(6): rk(rnd(.12, .2), (rnd(-1, 1), rnd(-1.02, -.95), 0), mat='StoneRough', tris=40)
        log((.55, -.95, .0), (.62, -.76, 1.7), .02, .016, 'WoodPale', 6, n=1); bx((.2, .02, .16), (.55, -.955, .06), mat='Iron', c=.004, cuts=0); mark('fire', (-.25, -.7, .3)); mark('smoke', (0, .15, 3.0))
    if v == 3: # clay in the shape of a bottle, cracked and mended, hung with ropes
        lat([(1.05, 0), (1.03, .16), (.92, .2), (.98, .6), (.95, 1.0), (.8, 1.4), (.56, 1.75), (.36, 2.05), (.27, 2.4), (.27, 2.75), (.32, 2.84), (.31, 2.95), (.2, 2.95), (.2, 2.5)], 20, mat='Clay', wob=.025, ragged=.02, angle=70)
        for z, r in ((1.0, .955), (1.42, .8)): ring(r, .022, (0, 0, z), mat='Rope', n=20, sides=5); ring(r - .01, .018, (0, 0, z + .04), mat='Rope', n=20, sides=5)
        mouth(.28, (0, -.98, 0), 'StoneRough', .42, .19, 7, .28)
        for a, z in ((-50, .7), (40, .9), (-20, 1.5), (115, 1.0), (200, .8), (160, 1.45)): r = {.7: .97, .9: .955, 1.5: .74, 1.0: .945, .8: .965, 1.45: .78}[z]; q = math.radians(a - 90); disc(.15, .03, (r * math.cos(q) * .985, r * math.sin(q) * .985, z), 'Mud', 9, (0, 90 - (25 if z > 1.3 else 0), a - 90), wob=.12)
        for i in range(9): a = math.radians(200 + i * 40 + rnd(-8, 8)); a = a if abs(math.degrees(a) % 360 - 270) > 28 else a + .7; rk((.3, .26, .22), (1.0 * math.cos(a), 1.0 * math.sin(a), 0), mat='StoneRough', tris=60, flat=.1)
        bx((.7, .36, .05), (-.78, -.86, .3), (0, 0, 18), 'WoodOld'); [rk((.2, .24, .28), (x, y, 0), (0, 0, 0), 'StoneRough', 40) for x, y in ((-1.02, -.93), (-.55, -.8))]
        for x, y, r, h in ((-1.0, -.92, .07, .14), (-.82, -.86, .09, .2), (-.6, -.8, .07, .12)): pot((x, y, .325), r, h, 'Terracotta')
        mark('fire', (0, -.95, .25)); mark('smoke', (0, 0, 3.0))
def Smelter(v):
    if v == 1: # a tall shaft of stone, with bellows and a stream of slag
        core(1.7, 1.5, .5, (-.1, .15, 0), 'StoneRubble', rough=.04); lat([(.7, .5), (.72, 1.0), (.62, 1.7), (.5, 2.3), (.5, 2.55), (.6, 2.6), (.6, 2.78), (.36, 2.78), (.34, 2.3)], 14, (-.1, .15, 0), mat='StoneRubble', wob=.02, ragged=.015, angle=50)
        for z, r in ((.72, .715), (1.4, .665), (2.12, .54)): hoop(r, .08, .02, (-.1, .15, z), 'Iron', 14, R2=r - .02)
        lat([(.34, 2.62), (0, 2.68)], 12, (-.1, .15, 0), mat='Ember'); mouth(.24, (-.1, -.62, 0), 'StoneCut', .5, .2, 7, .35)
        surf(lambda u, w: (-.1 + (u - .5) * (.3 + .3 * w) + .05 * math.sin(w * 5), -.66 - w * .38, .11 * (1 - w) ** .5 * (1 - (2 * u - 1) ** 2 * .8) - .01), 5, 4, 'Ember', flip=True)
        for i in range(8): rk(rnd(.09, .17), (-.1 + rnd(-.55, .55), -.92 + rnd(-.14, .1), 0), mat='Coal', tris=40)
        for x, y in ((.72, .55), (1.0, .55), (.72, -.15), (1.0, -.15)): bm((x, y, 0), (x, y, .72), .06, .06, 'WoodDark', cuts=0)
        bellows((.9, .2, .78), (0, 0, -75), .62, 1.1, .5); crate((.5, .42, .36), (.85, -.62, 0), (0, 0, 8)); [rk(rnd(.15, .24), (.85 + rnd(-.14, .14), -.62 + rnd(-.1, .1), .25 + rnd(0, .06)), mat='OreIron', tris=60) for _ in range(6)]
        mark('fire', (-.1, -.6, .25)); mark('smoke', (-.1, .15, 2.85))
    if v == 2: # a bloomery of clay beside a ramp of logs
        with at((-.35, 0, 0)):
            lat([(.62, 0), (.6, .3), (.52, .9), (.42, 1.5), (.36, 1.95), (.42, 2.02), (.42, 2.1), (.26, 2.1), (.25, 1.7)], 14, mat='Clay', wob=.05, ragged=.03, angle=70); lat([(.25, 1.98), (0, 2.03)], 12, mat='Ember'); mouth(.17, (0, -.6, 0), 'StoneRough', .3, .13, 5, .2)
            for z, r in ((.95, .515), (1.0, .507), (1.55, .417), (1.6, .41)): ring(r, .016, (0, 0, z), mat='Rope', n=14, sides=5)
            for i in range(11): a = i / 11 * math.tau; rk((.3, .24, .26), (.68 * math.cos(a), .68 * math.sin(a), 0), mat='StoneRough', tris=50, flat=.12) if abs(a - 4.71) > .5 else None
            for s in (-1, 1): rod([(s * .52, -.25, .32), (s * .75, -.4, .36)], .035, 7, 'Clay')
        for x in (.38, 1.02): bm((x, .72, 1.42), (x, -1.0, .04), .09, .1, 'WoodOld', cuts=2); bm((x, .62, 0), (x, .62, 1.36), .1, .1, 'WoodOld'); bm((x, .0, 0), (x, .0, .8), .09, .09, 'WoodOld', cuts=0)
        planks((.34, .72, 1.5), (.34, -1.0, .1), (1.06, -1.0, .1), (1.06, .72, 1.5), 9, 'WoodOld', .035, wild=1.2, cuts=0); bx((.95, .5, .05), (.45, .72, 1.5), mat='WoodOak'); basket((.62, .74, 1.525), .2, .26, fill=None); [rk(rnd(.1, .16), (.62 + rnd(-.09, .09), .74 + rnd(-.09, .09), 1.62), mat='OreIron', tris=40) for _ in range(6)]
        for i in range(7): rk(rnd(.1, .2), (rnd(-1.1, .15), rnd(-1.0, -.85), 0), mat='Coal' if i % 3 else 'OreIron', tris=40)
        mark('fire', (-.35, -.55, .2)); mark('smoke', (-.35, 0, 2.15))
    if v == 3: # brick, with a hanging crucible and molds
        core(1.35, 1.2, 1.0, (-.35, .3, 0), 'Brick', rough=.012, caps=(True, True)); rimstones(1.35, 1.2, 1.0, 'StoneDark', .11, .04, 3, .24, (-.35, .3)); core(1.0, .9, .75, (-.35, .34, 1.08), 'Brick', .6, .6, rough=.012); 
        core(.6, .6, .95, (-.35, .34, 1.82), 'Brick', .52, .52, rough=.01); rimstones(.52, .52, 2.76, 'StoneDark', .1, .05, 1, .17, (-.35, .34)); mouth(.26, (-.35, -.33, .1), 'Brick', .3, .15, 7, .3); prism([(-.2, 0), (.2, 0)] + [(.2 * math.cos(a), .12 + .2 * math.sin(a)) for a in [math.pi * i / 6 for i in range(7)]], .06, mat='Ember', p=(-.35, -.13, 1.16), turn=(-16, 0, 0)); archstones(.2, .1, .12, (-.35, -.13, 1.28), 5, 'StoneDark', key=1.)
        bm((.62, .35, 0), (.62, .35, 2.1), .12, .12, 'WoodDark'); bm((.62, .55, 1.98), (.62, -.85, 2.05), .1, .11, 'WoodDark'); bm((.62, .33, 1.45), (.62, -.2, 1.98), .08, .08, 'WoodDark', cuts=0); [bm((.62 + s * .35, .35, .03), (.62, .35, .45), .08, .08, 'WoodDark', cuts=0) for s in (-1, 1)]; chain((.62, -.62, 1.98), (.62, -.62, 1.15), .1, .01)
        rod([(.62 + .17 * math.cos(a), -.62, .86 + .28 * math.sin(a)) for a in [math.pi * i / 8 for i in range(9)]], .013, 5, 'Iron'); lat([(0, .58), (.1, .59), (.16, .7), (.175, .9), (.15, .9), (.13, .78)], 12, (.62, -.62, 0), mat='Iron'); lat([(.15, .85), (0, .86)], 12, (.62, -.62, 0), mat='Ember')
        bx((.75, .4, .16), (.62, -.68, .08), mat='StoneCut', c=.02, cuts=0)
        for i in range(3): bx((.14, .28, .03), (.4 + .22 * i, -.68, .165), mat=('Ember', 'Iron', 'Copper')[i], c=.008, cuts=0)
        for i in range(5): bx((.26, .1, .07), (-1.0 + .0 * i, -.62 + .12 * (i % 2) + (.06 if i > 3 else 0), .035 + .072 * (i // 2)), (0, 0, 4 * (i % 3)), 'Copper', c=.015, cuts=0)
        mark('fire', (-.35, -.3, .35)); mark('smoke', (-.35, .34, 2.9))
def flask(p, r, h, mat='Glass@main'): lat([(0, 0), (r * .7, 0), (r, h * .25), (r * .9, h * .45), (r * .28, h * .7), (r * .25, h * .92), (r * .38, h), (r * .2, h * .99), (0, h * .97)], 10, p, mat=mat)
def pipe(p, q, blob=.06, mat='Ember'): p, q = Vector(p), Vector(q); rod([p, q], .012, 6, 'Iron'); rod([p, p + (q - p) * .22], .02, 6, 'WoodDark'); ball(blob, q, mat, 8, 1.1) if blob else None
def Glassworks(v):
    if v == 1: # round, with three working holes
        courses(1.0, .5, n=16, rows=2, t=.3, mat='StoneCut'); lat([(1.02, .48), (1.04, .52), (1.02, .6), (.9, .62), (.9, 1.05), (.84, 1.4), (.66, 1.72), (.4, 1.92), (.26, 2.0), (.24, 2.55), (.3, 2.6), (.3, 2.75), (.17, 2.75), (.17, 2.4)], 20, mat='Brick', wob=.01, angle=45)
        for a in (-52, 0, 52): q = math.radians(a - 90); mouth(.15, (.88 * math.cos(q), .88 * math.sin(q), .84), 'StoneDark', .16, .09, 5, .1, turn=a)
        mouth(.2, (0, -.98, 0), 'StoneCut', .25, .12, 5, .18); pipe((-.45, -1.35, .95), (-.7, -.85, .98), .0); pipe((.12, -1.55, .72), (.02, -.98, .98), .085)
        bx((.95, .32, .05), (.95, -.62, .5), (0, 0, 52), 'WoodOak'); [bm((.95 + x * .62, -.62 + x * .79, 0), (.95 + x * .62, -.62 + x * .79, .48), .06, .2, 'WoodDark', cuts=0) for x in (-.4, .4)]
        for t, r, h, m in ((-.36, .08, .24, 'Glass@main'), (-.12, .06, .17, 'Glass@accent'), (.12, .09, .28, 'Glass@glow'), (.34, .065, .2, 'Glass@main')): flask((.95 + t * .62, -.62 + t * .79, .525), r, h, m)
        bucket((-.98, -.5, 0), .14, .26, fill='Works_Water'); mark('fire', (0, -.95, .2)); mark('smoke', (0, 0, 2.82))
    if v == 2: # square, of bricks, with an annealing oven beside it
        core(1.25, 1.2, 1.25, (-.35, .2, 0), 'Brick', rough=.012, caps=(False, True)); quoins(1.25, 1.2, 1.25, (-.35, .2, 0), 'StoneCut', 5, .015)
        with at((-.35, .2, 0)): rimstones(1.25, 1.2, 1.25, 'StoneCut', .1, .04, 3, .3); lat([(.5, 1.33), (.47, 1.6), (.32, 1.85), (.22, 1.92), (.2, 2.6), (.27, 2.64), (.27, 2.8), (.15, 2.8), (.15, 2.5)], 14, mat='Copper', angle=40); hoop(.485, .05, .012, (0, 0, 1.5), 'Brass', 14, R2=.475)
        mouth(.22, (-.35, -.42, .62), 'StoneDark', .2, .12, 7, .14); mouth(.2, (-.35, -.44, 0), 'StoneCut', .22, .12, 5, .2); core(.8, .95, .8, (.66, .28, 0), 'Brick', rough=.01); archstones(.4, .1, .98, (.66, .28, .8), 7, 'Brick', key=1.); prism([(.4 * math.cos(a), .4 * math.sin(a)) for a in [math.pi * i / 10 for i in range(11)]], .94, mat='Brick', p=(.66, .28, .8)); prism([(-.22, 0), (.22, 0)] + [(.22 * math.cos(a), .12 + .22 * math.sin(a)) for a in [math.pi * i / 6 for i in range(7)]], .05, mat='Iron', p=(.66, -.21, .5)); [bx((.4, .02, .04), (.66, -.245, z), mat='IronRust', c=0, cuts=0) for z in (.56, .74)]; ring(.04, .008, (.66, -.26, .64), (90, 0, 0), n=8, sides=4)
        pipe((-.05, -1.1, .7), (-.3, -.5, .85), .09); [pipe((-.98, -.62 + .08 * i, .02), (-1.02, -.35 + .06 * i, 1.4), 0) for i in range(3)]; bx((.7, .3, .05), (.62, -.68, .42), mat='WoodOak', cuts=1); [bx((.05, .26, .4), (.62 + x, -.68, .2), mat='WoodDark', cuts=0) for x in (-.28, .28)]
        for x, r, h, m in ((.38, .09, .3, 'Glass@main'), (.6, .07, .16, 'Glass@glow'), (.84, .08, .24, 'Glass@accent')): flask((x, -.68, .445), r, h, m)
        mark('fire', (-.35, -.42, .2)); mark('smoke', (-.35, .2, 2.88))
    if v == 3: # low and wide, of clay and field stones, with a rack of vessels
        for i in range(15): a = i / 15 * math.tau; rk((.36, .32, .4), (.88 * math.cos(a), .15 + .82 * math.sin(a), 0), mat='StoneRough', tris=60, flat=.1) if abs(a - 4.71) > .3 else None
        lat([(.9, .2), (.94, .5), (.9, .9), (.76, 1.3), (.5, 1.6), (.3, 1.72), (.26, 2.2), (.32, 2.24), (.32, 2.36), (.18, 2.36), (.18, 2.0)], 18, (0, .15, 0), mat='Clay', wob=.03, ragged=.02, angle=70); mouth(.24, (0, -.72, .55), 'Terracotta', .24, .12, 7, .16); mouth(.2, (0, -.76, 0), 'StoneRough', .3, .15, 5, .2)
        for x in (.55, 1.12): bm((x, -.82, 0), (x, -.82, 1.5), .06, .3, 'WoodDark', cuts=1)
        for i, z in enumerate((.35, .8, 1.25)):
            bx((.66, .3, .035), (.835, -.82, z), mat='WoodOak', cuts=0)
            for k in range(3): flask((.65 + .18 * k, -.82 + rnd(-.04, .04), z + .02), rnd(.05, .075), rnd(.16, .3), ('Glass@main', 'Glass@accent', 'Glass@glow')[(i + k) % 3])
        pipe((-.5, -1.25, .6), (-.12, -.8, .8), .08); bx((.5, .4, .06), (-.8, -.8, .55), (0, 0, 10), 'StoneDark', cuts=0); log((-.8, -.8, 0), (-.8, -.8, .52), .17, .16, 'BarkOak', 10, n=1); ball(.09, (-.8, -.8, .64), 'Ember', 8, .8); mark('fire', (0, -.72, .75)); mark('smoke', (0, .15, 2.4))
def cloth(w, h, p, mat, folds=.02, n=8, thick=.012, turn=(0, 0, 0), sag=0, ragged=0., bottom=0.):
    """A cloth that hangs down from p, in front of y = 0."""
    s = rnd(0, 9)
    with at(p, turn): surf(lambda u, v: ((u - .5) * w * (1 - bottom * v), folds * math.sin(u * n + s + v * 1.3) * (.35 + v * .65), -h * v - sag * 4 * u * (1 - u) * (1 - v) + (rnd(-ragged, ragged) if v == 1 else 0)), max(4, round(w * n)), max(3, round(h * 5)), mat, thick)
def yarnball(p, r, m): ball(r, p, m, 8); [ring(r * 1.01, r * .09, p, (rnd(0, 180), rnd(0, 180), 0), m, 10, 4) for _ in range(3)]
def Loom(v):
    if v == 1: # upright, with a finished piece on the roller
        for x in (-.82, .82): bm((x, .1, 0), (x * .98, .1, 1.88), .12, .13, 'WoodOak', cuts=2, wear=.007); bx((.13, .95, .12), (x, 0, .06), mat='WoodDark', c=.02); bm((x, -.34, .1), (x, .06, .62), .07, .08, 'WoodDark', cuts=0)
        bx((1.9, .15, .13), (0, .1, 1.82), mat='WoodDark', c=.02, cuts=2); rod([(-.93, .02, 1.6), (.93, .02, 1.6)], .055, 10, 'WoodPale'); rod([(-.93, .02, .42), (.93, .02, .42)], .06, 10, 'WoodPale'); rod([(-.68, .02, .42), (.68, .02, .42)], .1, 12, 'Wool@main')
        cloth(1.36, .62, (0, -.06, 1.05), 'Wool@main', .004, 6, .02); [bx((1.362, .014, .05), (0, -.086, z), mat='Wool@accent' if i % 2 else 'Wool@light', c=0, cuts=0) for i, z in enumerate((.55, .66, .77, .88))]
        for i in range(34): x = -.66 + 1.32 * i / 33; bm((x, -.045, 1.03), (x, -.03, 1.6), .008, .008, 'Linen', c=0, cuts=0, wear=0)
        rod([(-.8, -.05, 1.3), (.8, -.05, 1.3)], .022, 7, 'WoodDark'); rod([(-.8, -.03, 1.42), (.8, -.03, 1.42)], .018, 7, 'WoodDark'); bx((.26, .05, .035), (.3, -.1, 1.1), (0, 8, 0), 'WoodPale', c=.012); basket((.5, -.36, 0), .19, .2); [yarnball((.5 + a, -.36 + b, .2 + c), .075, m) for a, b, c, m in ((-.07, .03, 0, 'Wool@main'), (.08, .02, .01, 'Wool@accent'), (0, -.07, .02, 'Wool@light'))]
        for x in (-.93, .93): disc(.11, .03, (x + (.015 if x > 0 else -.015), .02, .42), 'WoodDark', 8, (0, 90, 0))
    if v == 2: # one to sit at, with treadles
        for x in (-.8, .8):
            for y, h in ((-.42, .82), (.42, 1.15)): bm((x, y, 0), (x, y, h), .1, .1, 'WoodOak')
            bm((x, 0, 0), (x, 0, 1.75), .1, .1, 'WoodOak'); bm((x, -.48, .74), (x, .48, .82), .07, .1, 'WoodDark'); bm((x, -.48, .22), (x, .48, .22), .06, .09, 'WoodDark')
        bx((1.8, .13, .11), (0, 0, 1.78), mat='WoodDark', cuts=2, c=.018); bx((1.75, .09, .1), (0, .42, 1.1), mat='WoodDark'); rod([(-.9, -.42, .8), (.9, -.42, .8)], .06, 10, 'WoodPale'); rod([(-.9, .42, .92), (.9, .42, .92)], .07, 10, 'WoodPale'); rod([(-.62, .42, .92), (.62, .42, .92)], .105, 12, 'Linen'); rod([(-.62, -.3, .5), (.62, -.3, .5)], .09, 12, 'Wool@main'); rod([(-.88, -.3, .5), (.88, -.3, .5)], .04, 8, 'WoodPale')
        surf(lambda u, w: (-.6 + 1.2 * u, -.485 + .5 * w, .8 + .04 * min(1, w * 8) + .015 * w), 6, 5, 'Wool@main', .015); [bx((1.202, .03, .012), (0, y, .853), mat='Wool@accent', c=0, cuts=0) for y in (-.36, -.24, -.12)]
        for i in range(24): x = -.58 + 1.16 * i / 23; bm((x, 0.0, .86), (x, .4, 1.02), .008, .008, 'Linen', c=0, cuts=0, wear=0)
        for y in (.06, .18): bx((1.4, .025, .035), (0, y, 1.12), mat='WoodPale', c=.004, cuts=0); bx((1.4, .025, .035), (0, y, .74), mat='WoodPale', c=.004, cuts=0); [bm((-.6 + .15 * i, y, .75), (-.6 + .15 * i, y, 1.12), .006, .006, 'Rope', c=0, cuts=0) for i in range(9)]; [rope([(s * .5, y, 1.14), (s * .45, 0, 1.75)], .01, sides=4) for s in (-1, 1)]
        bm((-.66, -.06, .66), (-.62, 0, 1.76), .05, .035, 'WoodOak', cuts=0); bm((.66, -.06, .66), (.62, 0, 1.76), .05, .035, 'WoodOak', cuts=0); bx((1.42, .05, .09), (0, -.07, .97), mat='WoodRed'); bx((1.42, .05, .06), (0, -.07, .78), mat='WoodRed')
        for i in range(4): bm((-.3 + .2 * i, -.4, .08 + .05 * (i % 2)), (-.3 + .2 * i, .38, .1), .08, .03, 'WoodPale', cuts=0)
        yarnball((.72, -.42, .93), .07, 'Wool@accent')
    if v == 3: # leaning on the wall, the threads held down by weights of clay
        for x in (-.76, .76): log((x, -.28, 0), (x * 1.02, .32, 1.9), .06, .05, 'BarkBirch', 8, .02); bm((x, -.2, .28), (x, .42, .28), .05, .05, 'WoodOld', cuts=0); bm((x, .4, 0), (x, .36, 1.5), .06, .06, 'WoodOld', cuts=0); rod([(x, .2, 1.62), (x * 1.0, .04, 1.72), (x, .06, 1.8)], .03, 6, 'WoodOld')
        rod([(-.95, .16, 1.74), (.95, .16, 1.74)], .05, 9, 'WoodPale'); T_ = lambda z: -.28 + .6 * z / 1.9 - .08
        surf(lambda u, w: (-.6 + 1.2 * u, T_(1.7 - .75 * w) + .006 * math.sin(u * 9), 1.72 - .75 * w - .03 * math.sin(math.pi * u) * w), 8, 5, 'Wool@main', .02, flip=True); [surf(lambda u, w, k=k: (-.602 + 1.204 * u, T_(k - .05 * w) - .012 + .006 * math.sin(u * 9), k - .05 * w - .03 * math.sin(math.pi * u) * (1.72 - k) / .75), 8, 1, 'Wool@' + m, flip=True) for k, m in ((1.55, 'accent'), (1.4, 'light'), (1.33, 'accent'), (1.12, 'light'))]
        for i in range(26): x = -.58 + 1.16 * i / 25; bm((x, T_(.96), .97), (x, T_(.9) - .06 * (i % 2), .3 + .04 * (i % 2)), .008, .008, 'Linen', c=0, cuts=0, wear=0)
        for i in range(13): x = -.57 + 1.14 * i / 12; lat([(0, 0), (.045, .02), (.055, .06), (.035, .11), (0, .12)], 8, (x, -.05 - .1 * (i % 2), .2 + rnd(-.02, .02)), mat='Terracotta')
        for z in (.72, .56): rod([(-.9, T_(z) - .05, z), (.9, T_(z) - .05, z)], .024, 7, 'WoodPale')
        basket((.45, -.36, 0), .17, .18, fill='Wool@light'); yarnball((.18, -.38, .07), .07, 'Wool@main')
def hide(w, h, p, turn=(0, 0, 0), mat='LeatherPale', hair=None, thick=.012, stretch=True):
    """The skin of an animal, flat in the plane of x and z around p."""
    A = [(0, .5), (.16, .47), (.2, .38), (.42, .46), (.5, .36), (.36, .25), (.33, 0), (.37, -.2), (.5, -.32), (.42, -.45), (.24, -.36), (.1, -.42), (0, -.5)]; A = A + [(-x, z) for x, z in A[-2:0:-1]]; A = [(x * w * rnd(.94, 1.05), z * h * rnd(.96, 1.04)) for x, z in A][::-1]
    with at(p, turn): prism(A, thick, mat=mat, side='LeatherPale'); hair and prism([(x * .97, z * .97) for x, z in A], .008, mat=hair, p=(0, thick * .8, 0))
    return A
def vat(p, r, h, fill, stones=False):
    if stones: courses(r, h, n=11, rows=max(2, round(h / .22)), t=.16, mat='StoneCut', p=p); lat([(r - .12, h * .8), (0, h * .82)], 12, p, mat=fill)
    else: lat([(0, .04), (r * .9, .04), (r * .92, 0), (r, h), (r * .92, h), (r * .87, h * .6)], 16, p, mat='WoodOld', angle=30); [hoop(r * (.92 + .08 * z), .06, .01, (p[0], p[1], p[2] + h * z), 'IronRust', 16, R2=r * (.925 + .08 * z)) for z in (.18, .72)]; lat([(r * .9, h * .78), (0, h * .8)], 14, p, mat=fill)
def Tannery(v):
    def frame(x0, x1, y, h, mat='BarkBirch'):
        for x in (x0, x1): log((x, y, 0), (x + rnd(-.03, .03), y + .1, h), .05, .04, mat, 7, .02)
        for z in (.22, h - .12): log((x0 - .1, y + .1 * z / h, z), (x1 + .1, y + .1 * z / h, z + rnd(-.02, .02)), .038, .034, mat, 7)
        return (x0 + x1) / 2
    def lace(A, p, x0, x1, z0, z1, y):
        for x, z in A[::2]: # to the nearest side of the frame
            X, Z = p[0] + x, p[2] + z; d = [(X - x0, (x0, Z)), (x1 - X, (x1, Z)), (Z - z0, (X, z0)), (z1 - Z, (X, z1))]; q = min(d)[1]; rod([(X, p[1], Z), (q[0], y + .1 * q[1] / z1, q[1])], .006, 4, 'Rope')
    if v == 1:
        frame(-.95, .35, .25, 1.85); A = hide(1.1, 1.4, (-.3, .31, 1.0), (-3.5, 0, 0), 'LeatherPale@coat'); lace(A, (-.3, .3, 1.0), -.95, .35, .22, 1.73, .25); vat((.72, -.1, 0), .42, .62, 'Mud')
        log((.45, -.52, .02), (.95, .3, 1.15), .022, .018, 'WoodPale', 6, n=1); bx((.9, .36, .06), (-.55, -.45, .5), (0, 0, 4), 'WoodOak'); [bm((-.55 + s * .36, -.45 + t * .1, 0), (-.55 + s * .3, -.45 + t * .06, .48), .05, .05, 'WoodDark', cuts=0) for s in (-1, 1) for t in (-1, 1)]; [hide(.7, .32, (-.55 + rnd(-.03, .03), -.45, .54 + .025 * i), (90, 0, rnd(-6, 6)), m, thick=.018) for i, m in enumerate(('Leather', 'LeatherDark', 'LeatherPale@coat'))]; bx((.3, .03, .05), (-.25, -.5, .62), (0, 0, 40), 'Iron', c=.006, cuts=0); bucket((.2, -.62, 0), .13, .25, fill='Mud')
    if v == 2:
        vat((-.6, .05, 0), .5, .5, 'Mud', True); vat((.55, .15, 0), .46, .44, 'Works_Water', True)
        for x in (-1.05, 1.02): log((x, .55, 0), (x, .5, 1.8), .055, .045, 'BarkOak', 8, .02)
        log((-1.2, .52, 1.72), (1.17, .52, 1.76), .05, .04, 'BarkOak', 8)
        for x, m, h in ((-.68, 'Leather', .95), (0, 'FurBrown', .85), (.62, 'LeatherPale@coat', 1.0)):
            f = lambda u, w, x=x, h=h: (x + (u - .5) * (.5 + .12 * math.sin(w * 6.28)) + .02 * math.sin(w * 9 + x), .52 - .07 * math.cos(math.pi * w) - .02 * math.sin(u * 7), 1.79 - abs(w - .5) * 2 * h * (1 - .12 * math.cos(u * 6.28)) - .05 * (abs(w - .5) > .1)); surf(f, 6, 10, m, .014, back='LeatherPale@coat')
        log((-.05, -.95, .12), (.1, .2, .85), .12, .11, 'WoodPale', 10, n=2); bm((-.1, .12, 0), (.0, .05, .7), .06, .06, 'WoodDark', cuts=0); bm((.3, .12, 0), (.12, .05, .7), .06, .06, 'WoodDark', cuts=0); rod([(-.35, -.5, .53), (.0, -.48, .51), (.3, -.45, .53)], .014, 6, 'Iron'); [rod([(a, -.5, .53), (b, -.5, .53)], .022, 6, 'WoodDark') for a, b in ((-.5, -.33), (.28, .45))]
    if v == 3:
        for y, x0 in ((.45, -1.05), (-.35, -.9)):
            x1 = x0 + 1.05; frame(x0, x1, y, 1.7, 'BarkPine'); m = 'FurBrown' if y > 0 else 'LeatherPale@coat'; A = hide(.88, 1.2, ((x0 + x1) / 2, y + .055, .92), (-3.4, 0, 0), m); lace(A, ((x0 + x1) / 2, y + .05, .92), x0, x1, .22, 1.58, y)
        vat((.62, .35, 0), .45, .72, 'Mud'); barrel((.75, -.45, 0), .26, .62, open=True, fill='Soil'); log((.4, .1, .3), (.95, .55, 1.5), .024, .02, 'WoodPale', 6, n=1)
        with at((.28, -.72, 0)): mound(.3, .22, .16, mat='BarkOak', rings=3, sides=10, rough=.3); [bx((.16, .05, .015), (rnd(-.2, .2), rnd(-.15, .15), .1), (rnd(-30, 30), rnd(-30, 30), rnd(0, 180)), 'BarkOak', c=0, cuts=0) for _ in range(9)]
def plane(p, turn=0):
    with at(p, (0, 0, turn)): bx((.3, .075, .07), (0, 0, .035), mat='WoodRed', c=.008, cuts=0); bx((.03, .05, .13), (.01, 0, .09), (0, 32, 0), 'Steel', c=.003, cuts=0); rod([(-.09, 0, .06), (-.12, 0, .12), (-.09, 0, .14)], .014, 6, 'WoodDark'); ball(.022, (.11, 0, .085), 'WoodDark', 6)
def saw(p, turn=(0, 0, 0), L=.55):
    with at(p, turn): n = 14; prism([(0, .0)] + [(L * (i + (.5 if k else 0)) / n, -.004 if not k else -.018) for i in range(n) for k in (0, 1)] + [(L, 0), (L, .05), (0, .12)], .006, mat='Steel', angle=20); prism([(-.13, .0), (-.02, -.02), (.02, .0), (.02, .12), (-.05, .14), (-.12, .11)], .028, mat='WoodRed', c=.006)
def frame_saw(p, turn=(0, 0, 0), L=.7, h=.4):
    with at(p, turn): [bm((s * L / 2, 0, 0), (s * L / 2 * .97, 0, h), .035, .03, 'WoodPale', cuts=0) for s in (-1, 1)]; bm((-L / 2, 0, h * .5), (L / 2, 0, h * .5), .03, .03, 'WoodPale', cuts=0); bx((L, .004, .04), (0, 0, .03), mat='Steel', c=0, cuts=0, wear=0); rod([(-L / 2, 0, h * .95), (L / 2, 0, h * .95)], .008, 4, 'Rope')
def shavings(n, w, d, z=0, p=(0, 0)): # curls of wood
    for _ in range(n): x, y, r, a = p[0] + rnd(-w, w) / 2, p[1] + rnd(-d, d) / 2, rnd(.012, .025), rnd(0, 6); surf(lambda u, v: (x + math.cos(a) * r * math.cos(v * 7) - math.sin(a) * .03 * u, y + math.sin(a) * r * math.cos(v * 7) + math.cos(a) * .03 * u, z + r + r * math.sin(v * 7)), 1, 5, 'WoodPale', .002)
def Workbench(v):
    top = .87
    def vise(x, y=-.45, side=0):
        with at((x, y, 0), (0, 0, side)): bx((.46, .07, .24), (0, -.07, top - .1), mat='WoodDark', c=.014); rod([(0, .1, top - .13), (0, -.22, top - .13)], .024, 8, 'Iron'); rod([(-.14, -.2, top - .19), (.12, -.2, top - .06)], .012, 6, 'WoodPale'); [rod([(s * .17, .05, top - .13), (s * .17, -.12, top - .13)], .014, 6, 'Iron') for s in (-1, 1)]
    if v == 1:
        for i, w in enumerate((.3, .29, .27)): bx((2.2 + rnd(-.03, .03), w, .11), (0, -.29 + .29 * i, top - .055), mat='WoodOak', c=.012, cuts=3, wear=.006)
        for x in (-.88, .88):
            for y in (-.34, .34): bm((x, y, 0), (x * .98, y * .95, top - .1), .13, .11, 'WoodDark')
            bm((x, -.4, .18), (x, .4, .18), .08, .09, 'WoodDark'); bm((x, -.4, top - .16), (x, .4, top - .16), .08, .09, 'WoodDark')
        bx((1.7, .5, .04), (0, 0, .24), mat='WoodOld'); vise(-.78); plane((.1, -.1, top), 20); hammer((.62, -.25, top + .022), (90, 0, 60)); saw((-.4, .22, top + .02), (80, 0, 10)); bx((1.2, .16, .03), (.35, .3, top + .015), (0, 0, 3), 'WoodPale', cuts=2); [log((x, .1, .26 + .08), (x + .1, -.16, .26 + .08), .07, .07, 'BarkPine', 8, n=1) for x in (-.5, -.33)]; crate((.5, .34, .2), (.35, 0, .26)); shavings(8, .8, .4, top, (.1, -.2)); shavings(9, 1.6, .5, 0, (-.1, -.55))
    if v == 2: # with a board of tools behind it
        bx((2.2, .82, .09), (0, -.04, top - .045), mat='WoodRed', c=.014, cuts=3, wear=.006)
        for x in (-.62, .62):
            core(.82, .68, .62, (x, 0, .14), 'WoodDark', rough=.004); [bx((.7, .03, .16), (x, -.352, .27 + .19 * i), mat='WoodRed', c=.01, cuts=0) for i in range(3)]; [ring(.032, .007, (x, -.39, .26 + .19 * i), (75, 0, 0), 'Brass', 8, 4) for i in range(3)]; [bx((.1, .1, .15), (x + a * .34, b * .27, .075), mat='WoodDark', cuts=0) for a in (-1, 1) for b in (-1, 1)]
        for x in (-1.0, 1.0): bm((x, .4, 0), (x, .4, 1.62), .09, .07, 'WoodDark')
        for i in range(3): bx((2.04, .03, .185), (0, .38, 1.1 + .195 * i), mat='WoodOak', cuts=2, c=.005)
        frame_saw((-.55, .33, 1.18), L=.62, h=.36); saw((.05, .33, 1.4), L=.42); [rod([(x, .32, 1.48), (x, .31, 1.34)], .014, 6, 'WoodPale') or bx((.018, .008, .16), (x, .31, 1.27), mat='Steel', c=0, cuts=0) for x in (.62, .7, .78, .86)]; hammer((.14, .33, 1.14), (0, 90, 0), .3); vise(.7, -.45); plane((-.5, -.12, top), 170); pot((.95, .12, top), .06, .13, 'Clay'); bx((.3, .22, .02), (.2, -.1, top + .01), (0, 0, 12), 'Parchment', c=0, cuts=0); shavings(9, .9, .3, top, (-.4, -.25)); shavings(6, 1.4, .3, 0, (0, -.55))
    if v == 3: # rough: half a trunk on legs
        L = 1.08; n = 7; prof = [(.38 * math.cos(a), top + .30 * math.sin(a) * .62) for a in [math.pi + math.pi * i / 8 for i in range(9)]]; loft([[(-L + 2 * L * j / 5, y * (1 + .05 * math.sin(j * 2)), z - (.02 if j in (2, 3) else 0) * (z < top)) for y, z in prof] for j in range(6)], 'BarkOak', cap='WoodEnd', angle=50); bx((2 * L + .01, .74, .02), (0, 0, top), mat='WoodPale', c=.006, cuts=3, wear=.008)
        for x in (-.8, .8): [log((x * 1.05, s * .42, 0), (x * .95, s * .2, top - .1), .06, .055, 'BarkOak', 8, .015) for s in (-1, 1)]
        bm((-.8, 0, .3), (.8, 0, .3), .07, .07, 'WoodOld', cuts=1); [bm((x, -.34, .3), (x, .34, .3), .06, .06, 'WoodOld', cuts=0) for x in (-.82, .82)]
        vise(-.72, -.4); bx((.5, .2, .16), (.5, .05, top + .09), (0, 0, 12), 'WoodPale', c=.012); saw((.3, .1, top + .185), (84, 0, 8), .55); hammer((-.2, -.15, top + .022), (90, 0, 110)); [bx((.026, .008, .2), (-.42 + .06 * i, .2, top + .016), (88, 0, 5 * i), 'Steel', c=0, cuts=0) or rod([(-.42 + .06 * i, .1, top + .02), (-.42 + .06 * i, -.02, top + .02)], .014, 6, 'WoodRed') for i in range(4)]; shavings(8, .8, .3, top, (.2, -.2)); shavings(10, 1.6, .7, 0, (.2, -.4)); basket((.45, .0, 0), .2, .2, fill='WoodPale')
    if v == 4: # for bigger work: an iron vise, a grindstone at the end
        for i, w in enumerate((.2, .23, .2, .19)): bx((2.0 + rnd(-.04, .04), w - .006, .08), (-.1, -.31 + .21 * i, top - .04), mat='WoodOld', c=.008, cuts=3, wear=.007)
        for x in (-.95, .72): [bm((x, .4 * s, 0), (x, .22 * s, top - .08), .1, .09, 'WoodOak') for s in (-1, 1)]; bm((x, -.4, top - .12), (x, .4, top - .12), .09, .08, 'WoodOak'); bm((x, -.32, .32), (x, .32, .32), .07, .08, 'WoodOak', cuts=0)
        bm((-.95, 0, .32), (.72, 0, .32), .08, .07, 'WoodOak')
        with at((-.72, -.3, top)): bx((.16, .16, .03), (0, 0, .015), mat='Iron', c=.006, cuts=0); bx((.1, .12, .14), (0, .03, .1), mat='Iron', c=.012, cuts=0); bx((.22, .05, .05), (0, .02, .18), mat='Steel', c=.006, cuts=0, end='Steel'); bx((.2, .045, .16), (0, -.05, .13), mat='Iron', c=.01, cuts=0); rod([(0, 0, .11), (0, -.18, .11)], .016, 7, 'Steel'); rod([(-.1, -.17, .06), (.1, -.17, .16)], .008, 5, 'Steel')
        with at((.93, 0, 0)): [bm((.0, s * .1 + 0, .5), (.0, s * .1, 1.05), .05, .035, 'WoodDark', cuts=0) for s in (-1, 1)]; lat([(0, -.045), (.27, -.045), (.28, -.03), (.28, .03), (.27, .045), (0, .045)], 18, (0, 0, .98), (90, 0, 0), 'StoneRough'); rod([(0, .16, .98), (0, -.2, .98), (0, -.2, .84), (0, -.32, .84)], .014, 6, 'Iron'); bx((.32, .22, .16), (0, 0, .62), mat='WoodDark', cuts=0)
        frame_saw((-.1, .28, top), (6, 0, 0), .8, .42); bx((.14, .14, .5), (.1, -.1, top + .07), (0, 90, 15), 'WoodRed', along='z', c=.012); plane((.52, -.24, top), 80); crate((.46, .4, .22), (-.35, .0, .37)); hammer((-.3, -.28, top + .022), (90, 0, -20)); shavings(8, 1.2, .4, top, (.0, -.1)); shavings(8, 1.6, .5, 0, (0, -.5))
def Sawmill(v):
    def disk(p, r=.5, t=.012, n=28): # the saw: it turns around x
        with part('blade', p), at(p, (0, 0, 90)): prism([(q * math.cos(a), q * math.sin(a)) for i in range(n) for q, a in ((r * .93, math.tau * i / n), (r, math.tau * (i + .15) / n))], t, mat='Steel', angle=20); [lat([(0, -.03), (.09, -.03), (.09, .03), (0, .03)], 12, turn=(90, 0, 0), mat='Iron', angle=30)]; [nailh((.06 * math.cos(a), s * .03, .06 * math.sin(a)), (0, s, 0), .014) for a in (0, 1.57, 3.14, 4.71) for s in (-1, 1)]
    if v == 1:
        for y in (-.42, .42): bx((2.7, .13, .14), (0, y, .82), mat='WoodDark', c=.016, cuts=3, wear=.007)
        for x in (-1.15, 0, 1.15):
            for y in (-.42, .42): bm((x, y, 0), (x, y, .76), .12, .12, 'WoodDark')
            bm((x, -.42, .3), (x, .42, .3), .08, .09, 'WoodDark')
        for x in (-1.0, -.6, .65, 1.05): rod([(x, -.36, .87), (x, .36, .87)], .04, 8, 'WoodPale')
        blade((0, .1, .95), .5)
        log((-1.35, -.13, 1.04), (.05, -.13, 1.04), .15, .15, 'BarkPine', 10, n=2); planks((.2, -.28, .93), (1.4, -.28, .93), (1.4, .0, .93), (.2, .0, .93), 2, 'WoodPale', .04)
        rod([(0, -.62, .95), (0, .62, .95)], .03, 8, 'Iron'); wheel(.3, .06, 6, p=(0, .54, .95), turn=(0, 0, 90)); heap(0, -.2, .45, .3, .16)
    if v == 2: # an upright saw in a frame, driven by a crank
        for y in (-.45, .45): bx((2.75, .14, .16), (0, y, .7), mat='WoodOak', c=.018, cuts=3, wear=.008)
        for x in (-1.2, 1.2):
            for y in (-.45, .45): bm((x, y, 0), (x, y, .64), .13, .13, 'WoodOak')
            bm((x, -.5, .4), (x, .5, .4), .09, .1, 'WoodOak')
        for y in (-.42, .42): bm((0, y, 0), (0, y, 1.66), .14, .11, 'WoodDark', cuts=2); [bm((s * .5, y, .76), (s * .06, y, 1.25), .06, .07, 'WoodDark', cuts=0) for s in (-1, 1)]
        bx((.16, 1.05, .14), (0, 0, 1.62), mat='WoodDark')
        with part('blade', (0, 0, 1.05)):
            for z in (.62, 1.44): bx((.07, .72, .08), (0, 0, z), mat='WoodPale', cuts=1)
            for y in (-.33, .33): bm((0, y, .6), (0, y, 1.46), .05, .05, 'WoodPale', cuts=0)
            for y in (-.12, .1): n = 16; prism([(z, w) for z, w in [(.02, 0)] + [(.02 + .76 * (i + .5 * k) / n, -.0 - .03 * k) for i in range(n) for k in (0, 1)] + [(.78, 0), (.78, .11), (.02, .11)]], .006, Matrix.Translation((0, y, .65)) @ Matrix(((0, 0, 1, 0), (0, 1, 0, 0), (1, 0, 0, 0), (0, 0, 0, 1))), 'Steel', angle=20)
        for x in (-.95, -.45, .5, .95): rod([(x, -.38, .8), (x, .38, .8)], .035, 8, 'WoodPale')
        log((-1.4, 0, .99), (-.02, 0, .99), .17, .16, 'BarkOak', 11, n=2); [bx((1.3, .1, .2), (.72, -.13 + .115 * i, .94), mat='WoodPale', c=.008) for i in range(3)]; gear(14, .3, .07, 'Iron', style=1, p=(.0, .56, .42), turn=(0, 0, 0)); bm((0, .53, .5), (0, .46, .62), .04, .03, 'Iron', cuts=0); heap(0, 0, .5, .32, .18)
    if v == 3: # a disk under a hood, belt and pulley, planks beside it
        for i in range(3): bx((2.75 + rnd(-.05, .05), .26, .06), (0, -.32 + .275 * i, .8), mat='WoodOld', c=.008, cuts=3, wear=.008)
        for x in (-1.1, 1.1): [bm((x + .12 * s, -.02 + .46 * t, 0), (x, -.02 + .3 * t, .78), .1, .1, 'WoodOld', cuts=1) for s in (1,) for t in (-1, 1)]; bm((x, -.42, .68), (x, .38, .68), .09, .1, 'WoodOld', cuts=0)
        blade((.1, .1, .86), .48); 
        for x, z in ((-.3, .85), (.5, .85)): bm((x, .22, .8), (x, .22, 1.35), .05, .05, 'Iron', cuts=0)
        surf(lambda u, w: (.1 + .55 * math.cos(math.radians(150 - 120 * u)), .02 + .16 * w, .86 + .55 * math.sin(math.radians(150 - 120 * u))), 8, 1, 'IronRust', .012); bm((.1, .2, 1.39), (.1, .5, 1.39), .05, .03, 'Iron', cuts=0); bm((.1, .5, 0), (.1, .5, 1.45), .1, .09, 'WoodDark')
        rod([(.1, .1, .86), (.1, .62, .86)], .03, 8, 'Iron'); lat([(0, -.05), (.16, -.05), (.14, 0), (.16, .05), (0, .05)], 12, (.1, .6, .86), (90, 0, 0), 'WoodRed'); log((-1.3, -.2, .97), (-.05, -.2, .97), .14, .13, 'BarkBirch', 10, n=2)
        for i in range(4): bx((1.0, .2, .035), (.85 + rnd(-.03, .03), -.24 + rnd(-.03, .03), .85 + .04 * i), (0, 0, rnd(-3, 3)), 'WoodPale', c=.004, cuts=1)
        heap(.1, -.1, .5, .35, .2)
def heap(x, y, rx, ry, h): mound(rx, ry, h, (x, y, 0), 'WoodPale', 3, 12, .25); shavings(6, rx * 1.8, ry * 1.8, .02, (x, y))
def blade(p, r=.5, t=.012, n=28):
    """A round saw in the plane of x and z, that turns around y."""
    with part('blade', p), at(p): prism([(q * math.cos(a), q * math.sin(a)) for i in range(n) for q, a in ((r * .93, math.tau * i / n), (r, math.tau * (i + .2) / n))], t, mat='Steel', angle=20); lat([(0, -.035), (.09, -.035), (.09, .035), (0, .035)], 12, turn=(90, 0, 0), mat='Iron', angle=30); [nailh((.06 * math.cos(a), s * .035, .06 * math.sin(a)), (0, s, 0), .014) for a in (0, 1.57, 3.14, 4.71) for s in (-1, 1)]

W = 'Works'
run({'Forge': (W, Forge, 4), 'Kiln': (W, Kiln, 3), 'Smelter': (W, Smelter, 3), 'Glassworks': (W, Glassworks, 3), 'Loom': (W, Loom, 3), 'Tannery': (W, Tannery, 3), 'Workbench': (W, Workbench, 4), 'Sawmill': (W, Sawmill, 3)})
