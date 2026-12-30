"""Dogs and what is like them: bl.sh AnimalsDogs.py [Wolf_1 …]
Each kind was sculpted in 3D Builds after its sheet and is kept in Shapes/<kind>.npz; BeastShape.py puts it on the bones and lays the sheet's own fur on it.
Places of a sculpture are written as on the sheet's right view, in thousandths of the animal's height: (u, v, x), x > 0 to its right."""
import sys, os; from types import SimpleNamespace; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *

class Kind:
    """What is the same for all builds of a kind. mid: the u that is y = 0 of the sculpture; scale, y: how it is placed on the bones; row, words: the bones."""
    def __init__(s, kind, mid, scale, y, row, **q): s.kind = kind; s.mid = mid; s.at = Place(scale, (0, y, 0)); s.r = scale / 1000; s.row = row; s.words = {}; s.__dict__.update(q)
    def __call__(s, u, v, x=0.): return s.at((-x, s.mid - u, v))[0]
    def uv(s, P): return (P[:, 1] - s.at.move[1]) / s.at.scale * 1000 + s.mid, P[:, 2] / s.at.scale * 1000 # places in meters on the sheet again
flip = np.array((-1, 1, 1))
def lipped(k): # the line of the mouth, from its corner to the nose, in meters: y grows
    q = np.array([k(u, v) for u, v in k.lip]); return q[:, 1], q[:, 2]
def jaw_of(k, reach=.075):
    """What lies under the line of the mouth moves with the jaw, and behind its corner less and less."""
    Y, Z = lipped(k); lip = lambda y: np.interp(y, Y, Z); c = Y[0]; r = k.at.scale; low_ = k(*k.lip[0])[2] - k.chin * r
    return lambda P: smooth(P[:, 1], c - reach * r, c + .004) * np.where(P[:, 1] > c, 1. * (P[:, 2] < lip(P[:, 1])), smooth(lip(c) + (c - P[:, 1]) * .35 - P[:, 2], -.010 * r, .030 * r)) * (P[:, 2] > low_)
class Turned:
    """One of several heads: the same shape as the middle one, elsewhere and looking aside. out: from the middle head's place to this one's; back: the other way."""
    def __init__(s, b, i): s.i = i; s.yaw = b.aside[i]; s.R = spin((0, 0, -math.degrees(s.yaw))); s.at = b.p(f'head{i}'); s.mid = b.p(f'head{b.heads // 2}')
    def out(s, P): return (np.asarray(P, float) - s.mid) @ s.R.T + s.at
    def back(s, P): return (np.asarray(P, float) - s.at) @ s.R + s.mid
def turned(b): return [Turned(b, i) for i in range(b.heads)]
def guide_of(k):
    def guide(b):
        for u, v, x, w, l, h in k.trunk: b.ball('body', k(u, v, x), np.array((w, l, h)) / 2 * k.r, .1)
        g = k.neck
        for i, H in enumerate(turned(b)):
            n0, n1, h = b.p(f'n{i}.0'), b.p(f'n{i}.1'), b.p(f'head{i}'); b.cone(f'n{i}.0', n0, g[0] * k.r, n1, g[1] * k.r, .1); b.cone(f'n{i}.1', n1, g[1] * k.r, h, g[2] * k.r, .1)
            for u, v, x, r in k.skull: b.ball(f'head{i}', H.out(k(u, v, x)), r * k.r, .05, mir=x > 0 and b.heads == 1)
        for e, hip in (('Fr', k.fore), ('Br', k.hind)):
            q, f = b.p(e + '.knee'), b.p(e + '.foot'); a = k(*hip[:3]); b.cone(e + '.hip', a, hip[3] * k.r, q, hip[4] * k.r, .05, mir=True); b.cone(e + '.knee', q, hip[4] * k.r, f + (0, 0, .04), hip[5] * k.r, .05, mir=True); b.cone(e + '.foot', f + (0, -.03, 0), hip[5] * k.r, f + (0, hip[6] * k.r, -.02), hip[5] * .8 * k.r, .04, mir=True)
        n = 2 if b.words.get('tail') == 'stub' else 5
        for i in [b.tails // 2] if b.tails > 1 else range(b.tails): # of many tails only the middle one is in the sculpture (see fan)
            for j in range(n - 1): b.cone(f't{i}.{j}', b.p(f't{i}.{j}'), k.tail[j] * k.r, b.p(f't{i}.{j + 1}'), k.tail[j + 1] * k.r, .05)
            if n == 5: b.ball(f't{i}.4', b.p(f't{i}.4'), k.tail[4] * k.r, .05)
    return guide

def grain(P, h, r, short, seed=5):
    """The sheets are small: single hairs between what they show, along the way the coat lies (backwards and down). short: 1 where the hair is short."""
    d = 1 / r / 1000; a = P[:, 1] * .80 + P[:, 2] * .60; c = P[:, 1] * -.60 + P[:, 2] * .80; w = noise(P * 9 * d, 3) * .010 / d; Q = np.stack([P[:, 0] * 150 * d, a * 22 * d, (c + w) * 150 * d], 1); n = noise(Q, seed) * .6 + noise(Q * 2.1 + 9, seed + 1) * .4; return 1 + n * (1 - .62 * np.maximum(short, h))
class Coat(Fur):
    """The views from behind and above are drawn darker because they are darker there: not all of it is taken for shadow."""
    most = 1.12
    def trust(s, back, above, rump, tail=0.):
        """How much the views from behind and above count beside the side view; from above nothing behind rump (m): there it shows another part of the thighs.
        tail: how wide the tail is (m): both show it well."""
        on = lambda P: (1 - smooth(np.abs(P[:, 0]), tail, tail + .02)) * smooth(rump - P[:, 1], -.02, .06) if tail else 0.
        b, t = s.fits['back'], s.fits['top']; bi, tl = b.inside, t.look; b.inside = lambda P, near=None: np.maximum(back, on(P)) * bi(P, near)
        def look(Q, N=None, near=None): w = (above * np.maximum(smooth(Q[:, 1], rump, rump + .16), on(Q * (s.wide, 1, 1))))[:, None]; return tl(Q, N, near) * w + s.fits['right'].look(Q * (s.wide, 1, 1)) / getattr(s, 'above', 1.) * (1 - w)
        t.look = look
    def __init__(s, b, *a, tall=0., **q):
        """tall: how high the animal is on the sheet, if hair or quills that are built apart stand above the skin (m)."""
        fits = R.fits
        def higher(b, *a):
            V, F = b.V, b.F
            if b.tails > 1: k = b.W[:, [i for q, i in b.id.items() if q[0] == 't']].sum(1)[F].mean(1) < .5; i, f = np.unique(F[k], return_inverse=True); b.V, b.F = V[i], f.reshape(-1, 3) # the sheet's many tails are left out, so ours is too
            if tall: b.V = np.concatenate([b.V, [(0, 0, tall)]])
            f = fits(b, *a); b.V, b.F = V, F; return f
        if tall or b.tails > 1: R.fits = higher
        super().__init__(b, *a, **q); R.fits = fits
        for f in s.fits.values(): p = f.pad; f.rgb = R.linear(R.fill_mirror(np.pad(f.v.rgb, ((p, p), (p, p), (0, 0))), R.grow_mask(np.pad(f.v.mask, p), -2))) # beside the outline the hair goes on as hair, not as bars
        for n, m, w in s.charts(): # a few faces that a view sees nearly from their edge get no points of the picture and would stay black: the side view takes them
            q = s.flat(m, w); d1, d2 = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]; big = np.abs(d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]) / 2
            if w not in ('side', 'inner') and (big.sum() < 3e-3 * s.fits['right'].top ** 2 or m.sum() < 8): s.way[m] = 'side'
    def same(s): super().same(); s.front, s.back, s.above = [min(s.most, max(q, 1 / s.most)) for q in (s.front, s.back, s.above)]

def dog(name, k, warp=None, bake=False, out=None, tone=None, less=(), horns=1., quill=1., locks=None):
    """locks(k): zones of loose hair (see BeastParts.fur). tone(u, v, N): this build's coat times that; less: parts it does not have; horns, quill: how large they are."""
    b = Beast(row=k.row, **k.words); T = turned(b); many = b.heads > 1; m = k; r = k.r; S = b.skull; Y, Z = lipped(k); lip = lambda y: np.interp(y, Y, Z); corner = Y[0]
    feet = [(k(u, 25, s * x), k.foot * r, k.fine[2]) for u, x in k.feet for s in (1, -1)]; EYE, EAR = k(*k.eye), k(*k.ear)
    def share(H): # a head's jaw takes only what is in front of that head
        def f(P): Q = H.back(P); return jaw_of(k)(Q) * ((np.abs(Q[:, 0]) < .13 * k.at.scale) if many else 1.)
        return f
    hang(b, k.kind, k.at, k.tris, [(H.out(p), d, x) for H in T for p, d, x in ((k(*k.face[:2]), k.face[2] * r, k.fine[0]), (EAR, k.face[3] * r, k.fine[1]), (EAR * flip, k.face[3] * r, k.fine[1]))] + [*feet, *[(k(*q[:3]), q[3] * r, q[4]) for q in k.more]], guide=guide_of(k), jaw=[(b.p(f'jaw{H.i}'), share(H), 24, -math.degrees(H.yaw)) for H in T])
    W = b.W.copy()
    for H, j in zip(T, b.jaws): h, J, N1 = b.id[f'head{H.i}'], b.id[f'jaw{H.i}'], b.id[f'n{H.i}.{b.necks - 1}']; t = W[:, h] + W[:, N1] * j; W[:, J] = t * j; W[:, N1] *= 1 - j; W[:, h] *= 1 - j
    b.W = W / W.sum(1, keepdims=True); own = lambda i: b.W[:, [b.id[q] for q in (f'head{i}', f'jaw{i}', f'n{i}.{b.necks - 1}')]].sum(1)
    for H in T: b.frame(H.at, H.yaw); b.eye(f'head{H.i}', EYE - H.mid, k.ball * r, k.look, k.pupil, k.slit, rim=.5, mat='Glaze' if k.iris else 'Glaze@eyes')
    for q in b.bits if k.iris else []: q['C'] = np.asarray(q['C']) * np.array(k.iris) # an eye of its own color: the game's is nearly black
    b.frame(); add(b, k.kind, 'nose', k.at, 'SkinRough', lambda c: f'head{int(np.argmin([np.linalg.norm(H.out(k(*k.right[1][1])) - c) for H in T]))}', k.nose); add(b, k.kind, 'claws', k.at, 'Horn', lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot', k.claws)
    for part_, mat, bone, color, node in k.extra: # horns, spines, a collar; bone: its name, or None: as the skin next to it, or 'near': all of a piece with one bone
        n = len(b.bits); add(b, k.kind, part_, k.at, mat, (lambda c: near_bone(b, c)) if bone == 'near' else (lambda c: None) if bone is None else 't0.0' if bone == 'tail' else bone, color)
        for q in b.bits[n:]:
            q['node'] = node
            if bone == 'tail': J = np.array([b.p(f't0.{i}') for i in range(5)]); a = unit(J[4] - J[0]); x = np.interp((q['V'] - J[0]) @ a, (J - J[0]) @ a, range(5)); w = np.zeros((len(x), len(b.at))); i = np.minimum(x.astype(int), 3); w[np.arange(len(x)), [b.id[f't0.{e}'] for e in i]] = 1 - (x - i); w[np.arange(len(x)), [b.id[f't0.{e + 1}'] for e in i]] = x - i; q['W'] = w # it bends along its bones
    for c, d, x, y, n, long in k.studs: # around a collar: its middle and the way through it as in the sculpture, its two radii; how many, how long
        d = unit(np.array(d, float)); e1 = unit(np.array((d[1], -d[0], 0))); e2 = np.cross(d, e1); s = lambda q: k.at(np.array(q, float))[0]; c = np.array((c[2], k.mid - c[0], c[1]), float)
        if x is None: Q = part(k.kind, 'collar')[0] - c; a_, h_ = Q @ e1, Q @ e2; turn_ = np.arctan2(h_, a_); far = np.hypot(a_, h_) # as wide as the collar is there
        for m in (1, -1) if c[0] else (1,):
            for i in range(n): w = (i + .5) / n * math.tau; e_ = np.abs((turn_ - w + math.pi) % math.tau - math.pi) < .16 if x is None else 0; g_ = np.percentile(far[e_], 90) if x is None else 0; p = c + (e1 * math.cos(w) + e2 * math.sin(w)) * g_ if x is None else c + e1 * x * math.cos(w) + e2 * y * math.sin(w); o = unit(e1 * math.cos(w) + e2 * math.sin(w)) if x is None else unit(e1 * math.cos(w) * y + e2 * math.sin(w) * x); b.horn(None, [s(p * (m, 1, 1)), s((p + o * long * .5) * (m, 1, 1)), s((p + o * long) * (m, 1, 1))], [r * long * .30, r * long * .17, r * 1.5], 'Iron', 5, 1, (.95, .92, .88), mir=False, node='Collar')
    if k.spike: b.horn('head0', [k(*p) for p in k.spike[0]], [q * r for q in k.spike[1]], 'Horn@horn', 7, 6, (.80, .76, .70), mir=False, flat=.80, ring=.16, twist=20., node='Horn') # for the al-mi'raj instead of antlers: the wardrobe shows one or the other
    # teeth and tongue lie inside the closed jaws and show when they open
    y_ = lambda u: k(u, 0)[1]; tooth = lambda u, x, up, long, w: ((x * r, y_(u), lip(y_(u)) - up * .006 * S / .13), (x * r * .96, y_(u) + .001, lip(y_(u)) + up * long * r), w * r)
    for H in T:
        b.frame(H.at, H.yaw)
        for bone, up in (('head', -1), ('jaw', 1)): fangs(b, f'{bone}{H.i}', [(p - H.mid, q - H.mid, w) for p, q, w in [tooth(*q[:2], up, *q[2:]) for q in k.teeth[bone[0]]]], sides=4, bend=.14)
        tongue(b, f'jaw{H.i}', *[np.array((0, y_(u), lip(y_(u)) + d * r)) - H.mid for u, d in k.tongue], *[q * r for q in k.licks])
    b.frame()
    pairs = lambda F: [(q, k(*p)) for q, p in F]; marks = dict(right=pairs(k.right), front=pairs(k.front))
    def after(C, P, N, h):
        dark = np.array((.022, .018, .017)); d = np.abs(P[:, 2] - lip(P[:, 1])); near = (P[:, 1] > corner - .004) * (h > .5); q = near * (1 - smooth(d, .0030 * k.lips, .0070 * k.lips)); C = C * (1 - q)[:, None] + dark * q[:, None] # dark lips
        q = (P[:, 2] < .035) * smooth(-N[:, 2], .55, .85); C = C * (1 - q)[:, None] + np.array((.060, .050, .046)) * q[:, None]; l = C.mean(1, keepdims=True); x = l / np.median(l); C = C * np.where(x < 1, x ** k.dark, x ** (k.deep - 1)); C = C * grain(P, h, k.at.scale, 1 - smooth(P[:, 2], .16 * k.at.scale, .42 * k.at.scale) + (P[:, 2] < 0))[:, None] ** (k.hairs * 1.); return k.paint(k, C, P, N, h) if k.paint else C # the soles
    if k.lips < 1: # small jaws lose their edge with the triangles: the lower lip rises to the line again, the upper one comes down to it
        h = b.W[:, [b.id['head0'], b.id['jaw0']]].sum(1) > .5; J = h & (b.jaw > .5); end = [b.V[q, 1].max() for q in (J, h & ~J)]; short = max(0, end[1] - end[0] - .008); b.V[J, 1] += short * smooth(b.V[J, 1], corner, end[0]); print(f'## the lower jaw comes {short * 1000:.1f} mm forward')
        if k.nook: d = b.V[:, 2] - lip(b.V[:, 1]); q = (b.jaw > .35) & (np.abs(b.V[:, 1] - corner) < .006) & (d < -.004) & (d > -k.nook); b.V[q, 2] -= d[q]; print(f'## {q.sum()} points close the corners of the mouth')
        y = np.linspace(corner + .004, b.V[h, 1].max(), 9); e = (y[1] - y[0]) * 1.7
        for low_ in (True, False):
            m = h & (b.V[:, 1] > corner + .002) & ((b.jaw > .5) == low_); z = b.V[:, 2]; at = lambda q: [z[i].max() if low_ else z[i].min() for i in (np.where(m & (np.abs(b.V[:, 1] - q) < e))[0],) if len(i)]; pts = [(q, r_[0]) for q in y for r_ in (at(q),) if r_]
            if len(pts) < 3: continue
            u_, edge = np.array(pts).T; miss = np.clip((lip(u_) - edge) * (1 if low_ else -1), 0, .006); d = np.interp(b.V[:, 1], u_, edge) - z; b.V[m, 2] += (np.interp(b.V[:, 1], u_, miss) * (1 - smooth(np.abs(d), .004, .026)) * smooth(b.V[:, 1], corner + .003, corner + .022) * (1 if low_ else -1))[m]; print('## lip', 'below' if low_ else 'above', np.round(miss * 1000, 1))
    for H in T:
        Q = H.back(b.V); A = Q[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); inner = (np.abs(A[..., 2] - lip(A[..., 1])).max(1) < .0036 * max(1, r * 900) * k.gap) & (A[..., 1].min(1) > corner - .010) & (np.abs(fn[:, 2]) > .5) & ((own(H.i)[b.F].mean(1) > .5) if many else True); i, f = np.unique(b.F[inner], return_inverse=True); q = Q[i, 1] > corner - .001; Q[i[q], 2] = lip(Q[i[q], 1]) + np.sign(Q[i[q], 2] - lip(Q[i[q], 1])) * .0004; b.V[i] = H.out(Q[i]) # the lips meet
        rim = np.isin(i, b.F[~inner])[:, None] & (k.lips < 1); b.bit(b.V[i], f.reshape(-1, 3), 'Skin', color=np.where(rim, (.05, .03, .03), np.array((.42, .12, .11)) * (.35 + .65 * smooth(Q[i][:, 1], corner, corner + .05))[:, None]), weights=b.W[i], ao=False); b.F, b.fmat = b.F[~inner], b.fmat[~inner]
    b.find(); real = b.V, b.N
    if many: # the side heads are colored as the middle one, whose place they take for that
        for H in T:
            if H.yaw: w = smooth(own(H.i) + .5 * b.W[:, b.id[f'n{H.i}.0']], .30, .75)[:, None]; b.V = b.V + (H.back(b.V) - b.V) * w; b.N = unit(b.N + (b.N @ H.R - b.N) * w)
    def coat():
        F = Coat(b, k.kind, marks, k.skin, wide=k.wide, tall=k.tall * r); F.trust(k.behind, 1., k(k.rump, 0)[1], k.tailwide * k.at.scale); F.allow = lambda name, P: smooth(P[:, 1], k(k.breast - 200, 0)[1], k(k.breast, 0)[1]) if name == 'front' else 1.; return F
    if k.light: # white parts take the game's light color, and a picture of their own that is made for it: under an orange coat they would come out orange. The skin is cut along their border
        F = coat(); F.same(); side = np.where(b.V[:, :1] >= 0, 1, -1) * (1, 0, 0) + (0, 1, 1); lg = np.zeros(len(b.V)); np.maximum.at(lg, b.F.ravel(), np.repeat(1. * np.isin(F.part, ('fore', 'hind')), 3)); V = F.look(b.V * side, b.soft(2) * side, F.near, lg)
        E = np.concatenate([b.F[:, [0, 1]], b.F[:, [1, 2]], b.F[:, [2, 0]]]); V = b.blur(k.paint(k, V, b.V * side, b.soft(2) * side, F.near) if k.paint else V, E, 2); f = np.minimum(k.pale + 1.1 * k.soft - (V.max(1) - V.min(1)) / np.maximum(V.max(1), 1e-4), (V.mean(1) - .07) * 3); f = np.minimum(f, k.whites(*k.uv(b.V))) if k.whites else f; b.region(np.maximum(f, below(k, b.V * side, b.soft(2) * side, F.near) - .12) if k.under else f, 'white'); b.find()
    white = b.fmat == 'white'; b.jaw = None; F = coat(); was = R.coat_color
    if k.light: R.coat_color = lambda C, at=80: was(C[(C.max(1) - C.min(1)) / np.maximum(C.max(1), 1e-4) > k.pale], at) # what is white says nothing about the color of the coat
    V = F.lay(bake=bake, after=after, **k.lay); R.coat_color = was
    if k.light:
        G, L = [np.array(R.hexc(q)) for q in k.game]; q_ = np.clip(F.high * G / F.ref * np.array(k.light) / (.80 * L), .2, 1.2)
        def meet(C, P, N, h): C = after(C, P, N, h); w = whiteness(k, C)[:, None]; return C * (q_ * (1 - w) + w) # where both pictures meet they show the same color in the game: no edge
        F.name = k.skin + 'Light'; R.coat_color = lambda *a: np.array(k.light, float); F.lay(bake=bake, after=meet, **{**k.lay, 'high': .80, 'own': None}); R.coat_color = was; b.fmat[:] = np.where(white, k.skin + 'Light@light', k.skin + '@coat'); print(f'## {white.sum()} faces are white')
    if k.glow and bake: glow(b, F, k)
    if locks: F.hair(V, locks(k))
    if many: b.V, b.N = real; b.find()
    if tone: # white parts keep their white, a little darker at most
        side = np.where(b.V[:, :1] >= 0, 1, -1) * (1, 0, 0) + (0, 1, 1); C = np.clip(tone(*k.uv(b.V), b.N), 0, 1); w = whiteness(k, k.paint(k, V, b.V * side, b.soft(2) * side, F.near) if k.paint else V)[:, None] if k.light else 0.; C = C * (1 - w) + (.5 + .5 * C.mean(1, keepdims=True)) * w; b.color = b.color * C
    if b.tails > 1: fan(b, k)
    if k.quills: k.quills(b, k, long=quill)
    dark = b.shadow
    def shadow(*a): # a build may push a point into the skin next to it: a black spot, unless its neighbors are dark as well
        dark(*a); E = np.concatenate([b.F[:, [0, 1]], b.F[:, [1, 2]], b.F[:, [2, 0]]]); b.shade = np.maximum(b.shade, .92 * b.blur(b.shade[:, None], E, 2)[:, 0])
    b.shadow = shadow
    b.bits = [q for q in b.bits if q['node'] not in less]
    if horns != 1:
        for q in b.bits:
            if q['node'] in ('Horns', 'Horn'): c = k(*k.hornbase); q['V'] = both(q['V'], lambda P: c + (P - c) * horns) if q['node'] == 'Horns' else k(996, 672) + (q['V'] - k(996, 672)) * horns ** .6; q['UV'] = q['UV'] * horns
    if warp: # horns go with the skull; the ears that grow beside them leave them alone
        own_ = [q for q in b.bits if q['node'] in ('Horns', 'Horn')]; b.bits = [q for q in b.bits if q['node'] not in ('Horns', 'Horn')]; bend(b, warp); up_ = np.array([(0., 0., 1.)]); bend(SimpleNamespace(V=up_, N=up_, bits=own_, find=lambda: None), warp.plain); b.bits += own_
    n = b.soft(1); bad = (b.N * n).sum(1) < .45; b.N[bad] = n[bad]; print(f'## {bad.sum()} directions of the skin set right') # a sharp fold in the triangles looked black
    b.write(out or 'Beasts/' + name)

def cracks(P, size, seed=0):
    """Borders of cells around scattered points: how far from the next one, in cells."""
    p = P / size; p = p + noise(p * 2.2, seed) [:, None] * (.10, .16, .12); f = np.floor(p); A = np.full(len(p), 9.); B = A.copy(); h = lambda i, j, k, s: (np.sin(i * 127.1 + j * 311.7 + k * 74.7 + s * 41.3) * 43758.5453) % 1
    for x in (-1, 0, 1):
        for y in (-1, 0, 1):
            for z in (-1, 0, 1): c = f + (x, y, z); q = p - c - np.stack([h(*c.T, seed + e) for e in range(3)], 1) * .85 - .075; d = np.sqrt((q * q).sum(1)); n = d < A; B = np.where(n, A, np.minimum(B, d)); A = np.minimum(A, d)
    return B - A
def glow(b, F, k, size=1024):
    """Fine cracks in the skin that glow, around the places that k.glow names: a picture of their own beside the skin's."""
    g = k.glow; T = np.stack([F.U[..., 0] * size, (1 - F.U[..., 1]) * size], 2); m, tri, bary = R.raster(T, size, size, True); P = (b.V[b.F[tri[m]]] * bary[m][..., None]).sum(1); P[:, 0] = np.abs(P[:, 0]); u, v = k.uv(P); s = k.at.scale
    near = np.max([1 - smooth(np.hypot(u - a, v - e) + 110 * noise(P * 11 / s, 5), r * .30, r * .85) for a, e, r in g['places']], 0); d = cracks(P / s, g['size'], 3); w = g['wide'] * near * (.75 + .5 * noise(P * 30 / s, 8)); core = 1 - smooth(d, w * .35, w + 1e-3); halo = (1 - smooth(d, 0, .16)) * near ** 2 * .10; C = np.array((1., .30, .045)) * (core * (near > .03))[:, None] + np.array((1., .10, .012)) * halo[:, None]
    img = np.zeros((size, size, 3)); img[m] = C; d = os.path.join(ASSETS, 'Materials', F.name); R.save_picture(d, 'Emissive', R.srgb(np.clip(img, 0, 1)), q=80); json.dump(dict(meters=1, tintable=True, emissive=[1., 1., 1.], plain=True), open(os.path.join(d, 'material.json'), 'w'), indent=1); print(f'## cracks glow on {(core > .5).mean():.1%} of the skin')

def whiteness(k, C):
    """How much a color of the sheet belongs to the white parts, 0 to 1: they pass over into the coat within k.soft."""
    s = (C.max(1) - C.min(1)) / np.maximum(C.max(1), 1e-4); return smooth(k.pale + k.soft - s, 0, 2 * k.soft) * smooth(C.mean(1), .07, .14)

def fan(b, k):
    """Many tails: the one that was sculpted, straight along the middle chain of bones, once more on each of the others, each one curved: its end turns up."""
    m = b.tails // 2; ids = lambda i: [b.id[f't{i}.{j}'] for j in range(5)]; root = b.p(f't{m}.0'); t = b.W[:, ids(m)].sum(1); faces = np.where(t[b.F].mean(1) > .5)[0]; i, f = np.unique(b.F[faces], return_inverse=True); f = f.reshape(-1, 3); U = b.UVs; q = np.random.RandomState(3); long = np.linalg.norm(b.p(f't{m}.4') - root)
    V0, N0 = b.V.copy(), b.N.copy(); o = unit(b.p(f't{m}.4') - root); share = smooth(t, .05, .6)[:, None]
    def to(n, P, N): # the straight tail's points on tail n
        a = unit(b.p(f't{n}.4') - root); out = n - m; curl = (.22 if out == 0 else .46 if a[2] < .1 else .30) * q.uniform(.85, 1.15); size = q.uniform(.93, 1.05); x = np.cross(o, a); c = o @ a; X = np.array([(0, -x[2], x[1]), (x[2], 0, -x[0]), (-x[1], x[0], 0)]); R = np.eye(3) + X + X @ X / (1 + c) # turned from the one to the other
        s = np.clip((P - root) @ o / long, 0, 1.1); L = (P - root - np.outer(s * long, o)) @ R.T; up = unit(np.array((np.sign(out) * .25, -.15, 1.)) - a * (np.array((np.sign(out) * .25, -.15, 1.)) @ a)); y = curl * (s ** 2 * 1.25 - s * .25) * long; dy = curl * (s * 2.5 - .25); g = 1 / np.sqrt(1 + dy ** 2)
        lu = L @ up; T = np.outer(g, a) + np.outer(g * dy, up); Nn = np.outer(g, up) - np.outer(g * dy, a); W = root + size * (np.outer(s * long, a) + np.outer(y, up) + (L - np.outer(lu, up)) + Nn * lu[:, None]); M = N @ R.T; na, nu = M @ a, M @ up; return W, M - np.outer(na, a) - np.outer(nu, up) + T * na[:, None] + Nn * nu[:, None]
    for n in range(b.tails):
        P, N = to(n, V0[i], N0[i])
        if n == m: b.V[i] = V0[i] * (1 - share[i]) + P * share[i]; b.N[i] = unit(N0[i] * (1 - share[i]) + N * share[i]); continue
        W = np.zeros((len(i), len(b.at))); W[:, ids(n)] = b.W[i][:, ids(m)]; rest = b.W[i].copy(); rest[:, ids(m)] = 0; W += rest; k0 = len(b.V)
        b.V = np.concatenate([b.V, P]); b.N = np.concatenate([b.N, unit(N)]); b.W = np.concatenate([b.W, W]); b.color = np.concatenate([b.color, b.color[i]]); b.reg = np.concatenate([b.reg, b.reg[i]]); b.bend = np.concatenate([b.bend, b.bend[i]]); b.F = np.concatenate([b.F, f + k0]); b.fmat = np.concatenate([b.fmat, b.fmat[faces]]); U = np.concatenate([U, U[faces]])
    b.UVs = U; b.own_uv = lambda usual: U; b.find()

# ------------------------------------------------------------ other builds: they move the finished animal
def about(P, c, r, to, k):
    """Everything around c, within r, k times as large (a number or one for each direction); it fades out until to."""
    c = np.array(c, float); d = np.linalg.norm(P - c, axis=1); w = (1 - smooth(d, r, to))[:, None]; return P + (P - c) * (np.array(k, float) - 1) * w
bell = lambda x, at, wide: np.exp(-((x - at) / wide) ** 2)
def both(P, f): return np.where(P[:, :1] >= 0, f(P), f(P * flip) * flip) # f: for the right half
def slim(P, k, lo=.30, hi=.42):
    """The trunk k times as wide, the legs under it stay."""
    P = P.copy(); P[:, 0] *= 1 + (k - 1) * smooth(P[:, 2], lo, hi); return P

def drop(Q, k, turn):
    """Ears that hang: above the hinge they bend outwards and forward, by so many degrees."""
    s = k.at.scale; h = k(*k.hinge); e = unit(np.array((.72, .69, 0.))); a = math.radians(turn); l = .055 * s; up = Q[:, 2] - h[2]; on = (up > 0) & (Q[:, 0] > h[0] - .055 * s) & (np.linalg.norm(Q[:, :2] - h[:2], axis=1) < .13 * s); t = a * np.clip(up / l, 0, 1); r = l / a; more = np.maximum(up - l, 0)
    d = (Q - h) @ e; o = r * (1 - np.cos(t)) + more * np.sin(t) + d * np.cos(t); z = r * np.sin(t) + more * np.cos(t) - d * np.sin(t); W = Q + e * (o - d)[:, None]; W[:, 2] = h[2] + z; return np.where(on[:, None], W, Q)
def shade(back=1., low=1., spine=None, wide=60):
    """A tone for dog(): back and low: numbers or colors by which the upper and the lower half are darkened; spine: a line along the back."""
    def f(u, v, N): w = smooth(v, 430, 640)[:, None]; C = np.ones(3) * low * (1 - w) + np.ones(3) * back * w; return C if spine is None else C * (1 + (np.ones(3) * spine - 1) * (smooth(N[:, 2], .45, .85) * smooth(v, 480, 600))[:, None])
    return f

def build(k, wide=1., ruff=1., tuck=0., back=0., ears=1., head=1., muzzle=1., tail=1., legs=1., paws=1., high=0., hang_=0., fan_=1.):
    """A build of a kind. wide: the trunk; ruff: neck and mane; tuck: how far the belly is drawn up, back: the back raised (m); ears, head, tail, legs, paws: how
    large or thick; muzzle: how long; high: longer legs (m); hang_: ears that hang, by so many degrees; fan_: how long many tails are."""
    s = k.at.scale; ear, hd = k(*k.ear), k(*k.crown); n = k(*k.ruff); line = np.array([k(*q) for q in k.tailline]) if k.tailline else None; body = k(0, k.belly)[2]; nose = k(k.face[0], k.face[1]); F = [(np.array(k(u, 60, x)), h) for h, (u, x) in enumerate(k.feet)]; mid = (F[0][0][1] + F[1][0][1]) / 2; half = abs(F[0][0][1] - F[1][0][1]) / 2
    foot = ear - (0, 0, k.earfoot * k.r); wide_ = .15 * s * k.earsize
    def grow(q): d = q - foot; return q + d * ((ears - 1) * smooth(d[:, 2], 0, .055 * s) * (1 - smooth(np.linalg.norm(d[:, :2], axis=1), wide_ * .8, wide_)) * smooth(q[:, 0], .30 * ear[0], .62 * ear[0]))[:, None] # an ear grows from its foot: the brow and the crown stay
    b0 = Beast(row=k.row, **k.words); T = turned(b0); root = b0.p(f't{b0.tails // 2}.0')
    def warp(P):
        P = np.array(P, float)
        if len(T) > 1 and ears != 1: # each head's ears
            n0 = np.argmin([np.linalg.norm(P - H.out(k(k.ear[0], k.ear[1])), axis=1) for H in T], 0)
            for i, H in enumerate(T): P = np.where((n0 == i)[:, None], H.out(both(H.back(P), grow)), P)
        if fan_ != 1: d = P - root; P = P + d * ((fan_ - 1) * smooth(-d[:, 1], .02, .12) * smooth(P[:, 2], .10, .18))[:, None]
        if hang_: P = both(P, lambda q: drop(q, k, hang_))
        P = np.array(P, float); up = smooth(P[:, 2], body - .02 * s, body + .14 * s); trunk = up * (1 - smooth(P[:, 1], hd[1] - .16 * s, hd[1] - .04 * s)) * (1 - smooth(-P[:, 1], half + .10 * s - mid, half + .18 * s - mid))
        def f(Q):
            if len(T) == 1 and ears != 1: Q = grow(Q)
            for p, h in F:
                if paws != 1: Q = about(Q, p, .06 * s, .14 * s, (paws, paws, 1.))
                if legs != 1: w = smooth(.40 * s - Q[:, 2], 0, .08 * s) * smooth(Q[:, 2], .06 * s, .12 * s) * (np.abs(Q[:, 1] - p[1]) < .30 * s) * smooth(Q[:, 0], .02 * s, .05 * s); c = p[0]; Q = np.stack([Q[:, 0] + (Q[:, 0] - c) * (legs - 1) * w, Q[:, 1], Q[:, 2]], 1)
            return Q
        Q = both(P, f); Q[:, 0] *= 1 + (wide - 1) * trunk; w = bell(P[:, 1], n[1], .20 * s) * smooth(P[:, 2], n[2] - .34 * s, n[2] - .16 * s); Q[:, 0] *= 1 + (ruff - 1) * w; Q[:, 2] += np.maximum(P[:, 2] - n[2], -.12 * s) * (ruff - 1) * .45 * w * (1 - smooth(P[:, 1], hd[1] - .10 * s, hd[1]))
        t = bell(P[:, 1], mid - .28 * half, .52 * half) * trunk; Q[:, 2] += tuck * bell(P[:, 1], mid - .30 * half, .60 * half) * smooth(k.at.scale * .62 - P[:, 2], 0, .16 * s) * smooth(P[:, 2], body - .06 * s, body) * (np.abs(P[:, 0]) < .16 * s) + back * bell(P[:, 1], mid, half) * smooth(P[:, 2], .60 * s, .76 * s) * trunk
        if head != 1: Q = about(Q, hd, .17 * s, .32 * s, head)
        if muzzle != 1: e = k(*k.eye)[1]; w = smooth(P[:, 1], e - .02 * s, e + .05 * s); Q[:, 1] += (P[:, 1] - e) * (muzzle - 1) * w
        if tail != 1 and line is not None: o = np.argsort(line[:, 2]); c = np.interp(P[:, 2], line[o, 2], line[o, 1]); w = smooth(line[0, 1] - P[:, 1], .02 * s, .09 * s) * (1 - smooth(np.abs(P[:, 0]), k.tailwide * s, (k.tailwide + .015) * s)); Q[:, 0] *= 1 + (tail - 1) * w; Q[:, 1] += (P[:, 1] - c) * (tail - 1) * w
        if high: Q[:, 2] += high * smooth(P[:, 2], .06 * s, .40 * s)
        return Q
    warp.plain = warp if ears == 1 and not hang_ else build(k, wide, ruff, tuck, back, 1., head, muzzle, tail, legs, paws, high, 0., fan_); return warp

DARK = lambda P: np.array((.055, .048, .044)) * (1.2 - .5 * smooth(np.abs(P[:, 2]), 0, .03))[:, None]
BASE = dict(glow=None, studs=[], spike=None, fine=(.95, .85, .85), low=(.15, .75), soft=.12, game=None, iris=None, nook=0, tris=10800, chin=60, hairs=.60, deep=1.15, dark=.60, hornbase=None, hinge=None, earfoot=45, gap=1., nose=np.array(NOSE) * .45, foot=125, claws=DARK, look=(.45, 1, .06), pupil=.50, slit=1., wide=.86, paint=None, light=None, tall=0., quills=None, rise=.16, whites=None, under=None, extra=[], lips=1., pale=.36, behind=.35, rump=250, breast=720, earsize=1., tailwide=.074, more=[], tailline=None, lay=dict(high=.68, chroma=.9), trunk=[(300, 590, 0, 280, 280, 320), (540, 580, 0, 290, 330, 370), (780, 570, 0, 310, 300, 430)], neck=(170, 150, 120), skull=[(1110, 845, 0, 95), (1180, 800, 0, 75), (1260, 735, 0, 45), (1310, 722, 0, 32)])
WOLF = Kind('wolf', 600, 1.18, .035, dict(leg=.60, body=.17, chest=.21, length=.748, neck=.255, rise=.66, skull=.13, muzzle=.23, limb=.042, tail=.72, drop=-2.85), **{**BASE, **dict(skin='Beasts_Wolf', words=dict(head='wolf', tail='bushy'),
    lip=[(1200, 706), (1220, 699), (1245, 690), (1280, 684), (1335, 688)], eye=(1201, 815, 45), ball=14, ear=(1105, 925, 98), face=(1235, 760, 190, 90), feet=[(925, 92), (258, 122)], crown=(1120, 830), ruff=(985, 690), belly=370, more=[(230, 660, 0, 230, .45), (110, 380, 0, 220, .40), (930, 520, 0, 230, .35)], tailline=[(214, 660), (174, 600), (142, 480), (110, 365), (70, 272), (38, 200)],
    fore=(868, 540, 100, 85, 45, 32, 60), hind=(300, 520, 105, 95, 42, 30, 60), tail=(48, 54, 64, 60, 34),
    teeth=dict(h=[(1284, 13, 12, 4.8), (1286, 5, 5, 3.), (1268, 18, 6, 4.2), (1250, 21, 7, 4.6), (1232, 24, 7, 5.)], j=[(1277, 12, 18, 4.6), (1280, 5, 6, 2.8), (1260, 17, 7, 4.), (1243, 20, 8, 4.4), (1226, 23, 8, 4.8)]), tongue=((1215, -4), (1250, 2), (1285, 1)), licks=(15, 5),
    right=[((1.210, .815), (1213, 815, 52)), ((1.340, .728), (1338, 728, 0)), ((1.115, .925), (1105, 925, 98)), ((1.200, .706), (1200, 706, 0)), ((1.27, .672), (1270, 672, 0))],
    front=[((.137, .805), (1213, 815, 47)), ((.241, .805), (1213, 815, -47)), ((.188, .705), (1338, 728, 0)), ((.090, .925), (1105, 925, 98)), ((.290, .925), (1105, 925, -98)), ((.172, .697), (1338, 727, 13)), ((.204, .697), (1338, 727, -13)), ((.188, .655), (1290, 680, 0))])})

def dog_paint(k, C, P, N, h):
    """The black mask goes on under the chin, and the belly is tan as in the sheet's view from below."""
    r = k.at.scale; ink = np.array((.016, .014, .014)); q = smooth(P[:, 1], k(1165, 0)[1], k(1215, 0)[1]) * (P[:, 2] < k(0, 712)[2]) * (h > .4); q = np.maximum(q, (np.linalg.norm((P - k(1322, 726)) * (1, 1, 1), axis=1) < .062 * r) * 1. * (h > .4)); C = C * (1 - .92 * q)[:, None] + ink * .92 * q[:, None]
    q = smooth(-N[:, 2], .15, .6) * smooth(P[:, 2], k(0, 280)[2], k(0, 330)[2]) * (P[:, 1] < k(960, 0)[1]) * (P[:, 1] > k(330, 0)[1]) * (h < .1); return C * (1 - q)[:, None] + np.array((.46, .28, .14)) * q[:, None]

DOG = Kind('dog', 620, 1.08, .022, dict(leg=.50, body=.16, chest=.20, length=.688, neck=.224, rise=.896, skull=.12, muzzle=.22, limb=.042, tail=.68, drop=-1.93, dock=-.05), **{**BASE, **dict(skin='Beasts_Dog', words=dict(head='wolf', tail='thin'), paint=dog_paint, dark=.85, hinge=(1095, 888, 92), lay=dict(high=.68, face=.001, chroma=.85), pupil=.62, rump=300, belly=320, wide=.88,
    trunk=[(320, 500, 0, 230, 260, 270), (540, 524, 0, 224, 330, 320), (780, 510, 0, 264, 300, 390)], neck=(150, 125, 100), skull=[(1096, 806, 0, 85), (1164, 780, 0, 70), (1250, 725, 0, 48), (1304, 720, 0, 34)],
    lip=[(1180, 697), (1205, 689), (1245, 684), (1285, 687), (1337, 698)], eye=(1196, 802, 45), ball=13, ear=(1095, 905, 92), earsize=1.15, face=(1220, 755, 190, 100), feet=[(945, 97), (225, 122)], crown=(1110, 795), ruff=(990, 640),
    tailline=[(256, 548), (220, 512), (193, 436), (164, 348), (120, 264), (64, 206), (18, 166)], more=[(230, 560, 0, 200, .45), (120, 290, 0, 200, .40), (960, 480, 0, 220, .35)],
    fore=(905, 480, 100, 80, 43, 30, 60), hind=(320, 450, 104, 92, 42, 28, 60), tail=(38, 38, 46, 48, 30),
    teeth=dict(h=[(1286, 13, 12, 4.8), (1292, 5, 5, 3.), (1270, 19, 6, 4.2), (1252, 23, 7, 4.6), (1234, 26, 7, 5.)], j=[(1279, 12, 18, 4.6), (1286, 5, 6, 2.8), (1262, 18, 7, 4.), (1245, 22, 8, 4.4), (1228, 25, 8, 4.8)]), tongue=((1200, -4), (1240, 2), (1278, 1)), licks=(16, 5),
    right=[((1.203, .803), (1211, 802, 52)), ((1.338, .730), (1338, 730, 0)), ((1.095, .905), (1095, 905, 92)), ((1.170, .690), (1180, 697, 0)), ((1.265, .668), (1268, 669, 0))],
    front=[((.121, .800), (1211, 802, 47)), ((.220, .800), (1211, 802, -47)), ((.172, .705), (1338, 730, 0)), ((.075, .905), (1095, 905, 92)), ((.269, .905), (1095, 905, -92)), ((.156, .711), (1338, 729, 13)), ((.188, .711), (1338, 729, -13)), ((.172, .655), (1290, 676, 0))])})

def bare(C, q, dark, P, grainy=.3): c = np.array(dark) * (1 + grainy * noise(P * 45, 3) + grainy * noise(P * 130, 4))[:, None]; return C * (1 - q)[:, None] + c * q[:, None]
def below(k, P, N, h):
    """The sheets show the white belly only from below: 1 on it. k.under: where it begins and ends, and how high it reaches."""
    u, v = k.uv(P); x = np.abs(P[:, 0]) / k.at.scale * 1000; leg = smooth(x, k.fore[2] - 48, k.fore[2] - 28) * (1 - smooth(np.abs(u - k.fore[0] + 25), 74, 96)) * np.maximum(1 - smooth(v, k.belly + 5, k.belly + 30), smooth(N[:, 0], .15, .45)); return (1 - leg) * smooth(-N[:, 2] + .16 * noise(P * (170, 40, 170) / k.at.scale, 7), *k.low) * smooth(v, k.belly - 125, k.belly - 85) * smooth(u, k.under[0] - 30, k.under[0] + 30) * (1 - smooth(u, k.under[1] - 40, k.under[1] + 20)) * (1 - smooth(v, k.under[2] - 30, k.under[2] + 20)) * (h < .3)
def pale_belly(k, C, P, N, h): return bare(C, smooth(below(k, P, N, h), .15, .85), np.array((.43, .405, .37)) * (1.12 - .25 * smooth(P[:, 2] * 0 + noise(P * (60, 18, 60) / k.at.scale, 6), -.4, .4))[:, None], P, .10)
FOX = Kind('fox', 800, .82, -.012, dict(leg=.404, body=.13, chest=.16, length=.532, neck=.219, rise=.517, skull=.10, muzzle=.14, limb=.03, tail=.936, drop=-1.2, dock=-.02), **{**BASE, **dict(skin='Beasts_Fox', words=dict(head='fox', tail='bushy'), belly=370, wide=.92, rump=430, tailwide=.098, light=(.80, .78, .74), game=('d88048', 'f4ece0'), pale=.50, paint=pale_belly, under=(690, 1190, 398), breast=1000, lay=dict(high=.68, chroma=.72),
    trunk=[(520, 575, 0, 280, 280, 320), (780, 575, 0, 300, 330, 360), (1050, 562, 0, 320, 300, 400)], neck=(170, 155, 125), skull=[(1420, 806, 0, 98), (1482, 770, 0, 75), (1550, 706, 0, 40), (1602, 690, 0, 27)],
    lip=[(1486, 687), (1515, 677), (1550, 664), (1585, 660), (1634, 668)], eye=(1504, 777, 48), ball=15, look=(.55, 1, .04), pupil=.40, soft=.14, low=(.42, .95), ear=(1395, 920, 108), earsize=1.2, face=(1530, 730, 200, 105), feet=[(1160, 100), (478, 132)], crown=(1440, 800), ruff=(1240, 670),
    tailline=[(440, 612), (388, 560), (338, 452), (268, 346), (188, 258), (104, 192), (38, 146)], more=[(440, 620, 0, 230, .45), (180, 270, 0, 260, .40), (1230, 500, 0, 230, .35)],
    fore=(1115, 500, 106, 82, 42, 29, 60), hind=(540, 510, 110, 95, 42, 28, 60), tail=(56, 66, 86, 90, 60),
    teeth=dict(h=[(1583, 11, 11, 4.4), (1588, 4, 5, 2.8), (1568, 15, 6, 3.8), (1550, 18, 6, 4.2), (1530, 21, 7, 4.6)], j=[(1576, 10, 15, 4.2), (1582, 4, 5, 2.6), (1560, 14, 6, 3.6), (1543, 17, 7, 4.), (1524, 20, 7, 4.4)]), tongue=((1505, -4), (1545, 2), (1580, 1)), licks=(13, 5),
    right=[((1.499, .780), (1513, 777, 53)), ((1.638, .700), (1638, 700, 0)), ((1.395, .925), (1395, 920, 108)), ((1.484, .688), (1486, 687, 0)), ((1.570, .646), (1572, 646, 0))],
    front=[((.143, .776), (1513, 777, 50)), ((.258, .776), (1513, 777, -50)), ((.200, .688), (1638, 700, 0)), ((.088, .915), (1395, 920, 108)), ((.312, .915), (1395, 920, -108)), ((.186, .681), (1638, 698, 11)), ((.214, .681), (1638, 698, -11)), ((.200, .638), (1590, 650, 0))])})

RAM = [(1232, 885), (1218, 942), (1172, 970), (1118, 952), (1090, 900), (1106, 846), (1154, 816), (1204, 824), (1240, 848)] # its horns on the sheet
def hell_paint(k, C, P, N, h):
    """Horns, spines and the collar are parts of their own: under them the skin is bare."""
    u, v = k.uv(P); A = np.array(RAM, float); d = np.full(len(P), 1e3)
    for a, e in zip(A[:-1], A[1:]): w = e - a; t = np.clip(((u - a[0]) * w[0] + (v - a[1]) * w[1]) / (w @ w), 0, 1); d = np.minimum(d, np.hypot(u - a[0] - t * w[0], v - a[1] - t * w[1]))
    q = 1 - smooth(d, 48, 62); n = np.array((.743, .669)); band = (u - 1085) * n[0] + (v - 698) * n[1]; q = np.maximum(q, smooth(band, -92, -78) * (1 - smooth(band, 34, 46))); q = np.maximum(q, (1 - smooth(np.abs(P[:, 0]) / k.at.scale * 1000, 20 + 30 * smooth(u, 550, 800), 34 + 34 * smooth(u, 550, 800))) * smooth(N[:, 2], .1, .5) * (u > 280) * (u < 1000)); return bare(C, q, (.030, .028, .029), P)
BROWN = lambda P: np.array((.27, .225, .17)) * (1 + .25 * noise(P * 60, 5))[:, None]
HELL = Kind('hellhound', 700, 1.16, .035, dict(leg=.556, body=.17, chest=.22, length=.76, neck=.234, rise=.731, skull=.14, muzzle=.236, limb=.05, tail=.693, drop=-1.554), **{**BASE, **dict(skin='Beasts_HellHound', glow=dict(places=[(985, 640, 170), (900, 700, 120), (1000, 460, 130), (420, 560, 170), (330, 480, 120), (700, 600, 150), (1290, 850, 110), (1110, 610, 140), (620, 690, 110), (400, 330, 90), (985, 250, 90)], size=.13, wide=.011), studs=[((1085, 698, 0), (0, -.743, .669), None, None, 16, 40)], words=dict(head='wolf', tail='thin'), paint=hell_paint, lay=dict(high=.74, chroma=1., own='544040'), hairs=0., dark=.35, hornbase=(1225, 880, 70), pupil=.45, rump=330, behind=.6, breast=960, belly=390, wide=.88, tailwide=.05, tris=9400,
    extra=[('horns', 'Horn@horn', 'head0', lambda P: BROWN(P) * (.72 + .22 * np.sin(np.arctan2(HELL.uv(P)[1] - 890, HELL.uv(P)[0] - 1160) * 26))[:, None], 'Horns'), ('spines', 'Horn@spines', 'near', lambda P: BROWN(P) * (.26 + .89 * smooth(HELL.uv(P)[0], 340, 385))[:, None], 'Spines'), ('collar', 'Iron', None, (.8, .75, .7), 'Collar')],
    trunk=[(420, 555, 0, 250, 260, 270), (620, 555, 0, 250, 330, 300), (860, 545, 0, 310, 300, 390)], neck=(160, 130, 110), skull=[(1215, 805, 0, 95), (1290, 780, 0, 80), (1370, 735, 0, 60), (1412, 730, 0, 48)],
    lip=[(1290, 700), (1320, 694), (1360, 687), (1395, 689), (1444, 704)], eye=(1310, 810, 52), ball=14, ear=(1172, 880, 106), earsize=.8, face=(1330, 770, 210, 80), feet=[(1020, 120), (290, 137)], crown=(1225, 800), ruff=(1060, 690),
    tailline=[(345, 612), (312, 595), (275, 540), (244, 470), (218, 396), (178, 326), (118, 268), (30, 230)], more=[(330, 600, 0, 200, .4), (150, 300, 0, 200, .35), (1040, 480, 0, 230, .3)],
    fore=(985, 500, 122, 92, 48, 34, 75), hind=(415, 470, 118, 100, 48, 34, 70), tail=(34, 33, 31, 24, 14),
    teeth=dict(h=[(1398, 21, 15, 6.), (1405, 7, 7, 3.6), (1378, 28, 8, 5.), (1356, 31, 9, 5.4), (1334, 34, 9, 5.8)], j=[(1390, 19, 22, 5.8), (1398, 6, 8, 3.4), (1370, 26, 9, 5.), (1348, 29, 10, 5.4), (1328, 32, 10, 5.6)]), tongue=((1315, -4), (1350, 2), (1390, 1)), licks=(21, 6),
    right=[((1.314, .811), (1323, 810, 59)), ((1.445, .755), (1443, 755, 0)), ((1.175, .880), (1172, 880, 106)), ((1.300, .697), (1290, 700, 0)), ((1.380, .663), (1380, 664, 0))],
    front=[((.177, .814), (1323, 810, 54)), ((.294, .814), (1323, 810, -54)), ((.236, .742), (1443, 755, 0)), ((.120, .870), (1172, 880, 106)), ((.350, .870), (1172, 880, -106)), ((.219, .741), (1443, 755, 15)), ((.253, .741), (1443, 755, -15)), ((.236, .668), (1395, 672, 0))])})

RINGS = lambda P: np.array((.46, .28, .245)) * (1 + .10 * np.sin(P[:, 1] * 420) + .12 * noise(P * 40, 2))[:, None]
SMALL = {**BASE, **dict(gap=1.2, earfoot=90, lips=.6, tris=6000, foot=130, hairs=.55, look=(1, .45, .10), pupil=.85, lay=dict(high=.68, size=768, chroma=.8), breast=1150, tailwide=0., nose=np.array((.50, .27, .24)))}
RAT = Kind('rat', 900, .50, .045, dict(leg=.1865, body=.17, chest=.16, length=.43, neck=.151, rise=.02, skull=.10, muzzle=.172, limb=.028, tail=1.487, drop=-.293, dock=-.14), **{**SMALL, **dict(skin='Beasts_Rat', words=dict(head='rat', tail='thin'), belly=210, rump=-3000, wide=.95,
    extra=[('tail', 'Skin', 'tail', RINGS, 'body')], trunk=[(350, 520, 0, 620, 560, 680), (700, 575, 0, 640, 620, 780), (1080, 570, 0, 580, 480, 660)], neck=(250, 220, 190), skull=[(1560, 690, 0, 210), (1740, 660, 0, 170), (1880, 620, 0, 110), (1980, 605, 0, 60)],
    lip=[(1800, 514), (1850, 505), (1910, 510), (1960, 524), (2036, 560)], eye=(1755, 731, 138), ball=41, ear=(1458, 850, 215), earsize=1.7, earfoot=45, face=(1780, 660, 330, 150), feet=[(1400, 152), (560, 325)], crown=(1600, 690), ruff=(1360, 610),
    fore=(1215, 430, 196, 105, 62, 40, 130), hind=(430, 390, 285, 170, 95, 42, 190), tail=(30, 25, 22, 18, 12),
    teeth=dict(h=[(1990, 6, 16, 6.)], j=[(1965, 6, 20, 6.)]), tongue=((1820, -4), (1880, 2), (1935, 1)), licks=(22, 7),
    right=[((1.755, .730), (1755, 731, 165)), ((2.040, .612), (2040, 612, 0)), ((1.465, .840), (1458, 850, 215)), ((1.800, .512), (1800, 514, 0)), ((1.870, .478), (1870, 482, 0))],
    front=[((.295, .735), (1755, 731, 150)), ((.530, .735), (1755, 731, -150)), ((.412, .570), (2040, 612, 0)), ((.190, .880), (1458, 850, 215)), ((.635, .880), (1458, 850, -215)), ((.387, .550), (2046, 604, 22)), ((.437, .550), (2046, 604, -22)), ((.412, .440), (1920, 490, 0))])})

HORN_OLD = lambda P: np.array((.36, .265, .185)) * (.72 + .75 * smooth(P[:, 2], .72, .88) + .18 * noise(P * (90, 90, 14), 5))[:, None]
LEPUS = {**SMALL, **dict(fine=(.86, .50, .60), low=(.42, .95), lips=.42, earfoot=115, rump=-3000, nose=np.array((.16, .09, .075)), look=(1, .30, .06), pupil=.50, iris=(.30, .135, .045), light=(.62, .60, .56), pale=.30, paint=pale_belly, hairs=.5, lay=dict(high=.68, size=896, chroma=.8), foot=100, breast=800)}
HARE = Kind('hare', 550, .83, .02, dict(leg=.301, body=.14, chest=.135, length=.472, neck=.124, rise=.837, skull=.085, muzzle=.123, limb=.034, dock=-.14), **{**LEPUS, **dict(skin='Beasts_Hare', game=('b89878', 'f0ece4'), words=dict(head='hare', tail='stub'), under=(400, 900, 335), tris=9100, more=[(720, 265, 0, 190, .40), (520, 265, 0, 190, .40), (360, 280, 0, 170, .4), (230, 560, 0, 230, .45), (480, 610, 0, 200, .35), (760, 580, 0, 200, .35), (80, 310, 0, 110, .75)], belly=270, wide=.95, whites=lambda u, v: np.where(u < 160, 1., (352 - v) / 200.),
    trunk=[(260, 445, 0, 270, 260, 320), (480, 456, 0, 290, 320, 370), (720, 450, 0, 290, 280, 360)], neck=(130, 100, 90), skull=[(955, 640, 0, 98), (1020, 640, 0, 84), (1080, 600, 0, 60), (1112, 588, 0, 38)],
    lip=[(1048, 550), (1078, 550), (1106, 556), (1138, 570)], eye=(1005, 680, 67), ball=25, ear=(868, 870, 105), earsize=1.4, face=(1030, 640, 160, 170), feet=[(835, 74), (320, 152)], crown=(985, 640), ruff=(870, 540), chin=30,
    fore=(805, 450, 84, 86, 40, 26, 60), hind=(285, 410, 108, 120, 50, 28, 110), tail=(40, 34),
    teeth=dict(h=[(1098, 4, 9, 3.6)], j=[(1090, 4, 8, 3.4)]), tongue=((1056, -3), (1078, 1), (1096, 1)), licks=(12, 4),
    right=[((1.005, .680), (1005, 680, 86)), ((1.138, .600), (1138, 600, 0)), ((.866, .880), (868, 870, 105)), ((1.050, .548), (1048, 550, 0)), ((1.060, .527), (1062, 528, 0))],
    front=[((.138, .690), (1005, 680, 80)), ((.282, .690), (1005, 680, -80)), ((.210, .598), (1138, 600, 0)), ((.098, .880), (868, 870, 105)), ((.322, .880), (868, 870, -105)), ((.186, .602), (1138, 602, 20)), ((.234, .602), (1138, 602, -20)), ((.210, .540), (1100, 540, 0))])})
JACK = Kind('jackalope', 560, .90, .0225, dict(leg=.30, body=.118, chest=.14, length=.499, neck=.12, rise=.732, skull=.095, muzzle=.15, limb=.034, dock=-.125), **{**LEPUS, **dict(skin='Beasts_Jackalope', spike=([(996, 650, 0), (1012, 720, 0), (1052, 850, 0), (1096, 1000, 0)], (25, 24, 16, 3)), game=('a88a6a', 'e8d8c0'), words=dict(head='hare', tail='stub'), under=(400, 920, 275), belly=210, wide=.95, whites=lambda u, v: np.where(u < 150, 1., (292 - v) / 200.),
    hornbase=(985, 672, 34), nook=.016, tris=8800, more=[(740, 205, 0, 200, .40), (540, 200, 0, 200, .40), (370, 215, 0, 180, .4), (230, 500, 0, 240, .45), (480, 600, 0, 200, .35), (760, 560, 0, 200, .35), (95, 300, 0, 110, .75)], extra=[('antlers', 'Horn@horn', 'head0', HORN_OLD, 'Horns')], trunk=[(250, 385, 0, 310, 260, 350), (480, 410, 0, 340, 320, 400), (720, 398, 0, 320, 280, 370)], neck=(140, 110, 95), skull=[(950, 582, 0, 108), (1022, 585, 0, 94), (1085, 546, 0, 66), (1130, 530, 0, 40)],
    lip=[(1058, 493), (1090, 493), (1122, 499), (1158, 513)], eye=(1015, 622, 76), ball=27, ear=(848, 800, 128), earsize=1.4, face=(1040, 585, 170, 160), feet=[(835, 79), (340, 170)], crown=(990, 580), ruff=(870, 480), chin=30,
    fore=(800, 400, 88, 92, 44, 28, 60), hind=(290, 340, 122, 135, 54, 30, 120), tail=(55, 50),
    teeth=dict(h=[(1115, 4, 9, 3.8)], j=[(1107, 4, 8, 3.6)]), tongue=((1066, -3), (1090, 1), (1110, 1)), licks=(13, 4),
    right=[((1.015, .622), (1015, 622, 96)), ((1.158, .550), (1158, 550, 0)), ((.845, .805), (848, 800, 128)), ((1.060, .490), (1058, 493, 0)), ((1.070, .468), (1072, 470, 0))],
    front=[((.152, .635), (1015, 622, 90)), ((.306, .635), (1015, 622, -90)), ((.228, .550), (1158, 550, 0)), ((.090, .810), (848, 800, 128)), ((.366, .810), (848, 800, -128)), ((.203, .548), (1158, 545, 20)), ((.254, .548), (1158, 545, -20)), ((.228, .475), (1115, 480, 0))])})

def quills(b, k, long=1., count=1080, seed=4):
    """Quills of their own, dark with a pale end, that lie backwards; between them the picture has the small ones."""
    s = k.at.scale; q = np.random.RandomState(seed); long, up, tint = long if isinstance(long, tuple) else (long, 0., (1., 1., 1.))
    def where(P, N): u, v = k.uv(P); return (1 - smooth(u, 420, 470)) * smooth(N[:, 2], -.7, -.1) * .75 + smooth(v + .28 * u, 640, 800) * (1 - smooth(u, 1380, 1560)) * smooth(N[:, 2], -.5, .1) * (1 - .55 * smooth(u, 1050, 1350)) * (v > 230)
    P, N, _ = b.spots(where, count, seed); u, v = k.uv(P); n = len(P); long = long * s * (.085 + .115 * (1 - smooth(u, 900, 1450)) * smooth(u, 200, 520)) * q.uniform(.75, 1.25, n); tail_ = (1 - smooth(u, 400, 520))[:, None]; D = unit(N * (.42 + up) + np.array((0, -1., .16)) * (1 - tail_) + np.array((0, -1., -.34)) * tail_ + q.normal(size=(n, 3)) * .10); A = unit(np.cross(D, N)); B = np.cross(D, A); r = s * .0052
    V = np.stack([P + r * (A * math.cos(a) + B * math.sin(a)) - D * .01 * s for a in (0, 2.09, 4.19)] + [P + D * long[:, None]], 1).reshape(-1, 3); i = np.arange(n)[:, None] * 4; F = np.concatenate([i + f for f in ((0, 1, 3), (1, 2, 3), (2, 0, 3))]); O = np.stack([A * math.cos(a) + B * math.sin(a) for a in (0, 2.09, 4.19)] + [N], 1).reshape(-1, 3)
    if (np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]) * O[F[:, 0]]).sum() < 0: F = F[:, ::-1]
    C = np.tile(np.array([(.10, .085, .075)] * 3 + [np.array((1., .95, .84)) * tint]), (n, 1)); w = b.W[[b.kd.find(Vector(p))[1] for p in P]]; b.bit(V, F, 'Horn@spines', color=C, normal=O, uv=np.stack([np.tile((0., .02, .04, .02), n), (np.arange(n)[:, None] * .37 + long[:, None] * np.array((0, 0, 0, 1.))).ravel()], 1), weights=np.repeat(w, 4, 0), node='Spines', ao=False)
def dim(k, C, P, N, h): l = C.mean(1); u, v = k.uv(P); most = .07 + .22 * smooth(v, 260, 420) + .10 * (u < 420); return C * (np.tanh(l / most) * most / np.maximum(l, 1e-4))[:, None] # pale paper between the quills
PORC = Kind('porcupine', 950, .62, -.031, dict(leg=.2285, body=.17, chest=.10, length=.412, neck=.155, rise=-.09, skull=.11, muzzle=.135, limb=.03, tail=.717, drop=-.39, dock=-.10), **{**SMALL, **dict(skin='Beasts_Porcupine', words=dict(head='rat', tail='stub', squat=True), paint=dim, belly=210, rump=-3000, wide=.95, tall=1., quills=quills, tris=5600, breast=1300, nose=np.array((.11, .075, .065)),
    trunk=[(560, 480, 0, 540, 420, 460), (880, 536, 0, 700, 640, 660), (1240, 520, 0, 620, 520, 600)], neck=(200, 150, 90), skull=[(1590, 580, 0, 230), (1660, 566, 0, 215), (1745, 540, 0, 180), (1835, 506, 0, 130), (1890, 498, 0, 85)], lips=.35,
    lip=[(1768, 410), (1800, 406), (1850, 412), (1908, 434)], eye=(1750, 595, 142), ball=25, look=(1, .5, .08), pupil=.8, ear=(1568, 690, 200), earsize=1., earfoot=15, face=(1760, 540, 300, 110), feet=[(1430, 187), (720, 282)], foot=140, crown=(1660, 570), ruff=(1400, 560), claws=lambda P: np.array((.20, .17, .14)) * (1.2 - .5 * smooth(np.abs(P[:, 2]), 0, .03))[:, None],
    fore=(1320, 420, 212, 110, 82, 66, 90), hind=(730, 370, 238, 160, 95, 68, 100), tail=(110, 70),
    teeth=dict(h=[(1868, 7, 14, 7.)], j=[(1842, 7, 18, 7.)]), tongue=((1775, -4), (1805, 1), (1832, 1)), licks=(22, 6),
    right=[((1.750, .595), (1750, 595, 160)), ((1.925, .525), (1922, 520, 0)), ((1.572, .690), (1568, 690, 200)), ((1.790, .405), (1790, 407, 0)), ((1.780, .380), (1780, 384, 0))],
    front=[((.335, .595), (1750, 595, 148)), ((.549, .595), (1750, 595, -148)), ((.443, .505), (1922, 520, 0)), ((.408, .477), (1922, 494, 26)), ((.478, .477), (1922, 494, -26)), ((.443, .365), (1850, 390, 0))])})

def cerb_paint(k, C, P, N, h):
    """The collars are parts of their own, and the side heads hide the shoulders on the sheet's front."""
    u, v = k.uv(P); x = np.abs(P[:, 0]) / k.at.scale * 1000; band = (u - 1205) * .79 + (v - 726) * .61; q = smooth(band, -78, -62) * (1 - smooth(band, 40, 54)) * (1 - smooth(h, .5, .8)); q = np.maximum(q, smooth(N[:, 1], .1, .4) * smooth(x, 105, 135) * smooth(v, 545, 580) * (1 - smooth(h, .3, .6))); q = np.maximum(q, smooth(N[:, 1], .1, .4) * smooth(v, 545, 575) * (1 - smooth(h, .3, .6)))
    return bare(C, q, (.040, .031, .026), P)
CERB = Kind('cerberus', 780, 1.16, .04, dict(leg=.541, body=.24, chest=.26, length=.84, neck=.23, rise=.25, skull=.14, muzzle=.236, limb=.055, tail=1.28, drop=-3.154, sinks=-.598, fan=1.3, apart=.08, lift=.08), **{**BASE, **dict(skin='Beasts_Cerberus', studs=[((1205, 726, 0), (0, -110, 85), 138, 166, 14, 38), ((1208, 694, 212), (105, -140, 73), 124, 148, 13, 36)], words=dict(head='wolf', tail='lizard', heads=3), paint=cerb_paint, lay=dict(high=.78, chroma=1.7), hairs=.35, dark=.80, pupil=.45, rump=400, behind=.5, breast=1100, belly=390, wide=.92, tailwide=.05, tris=10300,
    extra=[('collar', 'Leather', None, (.36, .33, .31), 'Collar'), ('spines', 'Horn', 'near', (.62, .58, .52), 'body')],
    trunk=[(480, 590, 0, 300, 300, 310), (700, 590, 0, 320, 340, 340), (960, 576, 0, 440, 340, 430)], neck=(140, 125, 100), skull=[(1345, 815, 0, 95), (1420, 790, 0, 80), (1500, 745, 0, 60), (1542, 740, 0, 48)],
    lip=[(1420, 708), (1450, 702), (1490, 695), (1525, 697), (1574, 712)], eye=(1440, 818, 52), ball=14, ear=(1308, 915, 88), earsize=.8, face=(1460, 780, 210, 80), feet=[(1130, 172), (330, 166)], crown=(1355, 810), ruff=(1130, 640),
    tailline=[(380, 645), (335, 634), (288, 580), (252, 490), (214, 408), (156, 340), (82, 302), (8, 285)], more=[(380, 620, 0, 220, .35), (180, 370, 0, 230, .30), (1130, 520, 0, 260, .3)],
    fore=(1095, 500, 172, 104, 54, 38, 80), hind=(460, 480, 142, 112, 54, 37, 75), tail=(36, 34, 30, 26, 14),
    teeth=dict(h=[(1528, 21, 15, 6.), (1535, 7, 7, 3.6), (1508, 28, 8, 5.), (1486, 31, 9, 5.4), (1464, 34, 9, 5.8)], j=[(1520, 19, 22, 5.8), (1528, 6, 8, 3.4), (1500, 26, 9, 5.), (1478, 29, 10, 5.4), (1458, 32, 10, 5.6)]), tongue=((1445, -4), (1480, 2), (1520, 1)), licks=(21, 6),
    right=[((1.440, .820), (1452, 818, 59)), ((1.574, .765), (1573, 765, 0)), ((1.318, .920), (1308, 915, 88)), ((1.420, .690), (1420, 706, 0)), ((1.490, .665), (1500, 670, 0))],
    front=[((.363, .830), (1452, 818, 54)), ((.480, .830), (1452, 818, -54)), ((.423, .768), (1573, 765, 0)), ((.335, .930), (1308, 915, 88)), ((.511, .930), (1308, 915, -88)), ((.408, .768), (1573, 765, 15)), ((.439, .768), (1573, 765, -15)), ((.423, .685), (1525, 682, 0))])})

def kit_paint(k, C, P, N, h):
    """The tail lies on the sheet among the others: it is painted, orange with a white end; its color runs out in points."""
    C = pale_belly(k, C, P, N, h); u, v = k.uv(P); t = ((50 - u) * .876 - (v - 603) * .482) / 588; q = smooth(-u, -75, -15) * smooth(v, 240, 290); r = k.at.scale; S = np.stack([P[:, 0] * 60 / r, (P[:, 1] * .876 + P[:, 2] * .482) * 5 / r, (P[:, 2] * .876 - P[:, 1] * .482) * 60 / r], 1); n = noise(S, 3) * .6 + noise(S * 2.3, 4) * .4
    red = np.array((.56, .235, .075)) * (1 + .38 * n - .18 * smooth(-N[:, 2], .1, .8))[:, None]; white = np.array((.80, .77, .70)) * (1 + .13 * n - .15 * smooth(-N[:, 2], .1, .8))[:, None]; w = smooth(t + .07 * n, .655, .685)[:, None]; return C * (1 - q)[:, None] + (red * (1 - w) + white * w) * q[:, None]
KIT = Kind('kitsune', 410, .85, -.005, dict(leg=.396, body=.13, chest=.16, length=.505, neck=.2236, rise=.679, skull=.10, muzzle=.14, limb=.03, tail=.99, tiers=1.), **{**BASE, **dict(skin='Beasts_Kitsune', words=dict(head='fox', tail='bushy', tails=9), belly=350, wide=.95, rump=130, tailwide=0., light=(.80, .78, .74), game=('e8a040', 'fff4e0'), pale=.50, paint=kit_paint, whites=lambda u, v: np.where(u < 40, (((50 - u) * .876 - (v - 603) * .482) / 588 - .60) * 3, (v - 335) / 100.), under=(290, 740, 392), breast=590, lay=dict(high=.64, chroma=1., own='dc8a44', crisp=.5), low=(.42, .95), hairs=.4, dark=.60, tris=8200,
    trunk=[(150, 556, 0, 280, 260, 300), (380, 554, 0, 290, 330, 330), (630, 540, 0, 310, 300, 376)], neck=(165, 150, 125), skull=[(967, 806, 0, 98), (1027, 770, 0, 75), (1095, 706, 0, 40), (1147, 690, 0, 27)],
    lip=[(1031, 687), (1060, 677), (1095, 664), (1130, 660), (1179, 668)], eye=(1049, 777, 48), ball=15, look=(.55, 1, .04), pupil=.40, soft=.14, ear=(940, 920, 108), earsize=1.2, face=(1075, 730, 200, 105), feet=[(732, 98), (93, 130)], crown=(985, 800), ruff=(805, 650), more=[(90, 580, 0, 200, .35), (780, 490, 0, 230, .3), (-230, 460, 0, 330, .18)],
    fore=(687, 490, 106, 82, 42, 29, 60), hind=(155, 480, 110, 95, 42, 28, 60), tail=(42, 52, 64, 62, 40),
    teeth=dict(h=[(1128, 11, 11, 4.4), (1133, 4, 5, 2.8), (1113, 15, 6, 3.8), (1095, 18, 6, 4.2), (1075, 21, 7, 4.6)], j=[(1121, 10, 15, 4.2), (1127, 4, 5, 2.6), (1105, 14, 6, 3.6), (1088, 17, 7, 4.), (1069, 20, 7, 4.4)]), tongue=((1050, -4), (1090, 2), (1125, 1)), licks=(13, 5),
    right=[((1.037, .778), (1058, 777, 53)), ((1.183, .700), (1183, 700, 0)), *[((1.037, .778), (1058, 777, 53))] * 3, ((1.183, .700), (1183, 700, 0)), ((.942, .925), (940, 920, 108)), ((1.032, .687), (1031, 687, 0)), ((1.112, .648), (1117, 646, 0))],
    front=[((.123, .785), (1058, 777, 50)), ((.236, .785), (1058, 777, -50)), *[((.123, .785), (1058, 777, 50)), ((.236, .785), (1058, 777, -50))] * 2, ((.179, .695), (1183, 700, 0)), ((.069, .925), (940, 920, 108)), ((.287, .925), (940, 920, -108)), ((.165, .690), (1183, 698, 11)), ((.193, .690), (1183, 698, -11)), ((.179, .645), (1135, 650, 0))])})

def ruffs(count, long, crest=0):
    """A thick ruff: loose hair around the neck and over the shoulders. crest: hair along the back, in the color of the mane if there is one."""
    def zones(k):
        s = k.at.scale
        def neck(P, N, r): u, v = k.uv(P); return smooth(u, 700, 860) * (1 - smooth(u, 1085, 1125)) * smooth(v, 430, 520) * (.35 + .65 * smooth(u, 800, 960))
        def back(P, N, r): u, v = k.uv(P); return smooth(N[:, 2], .72, .92) * smooth(u, 260, 420) * (1 - smooth(u, 1000, 1060)) * (np.abs(P[:, 0]) < .05 * s)
        return [(neck, count, long, .062, dict(lift=.20, droop=.45))] + ([(back, crest, long * .85, .05, dict(slot='mane', dark=.80, lift=.30, droop=.35))] if crest else [])
    return zones
G = 1.14 # how much larger a dire wolf is than a wolf, bones and all
DIRE = Kind('wolf', 600, 1.18 * G, .035 * G, {q: x * (1 if q in ('rise', 'tail', 'drop') else G) for q, x in WOLF.row.items()}, **{q: x for q, x in WOLF.__dict__.items() if q not in ('kind', 'mid', 'at', 'r', 'row')})

MAKE = {
    'DireWolf_1': (DIRE, dict(locks=ruffs(330, .125, 70), tone=shade((.44, .44, .47), (.66, .64, .64)), warp=build(DIRE, wide=1.24, ruff=1.42, back=.075, tail=1.45, ears=.80, muzzle=1.04, legs=1.34, paws=1.20, head=(1.16, 1.04, 1.08)))), # dark grey, high shoulders, a thick ruff
    'DireWolf_2': (DIRE, dict(locks=ruffs(240, .105, 120), tone=shade((.30, .25, .23), (.46, .38, .33)), warp=build(DIRE, wide=1.04, ruff=1.26, tuck=.07, back=.06, tail=1.05, ears=.98, muzzle=1.14, high=.07, legs=1.12, paws=1.12, head=(1.06, 1.03, 1.02)))), # black-brown, rangy, with a crest along the back
    'DireWolf_3': (DIRE, dict(locks=ruffs(380, .150), tone=shade((.74, .72, .72), (.84, .80, .78)), warp=build(DIRE, wide=1.38, ruff=1.58, back=.10, tail=1.75, ears=.64, muzzle=.92, legs=1.44, paws=1.26, head=(1.24, 1.05, 1.13)))), # ash-grey, massive, the largest ruff
    'Wolf_1': (WOLF, dict(bake=True)), # as on the sheet
    'Wolf_2': (WOLF, dict(tone=shade((.50, .47, .46), (.62, .58, .56)), warp=build(WOLF, wide=.74, ruff=.74, tuck=.085, tail=.56, legs=.84, ears=1.08, head=(.94, 1., .96)))), # lean and hungry, dark
    'Wolf_3': (WOLF, dict(tone=shade((1., .86, .68), (1., .90, .74)), warp=build(WOLF, wide=.86, ruff=.74, tuck=.04, tail=.80, ears=1.42, muzzle=1.14, high=.10, legs=.84, paws=.92, head=(.90, 1., .95)))), # from the plains: sandy, long legs, large ears
    'Wolf_4': (WOLF, dict(warp=build(WOLF, wide=1.24, ruff=1.34, back=.04, tail=1.50, ears=.68, muzzle=.86, legs=1.22, paws=1.12, head=(1.12, 1.02, 1.06)))), # from the north, in its winter coat
    'Dog_1': (DOG, dict(bake=True)), # a shepherd dog, as on the sheet
    'Dog_2': (DOG, dict(tone=shade((.42, .34, .30), (.62, .50, .42)), warp=build(DOG, wide=1.28, ruff=1.24, tail=.80, muzzle=.80, legs=1.24, paws=1.12, head=(1.18, 1.03, 1.08), hang_=150))), # a heavy yard dog: dark, a broad head with hanging ears
    'Dog_3': (DOG, dict(tone=shade((1., .80, .60), (1., .86, .70)), warp=build(DOG, wide=.72, ruff=.72, tuck=.085, tail=.52, ears=.72, muzzle=1.18, high=.11, legs=.80, paws=.88, head=(.86, 1., .92)))), # a running dog: tawny, lean, long legs, small ears
    'Fox_1': (FOX, dict(bake=True)), # a red fox, as on the sheet
    'Fox_2': (FOX, dict(tone=shade((.62, .60, .66), (.74, .70, .74), spine=(.45, .42, .42)), warp=build(FOX, wide=1.22, ruff=1.22, back=.02, tail=1.34, ears=.60, muzzle=.78, legs=1.16, paws=1.08, head=(1.12, 1., 1.05)))), # from the snow: dusky, round, with small ears and a short face
    'Fox_3': (FOX, dict(tone=shade((1., .93, .80), (1., .95, .84)), warp=build(FOX, wide=.74, ruff=.72, tuck=.040, tail=.62, ears=1.55, muzzle=1.08, high=.065, legs=.82, paws=.92, head=(.92, 1., .96)))), # from dry land: sandy, slender, very large ears
    'HellHound_1': (HELL, dict(bake=True)), # as on the sheet
    'HellHound_2': (HELL, dict(less=('Collar',), horns=.62, warp=build(HELL, wide=.72, ruff=.76, tuck=.08, tail=.80, muzzle=1.16, high=.09, legs=.80, paws=.92, head=(.86, 1., .93)))), # a young one that nobody chained: lean, small horns
    'HellHound_3': (HELL, dict(horns=1.24, tone=shade((.80, .62, .56), (.92, .74, .68)), warp=build(HELL, wide=1.24, ruff=1.10, back=.03, tail=1.45, muzzle=.86, legs=1.22, paws=1.12))), # a heavy old one, reddish, with great horns
    'Rat_1': (RAT, dict(bake=True)), # a brown rat, as on the sheet
    'Rat_2': (RAT, dict(tone=shade((.24, .23, .25), (.40, .38, .40)), warp=build(RAT, wide=1.36, ruff=1.32, back=.026, ears=.58, muzzle=.78, paws=1.16, legs=1.12, head=(1.20, 1., 1.10)))), # a fat old one from the sewers, nearly black
    'Rat_3': (RAT, dict(tone=shade((1., .70, .46), (1., .88, .74)), warp=build(RAT, wide=.64, ruff=.70, tuck=.024, ears=1.55, muzzle=1.22, high=.022, paws=.88, head=(.84, 1.03, .90)))), # a slim one, tawny, with large ears and a pointed face
    'Hare_1': (HARE, dict(bake=True)), # a brown hare, as on the sheet
    'Hare_2': (HARE, dict(tone=shade((.60, .60, .64), (.74, .73, .76)), warp=build(HARE, wide=1.24, ruff=1.20, back=.018, ears=.64, muzzle=.88, paws=1.14, legs=1.14, head=(1.10, 1., 1.04)))), # from the mountains: grey, round, with short ears and broad feet
    'Hare_3': (HARE, dict(tone=shade((1., .90, .74), (1., .93, .80)), warp=build(HARE, wide=.74, ruff=.78, tuck=.03, ears=1.32, muzzle=1.08, high=.055, legs=.82, paws=.92, head=(.90, 1., .95)))), # a runner from dry land: sandy, lean, long legs and ears
    'Jackalope_1': (JACK, dict(bake=True)), # as on the sheet
    'Jackalope_2': (JACK, dict(horns=.58, tone=shade((1., .90, .74), (1., .93, .80)), warp=build(JACK, wide=.74, ruff=.80, tuck=.014, ears=1.22, high=.055, legs=.84, paws=.94, head=(.91, 1., .95)))), # a young one: slender, long in the legs, small antlers
    'Jackalope_3': (JACK, dict(horns=1.20, tone=shade((.62, .57, .54), (.76, .71, .67)), warp=build(JACK, wide=1.22, ruff=1.22, back=.018, ears=.80, legs=1.16, paws=1.08))), # an old buck: stout, dark, with great antlers
    'Porcupine_1': (PORC, dict(bake=True)), # as on the sheet
    'Porcupine_2': (PORC, dict(quill=(1.75, .42, (1., 1., 1.)), tone=shade((.42, .40, .42), (.52, .50, .50)), warp=build(PORC, wide=1.30, ruff=1.26, back=.03, ears=.75, muzzle=.80, paws=1.14, legs=1.16, head=(1.18, 1., 1.08)))), # a great dark one, its long white quills raised
    'Porcupine_3': (PORC, dict(quill=(.60, 0., (.80, .55, .32)), tone=shade((1., .74, .52), (1., .80, .62)), warp=build(PORC, wide=.72, ruff=.80, ears=1.25, muzzle=1.14, high=.03, paws=.95, head=(.88, 1., .95)))), # a slim one: reddish, a longer face, short yellow quills, longer legs
    'Cerberus_1': (CERB, dict(bake=True)), # as on the sheet
    'Cerberus_2': (CERB, dict(tone=shade(.62, .70), warp=build(CERB, wide=1.16, back=.05, tail=1.5, ears=.50, legs=1.22, paws=1.12))), # a heavier one, black, its ears cropped
    'Cerberus_3': (CERB, dict(less=('Collar',), tone=shade((1., .74, .56), (1., .80, .64)), warp=build(CERB, wide=.78, tuck=.08, tail=.80, ears=1.35, high=.10, legs=.80, paws=.92))), # leaner, reddish, on longer legs, without collars
    'Kitsune_1': (KIT, dict(bake=True)), # as on the sheet
    'Kitsune_2': (KIT, dict(tone=shade((.86, .66, .56), (.92, .76, .68)), warp=build(KIT, wide=1.18, ruff=1.22, back=.018, ears=.72, muzzle=.86, legs=1.10, paws=1.06, head=(1.08, 1., 1.04), fan_=1.22))), # an old one: dark red, in thick fur, with long tails
    'Kitsune_3': (KIT, dict(tone=shade((1., .95, .84), (1., .96, .88)), warp=build(KIT, wide=.76, ruff=.76, tuck=.04, ears=1.48, muzzle=1.08, high=.065, legs=.84, paws=.93, head=(.92, 1., .96), fan_=.74))), # a young one: slender, large ears, shorter tails
}
def make(n): k, q = MAKE[n]; dog(n, k, **q)
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
