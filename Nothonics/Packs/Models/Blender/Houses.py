"""Building pieces for what is seen from the road: walls, towers, roofs, houses, stakes. All go onto one pile, which costs few triangles.
far(): the same things with much less on them."""
import sys, os, json, struct; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from RockTools import *

class Pile:
    """kind: which file is being made: out (seen from outside), inside, solid. layer: what the pieces belong to: 'out' or the number of a floor."""
    def __init__(s): s.d = {}; s.stack = [Matrix.Identity(4)]; s.far = False; s.detail = 1; s.kind = s.layer = 'out'; s.hits = []; s.auto = False; s.levels = {}
    def takes(s): return s.kind != 'solid' and (s.kind == 'out') == (s.layer == 'out')
    def add(s, m, V, F, U, soft=False):
        if not s.takes(): return
        q = s.d.setdefault((m, soft, s.layer), ([], [], [])); b = len(q[0]); T = s.stack[-1]; q[0].extend(T @ Vector(v) for v in V); q[1].extend([b + i for i in f] for f in F); q[2].extend(U)
    def objects(s, prefix=''):
        out_ = []
        for (m, soft, l), (V, F, U) in s.d.items(): o = new(prefix + m, V, F, m, U); o['layer'] = str(l); soften(o, 42) if soft else None; out_.append(o)
        s.d = {}; return out_
    def hit(s, low, high):
        """A closed piece that people bump into or stand on: the same number of points below and above, against the clock."""
        if s.kind != 'solid': return
        T = s.stack[-1]; n = len(low); V = [T @ Vector(v) for v in (*low, *high)]; s.hits.append((V, [tuple(range(n))[::-1], tuple(range(n, 2 * n))] + [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]))
    def feels(s): return s.kind == 'solid' and s.auto
P = Pile()
class layer:
    """with layer(1): what is built inside belongs to the floor 1."""
    def __init__(s, l): s.l = l
    def __enter__(s): s.old = P.layer; P.layer = s.l
    def __exit__(s, *a): P.layer = s.old
class touch:
    """with touch(): boxes, beams, columns and walls of cells are solid as well. touch(False): they are not."""
    def __init__(s, on=True): s.on = on
    def __enter__(s): s.old = P.auto; P.auto = s.on
    def __exit__(s, *a): P.auto = s.old
class at:
    """with at((x, y, z), turn around z, scale): what is built inside stands there."""
    def __init__(s, p, turn=0., scale=1., tilt=(0, 0)): s.m = Matrix.Translation(p) @ Euler((math.radians(tilt[0]), math.radians(tilt[1]), math.radians(turn))).to_matrix().to_4x4() @ Matrix.Scale(scale, 4)
    def __enter__(s): P.stack.append(P.stack[-1] @ s.m)
    def __exit__(s, *a): P.stack.pop()
def where(p): return tuple(P.stack[-1] @ Vector(p))
def D(near, far): return far if P.far else near

def solid_(m, V, F, along=None, shift=None, soft=False, turn=(0, 0, 0), to=(0, 0, 0)):
    """Adds a shape with flat texture coordinates, taken before it is turned."""
    s = shift or (rnd(0, 5), rnd(0, 5)); U = []; V = [Vector(v) for v in V]; a = 'xyz'.index(along) if along else 2; seen = set(); F = list(F)
    for i, f in enumerate(F): # the other side of a sheet needs points of its own, a little apart
        if frozenset(f) in seen: w = (V[f[1]] - V[f[0]]).cross(V[f[2]] - V[f[0]]).normalized() * .006; F[i] = tuple(range(len(V), len(V) + len(f))); V += [V[q] + w for q in f]
        seen.add(frozenset(f))
    for f in F:
        n = (V[f[1]] - V[f[0]]).cross(V[f[2]] - V[f[0]]); n = n if n.length > 1e-9 else (V[f[2]] - V[f[0]]).cross(V[f[-1]] - V[f[0]]); k = max(range(3), key=lambda q: abs(n[q])); r = [q for q in range(3) if q != k]
        v = a if a in r else r[1]; u = [q for q in r if q != v][0]; U += [(V[i][u] + s[0], V[i][v] + s[1]) for i in f]
    R = Euler([math.radians(q) for q in turn]).to_matrix(); P.add(m, [R @ v + Vector(to) for v in V], F, U, soft)
def box(size, to=(0, 0, 0), turn=(0, 0, 0), m='StoneBlocks', along=None, top=1., floor=False, wear=0., shift=None):
    """to: the middle of its foot. top: how much of its width is left above."""
    x, y, z = size[0] / 2, size[1] / 2, size[2]; t = top if isinstance(top, tuple) else (top, top); V = [(i * x * (t[0] if k else 1) + rnd(-wear, wear), j * y * (t[1] if k else 1) + rnd(-wear, wear), k * z + rnd(-wear, wear) * k) for k in (0, 1) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    solid_(m, V, [(4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)] + ([(3, 2, 1, 0)] if floor else []), along, shift, False, turn, to)
    if P.feels() and size[0] * size[1] * size[2] > .012: R = Euler([math.radians(q) for q in turn]).to_matrix(); W = [R @ Vector(v) + Vector(to) for v in V]; P.hit(W[:4], W[4:])
def beam(a, b, w=.14, m='WoodDark', d=None):
    """A square timber from one point to another."""
    a, b = Vector(a), Vector(b); l = (b - a).length; R = (b - a).to_track_quat('Z', 'Y').to_matrix(); x, y = w / 2, (d or w) / 2; V = [(i * x, j * y, k * l) for k in (0, 1) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; s = (rnd(0, 5), rnd(0, 5)); F = [(4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7), (3, 2, 1, 0)]; U = []
    for q, f in enumerate(F): U += [((V[i][0] if q in (1, 3, 0, 5) else V[i][1]) + s[0], (V[i][2] if 0 < q < 5 else V[i][1]) + s[1]) for i in f]
    P.add(m, [R @ Vector(v) + a for v in V], F, U)
    if P.feels() and w * (d or w) > .008: W = [R @ Vector(v) + a for v in V]; P.hit(W[:4], W[4:])
def rod(a, b, r, m='WoodOld', sides=6, r2=None, tip=0.):
    """A round pole; tip: how much of its end is a point."""
    a, b = Vector(a), Vector(b); l = (b - a).length; R = (b - a).to_track_quat('Z', 'Y').to_matrix(); r2 = r if r2 is None else r2; V = []; F = []; U = []; s = rnd(0, 5); Z = [(0, r), (l - tip, r2)]
    for z, q in Z: V += [R @ Vector((q * math.cos(j / sides * math.tau), q * math.sin(j / sides * math.tau), z)) + a for j in range(sides)]
    for j in range(sides): k = (j + 1) % sides; F.append((j, k, sides + k, sides + j)); e = math.tau * r / sides; U += [(j * e, s), (j * e + e, s), (j * e + e, s + l), (j * e, s + l)]
    if tip: V.append(b); F += [(sides + j, sides + (j + 1) % sides, 2 * sides) for j in range(sides)]; U += [(q, s) for _ in range(sides) for q in (0, .1, .05)]
    else: F.append(tuple(range(sides, 2 * sides))); U += [(math.cos(j / sides * math.tau) * r2, math.sin(j / sides * math.tau) * r2) for j in range(sides)]
    P.add(m, V, F, U, sides > 4)
    if P.feels() and r > .075: W = [[R @ Vector((q * .9 * i, q * .9 * j, k)) + a for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for k, q in ((0, r), (l, r2))]; P.hit(*W)
def turned(profile, sides=16, to=(0, 0, 0), m='StoneBlocks', a0=0., span=math.tau, soft=None, wob=0.):
    """Points (radius, height) turned around z."""
    full = span > 6.28; n = sides if full else sides + 1; V = []; F = []; U = []; run = 0; runs = []; ph = rnd(0, 9); big = max(r for r, _ in profile)
    for i, (r, z) in enumerate(profile):
        run += math.hypot(r - profile[i - 1][0], z - profile[i - 1][1]) if i else 0; runs.append(run)
        for j in range(n): a = a0 + j / sides * span; q = max(r, .001) * (1 + wob * math.sin(a * 2 + ph + z)); V.append((to[0] + q * math.cos(a), to[1] + q * math.sin(a), to[2] + z))
    for i in range(len(profile) - 1):
        for j in range(sides):
            k = (j + 1) % n; e = big * span / sides; f = [(i * n + j, j, i), (i * n + k, j + 1, i), ((i + 1) * n + k, j + 1, i + 1), ((i + 1) * n + j, j, i + 1)]
            if profile[i][0] < .002: f = [f[0], f[2], f[3]]
            elif profile[i + 1][0] < .002: f = f[:3]
            F.append([q[0] for q in f]); U += [(q[1] * e, runs[q[2]]) for q in f]
    P.add(m, V, F, U, sides > 8 if soft is None else soft)
    if P.feels() and full and big > .16 and max(z for _, z in profile) - min(z for _, z in profile) > .12:
        k = 8 if big > .5 else 4; q = big / math.cos(math.pi / k) * .95; ring_ = lambda z: [(to[0] + q * math.cos((j + .5) / k * math.tau), to[1] + q * math.sin((j + .5) / k * math.tau), to[2] + z) for j in range(k)]; P.hit(ring_(min(z for _, z in profile)), ring_(max(z for r, z in profile if r > .3 * big)))
def slab_roof(w, d, h, to=(0, 0, 0), m='RoofTile', over=.25, gable=.18, thick=.09, sag=.05, flare=.12, nx=None, cap=None, ends=1.):
    """Two slopes with the ridge along x. ends below 1: the ridge is shorter than the eaves (a hipped roof)."""
    nx = nx or D(5, 1); ny = D(3, 1); W, H = w / 2 + gable, d / 2 + over; drop = h * over / (d / 2); V = []; F = []; U = []; s = rnd(0, 3)
    for side in (-1, 1):
        L = math.hypot(H, h + drop); b = len(V)
        for t_ in (0, 1):
            for i in range(nx + 1):
                for j in range(ny + 1):
                    u, v = i / nx * 2 - 1, j / ny; k = 1 - (1 - ends) * v; z = -drop + (h + drop) * v - sag * w / 4 * (1 - u * u) * (.4 + .6 * v) - flare * h * v * (1 - v) * (not P.far) + (rnd(-.015, .015) if nx > 1 else 0); V.append((to[0] + u * W * k, to[1] + side * H * (1 - v), to[2] + z + t_ * thick))
        I = lambda t_, i, j: b + t_ * (nx + 1) * (ny + 1) + i * (ny + 1) + j
        for i in range(nx):
            for j in range(ny):
                f = [I(1, i, j), I(1, i + 1, j), I(1, i + 1, j + 1), I(1, i, j + 1)]; u = [(q, r) for q, r in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]; g = [I(0, i, j), I(0, i, j + 1), I(0, i + 1, j + 1), I(0, i + 1, j)]; gu = [u[0], u[3], u[2], u[1]]
                if side > 0: f.reverse(); u.reverse(); g.reverse(); gu.reverse()
                F += [f, g]; U += [(q / nx * 2 * W + s, r / ny * L) for q, r in u + gu]
        for i in range(nx): f = [I(0, i, 0), I(0, i + 1, 0), I(1, i + 1, 0), I(1, i, 0)]; F.append(f if side < 0 else f[::-1]); U += [(0, 0), (.5, 0), (.5, .06), (0, .06)]
        for j in range(ny):
            for i, o_ in ((0, 1), (nx, -1)): f = [I(0, i, j), I(1, i, j), I(1, i, j + 1), I(0, i, j + 1)]; F.append(f if side * o_ < 0 else f[::-1]); U += [(0, 0), (.06, 0), (.06, .5), (0, .5)]
    P.add(m, V, F, U)
    if cap and not P.far:
        k = nx * 2
        for i in range(k): u, v = i / k * 2 - 1, (i + 1) / k * 2 - 1; f = lambda q: (to[0] + q * W * ends, to[1], to[2] + h - sag * w / 4 * (1 - q * q) + thick * .85); beam(f(u), f(v), .15, cap, .1)
def gables(w, d, h, z, m, to=(0, 0)):
    for s in (-1, 1): x = s * w / 2; V = [(x, -d / 2, z), (x, d / 2, z), (x, 0, z + h)]; solid_(m, V, [(0, 1, 2) if s > 0 else (1, 0, 2)], to=(to[0], to[1], 0), shift=(0, 0))
def window(x, y, z, w=.42, h=.55, side='front', shut=True, wood='WoodDark', lit=False):
    """On a wall that looks to -y at depth y; side: 'front', 'back', 'left', 'right'."""
    turn = {'front': 0, 'back': 180, 'left': -90, 'right': 90}[side]
    with at((x, y, z), turn):
        # Dark glass, and in every third one the warm pane of the houses, which shines at night (ModelLibrary::shine)
        box((w, .04, h), (0, 0, 0), m='Glow@light' if lit else 'Works_Pane' if int(abs(x * 7.3 + y * 3.1 + z * 11.7)) % 3 == 0 else 'Glass@dark')
        if P.far: return
        if P.detail < 2: box((w + .16, .12, .07), (0, -.03, -.07), m=wood); box((w + .16, .1, .08), (0, -.02, h), m=wood); box((.04, .05, h), (0, -.02, 0), m=wood); return
        for s in (-1, 1): box((.06, .09, h + .1), (s * (w / 2 + .02), -.02, -.05), m=wood)
        box((w + .2, .14, .06), (0, -.03, -.08), m=wood); box((w + .16, .1, .07), (0, -.02, h), m=wood)
        if P.detail: box((.03, .05, h), (0, -.02, 0), m=wood); box((w, .05, .03), (0, -.02, h * .5), m=wood)
        if shut and P.detail > 1:
            for s in (-1, 1): box((w * .52, .03, h + .04), (s * (w * .78 + .05), -.05, -.02), (0, 0, s * rnd(-4, 14)), 'WoodPainted@trim')
def door(x, y, z, w=.7, h=1.35, side='front', wood='WoodOld', frame='WoodDark'):
    with at((x, y, z), {'front': 0, 'back': 180, 'left': -90, 'right': 90}[side]):
        box((w, .06, h), m=wood)
        if P.far: return
        for s in (-1, 1): box((.1, .14, h + .06), (s * (w / 2 + .04), -.02, 0), m=frame)
        box((w + .3, .16, .12), (0, -.03, h), m=frame)
        if P.detail > 1: [box((w * .9, .03, .05), (0, -.04, q * h), m='Iron') for q in (.2, .75)]; box((w + .3, .4, .1), (0, -.2, 0), m='StoneRough', wear=.02)
def house(p, w, d, h, turn=0., pitch=1., walls='Plaster', frame='WoodDark', roof='RoofTile', over=.28, base=.35, chimney=1, floors=1, upper=None, windows=True, lean_=False, cap=None, doors=True, stone_='StoneRubble', sag=.06, jut=.0):
    """Front to -y, ridge along x. frame: None for walls without timber. jut: how far the upper floor stands out. Gives the top of its chimney."""
    rh = d / 2 * pitch; smoke = None
    with at(p, turn):
        W, E = w + 2 * jut, d + 2 * jut; up = h / floors
        if jut: box((w, d, up), m=walls); box((W, E, h - up), (0, 0, up), m=upper or walls, floor=True)
        else: box((w, d, h), m=walls)
        rh = E / 2 * pitch; gables(W, E, rh, h, upper or walls); slab_roof(W, E, rh, (0, 0, h - .02), roof, over, .22, .1 if 'Thatch' not in roof else .2, sag, cap=cap)
        if base and not P.far: box((w + .1, d + .1, base), m=stone_, wear=.015)
        if frame and not P.far:
            t = .13; e = .03
            for f in range(floors):
                z0, z1 = f * up + (base if f == 0 else 0), (f + 1) * up; X, Y = (W, E) if f and jut else (w, d); cn = max(1, round(X / (1.1 if P.detail > 1 else 1.5))); xs = [-X / 2 + t / 2 - e + (X - t + 2 * e) * i / cn for i in range(cn + 1)]
                for s in (-1, 1):
                    y = s * (Y / 2 + e - t / 2); beam((-X / 2 - e, y, z0 + t / 2), (X / 2 + e, y, z0 + t / 2), t, frame); beam((-X / 2 - e, y, z1 - t / 2), (X / 2 + e, y, z1 - t / 2), t, frame)
                    for i, x in enumerate(xs):
                        beam((x, y, z0), (x, y, z1), t, frame)
                        if P.detail > 1:
                            if i in (0, len(xs) - 2): q = xs[i + 1]; a = (x, y, z0 + .1) if i else (q, y, z0 + .1); b = (q, y, z1 - .1) if i else (x, y, z1 - .1); beam(a, b, t * .8, frame, t * .9)
                    x = s * (X / 2 + e - t / 2); [beam((x, -Y / 2, z), (x, Y / 2, z), t, frame) for z in (z0 + t / 2, z1 - t / 2)]; beam((x, 0, z0), (x, 0, z1), t, frame)
                    if P.detail > 1: beam((x, -Y / 2 + .1, z0 + .1), (x, -.1, z1 - .1), t * .8, frame); beam((x, Y / 2 - .1, z0 + .1), (x, .1, z1 - .1), t * .8, frame)
            for s in (-1, 1):
                x = s * (W / 2 + e - t / 2); beam((x, 0, h), (x, 0, h + rh - .05), t, frame); beam((x, -E / 4, h), (x, 0, h + rh * .5), t * .8, frame); beam((x, E / 4, h), (x, 0, h + rh * .5), t * .8, frame); [beam((s * (W / 2 + .2), q * (E / 2 + over * .8), h - rh * over / (E / 2) * .8 + .0), (s * (W / 2 + .2), 0, h + rh + .02), .1, frame, .16) for q in (-1, 1)]
        dx = rnd(-.15, .15) * w; k = 0
        if doors: door(dx, -d / 2 - .02, .05, .68 if w > 2 else .55, min(1.4, up * .72))
        if windows:
            for f in range(floors):
                Y = (E if f and jut else d) / 2; n = max(1, round(w / 1.5))
                for i in range(n):
                    x = (i + .5) / n * w - w / 2; z = f * up + up * .42
                    if abs(x - dx) > .75 or f or not doors: window(x, -Y - .02, z, side='front')
                    if (i + f) % 2 == 0: window(-x, Y + .02, z, side='back')
                X = (W if f and jut else w) / 2
                if d > 1.6: window(-X - .02, d * .2, f * up + up * .42, side='left'); window(X + .02, -d * .2, f * up + up * .42, side='right')
            if rh > 1.1: window(-W / 2 - .02, 0, h + .16, .34, .4, 'left', False); window(W / 2 + .02, 0, h + .16, .34, .4, 'right', False)
        if chimney:
            x = w * .3 * chimney; top = h + rh + .45; y = d * .14; box((.5, .46, top - h + .2), (x, y, h - .2), m=stone_, top=.86, wear=0 if P.far else .02)
            if not P.far: box((.56, .52, .1), (x, y, top - .08), m='StoneRough', wear=.015); box((.26, .24, .12), (x, y, top + .02), m='Terracotta', top=.8)
            smoke = where((x, y, top + .2))
    return smoke
def merlons(a, b, z, thick, m, step=None, size=(.42, .5), out_=0.):
    """Battlements between two points."""
    a, b = Vector((*a, 0)), Vector((*b, 0)); l = (b - a).length; n = max(1, round(l / (step or D(.78, 1.3)))); w = math.degrees(math.atan2((b - a).y, (b - a).x))
    for i in range(n): q = a.lerp(b, (i + .5) / n); box((l / n * .56, thick, size[1] * (1 if P.far else rnd(.92, 1.06))), (q.x, q.y, z), (0, 0, w), m, top=(.96, .9))
def curtain(a, b, h, m='StoneBlocks', thick=.7, teeth=True, foot=True, string='StoneRough'):
    """A town wall from a to b; its outer side is to the right as one walks."""
    va, vb = Vector(a), Vector(b); l = (vb - va).length; w = math.degrees(math.atan2(vb.y - va.y, vb.x - va.x)); c = (va + vb) / 2
    with at((c.x, c.y, 0), w):
        box((l, thick, h), m=m)
        if not P.far:
            if foot: box((l, thick + .3, .5), m=m, top=(1, .8))
            if string: box((l, thick + .16, .12), (0, 0, h - .1), m=string)
        if teeth: merlons((-l / 2, -thick / 2 + .12), (l / 2, -thick / 2 + .12), h, .26, m)
def tower(p, r, h, m='StoneBlocks', roof='cone', rm='RoofSlate', rh=None, sides=None, teeth=True, slits=3, square=False, flare_=1.22, flag_=False, trim='StoneRough', facing=-90):
    """A round or square tower; the head stands out a little."""
    n = 4 if square else sides or D(16, 7); a0 = math.pi / 4 if square else math.pi / n; k = math.sqrt(2) if square else 1; R = r * k; rh = rh or r * 2.6; s = not square
    with at(p):
        hd = min(.9, h * .2)
        if P.far: turned([(R * 1.05, 0), (R * .97, h - hd), (R * flare_, h - hd * .8), (R * flare_, h), (0, h)], n, m=m, a0=a0, soft=False)
        else:
            turned([(R * 1.18, 0), (R * 1.04, h * .12), (R * .97, h - hd), (R * flare_, h - hd * .7), (R * flare_, h), (R * flare_ - .22, h), (R * flare_ - .22, h - .2), (0, h - .2)], n, m=m, a0=a0, soft=s)
            for z in ((h * .55, h - hd * .66) if h > 3 else ()): q = np.interp(z, [h * .12, h - hd, h - hd * .7], [R * 1.04, R * .97, R * flare_]); turned([(q, z - .07), (q + .08 * k, z - .05), (q + .08 * k, z + .05), (q, z + .07)], n, m=trim, a0=a0, soft=False)
        if teeth and roof in ('flat', None) or (teeth and roof == 'inner'):
            if square: q = r * flare_ - .1; [merlons(a, b, h, .22, m, .6) for a, b in (((-q, -q), (q, -q)), ((q, -q), (q, q)), ((q, q), (-q, q)), ((-q, q), (-q, -q)))]
            else:
                c = D(max(7, round(r * 7)), 6)
                for i in range(c): a = i / c * math.tau; q = R * flare_ - .11; box((q * math.tau / c * .55, .22, .45), (q * math.cos(a), q * math.sin(a), h), (0, 0, math.degrees(a) + 90), m, top=(.95, .9))
        if roof in ('cone', 'inner'):
            e = R * (flare_ + (.16 if roof == 'cone' else -.25)); z = h - (.12 if roof == 'cone' else .1); turned([(e * .9, z - .02), (e, z), (e * .5, z + rh * .44), (0, z + rh)], n if not P.far else 6 if not square else 4, m=rm, a0=a0, soft=s); rod((0, 0, z + rh - .1), (0, 0, z + rh + .45), .03, 'Iron', D(5, 3), tip=.1)
            if flag_: banner((0, 0, z + rh + .1), 1.)
        elif roof == 'dome':
            e = R * flare_ * .92; turned([(e * 1.04, h - .05), (e * 1.06, h + .1), (e * 1.0, h + .3)] + [(e * 1.08 * math.cos(t) ** .8, h + .3 + rh * .5 * math.sin(t)) for t in (.3, .6, .9, 1.15, 1.35)] + [(.05, h + .34 + rh * .5), (.04, h + rh * .62), (.12, h + rh * .66), (.1, h + rh * .7), (0, h + rh * .86)] if not P.far else [(e, h), (e * 1.05, h + .3 + rh * .12), (e * .7, h + .3 + rh * .38), (0, h + rh * .7)], n, m=rm, a0=a0, soft=s)
        elif flag_: rod((0, 0, h - .2), (0, 0, h + 1.9), .035, 'WoodDark', D(5, 3)); banner((0, 0, h + 1.2), 1.1)
        for i in range(slits):
            z = h * (.24 + .24 * i) + .1
            if z < h - .8:
                a = math.radians(facing + (0, 34, -30, 0)[i % 4]) if s else math.radians(facing); q = R * (1.01 if s else 1 / k) - .02; q = q * (1.02 - .06 * z / h); box((.12, .1, .5), (q * math.cos(a), q * math.sin(a), z), (0, 0, math.degrees(a) + 90), 'Coal')
                if not P.far: box((.3, .12, .09), (q * math.cos(a) * 1.01, q * math.sin(a) * 1.01, z + .5), (0, 0, math.degrees(a) + 90), trim)
def banner(p, l=1., m='Cloth@main', h=.55):
    """Cloth in the wind on a pole at p, both sides."""
    n = D(6, 1); V = []; F = []; U = []; a = rnd(-.5, .5)
    for s in (0, 1):
        for i in range(n + 1):
            t = i / n; y = .12 * math.sin(t * 5 + a) * t; w = h * (1 - .45 * t); V += [(p[0] + l * t, p[1] + y, p[2] + h - w + .03 * math.sin(t * 4)), (p[0] + l * t, p[1] + y, p[2] + h)]
        b = s * 2 * (n + 1)
        for i in range(n): f = [b + 2 * i, b + 2 * i + 2, b + 2 * i + 3, b + 2 * i + 1]; F.append(f if s else f[::-1]); U += [(i / n, 0)] * 4 if 0 else [(V[j][0] - p[0], V[j][2] - p[2]) for j in F[-1]]
    P.add(m, V, F, U, False)
def arch(w, h, depth, to=(0, 0, 0), m='StoneRough', ring=.32, n=None, back='Coal', blocks=True):
    """The frame of a gate: jambs and a round top, w wide and h high inside; back: what one sees in it."""
    n = n or D(9, 4); r = w / 2; z0 = h - r; I = [(-r, 0)] + [(-r * math.cos(math.pi * i / n), z0 + r * math.sin(math.pi * i / n)) for i in range(n + 1)] + [(r, 0)]; O = [(-r - ring, 0)] + [(-(r + ring) * math.cos(math.pi * i / n), z0 + (r + ring) * math.sin(math.pi * i / n)) for i in range(n + 1)] + [(r + ring, 0)]; V = []; F = []; k = len(I)
    for y in (-depth / 2, depth / 2): V += [(x, y, z) for x, z in I] + [(x, y, z) for x, z in O]
    for i in range(k - 1): F += [(i, i + 1, k + i + 1, k + i)[::-1], (2 * k + i, 2 * k + i + 1, 3 * k + i + 1, 3 * k + i), (k + i, k + i + 1, 3 * k + i + 1, 3 * k + i)[::-1], (i, i + 1, 2 * k + i + 1, 2 * k + i)]
    solid_(m, V, F, to=to)
    if P.feels():
        W = lambda q, y: (q[0] + to[0], y + to[1], q[1] + to[2]); d_ = depth / 2; j_ = lambda s: [(x + to[0], y + to[1]) for x, y in ((s * r, -d_), (s * (r + ring), -d_), (s * (r + ring), d_), (s * r, d_))][::s]
        for s in (-1, 1): P.hit([(*q, to[2]) for q in j_(s)], [(*q, to[2] + z0) for q in j_(s)])
        for i in range(1, k - 2): P.hit([W(I[i], -d_), W(I[i + 1], -d_), W(I[i + 1], d_), W(I[i], d_)], [W(O[i], -d_), W(O[i + 1], -d_), W(O[i + 1], d_), W(O[i], d_)])
    if blocks and not P.far:
        for i in range(n): a = math.pi * (i + .5) / n; q = r + ring * .5; box((ring * 1.18, depth + .06, math.pi * q / n * .86), (to[0] - math.cos(a) * q, to[1], to[2] + z0 + math.sin(a) * q), (0, 0, 0), m) if 0 else beam((to[0] - math.cos(a) * r * .985, to[1], to[2] + z0 + math.sin(a) * r * .985), (to[0] - math.cos(a) * (r + ring * 1.12), to[1], to[2] + z0 + math.sin(a) * (r + ring * 1.12)), depth + .06 if 0 else math.pi * q / n * .88, m, depth + .07)
    if back: b = len(I); solid_(back, [(x, 0, z) for x, z in I], [tuple(range(b))[::-1]], to=to)
def stakes(points, h=2., r=.1, m='WoodOld', step=None, uneven=.18, tip=.32, rail=True, sides=6):
    """A palisade of sharpened trunks along a line of points."""
    for a, b in zip(points[:-1], points[1:]):
        a, b = Vector((*a, 0)), Vector((*b, 0)); l = (b - a).length; n = max(1, round(l / (step or D(2.05 * r, 5.2 * r)))); q = D(r, r * 2.4)
        if P.feels():
            with at(a, math.degrees(math.atan2((b - a).y, (b - a).x))): P.hit([(0, -r, 0), (l, -r, 0), (l, r, 0), (0, r, 0)], [(0, -r, h), (l, -r, h), (l, r, h), (0, r, h)])
        for i in range(n if P.kind != 'solid' else 0): c = a.lerp(b, (i + .5) / n); t = h * (1 + rnd(-uneven, uneven) * .6); rod((c.x, c.y, -.1), (c.x + rnd(-.04, .04), c.y + rnd(-.04, .04), t), q * rnd(.9, 1.08), m, D(sides, 3), q * .92, tip)
        if rail and not P.far: d = (b - a).normalized(); o_ = Vector((-d.y, d.x, 0)) * r * 1.1; [rod(a + o_ + Vector((0, 0, z)), b + o_ + Vector((0, 0, z)), .05, 'WoodDark', 5) for z in (h * .3, h * .68)]
def cells(nx, nz, there, spot, m, cu, cz, soft=False, jitter=.03, both=True):
    """A wall of blocks of which some are gone: there(i, k) says if a block stands, spot(i, k, side) where its corner is."""
    V = {}; L = []; F = []; U = []
    def v(i, k, s):
        if (i, k, s) not in V: p = Vector(spot(i, k, s)); V[(i, k, s)] = len(L); j = jitter if 0 < k else 0; L.append(p + Vector((rnd(-j, j), rnd(-j, j), rnd(-j, j) * (k > 0))))
        return V[(i, k, s)]
    has = lambda i, k: 0 <= i < nx and 0 <= k < nz and there(i, k)
    for i in range(nx):
        for k in range(nz):
            if not has(i, k): continue
            q = [(i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1)]; F.append([v(*c, 0) for c in q]); U += [(a * cu, b * cz) for a, b in q]; F.append([v(*c, 1) for c in q[::-1]]); U += [(a * cu, b * cz) for a, b in q[::-1]]
            for (di, dk), (a, b) in (((0, 1), (3, 2)), ((-1, 0), (0, 3)), ((1, 0), (2, 1)), ((0, -1), (1, 0))):
                if not has(i + di, k + dk) and not (dk == -1 and k == 0): F.append([v(*q[a], 0), v(*q[b], 0), v(*q[b], 1), v(*q[a], 1)]); U += [(0, 0), (cu, 0), (cu, .5), (0, .5)]
    P.add(m, L, F, U, soft)
    if P.feels():
        for i in range(nx):
            k = 0
            while k < nz:
                e = k
                while e < nz and there(i, e): e += 1
                if e > k: P.hit(*[[spot(i, z, 0), spot(i + 1, z, 0), spot(i + 1, z, 1), spot(i, z, 1)] for z in (k, e)])
                k = max(e, k + 1)
def broken_top(seed, lo, hi, length, rough=.35):
    """How high an old wall still stands along its length, in blocks."""
    return lambda i: lo + (hi - lo) * float(np.clip(.5 + .9 * noise(np.array([[i / length * 3 + seed * 1.7, seed, 0]]), 3)[0] + rough * noise(np.array([[i * .8, seed, 5]]), 4)[0], 0, 1))
def rocks(spots, m='RockCliff'):
    for x, y, s in spots:
        o = stone((s, s * rnd(.7, 1), s * rnd(.5, .9)), (x, y, 0), m=m, tris=D(70, 20)); me = o.data; l = me.uv_layers['UVMap'].data; P.add(m, [v.co for v in me.vertices], [list(p.vertices) for p in me.polygons], [tuple(l[i].uv) for p in me.polygons for i in p.loop_indices], True); bpy.data.objects.remove(o)
def fire(p=(0, 0, 0), s=1.):
    """A ring of stones with burning logs. Gives the place of the flame."""
    with at(p, 0, s):
        for i in range(D(9, 5)): a = i / D(9, 5) * math.tau; rocks([(where((.55 * math.cos(a), .55 * math.sin(a), 0))[0], where((.55 * math.cos(a), .55 * math.sin(a), 0))[1], .27 * s)], 'RockDark') if P.stack[-1].to_3x3().is_identity or 1 else 0
        turned([(.42, 0), (.3, .06), (0, .08)], D(9, 5), m='Ember')
        for i in range(D(6, 3)): a = i * 2.2; rod((.42 * math.cos(a), .42 * math.sin(a), .04), (-.06 * math.cos(a), -.06 * math.sin(a), .42), .055, 'BarkDead', D(6, 3))
        return where((0, 0, .3))
def barrel(p, s=1.):
    with at(p, rnd(0, 90), s): turned([(.24, 0), (.3, .2), (.31, .4), (.3, .6), (.24, .8), (.22, .8), (.22, .76), (0, .76)], D(12, 6), m='WoodOak'); [turned([(r, z - .03), (r + .012, z - .03), (r + .012, z + .03), (r, z + .03)], 12, m='Iron') for r, z in ((.275, .1), (.305, .28), (.305, .54), (.27, .7))] if not P.far else 0
def crate(p, s=.6, turn=0.):
    with at(p, turn):
        box((s, s, s), m='WoodPale')
        if not P.far: [box((.08, s + .04, s + .02), (q * (s / 2 - .03), 0, 0), m='WoodOak') for q in (-1, 1)]; [box((s + .04, s + .04, .08), (0, 0, z), m='WoodOak') for z in (0, s - .07)]
def fence(points, h=.85, m='WoodOld'):
    for a, b in zip(points[:-1], points[1:]):
        a, b = Vector((*a, 0)), Vector((*b, 0)); n = max(1, round((b - a).length / D(1.15, 2.2)))
        if P.feels():
            with at(a, math.degrees(math.atan2((b - a).y, (b - a).x))): l = (b - a).length; P.hit([(0, -.04, 0), (l, -.04, 0), (l, .04, 0), (0, .04, 0)], [(0, -.04, h), (l, -.04, h), (l, .04, h), (0, .04, h)])
        for i in range(n + 1): c = a.lerp(b, i / n); box((.1, .1, h * rnd(.95, 1.15)), (c.x, c.y, 0), (rnd(-4, 4), rnd(-4, 4), rnd(0, 40)), m)
        if P.far: beam(a + Vector((0, 0, h * .65)), b + Vector((0, 0, h * .65)), .12, m, .04)
        else:
            for i in range(n):
                for z in (.38, .78): beam(a.lerp(b, i / n) + Vector((0, 0, h * z + rnd(-.04, .04))), a.lerp(b, (i + 1.06) / n) + Vector((0, 0, h * z + rnd(-.04, .04))), .09, m, .035)
def steps(w, depth, h, n, to=(0, 0, 0), m='StoneRough'):
    """Steps that climb towards +y."""
    if P.feels(): x, y, z = to; a, b = x - w / 2, x + w / 2; P.hit([(a, y, z - .3), (b, y, z - .3), (b, y + depth, z - .3), (a, y + depth, z - .3)], [(a, y, z + .02), (b, y, z + .02), (b, y + depth, z + h), (a, y + depth, z + h)])
    n = D(n, max(1, n // 3))
    with touch(False): [box((w, depth * (n - i) / n, h / n), (to[0], to[1] + depth / 2 + depth * i / n / 2, to[2] + h * i / n), m=m, wear=0 if P.far else .015) for i in range(n)]

def landmark(path, build, marks=True, more=None, reach=1.4, tris=1450, rooms=False, solid=False, **s):
    """Builds it for each file: near, far away, and if asked for the inside by floors and what is solid.
    build() fills the pile and gives (other objects, empties, nodes): more objects are nodes of their own; an empty is (name, place) or (name, place, turn), and belongs to the inside if it is named put_, ladder or seat."""
    seed = rng.randint(1 << 30); name = path.split('/')[-1].rsplit('_', 1)[0]; indoors = lambda e: e[0].startswith(('put_', 'ladder', 'seat', 'in_'))
    for kind, far in [('out', False), ('out', True)] + [('inside', False)] * bool(rooms) + [('solid', False)] * bool(solid):
        what = 'far' if far else 'near' if kind == 'out' else kind
        if any(a in ('near', 'far', 'inside', 'solid') for a in ARGS) and what not in ARGS: continue
        clear(); bpy.ops.object.select_all(action='DESELECT'); [bpy.data.objects.remove(o) for o in list(bpy.context.scene.objects)]; rng.seed(seed); P.d = {}; P.far = far; P.kind = kind; P.layer = 'out'; P.auto = solid == 'auto'; P.hits = []; P.levels = {}
        objs, E, *nodes = (build() or ((), ())); nodes = [q for q in (nodes[0] if nodes else ()) if q]; P.kind = 'out'; objs = [o for o in objs if o]; E = [e for e in E if indoors(e) == (kind == 'inside')] if rooms else E
        if kind == 'solid': solids(path, objs); continue
        if kind == 'inside':
            L = {}; [L.setdefault(o['layer'], []).append(o) for o in P.objects() if len(o.data.vertices)]; main = [pivot(join(L[k], f'floor{k}'), (0, 0, P.levels.get(k, 0.))) for k in sorted(L)]; keep = {o.name for o in main + nodes}; [bpy.data.objects.remove(o) for o in objs if o.name not in keep]
        else:
            o = join([o for o in P.objects() if len(o.data.vertices)] + objs, name); main = [o]
            if far: decimate(o, tris - sum(len(q.data.polygons) * 2 for q in nodes))
        clear(); e_ = []
        for a, q, *turn in E: x = empty(a.removeprefix('in_'), q); x.rotation_euler = (0, 0, math.radians(turn[0] if turn else 0)); e_.append(x)
        ship(path + {'near': '', 'far': '_far', 'inside': '_inside'}[what], main + nodes + e_, reach=reach, rays=24 if not far else 16, floor=.38, **s)
def plain(path, V, F):
    """A file with one mesh called solid that has only places: no material, no normals, no point twice."""
    I = np.array([q for g in F for i in range(1, len(g) - 1) for q in (g[0], g[i], g[i + 1])], '<u2'); V = np.array([(p[0], p[2], -p[1]) for p in V], '<f4'); a, b = I.tobytes(), V.tobytes(); a += b'\0' * (-len(a) % 4); view = lambda o, n, t: {'buffer': 0, 'byteOffset': o, 'byteLength': n, 'target': t}
    j = json.dumps({'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'name': 'solid', 'mesh': 0}], 'meshes': [{'name': 'solid', 'primitives': [{'attributes': {'POSITION': 1}, 'indices': 0}]}], 'buffers': [{'byteLength': len(a) + len(b)}], 'bufferViews': [view(0, I.nbytes, 34963), view(len(a), len(b), 34962)],
        'accessors': [{'bufferView': 0, 'componentType': 5123, 'count': len(I), 'type': 'SCALAR'}, {'bufferView': 1, 'componentType': 5126, 'count': len(V), 'type': 'VEC3', 'min': V.min(0).tolist(), 'max': V.max(0).tolist()}]}, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4)
    with open(os.path.join(ASSETS, 'Models', *path.split('/')) + '.glb', 'wb') as f: f.write(struct.pack('<4sII', b'glTF', 2, 28 + len(j) + len(a) + len(b)) + struct.pack('<I4s', len(j), b'JSON') + j + struct.pack('<I4s', len(a) + len(b), b'BIN\0') + a + b)
def solids(path, objs=()):
    """Writes what is solid: closed pieces with few faces, in one node. Rocks get a rough hull."""
    V = []; F = []
    for o in objs:
        if o.type != 'MESH' or not o.data.materials or not o.data.materials[0].name.startswith(('Rock', 'Stone')) or o.data.materials[0].name.startswith('Rocks_') or max(o.dimensions) < .5: continue
        bm = bmesh.new(); [bm.verts.new(o.matrix_world @ v.co) for v in o.data.vertices]; g = bmesh.ops.convex_hull(bm, input=bm.verts); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); me = bpy.data.meshes.new('h'); bm.to_mesh(me); bm.free(); h = bpy.data.objects.new('h', me); bpy.context.scene.collection.objects.link(h); decimate(h, 28)
        bm = bmesh.new(); bm.from_mesh(h.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.verts.index_update(); P.hits.append(([v.co.copy() for v in bm.verts], [tuple(v.index for v in f.verts) for f in bm.faces])); bm.free()
    for v, f in P.hits:
        c = sum(v, Vector()) / len(v); size = sum((v[q[0]] - c).dot((v[q[i]] - c).cross(v[q[i + 1]] - c)) for q in f for i in range(1, len(q) - 1)) / 6
        if abs(size) < 1e-4: continue
        b = len(V); V += v; F += [tuple(b + i for i in (q if size > 0 else q[::-1])) for q in f]
    [bpy.data.objects.remove(o) for o in list(bpy.context.scene.objects)]; clear(); plain(path + '_solid', V, F); print('##', path, len(P.hits), 'solid pieces')
def hill(o, m, near, far, uv=1.6): return finish(o, m, D(near, far), 40, uv)
def soil_patch(points, m): pass
