"""Walls with openings, windows, doors, timber framing and roofs for the houses. All of it is made to be seen from the front (-y)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from WorksKit import *

inner = [None]; CELL = [0] # for RoomKit.py
def face(k, w, d, z=0.):
    """The place of a side of a body w x d around the middle: 0 front, 1 right, 2 back, 3 left."""
    p, t = [((0, -d / 2, z), 0), ((w / 2, 0, z), 90), ((0, d / 2, z), 180), ((-w / 2, 0, z), -90)][k]; return at(p, (0, 0, t))
def quad(P, mat, uv=None): P = [tuple(q) for q in P]; add(P, [(0, 1, 2, 3)], uv or boxed(P, [(0, 1, 2, 3)]), mat, 30.)
def cutup(e, cell): return [a + (b - a) * i / n for a, b in zip(e, e[1:]) for n in [max(1, round((b - a) / cell))] for i in range(n)] + [e[-1]]
def under(P, top):
    """What of the outline (x, z) lies under the line z = top(x)."""
    out = []
    for i in range(len(P)):
        a, b = P[i - 1], P[i]; fa, fb = top(a[0]) - a[1], top(b[0]) - b[1]
        if (fa >= 0) != (fb >= 0): t = fa / (fa - fb); out.append((a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])))
        if fb >= 0: out.append(b)
    return out
def wall(w, h, holes=(), mat='Plaster', top=None, t=.16, z=0., cell=1., rev=None, bend=()):
    """A sheet w wide in the plane y = 0. holes: (x0, x1, z0, z1), they get sides t deep (one number, or one for each). top(x): the line of a gable; it may bend at x = 0 and at those in bend."""
    cell = 9 if far[0] else CELL[0] or cell
    X = cutup(sorted({-w / 2, w / 2, *([0.] if top else []), *[q for q in bend if abs(q) < w / 2], *[q for o in holes for q in o[:2]]}), cell); Z = cutup(sorted({z, z + h, *[q for o in holes for q in o[2:4]]}), cell); s = (rnd(0, 7), rnd(0, 7)); V = []; ix = {}; F = []; U = []
    def v(x, zz):
        k = (round(x, 4), round(zz, 4))
        if k not in ix: ix[k] = len(V); V.append((x, 0, zz))
        return ix[k]
    for a, b in zip(X, X[1:]):
        for c, d in zip(Z, Z[1:]):
            if any(o[0] < (a + b) / 2 < o[1] and o[2] < (c + d) / 2 < o[3] for o in holes): continue
            P = [(a, c), (b, c), (b, d), (a, d)]; P = under(P, top) if top else P; Q = []
            for q in P:
                if not Q or math.dist(q, Q[-1]) > 1e-4: Q.append(q)
            if len(Q) > 2 and math.dist(Q[0], Q[-1]) < 1e-4: Q.pop()
            if len(Q) > 2: F.append(tuple(v(*q) for q in Q)); U += [(q[0] + s[0], q[1] + s[1]) for q in Q]
    add(V, F, U, mat, 30.)
    for i, (a, b, c, d) in enumerate(holes):
        t_ = t[i] if isinstance(t, (list, tuple)) else t
        if not t_: continue # its sides are made elsewhere
        for P in ([(a, 0, c), (a, t_, c), (a, t_, d), (a, 0, d)], [(b, t_, c), (b, 0, c), (b, 0, d), (b, t_, d)], [(a, 0, c), (b, 0, c), (b, t_, c), (a, t_, c)], [(a, t_, d), (b, t_, d), (b, 0, d), (a, 0, d)]): quad(P, rev or mat)
def archfill(x, z, r, mat, t=.16, f=1., n=5):
    """Fills the two upper corners of an opening 2 r wide, so that it gets a round head. z: where the round part starts. f: how high it is against r."""
    A = [math.pi * i / (2 * n) for i in range(2 * n + 1)]; P = [(x + r * math.cos(a), z + r * f * math.sin(a)) for a in A]; H = z + r * f; F = []; V = []; U = []
    for p, q in zip(P, P[1:]):
        for Q in ([(q[0], 0, q[1]), (p[0], 0, p[1]), (p[0], 0, H), (q[0], 0, H)], [(p[0], 0, p[1]), (q[0], 0, q[1]), (q[0], t, q[1]), (p[0], t, p[1])])[:2 if t else 1]: f_ = tuple(range(len(V), len(V) + 4)); V += Q; F.append(f_); U += boxed(Q, [(0, 1, 2, 3)], (0, 0))
    add(V, F, U, mat, 40.)

def flowers(w, p, mat='WoodDark', n=16):
    """A box with flowers, its back at p."""
    x, y, z = p; bx((w, .16, .14), (x, y - .08, z + .07), mat=mat, c=.008, cuts=0); 
    if far[0]: return
    straws(n * 3, lambda: ((x + rnd(-.46, .46) * w, y - rnd(.03, .13), z + .12), (0, -.5, .7)), .16, .018, 'Moss')
    for _ in range(n): ball(rnd(.022, .036), (x + rnd(-.47, .47) * w, y - rnd(.03, .22), z + rnd(.17, .28)), pick('WoodPainted@accent', 'WoodPainted@accent', 'Linen'), 5, .7, 3)
def win(x, z, w, h, frame='WoodDark', kind='cross', n=(2, 3), shut=None, sill=None, head=None, box=False, y=.1, pane='Works_Pane', arch=0., t=.055, open=0.):
    """A window in an opening that starts at x (its middle), z. kind: cross, lead, bars. shut: material of the shutters. arch: radius of a round head. y: how deep the glass lies."""
    with at((x, 0, z)):
        W = w / 2; opens.append(dict(kind='win', M=T[-1].copy(), w=w, h=h, y=y, arch=arch, k=dict(frame=frame, kind=kind, n=n, pane=pane, t=t))) if inner[0] is None else 0
        if arch: A = [math.pi * i / 10 for i in range(11)]; P = [(-W, y, 0), (W, y, 0)] + [(arch * math.cos(a), y, h - arch + arch * math.sin(a)) for a in A]; add(P, [tuple(range(len(P)))], [(q[0], q[2]) for q in P], pane, 30.)
        else: quad([(-W, y, 0), (W, y, 0), (W, y, h), (-W, y, h)], pane, [(-W, 0), (W, 0), (W, h), (-W, h)])
        if not far[0]:
            Y = y - .02; k = dict(c=0, cuts=0, wear=0); hh = h - arch
            for s in (-1, 1): bx((t, .06, hh), (s * (W - t / 2), Y, hh / 2), mat=frame, **k)
            bx((w - 2 * t, .06, t), (0, Y, t / 2), mat=frame, **k)
            if arch: A = [math.pi * i / 8 for i in range(9)]; [prism([(r * math.cos(a), hh + r * math.sin(a)) for r, a in ((arch - t, p), (arch, p), (arch, q), (arch - t, q))], .06, mat=frame, p=(0, Y, 0)) for p, q in zip(A, A[1:])]
            else: bx((w - 2 * t, .06, t), (0, Y, h - t / 2), mat=frame, **k)
            top = lambda x: h - arch + math.sqrt(max(0, arch * arch - x * x)) if arch else h
            if kind == 'cross':
                for i in range(1, n[0]): q = -W + w * i / n[0]; bx((t * .7 if n[0] % 2 or i != n[0] // 2 else t, .045, top(q) - t), (q, Y, top(q) / 2), mat=frame, **k)
                for j in range(1, n[1]): bx((w - t * 2, .035, t * .55), (0, Y, h * j / n[1]), mat=frame, **k)
            if kind == 'lead':
                bx((t, .05, h - t), (0, Y, h / 2), mat=frame, **k); g = .2; a = W - t; b = h - t
                for x0 in ((-a, -t / 2), (t / 2, a)):
                    L, R = x0; m = int((b + R - L) / g)
                    for i in range(1, m + 1):
                        c = i * g
                        for s in (1, -1): # z = t + c - (x - L), cut to the field
                            u0, u1 = max(0, c - (b - t)), min(R - L, c)
                            if u1 - u0 > .03: f = lambda u: (L + u if s > 0 else R - u, Y + .012, t + c - u); bm(f(u0), f(u1), .012, .012, 'Iron', **k)
            if kind == 'bars': [bx((.03, .03, top(q) - .02), (q, Y - .03, top(q) / 2), mat='Iron', **k) for q in [-W + w * (i + 1) / (n[0] + 1) for i in range(n[0])]]; [bx((w, .02, .035), (0, Y - .03, h * (j + 1) / (n[1] + 1)), mat='Iron', **k) for j in range(n[1])]
        if sill: bx((w + .22, .2, .08), (0, -.02, -.035), mat=sill, c=.012, cuts=0)
        if head: bx((w + .34, .16, .17), (0, -.015, h + .085), mat=head, c=.015, cuts=0)
        if shut:
            for s in (-1, 1):
                q = W - .01
                with at((s * (W + .02), -.02, 0), (0, 0, s * open), (s, 1, 1)):
                    if far[0]: bx((q, .03, h), (q / 2, -.02, h / 2), mat=shut, c=0); continue
                    m = 3 if q < .5 else 4; [bx((q / m - .008, .028, h - .02), (q * (i + .5) / m, -.018, h / 2), mat=shut, c=.004, cuts=0, wear=.002) for i in range(m)]; [bx((q - .03, .02, .08), (q / 2, -.042, h * f), mat=shut, c=.004, cuts=0, wear=.001) for f in (.16, .84)]; bm((.05, -.042, h * .2), (q - .05, -.042, h * .8), .02, .06, shut, c=0, cuts=0); [bx((q * .5, .008, .03), (q * .25, -.056, h * f), mat='Iron', c=0, cuts=0) for f in (.16, .84)]
        if box: flowers(w + .1, (0, -.02, -.12 if sill else -.02))
def door(x, w, h, mat='WoodOak', y=.1, arch=0., style=0, iron='Iron', z=0., pair=False, hinge=-1):
    """A door in an opening. Its leaf is a node with the origin at the hinge (-1 is left); pair: two leaves that meet in the middle."""
    with at((x, y, z)):
        W = w / 2; hh = h - arch
        if far[0]: quad([(-W, 0, 0), (W, 0, 0), (W, 0, h), (-W, 0, h)], mat, [(0, -W), (0, W), (h, W), (h, -W)]); mark('door', (0, -y - .5, 0)); return
        opens.append(dict(kind='door', M=T[-1] @ Matrix.Translation((0, -y, 0)), w=w, h=h, y=y, arch=arch, k={})); top = lambda q: hh + math.sqrt(max(0, arch * arch - q * q)) - .012 if arch else h - .012; mark('door', (0, -y - .5, 0))
        for s, e0, e1 in (((-1, -W, 0.), (1, 0., W)) if pair else ((hinge, -W, W),)):
            c = (e0 + e1) / 2; L = e1 - e0; n = max(3, round(L / .2)); o = -s; f = e0 if s < 0 else e1
            with part('leaf%d' % (1 + sum(b.name.startswith('leaf') for b in bags)), (f, 0, 0)):
                for i in range(n):
                    a, b = e0 + L * i / n + .004, e0 + L * (i + 1) / n - .004; prism([(a, .018), (b, .018), (b, top(b)), ((a + b) / 2, top((a + b) / 2)), (a, top(a))], .05, mat=mat, angle=20) if arch else bm(((a + b) / 2, 0, .018), ((a + b) / 2, 0, h - .012), b - a, .05, mat, c=.006, cuts=1, wear=.002)
                    if i: t_ = top(a - .004) - .01; bx((.022, .012, t_ - .02), (a - .004, 0, t_ / 2 + .01), mat='WoodDark', c=0, cuts=0) # no light between the boards
                for q in (.18 * h, .82 * hh): bx((L * .8, .012, .07), (f + o * L * .42, -.032, q), mat=iron, c=.003, cuts=0); [nailh((f + o * (L * .1 + L * .7 * i / 4), -.038, q), r=.016, mat=iron) for i in range(5)]; bx((L * .86, .035, .13), (c, .042, q), mat=mat, c=.008, cuts=0)
                bm((f + o * L * .1, .042, .18 * h + .1), (f + o * L * .88, .042, .82 * hh - .1), .035, .12, mat, c=.008, cuts=0, roll=90)
                if style == 1: bx((L - .03, .03, .12), (c, -.03, h * .5), mat=mat, c=.006, cuts=0)
                if style == 2 and not pair: ring(.09, .012, (0, -.045, h * .62), (84, 0, 0), 'Brass', 12, 5); disc(.03, .015, (0, -.025, h * .62 + .09), 'Brass', 8, (90, 0, 0))
                g = f + o * (L - .13)
                for t_ in (-1, 1): disc(.04, .012, (g, t_ * .025, h * .48), iron, 8, (-90 * t_, 0, 0)); ring(.055, .009, (g, t_ * .045, h * .48 - .05), (84, 0, 0), iron, 10, 5)
def steps(n, w, top, d=.32, mat='StoneCut', y=0.):
    """In front of a door: n steps that end at the height top, their back at y."""
    for i in range(n): h = top * (n - i) / n; sol((w + i * .3, d, h), (0, y - d * i - d / 2, h / 2))
    for i in range(n): h = top * (n - i) / n; k = 1 if far[0] else 2; [blk((w / k + .0 + i * .3 / k, d * (i + 1) if i == 0 else d, h), ((j - (k - 1) / 2) * (w / k + i * .3 / k), y - d * i - d / 2, h / 2), mat=mat, c=.025, rough=.01) for j in range(k)]
def side(k, w, d, z, h, mat, ops=(), top=None, frame=None, t=.16, rev=None):
    """One wall with all that belongs in it. ops: ('win', x, z, w, h, more) or ('door', x, 0, w, h, more), with z over the foot of the wall."""
    W = d if k % 2 else w; H = []
    with face(k, w, d, z):
        for o in ops: H.append((o[1] - o[3] / 2, o[1] + o[3] / 2, o[2], o[2] + o[4]))
        wall(W, h, H, mat, top, t, rev=rev)
        for o in ops:
            m = dict(o[5]) if len(o) > 5 else {}
            if m.get('arch'): archfill(o[1], o[2] + o[4] - m['arch'], m['arch'], mat, min(t, m.get('y', .1) - .035) if o[0] == 'door' else t); key = m.pop('stones', None); (key and not far[0]) and archstones(m['arch'], .2, .2, (o[1], .04, o[2] + o[4] - m['arch']), 7, key, key=1.15)
            m.pop('stones', None)
            if o[0] == 'win': win(o[1], o[2], o[3], o[4], **m)
            elif o[0] == 'door': door(o[1], o[3], o[4], z=o[2], **m)
        if frame: timber(W, h, ops, top=top, plain=k > 0, **frame)
def timber(W, h, ops=(), top=None, plain=False, style='K', mat='WoodDark', t=.17, out=.035, bay=1.3, foot=True, head=True, corner=True, mid=None):
    """Beams on a wall: posts at its ends and beside the openings, short ones over and under them, slanting ones in the fields between."""
    d = .09; y = d / 2 - out; b = lambda p, q, w=t, o=0., **k: bm((p[0], y - o, p[1]), (q[0], y - o, q[1]), w, d, mat, c=0 if plain else .014, cuts=0, wear=.006, **k)
    hor = lambda x0, x1, z, w=t, o=0.: bx((x1 - x0, d, w), ((x0 + x1) / 2, y - o, z), mat=mat, c=0 if plain else .014, cuts=0, wear=.006)
    T = top or (lambda x: h); xs = {-W / 2 + t / 2, W / 2 - t / 2}
    for o in ops: xs |= {o[1] - o[3] / 2 - t / 2, o[1] + o[3] / 2 + t / 2}
    X = [];
    for x in sorted(xs):
        if not X or x - X[-1] > t * .9: X.append(x)
    X = sorted(X + [a + (b_ - a) * i / n for a, b_ in zip(X, X[1:]) if not any(a < o[1] < b_ for o in ops) for n in [round((b_ - a) / bay)] if n > 1 for i in range(1, n)])
    for x in X:
        if T(x) > .25: b((x, 0), (x, min(T(x), h) - (.02 if top else 0)))
    if foot: hor(-W / 2, W / 2, t / 2, o=.012)
    if head and not top: hor(-W / 2, W / 2, h - t / 2, o=.012)
    if top: # beams along the slope and one across
        for s in (-1, 1): b((s * W / 2, T(s * W / 2) - t * .5), (0, T(0) - t * .5), o=.012)
        if mid: q = [x for x in np.linspace(0, W / 2, 200) if T(x) > mid][-1]; hor(-q, q, mid, o=.008)
    for i, (a, e) in enumerate(zip(X, X[1:])):
        A, E = a + t / 2, e - t / 2; o = [o for o in ops if A - .01 <= o[1] - o[3] / 2 and o[1] + o[3] / 2 <= E + .01]; hh = min(h, T(a), T(e)) - (t if not top else t * .7)
        if E - A < .22: continue
        if o:
            for q in o:
                hor(A, E, q[2] + q[4] + t * .4, t * .8); t0 = max([t] + [p[2] + p[4] + t * .8 for p in o if p[2] < q[2]])
                if q[2] - t0 > t * .3:
                    hor(A, E, q[2] - t * .4, t * .8)
                    if q[2] - t0 > .5 and style != 'I': (b((A + .03, t0), (E - .03, q[2] - t * .8), t * .7, -.012), b((E - .03, t0), (A + .03, q[2] - t * .8), t * .7, -.006)) if style in ('X', 'K') else [b((A + (E - A) * f, t0), (A + (E - A) * f, q[2] - t * .8), t * .7, -.01) for f in (.33, .67)]
        elif hh > .8:
            if style == 'X': b((A, t), (E, hh), t * .8, -.012); b((E, t), (A, hh), t * .8, -.006)
            elif style == 'K': s = (i % 2) ^ (a + e > 0); hor(A, E, hh * .5 + t * .4, t * .8, -.004); b((A if s else E, t), (E if s else A, hh * .5), t * .8, -.012); b((E if s else A, hh * .5 + t * .8), (A if s else E, hh), t * .8, -.012)
            elif style == '/': s = a + e > 0; b((A if s else E, t), (E if s else A, hh), t * .85, -.01)
            elif style == ')': s = a + e > 0; b((A if s else E, t), (E if s else A, hh), t * .85, -.01, bend=(.14 if s else -.14, 0))
            elif style == 'I': hor(A, E, hh * .5, t * .8, -.004)
def joists(w, y, z, n, l=.3, mat='WoodDark', s=.15): [bx((s, l, s), (-w / 2 + w * (i + .5) / n, y - l / 2 + .06, z), mat=mat, c=.014, cuts=0) for i in range(n)]
def quoins(w, d, h, z=0., mat='StoneCut', a=.42, b=.26, hh=.3):
    n = max(1, round(h / hh)); hh = h / n
    for x in (-1, 1):
        for y in (-1, 1):
            if far[0]: bx((a * .8, a * .8, h), (x * (w / 2 - a * .4 + .03), y * (d / 2 - a * .4 + .03), z + h / 2), mat=mat); continue
            for i in range(n): p, q = (a, b) if i % 2 else (b, a); blk((p, q, hh - .012), (x * (w / 2 - p / 2 + .035), y * (d / 2 - q / 2 + .035), z + hh * (i + .5)), mat=mat, c=.02, rough=.006)

# ---------------------------------------------------------------- roofs
def tiles(a, b, c, d, mat='RoofTile', row=.38, col=.55, t=.05, jag=.018, sag=0., low='WoodOld', under_=True):
    """Rows of tiles on a plane: a to b is its lower edge, d to c the upper one, seen from outside a is on the left."""
    a, b, c, d = map(Vector, (a, b, c, d)); N = (b - a).cross(d - a).normalized(); H = ((c + d) / 2 - (a + b) / 2).length; n = 1 if far[0] else max(2, round(H / row)); up = ((d + c) - (a + b)).normalized(); L = (b - a).length; m = max(1, round(L / col)) if not far[0] else 1; s = (rnd(0, 7), rnd(0, 7)); ax = (b - a).normalized(); V = []; F = []; U = []
    def P(u, v): p = a.lerp(b, u).lerp(d.lerp(c, u), v); return p - Vector((0, 0, sag * 4 * u * (1 - u) * (.35 + .65 * v)))
    for i in range(n):
        v0, v1 = i / n, min(1., (i + 1.12) / n); w = (P(1, v0) - P(0, v0)).length; k = max(1, round(m * w / L)); sh = .5 / k if i % 2 and k > 1 else 0
        e = [0.] + [(j + 1) / k - sh for j in range(k)] + ([1.] if sh else [])
        for u0, u1 in zip(e, e[1:]):
            j = up * rnd(-jag, jag) - (up * jag if i else up * 0); h = t * rnd(.8, 1.15); q = [P(u0, v0) + j, P(u1, v0) + j, P(u1, v0) + j + N * h, P(u0, v0) + j + N * h, P(u1, v1) + N * .012, P(u0, v1) + N * .012]; o = len(V); V += [tuple(x) for x in q]; F += [(o, o + 1, o + 2, o + 3), (o + 3, o + 2, o + 4, o + 5)]
            f = lambda x: ((x - a).dot(ax) + s[0], (x - a).dot(up) + s[1]); g = [f(x) for x in q]; U += [(g[0][0], g[0][1] - t), (g[1][0], g[1][1] - t), g[2], g[3], g[3], g[2], g[4], g[5]]
            if u0 == 0: F.append((o, o + 3, o + 5)); U += [g[0], g[3], g[5]]
            if u1 == 1: F.append((o + 1, o + 4, o + 2)); U += [g[1], g[4], g[2]]
    add(V, F, U, mat, 35.)
    S = max(1, round(L / .8)) if not far[0] and sag else 1; e = [i / S for i in range(S + 1)]
    for u0, u1 in zip(e, e[1:]):
        if not far[0]: q = [P(u0, 0), P(u1, 0), P(u1, 1), P(u0, 1)]; quad(q, mat)
        if under_: q = [P(u0, 0) - N * .03, P(u0, 1) - N * .03, P(u1, 1) - N * .03, P(u1, 0) - N * .03]; quad(q, low); far[0] or quad([q[0], q[3], P(u1, 0) + N * .02, P(u0, 0) + N * .02], low)
def turf(a, b, c, d, t=.2, sag=0., grass=70):
    a, b, c, d = map(Vector, (a, b, c, d)); N = (b - a).cross(d - a).normalized(); s = rng.randint(99)
    def f(u, v): p = a.lerp(b, u).lerp(d.lerp(c, u), v); r = float(noise([(p.x * .9 + s, p.y * .9, p.z * .9)], 3)[0]) * .09; return p + N * (t + r) - Vector((0, 0, sag * 4 * u * (1 - u)))
    n = 2 if far[0] else 10; surf(f, n, max(1, n // 2), 'Moss', t + .02, 80., back='WoodOld'); up = (d - a).normalized()
    def w(): u, v = rnd(.02, .98), rnd(0, 1) ** 1.3 * .97; return Vector(f(u, v)) - N * .02, N + Vector((0, 0, .8))
    straws(grass, w, .26, .014, 'Moss'); straws(grass // 5, w, .3, .008, 'Straw')
    for _ in range(0 if far[0] else grass // 9): p, _d = w(); ball(.03, tuple(p + N * rnd(.08, .16)), pick('Linen', 'WoodPainted@trim'), 5, .6, 3)
def roof(w, d, z, rise, kind='RoofTile', axis='x', over=.45, side_=.3, mat='WoodDark', sag=.05, t=.26, verge=True, rafters=True, half=(True, True), **k):
    """A roof with two slopes on a body w x d whose walls end at z. axis: where its ridge goes; y looks at the street with a gable."""
    if axis == 'y': w, d = d, w
    q = rise / (d / 2); X = w / 2 + side_; Y = d / 2 + over; ze = z - over * q; zr = z + rise; lift = .06 / math.cos(math.atan(q))
    with at(turn=(0, 0, 90 if axis == 'y' else 0)):
        for s in (0, 1):
            if not half[s]: continue
            with at(turn=(0, 0, 180 * s)):
                P = [(-X, -Y, ze + lift), (X, -Y, ze + lift), (X, 0, zr + lift), (-X, 0, zr + lift)]
                if kind == 'RoofThatch': thatch(*P, t=t, rows=4, nu=max(6, round(X * 2 / .55)), sag=sag, n=60)
                elif kind == 'Moss': turf(*P, sag=sag); rod([(-X - .02, -Y - .08, ze + lift + .1), (X + .02, -Y - .08, ze + lift + .1)], .11, 8, 'BarkOak')
                else: tiles(*P, mat=kind, sag=sag, **k)
                if verge and kind != 'RoofThatch':
                    for x in (-1, 1): bm((x * (X - .02), -Y - .04, ze + lift - .02 - .04 * q), (x * (X - .02), .0, zr + lift - .0), .05, .22 if kind != 'Moss' else .34, mat, c=.01, cuts=1, wear=.004)
                if verge and kind == 'RoofThatch': [bm((x * (X - .05), -Y + .1, ze + lift + .1 * q + .05), (x * (X - .05), 0, zr + lift + .05), .06, .3, mat, c=.012, cuts=1, wear=.006) for x in (-1, 1)]
                if rafters and not far[0]: m = max(2, round(X * 2 / .75)); [bm((-X + .15 + (2 * X - .3) * i / m, -Y + .06, ze + lift - .1 + .06 * q), (-X + .15 + (2 * X - .3) * i / m, -d / 2 + .1, z + lift - .1 + .1 * q), .09, .1, mat, c=0, cuts=0) for i in range(m + 1)]
        z1 = zr + lift - sag * .0
        if kind == 'RoofThatch': n = 6; far[0] or rod([(-X + .1 + (2 * X - .2) * i / n, 0, z1 - t * .32 - sag * 4 * (i / n) * (1 - i / n)) for i in range(n + 1)], t * .85, 8, 'RoofThatch', 'Straw'); rod([(-X - .03 + (2 * X + .06) * i / n, 0, z1 + t * .3 - sag * 4 * (i / n) * (1 - i / n)) for i in range(n + 1)], t * .72, 10, 'RoofThatch', 'Straw'); [ring(t * .76, .018, (x, 0, z1 + t * .3 - sag * (1 - (x / X) ** 2)), (0, 90, 0), 'Rope', 10, 4) for x in np.linspace(-X + .3, X - .3, max(2, round(X * 1.3)))]
        elif kind == 'Moss': bm((-X, 0, z1 + t * .55 - sag), (X, 0, z1 + t * .55 - sag), .3, .12, mat, cuts=1)
        else:
            n = 1 if far[0] else max(3, round(2 * X / .42))
            for i in range(n): x0, x1 = [-X - .03 + (2 * X + .06) * q_ / n for q_ in (i, i + 1)]; g = lambda x: z1 - sag * (1 - (x / X) ** 2) - .02; bm((x0, 0, g(x0)), (x1 + .03, 0, g(x1) + .012), .26, .13, 'WoodDark' if kind == 'RoofShingle' else kind, c=.045, cuts=0, wear=.004, tap2=1.05, end=kind)
def slope(w, z, rise): return lambda x: z + rise * (1 - abs(x) / (w / 2))
def hiproof(w, d, z, rise, kind='RoofSlate', over=.45, ridge=None, mat='WoodDark', sag=.03, tip=True, **k):
    """A roof with four slopes. ridge: its length at the top; 0 makes a point."""
    r = max(0., w - d) if ridge is None else ridge; q = rise / (d / 2); X, Y = w / 2 + over, d / 2 + over; ze = z - over * q; zr = z + rise; R = max(r / 2, .04); C = [(-X, -Y, ze), (X, -Y, ze), (X, Y, ze), (-X, Y, ze)]; A, B = (-R, 0, zr), (R, 0, zr)
    for P in ((C[0], C[1], B, A), (C[1], C[2], B, B), (C[2], C[3], A, B), (C[3], C[0], A, A)): c, e = Vector(P[2]), Vector(P[3]); m = (Vector(P[1]) - Vector(P[0])).normalized() * .04; tiles(P[0], P[1], tuple(c + (m if P[2] == P[3] else m * 0)), tuple(e - (m if P[2] == P[3] else m * 0)), mat=kind, sag=sag * 0, **k)
    for p, e in ((C[0], A), (C[1], B), (C[2], B), (C[3], A), *([(A, B)] if r > .2 else [])):
        p, e = Vector(p), Vector(e); n = 1 if far[0] else max(2, round((e - p).length / .42)); [bm(p + (e - p) * i / n + Vector((0, 0, .06)), p + (e - p) * ((i + 1.08) / n) + Vector((0, 0, .045)), .2, .09, kind, c=.03, cuts=0, wear=.003, end=kind) for i in range(n)]
    for p, e in zip(C, C[1:] + C[:1]): bm(Vector(p) + Vector((0, 0, -.07)), Vector(e) + Vector((0, 0, -.07)), .08, .13, mat, c=.01, cuts=0)
    if tip: [lat([(0, 0), (.09, 0), (.1, .06), (.05, .12), (.07, .2), (.04, .26), (.015, .5), (0, .52)], 8, (x, 0, zr + .03), mat='Bronze') for x in ((-R, R) if r > .2 else (0,))]
def dormer(x, y, z, w=1.3, h=1.15, l=2., mat='Plaster', kind='RoofTile', rise=.6, o=None, frame='WoodDark'):
    """A window with a small roof that stands out of a slope towards the front. y: where its front stands, z: its foot."""
    with at((x, y + l / 2, z)):
        side(0, w, l, 0, h + rise, mat, [('win', 0, .22, w * .52, h * .68, o or {})], slope(w, h, rise), t=.12)
        for k in (1, 3): side(k, w, l, 0, h, mat)
        if not far[0]: [bm((s * (w / 2 - .06), -l / 2 - .02, 0), (s * (w / 2 - .06), -l / 2 - .02, h), .13, .08, frame, c=.01, cuts=0) for s in (-1, 1)]; [bx((w, .08, .12), (0, -l / 2 - .025, q), mat=frame, c=.01, cuts=0) for q in (.1, h)]
        roof(w, l, h, rise, kind, 'y', over=.16, side_=.16, sag=0, rafters=False, t=.14)
def chimney(x, y, z, h, w=.6, d=.6, mat='Brick', cap='StoneCut', pots=2, smoke=True):
    """Its foot is at z, somewhere under the roof."""
    with at((x, y, z)):
        core(w, d, h, mat=mat, rough=.004 if mat == 'Brick' else .015, seg=.6, caps=(False, True)); bx((w + .16, d + .16, .12), (0, 0, h - .3), mat=cap, c=.02, cuts=0, end=cap); bx((w + .24, d + .24, .1), (0, 0, h + .03), mat=cap, c=.02, cuts=0, end=cap)
        for i in range(pots): lat([(.1, .06), (.12, .1), (.09, .16), (.085, .38), (.11, .4), (.11, .44), (.07, .44), (.07, .2), (0, .2)], 9, ((i - (pots - 1) / 2) * w * .5, 0, h), mat='Terracotta')
        if smoke: mark('smoke', (0, 0, h + .5))
def lamp(p, mat='Iron', arm=.3):
    """A lantern on an arm that comes out of the wall at p."""
    x, y, z = p; rod(curve([(x, y, z), (x, y - arm * .5, z + .09), (x, y - arm, z + .02)], 3), .012, 5, mat); rod([(x, y - arm, z + .03), (x, y - arm, z - .1)], .006, 4, mat)
    with at((x, y - arm, z - .42)): lat([(0, .02), (.055, .02), (.075, .24), (0, .24)], 6, mat='Glow@light', angle=20); lat([(0, 0), (.075, 0), (.075, .02), (0, .02)], 6, mat=mat, angle=20); lat([(0, .23), (.1, .235), (.03, .32), (.0, .33)], 6, mat=mat, angle=20); [rod([(.066 * math.cos(a), .066 * math.sin(a), .02), (.086 * math.cos(a), .086 * math.sin(a), .24)], .007, 4, mat) for a in [math.tau * i / 6 for i in range(6)]]; mark('light', (0, 0, .13))
def sign(p, pic, w=.75, h=.62, mat='WoodDark', iron='Iron'):
    """A board on an arm across the street. pic(s): makes a picture on the side s of the board, around 0, 0, 0."""
    x, y, z = p; rod([(x, y, z), (x, y - w - .25, z)], .022, 6, iron); rod(curve([(x, y, z - .4), (x, y - .2, z - .3), (x, y - .32, z - .1), (x, y - .5, z)], 4), .014, 5, iron); lat([(0, -.03), (.03, 0), (0, .05)], 6, (x, y - w - .25, z), (90, 0, 0), iron)
    with at((x, y - w / 2 - .18, z - .12 - h / 2), (0, 0, 90)):
        [ring(.035, .007, (s * w * .32, 0, h / 2 + .075), (90, 0, 0), iron, 8, 4) for s in (-1, 1)]; prism([(-w / 2, -h * .3), (-w * .3, -h / 2), (w * .3, -h / 2), (w / 2, -h * .3), (w / 2, h * .38), (w * .4, h / 2), (-w * .4, h / 2), (-w / 2, h * .38)], .05, mat=mat, c=.01)
        for s in (0, 1):
            with at((0, 0, 0), (0, 0, 180 * s)), at((0, -.026, 0)): pic()
def barrels_(P, r=.27, h=.75): [barrel(p, r, h, pick('WoodOak', 'WoodDark'), sides=12) for p in P]
def bench(x, y, l=1.5, mat='WoodOld', turn=0):
    with at((x, y, 0), (0, 0, turn)): sol((l, .34, .48), (0, 0, .24)); bx((l, .34, .06), (0, 0, .46), mat=mat, c=.012, cuts=1); [bx((.07, .28, .44), (s * l * .38, 0, .22), mat=mat, c=.008, cuts=0) for s in (-1, 1)]
def table(x, y, l=1.6, w=.75, mat='WoodOak', turn=0):
    with at((x, y, 0), (0, 0, turn)): sol((l, w, .77), (0, 0, .385)); [bx((l, w / 3 - .008, .05), (0, (i - 1) * w / 3, .75), mat=mat, c=.008, cuts=1) for i in range(3)]; [bm((s * l * .36, t * .3, 0), (s * l * .36, -t * .22, .73), .08, .07, mat, cuts=0) for s in (-1, 1) for t in (-1, 1)]; bx((l * .74, .06, .08), (0, 0, .36), mat=mat, cuts=0)
def bush(x, y, r=.4, n=26):
    if far[0]: return
    for _ in range(4): rk((r * rnd(.8, 1.3), r * rnd(.8, 1.2), r * rnd(.8, 1.2)), (x + rnd(-.3, .3) * r * 2, y + rnd(-.1, .1), 0), mat='Moss', tris=60)
    straws(n, lambda: ((x + rnd(-1, 1) * r, y + rnd(-.3, .3) * r, r * rnd(.3, .9)), (rnd(-.5, .5), -.4, .8)), .2, .014, 'Moss')
def path(w, y0, y1): [disc(rnd(.2, .3), .05, (rnd(-w, w), y, -.01), 'Flagstones', 7, (0, 0, rnd(0, 90)), wob=.12) for y in np.arange(y0, y1, .55)]
