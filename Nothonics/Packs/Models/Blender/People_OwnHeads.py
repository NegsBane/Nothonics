"""People: heads for those with a configuration of their own. bl.sh People_OwnHeads.py HeadOwnElfF HeadOwnOrcM_2 … (beginnings of names), or `net` to make the
net anew: then all heads and their picture (OwnFaces.py) have to be made again. After them node index.cjs, which collects the landmarks.
Nodes: Head, Mouth (the inside, seen only in an open mouth), Eyes. Brows, lashes, teeth and tongue are made by the program (Source/People/Face*.cpp)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleOwn import *
from People_Heads import eyeball, head_weights
import struct

from PeopleLooks import HEADS
from PeopleDragon import DRAGONS
HEADS.update(DRAGONS)

def marks_for_program(q, V, M, F, grow=True):
    """What Source/People/Head.h knows about a face: meters from the joint of the head, in the axes of the engine, on the right side (+x)."""
    L = lm(q); N = nose_points(q); g = 1.06; R = L['lid']; G = lambda P: grown(np.atleast_2d(P) + HO) - HO if grow else np.atleast_2d(P); ax = lambda P: [[round(float(v), 5) for v in (p[0], p[2], -p[1])] for p in G(P)]; u = np.linspace(-1, 1, 9); up, lo = lid_lines(q, u); r = lambda a: [round(float(x) * g, 5) for x in np.atleast_1d(a)]
    x = np.linspace(0, 1, 7) * L['mw']; t, zm, hi, low = lip_lines(q, x); hi[-1] = low[-1] = zm[-1]; b = brow_line(q); one = lambda P: ax(P)[0]; side = lambda y, z: cast(F, flat(np.array([[.07, y, z]])))[0]; mid = lambda y, z: cast(F, flat(np.array([[0, y, z]])))[0]
    return dict(eye=one(L['E']), ball=r(L['ball'])[0], lid=r(R)[0], half=r(L['half'])[0], tilt=round(math.radians(q['tilt']), 4), out=round(math.radians(q['out']), 4), up=r(up), low=r(lo), brow=ax(on_front(F, b[::2, 0], b[::2, 2])), browHalf=r(b[::2, 3]),
        lips=ax(on_front(F, x, zm)), lipTop=ax(on_front(F, x, hi)), lipLow=ax(on_front(F, x, low)), noseRoot=one(on_front(F, [0.], [N['root'][2]])), noseBridge=one(on_front(F, [0.], [N['mid'][2]])), noseTip=one(on_front(F, [0.], [N['tip'][2]])), noseBase=one(on_front(F, [0.], [N['base'][2] - .0005])), wing=one(N['wing']), nostril=one(N['hole']),
        chin=one(on_front(F, [0.], [L['cz'] + .001])), chinLow=one(mid(.066, L['cz'] - .018)), jaw=one(side(.004, .036 + q['jawz'])), cheekbone=one(on_front(F, [.047 * q['wide']], [height(q, .0850)])), cheek=one(on_front(F, [.038 * q['wide']], [height(q, .055)])), temple=one(side(.040, .125)), ear=one(side(.0025 if q['F'] else -.002, L['E'][2] - .0095)), hairline=one(on_front(F, [0.], [.172])), crown=one(mid(-.012, .30)), back=one(mid(-.20, .125)), nape=one(mid(-.13, .020)), female=int(q['F']))
def add_extras(path, what):
    b = open(path, 'rb').read(); n = struct.unpack_from('<I', b, 12)[0]; j = json.loads(b[20:20 + n]); j.setdefault('extras', {}).update(what); t = json.dumps(j, separators=(',', ':')).encode(); t += b' ' * (-len(t) % 4); rest = b[20 + n:]; open(path, 'wb').write(b[:8] + struct.pack('<III', 20 + len(t) + len(rest), len(t), 0x4E4F534A) + t + rest)
def mark(o, A):
    """Numbers that go with the colors, as alpha."""
    l = o.data.color_attributes['Paint']; c = np.empty(len(o.data.vertices) * 4, np.float32); l.data.foreach_get('color', c); c[3::4] = A; l.data.foreach_set('color', c)
def near_lips(own, V, A):
    """The points that lie close to the lips, by the side on which they are."""
    A = A.copy(); T = own.T; e = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); e = np.concatenate([e, e[:, ::-1]]); far = {}
    for s, line in ((.75, own.up[:-1]), (.5, own.low[:-1])): # as one walks over the net: the lips are a gap in it
        d = np.full(len(A), 99.); d[line] = 0; d[own.up[-1]] = -1
        for _ in range(14): k = d[e[:, 0]] >= 0; np.minimum.at(d, e[k, 1], d[e[k, 0]] + np.linalg.norm(V[e[k, 0]] - V[e[k, 1]], axis=1))
        far[s] = np.where(d < 0, 99, d)
    for s, o in ((.75, .5), (.5, .75)): A[(far[s] < far[o]) & (far[s] < (.032 if len(own.up) > 20 else .008)) & (A == 1)] = s
    A[own.up[-1]] = 1; return A
def clay_normals(own, q, F, V, V2, N, back, side):
    """The light of a face is that of the clay, not that of its few triangles; but not where lids and lips turn inwards."""
    if 'light' in q: S = np.stack([side, np.ones(len(side)), np.ones(len(side))], 1); i = np.nonzero((back < own.half) & ~np.isin(back, np.concatenate([own.net.at['rim'], own.net.at['neck']])))[0]; M = N.copy(); M[i] = q['light'](q, F, V2[i] * S[i], N[i] * S[i]) * S[i]; return M
    at = own.net.at; ok = np.zeros(len(V), bool); ok[:own.half] = True; ok[at['rim']] = False; ok[at['neck']] = False; ok[at['hole']] = False; i = np.nonzero(ok)[0]; G = np.zeros_like(V); V = V.copy(); V[own.up] += [0, 0, .0007]; V[own.low] -= [0, 0, .0007]; near = np.zeros(own.half); cnt = np.zeros(own.half); T = own.T; ed = np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]); d = np.linalg.norm(V[ed[:, 0]] - V[ed[:, 1]], axis=1); np.add.at(near, ed[:, 0], d); np.add.at(cnt, ed[:, 0], 1); near = (near / np.maximum(cnt, 1))[i]; a, b = F.grad(V[i] + HO, .0011), F.grad(V[i] + HO, .0036); w = np.maximum(smooth(near, .0020, .0050), .6 * np.exp(-((V[i] - nose_points(q)['wing']) ** 2).sum(1) / .009 ** 2))[:, None]; G[i] = a * (1 - w) + b * w; low = smooth(V[i, 2] + .25 * np.maximum(V[i, 1], 0), lm(q)['cz'] + .004, lm(q)['cz'] - .010)[:, None]; G[i] = G[i] * (1 - low) + F.grad(V[i] + HO, .0090) * low; G[i] /= np.linalg.norm(G[i], axis=1, keepdims=True); k = ok[back]; n = G[back] * np.stack([side, np.ones(len(side)), np.ones(len(side))], 1); k &= (n * N).sum(1) > .5; return np.where(k[:, None], n, N)
def own_uv(own):
    """Texture coordinates of the right half: the same for all heads, from where the points lie on the mean one."""
    P = own.V; s = np.ones(len(P)); return head_uv(P * np.where(np.abs(P[:, :1]) < 1e-5, [0, 1, 1], 1) + HO, s)
def make(n):
    q = HEADS[n]; reset(); dragon = 'places' in q; own = the_net('dragon' if dragon else 'human'); F = q['clay'](q) if dragon else visage(q); V, Mk, bad = lay(own, q, F); marks = (q['program'] if dragon else marks_for_program)(q, V, Mk, F); V, T, src, mid, inner, out = complete(own, q, V); line = V[own.up]; bag = throat(q, line, {1: V[inner['up']], -1: V[inner['low']]}, out)
    V2, T2, back, side = mirrored_mesh(V, T, mid); uv = (own_uv(own) if not dragon else np.zeros((own.half, 2)))[src]; shut = np.ones(len(V)); shut[own.up] = shut[own.low] = .38 if dragon else .88; shut[own.half + 2 * len(own.net.at['rim']):] = .32; shut[own.up[-1]] = .6 if dragon else .9; shut[own.net.at['rim']] = .20 if dragon else 1.; shut[own.half:own.half + 2 * len(own.net.at['rim'])] = .16 if dragon else 1.; side_ = np.ones(len(V)); a = own.half + 2 * len(own.net.at['rim']); k = len(own.up); side_[own.up] = .75; side_[a:a + 2 * k] = .75; side_[own.low] = .5; side_[a + 2 * k:] = .5; side_[own.up[-1]] = 1; side_[a + k - 1::k] = 1; side_[:own.half] = near_lips(own, V[:own.half], side_[:own.half]) # which lip a point belongs to, for the program: as alpha
    if not dragon: k_ = len(own.net.at['rim']); R_ = own_uv(own)[own.net.at['rim']]; c_ = R_[[0, NU]]; s_ = np.clip((R_ - c_[0]) @ (c_[1] - c_[0]) / ((c_[1] - c_[0]) @ (c_[1] - c_[0])), .06, .94); m_ = c_[0] + s_[:, None] * (c_[1] - c_[0]); uv[own.half:own.half + k_] = R_ + (m_ - R_) * .45; uv[own.half + k_:own.half + 2 * k_] = R_ + (m_ - R_) * .62
    # The inner side of the lips has the colors of the lips, up to their edge and back
    a = own.half + 2 * len(own.net.at['rim']); at = own.net.at; U = own_uv(own) if not dragon else None
    for k, (row, edge) in enumerate(((a, 'top'), (a + NM, 'top'), (a + 2 * NM, 'low'), (a + 3 * NM, 'low')) if not dragon else ()): e = np.concatenate([at[edge], at['mouth'][-1:]]); uv[row:row + NM] = U[at['mouth']] + (U[e] - U[at['mouth']]) * (.3 if k % 2 == 0 else .55)
    U2 = uv[back]; left = side < 0; ob = build('Head', V2 + HO, T2, 'People_FaceOwn@skin' if not dragon else 'Scales@skin'); me = ob.data; lay_ = me.uv_layers.new(name='UVMap'); vi = np.empty(len(me.loops), np.int64); me.loops.foreach_get('vertex_index', vi); per = np.repeat(V2[T2].mean(1)[:, 0] < 0, 3); w = U2[vi].copy(); m0 = np.abs(V2[vi, 0]) < 1e-7; flip = np.where(m0, per, left[vi]); w[:, 0] = np.where(flip, 1 - w[:, 0], w[:, 0]); lay_.data.foreach_set('uv', w.astype(np.float32).ravel()) if not dragon else q['wrap'](ob)
    N = geometry_normals(V2, T2); N = clay_normals(own, q, F, V, V2, N, back, side); P = V2 + HO; put(ob, P + N * (.0005 * smooth(-neck_line(P), .0, .012))[:, None]); set_normals(ob, N); L = lm(q); balls = join([eyeball(L['E'] * [s, 1, 1] + HO, L['ball']) for s in (1, -1)], 'Eyes') if not dragon else q['eyes'](L)
    bv, bt, _, _ = mirrored_mesh(*bag); mo = build('Mouth', bv + HO, bt, 'Skin@gums'); set_normals(mo, geometry_normals(bv, bt)); wrap_uv(mo); deep = smooth(bv[:, 1], .085, .045); half = len(bag[0]) // 2; paint(mo, np.stack([1 - .75 * deep, 1 - .85 * deep, 1 - .85 * deep], 1))
    paint(ob, shut[back]); mark(ob, side_[back])
    m3 = mirrored_mesh(*bag)[2]; k = len(own.up); mark(mo, np.where(m3 % k == k - 1, 1., np.where(m3 < half, .75, .5)))
    for o in (ob, balls, mo): skin(o, rigid='head') if o.name != 'Head' else skin(o, W=head_weights(co(o)), soften_=3)
    path = ship(n, [ob, mo, balls], floor=.62, reach=.05, head=True); add_extras(path, dict(face=marks)); print('##', n, len(T2), 'triangles,', bad, 'wrong,', int(np.isnan(V2).sum()), 'lost', flush=True)
if __name__ == '__main__':
    if ARGS[:1] == ['net']:
        for k in ARGS[1:] or ['human', 'dragon']: reset(); the_net(k, True)
    else:
        for n in HEADS:
            if any(n.startswith(a) for a in ARGS):
                try: make(n)
                except Exception: import traceback; print('!!', n, traceback.format_exc()[-1500:], flush=True)
