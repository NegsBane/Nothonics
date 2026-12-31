"""Pictures of finished arms, as they are held: bl.sh Arms_show.py out.png [px=420] [turns=-60] Longsword KiteShield … Weapons stand on their
grip, bows and shields as they are carried. turns=0 looks at the flat side of a weapon, and at the front of a shield (180: its back)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import glob, tempfile
opt = dict(a.split('=') for a in ARGS[1:] if '=' in a); names = [a for a in ARGS[1:] if '=' not in a]; px = int(opt.get('px', 420)); turns = [float(t) for t in opt.get('turns', '-25').split(',')]; tiles = []; tmp = tempfile.mkdtemp()
files = [f for n in names for f in sorted(glob.glob(os.path.join(ASSETS, 'Models', 'Arms', n + '_1.glb')))]
for f in files:
    reset(); n = os.path.basename(f)[:-6]; bpy.ops.import_scene.gltf(filepath=f); objs = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.name.startswith('Icosphere')]; bpy.context.view_layer.update()
    old = {s.material.name: s.material for o in objs for s in o.material_slots if s.material}; was = {m.as_pointer(): k.split('.')[0] for k, m in old.items()}
    for k, m in old.items(): m.name = '_' + k
    shield = any(w in n for w in ('Shield', 'Buckler', 'Pavise', 'Scutum', 'Targe', 'Aspis', 'Hoplon', 'Adarga'))
    for o in objs:
        for s in o.material_slots:
            if s.material: s.material = mat(was[s.material.as_pointer()])
        o.matrix_world = (Matrix.Rotation(math.pi, 4, 'Z') if shield else Matrix.Rotation(math.pi / 2, 4, 'Z') @ Matrix.Rotation(math.pi / 2, 4, 'X')) @ o.matrix_world
    bpy.context.view_layer.update(); P = np.array([o.matrix_world @ Vector(q) for o in objs for q in o.bound_box]); c, l = studio(px, int(opt.get('samples', 20)), ground=False)
    for t in turns: p = os.path.join(tmp, f'{len(tiles)}.png'); look(c, l, P.min(0), P.max(0), p, t, float(opt.get('tilt', 10)), float(opt.get('close', .98))); tiles.append(p)
cols = min(len(tiles), int(opt.get('cols', max(1, math.ceil(math.sqrt(len(tiles) * 1.6)))))); rows = math.ceil(len(tiles) / cols); sheet = np.full((rows * px, cols * px, 4), .5, np.float32); sheet[..., 3] = 1
for i, p in enumerate(tiles): im = bpy.data.images.load(p); a = np.empty(px * px * 4, np.float32); im.pixels.foreach_get(a); r = rows - 1 - i // cols; sheet[r * px:(r + 1) * px, (i % cols) * px:(i % cols + 1) * px] = a.reshape(px, px, 4)
o = bpy.data.images.new('sheet', cols * px, rows * px); o.pixels.foreach_set(sheet.ravel()); o.filepath_raw = os.path.abspath(ARGS[0]); o.file_format = 'PNG'; o.save(); print('##', len(tiles), 'pictures:', ', '.join(os.path.basename(f)[:-6] for f in files))
