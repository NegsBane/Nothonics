"""The whale, after its sheet: bl.sh Creatures_whale.py [Whale_1 …] | compare out.png
Its shape was sculpted in 3D Builds (Shapes/whale.cjs) and is kept in Shapes/whale.npz; CreatureShape.py puts it on the bones and lays the sheet's own
colors on it (Assets/Materials/Creatures_Whale, made by version 1). Its mouth opens, with whalebone behind the upper lip.
1: as on the sheet. 2: an old one, heavy, with a tall fin. 3: a young one, slender, with long flippers. Numbers in millimeters are places of the sculpture."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from CreatureShape import *
PIC, SCALE, MOVE = 'Creatures_Whale', 1.75, (0, 0, .224)
m = lambda x, y, z: (-x * SCALE / 1000, -y * SCALE / 1000, z * SCALE / 1000 + MOVE[2])
JOINTS = {1: m(0, -160, 158), 2: m(0, -270, 158), 3: m(0, -258, 136), 4: m(0, 80, 165), 5: m(0, 215, 162), 6: m(0, 325, 142), 7: m(0, 405, 122), 8: m(97, -163, 128), 9: m(155, -126, 76), 10: m(-97, -163, 128), 11: m(-155, -126, 76)}
LIP = np.array([(-261, 135), (-272, 139), (-284, 150), (-296, 163), (-312, 171), (-334, 174), (-385, 171), (-440, 167), (-520, 163)]) # the line of the mouth, from its corner; as in Shapes/whale.cjs
lip_y, lip_z = -LIP[:, 0] * SCALE / 1000, LIP[:, 1] * SCALE / 1000 + MOVE[2]; lip = lambda y: np.interp(y, lip_y, lip_z); CORNER = lip_y[0]
HINGE = np.array(JOINTS[3]); OPEN = np.array(rot((1, 0, 0), -24)) # how far the mouth is open while triangles are taken away: else the lips grow together
def jaw(P):
    """How much of each place the lower jaw moves: what lies under the lip, and behind its corner less and less."""
    y, z = P[:, 1], P[:, 2]; low = np.where(y > CORNER, 1. * (z < lip(y)), smooth(lip_z[0] + .01 - (CORNER - y) * .30 - z, -.02, .07)); return low * smooth(y, CORNER - .20, CORNER + .004)
def cut_rim(P, F, W, low, f):
    """The inner sides of the mouth in smaller faces, and which of the lower one's lie where f > 0."""
    bm = bmesh.new(); l = bm.verts.layers.float.new('low'); r = bm.verts.layers.float.new('f'); vs = [bm.verts.new(p) for p in P]
    for a, x in zip(vs, low): a[l] = float(x)
    for t in F: bm.faces.new([vs[k] for k in t])
    for no, at in [((1, 0, 0), x) for x in (-.12, -.08, -.04, 0, .04, .08, .12)] + [((0, 1, 0), y) for y in np.arange(P[:, 1].min() + .05, P[:, 1].max(), .05)]: bmesh.ops.bisect_plane(bm, geom=[*bm.verts, *bm.edges, *bm.faces], plane_co=Vector(no) * at, plane_no=no, dist=1e-6)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    for a in bm.verts: a[r] = float(f(np.array([a.co]))[0])
    for e in list(bm.edges):
        a, b = e.verts
        if a[r] * b[r] < 0 and min(abs(a[r]), abs(b[r])) > .0008: _, x = bmesh.utils.edge_split(e, a, a[r] / (a[r] - b[r])); x[r] = 0.
    for q in list(bm.faces):
        z = [x for x in q.verts if abs(x[r]) <= .0008]
        if len(q.verts) > 3 and len(z) == 2 and bm.edges.get(z) is None:
            try: bmesh.utils.face_split(q, *z)
            except ValueError: pass
    bmesh.ops.triangulate(bm, faces=bm.faces); bm.verts.ensure_lookup_table(); bm.verts.index_update(); V = np.array([x.co for x in bm.verts]); G = np.array([[x.index for x in q.verts] for q in bm.faces]); fr = np.array([x[r] for x in bm.verts]); lw = np.array([x[l] for x in bm.verts]); bm.free()
    d = np.array([np.argsort(((P - v) ** 2).sum(1) + 9. * (np.abs(low - s) > .3))[:1] for v, s in zip(V, lw)]); w = W[d].mean(1); return V, G, w / w.sum(1, keepdims=True), (fr[G].mean(1) > 0) & (lw[G].mean(1) > .5)
def whale(n, warp=None, tone=1., bake=False):
    B = Body('whale', .01, 160 + n, own=JOINTS); S = Shape(B, 'whale', SCALE, MOVE); S.power = 4.
    V, _ = BS.part('whale', 'skin'); fine = S.at(V); share = jaw(fine); shut = lambda P, j: P * (1 - j)[:, None] + ((P - HINGE) @ OPEN.T + HINGE) * j[:, None]; opened = shut(fine, share); tree = KDTree(len(opened)); [tree.insert(q, i) for i, q in enumerate(opened)]; tree.balance()
    eye = lambda c: ((np.array(m(c * 95, -276, 156))), .06, .9); q = S.part('skin', 7900, tint=None, skin=0, warp=lambda P: shut(P, share), keep=[eye(1), eye(-1), (m(0, -300, 220), .09, .6), *[(m(s * x, y, z), r, .55) for s in (1, -1) for x, y, z, r in ((130, 470, 105, .13), (80, 440, 110, .10), (225, -65, 12, .10), (190, -100, 48, .10))]])
    j = np.array([np.mean([share[i] for _, i, _ in tree.find_n(Vector(v), 2)]) for v in q['V']]); M = np.eye(3)[None] * (1 - j)[:, None, None] + OPEN[None] * j[:, None, None]; q['V'] = np.linalg.solve(M, (q['V'] - (HINGE - OPEN @ HINGE) * j[:, None])[..., None])[..., 0]; q['N'] = unit_(np.linalg.solve(M, q['N'][..., None])[..., 0])
    v = q['V']; edge = (v[:, 1] > CORNER - .004) & (np.abs(v[:, 2] - lip(v[:, 1])) < .0045) & (np.abs(j - .5) > .3); v[edge, 2] = lip(v[edge, 1]) + np.where(j[edge] > .5, -.0004, .0004) # the lips lie on each other
    q['tree'] = BVHTree.FromPolygons([Vector(x) for x in v], [tuple(t) for t in q['F']]) # as it is with the mouth shut: what hides what on the sheet
    # who moves what
    W = B.weights(v, {'chain': [2, 1, 0, 4, 5, 6, 7], 'soft': 1.}); x = np.abs(v[:, 0]) * 1000 / SCALE; sy, sz = -v[:, 1] * 1000 / SCALE, (v[:, 2] - MOVE[2]) * 1000 / SCALE
    f = smooth(x, 97, 122) * (sy < 0) * (sy > -215) * (sz < 145); o = smooth(x, 138, 176); W *= (1 - f)[:, None]
    for side, a in ((v[:, 0] < 0, 8), (v[:, 0] >= 0, 10)): W[:, a] += f * (1 - o) * side; W[:, a + 1] += f * o * side
    W[:, 3] += j * (1 - f); W[:, [0, 1, 2]] *= (1 - j)[:, None]; q['W'] = W / W.sum(1, keepdims=True)
    # the two inner sides of the mouth
    A = v[q['F']]; nn = unit_(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); inner = (np.abs(A[..., 2] - lip(A[..., 1])).max(1) < .004) & (A[..., 1].min(1) > CORNER - .006); i, F = np.unique(q['F'][inner], return_inverse=True); F = F.reshape(-1, 3); P = v[i]; q['F'] = q['F'][~inner]
    # the lower lip stands out beyond the upper jaw: seen from above that rim is skin, and red only what lies behind the upper lip
    at_ = np.linspace(CORNER, lip_y[-1], 60); above = fine[(share < .5) & (fine[:, 2] - lip(fine[:, 1]) > .001) & (fine[:, 2] - lip(fine[:, 1]) < .018)]; upper = np.array([np.abs(above[np.abs(above[:, 1] - y) < .015, 0]).max(initial=0) for y in at_]); jj = W[i, 3] / W[i].sum(1)
    P, F, w_, rim = cut_rim(P, F, W[i], jj, lambda p: np.abs(p[:, 0]) - np.interp(p[:, 1], at_, upper) + .020); k0 = len(q['V']); f0 = len(q['F']); u = np.unique(F[rim]); to = np.full(len(P), -1); to[u] = np.arange(len(u)) + k0; q['V'] = np.concatenate([q['V'], P[u]]); q['F'] = np.concatenate([q['F'], to[F[rim]]]); q['N'] = np.concatenate([q['N'], unit_(np.stack([np.sign(P[u, 0]) * .5, 0 * u, 0 * u + 1.], 1))]); q['W'] = np.concatenate([q['W'], w_[u]]); F = F[~rim]; nn = unit_(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])); inner = np.ones(len(F), bool)
    up = np.zeros((len(P), 3)); np.add.at(up, F.ravel(), np.repeat(nn[inner], 3, 0)); dark = .5 + .5 * smooth(P[:, 1], CORNER, CORNER + .12)
    flip = lambda c, n_: (np.abs(c[:, 0]) * 1000 / SCALE > 103) & (c[:, 1] > .02) & (c[:, 1] < .40); jf = np.concatenate([j, w_[u][:, 3]])[q['F']].mean(1); S.split('skin', 'rim', lambda c, n_: (np.arange(len(c)) >= f0) | ((c[:, 1] > CORNER - .01) & (((jf > .5) & (n_[:, 2] > .4)) | ((jf < .5) & (n_[:, 2] < -.4) & (np.abs(c[:, 0]) < .19)))));
    S.split('skin', 'flippers', flip); S.part('eyes', 220, tint=None, skin=2, rough=.12)
    S.add('mouth', P, F, unit_(up), P[F][..., :2] * 2.2, w_, 'Creatures_Flesh', (dark[:, None] * (.75, .55, .55)))
    # whalebone: a curtain that hangs behind the upper lip, inside the lower one while the mouth is shut
    k = np.linspace(CORNER + .035, lip_y[-1] - .115, 26); wide = np.interp(k, at_, upper); wide = np.convolve(np.pad(wide, 2, 'edge'), np.ones(5) / 5, 'valid') - .022; long = .040 * np.sin(np.linspace(.35, 2.7, 26)) + .004
    for s in (1, -1):
        G = np.stack([np.stack([s * wide, k, lip(k) + .003], 1), np.stack([s * (wide - .006), k, lip(k) - long * (1 - .18 * (np.arange(26) % 2))], 1)], 1).reshape(-1, 3); f = np.array([t for a in range(25) for t in ((2 * a, 2 * a + 1, 2 * a + 3), (2 * a, 2 * a + 3, 2 * a + 2))]); uv = np.stack([G[:, 1], G[:, 2] * 1.3 + G[:, 1] * .2], 1); w = np.zeros((len(G), B.n)); w[:, 2] = 1; out = np.tile((s, 0., 0.), (len(G), 1)); c = np.tile(((.62, .60, .55), (.42, .40, .36)), (26, 1)); good = np.cross(G[f[0][1]] - G[f[0][0]], G[f[0][2]] - G[f[0][0]])[0] * s > 0; f = f if good else f[:, ::-1]
        S.add(f'baleen{s}', np.concatenate([G, G - (s * .002, 0, 0)]), np.concatenate([f, f[:, ::-1] + len(G)]), np.concatenate([out, -out]), np.concatenate([uv[f], uv[f[:, ::-1]]]) * 3, np.concatenate([w, w]), 'Horn', np.concatenate([c, c * .7]))
    S.allow = lambda part, view, P: np.full(len(P), 0. if view in ('front', 'back') else 1.) # these two are drawn from close by: their mouth and flippers lie elsewhere
    S.dense = {'eyes': 3.}
    even = S.even; S.even = lambda: (even(), S.gain.update({k: (g[0] ** .4, g[1]) for k, g in S.gain.items()})) # the sheet's light is part of its look: only a part of it goes
    S.bake(PIC, size=(1024, 1024), crisp=.25) if bake else S.reuse(PIC)
    if warp: S.bend(warp)
    for x_ in ('skin', 'rim', 'flippers', 'eyes'): S.P[x_]['color'] = lambda P, N: np.array(tone) * (1 + .6 * smooth(-N[:, 2], .1, .8))[:, None] # the back as dark as the sheet's, the belly as pale
    S.put(); B.finish('Creatures/Whale_%d' % n, ground=False, reach=.18, floor=.6)
bell = lambda x, at, wide: np.exp(-((x - at) / wide) ** 2)
def old(P):
    """Heavy: a deep belly and head, a tall fin, broad flippers."""
    P = P.copy(); y = P[:, 1]; mid = .5; k = 1 + .13 * bell(y, .20, .45); fin = bell(y, -.27, .11) * smooth(P[:, 2], .625, .69) * (np.abs(P[:, 0]) < .05); P[:, 2] += fin * .75 * (P[:, 2] - .63); P[:, 2] = mid + (P[:, 2] - mid) * k; body = 1 - smooth(np.abs(P[:, 0]), .18, .26) * (y > 0); P[:, 0] *= 1 + (k - 1) * body; P[:, 0] += np.sign(P[:, 0]) * .02 * (1 - body); return P
def young(P):
    """Slender: a narrow body, a small head, long flippers and flukes."""
    P = P.copy(); y = P[:, 1]; mid = .5; k = 1 - .12 * bell(y, .05, .5); far = np.maximum(np.abs(P[:, 0]) - .165, 0) * (y > 0) * (y < .42); fl = smooth(-y, .62, .74) ; side = np.sign(P[:, 0]); P[:, 2] = np.where(far > 0, P[:, 2] - far * .22, mid + (P[:, 2] - mid) * k); P[:, 0] = np.where(far > 0, side * (.165 * k + far * 1.28), P[:, 0] * k * (1 + .14 * fl)); P[:, 1] = y - far * .25; return P
MAKE = {1: dict(bake=True, tone=(.68, .69, .70)), 2: dict(warp=old, tone=(.55, .57, .60)), 3: dict(warp=young, tone=(.78, .79, .80))}
if __name__ == '__main__':
    if 'compare' in ARGS: compare('whale', ['Creatures/Whale_1'], ARGS[-1], SCALE, MOVE, views=('left', 'front', 'back', 'top', 'bottom'))
    else:
        for n in MAKE:
            if not ARGS or 'Whale_%d' % n in ARGS: whale(n, **MAKE[n])
