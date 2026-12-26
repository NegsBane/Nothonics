"""Pictures of finished files, side by side: bl.sh shots.py out.png [px=420] [turns=-35] [close=1] Furniture/Table_1 Furniture/Table_2 …
turns=-35,145 shows each from two sides. A name with * takes all that fit. Look at every model like this before you call it done."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import glob, tempfile
opt = dict(a.split('=') for a in ARGS[1:] if '=' in a); names = [a for a in ARGS[1:] if '=' not in a]; px = int(opt.get('px', 420)); turns = [float(t) for t in opt.get('turns', '-35').split(',')]; files = []
for n in names: files += sorted(glob.glob(os.path.join(ASSETS, 'Models', n + '.glb')))
tiles = []; tmp = tempfile.mkdtemp()
for f in files:
    reset(); bpy.ops.import_scene.gltf(filepath=f); objs = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.name.startswith('Icosphere')]; bpy.context.view_layer.update()
    old = {s.material.name: s.material for o in objs for s in o.material_slots if s.material}; names_ = {m.as_pointer(): n.split('.')[0] for n, m in old.items()} # several parts may share one
    for n, m in old.items(): m.name = '_' + n
    for o in objs:
        for s in o.material_slots:
            if s.material: s.material = mat(names_[s.material.as_pointer()])
    P = np.array([o.matrix_world @ Vector(q) for o in objs for q in o.bound_box]); c, l = studio(px, int(opt.get('samples', 20)))
    for t in turns: p = os.path.join(tmp, f'{len(tiles)}.png'); look(c, l, P.min(0), P.max(0), p, t, float(opt.get('tilt', 18)), float(opt.get('close', 1))); tiles.append(p)
cols = min(len(tiles), int(opt.get('cols', max(1, math.ceil(math.sqrt(len(tiles) * 1.4)))))); rows = math.ceil(len(tiles) / cols); sheet = np.full((rows * px, cols * px, 4), .5, np.float32); sheet[..., 3] = 1
for i, p in enumerate(tiles): im = bpy.data.images.load(p); a = np.empty(px * px * 4, np.float32); im.pixels.foreach_get(a); r = rows - 1 - i // cols; sheet[r * px:(r + 1) * px, (i % cols) * px:(i % cols + 1) * px] = a.reshape(px, px, 4)
o = bpy.data.images.new('sheet', cols * px, rows * px); o.pixels.foreach_set(sheet.ravel()); o.filepath_raw = os.path.abspath(ARGS[0]); o.file_format = 'PNG'; o.save(); print('##', len(tiles), 'pictures:', ', '.join(os.path.basename(f)[:-4] for f in files))
