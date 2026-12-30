"""Whole houses for towns, seen from the street: House, Tavern, Shop, Smithy, Temple, Barn, TowerHouse. bl.sh BuildHouses.py [House:2 …]
The front is -y, the door is in its middle, the empty node `door` lies in front of it, `smoke` over the chimney, `light` in the lanterns."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from RoomKit import *
import HouseRooms

def body(w, d, z, h, mat, ops={}, frame=None, tops={}, **k): [side(i, w, d, z, h if i not in tops else tops[i](0) - 0, mat, ops.get(i, ()), tops.get(i), frame, **k) for i in range(4)]
def W(x, z, w=.8, h=1.1, **k): return ('win', x, z, w, h, k)
def D(w=1.1, h=2.1, x=0, z=0, **k): return ('door', x, z, w, h, k)

def House(v):
    if v == 1: # narrow, timber-framed, with its gable to the street
        s = dict(frame='WoodDark', kind='lead'); core(5.55, 5.45, .32, mat='StoneRubble', rough=.02, seg=.7); steps(2, 1.5, .32, y=-2.72)
        body(5.4, 5.3, .3, 2.7, 'PlasterOld', {0: [W(-1.75, .85, 1.0, 1.15, **s, sill='WoodOak'), D(1.1, 2.2, style=1), W(1.75, .85, 1.0, 1.15, **s, sill='WoodOak')], 1: [W(-1.2, .9, .8, 1., **s), W(1.2, .9, .8, 1., **s)], 3: [W(0, .9, .8, 1., **s)]}, dict(style='K'))
        joists(5.6, -2.72, 2.93, 8, .5); [bm((x, -2.7, 2.2), (x, -3.0, 2.8), .14, .13, 'WoodDark', cuts=0) for x in (-2.5, -.8, .8, 2.5)] # the heads of the beams that carry the upper floor: from the wall below to a hand's breadth before the wall above
        with at((0, -.1, 0)):
            g = slope(6., 2.05, 3.5); body(6., 5.9, 3.0, 2.05, 'PlasterOld', {0: [W(-1.55, .8, .9, 1.05, **s, box=True), W(0, .8, .9, 1.05, **s, box=True), W(1.55, .8, .9, 1.05, **s, box=True), W(0, 3.1, .75, .95, **s)], 1: [W(1.35, .8, .8, 1., **s)], 3: [W(-1.1, .8, .8, 1., **s)], 2: [W(-.9, .8, .8, 1., **s)]}, dict(style=')', mid=2.12), {0: g, 2: g}); quad([(-3, -2.95, 3), (-3, 2.95, 3), (3, 2.95, 3), (3, -2.95, 3)], 'WoodOld')
            roof(6., 5.9, 5.05, 3.5, 'RoofTile', 'y', over=.4, side_=.42); chimney(2.35, .1, 5.1, 3.5)
        lamp((.85, -2.68, 2.25)); bush(-2.2, -3.0, .3)
    if v == 2: # wide, stone below and timber above, two dormers
        s = dict(frame='WoodOak', n=(2, 3), shut='WoodPainted@accent', sill='WoodDark'); core(8.75, 5.55, .2, mat='StoneRough', rough=.02, seg=.8); steps(1, 1.8, .2, y=-2.77)
        body(8.6, 5.4, .18, 2.78, 'StoneBlocks', {0: [W(-3.12, .85, .76, 1.2, **s), W(-1.52, .85, .76, 1.2, **s), D(1.2, 2.4, arch=.6, stones='StonePale', mat='WoodRed'), W(1.52, .85, .76, 1.2, **s), W(3.12, .85, .76, 1.2, **s)], 1: [W(-1.3, .9, .8, 1.1, frame='WoodOak', head='StonePale')], 3: [W(1.3, .9, .8, 1.1, frame='WoodOak', head='StonePale')], 2: [W(1.75, .9, .8, 1.1, frame='WoodOak'), W(3.0, .9, .8, 1.1, frame='WoodOak')]}); quoins(8.6, 5.4, 2.6, .18, 'StonePale')
        quad([(-4.5, -2.9, 2.95), (-4.5, 2.9, 2.95), (4.5, 2.9, 2.95), (4.5, -2.9, 2.95)], 'WoodOld'); joists(8.8, -2.75, 2.88, 11, .4); g = slope(5.8, 2.0, 4.1); up = dict(frame='WoodDark', n=(2, 2)); body(9., 5.8, 2.95, 2.0, 'Plaster', {0: [W(x, .75, .9, 1.0, **up, box=x in (-1.4, 1.4)) for x in (-3.2, -1.4, 0, 1.4, 3.2)], 1: [W(-1.4, .75, .8, 1., **up), W(1.4, .75, .8, 1., **up), W(0, 3.1, .8, 1., **up)], 3: [W(1.4, .75, .8, 1., **up), W(0, 3.1, .8, 1., **up)], 2: [W(-2, .75, .8, 1., **up), W(2, .75, .8, 1., **up)]}, dict(style='X', mid=2.4), {1: g, 3: g})
        roof(9., 5.8, 4.95, 4.1, 'RoofSlate', 'x', over=.42, side_=.35); [dormer(x, -2.5, 5.45, 1.4, 1.4, 1.9, kind='RoofSlate', o=dict(frame='WoodDark', n=(2, 2))) for x in (-2.2, 2.2)]; [chimney(x, .5, 7.6, 2.3, mat='StoneBlocks', smoke=x > 0) for x in (-3.95, 3.95)]
        lamp((-.95, -2.7, 2.35)); bench(2.3, -3.05, 1.6)
    if v == 3: # a cottage of field stones under straw
        s = dict(frame='WoodPale', sill='StoneCut', shut='WoodPainted@main', head='WoodOld'); core(5.95, 5.15, .16, mat='StoneRough', rough=.03, seg=.6); g = slope(5., 2.55, 3.1)
        body(5.8, 5., .1, 2.55, 'StoneRubble', {0: [W(-1.85, .85, .8, .95, **s, open=6), D(1.2, 2.35, arch=.6, mat='WoodPainted@main', stones='StoneCut'), W(1.85, .85, .8, .95, **s, open=10)], 1: [W(-.8, 3.0, .7, .8, frame='WoodPale', head='WoodOld'), W(-1.3, .8, .7, .8, frame='WoodPale', head='WoodOld')], 3: [W(0, 3.0, .7, .8, frame='WoodPale', head='WoodOld')], 2: [W(0, .9, .8, .9, frame='WoodPale')]}, None, {1: g, 3: g}, t=.26)
        quoins(5.8, 5., 2.4, .1, 'StoneRough', .5, .32, .34); roof(5.8, 5., 2.65, 3.1, 'RoofThatch', 'x', over=.5, side_=.35, sag=.12, t=.3); dormer(0, -1.75, 3.5, 1.35, 1., 1.7, 'PlasterOld', 'RoofThatch', .55, dict(frame='WoodPale', n=(2, 2)))
        with at((2.95, .3, 0)): core(.75, 1.1, 3.6, mat='StoneRubble', w2=.6, d2=.7, rough=.03, seg=.6); 
        chimney(2.9, .3, 3.5, 2.75, .6, .65, 'StoneRubble', 'StoneRough', 1); steps(1, 1.4, .1, y=-2.55); bench(-1.85, -2.85, 1.3); bush(2.4, -2.8, .32); bush(-2.75, -2.65, .25); path(.15, -3.9, -2.95)
    if v == 4: # a stone town house of rich people
        s = dict(frame='WoodPainted@main', n=(2, 4), sill='StonePale'); core(9.0, 6.0, .55, mat='StoneCut', rough=.01, seg=.9); steps(3, 2.0, .55, .32, 'StonePale', -3.); 
        body(8.8, 5.8, .5, 2.95, 'StoneBlocks', {0: [W(x, .7, .95, 1.75, **s, head='StonePale') for x in (-3.3, -1.75, 1.75, 3.3)] + [D(1.3, 2.45, arch=.65, stones='StonePale', mat='WoodDark', style=2)], 1: [W(x, .7, .95, 1.75, **s) for x in (-1.6, 1.6)], 3: [W(x, .7, .95, 1.75, **s) for x in (-1.6, 1.6)], 2: [W(x, .7, .95, 1.75, **s) for x in (-3.3, 3.3)]}, t=.22)
        bx((9.05, 6.05, .2), (0, 0, 3.5), mat='StonePale', c=.04, cuts=0, end='StonePale'); body(8.8, 5.8, 3.6, 2.4, 'StoneBlocks', {0: [W(x, .55, .95, 1.55, **s, arch=.475, stones='StonePale') for x in (-3.3, -1.75, 0, 1.75, 3.3)], 1: [W(x, .55, .95, 1.4, **s) for x in (-1.4, 1.4)], 3: [W(x, .55, .95, 1.4, **s) for x in (-1.4, 1.4)], 2: [W(x, .55, .95, 1.4, **s) for x in (-2.6, 0, 2.6)]}, t=.22); quoins(8.8, 5.8, 5.4, .55, 'StonePale', .5, .32, .38)
        bx((9.2, 6.2, .16), (0, 0, 6.03), mat='StonePale', c=.04, cuts=0, end='StonePale'); [bx((.12, .2, .16), (-4.3 + .717 * i, -3.12, 5.88), mat='StonePale', c=.015, cuts=0) for i in range(13)]; hiproof(8.8, 5.8, 6.12, 2.0, 'RoofSlate', .4); [chimney(x, 0, 6.1, 2.7, .6, .8, 'StoneBlocks', 'StonePale', 2, x < 0) for x in (-3.8, 3.8)]
        for x in (-.95, .95): lat([(0, 0), (.19, 0), (.19, .08), (.14, .12), (.13, 1.2), (.115, 2.3), (.15, 2.36), (.17, 2.46), (0, 2.46)], 12, (x, -3.22, .55), mat='StonePale')
        bx((2.5, .62, .2), (0, -3.18, 3.1), mat='StonePale', c=.03, cuts=0, end='StonePale'); prism([(-1.3, 3.2), (1.3, 3.2), (0, 3.72)], .5, mat='StonePale', c=.03, p=(0, -3.15, 0)); [bush(x, -3.3, .3) for x in (-2.5, 2.5)]
    if v == 5: # the south: white, flat tiles, blue wood
        s = dict(frame='WoodPainted@main', n=(2, 3), shut='WoodPainted@main', y=.18); core(6.05, 6.05, .14, mat='StonePale', rough=.015, seg=.8); steps(1, 1.6, .14, y=-3.02, mat='StonePale')
        body(5.9, 5.9, .1, 5.3, 'Plaster', {0: [W(-1.9, 1.0, .75, 1.05, frame='WoodPainted@main', kind='bars', n=(3, 3), y=.2), D(1.2, 2.4, arch=.6, mat='WoodPainted@main', stones='StonePale', y=.18), W(1.9, 1., .75, 1.05, frame='WoodPainted@main', kind='bars', n=(3, 3), y=.2), W(-1.8, 3.35, .8, 1.25, **s, box=True), D(1.1, 2.15, 0, 3.0, mat='WoodPainted@main', y=.18), W(1.8, 3.35, .8, 1.25, **s)], 1: [W(-1.2, 3.4, .75, 1.1, **s), W(-1.4, 1.1, .6, .8, frame='WoodPainted@main', y=.2)], 3: [W(1.2, 3.4, .75, 1.1, **s)], 2: [W(0, 3.4, .75, 1.1, **s)]}, t=.28); marks.pop()
        hiproof(5.9, 5.9, 5.4, 1.35, 'RoofTile', .5, 0, 'WoodOld', col=.3, row=.4); chimney(2.35, .45, 5.4, 1.5, .55, .55, 'Plaster', 'RoofTile', 0)
        # a balcony with an iron rail
        sol((2.4, .95, .12), (0, -3.4, 3.02)); [sol(q, p) for q, p in (((2.3, .05, .95), (0, -3.8, 3.55)), ((.05, .9, .95), (-1.12, -3.4, 3.55)), ((.05, .9, .95), (1.12, -3.4, 3.55)))]
        bx((2.4, .95, .12), (0, -3.4, 3.02), mat='StonePale', c=.025, cuts=0, end='StonePale'); [prism([(0, 0), (.6, .45), (.6, .55), (0, .55)], .16, mat='StonePale', p=(x, -2.95, 2.41), turn=(0, 0, -90)) for x in (-.85, .85)]; H = [(-1.12, -2.97), (-1.12, -3.8), (1.12, -3.8), (1.12, -2.97)]
        for a, b in zip(H, H[1:]): n = round(math.dist(a, b) / .14); [rod([(*a, z), (*b, z)], .018, 5, 'Iron') for z in (3.16, 3.98)]; [rod([(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n, q) for q in (3.1, 3.98)], .009, 4, 'Iron') for i in range(n + 1)]
        for x, h in ((-2.45, .5), (-2.05, .34), (2.4, .42)): pot((x, -3.25, 0), h * .42, h); straws(26, lambda: ((x + rnd(-.1, .1), -3.25 + rnd(-.1, .1), h * .9), (rnd(-.6, .6), rnd(-.6, .4), 1)), .34, .02, 'Moss'); [ball(.03, (x + rnd(-.18, .18), -3.25 + rnd(-.18, .18), h + rnd(.12, .32)), 'WoodPainted@accent', 5, .8, 3) for _ in range(9)]
        lamp((.85, -2.95, 2.2))
    if v == 6: # the south: a house with a terrace over an arcade
        s = dict(frame='WoodPale', n=(2, 3), shut='WoodPainted@accent', y=.18); core(9.05, 6.05, .14, mat='StonePale', rough=.015, seg=.9)
        with at((-1.45, 0, 0)):
            body(5.9, 5.9, .1, 5.5, 'Plaster', {0: [W(-1.9, 1., .85, 1.2, **s), D(1.2, 2.4, 1.45, arch=.6, mat='WoodOak', stones='Terracotta', y=.18), W(-1.9, 3.5, .8, 1.2, **s), W(.0, 3.5, .8, 1.2, **s, box=True), W(1.9, 3.5, .8, 1.2, **s)], 1: [D(1.1, 2.15, -.6, 3.15, mat='WoodPainted@accent', y=.18), W(1.7, 3.6, .7, 1.05, **s)], 3: [W(-1.6, 3.5, .75, 1.1, **s), W(1.3, 1., .75, 1.1, **s)], 2: [W(1.4, 3.5, .75, 1.1, **s), W(-1.9, 1., .75, 1.1, **s)]}, t=.28); marks.pop(); roof(5.9, 5.9, 5.6, 1.35, 'RoofTile', 'x', over=.45, side_=.3, sag=.02, col=.3, row=.4, mat='WoodOld')
            with face(1, 5.9, 5.9, .1): wall(5.9, 6.9, [(-2.95, 2.95, 0, 5.49)], 'Plaster', slope(5.9, 5.5, 1.35), t=.01)
            with face(3, 5.9, 5.9, .1): wall(5.9, 6.9, [(-2.95, 2.95, 0, 5.49)], 'Plaster', slope(5.9, 5.5, 1.35), t=.01)
        with at((3.0, -.1, 0)): # the arcade: open in front, a wall behind
            for k in (1, 2): side(k, 3., 5.7, .1, 3.05, 'Plaster', t=.25)
            r = .56; A = [(-.73, r), (.73, r)]
            with face(0, 3., 5.7, .1): wall(3., 3.05, [(x - r, x + r, .02, 2.42) for x, _ in A], 'Plaster', t=.35); [archfill(x, 1.86, r, 'Plaster', .35) for x, _ in A]; [archstones(r, .17, .16, (x, .03, 1.86), 9, 'Terracotta', key=1.) for x, _ in A] if not far[0] else 0; [bx((.36, .42, .1), (x, .17, 1.8), mat='StonePale', c=.02, cuts=0) for x in (-1.45, 0, 1.45)]
            with at((0, -1.2, .1)): wall(2.9, 3., mat='PlasterOld'); quad([(-1.45, -1.6, .03), (1.45, -1.6, .03), (1.45, 0, .03), (-1.45, 0, .03)], 'Flagstones'); quad([(1.4, 0, 0), (1.4, -1.6, 0), (1.4, -1.6, 3.), (1.4, 0, 3.)], 'PlasterOld'); bench(0, -.35, 1.7); pot((1.1, -.4, 0), .2, .5)
            bx((3.2, 5.9, .14), (0, 0, 3.2), mat='StonePale', c=.02, cuts=0, end='StonePale'); [bx(q, p, mat='Plaster', c=.02, cuts=0, end='Plaster') for q, p in (((3.05, .2, .7), (0, -2.8, 3.6)), ((3.05, .2, .7), (0, 2.8, 3.6)), ((.2, 5.4, .7), (1.42, 0, 3.6)))]; [bx(q, p, mat='RoofTile', c=.02, cuts=0, end='RoofTile') for q, p in (((3.2, .32, .07), (0, -2.8, 3.98)), ((3.2, .32, .07), (0, 2.8, 3.98)), ((.32, 5.4, .07), (1.42, 0, 3.98)))]
            [bm((x, y, 3.2), (x, y, 5.6), .1, .1, 'WoodOld', cuts=1) for x in (-1.2, 1.3) for y in (-2.6, .6)]; [bm((-1.6, y, 5.65), (1.7, y, 5.65), .09, .12, 'WoodOld', cuts=1) for y in (-2.6, .6)]; [bm((x, -2.9, 5.76), (x, .9, 5.76), .07, .08, 'WoodOld', cuts=0) for x in np.linspace(-1.4, 1.5, 6)]
            straws(110, lambda: ((rnd(-1.5, 1.6), rnd(-2.9, .8), 5.8), (0, 0, rnd(-1, .5))), .3, .035, 'Moss'); [pot((x, -2.8, 4.0), .13, .28) for x in (-1.1, 1.1)]
        chimney(-3.95, .55, 5.7, 1.7, .6, .6, 'Plaster', 'RoofTile', 0); steps(1, 1.7, .14, y=-3.0, mat='StonePale'); lamp((-.9, -2.95, 2.3)); bush(-3.4, -3.3, .35)
    if v in (7, 8): # the north: logs and boards under turf
        def logs(w, d, z, h, r=.13, gaps=(), mat='WoodOld'):
            n = round(h / (r * 1.86))
            for i in range(n):
                q = z + r + i * h / n
                for k in range(4):
                    L = d if k % 2 else w; e = [(-L / 2 - .3, L / 2 + .3)]
                    for kk, a, b, z0, z1 in gaps: e = [p for s, t_ in e for p in ((s, min(t_, a)), (max(s, b), t_)) if p[1] - p[0] > .05] if kk == k and z0 < q - z < z1 else e
                    with face(k, w, d, q + (r * .9 if k % 2 else 0)): [rod([(s, 0, 0), (t_, 0, 0)], r * rnd(.96, 1.05), 8, mat, 'WoodEnd') for s, t_ in e]
                if far[0]: pass
            if far[0]: body(w + r, d + r, z, h, mat)
        def carved(w, z, rise, y, over, mat='WoodDark'): # the boards of the gable cross over the ridge
            for s in (-1, 1): q = rise / (w / 2); bm((s * (w / 2 + over), y, z - over * q + .12), (-s * .42, y - s * .02, z + rise + .42 * q + .12), .07, .26, mat, cuts=2, c=.012); rod(curve([(-s * .4, y - s * .02, z + rise + .42 * q + .1), (-s * .62, y - s * .02, z + rise + .75 * q), (-s * .5, y - s * .02, z + rise + .95 * q + .1), (-s * .34, y - s * .02, z + rise + .88 * q)], 4), [.08] * 5 + [.06] * 4 + [.035] * 4, 6, mat)
        if v == 7:
            core(6.2, 5.6, .4, mat='StoneRubble', rough=.03, seg=.6); logs(5.6, 5., .38, 2.3, gaps=((0, -.62, .62, 0, 2.25), (0, -2.1, -1.2, .8, 1.7), (0, 1.2, 2.1, .8, 1.7), (1, -.45, .45, .8, 1.7), (3, -.45, .45, .8, 1.7)))
            with at((0, 0, .38)): body(5.45, 4.85, 0, 2.3, 'WoodDark', {0: [('win', -1.65, .8, .9, .9, dict(frame='WoodPainted@accent', n=(2, 2), y=.0, sill=None)), ('win', 1.65, .8, .9, .9, dict(frame='WoodPainted@accent', n=(2, 2), y=.0)), D(1.2, 2.2, mat='WoodRed', y=.02)], 1: [W(0, .8, .9, .9, frame='WoodPainted@accent', y=0)], 3: [W(0, .8, .9, .9, frame='WoodPainted@accent', y=0)]})
            for x in (-1.65, 1.65, 0): h, w, z = (2.2, 1.25, .38) if x == 0 else (.95, .95, 1.16); [bx((.12, .12, h + .12), (x + s * (w / 2 + .05), -2.62, z + h / 2), mat='WoodPainted@accent' if x else 'WoodDark', c=.01, cuts=0) for s in (-1, 1)]; [bx((w + .34, .13, .13), (x, -2.63, q), mat='WoodPainted@accent' if x else 'WoodDark', c=.012, cuts=0) for q in ((z + h + .06, z - .04) if x else (z + h + .06,))]
            g = slope(5.2, 0, 2.05)
            for s, k in ((1, 1), (-1, 3)):
                with face(k, 5.7, 5., 2.68): wall(5.2, 2.05, [], 'WoodRed', g); [bx((.05, .05, max(.1, g(x) - .04)), (x, -.02, g(x) / 2), mat='WoodDark', c=0, cuts=0) for x in np.linspace(-2.3, 2.3, 11)]
            roof(5.7, 5., 2.68, 2.05, 'Moss', 'x', over=.65, side_=.6, sag=.06, mat='WoodDark')
            for k in (1, 3):
                with face(k, 5.7, 5.): carved(5., 2.68, 2.05, -.68, .72)
            for x in (-1.1, 1.1): rod([(x, -3.65, .1), (x, -3.65, .5), (x, -3.65, .7), (x, -3.65, 1.5), (x, -3.65, 1.7), (x, -3.65, 2.35)], [.11, .11, .075, .11, .075, .11], 9, 'WoodDark'); disc(.18, .16, (x, -3.65, -.02), 'StoneRough', 8); bm((x, -3.75, 2.4), (x, -2.4, 2.95), .13, .14, 'WoodDark', cuts=0)
            bm((-1.35, -3.65, 2.42), (1.35, -3.65, 2.42), .16, .15, 'WoodDark', cuts=1); steps(2, 1.7, .4, .36, 'StoneRough', -2.8)
            with at((0, -3.25, 0)): roof(2.2, 1.3, 2.5, .95, 'Moss', 'y', over=.25, side_=.25, sag=.0, t=.12); prism([(-1.1, 2.5), (1.1, 2.5), (0, 3.45)], .06, mat='WoodRed', p=(0, -.5, 0))
            chimney(1.5, 1.93, 3.0, 2.5, .7, .6, 'StoneRubble', 'StoneRough', 0); lamp((.82, -2.75, 2.15)); bush(-2.5, -3.0, .3)
        else:
            core(8.7, 5.3, 2.6, mat='StoneRubble', rough=.03, seg=.6) if far[0] else [core(3.55, 5.3, 2.6, (s * 2.575, 0, 0), mat='StoneRubble', rough=.03, seg=.6) for s in (-1, 1)]
            far[0] or core(1.7, .3, 2.6, (0, 2.5, 0), mat='StoneRubble', rough=.03, seg=.6)
            with at((0, -2.45, 0)): wall(1.7, 2.6, [(-.6, .6, .15, 2.35)], 'WoodDark', t=.12); door(0, 1.2, 2.2, 'WoodPainted@main', z=.15, style=2); [bx((.16, .2, 2.5), (s * .72, -.02, 1.25), mat='WoodDark', c=.015, cuts=0) for s in (-1, 1)]
            for x in (-2.6, 2.6): 
                with at((x, -2.68, 0)): win(0, .95, .8, .8, 'WoodPainted@main', n=(2, 2), y=.0, sill='WoodDark', head='WoodDark'); [bx((.09, .12, .84), (s * .43, -.01, 1.35), mat='WoodPainted@main', c=.01, cuts=0) for s in (-1, 1)]
            g = slope(5.4, 2.7, 1.95); up = dict(frame='WoodPainted@main', n=(2, 2)); body(9., 5.4, 2.6, 2.6, 'WoodOld', {0: [W(x, .75, .85, .95, **up) for x in (-3., -1.5, 1.5, 3.)] + [D(1.1, 2.15, z=.08, mat='WoodPainted@main')], 1: [W(-1.3, .75, .8, .95, **up), W(1.3, .75, .8, .95, **up)], 3: [W(0, .75, .8, .95, **up), W(0, 2.7, .7, .75, **up)], 2: [W(-2, .75, .8, .95, **up)]}, None, {1: g, 3: g}); quad([(-4.5, -2.7, 2.6), (-4.5, 2.7, 2.6), (4.5, 2.7, 2.6), (4.5, -2.7, 2.6)], 'WoodDark')
            marks.pop()
            if not far[0]: [bx((.055, .035, 2.5), (x, -2.715, 3.85), mat='WoodDark', c=0, cuts=0) for x in np.linspace(-4.4, 4.4, 30) if all(abs(x - q) > .55 for q in (-3, -1.5, 1.5, 3.)) and abs(x) > .62]
            [bx((.2, .2, 2.5), (sx * 4.45, sy * 2.65, 3.85), mat='WoodDark', c=.02, cuts=0) for sx in (-1, 1) for sy in (-1, 1)]
            # the gallery
            bx((9., .95, .1), (0, -3.15, 2.62), mat='WoodOak', c=.01, cuts=1); [bm((x, -3.5, .12), (x, -3.5, 4.8), .15, .15, 'WoodDark', c=.03, cuts=1) for x in (-4.35, -1.55, 1.55, 4.35)]; [disc(.2, .16, (x, -3.5, -.02), 'StoneRough', 8) for x in (-4.35, -1.55, 1.55, 4.35)]; [bx((9., .1, .1), (0, -3.5, z), mat='WoodDark', c=.012, cuts=1) for z in (3.55, 2.9, 4.8)]
            for i in range(0 if far[0] else 26): x = -4.2 + 8.4 * i / 25; prism([(-.09, 2.95), (.09, 2.95), (.05, 3.1), (.1, 3.24), (.05, 3.4), (.09, 3.5), (-.09, 3.5), (-.05, 3.4), (-.1, 3.24), (-.05, 3.1)], .03, mat='WoodOak', p=(x, -3.5, 0), angle=30) if abs(abs(x) - 1.55) > .12 else 0
            roof(9., 6.6, 4.95, 2.35, 'Moss', 'x', over=.35, side_=.55, sag=.08, mat='WoodDark')
            for k in (1, 3):
                with face(k, 9., 5.4): carved(6.6, 4.95, 2.35, -.62, .4)
            chimney(3.95, 0, 6.7, 1.9, .6, .8, 'StoneRubble', 'StoneRough', 0); steps(1, 1.7, .15, .4, 'StoneRough', -2.6); lamp((-.95, -2.5, 2.2)); bench(3.0, -3.0, 1.5)
    HouseRooms.make('House', v)
def mug():
    lat([(0, 0), (.11, 0), (.1, .04), (.1, .24), (.115, .26), (0, .27)], 10, (-.03, 0, -.16), mat='WoodPale', angle=30) if not far[0] else 0; rod(curve([(.06, -.02, .05), (.17, -.02, .04), (.16, -.02, -.08), (.06, -.02, -.1)], 3), .016, 5, 'WoodPale'); [ball(.05, (-.09 + .06 * i, -.02, .12 + .02 * (i % 2)), 'Linen', 7, .8, 4) for i in range(3)]
def Tavern(v):
    if v == 1: # large, timber-framed, with a wing
        s = dict(frame='WoodDark', kind='lead', sill='WoodOak'); core(9.2, 6.0, .3, mat='StoneRubble', rough=.02, seg=.8); steps(2, 2.0, .3, y=-3.0)
        body(9., 5.8, .28, 2.9, 'StoneBlocks', {0: [W(-3.2, .8, 1.5, 1.35, **s), D(1.4, 2.4, arch=.7, stones='StonePale', mat='WoodOak'), W(3.2, .8, 1.5, 1.35, **s)], 1: [W(-1.4, .8, 1., 1.2, **s), W(1.4, .8, 1., 1.2, **s)], 3: [W(1.4, .8, 1., 1.2, **s)], 2: [W(1.4, .8, 1., 1.2, **s), W(3.2, .8, 1., 1.2, **s)]}); joists(9.2, -2.96, 3.1, 12, .42); [bm((x, -2.85, 2.35), (x, -3.25, 2.98), .16, .15, 'WoodDark', cuts=0) for x in (-4.3, -1.7, 1.7, 4.3)]
        u = dict(frame='WoodDark', n=(2, 3)); g = slope(6.4, 2.2, 4.3); body(9.5, 6.4, 3.18, 2.2, 'PlasterOld', {0: [W(-3.6, .8, .9, 1.1, **u, box=True), W(-1.7, .8, .9, 1.1, **u, box=True), W(1.7, .8, .9, 1.1, **u, box=True), W(3.6, .8, .9, 1.1, **u, box=True)], 1: [W(-1.4, .8, .9, 1.1, **u), W(1.4, .8, .9, 1.1, **u), W(0, 3.3, .8, 1.1, **u)], 3: [W(0, .8, .9, 1.1, **u), W(0, 3.3, .8, 1.1, **u)], 2: [W(-2, .8, .9, 1.1, **u), W(2, .8, .9, 1.1, **u)]}, dict(style='K', mid=2.5), {1: g, 3: g}); quad([(-4.75, -3.2, 3.18), (-4.75, 3.2, 3.18), (4.75, 3.2, 3.18), (4.75, -3.2, 3.18)], 'WoodOld')
        roof(9.5, 6.4, 5.38, 4.3, 'RoofTile', 'x', over=.42, side_=.4, sag=.1)
        with at((0, -2.4, 0)): gw = 2.6; side(0, gw, 2.6, 3.18, 4.4, 'PlasterOld', [W(0, .75, 1.3, 1.2, frame='WoodDark', kind='lead', box=True), W(0, 2.75, .7, .8, **u)], slope(gw, 2.5, 1.7), dict(style=')', mid=2.45)); [side(k, gw, 2.6, 3.18, 2.5, 'PlasterOld') for k in (1, 3)]; roof(gw, 3.4, 5.68, 1.7, 'RoofTile', 'y', over=.25, side_=.3, sag=.0, rafters=False); quad([(-1.3, -1.3, 3.18), (-1.3, 0, 3.18), (1.3, 0, 3.18), (1.3, -1.3, 3.18)], 'WoodOld'); [bm((x, -.5, 2.45), (x, -1.2, 3.1), .16, .15, 'WoodDark', cuts=0) for x in (-1.15, 1.15)]
        chimney(-4.15, .8, 8.0, 2.4, .7, .9, 'Brick'); chimney(3.4, 1.1, 7.6, 2.4, .7, .7, 'Brick', smoke=False); sign((2.0, -3.2, 3.0), mug); lamp((-1.0, -2.9, 2.55)); lamp((1.0, -2.9, 2.55)); barrels_([(-4.0, -3.5, 0), (-3.4, -3.55, 0), (-3.7, -3.5, .76)]); bench(3.2, -3.5, 1.8)
    if v == 2: # an old inn of stone and straw with tables in front
        s = dict(frame='WoodPainted@main', n=(2, 2), sill='StoneCut', head='WoodOld'); core(9.6, 5.8, .16, mat='StoneRough', rough=.03, seg=.8); g = slope(5.6, 3.1, 3.4)
        body(9.4, 5.6, .1, 3.1, 'PlasterOld', {0: [W(-3.5, .9, 1.2, 1.05, **s), W(-1.75, .9, 1., 1.05, **s), D(1.25, 2.38, arch=.62, stones='StoneCut', mat='WoodDark', style=1), W(1.75, .9, 1., 1.05, **s), W(3.5, .9, 1.2, 1.05, **s)], 1: [W(0, 3.3, .9, 1., **s), W(-1.2, .9, 1., 1., **s)], 3: [W(0, 3.3, .9, 1., **s), W(1.2, .9, 1., 1., **s)], 2: [W(-2, .9, 1., 1., **s), W(2, .9, 1., 1., **s)]}, None, {1: g, 3: g}, t=.26); quoins(9.4, 5.6, 3.0, .1, 'StoneRough', .55, .36, .36)
        roof(9.4, 5.6, 3.2, 3.4, 'RoofThatch', 'x', over=.5, side_=.4, sag=.18, t=.32); [dormer(x, -2.1, 3.95, 1.4, .85, 1.9, 'PlasterOld', 'RoofThatch', .6, dict(frame='WoodPainted@main', n=(2, 2))) for x in (-2.6, 0, 2.6)]; chimney(4.2, 1., 4.8, 3.0, .8, .8, 'StoneRubble', 'StoneRough', 2); chimney(-4.2, 1., 4.8, 3.0, .8, .8, 'StoneRubble', 'StoneRough', 1, False)
        # a porch over the door
        [bm((x, -4.05, 0), (x, -4.05, 2.5), .15, .15, 'WoodDark', cuts=1) for x in (-1.2, 1.2)]; bm((-1.4, -4.05, 2.55), (1.4, -4.05, 2.55), .16, .15, 'WoodDark', cuts=1); tiles((-1.6, -4.45, 2.45), (1.6, -4.45, 2.45), (1.6, -2.7, 3.15), (-1.6, -2.7, 3.15), 'RoofShingle')
        table(-3.1, -4.0, 1.8); bench(-3.1, -4.65, 1.7); bench(-3.1, -3.4, 1.7); table(3.2, -4.0, 1.8); bench(3.2, -4.65, 1.7); bench(3.2, -3.4, 1.7); [lat([(0, 0), (.05, 0), (.045, .11), (.03, .11), (.03, .03), (0, .03)], 8, (x, -4.0 + y, .775), mat='WoodPale') for x, y in ((-3.5, .1), (-2.8, -.15), (3.0, .1), (3.6, -.1))]; sign((4.0, -2.85, 3.05), mug); lamp((1.2, -4.12, 2.4), arm=.2); lamp((-.95, -2.8, 2.3))
    if v == 3: # the south: a yard under vine, a stair outside
        s = dict(frame='WoodPainted@accent', n=(2, 3), shut='WoodPainted@accent', y=.18); core(8.85, 6.05, .14, mat='StonePale', rough=.015, seg=.9)
        body(8.7, 5.9, .1, 5.7, 'Plaster', {0: [W(-3.1, .9, 1.1, 1.2, frame='WoodPainted@accent', y=.18), D(1.6, 2.5, arch=.8, mat='WoodPainted@accent', stones='Terracotta', y=.18, pair=True), W(3.1, .9, 1.1, 1.2, frame='WoodPainted@accent', y=.18)] + [W(x, 3.65, .8, 1.25, **s) for x in (-3.1, -1.05, 1.05, 3.1)], 1: [W(-1.3, 3.65, .8, 1.2, **s), W(1.3, 3.65, .8, 1.2, **s), W(0, 1., .8, 1.1, **s)], 3: [D(1.1, 2.15, 1.6, 3.22, mat='WoodPainted@accent', y=.18), W(-1.3, 3.65, .8, 1.2, **s)], 2: [W(-2, 3.65, .8, 1.2, **s), W(2, 3.65, .8, 1.2, **s)]}, t=.28); marks.pop(); hiproof(8.7, 5.9, 5.8, 1.5, 'RoofTile', .55, None, 'WoodOld', col=.3, row=.4); chimney(3.05, 2.3, 5.7, 1.9, .8, .5, 'Plaster', 'RoofTile', 0)
        # stair on the left side
        for i in range(12): h = .275 * (i + 1); bx((1.1, .36, h), (-4.9, 3.35 - .36 * i, h / 2), mat='StonePale', c=0, cuts=0, end='StonePale')
        bx((1.1, 2.05, 3.29), (-4.9, -1.99, 1.645), mat='Plaster', c=.02, cuts=0, end='StonePale'); bx((1.08, 2.0, .02), (-4.9, -1.99, 3.295), mat='Terracotta', c=0, cuts=0, end='Terracotta'); [bx((.1, 2.1, .9), (-5.43, -1.99, 3.72), mat='Plaster', c=.01, cuts=0), bx((1.1, .1, .9), (-4.9, -2.97, 3.72), mat='Plaster', c=.01, cuts=0)]; prism([(-3.55, 0), (.97, 3.3), (.97, 4.17), (-3.55, .95)], .1, mat='Plaster', p=(-5.43, 0, 0), turn=(0, 0, -90))
        # the vine
        [bm((x, -5.1, 0), (x, -5.1, 2.7), .13, .13, 'WoodOld', cuts=1) for x in (-4.1, -1.4, 1.4, 4.1)]; [bx((8.8, .12, .14), (0, y, 2.77), mat='WoodOld', cuts=1) for y in (-5.1, -3.05)]; [bm((x, -5.45, 2.88), (x, -2.96, 2.88), .08, .09, 'WoodOld', cuts=0) for x in np.linspace(-4.2, 4.2, 11)]; straws(330, lambda: ((rnd(-4.3, 4.3), rnd(-5.4, -3.0), 2.95), (rnd(-1, 1), rnd(-1, 1), rnd(-.7, .4))), .3, .045, 'Moss'); [lat([(0, -.16), (.03, -.1), (.055, -.03), (.04, .02), (0, .03)], 6, (rnd(-4, 4), rnd(-5.1, -3.3), 2.78), mat='Glaze@main') for _ in range(16)] if not far[0] else 0
        [log((x, -5.0, 0), (x + .1, -5.05, 2.9), .05, .03, 'BarkOak', 6, .08) for x in (-3.95, 1.55)]
        table(-2.8, -4.1, 1.5); bench(-2.8, -4.7, 1.4); bench(-2.8, -3.5, 1.4); table(2.8, -4.1, 1.5); bench(2.8, -4.7, 1.4); bench(2.8, -3.5, 1.4); [pot((x, -3.3, 0), .2, .52) for x in (-1.3, 1.3)]; sign((4.0, -2.95, 3.55), mug, mat='WoodPainted@main'); lamp((-1.1, -2.95, 2.6))
    HouseRooms.make('Tavern', v)
def awning(w, y, z, d=1.1, h=.5, mats=('Canvas', 'Cloth@accent'), poles=True):
    """Striped cloth over a window or a counter; it hangs at the wall at y, z."""
    n = 4 if far[0] else max(4, round(w / .3))
    for i in range(n):
        x0, x1 = -w / 2 + w * i / n, -w / 2 + w * (i + 1) / n
        surf(lambda u, v: (x0 + (x1 - x0) * u, y - d + d * v, z - h + h * v - .06 * math.sin(math.pi * v)), 1, 1 if far[0] else 4, mats[i % 2], .012, 70.)
        if not far[0]: surf(lambda u, v: (x0 + (x1 - x0) * u, y - d - .004, z - h - .2 * (1 - v) * (.45 + .55 * math.sin(math.pi * u)) ), 4, 1, mats[i % 2], .01, 70.)
    if poles: [rod([(x, y, z - h * 1.5), (x, y - d + .03, z - h - .01)], .015, 5, 'Iron') for x in (-w / 2 + .05, w / 2 - .05)]; rod([(-w / 2, y - d + .02, z - h - .012), (w / 2, y - d + .02, z - h - .012)], .018, 5, 'WoodDark')
def goods(kind, w, d, z, y, x=0):
    """Things on a counter."""
    if far[0]: return
    for i in range(max(3, round(w / .22))):
        q = x - w / 2 + w * (i + .5) / max(3, round(w / .22)); k = rnd(-.25, .25) * d
        if kind == 'pots': r = rnd(.05, .085); pot((q, y + k, z), r, r * rnd(2., 3.), pick('Terracotta', 'Glaze@main', 'Glaze@accent', 'Clay'), 9)
        if kind == 'bread': lat([(0, 0), (.07, .01), (.09, .045), (.06, .085), (0, .1)], 9, (q, y + k, z), mat=pick('WoodPale', 'WoodOak'), wob=.06)
        if kind == 'bottles': r = rnd(.035, .055); lat([(0, 0), (r, 0), (r * 1.05, r * 1.6), (r * .35, r * 2.6), (r * .35, r * 3.5), (r * .5, r * 3.6), (0, r * 3.7)], 8, (q, y + k, z), mat=pick('Glass@main', 'Glass@accent', 'Glass@glow', 'Glass@trim'))
def Shop(v):
    if v == 1: # narrow and tall with a bow window
        s = dict(frame='WoodDark', n=(2, 3)); core(5.15, 5.35, .3, mat='StoneRough', rough=.02, seg=.7); steps(2, 1.4, .3, y=-2.67)
        def flask(): lat([(0, -.17), (.11, -.15), (.14, -.05), (.1, .04), (.035, .08), (.035, .15), (.05, .16), (0, .17)], 10, mat='Glass@accent'); lat([(0, .15), (.03, .16), (.03, .21), (0, .21)], 7, mat='WoodPale')
        body(5., 5.2, .28, 2.72, 'WoodPainted@main', {0: [D(1.1, 2.25, mat='WoodPainted@main', style=2), W(-1.54, .75, 1.3, 1.45, frame='WoodPainted@trim', n=(4, 4)), W(1.54, .75, 1.3, 1.45, frame='WoodPainted@trim', n=(4, 4))], 1: [W(0, .8, .9, 1.2, **s)]})
        [bx((.16, .1, 2.6), (x, -2.62, 1.6), mat='WoodPainted@trim', c=.015, cuts=0) for x in (-2.42, -.72, .72, 2.42)]; bx((5.1, .16, .34), (0, -2.65, 2.82), mat='WoodPainted@main', c=.02, cuts=0); bx((5.2, .24, .07), (0, -2.68, 3.02), mat='WoodPainted@trim', c=.015, cuts=0); [bx((1.5, .3, .07), (x, -2.72, 1.0), mat='WoodPainted@trim', c=.015, cuts=0) for x in (-1.54, 1.54)]; [goods('bottles', 1.2, .12, 1.035, -2.75, x) for x in (-1.54, 1.54)]
        g = slope(5.4, 2.1, 3.7); body(5.4, 5.6, 3.0, 2.1, 'PlasterOld', {0: [W(-1.3, .7, .9, 1.15, **s, box=True), W(1.3, .7, .9, 1.15, **s, box=True), W(0, 3.0, .8, 1.05, **s)], 1: [W(0, .7, .8, 1.1, **s)], 3: [W(.5, .7, .8, 1.1, **s)], 2: [W(.9, .7, .8, 1.1, **s)]}, dict(style='X', mid=2.2), {0: g, 2: g}); quad([(-2.7, -2.8, 3.0), (-2.7, 2.8, 3.0), (2.7, 2.8, 3.0), (2.7, -2.8, 3.0)], 'WoodOld'); roof(5.4, 5.6, 5.1, 3.7, 'RoofSlate', 'y', over=.38, side_=.4); chimney(1.6, 2.3, 6.0, 2.8); sign((1.9, -2.8, 3.55), flask); lamp((-.95, -2.65, 2.6))
    if v == 2: # a bakery with an open counter
        s = dict(frame='WoodOak', n=(2, 3), shut='WoodPainted@accent', sill='StoneCut'); core(6.15, 5.55, .2, mat='StoneRough', rough=.02, seg=.7); steps(1, 1.5, .2, y=-2.77)
        def loaf(): [ball(.15, (0, 0, 0), 'WoodOak', 10, .62, 5), [bm((x - .03, -.13, -.04), (x + .03, -.13, .06), .025, .02, 'WoodPale', c=0, cuts=0) for x in (-.07, 0, .07)]]
        body(6., 5.4, .18, 2.87, 'StoneBlocks', {0: [D(1.2, 2.4, mat='WoodPainted@accent', arch=.6, stones='StonePale', x=0, y=.14), W(-1.85, .95, 1.4, 1.35, frame='WoodOak', n=(3, 1), pane='WoodDark', y=.29, stones='StonePale'), W(1.85, .95, 1.4, 1.35, frame='WoodOak', n=(4, 3), arch=.0)], 1: [W(-1.2, .9, .9, 1.2, **s)], 3: [W(.9, .9, .9, 1.2, **s)]}, t=.3); quoins(6., 5.4, 2.7, .18, 'StonePale')
        bx((1.75, .62, .08), (-1.85, -2.88, 1.1), mat='WoodOak', c=.015, cuts=1); [bm((x, -2.7, .62), (x, -3.1, 1.05), .07, .07, 'WoodDark', cuts=0) for x in (-2.5, -1.2)]; goods('bread', 1.5, .4, 1.14, -2.95, -1.85); goods('bread', 1.3, .2, 1.14, -2.7, -1.85)
        with at((-1.85, 0, 0)): awning(2.0, -2.72, 2.85, 1.15, .45)
        with at((1.85, 0, 0)): awning(2.0, -2.72, 2.85, .8, .4)
        up = dict(frame='WoodDark', n=(2, 2)); g = slope(5.6, 2.1, 2.5); quad([(-3.1, -2.8, 3.05), (-3.1, 2.8, 3.05), (3.1, 2.8, 3.05), (3.1, -2.8, 3.05)], 'WoodOld'); joists(6.2, -2.72, 2.98, 9, .3); body(6.2, 5.6, 3.05, 2.1, 'Plaster', {0: [W(-1.9, .75, .9, 1.05, **up, box=True), W(0, .75, .9, 1.05, **up), W(1.9, .75, .9, 1.05, **up, box=True)], 1: [W(-1.2, .75, .8, 1., **up), W(0, 2.8, .6, .7, **up)], 3: [W(0, .75, .8, 1., **up), W(0, 2.8, .6, .7, **up)]}, dict(style='/', mid=1.8), {1: g, 3: g}); roof(6.2, 5.6, 5.15, 2.5, 'RoofTile', 'x', over=.42, side_=.35); chimney(2.5, .45, 6.6, 2.0, .7, 1.0, 'Brick', pots=2); sign((.95, -2.7, 3.25), loaf); barrels_([(2.75, -3.1, 0)]); sack((2.25, -3.15, 0)) if not far[0] else 0
    if v == 3: # of boards, whose front opens as a hatch
        s = dict(frame='WoodPainted@trim', n=(2, 2)); core(6.2, 5.0, .22, mat='StoneRubble', rough=.02, seg=.7); steps(1, 1.5, .22, y=-2.5, mat='StoneRough')
        def jug(): pot((0, 0, -.17), .11, .3, 'Glaze@main', 10); rod(curve([(.08, 0, .1), (.16, 0, .06), (.13, 0, -.06), (.09, 0, -.08)], 3), .013, 5, 'Glaze@main')
        g = slope(6., 2.75, 3.05); body(6., 4.8, .2, 2.75, 'WoodOld', {0: [D(1.05, 2.2, mat='WoodPainted@accent', style=1), W(-1.78, .95, 1.64, 1.2, frame='WoodOak', n=(1, 1), pane='WoodDark', y=.34), W(1.78, .95, 1.64, 1.2, frame='WoodOak', n=(1, 1), pane='WoodDark', y=.34), W(0, 3.05, .8, .9, **s)], 1: [W(-.9, .9, .9, 1., **s)], 3: [W(0, .9, .9, 1., **s)], 2: [W(0, .9, .9, 1., **s)]}, None, {0: g, 2: g}, t=.35)
        if not far[0]: [bx((.05, .035, min(5., g(x)) - .02), (x, -2.415, .2 + g(x) / 2), mat='WoodDark', c=0, cuts=0) for x in (-2.8, 2.8, -.78, .78)]; [bx((.05, .035, g(x) - 2.35), (x, -2.415, .2 + (g(x) + 2.35) / 2), mat='WoodDark', c=0, cuts=0) for x in np.linspace(-2.4, 2.4, 13) if abs(x) > .5]
        for x in (-1.8, 1.8):
            with at((x, 0, 0)): bx((1.95, .7, .08), (0, -2.7, 1.13), mat='WoodOak', c=.015, cuts=1); [bm((q, -2.45, .6), (q, -2.98, 1.08), .07, .07, 'WoodDark', cuts=0) for q in (-.8, .8)]; bx((1.75, 1.15, .05), (0, -2.95, 2.55), (-14, 0, 0), 'WoodPainted@main', c=.012, cuts=1); [bx((.09, 1.1, .04), (q, -2.95, 2.59), (-14, 0, 0), 'WoodPainted@trim', c=.008, cuts=0) for q in (-.8, 0, .8)]; [rod([(q, -2.98, 1.17), (q, -3.4, 2.41)], .018, 6, 'WoodPale') for q in (-.82, .82)]; goods('pots', 1.7, .3, 1.17, -2.88); goods('pots', 1.6, .2, 1.17, -2.62)
        [bx((1.55, .22, .04), (x, -2.12, z), mat='WoodOak', c=0, cuts=0) for x in (-1.8, 1.8) for z in (1.62, 1.95)]; [goods('pots', 1.4, .05, z + .02, -2.14, x) for x in (-1.8, 1.8) for z in (1.62,)]
        roof(6., 4.8, 2.95, 3.05, 'RoofShingle', 'y', over=.45, side_=.55, sag=.05, col=.3, row=.42); chimney(2.4, .85, 3.0, 3.1, .65, .65, 'StoneRubble', 'StoneRough', 0); sign((.0, -2.95, 5.2), jug); lamp((.95, -2.45, 2.55)); [pot((x, -3.0, 0), r, r * 2.6, 'Terracotta') for x, r in ((2.95, .22), (2.55, .15), (-2.95, .2))]
    HouseRooms.make('Shop', v)
def forge_(x, y):
    with at((x, y, 0)): core(1.5, 1.1, .85, mat='Brick', rough=.005, seg=.6); bx((1.6, 1.2, .1), (0, 0, .88), mat='StoneCut', c=.02, cuts=0, end='StoneCut'); lat([(0, .93), (.38, .93), (.2, 1.06), (0, 1.1)], 10, mat='Ember', wob=.1); mound(.5, .4, .14, (.05, 0, .92), 'Coal', 3, 10); mark('fire', (0, 0, 1.1)); mark('light', (0, 0, 1.4)); [rod([(-.6 + .1 * i, -.62, .95), (-.35 + .1 * i, .0, 1.02)], .012, 5, 'Iron') for i in range(2)]; core(1.5, 1.05, 1.0, (0, 0, 1.95), 'Brick', .7, .6, rough=.004, seg=.5, caps=(True, True)); [bx((.14, .14, 1.05), (s * .65, .42, 1.42), mat='Iron', cuts=0) for s in (-1, 1)]
def anvil(x, y):
    with at((x, y, 0)): log((0, 0, 0), (0, 0, .5), .24, .22, 'BarkOak', 10, n=1); bx((.3, .18, .08), (0, 0, .54), mat='Iron', c=.015, cuts=0); bx((.16, .1, .12), (0, 0, .63), mat='Iron', c=.01, cuts=0); bx((.42, .15, .12), (0, 0, .74), mat='Iron', c=.012, cuts=0); lat([(.055, 0), (.045, .1), (.01, .24), (0, .24)], 8, (-.2, 0, .755), (0, -90, 0), 'Iron')
def Smithy(v):
    def horseshoe(): rod([(.1 * math.cos(a), 0, .1 * math.sin(a) * 1.15 + .0) for a in [math.radians(-55 + 290 * i / 10) for i in range(11)]], .026, 6, 'Iron')
    if v == 1: # a stone house with an open hall
        s = dict(frame='WoodDark', n=(2, 2), sill='StoneCut', head='WoodDark'); core(8.8, 5.6, .12, mat='StoneRough', rough=.02, seg=.8)
        with at((-2.6, 0, 0)): g = slope(5.2, 2.7, 3.); body(3.4, 5.2, .1, 2.7, 'StoneBlocks', {1: [D(1.05, 2.15, 1.2, 0, mat='WoodDark')], 0: [W(-.6, .9, .9, 1.1, **s), W(.85, .9, .5, 1.1, **s)], 3: [W(-1.2, .9, .8, 1., **s), W(0, 3., .7, .8, **s)], 2: [W(0, .9, .8, 1., **s)]}, None, {1: g, 3: g}, t=.22); quoins(3.4, 5.2, 2.6, .1, 'StoneRough', .45, .3)
        with at((1.75, 2.5, .1)): wall(5.3, 2.7, mat='StoneBlocks')
        with at((1.75, 2.62, .1), (0, 0, 180)): wall(5.3, 2.7, mat='StoneBlocks')
        with at((4.4, .935, .1), (0, 0, 90)): wall(3.37, 2.7, mat='StoneBlocks') # up to the outer face of the wall behind: no slit at the corner
        with at((4.2, .9, .1), (0, 0, -90)): wall(3.3, 2.7, mat='StoneBlocks')
        bx((.2, .3, 2.7), (4.3, -.75, 1.45), mat='StoneRough', c=.02, cuts=0)
        with at((4.4, 0, 0)):
            g = slope(5.2, 0, 3.)
            with at((0, 0, 2.8), (0, 0, 90)): wall(5.2, 3., [], 'WoodOld', g); timber(5.2, 3., top=g, style='/', mid=.9)
            with at((-.2, 0, 2.8), (0, 0, -90)): wall(5.2, 3., [], 'WoodOld', g) # the same gable as seen from the open hall
            bm((-.1, -2.6, 2.8), (-.1, -.6, 2.8), .24, .2, 'WoodDark', cuts=1) # and the beam under it where no wall stands
        [bm((x, -2.5, .1), (x, -2.5, 2.75), .2, .2, 'WoodDark', c=.025, cuts=1) for x in (-.75, 1.85, 4.3)]; bm((-.9, -2.5, 2.8), (4.5, -2.5, 2.8), .22, .2, 'WoodDark', cuts=1); [bm((x + s * .12, -2.5, 2.05), (x + s * .75, -2.5, 2.72), .13, .13, 'WoodDark', cuts=0) for x, q in ((-.75, (1,)), (1.85, (-1, 1)), (4.3, (-1,))) for s in q]
        quad([(-.9, -2.6, .13), (4.3, -2.6, .13), (4.3, 2.5, .13), (-.9, 2.5, .13)], 'Flagstones'); roof(8.7, 5.2, 2.8, 3., 'RoofSlate', 'x', over=.42, side_=.3); forge_(1.8, 1.6); chimney(1.8, 1.6, 2.85, 4.05, .8, .7, 'Brick', pots=1); anvil(1.4, -.6)
        with at((3.3, 1.5, .1)): bx((1.4, .6, .07), (0, .3, .85), mat='WoodOak', cuts=1); [bx((.1, .1, .82), (a, b, .41), mat='WoodDark', cuts=0) for a in (-.6, .6) for b in (.1, .5)]; [rod([(-.5 + .22 * i, .95, 1.35), (-.5 + .22 * i, .95, 1.8)], .014, 5, 'Iron') for i in range(5)]
        [ring(.3 + .05 * i, .03, (4.0, -1.2 - .3 * i, .4), (0, 80, 0), 'Iron', 14, 5) for i in range(2)]; bucket((.55, -1.2, .1), .2, .4, fill='Works_Water'); sign((-.95, -2.6, 2.75), horseshoe); 
        marks[:] = [m for m in marks if m[0] != 'door'] + [('door', (1.0, -3.0, .1))]; bench(-2.6, -2.95, 1.6); [barrel((-4.0, -2.95, 0), .24, .65)]; lamp((-.78, -2.62, 2.45), arm=.25)
    if v == 2: # open wood with a chimney in the middle
        core(7.0, 6.0, .14, mat='StoneRubble', rough=.02, seg=.8); quad([(-3.4, -2.9, .15), (3.4, -2.9, .15), (3.4, 2.9, .15), (-3.4, 2.9, .15)], 'Cobbles')
        P = [(x, y) for x in (-3.2, 0, 3.2) for y in (-2.7, 0, 2.7) if not (x == 0 and y == 0) and not (x == 0 and y == -2.7)]
        for x, y in P: bm((x, y, .3), (x, y, 2.75), .24, .24, 'WoodOak', c=.03, cuts=1); blk((.45, .45, .32), (x, y, .16), mat='StoneCut', c=.03)
        [bm((-3.4, y, 2.83), (3.4, y, 2.83), .2, .22, 'WoodOak', cuts=1) for y in (-2.7, 2.7)]; [bm((x, -2.9, 2.85), (x, 2.9, 2.85), .2, .2, 'WoodOak', cuts=1) for x in (-3.2, 0, 3.2)]; [bm((x, y, 2.05), (x + s * .6, y, 2.72), .13, .13, 'WoodOak', cuts=0) for x, s in ((-3.2, 1), (3.2, -1)) for y in (-2.7, 2.7)]
        [bx((6.2, .06, .24), (0, 2.7, .55 + .27 * i), mat='WoodOld', cuts=2) for i in range(6)]; [bx((.06, 2.4, .24), (-3.2, 1.35, .55 + .27 * i), mat='WoodOld', cuts=1) for i in range(6)]; hiproof(6.6, 5.6, 2.95, 2.4, 'RoofShingle', .55, 1.4, col=.3, row=.42, tip=False)
        forge_(0, .7); chimney(0, .7, 2.6, 3.7, .8, .8, 'Brick', pots=0); anvil(-1.0, -1.0); bucket((1.3, -.4, .14), .22, .42, fill='Works_Water'); quad([(-3.2, -2.7, 2.93), (-3.2, 2.7, 2.93), (3.2, 2.7, 2.93), (3.2, -2.7, 2.93)], 'WoodOld')
        with at((-2.3, 2.2, .14)): bx((1.5, .55, .07), (0, 0, .85), mat='WoodOak', cuts=1); [bx((.1, .1, .82), (a, b, .41), mat='WoodDark', cuts=0) for a in (-.6, .6) for b in (-.2, .2)]
        with at((2.5, 1.8, .14)): crate((.9, .7, .5), (0, 0, 0), fill=None) if not far[0] else 0; [rk(.16, (rnd(-.3, .3), rnd(-.2, .2), .3), mat='Coal', tris=60) for _ in range(9)]
        [ring(.32, .03, (3.1, -.9 + .3 * i, .5), (0, 78, 0), 'Iron', 14, 5) for i in range(3)]; sign((3.2, -2.8, 2.6), horseshoe); lamp((-3.2, -2.82, 2.5), arm=.25); mark('door', (0, -3.3, .1))
    HouseRooms.make('Smithy', v)
def Temple(v):
    def token(r): ring(r, r * .09, (0, 0, 0), (90, 0, 0), 'Gold', 24, 6); [rod(curve([(r * .2 * math.cos(a), 0, r * .2 * math.sin(a)), (r * .55 * math.cos(a + .35), 0, r * .55 * math.sin(a + .35)), (r * .8 * math.cos(a + .1), 0, r * .8 * math.sin(a + .1))], 3), [r * .02, r * .05, r * .08, r * .09, r * .08, r * .05, r * .02], 6, 'Gold') for a in [math.tau * i / 5 for i in range(5)]]; ball(r * .16, (0, 0, 0), 'Gold', 8)
    def col(x, y, z, h, r=.3, sides=16, mat='Marble'): blk((r * 2.6, r * 2.6, .14), (x, y, z + .07), mat=mat, rough=.0, c=.015); lat([(r * 1.25, .14), (r * 1.28, .2), (r * 1.05, .3), (r, .34), (r * 1.01, h * .4), (r * .84, h - .42), (r * .9, h - .4), (r * .88, h - .36), (r * 1.2, h - .2), (r * 1.25, h - .16)], sides, (x, y, z), mat=mat, angle=35); bx((r * 2.8, r * 2.8, .16), (x, y, z + h - .08), mat=mat, c=.015, cuts=0)
    if v == 1:
        for i in range(4): bx((8.4 - .55 * i, 10. - .55 * i, .22), (0, 0, .11 + .22 * i), mat='Marble', c=.02, cuts=0, end='Marble', wear=0)
        z = .88; [col(x, y, z, 4.2) for x, y in [(x, y) for x in (-2.7, -.95, .95, 2.7) for y in (-4.0,)] + [(x, y) for x in (-2.7, 2.7) for y in (-2.2, -.4, 1.4, 3.2)]]
        with at((0, .65, 0)): body(4.4, 5.2, z, 4.2, 'Plaster', {0: [D(1.6, 2.9, mat='Bronze', pair=True, iron='Gold')], 1: [W(-1.2, 2.2, .5, 1.2, frame='Bronze'), W(1.2, 2.2, .5, 1.2, frame='Bronze')], 3: [W(-1.2, 2.2, .5, 1.2, frame='Bronze'), W(1.2, 2.2, .5, 1.2, frame='Bronze')]}, t=.25); [bx((.26, .2, 3.1), (s * .95, -2.64, z + 1.55), mat='Marble', c=.02, cuts=0) for s in (-1, 1)]; bx((2.5, .34, .26), (0, -2.68, z + 3.12), mat='Marble', c=.03, cuts=0)
        z += 4.2; bx((6.4, 8.4, .5), (0, -.35, z + .25), mat='Marble', c=.02, cuts=0, end='Marble', wear=0); bx((6.44, 8.44, .1), (0, -.35, z + .3), mat='MarbleDark', c=0, cuts=0, end='MarbleDark', wear=0); bx((6.9, 8.9, .16), (0, -.35, z + .58), mat='Marble', c=.03, cuts=0, end='Marble', wear=0)
        with at((0, -.35, 0)):
            roof(6.6, 8.3, z + .66, 1.55, 'RoofTile', 'y', over=.15, side_=.3, sag=0, mat='Marble', rafters=False, col=.4); [prism([(-3.3, z + .64), (3.3, z + .64), (0, z + 2.2)], .12, mat='Plaster', p=(0, y, 0)) for y in (-4.05, 4.05)]
            with at((0, -4.16, z + 1.18)): token(.42)
            [lat([(0, 0), (.16, 0), (.16, .1), (.06, .16), (.14, .34), (.1, .5), (0, .62)], 10, (x, -4.25, q), mat='Gold') for x, q in ((0, z + 2.32), (-3.4, z + .72), (3.4, z + .72))]
        for x in (-1.9, 1.9): lat([(0, 0), (.3, 0), (.3, .1), (.12, .2), (.1, .8), (.16, .9), (.36, 1.05), (.38, 1.12), (.3, 1.1), (0, .98)], 12, (x, -4.6, .44), mat='Bronze'); lat([(0, 0), (.22, .02), (.16, .1), (0, .14)], 9, (x, -4.6, 1.44), mat='Ember', wob=.1)
        mark('light', (0, -4.4, 2.2)); marks[:] = [('door', (0, -3.0, .9)) if n == 'door' else (n, p) for n, p in marks]
    if v == 2: # a bud of stone: eight bent ribs hold a shell of scales
        for i in range(3): lat([(4.1 - .32 * i, 0), (4.1 - .32 * i, .2), (0, .2)], 16, (0, 0, .2 * i), mat='StoneCut', angle=30)
        z = .6; R = lambda t: 3.3 * math.cos(t * math.pi / 2) ** .8 + .12 * math.sin(math.pi * t); Z = lambda t: 4.0 + 4.6 * t; n = 8
        for i in range(n):
            with at(turn=(0, 0, 45 * i + 22.5)): # the ribs: out of the ground, outwards, and together at the top
                P = curve([(3.72, 0, .3), (3.95, 0, 1.6), (3.85, 0, 3.0), (R(0) + .1, 0, Z(0))], 3) + [(R(t) + .09, 0, Z(t)) for t in (.12, .25, .4, .55, .7, .83, .94)]; m = len(P); rod(P, [.21 - .13 * j / (m - 1) for j in range(m)], 8, 'StonePale'); lat([(.42, 0), (.42, .16), (.3, .26), (.27, .5), (0, .5)], 8, (3.72, 0, .2), mat='StoneCut', angle=35)
                lat([(0, 0), (.1, .02), (.17, .12), (.15, .14), (0, .1)], 9, (3.45, 0, 2.55), mat='Bronze'); bm((3.85, 0, 2.5), (3.4, 0, 2.55), .05, .05, 'Bronze', cuts=0); ball(.075, (3.45, 0, 2.7), 'Glow@light', 7)
                a, b = [(R(0) * math.cos(q), R(0) * math.sin(q)) for q in (0, math.pi / 4)] # pointed arches between them
                for k in range(0 if far[0] else 5):
                    for e in (0, 1): u0, u1 = [(q / 10 if not e else 1 - q / 10) for q in (k, k + 1)]; h = lambda u: 3.86 - 1.1 * abs(2 * u - 1) ** 2.4; g_ = lambda u: (R(0) * math.cos(u * math.pi / 4), R(0) * math.sin(u * math.pi / 4), h(u)); bm(g_(u0), g_(u1), .1, .14, 'StonePale', c=.015, cuts=0)
        lat([(R(0) - .12, 3.8), (R(0) + .1, 3.8), (R(0) + .16, 3.88), (R(0) + .1, 4.02), (R(0) - .1, 4.05)], 32, mat='StonePale', angle=35); lat([(2.05, 3.78), (R(0) - .1, 3.8)], 32, mat='WoodDark')
        rows = 4 if far[0] else 11; q = 16 if far[0] else 48
        for i in range(rows): # pointed scales, each row under the one above
            t0, t1 = i / rows, min(.985, (i + 1.35) / rows); V = []; sh = 2 if i % 2 else 0
            for j in range(q + 1): a = math.tau * j / q; tip = abs(((j + sh) % 4) - 2) / 2; t = t0 + (0 if far[0] else (tip - .5) * .5 / rows); t = max(0, t); V += [(math.cos(a), math.sin(a), t), (math.cos(a), math.sin(a), t1)]
            W_ = [((R(t) + (.07 if k % 2 == 0 else .0)) * c, (R(t) + (.07 if k % 2 == 0 else .0)) * s_, Z(t)) for k, (c, s_, t) in enumerate(V)]; F = [(2 * j, 2 * j + 2, 2 * j + 3, 2 * j + 1) for j in range(q)]; per = R(t0) * math.tau / q; add(W_, F, [(per * j, 0 if k in (0, 1) else .55) if k in (0, 3) else (per * (j + 1), 0 if k == 1 else .55) for j in range(q) for k in range(4)], 'Glaze@main' if i % 4 else 'Glaze@trim', 40.)
        lat([(R(.985) + .1, Z(.955)), (R(.985) + .16, Z(.975)), (.2, Z(1.) + .12), (.1, Z(1.) + .3), (.16, Z(1.) + .42), (.05, Z(1.) + .6), (0, Z(1.) + .62)], 12, mat='Gold', angle=40)
        with at((0, 0, Z(1.) + 1.08)): token(.42)
        # the round room inside, with a band of colored glaze
        lat([(2.05, z), (2.05, 3.8)], 28, mat='Plaster'); lat([(2.09, z), (2.09, z + .55), (2.05, z + .58)], 28, mat='StoneDark', angle=30); lat([(2.07, z + 2.42), (2.1, z + 2.45), (2.1, z + 2.75), (2.07, z + 2.78)], 28, mat='Glaze@accent', angle=30)
        with at((0, -2.12, z)): # a pointed door with two leaves
            P = [(.62, 0), (.62, 1.95), (.5, 2.3), (0, 2.68), (-.5, 2.3), (-.62, 1.95), (-.62, 0)]; Q = [(1., 0), (1., 1.95), (.74, 2.6), (0, 3.08), (-.74, 2.6), (-1., 1.95), (-1., 0)]; [prism([p, q, r_, t_], .34, mat='StonePale') for p, q, r_, t_ in zip(P, Q, Q[1:], P[1:])]; mark('door', (0, -1.0, 0))
            if not far[0]: cut_box(-.63, .63, -.05, .3, -.01, 2.72); opens.append(dict(kind='door', M=T[-1] @ Matrix.Translation((0, -.17, 0)), w=1.24, h=2.68, y=.17, arch=0, k={}, head=[(.6, 1.94), (.48, 2.27), (0, 2.64)]))
            for s in (-1, 1):
                with part(f'leaf{(s + 3) // 2}', (s * .61, 0, 0)) if not far[0] else at():
                    prism([(s * .001, .02), (s * .61, .02), (s * .61, 1.95), (s * .49, 2.29), (s * .001, 2.66)], .05, mat='WoodRed')
                    for t_ in (-1, 1): ring(.09, .014, (s * .13, t_ * .045, 1.15), (84, 0, 0), 'Gold', 12, 5); [bx((.5, .015, .07), (s * .34, t_ * .03, q_), mat='Bronze', c=.003, cuts=0) for q_ in (.35, 1.1, 1.85)]
        for a in (90, 180, 270, 45, 135, 225, 315):
            with at(turn=(0, 0, a)), at((0, -2.08, z + .95)): prism([(-.3, 0), (.3, 0), (.3, .7), (0, 1.15), (-.3, .7)], .12, mat='StonePale', c=.015); prism([(-.2, .1), (.2, .1), (.2, .66), (0, .95), (-.2, .66)], .02, mat='Works_Pane', p=(0, -.065, 0)); bx((.03, .02, .8), (0, -.08, .5), mat='Bronze', c=0, cuts=0); far[0] or opens.append(dict(kind='win', M=T[-1] @ Matrix.Translation((0, 0, .1)), w=.4, h=.84, y=.02, arch=0, k=dict(frame='Bronze', kind='cross', n=(2, 2), pane='Works_Pane', t=.04)))
        steps(3, 2.4, .6, .34, 'StoneCut', -3.75); mark('light', (0, -3.4, 2.8))
        for s in (-1, 1): core(.55, .4, 1.9, (s * 1.95, -4.5, 0), 'StoneRough', .32, .28, rough=.04, seg=.3); rod([(s * 1.95 + (.02 + .022 * k) * math.cos(k * .7), -4.72 + .03 * (k / 20), 1.25 + (.02 + .012 * k) * math.sin(k * .7)) for k in range(16)], .014, 5, 'Gold')
    HouseRooms.make('Temple', v)
def Barn(v):
    if v == 1: # red boards under a bent roof
        w, d, h = 7., 8., 3.; core(7.15, 8.15, .35, mat='StoneRubble', rough=.03, seg=.8); T = lambda x: h + (2.0 * (3.5 - abs(x)) / 1.3 if abs(x) > 2.2 else 2.0 + 1.3 * (2.2 - abs(x)) / 2.2)
        for k in (0, 2):
            with face(k, w, d, .33):
                P = [(-3.5, 0), (3.5, 0), (3.5, h), (2.2, h + 2.), (0, h + 3.3), (-2.2, h + 2.), (-3.5, h)]
                if far[0]: prism(P, .1, mat='WoodRed', p=(0, .05, 0)); continue
                for i in range(28):
                    a, b = -3.5 + .25 * i, -3.25 + .25 * i; q = max(.05, 0) 
                    for z0, z1 in ([(3.1, 9)] if k == 0 and abs((a + b) / 2) < 1.6 else [(0, 9)]):
                        if k == 0 and abs((a + b) / 2) < .55: z0, z1 = 3.1, 3.75; bm(((a + b) / 2, .02, z0), ((a + b) / 2, .02, z1), .245, .04, 'WoodRed', c=.004, cuts=0, wear=.003); z0, z1 = 5.0, 9
                        t1, t2 = min(z1, T(a + .004)), min(z1, T(b - .004)); prism([(a + .003, z0), (b - .003, z0), (b - .003, t2), (a + .003, t1)], .04 + rnd(0, .012), mat='WoodRed', p=(0, .02, 0), angle=20)
        for k in (1, 3):
            with face(k, w, d, .33): wall(d, h, mat='WoodRed') if far[0] else [bm((-d / 2 + .25 * i + .125, .02, 0), (-d / 2 + .25 * i + .125, .02, h), .244, .04 + rnd(0, .01), 'WoodRed', c=.004, cuts=1, wear=.003) for i in range(32)]; [bx((d, .08, .16), (0, -.02, z), mat='WoodPale', c=.01, cuts=1) for z in (.1, h - .1)]
        with at((0, -4.06, .33)): # doors with white crosses, two leaves that open to the yard
            for s in (-1, 1):
                with part(f'leaf{(s + 3) // 2}', (s * 1.55, -.03, 0)) if not far[0] else at(), at((s * .8, 0, 0)):
                    K = dict(c=.01, cuts=0); [bx((.19, .05, 3.0), (-.68 + .195 * i, .03, 1.52), mat='WoodRed', c=.004, cuts=1) for i in range(8)]
                    for t in (-1, 1): # both sides
                        [bx((.15, .05, 3.0), (q, .03 + t * .045, 1.52), mat='WoodPale', **K) for q in (-.69, .69)]; [bx((1.24, .05, .15), (0, .03 + t * .045, z), mat='WoodPale', **K) for z in (.1, 1.52, 2.94)]; [bm((-.62 * u, .03 + t * .04, a), (.62 * u, .03 + t * .04, b), .045, .13, 'WoodPale', **K) for u in (1, -1) for a, b in ((.17, 1.45), (2.87, 1.6))]; ring(.07, .013, (-s * .52, .03 + t * .085, 1.4), (84, 0, 0), 'Iron', 10, 5)
            [bx((.18, .1, 3.15), (s * 1.62, 0, 1.55), mat='WoodPale', c=.015, cuts=0) for s in (-1, 1)]; bx((3.5, .12, .2), (0, -.01, 3.12), mat='WoodPale', c=.015, cuts=0); bx((1.2, .03, 1.35), (0, .06, 4.38), mat='Coal', c=0, cuts=0) if far[0] else 0; [bx((.13, .09, 1.4), (s * .62, 0, 4.38), mat='WoodPale', c=.012, cuts=0) for s in (-1, 1)]; [bx((1.4, .09, .13), (0, 0, z), mat='WoodPale', c=.012, cuts=0) for z in (3.72, 5.06)]; [rk((.55, .4, .45), (x, .1, 3.78), mat='Hay', tris=60) for x in (-.3, .25)]; bm((0, .5, 6.0), (0, -1.2, 6.0), .16, .18, 'WoodDark', cuts=1); lat([(0, -.05), (.12, -.05), (.09, 0), (.12, .05), (0, .05)], 10, (0, -1.0, 5.75), (0, 90, 0), 'Iron'); rope([(.1, -1.0, 5.75), (.12, -1.0, 4.3)], .016)
        for s in (0, 1): # the bent roof
            with at((0, 0, .33), (0, 0, 180 * s)): e = .35; Y = d / 2 + .5; tiles((3.5 + e * .55, -Y, h - e * .85 + .08), (3.5 + e * .55, Y, h - e * .85 + .08), (2.2, Y, h + 2.08), (2.2, -Y, h + 2.08), 'RoofShingle', col=.34, row=.4); tiles((2.34, -Y, h + 2.02), (2.34, Y, h + 2.02), (0, Y, h + 3.4), (0, -Y, h + 3.4), 'RoofShingle', col=.34, row=.4); [bm(p, q, .06, .2, 'WoodPale', cuts=0) for y in (-Y, Y) for p, q in (((3.7, y, h - .22), (2.25, y, h + 2.04)), ((2.3, y, h + 2.02), (0, y, h + 3.38)))]
        bm((0, -4.55, 6.76), (0, 4.55, 6.76), .3, .1, 'WoodDark', cuts=1); lamp((1.95, -4.1, 3.0)); mound(.8, .6, .4, (-2.9, -4.4, 0), 'Hay'); mark('door', (0, -4.7, .1))
        if far[0]: return
        with within(): # stalls and tools below, hay above, where the hatch is
            z = .36; Z = 3.3; X, Y = 3.44, 3.94; e = 1.0; sol((7.1, 8.1, z), (0, 0, z / 2)); sol((3.4, .5, .18), (0, -4.3, .09)); [sol((t[0], t[1], 3.0), (t[2], t[3], 1.86)) for t in ((.12, 8.1, 3.51, 0), (.12, 8.1, -3.51, 0), (6.9, .12, 0, 4.0), (1.9, .12, 2.55, -4.0), (1.9, .12, -2.55, -4.0))]; G = [(-3.5, 3.36), (3.5, 3.36), (2.2, 5.33), (0, 6.63), (-2.2, 5.33)]; [poly_y(G, y, y + .12) for y in (-4.06, 3.94)]
            for s in (-1, 1): [hexa([(a, y_, za) if q == 0 else (b, y_, zb) for q, y_ in ((0, -4.2), (0, 4.2), (1, 4.2), (1, -4.2))][::s] + [(a, y_, za + .15) if q == 0 else (b, y_, zb + .15) for q, y_ in ((0, -4.2), (0, 4.2), (1, 4.2), (1, -4.2))][::s]) for a, b, za, zb in ((s * 3.5, s * 2.2, 3.3, 5.3), (s * 2.2, 0, 5.3, 6.6))]
            with on(0, z):
                grid(lambda x, y: (x, y, z), cuts(-X, X), cuts(-Y, Y), (0, 0, 1), 'WoodOld'); [bx((7.0, .16, .02), (0, y, .345), mat='WoodDark', c=0, cuts=0) for y in ()]
                for y in (-3.8, -1.35, e, 3.8): # frames of posts and beams
                    for s in (-1, 1): bm((s * 3.3, y, z), (s * 3.3, y, 3.32), .2, .2, 'WoodDark', c=.02, cuts=1); y == 3.8 or post(s * 1.75, y, z, 3.02, .2, braces=(90 if y < 0 else 270, 0 if s < 0 else 180) if y != -3.8 else ()); bm((s * 3.3, y, 2.3), (s * 2.4, y, 3.02), .12, .12, 'WoodDark', cuts=0)
                for s in (-1, 1): bm((s * 3.36, -3.9, 1.7), (s * 3.36, 3.9, 1.7), .1, .16, 'WoodDark', cuts=1); [bm((s * 3.36, a, z + .1), (s * 3.36, b, 1.62), .09, .14, 'WoodDark', cuts=0) for a, b in ((-3.7, -1.45), (.9, -1.25), (1.1, 3.7))]
                bm((-3.4, 3.8, 1.7), (3.4, 3.8, 1.7), .1, .16, 'WoodDark', cuts=1)
                # two stalls, hay, straw on the ground
                boards((-3.35, 1.15), (-1.4, 1.15), z, 1.35, 4); boards((-1.4, 2.65), (-1.4, 3.85), z, 1.35, 4); put('Trough', -2.95, 2.75, 90); straws(110, lambda: ((rnd(-3.3, -1.6), rnd(1.3, 3.8), z), (rnd(-1, 1), rnd(-1, 1), .12)), .3, .008); mound(.85, 1.2, .07, (-2.4, 2.5, z), 'Straw', 3, 14)
                mound(1.25, 1.05, 1.7, (2.15, 2.85, z), 'Hay', 6, 18, rough=.12, power=1.9); straws(70, lambda: ((2.15 + rnd(-.9, .9), 2.85 + rnd(-.8, .8), z + rnd(.5, 1.2)), (rnd(-1, 1), rnd(-1, .3), .6)), .3); hexa([(1.1, 1.95, z), (3.3, 1.95, z), (3.3, 3.8, z), (1.1, 3.8, z), (1.6, 2.4, z + 1.55), (2.8, 2.4, z + 1.55), (2.8, 3.4, z + 1.55), (1.6, 3.4, z + 1.55)])
                straws(90, lambda: ((rnd(-1.4, 1.4), rnd(-3.7, 3.5), z), (rnd(-1, 1), rnd(-1, 1), .1)), .28, .007)
                put('ToolRack', 2.95, -2.55, -90); put('Workbench', 2.7, -.2, -90); put('Barrel', -3.0, -3.4); put('Sacks', -2.75, -2.2, 90); put('Crate', -2.85, -.75, 90); put('Wheelbarrow', -.6, 3.0, 20); put('WallLantern', -1.62, -1.35, 90, 2.2); put('WallLantern', 1.62, e, -90, 2.2); mark('light', (0, 2.2, 3.4))
            with on(1, Z):
                H = [(-3.42, 3.42, -3.92, e)]; planks((-3.42, -3.92, Z - .025), (3.42, -3.92, Z - .025), (3.42, e, Z - .025), (-3.42, e, Z - .025), 26, 'WoodOld', t=.05, wild=.6, cuts=0); [bx((.14, e + 3.9, .2), (x, (e - 3.92) / 2, Z - .15), mat='WoodDark', c=.012, cuts=1) for x in np.linspace(-3.0, 3.0, 8)]; [bx((6.8, .2, .2), (0, y, Z - .33), mat='WoodDark', c=.02, cuts=1) for y in (-3.8, -1.35, e - .08)]; sol((7.0, e + 4.0, .25), (0, (e - 4.0) / 2, Z - .125))
                L = 1.15; rail([(-2.65, e - .1, Z), (L - .45, e - .1, Z)], .95); rail([(L + .45, e - .1, Z), (2.65, e - .1, Z)], .95); sol((1.3, .12, 1.5), (0, -4.0, 4.75))
                for y in (-3.8, -1.35, e): [bm((s * 3.32, y, 3.3), (s * 2.12, y, 5.2), .15, .17, 'WoodDark', cuts=0) or bm((s * 2.14, y, 5.2), (0, y, 6.46), .15, .17, 'WoodDark', cuts=0) for s in (-1, 1)]; bm((-1.2, y, 5.72), (1.2, y, 5.72), .13, .15, 'WoodDark', cuts=0)
                for s in (-1, 1): # hay under the slopes
                    mound(.95, 1.65, 1.15, (s * 2.1, -2.15, Z), 'Straw', 6, 18, rough=.12, power=2.); hexa([(s * q - .0, y, h) for h, a, b, c, d in ((Z, 1.35, 3.0, -3.7, -.6), (Z + 1.0, 1.7, 2.5, -3.1, -1.2)) for q, y in (((a, c), (b, c), (b, d), (a, d)) if s > 0 else ((b, c), (a, c), (a, d), (b, d)))]); straws(60, lambda: ((s * (2.1 + rnd(-.7, .1)), -2.15 + rnd(-1.3, 1.3), Z + rnd(.3, .8)), (-s, rnd(-1, 1), .5)), .3)
                straws(70, lambda: ((rnd(-1.6, 1.6), rnd(-3.7, .7), Z), (rnd(-1, 1), rnd(-1, 1), .1)), .28, .007); put('Crate', -2.0, .15, 10); put('Basket', -1.2, -3.45); put('Bedroll', .75, -2.9, 0) ; lantern(0, -1.35, 5.62, .1)
                with at((0, 0, 0)): ladder_to(0, (L, e + .55, z), Z, 0, over=.95)
    if v == 2: # stone and straw
        s = dict(frame='WoodDark', kind='bars', n=(3, 1)); core(8.65, 6.15, .15, mat='StoneRough', rough=.03, seg=.8); g = slope(6., 2.9, 3.5)
        body(8.5, 6., .1, 2.9, 'StoneRubble', {0: [('door', 0, 0, 2.6, 2.75, dict(mat='WoodOld', style=1, y=.12, pair=True)), W(-3., 1.4, .5, .7, **s, head='WoodDark'), W(3., 1.4, .5, .7, **s, head='WoodDark')], 1: [W(0, 3.2, .9, 1.1, frame='WoodDark', pane='WoodOld'), W(-1.5, 1.3, .5, .7, **s), W(1.5, 1.3, .5, .7, **s)], 3: [W(0, 3.2, .9, 1.1, frame='WoodDark', pane='WoodOld')]}, None, {1: g, 3: g}, t=.35); quoins(8.5, 6., 2.7, .1, 'StoneRough', .55, .36, .36); bx((3.3, .35, .3), (0, -2.98, 2.95), mat='WoodDark', cuts=1)
        roof(8.5, 6., 3.0, 3.5, 'RoofThatch', 'x', over=.55, side_=.45, sag=.2, t=.34); [wheel(.5, .07, 8, p=(x, -3.15, .5), turn=(0, 12, 90)) for x in (2.2,)]; mound(1., .7, .55, (-2.6, -3.4, 0), 'Hay'); straws(40, lambda: ((-2.6 + rnd(-.9, .9), -3.4 + rnd(-.6, .4), .2), (0, -.3, 1)), .3); [barrel((3.3, -3.3, 0), .26, .7)]; lamp((1.6, -3.0, 2.6))
        HouseRooms.make('Barn', 2)
def TowerHouse(v):
    def around(R, z, a, f):
        with at(turn=(0, 0, a)), at((0, -R, z)): f()
    def slit(w=.5, h=1.1, mat='StonePale', arch=True, **k): bx((w + .3, .16, h + .2), (0, .0, h / 2), mat=mat, c=.03, cuts=0) if not arch else prism([(-w / 2 - .15, -.1), (w / 2 + .15, -.1)] + [((w / 2 + .15) * math.cos(a), h - w / 2 + (w / 2 + .15) * math.sin(a)) for a in [math.pi * i / 8 for i in range(9)]], .16, mat=mat, c=.02); win(0, 0, w, h, k.pop('frame', 'WoodDark'), y=-.09, arch=w / 2 if arch else 0, n=(2, 3), **k)
    if v == 1: # round, of stone, with a pointed roof
        lat([(3.35, 0), (3.3, .5), (3.1, .7)], 24, mat='StoneRough', wob=.01); lat([(3.1, .6), (2.95, 2.5), (2.85, 5.), (2.8, 7.4)], 24, mat='StoneBlocks', wob=.004); [lat([(r, z), (r + .12, z + .03), (r + .12, z + .2), (r, z + .24)], 24, mat='StonePale', angle=30) for z, r in ((3.6, 2.9), (6.6, 2.8))]
        for i in range(0 if far[0] else 18):
            with at(turn=(0, 0, 20 * i)): prism([(0, 0), (.42, .4), (.42, .55), (0, .55)], .22, mat='StonePale', p=(0, -2.75, 7.05), turn=(0, 0, -90))
        lat([(2.8, 7.4), (3.25, 7.6), (3.25, 9.3), (3.1, 9.35)], 24, mat='StoneBlocks', angle=40); lat([(3.9, 9.05), (3.62, 9.3), (3.0, 10.3), (2.0, 12.), (.9, 14.), (.06, 15.6)], 24, mat='RoofSlate', angle=80); lat([(3.1, 9.2), (3.88, 9.03)], 24, mat='WoodOld'); lat([(3.85, 9.0), (3.93, 9.0), (3.93, 9.1), (3.85, 9.1)], 24, mat='WoodDark', angle=30)
        if not far[0]: [lat([(r + .02, z), (r + .09, z - .01), (r + .02, z + .12)], 24, mat='RoofSlate', angle=30) for r, z in ((3.29, 9.8), (2.8, 10.6), (2.3, 11.45), (1.8, 12.35), (1.35, 13.2), (.85, 14.1), (.45, 14.85))]
        lat([(0, 0), (.12, 0), (.14, .1), (.06, .2), (.1, .32), (.05, .42), (.02, .9), (0, .92)], 8, (0, 0, 15.5), mat='Gold'); prism([(0, 0), (.9, .16), (.75, .3), (.9, .5), (0, .46)], .02, mat='Cloth@accent', p=(.02, 0, 15.85))
        with at((0, -3.02, .5)): bx((1.75, .5, 2.75), (0, .1, 1.35), mat='StonePale', c=.04, cuts=1, end='StonePale')
        with at((0, -3.17, .5)): far[0] or cut_box(-.6, .6, -.2, .75, 0, 2.4); wall(1.3, 2.45, [(-.6, .6, 0, 2.4)], 'StonePale', t=.1); archfill(0, 1.8, .6, 'StonePale', .08); door(0, 1.2, 2.4, 'WoodOak', y=.12, arch=.6, style=2); archstones(.62, .24, .2, (0, -.02, 1.8), 9, 'StoneCut')
        steps(3, 1.8, .5, .32, y=-3.15)
        for a, z, R in ((50, 1.9, 3.0), (-60, 2.2, 2.98), (0, 4.4, 2.87), (75, 4.9, 2.86), (-80, 4.4, 2.87), (180, 4.4, 2.87), (-35, 5.4, 2.84)): around(R, z, a, slit)
        for a in range(0, 360, 60): around(3.25, 8.1, a, lambda: slit(.6, .95, 'StonePale', False, shut='WoodPainted@accent'))
        lamp((.95, -3.05, 2.6)); around(3.15, 0, 60, lambda: bush(0, -.2, .35)); around(3.15, 0, -50, lambda: bush(0, -.2, .3)); chimney(1.5, 1.5, 11.0, 2.4, .55, .55, 'StoneBlocks', 'StonePale', 1)
        if far[0]: return
        with within(): # below: the kitchen; then a bedroom; under the roof somebody watches the stars
            R = 2.48; sol((1.75, .5, .5), (0, -3.0, .25)); round_room(0, R, (.51, 3.7), .55, mat='StoneBlocks', floor='Flagstones', up=(-180, -78.75), beams=5, z_solid=(0, 3.95)); turning(0, .51, 3.95, -50, -180, 1.5, R)
            with on(0): hearth(polar(R - .02, 128), 128 + 180, .51, 3.7, 1.5, .75, 'StoneRough', open_=(.85, .85)); x, y = polar(1.7, 36); put('Table', x, y, 36); x, y = polar(.67, 27); put('Stool', x, y, 36); put('Stool', .15, .75, 0); around_wall('Cupboard', 86, R); around_wall('Barrel', -152, R); around_wall('Sacks', 172, R); around_wall('WallLantern', 32, R, z=2.2)
            round_room(1, R, (3.95, 7.25), .4, hole=(-180, -78.75), up=(22.5, 123.75), beams=5, z_solid=(3.95, 7.5)); turning(1, 3.95, 7.5, 140, 22.5, 1.5, R)
            with on(1): x, y = polar(1.42, -24); put('Bed', x, y, -24 + 270); around_wall('Chest', 38, R); put('Rug', .3, -.45); around_wall('WallLantern', 64, R, z=5.75); mark('light', (0, 0, 6.2)); A = [i * 11.25 for i in range(-16, -6)]; Q = [(*polar(1.46, a), 3.95) for a in A]; rail(Q, .92, post=.8); rail([Q[-1], (*polar(R - .06, -78.75), 3.95)], .92, ends=(False, True))
            R2 = 2.92; round_room(2, R2, (7.5, 9.25), .33, mat='PlasterOld', hole=(22.5, 123.75), cap=False, z_solid=(7.5, 9.3))
            with on(2):
                lat([(.05, 15.2), (.72, 14.), (1.8, 12.), (2.78, 10.3), (3.3, 9.45), (3.12, 9.2), (R2 - .01, 9.24)], 24, mat='WoodOld', angle=60); Q = [(*polar(1.46, a), 7.5) for a in [22.5 + 11.25 * i for i in range(10)]]; rail(Q, .92, post=.8); rail([(*polar(R - .06, 123.75), 7.5), Q[-1]], .92, ends=(True, False)); HouseRooms.slab_ring(R - .02, R2 + .1, 22.5, 123.75, 7.25, 7.5)
                for i in range(8): a = 45 * i + 22.5; bm((*polar(3.2, a), 9.4), (*polar(.4, a), 14.5), .13, .16, 'WoodDark', c=.012, cuts=0)
                for a in (22.5, 112.5): bm((*polar(3.0, a), 9.95), (*polar(3.0, a + 180), 9.95), .16, .18, 'WoodDark', c=.015, cuts=1)
                lantern(0, 0, 9.9, .1); cone(3.1, 9.5, .72, 13.9); around_wall('Desk', -95, R2, out=.05); x, y = polar(1.5, -95); put('Chair', x, y, -95); around_wall('Shelf', -42, R2); around_wall('Shelf', -150, R2); x, y = polar(2.35, 150); put('Globe', x, y); put('Rug', -.45, .1); put('Armchair', -.1, 2.1, 0)
                for i in range(12): p, q, u, v = polar(3.0, 30 * i), polar(3.0, 30 * i + 30), polar(.9, 30 * i + 30), polar(.9, 30 * i); hexa([(*p, 9.3), (*q, 9.3), (*u, 13.6), (*v, 13.6), (*p, 9.45), (*q, 9.45), (*u, 13.8), (*v, 13.8)])
    if v == 2: # square, stone below, timber on top
        core(4.9, 4.9, .4, mat='StoneRough', rough=.03, seg=.7); body(4.5, 4.5, .3, 6.6, 'StoneBlocks', {0: [D(1.2, 2.4, arch=.6, stones='StonePale', mat='WoodDark'), W(0, 4.15, .7, 1.5, arch=.35, stones='StonePale', frame='WoodDark')], 1: [W(-.9, 1.7, .5, 1., frame='WoodDark', head='StonePale'), W(.6, 4.5, .5, 1., frame='WoodDark', head='StonePale')], 3: [W(.9, 1.5, .5, 1., frame='WoodDark', head='StonePale'), W(-1., 4.2, .5, 1., frame='WoodDark', head='StonePale')], 2: [W(0, 4.3, .5, 1., frame='WoodDark', head='StonePale')]}, t=.26); quoins(4.5, 4.5, 6.4, .4, 'StonePale', .55, .36, .4)
        for k in range(4):
            with face(k, 4.5, 4.5): joists(5.2, -.05, 6.82, 7, .55, s=.18); [bm((x, -.0, 6.0), (x, -.45, 6.75), .15, .15, 'WoodDark', cuts=0) for x in (-1.9, 0, 1.9)]
        quad([(-2.75, -2.75, 6.92), (-2.75, 2.75, 6.92), (2.75, 2.75, 6.92), (2.75, -2.75, 6.92)], 'WoodOld'); s = dict(frame='WoodDark', n=(2, 3)); body(5.5, 5.5, 6.9, 2.4, 'PlasterOld', {k: [W(-1.3, .85, .8, 1.1, **s, box=k == 0), W(1.3, .85, .8, 1.1, **s, box=k == 0)] for k in range(4)}, dict(style='X')); hiproof(5.5, 5.5, 9.3, 3.9, 'RoofTile', .5, 0); dormer(0, -2.4, 9.75, 1.2, 1., 1.8, 'PlasterOld', 'RoofTile', .55, dict(frame='WoodDark', n=(2, 2)))
        chimney(1.3, 1.2, 10.4, 2.6, .6, .6, 'Brick', pots=1); steps(2, 1.7, .4, y=-2.45); lamp((.95, -2.27, 2.5)); [barrel((-1.8, -2.75, 0), .27, .75), barrel((-1.2, -2.85, 0), .22, .6)]; bush(1.8, -2.7, .3); HouseRooms.make('TowerHouse', 2)
    if v == 3: # the crooked house of somebody who reads at night
        lat([(2.85, 0), (2.75, .4), (2.5, .8)], 20, mat='StoneMossy', wob=.02); R = [(2.5, .6, 0, 0), (2.42, 2.2, 0, 0), (2.32, 3.8, .02, 0), (2.36, 5.3, .06, 0)]; n = 22; loft([[(r * math.cos(math.tau * i / n) + x, r * math.sin(math.tau * i / n) + y, z) for i in range(n)] for r, z, x, y in R], 'StoneRubble', (False, True))
        cx = 0.; lat([(2.3, 5.15), (2.85, 5.6), (2.9, 5.65)], 18, (cx, 0, 0), mat='WoodDark', angle=30); lat([(2.85, 5.62), (2.8, 7.7)], 18, (cx, 0, 0), mat='PlasterOld')
        for i in range(0 if far[0] else 18): a = math.tau * i / 18; c, s = math.cos(a), math.sin(a); bm((cx + 2.85 * c, 2.85 * s, 5.62), (cx + 2.81 * c, 2.81 * s, 7.7), .13, .13, 'WoodDark', c=.01, cuts=0); bm((cx + 2.32 * c, 2.32 * s, 4.7), (cx + 2.75 * c, 2.75 * s, 5.5), .12, .12, 'WoodDark', cuts=0) if i % 2 and abs(a) > .6 and a < 5.7 else 0
        [lat([(2.79, z), (2.91, z), (2.91, z + .14), (2.79, z + .14)], 18, (cx, 0, 0), mat='WoodDark', angle=30) for z in (5.62, 6.5, 7.56)]; [bm((cx + 2.85 * math.cos(a), 2.85 * math.sin(a), 5.75), (cx + 2.83 * math.cos(b), 2.83 * math.sin(b), 6.5), .1, .1, 'WoodDark', cuts=0) for a, b in [(math.tau * i / 18, math.tau * (i + (1 if i % 2 else -1)) / 18) for i in range(1, 18, 4)]]
        # the roof bends and ends in a crook
        n = 18; P = [(3.5, 7.35, cx, 0), (3.0, 7.75, cx, 0), (2.2, 9., cx + .02, 0), (1.45, 10.4, cx + .15, 0), (.8, 11.8, cx + .45, 0), (.42, 12.9, cx + .95, 0), (.16, 13.5, cx + 1.55, 0), (.03, 13.55, cx + 1.95, 0)]; loft([[(r * math.cos(math.tau * i / n) + x + (z - 7) * 0, r * math.sin(math.tau * i / n) + y, z - (r * math.cos(math.tau * i / n) * .55 if k > 4 else 0)) for i in range(n)] for k, (r, z, x, y) in enumerate(P)], 'RoofShingle', (False, True), angle=80); lat([(2.75, 7.62), (3.5, 7.35)], 18, (cx, 0, 0), mat='WoodOld'); [lat([(r + .0, z), (r + .07, z - .02), (r - .02, z + .12)], 18, (x, 0, 0), mat='WoodDark', angle=30) for r, z, x in ((2.65, 8.3, cx), (2.18, 9.05, cx + .02), (1.8, 9.75, cx + .08), (1.43, 10.45, cx + .16))]
        rod([(cx + 1.95, 0, 13.5), (cx + 1.95, 0, 13.0)], .008, 4, 'Iron'); [rod([(cx + 1.95 + .16 * math.cos(math.tau * i / 5 * 1 + .3), 0, 12.8 + .16 * math.sin(math.tau * i / 5 + .3)) for i in (0, 1, 2, 3, 4)], .02, 5, 'Gold', closed=True)] if not far[0] else 0
        with at((cx, -.0, 0)):
            def cased(): # the wall is round and the window flat: boards close what is open between them
                win(0, -.02, .75, .78, 'WoodDark', y=-.06, n=(2, 2))
                if not far[0]: [bx((.08, .3, .96), (s * .415, .04, .37), mat='WoodDark', c=.01, cuts=0) for s in (-1, 1)]; bx((.91, .3, .08), (0, .04, .8), mat='WoodDark', c=.01, cuts=0); bx((.99, .34, .08), (0, .02, -.06), mat='WoodDark', c=.012, cuts=0)
            for a in (-20, 45, 100, 170, -70, -125): around(2.87, 6.7, a, cased)
        for a, z, r in ((105, 1.5, 2.45), (-48, 1.5, 2.45), (150, 3.85, 2.34), (-130, 3.6, 2.35)): around(r, z, a, lambda: slit(.5, .95, 'StoneRough'))
        with at((0, -2.47, .3)): prism([(-.92, 0), (.92, 0)] + [(.92 * math.cos(a), 1.8 + .92 * math.sin(a)) for a in [math.pi * i / 10 for i in range(11)]], .5, mat='StoneRough', c=.05)
        with at((0, -2.75, .3)): far[0] or cut_box(-.6, .6, -.1, .85, 0, 2.4); wall(1.3, 2.45, [(-.6, .6, 0, 2.4)], 'StoneRough', t=.1); archfill(0, 1.8, .6, 'StoneRough', .08); door(0, 1.2, 2.4, 'WoodPainted@main', y=.12, arch=.6, style=2)
        steps(2, 1.5, .3, .34, 'StoneRough', -2.72); lamp((1.0, -2.6, 2.3)); far[0] or sol((1.8, .6, .3), (0, -2.5, .15))
        # a room on the side, a rope with washing, a telescope
        with at((2.95, .1, 2.95)):
            [side(q, 1.9, 2.3, 0, 2.35, 'WoodOld', [W(0, .8, .7, .9, frame='WoodDark', n=(2, 2))]) for q in (0, 1)]; side(2, 1.9, 2.3, 0, 2.35, 'WoodOld'); quad([(-.95, -1.15, 0), (-.95, 1.15, 0), (.95, 1.15, 0), (.95, -1.15, 0)], 'WoodDark'); [bm((sx * .9, sy * 1.1, 0), (sx * .9, sy * 1.1, 2.35), .13, .13, 'WoodDark', cuts=0) for sx in (-1, 1) for sy in (-1, 1)]; [bm((.8, y, -.05), (-.6, y, -1.6), .15, .15, 'WoodDark', cuts=0) for y in (-.95, .95)]; [bx((.1, 2.3, .14), (.92, 0, z), mat='WoodDark', c=0, cuts=0) for z in (.07, 2.28)]
            tiles((-1.0, -1.4, 2.2), (1.25, -1.4, 2.2), (1.25, 0, 2.85), (-1.0, 0, 2.85), 'RoofShingle'); tiles((1.25, 1.4, 2.2), (-1.0, 1.4, 2.2), (-1.0, 0, 2.85), (1.25, 0, 2.85), 'RoofShingle'); prism([(-1.15, 2.33), (1.15, 2.33), (0, 2.85)], .05, mat='WoodOld', p=(.92, 0, 0), turn=(0, 0, 90))
        chimney(cx - 1.35, .9, 8.3, 2.6, .5, .5, 'Brick', pots=1); around(2.65, 0, 65, lambda: bush(0, -.1, .35)); around(2.65, 0, -60, lambda: bush(0, -.1, .4)); HouseRooms.make('TowerHouse', 3)

B = 'Buildings'; run({'House': (B, House, 8, True), 'Tavern': (B, Tavern, 3, True), 'Shop': (B, Shop, 3, True), 'Smithy': (B, Smithy, 2, True), 'Temple': (B, Temple, 2, True), 'Barn': (B, Barn, 2, True), 'TowerHouse': (B, TowerHouse, 3, True)})
