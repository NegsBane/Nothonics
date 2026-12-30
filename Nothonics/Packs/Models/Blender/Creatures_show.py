"""Pictures of creatures in a living pose and in the colors of real monsters: bl.sh Creatures_show.py out.png [px=420] [turns=-35] [pose=1] Creatures/Spider_1 …
They stand in the picture as in the game: moved by their joints. turn 0 is from the front."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *
import glob, tempfile, zlib
def span(a, n, k): return [list(range(a + i * k, a + i * k + k)) for i in range(n)]
SPOOK = dict(tails=span(1, 7, 4), arms=span(29, 2, 3), necks=[[35, 36]])
ROLES = {
    'spider': dict(necks=[[1, 2]], tails=[[3, 4]], legs=span(5, 8, 3)), 'scorpion': dict(necks=[[1, 2]], tails=[list(range(3, 9))], legs=span(9, 6, 3), arms=span(27, 2, 3)), 'crab': dict(necks=[[1, 2]], legs=span(9, 6, 3), arms=span(27, 2, 3)),
    'ant': dict(necks=[[1, 2]], tails=[[3, 4, 5]], legs=span(6, 6, 3)), 'hornet': dict(necks=[[1, 2]], tails=[[3, 4, 5]], wings=span(24, 2, 2), legs=span(6, 6, 3), flies=1), 'mantis': dict(necks=[[1, 2]], tails=[[3, 4, 5]], legs=span(6, 6, 3), arms=span(24, 2, 3)),
    'centipede': dict(necks=[[1, 2, 3, 4]], tails=[list(range(5, 14))], slithers=1), 'serpent': dict(necks=[[1, 2, 3, 4, 5]], jaw=6, tails=[list(range(7, 17))], slithers=1), 'serpentwings': dict(necks=[[1, 2, 3, 4, 5]], jaw=6, tails=[list(range(7, 17))], wings=span(17, 2, 2), slithers=1),
    'worm': dict(necks=[[1, 2, 3, 4, 5]], tails=[list(range(6, 16))], slithers=1), 'slug': dict(necks=[[1, 2, 3]], tails=[[4, 5, 6, 7]], slithers=1), 'kraken': dict(necks=[[1, 2]], arms=span(3, 8, 6)), 'jelly': dict(necks=[[1, 2]], arms=span(3, 8, 4)), 'bloom': dict(necks=[[1, 2, 3, 4, 5]], jaw=6, arms=span(7, 6, 4)),
    'bird': dict(necks=[[1, 2, 3]], legs=span(4, 2, 3), tails=[[10, 11]], wings=span(12, 2, 2)), 'bird2': dict(necks=[[1, 2, 3], [4, 5, 6]], legs=span(7, 2, 3), tails=[[13, 14]], wings=span(15, 2, 2)), 'bat': dict(necks=[[1, 2, 3]], jaw=4, legs=span(5, 2, 3), tails=[[11, 12]], wings=span(13, 2, 2)),
    'mound': dict(necks=[[1, 2]], arms=span(3, 2, 4)), 'tree': dict(necks=[[1, 2]], arms=[[3, 4, 5, 6], [10, 11, 12, 13]], legs=[[7, 8, 9], [14, 15, 16]]), 'fish': dict(necks=[[1, 2]], jaw=3, tails=[[4, 5, 6, 7]], wings=span(8, 2, 2), flies=1), 'floater': dict(arms=span(1, 5, 3)), 'spook': SPOOK, 'swarm': dict(bits=1)}
# kind: bones, then coat, light, accent, eyes, glow of monsters of the game
LOOKS = json.load(open(os.path.join(HERE, 'Creatures_looks.json')))
opt = dict(a.split('=') for a in ARGS[1:] if '=' in a); names = [a for a in ARGS[1:] if '=' not in a]; px = int(opt.get('px', 420)); turns = [float(t) for t in opt.get('turns', '-35').split(',')]; files = []
for n in names: files += sorted(glob.glob(os.path.join(ASSETS, 'Models', n + '.glb')))
def posed(role, J, par, t):
    """As Creature::pose does it when one walks slowly and is awake. In Blender's axes."""
    R = [np.eye(3) for _ in J]; up = lambda a: rot((0, 0, 1), math.degrees(a)); X = lambda a: rot((1, 0, 0), math.degrees(a)); Z = lambda a: rot((0, -1, 0), math.degrees(a)); w = .6
    for k, nk in enumerate(role.get('necks', [])):
        for i, j in enumerate(nk): sway = .05 * math.sin(t * 1.3 + k * 1.7 - i * .7) * (1.8 if role.get('slithers') or len(nk) > 3 else .6); R[j] = up(sway + .25 / len(nk)) @ X(.5 * sway - .08 / len(nk))
    if 'jaw' in role: R[role['jaw']] = X(-.35)
    for k, tl in enumerate(role.get('tails', [])):
        for i, j in enumerate(tl):
            if role.get('slithers'): R[j] = up((.05 + .34 * w) * math.sin(t * 5 - i * .75))
            else: R[j] = up(.09 * math.sin(t * 2.1 + k - i * .55)) @ X(-.46 if len(tl) == 6 and 'arms' in role else .03 * math.sin(t * 1.4 + k - i * .5))
    for k, am in enumerate(role.get('arms', [])):
        d = J[am[1]] - J[am[0]]; f = A(d[0], d[1], 0); ax = unit(np.cross(f, (0, 0, 1))) if f @ f > 1e-6 else A(1, 0, 0)
        for i, j in enumerate(am): R[j] = up(.06 * math.sin(t * 1.2 + k)) @ rot(ax, math.degrees(.14 * math.sin(t * 1.8 + k * 1.3 - i * .7)))
    fl = role.get('flies'); 
    for k, (a, b) in enumerate(role.get('wings', [])):
        s = -1 if k == 0 else 1; o = 1. if fl or opt.get('open') else 0.; bt = .4 * o; f = 1 - o; R[a] = up(-s * 1.12 * f) @ Z(s * (.12 + .55 * bt + .12 * f)); R[b] = up(-s * .25 * f) @ Z(s * (.2 * bt - .18 * f))
    for k, lg in enumerate(role.get('legs', [])):
        d = unit(A(J[lg[2]][0], J[lg[2]][1], 0)); R[lg[0]] = up(.16 * math.sin(k * 2.4 + t)); 
        if len(role['legs']) > 2 and k == 0: R[lg[0]] = R[lg[0]] @ rot(np.cross(d, (0, 0, 1)), 24)
    M = [None] * len(J)
    for i in range(len(J)):
        p = par[i]; loc = np.eye(4); loc[:3, :3] = R[i]; loc[:3, 3] = J[i] - (J[p] if p >= 0 else 0); M[i] = loc if p < 0 else M[p] @ loc
    if role.get('bits'):
        for i in range(1, len(J)): a = i * 2.4 + 1; M[i][:3, :3] = up(a + 1.5) if J[i][2] > .3 or True else np.eye(3)
    return M
tiles = []; tmp = tempfile.mkdtemp()
for f in files:
    nm = os.path.basename(f)[:-4]; kind, _, no = nm.rpartition('_'); no = int(no); lk = LOOKS.get(kind, LOOKS['Spider']); cols_ = lk['colors'][(no - 1) % len(lk['colors'])]
    reset(); kit.TINTS.update({k: tuple(((int(h[i:i + 2], 16) / 255 + .055) / 1.055) ** 2.4 if int(h[i:i + 2], 16) > 10 else 0 for i in (1, 3, 5)) for k, h in cols_.items()})
    bpy.ops.import_scene.gltf(filepath=f); objs = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.name.startswith('Icosphere')]; bones = lk.get('bones', {}).get(str(no)) or lk['rig']; b = BONES[bones]; b = BONES[b] if isinstance(b, str) else b; d_ = open(f, 'rb').read(); own_ = json.loads(d_[20:20 + int.from_bytes(d_[12:16], 'little')]).get('extras', {}).get('own'); b = [[q[0], *p] for q, p in zip(b, [[x, -z, y] for x, y, z in own_['joints']])] + ([[0, *p] for p in [[x, -z, y] for x, y, z in own_['joints']][len(b):]]) if own_ else b; own = json.loads((lambda d: d[20:20 + int.from_bytes(d[12:16], 'little')])(open(f, 'rb').read())).get('extras', {}).get('own'); par = [q[0] for q in b] + [0] * (len(own['joints']) - len(b) if own else 0); J = np.array(own['joints'])[:, [0, 2, 1]] * (1, -1, 1) if own else np.array([q[1:] for q in b]); tucks = bool(own and own['tucks']); role = ROLES[lk.get('role', {}).get(str(no)) or lk['roles']]; C = []
    M = posed(role, J, par, 1.3 + no) if opt.get('pose', '1') == '1' else None
    if tucks: # one of the two shapes of the wings is there: open=1 for the spread ones
        M = M or [np.block([[np.eye(3), J[i][:, None]], [np.zeros((1, 3)), np.ones((1, 1))]]) for i in range(len(J))]
        for i in ([len(J) - 2, len(J) - 1] if opt.get('open') else [q for w in role['wings'] for q in w]): M[i] = M[role['wings'][0][0] if i < len(J) - 2 and i in role['wings'][0] else role['wings'][1][0] if i < len(J) - 2 else i].copy(); M[i][:3, :3] = np.eye(3) * 1e-3
    for o in objs:
        for s in o.material_slots:
            if s.material: n = s.material.name; s.material.name = '_' + n; s.material = mat(n.split('.')[0])
        c = co(o)
        if M is not None and o.vertex_groups:
            W = np.zeros((len(c), len(J))); g = [int(q.name[1:]) if q.name[1:].isdigit() else -1 for q in o.vertex_groups]
            for v in o.data.vertices:
                for q in v.groups:
                    if g[q.group] >= 0: W[v.index, g[q.group]] = q.weight
            MM = np.einsum('vj,jab->vab', W, np.array([m @ np.block([[np.eye(3), -J[i][:, None]], [np.zeros((1, 3)), np.ones((1, 1))]]) for i, m in enumerate(M)])); n0 = nrm(o); cc = np.einsum('vab,vb->va', MM[:, :3, :3], c) + MM[:, :3, 3]
            L = np.empty(len(o.data.loops) * 3, np.float32); o.data.corner_normals.foreach_get('vector', L); L = L.reshape(-1, 3); lv = np.empty(len(o.data.loops), np.int64); o.data.loops.foreach_get('vertex_index', lv); L = np.einsum('vab,vb->va', MM[lv][:, :3, :3], L); L /= np.maximum(np.linalg.norm(L, axis=1, keepdims=True), 1e-9); c = cc; o.modifiers.clear(); o.parent = None; o.matrix_world = Matrix(); put(o, c); o.data.normals_split_custom_set(L.tolist())
        else: o.modifiers.clear(); o.parent = None; o.matrix_world = Matrix(); put(o, c)
        C.append(c)
    P = np.concatenate(C); lift = max(0, -P[:, 2].min()); lo, hi = np.percentile(P, 0, axis=0), np.percentile(P, 100, axis=0); cam, l = studio(px, int(opt.get('samples', 16))); lo[2] = max(lo[2], 0)
    if 'at' in opt: x = [float(q) for q in opt['at'].split(',')]; lo, hi = A(*x[:3]) - x[3], A(*x[:3]) + x[3]
    for t in turns: p = os.path.join(tmp, f'{len(tiles)}.png'); look(cam, l, lo, hi, p, t + 180, float(opt.get('tilt', 14)), float(opt.get('close', 1.35))); tiles.append(p)
cols = min(len(tiles), int(opt.get('cols', max(1, math.ceil(math.sqrt(len(tiles) * 1.4)))))); rows = math.ceil(len(tiles) / cols); sheet = np.full((rows * px, cols * px, 4), .5, np.float32); sheet[..., 3] = 1
for i, p in enumerate(tiles): im = bpy.data.images.load(p); a = np.empty(px * px * 4, np.float32); im.pixels.foreach_get(a); r = rows - 1 - i // cols; sheet[r * px:(r + 1) * px, (i % cols) * px:(i % cols + 1) * px] = a.reshape(px, px, 4)
o = bpy.data.images.new('sheet', cols * px, rows * px); o.pixels.foreach_set(sheet.ravel()); o.filepath_raw = os.path.abspath(ARGS[0]); o.file_format = 'PNG'; o.save(); print('##', len(tiles), 'pictures:', ', '.join(os.path.basename(f)[:-4] for f in files))
