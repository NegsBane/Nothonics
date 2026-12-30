"""What is inside the houses that BuildHouses.py makes: floors, stairs, hearths, walls between rooms, and where furniture stands.
Below one cooks and works, above one sleeps. x goes to the right, the street is at -y."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from RoomKit import *

def inner(w, d, t=.3, x=0., y=0.): return (x - w / 2 + t, x + w / 2 - t, y - d / 2 + t, y + d / 2 - t)
def loft_ladder(x, y, turn, n, z0, z1, r, w=.84):
    """A ladder to a loft and its hatch: gives the hole."""
    c, s = round(math.cos(math.radians(turn))), round(math.sin(math.radians(turn))); P = [(x + c * u - s * v, y + s * u + c * v) for u, v in ((-w / 2, -.5), (w / 2, .62))]; h = (min(P[0][0], P[1][0]), max(P[0][0], P[1][0]), min(P[0][1], P[1][1]), max(P[0][1], P[1][1]))
    return h, lambda: (ladder_to(n, (x, y, z0), z1, turn), guard(n + 1, h, r, z1, {0: 's', 90: 'e', 180: 'n', 270: 'w'}[turn % 360]))
def shelf_board(p, q, z, d=.24, mat='WoodOak'):
    p, q = Vector((*p, z)), Vector((*q, z)); bm(p, q, d, .035, mat, c=.006, cuts=0, roll=0); [bm(p.lerp(q, t) + Vector((0, 0, -.02)), p.lerp(q, t) + Vector((0, 0, -.2)), .04, .04, 'WoodDark', c=0, cuts=0) for t in (.1, .9)]
F = dict(style='I', bay=1.6)

def House_1():
    R0 = (-2.4, 2.4, -2.35, 2.35); R1 = (-2.75, 2.75, -2.8, 2.6); R2 = (-2.0, 2.0, -2.8, 2.6); g = Roof('y', [(0, 8.55), (3., 5.05)]); s = Stair(-1.65, 1.86, 0, .31, 3.1, 2.66); h, up = loft_ladder(0, .35, 0, 1, 3.1, 5.55, R2)
    room(0, R0, (.31, 2.8), .3, 'PlasterOld', floor='Flagstones', up=[s.hole], beams=(6, .13, .15, 'y'), frame=F); s.make(0, rails='r')
    with on(0): hearth((2.39, 0), -90, .31, 2.8, 1.4, .75); put('Table', -.3, -.2, 90); put('Stool', .5, -.6, -90); against(3, 'Cupboard', -1.65, R0); put('Barrel', 2.0, -1.95); against(2, 'WallLantern', 2.1, R0, 1.9); lantern(-.3, -.2, 2.7); put('Bucket', 2.05, 1.05)
    room(1, R1, (3.1, 5.4), .25, 'PlasterOld', roof=g, hole=[s.hole], up=[h], beams=(5, .12, .14, 'x'), frame=F); guard(1, s.hole, R1, 3.1, 'e'); up()
    with on(1): breast((2.5, 0), .5, .9, 3.1, 5.35, 'StoneRubble'); against(3, 'Bed', -1.95, R1); against(1, 'Bed', -1.95, R1); against(3, 'Wardrobe', -.35, R1, out=.22); put('Mat', 0, -1.6); against(0, 'Washstand', 0, R1); lantern(-1.3, -.4, 5.4, .2)
    room(2, R2, (5.55, 8.9), .25, 'WoodOld', roof=g, hole=[h], floor='WoodOld')
    with on(2): against(0, 'Trunk', -.1, R2); put('Crate', 1.15, -2.2); put('Basket', -1.2, -2.3); lantern(0, -1.4, 8.35, .15)
def House_2():
    R0 = inner(8.6, 5.4); R1 = inner(9., 5.8); R2 = (-4.2, 4.2, -2.35, 2.35); g = Roof('x', [(0, 9.05), (2.9, 4.95)]); s = Stair(-.6, 1.91, 0, .19, 3.07, 2.64); q = Stair(-2.85, .14, 0, 3.07, 5.5, 5.35)
    room(0, R0, (.19, 2.78), .3, 'Plaster', floor='Planks', up=[s.hole], beams=(9, .14, .16, 'y')); s.make(0, rails='r'); partition(0, (-.95, -2.4), (-.95, .45), .19, 2.78, mat='Plaster', frame=F)
    with on(0):
        hearth((3.99, .5), -90, .19, 2.78, 1.6, .8, 'StoneBlocks'); hearth((-3.99, .5), 90, .19, 2.78, 1.6, .8, 'StoneBlocks'); put('Table', 1.55, -.55); put('Bench', 1.55, -1.45, 180); put('Bench', 1.55, .3, 0); put('Barrel', 3.6, -2.0); against(2, 'CookingPots', 3.3, R0); against(1, 'SpiceRack', 1.75, R0, 1.7)
        put('Mat', -2.75, .5, 0); put('Armchair', -2.6, 1.75, -30); r = (-4., -1.02, -2.4, 2.4); against(1, 'Cupboard', -.55, r); against(3, 'Chest', -1.75, R0); lantern(1.55, -.55, 2.7); lantern(-2.45, -.5, 2.7)
    room(1, R1, (3.07, 5.35), .3, 'Plaster', roof=g, hole=[s.hole], up=[q.hole], frame=dict(style='/', bay=1.7)); guard(1, s.hole, R1, 3.07, 'e'); q.make(1, rails='lr'); partition(1, (.95, -2.6), (.95, .5), 3.07, 5.35, frame=F); partition(1, (.95, .5), (4.2, .5), 3.07, 5.35, [(-.85, 1.0, 2.1)], frame=F)
    with on(1): [breast((x * 3.95, .5), .5, .8, 3.07, 5.3, 'StoneBlocks') for x in (-1,)]; r = (1.01, 4.2, -2.6, .44); against(1, 'Bed', -1.5, r); against(2, 'Chest', 3.45, r); against(3, 'Washstand', -.75, r); against(3, 'Bed', -1.87, R1); against(3, 'Bed', 1.75, R1); against(2, 'Wardrobe', -1.13, R1); put('Mat', -1.4, -1.6, 0); against(0, 'Chest', -.5, R1); lantern(2.4, -1.1, 5.35, .2); lantern(-2.6, -1.2, 5.35, .2)
    room(2, R2, (5.5, 9.4), .3, 'WoodOld', roof=g, hole=[q.hole], floor='WoodOld'); guard(2, q.hole, R2, 5.5, 'e')
    with on(2): put('Trunk', 1.2, -1.05, 180); put('Crate', 3.4, .75); put('Crate', 2.2, .9); put('Bedroll', 3.0, -.9, 90); put('Basket', -.4, 1.5); put('Basket', .4, 1.45); lantern(1.6, 0, 8.8, .2)
def House_3():
    R0 = inner(5.8, 5.); R2 = (-2.6, 2.6, -1.85, 1.85); g = Roof('x', [(0, 5.75), (2.5, 2.65)], off=.2); h, up = loft_ladder(-1.6, 0, 90, 0, .11, 2.65, R2)
    room(0, R0, (.11, 2.45), .3, 'PlasterOld', floor='Flagstones', up=[h], beams=(6, .13, .13, 'y'), trim='WoodPale'); up()
    with on(0): hearth((2.59, .3), -90, .11, 2.45, 1.4, .75, 'StoneRubble', 'StoneRough'); put('Table', .8, .35, 0); put('Stool', .4, -.5, 180); against(3, 'Bed', 1.4, R0); against(0, 'Barrel', -1.0, R0); put('Bucket', 2.3, -.8); put('Basket', 2.2, -1.75); lantern(.35, .4, 2.4, .25)
    room(1, R2, (2.65, 6.), .3, 'PlasterOld', roof=g, hole=[h], floor='WoodOld', slant='Straw')
    with on(1): put('Bedroll', 1.7, 1.1, 90); put('Bedroll', 1.7, -1.15, 90); put('Trunk', -.3, 1.05, 0); put('Basket', -.3, -.95); [bm((x, s * 1.95, 3.0), (x, 0, 5.42), .12, .14, 'WoodPale', cuts=0) for x in (-2.4, -.8, .95, 2.4) for s in (-1, 1)]; lantern(.5, 0, 5.3, .15)
def House_4():
    R0 = inner(8.8, 5.8); s = Stair(-1.85, 2.12, 0, .51, 3.62, 3.3)
    room(0, R0, (.51, 3.4), .3, 'Plaster', floor='Marble', ceil='Plaster', up=[s.hole], kick='WoodPainted@main', trim='WoodPainted@main'); s.make(0, rails='r', mat='WoodDark'); [partition(0, (x, -2.6), (x, 1.1), .51, 3.4, [(.35, 1.1, 2.25)], trim='WoodPainted@main') for x in (-1.1, 1.1)]
    with on(0):
        hearth((-4.09, 0), 90, .51, 3.4, 1.7, .7, 'StonePale', 'Marble', up=.75); hearth((4.09, 0), -90, .51, 3.4, 1.7, .8, 'StoneBlocks', 'StonePale'); put('Mat', -2.7, 0); l = (-4.1, -1.16, -2.6, 2.6); r = (1.16, 4.1, -2.6, 2.6); against(1, 'Shelf', -1.6, l); put('Armchair', -3.3, -1.85, 135)
        put('Table', 2.45, .75, 90); put('Barrel', 3.5, -2.1); against(3, 'Cupboard', -1.75, r); against(2, 'CookingPots', 3.2, r); put('Mat', 0, -1.4); lantern(0, -.6, 3.4, .45); lantern(-2.45, 0, 3.4, .45); lantern(2.45, .75, 3.4, .45)
    room(1, R0, (3.62, 5.95), .3, 'Plaster', floor='Planks', ceil='Plaster', hole=[s.hole], cap=True, kick='WoodPainted@main', trim='WoodPainted@main'); guard(1, s.hole, R0, 3.62, 'e'); partition(1, (-4.1, .6), (4.1, .6), 3.62, 5.95, [(-2.4, 1., 2.1), (0, 1., 2.1), (2.4, 1., 2.1)], trim='WoodPainted@main'); [partition(1, (x, -2.6), (x, .6), 3.62, 5.95) for x in (-.95, .95)]
    with on(1):
        [breast((x * 3.85, 0), .5, .8, 3.62, 5.95, m) for x, m in ((-1, 'StonePale'), (1, 'StoneBlocks'))]; l = (-4.1, -1.01, -2.6, .54); m = (-.89, .89, -2.6, .54); r = (1.01, 4.1, -2.6, .54); against(3, 'Bed', -1.5, l); against(1, 'Wardrobe', -.72, l); against(1, 'Bed', -1.5, r); against(3, 'Wardrobe', -.72, r); against(0, 'Desk', 0, m); put('Chair', 0, -1.38, 180); against(3, 'Chest', 1.2, R0); [lantern(x, -.6, 5.95, .25) for x in (-2.5, 0, 2.5)]; lantern(3.2, 1.6, 5.95, .25)
def House_5():
    R0 = inner(5.9, 5.9, .35); s = Stair(-1.85, 2.11, 0, .11, 3.11, 2.76)
    room(0, R0, (.11, 2.9), .35, 'Plaster', floor='Terracotta', up=[s.hole], beams=(7, .12, .14, 'y'), trim='WoodPainted@main', kick='WoodPainted@main'); s.make(0, mat='StonePale', stone=True, rails='r', side='WoodOld')
    with on(0): hearth((2.59, .45), -90, .11, 2.9, 1.4, .75, 'Plaster', 'Terracotta'); put('Table', -.2, .2, 90); put('Stool', -.95, .2, 90); put('Stool', .55, -.4, 270); against(3, 'Cupboard', .1, R0); put('Urn', -2.15, -2.15) ; put('Vase', 2.3, -2.25); lantern(-.2, .2, 2.8, .25)
    room(1, R0, (3.11, 5.35), .35, 'Plaster', floor='Terracotta', hole=[s.hole], cap=True, trim='WoodPainted@main', kick='WoodPainted@main', beams=(5, .12, .13, 'y')); guard(1, s.hole, R0, 3.11, 'e'); partition(1, (-.85, -2.6), (-.85, 1.0), 3.11, 5.35, [(1.1, 1.0, 2.1)])
    with on(1): breast((2.4, .45), .45, .8, 3.11, 5.3, 'Plaster', None); l = (-2.6, -.91, -2.6, 1.); put('Bed', -1.87, -1.35, 0); against(3, 'Chest', .45, l); put('Rug', .8, -.7, 0); put('Armchair', 2.0, -1.0, -60); lantern(.7, -.7, 5.25, .2)
def House_6():
    R0 = inner(5.9, 5.9, .3, -1.45); s = Stair(-3.4, 2.16, 0, .11, 3.26, 2.9)
    room(0, R0, (.11, 3.05), .3, 'Plaster', floor='Terracotta', up=[s.hole], beams=(7, .13, .15, 'y'), trim='WoodPale', kick=None); s.make(0, mat='StonePale', stone=True, rails='r', side='WoodPale')
    with on(0): hearth((-4.09, .25), 90, .11, 3.05, 1.25, .75, 'Plaster', 'Terracotta'); put('Table', -1.8, -.3, 90); put('Stool', -2.6, -.6, 90); put('Stool', -1.0, -.1, 270); against(1, 'Cupboard', .35, R0); against(1, 'SpiceRack', -.8, R0, 1.75); put('Urn', -3.65, -2.2); lantern(-1.8, -.3, 2.95, .3)
    room(1, R0, (3.26, 5.56), .3, 'Plaster', floor='Terracotta', hole=[s.hole], cap=True, trim='WoodPale', kick=None, beams=(6, .12, .13, 'y')); guard(1, s.hole, R0, 3.26, 'e'); partition(1, (-1.35, -2.65), (-1.35, .9), 3.26, 5.56, [(1.1, 1.0, 2.1)])
    with on(1): breast((-3.9, .3), .45, .8, 3.26, 5.5, 'Plaster', None); l = (-4.15, -1.41, -2.65, 2.65); against(3, 'Bed', -1.6, l); r = (-1.29, 1.2, -2.65, 2.65); against(3, 'Shelf', -1.2, r); put('Mat', .1, .1); against(0, 'Desk', -.1, r); lantern(0, -.6, 5.45, .2); lantern(-2.7, -.6, 5.45, .2)
    # the terrace: its floor, the walls around it, the posts of the arbor; below it an arcade with a bench
    sol((3.2, 5.9, .14), (3.0, -.1, 3.2)); [sol(q, p) for q, p in (((3.2, .3, .78), (3., -2.9, 3.63)), ((3.2, .3, .78), (3., 2.7, 3.63)), ((.3, 5.9, .78), (4.42, -.1, 3.63)))]; [sol((.12, .12, 2.4), (x, y, 4.4)) for x in (1.8, 4.3) for y in (-2.7, .5)]; sol((2.95, 4.05, 3.1), (3.0, .73, 1.6)); [sol((w, .37, 3.1), (x, -2.78, 1.6)) for x, w in ((1.62, .21), (3., .34), (4.4, .21))]; sol((3., .37, .7), (3., -2.78, 2.77)); sol((.25, 1.6, 3.1), (4.38, -2.1, 1.6)); sol((3.1, 1.9, .13), (3., -2.1, .065))
def House_7():
    R0 = (-2.55, 2.55, -2.25, 2.25); g = Roof('x', [(0, 4.73), (2.5, 2.68)], off=.12)
    room(0, R0, (.39, 9.), .3, 'WoodOld', foot=.35, floor='WoodOak', roof=g, trim='WoodRed', kick=None)
    with on(0):
        [bm((x, -2.4, 2.62), (x, 2.4, 2.62), .15, .17, 'WoodDark', c=.02, cuts=2) for x in (-1.3, 1.1)]; [bm((x, 0, 2.7), (x, 0, 4.45), .13, .13, 'WoodDark', cuts=1) for x in (-1.3, 1.1)]; [bm((x, s * 2.3, 2.75), (x, 0, 4.5), .12, .12, 'WoodDark', cuts=0) for x in (-2.4, -1.3, 1.1, 2.4) for s in (-1, 1)]
        for i in range(11): y = .39 + (i + .5) * .21; [rod([(x * 2.53, -2.2, y), (x * 2.53, 2.2, y)], .09, 6, 'WoodOld', caps=False) for x in (-1, 1) if abs(y - 1.62) > .55]
        hearth((1.5, 2.24), 0, .39, 3.05, 1.4, .8, 'StoneRubble', 'StoneRough'); core(.6, .5, 1.2, (1.5, 1.93, 3.03), 'StoneRubble', seg=.5, rough=.008, caps=(False, False)); put('Table', 1.2, -.6, 0); put('Stool', .9, .25, 0); put('Stool', 1.75, -1.45, 180); against(3, 'Bed', 1.45, R0); against(3, 'Chest', -1.7, R0); put('Barrel', .35, 1.85); put('Mat', -1.0, -.4, 0); lantern(-.1, 0, 4.5, 1.1)
    [sol((.24, .24, 2.4), (x, -3.65, 1.2)) for x in (-1.1, 1.1)]
def House_8():
    R0 = (-3.85, 3.85, -2.15, 2.2); R1 = inner(9., 5.4); g = Roof('x', [(0, 7.3), (3.3, 4.95)]); s = Stair(-1.7, 1.7, 0, .16, 2.68, 2.5)
    room(0, R0, (.16, 2.48), .5, 'StoneRubble', foot=.1, floor='Flagstones', up=[s.hole], trim='WoodPainted@main', kick=None); s.make(0, rails='r')
    with on(0): hearth((3.84, 0), -90, .16, 2.48, 1.6, .8, 'StoneRubble', 'StoneRough'); put('Table', 1.6, -.2, 90); put('Bench', .75, -.2, 90); put('Barrel', 3.35, -1.65); against(3, 'Sacks', 1.2, R0); against(3, 'Cupboard', -.3, R0); put('CheeseWheels', -2.9, -1.7); put('Crate', -1.9, -1.6); lantern(1.6, -.2, 2.48, .2)
    room(1, R1, (2.68, 9.), .3, 'WoodOld', floor='WoodOak', roof=g, hole=[s.hole], trim='WoodPainted@main', kick=None); guard(1, s.hole, R1, 2.68, 'e'); partition(1, (-1.25, -2.4), (-1.25, 1.1), 2.68, 5.0, [(.9, 1., 2.1)], 'WoodOld')
    with on(1): [bm((x, -2.5, 5.08), (x, 2.5, 5.08), .15, .17, 'WoodDark', c=.02, cuts=2) for x in (-3., -1.25, 1.2, 3.)]; [bm((x, s * 2.5, 5.3), (x, 0, 6.98), .13, .13, 'WoodDark', cuts=0) for x in (-4.1, -3., -1.25, 1.2, 3., 4.1) for s in (-1, 1)]; [bm((x, 0, 5.1), (x, 0, 7.0), .13, .13, 'WoodDark', cuts=0) for x in (-1.25, 1.2)]; breast((4.0, 0), .5, .8, 2.68, 7.0, 'StoneRubble', None); against(3, 'Bed', -1.5, R1); against(3, 'Chest', .3, R1); against(1, 'Bed', -1.6, R1); r = (-1.19, 4.2, -2.4, 2.4); against(3, 'Chest', -1.5, r); put('Mat', 1.4, 0, 0); put('Trunk', -3.3, 1.95, 0); lantern(1.2, 0, 5.0, .25); lantern(-3., -.3, 5.0, .25)
    sol((9., .95, .1), (0, -3.15, 2.62)); sol((9., .12, 1.0), (0, -3.5, 3.17)); [sol((.2, .2, 4.6), (x, -3.5, 2.3)) for x in (-4.35, -1.55, 1.55, 4.35)]; [sol((.1, .95, 1.0), (x * 4.5, -3.15, 3.17)) for x in (-1, 1)]

def Tavern_1():
    R0 = inner(9., 5.8); R1 = inner(9.5, 6.4); R2 = (-4.45, 4.45, -2.2, 2.2); g = Roof('x', [(0, 9.68), (3.2, 5.38)]); s = Stair(-.2, 2.11, 0, .29, 3.3, 2.9); q = Stair(-.2, .9, 180, 3.3, 5.8, 5.6); wr = (-1.05, 1.05, -3.45, -2.9)
    room(0, R0, (.29, 3.06), .3, 'PlasterOld', floor='WoodOak', up=[s.hole], beams=(9, .16, .17, 'y')); s.make(0, rails='r'); [post(x, -.4, .29, 2.92, .22, braces=(90, 270)) for x in (-1.1, .95)]
    with on(0):
        hearth((-4.19, .8), 90, .29, 3.06, 1.9, .85, 'Brick'); put('Counter', 2.65, .42, 0); put('HangingHams', 3.2, .85, 0, 2.9); put('Table', -2.6, -1.35); put('Bench', -2.6, -2.2, 180); put('Bench', -2.6, -.55, 0); put('Table', 2.8, -1.8); put('Stool', 2.3, -1.05, 0) ; put('Stool', 3.2, -1.05, 0); put('Table', -2.0, 1.9, 0); put('Stool', -1.6, 1.15, 180); put('Barrel', 3.85, 2.2); put('WallLantern', -1.1, -.52, 0, 2.0); lantern(-2.6, -1.35, 2.95, .3); lantern(2.8, -1.7, 2.95, .3)
    dz = 3.3; gap(0, 0, -3.2, dz, 2.0, 2.2, -.25); room(1, R1, (dz, 5.6), .3, 'PlasterOld', roof=g, hole=[s.hole], up=[q.hole], frame=dict(style='/', bay=1.8)); room(1, wr, (dz, 5.6), .25, 'PlasterOld', skip=(2,), cap=True, frame=None); guard(1, s.hole, R1, dz, 'e'); q.make(1, rails='lr')
    partition(1, (-4.45, -.55), (4.45, -.55), dz, 5.6, [(-3.95, .9, 2.1), (.6, .9, 2.1), (2.4, .9, 2.1)], 'PlasterOld', frame=F); [partition(1, (x, -2.9), (x, -.55), dz, 5.6, (), 'PlasterOld', frame=F) for x in (-1.15, 1.15)]
    with on(1): breast((-4.2, .8), .5, .8, dz, 5.5, 'Brick'); l = (-4.45, -1.21, -2.9, -.61); r = (1.21, 4.45, -2.9, -.61); against(1, 'Bed', -1.4, l); against(3, 'Washstand', -1.95, l); put('Bed', -.36, -1.85, 0); put('Stool', .75, -2.9) ; against(1, 'Bed', -2.1, r); against(3, 'Washstand', -1.5, r); against(3, 'Chest', -2.4, r); against(2, 'Wardrobe', -3.32, R1); [lantern(x, -1.4, 5.6, .2) for x in (-2.8, .3, 2.8)]; lantern(1.2, 1.2, 5.6, .2)
    room(2, R2, (5.8, 9.9), .3, 'WoodOld', roof=g, hole=[q.hole], floor='WoodOld'); guard(2, q.hole, R2, 5.8, 'w')
    with on(2): breast((-4.2, .8), .5, .8, 5.8, 8.3, 'Brick', None); [put('Bedroll', x, -1.1, 180) for x in (.7, 2., 3.3)]; put('Trunk', 3.0, 1.7); put('Trunk', 1.5, 1.7); put('Barrel', .5, 1.7); lantern(1.8, 0, 9.3, .4); lantern(-2.6, -.4, 8.9, .3)
def Tavern_2():
    R0 = inner(9.4, 5.6); R1 = (-4.4, 4.4, -2.2, 2.2); g = Roof('x', [(0, 6.6), (2.8, 3.2)], off=.22); s = Stair(-.15, .5, 0, .11, 2.95, 2.55)
    room(0, R0, (.11, 2.72), .3, 'PlasterOld', floor='Flagstones', up=[s.hole], beams=(10, .15, .15, 'y'), trim='WoodDark'); s.make(0, rails='r', closed=True); post(-1.5, .3, .11, 2.6, .22, braces=(0, 180))
    with on(0):
        hearth((-4.39, 1.0), 90, .11, 2.72, 1.9, .85, 'StoneRubble', 'StoneRough'); hearth((4.39, 1.45), -90, .11, 2.72, 1.6, .8, 'StoneRubble', 'StoneRough'); put('Table', -3.0, -1.25); put('Bench', -3.0, -2.1, 180); put('Bench', -3.0, -.45, 0); put('Table', 2.9, -1.7); put('Stool', 2.5, -.95, 0); put('Stool', 3.3, -.95, 0); put('Stool', 1.72, -1.7, 90)
        put('Table', 1.95, 1.75, 0); against(2, 'Cupboard', -.05, R0); against(2, 'Barrel', -1.25, R0); against(2, 'Barrel', -2.0, R0) ; lantern(-3., -1.25, 2.62, .15); lantern(2.9, -1.7, 2.62, .15); put('WallLantern', -1.5, .17, 0, 1.9)
    room(1, R1, (2.95, 7.), .3, 'PlasterOld', floor='WoodOld', roof=g, hole=[s.hole], slant='Straw'); guard(1, s.hole, R1, 2.95, 'e')
    with on(1):
        [breast((x * 4.15, 1.0), .5, .8, 2.95, 5.0, 'StoneRubble', None) for x in (-1, 1)]; [bm((x, s * 2.3, 3.55), (x, 0, 6.3), .13, .15, 'WoodDark', cuts=0) for x in (-4.2, -1.35, 1.35, 4.2) for s in (-1, 1)]; [bm((x, -.95, 5.15), (x, .95, 5.15), .12, .14, 'WoodDark', cuts=0) for x in (-1.35, 1.35)]
        for x in (-1.4, 1.4): bx((.04, 1.2, 1.3), (x, -1.6, 3.6), mat='WoodOld', c=0, cuts=0); sol((.06, 1.2, 1.3), (x, -1.6, 3.6))
        put('Bedroll', -3.7, -1.2, 180); put('Bedroll', -2.6, -1.2, 180); put('Bedroll', 2.4, -1.2, 180); put('Bedroll', 3.6, -1.2, 180); put('Bedroll', -.5, -1.2, 180); put('Trunk', -2.9, 1.5); put('Trunk', -1.4, 1.5); put('Basket', -.3, 1.6); lantern(-2.7, 0, 6.2, .3); lantern(2.9, 0, 6.2, .3)
    [sol((.17, .17, 2.6), (x, -4.05, 1.3)) for x in (-1.2, 1.2)]
def Tavern_3():
    R0 = inner(8.7, 5.9, .35)
    room(0, R0, (.11, 3.05), .35, 'Plaster', floor='Terracotta', beams=(9, .14, .16, 'y'), trim='WoodPainted@accent', kick=None); [post(x, .3, .11, 2.92, .26, 'WoodOld', braces=(90, 270)) for x in (-1.5, 1.5)]
    with on(0):
        hearth((3.05, 2.59), 0, .11, 3.05, 1.6, .8, 'Plaster', 'Terracotta'); put('Counter', -2.3, .9, 0); put('Barrel', -2.6, 2.15); against(2, 'Cupboard', -1.3, R0); put('HangingHams', -2.1, 1.05, 0, 2.9); put('Table', -2.6, -1.4); put('Bench', -2.6, -2.25, 180); put('Bench', -2.6, -.6, 0); put('Table', 2.6, -1.4); put('Bench', 2.6, -2.25, 180); put('Bench', 2.6, -.6, 0); put('Urn', .6, 2.2); lantern(-2.6, -1.4, 2.95, .3); lantern(2.6, -1.4, 2.95, .3)
    room(1, R0, (3.32, 5.7), .35, 'Plaster', floor='Terracotta', cap=True, trim='WoodPainted@accent', kick=None, beams=(8, .12, .14, 'y')); partition(1, (-4., -.75), (4., -.75), 3.32, 5.7, [(-1., 1., 2.1), (1.2, 1., 2.1)]); partition(1, (0, -.75), (0, 2.6), 3.32, 5.7)
    with on(1): l = (-4., -.06, -.69, 2.6); r = (.06, 4., -.69, 2.6); breast((3.1, 2.4), .8, .4, 3.32, 5.65, 'Plaster', None); against(3, 'Bed', 1.85, l); against(2, 'Bed', -.85, l); against(3, 'Chest', .1, l); against(1, 'Bed', .3, r); against(3, 'Washstand', 1.6, r); against(3, 'Chest', .4, r); against(1, 'Chest', -1.3, R0); lantern(-2, .8, 5.6, .2); lantern(2, .8, 5.6, .2); lantern(0, -1.7, 5.6, .2)
    # the stair outside, along the left wall, and the posts of the arbor
    n = 12; poly_x([(3.35 + .18, 0), (3.35 - .36 * (n - .5), 3.3), (3.35 - .36 * (n - .5), 0)], -5.45, -4.35); sol((1.1, 2.24, 3.3), (-4.9, -1.9, 1.65)); [sol(a, b) for a, b in (((.12, 2.1, .9), (-5.43, -1.99, 3.75)), ((1.1, .12, .9), (-4.9, -2.96, 3.75)))]; hexa([(-5.49, -.97, 3.25), (-5.37, -.97, 3.25), (-5.37, 3.3, 0), (-5.49, 3.3, 0), (-5.49, -.97, 4.2), (-5.37, -.97, 4.2), (-5.37, 3.3, 1.0), (-5.49, 3.3, 1.0)]); [sol((.15, .15, 2.7), (x, -5.1, 1.35)) for x in (-4.1, -1.4, 1.4, 4.1)]
def poly_x(P, x0, x1):
    """A solid piece with the outline P (y, z) between two planes of x."""
    with at(turn=(0, 0, 90)): poly_y([(y, z) for y, z in P], -x1, -x0)

def Shop_1():
    R0 = inner(5., 5.2); R1 = inner(5.4, 5.6, .25); R2 = (-1.95, 1.95, -2.55, 2.55); g = Roof('y', [(0, 8.8), (2.7, 5.1)]); s = Stair(-1.7, 1.55, 270, .29, 3.1, 2.62); h, up = loft_ladder(0, .2, 0, 1, 3.1, 5.55, R2)
    room(0, R0, (.29, 2.78), .3, 'Plaster', floor='Planks', up=[s.hole], beams=(5, .13, .15, 'y'), trim='WoodPainted@trim', kick='WoodPainted@main'); s.make(0, rails='l', closed='WoodPainted@main')
    with on(0): put('Counter', .95, -.4, 270); against(2, 'Shelf', .1, R0); against(2, 'Cupboard', 1.55, R0); [shelf_board((2.05, -2.0), (2.05, -.75), z) for z in (1.5, 1.95, 2.35)]; [shelf_board((2.05, .75), (2.05, 1.5), z) for z in (1.5, 1.95)]; put('Bottle', 2.05, -1.0, 0, 1.52); put('Bottle', 2.05, -1.35, 0, 1.52); put('Potion', 2.05, -1.7, 0, 1.52); put('Potion', 2.05, -1.2, 0, 1.97); put('Bottle', 2.05, 1.1, 0, 1.52); lantern(.2, -.6, 2.7, .2)
    room(1, R1, (3.1, 5.4), .25, 'PlasterOld', roof=g, hole=[s.hole], up=[h], beams=(5, .12, .14, 'x'), frame=F); guard(1, s.hole, R1, 3.1, 's'); up()
    with on(1): hearth((1.6, 2.54), 0, 3.1, 5.3, 1.3, .7, 'Brick', open_=(.8, .8)); put('Table', 1.6, .3, 90); put('Stool', 1.6, -1.0, 180); put('Mat', -.1, -1.6, 0); lantern(.9, -.3, 5.3, .15); against(0, 'Washstand', 0, R1); against(1, 'Cupboard', -1.55, R1)
    room(2, R2, (5.55, 9.), .25, 'WoodOld', roof=g, hole=[h], floor='WoodOld')
    with on(2): put('Bedroll', -1.2, -1.3, 0); put('Bedroll', 1.2, -1.3, 0); put('Trunk', 0, -2.2, 180); put('BookPile', 1.2, .1); lantern(0, -1.4, 8.6, .4)
def Shop_2():
    R0 = inner(6., 5.4); R1 = inner(6.2, 5.6); g = Roof('x', [(0, 7.65), (2.8, 5.15)]); s = Stair(-1.85, 1.91, 0, .19, 3.17, 2.74)
    room(0, R0, (.19, 2.9), .3, 'Plaster', floor='Flagstones', up=[s.hole], beams=(6, .14, .16, 'y')); s.make(0, rails='r')
    with on(0): hearth((2.69, .45), -90, .19, 2.9, 1.7, 1.0, 'Brick', open_=(.9, .7)); put('Table', -.1, .45, 0); against(3, 'CookingPots', -1.0, R0); put('Barrel', 2.3, -1.95); put('Bucket', 1.7, -2.1); put('Broom', 2.5, -1.2, -90); against(2, 'Sacks', 2.0, R0); lantern(-.1, .45, 2.75, .2)
    room(1, R1, (3.17, 9.), .3, 'Plaster', roof=g, hole=[s.hole], frame=F); guard(1, s.hole, R1, 3.17, 'e')
    with on(1): [bm((x, -2.08, 5.5), (x, 2.08, 5.5), .13, .15, 'WoodDark', cuts=1) for x in (-1.6, 0, 1.6)]; [bm((x, s * 2.5, 5.2), (x, 0, 7.36), .12, .13, 'WoodDark', cuts=0) for x in (-2.6, -1.6, 0, 1.6, 2.6) for s in (-1, 1)]; breast((2.55, .45), .5, .7, 3.17, 7.4, 'Brick'); against(3, 'Bed', -1.4, R1); against(1, 'Bed', -1.4, R1); put('Mat', 0, -1.4); against(3, 'Chest', .2, R1); against(0, 'Washstand', -.0, R1) ; put('Cradle', .7, -.2, 90); lantern(0, 0, 5.3, .15)
def Shop_3():
    R0 = inner(6., 4.8, .4); R1 = (-1.95, 1.95, -2.05, 2.05); g = Roof('y', [(0, 6.0), (3., 2.95)]); h, up = loft_ladder(0, .75, 0, 0, .21, 2.75, R1)
    room(0, R0, (.21, 2.55), .4, 'WoodOld', floor='WoodOak', up=[h], beams=(6, .13, .14, 'x'), trim='WoodPainted@trim', kick=None); up()
    with on(0): hearth((2.59, .85), -90, .21, 2.55, 1.2, .7, 'StoneRubble', 'StoneRough', open_=(.7, .75)); against(2, 'Cupboard', -1.6, R0); put('Crate', -2.1, .2, 90); put('Urn', -2.15, -1.55); put('Vase', 2.3, -1.7); put('Vase', 1.85, -1.75); put('Stool', 1.2, .8, 270); lantern(1.1, -.6, 2.5, .15)
    room(1, R1, (2.75, 7.), .4, 'WoodOld', floor='WoodOld', roof=g, hole=[h])
    with on(1): put('Bedroll', -1.25, -.9, 0); put('Trunk', 1.35, -.35, -90); put('Crate', 1.25, -1.6); lantern(0, -.9, 5.8, .3); [bm((s * 2.3, y, 3.4), (0, y, 5.75), .12, .13, 'WoodDark', cuts=0) for y in (-1.9, .0, 1.9) for s in (-1, 1)]

def Smithy_1():
    R0 = inner(3.4, 5.2, .3, -2.6); R1 = (-4., -1.2, -1.9, 1.9); g = Roof('x', [(0, 5.8), (2.6, 2.8)]); h, up = loft_ladder(-2.8, .55, 90, 0, .11, 2.7, R1)
    room(0, R0, (.11, 2.5), .3, 'Plaster', floor='Flagstones', up=[h], beams=(4, .12, .13, 'x')); up()
    with on(0): put('Bed', -3.27, -1.1, 180); against(2, 'CookingPots', -2.6, R0); put('Stool', -1.55, -1.9); lantern(-2.4, -.6, 2.45, .15)
    room(1, R1, (2.7, 7.), .3, 'PlasterOld', floor='WoodOld', roof=g, hole=[h])
    with on(1): put('Trunk', -1.6, -1.1, -90); put('Basket', -1.6, 1.2); lantern(-1.7, 0, 5.4, .2)
    # the open hall
    sol((5.3, 5.3, .13), (1.75, 0, .065)); sol((5.3, .2, 2.7), (1.75, 2.6, 1.45)); sol((.24, 3.4, 2.7), (4.3, .9, 1.45)); [sol((.22, .22, 2.7), (x, -2.5, 1.45)) for x in (-.75, 1.85, 4.3)]; sol((.3, .3, 2.7), (4.3, -.75, 1.45)); sol((1.6, 1.2, 2.9), (1.8, 1.6, 1.45)); sol((.5, .4, .85), (1.4, -.6, .42)); sol((1.4, .7, .9), (3.3, 1.8, .55)); sol((.45, .45, .5), (.55, -1.2, .3))
def Smithy_2():
    sol((7., 6., .15), (0, 0, .075)); [sol((.3, .3, 2.8), (x, y, 1.4)) for x in (-3.2, 0, 3.2) for y in (-2.7, 0, 2.7) if not (x == 0 and y < 1)]; sol((6.4, .12, 1.75), (0, 2.7, 1.2)); sol((.12, 2.7, 1.75), (-3.2, 1.35, 1.2)); sol((1.6, 1.2, 2.9), (0, .7, 1.45)); sol((.5, .4, .85), (-1., -1., .42)); sol((1.5, .6, .9), (-2.3, 2.2, .6)); sol((.95, .75, .65), (2.5, 1.8, .45)); sol((.45, .45, .5), (1.3, -.4, .35))
def Temple_1():
    [sol((8.4 - .55 * i, 10. - .55 * i, .22), (0, 0, .11 + .22 * i)) for i in range(4)]; [sol((.8, .8, 4.2), (x, y, 2.98)) for x, y in [(x, -4.0) for x in (-2.7, -.95, .95, 2.7)] + [(x, y) for x in (-2.7, 2.7) for y in (-2.2, -.4, 1.4, 3.2)]]; R0 = (-1.9, 1.9, -1.65, 2.95); [sol((.7, .7, 1.2), (x, -4.6, 1.0)) for x in (-1.9, 1.9)]
    room(0, R0, (.89, 4.9), .3, 'Plaster', floor='Marble', ceil='WoodDark', cap=True, beams=(5, .18, .2, 'x'), trim='Bronze', kick='MarbleDark')
    with on(0):
        for i, (w, h) in enumerate(((2.6, .16), (2.0, .16))): bx((w, 1.5 - .3 * i, h), (0, 2.2 + .15 * i, .89 + .16 * i + .08), mat='Marble', c=.015, cuts=0, end='Marble', wear=0); sol((w, 1.5 - .3 * i, h), (0, 2.2 + .15 * i, .89 + .16 * i + .08))
        bx((1.3, .6, .75), (0, 2.45, 1.58), mat='Marble', c=.03, cuts=0, end='Marble', wear=0); bx((1.5, .75, .1), (0, 2.45, 2.0), mat='MarbleDark', c=.02, cuts=0, end='MarbleDark', wear=0); sol((1.5, .75, .85), (0, 2.45, 1.63)); lat([(0, 0), (.12, 0), (.13, .04), (.05, .1), (.05, .2), (.24, .34), (.26, .4), (.2, .38), (0, .3)], 14, (0, 2.45, 2.05), mat='Gold'); lat([(.19, .36), (.12, .44), (0, .47)], 9, (0, 2.45, 2.05), mat='Ember', wob=.1); mark('fire', (0, 2.45, 2.5)); mark('light', (0, 2.2, 2.9))
        with at((0, 2.93, 3.45)): ring(.55, .05, (0, 0, 0), (90, 0, 0), 'Gold', 28, 6); [rod([(.62 * math.cos(a), 0, .62 * math.sin(a)), (.82 * math.cos(a), 0, .82 * math.sin(a))], [.03, .008], 5, 'Gold') for a in [math.tau * i / 16 for i in range(16)]]; ball(.2, (0, 0, 0), 'Gold', 12, 1, 6)
        put('Candles', -1.55, 1.1); put('Candles', 1.55, 1.1); put('Bench', -1.6, -.4, 90); put('Bench', 1.6, -.4, 270); put('Rug', 0, -.2, 0)
def Temple_2():
    R = 1.85; o = lambda r, n=16: [(r * math.cos(math.tau * i / n), r * math.sin(math.tau * i / n)) for i in range(n)]; [slab(o(4.1 - .32 * i), .2 * i, .2 * i + .2) for i in range(2)]
    round_room(0, R, (.61, 3.7), .25, mat='Plaster', floor='Marble', ceil='WoodDark', trim='Bronze', inner_=1.1); slab(o(3.46), .3, .6); slab(o(3.3), 3.8, 4.0)
    for i in range(8):
        with at(turn=(0, 0, 45 * i + 22.5)): sol((.5, .5, 3.8), (3.8, 0, 1.9))
    with on(0): lat([(0, 0), (.5, 0), (.5, .12), (.38, .16), (.34, .75), (.46, .85), (.46, .92), (.4, .92), (0, .9)], 12, (0, .75, .61), mat='StonePale', angle=35); sol((.8, .8, .95), (0, .75, 1.08)); lat([(.36, .0), (.2, .1), (0, .14)], 10, (0, .75, 1.5), mat='Ember', wob=.1); mark('fire', (0, .75, 1.7)); mark('light', (0, .4, 2.6)); [around_wall('CandleSmall', a, R, z=.62) for a in (70, 110, 250, 290)]; put('Mat', 0, -.6)
    [sol((.6, .45, 1.9), (s * 1.95, -4.5, .95)) for s in (-1, 1)]
def Barn_2():
    R0 = (-3.85, 3.85, -2.6, 2.6); g = Roof('x', [(0, 6.5), (3., 3.)], off=.2); L = 1.15; Z = 2.95; z = .11
    room(0, R0, (z, 9.), .4, 'StoneRubble', floor='Soil', roof=g, slant='Straw', kick=None)
    with on(0):
        for x in (-3.6, -1.4, L + .1, 3.6): [bm((x, s * 2.75, 3.05), (x, 0, 6.2), .15, .17, 'WoodDark', cuts=1) for s in (-1, 1)]; bm((x, -2.6, 2.75 if x > 0 else 3.1), (x, 2.6, 2.75 if x > 0 else 3.1), .2, .2, 'WoodDark', c=.02, cuts=2)
        [post(L + .1, y, z, 2.7, .22, braces=(90, 270)) for y in (-1.45, 1.6)]
        boards((-1.5, .2), (-1.5, 2.55), z, 1.35, 4); boards((-1.5, -2.55), (-1.5, -1.0), z, 1.35, 4); against(3, 'Trough', .9, R0); straws(120, lambda: ((rnd(-3.7, -1.6), rnd(-2.4, 2.4), z), (rnd(-1, 1), rnd(-1, 1), .12)), .3, .008); mound(.9, 1.4, .08, (-2.7, .4, z), 'Straw', 3, 14); put('Bucket', -3.4, -.7); against(3, 'Barrel', -2.0, R0)
        against(1, 'ToolRack', -.35, R0); against(1, 'Sacks', 1.75, R0); put('Crate', 3.35, -2.15, 180); put('Wheelbarrow', -.3, 1.7, 10); straws(80, lambda: ((rnd(-1.2, 3.4), rnd(-2.4, 2.4), z), (rnd(-1, 1), rnd(-1, 1), .1)), .28, .007); mark('light', (-.4, 0, 3.0))
    ladder_to(0, (L - .55, .3, z), Z, 90, over=.95)
    with on(1, Z):
        planks((L, -2.58, Z - .025), (3.85, -2.58, Z - .025), (3.85, 2.58, Z - .025), (L, 2.58, Z - .025), 11, 'WoodOld', t=.05, wild=.6, cuts=0); [bx((2.75, .13, .16), (2.5, y, Z - .13), mat='WoodDark', c=.01, cuts=1) for y in (-2.2, -1.1, 0, 1.1, 2.2)]; sol((2.9, 5.6, .22), (L + 1.45, 0, Z - .11)); rail([(L + .08, -2.0, Z), (L + .08, -.15, Z)], .95); rail([(L + .08, .75, Z), (L + .08, 2.0, Z)], .95)
        for s in (-1, 1): mound(1.2, .85, 1.0, (2.6, s * 1.75, Z), 'Straw', 6, 18, rough=.12, power=2.); hexa([(1.7, s * 1.75 - .7, Z), (3.5, s * 1.75 - .7, Z), (3.5, s * 1.75 + .7, Z), (1.7, s * 1.75 + .7, Z), (2.1, s * 1.75 - .35, Z + .85), (3.1, s * 1.75 - .35, Z + .85), (3.1, s * 1.75 + .35, Z + .85), (2.1, s * 1.75 + .35, Z + .85)])
        put('Basket', 3.45, .35); straws(60, lambda: ((rnd(1.4, 3.7), rnd(-.9, .9), Z), (rnd(-1, 1), rnd(-1, 1), .1)), .28, .007); lantern(2.4, 0, 6.1, .5)
def TowerHouse_2():
    R0 = (-1.95, 1.95, -1.95, 1.95); R2 = inner(5.5, 5.5, .25); w = .93
    def corner(n, z0, z1, ceil, turn): # two short flights with a landing in the corner
        a, b = 2.0, z1 - z0 - 2.0; m = z0 + a
        with at(turn=(0, 0, turn)):
            for i, (x, y, t, p, q, r) in enumerate(((-1., 1.475, 0, z0, m, a), (1.475, 1.0, 270, m, z1, b))): flight(n, (x, y, p), t, r, q, w, rails='r', steep=45.5)
            with on(n): slab([(1.0, 1.0), (1.95, 1.0), (1.95, 1.95), (1.0, 1.95)], m - .2, m, 'WoodOak')
        x = max(-1.08, -1. + ceil - 2.14 - z0 - .42); f = lambda r: r if turn == 0 else (-r[1], -r[0], -r[3], -r[2]); return [f((x, 1.95, 1.0, 1.95)), f((1.0, 1.95, 1.0 - b, 1.0))]
    z = (.31, 3.6, 6.95, 9.45); h1 = corner(0, z[0], z[1], 3.25, 0); h2 = corner(1, z[1], z[2], 6.6, 180); A = (-1., 1., -2.2, 2.2); g = Roof('x', [(0, 13.2), (2.75, 9.3)], off=.2); h, up = loft_ladder(0, 1.0, 0, 2, z[2], z[3], A)
    room(0, R0, (z[0], 3.4), .3, 'StoneBlocks', foot=.2, floor='Flagstones', up=h1, beams=(5, .13, .15, 'x'), kick=None); room(1, R0, (z[1], 6.75), .3, 'Plaster', hole=h1, up=h2, beams=(5, .13, .15, 'x')); room(2, R2, (z[2], 9.25), .25, 'PlasterOld', hole=h2, up=[h], beams=(6, .13, .13, 'x'), frame=F); up()
    with on(0): put('Table', 1.4, -.9, 90); put('Stool', .62, -.7, 90); against(3, 'Barrel', -.6, R0); against(3, 'Barrel', -1.5, R0); against(1, 'WallLantern', -1.68, R0, 1.95)
    def guards(n, hs, r, s): # around the bent hole
        a, b = hs; k = [(a[0] - .045, 1.93), (a[0] - .045, .955), (.955, .955), (.955, b[2])] if s > 0 else None
        with on(n), at(turn=(0, 0, 0 if s > 0 else 180)):
            q = [(min(a[0], a[1]) - .045 if s > 0 else -max(a[0], a[1]) - .045, r), None]; x = q[0][0]; y = b[2] if s > 0 else -b[3]; rail([(x, r, z[n]), (x, .955, z[n]), (.955, .955, z[n]), (.955, y, z[n])], ends=(True, True))
            if n == 2: rail([(1.995, y, z[n]), (1.995, 1.995, z[n]), (x, 1.995, z[n])])
    guards(1, h1, 1.92, 1); guards(2, h2, 1.95, -1)
    with on(1): against(3, 'Chest', 1.2, R0) ; put('Mat', .0, -.1); lantern(0, 0, 6.65, .3)
    with on(2): against(1, 'Bed', 1.7, R2); against(1, 'Desk', -.6, R2); put('Chair', 1.35, -.6, 90); against(2, 'Trunk', -1.7, R2); lantern(-.6, .6, 9.15, .15)
    room(3, A, (z[3], 11.62), .2, 'WoodOld', floor='WoodOld', roof=g, hole=[h], cap=True)
    with on(3): put('Basket', .7, -1.6); put('Trunk', -.62, -1.35, 90); lantern(0, -1., 11.6, .15)
def TowerHouse_3():
    R = 2.05; R2 = 2.5; z = (.31, 2.98, 5.7); round_room(0, R, (z[0], 2.78), .35, mat='StoneRubble', floor='Flagstones', up=(-202.5, -90), beams=4, z_solid=(0, 2.98), inner_=1.1); turning(0, z[0], z[1], -90, -202.5, 1.1, R, thick=.22)
    with on(0): hearth(polar(R - .03, 58), 58 + 180, z[0], 2.78, 1.2, .65, 'StoneRough', open_=(.7, .75)); around_wall('Barrel', 118, R); put('Stool', .0, .1, 0); around_wall('WallLantern', -26, R, z=2.0)
    gap(1, 2.4, .1, z[1], .95, 2.1); round_room(1, R, (z[1], 5.45), .35, mat='PlasterOld', hole=(-202.5, -90), up=(-45, 78.75), beams=4, z_solid=(2.98, 5.7), inner_=1.1); turning(1, z[1], z[2], -33.75, 78.75, 1.1, R, thick=.22)
    Q = [(*polar(1.06, a), z[1]) for a in [-202.5 + 22.5 * i for i in range(6)]]; 
    with on(1): rail(Q, .92, post=.9); rail([Q[-1], (*polar(R - .06, -90), z[1])], ends=(False, True)); lantern(0, 0, 5.4, .3)
    room(1, (2.2, 3.65, -.85, 1.05), (z[1], 5.1), .2, 'WoodOld', skip=(3,), cap=True, frame=None, kick=None)
    with on(1): put('Chest', 3.25, .1, -90)
    round_room(2, R2, (z[2], 7.75), .33, mat='PlasterOld', hole=(-45, 78.75), inner_=1.1, cap=False, z_solid=(5.7, 7.75))
    with on(2):
        Q = [(*polar(1.06, a), z[2]) for a in [-45 + 11.25 * i for i in range(12)]]; rail(Q, .92, post=.9); rail([(*polar(R - .06, -45), z[2]), Q[0]], ends=(True, False)); a = [-33.75 + 11.25 * i for i in range(11)]; slab_ring(R - .02, R2 + .1, -45, 78.75, 5.5, z[2]); lat([(0, 10.95), (.72, 10.9), (1.15, 10.3), (1.95, 9.), (2.6, 7.85), (R2 - .01, 7.74)], 20, mat='WoodOld', angle=60); [bm((*polar(2.45, a_), 8.0), (*polar(.62, a_), 10.8), .11, .13, 'WoodDark', cuts=0) for a_ in range(0, 360, 60)]; bm((-2.3, 0, 8.35), (2.3, 0, 8.35), .14, .16, 'WoodDark', cuts=1); lantern(0, 0, 8.28, .1); cone(2.55, 7.9, .72, 10.85)
        x, y = polar(1.45, 185); put('Bed', x, y, 98); around_wall('Shelf', -97, R2); around_wall('Trunk', 116, R2); [hexa([(*polar(2.6, 45 * i), 7.8), (*polar(2.6, 45 * i + 45), 7.8), (*polar(.75, 45 * i + 45), 10.7), (*polar(.75, 45 * i), 10.7), (*polar(2.6, 45 * i), 7.95), (*polar(2.6, 45 * i + 45), 7.95), (*polar(.75, 45 * i + 45), 10.9), (*polar(.75, 45 * i), 10.9)]) for i in range(8)]
def slab_ring(r0, r1, a0, a1, z0, z1, mat='Planks', under_='WoodDark', n=10):
    """The strip of a floor between a stair in a narrow tower and the wall of the wider room over it."""
    A = [a0 + (a1 - a0) * i / n for i in range(n + 1)]
    for a, b in zip(A, A[1:]): P = [polar(r0, a), polar(r1, a), polar(r1, b), polar(r0, b)]; sheet([(*q, z1) for q in P], (0, 0, 1), mat); sheet([(*polar(r0, a), z0), (*polar(r0, b), z0), (*polar(r0, b), z1), (*polar(r0, a), z1)], (*[-q for q in polar(1, (a + b) / 2)], 0), under_)
    A = A[::2]; [hexa([(*polar(r, a), z) for z in (z0, z1) for r, a in ((r0 + .06, p), (r1, p), (r1, q), (r0 + .06, q))]) for p, q in zip(A, A[1:])]; [hexa([(*polar(r, a), z) for z in (z1, z1 + .9) for r, a in ((r0 + .06, p), (r1, p), (r1, q), (r0 + .06, q))]) for p, q in zip(A, A[1:])] # too narrow to stand on
def make(kind, v):
    f = globals().get(f'{kind}_{v}')
    if f and not far[0]:
        with within(): f()
