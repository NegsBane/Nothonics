"""People: helmets. bl.sh People_Helmets.py Helmet SkullCap_2 … (beginnings of names)

Kinds, each in several versions: SkullCap (light caps over padding), Helmet (open, with a guard for the nose), Sallet (closed at
the cheeks), CrestedHelm (for those who lead: a crest, horns, wings, a horse's tail), KettleHat (a brim all around) and GreatHelm (the
whole head inside). The Wardrobe chooses among the first four for the word `helmet`.

A helmet is a bowl turned around the skull that all human-like heads share (see People_Hats.py), cut open where the face is, with
a rolled edge and an inside, and then what makes it read: bands, rivets, a ridge, a bar over the nose, cheek plates, mail, straps.
It sits closer than a hat, 15 mm from the skull, because no hair is worn under it: Parts.json says `hair` 'hide', and `ears`
'hide' where even long ears are inside. Only kettle hats leave the hair: 'flat', which is hair that lies down.
The triangles are counted while it is made, so that nothing has to be taken away afterwards: that would eat the rivets first.
Helmets are armor: nothing on them is made to hurt."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from People_Hats import *
from People_Hair import Jaw

G = .015 # from the skull to the plate: padding and a finger's room
A0 = np.radians(sorted({*range(0, 67, 6), *range(78, 175, 12), 180})); ANG = np.concatenate([A0, math.tau - A0[-2:0:-1]]) # more points where the face is cut out
def th(R): return np.degrees(np.arctan2(np.abs(L(R)[:, 0]), L(R)[:, 1] - CY))
def z_(R): return L(R)[:, 2]
def x_(R): return np.abs(L(R)[:, 0])
def front(R, f, y=.02): return np.where(L(R)[:, 1] > y, f, 1.) # a clip that only cuts the face side
def by_angle(ths, zs): return lambda R: z_(R) - np.interp(th(R), ths, zs) # keeps what is above a line that goes around the head
def three(prof): return [(p[0], p[0], p[1]) if len(p) == 2 else tuple(p) for p in prof]
def spun(prof, mat_, wob=None, name='bowl', A=ANG):
    """A shape around the skull, as turned(). prof: (out, z) or (out sideways, out to front and back, z): how far from the skull, how high above the chin; -9 closes it. A: the angles from the front, in radians."""
    n = len(A); V = []; ring = []; run = [0]; prof = three(prof)
    for i, (rx, ry, z) in enumerate(prof):
        P = np.array([[0, CY, z]]) if rx < -5 else np.stack([(RX + rx) * np.sin(A), CY + (RY + ry) * np.cos(A), np.full(n, z)], 1)
        if wob: P = wob(A if len(P) > 1 else np.zeros(1), i, P)
        if i: run.append(run[-1] + math.hypot(max(rx, -RX) - max(prof[i - 1][0], -RX), z - prof[i - 1][2]))
        ring.append(list(range(len(V), len(V) + n)) if len(P) > 1 else [len(V)] * n); V += list(P + HO)
    F, U = [], []; whole = abs((A[-1] - A[0]) % math.tau) > 5.5 # all the way around: the last joins the first
    for i in range(len(prof) - 1):
        for j in range(n if whole else n - 1):
            k = (j + 1) % n; f = []
            for x in ((ring[i][j], A[j], i), (ring[i][k], A[k] if k else math.tau, i), (ring[i + 1][k], A[k] if k else math.tau, i + 1), (ring[i + 1][j], A[j], i + 1)):
                if all(x[0] != y[0] for y in f): f.append(x)
            if len(f) > 2: F.append([x[0] for x in f][::-1]); U += [(x[1] * .10, run[x[2]]) for x in f][::-1]
    o = new(name, V, F, mat_, U); act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
    f = o.data.polygons[max(len(prof) - 3, 0) * (n if whole else n - 1)]; c = np.array(f.center) - HO - [0, CY, np.mean([p[2] for p in prof])]
    if np.array(f.normal) @ c < 0: o.data.flip_normals()
    return o
def skull(z0=.150, g=G, up=.092, m=7, low=()):
    """The profile of a bowl that follows the head from z0 to the crown. low: more (out, z) below it, the lowest first."""
    top = .138 + up; z = z0 + (top - z0) * (1 - (1 - np.linspace(0, 1, m + 1)[:-1]) ** 1.7); f = np.sqrt(np.maximum(1 - (np.maximum(z - .138, 0) / up) ** 2, 0))
    return [*low] + [((.0765 + g) * a - RX, (.098 + g) * a - RY, b) for a, b in zip(f, z)] + [(-9, top)]
def dome(z0, top, g=G, a=2., b=2., m=8, low=()):
    """A bowl of a simpler shape: round with a and b at 2, pointed with less."""
    u = 1 - (1 - np.linspace(0, 1, m + 1)[:-1]) ** 1.6; return [*low] + [((RX + g) * (1 - x ** a) ** (1 / b) - RX, z0 + (top - z0) * x) for x in u] + [(-9, top)]
def at_(prof, a, out=0.):
    """Points on a profile at the angle a from the front, and the directions away from it."""
    p = np.array([q for q in three(prof) if q[0] > -5]); P = np.stack([(RX + p[:, 0]) * math.sin(a), CY + (RY + p[:, 1]) * math.cos(a), p[:, 2]], 1); r = np.hypot(P[:, 0], P[:, 1] - CY); t = np.stack([np.gradient(r), np.gradient(p[:, 2])], 1); t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
    if t[len(t) // 2, 1] < 0: t = -t # upwards
    N = np.stack([t[:, 1] * math.sin(a), t[:, 1] * math.cos(a), -t[:, 0]], 1); return P + N * out + HO, N
def over(prof, z0, z1):
    """The line from the brow at z0 over the top to the neck at z1, with the directions away from the bowl."""
    F_, NF = at_(prof, 0.); B_, NB = at_(prof, math.pi); kf = F_[:, 2] - HO[2] >= z0; kb = B_[:, 2] - HO[2] >= z1; top = HO + [0, CY, max(q[-1] for q in prof)]; return np.concatenate([F_[kf], [top], B_[kb][::-1]]), np.concatenate([NF[kf], [[0, 0, 1.]], NB[kb][::-1]])
def sheet(o, clips=(), r=.0028, thick=.0035, depth=.022, edge=None, fine=2.5, wear=1, much=.16):
    """Cuts a turned shape where the clips say (each keeps where it is above 0) and gives it a rolled edge and an inside. edge: what the roll is made of. fine: the marks of the hammer are so much smaller than on large plates."""
    m = o.data.materials[0].name; o = trim_to(o, *clips) if clips else o; V, T = arrays(o); b = bead(V, T, r, edge or m, .022, 3, least=.06) if r else []; l = wrap_uv(rim(o, thick, depth, N=nrm(o))); worn(l, wear, much) if much else None; return [finer_uv(q, fine) for q in (l, *b)]
def finer_uv(o, k):
    l = o.data.uv_layers.active.data; u = np.empty(len(l) * 2, np.float32); l.foreach_get('uv', u); l.foreach_set('uv', u * k); return o
def worn(o, seed=1, much=.16, f=14.):
    """Stains and soot in patches, as paint."""
    return paint(o, np.clip(1 - much * np.clip(fbm(co(o) * f, 3, seed) * 1.6 + .25, 0, 1), 0, 1))
def strip(prof, a, width, mat_, out=.0008, thick=.0022, lo=None, hi=None, across=True, name='band'):
    """A band riveted along the bowl at the angle a; across: on to the other side over the top."""
    P, N = at_(prof, a, out); k = (P[:, 2] - HO[2] >= (lo if lo is not None else -1)) & (P[:, 2] - HO[2] <= (hi if hi is not None else 9)); P, N = P[k], N[k]
    if across: Q, M = at_(prof, a + math.pi, out); top = HO + [0, CY, max(q[-1] for q in prof) + out]; P = np.concatenate([P, [top], Q[k][::-1]]); N = np.concatenate([N, [[0, 0, 1.]], M[k][::-1]])
    return finer_uv(ribbon(P, N, width, mat_, name, thick, edge=False), 2.5)
def arc(rx, ry, z, a0, a1, width, mat_, n=9, out=.001, thick=.0025, lift=None):
    """A band along a part of a ring: from the angle a0 to a1 in degrees."""
    a = np.radians(np.linspace(a0, a1, n)); P = HO + np.stack([(RX + rx + out) * np.sin(a), CY + (RY + ry + out) * np.cos(a) + (lift(a) if lift else 0), z + 0 * a], 1); return finer_uv(ribbon(P, np.stack([np.sin(a), np.cos(a), 0 * a], 1), width, mat_, 'bar', thick, edge=False), 2.5)
def hoop(z, h, out, mat_, thick=.0026): return finer_uv(band(z, h, out, mat_, 32, thick), 2.5)
def rivet(p, out, r=.0035, mat_='Steel'):
    """The head of a rivet: few triangles, as there are many."""
    o = lathe([(r, -.25 * r), (.72 * r, .34 * r), (0, .52 * r)], 5, mat=mat_, name='rivet'); o.data.transform(Matrix.Translation(Vector(p)) @ Vector((0, 0, 1)).rotation_difference(Vector(out)).to_matrix().to_4x4()); return o
def rivets(prof, z, n, mat_='Steel', r=.0036, out=.002, skip=None, start=0.):
    """A row of heads around the bowl at the height z. skip(degrees from the front) leaves some out."""
    p = np.array([q for q in three(prof) if q[0] > -5]); i = np.argsort(p[:, 2]); rx, ry = np.interp(z, p[i, 2], p[i, 0]), np.interp(z, p[i, 2], p[i, 1]); o = []
    for a in np.arange(n) / n * math.tau + start:
        if skip and skip(math.degrees(abs((a + math.pi) % math.tau - math.pi))): continue
        d = np.array([math.sin(a), math.cos(a), 0]); o.append(rivet(HO + [(RX + rx + out) * d[0], CY + (RY + ry + out) * d[1], z], d, r, mat_))
    return o
def nasal(prof, z0, z1=.066, width=.017, mat_='Steel', flare=1.35, y1=.134, thick=.0045):
    """The bar over the nose, from the rim at z0 down to z1, a little away from the face, with a ridge down its middle."""
    p0 = at_(prof, 0.)[0]; y0 = np.interp(z0 + .012, p0[:, 2] - HO[2], p0[:, 1] - HO[1]); t = np.linspace(0, 1, 6); z = z0 + .016 + (z1 - z0 - .016) * t; y = y0 + .0015 + (y1 - y0) * np.sin(np.clip((t - .12) / .88, 0, 1) * math.pi / 2) ** 1.2; P = HO + np.stack([0 * t, y, z], 1); w = width * np.interp(t, [0, .15, .7, 1], [1.5, 1.05, 1., flare]); T = np.gradient(P, axis=0); N = np.stack([0 * t, -T[:, 2], T[:, 1]], 1); N /= np.linalg.norm(N, axis=1, keepdims=True)
    return [finer_uv(ribbon(P, N, w, mat_, 'nasal', thick), 2.5), tube([list(q) for q in P + N * (thick + .0002)], [.0026] * 5 + [.0016], 4, mat_, 'ridge')]
def aventail(g=G, top=.140, low=-.052, face=60., waves=7, flare=1.):
    """Mail that hangs from the rim to the shoulders and leaves the face free: face is the angle where it begins, 0 for mail all around."""
    prof = [(g + .040 * flare, low), (g + .020 * flare, low + .030), (g + .004, low + .075), (g - .002, (top + low + .075) / 2 + .02), (g - .0035, top)]; o = spun(prof, 'People_Mail', name='mail', A=np.radians(np.arange(0, 360, 12)))
    o = trim_to(o, *([lambda R: (th(R) - face) * .0015] if face else []), lambda R: z_(R) - low - .006 - .007 * np.cos(np.radians(th(R)) * waves)); return wrap_uv(rim(o, .003, .006, N=nrm(o)))
JAW = []
def jaw(): JAW.append(Jaw()) if not JAW else None; return JAW[0]
def collar(g, top, low, waves=7, out=.034):
    """Mail around the neck, from inside a helmet down to the shoulders."""
    o = trim_to(spun([(g + out, low), (g + out * .4, (low + top) / 2), (g, top)], 'People_Mail', name='mail', A=np.radians(np.arange(0, 360, 12))), lambda R: z_(R) - low - .005 - .005 * np.cos(np.radians(th(R)) * waves)); return wrap_uv(rim(o, .003, .006, N=nrm(o)))
def chin_strap(mat_='LeatherDark', top=.142, wide=.011, metal='Brass', x=RX + G - .004):
    """From both temples under the chin, lying on a broad jaw, with a buckle on the left cheek."""
    o = []; H = jaw()
    for s in (-1, 1):
        Q = np.array([list(v) for v in curve([HO + [s * x, -.004, top]] + [HO + np.array(q) * [s, 1, 1] for q in ((.080, .012, .095), (.068, .030, .040), (.040, .050, -.008), (0, .058, -.020)) if q[2] < top - .015], 2)]); k = Q[:, 2] - HO[2] < .10; Q[k] = project(Q[k], lambda P: H(P) - .0035, 10, .03); N = Clay.grad(H, Q, .004); N[~k] = [s, 0, 0]; o.append(ribbon(Q, N, wide, mat_, 'strap', .0028, edge=False))
        if s < 0 and metal: i = len(Q) // 2; o += [tube([list(q) for q in buckle_ring(Q[i] + N[i] * .004, N[i], Q[i + 1] - Q[i], wide * .85)], .0013, 4, metal, 'buckle', closed=True)]
    return o
def buckle_ring(p, out, along, w):
    out = np.array(out, float) / np.linalg.norm(out); u = np.array(along, float); u -= out * (u @ out); u /= np.linalg.norm(u); v = np.cross(out, u); return [p + u * a * w * .8 + v * b * w for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
def padding(z_top, mat_='Linen', g=.0125, ties=True, line=None):
    """The padded cap that is worn under steel: what shows of it below the rim, around the ears and the neck, tied under the chin. It hangs wide enough for a beard."""
    line = line or by_angle([0, 40, 54, 61, 80, 130, 180], [.170, .162, .150, .046, .034, .014, .006]); o = trim_to(spun([(g + .007, -.004), (g + .005, .020), (g + .005, .050), (g + .004, .085), (g + .001, .120), (g, z_top)], mat_, name='padding'), line)
    return [wrap_uv(rim(o, .004, .012, N=nrm(o)))] + (chin_strap(mat_, .060, .008, None) if ties else [])
def window(a0, a1, z0, z1, r=.012, slant=0.):
    """Keeps a field with round corners: between the angles a0 and a1 from the front, between the heights z0 and z1. slant: degrees that its lower end is further to the front."""
    def f(R): z = z_(R) - (z0 + z1) / 2; s = (th(R) - (a0 + a1) / 2 - slant * z / (z1 - z0)) * .0016; qx = np.abs(s) - (a1 - a0) * .0008 + r; qz = np.abs(z) - (z1 - z0) / 2 + r; return r - np.hypot(np.maximum(qx, 0), np.maximum(qz, 0)) - np.minimum(np.maximum(qx, qz), 0)
    return f
def ridge(h=.004, w=.075, z0=.14, back=1.):
    """A keel from the brow over the crown to the neck, for spun()."""
    def f(a, i, P):
        if len(P) == 1: return P + [0, 0, h * .8]
        e = np.exp(-(np.sin(a) / w) ** 2) * smooth(P[:, 2], z0, z0 + .02) * np.where(np.cos(a) < 0, back, 1.); t = smooth(P[:, 2], .17, .225); return P + np.stack([np.sin(a) * (1 - t), np.cos(a) * (1 - t), t], 1) * (h * e)[:, None]
    return f
def uneven(amp=.0009, seed=0, dents=()):
    """Not quite round, as hammered by hand. dents: (angle in degrees, height, depth) of blows it has taken."""
    def f(a, i, P):
        d = noisy(a, amp, seed * 31 + i, 1.5) if len(P) > 1 else np.zeros(1)
        for a0, z0, deep in dents: d = d - deep * np.exp(-(((a - math.radians(a0) + math.pi) % math.tau - math.pi) / .16) ** 2 - ((P[:, 2] - z0) / .022) ** 2)
        return P + np.stack([np.sin(a), np.cos(a), 0 * a], 1) * d[:, None]
    return f
def forward(k=.012, z1=.125):
    """More room in front of nose and mouth below z1, for spun()."""
    return lambda a, i, P: P + np.stack([0 * a, k * smooth(np.cos(a), .15, .95) * smooth(-P[:, 2], -z1 - .02, -z1 + .01), 0 * a], 1) if len(P) > 1 else P
def tail(k=.04, z1=.135, z0=.06, e=1.5, drop=0.):
    """Sweeps the lower edge out over the neck, for spun()."""
    def f(a, i, P):
        if len(P) == 1: return P
        q = np.clip((z1 - P[:, 2]) / (z1 - z0), 0, 1) ** e * smooth(-np.cos(a), .1, .9); return P + np.stack([np.sin(a) * k * q, np.cos(a) * k * q, -drop * q], 1)
    return f
def leaning(k=.02, z0=.16, z1=.26):
    """The point of a bowl sits further back, for spun()."""
    return lambda a, i, P: P - np.stack([0 * P[:, 0], k * smooth(P[:, 2], z0, z1) ** 1.3, 0 * P[:, 0]], 1)
def after(*ws): return lambda a, i, P: [P := w(a, i, P) for w in ws][-1]
SIDES = np.radians(np.concatenate([np.arange(26, 115, 8), np.arange(-114, -25, 8)])); BEHIND = np.radians(np.arange(90, 271, 12))
def cheeks(mat_, g=G + .004, top=.134, low=.016, a0=38., a1=98., edge=None, wear=3, slant=14., r=.0022, fine=2.5):
    """Plates that hang from under the band over the cheeks and ears, with room for a broad jaw and a beard."""
    prof = [(g - .003, low - .012), (g - .002, low + .016), (g - .001, .060), (g, .090), (g, .115), (g - .002, top + .008)]; o = sheet(spun(prof, mat_, name='cheek', A=SIDES), [window(a0, a1, low, top + .004, .018, slant)], r, .003, .012, edge, fine, wear)
    return o + [q for d in (-12, 12) for s in (-1, 1) for q in rivets(prof, top - .010, 1, 'Brass', .003, .0032, start=s * math.radians((a0 + a1) / 2 + d))]
def lames(mat_, zs=((.112, .074), (.082, .044)), g=G, a0=98., flare=.011, edge=None, wear=4, fine=2.5):
    """Plates over the neck, each a little wider than the one above."""
    o = []
    for i, (z1, z0) in enumerate(zs): q = g + .002 + i * .004; o += sheet(spun([(q + flare * (1 + .5 * i), z0), (q + flare * .35, (z0 + z1) / 2), (q, z1)], mat_, name='lame', A=BEHIND), [lambda R: (th(R) - a0) * .0016], .0018 if edge else 0, .003, .012, edge, fine, wear + i)
    return o
def spectacles(mat_, g=G + .0012, edge=None, wear=5, low=.080):
    """A guard around both eyes and over the nose, riveted to the rim, with room for brows and cheekbones."""
    A = np.radians(np.arange(-72, 72.1, 6)); o = spun([(g, z) for z in np.linspace(.072, .142, 8)], mat_, forward(.013, .128), 'guard', A); ell = lambda R, rx, rz: ((x_(R) - .034) / rx) ** 2 + ((z_(R) - .110) / rz) ** 2
    return sheet(o, [lambda R: np.maximum(1 - ell(R, .0345, .0315), np.minimum(.011 - x_(R), z_(R) - low + .008) * 40), lambda R: ell(R, .0255, .0185) - 1, lambda R: .140 - z_(R)], .002, .003, .005, edge, 2.5, wear)
def dark(rx, ry, z0, z1, a=62.):
    """What is seen through slits when no head is inside: a black wall a little behind them."""
    A = np.radians(np.linspace(-a, a, 9)); o = wrap_uv(spun([(rx, ry, z0), (rx, ry, z1)], 'LeatherDark', name='dark', A=A)); return paint(o, np.full(len(o.data.vertices), .03))
def crest(prof, mat_='People_Hair@trim', z0=.170, z1=.118, high=.062, n=11, lean=.30, holder='Bronze', wide=.036):
    """Stiff hair that stands in a row from the brow over the crown to the neck, in a holder."""
    P, N = over(prof, z0, z1); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); t = np.linspace(0, s[-1], n); P = np.stack([np.interp(t, s, P[:, i]) for i in range(3)], 1); N = np.stack([np.interp(t, s, N[:, i]) for i in range(3)], 1); N /= np.linalg.norm(N, axis=1, keepdims=True)
    o = [tube([list(q) for q in P + N * .004], .0068, 5, holder, 'holder')]; grow_ = np.interp(np.linspace(0, 1, n), [0, .15, .8, 1], [.6, 1, 1, .7])
    lines = np.array([[p + nn * (.004 + high * g_ * u) + np.array([dx * (1 + u), -lean * high * u * u, 0]) for u in np.linspace(0, 1, 4)] for p, nn, g_ in zip(P, N, grow_) for dx in (-.007, .007)]); k = locks(None, lines, wide, .010, back=True, tip=.5, root=.9, roll=.8, N=lambda Q: np.repeat([[np.sign(Q[-1, 0] + 1e-9), 0, 0.]], len(Q), 0)); k.data.materials.clear(); k.data.materials.append(mat(mat_)); return o + [k]
def horns(prof, z=.186, mat_='Horn@horn', l=.105, r=.019, socket='Brass', fwd=.10):
    """A horn on each side, in a socket: they curve up and end blunt."""
    o = []; u = np.array([0, 0, 1.]); f = np.array([0, 1., 0])
    for s in (-1, 1):
        P, N = at_(prof, s * math.pi / 2); i = np.argmin(np.abs(P[:, 2] - HO[2] - z)); p, nn = P[i], N[i] / np.linalg.norm(N[i]); Q = curve([p - nn * .006, p + nn * l * .30 + u * l * .06, p + nn * l * .58 + u * l * .34, p + nn * l * .66 + u * l * .72 + f * l * fwd, p + nn * l * .60 + u * l * 1.02 + f * l * fwd * 1.6], 3); m = len(Q)
        o += [tube([list(q) for q in Q], [r * (1 - .80 * (j / (m - 1)) ** 1.25) for j in range(m)], 7, mat_, 'horn'), tube([list(p - nn * .004), list(p + nn * .013)], [r * 1.24, r * 1.12], 8, socket, 'socket')]
    return o
def wings(prof, z=.172, a=84., mat_='Brass', n=5, l=.118):
    """Feathers of metal that fan out from each temple, as in the old stories."""
    o = []
    for s in (-1, 1):
        P, N = at_(prof, s * math.radians(a)); i = np.argmin(np.abs(P[:, 2] - HO[2] - z)); p, out = P[i] + N[i] * .0015, N[i] / np.linalg.norm(N[i]); out[2] = 0; out /= np.linalg.norm(out)
        for j in range(n): t = j / (n - 1); b = math.radians(8 + 64 * t); d = np.array([0, -math.cos(b) * .8, math.sin(b)]) + out * (.60 - .25 * t); o.append(leaf(p - d * .006, d, out + [0, .9, 0], l * (.68 + .32 * math.sin(t * 2.6 + .3)), .032, mat_, .08)) # they show their flat side to the front as well
        o.append(nail(tuple(p), tuple(out), .0105, mat_))
    return o
def visor(mat_, y0=.040, tip=(.192, .072), rx=.086, rz=.070, zc=.084, n=20, e=2.6, f=1., edge=None, wear=7):
    """A pointed visor: rings from the face forward to a blunt end, with a slit for each eye on its upper side and holes to breathe on its right. Both are cut around points of the mesh."""
    T = [0, .13, .26, .38, .48, .56, .60, .64, .72, .78, .84, .90, .95]; a = np.arange(n) / n * math.tau; m = len(T); V = []; F = []
    for t in T: k = (1 - t ** e) ** f; V += list(HO + [0, y0 + (tip[0] - y0) * t, zc + (tip[1] - zc) * t] + np.stack([rx * k * np.cos(a), 0 * a, rz * k * np.sin(a)], 1))
    V.append(HO + [0, tip[0] + .003, tip[1]]); F = [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for i in range(m - 1) for j in range(n)] + [((m - 1) * n + j, (m - 1) * n + (j + 1) % n, m * n) for j in range(n)]; o = new('visor', V, F, mat_)
    if np.array(o.data.polygons[0].normal) @ (np.array(o.data.polygons[0].center) - HO - [0, y0, zc]) < 0: o.data.flip_normals()
    def place(R): p = L(R); t = np.clip((p[:, 1] - y0) / (tip[0] - y0), 0, 1); k = np.maximum((1 - t ** e) ** f, 1e-3); return t, np.degrees(np.arctan2((p[:, 2] - zc - (tip[1] - zc) * t) / (rz * k), np.abs(p[:, 0]) / (rx * k))), p[:, 0] # how far along, and how far around from the side upwards
    def slit(R): t, phi, _ = place(R); return np.maximum.reduce([np.abs(t - .60) - .0397, 18.1 - phi, phi - 89.9]) # between two rings, from the side up to a post in the middle
    def breath(R): t, phi, x = place(R); return np.where(x > 0, np.min([np.abs(t - T[i]) / .06 + np.abs(phi + 18 * j) / 18. for i in (8, 10) for j in (1, 3)], 0) - .55, 1.)
    return sheet(o, [slit, breath], .0026, .003, .012, edge, 2.5, wear)
def horsetail(p, mat_='People_Hair@trim', n=9, holder='Brass'):
    """Hair that springs from the point of a helmet and falls behind it."""
    r = np.random.RandomState(3); lines = np.array([[p + np.array([sx * (.3 + u), -(.150 + .02 * k) * u ** .75, .030 + .040 * math.sin(u * math.pi) - (.17 + .03 * k) * u * u]) for u in np.linspace(0, 1, 7)] for sx, k in zip(np.linspace(-.03, .03, n), r.uniform(-1, 1, n))]); k = locks(None, lines, .030, .008, back=True, tip=.4, root=.8, roll=.5, N=lambda Q: np.repeat([[0, -.6, .8]], len(Q), 0)); k.data.materials.clear(); k.data.materials.append(mat(mat_))
    return [lathe([(.011, -.004), (.008, .004), (.0055, .012), (.0065, .026), (.004, .032), (0, .034)], 7, at=tuple(p), mat=holder, name='knob'), k]
def turned_about(o, p, d, degrees): o.data.transform(Matrix.Translation(Vector(p)) @ Matrix.Rotation(math.radians(degrees), 4, Vector(d).normalized()) @ Matrix.Translation(-Vector(p))); return o
def count(objs): return sum(len(arrays(q)[1]) for q in objs)
def ship_helm(name, objs, ears='hide', hair='hide', W=None, budget=3000, soft=(), **k):
    """Joins and writes a helmet. It turns with the head as one stiff thing; with W, or for the pieces in `soft`, what hangs below the chin gives way to the neck."""
    by = {}; [by.__setitem__(q.name.split('.')[0], by.get(q.name.split('.')[0], 0) + count([q])) for q in objs]; print('   ', name, count(objs), 'triangles as made', by if count(objs) > budget else '', flush=True); o = join([q for q in objs if all(q is not s for s in soft)], 'Hat'); skin(o, rigid='head') if W is None else skin(o, W=W(co(o)), soften_=2)
    if soft: s = join(list(soft), 'Soft'); skin(s, W=hood_weights(co(s)), soften_=2); o = join([o, s], 'Hat')
    ship(name, [o], budget=budget, floor=.42, reach=.06, head=True); note(name, hair=hair, ears=ears, hides=[], **k)

LOW = [(G, .092), (G, .120)]; BACK = by_angle([0, 62, 95, 135, 180], [.136, .136, .130, .106, .098]) # the rim of an open helmet: over the brows, above the ears, down over the back of the head
# ---------------------------------------------------------------- open helmets with a guard for the nose
def Helmet(n):
    W = None
    if n == 1: # of four plates, held by bands of brass: mail hangs behind
        prof = skull(.146, low=LOW); o = sheet(spun(prof, 'Steel', uneven(seed=1)), [BACK], edge='Brass', wear=1); o += [strip(prof, a, .020, 'Brass', lo=.150) for a in (0, math.pi / 2)]; o.append(hoop(.1345, .020, G + .0006, 'Brass'))
        o += rivets(prof, .1445, 14, 'Steel', .0034, .0036) + [q for a in (0, math.pi / 2, math.pi, -math.pi / 2) for z in (.176, .208) for s in (-1, 1) for q in rivets(prof, z, 1, 'Steel', .0028, .0034, start=a + s * .0085 / (RX + G - (z - .15) * .6))]
        o += nasal(prof, .133, .064, .017); o.append(aventail(face=64)); W = hood_weights
    if n == 2: # hammered from one piece to a point, over a padded cap
        prof = dome(.140, .262, a=1.42, b=1.75, low=LOW); o = sheet(spun(prof, 'Steel', uneven(seed=2, dents=((150, .20, .003),))), [BACK], wear=2); o.append(hoop(.134, .018, G + .0004, 'Steel')); o += rivets(prof, .143, 16, 'Brass', .0032, .0030)
        o += nasal(prof, .132, .060, .016, flare=1.5) + padding(.150)
    if n == 3: # of dark iron, with a guard around the eyes and mail over the neck
        prof = skull(.146, low=LOW); o = sheet(spun(prof, 'Iron', after(ridge(.0035), uneven(seed=3, dents=((70, .19, .004),)))), [BACK], wear=3, much=.10); o.append(hoop(.1345, .019, G + .0006, 'Iron')); o += rivets(prof, .144, 16, 'Steel', .0032, .0034)
        o += spectacles('Iron') + rivets(prof, .1365, 6, 'Steel', .003, .0042, skip=lambda d: d > 70, start=math.radians(15)); o.append(strip(prof, math.pi / 2, .016, 'Iron', lo=.150)); o.append(aventail(face=78, low=-.040, waves=5)); W = hood_weights
    if n == 4: # with plates over the cheeks and the neck, and a ridge of brass
        prof = skull(.146, low=LOW); o = sheet(spun(prof, 'Steel', uneven(seed=4)), [BACK], wear=4); o += [strip(prof, 0, .015, 'Brass', lo=.150, thick=.004), strip(prof, math.pi / 2, .013, 'Brass', lo=.150)]; o.append(hoop(.1345, .020, G + .0006, 'Brass', .0028))
        o += rivets(prof, .1445, 14, 'Steel', .0032, .0036) + nasal(prof, .133, .078, .020, 'Brass', 1.1, .128) + cheeks('Steel', edge='Brass') + lames('Steel') + chin_strap(top=.05, wide=.010)
    ship_helm(f'Helmet_{n}', o, W=W)

# ---------------------------------------------------------------- light caps
def SkullCap(n):
    W = None
    if n == 1: # a plain cap of steel over a quilted one
        prof = skull(.150, low=[(G, .110), (G, .130)]); o = sheet(spun(prof, 'Steel', after(ridge(.0025, back=.6), uneven(seed=1, dents=((-40, .20, .0035),)))), [by_angle([0, 70, 110, 180], [.140, .138, .124, .114])], .0032, wear=6); o += rivets(prof, .153, 14, 'Steel', .0034, .0030) + padding(.152)
    if n == 2: # hard leather under a cross of iron, with flaps over the ears and the neck
        prof = skull(.146, low=[(G, .100), (G, .125)]); o = sheet(spun(prof, 'Leather', uneven(.0012, 2)), [by_angle([0, 60, 100, 180], [.138, .136, .128, .118])], .003, edge='LeatherDark', fine=1., wear=7, much=.22); o += [strip(prof, a, .019, 'Iron', lo=.140, thick=.0026) for a in (0, math.pi / 2)]; o.append(hoop(.136, .017, G + .0008, 'Iron'))
        o += rivets(prof, .1445, 14, 'Brass', .0034, .0036) + [q for a in (0, math.pi / 2, math.pi, -math.pi / 2) for z in (.176, .205) for q in rivets(prof, z, 1, 'Brass', .0032, .0036, start=a)]
        o += sheet(spun([(G - .014, .012), (G - .010, .040), (G - .004, .085), (G - .001, .140)], 'LeatherDark', name='flap'), [lambda R: (th(R) - 52) * .0016, by_angle([0, 52, 70, 100, 130, 180], [.030, .030, .020, .026, .040, .044])], .0022, .003, .03, fine=1., wear=8, much=.22) + chin_strap('LeatherDark', .030, .012)
    if n == 3: # a hood of mail with a small cap of steel on it
        g = .012; prof = [(g + .046, -.058), (g + .030, -.036), (g + .012, -.006), (g + .004, .040), (g, .090)] + skull(.135, g, .089); o = spun(prof, 'People_Mail', name='mail'); o = trim_to(o, by_angle([0, 34, 50, 60, 66, 180], [.150, .147, .128, .070, -.2, -.2]), lambda R: z_(R) + .052 - .007 * np.cos(np.radians(th(R)) * 7)); o = [wrap_uv(rim(o, .003, .012, N=nrm(o)))]
        cap = skull(.168, g + .0045, .0905); o += sheet(spun(cap, 'Steel', uneven(seed=5)), (), .003, depth=.012, wear=9) + rivets(cap, .176, 12, 'Brass', .003, .0028); P, N = ring_pts(.146, g + .0015, 36, .003); o.append(ribbon(P, N, .017, 'Leather', 'band', .003, closed=True, edge=False)); W = hood_weights
    if n == 4: # pointed, of leather and iron, with fur around it and a flap over the neck
        prof = dome(.150, .250, a=1.5, b=1.8, low=[(G, .125)]); o = sheet(spun(prof, 'Leather', uneven(.0012, 6)), [by_angle([0, 180], [.134, .134])], 0, fine=1., wear=10, much=.22); o += [strip(prof, a, .014, 'Iron', lo=.164, thick=.0024) for a in (math.pi / 4, 3 * math.pi / 4)]
        o += [lathe([(.003, -.004), (.010, 0), (.012, .006), (.008, .013), (0, .016)], 7, at=tuple(HO + [0, CY, .250]), mat='Iron', name='knob')]; fur = [(G - .002, .131), (G + .011, .132), (G + .018, .141), (G + .018, .152), (G + .011, .161), (G + .001, .164)]; o.append(wrap_uv(soften(spun(fur, 'FurBrown', lambda a, i, P: P + np.stack([np.sin(a), np.cos(a), 0 * a], 1) * (noisy(a, .004, i, 5.) * (0 < i < 5))[:, None], 'fur', A=np.radians(np.arange(0, 360, 12))), 80)))
        P, N = ring_pts(.136, G + .015, 26); F = lambda P: np.hypot(L(P)[:, 0] / (RX + G + .018), (L(P)[:, 1] - CY) / (RY + G + .018)) * .1 - .1; o.append(tufts(F, P, (0, 0, -1.), .015, .022, 'FurBrown', .004, 4)); o += sheet(spun([(G + .020, .020), (G + .006, .050), (G + .001, .085), (G + .001, .136)], 'Leather', name='flap'), [lambda R: (th(R) - 62) * .0016, by_angle([0, 62, 95, 180], [.05, .05, .034, .028])], .0022, .003, .03, edge='LeatherDark', fine=1., wear=11, much=.22)
    ship_helm(f'SkullCap_{n}', o, W=W)

# ---------------------------------------------------------------- closed at the cheeks
FACE = [(G + .004, z) for z in (-.006, .025, .050, .075, .092, .108, .124)]; XA = lambda a: (RX + G + .004) * math.sin(math.radians(a)) # the wall in front of the face, with room for a beard, and where its points are sideways: openings are cut along them
def Sallet(n):
    W = None
    if n == 1: # from one piece down to the jaw, open in a T for eyes, nose and mouth
        prof = skull(.146, low=FACE); eyes = lambda R: np.maximum(x_(R) - XA(36), np.abs(z_(R) - .108) - .016); slot = lambda R: np.maximum(x_(R) - XA(18) - .12 * np.maximum(.050 - z_(R), 0), z_(R) - .100)
        o = sheet(spun(prof, 'Steel', after(ridge(.004), forward(.018, .128), uneven(seed=7))), [lambda R: front(R, np.minimum(slot(R), eyes(R))), by_angle([0, 50, 110, 180], [.000, -.002, .010, .022])], .003, wear=12); o += rivets(prof, .150, 16, 'Brass', .0032, .0030, skip=lambda d: d < 8)
    if n == 2: # low over the eyes with a slit to see through, and a long tail over the neck
        prof = skull(.150, low=[(G + .004, .058), (G + .002, .080), (G, .094), (G, .101), (G, .1065), (G, .112), (G, .132)]); o = sheet(spun(prof, 'Steel', after(ridge(.005), forward(.022, .140), tail(.045, .135, .058, 1.5, .012), uneven(seed=8, dents=((40, .185, .0035),)))), [lambda R: eye_slit(R, .1065, .0055, .054, -1), by_angle([0, 50, 85, 130, 180], [.082, .082, .090, .070, .052])], .003, wear=13)
        o += rivets(prof, .147, 14, 'Brass', .0032, .0030) + chin_strap(top=.092, wide=.010)
    if n == 3: # of bronze, as heroes of old wore it: eyes like almonds, a guard for the nose, long cheeks that reach forward
        prof = skull(.146, low=[(G + .004, -.012)] + FACE[1:]); eyes = lambda R: np.maximum.reduce([x_(R) - XA(36), XA(6) - x_(R), z_(R) - .124 + .45 * np.maximum(x_(R) - .030, 0), .092 - z_(R)]); slot = lambda R: np.maximum(x_(R) - XA(6) - .10 * np.maximum(.050 - z_(R), 0), z_(R) - .080)
        o = sheet(spun(prof, 'Bronze', after(ridge(.003), forward(.030, .128), tail(.022, .05, -.012, 1.2), uneven(seed=9))), [lambda R: front(R, np.minimum(slot(R), eyes(R))), by_angle([0, 60, 110, 180], [-.010, -.012, .002, .010])], .003, edge='Brass', wear=14, much=.24)
    if n == 4: # pointed, open around the face, with mail from the cheeks to the shoulders
        prof = dome(.140, .258, a=1.55, b=1.8, low=[(G + .003, .050), (G + .003, .075), (G + .002, .100), (G, .122)]); o = sheet(spun(prof, 'Steel', after(ridge(.003), leaning(.020), uneven(seed=10))), [lambda R: front(R, (x_(R) / .064) ** 2 + ((z_(R) - .066) / .074) ** 2 - 1), by_angle([0, 60, 100, 180], [.052, .052, .054, .060])], .003, wear=15)
        o += rivets(prof, .064, 14, 'Brass', .0032, .0030, skip=lambda d: d < 42); o.append(aventail(G + .003, .064, -.055, 50, 7, 1.1)); W = hood_weights
    if n == 5: # as the first, edged with gold, with plumes in the wearer's color
        prof = skull(.146, low=FACE); eyes = lambda R: np.maximum(x_(R) - XA(36), np.abs(z_(R) - .108) - .016); slot = lambda R: np.maximum(x_(R) - XA(12) - .16 * np.maximum(.060 - z_(R), 0), z_(R) - .100)
        o = sheet(spun(prof, 'Steel', after(ridge(.0045), forward(.018, .128), uneven(seed=14))), [lambda R: front(R, np.minimum(slot(R), eyes(R))), by_angle([0, 50, 110, 180], [.004, .002, .012, .024])], .0034, edge='Gold', wear=22); o += rivets(prof, .150, 14, 'Gold', .0034, .0030, skip=lambda d: d < 8); o.append(arc(G, G, .1335, -62, 62, .010, 'Gold', 11, lift=lambda a: .0085 * smooth(np.cos(a), .15, .95)))
        P, N = at_(prof, math.pi); p = P[np.argmin(np.abs(P[:, 2] - HO[2] - .218))]; o += [tube([list(p - [0, 0, .006]), list(p + [0, -.004, .020])], [.0075, .006], 6, 'Gold', 'holder')] + [turned_about(plume(p + [0, -.003, .016], d, l, 'Feathers@trim', .046, b), p + [0, -.003, .016], d, q) for d, l, b in (((.0, -.35, 1.), .17, -.42), ((-.32, -.55, 1.), .14, -.30), ((.32, -.55, 1.), .14, .30)) for q in (0, 90)] # each feather twice, crosswise: full from every side
    ship_helm(f'Sallet_{n}', o, W=W)

# ---------------------------------------------------------------- for those who lead
def CrestedHelm(n):
    W = None
    if n == 1: # bronze with cheek plates and a crest of horsehair in the wearer's color
        prof = skull(.146, low=LOW); o = sheet(spun(prof, 'Bronze', uneven(seed=11)), [BACK], edge='Brass', wear=16, much=.22); o.append(hoop(.1345, .020, G + .0006, 'Bronze', .003)); o += rivets(prof, .1445, 12, 'Brass', .0034, .0038) + cheeks('Bronze', edge='Brass', wear=17) + lames('Bronze', ((.112, .070),), flare=.016, wear=18) + crest(prof)
    if n == 2: # iron and brass with two horns, and mail behind
        prof = skull(.146, low=LOW); o = sheet(spun(prof, 'Iron', uneven(seed=12)), [BACK], edge='Brass', wear=19, much=.10); o += [strip(prof, a, .018, 'Brass', lo=.150) for a in (0, math.pi / 2)]; o.append(hoop(.1345, .021, G + .0006, 'Brass', .003))
        o += rivets(prof, .1445, 12, 'Iron', .0036, .0038) + nasal(prof, .133, .068, .018, 'Iron') + horns(prof); o.append(aventail(face=70, low=-.040, waves=5)); W = hood_weights
    if n == 3: # steel with wings of brass at the temples
        prof = dome(.142, .250, a=1.7, b=1.9, low=LOW); o = sheet(spun(prof, 'Steel', after(ridge(.0035), uneven(seed=13))), [BACK], edge='Brass', wear=20); o.append(hoop(.1345, .022, G + .0006, 'Brass', .003)); o += rivets(prof, .1445, 12, 'Steel', .0034, .0038)
        o += nasal(prof, .133, .070, .017, 'Brass', 1.2) + cheeks('Steel', edge='Brass', wear=21) + wings(prof) + chin_strap(top=.05, wide=.010)
    if n == 4: # pointed, with a broad band of brass, and a horse's tail in the wearer's color that falls from the point to the back
        prof = dome(.140, .262, a=1.5, b=1.8, low=LOW); o = sheet(spun(prof, 'Steel', after(ridge(.003), uneven(seed=14))), [BACK], edge='Brass', wear=22); o.append(hoop(.1345, .024, G + .0006, 'Brass', .003)); o += rivets(prof, .1475, 12, 'Steel', .0034, .0038) + nasal(prof, .133, .066, .018, 'Brass', 1.4)
        o += horsetail(HO + [0, CY, .262]); o.append(aventail(face=66)); W = hood_weights
    ship_helm(f'CrestedHelm_{n}', o, W=W)

# ---------------------------------------------------------------- a brim all around, over the hair
def KettleHat(n):
    g = .024; wide = (.056, .042, .050)[n - 1]; z0 = .160; down = (.007, .012, .004)[n - 1]; top = (.248, .252, .264)[n - 1] # the brim is high and nearly flat, so that pointed ears stay below it
    bowl = skull(z0 + .008, g, top - .138) if n < 3 else dome(z0 + .008, top, g, 1.6, 1.9); prof = [(g - .006, z0 - .004), (g + wide * .6, z0 - down * .55 - .004), (g + wide, z0 - down - .003), (g + wide + .003, z0 - down), (g + wide, z0 - down + .003), (g + wide * .6, z0 - down * .55 + .003), (g + .004, z0 + .001)] + bowl
    wob = after(*([ridge((.006, 0, .003)[n - 1], z0=z0)] if n != 2 else []), uneven(.0011, 20 + n, ((120, .2, .004),) if n == 2 else ())); o = [finer_uv(worn(wrap_uv(soften(spun(prof, ('Steel', 'Iron', 'Steel')[n - 1], lambda a, i, P: wob(a, i, P) + (np.stack([0 * a, 0 * a, (.008 * np.cos(2 * a)) * (1 <= i <= 5)], 1) if n == 3 and len(P) > 1 else 0)), 50)), 23 + n, .16 if n != 2 else .10), 2.5)]
    edge = co(o[0])[3 * len(ANG):4 * len(ANG)]; o.append(tube([list(q) for q in edge], .0030, 5, ('Steel', 'Iron', 'Brass')[n - 1], 'edge', closed=True)); o += rivets(bowl, z0 + .014, 12, 'Brass' if n != 2 else 'Steel', .0036, .0030)
    if n == 1: o.append(hoop(z0 + .003, .014, g + .0004, 'Steel'))
    if n == 2: o += [strip(bowl, a, .018, 'Iron', lo=z0 + .010, thick=.0026) for a in (0, math.pi / 2)] + [q for a in (0, math.pi / 2, math.pi, -math.pi / 2) for z in (.190, .222) for q in rivets(bowl, z, 1, 'Steel', .0032, .0036, start=a)]
    if n == 3: o.append(hoop(z0 + .002, .016, g + .0004, 'Brass'))
    o += chin_strap(('Leather', 'LeatherDark', 'Leather')[n - 1], z0 - .004, .011, x=RX + g - .008); ship_helm(f'KettleHat_{n}', o, ears='keep', hair='flat')

# ---------------------------------------------------------------- the whole head inside
def holes(pts, dx, dz, s=.40, side=0):
    """Small openings to breathe through, one around each (x, z): these are points of the mesh, so that they come out clean, and never two that an edge joins. side: 1 for the right cheek only."""
    def f(R): d = np.min([np.abs(x_(R) - x) / dx + np.abs(z_(R) - z) / dz for x, z in pts], 0) - s; return front(R, np.where((L(R)[:, 0] > 0) | (side == 0), d, 1.))
    return f
def GreatHelm(n):
    W = None; soft = []; gx, gy = .021, .028; bump = lambda a: .007 * np.exp(-(np.sin(a) / .30) ** 2) * (np.cos(a) > 0); keel = lambda a, i, P: P + np.stack([0 * a, bump(a), 0 * a], 1) if len(P) > 1 else P; X = lambda a: (RX + gx) * math.sin(math.radians(a))
    wall = [(gx + .002, gy + .002, -.045), (gx + .001, gy + .001, .0), (gx, gy, .012), (gx, gy, .024), (gx, gy, .036), (gx, gy, .048), (gx, gy, .060), (gx, gy, .0995), (gx, gy, .106), (gx, gy, .1125)] # with rings where the slit for the eyes and the holes are cut
    if n == 1: # a barrel with a flat top, a cross of brass on its face
        prof = wall + [(gx - .002, gy - .002, .170), (gx - .007, gy - .007, .2265), (gx - .014, gy - .014, .236), (gx - .040, gy - .040, .2405), (-9, .242)]
        o = sheet(spun(prof, 'Steel', after(keel, uneven(.0006, 15))), [lambda R: eye_slit(R, .106, .0065, .058, .008), holes([(X(a), z) for a in (12, 24, 36) for z in (.024, .048)], .0095, .012, .56)], .0034, .004, .012, wear=26); o += [arc(gx, gy, z, -38, 38, .009, 'Brass', 9, .0012, lift=bump) for z in (.1185, .0935)] + [strip(prof, 0, .017, 'Brass', .0075, .003, lo=-.04, hi=.232, across=False)]
        o += rivets(prof, .2185, 12, 'Brass', .0036, .0030, start=.26) + rivets(prof, -.030, 12, 'Brass', .0036, .0034, start=.26) + [dark(gx - .016, gy - .012, .010, .125)]; soft = [collar(.010, -.030, -.092)]; o += soft
    if n == 2: # the same with a pointed top, breathing on the right
        prof = wall + [(gx - .002, gy - .002, .150), (gx - .010, gy - .012, .188), (gx - .026, gy - .030, .222), (gx - .048, gy - .054, .250), (gx - .072, gy - .078, .268), (-9, .276)]
        o = sheet(spun(prof, 'Steel', after(keel, uneven(.0006, 16, ((-75, .17, .004),)))), [lambda R: eye_slit(R, .106, .0065, .058, .008), holes([(X(a), z) for a in (18, 30) for z in (.024, .048)], .0095, .012, .60, 1)], .0034, .004, .012, wear=27); o += [arc(gx, gy, z, -40, 40, .008, 'Steel', 9, .0012, lift=bump) for z in (.118, .094)] + [strip(prof, 0, .015, 'Steel', .0075, .003, lo=.118, hi=.262, across=False)]
        o += rivets(prof, .158, 14, 'Steel', .0036, .0030, start=.22) + rivets(prof, -.030, 14, 'Steel', .0036, .0034, start=.22) + [dark(gx - .016, gy - .012, .010, .125)]; soft = [collar(.010, -.030, -.092)]; o += soft
    if n == 3: # pointed, with a long visor like a hound's muzzle, and mail to the shoulders
        prof = dome(.140, .262, G + .002, 1.55, 1.8, 7, low=[(G - .002, .034), (G, .060), (G + .002, .100), (G + .002, .122)]); o = sheet(spun(prof, 'Steel', after(ridge(.003), leaning(.022), uneven(seed=17))), [lambda R: front(R, (x_(R) / .066) ** 2 + ((z_(R) - .072) / .070) ** 2 - 1), by_angle([0, 180], [.038, .042])], .003, depth=.012, wear=28) + visor('Steel', wear=29)
        o += [nail(tuple(HO + [s * (RX + G + .0045), .026, .108]), (s, 0, 0), .0105, 'Brass') for s in (-1, 1)] + rivets(prof, .050, 12, 'Brass', .0032, .0030, skip=lambda d: d < 50); o += [aventail(G + .002, .050, -.088, 0, 7, 1.1), dark(G - .016, G - .010, .020, .140, 50)]; W = hood_weights
    ship_helm(f'GreatHelm_{n}', o, W=W, soft=soft, hidesFace=True)

KINDS = {f.__name__: (f, n) for f, n in ((SkullCap, 4), (Helmet, 4), (Sallet, 5), (CrestedHelm, 4), (KettleHat, 3), (GreatHelm, 3))}
if __name__ == '__main__': run(KINDS)
