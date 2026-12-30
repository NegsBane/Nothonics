"""The stingray, after its sheet: bl.sh Creatures_ray.py [Ray_1 …] | compare out.png
Its shape was sculpted in 3D Builds (Shapes/ray.cjs) and is kept in Shapes/ray.npz; CreatureShape.py puts it on the bones and lays the sheet's own colors on
it (Assets/Materials/Creatures_Ray, made by version 1): grey-brown with blue spots above, pale below, with its mouth, nostrils and gills.
1: as on the sheet. 2: an old one, broad and thick, with a short tail and a long sting. 3: a young one, slender, with a long tail. Numbers in millimeters are places of the sculpture."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from CreatureShape import *
PIC, SCALE, MOVE = 'Creatures_Ray', 1.7, (0, 0, .364)
m = lambda x, y, z: (-x * SCALE / 1000, -y * SCALE / 1000, z * SCALE / 1000 + MOVE[2])
JOINTS = {1: m(0, -190, 80), 2: m(0, -300, 82), 3: m(0, -350, 24), 4: m(0, 60, 76), 5: m(0, 175, 78), 6: m(0, 290, 79), 7: m(0, 400, 79), 8: m(108, -200, 66), 9: m(255, -225, 70), 10: m(-108, -200, 66), 11: m(-255, -225, 70)}
RIM = [(0, -492, 70), (52, -408, 112), (70, -468, 65), (117, -437, 60), (174, -396, 60), (222, -368, 63), (270, -340, 70), (314, -315, 78), (355, -282, 85), (390, -230, 89), (380, -178, 88), (342, -143, 83), (314, -114, 78), (278, -70, 71), (244, -28, 65), (205, 21, 61), (170, 55, 60), (125, 77, 60), (110, 125, 20)] # places along the edge of the disc
def moves(B):
    def f(p):
        W = B.weights(p, {'chain': [2, 1, 0, 4, 5, 6, 7], 'soft': 1.}); x = np.abs(p[:, 0]) * 1000 / SCALE; sy = -p[:, 1] * 1000 / SCALE; k = smooth(x, 72, 165) * (1 - smooth(sy, 60, 130)); o = smooth(x, 185, 320); W *= (1 - k)[:, None]
        for side, a in ((p[:, 0] < 0, 8), (p[:, 0] >= 0, 10)): W[:, a] += k * (1 - o) * side; W[:, a + 1] += k * o * side
        return W
    return f
def sees(part, view, P):
    """From above and below the sheet shows all of the disc in its place. The side views are only for the eyes, the swellings of the head and the tail; the front one lifts the disc."""
    if view in ('top', 'bottom') and part != 'eyes': return np.ones(len(P))
    if view != 'right': return np.zeros(len(P))
    if part == 'eyes': return np.ones(len(P))
    x = np.abs(P[:, 0]) * 1000 / SCALE; sy = -P[:, 1] * 1000 / SCALE; z = (P[:, 2] - MOVE[2]) * 1000 / SCALE; return np.maximum((1 - smooth(np.hypot((sy + 338) * .8, z - 136), 24, 58)) * smooth(x, 25, 50), smooth(sy, 160, 200))
class Flat(Shape):
    """Every place takes its color from the view from above or below, whichever way its skin looks, and near the eyes and on the tail from the side: so nowhere is a
    place without a color, and none jumps where two faces meet. Eyes, spiracles, the drawn outline and the ink between the fins are taken out of the views from above and below first: the model has its own."""
    lit = .15
    def clean(s, view):
        if view not in s.done:
            f = s.views[view]; Y, X = np.mgrid[0:f.v.h, 0:f.v.w] + .5; q = f.place(X.ravel(), Y.ravel()); x, y = np.abs(q[:, 0]), q[:, 1]; hole = np.zeros(len(q), bool)
            if view == 'top': hole |= ((x - 66) / 40) ** 2 + ((y + 346) / 54) ** 2 < 1
            for a, b in zip(GAP[:-1], GAP[1:]): a, b = np.array(a, float), np.array(b, float); d = b - a; t = np.clip(((x - a[0]) * d[0] + (y - a[1]) * d[1]) / (d @ d), 0, 1); hole |= np.hypot(x - a[0] - t * d[0], y - a[1] - t * d[1]) < 9
            hole = hole.reshape(f.v.h, f.v.w); thin = (y > 170).reshape(f.v.h, f.v.w); m = np.where(thin, ref.grow(f.v.solid, -2), ref.grow(f.v.solid, -3)) & ~hole; c = R.fill_out(ref.linear(f.v.rgb).astype(np.float32), m, 90, 0); soft_ = ref.blur(c, 5); k = ref.blur((~m).astype(float), 1)[..., None]; s.done[view] = c * (1 - k) + soft_ * k
        return s.done[view]
    def flat(s, P, view): Q = s.back(P); Q[:, 1] = np.minimum(Q[:, 1], 470); return s.views[view].sample(Q, s.clean(view))[0] * s.gain.get(view, (1., 1))[0]
    def color(s, part, P, N, hide=True):
        if part == 'eyes': return super().color(part, P, N, hide)
        up = smooth(N[:, 2], -.5, -.1)[:, None]; C = s.flat(P, 'top') * up + s.flat(P, 'bottom') * (1 - up); Q = s.back(P); near = np.exp(-(((Q[:, 1] + 317) / 24) ** 2 + ((Q[:, 2] - 126) / 24) ** 2)); Q[:, 2] -= 13 * near; Q[:, 1] += 4 * near; c, a = s.views['right'].sample(Q, core=2); # the spiracle lies a little lower on the sheet
        if 'edge' not in s.done: s.done['edge'] = ref.blur(ref.grow(s.views['right'].v.solid, -3).astype(float), 3)
        a = s.views['right'].sample(Q, s.done['edge'])[0][:, 0]; c = c * (1 - .75 * (part == 'pits') * (hole(np.abs(Q[:, 0]), Q[:, 1], Q[:, 2] + 13 * near) < .8))[:, None]; w = (sees(part, 'right', P) * smooth(N[:, 0], .1, .7) * smooth(a, .3, .8))[:, None]; return C * (1 - w) + ref.linear(c) * w, np.ones(len(P))
hole = lambda x, y, z: ((x - 90) / 22) ** 2 + ((y + 317) / 20) ** 2 + ((z - 126) / 22) ** 2 # the spiracle
GAP = [(74, 12), (77, 30), (81, 48), (95, 66), (112, 78)] # the dark line between the disc and the fin behind it
def ray(n, warp=None, tone=1., bake=False, sting=None):
    B = Body('ray', .01, 170 + n, own=JOINTS); S = Flat(B, 'ray', SCALE, MOVE); S.power = 2.; S.done = {}; S.allow = sees; S.near = .004; w = moves(B)
    keep = [(m(s * 74, -335, 130), .115, .95) for s in (1, -1)] + [(m(0, -375, 10), .11, .5)] + [(m(s * x, y, z), .085, .72) for s in (1, -1) for x, y, z in RIM]
    S.part('skin', 4560, tint=None, skin=w, keep=keep)
    # parts that lie over each other in one look have places of their own in the picture
    at_ = lambda c: (np.abs(c[:, 0]) * 1000 / SCALE, -c[:, 1] * 1000 / SCALE, (c[:, 2] - MOVE[2]) * 1000 / SCALE)
    S.split('skin', 'pits', lambda c, n_: (lambda x, y, z: (((x - 74) / 15) ** 2 + ((y + 355) / 18) ** 2 + ((z - 141) / 16) ** 2 < 1) | (hole(x, y, z) < 1))(*at_(c))); S.split('skin', 'head', lambda c, n_: (lambda x, y, z: (y < -215) & (y > -440) & (x < 138) & (z > 64))(*at_(c))); S.split('skin', 'tail', lambda c, n_: at_(c)[1] > 152); S.split('skin', 'fins', lambda c, n_: (lambda x, y, z: (y > 48) & (x > 30) & (x < 116) & (z < 58 - (x - 30) * .25) & ((y > 82) | (z < 38)))(*at_(c))); S.split('skin', 'disc', lambda c, n_: at_(c)[0] > 104)
    S.part('eyes', 260, tint=None, skin=2, rough=.12); q = S.part('sting', 160, tint=None, skin=w); q['own'] = 'Bone'; q['uv'] = q['V'][q['F']][..., 1:] * 6; q['color'] = (.50, .42, .36)
    S.dense = {'eyes': 4., 'head': 1.8, 'pits': 2.5, 'fins': 1.4}; even = S.even; S.even = lambda: (even(), S.gain.update({k: (g[0] ** .3, g[1]) for k, g in S.gain.items()}))
    S.bake(PIC, size=(1024, 1024), crisp=.2) if bake else S.reuse(PIC)
    if sting: S.bend(sting, ['sting'])
    if warp: S.bend(warp)
    for x in ('skin', 'pits', 'head', 'tail', 'fins', 'disc', 'eyes'): S.P[x]['color'] = lambda P, N: np.array(tone) * (1 + .35 * smooth(-N[:, 2], .1, .8))[:, None] # the back as dark as the sheet's, the belly as pale
    S.put(); B.finish('Creatures/Ray_%d' % n, ground=False, reach=.12, floor=.6)
def tail(P, k): P = P.copy(); y = P[:, 1]; t0 = -.17 * SCALE; P[:, 1] = np.where(y < t0, t0 + (y - t0) * k, y); return P
def old(P):
    P = tail(P, .80); mid = .47; P[:, 0] *= 1.10; P[:, 2] = mid + (P[:, 2] - mid) * (1 + .16 * smooth(P[:, 1], -.25, .1)); x = np.abs(P[:, 0]); P[:, 1] -= .10 * smooth(x, .25, .75) ** 1.5; return P
def young(P):
    P = tail(P, 1.16); x = np.abs(P[:, 0]); P[:, 0] *= .90; P[:, 1] = P[:, 1] * (1 + .05 * smooth(P[:, 1], 0, .4)); P[:, 2] += .05 * smooth(x, .3, .7); return P
def long(P): c = np.array(m(0, 275, 92)); return c + (P - c) * (1.25, 1.35, 1.35)
MAKE = {1: dict(bake=True, tone=(.72, .71, .69)), 2: dict(warp=old, tone=(.58, .56, .54), sting=long), 3: dict(warp=young, tone=(.84, .84, .83))}
if __name__ == '__main__':
    if 'compare' in ARGS: compare('ray', ['Creatures/Ray_1'], ARGS[-1], SCALE, MOVE, views=('left', 'front', 'back', 'top', 'bottom'))
    else:
        for n in MAKE:
            if not ARGS or 'Ray_%d' % n in ARGS: ray(n, **MAKE[n])
