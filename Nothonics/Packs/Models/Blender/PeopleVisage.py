"""The clay of the faces that people with a configuration have, and where things are in them: PeopleOwn.py lays its net over it.

A face is a mask in front of the skull that all people share: a table says how far forward the skin is at each height and each distance from the
middle, one for women and one for men, in millimeters. So cheekbones, sockets, temples and jaw are planes that somebody has drawn, and not what is
left between balls. Numbers of a face (`q`) stretch the table, and lay hills and hollows on it; nose, lids and lips come on top.
Proportions are classical ones: eyes at half the height of the head, one eye between them, the lower end of the nose at 0.45 and the mouth at 0.66 of the way from
the eyes to the chin. Eyes are a little larger than life, as painters make them."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleFace import *
from PeopleFace import lm as _old_lm

OWN = dict(BASE, man=None, nosef=0., droop=0., root=0., philtrum=1., lipf=0., noseu=0., wing=1., extra=None, hollow=0., socket=0., out=8., upper=1., lower=1., fold=1., tilt=5., eye=1., open=1.,
           browh=0., browarch=1., browlen=1., browhalf=1., bow=1., chinsq=0., jawz=0., nosetop=.1125, hills=())
_X = np.array([0, 8, 16, 24, 32, 40, 48, 54, 60, 66.]) # millimeters from the middle
_Z = np.array([-40, -24, -13, -6, 2, 12, 24, 36, 48, 58, 66, 76, 86, 97, 107, 116, 124, 133, 145, 158, 172, 184, 196, 210.]) # above the joint of the head
_WOMAN = np.array([[-190, -190, -195, -200, -210, -220, -230, -240, -250, -260], [-70, -72, -80, -92, -108, -128, -150, -172, -196, -220], [40, 38, 29, 14, -6, -32, -66, -100, -136, -172],
    [81, 79, 69, 53, 32, 4, -30, -68, -108, -150], [90, 88.5, 81.5, 68.5, 50, 24, -10, -48, -90, -130], [93, 92, 87, 77.5, 63, 42, 12, -24, -66, -110], [90.3, 89.6, 86, 79.5, 69.5, 55.5, 35, 8, -32, -84],
    [95.3, 94.6, 91.2, 85.6, 77.5, 65.5, 49, 29, -3, -50], [95.5, 95, 92.3, 87.8, 81.5, 72, 58.5, 42, 15, -28], [94, 93.6, 92, 89.2, 84.5, 76.8, 65.5, 51, 27, -14], [91, 91, 91, 90, 86.8, 80.4, 70, 57, 35, -5],
    [89, 89, 89.5, 89.9, 88.3, 83.3, 74.2, 62, 41, 3], [88, 88, 87.5, 88.3, 88, 85, 77.5, 66, 47, 13], [88, 86.5, 84.5, 84.8, 85.5, 83.3, 77, 67, 50, 20], [87, 86, 83, 82.5, 83, 80.5, 74.5, 66, 50.5, 21],
    [88.8, 89.3, 88.3, 87.7, 86.2, 82.3, 75, 65, 48, 19], [91.3, 92.3, 92.6, 91.2, 88, 82.3, 73.3, 62, 44, 16], [92.5, 92.3, 91.2, 88.5, 83.5, 75.5, 64, 51.5, 34, 8], [91.5, 91, 89.2, 85.5, 79.5, 70.5, 58, 45, 27, 0],
    [88, 87.5, 85.5, 81.5, 75, 65.5, 52, 38, 19, -10], [80, 79.5, 77.5, 73.5, 67, 57.5, 44, 30, 10, -20], [62, 61.5, 59.5, 55.5, 49, 39.5, 26, 12, -8, -38], [20, 19, 17, 13, 6, -4, -18, -32, -52, -80], [-150, -150, -155, -160, -170, -180, -190, -200, -210, -220]])
_MAN = np.array([[-190, -190, -195, -200, -210, -220, -230, -240, -250, -260], [-66, -67, -74, -84, -99, -118, -140, -162, -186, -210], [46, 45, 38, 25, 5, -20, -52, -84, -120, -160],
    [87, 85.5, 78.5, 65, 45, 18, -14, -48, -86, -134], [94, 93, 88.3, 78, 61.5, 38, 9, -24, -62, -112], [95.5, 95, 92, 84.5, 72, 53.5, 29.5, 2, -36, -88], [91, 90.5, 88, 82.5, 73, 58.5, 39.5, 17, -17, -68],
    [95.5, 94.8, 91.8, 85.6, 77.4, 66, 51, 33, 4, -44], [96, 95.5, 92.8, 87, 80, 70.6, 58.2, 43, 18, -26], [95, 94.5, 92.5, 88.3, 82.5, 74.5, 63.3, 49.5, 27, -14], [92, 92, 91.5, 89, 84.8, 77.4, 67.5, 54.5, 33.5, -5],
    [90, 90, 90, 89.4, 87.2, 81.8, 73, 61, 41.5, 7], [89, 88.8, 87.8, 88.2, 87.6, 84, 76, 64.3, 45.5, 14], [89, 87.3, 84.5, 84.3, 84.5, 81.5, 73.8, 63, 46, 18], [88.5, 87, 82.5, 81.8, 82.5, 79.5, 72.5, 63, 48, 20],
    [90.5, 91.5, 90.5, 89.8, 88.5, 83, 72.5, 60.5, 43.5, 18], [95, 96.5, 97, 95.5, 91.8, 84.7, 73.2, 60.3, 42.5, 16], [94.5, 94.5, 93.8, 91, 85.5, 77, 65.5, 53, 36, 10], [91, 90.8, 89.8, 86.5, 80.5, 71.5, 59, 46.5, 28.5, 2],
    [86, 85.8, 84.5, 81, 75, 66, 53, 39.5, 21, -8], [78, 77.5, 76, 72.5, 66.5, 57.5, 44.5, 31, 12, -18], [60, 59.5, 58, 54.5, 48.5, 39.5, 26.5, 13, -6, -36], [18, 17, 15, 12, 5, -5, -19, -33, -53, -80], [-150, -150, -155, -160, -170, -180, -190, -200, -210, -220]])
_AT = np.array([-6, 10, 36, 58, 86, 107, 124, 172.]) # lower and front end of the chin, mouth, below the nose, cheekbone, eye, brow, hairline: in the table
# The same in a face, meters, of a woman and of a man. Measured on characters of games (the distance between the eyes is 1): the nose ends 0.57 below them,
# the mouth is 0.88 and the lower end of the chin 1.4 below them in women; 0.75, 1.06 and 1.65 in men
_OWN = np.array([(.0240, .0456, .0664, .0848, .1030, .1205, .0354), (.0150, .0400, .0590, .0845, .1062, .1240, .0336)])
def man_of(q): return (0. if q['F'] else 1.) if q['man'] is None else q['man']
def own_of(q): m = man_of(q); return dict(zip(('chin', 'mouth', 'nose', 'cheek', 'eye', 'brow', 'side'), _OWN[0] * (1 - m) + _OWN[1] * m))

def lm(q):
    """Where things are in this face."""
    if 'places' in q: return q['places'](q)
    k = q['eye']; R = .0190 * k; o = own_of(q); nz = o['nose'] + .0078 + q['nosez']; return dict(E=np.array([o['side'] + q['eyex'], .0882 + q['eyey'] - R - q['socket'] * .004, o['eye'] + q['eyez']]), ball=R - .0017, lid=R, half=.0202 * k, mz=o['mouth'] + q['mouthz'], mw=.0262 * q['mouth'], nz=nz, ny=.1130 + (q['nose'] - 1) * .02, cz=o['chin'] + q['chinz'])
def lid_lines(q, u):
    """The edges of both lids, in meters over the middle: the upper one is highest a little towards the nose, the lower one lowest a little away from it."""
    u = np.asarray(u, float)
    if 'places' in q: k = np.clip(1 - np.abs(u) ** 2, 0, 1) ** .75; return q['up'] * k, -q['lo'] * k
    o = q['open'] * q['eye']; c = np.clip(1 - u * u, 0, 1); a = np.clip(1 - np.abs(u + .16 * c) ** 2.3, 0, 1); b = np.clip(1 - np.abs(u - .20 * c) ** 2.2, 0, 1)
    return .0066 * o * q['upper'] * a ** .80 - .0018 * q['hood'] * smooth(u, -.6, .8) * c, -.0073 * o * q['lower'] * b ** .92
def on_ball(q, u, z, r):
    """Points on a ball around the right eye: u across its opening (-1 … 1), z above its middle in meters."""
    L = lm(q); o = math.radians(q.get('out', 0.)); E = L['E']; R = L['lid']; t = math.radians(q['tilt']); x = np.asarray(u) * L['half']; z = np.asarray(z); X = x * math.cos(t) - z * math.sin(t); Z = x * math.sin(t) + z * math.cos(t); a = X / R + o; k = np.sqrt(np.maximum(0, 1 - (Z / R) ** 2)); return E + np.stack([np.sin(a) * r * k, np.cos(a) * r * k, Z * r / R], 1)
def eye_uv(q, P):
    """Across and up in the space of the eye: 0 in the middle, ±1 in the corners. P: on the right side."""
    L = lm(q); d = P - L['E']; t = math.radians(q['tilt']); x = (np.arctan2(d[:, 0], np.maximum(d[:, 1], 1e-4)) - math.radians(q.get('out', 0.))) * L['lid']; x = np.where(d[:, 1] > 0, x, np.sign(d[:, 0]) * .03); return (x * math.cos(t) + d[:, 2] * math.sin(t)) / L['half'], -x * math.sin(t) + d[:, 2] * math.cos(t), d
def brow_line(q):
    """x, y, z and half width of the brow on the right side, from the nose outwards."""
    up, wide = q['browshape']; L = lm(q); F = q['F']; t = np.linspace(0, 1, 9); z0 = L['E'][2] + (.0165 if F else .0148) + q['browz'] + q['browh']; x = L['E'][0] - .0190 + (.0430 if F else .0435) * q['browlen'] * t; peak = np.where(t < .64, np.sin(np.clip(t / .64, 0, 1) * math.pi / 2), 1 - 1.15 * np.maximum((t - .64) / .36, 0) ** 1.6)
    z = z0 + (.0046 if F else .0026) * q['browarch'] * peak + up * (t - .35) * .0055 - .0006; w = (.0025 if F else .0033) * wide * q['browhalf'] * np.interp(t, [0, .10, .35, .62, .85, 1], [.62, .92, 1, .82, .48, .14]); return np.stack([x, 0 * x + .09, z, w], 1)
def nose_points(q):
    """Root, middle, tip and base of the nose, and where its wing stands out most: x, y, z."""
    L = lm(q); n = q['nose']; nz = L['nz']; ny = L['ny'] + .0058 + q['nosef']; T = L['E'][2] + .0057 + q['nosetop'] - .1125; h = q['hump']; y0 = (.0885 if q['F'] else .0905) + (q['bridge'] - 1) * .006 + q['root']; tz = nz + .0010 - q['droop'] + q['noseu']; tip = np.array([0, ny, tz]); root = np.array([0, y0, T]); wn = q['nosew'] ** .72
    mid = root * .45 + tip * .55 + [0, h - .0004, .001 + q['droop'] * .35]; base = np.array([0, .1012 + (q['muzzle'] - 1) * .010, nz - .0078]); wing = np.array([.0160 * wn * q['wing'] * (.7 + .3 * wn), ny - .0175 - max(0, n - 1.3) * .010, nz - .0010]); return dict(root=root, mid=mid, tip=tip, base=base, wing=wing, hole=np.array([.0066 * wn, base[1] * .45 + (ny - .008) * .55 + .0005, nz - .0080 - q['droop'] * .25]))

# ---------------------------------------------------------------- the mask
def _spline(x, y):
    """The derivatives of smooth curves through the points y (n x m) at x."""
    n = len(x); h = np.diff(x); A = np.eye(n); B = np.zeros_like(y)
    for i in range(1, n - 1): A[i, i - 1] = h[i]; A[i, i] = 2 * (h[i - 1] + h[i]); A[i, i + 1] = h[i - 1]; B[i] = 3 * (h[i] * (y[i] - y[i - 1]) / h[i - 1] + h[i - 1] * (y[i + 1] - y[i]) / h[i])
    B[0] = (y[1] - y[0]) / h[0]; B[-1] = (y[-1] - y[-2]) / h[-1]; return np.linalg.solve(A, B)
def _along(x, y, at):
    d = _spline(x, y); i = np.clip(np.searchsorted(x, at) - 1, 0, len(x) - 2); h = (x[i + 1] - x[i])[:, None]; t = np.clip((at - x[i])[:, None] / h, -.5, 1.5); return y[i] * (1 + 2 * t) * (1 - t) ** 2 + d[i] * h * t * (1 - t) ** 2 + y[i + 1] * t * t * (3 - 2 * t) + d[i + 1] * h * t * t * (t - 1)
def _soft(A, s, axis):
    n = int(s * 3) + 1; k = np.exp(-(np.arange(-n, n + 1) / s) ** 2 / 2); k /= k.sum(); P = np.pad(A, [(n, n) if a == axis else (0, 0) for a in range(A.ndim)], mode='edge'); return sum(w * np.take(P, np.arange(i, i + A.shape[axis]), axis) for i, w in enumerate(k))
_STEP = .5 # millimeters
def _skull(xs, zs):
    """How far forward the skull is, as visage() has it."""
    X, Z = np.meshgrid(xs, zs); r = lambda c, s: c[0] + s[0] * np.sqrt(np.maximum(1 - (X / s[1]) ** 2 - ((Z - c[1]) / s[2]) ** 2, 1e-4)) - 120 * np.maximum((X / s[1]) ** 2 + ((Z - c[1]) / s[2]) ** 2 - 1, 0); return np.maximum(r((-12, 128), (98, 76.5, 80)), r((28, 140), (58.5, 62, 55)))
def own_heights(q): m = man_of(q); L = lm(q); E = L['E'][2]; n = L['nz'] - .0078; return np.array([L['cz'] - .0118 - .0030 * m, L['cz'], L['mz'], n, E - .46 * (E - n), E, E + (.0175 * (1 - m) + .0178 * m) + .6 * q['browz'], .172])
def height(q, z): return np.interp(z, _AT / 1000, own_heights(q)) # of the table, in a face
def mask(q):
    """How far forward the skin of a face is, without nose, lids and lips: a function of |x| and z in meters, and its slopes."""
    m = man_of(q); x = np.concatenate([-_X[:0:-1], _X]); T = _WOMAN * (1 - m) + _MAN * m; T = np.concatenate([T[:, :0:-1], T], 1); xs = np.arange(0, 135, _STEP); zs = np.arange(-45, 225, _STEP); L = lm(q); mm = 1000.
    own = own_heights(q) * mm; zc = np.interp(zs, np.concatenate([[own[0] - 40], own, [230]]), np.concatenate([[_AT[0] - 40], _AT, [230]])); zc = _soft(zc, 4 / _STEP, 0)
    Y = _along(_Z, T, zc) # rows for the heights of this face
    w = q['wide']; j = q['jaw']; s = np.interp(zc, [-6, 10, 24, 38, 58, 84, 105, 124], [q['chin'], q['chin'], .45 * q['chin'] + .55 * j, j, .6 * j + .4 * w, w, .5 + .5 * w, 1.]); s = _soft(s, 5 / _STEP, 0)
    Y = np.stack([_along(x, Y[i][:, None], np.minimum(xs / s[i], 70.))[:, 0] - 6. * np.maximum(xs / s[i] - 70., 0) for i in range(len(zs))])
    X, Zg = np.meshgrid(xs, zc); hill = lambda x0, z0, sx, sz, h, turn=0.: (lambda a, b: h * np.exp(-.5 * (a / sx) ** 2 - .5 * (b / sz) ** 2))((X - x0) * math.cos(turn) + (Zg - z0) * math.sin(turn), -(X - x0) * math.sin(turn) + (Zg - z0) * math.cos(turn))
    c = q['cheek'] - 1; f = q['flesh'] - 1; b = q['brow'] - 1; Y = Y + hill(44, 85, 11, 6.5, 9 * c, .35) + hill(36 * w, 57, 12, 12, 5.5 * f) + hill(20, 62, 9, 9, 1.5 * f) - hill(41, 58, 9, 11, 4.5 * max(q['hollow'] - .1, 0), .6) # cheekbones, what is below them
    Y += hill(20, 124 + .0, 14, 5.0, 4.2 * b) + hill(42, 121, 11, 5.5, 3.6 * b, -.35) + hill(0, 123, 8, 5, 2.4 * b) + hill(0, 46, 17, 17, 12 * (q['muzzle'] - 1)) + hill(0, 9, 15 * q['chin'], 10, q['chinf'] * mm) + hill(0, 152, 40, 16, q['fore'] * mm) + hill(15 * q['chin'], 8, 6, 7, 5 * q['chinsq'])
    Y -= hill(32, 108, 16, 9, 3.5 * q['socket'])
    for h in q['hills']: Y += hill(*h)
    Y = _soft(_soft(np.concatenate([Y[:, :0:-1], Y], 1), 1.3 / _STEP, 1), 1.3 / _STEP, 0)[:, len(xs) - 1:]
    high = _soft((zs > 128).astype(float), 5 / _STEP, 0)[:, None]; aside = np.clip((xs - 30) / 24, 0, 1); aside = aside * aside * (3 - 2 * aside); Y = Y + high * aside * (np.maximum(_skull(xs, zs), 0) - Y) - _soft((zs > 114).astype(float), 5 / _STEP, 0)[:, None] * .11 * np.maximum(xs - 42, 0) ** 2 - 16 * np.clip((zs - 150) / 26, 0, 2)[:, None] ** 2 # its sides and its top are those of the skull
    def at(ax, z):
        u = np.clip(ax * mm / _STEP, 0, len(xs) - 1.001); v = np.clip((z * mm + 45) / _STEP, 0, len(zs) - 1.001); i, k = v.astype(int), u.astype(int); a, b = v - i, u - k; A, B, C, D = Y[i, k], Y[i, k + 1], Y[i + 1, k], Y[i + 1, k + 1]
        return ((A * (1 - b) + B * b) * (1 - a) + (C * (1 - b) + D * b) * a) / mm, ((B - A) * (1 - a) + (D - C) * a) / _STEP, ((C - A) * (1 - b) + (D - B) * b) / _STEP
    return at

def on_front(F, x, z, y0=.19):
    """The outermost point of a face for places seen from the front."""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float)); y = np.full(x.shape, y0)
    for _ in range(160):
        f = F(np.stack([x, y, z], 1) + HO)
        if (f < 2e-6).all(): break
        y = y - np.clip(f, 0, .02) * .8
    return np.stack([x, y, z], 1)
def visage(q):
    """A face with closed lids (the net has the opening), no fine lines, and the skull that all people share."""
    c = Clay(); c.soft = .003; c.margin = .012; e = lambda p, r, k=.02, turn=None, cut=False: c.egg(p, r, k, turn, H, cut); l = lambda p, r, k=.01, cut=False, steps=4: c.line(p, r, k, steps, H, cut); L = lm(q); F = q['F']; j = q['jaw']; w = q['wide']; g = lambda p: p
    # The skull: the same for all, so that hair and hats fit
    e((0, -.012, .128), (.0765, .098, .080)); e((.022, -.030, .140), (.052, .062, .060), .03); e((0, -.010, .100), (.0680, .064, .056), .03); e((0, .028, .140), (.0620, .0585, .055), .03); e((0, .012, .060), (.0450 * w, .060, .050), .03)
    M = mask(q)
    def front(P): p = P - HO; y, a, b = M(np.abs(p[:, 0]), p[:, 2]); return -smin((y - p[:, 1]) / np.sqrt(1 + a * a + b * b), .006 + p[:, 1], .024) # only the front half of a head
    c.fn(front, HO + [0, .040, .075], .165, .008)
    # The jaw from below the ear to its corner, the bow of bone between ear and cheek, and the muscle that fills the corner
    J = .0420 if F else .0468; jz = q['jawz']; c.cone((.0565 * (.7 + .3 * j), -.004, .088), (J * j, .002, .040 + jz + (.007 if F else .002)), .0095, .0108, .024, H); zj = .040 + jz + (.007 if F else .002); zc_ = L['cz'] + .0050; l([(J * j, .002, zj), (J * j * .90, .026, zc_ + (zj - zc_) * .54), (J * j * .66, .050, zc_ + (zj - zc_) * .23), (J * j * .36, .068, zc_)], [.0106, .0090, .0062, .0036], .022); zb = height(q, .0855); c.cone((.0515 * w, .041, zb), (.0610, -.002, zb + .006), .0062, .0070, .020, H)
    if q['extra']: q['extra'](c, q, e, l, L)
    # Lids: a ball, and the fold above the upper one
    E = L['E']; R = L['lid']; e(tuple(E), R, .0050); U = np.linspace(-1.02, 1.12, 11); up, lo = lid_lines(q, np.clip(U, -1, 1)); on = lambda u, z, r: tuple(on_ball(q, np.array([u]), np.array([z]), r)[0]); f = fold_over(q, U)
    V = np.array([on(u, z, R) for u, z in zip(U, up + f)]); V = on_front(c, V[:, 0], V[:, 2]); l([tuple(p + [0, .0004, 0]) for p in V], np.array([.0001, .0003, .0007, .0010, .0012, .0012, .0012, .0011, .0009, .0005, .0001]) * (1. if F else .9), .0040, True)
    if q['hood'] > .2: l([on(u, z + .0018, R * 1.085) for u, z in zip(U[3:], (up + f)[3:])], .0032 * min(q['hood'], 1), .006)
    noses(c, q, e, l, L); neck(c, q); c.fine = lambda P: lips_relief(q, P - HO, L); return c
def neck(c, q):
    """As the neck of the body where both meet, and slimmer above."""
    F = q['F']; n = q['neck']; r = (.0465 if F else .0545) * n; c.cone((0, -.034, 1.45), (0, -.0200, 1.546), r * 1.085, r * 1.022, .03); c.cone((0, -.0200, 1.546), (0, -.006, 1.605), r * 1.022, r * (.64 if F else .87), .03); c.cone((.010, .036, 1.452), (.0385 * n, -.0025, 1.551), .0085, .0082, .024) # the strings, as the body has them
    if F: c.cone((.018, -.034, 1.51), (.140, -.020, 1.447), .028, .024, .045)
    else: c.cone((.022, -.036, 1.515), (.148, -.024, 1.452), .034, .030, .045); c.egg((0, .0275, 1.532), (.010, .012, .017), .024)
def fold_over(q, u): return (.0040 * q['fold'] - .0016 * q['hood'] * smooth(u, -.4, .6)) * (.45 + .55 * smooth(u, -1.05, -.35)) * (1 - .18 * smooth(u, .5, 1.1)) * q['eye']
def alar(N): # where the wing meets the cheek: painted, and points of the net go along it
     w = N['wing']; return np.array([w * [.78, 1, 1] + [0, .0075, .0066], w * [1.01, 1, 1] + [0, .0020, .0042], w * [1.10, 1, 1] + [0, -.0012, -.0004], w * [1.00, 1, 1] + [0, -.0028, -.0046], w * [.80, 1, 1] + [0, -.0026, -.0066]])
def noses(c, q, e, l, L):
    N = nose_points(q); n = q['nose']; nw = q['nosew']; wn = nw ** .72; wr = nw ** .8; br = q['bridge']; root, mid, tip, base, wing, hole = [N[k] for k in ('root', 'mid', 'tip', 'base', 'wing', 'hole')]
    e((0, .0850, L['nz'] + .006), (.0175, .0165, .024), .016) # its foot
    m1 = root * .7 + mid * .3; m2 = mid * .5 + tip * .5 + [0, .0004, .0010]
    l([tuple(root + [0, -.003, .006]), tuple(root), tuple(m1), tuple(mid), tuple(m2), tuple(tip - [0, .0068, .0002])], [.0050 * br, .0050 * br, .0045 * br, .0048 * br, .0054 * (.5 + .5 * br), .0062 * wr], .0120)
    # Sides that fall from the bridge to the cheeks, wider below
    c.cone(tuple(root + [.004, -.010, -.004]), tuple([.0085 * wn, tip[1] - .0175, tip[2] + .0030]), .0044 * br, .0060 * wr, .015, H)
    e(tuple(tip + [.0024 * wn, -.0068, .0003]), (.0061 * wr, .0068, .0058 * nw ** .3), .005) # the ball at its tip
    e((wing[0] - .0044 * wr, wing[1] + .0030, wing[2] - .0004), (.0050 * wr, .0086, .0060 * nw ** .3), .0062 * nw ** .5) # the wing
    if n > 1.15: e((.0066 * wn, tip[1] - .0140, tip[2] + .0025), (.0058 * wr, .0105, .0072), .010); e((0, (tip[1] + base[1]) / 2, tip[2] - .0015), (.0070 * wr, (tip[1] - base[1]) * .55, .0062), .008)
    l([tuple(tip + [0, -.0060, -.0036]), tuple((tip + base) / 2 + [0, 0, -.0012]), tuple(base + [0, -.004, 0])], [.0036, .0034, .0034], .005) # between the holes
    e(tuple(hole + [0, 0, -.0012]), (.0036 * wr, .0058, .0034), .0024, (12, 0, 18), cut=True) # hollows only: what is dark in them is painted
def lip_lines(q, ax):
    """For a distance from the middle: how far along the mouth (0 … 1), the line between the lips, the edge of the upper and of the lower lip."""
    L = lm(q); b = q['bow']; t = np.clip(np.asarray(ax, float) / L['mw'], 0, 1); g = lambda a, w: np.exp(-((t - a) / w) ** 2); zm = L['mz'] + (-.0002 + .0042 * q['smile']) * t ** 2.2 + .0009 * g(.34, .18) - .0009 * g(0, .13)
    return t, zm, zm + .0080 * q['lipu'] ** .6 * ((1 - t ** 1.55) * (1 + .13 * b * g(.25, .14) - .15 * b * g(0, .11))), zm - .0092 * q['lipl'] ** .6 * (1 - t ** 2.4)
def lips_relief(q, p, L):
    """Lips, corners of the mouth, the groove below the nose and the fold beside the mouth, as heights."""
    x, y, z = p.T; ax = np.abs(x); m = np.nonzero((y > .040) & (z < .078) & (z > .004))[0]; o = np.zeros(len(p))
    if not len(m): return o
    a, h, f = ax[m], z[m], smooth(y[m], .045, .062); t, zm, hi, lo = lip_lines(q, a); k = np.clip(1 - (a / L['mw']) ** 2.4, 0, 1); up = np.maximum(hi - zm, 6e-4); dn = np.maximum(zm - lo, 6e-4); v = (h - zm) / up; u = (zm - h) / dn
    full = lambda v, top, end: np.where(v < top, .18 + .82 * np.sin(np.pi / 2 * np.clip(v / top, 0, 1)), end + (1 - end) * (.5 + .5 * np.cos(np.pi * np.clip((v - top) / (1.08 - top), 0, 1))))
    U = .0046 * q['lipu'] ** .5 * k * full(v, .40, .30) * np.exp(-np.maximum(h - hi, 0) / .0050); D = .0052 * q['lipl'] ** .5 * k * full(u, .50, .02) * np.exp(-np.maximum(lo - h, 0) / .006)
    U *= 1 + .16 * np.exp(-(t / .16) ** 2) * np.exp(-((v - .45) / .35) ** 2); D *= 1 + .10 * np.exp(-((t - .30) / .22) ** 2) - .06 * np.exp(-(t / .12) ** 2) # the drop in the middle of the upper lip, two cushions in the lower one
    r = np.where(h > zm, U, D) + q['lipf'] * k * np.exp(-((h - zm) / .012) ** 2)
    r -= .0022 * smooth(a, L['mw'] * .95, L['mw'] * .2) * np.exp(-((h - (lo - .0048)) / .0036) ** 2) # below the lower lip
    nz = nose_points(q)['base'][2]; g = smooth(h, hi - .0008, hi + .0020) * smooth(h, nz + .003, nz - .003) * q['philtrum']; r += g * (-.0008 * np.exp(-(a / .0034) ** 2) + .0004 * np.exp(-((a - .0054) / .0018) ** 2))
    d = lambda x0, z0, s: np.exp(-((a - x0) / s) ** 2 - ((h - z0) / s) ** 2); ze = lip_lines(q, np.array([L['mw']]))[1][0]; r += -.0014 * d(L['mw'] + .0008, ze - .0002, .0036) + .0009 * d(L['mw'] + .0085, ze + .001, .0055) - .0008 * d(L['mw'] * .92, ze - .0060, .0050)
    N = nose_points(q)['wing']; Q = np.array([(N[0] + .002, N[2]), (N[0] * .5 + L['mw'] * .5 + .003, (N[2] + L['mz']) * .5 + .002), (L['mw'] + .0060, L['mz'] + .002)]); P = np.stack([a, h], 1); s_ = np.full(len(P), 9.)
    for i in range(2): b = Q[i + 1] - Q[i]; s = np.clip((P - Q[i]) @ b / (b @ b), 0, 1); s_ = np.minimum(s_, np.linalg.norm(P - Q[i] - s[:, None] * b, axis=1))
    o[m] = (r - (.0003 + .0016 * q['age']) * np.exp(-(s_ / .0036) ** 2)) * f; return o
