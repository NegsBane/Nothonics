"""What one sees from the road, 20 to 200 m away: City, Dungeon, StoneCircle, Camp, Bridge, Ruin, Shrine, Village. TowerFar and Mill: Towers.py.
Each is built twice, near and _far.  bash bl.sh Landmarks.py City_1 Ruin"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Climb import *

def town_solid(pts, way, back, front, jamb, h=7.):
    """What is solid of a town: all inside its ring of walls as one block as high as its roofs, and its gatehouse, with the way in open as deep as
    one sees into it. way: half the width of the way in; back: where it ends; front: where the gatehouse begins; jamb: how far the gatehouse reaches to each side."""
    c = (sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)); out_ = [(p[0] + .75 * (p[0] - c[0]) / math.hypot(p[0] - c[0], p[1] - c[1]), p[1] + .75 * (p[1] - c[1]) / math.hypot(p[0] - c[0], p[1] - c[1])) for p in pts]
    def cut(poly, a, b, d):  # the part of a polygon where a * x + b * y <= d
        q = []
        for p, n in zip(poly, poly[1:] + poly[:1]):
            s, t = a * p[0] + b * p[1] - d, a * n[0] + b * n[1] - d
            if s <= 0: q.append(p)
            if s * t < 0: q.append((p[0] + (n[0] - p[0]) * s / (s - t), p[1] + (n[1] - p[1]) * s / (s - t)))
        return q
    for poly in (cut(out_, 1, 0, -way), cut(out_, -1, 0, -way), cut(cut(cut(out_, -1, 0, way), 1, 0, way), 0, -1, -back)):
        if len(poly) > 2: P.hit([(*p, -.5) for p in poly], [(*p, h) for p in poly])
    for s in (-1, 1): q = [(s * way, front), (s * jamb, front), (s * jamb, back + .6), (s * way, back + .6)][::s]; P.hit([(*p, -.5) for p in q], [(*p, h) for p in q])
def hill_solid(o, mouth, deep=1.7, pieces=34):
    """What is solid of a hill with a tunnel: the hulls of its parts beside, above and behind the mouth, which stays open as deep as it goes."""
    x, z, w, h, _ = mouth; me = o.data; c = np.array([o.matrix_world @ v.co for v in me.vertices]); E = np.array([e.vertices[:] for e in me.edges]); a, b = c[E[:, 0]], c[E[:, 1]]; e = 1e-4
    for axis, at_ in ((0, x - w / 2), (0, x + w / 2), (2, z + h), (1, deep), (1, 2.6)):  # points on the cuts belong to both sides
        s, t = a[:, axis] - at_, b[:, axis] - at_; k = s * t < 0; c = np.concatenate([c, a[k] + (b[k] - a[k]) * (s[k] / (s[k] - t[k]))[:, None]])
    X, Y, Z = c[:, 0], c[:, 1], c[:, 2]; mid = np.abs(X - x) <= w / 2 + e
    for part in (X <= x - w / 2 + e, X >= x + w / 2 - e):
        for half in (Y <= 2.6 + e, Y >= 2.6 - e): hull_hit(c[part & half], pieces)
    hull_hit(c[mid & (Z >= z + h - e)], pieces); hull_hit(c[mid & (Z <= z + h + e) & (Y >= deep - e)], pieces)
def hull_hit(points, faces):
    if len(points) < 4: return
    bm = bmesh.new(); [bm.verts.new(p) for p in points]; bmesh.ops.convex_hull(bm, input=bm.verts); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); me = bpy.data.meshes.new('h'); bm.to_mesh(me); bm.free(); h = bpy.data.objects.new('h', me); bpy.context.scene.collection.objects.link(h); decimate(h, faces)
    bm = bmesh.new(); bm.from_mesh(h.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.verts.index_update(); P.hits.append(([v.co.copy() for v in bm.verts], [tuple(v.index for v in f.verts) for f in bm.faces])); bm.free(); bpy.data.objects.remove(h)
def rocks_(spots, m='RockCliff'):
    """Rocks that nobody walks through."""
    rocks(spots, m); [P.hit([(x - s * .3, y - s * .3, -.2), (x + s * .3, y - s * .3, -.2), (x + s * .3, y + s * .3, -.2), (x - s * .3, y + s * .3, -.2)], [(x - s * .22, y - s * .22, s * .55), (x + s * .22, y - s * .22, s * .55), (x + s * .22, y + s * .22, s * .55), (x - s * .22, y + s * .22, s * .55)]) for x, y, s in spots if s > .45]
def ring(points, h, gate=0, **k):
    """Town walls around, against the clock as seen from above, so that the outer side is outside. gate: half as wide as the way in, which the front leaves open."""
    for a, b in zip(points, points[1:] + points[:1]):
        if gate and a[0] < -gate and b[0] > gate: curtain(a, (-gate, a[1]), h, **k); curtain((gate, b[1]), b, h, **k)
        else: curtain(a, b, h, **k)
        t = k.get('thick', .7) + .28; box((t, t, h + .12), (*a, 0), m=k.get('m', 'StoneBlocks'), top=.92)
def leaves_(w, h, to):
    """The two leaves of a town's gate, shut: iron bands and a bar over the boards that arch(back='Planks') or a box has there."""
    if P.far: return
    with at(to):
        box((.07, .08, h * .93), (0, -.05, .04), m='WoodDark')
        for s in (-1, 1): [box((w * .43, .05, .13), (s * w * .245, -.05, z), m='Iron') for z in (h * .16, h * .52)]; box((.09, .07, .3), (s * .2, -.07, h * .33), m='Iron')
# ---------------------------------------------------------------- City: 16 wide, front wall near y = 0, houses behind
def city(n):
    def build():
        P.detail = 1; M = []
        if n == 1:  # timber town: a stone foot, a palisade on it, painted beams everywhere
            pts = [(-7.6, -.2), (7.6, -.2), (7.2, 6.8), (-7.2, 6.8)]; ring(pts, 1.1, gate=1.3, m='StoneRubble', teeth=False, thick=.8, string=None)
            with at((0, 0, 1.0)): stakes([(-7.5, -.2), (-1.7, -.2)], 1.9, .12, step=D(.25, .62), sides=5); stakes([(1.7, -.2), (7.5, -.2)], 1.9, .12, step=D(.25, .62), sides=5); [stakes([(s * 7.5, -.1), (s * 7.2, 6.8)], 1.7, .17, step=D(.36, .9), sides=4) for s in (-1, 1)]; stakes([(7.2, 6.8), (-7.2, 6.8)], 1.6, .17, step=D(.4, 1.1), sides=4)
            for s in (-1, 1): box((1.5, 1.7, 3.3), (s * 2.0, 0, 0), m='StoneRubble', top=.92); box((1.75, 1.95, 1.5), (s * 2.0, 0, 3.3), m='Planks', floor=True); window(s * 2.0, -1.0, 3.8, .5, .5, shut=False); slab_roof(1.95, 1.75, 1.7, (s * 2.0, 0, 4.75), 'RoofShingle', .3, .2, ends=.25); P.far or [beam((s * 2 + q * .9, -1.0, 3.3), (s * 2 + q * .9, -1.0, 4.8), .13) for q in (-1, 1)] + [beam((s * 2 - .9, -1.0, z), (s * 2 + .9, -1.0, z), .13) for z in (3.35, 4.75)]
            box((2.8, 1.3, 1.15), (0, 0, 3.0), m='Planks', floor=True); slab_roof(2.9, 1.3, .8, (0, 0, 4.15), 'RoofShingle', .3, 0); arch(2.2, 2.8, 1.0, (0, -.2, 0), 'WoodDark', .2, blocks=False, back='Planks'); leaves_(2.2, 2.8, (0, -.2, 0)); window(-.5, -.67, 3.35, .4, .45, shut=False); window(.5, -.67, 3.35, .4, .45, shut=False)
            for (x, y, w, d, h, t, r, u) in ((-5.6, 1.9, 2.3, 1.9, 2.6, 90, 'RoofTile', 2), (-3.4, 2.4, 2.2, 1.8, 3.2, 0, 'RoofShingle', 2), (4.0, 2.2, 2.4, 1.9, 3.0, 0, 'RoofTile', 2), (6.1, 2.6, 2.2, 1.7, 2.6, 90, 'RoofShingle', 2), (-5.8, 4.9, 2.3, 2.0, 3.4, 0, 'RoofShingle', 2), (-2.8, 5.2, 2.2, 1.9, 3.9, 90, 'RoofTile', 2), (3.4, 5.2, 2.3, 2.0, 3.8, 90, 'RoofShingle', 2), (5.9, 5.3, 2.0, 1.8, 3.0, 0, 'RoofTile', 1), (-1.1, 2.6, 1.6, 1.6, 2.5, 0, 'RoofTile', 1), (1.6, 2.7, 1.7, 1.5, 2.7, 90, 'RoofShingle', 1)): M += [house((x, y, 0), w, d, h, t, 1.35, pick('Plaster', 'PlasterOld'), pick('WoodDark', 'WoodRed'), r, .22, floors=u, jut=.08, chimney=pick(-1, 1), doors=False)]
            M += [house((.2, 4.9, 0), 3.8, 2.7, 4.3, 0, 1.75, 'Plaster', 'WoodDark', 'RoofShingle', .3, floors=2, jut=.12, chimney=-1, doors=False, cap='WoodDark')]; box((1.0, 1.0, 1.5), (.2, 4.9, 6.1), m='Planks'); turned([(.95, 7.5), (.5, 8.1), (.12, 9.6), (0, 10.1)], 4, (.2, 4.9, 0), 'RoofShingle', math.pi / 4); banner((.2, 4.9, 9.9), 1.); [window(.2, 4.38, 6.5, .4, .6, shut=False)]
        if n == 2:  # fortress: high walls, round towers, a keep
            pts = [(-7.2, 0), (7.2, 0), (7.0, 6.6), (-7.0, 6.6)]; ring(pts, 3.7, gate=1.3); [tower((x, y, 0), r, h, rm='RoofSlate', roof=k, rh=2.6, flag_=f) for x, y, r, h, k, f in ((-7.1, .1, 1.0, 5.0, 'inner', 0), (7.1, .1, 1.0, 5.0, 'inner', 0), (-6.9, 6.5, .9, 5.2, 'flat', 0), (6.9, 6.5, .9, 5.2, 'flat', 0), (-2.15, -.25, .95, 5.6, 'inner', 1), (2.15, -.25, .95, 5.6, 'inner', 1))]
            box((2.6, 1.3, 1.6), (0, -.1, 3.1), m='StoneBlocks', floor=True); merlons((-1.2, -.65), (1.2, -.65), 4.7, .24, 'StoneBlocks'); arch(2.1, 2.7, 1.5, (0, -.3, 0), 'StoneRough', .3, back='Planks'); leaves_(2.1, 2.7, (0, -.3, 0)); P.far or [rod((x, -.75, .0), (x, -.75, 2.6), .03, 'IronRust', 5) for x in (-.8, -.4, 0, .4, .8)] + [rod((-1.0, -.75, z), (1.0, -.75, z), .03, 'IronRust', 5) for z in (.9, 1.5, 2.1)]
            for i in (-1, 0, 1): P.far or box((.3, .5, .3), (i * .8, -.85, 3.1), m='StoneRough')
            tower((.3, 4.6, 0), 1.55, 7.6, square=True, roof='flat', flare_=1.1, slits=0); [window(.3 + q * .7, 3.0, z, .35, .7, shut=False) for q in (-1, 1) for z in (4.2, 5.9)]; tower((1.75, 5.9, 0), .62, 9.0, roof='cone', rh=1.9, flag_=True, slits=0); tower((-3.0, 5.4, 0), .85, 6.4, roof='cone', rh=2.6, slits=2)
            for (x, y, w, d, h, t) in ((-4.9, 2.2, 2.6, 1.9, 3.7, 0), (4.3, 2.3, 2.7, 2.0, 3.9, 0), (4.9, 4.9, 2.4, 2.1, 4.6, 90), (-5.3, 4.6, 2.3, 1.9, 4.0, 90), (-1.9, 2.1, 1.8, 1.6, 3.4, 90)): M += [house((x, y, 0), w, d, h, t, 1.5, 'StoneBlocks', None, 'RoofSlate', .18, floors=2, chimney=pick(-1, 1), doors=False)]
        if n == 3:  # south: pale walls, flat roofs, domes
            W = 'PlasterOld'; pts = [(-7.3, 0), (7.3, 0), (7.0, 6.6), (-7.0, 6.6)]; ring(pts, 3.1, m=W, foot=True, string='StonePale'); [tower((x, y, 0), 1.0, 4.6, W, 'flat', square=True, flare_=1.12, trim='StonePale', slits=2) for x, y in ((-7.1, 0), (7.1, 0), (-6.8, 6.5), (6.8, 6.5))]
            for s in (-1, 1): tower((s * 2.1, -.1, 0), .85, 5.2, W, 'dome', 'Copper', 2.0, square=False, sides=D(12, 6), flare_=1.12, trim='StonePale', slits=2)
            box((3.2, 1.5, 4.0), (0, -.2, 0), m=W); merlons((-1.3, -.85), (1.3, -.85), 4.0, .24, W); arch(1.9, 2.9, .5, (0, -1.0, 0), 'StonePale', .3, back='Planks'); leaves_(1.9, 2.9, (0, -1.0, 0)); P.far or box((3.0, .1, .5), (0, -.97, 3.4), m='Glaze@main')
            for (x, y, w, d, h, r) in ((-5.0, 2.0, 2.6, 1.9, 3.5, 0), (-2.6, 2.4, 1.7, 1.7, 4.2, 0), (3.0, 2.2, 2.1, 1.8, 3.6, 1), (5.3, 2.4, 1.9, 2.1, 4.4, 0), (-5.2, 4.7, 2.2, 2.1, 4.9, 2), (4.6, 5.0, 2.4, 2.0, 5.2, 2), (-2.7, 5.3, 1.9, 1.7, 5.3, 1)):
                box((w, d, h), (x, y, 0), m=W); [window(x + q * w * .28, y - d / 2 - .02, h - z, .34, .55, shut=False, wood='WoodPainted@trim') for q in (-1, 1) for z in D((.95, 1.9), (.95,))]; window(x + w / 2 + .02, y, h - 1., .34, .55, 'right', False); window(x - w / 2 - .02, y, h - 1., .34, .55, 'left', False)
                if r == 1: slab_roof(w, d, .55, (x, y, h - .02), 'RoofTile', .2, .15)
                elif r == 0: [box(q, (x + a, y + b, h), m=W) for q, a, b in (((w, .14, .35), 0, -d / 2 + .07), ((w, .14, .35), 0, d / 2 - .07), ((.14, d, .35), -w / 2 + .07, 0), ((.14, d, .35), w / 2 - .07, 0))]; P.far or [rod((x + w * .3 * q, y - d * .3, h), (x + w * .3 * q, y - d * .3, h + .95), .035, 'WoodOld', 5) for q in (-1, 1)] + [rod((x + w * .3 * q, y + d * .3, h), (x + w * .3 * q, y + d * .3, h + .95), .035, 'WoodOld', 5) for q in (-1, 1)] + [box((w * .72, d * .72, .04), (x, y, h + .93), (3, 0, 0), 'Canvas', floor=True)]
                else: turned([(w * .4, h), (w * .42, h + .3), (w * .41, h + .6), (w * .33, h + 1.0), (w * .18, h + 1.28), (0, h + 1.4)], D(14, 6), (x, y, 0), 'BronzeGreen')
            box((3.2, 3.0, 5.0), (.2, 4.7, 0), m=W); box((3.4, 3.2, .25), (.2, 4.7, 5.0), m='StonePale'); turned([(1.35, 5.2), (1.35, 6.0), (1.46, 6.05), (1.46, 6.2), (1.4, 6.6), (1.42, 6.9), (1.32, 7.5), (1.0, 8.1), (.5, 8.55), (.1, 8.8), (.06, 9.1), (.14, 9.2), (0, 9.5)] if not P.far else [(1.4, 5.2), (1.4, 6.9), (1.0, 8.1), (0, 8.8)], D(20, 8), (.2, 4.7, 0), 'Copper'); turned([(1.37, 5.2), (1.37, 5.95)], D(20, 8), (.2, 4.7, 0), W)
            for i in range(D(8, 0)): a = i / 8 * math.tau + .39; box((.26, .1, .5), (.2 + 1.37 * math.cos(a), 4.7 + 1.37 * math.sin(a), 5.35), (0, 0, math.degrees(a) + 90), 'Coal')
            tower((-.6 - 2.5 + 1.0, 3.6, 0), .42, 7.4, W, 'dome', 'Copper', 1.3, sides=D(10, 5), flare_=1.3, trim='StonePale', slits=3); banner((7.1, 0, 5.3), 1.); rod((7.1, 0, 4.4), (7.1, 0, 5.9), .035, 'WoodDark', D(5, 3)); banner((-7.1, 0, 5.3), 1.); rod((-7.1, 0, 4.4), (-7.1, 0, 5.9), .035, 'WoodDark', D(5, 3))
        if n == 4:  # north: field stone and great steep halls
            pts = [(-7.4, 0), (-4, -.5), (4, -.5), (7.4, 0), (7.0, 6.7), (-7.0, 6.7)]; ring(pts, 1.9, gate=1.1, m='StoneRubble', teeth=False, thick=1.0, string=None); [stakes([(a[0], a[1]), (b[0], b[1])], 3.0, .12, 'WoodDark', step=D(.5, 1.0), rail=False) for a, b in zip(pts, pts[1:] + pts[:1]) if not (a == (-4, -.5))]; [stakes([(s * 3.9, -.5), (s * 1.75, -.5)], 3.0, .12, 'WoodDark', step=D(.5, 1.0), rail=False) for s in (-1, 1)]
            def hall(x, y, w, d, h, t, tiers=1, m='RoofShingle'):
                with at((x, y, 0), t):
                    box((w, d, h), m='WoodDark'); P.far or box((w + .16, d + .16, .7), m='StoneRubble', wear=.02); rh = d * 1.15; gables(w, d, rh, h, 'Planks'); slab_roof(w, d, rh, (0, 0, h), m, .42, .38, .12, .12, .2, cap='WoodOld')
                    for s in (-1, 1):  # crossed boards that rise above the ridge
                        for q in (-1, 1): beam((s * (w / 2 + .42), q * (d / 2 + .5), h - .9 * .85), (s * (w / 2 + .42), -q * .32, h + rh + .62), .12, 'WoodOak', .2)
                        window(s * (w / 2 + .02), 0, h + .3, .5, .6, 'right' if s > 0 else 'left', False)
                    for i in range(D(int(w / .9), 0)):
                        for s in (-1, 1): beam((-w / 2 + .45 + i * .9, s * (d / 2 + .04), 0), (-w / 2 + .45 + i * .9, s * (d / 2 + .04), h), .16, 'WoodOak')
                    if tiers > 1: z = h + rh * .62; box((w * .42, d * .42, 1.3), m='WoodDark', to=(0, 0, z)); slab_roof(w * .42, d * .42, d * .62, (0, 0, z + 1.3), m, .28, .22, .1, .06, .15, ends=.8); window(-.0, -d * .21 - .02, z + .75, .5, .4, shut=False)
            hall(.1, 4.4, 4.6, 2.9, 2.6, 0, 2); hall(-4.6, 2.3, 3.1, 2.0, 2.0, 0); hall(4.7, 2.2, 2.9, 1.9, 2.1, 0, 1, 'RoofThatch'); hall(-5.0, 5.0, 2.6, 2.0, 2.4, 90); hall(4.9, 5.1, 2.7, 2.1, 2.5, 90); hall(-1.6, 1.8, 1.7, 1.3, 1.9, 90, 1, 'RoofThatch'); hall(2.0, 1.9, 1.7, 1.3, 1.9, 90)
            for s in (-1, 1): box((1.35, 1.5, 4.0), (s * 1.75, -.6, 0), m='StoneRubble', top=.85); box((1.5, 1.6, .9), (s * 1.75, -.6, 4.0), m='WoodDark', floor=True); slab_roof(1.6, 1.5, 1.9, (s * 1.75, -.6, 4.85), 'RoofShingle', .3, .25, cap='WoodOld'); window(s * 1.75, -1.42, 4.25, .5, .4, shut=False)
            beam((-2.0, -.9, 3.2), (2.0, -.9, 3.2), .34, 'WoodOak'); beam((-2.0, -.9, 3.75), (2.0, -.9, 3.75), .28, 'WoodOak'); P.far or [rod((x, -.95, 3.2), (x, -.95, 3.75), .06, 'WoodOak', 6) for x in (-.7, 0, .7)]; box((2.3, .2, 3.0), (0, -.55, 0), m='Planks'); leaves_(2.2, 3.0, (0, -.65, 0)); banner((-1.75, -.6, 6.7), .9); rod((-1.75, -.6, 6.4), (-1.75, -.6, 7.4), .03, 'WoodDark', D(5, 3)); banner((1.75, -.6, 6.7), .9); rod((1.75, -.6, 6.4), (1.75, -.6, 7.4), .03, 'WoodDark', D(5, 3))
        if P.kind == 'solid': town_solid(pts, *((1.1, -.2, -.85, 2.75), (1.05, -.75, -1.2, 3.1), (.95, -1.0, -1.25, 2.95), (1.05, -.65, -1.35, 2.45))[n - 1])
        M = [q for q in M if q][:4]; return (), [('smoke' if i == 0 else f'smoke{i + 1}', q) for i, q in enumerate(M)]
    P.far = False; landmark(f'Landmarks/City_{n}', build, solid=True)

# ---------------------------------------------------------------- Dungeon: 13.7 wide, the mouth at y = -1
def dark_hill(size, seed, mouths, tris, m='RockCliff', extra=(), big=.13, green=(.36, 1200), shape=None, calm=False):
    """A hill of rock with tunnels that go into it. mouths: (x, z, width, height, turn), 3.4 m deep from y = -2.2."""
    u = 2.6; o = boulders(size, seed, .045, .015, 17, .66, .92, big, .06, .1, u); c = co(o); c[:, 1] += 3.1; put(o, c)
    if extra: o = join([o] + list(extra)); remesh(o, .11)
    # steep flat faces where whole plates broke away and a sloping top, then great steps, small breaks last
    c, n = co(o), nrm(o); c = c + n * (.3 * chips(c * .5 + seed, 71))[:, None]; q = np.random.RandomState(seed); mid = np.array([c[:, 0].mean(), c[:, 1].mean(), 1.5]); high = c[:, 2].max()
    for i in range(9): a = i * 2.4 + q.uniform(-.4, .4); z = q.uniform(-.02, .3); r = math.sqrt(1 - z * z); v = np.array([r * math.cos(a), r * math.sin(a), z]); c = plane(c - mid, v, np.max((c - mid) @ v) * q.uniform(.8, .95), .03) + mid
    v = np.array([q.uniform(-.25, .25), -.12, 1.]); v /= np.linalg.norm(v); c = plane(c, v, high * .86, .05); c[:, 2] *= high / c[:, 2].max(); put(o, c); remesh(o, .11); ledges(o, seed, 2.1, .5, (.14, .06, 1.), .35); remesh(o, .1)
    put(o, smoothed(o, 6)[0]); c, n = co(o), nrm(o); put(o, c + n * (.2 * chips(c * .55 + seed, 72, 60.) + .05 * chips(c * 1.3 + seed, 73, 60.) * smooth(fbm(c * .5 + seed, 2, 74), 0, .3))[:, None])
    if calm:  # few large planes: soften all, then break again along the soft directions
        c = smoothed(o, 30)[0]; n = smoothed(o, 90)[1]; put(o, c + n * (.62 * chips(c * .42 + seed, 75, 90.) + .1 * chips(c * 1.1 + seed, 76, 90.) * smooth(fbm(c * .4 + seed, 2, 77), 0, .3))[:, None])
    if shape: c = co(o); put(o, shape(c))
    grows = moss(seed, green[0], .55)
    def outside(c, n):
        k = grows(c, n)
        for x, z, w, h, t in mouths: k = np.where((np.abs(c[:, 0] - x) < w * .62) & (c[:, 2] > z - .3) & (c[:, 2] < z + h + .15) & (c[:, 1] < 1.9), 0, k)
        return k
    g = coat(o, outside, grass_material(), .07, D(green[1], 90), .1, rough=lambda c: fbm(c * 3.2, 4, 2), uv=1.); c = co(o); front = float(c[:, 1].min())
    for x, z, w, h, t in mouths:
        hole = poly_([(-w / 2, -.3), (w / 2, -.3), (w / 2, h - w / 2)] + [(w / 2 * math.cos(a), h - w / 2 + w / 2 * math.sin(a)) for a in np.linspace(.3, math.pi - .3, 7)] + [(-w / 2, h - w / 2)], 12); place(hole, (x, -4.2, z), (0, 0, t)); cut(o, hole); solid_('Coal', [(x - w * .6, 1.7, z - .1), (x + w * .6, 1.7, z - .1), (x + w * .6, 1.7, z + h + .1), (x - w * .6, 1.7, z + h + .1)], [(0, 1, 2, 3)])
    o = finish(o, m, D(int(tris * .7), 900), 34, 2.6)
    if P.kind == 'solid': hill_solid(o, mouths[0]); return []
    return [o, g]
def poly_(pts, thick):
    from Monuments import poly; return poly(pts, thick)
def torch(p, s=1.):
    """An iron basket with fire on a post. Gives the place of the flame."""
    with at(p, 0, s):
        rod((0, 0, 0), (0, 0, 1.35), .035, 'Iron', D(6, 3)); turned([(.05, 1.3), (.14, 1.38), (.17, 1.56), (.15, 1.56), (.1, 1.42), (0, 1.42)], D(9, 4), m='Iron'); turned([(.13, 1.52), (.07, 1.6), (0, 1.62)], D(7, 3), m='Ember')
        if not P.far: [rod((0, 0, .25), (.24 * math.cos(a), .24 * math.sin(a), 0), .022, 'Iron', 5) for a in (.5, 2.6, 4.7)]
        return where((0, 0, 1.62))
def dungeon(n):
    def build():
        S = 'StoneRough'; f = []
        if n == 1:  # heavy lintel on broad jambs, steps down into the dark
            o = dark_hill((13.4, 8.0, 8.6), 511, [(0, 0, 2.7, 3.1, 0)], 4800, 'RockGranite', calm=True)
            with at((0, -1.0, 0)):
                for s in (-1, 1): box((.95, 1.9, 1.5), (s * 1.85, 0, 0), m=S, top=.96, wear=.04); box((.86, 1.7, 1.55), (s * 1.83, 0, 1.5), m=S, top=.95, wear=.04); box((1.15, 2.1, .3), (s * 1.85, 0, 0), m=S, wear=.03); box((1.2, 2.6, 1.7), (s * 3.05, .5, 0), (0, 0, s * 14), 'StoneBlocksMossy', wear=.05); box((1.1, 2.4, .35), (s * 3.05, .5, 1.7), (0, 0, s * 14), S, wear=.04)
                box((5.2, 2.0, .85), (0, 0, 3.05), (0, 1.2, 0), S, floor=True, wear=.05); box((3.6, 1.7, .6), (0, .1, 3.9), (0, -1, 0), S, top=.9, wear=.05); P.far or [box((.36, .12, .36), (x, -1.03, 3.3), (0, 45, 0), 'StoneDark') for x in (-1.6, 0, 1.6)]; steps(3.0, 1.1, .36, 3, (0, -2.1, 0), S)
            f = [torch((-2.9, -2.6, 0), 1.15), torch((2.9, -2.6, 0), 1.15)]; rocks_([(-4.6, -1.7, 1.1), (4.4, -1.9, .9), (-3.9, -2.3, .5), (5.3, -1.2, .7), (3.7, -2.5, .35)], 'RockGranite')
        if n == 2:  # a round gate; its bronze doors stand open
            o = dark_hill((13.0, 7.6, 7.2), 527, [(0, 0, 3.0, 3.6, 0)], 5200, 'RockDark', calm=True, green=(.5, 1400), extra=[place(boulders((5.0, 4.5, 9.3), 528, .05, unit=2.2), (-3.4, 3.4, 0))])
            with at((0, -.95, 0)):
                arch(2.6, 3.4, 1.7, (0, 0, 0), 'StoneDark', .75, back=None); arch(3.9, 4.05, 1.3, (0, .2, 0), S, .4, back=None)
                for s in (-1, 1):
                    with at((s * 1.32, -.75, 0), s * 68 + (0 if s > 0 else 0)): box((1.25, .14, 2.9), (-s * .62, 0, 0), m='BronzeGreen'); P.far or [box((.14, .24, .14), (-s * (.25 + .38 * i), 0, z), (0, 45, 0), 'Bronze') for i in range(3) for z in (.5, 1.2, 1.9, 2.5)]; P.far or [box((1.2, .2, .08), (-s * .62, 0, z), m='Bronze') for z in (.1, .85, 1.6, 2.3)]
                    turned([(.42, 0), (.42, .25), (.3, .32), (.28, 1.5), (.4, 1.62), (.4, 1.78), (0, 1.78)], D(10, 5), (s * 3.05, -.9, 0), S); turned([(.12, 1.78), (.36, 2.05), (.32, 2.05), (.1, 1.9), (0, 1.9)], D(10, 5), (s * 3.05, -.9, 0), 'Bronze'); turned([(.3, 2.02), (.15, 2.14), (0, 2.18)], D(8, 4), (s * 3.05, -.9, 0), 'Ember'); f.append(where((s * 3.05, -.9, 2.15)))
                steps(4.6, 1.3, .3, 3, (0, -2.0, 0), S)
            rocks_([(-5.0, -1.4, 1.2), (4.9, -1.6, .8), (5.8, -.7, 1.1), (-4.2, -2.3, .45)], 'RockDark')
        if n == 3:  # the hill itself has a face: brow, eyes, and teeth of dripstone
            b = [place(boulders((8.6, 3.2, 2.2), 541, .05, unit=2.4), (0, .6, 5.0)), place(boulders((2.0, 2.2, 2.4), 542, .05, unit=1.4), (0, -.5, 3.55)), place(boulders((2.6, 2.6, 4.6), 543, .05, unit=1.8), (-3.6, .3, 0)), place(boulders((2.6, 2.6, 4.4), 544, .05, unit=1.8), (3.6, .3, 0))]
            o = dark_hill((13.4, 8.2, 8.8), 540, [(0, 0, 4.4, 3.3, 0), (-2.1, 4.0, 1.5, 1.35, 6), (2.1, 4.0, 1.5, 1.35, -6)], 6200, extra=b, big=.1, green=(.42, 1300))
            for i, x in enumerate((-1.75, -1.2, -.62, .1, .7, 1.2, 1.72)): l = (.95, 1.3, .6, .4, .55, 1.35, .9)[i]; rod((x, -.75 + rnd(-.2, .2), 3.35 - .25 * abs(x) * .7), (x + rnd(-.08, .08), -.8, 3.35 - .25 * abs(x) * .7 - l), .24, 'RockCliff', D(7, 4), .16, l * .8)
            for i, x in enumerate((-1.9, -1.4, 1.45, 1.95)): l = (.9, .5, .6, 1.0)[i]; rod((x, -1.1, -.1), (x * .97, -1.1, l), .24, 'RockCliff', D(7, 4), .15, l * .8)
            box((3.4, 2.2, .1), (0, -1.0, -.02), m='StoneRough', wear=.04); steps(2.6, .7, .2, 2, (0, -2.3, 0), S); f = [torch((-3.1, -2.4, 0), 1.2), torch((3.1, -2.4, 0), 1.2)]; rocks_([(-5.1, -1.6, 1.0), (5.2, -1.5, 1.2), (4.4, -2.4, .5), (-4.3, -2.5, .4)])
        if n == 4:  # a front hewn from the cliff: four columns under a gable
            o = dark_hill((13.6, 7.8, 9.0), 561, [(0, .55, 2.3, 2.9, 0)], 4600, 'RockSandstone', green=(.2, 900), big=.09, shape=lambda c: c + np.stack([0 * c[:, 0], np.maximum(0, .15 - c[:, 1]) * smooth(-np.abs(c[:, 0]), -4.2, -3.6) * smooth(-c[:, 2], -5.9, -5.4), 0 * c[:, 0]], 1))
            Q = 'StonePale'; steps(7.6, 1.2, .55, 4, (0, -2.4, 0), Q); box((7.6, 2.2, .55), (0, -.1, 0), m=Q, wear=.03)
            for i, x in enumerate((-2.9, -1.15, 1.15, 2.9)):
                broken_ = i == 3; h = 2.9 if not broken_ else 1.5; box((.72, .72, .2), (x, -.75, .55), m=Q); turned([(.33, .75), (.33, .85), (.28, .9), (.24, .55 + h)] + ([(.36, .75 + h), (0, .75 + h)] if not broken_ else [(0, .5 + h)]), D(12, 6), (x, -.75, 0), Q); box((.74, .74, .16), (x, -.75, .72 + h), m=Q) if not broken_ else None
            box((7.3, 1.1, .5), (0, -.6, 3.75), (0, .6, 0), Q, floor=True, wear=.03); box((7.5, 1.25, .16), (0, -.65, 4.25), (0, .6, 0), Q, floor=True); solid_(Q, [(-3.75, -1.15, 4.42), (3.75, -1.15, 4.42), (.3, -1.15, 5.75), (-.4, -1.15, 5.7), (-3.75, .4, 4.42), (3.75, .4, 4.42), (.3, .4, 5.75), (-.4, .4, 5.7)], [(0, 1, 2, 3), (1, 5, 6, 2), (3, 2, 6, 7), (4, 0, 3, 7)]); P.far or turned([(.52, 0), (.52, .1), (.4, .14), (.36, .05), (0, .05)], 20, (0, 0, 0), Q) if 0 else None
            P.far or [beam((-3.8, -1.2, 4.42), (-.35, -1.2, 5.82), .2, Q, .16), beam((3.8, -1.2, 4.42), (.3, -1.2, 5.86), .2, Q, .16), box((2.5, .3, .4), (0, .02, 3.35), m=Q), box((.35, .3, 2.8), (-1.15, .02, .55), m=Q), box((.35, .3, 2.8), (1.15, .02, .55), m=Q)]
            with at((4.0, -2.35, .28), 24, 1, (0, 90)): turned([(0, -.6), (.26, -.6), (.24, .6), (0, .6)], D(12, 6), m=Q)
            turned([(.3, 0), (.36, .2), (.3, .22), (0, .2)], D(10, 5), (2.3, -2.7, 0), Q); f = [torch((-1.55, -1.6, .55), .9), torch((1.55, -1.6, .55), .9)]; rocks_([(5.2, -1.6, 1.0), (-5.0, -1.5, 1.2), (-4.4, -2.4, .5), (3.4, -2.9, .35)], 'RockSandstone')
        L = [('fire' if i == 0 else f'fire{i + 1}', q) for i, q in enumerate(f)] + [('gate', (0, -1.0, 0))]; return o, L
    landmark(f'Landmarks/Dungeon_{n}', build, solid='auto')

# ---------------------------------------------------------------- StoneCircle
def menhir(p, size, turn, seed, m='RockGranite', tilt=(0, 0), tris=420, green=.3, carved=0):
    o = boulders(size, seed, .05, .02, 9, .74, .94, .06, .045, .12, max(size) / 2.2); g = coat(o, moss(seed, green, 1.4, .35), 'Moss', .02, D(150, 14), .03, rough=tuft); o = finish(o, m, D(tris, 46)); out_ = [o, g]
    if carved and not P.far: from Monuments import carve, spiral; out_ += carve(o, [spiral(0, size[2] * .62, .2 * size[0] / 1.0, 2.2, 36, seed), [(.06 * math.sin(i * .8), 0, size[2] * .42 - i * .06) for i in range(12)]], .02)
    return [place(x, p, (tilt[0], tilt[1], turn)) for x in out_ if x]
def circle(n):
    def build():
        o = []; marks = []; R = (3.3, 2.75)
        if n == 1:  # a ring of old stones around a flat one
            for i in range(9):
                a = i / 9 * math.tau + .35; h = (2.7, 2.1, 2.4, 1.6, 2.6, 2.2, 1.9, 2.5, 1.2)[i]; o += menhir((R[0] * math.cos(a), R[1] * math.sin(a), -.05), (rnd(.8, 1.15), rnd(.45, .6), h), math.degrees(a) + 90, 600 + i, tilt=(rnd(-7, 7), rnd(-5, 5)))
            o += menhir((0, 0, -.05), (1.7, 1.1, .62), 12, 612, green=.12, tris=500); o += menhir((1.9, -2.9, -.1), (1.9, .8, .5), 30, 613); marks = [('light', (0, 0, 1.0))]
        if n == 2:  # gates of three stones, one of them down
            for i in range(5):
                a = i / 5 * math.tau - math.pi / 2 + .63; t = math.degrees(a) + 90
                with_ = Matrix.Translation((R[0] * .92 * math.cos(a), R[1] * .9 * math.sin(a), 0)) @ Matrix.Rotation(math.radians(t), 4, 'Z'); q = []; down = i == 1
                q += menhir((-.86, 0, -.05), (.62, .55, 2.42), 0, 620 + i, 'RockCliff', (0, rnd(-2, 2)), 330); q += menhir((.86, 0, -.05), (.62, .55, 2.42 if not down else 1.2), 0, 630 + i, 'RockCliff', (0, rnd(-2, 2)), 330)
                q += menhir((0, 0, 2.35), (2.5, .62, .52), 0, 640 + i, 'RockCliff', (0, rnd(-1, 1)), 330, .5) if not down else menhir((.35, -.75, .05), (2.1, .6, .5), 24, 640 + i, 'RockCliff', (0, 9), 330)
                for x in q: x.data.transform(with_)
                o += q
            o += menhir((0, 0, -.05), (1.0, .9, .8), 40, 650, 'RockCliff', green=.2); marks = [('light', (0, 0, 1.1))]
        if n == 3:  # one great stone among small ones; carved lines shine
            o += menhir((0, .3, -.05), (1.35, .8, 2.85), 0, 660, 'RockDark', (0, 3), 700, .25, 1)
            for i in range(11): a = i / 11 * math.tau + .28; h = .75 + .55 * abs(math.sin(i * 1.9)); o += menhir((R[0] * math.cos(a), R[1] * math.sin(a), -.05), (rnd(.55, .8), rnd(.4, .55), h), math.degrees(a) + 90, 661 + i % 6, 'RockDark', (rnd(-8, 8), rnd(-8, 8)), 220, .45)
            turned([(1.72, .015), (1.8, .03), (1.88, .015)], D(48, 14), m='Glow@glow'); P.far or [beam((1.9 * math.cos(a), 1.9 * math.sin(a) * 1, .012), (2.5 * math.cos(a), 2.5 * math.sin(a), .012), .05, 'Glow@glow', .03) for a in np.linspace(0, math.tau, 9)[:-1]]; box((3.0, .5, .0), (0, 0, -.05), m='StoneRough') if 0 else None; marks = [('light', (0, -.4, 1.7))]
        if n == 4:  # dressed pillars on a round floor, half of them fallen
            turned([(3.05, 0), (3.05, .16), (2.7, .17), (2.7, .3), (0, .3)], D(26, 10), m='Flagstones', soft=False); hs = (2.5, 2.5, 1.1, 2.5, .6, 2.5, 1.7, 2.5)
            for i in range(8):
                a = i / 8 * math.tau + .39; x, y = 2.35 * math.cos(a), 2.35 * math.sin(a); h = hs[i]; box((.66, .66, .2), (x, y, .3), (0, 0, math.degrees(a)), 'StoneRough'); turned([(.25, .5), (.21, .3 + h * .9)] + ([(.33, .3 + h), (0, .3 + h)] if h == 2.5 else [(0, .42 + h * .9)]), D(10, 5), (x, y, 0), 'StoneRough')
                if h == 2.5 and hs[(i + 1) % 8] != 0 and i in (7, 0): pass
            for i in (0, 7): a, b = [(j / 8 * math.tau + .39) for j in (i, i + 1)]; beam((2.35 * math.cos(a), 2.35 * math.sin(a), 2.95), (2.35 * math.cos(b), 2.35 * math.sin(b), 2.95), .5, 'StoneRough', .34)
            for x, y, t, l in ((-3.0, -1.6, 20, 1.3), (.8, -2.95, 100, 1.1), (-.9, 1.0, 60, .9)):
                with at((x, y, .2 if x != -.9 else .52), t, 1, (0, 90)): turned([(0, -l / 2), (.22, -l / 2), (.22, l / 2), (0, l / 2)], D(10, 5), m='StoneRough')
            turned([(.62, .3), (.62, .42), (.46, .5), (.44, .95), (.66, 1.1), (.66, 1.22), (.5, 1.22), (.42, 1.08), (0, 1.05)], D(16, 7), m='StonePale'); turned([(.45, 1.12), (0, 1.13)], D(12, 6), m='Water'); rocks([(3.0, -1.9, .5), (-2.6, 2.4, .4), (2.9, 1.9, .35), (-1.8, -2.9, .3)], 'StoneRough'); marks = [('light', (0, 0, 1.6))]
        if not P.far: grass_material(); o += [grass((R[0] * math.cos(a) * r, R[1] * math.sin(a) * r, 0), 7, .3, .15) for a, r in ((.2, 1.1), (.9, .85), (1.7, 1.12), (2.4, .9), (3.1, 1.1), (3.9, .9), (4.5, 1.1), (5.2, .86), (5.9, 1.1))]
        return o, marks + [('door', (0, -4.4, 0))]
    landmark(f'Landmarks/StoneCircle_{n}', build, solid='auto')

# ---------------------------------------------------------------- Camp
def tent(p, w, l, h, turn, m='Canvas', open_=True, sag=.05):
    """A ridge tent, open to -y: high enough to stand in, or shut and plainly too low."""
    with at(p, turn), touch(False):
        W_ = w / 2; P.hit([(W_ - .08, -l / 2, 0), (W_, -l / 2, 0), (W_, l / 2, 0), (W_ - .08, l / 2, 0)], [(-.02, -l / 2, h), (.04, -l / 2, h), (.04, l / 2, h), (-.02, l / 2, h)]); P.hit([(-W_, -l / 2, 0), (-W_ + .08, -l / 2, 0), (-W_ + .08, l / 2, 0), (-W_, l / 2, 0)], [(-.04, -l / 2, h), (.02, -l / 2, h), (.02, l / 2, h), (-.04, l / 2, h)])
        for y in (l / 2 - .1,) if open_ else (l / 2 - .1, -l / 2 + .04): P.hit([(-W_, y, 0), (W_, y, 0), (W_, y + .06, 0), (-W_, y + .06, 0)], [(-.03, y, h), (.03, y, h), (.03, y + .06, h), (-.03, y + .06, h)])
        nx, ny = D(5, 1), D(6, 2)
        for s in (-1, 1):
            V = []; F = []; U = []; L = math.hypot(w / 2, h)
            for back in (0, 1):
                for j in range(ny + 1):
                    for i in range(nx + 1): t = i / nx; y = -l / 2 + l * j / ny; q = sag * math.sin(math.pi * t) * (1 + .3 * math.sin(j * 2.6)) ; r = -.06 * math.sin(math.pi * j / ny); V.append((s * (w / 2 * (1 - t) - q * .75 - back * .02), y, h * t - q * .55 + r * t + .02))
            b = (nx + 1) * (ny + 1); I = lambda i, j, k: k * b + j * (nx + 1) + i
            for j in range(ny):
                for i in range(nx):
                    f = [I(i, j, 0), I(i, j + 1, 0), I(i + 1, j + 1, 0), I(i + 1, j, 0)]; u = [(l * j / ny, L * i / nx), (l * (j + 1) / ny, L * i / nx), (l * (j + 1) / ny, L * (i + 1) / nx), (l * j / ny, L * (i + 1) / nx)]
                    F += [f if s > 0 else f[::-1], [q + b for q in (f[::-1] if s > 0 else f)]]; U += (u if s > 0 else u[::-1]) + (u[::-1] if s > 0 else u)
            P.add(m, V, F, U, True)
        solid_(m, [(-w / 2 + .08, l / 2 - .06, 0), (w / 2 - .08, l / 2 - .06, 0), (0, l / 2 - .06, h - .03)], [(1, 0, 2), (0, 1, 2)])
        if open_:
            [solid_(m, [(s * (w / 2 - .02), -l / 2 + .02, 0), (s * (w / 2 + .16), -l / 2 - .62, .02), (s * .06, -l / 2 - .02, h - .1)], [(0, 1, 2), (1, 0, 2)]) for s in (-1, 1)]; [rod((s * (w / 2 + .02), -l / 2 - .04, -.05), (-s * .14, -l / 2 - .04 * (2 + s), h + .24), .04, 'WoodOld', D(6, 3)) for s in (-1, 1)]
            with layer(0): box((w * .8, l * .9, .03), (0, .05, 0), m='LinenDirty' if m == 'Canvas' else 'Canvas', wear=.0)
        else: solid_(m, [(-w / 2 + .05, -l / 2 + .05, 0), (w / 2 - .05, -l / 2 + .05, 0), (0, -l / 2 + .05, h - .03)], [(0, 1, 2), (1, 0, 2)]); rod((0, -l / 2 - .02, 0), (0, -l / 2 - .02, h + .2), .035, 'WoodOld', D(6, 3))
        rod((0, l / 2 - .02, 0), (0, l / 2 - .02, h + .22), .04, 'WoodOld', D(6, 3))
        rod((0, -l / 2 - .2, h), (0, l / 2 + .15, h), .035, 'WoodOld', D(6, 3))
        if not P.far:
            for y in (-l / 2, 0, l / 2):
                for s in (-1, 1): rod((s * (w / 2 - .12), y, .3), (s * (w / 2 + .5), y, .02), .012, 'Rope', 4); rod((s * (w / 2 + .5), y, -.02), (s * (w / 2 + .56), y, .16), .022, 'WoodOld', 5)
def round_tent(p, r, wall, h, m='Wool@light', band='Cloth@accent', turn=0., stripes=None, poles=True, door_=1.05):
    """A round tent with an opening to -y as high as its wall. door_ = 0: shut, for a store that is too low for people."""
    with at(p, turn), touch(False):
        g = math.degrees(door_ / 2 / r) if not P.far else 0; n = D(20, 8); a0, sp = math.radians(-90 + g), math.radians(360 - 2 * g); W = [(r, 0), (r * 1.01, wall * .5), (r * .99, wall)]; turned(W, n, m=m, a0=a0, span=sp, soft=True); top = [(r * 1.1, wall - .06), (r * .6, wall + (h - wall) * .46), (r * .24, wall + (h - wall) * .84), (.02, h)]; turned([(r * 1.09, wall - .1)] + top, n, m=stripes or m)
        if not P.far and door_: turned([(q - .03, z) for q, z in W][::-1], n, m='Linen', a0=a0, span=sp, soft=True); turned([(q - .02, z - .04) for q, z in top][::-1], n, m='Linen')
        if stripes and not P.far:
            for i in range(0, n, 2): turned([(q + .012, z + .012) for q, z in top], 1, m=band, a0=i / n * math.tau, span=math.tau / n, soft=False)
        if not P.far:
            turned([(r * 1.02, wall * .52), (r * 1.02, wall * .66)], n, m=band, a0=a0, span=sp)
            for i in range(n if stripes else 0): a = (i + .5) / n * math.tau; q = r * 1.105; t = math.tau / n / 2 * .95; V = [(q * math.cos(a - t), q * math.sin(a - t), wall - .06), (q * math.cos(a + t), q * math.sin(a + t), wall - .06), (q * math.cos(a), q * math.sin(a), wall - .34)]; abs(math.sin(a) + 1) > .06 and solid_(band, V, [(0, 1, 2), (1, 0, 2)])
        if door_:
            with at((0, -r, 0)):
                if P.far: box((door_, .1, wall * .96), m='Coal')
                else: [box((.09, .14, wall), (s * (door_ / 2 + .03), .04, 0), m='WoodDark') for s in (-1, 1)]; box((door_ + .24, .14, .08), (0, .04, wall - .07), m='WoodDark', floor=True); [box((.3, .1, wall * .93), (s * (door_ / 2 + .2), -.06, 0), (0, 0, s * 14), m, top=.6) for s in (-1, 1)]
            for i in range(9): a, b = [-90 + g + (360 - 2 * g) * q / 9 for q in (i, i + 1)]; P.hit([pol(r - .04, a), pol(r + .04, a), pol(r + .04, b), pol(r - .04, b)], [pol(r - .04, a, wall), pol(r + .04, a, wall), pol(r + .04, b, wall), pol(r - .04, b, wall)])
            with layer(0): turned([(r * .97, 0), (r * .97, .025), (0, .025)], 16, m='LinenDirty', soft=False)
        else: P.hit(arc_(r, 0, 300, 60), [(x, y, wall + (h - wall) * .5) for x, y, _ in arc_(r, 0, 300, 60)])
        if not stripes and not P.far: turned([(r * .24, wall + (h - wall) * .86), (r * .26, h + .02), (r * .16, h + .06), (0, h)], 12, m='WoodOak')
def bed_(p, turn):
    """What lies in a ridge tent."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn)); return [(k, (p[0] + x * c - y * s, p[1] + x * s + y * c, .03), turn + t) for k, x, y, t in (('put_Bedroll', -.75, .18, 0), ('put_Bedroll', .75, .18, 0), ('put_Basket', 0, .85, 0), ('put_Lantern', .5, -.95, 0))]
def camp(n):
    def build():
        E = []; M = []; ends = [(-6.1, 3.3), (-6.1, -3.2), (-2.1, -3.3)]
        if n == 1:  # palisade, ridge tents, a lookout
            stakes([(-2.0, -3.3), (-6.0, -3.2), (-6.1, 3.3), (0, 3.4), (6.1, 3.3), (6.0, -3.2), (2.0, -3.3)], 2.05, .115, step=D(.25, .62)); tent((-4.0, 1.0, 0), 3.1, 3.2, 3.05, 12); tent((-.6, 1.55, 0), 3.1, 3.0, 3.05, -4); tent((-4.4, -2.05, 0), 1.4, 1.9, .95, 80, 'LinenDirty', False); E = bed_((-4.0, 1.0), 12) + bed_((-.6, 1.55), -4) + [('ladder1_a', (4.3, .1, 0), 180), ('ladder1_b', (4.3, 1.25, 2.55), 180)]; f = fire((.6, -1.3, 0))
            for s in (-1, 1): rod((s * 2.0, -3.3, 0), (s * 2.0, -3.3, 3.0), .15, 'WoodDark', D(7, 4)); 
            beam((-2.3, -3.3, 2.75), (2.3, -3.3, 2.75), .2); 
            with at((4.3, 1.6, 0)):
                for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1)): rod((x * 1.02, y * 1.02, 0), (x * .85, y * .85, 4.75), .1, 'WoodDark', D(6, 3))
                box((2.0, 2.0, .1), (0, 0, 2.45), m='Planks', floor=True); [beam((a * .92, b * .92, z), (c * .92, d * .92, z), .09, 'WoodOld') for z in (3.05, 3.5) for a, b, c, d in ((-1, -1, -.36, -1), (.36, -1, 1, -1), (1, -1, 1, 1), (1, 1, -1, 1), (-1, 1, -1, -1))]; P.far or [beam((-.92, -.92, .4), (.8, -.8, 2.3), .08), beam((.92, .92, .4), (-.8, .8, 2.3), .08), beam((.92, -.92, .4), (.8, .8, 2.3), .08)]; slab_roof(2.0, 2.0, .85, (0, 0, 4.72), 'RoofThatch', .25, .2, .12, ends=.3); P.far or [rod((q, -1.35, 0), (q, -1.02, 3.5), .045, 'WoodOld', 6) for q in (-.25, .25)] + [rod((-.25, -1.35 + .33 * z / 3.5, z), (.25, -1.35 + .33 * z / 3.5, z), .03, 'WoodOld', 5) for z in np.arange(.3, 3.3, .3)]
            [barrel(q) for q in ((2.4, 2.4, 0), (2.95, 2.75, 0))]; crate((2.0, -2.2, 0), .7, 20); crate((2.75, -2.3, 0), .55, -10); crate((2.15, -2.15, .7), .45, 40); [rod((.6 + 1.25 * math.cos(a) - .5 * math.sin(a), -1.3 + 1.25 * math.sin(a) + .5 * math.cos(a), .16), (.6 + 1.25 * math.cos(a) + .5 * math.sin(a), -1.3 + 1.25 * math.sin(a) - .5 * math.cos(a), .16), .16, 'BarkOak', D(8, 4)) for a in (2.6, .3, 4.0)]
        if n == 2:  # round felt tents behind a woven fence
            pts = [(6.1 * math.cos(a), 3.3 * math.sin(a)) for a in np.linspace(-math.pi / 2 + .36, 1.5 * math.pi - .36, 21 if not P.far else 11)]
            for a, b in zip(pts[:-1], pts[1:]): l = math.dist(a, b); w = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])); box((l * 1.02, .1, 1.15), ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0), (0, 0, w), 'Wicker', wear=.03); rod((*a, -.1), (*a, 1.4), .05, 'WoodOld', D(6, 3))
            round_tent((-3.12, .3, 0), 1.95, 2.2, 3.3, 'Wool@light', 'Cloth@accent', 38); round_tent((3.08, .5, 0), 1.8, 2.2, 3.2, 'Wool@light', 'Cloth@accent', -42); round_tent((.0, 2.1, 0), .95, .75, 1.35, 'LinenDirty', 'Cloth@main', 0, door_=0); C = (-3.12, .3); K = (3.08, .5); E = [along_wall('Bedroll', 58, .03, 1.95, .48, .98, C), along_wall('Bedroll', 198, .03, 1.95, .48, .98, C), by_wall('Chest', 128, .03, 1.95, C), ('put_Rug', (*C, .03), 38), along_wall('Bedroll', -22, .03, 1.8, .48, .98, K), along_wall('Bedroll', 118, .03, 1.8, .48, .98, K), ('in_light', (*C, 2.3)), ('in_light', (*K, 2.3))]; f = fire((0, -1.2, 0), 1.1)
            P.far or [rod((s * .75, -1.2, 0), (s * .1, -1.2, 1.5), .03, 'WoodOld', 5) for s in (-1, 1)] + [rod((0, -1.9, 0), (0, -1.25, 1.5), .03, 'WoodOld', 5), rod((0, -1.2, 1.4), (0, -1.2, .95), .012, 'Iron', 4), turned([(0, .55), (.15, .58), (.21, .7), (.2, .85), (.23, .9), (.18, .9), (.16, .7), (0, .66)], 12, (0, -1.2, 0), 'Iron')]
            for x, y in ((-4.9, -1.9), (4.6, -1.5)): [rod((x + q, y, 0), (x + q, y, 1.5), .04, 'WoodOld', D(6, 3)) for q in (-.7, .7)]; rod((x - .8, y, 1.45), (x + .8, y, 1.45), .035, 'WoodOld', D(6, 3)); box((1.1, .05, .95), (x, y, .5), m='FurBrown', floor=True, wear=.05)
            [barrel(q) for q in ((1.7, 2.5, 0), (-1.5, 2.2, 0))]; crate((-1.6, -2.4, 0), .5, 15); [turned([(.3, 0), (.33, .15), (.2, .32), (0, .36)], D(9, 5), (x, y, 0), 'Linen') for x, y in ((1.9, -2.2), (2.4, -2.0), (2.1, -1.7))]
        if n == 3:  # a great striped pavilion, a covered cart, sharpened poles set outwards
            round_tent((-2.4, .35, 0), 2.35, 2.35, 4.4, 'Canvas', 'Cloth@main', 24, 'Canvas', door_=1.3); banner((-2.4, .35, 4.5), 1.1); rod((-2.4, .35, 0), (-2.4, .35, 5.1), .05, 'WoodDark', D(6, 3)); tent((-4.75, -1.75, 0), 1.4, 2.0, .95, 78, open_=False); tent((1.75, 1.3, 0), 3.1, 2.8, 3.05, 0); C = (-2.4, .35); E = bed_((1.75, 1.3), 0) + [('put_Rug', (-2.4, .35, .03), 24), by_wall('Table', 114, .03, 2.35, C), ('put_Stool', (C[0] + .72 * math.cos(math.radians(114)), C[1] + .72 * math.sin(math.radians(114)), .03), 204), by_wall('Chest', 174, .03, 2.35, C), by_wall('Brazier', 218, .03, 2.35, C), along_wall('Bedroll', 18, .03, 2.35, .48, .98, C), ('in_light', (-2.4, 0, 2.9))]; f = fire((1.0, -1.4, 0))
            for (x0, y0, x1, y1, k) in ((-6.0, 2.9, -6.2, -2.2, 9), (-5.4, -3.2, -2.3, -3.4, 6), (2.3, -3.4, 5.4, -3.2, 6), (6.2, -2.2, 6.0, 2.9, 9), (5.2, 3.4, -5.2, 3.4, 17)):
                dx, dy = x1 - x0, y1 - y0; l = math.hypot(dx, dy); nx_, ny_ = dy / l, -dx / l; s = 1 if nx_ * (x0 + x1) + ny_ * (y0 + y1) > 0 else -1
                P.hit([(x0 - nx_ * s * .4, y0 - ny_ * s * .4, 0), (x1 - nx_ * s * .4, y1 - ny_ * s * .4, 0), (x1 + nx_ * s * .3, y1 + ny_ * s * .3, 0), (x0 + nx_ * s * .3, y0 + ny_ * s * .3, 0)][::1 if s < 0 else -1], [(x0, y0, 1.0), (x1, y1, 1.0), (x1 + nx_ * s * .3, y1 + ny_ * s * .3, 1.0), (x0 + nx_ * s * .3, y0 + ny_ * s * .3, 1.0)][::1 if s < 0 else -1])
                for i in range(D(k, k // 3 + 1)): t = (i + .5) / D(k, k // 3 + 1); x, y = x0 + dx * t, y0 + dy * t; q = .55 if not P.far else .55; rod((x - nx_ * s * .7, y - ny_ * s * .7, -.05), (x + nx_ * s * .45, y + ny_ * s * .45, 1.25 + rnd(-.1, .1)), D(.07, .13), 'WoodOld', D(6, 3), D(.06, .1), .22)
                rod((x0, y0, .62), (x1, y1, .62), .08, 'WoodDark', D(6, 3))
            with at((4.65, .2, 0), 100):
                box((2.4, 1.2, .5), (0, 0, .62), m='Planks', floor=True); turned_ = [(-.62 * math.cos(a), .95 + 1.0 * math.sin(a)) for a in np.linspace(0, math.pi, D(9, 5))]; V = [(x, y, z) for x in (-1.2, -.4, .4, 1.2) for y, z in turned_]; k = len(turned_); F = [(i * k + j, i * k + j + 1, (i + 1) * k + j + 1, (i + 1) * k + j) for i in range(3) for j in range(k - 1)]; solid_('Canvas', V, F + [f_[::-1] for f_ in F], soft=True); solid_('Coal', [(-1.1, y, z) for y, z in turned_], [tuple(range(k))[::-1]]); solid_('Canvas', [(1.18, y, z) for y, z in turned_], [tuple(range(k))])
                for x in (-.75, .75):
                    for s in (-1, 1):
                        with at((x, s * .78, .5), 0, 1, (90, 0)): turned([(.42, -.05), (.5, -.05), (.5, .05), (.42, .05), (.42, -.05)], D(16, 7), m='WoodDark'); turned([(0, -.1), (.1, -.1), (.1, .1), (0, .1)], D(8, 4), m='WoodDark'); [beam((.44 * math.cos(a), .44 * math.sin(a), 0), (-.44 * math.cos(a), -.44 * math.sin(a), 0), .05, 'WoodOak') for a in np.linspace(0, math.pi, D(5, 3))[:-1]]
                beam((-1.2, .3, .6), (-2.3, .1, .25), .08, 'WoodOak'); beam((-1.2, -.3, .6), (-2.3, -.1, .25), .08, 'WoodOak')
            [barrel(q) for q in ((3.2, -1.5, 0), (3.6, -2.0, 0))]; crate((-4.95, 2.2, 0), .6, 12); crate((-5.1, 1.4, 0), .5, 5); [rod((x, -2.6, .16), (x + 1.1, -2.5, .16), .16, 'BarkOak', D(8, 4)) for x in (.4,)]
        return (), [('fire', f), ('door', (0, -3.9, 0))] + E
    landmark(f'Landmarks/Camp_{n}', build, rooms=True, solid='auto')

# ---------------------------------------------------------------- Bridge: the top of the deck is at .12
def bridge(n):
    def build():
        P.detail = 2
        if n == 1:
            k = D(46, 1); [box((4.0 + rnd(-.1, .08), 13 / k * (.93 if k > 1 else 1), .1), (rnd(-.03, .03), -6.5 + 13 * (i + .5) / k, .02 - (0 if k == 1 else rnd(0, .008))), (0, 0, rnd(-.4, .4) if k > 1 else 0), pick('WoodOak', 'WoodOld', 'WoodOak') if k > 1 else 'WoodOak', 'x', floor=True) for i in range(k)]; [box((.26, 13, .3), (x, 0, -.28), m='WoodDark', along='y', floor=True) for x in D((-1.7, -.6, .6, 1.7), (-1.7, 1.7))]
            for y in D((-6.2, -3.1, 0, 3.1, 6.2), (-6.2, 0, 6.2)):
                for s in (-1, 1): rod((s * 1.95, y, -2.0), (s * 1.95, y, 1.25), .13, 'WoodDark', D(8, 4)); turned([(.15, 1.23), (.15, 1.28), (0, 1.36)], D(8, 4), (s * 1.95, y, 0), 'WoodEnd')
                beam((-2.2, y, -.42), (2.2, y, -.42), .24, 'WoodDark'); P.far or (beam((-1.95, y, -1.7), (1.95, y, -.5), .13, 'WoodOld'), beam((1.95, y, -1.7), (-1.95, y, -.5), .13, 'WoodOld'))
            for s in (-1, 1):
                for z, w in ((.98, .13), (.56, .1)): beam((s * 1.95, -6.5, z), (s * 1.95, 6.5, z), w, 'WoodOak')
                if not P.far:
                    for y in (-6.2, -3.1, 0, 3.1): beam((s * 1.99, y + .1, .2), (s * 1.99, y + 3.0, .95), .08, 'WoodOld', .06); beam((s * 1.95, y + .9, -.3), (s * 1.95, y + .05, -1.4), .13, 'WoodDark'); beam((s * 1.95, y + 2.2, -.3), (s * 1.95, y + 3.05, -1.4), .13, 'WoodDark')
                    for y in (-6.2, 0, 6.2): [turned([(.14, z - .025), (.155, z - .025), (.155, z + .025), (.14, z + .025)], 8, (s * 1.95, y, 0), 'Rope') for z in (.93, .98, 1.03)]
        if n == 2:  # two stone arches
            box((3.5, 13, .06), (0, 0, .06), m='Flagstones', along='y'); H = 2.1; m = 'StoneBlocks'; k = D(9, 5); prof = []
            for c in (-3.15, 3.15): prof += [(c - 2.55 * math.cos(math.pi * i / k), -H + 1.75 * math.sin(math.pi * i / k)) for i in range(k + 1)]
            for s in (-1, 1):
                x = s * 1.95; V = [(x, y, z) for y, z in prof] + [(x, y, .1) for y, z in prof] + [(x, -6.5, -H), (x, -6.5, .1), (x, 6.5, -H), (x, 6.5, .1)]; N = len(prof); F = [(i, i + 1, N + i + 1, N + i) for i in range(N - 1)] + [(2 * N, 0, N, 2 * N + 1), (N - 1, 2 * N + 2, 2 * N + 3, 2 * N - 1)]; solid_(m, V, F if s > 0 else [f[::-1] for f in F])
                if not P.far:
                    for c in (-3.15, 3.15):
                        for i in range(11): a = math.pi * (i + .5) / 11; f = lambda r, q=1: (s * 1.95, c - (2.55 + r) * math.cos(a), -H + (1.75 + r) * math.sin(a)); beam(f(-.02), f(.36), .3, 'StoneRough', .6)
                box((.34, 13, .72), (s * 1.88, 0, .1), m=m); [box((.42, .86, .12), (s * 1.88, -6.05 + i * 12.1 / 13, .82), (0, 0, rnd(-.6, .6)), 'StoneRough', wear=.012) for i in range(14)] if not P.far else box((.42, 13, .14), (s * 1.88, 0, .82), m='StoneRough'); [box((.62, .62, 1.05), (s * 1.9, y, .06), m='StoneRough', top=.95) for y in (-6.2, 0, 6.2)]; P.far or [turned([(.2, 1.1), (.26, 1.24), (.2, 1.42), (0, 1.48)], 10, (s * 1.9, y, 0), 'StoneRough') for y in (-6.2, 6.2)]
                solid_('StoneRough', [(s * 1.9, -.55, -H), (s * 1.9, .55, -H), (s * 2.75, 0, -H), (s * 1.9, -.45, -.65), (s * 1.9, .45, -.65), (s * 2.35, 0, -.9)], [(0, 2, 5, 3), (2, 1, 4, 5), (3, 5, 4)] if s > 0 else [(2, 0, 3, 5), (1, 2, 5, 4), (5, 3, 4)])
            for c in (-3.15, 3.15): V = [(x, y, z) for x in (-1.95, 1.95) for y, z in [(c - 2.55 * math.cos(math.pi * i / k), -H + 1.75 * math.sin(math.pi * i / k)) for i in range(k + 1)]]; solid_(m, V, [(i + 1, k + 2 + i, k + 1 + i, i) for i in range(k)], along='x', soft=True)
            for s in (-1, 1): e = [(-1.95, s * 6.5, -H), (1.95, s * 6.5, -H), (1.95, s * 6.5, .1), (-1.95, s * 6.5, .1)]; solid_(m, e[::-s], [(0, 1, 2, 3)])  # the ends and the feet are closed
            for a, b in ((-6.5, -5.7), (-.6, .6), (5.7, 6.5)): solid_(m, [(-1.95, a, -H), (-1.95, b, -H), (1.95, b, -H), (1.95, a, -H)], [(0, 1, 2, 3)])
        if n == 3:  # rope and planks between posts; the deck itself is stiff
            k = D(38, 1); [box((3.5 + rnd(-.16, .12), 13 / k * (.88 if k > 1 else 1), .07), (rnd(-.05, .05), -6.5 + 13 * (i + .5) / k, .05 - (0 if k == 1 else rnd(0, .01))), (0, 0, rnd(-1, 1) if k > 1 else 0), pick('WoodOld', 'WoodPale', 'WoodOld') if k > 1 else 'WoodOld', 'x', floor=True) for i in range(k)]; [rod((x, -6.5, -.03), (x, 6.5, -.03), .07, 'Rope', D(7, 3)) for x in D((-1.5, -.5, .5, 1.5), (-1.5, 1.5))]
            for y, q in ((-6.25, -1), (6.25, 1)):
                for s in (-1, 1): rod((s * 1.95, y, -.9), (s * 1.95, y, 2.75), .16, 'BarkOak', D(9, 4)); turned([(.17, 2.73), (0, 2.77)], D(9, 4), (s * 1.95, y, 0), 'WoodEnd'); P.far or [turned([(.16, z - .03), (.195, z), (.16, z + .03)], 9, (s * 1.95, y, 0), 'Rope') for z in (1.6, 1.66, 1.72, .5, .56)]
                beam((-2.3, y, 2.5), (2.3, y, 2.5), .15, 'BarkOak'); box((3.9, .45, .16), (0, y, -.1), m='WoodDark', along='x', floor=True)
            for s in (-1, 1):
                f = lambda y: 1.62 - .72 * (1 - (y / 6.25) ** 2); g = lambda y: s * (1.95 - .05 * (1 - (y / 6.25) ** 2)); Y = np.linspace(-6.25, 6.25, D(15, 5)); [rod((g(a), a, f(a)), (g(b), b, f(b)), .045, 'Rope', D(6, 3)) for a, b in zip(Y[:-1], Y[1:])]; P.far or [rod((g(a), a, f(a) * .5 + .05), (g(b), b, f(b) * .5 + .05), .022, 'Rope', 5) for a, b in zip(Y[:-1], Y[1:])]
                for i, y in enumerate(np.linspace(-5.8, 5.8, D(18, 6))): rod((s * 1.62, y, .06), (g(y), y, f(y)), .02, 'Rope', D(5, 3)); 
        P.hit([(-1.95, -6.5, -.3), (1.95, -6.5, -.3), (1.95, 6.5, -.3), (-1.95, 6.5, -.3)], [(-1.95, -6.5, .12), (1.95, -6.5, .12), (1.95, 6.5, .12), (-1.95, 6.5, .12)])
        for s in (-1, 1): a, b = sorted((s * 1.74, s * 2.06)); P.hit([(a, -6.5, -.3), (b, -6.5, -.3), (b, 6.5, -.3), (a, 6.5, -.3)], [(a, -6.5, 1.1), (b, -6.5, 1.1), (b, 6.5, 1.1), (a, 6.5, 1.1)])
        if n == 2:
            for y in (-6.1, 0, 6.1): P.hit([(x, y + q, -2.1) for x, q in ((-1.95, -.5), (1.95, -.5), (1.95, .5), (-1.95, .5))], [(x, y + q, -.3) for x, q in ((-1.95, -.5), (1.95, -.5), (1.95, .5), (-1.95, .5))])
        return (), [('door', (0, -7.3, 0))]
    landmark(f'Landmarks/Bridge_{n}', build, solid=True, ground=False)

# ---------------------------------------------------------------- Ruin
def ruin(n):
    def build():
        o = []; M = []; m = 'StoneBlocksMossy'
        def heap(x, y, r, h, k): 
            q = ball((r, r * .85, h), (x, y, -.02), sub=5); c = co(q); put(q, c + nrm(q) * (.3 * h * chips(c * 1.7, 5) + .2 * h * fbm(c * 1.1, 3, 3))[:, None]); o.append(finish(q, 'StoneRubble', D(260, 30))); rocks([(x + r * rnd(.2, 1.1) * math.cos(a), y + r * rnd(.2, 1.0) * math.sin(a), rnd(.25, .6)) for a in np.linspace(0, 6.1, D(k, 3))], 'StoneRough')
        if n == 1:  # a round tower of which half came down; a stair still leads to half a floor
            f = D(1, 2); cu, cz = .57 * f, .34 * f; nx = 30 // f; nz = 18 // f; r = 2.8; idx = lambda i: (i * f * 26 / 30 + 7) % 26; top = lambda i: (np.interp(idx(i), [0, 3, 8, 12, 16, 20, 23, 26], [17.5, 18, 15, 8, 3.2, 4.5, 12, 17.5]) + 1.2 * noise(np.array([[i * .9 * f, 2, 0]]), 3)[0]) / f; door_ = lambda i, k: i * f in (22, 23) and k * f < 7; hole = lambda i, k: (i * f in (1, 11, 27) and 11 <= k * f < 14)
            with at((-.8, .6, 0)):
                cells(nx, nz, lambda i, k: k < top(i) and not door_(i, k) and not hole(i, k), lambda i, k, s: ((r * (1.07 - .004 * k * f) - s * .55) * math.cos(i / nx * math.tau), (r * (1.07 - .004 * k * f) - s * .55) * math.sin(i / nx * math.tau), k * cz - (.1 if k == 0 else 0)), m, cu, cz)
                with at((0, 0, 0), 6): box((1.75, .5, .3), (0, -2.78, 2.26), m='StoneRough', floor=True, wear=.02)
                helix(38, 180, 0, 3.1, 1.36, 2.42, 'out', 'StoneRough', thick=.3, posts='WoodOld', rail=2)
                with touch(False):
                    [beam((-math.sqrt(5.4 - y * y), y, 2.93), (math.sqrt(5.4 - y * y) - q, y, 2.93), .16, 'WoodOld') for y, q in D(((-.35, 0), (-1.1, 0), (-1.8, 0), (.5, 2.9)), ((-.35, 0),))]; k = D(18, 3)
                    for i in range(k): x = -2.32 + 4.64 * (i + .5) / k; y = -math.sqrt(max(.1, 5.5 - x * x)); e = (rnd(-.35, .12) if x > -1.3 else .02) if k > 3 else 0; box((4.64 / k - .015, e - y, .06), (x, (e + y) / 2, 3.04), (0, 0, rnd(-.6, .6)), 'Planks', along='y', floor=True)
                    P.far or guard([pol(2.28, a) for a in (182, 200, 218)], 'out', 3.1, 'WoodOld'); P.far or guard([(-1.32, -.06), (-.5, -.12), (.5, -.1), (1.4, -.12), (2.3, -.06)], 'out', 3.1, 'WoodOld')
                for i in range(6): P.hit([pol(.01, 180 + 30 * i, 2.98), pol(2.4, 180 + 30 * i, 2.98), pol(2.4, 210.5 + 30 * i, 2.98)], [pol(.01, 180 + 30 * i, 3.1), pol(2.4, 180 + 30 * i, 3.1), pol(2.4, 210.5 + 30 * i, 3.1)])
            heap(2.9, -1.9, 1.3, .6, 12); heap(-1.9, 3.9, 1.1, .5, 8)
            with at((3.5, .6, .0), -30): cells(D(6, 3), D(4, 2), lambda i, k: k < D(4, 2) - (i % 3 == 1), lambda i, k, s: (i * .5 * D(1, 2) - 1.5, .2 + .5 * s + k * .1, k * .34 * D(1, 2) - .1), m, .5, .34)
        if n == 2:  # a hall: one gable with its great window, half of the long walls
            f = D(1, 2); cu, cz = .5 * f, .34 * f; W, L = 5.0, 7.4
            def gable(i, k):
                x = (i + .5) * cu - W / 2; z = (k + .5) * cz; roof_ = 3.4 + (1 - abs(x) / (W / 2)) * 2.6; w = abs(x) < .85 and z > 1.2 and (z - 2.6 < 1.0 * math.sqrt(max(0, 1 - (x / .86) ** 2)) + .3); return z < roof_ - (.9 if x > 1.3 else 0) and not w
            with at((0, 0, 0), 0):
                with at((3.4, 0, 0), 90): cells(int(W / cu), int(6.2 / cz), gable, lambda i, k, s: (i * cu - W / 2, -.3 + .6 * s, k * cz - (.1 if k == 0 else 0)), m, cu, cz) # the first side of a wall of cells looks toward -y: the other way round, all its faces look into the wall
                for s, seed, lo, hi in ((1, 3, 3, 10.5), (-1, 5, 1, 7.5)):
                    t = broken_top(seed, lo, hi, L / .5); N = int(L / cu); win = lambda i, k: (i * f % 4 in (1,)) and 4 <= k * f < 8
                    cells(N, 12 // f, lambda i, k: k * f < t(i * f) + (4 if i > N * .72 else 0) and not win(i, k), lambda i, k, q: (i * cu - 3.8, W / 2 - .25 + .5 * q if s > 0 else -(W / 2 + .25 - .5 * q), k * cz - (.1 if k == 0 else 0)), m, cu, cz)
                    [box((.6, .7, 2.6 - i * .5), (3.0 - i * 2.0, s * 2.85, 0), m='StoneRough', top=(1, .7), wear=.03) for i in range(3)]
                with at((-3.8, 0, 0), 90): cells(int(W / cu), D(6, 3), lambda i, k: k * f < (5.5 if i * f < 2 else 3 if i * f > 6 else 0), lambda i, k, s: (i * cu - W / 2, -.25 + .5 * s, k * cz - (.1 if k == 0 else 0)), m, cu, cz)
                box((6.6, 4.4, .08), (0, 0, 0), m='Flagstones'); [turned([(.34, 0), (.34, .2), (.25, .3), (.24, h), (0, h)], D(10, 5), (x, y, 0), 'StoneRough') for x, y, h in ((-1.8, 1.0, .8), (-1.8, -1.0, 2.0), (.7, 1.0, 2.6), (.7, -1.0, .5))]; beam((3.2, 0, 5.6), (.9, .1, 4.9), .2, 'WoodOld') if 0 else None; heap(-1.0, 2.6, .9, .4, 7); heap(-2.4, -1.8, .9, .45, 7); beam((-.9, 1.5, .1), (1.3, 2.2, 1.9), .2, 'WoodOld'); beam((1.7, -2.0, .1), (3.0, -1.4, 2.4), .18, 'WoodOld')
        if n == 3:  # the corner of a square keep
            f = D(1, 2); cu, cz = .52 * f, .36 * f
            def side(l, prof, holes):
                N = int(l / cu); cells(N, 22 // f, lambda i, k: k * f < np.interp(i * f, *prof) + 1.3 * noise(np.array([[i * f * .9, l, 1]]), 3)[0] and not any(a <= i * f < b and c <= k * f < d for a, b, c, d in holes), lambda i, k, s: (i * cu, .75 * s, k * cz - (.1 if k == 0 else 0)), m, cu, cz)
            with at((-2.9, -2.3, 0), 0): side(6.2, ([0, 2, 4, 7, 12], [21, 20, 13, 6, 2]), [(3, 4, 8, 11), (7, 9, 0, 7)])
            with at((-2.9, 3.0, 0), -90): side(5.3, ([0, 3, 5, 8, 10], [3, 9, 14, 20, 21]), [(5, 6, 8, 11), (4, 5, 2, 5)])
            with at((3.3, -2.3, 0), 90): side(3.6, ([0, 3, 7], [3, 4.5, 1]), []) 
            box((1.05, 1.05, 6.3), (-2.72, -2.12, 0), m='StoneBlocksMossy', top=.9); k = D(17, 4); d = 3.5 / k  # a stair of masonry to what is left of the floor
            with touch(False):
                [beam((-2.4, y, 2.98), (-.42, y, 2.98), .18, 'WoodOld') for y in D((-1.2, -.3, .6, 1.5, 2.4), (.6,))]; [box((d + .01, 1.05, 3.12 * (i + 1) / k), (3.05 - d * (i + .5), 2.2, 0), m='StoneRough', wear=0 if P.far else .012) for i in range(k)]; j = D(15, 3)
                for i in range(j): y = -1.55 + 4.3 * (i + .5) / j; x = -.45 + (rnd(-.35, .1) if y < 1.55 and j > 3 else 0); box((x + 2.2, 4.3 / j - .015, .06), ((x - 2.2) / 2, y, 3.06), (0, 0, rnd(-.5, .5)), 'Planks', along='x', floor=True)
                P.far or guard([(-.62, -1.5), (-.6, -.5), (-.62, .6), (-.6, 1.62)], 'out', 3.12, 'WoodOld'); P.far or [(beam((3.05 - 3.5 * q, y, 3.12 * q), (3.05 - 3.5 * q, y, 3.12 * q + 1.0), .08, 'WoodOld'), w and beam((3.05 - 3.5 * q, y, 3.12 * q + .95), (3.05 - 3.5 * w, y, 3.12 * w + .95), .07, 'WoodOld')) for y in (1.7, 2.7) for q, w in ((.28, .52), (.52, .76), (.76, .99), (.99, 0))]
            [beam((-.6, y, 0), (-.6, y, 2.9), .2, 'WoodDark') for y in (-1.2, .6, 1.5)]
            if P.kind == 'solid': flight((3.05, 2.2, 0), (-.45, 2.2, 3.12), 1.05, 'out', rail=2); guard([(-2.15, 2.72), (-.45, 2.72)], 'out', 3.12); P.hit([(x, y, 2.95) for x, y in ((-2.2, -1.6), (-.45, -1.6), (-.45, 2.75), (-2.2, 2.75))], [(x, y, 3.12) for x, y in ((-2.2, -1.6), (-.45, -1.6), (-.45, 2.75), (-2.2, 2.75))]); P.hit([(x, y, 0) for x, y in ((-.45, 1.7), (1.3, 1.7), (1.3, 2.7), (-.45, 2.7))], [(x, y, z) for x, y, z in ((-.45, 1.7, 2.8), (1.3, 1.7, 1.3), (1.3, 2.7, 1.3), (-.45, 2.7, 2.8))])
            heap(-1.4, -.6, .8, .45, 7); heap(3.2, -2.9, 1.0, .4, 7)
        if n == 4:  # arches of an old hall that stand alone
            S = 'StoneRough'; X = (-3.6, -1.3, 1.0, 3.3); H = (3.6, 3.6, 3.6, 2.1); 
            for y0, hs, seed in ((-1.7, H, 0), (2.0, (1.4, 3.6, 3.6, 3.6), 1)):
                for i, (x, h) in enumerate(zip(X, hs)):
                    box((.95, .95, .35), (x, y0, 0), m=S, wear=.03); turned([(.36, .35), (.32, .5), (.3, h - .3)] + ([(.46, h), (0, h)] if h == 3.6 else [(0, h - .2)]), D(10, 5), (x, y0, 0), S); h == 3.6 and box((.95, .85, .22), (x, y0, h), m=S)
                for i in range(3):
                    a, b = hs[i], hs[i + 1]; c = (X[i] + X[i + 1]) / 2; w = X[i + 1] - X[i]
                    if a == b == 3.6: arch(w - .7, (w - .7) / 2 + .02, .62, (c, y0, 3.82), S, .4, back=None)
                    elif max(a, b) == 3.6:  # the stub of an arch
                        s = 1 if a == 3.6 else -1; r = (w - .3) / 2; [beam((c - s * r * math.cos(t), y0, 3.82 + r * math.sin(t)), (c - s * r * math.cos(t + .3), y0, 3.82 + r * math.sin(t + .3)), .4, S, .62) for t in (.0, .3, .6)]
                t = broken_top(4 + seed, 2, 6, 14); x0 = X[0 if seed == 0 else 1] - .4; k_ = D(1, 2); N = int(5.4 / (.5 * k_)); cells(N, 8 // k_, lambda i, k: k * k_ < t(i * k_), lambda i, k, s: (x0 + i * .5 * k_, y0 - .3 + .6 * s, 5.0 + k * .32 * k_), m, .5 * k_, .32 * k_)
            box((8.4, 5.4, .1), (-.1, .15, 0), m='Flagstones', wear=0); [turned([(.3, 0), (.3, .9), (0, .9)], D(10, 5), (0, 0, 0), S) for _ in ()]; heap(3.3, -1.6, 1.2, .55, 9); heap(-3.5, 2.1, 1.1, .5, 8)
            with at((-.2, -2.9, .3), 12, 1, (0, 90)): turned([(0, -.8), (.3, -.8), (.29, .8), (0, .8)], D(10, 5), m=S)
        if not P.far:
            grass_material(); q = [(x, y) for x, y in ((-3.9, -2.4), (-2.6, -2.9), (3.8, -2.7), (3.4, 2.9), (-3.6, 3.2), (.4, 3.4), (1.7, -2.9), (4.2, .8), (-4.1, .6))]; o += [grass((x, y, 0), 8, .36, .18) for x, y in q]
            for i in range(5):  # ivy
                x, y = [(-1.0, -1.45) if n != 1 else (-2.6, -2.1), (.8, -2.0) if n != 1 else (1.5, -1.7), (-3.6, -.5), (1.2, 3.35), (-2.9, 2.6)][i]; b = ball((.55, .4, .5), (x, y, .1), sub=5); c = co(b); put(b, c + nrm(b) * (.2 * fbm(c * 4, 4, i))[:, None]); o.append(finish(b, 'Moss', 170))
        return o, M + [('door', ((-.5, -3.7, 0), (-5.0, 0, 0), (1.26, -3.7, 0), (0, -4.2, 0))[n - 1])]
    landmark(f'Landmarks/Ruin_{n}', build, solid='auto')

# ---------------------------------------------------------------- Shrine
def shrine(n):
    def build():
        P.detail = 2; o = []; M = []; S = 'StoneRough'
        if n == 1:  # a roofed niche beside the road
            steps(2.6, .5, .3, 2, (0, -1.5, 0), S); box((2.7, 2.2, .3), (0, .15, 0), m=S, wear=.02); box((1.8, .95, .95), (0, .45, .3), m='StoneBlocksMossy', wear=.02); box((2.0, 1.15, .14), (0, .42, 1.25), m=S, wear=.015); box((1.7, .16, 1.45), (0, .85, 1.39), m='PlasterOld'); [box((.2, .75, 1.45), (s * .8, .5, 1.39), m='PlasterOld') for s in (-1, 1)]
            for s in (-1, 1): beam((s * 1.05, -.45, .3), (s * 1.05, -.45, 2.75), .15, 'WoodDark'); P.far or beam((s * 1.05, -.45, 2.3), (s * .68, -.45, 2.7), .09, 'WoodDark')
            beam((-1.25, -.45, 2.75), (1.25, -.45, 2.75), .16, 'WoodDark'); slab_roof(2.2, 1.7, .72, (0, .2, 2.8), 'RoofShingle', .25, .22, cap='WoodDark'); gables(2.0, 1.7, .72, 2.8, 'Planks', (0, .2)); turned([(.0, 0), (.16, .0), (.24, .12), (.21, .12), (0, .05)], D(14, 6), (0, .2, 1.39), 'Bronze'); turned([(.18, .09), (0, .16)], D(9, 4), (0, .2, 1.39), 'Ember'); M = [('fire', (0, .2, 1.55))]; P.far or [turned([(.05, 0), (.075, .1), (.04, .2), (.055, .24), (0, .22)], 9, (x, .15, 1.39), 'Terracotta') for x in (-.5, .5)]
            P.far or [rod((x, -.5, 2.68), (x, -.5, 2.56 - .04 * (i % 3)), .008, 'Rope', 4) or turned([(0, 0), (.05, .02), (.045, .1), (0, .12)], 7, (x, -.5, 2.44 - .04 * (i % 3)), pick('Bronze', 'BronzeGreen')) for i, x in enumerate((-.6, -.3, 0, .3, .6))]
        if n == 2:  # a spring that somebody framed: an arch, a mask of stone, a basin
            box((2.7, .8, 1.5), (0, .85, 0), m='StoneBlocksMossy', wear=.03); arch(1.3, 1.75, .9, (0, .75, .4), S, .42, back=None); box((1.4, .2, 1.8), (0, 1.05, .4), m='StoneDark'); box((2.4, .9, .3), (0, .8, 2.6), (0, 1.5, 0), S, floor=True, wear=.03) if 0 else None
            turned([(1.25, 0), (1.25, .5), (1.32, .52), (1.32, .66), (1.05, .66), (1.03, .4), (0, .4)], D(20, 9), (0, -.15, 0), S, soft=False); turned([(1.05, .54), (0, .54)], D(20, 8), (0, -.15, 0), 'Water'); turned([(.0, 0), (.24, .02), (.3, .12), (.2, .2), (0, .22)], D(12, 5), (0, .88, 1.1), S) if 0 else None
            with at((0, .9, 1.25), 0, 1, (90, 0)): turned([(.36, 0), (.36, .08), (.28, .12), (.12, .1), (.1, .02), (0, .02)], D(16, 7), m=S)
            rod((0, .85, 1.25), (0, .55, 1.2), .05, 'Bronze', D(8, 3)); P.far or [rod((0, .55, 1.2), (0, .42, .9), .022, 'Water', 6), rod((0, .42, .9), (0, .38, .54), .024, 'Water', 6)]; o += [q for x, y, z, s in ((-1.2, .75, 0, 1.5), (1.25, .85, 0, 1.2)) for q in menhir((x, y, z), (.8, .7, s), 20, 680 + int(s * 10), 'RockGranite', tris=300, green=.5)]; o += [q for q in menhir((0, 1.0, 1.95), (2.3, .8, .9), 0, 690, 'RockGranite', tris=360, green=.6)]; M = [('light', (0, -.2, 1.1))]
            P.far or [turned([(.05, 0), (.045, .09), (.052, .1), (.03, .1), (0, .02)], 9, (x, y, .66), 'Clay') for x, y in ((-1.17, -.2), (1.1, -.5))]
        if n == 3:  # stones piled by travelers, ribbons on a bent pole
            z = 0; [o.append(finish(place(boulders((s, s * .88, h), 700 + i, .04, .03, 7, .82, .95, .05, .04, 0), (rnd(-.05, .05), rnd(-.05, .05), zz)), 'RockGranite' if i % 2 else 'RockCliff', D(260, 40))) for i, (s, h, zz) in enumerate(((1.75, .72, -.05), (1.3, .55, .6), (1.0, .48, 1.08), (.74, .42, 1.5), (.5, .36, 1.87), (.3, .3, 2.18)))]; box((1.25, .6, .13), (0, -1.05, .32), m=S, wear=.02); [box((.2, .45, .34), (s * .42, -1.05, 0), m=S, wear=.02) for s in (-1, 1)]
            for s in (-1, 1): q = [(s * 1.35, .3, -.1), (s * 1.38, .3, 1.4), (s * 1.25, .3, 2.4), (s * .8, .3, 2.95)]; [rod(a, b, .05, 'WoodOld', D(7, 3), .042) for a, b in zip(q[:-1], q[1:])]
            for i in range(D(7, 3)): t = (i + .5) / D(7, 3); x = -1.3 + 2.6 * t; z0 = 2.45 - .55 * math.sin(math.pi * t); V = [(x, .3, z0), (x + .13, .3, z0 - .01), (x + .16 + rnd(-.06, .06), .2, z0 - .3), (x + .02, .22, z0 - .32), (x + .2 + rnd(-.1, .1), .1, z0 - .6), (x + .08, .12, z0 - .6)]; solid_(pick('Cloth@main', 'Cloth@accent', 'Linen'), V, [(0, 3, 2, 1), (3, 5, 4, 2), (0, 1, 2, 3), (3, 2, 4, 5)])
            P.far or [rod((-1.3 + 2.6 * a, .3, 2.46 - .55 * math.sin(math.pi * a)), (-1.3 + 2.6 * b, .3, 2.46 - .55 * math.sin(math.pi * b)), .012, 'Rope', 4) for a, b in zip(np.linspace(0, 1, 9)[:-1], np.linspace(0, 1, 9)[1:])]
            for x, y, h in D(((-.35, -1.1, .14), (.02, -1.0, .2), (.32, -1.12, .1), (-.15, -1.2, .07)), ((0, -1.0, .2),)): turned([(.035, 0), (.03, .02), (.028, h), (0, h)], D(8, 4), (x, y, .45), 'Wax')
            M = [('fire', (.02, -1.0, .68))]; rocks([(-.95, -.5, .35), (.95, -.4, .3), (.85, .75, .4), (-.9, .7, .3)], 'RockGranite')
        if not P.far: grass_material(); o += [grass((x, y, 0), 7, .28, .14) for x, y in ((-1.4, -.9), (1.45, -.7), (-1.45, .9), (1.4, 1.1), (.2, 1.45))]
        return o, M + [('door', (0, -2.6, 0))]
    landmark(f'Landmarks/Shrine_{n}', build, reach=.9, solid='auto')

# ---------------------------------------------------------------- Village
def well(p, roof='RoofShingle'):
    with at(p): turned([(.62, 0), (.62, .7), (.68, .72), (.68, .85), (.46, .85), (.46, .3), (0, .3)], D(12, 6), m='StoneRubble', soft=False); [beam((s * .62, 0, 0), (s * .62, 0, 1.9), .12) for s in (-1, 1)]; slab_roof(1.4, 1.0, .5, (0, 0, 1.85), roof, .2, .15); rod((-.75, 0, 1.5), (.75, 0, 1.5), .06, 'WoodOak', D(8, 3)); P.far or (rod((0, 0, 1.5), (0, 0, 1.0), .015, 'Rope', 4), turned([(0, .78), (.12, .78), (.15, 1.0), (.13, 1.0), (0, .82)], 10, m='WoodOak'))
def hay(p, s=1.):
    with at(p, 0, s): turned([(.75, 0), (.95, .4), (.8, 1.0), (.4, 1.55), (0, 1.75)], D(12, 6), m='Hay', wob=.06); rod((0, 0, 1.5), (0, 0, 2.1), .04, 'WoodOld', D(5, 3))
def village(n):
    def build():
        P.detail = 2; M = []; o = []
        if n == 1:  # timber frames and thatch around a well
            for (x, y, w, d, h, t, r) in ((-5.6, 1.6, 3.8, 2.9, 2.1, 38, 'RoofThatch'), (-1.0, 3.9, 4.2, 3.0, 2.2, 0, 'RoofThatch'), (4.7, 2.9, 3.6, 2.9, 2.1, -32, 'RoofThatch'), (5.8, -2.5, 3.0, 2.5, 1.9, -78, 'RoofThatch'), (-5.4, -3.5, 3.0, 2.4, 1.9, 98, 'RoofThatch')): M += [house((x, y, 0), w, d, h, t, 1.25, pick('Plaster', 'PlasterOld'), 'WoodDark', r, .42, chimney=pick(-1, 1))]
            well((.3, -.9, 0)); hay((1.9, 4.8, 0)); fence([(-7.6, -.6), (-7.7, 3.6), (-4.4, 5.6)]); fence([(7.4, .6), (7.3, 4.8), (3.4, 5.7)]); barrel((-3.6, 1.6, 0)); barrel((3.0, 1.6, 0)); crate((-3.2, 2.2, 0), .55, 20); fence([(-3.4, -5.4), (-1.6, -5.6)]); fence([(1.6, -5.6), (3.8, -5.3)])
        if n == 2:  # stone cottages under slate, a small tower house, garden walls
            for (x, y, w, d, h, t, u) in ((-5.5, 2.0, 3.8, 2.7, 2.1, 28, 1), (4.9, 2.5, 3.7, 2.7, 2.1, -30, 1), (5.6, -2.9, 3.1, 2.4, 1.9, -84, 1), (-5.8, -3.0, 2.9, 2.4, 1.9, 82, 1)): M += [house((x, y, 0), w, d, h, t, 1.05, 'StoneRubble', None, 'RoofSlate', .2, base=.3, chimney=pick(-1, 1), stone_='StoneRough')]
            M += [house((-.4, 4.0, 0), 3.0, 2.8, 4.3, 0, 1.15, 'StoneRubble', None, 'RoofSlate', .2, floors=2, base=.4, chimney=1, stone_='StoneRough')]
            for a, b in (((-7.6, 0), (-7.6, 4.6)), ((7.5, .2), (7.4, 4.9)), ((-4.0, -5.4), (-1.6, -5.6)), ((1.6, -5.6), (4.2, -5.4)), ((-3.2, 5.6), (-7.4, 5.4)), ((2.2, 5.6), (7.2, 5.4))): l = math.dist(a, b); box((l, .38, .75), ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0), (0, 0, math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))), 'StoneRubble', top=(1, .8), wear=.04)
            well((.6, -1.2, 0), 'RoofSlate'); barrel((1.5, 2.3, 0)); barrel((-3.4, -3.6, 0)); hay((7.0 - .6, .2, 0), .8); crate((2.1, 2.4, 0), .5, 10)
        if n == 3:  # logs and turf in the north; one long house, stores on legs
            def log_house(x, y, w, d, h, t, pitch=1.1, roof='turf'):
                with at((x, y, 0), t):
                    box((w + .12, d + .12, .4), m='StoneRubble', wear=.02); k = D(int(h / .24), 0); box((w - .1, d - .1, h), m='WoodDark') if not P.far else box((w, d, h), m='WoodDark')
                    for i in range(k): z = .4 + (h - .4) * (i + .5) / k; q = .15 * ((i % 2) * 1.0); [rod((-w / 2 - .22, s * d / 2, z), (w / 2 + .22, s * d / 2, z), .125, 'BarkPine', 6) for s in (-1, 1)]; [rod((s * w / 2, -d / 2 - .22, z + .1), (s * w / 2, d / 2 + .22, z + .1), .125, 'BarkPine', 6) for s in (-1, 1)]
                    rh = d / 2 * pitch; gables(w, d, rh, h, 'Planks'); slab_roof(w, d, rh, (0, 0, h), grass_material() if roof == 'turf' else roof, .4, .35, .2, .1, .08); [beam((s * (w / 2 + .33), q * (d / 2 + .42), h - .38 * pitch), (s * (w / 2 + .33), -q * .3, h + rh + .42), .1, 'WoodOak', .18) for s in (-1, 1) for q in (-1, 1)]; door(w * .1, -d / 2 - .13, .1, .8, 1.5); window(-w * .28, -d / 2 - .13, .95, .5, .5); window(w / 2 + .14, 0, 1.0, .5, .5, 'right'); window(-w / 2 - .14, 0, 1.0, .5, .5, 'left'); window(w * .2, d / 2 + .13, .95, .5, .5, 'back'); box((.6, .6, rh + .8), (-w * .22, .3, h - .1), m='StoneRubble', top=.85); return where((-w * .22, .3, h + rh + .8))
            M = [log_house(-.4, 3.7, 6.2, 3.1, 2.1, 0), log_house(-5.8, -.6, 3.7, 2.7, 1.9, 74), log_house(5.4, 1.4, 3.7, 2.7, 1.9, -62), log_house(4.6, -3.7, 3.0, 2.4, 1.8, -100, 1.3, 'RoofShingle')]
            with at((-4.3, -4.3, 0), 100): [turned([(.16, 0), (.13, .7), (.3, .75), (.3, .84), (0, .84)], D(8, 4), (x * .85, y * .75, 0), 'WoodOld') for x in (-1, 1) for y in (-1, 1)]; box((2.2, 2.0, 1.5), (0, 0, .85), m='Planks', floor=True); gables(2.2, 2.0, 1.3, 2.35, 'Planks'); slab_roof(2.2, 2.0, 1.3, (0, 0, 2.35), 'RoofShingle', .35, .3); door(0, -1.02, .9, .65, 1.2); P.far or [beam((x * 1.1, -1.03, .85), (x * 1.1, -1.03, 2.35), .13) for x in (-1, 1)]
            [rod((x, -1.4, 0), (x, -1.4, 1.7), .06, 'WoodOld', D(6, 3)) for x in (-1.6, 0, 1.6)]; rod((-1.8, -1.4, 1.6), (1.8, -1.4, 1.6), .05, 'WoodOld', D(6, 3)); [box((.16, .05, .55), (x, -1.4, 1.0), (rnd(-5, 5), 0, 0), pick('Leather', 'LinenDirty'), floor=True) for x in D(np.linspace(-1.4, 1.4, 11), (-1, 0, 1))]; fence([(-7.6, 1.6), (-7.0, 5.0), (-4.2, 5.8)]); fence([(7.5, -1.6), (7.6, 3.6), (4.4, 5.8)]); barrel((1.9, 1.7, 0)); [rod((2.9 + .3 * i, 4.6, .18 + (.26 if i % 2 else 0)), (2.9 + .3 * i, 5.9, .18 + (.26 if i % 2 else 0)), .16, 'BarkPine', D(8, 4)) for i in range(5)]
        if not P.far: grass_material(); o += [grass((x, y, 0), 8, .32, .2) for x, y in ((-7.4, -1.2), (-3.2, 5.0), (2.9, 4.9), (7.3, -.4), (-7.2, -4.6), (7.1, -4.4), (-2.6, -4.9), (2.5, -5.2), (-3.0, .2), (3.2, -.6))]
        return o, [('smoke' if i == 0 else f'smoke{i + 1}', q) for i, q in enumerate(q for q in M if q)]
    landmark(f'Landmarks/Village_{n}', build)

run({'City': (city, 4), 'Dungeon': (dungeon, 4), 'StoneCircle': (circle, 4), 'Camp': (camp, 3), 'Bridge': (bridge, 3), 'Ruin': (ruin, 4), 'Shrine': (shrine, 3), 'TowerFar': (None, 0), 'Village': (village, 3)}, 2000)
