"""Tools for building the models of this pack in Blender. See ../README.md for the rules.

    import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from kit import *
    reset(seed=3)
    top = board((1.9, 1.05, .08), at=(0, 0, .78), mat='WoodOak', along='x')
    export('Furniture/Table_1', [top, ...])

Blender's axes: z is up and -y is the front. The exporter turns that into the engine's: y up, front +z. Meters.
"""
import bpy, bmesh, json, math, os, sys
import numpy as np
from mathutils import Vector, Matrix, Quaternion, Euler
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(os.path.dirname(HERE), 'Assets')
ARGS = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
rng = np.random.RandomState(1)

def reset(seed=1):
    """An empty scene, and the same luck every time."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rng.seed(seed)
    s = bpy.context.scene
    s.render.engine = 'CYCLES'; s.cycles.device = 'CPU'
    s.render.threads_mode = 'FIXED'; s.render.threads = int(os.environ.get('THREADS', '3'))
    return s
def rnd(a, b): return float(rng.uniform(a, b))
def pick(*of): return of[rng.randint(len(of))]

# ---------------------------------------------------------------- noise on whole arrays (n x 3), about -1 to 1
def _h(i, j, k, s=0):
    n = (i.astype(np.int64) * 374761393 + j.astype(np.int64) * 668265263 + k.astype(np.int64) * 1274126177 + s * 982451653) & 0xffffffff
    n = ((n ^ (n >> 13)) * 1274126177) & 0xffffffff; n = ((n ^ (n >> 16)) * 2246822519) & 0xffffffff
    return ((n ^ (n >> 13)) & 0xffffff) / 16777216.0
def noise(p, s=0, wrap=None):
    """wrap: (x, y, z) periods in whole numbers, for textures that repeat."""
    p = np.asarray(p, float); f = np.floor(p); i, j, k = f.T.astype(np.int64); x, y, z = (p - f).T
    u, v, w = [q * q * q * (q * (q * 6 - 15) + 10) for q in (x, y, z)]; i1, j1, k1 = i + 1, j + 1, k + 1
    if wrap: i, i1, j, j1, k, k1 = i % wrap[0], i1 % wrap[0], j % wrap[1], j1 % wrap[1], k % wrap[2], k1 % wrap[2]
    L = lambda a, b, t: a + (b - a) * t
    return L(L(L(_h(i, j, k, s), _h(i1, j, k, s), u), L(_h(i, j1, k, s), _h(i1, j1, k, s), u), v),
             L(L(_h(i, j, k1, s), _h(i1, j, k1, s), u), L(_h(i, j1, k1, s), _h(i1, j1, k1, s), u), v), w) * 2 - 1
def fbm(p, octaves=5, s=0, gain=.5, wrap=None):
    p = np.asarray(p, float); r = 0; m = 1.; t = 0
    for q in range(octaves): r = r + m * noise(p * 2 ** q + (0 if wrap else q * 7.7), s + q, tuple(c * 2 ** q for c in wrap) if wrap else None); t += m; m *= gain
    return r / t
def chips(p, s=0, soft=38.):
    """Broken faces: every cell leans its own way."""
    p = np.asarray(p, float); f = np.floor(p); val = np.zeros(len(p)); tot = val.copy()
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                c = f + [dx, dy, dz]; i, j, k = c.T; q = p - c - np.stack([_h(i, j, k, s + n) for n in range(3)], 1); d = (q * q).sum(1)
                lean = np.stack([_h(i, j, k, s + n) for n in (3, 4, 5)], 1) * 2 - 1; g = np.exp(-soft * d); val += g * ((q * lean).sum(1) + _h(i, j, k, s + 6) * .55); tot += g
    return val / np.maximum(tot, 1e-30)
def smooth(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

# ---------------------------------------------------------------- materials, by the names of the library
FLAT = {'Wood': (.30, .18, .09), 'Bark': (.16, .12, .09), 'Stone': (.38, .36, .33), 'Rock': (.28, .27, .25), 'Iron': (.12, .12, .13), 'Steel': (.55, .56, .58), 'Gold': (.83, .60, .22), 'Brass': (.70, .52, .25), 'Copper': (.72, .38, .24), 'Bronze': (.45, .31, .16),
        'Linen': (.72, .66, .54), 'Wool': (.6, .6, .6), 'Cloth': (.65, .65, .65), 'Canvas': (.66, .60, .48), 'Leather': (.24, .13, .07), 'Fur': (.35, .27, .2), 'Rope': (.52, .42, .27), 'Straw': (.68, .55, .27), 'Wicker': (.5, .36, .19), 'Clay': (.55, .32, .2),
        'Leaf': (.12, .22, .05), 'Moss': (.09, .14, .02), 'Bone': (.75, .70, .58), 'Soil': (.14, .09, .055), 'Glow': (1, .8, .5), 'Crystal': (.45, .65, .9), 'Skin': (.8, .6, .48), 'Hair': (.5, .5, .5), 'Roof': (.4, .2, .13), 'Plaster': (.75, .70, .6), 'Brick': (.42, .2, .14)}
TINTS = {'main': (.16, .24, .45), 'trim': (.62, .47, .2), 'belt': (.2, .11, .06), 'legs': (.25, .19, .14), 'skin': (.80, .55, .42), 'hair': (.16, .08, .04), 'accent': (.45, .08, .06), 'coat': (.35, .27, .2), 'light': (.7, .62, .5), 'glow': (.3, .75, 1.),
         # Metals and lights of arms: the same as in ModelLibrary.cpp (kArms), here linear
         'black': (.07, .07, .09), 'blued': (.17, .25, .48), 'crimson': (.43, .04, .027), 'violet': (.19, .1, .39), 'silvery': (.9, .94, 1.), 'greenish': (.21, .39, .24), 'fire': (1., .25, .023), 'frost': (.32, .72, 1.), 'lightning': (1., .79, .14),
         'holy': (1., .82, .39), 'death': (.2, .74, .25), 'shadow': (.25, .1, .63), 'arcane': (.11, .46, 1.), 'blood': (1., .04, .023), 'moon': (.62, .75, 1.), 'star': (1., .89, .53)}
def mat(name):
    """'WoodOak', or 'ClothFine@main': a pale material that the game multiplies with the color it calls `main`."""
    m = bpy.data.materials.get(name)
    if m: return m
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = next(n for n in t.nodes if n.type == 'BSDF_PRINCIPLED'); base, _, tint = name.partition('@')
    folder = os.path.join(ASSETS, 'Materials', base); info = {}
    flat = next((c for k, c in sorted(FLAT.items(), key=lambda q: -len(q[0])) if base.startswith(k)), (.5, .5, .5)); L = t.links.new
    b.inputs['Roughness'].default_value = .4 if base.startswith(('Iron', 'Steel', 'Gold', 'Brass', 'Copper', 'Bronze')) else .85
    b.inputs['Metallic'].default_value = 1. if base.startswith(('Iron', 'Steel', 'Gold', 'Brass', 'Copper', 'Bronze')) else 0.
    if os.path.exists(os.path.join(folder, 'material.json')): info = json.load(open(os.path.join(folder, 'material.json')))
    shade = t.nodes.new('ShaderNodeVertexColor'); shade.layer_name = 'Color'; mul = t.nodes.new('ShaderNodeMix'); mul.data_type = 'RGBA'; mul.blend_type = 'MULTIPLY'
    s = [q for q in mul.inputs if q.enabled]; s[0].default_value = 1; c = tuple(TINTS.get(tint, (.6, .6, .6))) if tint else (1, 1, 1)
    def tex(kind, data):
        f = next((os.path.join(folder, kind + e) for e in ('.jpg', '.png') if os.path.exists(os.path.join(folder, kind + e))), None)
        if not f: return None
        n = t.nodes.new('ShaderNodeTexImage'); n.image = bpy.data.images.load(f, check_existing=True); n.image.colorspace_settings.name = 'Non-Color' if data else 'sRGB'
        uv = t.nodes.new('ShaderNodeUVMap'); mp = t.nodes.new('ShaderNodeMapping'); k = 1 / info.get('meters', 1.); mp.inputs['Scale'].default_value = (k, k, k); L(uv.outputs[0], mp.inputs[0]); L(mp.outputs[0], n.inputs[0]); return n
    col = tex('Color', False)
    if col:
        two = t.nodes.new('ShaderNodeMix'); two.data_type = 'RGBA'; two.blend_type = 'MULTIPLY'; q = [x for x in two.inputs if x.enabled]; q[0].default_value = 1; L(col.outputs[0], q[1]); q[2].default_value = (*c, 1); L([x for x in two.outputs if x.enabled][0], s[1])
        if info.get('alphaTest'): L(col.outputs[1], b.inputs['Alpha'])
    else: s[1].default_value = (*(c if tint else flat), 1)
    L(shade.outputs[0], s[2]); L([x for x in mul.outputs if x.enabled][0], b.inputs['Base Color'])
    orm = tex('ORM', True)
    if orm: sp = t.nodes.new('ShaderNodeSeparateColor'); L(orm.outputs[0], sp.inputs[0]); L(sp.outputs[1], b.inputs['Roughness']); L(sp.outputs[2], b.inputs['Metallic'])
    nm = tex('Normal', True)
    if nm: x = t.nodes.new('ShaderNodeNormalMap'); x.inputs['Strength'].default_value = info.get('normalScale', 1.); L(nm.outputs[0], x.inputs['Color']); L(x.outputs[0], b.inputs['Normal'])
    if info.get('emissive') or base.startswith('Glow'): b.inputs['Emission Color'].default_value = (*(c if tint else info.get('emissive', flat)), 1); b.inputs['Emission Strength'].default_value = 3.
    em = tex('Emissive', False) if info.get('emissive') and (tint or min(info['emissive']) == 1) else None # a picture of what glows has its own colors
    if em: L(em.outputs[0], b.inputs['Emission Color'])
    m.use_backface_culling = not info.get('doubleSided', False)
    return m

# ---------------------------------------------------------------- objects
def new(name, verts, faces, material=None, uvs=None):
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in verts], [], [tuple(f) for f in faces]); me.update()
    if uvs is not None: l = me.uv_layers.new(name='UVMap'); l.data.foreach_set('uv', np.asarray(uvs, np.float32).ravel())
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    if material: me.materials.append(mat(material))
    return o
def act(*objs):
    if bpy.context.object and bpy.context.object.mode != 'OBJECT': bpy.ops.object.mode_set(mode='OBJECT')
    for x in bpy.context.selected_objects: x.select_set(False)
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]; return objs[0]
def co(o): c = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get('co', c); return c.reshape(-1, 3).astype(float)
def nrm(o): c = np.empty(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get('normal', c); return c.reshape(-1, 3).astype(float)
def put(o, c): o.data.vertices.foreach_set('co', np.asarray(c, np.float32).ravel()); o.data.update(); return o
def place(o, at=(0, 0, 0), turn=(0, 0, 0), scale=1.):
    """Moves the points themselves: turn in degrees about x, y, z."""
    s = (scale,) * 3 if isinstance(scale, (int, float)) else scale
    o.data.transform(Matrix.Translation(at) @ Euler([math.radians(q) for q in turn]).to_matrix().to_4x4() @ Matrix.Diagonal((*s, 1))); o.data.update(); return o
def copy(o, at=(0, 0, 0), turn=(0, 0, 0), scale=1.):
    n = o.copy(); n.data = o.data.copy(); bpy.context.scene.collection.objects.link(n); return place(n, at, turn, scale)
def modify(o, kind, **k):
    m = o.modifiers.new(kind, kind)
    for a, b in k.items(): setattr(m, a, b)
    act(o); bpy.ops.object.modifier_apply(modifier=m.name); return o
def join(objs, name=None):
    o = act(*objs)
    if len(objs) > 1: bpy.ops.object.join()
    if name: o.name = o.data.name = name
    return o
def cut(o, by, keep=False):
    modify(o, 'BOOLEAN', operation='DIFFERENCE', object=by, solver='EXACT')
    if not keep: bpy.data.objects.remove(by)
    return o
def remesh(o, size): act(o); o.data.remesh_voxel_size = size; o.data.remesh_voxel_adaptivity = 0; bpy.ops.object.voxel_remesh(); return o
def decimate(o, triangles): o.data.calc_loop_triangles(); n = len(o.data.loop_triangles); return modify(o, 'DECIMATE', ratio=min(1., triangles / max(1, n)), use_collapse_triangulate=True) if n > triangles else o
def soften(o, angle=40): act(o); bpy.ops.object.shade_smooth_by_angle(angle=math.radians(angle)); return o
def grain_uv(o, along='z', shift=None):
    """Lays the texture on from the side that each face looks at, in meters, with v along the grain, somewhere else on each piece."""
    a = 'xyz'.index(along); s = shift or (rnd(0, 7), rnd(0, 7)); me = o.data; l = me.uv_layers.get('UVMap') or me.uv_layers.new(name='UVMap')
    for p in me.polygons:
        k = max(range(3), key=lambda q: abs(p.normal[q])); rest = [q for q in range(3) if q != k]
        if a in rest: v = a; u = [q for q in rest if q != a][0]
        else: u, v = rest
        for i in p.loop_indices: c = me.vertices[me.loops[i].vertex_index].co; l.data[i].uv = (c[u] + s[0] + .37 * k, c[v] + s[1])
    return o
def smart_uv(o, angle=66, meters=True):
    """Unwraps shapes that are not boxes. meters: one unit is one meter, for library materials; else packed into 0 to 1 for a texture of its own."""
    act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=.004)
    bpy.ops.object.mode_set(mode='OBJECT')
    if meters:
        me = o.data; l = me.uv_layers.active.data; ar = sum(p.area for p in me.polygons); ua = 0.
        for p in me.polygons: q = [l[i].uv for i in p.loop_indices]; ua += abs(sum(q[i - 1].x * q[i].y - q[i].x * q[i - 1].y for i in range(len(q)))) / 2
        k = math.sqrt(ar / max(ua, 1e-9))
        for d in l: d.uv = d.uv * k
    return o

# ---------------------------------------------------------------- pieces that look made by hand
def board(size, at=(0, 0, 0), turn=(0, 0, 0), mat='WoodOak', along='x', bevel=.008, wear=.004, cuts=2, name='board'):
    """A board, beam or block with rounded, slightly uneven edges. along: which way the grain runs."""
    w = [s / 2 for s in size]; v = [(x * w[0], y * w[1], z * w[2]) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    o = new(name, v, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], mat); a = 'xyz'.index(along)
    if cuts:
        bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if abs((e.verts[0].co - e.verts[1].co)[a]) > 1e-6], cuts=cuts, use_grid_fill=True); bm.to_mesh(o.data); bm.free()
    if wear: c = co(o); f = 2.2 / max(size[a], .3); q = c * f * 3 + rnd(0, 99); d = np.stack([noise(q, 1), noise(q, 2), noise(q, 3)], 1) * wear; d[:, a] *= .3; put(o, c + d)
    if bevel: modify(o, 'BEVEL', width=min(bevel, min(size) * .3), segments=1, limit_method='ANGLE', angle_limit=.6)
    grain_uv(o, along); soften(o, 35); return place(o, at, turn)
def lathe(profile, sides=24, at=(0, 0, 0), turn=(0, 0, 0), mat='Clay', wobble=0., name='lathe', angle=40):
    """Turns (radius, height) points around z; radius 0 closes it. UVs in meters around and along."""
    p = [(max(r, 0.), z) for r, z in profile]; V = []; F = []; U = []; ring = []; s = 0; run = []; big = max(r for r, _ in p); ph = rnd(0, 9)
    for i, (r, z) in enumerate(p):
        if i: s += math.hypot(r - p[i - 1][0], z - p[i - 1][1])
        run.append(s)
        if r < 1e-6: V.append((0, 0, z)); ring.append([len(V) - 1] * sides)
        else:
            ring.append([])
            for j in range(sides): a = j / sides * math.tau; q = r * (1 + wobble * math.sin(2 * a + ph + 1.3 * z / big)); V.append((q * math.cos(a), q * math.sin(a), z)); ring[-1].append(len(V) - 1)
    for i in range(len(p) - 1):
        for j in range(sides):
            k = (j + 1) % sides; q = [(ring[i][j], j, i), (ring[i][k], j + 1, i), (ring[i + 1][k], j + 1, i + 1), (ring[i + 1][j], j, i + 1)]; f = []
            for x in q:
                if all(x[0] != y[0] for y in f): f.append(x)
            if len(f) > 2: F.append([x[0] for x in f]); U += [(x[1] / sides * math.tau * big, run[x[2]]) for x in f]
    return place(soften(new(name, V, F, mat, U), angle), at, turn)
def tube(points, radii, sides=8, mat='Iron', name='tube', caps=True, closed=False, angle=60):
    """A round thing along a line: ropes, rails, branches, handles. radii: one for all, or one for each point."""
    P = [Vector(q) for q in points]; R = [radii] * len(P) if isinstance(radii, (int, float)) else radii; n = len(P); V = []; F = []; U = []; run = 0; u = None
    T = [((P[(i + 1) % n] - P[i - 1]) if closed else (P[min(i + 1, n - 1)] - P[max(i - 1, 0)])).normalized() for i in range(n)]; runs = []
    for i in range(n):
        if u is None: u = T[i].orthogonal().normalized()
        u = (u - T[i] * u.dot(T[i])).normalized(); w = T[i].cross(u); run += (P[i] - P[i - 1]).length if i else 0; runs.append(run)
        for j in range(sides): a = j / sides * math.tau; V.append(P[i] + (u * math.cos(a) + w * math.sin(a)) * R[i])
    for i in range(n if closed else n - 1):
        for j in range(sides):
            k = (j + 1) % sides; m = (i + 1) % n; F.append((i * sides + j, i * sides + k, m * sides + k, m * sides + j)); r = (R[i] + R[m]) / 2 * math.tau / sides; e = runs[m] if m else run + (P[0] - P[-1]).length
            U += [(j * r, runs[i]), ((j + 1) * r, runs[i]), ((j + 1) * r, e), (j * r, e)]
    if caps and not closed:
        F += [tuple(reversed(range(sides))), tuple(range((n - 1) * sides, n * sides))]
        for q in (range(sides - 1, -1, -1), range(sides)): U += [(math.cos(j / sides * math.tau) * R[0], math.sin(j / sides * math.tau) * R[0]) for j in q]
    return soften(new(name, V, F, mat, U), angle)
def curve(points, steps=8):
    """More points on a soft line through these."""
    P = [Vector(q) for q in points]; out = []
    for i in range(len(P) - 1):
        a, b, c, d = P[max(i - 1, 0)], P[i], P[i + 1], P[min(i + 2, len(P) - 1)]
        for s in range(steps): t = s / steps; out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [P[-1]]
def nail(at, out=(0, 0, 1), r=.012, mat='Iron'):
    o = lathe([(r, -.2 * r), (r, .1 * r), (.6 * r, .42 * r), (0, .5 * r)], 6, mat=mat, name='nail'); o.data.transform(Matrix.Translation(at) @ Vector((0, 0, 1)).rotation_difference(Vector(out)).to_matrix().to_4x4()); return o
def rock(size, seed, triangles=600, mat='RockGranite', detail=1., name='rock', flat=.0):
    """A broken stone of about this size (x, y, z), standing on z = 0. For large ones that are seen up close, sculpt and bake instead (see Boulder.py)."""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=6, radius=1); o = bpy.context.object; o.name = o.data.name = name; q = np.random.RandomState(seed); c = co(o); c *= 1 + .16 * fbm(c * 1.1 + seed, 3, seed)[:, None]
    for i in range(13):
        z = q.uniform(-.6, .95); f = i * 2.4 + q.uniform(-.4, .4); r = math.sqrt(1 - z * z); n = np.array([r * math.cos(f), r * math.sin(f), z]); d = np.max(c @ n) * q.uniform(.72, .93); c = c - n * (.015 * np.logaddexp(0, (c @ n - d) / .015))[:, None] * .97
    put(o, c); n = nrm(o); w = c + .16 * np.stack([fbm(c * 1.7 + k * 9, 3, 20 + k) for k in range(3)], 1); c = c + n * (.14 * chips(w * 1.6 + 3, 40 + seed) + .06 * detail * chips(w * 3.9 + 8, 60 + seed) + .02 * detail * fbm(c * 6, 4, 14))[:, None]
    c = (c - (c.max(0) + c.min(0)) / 2) / (c.max(0) - c.min(0)) * np.array(size); c[:, 2] -= c[:, 2].min() + flat * size[2]; put(o, c); decimate(o, triangles); o.data.materials.append(bpy.data.materials.get(mat) or globals()['mat'](mat)); smart_uv(o, 60); return soften(o, 38)

# ---------------------------------------------------------------- finishing
def shade(objs, rays=40, reach=.6, dirt=.0, ground=True, floor=.32):
    """Darkens corners and gaps, as vertex colors. dirt: how much the lowest 30 cm darken besides."""
    V = []; T = []
    for o in objs:
        b = len(V); o.data.calc_loop_triangles(); V += [o.matrix_world @ v.co for v in o.data.vertices]; T += [tuple(b + i for i in t.vertices) for t in o.data.loop_triangles]
    if ground: b = len(V); V += [Vector(q) for q in ((-50, -50, -.002), (50, -50, -.002), (50, 50, -.002), (-50, 50, -.002))]; T += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    tree = BVHTree.FromPolygons(V, T); g = (1 + 5 ** .5) / 2; D = [Vector((math.cos(math.tau * i / g) * math.sqrt(1 - z * z), math.sin(math.tau * i / g) * math.sqrt(1 - z * z), z)) for i in range(rays) for z in [1 - (i + .5) / rays]]
    for o in objs:
        me = o.data; r = o.matrix_world.to_3x3(); a = []
        for v in me.vertices:
            n = (r @ v.normal).normalized() if v.normal.length else Vector((0, 0, 1)); q = Vector((0, 0, 1)).rotation_difference(n); p = o.matrix_world @ v.co + n * .004; s = t = 0.
            for d in D: hit = tree.ray_cast(p, q @ d, reach); s += d.z * (1 if hit[0] is None else min(1, hit[3] / reach) ** .7); t += d.z
            x = floor + (1 - floor) * s / t; h = p.z; a.append(x * (1 - dirt * max(0, 1 - max(h, 0) / .3)))
        l = me.color_attributes.get('Color') or me.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); a = np.array(a, np.float32); l.data.foreach_set('color', np.stack([a, a, a, np.ones_like(a)], 1).ravel()); me.color_attributes.active_color = l
    return objs
def empty(name, at, parent=None):
    """A named place: 'fire', 'light', 'smoke', 'seat', 'grip' …"""
    o = bpy.data.objects.new(name, None); o.location = at; bpy.context.scene.collection.objects.link(o); o.parent = parent; return o
def pivot(o, at):
    """Turns around this point from now on: lids, doors, wheels."""
    d = Vector(at) - o.location; o.data.transform(Matrix.Translation(-d)); o.location = at; return o
def export(path, objs, shaded=True, **s):
    """Writes Assets/Models/<path>.glb without textures, the materials by name. Each object becomes a node; join() first what never moves or breaks apart."""
    if shaded: shade([o for o in objs if o.type == 'MESH'], **s)
    f = os.path.join(ASSETS, 'Models', *path.split('/')) + '.glb'; os.makedirs(os.path.dirname(f), exist_ok=True); act(*objs); ms = [m for o in objs if o.type == 'MESH' for m in o.data.materials if m]
    bpy.ops.export_scene.gltf(filepath=f, export_format='GLB', use_selection=True, export_image_format='NONE', export_materials='EXPORT', export_normals=True, export_tangents=False, export_vertex_color='ACTIVE', export_all_vertex_colors=False, export_active_vertex_color_when_no_material=True, export_apply=True, export_skins=s.get('skins', True), export_animations=False, export_yup=True)
    n = 0
    for o in objs:
        if o.type == 'MESH': o.data.calc_loop_triangles(); n += len(o.data.loop_triangles)
    print('##', path, n, 'triangles,', round(os.path.getsize(f) / 1024), 'KB,', ', '.join(sorted({m.name for m in ms})), flush=True); return f

# ---------------------------------------------------------------- pictures
def studio(px=600, samples=24, sun=4.2, sky=.6, ground=True):
    s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.device = 'CPU'; s.render.threads_mode = 'FIXED'; s.render.threads = int(os.environ.get('THREADS', '3')); s.cycles.samples = samples; s.cycles.transparent_max_bounces = 64; s.cycles.use_denoising = True; s.render.resolution_x = s.render.resolution_y = px; s.view_settings.view_transform = 'AgX'
    W = bpy.data.worlds.new('w'); s.world = W; W.use_nodes = True; t = W.node_tree; t.nodes.clear(); n = t.nodes.new; bg = n('ShaderNodeBackground'); bg.inputs[0].default_value = (.62, .72, .9, 1); bg.inputs[1].default_value = sky; cam = n('ShaderNodeBackground'); cam.inputs[0].default_value = (.32, .32, .32, 1); lp = n('ShaderNodeLightPath'); mx = n('ShaderNodeMixShader'); ou = n('ShaderNodeOutputWorld')
    L = t.links.new; L(lp.outputs['Is Camera Ray'], mx.inputs[0]); L(bg.outputs[0], mx.inputs[1]); L(cam.outputs[0], mx.inputs[2]); L(mx.outputs[0], ou.inputs[0])
    if ground: bpy.ops.mesh.primitive_plane_add(size=400, location=(0, 0, -.003)); bpy.context.object.name = 'studio'; m = bpy.data.materials.new('studio'); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (.2, .2, .2, 1); b.inputs['Roughness'].default_value = 1; bpy.context.object.data.materials.append(m)
    l = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN')); s.collection.objects.link(l); l.data.energy = sun; l.data.angle = .03; l.data.color = (1, .93, .82); c = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); s.collection.objects.link(c); s.camera = c; c.data.lens = 85; return c, l
def look(c, l, lo, hi, out, turn=-35, tilt=18, close=1.):
    """A picture of everything between two corners. turn 0: from the front (-y)."""
    lo, hi = Vector(lo), Vector(hi); y, p = math.radians(turn), math.radians(tilt); d = Vector((math.sin(y) * math.cos(p), -math.cos(y) * math.cos(p), math.sin(p))); r = (hi - lo).length / 2; mid = (lo + hi) / 2
    c.location = mid + d * r / math.tan(c.data.angle / 2) * 1.04 / close; c.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler(); l.rotation_euler = (c.rotation_euler.to_matrix() @ Vector((-.9, .72, .28))).to_track_quat('Z', 'Y').to_euler(); bpy.context.scene.render.filepath = os.path.abspath(out); bpy.ops.render.render(write_still=True)
