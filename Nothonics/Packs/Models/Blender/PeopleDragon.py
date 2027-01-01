"""The heads of cinderscales as clay, bare: no horns, spikes or frills, which are chosen apart (Beast.cpp, FaceTeeth.cpp). They have a net
of their own (PeopleOwn.py) with lids and lips that open. See People_OwnHeads.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import PeopleOwn as O
from PeopleOwn import *

def places(q): L = q['L']; k = q['eye']; return dict(E=np.array([.0400 * q['wide'], .0725, .1150]), ball=.0166 * k, lid=.0185 * k, half=.0200 * k, mw=.0545 * q['wide'], L=L)
def mouth_way(q):
    """From the middle of the lips to their corner."""
    L = q['L']; w = q['snout']; h = q['mz']; return np.array([(0, L + .0225, .0530 + h), (.0110 * w, L + .0205, .0530 + h), (.0215 * w, L + .0090, .0525 + h), (.0285 * w, L - .0160, .0545 + h), (.0345 * w ** .8, L - .0480, .0590 + h), (.0430 * q['wide'], .0660, .0650 + h * .5), (.0535 * q['wide'], .0400, .0730)])
def along_mouth(q, t): P = np.array([list(v) for v in curve([tuple(p) for p in mouth_way(q)], 12)]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); return np.stack([np.interp(np.asarray(t) * s[-1], s, P[:, i]) for i in range(3)], 1)
def drake(q):
    c = Clay(); c.soft = .003; e = lambda p, r, k=.02, turn=None, cut=False: c.egg(p, r, k, turn, H, cut); l = lambda p, r, k=.01, cut=False, steps=4: c.line(p, r, k, steps, H, cut); cn = lambda a, b, ra, rb, k=.02, flat=None, cut=False: c.cone(a, b, ra, rb, k, H, cut, flat)
    L = q['L']; w = q['wide']; s = q['snout']; b = q['brow']; j = q['jaw']; P = lm(q); E = P['E']; h = q['high']; z = q['mz']
    e((0, -.016, .127), (.0720, .094, .069)); e((0, .006, .096), (.0650 * w, .064, .056), .03); e((0, .030, .120), (.0540 * w, .054, .044), .03)
    # The snout: a wedge that becomes one with the brow, and its blunt end with the holes of the nose
    cn((0, .035, .104 + .006 * h), (0, L - .012, .0765 + .004 * h), .0490 * w, .0240 * s, .030, ((0, 0, 1), .92)); e((0, L - .0040, .0735 + .003 * h), (.0240 * s, .0205, .0170), .016); l([(0, .080, .1365 + .006 * h), (0, .116, .1150 + .006 * h), (0, L - .010, .0925 + .005 * h)], [.0125, .0090, .0070 * s], .016)
    e((.0130 * s, L + .0035, .0830 + .004 * h), (.0078, .0115, .0064), .010); e((.0180 * s, L + .0080, .0835 + .004 * h), (.0034, .0066, .0034), .0024, (0, 0, -32), cut=True)
    # The lower jaw, slimmer than what lies on it, its corner and the muscle behind the mouth
    cn((0, .036, .052), (0, L - .012, .0445 + z), .0390 * w, .0175 * s, .020, ((0, 0, 1), .66)); l([(.0575 * w * j ** .5, -.006, .082), (.0530 * w * j, .012, .046), (.0350 * w * j ** .5, .070, .0335), (.0140 * s, L - .018, .0325 + z)], [.0100, .0120, .0085, .0060], .018); e((0, L - .0085, .0400 + z), (.0172 * s, .0165, .0120), .012); e((0, .070, .022), (.020, .05, .011), .018)
    e((.0500 * w, .024, .080), (.0180 * j, .0330, .0270), .018)
    # Ridges: a brow like a roof over the eye and back to where horns grow, a cheekbone below it, and a row of plates on the nose
    l([(.0110, .1240, .1120 + .004 * h), (.0285 * w, .1040, .1305), (.0520 * w, .0720, .1400), (.0640 * w, .0270, .1460), (.0600, -.0220, .1580), (.0480, -.0600, .1700)], [.0044 * b, .0088 * b, .0108 * b, .0086 * b, .0056, .0020], .0135); l([(.0270 * w, .1120, .0885), (.0490 * w, .0740, .0910), (.0610 * w, .0280, .0985), (.0630, -.0200, .1120)], [.0030, .0060, .0076, .0040], .014)
    for i, (y, z_) in enumerate(((L - .022, .0975), (.5 * L + .035, .1120), (.0920, .1310))): l([(0, y, z_ + .005 * h), (0, y - .012, z_ + .0080 + .005 * h)], [.0046 * q['plates'], .0016], .009)
    e((E[0] + .010, E[1] + .010, E[2]), (.0165, .0165, .0120), .014, (0, 0, -q['out']), cut=True); e(tuple(E), P['lid'], .0060)
    neck(c, q); return c
def lips_on(q, F, t):
    """The line between the lips where it is on the skin, in even steps."""
    W = cast(F, flat(along_mouth(q, np.linspace(0, 1, 90)))); W[0, 0] = 0; s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(W, axis=0), axis=1))]); return np.stack([np.interp(np.asarray(t) * s[-1], s, W[:, i]) for i in range(3)], 1)
def relief(q, V, N, F):
    """Lips that lie on each other, as far as they stand out from the smooth snout."""
    W = lips_on(q, F, np.linspace(0, 1, 60)); d = np.full(len(V), 9.); at_ = np.zeros(len(V)); i = np.nonzero(np.linalg.norm(V - [0, .11, .06], axis=1) < .14)[0]
    for k in range(59): b = W[k + 1] - W[k]; p = V[i] - W[k]; s = np.clip(p @ b / (b @ b), 0, 1); e = np.linalg.norm(p - s[:, None] * b, axis=1); n = e < d[i]; d[i[n]] = e[n]; at_[i[n]] = (k + s[n]) / 59
    bump = lambda x: np.maximum(1 - x * x, 0) ** 2; fade = smooth(at_, 1.0, .86); up = V[:, 2] > np.interp(V[:, 0], W[:, 0], W[:, 2]); return V + N * ((.0012 * bump((d - .0078) / .0070) * np.where(up, 1.1, .8) - .0024 * bump(d / .0060)) * fade)[:, None]
def light(q, F, V, N):
    """Normals of the smooth clay, but for the line between the lips, which the points alone have."""
    W = lips_on(q, F, np.linspace(0, 1, 60)); near = np.min([np.linalg.norm(V * [1, 1, 1] - p, axis=1) for p in W], axis=0); G = F.grad(V + HO, .0024); w = smooth(near, .008, .014)[:, None]; n = N * (1 - w) + G * w; n /= np.linalg.norm(n, axis=1, keepdims=True); return np.where(((G * N).sum(1) > .5)[:, None], n, N)
def marks(q, F):
    P = lm(q); u = rim_u(); up, lo = lid_lines(q, u); R = P['lid']; M = {}; M['rim'] = np.concatenate([on_ball(q, u, up, R), on_ball(q, u[-2:0:-1], lo[-2:0:-1], R)]); v = np.linspace(-1.06, 1.12, 15); U, _ = lid_lines(q, np.clip(v, -1, 1)); M['fold'] = on_ball(q, v, U + .0042, R)
    M['mouth'] = lips_on(q, F, mouth_t()); a = np.linspace(0, math.tau, 8, endpoint=False); L = q['L']; s = q['snout']; h = q['high']; M['hole'] = cast(F, flat(np.array([.0180 * s, L + .0125, .0835 + .004 * h]) + np.stack([np.cos(a) * .0030, np.sin(a) * .0058, 0 * a], 1) @ rot(0, 0, -32).T + np.stack([0 * a, 0 * a, .0022 * np.cos(a)], 1)))
    M['nose'] = np.array([(0, .100, .127), (0, .5 * L + .045, .110), (0, L + .018, .084 + .003 * h), (0, L + .022, .070)]); M['chin'] = np.array([(0, L + .012, .036 + q['mz']), (0, L - .02, .020 + q['mz'])]); M['brow'] = np.array([(.0125, .1300, .112), (.0290 * q['wide'], .1040, .1370), (.0490 * q['wide'], .0660, .1490), (.0640 * q['wide'], .0180, .1450)]); M['bone'] = np.array([(.058 * q['wide'], .066, .090), (.070 * q['wide'], .024, .096)]); M['side'] = np.array([(.036 * s, L - .03, .078), (.030 * s, L - .03, .036 + q['mz'])]); return M
MEAN = dict(places=places, marks=marks, F=False, L=.1600, wide=1., snout=1., brow=1., jaw=1., high=0., plates=1., eye=1., tilt=12., out=32., up=.0078, lo=.0066, mz=.0012, neck=1., hood=0.)
def size(p):
    P = lm(MEAN); E = P['E']; W = along_mouth(MEAN, np.linspace(0, 1, 24)); d = lambda c, s=(1, 1, 1): np.linalg.norm((p - c) * s, axis=1); m = np.min([d(w) for w in W], axis=0); h = np.full(len(p), .0150); h = np.minimum(h, .0070 + .10 * np.maximum(d((0, .10, .085), (1, .8, 1)) - .07, 0)); h = np.minimum(h, .0017 + .20 * np.maximum(d(E, (.8, .8, 1)) - .0095, 0)); h = np.minimum(h, .0024 + .22 * np.maximum(m - .005, 0)); h = np.minimum(h, .0026 + .20 * np.maximum(d((.018, .180, .084)) - .010, 0)); return np.where(p[:, 2] < -.03, np.minimum(h, .011), h)
def wrap(o):
    """Scales run from the nose backwards, in meters around the head; the throat is pale."""
    from People_Folk import head_wrap
    head_wrap(o); P = co(o) - HO; l = o.data.uv_layers['UVMap'].data
    for f in o.data.polygons: # the neck stands upright
        v = [o.data.loops[k].vertex_index for k in f.loop_indices]; m = P[v].mean(0)
        if m[2] > .016 + .35 * min(m[1], .0) or m[1] > .052 or abs(f.normal.z) > .8: continue
        a = np.arctan2(P[v, 0], P[v, 1] + .022); a = np.where(a - a[0] > math.pi, a - math.tau, np.where(a - a[0] < -math.pi, a + math.tau, a))
        for k, x, p in zip(f.loop_indices, a, P[v]): l[k].uv = (x * .058, p[2])
    o.data.materials.append(mat('Scales@light')); c = np.array([P[list(f.vertices)].mean(0) for f in o.data.polygons]); low = smooth(-(c[:, 2] - .22 * np.maximum(c[:, 1] - .03, 0)), -.010, .004) * (c[:, 1] > .008) * smooth(np.abs(c[:, 0]), .046, .036); o.data.polygons.foreach_set('material_index', (low > .5).astype(np.int32)); o.data.update()
def eyes(P):
    from People_Folk import eyes as two
    return two(P['E'], P['ball'], turn=30.)
def program(q, V, M, F):
    """The landmarks of a dragon's head, by the names of a face."""
    P = lm(q); g = 1.06; G = lambda A: grown(np.atleast_2d(A) + HO) - HO; ax = lambda A: [[round(float(v), 5) for v in (p[0], p[2], -p[1])] for p in G(A)]; one = lambda A: ax(np.asarray(A, float))[0]; r = lambda a: [round(float(x) * g, 5) for x in np.atleast_1d(a)]; u = np.linspace(-1, 1, 9); up, lo = lid_lines(q, u); hit = lambda *p: cast(F, flat(np.array([p], float)))[0]; L = q['L']; s = q['snout']; w = q['wide']
    W = lips_on(q, F, np.linspace(0, 1, 200)); W[:, 0] = np.maximum.accumulate(W[:, 0]); x = np.linspace(0, W[-1, 0], 7); S = np.stack([x, np.interp(x, W[:, 0], W[:, 1]), np.interp(x, W[:, 0], W[:, 2])], 1); b = np.array([hit(*p) for p in ((.0125, .125, .118), (.028 * w, .098, .140), (.045 * w, .066, .150), (.058 * w, .035, .150), (.064 * w, .005, .150))])
    return dict(eye=one(P['E']), ball=r(P['ball'])[0], lid=r(P['lid'])[0], half=r(P['half'])[0], tilt=round(math.radians(q['tilt']), 4), out=round(math.radians(q['out']), 4), up=r(up), low=r(lo), brow=ax(b), browHalf=r(np.full(5, .003)), lips=ax(S), lipTop=ax(S + [0, 0, .0045]), lipLow=ax(S - [0, 0, .0045]), noseRoot=one(hit(0, .100, .140)), noseBridge=one(hit(0, .5 * L + .045, .115)), noseTip=one(hit(0, L + .022, .080)), noseBase=one(hit(0, L + .025, .062)), wing=one(hit(.022 * s, L + .008, .082)), nostril=one(hit(.0180 * s, L + .0125, .0835)),
        chin=one(hit(0, L + .010, .036 + q['mz'])), chinLow=one(hit(0, L - .030, .010)), jaw=one(hit(.055 * w, .010, .046)), cheekbone=one(hit(.055 * w, .060, .090)), cheek=one(hit(.05 * w, .055, .060)), temple=one(hit(.07, .030, .128)), ear=one(hit(.07, -.012, .098)), hairline=one(hit(0, .060, .172)), crown=one(hit(0, -.012, .30)), back=one(hit(0, -.20, .125)), nape=one(hit(0, -.13, .020)), snout=1)
def d(**k): return {**MEAN, 'clay': drake, 'program': program, 'relief': relief, 'wrap': wrap, 'eyes': eyes, 'light': light, **k}
F_ = dict(F=True, wide=.94, snout=.84, brow=.78, jaw=.90, eye=1.06, tilt=14., plates=.7)
DRAGONS = {'HeadOwnCinderF_1': d(**F_, L=.1550), 'HeadOwnCinderF_2': d(**{**F_, 'snout': .74, 'high': .4, 'brow': .70, 'eye': 1.10}, L=.1600), 'HeadOwnCinderF_3': d(**{**F_, 'wide': .98, 'snout': .95, 'high': -.4, 'eye': 1.14, 'brow': .9}, L=.1360),
           'HeadOwnCinderM_1': d(brow=1.38, jaw=1.20, wide=1.06, snout=1.18, high=.4, plates=1.4, L=.1470, up=.0070, lo=.0060), 'HeadOwnCinderM_2': d(brow=.95, jaw=.96, wide=.98, snout=.96, high=.2, plates=.8, L=.1560), 'HeadOwnCinderM_3': d(brow=1.10, jaw=.98, wide=.97, snout=.92, L=.1690, tilt=16.)}
