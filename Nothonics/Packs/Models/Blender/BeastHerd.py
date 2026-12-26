"""What has hooves or thick feet: boars, pigs, cattle, goats, sheep, stags, elephants, rhinos: bl.sh BeastHerd.py [Boar_1 …]
Nodes that the game may hide: Horns, Tusks, Spines, Wings."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *
import BeastWings

def head_pig(b, i, pitch=-.32, long=1., tusk=1., ear='up', broad=1., size=1., jowl=1.):
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .6 + (y - .6) * long; w = broad
    b.loft(H, [(-.95, .50, -.40, .2), (-.62, .93, -.56, .60 * w), (-.1, .92, -.56, .72 * w), (.35, .72, -.52, .62 * w), (L(.75), .52, -.49, .47 * w), (L(1.2), .36, -.47, .36 * w), (L(1.65), .26, -.44, .30 * w), (L(1.9), .24, -.40, .27 * w), (L(2.0), .22, -.36, .25 * w)], k=.1, square=2.2)
    b.loft(J, [(-.45, -.25, -.80 * jowl, .38), (.05, -.40, -1.0 * jowl, .52 * w), (.7, -.47, -.86 * jowl, .37 * w), (L(1.25), -.48, -.74, .27 * w), (L(1.65), -.47, -.65, .20 * w), (L(1.78), -.47, -.56, .1)], k=.08, square=2.2)
    b.ball(H, (0, L(2.03), -.08), (.285 * w, .075, .265), .05, turn=(8, 0, 0)); b.ball(H, (.115 * w, L(2.10), -.07), (.05, .10, .085), .02, op='cut', mir=True); b.line(H, [(.25 * w, L(1.85), .12), (.27 * w, L(1.85), -.2)], .02, .05, op='groove', amp=.05, mir=True)
    b.ball(H, (.55 * w, .1, -.35), (.36, .55, .42), .25, mir=True); [b.line(H, [(.30 * w, L(1.1 + .17 * k), .10), (0, L(1.14 + .17 * k), .36 - .03 * k)], .015, .05, op='groove', amp=.035, mir=True) for k in range(4)]; b.line(H, [(.44 * w, L(.8), -.02), (.33 * w, L(1.5), -.02)], .03, .08, op='groove', amp=.04, mir=True)
    mouth(b, i, .72, L(2.0), -.475, .52, .045); eyes(b, H, (.545 * w, .52, .36), .095, (.85, .8, .12), tilt=14, open=(22, -26), lid=.36, pupil=.8, brow=.6, rim=.5)
    if ear == 'up': a = np.array((.50 * w, -.35, .72)); up = unit((.38, -.10, 1)); fr = unit((.45, 1, .1)); tip = a + up * .98; b.cone(H, a - up * .1, .27, tip, .04, .12, belly=.07, flat=(fr, .38), mir=True, reg='ear'); b.cone(H, a + up * .2 + fr * .16, .17, tip - up * .22 + fr * .06, .03, .05, belly=.05, flat=(unit((1, -.5, 0)), .8), op='cut', mir=True)
    else: a = np.array((.50 * w, -.22, .80)); b.cone(H, a, .25, a + (.18, .35, .22), .30, .12, flat=(unit((.2, -.5, 1)), .32), mir=True, reg='ear'); b.cone(H, a + (.18, .35, .22), .30, a + (.34, .95, -.28), .06, .05, flat=(unit((.3, .3, 1)), .26), mir=True, reg='ear')
    b.frame()
def teeth_pig(b, i, pitch, long, broad, tusk, size=1., node='Tusks'):
    b.frame(b.p(f'head{i}'), b.aside[i], pitch, b.skull * size); L = lambda y: .6 + (y - .6) * long; w = broad
    if tusk: b.horn(f'jaw{i}', [(.22 * w, L(1.50), -.52), (.40 * w, L(1.58), -.34), (.50 * w, L(1.52), -.34 + .42 * tusk), (.46 * w, L(1.36), -.34 + .74 * tusk)], [.075, .07, .05, .008], 'Bone', 7, 4, (.93, .87, .72), node=node); b.horn(f'head{i}', [(.26 * w, L(1.36), -.42), (.42 * w, L(1.40), -.38), (.47 * w, L(1.36), -.18)], [.065, .055, .01], 'Bone', 6, 3, (.9, .84, .7), node=node)
    tongue(b, f'jaw{i}', (0, .6, -.60), (0, L(1.2), -.55), (0, L(1.65), -.55), .13 * w, .04); b.frame()
def head_hoof(b, i, pitch=-.45, long=1., broad=1., muzzle=1., arch=0., ears=1., earat=(.52, -.42, .55), eardir=(1., -.25, .25), eye=.13, size=1., thick=1., brow=1.):
    """Cattle, goats, sheep and deer. In skull radii."""
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .5 + (y - .5) * long; w, m, t = broad, muzzle, thick
    b.loft(H, [(-.90, .45, -.35, .22), (-.62, .84, -.50, .54 * w), (-.15, .95, -.55, .66 * w), (.3, .87, -.52, .64 * w), (L(.75), (.66 + arch * .6) * t, -.48, .47 * w), (L(1.2), (.50 + arch) * t, -.45, .36 * w), (L(1.6), (.38 + arch * .6) * t, -.44, .32 * m), (L(1.85), .27 * t, -.45, .33 * m), (L(2.0), .10, -.42, .24 * m), (L(2.06), -.08, -.36, .12 * m)], k=.10, square=2.3)
    b.loft(J, [(-.45, -.25, -.65, .30), (-.05, -.35, -.88, .46 * w), (.45, -.44, -.86, .42 * w), (L(.9), -.46, -.72, .31 * w), (L(1.4), -.46, -.64, .24 * w), (L(1.75), -.47, -.65, .24 * m), (L(1.92), -.49, -.58, .13 * m)], k=.07, square=2.2)
    b.ball(H, (.46 * w, .1, -.28), (.24, .52, .40), .2, mir=True); b.line(H, [(.60 * w, .55, .05), (.42 * w, L(1.1), -.10)], .05, .12, mir=True); b.ball(H, (.20 * m, L(1.86), .02), (.13, .18, .14), .09, mir=True); b.ball(H, (.23 * m, L(1.96), .02), (.06, .13, .07), .04, turn=(-35, 0, -30), op='cut', mir=True)
    b.ball(H, (0, L(1.90), -.25), (.26 * m, .16, .16), .09); b.ball(J, (0, L(1.80), -.58), (.18 * m, .15, .10), .07); b.line(H, [(0, L(2.06), .0), (0, L(2.02), -.42)], .01, .04, op='groove', amp=.04)
    mouth(b, i, .95, L(2.2), -.47, .5, .042); eyes(b, H, (.545 * w, .50, .34), eye, (1, .42, .05), tilt=4, open=(34, -32), lid=.26, pupil=.62, slit=1.8, brow=.32 * brow, rim=.35)
    a = np.array(earat) * (w, 1, 1); d = unit(eardir); fr = unit(np.array((0, 1, .0)) - d * d[1]); tip = a + d * 1.05 * ears
    if ears: b.cone(H, a - d * .15, .13, tip, .035, .08, belly=.17 * ears ** .5, flat=(fr, .42), mir=True, reg='ear'); b.cone(H, a + d * .28 * ears + fr * .12, .09, tip - d * .2 * ears + fr * .05, .02, .04, belly=.11 * ears ** .5, flat=(unit(np.cross(d, fr)), .9), op='cut', mir=True)
    b.frame()
def paint_hoof(b, i, pitch, long=1., light=True, nose=(.10, .08, .08), size=1., muz=.0, muzlight=False, thick=1.):
    L = lambda y: .5 + (y - .5) * long; P = lambda f, *a: patch(b, i, pitch, size, 3.5, f, *a)
    if muz: x, y, z, m = head_at(b, i, pitch, size, 3.5); b.color[m > 0] *= (1 - muz * smooth(y + .08 * noise(b.V * 50, 4), L(1.0), L(1.6)))[m > 0][:, None]
    if light: P(lambda x, y, z, n: least(not_ear(b), most(least(-.62 + .10 * n - z, y - L(1.15)), *((y - L(1.42) + .1 * n,) if muzlight else ()))), 'FurShort@light', .95)
    P(lambda x, y, z, n: least(y - L(1.88) + .04 * n, z + .42), 'SkinRough', nose); x, y, z, m = head_at(b, i, pitch, size, 3.5); k = m > 0; b.color[k & (np.abs(z + .47) < .06) & (y > .95)] *= .5; inside(b, i, pitch, .95, -.47 * size, thick=.055); b.color[k & (not_ear(b) < 0)] *= .8
def horns_hoof(b, i, style, pitch, size=1., node='Horns', slot='horn', big=1.):
    H = f'head{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); g = big; h = lambda P, R, **k: b.horn(H, [tuple(np.array(P[0]) + (np.array(p) - np.array(P[0])) * g) for p in P], [r * g ** .5 for r in R], f'Horn@{slot}', k.pop('sides', 9), k.pop('steps', 5), node=node, tipdark=k.pop('tipdark', -.3), **k)
    if style == 'cow': h([(.42, -.45, .72), (.95, -.45, .82), (1.40, -.20, 1.05), (1.50, .05, 1.55)], [.19, .17, .12, .015], tipdark=.6)
    elif style == 'long': h([(.42, -.45, .72), (1.2, -.50, .85), (2.0, -.25, 1.05), (2.55, .15, 1.65), (2.65, .20, 2.05)], [.21, .19, .15, .09, .012], tipdark=.6)
    elif style == 'curl': h([(.42, -.45, .72), (.95, -.55, .95), (1.20, -.05, 1.0), (1.05, .30, .80), (.90, .05, .60)], [.19, .17, .13, .09, .015], tipdark=.5)
    elif style == 'goat': h([(.22, -.25, .88), (.34, -.45, 1.55), (.55, -1.05, 2.05), (.78, -1.75, 2.0)], [.19, .16, .11, .015], ring=.10, steps=8)
    elif style == 'ram': h([(.32, -.30, .85), (.75, -.80, 1.05), (1.15, -.95, .45), (1.22, -.45, -.10), (1.20, .10, .0), (1.30, .25, .45), (1.50, .10, .62)], [.27, .27, .24, .19, .13, .07, .012], ring=.08, steps=6, sides=10)
    elif style == 'ibex': h([(.24, -.20, .88), (.36, -.25, 1.8), (.60, -.95, 2.75), (.85, -2.0, 2.95), (1.0, -2.8, 2.45)], [.21, .20, .16, .10, .012], ring=.17, steps=7)
    elif style == 'twist': h([(.22, -.25, .88), (.42, -.50, 1.6), (.40, -.75, 2.3), (.70, -1.05, 3.0)], [.17, .14, .10, .012], ring=.05, steps=9, twist=9., flat=.6)
    elif style == 'one': h([(0, .30, .88), (0, .55, 1.75), (0, .85, 2.9)], [.15, .10, .008], ring=.05, steps=9, twist=14., flat=.75, mir=False)
    b.frame()
def antlers(b, i, pitch, points=4, big=1., size=1., node='Horns', seed=1, spread=1., broken=0):
    """Beams that sweep back and in again, with tines."""
    q = np.random.RandomState(seed); H = f'head{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); R = b.R.T;
    up = lambda x, y, z: np.array((x * spread, y, z)) * big @ b.R; a = np.array((.27, -.28, .85)); beam = [a, a + up(.45, -.55, .95), a + up(1.15, -1.0, 2.1), a + up(1.55, -.55, 3.5), a + up(1.25, .15, 4.7)]; col = (.80, .74, .62); C = np.array([tuple(p) for p in curve(beam, 10)]); kw = dict(mat='Horn@horn', node=node, tipdark=-.45)
    for m in (1, -1):
        cut_ = broken if m < 0 else 0; bm = beam[:4] if cut_ else beam; f = lambda P: [np.array(p) * (m, 1, 1) for p in P]; b.horn(H, f(bm), [.155, .14, .125, .105, .03] if not cut_ else [.155, .14, .125, .11], sides=8, steps=5, mir=False, color=(.85,) * 3, ring=.04, **kw); b.horn(H, f([a - up(0, 0, .12), a + up(.02, 0, .10)]), [.23, .20], sides=9, steps=1, mir=False, color=(.7,) * 3, **kw)
        at = [(.06, (.10, 1.25, .55)), (.17, (.30, 1.10, .85)), (.42, (.35, 1.05, .95)), (.68, (.55, .75, 1.05)), (.84, (-.35, -.55, 1.0)), (.93, (.35, .75, .85))][:points + 1]
        for t, d in at:
            if cut_ and t > .6: continue
            p = C[int(t * (len(C) - 1))]; d = up(*d) * q.uniform(.85, 1.15); b.horn(H, f([p, p + d * .5 + up(0, .12, -.10), p + d]), [.095, .075, .012], sides=6, steps=3, mir=False, color=(.92,) * 3, **kw)
    b.frame()
def herd(name, head='boar', tail='stub', seed=1, build=1., squat=False, wings=False, tris=6200, face='hoof', h={}, rows=None, nrows=None, feet={}, hump=0., horns=None, big=1., pitch=-.45, fur_=0., furk={}, back=.75, legs=.7, light=True, lightat=-.25, nose=(.10, .08, .08), muz=.0, muzlight=False, tailr=(.2, .16, .12, .10, .08), scar=(), mane_=0., beard=0., wool=0., lean=0., spine=0., tusk=0., patches=0., udder=False, after=None, before=None, noise_=.1, rough=1., vox=None, dewlap=0., stubtail=.5, mus=1., mat='FurShort', limb=1., write=True, finish=None, legs_=True, pattern=None, pat=.5, rump=False):
    b = Beast(head, tail, squat=squat, wings=wings, tris=tris, vox=vox or .0052); m = build; b.limb0 = b.limb; b.limb *= limb; B = b.body
    trunk(b, rows or [(-1.24, .45, -.10, .25), (-1.12, .78, -.55, .58 * m), (-.85, .97, -.78, .82 * m), (-.4, .96, -.98, .92 * m), (0, .98, -1.10, .98 * m), (.4, 1.06 + hump * .5, -1.12, .96 * m, .48), (.75, 1.14 + hump, -1.05, .84 * m, .48), (1.0, 1.02 + hump * .7, -.80, .66 * m), (1.2, .55, -.35, .32)], k=.06)
    neck(b, 0, nrows or [(-.8, .78, -.75, .55), (-.2, .88, -.78, .66), (.4, .78, -.72, .58), (.9, .62, -.58, .48), (1.2, .35, -.35, .3)], k=.06)
    if dewlap: n0, hd = b.p('n0.0'), b.p('head0'); b.cone('n0.0', n0 + (0, 0, -b.chest * .85), .035 * dewlap, hd + (0, -.02, -b.skull * 1.0), .02, .05, belly=.03 * dewlap)
    if legs_: leg_hoof(b, True, m=m, mus=mus, **feet); leg_hoof(b, False, m=m, mus=mus, **feet)
    hs = h.get('size', 1.); lo = h.get('long', 1.)
    if face == 'hoof': head_hoof(b, 0, pitch, **h)
    elif face == 'pig': head_pig(b, 0, pitch, **h)
    else: face(b, 0, pitch, h)
    if tail == 'stub': a, e = b.p('t0.0'), b.p('t0.1'); b.cone('t0.0', a + (0, .03, .0), .035 * stubtail * 2, e, .02 * stubtail * 2, .03)
    elif tail != 'none': tail_(b, 0, tailr)
    if lean: [b.line('body', [(.05, y + .015, b.y + B * .80), (B * .95 * m, y, b.y), (B * .6, y + .03, b.y - B * .9)], .005, .016, op='groove', amp=.007 * lean, mir=True) for y in np.arange(-.20, .24, .065)]; b.ball('body', (B * .72 * m, -b.half * .72, b.y + B * .62), (.035, .05, .03), .05, mir=True)
    if udder: b.ball('body', (0, -b.half * .62, b.y - B * 1.05), (.085, .10, .07), .04); b.cone('body', (.04, -b.half * .55, b.y - B * 1.25), .013, (.042, -b.half * .54, b.y - B * 1.45), .011, .01, mir=True)
    if before: before(b)
    scars(b, scar); b.keep = [(b.p(f'{e}{c}.foot') + (0, 0, b.limb), b.limb * 3, .5) for e in 'FB' for c in 'lr']; lump = (lambda P, N: wool * (.022 * chips(P * 15, seed, 30.) + .010 * noise(P * 30, seed) + .012) * (~np.isin(np.zeros(len(P)), [1])) * smooth(P[:, 2], b.leg * .42, b.leg * .6) * (1 - smooth(P[:, 1], b.p('head0')[1] + b.skull * -.1, b.p('head0')[1] + b.skull * .35))) if wool else (lambda P, N: rough * (.0022 * fbm(P * (50, 20, 26), 3, seed) + .003 * fbm(P * 10, 2, seed + 3))); b.grow(rough if callable(rough) else lump)
    n = coat(b, back, legs=legs, seed=seed, light=light, lightat=lightat, noise_=noise_, mat=mat)
    if pattern: marks(b, pattern, pat, seed)
    if wool: # pale wool, all but the face and the legs
        b.region(lambda b: least(b.V[:, 2] - b.leg * .52 + .05 * noise(b.V * 16, 3), (b.p('head0')[1] + b.skull * .16 - b.V[:, 1]) * 2 + .06 * noise(b.V * 22, 5)), 'FurLong@light', lambda P, N: (.80 + .20 * smooth(chips(P * 15, seed, 30.), -.1, .6))[:, None] * np.array((1., .97, .90)))
    if rump: b.region(lambda b: least((-b.soft()[:, 1] - .35) * .3, -b.half * 1.0 - b.V[:, 1], b.V[:, 2] - b.y + .10, .16 - np.abs(b.V[:, 0])), f'{mat}@light', .95)
    if patches: b.region(lambda b: fbm(b.V * 2.9 + seed + .22 * np.stack([noise(b.V * 5 + k, 7) for k in (0, 9, 18)], 1), 3, seed) + .02 * noise(b.V * 30, 2) - patches, f'{mat}@light', .96)
    if face == 'hoof': paint_hoof(b, 0, pitch, lo, light, nose, hs, muz, muzlight)
    elif finish: finish(b, 0, pitch, h)
    elif face == 'pig':
        L = lambda y: .6 + (y - .6) * lo; x, y, z, m = head_at(b, 0, pitch, hs, 3.2); b.color[m > 0] *= (1 - muz * smooth(y, .8, 1.6))[m > 0][:, None]; patch(b, 0, pitch, hs, 3.2, lambda x, y, z, n: y - L(1.96), 'SkinRough', nose); x, y, z, m = head_at(b, 0, pitch, hs, 3.2); b.color[(m > 0) & (np.abs(z + .475) < .07) & (y > .7)] *= .5; inside(b, 0, pitch, .72, -.475 * hs, thick=.055); teeth_pig(b, 0, pitch, lo, h.get('broad', 1.), tusk, hs)
    paint_lids(b, .3)
    paint_scars(b); S = B / .2; F = fur_
    if F:
        o = {'long': .07, 'wide': .055, 'droop': .7, **furk}; ln, wd, dr = o['long'], o['wide'], o['droop']; hd = b.p('head0')
        fur(b, [('body', int(330 * min(F, 1.3)), min(ln, .075), wd * 1.1, dict(flat=True))] + ([('body', int(150 * F), ln, wd, dict(droop=dr))] if ln > .08 else [(lambda P, N, r: (r == 'body') * (P[:, 2] < b.y - B * .6), int(50 * F), ln, wd, dict(droop=.9, lift=.18))]) + [ ('n0', int(110 * F), ln * 1.2, wd, dict(droop=dr)), (lambda P, N, r: np.isin(r, ['Fl', 'Fr', 'Bl', 'Br']) * (P[:, 2] > b.leg * .45), int(110 * F), ln, wd * .9, dict(droop=dr)), (lambda P, N, r: np.isin(r, ['head0', 'jaw0']) * (P[:, 1] < hd[1] + b.skull * .25), int(40 * F), ln * .7, wd * .8, dict(droop=.5, lift=.2))], seed)
    if tail == 'tuft': e = b.p('t0.4'); w = unit(e - b.p('t0.3')); q = np.random.RandomState(9); c = 30; O = unit(q.normal(size=(c, 3))); O = unit(O - w * (O @ w)[:, None] * .5); b.locks(e + O * tailr[-1] * B * .8 - w * q.uniform(0, .08, (c, 1)), O, O * .4 + w, .17 * S, .05 * S, 'Beasts_Fur@mane', 2, .9, (0, 1, 4, 5), .6, 1., bones='t0.4', lift=None)
    elif tail == 'stub' and stubtail > .3: fur(b, [('t0', 26, .09 * S * stubtail * 1.6, .045 * S, dict(droop=.6, lift=.4))], 21)
    if mane_: P, N, near = b.spots(lambda P, N: (N[:, 2] > .4) * (np.abs(P[:, 0]) < .055) * (P[:, 2] > b.y) * smooth(P[:, 1], -b.half * .3, b.half * .6) * (P[:, 1] < b.p('head0')[1] + .02), int(90 * mane_), seed + 9); b.locks(P, N, np.tile((0, -1., .8), (len(P), 1)), .11 * S * mane_ ** .5, .055, 'Beasts_Fur@mane', 2, .3, lift=.5, node='Mane')
    if spine: # bristles
        P, N, near = b.spots(lambda P, N: (N[:, 2] > .35) * (np.abs(P[:, 0]) < .07) * (P[:, 2] > b.y) * smooth(P[:, 1], -b.half * .9, b.half * .3) * (P[:, 1] < b.p('head0')[1] + b.skull * .3), int(170 * spine), seed + 9); b.locks(P, N, np.tile((0, -.8, 1.), (len(P), 1)), .10 * S * spine ** .5, .05, 'Beasts_Fur@spines', 2, .0, lift=.4, node='Spines', root=.75)
    if beard: b.frame(b.p('head0'), 0, pitch, b.skull * hs); L = .5 + (1.62 - .5) * lo; q = np.random.RandomState(5); A = np.array([b.w((q.uniform(-.14, .14), L - q.uniform(0, .5), -.62)) for _ in range(22)]); b.frame(); b.locks(A, np.tile((0, .5, -.6), (22, 1)), np.tile((0, -.05, -1.), (22, 1)), .16 * beard, .04, 'Beasts_Fur@light' if light else 'Beasts_Fur@coat', 3, .3, (0, 1, 2, 3), .7, 1., lift=None, bones='jaw0', color=(.92,) * 3)
    for st in ([horns] if isinstance(horns, str) else horns or []): horns_hoof(b, 0, st, pitch, hs, big=big)
    if after: after(b)
    b.limb = b.limb0
    if write: b.write('Beasts/' + name)
    return b
tail_ = tail
WOOLROWS = [(-1.34, .55, -.30, .45), (-1.18, 1.05, -.95, .92), (-.85, 1.24, -1.30, 1.18), (-.4, 1.24, -1.50, 1.32), (0, 1.22, -1.56, 1.36), (.4, 1.26, -1.56, 1.28), (.75, 1.34, -1.42, 1.10), (1.02, 1.20, -1.10, .86), (1.24, .6, -.4, .42)]; WOOLNECK = [(-.8, 1.05, -1.05, .80), (-.2, 1.12, -1.06, .88), (.4, .98, -.92, .78), (.9, .78, -.72, .62), (1.2, .42, -.42, .38)]
HOOF = dict(cloven=True, tone=.12)
BOARROWS = [(-1.22, .40, -.05, .22), (-1.10, .70, -.50, .52), (-.85, .90, -.80, .76), (-.4, .98, -.98, .86), (0, 1.06, -1.08, .90), (.4, 1.22, -1.12, .90, .46), (.75, 1.34, -1.06, .82, .45), (1.0, 1.22, -.85, .66), (1.2, .7, -.4, .35)]
WILD = dict(squat=True, face='pig', legs=.6, rows=BOARROWS, nrows=[(-.9, .95, -.80, .58), (-.2, 1.05, -.84, .68), (.5, .86, -.74, .62), (1.1, .62, -.60, .52), (1.5, .35, -.35, .3)], light=False, muz=.35, feet=dict(size=1.05, r=(1.9, 1.1, .82, .62, .56))); PIG = dict(squat=True, face='pig', light=False, fur_=0, stubtail=.2, nose=(.72, .42, .38), rows=[(-1.22, .50, -.05, .30), (-1.10, .84, -.62, .66), (-.85, 1.0, -.92, .92), (-.4, 1.04, -1.10, 1.02), (0, 1.04, -1.18, 1.06), (.4, 1.04, -1.14, 1.0), (.75, 1.02, -1.02, .88), (1.0, .88, -.80, .70), (1.2, .5, -.35, .4)], feet=dict(size=1.0, r=(1.8, 1.1, .84, .66, .6)), mat='SkinRough')
STAGROWS = [(-1.20, .55, .0, .32), (-1.08, .88, -.55, .66), (-.80, 1.06, -.86, .90), (-.35, 1.0, -1.08, .96), (0, .98, -1.24, 1.04), (.4, 1.08, -1.46, 1.04, .47), (.75, 1.22, -1.46, .92, .47), (1.0, 1.05, -1.10, .72), (1.2, .5, -.45, .36)]; STAGNECK = [(-.35, .85, -1.05, .60), (-.05, .82, -1.02, .66), (.25, .66, -.84, .55), (.55, .54, -.64, .45), (.85, .46, -.48, .38), (1.05, .3, -.3, .26)]
STAG = dict(head='stag', pitch=-.42, rump=True, legs=.72, muz=.4, rows=STAGROWS, nrows=STAGNECK, feet=dict(size=1.15, T=1.02, r=(2.3, 1.35, 1.05, .74, .66)), furk=dict(long=.06)); SMALL = dict(head='wolf', pitch=-.50, feet=dict(size=1.05, r=(1.9, 1.05, .82, .62, .56), tall=1.4)); GOATROWS = [(-1.22, .45, -.10, .25), (-1.10, .80, -.55, .56), (-.85, .96, -.85, .80), (-.4, .92, -1.12, .94), (0, .92, -1.28, 1.0), (.4, 1.0, -1.34, .94), (.75, 1.08, -1.22, .80), (1.0, .92, -.90, .62), (1.2, .45, -.35, .3)]
CATTLE = dict(tail='tuft', pitch=-.55, feet=dict(size=1.2)); BULL = dict(tail='tuft', pitch=-.50, build=1.10, hump=.24, dewlap=1.3, nrows=[(-.8, 1.0, -.90, .68), (-.2, 1.10, -.94, .82), (.4, .95, -.86, .74), (.9, .72, -.68, .58), (1.2, .38, -.38, .34)], feet=dict(size=1.25, T=1.12), mane_=1.)
def plume(b, seed): # a peryton has the wings and the tail of a bird
    BeastWings.feather_wing(b, seed=seed, tipdark=.55); e = b.p('t0.1'); w = unit(b.p('t0.4') - b.p('t0.0')); A = [e + (x * .10, 0, .02 * (1 - abs(x))) for x in np.linspace(-1, 1, 9)]; D = [w * 1. + (x * .55, 0, .05) for x in np.linspace(-1, 1, 9)]; b.locks(A, np.tile((0, .2, 1.), (9, 1)), D, .50, .12, 'Beasts_Feather@wings', 3, .1, (0, 1, 2, 3), .6, 1., bones='t0.2', lift=None, jitter=.05); A = [e + (x * .07, .05, .035) for x in np.linspace(-1, 1, 8)]; b.locks(A, np.tile((0, .2, 1.), (8, 1)), [w + (x * .5, 0, .10) for x in np.linspace(-1, 1, 8)], .24, .08, 'Beasts_Feather@wings', 2, .1, (4, 5, 6, 7), .6, 1., bones='t0.1', lift=None, jitter=.05)
MAKE = {
    'Boar_1': dict(seed=1, h=dict(), tusk=1., pitch=-.30, fur_=.9, furk=dict(long=.055, wide=.045), spine=1., back=.7, **WILD),
    'Boar_2': dict(seed=2, h=dict(broad=1.1, long=.92, jowl=1.1), tusk=1.5, pitch=-.36, build=1.10, hump=.12, fur_=1.3, furk=dict(long=.07, wide=.05), spine=1.7, back=.55, scar=[('body', [(.19, .10, .62), (.225, .02, .53), (.215, -.03, .46)]), ('body', [(.19, .15, .60), (.225, .07, .51), (.215, .02, .44)])], **WILD),
    'Boar_3': dict(seed=3, h=dict(broad=.92, long=1.08), tusk=.7, pitch=-.24, build=.90, fur_=.6, furk=dict(long=.045, wide=.04), spine=.7, back=.85, lean=.5, **WILD),
    'Pig_1': dict(seed=4, h=dict(ear='flop', long=.80, broad=1.12, jowl=1.15), pitch=-.28, back=.95, legs=.9, noise_=.08, **PIG),
    'Pig_2': dict(seed=5, h=dict(ear='up', long=.92, broad=1.04), pitch=-.32, build=.95, back=.9, legs=.85, patches=.16, spine=.35, **PIG),
    'Pig_3': dict(seed=19, h=dict(ear='flop', long=.88, broad=1.08, jowl=1.25), pitch=-.30, build=1.08, back=.72, legs=.8, patches=-.10, spine=.6, tusk=.35, scar=[('body', [(.22, .06, .56), (.25, -.02, .48)])], **PIG),
    'Cow_1': dict(seed=6, h=dict(earat=(.60, -.12, .46), ears=1.2, eardir=(1., -.15, .02), broad=1.12, muzzle=1.35, eye=.12), horns='cow', dewlap=1., nose=(.42, .30, .27), udder=True, patches=.05, back=.88, **CATTLE),
    'Cow_2': dict(seed=7, h=dict(earat=(.60, -.12, .46), ears=1.2, eardir=(1., -.15, .02), broad=1.08, muzzle=1.3, eye=.12), horns='long', dewlap=1.2, nose=(.12, .10, .10), udder=True, build=.96, back=.72, muz=.3, muzlight=True, fur_=1.1, furk=dict(long=.11, wide=.06, droop=1.2), **CATTLE),
    'Cow_3': dict(seed=20, h=dict(earat=(.60, -.12, .46), ears=1.2, eardir=(1., -.15, .02), broad=1.06, muzzle=1.3, eye=.125), horns='curl', dewlap=.8, nose=(.16, .12, .11), udder=True, build=.92, patches=.17, back=.80, legs=.75, lean=.6, muz=.25, **CATTLE),
    'Bull_1': dict(seed=8, h=dict(earat=(.60, -.12, .46), ears=1.2, eardir=(1., -.15, .02), broad=1.25, muzzle=1.45, long=.94, eye=.11, brow=1.6), horns='cow', big=1.2, back=.55, muz=.4, muzlight=True, **BULL),
    'Bull_2': dict(seed=9, h=dict(earat=(.60, -.12, .46), ears=1.2, eardir=(1., -.15, .02), broad=1.22, muzzle=1.4, long=.92, eye=.11, brow=1.6), horns='curl', big=1.25, back=.65, muz=.3, fur_=1.0, furk=dict(long=.10, wide=.06, droop=1.1), scar=[('body', [(.19, .12, .74), (.225, .03, .65), (.22, -.03, .58)])], **BULL),
    'Bull_3': dict(seed=21, h=dict(earat=(.60, -.12, .46), ears=1.2, eardir=(1., -.15, .02), broad=1.18, muzzle=1.4, long=.98, eye=.11, brow=1.4), horns='long', big=.95, back=.60, patches=.22, muz=.4, **{**BULL, 'build': 1.16, 'hump': .32}),
    'Goat_1': dict(seed=10, rows=GOATROWS, h=dict(long=1.0, broad=.86, muzzle=.86, arch=.02, ears=.95), horns='goat', beard=1., fur_=.7, furk=dict(long=.075, wide=.04, droop=1.1), back=.7, **SMALL),
    'Goat_2': dict(seed=11, rows=GOATROWS, h=dict(long=1.05, broad=.84, muzzle=.84, arch=.05, ears=1.2, eardir=(.7, .1, -.75)), horns='ibex', beard=1.4, fur_=1.3, furk=dict(long=.12, wide=.045, droop=1.3), back=.8, patches=.1, build=.96, **SMALL),
    'Goat_3': dict(seed=22, rows=GOATROWS, h=dict(long=.96, broad=.90, muzzle=.90, arch=.06, ears=1.05), horns='twist', beard=.7, fur_=.4, furk=dict(long=.055, wide=.04), back=.6, muz=.3, build=1.06, spine=.0, patches=.22, **SMALL),
    'Sheep_1': dict(seed=12, rows=WOOLROWS, nrows=WOOLNECK, h=dict(long=.90, broad=.88, muzzle=.92, arch=.10, ears=.9, eardir=(.95, .05, -.25)), wool=1., build=1., back=.92, light=False, legs=.42, fur_=.55, furk=dict(long=.05, wide=.05, droop=.4), stubtail=.7, nose=(.35, .22, .2), **SMALL),
    'Sheep_2': dict(seed=13, rows=WOOLROWS, nrows=WOOLNECK, h=dict(long=.95, broad=.94, muzzle=.96, arch=.13, ears=.8, eardir=(.95, .05, -.15)), wool=1.25, build=1.08, horns='ram', back=.85, light=False, legs=.36, fur_=.7, furk=dict(long=.06, wide=.05, droop=.5), stubtail=.7, nose=(.12, .1, .1), **SMALL),
    'Sheep_3': dict(seed=23, rows=WOOLROWS, nrows=WOOLNECK, h=dict(long=.92, broad=.90, muzzle=.92, arch=.12, ears=1.1, eardir=(.95, .05, -.4)), wool=.55, build=.92, legs=.6, horns='goat', back=.72, light=False, fur_=1.2, furk=dict(long=.12, wide=.05, droop=1.3), stubtail=.7, nose=(.12, .1, .1), **SMALL),
    'Stag_1': dict(seed=14, h=dict(long=1.38, broad=.98, ears=1.25), fur_=.35, back=.72, after=lambda b: antlers(b, 0, -.42, 4), **STAG),
    'Stag_2': dict(seed=15, h=dict(long=1.42, broad=1.04, ears=1.15), fur_=.9, back=.62, build=1.10, mane_=.8, after=lambda b: antlers(b, 0, -.42, 6, 1.22, spread=1.12, seed=4), scar=[('body', [(.13, .20, 1.12), (.155, .12, 1.03), (.15, .06, .96)])], **{**STAG, 'furk': dict(long=.09, wide=.05)}),
    'Stag_3': dict(seed=16, pattern='fawn', pat=.55, h=dict(long=1.30, broad=.92, ears=1.35), fur_=.25, back=.85, build=.93, after=lambda b: antlers(b, 0, -.42, 2, .80, spread=.85, seed=8, broken=1), **STAG),
    'Peryton_1': dict(seed=17, tail='feathers', wings=True, tailr=(.24, .18, .10, .06, .03), h=dict(long=1.38, broad=.96, ears=1.2), fur_=.35, back=.75, after=lambda b: (antlers(b, 0, -.42, 5, seed=3), plume(b, 5)), **STAG),
    'Peryton_2': dict(seed=18, tail='feathers', wings=True, tailr=(.24, .18, .10, .06, .03), h=dict(long=1.42, broad=1.0, ears=1.1), fur_=.8, back=.62, build=1.05, after=lambda b: (antlers(b, 0, -.42, 6, 1.12, seed=6, broken=1), plume(b, 6)), **STAG),
    'Peryton_3': dict(seed=24, tail='feathers', wings=True, tailr=(.24, .18, .10, .06, .03), h=dict(long=1.34, broad=.92, ears=1.3), fur_=.25, back=.88, build=.94, after=lambda b: (antlers(b, 0, -.42, 3, .85, seed=9, spread=.85), plume(b, 8)), **STAG),
}
def make(n): herd(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
