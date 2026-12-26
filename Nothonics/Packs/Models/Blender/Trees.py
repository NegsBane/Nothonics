"""All trees, each with a light version for the distance. Paint the leaves first with Foliage.py.
    bash bl.sh Trees.py [Oak Pine_2 …]      then: bash bl.sh Trees.py far      puts the pictures of the distant ones together
Slots: @leaf (one color for the leaves of all trees, by season), @needles, @bloom, @fruit, @cap, @glow."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PlantKit import *
from Foliage import CELL
KINDS = ['Oak', 'Beech', 'Birch', 'Pine', 'Spruce', 'Cedar', 'Palm', 'Willow', 'SwampTree', 'DeadTree', 'SnowPine', 'FruitTree', 'OrnamentalTree', 'GiantMushroom']
FAR = os.path.join(tempfile.gettempdir(), 'nt-plants-far'); GRID = 11
Z = np.array([0, 0, 1.])

# ---------------------------------------------------------------- what trees have in common
class Crown:
    """Heaps of leaves: (x, y, z, radius, height)."""
    def __init__(s, puffs): s.p = A3(puffs); s.mid = (s.p[:, :3] * s.p[:, 3:4]).sum(0) / s.p[:, 3].sum()
    def food(s, n, hollow=.6):
        w = s.p[:, 3] ** 2 * s.p[:, 4]; k = rng.choice(len(s.p), n, p=w / w.sum()); d = unit(rng.normal(size=(n, 3))) * rng.uniform(hollow, 1, (n, 1)) ** (1 / 1.5); return s.p[k, :3] + d * s.p[k][:, [3, 3, 4]]
    def depth(s, v): q = (A3(v)[:, None] - s.p[None, :, :3]) / s.p[None, :, [3, 3, 4]]; return np.linalg.norm(q, axis=2).min(1)
    def out(s, v):
        """The direction away from the leaves around here, and away from the whole crown."""
        v = A3(v); q = (v[:, None] - s.p[None, :, :3]) / s.p[None, :, [3, 3, 4]]; d = np.linalg.norm(q, axis=2); w = np.exp(-2.5 * d * d) + 1e-6; g = (q / s.p[None, :, [3, 3, 4]] * w[..., None]).sum(1); return unit(unit(g) * .5 + unit(v - s.mid + Z * .3) * .7)
    def light(s, v):
        """Dark inside and below."""
        v = A3(v); q = (v[:, None] - s.p[None, :, :3]) / s.p[None, :, [3, 3, 4]]; d = np.linalg.norm(q, axis=2); i = d.argmin(1); k = np.arange(len(v)); a, b = s.mid[2] - s.p[:, 2].min(), s.p[:, 2].max() - s.mid[2]; return (.58 + .42 * smooth(d[k, i], .3, 1.)) * (.84 + .16 * smooth(q[k, i, 2], -.9, .5))
def clumps(env, n, r, inner=.62, flat_=.72, low=None):
    """Many small heaps near the outside of a few large ones, as far from each other as they can be: light comes through between."""
    e = Crown(env); k = rng.choice(len(e.p), 2600, p=(lambda w: w / w.sum())(e.p[:, 3] ** 2 * e.p[:, 4])); d = unit(rng.normal(size=(2600, 3))); P = e.p[k, :3] + d * e.p[k][:, [3, 3, 4]] * rng.uniform(inner, .92, (2600, 1)); q = e.depth(P); P = P[(q > inner - .02) & (P[:, 2] > (low or -9))]; ids = [int(P[:, 2].argmax())]; D = np.linalg.norm((P - P[ids[0]]) * [1, 1, 1.35], axis=1)
    for _ in range(n - 1): i = int((D * rng.uniform(.8, 1, len(P))).argmax()); ids.append(i); D = np.minimum(D, np.linalg.norm((P - P[i]) * [1, 1, 1.35], axis=1))
    return Crown([(*P[i], z, z * flat_) for i in ids for z in [r * rnd(.75, 1.25)]])
class Grown:
    def __init__(s): s.trunk = Build(); s.rest = Build(); s.far = Build(); s.T = None; s.rest.twin = True; s.tint = {}
def skeleton(G, crown, path, r, bark, food=1500, step=.3, kill=.42, foot=None, least=.02, wild=.22, up=.08, keep=.7, start=.45, tip=.008, sides=(14, 9, 6, 4, 3), power=2.35, fork=(), farleast=.07, reach=4., hollow=.6):
    """Grows limbs from a trunk along path into the crown, and lays bark on it."""
    P = A3(curve(path, 12)); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); n = int(L[-1] / step) + 1; P = np.stack([np.interp(np.linspace(0, L[-1], n), L, P[:, k]) for k in range(3)], 1); T = Tree(); T.line(P)
    for f in fork: # more stems from the ground or from the trunk
        q = A3(curve(f, 12)); m = max(int(np.linalg.norm(np.diff(q, axis=0), axis=1).sum() / step), 2); q = q[np.linspace(0, len(q) - 1, m).astype(int)]; i = int(np.linalg.norm(A3(T.P) - q[0], axis=1).argmin()); T.line(q[1:], i)
    T.colonize(crown.food(food, hollow), step, kill, reach, wild, up, keep, first=int(n * start)); T.radii(r, tip, power).smooth(3); bark_on(G, T, bark, foot, least, sides, crown, farleast); G.T = T; return T
def bark_on(G, T, bark, foot, least, sides, crown=None, farleast=.07):
    dark = (lambda P: np.clip(.55 + .45 * smooth(crown.depth(P), .6, 1.4), 0, 1)) if crown else None; C = T.chains(); T.chains = lambda: [c for c in C if c[1][min(1, len(c[1]) - 1)] >= farleast or c[2][0] == 0]; big = T.chains(); wood(G.trunk, T, bark, least, sides, foot, .03, dark); T.chains = lambda: big[:9]; wood(G.far, T, bark, farleast, (6, 4, 3, 3, 3), None, .16, dark); T.chains = lambda: [c for c in C if not any(c is b for b in big)]; G.rest.M.setdefault(bark, dict(v=[np.zeros((3, 3))], n=[np.ones((3, 3))], u=[np.zeros((3, 2))], c=[np.ones((3, 3))], f=[np.zeros((0, 3), int)], k=3)); wood(G.rest, T, bark, least, sides, None, .035, dark); T.chains = lambda: C
def sites(T, n, thick=.03, crown=None, inner=.55):
    """Where twigs with leaves sit: the ends first, then along thin branches."""
    P = A3(T.P); ends = [i for i in range(len(P)) if not T.kids[i]]; mid = [i for i in range(len(P)) if T.kids[i] and T.r[i] < thick and T.par[i] >= 0]
    if crown is not None: d = crown.depth(P); mid = [i for i in mid if d[i] > inner or rng.rand() < .12]
    ids = list(rng.permutation(ends))[:n]; ids += list(rng.permutation(mid))[:max(n - len(ids), 0)]
    while len(ids) < n and len(ends): ids += list(rng.permutation(ends + mid))[:n - len(ids)]
    return [(P[i], unit(P[i] - P[T.par[i]])) for i in ids]
def leaves(G, crown, S, m, cells, size, along=.6, away=.25, rough=.75, hang=0., raise_=.3, soft=.85, bend=.12, rows=1, tone=.10, aspect=1., sink=.12, loose=.55):
    """Cards around the sites, turned in all directions; loose: how far they stand from the twig, in cards."""
    V = A3([p for p, _ in S]) + rng.normal(size=(len(S), 3)) * size * loose * .6; O = crown.out(V); K = crown.light(V)
    for p, (_, d), o, k in zip(V, S, O, K):
        t = unit(np.cross(o, rng.normal(size=3))); up = t * rough * 1.4 + d * along * .6 + o * away * rnd(.3, 2.2) - Z * hang; face = o + rng.normal(size=3) * rough + Z * raise_ * .6; z = size * rnd(.7, 1.3); G.rest.card(m, cells[rng.randint(len(cells))], p, up, face, (z * aspect * rnd(.85, 1.1), z), bend * rnd(.2, 1.8), crown.out, soft, k * rnd(1 - tone, 1 + tone * .4), rows, sink=sink + .15)
def stump(B, at, d, r, L, bark, sides=8):
    """What is left of a limb that a storm took."""
    P = A3([A3(at) + unit(d) * L * t for t in (0, .4, .8, 1)]); q = rnd(0, 9); V = B.tube(P, [r * 1.15, r, r * .9, r * .8], bark, sides); e = V[-1, :-1]; tip = P[-1] + unit(d) * r * 1.6; k = len(e)
    for j in range(k): a, b = e[j], e[(j + 1) % k]; t = (a + b) / 2 * .8 + P[-1] * .2 + unit(d) * r * (rnd(.3, 2.6)); n = unit(np.cross(b - a, t - a)); B.put('WoodPale', [a, b, t, P[-1]], [n, n, n, -n], [(0, 0), (.05, 0), (.02, .2), (.1, .1)], [(0, 1, 2), (1, 3, 2), (3, 0, 2)], .85)
def frame(B, side):
    """What a picture of the crown from the front or the side must hold: center, width, height."""
    v = np.concatenate([Build.flat(q)[0] for q in B.M.values()]); a = v[:, 1 if side else 0]; lo, hi = np.percentile(a, [0, 100]); z0, z1 = v[v[:, 2] != 0][:, 2].min() if (v[:, 2] != 0).any() else 0, v[:, 2].max(); return (lo + hi) / 2, (z0 + z1) / 2, max(hi - lo, z1 - z0) * 1.01
def finish(kind, n, G, slot='', turn=0., planes=True, empties=None):
    """Writes the tree and its distant version."""
    for b in (G.trunk, G.rest, G.far):
        for m, c in G.tint.items():
            if m in b.M: b.M[m]['c'] = [q * A3(c) for q in b.M[m]['c']]
    B = Build(); B.join(G.trunk); B.dim(.6, 20, .45) if G.trunk.M else 0; B.join(G.rest); save(f'Trees/{kind}_{n}', {'tree': B}, empties)
    F = Build(); F.join(G.far)
    if planes:
        o = G.rest.mesh('crown'); os.makedirs(FAR, exist_ok=True); i0 = (KINDS.index(kind) * 4 + n - 1) * 2
        def make(t, L, was, at, nor):
            name = was.name.partition('@')[0]; f = os.path.join(ASSETS, 'Materials', name, 'Color.png'); mu = t.nodes.new('ShaderNodeVectorMath'); mu.operation = 'MULTIPLY'; L(at.outputs[0], mu.inputs[1])
            if name.startswith('Plants_') and os.path.exists(f):
                x = t.nodes.new('ShaderNodeTexImage'); x.image = bpy.data.images.load(f, check_existing=True); L(x.outputs[0], mu.inputs[0]); al = t.nodes.new('ShaderNodeMath'); al.operation = 'GREATER_THAN'; al.inputs[1].default_value = .4; L(x.outputs[1], al.inputs[0]); return mu.outputs[0], al.outputs[0], nor
            mu.inputs[0].default_value = (.10, .08, .06); return mu.outputs[0], None, nor
        for s in (0, 1):
            c, z, w = frame(G.rest, s); px = 2048 // GRID; q = passes([o], (px, px), (0, c, z) if s else (c, 0, z), (w, w), make=make, samples=24, ao=.4, dark=.18, view=Euler((math.pi / 2, 0, math.pi / 2 if s else 0)).to_quaternion()); np.savez(os.path.join(FAR, f'{i0 + s}.npz'), **q); i = i0 + s; u, v = i % GRID, i // GRID; k = px / 2048; e = 1 / 2048
            x = [c - w / 2, c + w / 2]; zz = [z - w / 2, z + w / 2]; V = [((0, a, b) if s else (a, 0, b)) for b in zz for a in x]; uv = [(u * k + e, v * k + e), (u * k + k - e, v * k + e), (u * k + e, v * k + k - e), (u * k + k - e, v * k + k - e)]
            for d in (-1, 1): # both sides with light that falls on a round crown
                f = np.array([d, 0, 0.]) if s else np.array([0, d, 0.]); g = np.array([0, 1., 0]) if s else np.array([1., 0, 0]); F.put('Plants_TreesFar' + slot, A3(V) + f * .01, [unit(f * .5 + g * h * .45 + Z * t) for t in (.45, .95) for h in (-1, 1)], uv, [(0, 1, 3), (0, 3, 2)] if (d > 0) == bool(s) else [(0, 3, 1), (0, 2, 3)], 1., True)
        bpy.data.objects.remove(o)
    save(f'Trees/{kind}_{n}_far', {'tree': F})
def far():
    """One picture for all distant trees."""
    px = 2048 // GRID; a = {k: np.zeros((2048, 2048, 4), np.float32) for k in ('color', 'normal', 'data')}
    for i in range(len(KINDS) * 8):
        f = os.path.join(FAR, f'{i}.npz')
        if os.path.exists(f):
            q = np.load(f); u, v = i % GRID * px, i // GRID * px
            for k in a: a[k][v:v + px, u:u + px] = q[k]
    c, al, n, o, r = parts(a); al = np.clip(al * 1.35, 0, 1); library('Plants_TreesFar', c, al, n, lerp(1, o, .6), np.full_like(o, .8), 4, step=6)
def ring(n, r, z, rad, tall, ph=0., wob=.15, dz=.4):
    return [(math.cos(a) * d, math.sin(a) * d, z + rnd(-dz, dz), rad * rnd(.85, 1.15), tall * rnd(.85, 1.15)) for i in range(n) for a in [ph + i / n * math.tau + rnd(-.25, .25)] for d in [r * rnd(1 - wob, 1 + wob)]]
C_ = lambda k: CELL[k]

# ---------------------------------------------------------------- broad leaves
def Oak(n):
    G = Grown(); leaf = 'Plants_OakLeaf@leaf'
    if n == 1: c = clumps([(0, 0, 8.4, 2.6, 1.8), (.2, 0, 6.8, 2.8, 1.7)] + ring(7, 3.0, 5.7, 1.65, 1.2, .3), 26, 1.0); path = [(0, 0, -.15), (.1, .05, 1.4), (-.12, .1, 3), (.1, 0, 4.6), (.1, 0, 6)]; r = .40; N = 2400; k = .74; f = 1500
    if n == 2: c = clumps([(0, 0, 6.7, 1.5, 1.4), (0, .1, 5.2, 1.9, 1.4)] + ring(5, 1.5, 4.2, 1.2, 1.0, 1), 15, .78); path = [(0, 0, -.15), (.06, 0, 1.4), (-.05, .06, 3), (0, 0, 5)]; r = .21; N = 1450; k = .62; f = 900
    if n == 3: c = clumps([(0, 0, 9.2, 2.7, 1.7), (1.6, .8, 8.2, 2.3, 1.5), (-1.7, -.5, 8., 2.4, 1.6)] + ring(9, 5.0, 5.6, 1.9, 1.15, 0, .15, .9), 38, 1.12); path = [(0, 0, -.2), (.2, .1, 1.2), (-.1, .15, 2.4), (.2, 0, 3.8), (.1, .1, 6.)]; r = .72; N = 2900; k = .84; f = 2000
    if n == 4: c = clumps([(1.5, 0, 7.6, 2.0, 1.5), (2.6, .6, 6.1, 1.9, 1.3), (1.6, -1.6, 5.7, 1.7, 1.2), (1.2, 1.9, 5.9, 1.6, 1.1), (-.6, -.4, 5.4, 1.2, .8), (3.9, -.4, 5.2, 1.4, .9)], 20, .92); path = [(0, 0, -.15), (.18, 0, 1.4), (.5, .05, 3), (1.0, 0, 4.6), (1.4, 0, 6)]; r = .42; N = 1900; k = .74; f = 1200
    T = skeleton(G, c, path, r, 'BarkOak', f, .3, .45, flare(5, .42, .75, .45, lump=.07), .024, start=.42 if n != 3 else .33)
    if n == 4: stump(G.trunk, (.55, .02, 3.1), (-.8, .1, .75), .20, .85, 'BarkOak'); stump(G.trunk, (.95, 0, 4.4), (-.5, -.5, .8), .15, .6, 'BarkOak')
    if n == 3: stump(G.trunk, (.05, .1, 2.6), (.3, -1, .35), .17, .5, 'BarkOak')
    leaves(G, c, sites(T, min(int(N * 1.65), 3700 if n != 3 else 3300), .035, c), leaf, C_('OakLeaf'), k * .74); finish('Oak', n, G, '@leaf')
def Beech(n):
    G = Grown(); fork = ()
    if n == 1: c = clumps([(0, 0, 10.6, 1.7, 1.7), (.1, 0, 8.6, 2.4, 1.9), (0, 0, 6.4, 2.8, 1.8)] + ring(6, 2.3, 5.6, 1.5, 1.4, .5) + ring(4, 1.7, 8.4, 1.4, 1.3, .2), 30, 1.0, flat_=.8); path = [(0, 0, -.15), (.05, 0, 2), (-.05, .05, 4.5), (0, 0, 9.5)]; r = .34; N = 2500
    if n == 2: c = clumps([(1.5, 0, 9.4, 1.8, 1.8), (-1.5, .3, 8.4, 1.8, 1.8), (1.9, 0, 7, 2.1, 1.7), (-2.0, .2, 6.2, 2.0, 1.6), (0, -1.2, 6.2, 1.8, 1.5), (.2, 1.4, 6.4, 1.8, 1.5)], 30, .98, flat_=.8); path = [(0, 0, -.15), (.1, 0, 1.2), (.7, 0, 3.5), (1.3, 0, 8.4)]; fork = [[(.1, 0, 1.2), (-.6, .1, 2.8), (-1.2, .2, 5), (-1.5, .3, 7.6)]]; r = .38; N = 2450
    if n == 3: c = clumps([(0, 0, 7.6, 2.8, 1.8), (0, 0, 5.8, 3.4, 1.6)] + ring(8, 3.7, 4.9, 1.7, 1.1, .1), 34, 1.08); path = [(0, 0, -.15), (.1, .1, 1.3), (0, 0, 3), (.1, 0, 6.4)]; r = .52; N = 2600
    if n == 4: c = clumps([(0, 0, 7.1, .9, 1.4), (0, 0, 5.3, 1.35, 1.6), (0, 0, 3.6, 1.5, 1.3)] + ring(4, .9, 3.4, .9, .9), 15, .68, flat_=.85); path = [(0, 0, -.1), (.05, 0, 2), (.1, .05, 4), (.05, 0, 6.8)]; r = .13; N = 1300
    T = skeleton(G, c, path, r, 'BarkDead', 1500 if n != 4 else 700, .3, .45, flare(4, .35, .5, .3, lump=.03), .02, up=.16, start=.33, fork=fork, wild=.17); leaves(G, c, sites(T, min(int(N * 1.65), 3850), .03, c), 'Plants_BeechLeaf@leaf', C_('BeechLeaf'), .56 if n != 4 else .46, raise_=.5); finish('Beech', n, G, '@leaf')
def Birch(n):
    G = Grown(); fork = ()
    col = lambda x, y, z0, z1, r: [(x + rnd(-.35, .35), y + rnd(-.35, .35), z, r * (.42 + .72 * math.sin(math.pi * (.16 + .80 * (z - z0) / (z1 - z0)))), .9) for z in np.arange(z0, z1, .75)]
    if n == 1: c = clumps(col(.15, 0, 4.0, 10.8, 2.0), 26, .74, .5, .95); path = [(0, 0, -.1), (.1, 0, 2.5), (-.05, .1, 5.5), (.2, 0, 10.4)]; r = .17
    if n == 2: c = clumps(col(1.35, 0, 4.0, 9.9, 1.5) + col(-1.15, .5, 3.6, 8.9, 1.45) + col(-.1, -1.2, 3.4, 8.1, 1.3), 38, .72, .5, .95); path = [(0, 0, -.1), (.35, 0, 2), (.9, 0, 5), (1.4, 0, 9.4)]; fork = [[(0, 0, -.1), (-.35, .15, 2), (-.8, .35, 4.6), (-1.15, .5, 8.4)], [(0, 0, -.1), (-.02, -.4, 1.8), (-.06, -.8, 4.2), (-.1, -1.1, 7.6)]]; r = .19
    if n == 3: c = clumps(col(1.6, .2, 3.8, 9.5, 1.85), 23, .74, .5, .95); path = [(0, 0, -.1), (.55, 0, 2.2), (1.25, .1, 4.8), (1.7, .2, 9.0)]; r = .16
    if n == 4: c = clumps(col(0, 0, 2.1, 6.5, 1.2), 15, .54, .5, .95); path = [(0, 0, -.1), (.05, 0, 2), (.0, .05, 4), (.05, 0, 6.2)]; r = .085
    T = skeleton(G, c, path, r, 'BarkBirch', 900 if n != 4 else 420, .28, .42, flare(4, .25, .45, .3, lump=.02), .013, up=.12, start=.32, fork=fork, wild=.2, power=2.1, farleast=.05); S = sites(T, [2300, 3400, 2100, 1150][n - 1], .025, c, .3); leaves(G, c, S, 'Plants_BirchLeaf@leaf', C_('BirchLeaf'), .58 if n != 4 else .46, .35, .40, .50, .62, .15, bend=.18, aspect=.80, loose=.7); finish('Birch', n, G, '@leaf')
def Willow(n):
    G = Grown(); fork = ()
    if n == 1: c = Crown([(0, 0, 6.6, 2.2, 1.1)] + ring(7, 2.7, 5.7, 1.3, .8, .2)); path = [(0, 0, -.15), (.15, 0, 1.2), (0, .1, 2.4), (.1, 0, 4.6)]; r = .48; N = 640; far_ = 3.0
    if n == 2: c = Crown([(-.4, 0, 6.0, 1.8, 1.0)] + ring(6, 2.5, 5.0, 1.3, .8, .8) + [(3.2, 0, 4.7, 1.2, .7)]); path = [(0, 0, -.15), (.5, 0, 1.0), (.9, .1, 2.2), (.4, 0, 4.4)]; r = .55; N = 640
    if n == 3: c = Crown([(0, 0, 4.9, 1.2, .8)] + ring(5, 1.5, 4.4, .9, .6, .3)); path = [(0, 0, -.15), (.05, 0, 1.2), (-.05, .05, 2.4), (0, 0, 4)]; r = .17; N = 380
    if n == 4: c = Crown(ring(6, 2.3, 6.4, 1.3, .9, .1) + ring(4, 3.4, 5.2, 1.1, .7, .6) + [(0, 0, 7.2, 1.4, .8)]); path = [(0, 0, -.15), (.1, 0, 1.0), (.8, 0, 2.6), (1.4, 0, 5.4)]; fork = [[(.1, 0, 1.0), (-.6, .3, 2.6), (-1.2, .6, 5.2)], [(.1, 0, 1.0), (0, -.7, 2.6), (.1, -1.4, 5.0)]]; r = .66; N = 760
    T = skeleton(G, c, path, r, 'BarkOak', 700 if n != 3 else 380, .28, .5, flare(5, .4, .7, .5, lump=.09), .022, up=.05, start=.42, fork=fork); S = sites(T, N, .03, c, .3)
    for i, (p, d) in enumerate(S): # curtains, longest outside
        o = c.out([p])[0]; h = np.array([o[0], o[1], 0]); L = min(rnd(1.6, 3.2) * (.75 if n == 3 else 1), p[2] - rnd(.25, 1.3)); k = c.light([p])[0]
        if L < .5: continue
        G.rest.card('Plants_WillowLeaf@leaf', C_('WillowLeaf')[i % 4], p + h * .1, -Z + h * rnd(.05, .35) + rng.normal(size=3) * .06, h + rng.normal(size=3) * [.6, .6, .1], (L * rnd(.26, .36), L), rnd(-.10, .02), h + Z * .5, .8, k * rnd(.85, 1.05), 3)
    leaves(G, c, sites(T, N // 2, .03, c), 'Plants_WillowLeaf@leaf', C_('WillowLeaf'), 1.35, .25, .45, .35, .85, .5, aspect=.40, rows=2, bend=.30); finish('Willow', n, G, '@leaf')
def FruitTree(n):
    G = Grown()
    if n == 1: c = Crown([(0, 0, 3.0, 1.1, .7)] + ring(6, 1.1, 2.4, .75, .6, .1)); path = [(0, 0, -.1), (.08, 0, .7), (-.03, .05, 1.3), (0, 0, 2.2)]; r = .125
    if n == 2: c = Crown([(.7, 0, 2.7, 1.0, .65), (1.4, .4, 2.2, .75, .5), (1.2, -.7, 2.3, .75, .5), (-.3, .3, 2.5, .8, .5), (.3, -.7, 2.6, .7, .5)]); path = [(0, 0, -.1), (.18, 0, .6), (.45, 0, 1.2), (.6, 0, 2.1)]; r = .15
    if n == 3: c = Crown([(0, 0, 2.7, .75, .75), (0, 0, 2.0, .85, .6)] + ring(4, .5, 1.9, .55, .45)); path = [(0, 0, -.1), (.03, 0, .8), (0, 0, 2.4)]; r = .065
    if n == 4: c = Crown([(0, 0, 3.5, 1.2, .75), (1.0, .2, 3.1, 1.0, .7), (-1.1, 0, 3., 1.0, .7)] + ring(7, 1.6, 2.5, .8, .6, .5)); path = [(0, 0, -.1), (-.06, 0, .5), (.1, 0, 1.1), (.05, 0, 2.6)]; r = .20
    T = skeleton(G, c, path, r, 'BarkOak', [620, 560, 330, 900][n - 1], .16, .24, flare(4, .18, .55, .4, lump=.06), .010, start=.45, farleast=.03, tip=.005, wild=.3); S = sites(T, [1900, 1600, 950, 2700][n - 1], .02, c); leaves(G, c, S, 'Plants_FruitLeaf@leaf', C_('FruitLeaf'), .38); u0, v0, u1, v1 = C_('Bloom')[15]; uc, vc = (u0 + u1) / 2, (v0 + v1) / 2
    A = sites(T, 400, .02, c); V = A3([p for p, _ in A]); d = c.depth(V); m = 0
    for (p, _), q in zip(A, d):
        if q > .8 and p[2] < 3.6 and m < [46, 40, 24, 70][n - 1]:
            m += 1; z = rnd(.036, .046); o = c.out([p])[0]; at = p + o * .10 - Z * rnd(.06, .16); G.rest.patch('Plants_Bloom@fruit', lambda a, b: (at[0] + z * np.sin(a * math.pi) * np.cos(b * math.tau), at[1] + z * np.sin(a * math.pi) * np.sin(b * math.tau), at[2] - z * .95 * np.cos(a * math.pi) + z * .25 * np.exp(-((1 - a) * 5) ** 2) * -1), 4, 6, lambda a, b: (uc + (b - .5) * .07, vc + (a - .5) * .10), lambda a, b: .75 + .25 * a, True, True)
    if n == 4: G.trunk.tube([(1.35, .1, -.05), (1.28, .1, 1.2), (1.2, .1, 2.35)], [.035, .032, .028], 'WoodOld', 6); G.trunk.tube([(1.2, -.12, 2.55), (1.2, .1, 2.33), (1.2, .32, 2.55)], .024, 'WoodOld', 5) # a prop under the heavy limb
    finish('FruitTree', n, G, '@leaf')
def OrnamentalTree(n):
    G = Grown()
    if n in (1, 4): # in blossom; the fourth weeps
        c = Crown([(0, 0, 2.75, .85, .5)] + ring(6, 1.0, 2.3, .62, .42, .4)) if n == 1 else Crown([(.1, 0, 2.7, .7, .35)] + ring(6, .95, 2.35, .5, .3, .2)); T = skeleton(G, c, [(0, 0, -.1), (.12, 0, .6), (-.08, .06, 1.2), (.05, 0, 1.9)], .10, 'BarkDead', 620, .15, .22, flare(4, .16, .6, .4, lump=.06), .009, start=.5, farleast=.028, tip=.005, wild=.32); S = sites(T, 2300 if n == 1 else 560, .02, c)
        if n == 1: leaves(G, c, S, 'Plants_Blossom@bloom', C_('Blossom'), .32, soft=.8)
        else:
            for p, d in S: h = c.out([p])[0] * [1, 1, 0]; L = min(rnd(.8, 1.7), p[2] - rnd(.15, .6)); G.rest.card('Plants_Blossom@bloom', C_('Blossom')[rng.randint(4)], p, -Z + h * rnd(.0, .3), h + rng.normal(size=3) * [.6, .6, 0], (L * .34, L), rnd(-.08, .02), h + Z * .5, .7, c.light([p])[0], 2)
        finish('OrnamentalTree', n, G, '@bloom'); return
    # clipped: a core of leaves with short twigs on it
    P = [(0, 0, -.1), (.02, .01, .8), (0, 0, 2.6)]; G.trunk.tube(curve(P, 4), np.linspace(.06, .035, 9), 'BarkOak', 9, flare(4, .12, .5, .3)); G.far.tube(P, .05, 'BarkOak', 5); shapes = [(1.05, .62, .62), (1.95, .47, .47), (2.65, .32, .32)] if n == 2 else [(1.85, .95, .85)]
    for z, r, h in shapes: clipped(G.rest, (0, 0, z), r, h, 260 * (r / .62) ** 2 * 1.5, cone=0)
    finish('OrnamentalTree', n, G, '@leaf')
def clipped(B, at, r, h, count, cone=0., cards=.17, m='Plants_BushLeaf@leaf'):
    """A clipped ball: dark leaves inside, twigs that look out."""
    u0, v0, u1, v1 = C_('BushLeaf')[3]; at = A3(at); e = .05
    for q in range(4): B.patch(m, lambda a, b: (at[0] + .93 * r * np.sin(a * math.pi) * np.cos((b + q) * math.pi / 2), at[1] + .93 * r * np.sin(a * math.pi) * np.sin((b + q) * math.pi / 2), at[2] - .93 * h * np.cos(a * math.pi)), 8, 4, lambda a, b: (lerp(u0 + e, u1 - e, b), lerp(v0 + e, v1 - e, np.abs(a * 2 - 1))), lambda a, b: .5 + .2 * a, True, True)
    for i in range(int(count)):
        z = 1 - 2 * (i + .5) / count; a = i * 2.39996; d = np.array([math.sqrt(1 - z * z) * math.cos(a), math.sqrt(1 - z * z) * math.sin(a), z]); p = at + d * [r, r, h] * .90; n = unit(d / [r, r, h]); t = unit(rng.normal(size=3)); s = cards * rnd(.8, 1.2); B.card(m, C_('BushLeaf')[0], p, t * 1. + n * .8, n + rng.normal(size=3) * .3, s, .1, n, .8, (.72 + .28 * smooth(d[2], -1, .4)) * rnd(.85, 1.05), sink=.3)

# ---------------------------------------------------------------- needles
def way(p, az, el, L, n, wa, we):
    """A limb that follows el(t) upward and wanders a little; its points and directions (around, up)."""
    P = [A3(p)]; D = []; va = ve = oe = 0.
    for i in range(n): va = .7 * va + rng.normal() * wa; ve = .7 * ve + rng.normal() * we; az += va; oe = .9 * oe + ve; e = el((i + .5) / n) + oe; D.append((az, e)); P.append(P[-1] + A3([math.cos(az) * math.cos(e), math.sin(az) * math.cos(e), math.sin(e)]) * L / n)
    return A3(P), D
def spot(P, D, t): x = min(max(t, 0), .9999) * (len(P) - 1); i = int(x); return P[i] + (P[i + 1] - P[i]) * (x - i), D[i]
dv = lambda a, e: A3([math.cos(a) * math.cos(e), math.sin(a) * math.cos(e), math.sin(e)])
class Boughs:
    """Stems with limbs, side branches and layers of sprays with air between them.
    env(z): how far the limbs reach; first, tip(t): their angles at the stem and at the end, t from the lowest to the top; droop: of the side branches; card: size of a spray; side(a): longer on one side."""
    def __init__(s, bark, m, cells, H, env, gap, first=(.35, .75), tip=(-.02, .13), droop=(-.10, .10), card=1., side=None, thick=1., end=5, dense=1., lift=0., bare=0., tone=1., wood=.9):
        s.G = Grown(); s.G.rest.twin = False; s.__dict__.update({k: v for k, v in locals().items() if k not in 's'}); s.cards = []; s.limbs = 0; s.top3 = []
    def spray(s, p, a, e, z, t, tint): s.cards.append((A3(p), a, e, z * s.card, t, tint))
    def second(s, p, a, e, L, t0, tint):
        dr = rnd(*s.droop); P, D = way(p, a, lambda t: e * (1 - t) + dr * t + .10 * math.sin(3 * t), L, 4, .08, .05)
        if L > s.wood: s.G.rest.tube(P[[0, 2, 4]], [.006 + .0125 * L, .004 + .008 * L, .006], s.bark, 3, color=.75)
        q, (b, f) = spot(P, D, max(1 - 1.0 / max(L, 1.), .08)); s.spray(q, b, f, rnd(1.1, 1.32) * min(1, .55 + .45 * L), 1., tint); u = max(.25, .22 * L); sd = pick(-1, 1)
        while u < L - .35: q, (b, f) = spot(P, D, u / L); s.spray(q, b + sd * rnd(.65, 1.05), f + rnd(-.05, .26), min(.55 + .55 * L * (1 - u / L) ** .75, 1.3) * rnd(.8, 1.12), t0 + (1 - t0) * u / L, tint); sd = -sd; u += rnd(.30, .46) / s.dense
    def limb(s, p, a, L, e0, e1, rp):
        s.limbs += 1; tint = rng.normal() * .10; bend = rnd(.22, .4); tip = e1 - rnd(0, .16) + s.lift
        def el(t): q = min(1, t / bend); q = q * q * (3 - 2 * q); return e0 * (1 - q) + (e1 + (tip - e1) * max(0, (t - bend) / (1 - bend))) * q
        m = max(6, int(L / .9)); P, D = way(p, a, el, L, m, .08, .05); r = min((.018 + .021 * L) * s.thick, rp * .72); t = np.linspace(0, 1, m + 1); R = (r * (1 - t) ** .8 + .008) * (1 + .5 * np.exp(-t * L / (1.6 * r))); big = r > .10; (s.G.trunk if big else s.G.rest).tube(P, R, s.bark, 7 if big else 4, color=np.linspace(.9, .7, m + 1)); s.top3.append((r, P[[0, m // 2, m]], R[[0, m // 2, m]]))
        u = max(.55, rnd(.18, .27) * L, s.bare * L); sd = pick(-1, 1)
        while u < L * .985: t = u / L; q, (b, e) = spot(P, D, t); s.second(q, b + sd * rnd(.62, 1.05), e + rnd(-.02, .2), min((.38 + .43 * L * (1 - t) ** .72) * min(1, .45 + 1.6 * (t - .18)) * rnd(.72, 1.18), 3.2), .25 + .6 * t, tint); sd = -sd; u += rnd(.27, .44) / s.dense
        s.second(P[-1], *D[-1], .7, .9, tint)
    def stem(s, p, a, el, L, ra, rb, zf, step=None, foot=None, wander=(.12, .03), upto=None):
        step = step or s.gap; m = max(10, int(L / .9)); P, D = way(p, a, el, L, m, *wander); t = np.linspace(0, 1, m + 1); R = rb + (ra - rb) * (1 - t) ** .85
        if foot: Z_ = np.array([-.5, 0, .12, .3, .55, .9]); q = P[P[:, 2] > 1.3]; B_ = np.stack([np.interp(Z_, P[:, 2], P[:, i]) for i in range(3)], 1); B_[:, 2] = Z_; s.G.trunk.tube(np.concatenate([B_, q]), np.concatenate([np.full(6, R[0]), R[P[:, 2] > 1.3]]), s.bark, 18, foot)
        else: s.G.trunk.tube(P, R * (1 + .45 * np.exp(-t * L / (1.5 * ra))), s.bark, 10)
        i = np.linspace(0, m, 5).astype(int); s.G.far.tube(P[i], R[i], s.bark, 5 if foot else 4); a = rnd(0, 6.28); z = zf; z1 = upto or P[-1][2] - .15
        while z < z1:
            i = min(max(int(np.searchsorted(P[:, 2], z)), 1), m); f = (z - P[i - 1][2]) / max(1e-6, P[i][2] - P[i - 1][2]); q = P[i - 1] + (P[i] - P[i - 1]) * f; a += 2.39996 + rng.normal() * .25; L_ = s.env(z) * rnd(.74, 1.06) * (s.side(a) if s.side else 1.) - (q[0] * math.cos(a) + q[1] * math.sin(a)) * .9; up = z / s.H; w = s.first(up) if callable(s.first) else (s.first[0] * (1 - .3 * up), s.first[1] * (1 - .3 * up)); v = s.tip(up) if callable(s.tip) else s.tip
            if L_ > s.least: s.limb(q, a, L_, rnd(*w), rnd(*v), float(np.interp(i - 1 + f, np.arange(m + 1), R)))
            z += step * rnd(.6, 1.4) * (1 - .25 * up)
        if s.end and not upto:
            for j in range(s.end): s.limb(P[-1], a + j * math.tau / s.end + rng.normal() * .2, s.env(P[-1][2]) * rnd(.45, .8), rnd(.3, .6), rnd(0, .12), rb * 1.3)
        return P, R
    least = 1.1
    def done(s, kind, n, slot, want, k, face=.30, shade=None):
        """Adds sprays beside others or leaves some out until there are as many as wanted, lays them down and brings all to the size of the game."""
        for i in rng.randint(len(s.cards), size=max(want - len(s.cards), 0)):
            p, a, e, z, t, tint = s.cards[i]; s.cards.append((p + dv(a, e) * z * rnd(-.40, .30) + dv(a + 1.57, 0) * z * rnd(-.38, .38) + Z * rnd(-.06, .12) * z, a + rnd(-.7, .7), e + rnd(-.15, .25), z * rnd(.75, 1.05), t, tint + rnd(-.05, .05)))
        far_ = max(np.hypot(*c[0][:2]) for c in s.cards); keep = rng.permutation(len(s.cards))[:want]; more = min((len(s.cards) / want) ** .3, 1.25) if len(s.cards) > want else 1.; print('   limbs', s.limbs, 'sprays', len(s.cards), 'kept', len(keep))
        for i in keep:
            p, a, e, z, t, tint = s.cards[i]; up = dv(a, e); q = np.hypot(p[0], p[1]) / far_; roll = rng.normal() * face; sd = np.cross(Z, up); f = Z * math.cos(roll) + sd * math.sin(roll); o = unit(Z * .9 + A3([p[0], p[1], 0]) / max(np.hypot(p[0], p[1]), .1) * .55); s.G.rest.card(s.m, s.cells[rng.randint(4)], p, up, f, z * more, rnd(.02, .12), o, .7, min((.62 + .30 * t ** 1.2 + .10 * q) * (1 + tint) * s.tone, 1.), sink=.05)
        for r, P, R in sorted(s.top3, key=lambda q: -q[0])[:14]: s.G.far.tube(P, R, s.bark, 3)
        for b in (s.G.trunk, s.G.rest, s.G.far):
            for w, q in b.M.items(): q['v'] = [v * k for v in q['v']]; q['u'] = [u * k for u in q['u']] if w == s.bark else q['u']
        finish(kind, n, s.G, slot)
def snags(s, P, R, z0, z1, n):
    """Dry ends of branches on the bare stem."""
    for _ in range(n): z = rnd(z0, z1); q = A3([np.interp(z, P[:, 2], P[:, k]) for k in range(3)]); a = rnd(0, 6.3); d = dv(a, rnd(-.15, .3)); L = rnd(.3, 1.2); s.G.rest.tube([q, q + d * L * .6, q + d * L + Z * rnd(-.15, .1)], [.04, .026, .010], s.bark, 4)
def Spruce(n, kind='Spruce', m='Plants_SpruceNeedle@needles', slot='@needles'):
    """Limbs from the ground up, shorter to the top; the low ones hang and lift their ends again."""
    H, wide, r, z0, gap, want, cut, k = [(16., 3.7, .30, .9, .125, 3400, 0, .85), (9., 2.5, .16, .35, .105, 2300, 0, .85), (18., 3.5, .36, 4.2, .19, 3200, 0, .85), (16., 3.6, .34, 1.8, .15, 3100, .38, .85)][n - 1]
    env = lambda z: wide * max(1 - max(z - z0, 0) / (H * 1.01 - z0), 0) ** (.88 if n != 3 else .7) * (1 if n != 3 else .80 + .30 * math.sin(z * 1.9)) * min(1, .72 + .28 * (z - z0) / 1.2) + .22
    B = Boughs('BarkPine', m, C_('SpruceNeedle' if '@' in m else 'SnowNeedle'), H, env, gap, lambda u: (lerp(-.25, .5, u), lerp(.05, .9, u)), lambda u: (lerp(-.48, .15, u ** .8), lerp(-.25, .45, u ** .8)), (-.42, -.12) if '@' in m else (-.5, -.2), .80, thick=.62, end=0, dense=.95, lift=.30, tone=.95); B.least = .2; B.G.tint = {'BarkPine': (.62, .86, .98)}
    P, R = B.stem((0, 0, 0), 0, lambda t: math.pi / 2 - (.02 if n != 3 else .05 * math.sin(3 * t)), H, r, .015, z0, foot=flare(5, .32, .55, .4, lump=.03), wander=(.05, .006), upto=H * (1 - cut) - .1 if cut else None)
    if cut: # a storm took the top, a side branch grows up in its place
        for q in (B.G.trunk, B.G.far): cut_(q, H * (1 - cut))
        q = P[int(np.searchsorted(P[:, 2], H * (1 - cut) - .4))]; stump(B.G.trunk, q, (.05, .1, 1), .16, .5, 'BarkPine'); W = B.env; B.env = lambda z: 1.15 * max(1 - (z - q[2]) / 2.9, 0) ** .8 + .15; B.stem(q - Z * .5, .6, lambda t: .5 + 1.0 * min(1, t / .3), 2.9, .07, .012, q[2] + .2, .16)
    else:
        for j in range(4): B.spray(P[-1] - Z * (.25 + .22 * j), j * 2.4, 1.15 - .16 * j, .75, 1., .05)
    if n in (3, 4): snags(B, P, R, .8, z0, 9 if n == 3 else 4)
    B.done(kind, n, slot, want, k, .22)
def cut_(B, z):
    """Takes away what stands above z."""
    for q in B.M.values(): q['v'] = [np.where(v[:, 2:] > z, v * [0, 0, 0] + [0, 0, z], v) if v[:, 2].max() > z + .01 else v for v in q['v']]
def SnowPine(n): Spruce(n, 'SnowPine', 'Plants_SnowNeedle', '')
def Pine(n):
    """A long bare stem and high up some flat clouds of long needles."""
    H, r0, z0, gap, more, zz, ww, want, k = [
        (17., .36, 8.8, .42, (), [8.5, 10, 12, 14, 16, 17.3], [2.6, 3.7, 3.9, 3.3, 2.3, 1.3], 1500, .78),
        (13.5, .40, 7.6, .36, ((7.2, 5.2, .22, .4),), [7.4, 9, 10.5, 12, 13.6], [3.2, 4.6, 4.6, 3.6, 2.2], 1900, .78),
        (12., .21, 2.6, .33, (), [2.4, 4, 6, 8, 10, 12.3], [2.3, 3.0, 2.8, 2.2, 1.5, .8], 1500, .78),
        (19.5, .48, 10.8, .46, ((9.8, 7.5, .24, 2.2), (12., 6., .20, 5.1)), [9.5, 11.5, 14, 16.5, 18.5, 20], [3.0, 4.4, 4.8, 4.0, 2.8, 1.6], 2800, .78)][n - 1]
    B = Boughs('BarkPine', 'Plants_PineNeedle@needles', C_('PineNeedle'), H, lambda z: float(np.interp(z, zz, ww)), gap, (.25, .70), (.02, .28), (.05, .40), .95, (lambda a: .55 + .6 * max(math.cos(a), 0) ** .5) if n == 2 else None, thick=1.15, end=4, lift=.15, bare=.42, dense=.85); B.G.tint = {'BarkPine': (.80, .88, .92)}
    P, R = B.stem((0, 0, 0), 0 if n == 2 else rnd(0, 6.28), (lambda t: math.pi / 2 - .30 * (1 - t) ** .7 - .10) if n == 2 else (lambda t: math.pi / 2 - .04 - .07 * math.sin(6 * t)), H, r0, .07, z0, foot=flare(5, .35, .5, .35, lump=.03), wander=(.10, .025))
    for zf, L, r, az in more: e0 = rnd(.7, .9); B.stem(P[int(np.searchsorted(P[:, 2], zf))], az, lambda t: e0 + (1.35 - e0) * min(1, t / .45), L, r, .05, zf + 1.8, gap * 1.3)
    snags(B, P, R, 1.5 if n == 3 else 2.5, z0, [8, 6, 4, 10][n - 1]); B.done('Pine', n, '@needles', want, k, .34)
def Cedar(n):
    """A cedar of the Lebanon: a short trunk, some great stems, limbs that rise and then lie flat, and layers of sprays with air between."""
    k, H, r0, z0, gap, more, zz, ww = [(.70, 17., .58, 3.3, .80, ((4.3, 11., .33, .35), (5.6, 9., .27, 3.5), (6.4, 7., .2, 5.)), [2.5, 4, 6.5, 9, 11.5, 14, 16, 17.5], [6.2, 8.6, 9.3, 8.4, 7.2, 5.6, 4., 2.6]),
        (.70, 13.5, .78, 3.0, .74, ((2.2, 10.5, .46, .9), (2.6, 9.5, .42, 2.9), (3.4, 8.5, .36, 4.7), (6., 6., .2, 0.)), [2.5, 4, 6.5, 9, 11.5, 13, 14.5], [7.5, 9.8, 10.6, 9.8, 8.0, 6.0, 4.0]),
        (.62, 11.5, .27, 1.6, .56, (), [1.2, 2.5, 4.5, 7, 9, 11, 12], [3.2, 4.2, 4.1, 3.2, 2.2, 1.2, .8]),
        (.72, 16., .56, 4.2, .85, ((5.2, 9., .30, 0.),), [3, 4.5, 7, 9.5, 12, 14.5, 16.5], [5., 8., 8.8, 8., 6.6, 4.8, 2.6])][n - 1]
    B = Boughs('BarkCedar', 'Plants_CedarNeedle@needles', C_('CedarNeedle'), H, lambda z: float(np.interp(z, zz, ww)), gap, side=(lambda a: .45 + .65 * max(math.cos(a - .3), 0) ** .5) if n == 4 else None, end=5 if n != 3 else 3, wood=.9 if n != 2 else 2.2); G = B.G; G.tint = {'BarkCedar': (.74, .88, .90)}
    P, R = B.stem((0, 0, 0), rnd(0, 6.28), (lambda t: math.pi / 2 - .05 - .04 * math.sin(5 * t)) if n != 4 else (lambda t: math.pi / 2 - .16 + .08 * t), H * .985, r0, .06, z0, foot=flare(6, .42, .75, .5, lump=.05))
    for zf, L, r, az in more: e0 = rnd(.75, .9); B.stem(P[int(np.searchsorted(P[:, 2], zf))], az, lambda t: e0 + (1.42 - e0) * min(1, t / .45), L, r, .05, zf + 2.3, gap * 1.3)
    if n == 4: q = P[int(np.searchsorted(P[:, 2], 5.6))]; stump(G.trunk, q, (-1, .2, .45), .26, 1.1, 'BarkCedar'); q = P[int(np.searchsorted(P[:, 2], 8.6))]; stump(G.trunk, q, (-.8, -.6, .4), .18, 1.3, 'BarkCedar')
    for i in rng.permutation(len(B.cards))[:18]: # cones stand on the branches
        p, a, e, z, t, tint = B.cards[i]; p = p + dv(a, e) * z * rnd(.15, .5) + Z * .02; G.rest.tube([p, p + Z * .03, p + Z * .09, p + Z * .125], [.02, .042, .036, .008], 'Plants_Mushroom', 5, color=(.42, .32, .18), uv=0., shift=.7, v0=.7)
    B.done('Cedar', n, '@needles', [2950, 3200, 1400, 2800][n - 1], k)

# ---------------------------------------------------------------- others
def Palm(n):
    G = Grown(); H = [7.6, 6.2, 8.6, 6.4][n - 1]; stems = {1: [(1.2, 0, H)], 2: [(2.7, .3, 5.4)], 3: [(.3, .2, H)], 4: [(1.1, .2, 6.6), (-1.0, .5, 5.0), (.1, -1.0, 3.9)]}[n]; r = .17 if n != 3 else .24
    for lx, ly, h in stems:
        s = np.linspace(0, 1, 34); P = np.stack([lx * s ** 1.7, ly * s ** 1.5, -.1 + (h + .1) * s - .04 * lx * lx * s ** 2], 1); R = r * (1 - .42 * s) + .11 * np.exp(-s * h / .35) + np.where(np.arange(34) % 2, .012, -.008) * (1 if n != 3 else 1.8); G.trunk.tube(P, R, 'BarkPalm', 10, color=np.where(np.arange(34) % 2, 1., .78)); G.far.tube(P[::6], R[::6], 'BarkPalm', 6); top = P[-1]; ax = unit(P[-1] - P[-3]); m = [19, 16, 26, 15][n - 1]
        for i in range(m): # fronds: the youngest stand up, the oldest hang
            t = (i + .5) / m; a = i * 2.39996 + rnd(-.15, .15); hd = np.array([math.cos(a), math.sin(a), 0]); el = lerp(1.35, -.35, t ** .85) + rnd(-.1, .1); L = (rnd(2.7, 3.3) if n != 3 else rnd(2.0, 2.4)) * (.72 + .28 * math.sin(math.pi * min(t + .25, 1))) * (.8 if h < 5 else 1); d = hd * math.cos(el) + ax * math.sin(el); f = ax * math.cos(el) - hd * math.sin(el); dry = t > .9; cell = C_('PalmLeaf')[3 if dry else rng.randint(3)]; G.rest.card('Plants_PalmLeaf@leaf', cell, top + ax * .05 + hd * .06, d, f, (L * .33, L), .30 + .22 * t, unit(hd * .5 + Z), .55, lerp(1., .72, t) * rnd(.88, 1.05), 7, .32, sink=.0)
        if n == 3:
            for i in range(26): a = i * 2.4; hd = np.array([math.cos(a), math.sin(a), 0]); G.rest.card('Plants_PalmLeaf@leaf', C_('PalmLeaf')[3], top - Z * rnd(.0, .9) + hd * .14, -Z * 1. + hd * rnd(.18, .4), hd, (.55, rnd(1.1, 1.7)), -.04, hd, .6, rnd(.55, .8), 2, .2) # a skirt of dead leaves
        G.trunk.tube([top - ax * .25, top, top + ax * .25], [r * .7, r * .85, r * .3], 'BarkPalm', 8, color=.7)
        if n in (1, 2, 4):
            for i in range(6): a = i * 1.1; q = top + np.array([math.cos(a) * .2, math.sin(a) * .2, -.12 - .07 * (i % 2)]); o = lathe([(0, -.12), (.07, -.10), (.105, -.02), (.09, .07), (.04, .12), (0, .13)], 8, q, (rnd(-20, 20), rnd(-20, 20), 0), 'BarkPalm', name='nut'); G.trunk.take(o, color=.8)
    finish('Palm', n, G, '@leaf')
def SwampTree(n):
    G = Grown(); bark = 'BarkDead'
    if n == 1: c = Crown(ring(7, 2.6, 6.6, 1.2, .8, .2) + [(0, 0, 8, 1.4, .8)]); path = [(0, 0, 1.0), (.2, .1, 2.6), (-.15, 0, 4.4), (.1, 0, 7)]; r = .33; rt = 9
    if n == 2: c = Crown([(2.6, 0, 6.2, 1.3, .8), (3.6, .8, 5.2, 1.1, .6), (1.6, -1.3, 6.4, 1.2, .8), (.4, 1.3, 5.8, 1.1, .7), (4.0, -.9, 5.6, 1.0, .5)]); path = [(0, 0, .9), (.5, .1, 2.2), (1.4, 0, 4.0), (2.4, 0, 5.8)]; r = .36; rt = 8
    if n == 3: c = Crown(ring(6, 3.2, 5.4, 1.2, .6, .5) + ring(3, 1.4, 6.6, 1.1, .6, 0)); path = [(0, 0, 1.3), (-.1, .1, 2.4), (.15, 0, 3.6), (0, 0, 5.4)]; r = .50; rt = 12
    if n == 4: c = Crown([(-.6, .2, 5.0, .8, .6), (.7, -.4, 4.4, .8, .5), (0, .8, 3.9, .7, .5)]); path = [(0, 0, .7), (.15, 0, 1.8), (-.1, .1, 3), (0, 0, 4.6)]; r = .17; rt = 6
    T = skeleton(G, c, path, r, bark, 260 if n != 4 else 120, .28, .5, lambda a, l, p: 1 + .10 * np.sin(3 * a + p[2]) + .05 * np.sin(5 * a - p[2] * 2) + .12 * math.exp(-l / .4), .012, wild=.38, up=.0, start=.35, tip=.010, power=2.1); z0 = path[0][2]
    for i in range(rt): # roots like stilts
        a = i / rt * math.tau + rnd(-.2, .2); d = np.array([math.cos(a), math.sin(a), 0]); s = np.array([-d[1], d[0], 0]); R = rnd(1.5, 2.6) * (r / .4) ** .5; w = r * rnd(.26, .45); q = z0 + rnd(.0, .8); p0 = A3(T.P[min(int((q - z0) / .28), 4)]); P = curve([p0, p0 + d * r * .9 - Z * .08, p0 * [1, 1, 0] + d * R * .55 + Z * z0 * rnd(.45, .75) + s * rnd(-.2, .2), p0 * [1, 1, 0] + d * R * .85 + Z * .15 + s * rnd(-.3, .3), p0 * [1, 1, 0] + d * R - Z * .3 + s * rnd(-.35, .35)], 3); G.trunk.tube(P, np.linspace(w * 1.15, w * .55, len(P)), bark, 7, lambda a, l, p: 1 + .12 * np.sin(2 * a + l * 4)); G.far.tube([P[0], P[5], P[-1]], [w, w * .8, w * .5], bark, 3)
        if i % 3 == 0: j = P[6]; G.trunk.tube(curve([j, A3(j) + s * .25 + d * .2 - Z * .1, A3(j) * [1, 1, 0] + s * .5 + d * .35 - Z * .3], 3), np.linspace(w * .6, w * .35, 7), bark, 5)
    if rt: G.trunk.tube([A3(path[0]) - Z * .5, A3(path[0]) + Z * .1], [r * .45, r * 1.05], bark, 10)
    S = sites(T, 170 if n != 4 else 80, .03)
    for p, d in S[:120 if n != 4 else 55]: G.rest.card('Plants_Bare', C_('Bare')[2 + rng.randint(2)], p, d + rng.normal(size=3) * .3, rng.normal(size=3), rnd(.7, 1.1), .1, unit(p - c.mid), .4, rnd(.7, 1), sink=.03)
    A = [i for i in range(len(T.P)) if T.r[i] < .11 and T.par[i] >= 0 and T.P[i][2] > 2.2]
    for i in rng.permutation(A)[:[190, 170, 230, 80][n - 1]]: p = T.P[i]; L = rnd(.5, 2.1) * min(p[2] / 5, 1); a = rnd(0, 6.3); G.rest.card('Plants_Bare', C_('Bare')[rng.randint(2)], p + Z * .03, -Z + rng.normal(size=3) * .05, (math.cos(a), math.sin(a), .1), (L * rnd(.26, .36), L), rnd(-.05, .05), unit(p - c.mid) + Z * .6, .85, rnd(.75, 1.05), 2)
    finish('SwampTree', n, G)
def DeadTree(n):
    G = Grown(); bark = 'BarkDead'
    if n == 1: c = Crown(ring(6, 2.2, 5.6, 1.1, .9, .2) + [(0, 0, 7.4, 1.2, 1.0)]); path = [(0, 0, -.15), (.15, 0, 1.6), (-.2, .1, 3.4), (.15, 0, 6.6)]; r = .30; N = 130
    if n == 2: c = Crown([(-1.4, .2, 4.8, 1.0, .8), (-2.2, .3, 4.0, .9, .6), (.7, .5, 5., .8, .6)]); path = [(0, 0, -.15), (.1, 0, 1.4), (-.1, .05, 2.8), (0, 0, 4.3)]; r = .45; N = 60
    if n == 3: c = Crown([(2.0, 0, 5.6, 1.1, .8), (3.0, .5, 4.7, 1.0, .6), (1.2, -.9, 5.8, .9, .7), (.6, .9, 5., .8, .6)]); path = [(0, 0, -.15), (.4, 0, 1.4), (1.1, .1, 3.2), (1.8, 0, 5.2)]; r = .28; N = 95
    if n == 4: c = Crown([(0, 0, 3.9, .7, .8), (.5, .3, 3., .7, .6), (-.5, -.3, 3.2, .7, .6)]); path = [(0, 0, -.1), (.08, 0, 1), (-.08, .05, 2.2), (.05, 0, 3.8)]; r = .11; N = 60
    T = skeleton(G, c, path, r, bark, [240, 110, 180, 120][n - 1], .24, .45, flare(5, .32, .9, .6, lump=.10), .010, wild=.42, up=.02, start=.4, tip=.009, power=2.0)
    if n == 2: stump(G.trunk, (0, 0, 4.1), (.1, .05, 1), .27, .7, bark, 11); stump(G.trunk, (.05, 0, 2.2), (.9, -.4, .5), .15, .7, bark)
    if n in (1, 3): stump(G.trunk, T.P[9], (-.7, -.6, .5), r * .42, .6, bark); stump(G.trunk, T.P[14], (.2, 1, .4), r * .32, .45, bark)
    for i in range(6 if n != 4 else 4): # roots on the ground
        a = i * 1.1 + rnd(0, .4); d = np.array([math.cos(a), math.sin(a), 0]); s = np.array([-d[1], d[0], 0]); R = r * rnd(3.6, 5.6); G.trunk.tube(curve([d * r * .7 + Z * r * .8, d * r * 1.7 + Z * r * .28, d * R * .7 + s * rnd(-.2, .2) + Z * r * .1, d * R + s * rnd(-.4, .4) - Z * .08], 3), np.linspace(r * .42, r * .1, 10), bark, 6)
    for p, d in sites(T, N, .03): G.rest.card('Plants_Bare', C_('Bare')[2 + rng.randint(2)], p, d + rng.normal(size=3) * .25, rng.normal(size=3), rnd(.7, 1.15) * (.8 if n == 4 else 1), .1, unit(p - c.mid), .3, rnd(.8, 1), sink=.03)
    finish('DeadTree', n, G)
def cap(B, at, r, h, under=.25, tilt=(0, 0), top=0, slot='@cap', lip=.12, wave=.04, seg=26, bell=1., tone=1., skin_=(1, 1, 1)):
    """The hat of a mushroom: its skin from above, gills from below. at = where the stem meets it."""
    cu, cv = [(.25, .25), (.75, .25), (.25, .75)][top]; ph = rnd(0, 9); r3 = np.array(Euler((math.radians(tilt[0]), math.radians(tilt[1]), rnd(0, 6))).to_matrix()); at = A3(at); wv = lambda b: 1 + wave * np.sin(b * math.tau * 3 + ph) + wave * .7 * np.sin(b * math.tau * 5 + ph * 2)
    def skin(a, b): R = np.sin(np.minimum(a * 1.12, 1) * math.pi / 2) ** bell * r * np.where(a > .92, 1 - (a - .92) * .5, 1) * lerp(1, wv(b), a); zz = h * np.cos(a * math.pi / 2 * 1.02) ** .9 * np.ones_like(b) if False else h * (1 - a ** 2.1) - lip * r * np.maximum(a - .85, 0) / .15 * 1.; return np.stack([R * np.cos(b * math.tau), R * np.sin(b * math.tau), zz], -1) @ r3.T + at
    def gill(a, b): R = r * .955 * lerp(1, wv(b), 1) * (1 - a * .92); zz = -lip * r * .95 + under * r * np.sin(a * math.pi / 2) ** .7; return np.stack([R * np.cos(b * math.tau), R * np.sin(b * math.tau), zz * np.ones_like(b)], -1) @ r3.T + at
    q = max(int(seg * .34), 4); B.patch('Plants_Mushroom' + slot, skin, q, seg, lambda a, b: (cu + .243 * a * np.cos(b * math.tau), cv + .243 * a * np.sin(b * math.tau)), (lambda a, b: tone * (.86 + .14 * (1 - a ** 4)), skin_)); B.patch('Plants_Mushroom', gill, max(q // 2, 2), seg, lambda a, b: (.25 + .243 * (1 - a) * np.cos(b * math.tau), .75 + .243 * (1 - a) * np.sin(b * math.tau)), lambda a, b: tone * (.80 - .35 * a))
def stem(B, pts, radii, sides=12, ringat=None, tone=1.):
    n = len(pts); P = A3(pts); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); T = Build(); T.tube(P, radii, 'x', sides); v, nn, u, c, f = Build.flat(T.M['x']); k = sides + 1; j = np.tile(np.arange(k), n) / sides; t = np.repeat(L / L[-1], k); U = np.stack([.505 + .49 * np.abs(((j + .25) % 1) * 2 - 1), .505 + .49 * t], 1); B.put('Plants_Mushroom', v, nn, U, f, tone * (.7 + .3 * smooth(np.repeat(L, k), 0, L[-1] * .3)) * (1 - .3 * smooth(t, .8, 1)))
    if ringat: # a torn skirt
        i = int(ringat * (n - 1)); p, r = P[i], radii[i]; B.patch('Plants_Mushroom', lambda a, b: (p[0] + r * (.9 + a * (.9 + .1 * np.sin(b * 31))) * np.cos(b * math.tau), p[1] + r * (.9 + a * (.9 + .1 * np.sin(b * 31))) * np.sin(b * math.tau), p[2] - r * a * a * 1.1 + .04 * r * np.sin(b * 25) * a), 3, sides * 2, lambda a, b: (.505 + .49 * b, .505 + .3 * a), tone * .95)
SKINS = {0: (.62, .42, .24), 1: (.55, .34, .18), 2: (.80, .52, .22), 3: (.52, .42, .66), 4: (.42, .26, .16), 5: (.75, .66, .50)}
def GiantMushroom(n):
    G = Grown(); B = G.trunk
    def one(x, y, H, R, h, bend=.0, top=0, sr=.16, far_=True, bell=1., rg=.72):
        a = rnd(0, 6.3); d = np.array([math.cos(a), math.sin(a), 0]) * bend; s = np.linspace(0, 1, 9); P = np.stack([x + d[0] * np.sin(s * 2.4), y + d[1] * np.sin(s * 2.4), -.06 + s * (H - h * .75)], 1); w = R * sr * (1.25 - .55 * s + .9 * np.exp(-s * 9)); seg = 30 if R > .7 else 18 if R > .3 else 12; stem(B, P, w, 14 if R > .7 else 8, rg); til = (rnd(-9, 9), rnd(-9, 9)); cap(B, P[-1], R, h, .28, til, top, seg=seg, bell=bell, skin_=SKINS[n] if top else (1, 1, 1))
        if far_: stem(G.far, P[::4], w[::4], 5); cap(G.far, P[-1], R, h, .28, til, top, seg=8, bell=bell, skin_=SKINS[n] if top else (1, 1, 1))
    if n == 1: one(0, 0, 4.3, 1.75, 1.1, .16); one(1.15, -.5, 1.5, .55, .4, .1); one(-.8, -.75, .95, .36, .3, .06); one(-1.1, .4, .6, .24, .2, .04, far_=False)
    if n == 2: one(0, 0, 3.2, 2.0, .55, .10, 1, .13); one(-.15, .1, 2.0, .0001, .1) if False else None; one(1.0, .5, 1.9, .95, .3, .1, 1); one(-1.2, -.3, 1.2, .62, .22, .08, 1); one(.5, -1.1, .7, .36, .13, .05, 1, far_=False)
    if n == 3: one(0, 0, 4.9, .95, 1.75, .3, 1, .24, bell=.75, rg=None); one(.85, .35, 3.1, .62, 1.15, .2, 1, .24, bell=.75, rg=None); one(-.8, .15, 2.2, .45, .85, .15, 1, .24, bell=.75, rg=None); one(.2, -.9, 1.3, .3, .55, .08, 1, .24, bell=.75, rg=None, far_=False)
    if n == 4: # several hats on one stem
        P = curve([(0, 0, -.06), (.15, 0, .9), (-.1, .1, 1.9), (.1, 0, 2.7)], 4); w = np.linspace(.42, .2, len(P)) + .25 * np.exp(-np.arange(len(P)) * .8); stem(B, P, w, 14); stem(G.far, P[::4], w[::4], 6)
        for i, (z, R) in enumerate(((.75, .75), (1.25, .95), (1.8, .8), (2.75, 1.25))):
            a = i * 2.3; d = np.array([math.cos(a), math.sin(a), 0]) * (.62 if i < 3 else 0) * R; q = A3(P[min(int(z / 2.75 * (len(P) - 1)), len(P) - 1)]); e = q + d + Z * .12 * (i < 3)
            if i < 3: stem(B, curve([q - Z * .15, q + d * .6 - Z * .06, e], 3), np.linspace(.17, .11, 7), 9)
            cap(B, e, R, .42 * R, .26, (rnd(-7, 7), rnd(-7, 7)), 0, seg=26); cap(G.far, e, R, .42 * R, .26, (0, 0), 0, seg=8)
    finish('GiantMushroom', n, G, planes=False)

if __name__ == '__main__':
    todo = ARGS or KINDS + ['far']
    for a in todo:
        if a == 'far': reset(); far(); continue
        k, _, v = a.partition('_')
        for n in ([int(v)] if v else (1, 2, 3, 4)): reset(seed=100 * n + KINDS.index(k) * 7 + 3); globals()[k](n)
