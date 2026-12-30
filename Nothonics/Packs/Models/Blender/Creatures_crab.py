"""The crab, from its sheet of views: bl.sh Creatures_crab.py [bake] [Crab_2 …]

1: as the sheet shows it: a broad smooth shell with a toothed front edge, two even claws. 2: a spiny one: a rounder, knobbed shell with thorns, thin legs, slim claws.
3: an old heavy one: a broad boxy shell with a ridge, thick legs, and its right claw far larger than its left. All have the same picture (Assets/Materials/Creatures_Crab).

The game moves three pairs of legs. The sheet's crab has four: the last pair, small and turned back, goes with the third.
The outer finger of each claw turns with the last joint of the arm, so that the claws open and snap when the game swings the arms.
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
# How the six views of the sheet lie on the model (see Creatures_ref.py): right, up, how long, the place in the middle
SHEET = {'top': ((1, 0, 0), (0, 1, 0), 1.11, (0, .05, .3)), 'bottom': ((-1, 0, 0), (0, 1, 0), 1.11, (0, .05, .3)), 'front': ((-1, 0, 0), (0, 0, 1), 1.11, (0, 0, .275)), 'back': ((1, 0, 0), (0, 0, 1), 1.11, (0, 0, .275)),
         'left': ((0, -1, 0), (0, 0, 1), .81, (0, .05, .275)), 'right': ((0, 1, 0), (0, 0, 1), .81, (0, .05, .275))}
LINES = .8  # the sheet's grey lines are thick and join its views
from Creatures_flesh import *
import Creatures_ref as ref
PIC = 'Creatures_Crab'; deg = math.radians
# The shell from its rear to its front: y, upper edge, lower edge, half width (from the top, front and left view)
SHELL = np.array([(-.185, .37, .30, .06), (-.175, .385, .295, .09), (-.135, .42, .28, .14), (-.08, .46, .265, .196), (-.024, .49, .26, .255), (.03, .51, .26, .30), (.086, .52, .26, .297), (.15, .515, .27, .27), (.197, .50, .29, .205), (.235, .485, .33, .14), (.252, .47, .37, .10), (.26, .46, .40, .06)])
# One leg of the sheet's top view, laid straight into the picture: where it leaves the shell, its knee, the end of the knuckle, of the long part, its tip; how far along the picture each is; half its width
LEG = np.array([(-.25, -.052, 0), (-.361, -.015, 0), (-.38, -.007, 0), (-.508, .05, 0), (-.552, .095, 0)]); ALONG = np.array([0, .30, .36, .74, 1.]); WIDE = np.array([.016, .015, .014, .011, .004])
CLAW = (np.array((-.324, .28, 0)), np.array((.866, .5, 0)), np.array((-.5, .866, 0)))  # the sheet's left claw seen from above: its wrist, the way it points, the way across to its outer finger. .31 m long, .14 m across
def loft(n):
    b = SHELL.copy()
    if n == 2: b[:, 3] *= .9 + .12 * np.linspace(1, -1, len(b)) ** 2 - .12 * smooth(b[:, 0], .0, .26); b[:, 1] += .03 * np.sin(np.linspace(0, math.pi, len(b)))  # rounder, narrow in front, higher
    if n == 3: b[:, 3] = np.minimum(b[:, 3] * 1.12, .32) ; b[:, 1] += .015
    return ref.Loft(b[:, 0], b[:, 1], b[:, 2], b[:, 3], n=1.75 if n != 3 else 2.3, low=np.linspace(.55, .8, len(b)))
def atlas(F=None):
    """The picture of all crabs: the shell from above, the body from below, one leg, a claw from above and from below."""
    A_ = ref.Atlas(PIC, 1024, 512); plane = lambda view: lambda a, b: (lambda c, k: (c, k > .9))(*F[view].sample(np.stack([-.37 + .74 * a, -.28 + .62 * b, 0 * a], 1), core=2))
    def leg(a, b):
        c = np.stack([np.interp(a, ALONG, LEG[:, k]) for k in range(3)], 1); d = np.stack([np.interp(np.clip(a + .02, 0, 1), ALONG, LEG[:, k]) - np.interp(np.clip(a - .02, 0, 1), ALONG, LEG[:, k]) for k in range(3)], 1); d /= np.linalg.norm(d, axis=1, keepdims=True); nrm_ = np.stack([-d[:, 1], d[:, 0], 0 * a], 1)
        th = (b - .5) * math.tau; off = np.linspace(-.03, .03, 41)
        def seen(view):  # the sheet's leg is a few pixels wide: find its middle and its width where each view has it
            al = np.stack([F[view].sample(c + nrm_ * o)[1] for o in off], 1) > .5; g = np.exp(-(off / .014) ** 2); mid = (al * g * off).sum(1) / np.maximum((al * g).sum(1), 1e-6); near = al & (np.abs(off[None] - mid[:, None]) < .02); half = near.sum(1) * (off[1] - off[0]) / 2
            return F[view].sample(c + nrm_ * (mid + np.sin(th) * half * .8)[:, None])
        (top, kt), (bot, kb) = seen('top'), seen('bottom'); w = smooth(np.cos(th), -.25, .25); return top * w[:, None] + bot * (1 - w)[:, None], np.where(w > .5, kt, kb) > .9
    def claw(view): o, e1, e2 = CLAW; return lambda a, b: (lambda c, k: (c, k > .9))(*F[view].sample(o + np.outer(a * .32 - .01, e1) + np.outer((b - .5) * .15, e2), core=2))
    A_.chart('shell', (0, .44, .5, 1), 'coat', plane('top'), .45).chart('under', (.5, .44, 1, 1), 'light', plane('bottom'), .5).chart('leg', (0, .24, .7, .44), 'coat', leg, .45).chart('claw', (0, 0, .35, .24), 'coat', claw('top'), .45).chart('clawunder', (.35, 0, .7, .24), 'light', claw('bottom'), .5); return A_

def crab(n):
    B = Body('crab', .0066, 110 + n); J = B.J; B.counter = 0.; L = loft(n); At = atlas(); legs = [[9 + 3 * i, 10 + 3 * i, 11 + 3 * i] for i in range(6)]; arms = [[27, 28, 29], [30, 31, 32]]; C1, C2 = PIC + '@coat', PIC + '@light'; q = np.random.RandomState(n)
    thick = {1: 1., 2: .72, 3: 1.3}[n]; E = B.heap('Glaze@eyes'); H1 = B.heap(C1); H2 = B.heap(C2); rimz = lambda y: float(L.at(np.array(y))[1])
    B.add(L.d, L.lo(), L.hi(), .012, 0)
    for s in (-1, 1):
        ys = np.linspace(.245, .04, 9 if n != 3 else 5)  # teeth along the front edge, from the eye to where the shell is widest
        for i, y in enumerate(ys): p, nn = L.surf(np.array(y), np.array(s * deg(90))); way = unit(nn * .8 + A(0, .7, 0)); r = (.018 if n != 3 else .03) * (1 + .3 * (i % 2)); B.tube([p - way * .012, p + way * (.035 if n != 2 else .06) * (1 + .3 * (i == len(ys) - 1))], [r, .003], k=.008, skin=0)
        for x in (.022, .062): B.tube([(s * x, .245, .458), (s * x * 1.05, .278, .456)], [.014, .003], k=.006, skin=0)
        B.egg((s * .034, .212, .35), (.03, .02, .052), k=.01, skin=0)  # the plates over the mouth
    if n == 2:  # thorns and knobs all over
        for i in range(26): y = -.14 + .36 * q.rand(); a = (q.rand() - .5) * 150; p, nn = L.surf(np.array(y), np.array(deg(a))); h = .03 + .05 * q.rand(); B.tube([p - nn * .01, p + nn * h + A(0, -.01, 0)], [.016, .003], k=.01, skin=0)
    if n == 3: B.tube([(-.26, .02, .5), (-.12, .05, .525), (0, .06, .53), (.12, .05, .525), (.26, .02, .5)], .022, k=.03, skin=0, steps=3)  # a ridge across the old one's shell
    def shape(c, m):
        up = smooth(m[:, 2], .0, .5); d = .002 * fbm(c * 20, 3, 2) + up * (.006 * np.cos(c[:, 0] * 21) * np.cos((c[:, 1] - .05) * 17) - .005 * np.exp(-((np.abs(c[:, 0]) - .075 - .15 * (c[:, 1] - .03) ** 2) / .012) ** 2) * smooth(c[:, 1], -.15, -.05) * (1 - smooth(c[:, 1], .1, .2)))
        if n == 2: d = d + up * .006 * smooth(.42 - cells(c * 22, 5)[0], 0, .3)
        return c + m * d[:, None]
    o = B.carve(3600, C1, shape, None, split=[(C2, lambda c, m: L.at(c[:, 1])[1] - .012 - c[:, 2])], keep=1, scale=1., cavity=.3)
    def shell_uv(name, c, face):  # from above as the top view has it; from below likewise, with the steep flanks folded inwards, onto the plates of the belly
        x, y = c[:, 0], c[:, 1]
        if name.endswith('@light'): w, zc, hu, hl, _ = L.at(y); r = np.hypot(x, y - .03); k = np.maximum(1 - np.clip(c[:, 2] - (zc - hl), 0, None) * .9 / np.maximum(r, .05), .2); x, y = x * k, .03 + (y - .03) * k
        return At.uv('under' if name.endswith('@light') else 'shell', (x + .37) / .74, (y + .28) / .62)
    ref.lay_uv(o, shell_uv, PIC)
    leguv = lambda a0, a1: (lambda al, ar: At.uv('leg', a0 + al * (a1 - a0), ar))
    def limb(H, K, F, skin, size=1.):
        """One walking leg along its bones: thigh, knuckle, the long part and the pointed end, each stiff."""
        u1 = unit(K - H); u2 = unit(F - K); l2 = np.linalg.norm(F - K); r = thick * size; up = A(0, 0, 1); fore = unit(np.cross(up, u1))
        ref.pipe(H1, [H - u1 * .05 + (0, 0, .02), H + u1 * .03], [.03 * r, .034 * r], 7, 0, leguv(0, .08), .8, 1., up)
        ref.pipe(H1, [H + u1 * t for t in np.linspace(.0, np.linalg.norm(K - H) + .01, 5)], np.array([.022, .03, .032, .029, .025]) * r, 7, skin[0], leguv(0, .30), 1., 1.25, up)
        ref.pipe(H1, [K - u1 * .02 + up * .004, K + (u1 + u2) * .012 + up * .008, K + u2 * .055], np.array([.025, .029, .024]) * r, 7, skin[1], leguv(.30, .36), 1., 1.15, up)
        ref.pipe(H1, [K + u2 * t for t in np.linspace(.04, .62 * l2, 4)], np.array([.021, .025, .023, .018]) * r, 7, skin[1], leguv(.36, .74), 1., 1.2, fore)
        tip = [K + u2 * .6 * l2, K + u2 * .75 * l2 + fore * 0 - unit(np.cross(u2, fore)) * .012, K + u2 * .9 * l2 - unit(np.cross(u2, fore)) * .01, F]; ref.pipe(H1, bend(tip, 2), np.array([.018, .016, .011, .006, .003]) * r, 6, skin[1], leguv(.74, 1.), np.linspace(1., .6, 7), 1.1, fore)
    for i, l in enumerate(legs):
        limb(J[l[0]], J[l[1]], J[l[2]], l)
        if i >= 4:  # the fourth pair: as the third, turned back and smaller
            s = -1 if i == 4 else 1; R = np.array(Matrix.Rotation(deg(28) * -s, 3, 'Z')); o_ = J[l[0]] + A(-s * .02, -.055, 0); limb(o_, o_ + R @ (J[l[1]] - J[l[0]]) * .85, o_ + R @ (J[l[2]] - J[l[0]]) * .82 * A(1, 1, 0) + A(0, 0, J[l[2]][2] - J[l[0]][2]), l, .85)
    for k, arm in enumerate(arms):
        s = -1 if k == 0 else 1; S, Eb, Wr = J[arm[0]], J[arm[1]], J[arm[2]]; u = unit(Wr - Eb); up = A(0, 0, 1); out = unit(np.cross(u, up)) * s; big = {1: 1., 2: .72, 3: 1.45 if s > 0 else .8}[n]  # out: towards the outer finger
        ref.pipe(H1, [S - unit(Eb - S) * .06, S, (S + Eb) / 2 + up * .01, Eb + unit(Eb - S) * .01], np.array([.03, .036, .042, .036]) * thick ** .5, 8, arm[0], leguv(0, .30), 1., 1.2, up)
        def part(P, R, wide, skin, a0, a1, b0, bw):  # a piece of the claw, with the sheet's claw from above on its upper half and from below on its lower
            for side, H, chart in ((1, H1, 'claw'), (-1, H2, 'clawunder')): ref.shell(H, P, np.asarray(R) * big, skin, lambda al, ac: At.uv(chart, a0 + al * (a1 - a0), b0 + ac * bw * s * -1), side, 1., wide, up, 6)
        part([Eb - u * .03, Eb + u * .02, Eb + u * .09, Wr - u * .03, Wr + u * .04 * big, Wr + u * .075 * big, Wr + u * .09 * big], [.02, .042, .056, .058, .05, .03, .005], 1.45, arm[1], .0, .53, .5, -.38)
        fin = unit(u * .8 - out * .45); tipw = Wr + fin * .2 * big  # the fingers turn inwards; the inner one is one piece with the palm
        part(bend([Wr + u * .03 * big - out * .028 * big, Wr + fin * .1 * big - out * .035 * big, tipw - out * .012 * big], 3), [.032, .03, .024, .017, .012, .008, .004], 1.15, arm[1], .5, 1., .29, -.2)
        part(bend([Wr + out * .03 * big, Wr + fin * .09 * big + out * .06 * big, Wr + fin * .17 * big + out * .045 * big, tipw + out * .012 * big], 3), [.03, .03, .026, .021, .016, .011, .007, .004], 1.1, arm[2], .47, 1., .71, -.2)
    for s in (-1, 1):
        a, b = A(s * .094, .236, .455), A(s * .108, .262, .5); ref.pipe(H1, [a - (0, .01, .02), a, b], [.015, .014, .013], 6, 0, leguv(.4, .5), .85, 1., A(0, 1, 0)); E.eye(b + unit(b - a) * .012, .023, unit(A(s * .5, .6, .6)), 0, pupil=.6)
        ref.pipe(H1, bend([(s * .03, .25, .452), (s * .045, .29, .5), (s * .08, .31, .56)], 3), [.005, .002], 4, 0, leguv(.8, 1.), .6, 1., A(0, 1, 0))
    B.finish('Creatures/Crab_%d' % n, reach=.3)

if __name__ == '__main__':
    if 'bake' in ARGS: reset(); atlas(ref.sheet_of('Crab')).bake(most=.95)
    for n in (1, 2, 3):
        if 'only' not in ARGS and (not [a for a in ARGS if a != 'bake'] or 'Crab_%d' % n in ARGS): crab(n)
