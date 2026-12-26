"""Small animals that only live in a place and never fight: birds, butterflies, fireflies, frogs and fish. They are seen from some
steps away and there are many, so each has very few triangles. Nothing is skinned: wings are nodes that the game turns.
    bash bl.sh Wildlife.py [Songbird Frog_2 …]
Nodes: body, and for what flies wingL (at -x) and wingR (at +x) with the origin at the shoulder, spread flat.
Slots: @main (back, wings), @light (of butterflies: the hind wings), @glow."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PlantKit import *
VERSIONS = dict(Songbird=3, Rook=3, Gull=3, Raptor=3, Butterfly=3, Firefly=3, Frog=3, Minnow=3)
Z = np.array([0, 0, 1.])
def sheet(B, m, pts, n=(0, 0, 1), color=1., light=None):
    """A flat piece with two sides, a fan around its first point; both sides take the light alike."""
    V = A3(pts); F = [(0, i, i + 1) for i in range(1, len(V) - 1)]; F = F if np.dot(np.cross(V[1] - V[0], V[2] - V[0]), n) > 0 else [f[::-1] for f in F]; U = V[:, [0, 1]] * 2 + V[:, 2:3]; c = color if not hasattr(color, '__len__') else A3(color)
    B.put(m, V, light or n, U, F, c); B.put(m, V - A3(n) * .0006, light or n, U, [f[::-1] for f in F], c)
def gem(B, m, at, r, color=1.):
    V = A3([(1, 0, 0), (0, 1, 0), (-1, 0, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]); B.put(m, A3(at) + V * r, V, V[:, :2] * .1 + .5, [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4), (1, 0, 5), (2, 1, 5), (3, 2, 5), (0, 3, 5)], color)
def out_(kind, n, nodes): save(f'Wildlife/{kind}_{n}', nodes)
def bird(kind, n, L, half, chord, leg, tail, feathers='Feathers@main', sweep=.0, square=.0, neck=1.):
    """L: from beak to tail root. half: one wing from the shoulder to its tip. chord: how broad it is. square: a broad end with fingers."""
    B = Build(); h = leg + .14 * L; P = [(0, .46 * L, h), (0, .22 * L, h), (0, -.04 * L, h + .01 * L), (0, -.26 * L * neck, h + .05 * L), (0, -.38 * L * neck, h + .07 * L), (0, -.46 * L * neck, h + .065 * L)]
    B.tube(P, A3([.03, .12, .15, .10, .095, .03]) * L, feathers, 6, color=A3([.7, .85, 1., .95, .85, .8])); B.tube([(0, -.45 * L * neck, h + .06 * L), (0, (-.45 * neck - .16) * L, h + .045 * L)], [.03 * L, .004 * L], 'Horn', 4, color=.7)
    sheet(B, feathers, [(0, .36 * L, h), (-tail * L * .5, .36 * L + tail * L * 1.5, h - .01 * L), (0, .36 * L + tail * L * 1.7, h - .01 * L), (tail * L * .5, .36 * L + tail * L * 1.5, h - .01 * L)], color=A3([.9, .6, .6, .6]))
    if leg:
        for s in (-1, 1): B.tube([(s * .06 * L, .02 * L, h - .1 * L), (s * .07 * L, .0, 0), (s * .07 * L, -.07 * L, 0)], .012 * L, 'Horn', 3, color=.5)
    nodes = {'body': B}
    for name, s in (('wingL', -1), ('wingR', 1)):
        W = Build(); x0, y0, z0 = s * .09 * L, -.10 * L, h + .08 * L; q = lambda x, y: (x0 + s * x * half, y0 + y * chord, z0)
        pts = [q(0, -.45), q(.42, -.55 - sweep * .2), q(1, -.2 + sweep) if not square else q(.98, -.5 + sweep), q(.97, .05 + sweep) if not square else q(1, .35 + sweep), q(.6, .5 + sweep * .5), q(0, .55)]
        sheet(W, feathers, pts, color=A3([.95, .9, .55, .55, .7, .9])); nodes[name] = (W, (x0, y0, z0))
    out_(kind, n, nodes)
def Songbird(n): bird('Songbird', n, [.19, .17, .21][n - 1], [.15, .14, .17][n - 1], [.10, .09, .10][n - 1], .035, [.22, .3, .2][n - 1])
def Rook(n): bird('Rook', n, [.46, .52, .42][n - 1], [.42, .48, .40][n - 1], [.24, .27, .22][n - 1], .09, [.2, .24, .18][n - 1], square=.3)
def Gull(n): bird('Gull', n, [.52, .58, .48][n - 1], [.62, .70, .56][n - 1], [.20, .22, .18][n - 1], .08, [.16, .15, .18][n - 1], sweep=.18)
def Raptor(n): bird('Raptor', n, [.78, .95, .70][n - 1], [.95, 1.25, .82][n - 1], [.46, .58, .40][n - 1], 0., [.2, .16, .24][n - 1], square=.6, neck=[.8, 1.1, .8][n - 1])
def Butterfly(n):
    """Wings up to 6 cm long, a little larger than life: round ones, ones with tails, small ones."""
    B = Build(); k = [1., 1.25, .7][n - 1]; B.tube([(0, .022 * k, .01), (0, 0, .011), (0, -.02 * k, .012)], [.0015, .004 * k, .003 * k], 'Chitin', 3, color=.5); nodes = {'body': B}
    for name, s in (('wingL', -1), ('wingR', 1)):
        W = Build(); o = (s * .003, 0, .012); q = lambda x, y: (o[0] + s * x * k, y * k, o[2])
        fore = [q(0, -.004), q(.022, -.05), q(.052, -.046), q(.058, -.02), q(.04, .0), q(0, .004)]; hind = [q(0, .0), q(.042, .002), q(.046, .028), q(.03, .044), q(.008, .03)]
        if n == 2: hind = [q(0, .0), q(.042, .002), q(.044, .03), q(.03, .04), q(.026, .066), q(.02, .04), q(.008, .03)]
        sheet(W, 'Cloth@main', fore, color=A3([.9, 1, .75, .7, .9, .9])); sheet(W, 'Cloth@light', hind, color=A3([.9, .95, .8, .8, .9, .9, .9][:len(hind)])); nodes[name] = (W, o)
    out_('Butterfly', n, nodes)
def Firefly(n):
    B = Build(); r = [.022, .028, .018][n - 1]; gem(B, 'Glow@glow', (0, 0, 0), r); out_('Firefly', n, {'body': B})
def Frog(n):
    """It sits: 13 to 20 cm, the third one a broad toad."""
    B = Build(); k = [1.6, 2.0, 1.5][n - 1]; w = [1., 1., 1.3][n - 1]; m = 'SkinRough@main'; S = lambda p: A3(p) * [k * w, k, k]
    B.tube([S((0, .052, .020)), S((0, .022, .028)), S((0, -.02, .034)), S((0, -.05, .040)), S((0, -.068, .037))], A3([.010, .034, .034, .024, .006]) * k * w, m, 6, color=A3([.75, .9, 1, 1, .9]))
    for s in (-1, 1):
        gem(B, m, S((s * .016, -.047, .056)), .0065 * k, .25); B.tube([S((s * .024, .03, .022)), S((s * .050, .004, .026)), S((s * .046, .044, .010)), S((s * .062, .020, .004))], A3([.011, .009, .006, .004]) * k, m, 4, color=.85)
        B.tube([S((s * .022, -.03, .026)), S((s * .034, -.036, .004)), S((s * .04, -.05, .003))], A3([.006, .005, .003]) * k, m, 3, color=.85)
    out_('Frog', n, {'body': B})
def Minnow(n):
    """A fish of a river or a shore, 25 to 40 cm. Its middle is the origin: it swims."""
    B = Build(); L = [.3, .4, .25][n - 1]; deep = [1., 1.25, .85][n - 1]; b = Build(); m = 'Scales@main'
    b.tube([(0, -.5 * L, 0), (0, -.38 * L, 0), (0, -.12 * L, .01 * L), (0, .14 * L, 0), (0, .36 * L, 0)], A3([.02, .09, .12, .085, .03]) * L * deep, m, 6, color=A3([.8, .9, 1, .95, .8])); B.join(b, scale=(.5 / deep, 1, 1))
    sheet(B, m, [(0, .33 * L, 0), (0, .54 * L, .12 * L), (0, .46 * L, 0), (0, .54 * L, -.12 * L)], (1, 0, 0), .6, (0, 0, 1)); sheet(B, m, [(0, -.12 * L, .11 * L * deep), (0, .04 * L, .19 * L * deep), (0, .15 * L, .09 * L * deep)], (1, 0, 0), .6, (0, 0, 1))
    out_('Minnow', n, {'body': B})

if __name__ == '__main__':
    for a in ARGS or list(VERSIONS):
        k, _, v = a.partition('_')
        for n in ([int(v)] if v else range(1, VERSIONS[k] + 1)): reset(seed=50 * n + sum(map(ord, k))); globals()[k](n)
