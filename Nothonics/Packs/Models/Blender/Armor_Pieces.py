"""People: helmets, gloves, plates for arms and legs, boots and cloaks by their names, each in one version: bl.sh Armor_Pieces.py Morion …
What the older scripts have in a version that is the thing itself (a barbute is Sallet_1) is not made again."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ArmorKit import *
import People_Helmets as H, People_Wear as Q
from People_Helmets import *
from People_Hats import SK, on_head, hood_weights
from People_Wear import last, sole, LEGBOX, cuff_fold, glove_weights
from ArmorKit import front, collar, rows, plate # of the two scripts that have these words, the garments' are meant here
PIECES = {}
def piece(f): PIECES[f.__name__] = f; return f

# ---------------------------------------------------------------- helmets
@piece
def Coif(): # a hood of mail alone
    g = .013; prof = [(g + .060, -.070), (g + .044, -.046), (g + .016, -.010), (g + .005, .040), (g + .001, .090)] + skull(.135, g, .089); o = trim_to(spun(prof, 'People_Mail', name='mail'), by_angle([0, 34, 50, 60, 66, 180], [.158, .152, .124, .040, -.2, -.2]), lambda R: z_(R) + .064 - .008 * np.cos(np.radians(th(R)) * 9)); o = [wrap_uv(rim(o, .003, .012, N=nrm(o)))]
    e = [HO + [(RX + g + .004) * math.sin(a), CY + (RY + g + .004) * math.cos(a), z] for a, z in zip(np.radians([-60, -50, -34, -17, 0, 17, 34, 50, 60]), [.040, .124, .152, .157, .158, .157, .152, .124, .040])]; o.append(tube([list(v) for v in curve(e, 3)], .0036, 5, 'Leather', 'edge')); ship_helm('Coif_1', o, W=hood_weights)
@piece
def Morion(): # a high comb and a brim that rises like a boat's bow at both ends
    g = .022; z0 = .152; bowl = dome(z0 + .008, .258, g, 1.7, 1.9); brim = [(g - .006, z0 - .004), (g + .030, z0 - .010), (g + .054, z0 - .010), (g + .057, z0 - .006), (g + .054, z0 - .003), (g + .030, z0 - .003), (g + .004, z0 + .001)]; lift = lambda a, i, P: P + (np.stack([-np.sin(a) * .022 * np.abs(np.sin(a)) * (i in (2, 3, 4)), np.cos(a) * .018 * np.abs(np.cos(a)) ** 4 * (i in (2, 3, 4)), (.050 * np.abs(np.cos(a)) ** 3 - .010) * (.4 if i in (1, 5) else 1 if i in (2, 3, 4) else 0)], 1) if len(P) > 1 else 0)
    s = spun(brim + bowl, 'Steel', after(lift, uneven(.0008, 31))); e = co(s)[3 * len(ANG):4 * len(ANG)]; o = [finer_uv(worn(wrap_uv(soften(s, 50)), 31), 2.5), tube([list(q) for q in e], .0034, 5, 'Brass', 'edge', closed=True)]; P, N = over(bowl, z0 + .02, z0 + .02); t = np.linspace(0, 1, len(P)); h = .062 * np.sin(np.pi * t) ** .75; top = P + N * h[:, None]
    V = np.concatenate([P + [d, 0, 0] for d in (-.0065, .0065)] + [top + [d, 0, 0] for d in (-.0022, .0022)]); n = len(P); F = [t for a, b in ((0, 2), (2, 3), (3, 1)) for i in range(n - 1) for t in ((a * n + i, a * n + i + 1, b * n + i + 1), (a * n + i, b * n + i + 1, b * n + i))]; c = build('comb', V, np.array(F), 'Steel'); outward(c); o += [finer_uv(wrap_uv(soften(c, 40)), 2.5), tube([list(q) for q in top], .0036, 5, 'Brass', 'edge')]
    o += rivets(bowl, z0 + .016, 14, 'Brass', .0040, .0030) + [hoop(z0 + .004, .012, g + .0006, 'Brass')] + chin_strap('Leather', z0 - .006, .012, x=RX + g - .008); ship_helm('Morion_1', o, ears='keep', hair='flat')
def outward(o):
    act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT'); return o
@piece
def Burgonet(): # a peak over the eyes, a ridge like a cock's comb, cheeks and a tail of plates
    prof = skull(.146, low=LOW); o = sheet(spun(prof, 'Steel', after(ridge(.020, .10, .15), uneven(seed=33))), [BACK], edge='Brass', wear=33); a = np.radians(np.linspace(-58, 58, 13)); k = np.cos(a * 1.35) ** .8; I = HO + np.stack([(RX + G) * np.sin(a), CY + (RY + G) * np.cos(a), np.full(13, .1385)], 1); E = I + np.stack([np.sin(a) * .010 * k, .052 * k, -.006 * k], 1)
    V = np.concatenate([I, (I + E) / 2 + [0, 0, .004], E, E - [0, 0, .003], I - [0, 0, .003]]); F = [t for r in range(4) for i in range(12) for t in ((r * 13 + i, r * 13 + i + 1, (r + 1) * 13 + i + 1), (r * 13 + i, (r + 1) * 13 + i + 1, (r + 1) * 13 + i))]; p = outward(build('peak', V, np.array(F), 'Steel')); o += [finer_uv(wrap_uv(soften(p, 50)), 2.5), tube([list(q) for q in E], .0030, 5, 'Brass', 'edge')]
    o += rivets(prof, .1445, 14, 'Brass', .0034, .0036) + cheeks('Steel', edge='Brass', wear=34, a0=34., low=.006) + lames('Steel', ((.112, .078), (.086, .052), (.060, .026)), flare=.013, edge='Brass', wear=35) + chin_strap(top=.05, wide=.010); ship_helm('Burgonet_1', o)
# The closed ones: one wall around the head, as GreatHelm's, but shaped like the head in it
WALL = [(G + .016, G + .018, -.040), (G + .010, G + .012, -.018), (G + .006, G + .010, .002), (G + .005, G + .012, .024), (G + .005, G + .014, .046), (G + .005, G + .014, .066), (G + .005, G + .012, .0995), (G + .005, G + .012, .106), (G + .005, G + .012, .1125)]
def closed_(name, wob, mat_='Steel', edge=None, slit_=(.106, .0065, .058, .008), breath=None, seed=40, top=None, extra=lambda prof: [], low_=-.088):
    prof = WALL + (top or [(q[0] + .003, q[0] + .006, q[-1]) if q[0] > -5 else q for q in three(skull(.135, G, .096, 7))]); o = sheet(spun(prof, mat_, after(wob, uneven(.0007, seed))), [lambda R: eye_slit(R, *slit_)] + (breath or []), .0032, .0035, .012, edge, wear=seed); o += extra(prof) + [dark(G - .010, G - .004, .010, .130)]; soft = [H.collar(.010, -.024, low_)]; ship_helm(name, o + soft, soft=soft, hidesFace=True)
def snout(k, z=.050, wide=.45, high=.050, pow_=2.): return lambda a, i, P: P + np.stack([0 * a, k * np.exp(-np.abs(np.sin(a) / wide) ** pow_) * (np.cos(a) > 0) * np.exp(-((P[:, 2] - z) / high) ** 2), 0 * a], 1) if len(P) > 1 else P
XW = lambda a: (RX + G + .005) * math.sin(math.radians(a))
def pivots(z=.118, mat_='Brass', out=.007, r=.0115): return [nail(tuple(HO + [s * (RX + G + out), .010, z]), (s, 0, 0), r, mat_) for s in (-1, 1)]
@piece
def Armet(): # smooth, closed at the chin, its small visor like a sparrow's beak, a disc behind
    def more(prof):
        o = pivots() + [arc(G + .005, G + .012, z, -78, 78, .009, 'Steel', 13, .0012, lift=lambda a: .034 * np.exp(-np.abs(np.sin(a) / .30) ** 1.4) * (np.cos(a) > 0) * math.exp(-((z - .062) / .040) ** 2)) for z in (.1225, .024)]; P, N = at_(prof, math.pi); i = np.argmin(np.abs(P[:, 2] - HO[2] - .060)); p = P[i]; o += [tube([list(p), list(p + [0, -.045, .004])], .005, 6, 'Steel', 'stem'), place(lathe([(0, .004), (.030, .003), (.033, 0), (0, -.003)], 18, turn=(90, 0, 0), mat='Steel', name='disc'), tuple(p + [0, -.047, .004]))]; return o + [strip(prof, 0, .012, 'Steel', .0010, .0045, lo=.135, across=True)]
    closed_('Armet_1', after(snout(.034, .062, .30, .040, 1.4), ridge(.003)), seed=41, extra=more)
@piece
def CloseHelm(): # a visor with a sharp keel, many slots to breathe, brass at every edge, a flared collar of plate
    br = [H.holes([(XW(a), z) for a in (14, 24, 34, 44) for z in (.024, .046)], .0070, .0130, .62)]
    def more(prof): return pivots(r=.013) + [arc(G + .005, G + .012, z, -86, 86, .010, 'Brass', 13, .0014, lift=lambda a: .024 * np.exp(-np.abs(np.sin(a) / .55) ** 1.1) * (np.cos(a) > 0) * math.exp(-((z - .055) / .055) ** 2)) for z in (.1235, .006)] + rivets(prof, .150, 14, 'Brass', .0034, .0030) + rivets(prof, -.030, 14, 'Brass', .0036, .0030) + [strip(prof, 0, .010, 'Brass', .0010, .0050, lo=.135)]
    closed_('CloseHelm_1', after(snout(.024, .055, .55, .055, 1.1), ridge(.006, .06)), edge='Brass', breath=br, seed=42, extra=more)
@piece
def VisoredHelm(): # an open bowl with a flat visor on hinges, barred for the breath, and a plume
    br = [H.holes([(XW(a), z) for a in (8, 20, 32, 44) for z in (.034, .056)], .0055, .0150, .70)]
    def more(prof):
        P, N = at_(prof, math.pi); p = P[np.argmin(np.abs(P[:, 2] - HO[2] - .200))]; pl = [tube([list(p - [0, 0, .006]), list(p + [0, -.006, .024])], [.0080, .0065], 6, 'Brass', 'holder')] + [turned_about(plume(p + [0, -.005, .020], d, l, 'Feathers@trim', .050, b), p + [0, -.005, .020], d, q) for d, l, b in (((.0, -.45, 1.), .20, -.46), ((-.30, -.65, 1.), .16, -.34), ((.30, -.65, 1.), .16, .34)) for q in (0, 90)]
        v = spun([(G + .007, G + .015, .008), (G + .008, G + .019, .040), (G + .008, G + .019, .080), (G + .008, G + .018, .0985)], 'Steel', None, 'visor', np.radians(np.arange(-74, 74.1, 6))); return pivots(.106, 'Brass', .009, .0125) + [hoop(.1300, .016, G + .0066, 'Brass', .003)] + rivets(prof, .1465, 14, 'Steel', .0034, .0050) + [arc(G + .008, G + .0185, z, -74, 74, .009, 'Brass', 13, .001) for z in (.0145, .092)] + [arc(G + .006, G + .014, .118, -60, 60, .010, 'Steel', 11, .001)] + pl
    closed_('VisoredHelm_1', ridge(.004), breath=br, seed=43, extra=more)
@piece
def PigFacedBascinet(): # pointed, its visor round and blunt like a snout, holed on both sides
    prof = dome(.140, .266, G + .002, 1.5, 1.8, 7, low=[(G - .002, .034), (G, .060), (G + .002, .100), (G + .002, .122)]); o = sheet(spun(prof, 'Iron', after(ridge(.003), leaning(.026), uneven(seed=44))), [lambda R: H.front(R, (x_(R) / .066) ** 2 + ((z_(R) - .072) / .070) ** 2 - 1), by_angle([0, 180], [.038, .042])], .003, depth=.012, edge='Brass', wear=44, much=.08) + visor('Iron', y0=.040, tip=(.158, .060), rx=.088, rz=.074, zc=.082, e=4.2, f=.62, edge='Brass', wear=45)
    o += [nail(tuple(HO + [s * (RX + G + .0045), .026, .108]), (s, 0, 0), .0125, 'Brass') for s in (-1, 1)] + rivets(prof, .050, 14, 'Brass', .0036, .0030, skip=lambda d: d < 50) + [aventail(G + .002, .050, -.100, 0, 9, 1.25), dark(G - .016, G - .010, .020, .140, 50)]; ship_helm('PigFacedBascinet_1', o, W=hood_weights, hidesFace=True)
@piece
def OpenFaceHelm(): # a deep bowl down to the jaw with the whole face free, a band of brass around it
    prof = skull(.146, low=[(G + .004, .004), (G + .004, .030), (G + .003, .060), (G + .003, .092), (G + .001, .120)]); face = lambda R: H.front(R, (np.abs(x_(R) / .062) ** 2.6 + np.abs((z_(R) - .058) / .080) ** 2.6) - 1); o = sheet(spun(prof, 'Steel', after(ridge(.004), uneven(seed=46))), [face, by_angle([0, 50, 100, 180], [.004, .004, .016, .028])], .0036, edge='Brass', wear=46); o += rivets(prof, .150, 16, 'Brass', .0036, .0032) + [strip(prof, 0, .014, 'Brass', lo=.150, thick=.0034)] + chin_strap(top=.030, wide=.011); ship_helm('OpenFaceHelm_1', o)

# ---------------------------------------------------------------- hands and arms
ARMBOX = ((.16, -.14, 1.0), (.70, .14, 1.50))
@piece
def Rerebraces(): # plates for the upper arm
    reset(701); B = body('M', feet=False); F = lambda P: B(fold(P)) - .026; u = lambda R: into(SR, R); o = plate(F, ARMBOX, [lambda R: -.075 - u(R)[:, 2] + .015 * np.cos(u(R)[:, 1] * 30), lambda R: u(R)[:, 2] + .222, lambda R: u(R)[:, 0] + .028], .006, 700, 'Steel', .0034, thick=.0035) + plate(lambda P: F(P) - .0045, ARMBOX, [lambda R: -.105 - u(R)[:, 2], lambda R: u(R)[:, 2] + .150, lambda R: u(R)[:, 0] + .010], .006, 260, 'Steel', .0024, thick=.003)
    for z in (-.10, -.195): o += strap_round(lambda P: B(fold(P)) - .021, SR, z, .018, material='Leather', r=.09, angle=265, metal='Brass')
    o += [nail(*stud(lambda P: F(P) - .003, at(SR, (.10, y, z))), .006, 'Brass') for y in (-.04, .04) for z in (-.128, -.205)]; ship('Rerebraces_1', [paired(o, 'Bracers', rigid='shoulder')], budget=1800, floor=.42, reach=.06); note('Rerebraces_1', hides=[])
@piece
def Couters(): # cups for the elbows, with a wing on the outside
    reset(702); B = body('M', feet=False); e = lambda R: into(ER, R); c = Clay(); c.egg((.004, -.014, .002), (.060, .062, .066), .012, frame=ER); c.cone((.0, -.085, .0), (.0, -.070, .0), .004, .018, .02, ER); G_ = lambda P: smin(B(fold(P)) - .024, c(fold(P)), .014); o = plate(G_, ARMBOX, [lambda R: .066 - .3 * np.abs(e(R)[:, 0]) - e(R)[:, 2], lambda R: e(R)[:, 2] + .064 - .3 * np.abs(e(R)[:, 0]), lambda R: np.maximum(-e(R)[:, 1] + .004, e(R)[:, 0] - .02)], .005, 760, 'Steel', .0034, thick=.0035)
    w = lathe([(0, .012), (.024, .010), (.046, .004), (.052, 0), (.050, -.003)], 9, mat='Steel', name='wing'); w.data.transform(Matrix.Translation(Vector(at(ER, (.070, .004, 0)))) @ Vector((0, 0, 1)).rotation_difference(Vector(FRAME[ER][1] @ np.array([1., .15, 0]))).to_matrix().to_4x4()); o += [w, nail(tuple(at(ER, (.082, .004, 0))), tuple(FRAME[ER][1] @ np.array([1., 0, 0])), .009, 'Brass')]
    for z in (-.050, .050): o += strap_round(lambda P: B(fold(P)) - .019, ER, z, .016, material='Leather', r=.08, angle=85, metal='Brass')
    ship('Couters_1', [paired(o, 'Bracers', rigid='elbow')], budget=1800, floor=.42, reach=.06); note('Couters_1', hides=[])
def glove(name, seed, m, shape, cuff_, tris=1050, tint=None):
    """Hands in both poses with what shape(o, pose, h, w, e) adds to them."""
    reset(seed); e = lambda R: into('elbow.r', R); w = lambda R: into('wrist.r', R); out = []
    for ps in ('Fist', 'Open'):
        h = hand(ps); fr, r = FRAME['wrist.r']; F = lambda P: h(P) - .0036; box = ((-.10, -.08, -.22), (.06, .11, .075)); x = surface(lambda P: F(fr + P @ r.T) - .0004 * fbm(P * 60, 2, 3), *box, .0024); put(x, at('wrist.r', co(x))); x = trim_to(x, lambda R: .02 - w(R)[:, 2]); l = low(x, tris, name='glove'); bpy.data.objects.remove(x); set_normals(l, Clay.grad(F, co(l), .0014)); l.data.materials.append(mat(m)); out.append(paired([wrap_uv(l)] + shape(ps, h, w, e) + cuff_(e), 'Gauntlets' + ps, glove_weights))
    ship(name, out, budget=4000, floor=.42, reach=.05); note(name, hides=['BodyHands'], poses=['GauntletsFist', 'GauntletsOpen'])
CUFFBOX = ((.36, -.13, 1.02), (.72, .12, 1.34))
def cone_(up): return lambda P: np.linalg.norm(into('elbow.r', P)[:, :2] * [1, .92], axis=1) - np.interp(into('elbow.r', P)[:, 2], [-.27, -.225, -.12, -.06], [.0305, .0335, .0480 + up, .0560 + up])
def hand_box(): c = at('wrist.r', (0, 0, -.06)); return c - .13, c + .13
def finger_plates(ps, m, segs, w=1.25, knuckles='Steel'):
    o = []
    for i, (y, z, l_, r_) in enumerate(((.0315, -.0865, .94, .0100), (.0105, -.0905, 1.04, .0104), (-.0105, -.0880, .97, .0098), (-.0300, -.0810, .78, .0088))):
        f = math.radians((82, 14 + 4 * i)[ps == 'Open']); d = np.array([-math.sin(f), 0 if ps == 'Fist' else (.10, .03, -.04, -.12)[i], -math.cos(f)]); up = np.array([math.cos(f), 0, -math.sin(f)]); p0 = np.array((.003, y, z)); L_ = .047 * l_
        for k, (a, b) in enumerate(segs):
            V = np.array([list(at('wrist.r', p0 + d * L_ * u + up * (r_ + .0062 + .0012 * (k % 2)) * math.cos(v) + np.array([0, 1, 0]) * (r_ + .0055) * math.sin(v))) for u in (a, b) for v in np.linspace(-w, w, 6)]); T = [t for j in range(5) for t in ((j, j + 1, 6 + j + 1), (j, 6 + j + 1, 6 + j))]; pl = build('finger', V, np.array(T), m)
            if pl.data.polygons[5].normal @ Vector(FRAME['wrist.r'][1] @ up) < 0: pl.data.flip_normals()
            o.append(wrap_uv(rim(pl, .002, .02)))
        if knuckles: o.append(nail(tuple(at('wrist.r', p0 + [.0115, 0, .001])), tuple(FRAME['wrist.r'][1] @ np.array([1., 0, 0])), .0090, knuckles))
    return o
@piece
def MittenGauntlets(): # one shell over all fingers, in broad lames
    def shape(ps, h, w, e):
        o = []; m = Clay(sym=False); f = math.radians(82 if ps == 'Fist' else 20); d = np.array([-math.sin(f), 0, -math.cos(f)]); up = np.array([math.cos(f), 0, -math.sin(f)]); bx = hand_box(); back = lambda P: h(P) - .0095
        for i, (a, b) in enumerate(((.006, -.034), (-.028, -.060), (-.054, -.088))): o += plate(lambda P, i=i: back(P) + .0012 * i, bx, [lambda R, a=a: a - w(R)[:, 2], lambda R, b=b: w(R)[:, 2] - b, lambda R: w(R)[:, 0] - .002, lambda R: .046 - np.abs(w(R)[:, 1] + .001)], .004, 200, 'Steel', .0018, thick=.0025, depth=.01)
        for k, (a, b) in enumerate(((-.05, .38), (.30, .70), (.62, 1.08))):
            V = np.array([list(at('wrist.r', np.array([.003, y, -.086 - .006 * (1 - (y / .045) ** 2)]) + d * .050 * u + up * (.0195 + .0015 * (k % 2)) * (1 - .35 * abs(y / .046) ** 4))) for u in (a, (a + b) / 2, b) for y in np.linspace(-.045, .045, 8)]); T = [t for i in range(2) for j in range(7) for t in ((i * 8 + j, i * 8 + j + 1, i * 8 + 9 + j), (i * 8 + j, i * 8 + 9 + j, i * 8 + 8 + j))]; pl = build('mitten', V, np.array(T), 'Steel')
            if pl.data.polygons[9].normal @ Vector(FRAME['wrist.r'][1] @ up) < 0: pl.data.flip_normals()
            o.append(wrap_uv(rim(pl, .003, .03)))
        return o
    glove('MittenGauntlets_1', 711, 'LeatherDark', shape, lambda e: plate(cone_(.014), CUFFBOX, [lambda R: -.085 + .03 * e(R)[:, 0] / .05 - e(R)[:, 2], lambda R: e(R)[:, 2] + .240], .006, 620, 'Steel', .0036, depth=.09) + plate(lambda P: cone_(.014)(P) - .004, CUFFBOX, [lambda R: -.205 - e(R)[:, 2], lambda R: e(R)[:, 2] + .236], .006, 200, 'Steel', .0024))
@piece
def FingeredGauntlets(): # each finger in small lames, brass knuckles, a slender cuff
    glove('FingeredGauntlets_1', 712, 'LeatherPale', lambda ps, h, w, e: finger_plates(ps, 'Steel', ((.02, .36), (.32, .66), (.62, 1.0)), knuckles='Brass') + [q for i, (a, b) in enumerate(((.004, -.022), (-.018, -.042), (-.038, -.062), (-.058, -.086))) for q in plate(lambda P, i=i: h(P) - .0085 + .0010 * i, hand_box(), [lambda R, a=a: a - w(R)[:, 2], lambda R, b=b: w(R)[:, 2] - b, lambda R: w(R)[:, 0] - .004, lambda R: .043 - np.abs(w(R)[:, 1] + .001)], .004, 170, 'Steel', .0014, thick=.002, depth=.01)], lambda e: plate(cone_(.0), CUFFBOX, [lambda R: -.125 + .03 * np.cos(np.arctan2(e(R)[:, 1], e(R)[:, 0])) - e(R)[:, 2], lambda R: e(R)[:, 2] + .242], .006, 560, 'Steel', .0034, bead_mat='Brass', depth=.09))
@piece
def FurLinedGloves(): # soft leather, thick fur at the wrist
    def cuff_(e):
        F = lambda P: cone_(.012)(P) - .006 - .006 * fbm(P * [80, 80, 60], 3, 5); q = shell(F, CUFFBOX, [lambda R: -.165 + .010 * noise(R * 60, 2) - e(R)[:, 2], lambda R: e(R)[:, 2] + .250 + .010 * noise(R * 60, 4)], .006, 620, 'FurBrown', 'fur', .008, .03); a = np.linspace(0, math.tau, 18, endpoint=False); R = np.array([at('elbow.r', (.05 * math.cos(t), .05 * math.sin(t), z)) for z in (-.175, -.205, -.232) for t in a]); return [q, tufts(F, R, arm_down(ER), .030, .022, 'FurBrown', .006, 5)]
    glove('FurLinedGloves_1', 713, 'Leather', lambda ps, h, w, e: [], cuff_, 1350)

# ---------------------------------------------------------------- legs and feet
@piece
def Schynbalds(): # gutters of steel that cover only the front of the shin, buckled over the cloth
    reset(721); B = body('M', feet=False); k = lambda R: into('knee.r', R); F = lambda P: B(fold(P)) - .021 - .006 * np.exp(-(k(fold(P))[:, 0] / .012) ** 2); o = plate(F, LEGBOX, [lambda R: -.050 + .020 * np.cos(np.clip(k(R)[:, 0] / .05, -1, 1) * 1.5) - k(R)[:, 2], lambda R: k(R)[:, 2] + .335, lambda R: k(R)[:, 1] - .006 - .02 * smooth(-k(R)[:, 2], .1, .3), lambda R: R[:, 0] - .01], .006, 760, 'Steel', .0040, bead_mat='Iron')
    for z in (-.10, -.19, -.28): o += strap_round(lambda P: B(fold(P)) - .013, 'knee.r', z, .022, material='Leather', r=.08, metal='Brass', angle=100); o += [nail(*stud(F, at('knee.r', (x, .06, z))), .0062, 'Brass') for x in (-.030, .030)]
    ship('Schynbalds_1', [paired(o, 'Greaves', rigid='knee')], budget=1900, floor=.42, reach=.08); note('Schynbalds_1', hides=[])
@piece
def Sollerets(): # shoes of plate with toes as long as fashion allows
    reset(731); a_ = 'ankle.r'; c = Clay(); last(c, .98, .040, thick=.004); c.cone((.003, .175, -.064), (.002, .275, -.066), .024, .006, .02, a_); B = body('M', feet=False); F0 = lambda P: smin(c(fold(P)), B(fold(P)) - .021, .015); q = lambda R: into(a_, R); k = lambda R: into('knee.r', R); box = ((.08, -.13, -.03), (.36, .40, .30)); o = sole(1.02, .060, .009, .006, 'LeatherDark', .004); o.append(shell(lambda P: F0(P) + .003, box, [lambda R: -.20 - k(R)[:, 2], lambda R: q(R)[:, 2] + .078], .008, 460, 'LeatherDark', 'shoe', .003, .02)); ys = (.30, .180, .150, .120, .090, .060, .030)
    for i in range(6): a, b = ys[i], ys[i + 1]; G_ = lambda P, i=i, a=a, b=b: F0(P) - .0012 * i - .0040 * np.clip((q(P)[:, 1] - b) / (a - b), 0, 1.4) * (1 if i else 0) - .004 * np.exp(-(q(P)[:, 0] / .008) ** 2); o += plate(G_, box, [(lambda R, a=a: a + .004 - q(R)[:, 1] + .25 * (q(R)[:, 2] + .05)) if i else (lambda R: .30 - q(R)[:, 1]), lambda R, b=b: q(R)[:, 1] - b + .010 - .30 * (q(R)[:, 2] + .05), lambda R: q(R)[:, 2] + .070], .0055, 300 if i else 560, 'Steel', .0018 if i else 0, thick=.0025, depth=.02)
    o += plate(lambda P: F0(P) - .0055, box, [lambda R: -.225 + .03 * np.cos(k(R)[:, 0] * 30) - k(R)[:, 2], lambda R: k(R)[:, 2] + .385, lambda R: k(R)[:, 1] + .02], .006, 420, 'Steel', .0030, bead_mat='Brass') + plate(lambda P: F0(P) - .003, box, [lambda R: .0 - q(R)[:, 2], lambda R: q(R)[:, 2] + .070, lambda R: .010 - q(R)[:, 1] - .35 * (q(R)[:, 2] + .03)], .006, 300, 'Steel', .0022); o += [nail(*stud(lambda P: F0(P) - .008, at('knee.r', (s_ * .06, .0, -.375))), .008, 'Brass') for s_ in (-1, 1)]; ship('Sollerets_1', [paired(o, 'Sabatons')], budget=2800, floor=.42, reach=.06); note('Sollerets_1', hides=['BodyFeet'])
@piece
def MuffledBoots(): # soft boots with soles of felt, wound with strips of cloth so that no step is heard
    reset(732); F_ = body('M', feet=False); c = Clay(); last(c, 1.06, 0); k = lambda P: into('knee.r', fold(P)); F = lambda P: smin(F_(fold(P)) - .017 - .004 * smooth(k(P)[:, 2], -.30, -.12), c(fold(P)), .02) - .0008 * fbm(P * 26, 2, 3); W_ = lambda P: F(P) - .0035 - .0030 * np.abs(((k(P)[:, 2] + .020 * np.sin(np.arctan2(k(P)[:, 0], k(P)[:, 1]) + .6)) / .030) % 1 - .2) - .001 * fbm(P * 40, 2, 5); a_ = lambda R: into('ankle.r', R)
    o = [shell(F, LEGBOX, [lambda R: -.13 + .012 * noise(R * 20, 2) - k(R)[:, 2], lambda R: a_(R)[:, 2] + .0795, lambda R: R[:, 0] - .01], .0065, 800, 'LeatherDark', 'boot', .005, .035), shell(W_, LEGBOX, [lambda R: -.185 - k(R)[:, 2], lambda R: k(R)[:, 2] + .400, lambda R: R[:, 0] - .01], .0055, 900, 'Wool@boots', 'wrap', .003, .02, eps=.0018)]; o += sole(1.10, .004, .016, 0, 'Wool@boots', .008)
    for z, m in ((-.20, 'Leather'), (-.34, 'Leather')): o += strap_round(lambda P: W_(P) - .001, 'knee.r', z, .012, material=m, r=.08, angle=80, metal='Iron')
    ship('MuffledBoots_1', [paired(o, 'Boots', lambda P: weigh(P))], budget=2800, floor=.42, reach=.08); note('MuffledBoots_1', hides=['BodyFeet'])

# ---------------------------------------------------------------- cloaks: they hang behind the shoulders, over whatever is worn
HANGS = np.array([(1.536, .088, .092, -.014, 136), (1.534, .134, .120, -.020, 132), (1.508, .212, .152, -.026, 124), (1.436, .286, .178, -.032, 112), (1.320, .304, .194, -.036, 97), (1.100, .292, .205, -.045, 84), (.900, .296, .222, -.055, 80), (.0, .345, .300, -.085, 80)]) # height, half width, half depth, middle, how far it reaches around from behind
def cloak(name, z, material, wide=1., ragged=None, border=None, bw=.05, clasp_='Brass', extra=None, seed=3, folds=.026, k=11):
    """Away from the body from the shoulders down, so that armor has room below it. ragged: how much is missing at each of its columns (from -1 to 1)."""
    s = Suit(name, 'M'); n, m = 44, 18; u = np.linspace(-1, 1, n); low_ = z + (ragged(u) if ragged else .010 * np.sin(u * 9)); H_ = HANGS[::-1]; at_z = lambda Z, i: np.interp(Z, H_[:, 0], H_[:, i])
    def sheet_(t0, t1, rows__, out=0.):
        V = []
        for t in np.linspace(t0, t1, rows__):
            Z = 1.536 + (low_ - 1.536) * t if t > .16 else np.interp(t, [0, .02, .05, .10, .16], [1.536, 1.534, 1.508, 1.436, 0]) * np.ones(n)
            if t > .10: Z = 1.436 + (low_ - 1.436) * (t - .10) / .90
            A_ = u * np.radians(at_z(Z, 4)); g = smooth(-Z, -1.44, -.30); d = 1 + out + (folds * g * (np.sin(u * k + seed) + .45 * np.sin(u * 2.1 * k + 1.7 * seed)) + .004 * np.sin(u * 17 + Z * 6)) / .25; w = 1 + (wide - 1) * smooth(-Z, -1.2, -.2); V.append(np.stack([at_z(Z, 1) * w * d * np.sin(A_), at_z(Z, 3) - at_z(Z, 2) * d * np.cos(A_), Z], 1))
        V = np.concatenate(V); T = np.array([t for r in range(rows__ - 1) for i in range(n - 1) for t in ((r * n + i, r * n + i + 1, (r + 1) * n + i + 1), (r * n + i, (r + 1) * n + i + 1, (r + 1) * n + i))]); return V, T
    def made(V, T, m_, thick=.005):
        o = build('cape', V, T, m_); q = o.data.polygons[len(T) // 2]
        if q.normal.y > 0: o.data.flip_normals()
        o.data.shade_smooth(); return wrap_uv(rim(o, thick, 9., N=nrm(o)))
    o = [made(*sheet_(0, 1, m), material)]; L = 1.436 - z; o += [made(*sheet_(1 - bw / L * .9, 1.004, 3, .012), border, .009)] if border else []; D_ = lambda P: s.B(P) - .062; e = [np.array(v) for v in (sheet_(.10, .12, 2)[0][0], sheet_(.10, .12, 2)[0][n - 1])]; f = [project(np.array([[x, .3, 1.415]]), D_, 14, .04)[0] for x in (-.040, .040)]
    if e[0][0] > 0: e = e[::-1]
    if clasp_: o += [tube([list(v) for v in curve([p, (p + q) / 2 + [0, .012, .004], q], 4)], .0052, 6, clasp_ if clasp_ != 'Brass' else 'Rope', 'cord') for p, q in ((e[0] + [0, 0, .01], f[0]), (f[0], f[1]), (f[1], e[1] + [0, 0, .01]))] + [q for p in f for q in medal(D_, tuple(p), .021, clasp_, .007, 14, (.55,))]
    if extra: o += extra(s, sheet_)
    o = join(o, 'Cape'); skin(o, W=cloak_weights(co(o)), soften_=2); ship(name, [o], budget=4200, floor=.42, reach=.12); note(name, hides=[])
def cloak_weights(P):
    """A cloak goes with the back; its lower part gives way a little to the legs."""
    W = np.zeros((len(P), 17)); c = smooth(P[:, 2], 1.05, 1.30); l = smooth(-P[:, 2], -.95, -.25) * .55; r = smooth(P[:, 0], -.15, .15); W[:, 2] = c; W[:, 1] = (1 - c) * smooth(P[:, 2], .95, 1.12); W[:, 0] = np.maximum(0, 1 - c - W[:, 1]) * (1 - l); q = np.maximum(0, 1 - c - W[:, 1]) * l; W[:, JOINTS.index('thigh.r')] = q * r; W[:, JOINTS.index('thigh.l')] = q * (1 - r); return W / W.sum(1, keepdims=True)
def hood_down(s, material, big_=1.06):
    c = Clay(); k = 1.22; c.line([(.075, .085, 1.462), (.076 * k, .050 * k, 1.474), (.100 * k, .000, 1.496), (.084 * k, -.080, 1.520), (0, -.122, 1.520)], [.018, .023, .026, .030, .034], .012, 5); c.egg((0, -.188, 1.425), (.105 * big_, .046 * big_, .088 * big_), .035); c.egg((0, -.208, 1.330), (.044, .028, .064), .035); c.egg((0, -.118, 1.525), (.056, .034, .024), .018, cut=True); f = lambda P: c(P) - .0045 * np.sin(np.arctan2(P[:, 0], P[:, 1] + .02) * 7 + P[:, 2] * 90) * smooth(np.abs(P[:, 0]), .0, .04) - .003 * fbm(P * 24, 2, 7); o = surface(f, (-.21, -.32, 1.20), (.21, .20, 1.60), .0065, 'cowl'); l = low(o, 900, name='cowl'); bpy.data.objects.remove(o); l.data.materials.append(mat(material)); return [wrap_uv(l)]
@piece
def ShadowCloak(): # black, its hem in rags like smoke, a great hood lying behind, a stone of violet
    cloak('ShadowCloak_1', .06, 'Velvet@cape', 1.12, lambda u: .02 + .30 * np.abs(np.sin(u * 13 + 1)) ** 3 * (.5 + .5 * np.sin(u * 5)) + .10 * np.abs(np.sin(u * 29)), None, clasp_='Iron', extra=lambda s, w: hood_down(s, 'Velvet@cape', 1.15) + [knob(stud(lambda P: s.B(P) - .066, (0, .3, 1.408))[0], (0, 1, .1), .016, 'Glow@violet')], seed=5, folds=.032)
@piece
def TravelersCloak(): # thick wool to the calves with a hood, a patch, a toggle of wood
    def more(s, w):
        V, T = w(.55, .70, 5, .010); n = 44; keep = [t for t in T if all(26 <= i % n <= 31 for i in t)]; p = build('patch', *tidy(V, np.array(keep)), 'Canvas'); [p.data.flip_normals() for _ in (0,) if p.data.polygons[0].normal.y > 0]; a = np.array(stud(lambda P: s.B(P) - .066, (0, .3, 1.410))[0]); return hood_down(s, 'Wool@cape') + [wrap_uv(rim(p, .003, .02))] + [tube([list(a + [-.030, 0, .004]), list(a), list(a + [.030, 0, -.004])], [.005, .0095, .005], 7, 'WoodOak', 'toggle')]
    cloak('TravelersCloak_1', .30, 'Wool@cape', 1., None, 'Leather', .040, 'Brass', more, 9, .020, 9)
@piece
def CloakOfTheQuick(): # short and light, edged with silver, two wings at the clasp
    def more(s, w):
        D_ = lambda P: s.B(P) - .064; a, n = stud(D_, (0, .3, 1.410)); a = np.array(a); n = np.array(n); return [leaf(a + [x * .010, .003, 0], (x, 0, .75 - .42 * i), n, .080 - .012 * i, .022, 'Silver', .05) for x in (-1, 1) for i in range(4)] + [knob(a + n * .005, n, .012, 'Glow@frost')]
    cloak('CloakOfTheQuick_1', .56, 'Cloth@cape', 1.05, lambda u: .13 * (1 - np.abs(u) ** 1.5) * -1 + .12, 'Silver', .024, 'Silver', more, 7, .034, 13)

if __name__ == '__main__':
    import time, traceback
    for n, f in PIECES.items():
        if ARGS and not any(n.startswith(a) for a in ARGS): continue
        t = time.time(); reset(800 + len(n) * 7)
        try: f(); print('##', n, round(time.time() - t), 's', flush=True)
        except Exception: print('!!', n, traceback.format_exc()[-1100:], flush=True)
