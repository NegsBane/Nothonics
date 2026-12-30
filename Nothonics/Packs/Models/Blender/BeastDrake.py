"""Drakes, dragons without wings: bl.sh BeastDrake.py [Drake_1 …]
Drake_1 as on the sheet, Drake_2 lean with a long neck, Drake_3 low and heavy with short horns. The body was sculpted after drake.webp (Shapes/drake.npz); horns, the frill of the
cheeks, plates and thorns are made here from places of the sheet. See AnimalsScaled.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsScaled import *

SKIN = 'Beasts_Drake'; H = 1500; h_ = H / 1000; at = Place(1., (0, .02, 0)); m = lambda x, u, v: at((x, (1.16 - u) * H, v * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.4878, body=.3677, chest=.3, length=.81, neck=.594, rise=.589, skull=.1, muzzle=.2435, limb=.13, tail=1.838, sprawl=.08, drop=-.877, sinks=-.574, dock=-.2187, hoofs=0)
LINE = [(1.80, .742), (1.83, .723), (1.86, .708), (1.89, .698), (1.92, .692), (1.95, .685), (1.975, .681), (2.02, .678)]
BELLY = [(1.74, .66), (1.655, .668), (1.605, .632), (1.566, .56), (1.538, .48), (1.516, .41), (1.485, .372), (1.44, .356), (1.3, .355), (1.25, .362), (1.15, .385), (1.05, .385), (.95, .36), (.85, .372), (.78, .372), (.7, .33), (.6, .27), (.5, .21), (.4, .162), (.3, .133), (.2, .12), (0, .126), (-.1, 0), (1.6, 0), (1.8, .4), (1.80, .625)]
FRONT = [((.272, .752), (-104, 1.848, .772)), ((.408, .752), (104, 1.848, .772)), ((.314, .712), (-44, 1.957, .74)), ((.366, .712), (44, 1.957, .74)), ((.34, .648), (0, 1.968, .681)), ((.34, .612), (0, 1.94, .642)), ((.34, .868), (0, 1.80, .858)), ((.235, .72), (-140, 1.79, .73)), ((.445, .72), (140, 1.79, .73))]
def belly(P): u = 1.16 + (P[:, 1] - .02) / h_; return np.minimum(within(BELLY, np.stack([u, P[:, 2] / h_], 1)) * h_, .165 + .06 * bell(u, 1.15, .2) + .15 * smooth(P[:, 2] / h_, .46, .60) - np.abs(P[:, 0]))

def drake(name, warp=None, bake=False, out=None, tris=9400, horn=1., thick=1., crest=1.):
    b = Beast('lizard', 'lizard', True, row=ROW); M = Mouth([m(0, u, v)[1:] for u, v in LINE])
    def guide(b):
        for u, v, rx, rz in ((1.38, .47, .25, .28), (1.17, .45, .24, .23), (.95, .45, .19, .21)): b.ball('body', m(0, u, v), (rx, .25, rz), .1)
        tail_guide(b, (.17, .115, .08, .05, .02)); N = [b.p(f'n0.{i}') for i in range(b.necks)] + [b.p('head0')]; r = (.19, .17, .155, .14)
        for i in range(b.necks): b.cone(f'n0.{i}', N[i], r[i], N[i + 1], r[i + 1], .06)
        b.ball('head0', m(0, 1.785, .77), (.15, .10, .14), .04); b.cone('head0', m(0, 1.83, .75), .12, m(0, 1.94, .71), .07, .04)
        legs_guide(b, m, ((245, 1.41, .46), (352, 1.33, .285), (368, 1.428, .08), (368, 1.56, .03)), ((235, .935, .43), (314, .90, .23), (325, .84, .06), (325, .97, .03)), r=((.13, .095, .07), (.15, .095, .065)), toe=.045, heel=(.04, .06))
    keep = [(m(0, 1.84, .75), .32, .95), (m(0, .05, .127), .18, .9)] + [(m(s * x, u, .05), .20, .75) for s in (-1, 1) for x, u in ((368, 1.52), (325, .93))]
    hang(b, 'drake', at, tris, keep, guide=guide, jaw=(b.p('jaw0'), M.share(m(0, 0, .56)[2], back=.10), 24)); M.weights(b, f'n0.{b.necks - 1}'); M.close(b)
    e = m(-101, 1.847, .772); b.eye('head0', e, .0275, (.88, .46, .05), .55, .30, rim=.4); add(b, 'drake', 'claws', at, 'Horn', on_foot, (.40, .35, .28))
    M.teeth(b, True, [(Y(u), l) for u, l in ((1.955, .026), (1.937, .018), (1.915, .024), (1.895, .018), (1.872, .018), (1.85, .014))], r=.27); M.teeth(b, False, [(Y(u), l) for u, l in ((1.946, .024), (1.925, .016), (1.905, .017), (1.883, .014))], r=.27)
    M.inside(b, color=(.40, .13, .12)); tongue(b, 'jaw0', (0, Y(1.82), M.lip(Y(1.82)) - .02), (0, Y(1.875), M.lip(Y(1.875)) - .006), (0, Y(1.935), M.lip(Y(1.935)) - .004), .036, .010, color=(.52, .20, .20))
    split(b, belly); T = TwoTone(belly, .05); f = Scales(b, 'drake', {}, SKIN, wide=1.); T.skin, T.meet, T.ragged = f, (.62, .035, 1.), lambda P: 9. * smooth(P[:, 1], -1.05, -.80) # no bright line along the tail
    mid = (1.16 - .02 / h_)
    f.fits = dict(right=Exact('drake', 'right', h_, (mid, 0)), front=Exact('drake', 'front', h_, (.34, 0), [(g, m(*p)) for g, p in FRONT]), back=Exact('drake', 'back', h_, (.34, 0)), top=Exact('drake', 'top', h_ * 1.98, (.2, mid / 1.98))); under = Exact('drake', 'bottom', h_ * 1.98, (.2, mid / 1.98)); crisp(f, .6); crisp(under, .6)
    f.allow = lambda name, P: np.where((P[:, 1] < .22) & (P[:, 2] > .25), .0, 1.) if name == 'front' else np.where(P[:, 2] < .95, 1., .0)
    def after(C, P, N, h):
        k = (smooth(-N[:, 2], .45, .8) * (np.abs(P[:, 0]) < .22))[:, None]; D = under.look(P); ok = under.inside(P)[:, None]; C = C * (1 - k * ok) + D * .85 * k * ok; d = np.abs(P[:, 2] - M.lip(P[:, 1])); near = (P[:, 1] > M.corner - .006) * (h > .5) * (1 - smooth(d, .002, .008)); return C * (1 - .75 * near[:, None])
    T.then = after; f.lay(bake=bake, after=T.after, face=.3); T.mark(b, SKIN); first = len(b.bits)
    # horns: the two great ones are the game's to show or not; the frill of the cheeks and the crown belong to the head
    g0 = m(-84, 1.76, .866); way = [m(-x, u, v) - g0 for x, u, v in ((122, 1.70, .905), (150, 1.635, .922), (162, 1.585, .945), (186, 1.542, .996))]
    b.horn('head0', [m(-52, 1.79, .80), g0 + (-.003, 0, -.01)] + [g0 + w * (1, horn, horn) for w in way], [q * thick for q in (.044, .050, .044, .034, .023, .003)], 'Horn@horn', 9, 3, ring=.045, node='Horns')
    def thorn(bone, p, q, r, mat='Horn@horn', node='body', mir=True, curl=(0., 0., .012), sides=5, back=.25): d = q - p; b.horn(bone, [p - d * back, (p + q) / 2 - np.array(curl), q], [r, r * .74, .002], mat, sides, 2, mir=mir, node=node)
    for a, c, r in (((116, 1.735, .828), (238, 1.635, .858), .027), ((124, 1.735, .770), (222, 1.655, .772), .022), ((122, 1.755, .728), (200, 1.68, .712), .018), ((118, 1.775, .700), (174, 1.725, .678), .015), ((108, 1.80, .682), (142, 1.765, .660), .012), ((112, 1.72, .800), (176, 1.655, .812), .016)): thorn('head0' if a[2] > .75 else 'head0', m(-a[0], *a[1:]), m(-c[0], *c[1:]), r)
    for a, c, r in (((52, 1.80, .850), (60, 1.758, .892), .018), ((44, 1.84, .822), (50, 1.805, .866), .015), ((34, 1.872, .792), (38, 1.842, .836), .012)): thorn('head0', m(-a[0], *a[1:]), m(-c[0], *c[1:]), r, back=.8)
    thorn('head0', m(0, 1.785, .866), m(0, 1.742, .914), .021, mir=False)
    # plates: two rows from the nape to the tip of the tail, thorns on the shoulders and elbows
    rows = []; u = 1.60
    while u > .05:
        hw = np.interp(u, (0, .09, .19, .29, .39, .49, .59, .69, .9, 1.3, 1.42, 1.6), (.009, .024, .038, .050, .062, .078, .098, .124, .16, .16, .125, .085)); w = hw * (.86 - .10 * smooth(u, .5, 1.) + .16 * bell(u, 1.30, .18)); l = (.045 + .075 * smooth(u, .05, .8)) * (1 - .36 * smooth(u, 1.36, 1.48)); rows.append((Y(u), w, l, (.012 + .042 * smooth(u, 0., .6)) * (1 + .4 * bell(u, 1.27, .14) - .30 * smooth(u, 1.36, 1.48)) * crest)); u -= l / h_ * .82
    tiles(b, f, rows, SKIN + '@spines')
    for a, c, r in (((128, 1.315, .655), (165, 1.235, .752), .040), ((158, 1.36, .635), (205, 1.305, .705), .030), ((185, 1.415, .615), (238, 1.375, .672), .026), ((196, 1.30, .600), (240, 1.235, .640), .026), ((150, 1.235, .628), (182, 1.165, .688), .028), ((222, 1.355, .580), (268, 1.30, .612), .020)): thorn('body', m(-a[0], *a[1:]), m(-c[0], *c[1:]), r * (.7 + .3 * crest), 'Horn@spines', 'Spines', sides=5)
    for a, c, r, e_ in (((412, 1.31, .275), (446, 1.262, .318), .022, 'Fr'), ((420, 1.31, .235), (446, 1.275, .262), .017, 'Fr'), ((414, 1.33, .195), (436, 1.30, .212), .013, 'Fr'), ((325, .79, .195), (328, .762, .228), .018, 'Br')): thorn(e_ + '.knee', m(-a[0], *a[1:]), m(-c[0], *c[1:]), r, 'Horn@spines', 'Spines')
    boxed(b, 0)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
HEAD = np.array((0, 1.03, 1.12))
def trim(P, wide=1., high=0., neck=(0, 0, 0), head=1.):
    P = P.copy(); x, y, z = P.T; near = 1 - smooth(np.abs(x), .24, .55); up = smooth(z, .70, 1.10) * smooth(y, .38, .85); P[:, 0] *= 1 + (wide - 1) * near * (1 - up) * bell(y, .05, .7) * smooth(z, .2, .45); P[:, 2] += high * near * (1 - up) * smooth(z, .55, .85) * bell(y, .05, .6)
    if head != 1: k = 1 - smooth(np.linalg.norm(P - HEAD, axis=1), .26, .46); P = P + (P - HEAD) * ((head - 1) * k * smooth(y, .70, .90))[:, None]
    return P + np.array(neck) * up[:, None]
MAKE = {
    'Drake_1': dict(bake=True), # as on the sheet
    'Drake_2': dict(warp=lambda P: trim(P, .88, -.03, (0, .05, .11), .92), horn=1.25, thick=.85, crest=.8), # lean, the head carried high on a longer neck
    'Drake_3': dict(warp=lambda P: trim(P, 1.16, .04, (0, -.02, -.09), 1.10), horn=.72, thick=1.2, crest=1.3), # heavy, a low broad head, short horns, great plates
}
def make(n): drake(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
