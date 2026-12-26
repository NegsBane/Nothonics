"""Cats of all sizes, lions, sabre cats, and the old beasts with a lion's body: manticores, sphinxes, chimeras, griffins."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *

def head_cat(b, i, pitch=-.12, long=1., ears='pointed', broad=1., eye=.155, slit=1., fierce=1., tuft=0., notch=0, size=1., ear=1.):
    """In skull radii; short in the face. long: of the muzzle."""
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .62 + (y - .62) * long; w = broad
    b.loft(H, [(-1.05, .30, -.32, .14), (-.80, .78, -.58, .62 * w), (-.35, 1.01, -.66, .90 * w), (.1, 1.02, -.60, .94 * w), (.42, .90, -.54, .82 * w), (.66, .68, -.50, .63 * w), (L(.86), .52, -.49, .47 * w), (L(1.05), .40, -.47, .39 * w), (L(1.19), .27, -.42, .31 * w), (L(1.28), .08, -.32, .16 * w)], k=.12, square=2.2)
    b.loft(J, [(-.35, -.35, -.78, .34 * w), (0, -.35, -.94, .56 * w), (.4, -.42, -.92, .52 * w), (L(.78), -.47, -.86, .40 * w), (L(1.02), -.49, -.82, .30 * w), (L(1.16), -.52, -.74, .16 * w)], k=.07, square=2.2)
    for x, y, z, r in ((.17, L(1.08), -.22, (.24, .27, .235)), (.33, .72, -.30, (.24, .34, .26))): b.ball(H, (x * w, y, z), r, .10, mir=True) # the pads with the whiskers, and cheeks
    b.ball(H, (.62 * w, .05, -.28), (.36, .52, .48), .25, mir=True); b.ball(J, (0, L(1.02), -.70), (.20, .17, .14), .1)
    b.line(H, [(.15, .35, .92), (.13, .62, .68), (.13, L(.95), .44)], .04, .14, op='groove', amp=.03, mir=True); b.line(H, [(0, L(.9), .50), (0, .5, .85)], .05, .1, op='groove', amp=.02)
    for k in range(3): b.line(H, [(.20 * w, L(1.24) - .02 * k, -.14 - .09 * k), (.36 * w, L(1.06) - .03 * k, -.15 - .09 * k)], .008, .03, op='groove', amp=.018, mir=True)
    if fierce: [b.line(H, [(.32 * w, y - .04, .08), (.22 * w, y + .04, .30), (.08, y, .46)], .02, .05, op='groove', amp=.04 * fierce, mir=True) for y in (L(.90), L(1.02))]
    b.ball(H, (0, L(1.26), .06), (.15, .09, .10), .05); b.ball(H, (.075, L(1.33), .035), (.04, .05, .03), .03, op='cut', mir=True); b.line(H, [(0, L(1.35), .0), (0, L(1.33), -.36)], .012, .035, op='groove', amp=.05)
    mouth(b, i, .52, L(1.42), -.475, .60, .05); eyes(b, H, (.44 * w, .66, .27), eye, (.55, 1, .10), tilt=18, open=(36, -36), pupil=.52 if slit < 1 else .36, slit=slit, brow=.30 * fierce)
    a = np.array((.52 * w, -.20, .74)); up = unit((.34, -.12, 1.)); fr = unit((.5, 1, .05))
    if ears == 'pointed':
        tip = a + up * .86 * ear; b.cone(H, a - up * .1, .34, tip, .05, .12, belly=.03, flat=(fr, .42), mir=True, reg='ear'); b.cone(H, a + up * .14 + fr * .18, .22, tip - up * .2 + fr * .09, .04, .05, belly=.02, flat=(unit((1, -.5, 0)), .8), op='cut', mir=True)
    else: c = a + up * .22 * ear; b.ball(H, c, (.34 * ear, .13, .34 * ear), .10, turn=(8, -18, -26), mir=True, reg='ear'); b.ball(H, c + fr * .15 + up * .04, (.23 * ear, .13, .23 * ear), .05, turn=(8, -18, -26), op='cut', mir=True)
    if notch: b.ball(H, a + up * .62 * ear + (.26, 0, 0), (.12, .4, .10), .02, op='cut')
    b.frame(); b.eartip = (a + up * .86 * ear)
def teeth_cat(b, i, pitch, long=1., broad=1., big=1., sabre=0., size=1.):
    H, J = f'head{i}', f'jaw{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); L = lambda y: .62 + (y - .62) * long; w = broad
    if sabre: fangs(b, H, [((.20 * w, L(1.12), -.36), (.24 * w, L(1.02), -.40 - 1.05 * sabre), .085)], bend=.32, sides=7)
    else: fangs(b, H, [((.185 * w, L(1.13), -.40), (.20 * w, L(1.13), -.44 - .30 * big), .058 * big ** .5)])
    fangs(b, J, [((.15 * w, L(1.06), -.54), (.17 * w, L(1.10), -.52 + .20 * big), .046)]); tooth_row(b, H, [(.22 * w, L(.96), -.44), (.34 * w, .68, -.44)], 3, .13, .055); tooth_row(b, J, [(.18 * w, L(.94), -.53), (.28 * w, .68, -.52)], 3, .12, .05, up=True); fangs(b, H, [((x, L(1.19), -.42), (x, L(1.19), -.50), .028) for x in (.035, .10)]); tongue(b, J, (0, .4, -.62), (0, L(.8), -.53), (0, L(1.05), -.54), .16 * w, .05); b.frame()
def paint_cat(b, i, pitch, long=1., light=True, eyeline=.6, size=1., skin=(.16, .09, .085)):
    L = lambda y: .62 + (y - .62) * long; P = lambda f, *a: patch(b, i, pitch, size, 2.5, f, *a)
    if light: P(lambda x, y, z, n: least(not_ear(b), most(-.34 + .08 * n - z, least(y - L(.84), -.02 + .08 * n - z, x - .05), *((least(.13 - np.hypot(x - .38, (z - .56) * 1.2), y - .5),) if long < 1.1 else ()))), 'FurShort@light', .95)
    x, y, z, m = head_at(b, i, pitch, size, 2.5); k = m > 0; r = not_ear(b) < 0; c = b.color; t = k & (y > .3) & (x > .26 + .3 * z) & (x < .34 + .35 * (z + .1)) & (z < .12) & (z > -.25) & (y < .95); c[t] *= .75; c[r & k] *= .75
    for q in range(3): c[k & (np.abs(z + .17 + .09 * q) < .022) & (y > L(.98)) & (x > .15)] *= .55 # rows of whiskers
    P(lambda x, y, z, n: least(y - L(1.22), z + .04, .17 - z, .16 - x * (1.2 - z)), 'SkinRough', skin); x, y, z, m = head_at(b, i, pitch, size, 2.5); b.color[(m > 0) & (np.abs(z + .475) < .08) & (y > .5)] *= .45; inside(b, i, pitch, .52, -.475 * size, thick=.07)
def head_man(b, i, hair='nemes', beard=False, pitch=0., size=1.):
    """A face as the stone cutters made them: calm, with an old headdress."""
    H = f'head{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size)
    b.loft(H, [(-.98, .35, -.05, .12), (-.8, .75, -.25, .52), (-.4, 1.05, -.45, .74), (.1, 1.12, -.70, .76), (.45, 1.0, -.95, .68), (.70, .74, -1.0, .54), (.84, .45, -.95, .38), (.90, .2, -.8, .2)], k=.12, square=2.2, reg='face')
    b.ball(H, (0, .70, -.86), (.27, .24, .20), .16, reg='face'); b.ball(H, (.42, .58, -.22), (.24, .24, .20), .2, mir=True, reg='face'); b.line(H, [(.52, .1, -.55), (.40, .45, -.88), (.14, .74, -1.0)], .10, .15, mir=True, reg='face')
    b.line(H, [(.13, .88, .22), (.32, .86, .30), (.52, .68, .22)], [.05, .065, .04], .10, mir=True, reg='face'); b.line(H, [(0, .90, .20), (0, .99, -.02), (0, 1.12, -.26)], [.055, .06, .085], .08, reg='face'); b.ball(H, (.085, 1.02, -.29), (.075, .10, .065), .05, mir=True, reg='face'); b.ball(H, (.055, 1.06, -.355), (.035, .05, .03), .02, op='cut', mir=True)
    b.line(H, [(0, .985, -.515), (.10, .97, -.51), (.24, .87, -.53)], [.05, .048, .02], .035, mir=True, reg='face'); b.line(H, [(0, .965, -.625), (.10, .95, -.62), (.23, .87, -.56)], [.055, .05, .02], .035, mir=True, reg='face'); b.line(H, [(0, 1.02, -.565), (.12, .98, -.562), (.26, .86, -.55)], .008, .025, op='groove', amp=.035, mir=True)
    eyes(b, H, (.33, .70, .08), .165, (.22, 1, 0), tilt=6, open=(26, -20), big=1.05, pupil=.34, k=.45, mat='Glaze@eyes', spread=72); b.ball(H, (.78, .05, -.12), (.09, .20, .27), .05, turn=(0, 0, 18), mir=True, reg='face')
    b.frame(); b.man = (i, pitch, size)
def man_colors(b, i, pitch, size, brow=.30):
    """Lips and brows, with clean borders."""
    def q(b): H = in_head(b, i, pitch) / size; return np.abs(H[:, 0]), H[:, 1], H[:, 2]
    def lips(b): x, y, z = q(b); return least(.105 - .30 * x - np.abs(z + .570 - .15 * x * x), .26 - x, y - .80)
    def brows(b): x, y, z = q(b); return least(.050 - .05 * x - np.abs(z - .33 + .5 * (x - .3) ** 2), x - .09, .56 - x, y - .5)
    b.region(lips, None, None, (.86, .58, .52)); b.region(brows, None, None, brow)
def dress_man(b, i, hair='nemes', beard=False, pitch=0., size=1.):
    H = f'head{i}'; b.frame(b.p(H), b.aside[i], pitch, b.skull * size); S = b.skull * size
    def cap():
        b.loft('body', [(-1.18, .5, -.2, .3), (-1.0, .95, -.7, .74), (-.5, 1.25, -.8, .95), (.1, 1.30, -.6, .98), (.45, 1.16, .45, .86), (.62, .98, .52, .66), (.70, .85, .60, .4)], k=.1)
        if hair == 'nemes': b.cone('body', (.82, -.1, .1), .22, (1.10, .10, -1.1), .36, .2, flat=(unit((.3, 1, 0)), .45), mir=True); b.cone('body', (.80, .15, -.9), .26, (.62, .55, -2.0), .22, .15, flat=((0, 1, 0), .4), mir=True); [b.line('body', [(.93, .3, .5 - .24 * k), (1.18, .2, .3 - .28 * k), (1.12, -.5, .35 - .26 * k)], .01, .05, op='groove', amp=.04, mir=True) for k in range(7)]
        else: b.ball('body', (0, -.35, .55), (.92, .85, .75), .2); [b.ball('body', (.80 + .10 * math.sin(k * 2), -.55 - .10 * k, .2 - .32 * k), (.30, .34, .28), .1, mir=True) for k in range(5)]; [b.ball('body', (x, -.95 - .05 * k, .1 - .36 * k), .32, .1) for k in range(5) for x in (0, .4)]
        b.ball('body', (0, .45, -.50), (.60, .75, 1.15), .10, op='cut'); b.ball('body', (0, .75, .0), (.56, .4, .52), .1, op='cut')
    b.carve(cap, 1900, 'Cloth@accent' if hair == 'nemes' else 'FurLong@mane', H, 'Mane' if hair != 'nemes' else 'Headdress', vox=S * .045, paint=(lambda P, N: np.where((np.sin((P[:, 2] - P[:, 1] * .25) * 6.28 / (.26 * S)) > 0)[:, None], 1., .38) * np.ones((1, 3))) if hair == 'nemes' else None)
    if hair == 'nemes': o = tube([Vector((x, .62 + .16 * math.cos(x * 1.7) - .25 * x * x, .66 - .06 * x * x)) for x in np.linspace(-.74, .74, 13)], .07, 6, 'Gold'); b.thing(o, H, 'Headdress')
    else: # a cap with bulls' horns
        o = lathe([(.90, .55), (.93, .7), (.88, 1.1), (.80, 1.5), (.84, 1.56), (.60, 1.68), (0, 1.72)], 18, (0, -.18, 0), mat='Cloth@accent'); b.thing(o, H, 'Headdress')
        for k in range(3): z = .72 + .25 * k; b.horn(H, [(.86, -.1, z), (.90, .45, z - .02), (.52, .82, z + .10), (.16, .84, z + .30)], [.09, .10, .075, .03], 'Gold', 6, 3, node='Headdress')
    if beard:
        def bd(): b.loft('body', [(-.2, -.62, -.9, .5), (.2, -.62, -1.35, .60), (.6, -.72, -2.2, .50), (.85, -.72, -2.35, .42), (.98, -.85, -2.2, .25)], k=.1, square=3); b.cone('body', (.62, .05, -.1), .12, (.50, .45, -.85), .17, .15, mir=True); [b.line('body', [(x, 1.05, -.85), (x * 1.05, 1.0, -2.3)], .01, .04, op='groove', amp=.05, mir=True) for x in (0, .13, .26, .39)]; [b.line('body', [(-.6, .95, -1.02 - .23 * k), (0, 1.08, -1.05 - .23 * k), (.6, .95, -1.02 - .23 * k)], .01, .04, op='groove', amp=.045) for k in range(6)]; b.ball('body', (0, 1.0, -.55), (.32, .25, .22), .08, op='cut')
        b.carve(bd, 1300, 'FurLong@mane', H, 'Mane', vox=S * .04, color=(.9,) * 3); b.line
    b.frame()
def mane(b, i, pitch, big=1., count=300, slot='mane', long=.19, seed=4, wide=.085, size=1., low=1.):
    """A lion's: around the face, down the neck and the chest. A part of its own."""
    q = np.random.RandomState(seed); hd = b.p(f'head{i}'); nr = b.p(f'n{i}.0'); ax = unit(hd - nr); S = b.skull * size; yaw = spin((0, 0, -math.degrees(b.aside[i]))); names = np.array(b.regs)
    def others(P): # not on the heads beside it
        m = np.zeros(len(P), bool)
        for j in range(b.heads):
            if j != i: a, e = b.p(f'n{j}.0'), b.p(f'head{j}'); u = e - a; f = np.clip((P - a) @ u / (u @ u), .35, 1.6); m |= np.linalg.norm(P - a - f[:, None] * u, axis=1) < b.skull * 1.35
        return m
    def dens(P, N): t = (P - nr) @ ax; H = (P - hd) @ (yaw @ spin((math.degrees(pitch), 0, 0))) / S; near = np.linalg.norm(H, axis=1) < 2.4; face = near & (H[:, 1] > .0 + .28 * np.clip(-H[:, 2], 0, 1) - .75 * np.clip(H[:, 2], 0, .7)) & (H[:, 2] > -1.15); return ((t > -b.neck * .75 * low) & (P[:, 2] > b.y - b.chest * .95 * low) & (P[:, 1] > b.half * .55) & ~face & ~others(P)) * 1.
    P, N, near = b.spots(dens, count, seed); H = (P - hd) @ (yaw @ spin((math.degrees(pitch), 0, 0))) / S; rim = np.exp(-np.maximum(0, .1 - H[:, 1]) * 2.2) * (np.linalg.norm(H, axis=1) < 2.); D = -ax * .8 + np.array((0, 0, -.75)) + N * .55; D = D + N * rim[:, None] * .9; top = smooth(N[:, 2], .3, .9)[:, None]; D = D * (1 - top) + (D + np.array((0, -.3, .5))) * top
    col = np.clip(.62 + .38 * rim + .1 * q.normal(size=len(P)), .4, 1.)[:, None] * np.ones(3); L = long * big * (1 - .35 * rim) * (1 + .35 * smooth(-N[:, 2], -.2, .7)); b.locks(P, N, D, L, wide, f'Beasts_Fur@{slot}', 3, 1.1, (0, 1, 2, 3, 4, 5), .55, 1., color=col, node='Mane', seed=seed, lift=.30, jitter=.25, curl=.15)
def cat(name, head='cat', tail='thin', seed=1, build=1., squat=False, wings=False, heads=1, tails=1, tris=6200, h={}, face='cat', fur_=.5, back=.78, legs=.9, light=True, pattern=None, pat=.45, tailr=(.24, .17, .15, .14, .10), sabre=0., mane_=0., lean=0., scar=(), pitch=-.12, limb=1., claw=.35, teeth=1., manek={}, after=None, before=None, long=False, paws=1., tuft=False, necks=1., bodymat='FurShort', vox=None, write=True, finish=None, rows=None, nrows=None, legsk={}, tailk=None, rough=1., toes=4, noise_=.07, furcolor=1.):
    tris = max(tris, 10400) if face == 'man' else tris
    b = Beast(head, tail, heads=heads, tails=tails, squat=squat, longNeck=long, wings=wings, tris=tris, vox=vox or (.0044 if heads == 1 else .0065)); m = build; b.limb0 = b.limb; b.limb *= limb; lo = h.get('long', 1.); hs = b.hs = h.get('size', 1.)
    trunk(b, rows or [(-1.22, .42, -.05, .14), (-1.10, .74, -.50, .52 * m), (-.84, .96, -.74, .76 * m), (-.45, .90, -.80, .74 * m - .06 * lean), (-.08, .84, -.98 + .1 * lean, .82 * m), (.28, .90, -1.18, .90 * m, .45), (.62, 1.12, -1.30, .92 * m, .45), (.88, 1.16, -1.20, .82 * m), (1.08, .96, -.85, .64 * m), (1.24, .5, -.4, .28)], k=.05)
    for i in range(heads): neck(b, i, nrows or [(-.60, .66 * necks, -.80, .52 * necks), (-.15, .82 * necks, -.82, .62 * necks), (.35, .70 * necks, -.62, .54 * necks), (.75, .60 * necks, -.52, .48 * necks), (1.05, .46, -.42, .40), (1.25, .2, -.2, .15)], k=.05)
    leg_front(b, **{'m': m, 'elbow': .55, 'wrist': .36, 'r': (1.9, 1.10, .80, .74), 'mus': 1.25, **legsk.get('front', {})}); leg_back(b, **{'m': m, 'stifle': (.46, .38), 'hock': .60, 'r': (1.38, .72, .68), 'mus': 1.25, **legsk.get('back', {})})
    r = b.limb * 1.12 * paws; paw(b, 'Fr', r, toes, claw, spread=1.05, **legsk.get('paw', {})); paw(b, 'Br', r * .9, toes, claw, **legsk.get('paw', {}))
    for i in range(b.tails): tail_(b, i, tailr)
    for i in range(heads):
        if face == 'cat': head_cat(b, i, pitch, **h)
        elif face == 'man': head_man(b, i, pitch=pitch, **h)
        elif callable(face): face(b, i, pitch, h)
    if lean: [b.line('body', [(.045, y + .015, b.y + b.body * .82), (b.body * .84 * m, y, b.y), (b.body * .6, y + .03, b.y - b.body * .85)], .005, .013, op='groove', amp=.005 * lean, mir=True) for y in np.arange(-.10, .22, .055)]
    if before: before(b)
    scars(b, scar); b.keep = [(b.p(f'{e}{c}.foot') + (0, .03, 0), b.limb * 2.6, .7) for e in 'FB' for c in 'lr']; b.grow(lambda P, N: rough(P, N) if callable(rough) else rough * (.0016 * fbm(P * (55, 22, 28), 3, seed) + .002 * fbm(P * 12, 2, seed + 3)))
    n = coat(b, back, legs=legs, seed=seed, light=light, noise_=noise_, mat=bodymat)
    if pattern: marks(b, pattern, pat, seed)
    for i in range(heads):
        if face == 'cat': paint_cat(b, i, pitch, lo, light, size=hs); teeth_cat(b, i, pitch, lo, h.get('broad', 1.), teeth, sabre, hs)
        elif finish: finish(b, i, pitch, h)
        elif face == 'man': f = b.reg[b.F] == b.regs.index('face'); b.fmat[f.sum(1) >= 2] = 'Skin@skin'; k = np.unique(b.F[f.sum(1) >= 2]); b.color[k] = 1.; H = in_head(b, i, pitch) / hs; x, y, z = np.abs(H[:, 0]), H[:, 1], H[:, 2]; fc = np.isin(np.arange(len(b.V)), k); man_colors(b, i, pitch, hs); dress_man(b, i, pitch=pitch, **h)
    paint_lids(b, .28 if face != 'man' else .62); paint_scars(b); half = b.half; F = fur_; names = ' '.join(f'n{i}' for i in range(heads)); S = b.body / .15
    if F: pelt(b, 300 * min(1.3, .5 + .6 * F), .050 * S, .052 * S, seed, .45, (lambda P, N, r: ~np.isin(r, names.split())) if mane_ else None); fur(b, [(names, int(150 * F * (not mane_)), .062 * F ** .5 * S, .045 * S, dict(droop=.6)), (lambda P, N, r: (r == 'body') * (P[:, 2] < b.y - b.body * .5), int(90 * F), .062 * F ** .5 * S, .045 * S, dict(droop=.9, lift=.18)), (lambda P, N, r: np.isin(r, ['Bl', 'Br', 'Fl', 'Fr']) * (N[:, 1] < -.3) * (P[:, 2] > b.leg * .4), int(70 * F), .05 * F ** .5 * S, .035 * S, dict(droop=.8, lift=.14))] + [(lambda P, N, r, i=i: (r == f'head{i}') * (np.abs(((P - b.p(f'head{i}')) / b.skull)[:, 1]) < .5) * (P[:, 2] < b.p(f'head{i}')[2] + .01) * (np.abs(N[:, 0]) > .35), int(44 * F ** .5), .055 * S * hs * F ** .3, .035 * S, dict(droop=.5, lift=.16)) for i in range(heads) if face == 'cat'], seed)
    if tail == 'tuft':
        for i in range(b.tails): e = b.p(f't{i}.4'); w = unit(e - b.p(f't{i}.3')); q = np.random.RandomState(9); n = 34; O = unit(q.normal(size=(n, 3))); O = unit(O - w * (O @ w)[:, None] * .5); b.locks(e + O * tailr[-1] * b.body * .8 - w * q.uniform(0, .07, (n, 1)), O, O * .55 + w, .15 * S, .055, 'Beasts_Fur@mane', 2, .7, (0, 1, 2, 3), .6, 1., bones=f't{i}.4', lift=None)
    elif tuft: fur(b, [(' '.join(f't{i}' for i in range(b.tails)), 130 * b.tails, .085, .05, dict(droop=.3, lift=.28))], 30)
    if mane_:
        for i in range(heads): mane(b, i, pitch, mane_, size=hs, **manek)
    if after: after(b)
    b.limb = b.limb0
    if write: b.write('Beasts/' + name)
    return b
tail_ = tail
CAT = dict(slit=.32, eye=.17); LION = dict(long=1.35, ears='round', broad=1.02, eye=.115, size=.98)
def tail_thorns(b, chain='t0', big=1., color=(1, 1, 1), sting=False):
    """What ends the tail of a manticore: thorns, or the sting of a scorpion."""
    e = b.p(chain + '.4'); w = unit(e - b.p(chain + '.3')); T = b.body * .62 * big; B = chain + '.4'; hn = lambda P, R, mir=True: b.horn(B, P, R, 'Horn@horn', 8, 4, color, tipdark=.6, mir=mir)
    if sting: o = lathe([(0, 0), (T * .30, T * .12), (T * .46, T * .45), (T * .40, T * .85), (T * .20, T * 1.15), (0, T * 1.2)], 12, mat='Chitin@horn'); o.data.transform(Matrix.Translation(e) @ Vector((0, 0, 1)).rotation_difference(Vector(w)).to_matrix().to_4x4()); b.thing(o, B); hn([e + w * T * 1.1, e + w * T * 1.6 + (0, 0, T * .30), e + w * T * 1.9 + (0, 0, -T * .10)], [T * .18, T * .11, .003], False)
    else:
        hn([e, e + w * T * .7, e + w * T * 1.6], [T * .24, T * .17, .003], False)
        for k in range(4): a = -.5 + .75 * k; d = np.array((math.sin(a + .9), 0, math.cos(a + .9))); f = e - w * T * (.05 + .28 * (k % 2)); hn([f, f + d * T * .55 + w * T * .2, f + d * T * 1.15 + w * T * .7], [T * .15, T * .11, .003])
def manticore(b, sting, wing): import BeastWings; tail_thorns(b, 't0', 1.25, sting=sting); BeastWings.skin_wing(b, **{'bonemat': 'FurShort@coat', 'mat': 'Beasts_Wing@wings', **wing})
def winged(b, **k): import BeastWings; BeastWings.feather_wing(b, **k)
def three_heads(b, i, pitch, h):
    import BeastHerd, BeastDragons
    if i == 1: head_cat(b, i, pitch, **h)
    elif i == 0: BeastHerd.head_hoof(b, i, -.35, long=.95, broad=.86, arch=.05, ears=.9, eye=.12, size=.80)
    else: BeastDragons.head_dragon(b, i, -.10, long=.80, size=.86)
def three_ends(b, i, pitch, h, horns='goat', dragon=1):
    import BeastHerd, BeastDragons; hs = h.get('size', 1.)
    if i == 1: paint_cat(b, i, pitch, h.get('long', 1.), size=hs); teeth_cat(b, i, pitch, h.get('long', 1.), h.get('broad', 1.), 1.4, 0., hs)
    elif i == 0: BeastHerd.paint_hoof(b, i, -.35, .95, True, size=.80); BeastHerd.horns_hoof(b, i, horns, -.35, .80)
    else:
        f = lambda b: least(b.W[:, [b.id[x] for x in ('n2.0', 'n2.1', 'head2', 'jaw2') if x in b.id]].sum(1) - .5 + .1 * noise(b.V * 25, 4), b.V[:, 1] - b.half * 1.05); b.region(f, 'Scales@accent', lambda P, N: (.8 + .25 * np.clip(chips(P * 40, 3), 0, 1))[:, None] * np.ones(3)); x, y, z, m = head_at(b, i, -.10, .86, 3.4); b.color[(m > 0) & (np.abs(z + .385) < .07) & (y > .4)] *= .5; inside(b, i, -.10, .42, -.385 * .86, thick=.055); BeastDragons.teeth_dragon(b, i, -.10, .80, 1., 1.1, 8, .86); BeastDragons.horns_dragon(b, i, dragon, -.10, .86)
def three_after(b, seed, big):
    from BeastWild import snake_end; snake_end(b, 't0', .56 * b.body); mane(b, 1, -.12, big, size=.98, count=330, seed=seed, low=.8); q = np.random.RandomState(4); b.frame(b.p('head0'), b.aside[0], -.35, b.skull * .80); A = np.array([b.w((q.uniform(-.14, .14), 1.55 - q.uniform(0, .5), -.62)) for _ in range(20)]); b.frame(); b.locks(A, np.tile((0, .5, -.6), (20, 1)), np.tile((0, -.05, -1.), (20, 1)), .15, .04, 'Beasts_Fur@light', 3, .3, (0, 1, 2, 3), .7, 1., lift=None, bones='jaw0', color=(.92,) * 3)
TUFTY = dict(tail='tuft', tailr=(.24, .15, .12, .10, .08)); LIONS = dict(head='lion', h=LION, **TUFTY); THORNY = dict(head='lion', tail='spiked', wings=True, tailr=(.46, .36, .30, .25, .20))
def ear_tufts(b): b.frame(b.p('head0'), 0, -.12, b.skull * b.hs); A = [b.w(np.array(b.eartip) * (m, 1, 1) - (0, 0, .12)) for m in (1, -1) for _ in range(3)]; b.frame(); b.locks(A, np.tile((0, 1., .2), (6, 1)), np.tile((0, -.15, 1.), (6, 1)), .06, .018, 'Beasts_Fur@coat', 2, 0, (0, 1, 2, 3), .25, .3, lift=None, bones='head0')
MAKE = {
    'Lion_1': dict(seed=1, mane_=1., fur_=.4, **LIONS),
    'Lion_2': dict(seed=2, build=.92, mane_=.55, fur_=.35, back=.85, **{**LIONS, 'h': dict(LION, long=1.25, broad=.95, ear=1.15)}, manek=dict(count=210, low=.55)),
    'Lion_3': dict(seed=3, build=1.08, mane_=1.25, lean=.8, fur_=.5, back=.70, **{**LIONS, 'h': dict(LION, broad=1.08, fierce=1.6, notch=1)}, teeth=1.3, manek=dict(count=360, low=1.35), scar=[('body', [(.17, -.05, .90), (.20, -.13, .82), (.195, -.19, .75)]), ('body', [(.17, .0, .90), (.20, -.08, .81), (.195, -.14, .73)])]),
    'Cat_1': dict(seed=4, h=CAT, fur_=1.5, build=1.02, tailr=(.30, .34, .34, .28, .14), tuft=True, back=.8, necks=1.08, claw=.5, teeth=.9), # long hair, thick tail
    'Cat_2': dict(seed=5, h=dict(CAT, ear=1.12, broad=.94), fur_=.25, build=.90, back=.85, lean=.3, tailr=(.20, .15, .13, .12, .09), claw=.5, teeth=.9), # sleek
    'Cat_3': dict(seed=18, h=dict(CAT, ear=.92, broad=1.08), fur_=.7, build=1.08, back=.72, tailr=(.26, .22, .20, .18, .14), claw=.5, teeth=1., pattern='stripes', pat=.5, limb=1.06, necks=1.05), # a striped one
    'Lynx_1': dict(seed=6, tail='stub', h=dict(CAT, ear=1.12), fur_=1.4, build=1.0, tailr=(.30, .22), pattern='spots', pat=.55, limb=1.12, paws=1.08, claw=.55, after=ear_tufts),
    'Lynx_2': dict(seed=7, tail='stub', h=dict(CAT, ear=1.0, broad=1.08), fur_=1.9, build=1.08, tailr=(.34, .26), pattern='spots', pat=.72, limb=1.2, paws=1.15, claw=.55, back=.88, after=ear_tufts, scar=[('body', [(.125, .15, .84), (.145, .08, .77), (.14, .03, .72)])]),
    'Lynx_3': dict(seed=19, tail='stub', h=dict(CAT, ear=1.25, broad=.96), fur_=1.0, build=.92, tailr=(.26, .20), pattern='stripes', pat=.6, limb=1.04, paws=1.04, claw=.6, back=.75, lean=.4, after=ear_tufts),
    'SabreCat_1': dict(seed=8, tail='stub', build=1.18, limb=1.22, h=dict(long=1.42, ears='round', broad=1.12, eye=.125, size=1.12, ear=.85, fierce=1.6), sabre=1., teeth=1.2, fur_=.6, tailr=(.28, .20), necks=1.22, claw=.7, paws=1.1),
    'SabreCat_2': dict(seed=9, tail='stub', build=1.14, limb=1.18, h=dict(long=1.5, ears='round', broad=1.06, eye=.125, size=1.14, ear=.9, fierce=1.8, notch=1), sabre=1.22, teeth=1.2, fur_=1.1, tailr=(.28, .20), necks=1.18, claw=.8, paws=1.12, pattern='stripes', pat=.62, back=.72, lean=.6),
    'SabreCat_3': dict(seed=20, tail='stub', build=1.26, limb=1.30, h=dict(long=1.36, ears='round', broad=1.18, eye=.125, size=1.12, ear=.8, fierce=1.4), sabre=.82, teeth=1.3, fur_=1.5, tailr=(.32, .24), necks=1.32, claw=.7, paws=1.15, pattern='spots', pat=.62, back=.78),
    'Manticore_1': dict(seed=10, build=1.05, mane_=1.1, fur_=.4, h=dict(LION, fierce=1.8), teeth=1.7, claw=.6, back=.72, after=lambda b: manticore(b, True, dict(torn=.3)), **THORNY),
    'Manticore_2': dict(seed=11, build=1.0, mane_=.8, fur_=.35, lean=1., h=dict(LION, fierce=2., notch=1, long=1.45, ear=1.2), teeth=2., claw=.8, back=.65, manek=dict(count=240), after=lambda b: manticore(b, False, dict(torn=.9, scallop=.30, fingers=3, long=1.05)), **THORNY),
    'Manticore_3': dict(seed=21, build=1.12, limb=1.1, mane_=1.35, fur_=.5, h=dict(LION, fierce=1.6, broad=1.1, long=1.2), teeth=1.5, claw=.7, back=.6, manek=dict(count=360, low=1.3), after=lambda b: manticore(b, True, dict(torn=.6, scallop=.26, deep=1.15)), pattern='stripes', pat=.6, **THORNY),
    'Sphinx_1': dict(seed=12, head='man', wings=True, face='man', h=dict(hair='nemes'), pitch=0., fur_=.25, light=True, after=lambda b: winged(b, seed=1, tipdark=.4), **TUFTY),
    'Sphinx_2': dict(seed=13, head='man', wings=True, face='man', build=1.06, h=dict(hair='nemes', beard=True), pitch=0., fur_=.25, back=.7, after=lambda b: winged(b, seed=2, long=1.08, deep=1.1, tipdark=.7), **TUFTY),
    'Sphinx_3': dict(seed=22, head='man', wings=True, face='man', build=.94, limb=.96, h=dict(hair='nemes', size=.98), pitch=0., fur_=.2, back=.82, lean=.4, pattern='spots', pat=.7, after=lambda b: winged(b, seed=5, long=1.0, deep=.92, slim=.9, tipdark=.85), **TUFTY),
    'Lamassu_1': dict(seed=14, head='man', wings=True, face='man', build=1.16, limb=1.15, h=dict(hair='horns', beard=True), pitch=0., fur_=.25, after=lambda b: winged(b, seed=3, deep=1.15, tipdark=.3), **TUFTY),
    'Lamassu_2': dict(seed=15, head='man', wings=True, face='man', build=1.10, limb=1.1, h=dict(hair='horns', beard=True, size=1.06), pitch=0., fur_=.8, back=.68, after=lambda b: winged(b, seed=4, long=.95, deep=1.0, slim=1.15, tipdark=.6), **TUFTY),
    'Lamassu_3': dict(seed=23, head='man', wings=True, face='man', build=1.22, limb=1.22, h=dict(hair='horns', beard=True, size=1.02), pitch=0., fur_=.45, back=.80, after=lambda b: winged(b, seed=6, long=1.08, deep=1.22, tipdark=.8), **TUFTY),
    'Chimera_1': dict(seed=16, head='lion', tail='lizard', heads=3, build=1.18, limb=1.12, face=three_heads, finish=three_ends, h=LION, fur_=.4, tailr=(.60, .48, .38, .30, .24), tris=11500, necks=.88, claw=.6, after=lambda b: three_after(b, 3, 1.)),
    'Chimera_2': dict(seed=17, head='lion', tail='lizard', heads=3, build=1.24, limb=1.18, face=three_heads, finish=lambda b, i, p, h: three_ends(b, i, p, h, 'ram', 3), h=dict(LION, fierce=1.7, broad=1.08), fur_=.6, back=.68, lean=.6, tailr=(.62, .50, .40, .32, .25), tris=11500, necks=.92, claw=.8, after=lambda b: three_after(b, 5, 1.25)),
    'Chimera_3': dict(seed=24, head='lion', tail='lizard', heads=3, build=1.12, limb=1.08, face=three_heads, finish=lambda b, i, p, h: three_ends(b, i, p, h, 'ibex', 4), h=dict(LION, fierce=2., notch=1), fur_=.35, back=.75, lean=1., tailr=(.56, .44, .36, .30, .24), tris=11000, necks=.84, claw=.9, after=lambda b: three_after(b, 7, .85)),
}
def make(n): cat(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
