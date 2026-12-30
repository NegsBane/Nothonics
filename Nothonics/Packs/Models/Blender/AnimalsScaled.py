"""What animals with scales share, after a sculpture (BeastShape.py): a paler belly in the game's second color, plates and crests that carry the
picture of the skin under them, a mouth with rows of teeth. BeastCroc.py is the pattern. Directions as in BeastTools: along +y, x > 0 is its right."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *

def legs_guide(b, m, F, B, r=((.09, .07, .05), (.11, .08, .05)), toe=.035, heel=(.0, .0)):
    """Soft shapes along the sculpted legs. F, B: hip, knee, ankle, toes as places for m, on the animal's left (x > 0)."""
    for q, A, (h_, k_, f_) in (('F', F, r[0]), ('B', B, r[1])):
        for s, c in ((-1, 'r'), (1, 'l')): h, k, f, t = [m(s * x, u, v) for x, u, v in A]; b.cone(q + c + '.hip', h, h_, k, k_, .04); b.cone(q + c + '.knee', k, k_ * .95, f + (0, 0, .05), f_ * .9, .04); b.cone(q + c + '.foot', f + (0, 0, -.03), f_ * 1.1, t, toe, .03); b.cone(q + c + '.foot', f + (0, 0, -.03), f_ * 1.1, f + (0, -heel[q == 'B'] - .001, .04 - f[2]), toe * 1.2, .03) # heel: how far the foot goes on behind the ankle, in front and behind
def tail_guide(b, r):
    T = [b.p(f't0.{i}') for i in range(len(r))]
    for i in range(len(r) - 1): b.cone(f't0.{i}', T[i], r[i], T[i + 1], r[i + 1], .05)
    b.cone(f't0.{len(r) - 1}', T[-1], r[-1], T[-1] + unit(T[-1] - T[-2]) * .04, r[-1] * .7, .02)
on_foot = lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot'
bell = lambda x, at, wide: np.exp(-((x - at) / wide) ** 2)
def both(P, f): return np.where(P[:, :1] >= 0, f(P), f(P * (-1, 1, 1)) * (-1, 1, 1)) # f: for the right half
def about(P, c, r, to, k):
    """Everything around c, within r, k times as large (a number or one for each direction); it fades out until to."""
    c = np.array(c, float); d = np.linalg.norm(P - c, axis=1); w = (1 - smooth(d, r, to))[:, None]; return P + (P - c) * (np.array(k, float) - 1) * w

class Mouth:
    """A closed mouth. line: (y, z) in meters from its corner to beyond the nose; n: which head. at, yaw: for a head that looks aside, the place (x, y) that line is counted
    from and how many radians to the right (as Beast.frame, which must be set to the same while teeth are made)."""
    def __init__(s, line, n=0, at=(0, 0), yaw=0.): s.y, s.z = np.array(line, float).T; s.corner = s.y[0]; s.n = n; s.lip = lambda y: np.interp(y, s.y, s.z); s.O = np.array((*at, 0.), float); s.R = spin((0, 0, -math.degrees(yaw)))
    def here(s, P): return (np.asarray(P, float) - s.O) @ s.R # places of the animal as the head sees them
    wide = 9.
    def share(s, below, back=.075, slope=.35, soft=(-.012, .035)):
        """How much of each point the jaw moves: what lies under the line, and behind its corner less and less. below: the lowest place that belongs to the head."""
        def jaw(P):
            q = s.here(P); y, z = q[:, 1], P[:, 2]; low = np.where(y > s.corner, 1. * (z < s.lip(y)), smooth(s.lip(s.corner) + (s.corner - y) * slope - z, *soft)); return smooth(y, s.corner - back, s.corner + .004) * low * (z > below) * (np.abs(q[:, 0]) < s.wide)
        return jaw
    def weights(s, b, neck):
        """After hang: the points that open with the jaw follow it, the others the head. neck: the last bone of the neck."""
        H, J, K = b.id[f'head{s.n}'], b.id[f'jaw{s.n}'], b.id[neck]; j = b.jaws[s.n]; W = b.W.copy(); t = W[:, H] + W[:, K] * j; W[:, J] = t * j; W[:, K] *= 1 - j; W[:, H] *= 1 - j; b.W = W / W.sum(1, keepdims=True)
    def close(s, b, thick=.006, to=-.15):
        """The slit of the sculpture shut to a hair's width, so that nothing shines through."""
        q = s.here(b.V); d = b.V[:, 2] - s.lip(q[:, 1]); m = (np.abs(d) < thick) & (q[:, 1] > s.corner - .004) & (np.abs(q[:, 0]) < s.wide); b.V[m, 2] -= d[m] * (1 - to); b.find()
    def inside(s, b, color=(.42, .12, .11), deep=.06, thin=.0018):
        """The two inner sides of the mouth, a surface of their own, red, darker towards the throat."""
        O, b.O, R0, b.R = b.O, np.zeros(3), b.R, np.eye(3); A = s.here(b.V)[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); m = (np.abs(A[..., 0]).max(1) < s.wide) & (np.abs(A[..., 2] - s.lip(A[..., 1])).max(1) < thin) & (A[..., 1].min(1) > s.corner - .012) & (np.abs(fn[:, 2]) > .35)
        i, k = np.unique(b.F[m], return_inverse=True); b.bit(b.V[i], k.reshape(-1, 3), 'Skin', color=np.array(color) * (.35 + .65 * smooth(s.here(b.V[i])[:, 1], s.corner, s.corner + deep))[:, None], weights=b.W[i], ao=False); b.F, b.fmat = b.F[~m], b.fmat[~m]; b.find(); b.O, b.R = O, R0
    def edge(s, b, y, up):
        """How far the lip above (up) or below the line stands out at y."""
        z = s.lip(y) + (.012 if up else -.012); far = min(s.wide, .6); h = b.tree.ray_cast(Vector(s.O + s.R @ (far, y, z)), Vector(s.R @ (-1., 0, 0)), .6); return s.here(np.array(h[0])[None])[0, 0] if h[0] is not None else 0.
    def small(s, b, up, ys, long=.009, r=.32, color=(.84, .78, .64)):
        """Small teeth behind the lips: they show only when the mouth is open."""
        for y in ys: x = s.edge(b, y, up) - .012; k = -1 if up else 1; z = s.lip(y); fangs(b, f'head{s.n}' if up else f'jaw{s.n}', [((x, y, z - k * .003), (x - .001, y + .001, z + k * long), long * r)], color, sides=3, straight=True)
    def teeth(s, b, up, row, r=.30, out=.001, color=(.84, .78, .64)):
        """row: (y, how long) for one side; teeth that pass outside the other lip, so that they show when the mouth is closed. up: they stand in the upper jaw and point down."""
        for y, long in row:
            x = s.edge(b, y, up); o = s.edge(b, y, not up); z = s.lip(y); k = -1 if up else 1; tip = max(min(x, o + .012), o + .0015 if not up else x - .004) + out; w = long * r
            fangs(b, f'head{s.n}' if up else f'jaw{s.n}', [((x - w * .7, y, z - k * .006), (tip, y + .001, z + k * long), w)], color, sides=4, bend=.06)

def tiles(b, f, rows, mat, node='Spines', dark=.42):
    """Plates in pairs that overlap like tiles along the middle of the back: rows of (y, half wide, long, high). Each lies on the skin in front and stands up behind, highest at its outer corner, which points back."""
    V = []; F = []; C = []; U = []; W = []; N = []; tail = [i for q, i in b.id.items() if q[0] == 't']
    for y, w, l, h in rows:
        for s in (-1, 1):
            P = [onto(b, x, z) for x, z in ((s * .002, y + l * .5), (s * w * .94, y + l * .42), (s * w, y - l * .5), (s * w * .5, y - l * .44), (s * .002, y - l * .5))]
            if any(p[0] is None for p in P): continue
            n = unit(sum(p[1] for p in P)); a, c, o, k, i = [p[0] for p in P]; back = np.array((0, -l, 0)); O = o + n * h + back * .34; K = k + n * h * .62 + back * .06; I = i + n * h * .80 + back * .16; T = np.array([a - n * .006 + n * h * .22, c - n * .008, O, K, I, o - n * .01, k - n * .01, i - n * .01]); q = b.kd.find(Vector(k))[1]; w4 = b.W[q]; part = 'tail' if w4[tail].sum() > .5 else 'trunk'; S = np.stack([np.abs(T[:, 0]), T[:, 1], T[:, 2]], 1); uv = picture(f, S, 'top', part); mid = T.mean(0)
            for t, d in (((0, 1, 3), 0), ((1, 2, 3), 0), ((0, 3, 4), 0), ((2, 5, 6), 1), ((2, 6, 3), 1), ((3, 6, 7), 1), ((3, 7, 4), 1), ((1, 5, 2), 1)):
                t = np.array(t); fn = np.cross(T[t[1]] - T[t[0]], T[t[2]] - T[t[0]]); t = t if fn @ (T[t].mean(0) - mid + (n * h * .5 if d == 0 else 0)) > 0 else t[::-1]; fn = unit(np.cross(T[t[1]] - T[t[0]], T[t[2]] - T[t[0]])); e = len(V); V += list(T[t]); N += [unit(fn + n * (.4 if d == 0 else 0))] * 3; g = uv[t] if d == 0 else uv[t] + np.array([(0, .0), (.012, 0), (0, .012)]); U += list(g); C += [((dark,) * 3 if d else (.62,) * 3 if q_ in (0, 1) else (1.,) * 3) for q_ in t]; F.append((e, e + 1, e + 2)); W += [w4] * 3
    b.bit(V, F, mat, color=np.array(C), uv=np.array(U), normal=np.array(N), node=node, weights=np.array(W), ao=False); print(f'## {len(rows)} pairs of tiles, {len(F)} triangles')
def noise(P, size=(.02, .02, .02), seed=0):
    """Soft waves without a pattern, -1 to 1; size: how wide in meters along x, y, z."""
    q = np.asarray(P, float) / np.array(size, float) + 100.; i = np.floor(q).astype(np.int64); f = q - i; f = f * f * (3 - 2 * f); out = np.zeros(len(q))
    for c in range(8):
        d = np.array((c & 1, c >> 1 & 1, c >> 2)); k = i + d; h = np.sin(k @ np.array((12.9898, 78.233, 37.719)) + seed * 7.13) * 43758.5453; out += (h - np.floor(h)) * np.prod(np.where(d, f, 1 - f), axis=1)
    return out * 2 - 1
def even(C, P, m, wide=.07, much=.8, hue=True):
    """The light of the places m made even: patches that the sheet's views light differently grow together, what is smaller than wide (meters) stays."""
    q, i = np.unique(np.floor(P[m] / (wide * .5)).astype(int), axis=0, return_inverse=True); i = i.ravel(); n = np.bincount(i).astype(float); at = np.stack([np.bincount(i, P[m][:, j]) for j in range(3)], 1) / n[:, None]; l = C[m] if hue else C[m].mean(1, keepdims=True); s = np.stack([np.bincount(i, l[:, j]) for j in range(l.shape[1])], 1); L = np.empty(l.shape); X = P[m]
    for a in range(0, len(X), 4000): w = np.exp(-((X[a:a + 4000, None] - at[None]) ** 2).sum(2) / wide ** 2); L[a:a + 4000] = (w @ s) / (w @ n)[:, None]
    C = C.copy(); C[m] *= (np.median(L, 0) / L) ** much; return C
def split(b, f):
    """Cuts the skin along f(points) = 0, before the picture is laid on; use TwoTone with the same f."""
    b.region(f(b.V))
def crisp(f, much=.55, r=2, gain=1.12):
    """The views of the sheet sharper, for pictures that were small."""
    for q in f.fits.values() if isinstance(f, Fur) else [f]:
        a = R.srgb(q.rgb).astype(np.float32); e = a.copy(); c = a.copy()
        for i in range(24):
            p = np.pad(c, ((1, 1), (1, 1), (0, 0)), mode='edge'); c = (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:] + 2 * p[1:-1, 1:-1]) / 6
            if i == r - 1: e = c.copy()
        q.rgb = R.linear(np.clip(c + (e - c) * gain + (a - e) * (gain + much), 0, 1))
class Exact(R.Fit):
    """A view laid on by the numbers of the sculpture instead of by outlines: for animals whose wings, horns or crests are not part of the skin.
    size: meters for 1 of the grid; at: the grid place of the model's origin (0, 0). other(points): where to look instead, for what the sheet hides."""
    def __init__(s, kind, name, size, at, marks=None, other=None):
        v = R.view(kind, name); s.name = name; s.v = v; s.r, s.u = [np.array(q, float) for q in R.PLANE[name]]; s.d = np.array(R.SIDE[name], float); s.k = v.unit / size; s.lo = s.top = 0.; s.x0 = at[0] * v.unit; s.y0 = v.h - 1 - at[1] * v.unit; s.wrap = 0; s.other = other
        p = s.pad = max(40, v.h // 5); s.rgb = R.linear(R.fill_out(np.pad(v.rgb, ((p, p), (p, p), (0, 0))), np.pad(v.mask, p), p + 60)); s.on = np.pad(R.depth(v.mask, 8) / 8, p); s.a, s.b, s.marked, s.aff = 1., 0., bool(marks), None
        if marks:
            y, x = R.Fit.place(s, np.array([m[1] for m in marks], float)); g = np.array([m[0][0] * v.unit + 1j * (v.h - 1 - m[0][1] * v.unit) for m in marks]); A = np.stack([x, y, np.ones(len(x))], 1); s.aff = np.linalg.lstsq(A, np.stack([g.real, g.imag], 1), rcond=None)[0]; print(f'## {kind} {name}: {len(marks)} places of the head: fitted to {np.abs(A @ s.aff @ (1, 1j) - g).max() / v.unit:.3f} heights, moved {np.abs(x + 1j * y - g).mean() / v.unit:.3f}')
    def place(s, P, near=None): return super().place(s.other(np.asarray(P, float)) if s.other else P, near)
def within(poly, U):
    """How far places U (n x 2) lie inside a closed outline (below 0: outside)."""
    A = np.array(poly, float); B = np.roll(A, -1, 0); d = np.full(len(U), 9.); on = np.zeros(len(U), bool)
    for a, b in zip(A, B):
        e = b - a; t = np.clip(((U - a) @ e) / (e @ e), 0, 1); d = np.minimum(d, np.linalg.norm(U - a - t[:, None] * e, axis=1)); k = (a[1] > U[:, 1]) != (b[1] > U[:, 1]); on ^= k & (U[:, 0] < e[0] * (U[:, 1] - a[1]) / (e[1] if e[1] else 1e-9) + a[0])
    return np.where(on, d, -d)
class Scales(Fur):
    """As Fur; the lower jaw has looks of its own, else the lips lie over each other in the picture."""
    PARTS = Fur.PARTS + ('jaw',)
    def __init__(s, *a, **k): super().__init__(*a, **k); b = s.b; j = b.W[:, [i for q, i in b.id.items() if q.startswith('jaw')]].sum(1)[b.F].mean(1); s.part[(j > .5) & (s.part == 'head')] = 'jaw'
    legs_top = None # legs_top(points): 1 where the view from above shows the legs in their true place (thighs that lie flat)
    def look(s, P, N, h, leg): # the front of a shin that leans takes its hair from the front view, not drawn out from the side
        k = (leg > .5) & (N[:, 2] < 0) & (P[:, 2] > .06); N = np.where(k[:, None], unit(N * (1, 1, .3)), N)
        if s.legs_top is not None: t = leg * s.legs_top(P); N = np.where((t > .5)[:, None], unit(N * (1, .25, 1)), N); leg = leg * (1 - smooth(N[:, 2], .3, .55) * t)
        return super().look(P, N, h, leg)
class TwoTone:
    """The belly takes the game's second color (@light), the rest the first; at the border both come towards each other. f(points) > 0: belly, in meters from the border."""
    ragged = None # ragged(points): how many meters hair reaches over the border there (with meet)
    skin = None # the Scales whose picture this is: then each face of the skin is wholly on one side of the border, as it will be in the game
    meet = None # (how dark the belly is at the border, over how many meters it gets light, how much lighter the coat is there): for borders that shall not be seen
    def __init__(s, f, soft=.05, after=None, at=80, over=.009): s.over = over; s.f = f; s.soft = soft; s.then = after; s.at = at
    def after(s, C, P, N, h):
        if s.then: C = s.then(C, P, N, h)
        d = s.f(P); m = d > -s.over
        if s.skin is not None: b = s.skin.b; m = (s.f(b.V[b.F].mean(1)) > 0)[s.skin.tri]; d = np.where(m, np.maximum(d, 0), np.minimum(d, 0))
        # a little beyond the cut: else some points of the belly shine there
        a, l = np.percentile(C[(d < -s.soft) & (h < .2)], s.at, 0), np.percentile(C[d > s.soft], s.at, 0); print(f'## back {np.round(a, 3)}, belly {np.round(l, 3)}: x {(l / a).mean():.2f}')
        x = C.copy(); e = np.clip(1 - np.abs(d) / s.soft, 0, 1)[:, None]; g = (l / a).mean() ** .5; x[m] = (C * a / l)[m]
        if s.meet: k, w, o = s.meet; d = d + (s.ragged(P) if s.ragged else 0); x = x if o != 1 else np.where(m[:, None], x, np.minimum(x * (1 + e * .10), a * (1.25 + 3 * (1 - e)))); return np.where(m[:, None], x * (k + (1 - k) * smooth(d, 0, w))[:, None], x * (1 + (o - 1) * (1 - smooth(-d, 0, w)))[:, None])
        return np.where(m[:, None], x, np.minimum(x * (1 + e * .10), a * (1.25 + 3 * (1 - e)))) # no pale line of the belly's own scales above the border
    def mark(s, b, name, tone='light'):
        b.fmat[s.f(b.V[b.F].mean(1)) > 0] = name + '@' + tone

def boxed(b, first, k=8.):
    """All loose parts from number first on that are claws (Horn): their picture lies flat on each face from its own side, so nothing is drawn out on small claws."""
    for q in b.bits[first:]:
        if q['mat'] != 'Horn': continue
        F = q['F']; V = q['V'][F]; n = np.abs(np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])).argmax(1); U = np.stack([V[np.arange(len(F))[:, None], np.arange(3)[None], ((n + 1) % 3)[:, None]], V[np.arange(len(F))[:, None], np.arange(3)[None], ((n + 2) % 3)[:, None]]], 2); i = F.ravel(); q['V'], q['N'], q['C'], q['UV'] = q['V'][i], q['N'][i], np.asarray(q['C'])[i], U.reshape(-1, 2) * k; q['W'] = None if q['W'] is None else q['W'][i]; q['F'] = np.arange(len(i)).reshape(-1, 3)
def picture(f, P, way, part=None):
    """Places of the picture for points P seen from way ('top', 'side'), on that chart of the skin."""
    n = f'{part} {way}'; n = n if n in f.layout else next(k for k in f.layout if k.startswith(part)); L = f.layout[n]; q = np.abs(P * (1, 0, 0)) + P * (0, 1, 1); r, u = [np.array(v, float) for v in f.PLANES[n.split()[1]]]; q = np.stack([q @ r, q @ u], 1); lo, hi = np.array(L[4:6]), np.array(L[6:8]); return np.clip((q - lo) / np.maximum(hi - lo, 1e-6), .002, .998) * L[2:4] + L[:2]
def onto(b, x, y, top=3.): # the skin under a place, from above
    h = b.tree.ray_cast(Vector((x, y, top)), Vector((0, 0, -1)), 9.); return (np.array(h[0]), np.array(h[1])) if h[0] is not None else (None, None)
def plates(b, f, rows, mat, node='Spines', deep=.009, dark=.62, where=onto):
    """Plates with a keel that lie on the back: rows of (x, y, wide, long, high, lean). They rise to the back; lean: how far their point hangs over behind, in lengths. The picture is that of the skin under them."""
    V = []; F = []; C = []; U = []; tail = [i for q, i in b.id.items() if q[0] == 't']; W = []; N = []
    for x, y, w, l, h, lean in rows:
        P = [where(b, x + a * w / 2, y + e * l / 2) for a, e in ((-1, 1), (1, 1), (1, -1), (-1, -1), (0, .34), (0, -.42))]
        if any(p[0] is None for p in P): continue
        n = unit(sum(p[1] for p in P)); B = [p[0] - n * deep for p in P[:4]]; K = [P[4][0] + n * h * .75, P[5][0] + n * h - np.array((0, l * lean, 0))]; T = np.array(B + K)
        i = b.kd.find(Vector(P[5][0]))[1]; w4 = b.W[i]; part = 'tail' if w4[tail].sum() > .5 else 'trunk'; ways = [k.split()[1] for k in f.layout if k.startswith(part + ' ')]; uv = picture(f, np.concatenate([[p[0] for p in P]]), 'top' if 'top' in ways else ways[0], part)
        if h > w * .8: # a crest stands upright: the skin of the flank under it, turned up
            Q = np.array([p[0] for p in P]); drop = np.array([.3, .3, .3, .3, 1., 1.3]) * h; uv = picture(f, np.stack([np.full(6, .02), Q[:, 1] + np.array([0, .5, .5, 0, .25, .25]) * w, Q[:, 2] - drop], 1), 'side', part)
        for t in ((0, 4, 5), (0, 5, 3), (1, 5, 4), (1, 2, 5), (0, 1, 4), (2, 3, 5)):
            t = np.array(t); fn = np.cross(T[t[1]] - T[t[0]], T[t[2]] - T[t[0]]); t = t if fn @ (T[t].mean(0) - T.mean(0) + n * h * .2) > 0 else t[::-1]; fn = unit(np.cross(T[t[1]] - T[t[0]], T[t[2]] - T[t[0]])); k = len(V); V += list(T[t]); N += [unit(fn + n * .35)] * 3; U += list(uv[t]); C += [(1.,) * 3 if q > 3 else (dark,) * 3 for q in t]; F.append((k, k + 1, k + 2)); W += [w4] * 3
    b.bit(V, F, mat, color=np.array(C), uv=np.array(U), normal=np.array(N), node=node, weights=np.array(W), ao=False); print(f'## {len(rows)} plates, {len(F)} triangles')
