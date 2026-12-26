"""What covers the ground of open country by the thousand, so each is made of very few triangles: patches of meadow, drifts of
wild flowers, young trees, and wood that fell. Paint the leaves first with Foliage.py.
    bash bl.sh Wild.py [Meadow Sapling_2 …]
Slots: @grass, @leaf, @needles, @bloom (the white flowers)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Fields import *
VERSIONS = dict(Meadow=4, WildFlowers=4, Sapling=4, YoungPine=3, DeadWood=4)
def Meadow(n):
    """A patch of grass 2.4 m wide: short turf, longer grass, grass in seed, tussocks."""
    B = Build(); c = C_('Grass'); m, R, size, lean, tall = [(30, 1.1, (.66, .30), .22, 0), (32, 1.15, (.70, .42), .3, 4), (26, 1.05, (.62, .34), .25, 9), (18, 1.0, (.78, .5), .5, 5)][n - 1]
    clump(B, GRASS, c[4:], m, R, size, lean, .25, 1, foot=.8, jitter=1.)
    for i in range(tall): d = flat(i * 2.4 + rnd(0, 1)); clump(B, GRASS, c[:4], 2, .1, (.34, rnd(.6, .95)), .3, .3, 2, at=d * R * rnd(.15, .8))
    out_('Meadow', n, B)
def WildFlowers(n):
    """A drift of one or two kinds of flowers in a little grass, 2 m wide."""
    B = Build(); B.twin = True; kinds = [[(0, .09, 0), (4, .11, 0)], [(13, .15, 0), (5, .11, 0)], [(9, .26, 1), (0, .08, 0)], [(1, .09, 0), (3, .085, 0)]][n - 1]
    for i in range(7): x, y = rnd(-.9, .9), rnd(-.8, .8); d = flat(rnd(0, 6.3)); B.card(GRASS, C_('Grass')[4 + i % 4], (x, y, 0), Z + d * .2, d, (.6, rnd(.24, .34)), .2, Z + d * .2, .8, rnd(.75, 1.02), 1)
    spots = [(rnd(-.6, .6), rnd(-.55, .55)) for _ in range(4)]
    for i in range([15, 13, 9, 16][n - 1]):
        x0, y0 = spots[i % 4]; x, y = x0 + rng.normal() * .26, y0 + rng.normal() * .24; c, s, side = kinds[0 if i % 3 else 1]; h = rnd(.24, .42) if not side else rnd(.20, .30); d = flat(rnd(0, 6.3)); up = unit(Z + d * rnd(0, .25)); p = A3([x, y, 0]); e = p + up * h
        B.card('Plants_Herb', C_('Herb')[(i + n) % 3], p, up, flat(rnd(0, 6.3)), (h * .5, h * 1.02), .0, Z + d * .2, .7, rnd(.8, 1.05)); head(B, e, d * rnd(.2, .7) + Z, c, s * rnd(.85, 1.15), 'bloom', side)
    out_('WildFlowers', n, B)
def Sapling(n):
    """A young tree, as tall as a person or a little more: oak, birch, hazel with many stems, beech."""
    B = Build(); bark, sheet, H, r, size, count = [('BarkOak', 'OakLeaf', 2.1, .030, .50, 20), ('BarkBirch', 'BirchLeaf', 3.1, .026, .44, 22), ('BarkOak', 'BushLeaf', 1.9, .020, .46, 24), ('BarkOak', 'BeechLeaf', 2.6, .032, .52, 22)][n - 1]; puffs = []
    for k in range(3 if n == 3 else 1):
        a = k * 2.2 + rnd(0, 1); lean = flat(a) * (rnd(.25, .5) if n == 3 else rnd(.05, .15)); h = H * (rnd(.75, 1.) if k else 1.); P = A3(curve([(0, 0, -.06), lean * .3 * h + Z * h * .35, lean * .7 * h + Z * h * .7 + rng.normal(size=3) * .05, lean * h + Z * h], 2)); B.tube(P, np.linspace(r, r * .25, len(P)), bark, 5, color=.85)
        for t in (.45, .62, .8, .97): q = P[int(t * (len(P) - 1))]; w = h * (.20 if n != 2 else .14) * (1.25 - t * .6); puffs.append((q[0] + rnd(-.1, .1), q[1] + rnd(-.1, .1), q[2], w * 1.3, w * 1.5))
        for j in range(3): t = rnd(.4, .85); q = P[int(t * (len(P) - 1))]; d = unit(flat(rnd(0, 6.3)) + Z * .6); B.tube([q, q + d * h * .16], [r * .4, r * .15], bark, 3, color=.8)
    cover(B, Crown(puffs), 'Plants_' + sheet + '@leaf', C_(sheet)[:3], count, size, low=.3); out_('Sapling', n, B)
def YoungPine(n):
    """A young spruce or pine, 1.5 to 2.8 m: whorls of boughs that get shorter to the top."""
    B = Build(); B.twin = True; sheet, H, wide, gap = [('SpruceNeedle', 2.3, .62, .30), ('PineNeedle', 2.8, .55, .46), ('SpruceNeedle', 1.5, .52, .24)][n - 1]; c = C_(sheet); m = 'Plants_' + sheet + '@needles'
    B.tube([(0, 0, -.06), (rnd(-.03, .03), rnd(-.03, .03), H * .5), (0, 0, H * .96)], [.04, .026, .008], 'BarkPine', 5, color=.8); z = .22; a = rnd(0, 6.3)
    while z < H * .93:
        t = z / H; L = wide * (1 - t) ** .8 + .14; k = 5 if t < .6 else 4
        for j in range(k): a += math.tau / k + rnd(-.2, .2); d = flat(a); e = lerp(-.12, .55, t) + rnd(-.1, .1); B.card(m, c[rng.randint(len(c))], A3([0, 0, z]) + d * .01, unit(d * math.cos(e) + Z * math.sin(e)), Z * math.cos(e) - d * math.sin(e) + flat(a + 1.57) * rnd(-.3, .3), (L * .8, L * 1.05), rnd(.05, .15), unit(d + Z * .7), .7, lerp(.72, 1.02, t) * rnd(.92, 1.05))
        z += gap * rnd(.8, 1.2) * (1 - .3 * t); a += .5
    for j in range(3): d = flat(j * 2.1 + a); B.card(m, c[j % len(c)], (0, 0, H * .86), unit(Z + d * .25), d, (.3, .4), .05, Z, .7, 1.)
    out_('YoungPine', n, B)
def DeadWood(n):
    """What storms and age bring down: a fallen trunk with moss, a broken birch, a heap of branches, an old hollow log."""
    B = Build()
    def lying(a, b, r0, r1, bark, sides=8, sag=.03, hollow=0., moss=.0):
        a, b = A3(a), A3(b); t = np.linspace(0, 1, 6); R = lerp(r0, r1, t); P = a + (b - a) * t[:, None] + np.stack([.05 * np.sin(t * 5 + r0 * 30), 0 * t, R * .82 - sag * np.sin(t * math.pi)], 1); V = trunk(B, P, R, bark, sides, .07)
        if hollow: end(B, V[0], P[0], P[0] - P[1], 'WoodOld', hollow)
        else: splinters(B, V[0], P[0], P[0] - P[1], r0 * 1.6)
        splinters(B, V[-1], P[-1], P[-1] - P[-2], r1 * 2.2)
        if moss: mossy(B, over(P, R, 1.0), 9, 3, 7 * n, moss, .025)
        return P, R
    if n == 1:
        P, R = lying((-1.7, .1, 0), (1.7, -.15, 0), .17, .11, 'BarkOak', 9, moss=.25)
        for q, a, L in ((2, .9, .6), (3, -.7, .45), (4, .3, .7)): d = unit([.3, math.sin(a), math.cos(a)]); twigs(B, P[q] + d * R[q] * .8, d, L, .04, 'BarkOak')
    if n == 2: lying((-1.5, -.1, 0), (.25, .1, 0), .10, .085, 'BarkBirch', 7); P, R = lying((.4, .25, 0), (1.7, .9, 0), .085, .05, 'BarkBirch', 7); twigs(B, P[3] + Z * R[3], unit([.2, -.5, .7]), .5, .025, 'BarkBirch')
    if n == 3:
        for i in range(6): a = i * 1.1 + rnd(0, .5); d = flat(a); c = A3([rnd(-.5, .5), rnd(-.4, .4), .03 + .045 * i]); L = rnd(.7, 1.2); r = rnd(.022, .042); P = A3(curve([c - d * L + Z * rnd(-.02, .05), c + rng.normal(size=3) * [.1, .1, .02], c + d * L + Z * rnd(-.02, .12)], 2)); B.tube(P, np.linspace(r, r * .45, len(P)), 'BarkDead', 5, color=rnd(.8, 1.)); twigs(B, P[2], unit(flat(a + rnd(.6, 1.2)) + Z * .3), L * .4, r * .5, 'BarkDead')
    if n == 4: P, R = lying((-1.0, 0, 0), (1.0, .12, 0), .24, .21, 'BarkDead', 10, .0, .68, .55)
    B.dim(.4, 20, .35); out_('DeadWood', n, B)

if __name__ == '__main__':
    for a in ARGS or list(VERSIONS):
        k, _, v = a.partition('_')
        for n in ([int(v)] if v else range(1, VERSIONS[k] + 1)): reset(seed=50 * n + sum(map(ord, k))); globals()[k](n)
