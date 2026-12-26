"""Pictures of materials: bl.sh Swatches.py out.png [px=260] [flat=1] WoodOak Stone* …
Each on a ball and on a wall of 3 x 3 m; flat=1: the plain pictures, 2 x 2, to look for seams; flat=normal, flat=orm. Tintable ones get a color."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import glob, OpenImageIO as oiio
opt = dict(a.split('=') for a in ARGS[1:] if '=' in a); names = []; lib = os.path.join(ASSETS, 'Materials'); px = int(opt.get('px', 260))
for a in ARGS[1:]:
    if '=' not in a: names += sorted(os.path.basename(f) for f in glob.glob(os.path.join(lib, a)) if os.path.exists(os.path.join(f, 'material.json')))
n = len(names); cols = int(opt.get('cols', max(1, math.ceil(math.sqrt(n * (1.5 if 'flat' in opt else .9)))))); rows = math.ceil(n / cols)
if 'flat' in opt:
    sheet = np.full((rows * (px + 6), cols * (px + 6), 3), 128, np.uint8); kind = {'normal': 'Normal', 'orm': 'ORM', 'heat': 'Emissive'}.get(opt['flat'], 'Color'); tiles = int(opt.get('tiles', 2))
    for i, m in enumerate(names):
        f = [f for e in ('.jpg', '.png') if os.path.exists(f := os.path.join(lib, m, kind + e))]
        if not f: continue
        b = oiio.ImageBuf(f[0]); q = max(1, px // tiles); s = oiio.ImageBufAlgo.resize(b, roi=oiio.ROI(0, q, 0, q, 0, 1, 0, 3)).get_pixels(oiio.UINT8)[..., :3]; s = np.tile(s, (tiles, tiles, 1)); y, x = i // cols * (px + 6), i % cols * (px + 6); sheet[y:y + s.shape[0], x:x + s.shape[1]] = s
    s = oiio.ImageSpec(sheet.shape[1], sheet.shape[0], 3, 'uint8'); o = oiio.ImageOutput.create(ARGS[0]); o.open(ARGS[0], s); o.write_image(sheet); o.close()
else:
    reset(); c, l = studio(100, int(opt.get('samples', 24)), ground=False, sky=.7); size = float(opt.get('wall', 3)); tints = ['coat', 'main', 'accent', 'trim', 'skin']
    for i, m in enumerate(names):
        x, z = i % cols * 4.7, -(i // cols) * 3.2; info = json.load(open(os.path.join(lib, m, 'material.json'))); q = m + ('@' + opt.get('tint', tints[i % len(tints)]) if info.get('tintable') else ''); s = size
        w = new('wall', [(x, 0, z), (x + 3, 0, z), (x + 3, 0, z + 3), (x, 0, z + 3)], [(0, 1, 2, 3)], q, [(0, 0), (s, 0), (s, s), (0, s)]); r = .8; k = size / 3
        b = lathe([(r * math.sin(a / 24 * math.pi), -r * math.cos(a / 24 * math.pi)) for a in range(25)], 48, at=(x + 3.0 + r * .62, -r, z + 1.5), mat=q)
        for d in b.data.uv_layers.active.data: d.uv = d.uv * k
    for o in bpy.data.objects: # no shadows from the balls, and white where models have their soft shadows
        if o.type == 'MESH': o.visible_shadow = False; a = o.data.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); a.data.foreach_set('color', [1.] * (4 * len(o.data.vertices)))
    W, H = cols * 4.7, rows * 3.2; s = bpy.context.scene; s.render.resolution_x = int(cols * px * 1.47); s.render.resolution_y = rows * px; c.data.type = 'ORTHO'; c.data.ortho_scale = max(W, H); c.location = (W / 2 - .05, -30, H / 2 - (rows - 1) * 3.2 - .1); c.rotation_euler = (math.pi / 2, 0, 0)
    l.rotation_euler = Vector((-.75, -.55, .6)).to_track_quat('Z', 'Y').to_euler(); s.render.filepath = os.path.abspath(ARGS[0]); bpy.ops.render.render(write_still=True)
print('##', cols, 'in a row:', ', '.join(names))
