"""Pictures of dressed people: bl.sh PeopleShots.py out.png [px=400] [turns=145] [pose=rest,bind,step] [z=0,1.85] BodyM_1+HeadM_1+... BodyF_1+...
A node is left out with a minus: BodyM_1-BodyFeet. tint words of the kit can be given as main=.5,.1,.1."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleKit import *
import tempfile
POSES = {'bind': {}, 'rest': REST,
         'step': {'thigh.r': (55, D(LEG) - 3, 0), 'knee.r': (-35, 0, 0), 'thigh.l': (-32, -D(LEG) + 3, 0), 'knee.l': (-30, 0, 0), 'shoulder.r': (-35, D(ARM) - 14, 0), 'elbow.r': (90, 0, 0), 'shoulder.l': (40, -D(ARM) + 10, 0), 'elbow.l': (90, 0, 0), 'spine': (0, 0, 8), 'chest': (0, 0, 10)},
         'crouch': {'at': (0, -.38, -.1), 'hips': (-25, 0, 0), 'thigh.r': (105, D(LEG) - 14, 0), 'knee.r': (-120, 0, 0), 'ankle.r': (38, 0, 0), 'thigh.l': (105, -D(LEG) + 14, 0), 'knee.l': (-120, 0, 0), 'ankle.l': (38, 0, 0), 'shoulder.r': (60, D(ARM) - 5, 0), 'shoulder.l': (60, -D(ARM) + 5, 0), 'elbow.r': (60, 0, 0), 'elbow.l': (60, 0, 0)}}
def load(what, tints=None):
    """Puts a person together from files; returns its meshes on one armature."""
    out = []; arm = None; f = os.path.join(ASSETS, 'Models', 'People', 'Parts.json'); info = json.load(open(f)) if os.path.exists(f) else {}; hidden = {h for p in what.split('+') for h in info.get(p.split('-')[0], {}).get('hides', [])}
    for part in what.split('+'):
        n, *less = part.split('-'); less = less + [h for h in hidden if n.startswith('Body')]; f = os.path.join(ASSETS, 'Models', *( n if '/' in n else 'People/' + n).split('/')) + '.glb'; before = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f); q = [o for o in bpy.data.objects if o not in before]; a = next((o for o in q if o.type == 'ARMATURE'), None)
        if arm is None: arm = a; arm.name = 'Armature'
        for o in q:
            for s in o.material_slots if o.type == 'MESH' else []: s.material.name = '_' + s.material.name.split('.')[0].lstrip('_')
        for o in q:
            if o.type != 'MESH' or o.name.startswith('Icosphere') or any(o.name.split('.')[0] == l for l in less):
                if o.type != 'ARMATURE': bpy.data.objects.remove(o)
                continue
            for s in o.material_slots: k = s.material.name.split('.')[0].lstrip('_'); s.material.name = '_' + k; s.material = mat(k)
            for m in o.modifiers:
                if m.type == 'ARMATURE': m.object = arm
            o.parent = arm; out.append(o)
    return arm, out
def sheet(tiles, px, cols, out):
    rows = math.ceil(len(tiles) / cols); S = np.full((rows * px[1], cols * px[0], 4), .5, np.float32)
    for i, p in enumerate(tiles): im = bpy.data.images.load(p); a = np.empty(px[0] * px[1] * 4, np.float32); im.pixels.foreach_get(a); r = rows - 1 - i // cols; S[r * px[1]:(r + 1) * px[1], (i % cols) * px[0]:(i % cols + 1) * px[0]] = a.reshape(px[1], px[0], 4)
    o = bpy.data.images.new('sheet', cols * px[0], rows * px[1]); o.pixels.foreach_set(S.ravel()); o.filepath_raw = os.path.abspath(out); o.file_format = 'PNG'; o.save()
def tiles(people, px=(300, 560), turns=(145,), poses=('rest',), z=(0, 1.86), wide=.55, samples=16, tilt=6, tints=None):
    out = []; tmp = tempfile.mkdtemp()
    for i, w in enumerate(people):
        reset(); T = dict(TINTS); TINTS.update((tints or [{}] * len(people))[i]); arm, ms = load(w); c, l = studio(max(px), samples); s = bpy.context.scene; s.render.resolution_x, s.render.resolution_y = px; c.data.sensor_fit = 'VERTICAL'; c.data.lens = 100
        l2 = bpy.data.objects.new('fill', bpy.data.lights.new('fill', 'SUN')); s.collection.objects.link(l2); l2.data.energy = .9; l2.data.angle = 1.2; l2.data.color = (.8, .88, 1)
        for p in poses:
            pose(POSES[p], arm)
            for t in turns:
                f = os.path.join(tmp, f'{len(out)}.png'); y, q = math.radians(t), math.radians(tilt); d = Vector((math.sin(y) * math.cos(q), -math.cos(y) * math.cos(q), math.sin(q))); mid = Vector((0, 0 if p != 'crouch' else 0, (z[0] + z[1]) / 2)); h = (z[1] - z[0]) / 2
                c.location = mid + d * h / math.tan(c.data.angle_y / 2) * 1.05; c.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler(); l.rotation_euler = (c.rotation_euler.to_matrix() @ Vector((-.8, .75, .55))).to_track_quat('Z', 'Y').to_euler(); l2.rotation_euler = (c.rotation_euler.to_matrix() @ Vector((.9, .1, .5))).to_track_quat('Z', 'Y').to_euler(); s.render.filepath = f; bpy.ops.render.render(write_still=True); out.append(f)
        TINTS.clear(); TINTS.update(T)
    return out
if __name__ == '__main__':
    opt = dict(a.split('=') for a in ARGS[1:] if '=' in a); names = [a for a in ARGS[1:] if '=' not in a]; px = tuple(int(x) for x in opt.get('px', '300,560').split(',')); turns = [float(t) for t in opt.get('turns', '145').split(',')]; poses = opt.get('pose', 'rest').split(',')
    import glob
    full = []
    for n in names: full += [os.path.basename(f)[:-4] for f in sorted(glob.glob(os.path.join(ASSETS, 'Models', 'People', n + '.glb')))] if '*' in n else [n]
    t = tiles(full, px, turns, poses, tuple(float(x) for x in opt.get('z', '0,1.86').split(',')), samples=int(opt.get('samples', 16)), tilt=float(opt.get('tilt', 6))); sheet(t, px, min(len(t), int(opt.get('cols', 8))), ARGS[0]); print('##', len(t), 'pictures')
