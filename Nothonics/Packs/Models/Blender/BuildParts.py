"""Parts for houses and walls: Window, Shutter, Chimney, Dormer, RidgeTiles, Eaves, WeatherVane, Beam, CornerStones, WallTop, Buttress, Pillar,
Balustrade, Balcony, Awning, Trapdoor. bl.sh BuildParts.py [Window:2 …]
What belongs to a wall has the face of the wall at y = 0 and stands out to the front (-y); z = 0 is its lower edge. Pieces of walls are 3 m long."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from HouseKit import *

def Window(v):
    """1.2 x 1.4. No hole is needed: the glass lies just before the wall."""
    f = dict(y=-.012)
    if v == 1: # timber, four panes, a sill
        [bx((.12, .1, 1.4), (s * .54, -.045, .7), mat='WoodDark', c=.01, cuts=1) for s in (-1, 1)]; bx((1.32, .13, .14), (0, -.055, 1.33), mat='WoodDark', c=.012, cuts=1); bx((1.4, .2, .1), (0, -.09, .05), mat='WoodDark', c=.012, cuts=1); win(0, .1, .96, 1.16, 'WoodOak', n=(2, 3), **f)
    if v == 2: # leaded, in stone
        [blk((w, .12, .285), (s * (.6 - w / 2), -.05, .1 + .145 + .29 * i), mat='StoneCut', c=.015, rough=.006) for s in (-1, 1) for i, w in enumerate((.2, .14, .2, .14))]; blk((1.36, .13, .16), (0, -.055, 1.42 - .08), mat='StoneCut', c=.015, rough=.006); blk((1.4, .22, .11), (0, -.1, .05), mat='StoneCut', c=.02, rough=.006); win(0, .1, .9, 1.17, 'WoodDark', kind='lead', **f)
    if v == 3: # round head, painted, two wings
        win(0, .1, .96, 1.25, 'WoodPainted@main', n=(2, 4), arch=.48, t=.065, **f); [blk((.12, .11, .72), (s * .54, -.045, .46), mat='StonePale', c=.012, rough=.003) for s in (-1, 1)]; archstones(.48, .14, .11, (0, -.045, .87), 9, 'StonePale', key=1.15); blk((1.4, .2, .1), (0, -.09, .05), mat='StonePale', c=.015, rough=.003)
    if v == 4: # small and barred, for thick walls
        bx((1.2, .12, .22), (0, -.05, 1.29), mat='StoneRough', c=.03, cuts=1, wear=.01); [core(.24, .12, 1.0, (s * .48, -.05, .2), 'StoneRough', rough=.012, seg=.25) for s in (-1, 1)]; bx((1.3, .2, .2), (0, -.08, .1), mat='StoneRough', c=.03, cuts=1, wear=.01); win(0, .2, .72, .98, 'WoodOld', n=(2, 2), **f); [rod([(x, -.07, .17), (x, -.07, 1.22)], .014, 6, 'Iron') for x in (-.24, -.08, .08, .24)]; [bx((.76, .02, .035), (0, -.07, z), mat='Iron', c=0, cuts=0) for z in (.5, .88)]
    if v == 5: # with flowers and open shutters
        win(0, .1, .8, 1.2, 'WoodPainted@trim', n=(2, 3), t=.05, **f); [bx((.07, .08, 1.3), (s * .435, -.035, .72), mat='WoodPainted@trim', c=.008, cuts=0) for s in (-1, 1)]; bx((1.0, .1, .1), (0, -.045, 1.35), mat='WoodPainted@trim', c=.01, cuts=0); bx((1.0, .16, .07), (0, -.07, .08), mat='WoodPainted@trim', c=.01, cuts=0); flowers(.95, (0, -.02, .1), 'WoodPainted@main', 18)
        for s in (-1, 1):
            with at((s * .47, -.03, .12), (0, 0, s * 9), (s, 1, 1)): shutter(.4, 1.24, 1)
def shutter(w, h, kind, mat='WoodPainted@accent'):
    """Hinged at x = 0; it reaches to x = w and lies in front of y = 0."""
    if kind == 1: [bx((w / 3 - .006, .025, h), (w * (i + .5) / 3, -.015, h / 2), mat=mat, c=.004, cuts=0, wear=.002) for i in range(3)]; [bx((w - .04, .02, .07), (w / 2, -.037, h * f), mat=mat, c=.004, cuts=0) for f in (.14, .86)]; bm((.05, -.037, h * .18), (w - .05, -.037, h * .82), .018, .055, mat, c=0, cuts=0)
    if kind == 2: # slats
        [bx((.05, .035, h), (x, -.018, h / 2), mat=mat, c=.005, cuts=0) for x in (.025, w - .025)]; [bx((w - .1, .034, .06), (w / 2, -.018, z), mat=mat, c=.005, cuts=0) for z in (.03, h * .5, h - .03)]; n = round(h / .075); [bx((w - .1, .04, .008), (w / 2, -.018, h * (i + .5) / n), (38, 0, 0), mat, c=0, cuts=0, wear=0) for i in range(n) if abs((i + .5) / n - .5) > .035 and .04 < (i + .5) / n < .96]
    if kind == 3: # one board with a cut-out heart: a rosette
        bx((w, .03, h), (w / 2, -.016, h / 2), mat='WoodOld', along='z', c=.006, cuts=2, wear=.004); [bx((w - .03, .025, .1), (w / 2, -.042, h * f), mat='WoodOld', c=.006, cuts=0) for f in (.15, .85)]; [prism([(-.035, 0), (0, -.09), (.035, 0), (0, .09)], .006, mat='Coal', p=(w / 2 + a, -.034, h * .5 + b), turn=(0, t, 0)) for a, b, t in ((0, .07, 0), (0, -.07, 0), (.07, 0, 90), (-.07, 0, 90))]
    [bx((w * .7, .008, .035), (w * .35, -.05 if kind != 2 else -.038, h * f), mat='Iron', c=0, cuts=0) for f in (.14, .86)]; [lat([(0, -.05), (.014, -.05), (.014, .05), (0, .05)], 7, (0, -.02, h * f), mat='Iron') for f in (.14, .86)]
def Shutter(v):
    """A pair for a window of 1.2 x 1.4, open. The nodes `left` and `right` turn at the edges of the window; at 170 degrees they are shut."""
    for s, n in ((-1, 'left'), (1, 'right')):
        with part(n, (s * .6, 0, 0)), at((s * .6, 0, 0), (0, 0, s * (4 if v != 2 else 12)), (s, 1, 1)): shutter(.6, 1.4, v)
def Chimney(v):
    """For a roof: z = 0 is the roof, the foot goes 0.6 deeper."""
    if v == 1: core(.72, .72, 2.1, (0, 0, -.6), 'Brick', rough=.004, seg=.3, caps=(False, True)); bx((.86, .86, .08), (0, 0, 1.2), mat='Brick', c=.01, cuts=0, end='Brick'); bx((.94, .94, .08), (0, 0, 1.3), mat='Brick', c=.01, cuts=0, end='Brick'); bx((1.0, 1.0, .09), (0, 0, 1.52), mat='StoneCut', c=.02, cuts=0, end='StoneCut'); [lat([(.14, 0), (.15, .06), (.11, .12), (.1, .4), (.135, .42), (.135, .48), (.085, .48), (.085, .2), (0, .2)], 12, (x, 0, 1.56), mat='Terracotta') for x in (-.2, .2)]; mark('smoke', (0, 0, 2.2))
    if v == 2:
        core(.85, .7, 2.0, (0, 0, -.6), 'StoneRubble', .72, .6, rough=.03, seg=.25, caps=(False, True)); [blk((.24, .2, .3), (x, y, 1.53), mat='StoneRough', c=.03) for x in (-.24, .24) for y in (-.18, .18)]; blk((.98, .82, .1), (0, 0, 1.73), mat='StoneRough', c=.03, rough=.02); lat([(0, 1.4), (.2, 1.4), (.2, 1.42), (0, 1.42)], 8, mat='Coal'); rk((.26, .2, .16), (.1, .05, 1.77), mat='StoneRough', tris=60); mark('smoke', (0, 0, 1.85))
    if v == 3: # white, of the south, with a small roof of tiles
        core(.62, .62, 1.75, (0, 0, -.6), 'Plaster', rough=.006, seg=.35, caps=(False, True)); bx((.76, .76, .07), (0, 0, 1.12), mat='Plaster', c=.015, cuts=0, end='Plaster'); [bx((.12, .12, .34), (x, y, 1.32), mat='Plaster', c=.01, cuts=0, end='Plaster') for x in (-.23, .23) for y in (-.23, .23)]; bx((.5, .5, .02), (0, 0, 1.165), mat='Coal', c=0, cuts=0)
        for t in (0, 180):
            with at(turn=(0, 0, t)): tiles((-.48, -.46, 1.47), (.48, -.46, 1.47), (.48, 0, 1.76), (-.48, 0, 1.76), 'RoofTile', row=.24, col=.19, t=.03)
        [prism([(-.4, 1.5), (.4, 1.5), (0, 1.74)], .04, mat='Plaster', p=(x, 0, 0), turn=(0, 0, 90)) for x in (-.4, .4)]; [bm((-.5 + .25 * i, 0, 1.79), (-.24 + .25 * i, 0, 1.8), .12, .08, 'RoofTile', c=.03, cuts=0, end='RoofTile') for i in range(4)]; mark('smoke', (0, 0, 1.6))
def Dormer(v):
    """For a roof that rises 1.35 on 3 m. The front stands at y = 0, z = 0 is the roof there; behind it goes into the roof."""
    if v == 1: dormer(0, 0, -.1, 1.5, 1.05, 3.2, 'PlasterOld', 'RoofTile', .55, dict(frame='WoodDark', n=(2, 2), box=True))
    if v == 2: # under one slope
        w, h, l = 1.9, 1.1, 2.9; g = 1.22
        with at((0, l / 2, -.1)):
            side(0, w, l, 0, h, 'WoodOld', [('win', -.42, .28, .66, .62, dict(frame='WoodPainted@main', n=(2, 2))), ('win', .42, .28, .66, .62, dict(frame='WoodPainted@main', n=(2, 2)))], t=.1); [bx((.12, .09, h), (x, -l / 2 - .02, h / 2), mat='WoodDark', c=.01, cuts=0) for x in (-.89, 0, .89)]; [bx((w, .09, .12), (0, -l / 2 - .024, z), mat='WoodDark', c=.01, cuts=0) for z in (.22, h - .06)]
            [add([(x, -l / 2, 0), (x, l / 2, 0), (x, l / 2, h + .33), (x, -l / 2, h)], [(0, 1, 2, 3) if x > 0 else (3, 2, 1, 0)], [(0, 0), (l, 0), (l, h), (0, h)], 'WoodOld', 30.) for x in (-w / 2, w / 2)]; tiles((-w / 2 - .2, -l / 2 - .3, h + .0), (w / 2 + .2, -l / 2 - .3, h + .0), (w / 2 + .2, l / 2, h + .42), (-w / 2 - .2, l / 2, h + .42), 'RoofSlate'); [bm((s * (w / 2 + .19), -l / 2 - .32, h - .02), (s * (w / 2 + .19), l / 2, h + .4), .05, .17, 'WoodDark', cuts=0) for s in (-1, 1)]
    if v == 3: # an eye in a roof of straw
        n = 14; top = lambda t: (1.35 * (2 * t - 1), .12 + .95 * math.sin(math.pi * t) ** 1.5)
        surf(lambda u, w: (top(u)[0] * 1.12, -.28 + 3.1 * w, top(u)[1] * (1 - .0 * w) + .27 + .02 * math.sin(w * 9)), n, 6, 'RoofThatch', .3, 80., back='Straw'); prism([(-1.35, 0)] + [(1.35, 0)] + [(q[0], q[1] + .02) for q in [top(1 - i / n) for i in range(n + 1)]], .1, mat='PlasterOld', p=(0, .06, 0)); 
        with at((0, .0, 0)): win(0, .2, .85, .6, 'WoodDark', y=-.01, n=(3, 2)); [bx((.08, .08, .66), (s * .46, -.03, .5), mat='WoodDark', c=.008, cuts=0) for s in (-1, 1)]; [bx((1.1, .1, .09), (0, -.035, z), mat='WoodDark', c=.01, cuts=0) for z in (.16, .84)]
def RidgeTiles(v):
    """3 m along x, on a ridge at z = 0 whose slopes fall 0.45 m on each meter."""
    if v == 1:
        for i in range(8): a = -1.5 + .375 * i; P = [(.2 * math.cos(t), .15 * math.sin(t) - .02) for t in [math.pi * q / 6 for q in range(7)]]; k = 1.09; loft([[(x, p[0] * f, p[1] * f) for p in P] for x, f in ((a, k), (a + .05, k), (a + .06, 1.), (a + .39, .96))], 'RoofTile', (True, True), angle=50)
    if v == 2:
        for i in range(6): a = -1.5 + .5 * i; [bx((.51, .3, .03), (a + .25, s * .135, -.035 + .012 * (i % 2) + (.012 if s > 0 else 0)), (s * -24, 0, 0), 'RoofSlate', c=.006, cuts=0, end='RoofSlate') for s in (-1, 1)]
        rod([(-1.5, 0, .035), (1.5, 0, .035)], .035, 8, 'Copper'); 
        for x in (-1.0, 0, 1.0): lat([(0, 0), (.07, 0), (.08, .05), (.04, .1), (.06, .17), (.03, .24), (.012, .42), (0, .43)], 8, (x, 0, .04), mat='Copper')
    if v == 3: # crossed boards that hold turf or straw
        rod([(-1.5 + .5 * i, 0, .1) for i in range(7)], .13, 10, 'RoofThatch', 'Straw')
        for i in range(5):
            x = -1.2 + .6 * i
            for s in (-1, 1): bm((x + s * .03, s * .62, -.08), (x + s * .03, -s * .2, .42), .06, .11, 'WoodOld', c=.01, cuts=1); 
            rod([(x - .1, 0, .3), (x + .1, 0, .3)], .018, 6, 'WoodPale')
def Eaves(v):
    """3 m along x, for the lower edge of a roof: the wall is behind y = 0, the roof ends 0.85 m before it; z = 0 is the wall's top. """
    q = .45; Y = .85
    if v == 1: [bm((-1.35 + .54 * i, -Y, -q * Y - .06), (-1.35 + .54 * i, .1, .045 - .06), .1, .13, 'WoodDark', c=.012, cuts=1) for i in range(6)]; bx((3., .05, .18), (0, -Y - .02, -q * Y - .02), mat='WoodDark', c=.008, cuts=2); planks((-1.5, -Y, -q * Y + .02), (-1.5, .1, .045 + .02), (1.5, .1, .045 + .02), (1.5, -Y, -q * Y + .02), 5, 'WoodOld', .025, .006, .5)
    if v == 2: # curved brackets and a board with teeth
        for x in (-1.2, 0, 1.2): bm((x, -Y, -q * Y - .07), (x, .05, -.04), .13, .15, 'WoodOak', c=.014, cuts=1); rod(curve([(x, -.03, -1.0), (x, -.12, -.72), (x, -.35, -.45), (x, -.68, -.4)], 4), .055, 6, 'WoodOak'); bx((.13, .07, 1.0), (x, -.03, -.62), mat='WoodOak', c=.012, cuts=0)
        n = 15; [prism([(-1.5 + 3 * i / n, .1), (-1.5 + 3 * i / n, -.02), (-1.5 + 3 * (i + .2) / n, -.12), (-1.5 + 3 * (i + .5) / n, -.16), (-1.5 + 3 * (i + .8) / n, -.12), (-1.5 + 3 * (i + 1) / n, -.02), (-1.5 + 3 * (i + 1) / n, .1)], .03, mat='WoodPainted@accent', p=(0, -Y - .02, -q * Y - .0)) for i in range(n)]
    if v == 3: # stone, with a gutter and a spout
        [bx((3., d, h), (0, -d / 2, z), mat='StonePale', c=.02, cuts=2, wear=.002, end='StonePale') for d, h, z in ((.14, .12, -.42), (.26, .1, -.31), (.4, .12, -.2))]; [prism([(0, 0), (.24, .1), (.24, .17), (0, .17)], .13, mat='StonePale', p=(-1.31 + .375 * i, -.02, -.43), turn=(0, 0, -90)) for i in range(8)]
        surf(lambda u, w: (-1.5 + 3 * u, -.5 + .1 * math.cos(math.pi * w), -.1 - .1 * math.sin(math.pi * w)), 6, 8, 'Copper', .012, 70.); [rod(curve([(x, -.41, -.09), (x, -.43, -.2), (x, -.5, -.22), (x, -.58, -.2), (x, -.6, -.09)], 2), .01, 4, 'Iron') for x in (-1.2, -.4, .4, 1.2)]
        lat([(.045, 0), (.045, .24), (.07, .28), (.055, .28), (.03, .24), (.03, .02)], 9, (1.0, -.52, -.19), (115, 0, 0), 'Copper')
def WeatherVane(v):
    """Stands on a roof; the node `vane` turns around its pole."""
    m = ('Iron', 'Copper', 'BronzeGreen')[v - 1]; rod([(0, 0, -.2), (0, 0, 1.0), (0, 0, 1.25)], [.022, .018, .01], 7, m); lat([(0, 0), (.1, 0), (.08, .05), (.03, .09), (0, .1)], 9, mat=m); ball(.06, (0, 0, .52), 'Brass' if v != 2 else m, 10, 1., 6); [rod(curve([(0, 0, .3), (.12 * c, .12 * s, .24), (.2 * c, .2 * s, .32), (.15 * c, .15 * s, .4), (.09 * c, .09 * s, .35)], 3), .009, 5, m) for c, s in ((1, 0), (-1, 0), (0, 1), (0, -1))]
    with part('vane', (0, 0, 1.0)):
        rod([(-.42, 0, .92), (.42, 0, .92)], .012, 6, m); prism([(.42, .87), (.56, .92), (.42, .97)], .012, mat=m); prism([(-.42, .92), (-.52, 1.0), (-.44, 1.0), (-.34, .92), (-.44, .84), (-.52, .84)], .012, mat=m); g = 'Gold' if v == 1 else m
        def sheet_(P, t=.014, z=0., **k): prism([(x, y + .95 + z) for x, y in P], t, mat=k.get('mat', g), angle=30)
        if v == 1: # a cock
            sheet_([(-.1, .1), (.02, .04), (.14, .1), (.2, .22), (.2, .36), (.1, .3), (-.04, .24), (-.12, .24)]); sheet_([(.12, .3), (.2, .34), (.24, .46), (.2, .52), (.13, .5), (.11, .4)]); sheet_([(.23, .44), (.3, .43), (.235, .48)], mat='Iron'); sheet_([(.12, .5), (.13, .57), (.16, .53), (.18, .59), (.2, .53), (.23, .56), (.22, .5)], mat='WoodPainted@accent')
            [sheet_([(-.08, .2 + .05 * i), (-.22 - .02 * i, .3 + .08 * i), (-.34, .22 + .1 * i), (-.36, .3 + .09 * i), (-.24, .42 + .07 * i), (-.08, .27 + .04 * i)]) for i in range(3)]; [rod([(x, 0, .93), (x + .01, 0, 1.06)], .008, 4, g) for x in (0, .06)]
        if v == 2: # a ship
            sheet_([(-.24, .1), (-.2, .02), (.18, .02), (.3, .14), (.2, .1), (-.16, .1), (-.18, .16), (-.26, .18)]); rod([(-.02, 0, 1.03), (-.02, 0, 1.5)], .009, 5, g); [sheet_(P) for P in ([(0, .16), (.17, .18), (.12, .34), (.0, .32)], [(0, .35), (.11, .36), (.07, .48), (0, .47)], [(-.04, .15), (-.18, .2), (-.14, .33), (-.04, .3)], [(-.02, .5), (-.14, .54), (-.02, .57)])]
        if v == 3: # a winged worm
            sheet_([(-.32, .04), (-.2, .09), (-.08, .05), (.05, .09), (.14, .18), (.2, .3), (.14, .3), (.08, .22), (-.02, .16), (-.12, .13), (-.22, .16), (-.34, .1)]); sheet_([(.13, .28), (.2, .27), (.33, .3), (.25, .34), (.32, .38), (.2, .39), (.12, .44), (.12, .36)]); sheet_([(.02, .14), (-.06, .3), (-.2, .44), (-.16, .32), (-.24, .3), (-.14, .24), (-.2, .18), (-.08, .16)]); sheet_([(-.3, .1), (-.44, .16), (-.4, .08), (-.46, .02), (-.32, .04)])
def Beam(v):
    """Timber framing for a plastered wall, 3 x 3 m, 5 cm thick. The pieces join: each has half a post at both ends. 5 leaves room for a window of 1.2 x 1.4, 6 for a door of 2.0 x 2.6."""
    m = 'WoodDark'; t = .18; d = .055
    def b(p, q, w=t, o=0., **k): bm((p[0], -d / 2 - o, p[1]), (q[0], -d / 2 - o, q[1]), w, d, m, c=.012, wear=.006, **{'cuts': 2, **k})
    for z in (.09, 2.91): b((-1.5, z), (1.5, z), o=.012, cuts=3)
    for s in (-1, 1): b((s * 1.455, .18), (s * 1.455, 2.82), .09)
    pegs = lambda P: [lat([(0, 0), (.016, 0), (.012, .02), (0, .022)], 6, (x, -d - .008, z), (90, 0, 0), 'WoodPale') for x, z in P]
    if v == 1: b((-1.4, .18), (1.4, 2.82), .17); b((1.4, .18), (-1.4, 2.82), .17, .01); pegs([(-.03, 1.5), (.05, 1.46), (-1.2, .09), (1.2, .09), (-1.2, 2.91), (1.2, 2.91)])
    if v == 2:
        b((0, .18), (0, 2.82)); b((-1.41, 1.5), (-.09, 1.5), .15); b((.09, 1.5), (1.41, 1.5), .15); [b((s * .1, 1.42), (s * 1.38, .2), .15, .006) for s in (-1, 1)]; [b((s * .1, 1.58), (s * 1.38, 2.8), .15, .006) for s in (-1, 1)]; pegs([(0, 1.45), (0, 1.55), (0, .09), (0, 2.91)])
    if v == 3: [b((x, .18), (x, 2.82), .15) for x in (-.75, 0, .75)]; [b((x + .075 if x > -1.5 else -1.41, z), (x + .675 if x < .7 else 1.41, z), .14) for x, z in ((-1.5, 1.95), (-.75, 1.05), (0, 1.95), (.75, 1.05))]; pegs([(x, z) for x in (-.75, 0, .75) for z in (.09, 2.91)])
    if v == 4: # bent beams that make arches
        b((0, .18), (0, 2.82)); b((-1.41, 1.05), (1.41, 1.05), .15, .008)
        for s in (-1, 1):
            for k in (0, 1): bow(b, s, k)
            b((s * .74, .18), (s * .74, .97), .14)
        pegs([(0, 1.05), (-.74, 1.05), (.74, 1.05), (-.74, 2.91), (.74, 2.91)])
    if v == 5: [b((s * .7, .18), (s * .7, 2.82), .15) for s in (-1, 1)]; b((-.625, .93), (.625, .93), .14); b((-.625, 2.55), (.625, 2.55), .14); [b((s * .78, .2), (s * 1.38, 1.45), .13, .006) for s in (-1, 1)]; [b((s * .78, 2.8), (s * 1.38, 1.55), .13, .006) for s in (-1, 1)]; [b((s * .78, 1.5), (s * 1.41, 1.5), .12) for s in (-1, 1)]; b((-.6, .2), (.6, .86), .12, .004); b((.6, .2), (-.6, .86), .12, .01); pegs([(s * .7, z) for s in (-1, 1) for z in (.93, 2.55)])
def bow(b, s, k): # a quarter of a bow out of three pieces
    P = [(s * (.74 + (1 if k else -1) * .62 * math.cos(q)), 1.13 + 1.62 * math.sin(q)) for q in [math.radians(a) for a in (0, 28, 56, 84)]]; [b(p, r, .15, .004, cuts=0) for p, r in zip(P, P[1:])]
def Beam_(v):
    if v < 6: return Beam(v)
    # nothing in the way of the door
    m = 'WoodDark'; d = .055; b = lambda p, q, w=.18, o=0., **k: bm((p[0], -d / 2 - o, p[1]), (q[0], -d / 2 - o, q[1]), w, d, m, c=.012, wear=.006, **{'cuts': 2, **k})
    b((-1.5, 2.91), (1.5, 2.91), o=.012, cuts=3)
    for s in (-1, 1): b((s * 1.455, .18), (s * 1.455, 2.82), .09); b((s * 1.09, 0), (s * 1.09, 2.82), .17); b((s * 1.18, .09), (s * 1.5, .09), .18, .012, cuts=0); b((s * 1.18, 1.0), (s * 1.41, 1.0), .13, cuts=0); b((s * 1.18, 1.9), (s * 1.41, 1.9), .13, cuts=0)
    b((-1.0, 2.69), (1.0, 2.69), .17); [lat([(0, 0), (.016, 0), (.012, .02), (0, .022)], 6, (s * 1.09, -d - .004, z), (90, 0, 0), 'WoodPale') for s in (-1, 1) for z in (2.64, 2.74)]
def CornerStones(v):
    """3.2 m high, around the corner of two walls 0.5 m thick that go to +x and to +y from here."""
    m = ('StoneCut', 'StoneRough', 'StonePale')[v - 1]; n = (8, 9, 8)[v - 1]; h = 3.2 / n; o = .29
    for i in range(n):
        a, b = (.95, .62) if i % 2 else (.62, .95)
        if v == 2: a, b = a + rnd(-.1, .08), b + rnd(-.1, .08)
        if v == 3: # with grooves between
            bx((a, b, h - .035), (-o + a / 2, -o + b / 2, h * (i + .5)), mat=m, c=.035, cuts=0, wear=.001, end=m); bx((.56, .56, .05), (-.0, -.0, h * i + .0 + .02), mat='StoneDark', c=0, cuts=0, end='StoneDark') if i else 0
        else: blk((a, b, h - .012), (-o + a / 2, -o + b / 2, h * (i + .5)), mat=pick(m, 'StoneMossy') if v == 2 and i < 3 else m, c=.028 if v == 1 else .045, rough=.007 if v == 1 else .025)
def WallTop(v):
    """3 m along x, 0.6 deep, for the top of a wall. The pieces join."""
    if v == 1: # merlons with cap stones
        for i in range(4): blk((.74, .6, .3), (-1.125 + .75 * i, 0, .15), mat='StoneCut', c=.02, rough=.005)
        for x in (-.75, .75): [blk((.42 if i == 0 else .84, .42, .3), (x + dx, .0, .45 + .305 * i), mat='StoneCut', c=.02, rough=.006) for i in (0, 1) for dx in ((-.215, .215) if i == 0 else (0,))]; bx((.96, .56, .09), (x, 0, .96), mat='StonePale', c=.025, cuts=1, end='StonePale'); prism([(-.28, 0), (.28, 0), (.05, .13), (-.05, .13)], .96, mat='StonePale', p=(x, 0, 1.0), turn=(0, 0, 90))
        [bx((.68, .5, .06), (x, 0, .33), mat='StonePale', c=.012, cuts=0, end='StonePale') for x in (0, -1.18 + .0, 1.18)]
    if v == 2: # round heads
        bx((3., .62, .14), (0, 0, .07), mat='StonePale', c=.03, cuts=3, wear=.002, end='StonePale'); core(3., .5, .3, (0, 0, .14), 'StoneBlocks', rough=.004)
        for x in (-1., 0, 1.): prism([(-.33, .44), (.33, .44), (.33, .8)] + [(.33 * math.cos(a), .8 + .33 * math.sin(a)) for a in [math.pi * i / 8 for i in range(1, 8)]] + [(-.33, .8)], .44, mat='StoneBlocks', p=(x, 0, 0)); archstones(.33, .09, .5, (x, 0, .8), 7, 'StonePale', key=1.)
    if v == 3: # old and broken
        for i in range(5): blk((.59, .6 + rnd(-.04, .04), .3), (-1.2 + .6 * i, rnd(-.02, .02), .15), mat=pick('StoneMossy', 'StoneRough'), c=.045, rough=.03)
        for x, k in ((-.8, 3), (.7, 1)): [blk((.42 + rnd(-.05, .05), .48, .27), (x + s * .22, rnd(-.03, .03), .44 + .28 * i), (0, 0, rnd(-4, 4)), pick('StoneMossy', 'StoneRough'), c=.045, rough=.03) for i in range(k) for s in ((-1, 1) if i < 2 else (-1,))]
        rk((.36, .3, .24), (.15, -.05, .3), mat='StoneRough', tris=70); straws(46, lambda: ((rnd(-1.4, 1.4), rnd(-.2, .2), .3), (0, 0, 1)), .2, .009, 'Moss')
    if v == 4: # a wooden walk with a roof
        bx((3., .62, .2), (0, 0, .1), mat='StoneCut', c=.02, cuts=3, end='StoneCut'); [bm((x, y, .2), (x, y, 1.95), .13, .13, 'WoodDark', cuts=1) for x in (-1.35, 0, 1.35) for y in (-.42, .24)]; [bx((3., .1, .12), (0, y, 1.98), mat='WoodDark', cuts=2) for y in (-.42, .24)]; [bm((x, .3, .16), (x, -.52, .16), .14, .13, 'WoodDark', cuts=0) for x in (-1.35, 0, 1.35)]; [bx((3., .04, .23), (0, -.5, .34 + .245 * i), mat='WoodOld', c=.006, cuts=2, wear=.006) for i in range(3)]
        for t, y in ((0, -.09), (180, -.09)):
            with at((0, y, 0), (0, 0, t)): tiles((-1.5, -.68, 1.94), (1.5, -.68, 1.94), (1.5, 0, 2.5), (-1.5, 0, 2.5), 'RoofShingle', col=.3, row=.3)
        bm((-1.5, -.09, 2.53), (1.5, -.09, 2.53), .18, .08, 'WoodDark', cuts=2)
def Buttress(v):
    """Leans at a wall whose face is y = 0. 2.8 m high."""
    if v == 1:
        for i, (d, w, z0, z1) in enumerate(((.95, .8, 0, .9), (.68, .68, .9, 1.8), (.42, .56, 1.8, 2.5))): core(w, d, z1 - z0 - .12, (0, -d / 2 + .05, z0), 'StoneBlocks', rough=.006, seg=.4); prism([(-.05, 0), (d + .02, 0), (d + .02, .06), (d - .32 if i < 2 else .0, .32), (-.05, .32)], w + .07, mat='StonePale', c=.012, p=(0, 0, z1 - .12), turn=(0, 0, -90))
        blk((.95, 1.1, .16), (0, -.5, .06), mat='StoneCut', c=.03)
    if v == 2: # an arch that flies to the wall from a pier
        core(.6, .6, 1.95, (0, -1.25, .1), 'StoneBlocks', rough=.006, seg=.4); blk((.8, .8, .2), (0, -1.25, .08), mat='StoneCut', c=.03); bx((.74, .74, .1), (0, -1.25, 2.08), mat='StonePale', c=.02, cuts=0, end='StonePale'); lat([(.44, 0), (.06, .62), (0, .64)], 4, (0, -1.25, 2.12), (0, 0, 45), 'StonePale', angle=20); lat([(0, 0), (.07, .04), (.08, .1), (.04, .16), (0, .17)], 8, (0, -1.25, 2.72), mat='StonePale')
        n = 5; r = 1.0 # the arch, from the pier up to the wall
        for i in range(n): a, b = [math.radians(178 - 78 * q / n) for q in (i, i + 1)]; b += .012; P = [(R * math.cos(q) + .15, 1.55 + R * math.sin(q) * 1.05) for R, q in ((r, a), (r + .3, a), (r + .3, b), (r, b))]; prism([(max(-1.1, x), z) for x, z in P], .4, mat='StoneCut', c=.015, turn=(0, 0, 90))
        blk((.5, .3, .5), (0, -.1, 2.68), mat='StoneCut', c=.02)
    if v == 3: core(.95, 1.0, 2.75, (0, -.42, -.03), 'StoneRubble', .62, .34, rough=.05, seg=.35, shift=(0, .3), rc=.06, caps=(False, True)); [rk((rnd(.3, .5), rnd(.25, .4), rnd(.2, .35)), (rnd(-.5, .5), -rnd(.85, 1.0), 0), mat='StoneMossy', tris=70) for _ in range(4)]; blk((.72, .5, .12), (0, -.15, 2.74), (12, 0, 0), 'StoneMossy', c=.03, rough=.02); straws(20, lambda: ((rnd(-.5, .5), -.95, 0), (0, -.2, 1)), .25, .01, 'Moss')
def Pillar(v):
    """3.2 m high, 0.8 at the foot."""
    if v == 1: blk((.8, .8, .16), (0, 0, .08), mat='StonePale', c=.02, rough=.002); lat([(.38, .16), (.39, .22), (.34, .28), (.31, .3), (.33, .36), (.29, .42), (.295, 1.4), (.25, 2.72), (.27, 2.74), (.27, 2.78), (.25, 2.8), (.34, 2.95), (.36, 3.02)], 20, mat='StonePale', angle=40); bx((.8, .8, .18), (0, 0, 3.11), mat='StonePale', c=.02, cuts=0, end='StonePale')
    if v == 2: # square blocks
        blk((.8, .8, .3), (0, 0, .15), mat='StoneCut', c=.03, rough=.006); n = 6; [blk((.56 + (.0 if i % 2 else .02),) * 2 + (.395,), (0, 0, .5 + .4 * i), mat='StoneCut', c=.045, rough=.007) for i in range(n)]; [bx((w, w, .09), (0, 0, z), mat='StoneCut', c=.02, cuts=0, end='StoneCut') for w, z in ((.64, 2.76), (.74, 2.86), (.84, 2.96))]; blk((.8, .8, .2), (0, 0, 3.1), mat='StoneCut', c=.02, rough=.004)
    if v == 3: # a bundle of shafts
        lat([(.4, 0), (.4, .14), (.34, .18), (.33, .3), (.3, .33)], 8, turn=(0, 0, 22.5), mat='StoneCut', angle=30); lat([(.2, .3), (.2, 2.7)], 12, mat='StoneCut')
        for i in range(8): a = math.tau * i / 8; r = .075 if i % 2 else .1; lat([(r * 1.25, .32), (r * 1.25, .38), (r, .42), (r, 1.45), (r * 1.3, 1.48), (r * 1.3, 1.56), (r, 1.59), (r, 2.6), (r * 1.3, 2.64), (r * 1.2, 2.7)], 9, (.21 * math.cos(a), .21 * math.sin(a), 0), mat='StonePale' if i % 2 else 'StoneCut')
        lat([(.32, 2.68), (.36, 2.74), (.3, 2.78), (.32, 2.9), (.42, 3.04), (.42, 3.2), (0, 3.2)], 16, mat='StoneCut', angle=35); [ball(.055, (.33 * math.cos(a), .33 * math.sin(a), 2.88), 'StonePale', 7) for a in [math.tau * (i + .5) / 8 for i in range(8)]]
    if v == 4: # timber
        blk((.8, .8, .22), (0, 0, .11), mat='StoneCut', c=.04); bm((0, 0, .2), (0, 0, 2.95), .34, .34, 'WoodOak', c=.05, cuts=3, wear=.008); bx((.95, .32, .24), (0, 0, 3.08), mat='WoodDark', c=.025, cuts=1); bx((.32, .95, .235), (0, 0, 3.08), mat='WoodDark', c=.025, cuts=1)
        for t in range(4):
            with at(turn=(0, 0, 90 * t)): bm((.13, 0, 2.3), (.42, 0, 2.98), .13, .14, 'WoodDark', cuts=1); [bx((.36, .02, .07), (0, -.18, z), mat='Iron', c=.004, cuts=0) for z in (.5, 2.1)]; [nailh((x, -.19, z), (0, -1, 0), .016) for z in (.5, 2.1) for x in (-.1, .1)]; prism([(0, -.12), (.07, 0), (0, .12), (-.07, 0)], .02, mat='WoodDark', p=(0, -.172, 1.3))
    if v == 5: # wound
        blk((.8, .8, .16), (0, 0, .08), mat='MarbleDark', c=.02, rough=.001); lat([(.38, .16), (.39, .22), (.32, .28), (.29, .36), (0, .37)], 18, mat='Marble'); n = 20; h = 26; loft([[((.235 + .05 * math.cos(4 * (a - 1.5 * t * math.tau))) * math.cos(a), (.235 + .05 * math.cos(4 * (a - 1.5 * t * math.tau))) * math.sin(a), .34 + 2.4 * t) for a in [math.tau * i / n for i in range(n)]] for t in [j / h for j in range(h + 1)]], 'Marble', (False, False), angle=80); lat([(.27, 2.7), (.31, 2.74), (.31, 2.8), (.27, 2.84), (.36, 3.0), (.38, 3.04)], 18, mat='Gold'); bx((.8, .8, .16), (0, 0, 3.12), mat='MarbleDark', c=.02, cuts=0, end='MarbleDark')
def Balustrade(v):
    """3 m along x, 1 m high. The pieces join: half a post at each end."""
    if v == 1: bx((3., .3, .12), (0, 0, .06), mat='StonePale', c=.02, cuts=3, wear=.001, end='StonePale'); bx((3., .3, .12), (0, 0, .94), mat='StonePale', c=.03, cuts=3, wear=.001, end='StonePale'); [bx((.17, .26, .78), (s * 1.415, 0, .5), mat='StonePale', c=.012, cuts=0, end='StonePale') for s in (-1, 1)]; [lat([(.09, .12), (.09, .17), (.05, .2), (.05, .24), (.095, .36), (.09, .45), (.045, .66), (.045, .74), (.075, .78), (.08, .88)], 10, (-1.17 + .26 * i, 0, 0), mat='StonePale') for i in range(10)]
    if v == 2: # iron
        [bx((3., .05, .03), (0, 0, z), mat='Iron', c=.004, cuts=0) for z in (.1, .78)]; rod([(-1.5, 0, 1.0), (1.5, 0, 1.0)], .03, 8, 'WoodDark'); [rod([(x, 0, 0), (x, 0, .98)], .02, 6, 'Iron') for x in (-1.48, 0, 1.48)]; [rod([(-1.48 + .148 * i, 0, .1), (-1.48 + .148 * i, 0, .78)], .009, 5, 'Iron') for i in range(1, 20) if i != 10]; [ring(.085, .009, (-1.38 + .1975 * i, 0, .885), (90, 0, 0), 'Iron', 12, 5) for i in range(15)]
        for x in (-.74, .74): [rod(curve([(x, -.012, .2), (x + s * .13, -.012, .3), (x + s * .1, -.012, .44), (x + s * .02, -.012, .42), (x + s * .05, -.012, .36)], 4), .011, 5, 'Brass') for s in (-1, 1)]; [rod(curve([(x, -.012, .7), (x + s * .13, -.012, .62), (x + s * .1, -.012, .5), (x + s * .02, -.012, .5), (x + s * .05, -.012, .56)], 4), .011, 5, 'Brass') for s in (-1, 1)]
    if v == 3: # boards with cut edges
        bx((3., .16, .08), (0, 0, .96), mat='WoodOak', c=.02, cuts=3); [bx((3., .08, .1), (0, 0, z), mat='WoodDark', c=.012, cuts=2) for z in (.12, .82)]; [bx((.09, .14, .92), (s * 1.455, 0, .46), mat='WoodDark', c=.012, cuts=0) for s in (-1, 1)]; bx((.14, .14, .92), (0, 0, .46), mat='WoodDark', c=.015, cuts=0)
        [prism([(-.085, .17), (.085, .17), (.085, .24), (.04, .32), (.085, .42), (.085, .52), (.04, .62), (.085, .7), (.085, .77), (-.085, .77), (-.085, .7), (-.04, .62), (-.085, .52), (-.085, .42), (-.04, .32), (-.085, .24)], .03, mat='WoodPainted@main', p=(s * (.18 + .185 * i), 0, 0), angle=30) for s in (-1, 1) for i in range(7)]
def Balcony(v):
    """2.6 wide, 1.1 deep, on a wall whose face is y = 0. z = 0 is the lowest point of its brackets, one stands at z = 0.75."""
    if v == 1: # timber
        for x in (-1.05, 0, 1.05): bm((x, .02, .64), (x, -1.12, .64), .14, .14, 'WoodDark', cuts=1); bm((x, -.05, .02), (x, -.85, .58), .12, .12, 'WoodDark', cuts=0); bx((.14, .08, .62), (x, -.03, .3), mat='WoodDark', c=.012, cuts=0)
        [bx((2.6, .18, .045), (0, -.1 - .19 * i, .728), mat='WoodOak', c=.008, cuts=2) for i in range(6)]
        for a, b, n in (((-1.24, 0), (-1.24, -1.06), 5), ((-1.24, -1.06), (1.24, -1.06), 13), ((1.24, -1.06), (1.24, 0), 5)): bm((*a, 1.68), (*b, 1.68), .12, .07, 'WoodOak', cuts=1); bm((*a, .88), (*b, .88), .06, .07, 'WoodDark', cuts=0); [bx((.07, .03, .76) if a[1] == b[1] else (.03, .07, .76), (a[0] + (b[0] - a[0]) * (i + .5) / n, a[1] + (b[1] - a[1]) * (i + .5) / n, 1.27), mat='WoodDark', c=.006, cuts=0) for i in range(n)]
        [bx((.11, .11, 1.02), (s * 1.24, -1.06, 1.24), mat='WoodDark', c=.012, cuts=0) for s in (-1, 1)]; flowers(1.6, (0, -1.09, 1.38), 'WoodDark', 24)
    if v == 2: # stone with iron
        [prism([(0, 0), (.16, .06), (.3, .2), (.62, .36), (.95, .42), (.95, .56), (0, .56)], .2, mat='StonePale', c=.0, p=(x, 0, .02), turn=(0, 0, -90), angle=30) for x in (-.95, .95)]; bx((2.6, 1.12, .14), (0, -.55, .67), mat='StonePale', c=.03, cuts=1, end='StonePale'); H = [(-1.22, 0), (-1.22, -1.02), (1.22, -1.02), (1.22, 0)]
        for a, b in zip(H, H[1:]):
            n = round(math.dist(a, b) / .13); P = lambda t, z, o=0.: (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, z); [rod([P(0, z), P(1, z)], r, 6, 'Iron') for z, r in ((.82, .013), (1.55, .013), (1.7, .024))]; ux, uy = (b[0] - a[0]) / math.dist(a, b), (b[1] - a[1]) / math.dist(a, b); ox, oy = uy, -ux
            for i in range(n + 1): x, y, _ = P(i / n, 0); e = 1 if 0 < i < n else 0; rod(curve([(x, y, .75), (x + ox * .02 * e, y + oy * .02 * e, .86), (x + ox * .16 * e, y + oy * .16 * e, 1.0), (x + ox * .1 * e, y + oy * .1 * e, 1.25), (x, y, 1.45), (x, y, 1.7)], 2), .009, 4, 'Iron')
        [ball(.04, (*p, 1.76), 'Brass', 8) for p in H[1:3]]; [(pot((x, -.89, .74), .1, .26), straws(26, lambda: ((x + rnd(-.07, .07), -.89 + rnd(-.07, .07), .98), (rnd(-.6, .6), rnd(-.6, .6), 1)), .3, .02, 'Moss')) for x in (-.9, .95)]
def Awning(v):
    """2.4 wide, on a wall whose face is y = 0; z = 0 is its lowest edge."""
    if v == 1: awning_(2.4, 1.3, .55, ('Canvas', 'Cloth@accent')); [rod([(s * 1.12, -.02, .1), (s * 1.12, -1.26, .22)], .014, 5, 'Iron') for s in (-1, 1)]
    if v == 2: # a small roof of tiles on brackets
        [(bm((x, -.02, .28), (x, -.95, .28), .1, .1, 'WoodDark', cuts=0), bm((x, -.03, -.0), (x, -.7, .26), .09, .09, 'WoodDark', cuts=0), bx((.1, .06, .85), (x, -.03, .42), mat='WoodDark', c=.01, cuts=0), bm((x, -.98, .3), (x, -.0, .82), .09, .1, 'WoodDark', cuts=0)) for x in (-1.0, 0, 1.0)]; tiles((-1.25, -1.1, .34), (1.25, -1.1, .34), (1.25, 0, .94), (-1.25, 0, .94), 'RoofTile', row=.27, col=.24); bx((2.5, .06, .1), (0, -1.0, .33), mat='WoodDark', c=.008, cuts=1)
    if v == 3: # cloth on two poles, sagging, patched
        n = 12; surf(lambda u, w: (-1.2 + 2.4 * u + .05 * (1 - w) * (2 * u - 1), -1.6 + 1.6 * w, 1.95 + .75 * w - .16 * math.sin(math.pi * u) * (1 - w * .75) - .1 * math.sin(math.pi * w)), n, 8, 'Canvas', .012, 80.); [log((s * 1.23, -1.62, 0), (s * 1.24, -1.6, 2.1), .035, .028, 'BarkBirch', 7, .015) for s in (-1, 1)]; [rope([(s * 1.24, -1.6, 2.05), (s * 1.55, -2.2, .03)], .009) for s in (-1, 1)]; [bm((s * 1.55, -2.2, -.05), (s * 1.6, -2.28, .16), .04, .04, 'WoodOld', cuts=0) for s in (-1, 1)]; bx((2.5, .06, .1), (0, -.02, 2.71), mat='WoodDark', c=.008, cuts=1); [nailh((-1.1 + .44 * i, -.055, 2.71), r=.02) for i in range(6)]
        [surf(lambda u, w, x=x, y=y: (x + .4 * u, y + .36 * w, 1.965 + .75 * (y + .36 * w + 1.6) / 1.6 - .16 * math.sin(math.pi * (x + .4 * u + 1.2) / 2.4) * (1 - (y + .36 * w + 1.6) / 1.6 * .75) - .1 * math.sin(math.pi * (y + .36 * w + 1.6) / 1.6)), 3, 3, m, 0, 80.) for x, y, m in ((-.7, -1.0, 'Cloth@accent'), (.35, -.6, 'Linen'))]
def awning_(w, d, h, mats):
    n = 8; z0 = .2; f = lambda v: z0 + h * v + .1 * math.sin(math.pi * v)
    for i in range(n):
        x0, x1 = -w / 2 + w * i / n, -w / 2 + w * (i + 1) / n; surf(lambda u, v: (x0 + (x1 - x0) * u, -d + d * v, f(v)), 1, 6, mats[i % 2], .012, 70.); surf(lambda u, v: (x0 + (x1 - x0) * u, -d - .003, z0 - z0 * (1 - v) * (.5 + .5 * math.sin(math.pi * u))), 6, 1, mats[i % 2], .01, 70.)
    for s in (-1, 1): surf(lambda u, v: (s * (w / 2 - .004), -d + d * u, z0 + (f(u) - z0) * v), 6, 1, mats[0], .008, 70., flip=s < 0)
    rod([(-w / 2, -d + .015, z0 - .005), (w / 2, -d + .015, z0 - .005)], .016, 6, 'WoodDark')
def Trapdoor(v):
    """1.6 x 1.6 in the floor, over a dark hole. Two flaps, `leaf1` left and `leaf2` right, fall down at the outer edges."""
    m = ('WoodOld', 'Iron', 'Flagstones')[v - 1]; e = ('WoodDark', 'IronRust', 'StoneCut')[v - 1]
    for s in (-1, 1): bx((1.6, .1, .05), (0, s * .75, .012), mat=e, c=.008, cuts=1, end=e if v > 1 else None); bx((.1, 1.4, .05), (s * .75, 0, .012), mat=e, c=.008, cuts=1, end=e if v > 1 else None)
    quad([(-.7, -.7, .002), (.7, -.7, .002), (.7, .7, .002), (-.7, .7, .002)], 'Coal')
    for i, s in enumerate((-1, 1)):
        with part('leaf%d' % (i + 1), (s * .7, 0, .02)), at((0, 0, 0), (0, 0, 0), (s, 1, 1)):
            if v == 1: [bx((.215, 1.38, .035), (.115 + .23 * j, 0, .024), mat=m, c=.006, cuts=2, wear=.005) for j in range(3)]; [bx((.6, .09, .02), (.38, y, .05), mat='WoodDark', c=.005, cuts=0) for y in (-.45, .45)]; [nailh((.12 + .23 * j, y, .06), (0, 0, 1), .014) for j in range(3) for y in (-.45, .45)]
            if v == 2: bx((.685, 1.38, .02), (.347, 0, .024), mat=m, along='y', c=.004, cuts=1, wear=0); [bx((.05, 1.38, .014), (x, 0, .04), mat=m, c=.003, cuts=0) for x in (.03, .665)]; [bx((.6, .05, .014), (.347, y, .04), mat=m, c=.003, cuts=0) for y in (-.66, 0, .66)]; [nailh((x, -.62 + .155 * j, .048), (0, 0, 1), .013) for x in (.03, .665) for j in range(9)]
            if v == 3: [bx((.335, .45, .03), (.18 + .345 * a, -.46 + .46 * b, .024 + rnd(-.002, .002)), mat=m, along='y', c=.006, cuts=0, wear=.002, end=m) for a in range(2) for b in range(3)]; bx((.69, 1.38, .02), (.348, 0, .008), mat='StoneDark', c=0, cuts=0, end='StoneDark')
        if v < 3: [rod([(s * .7, y - .06, .045), (s * .7, y + .06, .045)], .016, 6, 'Iron') for y in (-.45, .45)]
    if v == 1: [ring(.05, .009, (s * .08, 0, .05), mat='Iron', n=10, sides=5) for s in (-1, 1)]

def air(f): return lambda v: (f(v), dict(ground=False))[1] # no ground under it that takes its light
B = 'Buildings'; run({'Window': (B, air(Window), 5), 'Shutter': (B, air(Shutter), 3), 'Chimney': (B, air(Chimney), 3), 'Dormer': (B, air(Dormer), 3), 'RidgeTiles': (B, air(RidgeTiles), 3), 'Eaves': (B, air(Eaves), 3), 'WeatherVane': (B, air(WeatherVane), 3), 'Beam': (B, Beam_, 6), 'CornerStones': (B, CornerStones, 3), 'WallTop': (B, WallTop, 4), 'Buttress': (B, Buttress, 3), 'Pillar': (B, Pillar, 5), 'Balustrade': (B, Balustrade, 3), 'Balcony': (B, air(Balcony), 2), 'Awning': (B, Awning, 3), 'Trapdoor': (B, Trapdoor, 3)})
