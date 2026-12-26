"""Heads of People: human faces as clay with numbers for bones and age, and their painted skin. See People_Heads.py for the list."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleKit import *
from PeopleBody import neck, neck_line

H = 'head'; HO = FRAME[H][0]
EYE = np.array([.0318, .0712, .1065])
BASE = dict(F=False, wide=1., jaw=1., jawz=0., chin=1., chinf=0., chinz=0., cheek=1., flesh=1., brow=1., browz=0., eye=1., eyex=0., eyez=0., tilt=4., open=1., hood=0.,
            nose=1., nosew=1., nosez=0., noset=0., hump=0., bridge=1., mouth=1., lipu=1., lipl=1., mouthz=0., smile=0., muzzle=1., age=0., neck=1., fore=0., skullx=1.,
            stubble=0., red=1., lips=1., freckles=0., scar=None, lash=.4, brown=1., cleft=0., pock=0., crook=0., tone=(1, 1, 1), warp=None, extra=None, eyes=2, more=(), eyey=0., tusks=0., teeth=0, nosetop=.1145, browshape=(0, 1.), shadow=1.)
def lm(q):
    """Where things are in this face."""
    E = EYE + [q['eyex'], q['eyey'], q['eyez']]; k = .0143 * q['eye']; mz = .0445 + q['mouthz']; nz = .0757 + q['nosez']; ny = .1155 + (q['nose'] - 1) * .02
    return dict(E=E, ball=k, lid=k + .0021, half=.0161 * q['eye'], mz=mz, mw=.0268 * q['mouth'], nz=nz, ny=ny, cz=.012 + q['chinz'])
def eyes_of(q): return [q] * (q['eyes'] == 2) + [dict(q, **m) for m in q['more']]
def lid_lines(q, u):
    a = np.clip(1 - np.abs(u) ** 2.2, 0, 1); o = q['open'] * q['eye']; up = .0041 * o * a ** .75 * (1 - .10 * u) - .0016 * q['hood'] * smooth(u, -.6, 1); lo = -.0039 * o * a ** .85 * (1 + .12 * u); return up, lo
def eye_uv(q, P):
    """Across and up in the space of the eye: 0 in the middle, ±1 in the corners."""
    L = lm(q); d = P - L['E']; t = math.radians(q['tilt']); x = np.arctan2(d[:, 0], np.maximum(d[:, 1], 1e-4)) * L['lid']; x = np.where(d[:, 1] > 0, x, np.sign(d[:, 0]) * .03); return (x * math.cos(t) + d[:, 2] * math.sin(t)) / L['half'], -x * math.sin(t) + d[:, 2] * math.cos(t), d
def face(q):
    c = Clay(); c.soft = .004; e = lambda p, r, k=.02, turn=None, cut=False: c.egg(p, r, k, turn, H, cut); l = lambda p, r, k=.01, cut=False, steps=4: c.line(p, r, k, steps, H, cut); L = lm(q); w = q['wide']; F = q['F']; ag = q['age']; Z = L['mz'] - .0465; mu = (q['muzzle'] - 1) * .012
    # Skull: the same for all, so that hair and hats fit
    e((0, -.012, .128), (.0765, .098, .080)); e((.022, -.030, .140), (.052, .062, .060), .03); e((0, -.010, .100), (.0690, .066, .056), .03); e((0, .030 + q['fore'], .140), (.0630, .0600, .056), .03)
    e((0, .034, .088), (.0590 * w, .057, .060), .03); e((0, .033, .042), (.0450 * w, .053, .044), .03); e((.0435 * (.5 * q['jaw'] + .5 * w), .018, .058), (.0150, .032, .032), .035)
    j = q['jaw']; jz = q['jawz']; c.cone((.0445 * j, .005, .040 + jz), (.0150 * q['chin'], .072 + q['chinf'], L['cz'] - .001), .0125, .0125, .036, H); c.cone((.0560 * (j * .3 + .7), -.002, .088), (.0445 * j, .003, .041 + jz), .0105, .0115, .034, H)
    e((0, .0805 + q['chinf'], L['cz']), (.0175 * q['chin'], .0140, .0140), .016)
    if q['cleft']: e((0, .0965 + q['chinf'], L['cz']), (.0016, .004, .006), .006, cut=True)
    e((.0465 * w, .0515 + .003 * (q['cheek'] - 1), .0835), (.0210 * q['cheek'] ** .5, .0255 * q['cheek'], .0125), .022, (0, 0, 30)); c.cone((.050 * w, .040, .085), (.0615, .002, .093), .0090, .0085, .034, H)
    if q['flesh'] > 0: e((.0375 * w, .0590, .056 - .004 * ag), (.0175 * q['flesh'], .0175 * q['flesh'], .0205), .030)
    e((.0250 * w, .0665, .046), (.0190, .0195, .0250), .024)
    b = q['brow']; bz = q['browz']; l([(.006, .0905, .1205 + bz), (.024, .0912, .1245 + bz), (.044, .0770, .1220 + bz), (.0575, .050, .1110 + bz)], [.0060 * b, .0072 * b, .0060 * b, .0040], .022)
    if q['extra']: q['extra'](c, q, e, l, L)
    # Eyes
    for q_ in eyes_of(q): E = lm(q_)['E']; k = min(q_['eye'], 1) if q['more'] else 1; e((E[0] + .0005, .1020 if not q['more'] else E[1] + .0308 * k, E[2] + .0005), (.0215 * k, .0165 * k, .0140 * k), .013 * k, cut=True) # first all hollows, then the lids
    for q_ in eyes_of(q): lids(c, q_, e, l)
    nose_and_mouth(c, q, e, l, L)
    neck(c, F, q['neck'])
    c.fine = lambda P: detail(q, P - HO, L)
    return c
def crooked(q, P):
    """No face is the same on both sides: for finished points."""
    A = q['crook']; d = P - HO; m = smooth(d[:, 1], .04, .09) * smooth(d[:, 2], .13, .02); d = d + np.stack([A * .0035 * m * (1 + np.sin(d[:, 2] * 60)), 0 * m, A * .012 * d[:, 0] * smooth(d[:, 1], .02, .08)], 1); return (q['warp'](d) if q['warp'] else d) + HO
def lids(c, q, e, l):
    """The lids over an eye, with an opening in them."""
    L = lm(q); E = L['E']; R = L['lid']; ag = q['age']
    e(tuple(E), R, .0035)
    t = q['tilt']; U = np.linspace(-1.02, 1.08, 9); up, lo = lid_lines(q, U); tt = math.radians(t)
    def onball(u, z, r): x = u * L['half']; X = x * math.cos(tt) - z * math.sin(tt); Zz = x * math.sin(tt) + z * math.cos(tt); a = X / R; return (E[0] + math.sin(a) * r * math.sqrt(max(0, 1 - (Zz / R) ** 2)), E[1] + math.cos(a) * r * math.sqrt(max(0, 1 - (Zz / R) ** 2)), E[2] + Zz)
    crease = [onball(u, z + .0030 - .0012 * q['hood'], R * 1.045) for u, z in zip(U, up)]; l(crease, [.0003, .0006, .0008, .0008, .0008, .0008, .0007, .0005, .0003], .0045, True)
    if q['hood'] > .3: l([onball(u, z + .0056, R * 1.10) for u, z in zip(U[3:], up[3:])], .0032, .006)
    if ag > .15: l([onball(u, z - .0048, R * 1.04) for u, z in zip(U[1:-1], lo[1:-1])], .0008 * ag, .006, True)
    if ag > .3: l([onball(u, z - .0085, R * 1.03) for u, z in zip(U[2:-2], lo[2:-2])], .0026 * ag, .005)
    def hole(P):
        u, z, d = eye_uv(q, P); up, lo = lid_lines(q, u); return np.maximum(np.maximum(z - up, lo - z) * .9, np.maximum((np.abs(u) - 1) * L['half'] * (1.2 if q['more'] else .5), np.maximum(L['ball'] - .0016 - np.linalg.norm(d, axis=1), -d[:, 1])))
    c.fn(lambda P: hole(P - HO), HO + E, R + .004, .0012, True)
def nose_and_mouth(c, q, e, l, L):
    """The middle of the face: the nose, and the round ground on which detail() lays the lips."""
    ag = q['age']; Z = L['mz'] - .0465; mu = (q['muzzle'] - 1) * .012; n = q['nose']; nw = q['nosew']; wn = nw ** .72; wr = nw ** .8; nz = L['nz']; ny = L['ny']; br = q['bridge']; h = q['hump']; T = q['nosetop']
    e((0, .0830, .082), (.0180, .0165, .024), .016); y0 = .0868 + (br - 1) * .006; tip = ny - .0010; mid = lambda t: y0 + (tip - y0) * t
    l([(0, y0, T), (0, mid(.26) + h * .6, T + (nz + .0025 - T) * .30), (0, mid(.55) + h, T + (nz + .0025 - T) * .58), (0, mid(.82) + h * .4, T + (nz + .0025 - T) * .82), (0, tip, nz + .0025)], [.0058 * br, .0056 * br, .0060 * br, .0064, .0062 * wr], .013)
    e((.0036 * wn, ny - .0022, nz + .0008), (.0054 * wr, .0058, .0052 * nw ** .3), .008); e((.0122 * wn, ny - .0130, nz - .0030), (.0052 * wr, .0088, .0066 * nw ** .3), .0070 * nw ** .5)
    if n > 1: e((.0072 * wn, ny - .0110, nz + .0030), (.0056 * wr, .0095, .0072), .010); e((.0105 * wn, ny - .0170, nz + .0010), (.0060 * wr, .0090, .0070), .010) # large noses: no gap between the back and the wings
    l([(0, ny - .003, nz - .0044), (0, ny - .010, nz - .0074), (0, ny - .018, nz - .0094)], [.0036, .0036, .0034], .006)
    e((.0064 * wn, ny - .0098, nz - .0088), (.0032 * wr, .0056, .0038), .0018, (12, 0, 18), cut=True); l([(.0150 * wn * (.7 + .3 * wn), ny - .0130, nz + .0045), (.0172 * wn * (.7 + .3 * wn), ny - .0180, nz - .0012), (.0150 * wn * (.7 + .3 * wn), ny - .0210, nz - .0070)], [.0005, .0008, .0005], .0050, True)
    e((0, .0755 + mu, .0505 + Z), (.0335, .0225, .0275), .024)
def lips_at(q, ax):
    """The line between the lips, and how far the red goes up and down, at a distance from the middle."""
    L = lm(q); t = np.clip(ax / L['mw'], 0, 1); g = lambda a, w: np.exp(-((t - a) / w) ** 2); zm = L['mz'] + (.0012 + .0042 * q['smile']) * t ** 2 + .0006 * g(.30, .18) - .0006 * g(0, .12)
    return t, zm, .0066 * q['lipu'] ** .5 * (1 - t ** 2.2) * (1 + .16 * g(.24, .14) - .15 * g(0, .09)), .0082 * q['lipl'] ** .5 * (1 - t ** 2.6)
def mouth_relief(q, ax, z):
    """Lips, corners, the groove below the nose and the folds beside the mouth, as heights."""
    L = lm(q); t, zm, up, dn = lips_at(q, ax); k = np.clip(1 - np.maximum(ax / L['mw'], 0) ** 2.6, 0, 1); round_ = lambda v, m, e: np.where(v < m, .42 + .58 * (1 - (1 - np.clip(v / m, 0, 1)) ** 2.2), e + (1 - e) * (.5 + .5 * np.cos(np.pi * np.clip((v - m) / (1.05 - m), 0, 1))))
    v = (z - zm) / np.maximum(up, 6e-4); u = (zm - z) / np.maximum(dn, 6e-4); o = np.where(z > zm, .0034 * q['lipu'] ** .5 * k * round_(v, .40, .20) * np.exp(-np.maximum(z - zm - up, 0) / .0045), .0037 * q['lipl'] ** .5 * k * round_(u, .45, .0))
    low_ = smooth(ax, L['mw'] * 1.0, L['mw'] * .3); o += -.0017 * low_ * np.exp(-((z - (zm - dn - .0052)) / .0036) ** 2)
    ph = smooth(z, zm + up - .001, zm + up + .002) * smooth(z, L['nz'] - .006, L['nz'] - .011); o += ph * (-.0007 * np.exp(-(ax / .0028) ** 2) + .0004 * np.exp(-((ax - .0050) / .0018) ** 2))
    c = lambda x0, z0, r: np.exp(-((ax - x0) / r) ** 2 - ((z - z0) / r) ** 2); ze = L['mz'] + .0012 + .0042 * q['smile']; o += -.0008 * c(L['mw'] + .0004, ze - .0002, .0032) + .0009 * c(L['mw'] + .0075, ze + .001, .0050)
    nw = q['nosew'] ** .72; Q = np.array([(.0172 * nw, L['nz'] - .001), (.0245, .0625), (max(.0325, L['mw'] + .0045), L['mz'] + .001), (max(.0335, L['mw'] + .005), L['mz'] - .013)]); p = np.stack([ax, z], 1); d = np.full(len(p), 9.); a = q['age']
    for i in range(3): b = Q[i + 1] - Q[i]; s = np.clip((p - Q[i]) @ b / (b @ b), 0, 1); d = np.minimum(d, np.linalg.norm(p - Q[i] - s[:, None] * b, axis=1))
    fade = smooth(z, L['mz'] - .012 * a - .002, L['mz'] + .008); return o - (.0005 + .0017 * a) * np.exp(-(d / (.0036 - .0012 * a)) ** 2) * fade
def detail(q, p, L):
    """Wrinkles, pores and scars, as heights."""
    x, y, z = p.T; ax = np.abs(x); d = np.zeros(len(p)); front = smooth(y, .02, .06); ag = q['age']; m = np.nonzero(y > .0)[0]
    if not len(m): return d
    pp = p[m]; x, y, z, ax, fr = x[m], y[m], z[m], ax[m], front[m]; o = np.zeros(len(m)); n1 = noise(pp * 55, 3)
    o += mouth_relief(q, ax, z) * smooth(y, .045, .062)
    if ag > 0:
        o += -.00075 * ag * smooth(np.sin((z + .0035 * np.cos(ax * 55) + .0012 * n1) * 760), .35, 1) * smooth(z, .130, .142) * smooth(z, .182, .165) * fr * smooth(ax, .055, .03)
        r = np.hypot(ax - .049, (z - L['E'][2]) * 1.0); a = np.arctan2(z - L['E'][2] - .001, ax - .046); o += -.0007 * ag * smooth(np.sin(a * 11 + 1.5), .5, 1) * smooth(ax, .049, .053) * smooth(ax, .066, .058) * smooth(np.abs(a), 1.0, .5)
        o += -.0010 * ag * np.exp(-((ax - .0045 - .02 * (z - .118)) / .0011) ** 2) * smooth(z, .110, .116) * smooth(z, .132, .124)
        o += -.0005 * ag * smooth(np.sin(ax * 900 + n1), .5, 1) * smooth(np.abs(z - L['mz'] - .010), .008, .003) * smooth(ax, .022, .014) * fr * smooth(ag, .5, 1)
        o += .0011 * ag * fbm(pp * [30, 30, 18], 3, 9) * fr
    if q['pock']: o += -.0009 * q['pock'] * smooth(noise(pp * 210, 8), .45, .8) * smooth(noise(pp * 30, 4), -.2, .3) * fr * smooth(z, .10, .08)
    lip = np.exp(-((z - L['mz']) / .008) ** 4) * smooth(ax, L['mw'], L['mw'] * .8) * smooth(y, .080, .088); o += .00016 * np.sin(x * 2600 + 3 * noise(pp * 90, 5)) * lip
    o += .00006 * fbm(pp * 420, 2, 31) * (1 - lip) * fr
    if q['scar']:
        for a, b, w in q['scar']: a, b = np.array(a), np.array(b); t = np.clip(((pp - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1); r = np.linalg.norm(pp - a - t[:, None] * (b - a) + .0008 * np.stack([noise(pp * 130, 12)] * 3, 1), axis=1); o += -.0011 * np.exp(-(r / w) ** 2) + .0006 * np.exp(-((r - 1.7 * w) / (.7 * w)) ** 2)
    d[m] = o; return d

# ---------------------------------------------------------------- the skin of a head: texture coordinates and colors
_ZK, _VK = [-.115, -.022, -.004, .138, .168, .232], [.03, .115, .165, .845, .925, .985]
def head_uv(P, side=None):
    """Front in the middle, the seam at the back. The face gets most of the picture."""
    p = P - HO; r = np.hypot(p[:, 0], p[:, 1] + .004); th = np.arctan2(p[:, 0], p[:, 1] + .004) / math.pi
    if side is not None: th = np.where(np.abs(p[:, 0]) < 1e-5, np.where(p[:, 1] + .004 > 0, 0, side), th)
    u = 1.95 * th / (1 + 13.46 * np.abs(th) ** 4) ** .25; z = p[:, 2] + .5 * np.maximum(r - .0955, 0) - .35 * np.maximum(.085 - r, 0) * smooth(p[:, 2], .02, -.004); return np.stack([.5 + .485 * u, np.interp(z, _ZK, _VK)], 1)
def ao(F, P, N, steps=((.0025, .5), (.007, .35), (.018, .25))):
    a = np.ones(len(P))
    for t, k in steps: a -= .8 * k * np.clip((t - F(P + N * t)) / t, 0, 1)
    return np.clip(a, 0, 1)
def hue(q, P, N, F):
    """Colors on pale skin, linear, to be multiplied with the color of the skin: (n x 3), and roughness."""
    p = P - HO; L = lm(q); x, y, z = p.T; ax = np.abs(x); C = np.ones((len(p), 3)); g = lambda c, r: np.exp(-(((np.stack([ax, y, z], 1) - c) / r) ** 2).sum(1)); mulc = lambda m, c: C.__imul__(1 + m[:, None] * (np.array(c) - 1)); red = q['red']; n = fbm(p * 60, 3, 7)
    C *= (1 + .05 * fbm(p * 24, 3, 2) + .035 * noise(p * 380, 6))[:, None]
    mulc(np.clip(1.25 * red * (g((.040, .070, .070), (.017, .030, .015)) * (.75 + .5 * n)), 0, 1.4), (.99, .72, .68)); mulc(np.clip(red * g((0, .116, L['nz']), (.012, .014, .011)), 0, 1.3), (.98, .74, .70)); mulc(np.clip(red * g((0, .09, L['cz']), (.014, .02, .012)), 0, 1) * .5, (.98, .80, .76))
    
    for q_ in eyes_of(q): E = lm(q_)['E']; mulc(g((E[0], .09, E[2]), (.021, .03, .012)) * .45 * q['shadow'], (.80, .66, .62)); mulc(g((E[0] - .002, .085, E[2] - .0125), (.013, .03, .0045)) * (.25 + .55 * q['age']) * q['shadow'], (.84, .74, .78))
    mulc(smooth(z, .135, .165) * .4, (1.03, 1.0, .96)); mulc(g((.0, .05, -.01), (.05, .05, .02)) * .4, (.93, .86, .84))
    mulc(np.clip(1.6 * g((.0066 * q['nosew'] ** .72, L['ny'] - .0100, L['nz'] - .0078), (.0034 * q['nosew'] ** .5, .0060, .0030)), 0, 1), (.34, .19, .17))
    # Lips
    mw = L['mw']; mz = L['mz']; t = np.clip(ax / mw, 0, 1); s = q['smile'] * .004 * t; t, mz, up, dn = lips_at(q, ax); lip = smooth(z, mz - dn - .0010, mz - dn + .0012) * smooth(z, mz + up + .0008, mz + up - .0008) * smooth(ax, mw * 1.02, mw * .92) * smooth(y, .070, .080)
    lc = np.array([.84, .55, .52]) if q['F'] else np.array([.93, .78, .74]); lc = 1 + (lc - 1) * q['lips']; mulc(lip, lc); mulc(np.exp(-((z - mz) / .0008) ** 2) * smooth(ax, mw * 1.02, mw * .85) * smooth(y, .07, .08) * .85, (.45, .27, .26))
    rough = .56 + .06 * n - .07 * lip - .10 * g((0, .115, .08), (.012, .02, .03)) - .06 * smooth(z, .135, .16)
    if q['stubble']:
        jaw = smooth(z - .62 * np.maximum(ax - .018, 0), .066, .040) * smooth(z, -.034, -.012) * smooth(y, -.012, .012); must = np.exp(-((z - L['mz'] - .0135) / .0065) ** 2) * smooth(ax, .032, .022) * smooth(y, .07, .08); b = np.clip(np.maximum(jaw, must), 0, 1) * (1 - lip) * smooth(np.hypot(ax, z - .064) , .006, .011); grain = .62 + .75 * smooth(noise(p * [900, 900, 520], 21), -.15, .55); mulc(np.clip(b * q['stubble'] * grain, 0, 1), (.52, .50, .52)); rough += .08 * b
    if q['freckles']: mulc(q['freckles'] * smooth(noise(p * 230, 41), .42, .62) * g((.030, .085, .084), (.032, .05, .020)), (.62, .42, .32))
    if q['age'] > .5: mulc((q['age'] - .5) * 1.1 * smooth(noise(p * 95, 43), .40, .58) * smooth(noise(p * 25, 44), -.1, .3), (.72, .56, .46))
    # Edges of the lids, and a soft shade below the brows
    for q_ in eyes_of(q):
        L = lm(q_); u, v, d = eye_uv(q_, np.stack([ax, y, z], 1)); lu, ll = lid_lines(q_, u); near = smooth(np.linalg.norm(d, axis=1), L['lid'] * 1.25, L['lid'] * 1.1) * (d[:, 1] > .002) * smooth(np.abs(u), 1.12, 1.0); rim_ = near * smooth(np.abs(u), 1.0, .72); mulc(rim_ * smooth(v, lu + .0014, lu + .0002) * smooth(v, lu - .0022, lu - .0008) * min(.9, .45 + .35 * q['lash']), (.26, .18, .15)); mulc(rim_ * smooth(v, ll - .0014, ll - .0002) * smooth(v, ll + .002, ll + .0008) * .5, (.62, .40, .37)); mulc(near * smooth(np.abs(u + 1.0), .14, .04) * .5, (.92, .62, .58)); mulc(near * smooth(v, lu, lu - .001) * smooth(v, ll, ll + .001), (.45, .22, .20))
        if q['F']: mulc(near * smooth(v, lu + .0045, lu + .001) * .22, (.70, .56, .55))
    B = brow_line(q); d = np.abs(z - np.interp(ax, B[:, 0], B[:, 2])); w = np.interp(ax, B[:, 0], B[:, 3]); strokes = .6 + .55 * noise(np.stack([ax * 260 + z * 900, z * 260, 0 * z], 1), 51); mulc(np.clip(smooth(d, w * 1.55, w * .55) * strokes * .55, 0, 1) * smooth(ax, B[0, 0] - .003, B[0, 0] + .004) * smooth(ax, B[-1, 0] + .002, B[-1, 0] - .006) * (y > .02) * .75 * min(q['brown'], 1.2), (.42, .30, .24))
    if q['scar']:
        for a, b, w in q['scar']: a, b = np.array(a), np.array(b); tt = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1); r = np.linalg.norm(p - a - tt[:, None] * (b - a), axis=1); mulc(np.exp(-(r / (w * 1.4)) ** 2), (1.05, .74, .70))
    a = ao(F, P, N); C *= (1 - (1 - a)[:, None] * np.array([.62, .78, .82])); C *= np.array(q['tone']); return np.clip(C, .01, 1.35), np.clip(rough, .25, .9)
def brow_line(q):
    """x, y, z and half width of the brow on the right side, from the nose outwards."""
    up, wide = q['browshape']; bz = q['browz'] + q['eyez'] + (.0022 if q['F'] else 0); t = np.linspace(0, 1, 9); x = .0125 + .0415 * t + q['eyex'] * .8; z = .1242 + bz + .0040 * np.sin(np.clip(t * 1.6, 0, 1.6)) - .0062 * np.maximum(t - .60, 0) / .40 + up * (t - .35) * .006; w = (.0033 if not q['F'] else .0024) * wide * np.interp(t, [0, .12, .5, 1], [.55, 1, .85, .18]); return np.stack([x, 0 * x + .09, z, w], 1)
