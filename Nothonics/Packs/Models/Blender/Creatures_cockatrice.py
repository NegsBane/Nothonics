"""The cockatrice, from its sheet of views: bl.sh Creatures_cockatrice.py [bake] [Cockatrice_2 …]

1: as the sheet shows it: a cock with a serrated comb and long wattles, scaled like a snake, with a serpent's tail that trails on the ground. 2: an old heavy one: a tall comb,
long spurs, a thick tail with large thorns. 3: a lean one: a small comb, short wattles, a thin tail. All have the same picture (Assets/Materials/Creatures_Cockatrice).
Its body and belly take the game's colors; the feathers of its neck keep those of the sheet.

The wings hang from the arms like curtains, as in the sheet's front view, a little swept back: the game folds a wing by turning it back, and then it lies along the flank as in the side view.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
# How the six views of the sheet lie on the model (see Creatures_ref.py): right, up, how long, the place in the middle
SHEET = {'left': ((0, -1, 0), (0, 0, 1), 1.09, (0, -.2, .40)), 'right': ((0, 1, 0), (0, 0, 1), 1.09, (0, -.2, .40)), 'front': ((-1, 0, 0), (0, 0, 1), .80, (0, 0, .40), 'h'), 'back': ((1, 0, 0), (0, 0, 1), .80, (0, 0, .40), 'h'),
         'top': ((1, 0, 0), (0, 1, 0), 1.09, (0, -.2, .4), 'h'), 'bottom': ((-1, 0, 0), (0, 1, 0), 1.09, (0, -.2, .4), 'h')}
LINES = .8  # grey brackets stand beside the sheet's views
from Creatures_flesh import *
import Creatures_ref as ref
PIC = 'Creatures_Cockatrice'; deg = math.radians; BACK, BELLY = deg(125), deg(70); NECK = .66  # where along its middle line the neck's own charts begin
# Its middle line from the tip of the tail to the crown, in the plane x = 0: y, z, half its height there, how wide against that
LINE = np.array([(-.74, .056, .004, 1), (-.647, .05, .012, 1), (-.555, .042, .02, 1), (-.46, .056, .027, 1), (-.387, .10, .033, 1), (-.32, .175, .04, 1), (-.247, .268, .052, 1), (-.154, .305, .075, 1), (-.06, .347, .098, 1.02), (.05, .385, .125, .95), (.12, .40, .13, .9),
                 (.16, .47, .105, .85), (.2, .54, .085, .85), (.235, .61, .07, .8), (.255, .67, .05, .8), (.262, .715, .02, .8)])
BUILD = {1: dict(fat=1., tail=1., comb=1., wattle=1., spur=1., thorn=1.), 2: dict(fat=1.12, tail=1.3, comb=1.4, wattle=1.3, spur=1.9, thorn=2.4), 3: dict(fat=.9, tail=.78, comb=.55, wattle=.5, spur=.6, thorn=.6)}
# The right wing as the back view shows it, spread: x, z along its arm, and of the tips of its feathers
ARM = np.array([(.07, .47), (.10, .49), (.13, .505), (.16, .52), (.19, .53), (.22, .54), (.25, .545), (.28, .535), (.31, .515), (.335, .49)]); TIPS = np.array([(.085, .40), (.135, .34), (.19, .29), (.23, .25), (.27, .22), (.31, .19), (.36, .18), (.39, .22), (.395, .33), (.37, .44)])
THIGH = (np.array((0, .02, .30)), np.array((0, -.042, .152)), [.05, .056, .042, .024]); SHANK = (np.array((0, -.042, .152)), np.array((0, .01, .02)), [.015, .014])  # the leg in the side view: from, to, half its width
class Spine:
    """A body around a bent line in the plane of its middle. Along it: 0 at the tip of the tail, 1 at the crown. Around it: 0 on the back, +-pi below, positive on the side of +x."""
    def __init__(s, line, n=260):
        P = line[:, :2]; t = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); q = np.linspace(0, t[-1], n); s.c = np.stack([ref.soft(t, P[:, k], q) for k in range(2)], 1); s.r = ref.soft(t, line[:, 2], q); s.f = ref.soft(t, line[:, 3], q)
        T = np.gradient(s.c, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); s.n = np.stack([-T[:, 1], T[:, 0]], 1); s.k = n; s.at = t / t[-1]
    def surf(s, a, th):
        x = np.clip(a, 0, 1) * (s.k - 1); i = np.minimum(x.astype(int), s.k - 2); f = x - i; g = lambda q: (q[i].T * (1 - f) + q[i + 1].T * f).T; c, n_, r, fl = g(s.c), g(s.n), g(s.r), g(s.f)
        P = np.stack([fl * r * np.sin(th), c[:, 0] + n_[:, 0] * r * np.cos(th), c[:, 1] + n_[:, 1] * r * np.cos(th)], 1); N = np.stack([np.sin(th) / fl, n_[:, 0] * np.cos(th), n_[:, 1] * np.cos(th)], 1); return P, N / np.linalg.norm(N, axis=1, keepdims=True)
    def param(s, p):
        """Where places are: how far along, and the angle around."""
        out = []  # not the nearest point of the line alone: around a bend that would be one point for a wide piece of skin, and the picture would smear
        for j in range(0, len(p), 4000): d = np.sqrt(((p[j:j + 4000, None, 1:] - s.c[None]) ** 2).sum(2)); w = np.exp(-(d - d.min(1, keepdims=True)) / .03); out.append((w * np.arange(s.k)).sum(1) / w.sum(1))
        x = np.concatenate(out); i = np.minimum(x.astype(int), s.k - 2); f = (x - i)[:, None]; c = s.c[i] * (1 - f) + s.c[i + 1] * f; n_ = s.n[i] * (1 - f) + s.n[i + 1] * f; return x / (s.k - 1), np.arctan2(p[:, 0] / s.f[i], ((p[:, 1:] - c) * n_).sum(1))
def spine(n): b = BUILD[n]; l = LINE.copy(); l[:7, 2] *= b['tail']; l[7:12, 2] *= b['fat']; l[12:, 2] *= .5 + .5 * b['fat']; return Spine(l), l
def atlas(F=None):
    """The picture of all of them: back and belly of body and tail, the neck with the head behind and before, a wing from outside and from inside, a thigh and a shank."""
    A_ = ref.Atlas(PIC, 1024, 512); S, _ = spine(1)
    def tube(s0, s1, mid, reach): return lambda a, b: (lambda c, w: (c, w > .04))(*ref.project(F, *S.surf(s0 + a * (s1 - s0), mid + (b - .5) * 2 * reach), 2.5, only=('left', 'right', 'front', 'back')))
    def wing(view): return lambda a, b: (lambda c, k: (c, k > .9))(*F[view].sample((ref.line(ARM, a) * (1 - b)[:, None] + ref.line(TIPS, a) * b[:, None])[:, [0, 0, 1]] * (1, 0, 1), core=1))
    def limb(part):
        p0, p1, rad = part; d = unit(p1 - p0); across = np.array((0, -d[2], d[1]))
        return lambda a, b: (lambda c, k: (c, k > .9))(*F['left'].sample(p0 + np.outer(a, p1 - p0) + np.outer(np.sin((b - .5) * math.tau) * np.interp(a, np.linspace(0, 1, len(rad)), rad) * .8, across), core=1))
    A_.chart('back', (0, .62, .6, 1), 'coat', tube(0, NECK + .1, 0., BACK), .55).chart('belly', (0, .44, .6, .62), 'light', tube(0, NECK + .1, math.pi, BELLY), .55).chart('hackle', (.6, .62, 1, 1), None, tube(NECK - .04, 1, 0., BACK), .6).chart('throat', (.6, .44, 1, .62), None, tube(NECK - .04, 1, math.pi, BELLY), .6)
    A_.chart('wing', (0, 0, .3, .44), 'coat', wing('back'), .6).chart('wingunder', (.3, 0, .6, .44), 'light', wing('front'), .6).chart('thigh', (.6, .22, .8, .44), 'coat', limb(THIGH), .55).chart('shank', (.8, .22, 1, .44), 'light', limb(SHANK), .5); return A_

def cockatrice(n):
    B = Body('bird', .006, 70 + n); J = B.J; B.counter = 0.; S, l = spine(n); At = atlas(); b = BUILD[n]; legs = [[4, 5, 6], [7, 8, 9]]; wings = [(12, 13), (14, 15)]; C1, C2, C3 = PIC + '@coat', PIC + '@light', PIC; q = np.random.RandomState(n)
    P3 = np.stack([0 * l[:, 0], l[:, 0], l[:, 1]], 1); E = B.heap('Glaze@eyes'); K = B.heap('Horn'); T = B.heap('Horn@coat'); Rd = B.heap('Creatures_Flesh'); H1 = B.heap(C1).thin(); H2 = B.heap(C2).thin(); B.most = 7200; neck = {'chain': [0, 1, 2, 3], 'soft': 1.}
    B.tube(P3[:8], l[:8, 2], k=.03, skin={'chain': [0, 10, 11], 'soft': 1.}, steps=3).tube(P3[6:12], l[6:12, 2], k=.04, skin=0, flat=((1, 0, 0), .97), steps=3).tube(P3[10:], l[10:, 2], k=.03, skin=neck, flat=((1, 0, 0), .82), steps=3).egg((0, .283, .652), (.03, .042, .034), k=.02, skin=3)
    cache = {}
    def where(c):
        k = (len(c), float(c[0, 0]), float(c[-1, 2]))
        if k not in cache: cache[k] = S.param(c)
        return cache[k]
    edge = lambda th: NECK + .02 - .02 * np.cos(th) + .012 * np.sin(th * 11)  # the feathers of the neck end raggedly, lower behind
    def shape(c, m): s_, th = where(c); nk = smooth(s_, NECK, NECK + .06); d = (1 - nk) * .0045 * smooth(.45 - cells(c * 30, 3)[0], 0, .3) + nk * .005 * np.sin(th * 24 + 3 * noise(c * 8, 2)) * (1 - smooth(s_, .93, .97)) + .0015 * fbm(c * 20, 3, 1); return c + m * d[:, None]
    hackle = lambda c, m: (lambda s_, th: s_ - edge(th))(*where(c)); belly = lambda c, m: (lambda s_, th: np.minimum(np.abs(th) - deg(116) - .06 * noise(c * 12, 3), edge(th) - s_))(*where(c))
    o = B.carve(3700, C1, shape, None, split=[(C2, belly), (C3, hackle)], keep=1, scale=1., cavity=.3)
    def body_uv(name, c, face):
        s_, th = S.param(c); under = (th % math.tau - math.pi)
        if name.endswith('@coat'): return At.uv('back', s_ / (NECK + .1), th / BACK * .5 + .5)
        if name.endswith('@light'): return At.uv('belly', s_ / (NECK + .1), under / BELLY * .5 + .5)
        _, f = np.unique(face, return_inverse=True); low = (np.bincount(f, np.cos(th)) / np.bincount(f))[f] < math.cos(deg(118)); a = (s_ - NECK + .04) / (1 - NECK + .04)  # each face wholly behind or before
        return np.where(low[:, None], At.uv('throat', a, under / BELLY * .5 + .5), At.uv('hackle', a, th / BACK * .5 + .5))
    ref.lay_uv(o, body_uv, PIC)
    # head: beak, eyes, comb, wattles
    K.spike([(0, .285, .662), (0, .325, .658), (0, .348, .634)], .021, 7, 3, C=np.linspace(.75, 1., 9), wide=.8); K.spike([(0, .285, .645), (0, .318, .64), (0, .334, .634)], .014, 6, 3, C=.8, wide=.9, steps=2)
    for s in (-1, 1): E.eye(A(s * .04, .264, .673), .0125, unit(A(s, .3, .05)), 3, pupil=.5)
    cz = b['comb']; root = np.array([(0, y, z) for y, z in zip(np.linspace(.305, .185, 9), np.linspace(.688, .708, 9))]); peak = np.array([(.32, .70), (.30, .745), (.274, .775), (.255, .75), (.232, .798), (.212, .762), (.19, .789), (.165, .745), (.151, .752)])
    ref.fan(Rd, root, root + np.stack([0 * peak[:, 0], peak[:, 0] - root[:, 1], (peak[:, 1] - root[:, 2]) * cz], 1), .016, 3, lambda a, b_: np.stack([a * .14, b_ * .09 * cz], 1), 1., 3, rim=.35)
    for s in (-1, 1): w = b['wattle']; Rd.loft(bend([(s * .016, .287, .632), (s * .021, .284, .632 - .04 * w), (s * .02, .276, .632 - .085 * w)], 3), np.array([.007, .013, .019, .022, .021, .015, .005]), 7, 3, wide=.5, up=A(0, 1, 0))
    # wings: curtains of feathers below the arms
    for k, w in enumerate(wings):
        s = -1 if k == 0 else 1; lift = lambda P, y: np.stack([P[:, 0] * s, 0 * P[:, 0] + y, P[:, 1]], 1); swept = np.array(Matrix.Rotation(deg(36) * -s, 3, 'Z')); root, tip = [J[w[0]] + (lift(q_, y) - J[w[0]]) @ swept.T for q_, y in ((ARM, .115), (TIPS, .09))]; skin = {'chain': list(w), 'soft': 1.}; out = (1,) if s > 0 else (-1,); back = (-1,) if s > 0 else (1,)
        ref.fan(H1, root, tip, .034, skin, lambda a, b_: At.uv('wing', a, b_), 1., 5, rim=.12, sides=out); ref.fan(H2, root, tip, .034, skin, lambda a, b_: At.uv('wingunder', a, b_), 1., 5, rim=.12, sides=back)
        ref.pipe(H1, root[[0, 3, 6, 9]] + (0, 0, -.012), [.03, .028, .022, .012], 6, skin, lambda al, ar: At.uv('wing', al, .02 + .1 * ar), 1., 1., A(0, 0, 1))
    # legs: a feathered thigh, a scaled shank with a spur, three toes before and one behind
    for k, lg in enumerate(legs):
        s = -1 if k == 0 else 1; Hp, Kn, Ft = J[lg[0]], J[lg[1]], J[lg[2]]; u = unit(Kn - Hp); fat = b['fat']
        ref.pipe(H1, [Hp - u * .05 + A(-s * .02, 0, 0), Hp + u * .02, Hp + u * .08, Kn - u * .03, Kn + u * .01], np.array([.045, .062, .058, .036, .022]) * fat, 8, lg[0], lambda al, ar: At.uv('thigh', al, ar), 1., 1., A(0, 1, 0))
        ref.pipe(H2, [Kn - u * .01, Kn + unit(Ft - Kn) * .03, (Kn + Ft) / 2, Ft + A(0, 0, .012)], [.019, .0165, .015, .017], 7, lg[1], lambda al, ar: At.uv('shank', al, ar), 1., 1., A(0, 1, 0))
        sp = Kn + (Ft - Kn) * .62; K.spike([sp, sp + A(0, -.03, .004) * b['spur'], sp + A(0, -.055, .018) * b['spur']], .009, 5, lg[1], C=np.linspace(.8, .4, 9))
        for a, ln in ((-.5, .085), (0, .1), (.5, .085), (math.pi, .05)):
            d = A(math.sin(a) * s * -1 if abs(a) < 3 else 0, math.cos(a), 0); base = Ft + A(0, 0, -.004); ref.pipe(H2, [base - d * .012, base + d * ln * .5 + A(0, 0, .006), base + d * ln + A(0, 0, -.006)], [.013, .011, .008], 6, lg[2], lambda al, ar: At.uv('shank', .55 + .4 * al, ar), 1., 1., A(0, 0, 1))
            K.spike([base + d * ln + A(0, 0, -.004), base + d * (ln + .02) + A(0, 0, -.002), base + d * (ln + .035) + A(0, 0, -.014)], .0075, 5, lg[2], C=.4, steps=2)
    # thorns along the back of the tail: small, a few larger ones towards its end
    for i, a in enumerate(np.linspace(.03, .42, 22)):
        p, nn = S.surf(np.array([a]), np.array([0.])); p, nn = p[0], nn[0]; h = (.008 + .016 * (i in (3, 5, 7))) * b['thorn'] * (.5 + min(1, a * 6)); T.spike([p - nn * .006, p + nn * h * .6 + A(0, -h * .2, 0), p + nn * h + A(0, -h * .7, 0)], .4 * h + .003, 5, {'chain': [0, 10, 11], 'soft': 1.}, C=np.linspace(.9, .5, 5), steps=2, wide=.6)
    B.finish('Creatures/Cockatrice_%d' % n, reach=.3)

if __name__ == '__main__':
    if 'bake' in ARGS: reset(); atlas(ref.sheet_of('Cockatrice')).bake()
    for n in (1, 2, 3):
        if 'only' not in ARGS and (not [a for a in ARGS if a != 'bake'] or 'Cockatrice_%d' % n in ARGS): cockatrice(n)
