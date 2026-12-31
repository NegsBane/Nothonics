"""What suits of armor are made of, beside the cloth and the plates of People_Garments: rows of scales, lames and rings, splints,
hoops, plates for the arms, hanging panels. Everything lies on a shape F (a distance, like the body with room on it)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from People_Garments import *
from People_Hats import leaf
from People_Helmets import rivet as knob
import PeopleCloth
_bead = PeopleCloth.bead
PeopleCloth.bead = lambda V, T, r, material, step=.02, sides=5, **k: _bead(V, T, r, material, max(step, .026), 4, **k) # suits have many edges, and what is small on them would be taken away for these
import People_Garments
_plate = PeopleCloth.plate
def plate(F, box, clips, h, tris, *a, **k): return _plate(F, box, clips, h, max(60, int(tris * .5)), *a, **k) # its inside costs as much again
People_Garments.plate = plate

# ---------------------------------------------------------------- many small things in rows
def _grid(rows): # rows of (v, [(u, h) …]) as points and triangles
    V = [(u, v, h) for v, r in rows for u, h in r]; T = []; b = 0
    for (v0, r0), (v1, r1) in zip(rows, rows[1:]):
        n, m = len(r0), len(r1); c = b + n
        if m == n: T += [t for i in range(n - 1) for t in ((b + i, b + i + 1, c + i + 1), (b + i, c + i + 1, c + i))]
        elif m == 1: T += [(b + i, b + i + 1, c) for i in range(n - 1)]
        b = c
    return np.array(V, float), np.array(T)
# u across (-1 to 1), v down (0 to 1), h away from what they lie on, in parts of `high`
SHAPES = {'scale': _grid([(0, [(-.9, 0), (0, .5), (.9, 0)]), (.62, [(-1, .45), (0, 1.1), (1, .45)]), (1, [(-.42, .8), (0, 1.1), (.42, .8)])]),
          'point': _grid([(0, [(-.9, 0), (0, .6), (.9, 0)]), (.5, [(-1, .4), (0, 1.3), (1, .4)]), (1.12, [(0, .9)])]),
          'lame': _grid([(0, [(-.94, 0), (0, .8), (.94, 0)]), (1, [(-.94, .5), (0, 1.3), (.94, .5)])]),
          'square': _grid([(0, [(-1, .7), (1, .7)]), (1, [(-1, 1), (1, 1)])]),
          'stud': (np.array([(-1, 0, -.1), (1, 0, -.1), (1, 1, -.1), (-1, 1, -.1), (0, .5, 1)], float), np.array([(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)])),
          'ring': (np.array([(math.cos(a) * r, .5 + math.sin(a) * r / 2, h) for r, h in ((1., -.1), (.86, 1.), (.70, -.1)) for a in np.linspace(0, math.tau, 8, endpoint=False)]),
                   np.array([t for k in (0, 1) for i in range(8) for t in ((k * 8 + i, k * 8 + (i + 1) % 8, k * 8 + 8 + (i + 1) % 8), (k * 8 + i, k * 8 + 8 + (i + 1) % 8, k * 8 + 8 + i))]))}
def lay(F, R, shape, wide, long, high, material, down=(0, 0, -1.), lift=.001, smooth_=True):
    """One of SHAPES at each point of R, its upper edge there, lying on F."""
    P = project(np.asarray(R, float), F, 12, .03); G_ = Clay.grad(F, P, .004); G_ /= np.maximum(np.linalg.norm(G_, axis=1, keepdims=True), 1e-9); d = np.asarray(down, float) * np.ones((len(P), 1)); d = d - G_ * (d * G_).sum(1)[:, None]; d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9); S = np.cross(d, G_)
    U, T = SHAPES[shape]; n = len(U); w = np.broadcast_to(np.asarray(wide, float), (len(P),))
    V = (P[:, None] + S[:, None] * (U[None, :, :1] * w[:, None, None] / 2) + d[:, None] * U[None, :, 1:2] * long + G_[:, None] * (U[None, :, 2:] * high + lift)).reshape(-1, 3); K_ = (T[None] + np.arange(len(P))[:, None, None] * n).reshape(-1, 3)
    o = build('lay', V, K_, material)
    m = np.cross(V[K_[0, 1]] - V[K_[0, 0]], V[K_[0, 2]] - V[K_[0, 0]])
    if m @ G_[0] < 0: o.data.flip_normals()
    if smooth_ and shape != 'stud': set_normals(o, (G_[:, None] + S[:, None] * U[None, :, :1] * .55 * (U[None, :, 2:] < 9)).reshape(-1, 3))
    return wrap_uv(o)
def ring_of(F, z, r=.27, n=96): a = np.linspace(-math.pi, math.pi, n, endpoint=False); q = np.stack([r * np.sin(a), r * .82 * np.cos(a), np.full(n, z)], 1); return project(q, F, 16, .04)
def rows(F, zs, step, clips=(), shift=.5, margin=.004):
    """Points around the trunk at the heights zs, `step` apart, every second row between those of the one above."""
    out = []
    for i, z in enumerate(zs):
        Q = ring_of(F, z); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(np.concatenate([Q, Q[:1]]), axis=0), axis=1))]); m = max(3, int(round(L[-1] / step))); t = (np.arange(m) + shift * (i % 2) + .25) / m * L[-1] % L[-1]; C = np.concatenate([Q, Q[:1]]); P = np.stack([np.interp(t, L, C[:, k]) for k in range(3)], 1); out.append(P)
    P = np.concatenate(out)
    for f in clips: P = P[f(P) > margin]
    return P
def limb_rows(F, joint, zs, step, r=.085, keep=None, shift=.5):
    """The same around the right arm: heights are along it, from its joint."""
    out = []
    for i, z in enumerate(zs): m = max(4, int(round(math.tau * r * .85 / step))); a = (np.arange(m) + shift * (i % 2)) / m * math.tau; q = np.stack([r * np.cos(a), r * np.sin(a), np.full(m, z)], 1); q = q[keep(q)] if keep is not None else q; out += [at(joint, tuple(p)) for p in q]
    return project(np.array(out), F, 14, .03)
def arm_down(joint=SR): return FRAME[joint][1] @ np.array([0, 0, -1.])
def on_arms(objs, W=cloth_weights): r = join(objs); m = copy(r); N = corner(r); c = co(m); c[:, 0] *= -1; put(m, c); m.data.flip_normals(); set_normals(m, N * [-1, 1, 1]); return [skin(o, W=W(co(o)), soften_=1) for o in (r, m)]

# ---------------------------------------------------------------- shapes to lie on
def tunic_form(s, G, out=.024, flare=.16, low=.97, top=1.06): return lambda P: np.minimum(G(P), smin(G(P), s.B(np.stack([P[:, 0], P[:, 1], np.maximum(P[:, 2], low)], 1)) - out - flare * np.maximum(top - P[:, 2], 0), .03))
def cuirass(s, out=.024, keel=.0, waist=1.045, flare=.16, side=None):
    """The breast, with a skirt if it ends below the hips. Gives shape and clips."""
    G, c = chest(s, out, keel, waist); K_ = tunic_form(s, G, out, flare) if waist < 1.0 else G; c = c[:3] + [lambda R: .20 + .7 * np.maximum(1.10 - R[:, 2], 0) - np.abs(R[:, 0])] + ([side] if side else []); return K_, c
BOX = ((-.42, -.36, .40), (.42, .38, 1.58))
def base(s, F, clips, material, tris=1500, r=.0036, edge=None, h=.009, **k): return plate(F, BOX, clips, h, tris, material, r, bead_mat=edge, depth=.04, thick=.004, **k)
def lines(F, angles, z0, z1, r, material, clips=(), n=9, turn=0., sides=3, r0=.27):
    """Cords down the trunk at these angles from the front (degrees); turn: how far they go around on their way, for a trellis."""
    out = []
    for a in angles:
        t = np.linspace(0, 1, n); x = np.radians(a + turn * t); q = project(np.stack([r0 * np.sin(x), r0 * .82 * np.cos(x), z0 + (z1 - z0) * t], 1), lambda P: F(P) - r * .4, 16, .04); ok = np.ones(n, bool)
        for f in clips: ok &= f(q) > .006
        run = []
        for p, k in list(zip(q, ok)) + [(None, False)]:
            if k: run.append(list(p))
            elif len(run) > 1: out.append(tube(run, r, sides, material, 'cord', caps=False)); run = []
            else: run = []
    return out
def splints(F, angles, z0, z1, wide, material='Steel', clips=(), n=4, thick=.004, r0=.27, rivets_='Brass'):
    out = []
    for a in angles:
        x = math.radians(a); q = project(np.array([[r0 * math.sin(x), r0 * .82 * math.cos(x), z] for z in np.linspace(z0, z1, n)]), F, 16, .04)
        if any((f(q) < wide * .4).any() for f in clips): q = q[np.all([f(q) >= wide * .3 for f in clips], 0)]
        if len(q) < 2: continue
        N = Clay.grad(F, q, .006); out.append(ribbon(q, N, wide, material, 'splint', thick))
        if rivets_: out += [knob(q[i] + N[i] * (thick + .0005), N[i], .0045, rivets_) for i in (0, -1)]
    return out
def hoops(F, zs, material='Steel', clips=(), r=.0024, lap=.012, tris=330, edge=None, dip=.0, step=.0032, up=True):
    """Bands around the trunk, one over the other. up: the upper ones lie outside."""
    o = []; n = len(zs) - 1; w = lambda R: dip * np.cos(np.clip(R[:, 0] / .15, -1, 1) * 1.57) * (R[:, 1] > 0)
    for i in range(n): a, b = zs[i], zs[i + 1]; k = (n - 1 - i) if up else i; G = lambda P, k=k, a=a, b=b: F(P) - .001 - step * .5 * (k % 2) - .005 * smooth(-P[:, 2], -a, -b); o += plate(G, BOX, [lambda R, a=a: a + lap - R[:, 2] - w(R), lambda R, b=b: R[:, 2] - b + w(R), *clips], .009, tris, material, r, bead_mat=edge, thick=.003, depth=.02)
    return o
def strap_path(F, pts, wide, material='LeatherDark', thick=.0035, steps=5, metal=None, name='strap', at_=None):
    """A strap along points near F."""
    q = project(np.array([list(v) for v in curve([tuple(p) for p in pts], steps)]), F, 14, .04); N = Clay.grad(F, q, .006); o = [ribbon(q, N, wide, material, name, thick)]
    if metal: i = int((at_ or .5) * (len(q) - 1)); o += buckle(q[i] + N[i] * thick * .6, N[i], wide * 1.15, wide * 1.25, metal, side=q[min(i + 1, len(q) - 1)] - q[i])
    return o
def medal(F, p, r, material='Brass', dome=.006, sides=20, rings=(), rim_=None, inner=None):
    """A round thing with a raised edge."""
    a, n = stud(F, p); o = [lathe([(0, dome), (r * .5, dome * .86), (r * .84, dome * .4), (r, 0), (r, -.004)], sides, mat=material, name='disc'), tube([(r * math.cos(x), r * math.sin(x), .001) for x in np.linspace(0, math.tau, sides, False)], r * .06 + .001, 4, rim_ or material, 'rim', closed=True)] + [tube([(r * k * math.cos(x), r * k * math.sin(x), dome * (1 - k * k) + .001) for x in np.linspace(0, math.tau, sides, False)], .0016, 3, inner or material, 'ring', closed=True) for k in rings]
    for q in o: q.data.transform(Matrix.Translation(Vector(a) + Vector(n) * .003) @ Vector((0, 0, 1)).rotation_difference(Vector(n)).to_matrix().to_4x4())
    return o
def fringe(P, N, l, material='Gold', w=.010, n=None):
    """Threads that hang from a line."""
    o = []
    for p, k in zip(P, N): o.append(ribbon(np.array([p, p + k * .004 + [0, 0, -l * .5], p + k * .002 + [0, 0, -l]]), np.array([k] * 3), w, material, 'thread', .003, edge=False))
    return o
GLYPH = [[(-1, 0, -1, 1), (-1, 1, 1, .6), (-1, .55, .6, .3)], [(0, 0, 0, 1), (0, 1, 1, .7), (0, .7, 1, .4)], [(-1, 0, 0, 1), (0, 1, 1, 0), (-.5, .45, .5, .45)], [(-1, 0, 1, 1), (-1, 1, 1, 0)], [(0, 0, 0, 1), (-1, .7, 0, 1), (1, .7, 0, 1)], [(-1, 0, -1, 1), (1, 0, 1, 1), (-1, .7, 1, .4)], [(-1, .5, 0, 1), (0, 1, 1, .5), (1, .5, 0, 0), (0, 0, -1, .5)]]
def runes(F, P, w, h, material, r=.0020, first=0, up=(0, 0, 1.)):
    """A sign at each point, written on F."""
    o = []
    for i, p in enumerate(project(np.asarray(P, float), F, 12, .03)):
        n = Clay.grad(F, p[None], .006)[0]; u = np.array(up, float); u -= n * (u @ n); u /= np.linalg.norm(u); s = np.cross(u, n)
        for a, b, c, d in GLYPH[(i + first) % 7]: q = project(np.array([p + s * a * w / 2 + u * (b - .5) * h, p + s * c * w / 2 + u * (d - .5) * h]), lambda P: F(P) - r * .6, 6, .02); o.append(tube([list(v) for v in q], r, 4, material, 'rune'))
    return o

# ---------------------------------------------------------------- what is worn below, and beside
def cloth_skirt(s, z, material='Cloth@main', wide=.212, tris=900, seed=4, ease=.009, top=1.08, border=None, bw=.03, pleats=9, slit=None, upto=1.0):
    """Cloth that is seen below the armor. upto: as high as this."""
    c = Clay(); skirt(c, [(z - .03, wide, wide * .84), (.95, .170, .130), (1.05, .15, .11)], pleats, .08, seed=seed); g = s.hang(s.form(ease, c), [hem(z, slit=slit), lambda R: top - R[:, 2]], pins=lambda R: smooth(R[:, 2], top - .05, top - .02), shrink=-.02, frames=28, over=False, lo=min(.55, z - .10)); g.cut(lambda R: upto - R[:, 2])
    if border: s.band(g, lambda R: z + bw - R[:, 2], border, 260)
    s.add(g, material, tris)
def sleeves(s, material='Cloth@main', to=.52, r=(.062, .058, .062, .047), band=None, v=.03, below=1.40, tris=1000, ease=.0085, shrink=-.09, inner=.02):
    """Of a shirt below the armor; inner: how far down the arm it begins, where mail covers the rest."""
    return shirt(s, collar(.07, .078, .07, v=v), to, r, material, below if inner < .1 else 1.9, tris if inner < .1 else tris // 2, inner=inner, band=band, ease=ease, shrink=shrink)
def mail_shirt(s, z, to, r=(.064, .058, .056, .052), wide=.215, seed=3, material='People_Mail', tris=2600, hide=None, ease=.012, op=None, points=None, border=None):
    """Mail that is worn on the outside. hide: what armor above it covers, points: a hem that is cut in teeth (how many, how deep)."""
    c = Clay(); skirt(c, [(z - .03, wide, wide * .85), (.95, .176, .134), (1.09, .142 if not s.F else .120, .102 if not s.F else .090)], 8, .05, seed=seed); sleeve(c, r); h = hem(z, .004) if not points else (lambda R: R[:, 2] - z - points[1] * np.abs((np.arctan2(R[:, 0], R[:, 1]) / math.tau * points[0]) % 1 - .5) * 2); op = op or collar(.076, .084, .073); p = s.hang(s.form(ease, c), [h, cuff(to), op], pins=pinned(1.07), shrink=-.025, lo=min(.55, z - .10)); full = p.copy()
    if border: s.band(p, lambda R: .016 - op(R), border, 180); s.band(p, lambda R: .020 - h(R), border, 300); s.band(p, lambda R: arm_length(R) - (to - .022), border, 160)
    if hide: p.cut(hide)
    s.add(p, material, tris, thick=.003); return full
def arm_plates(s, material='Steel', upper=True, elbow=True, lower=True, edge=None, out=.0, r=.0026, wing=1.):
    """Plates around the arms between shoulder and hand."""
    B = body('M', feet=False); F = lambda P: B(fold(P)); u = lambda R: into(SR, R); e = lambda R: into(ER, R); bx = ((.16, -.14, 1.0), (.70, .14, 1.50))
    if upper: s.main.append(paired(plate(lambda P: F(P) - .0215 - out, bx, [lambda R: -.135 - u(R)[:, 2], lambda R: u(R)[:, 2] + .238, lambda R: u(R)[:, 0] + .035 + .8 * np.maximum(-.15 - u(R)[:, 2], 0)], .006, 420, material, r, bead_mat=edge, thick=.003) + plate(lambda P: F(P) - .0245 - out, bx, [lambda R: -.128 - u(R)[:, 2], lambda R: u(R)[:, 2] + .165, lambda R: u(R)[:, 0] + .02], .006, 160, material, r * .7, bead_mat=edge, thick=.003), 'upper', rigid='shoulder'))
    if elbow:
        c = Clay(); c.egg((.006, -.012, .002), (.050 + out, .052 + out, .056), .012, frame=ER); c.egg((.048, .0, .0), (.012, .046 * wing, .044 * wing), .010, frame=ER); G = lambda P: smin(F(P) - .021 - out, c(fold(P)), .012); s.main.append(paired(plate(G, bx, [lambda R: .058 - .3 * np.abs(e(R)[:, 1]) - e(R)[:, 2], lambda R: e(R)[:, 2] + .056 - .3 * np.abs(e(R)[:, 1]), lambda R: np.maximum(e(R)[:, 0] + .008, -e(R)[:, 1] - .015)], .005, 420, material, r, bead_mat=edge, thick=.003) + [nail(*stud(G, at(ER, (.07, 0, 0))), .007, 'Brass')], 'couter', rigid='elbow'))
    if lower: s.main.append(paired(plate(lambda P: F(P) - .0185 - out - .008 * smooth(e(P)[:, 2], -.16, -.06), bx, [lambda R: -.058 - e(R)[:, 2], lambda R: e(R)[:, 2] + .222], .006, 480, material, r, bead_mat=edge, thick=.003) + strap_round(lambda P: F(P) - .021 - out, ER, -.185, .014, material='LeatherDark', r=.07, angle=265, metal='Brass'), 'vambrace', rigid='elbow'))
def tassets(s, material='Steel', z0=.965, z1=.77, out=.034, edge=None, w=.066, x=.092, flare=.18, point=.018, ridge_=.004):
    """Two plates that hang from the waist over the thighs."""
    F = lambda P: s.B(np.stack([P[:, 0], P[:, 1], np.maximum(P[:, 2], .97)], 1)) - out - flare * np.maximum(1.06 - P[:, 2], 0) - ridge_ * np.exp(-((np.abs(P[:, 0]) - x) / .008) ** 2); o = []
    for sg in (1, -1): o += plate(F, BOX, [lambda R: np.where(R[:, 1] > .0, w - np.abs(R[:, 0] * sg - x - .10 * (.95 - R[:, 2])), -1.), lambda R: z0 - R[:, 2], lambda R: R[:, 2] - z1 - point * (np.abs(R[:, 0] * sg - x - .02) / w) ** 2 * 1.5], .008, 330, material, .0030, bead_mat=edge, thick=.0035, depth=.03); a, n = stud(F, (sg * x, .3, z0 - .02)); o += [ribbon(np.array([np.array(a) + [0, 0, .06], np.array(a) + np.array(n) * .003, np.array(a) + np.array(n) * .005 - [0, 0, .02]]), np.array([n] * 3), .020, 'LeatherDark', 'strap', .003)]
    return o
def panels(s, n, z0, z1, wide, material, first=0., thick=.005, r0=(.180, .140), spread=(.09, .085), ends=None, rows_=0, high=.05, gap=.004, lace=None, skip=None):
    """Panels that hang around the hips. rows_: each is made of so many lames; ends: a border at the lower edge; skip(degrees from the front)."""
    o = []
    for i in range(n):
        x = math.radians(first) + i * math.tau / n
        if skip and skip(math.degrees(abs((x + math.pi) % math.tau - math.pi))): continue
        d = np.array([math.sin(x), math.cos(x), .12]); sd = np.array([math.cos(x), -math.sin(x), 0]); line = lambda t: np.array([math.sin(x) * (r0[0] + spread[0] * t), math.cos(x) * (r0[1] + spread[1] * t), z0 + (z1 - z0) * t])
        if rows_:
            for k in range(rows_): p = line((k + .5) / rows_) + d * (.0025 * (k % 2) + .001 * k); w = wide * (1 + .06 * k); L = np.array([p + sd * w * (u - .5) - d * .010 * (2 * u - 1) ** 2 for u in np.linspace(0, 1, 5)]); o.append(ribbon(L, np.array([d + sd * (2 * u - 1) * .25 for u in np.linspace(0, 1, 5)]), abs(z1 - z0) / rows_ + .008, material, 'lame', thick, edge=True))
            if lace: o += [ribbon(np.array([line(t) + sd * wide * u + d * (thick + .005) for t in np.linspace(.04, .96, 4)]), np.array([d] * 4), .007, lace, 'lace', .002, edge=False) for u in (-.30, 0, .30)]
        else:
            Q = np.array([line(t) for t in np.linspace(0, 1, 5)]); N = np.repeat([d], 5, 0); o.append(ribbon(Q, N, wide, material, 'panel', thick)); o += [ribbon(Q[-2:] * [1, 1, 1] + d * thick * .6 + [[0, 0, -.012], [0, 0, 0]], N[-2:], wide * 1.03, ends, 'end', .0025)] if ends else []
    return o
def bare(s, tris=2000):
    """The bare trunk, for clothes that show it."""
    b = surface(s.B, (-.30, -.24, .95), (.30, .24, 1.62), .009); b = trim_to(b, lambda P: -neck_line(P, -.012), lambda P: .040 - arm_length(P), lambda P: P[:, 2] - .99); l = low(b, tris, name='Skin', sym=True); bpy.data.objects.remove(b); set_normals(l, s.B.grad(co(l), .003)); l.data.materials.append(mat('Skin@skin')); s.other.append(skin(wrap_uv(l))); l.name = 'Neck'
def necked(s, opening=None, more=.03): return s.neckskin(opening or collar(.07, .078, .07, v=.03), more)
def shard(p, d, l, r, material, seed=0):
    """A crystal that grows from p along d."""
    q = np.random.RandomState(seed); d = np.array(d, float) / np.linalg.norm(d); o = lathe([(r * .7, 0), (r, l * .22), (r * .82, l * .70), (0, l)], 6, mat=material, name='shard', angle=5); o.data.transform(Matrix.Rotation(q.uniform(0, 6), 4, 'Z')); o.data.transform(Matrix.Translation(Vector(p) - Vector(d) * r * .4) @ Vector((0, 0, 1)).rotation_difference(Vector(d)).to_matrix().to_4x4()); return o
