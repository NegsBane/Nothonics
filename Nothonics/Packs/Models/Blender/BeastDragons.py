"""Dragons, many-headed snakes on legs, lizards, crocodiles: bl.sh BeastDragons.py [Dragon_1 …]
Nodes that the game may hide: Wings, Horns, Spines."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *
import BeastWings

def head_dragon(b, i, pitch=-.10, long=1., thick=1., broad=1., eye=.13, brow=1., snout=0., size=1., ridge=1., cheek=1., crest=0., gape=0., eyemat='Glaze@eyes'):
    """In skull radii. long: of the snout."""
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .6 + (y - .6) * long; t, w = thick, broad
    b.loft(H, [(-1.0, .30, -.30, .18), (-.75, .74, -.48, .60 * w), (-.3, .92, -.52, .86 * w), (.15, .88, -.46, .86 * w), (.5, .70, -.42, .70 * w), (L(.9), .50 * t, -.38, .50 * w), (L(1.35), .42 * t, -.36, .41 * w), (L(1.8), (.42 + snout) * t, -.36, .39 * w), (L(2.1), (.38 + snout) * t, -.37, .35 * w), (L(2.3), .22 * t, -.36, .26 * w), (L(2.42), -.02, -.30, .12 * w)], k=.10, square=2.7)
    g = lambda y: -gape * max(0., y - .05) * .5
    b.loft(J, [(y, t_ + g(y), b_ + g(y), w_) for y, t_, b_, w_ in [(-.55, -.12, -.50, .36), (-.15, -.24, -.86 * t, .66 * w * cheek), (.35, -.36, -.84 * t, .58 * w), (L(.95), -.39, -.70 * t, .42 * w), (L(1.5), -.39, -.62 * t, .33 * w), (L(2.0), -.39, -.64 * t, .28 * w), (L(2.26), -.41, -.55 * t, .15 * w)]], k=.08, square=2.4)
    b.ball(H, (.62 * w, -.05, -.32), (.34, .55, .46), .2, mir=True)
    for r, P in (((.10, .16, .15, .09), [(.52 * w, -.15, .72), (.60 * w, .30, .70), (.52 * w, .72, .60), (.36 * w, L(1.0), .47)]),): b.line(H, P, [x * brow for x in r], .10, mir=True) # the heavy brow
    b.line(H, [(0, -.3, .92), (0, .4, .76), (0, L(1.0), .50 * t), (0, L(1.8), (.44 + snout) * t)], [.05, .06, .05, .04], .08, reg=None); b.line(H, [(.17, .45, .72), (.15, L(1.0), .47 * t), (.14, L(1.7), (.42 + snout) * t)], .03, .10, op='groove', amp=.05 * ridge, mir=True)
    for k in range(5): y = L(.95 + .22 * k); b.ball(H, (0, y, (.50 - .02 * k + snout * smooth(np.array(y), 1., 1.8)) * t), (.09, .10, .07), .05) # knobs along the snout
    b.ball(H, (.20 * w, L(2.16), (.26 + snout) * t), (.13, .20, .12), .07, mir=True); b.ball(H, (.25 * w, L(2.27), (.27 + snout) * t), (.07, .12, .06), .04, turn=(-25, 0, -30), op='cut', mir=True)
    b.line(H, [(.52 * w, .55, -.32), (.43 * w, L(1.0), -.37), (.385 * w, L(1.5), -.34), (.37 * w, L(1.95), -.38), (.22 * w, L(2.27), -.34)], [.06, .06, .05, .065, .05], .06, mir=True); b.line(J, [(x, y, z + g(y)) for x, y, z in ((.52 * w, .5, -.46), (.40 * w, L(1.0), -.45), (.32 * w, L(1.6), -.44), (.27 * w, L(2.0), -.45))], .05, .06, mir=True)
    b.line(H, [(.50 * w, .75, .20), (.40 * w, L(1.2), .08), (.37 * w, L(1.7), .06)], .03, .08, op='groove', amp=.045 * ridge, mir=True); [b.ball(J, (.64 * w * cheek, .15 - .30 * k, -.55 + .10 * k), (.12, .20, .11), .07, mir=True) for k in range(3)]
    mouth(b, i, .42, L(2.6), -.385, .72, .045 + gape * .30, slope=-gape * .28); eyes(b, H, (.56 * w, .52, .36), eye, mat=eyemat, look=(.80, 1, .14), tilt=16, open=(26, -32), pupil=.60, slit=.25, brow=.5 * brow, rim=.45); b.frame()
def teeth_dragon(b, i, pitch=-.10, long=1., broad=1., big=1., n=9, size=1., gape=0.):
    g = lambda y: -gape * max(0., y - .05) * .5
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .6 + (y - .6) * long; w = broad; q = np.random.RandomState(3)
    tooth_row(b, H, [(.20 * w, L(2.22), -.33), (.34 * w, L(1.9), -.35), (.36 * w, L(1.4), -.33), (.44 * w, .9, -.34)], n, .20 * big, .052 * big ** .5, big={0: 1.0, 1: 1.7, 2: 1.2, 4: 1.35}); tooth_row(b, J, [(x, y, z + g(y)) for x, y, z in ((.12 * w, L(2.16), -.45), (.25 * w, L(1.95), -.44), (.29 * w, L(1.5), -.43), (.38 * w, .95, -.43))], n - 1, .18 * big, .048 * big ** .5, up=True, big={0: 1.0, 1: 1.6, 3: 1.2}); tongue(b, J, (0, .4, -.50 + g(.4)), (0, L(1.2), -.40 + g(L(1.2)) * .9), (0, L(1.95), -.42 + g(L(1.95)) * .8), .16 * w, .05); b.frame()
def horns_dragon(b, i, style=1, pitch=-.10, size=1., node='Horns', big=1.):
    H = f'head{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); h = lambda P, R, **k: b.horn(H, [tuple(np.array(P[0]) + (np.array(p) - np.array(P[0])) * big) for p in P], [r * big ** .5 for r in R], 'Horn@horn', k.pop('sides', 7), k.pop('steps', 3), node=node, tipdark=k.pop('tipdark', -.35), ring=k.pop('ring', .05), **k)
    if style in (1, 5): h([(.42, -.30, .72), (.62, -.95, 1.15), (.72, -1.75, 1.30), (.62, -2.6, 1.12)], [.25, .20, .13, .015]); h([(.66, -.25, .40), (.92, -.85, .52), (1.06, -1.55, .60)], [.15, .11, .012], ring=0); h([(.62, -.10, -.15), (.90, -.55, -.22), (1.02, -1.0, -.30)], [.10, .07, .012], ring=0)
    elif style == 2: h([(.46, -.25, .68), (.86, -.70, 1.0), (1.18, -1.05, .62), (1.22, -.80, .02), (1.14, -.20, -.18), (1.22, .28, .10)], [.24, .23, .19, .14, .08, .015], ring=.07, sides=10); h([(0, 1.95, .42), (0, 2.02, .75), (0, 1.90, 1.0)], [.10, .07, .012], ring=0, mir=False)
    elif style == 3: [h([(x, y, z), (x * 1.5 + .05, y - .45, z + zz * .5), (x * 1.85 + .06, y - 1.0 - .2 * (k == 1), z + zz)], [.12, .085, .012], ring=0) for k, (x, y, z, zz) in enumerate(((.20, -.30, .88, .55), (.46, -.32, .72, .52), (.68, -.30, .40, .26), (.74, -.24, .02, -.02), (.66, -.18, -.35, -.25)))]; h([(.30, .62, .62), (.38, .52, .92), (.42, .30, 1.10)], [.08, .055, .01], ring=0)
    elif style == 4: h([(.36, -.20, .78), (.56, -.55, 1.45), (.92, -.70, 2.05), (.98, -.45, 2.60)], [.17, .13, .09, .012]); h([(.60, -.58, 1.50), (.52, -.95, 1.85), (.50, -1.15, 2.25)], [.09, .06, .01], ring=0); h([(.86, -.68, 1.95), (1.12, -.95, 2.20), (1.22, -1.10, 2.50)], [.07, .05, .01], ring=0)
    elif style == 6: h([(.36, -.15, .80), (.40, -.35, 1.25), (.34, -.75, 1.55)], [.13, .09, .012], ring=0)
    if style in (1, 2, 4) and node == 'Horns' and b.wings: [b.horn(f'jaw{i}', [(x, y, z), (x * 1.5, y - .22, z - .22), (x * 1.7, y - .50, z - .34)], [.075, .055, .008], 'Horn@horn', 6, 3, node=node, tipdark=-.35) for x, y, z in ((.16, 1.55, -.88), (.24, 1.05, -.86), (.36, .50, -.86))] # below the chin
    if style in (1, 3, 4): h([(.14, L_, .55) for L_ in (1.15,)] + [(.16, 1.05, .78), (.17, .90, .90)], [.07, .045, .01], ring=0)
    b.frame()
def spines(b, long=.11, count=30, wide=.7, node='Spines', lean=.6, seed=1, tail_=True, mat='Horn@spines', neck_=True, off=0.):
    """Along the back, the neck and the tail: flat thorns, largest at the shoulders and the hips."""
    q = np.random.RandomState(seed); path = []
    if neck_: a, e = b.p(f'n{b.heads // 2}.0'), b.p(f'head{b.heads // 2}'); path += [e * (1 - t) + a * t for t in np.linspace(.12, .85, 8)]
    path += [np.array((0, y, b.y)) for y in np.linspace(b.half * .78, -b.half * 1.02, 14)]
    if tail_ and 't0.4' in b.id: path += [b.p(f't0.{k}') * (1 - f) + b.p(f't0.{k + 1}') * f for k in range(4) for f in (0, .5)]
    P = np.array(path); T = unit(np.gradient(P, axis=0)); run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); at = np.linspace(run[0], run[-1], count); prev = None
    for k, r in enumerate(at):
        p = np.array([np.interp(r, run, P[:, j]) for j in range(3)]); t = unit([np.interp(r, run, T[:, j]) for j in range(3)]); u = unit(np.array((0, 0, 1.)) - t * t[2]); p = p + (off * (1 if k % 2 else -1), 0, 0); h = b.tree.ray_cast(Vector(p + u * b.body * 3), Vector(-u), b.body * 3.2)
        if h[0] is None: continue
        f = k / (count - 1); big = long * (.40 + .75 * math.exp(-((f - .42) / .22) ** 2)) * (1 - .55 * smooth(np.array(f), .72, 1.)) * q.uniform(.85, 1.1) * (1.25 if k % 2 == 0 else .85); s = np.array(h[0]) - u * big * .15; w = big * wide * .55; x = np.array((1., 0, 0)); back = unit(t * lean + u); top = s + back * big; mid = s + (t * .5 * lean * .5 + u) * big * .55 + t * w * .1
        ring_ = lambda c, a, e: [c + t * a, c + x * e, c - t * a, c - x * e]; V = ring_(s, w, w * .34) + ring_(mid, w * .62, w * .2) + [top]; F = []
        for z in (0,):
            for j in range(4): a_, b_ = j, (j + 1) % 4; F += [(a_, b_, b_ + 4), (a_, b_ + 4, a_ + 4), (a_ + 4, b_ + 4, 8)]
        V = np.array(V); f3 = np.array(F); c = V.mean(0); fn = np.cross(V[f3[:, 1]] - V[f3[:, 0]], V[f3[:, 2]] - V[f3[:, 0]]); f3 = f3 if ((V[f3].mean(1) - c) * fn).sum() > 0 else f3[:, ::-1]; i = b.kd.find(Vector(s))[1]; b.bit(V, f3, mat, None, np.array([(.62,) * 3] * 4 + [(.85,) * 3] * 4 + [(1.,) * 3]), V[:, 1:] * 1., None, node, np.tile(b.W[i], (len(V), 1)))
def plates(b, P, N, size=.045, amp=.006, upto=.0):
    """Broad scales below the throat, the belly and the tail: how far they stand out, and where they are."""
    front = smooth(P[:, 1], b.half * .72, b.half * 1.0); nz = b.p('n0.0')[2]; run = P[:, 1] + front * np.minimum(0, P[:, 2] - nz) # on the chest they lie one below the other
    for i in range(b.heads):
        a, e = b.p(f'n{i}.0'), b.p(f'head{i}'); w = unit(e - a); t = (P - a) @ w; m = (t > -.05 * b.neck) & (t < b.neck * 1.05) & (np.linalg.norm(P - a - t[:, None] * w, axis=1) < b.chest); run[m] = (a[1] + t)[m]
    run = run - np.abs(P[:, 0]) * .35; u = run / size; f = u - np.floor(u); return amp * (f ** 1.5 - .5), smooth(-N[:, 2] + .85 * front * np.maximum(0, N[:, 1]) * (np.abs(P[:, 0]) < b.chest * 1.1) + .05 * fbm(P * 6, 2, 1), upto - .02, upto + .24), f
def scaly(b, big=1., seed=1, plate=.045, amp=.006, rough=1.):
    def f(P, N): h, m, _ = plates(b, P, N, plate, amp); s = chips(P * (30 / big), seed, 46.); return h * m + (1 - m) * rough * (.0045 * (s - .35) + .0032 * fbm(P * 9, 2, seed)) * smooth(N[:, 2], -.6, .2)
    return f
def paint_scales(b, back=.55, legs=.8, seed=1, plate=.045, light=True, mat='Scales', stripes=0., warm=.05, spots=0.):
    P, N = b.V, b.N; n = fbm(P * 6, 3, seed); z = (P[:, 2] - b.y) / b.body; h, m, f = plates(b, P, N, plate); back = back ** 2.2; c = back + (1 - back) * smooth(-N[:, 2] * .6 - z * .35 + .5 * n, -.75, .35); c *= 1 + .22 * n; s = chips(P * 26, seed + 2, 46.); c *= .82 + .30 * np.clip(s + .4, 0, 1)
    stripes = min(.85, stripes * 1.5); spots = min(.85, spots * 1.4)
    if stripes: c *= 1 - stripes * smooth(np.sin(P[:, 1] * 24 + 2 * n + 9 * np.abs(P[:, 0])), .2, .7) * (N[:, 2] > -.3)
    if spots: c *= 1 - spots * smooth(noise(P * 20, 5), .25, .4) * (N[:, 2] > -.3)
    L = on(b, *leg_bones(b, ('knee', 'foot'))); c = np.where(L, c * (.42 + .58 * smooth(P[:, 2] / b.leg + .06 * n, .08, .62)), c); b.color = np.stack([c, c * (1 - warm * (1 - c)), c * (1 - 2 * warm * (1 - c))], 1); b.fmat[:] = mat + '@coat'
    if light:
        w = lambda q: b.W[:, [b.id[x] for x in q if x in b.id]].sum(1); v = b.region(lambda b: least(plates(b, b.V, b.soft(), plate)[1] - .5, .5 - w(head_bones(b)), .5 - w(leg_bones(b))), ('Horn' if mat == 'Scales' else mat) + '@light'); f = plates(b, b.V[v], b.N[v], plate)[2]; q = (.38 + .62 * smooth(f, .03, .32)) * (1 - .22 * smooth(f, .75, 1.)) * (1 + .1 * fbm(b.V[v] * 6, 3, seed)) * (.80 + .20 * smooth(-b.N[v][:, 2], .1, .7)); b.color[v] = np.stack([q, q * .97, q * .90], 1)
def paint_dragon(b, i, pitch, light=True, thick=1., size=1., dark=.3, gape=0.):
    mt = b.fmat[0].split('@')[0]
    if light: patch(b, i, pitch, size, 3.4, lambda x, y, z, n: least(-.60 * thick - gape * .5 * np.maximum(0, y) + .05 * n - z, -.05 - b.soft(4)[:, 2]), mt + '@light', .9)
    x, y, z, m = head_at(b, i, pitch, size, 3.4); k = m > 0; w_ = (k * smooth(z, .1, .55) * dark * 1.4)[:, None]; b.color = b.color * (1 - w_); b.color[k & (np.abs(z + .385) < .07) & (y > .4)] *= .5; inside(b, i, pitch, .42, -.385 * size, thick=(.055 + gape * .42) * size, slope=-gape * .28, color=(.40, .10, .08))
def dragon(name, head='lizard', tail='spiked', seed=1, build=1., squat=False, wings=True, heads=1, tails=1, longNeck=False, tris=9000, h={}, horns=1, spine=.11, spinek={}, wing={}, back=.55, plate=.060, amp=.010, scale=1., teeth=1., lean=0., scar=(), pitch=-.10, limb=1., claw=.85, tailr=(.62, .50, .38, .27, .12), necks=1., stripes=0., spots=0., belly=1., after=None, vox=None, paws=1., nteeth=9, crochead=None, mat='Scales', rough=1., finish=None, rows=None, hornbig=1., deep=1., pale=0., dorsal=0., nrows=None):
    b = Beast(head, tail, heads=heads, tails=tails, squat=squat, wings=wings, longNeck=longNeck, tris=tris, vox=vox or .0062); m = build; b.limb0 = b.limb; b.limb *= limb; u = belly; hs = h.get('size', 1.); lo = h.get('long', 1.)
    trunk(b, rows or [(-1.30, .50, -.10, .28), (-1.12, .68, -.45, .55 * m), (-.84, .84, -.70, .74 * m), (-.42, .86, -.86 * u, .84 * m), (0, .90, -1.0 * u, .95 * m), (.38, .98 * deep ** .4, -1.10 * deep, .98 * m, .48), (.68, 1.06 * deep ** .5, -1.16 * deep, .92 * m, .48), (.90, .96 * deep ** .5, -1.02 * deep, .78 * m), (1.05, .66 * deep, -.72 * deep, .52 * m * deep ** .5), (1.16, .30, -.30, .22)], k=.06)
    for i in range(heads): neck(b, i, [(-.40, .60 * necks, -.80 * necks, .54 * necks), (-.12, .66 * necks, -.74 * necks, .57 * necks), (.18, .52 * necks * deep ** .3, -.52 * necks * deep ** .7, .44 * necks * deep ** .5), (.46, .43 * necks, -.40 * necks, .35 * necks), (.78, .39 * necks, -.36 * necks, .315 * necks), (1.0, .36, -.36, .31), (1.18, .1, -.12, .1)], k=.05)
    wide = squat or b.leg < .3; leg_front(b, m=m, elbow=.40 if wide else .55, wrist=.36, r=(1.7, 1.05, .74, .70), mus=1.25); leg_back(b, m=m, stifle=(.46, .40), hock=.55, r=(1.35, .74, .68), mus=1.25, thigh=.92, wideat=1.1 if wide else 1.)
    r = b.limb * 1.02 * paws; paw(b, 'Fr', r, 4, claw, splay=.25, spread=1.35, long=1.15); paw(b, 'Br', r, 4, claw, splay=.22, spread=1.30, long=1.2)
    for i in range(b.tails): tail_(b, i, tailr)
    for i in range(heads): crochead(b, i, pitch, h) if crochead else head_dragon(b, i, pitch, **h)
    if lean: [b.line('body', [(.045, y + .015, b.y + b.body * .80), (b.body * .92 * m, y, b.y), (b.body * .6, y + .03, b.y - b.body * .85)], .005, .016, op='groove', amp=.009 * lean, mir=True) for y in np.arange(-.22, .34, .07)]
    if wings: b.cone('body', (b.body * .30, b.half * .30, b.y + b.chest * .62), b.body * .22, b.p('wr.in') + (.03, 0, 0), b.body * .19, .05, mir=True); b.ball('body', (b.body * .5, b.half * .52, b.y + b.chest * .40), (b.body * .42, b.body * .6, b.body * .4), .07, mir=True)
    scars(b, scar, r=.007, amp=.008); b.keep = [(b.p(f'{e}{c}.foot') + (0, .04, 0), b.limb * 3, .6) for e in 'FB' for c in 'lr']; b.grow(scaly(b, scale, seed, plate, amp, rough))
    paint_scales(b, back, seed=seed, plate=plate, mat=mat, stripes=stripes, spots=spots)
    if pale: b.region(lambda b: least(pale + .22 * fbm(b.V * 5 + seed, 3, seed) + .10 * noise(b.V * 26, 3) - b.soft(14)[:, 2], .5 - b.W[:, [b.id[x] for x in head_bones(b)]].sum(1)), mat + '@light', lambda P, N: (.52 + .22 * chips(P * 26, seed + 2, 46.))[:, None] * (1., .98, .94))
    for i in range(heads if not finish else 0): paint_dragon(b, i, pitch, size=hs, thick=h.get('thick', 1.), gape=h.get('gape', 0.)); teeth_dragon(b, i, pitch, lo, h.get('broad', 1.), teeth, nteeth, hs, h.get('gape', 0.)); horns and horns_dragon(b, i, horns, pitch, hs, big=hornbig)
    paint_lids(b, .3)
    if finish: [finish(b, i, pitch, h) for i in range(heads)]
    if wings and horns: # spurs at the elbows and the heels
        for j, back_ in (('Fr.knee', -.6), ('Br.knee', -.8)): p0 = b.p(j); s_ = b.tree.ray_cast(Vector(p0 + (0, -.5, 0)), Vector((0, 1, 0)), .8)[0]; a = np.array(s_ if s_ is not None else p0) + (0, b.limb * .35, 0); b.horn(j, [a, a + (b.limb * .15, back_ * b.limb * 1.6, b.limb * .5), a + (b.limb * .2, back_ * b.limb * 3.0, b.limb * 1.6)], [b.limb * .5, b.limb * .36, .003], 'Horn@horn', 7, 3, tipdark=-.35)
    paint_scars(b, color=(.55, .42, .36))
    if spine: spines(b, spine, **{'seed': seed, **spinek})
    if wings: BeastWings.skin_wing(b, **{'seed': seed, **wing})
    if tail in ('spiked', 'sting'):
        e = b.p('t0.4'); w = unit(e - b.p('t0.3')); T = b.body * .62; hn = lambda P, R, mir=True: b.horn('t0.4', P, R, 'Horn@horn', 7, 3, tipdark=-.35, mir=mir); hn([e - w * .03, e + w * T * .6 + (0, 0, .01), e + w * T * 1.5], [T * .26, T * .18, .004], False)
        if tail == 'spiked': [hn([e - w * (.02 + .09 * k), e - w * (.02 + .09 * k) + (T * .6, 0, T * .25) - w * -.02, e - w * (-.03 + .09 * k) + (T * 1.25, 0, T * .62)], [T * .20, T * .14, .004]) for k in (0, 1)]
    if after: after(b)
    b.limb = b.limb0; b.write('Beasts/' + name)
tail_ = tail
def snake_neck(b): pass
LIZ = dict(tail='lizard', squat=True, wings=False, tailr=(.62, .50, .36, .22, .05))
GREAT = dict(gape=.34, eyemat='Glow@eyes', eye=.15, brow=1.35, cheek=1.12)
MAKE = {
    'Dragon_1': dict(seed=1, horns=1, hornbig=1.45, deep=1.30, h=dict(size=1.52, long=1.24, **GREAT), plate=.085, amp=.016, spine=.17, spinek=dict(count=26, wide=.8), build=1.12, limb=1.12, necks=1.52, teeth=1.15, stripes=.25, back=.42, tailr=(.92, .78, .58, .38, .16), wing=dict(long=1.48, deep=1.42, thick=1.25), tris=11000), # with long horns swept back
    'Dragon_2': dict(seed=2, build=1.32, limb=1.36, horns=2, hornbig=1.30, deep=1.36, h=dict(thick=1.26, broad=1.24, long=1.02, snout=.08, size=1.50, **{**GREAT, 'gape': .22, 'brow': 1.8}), spine=.12, spinek=dict(count=20, wide=2.0, lean=.3), back=.62, tailr=(1.08, .94, .74, .54, .28), scale=1.5, plate=.105, amp=.022, claw=1.05, teeth=1.25, wing=dict(scallop=.14, fingers=3, thick=1.75, long=1.34, deep=1.30, bone=(.8, .8, .8)), necks=1.80, tris=11000), # heavy and dark, with the horns of a ram
    'Dragon_3': dict(seed=3, build=.82, limb=.98, deep=1.16, plate=.06, amp=.012, lean=.9, horns=3, hornbig=1.55, h=dict(long=1.48, broad=.84, thick=.84, size=1.38, **{**GREAT, 'gape': .46, 'brow': 1.1}), spine=.33, spinek=dict(count=30, wide=.62, lean=.45), wing=dict(scallop=.34, long=1.58, deep=1.30, thick=1.0, skin=.62), stripes=.62, back=.75, claw=1.15, teeth=1.4, necks=1.16, tailr=(.66, .52, .38, .25, .10), tris=11000), # lean and striped, full of thorns
    'Dragon_4': dict(seed=4, build=1.02, limb=1.04, deep=1.22, plate=.08, amp=.014, horns=4, hornbig=1.35, lean=1.5, back=.60, pale=.22, h=dict(long=1.30, size=1.46, **{**GREAT, 'brow': 1.7}), spine=.10, spinek=dict(count=17, lean=1.6, wide=.7), necks=1.32, wing=dict(torn=1.25, scallop=.36, long=1.46, deep=1.40, thick=1.15, bone=(.9, .9, .9)), scar=[('body', [(.19, .22, .72), (.225, .12, .64), (.21, .04, .56)]), ('body', [(.18, .16, .74), (.22, .06, .65), (.21, -.02, .57)]), ('head0', [(.07, .98, 1.02), (.075, 1.04, 1.0), (.07, 1.10, .97)])], tailr=(.80, .64, .48, .32, .14), teeth=1.6, claw=1.15, tris=11000), # old and pale, with antlers and torn wings
    'Drake_1': dict(seed=5, horns=5, h=dict(broad=1.05), spine=.075, build=1.05, **LIZ),
    'Drake_2': dict(seed=6, horns=3, h=dict(broad=1.12, thick=1.1, long=.9), spine=.10, spinek=dict(wide=1.0, count=22), build=1.12, stripes=.45, limb=1.1, scale=1.3, **LIZ),
    'Drake_3': dict(seed=14, horns=4, h=dict(broad=.95, long=1.12, brow=1.2), spine=.13, spinek=dict(wide=.45, count=36, lean=.8), build=.95, lean=.8, spots=.4, claw=1., teeth=1.3, **LIZ),
    'Lizard_1': dict(seed=7, horns=0, h=dict(broad=1.0, brow=.35, ridge=.3, thick=.85, long=.95), spine=0, build=.98, spots=.45, scale=.7, claw=1., teeth=.6, **LIZ), # smooth
    'Lizard_2': dict(seed=8, stripes=.4, horns=6, h=dict(broad=1.1, brow=.8, long=.78, cheek=1.35), spine=.16, spinek=dict(wide=.45, count=40, lean=.35, tail_=False), build=1.0, scale=.9, teeth=.7, **LIZ), # with a crest
    'Lizard_3': dict(seed=9, horns=0, h=dict(broad=1.2, brow=.3, ridge=.2, long=.66, thick=.95, eye=.16), spine=.03, spinek=dict(wide=2.2, count=30), build=1.06, mat='SkinRough', rough=.35, spots=.65, claw=.35, teeth=.4, **LIZ), # like a newt
    'Hydra_1': dict(seed=10, tail='lizard', wings=False, heads=3, horns=6, h=dict(size=.95), build=1.14, limb=1.12, spine=.07, tris=12000, necks=.78, vox=.0078, tailr=(.70, .58, .42, .26, .06)),
    'Hydra_2': dict(seed=11, tail='lizard', wings=False, heads=3, horns=5, h=dict(size=.98, long=1.12, broad=.94, brow=1.3), build=1.18, limb=1.18, spine=.11, spinek=dict(count=24), stripes=.4, tris=12000, necks=.82, vox=.0078, lean=.6, teeth=1.4, tailr=(.72, .58, .42, .26, .06)),
    'Hydra_3': dict(seed=15, tail='lizard', wings=False, heads=3, horns=3, h=dict(size=1.0, broad=1.12, long=.90, thick=1.1), build=1.26, limb=1.24, spine=.05, spinek=dict(wide=1.6, count=26), spots=.45, tris=11500, necks=.84, vox=.0078, plate=.09, amp=.015, back=.65, tailr=(.76, .62, .46, .30, .08)),
    'LongNeck_1': dict(seed=12, tail='lizard', wings=False, squat=True, longNeck=True, horns=0, h=dict(size=.80, long=.75, brow=.3, ridge=.3), spine=0, build=1.22, limb=1.35, mat='Hide', rough=.6, claw=.5, teeth=.5, necks=.92, tailr=(.80, .60, .42, .25, .06), belly=1.15),
    'LongNeck_2': dict(seed=13, tail='lizard', wings=False, squat=True, longNeck=True, horns=6, h=dict(size=.84, long=.82, brow=.6, ridge=.5), spine=.07, spinek=dict(wide=1.2, count=36), build=1.18, limb=1.3, mat='Hide', rough=.8, stripes=.3, claw=.6, teeth=.7, necks=.95, tailr=(.80, .60, .42, .25, .06), belly=1.1),
    'LongNeck_3': dict(seed=16, tail='lizard', wings=False, squat=True, longNeck=True, horns=0, h=dict(size=.86, long=.68, brow=.4, ridge=.3, snout=.10), spine=.035, spinek=dict(wide=2.4, count=44), build=1.10, limb=1.22, mat='SkinRough', rough=.9, spots=.45, back=.7, claw=.6, teeth=.6, necks=.86, tailr=(.74, .56, .40, .24, .06), belly=1.05),
}
def make(n): dragon(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
