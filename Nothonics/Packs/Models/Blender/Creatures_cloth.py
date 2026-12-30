"""The spirit of cloth, from its sheet of views: bl.sh Creatures_cloth.py [bake] [ClothSpirit_2 …]"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
# How the views of the sheet lie on the model (see Creatures_ref.py): right, up, how long, the place in the middle. Its top and bottom views are drawn from an angle and are not used.
SHEET = {'front': ((-1, 0, 0), (0, 0, 1), 1.45, (0, 0, .825), 'h'), 'back': ((1, 0, 0), (0, 0, 1), 1.45, (0, 0, .825), 'h'), 'left': ((0, -1, 0), (0, 0, 1), 1.45, (0, 0, .825), 'h'), 'right': ((0, 1, 0), (0, 0, 1), 1.45, (0, 0, .825), 'h')}
from Creatures_flesh import *

def cloth(n):
    """1: the hooded robe of the sheet, with a cowl over the shoulders, wide sleeves, a belt of rope and a skirt in two layers. 2: a shroud: a deep hood that hangs over the face,
    no belt, sleeves that hide the hands, long tatters. 3: a bound one: strips wound around it, a small hood, the skirt torn into bands. Nobody is inside any of them."""
    B = Body('k_cloth', .009, 300 + n); J = B.J; q = np.random.RandomState(n); tails = [[1 + 4 * i + k for k in range(4)] for i in range(7)]; arms = [[29, 30, 31], [32, 33, 34]]; C = 'Cloth@coat'; hd = {'chain': [0, 35, 36], 'soft': 1.}
    big = {1: 1., 2: 1.14, 3: .86}[n]; wide = {1: 1., 2: 1.2, 3: .7}[n]; dark = []
    B.egg((0, .03, 1.37), (.14 * big, .165 * big, .175 * big), k=.04, skin=36).tube([(0, -.05, 1.44), (0, -.1, 1.5), (0, -.14 * big, 1.37 + .17 * big)], [.09, .05, .012], k=.04, skin=36)
    if n == 2: B.egg((0, .15, 1.45), (.125, .07, .085), k=.04, skin=36)  # the hood hangs over the face
    B.egg((0, .13, 1.345 if n != 2 else 1.3), (.1 * big, .13, .125 if n != 2 else .08), k=.015, skin=36, op='cut'); dark.append(B.prims[-1]['d'])
    B.tube([(0, .01, 1.24), (0, .01, .88)], [.14, .16], k=.05, skin=0, flat=((0, 1, 0), .8))
    if n != 2:  # the cowl: folds across the chest, a point down the back, a torn edge
        k_ = 1. if n == 1 else .8; B.egg((0, .02, 1.17), (.27 * k_, .19 * k_, .115), k=.05, skin=hd).tube([(-.2 * k_, .1, 1.22), (0, .17, 1.12), (.2 * k_, .1, 1.22)], .045, k=.03, skin=hd, steps=3).tube([(-.22 * k_, .08, 1.16), (0, .185, 1.06), (.22 * k_, .08, 1.16)], .04, k=.03, skin=hd, steps=3)
        B.tube([(0, -.1, 1.2), (0, -.17, 1.02), (0, -.19, .86)], [.13, .1, .015], k=.04, skin=0, flat=((1, 0, 0), 1.6))
        for a in np.arange(9) * .7 + .35: x, y = math.sin(a) * .25 * k_, .02 + math.cos(a) * .17 * k_; B.tube([(x, y, 1.12), (x * 1.06, y * 1.06, 1.04 - .04 * q.rand())], [.045, .008], k=.02, skin=0)
    for i, t in enumerate(tails):  # the skirt hangs from seven places around the waist and ends in points
        P = J[t]; sk = {'chain': [0] + t, 'soft': 1.}; waist = A(P[0][0] * .75, P[0][1] * .75, .93); end = P[2] + (P[3] - P[2]) * (q.uniform(.75, 1.2) if n == 3 else 1.3); r = {1: 1., 2: .95, 3: .6}[n]
        B.tube([waist, P[0], P[1], P[2], end], np.array([.105, .105, .1, .092, .014] if n == 3 else [.105, .105, .105, .11, .11]) * r, k=.07 if n != 3 else .028, skin=sk, steps=2)
        if n != 3: g = q.uniform(-.3, .4) + (.5 if n == 2 else 0); B.tube([waist * (1.03, 1.03, 1), P[0] * (1.06, 1.06, 1), P[1] + (P[1] - P[0]) * g], [.115, .125, .014], k=.05, skin=sk, steps=2)
        if n == 3: B.tube([waist, P[0] * (.7, .7, 1), P[1] * (.6, .6, 1)], [.1, .09, .03], k=.05, skin=sk)  # what the bands hang from
    if n != 3:  # the skirt is one bell, torn off unevenly below; what is seen from below is dark, as if it were hollow
        amp = .05 if n == 1 else .12
        def hem(p): ang = np.arctan2(p[..., 0], p[..., 1]); return p[..., 2] - (.15 + amp * np.abs(((ang * 4 / math.pi + .3) % 2) - 1) + .03 * np.sin(ang * 13 + n))
        B.add(hem, (-1, -1, -.5), (1, 1, .4), .004, 0, 'cut')
    for s, a in zip((-1, 1), arms):
        S, Eb, Wr = J[a]; d = unit(Wr - Eb); sk = {'chain': a, 'soft': 1.}; far = Wr + d * (.04 if n != 2 else .16)
        B.tube([S * (.6, 1, 1) + (0, 0, .02), S, Eb, far], [.08, .08, .085 * (.8 + .2 * wide), .1 * wide], k=.04, skin=sk, steps=2).tube([Eb + (0, 0, -.04), far - d * .02 + (0, 0, -.1 * wide), far - d * .03 + (0, 0, -.25 * wide)], [.06, .085 * wide, .012], k=.04, skin=sk, steps=2)
        B.egg(far + d * .05, .082 * wide, k=.012, skin=sk, op='cut'); dark.append(B.prims[-1]['d'])
    def shape(c, m):
        ang = np.arctan2(c[:, 0], c[:, 1]); z = c[:, 2]; low = smooth(1.0 - z, .1, .7); d = .017 * low * (1 - 2 * np.abs(np.sin(ang * 6.5 + 2.5 * noise(c * 3, 2))) ** .7) + .004 * fbm(c * 9, 3, 1) + .006 * smooth(z, 1.04, 1.1) * (1 - smooth(z, 1.24, 1.3)) * np.sin(z * 80 + 3 * noise(c * 5, 4))
        if n == 3: d = d + .008 * np.tanh(3 * np.sin(z * 55 + .6 * np.sin(ang * 2))) * smooth(z, .8, .9) * (1 - smooth(z, 1.25, 1.3))  # wound around with strips
        return c + m * d[:, None]
    def paint(c, m):
        inside = np.min([f(c) for f in dark], 0) < .012; under = (m[:, 2] < -.6) & (c[:, 2] < .5); stain = 1 - .14 * smooth(fbm(c * 3, 3, 6), .05, .5) - .12 * smooth(.45 - c[:, 2], 0, .35)
        return np.where(inside, .04, np.where(under, .16, stain))
    B.carve(4300, C, shape, paint, keep=1, scale=1., cavity=.5); tree = BVHTree.FromObject(B.last, bpy.context.evaluated_depsgraph_get())
    def on(a, z, off=.011):  # the place on the cloth at this height, seen from the middle at this angle
        w = Vector((math.sin(a), math.cos(a), 0)); hit = tree.ray_cast(Vector((0, .01, z)), w, 1.)[0]; return np.array(hit if hit else (0, .01, z)) + np.array(w) * off
    G = B.heap('Glow@eyes'); f = np.linspace(0, math.pi, 6); r = .019 if n != 2 else .013
    for s in (-1, 1): c = A(s * .043, .065 if n != 2 else .1, 1.378 if n != 2 else 1.325); G.loft([c + (0, r * .5 * math.cos(x) * -1, 0) for x in f], np.maximum(r * np.sin(f), .002), 8, 36)
    if n != 2:  # hands of wound cloth, with nothing in them
        Hn = B.heap('Cloth@light')
        for s, a in zip((-1, 1), arms):
            Wr = J[a[2]]; d = unit(Wr - J[a[1]]); side = unit(np.cross(d, (0, 0, 1))) * s; up = np.cross(side, d) * s; k = {1: 1., 3: 1.25}[n]
            Hn.loft([Wr - d * .05, Wr + d * .03, Wr + d * .09 * k, Wr + d * .12 * k], [.02, .028, .03, .018], 7, a[2], C=.9, wide=1.7, up=up)
            for j in range(4): o_ = Wr + d * .11 * k + side * (j - 1.5) * .017; Hn.loft(bend([o_, o_ + d * .045 * k + side * (j - 1.5) * .006, o_ + d * .085 * k - up * .02 + side * (j - 1.5) * .01], 2), [.0095, .008, .005], 5, a[2], C=.85)
            o_ = Wr + d * .05 - side * .03; Hn.loft(bend([o_, o_ + d * .04 - side * .03, o_ + d * .075 - side * .035 - up * .01], 2), [.011, .009, .006], 5, a[2], C=.85)
    Rp = B.heap('Rope')
    if n == 1:  # a belt of rope, three times around, its ends hanging in front
        for k in range(3): Rp.loft([on(a, .9 - .03 * k + .012 * math.sin(3 * a + k)) for a in np.linspace(0, math.tau, 33)], .015, 6, 0, caps=(False, False))
        Rp.loft([on(a, .8 - .1 * math.sin(a * 1.2 + 1.), .013) for a in np.linspace(-1.9, 1.9, 21)], .013, 6, {'chain': [0] + tails[3], 'soft': 1.})
        for x, ln in ((.05, .42), (.09, .33)): pts = np.array([on(x * 4, z_, .014) for z_ in np.linspace(.88, .9 - ln, 9)]); Rp.loft(pts, [.012] * 7 + [.02, .012], 6, {'chain': [0] + tails[3], 'soft': 1.}); f2 = np.linspace(0, math.pi, 5); Rp.loft([pts[4] + (0, 0, -.02 * math.cos(v)) for v in f2], np.maximum(.024 * np.sin(f2), .003), 7, {'chain': [0] + tails[3], 'soft': 1.})
    if n == 3:  # tied across the chest
        for s in (-1, 1): Rp.loft([on(a, 1.0 + s * .09 * math.sin(a)) for a in np.linspace(0, math.tau, 33)], .013, 6, 0, caps=(False, False))
    B.finish('Creatures/ClothSpirit_%d' % n, ground=False, reach=.18, floor=.45)

if __name__ == '__main__':
    for n in (1, 2, 3):
        if not ARGS or 'ClothSpirit_%d' % n in ARGS: cloth(n)
