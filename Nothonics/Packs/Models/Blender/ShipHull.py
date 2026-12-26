"""The hull of the ship, its decks, masts and fittings, as the 503 parts that buildShip() in the Seafaring pack makes: a node
`p<number>_<what>` is part <number>, in the space of the ship, closed, and of the same size and place. Ship.py writes the files.

Numbers (left side first, then right: + 125):
  0-84     planks below the deck: 10 rows of 8 or 9          SideLeft_n (0-124), SideRight_n (125-249)
  85-88    wales at the deck
  89-107   bulwark with the hatches in the sides: 89-100 low and high strips in pairs, 101-107 between the hatches
  108-115  sides of the two castles: 108-113 aft, 114-115 fore
  116-122  rails: 116-118 waist, 119-120 aft, 121-122 fore;  123-124 the moulding along the side
  250-252  keel, 253-254 stem, 255 sternpost                 Bones_n (250-288)
  256-285  ribs (four each) and deck beams in turn, 286-288 beams of the quarterdeck
  289-297  boards of the stern, 298-302 its windows, 303 shelf, 304 taffrail with the crest, 305-306 lanterns   Stern_n
  307-373  boards of the main deck, quarterdeck, forecastle  Decks_n (307-373, 447-455)
  374-379  walls of the cabin (376 and 377 above its door), 380-384 of the forecastle, 385-387 stairs, 388-391 railings, 392-394 hatches (393: left side of the companionway)   Rooms_n (374-394, 456-459)
  395-409  for each mast foot, lower mast, top, topmast; bowsprit, jibboom, flagstaff   Masts_n
  411-425  odd ones: lids of the hatches in the sides       Fittings_n (411-446)
  428-431  barrels and crate, 432 stand of the wheel, 433 binnacle
  434-439  two cabin windows, three channels, anchor; 440-445 the same at the right; 446 bracket of the figurehead
  447-455  boards of the main deck beside the hatches
  456-459  companionway: right side, after side, sill, stair
  460-463  beams of the lower deck, 464-486 its boards, 487-490 the walls at its ends    LowerDeck_n (460-490, 496-502)
  491-495  in the cabin: bed, table, chest, shelves, bench                Cabin_n
  496-502  on the lower deck: four barrels, three crates
Not here: 410-424 (even ones) and 426, 427. The game keeps its own there, or leaves them out.
"""
from SeaTools import *

STYLES = {1: dict(hull='WoodOak@hull', bottom='WoodDark@bottom', deck='WoodPale@deck', timber='WoodOak@timber', dark='WoodDark@dark', split='WoodOak@split', trim='WoodPainted@trim', metal='Brass@metal', wob=.004, strakes=2),
          2: dict(hull='WoodOak@hull', bottom='WoodDark@bottom', deck='WoodOak@deck', timber='WoodDark@timber', dark='WoodDark@dark', split='WoodOak@split', trim='Gold@metal', metal='Gold@metal', wob=.003, strakes=3),
          3: dict(hull='WoodOld@hull', bottom='WoodDark@bottom', deck='WoodOld@deck', timber='WoodOak@timber', dark='WoodOld@dark', split='WoodOld@split', trim='WoodPainted@trim', metal='BronzeGreen@metal', wob=.012, strakes=2)}
STRIPE, PAINT, IRON, PATCH, GLASS = 'WoodPainted@stripe', 'WoodPainted@paint', 'Iron', 'WoodPale@patch', 'Glass@glass'
PORTS = (-5.2, -3.2, -1.2, 1.15)

def stripe_uv(p): return (p[1] - DECK, p[2]) # u: meters above the deck, v: meters along the ship, so that a pattern goes on from part to part
stripe_uv.only = STRIPE

class Yard:
    def __init__(y, n): y.rest = []; y.n = n; y.w = STYLES[n]; y.parts = {}; y.next = 0
    def put(y, piece, name):
        if piece is not None: piece.name = f'p{y.next:03d}_{name}'; y.parts[y.next] = piece
        y.next += 1; return y.next - 1
    def piece(y): return Piece(rough=y.w['wob'] * .6)

    def plank(y, side, s0, s1, h0, h1, mat, n, name, out=0., thick=PLANK, ends=True, proud=(), put=True, seam=.016, steps=None):
        """Strakes of the side as one closed piece, with a caulked seam between them."""
        w = y.w; old = y.n == 3; size = np.linalg.norm(hullAt(side, s1, h1) - hullAt(side, s0, h1)); high = max(np.linalg.norm(hullAt(side, .5 * (s0 + s1), h1) - hullAt(side, .5 * (s0 + s1), h0)), .05)
        e = .014 / high * (h1 - h0); hs = [h0 + (h1 - h0) * i / n for i in range(n + 1)]
        for i in range(1, n): hs[i] += rnd(-.12, .12) * (h1 - h0) / n * (2 if old else .4)
        sec = [(h0, -thick, 9), (h0, -seam, 9)]; off = []
        for i in range(n):
            b = rnd(-1, .6) * w['wob'] + (.03 if i in proud else 0.); off.append(b); sec += [(hs[i] + e, b, i), (hs[i + 1] - e, b, i)]
            if i < n - 1: sec.append((hs[i + 1], -seam, i + 1))
        sec += [(h1, -seam, 9), (h1, -thick, 9)]; k = steps or max(2, int((s1 - s0) * 26 + .5)); ss = [lerp(s0, s1, i / k) for i in range(k + 1)]; es = .016 / size * (s1 - s0)
        rows = [(s0, 1)] + [(s0 + es, 0)] + [(s, 0) for s in ss[1:-1]] + [(s1 - es, 0)] + [(s1, 1)] if ends else [(s, 0) for s in ss]; R = []
        for s, end in rows:
            ring = []
            for h, d, j in sec: ring.append(hullAt(side, s, h) + outward(side, s, h) * (out + d - (.014 if end and j != 9 and d > -.01 else 0)))
            R.append(ring)
        ms = [w['split']]; us = [0.]; tint = [mat] * n
        if old and '@stripe' not in mat and '@paint' not in mat:
            for i in range(n):
                if rng.rand() < .09: tint[i] = PATCH
        shift = [rnd(0, 6) for _ in range(n)]
        for q in range(1, len(sec)): # the sides of the section, from this point to the next
            i = min((q - 1) // 3, n - 1); ms.append(tint[i] if q < len(sec) - 1 else w['split']); us.append(shift[i])
        p = y.piece(); p.loft(R, mat, w['split'], mats=ms, us=us, uv=stripe_uv if '@stripe' in mat else None); p.angle = 60
        if put: y.put(p, name)
        return p
    def rail(y, side, z0, z1, top, wide, high, mat, name, inn=.05, shape=CAPRAIL):
        h = heightParam(top); s0, s1 = max(along(z0, top), 0), min(along(z1, top), 1); P = []
        for i in range(9): s = lerp(s0, s1, i / 8); q = hullAt(side, s, h) - outward(side, s, h) * inn; q[1] = top + high / 2 - .004 + (rnd(-.008, .004) if y.n == 3 else 0); P.append(q)
        p = y.piece(); p.beam(P, (1, 0, 0), wide, high, mat, shape); y.put(p, name); return p, P

def on_side(side, z, h_y, d=0.): s = sat(along(z, h_y)); h = heightParam(h_y) if h_y > DECK else 1.; n = outward(side, s, h); return hullAt(side, s, h) + n * d, n

def sides(y):
    w = y.w; n3 = y.n == 3
    for side in (-1, 1):
        for row in range(10):
            h0, h1 = .04 + .96 * row / 10, .04 + .96 * (row + 1) / 10; shift = .5 if row % 2 else 0
            for k in range(8 + row % 2):
                s0, s1 = max(0, (k - shift) / 8), min(1, (k + 1 - shift) / 8); low = row < 7
                p = y.plank(side, s0, s1, h0, h1, w['bottom'] if low else w['hull'], w['strakes'], 'bottom' if low else 'hull', ends=row > 3, proud=(2,) if y.n == 2 and row == 8 else ())
                if n3 and row in (5, 6): # weed and shells where the water stands
                    for _ in range(5 if row == 6 else 3):
                        s, h = rnd(s0 + .01, s1 - .01), rnd(h0 + .01, h1 - .01); a, o = hullAt(side, s, h), outward(side, s, h); t = facing(o)
                        if rng.rand() < .5: p.lathe([(.035, 0), (.028, .02), (.012, .035)], 'StonePale', a - o * .006, t @ about((1, 0, 0), math.pi / 2), 5)
                        else: r = rnd(.07, .17); p.prism([(math.cos(q * 1.257) * r * rnd(.6, 1.1), math.sin(q * 1.257) * r * rnd(.5, 1.)) for q in range(5)], .02, 'Moss', a, t)
                if n3 and row in (7, 8, 9) and rng.rand() < .3: # somebody nailed a board over a hole
                    s, h = rnd(s0 + .03, s1 - .03), (h0 + h1) / 2; a, o = hullAt(side, s, h), outward(side, s, h); t = facing(o) @ about((0, 0, 1), rnd(-.12, .12)); p.box((rnd(.5, .85), .2, .03), PATCH, a + o * .012, t, .006)
                    for u in (-.2, .2): p.studs([a + o * .028 + t @ V3(u, v, 0) for v in (-.06, .06)], o, .014)
        for k in range(4): # wales
            s0, s1 = .004 + .249 * k, .004 + .249 * (k + 1); p = y.plank(side, s0, s1, .945, 1.035, w['dark'], 2 if y.n == 2 else 1, 'wale', .085, .1, put=False, seam=.03)
            for i in range(5): s = lerp(s0, s1, (i + .5) / 5); p.studs([hullAt(side, s, .99 + (.02 if i % 2 else -.02)) + outward(side, s, .99) * .083], outward(side, s, .99), .032 if y.n == 2 else .024)
            y.put(p, 'wale')
        def run(z0, z1, low, high, mat, name, posts=True, frame=(0, 0)):
            m = (low + high) / 2; s0, s1 = max(along(z0, m), 0), min(along(z1, m), 1); p = y.plank(side, s0, s1, heightParam(low), heightParam(high), mat, 2 if high - low > .3 else 1, name, put=False)
            if posts: # uprights inside
                a = math.ceil((max(z0, -9.3) + .1) / 1.) * 1.
                while a < min(z1, 9.3) - .1:
                    if all(abs(a - q) > .42 for q in PORTS): u, v = on_side(side, a, low + .01, -PLANK - .035)[0], on_side(side, a, high - .01, -PLANK - .035)[0]; p.between(u, v, .13, .08, w['timber'], (0, 0, 1))
                    a += 1.
            for at, on in ((s0, frame[0]), (s1, frame[1])): # the frame of a hatch in the side
                if on: s = at + (1 if at == s0 else -1) * .045 / 20; a, b = [hullAt(side, s, heightParam(q)) + outward(side, s, heightParam(q)) * .012 for q in (low + .004, high - .004)]; p.between(a, b, .075, .05, w['trim'], outward(side, s, heightParam(m)))
            y.put(p, name)
        low, high = DECK + .38, DECK + .9; cuts = (-12, -7.6, -4, 0, 4, 7, 12)
        for k in range(6): run(cuts[k], cuts[k + 1], DECK, low, STRIPE, 'band'); run(cuts[k], cuts[k + 1], high, RAILTOP, STRIPE, 'band', posts=False)
        a = -12.
        for g, z in enumerate(PORTS): run(a, z - .36, low, high, STRIPE, 'band', frame=(g > 0, 1)); a = z + .36
        run(a, 4., low, high, STRIPE, 'band', frame=(1, 0)); run(4., 7., low, high, STRIPE, 'band'); run(7., 12., low, high, STRIPE, 'band')
        aft = (RAILTOP, RAILTOP + .7, RAILTOP + 1.3, AFTTOP)
        for k in range(3):
            for z0, z1 in ((QUARTERFRONT, 7.), (7., 12.)): run(z0, z1, aft[k], aft[k + 1], PAINT if k == 1 else w['hull'], 'castle', posts=k == 2)
        run(-14., -9., RAILTOP, FORETOP, w['hull'], 'castle'); run(-9., FOREEND, RAILTOP, FORETOP, w['hull'], 'castle')
        D, T = w['dark'], w['trim']
        for z0, z1 in ((FOREEND - .05, -3.), (-3., .6), (.6, QUARTERFRONT + .05)):
            p, P = y.rail(side, z0, z1, RAILTOP, .26, .09, D, 'rail')
            if n3 and z0 == -3.: # lashed where it cracked
                for i in range(4): c = P[4] + V3(0, 0, .05 * i); p.box((.275, .105, .04), 'Rope', c, edge=.02, along='z')
        for z0, z1, t in ((QUARTERFRONT - .06, 7., AFTTOP), (7., 12., AFTTOP), (-14., -9., FORETOP), (-9., FOREEND + .06, FORETOP)): y.rail(side, z0, z1, t, .26, .1, T, 'toprail')
        HALF = [(-.5, -.5), (.1, -.5), (.42, -.28), (.5, 0), (.42, .28), (.1, .5), (-.5, .5)] if side > 0 else [(.5, .5), (-.1, .5), (-.42, .28), (-.5, 0), (-.42, -.28), (-.1, -.5), (.5, -.5)]
        for z0, z1 in ((-14., -2.), (-2., 12.)): y.rail(side, z0, z1, DECK + .26, .07, .06, T, 'moulding', -.03, HALF)

def bones(y):
    w = y.w; X = (1, 0, 0)
    for s0, s1 in ((.02, .35), (.35, .68), (.68, 1.)):
        P = [];
        for i in range(7): s = lerp(s0, s1, i / 6); k = keelAt(s) - .08; P.append(V3(0, k, lerp(bowAt(k), sternAt(k), s)))
        p = y.piece(); p.beam(P, X, .3, .36, w['bottom'], OCT(.1))
        if s0 < .1: p.studs([P[5] + V3(q * .15, .02 + .06 * r, .1 * r) for q in (-1, 1) for r in (-1, 1)][:0], (1, 0, 0))
        y.put(p, 'keel')
    P = [V3(0, h, bowAt(h) - .06) for h in np.linspace(-.95, 1.55, 7)]; p = y.piece(); p.beam(P, X, .3, .34, w['hull'], [(-.5, -.5), (.5, -.5), (.5, .1), (.3, .5), (-.3, .5), (-.5, .1)])
    for h in (-.3, .35, 1.): # irons across it
        for q in (-1, 1): p.box((.02, .07, .3), IRON, (q * .152, h, bowAt(h) - .03), edge=.004)
    y.put(p, 'stem')
    P = [V3(0, h, bowAt(h) - .08 - .75 * t * t) for t, h in [(i / 6, lerp(1.5, 3.25, i / 6)) for i in range(7)]]; p = y.piece(); p.beam(P, X, .26, .42, w['hull'], OCT(.12))
    for q in (-1, 1): # a scroll carved on each side of it
        a = [P[5] + V3(q * .13, -.02 + (.02 + .012 * i) * math.sin(i * .62), (.02 + .012 * i) * math.cos(i * .62)) for i in range(13)]; p.tube(a, [.014 + .0012 * i for i in range(13)], w['trim'], 5); p.ball(P[5] + V3(q * .13, -.02, 0), .03, w['trim'], 6)
        p.beam([v + V3(q * .128, 0, .1) for v in P[:5]], X, .03, .07, w['trim'], OCT(.3))
    y.put(p, 'beakhead')
    P = [V3(0, h, sternAt(h) + .12) for h in np.linspace(-1.4, 1.3, 7)]; p = y.piece(); p.beam(P, X, .24, .24, w['hull'], OCT(.12))
    for h in (.45, -.45): p.box((.27, .07, .2), IRON, (0, h, sternAt(h) + .13), edge=.006, along='x')
    y.put(p, 'sternpost')
    for k in range(6):
        z = -7.4 + 2.9 * k
        for side in (-1, 1):
            for part in range(2):
                R = []
                for i in range(6): h = lerp(.5 if part else .06, .97 if part else .5, i / 5); s = along(z, 0.); R.append(hullAt(side, s, h) - outward(side, s, h) * (PLANK + .065))
                p = y.piece(); p.beam(R, (0, 0, 1), .16, .14, w['timber'], OCT(.12)); y.put(p, 'rib')
        ww = hullWidth(DECK - .15, z) - .1; p = y.piece(); p.box((2 * ww, .1, .18), w['timber'], (0, DECK - .12, z), steps=2); y.put(p, 'beam')
    for k in range(3):
        z = 4.8 + 2. * k; ww = hullWidth(QUARTER - .15, z) - .1; p = y.piece(); p.box((2 * ww, .1, .18), w['timber'], (0, QUARTER - .12, z), steps=2); y.put(p, 'beam')

def spiral(turns=1.6, r=.1, n=14, thick=.018, tail=()):
    """A scroll in x and y, from its eye outward, then on along the tail."""
    P = [V3(math.cos(a) * r * (.18 + .82 * t), math.sin(a) * r * (.18 + .82 * t), 0) for t, a in [(i / n, i / n * turns * math.tau) for i in range(n + 1)]] + [V3(q[0], q[1], 0) for q in tail]; m = len(P); return P, [thick * (.55 + .75 * math.sin(math.pi * (.15 + .8 * i / (m - 1)))) for i in range(m)]
def carve(p, mat, at, turn, flip=1, size=1., leaf=True, thick=.024):
    """Carved scrollwork: a volute that runs out into leaves, about 0.9 m long."""
    P, r = spiral(1.5, .13, 12, thick, [(-.05, -.16), (.14, -.13), (.32, -.02), (.5, .06), (.66, .03), (.78, -.06)]); p.tube([at + turn @ (q * size * V3(flip, 1, 1)) for q in P], [x * size for x in r], mat, 5, flat=.8); p.ball(at, .035 * size, mat, 6)
    if leaf:
        for (x, y_, a, l) in ((.2, -.07, .9, .2), (.36, .03, 1.1, .2), (.3, -.05, -.7, .17), (.52, .06, .8, .18), (.55, .03, -.8, .16), (.72, -.02, -.1, .2)):
            d = V3(math.cos(a), math.sin(a), 0); c = V3(-d[1], d[0], 0); L = [V3(x, y_, 0) + d * l * t + c * .03 * math.sin(t * 3) for t in (0, .3, .65, 1.)]
            R = [[at + turn @ ((q + c * u * b + V3(0, 0, v)) * size * V3(flip, 1, 1)) for u, v in ((-1, -.008), (0, .022), (1, -.008), (0, -.012))] for q, b in zip(L, (.012, .034, .03, .003))]; p.loft(R, mat)

def stern(y):
    w = y.w; edges = (-1.33, -.85, -.35, .15, .7, DECK, 1.95, 3.2, 3.5, AFTTOP); lean = math.atan(.22); turned = about((1, 0, 0), lean); keel = keelAt(1.); T = w['trim']
    par = lambda at: heightParam(at) if at >= DECK else math.acos(min(max(1 - (at - keel) / (DECK - keel), -1), 1)) / (math.pi / 2)
    flat = lambda x, h, d=0.: V3(x, h, sternAt(h) + .06) + turned @ V3(0, 0, d)
    for k in range(9):
        a, b = hullAt(1, 1, par(edges[k])), hullAt(1, 1, par(edges[k + 1])); n = max(1, round((edges[k + 1] - edges[k]) / (.19 if y.n == 2 else .27))); mat = w['bottom'] if k < 3 else PAINT if k in (6, 8) else w['hull']; sec = [(0, -.05), (0, .045)]; high = edges[k + 1] - edges[k]; e = .013 / high
        for i in range(n):
            j = rnd(-1, .3) * w['wob']; sec += [(i / n + e, .06 + j), ((i + 1) / n - e, .06 + j)]
            if i < n - 1: sec.append(((i + 1) / n, .045))
        sec += [(1, .045), (1, -.05)]; R = [[V3(lerp(a[0], b[0], h) * t, lerp(a[1], b[1], h), lerp(a[2], b[2], h) + d) for h, d in sec] for t in np.linspace(-1, 1, 9)]; p = y.piece(); m = len(sec); p.angle = 30
        p.loft(R, mat, w['split'], mats=[w['split']] + [mat] * (m - 2) + [w['split']], us=[0.] + [((q - 1) // 3) * 1.37 for q in range(1, m)])
        if k == 7: # carving between the windows and the taffrail
            for q in (-1, 1): 
                if not (y.n == 3 and q > 0): carve(p, T, flat(q * .75, 3.36, .015), turned, q, .95 if y.n != 2 else 1.1, True)
                carve(p, T, flat(q * 1.75, 3.36, .015), turned, -q, .55, y.n == 2)
        if k == 5: # a blank board for the name, between mouldings
            ww = (a[0] + b[0]) / 2
            for h in (1.42, 1.78): p.box((2 * ww - .3, .035, .03), T, flat(0, h, .01), turned, .01, steps=3)
            p.prism([(-.9, -.1), (.9, -.1), (1.02, 0), (.9, .1), (-.9, .1), (-1.02, 0)], .04, w['dark'], flat(0, 1.6, .02), turned, .01)
            if y.n == 2:
                for q in (-1, 1): carve(p, T, flat(q * 1.25, 1.62, .012), turned, q, .62)
        if k == 6 and y.n == 2:
            for q in (-1, 1): p.box((.1, 1.1, .05), T, flat(q * 2.06, 2.58, .02), turned, .015); carve(p, T, flat(q * 2.2, 2.95, .012), turned @ about((0, 0, 1), -q * 1.3), q, .42, False)
        if y.n == 3 and k == 3: p.box((1.1, .22, .03), PATCH, flat(.4, .5, .012), turned @ about((0, 0, 1), .08), .006); p.studs([flat(.4 + q * .45, .5 + r * .06, .03) for q in (-1, 1) for r in (-1, 1)], turned @ V3(0, 0, 1), .015)
        y.put(p, 'sternboard')
    for k in range(5): window(y, V3((k - 2) * .82, 2.58, sternAt(2.58) + .09), turned, .6, .86, 'sternwindow', (k * 7 + y.n) % 5, .165)
    p = y.piece(); ww = hullWidth(1.96, 9.); p.beam([V3(q * (ww + .1), 1.98, sternAt(1.98) + .16) for q in np.linspace(-1, 1, 6)], (0, 0, 1), .3, .12, T, [(-.5, -.5), (.2, -.5), (.38, -.2), (.5, -.1), (.5, .5), (-.5, .5)][::1])
    for k in range(6):
        x = (k - 2.5) * .82; z = sternAt(1.76) + .14
        if y.n == 1: p.prism([(-.14, 0), (.13, 0), (.12, -.06), (.05, -.1), (.03, -.2), (-.02, -.27), (-.06, -.36), (-.14, -.36)], .11, T, (x, 1.93, z + .02), about((0, 1, 0), -math.pi / 2), .012); p.lathe([(.045, -.07), (.045, .07)], T, (x, 1.87, z + .1), about((0, 0, 1), math.pi / 2), 8)
        elif y.n == 2: p.lathe([(.1, 0), (.105, -.04), (.07, -.1), (.085, -.16), (.05, -.25), (.055, -.29), (.02, -.34), (0, -.36)], T, (x, 1.93, z), sides=10); p.ring(.075, .016, T, (x, 1.83, z), sides=10, around=5)
        elif k != 4: p.lathe([(.08, 0), (.085, -.06), (.05, -.18), (.06, -.22), (0, -.33)], T, (x, 1.93, z), about((0, 0, 1), rnd(-.06, .06)), 7)
    y.put(p, 'shelf')
    p = y.piece(); ww = hullWidth(AFTTOP, 9.5) + .15; p.beam([V3(q * ww, AFTTOP + .05, sternAt(AFTTOP) - .02) for q in np.linspace(-1, 1, 7)], (0, 0, 1), .3, .12, T, CAPRAIL); c = V3(0, 4., sternAt(4.) + .06); A = about((1, 0, 0), math.pi / 2 - .2)
    M = T if y.n != 2 else w['metal']; p.lathe([(.26, 0), (.25, .03), (.2, .035), (.19, .055), (.1, .085), (0, .095)], M, c, A, 20) # a sun
    for i in range(16 if y.n != 3 else 12):
        a = i / (16 if y.n != 3 else 12) * math.tau; l = .2 if i % 2 else .13
        if y.n == 3 and i == 7: continue
        d = about((1, 0, 0), .2) @ V3(math.sin(a), math.cos(a), 0); s = np.cross(d, about((1, 0, 0), .2) @ V3(0, 0, 1)); o = about((1, 0, 0), .2) @ V3(0, 0, 1); q0 = c + d * .22; bend = .02 if i % 2 else 0
        p.loft([[q + s * u * b + o * v for u, v in ((-1, -.01), (0, .03), (1, -.01), (0, -.015))] for q, b in ((q0, .035), (q0 + d * l * .55 + s * bend, .026), (q0 + d * (l + .05), .003))], M)
    for q in (-1, 1): carve(p, T, c + V3(q * .62, .3, .055), turned, q, .8 if y.n != 2 else .95, y.n != 3)
    y.put(p, 'taffrail')
    for k in range(2):
        p = y.piece(); at = V3((-1, 1)[k] * 1.75, AFTTOP + .1, sternAt(AFTTOP)); cup = at + V3(0, .5, .12); p.tube(bez(at, at + V3(0, .25, -.05), cup + V3(0, -.25, .02), cup, 5), [.05, .045, .038, .034, .034, .04], IRON, 7); lantern(p, cup, y.n, w['metal']); y.put(p, 'lantern')

def lantern(p, cup, n, metal):
    """At its foot; the light is 0.22 above it."""
    if n == 1: # eight panes that lean out
        p.lathe([(.14, .04), (.17, .3), (.11, .4)], GLASS, cup, sides=8); p.lathe([(.05, -.06), (.165, .0), (.17, .045), (.12, .05)], metal, cup, sides=8); p.lathe([(.19, .385), (.2, .41), (.12, .49), (.05, .53), (.045, .57), (.06, .59), (.03, .63), (0, .66)], metal, cup, sides=8)
        for i in range(8): a = i / 8 * math.tau; d = V3(math.cos(a), 0, math.sin(a)); p.rod(cup + d * .147 + V3(0, .04, 0), cup + d * .178 + V3(0, .39, 0), .011, .011, metal, 4)
    elif n == 2: # round, with a crown
        p.lathe([(.12, .04), (.165, .12), (.17, .26), (.12, .38)], GLASS, cup, sides=12); p.lathe([(.04, -.06), (.1, -.03), (.16, .02), (.165, .05), (.1, .055)], metal, cup, sides=12); p.lathe([(.17, .365), (.19, .39), (.17, .42), (.09, .47), (.07, .52), (.09, .55), (.04, .6), (.05, .62), (0, .66)], metal, cup, sides=12)
        for i in range(6): a = i / 6 * math.tau; d = V3(math.cos(a), 0, math.sin(a)); p.tube([cup + d * r + V3(0, h, 0) for r, h in ((.135, .04), (.178, .12), (.183, .26), (.15, .38))], .012, metal, 4); p.lathe([(.02, 0), (.028, .04), (0, .1)], metal, cup + d * .175 + V3(0, .4, 0), sides=5)
    else: # four-sided, of iron
        t = about((0, 1, 0), math.pi / 4); p.lathe([(.17, .04), (.17, .36)], GLASS, cup, t, 4); p.lathe([(.2, -.02), (.2, .04)], IRON, cup, t, 4); p.lathe([(.215, .36), (.215, .385), (.08, .5), (.05, .5), (.05, .56), (0, .57)], IRON, cup, t, 4); p.ring(.04, .008, IRON, cup + V3(0, .61, 0), about((1, 0, 0), math.pi / 2), 8, 4)
        for i in range(4): a = i / 4 * math.tau + math.pi / 4; d = V3(math.cos(a), 0, math.sin(a)) * .178; p.plain((.025, .34, .025), IRON, cup + d + V3(0, .2, 0))

def window(y, at, turned, wide, high, name, luck=0, deep=0.):
    """Panes in a frame; x and y in its plane, z out of it. deep: the other side of the wall, where they are seen, too."""
    p = y.piece(); w = y.w; T = w['trim']; D = w['dark']; pl = lambda *q: at + turned @ V3(*q); hw, hh = wide / 2, high / 2
    if y.n == 2: # round at the top
        r = hw + .02; c = hh - r + .03; out = [(-hw, -hh)] + [(hw, -hh)] + [(math.cos(a) * hw, c + math.sin(a) * hw) for a in np.linspace(0, math.pi, 9)]; p.prism(out, .04, GLASS, at, turned)
        P = [pl(-r, -hh, .02), pl(-r, 0, .02)] + [pl(math.cos(a) * r, c + math.sin(a) * r, .02) for a in np.linspace(math.pi, 0, 9)] + [pl(r, 0, .02), pl(r, -hh, .02)]; p.beam(P, turned @ V3(0, 0, 1), .11, .065, T, OCT(.25)); p.box((wide + .16, .07, .14), T, pl(0, -hh - .01, .025), turned, .015); p.ball(pl(0, c + r + .005, .05), .045, T, 7)
        p.plain((.022, high - .06, .05), D, pl(0, -.01, .012), turned)
        for h in (-hh + high * .3, -hh + high * .6): p.plain((wide, .022, .05), D, pl(0, h, .012), turned)
        for a in (.8, math.pi - .8): p.plain((.02, hw * .95, .045), D, pl(math.cos(a) * hw * .5, c + math.sin(a) * hw * .5, .012), turned @ about((0, 0, 1), a - math.pi / 2))
    else:
        p.plain((wide, high, .04), GLASS, at, turned)
        for q in (-1, 1): p.box((.07, high + .04, .1), T, pl(q * (hw + .02), 0, .02), turned, .015)
        p.box((wide + .14, .075, .13), T, pl(0, -hh - .01, .025), turned, .015); p.box((wide + .12, .07, .12), T, pl(0, hh + .005, .02), turned, .015)
        if y.n == 1: p.prism([(-hw - .05, 0), (hw + .05, 0), (.06, .055), (-.06, .055)], .07, T, pl(0, hh + .035, .02), turned)
        if y.n == 1: # lozenges of lead
            m = max(2, round(high / .22))
            for i in range(-1, m + 1):
                for q in (-1, 1):
                    a, b = V3(-hw, -hh + (i + (q < 0)) * high / m, 0), V3(hw, -hh + (i + (q > 0)) * high / m, 0)
                    if min(a[1], b[1]) < -hh - .001 or max(a[1], b[1]) > hh + .001: continue
                    d = b - a; p.plain((.018, np.linalg.norm(d), .045), D, pl(*(a + b) / 2 + V3(0, 0, .01)), turned @ about((0, 0, 1), math.atan2(d[1], d[0]) - math.pi / 2), 'y')
            p.plain((.022, high, .05), D, pl(0, 0, .01), turned)
        else:
            p.plain((.03, high, .06), D, pl(0, 0, .01), turned)
            for h in ((-.14, .14) if high > .7 else (0,)): p.plain((wide, .028, .06), D, pl(0, h, .01), turned)
            if luck in (1, 3): # boarded up
                for i, h in enumerate((-.2, .16)): p.box((wide + .1, .15, .025), PATCH, pl(0, h * high / .86, .065), turned @ about((0, 0, 1), (.12, -.17)[i]), .005)
    if deep: # inside
        p.plain((wide, high, .03), GLASS, pl(0, 0, -deep), turned); p.plain((.026, high, .05), D, pl(0, 0, -deep), turned)
        for h in (-high / 6, high / 6): p.plain((wide, .024, .045), D, pl(0, h, -deep), turned)
        for q in (-1, 1): p.box((.07, high + .12, .07), w['timber'], pl(q * (hw + .025), 0, -deep), turned, .012); p.box((wide + .12, .07, .09), w['timber'], pl(0, q * (hh + .025), -deep), turned, .012)
    y.put(p, name)

def cut(b, holes, out):
    """What the hatches leave of a board (x0, x1, a, b): the largest part comes first."""
    x0, x1, a, e = b
    for z0, z1 in holes:
        if x0 > HATCH - .01 or x1 < -HATCH + .01 or a > z1 - .01 or e < z0 + .01: continue
        u, v = max(a, z0), min(e, z1)
        for q in ((x0, x1, a, u), (x0, x1, v, e), (x0, -HATCH, u, v), (HATCH, x1, u, v)):
            if q[1] - q[0] > .03 and q[3] - q[2] > .03: cut(q, holes, out)
        return
    size = lambda q: (q[1] - q[0]) * (q[3] - q[2]); out.append(b); i = len(out) - 1
    while i > 0 and size(out[i]) > size(out[i - 1]) + 1e-6: out[i], out[i - 1] = out[i - 1], out[i]; i -= 1
def boards(y, top, z0, z1, rows, lengths, name, inset=.075, holes=()):
    w = y.w; half = BEAM - .05; wide = 2 * half / rows; size = (z1 - z0) / lengths; n = 2 if y.n == 3 else 3
    for r in range(rows):
        x0 = -half + wide * r; x1 = x0 + wide
        for k in range(lengths + r % 2):
            shift = .5 if r % 2 and lengths > 1 else 0.
            if r % 2 and lengths == 1 and k > 0: continue
            parts = []; cut((x0, x1, max(z0, z0 + size * (k - shift)), min(z1, z0 + size * (k + 1 - shift))), holes, parts); board(y, top, *parts[0], name, inset, n); y.rest += [(top, *q, name, inset, n) for q in parts[1:]]
def board(y, top, x0, x1, a, b, name, inset, n):
    """One of n planks side by side."""
    w = y.w; full = 2 * (BEAM - .05) / 9; n = max(1, round(n * (x1 - x0) / full)); wide = x1 - x0; L = []
    if True:
        if True:
            for i in range(9):
                z = lerp(a, b, i / 8); ww = hullWidth(top, z) - inset; l, rr = max(x0, -ww), min(x1, ww)
                if rr - l < .04:
                    if L: break
                    continue
                L.append((l, rr, z))
            if len(L) < 2: return
            if all(abs(q[0] - x0) < 1e-6 and abs(q[1] - x1) < 1e-6 for q in L): L = [L[0], L[4], L[-1]]
            z = [q[2] for q in L]; e = .012; rs = [(*L[0], 1)] + [(lerp(L[0][0], L[1][0], e / (z[1] - z[0])), lerp(L[0][1], L[1][1], e / (z[1] - z[0])), z[0] + e, 0)] + [(*q, 0) for q in L[1:-1]] + [(lerp(L[-1][0], L[-2][0], e / (z[-1] - z[-2])), lerp(L[-1][1], L[-2][1], e / (z[-1] - z[-2])), z[-1] - e, 0)] + [(*L[-1], 1)]
            seams = [x0 + wide * (i + 1) / n + rnd(-.01, .01) for i in range(n - 1)]; g = .012; dips = [rnd(-1, 0) * w['wob'] * .7 for _ in range(n)]; R = []
            for l, rr, zz, end in rs:
                g = min(.007, (rr - l) / 14); q = [min(max(s, l + g * (3 * i + 2)), rr - g * (3 * (n - 1 - i) - 1)) for i, s in enumerate(seams)]; t = top - (.011 if end else 0); low = top - .013; pts = [(l, top - .07), (rr, top - .07), (rr, low), (rr - g, t + dips[-1])]
                for i in range(n - 2, -1, -1): pts += [(q[i] + g, t + dips[i + 1]), (q[i], low), (q[i] - g, t + dips[i])]
                pts += [(l + g, t + dips[0]), (l, low)]; R.append([V3(px, py, zz) for px, py in pts])
            m = len(R[0]); mats = [w['split'], w['split']] + [w['deck']] * (m - 3) + [w['split']]
            if y.n == 3 and rng.rand() < .12: j = 3 + 3 * rng.randint(n); mats[j] = PATCH
            p = y.piece(); p.angle = 70; off = [rnd(0, 6) for _ in range(n + 1)]; p.loft(R, w['deck'], w['split'], mats=mats, us=[0, 0] + [off[min((q - 2) // 3, n)] for q in range(2, m)])
            if len(L) == 3 or z[-1] - z[0] > 1.5: # pegs, where the beams are
                for zz in (z[0] + .1, z[-1] - .1):
                    lr = min(rs, key=lambda q: abs(q[2] - zz))
                    for i in range(n):
                        c = x0 + wide * (i + .5) / n
                        if lr[0] + .05 < c < lr[1] - .05: p.lathe([(.013, -.01), (.013, .0015 + dips[i])], w['dark'], (c, top, zz), sides=5)
            y.put(p, name)

def decks(y):
    w = y.w; T, D, B, M = w['trim'], w['dark'], w['timber'], w['metal']; n3 = y.n == 3
    boards(y, DECK, -9.9, 9.5, 9, 4, 'deck', holes=(HATCHES[0], (HATCHES[0][1], HATCHES[1][1]), HATCHES[2])); boards(y, QUARTER, QUARTERFRONT - .12, 9.9, 9, 2, 'quarterdeck'); boards(y, FORE, -10.6, FOREEND + .12, 9, 1, 'forecastle')
    fore = hullWidth(1.8, FOREEND) - .14
    def panel(x, wide, mid, high, z, out, door=False):
        p = y.piece(); m = max(2, round(wide / .22)); t = wide - .01 # boards that stand, in a frame
        R = []
        for i in range(m):
            c = x - t / 2 + t * (i + .5) / m; p.box((t / m - .002, high, .08 - (.008 if i % 2 else 0)), PATCH if n3 and rng.rand() < .08 else PAINT, (c, mid, z), edge=.01, along='y', steps=1)
        for q in (-1, 1): p.box((t, .11, .03), T if y.n == 2 else D, (x, mid + q * (high / 2 - .06), z + out * .05), edge=.01)
        if not door and y.n != 3: p.box((t * .5, high * .42, .02), D if y.n == 1 else T, (x, mid, z + out * .045), edge=.008); p.box((t * .5 - .07, high * .42 - .07, .03), PAINT, (x, mid, z + out * .05), edge=.012)
        return p
    z = QUARTERFRONT + .02; top = QUARTER - .073; over = DECK + DOOR[1]
    for k in range(6):
        q = -1 if k < 3 else 1; p = y.piece()
        if k in (2, 3): # above the door
            p.box((.792, top - over, .08), PAINT, (q * .4, (top + over) / 2, z), edge=.008, steps=1); p.box((.796, .05, .15), T, (q * .4, over + .027, z), edge=.012)
            if y.n == 2: p.ball((q * .02, over + .05, z - .07), .03, M, 6)
        else:
            x0, x1 = (1.755, 4.) if k in (0, 5) else (.805, 1.748); upright(p, q, x0, x1, DECK + .002, top, z, .08, PAINT, .23, w); wide = min(x1, hullWidth(top, z) - .12) - x0; c = x0 + wide / 2
            for o in (-1, 1): # a frame on both sides of it
                for h in (.08, 1.02, top - DECK - .07): p.box((wide - .02, .11, .03), T if y.n == 2 and o < 0 else D, (q * c, DECK + h, z + o * .05), edge=.01)
                for i in (0, 1): p.box((.09, top - DECK - .28, .028), T if y.n == 2 and o < 0 else D, (q * (x0 + .05 + (wide - .1) * i), DECK + (top - DECK) / 2, z + o * .05), edge=.008)
            if k in (1, 4): p.box((.07, DOOR[1] - .003, .13), T, (q * (DOOR[0] + .04), DECK + .003 + DOOR[1] / 2, z), edge=.015, ends=True)
            if y.n != 3 and k in (1, 4): p.box((wide * .5, .5, .02), D if y.n == 1 else T, (q * c, DECK + 1.5, z - .045), edge=.008); p.box((wide * .5 - .07, .43, .03), PAINT, (q * c, DECK + 1.5, z - .05), edge=.012)
        y.put(p, 'overdoor' if k in (2, 3) else 'cabinwall')
    for k in range(5): wide = 2 * fore / 5; x = -fore + wide * (k + .5); y.put(panel(x, wide, (FORE + DECK) / 2 - .035, FORE - DECK - .075, FOREEND - .02, 1), 'forewall')
    def stairs(x, z, rise, steps, way, wide, deep=.29):
        p = y.piece(); h = rise / steps; ats = []
        for i in range(steps - 1):
            top = h * (i + 1); at = z - way * deep * (steps - 1 - i - .5); ats.append((top, at)); p.box((wide - .02, .05, deep + .03), w['deck'] if not (n3 and i == 2) else PATCH, (x, DECK + top - .025, at), edge=.015, wear=w['wob'] * .4, steps=1); p.plain((wide - .1, top - .05, deep - .004), D, (x, DECK + (top - .05) / 2, at + way * .02))
        a, b = V3(x, DECK + ats[0][0] - h, ats[0][1] - way * .16), V3(x, DECK + ats[-1][0], ats[-1][1] + way * .13) # cheeks
        for q in (-1, 1): p.prism([(a[2], DECK + .002), (a[2], DECK + .16), (b[2], b[1] + .035), (b[2], DECK + .002)], .045, B if y.n != 2 else PAINT, (x + q * (wide / 2 - .02), 0, 0), about((0, 1, 0), -math.pi / 2) @ np.diag([1., 1, 1]), .008)
        y.put(p, 'stairs')
    for q in (-1, 1): stairs(q * 1.95, QUARTERFRONT - .06, QUARTER - DECK, 9, 1., .95, .28)
    stairs(0., FOREEND + .06, FORE - DECK, 4, -1., 1.2)
    def railing(x0, x1, h, z):
        p = y.piece(); p.beam([V3(x, h + .83, z) for x in np.linspace(x0, x1, 4)], (0, 0, 1), .14, .07, T, CAPRAIL); p.box((x1 - x0, .05, .12), D, ((x0 + x1) / 2, h + .025, z)); n = max(2, int((x1 - x0) / .24)); gone = rng.randint(1, max(2, n - 1)) if n3 else -1
        for i in range(n):
            x = lerp(x0 + .06, x1 - .06, i / (n - 1))
            if i == gone: p.rope((x, h + .05, z), (x + .02, h + .8, z), .016); continue
            line = {1: [(.034, .04), (.034, .09), (.02, .12), (.034, .16), (.05, .27), (.04, .4), (.02, .6), (.022, .66), (.034, .68), (.022, .71), (.032, .74), (.032, .8)], 2: [(.036, .04), (.036, .08), (.018, .11), (.042, .2), (.046, .27), (.018, .39), (.028, .42), (.018, .45), (.046, .57), (.042, .64), (.018, .73), (.036, .76), (.036, .8)], 3: [(.03, .04), (.034, .2), (.028, .5), (.032, .8)]}[y.n]
            p.lathe(line, PAINT if y.n != 3 else B, (x, h, z), about((0, 0, 1), rnd(-.02, .02) if n3 else 0), 7 if y.n != 3 else 5)
        for x in (x0 + .03, x1 - .03): pass
        y.put(p, 'railing')
    railing(-1.42, 0., QUARTER, QUARTERFRONT - .04); railing(0., 1.42, QUARTER, QUARTERFRONT - .04); railing(-fore, -.65, FORE, FOREEND + .04); railing(.65, fore, FORE, FOREEND + .04)
    for i, (z0, z1) in enumerate(HATCHES):
        p = y.piece()
        if i == 1: x = -HATCH - .05; coaming(p, y, (x, z0 - .09), (x, z1 + .09)); y.put(p, 'companionway')
        else: hatch(p, w, y.n, (0, DECK, (z0 + z1) / 2), z1 - z0 + .09, i); y.put(p, 'hatch')

def upright(p, side, x0, x1, y0, y1, z, thick, mat, wide, w):
    """A wall of boards that stand side by side, from x0 out to x1 or to the hull."""
    W = lambda h: hullWidth(h, z) - .08; hs = np.linspace(y0, y1, 160); ws = np.array([W(h) for h in hs]); x1 = min(x1, ws.max() - .012); n = max(1, round((x1 - x0) / wide))
    def span(x): q = hs[ws >= x]; return (q[0], q[-1]) if len(q) else (hs[ws.argmax()],) * 2
    for i in range(n):
        a, b = lerp(x0, x1, i / n) + .001, lerp(x0, x1, (i + 1) / n) - .001; xs = sorted([a, b] + [v for v in (ws[0], ws[-1], *(lerp(a, b, k) for k in (.33, .67))) if a + .01 < v < b - .01 and ws.min() < b - .01]); m = PATCH if w['wob'] > .01 and rng.rand() < .1 else mat
        p.prism([(side * x, span(x)[0]) for x in xs] + [(side * x, span(x)[1]) for x in xs[::-1]], thick - (.01 if i % 2 else 0), m, (0, 0, z), edge=.008)

def coaming(p, y, a, b, lining=.14):
    """The side of the companionway, from a to b (x, z), with a rail for those who would fall in."""
    w = y.w; D, B, T = w['dark'], w['timber'], w['trim']; a, b = V3(a[0], DECK, a[1]), V3(b[0], DECK, b[1]); d = unit(b - a); L = np.linalg.norm(b - a); aside = abs(d[0]) > .5; al = 'x' if aside else 'z'
    size = lambda wide, high, l: (l, high, wide) if aside else (wide, high, l); c = (a + b) / 2; p.box(size(.09, .2 + lining, L), D, c + V3(0, .1 - lining / 2, 0), edge=.008, wear=0, along=al, ends=True, steps=6)
    n = 2 if aside else 4; at = [mix(a, b, .02 + .96 * i / (n - 1)) for i in range(n)]
    for q in at:
        if y.n == 3: p.rod(q + V3(0, .15, 0), q + V3(0, .93, 0), .032, .028, B, 6)
        else: p.box((.062, .3, .062), B, q + V3(0, .33, 0), edge=.012, along='y'); p.lathe([(.026, .46), (.03, .5), (.02, .53), (.032, .64), (.024, .76), (.02, .82), (.032, .85), (.032, .92)], B if y.n == 1 else PAINT, q, sides=7)
    if y.n == 3: # what is left of the rail, and a rope
        p.tube([a + V3(0, .95, 0), c + V3(0, .955, 0) + d * L * .02, b + V3(0, .95, 0)], [.032, .036, .03], B, 7)
        for h in (.42, .68): p.rope(at[0] + V3(0, h, 0), at[-1] + V3(0, h, 0), .013, .03, 5, 4)
    else:
        p.beam([a + V3(0, .95, 0), c + V3(0, .95, 0), b + V3(0, .95, 0)], np.cross(d, (0, 1, 0)), .085, .075, T if y.n == 2 else B, CAPRAIL)
        for h in (.52,): p.box(size(.04, .05, L - .1), B, c + V3(0, h, 0), edge=.01, along=al)

def hatch(p, w, n, at, deep, i=0):
    """A grating: light falls through it."""
    D, B = w['dark'], w['timber']; at = np.array(at, float); wide = 2 * HATCH + .1
    for q in (-1, 1): p.box((.09, .34, deep + .09), D, at + V3(q * wide / 2, .03, 0), edge=.018, ends=True, along='z'); p.box((wide + .09, .34, .09), D, at + V3(0, .03, q * deep / 2), edge=.018)
    for a in (-1, 1):
        for b in (-1, 1): p.box((.13, .16, .13), IRON, at + V3(a * wide / 2, .1, b * deep / 2), edge=.02, along='y')
    for k in range(1, 8): p.box((.05, .05, deep - .02), PATCH if n == 3 and k == 3 + i else B, at + V3(-wide / 2 + wide * k / 8, .172, 0), edge=.008, wear=.002)
    m = 6 if deep > 1.05 else 5
    for k in range(1, m + 1):
        if n == 3 and k == 3 and i: continue # this one broke
        p.plain((wide - .02, .036, .05), B, at + V3(0, .18, -deep / 2 + deep * k / (m + 1)))
    if n == 2: 
        for q in (-1, 1): p.ring(.05, .011, IRON, at + V3(q * .3, .215, 0), about((0, 0, 1), .15), 10, 4)

LOOKS = ((-7.6, FORE, 8., 13., .2), (-.35, DECK, 8.8, 14.8, .23), (6.75, QUARTER, 8.7, 12., .16))
def masts(y):
    w = y.w; B, D, M = w['timber'], w['dark'], w['metal']; n3 = y.n == 3
    for m, (z, deck, joint, top, r) in enumerate(LOOKS):
        split = deck + .9; f = y.piece(); f.rod((0, keelAt(along(z, -1.)) + .05, z), (0, split, z), r * 1.04, r, B, 14, steps=2); f.lathe([(r + .15, 0), (r + .15, .03), (r + .11, .06), (r + .09, .12), (r + .03, .15)], D, (0, deck, z), sides=14)
        for i in range(8 if y.n != 3 else 0): a = i / 8 * math.tau; f.box((.09, .13, .05), B, (math.cos(a) * (r + .07), deck + .1, z + math.sin(a) * (r + .07)), about((0, 1, 0), -a + math.pi / 2), .01, along='y')
        for h in (.42, .5) if y.n == 2 else (.45,): f.lathe([(r + .012, -.03), (r + .02, 0), (r + .012, .03)], IRON, (0, deck + h, z), sides=14)
        y.put(f, 'mastfoot'); p = y.piece(); H = joint - split; p.tube([(rnd(-1, 1) * y.w['wob'] * (0 < i < 5), split + H * i / 5, z) for i in range(6)], [r * lerp(1, .82, (i / 5) ** 1.6) for i in range(6)], B, 14)
        for i in range(4): # iron, and rope wound around between
            at = lerp(split + .4, joint - .5, i / 3); rr = r * lerp(1, .82, ((at - split) / H) ** 1.6); p.lathe([(rr + .008, 0), (rr + .014, .012), (rr + .014, .055), (rr + .008, .067)], IRON, (0, at, z), sides=14)
            if i < 3 and (y.n != 1 or i == 1):
                h = at + (joint - 1. - split) / 6 + rnd(-.1, .1); rr = r * lerp(1, .82, ((h - split) / H) ** 1.6); k = 5 if y.n == 2 else 4 + rng.randint(3); line = [(rr, -.004)]
                for j in range(k): line += [(rr + .008, j * .026 + .002), (rr + .017, j * .026 + .013), (rr + .008, j * .026 + .024)]
                p.lathe(line + [(rr, k * .026 + .004)], 'Rope', (0, h, z), sides=12)
        if m < 2: # cleats at the height of a hand
            for q in (-1, 1): c = V3(q * (r + .03), split + .28, z); p.box((.05, .1, .04), B, c, edge=.008); p.tube([c + V3(q * .03, -.13, 0), c + V3(q * .035, 0, 0), c + V3(q * .03, .13, 0)], [.011, .022, .011], B, 6)
        y.put(p, 'mast') if False else None; low = p; y.put(low, 'lowermast'); p = y.piece(); wide = .95 if m == 1 else .65; nest(p, y, V3(0, joint, z), r, wide, m == 1); y.put(p, 'top')
        p = y.piece(); p.tube([(0, lerp(joint - .01, top, t), z) for t in (0, .3, .65, 1.)], [r * .72, r * .68, r * .55, r * .36], B, 12)
        for t in (.32, .62): h = lerp(joint, top, t); rr = r * lerp(.72, .36, t); p.lathe([(rr + .014, -.025), (rr + .02, 0), (rr + .014, .025)], IRON, (0, h, z), sides=10)
        p.lathe([(.04, -.02), (.075, .0), (.08, .02), (.05, .045), (.07, .09), (.06, .13), (.02, .155), (0, .16)] if y.n != 2 else [(.06, 0), (.085, .03), (.05, .05), (.045, .07), (.09, .1), (.07, .14), (.02, .17), (0, .2)][:7] + [(0, .165)], M, (0, top - .02, z), sides=10); y.put(p, 'topmast')
    heel, tip = V3(0, 2.55, -8.6), V3(0, 4.6, -15.); mid = mix(heel, tip, .55); d = unit(tip - heel); F = facing(d); p = y.piece(); p.tube([mix(heel, mid, t) for t in (0, .5, 1)], [.19, .175, .15], B, 12); c = V3(0, FORE + .3, heel[2])
    for q in (-1, 1): p.box((.16, .66, .22), D, c + V3(q * .23, .0, 0), edge=.03, ends=True); p.studs([c + V3(q * .31, h, 0) for h in (-.16, .16)], (q, 0, 0), .03)
    p.box((.62, .18, .24), D, c + V3(0, -.21, 0), edge=.02); p.box((.62, .12, .26), D, c + V3(0, .27, 0), edge=.02); c = V3(0, 3.05, -11.5); p.prism([(-.17, -.475), (.17, -.475), (.13, .1), (.17, .475), (-.17, .475), (-.13, .1)], .22, D, c, about((0, 1, 0), math.pi / 2), .015)
    for k in range(7 if y.n != 1 else 5): t = .43 + .012 * k; q = mix(heel, tip, t); p.lathe([(.172, -.018), (.185, 0), (.172, .018)], 'Rope', q, upto(d), 12)
    y.put(p, 'bowsprit'); p = y.piece(); p.tube([mix(mid, tip, t) for t in (0, .5, 1)], [.15, .12, .08], B, 12); p.lathe([(.155, -.05), (.17, -.03), (.17, .03), (.155, .05)], IRON, mid, upto(d), 12); p.lathe([(.08, -.03), (.1, 0), (.095, .03), (.05, .06), (0, .075)], M, tip, upto(d), 10)
    q = mix(mid, tip, .5); p.lathe([(.13, -.03), (.14, 0), (.13, .03)], IRON, q, upto(d), 10); y.put(p, 'jibboom'); a = V3(0, AFTTOP + .1, sternAt(AFTTOP)); p = y.piece(); p.rod(a, a + V3(0, 2.3, .75), .05, .03, B, 8, steps=1); p.ball(a + V3(0, 2.3, .75), .045, M, 8); p.lathe([(.07, 0), (.065, .06), (.05, .09)], D, a, upto(unit(V3(0, 2.3, .75))), 8); y.put(p, 'flagstaff')

def nest(p, y, at, r, wide, large):
    """The round top; the largest is a crow's nest."""
    w = y.w; B, D = w['timber'], w['dark']; n = 20 if large else 16; m = 9 if large else 7
    O = [(math.cos(a) * wide, math.sin(a) * wide) for a in [i / n * math.tau for i in range(n)]] # boards, cut round
    for i in range(m):
        x0, x1 = -wide + 2 * wide * i / m, -wide + 2 * wide * (i + 1) / m; e = .006; u0, u1 = x0 + e, x1 - e; f = lambda x: math.sqrt(max(wide * wide - x * x, .0012)) - .01
        us = np.linspace(u0, u1, 4); L = [(u, f(u)) for u in us] + [(u, -f(u)) for u in us[::-1]]; p.prism([(q[0], -q[1]) for q in L], .05, w['deck'], at + V3(0, -.03, 0), about((1, 0, 0), -math.pi / 2), .006)
    p.lathe([(wide - .06, -.062), (wide - .01, -.07), (wide, -.05), (wide, -.02), (wide - .02, 0)], D, at, sides=n) if y.n == 2 else p.ring(wide - .035, .032, D, at + V3(0, -.05, 0), sides=n, around=6)
    p.lathe([(r * .8, -.34), (r + .1, -.32), (r + .13, -.22), (r + .06, -.14), (r + .06, -.05)], D, at, sides=12)
    for i in range(8): a = i / 8 * math.tau + .2; d = V3(math.cos(a), 0, math.sin(a)); p.between(at + d * r * .85 + V3(0, -.3, 0), at + d * (wide - .1) + V3(0, -.075, 0), .05, .06, B, edge=.01)
    if not large: return
    R = wide - .04
    if y.n == 1: # rails on turned posts
        for i in range(12): a = i / 12 * math.tau; d = V3(math.cos(a), 0, math.sin(a)) * R; p.lathe([(.026, -.01), (.026, .1), (.016, .14), (.03, .26), (.016, .42), (.026, .62), (.026, .72)], B, at + d, sides=6)
        p.ring(R, .036, D, at + V3(0, .735, 0), sides=24, around=7); p.ring(R, .02, 'Rope', at + V3(0, .4, 0), sides=24, around=5)
    elif y.n == 2: # staves like a barrel
        for i in range(24): a = i / 24 * math.tau; d = V3(math.cos(a), 0, math.sin(a)); p.box((.225, .69, .03), PAINT if i % 2 else D, at + d * (R + .0) + V3(0, .34, 0), about((0, 1, 0), math.pi / 2 - a), .008, along='y')
        for h in (.12, .56): p.ring(R + .017, .012, IRON, at + V3(0, h, 0), sides=24, around=5, flat=2.4)
        p.ring(R, .034, w['trim'], at + V3(0, .71, 0), sides=24, around=7)
    else: # poles, rope and a torn piece of canvas
        T = []
        for i in range(9): a = i / 9 * math.tau; d = V3(math.cos(a), 0, math.sin(a)) * R; q = at + d * rnd(.96, 1.02) + V3(0, rnd(.68, .76), 0); T.append(q); p.rod(at + d - V3(0, .01, 0), q, .026, .02, B, 6)
        p.ring(R, .03, B, at + V3(0, .7, 0), about((1, 0, 0), .02), 24, 6)
        for h in (.25, .47): p.tube([at + V3(math.cos(a) * (R + .02), h + .03 * math.sin(a * 4.5) ** 2, math.sin(a) * (R + .02)) for a in np.linspace(0, math.tau, 36, endpoint=False)], .013, 'Rope', 4, closed=True)
        C = np.linspace(-.2, 1.5, 12); p.loft([[at + V3(math.cos(a) * q, h + .03 * math.sin(a * 9), math.sin(a) * q) for q, h in ((R + .035, .72), (R + .05, .4), (R + .04, .06 + .06 * math.sin(a * 11)), (R + .032, .07 + .06 * math.sin(a * 11)), (R + .042, .4), (R + .027, .72))] for a in C], 'Canvas')

def cask(p, at, turn, size, w, n):
    r, h = .25 * size, .72 * size; line = [(0, .045), (r * .77, .045), (r * .77, 0), (r * .86, 0), (r * .965, h * .25), (r, h * .5), (r * .965, h * .75), (r * .86, h), (r * .77, h), (r * .77, h - .045), (0, h - .045)]; p.lathe(line, w['timber'], at, turn, 16)
    for t in (.06, .27, .73, .94): q = lerp(r, r * .86, (2 * t - 1) ** 2) + .004; b = lerp(r, r * .86, (2 * t - 1 + .05) ** 2) + .009; p.lathe([(q, -.022), (q + .006, -.02), (b, .02), (b - .006, .022)], IRON, at + turn @ V3(0, h * t, 0), turn, 16)
    p.lathe([(.022, 0), (.018, .02)], 'WoodPale', at + turn @ V3(r * .98, h * .5, 0), turn @ about((0, 0, 1), -math.pi / 2), 6)

def fittings(y):
    w = y.w; T, D, B, M = w['trim'], w['dark'], w['timber'], w['metal']; n3 = y.n == 3
    for side in (-1, 1):
        for z in PORTS:
            y.put(None, ''); p = y.piece(); ww = hullWidth(DECK + .95, z); t = about((0, 0, 1), side * .25); c = V3(side * (ww + .27), DECK + 1.005, z); pl = lambda *q: c + t @ V3(side * q[0], q[1], q[2])
            for i in range(3): p.box((.555, .05, .23), PATCH if n3 and i == 1 and z < -4 else PAINT, pl(0, .005, -.233 + .233 * i), t, .01, along='x')
            for q in (-1, 1): p.box((.06, .025, .64), D, pl(q * .17, -.03, 0), t, .006); p.prism([(-.3, -.025), (.12, -.02), (.2, 0), (.12, .02), (-.3, .025)], .012, IRON, pl(0, .034, q * .22), t @ about((0, 1, 0), 0 if side > 0 else math.pi) @ about((1, 0, 0), -math.pi / 2)); p.rope(pl(.18, .03, q * .3), (side * (ww - .005), DECK + 1.3 - .02, z + q * .3), .009)
            p.ring(.04, .008, IRON, pl(.18, -.05, 0), t, 8, 4); y.put(p, 'hatchlid')
    y.put(None, ''); y.put(None, '')
    for at, s in (((-1.5, DECK, -5.9), 1.), ((-2.05, DECK, -5.95), 1.), ((1.18, DECK, 4.2), .95)): p = y.piece(); cask(p, V3(*at), about((0, 1, 0), rnd(0, 6)), s, w, y.n); y.put(p, 'barrel')
    p = y.piece(); t = about((0, 1, 0), .15); c = V3(1.7, DECK, -5.95); crate(p, c, t, (.7, .6, .7), w, y.n); y.put(p, 'crate')
    helm = V3(0, QUARTER + .98, 5.5); p = y.piece()
    for q in (-1, 1): # the stand of the wheel
        z = helm[2] - .2 + q * .11
        if y.n == 2: p.prism([(-.2, -.98), (.2, -.98), (.2, -.9), (.1, -.8), (.06, -.4), (.09, -.12), (.07, .07), (-.07, .07), (-.09, -.12), (-.06, -.4), (-.1, -.8), (-.2, -.9)], .075, D, (0, helm[1], z), edge=.012); p.lathe([(.075, 0), (.06, .02)], M, (0, helm[1], z + q * .035), about((1, 0, 0), q * math.pi / 2), 12)
        else: p.box((.16, 1.05, .08), B, (0, QUARTER + .52, z), edge=.018, ends=True); p.box((.4, .1, .08), B, (0, QUARTER + .05, z), edge=.02, ends=True); [p.between((s * .19, QUARTER + .08, z), (s * .07, QUARTER + .34, z), .05, .05, B, (0, 0, 1)) for s in (-1, 1)]
    p.rod((0, helm[1], helm[2] - .42), helm, .05, .05, IRON, 10)
    line = [(.1, -.12), (.14, -.115), (.14, -.1)]
    for i in range(6): line += [(.118, -.09 + i * .03), (.134, -.075 + i * .03)]
    p.lathe(line + [(.118, .09), (.14, .1), (.14, .115), (.1, .12)], 'Rope', helm - V3(0, 0, .2), about((1, 0, 0), math.pi / 2), 12); y.put(p, 'wheelstand')
    p = y.piece(); binnacle(p, V3(0, QUARTER, 4.85), w, y.n); y.put(p, 'binnacle')
    for side in (-1, 1):
        for k in range(2):
            z, high = 5.6 + 2.1 * k, 2.7; s, h = along(z, high), heightParam(high); n = outward(side, s, h); at = hullAt(side, s, h) + n * .02; window(y, at, about((0, 1, 0), math.atan2(n[0], n[2])) @ about((1, 0, 0), -math.asin(n[1])), .62, .6, 'cabinwindow', k * 2 + (side > 0), .125)
        for m in range(3):
            z = LOOKS[m][0] + .7; high = DECK + .98 if m == 1 else FORETOP - .2 if m == 0 else AFTTOP - .25; p = y.piece(); x = side * (hullWidth(high, z) + .13); p.box((.34, .07, 2.), D, (x, high, z), edge=.018, ends=True, along='z')
            if m == 1: p.box((.3, .04, 1.9), IRON, (x, high - .05, z), edge=.01, along='z')
            for i in range(5): # chains down to the wale
                zz = LOOKS[m][0] - .15 + .42 * i
                if abs(zz - z) < .99: p.box((.022, .1, .05), IRON, (x + side * .168, high, zz), edge=.005)
            y.put(p, 'channel')
        p = y.piece(); head = V3(side * (hullWidth(2.7, -9.2) + .62), 2.86, -9.35); anchor(p, head, side, w, y.n); y.put(p, 'anchor')
    p = y.piece(); fig = V3(0, 2.88, bowAt(2.88) - 1.15); root, end = V3(0, 2.62, bowAt(2.62) - .2), fig + V3(0, -.12, .16)
    p.beam([mix(root, end, t) + V3(0, -.05 * math.sin(t * math.pi), 0) for t in np.linspace(0, 1, 6)], (1, 0, 0), .34, .38, D, OCT(.2), taper=[1.1, 1, .9, .8, .72, .66])
    for q in (-1, 1): carve(p, T, mix(root, end, .5) + V3(q * .155, .02, 0), about((0, 1, 0), q * math.pi / 2) , q, .5, False)
    p.lathe([(.14, -.05), (.17, -.03), (.17, .03), (.13, .05)], T, end, upto(unit(end - root)), 12); y.put(p, 'figurebracket')

def crate(p, at, t, size, w, n):
    a, h, b = size; B, D = w['timber'], w['dark']; pl = lambda *q: at + t @ V3(*q); m = 3
    p.plain((a - .06, h - .04, b - .06), D, pl(0, h / 2, 0), t)
    for i in range(m):
        y0 = h * (i + .5) / m; k = h / m - .012
        for q in (-1, 1): p.box((a - .02, k, .025), PATCH if n == 3 and i == q else w['deck'], pl(0, y0, q * (b / 2 - .025)), t @ about((0, 0, 1), rnd(-.012, .012)), .006); p.box((.025, k, b - .06), w['deck'], pl(q * (a / 2 - .025), y0, 0), t, .006)
        p.box((a - .01, .03, b / m - .012), w['deck'], pl(0, h - .012, b * (i + .5) / m - b / 2), t, .008)
    for q in (-1, 1):
        for r in (-1, 1): p.box((.08, h, .025), D, pl(q * (a / 2 - .04), h / 2, r * (b / 2 - .003)), t, .006)
        if n != 2: p.between(pl(q * .0 - a / 2 + .06, .06, q * (b / 2 - .003)), pl(a / 2 - .06, h - .06, q * (b / 2 - .003)), .07, .022, D, t @ V3(0, 0, 1), edge=.005)
        else: [p.box((.05, h + .02, .015), IRON, pl(s * .2, h / 2, q * (b / 2 - .005)), t, .004) for s in (-1, 1)]

def binnacle(p, at, w, n):
    D, B, M = w['dark'], w['timber'], w['metal']; at = np.asarray(at, float)
    if n == 2: p.lathe([(.23, 0), (.23, .06), (.18, .1), (.15, .16), (.17, .4), (.2, .62), (.23, .66), (.23, .72)], D, at, about((0, 1, 0), math.pi / 8), 8); [p.lathe([(r, 0), (r + .012, .012), (r, .024)], M, at + V3(0, h, 0), about((0, 1, 0), math.pi / 8), 8) for r, h in ((.235, .03), (.158, .15), (.232, .67))]
    else:
        p.box((.4, .66, .32), D, at + V3(0, .37, 0), edge=.02); p.box((.46, .06, .38), B, at + V3(0, .03, 0), edge=.018)
        for q in (-1, 1): p.box((.17, .46, .02), B, at + V3(q * .092, .38, .163), edge=.008); p.box((.17, .46, .02), B, at + V3(q * .092, .38, -.163), edge=.008); p.ball(at + V3(q * .02, .4, .18), .012, M, 5)
    p.box((.48, .05, .4), B, at + V3(0, .74, 0), edge=.015, ends=True); p.lathe([(.12, 0), (.15, .0), (.155, .02), (.13, .035), (.118, .03), (.11, .018), (0, .018)], M, at + V3(0, .765, 0), sides=16)
    p.lathe([(.105, .0), (.105, .012)], 'Paper', at + V3(0, .775, 0), sides=12); p.prism([(0, -.085), (.014, 0), (0, .085), (-.014, 0)], .006, IRON, at + V3(0, .792, 0), about((1, 0, 0), -math.pi / 2) @ about((0, 0, 1), .5))

def anchor(p, head, side, w, n):
    D = w['dark']; p.box((1.3, .16, .16), D, head + V3(-side * .52, .02, 0), edge=.025, ends=True); p.lathe([(.055, -.03), (.055, .03)], IRON, head + V3(side * .13, .02, 0), about((0, 0, 1), math.pi / 2), 10)
    for q in (-1, 1): p.rope(head + V3(q * .02, .06, 0), head + V3(0, -.34, 0), .018)
    p.ring(.085, .017, IRON, head + V3(0, -.38, 0), about((1, 0, 0), math.pi / 2), 12, 6); p.rod(head + V3(0, -.42, 0), head + V3(0, -1.6, 0), .042, .06, IRON, 8); c = head + V3(0, -.56, 0)
    for q in (-1, 1): p.box((.05, .11, .98), w['timber'], c + V3(q * .025, 0, 0), edge=.018, along='z', ends=True)
    for z in (-.36, -.18, .18, .36): p.box((.115, .125, .035), IRON, c + V3(0, 0, z), edge=.012, along='x')
    A = [head + V3(0, h, z) for h, z in ((-1.17, -.5), (-1.42, -.38), (-1.58, -.18), (-1.65, 0), (-1.58, .18), (-1.42, .38), (-1.17, .5))]; p.tube(A, [.018, .042, .055, .062, .055, .042, .018], IRON, 7)
    for q in (-1, 1): p.prism([(0, .16), (.1, -.02), (.07, -.1), (-.07, -.1), (-.1, -.02)], .028, IRON, head + V3(0, -1.29, q * .405), about((1, 0, 0), q * .42), .008)

def inside(y):
    """What the hatches leave of the deck's boards, the companionway, the lower deck, and what stands there and in the cabin."""
    w = y.w; T, D, B, M = w['trim'], w['dark'], w['timber'], w['metal']; n3 = y.n == 3; z0, z1 = HATCHES[1]; soft_ = 'Cloth@cloth'
    for b in y.rest: board(y, *b)
    p = y.piece(); coaming(p, y, (HATCH + .05, z0 - .09), (HATCH + .05, z1 + .09)); y.put(p, 'companionway'); p = y.piece(); coaming(p, y, (-HATCH - .005, z1 + .045), (HATCH + .005, z1 + .045), .07); y.put(p, 'companionway')
    p = y.piece(); p.box((2 * HATCH - .004, .2, .09), D, (0, DECK - .1, z0 - .047), edge=.014, ends=True); p.box((2 * HATCH - .03, .012, .06), M if y.n == 2 else IRON, (0, DECK + .001, z0 - .045), edge=.004); y.put(p, 'sill')
    p = y.piece(); steps, deep = 9, .28; h = (DECK - LOWER) / steps; lean = math.atan2(h, deep) # the stair: steep, but one can walk it
    for i in range(1, steps): p.box((2 * HATCH - .1, .05, deep + .02), PATCH if n3 and i in (3, 6) else w['deck'], (0, DECK - h * i - .025, z0 + deep * (i - .5)), edge=.014, wear=w['wob'] * .3, steps=1)
    for q in (-1, 1):
        a, b = V3(q * (HATCH - .035), DECK - .11, z0 - .02), V3(q * (HATCH - .035), LOWER, z0 + deep * (steps - 1) - .02); m = lambda v, k: (v[2], v[1] + k)
        p.prism([m(a, -.17), m(a, 0), m(mix(a, b, .93), .13), (b[2] + .05, LOWER + .14), (b[2] + .05, LOWER - .003), (b[2] - .16, LOWER - .003)], .05, B if y.n != 2 else PAINT, (a[0], 0, 0), about((0, 1, 0), -math.pi / 2), .008)
        for i in range(1, steps, 3): p.studs([(a[0] + q * .025, DECK - h * i - .03, z0 + deep * (i - .5))], (q, 0, 0), .016)
    p.box((2 * HATCH - .15, .1, .1), B, (0, DECK - .16, z0 - .03), edge=.01); p.box((2 * HATCH - .15, .06, .1), B, (0, LOWER + .026, z0 + deep * (steps - 1) - .08), edge=.01); y.put(p, 'stair')
    for k in range(1, 5): z, at = -7.4 + 2.9 * k, LOWER - .139; ww = hullWidth(at - .07, z) - .1; p = y.piece(); p.box((2 * ww, .14, .16), B, (0, at, z), steps=2); y.put(p, 'floorbeam')
    boards(y, LOWER, -LOWEREND, LOWEREND, 9, 3, 'lowerdeck', .18)
    for e in (-1, 1): # walls at its ends
        for q in (-1, 1):
            p = y.piece(); z = e * (LOWEREND + .03); upright(p, q, 0, 4, LOWER - .058, DECK - .074, z, .06, w['hull'], .27, w)
            for at in (LOWER + .3, .95): l = hullWidth(at - .05, z) - .16; p.box((l, .12, .035), D, (q * (l / 2 + .003), at, z - e * .045), edge=.01, ends=True, along='x'); p.studs([(q * l * (i + .5) / 6, at + .02 * (-1) ** i, z - e * .062) for i in range(6)], (0, 0, -e), .013)
            y.put(p, 'endwall')
    # In the cabin: a bed
    p = y.piece(); c = V3(-1.85, DECK + .002, 8.05); pl = lambda *q: c + V3(*q); K = PAINT if y.n == 2 else D
    p.box((.82, .4, 1.86), K, pl(-.01, .22, 0), edge=.012); p.box((.86, .06, 1.9), D, pl(0, .03, 0), edge=.012)
    for i in range(2): z = -.46 + .92 * i; p.box((.02, .24, .82), B, pl(.41, .21, z), edge=.008, along='z'); p.lathe([(.022, 0), (.012, .012), (.02, .022), (0, .03)], M, pl(.42, .22, z), about((0, 0, 1), -math.pi / 2), 7)
    p.box((.78, .12, 1.8), 'Linen', pl(-.02, .54, 0), edge=.035, wear=.006, steps=3); p.box((.6, .11, .34), 'Linen', pl(-.02, .64, .7), edge=.04, wear=.008, steps=2, ends=True)
    X = np.linspace(-.38, .37, 7); p.loft([[(c[0] + x, c[1] + .632 + .014 * math.sin(x * 9 + i * 1.7) + .012 * math.sin(i * 2.1) - (.045 if j in (0, 6) else 0), c[2] + z) for j, x in enumerate(X)] + [(c[0] + x, c[1] + .56, c[2] + z) for x in X[::-1]] for i, z in enumerate(np.linspace(-.89, .42, 8))], soft_)
    p.box((.05, .3, 1.88), B, pl(.42, .5, 0), edge=.014, along='z', bend=0); p.box((.86, .75, .05), B, pl(0, .398, .945), edge=.014, along='x'); p.box((.86, .05, .07), T, pl(0, .775 - .025, .94), edge=.012); p.box((.86, .56, .04), B, pl(0, .3, -.945), edge=.012, along='x')
    y.put(p, 'bed')
    p = y.piece(); c = V3(1.4, DECK + .002, 7.95); S_ = [(x, z) for x in (-.4, .4) for z in (-.64, .64)] # a table with a chart on it
    for i in range(4): p.box((.248, .06, 1.5), B if not (n3 and i == 2) else PATCH, pl2(c, -.375 + .25 * i, .77, 0), edge=.01, along='z', ends=True)
    for x in (-.4, .4): p.box((.03, .12, 1.26), D, pl2(c, x, .69, 0), edge=.008)
    for z in (-.64, .64): p.box((.78, .12, .03), D, pl2(c, 0, .69, z), edge=.008)
    p.box((.02, .09, .4), B, pl2(c, -.42, .685, -.25), edge=.006); p.ball(pl2(c, -.435, .685, -.25), .016, M, 6)
    for x, z in S_:
        if y.n == 1: p.box((.08, .73, .08), B, pl2(c, x, .367, z), edge=.012, along='y')
        elif y.n == 2: p.lathe([(.045, 0), (.05, .05), (.025, .09), (.045, .2), (.05, .4), (.025, .58), (.045, .62), (.045, .74)], B, pl2(c, x, 0, z), sides=9)
        else: p.box((.09, .73, .07), D, pl2(c, x, .367, z), about((0, 0, 1), rnd(-.02, .02)), .014, along='y')
    for x in (-.4, .4): p.box((.045, .05, 1.24), D, pl2(c, x, .14, 0), edge=.01)
    p.box((.7, .008, 1.), 'Parchment', pl2(c, -.02, .803, .06), about((0, 1, 0), .06), .002); y.put(p, 'table')
    p = y.piece(); c = V3(-2.1, DECK + .002, 5.7); A = [(math.cos(a) * .26, .34 + math.sin(a) * .175) for a in np.linspace(0, math.pi, 7)] # a chest with a round lid
    p.box((.48, .34, .88), B, pl2(c, 0, .175, 0), edge=.012, along='z'); p.prism(A, .92, D if y.n != 2 else PAINT, c, edge=.012); p.box((.52, .05, .92), D, pl2(c, 0, .03, 0), edge=.01)
    for z in (-.3, .3): p.box((.51, .35, .05), IRON, pl2(c, 0, .175, z), edge=.006, along='y'); p.prism([(x * 1.035, .34 + (h - .34) * 1.03) for x, h in A], .05, IRON, pl2(c, 0, 0, z), edge=.004)
    p.box((.02, .13, .11), M, pl2(c, .262, .33, 0), edge=.006); p.ring(.05, .009, IRON, pl2(c, 0, .24, -.465), about((1, 0, 0), math.pi / 2), 10, 5); p.ring(.05, .009, IRON, pl2(c, 0, .24, .465), about((1, 0, 0), math.pi / 2), 10, 5); y.put(p, 'chest')
    p = y.piece(); c = V3(2.3, DECK + .002, 6.1) # shelves, with a bar that keeps things in when the ship leans
    for z in (-.48, .48): p.box((.32, 1.7, .04), D, pl2(c, 0, .85, z), edge=.01, along='y')
    for i in range(5): p.box((.3, .035, .93), B, pl2(c, 0, .1 + .39 * i, 0), edge=.006, along='z')
    for i in range(1, 4): p.rod(pl2(c, -.14, .1 + .39 * i + .13, -.47), pl2(c, -.14, .1 + .39 * i + .13, .47), .01, .01, M if y.n != 3 else 'Rope', 5)
    for i, (a, e) in enumerate(((-.45, .43), (-.45, .1), (-.2, .45))): # books
        z = a; f = .1 + .39 * i + .018
        while z < e:
            t = rnd(.028, .06); hh = rnd(.19, .27)
            if rng.rand() > .1: m = (soft_, 'Leather', PAINT, 'Leather')[rng.randint(4)]; b = pl2(c, rnd(-.01, .02), f + hh / 2, z + t / 2); p.plain((.2, hh, t - .004), m, b, about((1, 0, 0), rnd(-.05, .05))); p.plain((.19, hh - .02, t - .014), 'Paper', b + V3(.012, .001, 0))
            z += t
    for z, r, h in ((.2, .045, .2), (.32, .05, .24)): p.lathe([(r, 0), (r, h * .55), (r * .35, h * .75), (r * .35, h), (r * .45, h)], 'Glaze' if z < .3 else 'Clay', pl2(c, 0, .508, z), sides=9)
    for i in range(4): p.rod(pl2(c, -.04 + .07 * (i % 2) + .02 * (i // 2), 1.32 + .05 * (i // 2), -.42), pl2(c, -.04 + .07 * (i % 2), 1.32 + .05 * (i // 2), .3), .026, .026, 'Parchment', 7)
    y.put(p, 'shelves'); p = y.piece(); c = V3(0, DECK + .002, 9.24) # a bench below the windows
    p.box((2.58, .38, .4), D, pl2(c, 0, .19, 0), edge=.012, along='x', steps=2)
    for i in range(4): p.box((.56, .26, .02), PAINT if y.n != 3 else B, pl2(c, -.93 + .62 * i, .2, -.205), edge=.008, along='x'); y.n == 2 and p.box((.4, .13, .02), T, pl2(c, -.93 + .62 * i, .2, -.211), edge=.006, along='x')
    for i in range(3): p.box((.868, .075, .44), soft_, pl2(c, -.876 + .876 * i, .413, 0), edge=.028, wear=.004, steps=3, ends=True, along='x')
    y.put(p, 'bench')
    for x, z, s in ((1.45, 3., 1.), (1.4, 3.62, 1.), (1.32, 4.22, .95), (1.3, -5.4, .95)): p = y.piece(); cask(p, V3(x, LOWER + .002, z), about((0, 1, 0), rnd(0, 6)), s * 1.08, w, y.n); y.put(p, 'barrel')
    for x, h, z, s, t in ((-1.42, 0, 3.3, .7, .08), (-1.32, 0, 4.15, .7, -.1), (-1.42, .606, 3.32, .5, .3)): p = y.piece(); crate(p, V3(x, LOWER + .002 + h, z), about((0, 1, 0), t), (s + .03, s * .86, s + .03), w, y.n); y.put(p, 'crate')
def pl2(c, *q): return c + V3(*q)

def build(n):
    rng.seed(40 + n); y = Yard(n); sides(y); bones(y); stern(y); decks(y); masts(y); fittings(y); inside(y); return y
FILES = dict(SideLeft=((0, 124),), SideRight=((125, 249),), Bones=((250, 288),), Stern=((289, 306),), Decks=((307, 373), (447, 455)), Rooms=((374, 394), (456, 459)), Masts=((395, 409),), Fittings=((410, 446),),
             LowerDeck=((460, 490), (496, 502)), Cabin=((491, 495),))
def numbers(f): return [i for a, b in FILES[f] for i in range(a, b + 1)]
