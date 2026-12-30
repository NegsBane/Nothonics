"""The spread wing of a bird whose sheet shows its wings folded: feather by feather, each a thin blade of its own, with the colors that the sheet has where such feathers lie.
Seen while the bird flies; while it stands, the folded wing of the sculpture is there instead (Body(…, tucks=True) in Creatures_flesh.py).

    W = Wing(S, span=.98, chord=.30, …); W.put()          # both sides, on the joints of the spread wings; paints its two panels of the kind's picture

The wing lies flat, along +x for the right one: x from the shoulder outwards, y ahead. Lengths in meters."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from CreatureShape import *

class Wing:
    """root: the shoulder (joint of the right wing). span: from there to the tip. chord: how long the feathers of the arm are. wrist: where the hand begins, as a part of the span.
    primaries, secondaries: how many. long: of the longest feather of the hand, in spans. wide: of a feather. fingers: 0: a round closed wing … 1: the tips stand apart. sweep: how far the wrist lies ahead, in spans.
    quill, quill_under, covert, covert_under: f(t, s, k, q) -> linear colors: t from the root of the feather to its tip, s across (-1 … 1), k from the shoulder to the tip of the wing (0 … 1), q a number of each feather (0 … 1).
    taper: 0 … 1: the small feathers run out towards the tip instead of ending at once. The leading edge then never turns back towards the body. rows: of small feathers above, how far each reaches down the long ones. tint: the game's color that multiplies the picture, or None."""
    def __init__(s, S, root, span, chord, wrist=.42, primaries=10, secondaries=11, long=.46, wide=.085, fingers=.5, sweep=.10, tips=None, quill=None, quill_under=None, covert=None, covert_under=None, rows=(.62, .46, .30), thick=.030, tint=None, seed=1, dense=1., lift=.05, slots=.55, taper=0., point=.20):
        s.S, s.root, s.span, s.tint, s.thick, s.dense, s.lift = S, np.array(root, float), span, tint, thick, dense, lift; q = np.random.RandomState(seed); s.wrist = wrist
        s.lead = np.array([(-.04, -.01), (.10, .035), (.24, .3 * sweep + .02), (wrist, sweep), (.60, sweep * .92), *(((.78, sweep * .55), (.90, sweep * .10)) if not taper else ((.70, sweep * .74), (.76, sweep * .40))), (1 - long * .42, -sweep * .25)]) * span; s.lead_ = bend([(x, y, 0) for x, y in s.lead], 6)[:, :2]; run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(s.lead_, axis=0), axis=1))]); s.run = run / run[-1]
        s.on = lambda k: np.stack([np.interp(k, s.run, s.lead_[:, 0]), np.interp(k, s.run, s.lead_[:, 1])], -1); kw = float(np.interp(wrist * span, s.lead_[:, 0], s.run)); Q = []
        for i in range(secondaries): t = i / max(secondaries - 1, 1); k = .03 + (kw - .03) * t; a = math.radians(-6 + 12 * t); Q.append(dict(at=s.on(k) - (0, .012 * span), way=np.array((math.sin(a), -math.cos(a))), long=chord * (.90 + .10 * math.sin(math.pi * (.15 + .7 * t))) * q.uniform(.97, 1.03), wide=wide * 1.18 * span, tip=.80, cut=0., k=k, q=q.uniform(), hand=False))
        for i in range(primaries): # they turn from backwards to outwards, and are longest near the leading edge
            t = i / (primaries - 1); k = kw + (1 - kw) * (.04 + .96 * t ** .92); a = math.radians(8 + 72 * t ** 1.05); L = (chord * (1 - t) ** 1.6 + long * span * (1 - (1 - t) ** 1.6)) * (1 - .10 * max(0, t - .8) / .2 * (1 if tips is None else tips)); Q.append(dict(at=s.on(k) - np.array((0, .010 * span)) * (1 - t), way=np.array((math.sin(a), -math.cos(a))), long=L * q.uniform(.98, 1.02), wide=wide * span * (1.08 - .12 * t), tip=.62, cut=fingers * smooth(np.array(t), .25, .75), k=k, q=q.uniform(), hand=True))
        s.taper = taper; s.Q = Q; s.kw = kw; s.rows = rows; s.slots = slots; s.point = point; s.f = (quill, quill_under or quill, covert, covert_under or covert)
    def half(s, Q, t):
        """Half the width of a feather along it: the hand's are cut narrower beyond the middle, so that they stand apart like fingers."""
        t = np.asarray(t, float); w = Q['wide'] / 2 * np.minimum(1, .45 + 2.6 * t) * np.sqrt(np.clip(1 - np.clip((t - Q['tip']) / (1.0001 - Q['tip']), 0, 1) ** 2.2, 0, 1)); return w * (1 - s.slots * Q['cut'] * smooth(t, .38, .62))
    def blade(s, Q, i, n=6):
        """Upper and lower side of one feather: 3 points across, a little arched."""
        t = .16 + .84 * (1 - (1 - np.linspace(0, 1, n + 1)) ** 1.55); sd = np.array((Q['way'][1], -Q['way'][0])); sd = -sd if sd[0] < 0 else sd; hw = np.maximum(s.half(Q, t), .0012); hw[-1] = Q['wide'] * s.point * (1 - .4 * Q['cut']); c = Q['at'] + np.outer(t * Q['long'], Q['way']); z = .030 * Q['long'] * np.sin(t * math.pi) - s.lift * Q['long'] * t ** 2 - .0010 * s.span * (i % 2); e = .0020 * s.span; V = []
        for j, x in enumerate((-1, 0, 1)): V.append(np.concatenate([c + sd * (x * hw)[:, None], (z + (e if x == 0 else 0) + .0075 * s.span * x * smooth(t, 0, .35))[:, None]], 1))
        V = np.stack(V, 1).reshape(-1, 3); F = np.array([f for a in range(n) for j in range(2) for k in [a * 3 + j] for f in ((k, k + 1, k + 4), (k, k + 4, k + 3))]); nn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); F = F if nn[:, 2].sum() > 0 else F[:, ::-1]; return V, F
    def paint(s, under):
        """The wing seen from above, or from below, as a picture: the feather that lies on top at each place."""
        quill, covert = (s.f[1], s.f[3]) if under else (s.f[0], s.f[2]); order = list(range(len(s.Q)))
        def f(u):
            C = np.zeros((len(u), 3)); C[:] = quill(np.full(1, .4), np.zeros(1), np.full(1, .5), np.full(1, .5)); best = np.full(len(u), 9.); done = np.zeros(len(u), bool)
            # from above each long feather lies over the next one outwards; from below the other way around
            for i in (order if not under else order[::-1]):
                Q = s.Q[i]; d = u - Q['at']; t = d @ Q['way'] / Q['long']; sd = np.array((Q['way'][1], -Q['way'][0])); sd = -sd if sd[0] < 0 else sd; hw = np.maximum(s.half(Q, np.clip(t, 0, 1)), 1e-4); x = d @ sd / hw; on = (t > -.05) & (t < 1.03) & (np.abs(x) < 1.) & ~done; out = np.maximum(np.abs(x) - 1, 0) * hw + np.maximum(t - 1, 0) * Q['long']; near = (out < .022 * s.span) & (t > -.05) & (out < best) & ~done & ~on; pick = on | near
                if not pick.any(): continue
                c = quill(np.clip(t[pick], 0, 1), np.clip(x[pick], -1, 1), np.full(pick.sum(), Q['k']), np.full(pick.sum(), Q['q'])); inner = -x[pick] if not under else x[pick]; c = c * (1 - .34 * np.exp(-((1 - np.abs(x[pick])) / .13) ** 2) * (x[pick] * (1 if not under else -1) > 0))[:, None] * (1 - .12 * smooth(np.abs(x[pick]), .0, .06) + .12)[:, None]; C[pick] = c; best[pick] = np.where(on[pick], 0, out[pick]); done |= on
            k = np.interp(u[:, 0], s.lead_[:, 0], s.run); lead = np.interp(u[:, 0], s.lead_[:, 0], s.lead_[:, 1]); deep = lead - u[:, 1]; cl = s._chord(k)
            for r, reach in enumerate(s.rows): # small feathers in rows, the upper ones over the lower
                n = (17, 21, 26, 30)[min(r, 3)]; reach_ = reach * cl * s._out(k); a = k * n + .5 * (r % 2); j = np.floor(a); x = (a - j) * 2 - 1; e = reach_ * (1 - .20 * np.abs(x) ** 2.4 + .05 * np.sin(j * 7.3)); top = reach_ - (reach_ - (s.rows[r + 1] * cl * s._out(k) if r + 1 < len(s.rows) else 0)) * 1.7; m = (deep < e) & (k < .985) & (u[:, 0] < s.lead_[-1, 0]) & ((deep > -.012 * s.span) | (k < .6) | (s.taper == 0))
                if m.any(): t = np.clip((deep - top) / np.maximum(e - top, 1e-5), 0, 1); c = covert(t[m], x[m], np.stack([k, np.clip(deep / np.maximum(s.rows[0] * cl, 1e-5), 0, 1)], 1)[m], (np.sin(j[m] * 12.9898 + r * 78.2) * 43758.5) % 1); c = c * ((.72 + .42 * t[m]) * (1 - .45 * np.exp(-((1 - t[m]) / .07) ** 2)) * (1 - .30 * np.exp(-((1 - np.abs(x[m])) / .10) ** 2)))[:, None]; C[m] = c
            return C
        return f
    def _out(s, k): return (1 - .35 * smooth(k, s.kw, 1.)) * (1 - s.taper * smooth(k, .68, .985)) # how much shorter the small feathers are towards the tip
    def _chord(s, k): return np.interp(k, [0, s.kw, 1], [s.Q[0]['long'], s.Q[len([q for q in s.Q if not q['hand']]) - 1]['long'], s.Q[-1]['long'] * .42])
    def arm(s, n=15, m=5):
        """The small feathers as one surface over the roots of the long ones, thick at its leading edge: above and below."""
        k = np.linspace(0, .99, n); L = s.on(k); reach = s.rows[0] * s._chord(k) * s._out(k) * .97; th = s.thick * (1 - .93 * smooth(k, .15, 1.)); out = []
        for up in (1, -1):
            V = []
            for j in range(m): t = (j / (m - 1)) ** 1.5; prof = math.sqrt(t) * (1 - t) * 2.2 + .10 * t; V.append(np.stack([L[:, 0], L[:, 1] - reach * t, up * (th * prof + .0075 * s.span * t ** .5 * (1 - smooth(k, .82, .97))) - (s.lift * .25) * reach * t], 1))
            V = np.stack(V, 1).reshape(-1, 3); F = np.array([f for a in range(n - 1) for j in range(m - 1) for i in [a * m + j] for f in ((i, i + 1, i + m + 1), (i, i + m + 1, i + m))]); nn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); F = F if nn[:, 2].sum() * up > 0 else F[:, ::-1]; out.append((V, F))
        return out
    def put(s, name='spread', segments=6, arm=(15, 5)):
        B = s.S.B; V, F, P, W_at = [], [], [], []; n = 0
        def add(v, f, panel, at): nonlocal n; V.append(v); F.append(f + n); P.extend([panel] * len(f)); W_at.append(at); n += len(v)
        for i, Q in enumerate(s.Q): v, f = s.blade(Q, i, segments); at = np.tile(Q['at'], (len(v), 1)); add(v, f, 'wing above', at); add(v - (0, 0, .0016 * s.span), f[:, ::-1], 'wing below', at)
        (a, fa), (b, fb) = s.arm(*arm); add(a, fa, 'wing above', a[:, :2]); add(b, fb, 'wing below', b[:, :2])
        V, F, at = np.concatenate(V), np.concatenate(F), np.concatenate(W_at); P = np.array(P); fn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); N = unit_(np.stack([np.bincount(F.ravel(), np.repeat(fn[:, j], 3), len(V)) for j in range(3)], 1)); N = unit_(N + (0, 0, 1) * np.sign(N[:, 2:]) * .6); flat = V[F][..., :2]; lo, hi = flat.reshape(-1, 2).min(0) - .004, flat.reshape(-1, 2).max(0) + .004
        for key, u in (('wing above', False), ('wing below', True)): s.S.panel(key, (*lo, *hi), s.paint(u), s.tint, s.dense * (1. if not u else .8))
        t = smooth(at[:, 0], (s.wrist - .07) * s.span, (s.wrist + .07) * s.span)
        for side, (j, o) in zip((-1, 1), B.spread): W = np.zeros((len(V), B.n)); W[:, o] = t; W[:, j] = 1 - t; M = np.array((side, 1, 1)); s.S.flat(f'{name}{side}', V * M + s.root * M, F if side > 0 else F[:, ::-1], N * M, W, P, flat if side > 0 else flat[:, ::-1], s.tint)

def patch(S, view, quad, core=1):
    """Colors from a piece of the sheet: quad: its four corners as the grid of that view shows them, for (a, b) = (0, 0), (1, 0), (1, 1), (0, 1). Returns f(a, b) -> linear colors; beyond its edges it goes on mirrored."""
    f = S.views[view]; Q = np.array(quad, float); i, j = (0, 2) if view in ('front', 'back') else (1, 2) if view in ('left', 'right') else (0, 1); P = np.zeros((4, 3)); P[:, [i, j]] = Q
    def g(a, b): a, b = [1 - np.abs(1 - np.mod(np.asarray(q, float), 2)) for q in (a, b)]; q = ((1 - a) * (1 - b))[:, None] * P[0] + (a * (1 - b))[:, None] * P[1] + (a * b)[:, None] * P[2] + ((1 - a) * b)[:, None] * P[3]; return ref.linear(f.sample(q, core=core)[0])
    return g
def quills(along, streak=.10, edge=None, rib=.35, bars=None, dark_tip=0.):
    """The colors of long feathers: along(a, b): a patch of the sheet whose a runs along such feathers; fine barbs, a darker rib in the middle, edge: (color, how much) of the rims, bars: (how many, how dark)."""
    def f(t, s, k, q):
        c = along(.22 + .73 * t, .5 + .30 * s * (.6 + .4 * q) + .37 * q); g = np.sin((t * 26 - np.abs(s) * 5 + q * 9) * math.tau * 1.0) * .5 + np.sin((t * 61 - np.abs(s) * 11 + q * 3) * math.tau) * .5; c = c * (1 + streak * g * smooth(np.abs(s), .05, .25))[:, None]; c = c * (1 - rib * np.exp(-(s / .07) ** 2) * (1 - .6 * t))[:, None]
        if bars: c = c * (1 - bars[1] * smooth(np.sin((t * bars[0] + .12 * np.abs(s) + .15 * q) * math.tau), .15, .55))[:, None]
        if dark_tip: c = c * (1 - dark_tip * smooth(t, .55, .95))[:, None]
        if edge: m = (edge[1] * smooth(np.abs(s), .72, .96))[:, None]; c = c * (1 - m) + np.array(edge[0]) * m
        return c
    return f
def coverts(field, edge=None, dark=.0):
    """The colors of the small feathers: field(a, b): a patch of the sheet, a from the shoulder to the tip of the wing, b from its leading edge backwards. Each feather takes the color of the place where it lies."""
    def f(t, s, k, q):
        c = field(k[:, 0], k[:, 1]); g = np.sin((t * 9 - np.abs(s) * 2.5 + q * 5) * math.tau); c = c * (1 + .06 * g)[:, None] * (1 - .18 * np.exp(-(s / .10) ** 2))[:, None] * (.94 + .12 * q)[:, None]
        if edge: m = (edge[1] * smooth(np.maximum(t, np.abs(s) * .97), .80, .95))[:, None]; c = c * (1 - m) + np.array(edge[0]) * m
        return c
    return f
