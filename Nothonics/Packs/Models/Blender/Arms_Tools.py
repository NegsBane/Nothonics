"""What people work with, held as weapons are: bl.sh Arms_Tools.py [Pickaxe …]. The stage gives them to whoever fells a tree, breaks stone, builds, reaps or fishes."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ArmsKit import *
def swept(outer, inner, thick, mat, back=.6):
    """A crescent: sharp along the outer line, as thick as said toward the inner one. Both lines have as many points, (y, z)."""
    V = []; n = len(outer); t = thick / 2
    for (a, b), (c, d) in zip(outer, inner): m = (a + (c - a) * back, b + (d - b) * back); V += [(0, a, b), (t, *m), (t * .7, c, d), (-t * .7, c, d), (-t, *m)]
    F = [(i * 5 + j, i * 5 + (j + 1) % 5, i * 5 + 5 + (j + 1) % 5, i * 5 + 5 + j) for i in range(n - 1) for j in range(5)] + [(4, 3, 2, 1, 0), tuple(range(n * 5 - 5, n * 5))]
    return clean(new('blade', V, F, mat), 'z', 20)
@arm
def Pickaxe():
    h = .70; a = np.linspace(-1, 1, 15); mid = h + .01 - .115 * a * a; w = .026 * (1 - np.abs(a) ** 2.2) + .004
    V = []; T = .017 * (1 - .72 * np.abs(a) ** 1.5)
    for q, m, u, k in zip(a, mid, w, T): V += [(k, m + u, q * .30), (k, m - u, q * .30), (-k, m - u, q * .30), (-k, m + u, q * .30)]
    F = [(i * 4 + j, i * 4 + (j + 1) % 4, i * 4 + 4 + (j + 1) % 4, i * 4 + 4 + j) for i in range(14) for j in range(4)] + [(3, 2, 1, 0), (56, 57, 58, 59)]; head = clean(new('head', V, F, 'Iron'), 'z', 25)
    return [shaft(-.24, h + .05, .0175, 'WoodPale', .92), head, rod([(.0, h - .05), (.026, h - .046), (.029, h), (.026, h + .044), (0, h + .048)], 10, 'Iron', .85), grip(-.05, .05, .0185, 'LeatherDark', 7)]
@arm
def WoodAxe():
    h = .68; b = [(h + .05, .035), (h + .045, -.03), (h + .075, -.115), (h + .07, -.16), (h, -.172), (h - .085, -.158), (h - .055, -.10), (h - .04, -.03), (h - .035, .035)]
    return [shaft(-.22, h + .055, .0165, 'WoodPale', .95), plate(b, .032, 'Iron', edge=.012), plate([(h + .068, -.142), (h + .07, -.16), (h, -.173), (h - .085, -.159), (h - .078, -.142), (h, -.153)], .008, 'Steel', edge=.003), rod([(.0, -.235), (.021, -.228), (.019, -.20), (.0165, -.19)], 10, 'WoodPale')]
@arm
def SmithHammer():
    h = .36; return [shaft(-.12, h + .03, .0155, 'WoodPale', .92), board((.042, .046, .115), (0, h, -.004), mat='Iron', along='y', bevel=.006, wear=.0008), board((.034, .036, .03), (0, h, -.072), mat='Steel', along='y', bevel=.004, wear=.0005), plate([(h + .018, .05), (h + .006, .105), (h - .006, .105), (h - .018, .05)], .036, 'Iron')]
@arm
def Sickle():
    a = np.radians(np.linspace(100, -125, 17)); R = .145; mid = np.array([.235, -.02]); o = [(mid[0] + R * math.cos(q) * 1.05, mid[1] + R * math.sin(q)) for q in a]; w = .030 * np.sin(np.linspace(.30, 1, 17) * math.pi) ** .6 + .0015; i = [(mid[0] + (R - k) * math.cos(q) * 1.05, mid[1] + (R - k) * math.sin(q)) for q, k in zip(a, w)]
    s = ((o[0][0] + i[0][0]) / 2, (o[0][1] + i[0][1]) / 2); return [swept(o, i, .005, 'Steel'), tube(curve([(0, .062, 0), (0, .10, .035), (0, .15, .085), (0, s[0] + .004, s[1] + .006)], 4), [.008] * 4 + [.0065] * 8 + [.005], 7, 'Iron'), rod([(0, -.075), (.0165, -.07), (.0185, -.045), (.0145, 0), (.017, .045), (.0125, .066)], 12, 'WoodPale'), rod([(.0165, .052), (.0175, .056), (.0165, .066)], 12, 'Iron')]
@arm
def FishingRod():
    p = curve([(0, -.30, 0), (0, .2, 0), (0, .9, .02), (0, 1.35, .0), (0, 1.55, -.05)], 5); n = len(p); line = curve([(0, 1.55, -.05), (0, 1.50, -.45), (.01, 1.42, -.80)], 6)
    return [tube(p, [.0135 - .0095 * i / (n - 1) for i in range(n)], 8, 'WoodPale'), grip(-.26, .08, .0155, 'Rope', 20), tube(line, .0011, 4, 'Linen'), *[rod([(.0095, y), (.0105, y + .004), (.0095, y + .012)], 8, 'Brass') for y in (.16, .55, .95)], tube([(.01, 1.42, -.80), (.01, 1.42, -.83), (.01, 1.432, -.842), (.01, 1.443, -.832)], .0018, 5, 'Steel'), lathe([(0, -.022), (.013, -.008), (.014, .004), (0, .02)], 10, (.006, 1.455, -.66), mat='WoodRed')]
run()
