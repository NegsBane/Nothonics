"""Lonely towers and mills, to scale: every floor that shows a window can be reached by a stair.
Each is written four times: outside, _far, _inside (nodes floor0, floor1 …), _solid.  bash bl.sh Towers.py TowerFar_1 Mill [near far inside solid]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Climb import *

def put(kind, r, a, z, turn=None): return (f'put_{kind}', pol(r, a, z), facing(a) if turn is None else turn)
def greens(spots): return [] if P.far or P.kind != 'out' else [grass((x, y, 0), 7, .32, .16) for x, y in spots] if grass_material() else []

# ---------------------------------------------------------------- TowerFar
def lonely(n):
    def build():
        P.detail = 2; o = []; E = []; N = []
        if n == 1:  # the round watchtower: store, table, beds, and a platform under a pointed roof
            L = (.3, 3.3, 6.3, 9.3); Ro = line([(0, 3.32), (.5, 3.22), (1.1, 3.02), (8.4, 2.95), (8.95, 3.4), (9.3, 3.4)]); Ri = lambda z: 2.5; A0, A1 = 0, 125
            wins = [(180, .5, 1.6, 2.4, 0), (235, .5, 4.4, 5.35, 1), (-62, .5, 4.4, 5.35, 1), (65, .5, 5.0, 5.8, 1), (150, .5, 4.4, 5.35, 1), (-90, .5, 7.4, 8.3, 2), (180, .5, 7.4, 8.3, 2), (30, .5, 7.7, 8.4, 2)]
            round_wall(Ro, Ri, 0, 9.3, [(-90, 1.12, .3, 2.45, True)] + [(*w[:4], False) for w in wins], 'StoneBlocks', 'StoneRough', 'StoneRough', L[:3] + (9.1,), bands=(.5, 1.1, 8.4, 8.95)); round_windows(Ro, Ri, wins)
            with at((0, -3.18, .3)): frame(1.12, 2.15, .6)
            N.append(leaf('leaf1', 1.08, 2.12, (0, -2.52, .3))); doorstep(1.9, -3.95, -3.25, -2.6, .3)
            deck(L[0], 3.0, 0, m='Flagstones', under='StoneRough', thick=.25, joists=None)
            for k in (0, 1, 2): helix(A0, A1, L[k], L[k + 1], 1.5, 2.52, k, 'StoneRough' if k == 0 else 'WoodOak', thick=.16 if k == 0 else .06, sector=32.)
            for k in (1, 2): deck(L[k], 2.52, k, (13, A1, 1.5, 2.52)); guard(arc_(1.46, 13, A1), k, L[k])
            deck(L[3], 3.08, 'out', (13, A1, 1.5, 2.52), joists=None if P.far else 'WoodDark'); guard(arc_(1.46, 13, A1) if not P.far else [], 'out', L[3]); (guard([pol(1.46, 13), pol(2.52, 13)], 'out', L[3]), guard(arc_(2.58, 13, A1), 'out', L[3])) if not P.far else None
            turned([(3.4, 9.3), (3.4, 10.15), (3.05, 10.15), (3.05, 9.3)], D(24, 8), m='StoneBlocks', a0=0, soft=False); P.far or turned([(3.4, 9.2), (3.5, 9.24), (3.5, 9.4), (3.4, 9.44)], 24, m='StoneRough', a0=0, soft=False)
            for a, b in loop(around(30)): P.hit([pol(3.05, a, 9.1), pol(3.4, a, 9.1), pol(3.4, b, 9.1), pol(3.05, b, 9.1)], [pol(3.05, a, 10.4), pol(3.4, a, 10.4), pol(3.4, b, 10.4), pol(3.05, b, 10.4)])
            for i in range(D(12, 8)): a = (i + .5) / D(12, 8) * math.tau; box((.95 if not P.far else 1.3, .34, .5), (3.225 * math.cos(a), 3.225 * math.sin(a), 10.15), (0, 0, math.degrees(a) + 90), 'StoneBlocks', top=(.96, .9))
            for i in range(D(24, 0)): a = (i + .5) / 24 * math.tau; box((.26, .5, .42), (3.12 * math.cos(a), 3.12 * math.sin(a), 8.62), (0, 0, math.degrees(a) + 90), 'StoneRough', floor=True)
            with touch(): [beam(pol(2.86, 30 + 60 * i, 9.28), pol(2.86, 30 + 60 * i, 12.0), .17, 'WoodDark') for i in range(6)]
            [beam(pol(2.86, 30 + 60 * i, 11.92), pol(2.86, 90 + 60 * i, 11.92), .16, 'WoodDark') for i in range(6)]; P.far or [beam(pol(2.86, 30 + 60 * i, 11.2), pol(2.86, 30 + 60 * i + s * 15, 11.85), .1, 'WoodDark') for i in range(6) for s in (-1, 1)]
            cone([(3.75, 11.72), (3.0, 12.15), (1.4, 13.6), (0, 15.3)], D(24, 8), 'out'); rod((0, 0, 15.2), (0, 0, 16.2), .035, 'Iron', D(5, 3), tip=.12); banner((0, 0, 15.5), 1.2)
            W = lambda k, a, z, R=2.5: by_wall(k, a, z, R); E = [('door', (0, -4.4, 0)), W('Barrel', 148, .3), W('Barrel', 170, .3), W('Sacks', 205, .3), put('WallLantern', 2.44, -50, 2.0), W('Table', 275, 3.3), ('put_Stool', (-.35, -.9, 3.3), 180), ('put_Stool', (.45, -.9, 3.3), 180), W('Cupboard', 184, 3.3), W('Shelf', 223, 3.3), along_wall('Bed', 218, 6.3, 2.5, .69, 1.19), W('Chest', 297, 6.3), W('Washstand', 326, 6.3), W('Bench', 240, 9.3, 3.05), W('Barrel', 300, 9.3, 3.05), ('light', (0, 0, 11.6)), ('in_light', (0, -.4, 5.3)), ('in_light', (0, -.4, 8.3))]
            rocks([(-3.4, -1.9, .55), (-3.7, 1.2, .45), (3.3, -2.0, .4)], 'StoneRough'); o = greens(((-3.2, -2.3), (3.4, -1.4), (-3.6, .3), (.8, 3.5), (3.4, 1.6)))
        if n == 2:  # square, with a room of timber on top
            L = (.3, 3.2, 6.1, 9.0); W = 3.0; m = 'StoneBlocksMossy'; c = [(-W, -W), (W, -W), (W, W), (-W, W)]; f = (.3, 3.0, 5.9, 8.85); f = [(L[0], 0), (3.2, 1), (6.1, 2), (8.8, 2)]
            front = [(3.7, 1.12, .3, 2.45, True), (4.6, .6, 4.2, 5.2, False), (2.4, .6, 7.1, 8.1, False), (4.4, .6, 7.1, 8.1, False)]; right = [(1.4, .6, 1.3, 2.2, False), (1.5, .6, 7.1, 8.1, False)]; back = [(4.2, .6, 4.2, 5.2, False), (2.2, .6, 7.1, 8.1, False)]; left = [(3.6, .5, 2.2, 3.0, False), (2.4, .5, 5.4, 6.0, False)]
            with touch(): [box((w, d, .95), (x, y, -.05), m='StoneRubble') for w, d, x, y in ((3.3, .32, -1.6, -3.09), (1.8, .32, 2.35, -3.09), (6.5, .32, 0, 3.09), (.32, 5.86, -3.09, 0), (.32, 5.86, 3.09, 0))]; [box((w, d, .07), (x, y, .9), m='StoneRough') for w, d, x, y in ((3.36, .2, -1.6, -3.1), (1.86, .2, 2.35, -3.1), (6.56, .2, 0, 3.1), (.2, 6.0, -3.1, 0), (.2, 6.0, 3.1, 0))]
            for i, H in enumerate((front, right, back, left)):
                a, b = c[i], c[(i + 1) % 4]; wall(a, b, .0, 9.0, .5, H, m, 'StoneRough', 'StoneRough', f)
                with at(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0), 90 * i):
                    for q, w, z, zz, d in H:
                        if not d:
                            with at((q - W, 0, z)): pane(w, zz - z, .5, 0 if zz < 3.1 else 1 if zz < 5.95 else 2)
            box((2.0, .3, 2.5), (.7, -3.2, 0), m=m) if P.far else None
            with at((.7, -3.0, .3)): frame(1.12, 2.15, .5, out_=.3, depth=.42)
            N.append(leaf('leaf1', 1.08, 2.12, (.7, -2.55, .3))); doorstep(1.9, -4.05, -3.25, -2.6, .3, .7)
            platform(-2.9, 2.9, -2.9, 2.9, L[0], 0, m='Flagstones', joists=None, thick=.3); H = (-2.5, -1.48, -1.42, 1.5)
            for k in (0, 1, 2): flight((-1.99, -1.75, L[k]), (-1.99, 1.5, L[k + 1]), 1.0, k, 'StoneRough' if k == 0 else 'WoodOak', rail=1, solid_steps=k == 0)
            for k in (1, 2): platform(-2.52, 2.52, -2.52, 2.52, L[k], k, H); guard([(-1.44, -1.42), (-1.44, .2), (-1.44, 1.5)], k, L[k])
            R = 3.3; platform(-R, R, -R, R, L[3], 3, H); guard([(-2.52, 1.5), (-2.52, .02), (-2.52, -1.46), (-1.44, -1.46), (-1.44, .2), (-1.44, 1.5)], 3, L[3]); T = 11.45; q = [(-R, -R), (R, -R), (R, R), (-R, R)]; [box((w, d, .36), (x, y, 8.62), m='WoodDark', floor=True) for w, d, x, y in ((6.6, .74, 0, -2.93), (6.6, .74, 0, 2.93), (.74, 5.12, -2.93, 0), (.74, 5.12, 2.93, 0))] # the beams under what juts out: they hide the joists of the floor, and their inner sides are in the wall
            for i in range(4):
                a, b = q[i], q[(i + 1) % 4]; ws = [(2.1, .7, 9.95, 10.85, False), (4.5, .7, 9.95, 10.85, False)] if i != 3 else [(3.3, .7, 9.95, 10.85, False)]; wall(a, b, 9.0, T, .14, ws, 'Planks', 'Planks', 'WoodDark', [(9.0, 3), (T, 3)])
                with at(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0), 90 * i):
                    for p, w, z, zz, _ in ws:
                        with at((p - R, 0, z)): pane(w, zz - z, .14, 3, sill='WoodDark', shut=True)
                    beam((-R, -.03, 9.0), (R, -.03, 9.0), .2, 'WoodDark'); beam((-R, -.03, T - .05), (R, -.03, T - .05), .18, 'WoodDark'); beam((-R, -.03, 8.8), (-R, -.03, T), .22, 'WoodDark'); P.far or [beam((x, -.03, 9.0), (x, -.03, T), .15, 'WoodDark') for x in (-1.1 * 1.9, 0, 1.1 * 1.9) if all(abs(x + R - p[0]) > .5 for p in ws)]; P.far or [beam((x, .35, 7.6), (x, -.2, 8.75), .16, 'WoodDark') for x in (-2.6, -.9, .9, 2.6)]
                    with layer(3): beam((-R + .14, .22, T - .1), (R - .14, .22, T - .1), .16, 'WoodDark')
            with layer(3): beam((0, -R, T - .02), (0, R, T - .02), .2, 'WoodDark'); beam((-R, 0, T - .02), (R, 0, T - .02), .2, 'WoodDark'); beam((0, 0, T), (0, 0, 14.6), .18, 'WoodDark')
            cone([(5.35, T - .25), (4.6, T + .12), (2.3, 13.3), (0, 15.4)], 4, 3, 'RoofShingle', 'Planks', a0=math.pi / 4); rod((0, 0, 15.2), (0, 0, 16.0), .04, 'Iron', D(5, 3), tip=.12)
            with touch(): box((.95, .75, 15.0), (1.6, 3.32, 0), m='StoneRubble', top=.8)
            box((.9, .75, .14), (1.6, 3.32, 14.95), m='StoneRough'); box((.32, .3, .3), (1.6, 3.32, 15.05), m='Terracotta', top=.8)
            E = [('door', (.7, -4.5, 0)), ('smoke', (1.6, 3.32, 15.4)), ('put_Barrel', (2.1, 2.1, .3), 0), ('put_Barrel', (1.32, 2.1, .3), 0), ('put_Crate', (2.0, .4, .3), -90), ('put_Sacks', (.2, 2.08, .3), 0), ('put_Trunk', (2.15, -1.0, .3), -90), ('put_Stove', (1.6, 1.93, 3.2), 0), ('put_Table', (.9, -.6, 3.2), 90), ('put_Chair', (1.85, -.6, 3.2), -90), ('put_Stool', (.05, -.6, 3.2), 90), ('put_Cupboard', (.2, -2.15, 3.2), 180), ('put_Bed', (1.75, 1.3, 6.1), 0), ('put_Bed', (1.75, -1.3, 6.1), 180), ('put_Chest', (.2, 2.15, 6.1), 0), ('put_Rug', (-.1, 0, 6.1), 0), ('put_Table', (1.9, 1.9, 9.0), 0), ('put_Stool', (1.9, 1.05, 9.0), 0), ('put_Bench', (1.5, -2.85, 9.0), 180), ('put_Barrel', (2.75, -.9, 9.0), -90), ('put_Bookstand', (-.5, 2.85, 9.0), 0), ('in_light', (.5, 0, 5.4)), ('in_light', (.5, 0, 8.3)), ('in_light', (0, -.6, 11.0))]
            fence([(-4.1, -3.6), (-4.1, 3.4)]); P.far or barrel((2.6, -3.7, 0)); crate((3.6, -3.2, 0), .6, 20); o = greens(((-3.6, -3.0), (3.7, -2.0), (-3.6, 1.0), (.6, 3.9), (3.6, 2.6)))
        if n == 3:  # tall, thin and a little crooked: only a winding stair, and a round room on top
            Z = 8.9; A0 = -66; A1 = A0 + 360 * (Z - .3) / 3.0; lean = lambda z: .13 * math.sin(z / 8.0 * math.pi) if z < 8 else 0.; end = A1 % 360; Ro = line([(0, 2.5), (.9, 2.12), (2.6, 1.93), (7.2, 1.86), (7.7, 1.95), (8.7, 3.25), (11.1, 3.3)]); Ri = lambda z: 1.52
            wins = [(-90, .4, 3.75, 4.6, 0), (-90, .4, 6.6, 7.35, 0), (90, .4, 2.3, 3.0, 0), (90, .4, 5.3, 6.1, 0), (0, .4, 4.5, 5.3, 0), (180, .4, 2.9, 3.7, 0), (180, .4, 5.9, 6.7, 0)]; big = [(end + 180 + q, .62, 9.75, 10.75, 1) for q in (0, 55, 110, 165, 235, 290)]
            round_wall(Ro, Ri, 0, 7.7, [(-90, 1.06, .3, 2.45, True)] + [(*w[:4], False) for w in wins], 'StoneBlocks', 'StoneRough', 'StoneRough', (.3, 7.7), step=20., lean=lean, bands=(.9, 1.7, 2.6, 4.2, 5.4, 6.3, 7.2)); round_windows(Ro, Ri, wins, lean=lean)
            with layer(0): turned([(1.52, 7.7), (1.52, Z)][::-1], 18, m='StoneRough', a0=math.radians(-90))
            Rr = lambda z: 3.0; round_wall(Ro, Rr, 7.7, 11.1, [(*w[:4], False) for w in big], 'StoneBlocks', 'Plaster', 'StoneRough', (), step=20., bands=(8.7,), hits=False); round_windows(Ro, Rr, big)
            with layer(1): inner_skin(Rr, Z, 11.1, [(*w[:4], False) for w in big], 'Plaster')
            for a, b in loop(around(30)): P.hit([pol(3.0, a, Z - .3), pol(3.3, a, Z - .3), pol(3.3, b, Z - .3), pol(3.0, b, Z - .3)], [pol(3.0, a, 11.2), pol(3.3, a, 11.2), pol(3.3, b, 11.2), pol(3.0, b, 11.2)])
            with at((0, -2.03, .3)): frame(1.06, 2.15, .5)
            N.append(leaf('leaf1', 1.02, 2.12, (0, -1.4, .3), hinge=-1)); doorstep(1.8, -3.1, -2.3, -1.6, .3)
            deck(.3, 1.95, 0, m='Flagstones', under='StoneRough', thick=.25, joists=None, r0=.8); helix(A0, A1, .3, Z, .2, 1.53, 0, 'StoneRough', thick=.12, rail=0, sector=21.5)
            with layer(0): turned([(.22, .3), (.22, Z + 1.0), (.27, Z + 1.05), (.2, Z + 1.2), (0, Z + 1.24)], 12, m='StoneRough')
            P.hit([(x, y, .2) for x, y in ((-.17, -.17), (.17, -.17), (.17, .17), (-.17, .17))], [(x, y, Z + 1.2) for x, y in ((-.17, -.17), (.17, -.17), (.17, .17), (-.17, .17))])
            deck(Z, 3.02, 1, (end + 52, end + 360, .24, 1.52), 'WoodOak', 'Planks', joists=None); guard(arc_(1.56, end + 52, end + 360, 30), 1, Z); guard([pol(.24, end + 52), pol(1.56, end + 52)], 1, Z)
            tip = (.45, .1); cone([(3.9, 10.8), (3.25, 11.2), (2.0, 12.4), (1.0, 13.8), (.35, 15.1), (0, 15.9)], D(24, 8), 1, top=tip); rod((tip[0], tip[1], 15.8), (tip[0], tip[1], 16.6), .03, 'Iron', D(5, 3), tip=.12); P.far or [turned([(r, z - .08), (r + .1, z - .05), (r + .1, z + .06), (r, z + .08)], 24, (x, 0, 0), 'StoneRough', soft=False) for r, z, x in ((1.92, 2.8, .11), (3.25, 8.75, 0), (3.3, 11.0, 0))]
            for i in range(D(12, 0)): a = i * 30.; beam(pol(1.9, a, 7.5), pol(3.18, a, 8.62), .2, 'StoneRough', .3)
            turned([(.36, 10.9), (.3, 14.2), (.38, 14.25), (.38, 14.45), (.2, 14.45), (0, 14.3)], D(10, 5), pol(2.55, end + 292), 'StoneRubble'); g = end + 292
            W = lambda k, a: by_wall(k, a, Z, 3.0); E = [('door', (0, -3.6, 0)), ('light', (0, -3.6, 10.3)), ('smoke', pol(2.55, g, 14.7)), W('Stove', end + 292), W('Shelf', end + 100), W('Shelf', end + 145), put('Stool', 2.58, end + 203, Z), W('Desk', end + 240), ('in_light', (0, 0, 11.4)), ('in_light', pol(1.35, 90, 4.6)), ('in_light', pol(1.35, 90, 7.5))]
            rocks([(-2.6, -1.5, .6), (2.4, -1.7, .45), (-2.0, 2.0, .5), (2.4, 1.6, .6)], 'RockDark'); o = greens(((-2.2, -2.0), (2.6, -1.0), (-2.6, .3), (.6, 2.7), (2.4, 2.1)))
        return o, E, N
    landmark(f'Landmarks/TowerFar_{n}', build, rooms=True, solid=True)

# ---------------------------------------------------------------- Lighthouse: store, room, bed, and the open gallery with the lamp under its roof
def lighthouse(n):
    def build():
        P.detail = 2; o = []; N = []; L = (.3, 3.3, 6.3, 9.3); A0, A1 = 0, 125; Ri = lambda z: 2.5
        Ro = line([(0, 3.45), (.6, 3.3), (.9, 3.12), (8.3, 2.8), (8.95, 3.4), (9.3, 3.4)]) if n == 1 else line([(0, 3.5), (3.1, 3.12), (3.35, 3.16), (3.5, 3.02), (8.3, 2.82), (8.95, 3.4), (9.3, 3.4)])
        out = ('Plaster', 'WoodPainted@accent') if n == 1 else ('StoneBlocks', 'WoodPainted@accent'); wins = [(180, .5, 1.6, 2.4, 0), (235, .5, 4.4, 5.35, 1), (-62, .5, 4.4, 5.35, 1), (65, .5, 5.0, 5.8, 1), (150, .5, 4.4, 5.35, 1), (-90, .5, 7.4, 8.2, 2), (180, .5, 7.4, 8.2, 2)]
        round_wall(Ro, Ri, 0, 9.3, [(-90, 1.12, .3, 2.45, True)] + [(*w[:4], False) for w in wins], out[0], 'StoneRough', 'StoneRough', L[:3] + (9.1,), bands=(.6, .9, 8.3, 8.95) if n == 1 else (3.1, 3.35, 3.5, 8.3, 8.95)); round_windows(Ro, Ri, wins)
        [turned([(Ro(a) + .006, a), (Ro(a) + .03, a + .03), (Ro(b) + .03, b - .03), (Ro(b) + .006, b)], D(48, 12), m=out[1], a0=0) for a, b in (((2.95, 4.1), (5.65, 7.1)) if n == 1 else ((3.6, 4.2), (5.95, 7.15)))]
        with at((0, -3.27, .3)): frame(1.12, 2.15, .6)
        N.append(leaf('leaf1', 1.08, 2.12, (0, -2.52, .3), m='WoodOak')); doorstep(1.9, -4.05, -3.32, -2.6, .3)
        deck(L[0], 3.0, 0, m='Flagstones', under='StoneRough', thick=.25, joists=None)
        for k in (0, 1, 2): helix(A0, A1, L[k], L[k + 1], 1.5, 2.52, k, 'StoneRough' if k == 0 else 'WoodOak', thick=.16 if k == 0 else .06, sector=32.)
        for k in (1, 2): deck(L[k], 2.52, k, (13, A1, 1.5, 2.52)); guard(arc_(1.46, 13, A1), k, L[k])
        deck(L[3], 3.38, 'out', (13, A1, 1.5, 2.52), joists=None if P.far else 'WoodDark'); metal = 'Iron' if n == 1 else 'WoodPainted@main'
        if not P.far: guard(arc_(1.46, 13, A1), 'out', L[3]); guard([pol(1.46, 13), pol(2.52, 13)], 'out', L[3]); guard(arc_(2.58, 13, A1), 'out', L[3])
        # the gallery's railing, all around
        turned([(3.36, 9.18), (3.5, 9.22), (3.5, 9.36), (3.36, 9.36)], D(24, 8), m='StoneRough', a0=0, soft=False)
        for h, r in ((10.35, .035), (9.85, .02)): [rod(pol(3.3, a, h), pol(3.3, b, h), r, metal, D(6, 3)) for a, b in loop(around(15 if not P.far else 45))]
        P.far or [rod(pol(3.3, 15 * i, 9.3), pol(3.3, 15 * i, 10.35), .022, metal, 5) for i in range(24)]
        for a, b in loop(around(30)): P.hit([pol(3.22, a, 9.1), pol(3.38, a, 9.1), pol(3.38, b, 9.1), pol(3.22, b, 9.1)], [pol(3.22, a, 10.5), pol(3.38, a, 10.5), pol(3.38, b, 10.5), pol(3.22, b, 10.5)])
        # the lamp: a drum of stone, glass in a frame, and the fire in it
        turned([(.72, 9.3), (.72, 9.95), (.8, 10.0), (.8, 10.1), (0, 10.1)], D(16, 8), m='StoneCut', a0=0, soft=False); turned([(.62, 10.1), (.62, 11.3)], D(16, 8), m='Glass@light', a0=0); turned([(.7, 11.26), (.74, 11.3), (.74, 11.42), (0, 11.6)], D(16, 8), m='Iron' if n == 1 else 'Copper', a0=0, soft=False)
        P.far or [rod(pol(.65, 45 * i, 10.1), pol(.65, 45 * i, 11.3), .025, 'Iron', 5) for i in range(8)]; P.hit([(x, y, 9.2) for x, y in ((-.7, -.7), (.7, -.7), (.7, .7), (-.7, .7))], [(x, y, 11.5) for x, y in ((-.7, -.7), (.7, -.7), (.7, .7), (-.7, .7))])
        with touch(): [beam(pol(2.9, 30 + 60 * i, 9.28), pol(2.9, 30 + 60 * i, 12.3), .17, 'WoodDark') for i in range(6)]
        [beam(pol(2.9, 30 + 60 * i, 12.22), pol(2.9, 90 + 60 * i, 12.22), .16, 'WoodDark') for i in range(6)]; P.far or [beam(pol(2.9, 30 + 60 * i, 11.5), pol(2.9, 30 + 60 * i + s * 15, 12.15), .1, 'WoodDark') for i in range(6) for s in (-1, 1)]
        cone([(3.75, 12.05), (3.0, 12.45), (1.5, 13.5), (.4, 14.2), (0, 14.35)] if n == 1 else [(3.75, 12.05), (2.9, 12.75), (1.6, 13.5), (0, 14.1)], D(24, 8), 'out', 'RoofSlate' if n == 1 else 'RoofShingle'); rod((0, 0, 14.0), (0, 0, 15.2), .035, 'Brass', D(5, 3), tip=.12); P.far or turned([(0, 14.38), (.1, 14.45), (.14, 14.56), (.1, 14.67), (0, 14.74)], 12, m='Brass', a0=0)
        W = lambda k, a, z, R=2.5: by_wall(k, a, z, R); E = [('door', (0, -4.5, 0)), W('Barrel', 148, .3), W('Barrel', 170, .3), W('Crate', 205, .3), put('WallLantern', 2.44, -50, 2.0), W('Table', 275, 3.3), ('put_Chair', (-.35, -.9, 3.3), 180), W('Cupboard', 184, 3.3), W('Shelf', 223, 3.3), along_wall('Bed', 218, 6.3, 2.5, .69, 1.19), W('Chest', 297, 6.3), W('Washstand', 326, 6.3), ('light', (0, 0, 10.75)), ('in_light', (0, -.4, 5.3)), ('in_light', (0, -.4, 8.3))]
        rocks([(-3.5, -2.0, .6), (-3.9, 1.0, .5), (3.6, -1.8, .5), (3.2, 2.4, .65)], 'StoneRough')
        return o, E, N
    landmark(f'Landmarks/Lighthouse_{n}', build, rooms=True, solid=True)
def inner_skin(R, lo, hi, holes, m, step=20.):
    """The inner face of a room whose outside is made elsewhere."""
    H = [(a, math.degrees(w / 2 / (R(z) + .15)), z, zz) for a, w, z, zz, _ in holes]; V = []; F = []; U = []; Z = sorted({lo, hi, *[q for h in H for q in h[2:4]]}); e = [q for h in H for q in (h[0] - h[1], h[0] + h[1])]
    for a, b in loop(around(step, *e)):
        for c, d in zip(Z, Z[1:]):
            if any(within((a + b) / 2, h) and h[2] < (c + d) / 2 < h[3] for h in H): continue
            q = [(b, c), (a, c), (a, d), (b, d)]; k = len(V); V += [pol(R(z), x, z) for x, z in q]; F.append((k, k + 1, k + 2, k + 3)); U += [(math.radians(x) * R(z), z) for x, z in q]
    P.add(m, V, F, U)

# ---------------------------------------------------------------- Mill: `sails` turns around an axis along y, `gear1` (inside) with it, `gear2` and the others around upright ones
def sails(A, L, w=1.05, short=None):
    def f():
        with at(A):
            with at((0, 0, 0), 0, 1, (90, 0)): turned([(0, .55), (.13, .55), (.18, .4), (.18, -.95), (0, -.95)][::-1], D(12, 5), m='WoodDark')
            for i in range(4):
                a = i * math.pi / 2 + .35; e, t = Vector((math.cos(a), 0, math.sin(a))), Vector((-math.sin(a), 0, math.cos(a))); y = Vector((0, -.42 if i % 2 else -.52, 0)); tilt = Vector((0, .16, 0)); beam(y - e * .1, y + e * L, .16, 'WoodOak', .16); k = D(11, 2)
                for j in range(k): q = y + e * (1.0 + (L - 1.1) * j / (k - 1)); beam(q - t * .12, q + t * w + tilt, D(.06, .09), 'WoodOld', .05)
                beam(y + e * 1.0 + t * w + tilt, y + e * (L - .1) + t * w + tilt, .06, 'WoodOld'); P.far or beam(y + e * 1.0 + t * w * .5 + tilt * .5, y + e * (L - .1) + t * w * .5 + tilt * .5, .045, 'WoodOld')
                nn = D(8, 1); r0 = 2.6 if short == i else 1.05; VV = [tuple(y + e * (r0 + (L - .15 - r0) * j / nn) + (t * w * u + tilt * u) + Vector((0, -.05 - .06 * math.sin(math.pi * u), 0))) for j in range(nn + 1) for u in (.06, .5, .97)]; FF = [(j * 3 + u, j * 3 + u + 1, j * 3 + u + 4, j * 3 + u + 3) for j in range(nn) for u in (0, 1)]; solid_('Canvas', VV + VV, FF + [tuple(q + len(VV) for q in g[::-1]) for g in FF], soft=False)
    return node('sails', A, f, False)
def shaft(a, b, r, m='WoodDark'):
    a, b = Vector(a), Vector(b); rod(a, b, r, m, 10); [rod(a.lerp(b, t) - (b - a).normalized() * .04, a.lerp(b, t) + (b - a).normalized() * .04, r + .012, 'Iron', 10) for t in (.06, .94)]
def stones(c, z, k, r=.55, hopper=True):
    """A pair of millstones in their tub, with a hopper on top."""
    with layer(k), at((*c, z)):
        turned([(r + .06, 0), (r + .06, .12), (0, .12)], 20, m='WoodDark', soft=False); turned([(r + .02, .12), (r + .03, .5), (r - .02, .52), (.13, .54), (.13, .3), (0, .3)], 20, m='WoodOak', soft=False); [turned([(r + .025, q), (r + .045, q), (r + .045, q + .05), (r + .025, q + .05)], 20, m='Iron', soft=False) for q in (.18, .4)]
        turned([(r * .98, .525), (r * .98, .56), (.14, .56), (.14, .5)], 20, m='StonePale', soft=False)
        if hopper:
            [beam((x * .3, y * .3, .5), (x * .34, y * .34, 1.0), .05, 'WoodOak') for x in (-1, 1) for y in (-1, 1)]
            for i in range(4): t = i * 90; [solid_('Planks', [(-.12, -.12, .72), (.12, -.12, .72), (.38, -.38, 1.18), (-.38, -.38, 1.18)], [(0, 1, 2, 3), (3, 2, 1, 0)], turn=(0, 0, t))]
    b = r * .95; P.hit([(c[0] + x * b, c[1] + y * b, z) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [(c[0] + x * b, c[1] + y * b, z + 1.15) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
def mill(n):
    def build():
        P.detail = 2; o = []; E = []; N = []
        if n == 1:  # a tower of stone with a turning cap. Below the sacks, then the stones, then the bins under the great wheel
            A = (0, -3.5, 9.15); L = (.15, 3.05, 5.95); Ro = line([(0, 3.65), (.5, 3.47), (8.5, 2.61), (8.62, 2.77)]); Ri = line([(0, 3.07), (.5, 3.05), (8.62, 2.21)]); A0, A1 = 12, 140; S = ((225, .95), (315, .95))
            wins = [(180, .55, 1.25, 2.1, 0), (-90, .6, 4.1, 5.0, 1), (200, .6, 4.1, 5.0, 1), (0, .5, 4.6, 5.3, 1), (-90, .6, 6.95, 7.8, 2), (170, .6, 6.95, 7.8, 2), (60, .5, 7.2, 7.9, 2)]
            round_wall(Ro, Ri, 0, 8.62, [(-90, 1.12, .15, 2.3, True)] + [(*w[:4], False) for w in wins], 'Plaster', 'Plaster', 'StoneRough', L + (8.62,), bands=(.5, 8.5)); round_windows(Ro, Ri, wins, shut=True); P.far or turned([(3.69, -.1), (3.59, .75), (3.45, .85)], 24, m='StoneRubble', a0=math.radians(-90 + 13), span=math.radians(334))
            with at((0, -3.57, .15)): frame(1.12, 2.15, .6)
            N.append(leaf('leaf1', 1.08, 2.12, (0, -2.99, .15))); doorstep(2.0, -4.4, -3.6, -2.9, .15, n=1)
            deck(.15, 3.3, 0, m='Flagstones', under='StoneRough', thick=.25, joists=None); R1, R2 = Ri(3.05), Ri(5.95); helix(A0, A1, L[0], L[1], 1.54, R1, 0, 'WoodOak', thick=.05); helix(A0, A1, L[1], L[2], 1.28, R2, 1, 'WoodOak', thick=.05)
            deck(L[1], R1 + .03, 1, (A0 + 10, A1, 1.54, R1)); guard(arc_(1.49, A0 + 10, A1), 1, L[1]); deck(L[2], R2 + .03, 2, (A0 + 10, A1, 1.28, R2)); guard(arc_(1.23, A0 + 10, A1), 2, L[2]); guard([pol(1.23, A0 + 10), pol(R2, A0 + 10)], 2, L[2])
            turned([(2.93, 8.5), (2.99, 8.62), (2.77, 9.6), (2.05, 10.85), (.95, 11.65), (0, 11.85)], D(20, 8), m='RoofShingle', soft=True); turned([(2.5, 8.5), (2.93, 8.5)], D(20, 8), m='WoodDark', soft=False) # the cap is closed below, where it reaches over the wall
            with layer(2): turned([(2.89, 8.62), (2.65, 9.6), (1.95, 10.75), (.9, 11.5), (0, 11.7)][::-1], 20, m='Planks', soft=False); turned([(2.25, 8.55), (2.25, 8.75), (2.87, 8.75)][::-1], 20, m='WoodDark', soft=False); [beam(pol(2.8, a, 8.7), pol(2.0, a, 10.72), .1, 'WoodDark') for a in range(15, 360, 30)]
            box((1.15, 1.35, 1.35), (0, -2.6, 8.62), m='Planks', floor=True)
            with at((0, -2.55, 9.97), 90): slab_roof(1.35, 1.15, .5, (0, 0, 0), 'RoofShingle', .15, .1); gables(1.35, 1.15, .5, 0, 'Planks')
            beam((0, 2.3, 9.6), (0, 4.6, 4.2), .18, 'WoodDark'); beam((1.2, 2.1, 9.0), (0, 4.6, 4.2), .13, 'WoodDark'); beam((-1.2, 2.1, 9.0), (0, 4.6, 4.2), .13, 'WoodDark'); [turned([(.3, 0), (.34, .15), (.24, .42), (.1, .5), (0, .5)], D(9, 4), (x, y, 0), 'Linen') for x, y in ((1.9, -3.4), (2.35, -3.1), (2.1, -3.8))]
            N.append(sails(A, 5.3))
            N.append(node('gear1', (0, -.55, 9.15), lambda: (shaft((0, -2.65, 9.15), (0, 1.75, 9.15), .17), gear(.85, .14, 32, to=(0, -.62, 9.15), axis='y', cogs='rim', hub=.24)))); N.append(node('gear2', (0, 0, 6), lambda: (shaft((0, 0, 3.05), (0, 0, 8.86), .13), gear(.38, .12, 16, to=(0, 0, 8.24), cogs='rim', spokes=4), gear(.64, .13, 32, to=(0, 0, 5.36)))))
            for i, (a, r) in enumerate(S): x, y = pol(r, a)[:2]; stones((x, y), L[1], 1); N.append(node(f'gear{i + 3}', (x, y, 5.36), lambda: (shaft((x, y, 3.6), (x, y, 5.55), .05, 'Iron'), gear(.24, .13, 14, to=(x, y, 5.36), spokes=0, hub=.1))))
            with layer(2): beam((-2.2, 1.55, 8.84), (2.2, 1.55, 8.84), .24, 'WoodDark'); beam((-2.3, -1.6, 8.84), (2.3, -1.6, 8.84), .24, 'WoodDark'); beam((-2.6, 0, 8.98), (-.32, 0, 8.98), .14, 'WoodDark'); beam((.32, 0, 8.98), (2.6, 0, 8.98), .14, 'WoodDark')
            P.hit([(-.13, -.13, .15 + 2.9), (.13, -.13, 3.05), (.13, .13, 3.05), (-.13, .13, 3.05)], [(-.13, -.13, 8.8), (.13, -.13, 8.8), (.13, .13, 8.8), (-.13, .13, 8.8)])
            with layer(0):  # the flour comes down here
                for a, r in S: x, y = pol(r, a)[:2]; beam((x, y, 2.85), (x * .97, y * .97, 1.0), .2, 'Planks'); box((.8, .55, .75), (x, y, .15), (0, 0, a + 90), 'WoodOak'); box((.68, .43, .02), (x, y, .89), (0, 0, a + 90), 'Linen')
            for a, r in S: x, y = pol(r, a)[:2]; P.hit([(x + p * .33, y + q * .33, .15) for p, q in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [(x + p * .33, y + q * .33, 2.8) for p, q in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
            W = lambda k, a, z: by_wall(k, a, z, Ri); E = [('door', (0, -4.8, 0)), W('Barrel', 160, .15), W('Sacks', 215, .15), W('Broom', 290, .15), W('Shelf', 175, 3.05), W('Broom', 262, 3.05), W('Sacks', 219, 5.95), W('Sacks', 278, 5.95), W('Barrel', 318, 5.95), put('WallLantern', Ri(2.1) - .05, -52, 2.1), ('in_light', (0, -1.2, 5.2)), ('in_light', (.6, .6, 8.2))]; o = greens(((-3.4, -2.2), (3.5, -1.8), (-3.2, 2.6), (3.0, 3.0), (-1.4, -4.0)))
        if n == 2:  # a wooden house that turns on a post, two floors in it, the stair at its back
            A = (0, -2.95, 8.0); L = (2.95, 5.6); W, Y = 2.2, 2.5; T = 8.0; H = (-2.06, -1.08, -1.66, 1.15)
            with touch():
                for a in (45, 135, 225, 315): c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); box((.8, .8, .5), (c * 2.5, s * 2.5, 0), (0, 0, a), 'StoneRough', wear=.03); beam((c * 2.55, s * 2.55, .5), (c * .3, s * .3, 2.35), .26, 'WoodOak')
                beam((-1.9, -1.9, .62), (1.9, 1.9, .62), .28, 'WoodDark'); beam((-1.9, 1.9, .8), (1.9, -1.9, .8), .28, 'WoodDark'); rod((0, 0, .5), (0, 0, 2.75), .34, 'WoodOak', D(12, 5))
            with layer(0): rod((0, 0, 2.95), (0, 0, 5.2), .3, 'WoodOak', 12); beam((-2.05, 0, 5.3), (2.05, 0, 5.3), .3, 'WoodDark', .3)
            P.hit([(x * .27, y * .27, 2.9) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))], [(x * .27, y * .27, 5.3) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
            c = [(-W, -Y), (W, -Y), (W, Y), (-W, Y)]; HH = [[(1.1, .55, 3.95, 4.7, False), (3.3, .55, 3.95, 4.7, False), (.8, .5, 6.6, 7.3, False), (3.6, .5, 6.6, 7.3, False)], [(1.3, .6, 3.95, 4.8, False), (3.6, .6, 6.6, 7.4, False)], [(1.2, 1.1, 2.95, 5.1, True), (2.6, .6, 6.6, 7.4, False)], [(1.0, .6, 6.6, 7.4, False), (3.2, .5, 4.4, 5.1, False)]]
            for i in range(4):
                a, b = c[i], c[(i + 1) % 4]; wall(a, b, 2.75, T, .13, HH[i], 'Planks', 'Planks', 'WoodDark', [(2.95, 0), (5.6, 1), (T, 1)], head=(lambda x: 1.95) if i in (0, 2) else None)
                with at(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0), 90 * i):
                    l = math.dist(a, b) / 2
                    for q, w, z, zz, d in HH[i]:
                        if not d:
                            with at((q - l, 0, z)): pane(w, zz - z, .13, 0 if z < 5.4 else 1, sill='WoodDark')
                    if not P.far: beam((-l, -.02, 2.75), (-l, -.02, T), .22, 'WoodDark'); [beam((-l, -.03, z), (l, -.03, z), .18, 'WoodDark') for z in (2.82, 5.5, T - .05)]; i % 2 and beam((-l + .2, -.02, 5.6), (l - .2, -.02, 7.9), .13, 'WoodDark')
            P.far and box((1.1, .1, 2.15), (1.0, Y + .02, 2.95), m='WoodDark'); box((4.4, 5.0, .06), (0, 0, 2.72), m='WoodDark', floor=True)
            with at((0, 0, T), 90): slab_roof(5.0, 4.4, 1.95, (0, 0, 0), 'RoofShingle', .3, .28, cap='WoodDark')
            with layer(1):
                for s in (-1, 1): q = [(0, -2.4, T + 1.93), (0, 2.4, T + 1.93), (s * 2.15, 2.4, T), (s * 2.15, -2.4, T)]; face('Planks', q[::-s], [(p[1], p[0] * 1.33) for p in q[::-s]]); [beam((s * 2.05, y, T), (0, y, T + 1.86), .12, 'WoodDark') for y in (-2.2, -.75, .75, 2.2)]
            platform(-2.14, 2.14, -2.44, 2.49, L[0], 0, along='y', joists=None); flight((-1.57, -1.6, L[0]), (-1.57, 1.15, L[1]), .94, 0, rail=1); platform(-2.14, 2.14, -2.44, 2.44, L[1], 1, H); guard([(-2.06, -1.7), (-1.04, -1.7), (-1.04, 0), (-1.04, 1.15)], 1, L[1])
            N.append(leaf('leaf1', 1.06, 2.12, (1.0, 2.42, 2.95), 180))
            platform(.42, 1.58, 2.5, 3.6, 2.95, 'out', joists=None, thick=.12); flight((-2.75, 3.02, 0), (.42, 3.02, 2.95), 1.1, 'out', 'WoodOld', rail=-1); [beam((x, y, 0), (x, y, 2.85), .14, 'WoodDark') for x, y in ((.5, 3.52), (1.5, 3.52), (1.5, 2.62))]; guard([(.45, 3.56), (1.55, 3.56), (1.55, 2.55)], 'out', 2.95)
            N.append(sails(A, 4.9, .95, 1)); N.append(node('gear1', (0, -1.25, 8.0), lambda: (shaft((0, -2.4, 8.0), (0, 1.35, 8.0), .16), gear(.85, .14, 32, to=(0, -1.3, 8.0), axis='y', cogs='side', hub=.24)))); N.append(node('gear2', (0, -.85, 7.2), lambda: (shaft((0, -.85, 6.1), (0, -.85, 7.62), .05, 'Iron'), gear(.27, .22, 10, to=(0, -.85, 7.22), spokes=0, hub=.22))))
            stones((0, -.85), 5.6, 1, .58, True)
            with layer(1): beam((-2.05, 1.25, 7.74), (2.05, 1.25, 7.74), .2, 'WoodDark'); beam((-2.05, -2.1, 7.74), (2.05, -2.1, 7.74), .2, 'WoodDark'); beam((-2.05, -.85, 7.74), (2.05, -.85, 7.74), .16, 'WoodDark')
            P.hit([(-.95, -2.1, 5.6), (.95, -2.1, 5.6), (.95, -1.1, 5.6), (-.95, -1.1, 5.6)], [(-.95, -2.1, 8.6), (.95, -2.1, 8.6), (.95, -1.1, 8.6), (-.95, -1.1, 8.6)])
            with layer(0): beam((0, -.95, 5.4), (.18, -1.15, 3.9), .2, 'Planks'); box((.75, .55, .75), (.18, -1.2, 2.95), m='WoodOak'); box((.62, .42, .02), (.18, -1.2, 3.69), m='Linen')
            P.hit([(-.2, -1.48, 2.95), (.56, -1.48, 2.95), (.56, -.92, 2.95), (-.2, -.92, 2.95)], [(-.2, -1.48, 5.3), (.56, -1.48, 5.3), (.56, -.92, 5.3), (-.2, -.92, 5.3)])
            E = [('door', (1.0, 3.05, 2.95)), ('put_Sacks', (1.65, -1.68, 2.95), -90), ('put_Barrel', (1.7, -.5, 2.95), -90), ('put_Broom', (-.2, 2.28, 2.95), 0), ('put_Sacks', (1.65, .85, 5.6), -90), ('put_Barrel', (1.68, 1.95, 5.6), 0), ('in_light', (.8, .8, 5.0)), ('in_light', (.9, .9, 7.6))]
            fence([(-4.0, -3.2), (-4.0, 3.4)]); P.far or barrel((3.1, -.8, 0)); crate((3.2, .4, 0), .6, 15); o = greens(((-3.4, -2.2), (3.4, -1.8), (-3.2, 2.0), (3.0, 3.0), (-1.4, -3.2)))
        return o, E, N
    landmark(f'Landmarks/Mill_{n}', build, rooms=True, solid=True)

run({'TowerFar': (lonely, 3), 'Lighthouse': (lighthouse, 2), 'Mill': (mill, 2)}, 2400)
