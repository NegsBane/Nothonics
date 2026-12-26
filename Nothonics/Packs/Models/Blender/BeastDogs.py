"""Wolves, dire wolves, foxes, dogs and the hound with three heads: bl.sh BeastDogs.py [Wolf_1 …]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *

def head_dog(b, i, pitch=-.16, long=1., thick=1., ear=1., earwide=1., flop=0., notch=0, broad=1., fierce=1., eye=.135, size=1.):
    """In skull radii. long: of the muzzle; thick: its depth."""
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .6 + (y - .6) * long; t = thick; w = broad
    b.loft(H, [(-1.08, .30, -.30, .12), (-.85, .72, -.55, .55 * w), (-.4, .98, -.62, .86 * w), (0, 1.02, -.56, .93 * w), (.33, .92, -.48, .80 * w), (.58, .70, -.42, .58 * w), (L(.82), .50 * t, -.38 * t, .43 * w), (L(1.2), .40 * t, -.36 * t, .36 * w), (L(1.55), .355 * t, -.35 * t, .31 * w), (L(1.80), .29 * t, -.32 * t, .27 * w), (L(1.93), .14 * t, -.24 * t, .15 * w)], k=.12, square=2.3)
    b.loft(J, [(-.40, -.30, -.70, .28), (-.05, -.30, -.84, .50 * w), (.35, -.32, -.76 * t, .46 * w), (.8, -.36 * t, -.68 * t, .34 * w), (L(1.2), -.36 * t, -.62 * t, .265 * w), (L(1.5), -.36 * t, -.57 * t, .22 * w), (L(1.66), -.38 * t, -.50 * t, .12 * w)], k=.07, square=2.2)
    b.ball(H, (.50 * w, .28, -.10), (.36, .46, .36), .22, mir=True); b.ball(H, (.62 * w, -.15, -.35), (.30, .50, .48), .3, mir=True) # cheeks
    b.line(H, [(.17, .28, .93), (.13, .62, .70), (.12, L(.95), .47 * t)], .05, .14, op='groove', amp=.035, mir=True); b.line(H, [(0, -.45, 1.02), (0, .1, 1.03), (0, .45, .85)], .03, .12, op='groove', amp=.05)
    b.line(H, [(.40 * w, .72, -.02), (.33 * w, L(1.2), .02), (.27 * w, L(1.6), .05)], .02, .08, op='groove', amp=.028, mir=True) # above the lip
    b.line(H, [(.43 * w, .62, -.34 * t), (.37 * w, L(1.1), -.36 * t), (.31 * w, L(1.5), -.36 * t), (.20 * w, L(1.78), -.30 * t)], [.06, .075, .08, .06], .07, mir=True) # the lip
    if fierce: [b.line(H, [(.36 * w, y, .10 * t), (.27 * w, y + .10, .34 * t), (.10, y + .08, .43 * t)], .02, .045, op='groove', amp=.045 * fierce, mir=True) for y in (L(.95), L(1.12), L(1.29))]
    b.ball(H, (0, L(1.93), .115 * t), (.165, .13, .135), .06); b.ball(H, (.075, L(2.02), .10 * t), (.045, .07, .05), .03, turn=(0, 0, -25), op='cut', mir=True); b.line(H, [(0, L(2.06), .10 * t), (0, L(2.0), -.12 * t)], .015, .03, op='groove', amp=.03)
    mouth(b, i, .52, L(2.1), -.375 * t, .62, .05)
    eyes(b, H, (.445 * w, .50, .40), eye, (.72, 1, .22), tilt=16, open=(30, -34), pupil=.36, brow=.30 * (.4 + .6 * fierce))
    ya = -.22; a = np.array((.50 * w, ya, .72)); up = unit((.26, -.16, 1.)); fr = unit((.42, 1, .05)); tip = a + up * 1.12 * ear
    if flop: # hangs from a fold
        m = a + up * .42; b.cone(H, a, .24 * earwide, m, .20 * earwide, .12, flat=(fr, .4), mir=True, reg='ear'); b.cone(H, m + (.05, .05, 0), .19 * earwide, m + np.array((.36, .20, -.75)) * flop, .11 * earwide, .06, belly=.07 * earwide, flat=(unit((1, .25, .35)), .3), mir=True, reg='ear')
    else:
        b.cone(H, a - up * .1, .33 * earwide, tip, .045, .14, belly=.03, flat=(fr, .42), mir=True, reg='ear'); b.cone(H, a + up * .16 + fr * .20, .19 * earwide, tip - up * .22 + fr * .10, .04, .05, belly=.03, flat=(unit((1, -.4, 0)), .75), op='cut', mir=True)
        if notch: b.ball(H, a + up * (.62 * ear) + (.24, 0, 0), (.13, .4, .10), .02, op='cut')
    b.frame()
def teeth_dog(b, i, pitch=-.16, long=1., thick=1., broad=1., size=1., big=1.):
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .6 + (y - .6) * long; t, w = thick, broad
    fangs(b, H, [((.205 * w, L(1.68), -.30 * t), (.225 * w, L(1.66), -.30 * t - .34 * big), .062 * big ** .5)]); fangs(b, J, [((.175 * w, L(1.55), -.45 * t), (.20 * w, L(1.60), -.42 * t + .25 * big), .05)])
    tooth_row(b, H, [(.24 * w, L(1.45), -.33 * t), (.30 * w, L(1.1), -.33 * t), (.36 * w, .72, -.32 * t)], 5, .13, .05, big={3: 1.5}); tooth_row(b, J, [(.17 * w, L(1.42), -.44 * t), (.21 * w, L(1.1), -.44 * t), (.28 * w, .72, -.42 * t)], 5, .12, .045, up=True); fangs(b, H, [((x, L(1.83) - abs(x) * .3, -.27 * t), (x, L(1.84) - abs(x) * .3, -.27 * t - .10), .032) for x in (.05, .12)])
    tongue(b, J, (0, .5, -.50 * t), (0, L(1.0), -.42 * t), (0, L(1.5), -.43 * t), .15 * w, .05); b.frame()
def paint_dog(b, i, pitch, light=True, dark=.5, mask=0., long=1., size=1., thick=1.):
    L = lambda y: .6 + (y - .6) * long; P = lambda f, *a: patch(b, i, pitch, size, 2.7, f, *a)
    if light: P(lambda x, y, z, n: least(not_ear(b), most(-.28 + .25 * smooth(x, .3, .5) * (y < .7) + .12 * n - z, least(y - .55, -.04 * thick + .10 * n - z, x - .1))), 'FurShort@light', .93)
    x, y, z, m = head_at(b, i, pitch, size, 2.7); k = m > 0; r = not_ear(b) < 0; c = b.color; c[k & ~r] *= (1 - dark * .55 * np.exp(-((x - .1) / .16) ** 2) * smooth(y, .4, .9) * (z > .15))[k & ~r][:, None]; c[k & ~r] *= (1 - (mask or .30) * np.exp(-((x - .5) ** 2 + (y - .55) ** 2 + (z - .40) ** 2) / .05))[k & ~r][:, None]; c[r & k] *= .72
    P(lambda x, y, z, n: least(y - L(1.81), z + .12 * thick, .36 - z, .25 - x), 'SkinRough', NOSE); x, y, z, m = head_at(b, i, pitch, size, 2.7); b.color[(m > 0) & (np.abs(z + .37 * thick) < .10) & (y > .5)] *= .4; inside(b, i, pitch, .52, -.375 * thick * size, thick=.075)
def dog(name, tail='bushy', kind='wolf', tails=1, after=None, heads=1, seed=1, build=1., tuck=1., tris=6200, head={}, light=True, fur_=1., mane=0., back=.72, legs=.82, lean=0., tailfur=1., tailr=(.30, .42, .42, .30, .10), scar=(), paws=1., claw=.5, dark=.6, pitch=-.16, limb=1., teeth=1., mask=0., shaggy=1., necks=1., slot='mane', deep=None, spots_=0., pattern=None, pat=.5):
    if deep is None: deep = 1.20 if kind == 'wolf' and tail == 'bushy' else 1.
    if deep > 1: necks *= 1.24; limb *= 1.10; tailr = (.36, .60, .66, .52, .18) if tailr == (.30, .42, .42, .30, .10) else tailr; head = {**head, 'size': head.get('size', 1.) * 1.05}
    cw = 1 + .55 * (deep - 1)
    b = Beast(kind, tail, heads=heads, tails=tails, tris=tris, vox=(.0044 if heads == 1 else .0065) * (.78 if kind == 'fox' else 1)); m = build; u = tuck; hs = head.get('size', 1.); long = head.get('long', 1.); thick = head.get('thick', 1.); b.limb0 = b.limb; b.limb *= limb
    trunk(b, [(-1.20, .46, .02, .12), (-1.10, .70, -.42, .50 * m), (-.86, .92, -.66 * u, .72 * m), (-.45, .90, -.66 * u, .72 * m - .06 * lean), (-.1, .86, -.95 * u * (.5 + .5 * deep), .80 * m), (.25, .92, -1.28 * deep, .88 * m * cw, .45), (.6, 1.10 * cw, -1.45 * deep, .90 * m * cw, .45), (.86, 1.20 * cw, -1.36 * deep, .82 * m * cw), (1.08, 1.02 * cw, -.98 * deep, .68 * m * cw), (1.26, .5, -.45, .28)], k=.05)
    for i in range(heads): neck(b, i, [(-.55, .62 * necks, -.75, .50 * necks), (-.15, .80 * necks, -.80, .60 * necks), (.35, .72 * necks, -.60, .52 * necks), (.75, .60 * necks, -.50, .47 * necks), (1.05, .46, -.42, .40), (1.25, .2, -.2, .15)], k=.05)
    leg_front(b, m=m, elbow=.55, wrist=.40, r=(1.9, 1.02, .66, .60), mus=1.2); leg_back(b, m=m, stifle=(.42, .38), hock=.66, r=(1.32, .64, .58), mus=1.2)
    r = b.limb * 1.02 * paws; paw(b, 'Fr', r, 4, claw); paw(b, 'Br', r * .92, 4, claw)
    for i in range(b.tails): tail_(b, i, tailr)
    for i in range(heads): head_dog(b, i, pitch, **head)
    if lean: [b.line('body', [(.045, y + .015, b.y + b.body * .82), (b.body * .82 * m, y, b.y), (b.body * .6, y + .03, b.y - b.body * .85)], .005, .013, op='groove', amp=.006 * lean, mir=True) for y in np.arange(-.10, .20, .048)]; b.line('body', [(0, y, b.y + b.body * .95) for y in np.linspace(-.36, .30, 12)], .006, .02, op='ridge', amp=.010 * lean)
    scars(b, scar); b.keep = [(b.p(f'{e}{c}.foot') + (0, .03, 0), .10, .7) for e in 'FB' for c in 'lr']; b.grow(lambda P, N: .0032 * shaggy * fbm(P * (55, 22, 28), 3, seed) + .004 * shaggy * fbm(P * 12, 2, seed + 3))
    n = coat(b, back, legs=legs, seed=seed, light=light); 
    if kind == 'fox':
        J = [b.id[f't{i}.{j}'] for i in range(b.tails) for j in (2, 3, 4)]; b.region(lambda b: b.W[:, J].sum(1) - .80 + .12 * noise(b.V * 34, 4), 'FurShort@light', .97); L_ = on(b, *leg_bones(b, ('knee', 'foot'))); b.color[L_] *= (.30 + .70 * smooth(b.V[:, 2] / b.leg + .15 * noise(b.V * 22, 3), .34, .62))[L_][:, None]
    if pattern: marks(b, pattern, pat, seed)
    if spots_: b.region(lambda b: least(fbm(b.V * 3.6 + seed + .2 * np.stack([noise(b.V * 6 + k, 7) for k in (0, 9, 18)], 1), 3, seed) - spots_, .5 - b.W[:, [b.id[q] for q in head_bones(b)]].sum(1)), 'FurShort@light', .95)
    for i in range(heads): paint_dog(b, i, pitch, light, dark, mask, long, hs, thick); teeth_dog(b, i, pitch, long, thick, head.get('broad', 1.), hs, teeth)
    if light: b.region(lambda b: least(b.W[:, [b.id[f'n{i}.{k}'] for i in range(heads) for k in range(2)]].sum(1) - .5, -.35 + .3 * fbm(b.V * 8, 3, seed) - b.N[:, 2]), 'FurShort@light', .92)
    paint_lids(b)
    paint_scars(b); F = fur_; sz = b.body / .16; top = lambda P, N, r: (np.isin(r, ['body'])) * smooth(N[:, 2], .1, .7); names = ' '.join(f'n{i}' for i in range(heads)); tl = ' '.join(f't{i}' for i in range(b.tails)); half = b.half
    if F:
        pelt(b, 430 * min(1.25, .35 + .65 * F) * sz ** .5, .062 * sz ** .5 * min(1.2, F ** .3), .060 * sz ** .5, seed, .42); z = [(names, int(190 * F * heads ** .6 * (1.35 if deep > 1 else 1)), .092 * F ** .5 * (1.15 if deep > 1 else 1), .050, dict(droop=.6, lift=.15)), (lambda P, N, r: np.isin(r, ['body', 'Fl', 'Fr']) * smooth(P[:, 1], half * .45, half * .8) * (P[:, 2] > b.y - .10), int(70 * F), .080 * F ** .5, .055, dict(lift=.13)), (lambda P, N, r: (r == 'body') * (P[:, 2] < b.y - b.body * .55), int(70 * F), .075 * F ** .5, .05, dict(droop=.9, lift=.22)),
             (lambda P, N, r: np.isin(r, ['Bl', 'Br']) * (N[:, 1] < -.2) * (P[:, 2] > .40) , int(56 * F), .068 * F ** .5, .045, dict(droop=.8, lift=.16)), (lambda P, N, r: np.isin(r, ['Fl', 'Fr']) * (N[:, 1] < -.3) * (P[:, 2] > .2) * (P[:, 2] < .55), int(26 * F), .042 * F ** .5, .03, dict(droop=.8, lift=.14))]
        for i in range(heads):
            hd = b.p(f'head{i}'); z.append((lambda P, N, r, hd=hd, i=i: np.isin(r, [f'head{i}']) * (np.linalg.norm(P - hd, axis=1) < b.skull * hs * 1.15) * (P[:, 2] < hd[2] + .04) * (P[:, 1] < hd[1] + b.skull * .3) * (np.abs(N[:, 0]) > .3), int(46 * F), .062 * F ** .5 * hs, .040, dict(droop=.5, lift=.18)))
        fur(b, z, seed)
        if tail == 'bushy' and tailfur: fur(b, [(tl, int((130 if deep == 1 else 170) * tailfur * b.tails ** .6), lambda p: (.115 if deep == 1 else .14) * tailfur ** .5 * (1.1 if p[1] > -.85 else .9), .058, dict(droop=.35, lift=.30))], seed + 40)
    if kind == 'fox': # and long white hair at the end
        for i in range(b.tails): e = b.p(f't{i}.4'); w = unit(e - b.p(f't{i}.3')); q = np.random.RandomState(9 + i); k = 34 if b.tails == 1 else 12; O = unit(q.normal(size=(k, 3))); O = unit(O - w * (O @ w)[:, None]); s_ = q.uniform(0, 1, (k, 1)); b.locks(e + O * tailr[-2] * b.body * (1.5 if b.tails == 1 else .9) * s_ - w * (.16 if b.tails == 1 else .12) * s_, O, O * .34 + w, (.17 if b.tails == 1 else .11) * tailfur ** .5, .06, 'Beasts_Fur@light', 2, .3, (0, 1, 2, 3), .82, 1., bones=f't{i}.4', lift=None)
    if mane: # stands up along the neck and back; a part of its own
        P, N, near = b.spots(lambda P, N: (N[:, 2] > .45) * (np.abs(P[:, 0]) < .05) * smooth(P[:, 1], -half * .6, half) * (P[:, 2] > b.y) * (P[:, 1] < b.p('head0')[1] - .62 * b.skull * hs), int(90 * mane), seed + 9); b.locks(P, N, np.tile((0, -1., .75), (len(P), 1)), .15 * mane ** .5, .07, f'Beasts_Fur@{slot}', 2, .2, color=(.95,) * 3, lift=.5, node='Mane')
    if after: after(b)
    b.limb = b.limb0; b.write('Beasts/' + name)
tail_ = tail

def snake_tail(b):
    from BeastWild import snake_end; snake_end(b, 't0', .56 * b.body)
MAKE = {
    'Wolf_1': dict(seed=1),
    'Wolf_2': dict(seed=2, build=.93, lean=1., fur_=.7, mane=.6, back=.62, head=dict(notch=1, fierce=1.3, eye=.125), scar=[('head0', [(.045, .74, 1.035), (.062, .80, .985), (.075, .84, .93)]), ('body', [(.13, .02, .80), (.155, -.05, .74), (.15, -.09, .69)]), ('body', [(.125, .06, .80), (.15, -.01, .73), (.145, -.05, .67)])], teeth=1.25, tailfur=.7),
    'Wolf_3': dict(seed=3, build=.90, tuck=1.15, fur_=.8, back=.80, head=dict(ear=1.18, long=1.08, broad=.92, fierce=.5), limb=.94, tailfur=.9),
    'Wolf_4': dict(seed=4, build=1.10, fur_=1.45, mane=1.2, back=.70, shaggy=1.6, head=dict(ear=.92, broad=1.08), necks=1.10, tailfur=1.4, legs=.9),
    'DireWolf_1': dict(seed=5, build=1.28, limb=1.25, fur_=1.35, mane=1.6, back=.55, shaggy=1.6, necks=1.22, head=dict(size=1.16, broad=1.12, thick=1.12, fierce=1.6, ear=.85), teeth=1.7, claw=.75, paws=1.1, tailfur=1.2, legs=.7),
    'DireWolf_2': dict(seed=6, build=1.20, limb=1.20, fur_=1.0, mane=2.0, lean=1., back=.60, shaggy=1.4, necks=1.16, head=dict(size=1.18, broad=1.05, thick=1.06, long=1.12, fierce=1.8, ear=.95, notch=1), teeth=1.9, claw=.85, paws=1.1, scar=[('head0', [(-.05, .74, 1.03), (-.07, .80, .985), (-.085, .85, .92)]), ('body', [(.16, .22, .84), (.19, .14, .76), (.185, .08, .70)])]),
    'DireWolf_3': dict(seed=18, build=1.34, limb=1.32, fur_=1.7, mane=1.1, back=.68, shaggy=2., necks=1.30, head=dict(size=1.14, broad=1.18, thick=1.18, long=.92, fierce=1.5, ear=.75, notch=1), teeth=1.6, claw=.8, paws=1.16, tailfur=1.5, legs=.8),
    'HellHound_1': dict(tail='thin', seed=7, build=1.02, limb=1.10, fur_=.45, mane=.9, lean=1.3, back=.6, light=True, dark=.8, tailr=(.28, .18, .13, .09, .04), head=dict(ear=1.05, fierce=1.9, broad=1.04, eye=.13), teeth=1.7, claw=.9, necks=.95),
    'HellHound_2': dict(tail='thin', seed=8, build=.92, limb=1.02, fur_=.18, mane=1.5, lean=1.8, tuck=1.3, back=.6, light=True, dark=.7, tailr=(.24, .16, .12, .08, .03), head=dict(ear=1.35, long=1.12, fierce=1.7, broad=.95), teeth=2.0, claw=1.1, necks=.86, scar=[('body', [(.12, -.02, .79), (.15, -.09, .72), (.14, -.13, .66)])]),
    'HellHound_3': dict(tail='thin', seed=19, build=1.16, limb=1.22, fur_=.7, mane=2.2, lean=.6, back=.5, light=True, dark=.8, tailr=(.32, .24, .18, .12, .05), head=dict(ear=.8, long=.86, thick=1.2, fierce=2., broad=1.18, eye=.13, notch=1), teeth=1.9, claw=1., necks=1.12),
    'Dog_1': dict(tail='thin', seed=9, spots_=.10, build=.95, fur_=.12, back=.85, light=True, tuck=1.15, mask=.5, tailr=(.30, .20, .15, .11, .06), head=dict(flop=1.0, long=1.02, fierce=0, earwide=1.15, broad=.95, eye=.14), claw=.3, teeth=.7, necks=.84),
    'Dog_2': dict(tail='thin', seed=10, build=1.22, limb=1.22, fur_=.12, back=.85, mask=.6, dark=.9, tailr=(.34, .26, .20, .14, .07), head=dict(flop=.7, long=.72, thick=1.35, broad=1.22, fierce=.9, earwide=1.0, size=1.05), claw=.35, teeth=.8, necks=1.12),
    'Dog_3': dict(tail='thin', seed=11, build=1.02, fur_=1.7, shaggy=1.8, back=.75, tailfur=0, tailr=(.34, .34, .30, .22, .10), head=dict(flop=.6, long=.92, broad=1.05, fierce=0, earwide=1.0), claw=.3, teeth=.6, necks=1.0, after=lambda b: fur(b, [('t0', 110, .12, .06, dict(droop=.5, lift=.4))], 5)),
    'Fox_1': dict(kind='fox', seed=12, build=.95, fur_=.75, back=.85, legs=.30, tailr=(.34, .62, .72, .55, .2), tailfur=1.1, head=dict(ear=1.18, earwide=1.15, long=.98, thick=.82, broad=.90, fierce=.2, eye=.145), claw=.35, teeth=.7, paws=.95, dark=.35),
    'Fox_2': dict(kind='fox', seed=13, build=1.04, fur_=1.15, back=.75, legs=.30, tailr=(.38, .70, .80, .62, .22), tailfur=1.5, head=dict(ear=1.05, earwide=1.2, long=.92, thick=.86, broad=.98, fierce=.3, eye=.14, notch=1), claw=.35, teeth=.7, dark=.3, mane=.4, slot='coat'),
    'Fox_3': dict(kind='fox', seed=20, build=.86, fur_=.55, back=.80, legs=.35, lean=.5, limb=.92, tailr=(.30, .52, .60, .46, .16), tailfur=.8, head=dict(ear=1.35, earwide=1.1, long=1.06, thick=.78, broad=.84, fierce=.2, eye=.15), claw=.35, teeth=.7, dark=.4),
    'Kitsune_1': dict(kind='fox', tails=9, seed=14, build=.95, fur_=.8, back=.85, legs=.45, tailr=(.26, .44, .52, .42, .14), tailfur=1.6, head=dict(ear=1.3, earwide=1.1, long=1.05, thick=.80, broad=.88, fierce=.3, eye=.15), claw=.4, teeth=.7, dark=.2),
    'Kitsune_2': dict(kind='fox', tails=9, seed=15, build=1.02, fur_=1.2, back=.92, legs=.8, tailr=(.24, .40, .56, .50, .16), tailfur=1.8, head=dict(ear=1.15, earwide=1.2, long=.98, thick=.84, broad=.92, fierce=.6, eye=.14), claw=.5, teeth=.9, dark=.2, mane=.9, slot='light'),
    'Kitsune_3': dict(kind='fox', tails=9, seed=21, build=.88, fur_=.6, back=.70, legs=.3, limb=.92, tailr=(.20, .34, .44, .50, .20), tailfur=1.3, head=dict(ear=1.45, earwide=1.0, long=1.12, thick=.76, broad=.84, fierce=.4, eye=.155), claw=.5, teeth=.8, dark=.5),
    'Cerberus_1': dict(tail='lizard', heads=3, seed=16, build=1.30, limb=1.30, fur_=.42, back=.65, lean=.6, dark=.8, tailr=(.62, .52, .42, .33, .28), head=dict(fierce=1.8, broad=1.08, ear=.9, thick=1.1), teeth=1.7, claw=.9, necks=.86, tris=11500, after=snake_tail),
    'Cerberus_2': dict(tail='lizard', heads=3, seed=17, build=1.36, limb=1.34, fur_=.85, mane=2.2, back=.58, dark=.7, shaggy=1.6, tailr=(.62, .52, .42, .33, .28), head=dict(fierce=1.5, broad=1.18, long=.88, ear=.85, thick=1.22, notch=1), teeth=1.8, claw=.9, necks=.90, tris=11500, after=snake_tail),
    'Cerberus_3': dict(tail='lizard', heads=3, seed=22, build=1.24, limb=1.24, fur_=.25, mane=1., back=.55, lean=1.4, dark=.9, tailr=(.58, .48, .38, .30, .26), head=dict(fierce=2., broad=1.0, long=1.12, ear=1.15, thick=1.0), teeth=2.1, claw=1.1, necks=.80, tris=11000, after=snake_tail, scar=[('body', [(.17, .10, .84), (.205, .02, .76), (.20, -.04, .69)]), ('body', [(.17, .16, .82), (.205, .08, .74), (.20, .02, .67)])]),
}
def make(n): dog(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
