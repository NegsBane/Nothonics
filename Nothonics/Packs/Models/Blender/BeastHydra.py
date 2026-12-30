"""Hydras with five heads and the zmey, the same body with three heads and the dragon's wings: bl.sh BeastHydra.py [Hydra_1 … Zmey_1 …]
Hydra_1 as on the sheet, Hydra_2 with longer slender necks, Hydra_3 heavy with short thick necks and high spines. Zmey_1, Zmey_2 lean and heavy. Sculpted after hydra.webp (Shapes/hydra.npz
and zmey.npz): one neck with its head, turned as the bones say. For the picture all are laid into one place (common), so they share the sheet's middle head and the one beside it.
The zmey uses the picture of the hydra."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *
import BeastDragon as D

SKIN = 'Beasts_Hydra'; H = 1700; h_ = H / 1000; at = Place(1.); m = lambda x, u, v: at((x, (.8 - u) * H, v * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.4185, body=.33, chest=.31, length=.722, neck=.77, rise=.85, skull=.09, muzzle=.24, limb=.13, tail=1.6806, sprawl=.09, drop=-1.0992, sinks=-.515, dock=-.2055, hoofs=0)
LINE = [(85, 18), (115, 8), (145, -8), (175, -22), (205, -34), (235, -44), (265, -54), (290, -60), (312, -63), (345, -64)] # from the joint of the head, mm
BELLY = [(1.3, .62), (1.05, .62), (1.075, .46), (1.08, .34), (1.06, .275), (1.0, .255), (.9, .26), (.8, .285), (.72, .275), (.62, .235), (.55, .255), (.5, .245), (.42, .205), (.34, .145), (.26, .098), (.18, .074), (0, .076), (-.1, -.1), (1.3, -.1)]
CURVE = [(-.42, 0), (-.14, 26), (.06, 74), (.24, 96), (.43, 58), (.61, -20), (.77, -78), (.90, -70), (1., -18), (1.1, 0)] # the S of a neck: along it, and how far it stands out to the throat, mm
bow = lambda t: np.interp(t, *table(*np.array(CURVE).T)) / 1000
FAR = np.array((0, 20., 0)) # where the common neck stands while the picture is made

def hydra(name, warp=None, bake=False, out=None, tris=9300, horn=1., crest=1., heads=5):
    n = range(heads); five = heads > 3; b = Beast('lizard', 'lizard', heads=heads, wings=not five, row=ROW if five else {**ROW, 'span': 2.637, 'ahead': .04}); L, rise = b.neck, b.rise; ups = [rise + .25 * (i % 2) for i in n]; roots = [b.p(f'n{i}.0') for i in n]; tops = [b.p(f'head{i}') for i in n]; n_ = b.necks; J0 = np.array((0, math.cos(rise) * L, math.sin(rise) * L)) # the joint of a head in the common place
    Ms = [Mouth([(math.cos(up) * L + f / 1000, r[2] + math.sin(up) * L + z / 1000) for f, z in LINE], i, r[:2], b.aside[i]) for i, (up, r) in enumerate(zip(ups, roots))]
    for M in Ms: M.wide = .13
    F_ = [M.R for M in Ms]; head = lambda i, x, f, z: roots[i] * (1, 1, 1) + F_[i] @ (np.array((0, math.cos(ups[i]) * L, math.sin(ups[i]) * L)) + np.array((-x, f, z)) / 1000) # places of a head; x to its left
    def guide(b):
        for u, v, rx, rz in ((1.02, .36, .24, .25), (.82, .33, .25, .24), (.64, .33, .20, .20)): b.ball('body', m(0, u, v), (rx, .24, rz), .1)
        tail_guide(b, (.17, .11, .075, .045, .018))
        for i in n:
            N = [b.p(f'n{i}.{k}') for k in range(n_)] + [tops[i]]; r = (.10, .09, .080, .075) if five else (.12, .10, .088, .08); o = F_[i] @ np.array((0, math.sin(ups[i]), -math.cos(ups[i]))); N = [q + o * bow(k / n_) for k, q in enumerate(N)]
            for k in range(n_): b.cone(f'n{i}.{k}', N[k] + (N[1] - N[0]) * (.18 if k == 0 else 0), r[k], N[k + 1], r[k + 1], .04)
            b.cone(f'head{i}', head(i, 0, 60, 0), .075, head(i, 0, 280, -45), .045, .03)
        legs_guide(b, m, ((235, 1.0, .33), (348, .938, .21), (362, 1.022, .06), (362, 1.13, .03)), ((240, .65, .31), (318, .62, .165), (322, .58, .045), (322, .68, .03)), r=((.12, .09, .065), (.14, .085, .06)), toe=.04, heel=(.04, .05))
    keep = [(head(i, 0, 150, 0), .24, .93 if five else .95) for i in n] + [(m(0, .05, .077), .16, .9)] + [(m(s * x, u, .04), .18, .7) for s in (-1, 1) for x, u in ((362, 1.10), (322, .655))]
    hang(b, 'hydra' if five else 'zmey', at, tris, keep, guide=guide, jaw=[(b.p(f'jaw{i}'), Ms[i].share(roots[i][2] + math.sin(ups[i]) * L - .20, back=.06), 22, -math.degrees(b.aside[i])) for i in n])
    for i, M in enumerate(Ms):
        M.weights(b, f'n{i}.{n_ - 1}'); M.close(b, thick=.0045)
    for i, M in enumerate(Ms):
        b.frame((*roots[i][:2], 0), b.aside[i]); h = lambda x, f, z: np.array((-x / 1000, math.cos(ups[i]) * L + f / 1000, roots[i][2] + math.sin(ups[i]) * L + z / 1000)); y = lambda f: math.cos(ups[i]) * L + f / 1000; H_ = f'head{i}'
        b.eye(H_, h(-58.5, 178.5, 28), .0168, (.88, .46, .05), .55, .30, rim=.4, rings=(0, .42, .5, .9, 1.25), sides=8)
        M.teeth(b, True, [(y(f), l) for f, l in ((300, .016), (281, .011), (260, .014), (234, .011))], r=.27); M.teeth(b, False, [(y(f), l) for f, l in ((291, .015), (268, .010))], r=.27)
        tongue(b, f'jaw{i}', (0, y(110), M.lip(y(110)) - .012), (0, y(180), M.lip(y(180)) - .004), (0, y(265), M.lip(y(265)) - .003), .022, .006, color=(.52, .20, .20))
        g = h(-50, 118, 82); b.horn(H_, [h(-34, 150, 40), g] + [g + (h(-x, f, z) - g) * (1, horn, horn) for x, f, z in ((72, 65, 112), (92, 5, 128), (100, -40, 158), (114, -78, 214))], [.026, .028, .023, .017, .011, .0015], 'Horn@horn', 6, 1, ring=.04, node='Horns')
        def thorn(bone, p, q, r, mat='Horn@horn', node='body', mir=True, sides=4): b.horn(bone, [p - (q - p) * .3, (p + q) / 2 - (0, 0, .006), q], [r, r * .72, .0012], mat, 3, 1, mir=mir, node=node)
        for p, q, r in (((64, 62, 60), (132, -20, 86), .015), ((70, 58, 24), (134, -6, 30), .013), ((70, 72, -8), (118, 18, -14), .011), ((64, 88, -36), (98, 48, -52), .009), ((40, 140, 72), (46, 96, 112), .010), ((30, 180, 48), (34, 146, 88), .008)): thorn(H_, h(-p[0], *p[1:]), h(-q[0], *q[1:]), r)
        thorn(H_, h(0, 128, 86), h(0, 82, 134), .012, mir=False)
        for f, z, l in ((284, -86, .026), (264, -88, .018)): thorn(f'jaw{i}', h(-14, f, z), h(-14, f - 8, z - l * 1000), .007)
        b.frame(); M.inside(b, color=(.40, .13, .12), thin=.0014)
    add(b, 'hydra', 'claws', at, 'Horn', on_foot, (.42, .36, .29))
    # ---- necks and heads into the common place: each face of them gets points of its own
    def ring(P): # which neck is nearest, and how far along it: below 0 is the chest
        Q = [(P - roots[i]) @ F_[i] for i in n]; A = [np.array((0, math.cos(ups[i]), math.sin(ups[i]))) for i in n]; t = np.stack([q @ a / L for q, a in zip(Q, A)], 1); r = np.stack([np.linalg.norm(q - np.clip(t[:, i:i + 1], 0, 1.4) * L * a - bow(np.clip(t[:, i:i + 1], 0, 1)) * (0, a[2], -a[1]), axis=1) for i, (q, a) in enumerate(zip(Q, A))], 1); k = r.argmin(1); return k, t[np.arange(len(P)), k] - .10
    b.region(ring(b.V)[1]);  at_, t_ = ring(b.V[b.F].mean(1)); hd = np.where(t_ > 0, at_, -1); key = b.F * 9 + (hd[:, None] + 1); u, inv = np.unique(key, return_inverse=True); vi, vh = u // 9, u % 9 - 1; b.F = inv.reshape(-1, 3); b.V, b.N, b.W, b.reg, b.bend = b.V[vi], b.N[vi], b.W[vi], b.reg[vi], b.bend[vi]; real = b.V.copy()
    def common(V, N, i): # the steeper middle neck is laid down to the others; the head as it is
        q = (V - roots[i]) @ F_[i]; n = N @ F_[i]; d = ups[i] - rise; T = np.array((0, math.cos(ups[i]) * L, math.sin(ups[i]) * L)); t = (q @ T) / L ** 2; k = smooth(t, .80, 1.02)[:, None]; R = spin((-math.degrees(d), 0, 0)); a = q @ R.T; c = q - T + J0; return a * (1 - k) + c * k + FAR, unit((n @ R.T) * (1 - k) + n * k)
    for i in n: s = vh == i; b.V[s], b.N[s] = common(b.V[s], b.N[s], i)
    def neck_t(P): q = P - FAR; e = J0 / L; o = np.array((0, e[2], -e[1])); t = (q @ e) / L; return t, q @ o - bow(t) * (1 - smooth(t, 1.0, 1.1)), q # how far along, how far from its middle to its throat
    def belly(P):
        far = P[:, 1] > 9; u = .8 + P[:, 1] / h_; f = np.minimum(within(BELLY, np.stack([u, P[:, 2] / h_], 1)) * h_, .21 + .05 * bell(u, .8, .2) - np.abs(P[:, 0]) + .3 * smooth(P[:, 2] / h_, .33, .42)); t, s, q = neck_t(P); g = np.minimum(np.minimum(s - .018 - .03 * smooth(t, .85, 1.), s * 2. + .02), (1.03 - t) * .5 + .02); return np.where(far, g, f)
    b.color = real.copy(); split(b, belly); T = TwoTone(belly, .04); f = Scales(b, 'hydra', {}, SKIN, wide=1.); f.exact = not five
    far = b.V[b.F][:, :, 1].min(1) > 9; f.PARTS = f.PARTS + ('neck',); f.part[far & (f.part == 'trunk')] = 'neck'; f.ends = (.55, .55)
    side_c = np.array([(-.2, 1.05, .40), (0, 1.055, .47), (.25, 1.085, .57), (.5, 1.078, .67), (.75, 1.052, .765), (1., 1.065, .845)]).T
    def beside(P): # the second head of the sheet, seen almost from the side
        far = P[:, 1] > 9; t, s, q = neck_t(P); d = (q - J0) * 1000; u = np.interp(t, side_c[0], side_c[1]) + s * .60; v = np.interp(t, side_c[0], side_c[2]) + s * .05; k = smooth(t, .93, 1.04); u = u * (1 - k) + (1.075 + d[:, 1] / 1790) * k; v = v * (1 - k) + (.8405 + d[:, 2] / 1700) * k; return np.where(far[:, None], np.stack([P[:, 0], (u - .8) * h_, v * h_], 1), P)
    def ahead(P): # the middle head from the front
        far = P[:, 1] > 9; t, s, q = neck_t(P); d = q - J0; v = np.interp(t, (-.2, 0, 1.), (.32, .42, .80)); k = smooth(t, .93, 1.04) * smooth(d[:, 1], .02, .10); v = v * (1 - k) + (.875 + d[:, 2] / h_) * k; return np.where(far[:, None], np.stack([P[:, 0] * .82, P[:, 1], v * h_], 1), P)
    def above(P):
        far = P[:, 1] > 9; t, s, q = neck_t(P); d = q - J0; v = np.interp(t, (-.2, 0, 1.), (.60, .66, .875)); k = smooth(t, .93, 1.04); v = v * (1 - k) + (.997 - (.311 - d[:, 1]) / 2.533) * k; return np.where(far[:, None], np.stack([P[:, 0], (v * 1.49 - .8) * h_, P[:, 2]], 1), P)
    f.fits = dict(right=Exact('hydra', 'right', h_, (.8, 0), other=beside), front=Exact('hydra', 'front', h_, (.47, 0), other=ahead), back=Exact('hydra', 'back', h_, (.47, 0)), top=Exact('hydra', 'top', h_ * 1.49, (.29, .8 / 1.49), other=above)); under = Exact('hydra', 'bottom', h_ * 1.49, (.29, .8 / 1.49), other=above); crisp(f, .6); crisp(under, .6)
    f.allow = lambda name, P: np.where(P[:, 1] > 9, 1., np.where(P[:, 1] < .2, .0, 1.)) if name == 'front' else np.where((P[:, 1] > 9) | (P[:, 2] > .8), .0, 1.)
    lp = lambda P: np.interp((P[:, 1] - FAR[1] - J0[1]) * 1000, *np.array(LINE).T) / 1000 + J0[2]; cor = FAR[1] + J0[1] + .085
    def after(C, P, N, h):
        k = (smooth(-N[:, 2], .45, .8) * ((np.abs(P[:, 0]) < .20) & (P[:, 1] < 9)))[:, None]; D = under.look(P); ok = under.inside(P)[:, None]; C = C * (1 - k * ok) + D * .85 * k * ok; far = P[:, 1] > 9; t = np.where(far, neck_t(P)[0] - .10, ring(P)[1]); lo = belly(P) > 0
        for m in (lo, ~lo): # necks and chest are lit differently on the sheet: where they meet, both come to one color
            u_, d_ = m & far & (t < .10), m & ~far & (t > -.12) & (P[:, 1] > .25)
            if u_.sum() > 50 and d_.sum() > 50: a_, c_ = np.median(C[u_], 0), np.median(C[d_], 0); r = (c_ / a_) ** .5; print('## neck to chest', np.round(r ** 2, 2)); up_ = (1 - smooth(t, .02, .55))[:, None]; dn_ = (smooth(t, -.55, -.03) * smooth(P[:, 1], .0, .3))[:, None]; C = np.where(m[:, None], np.where(far[:, None], C * (1 + (r - 1) * up_), C * (1 + (1 / r - 1) * dn_)), C)
        d = np.abs(P[:, 2] - lp(P)); near = (P[:, 1] > cor - .006) * (h > .5) * (1 - smooth(d, .0015, .006)); return C * (1 - .75 * near[:, None])
    T.then = after; f.lay(bake=bake, after=T.after, face=.3); T.mark(b, SKIN); far = b.V[:, 1] > 9; N = b.N.copy(); n0 = b.N
    b.V = b.color.copy(); b.color = np.ones((len(b.V), 3)); low = mesh(b.V, b.F); nn = nrm(low); bpy.data.objects.remove(low)
    q, i = np.unique(np.round(b.V * 5000).astype(np.int64), axis=0, return_inverse=True); i = i.ravel(); s = np.stack([np.bincount(i, nn[:, c]) for c in range(3)], 1); nn = unit(s)[i]; b.N = np.where(far[:, None], nn, unit(N * .5 + nn * .5)); b.find()
    # plates and spines
    rows = []; u = 1.0
    while u > .03:
        hw = np.interp(u, (0, .04, .12, .2, .28, .36, .44, .52, .6, .7), (.006, .016, .034, .050, .068, .088, .110, .14, .165, .19)); l = .040 + .080 * smooth(u, .03, .6); w = hw * (.86 - .06 * smooth(u, .3, .7)); rows.append((Y(u), w, l, (.010 + .040 * smooth(u, 0., .4)) * (1 + .5 * bell(u, .86, .12)) * crest)); u -= l / h_ * .82
    tiles(b, f, rows, SKIN + '@spines')
    n_up = lambda i: F_[i] @ np.array((0, -math.sin(ups[i]), math.cos(ups[i]))) # to the nape
    def spine(p, d, l, r, bone=None): j = b.kd.find(Vector(p))[1]; b.horn(bone or list(b.id)[int(np.argmax(b.W[j]))], [p - d * r, p + d * l * .5 + (0, 0, .004), p + d * l], [r, r * .62, .0015], 'Horn@spines', 4, 1, mir=False, node='Spines')
    for i in n:
        for t in np.linspace(.20, 1.06, 7 if five else 9):
            e = F_[i] @ np.array((0, math.cos(ups[i]), math.sin(ups[i]))); o = n_up(i); c = roots[i] + e * L * t - n_up(i) * bow(t); hit = b.tree.ray_cast(Vector(c + o * .5), Vector(-o), .6)
            if hit[0] is not None: spine(np.array(hit[0]), unit(o - e * .75), .062 * crest, .014)
    for x, a, c, r in ((150, (.93, .485), (.862, .572), .030), (175, (.985, .475), (.925, .555), .026), (200, (1.02, .445), (.965, .505), .022)):
        for s in (-1, 1): p, q = m(s * x, *a), m(s * (x + 34), *c); spine(p, unit(q - p), np.linalg.norm(q - p) * crest * .62, r * .8)
    for x, a, c, r, e_ in ((400, (.925, .20), (.885, .235), .019, 'F'), (406, (.93, .165), (.895, .185), .015, 'F'), (322, (.545, .145), (.525, .172), .016, 'B')):
        for s, k in ((-1, 'r'), (1, 'l')): p, q = m(s * x, *a), m(s * (x + 14), *c); spine(p, unit(q - p), np.linalg.norm(q - p) * 1.2, r, e_ + k + '.knee')
    if not five: # the dragon's wings on its lower back
        W_ = lambda u, v, z: np.array(((u - .63) * D.h_ * 1.9, (v * 1.9 + .06 - 1.2) * D.h_ + .02, z * D.h_ - .17)); D.wings(b, W_, D.BOX, SKIN + '@coat', lambda uv, run: picture(f, np.stack([np.zeros(len(uv)), Y(.86) - uv[:, 1] * .42, m(0, 0, .37)[2] + .14 * (np.abs(2 * uv[:, 0] - 1) - .5)], 1), 'side', 'trunk'))
    boxed(b, 0)
    C = np.array([head(i, 0, 40, -10) for i in n]); k_ = 1.06 if five else 1.14
    def big(P): # heads a little larger, as the sheet's, and nodding; the middle one of five highest
        d = np.linalg.norm(P[:, None] - C[None], axis=2); own = d.argmin(1); d = d.min(1); Q = P.copy()
        for i in n:
            s = own == i; w = (1 - smooth(d[s], .30, .46))[:, None]; q = P[s] - C[i]; g = q @ F_[i]; y = smooth(g[:, 1], -.12, .10)[:, None]; Q[s] = P[s] + w * (((g * k_) @ spin((-13, 0, 0)).T * y + g * k_ * (1 - y)) @ F_[i].T - q)
            if five and i == 2: Q[s, 2] += .085 * smooth(P[s, 2], .85, 1.30) * (1 - smooth(np.abs(P[s, 0]), .16, .26)) * smooth(P[s, 1], .35, .5)
        return Q
    bend(b, (lambda P: warp(big(P))) if warp else big); b.write(out or 'Beasts/' + name)
R0 = np.array((0, .40, .74))
def necks(P, long=1., thick=1., wide=1., low=0.):
    P = P.copy(); far = smooth(np.linalg.norm(P - R0, axis=1) * (P[:, 2] > .74), .15, .60); up = far * smooth(P[:, 2], .85, 1.15); P = P + (P - R0) * (np.array((.3, .7, 1.)) * (long - 1)) * up[:, None]; body = (1 - smooth(np.abs(P[:, 0]), .24, .50)) * (1 - smooth(P[:, 2], .75, 1.0)); P[:, 0] *= 1 + (wide - 1) * body * bell(P[:, 1], 0, .6) * smooth(P[:, 2], .15, .35); P[:, 2] -= low * body * bell(P[:, 1], .02, .45) * smooth(P[:, 2], .28, .40) * (1 - smooth(P[:, 2], .5, .8)); return P
LEAN, STOUT = lambda P: necks(P, 1.16, wide=.90), lambda P: necks(P, .87, wide=1.16, low=.04)
MAKE = {'Hydra_1': dict(bake=True), 'Hydra_2': dict(warp=LEAN, horn=1.2, crest=.8), 'Hydra_3': dict(warp=STOUT, horn=.8, crest=1.4),
    'Zmey_1': dict(warp=lambda P: necks(P, 1.06, wide=.95), heads=3, tris=8900, horn=1.25), 'Zmey_2': dict(warp=lambda P: necks(P, .90, wide=1.14, low=.03), heads=3, tris=8900, horn=.85, crest=1.35)}
def make(n): hydra(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
