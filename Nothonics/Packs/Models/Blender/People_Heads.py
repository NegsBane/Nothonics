"""People: heads. bl.sh People_Heads.py HeadM_1 HeadOrc … (beginnings of names), or `atlas` to only put the pictures together again.
Each head has the nodes Head, Eyes, Brows (and Tusks). The skin of all human-like faces is painted and lies in shared pictures, 4 heads in each:
People_FacesA … L. A run keeps the finished tiles in the folder for temporary files; run all heads once before `atlas`."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleFace import *
import tempfile
TILE = 512; TMP = os.path.join(tempfile.gettempdir(), 'nt-people'); os.makedirs(TMP, exist_ok=True)

M = dict(F=False)
W = dict(F=True, wide=.93, jaw=.80, jawz=-.001, chin=.72, chinf=-.004, chinz=.001, cheek=1.03, flesh=1.0, brow=.45, browz=.0012, eye=1.06, tilt=6., nose=.80, nosew=.84, nosez=.0012, bridge=.82, mouth=.95, lipu=1.16, lipl=1.16, mouthz=.0008, fore=-.002, lash=1.6, brown=1., red=.9)
def orc(c, q, e, l, L):
    """A shelf of bone over the eyes, a flat nose, and a jaw like a box that stands out below."""
    k = .72 if q['F'] else 1.; bz = q['browz']
    l([(0, .0985, .1235 + bz), (.022, .1010, .1275 + bz), (.045, .0850, .1255 + bz), (.0600, .052, .1140 + bz)], [.0078 * k, .0095 * k, .0085 * k, .0050], .014)
    e((0, .1050, .0790), (.0150 * k ** .5, .0125, .0095), .010); e((.0165 * k ** .5, .0960, .0765), (.0078, .0100, .0080), .008)
    c.cone((.0580 * k ** .25, .008, .036), (.0350, .084 * k ** .1, .008), .0175 * k, .0165 * k, .024, H); e((0, .0960 * k ** .08, .0060), (.0290 * k ** .5, .0165, .0190 * k ** .5), .022)
    e((0, .0935, .0300), (.0300, .0165, .0100), .014); c.cone((.034, -.026, -.030), (.048, -.020, .070), .024 * k, .026 * k, .035, H)
def dwarf(c, q, e, l, L):
    """A nose like a potato and heavy cheeks."""
    k = .78 if q['F'] else 1.; ny, nz = L['ny'], L['nz']; e((0, ny - .0045, nz + .0020), (.0150 * k, .0125 * k, .0118 * k), .010); e((.0150 * k, ny - .0140, nz - .0010), (.0078 * k, .0100, .0080 * k), .012); l([(0, .090, .112), (0, ny - .008, nz + .012)], [.0085 * k, .0105 * k], .014)
def goblin(c, q, e, l, L):
    """A long hooked nose, hollow cheeks and a chin that ends in a point."""
    k = q['beak']; l([(0, .092, .1090), (0, .094 + .026 * k, .1025), (0, .094 + .045 * k, .0880), (0, .094 + .047 * k, .0880 - .018 * k)], [.0085, .0092, .0082, .0040], .014)
    e((.0110, .1080, .0790), (.0068, .0110, .0070), .008); e((.0640, .0620, .0560), (.0150, .0220, .0190), .032, cut=True)
    c.cone((0, .066, .016), (0, .103, -.008), .0165, .0055, .030, H); l([(.012, .0960, .1270), (.030, .0940, .1285), (.050, .0720, .1290)], [.0040, .0062, .0040], .012); c.cone((.044, .060, .0880), (.064, .020, .0950), .0100, .0080, .018, H)
def flat_skull(d):
    """Low and wide above the brows, for goblins."""
    o = d.copy(); o[:, 2] -= .32 * .010 * np.logaddexp(0, (d[:, 2] - .125) / .010); o[:, 0] *= 1 + .05 * np.exp(-((d[:, 2] - .13) / .035) ** 2); return o
def m(**k): return dict(M, **k)
def f(**k): return dict(W, **k)
ORC = dict(jaw=1.36, jawz=-.004, chin=1.8, chinf=.012, chinz=-.005, brow=2.0, browz=-.004, nose=.80, nosew=1.9, bridge=1.5, mouth=1.42, lipl=1.4, lipu=.8, muzzle=1.8, hood=.8, open=.84, eye=.86, eyey=-.0025, cheek=1.25, fore=-.006, neck=1.08, lips=.35, red=.5, tusks=1.6, shadow=1.5, extra=orc)
ELF = dict(jaw=.86, chin=.78, cheek=1.12, tilt=9., eye=1.08, flesh=.55, nosew=.80, bridge=.85, browshape=(.55, .8), stubble=0., red=.6)
DWARF = dict(extra=dwarf, wide=1.15, jaw=1.20, chin=1.35, nose=1.32, nosew=1.45, bridge=1.5, brow=1.8, cheek=1.40, flesh=1.45, chinz=.004, browshape=(0, 1.9), red=1.5, neck=1.06, age=.35)
GOB = dict(extra=goblin, warp=flat_skull, beak=1., teeth=5, wide=.94, jaw=.80, jawz=.004, chin=.55, chinf=.006, chinz=-.006, nose=1.1, nosew=1.1, eye=1.40, eyex=.003, tilt=10., mouth=1.68, smile=1., flesh=.35, cheek=1.25, lipu=.7, lipl=.8, brow=1.15, lips=.3, red=.5, age=.45, lash=.2, brown=.4, browshape=(.4, .7))
HALF = dict(wide=1.02, flesh=1.35, jaw=.95, nose=.86, nosew=1.05, nosez=.003, eye=1.1, red=1.6, smile=.7, brow=.7, chin=.85)
HEADS = {
    'HeadM_1': m(stubble=.35, crook=.3),                                                                                                    # a good plain face
    'HeadM_2': m(jaw=1.10, chin=1.25, cleft=1, cheek=1.12, brow=1.2, stubble=.75, nose=1.04, browz=-.001, flesh=.7, eye=.97, crook=-.4, lipu=.9),     # hero
    'HeadM_3': m(wide=.95, jaw=.88, chin=.8, nose=1.22, hump=.0022, nosew=.88, eye=.98, flesh=.35, cheek=1.15, mouth=.95, lipu=.75, age=.25, browshape=(.3, .8), crook=.6),    # lean, a scholar
    'HeadM_4': m(age=1., flesh=.75, nose=1.18, nosew=1.12, nosez=-.0015, eye=.95, open=.84, hood=.9, lipu=.62, lipl=.75, mouthz=-.0008, chinf=.003, browshape=(-.2, 1.3), crook=.7, red=1.2, brow=1.15), # old
    'HeadM_5': m(wide=1.07, jaw=1.12, flesh=1.55, nose=1.1, nosew=1.28, bridge=1.15, eye=.93, open=.9, lipl=1.15, chin=1.1, red=1.5, age=.35, stubble=.5, smile=.5, crook=-.5), # a stout innkeeper
    'HeadM_6': m(wide=.96, jaw=.90, chin=.85, chinf=-.002, eye=1.08, nose=.90, nosew=.92, lipu=1.15, lipl=1.15, brow=.7, flesh=1.05, stubble=0., red=1.2, freckles=.7, crook=.3, browshape=(.1, .85)), # young
    'HeadM_7': m(jaw=1.15, chin=1.2, brow=1.5, browz=-.0015, nose=1.0, nosew=1.25, bridge=1.4, hump=.0015, hood=.6, open=.86, cheek=1.1, stubble=1., pock=.6, age=.4, scar=[((.022, .10, .132), (.040, .08, .070), .0011)], mouth=1.05, crook=1.1), # a fighter, broken nose
    'HeadM_8': m(wide=1.02, cheek=1.22, nose=.96, nosew=1.40, bridge=1.1, lipu=1.55, lipl=1.5, muzzle=1.25, mouth=1.08, brow=1.05, eye=1.02, flesh=.8, jaw=1.03, red=.4, lips=.8, stubble=.2, crook=.2), # broad nose, full lips
    'HeadF_1': f(crook=.2),
    'HeadF_2': f(cheek=1.16, jaw=.78, chin=.66, lipu=1.35, lipl=1.32, eye=1.12, nose=.78, nosew=.80, flesh=.8, tilt=8., browshape=(.35, .95), lash=2.), # beautiful
    'HeadF_3': f(wide=.96, nose=1.12, hump=.0018, nosew=.92, eye=1.0, jaw=.95, chin=.88, chinf=-.001, lipu=.9, lipl=1., brow=.6, flesh=.7, lash=1., crook=.5, browshape=(0, 1.1)), # stern
    'HeadF_4': f(age=1., nose=1.02, nosew=1., eye=.96, open=.86, hood=.8, lipu=.62, lipl=.75, flesh=.85, jaw=.92, red=1.1, lash=.5, crook=.5, brow=.7, browshape=(0, .8), chinf=.0),   # old
    'HeadF_5': f(wide=1.02, flesh=1.55, jaw=1.0, chin=.85, nose=.88, nosew=1.08, red=1.6, smile=.8, eye=1.04, lipl=1.2, crook=-.3), # round and merry
    'HeadF_6': f(wide=.93, flesh=1.1, jaw=.84, chin=.70, eye=1.18, nose=.72, nosew=.82, nosez=.0025, freckles=1., red=1.3, mouth=.90, brow=.35, crook=.2), # young, freckles
    'HeadF_7': f(wide=.98, jaw=.98, chin=.95, brow=.9, cheek=1.12, nose=.92, nosew=1., bridge=1.05, lipu=1., age=.3, scar=[((.052, .06, .090), (.036, .085, .058), .0010)], eye=1.02, tilt=5., browshape=(.2, 1.25), crook=.6, lash=.9), # a fighter
    'HeadF_8': f(cheek=1.18, nose=.80, nosew=1.22, bridge=.95, lipu=1.65, lipl=1.55, muzzle=1.2, mouth=1.02, eye=1.1, flesh=.9, red=.35, lips=.85, tilt=7., crook=.2),
}
for n, g in (('M', m), ('F', f)):
    L_ = n == 'F'; soft = dict(jaw=1.18, chin=1.35, chinf=.007, brow=1.45, nose=.76, nosew=1.5, muzzle=1.5, neck=1.04, lash=1.0, eye=.95, tusks=1.1, mouth=1.28) if L_ else {}
    HEADS[f'HeadOrc{n}_1'] = g(**dict(ORC, **soft)); HEADS[f'HeadOrc{n}_2'] = g(**dict({**ORC, **soft, 'tusks': 2.0 if not L_ else 1.4}, scar=[((-.045, .08, .075), (-.018, .1, .058), .0013), ((.02, .1, .135), (.044, .075, .115), .0012)], jawz=-.006, age=.4, nosez=.002, crook=.8, pock=.6)); HEADS[f'HeadOrc{n}_3'] = g(**dict(ORC, **{**soft, 'wide': 1.05, 'cheek': 1.4, 'nose': .92 if not L_ else .85, 'tusks': 1.3 if not L_ else .9}, hump=.002, crook=-.6, browshape=(.4, 1.4), stubble=0 if L_ else .6))
    soft = dict(wide=.92, chin=.66, brow=.3, chinf=-.004) if L_ else dict(wide=.93)
    HEADS[f'HeadElf{n}_1'] = g(**dict(ELF, **soft, nose=.80 if L_ else .98)); HEADS[f'HeadElf{n}_2'] = g(**dict(ELF, **soft, nose=.92 if L_ else 1.14, hump=.0012, open=.88, lipu=1. if L_ else .8, browz=.002, crook=.4)); HEADS[f'HeadElf{n}_3'] = g(**dict(ELF, **{**soft, 'cheek': 1.28, 'eye': 1.14, 'flesh': .35}, tilt=12., nose=.76 if L_ else .92, lipl=1.25, mouth=.92))
    soft = dict(wide=1.10, nose=1.12, nosew=1.36, brow=.95, jaw=1.06, chin=1.05, bridge=1.15, cheek=1.3, age=.15, browshape=(0, 1.3)) if L_ else {}
    HEADS[f'HeadDwarf{n}_1'] = g(**dict(DWARF, **soft)); HEADS[f'HeadDwarf{n}_2'] = g(**dict(DWARF, **{**soft, 'age': .9 if not L_ else .6, 'nose': 1.5 if not L_ else 1.15, 'browshape': (-.2, 1.9 if not L_ else 1.2)}, nosez=-.003, hood=.6, open=.9, crook=.5)); HEADS[f'HeadDwarf{n}_3'] = g(**dict(DWARF, **{**soft, 'flesh': 1.8, 'nosew': 1.7 if not L_ else 1.4}, nosez=.002, hump=.0, smile=.8, eye=1.06, crook=-.5))
HEADS.update({
    'HeadGoblin_1': m(**GOB), 'HeadGoblin_2': m(**dict(GOB, beak=.68, nosew=1.5, wide=1.04, jaw=.95, eye=1.52, flesh=.7, smile=-.4, crook=1.)), 'HeadGoblin_3': m(**dict(GOB, beak=1.3, eye=1.22, age=.95, open=.85, hood=.7, chinf=.012, crook=.8, teeth=5)),
    'HeadHalfling_1': m(**dict(HALF, crook=.3)), 'HeadHalfling_2': f(**dict(HALF, wide=.98, jaw=.90, chin=.72, nose=.74, nosew=.92, brow=.35, eye=1.18, freckles=.8)), 'HeadHalfling_3': m(**dict(HALF, age=.8, flesh=1.2, nose=1.02, nosew=1.2, stubble=.3, crook=.5, red=1.8, hood=.4)),
    'HeadGiantkin_1': m(wide=1.06, jaw=1.3, chin=1.6, chinf=.008, chinz=-.004, brow=1.9, browz=-.003, nose=1.25, nosew=1.45, bridge=1.5, eye=.84, eyey=-.002, hood=.8, open=.85, mouth=1.2, lipl=1.2, neck=1.12, age=.5, stubble=.6, pock=.7, crook=.7), 'HeadGiantkin_2': m(wide=1.1, jaw=1.22, chin=1.3, brow=1.7, browz=-.002, nose=1.4, nosez=-.004, nosew=1.7, bridge=1.3, eye=.86, open=.9, mouth=1.25, flesh=1.5, neck=1.12, age=.7, smile=.5, crook=-.6, red=1.3),
    'HeadStitched_1': m(stitched=1, tone=(.86, 1., .84), jaw=1.18, chin=1.3, brow=1.5, browz=-.002, hood=.9, open=.8, red=.1, lips=.4, crook=1.4, flesh=.3, shadow=1.8), 'HeadStitched_2': m(stitched=2, tone=(.90, .97, 1.), wide=.96, cheek=1.25, flesh=0., nose=.9, open=1.1, eye=1.05, red=.1, lips=.5, crook=-1.2, shadow=2., mouth=1.1),
    'HeadCyclops_1': m(eyex=-.0318, eyey=.0095, eyez=.002, eye=1.75, tilt=0., open=.95, nosetop=.086, nose=.95, nosew=1.4, bridge=1.2, nosez=-.004, jaw=1.15, chin=1.3, brow=1.1, browz=.0135, mouth=1.15, one=1, browshape=(0, 1.5), crook=.4), 'HeadCyclops_2': m(eyex=-.0318, eyey=.0095, eyez=.004, eye=1.9, tilt=0., open=.8, hood=.6, nosetop=.084, nose=1.2, nosew=1.7, nosez=-.007, jaw=1.25, chin=1.6, chinf=.006, brow=1.5, browz=.0125, mouth=1.3, lipl=1.4, one=1, age=.6, browshape=(0, 1.9), crook=-.8, tusks=.6),
    'HeadManyEyes_1': m(eyes=0, brow=.5, more=[dict(eyez=-.002), dict(eyex=-.0125, eyey=.011, eyez=.023, eye=.58, tilt=-6.), dict(eyex=.0125, eyey=-.0050, eyez=.027, eye=.56, tilt=20.), dict(eyex=-.0318, eyey=.0105, eyez=.045, eye=.72, tilt=0.)], nose=.8, nosew=.8, red=.1, flesh=.3, mouth=1.1, lips=.4, brown=0., browshape=(0, 0.), stubble=0., shadow=1.4), 'HeadManyEyes_2': m(eyes=0, brow=.4, nosetop=.088, more=[dict(eyex=-.002, eyez=-.010, eye=.90, tilt=8.), dict(eyex=-.0135, eyey=.012, eyez=.014, eye=.58, tilt=0.), dict(eyex=.0115, eyey=-.0045, eyez=.015, eye=.52, tilt=16.), dict(eyex=-.0165, eyey=.008, eyez=.036, eye=.48, tilt=0.), dict(eyex=.0055, eyey=-.0015, eyez=.037, eye=.42, tilt=16.)], nose=.7, nosew=.8, red=.1, flesh=.1, cheek=1.2, mouth=.9, lips=.4, brown=0., browshape=(0, 0.), shadow=1.6),
})
for h in HEADS.values(): [h.setdefault(k, v) for k, v in {**BASE, 'tusks': 0., 'one': 0, 'stitched': 0}.items()]
ORDER = [n for n in HEADS if n[4] in 'MF' and n[5] == '_'] + [n for n in HEADS if n.startswith(('HeadElf', 'HeadDwarf', 'HeadHalfling'))] + ['HeadGoblin_1'] + [n for n in HEADS if n.startswith(('HeadOrc', 'HeadGoblin_2', 'HeadGoblin_3', 'HeadGiantkin', 'HeadStitched', 'HeadCyclops', 'HeadManyEyes'))]
def place_of(n): i = ORDER.index(n); return 'People_Faces' + 'ABCDEFGHIJKL'[i // 4], i % 2, i % 4 // 2

def strip(name, rows, material, uv=None):
    """Rows of points, joined by faces. uv: the same rows, or None for meters."""
    n = len(rows[0]); V = np.concatenate([np.asarray(r, float) for r in rows]); F = [(i * n + j, i * n + j + 1, (i + 1) * n + j + 1, (i + 1) * n + j) for i in range(len(rows) - 1) for j in range(n - 1)]
    if uv is None: s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(rows[0], axis=0), axis=1))]); uv = [np.stack([np.full(n, i * .006), s], 1) for i in range(len(rows))]
    u = np.concatenate(uv); o = new(name, V, F, material, [u[k] for q in F for k in q]); o.data.shade_smooth(); return o
def eyeball(E, r, name='Eyes', material='Eye@eyes', glow=0):
    """The front half of an eye. The iris is in the middle of the picture; its width is that of the ball."""
    rows = [[E + r * np.array([math.sin(a) * math.sin(b), math.cos(a) * (1 + .0), math.sin(a) * math.cos(b)]) for b in np.linspace(0, math.tau, 17)] for a in np.radians([0, 9, 18, 27, 34, 46, 62, 84])]; uv = [np.array([[.5 + .5 * a / 90 * math.sin(b), .5 + .5 * a / 90 * math.cos(b)] for b in np.linspace(0, math.tau, 17)]) for a in (0, 9, 18, 27, 34, 46, 62, 84)]; o = strip(name, rows, material, uv); o.data.flip_normals(); z = (co(o)[:, 2] - E[2]) / r; paint(o, 1 - .55 * smooth(z, .02, .42) - .15 * smooth(-z, .25, .5)); return o
def lashes(q, n, side):
    """A soft fringe at the upper lid, a card of fine hair."""
    L = lm(q); u = np.linspace(-.86, 1.03, 11); up, _ = lid_lines(q, u); t = math.radians(q['tilt']); r0 = L['lid'] - .0002; ln = .0024 + .0018 * min(q['lash'], 2.); rows = [[], []]
    for a, z in zip(u, up):
        x = a * L['half']; X = x * math.cos(t) - z * math.sin(t); Z = x * math.sin(t) + z * math.cos(t); g = X / L['lid']; k = math.sqrt(max(0, 1 - (Z / L['lid']) ** 2)); d = np.array([math.sin(g) * k, math.cos(g) * k, Z / L['lid']]); p = L['E'] + d * r0; s = ln * (.45 + .55 * smooth(np.array(a), -.9, .7)); tip = p + s * (np.array([d[0] * .5 + .35 * max(a, 0), d[1] * .85, .42 + .1 * a])); rows[0].append(p + [0, 0, .0003]); rows[1].append(tip)
    o = strip('lash', [np.array(r) * [side, 1, 1] + HO for r in rows], n, [np.stack([np.full(11, .8765 + .121 * i), np.linspace(.47, .03, 11)], 1) for i in (0, 1)]); paint(o, np.full(22, .30)); return o
def brows(q, F, side):
    B = brow_line(q); T = np.linspace(0, 1, 13); X = np.interp(T, np.linspace(0, 1, 9), B[:, 0]); Zc = np.interp(X, B[:, 0], B[:, 2]); H_ = np.interp(X, B[:, 0], B[:, 3]); rows = []
    H_ = np.full(13, H_.max() * 1.25) # the shape tapers in the picture
    for a, lift in ((1., .0002), (.33, .0005), (-.33, .0005), (-1., .0002)):
        P = np.stack([X, np.full(13, .10), Zc + a * H_], 1) + HO
        for _ in range(12): P[:, 1] -= np.clip(F(P), -.006, .006)
        G = (F(P + [.001, 0, 0]) - F(P - [.001, 0, 0])) / .002; Gy = (F(P + [0, .001, 0]) - F(P - [0, .001, 0])) / .002; N = np.stack([G, Gy, 0 * G], 1); N /= np.linalg.norm(N, axis=1, keepdims=True); rows.append(P + N * lift)
    U = [np.stack([np.full(13, .876 + .123 * i / 3), np.linspace(.995, .505, 13)], 1) for i in range(4)]
    if side < 0: rows = [r * [-1, 1, 1] for r in rows][::-1]; U = U[::-1]
    o = strip('Brows', rows, 'People_Hair@hair', U); paint(o, np.full(52, .75)); return o
def tusk(q, F, side):
    L = lm(q); k = q['tusks']; x = L['mw'] * .66; z = L['mz'] - .002; P = np.array([[x, .11, z]]) + HO
    for _ in range(12): P[:, 1] -= np.clip(F(P), -.006, .006)
    b = P[0]; o = tube(curve([b + [0, -.006, -.007], b + [.0005, .0002, -.001], b + [.0025, .0035, .009 * k], b + [.0015, .0025, .019 * k]], 3), [.0042, .0043, .0042, .0041, .0039, .0036, .0032, .0026, .0018, .0006], 7, 'Bone', 'Tusks'); V = co(o); V[:, 0] *= side; put(o, V)
    if side < 0: o.data.flip_normals()
    return o

def fangs(q, F):
    """Small pointed teeth that show between the lips: the upper ones hang, the lower ones stand."""
    L = lm(q); r = np.random.RandomState(q['teeth']); o = []; n = q['teeth']
    for i, x in enumerate(np.linspace(-.84, .84, 2 * n + 1) * L['mw']):
        z = lips_at(q, np.array([abs(x)]))[1][0]; d = 1 if i % 2 else -1; P = np.array([[x + r.uniform(-.0006, .0006), .13, z]]) + HO; k = r.uniform(.75, 1.2) * (1.5 if i % 4 == 1 else 1.1)
        for _ in range(14): P[:, 1] -= np.clip(F(P), -.008, .008)
        b = P[0]; o.append(tube([b + [0, -.0035, -.0012 * d], b + [0, .0005, .0012 * d], b + [0, .0011, .0040 * d * k], b + [0, .0006, .0076 * d * k]], [.0025, .0024, .0016, .0002], 6, 'Bone', 'Tusks'))
    return o

def bake(low_, high, what, size=TILE):
    """From the fine mesh onto the light one: the colors of the fine one, or its relief."""
    s = bpy.context.scene; im = bpy.data.images.new('b', size, size, float_buffer=True, is_data=True); mt = bpy.data.materials.new('b'); mt.use_nodes = True; t = mt.node_tree; n = t.nodes.new('ShaderNodeTexImage'); n.image = im; t.nodes.active = n; keep = list(low_.data.materials); low_.data.materials.clear(); low_.data.materials.append(mt)
    mh = bpy.data.materials.new('h'); mh.use_nodes = True; t = mh.node_tree; t.nodes.clear(); a = t.nodes.new('ShaderNodeVertexColor'); a.layer_name = what; e = t.nodes.new('ShaderNodeEmission'); o = t.nodes.new('ShaderNodeOutputMaterial'); t.links.new(a.outputs[0], e.inputs[0]); t.links.new(e.outputs[0], o.inputs[0]); high.data.materials.clear(); high.data.materials.append(mh)
    s.cycles.samples = 1 if what != 'Normal' else 4; s.cycles.use_denoising = False; act(low_, high); high.select_set(True); bpy.context.view_layer.objects.active = low_; b = s.render.bake; b.use_selected_to_active = True; b.cage_extrusion = .004; b.max_ray_distance = .012; b.margin = 6
    bpy.ops.object.bake(type='NORMAL' if what == 'Normal' else 'EMIT'); A = np.empty(size * size * 4, np.float32); im.pixels.foreach_get(A); low_.data.materials.clear(); [low_.data.materials.append(x) for x in keep]; bpy.data.images.remove(im); return A.reshape(size, size, 4)[..., :3]

def make(n):
    q = HEADS[n]; s = reset(ORDER.index(n)); F = face(q); high = surface(F, HO + [-.115, -.135, -.088], HO + [.115, .165, .235], .0030, 'high', fine=1)
    high = trim_to(high, lambda P: neck_line(P, .022))
    l = low_face(high, 2900, q); l.name = 'Head'; modify_high = copy(high); act(modify_high); modify(modify_high, 'SUBSURF', levels=1, subdivision_type='SIMPLE'); put(modify_high, project(co(modify_high), F, 2)); bpy.data.objects.remove(high); high = modify_high; high.data.shade_smooth()
    P = co(high); N = F.grad(P, .0006); C, R = hue(q, P, N, F)
    if q['stitched']: C = stitch(q, P - HO, C)
    for k, A in (('Skin', C), ('Rough', np.stack([np.ones(len(R)), R, 0 * R], 1))): high.data.color_attributes.new(k, 'FLOAT_COLOR', 'POINT').data.foreach_set('color', np.concatenate([A, np.ones((len(A), 1))], 1).astype(np.float32).ravel())
    p = co(l); set_normals(l, F.grad(p, .0016)); me = l.data; me.uv_layers.new(name='UVMap'); lay = me.uv_layers['UVMap'].data
    for f_ in me.polygons: i = list(f_.loop_indices); v = p[[me.loops[k].vertex_index for k in i]]; side = 1 if v[:, 0].mean() > 0 else -1; [setattr(lay[k], 'uv', w) for k, w in zip(i, head_uv(v, side).tolist())]
    set_, col, row = place_of(n); np.savez_compressed(os.path.join(TMP, n + '.npz'), color=bake(l, high, 'Skin'), rough=bake(l, high, 'Rough')[..., 1], normal=bake(l, high, 'Normal')); bpy.data.objects.remove(high)
    face_mat = set_ + '@skin'; l.data.materials.append(mat(face_mat)); parts = []
    for q_ in eyes_of(q):
        if q_['lash'] > 0: parts += [lashes(q_, 'People_Hair@hair', s_) for s_ in ((1, -1) if abs(lm(q_)['E'][0]) > .001 else (1,))]
    d = l.data.uv_layers.active.data
    for w in d: w.uv = ((col + .004 + .992 * w.uv.x) / 2, (row + .004 + .992 * w.uv.y) / 2)
    g = np.array([w.vector for w in l.data.corner_normals]); L0 = co(l); up = np.zeros_like(L0); np.add.at(up, np.array([k.vertex_index for k in l.data.loops]), g); up /= np.maximum(np.linalg.norm(up, axis=1, keepdims=True), 1e-9); put(l, L0 + up * (.0005 * smooth(-neck_line(L0), .0, .012))[:, None]) # the neck lies on that of the body
    objs = [l]; balls = []
    for q_ in eyes_of(q): E = lm(q_)['E']; r = lm(q_)['ball']; balls += [eyeball(E * [s_, 1, 1] + HO, r) for s_ in ((1, -1) if abs(E[0]) > .001 else (1,))]
    if balls: objs.append(join(balls, 'Eyes'))
    if q['browshape'][1] > 0: parts += [brows(q, F, 1), brows(q, F, -1)]
    if parts: objs.append(join(parts, 'Brows'))
    if q['tusks']: objs.append(join([tusk(q, F, 1), tusk(q, F, -1)], 'Tusks'))
    if q['teeth']: objs.append(join(fangs(q, F), 'Tusks'))
    for o in objs: put(o, crooked(q, co(o))); skin(o, rigid='head') if o.name != 'Head' else skin(o, W=head_weights(co(o)), soften_=3)
    ship(n, objs, floor=.62, reach=.05, head=True)
def head_weights(P):
    """The neck bends between chest and skull; the face is rigid."""
    p = P - HO; W = np.zeros((len(P), 17)); h = np.clip(smooth(p[:, 2] + .55 * np.maximum(p[:, 1], 0), -.050, .012), 0, 1); c = smooth(-p[:, 2], .055, .10) * .5; W[:, JOINTS.index('head')] = h; W[:, JOINTS.index('neck')] = (1 - h) * (1 - c); W[:, JOINTS.index('chest')] = (1 - h) * c; return W
def swell(q, P):
    """Makes eyes, nose and mouth larger, so that more triangles stay there when a face is made lighter."""
    L = lm(q); p = P - HO; D = np.zeros_like(p); spots = [(lm(k)['E'] * [1, 1.15, 1], .022, 1.1) for k in eyes_of(q)] + [(np.array([.008, .095, L['nz']]), .022, .75), (np.array([.012, .085, L['mz']]), .025, .85)]
    for c, r, k in spots: d = p - c; D += d * (k * np.exp(-((d / r) ** 2).sum(1)))[:, None]
    back = smooth(p[:, 1], .02, -.03)[:, None]; return P + D - .25 * back * (p - [0, 0, .12]) * smooth(p[:, 2:3], .0, .06)
def low_face(high, triangles, q):
    """Half of the face is made lighter and mirrored."""
    V, T = arrays(high); V, T, _, up = split(V, T, V[:, 0]); V, T = tidy(V, T[up]); V[np.abs(V[:, 0]) < 1e-6, 0] = 0; o = build('Head', swell(q, V), T); decimate(o, triangles // 2); W_ = co(o); X = W_.copy()
    for _ in range(40): X += .6 * (W_ - swell(q, X))
    X[W_[:, 0] < 4e-4, 0] = 0; put(o, X); modify(o, 'MIRROR', use_axis=(True, False, False), merge_threshold=1e-4); return weld(o, 1e-5)
def stitch(q, p, C):
    """Skins of different people, sewn together with dark thread."""
    seams = [((-.075, .02, .165), (.045, .085, .150)), ((.045, .085, .150), (.052, .07, .06)), ((-.06, .05, .075), (-.018, .1, .035))] if q['stitched'] == 1 else [((0, .09, .20), (.002, .1, .128)), ((-.07, .03, .06), (-.026, .095, .05)), ((.026, .095, .05), (.07, .03, .055)), ((-.06, .05, .145), (-.012, .1, .150))]
    for i, (a, b) in enumerate(seams):
        a, b = np.array(a), np.array(b); l = np.linalg.norm(b - a); t = np.clip(((p - a) @ (b - a)) / l ** 2, 0, 1); off = p - a - t[:, None] * (b - a); r = np.linalg.norm(off * [1, .25, 1], axis=1) + .0006 * noise(p * 150, i); C = C * (1 - .55 * np.exp(-(r / .0011) ** 2)[:, None] * [.6, 1, 1]) * (1 - .3 * np.exp(-(r / .005) ** 2)[:, None] * [0, .8, .6]); st = np.abs(((t * l) / .0062) % 1 - .5); C = np.where(((st < .10) & (r < .0044) & (t > .02) & (t < .98))[:, None], .05, C)
    side = smooth(p[:, 0] + .01 * noise(p * 40, 5), -.02 if q['stitched'] == 1 else .0, .004)[:, None] * smooth(p[:, 2], .06, .065)[:, None]; return C * (1 + side * (np.array([.93, .86, .80]) - 1))

def skin_mean():
    f_ = os.path.join(ASSETS, 'Materials', 'Skin', 'Color.jpg')
    if not os.path.exists(f_): return np.array([.76, .70, .66]), .6
    im = bpy.data.images.load(f_); a = np.empty(im.size[0] * im.size[1] * 4, np.float32); im.pixels.foreach_get(a); a = a.reshape(-1, 4)[:, :3]; a = np.where(a < .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4); return a.mean(0), .6
def save(name, kind, A, data=False):
    d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True); h, w = A.shape[:2]; im = bpy.data.images.new('s', w, h, is_data=data); im.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; im.pixels.foreach_set(np.concatenate([A, np.ones((h, w, 1))], 2).astype(np.float32).ravel()); s = bpy.context.scene; s.render.image_settings.file_format = 'JPEG'; s.render.image_settings.quality = 88; s.view_settings.view_transform = 'Standard' if not data else 'Raw'; im.filepath_raw = os.path.join(d, kind + '.jpg'); im.file_format = 'JPEG'; im.save(quality=88) if 'quality' in im.bl_rna.functions['save'].parameters else im.save(); bpy.data.images.remove(im)
def atlas(sets=tuple('People_Faces' + c for c in 'ABCDEFGHIJKL')):
    base, _ = skin_mean(); srgb = lambda x: np.where(x < .0031308, x * 12.92, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - .055)
    for s_ in sets:
        S = TILE * 2; C = np.ones((S, S, 3), np.float32) * srgb(base); N = np.ones((S, S, 3), np.float32) * [.5, .5, 1]; O = np.ones((S, S, 3), np.float32) * [1, .58, 0]
        for n in ORDER:
            t, c, r = place_of(n); f_ = os.path.join(TMP, n + '.npz')
            if t != s_ or not os.path.exists(f_): continue
            z = np.load(f_); sl = (slice(r * TILE, (r + 1) * TILE), slice(c * TILE, (c + 1) * TILE)); k = z['color']; hit = k.sum(2) > .001; col = np.where(hit[..., None], k, 1.); col[:9, :9] = .035; C[sl] = srgb(np.clip(col * base, 0, 1)); nn = z['normal']; N[sl] = np.where((nn[..., 2] > .2)[..., None], nn, [.5, .5, 1]); O[sl][..., 1] = np.where(hit, z['rough'], .58)
        save(s_, 'Color', C); save(s_, 'Normal', N, True); save(s_, 'ORM', O, True); json.dump({'meters': 1, 'tintable': True}, open(os.path.join(ASSETS, 'Materials', s_, 'material.json'), 'w'))
def refresh():
    for im in bpy.data.images:
        if im.source == 'FILE' and 'People_Faces' in im.filepath: im.reload()
if __name__ == '__main__':
    if ARGS == ['atlas']: reset(); atlas()
    else:
        for n in ORDER:
            if any(n.startswith(a) for a in ARGS):
                try: make(n)
                except Exception: import traceback; print('!!', n, traceback.format_exc()[-900:], flush=True)
        atlas()
