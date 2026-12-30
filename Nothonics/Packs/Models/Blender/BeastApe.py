"""Apes on their knuckles: bl.sh BeastApe.py [Ape_1 …]
Ape_1 as on the sheet, Ape_2 a heavy one with a high crown and great shoulders, Ape_3 slight with long limbs. Sculpted after ape.png (Shapes/ape.npz); see AnimalsScaled.py.
Bare skin (face, ears, hands, feet) takes the game's @skin. The bones have a tail, for the one of legend that has a snake there: a part of its own, Serpent, which the game shows only on that one."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

SKIN = 'Beasts_Ape'; H = 1250; h_ = H / 1000; at = Place(1.); m = lambda x, u, v: at((x, (.53 - u) * H, v * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.78, body=.248, chest=.24, length=.52, neck=.102, rise=.671, skull=.3, muzzle=.02, limb=.14, tail=1.7, sprawl=.05, drop=-.5, sinks=-.30, dock=-.2032, hoofs=0)
LINE = [(.898, .7525), (.912, .748), (.93, .7435), (.948, .7405), (.985, .7385)]
FACE = [(.860, .86), (.867, .892), (.890, .910), (.925, .914), (1.1, .92), (1.1, .68), (.935, .692), (.900, .704), (.872, .722), (.857, .750), (.860, .785), (.872, .805), (.861, .825)]
FRONT = [((.305, .830), (-50, .912, .8545)), ((.393, .830), (50, .912, .8545))] * 4 + [ ((.349, .766), (0, .945, .803)), ((.349, .694), (0, .945, .741)), ((.298, .712), (-60, .905, .752)), ((.400, .712), (60, .905, .752)), ((.349, .667), (0, .92, .708)), ((.349, .868), (0, .935, .885)), ((.225, .90), (-141, .815, .90)), ((.473, .90), (141, .815, .90))]
def bare(P):
    u, v, x = .53 + P[:, 1] / h_, P[:, 2] / h_, np.abs(P[:, 0]); top = (.925 - .055 * np.clip(x / .112, 0, 1) ** 2.5) * h_ - P[:, 2]; face = np.minimum(np.minimum(within(FACE, np.stack([u, v - .02 * (v > .85)], 1)) * h_, .112 - x), top); ear = np.minimum(x - .125, .078 - np.linalg.norm((P * (0, 1, 1) - m(0, .812, .892) * (0, 1, 1)), axis=1)); ear = np.where(v > .82, np.minimum(ear, .180 - x), -9)
    hand = np.where((u > .62) & (v < .3), (.094 + .25 * np.maximum(.785 - u, 0)) * h_ - P[:, 2] + .010 * np.sin(P[:, 0] * 71 + 1) + .006 * np.sin(P[:, 0] * 173), -9); foot = np.where((u < .56) & (v < .3), (.062 + .14 * np.maximum(u - .27, 0)) * h_ - P[:, 2], -9); return np.maximum(np.maximum(face, ear), np.maximum(hand, foot))

def ape(name, warp=None, bake=False, out=None, tris=13900):
    b = Beast('ape', 'serpent', row=ROW); M = Mouth([m(0, u, v)[1:] for u, v in LINE])
    def guide(b):
        for u, v, rx, rz in ((.60, .76, .20, .22), (.40, .68, .19, .20), (.20, .62, .18, .18)): b.ball('body', m(0, u, v), (rx, .20, rz), .08)
        n0, n1, h = b.p('n0.0'), b.p('n0.1'), b.p('head0'); b.cone('n0.0', m(0, .70, .82), .14, n0 + (0, 0, .03), .12, .05); b.cone('n0.1', n0 + (0, 0, .03), .12, m(0, .79, .86), .11, .05); b.ball('head0', m(0, .845, .87), (.13, .11, .15), .04); b.cone('head0', m(0, .87, .80), .10, m(0, .91, .75), .07, .04); b.ball('head0', m(-135, .812, .892), .06, .02, mir=True)
        legs_guide(b, m, ((222, .665, .78), (322, .625, .455), (332, .795, .12), (336, .82, .03)), ((140, .21, .56), (184, .375, .40), (180, .275, .10), (180, .43, .035)), r=((.125, .09, .06), (.17, .105, .065)), toe=.05, heel=(.0, .07))
    keep = [(m(0, .89, .81), .20, .95)] + [(m(s * x, u, .05), r, .70) for s in (-1, 1) for x, u, r in ((330, .815, .13), (170, .42, .13))] + [(m(s * 135, .812, .892), .08, .85) for s in (-1, 1)] + [(m(s * x, u, v), r, k) for s in (-1, 1) for x, u, v, r, k in ((310, .63, .47, .20, .6), (240, .66, .84, .22, .55), (185, .35, .40, .20, .6), (170, .15, .57, .2, .5))] + [(m(0, .45, .85), .45, .5)]
    hang(b, 'ape', at, tris, keep, guide=guide, jaw=(b.p('jaw0'), M.share(m(0, 0, .62)[2], back=.05), 20)); M.weights(b, 'n0.1'); M.close(b, thick=.004)
    e = m(-50.5, .8992, .8530); b.eye('head0', e, .0165, (.10, 1, -.04), .42, 1., rim=.12); ys = [Y(u) for u in (.916, .924, .931)]; M.small(b, True, ys, .008); M.small(b, False, ys, .008); M.inside(b, color=(.42, .16, .14), deep=.03, thin=.0014); tongue(b, 'jaw0', (0, Y(.895), M.lip(Y(.895)) - .012), (0, Y(.912), M.lip(Y(.912)) - .004), (0, Y(.93), M.lip(Y(.93)) - .004), .026, .007, color=(.55, .24, .24))
    # the fur is shaggy: its outline goes up and down in tufts that lie along it
    w = smooth(-bare(b.V), .02, .07) * (1 - smooth(b.V[:, 1], .27, .36)) * (np.abs(b.V[:, 2] - .04) > .04); b.V = b.V + b.N * (w * (.0085 * noise(b.V, (.045, .05, .075)) + .006 * noise(b.V, (.03, .03, .05), 3) + .002))[:, None]; b.find()
    split(b, bare); T = TwoTone(bare, .02, at=78, over=.0012); T.meet = (.40, .022, 1.); T.ragged = lambda P: .013 * noise(P, (.0055, .012, .05)) - .012; f = Scales(b, 'ape', {}, SKIN, wide=1., head=2.5); T.skin = f
    def beside(P): # behind the ears there is hair
        u, v, x = .53 + P[:, 1] / h_, P[:, 2] / h_, np.abs(P[:, 0]); k = (x < .1235) & (u > .765) & (u < .848) & (v > .835) & (v < .955); u = np.where(k, .846 + (u - .765) * .3, u); return np.stack([P[:, 0], (u - .53) * h_, P[:, 2]], 1)
    def ahead(P): # the hind legs stand farther away on the sheet; the shoulders have no ears
        P = P.copy(); hind = (P[:, 1] < .02) & (P[:, 2] < .72); P[:, 2] = np.where(hind, .075 * h_ + .90 * P[:, 2], P[:, 2]); P[:, 0] = np.where(hind, P[:, 0] * .79, P[:, 0]); k = ((P[:, 1] < .30) | ((np.abs(P[:, 0]) > .178) & (P[:, 1] < .37))) & (P[:, 2] > .78 * h_); P[:, 0] = np.where(k, np.sign(P[:, 0]) * np.maximum(np.abs(P[:, 0]), .19 + .5 * np.abs(P[:, 0])), P[:, 0]); return P
    f.fits = dict(right=Exact('ape', 'right', h_, (.53, 0), other=beside), front=Exact('ape', 'front', h_, (.349, 0), [(g, m(*p)) for g, p in FRONT], other=ahead), back=Exact('ape', 'back', h_, (.3875, 0)), top=Exact('ape', 'top', .937 * h_, (.433, .475 / .937)))
    f.allow = lambda name, P: np.maximum(smooth(.70 - P[:, 2], .0, .08), smooth(P[:, 1], -.02, .10)) if name == 'front' else np.where(P[:, 1] < -.2, 1., .0)
    f.allow_top = lambda P: 1. - (P[:, 1] > .24) * (P[:, 2] < .87 * h_) * smooth(np.abs(P[:, 0]), .06, .09)
    crisp(f, .5, gain=1.2)
    def after(C, P, N, h):
        d = np.abs(P[:, 2] - M.lip(P[:, 1])); near = (P[:, 1] > M.corner - .003) * (h > .5) * (1 - smooth(d, .0010, .0032)); C = C * (1 - .7 * near[:, None]); grey = (P[:, 2] < .13) & ((C.max(1) - C.min(1)) < .30 * C.max(1)) & (C.max(1) > .14); C = np.where(grey[:, None], np.array((.30, .175, .135)), C); hind = (P[:, 1] < .02) & (P[:, 2] < .75) & (P[:, 2] > .16) & (N[:, 1] > .2); l_ = C.mean(1); C = np.where(hind[:, None], C * np.minimum(1, 1.3 * np.median(l_[hind]) / np.maximum(l_, 1e-6))[:, None], C); chest = (P[:, 1] > -.12) & (np.abs(P[:, 0]) < .23) & (P[:, 2] > .50) & (P[:, 2] < 1.02) & (P[:, 1] < .30) & (N[:, 0] < .75); C = even(C, P, chest, .05, .85); # the paper between thumb and finger
        s = (P[:, 2] < .02) * smooth(-N[:, 2], .5, .8); return C * (1 - .35 * s[:, None])
    T.then = after; f.lay(bake=bake, after=T.after, face=.2, at=82); T.mark(b, SKIN, 'skin')
    # the snake: a tail for the one that has it
    J = [m(0, .13, .64)] + [b.p(f't0.{i}') for i in range(1, 5)]; e = unit(J[4] - J[3]); P = np.array([tuple(q) for q in curve([*J, J[4] + e * .07 + (0, 0, .015), J[4] + e * .15 + (0, 0, .005)], 4)]); s = np.linspace(0, 1, len(P)); r = np.interp(s, (0, .3, .6, .80, .86, .93, 1), (.050, .042, .034, .026, .038, .032, .010)); K = unit(np.gradient(P, axis=0)); V = []; N = []; UV = []; run = 0; ns = 10
    for i in range(len(P)):
        a_ = unit(np.cross(K[i], (0, 0, 1.))); c_ = np.cross(a_, K[i]); run += np.linalg.norm(P[i] - P[i - 1]) if i else 0; flat = 1 + .35 * smooth(s[i], .8, .87)
        for j in range(ns + 1): a = j / ns * math.tau; V.append(P[i] + a_ * math.cos(a) * r[i] * flat + c_ * math.sin(a) * r[i] / flat); N.append(a_ * math.cos(a) + c_ * math.sin(a)); UV.append((j / ns * .26, run))
    k = ns + 1; F = [q for i in range(len(P) - 1) for j in range(ns) for a in [i * k + j] for q in ((a, a + k + 1, a + 1), (a, a + k, a + k + 1))]; W = np.zeros((len(V), len(b.at))); t = np.repeat(np.clip(np.interp(s, np.linspace(0, 4 / 6., 5).tolist() + [1.], (0, 1, 2, 3, 4, 4)), 0, 4), k)
    for q in range(5): W[:, b.id[f't0.{q}']] = np.maximum(1 - np.abs(t - q - .5 * (q < 4) + (.5 if q == 4 else 0) * 0), 0)
    b.bit(V, F, 'Scales@coat', None, (1, 1, 1), np.array(UV), N, 'Serpent', W / np.maximum(W.sum(1, keepdims=True), 1e-6)); i = int(.90 * (len(P) - 1)); q = P[i]; b.eye('t0.4', q + np.cross(K[i], (0, 0, 1.)) * .030 + (0, 0, .016), .009, (1, .6, .2), .5, .3, mir=False, sides=8, rings=(0, .42, .5, .9, 1.4)); b.bits[-1]['node'] = 'Serpent'; b.eye('t0.4', q - np.cross(K[i], (0, 0, 1.)) * .030 + (0, 0, .016), .009, (-1, .6, .2), .5, .3, mir=False, sides=8, rings=(0, .42, .5, .9, 1.4)); b.bits[-1]['node'] = 'Serpent'
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def heavy(P):
    """Great shoulders and arms, a high crown, a deep belly."""
    P = P.copy(); y, z = P[:, 1], P[:, 2]; P[:, 0] *= 1 + .13 * bell(y, .12, .34) * smooth(z, .25, .6) * (1 - smooth(y, .33, .42)); crown = smooth(z, 1.12, 1.23) * bell(y, .33, .12) * (1 - smooth(np.abs(P[:, 0]), .05, .13)); P[:, 2] += .055 * crown + .03 * smooth(z, .85, 1.1) * bell(y, .05, .25); P[:, 2] -= .035 * bell(y, -.05, .2) * (1 - smooth(z, .70, .85)) * (1 - smooth(np.abs(P[:, 0]), .12, .22)) * smooth(z, .5, .6); return P
def slight(P):
    """Slim, on longer legs, with a small jaw."""
    P = P.copy(); y, z = P[:, 1], P[:, 2]; hand = smooth(z, .14, .3); P[:, 0] *= 1 - .11 * hand * (1 - smooth(y, .33, .42)); P[:, 2] = z + .06 * smooth(z, .12, .75); return about(P, np.array((0, .46, 1.0)), .08, .20, (.94, .96, .95))
MAKE = {'Ape_1': dict(bake=True), 'Ape_2': dict(warp=heavy), 'Ape_3': dict(warp=slight)}
def make(n): ape(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
