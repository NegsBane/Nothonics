"""Twenty-three shields, each with an outline of its own: bl.sh Arms_Shields.py [Name …]. See ArmsKit.py for how a shield lies.
The middle of a front is a little behind the origin (y = -.005), so that the back is 4 cm before the fist and the grip has room.
Most outlines are (x, z), and y comes from a surface f(x, z); `body` makes a closed plate of them, `decal` and `strip` lie on it."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ArmsKit import *
MAIN, TRIM, TOP, FIST = 'WoodPainted@main', 'WoodPainted@trim', -.005, -.062

# ---- Surfaces and plates ----------------------------------------------------------------------------------------------------
def dish(rx, rz, deep, top=TOP): return lambda x, z: top - deep * ((x / rx) ** 2 + (z / rz) ** 2)
def trough(w, deep, top=TOP): return lambda x, z: top - deep * (x / w) ** 2 + 0 * z
def clip(P, lo, hi, ax=0):
    """What of an outline lies between lo and hi of x (ax=0) or z (ax=1). It must be bulging everywhere."""
    for at, s in ((lo, 1), (hi, -1)):
        out = []
        for i in range(len(P)):
            a, b = P[i - 1], P[i]; da, db = s * (a[ax] - at), s * (b[ax] - at)
            if da * db < 0: k = da / (da - db); out.append((a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k))
            if db >= 0: out.append(b)
        P = [p for i, p in enumerate(out) if math.dist(p, out[i - 1]) > 1e-4]
    return P
def area(P): return sum(P[i - 1][0] * P[i][1] - P[i][0] * P[i - 1][1] for i in range(len(P))) / 2
def inset(P, d):
    """The outline moved inward."""
    Q = np.array(P, float); A = Q - np.roll(Q, 1, 0); B = np.roll(Q, -1, 0) - Q; u = lambda v: np.stack([-v[:, 1], v[:, 0]], 1) / np.linalg.norm(v, axis=1)[:, None]; a, b = u(A), u(B); n = a + b
    return [tuple(q) for q in Q + n * (2 / np.maximum((n * n).sum(1), .5))[:, None] * d * (1 if area(P) > 0 else -1)]
def finish(o, along='z', angle=40):
    act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT'); grain_uv(o, along); return soften(o, angle)
def body(P, f, thick=.011, front=MAIN, back='WoodOld', step=(.06, .06), lines=(), field=None, mats=(), side=None, along='z', angle=40):
    """A closed plate. lines: cuts ((x, z), (x, z) of the way across), along the edges of colors; field(x, z): 0 is `front`, 1 … are of mats, None is a hole."""
    bm = bmesh.new(); bm.faces.new([bm.verts.new((x, 0, z)) for x, z in P]); lo, hi = np.min(P, 0), np.max(P, 0)
    def across(p, n): bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=.0004, plane_co=(p[0], 0, p[1]), plane_no=(n[0], 0, n[1]))
    for p, n in lines: across(p, n)
    for ax in (0, 1):
        if step[ax]:
            for q in np.linspace(lo[ax], hi[ax], max(1, round((hi[ax] - lo[ax]) / step[ax])) + 1)[1:-1]:
                if all(abs(p[ax] - q) > .008 for p, n in lines if abs(n[ax]) == 1): across((q, 0) if ax == 0 else (0, q), (ax == 0, ax == 1))
    total = sum(q.calc_area() for q in bm.faces)
    if abs(total - abs(area(P))) > .02 * abs(area(P)): print('!! an outline was cut badly', total, area(P))
    paint = {}
    for q in list(bm.faces):
        c = q.calc_center_median(); k = field(c.x, c.z) if field else 0
        if k is None: bm.faces.remove(q)
        else: paint[q] = k
    bm.verts.index_update(); V = [(v.co.x, float(f(v.co.x, v.co.z)), v.co.z) for v in bm.verts]; n = len(V); V += [(x, y - thick, z) for x, y, z in V]; F = []; M = []; m = 2 + len(mats)
    for q in paint: i = [v.index for v in q.verts]; F += [i, [j + n for j in i[::-1]]]; M += [paint[q] and paint[q] + 1, 1]
    for e in bm.edges:
        if len(e.link_faces) == 1: a, b = [v.index for v in e.verts]; F.append((a, b, b + n, a + n)); M.append(m if side else 1)
    bm.free(); o = new('body', V, F, front)
    for x in (back, *mats, *([side] if side else [])): o.data.materials.append(mat(x))
    for q, k in zip(o.data.polygons, M): q.material_index = k
    act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.delete_loose(); bpy.ops.object.mode_set(mode='OBJECT'); return finish(o, along, angle)
def planks(P, f, at, gap=.0010, uneven=.0020, **k):
    """The same of boards that stand beside each other, with their borders at these x."""
    out = []
    for a, b in zip([-9, *at], [*at, 9]): d = rnd(-1, 1) * uneven; out.append(body(clip(P, a + gap / 2, b - gap / 2), lambda x, z, d=d: f(x, z) + d, **k))
    return out
def decal(P, f, mat, out=.003, step=(.06, .06), s=1, sink=.003, angle=30): return body(P, (lambda x, z: f(x, z) + out) if s > 0 else (lambda x, z: f(x, z) + sink), out + sink, mat, mat, step, angle=angle)
def strip(path, f, w, mat='Iron', out=.004, sink=.003, s=1, closed=False, flat=.8, along='z'):
    """A band that lies on f along (x, z) points, so wide to each side (one number, or one for each point). s=-1: on the back."""
    P = np.array([(p[0], p[1]) for p in path], float); n = len(P); W = np.full(n, w, float) if isinstance(w, (int, float)) else np.array(w, float); V = []
    for i in range(n):
        a = P[i] - P[i - 1] if i or closed else P[1] - P[0]; b = P[(i + 1) % n] - P[i] if i < n - 1 or closed else P[i] - P[i - 1]; a = a / np.linalg.norm(a); b = b / np.linalg.norm(b); t = a + b; t /= np.linalg.norm(t); q = np.array([-t[1], t[0]]) * W[i] / max(.6, float(t @ a))
        for k, y in ((-1, -sink), (-flat, out), (flat, out), (1, -sink)): x, z = P[i] + q * k; V.append((x, float(f(x, z)) + s * y, z))
    F = [(i * 4 + j, i * 4 + (j + 1) % 4, (i + 1) % n * 4 + (j + 1) % 4, (i + 1) % n * 4 + j) for i in range(n if closed else n - 1) for j in range(4)] + ([] if closed else [(0, 1, 2, 3), tuple(range(n * 4 - 1, n * 4 - 5, -1))]); return finish(new('strip', V, F, mat), along, 35)
def turned(prof, sides=32, mat='Steel', angle=40): return rod(prof, sides, mat, 1., angle)
def studs(points, f, r=.006, mat='Iron', s=1): return [rivet((x, float(f(x, z)), z), (0, s, 0), r, mat) for x, z in points]
def along_(P, n, d=0., phase=0.):
    """n places evenly around an outline, d inward."""
    Q = np.array([*inset(P, d), inset(P, d)[0]]) if d else np.array([*P, P[0]]); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]; a = (np.arange(n) + phase) / n * s[-1]; return [(float(np.interp(q, s, Q[:, 0])), float(np.interp(q, s, Q[:, 1]))) for q in a]
def spike(p, way, r, long, mat='Steel', sides=6, neck=.0):
    o = lathe([(r * 1.25, -r * .6), (r * 1.25, r * .3), (r, r * .5), (0, long)] if neck else [(r, -r * .6), (r * .85, long * .25), (0, long)], sides, mat=mat, angle=25); o.data.transform(Matrix.Translation(p) @ Vector((0, 0, 1)).rotation_difference(Vector(way)).to_matrix().to_4x4()); return o
def claw(points, r, mat='Horn', sides=7, steps=4): c = curve(points, steps); n = len(c) - 1; return tube(c, [max(.0008, r * (1 - (i / n) ** 1.5)) for i in range(n + 1)], sides, mat)
def bump(f, at, r, high, mat='Iron', sides=18, brim=.0, rivets=0, point=0.):
    """A boss: a bowl, with a point if there is one, and with a nailed brim if there is one."""
    p = ([(r + brim, -.004), (r + brim, .003), (r, .005)] if brim else [(r, -.004)]) + [(r * math.cos(a), .004 + high * math.sin(a)) for a in np.radians((12, 30, 50, 70))] + ([(r * .16, .004 + high), (0, .004 + high + point)] if point else [(0, .004 + high)])
    o = rod(p, sides, mat, 1., 30, (at[0], float(f(*at)), at[1])); return [o] + studs([(at[0] + (r + brim * .55) * math.cos(a), at[1] + (r + brim * .55) * math.sin(a)) for a in np.linspace(0, math.tau, rivets, False)], lambda x, z: float(f(*at)) + .003, .0055, mat)

# ---- The back ----------------------------------------------------------------------------------------------------------------
def hold(f, thick, grip='LeatherDark', iron='Iron', strap='LeatherDark', at=-.155, reach=.058, wide=.024):
    """A bar for the fist, 62 mm behind the origin, and a strap around the forearm (a left one: the elbow is toward -x). at=None: no strap."""
    b = lambda x, z: float(f(x, z)) - thick; o = [tube(curve([(0, b(0, .068) + .003, .068), (0, FIST + .014, .064), (0, FIST, .042), (0, FIST, 0), (0, FIST, -.042), (0, FIST + .014, -.064), (0, b(0, -.068) + .003, -.068)], 2), .0095, 8, grip)]
    o += [place(turned([(0, -.005), (.017, -.004), (.019, .002), (0, .002)], 10, iron), (0, b(0, z), z)) for z in (.068, -.068)]
    if at is not None: o += belt([(at, b(at, reach) + .002, reach), (at, FIST - .02, reach * .95), (at, FIST - .049, reach * .45), (at, FIST - .049, -reach * .45), (at, FIST - .02, -reach * .95), (at, b(at, -reach) + .002, -reach)], wide, strap) + [rivet((at + d, b(at, reach * s) - .002, reach * s + .006 * s), (0, -1, 0), .006, iron) for s in (1, -1) for d in (-.012, .012)]
    return o
def belt(path, w, mat='LeatherDark', thick=.0045, across=(1, 0, 0), steps=3):
    """A strap through these places, w to each side of the way `across`."""
    P = [Vector(p) for p in curve(path, steps)]; A = Vector(across); V = []; n = len(P)
    for i, p in enumerate(P): t = (P[min(i + 1, n - 1)] - P[max(i - 1, 0)]).normalized(); q = (A - t * A.dot(t)).normalized(); k = t.cross(q) * thick / 2; V += [p - q * w - k, p + q * w - k, p + q * w + k, p - q * w + k]
    return [finish(new('belt', V, [(i * 4 + j, i * 4 + (j + 1) % 4, i * 4 + 4 + (j + 1) % 4, i * 4 + 4 + j) for i in range(n - 1) for j in range(4)] + [(3, 2, 1, 0), tuple(range(n * 4 - 4, n * 4))], mat), 'z', 50)]
def pad(f, thick, P, mat='Leather', out=.007): return decal(P, lambda x, z: f(x, z) - thick, mat, out, (.08, None), -1)
def sling(f, thick, x=.15, z=.2, sag=.09, mat='Leather', iron='Iron'):
    """The strap over the shoulder, hanging loosely from two rings."""
    b = lambda x, z: float(f(x, z)) - thick; return belt([(-x, b(-x, z) - .004, z), (-x * .55, b(-x * .5, z) - .014, z - sag * .75), (0, b(0, z) - .016, z - sag), (x * .55, b(x * .5, z) - .014, z - sag * .7), (x, b(x, z) - .004, z)], .011, mat, .004, (0, 0, 1)) + [place(turned([(0, -.009), (.016, -.008), (.018, .002), (0, .002)], 8, iron), (s * x, b(x, z), z)) for s in (1, -1)]
def batten(f, thick, z, half, w=.022, deep=.014, mat='WoodDark', nails=4, x0=None):
    x = np.linspace(-half if x0 is None else x0, half, 7); return [strip([(q, z) for q in x], lambda a, b: f(a, b) - thick, w, mat, deep, .002, -1, flat=.88, along='x')] + studs([(q, z) for q in np.linspace(x[0] + .03, half - .03, nails)], lambda a, b: f(a, b) - thick - deep, .006, 'Iron', -1)

# ---- Round ones ----------------------------------------------------------------------------------------------------------------
@arm
def Buckler():
    f = lambda x, z: 0 * x - .006; r = .165
    front = [(r - .004, -.018), (r, -.014), (r, -.004), (r - .005, .001), (r - .013, .0), (r - .019, -.008), (.118, -.003), (.110, .006), (.102, -.001), (.072, .002), (.064, .010), (.060, .022), (.049, .040), (.030, .052), (.010, .057), (0, .057)]
    back = [(0, .052), (.028, .047), (.044, .036), (.052, .020), (.060, .004), (.072, -.004), (.140, -.014)]
    o = [turned(back + front, 28, 'Steel', 28), spike((0, .054, 0), (0, 1, 0), .013, .035, 'Steel', 8, 1)]
    for i in range(12): a = math.tau * i / 12; o += [strip([(.074 * math.cos(a), .074 * math.sin(a)), (.099 * math.cos(a), .099 * math.sin(a))], lambda x, z: 0 * x + .001, [.004, .008], 'Brass', .004, .0035)]
    o += studs([(.132 * math.cos(a), .132 * math.sin(a)) for a in np.linspace(0, math.tau, 12, False)], lambda x, z: 0 * x - .0055, .0065, 'Brass')
    b = lambda x, z: 0 * x - .002; return o + hold(b, .008, 'LeatherDark', 'Steel', at=None) # held by the bar alone
@arm
def RoundShield():
    r = .38; P = ring_(r, r, 40); f = dish(r, r, .018); q = [((0, 0), (1, 0)), ((0, 0), (0, 1))]; w = [-.29, -.18, -.065, .05, .165, .28]
    o = planks(P, f, w, lines=q, field=lambda x, z: int(x * z > 0), mats=[TRIM], step=(None, .11), thick=.012) + [rim(P, f, .0095, 'LeatherPale', thick=.012)]
    for x, z in along_(P, 10, .004, .5): u = np.array([x, z]) / math.hypot(x, z); o += [tube([(*(u * (r - .03))[:1], float(f(x, z)) + .004, (u * (r - .03))[1]), (u[0] * (r + .004), float(f(x, z)) + .007, u[1] * (r + .004)), (u[0] * (r + .013), float(f(x, z)) - .006, u[1] * (r + .013)), (u[0] * (r + .004), float(f(x, z)) - .02, u[1] * (r + .004)), (u[0] * (r - .03), float(f(x, z)) - .016, u[1] * (r - .03))], .006, 5, 'Iron')]
    o += bump(f, (0, 0), .078, .062, 'Iron', 20, .026, 8)
    for z, h in ((.2, .30), (-.2, .30)): o += batten(f, .012, z, h, .02, .012, 'WoodOak')
    return o + [strip([(0, z) for z in np.linspace(-.34, -.075, 4)], lambda x, z: f(x, z) - .012, [.012, .016, .02, .02], 'WoodDark', .02, .002, -1), strip([(0, z) for z in np.linspace(.075, .34, 4)], lambda x, z: f(x, z) - .012, [.02, .02, .016, .012], 'WoodDark', .02, .002, -1)] + hold(f, .012, at=None)
@arm
def Targe():
    r = .255; f = dish(r, r, .010); P = ring_(r, r, 36); o = [body(P, f, .016, 'LeatherDark', 'FurBrown', (.13, .13), side='LeatherDark', angle=50)]; c = lambda q, n, p=0.: [(q * math.sin(a), q * math.cos(a)) for a in (np.arange(n) + p) / n * math.tau]
    for q in (.232, .142): o.append(strip(ring_(q, q, 36), f, .007, 'Leather', .004, closed=True))
    o += [strip([a, b], f, .0045, 'Leather', .0035) for a, b in [(p, q) for i in range(6) for p, q in ((c(.09, 6)[i], c(.142, 6, .5)[i]), (c(.142, 6, .5)[i], c(.09, 6)[(i + 1) % 6]))]] # a star of tooled leather
    for i in range(6): # and six knots around it
        x, z = c(.187, 6)[i]; o += [strip(ring_(.03, .03, 12, (x, z)), f, .004, 'Leather', .0035, closed=True)] + studs([(x, z)], f, .013, 'Brass') + studs([(x + .03 * math.cos(a), z + .03 * math.sin(a)) for a in np.linspace(0, math.tau, 4, False)], f, .005, 'Brass')
    o += studs(c(.246, 24), f, .006, 'Brass') + studs(c(.142, 12, .5), f, .006, 'Brass') + studs(c(.205, 6, .5) + c(.18, 6, .5), f, .008, 'Brass')
    o += bump(f, (0, 0), .058, .030, 'Brass', 18, .018, 6) + [spike((0, .030, 0), (0, 1, 0), .0115, .125, 'Steel', 8, 1)]; return o + hold(f, .016, 'Leather', 'Brass', 'Leather', -.14)
@arm
def Aspis():
    r = .42; prof = [(0, 0), (.10, -.003), (.20, -.014), (.28, -.031), (.335, -.056), (.362, -.083), (.37, -.090), (.41, -.094), (r, -.099), (r, -.106), (.41, -.108)]; F = np.array(prof[:8])
    f = lambda x, z: TOP + np.interp(np.hypot(x, z), F[:, 0], F[:, 1]); o = [turned([(a, TOP + b) for a, b in prof] + [(.366, TOP - .100)], 40, 'Bronze', 50), turned([(.367, TOP - .098), (.355, TOP - .088), (.328, TOP - .066), (.275, TOP - .042), (.20, TOP - .025), (.10, TOP - .014), (0, TOP - .011)], 32, 'WoodDark', 60)]; grain_uv(o[1], 'z')
    o += [strip(ring_(q, q, 40), f, .004, 'Brass', .005, closed=True) for q in (.376, .409)] + studs([(.3925 * math.cos(a), .3925 * math.sin(a)) for a in np.linspace(0, math.tau, 32, False)], f, .0085, 'Brass')
    # a star of sixteen rays, as the kings of Macedon had it
    for i in range(16): a = math.tau * i / 16; L = .30 if i % 2 == 0 else .21; u = np.array([math.sin(a), math.cos(a)]); o.append(strip([u * q for q in np.linspace(.072, L, 4)], f, [.026, .022, .012, .0006], MAIN if i % 2 == 0 else TRIM, .004, flat=.6))
    o += [decal(ring_(.062, .062, 16), f, TRIM, .005, (None, None))] + [strip(ring_(.074, .074, 20), f, .006, 'Brass', .006, closed=True)] + [strip(ring_(.325, .325, 40), f, .006, MAIN, .003, closed=True)]
    b = lambda x, z: f(x, z) - .012; w = .055 # inside: the bronze sleeve for the forearm, a cord to hold, and cords around the bowl
    o += belt([(-.16, b(.16, 0) + .003, .09), (-.16, -.04, .062), (-.16, -.10, .045), (-.16, -.118, 0), (-.16, -.10, -.045), (-.16, -.04, -.062), (-.16, b(.16, 0) + .003, -.09)], w, 'Bronze', .004) + hold(f, .012, 'Rope', 'Bronze', at=None)
    for i in range(6):
        a, e = [math.tau * (i + k) / 6 for k in (0, 1)]; p = lambda q, d, r=.31: (r * math.sin(q), float(b(r, 0)) - d, r * math.cos(q)); o += [tube(curve([p(a, .004), p(a * .7 + e * .3, .012, .285), p(a * .3 + e * .7, .012, .285), p(e, .004)], 2), .0045, 5, 'Rope'), rod([(0, -.012), (.012, -.008), (.014, .006), (0, .006)], 8, 'Bronze', at=p(a, .0))]
    return o
@arm
def Hoplon():
    r = .37; f = lambda x, z: TOP - .055 * (np.hypot(x, z) / r) ** 2.6; P = ring_(.33, .33, 36); o = [body(P, f, .013, MAIN, 'WoodOak', (.075, .075), angle=60)]
    o += [turned([(.322, -.046), (.330, -.038), (.368, -.044), (r + .004, -.050), (r + .004, -.062), (.362, -.066), (.322, -.066), (.322, -.046)], 40, 'Bronze', 30)]
    o += studs([(.349 * math.cos(a), .349 * math.sin(a)) for a in np.linspace(0, math.tau, 16, False)], lambda x, z: 0 * x - .042, .008, 'Bronze')
    o += [decal([(.0, .25), (.045, .25), (.215, -.20), (.135, -.20), (0, .165), (-.135, -.20), (-.215, -.20), (-.045, .25)], f, TRIM, .0035, (.06, .06))] # the lambda of the Lacedaemonians
    # a curtain of leather against arrows hangs from the lower rim
    s = [(-.27, -.235), (-.14, -.335), (0, -.365), (.14, -.335), (.27, -.235), (.262, -.42), (.25, -.55)] + [(x, -.55 if i % 2 else -.60) for i, x in enumerate(np.linspace(.235, -.235, 13))] + [(-.25, -.55), (-.262, -.42)]; h = lambda x, z: -.060 + .009 * np.cos(np.asarray(x) * 58) * np.clip((-.3 - z) / .2, 0, 1)
    o += [body(s, h, .006, 'Leather', 'LeatherDark', (.027, .13), angle=70), strip([(x, -.515) for x in np.linspace(-.25, .25, 15)], h, .010, TRIM, .003, along='x'), strip([(x, -.485) for x in np.linspace(-.252, .252, 15)], h, .004, MAIN, .003, along='x')]
    return o + batten(f, .013, .17, .22) + batten(f, .013, -.17, .22) + hold(f, .013, 'LeatherDark', 'Bronze', 'Bronze', -.16, .064, .04)
@arm
def SpikedShield():
    r = .27; n = 12; P = [(r * math.sin(a), r * math.cos(a)) for a in np.arange(n) / n * math.tau]; f = dish(r, r, .035); o = [body(P, f, .010, MAIN, 'WoodDark', (None, None), [((0, 0), (math.cos(a), -math.sin(a))) for a in np.arange(n // 2) / n * math.tau], angle=8)]
    o += [strip(P, f, .020, 'Steel@black', .006, closed=True)] + [strip([np.array(p) * k for k in (.22, .6, .93)], f, .008, 'Steel@black', .005) for p in P[::2]]
    for i, (x, z) in enumerate(P): u = Vector((x, 0, z)).normalized(); o.append(spike((x * .98, float(f(x, z)) - .003, z * .98), u + Vector((0, .25, 0)), .015, .125 if i % 2 == 0 else .085, 'Steel', 6, 1))
    for i in range(6): a = math.tau * (i + .5) / 6; x, z = .165 * math.sin(a), .165 * math.cos(a); o.append(spike((x, float(f(x, z)), z), (x * 1.6, .5, z * 1.6), .014, .075, 'Steel', 6, 1))
    return o + bump(f, (0, 0), .062, .034, 'Iron', 12, .014, 6) + [spike((0, .026, 0), (0, 1, 0), .022, .16, 'Steel', 6, 1)] + hold(f, .010)
@arm
def RawhideShield():
    r = .285; f = lambda x, z: TOP - .004 + .010 * (np.hypot(x, z) / r) ** 2; n = 22; c = lambda q, k: (q * math.sin(math.tau * k / n), q * math.cos(math.tau * k / n)); edge = [c(.262 if i % 2 == 0 else .238, i / 2) for i in range(2 * n)]
    y = float(f(r, 0)) - .004; o = [body(edge, f, .006, 'LeatherPale@holy', 'Hide@holy', (.12, .12), angle=60), tube([(x, y, z) for x, z in ring_(r, r, 40)], [.0125 + .0012 * (-1) ** i for i in range(40)], 7, 'WoodOak', closed=True)]
    for i in range(n): a, b, e = c(.249, i), c(r + .016, i + .22), c(.249, i + .5); o.append(tube([(a[0], y + .009, a[1]), (c(r, i + .1)[0], y + .017, c(r, i + .1)[1]), (b[0], y, b[1]), (c(r, i + .34)[0], y - .017, c(r, i + .34)[1]), (e[0] * 1.0, y - .008, e[1])], .0042, 4, 'LeatherDark'))
    k = 'LeatherPale@crimson' # the paw of a bear, and a ring
    o += [decal([(x * 1.0, z - .035) for x, z in round_([(0, .052), (.05, .05), (.078, .01), (.07, -.045), (.03, -.052), (0, -.04), (-.03, -.052), (-.07, -.045), (-.078, .01), (-.05, .05), (0, .052)], 2)][:-1], f, k, .003, (.06, None)), strip(ring_(.205, .205, 36), f, .007, 'LeatherPale@black', .003, closed=True)]
    for x, z, a in ((-.082, .045, -.42), (-.043, .078, -.2), (0, .09, 0), (.043, .078, .2), (.082, .045, .42)):
        o += [decal([(x + .017 * math.sin(q), z + .021 * math.cos(q)) for q in np.linspace(0, math.tau, 8, False)], f, k, .003, (None, None)), strip([(x + math.sin(a) * d, z + math.cos(a) * d) for d in (.028, .058)], f, [.007, .0008], 'LeatherPale@black', .003)]
    def feather(p, a, L, tip='Cloth@black'):
        u = np.array([math.sin(a), -math.cos(a)]); h = lambda x, z: p[1] + 0 * x; q = lambda s: (p[0] + u[0] * L * s, p[2] + u[1] * L * s); return [strip([q(0), q(.10)], h, .004, 'LeatherPale@crimson', .005, .005), strip([q(s) for s in (.08, .16, .45, .70)], h, [.005, .017, .021, .021], 'Cloth@silvery', .002, .002, flat=.4), strip([q(s) for s in (.70, .88, 1.)], h, [.021, .016, .001], tip, .002, .002, flat=.4), tube([(q(s)[0], p[1] + .0015, q(s)[1]) for s in (-.05, .95)], [.003, .001], 5, 'Bone')]
    for i, a in enumerate(np.linspace(-.62, .62, 7)): x, z = (r + .012) * math.sin(a), -(r + .012) * math.cos(a); o += feather((x, y + (.008 if i % 2 else 0.), z), a * .55, .20 if i % 2 == 0 else .165)
    for s in (-1, 1):
        for j, a in enumerate((.30, .08)): o += feather((s * (r + .010), y + .012 * j + .006, .03 - .045 * j), s * a, .175)
    return o + hold(f, .006, 'Rope', 'Bone', 'Leather', -.15)
@arm
def ReflectionShield():
    rx, rz = .205, .275; f = lambda x, z: TOP + .016 * (1 - (x / rx) ** 2 - (z / rz) ** 2); u = np.array([.80, .60]); g = lambda x, z: x * u[0] + z * u[1]; at = (-.10, -.03, -.005, .02)
    o = [body(ring_(rx, rz, 36), f, .010, 'Steel@silvery', 'Silver', (.10, .10), [((u[0] * q, u[1] * q), u) for q in at], lambda x, z: int(at[0] < g(x, z) < at[1] or at[2] < g(x, z) < at[3]), ['Glass@silvery'], angle=60)]
    F = lambda x, z: TOP + 0 * x - .001; E = lambda d, n=40: ring_(rx + d, rz + d, n)
    o += [tube([(x, TOP + .004, z) for x, z in E(.003)], .0045, 6, 'Glow@moon', closed=True), strip(E(.026), F, .024, 'Gold', .010, .014, closed=True), tube([(x, TOP + .010, z) for x, z in E(.010)], .006, 6, 'Gold', closed=True), tube([(x, TOP + .006, z) for x, z in E(.046)], .007, 6, 'Gold', closed=True)] + studs(along_(E(.027), 28), lambda x, z: F(x, z) + .010, .008, 'Silver')
    # leaves of gold stand around it, the longest above and below
    for i in range(16):
        a = math.tau * i / 16; p = np.array([(rx + .046) * math.sin(a), (rz + .046) * math.cos(a)]); w = np.array([math.sin(a) / rx, math.cos(a) / rz]); w /= np.linalg.norm(w); v = np.array([w[1], -w[0]]); L = .062 if i % 2 == 0 else .036
        if i % 8 == 0: continue
        o.append(strip([p - w * .01, p + w * L * .35, p + w * L * .7, p + w * L], F, [.015, .021, .013, .0008] if i % 2 == 0 else [.010, .014, .009, .0008], 'Gold', .006, .006, flat=.25))
    for s in (1, -1): # a scrolled crest above, a smaller one below
        z0 = s * (rz + .045); k = 1. if s > 0 else .72
        for m in (1, -1): o += [tube(curve([(m * .075 * k, F(0, 0), z0 - s * .012), (m * .062 * k, F(0, 0) + .004, z0 + s * .028 * k), (m * .030 * k, F(0, 0) + .006, z0 + s * .040 * k), (m * .022 * k, F(0, 0) + .008, z0 + s * .018 * k), (m * .042 * k, F(0, 0) + .010, z0 + s * .014 * k)], 3), [.0085 * k] * 10 + [.007 * k, .006 * k, .005 * k], 6, 'Gold')]
        o += [strip([(0, z0 - s * .01), (0, z0 + s * .035 * k), (0, z0 + s * .065 * k), (0, z0 + s * .10 * k)], F, [.018 * k, .024 * k, .017 * k, .0008], 'Gold', .009, .008, flat=.25)]
    o += [rod([(0, -.002), (.017, .0), (.018, .006), (.010, .014), (0, .015)], 8, 'CrystalClear@moon', 1., 10, (0, TOP + .006, rz + .062)), turned([(.0, -.004), (.02, -.004), (.0, .004)], 8, 'Gold')]
    return o + [pad(f, .010, ring_(.13, .19, 20), 'LeatherDark', .008)] + hold(f, .018, 'LeatherDark', 'Gold', at=-.12)

# ---- Those of knights ------------------------------------------------------------------------------------------------------------
@arm
def HeaterShield():
    P = mirror([(0, .30), (.066, .30), (.131, .30), (.197, .30), (.262, .30)] + round_([(.262, .30), (.262, .14), (.245, .0), (.200, -.14), (.120, -.275), (0, -.395)], 3)[1:]); f = trough(.262, .055)
    o = [body(P, f, .012, MAIN, 'LeatherPale', (.055, .10))]; o += [strip([(x, .035 - abs(x) * .62) for x in np.linspace(-.212, .212, 9)], f, .044, TRIM, .003)] # the chevron
    for x, z in ((-.145, .185), (.145, .185), (0, -.185)): o += [decal(ring_(.048, .048, 14, (x, z)), f, TRIM, .004, (None, None)), decal([(x + (.036 if i % 2 == 0 else .013) * math.sin(math.tau * i / 10), z + (.036 if i % 2 == 0 else .013) * math.cos(math.tau * i / 10)) for i in range(10)], f, MAIN, .0055, (None, None))] # bezants with a star
    o += [strip(inset(P, .008), f, .011, 'Steel', .005, closed=True), rim(P, f, .008, 'Steel', thick=.012)] + studs(along_(P, 20, .009, .5), lambda x, z: f(x, z) + .004, .0055, 'Brass')
    return o + [pad(f, .012, [(-.19, .11), (.06, .11), (.06, -.10), (-.19, -.10)], 'Leather')] + hold(f, .012, iron='Steel', at=-.14) + sling(f, .012, .16, .22, .07)
@arm
def KiteShield():
    P = mirror(round_([(0, .42), (.10, .41), (.19, .368), (.247, .295), (.265, .20), (.252, .08), (.215, -.07), (.16, -.24), (.09, -.415), (.035, -.545), (0, -.580)], 3)); f = lambda x, z: TOP - .072 * (np.abs(x) / .265) ** 2 - .02 * ((z - .05) / .6) ** 2; c = (0, .14)
    o = [body(P, f, .012, MAIN, 'WoodOld', (.053, .09), angle=60), rim(P, f, .010, 'Iron', thick=.012), strip(inset(P, .030), f, .0085, TRIM, .003, closed=True)]
    # four curling arms go out from the boss, as on the shields of the Normans
    for sx in (1, -1):
        for way, L, z1 in ((1, .175, .165), (-1, .20, -.30)):
            t = np.linspace(0, 1, 10); x = sx * (.03 + (L - .045) * np.sin(t * 1.9) * (1 if way > 0 else .92 - .25 * t)); z = c[1] + way * .03 + (z1 - way * .03) * t * (1. if way < 0 else .82 + .1 * t); k = [.019 * (1 - .75 * q ** 2) for q in t]
            o += [strip(list(zip(x, z)), f, k, TRIM, .0035), decal(ring_(.017, .017, 10, (float(x[-1]) - sx * .012, float(z[-1]))), f, TRIM, .004, (None, None))]
    o += [decal([(0, -.27), (.022, -.33), (0, -.42), (-.022, -.33)], f, TRIM, .0035, (.03, None))] + bump(f, c, .062, .040, 'Iron', 18, .020, 8, .018) + studs(along_(P, 18, .012, .5), f, .0065, 'Iron')
    return o + batten(f, .012, .27, .20) + batten(f, .012, -.22, .12, nails=2) + [pad(f, .012, [(-.20, .11), (.055, .11), (.055, -.11), (-.20, -.11)])] + hold(f, .012) + sling(f, .012, .15, .215, .06)
@arm
def TowerShield():
    w = .30; k = .15; f = lambda x, z: TOP - .10 * np.clip((np.abs(x) - k) / (w - k), 0, 1); P = mirror([(0, .64), (.15, .60), (.235, .56), (.30, .49), (.30, -.50), (.24, -.55), (.15, -.565), (0, -.583)]); L = [((s * k, 0), (1, 0)) for s in (1, -1)] # three flat boards, the outer two lean back
    o = [body(P, f, .016, MAIN, 'WoodOak', (None, .30), L, lambda x, z: int(abs(x) > k), [TRIM], angle=12)]; Q = inset(P, .024)
    o += [strip(Q, f, .027, 'Steel', .007, .004, closed=True), rim(P, f, .0125, 'Steel', thick=.016)]
    for z in (.335, -.30): o.append(strip([(x, z) for x in (-.285, -k, k, .285)], f, .032, 'Steel', .0075, .004))
    for s in (1, -1): o.append(strip([(s * k, z) for z in np.linspace(-.55, .575, 3)], f, .012, 'Steel', .009, .010))
    o += studs([(s * x, z) for s in (1, -1) for z in (.335, -.30) for x in (.05, .115, .19, .262)] + along_(P, 26, .024, .5), lambda x, z: f(x, z) + .006, .0085, 'Iron')
    castle = mirror([(0, .165), (.022, .165), (.022, .20), (.052, .20), (.052, .165), (.074, .165), (.074, .20), (.10, .20), (.10, .11), (.078, .085), (.078, -.14), (.105, -.175), (.105, -.215), (.036, -.215), (.036, -.11), (.022, -.08), (0, -.068)])
    o += [decal(castle, f, TRIM, .004, (None, None)), decal([(.013, .02), (.013, .065), (0, .085), (-.013, .065), (-.013, .02)], f, MAIN, .0055, (None, None))]
    for z in (.40, -.36): o += batten(f, .016, z, .27, .028, .016)
    return o + [pad(f, .016, [(-.14, .11), (.06, .11), (.06, -.11), (-.14, -.11)], 'Leather')] + hold(f, .016, iron='Steel', at=-.13, reach=.062, wide=.028)
@arm
def Pavise():
    w = .25; b0, b1, up = .042, .068, .062; f = lambda x, z: TOP - .010 - .022 * (x / w) ** 2 + up * np.clip((b1 - np.abs(x)) / (b1 - b0), 0, 1); cell = .0625
    P = mirror([(0, .60), (b0, .60), (b1, .575)] + round_([(b1, .575), (.15, .57), (.215, .54), (.245, .48), (.25, .40)], 3)[1:] + [(.25, -.588), (b1, -.588), (b0, -.588), (0, -.588)]); L = [((s * x, 0), (1, 0)) for s in (1, -1) for x in (b0, b1, .1875)] + [((0, z), (0, 1)) for z in (.475, -.535)]
    o = [body(P, f, .013, MAIN, 'Linen', (None, .30), L, lambda x, z: int(abs(x) < b0), [TRIM], angle=20)]
    for i in range(9): # a border of squares, light and dark
        z = -.535 + i * .1122
        for s in (1, -1): o.append(decal([(s * .1875, z), (s * .243, z), (s * .243, z + .0561), (s * .1875, z + .0561)], f, TRIM, .003, (None, None)))
    for s in (1, -1):
        o.append(decal([(s * b1 * 1.03, -.59), (s * .128, -.59), (s * .128, -.535), (s * b1 * 1.03, -.535)], f, TRIM, .003, (None, None))); o.append(decal([(s * .1, .505), (s * .156, .500), (s * .150, .557), (s * .1, .562)], f, TRIM, .003, (None, None)))
        t = np.linspace(-.44, .41, 13); o.append(strip([(s * (.128 + .024 * math.sin(i * math.pi / 6)), z) for i, z in enumerate(np.linspace(-.44, .41, 37))], f, [.0008 if i in (0, 36) else .010 for i in range(37)], TRIM, .003)) # a winding ribbon with leaves
        for i in range(1, 12, 2): z = float(t[i]); m = math.sin(i * math.pi / 2); o.append(decal([(s * (.128 - .030 * m), z - .030), (s * (.128 - .008 * m), z), (s * (.128 - .030 * m), z + .030), (s * (.128 - .040 * m), z)], f, TRIM, .003, (None, None)))
    o += [decal([(0, .52), (.030, .44), (.012, .40), (.012, .13), (.030, .10), (.012, .07), (.012, -.42), (.030, -.46), (0, -.54), (-.030, -.46), (-.012, -.42), (-.012, .07), (-.030, .10), (-.012, .13), (-.012, .40), (-.030, .44)], f, MAIN, .003, (None, None))]
    foot = [(-.25, -.578), (-b1, -.578), (-b0, -.578), (b0, -.578), (b1, -.578), (.25, -.578)]; o += [strip(foot, f, .020, 'Iron', .005), rim(P, f, .0085, 'Leather', thick=.013)] + studs([(s * x, -.578) for s in (1, -1) for x in (.095, .16, .225)], lambda x, z: f(x, z) + .004, .007, 'Iron')
    h = lambda x, z: TOP - .012 - .022 * (x / w) ** 2 # behind: battens across the hollow keel, and the prop on its hinge
    o += batten(h, .013, .115, .225, .020, .014) + batten(h, .013, -.115, .225, .020, .014) + batten(h, .013, .40, .20, .020, .014)
    o += [board((.030, .020, .80), (.155, -.062, -.13), (1.5, 0, 0), 'WoodOak', 'z', .003, .001), board((.05, .016, .06), (.155, -.046, .30), (0, 0, 0), 'Iron', 'z', .002, 0), tube([(.128, -.062, .245), (.182, -.062, .245)], .008, 8, 'Iron'), *belt([(.13, -.04, -.32), (.132, -.074, -.32), (.178, -.074, -.32), (.18, -.045, -.32)], .010, 'Leather', across=(0, 0, 1))]
    return o + [tube([(0, -.030, .118), (0, FIST + .006, .10), (0, FIST, .06), (0, FIST, -.06), (0, FIST + .006, -.10), (0, -.030, -.118)], .0105, 8, 'LeatherDark')] + belt([(-.13, -.036, .115), (-.13, -.09, .085), (-.13, FIST - .050, .03), (-.13, FIST - .050, -.03), (-.13, -.09, -.085), (-.13, -.036, -.115)], .024)
@arm
def Scutum():
    w = .305; h = .52; f = lambda x, z: TOP - .5 + np.sqrt(np.maximum(0., .25 - np.asarray(x) ** 2)) # a piece of a barrel, half a meter in radius
    P = mirror([(0, h), (w - .02, h), (w, h - .02), (w, -h + .02), (w - .02, -h)] + [(0, -h)]); o = [body(P, f, .012, MAIN, 'WoodPale', (.047, .26), angle=50)]
    R = [(x, h) for x in np.linspace(-w + .02, w - .02, 13)] + [(w, z) for z in np.linspace(h - .02, -h + .02, 4)] + [(x, -h) for x in np.linspace(w - .02, -w + .02, 13)] + [(-w, z) for z in np.linspace(-h + .02, h - .02, 4)]; o += [rim(R, f, .0105, 'Brass', thick=.012)]
    for sz in (1, -1): # a bolt up and down, and wings to both sides
        o += [decal([(x, sz * z) for x, z in ((-.013, .12), (.030, .225), (.006, .222), (.036, .325), (.056, .318), (.012, .455), (-.036, .345), (-.012, .338), (-.040, .205), (-.016, .210), (-.034, .12))], f, TRIM, .003, (.03, None))]
        for sx in (1, -1):
            for x0, z0, x1, z1, L in ((.115, .040, .255, .085, .024), (.110, .075, .245, .195, .022), (.095, .105, .215, .300, .020), (.075, .130, .165, .385, .018)):
                t = np.linspace(0, 1, 6); o.append(strip([(sx * (x0 + (x1 - x0) * math.sin(q * 1.57)), sz * (z0 + (z1 - z0) * (1 - math.cos(q * 1.57)) * .55 + (z1 - z0) * q * .45)) for q in t], f, [L * k for k in (.45, .8, 1, .95, .65, .05)], TRIM, .003))
    o += [decal([(-.10, -.115), (.10, -.115), (.10, .115), (-.10, .115)], f, 'Brass', .005, (.05, None))] + bump(lambda x, z: f(x, z) + .003, (0, 0), .072, .060, 'Brass', 20, .012) + studs([(s * .085, z) for s in (1, -1) for z in (-.098, 0, .098)], lambda x, z: f(x, z) + .004, .0075, 'Iron')
    for z in (.36, -.36): o += batten(f, .012, z, .27, .018, .010, 'WoodOak')
    o += [strip([(x, z) for z in np.linspace(-.47, .47, 3)], lambda a, b: f(a, b) - .012, .016, 'WoodOak', .009, .002, -1) for x in (-.21, .21)]
    return o + hold(f, .012, 'WoodDark', 'Iron', at=-.15)
@arm
def Adarga():
    # two ovals of hide that grew together, with a notch above and below: the shield of the riders of Granada
    P = mirror(round_([(0, .275), (.045, .335), (.135, .365), (.225, .325), (.282, .21), (.298, .05), (.285, -.12), (.232, -.28), (.145, -.375), (.055, -.365), (0, -.285)], 3)); f = lambda x, z: TOP - .008 + .020 * np.sin(np.clip(np.abs(x) / .29, 0, 1) * math.pi) ** .8 - .035 * (np.abs(x) / .29) ** 3 - .012 * (z / .37) ** 2
    o = [body(P, f, .013, 'LeatherPale@holy', 'LeatherPale@holy', (.052, .085), angle=70), rim(P, f, .0095, 'Leather', thick=.013), strip([(0, z) for z in np.linspace(-.28, .27, 7)], f, .011, 'Leather', .004)]
    o += [strip([(-.016 if i % 2 else .016, z) for i, z in enumerate(np.linspace(-.262, .25, 15))], f, .0028, 'LeatherDark', .007)]
    for s in (1, -1): # stitched lines, and a mark of each side
        q = [(s * .150 + (x - .150) * s * .74, z * .76 - .002) for x, z in P[:P.index(min(P, key=lambda p: abs(p[0]) + (p[1] > 0)))] if x >= 0]; o.append(strip(q, f, .0045, 'Leather', .0035, closed=True))
        o += [strip(ring_(.052, .052, 16, (s * .150, .03)), f, .006, 'LeatherPale@crimson', .0035, closed=True), decal([(s * .150 + r * math.sin(a), .03 + r * math.cos(a)) for i in range(16) for r, a in [(.036 if i % 2 == 0 else .016, i / 16 * math.tau)]], f, 'LeatherPale@crimson', .0035, (None, None))]
    def tassel(x, z, L, m='Cloth@crimson'):
        y = float(f(x, z)); return [place(turned([(0, -.002), (.017, -.001), (.013, .006), (0, .008)], 10, 'Brass'), (x, y, z)), tube([(x, y + .006, z), (x * 1.01, y + .014, z - .022), (x * 1.01, y + .012, z - .05)], .0035, 5, 'Rope'), place(lathe([(0, .0), (.009, -.004), (.011, -.014), (.007, -.022), (.013, -.036), (.020, -L), (0, -L + .004)], 9, mat=m), (x * 1.01, y + .013, z - .045))]
    for x, z, L in ((-.075, -.075, .10), (.075, -.075, .10), (-.215, -.075, .10), (.215, -.075, .10)): o += tassel(x, z, L)
    for s in (1, -1): # and two long ones from the lowest places
        x, z = s * .15, -.368; y = float(f(x, z)) - .006; o += [tube([(x, y, z), (x, y, z - .035)], .004, 5, 'Rope'), lathe([(0, .0), (.010, -.004), (.012, -.014), (.008, -.022), (.014, -.036), (.022, -.13), (0, -.125)], 9, (x, y, z - .028), mat='Cloth@crimson')]
    return o + [pad(f, .013, [(-.19, .09), (.05, .09), (.05, -.09), (-.19, -.09)], 'LeatherPale@crimson', .008)] + hold(f, .013, 'Leather', 'Brass', 'Leather', -.14)

# ---- Of wood, wicker and metal -----------------------------------------------------------------------------------------------------
@arm
def WoodenShield():
    f = lambda x, z: TOP + 0 * x; o = []; x = -.265; rows = [(.105, .285, -.33, .03, -.012), (.112, .345, -.365, -.022, .02), (.100, .31, -.395, .018, .0), (.108, .37, -.35, .0, -.03), (.098, .27, -.375, -.035, .018)]
    for i, (w, up, low, a, b) in enumerate(rows): # boards from a barn, as they came
        P = [(x + .002, low + a * .4), (x + w * .45, low + b * .3 - .006), (x + w - .002, low - a * .4), (x + w - .002, up - b), (x + w * .55, up + a * .3), (x + .002, up + b)]
        if i == 3: P[3:6] = [(x + w - .002, up - .05), (x + w * .72, up - .035), (x + w * .60, up - .135), (x + w * .50, up + .004), (x + .002, up - .012)] # split
        if i == 1: P[0:3] = [(x + .002, low + .03), (x + w * .30, low - .005), (x + w * .42, low + .10), (x + w * .55, low + .02), (x + w - .002, low + .012)]
        d = (.0, .006, .001, .005, .0)[i]; m = ('WoodOld', 'WoodOak', 'WoodOld', 'WoodPale', 'WoodOld')[i]; q = body(P, lambda x, z, d=d: f(x, z) + d, .020, m, m, (None, .24), angle=20); o.append(place(q, turn=(0, (-.7, .5, -.2, .6, -.9)[i], 0))); x += w
    for z, t in ((.195, 1.6), (-.215, -2.2)): o += [board((.56, .020, .062), (-.003, .011, z), (0, t, 0), 'WoodDark', 'x', .004, .003)] + [rivet((q, .021, z - math.tan(math.radians(t)) * q + (.012 if i % 2 else -.012)), (0, 1, 0), .009, 'IronRust') for i, q in enumerate((-.215, -.205, -.10, -.09, .005, .015, .11, .12, .215, .225))]
    o += [board((.54, .018, .055), (0, -.032, .20), (0, 1.6, 0), 'WoodOld', 'x', .004, .003), board((.54, .018, .055), (0, -.032, -.21), (0, -2, 0), 'WoodOld', 'x', .004, .003), board((.030, .024, .36), (0, FIST, 0), (0, 0, 0), 'WoodOak', 'z', .008, .002)] + [board((.045, .040, .045), (0, -.050, z), (0, 0, 0), 'WoodDark', 'z', .004, .002) for z in (.165, -.165)]
    return o + [tube(curve([(-.15, -.022, .085), (-.152, -.075, .078), (-.15, -.114, .035), (-.153, -.114, -.035), (-.15, -.075, -.078), (-.15, -.022, -.085)], 3), .009, 6, 'Rope'), tube(curve([(-.168, -.022, .08), (-.17, -.072, .074), (-.169, -.112, .033), (-.17, -.112, -.037), (-.169, -.073, -.075), (-.17, -.022, -.08)], 3), .009, 6, 'Rope')]
@arm
def WickerShield():
    # a pelta, the half moon that the peltasts of Thrace wove of willow
    rx, rz, cz, bx, bz = .33, .345, -.015, .240, .385; inside = lambda x, z: (x / rx) ** 2 + ((z - cz) / rz) ** 2 < 1 and math.hypot(x, z - bz) > bx; f = dish(rx, rz, .055, TOP - .004); hit = [z for z in np.linspace(.1, .4, 600) if not inside(.0, z)][0]
    e = [(rx * math.sin(a), cz + rz * math.cos(a)) for a in np.linspace(0, math.pi, 200)]; e = [p for p in e if math.hypot(p[0], p[1] - bz) > bx]; a0 = math.atan2(e[0][0], bz - e[0][1]); arc = [(bx * math.sin(a), bz - bx * math.cos(a)) for a in np.linspace(0, a0, 9)]
    half = arc[:-1] + [e[0]] + e[8::8]; P = mirror(half); P = [p for i, p in enumerate(P) if math.dist(p, P[i - 1]) > .004]; o = []; gap = .0465; xs = [gap * i for i in range(-6, 7)]
    for x in xs: # upright rods
        z = [q for q in np.linspace(-.40, .40, 400) if inside(x, q)]; o.append(tube([(x, float(f(x, q)), q) for q in np.linspace(z[0], z[-1], 6)], .0065, 5, 'WoodOak'))
    n = 21; dz = 2 * rz / n
    for i in range(n): # and withies woven around them
        z = cz - rz + dz * (i + .5); ok = [q for q in np.linspace(-rx, rx, 700) if inside(q, z)]; runs = [ok[:1]] if ok else []
        for a, b in zip(ok, ok[1:]):
            if b - a > .01: runs.append([b])
            else: runs[-1].append(b)
        for r in runs:
            q = [r[0]] + [x for x in xs if r[0] + .012 < x < r[-1] - .012] + [r[-1]]
            if len(q) < 3: q = [r[0], (r[0] + r[-1]) / 2, r[-1]]
            s = [0 if x in (r[0], r[-1]) else (1 if (round(x / gap) + i) % 2 else -1) for x in q]; c = [(x, float(f(x, z)) + .0095 * k, z) for x, k in zip(q, s)]; t = tube(c, dz * .57, 5, 'WoodRed' if i in (6, 7, 11, 12) else 'WoodPale', angle=50); v = co(t); y = np.repeat([p[1] for p in c], 5); v[:, 1] = y + (v[:, 1] - y) * .52; o.append(put(t, v)); grain_uv(t, 'x')
    Q = along_(P, 76); o += [tube([(x, float(f(x, z)), z) for x, z in Q], [.0185 if i % 2 else .0145 for i in range(76)], 5, 'WoodPale', closed=True, angle=30)]
    for s in (1, -1): x, z = s * e[0][0], e[0][1]; o += [tube([(x - s * .02, float(f(x, z)), z - .035), (x - s * .001, float(f(x, z)), z + .004)], [.024, .021], 8, 'Leather')]
    b = lambda x, z: f(x, z) + .004; return o + [pad(f, .013, [(-.19, .085), (.05, .085), (.05, -.085), (-.19, -.085)], 'LeatherPale')] + hold(b, .016, 'Rope', 'LeatherDark', 'Leather', -.14)
@arm
def IronRimmedShield():
    rx, rz = .285, .445; f = lambda x, z: TOP - .05 * (x / rx) ** 2 - .02 * (z / rz) ** 2; P = ring_(rx, rz, 40); o = planks(P, f, [-.17, -.055, .06, .175], front='WoodOak', back='WoodOak', step=(.06, .15), thick=.013, uneven=.0018)
    o += [strip(inset(P, .026), f, .030, 'Iron', .007, .004, closed=True), strip(inset(P, .020), lambda x, z: f(x, z) - .013, .022, 'Iron', .004, .003, -1, closed=True), rim(P, f, .0125, 'Iron', thick=.013)] + studs(along_(P, 24, .028), lambda x, z: f(x, z) + .006, .0085, 'Steel')
    o += bump(f, (0, 0), .070, .030, 'Iron', 18, .024, 8, .035) + [strip([(0, s * z) for z in (.10, .17, .235, .27)], f, [.013, .009, .020, .0008], 'Iron', .005) for s in (1, -1)] + studs([(0, .15), (0, -.15), (0, .232), (0, -.232)], lambda x, z: f(x, z) + .004, .006, 'Steel')
    for z in (.27, -.27): o += batten(f, .013, z, .20, .022, .012)
    return o + hold(f, .013, at=-.15)
@arm
def ReinforcedShield():
    # an old painted shield, broken at one shoulder and mended with whatever iron the smith had
    f = trough(.25, .045); hole = [(-.255, .13), (-.205, .155), (-.175, .215), (-.115, .225), (-.09, .335)]; P = [(.25, .335)] + round_([(.25, .335), (.25, .02), (.235, -.13), (.18, -.265), (.095, -.345), (0, -.372), (-.095, -.345), (-.18, -.265), (-.235, -.13), (-.25, .02), (-.25, .13)], 2)[1:-1] + [(-.25, .13), *hole[1:]]
    o = [body(P, f, .014, MAIN, 'WoodOld', (.055, .12), [((0, 0), (1, 0))], lambda x, z: int(x > 0), [TRIM], side='WoodPale'), rim(P[:P.index((-.25, .13)) + 1], f, .009, 'IronRust', False, .014)]
    for z, w, m in ((.255, .026, 'Iron'), (.045, .032, 'Iron'), (-.165, .028, 'Iron')):
        r = .262 if z > 0 else .232; x = np.linspace(-r, r, 9); o += [strip([(q, z + (.012 * q / r if z > .2 else 0)) for q in x], f, w, m, .009, .004, along='x')]
        for s in (1, -1): y = float(f(r, z)); o += [board((.012, .034, w * 1.9), (s * (r - .002), y - .006, z + (.012 * s if z > .2 else 0)), (0, 0, 0), m, 'z', .002, 0)] # their ends are bent around the rim
        o += [rivet((q, float(f(q, z)) + .009, z + (.012 * q / r if z > .2 else 0)), (0, 1, 0), .0125, 'Steel') for q in np.linspace(-r + .035, r - .035, 5)]
    o += [strip([(0, z) for z in np.linspace(.345, -.38, 6)], f, .030, 'Iron', .013, .004)] + studs([(0, z) for z in (.31, .15, -.06, -.265, -.345)], lambda x, z: f(x, z) + .012, .0125, 'Steel')
    o += [decal([(-.235, .175), (-.10, .185), (-.085, .31), (-.150, .352), (-.245, .325)], f, 'Steel', .006, (.05, None), sink=.012), decal([(.10, -.045), (.205, -.065), (.19, -.115), (.115, -.12)], f, 'Copper', .005, (.05, None))] + studs([(-.222, .195), (-.12, .20), (-.105, .30), (-.152, .335), (-.23, .312)], lambda x, z: f(x, z) + .005, .008, 'Iron') + studs([(.115, -.058), (.19, -.073), (.178, -.105), (.128, -.108)], lambda x, z: f(x, z) + .004, .006, 'Brass')
    return o + batten(f, .014, .20, .21, x0=-.16) + batten(f, .014, -.19, .19) + hold(f, .014, at=-.15)
@arm
def SteelPlatedShield():
    # five plates over one another, each with a ridge, as the tail of a crayfish
    f0 = lambda x, z: TOP - .012 - .075 * np.abs(x) / .27; rows = [(.40, .235, .265, .20), (.235, .262, .272, .05), (.085, .255, .255, -.10), (-.065, .235, .222, -.25), (-.215, .195, .06, -.47)]; o = []
    for i, (up, a, b, low) in enumerate(rows):
        lift = .012 - .0025 * i; tip = .040 if i < 4 else .0; f = lambda x, z, u=up, l=low, k=lift: f0(x, z) + k * .3 + .010 * (u - z) / (u - l) + .004
        P = mirror([(0, up + (.045 if i == 0 else 0)), (a * .62, up + (.012 if i == 0 else 0)), (a, up - (.035 if i == 0 else 0)), (b, low + .02), (b - .018, low), (b * .45, low - tip * .5), (0, low - tip - (.02 if i == 4 else 0))]); o += [body(P, f, .0055, 'Steel', 'Steel', (None, None), [((0, 0), (1, 0))], angle=8), strip([(0, up + (.038 if i == 0 else -.004)), (0, low - tip + (.004 if i < 4 else -.008))], f, [.013, .013 if i < 4 else .004], 'Steel@black', .008, .001, flat=.25)]
        if i < 4: e = [(-b + .02, low + .009), (-b * .45, low - tip * .5 + .010), (0, low - tip + .010), (b * .45, low - tip * .5 + .010), (b - .02, low + .009)]; o += [strip(e, f, .0085, 'Brass', .0035)]
        o += studs([(s * (a - (.030 if i < 4 else .075)), up - (.055 if i else .07)) for s in (1, -1)], f, .010, 'Brass') + (studs([(s * .11, up - .05) for s in (1, -1)], f, .007, 'Brass') if i < 4 else [])
    o += [rim([(0, .447), (.146, .413), (.233, .368)], lambda x, z: f0(x, z) + .007, .007, 'Steel', False), rim([(0, .447), (-.146, .413), (-.233, .368)], lambda x, z: f0(x, z) + .007, .007, 'Steel', False)]
    q = lambda x, z: f0(x, z) + .001; o += [strip([(s * .16, z) for z in np.linspace(.35, -.215, 5)], q, .018, 'LeatherDark', .007, .006, -1) for s in (1, -1)] + studs([(s * .16, z) for s in (1, -1) for z in (.33, .19, .11, -.08, -.195)], lambda x, z: q(x, z) - .006, .007, 'Brass', -1)
    return o + hold(q, .003, 'LeatherDark', 'Steel', at=-.135)
@arm
def BronzeShield():
    # long, with a waist and three roundels, as the one that lay in the Thames at Battersea
    P = mirror(round_([(0, .50), (.075, .488), (.145, .445), (.185, .37), (.190, .27), (.172, .14), (.166, 0), (.172, -.14), (.190, -.27), (.185, -.37), (.145, -.445), (.075, -.488), (0, -.50)], 2)); f = lambda x, z: TOP - .030 * (x / .19) ** 2
    o = [body(P, f, .008, 'Bronze', 'Bronze', (.063, .125), angle=60), rim(P, f, .0085, 'Brass', thick=.008), strip(inset(P, .022), f, .0045, 'Brass', .004, closed=True)]
    def round3(z, r, high):
        q = [strip(ring_(r, r, 28, (0, z)), f, .0075, 'Brass', .010, .004, closed=True), strip(ring_(r * .62, r * .62, 20, (0, z)), f, .005, 'Brass', .007, closed=True)] + bump(f, (0, z), r * .36, high, 'Bronze', 14)
        for i in range(8): a = math.tau * (i + .5) / 8; q += [rivet((r * .81 * math.sin(a), float(f(r * .8 * math.sin(a), z)) + .001, z + r * .81 * math.cos(a)), (0, 1, 0), r * .115, 'Glass@crimson')]
        return q + [rivet((0, TOP + .002 + high, z), (0, 1, 0), r * .15, 'Glass@crimson')]
    o += round3(0, .135, .038) + round3(.335, .092, .022) + round3(-.335, .092, .022)
    for sz in (1, -1): # scrolls between them, that are palm leaves and faces at once
        for sx in (1, -1): t = np.linspace(0, 1, 9); o += [strip([(sx * (.018 + .085 * math.sin(q * 3.6) * (1 - .25 * q)), sz * (.148 + .085 * q - .030 * max(0, q - .7) * 3)) for q in t], f, [.004 + .009 * math.sin(math.pi * min(1, q + .1)) for q in t], 'Brass', .006)] + [rivet((sx * .125, float(f(.125, 0)), sz * .19), (0, 1, 0), .010, 'Glass@crimson')]
        o += [strip([(0, sz * z) for z in (.145, .19, .238)], f, [.010, .014, .003], 'Brass', .007, flat=.4)]
    for z in (.25, -.25): o += batten(f, .008, z, .15, .016, .008, 'WoodDark', 2)
    return o + [pad(f, .008, [(-.155, .10), (.05, .10), (.05, -.10), (-.155, -.10)], 'Leather')] + hold(f, .008, 'Leather', 'Brass', 'Leather', -.115)

# ---- Of an inventor, a dragon and a wizard ---------------------------------------------------------------------------------------------
@arm
def RiotShield():
    w, h = .29, .56; f = trough(w, .06); P = mirror([(0, h), (.21, h), (.27, h - .025), (w, h - .085), (w, -h + .085), (.27, -h + .025), (.21, -h), (0, -h)]); slit = (.205, .335); L = [((s * .215, 0), (1, 0)) for s in (1, -1)] + [((0, z), (0, 1)) for z in slit]
    o = [body(P, f, .008, 'Steel', 'Steel', (.0725, None), L, lambda x, z: None if abs(x) < .215 and slit[0] < z < slit[1] else 0, side='Iron', angle=50)]
    o += [body([(-.225, slit[0] - .01), (.225, slit[0] - .01), (.225, slit[1] + .01), (-.225, slit[1] + .01)], lambda x, z: f(x, z) - .002, .006, 'Glass@frost', 'Glass@frost', (.0725, None), angle=50)] # the pane sits in the slit
    R = [(x, h) for x in np.linspace(.21, -.21, 7)] + [(-.27, h - .025), (-w, h - .085), (-w, -h + .085), (-.27, -h + .025)] + [(x, -h) for x in np.linspace(-.21, .21, 7)] + [(.27, -h + .025), (w, -h + .085), (w, h - .085), (.27, h - .025)]
    o += [strip(inset(R, .020), f, .022, 'Iron', .007, .004, closed=True), rim(R, f, .011, 'Iron', thick=.008)]
    W = [(x, slit[1] + .012) for x in np.linspace(-.228, .228, 7)] + [(x, slit[0] - .012) for x in np.linspace(.228, -.228, 7)]; o += [strip(W, f, .013, 'Brass', .009, .006, closed=True), strip(W, lambda x, z: f(x, z) - .008, .012, 'Brass', .004, .003, -1, closed=True)] + [strip([(x, slit[0] - .01), (x, slit[1] + .01)], f, .006, 'Brass', .008, .006) for x in (-.075, .075)]
    for z in (.08, -.20): o += [strip([(x, z) for x in np.linspace(-.265, .265, 7)], f, .022, 'Iron', .007, .004, along='x')] + studs([(x, z) for x in np.linspace(-.235, .235, 7)], lambda x, z: f(x, z) + .006, .009, 'Brass')
    o += [strip([(s * x, -.060 + x * .47) for x in np.linspace(-.25, .25, 8)], f, .013, 'Iron', .0055 + .001 * s) for s in (1, -1)] + [rivet((0, float(f(0, 0)) + .006, -.060), (0, 1, 0), .018, 'Brass')]
    o += studs(along_(P, 24, .021, .5), lambda x, z: f(x, z) + .006, .008, 'Brass')
    # a shutter over the slit, on hinges, held up by a wing nut
    v = lambda x, z: f(x, z) + .020 + (z - .37) * .30; o += [body([(-.20, .372), (.20, .372), (.20, .475), (.175, .50), (-.175, .50), (-.20, .475)], v, .006, 'Iron', 'Iron', (.066, None), angle=50), tube([(x, float(f(x, 0)) + .016, .372) for x in np.linspace(-.205, .205, 7)], .0095, 8, 'Brass')] + [strip([(x, .378), (x, .47)], v, .012, 'Brass', .004) for x in (-.13, .13)]
    o += [tube([(0, float(f(0, 0)) + .002, .515), (0, float(f(0, 0)) + .066, .515)], .006, 8, 'Brass'), disc(.011, .006, 'Brass', 10, (-.012, float(f(0, 0)) + .064, .515)), disc(.011, .006, 'Brass', 10, (.012, float(f(0, 0)) + .064, .515))]
    # below: a round plate with the head of a great screw, and iron feet
    o += [place(turned([(0, .0), (.070, .0), (.070, .010), (.060, .014), (.052, .009), (0, .012)], 20, 'Brass'), (0, float(f(0, 0)), -.365)), strip([(-.03, -.365), (.03, -.365)], lambda x, z: 0 * x + float(f(0, 0)) + .012, .007, 'Iron', .004), strip([(0, -.395), (0, -.335)], lambda x, z: 0 * x + float(f(0, 0)) + .012, .007, 'Iron', .005)] + studs([(.061 * math.cos(a), -.365 + .061 * math.sin(a)) for a in np.linspace(0, math.tau, 8, False)], lambda x, z: 0 * x + float(f(0, 0)) + .013, .005, 'Iron')
    o += [board((.06, .055, .022), (s * .17, float(f(.17, 0)) - .012, -h - .004), (0, 0, 0), 'Iron', 'x', .004, 0) for s in (1, -1)]
    return o + [pad(f, .008, [(-.19, .09), (.05, .09), (.05, -.09), (-.19, -.09)], 'Leather')] + batten(f, .008, .145, .25, .014, .010, 'Iron') + batten(f, .008, -.30, .25, .014, .010, 'Iron') + hold(f, .008, 'LeatherDark', 'Brass', 'Leather', -.145)
@arm
def DragonScaleShield():
    H = round_([(0, .345), (.09, .375), (.185, .365), (.245, .28), (.255, .14), (.235, -.03), (.185, -.21), (.105, -.38), (0, -.52)], 3); P = mirror(H); f = lambda x, z: TOP - .010 - .070 * (np.abs(x) / .255) ** 2 - .025 * ((z + .02) / .5) ** 2; o = [body(P, f, .012, 'LeatherDark', 'LeatherDark', (.06, .10), angle=60)]
    half = lambda z: float(np.interp(z, [p[1] for p in H[::-1] if p[1] <= .28] + [.35], [p[0] for p in H[::-1] if p[1] <= .28] + [.20]))
    def scale(x, z, w, L, lift, m, a=0.):
        s = [(-.36, 0), (-.5, .42), (-.34, .74), (0, 1.0), (.34, .74), (.5, .42), (.36, 0)]; ca, sa = math.cos(a), math.sin(a); at = lambda u, v: (x + (u * w) * ca + v * L * sa, z - v * L * ca + (u * w) * sa); y = lambda q, v, k=0: float(f(*q)) + .002 + lift * (.25 + .75 * v) + k
        V = []; F = []
        for u, v in s: q = at(u, v); V.append((q[0], y(q, v), q[1]))
        q0, q1, q2 = at(0, 0), at(0, .45), at(0, .80); V += [(q0[0], y(q0, 0, .006), q0[1]), (q1[0], y(q1, .45, .017), q1[1]), (q2[0], y(q2, .8, .011), q2[1])]; n = len(V); b = [(a_, c_ - .010, d_) for a_, c_, d_ in V[:7]]; V += b
        F = [(0, 7, 8, 1), (1, 8, 9, 2), (2, 9, 3), (3, 9, 4), (4, 9, 8, 5), (5, 8, 7, 6), (0, 6, 7)] + [(i, i + 1, n + i + 1, n + i) for i in range(6)] + [(6, 0, n, n + 6), tuple(range(n, n + 7))]
        return finish(new('scale', V, F, m), 'z', 8)
    z = -.40; row = 0
    while z < .40: # from the lowest up, each row over the one below
        w = half(min(z - .03, .30)); size = .112; n = max(1, int((2 * w + .01) / size) + 1); n += (n + row) % 2; xs = (np.arange(n) - (n - 1) / 2) * size
        for x in xs:
            if abs(x) > w + .012: continue
            e = abs(x) > w - .055; o.append(scale(float(x), z + .012 * math.cos(x * 9), size * 1.10, .142, .015, 'Horn@crimson' if not e else 'Horn@black', .30 * x / .25))
        z += .0735; row += 1
    for s in (1, -1): # two horns above, and claws down both sides
        X, Z = s * .185, .355; y = float(f(X, Z)); o += [claw([(X - s * .035, y - .010, Z - .055), (X + s * .012, y - .004, Z + .040), (X + s * .070, y + .002, Z + .120), (X + s * .068, y + .030, Z + .205), (X + s * .030, y + .055, Z + .262)], .031, 'Bone', 8, 3)] + [tube([(X - s * .040, y - .011, Z - .064), (X + s * .000, y - .006, Z + .020)], [.038, .034], 9, 'Horn@black')]
        for zz in (.19, .03, -.13, -.28): x = half(zz); y = float(f(x, zz)); o += [claw([(s * (x - .040), y + .038, zz + .020), (s * (x + .010), y + .024, zz + .012), (s * (x + .058), y + .004, zz - .018), (s * (x + .082), y - .012, zz - .062)], .021, 'Bone', 7, 2)]
    o += [claw([(0, float(f(0, -.47)) + .020, -.43), (0, float(f(0, -.5)) + .018, -.50), (0, float(f(0, -.52)) + .004, -.585)], .026, 'Bone', 7, 3)]
    return o + [rim(P, f, .009, 'Leather', thick=.012), pad(f, .012, [(-.18, .10), (.05, .10), (.05, -.10), (-.18, -.10)], 'Hide@crimson')] + hold(f, .012, 'LeatherDark', 'Bone', 'LeatherDark', -.14)
@arm
def EnergyShield():
    w, h = .255, .47; P = [(0, h), (w, h * .46), (w, -h * .46), (0, -h), (-w, -h * .46), (-w, h * .46)]; f = lambda x, z: .032 - .026 * np.maximum(np.abs(x) / w, (np.abs(z) + np.abs(x) / w * h * .54) / h)
    o = [body(P, f, .006, 'CrystalClear@arcane', 'CrystalClear@arcane', (None, None), [((0, 0), (1, 0)), ((0, 0), (h * .46, -w)), ((0, 0), (h * .46, w))], angle=5)] # a thin pane of six fields
    o += [tube([(x, float(f(x, z)) - .003, z) for x, z in inset(P, -.003)], .0065, 6, 'Glow@arcane', closed=True)]
    o += [strip([np.array(p) * k for p in [P[i], P[(i + 1) % 6]]], f, .0022, 'Glow@arcane', .0012, .001) for k in (.40, .70) for i in range(6)] # lines of light within
    # the metal: a hub, six thin arms that hold the pane at its corners, and a sleeve for the forearm
    b = lambda x, z: f(x, z) - .006
    for x, z in P:
        p = np.array([x, z]); u = p / np.linalg.norm(p); L = [p * k for k in (.10, .45, .80, .955)]; o += [strip(L, b, [.013, .008, .006, .011], 'Steel@black', .010, .001, -1), strip([p - u * .030, p + u * .010], lambda a, c: f(a, c), [.006, .013], 'Steel', .007, .002), tube([tuple([*(p + u * .006)][:1]) + (float(f(x, z)) + .006, float((p + u * .006)[1])), (float((p + u * .006)[0]), float(f(x, z)) - .016, float((p + u * .006)[1]))], .0105, 6, 'Steel')]
    o += [place(turned([(0, -.018), (.045, -.016), (.050, -.008), (.050, -.004), (0, -.004)], 12, 'Steel@black', 20), (0, .030, 0)), place(turned([(0, .0), (.046, .0), (.046, .006), (.036, .013), (.028, .013), (.024, .007), (0, .007)], 12, 'Steel', 20), (0, .028, 0)), place(turned([(0, .0), (.022, .0), (.021, .008), (.010, .015), (0, .016)], 6, 'CrystalClear@arcane', 10), (0, .034, 0)), tube([(.0255 * math.cos(a), .0405, .0255 * math.sin(a)) for a in np.linspace(0, math.tau, 18, False)], .0032, 5, 'Glow@arcane', closed=True)]
    # the forearm lies in a half pipe of steel behind the pane
    A = np.radians(np.linspace(-68, 68, 7)); y0 = FIST; Rr = .056; xs = [-.075, -.115, -.19, -.235]; V = []; F = []; n = len(A)
    for t in (0, .005):
        for x, k in zip(xs, (.86, 1, 1.08, .96)): V += [(x, y0 + (Rr * k - t) * math.cos(a), (Rr * k - t) * math.sin(a)) for a in A]
    m = len(xs); I = lambda t, i, j: t * m * n + i * n + j
    for i in range(m - 1): F += [q for j in range(n - 1) for q in ((I(0, i, j), I(0, i, j + 1), I(0, i + 1, j + 1), I(0, i + 1, j)), (I(1, i, j), I(1, i + 1, j), I(1, i + 1, j + 1), I(1, i, j + 1)))] + [(I(0, i, j), I(0, i + 1, j), I(1, i + 1, j), I(1, i, j)) for j in (0, n - 1)]
    F += [(I(0, i, j), I(0, i, j + 1), I(1, i, j + 1), I(1, i, j)) for i in (0, m - 1) for j in range(n - 1)]; o += [finish(new('sleeve', V, F, 'Steel@black'), 'x', 30)]
    for x in (-.115, -.19): o += belt([(x, y0 + .018, .054), (x, y0 - .020, .054), (x, y0 - .050, .026), (x, y0 - .050, -.026), (x, y0 - .020, -.054), (x, y0 + .018, -.054)], .011, 'LeatherDark', .005)
    o += [strip([(-.02, 0), (-.10, 0), (-.215, 0)], lambda x, z: 0 * x - .003, [.016, .022, .016], 'Steel@black', .004, .008)]
    o += [tube([(-.09, y0 + .034, s * .0445), (-.215, y0 + .038, s * .0465)], .0035, 5, 'Glow@arcane') for s in (1, -1)]
    return o + [tube(curve([(0, .012, .050), (0, FIST + .012, .056), (0, FIST, .040), (0, FIST, 0), (0, FIST, -.040), (0, FIST + .012, -.056), (0, .012, -.050)], 2), .0095, 8, 'LeatherDark')] + [tube([(0, .012, s * .02), (0, .012, s * .060)], .011, 6, 'Steel@black') for s in (1, -1)]

run()
