"""Cats and what has a cat's body: bl.sh AnimalsCats.py [Lion_1 …]
Their shapes were sculpted in 3D Builds after the sheets (lion.jpg, cat.png …) and are kept in Shapes/<kind>.npz; BeastShape.py puts them on bones of
their own size and lays the sheet's fur on them (BEASTS.md, "From a sculpture"; BeastBears.py is the pattern).
Places are written as on the sheet: x, u along the side view, v up, in parts of the animal's height; `Sheet` turns them into meters of the game."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *

class Sheet:
    """at((x, u, v)): meters. h: how high the animal is; u0: where the middle of its body lies on the side view."""
    def __init__(s, h, u0): s.h = h; s.u0 = u0; s.place = Place(1., (0, 0, 0))
    def __call__(s, *p): return np.array((p[0] * s.h, (p[1] - s.u0) * s.h, p[2] * s.h))
    def line(s, uv): a = np.array(uv, float); return (a[:, 0] - s.u0) * s.h, a[:, 1] * s.h
def near(kind, name, place, within=.008):
    """How surely points belong to another part of the sculpture (a mane): > 0 within so many meters of its surface."""
    V, F = part(kind, name); t = BVHTree.FromPolygons([Vector(x) for x in place(V)], [tuple(q) for q in F]); return lambda P: np.array([within - (.2 if d is None else d) for x in P for d in [t.find_nearest(Vector(x), .2)[3]]])
def legs(b, s, fore, hind, r=(.075, .05, .045)):
    """Guides for the legs. fore, hind: places of the shoulder or hip, and the outer width there. r: around upper leg, lower leg, foot, in heights."""
    for e, (hip, wide) in (('Fr', fore), ('Br', hind)):
        k, f = b.p(e + '.knee'), b.p(e + '.foot'); b.cone(e + '.hip', s(*hip), wide * s.h, k, r[0] * s.h, .05, mir=True); b.cone(e + '.knee', k, r[0] * .95 * s.h, f + (0, 0, .05), r[1] * s.h, .05, mir=True); b.cone(e + '.foot', f + (0, -.03, -.005), r[2] * s.h, f + (0, .10 * s.h, -.015), r[2] * .8 * s.h, .04, mir=True)
def tails(b, radii, i=0):
    J = [f't{i}.{k}' for k in range(5) if f't{i}.{k}' in b.id]
    for k in range(len(J) - 1): b.cone(J[k], b.p(J[k]), radii[k], b.p(J[k + 1]), radii[k + 1], .02)
    b.ball(J[-1], b.p(J[-1]), radii[-1])
class Mouth:
    """The mouth of the head i. line: (u, v) from its corner to beyond the nose; low: the lowest place that the jaw moves; fade: how far behind the corner."""
    def __init__(s, b, sheet, line, low, i=0, fade=.06, open=26):
        s.b, s.i = b, i; s.y, s.z = sheet.line(line); s.corner = s.y[0]; s.h = sheet.h; s.u0 = sheet.u0; lo = low * sheet.h; f = fade * sheet.h; s.at = lambda y: np.interp(y, s.y, s.z)
        def share(P): y, z = P[:, 1], P[:, 2]; k = np.where(y > s.corner, 1. * (z < s.at(y)), smooth(s.at(np.full(len(y), s.corner)) + (s.corner - y) * .35 - z, -.012, .035)); return smooth(y, s.corner - f, s.corner + .004) * k * (z > lo)
        s.jaw = (b.p(f'jaw{i}'), share, open)
    def weights(s):
        """The jaw's share of the weights, taken from the head and the neck."""
        b = s.b; H, J, N = b.id[f'head{s.i}'], b.id[f'jaw{s.i}'], b.id[f'n{s.i}.{b.necks - 1}']; j = b.jaws[s.i] if len(b.jaws) > 1 else b.jaw; W = b.W.copy(); t = W[:, H] + W[:, N] * j; W[:, J] = t * j; W[:, N] *= 1 - j; W[:, H] *= 1 - j; b.W = W / W.sum(1, keepdims=True)
    def inside(s, color=(.28, .08, .075)):
        """The two inner sides of the slit: a surface of their own, red, darker towards the throat."""
        b = s.b; A = b.V[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); m = (np.abs(A[..., 2] - s.at(A[..., 1])).max(1) < .0045) & (A[..., 1].min(1) > s.corner - .012) & (np.abs(fn[:, 2]) > .5); i, k = np.unique(b.F[m], return_inverse=True)
        b.bit(b.V[i], k.reshape(-1, 3), 'Skin', color=np.array(color) * (.35 + .65 * smooth(b.V[i][:, 1], s.corner, s.corner + .06 * s.h))[:, None], weights=b.W[i], ao=False); b.F, b.fmat = b.F[~m], b.fmat[~m]; b.find()
    def teeth(s, fang, up, down, r=.0048, color=(.93, .88, .76)):
        """fang: (u of the upper one, x, how long, how thick), in heights, the lower one stands before it; up, down: (u, x) of the others."""
        b = s.b; h = s.h; Y = lambda u: (u - s.u0) * h; T = lambda u, x, d, long, k: ((x * h, Y(u), s.at(Y(u)) - d * .006), (x * h * .96, Y(u) + .001, s.at(Y(u)) + d * long * h), k * h); u, x, long, k = fang
        fangs(b, f'head{s.i}', [T(u, x, -1, long, k)] + [T(q, w, -1, long * .42, r) for q, w in up], color, sides=5, bend=.12); fangs(b, f'jaw{s.i}', [T(u + k * 1.6, x * .92, 1, long * .8, k * .9)] + [T(q, w, 1, long * .36, r) for q, w in down], color, sides=5, bend=.12)
    def tongue(s, u, wide, thick): Y = lambda q: (q - s.u0) * s.h; z = lambda q: s.at(Y(q)); tongue(s.b, f'jaw{s.i}', (0, Y(u[0]), z(u[0]) - .004), (0, Y(u[1]), z(u[1]) + .003), (0, Y(u[2]), z(u[2]) + .001), wide, thick)
    def lips(s, C, P, h, color=(.030, .020, .017), thin=.0026, soft=.0026): d = np.abs(P[:, 2] - s.at(P[:, 1])); k = (P[:, 1] > s.corner - .006) * (h > .5) * (1 - smooth(d, thin, thin + soft)); return C * (1 - k)[:, None] + np.array(color) * k[:, None]
def exact(fit, h, middle, marks):
    """Where the sculpture was made to the measures of the sheet, a view is laid on by these and not by the outlines: a sheet with wings, or with something
    the model lacks. middle: which place across the view is the middle of the animal (for a side view: Sheet.u0)."""
    n = fit.name; P = np.array([m[1] for m in marks or []], float)
    if n != 'top' and isinstance(middle, tuple): middle, high = middle; h = h * high # a view whose highest place is not that of the side view: (middle, how high it is, in heights of the side view)
    fit.k = fit.v.unit / h; fit.y0 = fit.v.h - 1 - fit.top * fit.k
    if n == 'top': middle, long, u0 = middle; fit.k /= long; fit.y0 = ((long - u0) * h - fit.top) * fit.k # from above: (middle, how long the side view is, Sheet.u0)
    fit.x0 = middle * fit.v.unit + fit.lo * fit.k; fit.marked = False; fit.aff = None
    if marks: # as in BeastRef.Fit
        y, x = fit.place(P); g = np.array([[m[0][0] * fit.v.unit, fit.v.h - 1 - m[0][1] * fit.v.unit] for m in marks]); A = np.stack([x, y, np.ones(len(x))], 1); fit.aff = np.linalg.lstsq(A, g, rcond=None)[0]; fit.marked = True; print(f'## {n}: the head is fitted to {np.abs(A @ fit.aff - g).max() / fit.v.unit:.3f} heights')
class Coat(Fur):
    """The sheet's fur with parts that have other colors of the game: faces of the material 'x@mane', 'x@light' … (b.region) get their hair as pale as
    the coat's, and run into it at the border. light: how much brighter a view is taken, where nobody can measure it (another color lies there): above=1. …"""
    outer = True; PARTS = Fur.PARTS + ('head-ear', 'head-pit', 'own', 'ownhair', 'mane', 'elbow') + tuple(q + '-light' for q in Fur.PARTS)
    def __init__(s, b, kind, marks, name, light=None, power=5., at=None, elbow=None, wide=1., ears=None, run=None, apart=(), pits=(), sheet=None, middle=(), away=None, **k):
        s.zone = np.array([m[2:] if m.startswith('x@') else 'coat' for m in b.fmat]); super().__init__(b, kind, marks, name, wide=wide, **k); s.part = s.part.astype(object); s.own = {}; s.run = {'light': ((.10, .02), (-.30, .016)), **(run or {})} # run: how each color runs into the next (see meet) s.power = s.crisp = power
        if sheet is not None: # laid on by measure
            for view, m in {'right': sheet.u0, **dict(middle)}.items(): exact(s.fits[view], sheet.h, m, marks.get(view))
        if away is not None: r = s.fits['right']; r.look = lambda P, N=None, near=None, was=r.look: (lambda Q, w: was(P, N, near) * (1 - w)[:, None] + was(Q, N, near) * w[:, None])(*away(P)) # what the sheet hides there (behind a wing) is taken from another place
        c = b.V[b.F].mean(1); far = c[:, 1] < (elbow or -9); s.part[(s.zone == 'mane') & (s.part != 'tail')] = 'mane'; s.part[(s.part == 'mane') & far] = 'elbow' # each in a place of its own, or what lies behind each other would share one
        if ears is not None: s.part[ears(b.V)[b.F].mean(1) > 0] = 'head-ear' # what stands before the skull has a place of its own
        for q in apart: s.part[s.zone == q] = q # zones that lie before others get places of their own
        for e, r in pits: s.part[(np.linalg.norm(b.V[b.F].mean(1) * (np.where(b.V[b.F].mean(1)[:, :1] >= 0, 1, -1) * (1, 0, 0) + (0, 1, 1)) - e, axis=1) < r) & np.char.startswith(s.part.astype(str), 'head')] = 'head-pit' # a socket lies under the brow
        m = (s.zone == 'light') & (s.part != 'head-pit'); s.part[m] = [f'{q}-light' for q in s.part[m]]; s.even_ways(); s.light = light or {}; s.power = s.crisp = power; s.pick = {'mane': 96, **(at or {})}
    def look(s, P, N, h, leg): s.power = s.crisp + (2.2 - s.crisp) * h; return super().look(P, N, h, leg) # on the head the views run softly into each other
    def even_ways(s, times=3):
        """A single face that looks another way than all beside it goes with them: alone it would be a speck."""
        F = s.b.F; E = np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), 1); f = np.tile(np.arange(len(F)), 3); o = np.lexsort((E[:, 1], E[:, 0])); E, f = E[o], f[o]; k = (E[1:] == E[:-1]).all(1); a, b = f[:-1][k], f[1:][k]; ways = list(s.WAYS)
        for _ in range(times):
            w = np.array([ways.index(q) for q in s.way]); T = np.zeros((len(F), len(ways)), int); same = s.part[a] == s.part[b]; np.add.at(T, (a[same], w[b[same]]), 1); np.add.at(T, (b[same], w[a[same]]), 1); own = T[np.arange(len(F)), w]; best = T.argmax(1); m = (own == 0) & (T.max(1) > 0) | (own == 1) & (T.max(1) > 1); s.way[m] = np.array(ways)[best[m]]
    def same(s):
        super().same(); [setattr(s, q, v) for q, v in s.light.items()]
        if hasattr(s, 'face_is'): return
        b = s.b; mir = np.where(b.V[:, :1] >= 0, 1, -1) * (1, 0, 0) + (0, 1, 1); n = b.soft(4) * mir; P = b.V * mir; m = (n[:, 0] > .4) & (n[:, 1] > .4) & (s.near > .7); s.face_is = 1.; F = s.fits # the face is lit from the front: as bright as the side view has it, or the two do not meet
        if m.sum() > 20: s.face_is = float(np.clip(np.median(F['right'].look(P, None, s.near)[m].mean(1)) / np.median(F['front'].look(P, None, s.near)[m].mean(1)) / s.front, .4, 2.)); was = F['front'].look; F['front'].look = lambda P, N=None, near=None: was(P, N, near) * (1 + (s.face_is - 1) * (0 if near is None else near[:, None])); print(f'## the face from the front x {s.face_is:.2f}')
    def lay(s, bake=False, after=None, meets=True, **k):
        b = s.b; kinds = [z for z in sorted(set(s.zone)) if z != 'coat']
        def go(C, P, N, h):
            low = (s.way[s.tri] == 'under') & np.char.startswith(s.part[s.tri].astype(str), 'trunk') # no view shows the belly: the hair of the flank would lie there as long streaks
            z = s.zone[s.tri]
            for q in set(z[low]): m = low & (z == q); C = np.where(m[:, None], np.median(C[z == q], 0) * .50 + C * .35, C) # each part in its own color
            ref = R.coat_color(C[(z == 'coat') & (h < .1)], 86); print('## the coat of the sheet:', hexa(ref / .8), end='')
            for q in kinds:
                m = z == q
                if m.any(): r = R.coat_color(C[m], s.pick.get(q, 84)); C = C * np.where(m[:, None], ref / r, 1.); print(f', {q}:', hexa(r / .8), end=''); s.own[q] = [float(min(1., x / .8)) for x in r]
                if m.any() and meets and not q.startswith('own'): C = C * meet(b, s.zone == q, P, m, *s.run.get(q, ()))
            print(); return after(C, P, N, h) if after else C
        V = super().lay(bake=bake, after=go, **{'chroma': .55, 'high': .74, **k}) # the picture's brown and the game's together would be orange
        f = os.path.join(ASSETS, 'Materials', s.name, 'atlas.json'); kept = json.load(open(f))
        if bake: kept['zones'] = s.own; json.dump(kept, open(f, 'w'))
        for q in kinds:
            m = s.zone == q; b.fmat[m] = f'{s.name}@{q}'
            if q.startswith('own'): # the game has no color for it: the sheet's own, on the points
                b.fmat[m] = s.name; i, k = np.unique(b.F[m], return_inverse=True); n = len(b.V); b.F[m] = k.reshape(-1, 3) + n; b.V, b.N, b.W, b.color, b.reg, b.bend = [np.concatenate([x, x[i]]) for x in (b.V, b.N, b.W, b.color, b.reg, b.bend)]; b.color[n:] = kept['zones'][q]
        b.find(); return V
def sockets(C, P, e, r, rim=(.022, .017, .014), fur=None):
    """The eye that the sheet has there is painted over: a dark rim around the eyeball at e, then fur."""
    d = np.linalg.norm(P - e, axis=1) / r; m = (d > 1.7) & (d < 2.4); skin = np.median(C[m], 0) if fur is None and m.any() else np.array(fur if fur is not None else (.2, .15, .1)); k = (1 - smooth(d, 1.45, 2.0))[:, None]; C = C * (1 - k) + skin * k; k = (1 - smooth(d, 1.10, 1.26))[:, None]; return C * (1 - k) + np.array(rim) * k
def plain(C, k): return C * (1 - k)[:, None] + np.median(C[(k > .02) & (k < .4)], 0) * k[:, None] if ((k > .02) & (k < .4)).any() else C # the colors around a place, laid over it
def white(b, kind, marks, where=None, least=.18, dull=.42, light=None, power=5., sure=None):
    """How surely the sheet is white at the points of the skin (> 0): there the game's light color belongs. least: how bright; dull: how little color.
    where(points): how far it may be so, > 0."""
    f = Coat(b, kind, marks, '-', light=light, power=power); f.same(); mir = np.where(b.V[:, :1] >= 0, 1, -1) * (1, 0, 0) + (0, 1, 1); lg = b.W[:, [b.id[q] for q in leg_bones(b)]].sum(1) > .5; C = f.look(b.V * mir, b.soft(2) * mir, f.near, 1. * lg)
    E = np.concatenate([b.F[:, [0, 1]], b.F[:, [1, 2]], b.F[:, [2, 0]]]); C = b.blur(C, E, 2); hi, lo = C.max(1), C.min(1); w = np.minimum((hi - least) * 1.5, dull - (hi - lo) / np.maximum(hi, 1e-4)); w = w if where is None else np.minimum(w, where(b.V)); w = w if sure is None else np.where(sure(b.V) <= -1, -1, w); return w if sure is None else np.maximum(w, sure(b.V)) # sure: there it is so whatever the sheet says
def blob(P, at, r): return 1 - np.linalg.norm((np.stack([np.abs(P[:, 0]), P[:, 1], P[:, 2]], 1) - at) / np.asarray(r, float), axis=1) # > 0 inside an egg, on both sides
def belly(b, top, down=.6): lg = b.W[:, [b.id[q] for q in leg_bones(b)]].sum(1); return np.minimum.reduce([-b.soft(6)[:, 2] - down, (top - b.V[:, 2]) * 6, .45 - lg, .5 - b.W[:, [i for q, i in b.id.items() if q[0] in 'nhjtw']].sum(1)])
def meet(b, m, P, inside, cut=(.25, .022), more=(.20, .035)):
    """Where two colors of the game meet on the skin (m: the faces of the second): how much brighter the picture must be there, so that they run into
    each other: the first grows darker towards the border, the second lighter. inside: how much each of the points P belongs to the second. (how much, how far)."""
    A, B = np.zeros(len(b.V), bool), np.zeros(len(b.V), bool); A[b.F[~m]] = True; B[b.F[m]] = True; E = b.V[A & B]; kd = KDTree(len(E)); [kd.insert(Vector(x * (np.sign(x[0]) or 1, 1, 1)), i) for i, x in enumerate(E)]; kd.balance(); d = np.array([kd.find(Vector(x))[2] for x in P]); return np.where(np.asarray(inside)[:, None] > .5, 1 + np.array(more[0], float) * np.exp(-(d / more[1]) ** 2)[:, None], 1 - np.array(cut[0], float) * np.exp(-(d / cut[1]) ** 2)[:, None])
def soles(C, P, N, color=(.055, .042, .038), below=.035): k = (P[:, 2] < below) * smooth(-N[:, 2], .55, .85); return C * (1 - k)[:, None] + np.array(color) * k[:, None]
def wrap(b, n, k=6., end=None):
    """Texture places for the bits from number n on that are stretched as little as can be, whichever way their sides look: of some slants the one that suits their triangles best."""
    for q in b.bits[n:end]:
        V = q['V']; T = V[np.asarray(q['F']).reshape(-1, 3)]; c = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); area = np.linalg.norm(c, axis=1); N = c / np.maximum(area, 1e-12)[:, None]
        bad = lambda d: (area * smooth(np.abs(N @ unit(np.array((-d[0], -d[1], 1.)))), .0, .35)).sum() - area.sum() # how much of it does not look along the slant
        a, e = max([(x, y) for x in (-1.2, -.8, -.4, .4, .8, 1.2) for y in (-1.2, -.6, 0., .6, 1.2)], key=bad); q['UV'] = np.stack([V[:, 0] + a * V[:, 2], V[:, 1] + e * V[:, 2]], 1) * k
def leg_of(b): return lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot'
def claw_color(P): return np.array((.17, .13, .10)) * (1.3 - .6 * smooth(np.abs(P[:, 2]), .0, .04))[:, None]
left = lambda p: np.asarray(p) * (-1, 1, 1)
def about(P, c, r, to, k):
    """Everything around c, within r, k times as large (a number or one for each direction); it fades out until to."""
    c = np.array(c, float); d = np.linalg.norm(P - c, axis=1); w = (1 - smooth(d, r, to))[:, None]; return P + (P - c) * (np.array(k, float) - 1) * w
bell = lambda x, at, wide: np.exp(-((x - at) / wide) ** 2)
def both(P, f): return np.where(P[:, :1] >= 0, f(P), f(P * (-1, 1, 1)) * (-1, 1, 1)) # f: for the right half
hexa = lambda c: '#' + ''.join('%02x' % int(min(1, x) * 255) for x in R.srgb(c))

def feline(kind, name, K, warp=None, tris=10500, bake=False, out=None, shade={}):
    """A cat from what K says of it (see LYNX): its place and bones, its mouth, eyes, teeth, claws, where the sheet's head lies on the model, and which of its fur is white."""
    s = K['sheet']; b = Beast(K.get('head', 'cat'), K['tail'], row=K['row']); m = Mouth(b, s, K['lip'], K['low'], fade=K.get('fade', .05), open=K.get('open', 25))
    hang(b, kind, s.place, tris, [(s(*c), r * s.h, w) for c, r, w in K['keep']] + [(left(s(*c)), r * s.h, w) for c, r, w in K['keep'] if c[0]], guide=lambda b: K['guide'](b, s), jaw=m.jaw); m.weights()
    marks = {view: [(uv, s(*p)) for uv, p in L] for view, L in K['marks'].items()}
    if 'white' in K: b.region(white(b, kind, marks, lambda P: K['white'](P, s), light=K.get('light'), least=K.get('least', .18), dull=K.get('dull', .42), sure=lambda P: K['sure'](P, s)), 'x@light')
    if 'belly' in K: b.region(belly(b, K['belly'] * s.h, .45), 'x@light')
    m.inside(); at, r, look, pupil, slit, rim, rings = K['eye']; e = s(*at); r *= s.h; b.eye('head0', e, r, look, pupil, slit, rim=rim, rings=rings, sides=14)
    add(b, kind, 'nose', s.place, 'SkinRough', 'head0', K['nose']); add(b, kind, 'claws', s.place, 'Horn', leg_of(b), K.get('claws', claw_color)); K.get('more', lambda b, s, m: None)(b, s, m)
    m.teeth(*K['teeth']); m.tongue(*K['tongue']); f = Coat(b, kind, marks, 'Beasts_' + name.split('_')[0], power=K.get('power', 4.), at=K.get('at'), light=K.get('light'), ears=lambda P: K['ears'](P, s), pits=[(e, r * 1.22)])
    f.allow = lambda view, P: smooth(-P[:, 1], .0, .2) if view == 'back' else np.maximum(smooth(P[:, 1], .0, .15), 1. * (P[:, 2] < .28 * s.h)) * K.get('front', lambda P, s: 1.)(P, s); lip, sole = K.get('lips', {}), K.get('soles', {})
    f.lay(bake=bake, after=lambda C, P, N, h: soles(m.lips(K.get('after', lambda C, P, N, h, s: C)(sockets(C, P, e, r, **K.get('socket', {})), P, N, h, s), P, h, **lip), P, N, **sole)); shades(b, f, shade)
    if warp: bend(b, lambda P: warp(P, s))
    b.write(out or 'Beasts/' + name)
def soft_body(b, s, neck, u0, u1, z, r):
    """Guides of the trunk and the neck: two eggs from u0 to u1, and the neck to its head."""
    for u in (u0 + (u1 - u0) * .28, u0 + (u1 - u0) * .75): b.ball('body', s(0, u, z), (r[0] * s.h, (u1 - u0) * .32 * s.h, r[1] * s.h), .1)
    (a, ra), (c, rc), (d, rd), (e, re) = neck; b.cone('n0.0', s(*a), ra * s.h, s(*c), rc * s.h, .08); b.cone('n0.1', s(*c), rc * s.h, s(*d), rd * s.h, .08); b.ball('head0', s(*e), re * s.h, .04)

# ---------------------------------------------------------------- the lion
LION = Sheet(1.22, .71); LION_ROW = dict(leg=.6865, body=.17, chest=.22, length=.84, neck=.332, rise=.145, skull=.18, limb=.062, tail=.80, drop=-1.93)
LION_LIP = [(1.440, .617), (1.465, .616), (1.495, .619), (1.522, .625), (1.60, .634)]
def lion(name, warp=None, tris=11800, bake=False, out=None, shade={}):
    s = LION; b = Beast('lion', 'tuft', row=LION_ROW); m = Mouth(b, s, LION_LIP, .54); hair = near('lion', 'mane', s.place)
    def guide(b):
        b.ball('body', s(0, .50, .60), (.15, .32, .20), .1); b.ball('body', s(0, .98, .56), (.17, .24, .24), .1); b.ball('body', s(0, 1.14, .46), (.20, .14, .17), .1); tails(b, (.045, .036, .032, .028, .045))
        b.cone('n0.0', s(0, 1.10, .72), .24, s(0, 1.20, .72), .25, .1); b.cone('n0.1', s(0, 1.22, .70), .26, s(0, 1.29, .72), .24, .1); b.ball('n0.1', s(0, 1.27, .56), (.17, .11, .16), .05); b.ball('head0', s(0, 1.37, .80), (.16, .10, .20), .05); b.cone('head0', s(0, 1.42, .75), .115, s(0, 1.52, .66), .06, .05)
        legs(b, s, ((.10, 1.05, .58), .085), ((.095, .41, .60), .11))
    feet = [(s(x, 1.10, .035), .17, .72) for x in (.112, -.112)] + [(s(x, .38, .035), .16, .62) for x in (.106, -.106)]
    hang(b, 'lion', s.place, tris, [(s(0, 1.47, .72), .22, .95), (s(.150, 1.35, .866), .10, .85), (s(-.150, 1.35, .866), .10, .85), (s(0, 1.20, .68), .46, .45), *feet], guide=guide, jaw=m.jaw); m.weights(); b.region(hair(b.V), 'x@mane'); b.region(np.maximum(blob(b.V, s(0, 1.512, .600), (.062, .054, .040)), blob(b.V, s(.020, 1.548, .645), (.036, .036, .026))), 'x@light'); m.inside()
    e = s(.0650, 1.4575, .783); b.eye('head0', e, .0195, (.42, 1, .02), .42, 1., rim=.30, rings=(0, .40, .48, .70, .80, 1.0, 1.7)); add(b, 'lion', 'nose', s.place, 'SkinRough', 'head0', (.10, .055, .048)); add(b, 'lion', 'claws', s.place, 'Horn', leg_of(b), claw_color)
    m.teeth((1.505, .028, .040, .0075), [(1.488, .034), (1.476, .038), (1.505, .009), (1.504, .018)], [(1.483, .032), (1.472, .036), (1.508, .007)]); m.tongue((1.45, 1.48, 1.51), .026, .008)
    EYE, NOSE_TIP, EAR, CORNER, CHIN, HOLE = s(.066, 1.470, .783), s(0, 1.562, .690), s(.150, 1.350, .866), s(.06, 1.445, .617), s(0, 1.505, .572), s(.030, 1.555, .684)
    marks = dict(right=list(zip([(1.462, .783), (1.562, .690), (1.345, .866), (1.445, .617), (1.505, .572)], [EYE, NOSE_TIP, EAR, CORNER, CHIN])),
                 front=list(zip([(.182, .779), (.313, .779), (.2475, .688), (.095, .868), (.400, .868), (.2165, .686), (.2785, .686), (.2475, .560), (.2475, .617)], [EYE, left(EYE), NOSE_TIP, EAR, left(EAR), HOLE, left(HOLE), CHIN, s(0, 1.545, .627)])))
    f = Coat(b, 'lion', marks, 'Beasts_Lion', light=dict(above=1.), elbow=s(0, 1.0, 0)[1]); f.allow = lambda name, P: smooth(-P[:, 1], .1, .3) if name == 'back' else np.maximum(smooth(P[:, 1], .1, .25), P[:, 2] < .30 * s.h); f.lay(bake=bake, after=lambda C, P, N, h: soles(m.lips(C, P, h), P, N)); shades(b, f, shade)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)

def lion_mane(P, k):
    """The mane k times as thick, measured from the middle of the neck; face, legs and trunk stay."""
    s = LION; u, v = P[:, 1] / s.h + s.u0, P[:, 2] / s.h; w = smooth(u, .92, 1.08) * (1 - smooth(u, 1.33, 1.42)) * np.maximum(smooth(v, .36, .55), smooth(u, 1.10, 1.17) * smooth(v, .20, .30)); axis = np.interp(u, (.9, 1.1, 1.35), (.60, .64, .74)) * s.h; g = (1 + (k - 1) * w); Q = P.copy(); Q[:, 0] *= g; Q[:, 2] = axis + (P[:, 2] - axis) * g; return Q
def lion_young(P):
    """A young male: a short mane, a leaner body, longer legs for his size."""
    P = lion_mane(P, .77); P[:, 0] *= 1 - .07 * smooth(P[:, 2], .30, .50) * (1 - smooth(P[:, 1], .30, .50)); P[:, 2] += .020 * bell(P[:, 1], -.02, .24) * (1 - smooth(P[:, 2], .60, .85)) * smooth(P[:, 2], .36, .44); return P
def lion_old(P):
    """An old one: a heavy mane, a deep chest and belly, a broad face and large paws."""
    P = lion_mane(P, 1.10); P[:, 0] *= 1 + .11 * smooth(P[:, 2], .35, .55) * (1 - smooth(P[:, 1], .35, .5)); P[:, 2] -= .022 * bell(P[:, 1], .05, .28) * (1 - smooth(P[:, 2], .55, .80)) * smooth(P[:, 2], .30, .42); s = LION
    P = about(P, s(0, 1.50, .66), .09, .17, (1.10, 1.02, 1.03)); return both(both(P, lambda Q: about(Q, s(.112, 1.11, .03), .10, .19, (1.08, 1.08, 1.))), lambda Q: about(Q, s(.106, .39, .03), .10, .19, (1.08, 1.08, 1.)))

# ---------------------------------------------------------------- the cat (and tigers, leopards and the like: striped, with a white breast and paws)
CAT = Sheet(1.10, .649); CAT_ROW = dict(leg=.5865, body=.17, chest=.20, length=.633, neck=.20, rise=.583, skull=.145, limb=.050, tail=1.054, drop=-2.19)
CAT_LIP = [(1.238, .707), (1.252, .706), (1.268, .708), (1.286, .713), (1.34, .727)]
def cat(name, warp=None, tris=10500, bake=False, out=None, shade={}):
    s = CAT; b = Beast('cat', 'thin', row=CAT_ROW); m = Mouth(b, s, CAT_LIP, .655, fade=.045, open=24)
    def guide(b):
        b.ball('body', s(0, .45, .56), (.18, .26, .21), .1); b.ball('body', s(0, .80, .55), (.18, .26, .21), .1); b.ball('body', s(0, .97, .53), (.12, .10, .18), .1); tails(b, (.06, .06, .055, .055, .045))
        b.cone('n0.0', s(0, .95, .67), .13, s(0, 1.02, .73), .13, .08); b.cone('n0.1', s(0, 1.03, .73), .13, s(0, 1.08, .77), .13, .08); b.ball('head0', s(0, 1.15, .79), (.16, .13, .15), .04); b.cone('head0', s(0, 1.20, .76), .10, s(0, 1.27, .72), .05, .04); b.cone('head0', s(.11, 1.10, .86), .06, s(.145, 1.14, .98), .02, .02, mir=True)
        legs(b, s, ((.10, .92, .56), .085), ((.10, .37, .54), .11), r=(.07, .045, .04))
    feet = [(s(x, .97, .03), .13, .72) for x in (.082, -.082)] + [(s(x, .355, .03), .13, .66) for x in (.092, -.092)]; ears = [(s(x, 1.13, .92), .10, .88) for x in (.13, -.13)]
    hang(b, 'cat', s.place, tris, [(s(0, 1.22, .76), .17, .95), (s(0, 1.08, .56), .20, .62), *[(s(x, .33, .18), .11, .5) for x in (.095, -.095)], *ears, *feet], guide=guide, jaw=m.jaw); m.weights()
    EYE, NOSE_TIP, EAR, CORNER, CHIN, HOLE, IN = s(.067, 1.222, .800), s(0, 1.297, .742), s(.144, 1.142, .985), s(.042, 1.224, .698), s(0, 1.255, .672), s(.014, 1.290, .737), s(.062, 1.165, .905)
    marks = dict(right=list(zip([(1.222, .802)] * 3 + [(1.297, .742), (1.152, .990), (1.224, .698), (1.25, .672)], [s(.067, 1.238, .800)] * 3 + [NOSE_TIP, EAR, CORNER, CHIN])),
                 front=list(zip([(.1310, .792), (.2645, .792), (.1975, .722), (.1975, .642), (.1975, .684), (.178, .722), (.217, .722)], [EYE, left(EYE), NOSE_TIP, CHIN, s(0, 1.284, .711), s(.019, 1.285, .742), s(-.019, 1.285, .742)])))
    legal = lambda P: np.maximum.reduce([(.235 - P[:, 2] / s.h) * 4, (P[:, 1] / s.h + s.u0 - .92) * 4 - np.maximum(P[:, 2] / s.h - .80, 0) * 20, (.39 - P[:, 2] / s.h) * 4]) # paws, breast and chin, belly
    paws = lambda P: np.where(P[:, 1] > 0, .050, .150) - P[:, 2] / s.h
    lit = dict(above=1.25, back=.85); b.region(white(b, 'cat', marks, legal, light=lit, sure=lambda P: np.maximum.reduce([paws(P), blob(P, s(0, 1.115, .55), (.10, .10, .15)) * .3, blob(P, s(0, 1.150, .645), (.105, .09, .055)) * .3, blob(P, s(.020, 1.262, .700), (.045, .05, .034)) * .3])), 'x@light'); m.inside(); r = .0405; e = s(.0645, 1.1945, .800); b.eye('head0', e, r, (.24, 1, .02), .42, .85, rim=.12, rings=(0, .22, .34, .39, .44, .50, .64, .84, .94, 1.7), sides=16)
    add(b, 'cat', 'nose', s.place, 'SkinRough', 'head0', (.50, .22, .17)); add(b, 'cat', 'claws', s.place, 'Horn', leg_of(b), (.42, .36, .30))
    m.teeth((1.268, .017, .026, .0040), [(1.255, .020), (1.245, .024), (1.272, .005), (1.271, .010)], [(1.252, .019), (1.242, .022), (1.274, .004)], r=.0026); m.tongue((1.225, 1.245, 1.265), .016, .005)
    f = Coat(b, 'cat', marks, 'Beasts_Cat', power=4., at={'light': 70}, light=lit, ears=lambda P: np.maximum(blob(P, s(.130, 1.115, .915), (.095, .085, .085)), blob(P, s(.146, 1.142, .97), (.06, .06, .06))) * (np.abs(P[:, 0]) > .058 * s.h + np.maximum(.915 * s.h - P[:, 2], 0) * .6)); f.allow = lambda name, P: smooth(-P[:, 1], .0, .2) if name == 'back' else np.maximum(smooth(P[:, 1], .0, .15), 1. * (P[:, 2] < .28 * s.h)) * (1 - smooth(P[:, 2] / s.h, .83, .895) * (np.abs(P[:, 0]) < .10 * s.h))
    def after(C, P, N, h):
        k = np.clip(blob(P, s(.140, 1.140, .932), (.045, .05, .062)) * 3, 0, 1) * smooth(N[:, 1] + N[:, 0] * .5, .1, .5); C = C * (1 - k * .75)[:, None] + np.array((.36, .20, .165)) * (k * .75)[:, None] # inside the ears
        return soles(m.lips(sockets(C, P, e, r), P, h, color=(.20, .11, .095), thin=.0010, soft=.0022), P, N, color=(.42, .20, .17), below=.022)
    f.lay(bake=bake, after=after); shades(b, f, shade)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)

def cat_sleek(P):
    """Slender: thin legs and tail, a tucked belly, a longer neck, a narrow face with large ears."""
    s = CAT; h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; body = smooth(v, .22, .42) * (1 - smooth(u, .98, 1.08)) * smooth(u, .20, .27); P[:, 0] *= 1 - .16 * body; P[:, 2] += .040 * h * bell(u, .55, .20) * (1 - smooth(v, .40, .62)) * smooth(v, .30, .35)
    up = smooth(u, .95, 1.10) * smooth(v, .55, .70); P[:, 2] += .022 * h * up; P[:, 1] += .012 * h * up
    t = np.interp(v, (.10, .22, .32, .42, .52, .61, .665), (.045, .100, .132, .150, .172, .225, .31)); w = 1 - smooth(u, .20, .25); P[:, 0] *= 1 - .30 * w; P[:, 1] = P[:, 1] * (1 - .30 * w) + ((t - s.u0) * h) * .30 * w # the tail
    def f(Q):
        Q = about(Q, s(.128, 1.12, .93), .07, .13, (1.10, 1.08, 1.16))
        for x, y in ((.082, .93), (.092, .31)): k = smooth(Q[:, 2] / h, .0, .06) * (1 - smooth(Q[:, 2] / h, .28, .42)) * bell(Q[:, 1] / h + s.u0, y, .10); Q[:, 0] += (x * h - Q[:, 0]) * .14 * k; Q[:, 1] += (s(0, y, 0)[1] - Q[:, 1]) * .14 * k
        return Q
    return about(both(P, f), s(0, 1.19, .80), .14, .22, (.93, 1.0, .98))
def cat_great(P):
    """Built as the great cats are: small round ears, a heavy muzzle and neck, strong legs with broad paws, a long flat back."""
    s = CAT; h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; P[:, 0] *= 1 + .10 * bell(u, .98, .10) * smooth(v, .40, .55); P[:, 2] -= .018 * h * bell(u, .52, .16) * smooth(v, .55, .72)
    def f(Q):
        z = Q[:, 2] / h; w = smooth(Q[:, 0] / h, .055, .085) * smooth(Q[:, 1] / h + s.u0, 1.0, 1.05); Q[:, 2] -= h * w * np.maximum(z - .875, 0) * .60; Q[:, 0] -= h * w * np.maximum(z - .875, 0) * .15
        for c in ((.082, .97, .03), (.092, .355, .03)): Q = about(Q, s(*c), .10, .20, (1.14, 1.10, 1.06))
        for x, y in ((.084, .92), (.095, .31)): k = smooth(Q[:, 2] / h, .06, .14) * (1 - smooth(Q[:, 2] / h, .28, .45)) * bell(Q[:, 1] / h + s.u0, y, .12); Q[:, 0] += (Q[:, 0] - x * h) * .16 * k; Q[:, 1] += (Q[:, 1] - s(0, y, 0)[1]) * .12 * k
        return about(Q, s(.067, 1.205, .800), .045, .075, (.80, 1., .80)) # smaller eyes
    P = both(P, f); return about(P, s(0, 1.25, .715), .075, .15, (1.20, 1.14, 1.12))

# ---------------------------------------------------------------- the lynx
def lynx_guide(b, s):
    soft_body(b, s, (((0, .92, .68), .13), ((0, 1.02, .71), .125), ((0, 1.09, .74), .115), ((0, 1.21, .75), .125)), .20, .96, .57, (.16, .19)); b.ball('body', s(0, .97, .53), (.11, .10, .18), .1); b.cone('head0', s(0, 1.25, .73), .10, s(0, 1.33, .67), .045, .04); b.cone('head0', s(.11, 1.17, .84), .05, s(.15, 1.17, .99), .012, .02, mir=True)
    tails(b, (.065, .06)); legs(b, s, ((.10, .89, .58), .09), ((.10, .29, .56), .11), r=(.075, .055, .05))
def ears_of(at, r, out): return lambda P, s: np.where((np.abs(P[:, 0]) > out * s.h) | (P[:, 2] > (at[2] + .02) * s.h), blob(P, s(*at), np.array(r) * s.h), -1.)
LYNX = dict(sheet=Sheet(1.15, .571), tail='stub', row=dict(leg=.631, body=.17, chest=.21, length=.774, neck=.2836, rise=.217, skull=.18, limb=.055, tail=.32, drop=-1.52),
    lip=[(1.250, .656), (1.280, .649), (1.310, .648), (1.332, .653), (1.40, .664)], low=.59, guide=lynx_guide,
    keep=[((0, 1.28, .71), .14, .95), ((.125, 1.185, .90), .10, .85), ((.099, .95, .03), .11, .7), ((.099, .235, .03), .11, .64), ((0, 1.0, .55), .16, .5), ((.10, 1.16, .62), .08, .6)],
    marks=dict(right=[((1.279, .763), (.060, 1.290, .762))] * 2 + [((1.352, .688), (0, 1.352, .688)), ((1.195, .945), (.133, 1.192, .938)), ((1.250, .655), (.05, 1.252, .655)), ((1.275, .609), (0, 1.275, .609))],
               front=[((.130, .762), (.060, 1.290, .762)), ((.249, .762), (-.060, 1.290, .762)), ((.1895, .682), (0, 1.350, .682)), ((.063, .943), (.133, 1.192, .938)), ((.318, .943), (-.133, 1.192, .938)), ((.1895, .601), (0, 1.29, .609)), ((.1895, .648), (0, 1.33, .652))]),
    white=lambda P, s: np.maximum(np.minimum((P[:, 1] / s.h + s.u0 - .90) * 4, (.715 - P[:, 2] / s.h) * 8), (.46 - P[:, 2] / s.h) * 4), least=.22, dull=.34, at={'light': 78},
    sure=lambda P, s: np.maximum(blob(P, s(0, 1.29, .640), (.050, .055, .036)) * .3, blob(P, s(0, .60, .36), (.10, .35, .06)) * .3),
    eye=((.0590, 1.2745, .7635), .0215, (.30, 1, .0), .40, .9, .08, (0, .2, .30, .36, .42, .5, .64, .86, .96, 1.7)), socket=dict(fur=None), nose=(.20, .09, .065), ears=ears_of((.128, 1.175, .90), (.07, .075, .115), .062),
    teeth=((1.305, .021, .032, .0050), [(1.290, .025), (1.278, .029), (1.312, .006), (1.311, .013)], [(1.286, .023), (1.274, .027), (1.316, .005)], .0032), tongue=((1.255, 1.28, 1.305), .020, .006), soles=dict(color=(.10, .075, .065), below=.026), after=lambda C, P, N, h, s: C + (np.array((.012, .010, .010)) - C) * (smooth(P[:, 2] / s.h, .925, .945) * smooth(P[:, 0] / s.h, .10, .115))[:, None]) # black tufts on the ears
def lynx_winter(P, s):
    """In its winter coat: a broad body, a long beard on the cheeks, thick legs on snowshoes."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; P[:, 0] *= 1 + .12 * smooth(v, .34, .50) * (1 - smooth(u, 1.02, 1.12)); P[:, 2] -= .020 * h * bell(u, .60, .25) * (1 - smooth(v, .40, .60)) * smooth(v, .30, .36); P[:, 2] -= .035 * h * smooth(.68 - v, .02, .12) * bell(u, 1.165, .035) * smooth(np.abs(P[:, 0]) / h, .065, .085)
    def f(Q):
        for c in ((.099, .95, .03), (.099, .235, .03)): Q = about(Q, s(*c), .11, .21, (1.12, 1.10, 1.05))
        for x, y in ((.092, .90), (.095, .20)): k = smooth(Q[:, 2] / h, .08, .16) * (1 - smooth(Q[:, 2] / h, .28, .45)) * bell(Q[:, 1] / h + s.u0, y, .13); Q[:, 0] += (Q[:, 0] - x * h) * .18 * k; Q[:, 1] += (Q[:, 1] - s(0, y, 0)[1]) * .12 * k
        return Q
    return both(P, f)
def lynx_lean(P, s):
    """A lean one of the south: narrow in the body, high on its legs, a short beard, large ears with short tufts."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; P[:, 0] *= 1 - .13 * smooth(v, .30, .48) * (1 - smooth(u, 1.0, 1.1)); P[:, 2] += .035 * h * bell(u, .55, .24) * (1 - smooth(v, .42, .66)) * smooth(v, .32, .37); w = smooth(.665 - v, .0, .05) * bell(u, 1.165, .05) * smooth(np.abs(P[:, 0]) / h, .060, .080); P[:, 2] += (.665 * h - P[:, 2]) * .55 * w
    def f(Q):
        z = Q[:, 2] / h; Q[:, 2] -= h * np.maximum(z - .945, 0) * .55 * smooth(Q[:, 0] / h, .10, .12); Q = about(Q, s(.120, 1.175, .89), .06, .11, (1.08, 1.08, 1.12))
        for c in ((.099, .95, .03), (.099, .235, .03)): Q = about(Q, s(*c), .10, .20, (.88, .92, 1.))
        return Q
    return about(both(P, f), s(0, 1.25, .73), .12, .2, (.95, 1., .98))

# ---------------------------------------------------------------- the sabre-toothed cat
def sabre_guide(b, s):
    soft_body(b, s, (((0, 1.06, .76), .16), ((0, 1.20, .78), .155), ((0, 1.31, .81), .145), ((0, 1.44, .84), .14)), .22, 1.12, .61, (.19, .21)); b.ball('body', s(0, 1.12, .56), (.15, .12, .19), .1); b.cone('head0', s(0, 1.48, .82), .115, s(0, 1.61, .74), .06, .04); b.cone('head0', s(.12, 1.38, .90), .06, s(.14, 1.40, .97), .03, .02, mir=True)
    tails(b, (.065, .05)); legs(b, s, ((.135, 1.06, .62), .10), ((.125, .315, .58), .125), r=(.085, .06, .055))
def sabres(b, s, m):
    """The two long teeth: they come from under the lip and hang down before the jaw, bent back."""
    k = s.h; b.horn('head0', [s(.060, 1.570, .712), s(.0615, 1.560, .668), s(.0580, 1.533, .618), s(.0500, 1.497, .580)], [.0185 * k, .0175 * k, .0125 * k, .0015 * k], 'Bone', 9, 3, (.86, .78, .62), tipdark=-.12, flat=.72)
SABRE = dict(sheet=Sheet(1.15, .626), tail='stub', row=dict(leg=.661, body=.18, chest=.24, length=.958, neck=.394, rise=.251, skull=.19, limb=.065, tail=.247, drop=-1.73),
    lip=[(1.508, .704), (1.550, .702), (1.595, .702), (1.632, .711), (1.70, .728)], low=.60, guide=sabre_guide, more=sabres, fade=.055,
    keep=[((0, 1.56, .78), .20, .95), ((.135, 1.395, .93), .10, .85), ((.133, 1.11, .03), .13, .7), ((.127, .23, .03), .13, .62), ((0, 1.18, .60), .18, .45)],
    marks=dict(right=[((1.528, .850), (.067, 1.540, .849))] * 2 + [((1.655, .770), (0, 1.655, .768)), ((1.395, .945), (.135, 1.40, .940)), ((1.505, .702), (.07, 1.508, .704)), ((1.585, .626), (0, 1.585, .629))],
               front=[((.153, .851), (.067, 1.540, .849)), ((.290, .851), (-.067, 1.540, .849)), ((.2215, .755), (0, 1.65, .760)), ((.092, .94), (.135, 1.40, .940)), ((.352, .94), (-.135, 1.40, .940)), ((.2215, .630), (0, 1.60, .630)), ((.2215, .702), (0, 1.63, .712))]),
    white=lambda P, s: np.maximum(np.minimum((P[:, 1] / s.h + s.u0 - 1.02) * 4, (.80 - P[:, 2] / s.h) * 6), (.47 - P[:, 2] / s.h) * 4), least=.20, dull=.42, at={'light': 80},
    sure=lambda P, s: np.where(blob(P, s(.085, 1.50, .74), (.05, .045, .04)) > 0, -1, np.maximum(blob(P, s(0, 1.585, .660), (.055, .060, .040)) * .3, blob(P, s(0, 1.23, .60), (.09, .13, .12)) * .3)), belly=.47,
    after=lambda C, P, N, h, s: plain(C, smooth(blob(P, s(.052, 1.27, .615), (.055, .20, .13)), .02, .45) * (P[:, 1] < s(0, 1.42, 0)[1]) * (1 - .4 * smooth(P[:, 0] / s.h, .07, .11))), # there the sheet shows the long teeth before the throat
    eye=((.0665, 1.5245, .8495), .0215, (.38, 1, .0), .40, 1., .10, (0, .2, .30, .36, .42, .5, .64, .84, .92, 1.7)), nose=(.18, .085, .07), ears=ears_of((.134, 1.385, .935), (.075, .075, .085), .085),
    teeth=((1.588, .040, .030, .0050), [(1.600, .012), (1.598, .024), (1.545, .058), (1.530, .062)], [(1.566, .034), (1.548, .044), (1.532, .050), (1.590, .010), (1.588, .022)], .0045), tongue=((1.515, 1.55, 1.585), .028, .008), soles=dict(color=(.055, .042, .038)))

def sabre_old(P, s):
    """An old male: a heavy neck and forequarters, a deep chest, broad paws, a sloping back."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; P[:, 0] *= 1 + .11 * bell(u, 1.13, .16) * smooth(v, .40, .55); P[:, 2] += .022 * h * bell(u, 1.08, .16) * smooth(v, .62, .84); P[:, 2] -= .016 * h * bell(u, .30, .18) * smooth(v, .55, .75); P[:, 2] -= .018 * h * bell(u, .95, .22) * (1 - smooth(v, .42, .62)) * smooth(v, .30, .36)
    def f(Q):
        for c in ((.133, 1.10, .03), (.127, .225, .03)): Q = about(Q, s(*c), .11, .21, (1.12, 1.08, 1.05))
        for x, y in ((.13, 1.05), (.12, .19)): k = smooth(Q[:, 2] / h, .08, .16) * (1 - smooth(Q[:, 2] / h, .30, .46)) * bell(Q[:, 1] / h + s.u0, y, .14); Q[:, 0] += (Q[:, 0] - x * h) * .14 * k; Q[:, 1] += (Q[:, 1] - s(0, y, 0)[1]) * .12 * k
        return Q
    return about(both(P, f), s(0, 1.50, .79), .20, .30, (1.07, 1.0, 1.02))
def sabre_young(P, s):
    """A young female: slender, longer in the leg, a lighter head with shorter teeth."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; P[:, 0] *= 1 - .11 * smooth(v, .32, .50) * (1 - smooth(u, 1.28, 1.40)); P[:, 2] += .034 * h * bell(u, .68, .28) * (1 - smooth(v, .44, .68)) * smooth(v, .33, .39); P[:, 2] -= .014 * h * bell(u, 1.06, .10) * smooth(v, .70, .88)
    def f(Q):
        for c in ((.133, 1.10, .03), (.127, .225, .03)): Q = about(Q, s(*c), .10, .20, (.90, .94, 1.))
        w = blob(Q, s(.056, 1.53, .60), (.035, .09, .085)) > 0; t = smooth(.672 - Q[:, 2] / h, 0, .09) * w * (Q[:, 1] < s(0, 1.575, 0)[1]) * (Q[:, 0] > .044 * h); Q[:, 2] += (.672 * h - Q[:, 2]) * .28 * t; return Q
    return about(both(P, f), s(0, 1.50, .79), .20, .30, (.93, 1., .97))

# ---------------------------------------------------------------- the griffin: an eagle before, a lion behind
from BeastWings import feather_wing
def wave(x, a, b): t = np.abs((x - a) / (b - a)) % 2; return a + (b - a) * np.where(t > 1, 2 - t, t) # to and fro between a and b
def under_wing(s, top, low, end, hide, plume, join):
    """away for a sheet whose wing hides the flank: top, low: (u, v) of its edges; end: its front; hide, plume: clean places (u0, v0, u1, v1) for behind and before join (a u, or a function of x, u, v that is 0 there)."""
    top, low = np.array(top), np.array(low)
    def go(P, only=False):
        u, v = P[:, 1] / s.h + s.u0, P[:, 2] / s.h; m = smooth(np.minimum.reduce([np.interp(u, top[:, 0], top[:, 1]) - v, v - np.interp(u, low[:, 0], low[:, 1]), end - u, u - top[0, 0]]), -.055, -.008); Q = P.copy() # wholly inside the wing, less and less beside it
        fur = u < join if not callable(join) else join(P[:, 0], u, v) < 0
        if only: return m * fur
        for k, (u0, v0, u1, v1) in ((fur, hide), (~fur, plume)): Q[k, 1] = (wave(u[k], u0, u1) - s.u0) * s.h; Q[k, 2] = wave(v[k], v0, v1) * s.h
        return Q, m
    return go
def beside(f, C, P, h, s, w, box, calm=.6, up=1.):
    """What the wing hides (w) as bright as the clean coat in box (u0, v0, u1, v1) beside it, and calmer."""
    u, v = P[:, 1] / s.h + s.u0, P[:, 2] / s.h; z = f.zone[f.tri] == 'coat'; w = w * z * (h < .1); q = z & (h < .1) & (w < .05) & (u > box[0]) & (v > box[1]) & (u < box[2]) & (v < box[3]) & (f.way[f.tri] == 'side'); m = np.median(C[q], 0); l = np.median(C[w > .6].mean(1))
    C = C * (1 + (np.clip(m.mean() * up / l, .5, 2.) - 1) * w)[:, None]; k = calm * w; return C * (1 - k)[:, None] + m * up * k[:, None]
GRIFFIN = Sheet(1.30, .738); GRIFFIN_ROW = dict(leg=.707, body=.18, chest=.26, length=.902, neck=.304, rise=.753, skull=.15, limb=.055, tail=.816, drop=-1.94, span=1.40, hang=1.42, ahead=.24, out=.09, low=.10, raised=-.55, wrist=.25, turns=1.35)
def beak_color(s):
    def go(P): u, v = P[:, 1] / s.h + s.u0, P[:, 2] / s.h; t = smooth(u - (v - .85) * .25, 1.415, 1.436)[:, None]; d = smooth(u + (.86 - v) * .5, 1.45, 1.50)[:, None]; return np.array((.62, .42, .10)) * (1 - t) + (np.array((.17, .17, .18)) * (1 - d) + np.array((.022, .021, .022)) * d) * t
    return go
def griffin(name, warp=None, tris=9500, bake=False, out=None, wing={}, shade={}):
    s = GRIFFIN; b = Beast('eagle', 'tuft', wings=True, row=GRIFFIN_ROW)
    def guide(b):
        b.ball('body', s(0, .55, .56), (.17, .30, .22), .1); b.ball('body', s(0, .95, .56), (.20, .28, .28), .1); b.ball('body', s(0, 1.14, .56), (.22, .17, .27), .1); tails(b, (.045, .034, .030, .026, .045))
        b.cone('n0.0', s(0, 1.13, .72), .19, s(0, 1.18, .79), .17, .08); b.cone('n0.1', s(0, 1.19, .80), .165, s(0, 1.24, .86), .15, .08); b.ball('head0', s(0, 1.29, .90), (.13, .12, .11), .04); b.cone('head0', s(0, 1.33, .88), .09, s(0, 1.42, .86), .05, .04)
        legs(b, s, ((.12, 1.05, .52), .10), ((.105, .44, .52), .11), r=(.075, .035, .04))
    feet = [(s(x, 1.12, .035), .20, .80) for x in (.13, -.13)] + [(s(x, .41, .035), .13, .62) for x in (.128, -.128)]
    hang(b, 'griffin', s.place, tris, [(s(0, 1.35, .89), .16, .85), (s(0, 1.10, .62), .34, .30), (s(0, .89, .58), .26, .50), *feet], guide=guide)
    u, v = b.V[:, 1] / s.h + s.u0, b.V[:, 2] / s.h; hem = lambda x, u, v: u - .800 - .110 * np.abs((v * 5.5 + u * 1.5 + np.abs(x) * 4) % 1 - .5) * 2; b.region(hem(b.V[:, 0], u, v) * s.h, 'x@wings') # ragged
    b.region(np.minimum(blob(b.V, s(0, 1.315, .895), (.22, .23, .16)), -1. + 2 * (b.V[:, 1] > s(0, 1.12, 0)[1])), 'x@light'); v = b.V[:, 2] / s.h; b.region(np.minimum.reduce([(.182 - v + .010 * np.sin(b.V[:, 1] * 90) + .008 * np.sin(b.V[:, 0] * 130)) * s.h, b.V[:, 1] - .15]), 'x@own')
    e = s(.0615, 1.350, .8985); r = .026; b.eye('head0', e, r, (.62, 1, .02), .42, 1., rim=.10, rings=(0, .2, .32, .38, .46, .6, .78, .88, 1.7), sides=14); add(b, 'griffin', 'beak', s.place, 'Horn', 'head0', beak_color(s)); add(b, 'griffin', 'claws', s.place, 'Horn', leg_of(b), claw_color); add(b, 'griffin', 'talons', s.place, 'Horn', leg_of(b), (.045, .042, .042))
    marks = dict(right=[((1.338, .900), s(.066, 1.362, .898))] * 2 + [((1.405, .905), s(0, 1.405, .905)), ((1.40, .818), s(0, 1.40, .818)), ((1.22, .985), s(0, 1.22, .985))], front=[((.290, .891), s(.062, 1.368, .897)), ((.410, .891), s(-.062, 1.368, .897)), ((.350, .905), s(0, 1.40, .908)), ((.350, .985), s(0, 1.27, .988)), ((.350, .815), s(0, 1.38, .812))])
    away = under_wing(s, [(.22, .385), (.30, .45), (.45, .545), (.55, .625), (.65, .69), (.75, .735), (.88, .775), (1.0, .80), (1.10, .745), (1.165, .69)], [(.22, .36), (.5, .365), (.7, .39), (.85, .42), (.97, .43), (1.08, .50), (1.16, .60)], 1.165, (.39, .61, .51, .685), (1.185, .47, 1.27, .62), hem)
    f = Coat(b, 'griffin', marks, 'Beasts_Griffin', power=4., light=dict(above=1.1, back=1.), sheet=s, middle=dict(front=.350, back=.3525, top=(.2375, 1.495, s.u0)), pits=[(e, r * 1.3)], away=away, at={'wings': 88, 'light': 93, 'own': 88}, run={'light': ((-.55, .05), ((-.38, -.50, -.66), .085)), 'wings': ((.50, .060), (.30, .045))}); f.allow = lambda view, P: smooth(-P[:, 1], .05, .25) if view == 'back' else np.maximum(smooth(P[:, 1], .05, .2), 1. * (P[:, 2] < .30 * s.h)) * (1. - (P[:, 0] < .085 * s.h) * smooth(-P[:, 2] / s.h, -.40, -.36))
    def after(C, P, N, h): C = beside(f, C, P, h, s, away(P, True), (.25, .24, .85, .42), .5, 1.1); return soles(sockets(C, P, e, r, rim=(.030, .020, .014), fur=(.055, .036, .024)), P, N, below=.022)
    f.lay(bake=bake, after=after); shades(b, f, shade)
    feather_wing(b, **{**dict(seed=6, stiff=True, droop=3., sweep=30, thick=1.15, primaries=11, seconds=13, tipdark=.6), **wing})
    if warp: bend(b, lambda P: warp(P, s))
    b.write(out or 'Beasts/' + name)

def griffin_slim(P, s):
    """Slim and quick: a narrow body, a thin neck, a smaller beak."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; in_ = np.abs(P[:, 0]) < .26 * h; P[:, 0] *= 1 - .11 * smooth(v, .28, .45) * (1 - smooth(u, 1.26, 1.36)) * (1 - smooth(np.abs(P[:, 0]) / h, .16, .26)); P[:, 2] += .034 * h * bell(u, .68, .22) * (1 - smooth(v, .42, .66)) * smooth(v, .31, .36); return about(P, s(0, 1.42, .86), .07, .13, (.90, .90, .92))
def griffin_old(P, s):
    """An old one: broad before, a heavy beak, a deep breast."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; P[:, 0] *= 1 + .10 * bell(u, 1.13, .20) * smooth(v, .20, .40) * (1 - smooth(np.abs(P[:, 0]) / h, .18, .28)); P[:, 2] -= .018 * h * bell(u, 1.08, .20) * (1 - smooth(v, .40, .60)) * smooth(v, .27, .33); P = about(P, s(0, 1.42, .86), .08, .15, (1.12, 1.10, 1.10))
    return both(P, lambda Q: about(Q, s(.128, .41, .03), .09, .18, (1.12, 1.08, 1.04)))

# ---------------------------------------------------------------- the manticore: a lion with the wings of a dragon and the tail of a scorpion
from BeastWings import skin_wing
MANT = Sheet(1.40, .507); MANT_ROW = dict(leg=.6245, body=.17, chest=.22, length=.822, neck=.287, rise=.542, skull=.155, limb=.062, tail=.708, drop=3.06, span=1.60, hang=1.35, ahead=.10, out=.07, low=.05, raised=-.25, wrist=.6, turns=1.2)
def from_lion(p): x, u, v = p; return x * .74, 1.089 + (u - 1.462) * (.64 if u > 1.462 else .82), .71 + (v - .783) * .76 # a place of the lion's head on this one, as manticore/sculpt.cjs has it
STING = [(.262, .545), (.205, .530), (.148, .555), (.098, .600), (.062, .660), (.047, .732), (.060, .806), (.103, .870), (.170, .920), (.252, .948), (.335, .947), (.404, .915), (.447, .866), (.446, .75)]
def manticore(name, warp=None, tris=8800, bake=False, out=None, wing={}, shade={}):
    s = MANT; at = lambda *p: s(*from_lion(p)); b = Beast('lion', 'spiked', wings=True, row=MANT_ROW); m = Mouth(b, s, [from_lion((0, *q))[1:] for q in LION_LIP], .545, fade=.045); hair = near('manticore', 'mane', s.place)
    def guide(b):
        b.ball('body', s(0, .35, .47), (.13, .28, .20), .1); b.ball('body', s(0, .70, .45), (.15, .24, .22), .1); b.ball('body', s(0, .87, .40), (.18, .14, .18), .1)
        b.cone('n0.0', s(0, .82, .60), .19, s(0, .90, .64), .22, .1); b.cone('n0.1', s(0, .91, .64), .22, s(0, .97, .66), .20, .1); b.ball('n0.1', s(0, .95, .50), (.16, .11, .16), .05); b.ball('head0', s(0, 1.02, .73), (.14, .10, .17), .05); b.cone('head0', s(0, 1.05, .69), .10, s(0, 1.12, .62), .055, .05)
        legs(b, s, ((.085, .795, .47), .075), ((.080, .275, .47), .09), r=(.065, .045, .04))
    feet = [(s(x, .87, .03), .16, .72) for x in (.104, -.104)] + [(s(x, .22, .03), .15, .62) for x in (.096, -.096)]
    hang(b, 'manticore', s.place, tris, [(at(0, 1.47, .72), .19, .95), (at(.150, 1.35, .866), .09, .85), (at(-.150, 1.35, .866), .09, .85), (s(0, .91, .58), .46, .42), *feet], guide=guide, jaw=m.jaw); m.weights(); u, v = b.V[:, 1] / s.h + s.u0, b.V[:, 2] / s.h; b.region(np.where(u < .74, hair(b.V) * (v < .45) + (u - .655) * (v >= .45), np.minimum(hair(b.V), (u - np.interp(v, (.33, .40, .45, .50, .56, .60), (.885, .876, .855, .825, .775, .67))) * s.h)), 'x@mane'); m.inside()
    r = .0165; e = at(.0650, 1.4570, .783); b.eye('head0', e, r, (.42, 1, .02), .42, 1., rim=.12, rings=(0, .2, .32, .38, .48, .66, .78, .90, 1.7)); add(b, 'manticore', 'nose', s.place, 'SkinRough', 'head0', (.05, .042, .040)); add(b, 'manticore', 'claws', s.place, 'Horn', leg_of(b), (.035, .032, .032))
    L = (np.array(STING)[:-1] + np.array(STING)[1:]) / 2; bone = lambda c: ('body', 't0.0', 't0.0', 't0.1', 't0.1', 't0.2', 't0.2', 't0.3', 't0.3', 't0.4', 't0.4', 't0.4', 't0.4')[int(np.argmin(np.linalg.norm(L - (c[1] / s.h + s.u0, c[2] / s.h), axis=1)))]
    def plates(P): q = fbm(P * 30, 3, 4); return np.array((.060, .052, .050)) * (1 + .35 * q)[:, None] * (.55 + .45 * smooth(np.abs(P[:, 0]), .0, .03))[:, None]
    n = len(b.bits)
    for p in ('tailA', 'tailB'): add(b, 'manticore', p, s.place, 'Chitin', bone, plates, uv=3.)
    tail = len(b.bits)
    m.teeth((from_lion((0, 1.505, 0))[1], .021, .034, .0062), [(from_lion((0, u, 0))[1], x * .74) for u, x in ((1.488, .034), (1.476, .038), (1.505, .009), (1.504, .018))], [(from_lion((0, u, 0))[1], x * .74) for u, x in ((1.483, .032), (1.472, .036), (1.508, .007))]); m.tongue((1.075, 1.095, 1.112), .022, .007)
    marks = dict(right=[((1.090, .710), at(.066, 1.474, .783))] * 2 + [((1.152, .640), at(0, 1.562, .690)), ((.985, .785), at(.150, 1.35, .868)), ((1.068, .600), at(.06, 1.445, .617)), ((1.095, .552), at(0, 1.500, .572))],
                 front=[((.341, .800), at(.066, 1.474, .783)), ((.449, .800), at(-.066, 1.474, .783)), ((.395, .725), at(0, 1.562, .690)), ((.262, .885), at(.150, 1.35, .868)), ((.525, .885), at(-.150, 1.35, .868)), ((.395, .625), at(0, 1.505, .572)), ((.395, .665), at(0, 1.545, .627))])
    away = under_wing(s, [(.14, .30), (.2, .50), (.3, .558), (.45, .602), (.6, .628), (.76, .628)], [(.14, .24), (.2, .30), (.3, .355), (.4, .375), (.45, .285), (.475, .32), (.52, .40), (.6, .48), (.7, .56), (.76, .58)], .765, (.585, .325, .695, .425), (.84, .54, .95, .72), .70)
    f = Coat(b, 'manitcore', marks, 'Beasts_Manticore', light=dict(above=1.6, back=1.), sheet=s, middle=dict(front=(.395, .872), back=(.371, .872), top=(.195, 1.155, s.u0)), away=away, elbow=s(0, .73, 0)[1], pits=[(e, r * 1.3)])
    f.allow = lambda view, P: smooth(-P[:, 1], .1, .3) * (1 - (P[:, 0] < .06 * s.h) * smooth(P[:, 2] / s.h, .18, .24)) if view == 'back' else np.maximum(smooth(P[:, 1], .1, .25), 1. * (P[:, 2] < .22 * s.h))
    def after(C, P, N, h): C = beside(f, C, P, h, s, away(P, True), (.18, .20, .72, .45), .6, 1.22); return soles(m.lips(sockets(C, P, e, r), P, h), P, N)
    f.lay(bake=bake, after=after); shades(b, f, shade); skin_wing(b, **{**dict(bonemat='Scales@wings', bone=(.8, .8, .8), seed=6, thick=.95, skin=.62), **wing})
    if warp: bend(b, lambda P: warp(P, s))
    wrap(b, n, 3., tail)
    b.write(out or 'Beasts/' + name)

def manticore_lean(P, s):
    """A lean one: a narrow trunk, a shorter mane."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; near_ = 1 - smooth(np.abs(P[:, 0]) / h, .15, .24); P[:, 0] *= 1 - .10 * near_ * smooth(v, .26, .40) * (1 - smooth(u, .68, .80)); P[:, 2] += .026 * h * bell(u, .52, .16) * (1 - smooth(v, .36, .52)) * smooth(v, .27, .31) * near_
    w = near_ * smooth(u, .70, .82) * (1 - smooth(u, .985, 1.045)) * np.maximum(smooth(v, .33, .45), smooth(u, .87, .91) * smooth(v, .18, .26)); axis = np.interp(u, (.68, .84, 1.02), (.50, .55, .68)) * h; g = 1 - .15 * w; P[:, 0] *= g; P[:, 2] = axis + (P[:, 2] - axis) * g; return P
def manticore_old(P, s):
    """An old one: a wide mane, a deep trunk, broad paws and a heavier tail."""
    h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; near_ = 1 - smooth(np.abs(P[:, 0]) / h, .17, .26); P[:, 0] *= 1 + .08 * near_ * smooth(v, .24, .38); P[:, 2] -= .014 * h * bell(u, .55, .18) * (1 - smooth(v, .36, .50)) * smooth(v, .22, .28) * near_
    w = near_ * smooth(u, .70, .82) * (1 - smooth(u, .985, 1.045)) * np.maximum(smooth(v, .33, .45), smooth(u, .87, .91) * smooth(v, .18, .26)); axis = np.interp(u, (.68, .84, 1.02), (.50, .55, .68)) * h; g = 1 + .06 * w; P[:, 0] *= g; P[:, 2] = axis + (P[:, 2] - axis) * g
    P[:, 0] *= 1 + .14 * (P[:, 1] < s(0, .50, 0)[1]) * smooth(v, .66, .72) * (np.abs(P[:, 0]) < .08 * h)
    return both(P, lambda Q: about(about(Q, s(.104, .87, .03), .09, .17, (1.10, 1.08, 1.03)), s(.096, .22, .03), .09, .17, (1.10, 1.08, 1.03)))

# ---------------------------------------------------------------- the sphinx: a lion with wings and the head of a woman under a king's headdress
def person(b, file, eyes, scale, keep, tone, brow=(.10, .06, .04), low='n0.1', high='head0', bend_=None, iris=(.55, .40, .30)):
    """The head of one of the game's people on a beast. eyes: where the middle between its eyes goes; scale; keep(points in meters): which of it is seen
    (> 0); tone: its skin is multiplied with this; iris: the color of its eyes; low, high: the joints that its neck and its head follow."""
    j, get = R.read_glb(os.path.join(ASSETS, 'Models', 'People', file + '.glb')); zup = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1).astype(float); mid = np.array((0, .079, 1.694))
    for nd in j['nodes']:
        if 'mesh' not in nd: continue
        for p in j['meshes'][nd['mesh']]['primitives']:
            a = p['attributes']; V0 = zup(get(a['POSITION'])); N = zup(get(a['NORMAL'])); F = get(p['indices']).reshape(-1, 3).astype(int); uv = get(a['TEXCOORD_0']).astype(float); C = get(a['COLOR_0'])[:, :3].astype(float); mat = j['materials'][p['material']]['name']
            V = (bend_(V0) if bend_ else V0) - mid; V = V * np.asarray(scale) + eyes; k = keep(V)[F].max(1) > 0; i, f = np.unique(F[k], return_inverse=True)
            if not len(i): continue
            if mat == 'Eye@eyes': mat = 'Eye'; C = C * (np.array(iris) + (1 - np.array(iris)) * smooth(np.linalg.norm(uv - .5, axis=1), .11, .14)[:, None]) # the game's color of an animal's eyes would lie over the white of them too
            C = C * (tone if '@skin' in mat else brow if nd['name'] == 'Brows' else 1.); mat = 'Hair' if nd['name'] == 'Brows' and False else mat.split('@')[0] if nd['name'] == 'Brows' else mat
            w = np.zeros((len(i), len(b.at))); t = smooth((V[i, 2] - eyes[2]) / np.max(scale), -.17, -.10); w[:, b.id[high]] = t; w[:, b.id[low]] = 1 - t; b.bit(V[i], f.reshape(-1, 3), mat, None, C[i], np.stack([uv[i, 0], 1 - uv[i, 1]], 1), N[i], weights=w)
def oval(k): return lambda V: np.stack([V[:, 0] * (1 - k * smooth(1.690 - V[:, 2], .0, .085) * smooth(V[:, 1], .0, .05)), V[:, 1], V[:, 2]], 1) # a face that grows narrower to the chin
def crest(b, s, u, v, r, high, count=22, color=(.62, .43, .20), k=1.05):
    """A row of small feathers with round ends that stand around the top of a crown. u, v: the middle and the lower end; r: how far out; high: in heights."""
    V, F, C, N = [], [], [], []; top = [(-.96, .0), (-.96, .72), (-.62, .92), (0., 1.), (.62, .92), (.96, .72), (.96, .0)]
    for i in range(count):
        a = math.tau * (i + .5) / count; w = math.pi / count
        for out in (1, 0): # outside, then inside
            n0 = len(V)
            for x, y in top + [(0., .0), (0., .60)]:
                q = a + x * w; rr = r * (1 + .05 * y) + (.0035 * (1 - x * x) + .0015 if out else -.0035); V.append(s(math.sin(q) * rr, u + math.cos(q) * rr * k, v + y * high)); C.append(np.array(color) * (.50 + .50 * (1 - abs(x) ** 3)) * (.78 + .22 * y) * (1. if out else .62)); N.append(np.array((math.sin(q + x * .5), math.cos(q + x * .5), .15)) * (1 if out else -1))
            f = [(0, 8, 7), (0, 1, 8), (1, 2, 8), (2, 3, 8), (3, 4, 8), (4, 5, 8), (5, 6, 8), (6, 7, 8)]; F += [tuple(n0 + j for j in (t if out else t[::-1])) for t in f]
            if out: e = n0; F += [t for j in range(6) for t in ((e + j, e + 9 + j, e + j + 1), (e + j + 1, e + 9 + j, e + 10 + j))]
    V, F = np.array(V), np.array(F); T = V[F]; c = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); bad = (c * np.array(N)[F].sum(1)).sum(1) < 0; F[bad] = F[bad][:, ::-1]
    b.bit(V, F, 'Bone', 'head0', np.array(C), np.stack([V[:, 0] * 4, V[:, 2] * 4], 1), unit(np.array(N)))
SPHINX = Sheet(1.30, .680); SPHINX_ROW = dict(leg=.6215, body=.17, chest=.24, length=.8955, neck=.184, rise=1.11, skull=.13, limb=.060, tail=.727, drop=-2.2, span=1.50, hang=1.4, ahead=.12, out=.05, low=.04, raised=.55, wrist=1.35, turns=1.0)
def myth_guide(b, s, bodies, neck, head, fore, hind, r=(.075, .05, .045), tail=(.045, .034, .030, .026, .045)):
    for c, q in bodies: b.ball('body', s(*c), np.array(q) * s.h, .1)
    (a, ra), (c, rc), (d, rd) = neck; b.cone('n0.0', s(*a), ra * s.h, s(*c), rc * s.h, .08); b.cone('n0.1', s(*c), rc * s.h, s(*d), rd * s.h, .08)
    for c, q in head: b.ball('head0', s(*c), np.array(q) * s.h, .04)
    tails(b, tail); legs(b, s, fore, hind, r=r)
def sphinx(name, warp=None, tris=8600, bake=False, out=None, wing={}, face='HeadF_8', tone=(.70, .53, .39), shade={}):
    s = SPHINX; b = Beast('man', 'tuft', wings=True, row=SPHINX_ROW); cloth = near('sphinx', 'cloth', s.place, .006)
    guide = lambda b: myth_guide(b, s, [((0, .50, .49), (.13, .22, .17)), ((0, .88, .48), (.15, .22, .19)), ((0, 1.06, .46), (.13, .10, .16)), ((0, 1.13, .55), (.13, .05, .09))], (((0, 1.04, .63), .08), ((0, 1.08, .69), .075), ((0, 1.10, .75), .07)), [((0, 1.09, .87), (.13, .13, .13)), ((0, 1.18, .90), (.10, .10, .06)), ((0, 1.09, .74), (.15, .06, .08))], ((.11, 1.01, .48), .085), ((.095, .41, .47), .10))
    feet = [(s(x, 1.09, .03), .15, .72) for x in (.117, -.117)] + [(s(x, .335, .03), .14, .62) for x in (.115, -.115)]
    hang(b, 'sphinx', s.place, tris, [(s(0, 1.12, .80), .30, .55), (s(0, 1.27, .93), .10, .9), (s(0, 1.12, .55), .20, .45), *feet], guide=guide); add(b, 'sphinx', 'claws', s.place, 'Horn', leg_of(b), claw_color)
    away = under_wing(s, [(.05, .99), (1.0, .99)], [(.05, .64), (.25, .66), (.50, .69), (.58, .62), (.62, .575), (.70, .55), (.78, .565), (.88, .59), (.93, .62), (.96, .68), (1.0, .72)], .955, (.58, .43, .78, .53), (.58, .43, .78, .53), 9.)
    f = Coat(b, 'sphinx', {}, 'Beasts_Sphinx', power=5., light=dict(above=1.05, back=1.), sheet=s, middle=dict(front=.409, back=.408, top=(.280, 1.29, s.u0)), away=away, at={'own': 90}, elbow=-9.)
    f.allow = lambda view, P: np.maximum(smooth(-P[:, 1], .1, .3), smooth(P[:, 2] / s.h, .70, .74)) if view == 'back' else np.maximum(smooth(P[:, 1], .1, .25), 1. * (P[:, 2] < .28 * s.h)); f.nape = 1.; f.allow_top = lambda P: 1 - smooth(P[:, 0] / s.h, .05, .08) * smooth(P[:, 1], s(0, .55, 0)[1], s(0, .60, 0)[1]) * (P[:, 2] < .72 * s.h)
    f.lay(bake=bake, after=lambda C, P, N, h: soles(C, P, N)); eyes = s(0, 1.2440, .8365); person(b, face, eyes, (1.30, 1.40, 1.42), lambda V: np.minimum.reduce([(V[:, 1] - s(0, 1.10, 0)[1]) + .70 * np.maximum(.75 * s.h - V[:, 2], 0), .925 * s.h - V[:, 2]]), tone, bend_=oval(.13))
    b.color *= 1 - (1 - np.array((1., .92, .66))) * smooth(cloth(b.V), -.004, .002)[:, None]; shades(b, f, dict(coat=(.86, .82, .98))); shades(b, f, shade); feather_wing(b, **{**dict(seed=9, stiff=True, thick=1.1, primaries=11, seconds=13, tipdark=.35, tone=(.72, 1.)), **wing})
    if warp: bend(b, lambda P: warp(P, s))
    b.write(out or 'Beasts/' + name)

LAMASSU = Sheet(1.32, .495); LAMASSU_ROW = dict(leg=.616, body=.20, chest=.26, length=.897, neck=.153, rise=.90, skull=.13, limb=.055, tail=.596, drop=-7.7, span=1.50, hang=1.45, ahead=.14, out=.06, low=.06, raised=.05, wrist=.15, turns=1.3, hoofs=1)
def lamassu(name, warp=None, tris=9300, bake=False, out=None, wing={}, face='HeadM_8', tone=(.62, .44, .32), shade={}):
    s = LAMASSU; b = Beast('man', 'tuft', wings=True, row=LAMASSU_ROW); crown, hair = near('lamassu', 'crown', s.place, .005), near('lamassu', 'hair', s.place, .016)
    guide = lambda b: myth_guide(b, s, [((0, .33, .50), (.16, .24, .17)), ((0, .70, .48), (.17, .22, .19)), ((0, .90, .47), (.14, .10, .18))], (((0, .85, .63), .09), ((0, .89, .67), .08), ((0, .92, .71), .07)), [((0, .95, .87), (.11, .11, .13)), ((0, .92, .74), (.13, .10, .07)), ((0, 1.02, .62), (.08, .05, .11))], ((.11, .85, .47), .085), ((.10, .235, .47), .11), r=(.07, .036, .036), tail=(.040, .028, .026, .035, .045))
    hang(b, 'lamassu', s.place, tris, [(s(0, .97, .76), .34, .74), *[(s(x, u, .12), .20, .55) for x in (.095, -.095) for u in (.85, .13)], (s(0, .04, .25), .14, .5)], guide=guide); b.region(crown(b.V), 'x@own'); b.region(hair(b.V), 'x@ownhair')
    foot = leg_of(b); n = len(b.bits); add(b, 'lamassu', 'hooves', s.place, 'Horn', foot, lambda P: np.array((.060, .048, .040)) * (.75 + .5 * smooth(P[:, 2], .0, .06))[:, None]); wrap(b, n)
    away = under_wing(s, [(.0, .99), (1.0, .99)], [(.0, .66), (.3, .65), (.40, .605), (.50, .555), (.60, .462), (.68, .39), (.75, .365), (.95, .365)], .79, (.44, .35, .60, .455), (.44, .35, .60, .455), 9.)
    f = Coat(b, 'lamassu', {}, 'Beasts_Lamassu', power=5., light=dict(above=1.05, back=1.), sheet=s, middle=dict(front=.335, back=.335, top=(.2345, 1.079, s.u0)), away=away, at={'own': 90, 'ownhair': 72}, apart=('own', 'ownhair'))
    f.nape = 1.; f.allow = lambda view, P: np.maximum(smooth(-P[:, 1], .1, .3), smooth(P[:, 2] / s.h, .69, .72)) if view == 'back' else np.maximum(smooth(P[:, 1], .1, .25), 1. * (P[:, 2] < .26 * s.h)); f.allow_top = lambda P: 1 - smooth(P[:, 0] / s.h, .06, .09) * smooth(P[:, 1], s(0, .50, 0)[1], s(0, .56, 0)[1]) * (P[:, 2] < .72 * s.h)
    def after(C, P, N, h):
        l = C.mean(1); z = f.zone[f.tri]; q = z == 'ownhair'; dark = np.median(C[q], 0); C = np.where(q[:, None], dark * np.clip(l / dark.mean(), .45, 1.45)[:, None] * (1 - .55 * smooth(C[:, 0] / np.maximum(C[:, 2], 1e-4), 2.2, 3.0))[:, None], C) # the sheet's ears and neck do not belong into the hair
        u, v = P[:, 1] / s.h + s.u0, P[:, 2] / s.h; q = (z == 'coat') & (u > .80) & (v > .38); m = np.median(C[q], 0); k = q * (1 - smooth(l / m.mean(), .30, .60)) * (P[:, 0] < .12 * s.h); C = C * (1 - k)[:, None] + m * k[:, None] # nor the shadow of its beard onto the breast
        w = away(P, True) * (z == 'coat'); l = C.mean(1); clean = (z == 'coat') & (h < .1) & (w < .02) & (u > .20) & (u < .60) & (v > .42) & (v < .60) & (P[:, 0] > .05 * s.h); m = np.median(C[clean], 0); g = m.mean() * (.82 + .18 * smooth(v, .40, .62)); k = .62 * w; C = C * (1 + (np.clip(g / np.median(l[w > .6]), .5, 2.5) - 1) * w)[:, None]; C = C * (1 - k)[:, None] + m * (g / m.mean())[:, None] * k[:, None] # what the wing hides: as bright as the flank beside it
        q = (z == 'coat') & (C[:, 0] > .02); l = C.mean(1); k = .6 * q * smooth(l / m.mean(), .4, .8); C = C * (1 - k)[:, None] + m * (l / m.mean())[:, None] * k[:, None] # pale places keep the color of the hide, or they turn blue
        way = f.way[f.tri]; k = .9 * np.maximum(1. * np.isin(way, ('under', 'inner')) * smooth(v, .17, .24), smooth(-v, -.385, -.31) * (f.part[f.tri].astype(str) == 'trunk')) * ((z == 'coat') & (h < .1) & (f.part[f.tri].astype(str) != 'tail')); k = np.maximum(k, .9 * ((z == 'coat') & (h < .1)) * smooth(v, .23, .27) * smooth(-v, -.44, -.39) * smooth(-l / m.mean(), -.72, -.5) * (P[:, 1] > s(0, .16, 0)[1]) * (P[:, 1] < s(0, .98, 0)[1])); return C * (1 - k)[:, None] + m * .72 * k[:, None]
    f.lay(bake=bake, after=after); person(b, face, s(0, 1.0270, .780), (1.22, 1.38, 1.42), lambda V: np.minimum(V[:, 1] - s(0, .955, 0)[1], .85 * s.h - V[:, 2]), tone, brow=(.045, .032, .028)); crest(b, s, .953, .934, .0935, .054, color=np.array((.62, .43, .20)) * shade.get('own', 1.))
    feather_wing(b, **{**dict(seed=12, stiff=True, thick=1.1, primaries=11, seconds=13, tipdark=.25, tone=(.75, 1.)), **wing}); shades(b, f, dict(coat=(.95, .70, .48), own=(1., .82, .54))); shades(b, f, shade)
    for q in b.bits:
        if '@wings' in q['mat']: q['C'] = q['C'] * (.95, .70, .47) # the game asks for a grey-beige lamassu, the sheet is of golden tan
    if warp: bend(b, lambda P: warp(P, s))
    b.write(out or 'Beasts/' + name)
def shades(b, f, shade):
    """Versions of other colors: shade[zone] is multiplied into what that zone has (a number or a color)."""
    for q, c in shade.items(): i = np.unique(b.F[f.zone == q]); b.color[i] = b.color[i] * np.asarray(c, float)
def lamassu_as(k, beard, crown):
    """The body k times as wide, the beard and the crown so many times as long."""
    go = broad(k, LAMASSU, .84)
    def to(P, _=None):
        P = go(P); s = LAMASSU; h = s.h; u, v = P[:, 1] / h + s.u0, P[:, 2] / h; w = smooth(u, .985, 1.005) * (v < .69) * (v > .46) * (np.abs(P[:, 0]) < .1 * h); P[:, 2] += (.69 - v) * h * (1 - beard) * w; P[:, 2] += np.maximum(v - .845, 0) * h * (crown - 1) * (u > .80); return P
    return to
def broad(k, s, u0, chest=1.):
    """Another build for what has wings: the body k times as wide, the wings stay. u0: where the head begins (it stays too)."""
    def go(P, _=None):
        h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; m = (1 - smooth(np.abs(P[:, 0]) / h, .16, .25)) * (1 - smooth(u, u0 - .06, u0) * smooth(v, .50, .58)); P[:, 0] *= 1 + (k - 1) * m * smooth(v, .15, .35); P[:, 2] -= (k - 1) * .16 * h * bell(u, s.u0 + .10, .22) * (1 - smooth(v, .40, .54)) * smooth(v, .26, .33) * m
        return both(P, lambda Q: about(about(Q, s(.117, s.u0 + .40, .03), .10, .18, (k, 1 + (k - 1) * .7, 1.)), s(.115, s.u0 - .345, .03), .10, .18, (k, 1 + (k - 1) * .7, 1.)))
    return go

# ---------------------------------------------------------------- the chimera: a lion, a goat's head beside its own and a snake for a tail
CHIM = Sheet(1.30, .71); CHIM.place = Place(1.30 / 1.22); CHIM_ROW = dict(leg=.7315, body=.181, chest=.234, length=.895, neck=.354, rise=.05, skull=.192, limb=.066, tail=.87, drop=-1.35) # three heads give the bones: the goat has the left one, the lion the middle one
def other_head(b, file, at, size, turn, tris, tones={}, back=.46, thin=.72, i=0, end=None, horn=1., own=None, bake=False):
    """The head and the neck of another finished animal as the head i of this one. at: where the joint of its head goes; turn: (degrees to its left, degrees up);
    tones: colors for its materials (a slot of the game that it does not take from this animal gets a color of its own); back: how much of its neck is kept
    (m of that animal); thin: how thick the neck is at its end; end: where that end goes, inside this animal; horn: how much larger the horns are.
    Each triangle keeps its place in the other animal's picture, of which this one has a smaller copy of its own (material own, made if bake): the other may be made again."""
    j, get = R.read_glb(os.path.join(ASSETS, 'Models', *file.split('/')) + '.glb'); zup = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1).astype(float); g = Beast(**{k: v for k, v in j['extras']['words'].items() if k != 'plan'}); hd, n0 = g.p('head0'), g.p('n0.0'); ax = unit(n0 - hd); T = spin((0, 0, turn[0])) @ spin((turn[1], 0, 0)); names = list(g.id)
    off = 0. if end is None else np.asarray(end) - (ax * back * size @ T.T + at)
    def go(V): t = np.maximum((V - hd) @ ax, 0); k = 1 - (1 - thin) * smooth(t, .10, back); c = hd + t[:, None] * ax; return (c - hd + (V - c) * k[:, None]) * size @ T.T + at + off * (np.minimum(t / back, 1) ** 1.6)[:, None]
    for nd in j['nodes']:
        for p in j['meshes'][nd['mesh']]['primitives'] if 'mesh' in nd else []:
            a = p['attributes']; V = zup(get(a['POSITION'])); N = zup(get(a['NORMAL'])); F = get(p['indices']).reshape(-1, 3).astype(int); uv = get(a['TEXCOORD_0']).astype(float); uv[:, 1] = 1 - uv[:, 1]; C = get(a['COLOR_0'])[:, :3].astype(float); mat = j['materials'][p['material']]['name']; w = get(a['WEIGHTS_0']).astype(float); q = get(a['JOINTS_0']).astype(int); W = np.zeros((len(V), len(g.at))); np.put_along_axis(W, q, w, 1)
            for r in range(4): W[np.arange(len(V)), q[:, r]] = np.maximum(W[np.arange(len(V)), q[:, r]], w[:, r])
            w_ = smooth(hd[2] - V[:, 2], .12, .17) * (V[:, 1] > hd[1] + .05); jk = names.index('jaw0'); W *= (1 - w_)[:, None]; W[:, jk] += w_ # a beard goes with the jaw to its very tip
            legs_ = W[:, [k for k, n in enumerate(names) if n[1] in 'rl' and n[0] in 'FB']].sum(1); keep = ((((V - hd) @ ax < back) & (V[:, 2] > n0[2] - .22) & (legs_ < .5)) | mat.endswith('@horn'))[F].all(1)
            if not keep.any(): continue
            if mat.endswith('@horn'):
                for sd in (V[:, 0] >= 0, V[:, 0] < 0): r0 = V[sd][np.argsort(np.linalg.norm(V[sd] - hd, axis=1))[:max(8, sd.sum() // 12)]].mean(0); V[sd] = r0 + (V[sd] - r0) * horn
                uv = uv * horn
            if own and mat.startswith('Beasts_'):
                was = os.path.join(ASSETS, 'Materials', mat.split('@')[0]); d = os.path.join(ASSETS, 'Materials', own); os.makedirs(d, exist_ok=True)
                # only a picture that this model was made with
                if bake and os.path.getmtime(os.path.join(was, 'Color.jpg')) < os.path.getmtime(os.path.join(ASSETS, 'Models', *file.split('/')) + '.glb'): print(f"## {own}: {R.save_picture(d, 'Color', R.resize(R.read_image(os.path.join(was, 'Color.jpg')), 640, 640), q=84) + R.save_picture(d, 'Normal', R.resize(R.read_image(os.path.join(was, 'Normal.jpg')), 320, 320), True, 78)} KB"); json.dump({'meters': 1, 'tintable': True}, open(os.path.join(d, 'material.json'), 'w'), indent=1)
                mat = own + mat[len(mat.split('@')[0]):]
            i_, f = np.unique(F[keep], return_inverse=True); f = f.reshape(-1, 3); V, N, uv, C, W = V[i_], N[i_], uv[i_], C[i_], W[i_]; most = tris.get(mat.split('@')[0], 1e9)
            if len(f) > most: # fewer triangles, their places in the picture kept
                jw = W[:, names.index('jaw0')].copy(); _, a_, b_ = np.unique(np.round(V * 2e4).astype(int), axis=0, return_index=True, return_inverse=True); e_ = b_.ravel()[f]; next_ = [set() for _ in a_]; [next_[x].update(q) for q in e_.tolist() for x in q]
                for _ in range(3): # a point that stays behind when all around it goes with the jaw (or the other way): as its neighbours
                    for x, q in enumerate(next_):
                        o_ = sorted(q - {x}, key=lambda y: jw[a_[y]]); y = o_[len(o_) // 2] if o_ else x
                        if abs(jw[a_[y]] - jw[a_[x]]) > .5: at_ = b_.ravel() == x; jw[at_] = jw[a_[y]]; W[at_] = W[a_[y]]
                _, a_, b_ = np.unique(np.concatenate([np.round(V * 2e4), (jw > .5)[:, None]], 1).astype(int), axis=0, return_index=True, return_inverse=True); b_ = b_.ravel(); me = bpy.data.meshes.new('g'); ff = b_[f]; ok = (ff[:, 0] != ff[:, 1]) & (ff[:, 1] != ff[:, 2]) & (ff[:, 0] != ff[:, 2]); ff, fu = ff[ok], f[ok]; me.from_pydata(V[a_].tolist(), [], ff.tolist()); me.update(); lay = me.uv_layers.new(name='UV'); lay.data.foreach_set('uv', uv[fu.ravel()].astype(np.float32).ravel()); o = bpy.data.objects.new('g', me); bpy.context.scene.collection.objects.link(o)
                vg = o.vertex_groups.new(name='w'); z = (V[a_] - hd) @ -ax
                for k, v in enumerate(z): vg.add([k], float(.35 + .65 * smooth(np.array([-v]), .0, .12)[0]), 'REPLACE') # the face keeps more
                vj = o.vertex_groups.new(name='jaw'); [vj.add([k], float(x), 'REPLACE') for k, x in enumerate(jw[a_])] # the lips lie on each other: which one a point is of
                modify(o, 'DECIMATE', ratio=most / len(ff), use_collapse_triangulate=True, vertex_group='w', vertex_group_factor=1.); me = o.data; v2 = co(o); j2 = np.array([sum(g_.weight for g_ in x.groups if g_.group == 1) for x in me.vertices]) > .5; f2 = np.array([tuple(q_.vertices) for q_ in me.polygons]); u2 = np.zeros(len(me.loops) * 2, np.float32); me.uv_layers.active.data.foreach_get('uv', u2); u2 = u2.reshape(-1, 2); bpy.data.objects.remove(o)
                kd = [KDTree(len(V)), KDTree(len(V))]; [kd[int(jw[k] > .5)].insert(Vector(x), k) for k, x in enumerate(V)]; [q.balance() for q in kd]; near_ = np.array([(kd[int(z)].find(Vector(x))[1] if len(V) else 0) for x, z in zip(v2, j2)]); vi = f2.ravel(); V, N, C, W, uv = v2[vi], N[near_][vi], C[near_][vi], W[near_][vi], u2.astype(float); f = np.arange(len(vi)).reshape(-1, 3)
            P = go(V); w2 = np.zeros((len(V), len(b.at)))
            for k, n in enumerate(names): w2[:, b.id[n.replace('0', str(i), 1) if n[0] in 'nhj' else f'n{i}.0']] += W[:, k]
            slot = mat.split('@'); tone = tones.get(slot[-1] if len(slot) > 1 else '', None); yield dict(P=P, f=f, mat=slot[0] if tone is not None else mat, C=C * np.array(tone if tone is not None else (1., 1., 1.)), uv=uv, N=N @ T.T, W=w2, node=nd['name'])
def snake(b, s, tones=((.40, .27, .11), (.085, .088, .038), (.030, .034, .016), (.42, .36, .20))):
    """The tail's end: hair-colored where it comes out of the hair, then olive, dark along the back, pale below; scales along it."""
    V, F = part('chimera', 'snake'); P = s.place(V); o = mesh(P, F); N = nrm(o); bpy.data.objects.remove(o); L = np.array([s(*p) for p in ((0, .246, .50), (0, .218, .39), (-.006, .188, .285), (-.022, .128, .212), (-.042, .055, .190), (-.050, -.015, .203), (-.045, -.068, .226), (-.036, -.112, .236), (-.028, -.170, .230))]); D = np.linalg.norm(P[:, None] - L[None], axis=2)
    a = D.argmin(1); k = np.clip(a, 1, len(L) - 2); d = L[k + 1] - L[k - 1]; run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))]); t = run[k] + ((P - L[k]) * unit(d)).sum(1); rel = P - L[k]; rel = rel - (rel * unit(d)).sum(1)[:, None] * unit(d); sd = unit(np.cross(d, (0, 0, 1.))); up = np.cross(sd, unit(d)); an = np.arctan2((rel * sd).sum(1), (rel * up).sum(1)) / math.tau
    hair_, olive, dark, pale_ = [np.array(q) for q in tones]; g = smooth(t, .06, .30)[:, None]; u = N @ np.array((0, 0, 1.)); C = olive * (1 + .25 * noise(P * 60, 3))[:, None]; C = C + (dark - C) * (.75 * smooth((N * up).sum(1), .55, .9) * (.6 + .4 * np.sign(np.sin(t * 95))))[:, None]; C = C + (pale_ - C) * smooth(-(N * up).sum(1), .35, .8)[:, None]; C = hair_ * (1 - g) + C * g
    fa = P[F]; w = np.zeros((len(P), len(b.at))); J = [b.p(f't0.{i}') for i in range(5)]; near_ = np.array([np.linalg.norm(P - q, axis=1) for q in J]).T; w5 = np.exp(-(near_ / .13) ** 2) + 1e-6; w5 /= w5.sum(1, keepdims=True); w5[t > run[-3]] = (0, 0, 0, 0, 1)
    for i in range(5): w[:, b.id[f't0.{i}']] = w5[:, i]
    f = F.ravel(); A = an[F]; A = A - np.round(A - A[:, :1]); b.bit(P[f], np.arange(len(f)).reshape(-1, 3), 'Scales', None, C[f], np.stack([A.ravel() * .24, t[f]], 1), N[f], weights=w[f]) # its own points: the pattern goes once around
    e = L[-1] + (L[-3] - L[-1]) * .47; dr = unit(L[-1] - L[-3]); sd = unit(np.cross(dr, (0, 0, 1.)))
    for m in (1, -1): b.eye('t0.4', e + sd * m * .0290 * s.h + (0, 0, .0135 * s.h), .0068, unit(sd * m + dr * .5 + (0, 0, .3)), .5, .25, mir=False, sides=10, rim=.1, rings=(0, .25, .45, .6, .9, 1.5))
    q = L[-1] + dr * .004 - (0, 0, .004); b.horn('t0.4', [q - dr * .01, q + dr * .045 + (0, 0, -.004)], [.0032, .0024], 'Skin', 5, 1, (.10, .012, .016), mir=False)
    for m in (1, -1): b.horn('t0.4', [q + dr * .044 + (0, 0, -.004), q + dr * .070 + sd * m * .014 + (0, 0, -.002)], [.0024, .0004], 'Skin', 4, 1, (.10, .012, .016), mir=False)
def chimera(name, warp=None, tris=7400, bake=False, out=None, goat='Beasts/Goat_1', horns=(.50, .46, .40), hide=(.34, .27, .205), at=(-.250, 1.265, .775), size=1.32, turn=(35, 0), shade={}, horn=1.):
    s = CHIM; b = Beast('lion', 'lizard', heads=3, row=CHIM_ROW); m = Mouth(b, s, LION_LIP, .54, i=1); hair = near('chimera', 'mane', s.place); k = s.h
    def guide(b):
        b.ball('body', s(0, .50, .60), np.array((.123, .262, .164)) * k, .1); b.ball('body', s(0, .98, .56), np.array((.14, .197, .197)) * k, .1); b.ball('body', s(0, 1.14, .46), np.array((.164, .115, .14)) * k, .1); tails(b, (.045, .036, .032, .030, .030))
        b.cone('n1.0', s(0, 1.10, .72), .197 * k, s(0, 1.20, .72), .205 * k, .1); b.cone('n1.1', s(0, 1.22, .70), .213 * k, s(0, 1.29, .72), .197 * k, .1); b.ball('n1.1', s(0, 1.27, .56), np.array((.14, .09, .13)) * k, .05); b.ball('head1', s(0, 1.37, .80), np.array((.13, .082, .164)) * k, .05); b.cone('head1', s(0, 1.42, .75), .094 * k, s(0, 1.52, .66), .049 * k, .05)
        legs(b, s, ((.10, 1.05, .58), .070), ((.095, .41, .60), .09))
    feet = [(s(x, 1.10, .035), .18, .72) for x in (.112, -.112)] + [(s(x, .38, .035), .17, .62) for x in (.106, -.106)]
    hang(b, 'chimera', s.place, tris, [(s(0, 1.47, .72), .235, .95), (s(.150, 1.35, .866), .105, .85), (s(-.150, 1.35, .866), .105, .85), (s(0, 1.20, .68), .48, .30), (s(0, .20, .36), .12, .5), *feet], guide=guide, jaw=m.jaw); m.weights(); b.region(np.minimum(hair(b.V), b.V[:, 1] - s(0, .55, 0)[1]), 'x@mane'); b.region(np.maximum(blob(b.V, s(0, 1.512, .600), np.array((.051, .044, .033)) * k), blob(b.V, s(.020, 1.548, .645), np.array((.030, .030, .021)) * k)), 'x@light'); m.inside()
    e = s(.0650, 1.4575, .783); b.eye('head1', e, .0195 * k / 1.22, (.42, 1, .02), .42, 1., rim=.30, rings=(0, .40, .48, .70, .80, 1.0, 1.7)); add(b, 'chimera', 'nose', s.place, 'SkinRough', 'head1', (.10, .055, .048)); add(b, 'chimera', 'claws', s.place, 'Horn', leg_of(b), claw_color)
    m.teeth((1.505, .028, .040, .0062), [(1.488, .034), (1.476, .038), (1.505, .009), (1.504, .018)], [(1.483, .032), (1.472, .036), (1.508, .007)]); m.tongue((1.45, 1.48, 1.51), .028, .0085)
    EYE, NOSE_TIP, EAR, CORNER, CHIN, HOLE = s(.066, 1.470, .783), s(0, 1.562, .690), s(.150, 1.350, .866), s(.06, 1.445, .617), s(0, 1.505, .572), s(.030, 1.555, .684)
    marks = dict(right=list(zip([(1.462, .783), (1.562, .690), (1.345, .866), (1.445, .617), (1.505, .572)], [EYE, NOSE_TIP, EAR, CORNER, CHIN])),
                 front=list(zip([(.182, .779), (.313, .779), (.2475, .688), (.095, .868), (.400, .868), (.2165, .686), (.2785, .686), (.2475, .560), (.2475, .617)], [EYE, left(EYE), NOSE_TIP, EAR, left(EAR), HOLE, left(HOLE), CHIN, s(0, 1.545, .627)])))
    f = Coat(b, 'lion', marks, 'Beasts_Chimera', light=dict(above=1.), elbow=s(0, 1.0, 0)[1], sheet=s, middle=dict(front=.2475, back=.2055, top=(.1385, 1.565, s.u0))); f.allow = lambda name, P: smooth(-P[:, 1], .1, .3) if name == 'back' else np.maximum(smooth(P[:, 1], .1, .25), P[:, 2] < .30 * k); f.lay(bake=bake, after=lambda C, P, N, h: soles(m.lips(C, P, h), P, N))
    bend(b, lambda P: P + np.array((.075 * k, 0, 0)) * (smooth(P[:, 1], s(0, 1.02, 0)[1], s(0, 1.36, 0)[1]) * smooth(P[:, 2], .34 * k, .62 * k))[:, None]) # the lion's head makes room for the goat's
    tree = BVHTree.FromPolygons([Vector(x) for x in b.V], [tuple(q) for q in b.F])
    for q in other_head(b, goat, s(*at), size, turn, dict(Beasts_ChimeraGoat=2560), dict(coat=hide, horn=horns, light=hide), end=s(-.03, 1.05, .60), thin=.46, horn=horn, own='Beasts_ChimeraGoat', bake=bake):
        d = np.array([.12 if x is None else x for x in (tree.find_nearest(Vector(p_), .12)[3] for p_ in q['P'])]) if 'Goat' in q['mat'] else None
        b.bit(q['P'], q['f'], q['mat'], None, q['C'] if d is None else (lambda g: q['C'] * g + np.array((.075, .055, .042)) * (1 - g))(smooth(d + .022 * noise(q['P'] * 45, 8), .004, .085)[:, None]), q['uv'], q['N'], q['node'], q['W'])
    snake(b, s); shades(b, f, shade)
    if warp: bend(b, lambda P: warp(P, s))
    b.write(out or 'Beasts/' + name)

def chimera_as(k, sag, tall):
    """The body k times as wide, legs and paws too; sag: how much deeper the belly hangs; tall: how much longer the legs are (both in heights)."""
    def go(P, s):
        h = s.h; P = P.copy(); u, v = P[:, 1] / h + s.u0, P[:, 2] / h; w = smooth(v, .30, .48) * (1 - smooth(u, .92, 1.10)) * smooth(u, .26, .34); P[:, 0] *= 1 + (k - 1) * w; P[:, 2] -= sag * h * bell(u, .72, .24) * (1 - smooth(v, .42, .64)) * smooth(v, .30, .36) * (u > .3)
        def f(Q):
            for c in ((.112, 1.10, .03), (.106, .38, .03)): Q = about(Q, s(*c), .10, .20, (1 + (k - 1) * .8, 1 + (k - 1) * .6, 1.))
            for x, y in ((.108, 1.05), (.105, .34)): q = smooth(Q[:, 2] / h, .08, .16) * (1 - smooth(Q[:, 2] / h, .28, .44)) * bell(Q[:, 1] / h + s.u0, y, .13); Q[:, 0] += (Q[:, 0] - x * h) * (k - 1) * 1.2 * q; Q[:, 1] += (Q[:, 1] - s(0, y, 0)[1]) * (k - 1) * .8 * q
            return Q
        P = both(P, f); P[:, 2] += tall * h * smooth(P[:, 2] / h, .06, .36) * (u > .27); return P
    return go

def of(kind, K): return lambda name, **q: feline(kind, name, K, **q)

MAKE = {
    'Chimera_1': (chimera, dict(bake=True)), 'Chimera_2': (chimera, dict(horn=1.38, hide=(.105, .080, .062), horns=(.17, .14, .11), warp=chimera_as(.86, -.028, .022), shade=dict(coat=(.72, .66, .60), mane=(.42, .40, .40)))), 'Chimera_3': (chimera, dict(horn=.62, hide=(.62, .57, .49), horns=(.62, .55, .42), warp=chimera_as(1.13, .026, -.012), shade=dict(coat=(1.12, 1.10, 1.12), mane=(1.25, 1.2, 1.1)))),
    'Lamassu_1': (lamassu, dict(bake=True)), 'Lamassu_2': (lamassu, dict(warp=lamassu_as(.87, .62, .80), face='HeadM_1', tone=(.50, .34, .24), shade=dict(coat=(.70, .62, .56), own=(.78, .66, .55)), wing=dict(seed=13, long=.92, deep=.92, tone=(.55, .75)))), 'Lamassu_3': (lamassu, dict(warp=lamassu_as(1.13, 1.18, 1.12), face='HeadM_3', tone=(.70, .53, .40), shade=dict(coat=(1.08, 1.06, 1.04), ownhair=(2.6, 2.7, 2.9)), wing=dict(seed=14, long=1.08, deep=1.12))),
    'Sphinx_1': (sphinx, dict(bake=True)), 'Sphinx_2': (sphinx, dict(warp=broad(1.10, SPHINX, 1.0), face='HeadF_5', tone=(.55, .39, .28), shade=dict(coat=(.74, .66, .58)), wing=dict(seed=10, long=1.05, deep=1.12))), 'Sphinx_3': (sphinx, dict(warp=broad(.89, SPHINX, 1.0), face='HeadF_2', tone=(.80, .64, .49), wing=dict(seed=11, long=.97, deep=.92, tipdark=.6))),
    'Manticore_1': (manticore, dict(bake=True)), 'Manticore_2': (manticore, dict(warp=manticore_lean, shade=dict(coat=(1.1, 1.0, .85), mane=(1.6, 1.35, 1.05)), wing=dict(seed=7, long=.9, scallop=.30, torn=.35))), 'Manticore_3': (manticore, dict(warp=manticore_old, shade=dict(coat=(.70, .60, .55), mane=(.45, .40, .40)), wing=dict(seed=8, deep=1.4, thick=1.1))),
    'Griffin_1': (griffin, dict(bake=True)), 'Griffin_2': (griffin, dict(warp=griffin_old, shade=dict(coat=(.68, .60, .54), wings=(.72, .68, .66)), wing=dict(seed=7, long=1.05, deep=1.10, slim=1.1, tipdark=.75))), 'Griffin_3': (griffin, dict(warp=griffin_slim, shade=dict(coat=(1.1, 1.12, 1.16)), wing=dict(seed=8, deep=.92, tipdark=.45))),
    'SabreCat_1': (of('sabrecat', SABRE), dict(bake=True)), 'SabreCat_2': (of('sabrecat', SABRE), dict(warp=sabre_young, shade=dict(coat=(1.1, 1.08, 1.12)))), 'SabreCat_3': (of('sabrecat', SABRE), dict(warp=sabre_old, shade=dict(coat=(.70, .61, .55)))),
    'Lynx_1': (of('lynx', LYNX), dict(bake=True)), 'Lynx_2': (of('lynx', LYNX), dict(warp=lynx_winter, shade=dict(coat=(.86, .92, 1.04)))), 'Lynx_3': (of('lynx', LYNX), dict(warp=lynx_lean, shade=dict(coat=(.78, .66, .55)))),
    'Cat_1': (cat, dict(bake=True)), 'Cat_2': (cat, dict(warp=cat_sleek, shade=dict(coat=(.72, .72, .77)))), 'Cat_3': (cat, dict(warp=cat_great, shade=dict(coat=(1.1, .92, .74)))),
    'Lion_1': (lion, dict(bake=True)), # as on the sheet
    'Lion_2': (lion, dict(warp=lion_young, shade=dict(mane=(1.7, 1.55, 1.3)))), 'Lion_3': (lion, dict(warp=lion_old, shade=dict(coat=(.80, .73, .67), mane=(.40, .36, .36)))),
}
def make(n, **k): f, q = MAKE[n]; f(n, **{**q, **k})

if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
