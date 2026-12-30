"""The ghost whale of old Japanese tales: the bones of a whale that swims, with rags of its skin. bl.sh Creatures_ghostwhale.py [GhostWhale_1 …]
On the bones and with the proportions of the whale (Creatures_whale.py): the same length, a long low skull, the backbone along the line of its back, flukes and hands where its are.
1: as told. 2: an old one: heavy ribs, many of them broken, long rags. 3: a slender one: thin ribs, its tail bent up, few rags."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *
import Creatures_whale as whale, Creatures_ref as ref
BUILD = {1: dict(rib=1., wide=1., rags=26, long=1., tail=0., broken=9, spine=1., seed=3), 2: dict(rib=1.28, wide=1.10, rags=36, long=1.35, tail=-.03, broken=5, spine=1.25, seed=8), 3: dict(rib=.82, wide=.90, rags=15, long=.8, tail=.07, broken=13, spine=.85, seed=12)}
def ghost(n):
    v = BUILD[n]; B = Body('whale', .0085, 160 + n, own=whale.JOINTS); J = B.J; H = B.heap('Bone'); q = np.random.RandomState(v['seed']); hinge = J[3]; sk = {'chain': [2, 1, 0, 4, 5, 6, 7], 'soft': 1.}; m = lambda x, y, z: A(*whale.m(x, y, z)); wd = v['wide']
    def bone(P, R, sides, skin, C=1., wide=1.): # a loft whose texture goes around without a break
        P = np.asarray(P, float); r = np.max(R); long = np.hypot(np.linalg.norm(np.diff(P, axis=0), axis=1), np.abs(np.diff(np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, np.size(R)), np.ravel(R))))).sum() * 1.3 + r * 1.5; ref.pipe(H, P, R, sides, skin, lambda al, ar: np.stack([ar * math.tau * r, al * long], 1), C, wide, caps=(False, False))
        for e, i in ((-1, 0), (1, len(P) - 1)): # its two ends, flat
            d = unit(P[1] - P[0] if i == 0 else P[-1] - P[-2]) * e; x = unit(np.cross(d, (0, 0, 1) if abs(d[2]) < .9 else (0, 1, 0))); y = np.cross(d, x); q_ = np.arange(sides) / sides * math.tau; r_ = np.ravel(R)[i if i == 0 else -1]; o = np.stack([np.cos(q_) * r_, np.sin(q_) * r_], 1); w_ = wide if np.ndim(wide) == 0 else 1.; H.put(P[i] + o[:, :1] * x * w_ + o[:, 1:] * y, [tuple(range(sides))], o * 1.5, .7, skin)
    # the skull: a round back, a long flat beak, arched as the whale's mouth is; sockets, blowholes, and the two bows of the lower jaw
    B.tube([m(0, -205, 185), m(0, -262, 188), m(0, -350, 190), m(0, -430, 178), m(0, -488, 168)], [.115, .125, .085, .05, .018], k=.05, skin=2, flat=((0, 0, 1), .62), steps=3).egg(m(0, -225, 192), (.15, .10, .10), k=.05, skin=2)
    for s in (-1, 1):
        B.tube([m(s * 74, -205, 172), m(s * 88, -268, 164), m(s * 62, -360, 176), m(s * 34, -430, 171), m(s * 9, -486, 165)], [.028, .036, .026, .019, .012], k=.025, skin=2, steps=4).egg(m(s * 80, -272, 176), (.046, .06, .044), k=.012, skin=2, op='cut').egg(m(s * 16, -305, 214), (.017, .06, .035), k=.012, skin=2, op='cut')
        B.tube([m(s * 88, -222, 140), m(s * 97, -290, 118), m(s * 82, -380, 120), m(s * 46, -455, 134), m(s * 6, -494, 142)], [.026, .034, .028, .022, .018], k=.01, skin=3, steps=4)
    B.carve(4400, 'Bone', lambda c, d: c + d * (.004 * fbm(c * 11, 4, 3) - .0055 * np.exp(-(noise(c * [8, 3, 8], 5 + n) / .07) ** 2))[:, None], lambda c, d: .82 + .2 * fbm(c * 6, 3, 2), keep=3, cavity=.6, scale=1.); E = B.heap('Glow@eyes'); [E.eye(m(s * 77, -274, 176), .023, (s, .4, .1), 2, pupil=.3) for s in (-1, 1)]
    # the backbone follows the back of the whale, a hand below its skin
    top = lambda y: np.interp(y, [-200, -100, 0, 100, 200, 300, 380, 440], [186, 205, 212, 206, 190, 163, 137, 118]); C_ = lambda t: (lambda y: m(0, y, top(y)) + A(0, 0, v['tail'] * smooth(np.array(float(y)), 150., 440.)))(-200 + 640 * t); k_ = 26
    for i in range(k_):
        t = i / (k_ - 1); p = C_(t); d = unit(C_(min(t + .02, 1)) - C_(max(t - .02, 0))); up = unit(A(0, -d[2], d[1])); up = up if up[2] > 0 else -up; r = .036 * (1 - .62 * t); bone([p - d * x for x in (.019, .012, 0, -.012, -.019)], r * np.array([1.05, .85, .72, .85, 1.05]), 8, sk, C=[.7, .95, .8, .95, .7]); H.spike([p + up * r * .5, p + up * r * 1.8 + d * .015, p + up * (r * 2.1 + .062 * v['spine'] * math.sin(math.pi * min(1, t + .15))) + d * .035], r * .42, 5, sk, C=.9, steps=2, power=.4, tip=.35, wide=.5)
        for s in (-1, 1):
            H.spike([p + A(s * r * .5, 0, 0), p + A(s * (r + .055 * (1 - t)), 0, -.005) + d * .01], r * .4, 5, sk, C=.85, steps=1, power=.4, tip=.4)
            if i < 13: # ribs, as deep as the whale's belly
                k = 1.02 * math.sin(math.pi * (.27 + .60 * i / 13)); short = .55 if (i * 7 + (s > 0) * 3) % v['broken'] == 0 else 1.; P = [p + A(s * r, 0, 0), p + A(s * .115 * k * wd, -.02, -.02), p + A(s * .165 * k * wd, -.05, -.115 * k), p + A(s * .14 * k * wd, -.085, -.205 * k), p + A(s * .05 * k, -.115, -.262 * k)]; L = bend(P, 4); L = L[:max(4, int(len(L) * short))]; bone(L, np.linspace(.0155, .0085, len(L)) * v['rib'], 6, sk, C=np.linspace(.95, .7, len(L)), wide=1.3)
    R = B.heap('Creatures_Rag@coat'); M = B.heap('Creatures_Wing@coat'); end = C_(1.)
    for s, w in zip((-1, 1), ((8, 9), (10, 11))): # hands of bone, once flippers; the flukes
        k = {'chain': w, 'soft': 1.}; g = lambda x, y, z: m(-s * x, y, z); wrist = g(150, -128, 80); bone(bend([g(70, -165, 146), g(104, -160, 122), wrist], 3), [.026, .02, .018, .018, .019, .022, .024], 7, k, C=.9)
        for i in range(4): tip = [g(236, -62, 8), g(222, -78, 22), g(200, -90, 40), g(178, -98, 56)][i]; P = bend([wrist, mix(wrist, tip, .5) + (0, .012 * (1.5 - i), .006), tip], 4); bone(P, .0115 * (1 + .3 * np.cos(np.arange(9) * math.pi * .66)), 5, k, C=.9)
        M.card(g(96, -150, 122), unit(g(225, -72, 16) - g(96, -150, 122)), (s * .6, 0, .8), .27 * (1 + .1 * v['long']), .15, 3, k, C=.7, widths=(.4, .9, 1, .7))
        for a in (0, 1): bone(bend([end, end + A(s * .10, -.055 - .05 * a, 0), end + A(s * .235, -.145 - .035 * a, -.01)], 3), np.linspace(.017, .005, 7) * (1 - .25 * a), 5, 7, C=.8)
        M.card(end + (0, .02, 0), unit(A(s, -.5, 0)), (0, 0, 1), .30, .17, 3, 7, C=.75, widths=(.5, .9, .8, .3))
    for i in range(v['rags']): y = q.uniform(-160, 330); s = q.choice([-1, 1]); f = q.uniform(.15, 1.); k = float(np.interp(y, [-160, 80, 330], [1, .8, .35])); p = m(0, y, top(y)); R.card(p + A(s * .17 * k * wd * math.sin(f * 2.4), 0, .03 - .25 * f * k), unit(A(s * .25, -.7, -.6)), (s, 0, .4), q.uniform(.12, .27) * v['long'], q.uniform(.09, .16), 2, sk, C=q.uniform(.6, .9), curl=q.uniform(-.8, .8))
    B.finish('Creatures/GhostWhale_%d' % n, ground=False, reach=.22)
if __name__ == '__main__':
    for n in BUILD:
        if not ARGS or 'GhostWhale_%d' % n in ARGS: ghost(n)
