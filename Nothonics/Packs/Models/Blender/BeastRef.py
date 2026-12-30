"""Working from pictures of an animal. A "sheet" is one picture with six views of the animal on white: top, front, back, bottom,
left and right. This cuts a sheet into its views, finds their outlines, lays them beside pictures of a model, and takes colors.

    bash bl.sh BeastRef.py cut bear out.png                      # the views as they were found, in the order of LAYOUT: look first
    bash bl.sh BeastRef.py grid bear right out.png [box=.9,.5,1.35,1 step=.02]   # one view (or a part of it, larger) under a grid, to read places off it
    bash bl.sh BeastRef.py measure bear [right]                  # the outline of a side view in numbers
    bash bl.sh BeastRef.py compare bear Beasts/Bear_1 out.png [views=right,front,top] [px=420] [coat=7a5a3c]
    bash bl.sh BeastRef.py color bear right .9,.6 1.2,.75        # the color at places of a view
    bash bl.sh BeastRef.py where bear Beasts/Bear_1 right 1.22,.78   # where places of a view lie in the model, in meters
    bash bl.sh BeastRef.py head bear Beasts/Bear_1 out.png front=.05,.6,.6,1 side=.95,.55,1.34,1 [coat=8b6750]   # the head alone, large, beside the sheet's

The sheets are in the folder that the environment variable SHEETS names, or in Sheets/ beside this file, or in C:/Temp/Model Images.

Places in a view ("grid places") are (u, v): v up from the lowest point of the animal, u to the right from its leftmost point, both
in parts of its height in that view. So (1.2, .75) is three quarters up and 1.2 heights from the left end. top and bottom views are
turned so that the head is up; their unit is the length of the animal.

In a script:  import BeastRef as R;  v = R.view('bear', 'right');  v.rgb, v.mask, v.at(u, v) …;  R.compare('bear', 'Beasts/Bear_1', 'out.png')
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import glob, struct

SHEETS = os.environ.get('SHEETS') or next((d for d in (os.path.join(HERE, 'Sheets'), 'C:/Temp/Model Images') if os.path.isdir(d)), os.path.join(HERE, 'Sheets'))
# Which view is where on a sheet, in reading order: rows from the top, each from the left. A side view is named after the side of
# the animal that is seen: in 'right' it looks to the right. ':90' turns a view by so many degrees to the left (90, 180, 270), so
# that the head of a top or bottom view is up, ':mirror' turns it around. '-' skips a blob that is no view. Add your sheet here if it is not laid out as most.
USUAL = 'top:180 front right back bottom:180 left'
LAYOUT = {'bear': 'top:180 front right back bottom:180 left', 'horse': 'top:270 front back bottom:270 left right'}
LAYOUT.update({k: 'top:270 front back bottom:270 left right' for k in ('stag', 'cow', 'pig', 'pony', 'centaur')}, boar='top:180 front right back bottom left', bull='front back top:270 left right bottom:270', mule='front left back right top bottom', peryton='front left back right top bottom') # what has hooves
LAYOUT.update({k: 'top:270 front back bottom:270 left right' for k in ('croc', 'drake', 'hydra')}, lizard='front right:mirror back left:mirror top:270 bottom:270', dragon='top front back bottom left right') # what has scales
LAYOUT.update({k: 'top:270 front back bottom:270 left right' for k in ('elephant', 'rhino', 'rat', 'hare', 'jackalope', 'porcupine', 'seal')}, mammoth='front right back left top:270 bottom:270', ape='top:180 front right back bottom left', tortoise='top front back bottom left right', toad='top:180 front back bottom left right') # tuskers, rodents and the rest
LAYOUT.update({k: 'top:270 front back bottom:270 left right' for k in ('sheep', 'goat')}, mammoth='front right:mirror back left top:270 bottom:270') # both side views of the mammoth look to the left: one is turned around (AnimalsHerd.py)
LAYOUT.update({k: 'top:270 front back bottom:270 left right' for k in ('sabrecat', 'griffin', 'sphinx', 'lamassu', 'chimera')}, lion='front right back left top:270 bottom:270', cat='front back top:270 left right bottom:270', lynx='front right back left top:270 bottom', manitcore='front right back left top:270 bottom:90') # cats and what has a lion's body (AnimalsCats.py)
LAYOUT.update({k: 'top:270 front back bottom:270 left right' for k in ('wolf', 'dog', 'fox', 'hellhound', 'cerberus', 'kitsune')}) # dogs (AnimalsDogs.py)
# What of a view is the animal, (u0, v0, u1, v1) in grid places of the whole view: a tail that lies about on the ground is built apart and left out here.
CROP = {'rat': dict(right=(.565, .063, 9, 9), left=(-9, .063, 1.915, 9), front=(0, 0, .83, 9), back=(0, .12, .745, 9), top=(0, .215, 9, 9), bottom=(0, .215, 9, 9)), 'kitsune': dict(right=(.55, 0, 9, 9), left=(-9, 0, 1.18, 9), front=(.362, 0, .718, 9), back=(.38, 0, .72, 9), top=(.185, .325, .44, 9))}
SIDE = {'right': (1, 0, 0), 'left': (-1, 0, 0), 'front': (0, 1, 0), 'back': (0, -1, 0), 'top': (0, 0, 1), 'bottom': (0, 0, -1), 'three': (.62, .74, .26)} # where the camera stands; three: three quarters from the front, for heads

# ---------------------------------------------------------------- pictures as arrays: rows from the top, colors 0..1 as in the file (sRGB)
def read_image(f):
    im = bpy.data.images.load(f, check_existing=False); w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(h, w, 4)[::-1, :, :3].copy()
def write_image(f, a):
    a = np.clip(np.asarray(a, np.float32), 0, 1); h, w = a.shape[:2]; b = np.ones((h, w, 4), np.float32); b[..., :a.shape[2]] = a; o = bpy.data.images.new('out', w, h, alpha=a.shape[2] == 4); o.pixels.foreach_set(b[::-1].ravel())
    o.filepath_raw = os.path.abspath(f); o.file_format = 'PNG'; o.save(); bpy.data.images.remove(o)
def linear(c): c = np.asarray(c, float); return np.where(c < .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
def srgb(c): c = np.asarray(c, float); return np.where(c < .0031308, c * 12.92, 1.055 * np.maximum(c, 0) ** (1 / 2.4) - .055)
def grow_mask(m, r):
    """Wider by r points (narrower if r < 0)."""
    if r < 0: return ~grow_mask(~m, -r)
    o = m.copy()
    for _ in range(r): p = np.pad(o, 1); o = p[1:-1, 1:-1] | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    return o
def resize(a, h, w):
    """Any picture or mask to h x w, soft."""
    H, W = a.shape[:2]; y = (np.arange(h) + .5) * H / h - .5; x = (np.arange(w) + .5) * W / w - .5; y0 = np.clip(np.floor(y).astype(int), 0, H - 1); x0 = np.clip(np.floor(x).astype(int), 0, W - 1); y1 = np.minimum(y0 + 1, H - 1); x1 = np.minimum(x0 + 1, W - 1)
    fy = np.clip(y - y0, 0, 1)[:, None]; fx = np.clip(x - x0, 0, 1)[None, :]; b = a.astype(np.float32)
    if b.ndim == 3: fy, fx = fy[..., None], fx[..., None]
    r = (b[y0][:, x0] * (1 - fx) + b[y0][:, x1] * fx) * (1 - fy) + (b[y1][:, x0] * (1 - fx) + b[y1][:, x1] * fx) * fy; return r > .5 if a.dtype == bool else r
def blobs(m, step):
    """Pieces of a mask that hang together, largest first: (count, y0, y1, x0, x1, mask of the piece), looked at every step-th point."""
    h, w = m.shape; H, W = h // step, w // step; s = m[:H * step, :W * step].reshape(H, step, W, step).any((1, 3)); lab = np.zeros((H, W), int); out = []; n = 0
    for y, x in zip(*np.nonzero(s)):
        if lab[y, x]: continue
        n += 1; lab[y, x] = n; st = [(y, x)]; q = []
        while st:
            a, b = st.pop(); q.append((a, b))
            for c, d in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                if 0 <= c < H and 0 <= d < W and s[c, d] and not lab[c, d]: lab[c, d] = n; st.append((c, d))
        q = np.array(q); out.append((len(q), q[:, 0].min() * step, (q[:, 0].max() + 1) * step, q[:, 1].min() * step, (q[:, 1].max() + 1) * step, n))
    out.sort(reverse=True); big = np.repeat(np.repeat(lab, step, 0), step, 1); return [(c, y0, y1, x0, x1, np.pad(big == n, ((0, h - H * step), (0, w - W * step)))) for c, y0, y1, x0, x1, n in out]

# ---------------------------------------------------------------- a sheet and its views
class View:
    """One view of a sheet, cut close around the animal. rgb: its picture; mask: where the animal is; unit: its height in points
    (its length, for top and bottom)."""
    def __init__(s, name, rgb, mask): s.name = name; s.rgb = rgb; s.mask = mask; s.h, s.w = mask.shape; s.unit = s.h
    def at(s, u, v):
        """The point (row, column) of a grid place."""
        return s.h - 1 - v * s.unit, u * s.unit
    def color(s, u, v, r=.02):
        """The color around a grid place, as the file has it (sRGB), only where the animal is."""
        y, x = s.at(u, v); R = max(1, int(r * s.unit)); Y, X = np.mgrid[0:s.h, 0:s.w]; m = ((Y - y) ** 2 + (X - x) ** 2 <= R * R) & s.mask
        return s.rgb[m].mean(0) if m.any() else np.zeros(3)
    def profile(s, n=24):
        """At n places from left to right: (u, v of the upper outline, v of the lower outline, how many separate pieces the column
        cuts: 2 where two legs are seen)."""
        out = []
        for i in range(n):
            x = int((i + .5) * s.w / n); c = s.mask[:, max(0, x - 1):x + 2].any(1); y = np.nonzero(c)[0]
            if not len(y): continue
            runs = int((np.diff(c.astype(int)) == 1).sum() + c[0]); out.append((x / s.unit, (s.h - 1 - y[0]) / s.unit, (s.h - 1 - y[-1]) / s.unit, runs))
        return out
    def widths(s, n=16):
        """At n heights from the ground up: (v, u of the left outline, u of the right outline, pieces)."""
        out = []
        for i in range(n):
            y = int(s.h - 1 - (i + .5) * s.h / n); c = s.mask[max(0, y - 1):y + 2].any(0); x = np.nonzero(c)[0]
            if len(x): out.append(((s.h - 1 - y) / s.unit, x[0] / s.unit, x[-1] / s.unit, int((np.diff(c.astype(int)) == 1).sum() + c[0])))
        return out
def sheet_file(kind):
    f = [x for x in glob.glob(os.path.join(SHEETS, kind + '.*')) if x.lower().endswith(('.png', '.jpg', '.jpeg', '.webp'))]
    if not f: raise SystemExit(f'no sheet {kind}.* in {SHEETS}: set SHEETS to the folder with the pictures')
    return f[0]
def ground(rgb, white=.09, line=None):
    """Where the animal is: not the white of the paper, and without thin lines and letters."""
    m = ((1 - rgb.min(2)) > white) | ((rgb.max(2) - rgb.min(2)) > .07); r = line if line is not None else max(1, rgb.shape[1] // 600); return grow_mask(grow_mask(m, -r), r) & m
_views = {}
PALE = dict(cow=.035, sheep=.05, goat=.05) # white animals: how much darker than the paper is animal (else .09)
def views(kind, layout=None):
    """All views of a sheet, by name."""
    if kind in _views and layout is None: return _views[kind]
    rgb = read_image(sheet_file(kind)); m = ground(rgb, PALE.get(kind, .09)); H, W = m.shape; words = (layout or LAYOUT.get(kind, USUAL)).split(); B = blobs(m, max(1, W // 380))[:len(words)]
    B.sort(key=lambda b: (b[1] + b[2]) / 2); rows = [[B[0]]]
    for b in B[1:]: # rows from the top: a new one begins where a blob lies below the middle of the row before
        if (b[1] + b[2]) / 2 > max(q[2] for q in rows[-1]) - .25 * (rows[-1][0][2] - rows[-1][0][1]): rows.append([b])
        else: rows[-1].append(b)
    B = [b for r in rows for b in sorted(r, key=lambda b: b[3])]; out = {}
    for word, (c, y0, y1, x0, x1, piece) in zip(words, B):
        name, _, turn = word.partition(':')
        if name == '-': continue
        k = grow_mask(piece, 3) & m; ys, xs = np.nonzero(k); y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1; a, k = rgb[y0:y1, x0:x1], k[y0:y1, x0:x1]; a, k = (a[:, ::-1], k[:, ::-1]) if turn == 'mirror' else (a, k); t = 0 if turn == 'mirror' else int(turn or 0) // 90 % 4; out[name] = View(name, np.rot90(a, t).copy(), np.rot90(k, t).copy())
    for n, (u0, v0, u1, v1) in (CROP.get(kind, {}) if layout is None else {}).items():
        if n in out: v = out[n]; x0, x1, y0, y1 = max(0, int(u0 * v.unit)), min(v.w, int(u1 * v.unit)), max(0, v.h - int(v1 * v.unit)), v.h - int(v0 * v.unit); k = v.mask[y0:y1, x0:x1]; ys, xs = np.nonzero(k); q = slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1); out[n] = View(n, v.rgb[y0:y1, x0:x1][q].copy(), k[q].copy())
    _views[kind] = out; return out
def view(kind, name): return views(kind)[name]

# ---------------------------------------------------------------- small numbers for grids: 3 x 5 points each
DIGITS = {'0': '111101101101111', '1': '010110010010111', '2': '111001111100111', '3': '111001111001111', '4': '101101111001001', '5': '111100111001111', '6': '111100111101111', '7': '111001010010010', '8': '111101111101111', '9': '111101111001111', '.': '000000000000010', '-': '000000111000000'}
def write(a, text, y, x, color=(0, 0, 0), size=2):
    for i, ch in enumerate(str(text)):
        g = np.array(list(DIGITS.get(ch, '0' * 15)), int).reshape(5, 3).repeat(size, 0).repeat(size, 1).astype(bool); yy, xx = int(y), int(x) + i * 4 * size
        if yy < 0 or xx < 0 or yy + g.shape[0] > a.shape[0] or xx + g.shape[1] > a.shape[1]: continue
        a[yy:yy + g.shape[0], xx:xx + g.shape[1]][g] = color
def grid(kind, name, out, step=.1, wide=1400, box=None):
    """A view under a grid of its places: a line every step, a red one every fifth, each with its number. box: (u0, v0, u1, v1), only
    that part, larger: with step=.02 a face can be read to a hundredth."""
    v = view(kind, name); u0, v0, u1, v1 = box or (0, 0, v.w / v.unit, v.h / v.unit); x0, x1 = int(u0 * v.unit), min(v.w, int(u1 * v.unit) + 1); y0, y1 = max(0, v.h - 1 - int(v1 * v.unit)), v.h - int(v0 * v.unit); c = v.rgb[y0:y1, x0:x1]; k = max(1, int(wide / max(c.shape[:2]))); pad = 44
    a = np.ones((c.shape[0] * k + 2 * pad, c.shape[1] * k + 2 * pad, 3), np.float32); a[pad:-pad, pad:-pad] = c.repeat(k, 0).repeat(k, 1); n = int(min(u0, v0) / step)
    while n * step <= max(u1, v1) + step:
        five = n % 5 == 0; col = (.9, .1, .1) if five else (.1, .5, .9); t = round(n * step, 3); x = int((t * v.unit - x0) * k); y = int((v.h - 1 - t * v.unit - y0) * k)
        if 0 <= x < c.shape[1] * k: a[pad:-pad:1 if five else 3, pad + x] = col; write(a, ('%.2f' % t).rstrip('0').rstrip('.') or '0', 8 if n % 2 == 0 else 22, pad + x - 10, col)
        if 0 <= y < c.shape[0] * k: a[pad + y, pad:-pad:1 if five else 3] = col; write(a, ('%.2f' % t).rstrip('0').rstrip('.') or '0', pad + y - 5, 2, col)
        n += 1
    write_image(out, a); print(f'## {kind} {name}: lines every {step}; u to the right, v up')
# ---------------------------------------------------------------- pictures of a model from the same sides
def read_glb(f):
    b = open(f, 'rb').read(); n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); B = b[28 + n:]
    def get(i): a = j['accessors'][i]; v = j['bufferViews'][a['bufferView']]; t = {5126: np.float32, 5120: np.int8, 5121: np.uint8, 5123: np.uint16, 5125: np.uint32}[a['componentType']]; c = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]; s = v.get('byteStride', 0) // np.dtype(t).itemsize or c; x = np.frombuffer(B, t, a['count'] * s, v.get('byteOffset', 0)).reshape(-1, s)[:, :c]; return x / np.iinfo(t).max if a.get('normalized') else x
    return j, get
def load(path, nodes=None):
    """A finished animal as it stands, as objects in the scene: z up, looking along +y. nodes: only these (body, Saddle …)."""
    f = path if os.path.exists(path) else os.path.join(ASSETS, 'Models', *path.split('/')) + '.glb'; j, get = read_glb(f); objs = []
    for nd in j['nodes']:
        if 'mesh' not in nd or (nodes and nd['name'] not in nodes): continue
        for p in j['meshes'][nd['mesh']]['primitives']:
            a = p['attributes']; zup = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1).astype(float); V = zup(get(a['POSITION'])); N = zup(get(a['NORMAL'])); I = get(p['indices']).reshape(-1, 3); uv = get(a['TEXCOORD_0']); uv = np.stack([uv[:, 0], 1 - uv[:, 1]], 1)
            o = new(nd['name'], V, I, j['materials'][p['material']]['name'], uv[I.ravel()]); c = get(a['COLOR_0']); at = o.data.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); at.data.foreach_set('color', c.astype(np.float32).ravel()); o.data.polygons.foreach_set('use_smooth', [True] * len(I))
            o.data.normals_split_custom_set_from_vertices([tuple(x) for x in N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)]); objs.append(o)
    return objs
def hexc(h): return tuple(float(linear(int(h[i:i + 2], 16) / 255)) for i in (0, 2, 4))
def tints(opt):
    """The colors of the game for pictures: coat=7a5a3c light=… mane=… eyes=… horn=…"""
    for k, d in (('eyes', 'f2b030'), ('horn', 'cbbd9c'), ('mane', '2a1c14'), ('wings', '7a4a34'), ('shell', '5a6a3a')): TINTS.setdefault(k, hexc(d))
    for k, v in opt.items():
        if k in ('coat', 'light', 'mane', 'eyes', 'horn', 'accent', 'wings', 'main', 'trim'): TINTS[k] = hexc(v)
def pictures(objs, names, px=420, samples=12, sun=2.6, sky=1.1, box=None):
    """The objects from the sides that are named, on nothing, with soft light as the sheets have it: {name: (rgb, mask)}.
    box: (low corner, high corner) of the part to show, in meters; else all of it."""
    s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.device = 'CPU'; s.render.threads_mode = 'FIXED'; s.render.threads = int(os.environ.get('THREADS', '3')); s.cycles.samples = samples; s.cycles.use_denoising = True; s.cycles.transparent_max_bounces = 32; s.render.film_transparent = True; s.view_settings.view_transform = 'Standard'; s.render.resolution_x = s.render.resolution_y = px
    W = bpy.data.worlds.new('w'); s.world = W; W.use_nodes = True; W.node_tree.nodes['Background'].inputs[0].default_value = (1, 1, 1, 1); W.node_tree.nodes['Background'].inputs[1].default_value = sky
    l = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN')); s.collection.objects.link(l); l.data.energy = sun; l.data.angle = .3; c = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); s.collection.objects.link(c); s.camera = c; c.data.type = 'ORTHO'; c.data.clip_end = 200
    P = np.concatenate([np.array([o.matrix_world @ v.co for v in o.data.vertices]) for o in objs]); lo, hi = (P.min(0), P.max(0)) if box is None else (np.array(box[0], float), np.array(box[1], float)); mid = (lo + hi) / 2; out = {}; import tempfile; tmp = tempfile.mkdtemp()
    for n in names:
        d = Vector(SIDE[n]).normalized(); up = Vector((0, 1, 0)) if abs(d.z) > .5 else Vector((0, 0, 1)); q = (-d).to_track_quat('-Z', 'Y' ) if abs(d.z) < .5 else Matrix(((1, 0, 0), (0, 1, 0), (0, 0, 1))).to_quaternion() if d.z > 0 else Matrix(((-1, 0, 0), (0, 1, 0), (0, 0, -1))).to_quaternion()
        c.rotation_euler = q.to_euler(); M = np.array(q.to_matrix()); ext = np.abs((hi - lo) @ np.abs(M[:, :2])); c.data.ortho_scale = float(ext.max()) * 1.08; c.location = Vector(mid) + d * 50; l.rotation_euler = (q.to_matrix() @ Vector((-.35, .55, .75))).to_track_quat('Z', 'Y').to_euler()
        f = os.path.join(tmp, n + '.png'); s.render.filepath = f; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(f); a = np.empty(px * px * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); a = a.reshape(px, px, 4)[::-1]; k = a[..., 3] > .5; rgb = a[..., :3] * a[..., 3:] + (1 - a[..., 3:]); out[n] = (rgb, k)
    return out
def crop(rgb, k):
    ys, xs = np.nonzero(k); return rgb[ys.min():ys.max() + 1, xs.min():xs.max() + 1], k[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
def lay(a, ka, b, kb, side):
    """Two outlines on one field, the feet on one line (the middles, for views from above and below) and the middles of their areas over each other."""
    h = max(a.shape[0], b.shape[0]); ca = np.nonzero(ka)[1].mean(); cb = np.nonzero(kb)[1].mean(); left = int(max(ca, cb)) + 4; w = left + int(max(a.shape[1] - ca, b.shape[1] - cb)) + 4; out = []
    for x, k, c in ((a, ka, ca), (b, kb, cb)):
        f = np.ones((h + 8, w, 3), np.float32); m = np.zeros((h + 8, w), bool); y0 = (h - x.shape[0] + 4) if side else (h - x.shape[0]) // 2 + 4; x0 = left - int(c); f[y0:y0 + x.shape[0], x0:x0 + x.shape[1]] = x; m[y0:y0 + x.shape[0], x0:x0 + x.shape[1]] = k; out.append((f, m))
    return out
def compare(kind, model, out, names=('right', 'left', 'front', 'back', 'top', 'bottom'), px=420, nodes=None, **opt):
    """Each view of the sheet, the model from the same side, and both outlines over each other: grey where they agree, red where
    only the sheet has the animal (the model lacks it), blue where only the model has it. Prints how much agrees (1 = all)."""
    V = views(kind); names = [n for n in names if n in V]; tints(opt); objs = load(model, nodes); P = pictures(objs, names, px, int(opt.get('samples', 12))); rows = []; said = []
    for n in names:
        v = V[n]; rgb, k = crop(*P[n]); side = n not in ('top', 'bottom'); z = k.shape[0] / v.h; a = resize(v.rgb, k.shape[0], max(1, int(round(v.w * z)))); ka = resize(v.mask, k.shape[0], a.shape[1]); (fa, ma), (fb, mb) = lay(np.where(ka[..., None], a, 1.), ka, rgb, k, side)
        both = ma & mb; o = np.ones_like(fa); o[both] = (.72, .72, .72); o[ma & ~mb] = (.95, .25, .2); o[mb & ~ma] = (.25, .4, .95); iou = both.sum() / max(1, (ma | mb).sum()); said.append(f'{n} {iou:.2f}'); gap = np.ones((fa.shape[0], 10, 3), np.float32); rows.append(np.concatenate([fa, gap, fb, gap, o], 1))
    w = max(r.shape[1] for r in rows); sheet = np.concatenate([np.pad(r, ((0, 12), (0, w - r.shape[1]), (0, 0)), constant_values=1) for r in rows]); write_image(out, sheet); print('## agree:', ', '.join(said), '(sheet | model | red: only the sheet, blue: only the model)', flush=True); return objs
def part(kind, name, box):
    """A part of a view as a picture: box = (u0, v0, u1, v1) in grid places."""
    v = view(kind, name); u0, v0, u1, v1 = box; x0, x1 = max(0, int(u0 * v.unit)), min(v.w, int(u1 * v.unit) + 1); y0, y1 = max(0, v.h - 1 - int(v1 * v.unit)), min(v.h, v.h - int(v0 * v.unit)); return np.where(v.mask[y0:y1, x0:x1, None], v.rgb[y0:y1, x0:x1], 1.)
def head(kind, model, out, front=None, side=None, px=420, of='head0', big=1., **opt):
    """The head alone, large: the sheet's from the front, the model's from the front, the sheet's from the side, the model's from the
    side, and the model from three quarters. front, side: where the head is in the sheet's front and right views, as grid places
    (u0, v0, u1, v1). A face must read as that animal's at this size before anything is baked, and after. of: which head; big: more around it."""
    import struct as _s; from BeastTools import Beast; tints(opt)
    f = model if os.path.exists(model) else os.path.join(ASSETS, 'Models', *model.split('/')) + '.glb'; j, _ = read_glb(f); w = j['extras']['words']; b = Beast(**{k: v for k, v in w.items() if k not in ('plan', 'own')}, row=dict(zip('leg body chest length neck rise skull muzzle limb tail sprawl span drop sinks hoofs seat dock'.split(), w['own'])) if 'own' in w else None); h = b.p(of); R = (b.skull * 1.75 + b.muzzle * .6) * big; c = h + (0, R * .30, -b.skull * .15)
    if side: # the same part of the animal as the sheet's side picture shows
        o = load(model, ['body']); Pm = np.concatenate([co(x) for x in o]); n = 0; Fm = []
        for x in o: Fm.append(np.array([tuple(q.vertices) for q in x.data.polygons]) + n); n += len(x.data.vertices)
        ft = Fit(kind, 'right', Pm, np.concatenate(Fm)); (y0, z0), (y1, z1) = ft.back(side[0], side[1]), ft.back(side[2], side[3]); R = max(y1 - y0, z1 - z0) / 2 * big; c = np.array((0, (y0 + y1) / 2, (z0 + z1) / 2))
        for x in o: bpy.data.objects.remove(x)
    tints(opt); P = pictures(load(model), ('front', 'right', 'three'), px, int(opt.get('samples', 16)), box=(c - R, c + R)); T = []
    for sheet_, name in ((front and part(kind, 'front', front), 'front'), (side and part(kind, 'right', side), 'right'), (None, 'three')):
        if sheet_ is not None and sheet_ is not False and len(sheet_): T.append(resize(sheet_, px, max(1, int(sheet_.shape[1] * px / sheet_.shape[0]))))
        T.append(P[name][0])
    gap = np.ones((px, 8, 3), np.float32); write_image(out, np.concatenate([x for q in T for x in (q, gap)][:-1], 1)); print('## head: sheet front | model front | sheet side | model side | model three quarters (a sheet\'s part is left out if its place was not given)', flush=True)
def measure(kind, name='right', n=24):
    v = view(kind, name); print(f'## {kind} {name}: {v.w / v.unit:.2f} long for 1 high. u, upper outline v, lower outline v, pieces:')
    for u, t, b, r in v.profile(n): print(f'   {u:.2f}  {t:.2f}  {b:.2f}  {r}')
    if 'front' in views(kind):
        f = view(kind, 'front'); print(f'## front: {f.w / f.unit:.2f} wide for 1 high. v, left u, right u, pieces:')
        for q in f.widths(14): print('   %.2f  %.2f  %.2f  %d' % q)
def cut(kind, out):
    V = views(kind); h = 360; tiles = []
    for n, v in V.items(): a = resize(np.where(v.mask[..., None], v.rgb, (.8, .9, 1.)), h, max(1, int(v.w * h / v.h))); tiles.append(np.pad(a, ((0, 0), (0, 12), (0, 0)), constant_values=1)); print(f'## {n}: {v.w} x {v.h}')
    write_image(out, np.concatenate(tiles, 1)); print('## in this order:', ' '.join(V), '(pale blue: not the animal)')

# ---------------------------------------------------------------- the sheet laid onto a model: colors for its points, and a texture
PLANE = {'right': ((0, 1, 0), (0, 0, 1)), 'left': ((0, -1, 0), (0, 0, 1)), 'front': ((-1, 0, 0), (0, 0, 1)), 'back': ((1, 0, 0), (0, 0, 1)), 'top': ((1, 0, 0), (0, 1, 0)), 'bottom': ((-1, 0, 0), (0, 1, 0))} # right and up in the picture
def unit(v): v = np.asarray(v, float); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def raster(T, h, w, want=False):
    """Fills triangles (n x 3 x 2: column, row) into a field. want: also which triangle and where in it (three weights) each point is."""
    m = np.zeros((h, w), bool); tri = np.full((h, w), -1, int) if want else None; bary = np.zeros((h, w, 3), np.float32) if want else None; T = np.asarray(T, float)
    for i, t in enumerate(T):
        x0, y0 = np.maximum(np.floor(t.min(0)).astype(int) - 1, 0); x1, y1 = np.minimum(np.ceil(t.max(0)).astype(int) + 2, (w, h))
        if x1 <= x0 or y1 <= y0: continue
        X, Y = np.meshgrid(np.arange(x0, x1) + .5, np.arange(y0, y1) + .5); (ax, ay), (bx, by), (cx, cy) = t; d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(d) < 1e-9: continue
        u = ((by - cy) * (X - cx) + (cx - bx) * (Y - cy)) / d; v = ((cy - ay) * (X - cx) + (ax - cx) * (Y - cy)) / d; q = 1 - u - v; e = .6 / max(math.sqrt(abs(d)), 1e-6); k = (u >= -e) & (v >= -e) & (q >= -e); m[y0:y1, x0:x1] |= k
        if want: old = tri[y0:y1, x0:x1] >= 0; deep = (u >= 0) & (v >= 0) & (q >= 0); k = k & (~old | deep); tri[y0:y1, x0:x1][k] = i; bary[y0:y1, x0:x1][k] = np.stack([u, v, q], 2)[k]
    return (m, tri, bary) if want else m
def fill_out(rgb, m, times=60, shrink=2):
    """The colors of the animal flow out over the paper, so that a point just beside it still finds fur and no white rim."""
    m = grow_mask(m, -shrink); c = rgb * m[..., None]; w = m.astype(np.float32)
    for _ in range(times):
        p = np.pad(c, ((1, 1), (1, 1), (0, 0))); q = np.pad(w, 1); cs = p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]; ws = q[:-2, 1:-1] + q[2:, 1:-1] + q[1:-1, :-2] + q[1:-1, 2:]; e = (w < .5) & (ws > 0)
        if not e.any(): break
        c[e] = cs[e] / ws[e][:, None]; w[e] = 1
    return c
def fill_mirror(a, m):
    """Fills what the mask leaves out with what lies as far inside the mask as the point is outside: hair goes on as hair, not as lines."""
    h, w = m.shape; Y, X = np.mgrid[0:h, 0:w]; ny = np.where(m, Y, -1); nx = np.where(m, X, -1); k = m.copy()
    while not k.all(): # each point learns which point of the mask is nearest
        done = True
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            sy = np.roll(ny, (dy, dx), (0, 1)); sx = np.roll(nx, (dy, dx), (0, 1)); sk = np.roll(k, (dy, dx), (0, 1))
            if dy == 1: sk[0] = False
            if dy == -1: sk[-1] = False
            if dx == 1: sk[:, 0] = False
            if dx == -1: sk[:, -1] = False
            e = sk & ~k
            if e.any(): ny[e] = sy[e]; nx[e] = sx[e]; k[e] = True; done = False
        if done: break
    py = np.clip(2 * ny - Y, 0, h - 1); px = np.clip(2 * nx - X, 0, w - 1); ok = m[py, px]; py = np.where(ok, py, ny); px = np.where(ok, px, nx); out = a.copy(); o = ~m & k; out[o] = a[py[o], px[o]]; return out
def depth(m, most=400):
    """How many points it is from each point of a mask to its edge."""
    d = np.zeros(m.shape, np.float32); k = m.copy(); i = 0
    while k.any() and i < most: i += 1; d[k] = i; k = grow_mask(k, -1)
    return d
class Fit:
    """One view of the sheet laid over the model as it stands: the same height (length, from above), the feet on one line, the
    middles of the two outlines over each other.
    marks: [((u, v) on the sheet, (x, y, z) on the model) …], places of the head (an eye, the tip of the nose, an ear). The
    view is moved, with two also turned and sized, with three and more also sheared, so that they fit (exactly up to three); that holds where `near` is 1 (the head) and fades
    to the usual fit where it is 0. Faces need this: a nose that is a finger off is seen at once, and sheets are drawn with
    perspective, so that a head from the front is larger and higher than from the side."""
    def __init__(s, kind, name, P, F, shift=(0, 0), wrap=.0, marks=None):
        v = view(kind, name); s.name = name; s.v = v; s.r, s.u = [np.array(q, float) for q in PLANE[name]]; s.d = np.array(SIDE[name], float); h, z = P @ s.r, P @ s.u; s.lo, s.top = h.min(), z.max(); s.k = v.h / (z.max() - z.min()); s.wrap = wrap
        s.mask = raster(np.stack([(h[F] - s.lo) * s.k, (s.top - z[F]) * s.k], 2), v.h, int((h.max() - s.lo) * s.k) + 2); s.x0 = np.nonzero(v.mask)[1].mean() - np.nonzero(s.mask)[1].mean() + shift[0] * v.unit; s.y0 = -shift[1] * v.unit
        p = s.pad = max(40, v.h // 5); s.rgb = linear(fill_out(np.pad(v.rgb, ((p, p), (p, p), (0, 0))), np.pad(v.mask, p), p + 60)); s.deep = depth(s.mask); s.on = np.pad(depth(v.mask, 8) / 8, p) # with a rim of fur around the picture, for points that fall beside it
        s.a, s.b = 1., 0.; s.marked = bool(marks); s.aff = None
        if marks: # as complex numbers (column + i row): there = a * here + b
            y, x = s.place(np.array([m[1] for m in marks], float)); c = x + 1j * y; g = np.array([m[0][0] * v.unit + 1j * (v.h - 1 - m[0][1] * v.unit) for m in marks]); s.a = (g[1] - g[0]) / (c[1] - c[0]) if len(marks) > 1 else 1.; s.b = g[0] - s.a * c[0]
            if len(marks) > 2: s.aff = np.linalg.lstsq(np.stack([c.real, c.imag, np.ones(len(c))], 1), np.stack([g.real, g.imag], 1), rcond=None)[0]; miss = np.abs(np.stack([c.real, c.imag, np.ones(len(c))], 1) @ s.aff @ (1, 1j) - g).max() / v.unit; print(f'## {kind} {name}: {len(marks)} places of the head: fitted to {miss:.3f} heights') # three and more: also sheared and stretched, as near as it goes
            print(f'## {kind} {name}: the head is laid on {abs(s.a):.2f} times larger, turned {math.degrees(np.angle(s.a)):.0f} degrees, moved {abs(s.a * c[0] + s.b - c[0]) / v.unit:.2f} heights', flush=True)
    def show(s, out):
        """The view with the edge of the model drawn on it where it was laid: to see whether they fit."""
        a = s.v.rgb.copy(); e = s.mask & ~grow_mask(s.mask, -2); ys, xs = np.nonzero(e); y = (ys + s.y0).astype(int); x = (xs + s.x0).astype(int); k = (y >= 0) & (y < s.v.h) & (x >= 0) & (x < s.v.w); a[y[k], x[k]] = (.1, .4, 1.); write_image(out, a)
    def place(s, P, near=None):
        """Points of the model as (row, column) of the view. near: how much each belongs to the head, if the head has marks."""
        y, x = (s.top - P @ s.u) * s.k + s.y0, (P @ s.r - s.lo) * s.k + s.x0
        if s.marked and near is not None: c = s.a * (x + 1j * y) + s.b if s.aff is None else np.stack([x, y, np.ones_like(x)], 1) @ s.aff @ (1, 1j); y, x = y + (c.imag - y) * near, x + (c.real - x) * near
        return y, x
    def back(s, u, v):
        """Where a place of the sheet lies in the model, in meters: (to the right in the picture, up)."""
        return (u * s.v.unit - s.x0) / s.k + s.lo, s.top - (s.v.h - 1 - v * s.v.unit - s.y0) / s.k
    def inside(s, P, near=None):
        """1 where the view has the animal at these points, 0 where it shows paper."""
        y, x = s.place(P, near); y = np.clip(y + s.pad, 0, s.on.shape[0] - 1).astype(int); x = np.clip(x + s.pad, 0, s.on.shape[1] - 1).astype(int); return s.on[y, x]
    def look(s, P, N=None, near=None):
        """The colors (linear) that the view has where these points of the model are. With wrap and the directions N of the skin, a
        point near the outline looks further inside, as if the picture were laid around the body: no smear where the skin turns away."""
        y, x = s.place(P, near)
        if s.wrap and N is not None:
            g = np.stack([-(N @ s.u), N @ s.r], 1); n = np.minimum(np.linalg.norm(g, axis=1), .999); g = g / np.maximum(n, 1e-6)[:, None]; y1, x1 = s.place(P); my = np.clip((y1 - s.y0).astype(int), 0, s.deep.shape[0] - 1); mx = np.clip((x1 - s.x0).astype(int), 0, s.deep.shape[1] - 1)
            T = np.minimum(s.deep[my, mx] / np.maximum(1 - n, .03), .22 * s.v.h); pull = s.wrap * T * (n - np.arcsin(n) * 2 / math.pi); y = y - g[:, 0] * pull; x = x - g[:, 1] * pull
        y = np.clip(y + s.pad, 0, s.rgb.shape[0] - 1.001); x = np.clip(x + s.pad, 0, s.rgb.shape[1] - 1.001); y0, x0 = y.astype(int), x.astype(int); fy, fx = (y - y0)[:, None], (x - x0)[:, None]; c = s.rgb
        return (c[y0, x0] * (1 - fx) + c[y0, x0 + 1] * fx) * (1 - fy) + (c[y0 + 1, x0] * (1 - fx) + c[y0 + 1, x0 + 1] * fx) * fy
def head_part(b):
    """How much each point of the skin belongs to a head: for marks."""
    return np.clip(b.W[:, [i for q, i in b.id.items() if q.startswith(('head', 'jaw'))]].sum(1) * 1.5 - .25, 0, 1)
def seen(b, fits, power=2., N=None, near=None, floor=.03):
    """For each point of the skin, how much each view counts: more the straighter it looks at the skin there, nothing where
    something stands in front. floor: what the views from the sides count for skin that only looks up or down, on their own half
    of the animal: with no usable view from above, the back still gets hair from the sides (use wrap with it)."""
    if getattr(b, 'dirty', False) or not hasattr(b, 'tree'): b.find(); b.dirty = False
    N = b.N if N is None else N; W = np.zeros((len(b.V), len(fits)))
    for j, f in enumerate(fits):
        w = np.clip(N @ f.d, 0, 1) ** power; d = Vector(f.d)
        if floor and f.name in ('right', 'left'): w = w + floor * smooth(N @ f.d, -.2, .1) * smooth(b.V @ f.d, -.03, .03)
        for i in np.nonzero(w > 1e-4)[0]:
            h = b.tree.ray_cast(Vector(b.V[i] + b.N[i] * .012 + f.d * .012), d, 9.) # from a little outside: the skin is rough, and its own bumps hide nothing
            if h[0] is not None and h[3] > .03: w[i] = 0
        W[:, j] = w * f.inside(b.V, near)
    return W
def fits(b, kind, use=('right', 'left', 'front', 'back'), shifts={}, wrap=.0, marks={}): return [Fit(kind, n, b.V, b.F, shifts.get(n, (0, 0)), wrap, marks.get(n)) for n in use if n in views(kind)]
def paint(b, kind, use=('right', 'left', 'front', 'back'), shifts={}, blur=2, wrap=.0, marks={}, F=None):
    """The colors of the sheet at each point of the skin (linear, as seen), from the views that see it. Points that no view sees
    take the colors of their neighbors. Returns them; see `pale` to make the game's tint work on them."""
    F = F or fits(b, kind, use, shifts, wrap, marks); N = b.soft(4); near = head_part(b); W = seen(b, F, N=N, near=near); C = sum(W[:, j:j + 1] * f.look(b.V, N, near) for j, f in enumerate(F)); t = W.sum(1); ok = t > .004; C[ok] /= t[ok][:, None]; E = np.concatenate([b.F[:, [0, 1]], b.F[:, [1, 2]], b.F[:, [2, 0]]])
    for _ in range(60): # into what nobody saw
        if ok.all(): break
        k = ok.astype(float); n = np.bincount(E[:, 0], k[E[:, 1]], len(k)) + np.bincount(E[:, 1], k[E[:, 0]], len(k)); S = np.stack([np.bincount(E[:, 0], (C * k[:, None])[E[:, 1], c], len(k)) + np.bincount(E[:, 1], (C * k[:, None])[E[:, 0], c], len(k)) for c in range(3)], 1); new_ = ~ok & (n > 0); C[new_] = S[new_] / n[new_][:, None]; ok = ok | new_
    return b.blur(C, E, blur) if blur else C
def pale(C, ref, high=.7, top=None):
    """Colors as the game needs them: without the animal's own color, which the game multiplies back in. ref: the color of the coat
    where light falls on it (linear; see coat_color); it becomes a light grey of `high`, as in the fur of the library. What is
    brighter still comes closer and closer to white, so that no hair is cut off flat. top: how many times brighter than ref becomes
    white; with it the bright half keeps more of its shades (a pale face stays a face), else it is squeezed harder."""
    x = np.asarray(C, float) / np.maximum(np.asarray(ref, float), 1e-4); g = high / (1 - high)
    if top: return np.where(x <= 1, high * x, np.minimum(1, high + (1 - high) * np.log(np.maximum(x, 1)) / math.log(max(top, 1.5))))
    return np.where(x <= 1, high * x, high + (1 - high) * (1 - 1 / (1 + np.maximum(x - 1, 0) * g)))
def coat_color(C, at=80):
    """The color that stands for a coat: brighter than the middle one of its points, since the game's color is that of lit hair."""
    return np.percentile(np.asarray(C, float).reshape(-1, 3), at, 0)
def even(V, where=None):
    """Colors of points compared with the usual one: 1 where the coat is as most of it. For hair cards and for painting points:
    multiply with about .75."""
    V = np.asarray(V, float); return V / np.maximum(np.median(V[where] if where is not None else V, 0), 1e-4)

def atlas(b, dense={'head': 2.2, 'ear': 2.2}, pad=.006, fresh=False):
    """A place in one picture for every part of the skin (trunk, neck, head, each leg, tail), unrolled around its bones. The first
    version of a kind (fresh) lays the parts out and bake() keeps that with the picture (atlas.json); the others take the same
    places, so that all share the picture. Sets b.UVs (for each corner of each face) and returns it."""
    fr = b.reg[b.F]; f = np.where(fr[:, 1] == fr[:, 2], fr[:, 1], fr[:, 0]); parts = []; U = np.zeros((len(b.F), 3, 2)); z = np.array([0, 0, 1.]); kept = os.path.join(ASSETS, 'Materials', getattr(b, 'baked', None) or '-', 'atlas.json')
    if not fresh and not hasattr(b, 'layout'):
        if not os.path.exists(kept): raise SystemExit(f'{kept} is not there: make the version that bakes the picture first')
        b.layout = json.load(open(kept))
    A = b.V[b.F]; fn = unit(np.cross(A[:, 1] - A[:, 0], A[:, 2] - A[:, 0])); trunk = np.isin(f, [i for i, r in enumerate(b.regs) if r == 'body' or (r[0] == 't' and r[1:].isdigit() and b.words.get('tail') == 'stub')]); ends = {}
    for name, sign in (('rump', -1.), ('breast', 1.)): # the two ends of the trunk look along it: unrolled they would be a thin smear, so they are laid flat, as seen from behind and from the front
        m = trunk & (fn[:, 1] * sign > .6)
        if m.any(): ends[name] = m; parts.append([m, -sign * A[m][..., 0], A[m][..., 2], np.ptp(A[m][..., 0]), np.ptp(A[m][..., 2]), name])
    flats = getattr(b, 'planes', None); flats = flats(b, A, fn) if callable(flats) else flats or [] # thin flat things (an elephant's ears): b.planes(b, corners of the faces, their directions) gives (name, which faces, right, up) for each side of each, laid flat as seen along right and up
    for name, m, e1, e2 in flats:
        if m.any(): k = next((v for q, v in dense.items() if name.startswith(q)), 1.); pa, pt = A[m] @ np.asarray(e1, float), A[m] @ np.asarray(e2, float); ends[name] = m; parts.append([m, pa, pt, np.ptp(pa) * k, np.ptp(pt) * k, name])
    for i, r in enumerate(b.regs):
        m = (f == i) & ~np.any(list(ends.values()), 0) if ends else f == i
        if r[0] == 't' and r[1:].isdigit() and b.words.get('tail') == 'stub': r = 'body'; m = trunk & ~np.any(list(ends.values()), 0) if ends else trunk # a stub of a tail is a part of the rump
        elif r == 'body' and any(q[0] == 't' and q[1:].isdigit() for q in b.regs) and b.words.get('tail') == 'stub': continue
        if not m.any(): continue
        known = r == 'body' or (r[0] in 'FB' and r[1:] in ('l', 'r')) or (r[0] in 'nt' and r[1:].isdigit()) or r.startswith('head') or r in b.axes; o, a, up, R = b.axis(r if known else 'head0'); up = z if up is None else np.array(up, float); up = unit(up - a * (up @ a)); w = np.cross(a, up); P = b.V[b.F[m]] - o
        own = getattr(b, 'unroll', {}).get(r); own = own and own(b.V[b.F[m]]) # a part that is bent (a tail that lies on the ground, a leg that sprawls) says itself how it is unrolled: (angle, along, how far from its line)
        an = own[0] if own else np.arctan2(P @ w, P @ up); an = np.where(an - an[:, :1] > math.pi, an - math.tau, an); an = np.where(an - an[:, :1] < -math.pi, an + math.tau, an)
        if r[0] in 'FB' and r[1:] == 'l': an = -an # left legs as the right ones in a mirror
        t = own[1] if own else P @ a; rad = (own[2] if own else np.hypot(P @ w, P @ up)).mean(); k = next((v for q, v in dense.items() if r.startswith(q)), 1.); parts.append([m, an, t, rad * (an.max() - an.min()) * k, (t.max() - t.min()) * k, r])
    if fresh:
        def rows(s): # shelves of a square with side 1 / s
            x = y = hi = 0.; out = []
            for p in order:
                w_, h_ = p[3] * s + 2 * pad, p[4] * s + 2 * pad
                if x + w_ > 1: x = 0; y += hi; hi = 0
                out.append((x, y)); x += w_; hi = max(hi, h_)
            return out, y + hi
        order = sorted(parts, key=lambda p: -p[4]); lo, hi = .01, 10.
        for _ in range(40): s = (lo + hi) / 2; lo, hi = (s, hi) if rows(s)[1] <= 1 and max(p[3] * s + 2 * pad for p in order) <= 1 else (lo, s)
        b.layout = {p[5]: [x + pad, y + pad, p[3] * lo, p[4] * lo, *((0., 0.) if p[5] in ends else (float(p[1].min()), float(p[1].max())))] for p, (x, y) in zip(order, rows(lo)[0])} # part: left, bottom, width, height, and the angles from side to side
    for m, an, t, w_, h_, r in parts:
        if r not in b.layout: print(f'## the picture has no place for the part {r}: it takes that of the trunk'); r = 'body'
        x, y, w_, h_, a0, a1 = b.layout[r]; a0, a1 = (an.min(), an.max()) if a0 == a1 else (a0, a1); U[m] = np.stack([x + (np.clip(an, a0, a1) - a0) / max(a1 - a0, 1e-9) * w_, y + (t - t.min()) / max(t.max() - t.min(), 1e-9) * h_], 2)
    b.UVs = U; return U
def save_picture(folder, kind_, a, data=False, q=86):
    """Color.jpg, Normal.jpg … of a material in the library."""
    h, w = a.shape[:2]; o = bpy.data.images.new(kind_, w, h); o.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; p = np.ones((h, w, 4), np.float32); p[..., :3] = np.clip(a, 0, 1); o.pixels.foreach_set(p[::-1].ravel()); s = bpy.context.scene; s.view_settings.view_transform = 'Raw' if data else 'Standard'
    s.render.image_settings.file_format = 'JPEG'; s.render.image_settings.color_mode = 'RGB'; s.render.image_settings.quality = q; f = os.path.join(folder, kind_ + '.jpg'); o.filepath_raw = f; o.file_format = 'JPEG'; o.save(quality=q); bpy.data.images.remove(o); return os.path.getsize(f) // 1024
def bake(b, kind, name, size=1024, use=('right', 'left', 'front', 'back'), shifts={}, ref=None, high=.7, wrap=.0, normal=1.4, q=78, where=None, after=None, debug=None, unlit=.8, marks={}, face=0., top=None):
    """Makes the material `name` of the library (Assets/Materials/<name>: Color.jpg and Normal.jpg) from the sheet, laid onto this
    animal, which must have its atlas(). The colors are pale (see `pale`); `where` says which points of the skin stand for the coat.
    after(colors, points, which face) may change the colors (linear, as seen) before they are made pale. unlit: how much of the
    sheet's light from above is taken out. face: how much of the difference in brightness between head and coat is taken out too
    (sheets light the face from the front: without this it bakes as a pale disc with no shades in it; .7 is good). top: see pale. Returns the colors of the points of the skin as even() gives them, for hair on it."""
    F = fits(b, kind, use, shifts, wrap, marks); N = b.soft(4); near = head_part(b); W = seen(b, F, N=N, near=near); U = b.UVs; T = np.stack([U[..., 0] * size, (1 - U[..., 1]) * size], 2); m, tri, bary = raster(T, size, size, True); ti = tri[m]; w3 = bary[m].astype(float); fv = b.F[ti]
    P = (b.V[fv] * w3[..., None]).sum(1); Nn = unit((N[fv] * w3[..., None]).sum(1)); Wt = np.clip((W[fv] * w3[..., None]).sum(1), 0, None); C = np.zeros((len(P), 3)); t = Wt.sum(1)
    nt = (near[fv] * w3).sum(1)
    for j, f in enumerate(F): C += Wt[:, j:j + 1] * f.look(P, Nn, nt)
    ok = t > .004; C[ok] /= t[ok][:, None]; V = paint(b, kind, use, shifts, 2, wrap, F=F); C[~ok] = (V[fv[~ok]] * w3[~ok][..., None]).sum(1) # what no view sees: the soft colors of the points around
    if unlit: # the sheets are lit from above, and the game lights the animal again: take out what goes with 'up'
        lum = np.log(np.maximum(C.mean(1), 1e-3)); z = Nn[:, 2]; k = ok; c1 = np.polyfit(z[k], lum[k], 1)[0]; C = C * np.exp(-unlit * c1 * z)[:, None]; V = V * np.exp(-unlit * c1 * N[:, 2])[:, None]; print(f'## light from above: {math.exp(c1):.2f} times brighter on top than at the side; {unlit:.0%} of it taken out')
    if face: # the head is lit from the front on the sheets
        lum = C.mean(1); hd, bd = (nt > .6) & ok, (nt < .1) & ok
        if hd.any() and bd.any(): rho = (np.median(lum[bd]) / max(np.median(lum[hd]), 1e-4)) ** face; C = C * rho ** nt[:, None]; V = V * rho ** near[:, None]; print(f'## the head is {1 / rho ** (1 / face):.2f} times as bright as the coat on the sheet; {face:.0%} of that taken out')
    if after: C = after(C, P, ti)
    coat = np.ones(len(ti), bool) if where is None else where[fv].all(1); ref = coat_color(C[coat]) if ref is None else np.asarray(ref, float); C = pale(C, ref, high, top); img = np.zeros((size, size, 3)); img[m] = C; full = np.zeros((size, size), bool)
    for x, y, w_, h_, _, _ in b.layout.values(): # each part's whole place gets hair: another version's skin may reach a little further
        x0, x1, y0, y1 = max(0, int(x * size) - 3), int((x + w_) * size) + 4, max(0, int((1 - y - h_) * size) - 3), int((1 - y) * size) + 4; img[y0:y1, x0:x1] = fill_mirror(img[y0:y1, x0:x1], m[y0:y1, x0:x1]); full[y0:y1, x0:x1] = True
    img = srgb(img); img[~full] = srgb(high * .5); m = full
    d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True); kb = save_picture(d, 'Color', img, q=q)
    if normal: # small bumps from light and dark: hair lies in strands
        g = img.mean(2); s = g.copy()
        for _ in range(3): p = np.pad(s, 1, mode='edge'); s = (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:] + p[1:-1, 1:-1]) / 5
        hgt = (g - s) * m; gy, gx = np.gradient(hgt); n = np.stack([-gx * normal * 6, gy * normal * 6, np.ones_like(hgt)], 2); n = n / np.linalg.norm(n, axis=2, keepdims=True) * .5 + .5; kb += save_picture(d, 'Normal', resize(n.astype(np.float32), size // 2, size // 2), True, 78) # half as fine: it only has to catch the light
    json.dump({'meters': 1, 'tintable': True}, open(os.path.join(d, 'material.json'), 'w'), indent=1); json.dump(b.layout, open(os.path.join(d, 'atlas.json'), 'w')); print(f'## {name}: {size} x {size}, {kb} KB, coat (linear) {np.round(ref, 3)}, so the sheet\'s own color as a tint is #' + ''.join('%02x' % int(min(1, x) * 255) for x in srgb(ref / high)) + '; run node materials.cjs', flush=True)
    if debug: [f.show(f'{debug}_{f.name}.png') for f in F]
    return even(V, where)

# ---------------------------------------------------------------- from the command line
if __name__ == '__main__' and ARGS:
    reset(); opt = dict(a.split('=') for a in ARGS if '=' in a); A = [a for a in ARGS if '=' not in a]
    if A[0] == 'cut': cut(A[1], A[2])
    elif A[0] == 'grid': grid(A[1], A[2], A[3], float(opt.get('step', .1)), box=[float(x) for x in opt['box'].split(',')] if 'box' in opt else None)
    elif A[0] == 'measure': measure(A[1], *A[2:3])
    elif A[0] == 'compare': compare(A[1], A[2], A[3], **({'names': opt.pop('views').split(',')} if 'views' in opt else {}), px=int(opt.pop('px', 420)), **opt)
    elif A[0] == 'head': B = lambda k: [float(x) for x in opt.pop(k).split(',')] if k in opt else None; head(A[1], A[2], A[3], B('front'), B('side'), int(opt.pop('px', 420)), opt.pop('of', 'head0'), float(opt.pop('big', 1)), **opt)
    elif A[0] == 'where':
        o = load(A[2], ['body']); P = np.concatenate([co(x) for x in o]); n = 0; F = []
        for x in o: F.append(np.array([tuple(q.vertices) for q in x.data.polygons]) + n); n += len(x.data.vertices)
        fit = Fit(A[1], A[3], P, np.concatenate(F))
        for q in A[4:]: u, v = [float(x) for x in q.split(',')]; h, z = fit.back(u, v); print(f'## {q}: {h:.3f} m to the right in the picture, {z:.3f} m up' + (f', so y = {h * (1 if A[3] == "right" else -1):.3f}' if A[3] in ('right', 'left') else ''))
    elif A[0] == 'color':
        for q in A[3:]: u, v = [float(x) for x in q.split(',')]; c = view(A[1], A[2]).color(u, v); print(f'## {q}: sRGB {np.round(c, 3)}  #{"".join("%02x" % int(x * 255) for x in c)}  linear {np.round(linear(c), 3)}')
