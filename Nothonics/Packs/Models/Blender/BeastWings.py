"""Wings of skin and of feathers on the bones w?.in and w?.out. They lie spread out flat, as the game expects."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *

def wing_weights(b, V, c, held=True):
    """The inner bone up to the wrist, then the outer one. held: at its root the body holds it."""
    w = np.zeros((len(V), len(b.at))); a, o = b.p(f'w{c}.in'), b.p(f'w{c}.out'); t = smooth(np.abs(V[:, 0]), abs(o[0]) - .05 * b.span, abs(o[0]) + .05 * b.span); r = smooth(-np.abs(V[:, 0]), -abs(a[0]) - .02, -abs(a[0]) + .06) * .75 * held
    w[:, b.id[f'w{c}.out']] = t; w[:, b.id[f'w{c}.in']] = (1 - t) * (1 - r); w[:, 0] += (1 - t) * r; return w
def lay(b, V, F, mat, uv, color, normal=None, node='Wings', ao=False, at=None):
    """The right wing, and its mirror image. at: other places that say which bone a point goes with (all points of a feather with its root, so that nothing crumples at the wrist)."""
    V = np.array(V, float); F = np.array(F)
    for c, m in (('r', 1), ('l', -1)):
        v = V * (m, 1, 1); f = F if m > 0 else F[:, ::-1]; n = None if normal is None else np.array(normal) * (m, 1, 1); b.bit(v, f, mat, None, color, uv, n, node, wing_weights(b, v if at is None else np.array(at) * (m, 1, 1), c, at is None), ao=ao)
def limb(b, pts, radii, mat, node='Wings', sides=8, color=(1, 1, 1), steps=4):
    P = np.array([tuple(q) for q in curve(pts, steps)]); r = np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, len(radii)), radii); T = unit(np.gradient(P, axis=0)); V = []; N = []; UV = []; run = 0; k = sides + 1; u = unit(np.cross(T[0], (0, 0, 1.)))
    for i in range(len(P)):
        u = unit(u - T[i] * (u @ T[i])); w = np.cross(T[i], u); run += np.linalg.norm(P[i] - P[i - 1]) if i else 0
        for j in range(k): a = j / sides * math.tau; q = u * math.cos(a) + w * math.sin(a); V.append(P[i] + q * r[i]); N.append(q); UV.append((a * max(radii), run))
    F = [q for i in range(len(P) - 1) for j in range(sides) for a in [i * k + j] for q in ((a, a + 1, a + k + 1), (a, a + k + 1, a + k))]; n = len(V); lay(b, V, F, mat, UV, color, N, node, True)
def skin_wing(b, long=1.22, deep=1.30, fingers=4, rise=.40, scallop=.22, torn=0., seed=1, thick=1., skin=.55, bone=(1, 1, 1), bonemat='Scales@coat', mat='Beasts_Wing@wings', hook=1., up=.10, node='Wings', droop=.05):
    """A dragon's. fingers: how many spread from the wrist; torn: 0 to 1."""
    q = np.random.RandomState(seed); s = b.span * long; o = b.p('wr.in'); w = b.p('wr.out'); d = b.length * .62 * deep; d0 = b.length * .62 * min(deep, 1.); X = lambda x, y, z=0.: o + (x * s, y * d, z * s + rise * s * max(0, x - .36))
    root = o + (-.02, .0, -.02); el = X(.20, -.20, up * .5); wr = w + (0, .06 * d, .0); ends = [X(1.02, -.35, .02), X(.93, -.95, -.02), X(.72, -1.22, -.04), X(.50, -1.24, -.05)][:fingers] if fingers > 3 else [X(1.02, -.38, .02), X(.84, -1.08, -.03), X(.55, -1.22, -.05)]
    F_ = []
    for i, e in enumerate(ends): mid = (wr + e) / 2 + np.array((.05 * s * (1 - i / len(ends)), .13 * d * (1 - .5 * i), .06 * s)); F_.append(np.array([tuple(p) for p in curve([wr, wr * .55 + mid * .45 + (0, 0, .01 * s), mid, mid * .4 + e * .6 + (0, 0, .008 * s), e], 3)]))
    side = np.array([tuple(p) for p in curve([o + (-.03, .0, .02), o + (-.035, -.35 * d0, -.0), o + (-.03, -.8 * d0, -.05 * s), o + (.02, -1.22 * d0, -.08 * s)], 4)]) # along the body
    arm = np.array([tuple(p) for p in curve([root, el, wr], 6)]); limb(b, [root + (-.05, .03, -.03), root, (root + el) / 2 + (0, -.01, .012), el, (el + wr) / 2 + (0, .012, .004), wr, wr + unit(wr - el) * .045 * thick], [.056 * thick, .058 * thick, .044 * thick, .036 * thick, .036 * thick, .038 * thick, .006], bonemat, color=bone)
    for i, f in enumerate(F_): limb(b, f[::2], [.030 * thick, .024 * thick, .019 * thick, .013 * thick, .004], bonemat, sides=5, steps=2, color=np.array(bone) * .92); b.horn('wr.out', [e, e + unit(e - f[-3]) * .05 * thick], [.010 * thick, .002], 'Horn', 5, 1, (.2, .16, .13), node='Wings')
    cl = lambda a, t, r: b.horn('wr.out', [a, (a + t) / 2 + (0, .01, .02), t], [r, r * .7, .002], 'Horn', 6, 3, (.16, .13, .11), node='Wings')
    if hook: cl(wr + (0, .01, .01), wr + (.03, .11 * hook, .03), .016 * thick); cl(wr + (.02, .0, .01), wr + (.085 * hook, .075 * hook, .01), .012 * thick)
    # skin between the fingers, and from the last one to the body
    def patch(A, B, sc, sag, ns, nt=8, seed_=0):
        A = np.array([np.interp(np.linspace(0, 1, nt + 1), np.linspace(0, 1, len(A)), A[:, j]) for j in range(3)]).T; B = np.array([np.interp(np.linspace(0, 1, nt + 1), np.linspace(0, 1, len(B)), B[:, j]) for j in range(3)]).T; V = []; C = []; UV = []
        for j in range(ns + 1):
            v = j / ns; bow = 4 * v * (1 - v); cut = 1 - sc * bow ** .8 - torn * .35 * max(0, noise(np.array([[v * 5.3 + seed_, seed, .5]]), 3)[0]) * (0 < j < ns)
            for i in range(nt + 1): t = i / nt * cut; k = t * nt; a = min(int(k), nt - 1); f = k - a; pa = A[a] * (1 - f) + A[a + 1] * f; pb = B[a] * (1 - f) + B[a + 1] * f; p = pa * (1 - v) + pb * v; p = p - (0, 0, sag * bow * (t + .15)); V.append(p); g = .66 + .34 * bow ** .5; g *= (1 - .25 * (i / nt) ** 3) * skin; C.append((g, g * .94, g * .90)); UV.append((p[0], p[1]))
        F = [x for j in range(ns) for i in range(nt) for a in [j * (nt + 1) + i] for x in ((a, a + nt + 1, a + nt + 2), (a, a + nt + 2, a + 1))]; V = np.array(V); f = np.array(F); n = np.cross(V[f[:, 1]] - V[f[:, 0]], V[f[:, 2]] - V[f[:, 0]]); n = n if n[:, 2].sum() > 0 else -n; f = f if (np.cross(V[f[:, 1]] - V[f[:, 0]], V[f[:, 2]] - V[f[:, 0]])[:, 2]).sum() > 0 else f[:, ::-1]; N = unit(np.stack([np.bincount(f.ravel(), np.repeat(n[:, j], 3), len(V)) for j in range(3)], 1)); lay(b, V, f, mat, UV, C, N)
    for i in range(len(F_) - 1): patch(F_[i], F_[i + 1], scallop, droop * s, 6, 8, i * 3.1)
    inner = np.array([el * (1 - t) + wr * t for t in np.linspace(1, 0, 5)]) # the last finger, then along the arm to the body
    A = F_[-1]; n = 9; lead = np.array([tuple(p) for p in curve([wr, (el + wr) / 2 + (0, .01, 0), el, (root + el) / 2, side[0]], 3)]); trail = np.array([tuple(p) for p in curve([A[-1], (A[-1] * .5 + side[-1] * .5) + (0, .24 * d * (1 + scallop), -.02 * s), side[-1]], 6)]); lead = np.array([np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(lead)), lead[:, j]) for j in range(3)]).T; trail = np.array([np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(trail)), trail[:, j]) for j in range(3)]).T; V = []; C = []; UV = []; nt = 7; Ai = np.array([np.interp(np.linspace(0, 1, nt + 1), np.linspace(0, 1, len(A)), A[:, j]) for j in range(3)]).T; Si = np.array([np.interp(np.linspace(0, 1, nt + 1), np.linspace(0, 1, len(side)), side[:, j]) for j in range(3)]).T
    for i in range(n):
        u = i / (n - 1)
        for k in range(nt + 1): v = k / nt; p = lead[i] * (1 - v) + trail[i] * v + (Ai[k] - (lead[0] * (1 - v) + trail[0] * v)) * (1 - u) + (Si[k] - (lead[-1] * (1 - v) + trail[-1] * v)) * u; bow = 4 * u * (1 - u); p = p - (0, 0, droop * s * bow * (v * .8 + .1)); V.append(p); g = (.64 + .36 * bow ** .5) * (1 - .2 * v ** 3) * skin; C.append((g, g * .94, g * .90)); UV.append((p[0], p[1]))
    F = [x for i in range(n - 1) for k in range(nt) for a in [i * (nt + 1) + k] for x in ((a, a + nt + 1, a + nt + 2), (a, a + nt + 2, a + 1))]; V = np.array(V); f = np.array(F); c = np.cross(V[f[:, 1]] - V[f[:, 0]], V[f[:, 2]] - V[f[:, 0]]); f = f if c[:, 2].sum() > 0 else f[:, ::-1]; c = c if c[:, 2].sum() > 0 else -c; N = unit(np.stack([np.bincount(f.ravel(), np.repeat(c[:, j], 3), len(V)) for j in range(3)], 1)); lay(b, V, f, mat, UV, C, N)
def feather_wing(b, long=1., deep=1., seed=1, primaries=11, seconds=12, slot='wings', tone=(.62, 1.), node='Wings', thick=1., tipdark=.5, slim=1., flat=1., stiff=False, droop=1., sweep=0.):
    """Of an eagle: long feathers at the hand, shorter ones along the arm, small ones over them, above and below. flat < 1: the layers lie closer on each other, so that nobody looks between them.
    stiff: every feather goes with one place of the arm, for wings that fold far at the wrist; droop: how much they bend down to their tips; sweep: degrees that all of them lie further along the arm, for wings that close tightly."""
    q = np.random.RandomState(seed); s = b.span * long; o = b.p('wr.in'); w = b.p('wr.out') + (0, .05, .0); d = b.length * .62 * deep; el = o + (.20 * s, -.03, .03); tip = o + (.70 * s, -.02 * d, .01); lead = np.array([tuple(p) for p in curve([o + (-.04, .02, -.02), el, w, (w + tip) / 2 + (0, .02, 0), tip], 6)]); L = lambda t: np.array([np.interp(t, np.linspace(0, 1, len(lead)), lead[:, j]) for j in range(3)])
    limb(b, [lead[0], el, w, tip], [.052 * thick, .046 * thick, .032 * thick, .008], f'Feathers@{slot}', color=(.8,) * 3); V = []; F = []; UV = []; C = []; N = []; A = []
    def feather(p, dr, long_, wide, strip, col, up=1., bend=.0, dark=None):
        bend = bend * droop; A.extend([p] * 8); dr = unit(dr); sd = unit(np.cross(dr, (0, 0, 1.))); st = strip; base = len(V); n = 3
        for i in range(n + 1):
            t = i / n; c = p + dr * long_ * t - np.array((0, 0, 1.)) * (bend * t * t * long_) ; ww = wide / 2
            for e in (-1, 1): V.append(c + sd * ww * e); UV.append(((st + .5 + .47 * e) / 8, 1 - t)); N.append(unit(np.array((0, 0, up)) + sd * e * .35)); k = col * (.62 + .38 * min(1, t * 3)) * (1 if dark is None else 1 - dark * smooth(np.array(t), .55, .95)); C.append((k,) * 3)
        for i in range(n): a = base + i * 2; f = [(a, a + 1, a + 3), (a, a + 3, a + 2)]; F.extend(f if up > 0 else [x[::-1] for x in f])
    J = lambda k: k * q.uniform(.93, 1.07); hand = .60
    for i in range(primaries): # the hand: spread like fingers
        t = i / (primaries - 1); p = L(hand + (1 - hand) * t ** .9) + (0, 0, -.004 + .002 * i); a = math.radians(6 + sweep + (74 - sweep) * t ** 1.25); feather(p, (math.sin(a), -math.cos(a), .02), J(d * (1.02 + .38 * math.sin(t * 2.2))), .115 * slim * (1 - .25 * t) * s / 1.3, i % 4, J(.86), bend=.05, dark=tipdark)
    for i in range(seconds): t = i / (seconds - 1); p = L(.04 + (hand - .06) * t) + (0, 0, -.004 - .0015 * i); a = math.radians(-8 + sweep * .9 + 16 * t); feather(p, (math.sin(a), -math.cos(a), -.06), J(d * (.86 + .16 * t)), .125 * s / 1.3, i % 4, J(.80), bend=.05, dark=tipdark * .6)
    for row, (n, ln, wd, z, to) in enumerate(((22, .50, .085, .014, tone[0] + .7 * (tone[1] - tone[0])), (24, .32, .070, .024, tone[1]), (24, .19, .056, .032, tone[1] * .92))): # covers above
        for i in range(n): t = i / (n - 1); p = L(.02 + .97 * t) + (0, .012, z * flat * (1 - .6 * t)); a = math.radians(-8 + sweep * .9 + (70 - sweep * .9) * max(0, (t - .45) / .55) ** 1.3); feather(p, (math.sin(a), -math.cos(a), -.03), J(d * ln * (1 - .25 * t)), wd * s / 1.3, 4 + i % 4, J(to), bend=.06)
    for n, ln, wd, z in ((18, .42, .10, -.018), (18, .22, .08, -.030)): # and below
        for i in range(n): t = i / (n - 1); p = L(.02 + .95 * t) + (0, .008, z * flat * (1 - .6 * t)); a = math.radians(-8 + sweep * .9 + (70 - sweep * .9) * max(0, (t - .45) / .55) ** 1.3); feather(p, (math.sin(a), -math.cos(a), .03), J(d * ln * (1 - .25 * t)), wd * s / 1.3, 4 + i % 4, J(.95), up=-1.)
    lay(b, V, F, f'Beasts_Feather@{slot}', UV, C, N, node, at=A if stiff else None)
def plumage(b, dens, count, long, wide, slot, seed=5, color=1., lift=.12, dirs=None, node='body', strips=(4, 5, 6, 7), droop=.1, segs=1):
    """Small feathers that lie on the skin."""
    P, N, near = b.spots(dens, count, seed); D = np.array([0, -1., -.35]) if dirs is None else dirs(P, N); b.locks(P, N, D, long, wide, f'Beasts_Feather@{slot}', segs, droop, strips, .55, 1., color=np.tile(color, (len(P), 1)) * np.random.RandomState(seed).uniform(.82, 1.05, (len(P), 1)) * np.ones((1, 3)), lift=lift, node=node, seed=seed, jitter=.12)
