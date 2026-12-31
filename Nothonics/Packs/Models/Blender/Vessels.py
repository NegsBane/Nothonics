"""The smaller vessels that Seafaring sails (ShipKind there), as they were built: bl.sh Vessels.py [FishingBoat Cog Unireme Bireme RowBoat Canoe]
Each in two versions, 1 well kept and 2 old. VesselKit.py says how the program reads the files.

  FishingBoat  9 m, open, pointed at both ends, planks that overlap, tarred; a dipping lug sail, two pairs of oars
  Cog          18 m, flat below and high, straight stem and sternpost, planks that overlap, a castle aft with a cabin in it, a hold, a
               rudder at the stern
  Unireme      27 m with its ram, low and narrow; a rowing deck with twelve oars a side below the upper one, two steering oars
  Bireme       35 m, tarred; two rowing decks, one above the other, with an oar at each port; bronze ram, painted eyes
  RowBoat      4.6 m, open, with a flat stern; a bench for whoever rows, one at the stern for a second
  Canoe        5 m, of bark over ribs, or of boards; two low seats, and a paddle for each
Nobody walks about in the last two: seat<n>_a and seat<n>_f say where they sit, looking astern or ahead.
Every deck is walked on: people of 2.1 m go upright along the middle of all of them, and two pass each other there."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from VesselKit import *
from Boats import netheap, basket, pail, sack, oar as rowed
from ShipHull import cask, STYLES

PAINT, TRIM = 'WoodPainted@paint', 'WoodPainted@trim'

def FishingBoat(n):
    old = n == 2; h = Lines(tab((0, .06, .16, .3, .5, .7, .84, .94, 1), (-.36, -.47, -.56, -.61, -.62, -.61, -.56, -.46, -.34)), tab((0, .14, .32, .5, .7, .86, 1), (1.46, 1.08, .87, .81, .85, 1.0, 1.28)), tab((0, .07, .18, .34, .5, .66, .82, .93, 1), (.04, .5, 1.04, 1.44, 1.52, 1.44, 1.06, .52, .04)),
              tab((-.45, -.3, 0, .4, .9, 1.7), (-2.7, -3.35, -3.95, -4.35, -4.62, -4.85)), tab((-.45, -.3, 0, .4, .9, 1.6), (2.9, 3.5, 4.0, 4.3, 4.48, 4.62)), ((0, 0), (.3, .02), (.62, .13), (.84, .34), (.95, .62), (1, 1)), ((0, 0), (.16, .14), (.4, .42), (.72, .74), (1, 1)), ((0, 0), (.16, .14), (.4, .42), (.72, .74), (1, 1)))
    b = Vessel('FishingBoat', n, h); T = 'WoodOak' if not old else 'WoodOld'; tar = lambda r, s: PAINT if r == 8 else ('WoodOld' if old and (r * 3 + (s > 0)) % 5 == 2 else 'WoodDark')
    P = b.sides(9, 6, tar, halves=False, thick=.03, lap=.026, nails=True, seam=.01, inner='WoodDark' if not old else 'WoodOld'); keel, _, stem, _, post = (b.backbone('WoodDark', .11, .2, .32, .3) + [0])[:5]
    b.ribs(keel, np.linspace(.12, .88, 11), T, .075, .06, .03, steps=9); b.gunwale(T, .13, .07, 3, .015, .985, .015, .02)
    F = -.12; W = lambda z: h.width(F - .02, z) - .06; fl = b.boards(F, -2.95, 3.3, -1.3, 1.3, 9, 2, 'WoodOak' if not old else 'WoodOld', .035, group=3, wide=W); b.beams(-.23, (-2.2, -.6, 1.0, 2.6), T, .1, .13)
    mz = -1.5; th = F + .3 # benches, low enough to step over
    for z, wide in ((mz - .02, .34), (.95, .3)):
        w = h.width(th - .03, z) - .045; p = b.piece(); p.box((2 * w, .05, wide), T, (0, th - .025, z), edge=.012, along='x', ends=True); [p.box((.06, th - .05 - F, wide * .7), 'WoodDark', (q * w * .62, (th - .05 + F) / 2, z), edge=.01, along='y') for q in (-1, 1)]; i = b.put(p, 'bench', 'Deck')
        k = b.piece(); [k.prism([(0, 0), (.22, 0), (.07, .1), (0, h.edge(z) - th - .06)], .045, T, (q * (w + .01), th, z + o), about((0, 1, 0), math.pi if q > 0 else 0), .008) for q in (-1, 1) for o in (-.1, .1)]; b.hang(i, 'knees', k)
    p = b.piece(); Z = np.linspace(3.1, 3.95, 6); p.prism([(-(h.width(th, z) - .05), -z) for z in Z] + [(h.width(th, z) - .05, -z) for z in Z[::-1]], .05, T, (0, th - .025, 0), about((1, 0, 0), -math.pi / 2), .01); p.prism([(-(h.width(q, 3.15) - .05), q) for q in (F, .2, th - .05)] + [(h.width(q, 3.15) - .05, q) for q in (th - .05, .2, F)], .035, 'WoodDark', (0, 0, 3.15), edge=.006); b.put(p, 'bench', 'Deck')
    p = b.piece(); Z = np.linspace(-3.0, -4.1, 7); fy = lambda z: .7 + (-3. - z) * .16 # a little deck at the bow, closed below
    for a, c in zip(Z, Z[1:]): p.loft([[(-(h.width(fy(z), z) - .04), fy(z), z), (h.width(fy(z), z) - .04, fy(z), z), (h.width(fy(z), z) - .04, fy(z) - .04, z), (-(h.width(fy(z), z) - .04), fy(z) - .04, z)] for z in (a - .004, c + .004)], T)
    p.prism([(-(h.width(q, -3.04) - .05), q) for q in (F - .03, .3, .65)] + [(h.width(q, -3.04) - .05, q) for q in (.65, .3, F - .03)], .035, 'WoodDark' if not old else 'WoodOld', (0, 0, -3.04), edge=.006); fore = b.put(p, 'foredeck', 'Deck')
    # the mast stands in the bench, and three ropes a side hold it
    m, rad = b.mast(mz, -.5, F, 5.9, .1, 'WoodPale' if not old else 'WoodOld', 3, splits=(.75,)); p = b.piece(); top = V3(0, 5.45, mz)
    for q in (-1, 1):
        for z in (mz + .1, mz + .62): b.shroud(p, h.at(q, h.s(z, .8), 1) + V3(-q * .02, .03, 0), top + V3(q * .05, 0, 0), .014, 'block', dead=.3)
    b.shroud(p, h.at(1, 0, 1) * V3(0, 1, 1) + V3(0, .1, .08), top + V3(0, .1, -.05), .015, None); p.lathe([(.075, -.06), (.1, 0), (.075, .06)], 'Rope', top); p.rope((.1, .5, mz + .06), (.07, 5.1, mz + .06), .012); p.tube([(.09, 1.0, mz + .02), (.13, 1.0, mz + .06), (.09, 1.02, mz + .11), (.13, .94, mz + .06)], .014, 'Rope', 5); b.hang(m, 'ropes', p, 'Rig')
    at = V3(0, 4.85, mz - .17); C = ((-1.5, -.44, 0), (2.42, .58, 0), (-1.82, -3.2, -.1), (2.2, -3.35, -.1)); b.yard(at, (1.62, 2.55), .06, 'WoodPale', C, .42, .26, 0, m, 1)
    for k, (c, w) in enumerate((('c2', (-1.36, .82, -1.9)), ('c2', (-1.4, .8, .6)), ('c3', (1.4, .8, .9)), ('c3', (1.36, .82, -1.9)), ('y1', (1.2, .92, 2.4)), ('y0', (-1.2, .92, 2.4)))): b.spots[f'rope{k}_{c}'] = V3(*w)
    # rudder with its tiller
    r = Piece('rudder0', .003); y = 1.12; r.prism([(.03, -y - .36), (.5, -y - .3), (.52, -.75), (.24, -.2), (.2, .18), (.03, .18)], .05, 'WoodDark', turn=about((0, 1, 0), -math.pi / 2), edge=.01); [r.box((.07, .05, .3), 'Iron', (0, k, .06), edge=.006) for k in (-.2, -.95)]; r.tube([(0, .1, .1), (0, .2, -.35), (0, .1, -1.0), (0, .0, -1.75)], [.042, .036, .028, .024], 'WoodPale', 8); r.lathe([(.032, -.1), (.034, 0), (.03, .1)], 'Rope', (0, .02, -1.62), about((1, 0, 0), math.pi / 2), 8); b.turn(r, V3(0, y, h.stern(.6) + .16))
    o = Piece('oar'); o.add(rowed('oar', 3.5, None, (1, 0, 0), 'WoodPale' if not old else 'WoodOld', TRIM if not old else 'WoodOld', .27))
    for k, (q, z) in enumerate(((-1, .32), (1, .32), (-1, 2.15), (1, 2.15))):
        e = h.at(q, h.s(z, .8), 1) + V3(-q * .02, .15, 0); b.turn(o, e, ONE if q > 0 else about((0, 1, 0), math.pi), f'oar{k}_0', 'oar'); t = b.piece(); [t.rod(e + V3(0, -.12, d), e + V3(0, .1, d), .017, .013, T, 6) for d in (-.055, .055)]; b.hang(P[q, 8][1], 'pins', t)
    # what they catch, and what they catch it with
    b.cargo(lambda p: netheap(p, (.08, .74, -3.5), .42, .34, floats=7), hung=fore, what='nets'); b.cargo(lambda p: basket(p, (-.12, F, -2.35), .2, .3, fish=True), hung=fl[0], what='basket'); b.cargo(lambda p: [pail(p, (-.1, F, 2.8), .12, .2), coil(p, V3(.3, F + .05, -2.2), .17, about((1, 0, 0), -math.pi / 2), 4)], hung=fl[1], what='pail')
    p = b.piece(0); a = V3(-.22, .8, -3.72); p.rod(a, a + V3(.1, .03, .62), .016, .014, 'Iron', 7); [p.tube([a, a + V3(math.cos(t) * .1, .06 + math.sin(t) * .1, -.05), a + V3(math.cos(t) * .16, .04 + math.sin(t) * .16, .08)], [.015, .013, .006], 'Iron', 5) for t in (.3, 1.6, 2.8, 4.2)]; p.ring(.045, .008, 'Iron', a + V3(.1, .04, .66), about((0, 0, 1), 1.2), 10, 5); b.hang(fore, 'grapnel', p)
    p = b.piece(0); [p.ball(h.at(q, h.s(z, .7), .9, .07), .085, 'WoodPainted@accent' if (i + (q > 0)) % 2 else 'WoodPale', 9, (1, .8, 1)) or p.rope(h.at(q, h.s(z, .7), .9, .07), h.at(q, h.s(z, .7), 1) + V3(0, .04, 0), .008) for q in (-1, 1) for i, z in enumerate((-2.35, -2.05, -1.75))]; b.hang(P[-1, 8][0], 'floats', p)
    if old: # a mended place
        o_ = h.out(1, .43, .7); X = facing(o_); c = h.at(1, .43, .7, .05); p = b.piece(.003); [p.box((.95, .15, .022), 'WoodPale', c + X @ V3(0, u, 0), X @ about((0, 0, 1), r_), .005, along='x') for u, r_ in ((-.08, .05), (.08, -.05))]; p.studs([c + X @ V3(x, u, .012) for x in (-.42, 0, .42) for u in (-.1, .09)], o_, .012); b.hang(P[1, 6][1], 'mended', p)
    b.spots.update(deck=V3(0, F, 0), helm=V3(.36, F, 2.5), flag0=V3(0, 5.98, mz)); [b.spots.__setitem__(f'post{i}', V3(*q)) for i, q in enumerate(((-.8, F, 1.75), (.85, F, 1.6), (-.85, F, .1), (.85, F, -.35), (-.6, F, -2.3), (.6, F, -2.1), (0, F, .35)))]; [b.spots.__setitem__(f'rail{i}', V3(*q)) for i, q in enumerate(((-.9, F, -.9), (.9, F, -.9), (-.95, F, .4), (.95, F, .4), (-.6, F, -2.0), (.6, F, -2.0), (-.9, F, 1.6), (.9, F, 1.6)))]
    return b

def crenels(p, a, b, solid, high, thick, mat, cap, shield=None, wide=.46):
    """A parapet from a to b: boards, and higher pieces with gaps to look through."""
    a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a); d = unit(b - a); F = facing(d); m = max(1, int(round((L + .3) / (wide + .32)))); g = (L - m * wide) / max(m - 1, 1)
    for i in range(3): p.between(a + V3(0, solid * (i + .5) / 3, 0), b + V3(0, solid * (i + .5) / 3, 0), thick, solid / 3 - .008, mat, edge=.01)
    p.between(a + V3(0, solid + .025, 0), b + V3(0, solid + .025, 0), thick + .06, .05, cap, edge=.012)
    for i in range(m):
        c = a + d * (wide / 2 + i * (wide + g)) if m > 1 else (a + b) / 2; p.box((thick * .9, high - solid - .05, wide), (shield or mat) if i % 2 else mat, c + V3(0, (solid + high) / 2 + .025, 0), F, .012, along='y'); p.box((thick + .04, .05, wide + .06), cap, c + V3(0, high + .02, 0), F, .012, along='z', ends=True)

def jar(p, at, s=1., turn=ONE, mat='Terracotta'):
    """A jar for water or oil, with two handles, stopped with cloth."""
    at = np.asarray(at, float); p.lathe([(.05, 0), (.1, .03), (.17, .2), (.185, .36), (.13, .5), (.065, .56), (.06, .64), (.085, .67), (.08, .69), (.03, .69)][0:] if s else [], mat, at, turn @ np.diag([s, s, s]), 12); p.lathe([(.06, .67), (.05, .73), (0, .75)], 'LinenDirty', at, turn @ np.diag([s, s, s]), 8)
    for q in (-1, 1): p.tube([at + turn @ (V3(q * x, y, 0) * s) for x, y in ((.14, .48), (.19, .54), (.17, .62), (.07, .63))], .018 * s, mat, 5)
def fit(h, y, x, z, r):
    """There, or nearer to the middle where the hull is narrow."""
    w = h.beside(y, z, r); return max(-w, min(w, x))
def bedroll(p, at, a=0., cloth='Wool', L=1.75, wide=.6):
    """A straw sack with a blanket, half thrown back."""
    T = about((0, 1, 0), a); at = np.asarray(at, float); p.box((wide, .13, L), 'LinenDirty', at + V3(0, .065, 0), T, .035, wear=.012, steps=3, along='z', ends=True); p.box((wide + .05, .05, L * .58), cloth, at + T @ V3(0, .145, L * .17), T, .02, wear=.012, steps=2, along='z'); p.box((wide * .7, .1, .28), 'Linen', at + T @ V3(0, .17, -L * .38), T, .035, wear=.01, ends=True, along='x')
def hammock(p, a, b, y, sag=.42):
    """Of cloth between two hooks at a and b."""
    a, b = np.asarray(a, float), np.asarray(b, float); d = b - a; L = np.linalg.norm(d); d = d / L; side = unit(np.cross(d, (0, 1, 0))); R = []; c0, c1 = a + d * L * .16, b - d * L * .16
    for i in range(11):
        t = -1 + i / 5; w = .27 * (1 - abs(t) ** 3 * .85); c = mix(c0, c1, (t + 1) / 2) - V3(0, sag * (1 - t * t) + .16, 0); R.append([c + side * math.sin(u * 1.3) * w + V3(0, (1 - math.cos(u * 1.3)) * w + o, 0) for u, o in [(u, 0) for u in np.linspace(-1, 1, 7)] + [(u, .02) for u in np.linspace(1, -1, 7)]])
    p.loft(R, 'Canvas')
    for h, c, e in ((a, c0, -1), (b, c1, 1)): [p.rope(c - V3(0, .16, 0) + side * u * .04, h, .007, sides=4) for u in (-1, 0, 1)]; p.tube([h, h + V3(0, .06, 0)], .012, 'Iron', 5)
def box_(p, at, s, a, mat, band, iron=False): t = about((0, 1, 0), a); at = np.array(at, float); p.box((s, s * .8, s * .85), mat, at + V3(0, s * .4, 0), t, .018, ends=True); [p.box((s + .03, .06, s * .85 + .03), 'Iron' if iron else band, at + V3(0, s * f, 0), t, .01) for f in (.1, .7)]
def spare(p, a, b, n, mat='WoodPale'):
    """Oars that lie side by side, tied together."""
    a, b = np.asarray(a, float), np.asarray(b, float); d = unit(b - a); u = unit(np.cross(d, (0, 1, 0)))
    for i in range(n): o = u * (i % 3 - 1) * .1 + V3(0, .05 + .08 * (i // 3), 0) + d * rnd(-.1, .1); p.tube([a + o, mix(a, b, .5) + o, b + o - d * .7], [.03, .035, .028], mat, 6); p.box((.17, .025, .7), mat, b + o - d * .35, facing(d), .008, along='z')
    for t in (.15, .6): c = mix(a, b, t) + V3(0, .09, 0); p.tube([c + u * math.cos(x) * .18 + V3(0, math.sin(x) * .12, 0) for x in np.linspace(0, math.tau, 11)[:-1]], .014, 'Rope', 4, closed=True)

def Cog(n):
    old = n == 2; D, HO = 1.25, -1.1; h = Lines(tab((0, .1, .5, .9, 1), (-1.45, -1.54, -1.58, -1.54, -1.46)), tab((0, .1, .28, .48, .62, .74, .84, 1), (3.3, 2.88, 2.45, 2.28, 2.35, 2.75, 3.12, 3.36)), tab((0, .05, .14, .28, .45, .64, .82, .93, 1), (.07, .95, 1.98, 2.66, 2.92, 2.88, 2.5, 1.6, .12)),
              lambda y: -6.5 - .62 * (y + 1.55), lambda y: 7.4 + .26 * (y + 1.55), ((0, 0), (.4, .004), (.72, .025), (.85, .1), (.91, .28), (.96, .6), (1, 1)), ((0, 0), (.2, .06), (.45, .24), (.7, .55), (1, 1)), ((0, 0), (.25, .05), (.52, .24), (.77, .56), (1, 1)), (.28, .8))
    b = Vessel('Cog', n, h); H = 'WoodOak@hull' if not old else 'WoodOld@hull'; T = 'WoodOak@timber'; K = 'WoodDark'; DK = 'WoodPale@deck' if not old else 'WoodOld@deck'; low = 'WoodDark@bottom'
    P = b.sides(14, 8, lambda r, s: low if r < 5 else PAINT if r == 12 else H, thick=.055, lap=.042, nails=True, seam=.015, inner=H); keel, _, stem, _, post = (b.backbone(K, .24, .34, .55, .75, 6) + [0])[:5]
    b.ribs(keel, np.linspace(.1, .9, 17), T, .13, .1, .055, .3, .985, steps=6); b.gunwale(K, .2, .1, 12, .02, .98, .03, .03)
    b.beams(D - .055, (-5.2, -2.7, -.6, 3.3, 5.4), T, .2, .13, .3, K)
    mz = -1.35; st = (.6, .3, 3.6); gr = (.6, -4.2, -3.3); b.across(D, -6.9, 8.1, 50, DK, .055, group=3, holes=(st, gr))
    b.grating(D, -.6, .6, gr[1] + .005, gr[2] - .005, T, K, cell=.13); b.stair(0, D, HO, .3, 3.6, 0, DK, K)
    # the castle: a platform over a cabin, wider than the stern
    Y, c0, c1, wf, wb = D + 2.32, 4.7, 8.3, 2.62, 2.1; cw = lambda z: lerp(wf, wb, (z - c0) / (c1 - c0)); CW = lambda z: cw(z) - .06
    cast = b.boards(Y, c0, c1, -wf, wf, 14, 1, DK, .06, group=2, wide=CW, shift=False)
    for z in (c0 + .1, c0 + 1.3, c0 + 2.5, c1 - .1): p = b.piece(); p.box((2 * cw(z) + .16, .1, .16), K, (0, Y - .11, z), edge=.016, along='x', ends=True); b.put(p, 'beam', 'Deck')
    dh, dw_ = 2.12, .8; ht = Y - .16
    for q in (-1, 1): # its front, with a door in the middle
        w1 = min(h.width(D + .7, c0 + .1) - .1, 2.6); p = b.piece(); m = 5
        for k in range(m):
            xx = lerp(dw_ + .1, w1, (k + .5) / m); wide = (w1 - dw_ - .1) / m - .008; window = k == 2
            for y0, y1 in ((D, D + 1.15), (D + 1.6, ht)) if window else ((D, ht),): p.box((wide, y1 - y0, .055), H if k % 3 else PAINT, (q * xx, (y0 + y1) / 2, c0 + .1), edge=.008, along='y')
            if window: p.plain((wide, .45, .02), 'Glass@glass', (q * xx, D + 1.375, c0 + .1)); p.box((wide + .08, .06, .1), K, (q * xx, D + 1.13, c0 + .1), edge=.01, along='x'); p.box((wide + .08, .06, .1), K, (q * xx, D + 1.62, c0 + .1), edge=.01, along='x'); p.plain((.03, .45, .04), K, (q * xx, D + 1.375, c0 + .1))
        b.put(p, 'wall', 'Deck'); p = b.piece(); p.box((.11, ht - D, .12), K, (q * (dw_ + .055), (D + ht) / 2, c0 + .1), edge=.014, along='y'); b.put(p, 'wall', 'Deck')
        p = b.piece(); p.box((dw_, .07, .12), K, (q * dw_ / 2, D + dh + .085, c0 + .1), edge=.01, along='x'); b.put(p, 'lintel', 'Deck')
        p = b.piece(); [p.prism([(0, 0), (0, -.7), (.12, -.62), (cw(z) - h.width(Y - .7, z) + .12, -.1), (cw(z) - h.width(Y - .7, z) + .12, 0)], .13, K, (q * (h.width(Y - .7, z) + .03), Y - .16, z), ONE if q > 0 else about((0, 1, 0), math.pi), .014) for z in (c0 + .1, c0 + 1.3, c0 + 2.5, c1 - .1)]; b.hang(b.near(q), 'knees', p)
        U = np.linspace(c0 + .1, c1 - .1, 7) # between the hull's edge and the platform
        for a, c in ((0, 3), (3, 6)): p = b.piece(); p.loft([[(q * (h.width(9, z) - .09), h.edge(z) - .05, z), (q * (h.width(9, z) - .03), h.edge(z) - .05, z), (q * (max(h.width(9, z), .3) + .04), Y - .06, z), (q * (max(h.width(9, z), .3) - .03), Y - .06, z)] for z in U[a:c + 1]], H); b.put(p, 'skirt', 'Deck')
        a, e = V3(q * (cw(c0) - .02), Y, c0 + .02), V3(q * (cw(c1) - .02), Y, c1 - .02); mid = mix(a, e, .5)
        for u, v in ((a, mid), (mid, e)): p = b.piece(); crenels(p, u, v, .62, 1.04, .06, H, K, PAINT); b.put(p, 'parapet', 'Deck')
        d = Piece(f'door{0 if q < 0 else 1}', .002); s = -q; at = lambda x, y, z=0.: V3(s * (x + .006), y + .01, z); W = dw_ - .012
        for i in range(4): d.box((W / 4 - .003, dh - .02, .045 - .006 * (i % 2)), (H, PAINT, H, H)[i], at(W * (i + .5) / 4, dh / 2), edge=.008, along='y')
        for e_ in (-1, 1):
            for y in (.24, 1.1, 1.9): d.box((W - .05, .11, .018), K, at(W / 2, y, e_ * .026), edge=.006, along='x')
        for y in (.24, 1.9): d.box((W * .8, .045, .01), 'Iron', at(W * .42, y, -.04), edge=.003); d.studs([at(W * x, y, -.045) for x in (.12, .42, .72)], (0, 0, -1), .013)
        d.ring(.05, .009, 'Iron', at(W - .1, 1.02, -.05), about((1, 0, 0), math.pi / 2), 12, 5); b.turn(d, V3(q * dw_, D, c0 + .12), ONE, d.name)
    for x0, x1 in ((-wb + .1, -.4), (.4, wb - .1)): p = b.piece(); crenels(p, (x0, Y, c1), (x1, Y, c1), .62, 1.04, .06, H, K, PAINT); b.put(p, 'parapet', 'Deck')
    p = b.piece(); [p.box((.8, .19, .055), H, (0, Y + .1 + .2 * i, c1), edge=.01, along='x') for i in range(2)]; b.put(p, 'sill', 'Deck'); zb = c1 - .12; yb = h.edge(zb) - .25
    p = b.piece(); p.box((2 * h.width(9, zb) + .5, Y - .07 - yb, .06), H, (0, (Y - .07 + yb) / 2, zb), edge=.01, along='x'); b.put(p, 'wall', 'Deck') # behind the cabin, up to the platform
    sx, sw = -2.0, 1.02
    for x0, x1 in ((sx + sw / 2 + .02, .6), (.64, wf - .08)): p = b.piece(); crenels(p, (x0, Y, c0 + .02), (x1, Y, c0 + .02), .62, 1.04, .06, H, K, PAINT); b.put(p, 'parapet', 'Deck')
    p = b.piece(); k = 9; rise = (Y - D) / k # the stair to it
    for i in range(1, k): p.box((sw, .05, .27), DK, (sx, D + rise * i - .025, c0 - .02 - .245 * (k - i - .5)), edge=.01, along='x', ends=True)
    a, e = V3(0, D + .02, c0 - .245 * (k - .3)), V3(0, Y - .12, c0 - .02); [p.between(a + V3(sx + q * (sw / 2 - .03), .02, 0), e + V3(sx + q * (sw / 2 - .03), -.06, 0), .055, .22, K) for q in (-1, 1)]; sr = b.put(p, 'stair', 'Deck')
    r = b.piece(); s0, s1 = V3(sx + sw / 2, D + .15, c0 - 2.0), V3(sx + sw / 2, Y, c0 - .1); [r.box((.07, .95, .07), K, q + V3(0, .4, 0), edge=.012, along='y') for q in (s0, mix(s0, s1, .5))]; r.between(s0 + V3(0, .85, 0), s1 + V3(0, .95, 0), .06, .06, T); b.hang(sr, 'handrail', r)
    # in the cabin: a bunk, a table with a chart, a chest, a shelf
    p = b.piece(); bx = -1.45; p.box((.8, .38, 1.9), K, (bx, D + .19, 6.0), edge=.014, along='z'); p.box((.06, .3, 1.9), T, (bx + .4, D + .5, 6.0), edge=.01, along='z'); bk = b.put(p, 'bunk', 'Lower'); p = b.piece(0); bedroll(p, (bx - .03, D + .38, 6.0), 0, 'Cloth@cloth', 1.8, .68); b.hang(bk, 'bed', p, 'Lower')
    p = b.piece(); tx, tz = 1.45, 6.45; p.box((.8, .06, 1.15), T, (tx, D + .76, tz), edge=.012, along='z', ends=True); [p.box((.07, .73, .07), K, (tx + i * .32, D + .365, tz + j * .48), edge=.01, along='y') for i in (-1, 1) for j in (-1, 1)]; tb = b.put(p, 'table', 'Lower'); p = b.piece(0); p.box((.52, .008, .72), 'Parchment', (tx - .05, D + .795, tz), about((0, 1, 0), .08), .002); [p.rod((tx + .25, D + .815, tz - .3 + .05 * i), (tx + .28, D + .815, tz + .22 + .05 * i), .022, .022, 'Parchment', 7) for i in range(3)]; p.lathe([(.03, 0), (.034, .05), (.02, .07)], 'Glaze', (tx - .28, D + .79, tz + .42), sides=8); p.lathe([(.05, 0), (.055, .09), (.045, .1), (0, .03)], 'WoodPale', (tx + .2, D + .79, tz + .45), sides=9); b.hang(tb, 'chart', p, 'Lower')
    p = b.piece(); p.box((.44, .4, .4), K, (.62, D + .2, 6.5), edge=.02, ends=True); b.put(p, 'stool', 'Lower'); b.cargo(lambda p: box_(p, (-.95, D, 7.42), .55, .1, T, K, True), file='Lower', what='chest'); p = b.piece(0); [p.box((.9, .03, .2), T, (1.75, D + y, 5.2), about((0, 1, 0), math.pi / 2), .006, along='x') for y in (1.2, 1.55)]; [p.lathe([(.05, 0), (.06, .1), (.03, .17), (.035, .2)], m_, (1.75, D + 1.215, z), sides=9) for z, m_ in ((4.95, 'Glaze'), (5.15, 'Terracotta'), (5.4, 'Glaze'))]; [p.plain((.13, .2, .04), 'Leather', (1.75, D + 1.67, 4.95 + .05 * i)) for i in range(6)]; b.hang(b.near(1), 'shelf', p, 'Lower'); b.lamp(cast[6], (.5, D + 1.45, 5.75), Y - .06, 'Lower')
    # the hold: a floor on the ribs, cargo tied down along both sides, hammocks, a store of casks
    HF = 'WoodOak@deck' if not old else 'WoodOld@deck'; Hw = lambda z: h.width(HO, z) - .08; hold = b.boards(HO, -4.6, 5.35, -2.45, 2.45, 14, 3, HF, .05, group=2, file='Lower', wide=Hw); b.bulkhead(-4.62, HO - .04, D - .06, HF, K, 'Lower'); b.bulkhead(5.37, HO - .04, D - .06, HF, K, 'Lower')
    b.pillars(HO, D - .185, (-2.7,), 1.05, T, 'Lower', .13); b.pillars(HO, D - .185, (3.3,), 1.95, T, 'Lower', .13)
    for x, z, s in ((-1.75, -3.35, 1.3), (-1.8, -2.65, 1.3), (1.85, 4.1, 1.25), (1.75, 4.8, 1.25), (-1.75, 4.8, 1.25)): b.cargo(lambda p: cask(p, V3(fit(h, HO, x, z, .27 * s), HO, z), about((0, 1, 0), rnd(0, 6)), s, STYLES[1], 1), 'Lower', 'cask')
    for x, z, s, a in ((1.75, -3.2, .82, .1), (1.72, -2.2, .85, -.08), (1.35, -4.05, .62, .2)): b.cargo(lambda p: box_(p, (fit(h, HO, x, z, .56 * s), HO, z), s, a, HF, K), 'Lower', 'crate')
    b.cargo(lambda p: box_(p, (1.45, HO + .69, -2.3), .62, .5, H, K, True), 'Lower', 'crate')
    for x, z in ((-1.85, .9), (-1.8, 1.45), (-1.9, 2.0)): b.cargo(lambda p: sack(p, (fit(h, HO, x, z, .27), HO, z), about((0, 1, 0), rnd(0, 6)), 1.05), 'Lower', 'sack')
    p = b.piece(0); sack(p, (-1.85, HO + .62, 1.2), about((0, 1, 0), .4), .9, 'Linen', True); [p.ring(.24 - .04 * (i % 2), .024, 'Rope', (1.7, HO + .02 + .042 * i, -1.6), about((0, 0, 1), rnd(-.05, .05)), 16, 5) for i in range(7)]; [jar(p, (fit(h, HO, x, z, .2), HO, z), .95) for x, z in ((1.9, -.85), (1.55, -.7), (1.95, -.45))]; b.hang(hold[3], 'stores', p, 'Lower')
    p = b.piece(0); hammock(p, (1.75, D - .22, 1.0), (1.75, D - .22, 3.25), 0, .3); hammock(p, (-1.7, D - .22, 3.0), (-1.7, D - .22, 5.3), 0, .3); b.hang(hold[4], 'hammocks', p, 'Lower'); b.lamp(hold[2], (.95, HO + 1.42, -.6), D - .06, 'Lower'); b.lamp(hold[2], (-.95, HO + 1.42, 4.0), D - .06, 'Lower')
    p = b.piece(0) # a rope net over the casks
    for i in range(6): p.rope((-1.05, HO + .3, -4.75 + .38 * i), (-2.2, D - .4, -4.75 + .38 * i), .011, .06, 5)
    for i in range(4): t = (i + .5) / 4; p.rope((lerp(-1.05, -2.2, t), lerp(HO + .3, D - .4, t) - .05, -4.75), (lerp(-1.05, -2.2, t), lerp(HO + .3, D - .4, t) - .05, -2.85), .011, 0, 1)
    b.hang(hold[2], 'cargonet', p, 'Lower')
    # mast, with a basket at its top
    m, rad = b.mast(mz, -1.45, D, 14.4, .23, 'WoodPale@timber' if not old else 'WoodOld', 7, splits=(1.5, 10.6)); r = b.piece(.002); ty = 11.95
    r.lathe([(.2, -.42), (.3, -.4), (.66, 0), (.66, .05), (.2, .05)], K, (0, ty, mz), sides=14); [r.box((.26, .64, .035), H if i % 2 else PAINT, (math.cos(t) * .7, ty + .37, mz + math.sin(t) * .7), about((0, 1, 0), math.pi / 2 - t), .008, along='y') for i, t in enumerate(np.linspace(0, math.tau, 17)[:-1])]; [r.ring(.73, .03, K, (0, ty + y, mz), ONE, 20, 6) for y in (.1, .7)]; b.hang(m, 'top', r, 'Rig')
    p = b.piece(); q0 = b.piece()
    for q in (-1, 1):
        A = [V3(q * (h.width(2.3, z) + .09), h.edge(z) - .06, z) for z in (mz - .35, mz + .2, mz + .75, mz + 1.3)]; B = [V3(q * (.21 + .02 * i), ty - .5, mz + .03 * i) for i in range(4)]
        for u, v in zip(A, B): b.shroud(p, u, v, .025)
        b.ratlines(p, A, B, 18 if not old else 15); q0.box((.2, .08, 2.2), K, (q * (h.width(2.3, mz + .45) + .08), h.edge(mz + .45) - .1, mz + .45), edge=.016, along='z'); b.shroud(p, (q * (wf - .15), Y + .55, c0 + .4), (q * .08, ty + .9, mz + .1), .02, 'block')
    b.hang(b.near(1), 'channels', q0); sprit0, sprit1 = V3(.36, 2.24, -6.95), V3(.3, 4.9, -12.4); s = b.piece(); s.tube([mix(sprit0, sprit1, t) for t in (0, .3, .7, 1)], [.15, .15, .12, .075], 'WoodPale@timber' if not old else 'WoodOld', 12, caps='WoodEnd'); sp = b.put(s, 'spar', 'Rig'); s = b.piece(); s.box((.3, 1.3, .3), K, (.36, D + .66, -6.8), edge=.02, along='y'); b.put(s, 'bitt', 'Deck')
    b.shroud(p, (0, 3.75, h.stem(3.7) - .05), (0, ty + .95, mz - .1), .028, 'block'); s = b.piece(); [s.tube([mix(sprit0, sprit1, t) + V3(math.cos(a) * .18, math.sin(a) * .18, 0) for a in np.linspace(0, math.tau, 11)[:-1]], .02, 'Rope', 5, closed=True) for t in (.27, .285, .3, .95)]; b.hang(sp, 'lashing', s, 'Rig')
    p.rope((.13, 2.0, mz + .17), (.15, 11.5, mz + .15), .018); p.rope((-.13, 2.0, mz + .17), (-.15, 11.5, mz + .15), .018); b.hang(m, 'shrouds', p, 'Rig')
    at = V3(0, 11.0, mz - .38); C = ((-4.3, -.1, 0), (4.3, -.1, 0), (-4.5, -7.2, -.25), (4.5, -7.2, -.25)); b.yard(at, (4.65, 4.65), .14, 'WoodPale@timber' if not old else 'WoodOld', C, .55, 0, .05, m, 3)
    for k, (c, v) in enumerate((('c2', (-2.75, 2.45, 1.3)), ('c3', (2.75, 2.45, 1.3)), ('c2', (.2, 4.6, -11.9)), ('c3', (.42, 4.6, -11.9)), ('y0', (-2.35, Y + .7, c0 + 1.8)), ('y1', (2.35, Y + .7, c0 + 1.8)))): b.spots[f'rope{k}_{c}'] = V3(*v)
    # the great rudder, hung on the straight sternpost; its tiller comes in over the castle's sill
    r = Piece('rudder0', .003); y = Y + .74; lean = math.atan(.26); G = about((1, 0, 0), lean); I = np.linalg.inv(G); L = (y + 1.62) / math.cos(lean)
    r.prism([(0, -L), (.85, -L + .06), (.92, -L + 1.2), (.58, -L + 2.6), (.32, -L + 3.6), (.25, .22), (0, .22)], .13, K, turn=about((0, 1, 0), -math.pi / 2), edge=.018); r.prism([(.3, -L + .12), (.68, -L + .16), (.72, -L + 1.1), (.38, -L + 2.4)], .16, low, turn=about((0, 1, 0), -math.pi / 2), edge=.02)
    for t in (.4, 1.5, 2.6): r.box((.17, .09, 1.0 - .18 * t), 'Iron', (0, -L + t, .34 - .09 * t), edge=.008, along='z')
    r.box((.21, .22, .3), K, (0, .08, .12), edge=.02); r.tube([I @ V3(0, .1, .1), I @ V3(0, .16, -.5), I @ V3(0, .13, -1.2), I @ V3(0, .1, -1.85)], [.07, .06, .05, .038], 'WoodPale', 9); r.lathe([(.05, -.14), (.052, 0), (.045, .14)], 'Rope', I @ V3(0, .1, -1.7), I @ about((1, 0, 0), math.pi / 2), 9); b.turn(r, V3(0, y, h.stern(y) + .28), G)
    # what stands about: windlass, casks, chests, an anchor
    wz = -5.75; p = b.piece(); [p.box((.16, .95, .2), K, (q * 1.05, D + .47, wz), edge=.016, along='y') for q in (-1, 1)]; p.rod((-1.25, D + .62, wz), (1.25, D + .62, wz), .17, .17, T, 8); wl = b.put(p, 'windlass', 'Deck'); p = b.piece(0); [p.ring(.185, .022, 'Rope', (x, D + .62, wz), about((0, 0, 1), math.pi / 2), 14, 5) for x in (-.3, -.25, -.2, -.15, -.1, .5, .55)]; p.rod((-.75, D + .3, wz - .03), (-.75, D + 1.5, wz + .25), .03, .024, 'WoodPale', 7); b.hang(wl, 'rope', p)
    for x, z, s in ((2.05, -3.5, 1.1), (2.18, -2.9, 1.), (-2.2, 1.0, 1.05)): b.cargo(lambda p: cask(p, V3(x, D, z), about((0, 1, 0), 1.), s, STYLES[1], 1), what='cask')
    b.cargo(lambda p: box_(p, (2.12, D, 4.1), .62, .08, T, K, True), what='chest'); b.cargo(lambda p: box_(p, (-1.35, D, -5.05), .6, 1.5, H, K, True), what='chest')
    p = b.piece(0); [coil(p, V3(q * (h.width(2.1, z) - .2), 2.05, z), .2, about((0, 1, 0), -q * math.pi / 2), 4) for q, z in ((-1, -1.9), (1, .4), (1, 2.4), (-1, -4.4))]; b.hang(b.near(-1), 'coils', p)
    p = b.piece(0); a = V3(-2.05, 2.8, -6.9); p.rod(a, a + V3(-.12, -1.9, .1), .045, .055, 'Iron', 8); p.box((1.1, .1, .1), K, a + V3(-.03, -.2, 0), about((0, 1, 0), .5), .012); c = a + V3(-.12, -1.9, .1); [p.tube([c, c + V3(.05, .12, q * .3), c + V3(.1, .4, q * .5)], [.055, .05, .02], 'Iron', 7) or p.box((.03, .2, .16), 'Iron', c + V3(.1, .36, q * .46), edge=.008) for q in (-1, 1)]; p.ring(.09, .016, 'Iron', a + V3(0, .1, 0), about((1, 0, 0), 1.57), 12, 5); p.rope(a + V3(0, .16, 0), (-1.5, 3.0, -6.8), .02); b.hang(b.near(-1), 'anchor', p)
    p = b.piece(0); from ShipHull import lantern; q = V3(wb - .12, Y + 1.07, c1 - .04); p.rod(q, q + V3(0, .3, 0), .02, .02, 'Iron', 6); lantern(p, q + V3(0, .34, 0), 3, 'Iron'); b.hang(cast[-1], 'lantern', p); b.spots['light9'] = q + V3(0, .56, 0)
    b.spots.update(deck=V3(0, D, 0), deck1=V3(0, HO, 0), cabin=V3(0, D, c0 + .1), castle_a=V3(sx, D, c0 - 2.75), castle_b=V3(sx, Y, c0 + .5), helm=V3(.42, Y, 6.35), flag0=V3(0, 14.55, mz)); [b.spots.__setitem__(f'post{i}', V3(*v)) for i, v in enumerate(((1.35, Y, 5.6), (1.5, D, -.6), (-1.5, D, -.9), (1.5, D, 2.4), (-.9, D, -4.4), (.9, D, -4.6), (.9, D, 4.15)))]; [b.spots.__setitem__(f'rail{i}', V3(*v)) for i, v in enumerate(((-1.6, D, -3.6), (1.4, D, -4.6), (-1.7, D, -2.4), (1.6, D, -1.7), (-1.6, D, .3), (1.7, D, .5), (-.5, D, -2.4), (.5, D, -2.4), (.6, D, -5.0), (0, D, -3.0)))]
    return b

def eye(p, h, side, s, v, size):
    """A painted eye on the bow."""
    c = h.at(side, s, v, .055); X = facing(h.out(side, s, v)); f = side
    A = [(-1.15, .02), (-.7, .36), (-.1, .5), (.5, .38), (1.0, .05), (.5, -.3), (-.1, -.42), (-.7, -.28)]; al = soft(A + [A[0]], 3)[:-1]
    p.prism([(q[0] * size * f, q[1] * size) for q in al], .025, 'WoodPainted', c, X); p.lathe([(size * .36, 0), (size * .34, .03)], PAINT, c + X @ V3(.02 * f, .02, 0), X @ about((1, 0, 0), math.pi / 2), 16); p.lathe([(size * .17, 0), (size * .16, .042)], 'WoodDark', c + X @ V3(.02 * f, .02, 0), X @ about((1, 0, 0), math.pi / 2), 14); B = [(-1.3, .22), (-.7, .56), (-.1, .7), (.6, .58), (1.15, .2)]; p.tube([c + X @ V3(q[0] * size * f, q[1] * size, 0) for q in soft(B, 3)], .028, 'WoodDark', 6)

def galley(n, name, k):
    """Both galleys, by the numbers of k. Below the upper deck lie the rowing decks, one for each bank, whose oars go through ports in the side."""
    old = n == 2; h = Lines(k['keel'], k['top'], k['half'], k['stem'], k['stern'], ((0, 0), (.35, .012), (.7, .06), (.88, .18), (.955, .42), (1, 1)), ((0, 0), (.26, .13), (.56, .42), (.82, .74), (1, 1)), ((0, 0), (.3, .06), (.6, .27), (.84, .6), (1, 1)), (.25, .84))
    b = Vessel(name, n, h); two = name == 'Bireme'; D = k['deck']; HL, T, K = k['hull'], 'WoodOak@timber', 'WoodDark'; DK = 'WoodPale@deck' if not old else 'WoodOld@deck'; low = 'WoodDark@bottom' if not two else 'WoodDark'; IN = T if not two else 'WoodOak'; out = k['out']; dw = lambda z: min(k['deckhalf'], h.width(D - .05, z) + out); ZF, ZA = k['fore'], k['aft']; mz = k['mast']
    # the sides. The strake at the height of a bank is open where an oar goes out
    clampS = lambda s: min(max(s, .16), .84); line = lambda y: (lambda s: h.v(clampS(s), y)); hp, wp = .16, .17; E = [lambda s: .015]; what = []; last = E[0]
    def between(a, b_, m, strakes, mat):
        for i in range(m): what.append((lambda s, i=i: lerp(a(s), b_(s), i / m), lambda s, i=i: lerp(a(s), b_(s), (i + 1) / m), strakes, mat, None))
    for bank, y in enumerate(k['ports']):
        m, st = k['between'][bank]; between(last, line(y - hp), m, st, low if bank == 0 else HL); what.append((line(y - hp), line(y + hp), 1, k['strake'] if bank else HL, bank)); last = line(y + hp)
    m, st = k['between'][-1]; between(last, lambda s: 1., m, st, HL); P = {}
    for q in (-1, 1):
        for r, (a, c, st, mat, bank) in enumerate(what):
            P[q, r] = []; sh = (0, .5, .25, .75)[r % 4]; N = k['lengths']; mm = k['strake'] if r == len(what) - 1 else mat
            if bank is None: C = [0.] + [(i + sh) / N for i in range(N + 1) if .06 < (i + sh) / N < .94] + [1.]; C = short(C); runs = list(zip(C, C[1:]))
            else:
                y = k['ports'][bank]; zs = k['oars'][bank]; O = [(h.s(z - wp, y), h.s(z + wp, y)) for z in zs]; e = [0., O[0][0] / 2, O[0][0]]; runs = [(0., O[0][0] / 2), (O[0][0] / 2, O[0][0])] + [(u[1], v[0]) for u, v in zip(O, O[1:])] + [(O[-1][1], (O[-1][1] + 1) / 2), ((O[-1][1] + 1) / 2, 1.)]
            for s0, s1 in runs: P[q, r].append(b.plank(q, s0, s1, a, c, mm, thick=.05, seam=.012, inner=IN, strakes=st, steps=max(2, int((s1 - s0) * 26 + .5)) if s1 - s0 > .06 else 1))
    top = len(what) - 1; B0 = b.backbone(K, .22, .34, .0, .0, 10); keel = B0[0]
    b.ribs(keel, np.linspace(.09, .9, k['ribs']), T, .1, .08, .05, .1, .97, steps=8); b.gunwale(K, .16, .1, 16, .03, .97, .02, .02)
    b.wale(lambda s: h.v(s, k['wale'] + .5 * abs(2 * s - 1) ** 3), K if not two else PAINT, .09, .15, s0=.03 if not two else .11, s1=.97, file='Hull' if not two else 'Rail'); b.wale(lambda s: h.v(s, .1 + .25 * abs(2 * s - 1) ** 4), K, .08, .15, s0=.0, s1=.94, name='lowwale')
    # the upper deck: a gangway along the middle, gratings over the rowers on both sides, boards on brackets beyond the hull
    g, l = k['gang'], k['lattice']; full = lambda z: dw(z) - .03; S = k['stairs']; w0, w1 = k['well']; Zs = np.linspace(w0, w1, k['wells'] + 1); th = .06
    def floor(y, z0, z1, holes, file, wide, edges, lattice, mat, wells=None, group=2, sides=None):
        """The middle of a deck with its openings, and what lies beside it. edges: x of the strips; lattice: which of them is a grating."""
        Zc = [z0] + sorted(z for a, c in holes for z in (min(a, c), max(a, c))) + [z1]; ids = []
        for i in range(0, len(Zc), 2):
            if Zc[i + 1] - Zc[i] > .1: ids += b.boards(y, Zc[i], Zc[i + 1], -.6, .6, 4, max(1, round((Zc[i + 1] - Zc[i]) / 3.6)), mat, th, group=2, file=file, wide=wide)
        X = [.6] + edges
        for j, (x0, x1) in enumerate(zip(X, X[1:])):
            for q in (-1, 1):
                xs = sorted((q * x0, q * x1))
                if j == lattice:
                    for a, c in zip(wells, wells[1:]): b.grating(y, xs[0] + .004, xs[1] - .004, a + .008, c - .008, T, K, file, cell=.14)
                    for a, c in ((z0, wells[0]), (wells[-1], z1)):
                        if c - a > .1: ids += b.boards(y, a, c, *xs, max(2, round((x1 - x0) / .3)), 1, mat, th, group=4, file=file, wide=wide)
                else: m = max(1, round((x1 - x0) / .3)); ids += b.boards(y, z0, z1, *xs, m, max(1, round((z1 - z0) / 3.8)), mat, th - .005, group=3, file=file, wide=wide)
        return ids
    tops = [s[0] for s in S]; floor(D, ZF, ZA, [(s[2], s[3]) for s in S if s[0] == D], 'Deck', full, [g, g + l, k['deckhalf']], 1, DK, Zs)
    b.halfbeams(D - th, [z for z in np.linspace(ZF + .3, ZA - .3, k['ribs'] - 4)], .92 if two else .84, T, within=(k['oars'][-1][0] - .3, k['oars'][-1][-1] + .8)); xc = .98 if two else .9; b.carlings(D - th, k['oars'][-1][0] - .3, k['oars'][-1][-1] + .8, xc - .06, 6, T)
    for q in (-1, 1):
        p = b.piece()
        for z in np.linspace(ZF + .4, ZA - .4, 15): w0_, w1_ = h.width(D - .4, z) + .02, dw(z) - .05; p.prism([(0, 0), (w1_ - w0_, 0), (w1_ - w0_, -.07), (0, -.46)], .09, K, (q * w0_, D - .055, z), ONE if q > 0 else about((0, 1, 0), math.pi), .01)
        p.beam([V3(q * (dw(z) - .02), D - .06, z) for z in np.linspace(ZF + .02, ZA - .02, 26)], (1, 0, 0), .1, .15, K, OCT(.2)); b.hang(P[q, top][3], 'brackets', p)
    # --- the rowing decks
    names = ('Lower', 'Hold'); cl = 'Cloth@cloth'
    for j, (y, z0, z1) in enumerate(k['lower']):
        file = names[j]; bank = len(k['lower']) - 1 - j; zs = k['oars'][bank]; py = k['ports'][bank]; wide = lambda z: h.width(y, z) - .075; holes = [(s[2], s[3]) for s in S if s[0] == y]; W = h.width(y, 0); lowest = j == len(k['lower']) - 1
        ids = floor(y, z0, z1, holes, file, wide, [1.25, W], 0 if not lowest else -1, HL if not two else T, np.linspace(zs[0] - .5, zs[-1] + .5, 7)); b.bulkhead(z0 - .03, y - .05, (D if j == 0 else k['lower'][j - 1][0]) - .07, T, K, file); b.bulkhead(z1 + .03, y - .05, (D if j == 0 else k['lower'][j - 1][0]) - .07, T, K, file); above = D if j == 0 else k['lower'][j - 1][0]
        if j: b.halfbeams(above - th, np.linspace(z0 + .4, z1 - .4, 12), xc - .06, T, file=file, within=(zs[0] - .3, zs[-1] + .8)); b.carlings(above - th, zs[0] - .3, zs[-1] + .8, xc - .06, 6, T, file)
        b.pillars(y, above - th - .14, np.linspace(zs[0] + .4, zs[-1] + .4, 5 if two else 4), xc, T, file) # beside the benches, away from the mast and the stairs
        bh = .62 if bank == 0 else .5; c = b.piece()
        for z in zs: # benches, a bar for the feet, and a frame around each port
            for q in (-1, 1):
                x0, x1 = xc + .1, h.width(y + bh, z) - .1; zz = z + .42; p = b.piece(); p.box((x1 - x0, .07, .3), T, (q * (x0 + x1) / 2, y + bh - .035, zz), edge=.014, along='x', ends=True); [p.box((.09, bh - .07, .24), K, (q * x, y + (bh - .07) / 2, zz), edge=.012, along='y') for x in (x0 + .12, x1 - .2)]; b.put(p, 'bench', file)
                c.box((min(.62, x1 - x0 - .1), .05, .26), 'LeatherPale' if (int(z * 7) + q) % 3 else 'LinenDirty', (q * (x0 + .42), y + bh + .02, zz), edge=.02, ends=True, along='x', wear=.006); c.box((x1 - x0 - .3, .07, .09), K, (q * (x0 + x1 - .2) / 2, y + .12, z - .42), about((1, 0, 0), .5), .01, along='x')
                X = facing(h.out(q, h.s(z, py), h.v(h.s(z, py), py))); a = V3(q * h.width(py, z), py, z) - X[:, 2] * .075
                for s in (-1, 1): c.box((.07, 2 * hp + .16, .05), K, a + X @ V3(s * (wp + .03), 0, 0), X, .008, along='y'); c.box((2 * wp + .1, .07, .05), K, a + X @ V3(0, s * (hp + .03), 0), X, .008, along='x')
        b.hang(ids[0], 'cushions', c, file)
        for i, z in enumerate(k['lamps'][j]): b.lamp(ids[0], ((xc + .02) * (1 if i % 2 else -1), y + 1.36, z), above - .1, file, f'lamp{i}')
        k['stores'](b, h, k, j, y, file, ids)
    for i, (y0, y1, za, zb) in enumerate(S): b.stair(i, y0, y1, za, zb, 0, DK if i == 0 else T, K, 'Deck' if i == 0 else names[i - 1])
    # the rail
    R = k['rail']; Zr = np.linspace(ZF - .02, ZA + .02, 15 if two else 13)
    for q in (-1, 1):
        for a, c in zip(Zr, Zr[1:]):
            p = b.piece(); U = np.linspace(a + .01, c - .01, 4 if two else 3); L = [V3(q * (dw(z) - .07), D, z) for z in U]
            for u in L[:-1] if c < Zr[-1] else L: p.box((.075 if two else .055, R, .075 if two else .055), K, u + V3(0, R / 2, 0), edge=.012, along='y')
            p.beam([u + V3(0, R + .02, 0) for u in L], (1, 0, 0), .11, .07, k['railmat'], CAPRAIL)
            if two:
                for i in range(4): p.beam([u + V3(q * .045, .1 + (R - .12) / 4 * (i + .5) - .07, 0) for u in L], (0, 1, 0), (R - .12) / 4 - .01, .03, (PAINT, HL, HL, PAINT)[i])
            else: [p.beam([u + V3(0, t, 0) for u in L], (1, 0, 0), .035, .04, T, OCT(.2)) for t in (.36, .62)]; p.beam([u + V3(0, .07, 0) for u in L], (1, 0, 0), .06, .14, K, OCT(.2))
            b.put(p, 'rail', 'Rail' if two else 'Deck')
    # the oars. Each bank has its own: the higher they lie, the longer
    c = 0
    for bank, zs in enumerate(k['oars']):
        L, I_ = k['oar'][bank], k['inner'][bank]; shaft = Piece('oar', 0); shaft.tube([(x, 0, 0) for x in (-I_, -I_ + .06, -I_ + .32, 0, L * .5, L - .75)], [.02, .027, .032, .05, .042, .032], 'WoodPale', 7); shaft.lathe([(.054, -.18), (.06, 0), (.054, .14)], 'LeatherDark', (0, 0, 0), about((0, 0, 1), -math.pi / 2), 8); BL = [(-.9, .02, .02), (-.64, .07, .017), (-.27, .115, .012), (-.02, .125, .008), (0, .115, .006)]; shaft.loft([[(L + x, y_ * t, z * w) for y_, z in ((0, -1), (1, -.3), (1, .3), (0, 1), (-1, .3), (-1, -.3))] for x, w, t in BL], k['blade']); py = k['ports'][bank]
        for q in (-1, 1):
            t = b.piece(0)
            for z in zs:
                X = facing(h.out(q, h.s(z, py), h.v(h.s(z, py), py))); at = V3(q * h.width(py, z), py, z)
                for s in (-1, 1): t.box((.05, 2 * hp + .08, .05), 'LeatherDark' if bank == 0 else K, at + X @ V3(s * (wp + .02), 0, .01), X, .01, along='y'); t.box((2 * wp + .08, .05, .05), 'LeatherDark' if bank == 0 else K, at + X @ V3(0, s * (hp + .02), .01), X, .01, along='x')
                t.rod(at + V3(-q * .02, -hp, -.09), at + V3(-q * .02, hp * .5, -.09), .024, .02, T, 6); b.turn(shaft, at + V3(-q * .02, 0, 0), ONE if q > 0 else about((0, 1, 0), math.pi), f'oar{c}_{bank}', f'oar{bank}'); c += 1
            b.hang(P[q, top][2], f'ports{bank}', t)
    # both ends are higher: a small deck at the bow and one for whoever steers
    e0, e1 = k['ends']; u = .27; fw = lambda z: min(dw(z), h.width(D + .1, z) + .12 + (out - .12) * step(e0 + .2, ZF, z)) # the walks beyond the hull end toward the stem
    for y, a, c in ((D + 2 * u, e0, ZF - .32), (D + u, ZF - .32, ZF)): b.boards(y, a, c, -1.2 * k['deckhalf'], 1.2 * k['deckhalf'], 10, 1, DK, .06, group=2, wide=lambda z: fw(z) - .09, shift=False)
    for y, a, c in ((D + 2 * u, ZA + .32, e1), (D + u, ZA, ZA + .32)): b.boards(y, a, c, -k['deckhalf'], k['deckhalf'], 10, 1, DK, .06, group=2, wide=lambda z: dw(z) - .09, shift=False)
    for z, y0, y1 in ((ZF - .3, D, D + 2 * u - .06), (ZF + .02, D, D + u - .06), (ZA + .3, D, D + 2 * u - .06), (ZA - .02, D, D + u - .06)): w = (fw(z) if z < 0 else dw(z)) - .08; p = b.piece(); p.box((2 * w, y1 - y0, .05), k['strake'], (0, (y0 + y1) / 2, z), edge=.01, along='x'); b.put(p, 'riser', 'Deck')
    for q in (-1, 1): # their sides
        for a, c in ((e0, ZF - .02), (ZA + .02, e1)):
            U = np.linspace(a, c, 6); X = lambda z: (fw(z) if z < 0 else dw(z)) - .05; p = b.piece(); p.beam([V3(q * X(z), D + .24, z) for z in U], (0, 1, 0), .62, .05, HL); p.beam([V3(q * X(z), D + 2 * u + .1, z) for z in U], (0, 1, 0), .16, .06, k['strake']); b.put(p, 'side', 'Rail' if two else 'Deck')
            p = b.piece(); Q = [V3(q * X(z), D + 2 * u + .16, z) for z in U]; [p.box((.07, .72, .07), K, v + V3(0, .36, 0), edge=.012, along='y') for v in Q[::1 if two else 2] + ([] if two else [Q[-1]])]; p.beam([v + V3(0, .74, 0) for v in Q], (1, 0, 0), .11, .07, k['railmat'], CAPRAIL)
            if two: [p.beam([v + V3(q * .04, t, 0) for v in Q], (0, 1, 0), .3, .03, m) for t, m in ((.19, HL), (.5, PAINT))]
            b.put(p, 'rail', 'Rail' if two else 'Deck')
    k['bow'](b, h, k); k['tail'](b, h, k)
    # steering oars, one on each side, with a bar each for the hand
    for i, q in enumerate((-1, 1)):
        z = k['helm']; w = h.width(D, z + .2) + .24; at = V3(q * w, D + .62, z + .1); d = unit(V3(q * .06, -1, .58)); F = facing(np.cross(d, V3(1, 0, 0)), -d); F = np.stack([unit(np.cross(-d, F[:, 2])), -d, F[:, 2]], 1); r = Piece(f'rudder{i}', .002); L = k['steer']
        r.tube([(0, y, 0) for y in (1.05, .9, 0, -L * .5, -L)], [.03, .045, .07, .065, .045], 'WoodPale' if not two else T, 9); r.loft([[(x * t, y, zz * ww + .06) for x, zz in ((0, -1), (1, -.4), (1, .5), (0, 1), (-1, .5), (-1, -.4))] for y, ww, t in ((-L * .5, .03, .03), (-L * .62, .22, .035), (-L * .85, .33, .03), (-L, .3, .02), (-L - .04, .25, .015))], K if two else 'WoodPale')
        I = np.linalg.inv(F); arm = I @ V3(-q * (w - .42), .0, -.55); r.tube([(0, .78, 0), V3(0, .78, 0) + arm * .5 + V3(0, .02, 0), V3(0, .78, 0) + arm], [.034, .03, .024], 'WoodPale', 7); r.lathe([(.05, -.05), (.07, 0), (.05, .05)], 'Rope', (0, .78, 0), sides=9); b.turn(r, at, F)
        p = b.piece(); c = at; p.box((.62, .15, .17), K, c + V3(-q * .14, -.42, .24), edge=.016, along='x', ends=True); p.box((.62, .15, .17), K, c + V3(-q * .14, -.05, .02), edge=.016, along='x', ends=True); [p.tube([c + d * t + F @ V3(math.cos(a) * .095, 0, math.sin(a) * .095) for a in np.linspace(0, math.tau, 11)[:-1]], .02, 'Rope', 5, closed=True) for t in (.02, .07, .4, .45)]; b.hang(P[q, top][-1], 'thole', p)
    # the mast with its square sail
    tp = k['masttop']; m, rad = b.mast(mz, h.keel(.45) + .15, D, tp, k['mastr'], 'WoodPale@timber' if not two else 'WoodOak@timber', 7, splits=(1.4,) if not two else (1.4, 8.), iron='Rope' if not two else 'Iron'); p = b.piece(); hy = tp - .7
    for q in (-1, 1):
        A = [V3(q * (dw(z) - .06), D + .1, z) for z in (mz - .1, mz + .6, mz + 1.3)[: 2 if not two else 3]]
        for i, a in enumerate(A): b.shroud(p, a, (q * .1, hy - .1 * i, mz), .02 if not two else .025, 'block', dead=.6)
        b.shroud(p, (q * (dw(ZA) - .1), D + .8, ZA + .5), (q * .06, hy + .1, mz + .08), .018, 'block'); p.rope((q * (k['mastr'] * .8), D + 1.0, mz + .16), (q * .12, tp - 1.2, mz + .1), .015)
    b.shroud(p, (0, k['stay'][0], k['stay'][1]), (0, hy + .15, mz - .08), .024, 'block'); p.lathe([(k['mastr'] * .8, -.1), (k['mastr'] * 1.1, 0), (k['mastr'] * .8, .1)], 'Rope', (0, hy, mz)); b.hang(m, 'shrouds', p, 'Rig'); a, e, dr = k['sail']; at = V3(0, k['yard'], mz - k['mastr'] - .17); b.yard(at, (a + .35, a + .35), k['yardr'], 'WoodPale@timber', ((-a, -.09, 0), (a, -.09, 0), (-e, -dr, -.2), (e, -dr, -.2)), .5, 0, .04, m, 6 if two else 3)
    bz = ZA - .6; S_ = [('c2', (-dw(1.) + .1, D + R, 1.4)), ('c3', (dw(1.) - .1, D + R, 1.4)), ('c2', (-dw(-5) + .1, D + R, -5.8)), ('c3', (dw(-5) - .1, D + R, -5.8)), ('y0', (-dw(bz) + .1, D + R, bz)), ('y1', (dw(bz) - .1, D + R, bz))]
    for i, (c, v) in enumerate(S_): b.spots[f'rope{i}_{c}'] = V3(*v)
    p = b.piece(0); [coil(p, V3(q * (dw(z) - .14), D + R - .03, z), .17, about((0, 1, 0), -q * math.pi / 2), 3) for q, z in ((-1, 1.9), (1, 2.3), (-1, -3.4), (1, -5.0))]; b.hang(P[-1, top][3], 'coils', p)
    b.spots.update(deck=V3(0, D, 0), helm=V3(0, D + 2 * u, k['helm'] + .15), flag0=V3(0, tp + .15, mz)); [b.spots.__setitem__(f'deck{j + 1}', V3(0, y, 0)) for j, (y, _, _) in enumerate(k['lower'])]; X = k['deckhalf'] - .65
    for i, v in enumerate(((-X * .4, 0, ZA - .75), (X * .85, 0, 4.0), (-X * .85, 0, 1.6), (X * .85, 0, -.9), (-.3, 2 * u, ZF - .9), (.2, 0, -4.2), (-.2, 0, 4.4))): x = min(X * .85, dw(v[2]) - .75); b.spots[f'post{i}'] = V3(max(-x, min(x, v[0])), D + v[1], v[2])
    for i in range(12): b.spots[f'rail{i}'] = V3((-1 if i % 2 == 0 else 1) * X, D, -6.5 + 1.9 * (i // 2))
    return b

def scaled(f, y0, y1, gy, z0, z1, gz, gx=1.): return lambda p: V3(p[0] * gx, y1 + (p[1] - y0) * gy, z1 + (p[2] - z0) * gz) # from the small drawings of the ends to the ship

def Unireme(n):
    S = (0, .05, .14, .27, .42, .56, .72, .85, .94, 1)
    top = tab((0, .1, .25, .5, .75, .9, 1), (2.3, 1.95, 1.66, 1.6, 1.68, 2.1, 2.95)); stem = tab((-.8, -.2, .5, 1.4, 2.4), (-11.3, -12.2, -12.45, -12.3, -12.1)); stern = tab((-.8, 0, .8, 1.8, 2.95), (10.7, 11.5, 12.0, 12.35, 12.75)); B = 'Bronze' if n == 1 else 'BronzeGreen'
    F = scaled(0, 0, 0, 1.35, -9.12, -12.45, 1.15, 1.25); G = scaled(0, 1.2, 2.35, .8, 8.75, 12.05, 1.0, 1.1); K = 'WoodDark'
    def bow(b, h, k):
        p = b.piece(); s = lambda z, w, a, c: [F(q) for q in [(-w, a, z), (-w * .3, a - .05, z), (w * .3, a - .05, z), (w, a, z), (w, c, z), (w * .3, c + .05, z), (-w * .3, c + .05, z), (-w, c, z)]]; p.loft([s(-8.35, .3, -.3, .3), s(-9.2, .2, -.24, .24), s(-9.9, .13, -.16, .14)], K); b.put(p, 'ram')
        p = b.piece(); p.loft([s(-9.86, .15, -.19, .17), s(-10.25, .13, -.16, .13), s(-10.62, .09, -.1, .07), s(-10.72, .04, -.05, .02)], B); b.put(p, 'ram'); q = b.piece(0); [q.studs([F((s_ * .15, y, z)) for y in (-.1, .1) for z in (-9.95, -10.1)], (s_, 0, 0), .024, 'Bronze') for s_ in (-1, 1)]; b.hang(len(b.parts) - 1, 'nails', q)
        p = b.piece(); C = soft([F(q) for q in [(0, .3, -9.12), (0, 1.0, -9.06), (0, 1.7, -8.9), (0, 2.25, -8.98), (0, 2.5, -9.25), (0, 2.42, -9.5), (0, 2.22, -9.45), (0, 2.24, -9.28)]], 4); m = len(C); p.beam(C, (1, 0, 0), .2, .28, K, OCT(.2), taper=[lerp(1.1, .42, i / (m - 1)) for i in range(m)]); b.put(p, 'post') # it rises, and curls forward
        for q in (-1, 1): p = b.piece(); p.beam([h.at(q, s_, min(h.v(s_, y), 1), .04) for s_, y in ((.16, .7), (.1, .55), (.05, .33), (.01, .16))] + [F((q * .16, .03, -9.7))], (0, 1, 0), .18, .09, PAINT, OCT(.2)); b.hang(b.near(q), 'ramwale', p)
    def tail(b, h, k):
        T = 'WoodOak@timber'
        for i, x in enumerate((-.16, 0, .16)): # planks that sweep up behind whoever steers
            p = b.piece(); C = soft([G(q) for q in [(x * .4, 1.2, 8.75), (x * .6, 1.9, 9.35), (x, 2.45, 9.75), (x * 1.5, 2.85, 9.72), (x * 2.2, 2.98 + .05 * (i == 1), 9.42), (x * 3, 2.86 + .08 * (i == 1), 9.12)]], 4); m = len(C); p.beam(C, (1, 0, 0), .16, .11, (T, PAINT, T)[i], OCT(.2), taper=[lerp(1.3, .7, j / (m - 1)) for j in range(m)]); b.put(p, 'post')
        p = b.piece(); p.beam([G((x, 2.6, 9.66)) for x in (-.3, 0, .3)], (0, 1, 0), .1, .08, K); [p.ball(G((s * .34, 2.6, 9.66)), .06, 'Brass@metal', 8) for s in (-1, 1)]; b.hang(len(b.parts) - 2, 'bar', p)
    def stores(b, h, k, j, y, file, ids):
        w = lambda z: h.width(y, z) - .1
        # ahead of the rowers: water, sacks and rope; behind them, where the stair comes down, bedding and spare oars
        for x, z, s in ((-.9, -8.3, 1.0), (-.95, -7.85, 1.05), (-1.1, -7.4, .95)): b.cargo(lambda p: jar(p, (fit(h, y, x, z, .2 * s), y, z), s, about((0, 1, 0), rnd(0, 6))), file, 'jar')
        for x, z in ((.8, -8.2), (1.0, -7.55)): b.cargo(lambda p: sack(p, (fit(h, y, x, z, .27), y, z), about((0, 1, 0), rnd(0, 6)), 1.), file, 'sack')
        p = b.piece(0); [p.ring(.22 - .04 * (i % 2), .022, 'Rope', (0, y + .02 + .04 * i, -8.25), about((0, 0, 1), rnd(-.05, .05)), 16, 5) for i in range(6)]; spare(p, (-1.28, y, 6.6), (-.95, y, 8.9), 3); hammock(p, (1.2, k['deck'] - .2, 6.7), (1.02, k['deck'] - .2, 9.0), 0, .3); b.hang(ids[0], 'stores', p, file)
        b.cargo(lambda p: box_(p, (fit(h, y, 1.2, 7.2, .3), y, 7.2), .5, .05, 'WoodOak@timber', K, True), file, 'chest')
    zs = np.array([z for z in np.linspace(-7.0, 5.36, 13)])
    return galley(n, 'Unireme', dict(keel=tab((0, .07, .2, .5, .8, .9, .96, 1), (-.55, -1.05, -1.27, -1.3, -1.24, -.95, -.2, .95)), top=top, half=tab(S, (.06, .5, 1.12, 1.78, 2.12, 2.2, 2.12, 1.72, 1.12, .25)), stem=stem, stern=stern, deck=1.65, deckhalf=2.62, out=.45, gang=.84, lattice=.66, well=(-8.3, 6.2), wells=8, fore=-9.6, aft=10.7, ends=(-12.05, 12.3), lengths=8, ribs=19, wale=.8, rail=.88, lower=[(-.62, -8.6, 9.4)], stairs=[(1.65, -.62, 9.4, 6.25)], between=[(4, 3), (2, 2)], lamps=[(-6.4, -1.2, 4.6)], stores=stores,
        hull='WoodOak@hull' if n == 1 else 'WoodOld@hull', strake=PAINT, railmat='WoodDark', oars=(zs,), ports=(.52,), oar=(3.6,), inner=(1.0,), blade=PAINT if n == 1 else 'WoodPale', bow=bow, tail=tail, helm=11.3, steer=3.4, mast=-1.0, masttop=11.2, mastr=.17, yard=10.1, yardr=.1, sail=(3.7, 3.95, 5.6), stay=(2.6, -12.1)))

def Bireme(n):
    S = (0, .05, .13, .24, .38, .52, .7, .85, .94, 1); D = 3.5; L1, L2 = 1.24, -1.02
    top = tab((0, .1, .25, .5, .75, .9, 1), (4.35, 3.85, 3.52, 3.44, 3.54, 4.0, 5.0)); stem = tab((-1.2, -.3, .6, 2.2, 4.4), (-15.0, -16.1, -16.4, -16.2, -15.9)); stern = tab((-1.2, 0, 1.2, 2.8, 5.0), (13.9, 15.1, 15.7, 16.2, 16.75)); B = 'Bronze' if n == 1 else 'BronzeGreen'
    F = scaled(0, 0, 0, 1.55, -11.18, -16.42, 1.4, 1.45); G = scaled(0, 1.6, 4.35, .75, 10.6, 16.1, 1.0, 1.3); K = 'WoodDark'
    def bow(b, h, k):
        p = b.piece(); s = lambda z, w, a, c: [F(q) for q in [(-w, a, z), (-w * .3, a - .06, z), (w * .3, a - .06, z), (w, a, z), (w, c, z), (w * .3, c + .06, z), (-w * .3, c + .06, z), (-w, c, z)]]; p.loft([s(-10.2, .42, -.42, .42), s(-11.2, .3, -.32, .32), s(-11.7, .22, -.24, .24)], K); b.put(p, 'ram')
        p = b.piece(); p.loft([s(-11.45, .27, -.3, .3), s(-11.9, .2, -.24, .24), s(-12.3, .14, -.2, .2), s(-12.62, .11, -.18, .18)], B); [p.loft([[F(q) for q in ((-w, y - .035, z), (w, y - .035, z), (w, y + .035, z), (-w, y + .035, z))] for z, w in ((-11.6, .2), (-12.2, .24), (-12.66, .22), (-12.8, .15))], B) for y in (-.17, 0., .17)]; b.put(p, 'ram')
        q = b.piece(0); [q.studs([F((s_ * (.27 - .1 * t), y, -11.5 - .3 * t)) for y in (-.18, 0, .18) for t in (0, .7)], (s_, 0, 0), .035, 'Brass@metal') for s_ in (-1, 1)]; b.hang(len(b.parts) - 1, 'nails', q)
        p = b.piece(); C = soft([F(q) for q in [(0, .4, -11.18), (0, 1.3, -11.1), (0, 2.2, -10.85), (0, 2.9, -10.85), (0, 3.3, -11.15), (0, 3.3, -11.55), (0, 3.05, -11.65), (0, 2.95, -11.45), (0, 3.06, -11.36)]], 4); m = len(C); p.beam(C, (1, 0, 0), .3, .42, K, OCT(.2), taper=[lerp(1.1, .4, i / (m - 1)) for i in range(m)]); b.put(p, 'post'); q = b.piece(0); [q.lathe([(.24, -.06), (.265, 0), (.24, .06)], B, C[i], upto(unit(C[i + 1] - C[i - 1])), 10) for i in (9, 13)]; b.hang(len(b.parts) - 1, 'rings', q)
        for q in (-1, 1): p = b.piece(); p.beam([h.at(q, s_, min(h.v(s_, y), 1), .05) for s_, y in ((.15, 1.2), (.1, .95), (.05, .6), (.01, .36))] + [F((q * .27, .1, -11.5))], (0, 1, 0), .26, .12, PAINT, OCT(.2)); eye(p, h, q, .066, h.v(.066, 2.35), .62); b.hang(b.near(q), 'ramwale', p)
    def tail(b, h, k):
        for i, x in enumerate((-.26, -.13, 0, .13, .26)): # a fan of planks
            up = .12 * (2 - abs(i - 2)); p = b.piece(); C = soft([G(q) for q in [(x * .4, 1.6, 10.6), (x * .6, 2.5, 11.25), (x, 3.15, 11.65), (x * 1.6, 3.65 + up * .5, 11.6), (x * 2.4, 3.8 + up, 11.2), (x * 3.2, 3.6 + up, 10.8)]], 4); m = len(C); p.beam(C, (1, 0, 0), .18, .13, (PAINT, K, PAINT, K, PAINT)[i], OCT(.2), taper=[lerp(1.4, .75, j / (m - 1)) for j in range(m)]); b.put(p, 'post')
        p = b.piece(); p.beam([G((x, 3.3, 11.56)) for x in (-.42, 0, .42)], (0, 1, 0), .13, .1, K); p.lathe([(.3, 0), (.29, .05), (.12, .09), (0, .1)], B, G((0, 2.9, 11.5)), about((1, 0, 0), -math.pi / 2), 16); [p.ball(G((s * .46, 3.3, 11.56)), .08, 'Brass@metal', 8) for s in (-1, 1)]; b.hang(len(b.parts) - 3, 'bar', p); from ShipHull import lantern; p = b.piece(0); c = V3(1.45, D + 1.95, 15.2); p.rod(c - V3(0, .95, 0), c + V3(0, -.45, 0), .03, .025, K, 7); lantern(p, c + V3(0, -.42, 0), 3, 'Iron'); b.hang(len(b.parts) - 3, 'lantern', p); b.spots['light9'] = c + V3(0, -.2, 0)
    def stores(b, h, k, j, y, file, ids):
        T = 'WoodOak@timber'
        if j == 0: # the upper rowing deck: at the bow the crew's bedding, at the stern arms and a table
            p = b.piece(0); [bedroll(p, (x, y, z), a, c_, 1.75, .6) for x, z, a, c_ in ((-2.0, -8.6, .16, 'Wool'), (2.0, -8.7, -.16, 'Cloth@cloth'))]; [hammock(p, (q * 1.75, D - .2, 9.0), (q * 1.55, D - .2, 11.4), 0, .3) for q in (-1, 1)]; coil(p, V3(1.05, y + 1.5, -11.9), .22, ONE, 4); b.hang(ids[0], 'bedding', p, file)
            b.cargo(lambda p: box_(p, (-1.15, y, 12.35), .6, .1, T, K, True), file, 'chest'); b.cargo(lambda p: box_(p, (1.1, y, 12.35), .62, -.12, T, K, True), file, 'chest')
            p = b.piece(0) # spears and round shields at the wall astern
            for i in range(7): x = -.65 + .2 * i; p.rod((x, y + .02, 12.72), (x + .02, y + 1.85, 12.8), .014, .012, 'WoodPale', 6); p.lathe([(.0, 0), (.022, .02), (.018, .1), (0, .2)][0:], 'Iron', (x + .02, y + 1.85, 12.8), sides=6)
            for x, m_ in ((-1.45, PAINT), (1.45, PAINT)): p.lathe([(.36, 0), (.35, .03), (.1, .07), (.09, .11), (0, .12)], m_, (x, y + 1.3, 12.8), about((1, 0, 0), -math.pi / 2), 18)
            b.hang(ids[1], 'arms', p, file)
        else: # the lower one: the stores of the ship
            for x, z, s in ((-1.2, 9.0, 1.05), (-1.55, 9.3, 1.1), (-1.15, 9.65, 1.), (-1.65, 9.95, 1.05)): b.cargo(lambda p: jar(p, (fit(h, y, x, z, .2 * s), y, z), s, about((0, 1, 0), rnd(0, 6))), file, 'jar')
            for x, z, s in ((1.6, 9.1, 1.2), (1.5, 9.8, 1.2)): b.cargo(lambda p: cask(p, V3(fit(h, y, x, z, .27 * s), y, z), about((0, 1, 0), rnd(0, 6)), s, STYLES[1], 1), file, 'cask')
            for x, z in ((-1.9, 8.75), (1.75, 8.55)): b.cargo(lambda p: sack(p, (fit(h, y, x, z, .27), y, z), about((0, 1, 0), rnd(0, 6)), 1.05), file, 'sack')
            p = b.piece(); p.box((.08, .42, 1.5), K, (1.0, y + .21, -9.9), edge=.012, along='z'); p.box((.08, .42, 1.5), K, (-1.0, y + .21, -9.9), edge=.012, along='z'); b.put(p, 'crib', file) if False else None
            p = b.piece(0) # rolled sailcloth and spare oars below the stair, rope, stones for ballast
            p.tube([(-1.55, y + .2, -7.6), (-1.35, y + .2, -9.4)], .17, 'Canvas', 9); p.tube([(-1.2, y + .17, -7.6), (-1.05, y + .17, -9.3)], .14, 'Canvas', 9); spare(p, (1.6, y, -7.0), (1.0, y, -10.4), 6); [p.ring(.24 - .04 * (i % 2), .024, 'Rope', (1.0, y + .02 + .042 * i, 8.6), about((0, 0, 1), rnd(-.05, .05)), 16, 5) for i in range(6)]
            [p.ball((rnd(-.45, .45), y + .1 + .11 * (i // 9), -10.75 + rnd(0, .5)), rnd(.1, .16), 'StonePale' if i % 3 else 'StoneRough', 7, (1.2, .75, 1)) for i in range(20)]; b.hang(ids[0], 'stores', p, file)
    pitch = 1.16; Z = [-6.9 + pitch * i for i in range(14)]; up = np.array([z for z in Z if abs(z + 1.1) > .01]); lo = np.array([z + pitch / 2 for z in Z[:-1]] + [Z[-1] + pitch / 2])
    return galley(n, 'Bireme', dict(keel=tab((0, .07, .2, .5, .8, .89, .95, 1), (-1.0, -1.75, -2.04, -2.08, -2.0, -1.65, -.5, 1.25)), top=top, half=tab(S, (.08, .75, 1.72, 2.6, 3.02, 3.1, 3.0, 2.45, 1.6, .35)), stem=stem, stern=stern, deck=D, deckhalf=3.62, out=.55, gang=.92, lattice=.86, well=(-8.2, 8.3), wells=9, fore=-12.6, aft=13.2, ends=(-15.8, 16.2), lengths=8, ribs=19, wale=.82, rail=.95, lower=[(L1, -12.4, 12.9), (L2, -11.25, 11.1)], stairs=[(D, L1, 11.9, 8.75), (L1, L2, -11.2, -8.0)], between=[(5, 3), (2, 2), (2, 2)], lamps=[(-6.3, .2, 7.0, 11.9), (-7.6, -2., 3.6, 9.4)], stores=stores,
        hull='WoodDark', strake=PAINT, railmat='WoodOak@timber', oars=(lo, up), ports=(.36, 2.12), oar=(3.9, 5.1), inner=(1.05, 1.1), blade=PAINT if n == 1 else 'WoodPale', bow=bow, tail=tail, helm=14.3, steer=5.2, mast=-1.1, masttop=16.6, mastr=.26, yard=15.1, yardr=.15, sail=(5.4, 5.7, 8.6), stay=(4.7, -15.9)))

def pull(L, inside, grip, mat, blade, w=.075, tall=.5, cross=False):
    """An oar along +x from where it turns; its blade stands upright, against the water. cross: a paddle, with a handle across its upper end."""
    p = Piece('oar', .001); end = L - inside; p.tube([(x, 0, 0) for x in (-inside, -inside + .05, -inside + .15, -inside + .17, 0, end * .5, end - tall * .6)], [.015, grip, grip, grip * 1.35, grip * 1.4, grip * 1.25, grip * .9], mat, 8)
    if cross: p.tube([(-inside, -.055, 0), (-inside, 0, 0), (-inside, .055, 0)], .016, mat, 7)
    else: p.lathe([(grip * 1.55, -.08), (grip * 1.75, -.06), (grip * 1.75, .06), (grip * 1.55, .08)], 'Leather', (0, 0, 0), upto(V3(1, 0, 0)), 8)
    p.loft([[V3(x, s * h, t) for s, t in ((-1, 0), (-.3, d), (.3, d), (1, 0), (.3, -d), (-.3, -d))] for x, h, d in ((end - tall, .018, .017), (end - tall * .8, w * .62, .013), (end - tall * .45, w * .95, .010), (end - .06, w, .007), (end, w * .8, .005))], blade); return p

def RowBoat(n):
    old = n == 2; T = 'WoodOak' if not old else 'WoodOld'; h = Lines(tab((0, .08, .2, .5, .8, 1), (-.02, -.17, -.23, -.25, -.23, -.15)), tab((0, .2, .5, .8, 1), (.66, .50, .42, .45, .54)), tab((0, .08, .2, .4, .6, .8, 1), (.03, .25, .5, .7, .75, .69, .52)),
              tab((-.25, 0, .4, .8), (-1.95, -2.15, -2.32, -2.44)), tab((-.25, 0, .4, .8), (1.98, 2.02, 2.1, 2.18)), ((0, 0), (.36, .02), (.68, .12), (.88, .36), (.96, .64), (1, 1)), ((0, 0), (.16, .14), (.42, .42), (.74, .74), (1, 1)), ((0, 0), (.4, .03), (.72, .16), (.9, .42), (.97, .7), (1, 1)))
    b = Vessel('RowBoat', n, h); P = b.sides(6, 3, lambda r, s: PAINT if r == 5 else ('WoodOld' if old and (r * 2 + (s > 0)) % 3 == 1 else TRIM if r == 4 and not old else T), halves=False, thick=.024, lap=.018, nails=True, seam=.007, inner=T)
    keel, _, stem, _, post = (b.backbone('WoodDark', .07, .13, .10, .02) + [0])[:5]; b.ribs(keel, np.linspace(.12, .9, 9), T, .04, .035, .024, steps=7); b.gunwale('WoodDark' if not old else 'WoodOld', .07, .04, 3, .015, .99, .008, .015)
    Y = np.linspace(h.keel(.985) + .02, h.top(.985) - .015, 7); W = [max(abs(h.at(1, .985, h.v(.985, y))[0]) - .022, .02) for y in Y]; zt = lambda y: h.stern(y) - .055 # the flat stern
    p = b.piece(); p.loft([[V3(-w, y, zt(y) - .03), V3(w, y, zt(y) - .03), V3(w, y, zt(y)), V3(-w, y, zt(y))] for y, w in zip(Y, W)], PAINT if not old else 'WoodOld'); b.put(p, 'transom')
    F = -.11; fl = b.boards(F, -1.35, 1.72, -.5, .5, 5, 1, 'WoodPale' if not old else 'WoodOld', .02, group=5, wide=lambda z: h.width(F - .01, z) - .04)
    def bench(z, y, wide, legs=True):
        w = h.width(y - .02, z) - .03; p = b.piece(); p.box((2 * w, .035, wide), T, (0, y - .0175, z), edge=.008, along='x', ends=True)
        if legs: p.box((.05, y - .03 - F, wide * .6), 'WoodDark', (0, (y - .03 + F) / 2, z), edge=.008, along='y')
        i = b.put(p, 'bench', 'Deck'); q = b.piece(); [q.prism([(0, 0), (.13, 0), (.04, .06), (0, max(h.edge(z) - y - .03, .05))], .028, 'WoodDark', (s * (w + .004), y, z), about((0, 1, 0), math.pi if s > 0 else 0), .005) for s in (-1, 1)]; b.hang(i, 'knees', q); return i
    zr, zl, zp = -.36, .14, 1.42; bench(zr, .15, .27); st = bench(zp, .17, .36); bow = bench(-1.42, .22, .24, False)
    lock = lambda s: h.at(s, h.s(zl, .42), 1) + V3(-s * .012, .085, 0); iron = 'Iron'
    for i, s in enumerate((-1, 1)):
        a = lock(s); q = b.piece(0); q.box((.045, .03, .2), 'WoodDark', a - V3(0, .055, 0), edge=.006, along='z'); q.tube([a - V3(0, .05, 0), a - V3(0, .032, 0)], .009, iron, 6); q.tube([a + V3(0, y, z) for z, y in ((-.044, .045), (-.041, .0), (-.024, -.026), (0, -.034), (.024, -.026), (.041, .0), (.044, .045))], .008, iron, 5); b.hang(P[s, 5][1], 'lock', q)
        b.turn(pull(2.45, .66, .018, 'WoodPale' if not old else 'WoodOld', TRIM if not old else 'WoodOld'), a, ONE if s > 0 else about((0, 1, 0), math.pi), f'oar{i}_0', 'oar')
    q = b.piece(0); q.ring(.05, .008, 'Iron', V3(0, .5, h.stem(.5) + .02), about((0, 0, 1), math.pi / 2), 12, 5); coil(q, V3(.08, F + .035, -1.12), .15, about((1, 0, 0), -math.pi / 2), 4); b.hang(stem, 'ring', q)
    b.hang(fl[0], 'pail', (lambda p: (pail(p, (-.28, F, 1.02), .1, .17), p)[1])(b.piece(0)))
    if old: q = b.piece(.002); o_ = h.out(1, .42, .7); X = facing(o_); c = h.at(1, .42, .7, .03); [q.box((.6, .11, .016), 'WoodPale', c + X @ V3(0, u, 0), X @ about((0, 0, 1), r_), .004, along='x') for u, r_ in ((-.055, .06), (.055, -.05))]; b.hang(P[1, 4][1], 'mended', q)
    b.spots.update(deck=V3(0, F, 0), helm=V3(0, F, zr + .5), seat0_a=V3(0, .24, zr), seat1_f=V3(0, .26, zp)); [b.spots.__setitem__(f'post{i}', V3(0, F, z)) for i, z in enumerate((zr + .45, zp - .5))]; [b.spots.__setitem__(f'rail{i}', V3(0, F, z)) for i, z in enumerate((.6, -1.0))]
    return b

def Canoe(n):
    bark = n == 1; h = Lines(tab((0, .06, .16, .5, .84, .94, 1), (.10, -.06, -.13, -.15, -.13, -.06, .10)), tab((0, .1, .28, .5, .72, .9, 1), (.62, .46, .36, .33, .36, .46, .62)), tab((0, .06, .18, .35, .5, .65, .82, .94, 1), (.015, .13, .3, .42, .45, .42, .3, .13, .015)),
              tab((-.15, 0, .2, .45, .75), (-2.12, -2.34, -2.5, -2.54, -2.46)), tab((-.15, 0, .2, .45, .75), (2.12, 2.34, 2.5, 2.54, 2.46)), ((0, 0), (.4, .015), (.74, .10), (.95, .34), (1.03, .62), (1, 1)), ((0, 0), (.2, .12), (.5, .4), (.8, .74), (1, 1)), ((0, 0), (.2, .12), (.5, .4), (.8, .74), (1, 1)))
    b = Vessel('Canoe', n, h); T, K = 'WoodPale', 'WoodDark'; skin = lambda r, s: 'BarkBirch' if bark else (PAINT if r == 3 else 'WoodRed'); P = b.sides(4, 3, skin, halves=False, thick=.016, lap=0 if bark else .010, nails=False, seam=.003, inner=T); keel = b.backbone(K, .035, .05, .03, .03)[0]
    b.ribs(keel, np.linspace(.09, .91, 17), T, .045, .014, .016, steps=8); b.gunwale(T if bark else K, .042, .034, 3, .02, .98, .004, .008); q = b.piece(0)
    if bark: # its seams, dark with resin, and the roots that sew the edge
        for s in (-1, 1): [q.tube([h.at(s, t, v, .004) for v in np.linspace(.05, .97, 8)], .008, K, 4) for t in (.3, .52, .74)]; [q.box((.05, .046, .018), 'Rope', h.at(s, t, 1) + V3(-s * .004, .008, 0), edge=.006) for t in np.linspace(.05, .95, 30)]
        b.hang(P[1, 2][1], 'seams', q)
    F = -.10; fl = b.boards(F, -1.75, 1.75, -.3, .3, 4, 1, T, .014, group=4, wide=lambda z: h.width(F - .005, z) - .03); zs = (1.32, -1.12); ys = .14
    for i, z in enumerate(zs):
        w = h.width(ys, z) - .014; p = b.piece(); [p.box((2 * w, .026, .03), T, (0, ys - .013, z + d), edge=.006, along='x') for d in (-.11, .11)]; p.box((2 * w - .06, .014, .215), 'Wicker', (0, ys - .009, z), edge=.003, along='x'); b.put(p, 'bench', 'Deck')
    for z in (-.1, .72): w = h.width(h.edge(z) - .03, z) - .012; p = b.piece(); p.box((2 * w, .026, .05), T, (0, h.edge(z) - .03, z), edge=.008, along='x'); b.put(p, 'thwart', 'Deck')
    pad = lambda: pull(1.36, .49, .0155, T if bark else K, T if bark else TRIM, .085, .46, True)
    for i, (z, s) in enumerate(zip(zs, (1, -1))): zl = z - .33; b.turn(pad(), V3(s * (h.width(h.edge(zl), zl) + .035), h.edge(zl) + .06, zl), ONE if s > 0 else about((0, 1, 0), math.pi), f'oar{i}_0', 'oar')
    q = b.piece(0); coil(q, V3(.05, F + .03, -1.68), .10, about((1, 0, 0), -math.pi / 2), 4); basket(q, (0, F, .32), .15, .22); b.hang(fl[0], 'basket', q)
    b.spots.update(deck=V3(0, F, 0), helm=V3(0, F, zs[0] - .5), seat0_f=V3(0, ys + .09, zs[0]), seat1_f=V3(0, ys + .09, zs[1])); [b.spots.__setitem__(f'post{i}', V3(0, F, z - .5)) for i, z in enumerate(zs)]; [b.spots.__setitem__(f'rail{i}', V3(0, F, z)) for i, z in enumerate((.3, -.5))]
    return b

KINDS = dict(FishingBoat=FishingBoat, Cog=Cog, Unireme=Unireme, Bireme=Bireme, RowBoat=RowBoat, Canoe=Canoe)
if __name__ == '__main__':
    want = [a for a in ARGS if '=' not in a]; opt = dict(a.split('=') for a in ARGS if '=' in a)
    for i, (name, f) in enumerate(KINDS.items()):
        for n in (1, 2):
            if want and not any(a in (name, f'{name}_{n}') for a in want): continue
            reset(300 + 10 * i + n); files, c = f(n).save(int(opt.get('rays', 18)))
            if 'pictures' in opt: # beside the files, from the side, from ahead and from astern
                bpy.data.objects.remove(c)
                for k, (t, u, z) in enumerate(((-90, 6, 1.35), (-145, 16, 1.2), (-40, 24, 1.2))): picture(os.path.join(opt['pictures'], f'{name}_{n}_{k}.png'), turn=t, tilt=u, close=z, px=int(opt.get('px', 1100)), samples=12)
