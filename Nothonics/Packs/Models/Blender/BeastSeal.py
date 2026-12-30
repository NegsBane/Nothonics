"""Seals: bl.sh BeastSeal.py [Seal_1 …]
Seal_1 as on the sheet, Seal_2 a heavy bull with a thick neck and a broad muzzle, Seal_3 a slender one with a small head. Sculpted after seal.webp (Shapes/seal.npz, made by
Shapes/seal.cjs); see AnimalsScaled.py. It lies on its belly: the front flippers are its front legs, the hind flippers its tail, and the bones of the hind legs move nothing.
Tusks are a part of their own, which the game shows on those that have them."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

SKIN = 'Beasts_Seal'; H = 760; h_ = H / 1000; at = Place(1.); m = lambda x, u, v: at((x * H, (1.25 - u) * H, (v - .085) * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.04, body=.36, chest=.3, length=.94, neck=.274, rise=.661, skull=.26, muzzle=.18, limb=.07, tail=.318, sprawl=.20, drop=.10, sinks=0., dock=-.241, hoofs=0)
LINE = [(2.39, .66), (2.42, .648), (2.46, .634), (2.52, .626), (2.58, .628), (2.70, .634)]
EDGE = np.array([(0, .0), (.45, .10), (.62, .20), (.9, .30), (1.2, .34), (1.5, .37), (1.68, .38), (1.86, .38), (1.98, .44), (2.08, .60), (2.2, .72), (2.32, .735), (2.44, .72), (2.7, .69)]) # where the pale underside ends
F = .915; FRONT = [((.68, .795), (-.137, 2.41, .822)), ((.952, .795), (.137, 2.41, .822)), ((.602, .83), (-.232, 2.245, .85)), ((1.03, .83), (.232, 2.245, .85)), ((.816, .69), (0, 2.62, .735)), ((.816, .597), (0, 2.60, .632)), ((.70, .556), (-.10, 2.52, .626)), ((.932, .556), (.10, 2.52, .626)), ((.816, 1.), (0, 2.2, .99)), ((.816, .12), (0, 2.1, .2))]
def belly(P):
    u, v, x = 1.25 + P[:, 1] / h_, P[:, 2] / h_ + .085, np.abs(P[:, 0]) / h_; arm = np.interp(u, (1.5, 1.7, 2.0, 2.1), (.45, .36, .34, 1.)); return np.minimum(np.interp(u, *EDGE.T) - v, arm - x) * h_ + .004 * np.sin(u * 41) * np.sin(v * 37)

def seal(name, warp=None, bake=False, out=None, tris=14000, tusk=1., eye=1.):
    b = Beast('seal', 'flipper', True, row=ROW); M = Mouth([m(0, u, v)[1:] for u, v in LINE])
    def guide(b):
        for u, rx, rz, v in ((1.70, .27, .25, .42), (1.35, .28, .26, .42), (1.0, .24, .20, .34), (.72, .17, .15, .30)): b.ball('body', m(0, u, v), (rx, .25, rz), .1)
        tail_guide(b, (.11, .13, .14, .15, .15)); n0, n1, h = b.p('n0.0'), b.p('n0.1'), b.p('head0'); b.cone('n0.0', n0 - (0, .02, .02), .23, n1, .21, .08); b.cone('n0.1', n1, .21, h - (0, .05, .05), .19, .08); b.ball('head0', m(0, 2.27, .80), (.17, .15, .15), .05); b.cone('head0', m(0, 2.3, .78), .14, m(0, 2.53, .72), .07, .05)
        for s, c in ((-1, 'r'), (1, 'l')): p = [m(s * x, u, v) for x, u, v in ((.27, 1.88, .33), (.44, 1.87, .19), (.54, 1.80, .12), (.62, 1.62, .11))]; q = 'F' + c; b.cone(q + '.hip', p[0], .08, p[1], .065, .04); b.cone(q + '.knee', p[1], .06, p[2], .05, .04); b.cone(q + '.foot', p[2], .06, p[3], .08, .03)
    keep = [(m(0, 2.45, .76), .17, .82)] + [(m(s * .60, 1.70, .11), .16, .55) for s in (-1, 1)] + [(m(s * .15, .15, .2), .16, .45) for s in (-1, 1)] + [(m(0, u, .5), .62, .35) for u in (1.0, 1.7)] + [(m(0, 2.2, .75), .32, .6)]
    hang(b, 'seal', at, tris, keep, guide=guide, jaw=(b.p('jaw0'), M.share(m(0, 0, .50)[2], back=.05), 20)); M.weights(b, 'n0.1'); M.close(b, thick=.006)
    r = .0425 * eye; e = m(-.1300, 2.417, .824); b.eye('head0', e, r, (.62, .78, .06), .95, 1., rim=.10, sides=18); add(b, 'seal', 'claws', at, 'Horn', on_foot, (.16, .14, .12))
    ys = [Y(u) for u in (2.49, 2.515, 2.54)]; M.small(b, True, ys, .007); M.small(b, False, [y - .008 for y in ys], .007); M.inside(b, color=(.45, .18, .17), deep=.05, thin=.0024); tongue(b, 'jaw0', (0, Y(2.42), M.lip(Y(2.42)) - .014), (0, Y(2.47), M.lip(Y(2.47)) - .006), (0, Y(2.53), M.lip(Y(2.53)) - .006), .032, .009, color=(.50, .22, .22))
    f = Scales(b, 'seal', {}, SKIN, wide=1., head=2.4); L = 2.62
    beside = lambda P: P + (0, 0, .085 * h_)
    f.fits = dict(right=Exact('seal', 'right', h_, (1.25, 0), other=beside), front=Exact('seal', 'front', F * h_, (.816, 0), [(g, m(*p)) for g, p in FRONT]), back=Exact('seal', 'back', .93 * h_, (.785, .09)), top=Exact('seal', 'top', L * h_, (.2755, 1.25 / L))); under = Exact('seal', 'bottom', L * h_, (.2755, 1.25 / L)); crisp(f, .45); crisp(under, .45)
    f.allow = lambda name, P: smooth(P[:, 1], .42, .62) * (np.abs(P[:, 0]) < .30) if name == 'front' else 0. * P[:, 1]
    f.allow_top = lambda P: 1 - smooth(P[:, 1], .74, .82) * smooth(np.abs(P[:, 0]), .035, .07) # from above its eyes are lines
    f.legs_top = lambda P: 1. * (P[:, 1] > 0)
    def after(C, P, N, h):
        k = smooth(-N[:, 2], .45, .8)[:, None]; D = under.look(P); ok = under.inside(P)[:, None]; C = C * (1 - k * ok) + D * .85 * k * ok; C = C * (1 + .42 * smooth(belly(P), -.09, .11))[:, None]; # the pale underside, paler than on the sheet, for it is part of the coat's color here
        d = np.abs(P[:, 2] - M.lip(P[:, 1])); near = (P[:, 1] > M.corner - .003) * (h > .5) * (1 - smooth(d, .0016, .004)); return C * (1 - .75 * near[:, None])
    f.lay(bake=bake, after=after, face=.1, at=62, high=.62, top=2.6, chroma=.6)
    # whiskers, and the tusks of legend
    q = np.random.RandomState(5)
    for i in range(7): a = m(-.115 - .008 * (i % 2), 2.505 + .022 * (i % 3), .690 - .014 * (i // 2)); d = unit((1., -.25 + .2 * q.normal(), -.35 - .12 * (i // 2))); l = .12 + .05 * q.rand(); b.horn('head0', [a - d * .01, a + d * l * .5, a + d * l - (0, .015, .025)], [.0014, .0011, .0004], 'Bone', 3, 2, (.62, .60, .56))
    a = m(-.062, 2.525, .655); t = .17 * tusk; b.horn('head0', [a, a + (.004, .012, -.35 * t), a + (.008, .010, -.7 * t), a + (.010, -.004, -t)], [.0135, .0125, .009, .002], 'Bone', 8, 3, (.92, .86, .74), node='Tusks')
    boxed(b, 0)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def bull(P):
    """A heavy bull: thick neck, high shoulders, a broad muzzle."""
    P = P.copy(); y, z = P[:, 1], P[:, 2]; near = 1 - smooth(np.abs(P[:, 0]), .26, .42) * (1 - smooth(z, .16, .32)); P[:, 0] *= 1 + near * (.20 * bell(y, .50, .22) + .10 * bell(y, .1, .4)); P[:, 2] += .06 * bell(y, .42, .28) * smooth(z, .25, .5) + .02 * bell(y, 0, .4) * smooth(z, .2, .4); return about(P, m(0, 2.54, .69), .05, .16, (1.28, 1.12, 1.15))
def slender(P):
    """Slender, with a long low back and a small head."""
    P = P.copy(); y, z = P[:, 1], P[:, 2]; near = 1 - smooth(np.abs(P[:, 0]), .25, .40) * (1 - smooth(z, .16, .32)); P[:, 0] *= 1 - .15 * near * bell(y, .1, .55); P[:, 2] -= .055 * smooth(z, .25, .5) * bell(y, .0, .42); return about(P, m(0, 2.2, .72), .20, .36, (.86, .93, .88))
MAKE = {'Seal_1': dict(bake=True), 'Seal_2': dict(warp=bull, tusk=1.25), 'Seal_3': dict(warp=slender, tusk=.75, eye=1.04)}
def make(n): seal(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
