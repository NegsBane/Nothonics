"""Who they are: the numbers of each head of People_OwnHeads.py, by race. The first of each is the one that everybody starts with, and the one that pleases most;
the others are other people, and not the same one with a longer nose. Halflings have the faces of humans. What the numbers do stands in PeopleVisage.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleVisage import *

TURN = ((61, 84, 9, 15, -4.0), (46, 57, 10, 11, -.6), (43, 84, 9, 7, .7)) # the cheek of a woman turns to the side at the cheekbone
W = dict(F=True, hills=TURN, open=.95, nose=.84, nosew=.76, noseu=.0012, bridge=.82, smile=.2, lipu=1.3, lipl=1.3, mouth=0.874, cheek=1.05, flesh=1.1, fold=1.25, jaw=.89, chin=.76, chinf=.0012, wide=.985, eye=1.18, tilt=6.5, browshape=(.15, 1.25), browh=.0010)
M = dict(F=False, nose=1.04, nosew=.98, smile=.1, lipu=.92, lipl=1.0, mouth=1.06, eye=.97, open=.86, tilt=3.5, browshape=(.1, 1.))
def f(**k): return {**OWN, **W, **k}
def m(**k): return {**OWN, **M, **k}
def orc(c, q, e, l, L):
    """A shelf of bone over the eyes of a man, and a jaw like a box that stands forward."""
    bz = q['browz']; z = L['E'][2]
    if q['F']: c.cone((.0480, .004, .0395), (.0240, .078, L['cz']), .0110, .0090, .030, H); return
    k = q['brow'] / 1.9; l([(0, .0905, z + .0165 + bz), (.021, .0945, z + .0175 + bz), (.043, .0815, z + .0165 + bz), (.0570, .054, z + .0090 + bz)], [.0100 * k, .0122 * k, .0110 * k, .0060], .024)
    s = q['jaw'] / 1.34; c.cone((.0555 * s, .006, .0270), (.0330 * s, .086, L['cz'] - .001), .0150, .0150, .026, H); e((0, .0915 + q['chinf'] * .6, L['cz'] - .001), (.0300, .0160, .0135), .016)
def dwarf(c, q, e, l, L):
    """Broad bones: a strong brow and a heavy jaw."""
    if not q['F']: z = L['E'][2] + q['browz']; l([(.004, .0935, z + .0140), (.024, .0950, z + .0165), (.045, .0800, z + .0142)], [.0052, .0062, .0050], .014)
HUMAN = {
    'F': [f(), # oval and open
          f(wide=.97, cheek=1.30, flesh=1.0, jaw=.82, chin=.58, chinz=.0012, eye=1.26, tilt=11.5, nose=.76, nosew=.68, nosez=.0010, noseu=.0018, lipu=1.45, lipl=1.39, mouth=0.808, browshape=(.45, 1.05), browarch=1.7, browh=.0022), # fine bones, a heart
          f(wide=.95, cheek=1.22, hollow=.25, flesh=.85, jaw=.96, chin=.82, chinz=-.0062, mouthz=-.0030, nosez=-.0020, nose=1.04, nosew=.72, hump=.0013, bridge=.95, lipu=1.02, lipl=1.14, eye=1.00, tilt=5.5, browarch=1.7, browh=.0020, browshape=(.1, 1.0), bow=.8), # long and proud
          f(wide=1.02, jaw=1.13, chin=1.03, chinsq=.5, chinz=-.0020, cheek=1.18, flesh=.9, nose=.95, nosew=.88, bridge=1.02, mouth=0.996, lipu=1.18, lipl=1.27, eye=.99, tilt=4., open=.94, browarch=.45, browh=-.0008, browshape=(.1, 1.6), man=.18), # strong
          f(wide=1.05, flesh=1.75, cheek=1.10, jaw=1.08, chin=.88, chinz=.0020, nose=.82, nosew=.92, nosez=.0010, noseu=.0020, smile=.75, mouth=0.921, lipu=1.23, eye=1.08, tilt=5., browshape=(.1, 1.15), lower=.92), # round and merry
          f(wide=.98, flesh=1.3, jaw=.93, chin=.70, chinz=.0030, mouthz=.0014, eye=1.25, tilt=4.5, nose=.68, nosew=.74, nosez=.0024, noseu=.0028, mouth=0.752, lipu=1.23, browshape=(.25, .95), browh=.0026), # small nose, large eyes
          f(wide=1.01, cheek=1.28, jaw=1.02, chin=.86, nose=.82, nosew=1.18, bridge=.92, wing=1.05, lipu=1.68, lipl=1.55, lipf=.0010, muzzle=1.10, mouth=0.987, eye=1.08, tilt=8., browshape=(.25, 1.2), browarch=1.2, bow=.8), # full lips, a broad nose
          f(wide=1.04, cheek=1.28, flesh=1.35, jaw=.99, chin=.74, chinz=.0010, nose=.72, nosew=.94, bridge=.62, root=-.0016, eye=1.05, tilt=10., open=.92, fold=.52, hood=.22, lipu=1.3, lipl=1.27, mouth=0.827, browshape=(.1, 1.15), browarch=.8, browh=.0018)], # high cheeks, a low bridge
    'M': [m(), # even and calm
          m(jaw=1.10, chin=1.22, chinf=.0030, chinsq=.8, cheek=1.18, hollow=.25, brow=1.25, flesh=.8, nose=1.08, lipl=1.1, browshape=(.25, 1.25), browarch=.7, eye=.98), # a hero from a tale
          m(wide=.94, jaw=.90, chin=.86, chinz=-.0050, mouthz=-.0022, nosez=-.0014, flesh=.6, cheek=1.18, hollow=.55, nose=1.24, hump=.0018, nosew=.84, lipu=.72, lipl=.85, mouth=.98, browshape=(.35, .85), browarch=1.5, browh=.0012), # lean, a scholar
          m(wide=1.04, jaw=1.14, chin=1.15, brow=1.55, browz=-.0014, nose=1.14, nosew=1.14, bridge=1.28, hump=.0014, hood=.35, open=.78, cheek=1.18, hollow=.3, age=.35, mouth=1.08, lipu=.75, browshape=(-.05, 1.45), browarch=.4), # weathered
          m(wide=1.08, jaw=1.14, flesh=1.9, chin=1.1, nose=1.04, nosew=1.22, bridge=1.12, eye=.94, lipl=1.2, smile=.5, age=.12, browshape=(.05, 1.15)), # stout
          m(wide=.96, jaw=.92, chin=.88, chinf=-.0008, man=.55, flesh=1.1, eye=1.10, open=.94, tilt=5., nose=.94, nosew=.84, lipu=1.25, lipl=1.25, mouth=.98, browshape=(.2, .95), browh=.0008), # young and gentle
          m(wide=1.03, cheek=1.28, jaw=1.04, nose=1.0, nosew=1.38, bridge=1.05, lipu=1.75, lipl=1.6, lipf=.0010, muzzle=1.14, mouth=1.10, eye=1.02, open=.88, browshape=(.15, 1.1), bow=.7), # broad nose, full lips
          m(wide=1.05, cheek=1.30, jaw=1.03, chin=1.0, nose=.90, nosew=1.10, bridge=.74, root=-.0014, eye=.96, open=.80, fold=.55, hood=.28, tilt=7.5, lipu=1.05, lipl=1.1, browshape=(.15, 1.15), browarch=.6, brow=.85)]} # high cheeks
def more(make, base, *kinds): return [make(**{**base, **k}) for k in kinds]
EF = dict(wide=.96, cheek=1.28, hollow=.12, flesh=1.0, fold=1.3, jaw=.83, chin=.62, chinz=-.0016, eye=1.26, tilt=11.5, nose=.82, nosew=.64, bridge=.80, lipu=1.27, lipl=1.27, mouth=0.827, browshape=(.75, 1.0), browarch=1.25, browh=.0022)
EM = dict(man=.62, wide=.97, cheek=1.28, hollow=.30, flesh=.85, jaw=.94, chin=.86, eye=1.05, open=.92, tilt=10., nose=1.0, nosew=.76, bridge=.92, lipu=1.05, lipl=1.1, mouth=1.0, browshape=(.80, .95), browarch=.9, browh=.0012)
DF = dict(extra=dwarf, man=.22, wide=1.09, cheek=1.25, flesh=1.5, jaw=1.15, chin=1.0, nose=.94, nosew=1.10, bridge=1.05, noseu=.0010, lipu=1.25, lipl=1.27, mouth=0.959, eye=1.05, tilt=4.5, browshape=(.05, 1.6), browarch=.6, smile=.3)
DM = dict(extra=dwarf, wide=1.12, cheek=1.32, flesh=1.2, jaw=1.24, chin=1.32, chinf=.0035, nose=1.26, nosew=1.45, bridge=1.35, brow=1.45, browz=-.0012, eye=.98, open=.84, mouth=1.10, smile=-.1, age=.25, browshape=(-.05, 1.75), browarch=.5)
OF = dict(extra=orc, man=.10, wide=1.05, cheek=1.45, hollow=.35, jaw=.97, chin=.86, chinf=.0020, chinsq=.1, brow=1.0, nose=.90, nosew=1.46, bridge=1.30, root=-.0014, nosez=.0016, mouth=1.034, lipu=1.45, lipl=1.5, lipf=.0016, muzzle=1.22, smile=-.05, eye=1.06, open=.90, hood=.25, tilt=9.5, browshape=(.40, 1.35), browarch=.55, browh=-.0010)
OM = dict(extra=orc, wide=1.10, cheek=1.40, hollow=.2, jaw=1.30, chin=1.55, chinf=.0100, chinz=-.0030, chinsq=1., mouthz=-.0008, brow=2.0, browz=-.0042, browh=-.0032, socket=1.9, nose=.90, nosew=2.05, bridge=1.75, root=-.0020, nosez=.0010, mouth=1.34, lipu=.80, lipl=1.45, lipf=.0022, muzzle=1.52, smile=-.55, eye=.80, open=.76, hood=.35, tilt=8., fore=-.003, age=.6, browshape=(.85, 1.55), browarch=.1)
GF = dict(wide=1.01, flesh=1.35, cheek=1.22, fold=1.25, jaw=.86, chin=.64, chinz=.0020, mouthz=.0010, eye=1.39, tilt=7., nose=.80, nosew=.84, nosez=.0016, noseu=.0028, bridge=.78, mouth=0.808, lipu=1.25, browshape=(.45, 1.05), browh=.0030, smile=.4)
GM = dict(man=.75, wide=1.04, flesh=1.0, cheek=1.28, jaw=1.00, chin=1.02, chinz=.0014, nose=1.62, nosew=1.45, droop=.0030, hump=.0014, bridge=1.25, nosez=-.0010, mouthz=-.0016, eye=1.18, open=.90, brow=1.15, age=.40, mouth=1.10, lipu=.85, smile=.35, browshape=(.25, 1.55), browh=.0016)
FF = dict(wide=.975, cheek=1.35, hollow=.18, flesh=.95, fold=1.25, jaw=.85, chin=.68, chinz=-.0008, eye=1.20, tilt=10., nose=.86, nosew=.68, bridge=.86, lipu=1.4, lipl=1.36, mouth=0.865, browshape=(.60, 1.15), browarch=1.1, browh=.0012)
FM = dict(wide=.99, cheek=1.40, hollow=.60, flesh=.55, jaw=1.04, chin=1.05, chinf=.0024, chinsq=.4, brow=1.25, nose=1.10, nosew=.86, bridge=1.08, eye=1.00, open=.84, tilt=8., lipu=.95, lipl=1.1, browshape=(.70, 1.15), browarch=.5)
HEADS = {f'HeadOwnHuman{s}_{i + 1}': q for s in 'FM' for i, q in enumerate(HUMAN[s])}
for name, (a, b) in dict(
        Elf=(more(f, EF, {}, dict(wide=.94, chinz=-.0060, mouthz=-.0028, nosez=-.0018, nose=1.0, hump=.0010, hollow=.35, flesh=.8, jaw=.95, chin=.78, lipu=1.05, lipl=1.17, eye=1.06, tilt=8.5, browarch=1.8, browshape=(.4, .85)), dict(cheek=1.35, hollow=.0, eye=1.28, tilt=14., nose=.72, nosez=.0016, noseu=.0024, mouth=0.752, chin=.58, chinz=.0016, lipu=1.45, flesh=1.2)),
             more(m, EM, {}, dict(man=.95, nose=1.20, hump=.0015, jaw=1.02, chin=1.04, brow=1.2, lipu=.80, hollow=.7, browarch=.5, eye=1.02), dict(man=.35, eye=1.20, tilt=12., nose=.90, jaw=.90, chin=.78, lipu=1.35, lipl=1.3, hollow=.2))),
        Dwarf=(more(f, DF, {}, dict(man=.45, nose=1.14, nosew=1.24, brow=1.2, jaw=1.28, chin=1.2, flesh=1.1, smile=-.05, age=.18, browarch=.35, lipu=1.1), dict(flesh=2.0, smile=.8, eye=1.14, nose=.86, nosew=1.02, noseu=.0024, nosez=.0012, chinz=.0016, jaw=1.10, chin=.9)),
               more(m, DM, {}, dict(nose=1.50, nosew=1.60, droop=.0014, age=.6, hood=.5, flesh=.9, hollow=.3, brow=1.7), dict(flesh=1.8, nose=1.12, nosew=1.60, noseu=.0016, smile=.5, brow=1.15, age=.1, eye=1.04, browarch=1.1))),
        Orc=(more(f, OF, {}, dict(man=.6, jaw=1.28, brow=1.5, nosew=1.62, bridge=1.5, age=.20, lipu=1.2, open=.80, hood=.45, browarch=.1), dict(man=.15, jaw=1.10, chin=.96, nosew=1.26, nose=.92, cheek=1.45, eye=1.12, tilt=11., lipu=1.55, browarch=.8, hood=.15, brow=1.0)),
             more(m, OM, {}, dict(wide=1.02, nose=1.12, hump=.0042, nosew=1.50, bridge=1.35, droop=.0022, hollow=1.6, flesh=.1, cheek=1.9, age=1., jaw=1.08, chin=1.30, chinz=-.0070, mouthz=-.0026, brow=1.85, eye=.76, tilt=11., smile=-.8, browshape=(1.5, 1.0)), dict(wide=1.16, flesh=1.9, jaw=1.42, chin=1.80, chinf=.0075, brow=1.7, browz=-.0024, nosew=2.35, nose=.78, noseu=.0034, cheek=1.2, hollow=.0, age=.2, eye=.86, open=.82, tilt=5., muzzle=1.42, smile=-.25, browshape=(.2, 1.9), browarch=.6))),
        Gnome=(more(f, GF, {}, dict(nose=1.04, nosew=.98, noseu=.0010, nosez=-.0006, chinz=-.0020, eye=1.18, jaw=.92, chin=.70, flesh=1.0, cheek=1.35, smile=.1, browarch=1.6), dict(flesh=1.9, nosew=1.08, smile=.9, jaw=1.04, wide=1.06, eye=1.22)),
               more(m, GM, {}, dict(nose=1.35, nosew=1.75, droop=.0, noseu=.0016, hump=.0, flesh=1.7, wide=1.08, age=.2, jaw=1.08, smile=.7), dict(nose=1.85, nosew=1.18, droop=.0052, hump=.0036, wide=.98, jaw=.92, flesh=.5, hollow=.6, age=.65, chin=.86, smile=-.1))),
        Fenhorn=(more(f, FF, {}, dict(jaw=1.0, nose=1.0, hump=.0012, chin=.86, brow=1.2, eye=1.04, lipu=1.15, chinz=-.0045, mouthz=-.0018, nosez=-.0010, hollow=.4, flesh=.8, browarch=.6), dict(cheek=1.4, eye=1.24, tilt=13., nose=.74, jaw=.88, chin=.62, lipu=1.5, hollow=.05, flesh=1.1, noseu=.0020, nosez=.0012, chinz=.0014)),
                 more(m, FM, {}, dict(jaw=1.14, chin=1.25, chinsq=1., brow=1.7, browz=-.0016, hood=.3, open=.78, nose=1.16, nosew=1.05, age=.3, browarch=.1), dict(wide=.95, jaw=.94, chin=.82, chinf=.0036, chinz=-.0026, nose=1.22, hump=.0020, nosew=.78, flesh=.4, tilt=11., cheek=1.5, hollow=.85, man=.75)))).items():
    HEADS.update({f'HeadOwn{name}{s}_{i + 1}': q for s, k in (('F', a), ('M', b)) for i, q in enumerate(k)})
