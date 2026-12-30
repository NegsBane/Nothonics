"""Tortoises: bl.sh BeastTortoise.py [Tortoise_1 …]
Tortoise_1 as on the sheet, Tortoise_2 with a high steep shell, Tortoise_3 low and broad. Sculpted after tortoise.webp (Shapes/tortoise.npz): the animal, and its shell as a part of its own,
with scutes. The shell takes the game's @shell. Moss and grass on it (Growth) belong to those of legend that carry a land on their back: the game shows it on them alone."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

SKIN = 'Beasts_Tortoise'; H = 720; h_ = H / 1000; at = Place(1.); m = lambda x, u, v: at((x, (.76 - u) * H, v * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.193, body=.303, chest=.1, length=.703, neck=.2172, rise=.2087, skull=.1, muzzle=.06, limb=.08, tail=.21, sprawl=.05, drop=-.45, sinks=0., dock=-.186, hoofs=0)
FRONT = [((.478, .640), (-64, 1.688, .673)), ((.618, .640), (64, 1.688, .673)), ((.532, .628), (-9, 1.766, .668)), ((.560, .628), (9, 1.766, .668)), ((.546, .558), (0, 1.758, .602)), ((.546, .51), (0, 1.74, .565)), ((.546, .695), (0, 1.68, .727)), ((.45, .56), (-72, 1.62, .60)), ((.642, .56), (72, 1.62, .60))]
FAR = np.array((0, 20., 0)) # where the shell stands while the picture is made

def tortoise(name, warp=None, bake=False, out=None, tris=5600, plates_=4300):
    b = Beast('tortoise', 'stub', True, row=ROW)
    def guide(b):
        b.ball('body', m(0, .76, .42), (.30, .42, .12), .05); n0, n1, h = b.p('n0.0'), b.p('n0.1'), b.p('head0'); b.cone('body', m(0, 1.0, .46), .14, m(0, 1.18, .48), .12, .03); b.cone('n0.0', n0, .085, n1, .075, .03); b.cone('n0.1', n1, .075, h, .07, .03); b.cone('head0', m(0, 1.60, .625), .07, m(0, 1.73, .63), .05, .03)
        legs_guide(b, m, ((190, 1.19, .42), (292, 1.30, .26), (286, 1.30, .07), (284, 1.36, .03)), ((190, .36, .40), (250, .27, .22), (252, .225, .07), (254, .29, .03)), r=((.085, .075, .065), (.085, .072, .065)), toe=.05, heel=(.02, .03)); q = b.p('t0.0'); b.cone('t0.0', q, .035, b.p('t0.1'), .02, .02)
    keep = [(m(0, 1.67, .63), .13, .95)] + [(m(s * x, u, .04), .12, .7) for s in (-1, 1) for x, u in ((284, 1.33), (252, .25))]
    hang(b, 'tortoise', at, tris, keep, guide=guide, soft=.03); M = Mouth([m(0, u, v)[1:] for u, v in ((1.612, .600), (1.65, .5975), (1.69, .605), (1.725, .609), (1.755, .604), (1.80, .600))]); M.close(b, thick=.005)
    # the shell: points of its own, all on the trunk
    (V, F), (V2, F2) = fewer(*part('tortoise', 'shell'), plates_), fewer(*part('tortoise', 'plastron'), 700); F = np.concatenate([F, F2 + len(V)]); V = at(np.concatenate([V, V2])); o = mesh(V, F, 'shell'); N = nrm(o); bpy.data.objects.remove(o)
    if (np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]) * N[F[:, 0]]).sum() < 0: N = -N
    if (N * (V - V.mean(0))).sum() < 0: F = F[:, ::-1]; N = -N
    n0, n1 = len(b.V), len(b.F); W = np.zeros((len(V), b.W.shape[1])); W[:, 0] = 1; b.V = np.concatenate([b.V, V + FAR]); b.N = np.concatenate([b.N, N]); b.W = np.concatenate([b.W, W]); b.F = np.concatenate([b.F, F + n0]); b.bend = np.concatenate([b.bend, np.zeros(len(V))]); b.reg = np.concatenate([b.reg, np.zeros(len(V), b.reg.dtype)]); b.color = np.ones((len(b.V), 3)); b.fmat = np.array([SKIN + '@coat'] * len(b.F), dtype=object); b.find()
    add(b, 'tortoise', 'claws', at, 'Horn', on_foot, (.52, .46, .38)); e = m(-60.5, 1.686, .673)
    f = Scales(b, 'tortoise', {}, SKIN, wide=1., head=1.8); f.PARTS = f.PARTS + ('shell',); f.part[n1:] = 'shell'; f.ends = (.55, .55); home = lambda P: P - FAR * (P[:, 1:2] > 9); lim = 1.775
    def beside(P): # skin that the shell hides on the sheet takes that of the neck; the shell in front of the legs its own rim
        far = P[:, 1] > 9; q = home(P); u, v = .76 + q[:, 1] / h_, q[:, 2] / h_; neck = ~far & (u > .8) & (np.abs(q[:, 0]) < .115 + .3 * np.maximum(v - .45, 0)) & (v > .42); arm = ~far & ~neck & (u > .7) & (v > .16); leg = ~far & (u < .7) & (v > .16); u0, v0 = u, v; u = np.where(neck, np.maximum(u, 2.76 - u), np.where(arm, u + .13 * (1 - smooth(u, 1.08, 1.34)), u)); v = np.where(leg & (v > .37), .74 - v, np.where(arm, v - .17 * smooth(v0, .20, .50), v)); return np.stack([q[:, 0], (u - .76) * h_, v * h_], 1)
    front = lambda P: (lambda far, q: np.stack([q[:, 0], q[:, 1], q[:, 2] - 2 * ~far * smooth(np.abs(q[:, 0]), .07, .15) * np.maximum(q[:, 2] - .46 * h_, 0)], 1))(P[:, 1] > 9, home(P))
    f.fits = dict(right=Exact('tortoise', 'right', h_, (.76, 0), other=beside), front=Exact('tortoise', 'front', h_, (.546, 0), [(g, m(*p)) for g, p in FRONT], other=front), back=Exact('tortoise', 'back', h_, (.535, 0), other=home), top=Exact('tortoise', 'top', h_ * lim, (.342, .76 / lim), other=home)); under = Exact('tortoise', 'bottom', h_ * lim, (.372, .76 / lim), other=home); crisp(f, .6); crisp(under, .6)
    f.allow = lambda name, P: (lambda q, far: np.where(far, 1., np.where(q[:, 1] > .2, 1., 0.)) if name == 'front' else np.where(far, 1., np.where(q[:, 1] < -.2, 1., 0.)))(home(P), P[:, 1] > 9)
    f.allow_top = lambda P: np.where(P[:, 1] > 9, 1., smooth(P[:, 1], .44, .52) * smooth(.14 - np.abs(P[:, 0]), 0, .03)) # above the shoulders the sheet shows the shell
    T = TwoTone(lambda P: P[:, 1] - 9., .001, at=80, over=0.)
    def after(C, P, N, h):
        k = (smooth(-N[:, 2], .5, .8) * (P[:, 1] > 9) * (P[:, 2] < .30))[:, None]; D = under.look(P); C = C * (1 - k) + D * .8 * k; s = ((P[:, 2] < .012) & (P[:, 1] < 9))[:, None]; return C * (1 - .4 * s)
    T.then = after; f.lay(bake=bake, after=T.after, face=.2); T.mark(b, SKIN, 'shell'); b.V = home(b.V); b.find()
    b.eye('head0', e, .0125, (.90, .42, .04), .60, 1., rim=.3)
    # what grows on some: moss, a second skin on parts of the shell, thickest in the joints of the scutes
    S = V; around = np.zeros_like(S); many = np.zeros(len(S))
    for i, j in ((0, 1), (1, 2), (2, 0)): np.add.at(around, F[:, i], S[F[:, j]]); np.add.at(many, F[:, i], 1)
    deep = np.clip(((around / np.maximum(many, 1)[:, None] - S) * N).sum(1) / .004, -1, 1); much = 1.3 * fbm(S * 5.5, 4, 7) + .22 * deep + .55 * smooth(S[:, 2], .40, .66) - .42; G = F[((much > 0)[F].all(1)) & (S[F][:, :, 2].min(1) > .36)]
    i, G = np.unique(G, return_inverse=True); G = G.reshape(-1, 3); e = np.sort(np.concatenate([G[:, :2], G[:, 1:], G[:, ::2]]), 1); e, c = np.unique(e, axis=0, return_counts=True); rim = np.zeros(len(i), bool); rim[e[c == 1]] = True
    o = mesh(S[i] + N[i] * np.where(rim, -.003, .007 + .010 * np.clip(much[i] / .3, 0, 1) * (.6 + .8 * np.random.RandomState(4).rand(len(i))))[:, None], G, 'moss'); print('moss', len(G)); o.data.materials.append(mat('Moss')); smart_uv(o); soften(o, 70); b.thing(o, 'body', 'Growth')
    boxed(b, 0)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def high(P):
    """A high steep shell, longer legs."""
    P = P.copy(); near = 1 - smooth(np.abs(P[:, 1]), .52, .66); P[:, 2] += .035 * smooth(P[:, 2], .06, .28) + .10 * smooth(P[:, 2], .30, .72) * near; P[:, 0] *= 1 - .06 * near * smooth(P[:, 2], .2, .4); return P
def low(P):
    """Low and broad."""
    P = P.copy(); near = 1 - smooth(np.abs(P[:, 1]), .52, .66); P[:, 2] -= .085 * smooth(P[:, 2], .33, .72) * near + .02 * smooth(P[:, 2], .05, .25); P[:, 0] *= 1 + .09 * smooth(np.abs(P[:, 0]), .05, .3) * (1 - smooth(P[:, 1], .48, .6)); return P
MAKE = {'Tortoise_1': dict(bake=True), 'Tortoise_2': dict(warp=high), 'Tortoise_3': dict(warp=low)}
def make(n): tortoise(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
