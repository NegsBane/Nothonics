"""Crocodiles: bl.sh BeastCroc.py [Croc_1 …]
Croc_1 as on the sheet; Croc_2 slender with a long narrow snout, four rows of small scutes and dark bands across back and tail; Croc_3 heavy with a broad snout and great scutes and dark blotches. Sculpted after croc.webp (Shapes/croc.npz); see AnimalsScaled.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

SKIN = 'Beasts_Croc'; H = 700; at = Place(1., (0, -.035, 0)); mm = lambda x, u, v: (x, (2.75 - u) * H, v * H); m = lambda x, u, v: at(mm(x, u, v))[0] # places as on the sheet: u along, v up; x to its left, in mm
ROW = dict(leg=.264, body=.284, chest=.1, length=.83, neck=.26, rise=0., skull=.05, muzzle=.555, limb=.11, tail=1.7765, sprawl=.16, drop=-.372, sinks=-.159, dock=-.129, hoofs=0)
LINE = [(3.80, .705), (3.86, .742), (3.93, .752), (4.0, .712), (4.06, .672), (4.12, .656), (4.20, .656), (4.25, .672), (4.31, .640), (4.36, .624), (4.42, .636), (4.47, .660), (4.53, .640), (4.60, .634), (4.70, .636)]
SHEET = dict(right=[(4.07, .85), (4.625, .69), (3.80, .705), (4.25, .53)], front=[(.64, .785), (.925, .785), (.757, .65), (.818, .65), (.785, .53), (.785, .46), (.50, .69), (1.07, .69)])
EDGE = [(-.2, .05), (.5, .065), (1., .115), (1.5, .215), (2., .335), (2.5, .345), (3., .375), (3.3, .42), (3.5, .50), (3.7, .60), (3.8, .705)] + LINE[1:] # where the pale belly, throat and jaw end
def belly(P):
    """How far below that border, and not on the legs."""
    y = P[:, 1]; u = 2.75 + (y + .035) * 1000 / H; return np.minimum(np.interp(u, *np.array(EDGE).T) * H / 1000 - P[:, 2], np.where(u > 3.62, 1., .25 + .09 * bell(u, 2.78, .28)) - np.abs(P[:, 0]))

def croc(name, warp=None, bake=False, out=None, tris=10400, rows_=6, high=1., shade=None):
    b = Beast('croc', 'lizard', True, row=ROW); M = Mouth([m(0, u, v)[1:] for u, v in LINE])
    def guide(b):
        for u, rx, rz in ((3.1, .20, .22), (2.6, .28, .26), (2.2, .20, .22)): b.ball('body', m(0, u, .60), (rx, .28, rz), .1)
        T = [b.p(f't0.{i}') for i in range(5)]; R_ = (.20, .15, .085, .045, .02)
        for i in range(4): b.cone(f't0.{i}', T[i], R_[i], T[i + 1], R_[i + 1], .05)
        b.cone('t0.4', T[4], .02, T[4] + (0, -.03, 0), .015, .02); n0, n1, h = b.p('n0.0'), b.p('n0.1'), b.p('head0'); b.cone('n0.0', n0, .20, n1, .19, .08); b.cone('n0.1', n1, .19, h, .17, .08); b.ball('head0', m(0, 3.98, .72), (.17, .16, .15), .05); b.cone('head0', m(0, 4.1, .70), .11, m(0, 4.6, .68), .05, .05)
        for q, A in (('F', ((200, 3.30, .54), (345, 3.215, .33), (374, 3.425, .11), (378, 3.6, .04))), ('B', ((210, 2.18, .56), (345, 2.33, .43), (382, 2.13, .13), (400, 2.45, .04)))):
            for s, c in ((-1, 'r'), (1, 'l')): h, k, f, t = [m(s * x, u, v) for x, u, v in A]; b.cone(q + c + '.hip', h, .11 if q == 'B' else .09, k, .08, .04); b.cone(q + c + '.knee', k, .075, f, .05, .04); b.cone(q + c + '.foot', f + (0, 0, -.02), .055, t, .05, .04)
    keep = [(m(0, 4.2, .72), .46, .95)] + [(m(s * x, u, .06), .17, .75) for s in (-1, 1) for x, u in ((380, 3.5), (400, 2.36))]
    hang(b, 'croc', at, tris, keep, guide=guide, jaw=(b.p('jaw0'), M.share(m(0, 0, .30)[2]), 24)); M.weights(b, 'n0.1'); M.close(b)
    e = m(-90, 4.07, .852); b.eye('head0', e + (.002, 0, 0), .0200, (.93, .36, .10), .62, .42, rim=.45); add(b, 'croc', 'claws', at, 'Horn', lambda c: ('F' if c[1] > 0 else 'B') + ('r' if c[0] > 0 else 'l') + '.foot', (.20, .17, .13))
    Y = lambda u: m(0, u, 0)[1]
    M.teeth(b, True, [(Y(u), l) for u, l in ((4.585, .017), (4.55, .024), (4.515, .020), (4.435, .017), (4.405, .024), (4.37, .030), (4.335, .024), (4.30, .017), (4.215, .016), (4.175, .015), (4.135, .014), (4.095, .012))]); M.teeth(b, False, [(Y(u), l) for u, l in ((4.60, .018), (4.565, .013), (4.475, .030), (4.455, .016), (4.265, .022), (4.245, .024), (4.225, .015), (4.155, .013), (4.115, .012))])
    M.inside(b); tongue(b, 'jaw0', (0, Y(3.95), M.lip(Y(3.95)) - .03), (0, Y(4.12), M.lip(Y(4.12)) - .010), (0, Y(4.34), M.lip(Y(4.34)) - .010), .055, .012, color=(.50, .27, .22))
    split(b, belly); T = TwoTone(belly, .05)
    marks = dict(right=list(zip(SHEET['right'], [e, m(0, 4.625, .69), m(0, 3.80, .705), m(0, 4.25, .53)])), front=list(zip(SHEET['front'], [e, e * (-1, 1, 1), m(-20, 4.54, .78), m(20, 4.54, .78), m(0, 4.6, .635), m(0, 4.58, .565), m(-185, 3.8, .705), m(185, 3.8, .705)])))
    f = Scales(b, 'croc', marks, SKIN, wide=1.); under = R.Fit('croc', 'bottom', b.V, b.F); crisp(f); crisp(under)
    def after(C, P, N, h):
        k = (smooth(P[:, 1], Y(4.44), Y(4.52)) * (P[:, 2] < M.lip(P[:, 1])) * (h > .5) * smooth(N[:, 1], .1, .4))[:, None]; C = C * (1 - k) + f.fits['right'].look(np.stack([P[:, 0], np.full(len(P), Y(4.42)) - np.abs(P[:, 0]), P[:, 2] - .012], 1), None, h) * k # the sheet's teeth from the front: the model has its own
        k = smooth(-N[:, 2], .45, .8)[:, None]; D = under.look(P); ok = under.inside(P)[:, None]; C = C * (1 - k * ok) + D * .85 * k * ok; d = np.abs(P[:, 2] - M.lip(P[:, 1])); near = (P[:, 1] > M.corner - .006) * (h > .5) * (1 - smooth(d, .002, .006)); return C * (1 - .8 * near[:, None])
    T.then = after; f.lay(bake=bake, after=T.after, face=.3); T.mark(b, SKIN)
    # plates: six rows along the back, four and then two along the tail, one at its end; four great ones on the neck
    rows = []; across, tail_ = (((31, 15), (93, 17), (155, 15)), ((28, 14), (84, 18))) if rows_ == 6 else (((44, 15), (124, 14)), ((40, 16),)) # four rows on the slender one
    for x, w in (41, 74), (108, 52): rows += [(s * x, Y(3.60), w, 76, 17, 0) for s in (-1, 1)]
    rows += [(s * 39, Y(3.47), 72, 78, 18, 0) for s in (-1, 1)]
    for i, u in enumerate(np.arange(3.24, 1.86, -.103)):
        k = min(1, .72 + .1 * i); rows += [(s * x * k, Y(u), 58 * k, 64, h, 0) for s in (-1, 1) for x, h in across]
    for i, u in enumerate(np.arange(1.80, 1.22, -.096)): k = 1 - .055 * i; rows += [(s * x * k, Y(u), 50 * k, 62, h, .06) for s in (-1, 1) for x, h in ((x, h + 2 * i * (x > 60)) for x, h in tail_)]
    for i, u in enumerate(np.arange(1.22, .72, -.088)): rows += [(s * (46 - 5 * i), Y(u), 32 - 2 * i, 60, 31 + 1.5 * i, .22) for s in (-1, 1)]
    for i, u in enumerate(np.arange(.70, .06, -.078)): rows += [(0, Y(u), 24 - 2 * i, 52, 38 - 3 * i, .3)]
    plates(b, f, [(x / 1000, y, w / 1000, l / 1000, h * high / 1000, q) for x, y, w, l, h, q in rows], SKIN + '@coat')
    if shade: b.color = b.color * shade(b.V)[:, None]; b.bits[-1]['C'] = np.asarray(b.bits[-1]['C']) * shade(b.bits[-1]['V'])[:, None]
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)

EYES_Y = .9 # the snout begins behind here
def slender(P):
    """A long narrow snout, a slim body."""
    P = P.copy(); y = P[:, 1]; far = np.maximum(y - EYES_Y, 0); s = smooth(y, EYES_Y, EYES_Y + .16); leg = smooth(np.abs(P[:, 0]), .20, .42); P[:, 0] *= (1 - .40 * s) * (1 - .20 * bell(y, .05, .60) * (1 - leg)) * (1 - .18 * (1 - smooth(y, -.9, -.5))); P[:, 1] = y + .50 * far; lift = smooth(P[:, 2], .12, .3) * bell(y, 0, .5); P[:, 2] -= .055 * lift * smooth(P[:, 2], .40, .66); return P
def broad(P):
    """Heavy, with a broad round snout and a thick neck."""
    P = P.copy(); y = P[:, 1]; s = smooth(y, EYES_Y, EYES_Y + .20); far = np.maximum(y - EYES_Y, 0); leg = smooth(np.abs(P[:, 0]), .20, .48); P[:, 0] *= (1 + .42 * s) * (1 + .13 * bell(y, .15, .7) * (1 - leg) * smooth(P[:, 2], .1, .2)); P[:, 1] = y - .16 * far; P[:, 2] += .045 * smooth(P[:, 2], .42, .66) * bell(y, .35, .45); return P
def banded(P): # dark bands, on the back and round the tail
    band = np.sin(P[:, 1] * 21 + 1.6 * noise(P, (.16, .5, .2))); up = smooth(P[:, 2], .30, .48) + (1 - smooth(P[:, 1], -.75, -.5)) * smooth(P[:, 2], .10, .2); return 1 - .52 * smooth(band, .05, .75) * np.clip(up, 0, 1) * (1 - smooth(P[:, 1], .62, .85))
def dusty(P): return 1 - .30 * smooth(noise(P, (.09, .12, .09), 5), .1, .5) * smooth(P[:, 2], .15, .4) # dark blotches
MAKE = {'Croc_1': dict(bake=True), 'Croc_2': dict(warp=slender, rows_=4, high=.75, shade=banded), 'Croc_3': dict(warp=broad, high=1.45, shade=dusty)}
def make(n): croc(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
