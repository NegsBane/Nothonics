"""Horses, ponies and mules: bl.sh BeastHorse.py [Horse_1 …]. Nodes: body, Saddle (with the bridle), Saddlebags."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *

def hoof(b, bone, at, r=.055, tall=.085, tone=.16, lean=.35, mat='Horn', cloven=False):
    """Stands at `at` (x, y); wider below, steeper behind."""
    V = []; F = []; n = 14; x, y = at; rows = [(0, 1.06), (.12, 1.05), (.55, .93), (.9, .84), (1., .74), (1.04, .5)]
    for h, w in rows:
        for j in range(n): a = j / n * math.tau; c, s = math.sin(a), math.cos(a); V.append((x + c * r * w * .93, y + s * r * w * (1.08 if s > 0 else .86) - h * tall * lean, max(0, h * tall * (1 - .18 * (s < 0) * -s * 1.0)) + .001))
    for i in range(len(rows) - 1):
        for j in range(n): a, c = i * n + j, i * n + (j + 1) % n; F += [(a, c + n, c), (a, a + n, c + n)]
    F += [(0, i, i + 1) for i in range(1, n - 1)]; t = tone if isinstance(tone, (tuple, list)) else (tone, tone * .86, tone * .72); C = [np.array(t) * (1.25 if 1 < i // n < 4 else .9) for i in range(len(V))]
    b.bit(V, F, mat, bone, C, uv=[(j / n * .35, h * tall) for h, _ in rows for j in range(n)])

def horse(name, seed=1, build=1., legs=1., belly=0., crest=1., head=1., ears=1., neckthick=1., mane='long', side=1, points=.32, muzzle=.45, socks=(), blaze=None, dapple=0., feather=0., scars=0, age=0., dun=False, tail='long', tris=8500, wide=1., hoofs=.2, saddle=1, bags=1, man=0):
    b = Beast('centaur' if man else 'horse', 'bushy', tris=tris, vox=.0052); q = np.random.RandomState(seed); m = build; y0 = b.y; sag = .028 * age
    b.loft('body', [(-.785, 1.13, 1.05, .04), (-.74, 1.215, .98, .12), (-.6, 1.30, .92, .2 * m), (-.38, 1.35, .885 - belly * .3, .245 * m), (-.12, 1.325 - sag, .825 - belly * .8, .25 * m), (.12, 1.30 - sag, .775 - belly, .262 * m, .42), (.30, 1.335, .755 - belly * .6, .235 * m, .42), (.43, 1.372, .77, .2 * m, .4), (.56, 1.345, .82, .18 * m, .4), (.68, 1.24, .90, .145 * m), (.755, 1.10, .985, .06)], k=.05)
    # neck
    n0 = b.p('n0.0'); b.frame(n0, 0, b.rise); t = neckthick
    b.loft('n0.0', [(-.34, .12, -.20, .09), (-.2, .185, -.31, .14 * t), (-.04, .20 * crest, -.255, .142 * t), (.12, .195 * crest, -.185, .118 * t), (.28, .18 * crest, -.14, .096 * t), (.42, .155 * crest, -.118, .082 * t), (.53, .12, -.10, .074), (.62, .07, -.08, .06), (.68, .02, -.04, .03)], k=.06, bones=[(-.12, 'body'), (.1, 'n0.0'), (.27, 'n0.1'), (.46, 'n0.2'), (.62, 'head0')])
    b.cone('n0.1', (.052 * t, -.1, -.20), .05, (.045, .50, -.055), .03, .035, belly=.012, mir=True) # the long muscle under the neck
    b.line('n0.0', [(.105 * t, -.08, -.09), (.082 * t, .15, -.085), (.066, .40, -.05)], .012, .03, op='groove', amp=.011, mir=True)
    b.cone('n0.0', (.09 * t, -.12, .06), .06, (.052 * t, .3, .10), .035, .05, belly=.01, mir=True)
    # head
    L = head; b.frame(b.p('head0'), 0, -.74, L); up = np.array((0, -.67, .74))
    b.loft('head0', [(-.095, .04, -.05, .02), (-.06, .075, -.08, .058), (0, .098, -.09, .08), (.07, .104, -.085, .09), (.135, .098, -.08, .088), (.21, .08, -.07, .067), (.29, .062, -.062, .052), (.37, .047, -.056, .046), (.43, .04, -.06, .05), (.475, .022, -.062, .047), (.502, -.012, -.05, .024)], k=.03, square=2.4)
    b.loft('jaw0', [(-.045, -.05, -.10, .02), (0, -.03, -.148, .05), (.06, -.02, -.168, .066), (.13, -.03, -.155, .062), (.21, -.045, -.122, .046), (.30, -.055, -.1, .036), (.38, -.066, -.104, .035), (.435, -.07, -.108, .037), (.468, -.076, -.098, .022)], k=.022, square=2.3)
    b.ball('jaw0', (.05, .045, -.085), (.026, .072, .062), .025, mir=True) # cheek
    b.line('head0', [(.086, .10, .022), (.074, .19, .004), (.055, .285, -.008)], [.012, .012, .006], .02, mir=True) # the ridge below the eye
    b.line('head0', [(.03, .20, .075), (.026, .38, .034)], .008, .02, op='groove', amp=.004, mir=True)
    b.ball('head0', (.078, .118, .066), (.022, .04, .016), .018, turn=(-12, 0, 8), mir=True) # brow
    b.ball('head0', (.075, .07, .072), (.018, .025, .014), .02, op='cut', mir=True) # the hollow above
    e = b.w; ec = (.0745, .131, .046)
    eyes(b, 'head0', ec, .0205, (1, .42, .02), tilt=4, open=(38, -34), pupil=.62, slit=1.7, brow=.25, rim=.35)
    b.ball('head0', (.041, .465, .004), (.02, .03, .024), .02, mir=True); b.ball('head0', (.044, .487, .002), (.011, .024, .014), .008, turn=(-35, 0, -25), op='cut', mir=True); b.line('head0', [(.045, .463, .02), (.057, .476, .012), (.055, .492, -.008)], .006, .01, mir=True) # nostrils
    b.ball('head0', (0, .487, -.035), (.036, .028, .024), .02); b.ball('jaw0', (0, .445, -.098), (.03, .034, .02), .02) # lips
    b.cone('head0', (0, .56, -.0665), .02, (0, .33, -.0645), .05, .006, op='cut', flat=((0, 0, 1), .11)) # the mouth
    b.line('head0', [(.048, .34, -.064), (.042, .315, -.062)], .006, .012, op='groove', amp=.007, mir=True)
    for i in (1,): # ears
        a = np.array((.046, -.028, .085)); tip = a + (up * .155 + (.018, .028, 0)) * ears; fr = unit((.35, 1., .55)); b.cone('head0', a - up * .03, .024, tip, .005, .014, belly=.017, flat=(fr, .6), mir=True, reg='ear'); b.cone('head0', a + up * .028 + fr * .021, .012, tip - up * .022 + fr * .013, .003, .008, belly=.011, flat=((1, 0, 0), .8), op='cut', mir=True)
    b.frame()
    if man: b.prims = [p for p in b.prims if p['bone'].split('.')[0] not in ('n0', 'head0', 'jaw0')]; b.bits = []; b.lids = []; torso(b, man)
    # shoulder and front leg
    f, k, h = b.p('Fr.foot'), b.p('Fr.knee'), b.p('Fr.hip'); T = legs
    b.cone('body', (.085, .40, 1.31), .05, (.135 * m, .60, 1.05), .085, .05, belly=.03, flat=((1, 0, 0), .75), mir=True); b.cone('Fr.hip', (.125 * m, .64, 1.09), .082, (.150 * m, .53, .92), .085, .05, belly=.02, mir=True)
    b.cone('body', (.155 * m, .36, 1.27), .04, (.17 * m, .46, .95), .07, .05, belly=.025, flat=((1, 0, 0), .7), mir=True); b.line('body', [(.17 * m, .52, 1.27), (.185 * m, .555, 1.13), (.20 * m, .60, .99)], .012, .03, op='groove', amp=.010, mir=True)
    b.ball('body', (.0, .66, 1.03), (.15, .085, .15), .08) if man else (b.ball('body', (.075, .69, 1.03), (.09, .085, .13), .05, mir=True), b.line('body', [(0, .79, 1.12), (0, .77, .95)], .01, .025, op='groove', amp=.016))
    b.cone('Fr.hip', (k[0], .515, .93), .082, (k[0], k[1] + .006, k[2] + .05), .043 * T, .04, belly=.013, mir=True); b.cone('Fr.hip', (k[0] + .02, .56, .90), .04, (k[0] + .012, k[1] + .03, k[2] + .09), .02, .025, belly=.012, mir=True); b.cone('Fr.hip', (k[0], .455, .915), .04, (k[0], .49, .74), .02, .04, belly=.01, mir=True)
    b.line('Fr.hip', [(k[0] + .06, .53, .86), (k[0] + .05, .535, .72)], .007, .02, op='groove', amp=.008, mir=True)
    b.ball('Fr.knee', (k[0], k[1] + .014, k[2]), (.041 * T, .043 * T, .058), .022, mir=True); b.ball('Fr.knee', (k[0], k[1] - .032, k[2] + .01), (.022, .018, .034), .018, mir=True)
    b.cone('Fr.knee', (k[0], k[1] + .010, k[2] - .04), .030 * T, (f[0], f[1] - .038, .165), .0265 * T, .02, mir=True); b.cone('Fr.knee', (k[0], k[1] - .028, k[2] - .05), .0135 * T, (f[0], f[1] - .072, .175), .0135 * T, .018, mir=True)
    b.ball('Fr.knee', (f[0], f[1] - .042, .150), (.034 * T, .038 * T, .036), .018, mir=True); b.ball('Fr.knee', (f[0], f[1] - .074, .142), (.018, .016, .02), .015, mir=True); b.cone('Fr.foot', (f[0], f[1] - .036, .135), .027 * T, (f[0], f[1] - .008, .07), .034 * T, .018, mir=True)
    # behind
    f, k, h = b.p('Br.foot'), b.p('Br.knee'), b.p('Br.hip')
    b.ball('body', (.115 * m, -.40, 1.18), (.12 * m, .19, .155), .05, mir=True); b.ball('Br.hip', (.148 * m, -.56, 1.03), (.102 * m, .165, .2), .05, mir=True); b.cone('Br.hip', (.12, -.70, 1.12), .075, (k[0] - .01, -.62, .80), .05, .05, belly=.025, mir=True); b.cone('Br.hip', (.155 * m, -.43, 1.12), .08, (k[0] + .008, -.405, .87), .06, .05, belly=.02, mir=True)
    b.line('Br.hip', [(.215 * m, -.60, 1.17), (.225 * m, -.625, 1.02), (.21, -.60, .84)], .012, .028, op='groove', amp=.012, mir=True); b.ball('body', (.205 * m, -.315, 1.225), (.03, .05, .035), .05, mir=True)
    b.ball('Br.hip', (k[0], -.40, .845), (.05, .058, .06), .035, mir=True); b.cone('Br.hip', (k[0], -.455, .84), .078, (k[0], k[1] + .035, k[2] + .06), .037 * T, .04, belly=.015, mir=True); b.cone('Br.hip', (k[0], -.60, .80), .026, (k[0], k[1] - .042, k[2] + .07), .0135, .03, mir=True)
    b.cone('Br.knee', (k[0], k[1] + .018, k[2] + .05), .037 * T, (k[0], k[1] + .008, k[2] - .05), .036 * T, .022, mir=True); b.cone('Br.knee', (k[0], k[1] - .046, k[2] + .052), .0195, (k[0], k[1] - .028, k[2] - .06), .019, .02, mir=True)
    b.cone('Br.knee', (k[0], k[1] + .002, k[2] - .05), .032 * T, (f[0], f[1] - .036, .165), .0285 * T, .02, mir=True); b.cone('Br.knee', (k[0], k[1] - .034, k[2] - .06), .0145, (f[0], f[1] - .070, .175), .014, .018, mir=True)
    b.ball('Br.knee', (f[0], f[1] - .040, .150), (.035 * T, .039 * T, .036), .018, mir=True); b.ball('Br.knee', (f[0], f[1] - .074, .142), (.018, .016, .02), .015, mir=True); b.cone('Br.foot', (f[0], f[1] - .034, .135), .028 * T, (f[0], f[1] - .006, .07), .035 * T, .018, mir=True)
    # trunk: ribs, flank, line below the belly, dock
    b.line('body', [(.225 * m, -.25, 1.09), (.21 * m, -.29, .96)], .02, .05, op='groove', amp=.02 + .014 * age, mir=True); b.line('body', [(0, .30, 1.36), (0, -.05, 1.34), (0, -.5, 1.36)], .01, .03, op='groove', amp=.008 * (1 - age))
    if age: [b.line('body', [(.10, y + .02, 1.27), (.235 * m, y, 1.12), (.235 * m, y - .03, .95), (.17, y - .04, .85)], .006, .018, op='groove', amp=.007 * age, mir=True) for y in np.arange(-.16, .26, .07)]
    t0, t1, t2 = b.p('t0.0'), b.p('t0.1'), b.p('t0.2'); b.cone('t0.0', t0 + (0, .1, .03), .05, t1, .034, .05); b.cone('t0.1', t1, .034, t2, .02, .02)
    b.keep = [(np.array((x, y, .32)), .36, .6) for x in (-.15, .15) for y in (.58, -.62)]
    b.grow(lambda P, N: .0016 * fbm(P * 26, 2, seed) + .003 * fbm(P * 7, 2, seed + 4))
    # colors
    P = b.V; hd = b.p('head0'); R = spin((math.degrees(-.74), 0, 0)); H = (P - hd) @ R / L; isH = b.W[:, [b.id[x] for x in (() if man else ('head0', 'jaw0'))]].sum(1) > .5; nz = .05 * fbm(P * 9, 3, seed)
    low = smooth(-(P[:, 2] + nz), -.62, -.36) * (b.W[:, [b.id[x + y + z] for x in 'FB' for y in 'lr' for z in ('.knee', '.foot', '.hip')]].sum(1) > .5); mz = smooth(H[:, 1] + nz * .4, .33, .47) * isH
    c = 1 - .20 * smooth(P[:, 2] + nz, 1.12, 1.36) * (P[:, 1] < .62); c = c * (1 + .0 * nz) * (1 - (1 - points) * low) * (1 - (1 - muzzle) * mz) * (1 + .5 * nz); belly_ = smooth(-b.N[:, 2], .2, .8) * (P[:, 2] > .7); c *= 1 + .12 * belly_
    if dapple: d = noise(P * 15 + 3, 5); c *= 1 - dapple * smooth(-d, -.25, .15) * smooth(P[:, 2], .75, .95) * (1 - .6 * isH)
    if dun: c *= 1 - .55 * np.exp(-((P[:, 0]) / .022) ** 2) * (P[:, 1] < .5) * (b.N[:, 2] > .4) * (P[:, 2] > 1.1); c *= 1 - .3 * low * (np.sin(P[:, 2] * 90) > .3)
    warm = np.stack([c, c * (.97 + .03 * c), c * (.95 + .05 * c)], 1); skin = isH & (H[:, 1] > .452 + nz * .3) & (np.abs(H[:, 0]) < .06); warm[skin] = (.17, .14, .13); b.color = np.clip(warm, 0, 1.05)
    head_of = lambda b: (b.V - hd) @ R / L
    for i, leg in enumerate(('Fl', 'Fr', 'Bl', 'Br')):
        if i in socks: b.region(lambda b: least(b.V[:, 0] * (1 if leg[1] == 'r' else -1) - .02, b.V[:, 1] * (1 if leg[0] == 'F' else -1), .25 + .13 * ((i * 7 + seed) % 3) / 2 + .02 * noise(b.V * 40, 7) - b.V[:, 2]), 'FurShort@light', .95)
    if blaze: b.region(lambda b: (lambda H: least((b.W[:, [b.id['head0'], b.id['jaw0']]].sum(1) - .5) * .1, np.interp(H[:, 1], *zip(*blaze)) - np.abs(H[:, 0] + .006 * np.sin(H[:, 1] * 17)) + .004 * noise(b.V * 40, 7), H[:, 2] + .02))(head_of(b)), 'FurShort@light', .97)
    P = b.V; H = head_of(b); isH = b.W[:, [b.id[x] for x in (() if man else ('head0', 'jaw0'))]].sum(1) > .5; paint_lids(b, .3)
    slit = isH & (np.abs(H[:, 2] + .066) < .010) & (H[:, 1] > .31) & (np.abs(H[:, 0]) < .044 - .35 * np.maximum(H[:, 1] - .42, 0)); fm = slit[b.F].all(1); b.fmat[fm] = 'Skin'; b.color[slit] = (.20, .07, .06)
    # eyes
    b.frame(hd, 0, -.74, L); b.frame()
    for leg in ('Fr', 'Br', 'Fl', 'Bl'): f = b.p(leg + '.foot'); hoof(b, leg + '.foot', (f[0], f[1] + .028), .050 * (1 + .25 * feather) * T, .092, hoofs)
    # mane: along the crest
    R = spin((math.degrees(b.rise), 0, 0)); K = lambda y, z, x=0.: n0 + np.array((x, y, z)) @ R.T; ctab = table([-.2, -.04, .12, .28, .42, .53, .62], [.185, .2 * crest, .195 * crest, .18 * crest, .155 * crest, .12, .085]); ycr = lambda y: np.interp(y, *ctab)
    def crestline(count, y0=-.17, y1=.60): y = np.linspace(y0, y1, count) + q.uniform(-.006, .006, count); return y, np.array([K(a, ycr(a) - .008) for a in y])
    down = lambda n, back=.35: np.tile(unit((0, -back, -1.)), (n, 1)); dk = 1.
    if mane in ('long', 'wild', 'both', 'short'):
        for sd, cnt, ln in (((side, 74, .34), (side, 60, .24)) if mane != 'both' else ((1, 58, .36), (-1, 58, .36))) + (((-side, 26, .2),) if mane == 'wild' else ()):
            y, A = crestline(cnt); ln = ln * (.42 if mane == 'short' else 1); out = np.tile((sd, 0, .35), (cnt, 1)); D = unit(np.tile((sd * .9, -.12, .55), (cnt, 1)) + q.normal(size=(cnt, 3)) * .12); b.locks(A, out, D, ln * (.8 + .35 * np.sin(np.linspace(.3, 2.8, cnt))), .062, 'Beasts_Fur@mane', 4, 3.4, (4, 5, 6, 7), .7, 1., keep=.007, seed=seed + int(sd) + cnt, jitter=.18, curl=.10 if mane != 'wild' else .3, lift=None)
    elif mane == 'roach': y, A = crestline(70); [b.locks(A + (x, 0, 0), np.tile((x * 90, 0, .2), (70, 1)), np.tile(R @ (0, .12, 1.), (70, 1)), .085, .05, 'Beasts_Fur@mane', 1, 0, (0, 1, 2, 3), .55, 1., seed=9 + int(x * 999), jitter=.12, lift=None) for x in (-.007, .007)]
    elif mane == 'braids':
        y, A = crestline(15, -.12, .57)
        for a in A:
            o = tube([a + (side * .02, 0, .012), a + (side * .05, 0, -.02), a + (side * .064, -.006, -.06), a + (side * .068, -.01, -.105)], [.013, .017, .015, .008], 6, 'Beasts_Fur@mane'); 
            for l in o.data.uv_layers.active.data: l.uv = (.02 + l.uv.x * .8 % .1, .5 + l.uv.y * 1.5 % .45)
            i = b.kd.find(Vector(a))[1]; b.thing(o, b.words and ['n0.0', 'n0.1', 'n0.2', 'head0'][min(3, int(max(0, (a - n0) @ R[:, 1]) / b.neck * 3 + .3))])
        y, A = crestline(60); [b.locks(A, np.tile((sd, 0, .5), (60, 1)), np.tile((sd * .9, 0, .2), (60, 1)), .07, .06, 'Beasts_Fur@mane', 2, 1.6, (4, 5, 6), .7, 1., keep=.006, seed=3 + sd, lift=None) for sd in (1, -1)]
    if mane not in ('roach', 'none'): # forelock
        n = 16; H0 = lambda x, y, z: hd + np.array((x, y, z)) * L @ spin((math.degrees(-.74), 0, 0)).T; A = np.array([H0(q.uniform(-.03, .03), q.uniform(-.05, .0), .098) for _ in range(n)]); D = np.tile(H0(0, 1, .06) - hd, (n, 1)) + q.normal(size=(n, 3)) * .08; b.locks(A, np.tile((0, .6, .5), (n, 1)), D, .20 if mane != 'short' else .11, .045, 'Beasts_Fur@mane', 4, .5, (4, 5, 6, 7), .7, 1., seed=31, keep=.006, lift=0)
    # tail
    n = 100 if tail == 'long' else 64; t = q.uniform(0, 1, n) ** .8; ax = t2 - t0; A = t0 + np.outer(t, ax) * 1.0; an = q.uniform(-1.9, 1.9, n); O = np.stack([np.sin(an), -.25 * np.cos(an), np.cos(an) * .9], 1); rad = np.interp(t, [0, .5, 1], [.03, .028, .012]); A = A + O * rad[:, None]; D = unit(ax / np.linalg.norm(ax) * 1.0 + O * .38); ln = {'long': .92, 'short': .55, 'mule': .62, 'none': 0}[tail]
    if tail == 'mule': A = t2 - .1 * ax + O * .01
    if tail != 'none': b.locks(A, O, D, ln * (1 - .18 * t), .075, 'Beasts_Fur@mane', 5, 1.9, (4, 5, 6, 7), .62, 1., seed=seed + 60, jitter=.16, curl=.16, lift=None)
    if feather: # long hair at the feet
        for leg in ('Fr', 'Br', 'Fl', 'Bl'):
            f = b.p(leg + '.foot'); n = 26; an = q.uniform(-2.6, 2.6, n) + math.pi; O = np.stack([np.sin(an), np.cos(an), np.zeros(n)], 1); A = np.array((f[0], f[1] - .045, .20)) + O * .03 + np.stack([0 * an, 0 * an, q.uniform(-.05, .05, n)], 1); b.locks(A, O, O * .45 + (0, 0, -1.), .16 * feather, .05, 'Beasts_Fur@' + ('light' if socks else 'coat'), 2, .6, (0, 1, 4, 5), .7, 1., seed=n, color=None if socks else (points * 1.4,) * 3, lift=None)
    if saddle: import BeastTack; BeastTack.dress(b, saddle, head=L, m=m)
    if bags: import BeastTack; BeastTack.bags(b, bags, m=m)
    if man: person(b, man, seed)
    if name is None: return b
    b.write('Beasts/' + name)

BLAZE = [(-.05, .004), (.05, .018), (.13, .022), (.3, .008), (.45, .012)]; STRIPE = [(-.05, .0), (.03, .006), (.2, .007), (.42, .004), (.45, -.01)]; BALD = [(-.05, .02), (.05, .045), (.2, .05), (.35, .045), (.5, .06)]; STAR = [(-.05, -.01), (.05, .004), (.08, .020), (.12, .006), (.15, -.01), (.5, -.01)]
PONY = dict(build=1.10, legs=1.14, belly=.05, neckthick=1.10, head=1.06, ears=.85, tail='long', wide=1.05); MULE = dict(build=.93, legs=.90, neckthick=.86, crest=.90, head=1.10, ears=1.75, mane='roach', tail='mule', points=.45, muzzle=1.3)
MAKE = {
    'Horse_1': dict(seed=1, blaze=BLAZE, socks=(2,), saddle=1, bags=1), # a riding horse
    'Horse_2': dict(seed=2, build=1.08, legs=1.10, neckthick=1.12, crest=1.10, mane='both', points=.75, muzzle=.6, feather=1.0, socks=(0, 1, 2, 3), blaze=BALD, saddle=2, bags=2, hoofs=(.40, .33, .26)), # heavy, with hair at its feet
    'Horse_3': dict(seed=3, build=.93, legs=.93, crest=1.04, neckthick=.93, head=.96, mane='long', side=-1, points=.6, muzzle=.4, dapple=.32, saddle=4, bags=3), # light and quick, dappled
    'Horse_4': dict(seed=4, build=.98, mane='roach', dun=True, points=.25, muzzle=1.15, blaze=STAR, tail='short', saddle=3, bags=1), # with a line on its back, the mane cut
    'Horse_5': dict(seed=5, build=.93, age=1., belly=.03, crest=.90, neckthick=.94, mane='wild', points=.4, muzzle=.7, blaze=STRIPE, socks=(0, 3), scars=1, saddle=3, bags=2), # an old one
    'Pony_1': dict(seed=6, mane='wild', points=.5, muzzle=.7, feather=.6, saddle=1, bags=1, **PONY),
    'Pony_2': dict(seed=7, mane='both', points=.8, muzzle=.75, blaze=BLAZE, socks=(0, 1, 2, 3), saddle=3, bags=3, **PONY),
    'Pony_3': dict(seed=8, mane='braids', points=.35, muzzle=1.2, dun=True, saddle=4, bags=2, **PONY),
    'Mule_1': dict(seed=9, saddle=3, bags=3, dun=True, **MULE),
    'Mule_2': dict(seed=10, saddle=1, bags=2, socks=(1,), **{**MULE, 'mane': 'short', 'ears': 1.5, 'build': 1.0}),
    'Mule_3': dict(seed=13, saddle=0, bags=3, blaze=STRIPE, socks=(2,), **{**MULE, 'mane': 'wild', 'ears': 1.9, 'build': .88, 'legs': .82, 'points': .7, 'muzzle': 1.2}), # like a donkey
    'Centaur_1': dict(seed=11, man=1, mane='none', saddle=0, bags=0, points=.4, socks=(2, 3), tris=9000),
    'Centaur_3': dict(seed=14, man=2, build=.94, legs=.95, mane='none', saddle=0, bags=0, points=.55, dapple=.35, socks=(0, 1, 2, 3), tris=8500),
    'Centaur_2': dict(seed=12, man=2, build=1.06, legs=1.06, mane='none', saddle=0, bags=0, points=.7, feather=.7, tris=9000),
}
def torso(b, style):
    """The upper body of a centaur, down to the hands."""
    import BeastCats; y = b.p('n0.0')[1]; B = [(-.05, 'body'), (.10, 'n0.0'), (.26, 'n0.1'), (.45, 'n0.2')]; b.frame(b.p('n0.0'), 0, math.pi / 2) # along y is up now
    b.loft('n0.0', [(-.20, .10, -.16, .17), (-.05, .12, -.13, .155), (.10, .11, -.105, .138), (.22, .125, -.115, .160), (.34, .115, -.118, .178), (.42, .075, -.085, .150), (.47, .05, -.055, .08)], k=.05, bones=B, square=2.4); b.frame()
    P = lambda x, f, z: (x, y + f, z); z0 = b.p('n0.0')[2]; Z = lambda t: z0 + t
    b.cone('n0.1', P(.02, .0, Z(.42)), .062, P(0, .012, Z(.56)), .054, .04); b.cone('n0.1', P(.05, -.03, Z(.47)), .045, P(.17, -.01, Z(.405)), .045, .04, mir=True); b.ball('n0.1', P(.19, .0, Z(.385)), (.066, .068, .070), .04, mir=True); b.ball('n0.1', P(.075, .095, Z(.335)), (.082, .040, .058), .035, mir=True); b.line('n0.1', [P(0, .13, Z(.40)), P(0, .13, Z(.10))], .008, .025, op='groove', amp=.008)
    b.cone('n0.1', P(.205, .0, Z(.37)), .056, P(.262, -.03, Z(.13)), .040, .03, belly=.010, mir=True); b.cone('n0.1', P(.262, -.03, Z(.13)), .041, P(.235, .17, Z(.02)), .029, .02, belly=.009, mir=True); b.ball('n0.1', P(.225, .215, Z(.005)), (.034, .048, .036), .02, mir=True)
    for i in range(4): b.cone('n0.1', P(.248 - .012 * i, .235 + .006 * i, Z(.03 - .017 * i)), .0125, P(.200, .262 - .003 * i, Z(.022 - .017 * i)), .0115, .008, mir=True)
    BeastCats.head_man(b, 0, pitch=0., size=.98)
def person(b, style, seed):
    from BeastTack import strap, bone_of; q = np.random.RandomState(seed); z0 = b.p('n0.0')[2]; hd = b.p('head0'); S = b.skull * .98; up = [b.id[x] for x in ('n0.0', 'n0.1', 'n0.2', 'head0')]; b.region(lambda b: least(b.W[:, up].sum(1) - .5 + .05 * noise(b.V * 30, 3), (b.V[:, 2] - z0 - .02) * 3 + .06 * noise(b.V * 30, 4)), 'Skin@skin', lambda P, N: (.90 + .06 * fbm(P * 9, 2, 3))[:, None] * np.ones(3)); H = (b.V - hd) / S; x, y, z = np.abs(H[:, 0]), H[:, 1], H[:, 2]; f = np.linalg.norm(H, axis=1) < 1.6
    import BeastCats; BeastCats.man_colors(b, 0, 0., .98); paint_lids(b, .62)
    def scalp(b): H = (b.V - hd) / S; return least(1.7 - np.linalg.norm(H, axis=1), most(H[:, 2] - .60 - .05 * noise(b.V * 60, 3), .30 - .35 * np.clip(-H[:, 2], 0, 1) - H[:, 1]), H[:, 2] + .80)
    b.region(scalp, 'FurLong@mane', .55); face = lambda P: ((P[:, 1] - hd[1]) / S < .30 - .35 * np.clip(-(P[:, 2] - hd[2]) / S, 0, 1)) | ((P[:, 2] - hd[2]) / S > .62)
    P, N, near = b.spots(lambda P, N: (np.linalg.norm((P - hd) / S, axis=1) < 1.5) * face(P) * ((P[:, 2] - hd[2]) / S > -.75) * ((P[:, 1] - hd[1]) / S < .52), 190, seed); D = np.stack([N[:, 0] * .6, -.75 + 0 * N[:, 0], -.55 + .5 * smooth(N[:, 2], .3, .9)], 1); b.locks(P, N, D, .26 if style == 1 else .17, .05, 'Beasts_Fur@mane', 4, 1.7, (4, 5, 6, 7), .6, 1., lift=.25, seed=seed, curl=.25)
    P, N, near = b.spots(lambda P, N: (np.linalg.norm((P - hd) / S, axis=1) < 1.5) * ((P[:, 2] - hd[2]) / S < -.48 - .25 * ((P[:, 1] - hd[1]) / S > .82) * (np.abs(P[:, 0]) / S < .3)) * ((P[:, 1] - hd[1]) / S > .15) * ((P[:, 2] - hd[2]) / S > -1.05), 90, seed + 1); b.locks(P, N, N * .6 + (0, .05, -.9), .11 if style == 1 else .17, .035, 'Beasts_Fur@mane', 3, .8, (0, 1, 4, 5), .6, 1., lift=None, seed=seed + 2, curl=.2)
    vest = lambda P, N: least(P[:, 2] - z0 - .035, P[:, 1] - b.p('n0.0')[1] + .21, z0 + .425 - P[:, 2] - .9 * np.abs(np.abs(P[:, 0]) - .10) * (np.abs(P[:, 0]) < .10), .168 - np.abs(P[:, 0]), 1.2 - np.linalg.norm((P - hd) / .2, axis=1) * 0 + 0 * P[:, 0], (np.abs(P[:, 0]) - .035 - .25 * np.maximum(P[:, 2] - z0 - .1, 0) + (N[:, 1] < .0) * 9) if style == 1 else 9 + 0 * P[:, 0])
    b.shell(vest, .006, .008, 'Leather' if style == 1 else 'Cloth@main', 'Clothes', soften_=3, wave=.003); b.shell(lambda P, N: least(vest(P, N), .014 - vest(P, N)), .009, .008, 'LeatherDark' if style == 1 else 'Cloth@trim', 'Clothes', soften_=2); b.shell(lambda P, N: least(P[:, 2] - z0 - .055, P[:, 1] - b.p('n0.0')[1] + .21, z0 + .115 - P[:, 2], .20 - np.abs(P[:, 0])), .014, .008, 'LeatherDark', 'Clothes', soften_=2); bone_of(b, board((.055, .010, .055), (0, b.p('n0.0')[1] + .155, z0 + .085), mat='Brass', bevel=.004, wear=0, cuts=0), 'n0.0', 'Clothes')
    b.shell(lambda P, N: least(P[:, 2] - z0 + .04, np.abs(P[:, 0]) - .19, (P[:, 1] - b.p('n0.0')[1] - .015) * 1., .135 - (P[:, 1] - b.p('n0.0')[1])), .004, .006, 'Leather', 'Clothes', soften_=2); P, N, near = b.spots(lambda P, N: np.abs(P[:, 2] - z0 - .02) < .07, 90, seed + 4); b.locks(P, N, np.tile((0, -.15, -1.), (len(P), 1)), .08, .045, 'Beasts_Fur@coat', 2, .4, color=(.8,) * 3, lift=.2)
def make(n): horse(n, **MAKE[n])
if __name__ == '__main__':
    for n, k in MAKE.items():
        if not ARGS or n in ARGS: reset(); make(n)
