"""Great lizards: bl.sh BeastLizard.py [Lizard_1 …]
Lizard_1 as on the sheet, Lizard_2 slender with a long neck, Lizard_3 stout with a broad head. Sculpted after lizard.jpg (Shapes/lizard.npz); see AnimalsScaled.py.
The crest and the horns are parts of their own (Spines, Horns): the game shows them on those that have them."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

SKIN = 'Beasts_Lizard'; H = 820; at = Place(1.); m = lambda x, u, v: at((x, (2.05 - u) * H, v * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.2695, body=.219, chest=.2, length=.953, neck=.3294, rise=.5635, skull=.13, muzzle=.347, limb=.11, tail=1.169, sprawl=.15, drop=-.28, sinks=-.037, dock=-.163, hoofs=0)
LINE = [(3.02, .733), (3.10, .746), (3.18, .757), (3.26, .755), (3.34, .748), (3.45, .747), (3.55, .750), (3.63, .750)]
EDGE = [(0, .17), (.7, .19), (1.3, .22), (2., .235), (2.4, .285), (2.6, .32), (2.7, .355), (2.8, .42), (2.9, .52), (2.98, .67)] + LINE # where the pale belly, throat and jaw end
SHEET = dict(right=[(3.252, .885), (3.505, .842), (3.02, .733), (3.30, .64), (2.957, .78)], front=[(.48, .885), (.81, .885), (.585, .807), (.71, .807), (.645, .72), (.645, .645), (.585, .807), (.71, .807)])
def belly(P): y = P[:, 1]; u = 2.05 + y * 1000 / H; return np.minimum(np.interp(u, *np.array(EDGE).T) * H / 1000 - P[:, 2], np.where(u > 2.86, 1., .15 + .11 * bell(u, 2.02, .38)) - np.abs(P[:, 0]))
def lower(P): # the tail lies on the ground
    P = P.copy(); t = np.clip((-.62 - P[:, 1]) / 1.03, 0, 1.05); P[:, 2] -= .118 * t ** 1.2; return P

def lizard(name, warp=None, bake=False, out=None, tris=9800, crest=1., horns=1.):
    b = Beast('lizard', 'lizard', True, row=ROW); M = Mouth([m(0, u, v)[1:] for u, v in LINE])
    def guide(b):
        for u, rx, rz, v in ((2.45, .18, .20, .50), (2.05, .25, .20, .44), (1.6, .19, .17, .40)): b.ball('body', m(0, u, v), (rx, .30, rz), .1)
        tail_guide(b, (.15, .11, .075, .045, .02)); n0, n1, h = b.p('n0.0'), b.p('n0.1'), b.p('head0'); b.cone('n0.0', n0, .17, n1, .17, .08); b.cone('n0.1', n1, .17, h + (0, -.03, -.03), .15, .08); b.ball('head0', m(0, 3.12, .80), (.17, .13, .15), .05); b.cone('head0', m(0, 3.2, .78), .13, m(0, 3.48, .78), .06, .05)
        legs_guide(b, m, ((190, 2.60, .43), (305, 2.555, .29), (318, 2.655, .095), (318, 2.85, .04)), ((180, 1.495, .36), (318, 1.52, .26), (338, 1.42, .09), (345, 1.62, .04)), heel=(.04, .11))
    keep = [(m(0, 3.25, .80), .34, .95), (m(0, .06, .18), .16, .95)] + [(m(s * x, u, .05), .17, .8) for s in (-1, 1) for x, u in ((318, 2.76), (342, 1.52))]
    hang(b, 'lizard', at, tris, keep, guide=guide, jaw=(b.p('jaw0'), M.share(m(0, 0, .42)[2]), 24)); M.weights(b, 'n0.1'); M.close(b)
    e = m(-134, 3.257, .886); b.eye('head0', e, .0370, (.88, .46, .06), .80, .8, rim=.4); add(b, 'lizard', 'claws', at, 'Horn', on_foot, (.10, .085, .07))
    ys = [Y(u) for u in np.arange(3.14, 3.50, .036)]; M.small(b, True, ys); M.small(b, False, [y - .012 for y in ys]); M.inside(b, color=(.46, .20, .18)); tongue(b, 'jaw0', (0, Y(3.10), M.lip(Y(3.10)) - .02), (0, Y(3.25), M.lip(Y(3.25)) - .006), (0, Y(3.42), M.lip(Y(3.42)) - .006), .035, .010, color=(.44, .20, .22))
    split(b, belly); T = TwoTone(belly, .05); marks = dict(right=list(zip(SHEET['right'], [e, m(0, 3.505, .842), m(0, 3.02, .733), m(0, 3.30, .64), m(0, 2.957, .78)])), front=list(zip(SHEET['front'], [e, e * (-1, 1, 1), m(-48, 3.5, .842), m(48, 3.5, .842), m(0, 3.54, .75), m(0, 3.5, .705), m(-48, 3.5, .842), m(48, 3.5, .842)])))
    f = Scales(b, 'lizard', marks, SKIN, wide=1.); f.allow = lambda name, P: 0. if name == 'back' else 1.; under = R.Fit('lizard', 'bottom', b.V, b.F); crisp(f, .35); crisp(under, .35)
    def after(C, P, N, h):
        k = smooth(-N[:, 2], .45, .8)[:, None]; D = under.look(P); ok = under.inside(P)[:, None]; C = C * (1 - k * ok) + D * .75 * k * ok; d = np.abs(P[:, 2] - M.lip(P[:, 1])); near = (P[:, 1] > M.corner - .006) * (h > .5) * (1 - smooth(d, .002, .006)); return C * (1 - .75 * near[:, None])
    T.then = after; f.lay(bake=bake, after=T.after, face=.3); T.mark(b, SKIN)
    # a crest from the nape to the middle of the tail
    us = np.arange(2.84, .55, -.062); plates(b, f, [(0., Y(u), .020, .060, crest * (.016 + .034 * bell(u, 2.35, .6)), .35) for u in us], SKIN + '@spines')
    a = m(-112, 3.03, .945); l = .115 * horns; b.horn('head0', [a + (-.02, .045, -.028), a + (.010, -l * .35, .012), a + (.024, -l * .85, .020), a + (.026, -l * 1.25, .052)], [.024, .021, .013, .002], 'Horn@horn', 8, 3, ring=.05, node='Horns')
    bend(b, (lambda P: warp(lower(P))) if warp else lower)
    b.write(out or 'Beasts/' + name)

def slender(P):
    """A longer neck and a narrow head on a slim body."""
    P = P.copy(); y = P[:, 1]; P[:, 0] *= 1 - .13 * smooth(y, .55, .75) - .10 * bell(y, 0, .35) * (1 - smooth(np.abs(P[:, 0]), .18, .36)); n = smooth(y, .52, .85); P[:, 1] += .10 * n; P[:, 2] += .05 * n; return P
def stout(P):
    """Broad head, deep body, a thick short neck."""
    P = P.copy(); y = P[:, 1]; P[:, 0] *= 1 + .16 * smooth(y, .60, .82) + .14 * bell(y, 0, .4) * (1 - smooth(np.abs(P[:, 0]), .18, .40)); n = smooth(y, .52, .85); P[:, 1] -= .06 * n; P[:, 2] += .035 * smooth(P[:, 2], .38, .56) * bell(y, .05, .45); return P
MAKE = {'Lizard_1': dict(bake=True), 'Lizard_2': dict(warp=slender, crest=1.3, horns=1.3), 'Lizard_3': dict(warp=stout, crest=.8, horns=.8)}
def make(n): lizard(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
