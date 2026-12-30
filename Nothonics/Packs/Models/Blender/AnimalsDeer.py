"""Stags and perytons: bl.sh AnimalsDeer.py [Stag_1 …]. Nodes: body, Mane, Horns, Wings.
Sculpted after the sheets stag.webp and peryton.jpg (Shapes/stag.npz, Shapes/peryton.npz; BEASTS.md, "From a sculpture"), with the sheets' own coats.
Places are (u, v) of the sheet's left view, in parts of its height H to the tips of the antlers, as in the sculptures."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsHorses import *

class Deer(Steed):
    H, C, KIND, SKIN, TOP = 2060., .615, 'stag', 'Beasts_Stag', HorseBare.STAG_TOP; MOVE = (0, 0, 0)
    ROW = dict(leg=.764, body=.175, chest=.32, length=1.007, neck=.521, rise=.926, skull=.11, muzzle=.19, limb=.034, tail=.25, drop=-1.6, sinks=0., dock=.26)
    EYE, NOSE, EAR, CORNER, CHIN = (97, .1245, .6745), (0, .010, .614), (170, .220, .727), (40, .070, .597), (0, .040, .5835)
    LIP = [(.070, .597), (.050, .5985), (.030, .5995), (.012, .5985), (-.02, .598)]
    KNEE, HOCK, FET, FETB = (.393, .195), (.880, .235), (.396, .062), (.888, .060)
    FRONT = [(.200, .673), (.302, .673), (.251, .616), (.151, .720), (.351, .720), (.251, .583)] # on the front view: the eyes, the nose, the ears, the chin
class Peryton(Kin):
    """The stag's body on the places of its own sheet, with the bones of wings and of a long tail."""
    SIZE = {'peryton': (2050., .578)}; BASE, PLACES, WORDS = Deer, HorseBare.STAGS, ('stag', 'feathers'); MORE = dict(wings=True); MORE_ROW = dict(hang=1.60, ahead=.26, span=.90); HEADS, LEGS = 'ear eartip horn eye brow bridge nose lip chin corner jaw throat nape crest'.split(), [k for k in HorseBare.STAGS if k.startswith(('fore', 'hind', 'toe', 'heel', 'hock'))]
    LIMB, SKULL, MUZZLE, LEGX, TAIL, HEELS = .034, .11, .19, .122, (.42, .35), dict(own=(.393, .195, .880, .235, .3518, .4874, .200, .690, .862, .555)); TOP = HorseBare.PERYTON_TOP
    EYE, NOSE, EAR, CORNER, CHIN, LIP, KNEE, HOCK, FET, FETB = Deer.EYE, Deer.NOSE, Deer.EAR, Deer.CORNER, Deer.CHIN, Deer.LIP, Deer.KNEE, Deer.HOCK, Deer.FET, Deer.FETB; FRONT = [(.249, .735), (.341, .735), (.297, .672), (.195, .785), (.399, .785), (.297, .635)]
    def __init__(s, tris): Kin.__init__(s, 'peryton', tris)
    def uv(s, u, v): return tuple(s.to([(u, v)])[0])
    def before(s, P): # without the stag's own tail
        P = P.copy(); u, v = P[:, 1] / Deer.H + Deer.C, P[:, 2] / Deer.H; r = np.interp(v, [.40, .47, .52, .56], [.866, .872, .868, .860]); k = (v > .405) & (v < .57) & (u > r) & (np.abs(P[:, 0]) < 60); P[k, 1] = (r[k] + (u[k] - r[k]) * .06 - Deer.C) * Deer.H; return P
EVEN = [float(x) for x in os.environ.get('EVEN', '.21,.52').split(',')] # how evenly the triangles are spread: over the body, over the head
def deer(S, tris, bake, tail='stub', after2=None, wings=False):
    b = S.b; m = S.pt; X = S.b.body * .62 + S.b.limb * .4; L = np.array([m(0, u, v) for u, v in S.LIP]); lip = lambda y: np.interp(y, L[:, 1], L[:, 2]); corner = L[0, 1]; J = b.p('jaw0'); left = lambda p: p * (-1, 1, 1); x_ = X * 1000
    def guide(b):
        b.ball('body', m(0, .42, .45), (.18, .30, .28), .1); b.ball('body', m(0, .74, .47), (.18, .30, .24), .1); q = b.p('t0.0'); b.cone('t0.0', q + (0, .03, .02), .04, b.p('t0.1'), .03, .04)
        n = [b.p(f'n0.{i}') for i in range(b.necks)] + [b.p('head0')]; r = np.linspace(.20, .09, len(n))
        for i in range(b.necks): b.cone(f'n0.{i}', n[i], r[i], n[i + 1], r[i + 1], .08)
        b.ball('head0', m(0, .15, .66), .08, .04); b.cone('head0', m(0, .12, .65), .06, m(0, .03, .61), .035, .04); b.ball('head0', m(60, .185, .70), .05, .02, mir=True); b.cone('head0', m(60, .185, .70), .04, m(200, .232, .74), .02, .02, mir=True)
        for e, top, el, fe in (('Fr', m(x_, .37, .46), m(x_, .395, .33), S.FET), ('Br', m(x_, .785, .46), m(x_, .805, .36), S.FETB)):
            k, f = b.p(e + '.knee'), b.p(e + '.foot'); fet = np.array((f[0], *m(x_, *fe)[1:])); b.cone(e + '.hip', top, .09, el, .07, .04, mir=True); b.cone(e + '.hip', el, .07, k, .04, .04, mir=True); b.cone(e + '.knee', k, .04, fet + (0, 0, .03), .03, .03, mir=True); b.cone(e + '.foot', fet - (0, 0, .03), .03, f, .04, .02, mir=True)
    feet = [(np.array((x, *m(0, u, v)[1:])), r, k) for x in (X, -X) for (u, v), r, k in ((S.FET, .10, .50), (S.KNEE, .12, .38), (S.FETB, .10, .50), (S.HOCK, .13, .38))]
    def jaw(P): y, z = P[:, 1], P[:, 2]; line = lip(corner) + (corner - y) * .55; low = np.where(y > corner, 1. * (z < lip(y)), smooth(line - z, -.010, .035)); return low * smooth(y, J[1] - .03, J[1] + .04) * (z > m(0, .25, .55)[2])
    e = m(*S.EYE); ear = m(*S.EAR); hang(b, S.KIND, S.at, tris, [(m(0, .60, .40), 2., EVEN[0]), (m(0, .10, .64), .22, EVEN[1]), (e, .05, .80), (left(e), .05, .80), (m(0, .03, .605), .07, .74), (ear, .13, .46), (left(ear), .13, .46), *feet], guide=guide, jaw=(J, jaw, 20))
    h, j0, n2 = b.id['head0'], b.id['jaw0'], b.id[f'n0.{b.necks - 1}']; j = b.jaw; W = b.W.copy(); t = W[:, h] + W[:, n2] * j; W[:, j0] = t * j; W[:, n2] *= 1 - j; W[:, h] *= 1 - j; b.W = W / W.sum(1, keepdims=True)
    d = b.V[:, 2] - lip(b.V[:, 1]); k = (b.V[:, 1] > corner - .002) * (np.abs(d) < .013) * (b.V[:, 1] > J[1]); b.V[:, 2] = np.where(k, lip(b.V[:, 1]) + np.sign(d) * np.maximum((np.abs(d) - .0055) * 1.73, -.0005), b.V[:, 2]); b.find()
    b.eye('head0', e - (.0195, 0, 0), .0235, (1, .34, .04), .95, 1.7, rim=.45); b.bits[-1]['C'] *= .40; b.bits[-2]['C'] *= .40
    add(b, S.KIND, 'hooves', S.at, 'Horn', lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot', lambda P: np.array((.075, .066, .062)) * (.85 + .5 * smooth(P[:, 2], .0, .05))[:, None]); add(b, S.KIND, 'nose', S.at, 'SkinRough', 'head0', (.045, .040, .040))
    tooth = lambda u, x, long, r: ((x, m(0, u, .595)[1], lip(m(0, u, .595)[1]) - .003), (x, m(0, u, .595)[1] + .002, lip(m(0, u, .595)[1]) + long), r); fangs(b, 'jaw0', [tooth(.030, .005, .004, .004), tooth(.031, .013, .004, .004)], sides=4, bend=0.); tongue(b, 'jaw0', m(0, .062, .5945), m(0, .045, .5955), m(0, .032, .5965), .012, .005)
    V = HorseBare.bare(S.KIND); W_ = V['left'].w / V['left'].unit; T = S.TOP; uv_ = getattr(S, 'uv', lambda u, v: (u, v)); r_ = lambda q: (W_ - uv_(*q[1:])[0] / T, uv_(*q[1:])[1] / T); P_ = lambda q: m(*q); fr = [(u / T, v / T) for u, v in S.FRONT]
    marks = dict(right=[(r_(q), P_(q)) for q in (S.EYE, S.NOSE, S.EAR, S.CORNER, S.CHIN)], front=list(zip(fr, [P_(S.EYE), left(P_(S.EYE)), P_(S.NOSE), P_(S.EAR), left(P_(S.EAR)), P_(S.CHIN)])))
    thr = m(0, .2, .505)[2] # above it the head throws its shade onto the throat
    def after(C, P, N, h):
        k = ((1 - smooth(h, .3, .7)) * smooth(N[:, 1], .10, .55) * smooth(P[:, 1], m(0, .32, .50)[1], m(0, .26, .50)[1]) * smooth(P[:, 2], thr - .05, thr + .01))[:, None]; Q = P.copy(); Q[:, 2] = np.where(P[:, 2] > thr, thr - .8 * (P[:, 2] - thr), P[:, 2]); C = C * (1 - k) + f.fits['front'].look(Q, None, h) * f.front * k # from the front the head stands before the throat: the hair below it goes on
        a = m(0, .1, .5935)[2]; k = ((h > .5) * (1 - smooth(P[:, 2], a - .012, a + .004)) * (P[:, 1] > m(0, .13, .6)[1]) * smooth(np.abs(N[:, 0]), .1, .5))[:, None]; Q = P.copy(); Q[:, 2] = np.maximum(P[:, 2], a + .3 * (a - P[:, 2])); C = C * (1 - k) + f.fits['right'].look(Q, None, h) * .9 * k # the edge of the jaw
        d = np.abs(P[:, 2] - lip(P[:, 1])); near = (P[:, 1] > corner - .003) * (h > .5); k = near * (1 - smooth(d, .0018, .0038)); C = C * (1 - k)[:, None] + np.array((.030, .022, .018)) * k[:, None]
        o = m(33, .0095, .6145); o_ = np.linalg.norm(np.stack([np.abs(P[:, 0]) * .6, (P[:, 1] - o[1]), (P[:, 2] - o[2])], 1), axis=1); k = (1 - smooth(o_, .026, .034)) * (h > .5); C = C * (1 - k)[:, None] + np.array((.030, .026, .026)) * k[:, None] # around the nose, which is a part of its own
        return after2(C, P, N, h) if after2 else C
    A = b.V[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); inner = (np.abs(A[..., 2] - lip(A[..., 1])).max(1) < .004) & (A[..., 1].min(1) > corner - .008) & (np.abs(fn[:, 2]) > .45); i, k = np.unique(b.F[inner], return_inverse=True)
    b.bit(b.V[i], k.reshape(-1, 3), 'Skin', color=np.array((.34, .11, .11)) * (.35 + .65 * smooth(b.V[i][:, 1], corner, corner + .04))[:, None], weights=b.W[i], ao=False); b.F, b.fmat = b.F[~inner], b.fmat[~inner]; b.find()
    f = Fur(b, S.KIND, marks, S.SKIN, head=2.2); clean(f, m(0, .33, .36)[2]); f.outer = True; c = b.V[b.F].mean(1); f.part[(f.part == 'head') & (c[:, 2] < m(0, .1, .574)[2]) & (c[:, 1] < m(0, .11, .5)[1])] = 'trunk'; V_ = f.lay(bake=bake, after=after, face=.35, lit=.25, cool=.55); b.coat_hair = lambda zones, seed=3: f.hair(V_, zones, seed); return b
def horns(b, S, size=1., spread=1., young=False):
    """The antlers, a part of their own. size, spread: larger, wider from where they grow; young: the small antlers of a young one."""
    n = len(b.bits); add(b, S.KIND, 'young' if young else 'horns', S.at, 'Horn@horn', 'head0', lambda P: np.stack([.40 + .60 * smooth(P[:, 2], S.pt(0, .25, .80)[2], S.pt(0, .25, .97)[2])] * 3, 1) * (.94 + .10 * noise(P * 60, 3))[:, None], uv=6.)
    for q in b.bits[n:]:
        o = S.pt(math.copysign(82, q['V'][:, 0].mean()), .152, .730); d = q['V'] - o; q['V'] = o + d * (size * spread, size, size); q['node'] = 'Horns'
def ruff(b, S, count, long, seed):
    """The long hair around the neck of an old one."""
    m = S.pt; a, z = m(0, .36, .5)[1], m(0, .205, .5)[1]; lo, hi = m(0, .25, .40)[2], m(0, .25, .60)[2]
    where = lambda P, N, r: smooth(P[:, 1], a, a + .06) * (1 - smooth(P[:, 1], z, z + .05)) * smooth(P[:, 2], lo - .05, lo) * (1 - smooth(P[:, 2], hi, hi + .05)) * (.35 + .65 * (1 - smooth(N[:, 2], -.1, .5)))
    b.coat_hair([(where, count, long, .062, dict(dir=lambda p, n, d: np.array((n[0] * .15, -.42, -1.)), dark=.62, lift=.14, droop=.25))], seed)
def stag(name, seed=1, warp=None, bake=False, size=1., spread=1., mane=0., small=False, hue=None, tris=9800):
    S = Deer(tris, 'stag', 'stub'); b = deer(S, tris, bake)
    if hue: b.hue = {**b.hue, 'coat': hue}
    horns(b, S, size, spread, small)
    if mane: ruff(b, S, int(420 * mane), .17, seed)
    if mane: m = S.pt; P = b.V; k = mane * smooth(P[:, 1], m(0, .36, .50)[1], m(0, .28, .50)[1]) * (1 - smooth(P[:, 2], m(0, .25, .52)[2], m(0, .25, .62)[2])) * smooth(P[:, 2], m(0, .25, .30)[2], m(0, .25, .36)[2]); b.color *= (1 - .38 * k)[:, None] # the long hair under the neck is darker
    if warp: bend(b, warp)
    if name is None: return b
    b.write('Beasts/' + name)
def feather_tail(b, count=20, long=.30, slot='wings', seed=5):
    """A fan of feathers that stands up at the end of the tail, on its bones."""
    from BeastWings import plumage; q = np.random.RandomState(seed); J = [b.p(f't0.{i}') for i in range(5)]; a = unit(J[-1] - J[0]); up = np.array((0, .30, .95)); up = unit(up - a * (up @ a)); V = []; F = []; UV = []; C = []; N = []; W = []; K = [(i, 0) for i in range(count)] + [(i, 1) for i in range(count - 4)]
    for i, row in K:
        n_ = count if not row else count - 4; t = i / (n_ - 1) * 2 - 1; sp = t * math.radians(38 if not row else 30); s_ = .50 if not row else .22; p = J[0] + (J[-1] - J[0]) * q.uniform(s_ - .12, s_ + .30); f_ = i * 2.4; o = np.array((1., 0, 0)) * math.cos(f_) + up * math.sin(f_); sp = math.radians(q.uniform(6, 24) + 6 * row); d = unit(a * math.cos(sp) + o * math.sin(sp) + up * .22); sd = unit(np.cross(d, o)); n = np.cross(sd, d); n = n * np.sign(n @ o); L = long * (1 - .28 * abs(t)) * (1 if not row else .62) * q.uniform(.94, 1.06); st = q.randint(0, 8); base_ = len(V); tone = q.uniform(.72, .95) * (1 if row else .88)
        for k in range(4):
            s = k / 3; c = p + d * L * s + up * (.10 * s * s * L) + n * (.004 * row + .0012 * (i % 3))
            for e in (-1, 1): V.append(c + sd * e * .030 * (1.1 if row else 1.)); UV.append(((st + .5 + .47 * e) / 8, 1 - s)); N.append(unit(n + sd * e * .3)); C.append((tone * (.7 + .3 * s),) * 3); w = np.zeros(len(b.at)); w[b.id['t0.4' if s_ > .4 else 't0.3']] = 1; W.append(w)
        for k in range(3): x = base_ + k * 2; F += [(x, x + 1, x + 3), (x, x + 3, x + 2)]
    b.bit(V, F, f'Beasts_Feather@{slot}', None, C, UV, N, 'body', np.array(W), ao=False)
def tail_core(b, r=(.055, .040, .018)):
    """The tail itself: hair, thin, along its bones."""
    J = np.array([b.p(f't0.{i}') for i in range(5)]); P = [J[0] + (0, .15, -.06), J[0] + (0, .06, -.025)] + list(J[:4]); n0 = len(b.bits); o = tube([Vector(p) for p in P], list(np.interp(np.linspace(0, 1, 6), np.linspace(0, 1, len(r)), r)), 8, 'FurLong@coat'); b.thing(o, 't0.0', 'body', (.8,) * 3); q = b.bits[-1]; z = np.clip(np.linalg.norm(q['V'] - J[0], axis=1) / np.linalg.norm(J[-1] - J[0]) * 4 * np.sign((q['V'] - J[0]) @ (J[-1] - J[0])), 0, 3.99); W = np.zeros((len(z), len(b.at))); i = z.astype(int); f = z - i; W[np.arange(len(z)), [b.id[f't0.{k}'] for k in i]] = 1 - f; W[np.arange(len(z)), [b.id[f't0.{min(4, k + 1)}'] for k in i]] += f; q['W'] = W
def peryton(name, seed=1, warp=None, bake=False, size=1., spread=1., wing=1., plumes={}, mane=0., small=False, hue=None, tris=9400):
    from BeastWings import feather_wing
    S = Peryton(tris); b = deer(S, tris, bake)
    if hue: b.hue = {**b.hue, 'coat': hue}
    horns(b, S, size, spread, small); tail_core(b); feather_tail(b, seed=seed)
    if mane: ruff(b, S, int(300 * mane), .15, seed)
    if warp: bend(b, lambda P: S.from_beast(warp(S.to_beast(P))))
    feather_wing(b, 1.12 * wing, 1.0, seed, **{**dict(thick=.62, flat=.42, tone=(.50, .82)), **plumes})
    if name is None: return b
    b.write('Beasts/' + name)
def heavy(P): # an old one: a deep breast, a thick neck
    P = P.copy(); P[:, 0] *= 1 + .09 * smooth(P[:, 2], .62, .85) * (1 - smooth(P[:, 1], .55, .95)) + .16 * bell(P[:, 1], .74, .20) * smooth(P[:, 2], .8, 1.0); P = legs_(P, 1.12); P[:, 2] -= .035 * bell(P[:, 1], .55, .25) * (1 - smooth(P[:, 2], .80, 1.1)) * smooth(P[:, 2], .60, .70) * (np.abs(P[:, 0]) < .24); return P
def young(P): # lean, with a thin neck and long legs
    P = P.copy(); P[:, 0] *= 1 - .11 * smooth(P[:, 2], .62, .85) * (1 - smooth(P[:, 1], .80, 1.0)); w = bell(P[:, 1], .84, .17) * (1 - smooth(P[:, 2], 1.15, 1.45)) * smooth(P[:, 2], .72, .95); P[:, 1] -= .055 * w; P[:, 2] += .035 * w; P = legs_(P, .90); t = bell(P[:, 1], -.16, .20) * (1 - smooth(P[:, 2], .70, .92)) * smooth(P[:, 2], .58, .66) * (np.abs(P[:, 0]) < .24); P[:, 2] += .035 * t; return P
def legs_(P, k, x0=.122, up=.52):
    P = P.copy(); w = 1 - smooth(P[:, 2], up * .75, up * 1.25); x = np.sign(P[:, 0]) * x0; P[:, 0] += (P[:, 0] - x) * (k - 1) * w; return P
MAKE = {
    'Stag_1': dict(seed=1, bake=True, hue=(.68, .80, .86)), # as on the sheet
    'Stag_2': dict(seed=2, warp=heavy, size=1.14, spread=1.08, mane=1., hue=(.50, .53, .56)), # an old one with a mane
    'Stag_3': dict(seed=3, warp=lambda P: young(young(P)), small=True, hue=(.98, 1.08, 1.04)), # a young, pale one with small antlers
    'Peryton_1': dict(seed=5, bake=True, hue=(.66, .71, .76)), # as on its sheet
    'Peryton_2': dict(seed=6, warp=heavy, size=1.08, spread=1.06, wing=1.05, plumes=dict(tone=(.42, .66), tipdark=.75), mane=1., hue=(.40, .42, .48)), # an old one
    'Peryton_3': dict(seed=8, warp=lambda P: young(young(P)), small=True, wing=.86, plumes=dict(tone=(.95, 1.25), tipdark=.15, slim=1.15), hue=(1., 1., 1.)), # a young one
}
BUILD = dict(Stag=stag, Peryton=peryton)
def make(n): BUILD[n.split('_')[0]](n, **MAKE[n])
if __name__ == '__main__' and ARGS and ARGS[0] == 'shape': Peryton(8000).shape()
elif __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
