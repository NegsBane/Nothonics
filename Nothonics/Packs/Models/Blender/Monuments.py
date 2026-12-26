"""Stone that hands have shaped: Quarry, ClayPit, Grave, Tomb, Obelisk, Column, ColumnBroken, Altar, Waystone.  bash bl.sh Monuments.py Grave_2"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from RockTools import *

def bx(size, at=(0, 0, 0), turn=(0, 0, 0)): return board(size, at, turn, 'StoneRough', bevel=0, wear=0, cuts=0)
def poly(points, thick, at=(0, 0, 0), turn=(0, 0, 0), m='StoneRough'):
    """A flat shape in x and z, this thick along y."""
    n = len(points); V = [(x, s * thick / 2, z) for s in (-1, 1) for x, z in points]; F = [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i, n + i, n + (i + 1) % n, (i + 1) % n) for i in range(n)]
    o = new('poly', V, F, m); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(o.data); bm.free(); box_uv(o); return place(o, at, turn)
def arc(cx, cz, r, a, b, n=10): return [(cx + r * math.cos(math.radians(a + (b - a) * i / n)), cz + r * math.sin(math.radians(a + (b - a) * i / n))) for i in range(n + 1)]
def mossy(o, seed, amount=.5, tris=400, foot=0., high=.014, size=2.4): return coat(o, moss(seed, amount, size, foot), 'Moss', high, tris, .02, rough=tuft)
def spade(at, turn):
    p = [tube([(0, 0, .28), (.006, 0, .7), (0, 0, 1.12)], .017, 7, 'WoodOak'), tube([(-.065, 0, 1.13), (.065, 0, 1.13)], .017, 7, 'WoodOak')]; b = board((.19, .012, .3), (0, 0, .15), mat='Iron', along='z', cuts=2, wear=.004); c = co(b); c[:, 1] += .5 * c[:, 0] ** 2 * 3; c[:, 0] *= 1 - .3 * smooth(-c[:, 2], -.08, 0); put(b, c); p += [b, lathe([(.02, .26), (.024, .3), (.02, .42)], 8, mat='Iron')]; return [place(o, at, turn) for o in p]
def candle(at, h=.2, r=.022, lights=None):
    z = at[2] + h; p = [lathe([(r * 1.5, 0), (r * 1.15, .012), (r, .03), (r * .97, h * .7), (r * 1.06, h - .01), (r * .8, h), (r * .3, h - .006), (0, h - .006)], 9, at, mat='Wax', wobble=.05), tube([(at[0], at[1], z - .01), (at[0] + .003, at[1], z + .018)], .0025, 4, 'Coal')]
    for i in range(3): a = rnd(0, 6.28); p.append(tube([(at[0] + r * .95 * math.cos(a), at[1] + r * .95 * math.sin(a), z - .006), (at[0] + r * 1.08 * math.cos(a), at[1] + r * 1.08 * math.sin(a), z - rnd(.03, .5) * h)], [.004, .006], 5, 'Wax'))
    lights.append((at[0], at[1], z + .03)); return p
def fires(L): return [empty('fire' if i == 0 else f'fire{i + 1}', q) for i, q in enumerate(L)]

def quarry(n):
    m = ('StoneRough', 'StonePale', 'StoneRough')[n - 1]; p = []
    def holes(o, a, b, count, depth=.16, r=.022):
        c = [tube([Vector(a).lerp(Vector(b), i / (count - 1)) + Vector((0, 0, .03)), Vector(a).lerp(Vector(b), i / (count - 1)) - Vector((0, 0, depth))], r, 7) for i in range(count)]; cut(o, join(c)); return o
    if n == 1:  # the bank, cut in steps, and a block that is nearly free
        o = [bx((2.2, .75, 1.0), (0, .4, .4)), bx((1.25, .8, .62), (-.45, -.1, .2)), bx((.7, .5, .3), (.75, -.15, .12))]; o = join(o); remesh(o, .02); c, k = co(o), nrm(o); back = smooth(c[:, 1], .35, .75) + smooth(np.abs(c[:, 0]), .95, 1.1) * .6; put(o, c + k * (np.clip(back, 0, 1) * (.22 * chips(c * 1.9 + 4, 41) - .05))[:, None])
        d = weather(o, .02, .9, 2200, m, 1, size=.8, keep=True); g = mossy(d, 3, .3, 500, size=1.6); p = [holes(finish(d, m, 2200), (-.98, -.12, .5), (.1, -.12, .5), 7), g]; p += [board((.02, .035, .13), (-.98 + .18 * i, -.12, .54), (rnd(-6, 6), rnd(-6, 6), 0), 'Iron', along='z', cuts=0) for i in (1, 2, 4, 5)]
    if n == 2:  # blocks that wait for the cart
        for s, a, t in (((.95, .62, .48), (-.55, .2, .33), (0, 0, 4)), ((.85, .6, .46), (.55, .25, .32), (0, 0, -7)), ((.8, .58, .44), (-.02, .22, .79), (0, 0, 12)), ((.7, .5, .42), (.45, -.52, .2), (0, 0, 33))): p.append(weather(bx(s, a, t), .02, .7, 380, m, len(p), size=.6))
        p += [tube([(x, -.25, .055), (x + .04, .72, .055)], .05, 9, 'WoodOld') for x in (-.95, -.3, .2, .9)]; r = [(-.02 + .43 * math.cos(a) * abs(math.cos(a)) ** -.7, .22 + .32 * math.sin(a) * abs(math.sin(a) or 1) ** -.7, .8) for a in np.linspace(.1, 6.2, 22)]; p.append(tube([(-.28, -.09, .55), (-.28, -.1, 1.0), (-.26, .1, 1.045), (-.2, .5, 1.05), (-.17, .56, .9), (-.17, .56, .6)], .016, 7, 'Rope')); p.append(tube([(.3, -.02, .55), (.29, -.04, 1.0), (.3, .1, 1.04), (.36, .5, 1.04), (.37, .56, .9), (.37, .56, .6)], .016, 7, 'Rope')); p.append(tube(curve([(-.26, .1, 1.05), (.0, .15, 1.14), (.3, .12, 1.05)], 4), .016, 7, 'Rope'))
    if n == 3:  # one great block, split along its wedges
        for s in (-1, 1):
            o = bx((.98, 1.15, .95), (s * .54, .12, .45), (0, s * 3, 0)); remesh(o, .02); c, k = co(o), nrm(o); face = smooth(-s * c[:, 0], -.12, -.04) * smooth(.93 - c[:, 2], .02, .1); c[:, 0] += face * .07 * fbm(np.stack([c[:, 1] * 4, c[:, 2] * 4, 0 * face], 1), 4, 3); rough_ = smooth(np.abs(c[:, 0]), .85, .98); put(o, c + k * (rough_ * .1 * chips(c * 2.6, 44))[:, None]); o = weather(o, .02, .8, 1100, m, 7 + s, size=.7)
            p.append(holes(o, (s * .055, -.4, .93), (s * .055, .64, .93), 7, .2, .026))
        p += [board((.05, .035, .15), (0, -.4 + 1.04 * i / 6, .9), (0, rnd(-5, 5), 0), 'Iron', along='z', cuts=0) for i in (1, 3, 4)]; p.append(weather(bx((.5, .36, .3), (.35, -.62, .13), (0, 0, 22)), .02, .9, 260, m, 5, size=.6))
    for i in range(26): a = rnd(-3.0, -.14); r = rnd(.75, 1.12); s = rnd(.04, .17) if i > 5 else rnd(.16, .24); p.append(stone((s, s * .75, s * .45), (r * math.cos(a) * 1.05, r * math.sin(a) * .74, 0), m=m, tris=44))
    save(f'Rocks/Quarry_{n}', p, name='Quarry', reach=.45, rays=32, floor=.4)

def claypit(n):
    o = ball(1, sub=8); c = co(o); a = np.arctan2(c[:, 1], c[:, 0]); r = np.hypot(c[:, 0], c[:, 1]); up = c[:, 2] > 0; R = np.where(up, r, 1.); hole = ((.12, 0, .62, .36), (0, 0, 0, 0), (-.05, -.45, .75, .3))[n - 1]; x, y = R * np.cos(a) * 1.28, R * np.sin(a) * 1.18; edge = 1 - .1 * noise(np.stack([np.cos(a) * 2 + n, np.sin(a) * 2, 0 * a], 1), 2); x *= edge; y *= edge; q = np.stack([x, y, 0 * x], 1); rim = 1 - smooth(R, .62, 1.); z = -.06 + .3 * rim
    if n == 1: d = np.hypot(x - .1, (y + .05) * 1.1); z = -.06 + .42 * np.exp(-((d - .78) / .27) ** 2) * (1 + .3 * noise(q * 1.7, 5)) + .05 * rim - .0; z += .15 * np.round(np.clip((.62 - d) * -3, -2, 0)) * 0
    if n == 2: z = -.06 + rim * (.75 * np.exp(-(((x + .2) / .62) ** 2 + ((y - .25) / .6) ** 2)) + .1)
    if n == 3: z = -.06 + rim * (.08 + .72 * smooth(y + .16 * noise(q * 2, 4), .0, .1) + .18 * smooth(y, .3, .9))
    z += rim * (.06 * fbm(q * 2.4 + n, 4, 7)); P = np.stack([x, y, np.where(up, z, -.12)], 1); put(o, P); remesh(o, .022); c, k = co(o), nrm(o); cutw = smooth(1 - k[:, 2], .3, .8); spades = np.abs((c[:, 0] * 5.5 + .4 * noise(c * 2, 8)) % 1 - .5); put(o, c + k * (cutw * (.03 * smooth(spades, .3, .5) - .02) + .018 * chips(c * 6, 9) + .008 * fbm(c * 12, 3, 3))[:, None]); g = coat(o, lambda c, m: smooth(np.hypot(c[:, 0] / 1.28, c[:, 1] / 1.18) + .2 * fbm(c * 2.4, 3, 6) + (.12 * smooth(c[:, 1], .4, .9) if n == 3 else 0), .86, .95), grass_material(), .03, 700, .04, rough=tuft); p = [finish(o, 'Clay', 2400, 48), g]
    water = lambda at, s: p.append(lathe([(0, 0), (1, 0), (1, -.02)], 22, mat='Water', wobble=.1)) or place(p[-1], at, (0, 0, 20), s)
    block_ = lambda at, t: p.append(place(finish(weather(board((.28, .19, .17), bevel=0, wear=0, cuts=0), .02, .5, 90, 'Clay', len(p), size=.5, keep=True), 'Clay', 90), at, t))
    if n == 1: water((.1, -.05, .06), (.55, .48, 1)); p += spade((-.72, .18, .26), (10, -16, 60)); [block_(a, (rnd(-4, 4), rnd(-4, 4), t)) for a, t in (((.82, -.55, .24), 20), ((.88, -.3, .27), 75), ((.86, -.43, .43), 45))]
    if n == 2:
        p += spade((.16, -.2, .3), (-18, 8, 0)); p.append(board((.26, 1.7, .045), (.72, -.28, .1), (3, 0, 14), 'WoodOld', along='y', cuts=3, wear=.01)); w = lathe([(.0, .02), (.17, .02), (.21, .12), (.235, .27), (.25, .285), (.235, .295), (.215, .27), (.19, .14), (.0, .1)], 18, (-.75, -.62, .08), mat='Wicker', wobble=.02); p += [w, tube(curve([(-.98, -.62, .34), (-.86, -.62, .56), (-.64, -.62, .56), (-.52, -.62, .34)], 4), .013, 6, 'Wicker')]
        for i in range(6): a = i * 2.4; p.append(stone((.17, .14, .12), (-.75 + .09 * math.cos(a), -.62 + .09 * math.sin(a), .28 + .02 * i), m='Clay', tris=60))
        water((.35, .72, .045), (.3, .16, 1))
    if n == 3: water((-.1, -.42, .055), (.62, .3, 1)); [block_(a, (0, 0, t)) for a, t in (((.7, -.15, .16), 10), ((.72, -.42, .15), 100), ((.7, -.25, .33), 40), ((-.86, -.12, .16), 70))]; p += spade((.12, .3, .62), (6, 10, 90)); b = lathe([(0, .015), (.13, .015), (.13, 0), (.14, 0), (.165, .28), (.15, .28), (.125, .04), (0, .04)], 14, (-.62, -.72, .06), (0, 0, 0), 'WoodOak'); p += [b] + [lathe([(q - .002, z - .02), (q + .008, z - .018), (q + .01, z + .018), (q, z + .02)], 14, (-.62, -.72, .06), mat='Iron') for q, z in ((.147, .06), (.163, .22))]
    p += [grass((1.2 * math.cos(a), 1.08 * math.sin(a), .05), 6, .22) for a in (.6, 1.4, 2.3, 3.4, 4.0, 5.6)]; save(f'Rocks/ClayPit_{n}', p, name='ClayPit', reach=.5, rays=32, floor=.45)

def grave(n):
    p = []; o = ball((.4, .78, .24) if n != 4 else (.4, .76, .12), (0, -.14, -.03), sub=7); c, k = co(o), nrm(o); c[:, 2] = np.where(c[:, 2] > 0, c[:, 2] ** .8 * (.8 if n != 4 else .5), c[:, 2]); put(o, c + k * (.05 * fbm(c * 4 + n, 4, 3) + .02 * chips(c * 9, 5))[:, None])
    g = coat(o, lambda c, m: smooth(fbm(c * 2.6 + n * 3, 4, 8) + (.65, .1, .3, .9, -.1)[n - 1] - .35, -.05, .1), grass_material(), .025, 900, .03, rough=tuft); c2 = co(g) if g else []; p += [finish(o, 'Soil', 700), g]
    if len(c2): p += [grass(c2[rng.randint(len(c2))], 5, rnd(.1, .2), .05) for _ in range((9, 4, 6, 16, 3)[n - 1])]
    slab = lambda pts, t, at, turn, m, sd, w=1., tr=900: weather(poly(pts, t, at, turn), .013, w, tr, m, sd, size=.55, keep=True)
    if n == 1: d = slab([(-.33, -.15), (.33, -.15), (.33, .72)] + arc(0, .72, .33, 0, 180, 10)[1:], .15, (0, .72, 0), (-2, 1, 0), 'StoneRough', 1, .8); cut_ = poly([(-.25, .12), (.25, .12), (.25, .7)] + arc(0, .7, .25, 0, 180, 10)[1:], .08, (0, .645, 0), (-2, 1, 0)); p.append(mossy(d, 4, .55, 300)); d = finish(d, 'StoneRough', 900); cut(d, cut_); box_uv(d); p.append(d); p += [weather(bx((.86, .3, .16), (0, .72, .05)), .018, .8, 260, 'StoneRough', 2, size=.5)]
    if n == 2:  # a field stone with one side made smooth, small stones around the mound
        o = boulders((.74, .42, .98), 402, .018, soft=.05, cuts=7, lo=.84, big=.05, small=.04, foot=.05); c = co(o); c[:, 1] += .72; f = plane(c, (0, -1, .06), -.58, .008); put(o, f); p.append(mossy(o, 5, .6, 300)); p.append(finish(o, 'RockGranite', 900))
        for i in range(18): a = i / 18 * math.tau + .1; x, y = .4 * math.cos(a), -.14 + .8 * math.sin(a); p.append(stone(rnd(.13, .2), (x, y, 0), m='RockGranite', tris=60)) if y < .55 else None
    if n == 3:  # broken across; the upper half fell forward on the mound
        edge = [(-.34, .42), (-.2, .5), (-.05, .44), (.1, .56), (.22, .52), (.34, .62)]; d = slab([(-.34, -.15), (.34, -.15)] + edge[::-1], .16, (0, .74, 0), (3, 0, 0), 'StoneDark', 3); p += [mossy(d, 6, .5, 200), finish(d, 'StoneDark', 600)]
        d = slab([(x, z) for x, z in edge] + [(.34, .82), (.2, .96), (0, 1.02), (-.2, .96), (-.34, .82)], .15, (0, 0, 0), (0, 0, 0), 'StoneDark', 4); place(d, (.04, .62, -.12), (82, 5, 0)); place(d, (.0, 0, 0), (0, 0, -9)); c = co(d); c[:, 2] += .06 - c[:, 2].min(); put(d, c); p.append(finish(d, 'StoneDark', 600)); p += [stone(rnd(.05, .12), (rnd(-.4, .4), rnd(.45, .62), .06), m='StoneDark', tris=44) for _ in range(7)]
    if n == 4:  # sunk to one side, long forgotten
        d = slab([(-.3, -.3), (.3, -.3), (.3, .55), (.2, .55), (.2, .66)] + arc(0, .66, .2, 0, 180, 8)[1:] + [(-.2, .55), (-.3, .55)], .17, (.02, .74, -.06), (-13, 15, 6), 'StoneMossy', 5, 1.3); p += [mossy(d, 7, .85, 420, foot=.16), finish(d, 'StoneMossy', 800)]; p += [grass((x, y, 0), 7, .28) for x, y in ((-.3, .62), (.32, .6), (.1, .58), (-.1, .86))]
    if n == 5:  # a wreath of leaves in the stone, a sprig on the earth
        d = slab([(-.3, -.15), (.3, -.15), (.36, .68), (.18, .86), (0, .92), (-.18, .86), (-.36, .68)], .15, (0, .74, 0), (-1, 0, 0), 'StonePale', 6, .5); d = finish(d, 'StonePale', 700); L = []
        for i in range(22):
            a = i / 22 * math.tau; q = ball((.052, .018, .022), sub=2); place(q, (0, 0, 0), (0, -math.degrees(a) - 90 - (22 if i % 2 else -22), 0)); r = .2 + (.018 if i % 2 else -.018); place(q, (r * math.cos(a), .655, .52 + r * math.sin(a))); L.append(paint(q, 'StonePale'))
        L += [paint(ball(.026, (.02 * i, .65, .315), sub=2), 'StonePale') for i in (-1, 1)]; L = join(L); box_uv(L); p += [d, soften(L, 50), weather(bx((.88, .32, .14), (0, .73, .04)), .018, .6, 240, 'StonePale', 8, size=.5)]
        S = curve([(-.1, -.45, .25), (0, -.3, .27), (.06, -.05, .26), (.16, .16, .22)], 4); p.append(tube(S, .007, 5, 'BarkDead'))
        for i, q in enumerate(S[1:]): s = -1 if i % 2 else 1; l = [q, q + Vector((s * .05, .015, .02)), q + Vector((s * .1, .06, .0)), q + Vector((s * .04, .055, .015))]; p.append(new('leaf', l * 2, [(0, 1, 2, 3), (7, 6, 5, 4)], 'Moss', [(0, 0), (.05, 0), (.1, .06), (.04, .05)] + [(.04, .05), (.1, .06), (.05, 0), (0, 0)]))
        for i in range(5): q = S[3 + i]; p.append(paint(ball(.012, q + Vector((rnd(-.03, .03), rnd(-.03, .03), .02)), sub=1), 'WoodRed'))
        for q in p[-5:]: box_uv(q)
    save(f'Rocks/Grave_{n}', p, name='Grave', reach=.4, rays=32, floor=.4)

def tomb(n):
    p = []; m = ('StoneCut', 'StoneDark', 'StoneMossy')[n - 1]
    o = bx((1.02, 2.02, .62), (0, 0, .43)); cut(o, bx((.74, 1.74, .8), (0, 0, .62)))
    if n == 1:
        for s in (-1, 1): [cut(o, bx((.12, .52, .36), (s * .53, y, .44))) for y in (-.62, 0, .62)]; cut(o, bx((.66, .12, .36), (0, s * 1.03, .44)))
        d = weather(join([o, bx((1.16, 2.16, .16), (0, 0, .08))]), .018, .6, 2600, m, 1, size=.5); p.append(d); L = weather(join([bx((1.16, 2.16, .12), (0, 0, .8)), bx((1.0, 2.0, .08), (0, 0, .89)), bx((.7, 1.7, .06), (0, 0, .94))]), .018, .6, 1300, m, 2, size=.5)
    if n == 2:
        d = weather(join([o] + [tube([(x, y, .1), (x, y, .74)], .1, 10) for x in (-.5, .5) for y in (-1.0, 1.0)] + [bx((1.18, 2.18, .13), (0, 0, .06))]), .018, .7, 2600, m, 3, size=.5); p.append(d); r = poly([(-.58, 0), (.58, 0), (.58, .08), (0, .3), (-.58, .08)], 2.16, (0, 0, .73)); L = [r, tube([(0, -1.1, 1.0), (0, 1.1, 1.0)], .045, 8)] + [poly([(-.6, .06), (.6, .06), (.6, .12), (0, .34), (-.6, .12)], .1, (0, y, .73)) for y in (-.7, 0, .7)]; L = weather(join(L), .018, .7, 1500, m, 4, size=.5)
        for s in (-1, 1): p.append(lathe([(.075, -.012), (.1, 0), (.075, .012)], 14, (s * .53, 0, .46), (0, 90, 0), 'Bronze')); 
    if n == 3:  # rough, old, its lid cracked and pushed aside
        c = co(o); d = weather(o, .02, 1.6, 0, m, 5, size=.9, keep=True); c, k = co(d), nrm(d); put(d, c + k * (.035 * chips(c * 3.2, 7))[:, None]); c = co(d); c[:, 2] -= .1; put(d, c); p += [mossy(d, 5, .45, 600, .2), finish(d, m, 2200)]; L = bx((1.14, 2.1, .2), (0, 0, .1)); L = weather(L, .02, 1.5, 0, m, 6, size=.9, keep=True); c, k = co(L), nrm(L); put(L, c + k * (.03 * chips(c * 3, 8))[:, None]); g = mossy(L, 8, .62, 800); L = join([finish(L, m, 1000), g]); w = cut(copy(L), bx((3, 3, 3), (0, -.42 - 1.5, 0), (0, 0, 0))); place(L, (.0, 0, .64), (0, 0, 0)); bpy.data.objects.remove(w)
        place(L, (0, 0, 0), (0, 0, 7)); place(L, (.12, .03, 0)); p += [stone(rnd(.1, .2), (x, y, 0), m=m, tris=60) for x, y in ((.62, -.7), (.6, -.3), (-.6, .5))] + [grass((x, y, 0), 6, .22) for x, y in ((-.6, -.8), (.6, .8), (-.58, .1))]; grass_material()
    e = finish(ball((.4, .9, .1), (0, 0, .16), sub=4), 'Soil', 200); p.append(e); c = co(L); L.name = L.data.name = 'lid'; z = float(c[:, 2].min()); pivot(L, (-.57, 0, z)); save(f'Rocks/Tomb_{n}', p, L, name='Tomb', reach=.5, rays=32, floor=.35)

def obelisk(n):
    if n == 1: s = [bx((1.0, 1.0, .2), (0, 0, .1)), bx((.82, .82, .2), (0, 0, .28)), bx((.66, .66, .22), (0, 0, .48))]; o = lathe([(0, .5), (.36, .5), (.245, 2.72), (0, 3.2)], 4, turn=(0, 0, 45), mat='StoneRough'); r = [bx((.5, .5, .05), (0, 0, z)) for z in (.98, 1.04)]; d = weather(join(s + [o] + r), .02, .7, 0, 'StoneCut', 1, size=.7, keep=True); p = [finish(d, 'StoneCut', 2600)]
    if n == 2:  # the point is gone, and moss came
        q = ball(.4, (.24, -.1, 3.1), sub=4); o = lathe([(0, 0), (.42, 0), (.29, 2.95), (0, 2.95)], 4, turn=(0, 0, 45), mat='StoneRough'); c = co(o); cut(o, q); g = tube([(.31 * math.cos(a) * (1 - z * .11), .31 * math.sin(a) * (1 - z * .11), z) for a, z in ((t * 3.3, .4 + t * .26) for t in np.linspace(0, 8, 60))], .024, 6); d = weather(join([o, bx((.96, .9, .3), (0, 0, .06), (0, 0, 9))]), .02, 1.5, 0, 'StoneMossy', 2, size=.8, keep=True); mo = mossy(d, 3, .55, 700, .3); d = finish(d, 'StoneMossy', 2300); place(d, turn=(1.5, 2.5, 0)); place(mo, turn=(1.5, 2.5, 0)); p = [d, mo, stone((.4, .3, .22), (.4, -.3, 0), m='StoneMossy', tris=120), stone((.16, .13, .1), (.12, -.46, 0), m='StoneMossy')]
    if n == 3:  # eight sides, bands of bronze
        s = [lathe([(0, 0), (.5, 0), (.5, .16), (.42, .2), (.42, .36), (.34, .42), (.3, .42), (.2, 2.7), (.25, 2.74), (.25, 2.86), (0, 3.18)], 8, turn=(0, 0, 22.5), mat='StoneDark', angle=20)]; d = weather(s, .02, .5, 0, 'StoneDark', 3, size=.6, keep=True); p = [finish(d, 'StoneDark', 2200)] + [lathe([(r - .03, z - .05), (r + .012, z - .045), (r + .022, z), (r + .012, z + .045), (r - .03, z + .05)], 8, turn=(0, 0, 22.5), mat='BronzeGreen', angle=20) for r, z in ((.285, .62), (.252, 1.5), (.222, 2.3))]
    save(f'Rocks/Obelisk_{n}', p, name='Obelisk', reach=.6, floor=.4)

def shaft(z0, z1, r0, r1, flutes=16, deep=.09, sides=64, twist=0., bulge=.04, square=0.):
    """A fluted (or twisted, or square) drum."""
    nz = 14; V = []; F = []
    for i in range(nz + 1):
        t = i / nz; z = z0 + (z1 - z0) * t; r = r0 + (r1 - r0) * t + bulge * r0 * math.sin(math.pi * t)
        for j in range(sides): a = j / sides * math.tau; q = r * (1 - deep * abs(math.sin(a * flutes / 2)) ** .7) if flutes else r; q = q if not square else q * min(1 / max(abs(math.cos(a)), abs(math.sin(a))), square); V.append((q * math.cos(a + twist * t), q * math.sin(a + twist * t), z))
    for i in range(nz):
        for j in range(sides): k = (j + 1) % sides; F.append((i * sides + j, i * sides + k, (i + 1) * sides + k, (i + 1) * sides + j))
    F += [tuple(reversed(range(sides))), tuple(range(nz * sides, (nz + 1) * sides))]; return new('shaft', V, F, 'StoneRough')
STYLE = {1: ('StonePale', 'fluted'), 2: ('StoneCut', 'round'), 3: ('StoneRough', 'square'), 4: ('MarbleDark', 'twisted')}
def pillar(style, h=3.2, cap=True):
    """The parts of a column, still loose. Its foot is .9 wide."""
    foot = [bx((.9, .9, .14), (0, 0, .07))]; top = []; H = h
    if style == 'fluted': foot.append(lathe([(0, .1), (.42, .12), (.44, .18), (.42, .25), (.37, .27), (.36, .31), (.38, .35), (.36, .4), (0, .4)], 32)); body = shaft(.36, H - .4, .335, .27); top = [lathe([(0, H - .45), (.27, H - .45), (.29, H - .42), (.27, H - .38), (.29, H - .33), (.4, H - .2), (.42, H - .15), (0, H - .15)], 32), bx((.86, .86, .16), (0, 0, H - .08))]
    if style == 'round': foot.append(lathe([(0, .1), (.43, .1), (.43, .2), (.36, .34), (0, .34)], 8, turn=(0, 0, 22.5))); body = lathe([(0, .3), (.33, .3), (.33, H * .34), (.365, H * .34 + .03), (.365, H * .34 + .11), (.32, H * .34 + .14), (.3, H - .5), (.34, H - .47), (.34, H - .4), (0, H - .4)], 28); top = [lathe([(0, H - .42), (.31, H - .42), (.45, H - .16), (.45, H - .1), (0, H - .1)], 8, turn=(0, 0, 22.5)), bx((.88, .88, .12), (0, 0, H - .06))]
    if style == 'square': foot.append(bx((.78, .78, .24), (0, 0, .2))); body = shaft(.3, H - .3, .3, .28, 0, 0, 64, 0, 0, 1.18); foot += [bx((.66, .66, .1), (0, 0, H * .5))]; top = [bx((.7, .7, .1), (0, 0, H - .36)), bx((.8, .8, .16), (0, 0, H - .24)), bx((.9, .9, .18), (0, 0, H - .09))]
    if style == 'twisted': foot.append(lathe([(0, .1), (.43, .12), (.45, .2), (.36, .3), (.34, .36), (0, .36)], 32)); body = shaft(.33, H - .42, .31, .27, 6, .2, 72, 3.6, .02); top = [lathe([(0, H - .46), (.29, H - .46), (.33, H - .42), (.29, H - .38), (.35, H - .28), (.43, H - .14), (0, H - .14)], 32), bx((.88, .88, .15), (0, 0, H - .075))]
    return foot, body, top if cap else []
def drums(o, joints, seed=0):
    """Cuts a standing shape across into closed pieces, from the ground up."""
    c = co(o); Z = [c[:, 2].min() - 1] + list(joints) + [c[:, 2].max() + 1]; out_ = []
    for i in range(len(Z) - 1):
        x = copy(o); bm = bmesh.new(); bm.from_mesh(x.data)
        for z, s in ((Z[i], 1), (Z[i + 1], -1)):
            if 0 < (i if s > 0 else i + 1) < len(Z) - 1:
                g = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, z + .003 * s), plane_no=(rnd(-.02, .02) * 0, 0, 1), clear_inner=s > 0, clear_outer=s < 0); e = [q for q in g['geom_cut'] if isinstance(q, bmesh.types.BMEdge) and q.is_boundary]; bmesh.ops.holes_fill(bm, edges=e, sides=0)
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4]); bm.to_mesh(x.data); bm.free(); out_.append(x)
    bpy.data.objects.remove(o); return out_
def nodes(pieces, first='foot'):
    """Names pieces and lets each turn around its own middle."""
    for i, o in enumerate(pieces): c = co(o); o.name = o.data.name = first if i == 0 else f'drum{i}'; pivot(o, tuple((c.min(0) + c.max(0)) / 2)) if i else None
    return pieces
JOINTS = {1: (.42, 1.22, 2.02, 2.74), 2: (.34, 1.1, 1.95, 2.72), 3: (.32, 1.05, 1.62, 2.28, 2.8), 4: (.37, 1.15, 1.95, 2.73)}
def even(o, tris):
    """Fewer triangles, and all of them look outward."""
    decimate(o, tris); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(o.data); bm.free(); return o
def column(n):
    """Foot, drums and head are solid pieces of their own, so that it can fall."""
    m, st = STYLE[n]; f, b, t = pillar(st); d = weather(join(f + [b] + t), .0165, (.6, .7, .9, .35)[n - 1], 0, m, n, size=.5, keep=True); p = drums(d, JOINTS[n]); k = (4400 if n in (1, 4) else 2900) // len(p); p = nodes([finish(even(o, k), m, k, 44) for o in p]); save(f'Rocks/Column_{n}', p[:1], *p[1:], name='foot', reach=.5, floor=.4)
def snap(o, z, seed, tilt=.35, above=True):
    """Breaks a shape across at about this height; keeps the lower part, or the upper one."""
    b = ball(3, (0, 0, 0), sub=6); c = co(b); g = np.where(c[:, 2] < 0, z + .14 * chips(np.stack([c[:, 0] * 2.5, c[:, 1] * 2.5, 0 * c[:, 0]], 1), 5 + seed) + .05 * fbm(c * [3, 3, 0], 3, seed) + tilt * c[:, 0] * .5, 4.); c[:, 2] = g; put(b, c)
    if not above: return modify(o, 'BOOLEAN', operation='INTERSECT', object=b, solver='EXACT'), bpy.data.objects.remove(b)
    return cut(o, b, least=.1)
def broken(n):
    m, st = STYLE[(1, 2, 4)[n - 1]]; f, b, t = pillar(st, 3.2); z = (1.75, 2.3, .85)[n - 1]; o = weather(join(f + [b]), .0165, 1., 0, m, n + 5, size=.5, keep=True); snap(o, z, n, (.4, -.5, .3)[n - 1]); p = []
    for q in drums(o, [j for j in JOINTS[(1, 2, 4)[n - 1]] if j < z - .3]): g = mossy(q, n, (.5, .4, .55)[n - 1], 220, .12); q = finish(even(q, 1000), m, 1000, 44); p.append(join([q, g]) if g else q)
    stand = len(p)
    if n == 1: d = shaft(-.36, .36, .29, .28); d = weather(d, .018, 1.2, 900, m, 8, size=.5); p.append(place(d, (.12, -.58, .24), (90, 0, 72)))
    if n == 2: [place(q, turn=(3, -5, 0)) for q in p]; d = weather(join(t), .018, 1.2, 700, m, 9, size=.5); c = co(d); c[:, 2] -= 2.9; put(d, c); p.append(place(d, (-.18, -.62, .32), (74, 0, 24)))
    if n == 3:
        for i, (a, r, l) in enumerate((((.1, -.66, .23), (90, 0, 82), .62), ((-.64, .1, .22), (90, 0, 8), .5))): d = shaft(-l / 2, l / 2, .28, .27, 6, .2, 72, .8, 0); p.append(place(weather(d, .018, 1.3, 800, m, 11 + i, size=.5), a, r))
    s = [stone(rnd(.07, .24), (.62 * math.cos(a), .62 * math.sin(a), 0), m=m, tris=50) for a in (3.6, 4.0, 5.2, 5.9, .7, 2.2, 2.6)]; p = nodes(p); save(f'Rocks/ColumnBroken_{n}', p[:1] + s, *p[1:], name='foot', reach=.5, floor=.4)

def altar(n):
    L = []; p = []
    if n == 1:  # table of dressed stone, runner, two tall candlesticks
        p = [weather(bx((2.4, 1.5, .18), (0, 0, .09)), .025, .7, 500, 'StoneCut', 1, size=.7), weather(join([bx((1.6, .8, .74), (0, 0, .55)), bx((1.74, .94, .12), (0, 0, .24)), bx((1.76, .94, .1), (0, 0, .88))] + [bx((.2, .2, .7), (x, -.38, .55)) for x in (-.72, 0, .72)]), .018, .5, 1900, 'StoneCut', 2, size=.5), weather(bx((2.0, 1.06, .13), (0, 0, .985)), .018, .5, 700, 'StonePale', 3, size=.5)]
        ys = [-.62, -.56, -.545, -.535, -.3, 0, .3, .535, .56]; zs = [.42, .7, .95, 1.055, 1.06, 1.061, 1.06, 1.055, .8]; xs = np.linspace(-.36, .36, 7); V = [(x, y - (.02 * math.sin(x * 22) if j < 2 else 0), z + .002) for j, (y, z) in enumerate(zip(ys, zs)) for x in xs]; F = [(j * 7 + i, j * 7 + i + 1, j * 7 + i + 8, j * 7 + i + 7) for j in range(8) for i in range(6)]; r = new('runner', V, F, 'Velvet@accent'); modify(r, 'SOLIDIFY', thickness=.012, offset=1); box_uv(r); soften(r, 60); p.append(r); p += [board((.72, .016, .02), (0, -.635, .425), mat='Gold@trim' if 0 else 'Gold', cuts=0), board((.72, .016, .02), (0, .565, .8), mat='Gold', cuts=0)]
        for x in (-.76, .76): p.append(lathe([(0, 0), (.09, 0), (.09, .015), (.03, .04), (.022, .1), (.034, .13), (.02, .16), (.02, .24), (.03, .26), (.055, .28), (.055, .295), (0, .29)], 14, (x, 0, 1.05), mat='Gold')); p += candle((x, 0, 1.34), .16, .024, L)
        p.append(lathe([(0, 0), (.07, 0), (.03, .03), (.03, .05), (.15, .1), (.19, .16), (.18, .165), (.13, .11), (0, .08)], 20, (0, -.05, 1.065), mat='Gold'))
    if n == 2:  # a rough slab on two stones
        t = boulders((2.3, 1.3, .3), 422, .024, soft=.02, cuts=9, lo=.8, big=.06, small=.05, foot=0); c = co(t); c[:, 2] = np.minimum(c[:, 2], .26 + .008 * fbm(c * 5, 3, 2)) + .78; put(t, c); p = [mossy(t, 4, .28, 500, size=1.5), finish(t, 'RockGranite', 1500)]
        for x, s in ((-.7, 1), (.66, 2)): o = boulders((.55, .95, .95), 424 + s, .024, cuts=9, big=.07); c = co(o); c[:, 0] += x; put(o, c); p += [mossy(o, 3, .3, 200, .15), finish(o, 'RockGranite', 700)]
        p.append(finish(place(boulders((1.0, .3, .2), 428, .03), (0, -.55, 0)), 'RockGranite', 260))
        for x, y, h, r in ((-.85, -.2, .22, .04), (-.72, -.32, .12, .035), (-.75, -.08, .3, .035), (.75, -.3, .16, .045), (.9, -.12, .26, .035), (.62, -.12, .1, .03)): p += candle((x, y, 1.03), h, r, L)
        p.append(lathe([(0, .02), (.13, .02), (.2, .09), (.22, .14), (.2, .14), (.15, .06), (0, .05)], 18, (0, -.12, 1.02), mat='Clay', wobble=.03))
    if n == 3:  # round, with a bowl of fire
        p = [weather(lathe([(0, 0), (1.18, 0), (1.18, .13), (1.02, .13), (1.02, .27), (0, .27)], 12, mat='StoneRough', angle=20), .025, .7, 900, 'StonePale', 6, size=.7)]; c = co(p[0]); c[:, 1] *= .64; put(p[0], c); body = [shaft(.25, .9, .52, .5, 20, .1, 80, 0, .03), lathe([(0, .2), (.62, .22), (.62, .3), (.54, .36), (0, .36)], 32), lathe([(0, .82), (.52, .84), (.66, .96), (.68, 1.0), (.68, 1.07), (0, 1.07)], 32)]; p.append(weather(body, .018, .5, 2900, 'StonePale', 7, size=.5)); p.append(lathe([(0, 0), (.13, 0), (.1, .03), (.1, .05), (.27, .12), (.36, .22), (.38, .25), (.35, .25), (.25, .16), (0, .13)], 24, (0, 0, 1.065), mat='Bronze')); p += [stone(rnd(.06, .11), (.17 * math.cos(i * 2.4) * (i / 14) ** .5 * 1.3, .17 * math.sin(i * 2.4) * (i / 14) ** .5 * 1.3, 1.2 + .02 * (i % 3)), m=pick('Coal', 'Ember'), tris=44) for i in range(14)]; L.append((0, 0, 1.3))
        for i in range(8): a = i / 8 * math.tau + .2; x, y = .57 * math.cos(a), .57 * math.sin(a); p += candle((x, y, 1.065), rnd(.07, .16), .024, L) if i % 2 == 0 else []
    if n == 4:  # dark slab on four pillars, a back wall with niches
        p = [weather(join([bx((2.4, 1.5, .15), (0, 0, .075)), bx((2.1, 1.24, .13), (0, .04, .2))]), .025, .6, 700, 'StoneDark', 8, size=.7), weather(bx((1.96, .92, .15), (0, -.04, .99)), .018, .4, 600, 'MarbleDark', 9, size=.5)]; q = [shaft(.26, .92, .11, .1, 6, .16, 36, 2.4, .02) for _ in range(4)]; [place(o, (x, y, 0)) for o, (x, y) in zip(q, ((-.8, -.36), (.8, -.36), (-.8, .28), (.8, .28)))]; q += [lathe([(0, .25), (.16, .25), (.16, .31), (.11, .35), (0, .35)], 16, (x, y, 0)) for x in (-.8, .8) for y in (-.36, .28)] + [lathe([(0, .84), (.1, .84), (.17, .9), (.17, .93), (0, .93)], 16, (x, y, 0)) for x in (-.8, .8) for y in (-.36, .28)]; p.append(weather(q, .014, .4, 3000, 'StoneDark', 10, size=.4)); w = poly([(-1.0, .25), (1.0, .25), (1.0, 1.2), (.8, 1.2), (.8, 1.34)] + arc(0, 1.34, .45, 0, 180, 1)[0:0] + [(.42, 1.34), (.3, 1.44), (0, 1.5), (-.3, 1.44), (-.42, 1.34), (-.8, 1.34), (-.8, 1.2), (-1.0, 1.2)], .2, (0, .56, 0)); [cut(w, poly([(x - .13, 1.12), (x + .13, 1.12), (x + .13, 1.22)] + arc(x, 1.22, .13, 0, 180, 8)[1:], .16, (0, .47, 0))) for x in (-.6, 0, .6)]; p.append(weather(w, .016, .5, 1500, 'StoneDark', 11, size=.5))
        for x in (-.6, 0, .6): p += candle((x, .47, 1.12 if 0 else 1.115), .09, .022, L)
        for x, y, h in ((-.82, -.3, .2), (-.7, -.38, .12), (.82, -.3, .24), (.68, -.36, .1), (-.86, -.12, .14), (.86, -.1, .15)): p += candle((x, y, 1.065), h, .026, L)
        p.append(lathe([(0, 0), (.12, 0), (.05, .025), (.04, .05), (.1, .09), (.16, .15), (.15, .155), (.09, .1), (0, .08)], 18, (0, -.18, 1.065), mat='Silver'))
    save(f'Rocks/Altar_{n}', p, *fires(L), name='Altar', reach=.5, rays=32, floor=.4)

def carve(o, lines, r=.02, toward=(0, -1, 0), m='Glow@glow', shell=None):
    """Lines cut into a stone, with light at the bottom of the cut. lines: of points in front of the stone; they are thrown against it."""
    o.data.calc_loop_triangles(); T = BVHTree.FromPolygons([v.co for v in o.data.vertices], [tuple(t.vertices) for t in o.data.loop_triangles]); G = []; C = []; t = Vector(toward)
    for l in lines:
        P = []
        for q in l:
            h = T.ray_cast(Vector(q) + t * 3 if shell is None else Vector(q) * 3, -t if shell is None else -Vector(q))
            if h[0] is not None: P.append(h[0] - (t if shell is None else Vector(q).normalized()) * .004)
        if len(P) > 2: S = [P[0]] + [(P[i - 1] + P[i] * 2 + P[i + 1]) / 4 for i in range(1, len(P) - 1)] + [P[-1]]; C.append(tube(S, r * 1.35, 6, o.data.materials[0].name)); G.append(tube([q - (t if shell is None else q.normalized()) * r * .55 for q in S], r * .95, 6, m))
    for c in C: cut(o, c)
    return G
def spiral(cx, cz, r, turns, n=60, a0=0., s=1): return [(cx + r * (i / n) * math.cos(a0 + s * turns * math.tau * i / n), 0, cz + r * (i / n) * math.sin(a0 + s * turns * math.tau * i / n)) for i in range(3, n + 1)]
def waystone(n):
    p = []; z = 1.4; base = lambda sd, m, h=.24: p.append(finish(boulders((1.9, 1.8, h), sd, .035, cuts=9, big=.09, foot=.2), m, 600))
    def standing(size, sd, m, at=(0, 0, 0), soft=.02, turn=(0, 0, 0), tris=1900):
        o = boulders(size, sd, .022, soft=soft, cuts=10, lo=.78, big=.05, small=.035, foot=.1, unit=max(size) / 2.2); c = co(o); c = plane(c, (.05, -1, .05), .8 * -c[:, 1].min(), .01) + at; put(o, c); place(o, turn=turn); p.append(mossy(o, sd, .42, 500, .3, size=1.8)); return finish(o, m, tris)
    if n == 1:  # a tall stone, one line that winds up into a spiral
        base(431, 'RockGranite'); o = standing((.95, .55, 2.5), 432, 'RockGranite'); l = [spiral(0, 1.75, .27, 2.6, 70, 4.7), [(.0 + .1 * math.sin(i * .5), 0, 1.45 - i * .045) for i in range(24)], [(-.22 + .05 * math.sin(i * .6 + 1), 0, 1.25 - i * .05) for i in range(14)], [(.22 + .05 * math.sin(i * .6 + 1), 0, 1.25 - i * .05) for i in range(16)]]; p += carve(o, l) + [o]; z = 1.7
    if n == 2:  # a stone with a round window
        base(433, 'RockCliff'); o = boulders((1.75, .5, 2.45), 434, .024, soft=.03, cuts=9, lo=.82, big=.05, small=.035, foot=.05); h = lathe([(0, -1), (.4, -1), (.36, 0), (.4, 1), (0, 1)], 26, (0, 0, 1.5), (90, 0, 0)); cut(o, h); remesh(o, .022); p.append(mossy(o, 7, .42, 600, .3, size=1.8)); o = finish(o, 'RockCliff', 2500); R = [(.53 * math.cos(a), 0, 1.5 + .53 * math.sin(a)) for a in np.linspace(0, math.tau, 44)]; l = [R] + [[(math.cos(a) * r, 0, 1.5 + math.sin(a) * r) for r in np.linspace(.6, .74, 5)] for a in np.linspace(0, math.tau, 17)[:-1]]; p += carve(o, l, .018) + [o]; z = 1.5
    if n == 3:  # three leaning stones around a small one that shines
        base(435, 'RockDark'); L = []
        for i, (h, w) in enumerate(((2.45, .62), (2.0, .55), (1.75, .6))):
            o = standing((w, .4, h), 436 + i, 'RockDark', tris=1000); g = carve(o, [[(.09 * math.sin(k * .55 + i), 0, h * .84 - k * h * .028) for k in range(24)], [(.12 * math.cos(a), 0, h * .5 + .12 * math.sin(a)) for a in np.linspace(0, math.tau, 16)]], .017); q = [o] + g + [p.pop(-1)]
            for x in q:
                if x: place(x, (0, .0, 0), (11, 0, 0)); place(x, (0, .56, .05)); place(x, turn=(0, 0, i * 120 + 24 + 180))
            p += [x for x in q if x]
        p += [lean(crystal(.1 * k, .75 * k, m='Glow@glow'), (.1 * x, .1 * y, .1), t, w) for k, x, y, t, w in ((1, 0, 0, 4, 0), (.7, 1, 0, 24, 0), (.6, -1, .5, 28, 160), (.55, 0, -1, 30, 260))]; z = 1.0
    if n == 4:  # dressed, four-sided, on steps; rings run around it
        p.append(weather(join([lathe([(0, 0), (1.0, 0), (1.0, .15), (0, .15)], 8, turn=(0, 0, 22.5), angle=20), lathe([(0, .1), (.74, .1), (.74, .3), (0, .3)], 8, turn=(0, 0, 22.5), angle=20)]), .025, .8, 700, 'StoneRough', 12, size=.7)); o = lathe([(0, .2), (.4, .2), (.34, 1.75), (.42, 1.85), (.42, 1.98), (.3, 2.1), (0, 2.6)], 4, turn=(0, 0, 45), mat='StoneRough', angle=20); o = weather(o, .018, .6, 1700, 'StoneRough', 13, size=.6); l = [[(math.cos(a), math.sin(a), h + .05 * math.sin(a * 8)) for a in np.linspace(0, math.tau, 72)] for h in (0,)]
        G = []; 
        for t, w in (((0, -1, 0), 0), ((1, 0, 0), 1), ((0, 1, 0), 2), ((-1, 0, 0), 3)):
            f = lambda x, z: (x, 0, z) if w % 2 == 0 else (0, x, z); L = [[f(q[0], q[2]) for q in spiral(0, 1.4, .15, 2, 40, w)], [f(.16 * s, 1.1 - i * .1) for i in range(7) for s in [1 - .0 * i]], [f(-.16, 1.1 - i * .1) for i in range(7)], [f(.0 + .06 * (1 if i % 2 else -1), 1.08 - i * .1) for i in range(7)]]; G += carve(o, L, .015, t)
        p += G + [o]; p.append(lathe([(.86, .152), (.92, .16), (.86, .168)], 40, mat='Glow@glow')); z = 1.5
    p += [grass((r * math.cos(a), r * math.sin(a), 0), 6, .24) for a, r in ((.4, .95), (1.7, .9), (3.0, .98), (4.3, .92), (5.5, .97))] if n != 4 else []; grass_material(); save(f'Rocks/Waystone_{n}', p, empty('light', (0, -.45 if n != 3 else 0, z)), name='Waystone', reach=.6, rays=32, floor=.42)

if __name__ == '__main__': run({'Quarry': (quarry, 3), 'ClayPit': (claypit, 3), 'Grave': (grave, 5), 'Tomb': (tomb, 3), 'Obelisk': (obelisk, 3), 'Column': (column, 4), 'ColumnBroken': (broken, 3), 'Altar': (altar, 4), 'Waystone': (waystone, 4)}, 900)
