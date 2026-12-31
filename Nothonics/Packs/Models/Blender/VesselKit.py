"""Tools for the smaller vessels (Vessels.py): their lines, planks, decks, spars and ropes. In the space of the ship: x to the right, y up
from the water at rest, -z ahead.

What the program (Seafaring's VesselShape.cpp) reads from the files:
  p<n>_<what>   a part that can break off and be walked on, numbered without a gap: closed, and without dents, since it is hit as its hull
                without them. what: plank (keeps the water out; mended with boards), deck (mended with boards), keel, post, ram, mast and
                spar (take a shipyard), anything else (comes back when it is mended)
  on<n>_<what>  hangs on that part, only to look at
  yard0         around its own place, that turns with the sail; bundle0: the same sail furled; its corners are the empties sail0_0 … sail0_3
  rudder0 …     turns around its own y;  oar<k>_<bank>: at its lock, laid out along +x
  door0, door1  the leaves of the cabin's door, left and right, around their hinges
  empties       deck (the main one), deck1 and deck2 (those below it), stair<k>_a and _b (where one stands before going down a
                stair, and at its foot), cabin (its front, in the middle of the floor), castle_a and _b (the foot
                and the top of the stair to the deck over it), helm, post<k>, rail<k> (where boarders stand first), rope<k>_<from>: from a corner (c0 … c3) or an end of the yard
                (y0, y1) of the sail to there, flag0, light
  <Kind>Hull_n_solid: `lines`, the hull as one closed body, for floating and for what is inside of it"""
from SeaTools import *
from ShipRig import block, coil

def tab(xs, ys):
    """A soft curve through these points that never swings beyond them."""
    xs, ys = np.array(xs, float), np.array(ys, float); h = np.diff(xs); d = np.diff(ys) / h; m = np.zeros(len(xs)); m[0], m[-1] = d[0], d[-1]
    for i in range(1, len(xs) - 1): m[i] = 0 if d[i - 1] * d[i] <= 0 else 2 * d[i - 1] * d[i] / (d[i - 1] + d[i])
    def at(x):
        x = min(max(x, xs[0]), xs[-1]); i = min(max(int(np.searchsorted(xs, x)) - 1, 0), len(h) - 1); t = (x - xs[i]) / h[i]; a = t * t * (3 - 2 * t)
        return float(ys[i] * (1 - a) + ys[i + 1] * a + h[i] * (m[i] * t * (1 - t) ** 2 - m[i + 1] * t * t * (1 - t)))
    return at

class Lines:
    """The hull. s: from the stem (0) to the sternpost (1); v: from the keel (0) to the upper edge (1), by the length around the middle.
    half: half the width of the upper edge; stem, stern: z at a height; mid, fore, aft: sections as (share of the width, share of the height)."""
    def __init__(o, keel, top, half, stem, stern, mid, fore, aft, ends=(.42, .6)):
        """ends: until where the fore section reaches, and from where on the after one: near 0 and 1 the hull is roomy as far as that."""
        o.ends = ends; o.keel, o.top, o.half, o.stem, o.stern = keel, top, half, stem, stern; M = np.array(mid, float); w, t = half(.5), top(.5) - keel(.5); arc = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(M * [w, t], axis=0), axis=1))]); q = np.linspace(0, 1, 41)
        o.q = q; o.mid = np.stack([np.interp(q, arc / arc[-1], M[:, i]) for i in (0, 1)], 1)
        def even(S): S = np.array(S, float); a = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(S * [w * .6, t], axis=0), axis=1))]); return np.stack([np.interp(q, a / a[-1], S[:, i]) for i in (0, 1)], 1)
        o.fore, o.aft = even(fore), even(aft)
        k = np.array([.25, .5, .25]) # corners of the tables become round
        for S in (o.mid, o.fore, o.aft): S[1:-1] = np.stack([np.convolve(S[:, i], k, 'valid') for i in (0, 1)], 1); S[1:-1] = np.stack([np.convolve(S[:, i], k, 'valid') for i in (0, 1)], 1)
    def sec(o, s, v):
        f, a = 1 - step(.0, o.ends[0], s), step(o.ends[1], 1., s); S = o.mid * (1 - f - a) + o.fore * f + o.aft * a; return float(np.interp(v, o.q, S[:, 0])), float(np.interp(v, o.q, S[:, 1]))
    def at(o, side, s, v, d=0.):
        x, h = o.sec(s, min(v, 1.)); k, t = o.keel(s), o.top(s); y = k + (t - k) * h + max(v - 1, 0.); p = V3(side * o.half(s) * x, y, lerp(o.stem(y), o.stern(y), s)); return p + o.out(side, s, v) * d if d else p
    def out(o, side, s, v):
        a, b = o.at(side, min(s + .01, 1), v) - o.at(side, max(s - .01, 0), v), o.at(side, s, min(v + .03, 1)) - o.at(side, s, max(min(v, 1) - .03, 0)); n = np.cross(a, b); n = n if n[0] * side > 0 else -n; return unit(n + V3(side * 1e-5, 0, 0))
    def s(o, z, y): return sat((z - o.stem(y)) / (o.stern(y) - o.stem(y)))
    def v(o, s, y):
        k, t = o.keel(s), o.top(s); return float(np.interp((y - k) / (t - k), [o.sec(s, q)[1] for q in o.q[::2]], o.q[::2]))
    def width(o, y, z): s = o.s(z, y); k = o.keel(s); return 0. if y <= k else abs(o.at(1, s, o.v(s, min(y, o.top(s))))[0])
    def beside(o, y, z, r, inn=.1): return max(min(o.width(y + .05, z + d) for d in (-r, 0, r)) - inn - r, 0.) # how far out something with this radius stands on a floor
    def edge(o, z): # height of the upper edge there
        s = .5
        for _ in range(6): s = o.s(z, o.top(s))
        return o.top(s)
    def closed(o, name='lines', along=40, up=12):
        p = Piece(name); p.loft([[o.at(-1, s, v) for v in np.linspace(1, 0, up + 1)] + [o.at(1, s, v) for v in np.linspace(0, 1, up + 1)[1:]] for s in np.linspace(0, 1, along + 1)], 'WoodOak'); return p

def short(C):
    """Where the bottom rises and narrows toward the ends its planks are half as long: a long one is hit as its hull without dents, which
    reaches up through the floor above it."""
    return [s for a, b in zip(C, C[1:]) for s in ([a, (a + b) / 2] if a < .24 or b > .7 else [a])] + [C[-1]]

class Vessel:
    def __init__(o, name, n, lines): o.name, o.n, o.h = name, n, lines; o.parts = []; o.more = {}; o.turning = []; o.spots = {}; o.where = []; o.old = n == 2
    def piece(o, rough=.003): return Piece('piece', rough)
    def put(o, p, what, file='Hull'): i = len(o.parts); p.name = f'p{i:03d}_{what}'; o.parts.append(p); o.where.append(file); return i
    def hang(o, part, name, p, file='Deck'): p.name = f'on{part}_{name}'; o.more.setdefault(file, []).append(p)
    def turn(o, p, at, frame=ONE, name=None, like=None): o.turning.append((p, at, frame, name or p.name, like))
    # ------------------------------------------------ the hull
    def plank(o, side, s0, s1, v0, v1, mat, thick=.045, lap=0., seam=.012, steps=None, what='plank', out=0., nails=False, inner=None, strakes=1):
        h = o.h; SS = [s0] + [i / 26 for i in range(1, 26) if s0 + .008 < i / 26 < s1 - .008] + [s1]; n = len(SS) - 1; R = [] # the same places for all rows, or there are slits between them
        wob = .004 if o.old else .0015; sh = rnd(-1, 1) * wob; p = o.piece(0); va, vb = [v if callable(v) else (lambda s, v=v: v) for v in (v0, v1)]
        for i in range(n + 1):
            s = SS[i]; d = out + sh + rnd(-.5, .5) * wob; f = lambda v, q: h.at(side, s, min(v, 1), q); a, b = va(s), vb(s); w = (b - a) / strakes; e = w * .07; P = [f(a - (w * .09 if lap else 0), lap + d - seam)]
            for j in range(strakes): c = a + w * j; P += [f(c + e, lap + d), f(c + w - e, d + lap * .12), f(c + w, d - seam * .8)]
            ov = .035 / (h.top(s) - h.keel(s) + h.half(s)); R.append(P + [f(b + ov, d - thick), f(max(a - (w * .09 if lap else ov), 0), d - thick)]) # smooth inside: people climb whatever has ledges
        k = 3 * strakes; p.loft(R, mat, mats=[mat] * (k + 1) + [inner or mat, mat]); d = out + sh; v0, v1 = va((s0 + s1) / 2), vb((s0 + s1) / 2)
        if nails:
            m = max(2, int((s1 - s0) * 40 + .5))
            for i in range(1, m):
                s = lerp(s0, s1, i / m); v = v0 + (v1 - v0) * .14; p.studs([h.at(side, s, v, lap + d + .001)], h.out(side, s, v), .012, 'Iron', 4)
        return o.put(p, what)
    def sides(o, rows, lengths, mats, v0=.02, v1=1., first=0., last=1., halves=True, **k):
        """Rows of planks whose ends do not lie above each other. Returns the numbers of the parts, by (side, row)."""
        E = np.linspace(v0, v1, rows + 1); out = {}
        for side in (-1, 1):
            for r in range(rows):
                sh = (0, .5, .25, .75)[r % 4]; C = short([first] + [lerp(first, last, (i + sh) / lengths) for i in range(lengths + 1) if .06 < (i + sh) / lengths < .94] + [last]) if halves else [first] + [lerp(first, last, (i + sh) / lengths) for i in range(lengths + 1) if .06 < (i + sh) / lengths < .94] + [last]
                out[side, r] = [o.plank(side, a, b, E[r], E[r + 1], mats(r, side), **k) for a, b in zip(C, C[1:])]
        return out
    def backbone(o, mat, wide=.16, deep=.24, stem=.6, stern=.5, pieces=2):
        """Keel, stem and sternpost. stem, stern: how far they rise over the edge."""
        h = o.h; k = []; S = np.linspace(.0, 1., pieces * 5 + 1)
        for i in range(pieces): p = o.piece(); p.beam([V3(0, h.keel(s) - deep * .25, lerp(h.stem(h.keel(s)), h.stern(h.keel(s)), s)) for s in S[i * 5:i * 5 + 6]], (1, 0, 0), wide, deep, mat, OCT(.14)); k.append(o.put(p, 'keel'))
        for zf, s, up, e in ((h.stem, 0., stem, -1), (h.stern, 1., stern, 1)):
            Y = np.linspace(h.keel(s) - deep * .3, h.top(s) + up, 9); m = 4
            for a, b in ((0, m), (m, 8)): p = o.piece(); p.beam([V3(0, y, zf(y) + e * deep * .3) for y in Y[a:b + 1]], (1, 0, 0), wide, deep, mat, OCT(.18)); k.append(o.put(p, 'post'))
        return k # the keel's pieces, stem below and above, sternpost below and above
    def ribs(o, part, ss, mat, wide=.09, high=.07, thick=.05, v0=.03, v1=.97, file='Hull', steps=7):
        """Only to look at: as parts they would fill the round of the hull."""
        p = o.piece()
        for s in ss:
            for side in (-1, 1): p.beam([o.h.at(side, s, v, -thick - high * .45) for v in np.linspace(v0, v1, steps)], (0, 0, 1), wide, high, mat, OCT(.15))
        o.hang(part, 'ribs', p, file)
    def gunwale(o, mat, wide=.12, high=.07, runs=5, s0=0., s1=1., up=0., inn=.03, file='Hull', shape=CAPRAIL):
        for side in (-1, 1):
            for a, b in zip(np.linspace(s0, s1, runs + 1), np.linspace(s0, s1, runs + 1)[1:]): p = o.piece(); p.beam([o.h.at(side, s, 1) + V3(-side * inn, up, 0) for s in np.linspace(a, b, 6 if runs < 8 else 3)], (1, 0, 0), wide, high, mat, shape); o.put(p, 'gunwale', file)
    def wale(o, v, mat, wide=.07, high=.11, runs=4, s0=0., s1=1., file='Hull', name='wale', out=0.):
        """A thicker strake outside, to look at."""
        for side in (-1, 1):
            p = o.piece(); p.beam([o.h.at(side, s, v(s) if callable(v) else v, wide * .3 + out) for s in np.linspace(s0, s1, 28)], (0, 1, 0), high, wide, mat, OCT(.22)); o.hang(o.near(side), name, p, file)
    def near(o, side):
        """A plank in the middle of that side, for what hangs on the hull."""
        for i, p in enumerate(o.parts):
            if p.name.endswith('_plank'): c = np.concatenate(p.V).mean(0); 
            else: continue
            if c[0] * side > .6 * o.h.half(.5) and abs(c[2]) < 2: return i
        return 0
    # ------------------------------------------------ decks
    def boards(o, y, z0, z1, x0, x1, rows, lengths, mat, thick=.05, inset=.05, wide=None, group=2, file='Deck', what='deck', gap=.007, shift=True, lean=0.):
        """Boards along the ship whose tops are at y, `group` of them in a part, from x0 to x1 and never beyond the hull."""
        wide = wide or (lambda z: o.h.width(y - .02, z) - inset); W = (x1 - x0) / rows; G = [range(i, min(i + group, rows)) for i in range(0, rows, group)]; N = []
        for g, rr in enumerate(G):
            sh = .5 if shift and g % 2 and lengths > 1 else 0; C = [z0] + [lerp(z0, z1, (i + sh) / lengths) for i in range(1 if not sh else 0, lengths + 1) if .04 < (i + sh) / lengths < .96] + [z1]
            for a, b in zip(C, C[1:]):
                p = o.piece(); full = False
                for r in rr:
                    l0, r0 = x0 + W * r + gap / 2, x0 + W * (r + 1) - gap / 2; L, R = [], []
                    for z in np.linspace(a + gap / 2, b - gap / 2, 9):
                        w = wide(z); l, q = max(l0, -w), min(r0, w)
                        if q - l > .025: L.append((l, z)); R.append((q, z))
                    if len(L) < 2: continue
                    keep = lambda P: [P[0]] + [P[i] for i in range(1, len(P) - 1) if abs((P[i][0] - P[i - 1][0]) - (P[i + 1][0] - P[i][0])) > 1e-4] + [P[-1]]
                    O = [(q, -z) for q, z in keep(L)] + [(q, -z) for q, z in keep(R)[::-1]]; d = rnd(-1, 1) * (.003 if o.old else .001); p.prism(O, thick, mat if not callable(mat) else mat(r), (0, y - thick / 2 + d, 0), about((1, 0, 0), -math.pi / 2), .006); full = True
                if full: N.append(o.put(p, what, file))
        return N
    def across(o, y, z0, z1, n, mat, thick=.05, inset=.06, group=3, holes=(), file='Deck', wide=None):
        """Boards from side to side."""
        W = (z1 - z0) / n; wide = wide or (lambda z: o.h.width(y - .02, z) - inset); N = []
        cuts = {round((z - z0) / W) for _, za, zb in holes for z in (za, zb)}; first = [0] # no part lies on both sides of a hole's edge: it would close the corner
        for i in range(1, n): first += [i] if i in cuts or i - first[-1] >= group else []
        for i, end in zip(first, first[1:] + [n]):
            parts = {-1: o.piece(), 1: o.piece()}; full = {-1: False, 1: False}
            for r in range(i, end):
                a, b = z0 + W * r + .004, z0 + W * (r + 1) - .004; q0, q1 = wide(a), wide(b); inner = max([hw for hw, za, zb in holes if a < zb - .01 and b > za + .01] or [0.]); d = rnd(-1, 1) * (.004 if o.old else .0015); j = rnd(-.3, .3) if not inner else 0
                for side in (-1, 1):
                    x = inner if inner else side * j; O = [(side * x if inner else j + side * .003, -a), (side * q0, -a), (side * q1, -b), (side * x if inner else j + side * .003, -b)]; parts[side].prism(O, thick, mat if not callable(mat) else mat(r), (0, y - thick / 2 + d, 0), about((1, 0, 0), -math.pi / 2), .007); full[side] = True
            N += [o.put(parts[s], 'deck', file) for s in (-1, 1) if full[s]]
        return N
    def beams(o, y, zs, mat, wide=.13, high=.13, proud=0., heads=None):
        for z in zs:
            w = o.h.width(y, z) + proud - (0 if proud else .05); p = o.piece(); p.box((2 * w, high, wide), mat, (0, y, z), edge=.016, along='x', ends=True)
            if heads:
                for s in (-1, 1): p.box((.05, high + .1, wide + .1), heads, (s * (w - proud + .02), y, z), edge=.014, ends=True); p.box((.035, .2, .05), heads, (s * (w - .07), y, z), about((1, 0, 0), .12), edge=.01, along='y')
            o.put(p, 'beam', 'Deck')
    def grating(o, y, x0, x1, z0, z1, mat, frame, file='Deck', cell=.115):
        """A lattice to walk on; one part."""
        p = o.piece(.001); X, Z = (x0 + x1) / 2, (z0 + z1) / 2; w, l = x1 - x0, z1 - z0; f = .055
        for s in (-1, 1): p.box((f, .06, l), frame, (X + s * (w - f) / 2, y - .03, Z), edge=.008, along='z'); p.box((w - 2 * f, .06, f), frame, (X, y - .03, Z + s * (l - f) / 2), edge=.008, along='x')
        m = max(2, round((w - 2 * f) / cell)); k = max(2, round((l - 2 * f) / cell))
        for i in range(1, m): p.plain((.032, .04, l - 2 * f), mat, (x0 + f + (w - 2 * f) * i / m, y - .03, Z), along='z')
        for i in range(1, k): p.plain((w - 2 * f, .03, .036), mat, (X, y - .017, z0 + f + (l - 2 * f) * i / k), along='x')
        return o.put(p, 'grating', file)
    def cargo(o, build, file='Deck', what='thing', hung=None):
        p = o.piece(); build(p); return o.hang(hung, what, p, file) if hung is not None else o.put(p, what, file)
    # ------------------------------------------------ below the deck
    def halfbeams(o, y, zs, x0, mat, wide=.12, deep=.12, file='Deck', within=None):
        """Beams from the sides to the carlings, whose tops are at y: whoever walks in the middle has none over their head. within: beyond
        these two places, where one walks along the sides too, they are flat."""
        for z in zs:
            high = deep if not within or within[0] < z < within[1] else .045
            for q in (-1, 1):
                w = o.h.width(y - high, z) - .04
                if w > x0 + .15: p = o.piece(); p.box((w - x0, high, wide), mat, (q * (w + x0) / 2, y - high / 2, z), edge=.014, along='x', ends=True); o.put(p, 'beam', file)
    def carlings(o, y, z0, z1, x, n, mat, file='Deck', high=.14):
        for q in (-1, 1):
            for a, b in zip(np.linspace(z0, z1, n + 1), np.linspace(z0, z1, n + 1)[1:]): p = o.piece(); p.box((.12, high, b - a - .004), mat, (q * x, y - high / 2, (a + b) / 2), edge=.014, along='z', ends=True); o.put(p, 'beam', file)
    def pillars(o, y0, y1, zs, x, mat, file, wide=.11):
        for z in zs:
            for q in (-1, 1): p = o.piece(); p.box((wide, y1 - y0 + .01, wide), mat, (q * x, (y0 + y1) / 2, z), edge=.022, along='y'); p.box((wide + .08, .07, wide + .08), 'WoodDark', (q * x, y0 + .035, z), edge=.014, ends=True); o.put(p, 'pillar', file)
    def stair(o, k, top, foot, z0, z1, x, tread, side, file='Deck', half=.6, steps=9):
        """A companionway from the deck at `top` to the one at `foot`: it begins at z0 and ends at z1. A coaming and a rail on the sides
        where one does not go down, so that nobody falls in who fights beside it."""
        d = 1 if z1 > z0 else -1; run = abs(z1 - z0); rise = (top - foot) / steps; deep = (run - .8) / (steps - .5); p = o.piece() # the opening goes on beyond its foot: there is a head above whoever comes down
        for i in range(1, steps): p.box((2 * half - .12, .05, deep + .03), tread, (x, top - rise * i - .025, z0 + d * deep * (i - .5)), edge=.01, along='x', ends=True)
        a, b = V3(x, top - rise * .55, z0 + d * .03), V3(x, foot + rise * .42, z0 + d * deep * (steps - 1.05))
        for q in (-1, 1): p.between(a + V3(q * (half - .035), -.06, 0), b + V3(q * (half - .035), -.06, 0), .05, .2, side)
        p.box((2 * half - .14, .1, .1), side, (x, top - .16, z0 + d * .03), edge=.01, along='x'); p.box((2 * half - .14, .06, .1), side, (x, foot + .028, z0 + d * (deep * (steps - 1) - .06)), edge=.01, along='x'); o.put(p, 'stair', file)
        r0, r1 = min(z0, z1) - .05, max(z0, z1) + .05; X = half + .065
        for q in (-1, 1):
            p = o.piece(); p.box((.1, .24, r1 - r0), side, (x + q * X, top + .04, (r0 + r1) / 2), edge=.012, along='z'); p.box((.08, .07, r1 - r0), tread, (x + q * X, top + .97, (r0 + r1) / 2), edge=.018, along='z', ends=True)
            for t in (.02, .34, .66, .98): p.box((.065, .84, .065), side, (x + q * X, top + .54, lerp(r0 + .03, r1 - .03, t)), edge=.012, along='y')
            p.box((.04, .06, r1 - r0), side, (x + q * X, top + .55, (r0 + r1) / 2), edge=.01, along='z'); o.put(p, 'coaming', file)
        z = z1 + d * .055; p = o.piece(); p.box((2 * half + .02, .17, .1), side, (x, top + .075, z), edge=.012, along='x'); p.box((2 * half + .02, .07, .08), tread, (x, top + .97, z), edge=.018, along='x'); p.box((2 * half + .02, .06, .04), side, (x, top + .55, z), edge=.01, along='x'); [p.box((.065, .84, .065), side, (x + q * half * .33, top + .54, z), edge=.012, along='y') for q in (-1, 1)]; o.put(p, 'coaming', file)
        p = o.piece(); p.box((2 * half - .004, .1, .08), side, (x, top - .05, z0 - d * .045), edge=.01, along='x'); o.put(p, 'sill', file); o.spots[f'stair{k}_a'] = V3(x, top, z0 - d * .55); o.spots[f'stair{k}_b'] = V3(x, foot, z1 + d * .3)
        q = o.piece(0) # a rope to hold on to
        for s in (-1, 1): q.rope((x + s * (half - .05), top + .75, z0 + d * .1), (x + s * (half - .05), foot + .85, z1 - d * .5), .016, .05, 6)
        o.hang(len(o.parts) - 2, 'handropes', q, file)
    def bulkhead(o, z, y0, y1, mat, batten, file, gap=0.):
        """A wall across the hull, of upright boards."""
        for q in (-1, 1):
            Y = np.linspace(y0, y1, 6); W = [max(o.h.width(y, z) - .06, .12) for y in Y]; p = o.piece(); p.prism([(q * gap, y0)] + [(q * w, y) for w, y in zip(W, Y)] + [(q * gap, y1)], .05, mat, (0, 0, z), edge=.006); o.put(p, 'wall', file); m = o.piece()
            for s in (-1, 1):
                for y in (lerp(y0, y1, .14), lerp(y0, y1, .85)): w = o.h.width(y, z) - .09; m.box((w, .1, .02), batten, (q * w / 2, y, z + s * .034), edge=.006, along='x')
                for i in range(1, 8):
                    x = i * .26
                    if x < min(W) - .05: m.plain((.012, y1 - y0 - .04, .006), 'WoodDark', (q * x, (y0 + y1) / 2, z + s * .0255), along='y')
            o.hang(len(o.parts) - 1, 'battens', m, file)
    def lamp(o, part, at, high, file, name='lamp'):
        """An iron lantern on a hook below a beam at `high`."""
        from ShipRig import small
        p = o.piece(0); at = V3(*at); small(p, at, 3, 'Iron'); p.tube([at + V3(0, .39, 0), V3(at[0], high, at[2])], .008, 'Iron', 5); o.hang(part, name, p, file); o.spots[f'light{sum(1 for k in o.spots if k.startswith("light"))}'] = at + V3(0, .14, 0)
    # ------------------------------------------------ masts, sails, ropes
    def mast(o, z, foot, y0, top, r, mat, bands=6, truck='WoodDark', splits=(1.6,), iron='Iron'):
        """y0: the deck. The parts are the heel up to `splits` above the deck, and the rest."""
        C = [foot] + [y0 + q for q in splits] + [top]; ids = []
        rad = lambda y: r * np.interp((y - y0) / (top - y0), (-.1, 0, .35, .8, 1), (1, 1, .97, .72, .5))
        for i, (a, b) in enumerate(zip(C, C[1:])):
            p = o.piece(0); Y = np.linspace(a, b, 5 if b - a > 3 else 3); p.tube([(0, y, z) for y in Y], [rad(y) for y in Y], mat, 14)
            if b == top: p.lathe([(rad(b) * .9, -.02), (rad(b) * 1.5, .02), (rad(b) * 1.6, .06), (rad(b) * 1.1, .11), (0, .13)], truck, (0, b, z), sides=12)
            ids.append(o.put(p, 'mast' if i == len(C) - 2 else 'foot', 'Rig'))
        q = o.piece(0)
        for y in np.linspace(y0 + .5, top - .8, bands): k = rad(y); q.lathe([(k + .002, -.045), (k + .012, -.035), (k + .012, .035), (k + .002, .045)], iron, (0, y, z), sides=14)
        o.hang(ids[-1], 'bands', q, 'Rig'); return ids[-1], rad
    def yard(o, at, half, r, mat, corners, gap=.5, slant=0., bow=0., part=0, blocks=3, brails=0, cut=None):
        """The spar, and its sail when it is furled. half: to the left and the right. corners: of the sail as set, from `at`."""
        a, b = half; p = o.piece(0); p.name = 'yard0'; line = lambda x: V3(x, slant * x + bow * (1 - (x / max(a, b)) ** 2), 0); xs = [-a, -a * .7, -a * .3, 0, b * .3, b * .7, b]; p.tube([line(x) for x in xs], [r * (1 - .5 * abs(x) / max(a, b)) for x in xs], mat, 10, caps='WoodEnd')
        n = int((a + b) / .42)
        for i in range(n + 1): x = lerp(-a * .94, b * .94, i / n); p.lathe([(r * (1 - .5 * abs(x) / max(a, b)) + .004, -.02), (r * (1 - .5 * abs(x) / max(a, b)) + .014, 0), (r * (1 - .5 * abs(x) / max(a, b)) + .004, .02)], 'Rope', line(x), about((0, 0, 1), math.pi / 2), 8)
        lash_ = lambda z: p.tube([V3(math.cos(t) * (r + .02), math.sin(t) * (r + .02), z) for t in np.linspace(0, math.tau, 11)[:-1]], .017, 'Rope', 5, closed=True)
        for x in (-.12, .12): p.tube([line(x) + V3(0, math.cos(t) * (r + .03), .11 + math.sin(t) * (r + .13)) for t in np.linspace(0, math.tau, 13)[:-1]], .02, 'Rope', 5, closed=True) # what holds it to the mast
        for t in range(blocks):
            for q, e in ((-1, a), (1, b)): x = q * e * (.95 - .3 * t); block(p, line(x) + V3(0, -.1, .03), (0, 1, .1), 1.05)
        block(p, (0, .16, .06), (0, 1, 0), 1.5); o.turn(p, V3(*at)); o.spots['sail_part'] = part
        c = [np.array(q, float) for q in corners]; k = o.piece(0); k.name = 'bundle0'; L0, L1 = c[0], c[1]; F = facing(L1 - L0); L = np.linalg.norm(L1 - L0); m = int(L * 8); sh = rnd(0, 9); R = []; big = .1 + .012 * L
        for i in range(m + 1):
            t = i / m; s = t * L; w = big * (.62 + .42 * abs(math.sin(s * math.pi / gap)) ** .6) * (.3 + .7 * math.sqrt(sat(7 * min(t, 1 - t)))); R.append([mix(L0, L1, t) + V3(0, -.05 - w * .6, 0) + F @ V3(math.cos(x) * w * (1 + .12 * math.sin(3 * x + s * 4 + sh)), math.sin(x) * w * 1.1 * (1 + .12 * math.sin(4 * x - s * 5)), 0) for x in [j / 11 * math.tau for j in range(11)]])
        k.loft(R, 'Canvas@sail')
        for i in range(1, int(L / gap)): q = mix(L0, L1, i * gap / L) + V3(0, -.05 - big * .55, 0); k.tube([q + F @ V3(math.cos(x) * big * .74, math.sin(x) * big * .95 + .03, 0) for x in [j / 9 * math.tau for j in range(9)]], .012, 'Rope', 4, closed=True)
        # The program makes it thin while the sail is set, so it is built level and turned by its node
        lean = about((0, 0, 1), math.atan2(L1[1] - L0[1], L1[0] - L0[0])); k.V = [np.asarray(v) @ lean for v in k.V]; k.angle = 70; o.turn(k, V3(0, 0, 0), lean, name='bundle0')
        for i, q in enumerate(c): o.spots[f'sail0_{i}'] = V3(*at) + q
    def shroud(o, p, a, b, r=.018, eyes=True, away=(0, 0, 1), dead=.4):
        """A standing rope from the side (a) to the mast (b), tightened with two blocks of wood or a tackle."""
        a, b = np.asarray(a, float), np.asarray(b, float); d = unit(b - a)
        if eyes == 'block': block(p, a + d * .16, d, 1.3); block(p, a + d * (.16 + dead), d, 1.3); [p.tube([a + d * .16 + V3(0, 0, q * .035), a + d * (.16 + dead) + V3(0, 0, q * .035)], .008, 'Rope', 4) for q in (-1, 0, 1)]; p.rope(a + d * (.2 + dead), b, r, sides=5); p.rope(a, a + d * .12, r, sides=5)
        elif eyes:
            for t in (.1, .1 + dead): p.lathe([(.04, -.03), (.066, 0), (.04, .03)], 'WoodDark', a + d * t, upto(unit(np.cross(d, away))), 8)
            [p.tube([a + d * .1 + V3(0, 0, q * .03), a + d * (.1 + dead) + V3(0, 0, q * .03)], .009, 'Rope', 4) for q in (-1, 0, 1)]; p.rope(a + d * (.1 + dead), b, r, sides=5); p.tube([a - V3(0, .06, 0), a + d * .09], .016, 'Iron', 5)
        else: p.rope(a, b, r, sides=5)
    def ratlines(o, p, A, B, n, r=.0095, t0=.12, t1=.86):
        for k in range(n): t = lerp(t0, t1, k / (n - 1)); C = [mix(a, b, t) for a, b in zip(A, B)]; P = [C[0]] ; [P.extend([(u + w) / 2 - V3(0, .02, 0), w]) for u, w in zip(C, C[1:])]; p.tube(P, r, 'Rope', 4)
    # ------------------------------------------------ out into the files
    def save(o, rays=18):
        files = {}; bpy.context.view_layer.update()
        for p, f in zip(o.parts, o.where): files.setdefault(f, []).append(p.make())
        for f, q in o.more.items(): files.setdefault(f, []).extend(p.make() for p in q)
        shaded([x for f, q in files.items() for x in q], rays, .5, .32)
        shape = {}
        for p, at, F, name, like in o.turning:
            if like and like in shape: x = shape[like].copy(); bpy.context.scene.collection.objects.link(x); x.name = name
            else:
                x = p.make(name); shaded([x], rays, .3, .4)
                if like: shape[like] = x
            C = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]], float); x.matrix_world = Matrix.Translation(C @ np.asarray(at, float)) @ Matrix((C @ np.asarray(F, float) @ C.T).tolist()).to_4x4(); files.setdefault('Rig', []).append(x)
        part = o.spots.pop('sail_part', None); S = [spot(k, v) for k, v in o.spots.items()]
        if part is not None: S.append(spot(f'sailon_{part}', (0, 0, 0)))
        files.setdefault('Rig', []).extend(S); bpy.context.view_layer.update()
        for f, q in files.items(): save(f'Ship/{o.name}{f}_{o.n}', q)
        c = o.h.closed().make('lines'); c.data.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); save(f'Ship/{o.name}Hull_{o.n}_solid', [c]); print('##', o.name, len(o.parts), 'parts', flush=True); return files, c
