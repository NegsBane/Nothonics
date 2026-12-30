"""Tools for plants, on top of kit.py: painting leaf sheets from modeled twigs, growing skeletons, and building light meshes from
bark tubes and leaf cards with normals that follow the crown.

    S = Sheet('Plants_OakLeaf')                 a square picture, 1 wide; +y is up, +z looks at the camera
    B = Build(); B.tube(...); B.card(...); save('Trees/Oak_1', {'tree': B})
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import kit, struct, zlib, tempfile
A3 = lambda v: np.asarray(v, float)
def unit(v): v = A3(v); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def lerp(a, b, t): return a + (b - a) * t
def turned(v, axis, angle):
    v = A3(v); k = unit(axis); c, s = math.cos(angle), math.sin(angle); return v * c + np.cross(k, v) * s + k * np.dot(v, k) * (1 - c)
def rdir(): return unit(rng.normal(size=3))

# ---------------------------------------------------------------- pictures on disk
def png(path, a):
    """a: h x w x 4 bytes, first row on top."""
    h, w, c = a.shape; a = a.astype(np.int16); L = np.zeros_like(a); L[:, 1:] = a[:, :-1]; U = np.zeros_like(a); U[1:] = a[:-1]; UL = np.zeros_like(a); UL[1:, 1:] = a[:-1, :-1]
    p = L + U - UL; da, db, dc = abs(p - L), abs(p - U), abs(p - UL); pa = np.where((da <= db) & (da <= dc), L, np.where(db <= dc, U, UL))
    t = np.stack([(a - q) & 255 for q in (np.zeros_like(a), L, U, (L + U) >> 1, pa)]).astype(np.uint8); cost = np.abs(t.astype(np.int8).astype(np.int32)).sum((2, 3)); k = cost.argmin(0)
    raw = b''.join(bytes([k[y]]) + t[k[y], y].tobytes() for y in range(h)); ck = lambda n, d: struct.pack('>I', len(d)) + n + d + struct.pack('>I', zlib.crc32(n + d))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ck(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, {4: 6, 3: 2}[c], 0, 0, 0)) + ck(b'IDAT', zlib.compress(raw, 9)) + ck(b'IEND', b''))
def jpg(path, a, quality=86):
    """a: h x w x 3, 0 to 1, first row at the bottom."""
    h, w = a.shape[:2]; i = bpy.data.images.new('j', w, h); i.colorspace_settings.name = 'Non-Color'; i.pixels.foreach_set(np.concatenate([a, np.ones((h, w, 1))], 2).astype(np.float32).ravel()); i.file_format = 'JPEG'; i.save(filepath=path, quality=quality); bpy.data.images.remove(i)
def load(path):
    i = bpy.data.images.load(path); w, h = i.size; a = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(a); bpy.data.images.remove(i); return a.reshape(h, w, 4)
def half(a): return (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]) / 4
def bleed(rgb, w):
    """Fills what is empty with the colors around it, so that no dark rims show in the distance."""
    if rgb.shape[0] <= 2: return rgb / np.maximum(w, 1e-6)
    lo = bleed(half(rgb), half(w)); up = lo.repeat(2, 0).repeat(2, 1); q = np.clip(w, 0, 1); return np.where(w > 1e-4, rgb / np.maximum(w, 1e-4), up) * q + up * (1 - q)
def srgb(x): x = np.clip(x, 0, 1); return np.where(x < .0031308, x * 12.92, 1.055 * x ** (1 / 2.4) - .055)
def library(name, col, alpha, nor, ao, rough, small=2, double=True, tintable=True, step=4, flat=(.5, .5, 1), extra=None):
    """Writes a material. Arrays are h x w x n, 0 to 1 (color linear), first row at the bottom."""
    d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True); info = {'meters': 1}
    if tintable: info['tintable'] = True
    if alpha is not None:
        info['alphaTest'] = True; w = alpha; c8 = np.clip(np.round(srgb(bleed(col * w, w.copy())) * 255 / step) * step, 0, 255); a8 = np.round(np.clip((alpha - .12) * 1.3, 0, 1) * 17) * 15; png(os.path.join(d, 'Color.png'), np.concatenate([c8, a8], 2)[::-1].astype(np.uint8)); nor = np.where(alpha > .3, nor, np.array(flat)); ao = np.where(alpha > .3, ao, 1); rough = np.where(alpha > .3, rough, .8)
    else: jpg(os.path.join(d, 'Color.jpg'), srgb(col), 88)
    if double: info['doubleSided'] = True
    info.update(extra or {}); jpg(os.path.join(d, 'Normal.jpg'), nor, 84); orm = np.concatenate([ao, rough, np.zeros_like(ao)], 2)
    for _ in range(int(math.log2(small))): orm = half(orm)
    jpg(os.path.join(d, 'ORM.jpg'), orm, 82); json.dump(info, open(os.path.join(d, 'material.json'), 'w')); print('##', name, ', '.join(f'{f} {os.path.getsize(os.path.join(d, f)) // 1024} KB' for f in sorted(os.listdir(d))), flush=True)

# ---------------------------------------------------------------- taking pictures from straight above
def passes(objs, size, center, frame, kinds=('color', 'normal', 'data'), samples=12, ao=.03, dark=.45, make=None, view=None):
    """Pictures of what the things are, not of how they are lit. make(kind, tree, links) may give the shader's color and alpha."""
    s = bpy.context.scene; s.cycles.samples = samples; s.cycles.use_denoising = False; s.render.film_transparent = True; s.cycles.pixel_filter_type = 'BLACKMAN_HARRIS'; s.cycles.filter_width = 1.2; s.cycles.transparent_max_bounces = 64; s.render.resolution_x, s.render.resolution_y = size; s.render.image_settings.file_format = 'OPEN_EXR'; s.render.image_settings.color_mode = 'RGBA'; s.render.image_settings.color_depth = '32'
    c = bpy.data.objects.get('eye') or bpy.data.objects.new('eye', bpy.data.cameras.new('eye'))
    if not c.users_collection: s.collection.objects.link(c)
    c.data.type = 'ORTHO'; c.data.ortho_scale = max(frame); c.data.clip_end = 500; q = (view or Quaternion()).to_matrix(); c.rotation_euler = q.to_euler(); c.location = Vector(center) + q @ Vector((0, 0, 100)); s.camera = c; out = {}
    for kind in kinds:
        saved = [(o, i, o.material_slots[i].material) for o in objs for i in range(len(o.material_slots))]; done = {}
        for o, i, was in saved:
            k = was.name if was else ''
            if k not in done:
                m = bpy.data.materials.new('p'); m.use_nodes = True; t = m.node_tree; t.nodes.clear(); L = t.links.new; e = t.nodes.new('ShaderNodeEmission'); O = t.nodes.new('ShaderNodeOutputMaterial'); al = None; at = t.nodes.new('ShaderNodeVertexColor'); at.layer_name = 'Color'; col = at.outputs[0]; rough = at.outputs[1]; nor = t.nodes.new('ShaderNodeNewGeometry').outputs['Normal']
                if make: col, al, nor = make(t, L, was, at, nor)
                A = t.nodes.new('ShaderNodeAmbientOcclusion'); A.samples = 6; A.inputs['Distance'].default_value = ao
                if kind == 'color':
                    mr = t.nodes.new('ShaderNodeMapRange'); mr.inputs['To Min'].default_value = 1 - dark; L(A.outputs['AO'], mr.inputs['Value']); mu = t.nodes.new('ShaderNodeVectorMath'); mu.operation = 'SCALE'; L(col, mu.inputs[0]); L(mr.outputs[0], mu.inputs['Scale']); L(mu.outputs[0], e.inputs[0])
                elif kind == 'normal':
                    vt = t.nodes.new('ShaderNodeVectorTransform'); vt.vector_type = 'NORMAL'; vt.convert_from = 'WORLD'; vt.convert_to = 'CAMERA'; L(nor, vt.inputs[0]); mu = t.nodes.new('ShaderNodeVectorMath'); mu.operation = 'MULTIPLY_ADD'; mu.inputs[1].default_value = (.5, .5, -.5); mu.inputs[2].default_value = (.5, .5, .5); L(vt.outputs[0], mu.inputs[0]); L(mu.outputs[0], e.inputs[0])
                else: cb = t.nodes.new('ShaderNodeCombineColor'); L(A.outputs['AO'], cb.inputs[0]); L(rough, cb.inputs[1]); L(cb.outputs[0], e.inputs[0])
                if al:
                    x = t.nodes.new('ShaderNodeMixShader'); L(al, x.inputs[0]); L(t.nodes.new('ShaderNodeBsdfTransparent').outputs[0], x.inputs[1]); L(e.outputs[0], x.inputs[2]); L(x.outputs[0], O.inputs[0])
                else: L(e.outputs[0], O.inputs[0])
                done[k] = m
            o.material_slots[i].material = done[k]
        f = os.path.join(tempfile.mkdtemp(), 'p.exr'); s.render.filepath = f; bpy.ops.render.render(write_still=True); out[kind] = load(f); os.remove(f)
        for o, i, was in saved: o.material_slots[i].material = was
        for m in done.values(): bpy.data.materials.remove(m)
    return out
def parts(p):
    """color, alpha, normal, occlusion, roughness from what passes() gave."""
    a = np.clip(p['color'][..., 3:4], 0, 1); w = np.maximum(a, 1e-3); n = p['normal'][..., :3] / w * 2 - 1; n[..., 2] = np.maximum(n[..., 2], .15); n = unit(n) * .5 + .5; return p['color'][..., :3] / w, a, n, p['data'][..., 0:1] / w, p['data'][..., 1:2] / w

class Sheet:
    """Collects modeled leaves and stems and photographs them into a material."""
    def __init__(s, name, size=1024): s.name = name; s.size = size; s.V = []; s.F = []; s.C = []; s.n = 0; s.box = (0, 0, 1, 1); s.start = 0
    def add(s, v, f, c, rough=.7):
        v = A3(v); c = np.broadcast_to(A3(c), (len(v), 3)); s.V.append(v); f = np.asarray(f, int); s.F.append((f if f.shape[1] == 4 else np.concatenate([f, f[:, :1] * 0 - 10 ** 9], 1)) + s.n); s.C.append(np.concatenate([c, np.full((len(v), 1), rough)], 1)); s.n += len(v)
    def cell(s, x0, y0, x1, y1): s.fit(); s.box = (x0, y0, x1, y1)
    def fit(s, margin=.012, full=False, center=False):
        """Scales what was drawn since cell() into it: standing in the middle of the lower edge (or filling all of it)."""
        if s.start == len(s.V): return
        i = s.start; v = np.concatenate(s.V[i:]); lo, hi = v.min(0), v.max(0); x0, y0, x1, y1 = s.box; w, h = x1 - x0 - 2 * margin, y1 - y0 - margin * (1 if not center else 2); cut = 0
        if full: k = np.array([w / (hi[0] - lo[0]), h / (hi[1] - lo[1])]); at = np.array([x0 + margin, y0 + (margin if center else 0)]) - lo[:2] * k; z = min(k)
        else:
            if not center: lo[1] = max(lo[1], 0)
            r = max(-lo[0], hi[0]) * 2 if not center else hi[0] - lo[0]; z = min(w / r, h / (hi[1] - lo[1])); k = np.array([z, z]); at = np.array([(x0 + x1) / 2 - ((lo[0] + hi[0]) / 2 * z if center else 0), y0 - lo[1] * z if not center else (y0 + y1) / 2 - (lo[1] + hi[1]) / 2 * z])
        for q in s.V[i:]:
            q[:, :2] = q[:, :2] * k + at; q[:, 2] *= z
            if not center: q[:, 1] = np.maximum(q[:, 1], y0)
        s.start = len(s.V)
    def tube(s, pts, r, col, sides=6, rough=.8):
        P = A3(pts); n = len(P); R = np.broadcast_to(A3(r), (n,)); T = unit(np.gradient(P, axis=0)); u = unit(np.cross(T, [0, 0, 1.]) + 1e-6); w = np.cross(T, u); a = np.arange(sides) / sides * math.tau
        v = P[:, None] + (u[:, None] * np.cos(a)[None, :, None] + w[:, None] * np.sin(a)[None, :, None]) * R[:, None, None]; i, j = np.meshgrid(np.arange(n - 1), np.arange(sides), indexing='ij'); k = (j + 1) % sides; f = np.stack([i * sides + j, i * sides + k, (i + 1) * sides + k, (i + 1) * sides + j], -1).reshape(-1, 4)
        c = A3(col); c = np.broadcast_to(c[:, None] if c.ndim == 2 else c, (n, sides, 3)).reshape(-1, 3) * (1 + .25 * noise(v.reshape(-1, 3) * 60, 3))[:, None]; s.add(v.reshape(-1, 3), f, c, rough)
    def leaf(s, shape, at, angle, size=1., pitch=0., roll=0., col=(.3, .38, .09), rough=.6):
        """Lays a shape down: angle 0 points up the sheet; pitch lifts its tip to the camera."""
        v, f, c = shape; q = Euler((pitch, 0, 0)).to_matrix(); r = Matrix.Rotation(roll, 3, 'Y'); m = np.array(Matrix.Rotation(-angle, 3, 'Z') @ q @ r); s.add(v * size @ m.T + A3(at), f, c * A3(col), rough)
    def paint(s, **k):
        s.fit(); me = bpy.data.meshes.new('sheet'); V = np.concatenate(s.V); F = np.concatenate(s.F); C = np.concatenate(s.C); tri = F[:, 3] < 0; n = np.where(tri, 3, 4); idx = F.ravel()[(np.stack([np.ones(len(F), bool)] * 3 + [~tri], 1)).ravel()]
        me.vertices.add(len(V)); me.vertices.foreach_set('co', V.astype(np.float32).ravel()); me.loops.add(len(idx)); me.loops.foreach_set('vertex_index', idx.astype(np.int32)); me.polygons.add(len(F)); me.polygons.foreach_set('loop_start', np.concatenate([[0], np.cumsum(n)[:-1]]).astype(np.int32)); me.update(calc_edges=True); me.validate()
        l = me.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT'); l.data.foreach_set('color', C.astype(np.float32).ravel()); me.shade_smooth(); o = bpy.data.objects.new('sheet', me); bpy.context.scene.collection.objects.link(o); me.materials.append(bpy.data.materials.new('sheet'))
        dark = k.pop('dark', .68); ao = k.pop('ao', .07); col, a, nor, occ, rough = parts(passes([o], (s.size, s.size), (.5, .5, 0), (1, 1), dark=dark, ao=ao)); library(s.name, col, a, nor, lerp(1, occ, .7), rough, **k); bpy.data.objects.remove(o)
def shape(half, length=1., n=16, m=5, fold=.25, curl=-.15, veins=7, vein=.35, wave=0., tip=0., edge=0., back=.8):
    """A leaf along +y from (0, 0): half(t) is half its width. Colors are factors: pale ribs, dark between them. tip: tint of the end."""
    t = np.linspace(0, 1, n + 1); q = np.linspace(-1, 1, 2 * m + 1); T, Q = np.meshgrid(t, q, indexing='ij'); w = np.array([max(half(x), 0) for x in t])[:, None] * length; X = Q * w; a = np.abs(Q)
    Z = fold * np.abs(X) + curl * T ** 2 * length + wave * np.sin(T * 14 + (Q > 0) * 1.3) * a * w; V = np.stack([X, T * length, Z], -1).reshape(-1, 3)
    g = (T - a * w / length * veins ** 0 * .8) * veins; rib = np.maximum(np.exp(-(a * 5.5) ** 2), .7 * np.exp(-(((g % 1) - .5) / .16) ** 2) * (1 - a ** 3)) if veins else np.exp(-(a * 4) ** 2); f = (1 - vein * .5) + vein * rib + .12 * (noise(np.stack([X * 9 / length, T * 9, X * 0], -1).reshape(-1, 3) + rnd(0, 50), 4)).reshape(X.shape) + edge * a ** 3
    C = np.stack([f * (1 + tip * T ** 2), f, f * (1 + .25 * rib)], -1).reshape(-1, 3); k = 2 * m + 1; i, j = np.meshgrid(np.arange(n), np.arange(2 * m), indexing='ij'); i, j = i.ravel(), j.ravel(); return V, np.stack([i * k + j, i * k + j + 1, (i + 1) * k + j + 1, (i + 1) * k + j], 1), C
def palmate(radius, n=48, m=6, ribs=5, spread=2.5, vein=.3, cup=.12, hole=0.):
    """A leaf around the point where its stalk joins: radius(angle), angle 0 = its tip."""
    a = np.linspace(-math.pi, math.pi, n + 1)[:-1]; r = np.array([radius(x) for x in a]); q = np.linspace(hole, 1, m + 1); Q, A = np.meshgrid(q, a, indexing='ij'); R = Q * r[None]; b = np.abs(((A / spread * (ribs - 1) / 2 + .5) % 1) - .5) * 2 * R; rib = np.exp(-(b / .06) ** 2) * (np.abs(A) < spread * 1.12)
    V = np.stack([np.sin(A) * R, np.cos(A) * R, cup * R ** 2 - .10 * rib * R + .05 * np.sin(A * 9) * Q ** 3], -1).reshape(-1, 3); f = 1 - vein * .4 + vein * rib + .1 * noise(V * 7 + rnd(0, 40), 3).reshape(R.shape); C = np.stack([f, f, f * (1 + .2 * rib)], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(m), np.arange(n), indexing='ij'); i, j = i.ravel(), j.ravel(); k = (j + 1) % n; return V, np.stack([i * n + j, (i + 1) * n + j, (i + 1) * n + k, i * n + k], 1), C
def vary(col, by=.18): c = A3(col) * (1 + rnd(-by, by)); c[0] *= 1 + rnd(-by, by) * .8; c[2] *= 1 + rnd(-by, by); return c

# ---------------------------------------------------------------- light meshes
def mirrored(sides):
    """How far across a mirrored texture each of the sides + 1 points around a tube is, 0 to 1: up one half of the way around and back down
    the other, so that no seam shows. It turns only at points. A turn inside a face gives both its edges the same place in the texture,
    which smears the texture into stripes all along the tube. With an odd number of sides one half has one side more than the other."""
    j = np.arange(sides + 1); a = (sides + 2) // 4; h = sides // 2; k = (j - a) % sides; return np.where(k <= h, k / h, (sides - k) / (sides - h))
class Build:
    """Points, normals, texture coordinates and shade, by material."""
    def __init__(s): s.M = {}; s.leafy = set(); s.twin = False
    def put(s, m, v, n, u, f, c=1., leafy=False):
        v = A3(v); q = s.M.setdefault(m, dict(v=[], n=[], u=[], c=[], f=[], k=0)); q['v'].append(v); q['n'].append(np.broadcast_to(A3(n), v.shape)); q['u'].append(A3(u)); c = A3(c); q['c'].append(np.broadcast_to(c[:, None] if c.ndim == 1 and len(c) == len(v) and len(v) != 3 else c, v.shape)); q['f'].append(np.asarray(f, int).reshape(-1, 3) + q['k']); q['k'] += len(v)
        if leafy: s.leafy.add(m)
    def tube(s, pts, radii, m, sides=6, shape=None, color=1., cap=False, uv=1., v0=None, shift=None):
        """A branch. Texture in meters, mirrored around it so that no seam shows. shape(angles, along, point) changes the radius."""
        P = A3(pts); n = len(P); R = np.broadcast_to(A3(radii), (n,)); T = np.empty_like(P); T[1:-1] = P[2:] - P[:-2]; T[0] = P[1] - P[0]; T[-1] = P[-1] - P[-2]; T = unit(T); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); sides = max(3, sides); a = np.arange(sides + 1) / sides * math.tau; u = A3([0, 1., 0]) if abs(T[0][1]) < .8 else A3([1., 0, 0]); V = np.empty((n, sides + 1, 3)); O = np.empty_like(V); big = R.max(); u0 = rnd(0, 5) if shift is None else shift; v0 = rnd(0, 5) if v0 is None else v0
        for i in range(n):
            u = unit(u - T[i] * u.dot(T[i])); w = np.cross(T[i], u); d = u * np.cos(a)[:, None] + w * np.sin(a)[:, None]; r = R[i] * (shape(a, L[i], P[i]) if shape else 1.); V[i] = P[i] + d * np.reshape(r * np.ones_like(a), (-1, 1)); O[i] = d
        if shape:
            dv = np.gradient(V, axis=0); da = np.empty_like(V); da[:, 1:-1] = V[:, 2:] - V[:, :-2]; da[:, 0] = da[:, -1] = V[:, 1] - V[:, -2]; O = unit(np.cross(da, dv)); 
        else: tp = np.gradient(R, L + np.arange(n) * 1e-6) if n > 1 else R * 0; O = unit(O - T[:, None] * tp[:, None, None])
        U = np.stack([np.broadcast_to(u0 + mirrored(sides) * big * .8 * math.pi * uv, (n, sides + 1)),np.broadcast_to((v0 + L * uv)[:, None], (n, sides + 1))], -1); i, j = np.meshgrid(np.arange(n - 1), np.arange(sides), indexing='ij'); i, j = i.ravel(), j.ravel(); k = sides + 1; q = i * k + j
        F = np.concatenate([np.stack([q, q + 1, q + k + 1], 1), np.stack([q, q + k + 1, q + k], 1)]); c = np.broadcast_to(color[:, None], (n, k)).reshape(-1) if isinstance(color, np.ndarray) and len(color) == n else color; s.put(m, V.reshape(-1, 3), O.reshape(-1, 3), U.reshape(-1, 2), F, c)
        if cap:
            for e, z in ((0, -1), (n - 1, 1)):
                if cap in (True, 'both') or (cap == 'end') == (e > 0): s.disc(P[e], T[e] * z, V[e, :-1], cap if isinstance(cap, str) and cap[0].isupper() else m, e == 0)
        return V
    def disc(s, at, n, ring, m, flip=False, color=1.): k = len(ring); x = unit(np.cross(n, [.3, .1, 1.])); y = np.cross(n, x); d = A3(ring) - at; j = np.arange(k); f = np.stack([j * 0 + k, j, (j + 1) % k], 1); s.put(m, np.concatenate([ring, [at]]), n, np.concatenate([np.stack([d @ x, d @ y], 1), [[0, 0]]]) + .5, f[:, ::-1] if flip else f, color)
    def card(s, m, cell, at, up, face, size, bend=.0, out=None, soft=.75, color=1., rows=1, fold=0., mirror=None, sink=0.):
        """A picture of a twig: at = its foot, up = where it grows, face = where it looks. out: the normal of the crown here. rows: 1 = two bent triangles; fold > 0 = a roof across."""
        up = unit(up); f = A3(face); f = unit(f - up * f.dot(up)); x = np.cross(up, f); w, h = size if hasattr(size, '__len__') else (size, size); u0, v0, u1, v1 = cell; a = A3(at) - up * sink * h
        if mirror if mirror is not None else rng.rand() < .5: u0, u1 = u1, u0
        cols = 2 if fold else 1; V = []; N = []; U = []
        for i in range(rows + 1):
            t = i / rows; b = bend * t * t * h if rows > 1 else 0; tx = unit(up - f * 2 * bend * t); nn = unit(f + up * 2 * bend * t)
            for j in range(cols + 1):
                q = j / cols - .5; V.append(a + up * h * t - f * (b + (abs(q) * 2 * fold * w * .5 if fold else 0)) + x * q * w - (f * bend * h * .6 if rows == 1 and (i + j) % 2 else 0)); N.append(unit(nn + x * q * (1.2 if fold else .5))); U.append((lerp(u0, u1, j / cols), lerp(v0, v1, t)))
        V = A3(V); N = A3(N)
        if out is not None: o = out(V) if callable(out) else np.broadcast_to(A3(out), V.shape); N = unit(N * (1 - soft) + unit(unit(o) + (0, 0, .4)) * soft)
        F = []; k = cols + 1
        for i in range(rows):
            for j in range(cols): q = i * k + j; F += [(q, q + 1, q + k + 1), (q, q + k + 1, q + k)] if j == 0 else [(q, q + 1, q + k), (q + 1, q + k + 1, q + k)]
        s.put(m, V, N, U, F, color, True)
        if s.twin: s.put(m, V - f * .002, N, U, [t[::-1] for t in F], color, True) # its back with the same light: grass that one sees from behind must not turn dark
    def patch(s, m, fn, nu, nv, uv, color=1., leafy=False, flip=False, wrap=False):
        """Any surface: fn(u, v) gives points for arrays from 0 to 1; uv(u, v) the texture's place."""
        a, b = np.meshgrid(np.linspace(0, 1, nu + 1), np.linspace(0, 1, nv + 1), indexing='ij'); V = fn(a, b); V = np.stack(np.broadcast_arrays(*V), -1) if isinstance(V, tuple) else V; du = np.gradient(V, axis=0); dv = np.gradient(V, axis=1)
        if wrap: du[0] = du[-1] = V[1] - V[-2]
        N = np.cross(du, dv); bad = np.linalg.norm(N, axis=-1) < 1e-12
        if bad.any(): N[bad] = unit(V.reshape(-1, 3).mean(0) * 0 + (V[bad] - V.reshape(-1, 3).mean(0)))
        N = unit(N) * (-1 if flip else 1); U = uv(a, b); U = np.stack(np.broadcast_arrays(*U), -1); i, j = np.meshgrid(np.arange(nu), np.arange(nv), indexing='ij'); k = nv + 1; q = (i * k + j).ravel(); F = np.concatenate([np.stack([q, q + k, q + k + 1], 1), np.stack([q, q + k + 1, q + 1], 1)]); v = V.reshape(-1, 3); e = np.cross(v[F[:, 1]] - v[F[:, 0]], v[F[:, 2]] - v[F[:, 0]]); F = F[(e * e).sum(1) > 1e-16]
        c = color(a, b).ravel() if callable(color) else color[0](a, b).ravel()[:, None] * A3(color[1]) if isinstance(color, tuple) and callable(color[0]) else color; s.put(m, v, N.reshape(-1, 3), U.reshape(-1, 2), F[:, ::-1] if flip else F, c, leafy)
    def take(s, *objs, color=1., drop=True):
        """Swallows objects made with kit.py."""
        for o in objs:
            me = o.data; me.calc_loop_triangles(); n = len(me.loops); g = lambda c, a, k, t=np.float32: (lambda b: (c.foreach_get(a, b), b)[1])(np.empty(len(c) * k, t)); vi = g(me.loops, 'vertex_index', 1, np.int32); v = g(me.vertices, 'co', 3).reshape(-1, 3)[vi]; nn = g(me.corner_normals, 'vector', 3).reshape(-1, 3); uv = g(me.uv_layers.active.data, 'uv', 2).reshape(-1, 2) if me.uv_layers.active else v[:, :2]; T = g(me.loop_triangles, 'loops', 3, np.int32).reshape(-1, 3); mi = g(me.loop_triangles, 'material_index', 1, np.int32)
            for i, m in enumerate(me.materials):
                t = T[mi == i]
                if not len(t): continue
                l, inv = np.unique(t.ravel(), return_inverse=True); key = np.round(np.concatenate([v[l], nn[l], uv[l]], 1), 4); _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True); w = l[first]; s.put(m.name, v[w], nn[w], uv[w], back.ravel()[inv].reshape(-1, 3), color)
            if drop: bpy.data.objects.remove(o)
    def join(s, o, at=(0, 0, 0), turn=0., scale=1., tilt=(0, 0), color=1.):
        """Copies another build into this one."""
        r = np.array(Euler((math.radians(tilt[0]), math.radians(tilt[1]), math.radians(turn))).to_matrix()); k = A3(scale) * np.ones(3)
        for m, q in o.M.items(): v, n, u, c, f = Build.flat(q); s.put(m, v * k @ r.T + A3(at), unit(n / k) @ r.T, u, f, c * color, m in o.leafy)
    @staticmethod
    def flat(q): return tuple(np.concatenate(q[k]) for k in 'vnucf')
    def count(s): return sum(len(f) for q in s.M.values() for f in q['f'])
    def mesh(s, name='tree', only=None):
        """As one object, to look at or to photograph."""
        V = []; N = []; U = []; C = []; F = []; I = []; b = 0; ms = [m for m in s.M if only is None or only(m)]
        for i, m in enumerate(ms): v, n, u, c, f = Build.flat(s.M[m]); V.append(v); N.append(n); U.append(u); C.append(c); F.append(f + b); I.append(np.full(len(f), i)); b += len(v)
        V, N, U, C, F, I = [np.concatenate(q) for q in (V, N, U, C, F, I)]; e = V[F]; ok = np.linalg.norm(np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]), axis=1) > 1e-9; F, I = F[ok], I[ok]; me = bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set('co', V.astype(np.float32).ravel()); me.loops.add(F.size); me.loops.foreach_set('vertex_index', F.astype(np.int32).ravel()); me.polygons.add(len(F)); me.polygons.foreach_set('loop_start', np.arange(0, F.size, 3, dtype=np.int32)); me.polygons.foreach_set('material_index', I.astype(np.int32)); me.update(calc_edges=True)
        for m in ms: me.materials.append(mat(m))
        me.uv_layers.new(name='UVMap').data.foreach_set('uv', U[F.ravel()].astype(np.float32).ravel()); me.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT').data.foreach_set('color', np.concatenate([C, np.ones((len(C), 1))], 1).astype(np.float32).ravel()); me.shade_smooth(); me.normals_split_custom_set_from_vertices(N.astype(np.float32)); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); return o
    def dim(s, reach=.5, rays=24, floor=.35, ground=True, dirt=0., leaves=False):
        """Soft shadows in the corners of what is solid; leaves too if asked."""
        ms = [m for m in s.M if leaves or m not in s.leafy]
        if not ms: return s
        o = s.mesh('dim', lambda m: m in ms); put(o, co(o)); shade([o], rays, reach, dirt, ground, floor); c = np.empty(len(o.data.vertices) * 4, np.float32); o.data.color_attributes['Color'].data.foreach_get('color', c); c = c.reshape(-1, 4)[:, :1]; i = 0
        for m in ms: v, n, u, k, f = Build.flat(s.M[m]); s.M[m].update(v=[v], n=[n], u=[u], f=[f], c=[k * c[i:i + len(v)]]); i += len(v)
        bpy.data.objects.remove(o); return s
def save(path, nodes, empties=None):
        """Writes Assets/Models/<path>.glb: nodes = {name: Build or (Build, origin)}; small numbers take small types."""
        J = dict(asset=dict(version='2.0', generator='Nothonics'), extensionsUsed=['KHR_mesh_quantization'], extensionsRequired=['KHR_mesh_quantization'], scene=0, scenes=[dict(nodes=[])], nodes=[], meshes=[], accessors=[], bufferViews=[], buffers=[{}], materials=[]); blob = bytearray(); mats = {}; total = 0
        if isinstance(nodes, Build): nodes = {path.split('/')[-1].split('_')[0].lower(): nodes}
        def acc(a, kind, ct, target=34962, norm=False, box=False):
            while len(blob) % 4: blob.append(0)
            b = a.tobytes(); J['bufferViews'].append(dict(buffer=0, byteOffset=len(blob), byteLength=len(b), target=target, **(dict(byteStride=a.strides[0]) if ct == 5120 else {}))); blob.extend(b); q = dict(bufferView=len(J['bufferViews']) - 1, componentType=ct, count=len(a), type=kind)
            if norm: q['normalized'] = True
            if box: q['min'] = [float(x) for x in a.min(0)]; q['max'] = [float(x) for x in a.max(0)]
            J['accessors'].append(q); return len(J['accessors']) - 1
        turn = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1)
        for name, B in nodes.items():
            B, org = B if isinstance(B, tuple) else (B, (0, 0, 0)); prim = []
            for m, q in B.M.items():
                v, n, u, c, f = Build.flat(q); e = v[f]; ok = np.linalg.norm(np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]), axis=1) > 1e-9; f = f[ok]; used, f = np.unique(f, return_inverse=True); f = f.reshape(-1, 3); v, n, u, c = v[used] - A3(org), n[used], u[used], c[used]; u = np.stack([u[:, 0], 1 - u[:, 1]], 1); total += len(f)
                if m not in mats: mats[m] = len(mats); J['materials'].append(dict(name=m, pbrMetallicRoughness=dict(metallicFactor=0, roughnessFactor=.9)))
                if m.partition('@')[0].startswith('Plants_') and mats[m] >= 0: J['materials'][mats[m]]['doubleSided'] = True
                small = u.min() >= 0 and u.max() <= 1; at = dict(POSITION=acc(turn(v).astype(np.float32), 'VEC3', 5126, box=True), NORMAL=acc(np.concatenate([np.round(turn(unit(n)) * 127), np.zeros((len(n), 1))], 1).astype(np.int8), 'VEC3', 5120, norm=True), TEXCOORD_0=acc(np.round(u * 65535).astype(np.uint16), 'VEC2', 5123, norm=True) if small else acc(u.astype(np.float32), 'VEC2', 5126), COLOR_0=acc(np.concatenate([np.clip(np.round(c * 255), 0, 255), np.full((len(c), 1), 255)], 1).astype(np.uint8), 'VEC4', 5121, norm=True))
                prim.append(dict(attributes=at, indices=acc(f.ravel().astype(np.uint16 if len(v) < 65535 else np.uint32), 'SCALAR', 5123 if len(v) < 65535 else 5125, 34963), material=mats[m]))
            J['meshes'].append(dict(name=name, primitives=prim)); d = dict(name=name, mesh=len(J['meshes']) - 1)
            if any(org): d['translation'] = [float(org[0]), float(org[2]), float(-org[1])]
            J['scenes'][0]['nodes'].append(len(J['nodes'])); J['nodes'].append(d)
        for name, p in (empties or {}).items(): J['scenes'][0]['nodes'].append(len(J['nodes'])); J['nodes'].append(dict(name=name, translation=[float(p[0]), float(p[2]), float(-p[1])]))
        while len(blob) % 4: blob.append(0)
        J['buffers'][0]['byteLength'] = len(blob); j = json.dumps(J, separators=(',', ':')).encode(); j += b' ' * (-len(j) % 4); f = os.path.join(ASSETS, 'Models', *path.split('/')) + '.glb'; os.makedirs(os.path.dirname(f), exist_ok=True)
        open(f, 'wb').write(struct.pack('<III', 0x46546C67, 2, 28 + len(j) + len(blob)) + struct.pack('<II', len(j), 0x4E4F534A) + j + struct.pack('<II', len(blob), 0x004E4942) + bytes(blob)); print('##', path, total, 'triangles,', round(os.path.getsize(f) / 1024), 'KB,', ', '.join(mats), flush=True)

# ---------------------------------------------------------------- skeletons
class Tree:
    """Points with parents. chains() gives the branches, thickest first."""
    def __init__(s): s.P = []; s.par = []; s.kids = []
    def add(s, p, q=-1):
        s.P.append(A3(p)); s.par.append(q); s.kids.append([]); i = len(s.P) - 1
        if q >= 0: s.kids[q].append(i)
        return i
    def line(s, pts, q=-1):
        out = []
        for p in pts: q = s.add(p, q); out.append(q)
        return out
    def colonize(s, food, step=.3, kill=.45, reach=4., wild=.2, up=.08, keep=.7, first=0, most=6000, down=None):
        """Grows toward the points in food until it has reached them all."""
        A = A3(food); alive = np.ones(len(A), bool); D = np.full(len(A), 1e9); near = np.full(len(A), -1)
        def see(ids):
            q = A3([s.P[i] for i in ids]); d = ((A[:, None] - q[None]) ** 2).sum(-1); k = d.argmin(1); m = d[np.arange(len(A)), k]; b = m < D; D[b] = m[b]; near[b] = np.asarray(ids)[k[b]]
        see(list(range(first, len(s.P))))
        for _ in range(260):
            alive &= D > kill * kill; go = alive & (D < reach * reach)
            if not go.any() or len(s.P) > most: break
            ids, inv = np.unique(near[go], return_inverse=True); g = np.zeros((len(ids), 3)); np.add.at(g, inv, unit(A[go] - A3([s.P[i] for i in near[go]]))); new = []
            for i, q in zip(ids, g):
                if len(s.kids[i]) > 2: D[near == i] = 1e9; continue
                p = s.P[i]; b = s.P[s.par[i]] if s.par[i] >= 0 else p - [0, 0, 1]; d = unit(q) + unit(p - b) * (keep * .4 if s.kids[i] else keep) + rng.uniform(-wild, wild, 3) + [0, 0, up]; new.append(s.add(p + unit(d) * step, int(i)))
            if not new: break
            see(new)
        return s
    def radii(s, base, tip=.008, power=2.35):
        n = len(s.P); r = np.zeros(n)
        for i in range(n - 1, -1, -1): r[i] = sum(r[k] ** power for k in s.kids[i]) ** (1 / power) + .0001 if s.kids[i] else tip
        k = base / r[0]; s.r = r * (1 + (k - 1) * np.minimum(1, r / r[0] * 1.5)); return s
    def smooth(s, times=3):
        P = A3(s.P); main = [max(k, key=lambda q: s.r[q]) if k else -1 for k in s.kids]
        for _ in range(times):
            o = P.copy()
            for i in range(1, len(P)):
                if main[i] >= 0 and s.par[i] >= 0: P[i] = o[i] * .5 + (o[s.par[i]] + o[main[i]]) * .25
        s.P = list(P); return s
    def chains(s):
        out = []; todo = [(i, -1) for i in range(len(s.P)) if s.par[i] < 0]
        while todo:
            i, q = todo.pop(); c = [q] if q >= 0 else []
            while True:
                c.append(i)
                if not s.kids[i]: break
                k = max(s.kids[i], key=lambda x: s.r[x]); todo += [(x, i) for x in s.kids[i] if x != k]; i = k
            r = s.r[c].copy()
            if q >= 0: r[0] = min(r[0], r[1] * 1.25)
            out.append((A3([s.P[x] for x in c]), r, c))
        return sorted(out, key=lambda c: -c[1][min(1, len(c[1]) - 1)])
def thin(P, R, tol):
    """Fewer points on a line, where it hardly shows."""
    keep = {0, len(P) - 1}; st = [(0, len(P) - 1)]
    while st:
        a, b = st.pop()
        if b - a < 2: continue
        t = np.linspace(0, 1, b - a + 1)[1:-1]; q = np.linalg.norm(P[a + 1:b] - (P[a] + (P[b] - P[a]) * t[:, None]), axis=1) + np.abs(R[a + 1:b] - (R[a] + (R[b] - R[a]) * t)); k = int(q.argmax())
        if q[k] > tol: k += a + 1; keep.add(k); st += [(a, k), (k, b)]
    i = sorted(keep); return P[i], R[i]
def flare(lobes=5, height=.45, spread=.7, deep=.35, ph=None, lump=.05):
    """The foot of a trunk: roots that spread over the ground."""
    ph = rnd(0, 9) if ph is None else ph; q = rnd(0, 9)
    def f(a, l, p):
        e = np.exp(-max(p[2], 0) / height); return 1 + e * spread * (1 + deep / .5 * (.5 * np.sin(lobes * a + ph) + .28 * np.sin(3 * a + ph * 2.3))) + lump * np.sin(3 * a + p[2] * 1.3 + q) + lump * .7 * np.sin(5 * a - p[2] * 2.1 + q * 2)
    return f
def wood(B, tree, m, least=.012, sides=(14, 9, 6, 4, 3), foot=None, tol=.03, dark=None, uv=1.):
    """Bark tubes for the branches that are thick enough to see."""
    for P, R, c in tree.chains():
        k = R[1] if len(R) > 1 else R[0]
        if k < least and c[0] >= 0 and len(B.M): continue
        ok = np.nonzero(R >= least * .55)[0]; e = max(ok[-1] + 1 if len(ok) else 2, 2); P, R = P[:e], R[:e]; first = not len(B.M); P, R = thin(P, R, max(tol, .0) * (.5 if first else 1)); n = sides[0] if k > .16 else sides[1] if k > .08 else sides[2] if k > .035 else sides[3] if k > .018 else sides[4]
        if first and foot: # a finer foot
            h = P[:, 2] - P[0][2]; k = int(np.argmax(h > 1.1)); q = np.array([0, .1, .22, .4, .65, 1.]); a, b = P[:k + 1], h[:k + 1]; R = np.concatenate([np.interp(q, b, R[:k + 1]), R[k:]]); P = np.concatenate([np.stack([np.interp(q, b, a[:, i]) for i in range(3)], 1), P[k:]])
        B.tube(P, R, m, n, foot if first else None, dark(P) if dark else 1., uv=uv)
_stones = {}
def stone(size, seed, m='RockGranite', at=(0, 0, 0), turn=0.):
    """A small stone, cheap to make many times."""
    key = (seed % 5, m, id(bpy.data.meshes))
    try: o = _stones[key]; o.name
    except (KeyError, ReferenceError): o = _stones[key] = rock((.3, .22, .2), 40 + seed % 5, 64, m); bpy.context.scene.collection.objects.unlink(o)
    n = o.copy(); n.data = o.data.copy(); bpy.context.scene.collection.objects.link(n); return place(n, at, (0, 0, turn), tuple(a / b for a, b in zip(size, (.3, .22, .2))))
