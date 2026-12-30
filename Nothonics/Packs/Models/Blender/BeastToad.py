"""Great toads: bl.sh BeastToad.py [Toad_1 …]
Toad_1 as on the sheet, Toad_2 broad and blown up with a wide head, Toad_3 lean and long with a pointed snout and high eyes. Sculpted after toad.webp (Shapes/toad.npz, made by
Shapes/toad.cjs); see AnimalsScaled.py. The greater warts are shape, the small ones picture. Belly and throat take the game's @light."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

SKIN = 'Beasts_Toad'; H = 660; h_ = H / 1000; at = Place(1.); m = lambda x, u, v: at((x * H, (.75 - u) * H, v * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.10, body=.36, chest=.1, length=.58, neck=.12, rise=1.3, skull=.1, muzzle=.12, limb=.10, tail=.1, sprawl=.13, drop=-.3, sinks=0., dock=0., hoofs=0)
LINE = [(1.245, .642), (1.275, .631), (1.32, .637), (1.40, .661), (1.50, .694), (1.60, .717), (1.68, .725)]
EDGE = np.array([(0, .02), (.3, .10), (.5, .15), (.8, .19), (.95, .22), (1.05, .30), (1.13, .43), (1.20, .55), (1.245, .625), *LINE[1:]]) # where the pale belly and throat end
FRONT = [((.595, .875), (-.262, 1.44, .872)), ((1.075, .875), (.262, 1.44, .872)), ((.765, .852), (-.075, 1.565, .853)), ((.898, .852), (.075, 1.565, .853)), ((.832, .715), (0, 1.62, .72)), ((.50, .642), (-.355, 1.25, .64)), ((1.165, .642), (.355, 1.25, .64)), ((.832, .50), (0, 1.33, .50)), ((.4, .10), (-.525, 1.22, .10)), ((1.265, .10), (.525, 1.22, .10))]
def belly(P):
    u, v, x = .75 + P[:, 1] / h_, P[:, 2] / h_, np.abs(P[:, 0]) / h_; side = np.where(u > .95, np.interp(v, (.20, .28, .36, .46, .56, .63), (.46, .42, .36, .325, .335, .40)) + 1. * smooth(u, 1.20, 1.26) + .008 * np.sin(v * 71), np.interp(u, (.2, .4, .9), (.10, .24, .42))); side = np.where((u > 1.12) & (v < .2), -1, side); return np.minimum(np.interp(u, *EDGE.T) - v, side - x) * h_

def toad(name, warp=None, bake=False, out=None, tris=13200, eye=1.):
    b = Beast('toad', 'none', True, row=ROW); M = Mouth([m(0, u, v)[1:] for u, v in LINE])
    def guide(b):
        for u, rx, rz, v in ((1.0, .27, .24, .54), (.72, .29, .25, .46), (.42, .22, .19, .38)): b.ball('body', m(0, u, v), (rx, .22, rz), .1)
        n0, n1, h = b.p('n0.0'), b.p('n0.1'), b.p('head0'); b.cone('n0.0', m(0, 1.12, .62), .19, m(0, 1.18, .64), .19, .06); b.cone('n0.1', m(0, 1.18, .64), .19, m(0, 1.22, .67), .19, .06); b.ball('head0', m(0, 1.36, .74), (.22, .13, .14), .05); b.cone('head0', m(0, 1.36, .74), .15, m(0, 1.58, .75), .06, .05)
        legs_guide(b, m, ((.27, 1.16, .45), (.56, 1.03, .33), (.525, 1.22, .085), (.53, 1.36, .035)), ((.20, .33, .34), (.58, .46, .28), (.42, .16, .09), (.60, .40, .035)), r=((.075, .065, .045), (.10, .085, .05)), toe=.045, heel=(.01, .05))
    keep = [(m(0, 1.42, .78), .27, .95)] + [(m(s * x, u, .04), r, .97) for s in (-1, 1) for x, u, r in ((.53, 1.34, .13), (.66, .46, .20))] + [(m(s * x, u, v), .13, .72) for s in (-1, 1) for x, u, v in ((.56, 1.03, .33), (.58, .46, .28), (.36, .12, .22), (.40, 1.09, .43))] + [(m(0, .85, .75), .36, .55), (m(0, .15, .42), .17, .6), (m(0, .85, .10), .24, .5)]
    hang(b, 'toad', at, tris, keep, guide=guide, jaw=(b.p('jaw0'), M.share(m(0, 0, .45)[2], back=.06), 22)); M.weights(b, 'n0.1'); M.close(b, thick=.009)
    r = .0400 * eye; e = m(-.229, 1.424, .872); b.eye('head0', e, r, (.74, .67, .04), .62, 1.75, rim=.45, sides=16)
    M.inside(b, color=(.55, .26, .24), thin=.0028); tongue(b, 'jaw0', (0, Y(1.28), M.lip(Y(1.28)) - .02), (0, Y(1.42), M.lip(Y(1.42)) - .006), (0, Y(1.56), M.lip(Y(1.56)) - .006), .075, .012, color=(.55, .26, .26))
    split(b, belly); T = TwoTone(belly, .075, over=.004); T.meet = (.50, .13, 1.22); f = Scales(b, 'toad', {}, SKIN, wide=1., head=1.7); T.skin = f; L = 1.65
    f.fits = dict(right=Exact('toad', 'right', h_, (.75, 0)), front=Exact('toad', 'front', h_, (.832, 0), [(g, m(*p)) for g, p in FRONT]), back=Exact('toad', 'back', h_, (.794, 0)), top=Exact('toad', 'top', L * h_, (.5285, .75 / L))); under = Exact('toad', 'bottom', L * h_, (.506, .72 / L)); crisp(f, .45); crisp(under, .45)
    f.allow = lambda name, P: np.where((P[:, 1] < .10), .0, 1.) if name == 'front' else np.where(P[:, 1] < -.15, 1., .0)
    f.legs_top = lambda P: 1. * (P[:, 1] < .05)
    def after(C, P, N, h):
        low = belly(P) > -.01; k = np.where(low, smooth(-N[:, 2], .0, .7), smooth(-N[:, 2], .45, .8))[:, None]; D = under.look(P); ok = under.inside(P)[:, None]; C = C * (1 - k * ok) + D * .8 * k * ok; C = even(C, P, low, .055, .85); d = np.abs(P[:, 2] - M.lip(P[:, 1])); near = (P[:, 1] > M.corner - .004) * (h > .5) * (1 - smooth(d, .002, .005)); return C * (1 - .72 * near[:, None])
    T.then = after; f.lay(bake=bake, after=T.after, face=.2, chroma=.88); T.mark(b, SKIN)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def blown(P):
    """Blown up: broad flanks, a wide head."""
    P = P.copy(); y, z = P[:, 1], P[:, 2]; body = smooth(z, .06, .20) * (1 - smooth(np.abs(P[:, 0]), .30, .54)); P[:, 0] *= 1 + .17 * body * bell(y, .05, .42) + .10 * smooth(y, .30, .45) * smooth(z, .2, .35); P[:, 2] += .060 * smooth(z, .25, .60) * bell(y, -.02, .30); return about(P, m(0, 1.24, .50), .12, .30, (1.15, 1.15, 1.2))
def lean(P):
    """Lean, high in front, with a longer snout and eyes that stand up."""
    P = P.copy(); y, z = P[:, 1], P[:, 2]; P[:, 0] *= 1 - .16 * smooth(z, .10, .22) * bell(y, .05, .45); n = smooth(y, -.10, .42) * smooth(z, .12, .40); P[:, 2] += .055 * n; P[:, 1] += .045 * n + .05 * smooth(y, .40, .58) * smooth(z, .3, .4); return P
MAKE = {'Toad_1': dict(bake=True), 'Toad_2': dict(warp=blown), 'Toad_3': dict(warp=lean)}
def make(n): toad(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
