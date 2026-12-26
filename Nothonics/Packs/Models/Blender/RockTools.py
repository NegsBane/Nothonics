"""Tools for stone that library materials cover: sculpt in high detail, lay moss, snow or ore over it, keep the outline in few triangles."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import kit
from Boulder import ball, plane, block, wide, ledges

def cut(o, by, keep=False, least=.5):
    """kit.cut for sculpted shapes, which often pass through themselves: tries other ways if too much is gone."""
    bm = bmesh.new(); bm.from_mesh(by.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(by.data); bm.free(); old = o.data.copy(); n = len(old.polygons); size = np.ptp(co(o), 0)
    for how in (dict(solver='EXACT'), dict(solver='MANIFOLD'), dict(solver='EXACT', use_self=True), dict(solver='FLOAT'), None):
        if how is None: print('## could not cut', o.name); break
        try: modify(o, 'BOOLEAN', operation='DIFFERENCE', object=by, **how)
        except Exception as e: print('## cut', how, str(e)[:80])
        if len(o.data.polygons) > n * least * .6 and np.all(np.ptp(co(o), 0) > size * least): break
        o.modifiers.clear(); o.data = old.copy()
    if not keep: bpy.data.objects.remove(by)
    return o
def box_uv(o, scale=1., shift=None):
    """Lays the texture on from six sides, upright on walls, in meters."""
    me = o.data; l = me.uv_layers.get('UVMap') or me.uv_layers.new(name='UVMap'); n = len(me.loops); vi = np.empty(n, np.int32); me.loops.foreach_get('vertex_index', vi); k = len(me.polygons); pn = np.empty(k * 3, np.float32); me.polygons.foreach_get('normal', pn); lt = np.empty(k, np.int32); me.polygons.foreach_get('loop_total', lt)
    pn = np.repeat(np.abs(pn.reshape(-1, 3)) * [1, 1.05, .9], lt, 0); a = pn.argmax(1); c = co(o)[vi] / scale; s = shift or (rnd(0, 7), rnd(0, 7)); u = np.where(a == 0, c[:, 1], c[:, 0]) + s[0] + .37 * a; v = np.where(a == 2, c[:, 1], c[:, 2]) + s[1]; l.data.foreach_set('uv', np.stack([u, v], 1).astype(np.float32).ravel()); return o
def paint(o, m): o.data.materials.clear(); o.data.materials.append(mat(m)); return o
def finish(o, m, tris, angle=42, uv=1.): decimate(o, tris); paint(o, m); box_uv(o, uv); return soften(o, angle)
def smoothed(o, times, factor=.5):
    """Where the points would be if the shape were softer."""
    x = copy(o); m = x.modifiers.new('s', 'SMOOTH'); m.factor = factor; m.iterations = times; act(x); bpy.ops.object.modifier_apply(modifier='s'); r = co(x), nrm(x); bpy.data.objects.remove(x); return r
def only(o, keep):
    """Leaves the faces that touch a chosen point."""
    bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table(); bmesh.ops.delete(bm, geom=[f for f in bm.faces if not any(keep[v.index] for v in f.verts)], context='FACES'); bm.to_mesh(o.data); bm.free(); return o
def coat(o, mask, m, high, tris, deep=.05, up=0., rough=None, soft=0, angle=50, uv=1.):
    """A layer on a dense shape where mask(points, normals) is above 0; its edge sinks into the shape."""
    x = copy(o); c, n = smoothed(o, soft) if soft else (co(x), nrm(x)); k = np.clip(mask(c, nrm(o)), 0, 1); h = high * (1 + (rough(c) if rough else 0)); put(x, c + n * (-deep + (deep + h * (1 - up)) * k)[:, None] + np.array([0, 0, 1.]) * (h * up * k)[:, None]); only(x, k > .12)
    return finish(x, m, tris, angle, uv) if len(x.data.polygons) else bpy.data.objects.remove(x)
def moss(seed, amount=.5, size=2.1, foot=0.):
    """Grows on what looks up; foot: how high it also climbs from the ground."""
    return lambda c, n: np.maximum(smooth(n[:, 2] + .55 * fbm(c * size + seed, 4, 17) + .25 * fbm(c * size * 5, 3, 18), 1.25 - amount, 1.45 - amount), smooth(foot + .5 * foot * fbm(c * 3 + seed, 3, 19) - c[:, 2], 0, .08) if foot else 0)
def tuft(c): return .8 * fbm(c * 17, 4, 22, .7)

def boulders(size, seed, dense=.02, soft=.012, cuts=15, lo=.7, hi=.93, big=.12, small=.055, foot=.12, unit=None, lump=.16):
    """A dense broken rock that fits this box, standing on 0. unit: how large it is sculpted, so that breaks fit its size."""
    u = unit or max(size) / 2.4; o = block([q / 2 / u for q in size], seed, cuts, lo, hi, soft, lump, foot=foot); remesh(o, dense); wide(o, seed, big, small, .05); return fit(o, size)
def fit(o, size, sink=0.):
    c = co(o); a, b = c.min(0), c.max(0); c = (c - (a + b) / 2) / (b - a) * np.array(size, float); c[:, 2] -= c[:, 2].min() + sink; return put(o, c)

_lib = {}
def stone(size, at, turn=None, m='RockGranite', tris=90, shape=None, sink=.12):
    """A small stone from a handful of shapes, each another way round."""
    k = (rng.randint(7) if shape is None else shape, tris)
    if k not in _lib or _lib[k].name not in bpy.data.objects:
        b = ball(1, sub=5); c = co(b) * (1 + .14 * fbm(co(b) * 1.1 + k[0] * 3, 3, k[0])[:, None]); q = np.random.RandomState(k[0] + 40)
        for i in range(11): z = q.uniform(-.9, .95); f = i * 2.4; r = math.sqrt(1 - z * z); n = np.array([r * math.cos(f), r * math.sin(f), z]); c = plane(c, n, np.max(c @ n) * q.uniform(.66, .92), .02)
        put(b, c); n = nrm(b); put(b, c + n * (.07 * chips(c * 1.9 + k[0], 41))[:, None]); decimate(b, tris); b.hide_render = True; b.name = f'form{k}'; _lib[k] = b
    s = size if not isinstance(size, (int, float)) else (size, size * rnd(.7, 1.), size * rnd(.5, .85)); t = turn or (rnd(-14, 14), rnd(-14, 14), rnd(0, 360)); o = copy(_lib[k], (0, 0, 0), t, [q / 2 for q in s]); c = co(o); c += np.array(at) - [0, 0, c[:, 2].min() + sink * s[2]]; put(o, c); o.hide_render = False; paint(o, m); box_uv(o); return soften(o, 38)
def clear():
    for o in _lib.values():
        try: bpy.data.objects.remove(o)
        except ReferenceError: pass
    _lib.clear()

def weather(o, vox, wear=1., tris=1500, m='StoneRough', seed=0, angle=38, uv=1., size=1., keep=False, round=4):
    """Old dressed stone: edges worn and knocked off, faces a little uneven. Takes any closed shapes and makes them one.
    size: how large the chips are; vox: the finest detail."""
    o = join(o) if isinstance(o, list) else o; remesh(o, vox); c, n = co(o), nrm(o); s, _ = smoothed(o, round * 3); edge = np.clip(((c - s) * n).sum(1) / vox, 0, 3); p = c / size + seed * 3.1
    hit = smooth(fbm(p * 2.3, 3, 31), -.15, .45); c = c + (s - c) * np.clip(.35 * wear + wear * hit * edge * .6, 0, 1)[:, None]; c = c - n * (wear * size * (.05 * hit * np.minimum(edge, 1.5) * (.5 + chips(p * 5, 33)) + .006 * fbm(p * 7, 4, 34) - .006 * chips(p * 9, 35)))[:, None]; put(o, c)
    return o if keep else finish(o, m, tris, angle, uv)
def crystal(r, h, at=(0, 0, 0), turn=(0, 0, 0), m='CrystalClear@main', sides=6, tip=.28, bevel=.034, rim='CrystalClear', deep=.16):
    """A six-sided crystal whose point sits off its middle; a little narrower at the foot. Dark at the root and in the middle of its
    faces, light at the tip and along the edges, which are of the material rim."""
    V = []; a0 = rnd(0, 6); rr = [r * rnd(.86, 1.12) for _ in range(sides)]; top = h * (1 - tip * rnd(.7, 1.15)); lean = (rnd(-.35, .35) * r, rnd(-.35, .35) * r)
    for z, k in ((0, .8), (h * .45, 1.), (top, .9)):
        for j in range(sides): a = a0 + j / sides * math.tau; V.append((rr[j] * k * math.cos(a), rr[j] * k * math.sin(a), z + (rnd(-.09, .09) * h if z == top else 0)))
    V.append((*lean, h)); F = [tuple(reversed(range(sides)))] + [(i * sides + j, i * sides + (j + 1) % sides, (i + 1) * sides + (j + 1) % sides, (i + 1) * sides + j) for i in range(2) for j in range(sides)] + [(2 * sides + j, 2 * sides + (j + 1) % sides, 3 * sides) for j in range(sides)]
    o = new('crystal', V, F, m)
    if bevel:
        modify(o, 'BEVEL', width=r * bevel, segments=1, limit_method='ANGLE', angle_limit=.3); o.data.materials.append(mat(rim)); bm = bmesh.new(); bm.from_mesh(o.data); big = [f for f in bm.faces if f.calc_area() > r * h * .06]
        for f in bm.faces: f.material_index = 0 if f in big or f.calc_center_median().z < h * .08 else 1
        l = bm.verts.layers.float.new('inner'); bmesh.ops.inset_individual(bm, faces=big, thickness=r * .16, use_even_offset=True)
        for f in big:
            for v in f.verts: v[l] = rnd(.55, .8)
        bm.to_mesh(o.data); bm.free()
    c = co(o); k = np.clip(c[:, 2] / h, 0, 1); t = (deep + (1 - deep) * smooth(k, -.05, .85)) * (.82 if rim == 'CrystalClear' and bevel else 1.); a = o.data.attributes.get('inner')
    if a: v = np.empty(len(c), np.float32); a.data.foreach_get('value', v); t *= np.where(v > 0, v, 1.); o.data.attributes.remove(a)
    o.data.attributes.new('tone', 'FLOAT', 'POINT').data.foreach_set('value', t.astype(np.float32)); box_uv(o); soften(o, 12); return place(o, at, turn)
def out(at, h, spread, turn=0.):
    """The turn that leans a thing away from the middle."""
    a = math.atan2(at[1], at[0]); return (0, spread, math.degrees(a) + turn)
def lean(o, at, tilt, way): 
    """Tilts by some degrees towards a direction (degrees around z), then moves."""
    m = Matrix.Translation(at) @ Matrix.Rotation(math.radians(way), 4, 'Z') @ Matrix.Rotation(math.radians(tilt), 4, 'Y') @ Matrix.Rotation(math.radians(-way), 4, 'Z'); o.data.transform(m); o.data.update(); return o

def want(name): return not ARGS or any(name.startswith(a) for a in ARGS)
def run(kinds, seed=100):
    """kinds: name -> (function of the version, how many)."""
    for j, (name, (f, count)) in enumerate(kinds.items()):
        for n in range(1, count + 1):
            if want(f'{name}_{n}'): _lib.clear(); reset(seed + j * 17 + n); f(n)
def save(path, solid, *more, name=None, **s):
    """One node of all that never moves, then the other nodes and empties."""
    clear(); objs = [join([o for o in solid if o], name or path.split('/')[-1].rsplit('_', 1)[0])] + [o for o in more if o]; return ship(path, objs, **s)

# ---------------------------------------------------------------- a meadow from above, for what has grass on it
def grass_material(name='Rocks_Grass', px=512, meters=1.6):
    d = os.path.join(ASSETS, 'Materials', name)
    if os.path.exists(os.path.join(d, 'material.json')): return name
    os.makedirs(d, exist_ok=True); q = np.random.RandomState(5); h = np.zeros((px, px), np.float32); tone = np.zeros((px, px, 3), np.float32); X, Y = np.meshgrid(np.arange(px) / px, np.arange(px) / px); P = np.stack([X.ravel(), Y.ravel(), 0 * X.ravel()], 1)
    soil = fbm(P * [8, 8, 1], 5, 3, wrap=(8, 8, 8)).reshape(px, px); tone[:] = np.array([.035, .035, .014]) * (1 + .4 * soil)[..., None]; far = fbm(P * [3, 3, 1], 3, 9, wrap=(3, 3, 3)).reshape(px, px)
    for i in range(5200):
        x, y = q.uniform(0, px, 2); a = q.uniform(0, math.tau); n = int(q.uniform(12, 30)); b = q.uniform(-.05, .05); w = q.uniform(1., 2.1); f = far[int(y), int(x)]; g = np.array([.085, .135, .022]) * q.uniform(.6, 1.35) + np.array([.09, .055, .008]) * max(0, f * 1.4 + q.uniform(-.25, .25)); lift = .25 + .6 * i / 5200
        for t in range(n):
            a += b; x += math.cos(a); y += math.sin(a); r = w * (1 - (t / n) ** 2) + .3; k = int(r) + 1; z = lift + .3 * math.sin(t / n * 3)
            for dy in range(-k, k + 1):
                for dx in range(-k, k + 1):
                    s = math.hypot(dx, dy)
                    if s <= r: u, v = int(x + dx) % px, int(y + dy) % px; zz = z - .12 * (s / r) ** 2; 
                    else: continue
                    if zz > h[v, u]: h[v, u] = zz; tone[v, u] = g * (.55 + .6 * t / n) * (1 - .25 * s / r)
    def write(a, kind, srgb, quality):
        i = bpy.data.images.new(kind, px, px, alpha=False); i.colorspace_settings.name = 'sRGB' if srgb else 'Non-Color'
        if srgb: a = np.where(a < .0031308, a * 12.92, 1.055 * np.maximum(a, 1e-6) ** (1 / 2.4) - .055)
        i.pixels.foreach_set(np.concatenate([np.clip(a, 0, 1), np.ones((px, px, 1))], 2).astype(np.float32).ravel()); i.file_format = 'JPEG'; i.save(filepath=os.path.join(d, kind + '.jpg'), quality=quality); bpy.data.images.remove(i)
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 3.; gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 3.; nn = np.stack([-gx, -gy, np.ones_like(h)], 2); nn /= np.linalg.norm(nn, axis=2, keepdims=True)
    write(tone, 'Color', True, 86); write(nn * .5 + .5, 'Normal', False, 86); write(np.stack([.35 + .65 * h / h.max(), .82 + 0 * h, 0 * h], 2), 'ORM', False, 80); json.dump({'meters': meters}, open(os.path.join(d, 'material.json'), 'w')); return name
def grass(at, count=10, h=.22, spread=.1, m='Moss'):
    """A tuft of blades, each two sided."""
    V = []; F = []; U = []
    for i in range(count):
        a = rnd(0, math.tau); r = rnd(0, spread); x, y = at[0] + r * math.cos(a), at[1] + r * math.sin(a); l = h * rnd(.6, 1.1); b = rnd(.2, .7) * l; w = .008 + .016 * h; s, t = -math.sin(a) * w, math.cos(a) * w; k = len(V); z = at[2] - .02
        V += [(x - s, y - t, z), (x + s, y + t, z), (x + s * .7 + math.cos(a) * b * .35, y + t * .7 + math.sin(a) * b * .35, z + l * .6), (x - s * .7 + math.cos(a) * b * .35, y - t * .7 + math.sin(a) * b * .35, z + l * .6), (x + math.cos(a) * b, y + math.sin(a) * b, z + l)]
        for f in ((0, 1, 2, 3), (3, 2, 4), (3, 2, 1, 0), (4, 2, 3)): F.append([k + j for j in f]); U += [((j % 2) * .1 + i * .13, V[k + j][2] - z + i * .1) for j in f]
    o = new('grass', V, F, m, U); o.data.attributes.new('blade', 'FLOAT', 'POINT').data.foreach_set('value', np.tile([.6, .6, .85, .85, 1.], count).astype(np.float32)); return o
def light_grass(objs):
    """Blades shade each other too much: they get dark only at their foot. After shade()."""
    for o in objs:
        a = o.data.attributes.get('tone') if o.type == 'MESH' else None
        if a:
            n = len(o.data.vertices); b = np.empty(n, np.float32); a.data.foreach_get('value', b); l = o.data.color_attributes['Color']; c = np.empty(n * 4, np.float32); l.data.foreach_get('color', c); c = c.reshape(-1, 4); k = b > 0
            c[k, :3] = (c[k, :3] ** .5) * b[k, None] ** np.array([1.15, 1., .8]); l.data.foreach_set('color', c.ravel()); o.data.attributes.remove(a) # roots lean to deep blue
        a = o.data.attributes.get('blade') if o.type == 'MESH' else None
        if not a: continue
        n = len(o.data.vertices); b = np.empty(n, np.float32); a.data.foreach_get('value', b); l = o.data.color_attributes['Color']; c = np.empty(n * 4, np.float32); l.data.foreach_get('color', c); c = c.reshape(-1, 4); k = b > 0; c[k, :3] = b[k, None]; l.data.foreach_set('color', c.ravel()); o.data.attributes.remove(a)
def ship(path, objs, **s): light_grass(shade([o for o in objs if o.type == 'MESH'], **s)); return export(path, objs, shaded=False)
