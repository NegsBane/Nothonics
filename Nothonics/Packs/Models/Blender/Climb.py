"""Towers and mills that one can go into: round and straight walls with real openings, floors with a hole for the stair, stairs, rails, doors, windows.
Every piece goes where it belongs: what is seen from outside, the floors inside (layer 0, 1 …), and what is solid (P.hit).
Angles are in degrees against the clock as seen from above; the front is at -90."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Houses import *

def pol(r, a, z=0.): return (r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), z)
def line(points): z, r = zip(*points); return lambda q: float(np.interp(q, z, r))
def around(step, *extra, a0=-90., span=360.):
    """Angles from a0 on: even steps, and exactly the extra ones."""
    X = sorted({round((e - a0) % 360, 3) for e in extra if (e - a0) % 360 <= span}); n = round(span / step); return [a0 + q for q in sorted(X + [i * span / n for i in range(n + 1) if all(min(abs(i * span / n - x), 360 - abs(i * span / n - x)) > step * .3 or x in (0, span) and 0 for x in X)])]
def loop(A):
    """The angles closed to a ring, as pairs."""
    A = sorted({round(a % 360, 3) for a in A}); return list(zip(A, A[1:] + [A[0] + 360]))
def within(a, h): return abs((a - h[0] + 180) % 360 - 180) < h[1]
def inrange(a, a0, a1): return 0 < (a - a0) % 360 < a1 - a0
def face(m, pts, uv, soft=False): P.add(m, pts, [tuple(range(len(pts)))], uv, soft)

# ---------------------------------------------------------------- round
def round_wall(Ro, Ri, z0, top, holes=(), m='StoneBlocks', mi='StoneRough', rev=None, floors=(), step=15., lean=None, bands=(), hits=True):
    """Ro, Ri: how far it reaches at a height. holes: (angle, width, from, to, door?). floors: where each room begins and the last one ends. lean: how far the outside is off to the right."""
    H = [(a, math.degrees(w / 2 / ((Ro(z) + Ri(z)) / 2)), z, zz, d) for a, w, z, zz, d in holes]; lean = lean or (lambda z: 0.); e = [q for a, h, *_ in H for q in (a - h, a + h)]
    if P.far: H = []; e = []; step = 45.
    pt = lambda R, a, z, o=0.: (lambda p: (p[0] + o * lean(z), p[1], z))(pol(R(z), a)); R0 = max(Ro(z0), Ro(top))
    def skin(R, zs, inner, mat_, turn_):
        V = []; F = []; U = []; ix = {}
        def v(a, z):
            k = (round(a % 360, 3), round(z, 4))
            if k not in ix: ix[k] = len(V); V.append(pt(R, a, z, 0. if inner else 1.))
            return ix[k]
        for a, b in loop(around(step, *e)):
            for c, d in zip(zs, zs[1:]):
                if any(within((a + b) / 2, h) and h[2] < (c + d) / 2 < h[3] for h in H): continue
                q = [(a, c), (b, c), (b, d), (a, d)]; q = q[::-1] if inner else q; F.append(tuple(v(*x) for x in q)); U += [(math.radians(x[0]) * R0, x[1]) for x in q]
        P.add(mat_, V, F, U, True)
    cutz = lambda lo, hi: sorted({lo, hi, *[z for z in bands if lo < z < hi], *[q for h in H for q in h[2:4] if lo < q < hi]})
    with layer('out'):
        skin(Ro, cutz(z0, top), False, m, 1)
        for a, h, c, d, _ in H:  # the depth of the openings
            mr = rev or m; Q = lambda s, z: (pt(Ro, a + s * h, z, 1.), pt(Ri, a + s * h, z)); (o0, i0), (o1, i1) = Q(-1, c), Q(1, c); (o2, i2), (o3, i3) = Q(-1, d), Q(1, d); w = math.dist(o0, o1); t = math.dist(o0, i0)
            face(mr, [i0, o0, o2, i2][::-1], [(t, d), (0, d), (0, c), (t, c)]); face(mr, [o1, i1, i3, o3][::-1], [(0, d), (t, d), (t, c), (0, c)]); face(mr, [o0, o1, i1, i0], [(0, 0), (w, 0), (w, t), (0, t)]); face(mr, [o2, i2, i3, o3], [(0, 0), (0, t), (w, t), (w, 0)])
    for k, (lo, hi) in enumerate(zip(floors, floors[1:])):
        with layer(k): skin(Ri, cutz(lo, hi), True, mi, -1)
    if hits and P.kind == 'solid':
        D_ = [h for h in H if h[4]]
        for a, b in loop(around(22.5, *[q for h in D_ for q in (h[0] - h[1], h[0] + h[1])])):
            lo = next((h[3] for h in D_ if within((a + b) / 2, h)), z0); ro = lambda q: (min(Ro(q), Ro(z0 + .6 * (top - z0)) + .5)); ring_ = lambda z: [pt(Ri, a, z), pt(ro, a, z), pt(ro, b, z), pt(Ri, b, z)]; P.hit(ring_(lo), ring_(top))
def deck(z, R, k, hole=None, m='Planks', under=None, thick=.2, joists='WoodDark', r0=1.5, turn=0.):
    """A round floor. hole: (from angle, to angle, inner radius, outer radius) for the stair. Its top is at z."""
    P.levels[str(k)] = z
    if hole: h0, h1, r0, r1 = hole
    r1 = r1 if hole else R; A = loop(around(15., *([h0, h1] if hole else []))); under = under or m; c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn)); uv = lambda q: [(p[0] * c + p[1] * s, p[1] * c - p[0] * s) for p in q]
    def slab(q):
        T = [(*p[:2], z) for p in q]; B = [(*p[:2], z - thick) for p in q][::-1]; face(m, T, uv(T)); face(under, B, uv(B))
    with layer(k):
        slab([pol(r0, a) for a, _ in A])
        for a, b in A:
            if not (hole and inrange((a + b) / 2, h0, h1)): slab([pol(r0, a), pol(r1, a), pol(r1, b), pol(r0, b)])
            else: face('WoodDark', [pol(r0, b, z), pol(r0, a, z), pol(r0, a, z - thick), pol(r0, b, z - thick)], [(0, thick), (r0 * math.radians(b - a), thick), (r0 * math.radians(b - a), 0), (0, 0)])
            if r1 < R - .01:
                slab([pol(r1, a), pol(R, a), pol(R, b), pol(r1, b)])
                if hole and inrange((a + b) / 2, h0, h1): l = r1 * math.radians(b - a); face('WoodDark', [pol(r1, a, z), pol(r1, b, z), pol(r1, b, z - thick), pol(r1, a, z - thick)], [(0, thick), (l, thick), (l, 0), (0, 0)])
        if hole:
            for a, s_ in ((h0, 1), (h1, -1)): q = [pol(r0, a, z), pol(r1, a, z), pol(r1, a, z - thick), pol(r0, a, z - thick)]; face('WoodDark', q[::s_], [(0, 0), (1, 0), (1, thick), (0, thick)][::s_])
        if joists:
            for x in np.arange(-R + .35, R - .2, .72):
                y = np.linspace(-1, 1, 81) * math.sqrt(R * R - x * x); free = [not (hole and r0 - .05 < math.hypot(x, q) < r1 + .05 and inrange(math.degrees(math.atan2(q, x)), h0 - 3, h1 + 3)) for q in y]; i = 0
                while i < 81:
                    j = i
                    while j < 81 and free[j]: j += 1
                    if j - i > 6: beam((x, y[i], z - thick - .07), (x, y[j - 1], z - thick - .07), .12, joists, .14)
                    i = max(j, i + 1)
    if P.kind == 'solid':
        B = [pol(r0, 15 + 30 * i) for i in range(12)]; put_ = lambda q: P.hit([(*p[:2], z - thick) for p in q], [(*p[:2], z) for p in q]); [put_([B[i], B[i + 1], B[10 - i], B[11 - i]][::-1]) for i in range(5)]
        for a, b in loop(around(30., *([h0, h1] if hole else []))):
            if not (hole and inrange((a + b) / 2, h0, h1)): put_([pol(r0 - .06, a), pol(R, a), pol(R, b), pol(r0 - .06, b)])
            elif r1 < R - .01: put_([pol(r1, a), pol(R, a), pol(R, b), pol(r1, b)])
def helix(a0, a1, z0, z1, r0, r1, k, m='StoneRough', thick=.16, rail=1, posts='WoodDark', hits=True, open_=False, sector=26.):
    """A winding stair, up against the clock. The last step is as high as the floor above. rail: 1 inside, 2 outside too.
    What people walk on are flat pieces, as steep as the stair is in its middle: near the axis a winding slope would be too steep."""
    n = round((z1 - z0) / .195); da = (a1 - a0) / n; h = (z1 - z0) / n
    with layer(k):
        for i in range(n):
            a, b = a0 + i * da, a0 + (i + 1) * da; z = z0 + (i + 1) * h; lo = max(z0 - .02, z - h - thick); la = max(z0 - .02, lo - h * .5); lb = max(z0 - .02, lo + h * .5); V = [pol(r0, a, la), pol(r1, a, la), pol(r1, b, lb), pol(r0, b, lb), pol(r0, a, z), pol(r1, a, z), pol(r1, b, z), pol(r0, b, z)]; u0 = rnd(0, 3)
            for f in ((4, 5, 6, 7), (0, 1, 5, 4), (3, 0, 4, 7), (3, 2, 1, 0)) + (((2, 3, 7, 6),) if i == n - 1 else ()): q = [V[j] for j in f]; x = Vector(q[1]) - Vector(q[0]); x = x.normalized(); y = (Vector(q[2]) - Vector(q[0])); y = (y - x * y.dot(x)).normalized(); face(m, q, [((Vector(p) - Vector(q[0])).dot(x) + u0, (Vector(p) - Vector(q[0])).dot(y) + u0) for p in q])
        for rr in (r0 + .04, r1 - .04)[:int(rail)]:
            q = [pol(rr, a0 + (i + .5) * da, z0 + (i + 1) * h) for i in range(0, n, 3)]; [rod(p, (p[0], p[1], p[2] + .95), .03, posts, 5) for p in q]; [rod((*p[:2], p[2] + .93), (*w[:2], w[2] + .93), .035, posts, 6) for p, w in zip(q, q[1:])]
    if hits and P.kind == 'solid':
        c = max(1, math.ceil((a1 - a0) / sector)); t = (z1 - z0) / ((r0 + r1) / 2 * math.radians(a1 - a0)) * math.sin(math.radians(a1 - a0) / c / 2); zz = lambda a: z0 + (z1 - z0) * (a - a0) / (a1 - a0)
        for i in range(c): a, b = a0 + (a1 - a0) * i / c, a0 + (a1 - a0) * (i + 1) / c; za, zb = zz(a), zz(b); q = [pol(r0, a), pol(r1, a), pol(r1, b), pol(r0, b)]; zc = (za + zb) / 2 + .02; w_ = [max(z0, min(z1, zc + t * r)) for r in (-r0, -r1, r1, r0)]; P.hit([(*p[:2], z - thick - .1) for p, z in zip(q, w_)], [(*p[:2], z) for p, z in zip(q, w_)]); [P.hit([(*p[:2], z) for p, z in zip(w, (za, za, zb, zb))], [(*p[:2], z + 1.) for p, z in zip(w, (za, za, zb, zb))]) for w in [[pol(x, a), pol(x + .05, a), pol(x + .05, b), pol(x, b)] for x in (r0 - .05, r1 - .03)[:int(rail)]]]
def guard(pts, k, z, m='WoodDark', h=1., posts=True, hits=True):
    """A rail along points on a floor at z."""
    with layer(k):
        for a, b in zip(pts, pts[1:]): [rod((*a[:2], z + q), (*b[:2], z + q), .035 if q == h else .025, m, 6) for q in (h, h * .5)]
        [beam((*p[:2], z - .02), (*p[:2], z + h + .06), .08, m) for p in pts]
    if hits:
        for a, b in zip(pts, pts[1:]): d = (Vector(b[:2]) - Vector(a[:2])).normalized() * .03; o = Vector((d.y, -d.x)); a_, b_ = Vector(a[:2]), Vector(b[:2]); q = [a_ + o, b_ + o, b_ - o, a_ - o]; P.hit([(*p, z) for p in q], [(*p, z + h) for p in q])
def arc_(r, a, b, step=22.5): n = max(1, round((b - a) / step)); return [pol(r, a + (b - a) * i / n) for i in range(n + 1)]
def cone(points, sides, k=None, m='RoofSlate', under='Planks', to=(0, 0, 0), top=(0, 0), thick=.1, a0=0.):
    """A roof of (radius, height) from the eaves up; seen from below too. Its underside belongs to the outside like the roof itself: the eaves reach over
    the walls, and nobody may look through them from the street, also while the rooms are not loaded. k: the floor under it (far away the underside of such a roof is left out). top: how far its tip is off."""
    z0, z1 = points[0][1], points[-1][1]; V = P.d; P.d = {}; turned(points, sides, to, m, a0, soft=sides > 6); O = P.d; P.d = {}
    with layer('out'):
        if not (P.far and k not in (None, 'out')): turned([(max(0, r - thick * .4), z - thick) for r, z in points][::-1], sides, to, under, a0, soft=False)
        if not P.far: turned([(max(0, points[0][0] - thick * .4), z0 - thick), points[0]], sides, to, under, a0, soft=False) # the edge of the eaves, between the two
    I = P.d; P.d = V; bend = lambda v: (lambda t: (v[0] + top[0] * t * t, v[1] + top[1] * t * t, v[2]))(max(0, min(1, (v[2] - z0 - to[2]) / (z1 - z0))))
    for W in (O, I):
        for (m_, s, l), (v, f, u) in W.items(): q = P.d.setdefault((m_, s, l), ([], [], [])); b = len(q[0]); q[0].extend(Vector(bend(p)) for p in v); q[1].extend([b + i for i in g] for g in f); q[2].extend(u)

# ---------------------------------------------------------------- straight
def wall(a, b, z0, top, thick, holes=(), m='StoneBlocks', mi='StoneRough', rev=None, floors=(), head=None, hits=True):
    """A straight wall from a to b (its outer line; outside is to the right as one walks). holes: (how far along, width, from, to, door?). head(x): a gable, x from its middle."""
    va, vb = Vector(a), Vector(b); L = (vb - va).length; w = math.degrees(math.atan2(vb.y - va.y, vb.x - va.x)); c = (va + vb) / 2; H = [] if P.far else [(q - L / 2, w_ / 2, z, zz, d) for q, w_, z, zz, d in holes]; ins = L / 2 - thick; s = (rnd(0, 4), 0)
    def skin(y, lim, zs, inner, mat_):
        X = sorted({-lim, lim, *([0.] if head else []), *[q for h in H for q in (h[0] - h[1], h[0] + h[1])]}); ix = {}; V = []; F = []; U = []
        def v(x, z):
            k = (round(x, 4), round(z, 4))
            if k not in ix: ix[k] = len(V); V.append((x, y, z))
            return ix[k]
        for x0, x1 in zip(X, X[1:]):
            for c_, d in zip(zs, zs[1:]):
                if any(abs((x0 + x1) / 2 - h[0]) < h[1] and h[2] < (c_ + d) / 2 < h[3] for h in H): continue
                q = [(x0, c_), (x1, c_), (x1, d), (x0, d)]; q = q[::-1] if inner else q; F.append(tuple(v(*p) for p in q)); U += [(p[0] + s[0], p[1]) for p in q]
        if head and zs[-1] >= top - .01: q = [(-lim, top), (lim, top), (0, top + head(0) - (.0 if not inner else .0))]; q = q[::-1] if inner else q; b0 = len(V); V.extend((p[0], y, p[1]) for p in q); F.append((b0, b0 + 1, b0 + 2)); U.extend((p[0] + s[0], p[1]) for p in q)
        P.add(mat_, V, F, U)
    cutz = lambda lo, hi: sorted({lo, hi, *[q for h in H for q in h[2:4] if lo < q < hi]})
    with at((c.x, c.y, 0), w):
        with layer('out'):
            skin(0, L / 2, cutz(z0, top), False, m)
            for x, h, c_, d, _ in H:
                mr = rev or m; p = lambda sx, y, z: (x + sx * h, y, z); t = thick
                face(mr, [p(-1, 0, c_), p(-1, t, c_), p(-1, t, d), p(-1, 0, d)], [(0, c_), (t, c_), (t, d), (0, d)]); face(mr, [p(1, t, c_), p(1, 0, c_), p(1, 0, d), p(1, t, d)], [(0, c_), (t, c_), (t, d), (0, d)]); face(mr, [p(-1, 0, c_), p(1, 0, c_), p(1, t, c_), p(-1, t, c_)], [(0, 0), (2 * h, 0), (2 * h, t), (0, t)]); face(mr, [p(-1, t, d), p(1, t, d), p(1, 0, d), p(-1, 0, d)], [(0, 0), (2 * h, 0), (2 * h, t), (0, t)])
        for k, (lo, hi) in enumerate(zip(floors, floors[1:])):
            with layer(k if not isinstance(lo, tuple) else lo[1]): skin(thick, ins, cutz(lo if not isinstance(lo, tuple) else lo[0], hi if not isinstance(hi, tuple) else hi[0]), True, mi)
        if hits:
            x0 = -L / 2; col = lambda u, v_, lo: P.hit([(u, 0, lo), (v_, 0, lo), (v_, thick, lo), (u, thick, lo)], [(u, 0, top), (v_, 0, top), (v_, thick, top), (u, thick, top)])
            for x, h, c_, d, dr in sorted(H):
                if dr: col(x0, x - h, z0); col(x - h, x + h, d); c_ > z0 + .3 and P.hit([(x - h, 0, z0), (x + h, 0, z0), (x + h, thick, z0), (x - h, thick, z0)], [(x - h, 0, c_), (x + h, 0, c_), (x + h, thick, c_), (x - h, thick, c_)]); x0 = x + h
            col(x0, L / 2, z0)
def platform(x0, x1, y0, y1, z, k, hole=None, m='Planks', thick=.2, joists='WoodDark', along='y', hits=True):
    """A floor between these lines with its top at z. hole: (x0, x1, y0, y1)."""
    P.levels[str(k)] = z; R = [(x0, x1, y0, y1)] if not hole else [q for q in ((x0, x1, y0, hole[2]), (x0, x1, hole[3], y1), (x0, hole[0], hole[2], hole[3]), (hole[1], x1, hole[2], hole[3])) if q[1] - q[0] > .02 and q[3] - q[2] > .02]
    with layer(k):
        for a, b, c, d in R: box((b - a, d - c, thick), ((a + b) / 2, (c + d) / 2, z - thick), m=m, along=along, floor=True, shift=(-(a + b) / 2 * 0, 0))
        if joists:
            for y in np.arange(y0 + .3, y1 - .1, .75):
                S = [(x0, x1)] if not hole or not hole[2] - .08 < y < hole[3] + .08 else [q for q in ((x0, hole[0]), (hole[1], x1)) if q[1] - q[0] > .2]; [beam((p, y, z - thick - .07), (q, y, z - thick - .07), .12, joists, .14) for p, q in S]
    if hits: [P.hit([(a, c, z - thick), (b, c, z - thick), (b, d, z - thick), (a, d, z - thick)], [(a, c, z), (b, c, z), (b, d, z), (a, d, z)]) for a, b, c, d in R]
def flight(a, b, w, k, m='WoodOak', side='WoodDark', rail=0, solid_steps=False, hits=True):
    """A straight stair from a up to b (the middle of its foot and of its head), w wide. rail: -1 left, 1 right as one climbs, 2 both."""
    a, b = Vector(a), Vector(b); run_ = Vector((b.x - a.x, b.y - a.y, 0)); l = run_.length; t = math.degrees(math.atan2(run_.y, run_.x)) - 90; h = b.z - a.z; n = max(2, round(h / .195)); d = l / n
    with at(a, t):
        with layer(k):
            for i in range(n):
                z = (i + 1) * h / n
                if solid_steps: box((w, d + .02, z if i < 3 else h / n + .3), (0, (i + .5) * d, 0 if i < 3 else z - h / n - .3), m=m, floor=i > 2, wear=.008)
                else: box((w - .08, d + .05, .05), (0, (i + .5) * d - .02, z - .05), m=m, along='x', floor=True)
            if not solid_steps: [beam((s * (w / 2 - .03), .0, .0), (s * (w / 2 - .03), l, h - .08), .06, side, .24) for s in (-1, 1)]
            for s in ((-1, 1) if rail == 2 else (rail,) if rail else ()): x = s * (w / 2 - .03); q = [(x, l * f, h * f) for f in np.linspace(.04, .97, max(2, round(l / 1.1)))]; [beam(p, (p[0], p[1], p[2] + 1.0), .07, side) for p in q]; beam((q[0][0], q[0][1], q[0][2] + .97), (q[-1][0], q[-1][1], q[-1][2] + .97), .07, side); beam((q[0][0], q[0][1], q[0][2] + .55), (q[-1][0], q[-1][1], q[-1][2] + .55), .045, side)
        if hits:
            g = w / 2; P.hit([(-g, 0, -.24), (g, 0, -.24), (g, l, h - .3), (-g, l, h - .3)], [(-g, 0, .03), (g, 0, .03), (g, l, h), (-g, l, h)])
            for s in ((-1, 1) if rail == 2 else (rail,) if rail else ()): x = s * (g + .02); P.hit([(x - .03, .3, .1), (x + .03, .3, .1), (x + .03, l, h - .1), (x - .03, l, h - .1)], [(x - .03, .3, 1.1), (x + .03, .3, 1.1), (x + .03, l, h + 1), (x - .03, l, h + 1)])

# ---------------------------------------------------------------- doors and windows. Local: -y looks out, 0 is the outer face of the wall, t its thickness
def pane(w, h, t, k, wood='WoodDark', m='Works_Pane', sill='StoneRough', shut=False, deep=.55, bars=1):
    """Glass and frame in an opening, seen from both sides."""
    if P.far: box((w, .05, h), (0, 0, 0), m='Coal' if 'Glow' not in m else m); return
    y = t * deep; q = [(-w / 2, y, 0), (w / 2, y, 0), (w / 2, y, h), (-w / 2, y, h)]; u = [(p[0], p[2]) for p in q]
    with layer('out'):
        face(m, q, u); [box((.06, .08, h), (s * (w / 2 - .03), y - .02, 0), m=wood) for s in (-1, 1)]; [box((w, .08, .06), (0, y - .02, z), m=wood, floor=True) for z in (0, h - .06)]; bars and [box((.035, .05, h), (0, y - .01, 0), m=wood), box((w, .05, .035), (0, y - .01, h * .52), m=wood, floor=True)]; sill and box((w + .24, .2, .1), (0, .02, -.1), m=sill, floor=True)
        if shut: [box((w * .52, .035, h + .04), (s * (w * .78 + .06), -.05, -.02), (0, 0, s * rnd(-4, 14)), 'WoodPainted@trim') for s in (-1, 1)]
    with layer(k): face('Works_PaneDay', [(p[0], p[1] + .03, p[2]) for p in q][::-1], u[::-1]); [box((.06, .06, h), (s * (w / 2 - .03), y + .05, 0), m=wood) for s in (-1, 1)]; bars and [box((.035, .04, h), (0, y + .05, 0), m=wood), box((w, .04, .035), (0, y + .05, h * .52), m=wood, floor=True)]; box((w + .16, .16, .05), (0, t + .0, -.05), m=wood, floor=True)
def round_windows(Ro, Ri, W, m='Works_Pane', lean=None, **o):
    """W: (angle, width, from, to, floor)"""
    for a, w, z, zz, k in W:
        zm = (z + zz) / 2; p = pol(Ro(zm), a, z)
        with at((p[0] + (lean(zm) if lean else 0), p[1], p[2]), a + 90): pane(w, zz - z, Ro(zm) - Ri(zm), k, m=m, **o)
def leaf(name, w, h, at_, turn=0., hinge=-1, m='WoodOak', iron='Iron', ajar=0.):
    """A door leaf as a node of its own, with its origin at the hinge; it opens to the inside (+y). at_: the middle of the sill, in the plane of the leaf."""
    if P.kind != 'out': return None
    with at(at_, turn):
        if P.far: box((w, .08, h), m=m); return None
        old = P.d; P.d = {}; n = max(4, round(w / .2)); [box((w / n - .008, .06, h - .02), (-w / 2 + w * (i + .5) / n, 0, .01), m=m, floor=True) for i in range(n)]
        for z in (.18, .5, .82): box((w * .86, .03, .07), (hinge * w * .06, -.04, h * z), m=iron, floor=True); box((w * .9, .05, .12), (0, .05, h * z - .03), m=m, floor=True)
        for s in (-1, 1): box((.05, .05, .16), (-hinge * (w / 2 - .12), s * .055, h * .46), m=iron, floor=True)
        o = join(P.objects(), name); p = where((hinge * w / 2, 0, 0)); P.d = old
    return pivot(o, p)
def frame(w, h, t, m='StoneRough', out_=.06, ring=.24, depth=None, hits=False):
    """Stones around a door on the outer face."""
    if P.far: return
    d = depth or .3
    with layer('out'):
        n = max(2, round(h / .45)); [box((ring + (.08 if (i + s) % 2 else 0), d, h / n - .012), (s * (w / 2 + ring / 2 + (.04 if (i + s) % 2 else 0)), d / 2 - out_, i * h / n), m=m, floor=i > 0, wear=.008) for s in (-1, 1) for i in range(n)]; box((w + ring * 2.6, d + .06, .3), (0, d / 2 - out_ - .02, h), m=m, floor=True, wear=.01)
def facing(a): return a - 90 # the turn of furniture that stands at this angle and looks to the middle
SIZE = {'Barrel': (.35, .35, 1.05), 'Crate': (.54, .46, .9), 'Sacks': (.66, .38, .73), 'Cupboard': (.66, .31, 2.), 'Shelf': (.7, .19, 2.), 'Chest': (.5, .3, .73), 'Washstand': (.35, .23, 1.), 'Bench': (1.01, .25, 1.), 'Stove': (.67, .52, 1.6), 'Desk': (.82, .39, 1.4), 'Broom': (.21, .04, 1.4), 'Table': (.96, .53, .8), 'Brazier': (.39, .37, .9), 'Basket': (.35, .3, .5)} # half width, depth behind its middle, height, of the largest version
def by_wall(kind, a, z, Ri, c=(0, 0), z_=None):
    """Furniture with its back to a round wall."""
    w, b, h = SIZE[kind]; R = (Ri(z + h) if callable(Ri) else Ri) * math.cos(math.radians(11.25)) - .02; p = pol(math.sqrt(R * R - w * w) - b, a, z); return (f'put_{kind}', (p[0] + c[0], p[1] + c[1], p[2]), facing(a))
def along_wall(kind, a, z, R, half, length, c=(0, 0)):
    """A bed with its long side to a round wall."""
    p = pol(math.sqrt((R * math.cos(math.radians(11.25)) - .02) ** 2 - length ** 2) - half, a, z); return (f'put_{kind}', (p[0] + c[0], p[1] + c[1], p[2]), a)

# ---------------------------------------------------------------- gears
def gear(r, thick, teeth, m='WoodOak', tm='WoodPale', to=(0, 0, 0), axis='z', cogs='rim', spokes=4, hub=.14):
    """A wheel of wood. cogs: 'rim' stand out, 'side' stand on the face towards +axis."""
    with at(to) if axis == 'z' else at(to, 0, 1, (90, 0)):
        turned([(r - .16, -thick / 2), (r, -thick / 2), (r, thick / 2), (r - .16, thick / 2), (r - .16, -thick / 2)], 28, m=m, soft=False); turned([(0, -thick * .7), (hub, -thick * .7), (hub, thick * .7), (0, thick * .7)], 10, m='WoodDark')
        for i in range(spokes // 2): a = math.pi * i / (spokes // 2); beam((-(r - .1) * math.cos(a), -(r - .1) * math.sin(a), 0), ((r - .1) * math.cos(a), (r - .1) * math.sin(a), 0), .13, m, thick * .7)
        for i in range(teeth):
            a = i / teeth * math.tau; c, s = math.cos(a), math.sin(a)
            if cogs == 'rim': beam((c * (r - .02), s * (r - .02), 0), (c * (r + .09), s * (r + .09), 0), .055, tm, .055)
            else: beam((c * (r - .08), s * (r - .08), thick / 2 - .02), (c * (r - .08), s * (r - .08), thick / 2 + .1), .055, tm, .055)
def node(name, at_, f, inside=True):
    """What f builds becomes a node of its own that turns around at_."""
    if P.kind != ('inside' if inside else 'out'): return None
    old, l = P.d, P.layer; P.d = {}; P.layer = 0 if inside else 'out'; f(); o = join(P.objects(), name); P.d = old; P.layer = l; return pivot(o, at_)
def doorstep(w, y0, y1, y_in, h, x=0., n=2, m='StoneRough'):
    """Steps that climb to a door in front; solid on to y_in, below the floor inside."""
    steps(w, y1 - y0, h, n, (x, y0, 0), m); a, b = x - w / 2, x + w / 2
    P.hit([(a, y0, -.3), (b, y0, -.3), (b, y1, -.3), (a, y1, -.3)], [(a, y0, .02), (b, y0, .02), (b, y1, h), (a, y1, h)]); P.hit([(a + .3, y1, -.3), (b - .3, y1, -.3), (b - .3, y_in, -.3), (a + .3, y_in, -.3)], [(a + .3, y1, h), (b - .3, y1, h), (b - .3, y_in, h), (a + .3, y_in, h)])
