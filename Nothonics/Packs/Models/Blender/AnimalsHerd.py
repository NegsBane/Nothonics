"""Hoofed animals and the great tuskers: bl.sh AnimalsHerd.py [Boar_1 …]
Their shapes were sculpted in 3D Builds after the sheets (boar.png, cow.webp …) and are kept in Shapes/<kind>.npz; BeastShape.py puts them on bones of
their own size and lays the sheet's fur on them (BEASTS.md, "From a sculpture"; BeastBears.py is the pattern).
Places are written as on the sheet: x, u along the side view, v up, in parts of the animal's height; `Sheet` turns them into meters of the game.
Nodes that the game may hide: Horns, Tusks, Spines."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *

class Sheet:
    """s(x, u, v): meters. h: how high the animal of the sheet is (as the sculpture: 1000 h millimeters); u0: the middle of the sculpture on the side
    view; back: how far the sculpture is moved along the animal, in meters, so that the feet stand on their bones."""
    def __init__(s, h, u0, back=0.): s.h = h; s.u0 = u0; s.back = back; s.place = Place(1., (0, back, 0))
    def __call__(s, x, u, v): return np.array((x * s.h, (u - s.u0) * s.h + s.back, v * s.h))
    def y(s, u): return (u - s.u0) * s.h + s.back
    def u(s, y): return (y - s.back) / s.h + s.u0
left = lambda p: np.asarray(p) * (-1, 1, 1)
bell = lambda x, at, wide: np.exp(-((x - at) / wide) ** 2)
def unfold(b):
    """Taking triangles away leaves a few that stand across the skin, seen as dark scratches: such a one and the neighbor at its longest edge get the other diagonal."""
    N = b.soft(2); n = 0
    def way(t): x = np.cross(b.V[t[1]] - b.V[t[0]], b.V[t[2]] - b.V[t[0]]); return x @ unit(N[list(t)].sum(0)) / max(np.linalg.norm(x), 1e-12)
    for _ in range(6):
        E = {frozenset((t[k], t[k - 2])): [] for t in b.F for k in range(3)}
        for i, t in enumerate(b.F):
            for k in range(3): E[frozenset((t[k], t[k - 2]))].append(i)
        done, before = set(), n
        for i in range(len(b.F)):
            t = b.F[i]; w = way(t)
            if w > .35 or i in done: continue
            for k in sorted(range(3), key=lambda k: -np.linalg.norm(b.V[t[k]] - b.V[t[k - 2]])):
                p, q, r = t[k], t[k - 2], t[k - 1]; two = E[frozenset((p, q))] # the edge p q, and the corner r across from it
                if len(two) != 2: continue
                j = two[0] if two[1] == i else two[1]; d = [x for x in b.F[j] if x != p and x != q]
                if j in done or len(d) != 1 or d[0] == r or frozenset((r, d[0])) in E: continue
                A, B = (p, d[0], r), (d[0], q, r); f = [(A, B), (A[::-1], B[::-1])][int([t[0], t[1], t[2]] in ([q, p, r], [p, r, q], [r, q, p]))]
                if min(way(f[0]), way(f[1])) > max(min(w, way(b.F[j])) + .15, .5): b.F[i], b.F[j] = f; done |= {i, j}; n += 1; break
        if n == before: break
    b.find(); print(f'## {n} folded faces turned')
hang_ = hang
def hang(b, *a, **k): hang_(b, *a, **k); unfold(b)
def about(P, c, r, to, k):
    """Everything around c, within r, k times as large (a number or one for each direction); it fades out until to."""
    c = np.array(c, float); w = (1 - smooth(np.linalg.norm(P - c, axis=1), r, to))[:, None]; return P + (P - c) * (np.array(k, float) - 1) * w
def moved(P, c, r, to, by): w = (1 - smooth(np.linalg.norm(P - np.array(c), axis=1), r, to))[:, None]; return P + np.array(by) * w
def both(P, f): return np.where(P[:, :1] >= 0, f(P), f(P * (-1, 1, 1)) * (-1, 1, 1)) # f: for the right half
def leg_of(c): return ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot'
def legs(b, s, fore, hind, r=(.075, .055, .045)):
    """Guides for the legs. fore, hind: (place of the shoulder or hip, its radii), and the places of knee and fetlock. r: around the upper leg, the lower leg, the foot, in heights."""
    for e, (hip, wide, knee, foot, toe) in (('Fr', fore), ('Br', hind)):
        k, f = s(*knee), s(*foot); b.ball(e + '.hip', s(*hip), np.array(wide) * s.h, .05, mir=True); b.cone(e + '.hip', s(*hip), r[0] * 1.2 * s.h, k, r[0] * s.h, .05, mir=True); b.cone(e + '.knee', k, r[0] * .95 * s.h, f, r[1] * s.h, .05, mir=True); b.cone(e + '.foot', f, r[2] * s.h, s(*toe), r[2] * .9 * s.h, .04, mir=True)
def tail(b, s, line):
    """Guides along a tail: (u, v, radius) for each of its bones."""
    J = [k for k in b.id if k.startswith('t0.')]; P = [(s(0, u, v), r * s.h) for u, v, r in line]
    if len(J) == 2: P = [P[0], P[len(P) // 2], P[-1]]; b.cone(J[0], *P[0], *P[1], .02); b.cone(J[1], *P[1], *P[2], .02); return
    for i in range(len(J) - 1): b.cone(J[i], *P[i], *P[i + 1], .02)
    b.ball(J[-1], *P[-1])
class Mouth:
    """line: (u, v) from its corner to beyond the nose, as in the sculpture; low: the lowest place that the jaw moves; fade: how far behind the corner; front: nothing before this u is jaw (a trunk hangs there)."""
    def __init__(s, b, sheet, line, low, fade=.07, open=22, front=None):
        s.b = b; s.s = sheet; s.front = 9. if front is None else sheet.y(front); s.y, s.z = sheet.y(np.array(line)[:, 0]), np.array(line)[:, 1] * sheet.h; s.corner = s.y[0]; lo = low * sheet.h; f = fade * sheet.h; s.at = lambda y: np.interp(y, s.y, s.z)
        def share(P): y, z = P[:, 1], P[:, 2]; k = np.where(y > s.corner, 1. * (z < s.at(y)), smooth(s.at(np.full(len(y), s.corner)) + (s.corner - y) * .35 - z, -.012, .035)); return smooth(y, s.corner - f, s.corner + .004) * k * smooth(z, lo - .02 * sheet.h, lo) * (1. if front is None else 1. * (y < sheet.y(front)))
        s.jaw = (b.p('jaw0'), share, open)
    def weights(s):
        """The jaw's share of the weights, taken from the head and the neck."""
        b = s.b; H, J, N = b.id['head0'], b.id['jaw0'], b.id[f'n0.{b.necks - 1}']; j = b.jaw; W = b.W.copy(); t = W[:, H] + W[:, N] * j; W[:, J] = t * j; W[:, N] *= 1 - j; W[:, H] *= 1 - j; b.W = W / W.sum(1, keepdims=True)
    def inside(s, color=(.42, .15, .13)):
        """The two inner sides of the slit: a surface of their own, red, darker towards the throat."""
        b = s.b; A = b.V[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); slope = np.interp(A[..., 1].mean(1), (s.y[1:] + s.y[:-1]) / 2, np.diff(s.z) / np.diff(s.y)); flat = np.abs(fn[:, 2] - fn[:, 1] * slope) / np.hypot(1, slope)
        m = (np.abs(A[..., 2] - s.at(A[..., 1])).max(1) < .0050) & (A[..., 1].min(1) > s.corner - .012) & (A[..., 1].max(1) < s.front) & (flat > .6); i, k = np.unique(b.F[m], return_inverse=True)
        b.bit(b.V[i], k.reshape(-1, 3), 'Skin', color=np.array(color) * (.35 + .65 * smooth(b.V[i][:, 1], s.corner, s.corner + .06 * s.s.h))[:, None], weights=b.W[i], ao=False); b.F, b.fmat = b.F[~m], b.fmat[~m]; b.find()
    def teeth(s, u, x, long, r, up=None, n=3):
        """The cutting teeth of the lower jaw: n on each side of the middle, in a flat row at u, out to x. up: the same above ((u, x, long, r)), for swine and the like."""
        h = s.s.h
        for bone, d, q in (('jaw0', 1, (u, x, long, r)), ('head0', -1, up)):
            if q: U, X, L, r_ = q; fangs(s.b, bone, [((w * X * h, s.s.y(U - .010 * w * w), s.at(s.s.y(U)) - d * .005), (w * X * h, s.s.y(U - .010 * w * w) + .002, s.at(s.s.y(U)) + d * L * h), r_ * h) for w in (np.arange(n) + .5) / n], (.86, .80, .64), sides=4, straight=True)
    def tongue(s, u, wide, thick): z = lambda q: s.at(s.s.y(q)); tongue(s.b, 'jaw0', (0, s.s.y(u[0]), z(u[0]) - .004), (0, s.s.y(u[1]), z(u[1]) + .002), (0, s.s.y(u[2]), z(u[2]) + .001), wide * s.s.h, thick * s.s.h)
    def lips(s, C, P, h, color=(.030, .022, .018), thin=.0024, soft=.0026): d = np.abs(P[:, 2] - s.at(P[:, 1])); k = (P[:, 1] > s.corner - .004) * (P[:, 1] < s.front) * (h > .5) * (1 - smooth(d, thin, thin + soft)); return C * (1 - k)[:, None] + np.array(color) * k[:, None]
def over(C, k, with_): k = np.clip(k, 0, 1)[:, None]; return C * (1 - k) + with_ * k
def spot(s, P, at, r):
    """1 in an ellipse of the side view: at = (u, v), r = (along, up), in heights; soft at its rim."""
    return 1 - smooth(np.hypot((s.u(P[:, 1]) - at[0]) / r[0], (P[:, 2] / s.h - at[1]) / r[1]), .8, 1.15)
def brush(b, s, line, long, wide, n, mat='Beasts_Fur@spines', node='Spines', rows=(-.026, -.013, 0, .013, .026), up=.8, back=1.2, seed=3, root=.55, tip=1.05, strips=(4, 5, 6, 7), color=None):
    """Bristles that stand up along the back: line (u, v) in heights, seen from the side as a rough edge, and thin from the front."""
    q = np.random.RandomState(seed); a = np.array(line, float); t = np.linspace(a[0, 0], a[-1, 0], n); P = []; N = []; D = []; L = []
    for i, u in enumerate(t):
        for x in rows: v = np.interp(u, a[:, 0], a[:, 1]); P.append(s(x + q.uniform(-.004, .004), u + q.uniform(-.006, .006), v)); N.append((1. if (i + len(P)) % 2 else -1., 0, .15)); D.append((x * 12 + q.uniform(-.1, .1), -back, up)); e = (u - t[0]) / (t[-1] - t[0]); L.append((1 - 9 * abs(x)) * long * s.h * (.45 + .55 * math.sin(math.pi * min(1, max(0, e)) ** .8) ** .7))
    P = np.array(P)
    for i, p in enumerate(P): h = b.tree.ray_cast(Vector((p[0], p[1], p[2] + .1)), Vector((0, 0, -1)), .4); P[i, 2] = h[0].z - .004 if h[0] is not None else p[2] # rooted in the skin
    b.locks(P, np.array(N), np.array(D), np.array(L), wide * s.h, mat, 2, .25, strips, root, tip, color, lift=0., taper=.8, node=node, seed=seed, jitter=.18)
def horns(b, kind, s, name, mat, node, color=(1, 1, 1), grow=None, bone='head0'):
    """A part of the sculpture that the game may color or hide: horns, tusks. grow: (the root on the right side, how many times as large)."""
    n = len(b.bits); add(b, kind, name, s.place, mat, bone, color)
    wrap(b, n)
    for q in b.bits[n:]:
        q['node'] = node
        if grow: c = np.array(grow[0]) * (np.sign(q['V'][:, 0].mean()), 1, 1); q['V'] = c + (q['V'] - c) * grow[1]
def wrap(b, n, k=6.):
    """Texture places for the bits from number n on that are stretched nowhere, whichever way their sides look."""
    for q in b.bits[n:]: V = q['V']; q['UV'] = np.stack([V[:, 0] + .8 * V[:, 2], V[:, 1] + .6 * V[:, 2]], 1) * k
def around(b, n, s, line, k=6.):
    """Texture places for tusks: around and along their middle line, (x, u, v) …, on the right side; each triangle has points of its own, so that nothing is squeezed where the circle closes."""
    L = np.array([tuple(q) for q in curve([s(*p) for p in line], 6)]); T = unit(np.gradient(L, axis=0)); run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))])
    for q in b.bits[n:]:
        i = q['F'].ravel(); V = q['V'][i]; P = V * (np.sign(q['V'][:, 0].mean()), 1, 1); j = np.linalg.norm(P[:, None] - L[None], axis=2).argmin(1); d = P - L[j]; t = T[j]; a1 = unit(np.cross(t, (.3, .1, 1.))); a2 = np.cross(t, a1); an = np.arctan2((d * a2).sum(1), (d * a1).sum(1)).reshape(-1, 3)
        an = an - np.round((an - an[:, :1]) / math.tau) * math.tau; q['UV'] = np.stack([an.ravel() * .055 * k, (run[j] + (d * t).sum(1)) * k], 1); q['V'], q['N'], q['F'] = V, q['N'][i], np.arange(len(i)).reshape(-1, 3); q['C'] = np.asarray(q['C'])[i] if np.ndim(q['C']) == 2 else q['C']
def lit_hair(b, m, low, axis=None):
    """Thin tips of hair (m) are not in shadow: the rays start inside of them; nor do they look down at the ground. axis: (y, z): below z all looks away from a line at y. m: of places; low: the least light there."""
    old = b.shadow
    def shadow(*a): old(*a); w = m(b.V); b.N[w] = unit(np.stack([b.N[w, 0], b.N[w, 1], np.maximum(b.N[w, 2], -.25)], 1)); w_ = w & (b.V[:, 2] < axis[1]) if axis else None; b.N = b.N if axis is None else np.where(w_[:, None], unit(b.V * (1, 1, 0) - (0, axis[0], .004)), b.N); b.shade = np.where(w, np.maximum(b.shade, low), b.shade)
    b.shadow = shadow
def islands(f, b, most=16):
    """A few faces that look another way than all around them (a fold, the brow, the hip bone) would get their colors from another view, as a dark scratch: they join their neighbors."""
    name = np.array([f'{p} {w}' for p, w in zip(f.part, f.way)]); E = {}
    for i, t in enumerate(b.F):
        for k in range(3): E.setdefault((min(t[k], t[k - 2]), max(t[k], t[k - 2])), []).append(i)
    N = [[] for _ in b.F]
    for q in E.values():
        for i in q: N[i] += [j for j in q if j != i]
    seen = np.zeros(len(b.F), bool); way = f.way.copy(); n = 0
    for i in range(len(b.F)):
        if seen[i]: continue
        group, seen[i], k = [i], True, 0
        while k < len(group):
            for j in N[group[k]]:
                if not seen[j] and name[j] == name[i]: seen[j] = True; group.append(j)
            k += 1
        if len(group) > most: continue
        near = [f.way[j] for g in group for j in N[g] if f.part[j] == f.part[i] and name[j] != name[i]]
        if near: way[group] = max(set(near), key=near.count); n += 1
    f.way = way; print(f'## {n} islands joined'); return f
def eyes_above(s, e, r=.055): return lambda P: 1 - (1 - smooth(np.linalg.norm(P - e, axis=1), r * .6, r)) # the view from above shows the eyes as dark lines
def hoofs(b, kind, s, color=(.10, .085, .075)):
    """The hooves, darker at the ground; dewclaws (loose pieces that do not touch it) are darker altogether."""
    n = len(b.bits); add(b, kind, 'hooves', s.place, 'Horn', leg_of, lambda P: np.array(color) * ((.62 + .5 * smooth(P[:, 2], .0, .05 * s.h)) * (.62 if P[:, 2].min() > .006 * s.h else 1.))[:, None]); wrap(b, n); b.find()
    for q in b.bits[n:]: # they move with the skin they sit in; bound to the foot alone they come loose at every step
        if q['V'][:, 2].min() > .006 * s.h: q['W'] = np.tile(np.mean([b.W[i] for _, i, _ in b.kd.find_n(Vector(q['V'].mean(0)), 4)], 0), (len(q['V']), 1))
def dyed(f, P, s, shift, color):
    """The hair of another place of the side view (shift: along, up) in one color: to paint something out."""
    c = f.fits['right'].look(P + (0, shift[0] * s.h, shift[1] * s.h), None, np.zeros(len(P))); l = c.mean(1, keepdims=True); return np.array(color) * (.30 + .70 * l / max(np.median(l), 1e-4))
def faced(f, C, P, N, h, a=.12, b=.42):
    """What looks ahead on the head takes the front view alone: where a face has patches, the views from two sides do not quite agree."""
    F = f.fits['front']; return over(C, smooth(N[:, 1], a, b) * smooth(h, .6, .9) * np.clip(F.inside(P, h), 0, 1), F.look(P, None, h) * f.front)
def exact(f, s, marks):
    """The sculpture was made in the places of the side view, so that view lies on the model exactly, not by the middle of the outlines (the sheet's far legs pull that away)."""
    q = f.fits['right']; q.k = q.v.unit / s.h; q.lo = q.top = 0.; q.x0 = (s.u0 - s.back / s.h) * q.v.unit; q.y0 = q.v.h - 1.
    y, x = q.place(np.array([m[1] for m in marks['right']], float)); g = np.array([(m[0][0] * q.v.unit, q.v.h - 1 - m[0][1] * q.v.unit) for m in marks['right']]); A = np.stack([x, y, np.ones(len(x))], 1); q.aff = np.linalg.lstsq(A, g, rcond=None)[0]; print(f'## laid on exactly; the head moves by {np.linalg.norm(A @ q.aff - np.stack([x, y], 1), axis=1).max() / q.v.unit:.3f} heights'); return f
def exact_top(f, s, long):
    """The same for the view from above, whose unit is the length of the animal: long: that length, in heights of the side view."""
    q = f.fits['top']; q.k = q.v.unit / (long * s.h); q.lo = q.top = 0.; q.x0 = q.v.w / 2.; q.y0 = q.v.h - 1. - (s.u0 - s.back / s.h) / long * q.v.unit; return f
def side_look(f, P, s, along=0., up=0., head=None): return f.fits['right'].look(P + (0, along * s.h, up * s.h), None, np.zeros(len(P)) if head is None else head)
def socks(f, C, P, N, s, h, top, up=.09):
    """The hooves of the sheet are not on the skin of the model: up to that height the hair of the leg above them."""
    return over(C, smooth(-P[:, 2], -top * s.h, -(top - .03) * s.h) * (h < .1), side_look(f, P, s, 0, up) * .92)
def behind(f, C, P, N, s, to, low=.2, high=.8, by=.05):
    """Between rump and tail the side view shows paper: hair from a little farther in, up to u = to."""
    k = smooth(-P[:, 1], -s.y(to + .015), -s.y(to - .015)) * smooth(np.abs(P[:, 0]), .030 * s.h, .045 * s.h) * smooth(np.abs(N[:, 0]), .15, .4) * (P[:, 2] > low * s.h) * (P[:, 2] < high * s.h); return over(C, k, side_look(f, P, s, by))
def mirrored(f, C, P, N, s, u0, low, high=2., x0=.03, wide=.03):
    """Where the side view shows the root of the tail on the rump: hide from in front of it, mirrored at u0, on the skin between low and high."""
    u, v, x = s.u(P[:, 1]), P[:, 2] / s.h, np.abs(P[:, 0]) / s.h; k = smooth(-u, -u0, wide - u0) * smooth(v, low - .03, low) * smooth(-v, -high - .02, -high) * smooth(x, x0, x0 + .02) * (1 - smooth(-N[:, 1], .80, .95)); Q = P.copy(); Q[:, 1] = 2 * s.y(u0) - P[:, 1]; return over(C, k, f.fits['right'].look(Q, None, np.zeros(len(P))))
def shin(f, C, P, s, h, u0, low=.08, high=.23):
    """The front edge of the near hind leg, where the model is a little wider than the sheet's: mirrored at u0."""
    u, v = s.u(P[:, 1]), P[:, 2] / s.h; Q = P.copy(); Q[:, 1] = 2 * s.y(u0) - P[:, 1]; return over(C, smooth(u, u0 - .010, u0) * (u < .45) * (h < .1) * smooth(v, low - .02, low) * smooth(-v, -high - .02, -high), side_look(f, Q, s))
def curled(Q, o, d, to, long, ear):
    """Bends an ear without folding its two sides into each other: from o, where it points along d, until it points to `to`, within that length. ear: how much each place is ear."""
    d, to = unit(d), unit(to); ax = unit(np.cross(d, to)); n = np.cross(ax, d); A = math.acos(d @ to); g = np.linspace(0, 1, 400) * .5; a = A * smooth(g, 0, long); dg = g[1]; cx, cn = np.concatenate([[0], np.cumsum(np.cos(a[:-1]) * dg)]), np.concatenate([[0], np.cumsum(np.sin(a[:-1]) * dg)])
    q = Q - o; t, m, p = q @ d, q @ n, q @ ax; at = np.interp(t, g, a); c, w = np.cos(at), np.sin(at); W = o + np.outer(np.interp(t, g, cx) - m * w, d) + np.outer(np.interp(t, g, cn) + m * c, n) + np.outer(p, ax); k = (t > 0) * smooth(ear(Q), .1, .6); return Q + (W - Q) * k[:, None]
def throat(f, C, P, N, s, h, low, high, u, color, shift=(-.30, 0.)):
    """In front of the throat the front view shows the face: hair of the flank there instead, in that color."""
    k = smooth(1 - h, .3, .7) * smooth(N[:, 1] - .4 * N[:, 2], .15, .45) * smooth(P[:, 1], s.y(u - .05), s.y(u)) * smooth(P[:, 2], (low - .03) * s.h, low * s.h) * smooth(-P[:, 2], -high * s.h, -(high - .10) * s.h); return over(C, k, dyed(f, P, s, shift, color))
def calm(f, C, P, N, s, low, wide=.10, fold=None):
    """Where rump and breast turn under between the legs, no view of the sheet shows skin, and what is laid there smears: hair from higher up on the same view
    instead. low: below this height, in heights; fold: the lowest place where the front view shows the breast."""
    for d, view, light in ((-1, 'back', f.back), (1, 'front', f.front)):
        k = smooth(N[:, 1] * d, .02, .30) * smooth(-P[:, 2], -(low + .05) * s.h, -low * s.h) * smooth(-np.abs(P[:, 0]), -(wide + .04) * s.h, -wide * s.h) * (P[:, 2] > .2 * s.h) * (np.sign(P[:, 1]) == d); Q = P.copy(); Q[:, 0] = np.abs(P[:, 0]) * .8 + .115 * s.h; Q[:, 2] = P[:, 2] + .14 * s.h
        if d > 0: Q[:, 0] = P[:, 0] * .7; z = (fold or low) * s.h; Q[:, 2] = z + np.abs(P[:, 2] - z)
        C = over(C, k, f.fits[view].look(Q * (d, 1, 1), None, np.zeros(len(P))) * light * .8)
    return C

# ---------------------------------------------------------------- the boar
BOAR = Sheet(.96, .56, -.036); BOAR_ROW = dict(leg=.517, body=.142, chest=.27, length=.665, neck=.165, rise=-.05, skull=.22, limb=.08, tail=.40, drop=-2.4, sinks=0.)
BOAR_LIP = [(1.288, .566), (1.33, .538), (1.37, .510), (1.41, .474), (1.47, .440)]
def boar(name, warp=None, tusk=1., tris=11500, bake=False, out=None, crest=.085, dense=22):
    s = BOAR; b = Beast('boar', 'stub', squat=True, row=BOAR_ROW); m = Mouth(b, s, BOAR_LIP, .43)
    def guide(b):
        b.ball('body', s(0, .33, .62), (.24, .28, .26), .1); b.ball('body', s(0, .66, .62), (.25, .24, .28), .1); b.ball('body', s(0, .90, .62), (.23, .14, .28), .1); tail(b, s, [(.135, .705, .04), (.065, .575, .028), (.03, .435, .025)])
        b.cone('n0.0', s(0, .98, .70), .22, s(0, 1.06, .70), .20, .08); b.cone('n0.1', s(0, 1.08, .70), .20, s(0, 1.15, .70), .17, .08); b.ball('head0', s(0, 1.21, .70), (.14, .08, .17), .05); b.cone('head0', s(0, 1.27, .62), .10, s(0, 1.45, .51), .055, .05); b.cone('head0', s(.12, 1.148, .80), .05, s(.20, 1.148, .92), .04, .02, mir=True)
        legs(b, s, ((.16, .885, .56), (.09, .13, .20), (.13, .912, .27), (.125, .945, .085), (.125, 1.04, .03)), ((.14, .265, .56), (.10, .13, .20), (.13, .215, .30), (.125, .19, .085), (.125, .28, .03)))
    feet = [(s(x, u, .04), .13, .55) for x in (.125, -.125) for u in (1.0, .24)]; ear = s(.165, 1.148, .87)
    hang(b, 'boar', s.place, tris, [(s(0, 1.33, .62), .24, .93), (ear, .12, .9), (left(ear), .12, .9), *feet], soft=.05, guide=guide, jaw=m.jaw); m.weights(); m.inside()
    e = s(.0762, 1.272, .711); b.eye('head0', e, .0156, (.85, 1, .03), .40, 1., rim=.6); hoofs(b, 'boar', s, (.068, .058, .052)); horns(b, 'boar', s, 'tusks', 'Bone', 'Tusks', grow=(s(.058, 1.332, .525), tusk), bone='jaw0')
    m.teeth(1.385, .022, .014, .006); m.tongue((1.31, 1.36, 1.402), .020, .009)
    EYE, SNOUT, EAR, CORNER, CHIN = s(.080, 1.267, .711), s(0, 1.485, .53), s(.172, 1.150, .868), s(.05, 1.288, .566), s(0, 1.40, .462)
    marks = dict(right=[((1.262, .711), EYE), ((1.488, .532), SNOUT), ((1.150, .868), EAR), ((1.288, .566), CORNER), ((1.40, .462), CHIN)],
                 front=[((.208, .701), EYE), ((.372, .701), left(EYE)), ((.29, .555), s(0, 1.478, .548)), ((.125, .858), EAR), ((.455, .858), left(EAR)), ((.264, .497), s(.026, 1.47, .505)), ((.316, .497), s(-.026, 1.47, .505)), ((.29, .448), s(0, 1.437, .462))])
    def after(C, P, N, h): # the tusk and the hooves of the sheet are parts of their own here: skin from beside them in their place
        C = over(C, spot(s, P, (1.340, .550), (.046, .066)) * (h > .4), dyed(f, P, s, (-.22, .06), (.062, .047, .037))); C = over(C, smooth(-N[:, 2], .30, .65) * smooth(P[:, 1], s.y(1.24), s.y(1.32)) * (h > .5) * smooth(-P[:, 2], -.53 * s.h, -.50 * s.h), dyed(f, P, s, (-.20, .10), (.050, .039, .032))); low = smooth(-P[:, 2], -.105 * s.h, -.07 * s.h) * (h < .1); C = calm(f, C, P, N, s, .40, .06, fold=.375); C = rim(C, P, e, .0158); u, v = s.u(P[:, 1]), P[:, 2] / s.h; Q = P.copy(); Q[:, 2] = (.90 - v) * s.h; C = over(C, smooth(-v, -.465, -.435) * smooth(v, .28, .31) * smooth(u, .345, .375) * smooth(-u, -.790, -.760) * (h < .3), side_look(f, Q, s) * (1 - .25 * smooth(-v, -.44, -.36))[:, None]); C = over(C, (1 - smooth(np.hypot((P[:, 0] / s.h - .100) / .046, (P[:, 2] / s.h - .548) / .066), .75, 1.15)) * smooth(P[:, 1], s.y(1.12), s.y(1.17)) * smooth(-P[:, 1], -s.y(1.325), -s.y(1.30)) * (h > .3), dyed(f, P, s, (-.12, .03), (.125, .096, .070))); return m.lips(over(C, low * .85, np.array((.052, .036, .027))), P, h)
    f = exact(Fur(b, 'boar', marks, 'Beasts_Boar'), s, marks); f.power = 7.; f.lay(bake=bake, after=after, high=.56, top=3.5, at=88, face=1.15, own='76543f', deep=1.1, bumps=2.4, crisp=.75); brush(b, s, [(.58, .90), (.72, .918), (.86, .945), (1.0, .935), (1.12, .895), (1.17, .87)], crest, .050, dense)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)

def boar_old(P):
    """A heavy old male: high in the shoulders, thick in the neck, a great head on a rump that falls away."""
    P = P.copy(); s = BOAR; up = smooth(P[:, 2], .45, .85); y = P[:, 1]; P[:, 2] += up * (.045 * bell(y, s.y(.92), .20) - .030 * bell(y, s.y(.30), .20)); P[:, 0] *= 1 + smooth(P[:, 2], .25, .5) * (.10 * bell(y, s.y(.92), .26) - .03 * bell(y, s.y(.30), .2)); return about(P, s(0, 1.22, .66), .20, .42, (1.09, 1.05, 1.07))
def boar_young(P):
    """Lean and leggy: a flat back, a tucked belly, a narrow head with a long snout and large ears."""
    P = P.copy(); s = BOAR; y = P[:, 1]; mid = bell(y, s.y(.60), .24); P[:, 2] += .045 * mid * smooth(-P[:, 2], -.62, -.36) - .035 * smooth(P[:, 2], .60, .90) * bell(y, s.y(.90), .22); P[:, 0] *= 1 - .13 * smooth(P[:, 2], .30, .50) * (1 - .4 * smooth(y, s.y(1.10), s.y(1.2)))
    P[:, 1] += .035 * smooth(y, s.y(1.27), s.y(1.46)); return both(P, lambda Q: about(Q, s(.150, 1.148, .84), .06, .13, 1.13))

# ---------------------------------------------------------------- the cow
def rim(C, P, e, r, color=(.030, .023, .019), wide=2.): d = np.linalg.norm(P - e, axis=1) / r; return over(C, (1 - smooth(d, 1.2, wide)) * (1 - smooth((P[:, 2] - e[2]) / r, .9, 1.25)) * .92, np.array(color)) # dark around the eye: what the sheet has painted there lies a little beside the ball
def horn_color(tip, base=(.52, .43, .31), dark=(.10, .08, .065), axis=2, to=None):
    """Horn that darkens towards its tip: tip, to: from where to where along axis, in meters."""
    return lambda P: np.array(base) + (np.array(dark) - np.array(base)) * smooth(np.abs(P[:, axis]), tip, to)[:, None]
def lit_alike(f, front=1., back=1., above=1.): f.same = lambda: None; f.front, f.back, f.above = front, back, above; return f # for patched animals: what the views see at one place cannot be compared
COW = Sheet(1.12, .575); COW_ROW = dict(leg=.733, body=.1226, chest=.15, length=.838, neck=.376, rise=.076, skull=.25, muzzle=.27, limb=.11, tail=.69, drop=-4.1, sinks=0.)
COW_LIP = [(1.452, .654), (1.49, .645), (1.53, .640), (1.60, .638)]
def cow(name, warp=None, tris=9500, bake=False, out=None, horn=1.):
    s = COW; b = Beast('boar', 'tuft', row=COW_ROW); m = Mouth(b, s, COW_LIP, .60, fade=.10, open=20)
    def guide(b):
        b.ball('body', s(0, .33, .65), (.22, .30, .25), .1); b.ball('body', s(0, .64, .60), (.24, .25, .29), .1); b.ball('body', s(0, .92, .60), (.19, .18, .29), .1); b.ball('body', s(0, .30, .42), (.10, .12, .10), .05); tail(b, s, [(.12, .83, .035), (.05, .78, .025), (.037, .62, .02), (.038, .45, .02), (.028, .28, .03)])
        b.cone('n0.0', s(0, 1.02, .68), .20, s(0, 1.12, .72), .15, .08); b.cone('n0.1', s(0, 1.14, .73), .14, s(0, 1.24, .77), .11, .08); b.ball('head0', s(0, 1.34, .82), (.10, .09, .13), .05); b.cone('head0', s(0, 1.36, .76), .10, s(0, 1.51, .68), .055, .05); b.cone('head0', s(.08, 1.305, .87), .04, s(.20, 1.29, .87), .05, .02, mir=True); b.ball('head0', s(0, 1.35, .92), (.10, .05, .05), .02)
        legs(b, s, ((.105, .955, .60), (.055, .09, .20), (.100, .95, .36), (.098, .965, .085), (.098, 1.0, .03)), ((.115, .215, .62), (.07, .10, .18), (.118, .165, .36), (.115, .16, .085), (.115, .20, .03)), (.055, .038, .035))
    feet = [(s(x, u, .035), .11, .55) for x, u in ((.098, .99), (-.098, .99), (.115, .19), (-.115, .19))]; ear = s(.15, 1.30, .87)
    hang(b, 'cow', s.place, tris, [(s(0, 1.43, .76), .22, .93), (ear, .10, .8), (left(ear), .10, .8), *feet], soft=.05, guide=guide, jaw=m.jaw); m.weights(); m.inside()
    e = s(.0762, 1.401, .812); b.eye('head0', e, .0172, (1, .55, .02), .62, 1.7, rim=.35); hoofs(b, 'cow', s); horns(b, 'cow', s, 'horns', 'Horn@horn', 'Horns', horn_color(1.00, (.80, .74, .62), (.14, .12, .10), to=1.10), grow=(s(.055, 1.342, .918), horn))
    m.teeth(1.522, .026, .010, .0055, n=4); m.tongue((1.46, 1.49, 1.52), .026, .008)
    EYE, NOSE, EAR, CORNER, CHIN, HOLE = s(.082, 1.401, .812), s(0, 1.556, .685), s(.15, 1.30, .87), s(.05, 1.452, .654), s(0, 1.50, .624), s(.035, 1.548, .686)
    marks = dict(right=[((1.399, .812), EYE), ((1.560, .685), NOSE), ((1.272, .870), EAR), ((1.455, .654), CORNER), ((1.50, .619), CHIN)],
                 front=[((.166, .811), EYE), ((.334, .811), left(EYE)), ((.25, .672), s(0, 1.552, .690)), ((.080, .862), EAR), ((.420, .862), left(EAR)), ((.215, .660), HOLE), ((.285, .660), left(HOLE)), ((.25, .600), CHIN), ((.25, .958), s(0, 1.355, .960))])
    def after(C, P, N, h): low = smooth(-P[:, 2], -.080 * s.h, -.050 * s.h) * (h < .1); C = rim(faced(f, C, P, N, h), P, s(.066, 1.427, .815), .016, (.026, .025, .025), 2.1); C = over(C, smooth(-s.u(P[:, 1]), -.185, -.165) * smooth(P[:, 2], .765 * s.h, .785 * s.h) * (h < .1), f.fits['back'].look(P * (-1, 1, 1) - (0, 0, .075 * s.h), None, np.zeros(len(P))) * f.back); C = calm(f, C, P, N, s, .34, .035, fold=.36); C = over(C, low * .9, np.array((.42, .36, .30))); return m.lips(rim(C, P, e, .0185, wide=1.7), P, h, (.10, .07, .06))
    f = exact_top(exact(lit_alike(Fur(b, 'cow', marks, 'Beasts_Cow')), s, marks), s, 1.57); f.under = (.012, .10); f.power = 30.; f.allow_top = lambda P: smooth(P[:, 1], s.y(.17), s.y(.21)); f.lay(bake=bake, after=after, high=.90, top=1.7, at=80, lit=.15, face=.3, deep=1.75)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)

def cow_beef(P):
    """Broad and deep, on short legs, with a thick neck and a small udder."""
    P = P.copy(); s = COW; y = P[:, 1]; up = smooth(P[:, 2], .30, .55); P[:, 0] *= 1 + .11 * up * (1 - smooth(y, s.y(1.15), s.y(1.28))); P[:, 2] += .025 * up * bell(y, s.y(1.0), .25) - .030 * bell(y, s.y(.70), .30) * smooth(-P[:, 2], -.62, -.40) * smooth(P[:, 2], .30, .36); P[:, 2] -= .030 * smooth(P[:, 2], .12, .50)
    P = about(P, s(0, .30, .45), .13, .24, (.62, .75, .66)); return about(P, s(0, 1.40, .78), .18, .36, (1.12, 1.0, 1.04))
def cow_small(P):
    """Fine-boned: a lean body with sharp hips, a short dished face, large ears."""
    P = P.copy(); s = COW; y = P[:, 1]; up = smooth(P[:, 2], .25, .50); P[:, 0] *= 1 - .12 * up * (1 - smooth(y, s.y(1.15), s.y(1.28))); P[:, 2] += .035 * bell(y, s.y(.66), .28) * smooth(-P[:, 2], -.62, -.38) - .02 * bell(y, s.y(.62), .22) * smooth(P[:, 2], .80, .95)
    P[:, 1] -= .030 * smooth(y, s.y(1.40), s.y(1.55)); P[:, 2] -= .012 * bell(y, s.y(1.46), .05) * smooth(P[:, 2], .82, .90); return both(P, lambda Q: about(Q, s(.15, 1.30, .87), .09, .16, 1.18))

# ---------------------------------------------------------------- the bull
BULL = Sheet(1.13, .52, -.012); BULL_ROW = dict(leg=.663, body=.176, chest=.25, length=.768, neck=.326, rise=.064, skull=.25, muzzle=.27, limb=.12, tail=.70, drop=-4.9, sinks=0.)
BULL_LIP = [(1.297, .620), (1.335, .616), (1.37, .614), (1.45, .612)]
def muzzle(s, P, u, slope): return np.minimum(s.u(P[:, 1]) - u, slope - P[:, 2] / s.h) + .005 * np.sin(P[:, 2] * 90 + P[:, 0] * 70) # > 0 on the pale muzzle
def bull(name, warp=None, tris=9500, bake=False, out=None, horn=1.):
    s = BULL; b = Beast('boar', 'tuft', row=BULL_ROW); m = Mouth(b, s, BULL_LIP, .565, fade=.10, open=20)
    def guide(b):
        b.ball('body', s(0, .30, .64), (.27, .32, .24), .1); b.ball('body', s(0, .62, .62), (.28, .27, .28), .1); b.ball('body', s(0, .87, .60), (.26, .16, .32), .1); tail(b, s, [(.11, .775, .04), (.055, .72, .03), (.037, .57, .02), (.038, .42, .028), (.026, .24, .035)])
        b.cone('n0.0', s(0, .96, .70), .26, s(0, 1.02, .73), .22, .08); b.cone('n0.1', s(0, 1.04, .74), .19, s(0, 1.09, .75), .15, .08); b.ball('head0', s(0, 1.20, .77), (.15, .09, .22), .05); b.cone('head0', s(0, 1.23, .74), .15, s(0, 1.36, .66), .085, .05); b.cone('head0', s(.10, 1.16, .82), .04, s(.23, 1.14, .80), .05, .02, mir=True); b.ball('head0', s(0, 1.19, .89), (.14, .06, .06), .02)
        legs(b, s, ((.155, .865, .59), (.08, .12, .20), (.145, .867, .36), (.140, .885, .090), (.140, .94, .03)), ((.135, .205, .61), (.09, .13, .20), (.145, .180, .37), (.138, .160, .090), (.138, .205, .03)), (.075, .050, .045))
    feet = [(s(x, u, .035), .12, .5) for x, u in ((.14, .93), (-.14, .93), (.138, .185), (-.138, .185))]; ear = s(.17, 1.155, .81)
    hang(b, 'bull', s.place, tris, [(s(0, 1.28, .74), .24, .93), (ear, .10, .75), (left(ear), .10, .75), *feet], soft=.05, guide=guide, jaw=m.jaw); m.weights(); b.region(muzzle(s, b.V, 1.345, .705), 'x@light'); m.inside()
    e = s(.0985, 1.257, .789); b.eye('head0', e, .0178, (1, .62, .02), .60, 1.7, rim=.35); hoofs(b, 'bull', s, (.095, .084, .076)); horns(b, 'bull', s, 'horns', 'Horn@horn', 'Horns', horn_color(1.02, (.86, .80, .68), (.12, .11, .10), to=1.10), grow=(s(.09, 1.183, .880), horn))
    m.teeth(1.352, .030, .010, .006, n=4); m.tongue((1.30, 1.33, 1.352), .030, .008)
    EYE, NOSE, EAR, CORNER, CHIN, HOLE = s(.104, 1.257, .789), s(0, 1.396, .662), s(.17, 1.150, .81), s(.05, 1.297, .620), s(0, 1.34, .602), s(.037, 1.390, .665)
    marks = dict(right=[((1.256, .789), EYE), ((1.394, .660), NOSE), ((1.133, .815), EAR), ((1.299, .620), CORNER), ((1.33, .598), CHIN)],
                 front=[((.220, .774), EYE), ((.406, .774), left(EYE)), ((.313, .640), s(0, 1.392, .675)), ((.130, .800), EAR), ((.497, .800), left(EAR)), ((.279, .625), HOLE), ((.350, .625), left(HOLE)), ((.313, .562), CHIN), ((.313, .930), s(0, 1.20, .940))])
    def after(C, P, N, h): # the horns of the sheet, its sheath and its hooves are not on the skin of the model
        C = over(C, (1 - smooth(np.hypot((s.u(P[:, 1]) - 1.20) / .09, (P[:, 2] / s.h - .880) / .046), .75, 1.1)) * smooth(np.abs(P[:, 0]), .060 * s.h, .090 * s.h), dyed(f, P, s, (-.14, -.06), (.055, .028, .017)))
        C = over(C, (1 - smooth(np.linalg.norm(P - s(.060, 1.378, .662), axis=1), .016 * s.h, .026 * s.h)) * smooth(N[:, 0], .3, .6), np.array((.30, .17, .10))); C = over(C, 1 - smooth(np.linalg.norm(P - s(.082, 1.306, .790), axis=1), .022 * s.h, .036 * s.h), dyed(f, P, s, (-.20, .02), (.115, .056, .033))); C = throat(f, C, P, N, s, h, .47, .68, 1.06, (.105, .050, .028)); C = mirrored(f, C, P, N, s, .215, .64); C = behind(f, C, P, N, s, .085)
        C = over(C, (h > .5) * smooth(N[:, 1], .55, .75) * smooth(-np.abs(P[:, 0]), -.056 * s.h, -.044 * s.h) * smooth(P[:, 2], .636 * s.h, .645 * s.h) * smooth(-P[:, 2], -.692 * s.h, -.682 * s.h) * .8, np.array((.075, .055, .048)))
        tuft = smooth(-P[:, 2], -.42 * s.h, -.36 * s.h) * smooth(-P[:, 1], -s.y(.070), -s.y(.060)) * (P[:, 2] > .15 * s.h); C = over(C, tuft * .8, np.array((.030, .022, .019)))
        C = calm(f, C, P, N, s, .36, .05, fold=.36); return m.lips(rim(socks(f, C, P, N, s, h, .085), P, e, .0178, wide=1.8), P, h)
    pale_ = b.fmat == 'x@light'; f = exact(Fur(b, 'bull', marks, 'Beasts_Bull'), s, marks); f.under = (.05, .5); f.lay(bake=bake, after=after, high=.56, top=3.2, at=86, face=.45, chroma=.85, cool=.2, deep=1.15, bumps=2., crisp=.3); b.fmat[pale_] = 'Beasts_Bull@light'
    brush(b, s, [(.60, .84), (.74, .885), (.88, .915), (.99, .94), (1.08, .925), (1.14, .92)], .095, .055, 30, 'Beasts_Fur@light', 'Mane', rows=(-.030, -.018, -.006, .006, .018, .030), up=.55, back=1.2, seed=7)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def bull_heavy(P):
    """A mountain of a bull: a high hump, a broad chest, a head carried low, on short legs."""
    P = P.copy(); s = BULL; y = P[:, 1]; up = smooth(P[:, 2], .32, .60); P[:, 2] += up * (.055 * bell(y, s.y(.93), .20) - .020 * bell(y, s.y(.30), .25)); P[:, 0] *= 1 + up * (.09 * bell(y, s.y(.88), .28) + .03); P[:, 2] -= .030 * smooth(y, s.y(1.10), s.y(1.24)); return about(P, s(0, 1.24, .74), .22, .42, (1.07, 1.03, 1.05))
def bull_young(P):
    """Long and lean, with a flatter neck, a tucked belly and long legs."""
    P = P.copy(); s = BULL; y = P[:, 1]; up = smooth(P[:, 2], .30, .55); P[:, 2] += -.045 * smooth(P[:, 2], .70, 1.0) * bell(y, s.y(.97), .22) + .040 * bell(y, s.y(.68), .30) * smooth(-P[:, 2], -.66, -.40); P[:, 0] *= 1 - .12 * up * (1 - .5 * smooth(y, s.y(1.10), s.y(1.22))); return about(P, s(0, 1.24, .74), .22, .40, (.94, 1.03, .97))

# ---------------------------------------------------------------- the pig
PIG = Sheet(.80, .71); PIG_ROW = dict(leg=.439, body=.129, chest=.12, length=.668, neck=.284, rise=0., skull=.27, muzzle=.22, limb=.08, tail=.18, drop=.3, sinks=0.)
PIG_LIP = [(1.645, .546), (1.70, .524), (1.735, .504), (1.78, .490), (1.87, .478)]
def pig(name, warp=None, tris=9500, bake=False, out=None, bristles=0., tusk=0.):
    s = PIG; b = Beast('boar', 'stub', squat=True, row=PIG_ROW); m = Mouth(b, s, PIG_LIP, .42, fade=.10)
    def guide(b):
        b.ball('body', s(0, .38, .66), (.24, .28, .25), .1); b.ball('body', s(0, .75, .64), (.24, .24, .26), .1); b.ball('body', s(0, 1.08, .63), (.23, .14, .23), .1); tail(b, s, [(.15, .80, .03), (.10, .86, .05), (.04, .73, .04)])
        b.cone('n0.0', s(0, 1.24, .66), .20, s(0, 1.32, .66), .18, .08); b.cone('n0.1', s(0, 1.35, .66), .17, s(0, 1.42, .65), .14, .08); b.ball('head0', s(0, 1.54, .64), (.15, .09, .17), .05); b.cone('head0', s(0, 1.60, .60), .13, s(0, 1.80, .55), .06, .05); b.cone('head0', s(.13, 1.50, .78), .06, s(.27, 1.52, .90), .05, .02, mir=True)
        legs(b, s, ((.155, 1.12, .57), (.10, .14, .17), (.154, 1.133, .30), (.148, 1.162, .080), (.148, 1.22, .03)), ((.145, .285, .60), (.11, .15, .19), (.138, .262, .33), (.130, .258, .080), (.130, .31, .03)), (.085, .055, .05))
    feet = [(s(x, u, .035), .09, .5) for x, u in ((.148, 1.2), (-.148, 1.2), (.13, .29), (-.13, .29))]; ear = s(.21, 1.51, .85)
    hang(b, 'pig', s.place, tris, [(s(0, 1.68, .61), .19, .93), (ear, .12, .95), (left(ear), .12, .95), *feet], soft=.045, guide=guide, jaw=m.jaw); m.weights(); m.inside()
    e = s(.1085, 1.601, .683); b.eye('head0', e, .0115, (1, .8, .05), .5, 1., rim=.4); hoofs(b, 'pig', s, (.24, .16, .115)); m.teeth(1.735, .024, .012, .006); m.tongue((1.66, 1.70, 1.745), .024, .009)
    if tusk:
        for d in (1, -1): b.horn('jaw0', [s(d * .058, 1.70, .505), s(d * .078, 1.708, .535), s(d * .084, 1.716, .535 + .05 * tusk)], [.0085, .0075, .001], 'Bone', 6, 3, (.80, .73, .58), mir=False, node='Tusks')
    EYE, SNOUT, EAR, CORNER, CHIN, HOLE = s(.112, 1.601, .683), s(0, 1.842, .595), s(.225, 1.525, .848), s(.07, 1.645, .546), s(0, 1.74, .470), s(.031, 1.822, .556)
    marks = dict(right=[((1.598, .682), EYE), ((1.841, .597), SNOUT), ((1.515, .825), EAR), ((1.648, .546), CORNER), ((1.72, .460), CHIN)],
                 front=[((.210, .708), EYE), ((.421, .708), left(EYE)), ((.316, .562), s(0, 1.824, .556)), ((.075, .850), EAR), ((.557, .850), left(EAR)), ((.283, .563), HOLE), ((.349, .563), left(HOLE)), ((.316, .465), CHIN), ((.316, .62), s(0, 1.838, .600))])
    def after(C, P, N, h):
        C = throat(f, C, P, N, s, h, .40, .56, 1.36, (.42, .24, .20), (-.45, .08)); C = behind(f, C, P, N, s, .150); C = behind(f, C, P, N, s, .195, .2, .36, .04); C = calm(f, C, P, N, s, .38, .05, fold=.37); C = shin(f, C, P, s, h, .264); C = pig_ears(C, P, N, ears[b.F[f.tri]].mean(1), s); return m.lips(rim(socks(f, C, P, N, s, h, .085), P, e, .0115, (.10, .06, .05), 1.6), P, h, (.12, .05, .04))
    f = exact(Fur(b, 'pig', marks, 'Beasts_Pig'), s, marks); ears, Q = thin(b, .125 * s.h, .045, .70 * s.h), b.V.copy(); islands(f, b); f.allow_top = eyes_above(s, e); f.under = (.03, .2); f.lay(bake=bake, after=after, high=.80, top=1.9, at=80, lit=.25, face=.5)
    if warp is pig_fat: tree = KDTree(len(Q)); [tree.insert(Vector(p), i) for i, p in enumerate(Q)]; tree.balance(); warp = lambda P: pig_fat(P, lambda Q: np.array([ears[tree.find(Vector(p))[1]] for p in Q]))
    if bristles: brush(b, s, [(.70, .97), (.95, .95), (1.15, .92), (1.35, .89), (1.47, .85)], bristles, .055, 18, seed=5)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def pig_ears(C, P, N, ear, s):
    """The backs of the ears, which no view of the sheet shows whole, in one pink, and the inside up to its tip."""
    x = np.abs(P[:, 0]) / s.h; e = smooth(ear, .3, .8) * smooth(x, .150, .185) * smooth(s.u(P[:, 1]), 1.440, 1.455); fine = (1 + .05 * np.sin(P[:, 0] * 160 + P[:, 2] * 90) * np.sin(P[:, 2] * 210 - P[:, 1] * 130))[:, None]
    back = smooth(-N[:, 1], -.25, .10); C = over(C, e * back, np.array((.86, .60, .52)) * fine); return over(C, e * (1 - back) * smooth(x, .235, .262), np.array((.66, .36, .31)) * fine)
def pig_fat(P, ear):
    """Round and heavy: a deep belly, great jowls, ears that hang over the eyes."""
    P = P.copy(); s = PIG; y = P[:, 1]; P[:, 0] *= 1 + .10 * smooth(P[:, 2], .20, .40) * (1 - smooth(y, s.y(1.45), s.y(1.6))); P[:, 2] -= .045 * bell(y, s.y(.75), .30) * smooth(-P[:, 2], -.50, -.30) * smooth(P[:, 2], .20, .28)
    def f(Q): # the ears bent over forward
        return curled(Q, s(.150, 1.503, .785), (.74, .10, .66), (-.22, .74, -.64), .130, ear)
    P = both(P, f); return about(P, s(0, 1.52, .56), .14, .28, (1.10, 1.0, 1.06))
def pig_lean(P):
    """An old kind: narrow and high-backed, with a long snout."""
    P = P.copy(); s = PIG; y = P[:, 1]; P[:, 0] *= 1 - .20 * smooth(P[:, 2], .20, .38) * (1 - .5 * smooth(y, s.y(1.45), s.y(1.6))); P[:, 2] += .040 * bell(y, s.y(.75), .28) * smooth(-P[:, 2], -.50, -.30) + (.050 * bell(y, s.y(1.05), .20) - .030 * bell(y, s.y(.40), .20)) * smooth(P[:, 2], .50, .75); P[:, 1] += .070 * smooth(y, s.y(1.58), s.y(1.84)); return P

# ---------------------------------------------------------------- the sheep
SHEEP = Sheet(1.06, .50, .014); SHEEP_ROW = dict(leg=.625, body=.10, chest=.20, length=.666, neck=.307, rise=.481, skull=.17, muzzle=.20, limb=.10, tail=.255, drop=-1.25, sinks=0., hoofs=1)
SHEEP_LIP = [(1.238, .757), (1.262, .746), (1.288, .739), (1.36, .736)]
def woolly(s, P):
    """> 0 on the wool: not the face, the ears and the lower legs. In heights."""
    x, u, v = np.abs(P[:, 0]) / s.h, s.u(P[:, 1]), P[:, 2] / s.h; face = np.minimum(np.minimum(u - 1.112 - .10 * np.maximum(.80 - v, 0), .948 - .42 * (u - 1.13) - v), v - .690 - .035 * (1 - smooth(u, 1.14, 1.18))); ear = np.minimum(np.minimum(x - .100, v - .855), .03 - np.abs(u - 1.075) + .03); return -np.maximum(np.maximum(face, ear), .300 - v)
def sheep(name, warp=None, tris=12000, bake=False, out=None, horn=0., shape='sheep'):
    s = SHEEP; b = Beast('wolf', 'stub', row=SHEEP_ROW); m = Mouth(b, s, SHEEP_LIP, .70, fade=.06, open=20)
    def guide(b):
        b.ball('body', s(0, .27, .60), (.22, .26, .24), .1); b.ball('body', s(0, .56, .57), (.25, .24, .26), .1); b.ball('body', s(0, .82, .57), (.22, .15, .25), .1); tail(b, s, [(.115, .715, .045), (.07, .66, .045), (.035, .56, .04)])
        b.cone('n0.0', s(0, .90, .64), .20, s(0, .97, .70), .17, .08); b.cone('n0.1', s(0, .99, .74), .16, s(0, 1.05, .82), .12, .08); b.ball('head0', s(0, 1.13, .87), (.12, .09, .13), .05); b.cone('head0', s(0, 1.16, .84), .10, s(0, 1.29, .77), .05, .04); b.cone('head0', s(.08, 1.08, .905), .035, s(.20, 1.07, .90), .035, .02, mir=True)
        legs(b, s, ((.12, .805, .52), (.09, .11, .15), (.095, .805, .30), (.084, .82, .075), (.084, .86, .03)), ((.12, .20, .54), (.10, .12, .16), (.112, .135, .32), (.108, .132, .075), (.108, .17, .03)), (.06, .035, .032))
    feet = [(s(x, u, .03), .085, .55) for x, u in ((.084, .86), (-.084, .86), (.108, .165), (-.108, .165))]; ear = s(.145, 1.075, .905)
    hang(b, shape, s.place, tris, [(s(0, 1.21, .82), .17, .93), (ear, .09, .8), (left(ear), .09, .8), *feet], soft=.045, guide=guide, jaw=m.jaw); m.weights(); b.region(woolly(s, b.V), 'x@light'); m.inside()
    e = s(.0815, 1.157, .882); b.eye('head0', e, .0138, (1, .55, .03), .60, 1.9, rim=.4); hoofs(b, 'sheep', s, (.14, .12, .10)); m.teeth(1.275, .018, .009, .005); m.tongue((1.245, 1.265, 1.282), .018, .007)
    if horn: horns(b, 'sheep', s, 'horns', 'Horn@horn', 'Horns', horn_color(.150, (.78, .70, .56), (.42, .36, .28), 0, .19), grow=(s(.062, 1.085, .945), horn))
    EYE, NOSE, EAR, CORNER, CHIN, HOLE = s(.085, 1.157, .882), s(0, 1.322, .770), s(.150, 1.065, .905), s(.04, 1.238, .757), s(0, 1.27, .714), s(.018, 1.318, .776)
    marks = dict(right=[((1.156, .882), EYE), ((1.316, .775), NOSE), ((1.062, .905), EAR), ((1.238, .757), CORNER), ((1.268, .711), CHIN)],
                 front=[((.180, .873), EYE), ((.344, .873), left(EYE)), ((.262, .757), s(0, 1.322, .772)), ((.100, .905), EAR), ((.425, .905), left(EAR)), ((.236, .764), HOLE), ((.288, .764), left(HOLE)), ((.262, .692), CHIN), ((.262, .905), s(0, 1.208, .905))])
    def after(C, P, N, h): # wool and face have colors of their own in the game: both equally pale
        C = throat(f, C, P, N, s, h, .685, .82, 1.00, (.36, .29, .20), (-.45, -.02)); C = behind(f, C, P, N, s, .080); C = calm(f, C, P, N, s, .38, .06, fold=.36); C = shin(f, C, P, s, h, .126); C = socks(f, C, P, N, s, h, .070, .06)
        w = smooth(woolly(s, P), -.004, .004); refs = [R.coat_color(C[w < .02], 70), R.coat_color(C[w > .98], 80)]; C = C * (1 + (refs[0] / refs[1] - 1) * w[:, None]); print('## face and wool of the sheet:', *['#' + ''.join('%02x' % int(min(1, x) * 255) for x in R.srgb(q / .85)) for q in refs]); return m.lips(rim(C, P, e, .0138, (.06, .045, .035), 1.55), P, h, (.07, .05, .04))
    wool = b.fmat == 'x@light'; f = exact(Fur(b, 'sheep', marks, 'Beasts_Sheep'), s, marks); f.exact = shape != 'sheep'; f.under = (.03, .3); f.lay(bake=bake, after=after, high=.76, top=1.9, at=84, lit=.25, face=.01); b.fmat[wool] = 'Beasts_Sheep@light'
    if shape != 'sheep': # the shorn one has short smooth hair, not the picture's fleece
        b.fmat[wool] = 'FurShort@light'; V = b.V[b.F]; n = np.abs(np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])).argmax(1); i, j = np.array((1, 0, 0))[n], np.array((2, 2, 1))[n]; r = np.arange(len(V))[:, None]; c = np.arange(3)[None]; U = np.stack([V[r, c, i[:, None]], V[r, c, j[:, None]]], 2) * 4.; b.UVs = np.where(wool[:, None, None], U, b.UVs); b.own_uv = lambda usual, U=b.UVs: U
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def sheep_ram(P):
    """A ram: thick in neck and shoulders, with an arched nose."""
    P = P.copy(); s = SHEEP; y = P[:, 1]; up = smooth(P[:, 2], .32, .55); P[:, 0] *= 1 + .08 * up * bell(y, s.y(.86), .24); P[:, 2] += .012 * bell(y, s.y(1.235), .05) * smooth(P[:, 2], .82, .88) + .020 * up * bell(y, s.y(.88), .16); return about(P, s(0, 1.18, .84), .16, .30, (1.06, 1.03, 1.05))
def sheep_shorn(P):
    """Soon after the shearing: the wool lies close, the neck and the legs look longer."""
    P = P.copy(); s = SHEEP; y = P[:, 1]; k = np.clip(woolly(s, P) * 14, 0, 1); body = 1 - smooth(y, s.y(1.02), s.y(1.12)); P[:, 0] *= 1 - .19 * k * smooth(P[:, 2], .32, .45); mid = .60 * s.h; P[:, 2] += -(P[:, 2] - mid) * .11 * k * body * smooth(P[:, 2], .32, .40); return P

# ---------------------------------------------------------------- the goat
GOAT = Sheet(1.18, .475, -.0075); GOAT_ROW = dict(leg=.608, body=.094, chest=.25, length=.66, neck=.355, rise=.504, skull=.15, muzzle=.19, limb=.10, tail=.29, drop=-.45, sinks=0., hoofs=1)
GOAT_LIP = [(1.183, .698), (1.21, .685), (1.24, .672), (1.31, .655)]
def goat(name, warp=None, tris=10000, bake=False, out=None, horn=1.):
    s = GOAT; b = Beast('wolf', 'stub', row=GOAT_ROW); m = Mouth(b, s, GOAT_LIP, .525, fade=.10, open=20)
    def guide(b):
        b.ball('body', s(0, .28, .52), (.15, .25, .22), .1); b.ball('body', s(0, .52, .51), (.20, .26, .25), .1); b.ball('body', s(0, .76, .53), (.15, .14, .24), .1); tail(b, s, [(.15, .62, .03), (.09, .58, .035), (.03, .53, .03)])
        b.cone('n0.0', s(0, .87, .58), .15, s(0, .94, .68), .12, .08); b.cone('n0.1', s(0, .955, .70), .11, s(0, 1.015, .78), .085, .08); b.ball('head0', s(0, 1.10, .79), (.10, .08, .13), .05); b.cone('head0', s(0, 1.13, .77), .09, s(0, 1.235, .70), .045, .04); b.cone('head0', s(.06, 1.05, .83), .035, s(.18, 1.04, .865), .035, .02, mir=True); b.cone('head0', s(0, 1.13, .66), .04, s(0, 1.157, .55), .02, .02)
        legs(b, s, ((.088, .77, .50), (.07, .10, .15), (.078, .768, .28), (.074, .781, .075), (.074, .82, .03)), ((.088, .235, .50), (.08, .11, .16), (.091, .185, .28), (.090, .169, .075), (.090, .205, .03)), (.055, .034, .030))
    feet = [(s(x, u, .03), .085, .55) for x, u in ((.074, .815), (-.074, .815), (.090, .20), (-.090, .20))]; ear = s(.125, 1.045, .845)
    hang(b, 'goat', s.place, tris, [(s(0, 1.17, .75), .16, .93), (ear, .10, .8), (left(ear), .10, .8), (s(0, 1.145, .60), .12, .92), *feet], soft=.045, guide=guide, jaw=m.jaw); m.weights(); u, v = s.u(b.V[:, 1]), b.V[:, 2] / s.h; k = (smooth(-v, -.650, -.615) * smooth(u, 1.065, 1.090))[:, None]; J = np.zeros(len(b.at)); J[b.id['jaw0']] = 1; b.W = b.W * (1 - k) + J * k; b.region(np.maximum(np.minimum(.646 - v, u - 1.085), np.minimum(.140 - u, .046 - np.hypot(b.V[:, 0] / s.h, np.abs((u - .105) * .655 - (v - .595) * .755)))), 'x@light'); m.inside(); lit_hair(b, lambda P: (s.u(P[:, 1]) > 1.05) & (P[:, 2] < .60 * s.h), .92, (s.y(1.154), .550 * s.h)) # beard and tail have a color of their own in the game (the yale)
    e = s(.0672, 1.125, .808); b.eye('head0', e, .0142, (1, .55, .03), .55, 2.2, rim=.4); hoofs(b, 'goat', s, (.13, .11, .095)); m.teeth(1.225, .015, .009, .0045); m.tongue((1.19, 1.21, 1.23), .015, .006)
    horns(b, 'goat', s, 'horns', 'Horn@horn', 'Horns', lambda P: np.array((.52, .47, .42)) * (1 - .30 * (np.sin(s.u(P[:, 1]) * 330) > .55) * smooth(s.u(P[:, 1]), .90, .95))[:, None] * (.62 + .38 * smooth(s.u(P[:, 1]), .87, .98))[:, None], grow=(s(.036, 1.080, .888), horn))
    EYE, NOSE, EAR, CORNER, CHIN, HOLE = s(.070, 1.125, .808), s(0, 1.258, .700), s(.142, 1.043, .848), s(.035, 1.183, .698), s(0, 1.215, .656), s(.014, 1.252, .708)
    marks = dict(right=[((1.124, .808), EYE), ((1.259, .698), NOSE), ((1.045, .845), EAR), ((1.183, .698), CORNER), ((1.215, .650), CHIN)],
                 front=[((.127, .798), EYE), ((.279, .798), left(EYE)), ((.202, .690), s(0, 1.258, .697)), ((.060, .845), EAR), ((.345, .845), left(EAR)), ((.186, .700), HOLE), ((.219, .700), left(HOLE)), ((.202, .632), CHIN), ((.202, .892), s(0, 1.12, .900))])
    def after(C, P, N, h):
        C = throat(f, C, P, N, s, h, .50, .76, .90, (.40, .31, .23), (-.12, -.06)); C = mirrored(f, C, P, N, s, .235, .33, .62, .02, .04); C = shin(f, C, P, s, h, .170); C = over(C, smooth(-N[:, 1], .2, .5) * smooth(-np.abs(P[:, 0]), -.075 * s.h, -.050 * s.h) * smooth(P[:, 2], .33 * s.h, .36 * s.h) * smooth(-P[:, 2], -.60 * s.h, -.56 * s.h) * np.maximum(smooth(-P[:, 2], -.515 * s.h, -.495 * s.h), smooth(P[:, 1], s.y(.130), s.y(.140))) * (P[:, 1] < s.y(.30)), dyed(f, np.stack([P[:, 0], s.y(.24) + np.abs(P[:, 0]), P[:, 2]], 1), s, (.10, .0), (.46, .38, .29))); Q = P.copy(); Q[:, 2] = (.600 + .30 * np.abs(P[:, 2] / s.h - .600)) * s.h; Q[:, 1] = np.clip(P[:, 1], s.y(1.118), s.y(1.150)); C = over(C, smooth(-P[:, 2], -.650 * s.h, -.632 * s.h) * smooth(P[:, 1], s.y(1.07), s.y(1.09)), side_look(f, Q, s)); C = behind(f, C, P, N, s, .150, .2, .50, .05); C = calm(f, C, P, N, s, .36, .05, fold=.34); C = m.lips(rim(socks(f, C, P, N, s, h, .070, .06), P, e, .0142, (.07, .05, .04), 1.6), P, h, (.08, .055, .045)); return over(C, (P[:, 1] > s.y(1.08)) * smooth(-P[:, 2], -.600 * s.h, -.565 * s.h), np.array((.50, .43, .335)) * (1 + .20 * np.sin(P[:, 1] * 420 + np.abs(P[:, 0]) * 500))[:, None])
    pale_ = b.fmat == 'x@light'; f = exact(Fur(b, 'goat', marks, 'Beasts_Goat'), s, marks); q = b.V[b.F].mean(1); f.way[(q[:, 1] > s.y(1.07)) & (q[:, 2] < .625 * s.h)] = 'side'; islands(f, b); f.allow = lambda name, P: smooth(s.u(P[:, 1]), .60, .72) if name == 'front' else 1.; f.allow_top = eyes_above(s, e); f.under = (.03, .3); f.lay(bake=bake, after=after, high=.70, top=2.1, at=84, lit=.25, face=.3, deep=1.2, crisp=.3); b.fmat[pale_] = 'Beasts_Goat@light'
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def goat_wild(P):
    """A buck of the mountains: a thick neck, a deep chest, a long beard."""
    P = P.copy(); s = GOAT; y = P[:, 1]; up = smooth(P[:, 2], .30, .55); P[:, 0] *= 1 + up * (.16 * bell(y, s.y(.86), .20) + .04) * (1 - smooth(y, s.y(1.04), s.y(1.10))); P[:, 2] += .025 * bell(y, s.y(.80), .16) * smooth(P[:, 2], .68, .84)
    k = smooth(-P[:, 2], -.675 * s.h, -.60 * s.h) * smooth(y, s.y(1.08), s.y(1.12)); P[:, 2] -= .055 * k * smooth(-P[:, 2], -.68 * s.h, -.55 * s.h); return P
def goat_small(P):
    """A small milk goat: a round belly, a short face, ears that hang."""
    P = P.copy(); s = GOAT; y = P[:, 1]; P[:, 0] *= 1 + .07 * bell(y, s.y(.50), .22) * smooth(P[:, 2], .32, .45) - .07 * bell(y, s.y(.95), .12) * smooth(P[:, 2], .5, .6); P[:, 1] -= .022 * smooth(y, s.y(1.13), s.y(1.25)); P[:, 2] -= .02 * bell(y, s.y(.52), .25) * smooth(-P[:, 2], -.62, -.40)
    def f(Q):
        d = unit((.96, 0, .27)); o = s(.066, 1.050, .828); ax = np.array((0, 1., 0)); q = Q - o; t = q @ d; a = 1.0 * smooth(t, .0, .05) * smooth(Q[:, 0], .078, .092) * smooth(-np.abs(q[:, 1]), -.080, -.054) * smooth(Q[:, 2], .72 * s.h, .76 * s.h) * smooth(-Q[:, 2], -.932 * s.h, -.908 * s.h); c, w = np.cos(a)[:, None], np.sin(a)[:, None]; return o + q * c + np.cross(ax, q) * w + ax * (q @ ax)[:, None] * (1 - c)
    return both(P, f)

# ---------------------------------------------------------------- the elephant
def tuskers(b, s, prob, ear, neck):
    """Guides of the head of an elephant: prob: the trunk (u, v, radius), which moves with the head; ear: (middle, radii, degrees back); neck: (u, v, radius) three times."""
    b.cone('n0.0', s(0, *neck[0][:2]), neck[0][2] * s.h, s(0, *neck[1][:2]), neck[1][2] * s.h, .08); b.cone('n0.1', s(0, *neck[1][:2]) + (0, .02, 0), neck[1][2] * s.h * .9, s(0, *neck[2][:2]), neck[2][2] * s.h, .08)
    for a, c in zip(prob, prob[1:]): b.cone('head0', s(0, *a[:2]), a[2] * s.h, s(0, *c[:2]), c[2] * s.h, .03)
    b.ball('head0', s(*ear[0]), np.array(ear[1]) * s.h, .02, turn=(0, 0, -ear[2]), mir=True)
def body_hidden(f, C, P, N, s, h, ear, front, color, sheet=None):
    """The sheet shows ear, trunk and tusks before the body, and they must not be painted on it: hair or hide of the flank there. ear: (u0, v0, u1, v1) on the side view, v0 also as a line of (u, v): the lower edge of the ear; front: (v0, v1, x, how bright[, from where on the side view]) … on the front view."""
    u, v = s.u(P[:, 1]), P[:, 2] / s.h; u0, v0, u1, v1 = ear; v0 = v0 if np.ndim(v0) == 0 else np.interp(u, *np.array(v0).T); k = smooth(1 - h, .35, .65) * smooth(u, u0 - .02, u0) * smooth(-u, -u1 - .02, -u1) * smooth(v - v0, -.05, .01) * smooth(-v, -v1 - .02, -v1)
    free = 1.
    if sheet: x0, y0, a = sheet[0] * s.h, s.y(sheet[1]), math.radians(sheet[2]); free = smooth(np.abs((P[:, 0] - x0) * math.sin(a) + (P[:, 1] - y0) * math.cos(a)), .020 * s.h, .030 * s.h); k = k * free # the ear itself stands in this plane
    Q = P.copy(); Q[:, 1] = 2 * s.y(u0) - P[:, 1]; C = over(C, k, f.look(Q, N, np.zeros(len(P)), np.zeros(len(P)))) # mirrored at the edge of the ear, so that nothing jumps there
    for v0, v1, x, light, *aside in front: k = smooth(1 - h, .35, .65) * smooth(N[:, 1] - .3 * N[:, 2], .15, .45) * (P[:, 1] > 0) * smooth(v, v0 - .04, v0) * smooth(-v, -v1, -v1 + .04) * smooth(-np.abs(P[:, 0]), -(x + .03) * s.h, -x * s.h) * free; C = over(C, k, dyed(f, np.stack([P[:, 0], P[:, 1] - P[:, 0] * .9, P[:, 2]], 1), s, aside[0] if aside else (-.30, .06), np.array(color) * light))
    return C
def lip_aside(f, b, s, u, v):
    """The lower lip looks ahead behind the hanging trunk, and both would share one place in the picture: the lip takes the side view's."""
    m = b.V[b.F].mean(1); f.way[(f.part == 'head') & (f.way == 'front') & (m[:, 1] < s.y(u)) & (m[:, 2] < v * s.h) & (np.abs(m[:, 0]) < .075 * s.h)] = 'side'; return f
def ear_near(f, b, s, sheet):
    """All of such an ear belongs to the head for the picture: sheet = (x, u of its root, degrees back)."""
    x0, y0, a = sheet[0] * s.h, s.y(sheet[1]), math.radians(sheet[2]); f.near[(np.abs((np.abs(b.V[:, 0]) - x0) * math.sin(a) + (b.V[:, 1] - y0) * math.cos(a)) < .024 * s.h) & (np.abs(b.V[:, 0]) > x0 - .01 * s.h) & (b.V[:, 1] < y0 + .02 * s.h) & (b.thin > .05)] = 1.; return f
def thin(b, x, thick, low=0.):
    """How much each point belongs to a thin sheet: what has another side within so many meters, farther out than x and higher than low."""
    k = np.zeros(len(b.V)); b.find()
    for i in np.nonzero((np.abs(b.V[:, 0]) > x) & (b.V[:, 2] > low))[0]:
        n = Vector(b.N[i]); q = b.tree.ray_cast(Vector(b.V[i]) - n * .004, -n, thick); k[i] = q[0] is not None
    return np.maximum(k, b.blur(k[:, None], b.E, 3)[:, 0] * (np.abs(b.V[:, 0]) > x) * (b.V[:, 2] > low))
def thin_ears(b, x, thick, low=0.):
    """Ears that are thin sheets (see above) move with the head alone; hair that hangs is thin too, and lower."""
    k = b.thin = thin(b, x, thick, low); H = np.zeros(len(b.at)); H[b.id['head0']] = 1; b.W = b.W * (1 - k)[:, None] + H * k[:, None]
ELEPHANT = Sheet(1.80, .55, .008); ELEPHANT_ROW = dict(leg=.926, body=.28, chest=.50, length=1.182, neck=.361, rise=.278, skull=.42, muzzle=.05, limb=.15, tail=.593, drop=-3.5, sinks=0.)
ELEPHANT_LIP = [(1.185, .652), (1.215, .620), (1.245, .593), (1.284, .566)]
def elephant(name, warp=None, tris=10500, bake=False, out=None, tusk=1., ear=1.):
    s = ELEPHANT; b = Beast('elephant', 'tuft', row=ELEPHANT_ROW); m = Mouth(b, s, ELEPHANT_LIP, .54, fade=.08, open=20, front=1.275); EARS = ((.257, 1.012, .775), (.17, .025, .20), 30)
    def guide(b):
        b.ball('body', s(0, .30, .66), (.44, .48, .48), .1); b.ball('body', s(0, .62, .66), (.45, .45, .48), .1); b.ball('body', s(0, .87, .70), (.42, .25, .46), .1); tail(b, s, [(.10, .78, .04), (.058, .67, .025), (.049, .54, .018), (.049, .40, .018), (.035, .27, .025)])
        tuskers(b, s, [(1.27, .77, .11), (1.32, .66, .085), (1.352, .52, .06), (1.361, .35, .045), (1.355, .16, .035), (1.30, .095, .025)], EARS, [(.97, .74, .19), (1.02, .76, .17), (1.06, .77, .15)]); b.ball('head0', s(0, 1.17, .77), (.27, .22, .34), .05); b.cone('head0', s(.09, 1.23, .70), .05 * s.h, s(.105, 1.28, .60), .035 * s.h, .03, mir=True)
        legs(b, s, ((.15, .87, .62), (.10, .12, .20), (.137, .876, .32), (.130, .882, .08), (.130, .92, .035)), ((.14, .215, .60), (.10, .12, .22), (.135, .212, .32), (.130, .202, .08), (.130, .24, .035)), (.095, .07, .07))
    feet = [(s(x, u, .04), .22, .5) for x, u in ((.13, .90), (-.13, .90), (.13, .22), (-.13, .22))]; e0 = s(.255, 1.013, .775)
    hang(b, 'elephant', s.place, tris, [(s(0, 1.25, .70), .36, .92), (s(0, 1.345, .20), .24, .6), (e0, .40, .6), (left(e0), .40, .6), *feet], soft=.07, guide=guide, jaw=m.jaw); m.weights(); thin_ears(b, .135 * s.h, .055); m.inside()
    e = s(.1255, 1.252, .764); b.eye('head0', e, .0225, (1, .55, .0), .5, 1., rim=.4); hoofs(b, 'elephant', s, (.40, .35, .28)); horns(b, 'elephant', s, 'tusks', 'Bone', 'Tusks', grow=(s(.104, 1.275, .595), tusk)); m.tongue((1.20, 1.22, 1.24), .026, .012)
    EYE, BROW, EAR, SOCKET, TIP = s(.130, 1.252, .764), s(0, 1.385, .66), s(.252, 1.015, .775), s(.10, 1.285, .585), s(0, 1.275, .08)
    marks = dict(right=[((1.252, .764), EYE), ((1.385, .66), BROW), ((.997, .780), EAR), ((1.285, .575), SOCKET), ((1.275, .08), TIP)],
                 front=[((.284, .768), EYE), ((.522, .768), left(EYE)), ((.403, .10), s(0, 1.335, .095)), ((.130, .785), EAR), ((.676, .785), left(EAR)), ((.300, .585), SOCKET), ((.506, .585), left(SOCKET)), ((.403, .90), s(0, 1.27, .905))])
    def after(C, P, N, h):
        u, v = s.u(P[:, 1]), P[:, 2] / s.h; C = over(C, spot(s, P, (1.355, .515), (.085, .075)) * (h > .4) * smooth(-u, -1.45, -1.27) * smooth(np.abs(N[:, 0]), .35, .6), side_look(f, P, s, .01, -.14)); C = body_hidden(f, C, P, N, s, h, (.79, ((.78, .80), (.84, .67), (.92, .56), (1.0, .54)), 1.10, 1.0), ((.10, .44, .070, .85, (-.04, 0.)), (.42, .95, .150, 1.)), (.150, .130, .108), (.118, 1.092, 30))
        C = behind(f, C, P, N, s, .115, .15, .76, .05); return rim(m.lips(C, P, h, (.05, .038, .032), .003, .004), P, e, .0225, (.045, .037, .031), 1.7)
    f = lip_aside(ear_near(exact_top(exact(Fur(b, 'elephant', marks, 'Beasts_Elephant'), s, marks), s, 1.62), b, s, (.118, 1.092, 30)), b, s, 1.29, .66); f.under = (.03, .3); f.lay(bake=bake, after=after, high=.70, top=2.6, at=86, lit=.30, face=.5)
    if ear != 1.:
        far = b.thin; q = b.V.copy(); r = s(.118, 1.092, .80)
        for d in (1, -1): c = r * (d, 1, 1); a = (q - c) @ (d * .866, -.500, 0.); k = far * smooth(a, .0, .10) * (np.abs((q - c) @ (d * .500, .866, 0.)) < .09) * (q[:, 0] * d > .1); b.V = b.V + (b.V - c) * ((ear - 1) * k)[:, None]
        b.find()
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def elephant_old(P):
    """An old bull: high in the shoulders, hollow in the flanks, with a great head."""
    P = P.copy(); s = ELEPHANT; y = P[:, 1]; up = smooth(P[:, 2], .9, 1.5); P[:, 2] += up * (.075 * bell(y, s.y(.88), .30) - .040 * bell(y, s.y(.45), .35)); P[:, 0] *= 1 + .05 * smooth(P[:, 2], .6, 1.0) * bell(y, s.y(.85), .4); return about(P, s(0, 1.17, .78), .45, .85, (1.09, 1.05, 1.06))
def elephant_small(P):
    """A smaller kind: an arched back, higher than the shoulders, on a round body."""
    P = P.copy(); s = ELEPHANT; y = P[:, 1]; up = smooth(P[:, 2], .9, 1.5); P[:, 2] += up * (.075 * bell(y, s.y(.55), .32) - .045 * bell(y, s.y(.92), .28)); P[:, 0] *= 1 + .05 * smooth(P[:, 2], .6, 1.0) * bell(y, s.y(.45), .45); return about(P, s(0, 1.17, .78), .45, .85, (.95, .96, .97))

# ---------------------------------------------------------------- the rhino
RHINO = Sheet(1.25, .685, -.0225); RHINO_ROW = dict(leg=.605, body=.172, chest=.40, length=1.09, neck=.399, rise=-.068, skull=.55, muzzle=.27, limb=.14, tail=.33, drop=-1.3, sinks=0.)
RHINO_LIP = [(1.708, .374), (1.742, .351), (1.79, .343), (1.83, .340), (1.95, .340)]
def rhino(name, warp=None, tris=10500, bake=False, out=None, horn=1., back=1.):
    s = RHINO; b = Beast('rhino', 'tuft', row=RHINO_ROW); m = Mouth(b, s, RHINO_LIP, .30, fade=.08, open=18)
    def guide(b):
        b.ball('body', s(0, .35, .64), (.38, .38, .36), .1); b.ball('body', s(0, .75, .62), (.40, .42, .40), .1); b.ball('body', s(0, 1.12, .66), (.36, .24, .40), .1); tail(b, s, [(.12, .78, .045), (.075, .68, .03), (.06, .58, .022), (.052, .47, .015), (.035, .37, .022)])
        b.cone('n0.0', s(0, 1.24, .67), .36, s(0, 1.32, .68), .32, .1); b.cone('n0.1', s(0, 1.34, .68), .31, s(0, 1.42, .68), .27, .1); b.ball('head0', s(0, 1.58, .62), (.19, .13, .28), .05); b.cone('head0', s(0, 1.64, .53), .18, s(0, 1.83, .44), .12, .05); b.cone('head0', s(.105, 1.53, .82), .06, s(.18, 1.56, .93), .05, .02, mir=True)
        legs(b, s, ((.195, 1.15, .57), (.12, .15, .18), (.165, 1.135, .32), (.133, 1.150, .085), (.132, 1.19, .035)), ((.165, .255, .60), (.12, .15, .22), (.148, .220, .31), (.130, .230, .085), (.130, .27, .035)), (.10, .075, .072))
    feet = [(s(x, u, .04), .17, .5) for x, u in ((.132, 1.17), (-.132, 1.17), (.13, .25), (-.13, .25))]; ear = s(.155, 1.55, .89)
    hang(b, 'rhino', s.place, tris, [(s(0, 1.70, .50), .34, .92), (ear, .15, .8), (left(ear), .15, .8), *feet], soft=.065, guide=guide, jaw=m.jaw); m.weights(); m.inside()
    e = s(.1235, 1.668, .572); b.eye('head0', e, .0178, (1, .6, .0), .5, 1., rim=.4); hoofs(b, 'rhino', s, (.34, .29, .23)); m.tongue((1.72, 1.76, 1.80), .05, .010)
    for part_, u, v, k in (('hornfront', 1.862, .545, horn), ('hornback', 1.765, .625, back)): horns(b, 'rhino', s, part_, 'Horn@horn', 'Horns', lambda P: (lambda t: np.array((.34, .28, .235)) * (1 - t) + np.array((.60, .57, .54)) * t)(smooth(np.linalg.norm(P - s(0, u, v), axis=1), .04 * s.h, .20 * s.h)[:, None]), grow=(s(0, u, v), k))
    EYE, NOSE, EAR, CORNER, CHIN, HOLE = s(.128, 1.668, .572), s(0, 1.885, .43), s(.155, 1.555, .895), s(.08, 1.708, .374), s(0, 1.77, .316), s(.088, 1.848, .402)
    marks = dict(right=[((1.668, .574), EYE), ((1.888, .43), NOSE), ((1.568, .890), EAR), ((1.712, .372), CORNER), ((1.77, .314), CHIN)],
                 front=[((.216, .612), EYE), ((.455, .612), left(EYE)), ((.335, .535), s(0, 1.89, .50)), ((.165, .900), EAR), ((.503, .900), left(EAR)), ((.248, .458), HOLE), ((.421, .458), left(HOLE)), ((.335, .400), s(0, 1.87, .345)), ((.335, .86), s(0, 1.58, .835))])
    def after(C, P, N, h): # the horns are parts of their own: hide in their place, from above the eye
        u, v = s.u(P[:, 1]), P[:, 2] / s.h; k = (h > .4) * np.maximum((1 - smooth(np.hypot((u - 1.885) / .060, (v - .56) / .075), .8, 1.1)), (1 - smooth(np.hypot((u - 1.775) / .060, (v - .645) / .055), .8, 1.1))); mid = (h > .4) * smooth(N[:, 1] + N[:, 2] * .6, .25, .55) * smooth(-np.abs(P[:, 0]), -.070 * s.h, -.045 * s.h) * smooth(v, .47, .50) * smooth(-v, -.80, -.74)
        C = over(C, np.maximum(k, mid), dyed(f, P, s, (-.30, .06), (.165, .140, .118))); C = throat(f, C, P, N, s, h, .36, .86, 1.36, (.115, .098, .080), (-.42, .05)); C = behind(f, C, P, N, s, .115, .15, .80, .05); C = calm(f, C, P, N, s, .34, .07, fold=.34); C = shin(f, C, P, s, h, .232, .05, .17); C = socks(f, C, P, N, s, h, .062, .065)
        return rim(m.lips(C, P, h, (.05, .038, .032), .003, .004), P, e, .0178, (.045, .037, .031), 1.7)
    f = exact(Fur(b, 'rhino', marks, 'Beasts_Rhino'), s, marks); f.under = (.03, .3); f.lay(bake=bake, after=after, high=.70, top=2.4, at=86, lit=.30, face=.5)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def rhino_great(P):
    """Larger in front: a high hump, a great head carried low."""
    P = P.copy(); s = RHINO; y = P[:, 1]; up = smooth(P[:, 2], .60, 1.05); P[:, 2] += up * (.060 * bell(y, s.y(1.24), .28) - .025 * bell(y, s.y(.40), .35)); P[:, 0] *= 1 + .05 * smooth(P[:, 2], .40, .70) * bell(y, s.y(1.12), .35); P[:, 2] -= .035 * smooth(y, s.y(1.50), s.y(1.68)); return about(P, s(0, 1.68, .54), .34, .62, (1.07, 1.05, 1.06))
def rhino_lean(P):
    """Lighter, with a tucked belly and a saddle in its back."""
    P = P.copy(); s = RHINO; y = P[:, 1]; P[:, 0] *= 1 - .11 * smooth(P[:, 2], .36, .62) * (1 - smooth(y, s.y(1.45), s.y(1.6))); P[:, 2] += .055 * bell(y, s.y(.75), .38) * smooth(-P[:, 2], -.70, -.42) - .040 * bell(y, s.y(.85), .30) * smooth(P[:, 2], .80, 1.05); return P

# ---------------------------------------------------------------- the mammoth
MAMMOTH = Sheet(1.95, .485, .003); MAMMOTH_ROW = dict(leg=.958, body=.277, chest=.60, length=1.046, neck=.399, rise=.213, skull=.55, muzzle=.05, limb=.15, tail=.72, drop=-3.17, sinks=0.)
MAMMOTH_LIP = [(1.045, .572), (1.075, .535), (1.105, .508), (1.136, .485)]
def mammoth(name, warp=None, tris=13000, bake=False, out=None, tusk=1., cap=1.):
    s = MAMMOTH; b = Beast('elephant', 'tuft', row=MAMMOTH_ROW); m = Mouth(b, s, MAMMOTH_LIP, .45, fade=.09, open=20, front=1.128); SHEET = (.140, .985, 26)
    def guide(b):
        b.ball('body', s(0, .27, .53), (.43, .48, .48), .1); b.ball('body', s(0, .52, .53), (.45, .45, .55), .1); b.ball('body', s(0, .75, .60), (.44, .25, .56), .1); b.ball('body', s(0, .38, .32), (.42, .30, .30), .08); b.ball('body', s(0, .56, .32), (.42, .30, .30), .08); tail(b, s, [(.05, .60, .045), (.035, .50, .04), (.032, .42, .032), (.035, .34, .034), (.034, .27, .025)])
        tuskers(b, s, [(1.14, .74, .115), (1.18, .62, .095), (1.204, .50, .075), (1.207, .35, .058), (1.225, .21, .046), (1.335, .09, .034)], ((.180, .965, .79), (.045, .025, .07), 26), [(.84, .66, .20), (.90, .68, .18), (.945, .70, .16)]); b.ball('head0', s(0, 1.05, .76), (.27, .24, .36), .05); b.ball('head0', s(0, 1.045, .89), (.25, .23, .19), .05); b.cone('head0', s(.085, 1.10, .67), .05 * s.h, s(.104, 1.15, .53), .04 * s.h, .03, mir=True)
        legs(b, s, ((.14, .755, .57), (.10, .12, .20), (.130, .752, .30), (.118, .760, .08), (.118, .80, .035)), ((.125, .20, .52), (.10, .13, .20), (.124, .194, .27), (.118, .190, .08), (.118, .24, .035)), (.105, .08, .078))
    feet = [(s(x, u, .04), .25, .5) for x, u in ((.118, .78), (-.118, .78), (.118, .21), (-.118, .21))]; e0 = s(.18, .965, .79)
    hang(b, 'mammoth', s.place, tris, [(s(0, 1.14, .66), .38, .92), (s(0, 1.26, .15), .28, .6), (e0, .17, .7), (left(e0), .17, .7), (s(0, .47, .24), .62, .55), (s(0, .93, .42), .30, .55), *feet], soft=.07, guide=guide, jaw=m.jaw); m.weights(); thin_ears(b, .150 * s.h, .060, .62 * s.h); m.inside()
    e = s(.1125, 1.146, .733); b.eye('head0', e, .0245, (1, .6, .0), .5, 1., rim=.4); hoofs(b, 'mammoth', s, (.36, .29, .22)); n = len(b.bits); horns(b, 'mammoth', s, 'tusks', 'Bone', 'Tusks', grow=(s(.104, 1.142, .53), tusk)); around(b, n, s, [np.array((.104, 1.142, .53)) + (np.array(p) - (.104, 1.142, .53)) * tusk for p in ((.104, 1.138, .545), (.122, 1.160, .475), (.168, 1.208, .392), (.234, 1.280, .325), (.306, 1.375, .298), (.360, 1.470, .312), (.383, 1.545, .365), (.362, 1.580, .445), (.295, 1.568, .535))]); m.tongue((1.05, 1.075, 1.10), .026, .012)
    EYE, BROW, EAR, SOCKET, TIP = s(.117, 1.146, .733), s(0, 1.262, .60), s(.185, .962, .79), s(.10, 1.150, .515), s(0, 1.345, .085)
    marks = dict(right=[((1.146, .733), EYE), ((1.262, .60), BROW), ((.968, .79), EAR), ((1.155, .505), SOCKET), ((1.345, .08), TIP)],
                 front=[((.297, .733), EYE), ((.522, .733), left(EYE)), ((.41, .04), s(0, 1.355, .085)), ((.235, .795), EAR), ((.585, .795), left(EAR)), ((.300, .515), SOCKET), ((.520, .515), left(SOCKET)), ((.41, .93), s(0, 1.155, .92))])
    def after(C, P, N, h):
        u, v = s.u(P[:, 1]), P[:, 2] / s.h; k = (h > .4) * smooth(u, 1.115, 1.14) * smooth(v, .27, .31) * smooth(-v, -.525, -.50) * smooth(np.abs(N[:, 0]), .30, .55); C = over(C, k, dyed(f, P, s, (-.75, .06), (.070, .044, .030)))
        C = body_hidden(f, C, P, N, s, h, (.93, .69, 1.12, 1.0), ((.30, .60, .30, .80, (-.085, 0.)), (.52, .95, .16, .9)), (.105, .066, .044), SHEET); Q = P * (1, 1, -1) + (0, 0, .58 * s.h); F = P.copy(); F[:, 1] = s.y(.700 + .55 * np.clip(np.abs(P[:, 0]) / s.h, 0, .19)); C = over(C, smooth(N[:, 1], .15, .45) * smooth(u, .70, .74) * smooth(-u, -.90, -.87) * smooth(v, .055, .075) * smooth(-v, -.36, -.28) * (h < .3), side_look(f, F, s) * .85); C = over(C, smooth(-v, -.305, -.275) * smooth(u, .262, .285) * smooth(-u, -.690, -.665) * (h < .1), side_look(f, Q, s) * .8) # the hanging hair is longer than the sheet's: mirrored at the edge of its belly
        return rim(m.lips(C, P, h, (.03, .02, .016), .003, .004), P, e, .0245, (.030, .022, .018), 1.7)
    f = lip_aside(ear_near(exact_top(exact(Fur(b, 'mammoth', marks, 'Beasts_Mammoth'), s, marks), s, 1.585), b, s, SHEET), b, s, 1.15, .60); f.under = (.03, .3); f.lay(bake=bake, after=after, high=.64, top=3.2, at=88, lit=.30, face=.5)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def mammoth_old(P):
    """An old bull: a higher hump and crown, longer hair at the belly."""
    P = P.copy(); s = MAMMOTH; y = P[:, 1]; up = smooth(P[:, 2], .9, 1.6); P[:, 2] += up * .085 * bell(y, s.y(.76), .30); P[:, 2] += .055 * bell(y, s.y(1.045), .20) * smooth(P[:, 2], 1.62, 1.88); P[:, 0] *= 1 + .05 * smooth(P[:, 2], .5, .9) * bell(y, s.y(.72), .4); P[:, 2] -= .075 * bell(y, s.y(.47), .26) * smooth(-P[:, 2], -.75, -.45) * smooth(P[:, 2], .34, .42); return P
def mammoth_young(P):
    """A cow: a rounder back, a lower crown, a lighter build."""
    P = P.copy(); s = MAMMOTH; y = P[:, 1]; up = smooth(P[:, 2], .9, 1.5); P[:, 2] += up * (.055 * bell(y, s.y(.35), .40) - .055 * bell(y, s.y(.76), .28)); P[:, 2] -= .050 * bell(y, s.y(1.045), .22) * smooth(P[:, 2], 1.60, 1.88); P[:, 0] *= 1 - .07 * smooth(P[:, 2], .5, .9); return P

MAKE = {
    'Boar_1': (boar, dict(bake=True)), # as on the sheet
    'Boar_2': (boar, dict(warp=boar_old, tusk=1.35, crest=.105)), # an old male
    'Boar_3': (boar, dict(warp=boar_young, tusk=.68, crest=.065)), # a young one
    'Cow_1': (cow, dict(bake=True)), # a milk cow, as on the sheet
    'Cow_2': (cow, dict(warp=cow_beef, horn=(1.75, 1.3, 1.45))), # one for meat, with long horns
    'Cow_3': (cow, dict(warp=cow_small, horn=.72)), # a small one
    'Bull_1': (bull, dict(bake=True)), # as on the sheet
    'Bull_2': (bull, dict(warp=bull_heavy, horn=(.80, .85, .85))), # a heavy one with short horns
    'Bull_3': (bull, dict(warp=bull_young, horn=(1.18, 1.15, 1.25))), # a young one with wide horns
    'Sheep_1': (sheep, dict(bake=True)), # as on the sheet
    'Sheep_2': (sheep, dict(warp=sheep_ram, horn=1.12)), # a ram with curled horns
    'Sheep_3': (sheep, dict(shape='sheepshorn')), # one that was shorn
    'Goat_1': (goat, dict(bake=True)), # as on the sheet
    'Goat_2': (goat, dict(warp=goat_wild, horn=(1.35, 1.55, 1.60))), # a wild buck with great horns
    'Goat_3': (goat, dict(warp=goat_small, horn=.60)), # a small milk goat
    'Elephant_1': (elephant, dict(bake=True)), # as on the sheet
    'Elephant_2': (elephant, dict(warp=elephant_old, tusk=1.45)), # an old bull
    'Elephant_3': (elephant, dict(warp=elephant_small, tusk=.55, ear=.70)), # a smaller kind with small ears
    'Rhino_1': (rhino, dict(bake=True)), # as on the sheet
    'Rhino_2': (rhino, dict(warp=rhino_great, horn=(1.15, 1.25, 1.38), back=1.35)), # a great one with long horns
    'Rhino_3': (rhino, dict(warp=rhino_lean, horn=.74, back=(1.0, 1.0, .75))), # a lighter one with short horns
    'Mammoth_1': (mammoth, dict(bake=True)), # as on the sheet
    'Mammoth_2': (mammoth, dict(warp=mammoth_old, tusk=1.18)), # an old bull
    'Mammoth_3': (mammoth, dict(warp=mammoth_young, tusk=.68)), # a cow
    'Pig_1': (pig, dict(bake=True)), # as on the sheet
    'Pig_2': (pig, dict(warp=pig_fat)), # a fat one with hanging ears
    'Pig_3': (pig, dict(warp=pig_lean, tusk=.6)), # an old, half wild kind
}
def make(n, **k): f, q = MAKE[n]; f(n, **{**q, **k})
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
