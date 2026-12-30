"""Dragons: bl.sh BeastDragon.py [Dragon_1 …]
Dragon_1 as on the sheet, Dragon_2 lean with swept horns, Dragon_3 heavy with short thick horns, Dragon_4 long-necked with a high crest. The body was sculpted after dragon.webp
(Shapes/dragon.npz); horns, spines and wings are made here from places of the sheet, as parts of their own: Horns, Spines, Wings. See AnimalsScaled.py and AnimalsWings.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from AnimalsWings import *

SKIN, WEB = 'Beasts_Dragon', 'Beasts_DragonWing'; H = 1790; h_ = H / 1000; at = Place(1.); m = lambda x, u, v: at((x, (1.2 - u) * H, v * H))[0]; Y = lambda u: m(0, u, 0)[1]
ROW = dict(leg=.5836, body=.339, chest=.4, length=.90, neck=.6244, rise=.8819, skull=.15, muzzle=.256, limb=.15, tail=1.949, sprawl=0., span=2.116, drop=-.5914, sinks=-.498, dock=-.2217, hoofs=0)
BOX = (.67, .38, 1.27, .84) # the wing on the sheet's view from above
LINE = [(1.735, .764), (1.765, .757), (1.795, .738), (1.825, .725), (1.855, .714), (1.885, .706), (1.93, .702)]
BELLY = [(1.70, .686), (1.645, .69), (1.603, .665), (1.576, .61), (1.555, .52), (1.535, .43), (1.505, .355), (1.46, .325), (1.35, .33), (1.2, .335), (1.08, .335), (.95, .32), (.85, .325), (.75, .30), (.65, .26), (.55, .222), (.45, .188), (.35, .158), (.25, .142), (0, .145), (-.1, .0), (1.5, .0), (1.9, .3), (1.72, .60)] # the plates of throat, belly and tail, from the side
FRONT = [((.842, .787), (-95, 1.786, .789)), ((.934, .787), (95, 1.786, .789)), ((.862, .732), (-52, 1.875, .755)), ((.914, .732), (52, 1.875, .755)), ((.888, .698), (0, 1.89, .703)), ((.888, .672), (0, 1.87, .690)), ((.888, .885), (0, 1.73, .885)), ((.806, .77), (-128, 1.72, .77)), ((.970, .77), (128, 1.72, .77))]
def belly(P): u = 1.2 + P[:, 1] / h_; return np.minimum(within(BELLY, np.stack([u, P[:, 2] / h_], 1)) * h_, np.where(P[:, 2] > .62 * h_, .3, .155 + .06 * bell(u, 1.2, .2)) - np.abs(P[:, 0]))
def beside(P): # the wing hangs before the flank on the sheet: what lies behind it takes the scales below
    u, v = 1.2 + P[:, 1] / h_, P[:, 2] / h_; k = smooth(u, .98, 1.03) * (1 - smooth(u, 1.27, 1.33)); lim = .455; w = np.where((v > lim) & (P[:, 2] < 1.10), lim - (v - lim) * .9, v); return np.stack([P[:, 0], P[:, 1], (v * (1 - k) + w * k) * h_], 1)

def dragon(name, warp=None, bake=False, out=None, tris=9600, horns='swept', crest=1., wing=1.):
    b = Beast('lizard', 'spiked', wings=True, row=ROW); M = Mouth([m(0, u, v)[1:] for u, v in LINE])
    def guide(b):
        for u, v, rx, rz in ((1.40, .43, .22, .30), (1.2, .40, .20, .24), (1.0, .41, .19, .22)): b.ball('body', m(0, u, v), (rx, .26, rz), .1)
        tail_guide(b, (.19, .125, .08, .05, .02)); N = [b.p(f'n0.{i}') for i in range(b.necks)] + [b.p('head0')]; r = (.19, .15, .13, .12)
        for i in range(b.necks): b.cone(f'n0.{i}', N[i], r[i], N[i + 1], r[i + 1], .06)
        b.ball('head0', m(0, 1.72, .80), (.13, .11, .15), .04); b.cone('head0', m(0, 1.75, .78), .11, m(0, 1.87, .73), .06, .04)
        legs_guide(b, m, ((200, 1.43, .43), (278, 1.388, .262), (286, 1.462, .07), (286, 1.57, .025)), ((220, .985, .40), (284, .96, .21), (286, .915, .06), (286, 1.03, .025)), r=((.12, .085, .06), (.15, .085, .06)), heel=(.03, .05))
    keep = [(m(0, 1.78, .77), .33, .95), (m(0, .05, .15), .2, .9)] + [(m(s * 286, u, .04), .20, .75) for s in (-1, 1) for u in (1.52, .99)]
    hang(b, 'dragon', at, tris, keep, guide=guide, jaw=(b.p('jaw0'), M.share(m(0, 0, .60)[2], back=.10), 24)); M.weights(b, f'n0.{b.necks - 1}'); M.close(b)
    e = m(-82, 1.7865, .789); b.eye('head0', e, .0285, (.86, .50, .06), .55, .30, rim=.4); add(b, 'dragon', 'claws', at, 'Horn', on_foot, (.44, .35, .28))
    M.teeth(b, True, [(Y(u), l) for u, l in ((1.878, .030), (1.858, .020), (1.835, .024), (1.812, .020), (1.79, .017), (1.77, .014))], r=.26); M.teeth(b, False, [(Y(u), l) for u, l in ((1.869, .026), (1.847, .017), (1.823, .017), (1.80, .015))], r=.26)
    M.inside(b, color=(.40, .13, .12)); tongue(b, 'jaw0', (0, Y(1.76), M.lip(Y(1.76)) - .02), (0, Y(1.81), M.lip(Y(1.81)) - .006), (0, Y(1.862), M.lip(Y(1.862)) - .004), .034, .010, color=(.52, .20, .20))
    split(b, belly); T = TwoTone(belly, .05); f = Scales(b, 'dragon', {}, SKIN, wide=1.); T.skin, T.meet, T.ragged = f, (.62, .035, 1.), lambda P: 9. * smooth(P[:, 1], -1.15, -.85) # no bright line along the tail
    f.fits = dict(right=Exact('dragon', 'right', h_, (1.2, 0), other=beside), front=Exact('dragon', 'front', h_, (.888, 0), [(g, m(*p)) for g, p in FRONT]), back=Exact('dragon', 'back', h_, (.885, 0)), top=Exact('dragon', 'top', h_ * 1.9, (.63, .6316))); under = Exact('dragon', 'bottom', h_ * 1.9, (.663, .6316)); crisp(f, .6); crisp(under, .6)
    f.allow = lambda name, P: np.where((P[:, 1] < .30) & (P[:, 2] > .3), .0, 1.) if name == 'front' else np.where(P[:, 2] < 1.0, 1., .0)
    def after(C, P, N, h):
        k = (smooth(-N[:, 2], .45, .8) * (np.abs(P[:, 0]) < .20))[:, None]; D = under.look(P); ok = under.inside(P)[:, None]; C = C * (1 - k * ok) + D * .85 * k * ok; d = np.abs(P[:, 2] - M.lip(P[:, 1])); near = (P[:, 1] > M.corner - .006) * (h > .5) * (1 - smooth(d, .002, .008)); return C * (1 - .75 * near[:, None])
    T.then = after; f.lay(bake=bake, after=T.after, face=.3); T.mark(b, SKIN)
    # horns: two great ones, the frill of the cheeks, one on the crown, two under the chin
    s_ = dict(swept=(1., 1., 1.), back=(1.25, .55, .85), thick=(.72, 1.1, 1.25), high=(1.15, 1.5, .9))[horns]; g0 = m(-80, 1.715, .868); way = [m(-x, u, v) - g0 for x, u, v in ((122, 1.665, .905), (148, 1.605, .925), (150, 1.555, .948), (172, 1.515, .992))]
    b.horn('head0', [m(-52, 1.735, .80), g0 + (-.004, .0, -.012)] + [g0 + w * (1, s_[0], s_[1] if i > 0 else 1) for i, w in enumerate(way)], [q * s_[2] for q in (.044, .049, .040, .031, .020, .003)], 'Horn@horn', 9, 3, ring=.045, node='Horns')
    for a, c, r in (((118, 1.705, .822), (182, 1.605, .857), .021), ((124, 1.695, .782), (190, 1.622, .793), .018), ((114, 1.705, .742), (166, 1.648, .748), .014), ((104, 1.715, .712), (142, 1.672, .720), .011)):
        p, q = m(-a[0], *a[1:]), m(-c[0], *c[1:]); b.horn('head0', [p - (q - p) * .15, (p + q) / 2 + (.012, 0, -.012), q], [r, r * .72, .002], 'Horn@horn', 5, 2, node='Horns')
    p = m(0, 1.722, .878); b.horn('head0', [p, p + (0, -.02, .045), p + (0, -.06, .085 * crest)], [.020, .012, .002], 'Horn@horn', 5, 2, mir=False, node='Horns')
    for u, l in ((1.862, .045), (1.835, .032)): p = m(-22, u, .694); b.horn('jaw0', [p, p + (.002, -.012, -l * .5), p + (.0, -.03, -l)], [.010, .007, .001], 'Horn@horn', 4, 1, node='Horns')
    # spines from the nape to the tip of the tail, on elbows and heels
    def spine(p, d, l, r, bone=None, mir=False): i = b.kd.find(Vector(p))[1]; b.horn(bone or list(b.id)[int(np.argmax(b.W[i]))], [p - d * r * .6, p + d * l * .5 + (0, 0, .004), p + d * l], [r, r * .62, .0015], 'Horn@spines', 4, 1, mir=mir, node='Spines')
    neck = [(1.60, .868, 1.545, .884), (1.565, .842, 1.495, .846), (1.528, .795, 1.462, .794), (1.502, .745, 1.442, .744), (1.482, .698, 1.425, .702), (1.458, .652, 1.405, .662), (1.42, .612, 1.372, .632)]
    for u, v, u1, v1 in neck: p, q = m(0, u, v), m(0, u1, v1); p = p - unit(q - p) * .035; spine(p, unit(q - p), np.linalg.norm(q - p) * (.6 + .4 * crest), .023)
    u = 1.37
    while u > .05:
        z = onto(b, 0., Y(u)); long = (.075 * smooth(u, .02, .35) + .03 + .022 * bell(u, .17, .06)) * crest * (1 - .25 * bell(u, 1.2, .15)); n = z[1]
        if z[0] is not None: spine(z[0] - n * .004, unit(n + (0, -1.0, .1)), long * 1.15, .010 + .013 * smooth(u, .02, .5))
        u -= .031 + .021 * smooth(u, .05, .6)
    for x, a, c, l, e_ in ((284, (1.358, .25), (1.30, .278), .085, 'Fr'), (286, (1.365, .215), (1.325, .222), .06, 'Fr'), (286, (1.38, .175), (1.345, .180), .05, 'Fr'), (286, (.865, .175), (.842, .205), .07, 'Br')): p, q = m(-x, *a), m(-x, *c); spine(p, unit(q - p), l, .013, e_ + '.knee', True)
    for u in (.19, .145, .10, .06): p = b.tree.ray_cast(Vector((1, Y(u), m(0, 0, .148)[2])), Vector((-1, 0, 0)), 2.)[0]; spine(np.array(p), unit((1, -.9, .15)), .045, .008, None, True) if p is not None else 0
    # the wings, after the view from above; heights as from the front
    W_ = lambda u, v, z: np.array(((u - .63) * h_ * 1.9 * wing, (v * 1.9 + .06 - 1.2) * h_, z * h_)); box = BOX
    if bake: web('dragon', WEB, box)
    L = f.layout['trunk side']; hang_uv = lambda uv, run: picture(f, np.stack([np.zeros(len(uv)), Y(1.31) - uv[:, 1] * .42, m(0, 0, .405)[2] + .16 * (np.abs(2 * uv[:, 0] - 1) - .5)], 1), 'side', 'trunk')
    wings(b, W_, box, SKIN + '@coat', hang_uv)
    boxed(b, 0)
    if warp: bend(b, warp)
    b.write(out or 'Beasts/' + name)
def wings(b, W_, box, skin, hang_uv): # the zmey's too (BeastHydra.py)
    w = Wing(b, W_, box, WEB + '@wings', skin, hang_uv); w.make([(.672, .665, .578, .085), (.72, .655, .592, .080), (.81, .615, .645, .056), (.865, .70, .76, .050), (.915, .775, .868, .046)],
        [[(1.04, .772, .852, .022), (1.135, .735, .79, .010)], [(1.05, .70, .80, .028), (1.195, .612, .655, .020), (1.25, .492, .43, .010)], [(.99, .69, .77, .026), (1.045, .60, .65, .019), (1.085, .412, .40, .010)], [(.927, .68, .77, .026), (.93, .585, .64, .019), (.897, .427, .42, .010)]],
        [(.675, .665, .565), (.672, .60, .535), (.672, .52, .505)], [(.665, .672, .585), (.76, .682, .625), (.84, .70, .71), (.905, .775, .865)], claws=[((.92, .785, .872), (.45, .9, .25), .024, .16)], trail=[(.86, .515, .515), (.79, .545, .52), (.72, .535, .505)])
HEAD = np.array((0, .98, 1.38)) # the middle of the head
def trim(P, wide, deep=0., neck=(0, 0, 0), head=(1., 1., 1.)):
    """wide: how much broader the trunk; deep: how much lower the belly; neck: how far the head goes along, the neck with it; head: its size. The wings stay as they are."""
    P = P.copy(); x, y, z = P.T; near = 1 - smooth(np.abs(x), .24, .52); up = smooth(z, .95, 1.42) * smooth(y, .40, .80) * near; body = near * (1 - up) * smooth(z, .30, .55); P[:, 0] *= 1 + (wide - 1) * body * bell(y, .05, .75); P[:, 2] -= deep * body * bell(y, .12, .50) * (1 - smooth(z, .55, .85)) * (1 - smooth(np.abs(x), .10, .24))
    k = smooth(np.linalg.norm((P - HEAD) * (1, .8, 1), axis=1), .24, .42); k = ((1 - k) * smooth(y, .72, .88))[:, None] if max(head) != 1 or min(head) != 1 else np.zeros((len(P), 1)); P = P + (P - HEAD) * (np.array(head) - 1) * k; return P + np.array(neck) * up[:, None]
MAKE = {
    'Dragon_1': dict(bake=True), # as on the sheet
    'Dragon_2': dict(warp=lambda P: trim(P, .90, 0., (0, .05, .02), (.88, 1.08, .92)), horns='back', crest=.8), # lean, a narrow head, horns that lie back
    'Dragon_3': dict(warp=lambda P: trim(P, 1.20, .06, (0, -.03, -.05), (1.16, 1.02, 1.10)), horns='thick', crest=1.15), # heavy, a broad head with short horns
    'Dragon_4': dict(warp=lambda P: trim(P, .96, 0., (0, .02, .17)), horns='high', crest=1.5, wing=1.06), # a long neck, a high crest and wide wings
}
def make(n): dragon(n, **MAKE[n])
if __name__ == '__main__':
    for n in ARGS or MAKE: reset(); make(n)
