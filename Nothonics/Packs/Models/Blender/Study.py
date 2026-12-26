"""For scholars and alchemists, and what is worth money: books, scrolls, globes, clocks, scales, coins, jewels, keys."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from homekit import *
def side(o, x, y=0., z=0.): return place(place(o, turn=(0, 0, -90)), (x, y, z))
def flat(o, z, turn=0., at=(0, 0)): place(o, turn=(90, 0, 0)); place(o, scale=(1, -1, 1)); o.data.flip_normals(); return place(o, (*at, z), (0, 0, turn))
def bend(points, r, m='Brass', sides=6): return tube(curve(points, 4), r, sides, m)
@kind('Furniture/Book', 6)
def one_book(v):
    w, h, t = ((.17, .24, .05), (.2, .28, .07), (.14, .2, .035), (.24, .33, .085), (.16, .23, .045), (.42, .27, 0))[v - 1]
    if v == 6: open_book(w, h); tube([(.02, -.02, .03), (.024, -.12, .03), (.03, -.17, .004)], .003, 4, 'Cloth@accent'); return
    m = ('Leather', 'LeatherPale@main', 'Cloth@main', 'LeatherDark', 'LeatherPale@main')[v - 1]; q = {1: 4, 2: 5, 3: 0, 4: 4, 5: 3}[v]; book_flat(w, h, t, (0, 0, 0), cover=m, bands=q, clasp='Brass' if v in (2, 4) else 'Leather' if v == 5 else None, detail=2); z = t
    if v == 1: b = since(); relief('flower', .1, (0, 0, 0), .004, wood='Gold')
    elif v == 2:
        b = since(); relief('sun', .11, (0, 0, 0), .004, wood='Gold'); [prism([(0, 0), (.045, 0), (.03, .015), (.015, .03), (0, .045)], .005, mat='Brass', bevel=.0015, back=True).data.transform(Matrix.Translation((x * h / 2, 0, y * w / 2)) @ Matrix.Diagonal((-x, 1, -y, 1))) for x in (-1, 1) for y in (-1, 1)]
    elif v == 3: b = since(); prism([(-.07, -.045), (.07, -.045), (.07, .045), (-.07, .045)], .002, mat='Parchment', bevel=.0005, back=True); tube([(.05, .0, -.06), (.06, -.0, -.1)], .0022, 4, 'Cloth@accent')
    elif v == 4:
        b = since(); strap([(-.12, 0, z_) for z_ in (.115, -.115)], .03, .004, 'Iron', .06, (1, 0, 0)); strap([(.12, 0, z_) for z_ in (.115, -.115)], .03, .004, 'Iron', .06, (1, 0, 0)); prism([(0, .05), (.035, 0), (0, -.05), (-.035, 0)], .007, mat='Iron', bevel=.002, back=True); blob((.03, .012, .03), (0, -.008, 0), mat='CrystalClear@accent', sub=2)
    else: b = since(); relief('moon', .1, (0, 0, 0), .003, wood='Silver')
    for o in added(b): place(o, turn=(-90, 0, 0)); place(o, (0, 0, z))
@kind('Furniture/BookPile', 4)
def pile(v):
    z = 0.
    if v == 1:
        for i in range(5): t = rnd(.035, .07); book_flat(.17 + rnd(-.03, .03), .25 + rnd(-.03, .04), t, (rnd(-.015, .015), rnd(-.015, .015), z), rnd(-16, 16), bands=pick(0, 4), clasp=pick(None, 'Brass'), detail=2); z += t + .001
    elif v == 2: # two stacks and one that leans
        for x, n in ((-.17, 4), (.16, 2)):
            z = 0
            for i in range(n): t = rnd(.04, .065); book_flat(.17, .24, t, (x + rnd(-.01, .01), rnd(-.02, .02), z), 90 + rnd(-10, 10), bands=pick(0, 4)); z += t + .001
        book(.16, .23, .04, (.03, -.2, .012), (-62, 0, 14), 'LeatherPale@main', 3) if False else None; o = open_book(.36, .24, (.05, -.32, 0), (0, 0, -14)); candle((.16, .0, z), .08, .02, 'fire1')
    elif v == 3: # tall, crooked, about to fall
        x = y = 0.
        for i in range(10): t = rnd(.03, .075); book_flat(rnd(.14, .2), rnd(.2, .28), t, (x, y, z), rnd(-28, 28), bands=pick(0, 3, 4), clasp=pick(None, None, 'Brass')); z += t + .001; x += rnd(-.016, .024); y += rnd(-.016, .016)
    else: # tied with a cord, and loose ones, a skull of a small beast? no: an hourglass of the reader
        for i in range(4): book_flat(.17 - .008 * i, .25 - .008 * i, .05, (0, 0, z), 2 * (-1) ** i, bands=4 if i % 2 else 0); z += .051
        z -= .001; tube([(-.128, 0, z / 2), (-.12, 0, z + .003), (.12, 0, z + .003), (.128, 0, z / 2), (.128, 0, .003), (-.128, 0, .003)], .004, 5, 'Rope', closed=True); tube([(0, -.09, z / 2), (0, -.084, z + .004), (0, .084, z + .004), (0, .09, z / 2), (0, .09, .003), (0, -.092, .003)], .004, 5, 'Rope', closed=True); [tube([(.0, 0, z + .005), (s * .03, .02, z + .018), (s * .035, -.01, z + .012), (0, 0, z + .008)], .0035, 5, 'Rope') for s in (-1, 1)]; book(.15, .22, .04, (.19, -.02, .0), (0, 14, 8), bands=3); book_flat(.16, .22, .045, (-.02, -.23, 0), 24)
@kind('Furniture/Scrolls', 3)
def scrolls(v):
    if v == 1: # a heap
        for i, (x, y, z, a) in enumerate(((-.02, -.08, 0, 4), (.0, -.02, 0, -3), (.01, .05, 0, 6), (.0, -.05, .042, -4), (.02, .015, .042, 7), (-.01, -.02, .083, 12))): scroll(rnd(.28, .36), rnd(.022, .027), (x, y, z), (0, 0, a), pick('Cloth@accent', 'Cloth@main', 'Leather'), rods=i == 5)
        drawn(lambda a, b: ((a - .5) * .22 + .28, (b - .5) * .3 - .06, .002 + .05 * np.maximum(0, np.abs(b - .5) - .32) ** 1.5 * 8), 'page', 4, 12)
    elif v == 2: # in a standing basket
        weave_basket(.12, .15, .32, rows=13, sides=18)
        for i in range(9):
            r = .024; a = i * 2.4; q = .085 * math.sqrt(i / 9); l = rnd(.42, .6); b = since(); scroll(l, r, ribbon=pick(None, 'Cloth@accent', 'Cloth@main'), rods=i % 4 == 0, sides=8); [place(o, turn=(0, -90, 0)) for o in added(b)]; [place(o, (q * math.cos(a), q * math.sin(a), .03 + l / 2), (rnd(-6, 6) - 60 * q * math.sin(a), rnd(-6, 6) + 60 * q * math.cos(a), 0)) for o in added(b)]
    else: # a map lies open, held by a stone and a candle
        w, h = .62, .44; drawn(lambda a, b: ((a - .5) * w, (b - .5) * h, .0025 + 0 * a), 'map', 6, 4); board((w, h, .0015), (0, 0, .001), mat='Parchment', bevel=0, wear=0, cuts=0); [place(scroll(h + .06, .021, ribbon=None, rods=True), (s * (w / 2 + .01), 0, 0), (0, 0, 90)) for s in (-1, 1)]; place(rock((.07, .06, .045), 9, 70, 'StoneDark'), (-.2, .15, .002)); candle((.2, .13, .003), .06, .024, 'fire1', 5); b = since(); tube([(0, 0, 0), (0, 0, .1), (.012, 0, .14)], .003, 5, 'Brass'); tube([(0, 0, 0), (.0, 0, .1)], .003, 5, 'Brass'); [bpy.data.objects.remove(o) for o in added(b)]; tube([(-.02, -.1, .006), (.06, -.05, .012), (.03, -.13, .006)], .003, 5, 'Brass'); blob((.012,) * 3, (.06, -.05, .012), mat='Brass', sub=1)
@kind('Furniture/ScrollSingle', 3)
def scroll_single(v):
    if v == 1: scroll(.3, .028, sides=14)
    elif v == 2: scroll(.32, .03, rods=True, ribbon='Cloth@main', sides=14); [lathe([(0, 0), (.016, 0), (.017, .004), (.012, .007), (0, .007)], 10, (.01, -.052, .012), (70, 0, 0), 'Wax')]
    else: # half open
        n = 22; L = .26; sp = [(-.16 + .0, .004)]; drawn(lambda a, b: ((a - .5) * L, -.17 + b * .27, .004 + 0 * a), 'page', 1, 6); board((L, .27, .003), (0, -.035, .0015), mat='Parchment', bevel=0, wear=0, cuts=0); scroll(L + .002, .026, (0, .115, 0), ribbon=None, rods=True, sides=14); sheet(1, 10, lambda a, b: ((a - .5) * L, -.17 - .014 * np.sin(b * 4.4), .016 - .014 * np.cos(b * 4.4)), (L, .06), 'Parchment', .002)
def globe_ball(r, at, tilt=23):
    n = 24; o = drawn(lambda a, b: (r * np.cos(a * math.tau) * np.cos((b - .5) * math.pi), r * np.sin(a * math.tau) * np.cos((b - .5) * math.pi), r * np.sin((b - .5) * math.pi)), 'globe', n, 14); modify(o, 'WELD', merge_threshold=1e-5) if False else None; return place(soften(o, 60), at, (0, tilt, 40))
@kind('Furniture/Globe', 2)
def globe(v):
    if v == 1: # on a table
        r = .15; c = (0, 0, .235); lathe([(0, 0), (.09, 0), (.095, .012), (.05, .03), (.018, .045), (.022, .06), (.012, .075), (0, .075)], 18, mat='WoodDark'); globe_ball(r, c); q = math.radians(23); T = [(0, 0)]; tube([(c[0] + (r + .016) * math.sin(a), 0, c[2] + (r + .016) * math.cos(a)) for a in np.linspace(q, q + math.pi, 17)], .0065, 6, 'Brass'); [tube([(c[0] + s * (r - .004) * math.sin(q), 0, c[2] + s * (r - .004) * math.cos(q)), (c[0] + s * (r + .024) * math.sin(q), 0, c[2] + s * (r + .024) * math.cos(q))], .006, 6, 'Brass') for s in (-1, 1)]
    else: # great, in a ring of wood on four legs
        r = .34; z = .78; globe_ball(r, (0, 0, z)); lathe([(r + .012, z - .02), (r + .1, z - .02), (r + .11, z), (r + .1, z + .015), (r + .012, z + .015), (r + .012, z - .02)], 32, mat='WoodRed'); [turned_leg(z - .02, .032, (x * (r + .055), y * (r + .055), 0), mat='WoodRed', style=2) for x, y, a in ring(4, 1, math.pi / 4)]; [board((.8, .035, .035), (0, 0, .16), (0, 0, a), 'WoodRed') for a in (45, 135)]; q = math.radians(23); tube([((r + .022) * math.sin(a), 0, z + (r + .022) * math.cos(a)) for a in np.linspace(0, math.tau, 41)[:-1]], .009, 6, 'Brass', closed=True); blob((.05, .05, .05), ((r + .03) * math.sin(q), 0, z + (r + .03) * math.cos(q)), mat='Brass'); lathe([(0, .17), (.05, .17), (.03, .2), (.02, .25), (0, z - r - .02)], 12, mat='Brass')
@kind('Furniture/Clock', 2)
def clock(v): # tall case, back at +y; node pendulum swings about its top
    W3, D, H = (.5, .3, 2.05) if v == 1 else (.44, .28, 1.9); m = 'WoodRed' if v == 1 else 'WoodDark'; y = -D / 2
    board((W3, D, .4), (0, 0, .24), mat=m, along='z', bevel=.008); panel(W3 - .02, .38, (0, y - .015, .24), .06, .02, m); board((W3 + .05, D + .05, .06), (0, 0, .03), mat='WoodDark', bevel=.012); board((W3 + .03, D + .03, .035), (0, 0, .455), mat='WoodDark', bevel=.01)
    w = W3 - .1; [board((.05, D - .04, .92), (x * (w / 2 - .02), .0, .93), mat=m, along='z') for x in (-1, 1)]; board((w, .015, .92), (0, D / 2 - .03, .93), mat='WoodDark', along='z'); [board((w - .08, .03, .05), (0, y + .035, z), mat=m) for z in (.5, 1.36)]; board((w - .08, D - .06, .03), (0, 0, 1.38), mat=m)
    board((W3, D, .5), (0, 0, 1.63), mat=m, along='z', bevel=.01); board((W3 + .05, D + .05, .04), (0, 0, 1.39), mat='WoodDark', bevel=.012); r = .185; c = 1.63
    drawn(lambda a, b: ((a - .5) * 2 * r, y - .006 + 0 * a, c + (b - .5) * 2 * r), 'clock', 1, 1); lathe([(r * .97, 0), (r * 1.14, 0), (r * 1.14, .012), (r * 1.05, .022), (r * .97, .012), (r * .97, 0)], 28, (0, y - .002, c), (90, 0, 0), 'Brass'); [prism(round_line([(-.008, -.03), (.008, -.03), (.011, l * .7), (0, l), (-.011, l * .7)], 2), .003, mat='Iron', bevel=0).data.transform(Matrix.Translation((0, y - .012 - .004 * i, c)) @ Matrix.Rotation(a, 4, 'Y')) for i, (l, a) in enumerate(((.095, .9), (.15, -.65)))]; blob((.025, .012, .025), (0, y - .02, c), mat='Brass', sub=1)
    if v == 1: prism(round_line([(-.28, 0), (.28, 0), (.27, .05), (.16, .08), (.1, .2), (.04, .13), (0, .24), (-.04, .13), (-.1, .2), (-.16, .08), (-.27, .05)], 3), .05, (0, y + .02, 1.88), mat=m, bevel=.01); board((W3 + .06, D + .05, .04), (0, 0, 1.885), mat='WoodDark', bevel=.012); [lathe([(0, 1.41), (.022, 1.41), (.022, 1.45), (.014, 1.48), (.018, 1.6), (.014, 1.8), (.022, 1.83), (.022, 1.87), (0, 1.87)], 10, (x * W3 / 2, y - .005, 0), mat='WoodDark') for x in (-1, 1)]
    else: # a small house on top, with a roof of shingles
        prism([(-W3 / 2, 0), (W3 / 2, 0), (0, .26)], D, (0, 0, 1.88), mat=m, bevel=.005); a = math.degrees(math.atan2(.26, W3 / 2)); [board((.38, D + .08, .02), (s * W3 / 4 * 1.08, 0, 1.88 + .135), (0, s * a, 0), 'RoofShingle', 'y') for s in (-1, 1)]; relief('bird', .12, (0, y - .0, 1.965), .012, wood='WoodPale'); [prism(round_line([(0, 0), (.04, .1), (0, .4), (-.04, .1)], 3), .02, (x * .19, y + .0, 1.42), mat='WoodPale', bevel=.004, back=True) for x in (-1, 1)] if False else None
    b = since(); tube([(0, 0, 0), (0, 0, -.62)], .006, 6, 'Brass'); lathe([(0, -.012), (.06, -.008), (.075, 0), (.06, .008), (0, .012)], 20, (0, 0, -.62), (90, 0, 0), 'Brass'); node('pendulum', [place(o, (0, -.02, 1.36)) for o in added(b)], (0, -.02, 1.36)); [(tube([(x, .02, 1.36), (x, .02, z)], .0025, 4, 'Iron'), lathe([(0, 0), (.026, 0), (.028, .01), (.028, .15), (.02, .165), (0, .17)], 12, (x, .02, z - .17), mat='Brass')) for x, z in ((-.085, 1.0), (.085, 1.15))]
@kind('Furniture/Bookstand', 3)
def bookstand(v): # who reads stands before it, at -y; the book lies about 1.1 high
    a = 32
    if v == 1: # a pillar with carved feet
        turned_leg(.95, .06, mat='WoodOak', style=2, sides=14); [side(prism(round_line([(0, .24), (.06, .2), (.12, .1), (.25, .06), (.27, 0), (.16, 0), (.07, .05), (0, .06)], 3), .06, mat='WoodOak', bevel=.009), 0).data.transform(Matrix.Rotation(q, 4, 'Z')) for q in (.785, 2.356, 3.927, 5.498)]; m = 'WoodOak'
    elif v == 2: # a wide-winged bird of brass carries it
        lathe([(0, 0), (.2, 0), (.21, .025), (.12, .05), (.04, .09), (.035, .4), (.06, .45), (.035, .5), (.03, .66), (.075, .7), (.08, .74), (0, .76)], 18, mat='Brass'); blob((.15, .17, .24), (0, .04, .86), mat='Brass', sub=3, shape=lambda c: c * (1 - .25 * smooth(c[:, 2], .2, 1))[:, None]); tube(curve([(0, .06, .95), (0, .09, 1.05), (0, .02, 1.12), (0, -.03, 1.1)], 3), [.05, .045, .04, .038, .036, .038, .038, .03, .02, .004], 9, 'Brass'); m = 'Brass'
        for x in (-1, 1): [prism(round_line([(0, 0), (.035, .1), (.02, l), (0, l + .03), (-.02, l), (-.03, .1)], 3), .014, mat='Brass', bevel=.004).data.transform(Matrix.Translation((x * .05, .06, .82)) @ Matrix.Rotation(math.radians(-a * .7), 4, 'X') @ Matrix.Rotation(x * q, 4, 'Y')) for q, l in ((.5, .3), (.75, .36), (1.0, .38), (1.25, .36), (1.5, .3))]
    else: # crossed boards, low, for a table or a kneeling reader: folding
        [side(prism(round_line([(-.2, 0), (-.12, 0), (.18, .48), (.26, .66), (.2, .68), (.1, .5)], 2), .024, mat='WoodDark', bevel=.004), x * .16) for x in (-1, 0, 1)]; [side(prism(round_line([(.2, 0), (.12, 0), (-.1, .36), (-.12, .42), (-.06, .42), (-.02, .36)], 2), .024, mat='WoodDark', bevel=.004), x * .08) for x in (-1, 1)]; tube([(-.19, 0, .22), (.19, 0, .22)], .012, 7, 'WoodPale')
    if v < 3:
        b = since(); board((.54, .38, .03), (0, 0, 0), mat='WoodOak' if v == 1 else 'Brass', bevel=.008); board((.54, .025, .06), (0, -.185, .02), mat='WoodOak' if v == 1 else 'Brass', bevel=.006); open_book(.46, .31, (0, .0, .015)); tube([(.02, .1, .045), (.03, -.1, .046), (.04, -.2, .05), (.045, -.215, -.04)], .004, 4, 'Cloth@accent'); [place(o, (0, -.01, 1.02 if v == 1 else 1.08), (a, 0, 0)) for o in added(b)]
        if v == 1: [relief('flower', .16, (0, 0, 0), .01, wood='WoodPale') if False else None]; [side(prism([(-.1, 0), (.14, .0), (.17, .16), (-.12, -.02)], .03, mat='WoodOak', bevel=.004), x * .1, 0, .9) for x in (-1, 1)]
    else: b = since(); open_book(.4, .27, (0, 0, 0)); [place(o, (0, .1, .44), (62, 0, 0)) for o in added(b)]; board((.42, .05, .02), (0, -.035, .335), (62, 0, 0), 'WoodDark')
@kind('Furniture/WritingSlate', 1)
def slate(v):
    b = since(); board((.27, .008, .37), (0, .002, .2), mat='StoneDark', bevel=.001, wear=.0005); [board((.028, .02, .4), (x * .14, 0, .2), mat='WoodPale', along='z', bevel=.004) for x in (-1, 1)]; [board((.26, .02, .028), (0, 0, z), mat='WoodPale', bevel=.004) for z in (.015, .386)]
    [tube([(-.1 + (k % 3) * .07 + rnd(0, .01), -.0035, .3 - .045 * (k // 3) + rnd(-.004, .004)), (-.075 + (k % 3) * .07, -.0035, .3 - .045 * (k // 3) + rnd(-.006, .006)), (-.05 + (k % 3) * .07, -.0035, .3 - .045 * (k // 3))], .0018, 4, 'StonePale') for k in range(9)]; relief('flower', .08, (.06, -.002, .1), .002, wood='StonePale'); [place(o, (0, .07, 0), (-14, 0, 0)) for o in added(b)]; tube([(.1, -.06, .007), (.17, -.045, .007)], .0065, 6, 'StonePale'); tube(curve([(-.12, .045, .4), (-.16, .0, .3), (-.17, -.03, .1), (-.15, -.05, .02)], 3), .002, 4, 'Rope'); blob((.07, .05, .035), (-.15, -.06, .018), mat='LinenDirty', lumps=.3)
@kind('Furniture/Easel', 2)
def easel(v):
    m = 'WoodPale' if v == 1 else 'WoodOak'; [tube([(x * .38, -.24, 0), (x * .06, .06, 1.75)], [.02, .016], 6, m) for x in (-1, 1)]; tube([(0, .52, 0), (0, .08, 1.72)], [.02, .016], 6, m); board((.62, .05, .03), (0, -.125, .7), mat=m, bevel=.005); board((.36, .025, .035), (0, .0, 1.35), mat=m); peg((0, .02, 1.7), r=.02)
    b = since(); w, h = (.66, .5) if v == 1 else (.48, .62); board((w, .02, h), (0, 0, h / 2), mat='Linen', bevel=.003, wear=0)
    if v == 1: q = [([(-w / 2 + .01, .01), (w / 2 - .01, .01), (w / 2 - .01, .16), (.05, .19), (-w / 2 + .01, .14)], 'Cloth@trim'), ([(-w / 2 + .01, .14), (-.1, .32), (.02, .24), (.12, .36), (w / 2 - .01, .16), (.05, .185)], 'Cloth@main'), (disc(.045, 16, (.2, .4)), 'Cloth@accent')]; [prism(o, .002 + .0008 * i, (0, -.011, 0), mat=c, bevel=0) for i, (o, c) in enumerate(q)]; [prism(stroke([(x, .1), (x + .004, .2), (x - .01, .29)], [.014, .01, .004]), .005, (0, -.012, 0), mat='WoodDark', bevel=0) for x in (-.2, -.13)]; [prism(disc(.05, 9, (x, .27)), .007, (0, -.012, 0), mat='Moss', bevel=.002) for x in (-.22, -.14)]
    else: board((w + .05, .035, .035), (0, 0, 0), mat='Gold', bevel=.008); board((w + .05, .035, .035), (0, 0, h), mat='Gold', bevel=.008); [board((.035, .035, h), (x * w / 2, 0, h / 2), mat='Gold', along='z', bevel=.008) for x in (-1, 1)]; board((w - .02, .002, h - .02), (0, -.011, h / 2), mat='Cloth@main', bevel=0, wear=0); relief('tree', .42, (0, -.012, h / 2), .003, {'trim': 'Cloth@light', 'main': 'Cloth@trim', 'accent': 'Cloth@accent'})
    [place(o, (0, -.115, .72), (-9.7, 0, 0)) for o in added(b)]; o = prism(round_line([(-.14, 0), (-.1, .09), (.05, .11), (.15, .04), (.13, -.07), (.02, -.09), (-.03, -.05), (-.09, -.08)], 3), .008, mat='WoodPale', bevel=.002); place(o, (.24, -.15, .75) if False else (0, 0, 0)); b = [o] + [blob((.03, .008, .026), (.09 * math.cos(i * .8 + .3), -.006, .06 * math.sin(i * .8 + .3)), mat=c, lumps=.4, sub=1) for i, c in enumerate(('Cloth@main', 'Cloth@accent', 'Cloth@trim', 'Linen', 'Moss'))]; [place(o, (.33, -.33, .012), (-88, 0, 30)) for o in b]; [place(o, (.33, -.33, .02 - .0), (0, 0, 0)) for o in ()]
    [tube([(.1 + .02 * i, -.14, .725), (.14 + .03 * i, -.145, .9)], .004, 5, 'WoodDark') for i in ()]
@kind('Furniture/Hourglass', 2)
def hourglass(v):
    if v == 1: r, h, m = .06, .22, 'WoodDark'
    else: r, h, m = .075, .28, 'Brass'
    [lathe([(0, z), (r * 1.15, z), (r * 1.2, z + .008), (r * 1.1, z + .018), (0, z + .018)], 16 if v == 2 else 6, mat=m, angle=30) for z in (0, h - .018)]; [lathe([(0, .018), (.007, .018), (.01, .04), (.006, .07), (.008, h / 2), (.006, h - .07), (.01, h - .04), (.007, h - .018), (0, h - .018)], 7, (x * r, y * r, 0), mat=m) for x, y, a in ring(3 if v == 1 else 4, 1, .5)]
    c = h / 2; g = [(r * .55, .022), (r * .78, .04), (r * .78, c * .55), (r * .5, c * .85), (.006, c)]; G = g + [(q, h - z) for q, z in g[-2::-1]]; lathe(smooth_profile(G, 3), 18, mat='Glass@light'); hoop(.006, c, .01, .004, 'Brass', 10); lathe([(r * .7, .024), (r * .74, .035), (r * .74, .05), (r * .35, .07), (0, .085)], 14, mat='Glow@glow' if v == 2 else 'Straw'); lathe([(0, c + .002), (.004, c + .005), (r * .45, h - c * .84), (r * .6, h - c * .7), (0, h - c * .75)], 14, mat='Glow@glow' if v == 2 else 'Straw'); tube([(0, 0, c), (0, 0, .08)], .0015, 4, 'Straw')
@kind('Furniture/Scale', 2)
def scale_(v): # a merchant's balance, on a table
    H = .42 if v == 1 else .5; m = 'Brass' if v == 1 else 'Iron'
    if v == 1: board((.42, .16, .035), (0, 0, .018), mat='WoodDark', bevel=.008); lathe([(0, .035), (.04, .035), (.025, .06), (.01, .08), (.012, .2), (.02, .22), (.01, .24), (.009, H - .02), (.016, H), (.008, H + .03), (0, H + .04)], 12, mat=m)
    else: lathe([(0, 0), (.1, 0), (.105, .014), (.04, .03), (.012, .06), (.012, H - .06), (.02, H - .05), (.012, H - .03), (0, H + .01)], 14, mat=m); prism(fit(picture('crown')[0][1], (0, H + .055), .09), .012, mat='Gold', bevel=.003)
    L = .19 if v == 1 else .24; t = math.radians(7 if v == 1 else 0); e = [(s * L * math.cos(t), H - .01 + s * L * math.sin(t)) for s in (-1, 1)]; o = prism(stroke([(-L, 0), (-L * .6, .012), (0, .012), (L * .6, .012), (L, 0)], [.008, .014, .026, .014, .008]), .01, mat=m, bevel=.002); place(o, (0, -.0, H - .015), (0, -math.degrees(t), 0)); prism([(-.004, 0), (.004, 0), (0, .06)], .003, (0, -.012, H - .01), (0, -math.degrees(t), 0), 'Gold', bevel=0)
    for i, (x, z) in enumerate(e):
        d = .21; [tube([(x, 0, z), (x + .065 * math.cos(a), .065 * math.sin(a), z - d)], .0016, 4, m) for a in (.5, 2.6, 4.7)]; tube([(x + .008 * math.cos(q), 0, z + .008 * math.sin(q)) for q in np.linspace(0, math.tau, 9)[:-1]], .002, 4, m, closed=True); lathe([(0, z - d - .018), (.045, z - d - .012), (.072, z - d + .004), (.068, z - d + .004), (.04, z - d - .009), (0, z - d - .013)], 18, (x, 0, 0), mat=m)
        if i == 0: coins(8, .035, (x, 0, z - d - .012), .013, high=.5)
        else: [lathe([(0, 0), (r, 0), (r * 1.05, r * .3), (r * .9, r * 1.6), (r * .35, r * 1.8), (r * .5, r * 2.3), (0, r * 2.5)], 10, (x + dx, dy, z - d - .012), mat='Iron' if v == 1 else 'Brass') for r, dx, dy in ((.018, -.015, .01), (.012, .025, -.012))]
    [lathe([(0, 0), (r, 0), (r * 1.05, r * .3), (r * .9, r * 1.6), (r * .35, r * 1.8), (r * .5, r * 2.3), (0, r * 2.5)], 10, (x, -.055 if v == 1 else -.15, .035 if v == 1 else 0), mat='Iron' if v == 1 else 'Brass') for r, x in ((.02, -.06), (.016, -.012), (.012, .028), (.009, .058))]
def alembic(at, s=1., glow='Glow@glow'):
    """A round flask with a beak on a small burner."""
    b = since(); [tube(curve([(math.cos(a) * .1, math.sin(a) * .1, 0), (math.cos(a) * .075, math.sin(a) * .075, .1)], 2), .006, 5, 'Iron') for a in (.5, 2.6, 4.7)]; tube([(.078 * math.cos(a), .078 * math.sin(a), .1) for a in np.linspace(0, math.tau, 17)[:-1]], .006, 5, 'Iron', closed=True); lathe([(0, 0), (.035, 0), (.04, .02), (.02, .04), (0, .042)], 12, mat='Brass'); flame((0, 0, .04), .05)
    lathe([(.0, .085)] + smooth_profile([(.05, .09), (.1, .14), (.105, .19), (.07, .25), (.026, .29), (.022, .36), (.03, .365)], 3), 20, mat='Glass@light'); lathe([(0, .09), (.05, .094), (.097, .14), (.1, .18), (0, .18)], 18, mat=glow); lathe([(.026, .35), (.05, .37), (.055, .41), (.035, .45), (0, .46)], 14, mat='Copper'); tube(curve([(.03, 0, .42), (.12, 0, .43), (.2, 0, .36), (.27, 0, .22)], 4), [.018] * 3 + [.014] * 4 + [.01] * 6, 8, 'Copper'); [place(o, at, scale=s) for o in added(b)]
def flame(at, h=.05): return lathe([(0, 0), (h * .16, h * .12), (h * .2, h * .3), (h * .1, h * .7), (0, h)], 7, at, mat='Glow@glow', name='flame')
def mortar(at, m='StoneCut'): pot([(.05, 0), (.055, .012), (.045, .03), (.075, .09), (.085, .1)], .014, at, mat=m, sides=18); tube([(at[0] - .01, at[1], at[2] + .035), (at[0] + .075, at[1] + .02, at[2] + .17)], [.02, .012], 8, m)
@kind('Furniture/AlchemyTable', 4)
def alchemy(v): # 2.1 x 1.35 x 1.0, the top is at 0.92
    H = .92
    if v == 1: # of oak with drawers and a shelf of bottles behind
        [board((2.1, .33, .06), (0, (i - 1) * .333, H - .03), mat='WoodOak', bevel=.01) for i in range(3)]; [board((.1, .1, H - .06), (x * .92, y * .4, (H - .06) / 2), mat='WoodDark', along='z', bevel=.012) for x in (-1, 1) for y in (-1, 1)]; [board((1.75, .03, .16), (0, y * .4, H - .14), mat='WoodOak') for y in (-1, 1)]; [board((.03, .7, .16), (x * .92, 0, H - .14), mat='WoodOak', along='y') for x in (-1, 1)]; board((1.8, .8, .035), (0, 0, .2), mat='WoodOak'); [ring_pull((x, -.416, H - .12), .025, .004, 'Brass') for x in (-.55, 0, .55)]; [board((.46, .02, .12), (x, -.41, H - .14), mat='WoodPale') for x in (-.55, 0, .55)]
    elif v == 2: # a slab of dark stone on two carved blocks
        board((2.1, 1.0, .09), (0, 0, H - .045), mat='StoneDark', bevel=.016, wear=.006); [board((.26, .72, H - .09), (x * .68, 0, (H - .09) / 2), mat='StoneCut', along='z', bevel=.02, wear=.006) for x in (-1, 1)]; [relief('moon', .3, (x * .68, -.36, .48), .02, wood='StonePale') for x in (-1, 1)]; board((1.2, .1, .14), (0, .2, .3), mat='StoneCut', bevel=.015)
    elif v == 3: # old and burnt, one leg is a stack of bricks
        [board((2.1 - .04 * (i % 2), .245, .055), (rnd(-.02, .02), (i - 1.5) * .25, H - .027), (0, 0, rnd(-.4, .4)), 'WoodOld', wear=.008, cuts=4) for i in range(4)]; [board((.09, .09, H - .055), (x * .9, y * .38, (H - .055) / 2), (0, 0, rnd(-5, 5)), 'WoodOld', 'z', wear=.008) for x, y in ((-1, -1), (-1, 1), (1, 1))]; [board((.2, .11, .068), (.88, -.36, .036 + .072 * i), (0, 0, 90 * (i % 2) + rnd(-8, 8)), 'Brick', bevel=.008) for i in range(12)]; [board((.08, .92, .07), (x * .88, 0, H - .09), mat='WoodDark', along='y') for x in (-1, 1)]; [flat(prism(round_line([(r * math.cos(a) * (1 + .3 * math.sin(a * 3)), r * math.sin(a)) for a in np.linspace(0, math.tau, 9)[:-1]], 2), .003, mat='Coal', bevel=0), H + .001, 0, (x, y)) for x, y, r in ((-.2, -.2, .09), (.5, .1, .13))]
    else: # a half round of red wood on turned legs, brass rail
        o = flat(prism([(-1.05, -.3)] + [(1.05 * math.sin(a), -.3 + .0 - 0 * a) for a in ()] + [(1.05, -.3), (1.05, .42), (-1.05, .42)] + [], .05, mat='WoodRed', along='x', bevel=.012), H - .025); [turned_leg(H - .05, .045, (x, y, 0), mat='WoodRed', style=s, sides=12) for x, y, s in ((-.92, -.18, 0), (.92, -.18, 0), (-.92, .34, 0), (.92, .34, 0))]; o = flat(prism([(1.0 * math.cos(a), -.3 - .2 * math.sin(a)) for a in np.linspace(0, math.pi, 13)], .05, mat='WoodRed', along='x', bevel=.012), H - .025); board((1.8, .5, .14), (0, .08, H - .12), mat='WoodRed'); [relief('flower', .11, (x, -.17, H - .12), .012, wood='Brass') for x in (-.7, 0, .7)]; tube([(-1.02, .39, H + .09), (1.02, .39, H + .09)], .01, 6, 'Brass'); [tube([(x, .39, H), (x, .39, H + .09)], .008, 6, 'Brass') for x in np.linspace(-1.02, 1.02, 6)]; board((1.7, .06, .05), (0, .34, .2), mat='WoodRed')
    f = lambda n, x, y, s=1.2, fill=None, m='Glass@light', **k: bottle(n, (x, y, H), s, m, k.pop('st', 'cork'), fill, 14, **k)
    if v == 1:
        alembic((-.45, .05, H), 1.0); f('round', -.18, .05, 1.3, st=None); [f(n, x, .34, s, None, m) for n, x, s, m in (('tall', -.9, .9, 'Glass@main'), ('onion', -.72, .9, 'Glass@accent'), ('square', .3, 1.0, 'Glass@trim'), ('squat', .47, 1.1, 'Glass@main'), ('flask', .64, 1.2, 'Glass@accent'))]; mortar((.42, -.18, H)); open_book(.46, .32, (.0 - .0, -.28, H), (0, 0, 6), page='herbs'); [book_flat(.17, .24, .05, (.85, .2, H + .051 * i), rnd(-15, 15)) for i in range(3)]; candle((.86, -.25, H), .1, .02, 'fire1'); [bottle(k, (-.6 + .22 * i, .1, .218), 1.2, pick('Glass@main', 'Glass@trim'), sides=10) for i, k in enumerate(('squat', 'round', 'tall', 'onion'))]; [weave_basket(.12, .15, .2, (.6, 0, .218), 6, 14)]
    elif v == 2:
        alembic((.45, .1, H), 1.05); f('round', .76, .1, 1.2, st=None); pot(smooth_profile([(.1, 0), (.17, .05), (.2, .13), (.21, .14)], 2), .014, (-.15, .05, H), mat='Bronze', sides=24); lathe([(.185, .11), (0, .11)], 20, (-.15, .05, H), mat='Glow@glow'); [soften(blob((.05,) * 3, (-.15 + .1 * math.cos(a), .05 + .1 * math.sin(a), H + .11), mat='Glow@glow', sub=1), 60) for a in (1, 3, 4.4)]; b = since(); [crystal_point((x, y, H), r, h, (a, c)) for x, y, r, h, a, c in ((-.78, .1, .045, .3, 4, -6), (-.7, .02, .035, .2, 14, 12), (-.86, .04, .03, .18, 8, -20), (-.76, .19, .03, .16, -20, 4))]; [f(k, x, .37, s, None, m) for k, x, s, m in (('tall', -.45, .9, 'Glass@main'), ('vial', -.3, 1.4, 'Glass@accent'), ('vial', -.23, 1.4, 'Glass@trim'), ('flask', .1, 1.2, 'Glass@main'))]; scroll(.32, .022, (.1, -.3, H), (0, 0, 10)); candle((-.45, -.3, H), .14, .022, 'fire1'); mortar((.75, -.28, H), 'StoneCut'); [candle((.93, y, H), h, .02, f'fire{i + 2}') for i, (y, h) in enumerate(((.38, .16), (.3, .09)))]
    elif v == 3:
        kettle_ = pot(smooth_profile([(.07, .03), (.13, .08), (.14, .16), (.11, .21), (.125, .225)], 2), .01, (.5, .1, H), mat='Iron', sides=20); [tube([(.5 + math.cos(a) * .08, .1 + math.sin(a) * .08, H + .06), (.5 + math.cos(a) * .1, .1 + math.sin(a) * .1, H)], .01, 5, 'Iron') for a in (.5, 2.6, 4.7)]; lathe([(.115, .18), (0, .18)], 18, (.5, .1, H), mat='Glow@glow'); tube([(.52, .1, H + .17), (.66, .2, H + .38)], .008, 5, 'WoodPale'); [f(k, x, y, s, None, m) for k, x, y, s, m in (('onion', -.75, .2, 1.1, 'Glass@accent'), ('round', -.55, .32, 1.2, 'Glass@main'), ('squat', -.36, .3, 1.2, 'Glass@trim'))]; b = since(); bottle('tall', (0, 0, 0), .9, 'Glass@main'); [place(o, (-.35, -.15, H + .035), (0, 90, 30)) for o in added(b)]; [flat(prism(round_line([(.0, 0), (.12, .03), (.16, -.05), (.05, -.09), (-.04, -.05)], 3), .004, mat='Glow@glow', bevel=0), H + .003, 0, (-.05, -.13))]; mortar((-.8, -.2, H), 'WoodDark'); papers_((.15, -.28, H)); [tube([(x, .37, H + .01), (x + .12, .4, H + .02)], [.012, .004], 5, 'Bone') for x in (.0, .14)]; candle((.82, .3, H), .05, .03, 'fire1', 6); candle((.9, .22, H), .1, .02, 'fire2'); blob((.14, .1, .09), (.18, .3, H + .04), mat='Moss', lumps=.4)
    else:
        b = since(); board((.36, .12, .02), (0, 0, .13), mat='WoodDark'); board((.36, .12, .02), (0, 0, .02), mat='WoodDark'); [board((.02, .12, .13), (x * .17, 0, .075), mat='WoodDark', along='z') for x in (-1, 1)]; [(lathe([(0, .03), (.012, .032), (.017, .045), (.017, .2), (.021, .204)], 9, (-.12 + .06 * i, 0, 0), mat='Glass@light'), lathe([(0, .034), (.0165, .046), (.0165, .1 + .02 * (i % 3)), (0, .1 + .02 * (i % 3))], 9, (-.12 + .06 * i, 0, 0), mat=('Glow@glow', 'Glass@accent', 'Glow@main', 'Glass@trim', 'Glow@accent')[i])) for i in range(5)]; [place(o, (.55, .1, H), (0, 0, -8)) for o in added(b)]; scale_table((-.6, .1, H)); alembic((.02, .12, H), .95); f('flask', .27, .12, 1.0, st=None); open_book(.42, .29, (-.1, -.3, H), page='stars'); mortar((.35, -.25, H), 'Brass'); [f(k, x, y, s, None, m) for k, x, y, s, m in (('square', .85, .25, 1.1, 'Glass@main'), ('onion', .83, .02, .9, 'Glass@accent'), ('vial', -.9, .25, 1.5, 'Glass@trim'), ('squat', -.88, -.1, 1.1, 'Glass@main'))]; candle((-.35, .3, H), .13, .02, 'fire1')
def scale_table(at): b = since(); scale_(1); [place(o, at, (0, 0, 12)) for o in added(b)]
def papers_(at):
    for i in range(3): o = drawn(lambda u, q: ((u - .5) * .2, (q - .5) * .28, .002 + .002 * i + 0 * u), pick('page', 'herbs', 'stars') if i < 2 else 'herbs', 1, 1); place(o, (at[0] + rnd(-.06, .06), at[1] + rnd(-.03, .03), at[2]), (0, 0, rnd(-25, 25)))
def crystal_point(at, r, h, lean=(0, 0), m='CrystalClear@main'):
    o = lathe([(0, 0), (r * .85, 0), (r, h * .15), (r * .9, h * .72), (0, h)], 6, mat=m, angle=5, wobble=.12); return place(o, at, (lean[0], lean[1], rnd(0, 60)))

# ---------------------------------------------------------------- riches
@kind('Furniture/Coins', 4)
def coin_heap(v):
    if v == 1: coins(16, .085, r=.017, high=.18)
    elif v == 2: # small towers
        for x, y, n, m in ((-.05, 0, 9, 'Gold'), (.0, .02, 6, 'Gold'), (.045, -.015, 11, 'Silver'), (-.01, -.045, 4, 'Copper')): [place(coin(.018, m), (x + rnd(-.002, .002), y + rnd(-.002, .002), .0043 * i), (0, 0, rnd(0, 40))) for i in range(n)]
        coins(7, .11, (.02, -.02, 0), .018, high=.0)
    elif v == 3: # a purse has opened
        o = lathe([(0, 0), (.045, .002), (.062, .02), (.06, .045), (.035, .07), (.028, .078), (.045, .1), (.05, .105), (.043, .1), (.02, .078)], 18, mat='Leather', wobble=.06); vary(o, lambda a, z: 1 + .05 * np.sin(a * 9) * smooth(z, .05, .08)); tube([(.031 * math.cos(a), .031 * math.sin(a), .076) for a in np.linspace(0, math.tau, 13)[:-1]], .0035, 5, 'Rope', closed=True); [place(q, (0, 0, .045), (72, 0, 0)) for q in list(bpy.context.scene.objects) if q.type == 'MESH']; coins(15, .07, (.0, -.13, 0), .017, high=.16)
    else: lathe([(.2, 0), (.15, .03), (.08, .065), (0, .08)], 18, mat='Gold', wobble=.08); coins(46, .2, (0, 0, 0), .019, high=.42)
def crown_(at, turn=(0, 0, 0), r=.085, m='Gold', kind_=0):
    b = since(); n = 32; z = lambda a: .045 + (.05 if kind_ == 0 else .035) * max(0, math.cos(a * (5 if kind_ == 0 else 8))) ** (1.5 if kind_ == 0 else .6); V = []; F = []; U = []
    for i in range(n): a = i * math.tau / n; [V.append((q * math.cos(a), q * math.sin(a), h)) for q, h in ((r, 0), (r * 1.06, z(a)), (r * 1.06 - .005, z(a)), (r - .005, 0))]
    for i in range(n):
        for j in range(4): k = (j + 1) % 4; o = (i + 1) % n; F.append((i * 4 + j, o * 4 + j, o * 4 + k, i * 4 + k)); U += [(i * .017, j * .05), (i * .017 + .017, j * .05), (i * .017 + .017, j * .05 + .05), (i * .017, j * .05 + .05)]
    soften(new('crown', V, F, m, U), 50); [tube([(r * 1.01 * math.cos(a), r * 1.01 * math.sin(a), h) for a in np.linspace(0, math.tau, 25)[:-1]], .0045, 5, m, closed=True) for h in (.004, .034)]; [gem_set((r * 1.03 * math.cos(a), r * 1.03 * math.sin(a), .02), (math.cos(a), math.sin(a), 0), .0085, pick('CrystalClear@main', 'CrystalClear@accent')) for a in np.linspace(0, math.tau, 9)[:-1]]; [blob((.014,) * 3, (r * 1.05 * math.cos(a), r * 1.05 * math.sin(a), .1), mat='Bone', sub=1) for a in np.linspace(0, math.tau, 6)[:-1]] if kind_ == 0 else None
    [place(o, at, turn) for o in added(b)]
def gem_set(at, out, r, m='CrystalClear@main', frame='Gold'):
    b = since(); lathe([(r * 1.25, -r * .3), (r * 1.25, r * .25), (r * .95, r * .3)], 10, mat=frame); lathe([(r, 0), (r, r * .35), (r * .6, r * .8), (0, r * .8)], 8, mat=m, angle=5); q = Vector((0, 0, 1)).rotation_difference(Vector(out)).to_matrix().to_4x4()
    for o in added(b): o.data.transform(Matrix.Translation(at) @ q)
def cup(at, turn=(0, 0, 0), s=1., m='Gold'): b = since(); pot(smooth_profile([(.05, 0), (.052, .008), (.016, .025), (.014, .05), (.026, .06), (.014, .072), (.02, .09), (.052, .12), (.055, .17)], 2), .005, mat=m, sides=18); [place(o, at, turn, s) for o in added(b)]
def cut_gem(kind_, r, m='CrystalClear@main'):
    if kind_ == 0: return lathe([(0, 0), (r, r * .85), (r, r * .95), (r * .62, r * 1.3), (0, r * 1.3)], 8, mat=m, angle=5) # brilliant
    if kind_ == 1: o = lathe([(0, 0), (r * .6, r * .25), (r, r * .75), (r, r * .85), (r * .7, r * 1.15), (0, r * 1.15)], 4, mat=m, angle=5); place(o, turn=(0, 0, 45)); modify(o, 'BEVEL', width=r * .22, segments=1, limit_method='ANGLE', angle_limit=.9) ; place(o, scale=(1.35, 1, 1)); return soften(o, 5) # step cut
    if kind_ == 2: o = lathe([(0, 0), (r, r * .7), (r, r * .8), (r * .55, r * 1.2), (0, r * 1.2)], 9, mat=m, angle=5); c = co(o); c[:, 0] *= 1 - .38 * smooth(c[:, 1], 0, r); c[:, 1] = np.where(c[:, 1] > 0, c[:, 1] * 1.55, c[:, 1]); put(o, c); return soften(o, 5) # a drop
    if kind_ == 3: return lathe([(0, 0), (r * .55, r * .45), (r * .62, r * 2.0), (0, r * 2.7)], 6, mat=m, angle=5, wobble=.08) # a rough point
    if kind_ == 4: return lathe([(0, 0), (r * .5, 0), (r * .9, r * .35), (r, r * .8), (r * .8, r * 1.3), (r * .4, r * 1.55), (0, r * 1.6)], 6, mat=m, angle=5) # a rose
    o = lathe([(0, 0), (r, r * .75), (r, r * .85), (r * .6, r * 1.2), (0, r * 1.2)], 10, mat=m, angle=5); c = co(o); a = np.arctan2(c[:, 0], c[:, 1]); q = np.hypot(c[:, 0], c[:, 1]); k = 1.05 - .33 * np.exp(-(a / .35) ** 2) + .25 * np.exp(-((np.abs(a) - math.pi) / .4) ** 2); c[:, 0] *= k; c[:, 1] *= k; put(o, c); return soften(o, 5) # a heart
@kind('Furniture/Gem', 6)
def gem(v): o = cut_gem(v - 1, .045); place(o, (0, 0, 0), (0, 0, 0) if v == 4 else (0, 0, 0))
@kind('Furniture/Treasure', 4)
def treasure(v):
    R = (.55, .42, .7, .5)[v - 1]; H = (.3, .3, .3, .22)[v - 1]; o = lathe([(R, 0), (R * .85, H * .16), (R * .6, H * .5), (R * .3, H * .85), (0, H)], 28, mat='Gold', wobble=.09); c = co(o); c[:, 2] += .035 * noise(c * 7, 6) * smooth(c[:, 2], .0, .05); put(o, c); hz = lambda x, y: float(np.interp(math.hypot(x, y) / R, [0, .3, .6, .85, 1], [H, H * .85, H * .5, H * .16, 0]))
    for i in range((110, 80, 120, 70)[v - 1]): q = R * 1.06 * math.sqrt(rnd(0, 1)); a = rnd(0, 6.3); x, y = q * math.cos(a), q * math.sin(a); s = 1 if q < R * .95 else .15; place(coin(.021, pick('Gold', 'Gold', 'Gold', 'Silver'), 7), (x, y, hz(x, y) + .012 * s), (rnd(-32, 32) * s, rnd(-32, 32) * s, 0))
    at = lambda x, y, d=0.: (x, y, hz(x, y) + d)
    for i in range(10): q = R * .8 * math.sqrt(rnd(.1, 1)); a = rnd(0, 6.3); o = cut_gem(pick(0, 1, 4), rnd(.016, .028), pick('CrystalClear@main', 'CrystalClear@accent', 'CrystalClear@trim')); place(o, at(q * math.cos(a), q * math.sin(a), .01), (rnd(-40, 40), rnd(-40, 40), rnd(0, 180)))
    pearls = lambda P: [blob((.018,) * 3, at(x, y, .016), mat='Bone', sub=1) for x, y in P]
    if v == 1: crown_(at(-.08, -.1, .04), (22, -12, 0), .095); cup(at(.22, -.2, .06), (38, 35, 0), 1.15); cup(at(-.3, .12, .0), (0, 0, 0), 1.2, 'Silver'); pearls([(.0 + .3 * math.sin(t * 1.1) * .8, -.3 + .022 * i - .1 * math.cos(t)) for i, t in enumerate(np.linspace(0, 2.6, 18))]); pot(smooth_profile([(.06, 0), (.1, .06), (.09, .14), (.05, .19), (.065, .24)], 2), .008, at(.12, .2, -.05), (-14, 10, 0), 'Gold', 20)
    elif v == 2: # it runs out of an urn
        o = pot(smooth_profile([(.1, 0), (.17, .1), (.18, .22), (.1, .34), (.09, .38), (.13, .42)], 2), .014, mat='Terracotta', sides=24); place(o, (.0, .22, .2), (62, 0, 0)); place(o, (0, .1, .02)); lathe([(.09, 0), (0, .03)], 12, (0, -.01, .33), (72, 0, 0), 'Gold'); crown_(at(.18, -.18, .04), (-15, 25, 0), .08, 'Silver', 1); cup(at(-.2, -.12, .05), (75, -30, 0), 1.0); cut = cut_gem(3, .05, 'CrystalClear@main'); place(cut, at(-.05, -.2, .0), (20, 10, 0))
    elif v == 3: # great: with a chest that is full, a crown on top, a mask
        crown_(at(.02, -.02, .02), (8, 5, 0), .11); b = since(); board((.42, .26, .2), (0, 0, .1), mat='WoodRed', bevel=.01); [strap([(x * .13, -.131, z) for z in (.01, .2)], .03, .005, 'Brass', .06, (1, 0, 0)) for x in (-1, 1)]; lathe([(.2, .19), (.1, .23), (0, .24)], 12, mat='Gold').data.transform(Matrix.Diagonal((1, .62, 1, 1))); [place(coin(.021), (rnd(-.17, .17), rnd(-.1, .1), .225), (rnd(-30, 30), rnd(-30, 30), 0)) for _ in range(14)]; lid = prism([(-.13, 0), (.13, 0), (.11, .05), (0, .075), (-.11, .05)], .42, mat='WoodRed', along='z', bevel=.006); side(lid, 0); place(lid, (0, .0, 0), (-68, 0, 0)); place(lid, (0, .16, .32)); [place(o, (-.36, .12, .04), (-6, 8, 18)) for o in added(b)]; cup(at(.32, -.25, .05), (60, 40, 0), 1.2); cup(at(.4, .12, .0), (6, -8, 0), 1.2); cup(at(.3, .28, .02), (-50, 20, 0), 1.1, 'Silver'); pearls([(-.35 + .025 * i, -.38 + .06 * math.sin(i * .6)) for i in range(20)])
        o = lathe([(0, 0), (.13, .01), (.17, .025), (.175, .035), (.12, .022), (0, .012)], 26, mat='Silver'); place(o, at(-.02, -.42, .08), (62, 0, -10))
    else: # things more than coins: dishes, candlestick, a small idol of a bird
        o = lathe([(0, 0), (.13, .01), (.2, .03), (.205, .04), (.13, .024), (0, .014)], 28, mat='Gold'); place(o, at(.05, .16, .14), (72, 6, 0)); relief('sun', .2, (0, 0, 0), .008, wood='Silver'); [place(q, (.05, .1, .27), (-18, 6, 0)) for q in bpy.context.scene.objects if q.type == 'MESH' and q.name.startswith('shape') and q.data.materials and q.data.materials[0].name == 'Silver']; crown_(at(-.22, -.12, .03), (18, -20, 0), .085, kind_=1); lathe([(0, 0), (.055, 0), (.06, .01), (.02, .03), (.014, .1), (.024, .12), (.014, .14), (.016, .2), (.035, .21), (.035, .22), (0, .22)], 14, at(.25, -.1, .03), (70, 0, 50), 'Silver'); q = join(relief('bird', .2, (0, 0, 0), .03, wood='Gold')); place(q, at(-.1, -.28, .12), (-12, 0, 0)); cup(at(.1, -.25, .0), (4, 0, 0), .95); pearls([(.3 + .1 * math.sin(i * .5), .02 + .02 * i) for i in range(12)])
@kind('Furniture/Key', 4)
def key(v): # lies on the ground, its bow to -x
    m = ('Iron', 'Brass', 'Gold', 'IronRust')[v - 1]; L = (.16, .13, .18, .22)[v - 1]; r = .0065 if v != 4 else .009; z = r * 1.6; tube([(-L / 2 + .03, 0, z), (L / 2, 0, z)], r, 8, m); [place(lathe([(r, 0), (r * 1.7, .002), (r * 1.7, .006), (r, .008)], 9, mat=m), (x, 0, z), (0, 90, 0)) for x in (-L / 2 + .035, -L / 2 + .047)]; b = since()
    if v in (1, 4): tube([(.026 * math.cos(a) * (1.1 if v == 1 else 1.3), .026 * math.sin(a) * (1 if v == 1 else 1.3), 0) for a in np.linspace(0, math.tau, 17)[:-1]], r * .85, 7, m, closed=True)
    elif v == 2: [tube([(.013 * math.cos(q) + .017 * math.cos(a), .013 * math.sin(q) + .017 * math.sin(a), 0) for a in np.linspace(0, math.tau, 13)[:-1]], .0038, 6, m, closed=True) for q in (1.05, 3.14, 5.24)]
    else: flat(prism(fit(picture('crown')[0][1], (0, 0), .07, 90), .009, mat=m, bevel=.002), 0); blob((.018, .018, .012), (.004, 0, .004), mat='CrystalClear@main', sub=1)
    [place(o, (-L / 2 + .003, 0, z)) for o in added(b)]; e = L / 2; T = {1: [(0, 0), (0, .03), (-.009, .03), (-.009, .018), (-.015, .018), (-.015, .03), (-.026, .03), (-.026, 0)], 2: [(0, 0), (0, .026), (-.012, .026), (-.012, .012), (-.02, .012), (-.02, .02), (-.028, .02), (-.028, 0)], 3: [(0, 0), (0, .034), (-.008, .034), (-.008, .024), (-.016, .024), (-.016, .034), (-.024, .034), (-.024, .01), (-.03, .01), (-.03, .024), (-.036, .024), (-.036, 0)], 4: [(0, 0), (0, .045), (-.016, .045), (-.016, .03), (-.026, .03), (-.026, .045), (-.042, .045), (-.042, 0)]}[v]; flat(prism([(x + e - .004, -y) for x, y in T], .006 if v != 4 else .009, mat=m, bevel=.001), z); blob((r * 2.4,) * 3, (e, 0, z), mat=m, sub=1)
@kind('Furniture/Ring', 3)
def finger_ring(v): # 1.6 times life, stands up a little so that it is seen
    R = .017; b = since(); m = ('Gold', 'Silver', 'Gold')[v - 1]
    if v == 1: tube([(R * math.cos(a), 0, R * math.sin(a)) for a in np.linspace(0, math.tau, 25)[:-1]], [.0026 + .0016 * max(0, math.sin(a)) ** 3 for a in np.linspace(0, math.tau, 25)[:-1]], 7, m, closed=True); gem_set((0, 0, R + .004), (0, 0, 1), .0085)
    elif v == 2: # two bands wound about each other, with small stones
        [tube([((R + .0022 * math.cos(a * 6 + k)) * math.cos(a), .0026 * math.sin(a * 6 + k), (R + .0022 * math.cos(a * 6 + k)) * math.sin(a)) for a in np.linspace(0, math.tau, 49)[:-1]], .0019, 5, m, closed=True) for k in (0, math.pi)]; [gem_set((R * 1.2 * math.cos(a), 0, R * 1.2 * math.sin(a)), (math.cos(a), 0, math.sin(a)), s, 'CrystalClear@main' if s > .004 else 'CrystalClear@accent', m) for a, s in ((1.57, .006), (1.05, .0036), (2.09, .0036))]
    else: tube([(R * math.cos(a), 0, R * math.sin(a)) for a in np.linspace(0, math.tau, 25)[:-1]], [.0028 + .003 * max(0, math.sin(a)) ** 2 for a in np.linspace(0, math.tau, 25)[:-1]], 7, m, closed=True); lathe([(0, 0), (.011, 0), (.0125, .002), (.0125, .004), (.0095, .0045), (0, .0035)], 16, (0, 0, R + .003), mat=m); o = relief('moon', .015, (0, 0, 0), .0014, wood='Silver'); [place(q, (0, 0, R + .0068), (-90, 0, 0)) for q in o]
    [place(o, (0, 0, R + .003), (-58, 0, 20)) for o in added(b)]; c = min(co(o)[:, 2].min() for o in added(b)); [place(o, (0, 0, -c)) for o in added(b)]
@kind('Furniture/Amulet', 3)
def amulet(v): # lies with its chain around it
    m = ('Gold', 'Silver', 'Bronze')[v - 1]; loop_ = curve([(0, .035, .003), (.06, .07, .003), (.075, .15, .003), (.02, .19, .003), (-.05, .17, .003), (-.07, .09, .003), (0, .035, .003)], 4)
    if v != 3: chain(loop_, .012, .0014, m)
    else: tube(loop_, .0022, 5, 'Leather'); [blob((.012,) * 3, tuple(loop_[i]), mat='Bone' if i % 2 else 'WoodRed', sub=1) for i in range(1, 24, 2)]
    if v == 1: lathe([(0, 0), (.03, 0), (.033, .004), (.028, .007), (.02, .006), (0, .006)], 24, mat=m); gem_set((0, 0, .008), (0, 0, 1), .014); [blob((.006,) * 3, (.026 * math.cos(a), .026 * math.sin(a), .007), mat=m, sub=1) for a in np.linspace(0, math.tau, 13)[:-1]]
    elif v == 2: q = relief('moon', .075, (0, 0, 0), .008, {'accent': 'CrystalClear@main'}, m); [place(o, (0, 0, 0), (-90, 0, 0)) for o in q]; place(cut_gem(2, .009, 'CrystalClear@main'), (.012, -.012, .0))
    else: lathe([(0, 0), (.034, 0), (.036, .003), (.034, .006), (0, .006)], 9, mat=m, angle=30); q = relief('tree', .052, (0, 0, 0), .004, {'main': 'BronzeGreen', 'accent': 'BronzeGreen'}, m); [place(o, (0, 0, .0055), (-90, 0, 0)) for o in q]
    tube([(.006 * math.cos(a), .036, .006 + .006 * math.sin(a)) for a in np.linspace(0, math.tau, 9)[:-1]], .0018, 5, m if v != 3 else 'Bronze', closed=True)
run()
