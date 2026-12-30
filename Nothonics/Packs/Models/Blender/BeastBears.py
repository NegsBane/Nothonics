"""Bears: bl.sh BeastBears.py [Bear_1 …]
Bear_1 a brown bear, Bear_2 a black bear, Bear_3 a white bear: three builds. The color is the game's.
Their shape was sculpted in 3D Builds after the sheet bear.png and is kept in Shapes/bear.npz; BeastShape.py puts it on the bones and lays the
sheet's own fur on it. The numbers below in millimeters are places of the sculpture, which looks along -y."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *

SKIN = 'Beasts_Bear'; SCALE, MOVE = .91, (0, .14, 0) # so the feet, the hips and the skull lie on the bones of the breed
# Places of the head on the sheet (grid places, see BeastRef), and the same on the sculpture. From the front the animal's right comes first
SHEET = dict(right=[(1.226, .777), (1.325, .705), (1.12, .905), (1.22, .674), (1.24, .625)], front=[(.232, .765), (.347, .765), (.29, .675), (.14, .87), (.44, .87), (.27, .677), (.31, .677), (.29, .607)])
EYE, NOSE_TIP, EAR, HOLE, CHIN = (-64, -704, 968), (0, -832, 866), (-152, -552, 1118), (-24, -826, 868), (0, -765, 792)
left = lambda p: (-p[0], p[1], p[2])
LIP = [(-683, 846), (-705, 836), (-740, 822), (-775, 815), (-830, 817)] # the line of the mouth, from its corner to the nose

def bear(name, warp=None, tris=10400, bake=False, out=None):
    """warp(points in meters): the build, see bend."""
    b = Beast('bear', 'stub', row={}); at = Place(SCALE, MOVE); m = lambda p: at(p)[0]; r = SCALE / 1000; lip_y, lip_z = at([(0, y, z) for y, z in LIP]).T[1:]; lip = lambda y: np.interp(y, lip_y, lip_z); corner = lip_y[0]
    def guide(b):
        b.ball('body', (0, .10, .80), (.27, .34, .34), .1); b.ball('body', (0, -.30, .76), (.28, .32, .31), .1); q = b.p('t0.0'); b.cone('t0.0', q, .07, b.p('t0.1'), .05, .05)
        n0, n1, h = b.p('n0.0'), b.p('n0.1'), b.p('head0'); b.cone('n0.0', n0, .21, n1, .19, .1); b.cone('n0.1', n1, .19, h, .15, .1); b.ball('head0', m((0, -600, 960)), .13, .05); b.cone('head0', m((0, -640, 930)), .10, m((0, -790, 870)), .05, .05); b.ball('head0', m(EAR), .06, .02, mir=True)
        for e, hip in (('Fr', (.235, .29, .74)), ('Br', (.21, -.33, .66))):
            k, f = b.p(e + '.knee'), b.p(e + '.foot'); b.cone(e + '.hip', hip, .12, k, .10, .05, mir=True); b.cone(e + '.knee', k, .10, f + (0, 0, .06), .085, .05, mir=True); b.cone(e + '.foot', f + (0, -.05, 0), .07, f + (0, .12, -.03), .05, .04, mir=True)
    feet = [((x * r * 1., .14 - y * r, .03), .16, .8) for x in (252, -252) for y in (-380,)] + [((x * r, .14 - y * r, .03), .15, .7) for x in (236, -236) for y in (450,)]
    def jaw(P): # what lies under the line of the mouth, and behind its corner less and less
        y, z = P[:, 1], P[:, 2]; low = np.where(y > corner, 1. * (z < lip(y)), smooth(lip(corner) + (corner - y) * .35 - z, -.012, .035)); return smooth(y, corner - .075, corner + .004) * low * (z > m((0, -700, 760))[2] - .06)
    hang(b, 'bear', at, tris, [(m((0, -690, 940)), .27, .95), (m(EAR), .11, .92), (m(left(EAR)), .11, .92), *feet], guide=guide, jaw=(b.p('jaw0'), jaw, 26))
    H, J = b.id['head0'], b.id['jaw0']; j = b.jaw; W = b.W.copy(); t = W[:, H] + W[:, [b.id['n0.1']]].sum(1) * j; W[:, J] = t * j; W[:, b.id['n0.1']] *= 1 - j; W[:, H] *= 1 - j; b.W = W / W.sum(1, keepdims=True)
    # what is no skin
    e = m(EYE); e[0] = abs(e[0]); b.eye('head0', e, 15.2 * r, (.50, 1, .10), .80, 1., rim=.5); add(b, 'bear', 'nose', at, 'SkinRough', 'head0', NOSE); add(b, 'bear', 'claws', at, 'Horn', lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot', lambda P: np.array((.23, .19, .155)) * (1.25 - .5 * smooth(np.abs(P[:, 2]), .0, .05))[:, None])
    # teeth and tongue lie inside the closed jaws and show when they open
    Y = lambda y: m((0, y, 0))[1]; tooth = lambda y, x, up, long, r: ((x, Y(y), lip(Y(y)) - up * .008), (x * .96, Y(y) + .001, lip(Y(y)) + up * long), r)
    fangs(b, 'head0', [tooth(-757, .017, -1, .022, .0058), tooth(-764, .006, -1, .008, .0034)] + [tooth(y, x, -1, .010, .0052) for y, x in ((-744, .024), (-728, .029), (-712, .033))], sides=4, bend=.12)
    fangs(b, 'jaw0', [tooth(-747, .016, 1, .019, .0054), tooth(-756, .006, 1, .008, .0032)] + [tooth(y, x, 1, .009, .0048) for y, x in ((-734, .022), (-719, .027), (-704, .031))], sides=4, bend=.12)
    tongue(b, 'jaw0', (0, Y(-690), lip(Y(-690)) - .004), (0, Y(-720), lip(Y(-720)) + .003), (0, Y(-750), lip(Y(-750)) + .001), .017, .006)
    marks = dict(right=list(zip(SHEET['right'], [m(EYE), m(NOSE_TIP), m(EAR), m((0, -688, 846)), m((0, -735, 783))])), front=list(zip(SHEET['front'], [m(EYE), m(left(EYE)), m(NOSE_TIP), m(EAR), m(left(EAR)), m(HOLE), m(left(HOLE)), m(CHIN)])))
    def after(C, P, N, h):
        dark = np.array((.030, .020, .017)); d = np.abs(P[:, 2] - lip(P[:, 1])); near = (P[:, 1] > corner - .006) * (h > .5); k = near * (1 - smooth(d, .0026, .0052)); C = C * (1 - k)[:, None] + dark * k[:, None]; # dark lips
        l = C.mean(1); grey = (P[:, 2] < .075) * (h < .1) * smooth(1 - (C[:, 0] - C[:, 2]) / np.maximum(C[:, 0], 1e-3), .52, .68); C = C * (1 - grey)[:, None] + np.array((.050, .028, .018)) * grey[:, None] # the sheet's claws: the model has its own
        k = (P[:, 2] < .045) * smooth(-N[:, 2], .55, .85); return C * (1 - k)[:, None] + np.array((.075, .060, .052)) * k[:, None] # the soles
    # the two inner sides of the mouth: a surface of their own, red, darker towards the throat
    A = b.V[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); inner = (np.abs(A[..., 2] - lip(A[..., 1])).max(1) < .0045) & (A[..., 1].min(1) > corner - .012) & (np.abs(fn[:, 2]) > .5); i, k = np.unique(b.F[inner], return_inverse=True)
    b.bit(b.V[i], k.reshape(-1, 3), 'Skin', color=np.array((.42, .12, .11)) * (.35 + .65 * smooth(b.V[i][:, 1], corner, corner + .06))[:, None], weights=b.W[i], ao=False); b.F, b.fmat = b.F[~inner], b.fmat[~inner]; b.find()
    f = Fur(b, 'bear', marks, SKIN); f.lay(bake=bake, after=after)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)

def about(P, c, r, to, k):
    """Everything around c, within r, k times as large (a number or one for each direction); it fades out until to."""
    c = np.array(c, float); d = np.linalg.norm(P - c, axis=1); w = (1 - smooth(d, r, to))[:, None]; return P + (P - c) * (np.array(k, float) - 1) * w
bell = lambda x, at, wide: np.exp(-((x - at) / wide) ** 2)
def both(P, f): return np.where(P[:, :1] >= 0, f(P), f(P * (-1, 1, 1)) * (-1, 1, 1)) # f: for the right half
HEAD, EARS, PAWS = (0, .70, .87), (.138, .642, 1.017), ((.23, .46, .04), (.215, -.29, .04))
def black(P):
    """Rounder: no hump, the rump higher than the shoulders, a slimmer body, large ears, small paws."""
    P = P.copy(); up = smooth(P[:, 2], .72, 1.10); P[:, 2] += up * (-.075 * bell(P[:, 1], .27, .17) + .035 * bell(P[:, 1], -.36, .22)); P[:, 0] *= 1 - .07 * smooth(P[:, 2], .35, .60) * (1 - smooth(P[:, 1], .40, .55))
    def f(Q):
        Q = about(Q, EARS, .06, .12, 1.22)
        for c in PAWS: Q = about(Q, c, .10, .19, (.90, .90, 1.))
        return Q
    return both(about(P, HEAD, .20, .34, (.95, 1.0, .96)), f)
def white(P):
    """A long neck, a small flat head with an arched nose and small ears, a long back without a hump, great paws."""
    P = P.copy(); up = smooth(P[:, 2], .72, 1.10); P[:, 2] += up * (-.060 * bell(P[:, 1], .27, .18) + .020 * bell(P[:, 1], -.36, .22)); far = smooth(P[:, 1], .42, .62) * smooth(P[:, 2], .55, .72); P[:, 1] += .055 * far; h = np.array(HEAD) + (0, .055, 0)
    def f(Q):
        Q = about(Q, np.array(EARS) + (0, .055, 0), .05, .11, .74)
        for c in PAWS: Q = about(Q, c, .11, .22, (1.13, 1.10, 1.))
        return Q
    P = both(P, f); P[:, 0] *= 1 - .10 * bell(P[:, 1], .52, .10) * smooth(P[:, 2], .55, .75); P = about(P, h, .20, .36, (.86, .98, .86)); P[:, 2] += .012 * bell(P[:, 1], .84, .05) * smooth(P[:, 2], .78, .84); return P

MAKE = {
    'Bear_1': dict(bake=True), # a brown bear, as on the sheet
    'Bear_2': dict(warp=black), # a black bear
    'Bear_3': dict(warp=white), # a white bear
}
def make(n): bear(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
