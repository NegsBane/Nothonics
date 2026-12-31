"""What people hold: tools for the scripts Arms_*.py, which make one model for each weapon and each shield, Arms/<Name>_1.

How a thing lies in the file, so that it lies right in a hand (medieval::Armory):
- A WEAPON: the middle of the fist that holds it is the origin. It goes along +y, its edges up and down (z), its flat sides
  look to x. A blade with one edge has it at the bottom (-z): that side strikes first. The fist takes y from -.05 to .05: there
  it is no thicker than 34 mm. With two hands the other fist is at SECOND[class] (further back, -y).
- A BOW: held at the origin; its limbs go along +y and -y, the string is toward +z (toward whoever shoots).
- A CROSSBOW: held at the origin, which is under the middle of its stock; +y is its upper side, the butt is toward +z, the
  bolt flies toward -z, and its bow lies across, along x.
- A SHIELD: the fist is .062 behind the origin (-y), the front looks to +y, up is z. What is large may reach .60 below the
  origin and .66 above it, no more: it would go through the ground. Straps and grip are at the back, for a left arm.
- All of it is one node (weld), 600 to 5,000 triangles, in real sizes. Colors that the game may choose: `WoodPainted@main` for the
  painted front of a shield, `Glow@glow` for what shines by magic.
Look at everything with: bl.sh Arms_show.py out.png Longsword KiteShield …"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *

SECOND = {'greatsword': -.17, 'hammer': -.20, 'spear': -.42, 'staff': -.36}
MADE = {}
def arm(f):
    """Marks a function that returns the pieces of one thing; its name is that of the model."""
    MADE[f.__name__] = f; return f
def weld(name, parts, **s):
    parts = [p for p in parts if p]; o = join(parts, name); act(o); export(f'Arms/{name}_1', [o], ground=False, reach=.25, floor=.42, **s)
def run():
    """bl.sh Arms_x.py [Name …]: all of a script, or those whose names begin so."""
    for i, (n, f) in enumerate(MADE.items()):
        if ARGS and not any(n.startswith(a) for a in ARGS): continue
        reset(100 + i); weld(n, f())

# ---- Along y ---------------------------------------------------------------------------------------------------------
def rod(prof, sides=14, mat='WoodDark', flat=1., angle=40, at=(0, 0, 0)):
    """Something turned around the y axis: prof has (radius, y). flat: how thick it is along x beside z."""
    o = lathe(prof, sides, mat=mat, angle=angle); o.data.transform(Matrix.Rotation(-math.pi / 2, 4, 'X')); c = co(o); c[:, 0] *= flat; put(o, c + np.array(at)); return o
def disc(r, thick, mat='Steel', sides=20, at=(0, 0, 0), dome=.0, hole=0.):
    """A round plate that looks to x."""
    h = thick / 2; p = [(hole, -h - dome), (r * .72, -h - dome * .5), (r * .95, -h), (r, -h * .5), (r, h * .5), (r * .95, h), (r * .72, h + dome * .5), (hole, h + dome)]; o = lathe(p + ([p[0]] if hole else []), sides, mat=mat); o.data.transform(Matrix.Rotation(math.pi / 2, 4, 'Y')); return place(o, at)
def blade(line, edges='both', fuller=None, mat='Steel', ridge=True, name='blade'):
    """A blade through these places: line has (y, top z, bottom z, half its thickness). edges: 'both', 'low' (a back at the top) or 'none'.
    fuller: (from y, to y, how much of its width, how deep of its thickness), a groove along the middle. A row whose top is its bottom ends in a point."""
    L = np.array(line, float); V = []; n = len(L)
    for y, a, b, t in L:
        w = a - b; d = 0.
        if fuller and fuller[0] <= y <= fuller[1]: d = fuller[3]
        fw = fuller[2] / 2 if fuller else .1
        if edges == 'both': s = [(0, 0), (.24, .62 if ridge else .95), (.5 - fw, 1), (.5, 1 - d), (.5 + fw, 1), (.76, .62 if ridge else .95), (1, 0)]
        elif edges == 'low': s = [(0, .55), (.06, 1), (.40 - fw, 1), (.40, 1 - d), (.40 + fw, 1), (.70, .8), (1, 0)]
        else: s = [(0, .6), (.08, 1), (.5 - fw, 1), (.5, 1 - d), (.5 + fw, 1), (.92, 1), (1, .6)]
        right = [(t * k, y, a - w * f) for f, k in s]; V += right + [(-x, q, z) for x, q, z in right[::-1]]
    m = 14; F = [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for i in range(n - 1) for j in range(m)] + [tuple(range(m))[::-1], tuple(range((n - 1) * m, n * m))]
    o = new(name, V, F, mat); return clean(o, along='y', angle=3.) # every facet and the groove are seen
def clean(o, along='y', angle=30):
    act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=.00025); bpy.ops.mesh.dissolve_degenerate(threshold=.0001); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT'); grain_uv(o, along); return soften(o, angle)
def straight(y0, y1, w0, w1, t0, t1, point=.12, n=7, sharp=1.):
    """The lines of a straight blade: half widths and half thicknesses at its beginning and before its point, which is so long."""
    y = np.linspace(y0, y1 - point, n); k = (y - y0) / (y1 - point - y0); w = w0 + (w1 - w0) * k; t = t0 + (t1 - t0) * k; rows = [(a, b, -b, c) for a, b, c in zip(y, w, t)]
    for f in (.35, .65, .88): rows.append((y1 - point * (1 - f), w1 * (1 - f ** (1.6 * sharp)), -w1 * (1 - f ** (1.6 * sharp)), t1 * (1 - .55 * f)))
    return rows + [(y1, .0004, -.0004, .0004)]
def curved(rows, bend, start=0., power=2.):
    """The same bent upward (bend > 0: the edge at the bottom is the outer side) by so much at its point."""
    L = np.array(rows, float); y0 = start; y1 = L[-1, 0]; k = np.clip((L[:, 0] - y0) / (y1 - y0), 0, 1) ** power * bend; L[:, 1] += k; L[:, 2] += k; return L
def plate(outline, thick, mat='Steel', edge=.0, along='y', bevel=.0012, name='plate'):
    """A flat shape cut from a sheet: outline has (y, z), thick along x. edge: so far inward it gets thinner toward its rim, as an axe does."""
    P = np.array(outline, float); n = len(P); area = sum(P[i - 1, 0] * P[i, 1] - P[i, 0] * P[i - 1, 1] for i in range(n)); P = P if area > 0 else P[::-1]; bm = bmesh.new(); h = thick / 2
    if edge:
        A = P - np.roll(P, 1, 0); B = np.roll(P, -1, 0) - P; N = np.stack([-(A[:, 1] / np.linalg.norm(A, axis=1) + B[:, 1] / np.linalg.norm(B, axis=1)), A[:, 0] / np.linalg.norm(A, axis=1) + B[:, 0] / np.linalg.norm(B, axis=1)], 1); N /= np.maximum(np.linalg.norm(N, axis=1), 1e-6)[:, None]; Q = P + N * edge
        r = [[bm.verts.new((x, *p)) for p in S] for x, S in ((h, Q), (0, P), (-h, Q))]; bm.faces.new(r[0][::-1]); bm.faces.new(r[2])
        for a, b in ((r[0], r[1]), (r[1], r[2])):
            for i in range(n): bm.faces.new((a[i - 1], a[i], b[i], b[i - 1]))
    else:
        r = [[bm.verts.new((x, *p)) for p in P] for x in (h, -h)]; bm.faces.new(r[0][::-1]); bm.faces.new(r[1])
        for i in range(n): bm.faces.new((r[0][i - 1], r[0][i], r[1][i], r[1][i - 1]))
    bm.normal_update(); bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4]); me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); me.materials.append(globals()['mat'](mat) if isinstance(mat, str) else mat)
    if bevel and not edge: modify(o, 'BEVEL', width=bevel, segments=1, limit_method='ANGLE', angle_limit=.6)
    return clean(o, along, 26)

# ---- Where the hand is -------------------------------------------------------------------------------------------------
def grip(y0, y1, r=.0145, mat='LeatherDark', turns=None, flat=.82, waist=.06, twist=True):
    """A handle wound with leather, cord or wire, from y0 to y1, a little thicker in its middle."""
    n = turns or max(4, round((y1 - y0) / .013)); p = [(r * .9, y0)]
    for i in range(n):
        a = y0 + (y1 - y0) * i / n; b = y0 + (y1 - y0) * (i + 1) / n; k = r * (1 + waist * math.sin(math.pi * (i + .5) / n)); p += [(k * .93, a + (b - a) * .12), (k, a + (b - a) * .5), (k * .93, a + (b - a) * .88)]
    o = rod(p + [(r * .9, y1)], 10, mat, flat, 50)
    if twist: c = co(o); c[:, 1] += np.arctan2(c[:, 0], c[:, 2]) / math.tau * (y1 - y0) / n * .5 * (np.abs(c[:, 1] - (y0 + y1) / 2) < (y1 - y0) / 2 - .008); put(o, c)
    return o
def guard(half, y, r=.008, mat='Steel', bend=0., ends=1.35, flat=.8, n=9):
    """A bar across, up and down, its ends bent toward the point by `bend` and thicker by `ends`."""
    z = np.linspace(-half, half, n); R = [r * (1 + (ends - 1) * abs(q / half) ** 3) for q in z]; o = tube([(0, y + bend * (q / half) ** 2, q) for q in z], R, 8, mat); c = co(o); c[:, 0] *= flat; return put(o, c)
def wheel(y, r=.024, thick=.02, mat='Steel', boss='Brass'): return [disc(r, thick, mat, 20, (0, y, 0), .002), disc(r * .45, thick * 1.35, boss, 12, (0, y, 0), .001)]
def knob(y, r=.02, mat='Steel', long=1., sides=14): return rod([(0, y - r * long), (r * .6, y - r * .82 * long), (r, y - r * .1 * long), (r * .8, y + r * .5 * long), (r * .45, y + r * .85 * long)], sides, mat)
def shaft(y0, y1, r=.0155, mat='WoodDark', taper=.9, sides=10, bow=.0):
    """A pole of wood, hardly noticeably uneven."""
    y = np.linspace(y0, y1, 7); return tube([(rnd(-1, 1) * .0012, a, rnd(-1, 1) * .0012 + bow * math.sin(math.pi * (a - y0) / (y1 - y0))) for a in y], [r * (1 + (taper - 1) * abs(a) / max(abs(y0), abs(y1))) for a in y], sides, mat)
def socket(y0, y1, r0, r1, mat='Steel', ring=True): return [rod([(r0 * .9, y0), (r0, y0 + .002), (r1, y1), (r1 * .5, y1 + .003)], 12, mat)] + ([rod([(r0 * 1.0, y0 - .004), (r0 * 1.22, y0 - .001), (r0 * 1.22, y0 + .007), (r0, y0 + .01)], 12, mat)] if ring else [])
def rivet(p, out=(1, 0, 0), r=.004, mat='Steel'): return nail(p, out, r, mat)

# ---- Shields -------------------------------------------------------------------------------------------------------------
def round_(points, steps=5):
    """A softer outline through the points of one half, (x, z) from the top to the bottom; points given twice stay corners."""
    out = []; run = []
    for i, p in enumerate(points):
        run.append((p[0], p[1], 0))
        if (i + 1 < len(points) and points[i + 1] == p) or i == len(points) - 1: out += [(q[0], q[1]) for q in (curve(run, steps) if len(run) > 1 else run)]; run = []
    return [p for i, p in enumerate(out) if not i or math.dist(p, out[i - 1]) > 1e-4]
def face(outline, dome=.03, bend=0., thick=.010, mat='WoodPainted@main', back='WoodOld', step=.05, tall=None, along='z', keel=0., lines=(), field=None, mats=()):
    """The body of a shield. outline: (x, z) around it. dome: how far its middle stands out; bend: how far its sides lie back, as a
    scutum's do; keel: a ridge down its middle. A painted pattern: lines are cuts ((x, z) of a point, (x, z) of the way across the cut) along the
    edges of its colors, field(x, z) says which color a place has: 0 is mat, 1 and more are of mats (`WoodPainted@trim` …). Returns front, back and the function that says how far (y) the front is at x, z."""
    P = np.array(outline, float); half = np.abs(P).max(0); f = lambda x, z: dome * (1 - np.clip((x / half[0]) ** 2 + (z / half[1]) ** 2, 0, 1.6)) - bend * (np.abs(x) / half[0]) ** 2 + keel * np.exp(-np.abs(x) / (.12 * half[0] + 1e-6))
    bm = bmesh.new(); vs = [bm.verts.new((x, 0, z)) for x, z in P]; bm.faces.new(vs); lo, hi = P.min(0), P.max(0)
    for ax, a, b in ((0, lo[0], hi[0]), (2, lo[1], hi[1])):
        for q in np.linspace(a, b, max(2, round((b - a) / step)) + 1)[1:-1]: bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(q if ax == 0 else 0, 0, q if ax == 2 else 0), plane_no=(ax == 0, 0, ax == 2))
    for (px, pz), (nx, nz) in lines: bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(px, 0, pz), plane_no=(nx, 0, nz))
    out = []
    for side in (0, 1):
        me = bpy.data.meshes.new('face'); bm.to_mesh(me); o = bpy.data.objects.new('face', me); bpy.context.scene.collection.objects.link(o); me.materials.append(globals()['mat'](back if side else mat)); c = co(o); c[:, 1] = f(c[:, 0], c[:, 2]) - thick * side; put(o, c)
        up = np.mean([q.normal.y for q in me.polygons]) > 0
        if up == bool(side): me.flip_normals()
        if field and not side:
            for m in mats: me.materials.append(globals()['mat'](m))
            for q in me.polygons: q.material_index = int(field(q.center.x, q.center.z))
        grain_uv(o, along); out.append(soften(o, 50))
    bm.free(); return out[0], out[1], f
def rim(outline, f, r=.008, mat='Iron', closed=True, thick=.010, sides=6): return tube([(x, float(f(x, z)) - thick / 2, z) for x, z in outline], r, sides, mat, closed=closed)
def onto(points, f, r=.005, mat='Iron', out=.002, flat=.5, sides=6, closed=False):
    """A band or a line that lies on the front: points are (x, z)."""
    return tube([(x, float(f(x, z)) + out, z) for x, z in points], r, sides, mat, closed=closed)
def boss(f, r=.07, high=.045, mat='Iron', at=(0, 0), rivets=6, brim=.02):
    """An iron bowl over the fist, with a brim that is nailed on."""
    p = [(r + brim, 0), (r + brim, .003), (r, .005)] + [(r * math.cos(a), .005 + high * math.sin(a)) for a in np.radians((15, 32, 50, 70))] + [(0, .005 + high)]; o = lathe(p, 20, mat=mat); o.data.transform(Matrix.Rotation(-math.pi / 2, 4, 'X')); y = float(f(*at)); place(o, (at[0], y, at[1]))
    return [o] + [rivet((at[0] + (r + brim * .55) * math.cos(a), y + .003, at[1] + (r + brim * .55) * math.sin(a)), (0, 1, 0), .005, mat) for a in np.linspace(0, math.tau, rivets, False)]
def straps(f, thick=.010, wide=.09, mat='LeatherDark', iron='Iron', bar=True):
    """What the arm goes through at the back: a bar for the fist, and a strap for the forearm."""
    y = float(f(0, 0)) - thick - .004; o = []
    if bar: o += [tube([(0, y, .055), (0, y - .032, .045), (0, y - .036, 0), (0, y - .032, -.045), (0, y, -.055)], .009, 8, 'LeatherDark')]
    w = float(f(-.13, 0)) - thick - .006; s = tube(curve([(-.13, w, .05), (-.13, w - .05, .03), (-.13, w - .055, -.03), (-.13, w, -.05)], 4), .006, 6, mat); c = co(s); c[:, 0] = -.13 + (c[:, 0] + .13) * 3.2; put(s, c); return o + [s]
def ring_(rx, rz, n=36, at=(0, 0)): a = np.linspace(0, math.tau, n, False); return [(at[0] + rx * math.sin(q), at[1] + rz * math.cos(q)) for q in a]
def mirror(right): return [*right] + [(-x, z) for x, z in right[::-1] if abs(x) > 1e-4]
