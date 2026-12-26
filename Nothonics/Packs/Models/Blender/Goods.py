"""Kitchen and pantry: sacks, baskets, food, dishes, bottles, pots."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from homekit import *
S = smooth_profile
def grain_heap(r, z, food=None, m='Straw'): pass
def grapes(at, turn=0., n=26, r=.013):
    b = since()
    for i in range(n): t = i / n; q = .036 * (1 - t) ** .6; a = i * 2.4; o = blob((2 * r,) * 3, (q * math.cos(a) * 1.1 + t * .1 - .03, q * math.sin(a) * .8, .012 + .03 * (1 - t) * (.5 + .5 * math.sin(i * 1.9)) + .004), food='grape', sub=1, name='grape')
    tube([(-.03, 0, .045), (-.06, .005, .06)], .003, 4, 'WoodDark')
    for o in added(b): place(o, at, (0, 0, turn))
def ham(at=(0, 0, 0), turn=(0, 0, 0), l=.42, rope=.35):
    """Hangs from its bone; the end of the rope is at `at`."""
    b = since(); f = lathe([(0, -l), (.05, -l * .985), (.095, -l * .88), (.115, -l * .7), (.1, -l * .5), (.062, -l * .3), (.036, -l * .15), (.03, -l * .04), (0, -l * .03)], 16, wobble=.08); place(f, scale=(1, .72, 1)); c = co(f); c[:, 0] += .03 * np.sin(-c[:, 2] / l * 3); put(f, c); as_food(f, 'meat'); food_uv(f, 'fat', lambda p: p.center.x > .035 and p.center.z < -l * .3)
    tube([(0, 0, -l * .1), (0, 0, .012)], [.013, .015], 7, 'Bone'); blob((.045, .03, .03), (0, 0, .015), mat='Bone', sub=1); tube([(.036 * math.cos(a), .034 * math.sin(a), -l * .1 + .006 * math.sin(a)) for a in np.linspace(0, math.tau, 9)[:-1]], .007, 5, 'Rope', closed=True); tube([(0, -.03, -l * .1), (.0, -.012, .03), (0, 0, rope)], .006, 5, 'Rope')
    for o in added(b): place(o, (0, 0, -rope)); place(o, at, turn)
def sausage(points, r=.016):
    for a, b in zip(points, points[1:]): a, b = Vector(a), Vector(b); m = (a + b) / 2; m.z -= .02; o = tube(curve([a, a.lerp(m, .5) - Vector((0, 0, .012)), m, b.lerp(m, .5) - Vector((0, 0, .012)), b], 2), [.003, r * .8, r, r, r, r, r, r * .8, .003], 7); as_food(o, 'meat')
@kind('Furniture/Sacks', 4)
def sacks(v):
    if v == 1: sack(.5, .72, (0, 0, 0)); sack(.44, .6, (.42, -.12, 0), 40, 'Linen', lean=(.05, 0)); b = since(); sack(.42, .64, (0, 0, 0), 0, 'LinenDirty'); [place(o, (0, 0, 0), (-82, 0, 0)) for o in added(b)]; [place(o, (.1, -.62, .165), (0, 0, 60)) for o in added(b)]
    elif v == 2:
        sack(.54, .62, (0, 0, 0), 20, 'Canvas', open='Straw'); q = lathe([(.24, .45), (.16, .5), (0, .53)], 12, mat='Hay')
        for i in range(12): a = i * 2.4; r = .17 * math.sqrt(i / 12); blob((.075, .06, .055), (r * math.cos(a), r * math.sin(a), .53 - r * .25), (rnd(0, 90),) * 3, 'Clay', lumps=.4, sub=1, food='onion')
        sack(.46, .7, (-.42, .12, 0), 80, 'LinenDirty'); g = [blob((.075, .065, .06), (.32 + rnd(-.08, .12), -.25 + rnd(-.12, .1), .03), food='onion', lumps=.3, sub=1) for _ in range(4)]
    elif v == 3: # stacked, three lie and one stands on them
        for i, (x, y, z, a) in enumerate(((-.2, 0, .15, 88), (.24, .02, .15, 94), (.03, .02, .39, 82))): b = since(); sack(.38, .74, (0, 0, 0), 30 * i, ('Canvas', 'Linen', 'LinenDirty')[i]); [place(o, (0, .32, 0), (90, 0, 0)) for o in added(b)]; [place(o, (x, y, z)) for o in added(b)]
        for i in range(5): board((.05, .003, .05), (0, 0, 0), mat='Canvas', bevel=0) if False else None
        board((1.1, .1, .05), (0, -.22, .025), mat='WoodOld'); board((1.1, .1, .05), (0, .24, .025), mat='WoodOld'); [place(o, (0, 0, .045)) for o in bpy.context.scene.objects if o.type == 'MESH' and not o.name.startswith('board')]
    else: # one burst: the grain runs out
        sack(.5, .66, (0, .05, 0), 0, 'LinenDirty', lean=(0, .06)); o = lathe([(.36, 0), (.25, .03), (.12, .075), (0, .1)], 18, (.03, -.33, 0), mat='Straw', wobble=.12); prism(round_line([(-.05, 0), (.06, 0), (.045, .12), (.0, .17), (-.03, .1)], 3), .02, (.02, -.2, .02), (-8, 0, 0), 'Straw', bevel=.004)
        sack(.44, .34, (-.44, .02, 0), 30, 'Canvas', open='Hay'); s = lathe([(0, 0), (.04, .005), (.062, .04), (.06, .06), (.05, .045), (0, .015)], 10, mat='WoodPale'); place(s, (-.42, -.02, .285), (25, 0, 0)); place(tube([(0, 0, 0), (0, .16, 0)], [.011, .013], 6, 'WoodPale'), (-.42, .03, .31), (28, 0, 0))
@kind('Furniture/Basket', 5)
def basket(v):
    if v == 1: # fruit
        weave_basket(.17, .24, .2, handle=.24); lathe([(.225, .13), (.1, .15), (0, .16)], 14, mat='Linen')
        for i, (x, y, z) in enumerate(((-.12, -.09, .19), (.0, -.13, .19), (.12, -.08, .19), (-.14, .04, .19), (-.02, .0, .235), (.1, .05, .2), (-.04, .13, .19), (.09, .15, .19))): (pear if i in (2, 6) else apple)((x, y, z), .047)
        grapes((.05, -.05, .235), 40)
    elif v == 2: # bread under a cloth
        weave_basket(.2, .25, .15, oval=.72, sides=22); b = since()
        def cloth(a, b): x, y = (a - .5) * .7, (b - .5) * .54; r = np.hypot(x / .274, y / .203) + 1e-6; k = np.where(r > 1, (1 + .05 * (1 - np.exp(-(r - 1) * 9))) / r, 1); t = np.arctan2(y, x); return x * k * (1 + .02 * np.sin(t * 9) * (r > 1.05)), y * k * (1 + .02 * np.sin(t * 9) * (r > 1.05)), np.where(r > 1, .184 - .19 * (r - 1), .1 + .084 * r ** 5) + .004 * np.sin(a * 21) * np.sin(b * 17)
        sheet(22, 18, cloth, (.7, .54), 'Linen', .004)
        bread((.36, .15, .13), (-.0, -.06, .115), (0, 0, 8)); bread((.34, .13, .12), (.02, .08, .12), (0, 0, -10), 4); b = since(); bread((.15, .15, .1), (0, 0, 0), cuts=2, long=False); [place(o, (-.05, .0, .21), (6, 10, 0)) for o in added(b)]
    elif v == 3: # wool, spindle
        weave_basket(.2, .27, .24, mat='Wicker')
        for i, (x, y, z, m) in enumerate(((-.12, -.1, .26, 'Wool@main'), (.1, -.12, .26, 'Wool@accent'), (.13, .08, .27, 'Wool@main'), (-.08, .11, .27, 'Wool@trim'), (0, 0, .33, 'Wool@accent'))):
            r = .085; blob((2 * r,) * 3, (x, y, z), mat=m, sub=2)
            for k in range(4): q = Euler((rnd(0, 3), rnd(0, 3), 0)).to_matrix(); tube([Vector((x, y, z)) + q @ Vector((r * 1.02 * math.cos(a), r * 1.02 * math.sin(a), .02 * math.sin(a * 2 + k))) for a in np.linspace(0, math.tau, 15)[:-1]], .0065, 4, m, closed=True)
        for s in (-1, 1): tube([(s * .03, -.05, .3), (s * .13, .06, .54)], [.005, .007], 6, 'WoodPale'); blob((.022,) * 3, (s * .13, .06, .54), mat='WoodDark', sub=1)
    elif v == 4: weave_basket(.2, .29, .32, rows=13, sides=24); [tube(curve([(s * .28, -.07, .3), (s * .33, -.06, .37), (s * .335, 0, .39), (s * .33, .06, .37), (s * .28, .07, .3)], 3), .012, 6, 'Wicker') for s in (-1, 1)]
    else: # eggs in hay, a lid leans on it
        weave_basket(.15, .21, .13, handle=.2, sides=18, rows=6); lathe([(.195, .09), (.1, .12), (0, .1)], 12, mat='Hay', wobble=.06); [egg((.1 * math.cos(a) * k, .1 * math.sin(a) * k, .125 + .012 * (k < .5)), .027) for a, k in [(i * 1.05, 1) for i in range(6)] + [(.3, .35), (2.4, .35), (4.5, .35)]]
@kind('Furniture/CheeseWheels', 2)
def wheels(v):
    if v == 1: board((.62, .4, .03), (0, 0, .045), mat='WoodPale'); [board((.05, .36, .03), (x, 0, .015), mat='WoodOak', along='y') for x in (-.24, .24)]; cheese(.15, .11, (-.13, .03, .06)); cheese(.135, .09, (-.12, .04, .17), (0, 0, 60)); cheese(.12, .1, (.16, .0, .06), (0, 0, -125), .2); cheese(.075, .07, (-.12, .03, .26)); tube([(.0, 0, 0), (.13, 0, 0)], .008, 6, 'WoodDark').data.transform(Matrix.Translation((.05, -.16, .07)))
    else:
        cheese(.2, .13, (0, 0, 0), (0, 0, -115), .16); q = cheese(.2, .13, (0, 0, 0), (0, 0, 0), .87); place(q, (.02, 0, 0), (0, 0, 0)); place(q, (.05, -.24, 0), (0, 0, -20)); b = since(); cheese(.13, .09); [place(o, (-.12, .27, .13), (78, 0, 10)) for o in added(b)]; sheet(10, 8, lambda a, c: ((a - .5) * .34 + .0, (c - .5) * .26, .137 + .004 * np.sin(a * 13 + c * 7) - .0 * a), (.34, .26), 'Linen', .003) if False else None; cheese(.09, .06, (-.03, .02, .13), (0, 0, 30))
@kind('Furniture/HangingHams', 2, ground=False)
def hams(v): # from the origin, where a hook or a beam is
    if v == 1: tube([(-.42, 0, -.03), (.42, 0, -.03)], .02, 8, 'WoodDark'); [tube([(x, 0, -.03), (0, 0, 0)], .006, 5, 'Rope') for x in (-.3, .3)]; ham((-.26, 0, -.04), (0, 0, 20), .44, .16); ham((.02, 0, -.04), (0, 0, 150), .38, .24); ham((.29, 0, -.04), (0, 0, 80), .46, .14); [tube([(x + .026 * math.cos(a), .0, -.03 + .026 * math.sin(a)) for a in np.linspace(0, math.tau, 9)[:-1]], .006, 5, 'Rope', closed=True) for x in (-.26, .02, .29)]
    else:
        tube([(.02 * math.cos(a), 0, -.02 + .02 * math.sin(a)) for a in np.linspace(0, math.tau, 11)[:-1]], .006, 5, 'Iron', closed=True); R = .27
        for x, y, a in ring(3, 1, .5): tube([(0, 0, -.035), (x * R, y * R, -.32)], .005, 4, 'Iron')
        tube([(R * math.cos(a), R * math.sin(a), -.32) for a in np.linspace(0, math.tau, 25)[:-1]], .01, 6, 'Iron', closed=True)
        for i, (x, y, a) in enumerate(ring(6, R, .5)): tube(curve([(x, y, -.31), (x * 1.08, y * 1.08, -.34), (x * 1.04, y * 1.04, -.39), (x * .97, y * .97, -.375)], 2), .005, 5, 'Iron')
        P = ring(6, R * 1.03, .5); ham((P[0][0], P[0][1], -.36), (0, 0, 30), .42, .1); ham((P[3][0], P[3][1], -.36), (0, 0, 200), .38, .12)
        for i in (1, 4): x, y, _ = P[i]; sausage([(x + .05 * math.sin(k * 2.2), y + .03 * math.cos(k * 2.2), -.39 - .115 * k) for k in range(5)])
        x, y, _ = P[2]; [(tube([(x, y, -.38), (x + rnd(-.02, .02), y + rnd(-.02, .02), -.5)], .003, 4, 'Straw'), blob((.06, .06, .055), (x + .035 * math.cos(k * 2), y + .035 * math.sin(k * 2), -.45 - .045 * k), food='onion', sub=2)) for k in range(6)]
        x, y, _ = P[5]; [tube(curve([(x, y, -.38), (x + .02 * math.cos(k), y + .02 * math.sin(k), -.48), (x + .055 * math.cos(k), y + .055 * math.sin(k), -.62)], 3), [.003] * 4 + [.01, .012, .004], 5, 'Moss' if k % 2 else 'Hay') for k in range(9)]
@kind('Furniture/Bread', 3)
def loaves(v):
    if v == 1: bread((.34, .16, .13), (0, 0, 0), (0, 0, 12), 4)
    elif v == 2: # a board with a loaf that is cut
        o = prism(round_line([(-.24, -.12), (.18, -.12), (.2, -.03), (.32, -.02), (.32, .02), (.2, .03), (.18, .12), (-.24, .12)], 3), .022, mat='WoodOak', along='x', bevel=.005); place(o, turn=(90, 0, 0)); place(o, (0, 0, .011)); b = since(); l = bread((.34, .17, .14), (-.03, 0, 0), cuts=4); c = board((.3, .4, .4), (.17, 0, .1), cuts=0, wear=0, bevel=0); cut(l, c); me = l.data; food_uv(l, 'crumb', lambda p: p.normal.x > .95); place(l, (-.03, 0, .022))
        for i, a in enumerate((68, 80)): s = bread((.3, .165, .135)); k = board((1, .4, .4), (.52, 0, 0), cuts=0, wear=0, bevel=0); cut(s, k); k = board((1, .4, .4), (-.505, 0, 0), cuts=0, wear=0, bevel=0); cut(s, k); food_uv(s, 'crumb', lambda p: abs(p.normal.x) > .95); place(s, (0, 0, 0), (0, a, 0)); c = co(s); c[:, 2] -= c[:, 2].min() - .023 - .014 * i; put(s, c); place(s, (.0 + .055 * i, -.01 * i, 0))
    else: bread((.23, .23, .12), (0, 0, 0), cuts=2, long=False); [bread((.1, .09, .065), (.17 * math.cos(a), .17 * math.sin(a), 0), (0, 0, a * 57), 1) for a in (-2.3, -1.5, -.75)]; o = blob((.09, .075, .06), (-.02, -.2, .06) , food='crust') if False else None
@kind('Furniture/Fruit', 3)
def fruit(v):
    if v == 1: pot(S([(.06, 0), (.07, .012), (.055, .025), (.12, .055), (.165, .1)], 2), .012, mat='WoodOak', sides=24); [(apple if i % 3 else pear)(p, .043, *(() if i % 3 == 0 else (('apple', 'greenapple')[i % 2],))) for i, p in enumerate(((-.085, -.04, .1), (.0, -.09, .1), (.085, -.03, .1), (.05, .07, .1), (-.045, .075, .1), (.0, .0, .15)))]; grapes((.05, -.05, .135), -30)
    elif v == 2: # a wide dish on a foot
        pot(S([(.08, 0), (.085, .015), (.03, .05), (.035, .09), (.1, .12), (.2, .15)], 2), .01, mat='Brass', sides=26); grapes((-.07, -.06, .15), 160); grapes((.07, -.08, .15), 20, 22); [blob((.055, .05, .055), p, food='plum', sub=2) for p in ((-.1, .06, .17), (-.05, .1, .17), (0, .06, .18), (.05, .11, .17), (.1, .06, .17), (.0, .0, .185), (-.03, .05, .22), (.04, .06, .215))]
    else: # harvest: a gourd, roots, a cabbage in a trough
        o = pot(S([(.1, 0), (.17, .03), (.215, .1)], 2), .016, mat='WoodPale', sides=22); place(o, scale=(1.45, 1, 1)); lob = lambda c: c * (1 - .14 * np.abs(np.cos(np.arctan2(c[:, 1], c[:, 0]) * 4)) ** 3 * (1 - np.abs(c[:, 2])))[:, None]; o = blob((.23, .23, .17), (-.1, .04, .15), shape=lob, food='pumpkin', sub=3); tube(curve([(-.1, .04, .22), (-.09, .04, .26), (-.06, .03, .28)], 3), [.017, .012, .01, .009, .009, .01, .012], 6, 'WoodOld'); cabbage((.13, .06, .15), .085); [carrot((.0 + .05 * i, -.1 + .01 * i, .1 + .012 * i), (100 + i * 6, 0, 65 - i * 12), .2, .021) for i in range(3)]; [blob((.07, .065, .06), p, food='onion', sub=2) for p in ((-.17, -.1, .12), (-.1, -.13, .125))]
@kind('Furniture/Bottle', 6)
def one_bottle(v):
    k = ('round', 'tall', 'flask', 'squat', 'onion', 'square')[v - 1]; bottle(k, scale=1.35 if v != 2 else 1.15, sides=18, wax={2: 'Wax', 5: 'Wax'}.get(v), string=v in (1, 3), label=v in (2,), stopper='glass' if v == 4 else 'cork')
    if v == 5: # straw around its belly
        n = 18; [tube([(r * 1.36 * math.cos(a), r * 1.36 * math.sin(a), z * 1.35) for a in np.linspace(0, math.tau, n + 1)[:-1]], .0055, 5, 'Straw', closed=True) for r, z in ((.05, .005), (.063, .016), (.071, .027), (.0745, .038), (.077, .049), (.0755, .06), (.072, .07))]
@kind('Furniture/Potion', 6)
def potion(v):
    k = ('round', 'flask', 'vial', 'onion', 'square', 'tall')[v - 1]; s = (1.3, 1.15, 1.5, 1.1, 1.15, .9)[v - 1]; bottle(k, scale=s, sides=18, fill=None, stopper='glass' if v in (2, 4) else 'cork', wax='Wax' if v == 6 else None, string=v in (1, 3))
    p = [(r * s, z * s) for r, z in BOTTLES[k]]; lv = {1: .085, 2: .1, 3: .075, 4: .1, 5: .1, 6: .14}[v] * s; q = [(np.interp(z, [b for a, b in p], [a for a, b in p]) + .0012, z) for z in np.linspace(p[1][1], lv, 6)]
    if k == 'square': o = lathe([(r * 1.27, z) for r, z in q], 4, mat='Glow@glow'); place(o, turn=(0, 0, 45)); modify(o, 'BEVEL', width=.006, segments=1, limit_method='ANGLE', angle_limit=.9)
    else: lathe([(r, z) for r, z in q], 18, mat='Glow@glow')
    r, z = max(p); 
    if v == 1: o = prism([(0, .02), (.012, 0), (0, -.02), (-.012, 0)], .006, (.0, -.064, .135), mat='Gold', bevel=.002); tube([(.022 * math.cos(a), .022 * math.sin(a), .148) for a in np.linspace(0, math.tau, 13)[:-1]], .0035, 5, 'Gold', closed=True)
    if v == 2: [tube(curve([(.073 * math.cos(a), .073 * math.sin(a), .012), (.07 * math.cos(a + .5), .07 * math.sin(a + .5), .05), (.04 * math.cos(a + 1), .04 * math.sin(a + 1), .11), (.023 * math.cos(a + 1.3), .023 * math.sin(a + 1.3), .16)], 3), .0035, 5, 'Silver') for a in (0, 2.09, 4.19)]
    if v == 3: tube([(.029 * math.cos(a), .029 * math.sin(a), .03) for a in np.linspace(0, math.tau, 13)[:-1]], .004, 5, 'Brass', closed=True); tube([(.029 * math.cos(a), .029 * math.sin(a), .1) for a in np.linspace(0, math.tau, 13)[:-1]], .004, 5, 'Brass', closed=True); [tube([(.03 * math.cos(a), .03 * math.sin(a), .03), (.03 * math.cos(a), .03 * math.sin(a), .1)], .0035, 5, 'Brass') for a in (0, 2.09, 4.19)]
    if v == 4: hoop(r * 1.0, z, .012, .003, 'Copper', 20); [hoop(r * .0 + .0365, .125, .008, .003, 'Copper', 14)]; [blob((.012,) * 3, (r * 1.03 * math.cos(a), r * 1.03 * math.sin(a), z), mat='CrystalClear@accent', sub=1) for a in np.linspace(0, math.tau, 7)[:-1]]
    if v == 5: [strap([(-.003, -.059, .006), (-.003, -.059, .125)], .02, .003, 'Leather', 0, (1, 0, 0)), strap([(-.003, .059, .125), (-.003, .059, .006)], .02, .003, 'Leather', 0, (1, 0, 0))]; tube([(.024 * math.cos(a), .024 * math.sin(a), .165) for a in np.linspace(0, math.tau, 13)[:-1]], .004, 5, 'Leather', closed=True)
@kind('Furniture/Mug', 4)
def mug(v):
    h = .13
    if v == 1: # staves and hoops
        for i in range(10): a = i * math.tau / 10; o = lathe([(.036, 0), (.05, 0), (.045, h), (.036, h), (.036, 0)], 1) if False else None
        o = pot([(.05, 0), (.046, h * .5), (.044, h)], .007, mat='WoodOak', sides=20); vary(o, lambda a, z: 1 - .03 * (np.abs(np.sin(a * 5)) < .3)); [hoop(r, z * h, .012, .003, 'Iron', 20) for r, z in ((.0495, .14), (.0455, .8))]; tube(curve([(.045, 0, h * .84), (.078, 0, h * .86), (.085, 0, h * .55), (.075, 0, h * .24), (.048, 0, h * .2)], 3), .0085, 6, 'WoodDark')
    elif v == 2: painted(S([(.04, 0), (.044, .006), (.052, .04), (.046, .085), (.04, .1), (.045, .125)], 2), .006, 'Glaze@main', ring_(0, .012, 'Clay') + zigzag_(.047, .011, 9, .007) + ring_(.074, .078) + ring_(.084, .092) + ring_(.118, .126), 20); tube(curve([(.043, 0, .1), (.072, 0, .108), (.082, 0, .075), (.068, 0, .04), (.05, 0, .035)], 3), .007, 7, 'Glaze@main')
    elif v == 3: # pewter with a lid
        pot(S([(.052, 0), (.055, .008), (.045, .02), (.043, .07), (.042, .13)], 2), .004, mat='Steel', sides=22); [hoop(.0435, z, .006, .003, 'Steel', 22) for z in (.045, .1)]; lathe([(0, .131), (.047, .131), (.047, .137), (.03, .148), (.01, .153), (.01, .16), (0, .163)], 20, mat='Steel'); tube(curve([(.043, 0, .135), (.058, 0, .143), (.082, 0, .11), (.078, 0, .06), (.06, 0, .03), (.045, 0, .032)], 3), .0055, 6, 'Steel'); blob((.012, .02, .02), (.052, 0, .152), mat='Steel', sub=1)
    else: # a drinking horn's cousin: leather and a brass rim
        pot([(.046, 0), (.05, .04), (.046, .09), (.043, .12)], .006, mat='LeatherDark', sides=18); hoop(.043, .115, .014, .003, 'Brass', 18); hoop(.047, .006, .012, .003, 'Brass', 18); tube(curve([(.044, 0, .105), (.075, 0, .11), (.08, 0, .06), (.052, 0, .035)], 3), [.006] * 10, 5, 'Leather'); [tube([(.0, -.052, z), (.0, -.049, z + .01)], .002, 4, 'Linen') for z in np.linspace(.015, .09, 6)]
    if v != 3: lathe([(0, h * .82), (.042, h * .82)], 14, mat='Wool@light') if False else lathe([(.039, h * .8), (0, h * .8)][::-1][::-1], 14, mat='Leather')
def dish(m, r=.13, paint=None):
    if paint: painted([(q * r, z) for q, z in ((.02, .01), (.62, .011), (.95, .022), (1, .022))], .01, m, paint, 26, 0., by=0, name='dish'); return lathe([(0, 0), (r * .6, 0), (r * .66, .006), (r, .018), (r * 1.0, .022)], 26, mat=m)
    return lathe([(0, 0), (r * .6, 0), (r * .66, .006), (r, .018), (r * 1.0, .022), (r * .95, .022), (r * .62, .011), (0, .01)], 26, mat=m)
@kind('Furniture/Plate', 5)
def plate(v):
    if v == 1: # roast fowl
        dish('Steel', .17); o = blob((.2, .15, .13), (0, 0, .07), lumps=.05, sub=3, food='crust', shape=lambda c: c * (1 + .1 * c[:, 0] * (c[:, 2] < .3))[:, None]); [(place(as_food(lathe([(0, 0), (.02, .01), (.032, .04), (.026, .08), (.011, .11), (0, .112)], 9), 'crust'), (.035, s * .05, .075), (-s * 28, 72, 0)), tube([(.125, s * .1, .1), (.16, s * .116, .112)], .007, 6, 'Bone'), blob((.02,) * 3, (.163, s * .118, .113), mat='Bone', sub=1)) for s in (-1, 1)]; [place(as_food(blob((.09, .035, .06), sub=2), 'crust'), (-.02, s * .073, .08), (0, 30, s * 8)) for s in (-1, 1)]; [carrot((-.12 + .02 * i, -.1 - .004 * i, .024), (90, 0, 60 + 20 * i), .1, .012) for i in range(2)]; [blob((.04, .036, .034), (-.1 + .035 * i, .11, .034), food='onion') for i in range(3)]
    elif v == 2: # bread, cheese, an apple
        dish('WoodOak', .15); cheese(.07, .045, (-.05, .03, .012), (0, 0, 20), .72); bread((.12, .09, .06), (.05, .05, .012), (0, 0, 40), 2); apple((.04, -.06, .045), .033); o = tube([(0, 0, 0), (.09, 0, 0)], [.006, .008], 6, 'WoodDark'); place(o, (-.17, -.12, .009), (0, 0, 10)); [blob((.02,) * 3, (-.02 + .02 * i, -.07 + .012 * (i % 2), .022), food='grape', sub=1) for i in range(4)]
    elif v == 3: # a fish on leaves
        dish('Glaze@main', .17, ring_(.112, .116) + wave_(.137, .009, 14, .007) + ring_(.158, .171)); b = since(); blob((.25, .078, .05), shape=lambda c: np.stack([c[:, 0], c[:, 1] * (1 - .55 * smooth(c[:, 0], -.1, 1)) + .04 * c[:, 0], c[:, 2] * (1 - .3 * smooth(c[:, 0], .2, 1))], 1), mat='Scales@coat', sub=3); fin = lambda p: place(prism(round_line(p, 3), .006, mat='Scales@coat', bevel=.002), turn=(90, 0, 0)); fin([(.1, .008), (.13, .014), (.175, .055), (.16, .0), (.175, -.05), (.13, -.01), (.1, -.004)]); fin([(-.03, .03), (.01, .062), (.05, .05), (.04, .02)]); fin([(.0, -.025), (.03, -.052), (.045, -.04), (.035, -.018)]); blob((.012, .012, .006), (-.098, .006, .014), mat='Bone', sub=1); blob((.007, .007, .006), (-.098, .006, .017), mat='Coal', sub=1); tube([(-.075, .03, .017), (-.066, .004, .024), (-.073, -.022, .017)], .0018, 4, 'Scales@coat'); [place(q, (0, 0, .038), (0, 0, 18)) for q in added(b)]; [place(prism(round_line([(0, 0), (.02, .04), (0, .09), (-.02, .04)], 3), .003, mat='Moss', bevel=0), (.02 * i - .03, .05, .016), (80, 0, 30 * i - 40)) for i in range(4)]; [place(as_food(lathe([(0, 0), (.022, 0), (.024, .006), (0, .007)], 10), 'cheese'), (-.05 + .045 * i, -.095 + .01 * i, .02), (8, 0, 0)) for i in range(3)]
    elif v == 4: # stew in a bowl, with a spoon
        pot(S([(.05, 0), (.055, .008), (.09, .03), (.105, .07)], 2), .008, mat='Clay', sides=24); o = lathe([(0, .056), (.09, .056)][::-1], 18, mat='Clay'); as_food(o, 'meat'); [blob((.03, .028, .022), (.05 * math.cos(i * 2.4) * math.sqrt(i / 8) * 1.2, .05 * math.sin(i * 2.4) * math.sqrt(i / 8) * 1.2, .058), (rnd(0, 90),) * 3, food=pick('carrot', 'meat', 'onion', 'cabbage'), sub=1) for i in range(9)]; tube([(.04, .02, .06), (.1, .06, .085), (.16, .1, .105)], [.007, .005, .006], 6, 'WoodPale'); bread((.11, .08, .05), (-.17, -.05, 0), (0, 0, 50), 2)
    else: # empty and scraped: bones and crumbs
        dish('Steel', .14); [tube([(x, y, .018), (x + .06 * math.cos(a), y + .06 * math.sin(a), .022)], [.007, .005, .007][:2], 6, 'Bone') for x, y, a in ((-.04, .02, .4), (.0, -.05, 2.2))]; [blob((.018,) * 3, p, mat='Bone', sub=1) for p in ((-.045, .015, .02), (.02, .045, .023), (.004, -.053, .02), (-.038, -.0, .024))]; o = as_food(blob((.028, .028, .05), (.06, .02, .03), (80, 0, 30), shape=lambda c: c * (.55 + .45 * np.abs(c[:, 2]) ** 1.2)[:, None] * [1, 1, 1]), 'apple'); [blob((.008,) * 3, (rnd(-.08, .08), rnd(-.08, .08), .015), food='crust', sub=1) for _ in range(9)]
@kind('Furniture/Goblet', 3)
def goblet(v):
    if v == 1: pot(S([(.04, 0), (.042, .006), (.012, .03), (.014, .06), (.009, .08), (.03, .1), (.044, .13), (.042, .17)], 3), .004, mat='Silver', sides=22); hoop(.043, .16, .006, .002, 'Gold', 22)
    elif v == 2: # rich, with stones
        pot(S([(.05, 0), (.052, .008), (.018, .025), (.016, .05), (.026, .06), (.016, .07), (.02, .085), (.05, .11), (.055, .15), (.052, .175)], 3), .005, mat='Gold', sides=24); [gemstone((.0555 * math.cos(a), .0555 * math.sin(a), .14), (math.cos(a), math.sin(a), 0), .008, pick('CrystalClear@main', 'CrystalClear@accent')) for a in np.linspace(0, math.tau, 9)[:-1]]; hoop(.0535, .168, .006, .003, 'Gold', 24); hoop(.054, .122, .005, .003, 'Gold', 24)
    else: pot(S([(.042, 0), (.044, .006), (.01, .02), (.012, .045), (.008, .07), (.025, .085), (.046, .12), (.04, .165)], 3), .003, mat='Glass@main', sides=20); [blob((.014,) * 3, (.011 * math.cos(a), .011 * math.sin(a), .047), mat='Glass@accent', sub=1) for a in np.linspace(0, math.tau, 6)[:-1]]
    lathe([(0, .142), (.036, .142)][::-1], 14, mat='Glass@accent') if v != 3 else None
def gemstone(at, out, r, m='CrystalClear@main'):
    b = since(); lathe([(r * 1.25, -r * .2), (r * 1.25, r * .25), (r * .95, r * .3)], 8, mat='Gold'); lathe([(r, 0), (r, r * .35), (r * .6, r * .75), (0, r * .75)], 8, mat=m, angle=5); q = Vector((0, 0, 1)).rotation_difference(Vector(out)).to_matrix().to_4x4()
    for o in added(b): o.data.transform(Matrix.Translation(at) @ q)
@kind('Furniture/Pitcher', 3)
def pitcher(v):
    def lip(o, z0, z1, a=.035): c = co(o); g = np.exp(-(np.arctan2(c[:, 0], -c[:, 1]) / .42) ** 2) * smooth(c[:, 2], z0, z1); c[:, 1] -= g * a; c[:, 2] += g * a * .4; put(o, c); soften(o, 50)
    if v == 1: o = painted(S([(.075, 0), (.08, .01), (.105, .08), (.095, .15), (.062, .21), (.06, .24), (.075, .28)], 2), .008, 'Glaze@main', ring_(.012, .022) + tendril_(.085, .02, 5, .104, .007, .04) + ring_(.137, .143) + ring_(.15, .163) + ring_(.262, .285), 24); lip(o, .23, .28); tube(curve([(0, .058, .255), (0, .115, .27), (0, .14, .2), (0, .12, .12), (0, .097, .1)], 4), .011, 8, 'Glaze@main')
    elif v == 2: o = pot(S([(.06, 0), (.062, .012), (.035, .03), (.06, .07), (.08, .13), (.055, .2), (.035, .25), (.045, .31)], 3), .005, mat='Copper', sides=24); lip(o, .27, .31, .03); tube(curve([(0, .036, .29), (0, .085, .32), (0, .115, .24), (0, .1, .15), (0, .077, .13)], 4), .008, 7, 'Brass'); hoop(.036, .25, .01, .004, 'Brass', 20); hoop(.079, .13, .01, .003, 'Brass', 24)
    else: o = pot([(.085, 0), (.078, .1), (.066, .22), (.07, .25)], .01, mat='WoodPale', sides=22); vary(o, lambda a, z: 1 - .02 * (np.abs(np.sin(a * 5.5)) < .25)); lip(o, .2, .25, .03); [hoop(r, z, .018, .003, 'WoodDark', 22) for r, z in ((.082, .04), (.07, .185))]; o = prism(round_line([(.0, .0), (.055, .02), (.07, .1), (.05, .17), (0, .19), (0, .155), (.03, .14), (.04, .1), (.03, .05), (0, .035)], 3), .02, mat='WoodDark', bevel=.004); place(o, turn=(0, 0, 90)); place(o, (0, .068, .04))
@kind('Furniture/Bucket', 4)
def bucket(v):
    if v in (1, 2): # staves: with water, or empty and old
        m = 'WoodOak' if v == 1 else 'WoodOld'; o = pot([(.125, 0), (.14, .14), (.155, .28)], .016, mat=m, sides=36, wobble=.004, floor=.03); vary(o, lambda a, z: 1 - .025 * (np.abs(np.sin(a * 6)) < .22)); [hoop(r, z, .026, .004, 'Iron' if v == 1 else 'IronRust', 28, .002) for r, z in ((.1305, .05), (.1505, .22))]
        for x in (-1, 1): board((.02, .05, .1), (x * .154, 0, .29), mat=m, along='z', bevel=.005); tube([(x * .15, 0, .315), (x * .176, 0, .315)], .009, 6, 'Iron')
        up = v == 1; p = [(.172 * math.cos(a), 0 if up else -.172 * math.sin(a), .315 + (.2 * math.sin(a) if up else -.02 * math.sin(a))) for a in np.linspace(0, math.pi, 13)]; tube(p, .006, 6, 'Iron'); 
        if v == 1: lathe([(0, .22), (.133, .22)][::-1], 20, mat='Water'); tube([(-.045, 0, .515), (.045, 0, .515)], .013, 8, 'WoodPale')
        else: sheet(12, 10, lambda a, b: (.09 + (b - .5) * .13 + .01 * np.sin(a * 9), -.1 - .08 * np.sin(a * 3.1) + .02 * np.sin(b * 12) + .06 * a, .29 + .02 * np.sin(a * math.pi) - .17 * np.abs(a - .4) * 1.3 + .006 * np.sin(b * 14)), (.34, .16), 'LinenDirty', .005)
    elif v == 3: pot([(.11, 0), (.118, .015), (.15, .26), (.156, .27)], .006, mat='Iron', sides=24); [hoop(r, z, .01, .004, 'Iron', 24) for r, z in ((.1215, .05), (.143, .215))]; [blob((.012, .04, .05), (x * .152, 0, .245), mat='Iron', sub=1) for x in (-1, 1)]; tube([(.16 * math.cos(a), .06 * math.sin(a), .25 + .19 * math.sin(a)) for a in np.linspace(0, math.pi, 13)], .006, 6, 'Iron'); lathe([(.14, .2), (.1, .235), (0, .25)], 10, mat='Coal', wobble=.15); [soften(blob((.06, .05, .045), (.08 * math.cos(i * 2.4) * math.sqrt(i / 9) * 1.2, .08 * math.sin(i * 2.4) * math.sqrt(i / 9) * 1.2, .25), (rnd(0, 90),) * 3, 'Coal', lumps=.6, sub=1), 20) for i in range(10)]
    else: pot([(.13, 0), (.15, .12), (.155, .25), (.162, .26)], .01, mat='LeatherDark', sides=22, wobble=.03); hoop(.156, .245, .02, .004, 'Leather', 22); tube(curve([(-.155, 0, .24), (-.13, 0, .36), (0, 0, .43), (.13, 0, .36), (.155, 0, .24)], 4), .01, 6, 'Rope'); [tube([(x * .15, 0, .24), (x * .175, 0, .235)], .017, 6, 'Rope') for x in (-1, 1)]; [tube([(.151 * math.cos(a), .151 * math.sin(a), .02 + .2 * a / 9), (.1515 * math.cos(a + .02), .1515 * math.sin(a + .02), .035 + .2 * a / 9)], .003, 4, 'Linen') for a in np.linspace(4.5, 4.9, 9)]
def kettle(at, r=.2, m='Iron', legs=True, bail=True, stew=None, lid=False, sides=26):
    b = since(); z = r * .28 if legs else 0; o = pot([(q * r, z + h * r) for q, h in S([(.35, 0), (.8, .14), (1, .55), (.98, .95), (.8, 1.3), (.78, 1.38), (.92, 1.5)], 2)], r * .05, mat=m, sides=sides)
    if legs: [tube([(x * r * .55, y * r * .55, z + r * .12), (x * r * .68, y * r * .68, 0)], [r * .07, r * .05], 6, m) for x, y, a in ring(3, 1, .5)]
    hoop(r * 1.0, z + r * .72, r * .07, r * .02, m, sides); [tube([(x * r * .85, -r * .07, z + r * 1.4), (x * r * 1.08, -r * .06, z + r * 1.36), (x * r * 1.12, 0, z + r * 1.26), (x * r * 1.08, r * .06, z + r * 1.36), (x * r * .85, r * .07, z + r * 1.4)], r * .035, 5, m) for x in (-1, 1)]
    if bail: tube([(r * 1.08 * math.cos(a), 0, z + r * 1.34 + r * .95 * math.sin(a)) for a in np.linspace(0, math.pi, 15)], r * .035, 6, m)
    if stew: lathe([(0, z + r * 1.12), (r * .86, z + r * 1.12)][::-1], sides, mat='Clay', name='stew'); as_food([x for x in added(b) if x.name.startswith('stew')][0], 'meat'); [blob((r * .17, r * .15, r * .12), (r * .62 * math.cos(i * 2.4) * math.sqrt(i / 12), r * .62 * math.sin(i * 2.4) * math.sqrt(i / 12), z + r * 1.13), (rnd(0, 90),) * 3, food=pick('carrot', 'onion', 'cabbage', 'meat'), sub=1) for i in range(12)]
    if lid: lathe([(0, z + r * 1.5), (r * .96, z + r * 1.49), (r * .94, z + r * 1.54), (r * .4, z + r * 1.68), (r * .1, z + r * 1.7), (r * .08, z + r * 1.78), (r * .15, z + r * 1.84), (0, z + r * 1.88)], sides, mat=m)
    for o in added(b): place(o, at)
@kind('Furniture/CookingPots', 3)
def pots(v):
    if v == 1: kettle((-.12, .05, 0), .19, bail=False, lid=True); b = since(); pot(S([(.09, 0), (.12, .02), (.125, .09), (.13, .1)], 2), .005, (0, 0, 0), mat='Copper', sides=22); tube([(.12, 0, .085), (.2, 0, .1), (.33, 0, .115)], [.01, .008, .011], 6, 'Iron'); [place(o, (.22, -.12, 0), (0, 0, -25)) for o in added(b)]
    elif v == 2: # a rack with pans and spoons that hang: stands by itself
        for x in (-1, 1): tube([(x * .42, -.14, 0), (x * .36, 0, .95)], .017, 7, 'WoodDark'); tube([(x * .42, .16, 0), (x * .36, 0, .95)], .017, 7, 'WoodDark')
        tube([(-.45, 0, .93), (.45, 0, .93)], .018, 8, 'WoodDark'); board((.8, .3, .025), (0, .01, .2), mat='WoodOak'); kettle((-.2, 0, .215), .13, 'Copper', False, False, sides=20); b = since(); pot(S([(.08, 0), (.1, .02), (.1, .16)], 2), .006, mat='Clay', sides=18); [place(o, (.17, 0, .215)) for o in added(b)]
        for x, r, m in ((-.25, .11, 'Iron'), (.0, .09, 'Copper')): b = since(); pot([(r * .8, 0), (r, .035)], .005, mat=m, sides=20); tube([(0, r * .95, .03), (0, r + .2, .04)], [.007, .009], 6, m); tube([(0, r + .2 + .014 * math.sin(a) + .012, .04 + .014 * math.cos(a)) for a in np.linspace(0, math.tau, 9)[:-1]], .003, 4, m, closed=True); [place(o, turn=(88, 0, 0)) for o in added(b)]; [place(o, (x, .015, .915 - r - .2), ) for o in added(b)]
        for i, x in enumerate((.17, .25, .33)): tube([(x, -.02, .92), (x, -.02, .66)], .006, 5, 'WoodPale'); blob((.055, .018, .075), (x, -.022, .63), mat='WoodPale' if i else 'Iron', sub=2)
    else: kettle((0, 0, 0), .17, 'Copper', False, True); kettle((.36, .08, 0), .12, 'Iron', True, False, stew=True, sides=20); o = board((.42, .26, .025), (-.33, -.1, .0125), (0, 0, 14), 'WoodPale'); [carrot((-.38 + .04 * i, -.16, .04), (90, 0, 10 * i), .17, .017) for i in range(3)]; blob((.075, .075, .065), (-.24, -.06, .055), food='onion'); [place(as_food(lathe([(0, 0), (.02, 0), (.02, .006), (0, .006)], 9), 'carrot'), (-.27 + .02 * i, -.15 + .01 * (i % 2), .027), (rnd(-15, 15), 0, 0)) for i in range(4)]
@kind('Furniture/Cauldron', 3)
def cauldron(v): # over a fire
    H = 1.35 if v != 3 else .0
    if v == 1: # hangs on a tripod of poles
        for x, y, a in ring(3, 1, -math.pi / 2 + .5): tube([(x * .62, y * .62, 0), (x * .05, y * .05, 1.42), (-x * .04, -y * .04, 1.56)], [.03, .026, .022], 7, 'BarkOak')
        tube([(.05 * math.cos(a), .05 * math.sin(a), 1.38 + .003 * a) for a in np.linspace(0, 18, 36)], .011, 5, 'Rope'); chain([(0, 0, 1.4), (0, 0, .98)], .06, .006); kettle((0, 0, .36), .27, bail=True, legs=False, stew=True); fz = .16
        for x, y, a in ring(9, .42): rock((.17, .14, .13), int(a * 10) + 3, 60, 'StoneRough').data.transform(Matrix.Translation((x, y, 0)) @ Matrix.Rotation(a, 4, 'Z'))
    elif v == 2: # stands on three legs of its own, wide, with rings
        kettle((0, 0, .1), .36, stew=True, bail=False); [tube([(x * .2, y * .2, .24), (x * .29, y * .29, .0)], [.04, .028], 7, 'Iron') for x, y, a in ring(3, 1, .5)]; [tube([(s * .4 + .05 * math.cos(a) * .3, .05 * math.cos(a), .59 + .055 * math.sin(a)) for a in np.linspace(0, math.tau, 13)[:-1]], .011, 6, 'Iron', closed=True) for s in (-1, 1)]; tube(curve([(.1, .1, .62), (.25, .2, .85), (.33, .27, 1.0)], 3), .016, 7, 'WoodOak'); fz = .1
    else: # on a frame with an arm of iron
        for x in (-1, 1): board((.05, .05, 1.15), (x * .52, 0, .575), mat='Iron', along='z', wear=.002); [tube([(x * .52, s * .02, .3), (x * .52, s * .24, 0)], .016, 6, 'Iron') for s in (-1, 1)]; tube(curve([(x * .52, 0, 1.14), (x * .52, 0, 1.24), (x * .45, 0, 1.26), (x * .44, 0, 1.19)], 3), .012, 6, 'Iron')
        tube([(-.62, 0, 1.17), (.62, 0, 1.17)], .021, 8, 'Iron'); tube(curve([(0, 0, 1.2), (.02, 0, 1.17), (0, 0, 1.1), (0, 0, 1.0), (.03, 0, .96), (0, 0, .93)], 3), .009, 6, 'Iron'); kettle((0, 0, .34), .26, 'Copper', False, True, stew=True); b = since(); kettle((0, 0, 0), .11, 'Iron', False, True, sides=18); [place(o, (.34, 0, .86)) for o in added(b)]; tube([(.34, 0, 1.19), (.34, 0, 1.125)], .007, 5, 'Iron'); fz = .14
    if v != 2 or True: [tube([(math.cos(a) * .3, math.sin(a) * .3, .04), (-math.cos(a) * .05, -math.sin(a) * .05, .1 + .02 * i)], [.035, .03], 7, 'BarkOak' if i % 2 else 'Coal') for i, a in enumerate((.3, 1.6, 2.8, 4.1, 5.3))]; lathe([(.3, .0), (.18, .03), (0, .05)], 12, mat='Coal', wobble=.12); [soften(blob((.07, .06, .05), (.14 * math.cos(i * 2.4) * math.sqrt(i / 8), .14 * math.sin(i * 2.4) * math.sqrt(i / 8), .055), (rnd(0, 90),) * 3, 'Ember', lumps=.5, sub=1), 20) for i in range(8)]
    empty('fire', (0, 0, fz)); empty('smoke', (0, 0, .9))
@kind('Furniture/Broom', 2)
def broom(v): # leans at the wall behind it (+y)
    b = since()
    if v == 1:
        tube([(0, 0, .3), (.006, 0, .8), (0, 0, 1.45)], [.015, .014, .012], 7, 'WoodPale'); n = 26
        for i in range(n): a = i * 2.4; r = .035 * math.sqrt(i / n); tube([(r * math.cos(a), r * math.sin(a), .5), (r * 1.5 * math.cos(a), r * 1.2 * math.sin(a), .28), (r * 3.6 * math.cos(a) + rnd(-.01, .01), r * 2 * math.sin(a), rnd(0, .03))], [.006, .008, .003], 4, 'Straw')
        lathe([(0, 0.05), (.06, .06), (.05, .25), (.036, .42), (.03, .5), (0, .51)], 10, mat='Straw', wobble=.05); [tube([(.043 * math.cos(a), .043 * math.sin(a), z) for a in np.linspace(0, math.tau, 11)[:-1]], .0055, 5, 'Rope', closed=True) for z in (.37, .4, .43)]
    else:
        tube([(0, 0, .22), (0, 0, 1.4)], [.015, .013], 8, 'WoodOak'); board((.38, .055, .045), (0, 0, .2), mat='WoodDark'); [tube([(-.17 + .0262 * (i // 2), (-1) ** i * .013, .19), (-.19 + .0295 * (i // 2) + rnd(-.008, .008), (-1) ** i * .025, rnd(0, .012))], [.013, .009], 5, 'Straw') for i in range(28)]
    for o in added(b): place(o, (0, -.2, 0), (-9, 0, 0))
@kind('Furniture/Washstand', 2)
def washstand(v):
    if v == 1:
        W3, D, H = .66, .46, .78; o = prism([(-W3 / 2, -D / 2), (W3 / 2, -D / 2), (W3 / 2, D / 2), (-W3 / 2, D / 2)], .03, mat='WoodOak', along='x'); place(o, turn=(90, 0, 0)); place(o, (0, 0, H - .015)); [turned_leg(H - .03, .03, (x * .27, y * .17, 0), mat='WoodOak', style=0) for x in (-1, 1) for y in (-1, 1)]; board((.6, .38, .025), (0, 0, .2), mat='WoodOak'); [board((.5, .02, .08), (0, y * .17, H - .07), mat='WoodOak') for y in (-1, 1)]; [board((.02, .3, .08), (x * .27, 0, H - .07), mat='WoodOak', along='y') for x in (-1, 1)]
        pot(S([(.08, 0), (.1, .015), (.17, .06), (.2, .1), (.215, .1)], 2), .01, (-.05, 0, H), mat='Glaze@main', sides=26); lathe([(0, H + .07), (.165, H + .07)][::-1], 22, (-.05, 0, 0), mat='Water'); group(pitcher, 1, at=(0, 0, .213)); board((.36, .025, .26), (0, .21, H + .13), mat='WoodOak'); board((W3, .02, .03), (0, -D / 2 - .06, H - .06), mat='WoodDark'); [board((.02, .07, .025), (x * .28, -D / 2 - .03, H - .06), mat='WoodDark', along='y') for x in (-1, 1)]; f = lambda u, w: (.12 + (u - .5) * .22, -D / 2 - .06 - .018 * np.cos((w - .5) * 9) * (np.abs(w - .5) < .17) - .02 * np.sign(w - .5) * -1 + .008 * np.sin(u * 18), H - .045 - np.abs(w - .5) * .7 + .0); sheet(12, 20, f, (.22, .6), 'Linen', .005)
    else: # iron, with three legs, a copper basin and a ring for the towel
        H = .75; [tube(curve([(x * .22, y * .22, 0), (x * .14, y * .14, .25), (x * .1, y * .1, .42), (x * .2, y * .2, H)], 4), .012, 7, 'Iron') for x, y, a in ring(3, 1, .52)]; tube([(.205 * math.cos(a), .205 * math.sin(a), H) for a in np.linspace(0, math.tau, 25)[:-1]], .011, 6, 'Iron', closed=True); pot(S([(.06, -.1), (.12, -.08), (.19, 0), (.225, .035), (.235, .035)], 2), .006, (0, 0, H), mat='Copper', sides=28); lathe([(0, H), (.18, H)][::-1], 22, mat='Water'); lathe([(0, .245), (.13, .245), (.14, .26), (0, .262)], 18, mat='Iron'); group(pitcher, 2, at=(0, 0, .262), scale=.8); tube(curve([(.2, 0, H), (.3, 0, H - .02), (.32, .1, H - .02), (.32, -.12, H - .02)], 4), .008, 6, 'Iron'); sheet(8, 18, lambda u, w: (.32 + .02 * np.sign(w - .5) + .006 * np.sin(u * 16), -.0 + (u - .5) * .16, H - .005 - np.abs(w - .5) * .62), (.16, .6), 'Linen', .005)
@kind('Furniture/SpiceRack', 3)
def spices(v): # on a wall: its back is at y = +0.08, its middle at 0
    if v == 1:
        W3, H, D = .7, .62, .14
        for x in (-1, 1): o = prism(round_line([(-D / 2, -H / 2), (D / 2, -H / 2), (D / 2, H / 2), (.02, H / 2 + .03), (-.03, H * .3), (-D / 2, H * .22), (-.045, .02), (-D / 2, -.08)], 2), .022, mat='WoodDark', bevel=.004); place(o, turn=(0, 0, 90)); place(o, (x * (W3 - .022) / 2, 0, 0))
        board((W3 - .04, .012, H), (0, D / 2 - .006, 0), mat='WoodDark'); zs = (-.29, -.07, .15); [board((W3 - .04, D - .015, .018), (0, 0, z), mat='WoodDark') for z in zs]; [tube([(-W3 / 2 + .02, -D / 2 + .012, z + .06), (W3 / 2 - .02, -D / 2 + .012, z + .06)], .006, 5, 'WoodPale') for z in zs[:2]]
        for j, z in enumerate(zs):
            for i in range(6): x = -.27 + i * .108; pot([(.03, 0), (.038, .008), (.036, .085), (.026, .1), (.03, .112)], .006, (x, 0, z + .009), mat=pick('Clay', 'Glaze@main', 'Terracotta', 'Glaze@trim'), sides=12); lathe([(0, .108), (.031, .108), (.033, .118), (.011, .124), (.012, .136), (0, .14)], 9, (x, 0, z + .009), mat='WoodPale')
    elif v == 2: # drawers
        W3, H, D = .6, .5, .15; board((W3, D, .022), (0, 0, H / 2 - .011), mat='WoodOak'); board((W3, D, .022), (0, 0, -H / 2 + .011), mat='WoodOak'); [board((.022, D, H - .044), (x * (W3 / 2 - .011), 0, 0), mat='WoodOak', along='z') for x in (-1, 1)]; board((W3 - .04, .012, H - .04), (0, D / 2 - .006, 0), mat='WoodOak'); prism(round_line([(-W3 / 2, 0), (W3 / 2, 0), (.2, .05), (.08, .055), (0, .1), (-.08, .055), (-.2, .05)], 3), .02, (0, D / 2 - .01, H / 2), mat='WoodOak'); [prism([(0, 0), (.006, 0), (.006, H - .044), (0, H - .044)], D - .03, (-.003 + (i - 1.5) * .139, 0, -H / 2 + .022), mat='WoodDark', bevel=0) for i in (1, 2, 3)]
        for i in range(4):
            for j in range(4): x, z = (i - 1.5) * .139, (j - 1.5) * .113; out = .045 if (i, j) == (2, 1) else 0; board((.128, .1, .102), (x, -.02 - out, z), mat=pick('WoodPale', 'WoodRed', 'WoodPale'), bevel=.004); place(lathe([(0, 0), (.005, 0), (.005, .006), (.011, .013), (0, .019)], 7, mat='Brass'), (x, -.071 - out, z), (90, 0, 0))
    else: # bunches and garlands on a pole, strings of onions: herbs
        board((.85, .03, .08), (0, .065, .22), mat='WoodOld'); [tube([(x, .06, .23), (x, -.05, .24), (x, -.055, .28)], .009, 6, 'WoodDark') for x in (-.35, 0, .35)]; tube([(-.42, -.04, .25), (.42, -.04, .25)], .011, 7, 'WoodPale')
        for i, x in enumerate((-.34, -.22, -.1, .22, .34)):
            m = ('Moss', 'Hay', 'Moss', 'Straw', 'Moss')[i]; tube([(x + .013 * math.cos(a), -.04 + .013 * math.sin(a), .15) for a in np.linspace(0, math.tau, 8)[:-1]], .004, 4, 'Rope', closed=True); tube([(x, -.04, .25), (x, -.04, .16)], .003, 4, 'Rope')
            for k in range(13): a = k * 2.4; r = .06 * math.sqrt(k / 13); tube([(x + r * .15 * math.cos(a), -.04 + r * .15 * math.sin(a), .19), (x + r * .3 * math.cos(a), -.04 + r * .3 * math.sin(a), .1), (x + r * math.cos(a), -.04 + r * .8 * math.sin(a), rnd(-.12, -.02))], [.002, .004, pick(.004, .012)], 4, m)
        [blob((.055, .055, .05), (.06 + .024 * math.cos(k * 2.3), -.04 + .024 * math.sin(k * 2.3), .13 - .034 * k), food='onion', sub=2) for k in range(9)]; tube([(.06, -.04, .25), (.06, -.04, .0)], .005, 4, 'Straw')
run()
