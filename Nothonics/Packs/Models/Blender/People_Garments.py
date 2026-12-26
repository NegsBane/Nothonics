"""People: garments for M and F. bl.sh People_Garments.py TunicM_1 Robe … (beginnings of names).
A garment has the nodes Garment (@main, @trim), Belt and, where skin shows at the neck, Neck: so the game always leaves out BodyTorso.
Parts.json says for each part what it covers (see note())."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleCloth import *
import tempfile, time

def note(name, **k):
    """Writes down for the game what a part covers: hides (nodes of bodies), hair ('all', 'top' or nothing), feet …"""
    f = os.path.join(ASSETS, 'Models', 'People', 'Parts.json'); lock = os.path.join(tempfile.gettempdir(), 'nt-people-note')
    for _ in range(200): # several scripts may write at once
        try: os.mkdir(lock); break
        except OSError: time.sleep(.05)
    d = json.load(open(f)) if os.path.exists(f) else {}; d[name] = k; json.dump(dict(sorted(d.items())), open(f, 'w'), indent=0); os.rmdir(lock)
def collar(a=.074, b=.082, c=.072, y=-.020, z=1.477, v=0., slit=0., wide=.5):
    """The opening for the neck: what is outside is kept. v: how deep a V goes down in front; slit: a narrow cut."""
    def f(R):
        x, y_, z_ = R.T; d = np.maximum((np.sqrt((x / (a + .004)) ** 2 + ((y_ - y) / (b + .004)) ** 2) - 1) * .07, z - c + .068 * smooth(-y_, .0, .07) - z_) # a round cut around the neck
        if v: g = np.where(y_ > 0, np.maximum(np.abs(x) - np.maximum(z_ - (1.465 - v), 0) * wide, (1.465 - v) - z_), 1.); d = np.minimum(d, g)
        if slit: d = np.minimum(d, np.where(y_ > 0, np.maximum(np.abs(x) - .004 - .05 * np.maximum(z_ - (1.465 - slit), 0), (1.465 - slit) - z_), 1.))
        return d
    return f
def hem(z, wave=.006, seed=0, slit=None):
    """Cloth ends at this height, not quite evenly. slit: (half width at the hem, height) at both sides."""
    def f(R):
        d = R[:, 2] - z - wave * noise(R * 7 + seed, seed)
        if slit: d = np.minimum(d, np.where(np.abs(R[:, 0]) > .1, np.abs(R[:, 1]) - slit[0] * np.clip((z + slit[1] - R[:, 2]) / slit[1], 0, 1) - .001 * (R[:, 2] < z + slit[1]), 1.))
        return d
    return f
def cuff(l, seed=0): return lambda R: l - arm_length(R) + .003 * noise(R * 20 + seed, 3)
def both(*fs): return lambda R: np.minimum.reduce([f(R) for f in fs])
def minus(f, by=0.): return lambda R: by - f(R)

# How the sleeves are, for the game: bracers and gauntlets fit over 'long' ones and on bare arms ('elbow', 'none'), not over 'wide' ones.
SLEEVES = {'Tunic': ('long', 'wide', 'wide', 'elbow'), 'Robe': ('wide',) * 4, 'Dress': ('long', 'none', 'long', 'wide'), 'Armor': ('long',) * 4, 'Furs': ('none',) * 4, 'Shroud': ('wide', 'elbow', 'wide', 'wide'), 'Apron': ('elbow', 'wide', 'wide', 'elbow'), 'Vest': ('wide',) * 4, 'Coat': ('wide',) * 4}
class Suit:
    def __init__(s, name, sex): reset(abs(hash_(name)) % 9999); s.name, s.sex, s.F = name, sex, sex == 'F'; s.main, s.belts, s.other, s.layers = [], [], [], []; s.B = body(sex); s.covers = ['BodyTorso']
    def form(s, ease=.012, extra=None, k=.03):
        """The body with room in the clothes, together with skirt and sleeves."""
        e = ease if callable(ease) else (lambda P: ease)
        def F(P):
            d = s.B(P) - e(P) * (1 - .45 * smooth(P[:, 2], 1.36, 1.43)) # narrower on the shoulders
            if extra: d = smin(d, extra(P), k)
            return d
        return F
    def hang(s, F, clips, over=True, **k): p = hang(F, s.sex, clips=clips, **k); return p.over(s.layers) if over and s.layers else p
    def add(s, piece, material, tris, name='Garment', **k): s.layers.append(piece.copy()); s.main.append(piece.mesh(name, material, int(tris * .8), **k)); return s.main[-1]
    def band(s, piece, f, material, tris, out=.0024, thick=.003, under=.007, W=None):
        """A border sewn on where f > 0; the cloth below it is taken away."""
        b = piece.copy(); b.cut(f); piece.cut(minus(f, under)); b.puff(out); s.main.append(b.mesh('band', material, int(tris * .6), thick=thick, depth=0., W=W)); return b
    def neckskin(s, opening, more=.02):
        """What the opening shows of chest and neck."""
        h = surface(s.B, (-.26, -.17, 1.12), (.26, .19, 1.58), .010); h = trim_to(h, lambda P: -neck_line(P, -.012), lambda P: more - opening(P)); l = low(h, 420, name='Neck'); bpy.data.objects.remove(h); set_normals(l, s.B.grad(co(l), .003)); l.data.materials.append(mat('Skin@skin')); wrap_uv(l); skin(l); s.other.append(l); return l
    def small(s, objs, joint=None, W=None, to='main'): o = finish(objs, joint, W); getattr(s, to).append(o); return o
    def belt(s, piece, z=1.05, wide=.045, material='Leather', metal='Brass', kind=0, tilt=0., sag=0., tail=.16, pouches=(), out=.003, studs=0):
        P, N = around(piece, z, wide, out, 44, tilt, sag); o = [ribbon(P, N, wide, material, 'belt', .005, closed=True)]; i = 0; f = P[i]; n = N[i]; o += buckle(f, n, wide * 1.15, wide * 1.3, metal, kind=kind)
        if tail: # the end goes through the buckle and hangs down
            Q = [P[2] + N[2] * .007, P[1] + N[1] * .009, f + n * .006, P[-1] + N[-1] * .008, P[-2] + N[-2] * .009, P[-3] + N[-3] * .010]; D = P[-3] + N[-3] * .012; Q += [D + [-.010, 0, -.012], D + [-.016, .003, -.05], D + [-.018, .004, -.05 - tail * .5], D + [-.017, .002, -.05 - tail]]; o.append(ribbon(np.array(Q), np.array([N[2], N[1], n, N[-1], N[-2], N[-3], N[-3], N[-3], N[-3], N[-3]]), [wide * .74] * 9 + [wide * .3], material, 'end', .003))
        for k in range(studs): j = int(4 + k * (len(P) - 7) / max(studs, 1)); o.append(nail(P[j] + N[j] * .005, N[j], .006, metal))
        for a, size, m, sd in pouches: j = int(round(a / 360 * len(P))) % len(P); o += pouch(P[j] + N[j] * .004 + [0, 0, wide * .35], N[j], size, m, sd)
        s.belts.append(finish(o, W=belt_weights)); return P, N
    def done(s, hides=(), **k):
        kind, n = s.name.split('_')
        if kind[:-1] in SLEEVES: k['sleeves'] = SLEEVES[kind[:-1]][int(n) - 1]
        objs = [join(s.main, 'Garment')] + ([join(s.belts, 'Belt')] if s.belts else []) + s.other; ship(s.name, objs, budget=k.pop('budget', 4600), floor=.42, reach=.12, others=k.pop('others', ())); note(s.name, hides=sorted(set(s.covers) | set(hides)), **k)
def hash_(t): return int.from_bytes(t.encode()[-6:], 'big')
def belt_weights(P):
    """Belts and what hangs from them move with the hips, their hanging ends a little with the legs."""
    W = np.zeros((len(P), 17)); sp = smooth(P[:, 2], 1.0, 1.12) * .5; low_ = smooth(-P[:, 2], -.98, -.80) * .45; r = smooth(P[:, 0], -.08, .08); W[:, 0] = 1 - sp - low_; W[:, 1] = sp; W[:, JOINTS.index('thigh.r')] = low_ * r; W[:, JOINTS.index('thigh.l')] = low_ * (1 - r); return W
def pinned(*zs, wide=.014, cuffs=None, more=None):
    """Holds cloth at the heights of belts and at tight cuffs."""
    def f(R):
        p = np.zeros(len(R)); a = arm_length(R)
        for z in zs: p = np.maximum(p, smooth(np.abs(R[:, 2] - z), wide * 1.6, wide) * (a < 0))
        if cuffs: p = np.maximum(p, smooth(np.abs(a - cuffs), .02, .012))
        return np.maximum(p, more(R)) if more else p
    return f

# ---------------------------------------------------------------- tunics
def Tunic(name, sex, n):
    s = Suit(name, sex); F = s.F; hip = .172 if F else .170; wa = 1.075 if F else 1.055
    if n == 1: # long sleeves, a border around neck and hem, a belt
        c = Clay(); z = .66 if F else .72; skirt(c, [(z - .03, .235, .200), (.95, hip + .012, .130), (1.09, .140 if not F else .118, .100 if not F else .088)], 9, .085, seed=2); sleeve(c, (.066, .055, .054, .043)); op = collar(v=.075)
        p = s.hang(s.form(lambda P: .013 + .006 * smooth(P[:, 2], 1.12, 1.25), c), [hem(z), cuff(.525), op], pins=pinned(wa, cuffs=.51), shrink=-.045)
        s.band(p, lambda R: .020 - op(R), 'Cloth@trim', 260); s.band(p, lambda R: z + .036 - R[:, 2], 'Cloth@trim', 420); s.band(p, lambda R: arm_length(R) - .492, 'Cloth@trim', 200); s.add(p, 'Cloth@main', 2700); s.neckskin(op); s.belt(p, wa, .042, 'Leather@belt', pouches=[(75, (.085, .045, .095), 'LeatherDark', 1)])
    if n == 2: # short sleeves over a linen shirt, laced at the neck, slit at the sides
        c = Clay(); z = .74 if F else .79; skirt(c, [(z - .03, .222, .180), (.95, hip + .012, .130), (1.09, .142 if not F else .120, .102 if not F else .090)], 7, .07, seed=5); sleeve(c, (.074, .072, None, None)); op = collar(.084, .088, .078, slit=.12)
        c2 = Clay(); sleeve(c2, (.060, .056, .060, .046)); q = s.hang(s.form(.0085, c2), [lambda R: np.maximum(R[:, 2] - 1.30, arm_length(R) - .06), cuff(.52), collar(.066, .074, .066, v=.05, wide=.35)], pins=pinned(1.33, wide=.03, cuffs=.505), shrink=-.09, keep=.003); q.cut(lambda R: np.maximum(arm_length(R) - .10, np.where(np.abs(R[:, 0]) < .10, R[:, 2] - 1.325, R[:, 2] - 1.42))); s.band(q, lambda R: arm_length(R) - .496, 'Linen', 160, .002); s.add(q, 'Linen', 1100)
        p = s.hang(s.form(lambda P: .018 + .004 * smooth(P[:, 2], 1.12, 1.25), c), [hem(z, slit=(.04, .13)), cuff(.215), op], pins=pinned(wa), shrink=-.04, keep=.011)
        s.band(p, lambda R: arm_length(R) - .188, 'Cloth@trim', 170); s.add(p, 'Wool@main', 2100); s.neckskin(collar(.066, .074, .066, v=.05, wide=.35)); lace(s, p, 1.465, .11); s.belt(p, wa, .036, 'LeatherDark@belt', 'Iron', kind=1, sag=.02, pouches=[(-70, (.075, .04, .085), 'Leather', 2), (62, (.06, .035, .07), 'LeatherDark', 5)])
    if n == 3: # knee length, wide sleeves, a rich border down the front, a sash
        c = Clay(); z = .50; skirt(c, [(z - .03, .270, .225), (.75, .215, .165), (.95, hip + .010, .130), (1.09, .138 if not F else .116, .100 if not F else .088)], 11, .08, seed=8); sleeve(c, (.068, .064, .068, .085), drop=.05); op = collar(.078, .084, .074, v=.05, wide=.7); front = lambda R: np.where(R[:, 1] > .02, .030 - np.abs(R[:, 0]), -1.)
        p = s.hang(s.form(.014, c), [hem(z), cuff(.505), op], pins=pinned(wa + .02), shrink=-.03)
        s.band(p, lambda R: .022 - op(R), 'Cloth@trim', 240); s.band(p, lambda R: z + .062 - R[:, 2], 'Cloth@trim', 480); s.band(p, lambda R: arm_length(R) - .455, 'Cloth@trim', 260); s.band(p, both(front, lambda R: wa - R[:, 2]), 'Cloth@trim', 140); s.add(p, 'Cloth@main', 2700); s.neckskin(op); s.belts.append(finish(sash(p, wa + .02, .068, 'Cloth@belt', .34, .06, 1), W=belt_weights))
    if n == 4: # a rough one: patched, no sleeves worth the name, a rope for a belt
        c = Clay(); z = .70 if F else .76; skirt(c, [(z - .03, .230, .195), (.95, hip + .015, .134), (1.09, .150 if not F else .126, .108 if not F else .094)], 8, .09, seed=11); sleeve(c, (.066, .058, .056, .050)); op = collar(.080, .086, .076, v=.10, wide=.42)
        p = s.hang(s.form(.017, c), [lambda R: R[:, 2] - z - .022 * fbm(R * 11, 3, 4), lambda R: .37 - arm_length(R) + .012 * noise(R * 24, 6), op], pins=pinned(wa - .01, cuffs=.36), shrink=-.06, keep=.008)
        for i, (x, zz, w, h, m) in enumerate(((.07, .86, .045, .05, 'Canvas'), (-.09, 1.26, .035, .04, 'Wool@trim'), (.12, 1.22, .04, .032, 'LinenDirty'))): s.patch(p, x, zz, w, h, m, i)
        s.band(p, lambda R: arm_length(R) - .335, 'Linen', 200, .004); s.add(p, 'Wool@main', 2600); s.neckskin(op); P, N = around(p, wa - .01, .02, .005, 60); o = rope(P, N); s.belts.append(finish(o, W=belt_weights))
    s.done(['BodyArms'] if n != 4 else [])
def patch(s, p, x, z, w, h, material, seed):
    """A square of other cloth, sewn on by hand."""
    q = p.copy(); q.cut(lambda R: np.where((R[:, 1] > 0) & (arm_length(R) < 0), np.minimum(w - np.abs(R[:, 0] - x + .2 * (R[:, 2] - z)), h - np.abs(R[:, 2] - z)) + .002 * noise(R * 60, seed), -1.)); q.puff(.0022); s.main.append(q.mesh('patch', material, 60, thick=.002, depth=.005))
    for ring, cl in loops_of(q.V, q.T)[:1]: P = q.V[ring]; o = stitches(np.concatenate([P, P[:1]]), q.normals()[ring], 'Linen', .017, .009, .0013); s.small([place(k) for k in o])
Suit.patch = patch
def lace(s, p, z0, deep, material='Leather', holes=4, wide=.016):
    """Crossed cords over a slit at the neck."""
    k = nearest_points(np.array([[a * wide, .3, z0 - .012 - deep * (i + .4) / holes] for i in range(holes) for a in (-1, 1)]) * [1, 0, 1], p.V * [1, 0, 1] + np.where(p.V[:, 1:2] > 0, 0, 9)); Q = p.V[k] + [0, .003, 0]; o = []
    for i in range(holes - 1): o += [tube([list(Q[2 * i + a]), list((Q[2 * i + a] + Q[2 * i + 3 - a]) / 2 + [0, .003 + .002 * a, 0]), list(Q[2 * i + 3 - a])], .0019, 4, material, 'lace') for a in (0, 1)]
    for a in (0, 1): e = Q[a]; o.append(tube(curve([e, e + [(2 * a - 1) * .012, .006, -.02], e + [(2 * a - 1) * .016, .002, -.07 - .02 * a]], 3), .0019, 4, material, 'lace'))
    s.small(o)
def rope(P, N, r=.0075, material='Rope', ends=.26, knot=True, at_=1, twist=26):
    """Two strands around the waist, a knot and two ends."""
    n = len(P); up = np.array([0, 0, 1.]); o = []
    for k in (0, 1): a = np.arange(n) / n * math.tau * twist + k * math.pi; o.append(tube([list(q) for q in P + (N * np.cos(a)[:, None] + up * np.sin(a)[:, None]) * r * .62 + N * r], r * .68, 5, material, 'rope', closed=True))
    f = P[at_] + N[at_] * r * 1.6
    if knot: o.append(tube([list(f + np.array(q) * r) for q in ((-2.2, .4, -1.4), (-.8, 1.4, 1.6), (1.4, 1.2, 1.2), (1.6, 1.8, -1.), (-.6, 2.2, -1.2), (-1.4, 1.4, .8), (.6, .6, 1.8))], r * .95, 6, material, 'knot'))
    for s_, l in ((-1, ends), (1, ends * .8)):
        if not ends: break
        Q = curve([f, f + [s_ * .012, .012, -.03], f + [s_ * .020, .010, -l * .5], f + [s_ * .024, .002, -l]], 5); o += [tube(Q, r * .95, 6, material, 'end'), lathe([(r * .9, .012), (r * 1.7, .004), (r * 1.5, -.012), (r * 1.2, -.02), (0, -.022)], 7, at=tuple(Q[-1]), mat=material, name='tassel')]
    return o


# ---------------------------------------------------------------- shared parts of clothes
def pits(R): return np.where(np.abs(R[:, 0]) > .13, R[:, 2] - 1.25, -1.)
def shirt(s, opening, to=.52, r=(.060, .056, .060, .046), material='Linen', below=1.40, tris=1100, inner=.02, cuffs=True, band=None, ease=.0085, shrink=-.09):
    """What is seen of a shirt below something else: sleeves, and the breast around an opening."""
    c = Clay(); sleeve(c, r); q = s.hang(s.form(ease, c), [lambda R: np.maximum(R[:, 2] - 1.24, arm_length(R) - .06), cuff(to), opening], pins=pinned(1.27, wide=.03, cuffs=to - .015), shrink=shrink, keep=.003, over=False); q.cut(lambda R: np.maximum(arm_length(R) - inner, np.where(np.abs(R[:, 0]) < .13, R[:, 2] - below, pits(R) if inner < .1 else -1.))) # the shoulders stay: big holes for the arms and gaps in armor show them
    if cuffs: s.band(q, lambda R: arm_length(R) - (to - .026), band or material, 160, .002)
    return s.add(q, material, tris)
def cowl(s, material='Wool@main', big_=1., y=-.118):
    """A hood that lies on the shoulders."""
    c = Clay(); k = 1.06 if not s.F else .96
    c.line([(0, .078 * k, 1.418), (.052 * k, .062 * k, 1.440), (.092 * k, .008, 1.478), (.078 * k, -.062, 1.500), (0, -.092, 1.500)], [.020, .021, .023, .026, .030], .012, 5); c.egg((0, y, 1.425), (.084 * big_, .040 * big_, .078 * big_), .035); c.egg((0, y - .006, 1.345), (.034 * big_, .024, .050 * big_), .035); c.egg((0, -.090, 1.492), (.050, .030, .022), .018, cut=True)
    f = lambda P: np.minimum.reduce([smin(c(P), 9 + 0 * P[:, 0], .01)]) - .0045 * np.sin(np.arctan2(P[:, 0], P[:, 1] + .02) * 7 + P[:, 2] * 90) * smooth(np.abs(P[:, 0]), .0, .04) - .003 * fbm(P * 24, 2, 7); o = surface(f, (-.17, -.24, 1.24), (.17, .16, 1.58), .0065, 'cowl'); l = low(o, 900, name='cowl'); bpy.data.objects.remove(o); l.data.materials.append(mat(material)); s.main.append(skin(wrap_uv(l), joints=['chest', 'neck', 'spine'])); return l
def buttons(s, p, x, z0, z1, n, material='Brass', r=.0075, side=1):
    zs = np.linspace(z0, z1, n); k = nearest_points(np.stack([np.full(n, x), np.full(n, .3), zs], 1) * [1, 0, 1], p.V * [1, 0, 1] + np.where(p.V[:, 1:2] > 0, 0, 9)); N = p.normals()[k]; s.small([nail(tuple(p.V[i] + N[j] * .0035), tuple(N[j]), r, material) for j, i in enumerate(k)])
def front(R): return np.where(R[:, 1] > .0, np.abs(R[:, 0]), 1.)
def trunk(P):
    """For stiff things on the trunk."""
    W = np.zeros((len(P), 17)); c = smooth(P[:, 2], 1.12, 1.27); h = smooth(-P[:, 2], -1.10, -1.0); W[:, 2] = c; W[:, 0] = h; W[:, 1] = np.maximum(0, 1 - c - h); return W / W.sum(1, keepdims=True)
def tie_on(s, objs, W=trunk, to='main'): o = join(objs); getattr(s, to).append(skin(o, W=W(co(o)), soften_=1))
TORSO = ((-.34, -.27, .70), (.34, .30, 1.58))

# ---------------------------------------------------------------- robes and dresses
def long_skirt(c, F, z, wide=.30, n=13, d=.075, seed=0, slim=0., back=.02): skirt(c, [(z - .02, wide, wide * .88), (.55, wide * .80, wide * .68), (.92, .182 if F else .180, .142), (1.09, (.120 if F else .144) - slim, (.090 if F else .104) - slim)], n, d, seed=seed, back=back)
def Robe(name, sex, n):
    s = Suit(name, sex); F = s.F; z = .055; wa = 1.075
    if n == 1: # wide sleeves, a band down the front, a sash
        c = Clay(); long_skirt(c, F, z, .305, 13, .075, 1); sleeve(c, (.070, .066, .070, .098), drop=.09); op = collar(.080, .086, .075, v=.10, wide=.42); p = s.hang(s.form(.0145, c), [hem(z, .010), cuff(.485), op], pins=pinned(wa), shrink=-.03, lo=.0, h=.0125)
        s.band(p, lambda R: np.maximum(.024 - op(R), np.where((R[:, 1] > .0) & (R[:, 2] < 1.40), .031 - np.abs(R[:, 0]), -1.)), 'Cloth@trim', 620); s.band(p, lambda R: z + .055 - R[:, 2], 'Cloth@trim', 420); s.band(p, lambda R: arm_length(R) - .445, 'Cloth@trim', 260); s.add(p, 'Cloth@main', 3000, depth=.10); s.neckskin(op); s.belts.append(finish(sash(p, wa, .062, 'Cloth@belt', .42, .05, 2), W=belt_weights))
    if n == 2: # open in front over a pale robe, turned-back sleeves
        c = Clay(); long_skirt(c, F, z + .02, .245, 11, .06, 4, .002, 0.); sleeve(c, (.058, .054, .054, .046)); op = collar(.070, .078, .070, v=.045, wide=.4); q = s.hang(s.form(.009, c), [hem(z + .02), cuff(.525), op], pins=pinned(wa, cuffs=.51), shrink=-.05, lo=.0, h=.0125, keep=.003); inner = q.copy(); q.cut(lambda R: np.maximum(np.where(R[:, 1] > .01, .075 + .10 * smooth(-R[:, 2], -1.0, -.1) - np.abs(R[:, 0]), -1.), arm_length(R) - .36)); s.band(q, lambda R: z + .055 - R[:, 2], 'Cloth@trim', 160); s.add(q, 'Linen', 1300, depth=.03)
        c = Clay(); long_skirt(c, F, z, .315, 14, .07, 7); sleeve(c, (.074, .070, .078, .110), drop=.12); gap = lambda R: np.where(R[:, 1] > .0, np.abs(R[:, 0]) - .022 - .05 * smooth(-R[:, 2], -1.35, -.1), 1.); o2 = both(collar(.084, .088, .077), gap); p = s.hang(s.form(.020, c), [hem(z, .010), cuff(.44), o2], pins=pinned(wa, more=lambda R: smooth(np.where(R[:, 1] > 0, np.abs(R[:, 0]), 1.), .09, .05) * smooth(R[:, 2], 1.0, 1.1) * .9), shrink=-.02, lo=.0, h=.0125, keep=.013)
        s.band(p, lambda R: np.maximum(.040 - gap(R), .034 - collar(.084, .088, .077)(R)), 'Cloth@trim', 760, .003); s.band(p, lambda R: arm_length(R) - .385, 'Cloth@trim', 260, .003); s.add(p, 'Velvet@main', 2600, depth=.10); s.neckskin(op); s.belt(inner, wa, .040, 'Leather@belt', 'Gold', kind=1, out=.018, tail=.30, sag=.02)
    if n == 3: # a habit of rough wool with a hood on the shoulders and a rope
        c = Clay(); long_skirt(c, F, z + .02, .275, 12, .085, 9); sleeve(c, (.074, .070, .074, .086), drop=.05); op = collar(.088, .094, .078); p = s.hang(s.form(.020, c), [hem(z + .02, .014), cuff(.50), op], pins=pinned(wa - .01), shrink=-.055, lo=.0, h=.0125); s.band(p, lambda R: arm_length(R) - .455, 'Wool@main', 220, .005); s.add(p, 'Wool@main', 3000, depth=.10); s.neckskin(op, .035); cowl(s); P, N = around(p, wa - .01, .02, .005, 60); s.belts.append(finish(rope(P, N, .0085, ends=.42), W=belt_weights))
    if n == 4: # a mantle over it, a standing collar, deep borders
        c = Clay(); long_skirt(c, F, z, .33, 15, .07, 12); sleeve(c, (.068, .062, .064, .076), drop=.03); op = collar(.080, .086, .075, v=.06, wide=.45); p = s.hang(s.form(.0145, c), [hem(z, .008), cuff(.505), op], pins=pinned(wa), shrink=-.03, lo=.0, h=.0125); s.band(p, lambda R: z + .13 - R[:, 2], 'Cloth@trim', 620); s.band(p, lambda R: arm_length(R) - .44, 'Cloth@trim', 260); whole = p.copy(); p.cut(lambda R: np.maximum(1.30 - R[:, 2], arm_length(R) - .11)); s.add(p, 'Cloth@main', 2500, depth=.10); s.neckskin(op, .03)
        c = Clay(); c.cone((0, -.012, 1.46), (0, -.014, 1.22), .105, .255, .03, flat=((0, 1, 0), .72)); [c.cone((0, 0, .03), (0, 0, -.12), .082, .098, .04, SR)]; mo = both(collar(.082, .088, .070), lambda R: np.where(R[:, 1] > 0, np.abs(R[:, 0]) - .010 - .20 * np.maximum(1.44 - R[:, 2], 0), 1.), lambda R: np.where(np.abs(R[:, 0]) > .17, .145 - np.maximum(arm_length(R), 0), 1.), lambda R: R[:, 2] - 1.225 - .010 * np.sin(np.arctan2(R[:, 0], R[:, 1]) * 5)); m = s.hang(s.form(.030, c, .05), [mo], pins=lambda R: smooth(R[:, 2], 1.43, 1.46), shrink=.0, box=((-.42, -.32, 1.15), (.42, .32, 1.60)), keep=.024, frames=30); e = lambda R: .026 - mo(R); s.band(m, e, 'Cloth@trim', 460, .003); s.add(m, 'Velvet@main', 1000, depth=.10); high_collar(s, 'Velvet@main'); s.belts.append(finish(sash(whole, wa, .070, 'Cloth@belt', .36, -.05, 4), W=belt_weights))
    s.done(['BodyArms'], long=True)
def high_collar(s, material, trim_='Cloth@trim', h=.075, open_=.030, spread_=.028):
    """A collar that stands around the neck, open in front."""
    c = lambda P: np.sqrt((P[:, 0] / (1.0)) ** 2 + ((P[:, 1] + .012) * .95) ** 2) - (.070 if not s.F else .062) - spread_ * smooth(P[:, 2], 1.46, 1.46 + h); top = lambda R: 1.482 + h - .30 * np.maximum(R[:, 1] + .02, 0) * h / .075 - R[:, 2]; cl = [top, lambda R: R[:, 2] - 1.462 + .30 * np.maximum(R[:, 1], 0), lambda R: np.where(R[:, 1] > 0, np.abs(R[:, 0]) - open_ * (.4 + 8 * np.maximum(R[:, 2] - 1.45, 0)), 1.)]; o = surface(c, (-.16, -.16, 1.40), (.16, .16, 1.62), .008); o = trim_to(o, *cl); V, T = arrays(o); b = bead(V, T, .0032, trim_, .014); l = low(o, 260, name='collar'); bpy.data.objects.remove(o); l.data.materials.append(mat(material)); l = rim(l, .005, .3); tie_on(s, [wrap_uv(l), *b], lambda P: weigh(P, ['chest', 'neck']) * .5 + .5 * np.eye(17)[2])
def Dress(name, sex, n):
    s = Suit(name, sex); z = .05; wa = 1.115
    if n == 1: # a noble gown: velvet, laced breast, hanging sleeves over tight ones
        c = Clay(); long_skirt(c, True, z, .34, 15, .075, 2, .004, .05); op = both(collar(.092, .090, .080), lambda R: np.where(R[:, 1] > 0, np.maximum(1.395 - R[:, 2], np.abs(R[:, 0]) - .098), 1.)); shirt(s, collar(.074, .080, .070, v=.045, wide=.5), .53, (.052, .047, .047, .038), 'Cloth@trim', 1.36, 1000, shrink=-.05, ease=.0065); sleeve(c, (.062, .062, None, None)); p = s.hang(s.form(lambda P: .010 + .006 * smooth(-P[:, 2], -1.08, -.98), c), [hem(z, .008), cuff(.235), op], pins=pinned(wa, 1.22, wide=.03), shrink=-.02, lo=.0, h=.0125, keep=.008); s.band(p, lambda R: np.maximum(.022 - op(R), np.where((R[:, 1] > 0) & (R[:, 2] > wa), .024 + .10 * np.maximum(R[:, 2] - wa, 0) - np.abs(R[:, 0]), -1.)), 'Cloth@trim', 380); s.band(p, lambda R: z + .075 - R[:, 2], 'Cloth@trim', 480); s.band(p, lambda R: arm_length(R) - .205, 'Cloth@trim', 200, .004); s.add(p, 'Velvet@main', 2900, depth=.08); lace(s, p, 1.375, .23, 'Linen', 6, .017); s.neckskin(collar(.074, .080, .070, v=.045, wide=.5), .03)
        P, N = around(p, wa - .035, .02, .003, 44, sag=.05); s.belts.append(finish(chain_belt(P, N), W=belt_weights))
    if n == 2: # a farm woman's: bodice over a shirt with short puffed sleeves, a wool skirt
        op0 = both(collar(.090, .088, .080), lambda R: np.where(R[:, 1] > 0, np.maximum(1.405 - R[:, 2], np.abs(R[:, 0]) - .085), 1.)); shirt(s, op0, .20, (.070, .078, None, None), 'Linen', 1.30, 900, shrink=-.10); c = Clay(); long_skirt(c, True, .13, .285, 13, .085, 5, .002); op = both(collar(.105, .1, .11), lambda R: np.where(R[:, 1] > 0, np.maximum(1.345 - R[:, 2], np.abs(R[:, 0]) - .098), 1.), lambda R: np.sqrt(((np.abs(R[:, 0]) - .215) / .085) ** 2 + ((R[:, 2] - 1.415) / .12) ** 2) - 1); p = s.hang(s.form(lambda P: .0105 + .006 * smooth(-P[:, 2], -1.08, -.98), c), [hem(.13, .010), op, lambda R: .03 - arm_length(R)], pins=pinned(wa, 1.24, wide=.04), shrink=-.03, lo=.05, h=.0125, keep=.0095); b = s.band(p, lambda R: R[:, 2] - wa + .004, 'Cloth@trim', 520, .003); s.band(p, lambda R: .13 + .035 - R[:, 2], 'Cloth@trim', 380); s.add(p, 'Wool@main', 2300, depth=.08); lace(s, b, 1.335, .20, 'Leather', 6, .016); s.neckskin(op0, .03); P, N = around(b, wa, .02, .003, 44); s.belts.append(finish([ribbon(P, N, .020, 'Cloth@belt', 'band', .004, closed=True)] + pouch(P[8] + N[8] * .005, N[8], (.08, .04, .09), 'Canvas', 3, False), W=belt_weights))
    if n == 3: # long hanging sleeves, a low girdle
        c = Clay(); long_skirt(c, True, z, .32, 14, .085, 8, .0, .06); sleeve(c, (.058, .058, .070, .125), drop=.26); op = collar(.092, .090, .082, v=.045, wide=.9); p = s.hang(s.form(.011, c), [hem(z, .008), cuff(.47), op], pins=pinned(wa, wide=.03), shrink=-.02, lo=.0, h=.0125); shirt(s, op, .53, (.050, .046, .046, .038), 'Linen', 1.9, 600, inner=.33, shrink=-.05, ease=.006); s.band(p, lambda R: .024 - op(R), 'Cloth@trim', 240); s.band(p, lambda R: arm_length(R) - .425, 'Cloth@trim', 320); s.band(p, lambda R: z + .055 - R[:, 2], 'Cloth@trim', 440); s.add(p, 'Cloth@main', 2900, depth=.10); s.neckskin(op); s.belt(p, 1.045, .030, 'Leather@belt', 'Gold', kind=1, tail=.40, sag=.045, studs=14)
    if n == 4: # two skirts, the upper one tucked up; a shawl collar
        c = Clay(); long_skirt(c, True, .07, .275, 12, .08, 11); q = s.hang(s.form(.010, c), [hem(.07), lambda R: 1.02 - R[:, 2]], pins=lambda R: smooth(R[:, 2], .99, 1.01), shrink=-.02, lo=.0, h=.013, frames=30); q.cut(lambda R: .62 + .10 * np.cos(np.arctan2(R[:, 0], R[:, 1])) - R[:, 2]); s.band(q, lambda R: .07 + .04 - R[:, 2], 'Cloth@trim', 300); s.add(q, 'Linen', 900, depth=.08); c = Clay(); long_skirt(c, True, .36, .275, 12, .11, 14); sleeve(c, (.062, .058, .058, .044)); op = collar(.092, .092, .080, v=.09, wide=.65); h2 = lambda R: R[:, 2] - .47 - .13 * np.cos(np.arctan2(R[:, 0], R[:, 1])) - .035 * np.sin(np.arctan2(R[:, 0], R[:, 1]) * 5); p = s.hang(s.form(lambda P: .012 + .010 * smooth(-P[:, 2], -1.05, -.95), c), [h2, cuff(.525), op], pins=pinned(wa, wide=.03, cuffs=.51), shrink=-.07, lo=.3, h=.0125, keep=.009); s.band(p, lambda R: .035 - op(R), 'Cloth@trim', 300, .004); s.band(p, lambda R: arm_length(R) - .49, 'Cloth@trim', 180); s.add(p, 'Cloth@main', 2800, depth=.10); s.neckskin(op); s.belts.append(finish(sash(p, wa, .055, 'Cloth@belt', .30, -.07, 6), W=belt_weights))
    s.done(['BodyArms'] if n != 2 else [], long=True)
def chain_belt(P, N, metal='Gold'):
    o = []; P2 = even(P, .024, True, 0); D = P2 / np.linalg.norm(P2 * [1, 1, 0], axis=1, keepdims=True) * [1, 1, 0]
    for i in range(len(P2)): o.append(lathe([(0, .0035), (.007, .003), (.0095, 0), (.007, -.002)], 7, mat=metal, name='link')); o[-1].data.transform(Matrix.Translation(P2[i] + D[i] * .004) @ Vector((0, 0, 1)).rotation_difference(Vector(D[i])).to_matrix().to_4x4())
    o.append(tube([list(q) for q in P2 + D * .003], .0022, 4, metal, 'chain', closed=True)); f = P2[0] + D[0] * .008; Q = [f + [0, .006 * math.sin(i * .5), -.024 * i] for i in range(11)]; o += [lathe([(0, .0035), (.0065, .003), (.0085, 0), (.0065, -.003), (0, -.0035)], 7, at=tuple(q), turn=(90, 0, 0), mat=metal, name='link') for q in Q] + [tube([list(q) for q in Q], .002, 4, metal, 'chain'), lathe([(0, .012), (.010, .008), (.013, 0), (.008, -.012), (0, -.02)], 8, at=tuple(Q[-1] - [0, 0, .015]), mat=metal, name='drop')]; return o

# ---------------------------------------------------------------- armor
def chest(s, out, keel=.012, waist=1.085, extra=None):
    """The shape of a breastplate and its clips: neck, arms and waist."""
    c = Clay(); F = s.F; c.egg((0, -.006, 1.30), (.156 if F else .168, .118 if F else .124, .175), .04); c.egg((0, .046, 1.30), (.118, .092 if F else .086, .125), .05); c.cone((0, .118 + keel, 1.40), (0, .110 + keel, 1.12), .006, .004, .035)
    G = lambda P: smin(s.B(P) - out, c(P) - (out - .020), .03); arm = lambda R: (np.sqrt(((np.abs(R[:, 0]) - .235) / .082) ** 2 + ((R[:, 2] - 1.405) / .125) ** 2) - 1) * .08; neck_ = collar(.088, .096, .075); return G, [neck_, arm, lambda R: R[:, 2] - waist + .012 * np.cos(np.clip(R[:, 0] / .12, -1, 1) * 1.5) * (R[:, 1] > 0), lambda R: .20 - np.abs(R[:, 0])]
def pauldrons(s, material='Steel', lames=3, size=1., r=.0032, edge=None, out=.0):
    """Round plates on the shoulders, one over the other; they go with the arms."""
    k = lambda R: into(SR, R); o = []; c = Clay(); c.egg((.010, 0, -.012), (.082 * size + out, .088 * size + out, .090 * size), .02, frame=SR); c.cone((0, 0, -.05), (0, 0, -.18), .070 * size + out, .058 * size + out, .03, SR); box = ((.10, -.15, 1.20), (.40, .15, 1.58))
    zs = np.linspace(-.035, -.150, lames + 1)
    for i in range(lames): a, b = zs[i], zs[i + 1]; G = lambda P, i=i: c(fold(P)) - .0045 * (lames - 1 - i) - .006 * smooth(-k(P)[:, 2], -a - .01, -b); top = (lambda R: 1.) if i == 0 else (lambda R, a=a: a + .014 - k(R)[:, 2]); o += plate(G, box, [lambda R, t=top: t(R) + 0 * R[:, 0], lambda R, b=b: k(R)[:, 2] - b + .10 * np.abs(k(R)[:, 1]) * (i == 99), lambda R, i=i: k(R)[:, 0] + (.052 if i == 0 else .030) - .30 * (k(R)[:, 2] + .03) * (i == 0)], .0065, 340 if i == 0 else 200, material, r * (1 if i in (0, lames - 1) else .7), bead_mat=edge, thick=.0035, depth=.03)
    o += [nail(*stud(lambda P: c(fold(P)) - .008, at(SR, (.03, y, -.055))), .0055, 'Brass') for y in (-.075, .075)]; return paired(o, 'pauldrons', rigid='shoulder')
def fauld(s, piece_z=(1.10, .93), n=3, material='Steel', out=.026, r=.0024, flare=.10):
    """Hoops around the hips."""
    o = []; zs = np.linspace(piece_z[0], piece_z[1], n + 1)
    for i in range(n): G = lambda P, i=i: s.B(np.stack([P[:, 0], P[:, 1], np.maximum(P[:, 2], .97)], 1)) - out - .0035 * i - flare * np.maximum(1.09 - P[:, 2], 0) - .03 * smooth(-P[:, 2], -.99, -.9); a, b = zs[i], zs[i + 1]; w = lambda R: .012 * np.cos(np.clip(R[:, 0] / .15, -1, 1) * 1.57) * (R[:, 1] > 0); o += plate(G, ((-.30, -.26, .80), (.30, .28, 1.16)), [lambda R, a=a: a + .014 - R[:, 2] - w(R), lambda R, b=b: R[:, 2] - b + w(R)], .009, 330, material, r if i == n - 1 else r * .6, thick=.003, depth=.02)
    return o
def mail(s, z=.76, to=.40, seed=3, hemband=None, ease=.012, tris=2200, op=None, wide=.215):
    c = Clay(); skirt(c, [(z - .03, wide, wide * .85), (.95, .176, .134), (1.09, .142 if not s.F else .120, .102 if not s.F else .090)], 8, .05, seed=seed); sleeve(c, (.064, .058, .056, .052)); p = s.hang(s.form(ease, c), [hem(z, .004), cuff(to), op or collar(.076, .084, .073)], pins=pinned(1.07), shrink=-.025); return p
def Armor(name, sex, n):
    s = Suit(name, sex); F = s.F
    if n == 1: # a knight's plates over mail and a padded coat
        q = mail(s, .80, .41, 3); full = q.copy(); q.cut(lambda R: np.maximum.reduce([.97 - R[:, 2], arm_length(R) - .06, R[:, 2] - 1.40, pits(R)])); s.add(q, 'People_Mail', 1700, thick=.003); c = Clay(); skirt(c, [(.67, .205, .172), (.95, .166, .126)], 10, .05, seed=6); sleeve(c, (.052, .050, .050, .042)); g = s.hang(s.form(.0085, c), [hem(.70), cuff(.525), lambda R: 1.20 - R[:, 2] + np.maximum(arm_length(R), 0) * 9], pins=pinned(.98, cuffs=.51), shrink=-.05, keep=.003, room=.003, over=False); g.cut(lambda R: np.maximum(np.where(arm_length(R) < 0, .86 - R[:, 2], -1), arm_length(R) - .36)); s.add(g, 'Cloth@main', 1000)
        G, clips = chest(s, .026); o = plate(lambda P: G(P) + .0025 * np.exp(-((P[:, 2] - 1.155 - .5 * np.abs(P[:, 0]) ** 1.5) / .006) ** 2) * (P[:, 1] > 0), TORSO, clips, .008, 1500, 'Steel', .0036, depth=.04) + fauld(s); o += strap_round(lambda P: G(P) - .001, 'spine', .035, .026, material='Leather@belt', r=.18, n=30, angle=325, metal='Brass'); gorget(s, o); tie_on(s, o); s.main.append(pauldrons(s, lames=3)); 
        for x in (-1, 1): s.small([nail(*stud(G, (x * .10, .14, z)), .006, 'Brass') for z in (1.40, 1.13)], W=trunk)
    if n == 2: # a guard's long mail with a surcoat
        q = mail(s, .62, .50, 5, wide=.225); inner = q.copy(); q.cut(lambda R: np.maximum.reduce([.86 - R[:, 2], arm_length(R) - .0, R[:, 2] - 1.40, np.where(np.abs(R[:, 0]) > .10, R[:, 2] - 1.12, -1.)])); s.add(q, 'People_Mail', 2300, thick=.003); shirt(s, collar(.07, .078, .07), .528, (.05, .05, .050, .043), 'Linen', 1.9, 300, inner=.47, shrink=-.05, ease=.006); c = Clay(); z = .56; skirt(c, [(z - .03, .262, .222), (.95, .184, .144), (1.09, .150 if not F else .128, .110 if not F else .098)], 8, .075, seed=9); op = both(collar(.092, .098, .080), lambda R: (np.sqrt(((np.abs(R[:, 0]) - .225) / .070) ** 2 + ((R[:, 2] - 1.385) / .17) ** 2) - 1) * .07, lambda R: np.where(R[:, 1] > 0, np.maximum(np.abs(R[:, 0]) - .002 - .10 * np.maximum(.80 - R[:, 2], 0), R[:, 2] - .80), 1.), lambda R: .01 - arm_length(R)); p = s.hang(s.form(.021, c), [hem(z, .012), op], pins=pinned(1.065), shrink=-.02, keep=.016); s.band(p, lambda R: .016 - op(R), 'Cloth@trim', 420); s.band(p, lambda R: z + .035 - R[:, 2], 'Cloth@trim', 300); s.add(p, 'Cloth@main', 2100, depth=.06); collar_roll(s); s.belt(p, 1.065, .048, 'Leather@belt', 'Iron', pouches=[(-75, (.085, .045, .09), 'LeatherDark', 2)], studs=10)
    if n == 3: # boiled leather with studs and straps
        shirt(s, collar(.07, .078, .07, v=.03), .52, (.062, .058, .062, .047), 'Cloth@main', 1.40); c = Clay(); skirt(c, [(.67, .215, .180), (.95, .170, .130), (1.05, .15, .11)], 9, .08, seed=4); g = s.hang(s.form(.009, c), [hem(.70), lambda R: 1.08 - R[:, 2]], pins=lambda R: smooth(R[:, 2], 1.03, 1.06), shrink=-.02, frames=28); g.cut(lambda R: .98 - R[:, 2]); s.add(g, 'Cloth@main', 900); G, clips = chest(s, .024, .002, 1.045); H = lambda P: G(P) - .0035 * smooth(np.abs(((P[:, 2] - 1.05) / .062) % 1 - .5), .5, .40) * (P[:, 2] < 1.30); o = plate(H, TORSO, clips, .008, 1500, 'Leather', .0034, bead_mat='LeatherDark', depth=.04, thick=.005)
        for z in (1.08, 1.142, 1.204, 1.266): a = np.linspace(-1.1, 1.1, 8); o += [nail(*stud(H, (.17 * math.sin(x), .17 * math.cos(x), z)), .0062, 'Iron') for x in a]
        o += ptero(s, 1.055, .77, 15); tie_on(s, o, W=cloth_weights); s.main.append(pauldrons(s, 'Leather', 2, .98, .003, 'LeatherDark')); belt_on(s, lambda P: G(P) - .003, 1.055, .042)
    if n == 4: # a coat of plates: cloth with rows of rivets, small shoulder plates and a steel collar
        q = mail(s, .74, .36, 7); q.cut(lambda R: np.maximum.reduce([.88 - R[:, 2], arm_length(R) - .05, pits(R)])); s.add(q, 'People_Mail', 1500, thick=.003); shirt(s, collar(.07, .078, .07), .52, (.054, .050, .052, .046), 'Linen', 1.9, 600, inner=.33, shrink=-.06, ease=.007); G, clips = chest(s, .023, .0, .86); K_ = lambda P: np.minimum(G(P), smin(G(P), s.B(np.stack([P[:, 0], P[:, 1], np.maximum(P[:, 2], .97)], 1)) - .024 - .16 * np.maximum(1.06 - P[:, 2], 0), .03)) - .0014 * fbm(P * 20, 2, 5) - .0022 * smooth(np.abs(((P[:, 2] - .87) / .048) % 1 - .5), .5, .38); o = plate(K_, TORSO, clips, .009, 1900, 'Wool@main', .0036, bead_mat='Leather', depth=.05, thick=.005)
        for i, z in enumerate(np.arange(.892, 1.40, .048)): m = 13 if z < 1.30 else 9; a = np.linspace(-math.pi, math.pi, 18, endpoint=False) + .17 * (i % 2); a = a[np.abs(np.abs(a) - 1.57) > (.0 if z < 1.24 else .75)]; o += [rivet(K_, (.17 * math.sin(x), .15 * math.cos(x), z)) for x in a]
        gorget(s, o); tie_on(s, o, W=cloth_weights); s.main.append(pauldrons(s, 'Steel', 2, .96)); belt_on(s, K_, 1.065, .046)
    s.done(['BodyArms'], stiff=True)
def rivet(F, p): a, n = stud(F, p); o = lathe([(0, .0026), (.0042, .0016), (.0052, -.001)], 5, mat='Brass', name='rivet'); o.data.transform(Matrix.Translation(a) @ Vector((0, 0, 1)).rotation_difference(Vector(n)).to_matrix().to_4x4()); return o
def belt_on(s, F, z, wide, metal='Brass'): s.belts.append(finish(strap_round(F, 'hips', z - .96, wide, .002, 'Leather@belt', r=.20, n=36, metal=metal, angle=10), W=belt_weights))
def gorget(s, o):
    G = lambda P: smin(s.B(P) - .016, np.sqrt(P[:, 0] ** 2 + (P[:, 1] + .015) ** 2) - (.078 if not s.F else .070) - .30 * np.maximum(1.475 - P[:, 2], 0), .02); o += plate(G, ((-.16, -.16, 1.38), (.16, .16, 1.60)), [lambda R: 1.522 + .10 * np.minimum(-R[:, 1], .05) - R[:, 2], lambda R: R[:, 2] - 1.430 + .25 * np.maximum(R[:, 1], 0)], .007, 340, 'Steel', .0030, depth=.05)
def collar_roll(s): c = Clay(); k = 1.0 if not s.F else .92; c.line([(0, .066 * k, 1.440), (.048 * k, .050 * k, 1.462), (.082 * k, .0, 1.488), (.066 * k, -.058, 1.502), (0, -.080, 1.505)], [.013, .014, .015, .016, .017], .01, 5); o = surface(lambda P: c(P) - .003 * np.sin(np.arctan2(P[:, 0], P[:, 1]) * 9) - .002 * fbm(P * 30, 2, 3), (-.13, -.13, 1.38), (.13, .13, 1.56), .006); l = low(o, 420); bpy.data.objects.remove(o); l.data.materials.append(mat('People_Mail')); s.main.append(skin(wrap_uv(l), joints=['chest', 'neck', 'spine']))
def ptero(s, z0, z1, n, material='Leather'):
    """Hanging leather straps around the hips."""
    o = []; a = np.linspace(0, math.tau, n * 2, endpoint=False)[::2] + .1
    for i, x in enumerate(a): Q = np.array([[math.sin(x) * (.185 + .12 * t), math.cos(x) * (.145 + .11 * t), z0 + (z1 - z0) * t] for t in np.linspace(0, 1, 5)]); N = np.repeat([[math.sin(x), math.cos(x), .1]], 5, 0); o.append(ribbon(Q, N, .055, material, 'strap', .004)); o += [nail(tuple(Q[k] + N[k] * .004), tuple(N[k]), .005, 'Iron') for k in (3,)]
    return o

# ---------------------------------------------------------------- furs and shrouds
def tufts(F, R, down=(0, 0, -1.), l=.05, w=.030, mat_='FurBrown', thick=.010, seed=1, N_=5):
    """Locks of fur that hang from the points R on F."""
    r = np.random.RandomState(seed); V = []; T = []; NN = []
    P = project(np.asarray(R, float), F, 10, .03); G = Clay.grad(F, P, .004); d = np.asarray(down, float) + r.normal(0, .22, (len(P), 3)); d = d - G * (d * G).sum(1)[:, None]; d /= np.linalg.norm(d, axis=1, keepdims=True); S = np.cross(d, G)
    for i in range(len(P)):
        k = l * r.uniform(.75, 1.25); b = len(V)
        for j, t in enumerate(np.linspace(0, 1, 4)): c = P[i] + d[i] * k * t + G[i] * (thick * math.sin(min(1, t * 1.2 + .15) * 2.4)); h = w / 2 * (1, 1.05, .75, .12)[j]; V += [c - S[i] * h - G[i] * .003, c + G[i] * .004, c + S[i] * h - G[i] * .003]; NN += [G[i] - S[i] * .5, G[i], G[i] + S[i] * .5]
        for j in range(3): T += [t for q in ((b + j * 3, b + j * 3 + 1, b + j * 3 + 4, b + j * 3 + 3), (b + j * 3 + 1, b + j * 3 + 2, b + j * 3 + 5, b + j * 3 + 4)) for t in ((q[0], q[1], q[2]), (q[0], q[2], q[3]))]
    o = build('tufts', np.array(V), np.array(T), mat_)
    if np.dot(np.array(o.data.polygons[2].normal), G[0]) < 0: o.data.flip_normals()
    set_normals(o, np.array(NN)); return wrap_uv(o)
def fur_mantle(s, side=2, mat_='FurBrown', low_=1.33, seed=2):
    """A hide over the shoulders."""
    c = Clay(sym=side == 2); c.cone((0, -.03, 1.47), (.17, -.02, 1.43), .070, .075, .04) if side == 2 else c.cone((-.05, -.03, 1.47), (.18, -.02, 1.43), .075, .085, .04); c.egg((.02, 0, -.03), (.082, .090, .100), .04, frame=SR); G = lambda P: smin(s.B(P) - .020, c(P), .03) - .007 * fbm(P * [26, 26, 15], 3, seed) - .006; keep = [collar(.086, .092, .080), lambda R: R[:, 2] - low_ - .035 * noise(R * 11 + seed, 2) + .14 * np.maximum(np.abs(R[:, 0]) - .16, 0), lambda R: np.where(R[:, 1] > .0, np.abs(R[:, 0]) - .035 - .35 * np.maximum(1.44 - R[:, 2], 0), 1.), lambda R: .125 + .02 * noise(R * 17, 4) - arm_length(R)] + ([lambda R: R[:, 0] + .10] if side == 1 else [])
    o = surface(G, ((-.42, -.24, 1.18)), (.42, .24, 1.58), .010); o = trim_to(o, *keep); V, T = arrays(o); pts = V[np.random.RandomState(seed).choice(len(V), 150)]; edge = np.concatenate([even(V[r], .026, c_) for r, c_ in loops_of(V, T) if len(r) > 12]); l = low(o, 900, name='fur'); bpy.data.objects.remove(o); l.data.materials.append(mat(mat_)); l = rim(l, .008, .05); return [wrap_uv(l), tufts(G, np.concatenate([pts, edge]), (0, -.1, -1), .052, .032, mat_, seed=seed)]
def Furs(name, sex, n):
    s = Suit(name, sex); F = s.F; mt = ('FurBrown', 'FurPale@main', 'FurBrown', 'FurPale@main')[n - 1]; z = (.62, .70, .60, .66)[n - 1]; c = Clay(); skirt(c, [(z - .04, .225, .185), (.95, .176, .134), (1.05, .150, .112)], 6, .07, seed=n); g = s.hang(s.form(.012, c), [lambda R: R[:, 2] - z - .05 * noise(R * 13, n) - .03 * noise(R * 31, 4), lambda R: 1.075 - R[:, 2]], pins=lambda R: smooth(R[:, 2], 1.035, 1.055), shrink=-.02, frames=28); f_ = g.copy(); E = [even(g.V[r], .024, c_) for r, c_ in loops_of(g.V, g.T) if g.V[r][:, 2].mean() < .9]; s.add(g, 'Leather' if n in (2, 4) else mt, 1300, thick=.006, depth=.05)
    hp = f_.V[np.random.RandomState(n).choice(len(f_.V), 90)]; dist = tree_distance(f_)
    if n in (1, 3): s.small([tufts(dist, np.concatenate([hp] + E), l=.055, w=.034, mat_=mt, seed=n)])
    else: s.small([tufts(dist, np.concatenate(E), l=.05, w=.034, mat_=mt, seed=n)])
    b = surface(s.B, (-.30, -.24, .95), (.30, .24, 1.62), .009); b = trim_to(b, lambda P: -neck_line(P, -.012), lambda P: .040 - arm_length(P), lambda P: P[:, 2] - .99); l = low(b, 2200, name='Skin', sym=True); bpy.data.objects.remove(b); set_normals(l, s.B.grad(co(l), .003)); l.data.materials.append(mat('Skin@skin')); s.other.append(skin(wrap_uv(l))); l.name = 'Neck' # the bare trunk belongs to these clothes
    if F or n == 4: top = both(lambda R: 1.400 - R[:, 2] - .04 * np.abs(R[:, 0]) + (.03 * noise(R * 20, 5) if n != 2 else 0), lambda R: R[:, 2] - (1.215 if F else 1.10), lambda R: .0 - arm_length(R) + .005); q = s.hang(s.form(.009), [top], pins=lambda R: np.ones(len(R)), still=True, box=((-.26, -.24, 1.05), (.26, .26, 1.46))); q.cut(lambda R: 1.0 + 0 * R[:, 0]); s.add(q, 'Leather', 700, W=weigh)
    if n in (1, 4): s.small(fur_mantle(s, 2, mt, seed=n), W=lambda P: weigh(P))
    if n == 3: s.small(fur_mantle(s, 1, mt, 1.28, 5), W=lambda P: weigh(P))
    B2 = lambda P: s.B(P) - (.012 if (F or n == 4) else .0025)
    if n in (2, 3): # straps across the breast
        for sg in ((1, -1) if n == 2 else (1,)):
            a = np.linspace(0, math.tau, 34, endpoint=False); nrm_ = np.array([sg * .62, 0, .78]); u = np.array([.78, 0, -sg * .62]); q = np.array([np.array([0, 0, 1.265]) + .24 * (u * math.sin(x) + np.array([0, 1, 0]) * math.cos(x)) for x in a]); q = project(q, B2, 14, .04); N = Clay.grad(B2, q, .006); s.small([ribbon(q, N, .036, 'LeatherDark', 'strap', .004, closed=True)] + buckle(q[1] + N[1] * .003, N[1], .040, .045, 'Iron', side=q[2] - q[1]), W=trunk)
    if n == 1: # a cord with teeth
        a = np.linspace(-1.05, 1.05, 15); q = np.array([[.095 * math.sin(x * 1.45), .12, 1.44 - .105 * math.cos(x * 1.45)] for x in a]); q = project(q, lambda P: B2(P) - .003, 12, .03); s.small([tube([list(v) for v in q], .0022, 4, 'LeatherDark', 'cord')] + [lathe([(0, .004), (.0045, 0), (.0035, -.014), (0, -.030)], 6, at=tuple(v + [0, .004, -.002]), mat='Bone', name='tooth') for v in q[3:12]], W=trunk)
    s.belt(f_, 1.045, .052, 'Leather@belt', 'Bronze', kind=1, tail=.12, pouches=[(70, (.09, .05, .10), 'Leather', n)], out=.012); s.done([], bare=True)
def tree_distance(p):
    """The distance from cloth, for things that lie on it."""
    b = BVHTree.FromPolygons(p.V.tolist(), p.T.tolist())
    def f(P): r = [b.find_nearest(Vector(q)) for q in P]; return np.array([(Vector(q) - x[0]).dot(x[1]) if x[0] is not None else 1. for q, x in zip(P, r)])
    return f
def Shroud(name, sex, n):
    s = Suit(name, sex); F = s.F; z = .06; c = Clay(); long_skirt(c, F, z, (.30, .26, .34, .28)[n - 1], (12, 9, 15, 11)[n - 1], .10, n * 3, 0., .05); sleeve(c, ((.070, .066, .072, .100), (.062, .058, .058, .058), (.074, .076, .086, .130), (.070, .068, .072, .090))[n - 1], drop=(.14, .02, .24, .10)[n - 1]); op = collar(.082, .090, .076, v=(.05, .10, .0, .07)[n - 1], wide=.5); rag = lambda R: R[:, 2] - z - (.30, .42, .20, .34)[n - 1] * np.maximum(noise(np.stack([np.arctan2(R[:, 0], R[:, 1]) * (2.6, 3.4, 2.2, 3.)[n - 1], R[:, 2] * 1.2, 0 * R[:, 2] + n], 1), n) + .25, 0) ** 1.2 - .05 * noise(R * [38, 38, 5], 3); arm = lambda R: (.50, .38, .48, .46)[n - 1] - arm_length(R) + .10 * np.minimum(noise(R * 22, 5), .1) - .05 * noise(R * 40, 6); hole = lambda R: np.where((R[:, 2] < 1.0) | (arm_length(R) > .1), (.50, .42, .55, .46)[n - 1] - noise(R * [10, 10, 5] + n * 3, 8), 1.)
    p = s.hang(s.form(.017, c), [op, rag, arm, hole], pins=pinned(1.08, wide=.03, more=lambda R: .0 * R[:, 0]), shrink=-.045, lo=.0, h=.0125, bend=.2); s.add(p, ('Wool@main', 'Cloth@main', 'Cloth@main', 'Wool@main')[n - 1], 3600, thick=.003, depth=9.); s.neckskin(op)
    if n in (1, 4): cowl(s, 'Wool@main')
    if n == 2: # wound with strips
        for zz, t in ((1.10, .03), (1.17, -.03), (1.25, .02)): P, N = around(p, zz, .02, .002, 40, tilt=t); s.small([ribbon(P, N, .036, 'LinenDirty', 'strip', .003, closed=True)], W=trunk)
    if n == 3: # a torn upper layer over the shoulders
        c = Clay(); c.cone((0, -.012, 1.46), (0, -.014, 1.10), .105, .26, .03, flat=((0, 1, 0), .75)); c.cone((0, 0, .03), (0, 0, -.16), .085, .11, .04, SR); m = s.hang(s.form(.030, c, .05), [collar(.086, .092, .075), lambda R: R[:, 2] - 1.12 - .16 * noise(R * 9, 4) - .05 * noise(R * 27, 5), lambda R: .19 - arm_length(R) + .05 * noise(R * 25, 6)], pins=lambda R: smooth(R[:, 2], 1.43, 1.46), shrink=0., box=((-.45, -.34, 1.0), (.45, .34, 1.60)), keep=.024, frames=28); s.add(m, 'Cloth@trim', 1000, thick=.003, depth=9.)
    if n == 4: P, N = around(p, 1.07, .02, .004, 60); s.belts.append(finish(rope(P, N, .007, ends=.5), W=belt_weights))
    s.done(['BodyArms'] if n != 2 else [], long=True, floating=True) # the second has short torn sleeves

# ---------------------------------------------------------------- aprons, vests, coats
def apron(s, base, z0, z1, w0, w1, material, out=.006, seed=0, round_=.0, tris=900, border=None, straps='LeatherDark'):
    """A cloth in front, from the breast (z0) down to z1, tied behind."""
    side = lambda R: np.interp(R[:, 2], [z1, 1.05, 1.10, z0], [w1, w1 * .98, w0 * 1.18, w0]); f = both(lambda R: np.where(R[:, 1] > .0, side(R) - np.abs(R[:, 0]), -1.), lambda R: z0 - R[:, 2], lambda R: R[:, 2] - z1 - round_ * (np.abs(R[:, 0]) / w1) ** 3 - .006 * noise(R * 9, seed), lambda R: -arm_length(R)); q = base.copy(); q.V = relax_piece(q, 6); q.puff(out); q.cut(f)
    if border: s.band(q, lambda R: .014 - f(R), border, 260, .0022)
    s.add(q, material, tris, thick=.004 if 'Leather' in material else .003, depth=.03); P, N = around(base, 1.075, .03, out + .001, 44); o = [ribbon(P, N, .018, straps, 'tie', .003, closed=True)]; b = P[22] + N[22] * .010
    for a in (-1, 1): o.append(cloth_tail([b + [a * (.008 + .05 * t), -.008 - .01 * math.sin(t * 3), -.20 * t] for t in np.linspace(0, 1, 6)], [.022] * 6, (0, -1, 0), straps, a) if 'Leather' not in straps else tube(curve([b, b + [a * .02, -.012, -.04], b + [a * .035, -.008, -.16]], 4), .003, 5, straps, 'end'))
    s.small(o, W=belt_weights); D = lambda P: s.B(P) - .020 - out
    if z0 > 1.2: # over the shoulders
        for a in (-1, 1): L = np.array([list(v) for v in curve([(a * w0 * .86, .16, z0 - .012), (a * .085, .11, 1.425), (a * .090, .0, 1.50), (a * .075, -.11, 1.42), (a * .02, -.15, 1.25), (-a * .05, -.14, 1.09)], 5)]); L = project(L, D, 10, .03); s.small([ribbon(L, Clay.grad(D, L, .006), .022, straps, 'strap', .003)], W=trunk)
    return q, f
def relax_piece(p, n):
    V = p.V.copy(); e = np.concatenate([p.T[:, [0, 1]], p.T[:, [1, 2]], p.T[:, [2, 0]]]); k = np.maximum(np.bincount(e.ravel(), minlength=len(V)), 1)[:, None]
    for _ in range(n): S = np.zeros_like(V); np.add.at(S, e[:, 0], V[e[:, 1]]); np.add.at(S, e[:, 1], V[e[:, 0]]); V = .5 * V + .5 * S / k
    return V + p.normals() * np.maximum(0, ((p.V - V) * p.normals()).sum(1))[:, None]
def plain(s, z, op, r=(.064, .056, .054, .044), to=.525, material='Linen', seed=0, tris=2300, wide=.232, long=False, shrink=-.05, trim_=None, ease=.013):
    """A plain shirt or gown to wear something over."""
    c = Clay(); F = s.F
    if long: long_skirt(c, True, z, .285, 12, .08, seed)
    else: skirt(c, [(z - .03, wide, wide * .84), (.95, .182, .138), (1.09, .142 if not F else .119, .102 if not F else .089)], 9, .08, seed=seed)
    sleeve(c, r); p = s.hang(s.form(ease, c), [hem(z, .01), cuff(to), op], pins=pinned(1.075, cuffs=to - .015), shrink=shrink, lo=.0 if long else .5, h=.0125 if long else .011); s.band(p, lambda R: arm_length(R) - (to - .03), trim_ or material, 180, .003); full = p.copy(); return p, full
def Apron(name, sex, n):
    s = Suit(name, sex); F = s.F; long = F and n in (2, 3); op = collar(.080, .086, .076, v=(.10, .04, .0, .08)[n - 1], wide=.45)
    if n == 1: # a smith's: thick leather over rolled sleeves
        p, full = plain(s, .74, op, (.068, .064, .062, .060), .33, 'Linen', 3, trim_='Linen'); s.add(p, 'Linen', 2100); q, f = apron(s, full, 1.33, .46 if not F else .50, .105, .175, 'Leather', .010, 1, .02, 900, 'LeatherDark'); s.small([nail(*stud(lambda P: s.B(P) - .026, (x * .092, .2, 1.315)), .008, 'Brass') for x in (-1, 1)], W=trunk); pocket(s, full, .07, .90, .055, .06, 'LeatherDark', .013)
    if n == 2: p, full = plain(s, .10 if long else .70, op, seed=5, long=long, material='Cloth@main', trim_='Linen'); s.add(p, 'Cloth@main', 2500, depth=.08); apron(s, full, 1.09, .30 if long else .58, .13, .185, 'Linen', .005, 2, .05, 900, 'Linen', 'Linen'); 
    if n == 3: p, full = plain(s, .08 if long else .66, op, (.072, .070, .064, .046), seed=8, long=long, material='Wool@main', trim_='Wool@trim'); s.add(p, 'Wool@main', 2500, depth=.08); apron(s, full, 1.30, .22 if long else .55, .098, .20, 'Linen', .005, 3, .08, 1000, 'Cloth@trim', 'Linen'); pocket(s, full, -.08, .88, .05, .05, 'Linen', .009)
    if n == 4: p, full = plain(s, .72, op, (.066, .060, .058, .054), .36, 'Wool@main', 11); s.add(p, 'Wool@main', 2300); apron(s, full, 1.09, .70, .15, .19, 'Canvas', .006, 4, .01, 700, 'Leather', 'Leather'); [pocket(s, full, x, .90, .040, .055, 'Canvas', .011) for x in (-.10, 0, .10)]; s.belt(full, 1.075, .040, 'Leather@belt', 'Iron', out=.010, pouches=[(80, (.08, .05, .09), 'LeatherDark', 4)])
    s.neckskin(op); s.done(['BodyArms'] if n in (2, 3) else [], long=long)
def pocket(s, p, x, z, w, h, material, out): q = p.copy(); q.V = relax_piece(q, 6); q.cut(lambda R: np.where(R[:, 1] > 0, np.minimum(w - np.abs(R[:, 0] - x), h - np.abs(R[:, 2] - z) - .008 * np.cos((R[:, 0] - x) * 20) * 0), -1.)); q.puff(lambda R: out + .008 * smooth(R[:, 2], z - h, z + h)); s.main.append(q.mesh('pocket', material, 80, thick=.003, depth=.03))
def Vest(name, sex, n):
    s = Suit(name, sex); F = s.F; op0 = collar(.076, .084, .073, v=(.05, .08, .04, .06)[n - 1], wide=.4); z = (.88, .72, .86, .82)[n - 1]; shirt(s, op0, .52, (.066, .062, .066, .046), ('Linen', 'Linen', 'Cloth@trim', 'Linen')[n - 1], 1.20, 1500, inner=.0); c = Clay(); skirt(c, [(z - .03, .205 if z < .8 else .188, .170 if z < .8 else .150), (.95, .180, .140), (1.09, .143 if not F else .120, .104 if not F else .092)], 6, .04, seed=n); gap = (lambda R: np.where(R[:, 1] > 0, np.abs(R[:, 0]) - .004 - (.50, .10, .22, .36)[n - 1] * np.maximum(R[:, 2] - (1.25, 1.0, 1.10, 1.22)[n - 1], 0) - (.10, .34, .0, .0)[n - 1] * np.maximum((1.02, 1.08, .0, .0)[n - 1] - R[:, 2], 0) - (0, .012, .018, 0)[n - 1], 1.)); op = both(collar(.090, .094, .082), gap, lambda R: (np.sqrt(((np.abs(R[:, 0]) - .235) / .080) ** 2 + ((R[:, 2] - 1.405) / .125) ** 2) - 1) * .07); shirtish = s.hang(s.form(.009), [hem(z + .02), lambda R: 1.265 - R[:, 2]], still=True, box=((-.30, -.26, .6), (.30, .28, 1.3)))
    q = shirtish; q.cut(lambda R: np.where(R[:, 1] > 0, .09 - np.abs(R[:, 0]), -1.)); s.add(q, ('Linen', 'Linen', 'Cloth@trim', 'Linen')[n - 1], 260, W=weigh) if n in (2, 3) else None
    p = s.hang(s.form(.0165, c), [hem(z, .004), op, lambda R: .02 - arm_length(R)], pins=pinned(1.09, wide=.02, more=lambda R: smooth(-gap(R), -.05, -.02) * .8), shrink=-.015, keep=.012); m = ('Wool@main', 'Leather', 'Velvet@main', 'FurPale@main')[n - 1]; full = p.copy(); s.band(p, lambda R: (.012, .014, .018, .030)[n - 1] - np.minimum(op(R), R[:, 2] - z if n != 4 else 9.), ('Wool@trim', 'LeatherDark', 'Cloth@trim', 'FurBrown')[n - 1], 420, .003 if n != 4 else .008); s.add(p, m, 1700, thick=.005)
    if n == 1: buttons(s, full, .014, 1.23, 1.03, 5)
    if n == 2: lace(s, full, 1.30, .22, 'LeatherDark', 6, .024); s.belt(full, 1.065, .040, 'LeatherDark@belt', 'Iron')
    if n == 3: buttons(s, full, .030, 1.34, 1.0, 8, 'Gold', .006); buttons(s, full, -.030, 1.34, 1.0, 8, 'Gold', .006)
    if n == 4: s.belt(full, 1.07, .044, 'Leather@belt', 'Bronze', kind=1, pouches=[(-65, (.08, .045, .09), 'Leather', 7)], out=.006)
    s.neckskin(op0); s.done(['BodyArms'])
def Coat(name, sex, n):
    s = Suit(name, sex); F = s.F; z = (.34, .26, .74, .40)[n - 1]; op0 = collar(.074, .082, .072, v=.04, wide=.4); c0 = s.hang(s.form(.009), [op0, lambda R: R[:, 2] - .86, lambda R: .02 - arm_length(R)], still=True, box=((-.30, -.26, .75), (.30, .28, 1.56))); c0.cut(lambda R: np.where(R[:, 1] > .0, .12 - np.abs(R[:, 0]), -1.)); s.add(c0, 'Linen', 420, W=weigh); g = (.030, .012, .006, .045)[n - 1]; gap = lambda R: np.where(R[:, 1] > .0, np.abs(R[:, 0]) - g - (.45, .20, .30, .10)[n - 1] * np.maximum(R[:, 2] - (1.24, 1.30, 1.33, 1.2)[n - 1], 0) - (.12, .14, .02, .10)[n - 1] * np.maximum(1.03 - R[:, 2], 0), 1.)
    c = Clay(); skirt(c, [(z - .03, (.285, .30, .212, .27)[n - 1], (.245, .265, .178, .23)[n - 1]), (.95, .188, .148), (1.09, .148 if not F else .125, .108 if not F else .096)], (10, 12, 6, 9)[n - 1], .07, seed=n * 2, back=.03); sleeve(c, ((.070, .064, .062, .058), (.070, .064, .064, .062), (.068, .060, .058, .050), (.076, .072, .074, .076))[n - 1]); op = both(collar(.088, .092, .080), gap); slit = lambda R: np.where((R[:, 1] < 0) & (R[:, 2] < .86), np.abs(R[:, 0]) - .002 - .06 * (.86 - R[:, 2]), 1.); p = s.hang(s.form(.0185, c), [hem(z, .010), cuff(.52), op] + ([slit] if n < 3 else []), pins=pinned(1.09, wide=.02, more=lambda R: smooth(-gap(R), -.06, -.02) * smooth(R[:, 2], .95, 1.05) * .9), shrink=-.025, lo=.15, h=.012, keep=.013); full = p.copy(); m = ('Wool@main', 'Leather', 'Wool@main', 'FurPale@main')[n - 1]; t = ('Cloth@trim', 'LeatherDark', 'Cloth@trim', 'FurBrown')[n - 1]
    s.band(p, lambda R: (.016, .014, .012, .045)[n - 1] - op(R), t, 520, .0035 if n != 4 else .010); s.band(p, lambda R: arm_length(R) - (.40, .465, .485, .455)[n - 1], t, 260, .006 if n != 4 else .012); s.band(p, lambda R: z + (.02, .012, .014, .06)[n - 1] - R[:, 2], t, 360, .003 if n != 4 else .010); s.add(p, m if n != 4 else 'Leather', 2700, thick=.005, depth=.09); s.neckskin(op0)
    if n == 1: high_collar(s, 'Wool@main', h=.055, open_=.045, spread_=.040); [buttons(s, full, x, 1.30, .98, 6, 'Brass', .009) for x in (-.062, .062)]; [flap(s, full, x, .88) for x in (-1, 1)]
    if n == 2: cowl(s, 'Leather', .95); s.belt(full, 1.075, .046, 'LeatherDark@belt', 'Iron', out=.005, pouches=[(60, (.08, .045, .09), 'Leather', 2)])
    if n == 3: buttons(s, full, .016, 1.31, .86, 8, 'Brass', .007); high_collar(s, 'Wool@main', h=.030, open_=.03, spread_=.012); [flap(s, full, x, .90, .05) for x in (-1, 1)]
    if n == 4: s.small([tufts(tree_distance(full), np.concatenate([even(full.V[r], .024, c_) for r, c_ in loops_of(full.V, full.T) if len(r) > 25]), l=.045, w=.034, mat_='FurBrown', seed=4)]); s.belt(full, 1.075, .052, 'Leather@belt', 'Bronze', kind=1, out=.008)
    s.done(['BodyArms'], long=n != 3)
def flap(s, p, x, z, w=.062):
    """The cover of a pocket."""
    q = p.copy(); q.cut(lambda R: np.where((R[:, 1] > 0) & (arm_length(R) < 0), np.minimum(w - np.abs(R[:, 0] - x * .115), .024 - np.abs(R[:, 2] - z)), -1.)); q.puff(.006)
    if len(q.T): s.main.append(q.mesh('flap', 'Cloth@trim', 50, thick=.004, depth=.05))

def make_mail():
    """The texture of rings: 8 x 8 of them on 6.4 cm."""
    S = 512; k = 8; y, x = np.mgrid[0:S, 0:S] / S * k; H = np.zeros((S, S))
    for r in range(-1, k + 1):
        for c in range(-1, k + 1):
            cx = c + .5 * (r % 2) + .5; cy = r + .5; dx = (x - cx + k / 2) % k - k / 2; dy = (y - cy + k / 2) % k - k / 2; d = np.hypot(dx, dy * .92); ring = np.sqrt(np.maximum(0, 1 - ((d - .56) / .155) ** 2)); H = np.maximum(H, ring * (.62 + .38 * np.clip(.5 + (dy * (1 if r % 2 else 1)) * .8, 0, 1)) * (ring > 0))
    gx = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) * 5.; gy = (np.roll(H, -1, 0) - np.roll(H, 1, 0)) * 5.; N = np.stack([-gx, -gy, np.ones_like(H)], 2); N /= np.linalg.norm(N, axis=2, keepdims=True); q = noise(np.stack([x.ravel() * 2, y.ravel() * 2, 0 * x.ravel()], 1), 3, (16, 16, 16)).reshape(S, S); C = (.05 + .50 * H ** .8 * (1 + .18 * q))[..., None] * np.array([.93, .96, 1.]); O = np.stack([np.clip(.35 + .75 * H, 0, 1), np.clip(.62 - .30 * H + .1 * q, .2, 1), np.where(H > .1, 1., .3)], 2); d = 'People_Mail'
    from People_Heads import save
    save(d, 'Color', np.where(C < .0031308, C * 12.92, 1.055 * np.maximum(C, 1e-9) ** (1 / 2.4) - .055)); save(d, 'Normal', N * .5 + .5, True); save(d, 'ORM', O, True); json.dump({'meters': .064}, open(os.path.join(ASSETS, 'Materials', d, 'material.json'), 'w'))

KINDS = {'Tunic': (Tunic, 'MF', 4), 'Robe': (Robe, 'MF', 4), 'Dress': (Dress, 'F', 4), 'Armor': (Armor, 'MF', 4), 'Furs': (Furs, 'MF', 4), 'Shroud': (Shroud, 'MF', 4), 'Apron': (Apron, 'MF', 4), 'Vest': (Vest, 'MF', 4), 'Coat': (Coat, 'MF', 4)}
if __name__ == '__main__':
    import time, traceback
    if 'mail' in ARGS: reset(); make_mail()
    for k, (f, sexes, n) in KINDS.items():
        for x in sexes:
            for i in range(1, n + 1):
                name = f'{k}{x}_{i}'
                if any(name.startswith(a) for a in ARGS):
                    t = time.time()
                    try: f(name, x, i); print('##', name, round(time.time() - t), 's', flush=True)
                    except Exception: print("!!", name, traceback.format_exc()[-900:], flush=True)
