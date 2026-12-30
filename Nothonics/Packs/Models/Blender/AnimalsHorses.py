"""Horses: bl.sh AnimalsHorses.py [Horse_1 …]. Nodes: body, Saddle (with the bridle), Saddlebags.
Their shape was sculpted in 3D Builds after the sheet horse.webp and is kept in Shapes/horse.npz (BEASTS.md, "From a sculpture"); the coat is the sheet's
own, without the saddle (HorseBare.py). Five builds by `bend`: a riding horse, a heavy draft horse, a lean courser, a dun, a piebald. The color is the game's.
Places are (u, v) of the sheet's left view, in parts of the horse's height H, as in the sculpture."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *
import HorseBare

def patch(b, f, mat, color=None):
    """Where f(points) > 0 the skin gets this material: clean borders, and the places in the picture stay."""
    g = np.array(f(b.V), float); g[np.abs(g) < 1e-9] = 1e-9; F, U = b.F, b.UVs; sg = np.sign(g[F]); mixed = (sg.max(1) > 0) & (sg.min(1) < 0); keep = ~mixed; cut = {}; X = [list(x) for x in (b.V, b.N, b.W, b.color, b.reg, b.bend)]; out = []; uv = []; fm = []; yes = []
    def mid(i, j):
        k = (min(i, j), max(i, j))
        if k not in cut:
            t = g[k[0]] / (g[k[0]] - g[k[1]]); cut[k] = len(X[0])
            for a, x in enumerate(X): p, q = x[k[0]], x[k[1]]; x.append(p if a == 4 else p * (1 - t) + q * t)
        return cut[k]
    for q in np.where(mixed)[0]:
        t = F[q]; P = []; M = []
        for i in range(3):
            j = (i + 1) % 3; a, c = t[i], t[j]; (P if g[a] > 0 else M).append((a, U[q, i]))
            if g[a] * g[c] < 0: s = g[a] / (g[a] - g[c]); e = (mid(a, c), U[q, i] * (1 - s) + U[q, j] * s); P.append(e); M.append(e)
        for L, on in ((P, True), (M, False)):
            for i in range(1, len(L) - 1): out.append([L[0][0], L[i][0], L[i + 1][0]]); uv.append([L[0][1], L[i][1], L[i + 1][1]]); fm.append(b.fmat[q]); yes.append(on)
    n = keep.sum(); b.F = np.concatenate([F[keep], np.array(out, int).reshape(-1, 3)]); b.UVs = np.concatenate([U[keep], np.array(uv, float).reshape(-1, 3, 2)]); b.fmat = np.concatenate([b.fmat[keep], np.array(fm, dtype=object)]); yes = np.concatenate([sg[keep].sum(1) > 0, np.array(yes, bool)]); b.V, b.N, b.W, b.color, b.reg, b.bend = [np.array(x) for x in X]; b.fmat[yes] = mat
    if color is not None: i = np.unique(b.F[yes]); b.color[i] = np.array(color(b.V[i]) if callable(color) else color)
    b.dirty = True; b.find(); b.dirty = False
def hang_tail(b, at, down, count, long, thick, seed=1, wide=.062, mat='Beasts_Fur@mane', wave=.12):
    """A tail of long hair: a solid core with locks around it, on the bones of the tail. at: where the hair begins; down: places along it."""
    C = np.array([tuple(q) for q in curve([at] + list(down), 4)]); run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))]); run /= run[-1]; J = np.array([b.p(f't0.{i}') for i in range(5)]); q = np.random.RandomState(seed)
    def follow(P): # which bones move what: by how far down it is
        z = np.clip((J[0, 2] - P[:, 2]) / (J[0, 2] - J[-1, 2]), 0, 1) * 4; W = np.zeros((len(P), len(b.at))); i = np.minimum(z.astype(int), 3); f = z - i; W[np.arange(len(P)), [b.id[f't0.{k}'] for k in i]] = 1 - f; W[np.arange(len(P)), [b.id[f't0.{k + 1}'] for k in i]] = f; return W
    R_ = lambda t: thick * np.interp(t, [0, .12, .4, .75, 1], [.30, .72, 1., .8, .25]); n = 9; V = []; N = []; F = []; UV = []; T = unit(np.gradient(C, axis=0)); last = int(len(C) * .80)
    for i in range(last):
        x = np.array((1., 0, 0)); y = unit(np.cross(T[i], x))
        for j in range(n + 1): a = j / n * math.tau; d = x * math.cos(a) + y * math.sin(a) * .72; V.append(C[i] + d * R_(run[i]) * .72 * (1 if i < last - 1 else .3)); N.append(unit(d)); UV.append((j / n * .30, -run[i] * long * 1.2))
    F = [f for i in range(last - 1) for j in range(n) for a in [i * (n + 1) + j] for f in ((a, a + n + 1, a + n + 2), (a, a + n + 2, a + 1))]; V = np.array(V); Fa = np.array(F); N = np.array(N)
    if (np.cross(V[Fa[:, 1]] - V[Fa[:, 0]], V[Fa[:, 2]] - V[Fa[:, 0]]) * N[Fa[:, 0]]).sum() < 0: Fa = Fa[:, ::-1]
    b.bit(V, Fa, 'FurLong@mane', None, (.62,) * 3, np.array(UV), N, weights=follow(V), ao=False)
    # each lock follows the line of the tail at its own distance from it
    segs = 5; t0 = q.uniform(0, .60, count) ** 1.2; an = q.uniform(0, math.tau, count); t1 = np.minimum(t0 + q.uniform(.38, .60, count), 1.) ; t1[: count // 2] = q.uniform(.86, 1.0, count // 2); at_ = lambda t: np.stack([np.interp(t, run, C[:, i]) for i in range(3)], 1); wa = q.uniform(-1, 1, count) * wave; V = np.zeros((count, segs + 1, 2, 3)); N = np.zeros_like(V); U = np.zeros((count, segs + 1, 2, 2)); K = np.zeros_like(V); st = q.randint(4, 8, count); w = wide * q.uniform(.8, 1.25, count); tone = q.uniform(.80, 1.05, count)
    for i in range(segs + 1):
        s = i / segs; t = t0 + (t1 - t0) * s; a = an + wa * math.sin(s * 5); d = np.stack([np.cos(a), np.sin(a) * .72, 0 * a], 1); T_ = np.stack([np.interp(t, run, T[:, k]) for k in range(3)], 1); d = d - T_ * (d * T_).sum(1, keepdims=True); P = at_(t) + d * (R_(t) * (.80 + .35 * s) + .006 + .02 * s * s)[:, None]; side_ = unit(np.cross(T_, d)); w_ = (w * (1 - .35 * s))[:, None] / 2
        for k, z in enumerate((-1, 1)): V[:, i, k] = P + side_ * w_ * z; N[:, i, k] = unit(d + side_ * z * .25); U[:, i, k] = np.stack([(st + (.02 if k == 0 else .98)) / 8, np.full(count, 1 - s)], 1); K[:, i, k] = (tone * (.72 + .28 * s))[:, None]
    e = np.arange(count)[:, None, None] * (segs + 1) * 2 + np.arange(segs)[None, :, None] * 2; F = np.concatenate([e + (0, 3, 2), e + (0, 1, 3)], 2).reshape(-1, 3); V = V.reshape(-1, 3); b.bit(V, F, mat, None, K.reshape(-1, 3), U.reshape(-1, 2), N.reshape(-1, 3), weights=follow(V), ao=False); return
    t = q.uniform(0, .62, count) ** 1.15; an = q.uniform(0, math.tau, count); i = np.interp(t, run, np.arange(len(C))); k = np.minimum(i.astype(int), len(C) - 2); f = (i - k)[:, None]; P = C[k] * (1 - f) + C[k + 1] * f; D = T[k]; x = np.stack([np.cos(an), np.zeros(count), np.zeros(count)], 1); y = np.cross(D, (1., 0, 0)) * (np.sin(an) * .72)[:, None]; O = unit(x + y); P = P + (x + y) * (R_(t) * .74)[:, None]; L = long * (1.0 - t) * q.uniform(.80, 1.08, count)
    was = b.tree; b.tree = BVHTree.FromPolygons([Vector((9, 9, 9)), Vector((9, 9, 9.1)), Vector((9, 9.1, 9))], [(0, 1, 2)]); segs = 4; b.locks(P, O, D + O * .10, L, wide, mat, segs, .35, (4, 5, 6, 7), .72, 1., seed=seed, jitter=.10, curl=wave, lift=None, bones='t0.0'); b.tree = was; b.bits[-1]['W'] = follow(b.bits[-1]['V']); b.bits[-1]['ao'] = False

class Steed:
    """What the kinds with hooves share: a sculpture on bones of its own, its coat, eyes, mouth, mane and tail."""
    H, C, KIND, SKIN = 1910., .7586, 'horse', 'Beasts_Horse'; MOVE = (0, .03, 0); MORE = {}
    ROW = dict(leg=.80, body=.21, chest=.60, length=1.18, neck=.671, rise=.809, skull=.15, muzzle=.27, limb=.045, tail=.636, drop=-4., sinks=.0, seat=.245, dock=.348)
    def __init__(s, tris, head='horse', tail='bushy'):
        s.at = Place(1., s.MOVE); s.b = Beast(head, tail, row=s.ROW, **s.MORE); s.b.pt = s.pt; s.tris = tris
        s.b.hoofy = s.b.body * .62 + s.b.limb * .4; s.r = s.H / 1910
    def pt(s, x, u, v): return s.at((x, (u - s.C) * s.H, v * s.H))[0] * (-1, 1, 1) # x in millimeters: > 0 is its right side here

# ---- pony and mule: the horse's sculpture, brought by a soft map onto the places of their own sheets (HorseBare.PLACES)
HEADS, LEGS = 'ear eartip poll eye brow bridge nostril tip lip chin corner groove jaw throat crest2 neck1'.split(), 'foreA foreB foreC toe heel foreD foreE foreF hindA hindB hindC hindD toe2 heel2 hindE hindF hock'.split()
WIDE = {'peryton': (1.0, .92, .95, 1.0), 'pony': (1.22, 1.20, 1.16, 1.0), 'mule': (1.12, .97, .92, 1.0)} # how much wider than the horse, for its size: head and neck, body, legs
class Kin(Steed):
    """kind: 'pony', 'mule'. pt takes the horse's places and gives this animal's."""
    SIZE = {'pony': (1820., .873), 'mule': (2000., .7595)}; BASE, PLACES, HEADS, LEGS, WORDS = Steed, HorseBare.PLACES, HEADS, LEGS, ('horse', 'bushy'); LIMB, SKULL, MUZZLE, LEGX, TAIL, HEELS = .045, .15, .27, .148, (.75, -4.), dict(own=(.481, .235, 1.100, .272, .4274, .6207, .185, .875, 1.104, .700), seat=(.6844, .737))
    def __init__(s, kind, tris):
        s.KIND = kind; s.SKIN = 'Beasts_' + kind.capitalize(); s.H, s.C = s.SIZE[kind]; s.MOVE = (0, 0, 0); i = HorseBare.KIN.get(kind, 1); A, B = [p[0] for p in s.PLACES.values()], [p[i] for p in s.PLACES.values()]
        w = [[WIDE[kind][0 if n in s.HEADS else 2 if n in s.LEGS else 1]] for n in s.PLACES]; s.to, s.back, s.wide = HorseBare.Bend2(A, B), HorseBare.Bend2(B, A), HorseBare.Bend2(A, w); s.r = s.H / s.BASE.H
        o = s.HEELS['own']; knee, hock, root, top, dock = [s.pt(0, *o[i:i + 2]) for i in range(0, 10, 2)]; half = (knee[1] - hock[1] - .002) / 2; limb = s.LIMB * s.r; w = s.LEGX * WIDE[kind][2] * s.r; body = (w - .4 * limb) / .62; y = ((knee[2] - .02) + (hock[2] - .03)) * 1.0; off = knee[1] - (half - .03)
        s.MOVE = (0, -off, 0); d = top - root; chest = (root[2] - y) / .45; k = np.array((0, half + .12 * chest, y + .45 * chest)); d = top - (0, off, 0) - k; tail = s.TAIL[0] * s.r
        s.ROW = dict(leg=y - .55 * body, body=body, chest=chest, length=2 * half, neck=float(np.linalg.norm(d)), rise=float(math.atan2(d[2], d[1])), skull=s.SKULL * s.r, muzzle=s.MUZZLE * s.r, limb=limb, tail=tail / (2 * half), drop=s.TAIL[1], sinks=0., dock=float(dock[2] - y - .35 * body))
        s.ROW.update(getattr(s, 'MORE_ROW', {}))
        if 'seat' in s.HEELS: s.ROW['seat'] = float(s.pt(0, *s.HEELS['seat'])[2] - .029 * s.r - y - 1.04 * body)
        print('## ' + kind + ':', {a: round(float(b), 3) for a, b in s.ROW.items()}, flush=True); Steed.__init__(s, tris, *s.WORDS); s.r = s.H / s.BASE.H
    def map3(s, X, U, V, move=True):
        P = np.stack([np.ravel(U), np.ravel(V)], 1); q = s.to(P); return np.stack([np.ravel(X) * s.wide(P)[:, 0] * s.r, -(q[:, 0] - s.C) * s.H / 1000 + s.MOVE[1], q[:, 1] * s.H / 1000], 1)
    def pt(s, x, u, v): return s.map3([x / 1000.], [u], [v])[0]
    def from_beast(s, P): # points of the finished horse, in meters
        return s.map3(P[:, 0], s.BASE.C - (P[:, 1] - s.BASE.MOVE[1]) * 1000 / s.BASE.H, P[:, 2] * 1000 / s.BASE.H)
    def to_beast(s, P): q = s.back(np.stack([s.C - (P[:, 1] - s.MOVE[1]) * 1000 / s.H, P[:, 2] * 1000 / s.H], 1)); return np.stack([P[:, 0] / s.wide(q)[:, 0] / s.r, -(q[:, 0] - s.BASE.C) * s.BASE.H / 1000 + s.BASE.MOVE[1], q[:, 1] * s.BASE.H / 1000], 1)
    def before(s, P): return P # what else changes in the skin of the sculpture
    def shape(s):
        """Shapes/<kind>.npz: the horse's sculpture on this animal's places."""
        d = np.load(os.path.join(SHAPES, s.BASE.KIND + '.npz')); out = {}
        for n in d.files:
            if not n.endswith('_v'): out[n] = d[n]; continue
            P = s.before(d[n] / 50.) if n == 'skin_v' else d[n] / 50.; m = s.MOVE; s.MOVE = (0, 0, 0); Q = s.map3(P[:, 0] / 1000, P[:, 1] / s.BASE.H + s.BASE.C, P[:, 2] / s.BASE.H); s.MOVE = m; Q[:, 1] *= -1; out[n] = np.round(Q * 1000 * 50).astype(np.int32)
        low = out['hooves_v'][:, 2].min()
        for n in out:
            if n.endswith('_v'): out[n][:, 2] -= low
        own = os.path.join(SHAPES, s.KIND + 'horns.npz'); out.update(dict(np.load(own)) if os.path.exists(own) else {})
        f = os.path.join(SHAPES, s.KIND + '.npz'); np.savez_compressed(f, **out); print(f'## {f}: {os.path.getsize(f) // 1024} KB')
FRONTS = {'horse': [(.1905, .843), (.3045, .843), (.2475, .708), (.191, .955), (.302, .955), (.2135, .704), (.2815, .704), (.2475, .652)], 'pony': [(.212, .806), (.359, .806), (.285, .650), (.205, .950), (.368, .950), (.247, .645), (.319, .645), (.285, .585)], 'mule': [(.170, .783), (.287, .783), (.2275, .626), (.162, .945), (.291, .945), (.197, .622), (.262, .622), (.2275, .560)]}

EYE, NOSTRIL, EAR, CORNER, CHIN = (100, .108, .853), (54, .0125, .715), (74, .148, .958), (70, .076, .710), (0, .055, .660)
LIP = [(.079, .713), (.060, .696), (.043, .6835), (.025, .6765), (-.02, .671)]
def clean(f, high):
    """No bars and streaks on the breast and the belly: beside the outline of the sheet the coat goes on as hair, and the breast between the legs belongs to the trunk, not to the legs."""
    for v in f.fits.values(): p = v.pad; v.rgb = R.linear(R.fill_mirror(np.pad(v.v.rgb, ((p, p), (p, p), (0, 0))), R.grow_mask(np.pad(v.v.mask, p), -2)))
    c = f.b.V[f.b.F].mean(1); br = np.isin(f.part, ('fore', 'hind')) & (c[:, 2] > high) & ((f.way == 'front') | (f.way == 'inner') | (f.way == 'under') | (f.way == 'top')); f.part[br] = 'trunk'; f.way[br & (f.way == 'inner')] = 'side'; f.mirror = f.exact = True
def base(tris=7000, bake=False, kind='horse'):
    """The bare riding horse with its coat, eyes and hooves; no hair yet."""
    S = Steed(tris) if kind == 'horse' else Kin(kind, tris); b = S.b; b.steed = S; k_ = S.r; X = b.hoofy; m = S.pt; Z = lambda q: (q[0], *q[1:]); L = np.array([m(0, u, v) for u, v in LIP]); lip = lambda y: np.interp(y, L[:, 1], L[:, 2]); corner = L[0, 1]; J = b.p('jaw0'); left = lambda p: p * (-1, 1, 1)
    def guide(b):
        b.ball('body', m(0, .6486, .55), np.array((.24, .36, .36)) * k_, .1); b.ball('body', m(0, .942, .576), np.array((.25, .36, .33)) * k_, .1); q = b.p('t0.0'); b.cone('t0.0', q + (0, .05, .02), .05, b.p('t0.1'), .03, .05)
        n = [b.p(f'n0.{i}') for i in range(3)] + [b.p('head0')]; r = [.23 * k_, .185 * k_, .145 * k_, .125 * k_]
        for i in range(3): b.cone(f'n0.{i}', n[i], r[i], n[i + 1], r[i + 1], .1)
        b.ball('head0', m(0, .14, .83), .12, .05); b.cone('head0', m(0, .11, .82), .10, m(0, .035, .70), .06, .05); b.ball('head0', m(66, .15, .96), .06, .02, mir=True); b.cone('head0', m(66, .155, .95), .04, m(78, .13, .995), .02, .02, mir=True)
        for e, top, el in (('Fr', m(150, .455, .56), m(150, .468, .40)), ('Br', m(140, 1.02, .58), m(148, 1.04, .42))):
            k, f = b.p(e + '.knee'), b.p(e + '.foot'); fet = np.array((f[0], *(m(148, .483 if e == 'Fr' else 1.12, .095)[1:]))); top[0] = el[0] = X; fet[0] = X; b.cone(e + '.hip', top, .11, el, .09, .05, mir=True); b.cone(e + '.hip', el, .09, k, .055, .05, mir=True); b.cone(e + '.knee', k, .055, fet + (0, 0, .03), .04, .04, mir=True); b.cone(e + '.foot', fet - (0, 0, .04), .04, f, .05, .03, mir=True)
    feet = [(np.array((x, *m(0, u, v)[1:])), r, k) for x in (X, -X) for u, v, r, k in ((.47, .06, .15, .45), (.482, .24, .11, .25), (1.10, .06, .15, .45), (1.105, .265, .12, .25))]
    def jaw(P):
        y, z = P[:, 1], P[:, 2]; line = lip(corner) + (corner - y) * 1.35; low = np.where(y > corner, 1. * (z < lip(y)), smooth(line - z, -.012, .05)); return low * smooth(y, J[1] - .03, J[1] + .05) * (z > m(0, .10, .60)[2])
    hang(b, S.KIND, S.at, S.tris, [(m(0, .10, .79), .30, .62), (m(90, .108, .853), .07, .97), (m(-90, .108, .853), .07, .97), (m(0, .03, .69), .10, .92), (m(70, .15, .96), .10, .88), (m(-70, .15, .96), .10, .88), *feet], guide=guide, jaw=(J, jaw, 20))
    h, j0, n2 = b.id['head0'], b.id['jaw0'], b.id['n0.2']; j = b.jaw; W = b.W.copy(); t = W[:, h] + W[:, n2] * j; W[:, j0] = t * j; W[:, n2] *= 1 - j; W[:, h] *= 1 - j; b.W = W / W.sum(1, keepdims=True)
    d = b.V[:, 2] - lip(b.V[:, 1]); k = (b.V[:, 1] > corner - .002) * (np.abs(d) < .016) * (b.V[:, 1] > J[1]); b.V[:, 2] = np.where(k, lip(b.V[:, 1]) + np.sign(d) * np.maximum((np.abs(d) - .0045) * 1.39, .0004), b.V[:, 2]); b.find() # the lips close
    e = m(*EYE); b.eye('head0', e - (.022 * k_, 0, 0), .0240 * k_ ** .5, (1, .32, .02), .95, 1.7, rim=.45); b.bits[-1]['C'] *= .55; b.bits[-2]['C'] *= .55; add(b, S.KIND, 'hooves', S.at, 'Horn', lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot', lambda P: np.array((.105, .088, .076)) * (.85 + .35 * smooth(P[:, 2], .0, .06) + .18 * np.sin(P[:, 2] * 420))[:, None])
    tooth = lambda u, x, up, long, r: ((x, m(0, u, .68)[1], lip(m(0, u, .68)[1]) - up * .006), (x * .97, m(0, u, .68)[1] + .004, lip(m(0, u, .68)[1]) + up * long), r)
    fangs(b, 'head0', [tooth(.044, .007, -1, .006, .0062), tooth(.045, .019, -1, .006, .0060), tooth(.048, .030, -1, .005, .0055)], sides=4, bend=0.); fangs(b, 'jaw0', [tooth(.046, .007, 1, .006, .0060), tooth(.047, .018, 1, .006, .0058), tooth(.050, .028, 1, .005, .0052)], sides=4, bend=0.)
    tongue(b, 'jaw0', m(0, .072, .7045), m(0, .055, .6895), m(0, .042, .6815), .020, .007)
    v = HorseBare.bare(S.KIND)['left']; W_ = v.w / v.unit; uv_ = (lambda q: (q[1], q[2])) if kind == 'horse' else (lambda q: tuple(S.to([(q[1], q[2])])[0])); r_ = lambda q: (W_ - uv_(q)[0], uv_(q)[1]); P_ = lambda q: m(*q)
    marks = dict(right=[(r_(q), P_(q)) for q in (EYE, NOSTRIL, EAR, CORNER, CHIN)], front=list(zip(FRONTS[kind], [P_(EYE), left(P_(EYE)), m(0, .009, .712), P_(EAR), left(P_(EAR)), P_(NOSTRIL), left(P_(NOSTRIL)), m(0, .034, .656)])))
    ya, yb = m(0, .5125, .6)[1], m(0, .4497, .6)[1]
    def after(C, P, N, h):
        C = C * (1 + (.40 if kind == 'horse' else .15) * (1 - smooth(h, .3, .7)) * smooth(P[:, 1], ya, yb) * smooth(N[:, 1], .2, .7) * smooth(P[:, 2], m(0, .45, .366)[2], m(0, .45, .445)[2]))[:, None] # the strap before the breast left a shade
        k = ((1 - smooth(h, .3, .7)) * smooth(P[:, 2], m(0, .45, .33)[2], m(0, .42, .42)[2]) * smooth(P[:, 1], ya, yb))[:, None]; C = C * (1 - k) + f.fits['right'].look(P - np.outer(smooth(N[:, 1], .1, .8), (0, .13, 0)), None, h) * k # from the front the head stands before the neck
        d = np.abs(P[:, 2] - lip(P[:, 1])); near = (P[:, 1] > corner - .004) * (h > .5); k = near * (1 - smooth(d, .0022, .0050)); C = C * (1 - k)[:, None] + np.array((.022, .018, .017)) * k[:, None]
        o = m(*NOSTRIL); q = np.stack([(np.abs(P[:, 0]) - o[0]) / .016, (P[:, 1] - o[1]) / .017, (P[:, 2] - o[2]) / .015], 1); k = (1 - smooth(np.linalg.norm(q, axis=1), .75, 1.15)) * .9; C = C * (1 - k)[:, None] + np.array((.012, .010, .010)) * k[:, None]
        if kind != 'horse': return C # their sheets show the legs and the muzzle as they are
        l = C.mean(1); fore = P[:, 1] > 0; z = P[:, 2]; k = (1 - smooth(z + .02 * noise(P * 14, 5), np.where(fore, .42, .46), np.where(fore, .62, .66))) * (h < .1); C = C * (1 - k)[:, None] + (np.array((.034, .027, .024)) * np.clip(l / .030, .50, 1.30)[:, None]) * k[:, None] # black legs, as on the sheet, on every side
        a, c = m(0, .105, .80), m(0, .03, .705); t = ((P - a) @ (c - a)) / ((c - a) @ (c - a)); k = smooth(t, .62, 1.05) * smooth(h, .4, .8) * .80; C = C * (1 - k)[:, None] + (np.array((.060, .052, .050)) * np.clip(l / .10, .35, 1.6)[:, None]) * k[:, None] # and a dark muzzle
        k = (1 - smooth(P[:, 2], .085, .125)) * (h < .1); l = C.mean(1); return C * (1 - k)[:, None] + (np.array((.034, .027, .023)) * (.6 + .8 * l / max(l[(P[:, 2] < .085)].mean(), 1e-4))[:, None]) * k[:, None] # the pastern stays dark: the hoof is a part of its own
    A = b.V[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); inner = (np.abs(A[..., 2] - lip(A[..., 1])).max(1) < .005) & (A[..., 1].min(1) > corner - .010) & (np.abs(fn[:, 2]) > .45); i, k = np.unique(b.F[inner], return_inverse=True)
    b.bit(b.V[i], k.reshape(-1, 3), 'Skin', color=np.array((.34, .11, .11)) * (.35 + .65 * smooth(b.V[i][:, 1], corner, corner + .05))[:, None], weights=b.W[i], ao=False); b.F, b.fmat = b.F[~inner], b.fmat[~inner]; b.find()
    f = Fur(b, S.KIND, marks, S.SKIN, head=2.0); clean(f, m(0, .45, .40)[2]); f.lay(bake=bake, after=after, face=.35, lit=.30, chroma=.35 if kind == 'horse' else 1., cool=1. if kind == 'horse' else .12); b.own_uv = lambda usual: np.where(np.array([str(q).startswith(S.SKIN) for q in b.fmat])[:, None, None], b.UVs, usual * 2.4); return b

def lit_as_skin(b, much=.8):
    """The locks that were laid last take the light as the skin under them does: else their roots, which look up, shine white."""
    q = b.bits[-1]; n = np.array([b.tree.find_nearest(Vector(x))[1] for x in q['V']]); n[:, 2] *= .5; q['N'] = unit(unit(n) * much + unit(q['N']) * (1 - much))
CREST = [(.500, .777), (.440, .8155), (.380, .8620), (.320, .9010), (.260, .9330), (.205, .9470), (.178, .9440), (.155, .9360)] # the line that the mane grows on
def mane(b, kind='long', side=1, seed=1):
    """side: 1 its right. kinds: long, both, wild, short, roach (cut short, it stands)."""
    if kind == 'none': return
    q = np.random.RandomState(seed); K = np.array([tuple(p) for p in curve([b.pt(0, u, v) for u, v in CREST], 6)]); top = []
    for p in K: h = b.tree.ray_cast(Vector(p + (0, 0, .12)), Vector((0, 0, -1)), .3); top.append(np.array(h[0]) if h[0] is not None else p)
    K = np.array(top); run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(K, axis=0), axis=1))]); run /= run[-1]; T = unit(np.gradient(K, axis=0)); at = lambda t: np.stack([np.interp(t, run, K[:, i]) for i in range(3)], 1); way = lambda t: np.stack([np.interp(t, run, T[:, i]) for i in range(3)], 1)
    n0, hd = b.p('n0.0'), b.p('head0')
    if kind == 'roach':
        for x, sd in ((-.012, 5), (.0, 6), (.012, 7)): t = np.linspace(0, .97, 46) + q.uniform(-.008, .008, 46); A = at(np.clip(t, 0, 1)); U = np.cross(way(t), (1., 0, 0)); U = U * np.sign(U[:, 2:]); b.locks(A + (x, 0, -.012), np.tile((1. if x >= 0 else -1., 0, 0), (46, 1)), U + way(t) * .25 + (x * 9, 0, 0), .098, .062, 'Beasts_Fur@mane', 1, 0, (4, 5, 6, 7), .60, 1., seed=seed + sd, jitter=.14, lift=None); lit_as_skin(b)
    else:
        sides = (1, -1) if kind == 'both' else (side,); long = dict(short=.17, long=.30, both=.33, wild=.36)[kind] * b.steed.r
        for sd in sides: # the hair next to the skin is a dark surface of its own, so that nothing shines through between the locks
            def under(P, N): d = np.stack([np.interp(P[:, 1], K[::-1 if K[0, 1] > K[-1, 1] else 1, 1], K[::-1 if K[0, 1] > K[-1, 1] else 1, 2])], 1)[:, 0] - P[:, 2]; y0, y1 = sorted((K[0, 1], K[-1, 1])); return np.minimum.reduce([long * .50 - d, P[:, 0] * sd + .012, P[:, 1] - y0 + .01, y1 - P[:, 1] - .0, P[:, 2] - b.pt(0, .45, .70)[2], np.where(P[:, 1] > b.pt(0, .196, .93)[1], .040 - np.abs(P[:, 0]), 1.)])
            b.shell(under, .004, .0035, 'FurLong@mane', color=(.55,) * 3, soften_=1, uvk=1.)
            for layer, (cnt, ln, off) in enumerate(((38, .92, .0), (34, 1.0, .012), (24, .62, .02)) if kind != 'both' else ((32, .95, .0), (24, .80, .014))):
                t = np.clip(np.linspace(.0, 1., cnt) + q.uniform(-.012, .012, cnt), 0, 1); A = at(t) + (-sd * .012, 0, -.010 - off * .2); D = np.stack([np.full(cnt, sd * 1.), way(t)[:, 1] * -.10, np.full(cnt, .55)], 1); O = np.tile((sd * .35, 0, 1.), (cnt, 1)); ln_ = long * ln * np.interp(t, [0, .15, .5, .85, 1], [.62, .95, 1., .85, .60]) * (1 + .13 * np.sin(t * 23 + layer * 2) + .08 * np.sin(t * 51 + layer))
                b.locks(A, O, D, ln_, .064, 'Beasts_Fur@mane', 4, 5.0, (4, 5, 6, 7), .50, 1.02, keep=.0115 + off * .5, seed=10 + seed + layer + int(sd) * 3, jitter=.10 if kind != 'wild' else .22, curl=.10 if kind != 'wild' else .28, lift=None); lit_as_skin(b)
    if kind != 'roach': # the forelock, between the ears down over the brow
        n = 16; A = np.array([b.pt(q.uniform(-34, 34), q.uniform(.142, .178), .965) for _ in range(n)]); A[:, 2] = [(lambda h: h[0][2] if h[0] is not None else a[2])(b.tree.ray_cast(Vector(a), Vector((0, 0, -1)), .3)) for a in A]; D = b.pt(0, .10, .885) - b.pt(0, .15, .935); b.locks(A, np.tile((0, .3, 1.), (n, 1)), np.tile(D, (n, 1)) + np.stack([A[:, 0] * .5, 0 * A[:, 0], 0 * A[:, 0]], 1), (.25 if kind == 'wild' else .19 if kind != 'short' else .12) * b.steed.r, .050, 'Beasts_Fur@mane', 4, 1.6, (4, 5, 6, 7), .72, 1., seed=31 + seed, keep=.007, lift=None, jitter=.16); lit_as_skin(b)

def horse(name, kind='horse', seed=1, warp=None, bake=False, side=1, mane_='long', tail=1., bush=1., socks=(), blaze=None, pied=0., dapple=0., dun=False, feather=0., saddle=1, bags=1, hue=None, hoofs=None, tris=7400):
    b = base(tris, bake, kind); m = b.pt; S = b.steed; SK = S.SKIN; k_ = S.r; X = b.hoofy; q = np.random.RandomState(seed); hd = b.p('head0'); isH = lambda P: smooth(P[:, 1], hd[1] - .02, hd[1] + .02)
    if hue: b.hue = {**b.hue, 'coat': hue}
    if dapple: d = noise(b.V * 15 + 3, 5); b.color *= (1 - dapple * smooth(-d, -.25, .15) * smooth(b.V[:, 2], .72, .95) * (b.V[:, 1] < .62))[:, None]
    if dun: P = b.V; k = .62 * np.exp(-(P[:, 0] / .024) ** 2) * (b.N[:, 2] > .35) * (P[:, 2] > 1.2) * (P[:, 1] < .5); b.color *= (1 - k)[:, None]
    white = SK + '@light'
    if pied: patch(b, lambda P: np.minimum.reduce([fbm(P * (2.1, 1.6, 1.9) + seed * 3.1, 2, seed) + pied - .5, .4 - isH(P), (P[:, 2] - .74 - .13 * noise(P * (7, 7, 3) + seed, 3)) * 1.2]), white, 1.)
    if blaze: # from the front: half as wide as blaze says at that height, (v, millimeters)
        S_v = (lambda P: P[:, 2] / 1.91) if kind == 'horse' else (lambda P: S.to_beast(P)[:, 2] / 1.91)
        w = lambda P: np.interp(S_v(P), *zip(*blaze)) / 1000 * k_; patch(b, lambda P: np.where(isH(P) > .5, np.minimum(w(P) - np.abs(P[:, 0] + .005 * np.sin(P[:, 2] * 40)) + .004 * noise(P * 40, 7), (P[:, 1] - (m(0, .125, .87)[1] + (S_v(P) - .87) * -1.35 * k_)) * 1.), -1.), white, 1.)
    for i, (sx, sy) in enumerate(((-1, 1), (1, 1), (-1, -1), (1, -1))):
        if i in socks: top = .24 + .15 * ((i * 7 + seed) % 3) / 2; patch(b, lambda P: np.minimum.reduce([P[:, 0] * sx - .02, P[:, 1] * sy, top + .025 * noise(P * 30, 7) - P[:, 2]]), 'FurShort@light', .95)
    if hoofs is not None:
        for o in b.bits:
            if o['mat'] == 'Horn': o['C'] = o['C'] * np.array(hoofs) / .20
    mane(b, mane_, side, seed)
    if tail: a = m(0, 1.094, .700); hang_tail(b, a, [a + np.array(q_) * k_ for q_ in ((0, -.080, -.045), (0, -.150, -.22), (0, -.165, -.22 - .42 * tail), (0, -.150, -.22 - .74 * tail))], 60, (.30 + .72 * tail) * k_, .078 * k_ * bush, seed + 60)
    if feather: # long hair at the feet
        for li, leg in enumerate(('Fl', 'Fr', 'Bl', 'Br')):
            sock = li in socks; f = b.p(leg + '.foot'); c = m(148, .483 if leg[0] == 'F' else 1.12, .10); n = 34; an = q.uniform(-2.5, 2.5, n) + math.pi; O = np.stack([np.sin(an), np.cos(an), 0 * an], 1); A = np.array((math.copysign(X, f[0]), c[1], c[2])) + O * .034 + np.stack([0 * an, 0 * an, q.uniform(-.03, .09, n)], 1); near = [b.tree.find_nearest(Vector(x))[0] for x in A]; A = np.array([tuple(x) for x in near]); b.locks(A, O, O * .30 + (0, 0, -1.), .17 * feather, .058, 'Beasts_Fur@' + ('light' if sock else 'coat'), 2, .25, (0, 1, 2, 3), .78, 1., seed=n + ord(leg[1]), color=None if sock else ((.85,) * 3 if kind == 'pony' and not dun else (.22,) * 3), lift=None)
    if kind != 'horse':
        if saddle or bags: # cut on the horse, and brought over with the same map as its skin
            import BeastTack; h = base(5200); n = len(h.bits)
            if saddle: BeastTack.dress(h, saddle)
            if bags: BeastTack.bags(h, bags)
            bend(h, S.from_beast); b.bits += h.bits[n:]
        if warp: bend(b, lambda P: S.from_beast(warp(S.to_beast(P))))
        if name is None: return b
        return b.write('Beasts/' + name)
    if warp: bend(b, warp); b.warp = warp; b.pt = lambda x, u, v, p=b.pt: warp(np.atleast_2d(p(x, u, v)))[0]
    if saddle or bags:
        import BeastTack
        if saddle: BeastTack.dress(b, saddle)
        if bags: BeastTack.bags(b, bags)
    if name is None: return b
    b.write('Beasts/' + name)

# ---- the builds
bell = lambda x, at, wide: np.exp(-((x - at) / wide) ** 2)
def about(P, c, r, to, k): c = np.array(c, float); d = np.linalg.norm(P - c, axis=1); w = (1 - smooth(d, r, to))[:, None]; return P + (P - c) * (np.array(k, float) - 1) * w
HEAD, POLL = (0, 1.24, 1.55), (0, 1.13, 1.67)
def legs(P, k, up=.62): # thicker or thinner legs, around their own middle
    P = P.copy(); w = (1 - smooth(P[:, 2], up * .75, up * 1.25)); x = np.sign(P[:, 0]) * .148; P[:, 0] += (P[:, 0] - x) * (k - 1) * w; f = P[:, 1] > 0; z = P[:, 2]
    c = np.where(f, np.interp(z, [0, .06, .10, .18, .45, .8], [.634, .60, .56, .565, .56, .58]), np.interp(z, [0, .06, .10, .18, .30, .52, .65, .8], [-.60, -.62, -.665, -.665, -.665, -.65, -.57, -.51])); P[:, 1] += (P[:, 1] - c) * (k - 1) * w; return P
def wider(P, k, z0=.62): P = P.copy(); P[:, 0] *= 1 + (k - 1) * smooth(P[:, 2], z0, z0 + .25) * (1 - smooth(P[:, 1], .62, .95)); return P
def deeper(P, d): P = P.copy(); P[:, 2] -= d * bell(P[:, 1], .0, .42) * (1 - smooth(P[:, 2], .85, 1.15)) * smooth(P[:, 2], .60, .74) * (np.abs(P[:, 0]) < .30); return P
def neck(P, up, wide=1.): # up: how much higher its arch is
    P = P.copy(); a, c = np.array((.62, 1.18)), np.array(HEAD[1:]); d = c - a; L = np.linalg.norm(d); d /= L; t = ((P[:, 1] - a[0]) * d[0] + (P[:, 2] - a[1]) * d[1]) / L; n = -(P[:, 1] - a[0]) * d[1] + (P[:, 2] - a[1]) * d[0]; w = np.clip(np.sin(np.clip(t, 0, 1) * math.pi), 0, 1) * (P[:, 2] > 1.0); k = up * w * smooth(n, -.05, .15); P[:, 1] -= k * d[1]; P[:, 2] += k * d[0]; P[:, 0] *= 1 + (wide - 1) * w; return P
def draft(P): return about(neck(deeper(wider(legs(P, 1.38), 1.18), .060), .062, 1.36), HEAD, .30, .48, (1.10, 1.09, 1.09))
def courser(P):
    P = neck(wider(legs(P, .90), .90), .0, .90); P = P.copy(); tuck = bell(P[:, 1], -.22, .24) * (1 - smooth(P[:, 2], .85, 1.1)) * smooth(P[:, 2], .62, .75) * (np.abs(P[:, 0]) < .3); P[:, 2] += .055 * tuck; return about(P, HEAD, .30, .48, (.95, .98, .96))
def dunbuild(P): P = neck(wider(legs(P, 1.06), 1.02), .028, 1.10); P = P.copy(); P[:, 2] += .018 * bell(P[:, 1], -.45, .22) * smooth(P[:, 2], 1.2, 1.4); return about(P, HEAD, .30, .48, (1.04, .97, 1.02))
def cob(P): return about(neck(deeper(wider(legs(P, 1.18), 1.09), .040), .040, 1.20), HEAD, .30, .48, (1.06, 1.02, 1.03))

EARTOP = (.075, 1.19, 1.80)
def ears(P, k): # longer or shorter ears
    P = P.copy(); w = smooth(P[:, 2], 1.755, 1.80) * smooth(P[:, 1], 1.02, 1.08) * (np.abs(P[:, 0]) > .03); P[:, 2] += (P[:, 2] - 1.765) * (k - 1) * w; return P
def stout(P): return ears(about(neck(deeper(wider(legs(P, 1.12), 1.10), .035), .030, 1.15), HEAD, .30, .48, (1.04, 1., 1.02)), .82)
def slim(P): return ears(about(neck(wider(legs(P, .90), .90), .0, .90), HEAD, .30, .48, (.97, .97, .97)), 1.14)

STAR = [(.835, -9), (.85, 8), (.865, 19), (.885, 12), (.90, -9)]; BALD = [(.66, 40), (.70, 46), (.74, 40), (.80, 42), (.86, 52), (.90, 34), (.93, 14)]; STRIPE = [(.68, 6), (.72, 13), (.78, 10), (.84, 14), (.88, 22), (.905, 5), (.92, -9)]
MAKE = {
    'Horse_1': dict(seed=1, bake=True, blaze=STAR, saddle=1, bags=1), # a riding horse, as on the sheet: a bay with a star and black legs
    'Horse_2': dict(seed=2, warp=draft, mane_='both', feather=1., tris=6300, socks=(0, 1, 2, 3), blaze=BALD, saddle=2, bags=2, hoofs=(.40, .33, .26), hue=(.52, .46, .44)), # a heavy draft horse, with hair at its feet
    'Horse_3': dict(seed=3, warp=courser, side=-1, tris=6700, dapple=.26, saddle=4, bags=3, hue=(.95, .96, 1.)), # a lean courser, dappled grey
    'Horse_4': dict(seed=4, warp=dunbuild, mane_='roach', tail=.72, dun=True, blaze=STAR, saddle=3, bags=1, hue=(1., .88, .66)), # a dun with a line on its back, the mane cut
    'Horse_5': dict(seed=5, warp=cob, mane_='wild', tris=6500, pied=.52, blaze=STRIPE, socks=(0, 3), feather=.55, saddle=3, bags=2, hue=(.80, .76, .76)), # a piebald cob
    'Pony_1': dict(kind='pony', seed=6, bake=True, mane_='wild', feather=.35, bush=1.15, saddle=1, bags=1, tris=6600, hue=(.80, .88, .94)), # as on its sheet: stout, with a pale, wild mane
    'Pony_2': dict(kind='pony', seed=7, warp=cob, mane_='both', socks=(0, 1, 2, 3), blaze=STRIPE, feather=.45, saddle=3, bags=3, tris=6200, hue=(.66, .58, .55)), # heavier, dark, with white feet
    'Pony_3': dict(kind='pony', seed=8, warp=courser, mane_='long', side=-1, dun=True, saddle=4, bags=2, tris=6500, hue=(1., .90, .74)), # lighter, a dun
    'Mule_1': dict(kind='mule', seed=9, bake=True, mane_='roach', tail=.72, bush=.62, saddle=3, bags=3, tris=6600), # as on its sheet
    'Mule_2': dict(kind='mule', seed=10, warp=stout, mane_='roach', tail=.8, bush=.75, socks=(1,), saddle=1, bags=2, tris=6500, hue=(1., .84, .70)), # heavier, with shorter ears
    'Mule_3': dict(kind='mule', seed=13, warp=slim, mane_='roach', tail=.66, bush=.55, blaze=STRIPE, dun=True, saddle=0, bags=3, tris=7000, hue=(.96, .96, 1.)), # small-boned, with long ears
}
BUILD = dict(Horse=horse, Pony=horse, Mule=horse)
def make(n): BUILD[n.split('_')[0]](n, **MAKE[n])
if __name__ == '__main__' and ARGS and ARGS[0] == 'shape': [Kin(k, 7000).shape() for k in ARGS[1:]]
elif __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
