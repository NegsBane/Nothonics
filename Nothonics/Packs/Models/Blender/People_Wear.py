"""People: what is worn on legs, feet and hands. bl.sh People_Wear.py TrousersM_1 Boots … (beginnings of names)"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from People_Garments import *

LEGBOX = ((.0, -.20, -.02), (.32, .28, 1.10))

# ---------------------------------------------------------------- trousers
def Trousers(sex, n):
    s = Suit(f'Trousers{sex}_{n}', sex); s.covers = []
    knee = lambda P: into(K, fold(P))[:, 2] # above the knee > 0
    ease = {1: lambda P: .0095 + .004 * smooth(knee(P), -.02, .2), 2: lambda P: .0065 + 0 * P[:, 0], 3: lambda P: .016 + .012 * smooth(knee(P), -.14, .05) * smooth(knee(P), .40, .15)}[n]
    ease2 = lambda P: np.minimum(ease(P), .0065 + .02 * smooth(knee(P), -.17, .0)) # narrow below the knee, for boots
    p = s.hang(s.form(ease2), [lambda R: 1.045 - R[:, 2], lambda R: into(A_, fold(R))[:, 2] - .010], pins=lambda R: np.maximum(smooth(R[:, 2], 1.0, 1.03), smooth(-into(A_, fold(R))[:, 2], -.05, -.02)), shrink=(-.075, -.05, -.10)[n - 1], box=((-.34, -.22, .06), (.34, .22, 1.08)), h=.0105, keep=.0028, frames=34, room=0.)
    r = np.minimum(np.linalg.norm(p.V - project(p.V, lambda P: s.B(P) - .012, 2), axis=1), .02); low_ = into(K, fold(p.V))[:, 2] < -.10; d = s.B(p.V); n_ = s.B.grad(p.V, .002); p.V = np.where(low_[:, None], p.V - n_ * np.maximum(d - .0075, 0)[:, None], p.V)
    s.band(p, lambda R: R[:, 2] - 1.012, 'Cloth@legs' if n != 2 else 'Leather', 150, .002, W=weigh)
    if n == 1: # seams down the sides and a patch on a knee
        s.legpatch(p, .0, .045, .04, 'Canvas@legs')
    if n == 2: # leather at the inside and over the knees
        s.band(p, lambda R: np.maximum(.030 - np.abs(R[:, 0]) + .05 * smooth(-R[:, 2], -.9, -.5), -1 + 0 * R[:, 0]) * np.where(R[:, 2] < .93, 1, -1), 'Leather', 500, .0022, W=weigh)
    s.add(p, ('Cloth@legs', 'Cloth@legs', 'Cloth@legs')[n - 1], (1700, 1500, 1900)[n - 1], lining=False, W=weigh)
    if n == 3: # bound below the knee with cords
        c = s.B; o = []
        for z in (-.075, -.115, -.155): a = np.linspace(0, math.tau, 14, endpoint=False); q = np.array([at(K, (.06 * math.sin(x), .06 * math.cos(x) - .005, z + .012 * math.sin(x * 2 + z * 50))) for x in a]); q = project(q, lambda P: c(P) - .009, 6, .02); o.append(tube([list(v) for v in q], .0032, 5, 'Leather', 'cord', closed=True))
        s.main.append(paired([place(x) for x in o], 'cords'))
    s.done(['BodyLegs'])
def legpatch(s, p, z, w, h, material):
    q = p.copy(); f = lambda R: np.where((R[:, 0] > 0) & (R[:, 1] > 0), np.minimum(w - np.abs(into(K, R)[:, 0]), h - np.abs(into(K, R)[:, 2] - z)), -1.); q.cut(f); q.puff(.0042); s.main.append(q.mesh('patch', material, 90, thick=.002, depth=.006, W=weigh))
    for ring, cl in loops_of(q.V, q.T)[:1]: P = q.V[ring]; o = stitches(np.concatenate([P, P[:1]]), q.normals()[ring], 'Linen', .018, .009, .0013); s.small([place(k) for k in o], W=weigh)
Suit.legpatch = legpatch

# ---------------------------------------------------------------- boots, slippers, sandals
def last(c, wide=1., toe=0., height=0., a=A_, sole=.008, thick=.0): 
    """A shoe around the foot of the body, in the space of the ankle."""
    e = .0065 + thick; c.cone((0, 0, .03), (0, .002, -.03), .038 + e * .6, .038 + e, .03, a); c.egg((0, -.027, -.050), (.032 * wide + e, .036 + e, .040), .02, frame=a); c.cone((0, .010, -.034), (.001, .115, -.058), .036 + e, .026 + e * .6, .03, a, flat=((0, 0, 1), .9)); c.egg((.002, .112, -.060), (.042 * wide + e * .7, .062, .028 + e * .5), .02, frame=a); c.egg((.004, .152 + toe * .5, -.0635 + height * .3), (.034 * wide + e * .5, .034 + toe, .021 + e * .6 + height * .4), .02, frame=a)
def outline(wide=1., toe=0., out=.0):
    """The sole seen from below: points (x, y)."""
    p = [(0, -.066), (.022, -.060), (.034, -.040), (.035, -.012), (.031, .030), (.038, .075), (.048, .115), (.047, .148), (.036, .176), (.015, .192 + toe), (-.008, .194 + toe), (-.027, .182), (-.038, .155), (-.040, .115), (-.034, .070), (-.030, .025), (-.033, -.012), (-.032, -.040), (-.021, -.060)]; P = np.array(p) * [wide, 1]; P += P / np.linalg.norm(P, axis=1, keepdims=True) * 0; c = np.array([.003, .06]); d = P - c; return c + d * (1 + out / np.linalg.norm(d, axis=1, keepdims=True))
def sole(wide=1., toe=0., thick=.011, heel=.0, material='LeatherDark', out=.004, up=0.):
    """A sole with an edge that stands out, and a heel. Its lower side lies on the ground."""
    o = []; P = np.array([list(v) for v in curve([(x, y, 0) for x, y in np.vstack([outline(wide, toe, out), outline(wide, toe, out)[:1]])], 2)])[:-1]; n = len(P); z0 = -.0855; lift = lambda y: up * smooth(y, .13, .20) + .0
    def slab(P, z, t): R = [P * [.985, .99, 0] + [0, 0, 0], P * [1, 1, 0], P * [1, 1, 0], P * [.97, .98, 0]]; Z = [z, z + t * .2, z + t * .85, z + t]; V = np.concatenate([r + np.stack([0 * r[:, 0], 0 * r[:, 0], k + lift(r[:, 1])], 1) for r, k in zip(R, Z)]); F = [(a * n_ + i, a * n_ + (i + 1) % n_, (a + 1) * n_ + (i + 1) % n_, (a + 1) * n_ + i) for n_ in [len(P)] for a in range(3) for i in range(n_)] + [tuple(range(len(P) - 1, -1, -1)), tuple(range(3 * len(P), 4 * len(P)))]; q = new('sole', V, F, material); act(q); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.object.mode_set(mode='OBJECT'); return soften(grain_uv(q, 'y'), 50)
    o.append(slab(P, z0 + heel * .0, thick))
    if heel: H_ = P[P[:, 1] < .012]; H_ = H_[np.argsort(np.arctan2(H_[:, 0], -(H_[:, 1] + .02)))]; o.append(slab(H_ * [.97, 1, 0], z0 - .0, thick + heel))
    fr, r = FRAME[A_]
    for q in o: put(q, fr + (co(q)) @ r.T)
    return o
def boot_weights(P): W = weigh(P); return W
def Boots(n):
    reset(300 + n); s = None; top = (-.115, -.235, -.055, -.165, -.200)[n - 1]; F_ = body('M', feet=False); toe = (0, 0, .004, .0, .010)[n - 1]
    c = Clay(); [c.ops.append(o) for o in ()]; last(c, (1., 1.04, 1., 1.10, .97)[n - 1], toe); ez = (.0155, .0165, .0135, .022, .0135)[n - 1]
    kz = lambda P: into(K, fold(P))[:, 2]; wr = (.0035, .0030, .0018, .0045, .0022)[n - 1]
    def F(P):
        Q = fold(P); q = into(K, Q); a = np.arctan2(q[:, 0], q[:, 1]); e = ez + .004 * smooth(q[:, 2], -.30, -.12) + (.010 * smooth(q[:, 2], top - .05, top) if n in (2, 4) else 0); d = smin(F_(Q) - e, c(Q), .02)
        fold_ = np.sin((q[:, 2] + .010 * np.sin(a * 2 + 1) + .006 * noise(Q * 30, n)) * 230) * smooth(q[:, 2], -.415, -.385) * smooth(q[:, 2], -.27, -.35) + .8 * np.sin((into(A_, Q)[:, 1] * 1. + .004 * np.sin(q[:, 0] * 80)) * 300) * np.exp(-((into(A_, Q)[:, 1] - .088) / .022) ** 2) * smooth(into(A_, Q)[:, 2], -.06, -.045)
        return d - wr * fold_ * .6 - .0009 * fbm(Q * 26, 2, n)
    m = ('Leather', 'LeatherDark', 'Leather', 'LeatherDark', 'LeatherPale@boots')[n - 1]; m2 = ('LeatherDark', 'Leather', 'LeatherDark', 'FurBrown', 'Leather')[n - 1]; topf = lambda R: top + .004 * np.sin(np.arctan2(into(K, R)[:, 0], into(K, R)[:, 1]) * 2) + (.022 * smooth(into(K, R)[:, 1], 0, .05) if n in (2, 5) else 0) - into(K, R)[:, 2]
    base = lambda R: into(A_, R)[:, 2] + .0795; o = [shell(F, LEGBOX, [topf, base, lambda R: R[:, 0] - .01], .0065, (900, 900, 800, 900, 1000)[n - 1], m, 'boot', .0045, .035)]; o += sole(1.02 if n != 4 else 1.1, toe, .0115 if n != 3 else .008, (.014, .016, 0, .006, .020)[n - 1], 'LeatherDark' if n != 5 else 'WoodDark')
    V, T = arrays(o[0])
    def strap(z, w, tilt=0., lower=False, mt=m2, metal='Brass', b=True, ahead=0., angle=70.):
        fr = A_ if lower else K; a = np.linspace(0, math.tau, 16, endpoint=False); q = np.array([at(fr, (.07 * math.sin(x), .07 * math.cos(x) + ahead, z + tilt * math.cos(x))) for x in a]); q = project(q, F, 10, .02); N = Clay.grad(F, q, .003); r = [ribbon(q, N, w, mt, 'strap', .0035, closed=True)]; i = int(round(angle / 360 * 16)) % 16
        if b: r += buckle(q[i] + N[i] * .002, N[i], w * 1.15, w * 1.25, metal, side=q[(i + 1) % 16] - q[i])
        return r
    if n == 1: # laced ankle boots with a folded top
        o.append(cuff_fold(F, topf, .030, .006, m2)); o += strap(-.335, .020, -.010); o += strap(-.012, .017, -.018, True, ahead=.03, angle=80)
    if n == 2: # riding boots
        o.append(cuff_fold(F, topf, .070, .007, m2)); o += strap(-.018, .020, -.026, True, ahead=.03, angle=85)
    if n == 3: # simple turned shoes that reach over the ankle, tied
        o += strap(-.330, .012, 0, mt='LeatherDark', b=False)
        for z in (-.36, -.385): o += strap(z, .008, -.012, mt='LeatherDark', b=False)
    if n == 4: # lined with fur, bound with cords
        G = lambda P: F(P) - .010 - .006 * fbm(P * [70, 70, 34], 3, 5); o.append(shell(G, LEGBOX, [lambda R: topf(R) + .016, lambda R: into(K, R)[:, 2] - top + .045 + .014 * noise(R * 60, 4), lambda R: R[:, 0] - .01], .007, 420, 'FurBrown', 'fur', .012, .02))
        for i, z in enumerate((-.25, -.29, -.33, -.37)): o += strap(z, .009, .016 * (-1) ** i, mt='Leather', b=False)
    if n == 5: # high ones with buckles down the side
        for z in (-.24, -.29, -.34): o += strap(z, .015, 0, mt='Leather', metal='Silver')
        o += strap(-.012, .016, -.020, True, ahead=.028, angle=85, metal='Silver')
    ship(f'Boots_{n}', [paired(o, 'Boots', boot_weights)], budget=2600, floor=.42, reach=.08); note(f'Boots_{n}', hides=['BodyFeet'])
def cuff_fold(F, topf, l, out, material, sag=.0):
    """The turned-down top of a boot."""
    G = lambda P: F(P) - out - .0015 * np.sin(np.arctan2(into(K, fold(P))[:, 0], into(K, fold(P))[:, 1]) * 5 + 1); return shell(G, LEGBOX, [lambda R: topf(R) + .003, lambda R: l + .006 * np.sin(np.arctan2(into(K, R)[:, 0], into(K, R)[:, 1]) * 3) - topf(R), lambda R: R[:, 0] - .01], .006, 330, material, 'cuff', .0035, .02)
def Slippers(n):
    reset(320 + n); c = Clay(); toe = (.0, .030, .010)[n - 1]; last(c, 1., toe, .012 if n == 2 else 0, thick=-.002)
    if n == 2: c.line([(.002, .185, -.056), (.002, .222, -.050), (.002, .243, -.028), (.002, .236, -.012)], [.022, .013, .008, .005], .015, 5, A_)
    F = lambda P: c(fold(P)) - .0007 * fbm(P * 30, 2, n); q = lambda R: into(A_, R); top = {1: lambda R: np.where(q(R)[:, 1] < .02, -.022, -.022 - .30 * (q(R)[:, 1] - .02)) - q(R)[:, 2] + 1.0 * np.maximum(q(R)[:, 1] - .085, 0), 2: lambda R: np.where(q(R)[:, 1] < .01, -.016, -.016 - .34 * (q(R)[:, 1] - .01)) - q(R)[:, 2] + 1.1 * np.maximum(q(R)[:, 1] - .070, 0), 3: lambda R: np.where(q(R)[:, 1] < .0, -.020, -.020 - .28 * q(R)[:, 1]) - q(R)[:, 2] + 1.0 * np.maximum(q(R)[:, 1] - .10, 0)}[n]
    box = ((.10, -.12, -.03), (.32, .30, .16)); m = ('Cloth@boots', 'Velvet@boots', 'LeatherPale@boots')[n - 1]; o = [shell(F, box, [top, lambda R: q(R)[:, 2] + .081], .005, 900, m, 'slipper', .003, .02)]; o += sole(.98, toe * .55, .0065, 0, 'Leather', .001, up=.010 if n == 2 else 0)
    G = lambda P: F(P) - .0022; o.append(shell(G, box, [lambda R: top(R) + .002, lambda R: .0095 - top(R)], .005, 260, ('Leather', 'Cloth@trim', 'LeatherDark')[n - 1], 'edge', .0025, .02))
    p0 = project(np.array([at(A_, (.002, .085 if n != 3 else .1, -.03))]), F, 10, .02)[0]; N0 = Clay.grad(F, p0[None], .003)[0]
    if n == 1: k = Clay(sym=False); [k.cone((0, 0, 0), (s_ * .017, .002, .003), .0035, .0075, .004) for s_ in (-1, 1)]; k.egg((0, .002, .002), .0055, .002); b = low(surface(k, (-.04, -.02, -.02), (.04, .02, .02), .0025), 160); b.data.materials.append(mat('Cloth@boots')); smart_uv(b); b.data.transform(Matrix.Translation(p0 + N0 * .004) @ Vector((0, 0, 1)).rotation_difference(Vector(N0)).to_matrix().to_4x4()); o.append(b) # a bow
    if n == 2: t = at(A_, (.002, .236, -.010)); o.append(lathe([(0, .010), (.007, .006), (.009, 0), (.007, -.006), (0, -.010)], 8, at=tuple(t), mat='Gold', name='bell'))
    if n == 3: o += buckle(p0, N0, .022, .020, 'Silver')
    ship(f'Slippers_{n}', [paired(o, 'Slippers')], budget=1600, floor=.45, reach=.05); note(f'Slippers_{n}', hides=[], keeps=['BodyFeet']) if n == 9 else note(f'Slippers_{n}', hides=[])
def Sandals(n):
    reset(330 + n); f = Clay(); foot(f); B = body('M'); o = sole(1.06, .004, .012, .004, 'Leather', .006); F = lambda P: B(fold(P)); S = [((-.044, .118, -.072), (-.012, .135, -.030), (.030, .118, -.030), (.052, .100, -.072), .018), ((-.036, .062, -.070), (-.010, .066, -.010), (.026, .058, -.016), (.040, .052, -.072), .014)] if n == 1 else [((-.044, .122, -.072), (-.018, .115, -.030), (.012, .070, -.012), (.036, .020, -.066), .012), ((.052, .108, -.072), (.028, .110, -.030), (.0, .072, -.010), (-.034, .020, -.066), .012), ((-.045, .128, -.074), (-.01, .140, -.036), (.032, .124, -.038), (.052, .108, -.074), .012)]
    def lay(pts, w, closed=False, fr=A_):
        P = np.array([list(v) for v in curve([at(fr, p) for p in pts], 5)]) if not closed else np.array([at(fr, p) for p in pts]); d = F(P); q = project(P, lambda P: F(P) - .0008, 8, .02); far = np.linalg.norm(q - P, axis=1) > .03; q[far] = P[far]; N = Clay.grad(F, q, .004); return q, N, ribbon(q, N, w, 'Leather', 'strap', .003, closed=closed)
    for *p, w in S: o.append(lay(p, w)[2])
    rings = [(.004, -.014, A_, .0), ] if n == 1 else [(.006, -.014, A_, 0.)]
    a = np.linspace(0, math.tau, 18, endpoint=False); q, N, r = lay([(.055 * math.sin(x), .055 * math.cos(x) - .005, -.004 + .018 * -math.cos(x) * -1 * .6) for x in a], .012, True); o.append(r); o += buckle(q[4] + N[4] * .003, N[4], .014, .017, 'Brass', side=(0, 1, 0)); o.append(lay([(0, -.064, -.075), (0, -.062, -.045), (0, -.05, -.005)], .016)[2])
    if n == 2: # bound up the shin
        for z, t in ((-.34, .03), (-.34, -.03), (-.27, .03), (-.27, -.03), (-.215, 0)): o.append(lay([(.07 * math.sin(x), .07 * math.cos(x) - .005, z + t * math.cos(x)) for x in a], .009, True, K)[2])
    ship(f'Sandals_{n}', [paired(o, 'Sandals')], budget=1600, floor=.5, reach=.05); note(f'Sandals_{n}', hides=[])

# ---------------------------------------------------------------- plates on legs
def LegPlates(kind, n):
    reset(340 + n); B = body('M', feet=False); k = lambda R: into(K, R); t = lambda R: into(T_, R); m = {'Greaves': ('Steel', 'Leather', 'Bronze'), 'Cuisses': ('Steel', 'Leather', 'Steel'), 'Poleyns': ('Steel', 'Leather', 'Bronze')}[kind][n - 1]; trim_ = {'Steel': 'Steel', 'Leather': 'LeatherDark', 'Bronze': 'Bronze'}[m]; out = .027 if kind == 'Poleyns' else .022; o = []; j = 'knee'
    if kind == 'Greaves':
        c = Clay(); c.cone((0, .012, -.02), (0, .006, -.36), .056, .043, .02, K); c.cone((0, .052, -.05), (0, .036, -.33), .010 if n != 2 else .004, .006, .02, K); F = lambda P: smin(B(fold(P)) - out * .9, c(fold(P)), .02) - (.0025 * np.sin(np.clip((k(P)[:, 0] + .04) / .08, 0, 1) * math.pi * 5) if n == 3 else 0)
        o = plate(F, LEGBOX, [lambda R: (.018 if n != 3 else -.01) + (.03 if n == 3 else .012) * np.cos(np.clip(k(R)[:, 0] / .05, -1, 1) * 1.5) - k(R)[:, 2], lambda R: k(R)[:, 2] + .345 + .012 * np.cos(np.clip(k(R)[:, 0] / .05, -1, 1) * 1.5), lambda R: k(R)[:, 1] + (.012 if n != 1 else .030), lambda R: R[:, 0] - .01], .006, 760, m, bead_mat=trim_)
        for z in (-.09, -.25): o += strap_round(lambda P: B(fold(P)) - .011, K, z, .018, r=.08, metal='Brass' if n == 3 else 'Iron')
        if n == 2: o += [q for z in (-.06, -.15, -.24, -.31) for s_ in (-1, 1) for q in [nail(*stud(F, at(K, (s_ * .036, .06, z))), .0055, 'Iron')]]
    if kind == 'Cuisses':
        j = 'thigh'; F = lambda P: B(fold(P)) - .029 - (.004 * np.exp(-(t(P)[:, 0] / .010) ** 2) if n == 1 else 0); bands = ((-.15, -.385),) if n != 3 else ((-.13, -.215), (-.205, -.295), (-.285, -.385)); 
        for i, (a, b) in enumerate(bands): G = lambda P, i=i: F(P) - .003 * (len(bands) - i); o += plate(G, LEGBOX, [lambda R: a + .014 * np.cos(t(R)[:, 0] * 22) - t(R)[:, 2] + .10 * t(R)[:, 0], lambda R: t(R)[:, 2] - b, lambda R: t(R)[:, 1] + .012 + .02 * smooth(t(R)[:, 0], 0, .06), lambda R: R[:, 0] - .035], .008, 620 if len(bands) == 1 else 260, m, bead_mat=trim_)
        for z in (-.19, -.34): o += strap_round(lambda P: B(fold(P)) - .013, T_, z, .022, r=.11, angle=215)
        if n != 1: o += [nail(*stud(F, at(T_, (x, .10, z))), .0055, 'Brass' if n == 3 else 'Iron') for z in ((-.18, -.27, -.36) if n == 2 else (-.195, -.275, -.36)) for x in (-.05, .05)]
    if kind == 'Poleyns':
        c = Clay(); c.egg((0, .024, .006), (.052, .050, .056), .012, frame=K); c.egg((.052, .008, .004), (.014, .040, .036), .012, frame=K) if n != 2 else None; c.cone((0, .070, .04), (0, .070, -.03), .004, .004, .014, K); F = lambda P: smin(B(fold(P)) - out * .95, c(fold(P)), .014)
        o = plate(F, LEGBOX, [lambda R: .062 - .25 * np.abs(k(R)[:, 0]) - k(R)[:, 2], lambda R: k(R)[:, 2] + .050 - .25 * np.abs(k(R)[:, 0]), lambda R: k(R)[:, 1] + .004, lambda R: R[:, 0] - .01], .0055, 460, m, bead_mat=trim_)
        if n == 3: # with a short plate for the shin below
            o += plate(lambda P: B(fold(P)) - out * .8, LEGBOX, [lambda R: -.035 - k(R)[:, 2], lambda R: k(R)[:, 2] + .135 + .035 * np.cos(np.clip(k(R)[:, 0] / .05, -1, 1) * 1.5), lambda R: k(R)[:, 1] - .004, lambda R: R[:, 0] - .01], .006, 300, m, bead_mat=trim_)
        if n == 1: o += plate(lambda P: F(P) + .003, LEGBOX, [lambda R: .098 - .2 * np.abs(k(R)[:, 0]) - k(R)[:, 2], lambda R: k(R)[:, 2] - .040, lambda R: k(R)[:, 1] + .0, lambda R: R[:, 0] - .01], .006, 200, m)
        o += strap_round(lambda P: B(fold(P)) - .013, K, -.045 if n != 3 else -.095, .016, r=.08) + strap_round(lambda P: B(fold(P)) - .013, K, .055, .016, r=.09)
        if n == 2: o += [nail(*stud(F, at(K, (x, .09, z))), .0055, 'Brass') for x, z in ((0, .0), (.034, .022), (-.034, .022), (.030, -.026), (-.030, -.026))]
    ship(f'{kind}_{n}', [paired(o, kind, rigid=j)], budget=1600, floor=.42, reach=.08); note(f'{kind}_{n}', hides=[])
def Sabatons(n):
    reset(350 + n); c = Clay(); last(c, 1.02 + (.06 if n == 2 else 0), (.0, -.006, .030)[n - 1], thick=.004); B = body('M', feet=False); F0 = lambda P: smin(c(fold(P)), B(fold(P)) - .021, .015); q = lambda R: into(A_, R); k = lambda R: into(K, R); o = sole(1.07, (.004, 0, .02)[n - 1], .010, .006, 'LeatherDark', .008); m = ('Steel', 'Steel', 'Bronze')[n - 1]; box = ((.09, -.13, -.03), (.33, .30, .30))
    o.append(shell(lambda P: F0(P) + .003, box, [lambda R: -.20 - k(R)[:, 2], lambda R: q(R)[:, 2] + .078], .008, 420, 'LeatherDark', 'shoe', .003, .02))
    ys = np.linspace(.20, .035, (5, 4, 6)[n - 1]) + (.0, .0, .012)[n - 1]
    for i in range(len(ys) - 1): # plates that lie over each other, from the toes to the instep
        a, b = ys[i], ys[i + 1]; G = lambda P, i=i: F0(P) - .0012 * i - .0040 * np.clip((q(P)[:, 1] - b) / (a - b), 0, 1.4) * (1 if i else 0) - (.003 * np.exp(-(q(P)[:, 0] / .008) ** 2) if n != 2 else 0); front = (lambda R, a=a: a + .004 - q(R)[:, 1] - .22 * np.abs(q(R)[:, 0]) * 0 + .25 * (q(R)[:, 2] + .05)) if i else (lambda R: .30 - q(R)[:, 1]); o += plate(G, box, [front, lambda R, b=b: q(R)[:, 1] - b + .010 - .30 * (q(R)[:, 2] + .05), lambda R: q(R)[:, 2] + .070], .0055, 190 if i else 260, m, .0016 if i else 0, thick=.0025, depth=.02)
    G = lambda P: F0(P) - .0055; o += plate(G, box, [lambda R: -.245 + .02 * np.cos(k(R)[:, 0] * 30) - k(R)[:, 2], lambda R: k(R)[:, 2] + .385 + 0 * R[:, 0], lambda R: k(R)[:, 1] + .02], .006, 300, m, .0026); H = lambda P: F0(P) - .003; o += plate(H, box, [lambda R: .0 - q(R)[:, 2], lambda R: q(R)[:, 2] + .070, lambda R: .010 - q(R)[:, 1] - .35 * (q(R)[:, 2] + .03)], .006, 200, m, .0022)
    o += strap_round(lambda P: F0(P) - .0005, A_, -.030, .014, r=.06, tilt=-.0, y=.0, metal='Brass'); [o.append(nail(*stud(lambda P: F0(P) - .008, at(K, (s_ * .06, .0, -.375))), .006, 'Brass')) for s_ in (-1, 1)]
    ship(f'Sabatons_{n}', [paired(o, 'Sabatons')], budget=2400, floor=.42, reach=.06); note(f'Sabatons_{n}', hides=['BodyFeet'])

# ---------------------------------------------------------------- hands
def Handwear(kind, n):
    reset(360 + n); e = lambda R: into('elbow.r', R); w = lambda R: into(W_, R); out = []; B = body('M', feet=False)
    if kind == 'Bracers':
        F = lambda P: B(fold(P)) - .0175; box = ((.38, -.09, 1.03), (.68, .08, 1.30)); a, b = ((-.055, -.235), (-.085, -.240), (-.045, -.238), (-.10, -.235))[n - 1]; m = ('Leather', 'LeatherDark', 'Steel', 'Leather')[n - 1]; G = lambda P: F(P) - .003 * smooth(e(P)[:, 2], -.13, -.04)
        o = plate(G, box, [lambda R: a + (.018 * np.sin(np.arctan2(e(R)[:, 0], e(R)[:, 1]) + 1.2) if n != 4 else 0) - e(R)[:, 2], lambda R: e(R)[:, 2] - b] + ([lambda R: .55 * np.abs(e(R)[:, 1]) + e(R)[:, 0] + .018] if n == 1 else []), .006, 620, m, .0026, bead_mat={2: 'Leather', 4: 'LeatherDark'}.get(n, m), thick=.0035)
        if n == 1: # laced at the inside
            for z in np.linspace(a - .03, b + .02, 5): o += [tube([list(v) for v in project(np.array([at('elbow.r', (-.05, y, z + .010 * y / .02)) for y in (-.024, -.008, .008, .024)]), lambda P: F(P) - .0035, 10, .02)], .0018, 4, 'LeatherDark', 'lace')]
        if n == 2:
            for z in (-.115, -.165, -.215): o += strap_round(lambda P: F(P) - .0015, 'elbow.r', z, .016, material='Leather', r=.06, angle=130, metal='Brass')
        if n == 3:
            for z in (-.075, -.205): o += strap_round(lambda P: F(P) - .003, 'elbow.r', z, .014, material='LeatherDark', r=.07, angle=265, metal='Brass')
            o += plate(lambda P: F(P) - .006, box, [lambda R: -.085 - e(R)[:, 2] - .3 * np.abs(e(R)[:, 1]), lambda R: e(R)[:, 2] + .20 - .3 * np.abs(e(R)[:, 1]), lambda R: e(R)[:, 0] - .012], .006, 180, 'Steel', .0018)
        if n == 4: # wound cloth
            o = []; G = lambda P: F(P) - .0035 * np.abs(((e(P)[:, 2] + .012 * np.sin(np.arctan2(e(P)[:, 0], e(P)[:, 1]) + .5)) / .021) % 1 - .15) - .001 * fbm(P * 40, 2, 3); o = [shell(G, box, [lambda R: a - e(R)[:, 2], lambda R: e(R)[:, 2] - b], .0045, 900, 'Linen', 'wrap', .003, .02, eps=.0018)]
        ship(f'Bracers_{n}', [paired(o, 'Bracers')], budget=1600, floor=.42, reach=.06); return note(f'Bracers_{n}', hides=[])
    for ps in ('Fist', 'Open'): # both poses are in the file; the game leaves one out
        h = hand(ps); fr, r = FRAME[W_]; g = .0032 if kind == 'Gloves' else .0036; F = lambda P: h(P) - g; box = (at(W_, (0, 0, -.07)) - .16, at(W_, (0, 0, -.07)) + .17); L = lambda P: F(fr + P @ r.T); x = surface(lambda P: L(P) - .0004 * fbm(P * 60, 2, n), (-.10, -.08, -.22), (.06, .11, .075), .0024); put(x, at(W_, co(x))); end = (.055, .02, .045)[n - 1] if kind == 'Gloves' else .02; x = trim_to(x, lambda R: end - w(R)[:, 2]); tips = kind == 'Gloves' and n == 3; m = {'Gloves': ('Leather', 'LeatherPale@hands', 'LeatherDark'), 'Gauntlets': ('LeatherDark',) * 3}[kind][n - 1]
        if tips: x = trim_to(x, lambda R: w(R)[:, 2] + (.112 if ps == 'Open' else .095)) if ps == 'Open' else x
        l = low(x, 1050 if kind == 'Gauntlets' else 1350, name='glove'); bpy.data.objects.remove(x); set_normals(l, Clay.grad(F, co(l), .0014)); l.data.materials.append(mat(m)); o = [wrap_uv(l)]
        cuffF = lambda P, up=0.: np.maximum(np.abs(np.linalg.norm((e(P) - [0, -.0, 0])[:, :2] * [1, .9], axis=1) - np.interp(e(P)[:, 2], [-.26, -.215, -.12, -.06], [.0300, .0330, .0500 + up, .0600 + up])) - .002, -1); cb = ((.36, -.12, 1.02), (.70, .10, 1.32)); cone_ = lambda up: (lambda P: np.linalg.norm(e(P)[:, :2] * [1, .92], axis=1) - np.interp(e(P)[:, 2], [-.27, -.225, -.12, -.06], [.0305, .0335, .0480 + up, .0560 + up]))
        if kind == 'Gloves':
            top = (-.125, -.215, -.17)[n - 1]
            if n == 1: o.append(shell(cone_(.0), cb, [lambda R: top + .012 * np.sin(np.arctan2(e(R)[:, 0], e(R)[:, 1])) - e(R)[:, 2], lambda R: e(R)[:, 2] + .248], .006, 420, 'Leather', 'cuff', .003, .05)); o += strap_round(lambda P: cone_(0)(P), 'elbow.r', -.235, .013, .0005, r=.05, metal='Brass', angle=90)
            if n == 2: o.append(shell(lambda P: B(fold(P)) - .010 - .002 * np.sin(np.arctan2(e(P)[:, 0], e(P)[:, 1]) * 9), cb, [lambda R: -.205 - e(R)[:, 2], lambda R: e(R)[:, 2] + .250], .005, 300, 'Cloth@trim', 'cuff', .003, .02))
            if n == 3: o += strap_round(lambda P: F(P) - .001, W_, -.0, .018, .0005, r=.05, metal='Iron', angle=90)
        else:
            m2 = ('Steel', 'Bronze', 'Steel')[n - 1]; top = (-.085, -.11, -.13)[n - 1]; o += plate(cone_(.006 if n != 2 else .0), cb, [lambda R: top + (.020 * e(R)[:, 0] / .05) - e(R)[:, 2], lambda R: e(R)[:, 2] + .242], .006, 420, m2, .0030, depth=.09)
            G = lambda P: h(P) - .0085; back = lambda R: w(R)[:, 0] - .004; bx = (at(W_, (0, 0, -.06)) - [.12, .10, .12], at(W_, (0, 0, -.06)) + [.12, .12, .12])
            for i, (a, b) in enumerate(((.004, -.036), (-.030, -.060), (-.054, -.086)) if n != 2 else ((.004, -.086),)): o += plate(lambda P, i=i: G(P) + .0010 * i, bx, [lambda R, a=a: a - w(R)[:, 2], lambda R, b=b: w(R)[:, 2] - b, back, lambda R: .043 - np.abs(w(R)[:, 1] + .001)], .004, 110 if n != 2 else 260, m2, .0014, thick=.002, depth=.01)
            for i, (y, z, l_, r_) in enumerate(((.0315, -.0865, .94, .0100), (.0105, -.0905, 1.04, .0104), (-.0105, -.0880, .97, .0098), (-.0300, -.0810, .78, .0088))): # plates on the fingers, and knuckles
                f = math.radians((82, 14 + 4 * i)[ps == 'Open']); d = np.array([-math.sin(f), 0 if ps == 'Fist' else (.10, .03, -.04, -.12)[i], -math.cos(f)]); up = np.array([math.cos(f), 0, -math.sin(f)]); p0 = np.array((.003, y, z)); L_ = .047 * l_
                for a, b in ((.18, .92),):
                    rows = []
                    for u in (a, (a + b) / 2, b): rows.append([list(at(W_, p0 + d * L_ * u + up * (r_ + .0062) * math.cos(v) + np.array([0, 1, 0]) * (r_ + .0055) * math.sin(v))) for v in np.linspace(-1.25, 1.25, 7)])
                    V = np.array(rows).reshape(-1, 3); T = [t for i_ in range(2) for j in range(6) for q in [(i_ * 7 + j, i_ * 7 + j + 1, (i_ + 1) * 7 + j + 1, (i_ + 1) * 7 + j)] for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))]; pl = build('finger', V, np.array(T), m2)
                    if pl.data.polygons[9].normal @ Vector(FRAME[W_][1] @ up) < 0: pl.data.flip_normals()
                    o.append(wrap_uv(rim(pl, .002, .02)))
                o.append(nail(tuple(at(W_, p0 + [.0105 + (.004 if n == 3 else 0), 0, .001])), tuple(FRAME[W_][1] @ np.array([1., 0, 0])), .0085, 'Brass' if n != 3 else 'Steel'))
        out.append(paired([o[0]] + o[1:], kind + ps, glove_weights))
    ship(f'{kind}_{n}', out, budget=4000, floor=.42, reach=.05); note(f'{kind}_{n}', hides=['BodyHands'], poses=[kind + 'Fist', kind + 'Open'])
def glove_weights(P):
    """Plates of hands follow the wrist, cuffs the forearm."""
    W = np.zeros((len(P), 17))
    for s_, x in (('l', -1), ('r', 1)): z = into('wrist.' + s_, P)[:, 2]; m = P[:, 0] * x > 0; k = smooth(-z, -.028, .0); W[m, JOINTS.index('wrist.' + s_)] = k[m]; W[m, JOINTS.index('elbow.' + s_)] = 1 - k[m]
    return W
KINDS = {**{f'Trousers{x}': (lambda n, x=x: Trousers(x, n), 3) for x in 'MF'}, 'Boots': (Boots, 5), 'Slippers': (Slippers, 3), 'Sandals': (Sandals, 2), **{k: (lambda n, k=k: LegPlates(k, n), 3) for k in ('Greaves', 'Cuisses', 'Poleyns')}, 'Sabatons': (Sabatons, 3), **{k: (lambda n, k=k: Handwear(k, n), c) for k, c in (('Gauntlets', 3), ('Gloves', 3), ('Bracers', 4))}}
if __name__ == '__main__':
    for k, (f, n) in KINDS.items():
        for i in range(1, n + 1):
            if any(f'{k}_{i}'.startswith(a) for a in ARGS):
                try: f(i)
                except Exception: import traceback; print('!!', k, i, traceback.format_exc()[-700:], flush=True)
