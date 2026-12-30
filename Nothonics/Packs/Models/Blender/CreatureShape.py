"""Creatures that are no four-legged beasts, sculpted in 3D Builds after a sheet of six views, made ready for the game: on the creature's own bones
(Creatures_bones.json) and with the sheet's own colors. BEASTS.md, "Creatures from a sculpture", says how. What BeastShape.py is for beasts.

    CAD=… SHAPES=<folder> node Shapes/whale.cjs                                      # the sculpture: <folder>/whale/<part>.stl
    bash bl.sh CreatureShape.py grid whale out.png view=left [box=x0,x1,z0,z1] [k=3]   # the sheet under a grid in thousandths, to read places off it
    bash bl.sh CreatureShape.py look whale <folder>/whale out.png [views=left,front]   # sheet | sculpture | both outlines (red: only the sheet, blue: only the sculpture)
    bash bl.sh CreatureShape.py look whale <folder>/whale out.png view=left box=…      # one place large, sheet and sculpture side by side
    bash bl.sh CreatureShape.py pack whale <folder>/whale                              # keeps it in Shapes/whale.npz

A creature's script says how the views lie, in SHEETS_ below: the sculpture is in millimeters, looks along -y, and 1000 of them are the height (or
for what swims the length) of the creature on the sheet. So a place read off the grid is a place of the sculpture.

In the script of a kind:

    B = Body('whale', .01); S = Shape(B, 'whale', scale, move)
    S.part('skin', 9000, tint='coat', skin=…)            # a part of the sculpture: triangles, whose color it takes (None: the sheet's own), who moves it
    S.part('eyes', 300, tint=None, skin=2)
    S.bake('Creatures_Whale', own={'coat': '#34506a'}) if n == 1 else S.reuse('Creatures_Whale')
    S.bend(f)                                             # another build of the same animal: last of all
    S.put(); B.finish('Creatures/Whale_1', ground=False)
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *
import Creatures_ref as ref, BeastShape as BS, BeastRef as R
_main = __name__ == '__main__'

# How each sheet's views lie: unit: what 1000 of the sculpture are ('h': the height of the side view, 'w': its length). at: places (x along the side view from
# its left edge, as a part of its width) of y = 0. less: view: outlines, in places of its grid, within which nothing is the creature's body (smoke around it). lines: see Creatures_ref.views. thin: the same. feet: what lies on z = 0 is the lower edge of the side view.
WISPS = [[(m * x, z) for x, z in ((206, 290), (420, 290), (420, -30), (0, -30), (0, 36), (99, 58), (184, 98), (234, 154), (206, 200))] for m in (1, -1)]; WISPS_ = [[(-59, 12), (316, 178), (302, 230), (290, 330), (430, 420), (430, -30), (-70, -30)]] # the energy around the flying head's neck
SHEETS_ = {
    'crow': dict(at=.60), 'eagle': dict(at=.60), 'eagletwoheaded': dict(at=.60), 'owl': dict(at=.60, lines=.8), 'phoenix': dict(at=.62), 'vulture': dict(at=.60),
    'whale': dict(unit='w', at=.5), 'ray': dict(unit='w', at=.5, lines=.8, fit={'front': (1.154, 0., -15.), 'back': (1.154, 0., -15.)}), 'flyinghead': dict(at=.5, less={'front': WISPS, 'back': WISPS, 'left': WISPS_, 'right': WISPS_}),
}
PLANES = {'right': ((0, -1, 0), (0, 0, 1)), 'left': ((0, 1, 0), (0, 0, 1)), 'front': ((1, 0, 0), (0, 0, 1)), 'back': ((-1, 0, 0), (0, 0, 1)), 'top': None, 'bottom': None}
class Views(dict):
    """The sheet's views in the frame of the sculpture (millimeters, looking along -y; its left is +x). Every view has its own scale and middle: the artist
    draws each a little differently. scale and shift for one view: SHEETS_[kind]['fit'] = {'front': (scale, right, up)}."""
    def __init__(s, kind):
        d = SHEETS_[kind]; s.kind = kind; V = ref.views(kind, d.get('thin', 2), d.get('lines')); side = V['right']; ys, xs = np.nonzero(side.solid); w, h = np.ptp(xs) + 1, np.ptp(ys) + 1; s.k = (h if d.get('unit', 'h') == 'h' else w) / 1000.; s.high = h / s.k; s.long = w / s.k
        head = s.long * (1 - d['at']); mid = s.long / 2 - head # y of the middle of the side view: the front end lies at -head
        for name, v in V.items():
            ys, xs = np.nonzero(v.solid); w, h = np.ptp(xs) + 1, np.ptp(ys) + 1; turned = d.get('top', 'up' if h > w * 1.15 else 'left') # which way the head points in the views from above and below
            if name in ('top', 'bottom'):
                m = 1 if name == 'top' else -1; r, u = ((-m, 0, 0), (0, -1, 0)) if turned == 'up' else ((0, 1, 0), (-m, 0, 0)); r, u = (tuple(-np.array(r)), u) if turned == 'up' and np.cross(r, u)[2] * m < 0 else (r, u); u = tuple(-np.array(u)) if turned != 'up' and np.cross(r, u)[2] * m < 0 else u; long = s.long; at = (0, mid, s.high / 2); fit = 'h' if turned == 'up' else 'w'
            else: r, u = PLANES[name]; fit = 'w' if name in ('left', 'right') and d.get('unit') == 'w' else 'h'; long = {'w': s.long, 'h': s.high}[fit]; at = (0, mid, s.high / 2) if name in ('left', 'right') else (0, 0, s.high / 2)
            a, x, y = d.get('fit', {}).get(name, (1., 0., 0.)); s[name] = ref.Frame(v, r, u, long * a, np.array(at, float) + np.array(r) * x + np.array(u) * y, fit)
            for poly in d.get('less', {}).get(name, []):
                i, j = (0, 2) if name in ('front', 'back') else (1, 2) if name in ('left', 'right') else (0, 1); P = np.zeros((len(poly), 3)); P[:, [i, j]] = poly; s[name].blot(P)
            v.solid &= s[name].keep > .5
    def silhouette(s, name): return s[name].v.solid
def folder_parts(folder): return list(json.load(open(os.path.join(folder, 'shape.json')))['parts'])
LOOKS_ = dict(skin=(.45, .40, .35), wing=(.35, .38, .45), eyes=(.02, .015, .01), beak=(.75, .55, .15), claws=(.10, .09, .08), feet=(.75, .55, .2), hair=(.12, .09, .07), teeth=(.85, .8, .7), horns=(.6, .5, .4))
def stl_objects(folder, hide=()):
    out = []
    for name in folder_parts(folder):
        f = os.path.join(folder, name + '.stl')
        if name in hide or not os.path.exists(f): continue
        V, F = BS.read_stl(f); o = BS.mesh(V, F, name); m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*LOOKS_.get(name, (.4, .35, .3)), 1); b.inputs['Roughness'].default_value = .8; o.data.materials.append(m); o.data.polygons.foreach_set('use_smooth', [True] * len(o.data.polygons)); out.append(o)
    return out
def drawn(objs, f, k=1, samples=10):
    """These objects in a view of the sheet, in the sheet's pixels: h x w x 4. The frame is in millimeters, so the camera stands far off."""
    s = bpy.context.scene; cam = bpy.data.objects.get('refcam')
    if not cam: cam = bpy.data.objects.new('refcam', bpy.data.cameras.new('refcam')); s.collection.objects.link(cam); cam.data.type = 'ORTHO'
    s.camera = cam; w, h = f.v.w * k, f.v.h * k; s.render.resolution_x, s.render.resolution_y = w, h; s.render.film_transparent = True; s.cycles.samples = samples; mid = f.place(f.v.w / 2, f.v.h / 2); far = 20 * max(f.v.w, f.v.h) / f.scale; cam.location = Vector(mid + f.to * far); cam.data.ortho_scale = max(f.v.w, f.v.h) / f.scale; cam.data.clip_start = far * .01; cam.data.clip_end = far * 3
    cam.rotation_euler = Matrix((f.r, f.u, f.to)).transposed().to_euler(); import tempfile; p = os.path.join(tempfile.mkdtemp(), 'v.png'); s.render.filepath = p; s.render.image_settings.color_mode = 'RGBA'; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(p); a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(h, w, 4)[::-1]
def agree(a, b): return (a & b).sum() / max(1, (a | b).sum())
def beside(objs, V, out, views, k=1, samples=10):
    """Sheet | model | both outlines, one row for each view, with how well they agree (1: the same)."""
    ref.light(); rows = []
    for n in views:
        f = V[n]; a = drawn(objs, f, k, samples); m = a[..., 3] > .5; t = np.repeat(np.repeat(f.v.solid, k, 0), k, 1); sheet = np.repeat(np.repeat(np.where(f.v.ink[..., None], f.v.rgb, 1.), k, 0), k, 1); both = np.ones((*m.shape, 3)); both[m & t] = .72; both[t & ~m] = (.9, .15, .1); both[m & ~t] = (.15, .3, .95)
        print(f'## {n}: {agree(m, t):.3f}'); rows += [sheet, a[..., :3] * a[..., 3:] + (1 - a[..., 3:]), both]
    ref.save(out, ref.lay(rows, 3, back=.55)); print('##', out)

# ---------------------------------------------------------------- the skin of the game
WAYS = {'side': (1, 0, 0), 'inner': (-1, 0, 0), 'front': (0, 1, 0), 'back': (0, -1, 0), 'top': (0, 0, 1), 'under': (0, 0, -1)}
FLAT = {'side': ((0, 1, 0), (0, 0, 1)), 'inner': ((0, 1, 0), (0, 0, 1)), 'front': ((1, 0, 0), (0, 0, 1)), 'back': ((1, 0, 0), (0, 0, 1)), 'top': ((0, 1, 0), (1, 0, 0)), 'under': ((0, 1, 0), (1, 0, 0))}
SEES = {'right': (1, 0, 0), 'left': (-1, 0, 0), 'front': (0, 1, 0), 'back': (0, -1, 0), 'top': (0, 0, 1), 'bottom': (0, 0, -1)}
rgbs = lambda h: ref.linear([int(h.lstrip('#')[i:i + 2], 16) / 255 for i in (0, 2, 4)])
class Shape:
    """The sculpture of a kind on the bones of a Body. scale: meters for 1000 mm; move: where its origin goes. It looks along +y then, as all creatures here do.
    Both sides share one half of the picture (the side of +x), unless both=True: then the picture has both."""
    power = 3.   # how much a view that looks straight at the skin counts more than others
    lit = .35    # how much of the sheet's light from above is taken out: the game lights the creature again
    paper = None # (from, to): what is as bright as this (0 to 1, as stored) is paper that shines through, not the creature. For dark ones
    allow = None # allow(part, view, P): how far (0 to 1) a view may color these places, in meters; the right half if both sides share it
    other = None # other(part, P, N, C, sure): last word on the colors (linear) of places; returns C, sure. For what no view shows, or shows wrongly
    dense = {}   # part, or 'part way' as 'skin side': how much finer its picture is
    bias = dict(side=.10, under=-.05) # which look a face prefers
    marks = {}   # view: [(place in meters, (x, z) or (y, z) or (x, y) as the grid of that view shows it)]: lays that view on exactly there, and softly around
    def __init__(s, B, kind, scale=1., move=(0, 0, 0), both=False, sheet=None):
        s.B, s.kind, s.scale, s.move, s.both = B, kind, scale, np.array(move, float), both; s.P = {}; s.sheet = sheet or kind; s._views = None; s.order = []; s.panels = {}
    def at(s, V): return np.atleast_2d(np.asarray(V, float)) * (-s.scale / 1000, -s.scale / 1000, s.scale / 1000) + s.move
    def back(s, P): return (np.atleast_2d(P) - s.move) / (-s.scale / 1000, -s.scale / 1000, s.scale / 1000)
    @property
    def views(s):
        if s._views is None: s._views = Views(s.sheet)
        return s._views
    def part(s, name, tris, tint='coat', skin=None, keep=(), rough=.6, source=None, warp=None, cut=None, color=1.):
        """skin: as for Body (a joint, a chain, a function of places that gives weights n x joints), or None: as the soft shapes of the Body nearby (B.egg, B.tube: never seen).
        keep: (middle, how far, how much finer 0..1) in meters. warp(P): moves it before anything else. cut(P, N) -> bool for faces that are left out. color: multiplies, one for all or f(P, N)."""
        V, F = BS.part(s.kind if source is None else source, name); p = s.at(V); p = p if warp is None else warp(p); o = BS.mesh(p, F, name); N = nrm(o)
        vol = np.einsum('ij,ij->i', p[F[:, 0]], np.cross(p[F[:, 1]], p[F[:, 2]])).sum()
        if vol < 0: o.data.flip_normals(); N = nrm(o); F = F[:, ::-1]
        low = copy(o); w = np.zeros(len(p))
        for c, r, x in keep: w = np.maximum(w, x * (1 - smooth(np.linalg.norm(p - np.array(c), axis=1), r * .7, r)))
        if len(F) > tris:
            g = low.vertex_groups.new(name='w')
            for lv in range(10):
                i = np.where((w * 9.99).astype(int) == lv)[0]
                if len(i): g.add(i.tolist(), 1 - .62 * lv / 9., 'REPLACE')
            modify(low, 'DECIMATE', ratio=tris / len(F), use_collapse_triangulate=True, vertex_group='w', vertex_group_factor=1.)
        v = co(low); low.data.calc_loop_triangles(); f = np.array([tuple(t.vertices) for t in low.data.loop_triangles]); tree = BVHTree.FromPolygons([Vector(q) for q in p], [tuple(q) for q in F]); fi = np.array([tree.find_nearest(Vector(q))[2] for q in v]); c3 = p[F[fi]]; w3 = 1 / (np.linalg.norm(c3 - v[:, None], axis=2) + 1e-6); w3 /= w3.sum(1, keepdims=True); n = unit_((N[F[fi]] * w3[..., None]).sum(1)); n = unit_(n * .7 + nrm(low) * .3)
        if cut is not None: f = f[~cut(v[f].mean(1), unit_(np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])))]
        for q in (o, low): bpy.data.objects.remove(q)
        W = s.B.flesh(v) if skin is None else s.B.weights(v, skin); s.P[name] = dict(V=v, F=f, N=n, W=W, tint=tint, rough=rough, tree=tree, color=color); s.order.append(name); print(f'## {name}: {len(f)} triangles'); return s.P[name]
    def split(s, name, new, mask):
        """Makes some faces of a part a part of their own, with places of their own in the picture: what hides, or is drawn over, the rest (a flipper before the belly). mask(middles, normals) -> bool. The seam is not seen."""
        q = s.P[name]; A = q['V'][q['F']]; m = mask(A.mean(1), unit_(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0]))); s.P[new] = {**q, 'F': q['F'][m]}; q['F'] = q['F'][~m]; s.order.append(new)
        for x in (name, new): s.P[x]['V'] = s.P[x]['V'].copy()
        return s.P[new]
    # ---- the picture
    def _half(s, P): m = np.ones(len(P)) if s.both else np.where(P[:, 0] >= 0, 1., -1.); return m
    def _ways(s, q):
        A = q['V'][q['F']]; fn = unit_(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); sn = unit_(q['N'][q['F']].mean(1) + fn * .5); m = s._half(A.mean(1)); sn = sn * np.stack([m, np.ones_like(m), np.ones_like(m)], 1); d = sn @ np.array(list(WAYS.values()), float).T
        for i, k in enumerate(WAYS): d[:, i] += s.bias.get(k, 0)
        return m, np.array(list(WAYS))[d.argmax(1)]
    def _flat(s, q, sel, way): r, u = [np.array(x, float) for x in FLAT[way]]; m = s._half(q['V'][q['F']].mean(1))[sel]; P = q['V'][q['F'][sel]] * np.stack([m, np.ones_like(m), np.ones_like(m)], 1)[:, None]; return np.stack([P @ r, P @ u], 2)
    def _charts(s):
        out = []
        for name in s.order:
            q = s.P[name]
            if q.get('own') or 'panel' in q: continue
            q['half'], q['way'] = s._ways(q); out += [(f'{name} {w}', name, q['way'] == w, w) for w in WAYS if (q['way'] == w).any()]
        return out
    def _pack(s, C, aspect):
        size = {}
        for key, name, sel, w in C: f = s._flat(s.P[name], sel, w); k = s.dense.get(key, s.dense.get(name, 1.)) * (.7 if w == 'inner' else 1.); size[key] = np.maximum(np.ptp(f.reshape(-1, 2), 0), 1e-4) * k
        for key, q in s.panels.items(): x0, y0, x1, y1 = q['box']; size[key] = np.array((x1 - x0, y1 - y0)) * q['dense']
        order = sorted(size, key=lambda k: -size[k][1]); pad = 4. / s.size[0]
        def rows(z):
            x = y = hi = 0.; out = {}
            for k in order:
                w, h = size[k] * z + 2 * pad
                if x + w > 1: x = 0.; y += hi; hi = 0.
                out[k] = [x + pad, y + pad, w - 2 * pad, h - 2 * pad]; x += w; hi = max(hi, h)
            return out, y + hi
        lo, hi = 1e-3, 1e3
        for _ in range(50): z = (lo * hi) ** .5; lo, hi = (z, hi) if rows(z)[1] <= aspect and max(size[k][0] * z + 2 * pad for k in order) <= 1 else (lo, z)
        L = rows(lo)[0]; out = {}
        for key, name, sel, w in C: f = s._flat(s.P[name], sel, w).reshape(-1, 2); out[key] = [*L[key], *f.min(0).tolist(), *f.max(0).tolist()]
        for key, q in s.panels.items(): out[key] = [*L[key], *map(float, q['box'])]
        return out
    def _place(s, C, aspect):
        for name in s.order:
            q = s.P[name]
            if 'panel' in q:
                q['uv'] = np.zeros((len(q['F']), 3, 2))
                for k in np.unique(q['panel']): i = q['panel'] == k; x, y, a, b, x0, y0, x1, y1 = s.layout[k]; q['uv'][i] = (np.clip((q['flat'][i] - (x0, y0)) / (x1 - x0, y1 - y0), 0, 1) * (a, b) + (x, y)) / (1, aspect)
            elif not q.get('own'): q['uv'] = np.zeros((len(q['F']), 3, 2))
        for key, name, sel, w in C:
            k = key if key in s.layout else next((x for x in s.layout if x.startswith(name + ' ')), next(iter(s.layout))); x, y, a, b, x0, y0, x1, y1 = s.layout[k]; f = np.clip((s._flat(s.P[name], sel, w) - (x0, y0)) / np.maximum((x1 - x0, y1 - y0), 1e-9), 0, 1); s.P[name]['uv'][sel] = (f * (a, b) + (x, y)) / (1, aspect)
    def color(s, part, P, N, hide=True):
        """What the sheet shows at places of a part: linear colors, and how sure."""
        C = np.zeros((len(P), 3)); T = np.zeros(len(P)); Q = s.back(P); F = s.views
        for view, f in F.items():
            d = np.array(SEES[view], float); w = np.clip(N @ d, 0, 1) ** s.power * s.gain.get(view, (1, 1.))[1]
            if s.allow: w = w * s.allow(part, view, P)
            m = np.flatnonzero(w > 2e-3)
            if not len(m): continue
            q = Q[m]
            if view in s.marks:
                a = np.array([x[0] for x in s.marks[view]], float); fr = s.back(a); i, j = (0, 2) if view in ('front', 'back') else (1, 2) if view in ('left', 'right') else (0, 1); to = fr.copy(); to[:, [i, j]] = [x[1] for x in s.marks[view]]; g = np.exp(-((q[:, None] - fr[None])[..., [i, j]] ** 2).sum(2) / (2 * s.soft ** 2)); K = np.exp(-((fr[:, None] - fr[None])[..., [i, j]] ** 2).sum(2) / (2 * s.soft ** 2)) + np.eye(len(a)) * 1e-3; q = q + g @ np.linalg.solve(K, to - fr)
            c, a = f.sample(q, core=2); w[m] *= np.clip(a * 2 - 1, 0, 1) ** 2
            p = s.paper.get(part) if isinstance(s.paper, dict) else s.paper # or one for each part
            if p: w[m] *= 1 - smooth(c.mean(1), *p)
            if hide: # what stands in front of it on the sheet has other colors
                for i in m[w[m] > 2e-3]:
                    o = Vector(P[i] + N[i] * s.near * .3 + d * s.near)
                    if any(s.P[x]['tree'].ray_cast(o, Vector(d))[0] is not None for x in s.order if 'tree' in s.P[x]): w[i] = 0
            C[m] += ref.linear(c) * np.where(w[m] > 2e-3, w[m], 0)[:, None] * s.gain.get(view, (1., 1))[0]; T += np.where(w > 2e-3, w, 0) * np.isin(np.arange(len(P)), m)
        return C / np.maximum(T, 1e-9)[:, None], np.clip(T * 6, 0, 1)
    gain = {}; near = .006; soft = 60. # gain: view: (how much brighter, how much more it counts). near: how far in front something must be to hide a place, m. soft: how far a mark reaches, mm
    def even(s):
        """The views are lit differently: how much each must be brightened to agree with the side view where both see the skin."""
        s.gain = {k: (1., v[1]) for k, v in s.gain.items()}; F = s.views; q = s.P[s.order[0]]; P, N = q['V'], q['N']; m = np.where(P[:, 0] >= 0, 1, -1)
        side = F['right']; a, sa = side.sample(s.back(P * np.stack([m, 0 * m + 1, 0 * m + 1], 1)) * 1., core=2)
        for view, f in F.items():
            if view in ('left', 'right'): continue
            d = np.array(SEES[view], float); b, sb = f.sample(s.back(P), core=2); k = (np.abs(N[:, 0]) > .4) & (N @ d > .4) & (sa > .9) & (sb > .9)
            for e in (d, np.array((1., 0, 0))): # not where another part stands before it
                for i in np.flatnonzero(k): o = Vector(P[i] + N[i] * s.near * .3 + e * (m[i], 1, 1) * s.near); k[i] = not any(s.P[x]['tree'].ray_cast(o, Vector(e * (m[i], 1, 1)))[0] is not None for x in s.order if 'tree' in s.P[x])
            if k.sum() > 25: r = np.median(ref.linear(a[k]).mean(1)) / max(np.median(ref.linear(b[k]).mean(1)), 1e-4); s.gain[view] = (float(np.clip(r, .5, 2.)), s.gain.get(view, (1, 1.))[1])
        print('## light:', ', '.join(f'{k} x {v[0]:.2f}' for k, v in s.gain.items()))
    def bake(s, name, own=None, size=(1024, 1024), quality=88, bump=.7, even=True, crisp=0., glow=None, most=.92):
        """Makes the kind's picture, Assets/Materials/<name>. own: the color that the game gives a tint ('#26262e' for coat): picture times color is the sheet's color then.
        glow(part, P, C): linear light of its own, or None. After it: node materials.cjs."""
        s.size = size; w, h = size; aspect = h / w; C = s._charts(); s.layout = s._pack(C, aspect); s._place(C, aspect); s.name = name
        if even: s.even()
        lin = np.zeros((h, w, 3)); sure = np.zeros((h, w)); zone = np.full((h, w), ''.ljust(24)); rough = np.full((h, w), .6); lum = np.zeros((h, w, 3)); hold = np.zeros((h, w), bool)
        for part in s.order:
            q = s.P[part]
            if q.get('own') or 'panel' in q: continue
            A = q['V'][q['F']].mean(1); A[:, 0] *= q['half']; front = np.argsort((A * np.array([WAYS[x] for x in q['way']], float)).sum(1), kind='stable') # where two layers of the skin share a place in the picture, the outer one gets it
            m, tri, bary = R.raster(np.stack([q['uv'][..., 0] * w, (1 - q['uv'][..., 1]) * h], 2)[front], h, w, True); t = front[tri[m]]; b = bary[m].astype(float); b = np.clip(b, 0, 1); b /= b.sum(1, keepdims=True); fv = q['F'][t]; P = (q['V'][fv] * b[..., None]).sum(1); N = unit_((q['N'][fv] * b[..., None]).sum(1)); k = q['half'][t][:, None] * (1, 0, 0) + (0, 1, 1); P, N = P * k, N * k; over = (P[:, 0] < 0) & (not s.both); P[over, 0] *= -1; N[over, 0] *= -1; c, a = s.color(part, P, N) # over: faces across the middle, whose far end is the same place of the other half
            c = c * np.exp(-s.lit * N[:, 2:])
            if s.other: c, a = s.other(part, P, N, c, a)
            lin[m] = c; sure[m] = a; zone[m] = q['tint'] or '-'; rough[m] = q['rough']; hold |= m
            if glow: lum[m] = glow(part, P, c)
        for key, q in s.panels.items():
            x, y, a, b, x0, y0, x1, y1 = s.layout[key]; X, Y = np.meshgrid(np.arange(max(0, int(x * w) - 2), min(w, int((x + a) * w) + 3)), np.arange(max(0, int(h - (y + b) * w) - 2), min(h, int(h - y * w) + 3))); u = np.stack([x0 + ((X + .5) / w - x) / a * (x1 - x0), y0 + ((h - Y - .5) / w - y) / b * (y1 - y0)], -1).reshape(-1, 2); c = q['paint'](u); i = (Y.ravel(), X.ravel()); lin[i] = c; sure[i] = 1; hold[i] = True; zone[i] = q['tint'] or '-'; rough[i] = q['rough']
            if glow: lum[i] = glow(key, u, c) # of a panel: its name, and places in it
        usual = np.median(lin[hold & (sure > .5)], 0)
        for x, y, a, b, *_ in [v for k, v in s.layout.items() if k not in s.panels]: # where no view was sure: as the places around it in the same chart
            x0, x1, y0, y1 = max(0, int(x * w) - 3), min(w, int((x + a) * w) + 4), max(0, int(h - (y + b) * w) - 3), min(h, int(h - y * w) + 4); c = lin[y0:y1, x0:x1]; k = sure[y0:y1, x0:x1] * hold[y0:y1, x0:x1]; solid = k > .3
            if not solid.any(): lin[y0:y1, x0:x1] = usual # nobody sees any of it
            if solid.any(): c = np.where(solid[..., None], c, 0); f = R.fill_mirror(c, solid); lin[y0:y1, x0:x1] = f * (1 - k[..., None]) + lin[y0:y1, x0:x1] * k[..., None]; z = zone[y0:y1, x0:x1]; u, cnt = np.unique(z[hold[y0:y1, x0:x1]], return_counts=True); z[~hold[y0:y1, x0:x1]] = u[cnt.argmax()] if len(u) else '-'
        if crisp: g = lin.mean(2) + .004; e = np.log(g); lin = lin * np.exp(np.clip((e - ref.blur(e, 3)) * crisp, -.8, .6))[..., None]
        notes = {}
        for tint in sorted({s.P[x]['tint'] for x in s.order if s.P[x]['tint'] and not s.P[x].get('own')} | {q['tint'] for q in s.panels.values() if q['tint']}):
            m = zone == tint.ljust(1); m = np.char.strip(zone) == tint; r = rgbs(own[tint]) if own and tint in own else np.percentile(lin[m & hold & (sure > .5)], most * 100, axis=0); over = (lin[m & hold] / r > 1).any(1).mean(); lin[m] = lin[m] / r; notes[tint] = '#%02x%02x%02x' % tuple(int(round(float(q) * 255)) for q in ref.stored(np.clip(r, 0, 1))); print(f'## {tint}: {notes[tint]}, {over:.1%} of it is brighter than that color allows')
        pale = ref.stored(np.clip(lin, 0, 1)); f = os.path.join(ASSETS, 'Materials', name); os.makedirs(f, exist_ok=True); ref.save(os.path.join(f, 'Color.jpg'), pale, quality)
        g = pale.mean(2); hgt = (g - ref.blur(g, 5)) * 9 * bump; gy, gx = np.gradient(hgt); n = np.stack([-gx, gy, np.ones_like(gx)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); ref.save(os.path.join(f, 'Normal.jpg'), R.resize((n * .5 + .5).astype(np.float32), h // 2, w // 2), 84); ref.save(os.path.join(f, 'ORM.jpg'), R.resize(np.stack([np.ones((h, w)), np.clip(rough - .25 * (g - ref.blur(g, 5)), .05, 1), np.zeros((h, w))], -1).astype(np.float32), h // 2, w // 2), 78)
        info = {'meters': 1, 'tintable': True, 'sheet': notes}
        if glow: ref.save(os.path.join(f, 'Emissive.jpg'), ref.stored(np.clip(lum, 0, 1)), 84); info['emissive'] = [1, 1, 1]
        json.dump(info, open(os.path.join(f, 'material.json'), 'w'), indent=1); json.dump(dict(size=size, places=s.layout), open(os.path.join(f, 'atlas.json'), 'w'))
        print('##', name, 'picture', w, 'x', h, ', '.join('%s %d KB' % (q, os.path.getsize(os.path.join(f, q)) // 1024) for q in sorted(os.listdir(f)) if q.endswith('.jpg')), '; run node materials.cjs', flush=True)
    def reuse(s, name):
        """The same places in the picture that version 1 made: for versions of the same parts and triangles."""
        d = json.load(open(os.path.join(ASSETS, 'Materials', name, 'atlas.json'))); s.size = tuple(d['size']); s.layout = d['places']; s.name = name; s._place(s._charts(), s.size[1] / s.size[0])
    def bend(s, f, parts=None):
        """Another build: f(places) -> places, in meters. After bake or reuse, so that every face keeps its place in the picture."""
        for x in parts or s.order: q = s.P[x]; V = q['V']; W = f(V); e = 1e-4; J = np.stack([(f(V + np.eye(3)[i] * e) - W) / e for i in range(3)], 2); q['V'] = W; q['N'] = unit_(np.linalg.solve(np.swapaxes(J, 1, 2) + np.eye(3) * 1e-9, q['N'][..., None])[..., 0])
    def put(s, dark=None):
        """Hands all parts to the Body. dark: Body.counter for these (how much darker the back is than the belly): 0, for the picture has its own shades."""
        s.B.counter = 0. if dark is None else dark
        for x in s.order:
            q = s.P[x]; m = q.get('own') or s.name + ('@' + q['tint'] if q['tint'] else ''); o = raw(x, q['V'], q['F'], m); me = o.data; l = me.uv_layers.new(name='UVMap'); l.data.foreach_set('uv', q['uv'].reshape(-1, 2).astype(np.float32).ravel()); me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.normals_split_custom_set_from_vertices(q['N'].tolist()); s.B.fixed.add(o.name); c = q['color']; c = c(q['V'], q['N']) if callable(c) else c; c = np.asarray(c, float); s.B.keep(o, np.broadcast_to(c if c.ndim != 1 or len(c) == 3 else c[:, None], (len(q['V']), 3)).copy(), q['W'])
    def panel(s, name, box, paint, tint=None, dense=1., rough=.6):
        """A flat piece of the picture that is painted: box (x0, y0, x1, y1) in meters, paint(places n x 2) -> linear colors. For surfaces of flat()."""
        s.panels[name] = dict(box=box, paint=paint, tint=tint, dense=dense, rough=rough)
    def flat(s, name, V, F, N, W, panel, at, tint=None, color=1.):
        """A surface made otherwise that shows a panel: panel: its name for each face, at: where its corners lie in it (faces x 3 x 2, in meters)."""
        s.P[name] = dict(V=np.asarray(V, float), F=np.asarray(F), N=np.asarray(N, float), W=W, tint=tint, panel=np.asarray(panel), flat=np.asarray(at, float), color=color); s.order.append(name)
    def add(s, name, V, F, N, uv, W, material, color=1.):
        """A surface made otherwise, with a material and texture coordinates (faces x 3 x 2) of its own."""
        s.P[name] = dict(V=np.asarray(V, float), F=np.asarray(F), N=np.asarray(N, float), W=W, tint=None, own=material, uv=np.asarray(uv, float), color=color); s.order.append(name)
def unit_(v): v = np.asarray(v, float); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)

def finished(files, V, S, hide=(), tints=None):
    """Finished models in the frame of the sculpture, for beside(): S is a Shape (its scale and move). hide: joints whose skin is left out (spread wings, when the sheet shows them folded)."""
    out = []
    for f in files:
        bpy.ops.import_scene.gltf(filepath=f); objs = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.name.startswith('Icosphere') and o not in out]
        for o in objs:
            t = dict(tints or {})
            for sl in o.material_slots:
                if sl.material: n = sl.material.name.split('.')[0]; j = os.path.join(ASSETS, 'Materials', n.split('@')[0], 'material.json'); t = {**(json.load(open(j)).get('sheet', {}) if os.path.exists(j) else {}), **t}
            kit.TINTS.update(ref.hexes(t))
            for sl in o.material_slots:
                if sl.material: n = sl.material.name; sl.material.name = '_' + n; sl.material = mat(n.split('.')[0])
            gone = {g.index for g in o.vertex_groups if g.name[1:].isdigit() and int(g.name[1:]) in hide}; c = co(o); o.modifiers.clear(); o.parent = None; o.matrix_world = Matrix()
            if gone:
                off = np.array([sum(g.weight for g in v.groups if g.group in gone) > .5 for v in o.data.vertices]); bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table(); bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.flatnonzero(off)], context='VERTS'); bm.to_mesh(o.data); bm.free(); c = co(o)
            put(o, S.back(c)); out.append(o)
    return out
def compare(kind, models, out, scale, move, hide=(), views=('left', 'front', 'back', 'top'), k=1, tints=None, sheet=None, samples=12):
    """Finished models of the game beside the sheet. A kind's script calls it with its own scale and move."""
    reset(); V = Views(sheet or kind); S = Shape(None, kind, scale, move)
    for i, m in enumerate(models): beside(finished([os.path.join(ASSETS, 'Models', m + '.glb')], V, S, hide, tints), V, out if len(models) == 1 else out.replace('.png', f'_{i + 1}.png'), views, k, samples); [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]

def gridded(f, view, k, box, step):
    v = f.v; a = np.repeat(np.repeat(np.where(v.ink[..., None], v.rgb, 1.), k, 0), k, 1); h, w = a.shape[:2]; i, j = (0, 2) if view in ('front', 'back') else (1, 2) if view in ('left', 'right') else (0, 1); X, Y = np.meshgrid((np.arange(w) + .5) / k, (np.arange(h) + .5) / k); P = f.place(X.ravel(), Y.ravel()).reshape(h, w, 3); p, q = P[..., i], P[..., j]
    for t in (p, q):
        c = np.floor(t / step); e = np.zeros((h, w), bool); e[:, 1:] |= c[:, 1:] != c[:, :-1]; e[1:] |= c[1:] != c[:-1]; g = np.maximum(c, np.roll(c, 1, 1) if t is p else np.roll(c, 1, 0)); g = np.where(np.isin(np.arange(1), 0), g, g); five = np.round(np.maximum.reduce([c, np.roll(c, 1, 0), np.roll(c, 1, 1)])) % 5 == 0; zero = np.maximum.reduce([c, np.roll(c, 1, 0), np.roll(c, 1, 1)]) == 0; a[e & ~five] = a[e & ~five] * .72 + (0, .05, .22); a[e & five] = a[e & five] * .35 + (.55, .1, .1); a[e & zero] = (0, .5, 0)
    if box: x0, x1, y0, y1 = box; m = (p >= x0) & (p <= x1) & (q >= y0) & (q <= y1); r, c = np.flatnonzero(m.any(1)), np.flatnonzero(m.any(0)); a = a[r[0]:r[-1] + 1, c[0]:c[-1] + 1]; p, q = p[r[0]:r[-1] + 1, c[0]:c[-1] + 1], q[r[0]:r[-1] + 1, c[0]:c[-1] + 1]
    print(f"## {view}: across {'xyz'[i]} from {p[0, 0]:.0f} (left edge) to {p[0, -1]:.0f}, up {'xyz'[j]} from {q[-1, 0]:.0f} (or across, if the view is turned) to {q[0, 0]:.0f}; a line every {step:.0f}, red every {step * 5:.0f}, green 0; the upper left corner is {'xyz'[i]} {p[0, 0]:.0f}, {'xyz'[j]} {q[0, 0]:.0f}, the lower right one {'xyz'[i]} {p[-1, -1]:.0f}, {'xyz'[j]} {q[-1, -1]:.0f}"); return a
if _main and ARGS:
    reset(); opt = dict(a.split('=') for a in ARGS if '=' in a); w = [a for a in ARGS if '=' not in a]; box = [float(q) for q in opt['box'].split(',')] if 'box' in opt else None; k = int(opt.get('k', 2 if box else 1))
    if w[0] == 'pack': BS.pack(w[1], w[2])
    if w[0] == 'grid': V = Views(w[1]); print(f'## the side view is {V.long:.0f} long and {V.high:.0f} high'); ref.save(w[2], gridded(V[opt.get('view', 'left')], opt.get('view', 'left'), k, box, float(opt.get('step', 20 if box else 50))))
    if w[0] == 'edges': # the outline in numbers: along the view, its upper and lower edge
        V = Views(w[1]); v = opt.get('view', 'left'); t, a, b = V[v].outline(int(opt.get('n', 40)), across=opt.get('across') == '1'); print('\n'.join(f'{x:7.0f} {p:7.0f} {q:7.0f}' for x, p, q in zip(t, a, b)))
    if w[0] == 'look':
        V = Views(w[1]); objs = stl_objects(w[2], opt.get('hide', '').split(','))
        if box:
            f = V[opt.get('view', 'left')]; ref.light(); a = drawn(objs, f, k, 16); a = a[..., :3] * a[..., 3:] + (1 - a[..., 3:]); s = np.repeat(np.repeat(np.where(f.v.ink[..., None], f.v.rgb, 1.), k, 0), k, 1); h, wd = s.shape[:2]; view = opt.get('view', 'left'); i, j = (0, 2) if view in ('front', 'back') else (1, 2) if view in ('left', 'right') else (0, 1); X, Y = np.meshgrid((np.arange(wd) + .5) / k, (np.arange(h) + .5) / k); P = f.place(X.ravel(), Y.ravel()).reshape(h, wd, 3); m = (P[..., i] >= box[0]) & (P[..., i] <= box[1]) & (P[..., j] >= box[2]) & (P[..., j] <= box[3]); r, c = np.flatnonzero(m.any(1)), np.flatnonzero(m.any(0)); cutout = np.s_[r[0]:r[-1] + 1, c[0]:c[-1] + 1]; ref.save(w[3], ref.lay([s[cutout], a[cutout]], 2)); print('## sheet | sculpture', w[3])
        else: beside(objs, V, w[3], opt.get('views', 'left,right,front,back,top,bottom').split(','), k)
