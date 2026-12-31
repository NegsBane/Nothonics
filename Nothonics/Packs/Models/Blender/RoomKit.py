"""Rooms for what one can go into. The rules are in README.md, under Rooms; rooms.cjs walks through what comes out of this.

    from RoomKit import *
    def House(v):
        ...                                   # the outside, as with HouseKit.py: its doors and windows are remembered
        if far[0]: return
        with within():                        # all in here goes into House_1_inside, and what people bump into House_1_solid
            room(0, (-2.5, 2.5, -2.4, 2.4), (.31, 2.75), up=[(…)])   # openings of the outside that lie in its walls get holes and panes
            flight(0, (-2, 1.9, .31), -90, 3.2, 3.0)
            put('Table', 0, 0)
Afterwards the outside loses all that would stand in the rooms. The file _solid has one mesh; each box or wedge in it has its own points."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from HouseKit import *
import HouseKit, struct, json

store = {}; vols = []; level = [0, 0.]; count = {}
PANE = 'Works_PaneDay'; tops = {} # the first ceiling of each floor, and how wide a round room is there
# How far under the floor of an upper room the outside is opened. No more than a hair: where a floor juts out over the wall below, the outside keeps
# the underside of that floor and the top of that wall. The room below opens what lies over its own ceiling (holes.cjs looks for what is left open).
UNDER = .02
@contextmanager
def within():
    """Things that are made in here belong to the inside."""
    old = (bags[:], marks[:], now[0]); bags.clear(); marks.clear(); vols.clear(); count.clear(); tops.clear(); HouseKit.inner[0] = True
    try: yield
    finally: store['in'] = (bags[:], marks[:]); bags[:], marks[:], now[0] = old[0], old[1], old[2]; HouseKit.inner[0] = None
def floor_of(n):
    b = next((b for b in bags if b.name == f'floor{n}'), None)
    if not b: b = Bag(f'floor{n}'); bags.append(b)
    return b
@contextmanager
def on(n, z=None):
    """What stands on floor n; hidden together with it."""
    b = floor_of(n)
    if z is not None: b.pivot = (0, 0, z)
    old = now[0]; now[0] = b; level[:] = [n, b.pivot[2]]
    try: yield
    finally: now[0] = old
def number(kind): count[kind] = count.get(kind, 0) + 1; return count[kind]

# ---------------------------------------------------------------- sheets
def sheet(P, toward, mat, uv=None, angle=30.):
    """A flat piece whose outside looks toward this direction."""
    P = [Vector(q) for q in P]; n = Vector((0, 0, 0))
    for a, b in zip(P, P[1:] + P[:1]): n += a.cross(b)
    if n.dot(Vector(toward)) < 0: P = P[::-1]; uv = uv[::-1] if uv else None
    P = [tuple(q) for q in P]; f = [tuple(range(len(P)))]; add(P, f, uv or boxed(P, f), mat, angle)
def grid(f, X, Y, toward, mat, skip=lambda x, y: False, len_=None):
    """Many cells: f(x, y) is a point. skip(x, y) leaves out the cell around it. len_: how far y runs, in meters."""
    s = (rnd(0, 7), rnd(0, 7)); V = [f(x, y) for y in Y for x in X]; w = len(X); F = []; U = []; L = len_ or (lambda y: y)
    a, b, c = Vector(f(X[0], Y[0])), Vector(f(X[1], Y[0])), Vector(f(X[0], Y[1])); flip = (b - a).cross(c - a).dot(Vector(toward)) < 0
    for j in range(len(Y) - 1):
        for i in range(w - 1):
            if skip((X[i] + X[i + 1]) / 2, (Y[j] + Y[j + 1]) / 2): continue
            q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]; q = q[::-1] if flip else q; F.append(tuple(y * w + x for x, y in q)); U += [(X[x] + s[0], L(Y[y]) + s[1]) for x, y in q]
    if F: add(V, F, U, mat, 30.)
def cuts(*E, cell=1.): return cutup(sorted({round(e, 4) for e in E}), cell)
def inside_of(H, x, y): return any(a < x < b and c < y < d for a, b, c, d in H)
def slab(P, z0, z1, mat=None, top=None, solid=True):
    """A flat stone or board with the outline P (x, y), which bulges everywhere."""
    P = [tuple(q) for q in P]; s = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(P, P[1:] + P[:1])); P = P if s > 0 else P[::-1]
    if mat:
        lo = [(*q, z0) for q in P]; hi = [(*q, z1) for q in P]; sheet(hi, (0, 0, 1), top or mat); sheet(lo, (0, 0, -1), mat)
        for a, b, c, d in zip(lo, lo[1:] + lo[:1], hi[1:] + hi[:1], hi): p = [a, b, c, d]; add(p, [(0, 1, 2, 3)], boxed(p, [(0, 1, 2, 3)]), mat, 30.)
    if solid: hexa([(*q, z0) for q in P] + [(*q, z1) for q in P])

# ---------------------------------------------------------------- what a room has to do with the outside
class Roof:
    """The two slopes over a room. axis: where the ridge runs. pts: (distance from the ridge, height) from the ridge down to the walls, of the outer body. off: how far under it the boards are."""
    def __init__(s, axis, pts, c=0., off=.17): s.axis, s.c, s.d, s.z, s.off = axis, c, [p[0] for p in pts], [p[1] for p in pts], off
    def __call__(s, q): d = abs(q - s.c); i = max(1, min(len(s.d) - 1, sum(d > e for e in s.d))); a, b = s.d[i - 1], s.d[i]; return s.z[i - 1] + (s.z[i] - s.z[i - 1]) * (d - a) / (b - a) - s.off
    def bends(s): return [s.c] + [s.c + k * d for d in s.d[1:-1] for k in (-1, 1)]
SIDES = [180, -90, 0, 90]
def holes_in(M, w, z0, z1, thick=.85, dormer=False):
    """The openings of the outside that belong to an inner wall: its place is M, and it looks toward -y there."""
    I = M.inverted(); n = (M.to_3x3() @ Vector((0, 1, 0))).normalized(); out = []
    for o in opens:
        if o.get('dormer', False) != dormer: continue
        m = o['M']; c = I @ m.translation; f = (m.to_3x3() @ Vector((0, -1, 0))).normalized()
        if f.dot(n) > .99 and -.05 < c.y < thick and abs(c.x) + o['w'] / 2 < w / 2 + .02 and z0 - .15 < c.z < z1 - .3: o['used'] = True; out.append((o, c.x, max(c.z, z0 + .0) if o['kind'] == 'win' else z0, c.y))
    return out
def splay(x, z, w, h, arch, e, s, mat):
    """The sides of a window's niche: s wider at the wall than at the glass, which lies e deep."""
    W = w / 2; f = lambda k: [(x - W - k, z), (x - W - k, z + h - arch + (0 if arch else k))] + ([(x - (arch + k) * math.cos(a), z + h - arch + (arch + k) * math.sin(a)) for a in [math.pi * i / 10 for i in range(1, 10)]] if arch else []) + [(x + W + k, z + h - arch + (0 if arch else k)), (x + W + k, z)]
    A, B = f(s), f(0); c = (x, z + h / 2)
    for i in range(len(A)):
        j = (i + 1) % len(A); p = [(A[i][0], 0, A[i][1]), (A[j][0], 0, A[j][1]), (B[j][0], e, B[j][1]), (B[i][0], e, B[i][1])]; m = [(A[i][q] + A[j][q]) / 2 for q in (0, 1)]; sheet(p, (c[0] - m[0], -.01, c[1] - m[1]), mat, angle=50.)
def stop(x, z, w, h, arch, e, mat, R=0, head=None):
    """The frame that a shut leaf leans on: no light comes in beside it. e: how deep. R: the wall gets bent to this radius."""
    k = R / (R + e) if R else 1.; W = w / 2 - .02; H = (w / 2 + .03) / k; hh = h - arch
    A = [(-W, 0), (-W, hh)] + ([(-W * math.cos(a), hh + (arch - .02) * math.sin(a)) for a in [math.pi * i / 10 for i in range(1, 10)]] if arch else [(-W, h - .03), (W, h - .03)]) + [(W, hh), (W, 0)]
    B = [(-H, 0), (-H, hh)] + ([(-H + 2 * H * min(max((i - 3) / 4, 0), 1), hh + arch * min(i / 3, (10 - i) / 3, 1) + .06) for i in range(1, 10)] if arch else [(-H, h + .06), (H, h + .06)]) + [(H, hh), (H, 0)]
    if head: # half of a pointed top, from the side to the middle
        A = [(-W, 0)] + [(-a, b) for a, b in head] + [(a, b) for a, b in head[-2::-1]] + [(W, 0)]; m = len(head) - 1; B = [(-H, 0), (-H, head[0][1])] + [(-H * (1 - i / m), h + .06) for i in range(1, 2 * m)] + [(H, head[0][1]), (H, 0)]; B[2] = (-H, h + .06); B[-3] = (H, h + .06)
    for a, b, c, d in zip(A, A[1:], B[1:], B): sheet([(x + q * k, e, z + v) for q, v in (a, b, c, d)], (0, -1, 0), mat)
def niche(o, h, d, s):
    """The outside is open behind the glass, so that nothing of it stands before the pane."""
    M = np.array(o['M']); a = o['y'] + .01; k = s / max(.05, d - a); P = [((q, -k, 0), o['w'] / 2 - k * a) for q in (-1, 1)] + [((0, -k, 1), h - k * a), ((0, 0, -1), 0.), ((0, -1, 0), -a), ((0, 1, 0), d + .02)]
    vols.append([(M[:3, :3] @ np.array(n, float), e + float((M[:3, :3] @ np.array(n, float)) @ M[:3, 3])) for n, e in P])
def inner_wall(w, z0, z1, mat, top=None, bend=(), frame=None, t=.25, kick='WoodDark', ends=(0., 0.), thick=.85, solid=True, H=None, trim='WoodDark'):
    """A wall at y = 0 that looks toward -y, into the room, with all openings that the outside has there."""
    H = holes_in(T[-1], w, z0, z1, thick) if H is None else H; R = []; D = []; S = []; ops = []
    for o, x, z, d in H: h = min(o['h'], z1 - z - .02); R.append((x - o['w'] / 2, x + o['w'] / 2, z, z + h)); D.append(max(.03, d - o['y'] - (.006 if o['kind'] == 'win' else -.03)))
    for i, ((o, x, z, d), r) in enumerate(zip(H, R)): # how much wider a window gets toward the room
        s = min(.24, .5 * D[i], w / 2 - abs(x) - o['w'] / 2 - .02, z1 - r[3] - .03, *[max(q[0] - r[1], r[0] - q[1]) / 2 - .04 for j, q in enumerate(R) if j != i]) if o['kind'] == 'win' and D[i] > .1 else 0
        while s > .02 and top and min(top(r[0] - s), top(r[1] + s)) < r[3] + s + .02: s -= .02
        s = s if s > .02 else 0; S.append(s); ops.append((o['kind'], x, z - z0, o['w'] + 2 * s, r[3] - z + s))
    wall(w, z1 - z0, [(a - s, b + s, c, e + s) for (a, b, c, e), s in zip(R, S)], mat, top, [0 if s else e for e, s in zip(D, S)], z0, bend=bend)
    for (o, x, z, d), e, r, s in zip(H, D, R, S):
        if s: splay(x, z, o['w'], r[3] - z, o['arch'], e, s, mat)
        if o['kind'] == 'win':
            niche(o, r[3] - z, d, s); k = dict(o['k']); k['pane'] = PANE if k['pane'] == 'Works_Pane' else k['pane']
            if o['arch']: archfill(x, r[3] - o['arch'], o['arch'] + s, mat, 0 if s else e)
            win(x, z, o['w'], r[3] - r[2], y=e, arch=o['arch'], **k); bx((o['w'] + 2 * s + .1, .1, .04), (x, -.02, z - .02), mat=trim, c=.008, cuts=0)
        else: stop(x, z, o['w'], r[3] - z, o['arch'], e, trim, w / math.tau if thick == 2 else 0, o.get('head')); [bx((.1, .04, r[3] - z), (x + s * (o['w'] / 2 + .05), -.012, (r[3] + z) / 2), mat=trim, c=.008, cuts=0) for s in (-1, 1)]; bx((o['w'] + .24, .045, .12), (x, -.014, r[3] + .06), mat=trim, c=.008, cuts=0)
    if frame:
        with at((0, 0, z0)): timber(w, z1 - z0, ops, top=(lambda x: top(x) - z0) if top else None, plain=True, **frame)
    if kick:
        e = [-w / 2] + [q for o, x, z, d in sorted(H, key=lambda q: q[1]) if o['kind'] == 'door' for q in (x - o['w'] / 2 - .1, x + o['w'] / 2 + .1)] + [w / 2]; [bx((b - a, .025, .14), ((a + b) / 2, -.012, z0 + .07), mat=kick, c=0, cuts=0) for a, b in zip(e[::2], e[1::2]) if b - a > .05]
    if solid: wall_solid(w, z0, z1, t, [(x - o['w'] / 2, x + o['w'] / 2, z0, r[3]) for (o, x, z, _), r in zip(H, R) if o['kind'] == 'door'], top, bend, ends)
def wall_solid(w, z0, z1, t, doors=(), top=None, bend=(), ends=(0., 0.), y=0.):
    X = sorted({-w / 2 - ends[0], w / 2 + ends[1], *[q for d in doors for q in d[:2]]}); f = (lambda x: top(max(-w / 2, min(w / 2, x)))) if top else (lambda x: z1)
    for a, b in zip(X, X[1:]):
        d = next((d for d in doors if d[0] < (a + b) / 2 < d[1]), None); lo = d[3] if d else z0; e = [a] + [q for q in sorted(bend) if a < q < b] + [b]; P = [(q, lo) for q in (a, b)] + [(q, f(q)) for q in reversed(e)]
        if max(q[1] for q in P) - lo < .02: continue
        P = [q for i, q in enumerate(P) if i < 2 or q[1] > lo + 1e-3]; poly_y(P, y, y + t)
def poly_y(P, y0, y1):
    """A solid piece with the outline P (x, z) between two planes of y."""
    a = sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(P, P[1:] + P[:1])); P = P if a > 0 else P[::-1]; n = len(P)
    if not far[0]: solids.append(([tuple(T[-1] @ Vector((x, y, z))) for y in (y0, y1) for x, z in P], [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i, n + i, n + (i + 1) % n, (i + 1) % n) for i in range(n)]))
def room(n, r, z, t=.25, mat='Plaster', floor='Planks', ceil='WoodOld', roof=None, hole=(), up=(), beams=None, frame=None, skip=(), kick='WoodDark', cap=False, base=None, plate=True, trim='WoodDark', slant=None, beam='WoodDark', soffit=True, foot=.12):
    """r: x0, x1, y0, y1 between the inner walls. z: floor and ceiling. t: how thick its walls are for those who bump into them. hole: openings in its floor, up: in its ceiling (x0, x1, y0, y1).
    beams: (how many, width, height, 'x' or 'y'). skip: sides without a wall (0 front, 1 right, 2 back, 3 left). base: where the slab under it begins. plate: has a floor. cap: nothing is above it. foot: how far the ground below floor 0 reaches out of the walls."""
    x0, x1, y0, y1 = r; z0, z1 = z; base = base if base is not None else (0. if n == 0 else tops[n - 1][0] if 0 < z0 - tops.get(n - 1, (z0,))[0] < .5 else z0 - .2); tops.setdefault(n, (z1, None)); q0, q1, r0, r1 = (y0, y1, x0, x1) if roof and roof.axis == 'x' else (x0, x1, y0, y1); P = (lambda q, s, h: (s, q, h)) if roof and roof.axis == 'x' else (lambda q, s, h: (q, s, h)); tf = (lambda q: min(z1, roof(q))) if roof else (lambda q: z1)
    B = []
    if roof: # where the slopes meet the ceiling
        B = [b for b in roof.bends() if q0 < b < q1]; E = sorted([q0, *B, q1])
        for a, b in zip(E, E[1:]):
            fa, fb = roof(a) - z1, roof(b) - z1
            if fa * fb < 0: B.append(a + (b - a) * fa / (fa - fb))
    Q = sorted([q0, *B, q1]); vol = [((-1, 0, 0), -x0), ((1, 0, 0), x1), ((0, -1, 0), -y0), ((0, 1, 0), y1), ((0, 0, -1), -(z0 - (.06 if n == 0 else UNDER))), ((0, 0, 1), z1 + (.02 if cap else .3))]; dm =[d for d in dormers if roof and z0 - .3 < d['z'] < z1]
    with on(n, z0):
        for k in range(4):
            if k in skip: continue
            w = (y1 - y0) if k % 2 else (x1 - x0); c = [((x0 + x1) / 2, y0), (x1, (y0 + y1) / 2), ((x0 + x1) / 2, y1), (x0, (y0 + y1) / 2)][k]
            with at((*c, 0), (0, 0, SIDES[k])):
                e = (0, 0) if k % 2 else (t, t); g = roof and (roof.axis == 'x') == bool(k % 2); s = {0: -1, 1: -1, 2: 1, 3: 1}[k]; m = c[1] if k % 2 else c[0]
                if g: inner_wall(w, z0, max(tf(q) for q in Q), mat, lambda x: tf(m + s * x), [s * (b - m) for b in B], frame, t, kick, e, trim=trim)
                else: inner_wall(w, z0, tf((y0, 0, y1)[k] if not k % 2 else (0, x1, 0, x0)[k]) if roof else z1, mat, None, (), frame, t, kick, e, trim=trim)
        # floor and what is seen of its thickness in the holes
        X = cuts(x0, x1, *[q for h in hole for q in h[:2] if x0 < q < x1]); Y = cuts(y0, y1, *[q for h in hole for q in h[2:] if y0 < q < y1])
        if plate:
            grid(lambda x, y: (x, y, z0), X, Y, (0, 0, 1), floor, lambda x, y: inside_of(hole, x, y))
            for a, b, c, d in hole:
                for p, q, to in (((a, c), (b, c), (0, 1, 0)), ((a, d), (b, d), (0, -1, 0)), ((a, c), (a, d), (1, 0, 0)), ((b, c), (b, d), (-1, 0, 0))): sheet([(*p, base), (*q, base), (*q, z0), (*p, z0)], to, 'WoodDark')
            u = t + (foot if n == 0 else 0); YY = sorted({y0 - u, y1 + u, *[q for h in hole for q in h[2:] if y0 < q < y1]})
            for c, d in zip(YY, YY[1:]):
                e = [x0 - u] + [q for h in sorted(hole) if h[2] < (c + d) / 2 < h[3] for q in h[:2]] + [x1 + u]; [sol((b - a, d - c, z0 - base), ((a + b) / 2, (c + d) / 2, (z0 + base) / 2)) for a, b in zip(e[::2], e[1::2]) if b - a > .02]
        # ceiling: one strip after the other
        R = cuts(r0, r1, *[q for h in up for q in (h[2:] if P(0, 1, 0)[1] else h[:2]) if r0 < q < r1]); run = 0.
        for a, b in zip(Q, Q[1:]):
            ta, tb = tf(a), tf(b); flat = abs(ta - tb) < 1e-4; S = cuts(a, b, *([q for h in up for q in (h[:2] if P(0, 1, 0)[1] else h[2:]) if a < q < b] if flat else [])); L = math.hypot(b - a, tb - ta) / (b - a); g = lambda q: ta + (tb - ta) * (q - a) / (b - a)
            dd = [] if flat else [d for d in dm if (d['M'].translation[1 if roof.axis == 'x' else 0] - roof.c) * ((a + b) / 2 - roof.c) > 0]; D = []; RR = R; SS = S
            for d in dd: D.append(dormer_in(d, roof, a, b, g, mat, slant or ceil))
            if D: RR = cuts(*R, *[q for d in D for q in d[:2]]); SS = cuts(a, b, *[q for d in D for q in d[2:]])
            if flat and soffit or not flat: grid(lambda s, q: P(q, s, g(q)), RR, SS, tuple(P(tb - ta, 0, -(b - a))) if (b > a) else (0, 0, -1), ceil if flat else slant or ceil, lambda s, q: (inside_of(up, *P(q, s, 0)[:2]) if flat else inside_of(D, s, q)), lambda q: q * L)
            if not flat or cap: hexa([P(a, r0 - t, ta), P(b, r0 - t, tb), P(b, r1 + t, tb), P(a, r1 + t, ta), P(a, r0 - t, ta + .15), P(b, r0 - t, tb + .15), P(b, r1 + t, tb + .15), P(a, r1 + t, ta + .15)] if P(0, 1, 0)[1] else [P(a, r0 - t, ta), P(a, r1 + t, ta), P(b, r1 + t, tb), P(b, r0 - t, tb), P(a, r0 - t, ta + .15), P(a, r1 + t, ta + .15), P(b, r1 + t, tb + .15), P(b, r0 - t, tb + .15)])
            if not flat and abs(tb - ta) > 1e-4: k = (tb - ta) / (b - a); vol.append((P(-k, 0, 1), ta - k * a + .02))
        if beams: # they belong to the floor above, so that one can look into the room without it
            old_ = now[0], level[:]; now[0] = now[0] if cap else floor_of(n + 1); m, bw, bh, ax = beams; fl = [(a, b) for a, b in zip(Q, Q[1:]) if abs(tf(a) - z1) < 1e-4 and abs(tf(b) - z1) < 1e-4]; q_ = (min(a for a, _ in fl), max(b for _, b in fl)) if fl else None
            if q_:
                qx = q_ if not (roof and roof.axis == 'x') else (x0, x1); qy = q_ if roof and roof.axis == 'x' else (y0, y1); lo, hi = (qx, qy) if ax == 'y' else (qy, qx); hu = up if ax == 'y' else [(c, d, a, b) for a, b, c, d in up]
                for i in range(m):
                    s = lo[0] + (lo[1] - lo[0]) * (i + .5) / m; e = [hi[0]] + [q for h in sorted(hu, key=lambda h: h[2]) if h[0] - bw < s < h[1] + bw for q in h[2:]] + [hi[1]]
                    for a, b in zip(e[::2], e[1::2]):
                        if b - a > .1: bx((bw, b - a, bh) if ax == 'y' else (b - a, bw, bh), (s, (a + b) / 2, z1 - bh / 2 + .01) if ax == 'y' else ((a + b) / 2, s, z1 - bh / 2 + .01), mat=beam, c=.01, cuts=0)
            now[0] = old_[0]
    if not T[-1].is_identity: M = np.array(T[-1]); vol = [(tuple(M[:3, :3] @ np.array(n_)), d + float((M[:3, :3] @ np.array(n_)) @ M[:3, 3])) for n_, d in vol]
    vols.append(vol)
dormers = []
def dormer_in(d, roof, a, b, g, mat, ceil):
    """The niche of a dormer in a slope: its cheeks, ceiling and window. Gives the hole in the slope (along the ridge, across it)."""
    M = d['M']; w, h, l = d['w'] / 2 - .1, d['h'], d['l']; p = M.translation; xx = roof.axis == 'x'; f = (M.to_3x3() @ Vector((0, -1, 0))); s = p.x if xx else p.y; k = f.y if xx else f.x; q0 = (p.y if xx else p.x) + k * (l / 2 - .12); zt = p.z + h - .06
    e = [a + (b - a) * i / 200 for i in range(201)]; q1 = min((q for q in e if g(q) >= zt), key=lambda q: abs(q - q0), default=roof.c); q0 = max(min(a, b), min(max(a, b), q0)); P = (lambda s_, q, z: (s_, q, z)) if xx else (lambda s_, q, z: (q, s_, z))
    for i in (-1, 1): sheet([P(s + i * w, q0, g(q0)), P(s + i * w, q0, zt), P(s + i * w, q1, zt)], P(-i, 0, 0), mat)
    sheet([P(s - w, q0, zt), P(s + w, q0, zt), P(s + w, q1, zt), P(s - w, q1, zt)], (0, 0, -1), ceil)
    with at(P(s, q0, 0), (0, 0, math.degrees(math.atan2(M[1][0], M[0][0])) + 180)): inner_wall(2 * w, g(q0), zt, mat, solid=False, kick=None, H=holes_in(T[-1], 2 * w, g(q0), zt, 1.2, True))
    c, e_ = sorted((q0, q1)); n = [P(1, 0, 0), P(-1, 0, 0), P(0, 1, 0), P(0, -1, 0), (0, 0, 1), (0, 0, -1)]; vols.append(list(zip(n, (s + w, -(s - w), e_, -c, zt, -(g(q0) - .1))))); return (s - w, s + w, c, e_)
def dormer(x, y, z, w=1.3, h=1.15, l=2., *a, **k):
    with at((x, y + l / 2, z)): far[0] or dormers.append(dict(M=T[-1].copy(), w=w, h=h, l=l, z=T[-1].translation.z))
    n = len(opens); HouseKit.dormer(x, y, z, w, h, l, *a, **k); [o.update(dormer=True) for o in opens[n:]]
def partition(n, p, q, z0, z1, doors=(), mat='Plaster', t=.12, top=None, bend=(), frame=None, trim='WoodDark', solid=True):
    """A wall between rooms from p to q (x, y). doors: (how far from its middle, width, height). top(x): the line of a roof, x from the middle."""
    p, q = Vector((*p, 0)), Vector((*q, 0)); d = q - p; w = d.length; a = math.degrees(math.atan2(d.y, d.x)); H = [(x - b / 2, x + b / 2, z0, z0 + h) for x, b, h in doors]
    with on(n), at(tuple((p + q) / 2), (0, 0, a)):
        for s in (1, -1):
            with at((0, -t / 2 * s, 0), (0, 0, 0 if s > 0 else 180)):
                f = (lambda x, s=s: top(x * s)) if top else None; wall(w, z1 - z0, H if s > 0 else [(-b_, -a_, c, e) for a_, b_, c, e in H], mat, f, t / 2, z0, bend=[b * s for b in bend])
                if frame:
                    with at((0, 0, z0)): timber(w, z1 - z0, [('door', (a_ + b_) / 2 * s, 0, b_ - a_, e - c) for a_, b_, c, e in H], top=(lambda x: f(x) - z0) if f else None, plain=True, **frame)
        for a_, b_, c, e in H: [bx((.09, t + .06, e - c), (x, 0, (c + e) / 2), mat=trim, c=.008, cuts=0) for x in (a_ - .035, b_ + .035)]; bx((b_ - a_ + .2, t + .07, .11), ((a_ + b_) / 2, 0, e + .045), mat=trim, c=.008, cuts=0)
        if solid: wall_solid(w, z0, z1, t, H, top, bend, y=-t / 2)

# ---------------------------------------------------------------- ways up
def rail(P, h=.95, mat='WoodDark', post=1.2, bal=.17, solid=True, ends=(True, True), knob=True):
    """A hand rail along points on the floor."""
    P = [Vector(q) for q in P]; U = Vector((0, 0, 1)); done_ = []
    for a, b in zip(P, P[1:]):
        L = (b - a).length; m = max(1, round(L / post)); g = max(1, round(L / bal)); hz = Vector((b.x - a.x, b.y - a.y, 0)); s = Vector((-hz.y, hz.x, 0)).normalized() * .035
        for i in range(m + 1):
            p = a.lerp(b, i / m)
            if any((p - q).length < .1 for q in done_) or i == 0 and a is P[0] and not ends[0] or i == m and b is P[-1] and not ends[1]: continue
            done_.append(p); bm(p, p + U * (h + .06), .085, .085, mat, c=.01, cuts=0); knob and ball(.055, tuple(p + U * (h + .1)), mat, 8, 1, 4)
        bm(a + U * h, b + U * h, .08, .06, mat, c=.012, cuts=0); bm(a + U * .14, b + U * .14, .05, .05, mat, c=0, cuts=0)
        [bm(a.lerp(b, i / g) + U * .14, a.lerp(b, i / g) + U * h, .032, .032, mat, c=0, cuts=0) for i in range(1, g) if min(abs(i / g - j / m) for j in range(m + 1)) * L > .06]
        if solid: hexa([tuple(q) for q in (a - s, b - s, b + s, a + s)] + [tuple(q + U * (h + .05)) for q in (a - s, b - s, b + s, a + s)])
def flight(n, p, turn, run, z1, w=.95, mat='WoodOak', side='WoodDark', rails='', closed=False, stone=False, steep=None):
    """A straight stair from p that climbs toward +x, turned. rails: l and r as one goes up. closed: nobody gets under it."""
    x, y, z0 = p; H = z1 - z0; m = math.ceil(H / .205); s = H / m; g = run / m; a = math.degrees(math.atan2(H, run)); a > (steep or 40.5) and print('! steep stair', round(a, 1))
    with on(n), at((x, y, 0), (0, 0, turn)):
        for i in range(m):
            z = z0 + s * (i + 1)
            if stone: bx((g + .03, w, s + .04), (g * (i + .5) - .015, 0, z - s / 2 - .02), mat=mat, c=.012, cuts=0, end=mat)
            else: bx((g + .04, w, .045), (g * (i + .5) - .02, 0, z - .0225), mat=mat, c=.01, cuts=0); bx((.02, w - .06, s - .03), (g * i + .02, 0, z - s / 2 - .02), mat=mat, c=0, cuts=0)
        d = Vector((run, 0, H)); e = d.normalized() * .12
        if not stone:
            for k in (-1, 1): prism([(-.02, z0), (.22, z0), (run, z1 - .3), (run, z1 + .0), (run - .05, z1 + .0), (-.02, z0 + s + .02)], .05, mat=side, p=(0, k * (w / 2 + .0), 0), c=0)
        if closed:
            for k in (-1, 1): sheet([(0.02, k * (w / 2 - .02), z0), (run, k * (w / 2 - .02), z0), (run, k * (w / 2 - .02), z1 - .05)], (0, k, 0), closed if isinstance(closed, str) else 'WoodOld')
            sheet([(run, -w / 2, z0), (run, w / 2, z0), (run, w / 2, z1), (run, -w / 2, z1)], (1, 0, 0), closed if isinstance(closed, str) else 'WoodOld'); wedge = [(-g / 2, z0), (run, z0), (run, z1)]
        else: sheet([(.2, -w / 2, z0 + .0), (run, -w / 2, z1 - .28), (run, w / 2, z1 - .28), (.2, w / 2, z0 + .0)], (H, 0, -run), side); wedge = [(-g / 2, z0), (.25, z0), (run, z1 - .3), (run, z1)]
        poly_y(wedge, -w / 2, w / 2)
        for k in rails:
            t = 1 if k == 'l' else -1; q = lambda u: (run * u, t * (w / 2 - .04), z0 + s * .5 + H * u); rail([q(.03), q(1.)], .92, side)
class Stair:
    """A straight stair and the hole it needs above. x, y: the middle of its foot; turn: 0, 90, 180 or 270; ceil: the height of the ceiling, or of the beams beside the hole."""
    def __init__(s, x, y, turn, z0, z1, ceil, w=.95, deg=39.5, run=None):
        H = z1 - z0; s.a = (x, y, turn, z0, z1, w); s.run = run or H / math.tan(math.radians(deg)); a = max(-.3, s.run * (ceil - 2.14 - z0) / H - .42); c, d = round(math.cos(math.radians(turn))), round(math.sin(math.radians(turn))); k = w / 2 + .015
        P = [(x + c * u - d * v, y + d * u + c * v) for u, v in ((a, -k), (s.run, k))]; s.hole = (min(P[0][0], P[1][0]), max(P[0][0], P[1][0]), min(P[0][1], P[1][1]), max(P[0][1], P[1][1])); s.open = {0: 'e', 90: 'n', 180: 'w', 270: 's'}[turn % 360]
    def make(s, n, **k): x, y, t, z0, z1, w = s.a; flight(n, (x, y, z0), t, s.run, z1, w, **k)
def guard(n, hole, r, z, open_, **k):
    """Rails around a hole in floor n of the room r. open_: the sides where one steps off: n (+y), e (+x), s, w. Sides at a wall need none."""
    x0, x1, y0, y1 = hole; e = .045; P = dict(s=((x0 - e, y0 - e), (x1 + e, y0 - e)), e=((x1 + e, y0 - e), (x1 + e, y1 + e)), n=((x1 + e, y1 + e), (x0 - e, y1 + e)), w=((x0 - e, y1 + e), (x0 - e, y0 - e))); far_ = dict(s=y0 - r[2], n=r[3] - y1, w=x0 - r[0], e=r[1] - x1); on_ = [q for q in 'senw' if q not in open_ and far_[q] > .3]
    f = lambda p, q: tuple(max(a + .03, min(b - .03, v)) for v, a, b in ((p, r[0], r[1]), (q, r[2], r[3])))
    with on(n):
        for q in on_: # a side beside a free one ends at the hole's edge
            a, b = [list(v) for v in P[q]]; i = 0 if q in 'sn' else 1
            for v, nb in ((a, 'senw'['senw'.index(q) - 1]), (b, 'senw'[('senw'.index(q) + 1) % 4])):
                if nb in open_: v[i] += e if v[i] < (hole[0] + hole[1] if i == 0 else hole[2] + hole[3]) / 2 else -e
            rail([(*f(*a), z), (*f(*b), z)], **k)
def gap(k, x, y, z, w, h, deep=0.):
    """An open way through the inner wall on side k (0 front, 1 right, 2 back, 3 left) at x, y."""
    with at((x, y, z), (0, 0, [0, 90, 180, -90][k])): opens.append(dict(kind='door', M=T[-1].copy(), w=w, h=h, y=.03 - deep, arch=0, k={}, used=True, plain=True))
def turning(n, z0, z1, a0, a1, r0, r1, c=(0, 0), mat='StoneCut', thick=.24, rails=True, iron='Iron', solid=9, steps_=None):
    """Steps that wind along a round wall from the angle a0 to a1 (0 is the front, against the clock)."""
    H = z1 - z0; m = steps_ or math.ceil(H / .205); s = H / m; P = lambda r, a: (c[0] + r * math.sin(math.radians(a)), c[1] - r * math.cos(math.radians(a))); A = lambda u: a0 + (a1 - a0) * u; sec = lambda u0, u1, e=0.: [P(r0, A(u0) ), P(r1, A(u0)), P(r1, A((u0 + u1) / 2)), P(r1, A(u1)), P(r0, A(u1))]; print('     winding stair: %.0f degrees in its middle' % math.degrees(math.atan2(H, (r0 + r1) / 2 * abs(math.radians(a1 - a0)))))
    with on(n):
        for i in range(m): z = z0 + s * (i + 1); slab(sec((i - .12) / m, (i + 1) / m), max(z0, z - thick), z, mat, solid=False)
        for i in range(solid):
            # each piece is flat, as steep as the stair is in its middle: near the axis a winding slope would be too steep to walk on
            u0, u1 = i / solid, (i + 1) / solid; q = [P(r0, A(u0)), P(r1, A(u0)), P(r1, A(u1)), P(r0, A(u1))]; k = H * (1 + .5 / m); c_ = z0 + k * (u0 + u1) / 2; t = k / ((r0 + r1) / 2 * abs(math.radians(a1 - a0))) * math.sin(abs(math.radians(a1 - a0)) / solid / 2); hs = [min(z1, c_ + t * r) for r in (-r0, -r1, r1, r0)]; o = [0, 1, 2, 3] if a1 > a0 else [3, 2, 1, 0]; hexa([(*q[j], max(z0 - .02, hs[j] - .4)) for j in o] + [(*q[j], max(z0, hs[j])) for j in o])
        if rails:
            R = r0 + .05; g = m // 2; Q = [(*P(R, A(i / g)), z0 + H * min(1., i / g + .5 / m)) for i in range(g + 1)]
            for i, q in enumerate(Q):
                if i % 2 == 0: bm(q, (q[0], q[1], q[2] + .95), .035, .035, iron, c=0, cuts=0); ball(.035, (q[0], q[1], q[2] + .97), iron, 6, 1, 3)
            rod([(q[0], q[1], q[2] + .92) for q in Q], .022, 6, iron); rod([(q[0], q[1], q[2] + .5) for q in Q], .012, 4, iron)
            for a, b in zip(Q[::2], Q[2::2]): d = Vector((b[1] - a[1], a[0] - b[0], 0)).normalized() * .03; o = [Vector(a) - d, Vector(b) - d, Vector(b) + d, Vector(a) + d]; o = o[::-1]; hexa([tuple(v) for v in o] + [tuple(v + Vector((0, 0, .95))) for v in o])
def ladder_to(n, foot, z1, turn, w=.55, lean=.45, over=.9, back=.62, on_=.6):
    """A ladder that one climbs while looking toward `turn` (0 is -y). foot: where it stands. Its top is held by the edge of the floor at z1, over
    which its rails go on as something to hold: one steps through between them, so there are no rungs."""
    x, y, z0 = foot; k = number('ladder')
    with on(n), at((x, y, 0), (0, 0, turn)):
        L = z1 + over - z0; f = lean / (z1 - z0); ladder((0, 0, z0), (0, -f * L, z0 + L), w, till=z1 + .02); mark(f'ladder{k}_a', (0, back, z0), 0); mark(f'ladder{k}_b', (0, -lean - on_, z1), 0)

# ---------------------------------------------------------------- round rooms
@contextmanager
def bent(R, c=(0, 0), first=None):
    """What is made flat in here, at x along the wall and y into it, is bent around a room with the radius R; x = 0 is at the front, and x runs with the clock."""
    b = now[0]; k = len(b.V); T.append(Matrix.Identity(4))
    try: yield
    finally:
        T.pop(); M = np.array(T[-1])
        for i in range(k, len(b.V)): V = b.V[i]; a = V[:, 0] / R; q = R + V[:, 1]; W = np.stack([c[0] - q * np.sin(a), c[1] - q * np.cos(a), V[:, 2]], 1); b.V[i] = W @ M[:3, :3].T + M[:3, 3]
def polar(r, a, c=(0, 0)): return (c[0] + r * math.sin(math.radians(a)), c[1] - r * math.cos(math.radians(a)))
def round_room(n, R, z, t=.35, c=(0, 0), mat='Plaster', floor='Planks', ceil='WoodOld', hole=None, up=None, inner_=1.5, kick='WoodDark', sides=32, base=None, seg=16, walls=True, cap=True, beams=0, thick=.95, trim='WoodDark', low=None, z_solid=None):
    """hole, up: (a0, a1) where the ring between inner_ and the wall is open in the floor and in the ceiling. low: the walls of the room below end here (for its slab)."""
    z0, z1 = z; low_ = tops.get(n - 1, (z0, None)); base = base if base is not None else (0. if n == 0 else low_[0] if 0 < z0 - low_[0] < .5 else z0 - .2); tops.setdefault(n, (z1, R)); step = 360 / sides; r_ = [0, inner_ * .5, inner_, (inner_ + R) / 2, R + .07]; C = Vector((*c, 0))
    def open_(h, a): return h is not None and (a - h[0]) % 360 < (h[1] - h[0])
    def disc_(z, to, m, h):
        V = [(*polar(r, i * step, c), z) for r in r_ for i in range(sides)]; F = []; U = []; s = (rnd(0, 7), rnd(0, 7))
        for j in range(4):
            for i in range(sides):
                if j >= 2 and open_(h, (i + .5) * step): continue
                k = (i + 1) % sides; f = (j * sides + i, (j + 1) * sides + i, (j + 1) * sides + k, j * sides + k); f = f[1:] if j == 0 else f; f = f if to > 0 else f[::-1]; F.append(f); U += [(V[q][0] + s[0], V[q][1] + s[1]) for q in f]
        add(V, F, U, m, 30.)
    with on(n, z0):
        disc_(z0, 1, floor, hole); cap and disc_(z1, -1, ceil, up)
        if hole and low_[1]: # the wall goes on behind the opening
            m = round((hole[1] - hole[0]) / step); A = [hole[0] + (hole[1] - hole[0]) * i / m for i in range(m + 1)]; [sheet([(*polar(low_[1], a, c), base - .01), (*polar(low_[1], b, c), base - .01), (*polar(low_[1], b, c), z0), (*polar(low_[1], a, c), z0)], (*(-v for v in polar(1, (a + b) / 2)), 0), mat) for a, b in zip(A, A[1:])]
        if hole: # its rim
            m = round((hole[1] - hole[0]) / step); A = [hole[0] + (hole[1] - hole[0]) * i / m for i in range(m + 1)]; [sheet([(*polar(inner_, a, c), base), (*polar(inner_, b, c), base), (*polar(inner_, b, c), z0), (*polar(inner_, a, c), z0)], (*polar(1, (a + b) / 2), 0), 'WoodDark') for a, b in zip(A, A[1:])]
            for a, s in ((hole[0], 1), (hole[1], -1)): sheet([(*polar(inner_, a, c), base), (*polar(R, a, c), base), (*polar(R, a, c), z0), (*polar(inner_, a, c), z0)], (*polar(1, a + 90 * s), 0), 'WoodDark')
        if beams: here = now[0]; now[0] = floor_of(n + 1) if cap else here
        for i in range(beams):
            y = c[1] - R + 2 * R * (i + .5) / beams; h = math.sqrt(R * R - (y - c[1]) ** 2); e = [-h, h]
            if up: X = [x for x in np.linspace(-h, h, 161) if not (math.hypot(x, y - c[1]) > inner_ - .05 and open_((up[0] - 4, up[1] + 4), math.degrees(math.atan2(x, -(y - c[1])))))]; e = []; [(e.append(x) if not e or q is None or x - q > .06 * h else None) for q, x in zip([None] + X, X)]; e = sorted({X[0], X[-1], *[q for a, b in zip(X, X[1:]) if b - a > .06 * h for q in (a, b)]}) if X else []
            for a, b in zip(e[::2], e[1::2]):
                if b - a > .4: bx((b - a, .13, .15), (c[0] + (a + b) / 2, y, z1 - .065), mat='WoodDark', c=.012, cuts=0)
        if beams: now[0] = here
        # the wall: flat first, then bent
        H = []; W = math.tau * R
        for o in opens:
            q = o['M'].translation - C; f = o['M'].to_3x3() @ Vector((0, -1, 0)); d = math.hypot(q.x, q.y)
            if Vector((q.x, q.y, 0)).normalized().dot(f) < .97 or not -.05 < d - R < thick or not z0 - .15 < q.z < z1 - .3: continue
            a = math.atan2(q.x, -q.y); o['used'] = True; H.append((o, -a * R, max(q.z, z0) if o['kind'] == 'win' else z0, d - R))
        if walls:
            H2 = [h for h in H]
            with bent(R, c): inner_wall_round(W, z0, z1, mat, H2, trim, kick)
        S = sorted((math.degrees(-x / R) % 360, o['w'], min(z0 + o['h'], z1)) for o, x, z, d in H if o['kind'] == 'door'); s0, s1 = z_solid or (z0, z1)
        for i in range(seg if s1 > s0 else 0):
            a, b = 360 * i / seg, 360 * (i + 1) / seg; pieces = [(a, b, s0)]
            for d, w, h in S:
                e = math.degrees(math.asin(w / 2 / R)); q = []
                for a_, b_, lo in pieces:
                    for sh in (-360, 0, 360):
                        l, r = d - e + sh, d + e + sh
                        if l < b_ and r > a_ and lo == s0: q += [(a_, l, lo)] * (l > a_ + .3) + [(r, b_, lo)] * (r < b_ - .3) + [(max(a_, l), min(b_, r), h)]; break
                    else: q.append((a_, b_, lo))
                pieces = q
            for a_, b_, lo in pieces: P4 = [polar(R, a_, c), polar(R + t, a_, c), polar(R + t, b_, c), polar(R, b_, c)]; hexa([(*q, lo) for q in P4] + [(*q, s1) for q in P4])
        # the slab
        if hole: hexa([(*polar(inner_, 360 * i / seg, c), h) for h in (base, z0) for i in range(seg)]); m = max(2, round((360 - hole[1] + hole[0]) / 24)); A = [hole[1] + (360 - hole[1] + hole[0]) * i / m for i in range(m + 1)]; [hexa([(*polar(r, a, c), h) for h in (base, z0) for r, a in ((inner_ * .98, p), (R + t, p), (R + t, q), (inner_ * .98, q))]) for p, q in zip(A, A[1:])]
        else: hexa([(*polar(R + t, 360 * i / seg, c), h) for h in (base, z0) for i in range(seg)])
    n_ = 16; V = [((math.sin(math.tau * i / n_), -math.cos(math.tau * i / n_), 0.), R * .995 + c[0] * math.sin(math.tau * i / n_) - c[1] * math.cos(math.tau * i / n_)) for i in range(n_)] + [((0, 0, -1), -(z0 - (.06 if n == 0 else UNDER))), ((0, 0, 1), z1 + .25)]; vols.append(V)
def cone(r0, z0, r1, z1, n=16):
    """The outside is open under a round roof too: r0 wide at z0, r1 at z1."""
    m = (r0 - r1) / (z1 - z0); vols.append([((math.sin(math.tau * i / n), -math.cos(math.tau * i / n), m), r0 + m * z0) for i in range(n)] + [((0, 0, -1), -z0)])
def inner_wall_round(W, z0, z1, mat, H, trim, kick):
    """As inner_wall, all around: the seam is at the back unless an opening lies there."""
    cut_ = -W / 2; ring_ = [(x if x > cut_ else x + W) for _, x, _, _ in H]
    while any(abs((x - cut_ + W / 2) % W - W / 2) < o['w'] / 2 + .1 for (o, x, _, _) in H): cut_ += .1
    H = [(o, (x - cut_) % W - W / 2, z, d) for o, x, z, d in H]; sh = cut_ + W / 2; T.append(Matrix.Translation((sh, 0, 0)))
    try: R = W / math.tau; HouseKit.CELL[0] = .45; inner_wall(W, z0, z1, mat, None, (), None, 0, None, thick=2, solid=False, H=H, trim=trim)
    finally: T.pop(); HouseKit.CELL[0] = 0

# ---------------------------------------------------------------- what stands in the rooms
_sizes = {}
def size(kind):
    """How much room all versions of this kind take: x0, x1, y0, y1, height. The back is at y1."""
    if kind in _sizes: return _sizes[kind]
    import glob; lo = [9.] * 3; hi = [-9.] * 3; F = [f for g in ('Furniture', 'Works', 'Breakables') for f in glob.glob(os.path.join(ASSETS, 'Models', g, kind + '_*.glb')) if f.rsplit('_', 1)[1][:-4].isdigit()]
    if not F: raise ValueError('no such kind: ' + kind)
    for f in F:
        b = open(f, 'rb').read(); j = json.loads(b[20:20 + struct.unpack('<I', b[12:16])[0]])
        def go(i, o):
            nd = j['nodes'][i]; o = [a + b_ for a, b_ in zip(o, nd.get('translation', (0, 0, 0)))]
            for p in (j['meshes'][nd['mesh']]['primitives'] if 'mesh' in nd else ()):
                a = j['accessors'][p['attributes']['POSITION']]
                for k in range(3): lo[k] = min(lo[k], a['min'][k] + o[k]); hi[k] = max(hi[k], a['max'][k] + o[k])
            [go(c, o) for c in nd.get('children', ())]
        [go(i, (0, 0, 0)) for i in j['scenes'][0]['nodes']]
    _sizes[kind] = (lo[0], hi[0], -hi[2], -lo[2], hi[1]); return _sizes[kind]
def put(kind, x, y, turn=0, z=None):
    """Any version of this kind stands here. turn 0: its front looks to -y. It goes to the floor that was made last, or where `with on(n)` says."""
    size(kind); mark('put_' + kind, (x, y, level[1] if z is None else z), turn)
def clear_(kind, x, y, z): # nothing hangs before a window
    for o in opens:
        p = o['M'].translation
        if o['kind'] == 'win' and math.hypot(p.x - x, p.y - y) < o['w'] / 2 + .75 and p.z - .45 < z < p.z + o['h'] + .35: print(f'  ! {kind} at {x:.2f} {y:.2f} {z:.2f} hangs close to the window at {p.x:.2f} {p.y:.2f}, {o["w"]:.2f} wide')
def against(k, kind, s, r, z=None, gap=.03, out=0.):
    """With its back at the wall k of the room r, at s along it (x at the front and the back, y at the sides)."""
    e = size(kind)[3] + gap + out; x, y = [(s, r[2] + e), (r[1] - e, s), (s, r[3] - e), (r[0] + e, s)][k]; z is None or clear_(kind, x, y, z); put(kind, x, y, [180, -90, 0, 90][k], z)
def lantern(x, y, z, hang=.35):
    """A lamp with a candle under a beam or a ceiling at z. It hangs higher than heads."""
    b = max(level[1] + 2.13, z - hang - .24); b = min(b, z - .25); t = b + .2; k = dict(mat='Iron', angle=20)
    rod([(x, y, z), (x, y, t + .03)], .007, 4, 'Iron'); lat([(0, t - .005), (.085, t - .005), (.09, t + .005), (.035, t + .045), (0, t + .05)], 6, (x, y, 0), **k); lat([(0, b), (.08, b), (.085, b + .012), (.06, b + .022), (0, b + .022)], 6, (x, y, 0), **k)
    for i in range(6): a = math.tau * i / 6; p, q = x + .075 * math.cos(a), y + .075 * math.sin(a); rod([(p, q, b + .01), (p, q, t)], .0055, 4, 'Iron')
    lat([(0, b + .02), (.024, b + .02), (.024, b + .09), (0, b + .095)], 6, (x, y, 0), mat='Linen', angle=30); lat([(0, b + .095), (.014, b + .11), (.011, b + .13), (0, b + .165)], 6, (x, y, 0), mat='Glow@light', angle=60); mark('light', (x, y, b + .1))
def around_wall(kind, a, R, c=(0, 0), z=None, gap=.03, out=0.):
    """With its back at a round wall, in the direction a."""
    x0, x1, y0, y1, _ = size(kind); w = max(-x0, x1); d = math.sqrt(R * R - w * w) - y1 - gap - out; x, y = polar(d, a, c); put(kind, x, y, a + 180, z)
def hearth(p, turn, z0, z1, w=1.9, d=.8, mat='StoneRubble', cap='StoneCut', open_=(1.05, .95), up=.62):
    """An open fire with its hood, its back to +y at p. up: how wide the hood is at the ceiling, against w."""
    x, y = p; a, h = open_; s = (w - a) / 2
    with at((x, y, z0), (0, 0, turn)):
        for k in (-1, 1): bx((s, d, h), (k * (a + s) / 2, -d / 2, h / 2), mat=mat, c=.02, cuts=0, along='z', end=mat)
        sheet([(-a / 2, -.12, 0), (a / 2, -.12, 0), (a / 2, -.12, h + .1), (-a / 2, -.12, h + .1)], (0, -1, 0), 'StoneDark'); sheet([(-a / 2, -d, h - .01), (a / 2, -d, h - .01), (a / 2, 0, h - .01), (-a / 2, 0, h - .01)], (0, 0, -1), 'StoneDark')
        bx((w + .12, d + .05, .2), (0, -d / 2 - .02, h + .1), mat=cap, c=.03, cuts=0, end=cap); bx((w + .2, d + .14, .06), (0, -d / 2 - .06, h + .23), mat='WoodDark', c=.012, cuts=0); t = z1 - z0 - h - .24
        with at((0, 0, h + .24)): loft([[(-w / 2, -d + .04, 0), (w / 2, -d + .04, 0), (w / 2, 0, 0), (-w / 2, 0, 0)], [(-w / 2 * up, -d * .62, t * .75), (w / 2 * up, -d * .62, t * .75), (w / 2 * up, 0, t * .75), (-w / 2 * up, 0, t * .75)], [(-w / 2 * up, -d * .62, t), (w / 2 * up, -d * .62, t), (w / 2 * up, 0, t), (-w / 2 * up, 0, t)]], mat, (False, False), angle=30)
        bx((w + .1, .5, .05), (0, -d - .24, .025), mat='Flagstones', c=.01, cuts=0, end='Flagstones'); lat([(.36, .0), (.3, .05), (.14, .08), (0, .09)], 10, (0, -d * .52, 0), mat='Ember', wob=.1); [log((-.3 + .1 * i, -d * .5 + (-.12, .1, .02)[i], .07 + .05 * i), (.25 + .05 * i, -d * .5 + (.1, -.1, -.03)[i], .1 + .06 * i), .05, .045, 'BarkOak', 7, n=1) for i in range(3)]
        sol((w, d, z1 - z0), (0, -d / 2, (z1 - z0) / 2)); mark('fire', (0, -d * .5, .14)); mark('light', (0, -d - .25, .6))
def breast(p, w, d, z0, z1, mat='Brick', skirt='StoneCut'):
    """What is seen of a chimney in the rooms over the hearth. p: its middle."""
    core(w, d, z1 - z0, (*p, z0), mat, rough=.006, seg=.8, caps=(False, False)); skirt and bx((w + .1, d + .1, .1), (*p, z0 + .05), mat=skirt, c=.015, cuts=0, end=skirt); sol((w, d, z1 - z0), (*p, (z0 + z1) / 2))
def post(x, y, z0, z1, w=.2, mat='WoodDark', braces=(), along=.6):
    """braces: directions in degrees of the slanting pieces at its top."""
    bm((x, y, z0), (x, y, z1), w, w, mat, c=.02, cuts=1); sol((w, w, z1 - z0), (x, y, (z0 + z1) / 2))
    for a in braces: c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); bm((x + c * w * .3, y + s * w * .3, z1 - along), (x + c * along, y + s * along, z1 - .02), .1, .1, mat, c=.01, cuts=0)
def boards(p, q, z0, h, n=3, mat='WoodOld', solid=True, t=.04, posts_=True):
    """A fence of lying boards, as between stalls."""
    p, q = Vector((*p, z0)), Vector((*q, z0)); d = q - p; U = Vector((0, 0, 1)); g = h / n
    for i in range(n): bm(p + U * (g * (i + .5)), q + U * (g * (i + .5)), t, g - .02, mat, c=.006, cuts=1, roll=0)
    if posts_: [bm(e, e + U * (h + .12), .11, .11, 'WoodDark', c=.012, cuts=0) for e in (p, q)]
    if solid: s = Vector((-d.y, d.x, 0)).normalized() * .05; o = [p - s, q - s, q + s, p + s]; hexa([tuple(v) for v in o] + [tuple(v + U * h) for v in o])

# ---------------------------------------------------------------- the end: the outside opens, three files are written
def carve(b, P):
    """Takes away what lies between the planes P (n, d: n·p < d), and cuts what reaches into it."""
    if not b.V: return
    V = np.concatenate(b.V); C = np.concatenate(b.C); K = np.array(b.K); U = np.concatenate(b.U); s = np.r_[0, np.cumsum(K)[:-1]]; N = np.array([p[0] for p in P], float); d = np.array([p[1] for p in P], float); D = V @ N.T - d
    away = np.logical_and.reduceat((D > -1e-5)[C], s, axis=0).any(1); hit = np.nonzero(~away)[0]
    if not len(hit): return
    keep = np.ones(len(K), bool); keep[hit] = False; VV = [V]; nC, nK, nU, nM, nA = [], [], [], [], []; o = len(V)
    for f in hit:
        c = C[s[f]:s[f] + K[f]]; poly = [(V[i], U[s[f] + j]) for j, i in enumerate(c)]
        for n, e in zip(N, d):
            h = [float(n @ p[0] - e) for p in poly]
            if max(h) <= 1e-5: continue
            if min(h) >= -1e-5: poly and (nK.append(len(poly)), VV.append(np.array([p[0] for p in poly])), nC.append(np.arange(o, o + len(poly))), nU.append(np.array([p[1] for p in poly])), nM.append(b.M[f]), nA.append(b.A[f])); o += len(poly); poly = []; break
            I, O = [], []
            for i in range(len(poly)):
                p, q, x, y = poly[i - 1], poly[i], h[i - 1], h[i]
                if x * y < 0: t = x / (x - y); m = (p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t); I.append(m); O.append(m)
                if y <= 0: I.append(q)
                if y >= 0: O.append(q)
            if len(O) > 2: nK.append(len(O)); VV.append(np.array([p[0] for p in O])); nC.append(np.arange(o, o + len(O))); nU.append(np.array([p[1] for p in O])); nM.append(b.M[f]); nA.append(b.A[f]); o += len(O)
            poly = I
            if len(poly) < 3: break
    k = np.repeat(keep, K); i = np.nonzero(keep)[0]; b.V = [np.concatenate(VV)]; b.C = [np.concatenate([C[k], *nC])]; b.K = [int(K[j]) for j in i] + nK; b.U = [np.concatenate([U[k], *nU])]; b.M = [b.M[j] for j in i] + nM; b.A = [b.A[j] for j in i] + nA; b.n = o
def cut_box(x0, x1, y0, y1, z0, z1):
    """Opens the outside here (in the present place, straight or turned)."""
    M = np.array(T[-1]); P = [((-1, 0, 0), -x0), ((1, 0, 0), x1), ((0, -1, 0), -y0), ((0, 1, 0), y1), ((0, 0, -1), -z0), ((0, 0, 1), z1)]; carve(now[0], [(M[:3, :3] @ np.array(n, float), d + float((M[:3, :3] @ np.array(n, float)) @ M[:3, 3])) for n, d in P])
def write_solid(path):
    f = os.path.join(ASSETS, 'Models', *path.split('/')) + '.glb'; V = []; I = []
    for P, F in solids: o = len(V); V += [(x, z, -y) for x, y, z in P]; I += [o + q for g in F for i in range(1, len(g) - 1) for q in (g[0], g[i], g[i + 1])]
    V = np.array(V, '<f4'); I = np.array(I, '<u2'); a, b = I.tobytes(), V.tobytes(); a += b'\0' * (-len(a) % 4)
    j = json.dumps({'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'name': 'solid', 'mesh': 0}], 'meshes': [{'name': 'solid', 'primitives': [{'attributes': {'POSITION': 1}, 'indices': 0}]}], 'buffers': [{'byteLength': len(a) + len(b)}],
        'bufferViews': [{'buffer': 0, 'byteOffset': 0, 'byteLength': len(I) * 2, 'target': 34963}, {'buffer': 0, 'byteOffset': len(a), 'byteLength': len(b), 'target': 34962}],
        'accessors': [{'bufferView': 0, 'componentType': 5123, 'count': len(I), 'type': 'SCALAR'}, {'bufferView': 1, 'componentType': 5126, 'count': len(V), 'type': 'VEC3', 'min': [float(q) for q in V.min(0)], 'max': [float(q) for q in V.max(0)]}]}, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4)
    open(f, 'wb').write(struct.pack('<4sII', b'glTF', 2, 28 + len(j) + len(a) + len(b)) + struct.pack('<I4s', len(j), b'JSON') + j + struct.pack('<I4s', len(a) + len(b), b'BIN\0') + a + b); print('##', path, len(solids), 'pieces', '! too many' if len(solids) > 150 else '')
def finish_(path, **k):
    if 'in' not in store: dormers.clear(); return done(path, **k)
    ins, ms = store.pop('in'); [carve(b, v) for v in vols for b in bags if b.name == 'body']; done(path, **k)
    for o in opens:
        if not o.get('used'): c = o['M'].translation; print('  ! no room behind the', o['kind'], 'at %.2f %.2f %.2f' % tuple(c))
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    bags[:] = ins; marks[:] = ms; ins and done(path + '_inside', ground=False); write_solid(path + '_solid'); dormers.clear(); vols.clear()
finish[0] = finish_
