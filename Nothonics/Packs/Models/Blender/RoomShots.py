"""Pictures of rooms with furniture in them: bl.sh RoomShots.py out.png [px=500] [cols=3] Buildings/Barn_1 cut=0 cut=1 eye=x,y,z,turn[,tilt] …
cut=1 looks from above onto floor 1, without what is over it. eye stands at x, y on the height z (the floor) and looks to turn (0 is the front, -y; 90 to +x). out=-35 is the outside.
As in the engine, faces that look away are not seen."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import glob, tempfile
TINTS.update(main=(.09, .12, .17), accent=(.20, .06, .04), trim=(.34, .27, .15)) # muted, like a game would choose for a room
o = dict(px='500', cols='3', samples='24'); jobs = []; name = None
for a in ARGS[1:]:
    k, q, v = a.partition('=')
    if not q: name = a
    elif k in o: o[k] = v
    else: jobs.append((name, k, v))
px = int(o['px']); tmp = tempfile.mkdtemp(); tiles = []; last = None; lib = {}
def thin(m): # what looks away is not there
    if not m.use_backface_culling or m.name.endswith('!'): return m
    t = m.node_tree; out = next(n for n in t.nodes if n.type == 'OUTPUT_MATERIAL'); b = out.inputs[0].links[0].from_socket; g = t.nodes.new('ShaderNodeNewGeometry'); c = t.nodes.new('ShaderNodeBsdfTransparent'); x = t.nodes.new('ShaderNodeMixShader'); t.links.new(g.outputs['Backfacing'], x.inputs[0]); t.links.new(b, x.inputs[1]); t.links.new(c.outputs[0], x.inputs[2]); t.links.new(x.outputs[0], out.inputs[0]); m['thin'] = 1; return m
def load(f):
    was = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f); new = [q for q in bpy.data.objects if q not in was]; old = {s.material.name: s.material for q in new for s in q.material_slots if s.material}; names = {}
    for n, m in old.items():
        if not m.get('ok'): names[m.as_pointer()] = n.split('.')[0]; m.name = '_old'
    for q in new:
        for s in q.material_slots:
            n = names.get(s.material.as_pointer()) if s.material else None
            if n: m = mat(n); m.get('thin') or thin(m); m['ok'] = 1; s.material = m
    return [q for q in new if not q.name.startswith('Icosphere')]
for name, k, v in jobs:
    if name != last:
        reset(); last = name; lib = {}; f = os.path.join(ASSETS, 'Models', name); out = load(f + '.glb'); ins = load(f + '_inside.glb') if os.path.exists(f + '_inside.glb') else []; bpy.context.view_layer.update(); things = []
        for q in ins:
            if q.type == 'EMPTY' and q.name.startswith('put_'):
                kind = q.name[4:].split('.')[0]; F = sorted(f for g in ('Furniture', 'Works', 'Breakables') for f in glob.glob(os.path.join(ASSETS, 'Models', g, kind + '_*.glb')) if f[:-4].rsplit('_', 1)[1].isdigit()); f_ = F[(len(things) * 7 + len(name)) % len(F)]
                if f_ not in lib: lib[f_] = load(f_); [setattr(x, 'hide_render', True) for x in lib[f_]]
                bpy.context.view_layer.update()
                for x in lib[f_]:
                    if x.type != 'MESH': continue
                    y = x.copy(); bpy.context.scene.collection.objects.link(y); y.parent = None; y.hide_render = False; y.matrix_world = q.matrix_world @ x.matrix_world; things.append((y, q.matrix_world.translation.z))
        c, l = studio(px, int(o['samples']), ground=True); lamps = []
        for q in ins + out:
            if q.type == 'EMPTY' and q.name.split('.')[0] in ('light', 'fire'): d = bpy.data.objects.new('lamp', bpy.data.lights.new('lamp', 'POINT')); d.data.energy = 25; d.data.use_shadow = False; d.data.color = (1, .72, .42); d.data.shadow_soft_size = .1; d.location = q.matrix_world.translation; bpy.context.scene.collection.objects.link(d); lamps.append(d)
        fill = bpy.data.objects.new('fill', bpy.data.lights.new('fill', 'SUN')); fill.data.use_shadow = False; fill.data.energy = 1.; fill.rotation_euler = (.5, .4, 0); bpy.context.scene.collection.objects.link(fill); near = bpy.data.objects.new('near', bpy.data.lights.new('near', 'POINT')); near.data.use_shadow = False; near.data.energy = 60; near.data.shadow_soft_size = .5; bpy.context.scene.collection.objects.link(near)
        P = np.array([q.matrix_world @ Vector(b) for q in out if q.type == 'MESH' for b in q.bound_box]); Z = sorted((q.location.z, int(q.name[5:].split('.')[0])) for q in ins if q.type == 'MESH' and q.name.startswith('floor'))
    p = os.path.join(tmp, f'{len(tiles)}.png'); tiles.append(p); show = lambda A, on: [setattr(q, 'hide_render', not on) for q in A]; fill.hide_render = k == 'out'; near.hide_render = k != 'eye'
    if k == 'out': show(ins, True); show(out, True); [setattr(q, 'visible_shadow', True) or setattr(q, 'visible_diffuse', True) for q in out]; show([t for t, _ in things], True); c.data.lens = 85; look(c, l, P.min(0), P.max(0), p, float(v), 14)
    if k == 'cut':
        n = int(v); up = next((z for z, m in Z if m == n + 1), 1e9); show(out, False); [setattr(q, 'hide_render', int(q.name[5:].split('.')[0]) > n) for q in ins if q.type == 'MESH' and q.name.startswith('floor')]; [setattr(t, 'hide_render', z > up - .1) for t, z in things]; z0 = next(z for z, m in Z if m == n)
        lo, hi = P.min(0), P.max(0); B = [q for q in ins if q.type == 'MESH' and q.name.startswith(f'floor{n}')]; E = np.array([q.matrix_world @ Vector(b) for q in B for b in q.bound_box]); c.data.lens = 60; look(c, l, (E[:, 0].min(), E[:, 1].min(), z0), (E[:, 0].max(), E[:, 1].max(), z0 + 1.2), p, -25, 58, 1.05)
    if k == 'eye':
        x, y, z, a, *t = [float(q) for q in v.split(',')]; show(ins, True); show(out, True); show([q for q, _ in things], True); [setattr(q, 'visible_shadow', False) or setattr(q, 'visible_diffuse', False) for q in out if q.type == 'MESH']; c.data.lens = 20; c.location = (x, y, z + 1.6); near.location = (x, y, z + 1.9); a = math.radians(a); t = math.radians(t[0] if t else -6); d = Vector((math.sin(a) * math.cos(t), -math.cos(a) * math.cos(t), math.sin(t))); c.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler(); l.rotation_euler = Vector((.5, -.5, 1)).to_track_quat('Z', 'Y').to_euler(); s = bpy.context.scene; s.render.filepath = p; bpy.ops.render.render(write_still=True)
cols = min(len(tiles), int(o['cols'])); rows = math.ceil(len(tiles) / cols); S = np.full((rows * px, cols * px, 4), .5, np.float32); S[..., 3] = 1
for i, p in enumerate(tiles): im = bpy.data.images.load(p); a = np.empty(px * px * 4, np.float32); im.pixels.foreach_get(a); r = rows - 1 - i // cols; S[r * px:(r + 1) * px, (i % cols) * px:(i % cols + 1) * px] = a.reshape(px, px, 4)
i = bpy.data.images.new('sheet', cols * px, rows * px); i.pixels.foreach_set(S.ravel()); i.filepath_raw = os.path.abspath(ARGS[0]); i.file_format = 'PNG'; i.save(); print('##', len(tiles), 'pictures')
