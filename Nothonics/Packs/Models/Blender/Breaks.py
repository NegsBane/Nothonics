"""What shatters in the game: crates, barrels, pottery, tables, chairs, shelves, chests, torches, chandeliers. Every node is a piece of closed, solid parts."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from homekit import *
W = .0018 # how uneven the boards are: little, so that they touch
def bd(size, at, turn=(0, 0, 0), m='WoodOak', along='x', bevel=.007, name='board', nails=(), wear=W, cuts=2):
    """A board; nails: places (x, y, z) and where they look, joined to it."""
    o = board(size, at, turn, m, along, bevel, wear, cuts, name); n = [stud(p, d) for p, d in nails]; return join([o] + n, name) if n else o
def stud(at, out, r=.011, m='Iron'):
    """The head of a nail as a closed piece."""
    o = lathe([(0, -.4 * r), (r * .9, -.4 * r), (r, .1 * r), (.6 * r, .45 * r), (0, .52 * r)], 6, mat=m); o.data.transform(Matrix.Translation(at) @ Vector((0, 0, 1)).rotation_difference(Vector(out)).to_matrix().to_4x4()); return o
def walls(w, d, z0, h, rows, t, m, gap=.0, skip=(), nails=True, names='board', upright=False, bevel=.007):
    """The four sides of a case from boards that lie, or stand."""
    for side in range(4):
        long = w if side % 2 == 0 else d - 2 * t; off = (d if side % 2 == 0 else w) / 2 - t / 2; a = side * 90
        for i in range(rows):
            if (side, i) in skip: continue
            k = m if isinstance(m, str) else pick(*m); q = Matrix.Rotation(math.radians(a), 4, 'Z')
            if upright: s = long / rows; o = bd((s - gap, t, h), ((i - (rows - 1) / 2) * s, -off, z0 + h / 2), m=k, along='z', name=names, bevel=bevel)
            else:
                s = h / rows; z = z0 + (i + .5) * s; o = bd((long, t, s - gap), (0, -off, z), (0, rnd(-.4, .4) if gap else 0, 0), k, name=names, bevel=bevel, nails=[((x * (w / 2 - t * 2.2), -off - t / 2, z + s * .22 * u), (0, -1, 0)) for x in (-1, 1) for u in (-1, 1)] if nails and side % 2 == 0 else ())
            o.data.transform(q)

@kind('Breakables/Crate', 5, pieces=True)
def crate(v, s=.86, big=True):
    t = s * .028; b = s * .1; h = s
    if v == 1: # posts, lying boards, a cross brace on each side
        for x in (-1, 1):
            for y in (-1, 1): bd((b, b, h), (x * (s - b) / 2, y * (s - b) / 2, h / 2), along='z', m='WoodDark', name='post')
        for a in range(4):
            for i in range(3): z = b * .3 + (h - b * .3) * (i + .5) / 3.02; o = bd((s - 2 * b, t, h / 3.1 - .004), (0, -s / 2 + b * .45, z), m=pick('WoodOak', 'WoodPale', 'WoodOak')); o.data.transform(Matrix.Rotation(a * math.pi / 2, 4, 'Z'))
            q = (s - 2 * b); o = bd((math.hypot(q, h) * .93, t * 1.1, b * .8), (0, -s / 2 + b * .45 - t * 1.02, h / 2), (0, (-1) ** a * math.degrees(math.atan2(h * .9, q)), 0), 'WoodDark', name='brace', nails=()) if big or a % 2 == 0 else None
            if o: o.data.transform(Matrix.Rotation(a * math.pi / 2, 4, 'Z'))
        for i in range(3): bd((s * 1.0, s / 3 - .005, t * 1.2), (0, (i - 1) * s / 3, h + t * .6), m=pick('WoodOak', 'WoodPale'), nails=[((x * (s - b) / 2, (i - 1) * s / 3 + y * s * .09, h + t * 1.2), (0, 0, 1)) for x in (-1, 1) for y in (-1, 1)])
        bd((s - 2 * b, s - 2 * b, t), (0, 0, b * .5), name='floor')
    elif v == 2: # iron corners
        walls(s, s, .03, h - .06, 2, t * 1.2, ('WoodRed', 'WoodDark'), .002, nails=False)
        bd((s - .02, s - .02, .03), (0, 0, .015), m='WoodDark', name='floor')
        for i in range(3): bd((s - .01, s / 3 - .004, .034), (0, (i - 1) * s / 3, h - .012), m='WoodDark', name='lid')
        for x in (-1, 1):
            for y in (-1, 1):
                for z in (0, 1): k = s * .2; L = [(0, 0), (k, 0), (k * .75, k * .25), (k * .25, k * .75), (0, k)]; q = [prism(L, .008, (0, -.004, 0), mat='Iron', bevel=.002), place(prism(L, .008, (0, .004, 0), mat='Iron', bevel=.002), turn=(0, 0, 90))]; c = join(q + [stud((k * .35, -.008, k * .3), (0, -1, 0)), stud((-.008, k * .35, k * .3), (-1, 0, 0))], 'corner'); place(c, scale=(1, 1, -1 if z else 1)); place(c, (-s / 2, -s / 2, .0 if not z else h + .006)); place(c, scale=(-x, -y, 1))
        for y in (-1, 1): strap([(y * s * .505, a * s * .11, z) for a, z in ((-1, h * .68), (-.8, h * .6), (.8, h * .6), (1, h * .68))], .03, .012, 'Iron', 0, (1, 0, 0), name='grip')
    elif v == 3: # open, with apples, roots or cabbages from the garden
        hh = h * .8
        for x in (-1, 1):
            for y in (-1, 1): bd((b * .8, b * .8, hh), (x * (s / 2 - b * .4 - t), y * (s / 2 - b * .4 - t), hh / 2), along='z', m='WoodPale', name='post')
        walls(s, s, .03, hh - .02, 3, t, ('WoodPale', 'WoodOak', 'WoodOld'), .045, nails=True, names='slat')
        bd((s - 2 * t, s - 2 * t, t), (0, 0, .04), m='WoodPale', name='floor'); f = lathe([(0, .05), (s * .43, .05), (s * .42, hh * .8), (s * .2, hh * .88), (0, hh * .9)], 4, turn=(0, 0, 45), mat='Straw', name='straw'); place(f, scale=(1.26, 1.26, 1))
        if big:
            for x, y, r in ((-.24, -.22, .13), (.05, -.25, .125), (.27, -.12, .12), (-.27, .07, .125), (-.0, .03, .14), (.25, .2, .13), (-.1, .28, .12)): b0 = since(); cabbage((x, y, hh * .86 + r * .35), r)
        else:
            for x, y in ((-.13, -.14), (0, -.15), (.13, -.13), (-.15, 0), (0, 0), (.14, .01), (-.12, .14), (.02, .15), (.14, .13)): apple((x, y, hh * .86 + .035), .062, stem=False)
    elif v == 4: # light, with battens, rope grips and a lid that is not quite shut
        walls(s, s * .94, .05, h - .1, 3, t * 1.1, ('WoodPale', 'WoodOak'), .003)
        for y in (-1, 1): bd((s * 1.0, .07, .05), (0, y * s * .34, .025), m='WoodOld', name='foot')
        for x in (-1, 1): bd((.03, s * .5, .07), (x * (s / 2 + .014), 0, h * .68), along='y', m='WoodDark', name='batten'); tube(curve([(x * (s / 2 + .03), -s * .17, h * .68), (x * (s / 2 + .055), -s * .13, h * .57), (x * (s / 2 + .06), 0, h * .5), (x * (s / 2 + .055), s * .13, h * .57), (x * (s / 2 + .03), s * .17, h * .68)], 3), .014, 6, 'Rope', 'rope')
        for i in range(3): bd((s * 1.02, s * .94 / 3 - .004, t * 1.1), (0, (i - 1) * s * .94 / 3, h - .05 + t * .6), (0, 0, 0), pick('WoodPale', 'WoodOak'), name='lid')
        for x in (-1, 1): bd((.075, s * .9, t), (x * s * .33, 0, h - .05 + t * 1.65), (0, 0, 2 * x), 'WoodDark', 'y', name='batten', nails=[((x * s * .33, y * s * .3, h - .05 + t * 2.15), (0, 0, 1)) for y in (-1, 0, 1)])
    else: # old: a board gone, straw comes out, the lid lies askew
        for x in (-1, 1):
            for y in (-1, 1): bd((b * .9, b * .9, h * (.97 if x + y else .9)), (x * (s - b) / 2, y * (s - b) / 2, h * (.485 if x + y else .45)), (rnd(-1, 1), rnd(-1, 1), 0), m='WoodOld', along='z', name='post')
        for a in range(4):
            for i in range(4):
                if (a, i) in ((0, 2), (1, 3)): continue
                z = .03 + (h * .93) * (i + .5) / 4; o = bd((s * (.99 if (a + i) % 3 else .9), t, h * .93 / 4 - .012), (0 if (a + i) % 3 else -.03, -s / 2 - t * .3, z), (0, rnd(-2.2, 2.2), 0), pick('WoodOld', 'WoodOld', 'WoodOak'), nails=[((k * s * .42, -s / 2 - t * .8, z), (0, -1, 0)) for k in (-1, 1)]); o.data.transform(Matrix.Rotation(a * math.pi / 2, 4, 'Z'))
        q = [(-s * .44, 0), (-s * .1, 0), (-s * .06, h * .1), (-s * .16, h * .13), (-s * .2, h * .2), (-s * .44, h * .19)]; prism(q, t, (0, -s / 2 - t * .3, h * .5), mat='WoodOld', along='x', name='broken')
        bd((s * .92, s * .92, t), (0, 0, .03), m='WoodOld', name='floor'); f = lathe([(0, .045), (s * .4, .045), (s * .41, h * .5), (s * .36, h * .74), (s * .12, h * .8), (0, h * .8)], 8, mat='Hay', wobble=.1, name='straw')
        for i, (y, a, x) in enumerate(((-.29, 5, .02), (.02, -3, -.03), (.3, 14, .08))): bd((s * 1.04, s * .28, t * 1.1), (x, y * s, h * .97 + t * .4 + i * .003), (0, 0, a * .8), 'WoodOld', name='lid')
@kind('Breakables/Box', 5, pieces=True)
def box(v):
    if v < 4: crate((1, 3, 4)[v - 1], .55, False)
    elif v == 4: # a flat case with rounded lid boards and leather bands
        w, d, h = .58, .42, .34; walls(w, d, .02, h, 2, .02, 'WoodRed', .002, nails=False); bd((w - .01, d - .01, .02), (0, 0, .01), m='WoodRed', name='floor')
        for i, (y, a) in enumerate(((-.148, 22), (0, 0), (.148, -22))): bd((w + .02, .15, .02), (0, y, h + .035 - abs(y) * .2), (a * .9, 0, 0), 'WoodRed', name='lid')
        for x in (-1, 1): strap([(x * .17, -d / 2 - .001, .03), (x * .17, -d / 2 - .001, h * .5), (x * .17, -d / 2 - .001, h + .005), (x * .17, -d * .42, h + .035), (x * .17, -d * .16, h + .052), (x * .17, d * .16, h + .052), (x * .17, d * .42, h + .035), (x * .17, d / 2 + .001, h + .005), (x * .17, d / 2 + .001, .03)], .045, .007, 'LeatherDark', 0, (1, 0, 0), name='band')
        join([board((.05, .012, .06), (x * .17, -d / 2 - .012, h * .72), mat='Brass', bevel=.003, wear=0) for x in (-1, 1)], 'buckle'); tube(curve([(-.06, 0, h + .05), (-.05, 0, h + .085), (.05, 0, h + .085), (.06, 0, h + .05)], 4), .009, 6, 'LeatherDark', 'grip')
    else: # a parcel box with straw and jars
        s = .5; h = .36; walls(s, s, .02, h, 2, .02, ('WoodOld', 'WoodPale'), .014); bd((s - .01, s - .01, .02), (0, 0, .01), m='WoodOld', name='floor'); lathe([(0, .025), (s * .62, .025), (s * .62, h * .8), (s * .3, h * .9), (0, h * .92)], 4, turn=(0, 0, 45), mat='Straw', name='straw')
        for i, (x, y, m) in enumerate(((-.12, -.12, 'Clay'), (.12, -.1, 'Terracotta'), (.0, .11, 'Clay'), (.16, .13, 'Terracotta'), (-.16, .12, 'Clay'))): z = h * .72; j = pot([(.05, 0), (.075, .05), (.075, .11), (.045, .15), (.05, .17)], .012, (x, y, z), (rnd(-12, 12), rnd(-12, 12), 0), m, 12, name='jar'); l = lathe([(0, .16), (.05, .16), (.058, .17), (.045, .185), (0, .19)], 10, (x, y, z), mat='Linen', name='jar'); join([j, l], 'jar')

RB = lambda z, H=.95: .335 - .065 * ((z / H - .5) * 2) ** 2
def stave(a0, a1, z0=0., z1=.95, t=.024, m='WoodOak', off=0., R=RB, name='stave', nz=6, na=2, top=None):
    V = []; F = []; n = na + 1
    for i in range(nz + 1):
        for q in range(2):
            for j in range(n): a = a0 + (a1 - a0) * j / na; z = z0 + (z1 - z0) * i / nz; z = z if not top or i < nz else z + top * (j / na - .5); r = R(z) + off - t * q; V.append((r * math.cos(a), r * math.sin(a), z))
    k = 2 * n
    for i in range(nz):
        for j in range(na): F += [(i * k + j, i * k + j + 1, i * k + k + j + 1, i * k + k + j), (i * k + n + j + 1, i * k + n + j, i * k + k + n + j, i * k + k + n + j + 1)]
        F += [(i * k + n, i * k, i * k + k, i * k + k + n), (i * k + na, i * k + na + n, i * k + k + na + n, i * k + k + na)]
    for i, s in ((0, 1), (nz, -1)):
        for j in range(na): F.append(tuple([(i * k + j + 1, i * k + j, i * k + n + j, i * k + n + j + 1)][0][::s]))
    o = new(name, V, F, m); modify(o, 'BEVEL', width=.004, segments=1, limit_method='ANGLE', angle_limit=.9); grain_uv(o, 'z'); return soften(o, 35)
def head(r, z, t, n, m, turn=0., name='lid', skip=()):
    """Boards that make a round lid."""
    for i in range(n):
        if i in skip: continue
        lo, hi = -r + 2 * r * i / n + .001, -r + 2 * r * (i + 1) / n - .001; ys = np.linspace(lo, hi, 5); e = lambda y: math.sqrt(max(r * r - y * y, 0)) + .004
        o = prism([(e(y), y) for y in ys] + [(-e(y), y) for y in ys[::-1]], t, mat=m, along='x', name=name, bevel=.003); place(o, turn=(90, 0, 0)); place(o, (0, 0, z), (0, 0, turn))
def band(z, wide=.044, m='Iron', R=RB, t=.007, tilt=0., rivet=True):
    o = lathe([(R(z - wide / 2) - .004, z - wide / 2), (R(z - wide / 2) + t, z - wide / 2), (R(z + wide / 2) + t, z + wide / 2), (R(z + wide / 2) - .004, z + wide / 2), (R(z - wide / 2) - .004, z - wide / 2)], 28, mat=m, name='hoop', angle=40)
    a = rnd(0, 6.3); c = [stud(((R(z) + t) * math.cos(a + k), (R(z) + t) * math.sin(a + k), z), (math.cos(a), math.sin(a), 0), .009, m) for k in (0, .09)] if rivet else []
    o = join([o] + c, 'hoop'); return place(o, (0, 0, z), (tilt, 0, 0)) if place(o, (0, 0, -z)) else o
@kind('Breakables/Barrel', 5, pieces=True)
def barrel(v):
    n = 14 if v in (1, 5) else 12; m = {1: ('WoodOak',), 2: ('WoodDark', 'WoodOak'), 3: ('WoodPale', 'WoodOak'), 4: ('WoodRed', 'WoodDark'), 5: ('WoodOld',)}[v]
    if v == 4: # stout, with many bands, and lies in no way like the others: a tap and a domed lid
        R = lambda z: .345 - .05 * ((z / .95 - .42) * 1.8) ** 2
    else: R = RB
    for i in range(n):
        a = i * math.tau / n; e = math.tau / n - .006; z1 = .95 + rnd(-.004, .004); top = 0
        if v == 5 and i in (3, 9): z1 = .95 - (.27 if i == 3 else .12); top = .09
        stave(a, a + e, 0, z1, m=pick(*m), off=rnd(-.002, .003) if v != 5 else rnd(-.004, .006), R=R, top=top)
    if v == 1:
        for z in (.055, .27, .68, .895): band(z)
        head(.262, .05, .024, 1, 'WoodOak'); head(.262, .905, .026, 4, 'WoodOak', 20); lathe([(0, .9), (.03, .9), (.034, .935), (0, .94)], 8, (.1, .05, 0), mat='WoodDark', name='bung')
        o = bd((.5, .05, .022), (0, 0, .927), (0, 0, 110), 'WoodDark', name='batten')
    elif v == 2:
        for z in (.05, .24, .7, .9): band(z, .05, 'Copper' if z in (.24, .7) else 'Iron')
        head(.262, .05, .024, 1, 'WoodDark'); lathe([(0, .07), (.262, .07), (.292, .4), (.283, .8), (0, .8)], 24, mat='Water', name='water'); o = sheet(1, 1, lambda u, w: (u, w, 0 * u), (1, 1)) ; bpy.data.objects.remove(o)
        r = curve([(-.05, -.02, .8), (.12, -.13, .9), (.26, -.235, 1.0), (.31, -.28, 1.03)], 4); tube(r, .011, 6, 'WoodPale', 'dipper')
    elif v == 3:
        for z in (.06, .26, .68, .89): band(z, .04)
        head(.262, .05, .024, 1, 'WoodOak'); lathe([(0, .07), (.262, .07), (.29, .4), (.28, .8), (.15, .84), (0, .86)], 18, mat='Straw', name='straw')
        P = [(0, 0, .06)] + [(.13 * math.cos(a), .13 * math.sin(a), .03) for a in np.linspace(0, math.tau, 6)[:-1]] + [(.205 * math.cos(a), .205 * math.sin(a), -.005) for a in np.linspace(.3, math.tau + .3, 8)[:-1]]; g = []
        for i, (x, y, z) in enumerate(P): b = since(); apple((x + rnd(-.01, .01), y, .87 + z), rnd(.05, .06), 'greenapple' if i % 5 == 2 else 'apple', False); g.append(added(b)[0])
        for i in range(0, 13, 2): join(g[i:i + 2], 'apples') if len(g[i:i + 2]) > 1 else None
    elif v == 4:
        for z in (.04, .16, .31, .62, .78, .91): band(z, .055 if z in (.04, .91) else .036, 'Brass' if z in (.31, .62) else 'Iron', R)
        head(R(.05) - .024, .05, .024, 1, 'WoodDark'); r = R(.93) - .02; lathe([(0, .9), (r, .9), (r, .935), (r * .85, .965), (r * .3, .985), (0, .987)], 20, mat='WoodRed', name='lid'); lathe([(0, .98), (.03, .98), (.02, 1.0), (.034, 1.02), (.02, 1.04), (0, 1.045)], 9, mat='Brass', name='knob')
        q = R(.2); a = lathe([(0, 0), (.022, 0), (.022, .02), (.013, .03), (.012, .11), (.017, .12), (.017, .14), (0, .145)], 8, (0, -q + .004, .235), (90, 0, 0), 'Brass'); b = tube([(0, -q - .1, .245), (0, -q - .1, .19)], .011, 7, 'Brass'); c = board((.055, .012, .014), (0, -q - .06, .27), mat='Brass', bevel=.003); join([a, b, c], 'tap')
    else:
        band(.06, .044, 'IronRust'); band(.24, .044, 'IronRust', tilt=3, t=.012); band(.9, .044, 'IronRust')
        a = np.linspace(.4, 5.2, 14); o = strap([(.345 * math.cos(q), .345 * math.sin(q), .62 - .03 * q) for q in a], .044, .007, 'IronRust', 0, (0, 0, 1), name='hoop')
        head(.262, .05, .024, 1, 'WoodOld'); head(.262, .885, .024, 4, 'WoodOld', 35, skip=(2,)); o = blob((.3, .2, .05), (.0, -.1, .9), mat='Moss', lumps=.4, name='moss'); 
def vessel(profile, t, m, sides=26, mod=None, handles=(), at=(0, 0, 0), spout=None, name='pot', steps=3, paint=(), floor=None):
    """Pottery as one closed piece: walls, foot and handles grown together."""
    p = smooth_profile(profile, steps); o = painted(p, t, m, paint, sides, name=name, floor=floor) if paint else pot(p, t, mat=m, sides=sides, name=name, wobble=.006, floor=floor)
    if mod: vary(o, mod)
    if spout: c = co(o); a = np.arctan2(c[:, 0], -c[:, 1]); g = np.exp(-(a / .38) ** 2) * smooth(c[:, 2], spout[0], spout[1]); c[:, 1] -= g * spout[2]; c[:, 2] += g * spout[2] * .35; c[:, 0] *= 1 - g * .15; put(o, c)
    for pts, r in handles: union(o, tube(curve(pts, 4), r, 8, m))
    act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=.0001 if paint else .0004); bpy.ops.object.mode_set(mode='OBJECT'); o.name = name; return place(soften(o, 50), at)
def ears(z0, z1, r0, r1, out, w=.012, n=2, start=0., top=.02):
    """Handles from the shoulder to the neck."""
    g = []
    for i in range(n): a = start + i * math.tau / n; c, s = math.cos(a), math.sin(a); g.append(([(c * r, s * r, z) for r, z in ((r0 - w * .5, z0), (r0 + out * .5, z0 + (z1 - z0) * .1), (r0 * .55 + r1 * .45 + out * 1.1, z0 + (z1 - z0) * .5), (r1 + out * .85, z0 + (z1 - z0) * .92), (r1 + out * .45, z1 + top * .7), (r1 - w * .3, z1 - top * .2))], w))
    return g
@kind('Breakables/Vase', 5, pieces=True)
def vase(v):
    m = 'Glaze@main'
    if v == 1: vessel([(.1, 0), (.085, .025), (.12, .09), (.19, .24), (.205, .36), (.16, .47), (.07, .58), (.062, .65), (.11, .72)], .018, m, 48, lambda a, z: 1 - .13 * np.abs(np.sin(a * 6)) ** 1.5 * smooth(z, .07, .16) * smooth(z, .47, .38), steps=2, paint=ring_(.03, .055) + ring_(.475, .487) + ring_(.503, .545) + ring_(.561, .573) + ring_(.66, .685))
    elif v == 2: vessel([(.075, 0), (.085, .012), (.055, .04), (.1, .14), (.165, .32), (.18, .43), (.14, .52), (.062, .57), (.055, .66), (.085, .705), (.09, .725)], .016, m, 26, None, ears(.47, .655, .165, .055, .055, .013), steps=2, floor=.06, paint=ring_(.215, .228) + ring_(.24, .247) + tendril_(.345, .034, 6, .17, .011, .062) + ring_(.445, .452) + ring_(.464, .477) + ring_(.0, .02) + ring_(.62, .645))
    elif v == 3: vessel([(.1, 0), (.12, .02), (.185, .12), (.185, .22), (.115, .33), (.095, .36), (.13, .43), (.125, .5), (.06, .57), (.045, .64), (.075, .7)], .016, m, 26, None, steps=2, paint=ring_(.055, .065) + dots_(.17, 7, .186, .044, k=12) + dots_(.17, 7, .186, .021, 'Glaze@main') + dots_(.105, 14, .18, .011, k=7) + dots_(.235, 14, .18, .011, k=7) + ring_(.32, .333) + ring_(.345, .372) + ring_(.384, .392) + dots_(.465, 9, .13, .023) + ring_(.535, .545) + ring_(.66, .7))
    elif v == 4: vessel([(.11, 0), (.1, .03), (.105, .06), (.17, .2), (.2, .42), (.19, .55), (.12, .62), (.11, .66), (.15, .7), (.155, .72)], .018, m, 32, lambda a, z: 1 - .1 * (np.abs(np.sin(a * 4)) ** 4) * smooth(z, .06, .16) * smooth(z, .4, .3), steps=2, paint=ring_(.04, .062) + wave_(.24, .02, 8, .014) + ring_(.375, .384) + meander_(.4, .505, 8, .2, .017) + ring_(.521, .53) + zigzag_(.585, .013, 16, .011) + ring_(.7, .73))
    else: vessel([(.085, 0), (.075, .02), (.07, .05), (.09, .12), (.1, .3), (.13, .46), (.135, .54), (.09, .6), (.085, .64), (.14, .7), (.145, .72)], .0185, m, 40, lambda a, z: 1 + .11 * np.sin(a * 5 + z * 11) * smooth(z, .06, .15) * smooth(z, .57, .47), steps=2, paint=ring_(.03, .05) + [(A, [((1.571 + math.tau * (i + d) - y * 11) / 5, y) for d, ys in ((-.11, np.linspace(.1, .535, 12)), (.11, np.linspace(.535, .1, 12))) for y in ys]) for i in range(1, 6)] + ring_(.565, .578) + ring_(.592, .625) + ring_(.695, .73))
@kind('Breakables/Urn', 5, pieces=True)
def urn(v):
    def lid(r, z, m, knob=.04, h=.1): return lathe([(0, z), (r, z), (r * 1.05, z + .02), (r * .8, z + h * .45), (r * .3, z + h * .8), (knob * .5, z + h * .9), (knob * .5, z + h), (knob, z + h * 1.25), (knob * .7, z + h * 1.55), (0, z + h * 1.65)], 22, mat=m, name='lid')
    if v == 1: vessel([(.2, 0), (.19, .05), (.23, .14), (.32, .32), (.355, .5), (.31, .68), (.2, .82), (.185, .88), (.235, .96), (.24, .98)], .024, 'Terracotta', 30, None, steps=2, paint=ring_(.16, .175) + ring_(.19, .225) + ring_(.3, .312) + birds_(.47, 6, .35, .25, 'Glaze@main', 'Terracotta') + ring_(.615, .627) + zigzag_(.665, .02, 18, .016, 'Glaze@main') + ring_(.705, .717) + ring_(.93, .975))
    elif v == 2: vessel([(.17, 0), (.21, .02), (.15, .07), (.2, .16), (.31, .36), (.34, .54), (.28, .7), (.17, .78), (.165, .86), (.2, .88)], .024, 'Clay', 28, None, ears(.6, .84, .315, .165, .1, .02), steps=2, paint=ring_(.225, .245) + ring_(.262, .27) + wave_(.37, .03, 9, .018) + wave_(.43, .03, 9, .018, 'Glaze@main') + wave_(.49, .03, 9, .018) + ring_(.575, .583) + ring_(.6, .62)); lid(.185, .875, 'Clay', .035, .075)
    elif v == 3: vessel([(.21, 0), (.24, .1), (.3, .3), (.33, .52), (.32, .72), (.25, .84), (.24, .9), (.29, .96), (.3, .98)], .026, 'Terracotta', 30, lambda a, z: 1 + .035 * np.exp(-((z - .34) / .018) ** 2) + .035 * np.exp(-((z - .66) / .018) ** 2) + .012 * np.sin(a * 30 + z * 60) * (np.abs(z - .34) < .02) + .012 * np.sin(a * 30 - z * 60) * (np.abs(z - .66) < .02), [([(math.cos(a) * .32, math.sin(a) * .32, .74), (math.cos(a) * .37, math.sin(a) * .37, .78), (math.cos(a + .28) * .37, math.sin(a + .28) * .37, .78), (math.cos(a + .28) * .32, math.sin(a + .28) * .32, .74)], .017) for a in (.0, 1.57, 3.14, 4.71)])
    elif v == 4: vessel([(.13, 0), (.15, .03), (.21, .16), (.3, .4), (.31, .58), (.24, .74), (.13, .84), (.115, .92), (.15, .97), (.155, .98)], .022, 'Clay', 30, lambda a, z: 1 - .08 * (np.abs(np.sin(a * 5)) ** 4) * smooth(z, .1, .2) * smooth(z, .7, .55), ears(.66, .9, .28, .115, .08, .017, 3), paint=ring_(.05, .08, 'Glaze@main') + ring_(.545, .56) + tendril_(.63, .028, 9, .295, .012, .058) + ring_(.7, .715) + ring_(.93, .985, 'Glaze@main')); o = tube([(.31 * math.cos(a) * .52, .31 * math.sin(a) * .52, .82) for a in np.linspace(0, math.tau, 19)[:-1]], .012, 6, 'Rope', 'rope', closed=True)
    else: # cracked, the rim broken off
        o = vessel([(.19, 0), (.2, .04), (.27, .2), (.34, .42), (.35, .56), (.29, .72), (.2, .82), (.19, .87), (.24, .95)], .024, 'Clay', 32); c = new('cut', *(lambda P: ([(x, y, z) for z in (.7, 1.2) for x, y in P], [(0, 1, 2, 3), (7, 6, 5, 4)] + [(i, i + 4, (i + 1) % 4 + 4, (i + 1) % 4) for i in range(4)]))([(-.02, -.5), (.5, -.4), (.3, -.05), (.08, -.12)])); place(c, (0, 0, .02), (6, -10, 0)); cut(o, c); soften(o, 45); grain = None
        o2 = stave(.1, .75, .0, .13, .02, 'Clay', R=lambda z: .24 - (z - .06) ** 2 * 3, name='shard', nz=3, na=4); place(o2, (-.02, 0, 0), (0, 84, 0)); c = co(o2); c[:, 2] -= c[:, 2].min(); c[:, :2] += [.02, -.36]; c[:, :2] -= c[:, :2].mean(0) - [.24, -.37]; put(o2, c)
@kind('Breakables/Jug', 4, pieces=True)
def jug(v):
    back = lambda z0, z1, r0, r1, out, w: [([(0, r * 1., z) for r, z in ((r0 - .004, z0), (r0 + out * .9, z0 + (z1 - z0) * .3), (r1 + out, z0 + (z1 - z0) * .8), (r1 + out * .5, z1 + .012), (r1 - .003, z1))], w)]
    if v == 1: vessel([(.07, 0), (.075, .015), (.095, .09), (.082, .165), (.048, .24), (.05, .275), (.06, .3)], .016, 'Clay', 22, None, back(.12, .27, .092, .048, .045, .011), spout=(.25, .3, .03), steps=2, paint=[('Glaze@main', [(math.tau * i / 48, .062 + .008 * math.sin(i * math.pi / 8) + .006 * math.sin(i * math.pi / 3)) for i in range(49)] + [(math.tau, .31), (0, .31)])] + wave_(.1, .011, 7, .008) + wave_(.128, .011, 7, .008) + wave_(.156, .011, 7, .008) + ring_(.2, .206) + ring_(.215, .23) + ring_(.28, .305))
    elif v == 2: vessel([(.05, 0), (.062, .008), (.045, .03), (.085, .09), (.1, .14), (.08, .19), (.035, .225), (.032, .27), (.045, .305)], .0162, 'Terracotta', 20, None, back(.16, .28, .092, .034, .04, .009), spout=(.26, .305, .03), steps=2, paint=ring_(0, .02, 'Glaze@main') + ring_(.062, .068) + ring_(.082, .158, 'Glaze@main') + dots_(.12, 9, .098, .021) + dots_(.12, 9, .098, .0095, 'Glaze@main') + ring_(.172, .178) + ring_(.226, .236, 'Glaze@main') + ring_(.286, .31, 'Glaze@main'))
    elif v == 3: vessel([(.08, 0), (.088, .01), (.082, .08), (.074, .16), (.07, .24), (.074, .27), (.076, .28)], .0162, 'Glaze@main', 20, None, back(.06, .235, .082, .072, .05, .012), spout=(.22, .28, .022), steps=2, paint=ring_(.012, .02) + ring_(.03, .05) + fish_(.13, 4, .079, .1, start=.5) + wave_(.195, .007, 12, .006) + wave_(.211, .007, 12, .006) + ring_(.262, .285))
    else: vessel([(.055, 0), (.09, .035), (.102, .085), (.085, .14), (.05, .17), (.045, .2), (.058, .235), (.062, .24)], .016, 'Glaze@main', 22, None, back(.09, .2, .1, .045, .04, .011), spout=(.2, .24, .025), steps=2, paint=ring_(0, .032, 'Clay') + ring_(.043, .049) + tendril_(.092, .013, 6, .1, .006, .032) + ring_(.133, .139) + ring_(.147, .16) + ring_(.222, .245)); lathe([(0, .225), (.042, .225), (.05, .24), (.03, .255), (.012, .262), (.016, .275), (0, .282)], 12, mat='WoodPale', name='stopper')

@kind('Breakables/Table', 5, pieces=True)
def table(v):
    L, D, H = 1.9, 1.05, .8
    if v == 1: # on trestles
        for i in range(4): bd((L, D / 4 - .003, .055), (rnd(-.008, .008), (i - 1.5) * D / 4, H - .0275), m=pick('WoodOak', 'WoodOak', 'WoodPale'), nails=[((x * .62, (i - 1.5) * D / 4 + y * .07, H), (0, 0, 1)) for x in (-1, 1) for y in (-1, 1)])
        for x in (-1, 1):
            bd((.09, D * .9, .075), (x * .62, 0, H - .055 - .037), along='y', m='WoodDark', name='bearer')
            for s in (-1, 1): l = math.hypot(.56, H - .13) ; bd((.075, .085, l), (x * (.62 + .019 * s), 0, (H - .13) / 2 + .002), (s * math.degrees(math.atan2(.62, H - .13)), 0, 0), 'WoodDark', 'z', name='leg')
        bd((1.24, .05, .09), (0, 0, .345), m='WoodDark', name='stretcher')
        for x in (-1, 1): bd((.03, .028, .15), (x * .7, 0, .345), (0, 0, 0), 'WoodOak', 'z', name='wedge')
    elif v == 2: # turned legs and a carved frame
        for i in range(3): bd((L - .16, D / 3 - .003, .05), (0, (i - 1) * D / 3, H - .025), m='WoodRed')
        for x in (-1, 1): bd((.078, D, .052), (x * (L / 2 - .04), 0, H - .025), along='y', m='WoodDark', name='end')
        for x in (-1, 1):
            for y in (-1, 1): p = (x * (L / 2 - .13), y * (D / 2 - .13)); o = lathe([(0, 0), (.04, 0), (.055, .03), (.055, .06), (.03, .09), (.05, .15), (.06, .24), (.045, .34), (.03, .4), (.045, .43), (.03, .46), (.045, .5), (.045, .54), (0, .54)], 12, (*p, 0), mat='WoodRed', name='leg'); q = board((.105, .105, .22), (*p, H - .05 - .11), mat='WoodRed', along='z'); join([o, q], 'leg')
        for y in (-1, 1): w = L - .26 - .1; prism([(-w / 2, 0), (-w / 2, -.17), (-w / 2 + .1, -.13)] + round_line([(-w / 2 + .1, -.13), (-w * .25, -.075), (-.1, -.09), (0, -.12), (.1, -.09), (w * .25, -.075), (w / 2 - .1, -.13)], 3, False) + [(w / 2, -.17), (w / 2, 0)], .035, (0, y * (D / 2 - .13), H - .05), mat='WoodRed', along='x', name='apron')
        for x in (-1, 1): bd((.035, D - .36, .13), (x * (L / 2 - .13), 0, H - .115), along='y', m='WoodRed', name='apron')
        for x in (-1, 1): bd((.05, D - .36, .05), (x * (L / 2 - .13), 0, .045), along='y', m='WoodRed', name='stretcher')
        bd((L - .31, .06, .05), (0, 0, .045), m='WoodRed', name='stretcher')
    elif v == 3: # one great slab with the edge of the tree, held by keys
        q = [(-.95, -.38), (-.8, -.48), (-.5, -.45), (-.2, -.52), (.15, -.47), (.5, -.5), (.8, -.44), (.94, -.3), (.95, .1), (.93, .4), (.7, .5), (.35, .45), (0, .52), (-.35, .48), (-.7, .5), (-.93, .36)]; e = [(-.95, .03), (-.6, -.02), (-.2, .05), (.2, -.03), (.6, .03), (.95, .0)]
        for s in (0, 1):
            mid = round_line(e, 2, False); g = .006 if s else -.006; mid = [(x, y + g) for x, y in mid]; o = prism((round_line([(-.95, .0)] + q[:8] + [(.95, .0)], 3, False)[1:-1] + mid[::-1]) if s == 0 else (round_line([(.95, .0)] + q[8:] + [(-.95, .03)], 3, False)[1:-1] + mid), .075, mat='WoodOak', along='x', bevel=.014, name='slab', seg=2); place(o, turn=(90, 0, 0)); place(o, scale=(1, -1, 1)); place(o, (0, 0, H - .0375))
        for x in (-.45, .3): o = prism([(-.09, .03), (0, .013), (.09, .03), (.09, -.03), (0, -.013), (-.09, -.03)], .02, mat='WoodDark', bevel=.002, name='key'); place(o, turn=(90, 0, 0)); place(o, (x, -.01, H - .006), (0, 0, 90))
        for x in (-1, 1): o = prism([(-.36, 0), (-.2, 0), (-.13, .06), (.13, .06), (.2, 0), (.36, 0), (.34, .1), (.2, .2), (.17, .45), (.3, .62), (.36, H - .075), (-.36, H - .075), (-.3, .62), (-.17, .45), (-.2, .2), (-.34, .1)], .085, mat='WoodOak', bevel=.014, name='leg', seg=2); place(o, turn=(0, 0, 90)); place(o, (x * .62, 0, 0))
        bd((1.5, .045, .13), (0, 0, .33), m='WoodDark', name='stretcher'); [bd((.03, .035, .19), (x * .69, 0, .33), m='WoodPale', along='z', name='wedge') for x in (-1, 1)]
    elif v == 4: # long and round, on two columns
        n = 5
        for i in range(n):
            lo, hi = -D / 2 + D * i / n + .0015, -D / 2 + D * (i + 1) / n - .0015; ys = np.linspace(lo, hi, 5); e = lambda y: L / 2 * (max(0, 1 - abs(2 * y / D) ** 2.6)) ** (1 / 2.6) + .015; o = prism([(e(y), y) for y in ys] + [(-e(y), y) for y in ys[::-1]], .05, mat=pick('WoodDark', 'WoodOak'), along='x', bevel=.008); place(o, turn=(90, 0, 0)); place(o, (0, 0, H - .025))
        for x in (-1, 1):
            lathe([(0, .1), (.09, .1), (.1, .14), (.06, .19), (.075, .28), (.1, .38), (.09, .46), (.055, .56), (.07, .6), (.055, .64), (.09, .68), (0, .68)], 14, (x * .5, 0, 0), mat='WoodDark', name='column'); bd((.1, D * .78, .07), (x * .5, 0, H - .05 - .035), along='y', m='WoodDark', name='bearer')
            for a in range(4): o = prism(round_line([(.04, .1), (.04, .2), (.14, .17), (.24, .09), (.33, .055), (.34, .0), (.26, .0), (.17, .05)], 3), .055, mat='WoodDark', bevel=.008, name='foot'); place(o, turn=(0, 0, 45 + 90 * a)); place(o, (x * .5, 0, 0))
        bd((.86, .05, .08), (0, 0, .34), m='WoodDark', name='stretcher')
    else: # mended often: legs of poles, iron plates, one board new
        for i in range(5): bd((L * (.98 if i == 2 else 1), D / 5 - .006, .045), (rnd(-.012, .012), (i - 2) * D / 5, H - .0225), (0, 0, rnd(-.25, .25)), 'WoodPale' if i == 3 else 'WoodOld', cuts=3)
        for x in (-1, 1):
            bd((.08, D * .93, .07), (x * .73, 0, H - .08), along='y', m='WoodOld', name='bearer')
            for y in (-1, 1): p = curve([(x * .79, y * .44, .0), (x * .77, y * .41, .3), (x * .73, y * .37, H - .115)], 2); tube(p, [.052, .046, .05, .045, .048], 9, 'BarkOak' if x * y > 0 else 'WoodOld', 'leg')
            tube([(x * .765, -.4, .25), (x * .765, .4, .27)], .026, 7, 'WoodOld', 'rung')
        tube([(-.75, .02, .28), (0, -.01, .26), (.75, .02, .28)], .03, 7, 'WoodOld', 'rung')
        for (x, y, a) in ((-.42, -.31, 90), (.55, .1, 84)): o = strap([(-.12, 0, 0), (0, 0, 0), (.12, 0, 0)], .06, .006, 'IronRust', .1, (0, 1, 0), name='patch'); place(o, (x, y, H - .001), (0, 0, a)); c = co(o); c[:, 2] = 2 * H - .002 - c[:, 2] if c[:, 2].mean() < H - .001 else c[:, 2]; put(o, c)
        tube([(.765 + .06 * math.cos(a), .41 + .062 * math.sin(a), .25 + .012 * a) for a in np.linspace(0, 12.5, 26)], .009, 5, 'Rope', 'rope')
def slab(r, z, t, m, n=20, lumps=.03, hollow=.006, name='seat'):
    o = lathe([(0, z - t), (r * .9, z - t), (r, z - t * .6), (r * 1.0, z - t * .25), (r * .94, z), (r * .6, z - hollow * .6), (0, z - hollow)], n, mat=m, wobble=lumps, name=name); grain_uv(o, 'x'); return o
@kind('Breakables/Stool', 4, pieces=True)
def stool(v):
    H = .48
    if v == 1:
        slab(.2, H, .055, 'WoodOak')
        for x, y, a in ring(3, 1, .52): tube([(x * .1, y * .1, H - .045), (x * .15, y * .15, .24), (x * .2, y * .2, 0)], [.021, .027, .02], 8, 'WoodDark', 'leg')
        for x, y, a in ring(3, 1, .52): bx, by = math.cos(a + 2.094), math.sin(a + 2.094); tube([(x * .165, y * .165, .19), (bx * .165, by * .165, .19)], .012, 6, 'WoodOak', 'rung')
    elif v == 2: # square, with a hand hole and boards for legs
        s = .4; o = prism([(-s / 2, -.15), (s / 2, -.15), (s / 2, .15), (-s / 2, .15)], .04, mat='WoodPale', along='x', bevel=.008, name='seat'); h = prism(round_line([(-.05, -.012), (.05, -.012), (.05, .012), (-.05, .012)], 3), .2, bevel=0); cut(o, h); place(o, turn=(90, 0, 0)); place(o, (0, 0, H - .02))
        for x in (-1, 1): o = prism([(-.15, 0), (-.08, 0)] + round_line([(-.08, 0), (-.045, .07), (0, .09), (.045, .07), (.08, 0)], 3, False)[1:-1] + [(.08, 0), (.15, 0), (.125, H - .04), (-.125, H - .04)], .032, mat='WoodPale', bevel=.006, name='leg'); place(o, turn=(0, 0, 90)); place(o, (x * .135, 0, 0), (0, 0, 0)); c = co(o); c[:, 0] += x * .05 * (1 - c[:, 2] / H); put(o, c)
        for y in (-1, 1): bd((.3, .022, .085), (0, y * .115, H - .085), m='WoodOak', name='rail')
    elif v == 3: # crossed legs and leather
        for y in (-1, 1):
            for s in (-1, 1): bd((.045, .03, .56), (0, y * (.15 + .016 * s), .235), (0, s * 40, 0), 'WoodDark', 'z', name='leg')
        for s in (-1, 1): tube([(s * .19, -.2, H - .025), (s * .19, .2, H - .025)], .022, 8, 'WoodDark', 'rail'); tube([(s * .16, -.17, .045), (s * .16, .17, .045)], .014, 6, 'WoodDark', 'rung')
        tube([(0, -.19, .235), (0, .19, .235)], .014, 7, 'Iron', 'pin'); x = np.linspace(-1, 1, 11); up = [(q * .205, H + .003 - .055 * (1 - q * q)) for q in x]; o = prism(up + [(q * .205, z - .016) for q, (_, z) in zip(x[::-1], up[::-1])], .3, mat='Leather', bevel=.004, name='leather'); join([o] + [stud((s * .2, y * .1, H + .002), (s * .5, 0, 1), .009, 'Brass') for s in (-1, 1) for y in (-1, 0, 1)], 'leather')
    else: # from a log
        o = lathe([(0, 0), (.16, 0), (.19, .02), (.17, .12), (.165, .3), (.185, H - .02), (.17, H), (0, H - .004)], 18, mat='BarkOak', wobble=.03, name='log'); o = vary(o, lambda a, z: 1 + .03 * np.sin(a * 5) + .02 * np.sin(a * 11 + z * 4)); bpy.data.objects.remove(o)
        a = lathe([(0, 0), (.17, 0), (.185, .02), (.17, .12), (.162, .3), (.175, H - .06), (0, H - .06)], 18, mat='BarkOak', wobble=.03); vary(a, lambda a, z: 1 + .03 * np.sin(a * 5) + .02 * np.sin(a * 11 + z * 4)); b = lathe([(0, H - .06), (.166, H - .06), (.166, H - .01), (.158, H), (0, H)], 18, mat='WoodEnd', wobble=.03); vary(b, lambda a, z: 1 + .03 * np.sin(a * 5) + .02 * np.sin(a * 11 + H * 4)); a.name = 'log'; b.name = 'top'
        tube([(math.cos(q) * .186, math.sin(q) * .186, .1 + .006 * math.sin(q * 5)) for q in np.linspace(0, math.tau, 19)[:-1]], .012, 6, 'Rope', 'rope', closed=True); pillow((.32, .32, .07), (0, 0, H + .022), mat='Wool@main', dent=.4, name='cushion')
@kind('Breakables/Chair', 4, pieces=True)
def chair(v):
    H, S, W2, D2 = 1.05, .46, .22, .21
    def post(x, y, h, lean=0., m='WoodOak', r=.045): o = bd((r, r, h), (x, y, h / 2), along='z', m=m, name='post', cuts=3); c = co(o); c[:, 1] += lean * smooth(c[:, 2], S * .9, h); return put(o, c)
    if v == 1: # a ladder of boards for the back, a seat of straw
        for x in (-1, 1): tube(curve([(x * W2, D2, 0), (x * W2, D2, S), (x * W2, D2 + .04, H - .04)], 2), [.021, .022, .022, .02, .017], 8, 'WoodPale', 'post'); lathe([(.0, 0), (.017, 0), (.012, .02), (.02, .04), (.01, .06), (0, .063)], 8, (x * W2, D2 + .04, H - .045), mat='WoodPale', name='knob'); tube([(x * W2, -D2, 0), (x * W2, -D2, S + .01)], [.018, .023], 8, 'WoodPale', 'leg')
        for i, z in enumerate((.6, .74, .89)): o = prism(round_line([(-W2, -.03), (-W2, .03), (0, .06), (W2, .03), (W2, -.03), (0, -.015)], 4), .018, mat='WoodPale', along='x', name='slat'); c = co(o); c[:, 1] += D2 + .04 * smooth(np.full(len(c), z), S, H) + .012 * (1 - (c[:, 0] / W2) ** 2); c[:, 2] += z; put(o, c)
        def straw(u, v): x, y = u * 2 - 1, v * 2 - 1; q = np.maximum(np.abs(x), np.abs(y)); return x * (W2 + .012), y * (D2 + .012), S + .012 + .006 * np.cos(q * 6 * math.pi) - .016 * (1 - q) - .012 * smooth(q, .9, 1)
        o = sheet(12, 12, straw, (.5, .5), 'Straw', .032, 'seat', angle=45)
        for z, w in ((.13, 1), (.3, 1)):
            for y in (-1, 1): tube([(-W2, y * D2, z + .03), (W2, y * D2, z + .03)], .011, 6, 'WoodPale', 'rung')
        for x in (-1, 1): tube([(x * W2, -D2, .2), (x * W2, D2, .2)], .011, 6, 'WoodPale', 'rung')
    elif v == 2: # a carved board for a back
        o = prism([(-.21, 0), (.21, 0), (.24, .3), (.2, .55)] + round_line([(.2, .55), (.13, .6), (0, .62), (-.13, .6), (-.2, .55)], 3, False)[1:-1] + [(-.2, .55), (-.24, .3)], .032, mat='WoodOak', bevel=.008, name='back')
        h = prism(round_line([(0, .5), (.055, .56), (.09, .5), (.05, .42), (0, .36), (-.05, .42), (-.09, .5), (-.055, .56)], 3), .2, bevel=0); place(h, (0, 0, -.03)); cut(o, h); place(o, (0, D2 - .005, S - .02), (-8, 0, 0)); prism([(-.23, -.21), (.23, -.21), (.2, .21), (-.2, .21)], .04, mat='WoodOak', along='x', bevel=.01, name='seat', seg=2); place(bpy.context.object, turn=(90, 0, 0)); place(bpy.context.object, scale=(1, -1, 1)); place(bpy.context.object, (0, 0, S - .02))
        for x in (-1, 1):
            for y in (-1, 1): tube([(x * .15, y * .14, S - .035), (x * .18, y * .17, .25), (x * .205, y * .2, 0)], [.022, .027, .018], 8, 'WoodDark', 'leg')
        for x in (-1, 1): bd((.05, .35, .035), (x * .15, 0, S - .055), along='y', m='WoodDark', name='batten')
    elif v == 3: # stately, with a cushion
        for x in (-1, 1): post(x * W2, D2, H - .05, .05, 'WoodDark'); lathe([(0, 0), (.022, 0), (.014, .015), (.026, .035), (.02, .055), (0, .065)], 9, (x * W2, D2 + .05, H - .055), mat='Brass', name='knob'); post(x * W2, -D2, S - .03, 0, 'WoodDark')
        o = prism([(-.2, 0), (.2, 0), (.2, .36)] + round_line([(.2, .36), (.1, .39), (0, .46), (-.1, .39), (-.2, .36)], 3, False)[1:-1] + [(-.2, .36)], .025, mat='WoodDark', bevel=.005, name='back'); place(o, (0, D2 + .012, .56), (-4, 0, 0)); q = join(relief('flower', .19, (0, D2 + .005, .78), .012, wood='WoodDark', turn=(-4, 0, 0)), 'carving')
        bd((.46, .45, .035), (0, 0, S - .02), m='WoodDark', name='seat'); pillow((.42, .4, .09), (0, -.01, S + .035), mat='Velvet@main', dent=.3, name='cushion')
        for y in (-1, 1): bd((.4, .025, .07), (0, y * D2, S - .072), m='WoodDark', name='rail')
        for x in (-1, 1): bd((.025, .38, .07), (x * W2, 0, S - .072), along='y', m='WoodDark', name='rail'); bd((.03, .38, .03), (x * W2, 0, .12), along='y', m='WoodDark', name='stretcher')
        bd((.42, .03, .03), (0, 0, .12), m='WoodDark', name='stretcher')
    else: # spindles in a bent bow
        slab(.235, S, .05, 'WoodOak', 22, .02, .012); a = np.linspace(-.12, math.pi + .12, 13); bow = [((.2 if 0 < q < math.pi else .165) * math.cos(q), .165 + .05 * smooth(np.array(z), S, H), z) for q in a for z in [S - .02 + .57 * max(0, math.sin(q)) ** .7 if 0 < q < math.pi else S - .035]]; tube(bow, .015, 7, 'WoodDark', 'bow')
        for i in range(5): x = (i - 2) * .072; top = S - .02 + .57 * math.sqrt(1 - (x / .2) ** 2) ** .7; tube([(x * .85, .155, S - .02), (x, .165 + .05 * smooth(np.array(top), S, H), top)], [.009, .008], 6, 'WoodOak', 'spindle')
        for x in (-1, 1):
            for y in (-1, 1): place(lathe([(0, 0), (.013, 0), (.018, .1), (.024, .2), (.015, .24), (.022, .27), (.018, .44), (0, .44)], 9, mat='WoodDark', name='leg'), (x * .19, y * .18, 0), (y * 7, -x * 7, 0))
        for x in (-1, 1): tube([(x * .17, -.16, .16), (x * .17, .16, .16)], [.01, .01], 6, 'WoodDark', 'rung')
        tube([(-.17, 0, .16), (.17, 0, .16)], .012, 6, 'WoodDark', 'rung')

@kind('Breakables/Shelf', 6, pieces=True)
def shelf(v):
    W3, H, D, t = 1.3, 1.9, .34, .036; m = {1: 'WoodDark', 2: 'WoodOak', 3: 'WoodRed', 4: 'WoodPale', 5: 'WoodOak', 6: 'WoodOld'}[v]; F0 = -D / 2; iw = W3 - 2 * t
    for x in (-1, 1): # sides, with a foot cut out and another head on each
        top = {1: [(-D / 2, H - .1), (D / 2, H - .1)], 2: round_line([(-D / 2, H - .16), (-D * .3, H - .05), (0, H), (D * .3, H), (D / 2, H)], 3, False), 3: [(-D / 2, H - .1), (D / 2, H - .1)], 4: round_line([(-D / 2, H - .1), (-.04, H - .06), (.05, H + .01), (.12, H - .01), (D / 2, H - .03)], 3, False), 5: [(-D / 2, H - .04), (-D / 2 + .05, H), (D / 2, H)], 6: [(-D / 2, H - .06), (-.05, H - .02), (0, H - .07), (D / 2, H)]}[v]
        o = prism([(D / 2, 0), (.09, 0), (.06, .06), (-.06, .06), (-.09, 0), (-D / 2, 0)] + top, t, mat=m, bevel=.006, name='side'); place(o, turn=(0, 0, 90)); place(o, scale=(-1, 1, 1)); o.data.flip_normals(); place(o, (x * (W3 - t) / 2, 0, 0))
    b0 = [.1, .5, .92, 1.34, 1.76]
    if v == 3: b0 = [.1, .62, 1.02, 1.38, 1.76]
    if v == 4: b0 = [.1, .45, .8, 1.13, 1.45, 1.78]
    for i in range(3): bd((iw / 3 - .002, .016, H - .16), ((i - 1) * iw / 3, D / 2 - .009, H / 2 - .0), along='z', m=m, name='back', wear=.001, cuts=1)
    for i, z in enumerate(b0):
        if v == 6 and i == 2: # broken in the middle
            for s in (-1, 1): l = iw * (.56 if s < 0 else .42); o = bd((l, D - .03, t * .8), (0, 0, 0), m=m, name='shelf', cuts=3); c = co(o); c[:, 0] += (c[:, 0] * s < -l * .4) * s * noise(c * 30, 3) * .03; put(o, c); place(o, (s * l * .5, 0, 0)); place(o, (-s * iw / 2 * 1., -.004, z), (0, s * (-14 if s < 0 else -9) * -1, 0)); c = co(o)
            continue
        bd((iw - .001, D - .022, t * .9), (0, -.008, z), m=m, name='shelf', wear=.001)
    if v in (1, 3): prism([(-W3 / 2 - .03, 0), (W3 / 2 + .03, 0), (W3 / 2 + .05, .05), (W3 / 2 + .05, .075), (-W3 / 2 - .05, .075), (-W3 / 2 - .05, .05)], D + .07, (0, -.01, H - .1), mat=m, along='x', bevel=.006, name='crown')
    if v == 3: o = prism([(-W3 / 2, 0), (W3 / 2, 0)] + round_line([(W3 / 2, .02), (.3, .05), (.12, .13), (0, .16), (-.12, .13), (-.3, .05), (-W3 / 2, .02)], 3, False), .03, (0, -D / 2 + .02, H - .026), mat=m, bevel=.005, along='x', name='crest')
    y0 = F0 + .055; up = lambda i: b0[i] + t * .45 + .001
    def row(i, x0, x1, high, **k):
        b = since(); book_row(x0, x1, y0, up(i), high, deep=(.15, .2), **k); g = sorted(added(b), key=lambda o: co(o)[:, 0].mean()); n = 7
        for j in range(0, len(g), n): join(g[j:j + n], 'books')
    X0, X1 = -iw / 2 + .012, iw / 2 - .012
    if v in (1, 3, 5, 6):
        for i in range(len(b0) - 1):
            free = b0[i + 1] - b0[i] - .06; high = (min(.22, free * .6), min(.35, free * .95))
            if v == 1: row(i, X0, X1, high) if i != 1 else (row(i, X0, .15, high), globals()['globelet']((.38, y0 + .09, up(i))))
            elif v == 3: # scrolls in nests and a few books
                if i in (1, 3): row(i, X0 if i == 1 else -.05, .1 if i == 1 else X1, high)
                x0, x1 = ((X0, X1) if i in (0, 2) else (.16, X1) if i == 1 else (X0, -.1)); g = []; r = .036; n = int((x1 - x0) / (2 * r + .004))
                for lay in range(3 if i == 0 else 2):
                    for k in range(n - lay):
                        if rnd(0, 1) < .13 * lay: continue
                        g.append(scroll(rnd(.24, .28), r * rnd(.85, 1), (x0 + r + (2 * r + .003) * (k + lay * .5), .0 + rnd(-.02, .01), up(i) + lay * r * 1.72), (0, 0, 90), pick('Cloth@accent', 'Cloth@main', 'Leather'), sides=7))
                for j in range(0, len(g), 10): join(g[j:j + 10], 'scrolls')
            elif v == 5:
                if i == 0: b = since(); [book_flat(.17, .24, .05, (-.4 + rnd(-.02, .02), 0, up(0) + j * .051), rnd(-14, 14)) for j in range(4)]; join(added(b), 'books'); pot(smooth_profile([(.07, 0), (.12, .07), (.11, .16), (.06, .2), (.07, .23)], 2), .015, (.25, 0, up(0)), mat='Clay', name='jar')
                if i == 1: row(1, X0, -.15, high); b = since(); candle((.42, -.05, up(1) + .012), .1, .02); lathe([(0, 0), (.05, 0), (.055, .012), (0, .012)], 12, (.42, -.05, up(1)), mat='Brass'); join(added(b), 'candle')
                if i == 2: row(2, .1, X1, high); scroll(.26, .035, (-.3, 0, up(2)), (0, 0, 12))
                if i == 3: b = since(); weave_basket(.1, .13, .15, (-.3, 0, up(3)), 6, 14); [bpy.data.objects.remove(o) for o in added(b)]; pot(smooth_profile([(.09, 0), (.13, .06), (.13, .12)], 2), .014, (-.3, 0, up(3)), mat='WoodDark', name='bowl')
            else:
                if i == 0: row(0, X0, .2, high)
                if i == 1: b = since(); [place(book_flat(.17, .25, .045, (0, 0, 0)), (x, y, up(1) + z), (0, a, q)) for x, y, z, a, q in ((-.1, 0, .0, 0, 20), (.12, -.02, 0.01, 6, -35), (0, 0, .055, -4, 70))]; join(added(b), 'books'); row(1, .3, X1, high)
                if i == 3: row(3, -.35, .4, high)
    elif v == 2: # bottles and jars
        kinds = list(BOTTLES); g = []
        for i in range(4):
            x = X0 + .06; b = since()
            while x < X1 - .05:
                k = pick(*kinds[:-1]); s = rnd(1.15, 1.5) * (1.0 if k != 'vial' else 1.3); w = max(r for r, z in BOTTLES[k]) * s; x += w * .7
                if x + w > X1: break
                if rnd(0, 1) < .3: pot([(w * .8, 0), (w, .02), (w, w * 2.2), (w * .7, w * 2.6), (w * .8, w * 2.8)], .012, (x, y0 + .07, up(i)), mat=pick('Clay', 'Terracotta', 'Glaze@trim'), sides=10); lathe([(0, w * 2.75), (w * .85, w * 2.75), (w * .8, w * 3.), (0, w * 3.1)], 8, (x, y0 + .07, up(i)), mat='Linen')
                else: bottle(k, (x, y0 + .07 + rnd(-.02, .03), up(i)), s, pick('Glass@main', 'Glass@accent', 'Glass@trim', 'Glass@main'), sides=9, wax=pick(None, 'Wax'))
                x += w + .015
            q = sorted(added(b), key=lambda o: co(o)[:, 0].mean()); [join(q[j:j + 6], 'jars') for j in range(0, len(q), 6)]
    else: # spices: little drawers below, jars and bunches above
        for i in (0, 1):
            for k in range(4): w = iw / 4 - .008; x = (k - 1.5) * iw / 4; z = up(i); h = b0[i + 1] - b0[i] - t - .006; o = join([board((w, D - .09, h), (x, .02, z + h / 2), mat=pick('WoodPale', 'WoodOak'), bevel=.008, wear=.001), lathe([(0, 0), (.009, 0), (.008, .012), (.018, .022), (.012, .032), (0, .034)], 8, (x, .02 - (D - .09) / 2 + .001, z + h / 2), (90, 0, 0), 'Brass')], 'drawer')
        for i in (2, 3, 4):
            b = since(); x = X0 + .07; c = 0
            while x < X1 - .05:
                w = rnd(.045, .06); z = up(i); h = rnd(.13, .19)
                if c % 4 == 3: sack(w * 2.3, .2, (x + .01, -.02, z), rnd(0, 90), pick('Linen', 'Canvas'), tie=False)
                else: pot([(w * .8, 0), (w, .012), (w * .98, h * .75), (w * .75, h * .9), (w * .85, h)], .01, (x, y0 + .07, z), mat=pick('Clay', 'Glaze@main', 'Terracotta', 'Glaze@trim'), sides=11); lathe([(0, h - .01), (w * .8, h - .01), (w * .9, h + .01), (w * .3, h + .022), (w * .3, h + .035), (0, h + .04)], 9, (x, y0 + .07, z), mat=pick('WoodDark', 'WoodPale'))
                x += w * 2 + .022; c += 1
            q = sorted(added(b), key=lambda o: co(o)[:, 0].mean()); [join(q[j:j + 6], 'jars') for j in range(0, len(q), 6)]
def globelet(at):
    b = since(); blob((.15, .15, .15), (0, 0, .13), mat='Clay', sub=2); lathe([(0, 0), (.06, 0), (.06, .012), (.015, .025), (.012, .06), (0, .06)], 12, mat='Brass'); tube([(0, .085 * math.cos(a), .13 + .085 * math.sin(a)) for a in np.linspace(-1.6, 1.6, 9)], .005, 5, 'Brass')
    for o in added(b): place(o, at)
    o = [x for x in added(b) if x.name.startswith('blob')][0]; food_uv(o, 'cabbage') if False else None; join(added(b), 'globe')

@kind('Breakables/Chest', 5, pieces=True)
def chest(v):
    w, d, h, t = .9, .56, .44, .03; m = {1: 'WoodOak', 2: 'WoodDark', 3: 'WoodRed', 4: 'WoodPale', 5: 'WoodOld'}[v]; ir = {1: 'Iron', 2: 'Iron', 3: 'Brass', 4: 'Bronze', 5: 'IronRust'}[v]; R = d / 2; z0 = h + .004; G = []; arc = []
    def add(*o): G.extend(o)
    bd((w - .01, d - .01, .03), (0, 0, .025), m=m, name='floor')
    if v in (1, 5): walls(w, d, .035, h - .035, 2 if v == 1 else 3, t, m, .002, nails=False)
    elif v == 2: walls(w, d, .035, h - .035, 1, t, m, 0, nails=False, names='wall')
    elif v == 3: walls(w, d, .06, h - .06, 1, t, m, 0, nails=False, names='wall'); [o for x in (-1, 1) for y in (-1, 1) for o in [lathe([(0, 0), (.035, 0), (.05, .02), (.05, .045), (.035, .062), (0, .062)], 12, (x * (w / 2 - .05), y * (d / 2 - .05), 0), mat='Brass', name='foot')]]
    else: walls(w, d, .035, h - .035, 4, t, ('WoodPale', 'WoodOak'), .002, nails=False, names='board', upright=True)
    # the lid
    if v in (1, 5):
        n = 6; R1 = R
        for i in range(n): a0, a1 = math.pi * i / n + .004, math.pi * (i + 1) / n - .004; o = stave(a0, a1, -w / 2, w / 2, .026, m, R=lambda z: R, nz=1, na=2); put(o, co(o)[:, [2, 0, 1]]); add(o)
        for x in (-1, 1): add(place(prism([(R * .93 * math.cos(q), R * .93 * math.sin(q)) for q in np.linspace(0, math.pi, 13)], t, mat=m, along='x', bevel=.004), (x * (w - t) / 2, 0, 0), (0, 0, 90)))
        top = lambda y: math.sqrt(max(0, R * R - y * y)); arc = [((R + .007) * math.cos(q), (R + .007) * math.sin(q)) for q in np.linspace(math.pi, 0, 13)]
    elif v == 2: # flat and heavy
        for i in range(3): add(bd((w + .03, d / 3 + .006, .045), (0, (i - 1) * (d + .02) / 3, .0235), m=m))
        arc = [(-R - .012, -.0), (-R - .012, .024), (-R - .01, .046), (0, .046), (R + .01, .046), (R + .012, .024), (R + .012, 0)]
    elif v == 3: # a hipped lid with carvings
        o = new('lid', [(-w / 2 - .01, -R - .01, 0), (w / 2 + .01, -R - .01, 0), (w / 2 + .01, R + .01, 0), (-w / 2 - .01, R + .01, 0), (-w / 2 - .01, -R - .01, .05), (w / 2 + .01, -R - .01, .05), (w / 2 + .01, R + .01, .05), (-w / 2 - .01, R + .01, .05), (-w / 2 + .1, -R + .13, .16), (w / 2 - .1, -R + .13, .16), (w / 2 - .1, R - .13, .16), (-w / 2 + .1, R - .13, .16)], [(3, 2, 1, 0), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7), (4, 5, 9, 8), (5, 6, 10, 9), (6, 7, 11, 10), (7, 4, 8, 11), (8, 9, 10, 11)], m); modify(o, 'BEVEL', width=.008, segments=2, limit_method='ANGLE', angle_limit=.3); grain_uv(o, 'x'); add(soften(o, 35)); arc = [(-R - .013, 0), (-R - .013, .05), (-R + .13, .163), (R - .13, .163), (R + .013, .05), (R + .013, 0)]
    else: # a low vault, bound with hides and rope
        ys = np.linspace(-1, 1, 9); p = [(y * (R + .008), .05 + .09 * (1 - y * y)) for y in ys]; o = prism([(-R - .008, 0)] + p + [(R + .008, 0)], w + .02, mat='FurBrown', along='x', bevel=.012, seg=2); place(o, turn=(0, 0, 90)); add(o); arc = [(-R - .01, .0)] + [(y, z + .002) for y, z in p] + [(R + .01, 0)]
    bands = (-.3, .3) if v != 2 else (-.36, 0, .36)
    if v != 4:
        for x in bands: add(strap([(x, y, z) for y, z in arc], .05 if v != 5 else .045, .008, ir, .1, (1, 0, 0)))
        for x in bands: strap([(x, -d / 2 - .001, z) for z in (.02, h * .5, h - .004)], .05, .008, ir, .12, (1, 0, 0), name='strap'); strap([(x, d / 2 + .001, z) for z in (h - .004, h * .5, .02)], .05, .008, ir, 0, (1, 0, 0), name='strap')
    else:
        for x in (-.26, .26): add(tube([(x, y, z + .006) for y, z in arc], .011, 6, 'Rope')); tube([(x, -d / 2 - .009, .05), (x, -d / 2 - .009, h - .01)], .011, 6, 'Rope', 'rope'); tube([(x, d / 2 + .009, .05), (x, d / 2 + .009, h - .01)], .011, 6, 'Rope', 'rope')
    if v in (2, 5): [strap([(x * (w / 2 + .002), -d / 2 + .002, .05), (x * (w / 2 + .002), 0, .05), (x * (w / 2 + .002), d / 2, .05)], .04, .007, ir, .1, (0, 0, 1), name='strap') for x in (-1, 1)]
    if v == 3: q = [relief('tree', .3, (0, -d / 2, .245), .016, wood='WoodDark')]; join(sum(q, []), 'carving'); [join(relief('flower', .2, (x * .385, -d / 2, .245), .012, wood='WoodDark') if False else [prism(disc(.05, 8, (0, 0)), .012, (x * .385, -d / 2, .25), mat='Brass', bevel=.004, back=True)], 'boss') for x in (-1, 1)]
    # lock: the plate on the case, the hasp on the lid
    k = join([prism([(-.055, .05), (.055, .05), (.045, -.03), (0, -.065), (-.045, -.03)], .012, (0, -d / 2 - (.0 if v not in (3,) else .012), h - .075), mat='Brass' if v != 5 else ir, bevel=.003, back=True)], 'lock')
    y = -R - (.014 if v in (2, 3, 4) else .002); add(prism([(-.022, .035), (.022, .035), (.018, -.045), (0, -.06), (-.018, -.045)], .014, (0, y - .008, .0), mat='Brass' if v != 5 else ir, bevel=.003, back=True))
    for x in (-1, 1): ox = x * (w / 2 + .002); g = [tube(curve([(ox, -.075, h * .62), (ox + x * .035, -.07, h * .56), (ox + x * .04, 0, h * .52), (ox + x * .035, .07, h * .56), (ox, .075, h * .62)], 3), .009, 6, ir if v != 4 else 'Rope')] + [blob((.03, .05, .05), (ox, s * .075, h * .62), mat=ir, sub=1) for s in (-1, 1)]; join(g, 'grip')
    for o in G: place(o, (0, 0, z0))
    if v == 5: G[1].hide_render = False
    node('lid', G, (0, d / 2, z0))
    b = since(); lathe([(0, .05), (.385, .05), (.36, h * .55), (.2, h * .75), (0, h * .8)], 16, mat='Gold', wobble=.05); o = added(b)[0]; place(o, scale=(1, .56, 1)); c = co(o); c[:, 2] += .012 * noise(c * 40, 5) * (c[:, 2] > .1); put(o, c)
    for i in range(34): a = rnd(0, 6.3); q = math.sqrt(rnd(0, 1)); place(coin(.021, pick('Gold', 'Gold', 'Silver')), (.36 * q * math.cos(a), .2 * q * math.sin(a), h * (.8 - .24 * q ** 1.6) + .004), (rnd(-22, 22), rnd(-22, 22), 0))
    node('loot', added(b))

def flames(n, r, at, s): b = since(); [blob((s * rnd(.8, 1.2), s * rnd(.8, 1.2), s), (at[0] + math.cos(i * 2.4) * r * math.sqrt(i / n), at[1] + math.sin(i * 2.4) * r * math.sqrt(i / n), at[2] + rnd(0, s * .2)), (rnd(0, 90), rnd(0, 90), 0), 'Ember' if i % 3 != 1 else 'Coal', lumps=.4, sub=1) for i in range(n)]; [soften(o, 20) for o in added(b)]; return join(added(b), 'coals')
@kind('Breakables/Torch', 3, pieces=True, ground=False)
def torch(v): # its wall is y = 0; it comes forward, -y
    T = 17; mid = Vector((0, -.21, .05)); q = lambda p: Euler((math.radians(T), 0, 0)).to_matrix() @ Vector(p) + mid
    def tilt(o): return place(o, mid, (T, 0, 0))
    if v == 1:
        o = join([prism([(-.05, -.15), (0, -.175), (.05, -.15), (.065, 0), (.05, .13), (0, .16), (-.05, .13), (-.065, 0)], .022, mat='Iron', bevel=.005, back=True)] + [stud((0, -.022, z), (0, -1, 0), .012) for z in (-.12, .11)], 'plate'); tube(curve([(0, -.01, -.06), (0, -.08, -.075), (0, -.15, -.03), (0, -.175, .04)], 4), .012, 7, 'Iron', 'arm')
        tilt(lathe([(.03, -.02), (.044, -.02), (.044, .02), (.03, .02), (.03, -.02)], 12, mat='Iron', name='grip')); tilt(lathe([(0, -.36), (.018, -.36), (.024, -.2), (.031, 0), (.034, .2), (0, .2)], 10, mat='WoodOak', name='stick', wobble=.05))
        tilt(lathe([(0, .19), (.05, .19), (.088, .33), (.078, .33), (.04, .205), (0, .205)], 14, mat='Iron', name='bowl')); o = flames(9, .055, (0, 0, .3), .05); tilt(o)
    elif v == 2: # a bundle, bound with cloth and pitch, in a ring of iron
        o = join([board((.09, .02, .3), (0, -.01, 0), mat='WoodDark', along='z'), stud((0, -.02, .11), (0, -1, 0), .012), stud((0, -.02, -.11), (0, -1, 0), .012)], 'plate'); strap([(0, -.015, .035), (0, -.09, .035), (0, -.172, .035)], .032, .012, 'Iron', 0, (1, 0, 0), name='arm'); tube([q((.043 * math.cos(a), .043 * math.sin(a), .0)) for a in np.linspace(0, math.tau, 15)[:-1]], .01, 6, 'Iron', 'ring', closed=True)
        g = [tube([(math.cos(a) * .014, math.sin(a) * .014, -.36 - .02 * i), (math.cos(a + .5) * .02, math.sin(a + .5) * .02, 0), (math.cos(a) * .024, math.sin(a) * .024, .24)], [.012, .015, .016], 6, 'WoodOld') for i, a in enumerate(np.linspace(0, math.tau, 5)[:-1])]; tilt(join(g, 'stick'))
        tilt(lathe([(0, .16), (.04, .16), (.052, .2), (.055, .27), (.045, .32), (.02, .335), (0, .336)], 10, mat='LinenDirty', wobble=.08, name='cloth')); tilt(join([tube([(math.cos(a) * .056, math.sin(a) * .056, z + .01 * math.sin(a)) for a in np.linspace(0, math.tau, 11)[:-1]], .006, 5, 'Rope', closed=True) for z in (.19, .235, .28)], 'rope')); tilt(flames(5, .03, (0, 0, .325), .045))
    else: # a cage of iron on a wrought scroll
        o = join([prism(round_line([(0, -.2), (.05, -.12), (.03, -.02), (.07, .06), (.0, .17), (-.07, .06), (-.03, -.02), (-.05, -.12)], 4), .02, mat='Iron', bevel=.005, back=True), stud((0, -.02, .09), (0, -1, 0), .014), stud((0, -.02, -.12), (0, -1, 0), .012)], 'plate')
        tube(curve([(0, -.008, -.14), (0, -.09, -.17), (0, -.18, -.12), (0, -.205, -.02), (0, -.21, .06)], 4), .013, 7, 'Iron', 'arm'); tube(curve([(0, -.01, .03), (0, -.08, .035), (0, -.12, -.01), (0, -.09, -.05), (0, -.06, -.02), (0, -.08, 0)], 4), .008, 6, 'Iron', 'scroll')
        k = (0, -.21, 0); lathe([(0, .03), (.04, .035), (.075, .075), (.07, .085), (.03, .055), (0, .055)], 14, k, mat='Iron', name='bowl'); g = [tube(curve([(math.cos(a) * .06, -.21 + math.sin(a) * .06, .07), (math.cos(a) * .095, -.21 + math.sin(a) * .095, .16), (math.cos(a) * .085, -.21 + math.sin(a) * .085, .28), (math.cos(a) * .115, -.21 + math.sin(a) * .115, .335)], 3), .0075, 5, 'Iron') for a in np.linspace(0, math.tau, 7)[:-1]] + [tube([(math.cos(a) * .096, -.21 + math.sin(a) * .096, .19) for a in np.linspace(0, math.tau, 17)[:-1]], .008, 5, 'Iron', closed=True)]; join(g, 'cage')
        join([tube([(math.cos(a) * .045, -.21 + math.sin(a) * .045, .07), (math.cos(a + 2.7) * .04, -.21 + math.sin(a + 2.7) * .04, .3)], .019, 7, 'WoodOld') for a in (0, 2.1, 4.2)], 'logs'); o = flames(8, .05, (0, -.21, .25), .045)
    p = q((0, 0, .33)) if v < 3 else Vector((0, -.21, .3)); empty('fire', p)
@kind('Breakables/Brazier', 4, pieces=True)
def brazier(v):
    H = .86
    if v == 1:
        for x, y, a in ring(3, 1, -math.pi / 2): tube(curve([(x * .3, y * .3, 0), (x * .25, y * .25, .12), (x * .13, y * .13, .42), (x * .2, y * .2, .72), (x * .27, y * .27, .8)], 3), .017, 7, 'Iron', 'leg'); blob((.06, .06, .04), (x * .305, y * .305, .02), mat='Iron', sub=1, name='foot')
        lathe([(.13, .4), (.15, .4), (.15, .44), (.13, .44), (.13, .4)], 16, mat='Iron', name='ring'); lathe([(0, .7), (.18, .72), (.3, .83), (.335, .87), (.31, .875), (.17, .755), (0, .735)], 24, mat='Iron', name='bowl')
    elif v == 2: # a square basket of iron bars
        for x in (-1, 1):
            for y in (-1, 1): bd((.035, .035, .9), (x * .2, y * .2, .45), (y * 5, -x * 5, 0), 'Iron', 'z', name='leg')
        for z, s in ((.28, .44), (.56, .47), (.82, .51)):
            join([board((s, .022, .035), (0, y * s / 2 - y * .011, z), mat='Iron', wear=.001) for y in (-1, 1)] + [board((.022, s - .044, .035), (x * s / 2 - x * .011, 0, z), mat='Iron', along='y', wear=.001) for x in (-1, 1)], 'frame')
        for a in range(4): g = [tube([((i - 1.5) * .085, -.225, .55), ((i - 1.5) * .092, -.24, .83)], .009, 5, 'Iron') for i in range(4)]; [place(o, turn=(0, 0, 90 * a)) for o in g]; join(g, 'bars')
        lathe([(0, .54), (.32, .54), (.32, .57), (0, .57)], 4, turn=(0, 0, 45), mat='IronRust', name='plate')
        join([tube([(math.cos(a) * .15, math.sin(a) * .15, .6 + .03 * i), (-math.cos(a) * .16, -math.sin(a) * .16, .63 + .05 * i)], .035, 7, 'BarkOak' if i % 2 else 'WoodOld') for i, a in enumerate((.3, 1.7, 2.6))], 'logs')
    elif v == 3: # a cut stone with a bowl of bronze
        lathe([(0, 0), (.3, 0), (.3, .07), (.25, .1), (.14, .16), (.12, .4), (.13, .56), (.22, .64), (.24, .68), (0, .68)], 8, mat='StoneCut', name='stone', angle=25); lathe([(0, .67), (.16, .69), (.28, .79), (.33, .86), (.35, .88), (.3, .89), (.15, .74), (0, .71)], 24, mat='BronzeGreen', name='bowl')
        [tube([(x * .31, y * .31 - .05 * x, .83), (x * .37, y * .37 - .04 * x, .8), (x * .38, y * .38 + .0, .77), (x * .37, y * .37 + .04 * x, .8), (x * .31, y * .31 + .05 * x, .83)], .009, 6, 'BronzeGreen', 'ring') for x, y, a in ring(2)]
    else: # wide and low on beast feet, chased bronze
        o = lathe([(0, .5), (.17, .52), (.3, .62), (.335, .74), (.33, .82), (.36, .86), (.33, .87), (.3, .82), (.3, .74), (.265, .65), (.14, .56), (0, .545)], 30, mat='Bronze', name='bowl'); vary(o, lambda a, z: 1 + .022 * np.sin(a * 15) * smooth(z, .55, .62) * smooth(z, .8, .74))
        for x, y, a in ring(3, 1, -math.pi / 2): o = prism(round_line([(.24, .66), (.33, .6), (.31, .42), (.22, .28), (.22, .14), (.29, .07), (.36, .05), (.36, 0), (.22, 0), (.15, .1), (.15, .28), (.22, .44), (.22, .55)], 3), .05, mat='Bronze', bevel=.012, name='leg', seg=2); place(o, turn=(0, 0, math.degrees(a)))
        lathe([(.14, .25), (.17, .25), (.17, .275), (.14, .275), (.14, .25)], 18, mat='Bronze', name='ring')
    z = {1: .78, 2: .66, 3: .79, 4: .7}[v]; r = {1: .2, 2: .16, 3: .2, 4: .24}[v]; lathe([(0, z - .05), (r * .9, z - .02), (r, z + .02), (r * .4, z + .06), (0, z + .07)], 10, mat='Ember', name='embers')
    b = since(); [blob((.085, .07, .065), (math.cos(i * 2.4) * r * math.sqrt(i / 18), math.sin(i * 2.4) * r * math.sqrt(i / 18), z + .09 - .05 * i / 18), (rnd(0, 90), rnd(0, 90), 0), 'Coal' if i % 3 else 'Ember', lumps=.5, sub=1) for i in range(18)]; g = added(b); [soften(o, 20) for o in g]; [join(g[i:i + 6], 'coals') for i in range(0, 18, 6)]; empty('fire', (0, 0, z + .08))
@kind('Breakables/Chandelier', 4, pieces=True, ground=False)
def chandelier(v): # hangs from the origin; the flames are at a radius of 0.78, 0.54 below
    C = .78; A = ring(8, C)
    def cups(m='Iron', r=.05, z=-.705):
        for i, (x, y, a) in enumerate(A): b = since(); lathe([(0, z), (r * .5, z), (r, z + .014), (r, z + .022), (r * .5, z + .016), (.026, z + .016), (.026, z + .035), (0, z + .035)], 12, (x, y, 0), mat=m); candle((x, y, z + .02), -.55 - z - .02, .021, drips=2, sides=9); join(added(b), 'candle'); empty(f'fire{i + 1}', (x, y, -.54))
    def loop(m='Iron'): return tube([(.045 * math.cos(a), 0, -.045 + .045 * math.sin(a)) for a in np.linspace(0, math.tau, 13)[:-1]], .011, 6, m, 'loop', closed=True)
    if v == 1: # a wheel of oak on chains
        loop(); cups()
        for i in range(4): a = i * math.pi / 2 + .008; stave(a, a + math.pi / 2 - .016, -.79, -.71, .07, 'WoodOak', .035, lambda z: C, 'rim', 1, 6); 
        for i in range(4): a = i * math.pi / 2 + math.pi / 4; c, s = math.cos(a), math.sin(a); place(board((C - .1, .05, .055), ((C - .1) / 2 + .06, 0, -.755), mat='WoodDark', name='spoke'), turn=(0, 0, math.degrees(a))); b = since(); chain([(c * .02, s * .02, -.1), (c * (C - .02), s * (C - .02), -.7)], .075, .006, sides=4); join(added(b), 'chain')
        lathe([(0, -.82), (.05, -.82), (.09, -.79), (.09, -.72), (.05, -.7), (0, -.7)], 12, mat='WoodDark', name='hub')
        for i in range(4): a = i * math.pi / 2; strap([((C + .036) * math.cos(a + k), (C + .036) * math.sin(a + k), -.75) for k in (-.07, 0, .07)], .085, .007, 'Iron', .12, (0, 0, 1), name='band')
    elif v == 2: # a crown of wrought iron
        loop(); cups(z=-.70); lathe([(C - .012, -.8), (C + .004, -.8), (C + .004, -.7), (C - .012, -.7), (C - .012, -.8)], 40, mat='Iron', name='ring', angle=30); lathe([(.292, -.62), (.305, -.62), (.305, -.57), (.292, -.57), (.292, -.62)], 28, mat='Iron', name='ring', angle=30)
        tube([(0, 0, -.08), (0, 0, -.22)], .01, 6, 'Iron', 'rod')
        lathe([(0, -.3), (.025, -.29), (.04, -.25), (.025, -.21), (0, -.2)], 10, mat='Iron', name='ball')
        for i in range(8):
            a = i * math.pi / 4 + math.pi / 8; c, s = math.cos(a), math.sin(a); p = [(.02, -.26), (.13, -.3), (.24, -.45), (.3, -.6), (.42, -.72), (.6, -.76), (C - .005, -.75)]
            if i % 2 == 0: tube(curve([(c * r, s * r, z) for r, z in p], 3), .011, 6, 'Iron', 'arm')
            else: k = curve([(.3, -.6), (.36, -.5), (.46, -.52), (.45, -.62), (.38, -.6), (.4, -.56)], 3); tube([(c * q.x, s * q.x, q.y) for q in [Vector((a[0], a[1])) for a in k]], .008, 5, 'Iron', 'scroll')
        g = [prism(round_line([(0, .1), (.03, .04), (.012, .02), (.03, 0), (-.03, 0), (-.012, .02), (-.03, .04)], 3), .008, (0, -C - .004, -.7), mat='Iron', bevel=.002) for i in range(8)]; [place(o, turn=(0, 0, 22.5 + 45 * i)) for i, o in enumerate(g)]; [join(g[i:i + 4], 'leaves') for i in (0, 4)]
    elif v == 3: # antlers
        loop(); cups('Horn@coat', .055); b = since(); chain([(0, 0, -.08), (0, 0, -.42)], .07, .007); join(added(b), 'chain'); lathe([(0, -.5), (.04, -.49), (.05, -.45), (.03, -.41), (0, -.4)], 10, mat='Iron', name='ball')
        for i in range(8):
            a = i * math.pi / 4; T = [Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0))]; f = lambda r, s, z: T[0] * r + T[1] * s + Vector((0, 0, z)); k = 1 if i % 2 else -1
            g = [tube(curve([f(.03, 0, -.46), f(.18, .1 * k, -.7), f(.45, .13 * k, -.82), f(.68, .05 * k, -.79), f(C, 0, -.705)], 4), np.interp(np.linspace(0, 1, 17), [0, .3, 1], [.03, .028, .02]), 7, 'Horn@coat')]
            for r, s, z, dr, ds, dz in ((.22, .11, -.73, .06, .13, .16), (.45, .13, -.82, .1, .16, .12), (.6, .08, -.81, .14, .1, -.1)): g.append(tube(curve([f(r, s * k, z), f(r + dr * .5, (s + ds * .6) * k, z + dz * .35), f(r + dr, (s + ds) * k, z + dz)], 3), [.017, .015, .013, .011, .008, .005, .002], 6, 'Horn@coat'))
            join(g, 'antler')
        tube([(.3 * math.cos(a), .3 * math.sin(a), -.775 + .01 * math.sin(a * 7)) for a in np.linspace(0, math.tau, 25)[:-1]], .013, 6, 'Rope', 'rope', closed=True)
    else: # brass, eight arms from a turned stem
        loop('Brass'); cups('Brass', .058); tube([(0, 0, -.085), (0, 0, -.2)], .009, 6, 'Brass', 'rod'); lathe([(0, -.98), (.02, -.97), (.035, -.94), (.02, -.91), (.05, -.88), (.13, -.82), (.15, -.74), (.12, -.66), (.045, -.61), (.03, -.56), (.055, -.52), (.055, -.48), (.03, -.44), (.03, -.34), (.05, -.3), (.03, -.25), (.015, -.2), (0, -.195)], 18, mat='Brass', name='stem')
        for i in range(8): a = i * math.pi / 4; c, s = math.cos(a), math.sin(a); g = [tube([(c * r, s * r, z) for r, z in round_line([(.11, -.72), (.22, -.64), (.36, -.72), (.5, -.87), (.68, -.86), (.78, -.77), (C, -.70)], 3, False)], .012, 6, 'Brass'), tube([(c * r, s * r, z) for r, z in round_line([(.36, -.72), (.4, -.62), (.49, -.62), (.5, -.69), (.44, -.7)], 3, False)], .008, 5, 'Brass')]; join(g, 'arm')
run()
