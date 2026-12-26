"""People: skeletons, cut like bodies into BodyTorso, BodyArms, BodyLegs and BodyFeet, with both kinds of hands. bl.sh People_Bones.py [1] [2]
2 has lost a few ribs and has lain in the earth for longer."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleBody import *

SPINE = np.array([(-.045, .95), (-.024, 1.06), (-.040, 1.18), (-.066, 1.30), (-.062, 1.40), (-.030, 1.50)]) # y, z
def back(z): return np.interp(z, SPINE[:, 1], SPINE[:, 0])
def torso(n):
    c = Clay()
    for i, z in enumerate(np.linspace(1.005, 1.492, 19)): # vertebrae: each a drum with a thorn behind and wings beside it
        r = np.interp(z, [1., 1.25, 1.5], [.023, .018, .0135]); y = back(z); c.egg((0, y, z), (r, r * .85, .0125), .004); c.cone((0, y - r * .6, z), (0, y - r * 2.0, z - .014), .0055, .0035, .006); c.cone((.004, y - r * .5, z), (r * 1.55, y - r * 1.0, z + .002), .0045, .0032, .005)
    wide = [.070, .104, .124, .136, .143, .146, .144, .137, .122, .098]
    for i, a in enumerate(wide):
        if n == 2 and i in (4,): continue
        z = 1.432 - .0265 * i; y = back(z); drop = .040 + .0085 * i; deep = .070 + .0035 * min(i, 6)
        P = [(.012, y - .004, z), (a * .55, y - .034, z - .002), (a * .96, y + .024, z - drop * .35), (a, y + .078, z - drop * .72), (a * .78, deep - .008, z - drop)]
        if i < 7: P.append((.014, deep + .008 - .004 * i, 1.408 - .0205 * i))
        elif i == 7: P.append((a * .45, deep - .004, z - drop + .020))
        else: P = P[:4 if i == 8 else 3]
        if n == 2 and i in (2, 6): P = P[:4]
        c.line(P, [.0062] * 3 + [.0056] * (len(P) - 3), .006, 5)
    c.cone((0, .078, 1.402), (0, .082, 1.275), .0135, .0105, .010, flat=((0, 1, 0), .5)); c.egg((0, .074, 1.413), (.024, .008, .014), .008); c.cone((0, .080, 1.27), (0, .078, 1.245), .006, .003, .006) # breastbone
    c.line([(.016, .076, 1.420), (.070, .066, 1.432), (.125, .030, 1.446), (.172, .002, 1.444)], [.0085, .0062, .0066, .0085], .006) # collarbone
    c.egg((.098, -.092, 1.352), (.044, .0065, .066), .006, turn=(-8, 14, 22)); c.line([(.062, -.103, 1.398), (.115, -.086, 1.424), (.172, -.030, 1.446)], [.006, .0078, .0095], .008); c.egg((.160, -.022, 1.418), (.014, .016, .020), .010) # shoulder blade
    c.egg((0, -.056, .965), (.036, .015, .052), .010, turn=(-14, 0, 0)); c.cone((0, -.072, .925), (0, -.066, .895), .010, .004, .008) # sacrum
    c.egg((.092, -.020, 1.000), (.050, .0105, .052), .010, turn=(4, 24, -46)); c.line([(.045, -.062, 1.018), (.088, -.050, 1.046), (.126, .000, 1.036), (.128, .032, 1.000)], [.009, .0085, .0085, .0095], .008) # hip bones
    c.line([(.112, .018, .965), (.100, .010, .930), (.055, .046, .912), (.004, .058, .905)], [.012, .019, .0095, .0125], .010); c.line([(.098, -.014, .925), (.068, -.030, .868), (.040, .010, .868), (.012, .050, .895)], [.015, .0125, .0085, .0085], .008); c.line([(.040, -.055, .965), (.078, -.034, .955), (.100, -.004, .940)], [.012, .0115, .015], .010)
    return c
def arms():
    c = Clay(); s, e = 'shoulder.r', 'elbow.r'
    c.egg((-.006, 0, .002), (.0235, .0225, .0225), .01, frame=s); c.egg((.012, .004, -.016), (.014, .015, .018), .01, frame=s); c.line([(.006, 0, -.02), (.004, .001, -.14), (0, .003, -.262)], [.0145, .0108, .0125], .012, frame=s); c.egg((0, .002, -.279), (.029, .0125, .0145), .010, frame=s)
    c.line([(-.013, -.017, .016), (-.012, -.006, -.05), (-.013, -.003, -.15), (-.014, -.002, -.240)], [.0125, .0088, .0068, .0070], .006, frame=e); c.egg((.012, .002, -.012), (.0125, .0125, .008), .004, frame=e); c.line([(.012, .002, -.012), (.014, .004, -.10), (.008, .006, -.19), (.004, .005, -.246)], [.0078, .0070, .0080, .0130], .004, frame=e)
    return c
def legs():
    c = Clay(); t, k = 'thigh.r', 'knee.r'
    c.egg((-.004, .004, .004), .0235, .004, frame=t); c.cone((-.002, .003, .002), (.030, -.004, -.026), .0135, .0165, .010, t); c.egg((.036, -.006, -.018), (.016, .019, .024), .010, frame=t); c.line([(.030, -.004, -.04), (.018, .010, -.20), (.004, .004, -.385)], [.0175, .0140, .0170], .012, frame=t); c.egg((.017, -.002, -.408), (.018, .027, .021), .012, frame=t); c.egg((-.016, -.002, -.410), (.018, .027, .021), .012, frame=t)
    c.egg((0, .036, .004), (.0195, .0085, .021), .003, frame=k); c.egg((0, -.001, -.022), (.036, .024, .0135), .008, frame=k); c.line([(-.002, .004, -.03), (-.004, .012, -.09), (-.004, .006, -.22), (-.003, 0, -.372)], [.0230, .0165, .0125, .0145], .012, frame=k); c.egg((-.012, .002, -.388), (.014, .017, .016), .008, frame=k); c.line([(.028, -.012, -.035), (.025, -.010, -.20), (.020, -.004, -.392)], [.0090, .0058, .0090], .003, frame=k)
    return c
def feet():
    c = Clay(); f = 'ankle.r'; c.egg((0, .004, -.014), (.019, .026, .015), .008, frame=f); c.line([(0, -.012, -.030), (.002, -.038, -.050), (.002, -.052, -.060)], [.014, .0165, .0150], .010, frame=f); c.egg((-.006, .034, -.034), (.022, .020, .014), .010, frame=f); c.egg((.012, .030, -.044), (.015, .022, .012), .010, frame=f)
    for i, (x, l) in enumerate(((-.026, 1.0), (-.010, 1.06), (.004, 1.0), (.017, .92), (.030, .82))):
        r = (.0095, .0065, .0062, .0060, .0062)[i]; a = np.array([x * .62, .050, -.040 - .004 * abs(i - 1)]); b = np.array([x * 1.05, .050 + .062 * l, -.066]); d = np.array([x * 1.12, .050 + .092 * l, -.064]); g = np.array([x * 1.15, .050 + .118 * l, -.072])
        c.line([a, (a + b) / 2 + [0, 0, .004], b], [r, r * .72, r * 1.05], .004, frame=f); c.cone(b + [0, .006, .001], d, r * .85, r * .72, .002, f); c.cone(d + [0, .003, 0], g, r * .78, r * .5, .002, f)
    return c
def hand_bones(pose_):
    w = 'wrist.r'; c = Clay(sym=False)
    for p in ((0, .012, -.006), (0, -.004, -.008), (.001, -.016, -.010), (0, .018, -.021), (.001, .004, -.022), (.001, -.010, -.022), (0, -.021, -.021)): c.egg(p, (.0085, .0082, .0082), .003, frame=w)
    for i, (y, z, l, r) in enumerate(((.0315, -.0865, .94, .0060), (.0105, -.0905, 1.04, .0062), (-.0105, -.0880, .97, .0059), (-.0300, -.0810, .78, .0053))):
        turn = {'Fist': (82, 95, 62), 'Open': (14 + 4 * i, 22 + 5 * i, 16)}[pose_]; spread = {'Fist': 0., 'Open': (.10, .03, -.04, -.12)[i]}[pose_]; f = 0.; P = [np.array((.003, y, z))]
        c.line([(0, y * .55, -.028), (.004, y * .8, -.055), P[0]], [r * 1.1, r * .72, r * 1.15], .003, frame=w)
        for ang, L in zip(turn, (.047 * l, .030 * l, .022 * l)): f += math.radians(ang); v = np.array([-math.sin(f), spread * math.cos(min(f, 1.5)), -math.cos(f)]); P.append(P[-1] + v * L)
        for k in range(3): a, b = P[k], P[k + 1]; m = (a + b) / 2; c.line([a + (b - a) * .10, m, b], [r * (1.05 - .15 * k), r * (.68 - .1 * k), r * (.95 - .17 * k)], .0015, frame=w)
    T = [np.array(p) for p in (((-.008, .026, -.022), (-.026, .046, -.050), (-.045, .036, -.077), (-.052, .016, -.092)) if pose_ == 'Fist' else ((-.007, .026, -.020), (-.014, .049, -.052), (-.020, .056, -.085), (-.027, .055, -.110)))]
    for a, b, r in zip(T, T[1:], (.0068, .0060, .0052)): c.line([a + (b - a) * .08, (a + b) / 2, b], [r, r * .72, r * .95], .0015, frame=w)
    return c
def make(name, c, n, triangles, h, only, lo=(-.75, -.22, -.02), hi=(.75, .26, 1.56)):
    c.fine = lambda P: .0007 * fbm(P * 60, 3, n) + (.0010 * smooth(noise(P * 45, 7), .35, .7) if n == 2 else 0)
    high = surface(c, lo, hi, h); o = low(high, triangles, sym=c.sym, name=name); bpy.data.objects.remove(high); return finish(o, c, n, only)
def finish(o, c, n, only):
    P = co(o); N = c.grad(P, .0015); deep = np.clip(sum(np.maximum(r - c(P + N * r), 0) / r * k for r, k in ((.006, .6), (.018, .5))), 0, 1); C = np.ones((len(P), 3)) * (1 - .55 * deep[:, None])
    earth = np.clip(deep * (.7 if n == 1 else 1.2) + smooth(noise(P * 22, n), .1, .8) * (.35 if n == 1 else .75), 0, 1)[:, None]; C *= 1 - earth * (1 - np.array((.74, .60, .42) if n == 1 else (.55, .47, .33))); paint(o, C)
    o.data.materials.clear(); o.data.materials.append(mat('Bone')); wrap_uv(o); W = weigh(P, only); H = np.zeros_like(W); H[np.arange(len(W)), W.argmax(1)] = 1; skin(o, W=H if 'chest' not in only else W, soften_=0 if 'chest' not in only else 2); return o
def bones(n):
    reset(); sides = lambda *names: [f'{a}.{s}' for a in names for s in 'lr']
    objs = [make('BodyTorso', torso(n), n, 6000, .0034, ['hips', 'spine', 'chest']), make('BodyArms', arms(), n, 1300, .0034, sides('shoulder', 'elbow')), make('BodyLegs', legs(), n, 1500, .0036, sides('thigh', 'knee')), make('BodyFeet', feet(), n, 1500, .0026, sides('ankle'), hi=(.75, .26, .16))]
    o_, r = FRAME['wrist.r']
    for p in ('Fist', 'Open'):
        c = hand_bones(p); c.fine = None; L = lambda P: c(o_ + P @ r.T); q = surface(L, (-.09, -.07, -.21), (.05, .10, .065), .0019); put(q, at('wrist.r', co(q))); l = low(q, 1500, name='Right'); bpy.data.objects.remove(q); set_normals(l, c.grad(co(l), .0010)); finish(l, c, n, ['wrist.r'])
        m = copy(l); C = co(m); C[:, 0] *= -1; put(m, C); m.data.flip_normals(); set_normals(m, c.grad(co(l), .0010) * [-1, 1, 1]); skin(m, W=np.eye(17)[[JOINTS.index('wrist.l')] * len(C)], soften_=0); objs.append(join([l, m], 'Bones' + p))
    ship(f'BodyBones_{n}', objs, floor=.55, reach=.05)
if __name__ == '__main__':
    for a in ARGS or ['1', '2']: bones(int(a))
