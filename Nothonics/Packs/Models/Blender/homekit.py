"""More tools for what stands and lies in houses: cloth, books, bottles, food, straps and carved pictures. Uses kit.py.

A script says @kind('Furniture/Stool', 4) before a function that builds version v; run() makes all, or those named on the command line
(Stool, or Stool_2). All that the function leaves in the scene becomes one node; node() keeps something apart, so that it can move."""
import json, struct, traceback, zlib
import kit
from kit import *
KINDS = {}; FAILED = []
def kind(path, versions, pieces=False, **shading):
    def put_in(f): KINDS[path] = (f, versions, pieces, shading); return f
    return put_in
def run():
    for path, (f, n, pieces, shading) in KINDS.items():
        for v in range(1, n + 1):
            short = path.split('/')[1]
            if ARGS and short not in ARGS and f'{short}_{v}' not in ARGS: continue
            reset(zlib.crc32(path.encode()) % 9973 + v * 17)
            try: f(v)
            except Exception: t = traceback.format_exc().strip().split('\n'); print('!!', path, v, '|', ' | '.join(q.strip()[:150] for q in t[-7:]), flush=True); FAILED.append(path); continue
            s = bpy.context.scene; bpy.context.view_layer.update()
            mesh = [o for o in s.objects if o.type == 'MESH']; marks = [o for o in s.objects if o.type == 'EMPTY']
            still = [o for o in mesh if not o.get('node')]; moving = [o for o in mesh if o.get('node')]
            if pieces:
                for i, o in enumerate(still): o.name = o.data.name = f"{o.name.split('.')[0]}{i + 1}"
                if len(mesh) > 32: print('##', path, v, 'has', len(mesh), 'pieces')
            elif still: still = [join(still, 'body')]
            for o in still + moving:
                tidy(o)
                if pieces and not solid(o): print('##', path, v, o.name, 'is not closed')
            if pieces: out = export(f'{path}_{v}', still + moving + marks, **shading)
            else: shade(still + moving, **shading); prune(still, moving, shading.get('ground', True)); out = export(f"{path}_{v}", still + moving + marks, shaded=False)
            slim(out); print("   ", round(os.path.getsize(out) / 1024), "KB after", flush=True)
    if FAILED: sys.exit(1)
def tidy(o):
    """Loose points and flat faces away, all names of materials once."""
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=[v for v in bm.verts if v.is_boundary], dist=2e-6); bmesh.ops.dissolve_degenerate(bm, dist=1e-6, edges=bm.edges); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); seen = set(); bm.faces.index_update()
    for f in bm.faces: # closed pieces that are inside out are turned
        if f.index in seen: continue
        seen.add(f.index); part = [f]; closed = True
        for q in part:
            for e in q.edges:
                if len(e.link_faces) != 2: closed = False
                for g in e.link_faces:
                    if g.index not in seen: seen.add(g.index); part.append(g)
        if closed and sum(q.normal.dot(q.calc_center_median() - f.verts[0].co) * q.calc_area() for q in part) < 0: bmesh.ops.reverse_faces(bm, faces=part)
    bm.to_mesh(o.data); bm.free()
CLEAR = ('Glass', 'Water', 'CrystalClear', 'Web', 'Plants_', 'Creatures_') # one sees through these
def prune(still, moving, ground):
    """Takes faces away that nobody can see: from which no ray gets out. Doors and lids may be open, so they hide nothing but themselves."""
    g = (1 + 5 ** .5) / 2; N = 56; D = [Vector((math.cos(math.tau * i / g) * math.sqrt(1 - z * z), math.sin(math.tau * i / g) * math.sqrt(1 - z * z), z)) for i in range(N) for z in [1 - (i + .5) / N]]
    box = [o.matrix_world @ Vector(q) for o in still + moving for q in o.bound_box]; floor = min(q.z for q in box); ground = ground and max(max(q[k] for q in box) - min(q[k] for q in box) for k in range(3)) > .65 # small things may be turned around in the hand
    for group in [still] + [[o] for o in moving]:
        V = []; T = []
        for o in group:
            clear = [bool(m) and m.name.startswith(CLEAR) for m in o.data.materials] or [False]; b = len(V); V += [o.matrix_world @ v.co for v in o.data.vertices]; T += [tuple(b + i for i in f.vertices) for f in o.data.polygons if not clear[min(f.material_index, len(clear) - 1)]]
        if ground: b = len(V); V += [Vector((x, y, floor - .002)) for x, y in ((-50, -50), (50, -50), (50, 50), (-50, 50))]; T.append((b, b + 1, b + 2, b + 3))
        if not T: continue
        tree = BVHTree.FromPolygons(V, T)
        for o in group:
            bm = bmesh.new(); bm.from_mesh(o.data); gone = []; wrong = []
            for f in bm.faces:
                if f.calc_area() < 1e-12: continue
                n = f.normal; turn = Vector((0, 0, 1)).rotation_difference(n); dirs = [turn @ d for d in D]; m = f.calc_center_median(); c = [v.co for v in f.verts]; pts = [m] + [q.lerp(m, .06) for q in c] + [((c[i - 1] + c[i]) / 2).lerp(m, .06) for i in range(len(c))]
                if f.calc_area() > .01: pts += [q.lerp(m, .5) for q in c] + [((c[i - 1] + c[i]) / 2).lerp(m, .5) for i in range(len(c))]
                e = min(6e-4, math.sqrt(f.calc_area()) * .1); w = o.matrix_world
                if all(tree.ray_cast(w @ (p + n * e), d)[0] is not None for p in pts for d in dirs): (gone if all(tree.ray_cast(w @ (p - n * e), -d)[0] is not None for p in pts[:1] for d in dirs) else wrong).append(f) # a thin sheet that is inside out is turned
            bad = set(wrong); seen = set()
            for f in wrong: # only whole pieces are turned
                if f in seen: continue
                seen.add(f); part = [f]
                for q in part:
                    for e in q.edges:
                        for g in e.link_faces:
                            if g not in seen: seen.add(g); part.append(g)
                if len(part) > 3 and sum(q in bad for q in part) > .5 * len(part): print('## turned', len(part), 'faces of', o.data.materials[f.material_index].name); bmesh.ops.reverse_faces(bm, faces=part); bad -= set(part); gone = [q for q in gone if q not in set(part)]
            wrong = list(bad)
            gone += wrong
            bmesh.ops.delete(bm, geom=gone, context='FACES'); bm.to_mesh(o.data); bm.free()
def slim(path):
    """Writes the vertex colors of a .glb with 8 bits each instead of 16."""
    d = open(path, 'rb').read(); n = struct.unpack('<I', d[12:16])[0]; j = json.loads(d[20:20 + n]); data = d[28 + n:]; views = j['bufferViews']; blob = [data[v.get('byteOffset', 0):v.get('byteOffset', 0) + v['byteLength']] for v in views]
    for a in {p['attributes']['COLOR_0'] for m in j['meshes'] for p in m['primitives'] if 'COLOR_0' in p['attributes']}:
        a = j['accessors'][a]
        if a['componentType'] != 5123 or a['type'] != 'VEC4' or a.get('byteOffset') or 'byteStride' in views[a['bufferView']]: continue
        q = np.frombuffer(blob[a['bufferView']], np.uint16)[:a['count'] * 4]; blob[a['bufferView']] = np.round(q / 257).astype(np.uint8).tobytes(); a['componentType'] = 5121; a.pop('min', 0); a.pop('max', 0)
    out = b''
    for v, b in zip(views, blob): v['byteOffset'] = len(out); v['byteLength'] = len(b); out += b + b'\0' * (-len(b) % 4)
    j['buffers'][0]['byteLength'] = len(out); t = json.dumps(j, separators=(',', ':')).encode(); t += b' ' * (-len(t) % 4)
    with open(path, 'wb') as f: f.write(struct.pack('<4sII', b'glTF', 2, 28 + len(t) + len(out)) + struct.pack('<I4s', len(t), b'JSON') + t + struct.pack('<I4s', len(out), b'BIN\0') + out)
def board(size, at=(0, 0, 0), turn=(0, 0, 0), mat='WoodOak', along='x', bevel=.008, wear=.004, cuts=2, name='board'):
    """Like the kit's, with fewer points where the board is short."""
    l = size['xyz'.index(along)]; return kit.board(size, at, turn, mat, along, bevel, wear, min(cuts, 0 if l < .22 else 1 if l < .5 else cuts), name)
def node(name, objs, at=(0, 0, 0)):
    o = join(list(objs), name); o['node'] = 1; return pivot(o, at)
def since(): return set(bpy.context.scene.objects)
def added(before): return [o for o in bpy.context.scene.objects if o not in before and o.type == 'MESH']
def group(f, *a, at=(0, 0, 0), turn=(0, 0, 0), scale=1., **k):
    """Builds something and moves all of it."""
    b = since(); f(*a, **k); g = added(b)
    for o in g: place(o, at, turn, scale)
    return g
def ring(n, r=1., start=0.): return [(r * math.cos(start + i * math.tau / n), r * math.sin(start + i * math.tau / n), start + i * math.tau / n) for i in range(n)]

# ---------------------------------------------------------------- flat outlines
def round_line(points, steps=6, closed=True):
    """A soft closed line through these (x, y)."""
    P = [np.array(p, float) for p in points]; n = len(P); out = []
    for i in range(n if closed else n - 1):
        a, b, c, d = (P[(i - 1) % n], P[i], P[(i + 1) % n], P[(i + 2) % n]) if closed else (P[max(i - 1, 0)], P[i], P[i + 1], P[min(i + 2, n - 1)])
        for s in range(steps): t = s / steps; out.append(tuple(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3)))
    return out if closed else out + [tuple(P[-1])]
def stroke(points, widths, steps=5):
    """A line with thickness as an outline: twigs, antlers, stems, waves."""
    L = np.array(round_line(points, steps, False)); w = np.interp(np.linspace(0, 1, len(L)), np.linspace(0, 1, len(widths)), widths) if not isinstance(widths, (int, float)) else np.full(len(L), widths)
    t = np.gradient(L, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]; n = np.stack([-t[:, 1], t[:, 0]], 1) * w[:, None] / 2; return [tuple(p) for p in np.concatenate([L + n, (L - n)[::-1]])]
def disc(r, n=20, at=(0, 0), rz=None): return [(at[0] + r * math.cos(i * math.tau / n), at[1] + (rz or r) * math.sin(i * math.tau / n)) for i in range(n)]
def mirror(o): return [(-x, y) for x, y in reversed(o)]
def fit(o, at=(0, 0), scale=1., turn=0.):
    a = math.radians(turn); c, s = math.cos(a) * scale, math.sin(a) * scale; return [(at[0] + x * c - y * s, at[1] + x * s + y * c) for x, y in o]
def ccw(o): return list(o) if sum(o[i - 1][0] * o[i][1] - o[i][0] * o[i - 1][1] for i in range(len(o))) > 0 else list(reversed(o))
def lean(o):
    """Without points that hardly bend the line."""
    p = [np.array(q, float) for q in o]; big = max(np.ptp(np.array(p), 0)) * .0035; i = 0; still = 0
    while len(p) > 6 and still < len(p):
        a, b, c = p[i - 1], p[i % len(p)], p[(i + 1) % len(p)]; d = c - a; l = np.hypot(*d); e = abs(d[0] * (b - a)[1] - d[1] * (b - a)[0]) / l if l > 1e-9 else 1
        if e < big and l < big * 90: p.pop(i % len(p)); still = 0; i = i % max(1, len(p))
        else: still += 1; i = (i + 1) % len(p)
    return [tuple(q) for q in p]
def prism(outline, thick, at=(0, 0, 0), turn=(0, 0, 0), mat='WoodOak', bevel=.004, along='z', name='shape', back=False, seg=1):
    """An outline (x, z) as a board that looks to the front, -y; its middle is at y = 0 (back: it stands on y = 0 and comes forward)."""
    p = lean(ccw(outline)); n = len(p); h = thick / 2; k = -h if back else 0
    V = [(x, -h + k, z) for x, z in p] + [(x, h + k, z) for x, z in p]; F = [tuple(range(n)), tuple(reversed(range(n, 2 * n)))] + [(j, i, i + n, j + n) for i in range(n) for j in [(i + 1) % n]]
    o = new(name, V, F, mat)
    if bevel: modify(o, 'BEVEL', width=bevel, segments=seg, limit_method='ANGLE', angle_limit=.7)
    grain_uv(o, along); soften(o, 38 if seg == 1 else 50); return place(o, at, turn)

# ---------------------------------------------------------------- pictures from few shapes, about 1 high, middle at 0: for signs, carvings and weavings. Each: list of (slot, outline)
def picture(name):
    S = []; add = lambda slot, *o: S.extend((slot, q) for q in o)
    leaf = lambda x, y, s, a: fit(round_line([(0, 0), (.32, .3), (.3, .7), (0, 1.1), (-.3, .7), (-.32, .3)], 3), (x, y), s, a)
    if name == 'tree':
        add('trim', round_line([(-.2, -.5), (-.08, -.42), (-.055, -.2), (-.05, .1), (.05, .1), (.055, -.2), (.08, -.42), (.2, -.5), (.06, -.47), (0, -.5), (-.06, -.47)], 3))
        for x, y, w in ((-.36, .2, .05), (.36, .2, .05), (-.24, .4, .045), (.24, .4, .045), (0, .46, .05), (-.4, .0, .035), (.4, .0, .035)): add('trim', stroke([(0, -.12 if y < .1 else 0), (x * .45, y * .45 + .02), (x, y)], [w, w * .7, .012]))
        for i, (x, y) in enumerate(((-.36, .22), (.36, .22), (-.24, .4), (.24, .4), (0, .44), (-.42, .02), (.42, .02), (-.2, .2), (.2, .2), (-.12, .34), (.12, .34), (0, .24))):
            for a in (-70, 0, 70): add('main' if (i + a) % 2 else 'accent', leaf(x, y, .115, a + x * -60))
    elif name == 'sun':
        for i in range(16):
            a = i * 22.5; long = i % 2 == 0; add('trim' if long else 'accent', fit(round_line([(-.045, .27), (.045, .27), (.02 if long else .03, .4), (.03 if long else 0, .5 if long else .42), (-.03 if long else 0, .42)], 3), turn=a))
        add('trim', disc(.25, 28)); add('accent', stroke([(math.cos(q) * .19, math.sin(q) * .19) for q in np.linspace(0, math.tau, 15)], .018, 2))
        add('main', fit(round_line([(-.05, 0), (0, .022), (.05, 0), (0, -.022)], 3), (-.085, .05)), fit(round_line([(-.05, 0), (0, .022), (.05, 0), (0, -.022)], 3), (.085, .05)), stroke([(-.09, -.08), (0, -.115), (.09, -.08)], [.01, .03, .01]), stroke([(0, .06), (.015, -.02), (-.012, -.03)], .014))
    elif name == 'stag':
        add('trim', round_line([(-.36, .06), (-.3, .13), (-.12, .115), (.05, .13), (.15, .2), (.22, .33), (.29, .37), (.41, .3), (.41, .26), (.31, .25), (.3, .15), (.24, .02), (.16, -.06), (-.05, -.075), (-.22, -.06), (-.33, -.06)], 4))
        for p in ([(-.31, .04), (-.35, -.13), (-.3, -.25), (-.34, -.48), (-.29, -.5)], [(-.25, .0), (-.24, -.14), (-.2, -.27), (-.225, -.48), (-.175, -.5)], [(.17, .02), (.16, -.16), (.15, -.3), (.14, -.48), (.19, -.5)], [(.22, .04), (.27, -.1), (.35, -.17), (.29, -.27), (.325, -.31)]): add('trim', stroke(p, [.12, .07, .04, .03, .035]))
        add('trim', stroke([(-.35, .08), (-.41, .07), (-.42, .01)], [.05, .05, .01]), stroke([(.22, .33), (.15, .37), (.12, .345)], [.05, .04, .005]))
        for d in (0, .06):
            add('accent', stroke([(.25 + d * .3, .35), (.17 + d, .43), (.13 + d * 2, .56), (.2 + d * 2.2, .68)], [.03, .026, .02, .006]))
            for a, b in (((.165, .44), (.05, .52)), ((.135, .54), (.04, .65)), ((.2, .4), (.27, .5))): add('accent', stroke([(a[0] + d * 1.3, a[1]), ((a[0] + b[0]) / 2 + d * 1.5, (a[1] + b[1]) / 2 - .012), (b[0] + d * 2, b[1])], [.02, .016, .004]))
    elif name == 'river':
        for i, y in enumerate((-.42, -.3, -.18)): add(('main', 'accent', 'main')[i], stroke([(x, y + .035 * math.sin(x * 14 + i * 2)) for x in np.linspace(-.5, .5, 13)], .07, 3))
        add('trim', round_line([(-.5, -.1), (-.32, .18), (-.22, .1), (-.02, .42), (.14, .16), (.24, .26), (.5, -.1), (.2, -.12), (-.2, -.12)], 2)); add('main', [(-.13, .24), (-.02, .43), (.075, .26), (.03, .22), (-.01, .27), (-.06, .2)]); add('accent', disc(.085, 18, (.32, .42)))
    elif name == 'fish':
        add('trim', round_line([(-.46, .02), (-.36, .13), (-.1, .2), (.14, .15), (.3, .03), (.47, .17), (.42, 0), (.47, -.17), (.3, -.03), (.14, -.13), (-.1, -.18), (-.36, -.08)], 4)); add('accent', round_line([(-.12, .18), (0, .3), (.12, .27), (.08, .15)], 3), round_line([(-.08, -.16), (.03, -.27), (.1, -.24), (.06, -.13)], 3), stroke([(-.27, .13), (-.22, .02), (-.27, -.09)], [.01, .025, .01]), disc(.026, 10, (-.35, .045)))
        for i in range(3): add('main', stroke([(-.1 + i * .11, .1 - .01 * i), (-.055 + i * .11, .0), (-.1 + i * .11, -.09 + .01 * i)], [.006, .02, .006]))
    elif name == 'loaf':
        add('trim', round_line([(-.46, -.12), (-.44, .08), (-.25, .22), (0, .27), (.25, .22), (.44, .08), (.46, -.12), (.3, -.2), (0, -.22), (-.3, -.2)], 4))
        for i in range(3): add('accent', fit(round_line([(-.035, -.12), (.035, 0), (.05, .14), (-.03, .02)], 3), (-.2 + .2 * i, .05), 1, -12))
    elif name == 'anvil': add('trim', round_line([(-.5, .19), (-.3, .23)], 1, False) + [(-.18, .24), (.4, .24), (.4, .1), (.17, .06), (.1, -.04), (.13, -.14), (.27, -.2), (.27, -.3), (-.27, -.3), (-.27, -.2), (-.13, -.14), (-.1, -.04), (-.14, .06), (-.33, .1)])
    elif name == 'bottle':
        add('trim', round_line([(-.07, .5), (-.07, .24), (-.12, .16), (-.21, .06), (-.22, -.2), (-.2, -.42), (0, -.46), (.2, -.42), (.22, -.2), (.21, .06), (.12, .16), (.07, .24), (.07, .5)], 3)); add('accent', [(-.095, .4), (.095, .4), (.095, .34), (-.095, .34)], round_line([(-.17, -.02), (0, .0), (.17, -.02), (.17, -.32), (0, -.35), (-.17, -.32)], 3)); add('main', *[disc(.04, 10, p) for p in ((0, -.1), (-.045, -.17), (.045, -.17), (0, -.24))])
    elif name == 'boot':
        add('trim', round_line([(-.24, .44), (.08, .47), (.09, .1), (.14, -.08), (.36, -.16), (.44, -.27), (.43, -.33), (.1, -.35), (-.23, -.34), (-.25, -.1), (-.21, .1)], 4)); add('accent', [(-.25, .46), (.1, .49), (.1, .36), (-.24, .33)], [(-.25, -.36), (.45, -.35), (.45, -.41), (.02, -.41), (.0, -.38), (-.04, -.44), (-.24, -.44)])
        for i in range(3): add('main', stroke([(-.02, .24 - i * .11), (.11, .27 - i * .11)], .025, 1))
    elif name == 'bed':
        add('trim', [(-.48, .28), (-.41, .28), (-.41, -.3), (-.48, -.3)], [(.41, .06), (.48, .06), (.48, -.3), (.41, -.3)], [(-.42, -.08), (.42, -.08), (.42, -.18), (-.42, -.18)]); add('main', round_line([(-.39, -.075), (.4, -.075), (.4, .03), (.28, .08), (-.05, .1), (-.13, .03), (-.39, .02)], 3)); add('accent', round_line([(-.38, .02), (-.36, .13), (-.24, .14), (-.15, .09), (-.17, .02)], 3)); add('trim', fit(round_line([(.12, .13), (0, .17), (-.12, .1), (-.14, -.02), (-.06, -.13), (.08, -.14), (-.02, -.04), (-.01, .06)], 3), (.12, .3)))
    elif name == 'bird':
        add('trim', round_line([(-.42, .16), (-.3, .25), (-.18, .22), (.02, .06), (.3, .0), (.5, -.12), (.26, -.12), (.02, -.17), (-.18, -.08), (-.28, .08)], 4), stroke([(-.05, -.12), (-.06, -.3), (-.12, -.31)], .02), stroke([(.04, -.14), (.03, -.3), (-.03, -.31)], .02)); add('accent', round_line([(-.14, .1), (.04, .3), (.4, .34), (.24, .2), (.34, .16), (.12, .02), (-.05, -.02)], 4)); add('main', disc(.022, 8, (-.3, .17)))
    elif name == 'moon':
        add('trim', round_line([(.16, .42), (-.12, .4), (-.36, .18), (-.38, -.14), (-.18, -.38), (.14, -.43), (-.06, -.26), (-.14, 0), (-.05, .26)], 4))
        for x, y, r in ((.24, .12, .14), (.38, -.22, .08), (.12, -.14, .06)): add('accent', [(x + (r if i % 2 == 0 else r * .38) * math.sin(i * math.pi / 5), y + (r if i % 2 == 0 else r * .38) * math.cos(i * math.pi / 5)) for i in range(10)])
    elif name == 'flower':
        for i in range(8): add('trim' if i % 2 else 'accent', fit(leaf(0, .1, .36, 0), turn=i * 45))
        add('main', disc(.13, 16))
    elif name == 'crown': add('trim', [(-.4, -.25), (-.46, .2), (-.24, .0), (-.12, .3), (0, .04), (.12, .3), (.24, 0), (.46, .2), (.4, -.25)]); add('accent', *[disc(.045, 10, p) for p in ((-.46, .24), (-.12, .34), (.12, .34), (.46, .24), (0, -.12), (-.22, -.13), (.22, -.13))])
    elif name == 'mountain': add('trim', [(-.5, -.3), (-.22, .2), (-.12, .06), (.08, .42), (.24, .1), (.32, .2), (.5, -.3)]); add('main', [(-.02, .23), (.08, .42), (.165, .25), (.11, .18), (.07, .25), (.03, .17)])
    elif name == 'mug': add('trim', round_line([(-.26, .3), (.2, .3), (.2, -.38), (-.26, -.38)], 1), stroke([(.18, .18), (.4, .14), (.42, -.12), (.18, -.24)], .07)); add('accent', round_line([(-.32, .26), (-.3, .4), (-.16, .43), (-.05, .5), (.1, .42), (.24, .4), (.26, .28), (.15, .22), (.12, .1), (.04, .21), (-.12, .22), (-.18, .08), (-.24, .2)], 3))
    return S
def relief(name, size, at, depth=.02, mats=None, wood='WoodPale', turn=(0, 0, 0), bevel=None):
    """A picture carved from thin pieces, on a board whose front is at `at`. mats: slot to material."""
    mats = mats or {}; b = since()
    for i, (slot, o) in enumerate(picture(name)):
        d = depth * {'trim': .7, 'accent': 1., 'main': 1.15}.get(slot, .8) + .0004 * (i % 5); prism(fit(o, scale=size), d, mat=mats.get(slot, wood), bevel=(bevel or min(depth * .35, .006)), back=True)
    for o in added(b): place(o, at, turn)
    return added(b)

# ---------------------------------------------------------------- cloth
def sheet(nx, ny, f, size, mat='Cloth@main', thick=.004, name='cloth', both=True, angle=70):
    """Cloth by a formula: f(u, v) for whole arrays, 0 to 1, gives x, y, z. size: meters across and along, for the texture. Its front is where u, v turn left."""
    u, v = np.meshgrid(np.linspace(0, 1, nx + 1), np.linspace(0, 1, ny + 1)); u, v = u.ravel(), v.ravel(); V = np.stack([np.broadcast_to(np.asarray(q, float), u.shape) for q in f(u, v)], 1); F = []; U = []
    s = (rnd(0, 5), rnd(0, 5))
    for j in range(ny):
        for i in range(nx):
            q = [j * (nx + 1) + i, j * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i]; F.append(q); U += [(u[k] * size[0] + s[0], v[k] * size[1] + s[1]) for k in q]
    o = new(name, V, F, mat, U)
    if thick: modify(o, 'SOLIDIFY', thickness=thick, offset=0.)
    return soften(o, angle)
def patch(outline, f, scale=1., lift=.003, mat='Cloth@trim', cell=.09, cuts=True):
    """Lays a flat picture (outline in meters from the lower left, u = x, v = y) on a cloth of the same formula: f(x, y) gives points, lift comes out of the cloth. cuts='x': only the folds that run upwards are followed."""
    p = ccw(outline); o = new('patch', [(x, y, 0) for x, y in p], [tuple(range(len(p)))]); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces[:])
    q = np.array(p)
    if cuts:
        for a in (0, 1) if cuts != 'x' else (0,):
            for k in range(int(math.ceil(q[:, a].min() / cell)), int(q[:, a].max() / cell) + 1):
                n = (1, 0, 0) if a == 0 else (0, 1, 0); bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=tuple(np.array(n) * k * cell), plane_no=n)
        bmesh.ops.dissolve_limit(bm, angle_limit=.001, verts=[v for v in bm.verts if abs(v.co.x / cell - round(v.co.x / cell)) > 1e-4 and abs(v.co.y / cell - round(v.co.y / cell)) > 1e-4 and not v.is_boundary], edges=[]); bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.normal_update(); bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.normal.z <= 0], context='FACES') # where a line crosses itself
    bm.to_mesh(o.data); bm.free(); c = co(o); e = 1e-3; at = lambda a, b: np.stack([np.broadcast_to(np.asarray(z, float), a.shape) for z in f(a, b)], 1); x, y = c[:, 0], c[:, 1]
    P = at(x, y); n = np.cross(at(x + e, y) - P, at(x, y + e) - P); n /= np.linalg.norm(n, axis=1)[:, None] + 1e-12
    l = o.data.uv_layers.new(name='UVMap')
    for i, lp in enumerate(o.data.loops): l.data[i].uv = (x[lp.vertex_index] + .3, y[lp.vertex_index] + .7)
    put(o, P + n * lift); o.data.flip_normals() if lift < 0 else None; o.data.materials.append(globals()['mat'](mat)); return soften(o, 70)
def edge_strip(f, w, h, width, inset=0., mat='Cloth@trim', lift=.003, n=16):
    """A woven border around a cloth of w x h meters."""
    a, b = inset, inset + width; line = lambda p, q, r, s: [tuple(np.array(p) + (np.array(q) - p) * i / n) for i in range(n + 1)] + [tuple(np.array(r) + (np.array(s) - r) * i / n) for i in range(n + 1)]
    for o in (line((a, a), (w - a, a), (w - b, b), (b, b)), line((w - a, a), (w - a, h - a), (w - b, h - b), (w - b, b)), line((w - a, h - a), (a, h - a), (b, h - b), (w - b, h - b)), line((a, h - a), (a, a), (b, b), (b, h - b))): patch(o, f, lift=lift, mat=mat)
def drape(o, hard, frames=45, wind=0., bend=.5, pin=None, collide=.008, own=False):
    """Lets a cloth fall over things by Blender's simulation. pin: function of the points, 1 where it is held."""
    s = bpy.context.scene; s.frame_start = 1; s.frame_end = frames
    for h in hard: h.modifiers.new('c', 'COLLISION'); h.collision.thickness_outer = collide; h.collision.cloth_friction = 12
    m = o.modifiers.new('cloth', 'CLOTH'); c = m.settings; c.quality = 6; c.mass = .3; c.bending_stiffness = bend; c.tension_stiffness = c.compression_stiffness = 15; c.air_damping = 2; m.collision_settings.distance_min = .006; m.collision_settings.use_self_collision = own; m.point_cache.frame_end = frames
    if pin is not None: g = o.vertex_groups.new(name='pin'); w = pin(co(o)); [g.add([i], float(q), 'REPLACE') for i, q in enumerate(w) if q > 0]; c.vertex_group_mass = 'pin'
    for i in range(1, frames + 1): s.frame_set(i)
    d = bpy.context.evaluated_depsgraph_get(); me = bpy.data.meshes.new_from_object(o.evaluated_get(d)); o.modifiers.clear(); o.vertex_groups.clear(); o.data = me
    for h in hard: h.modifiers.clear()
    s.frame_set(1); return o
def flat_cloth(w, d, z, mat='Wool@main', n=.05, at=(0, 0), turn=0.): o = sheet(int(w / n), int(d / n), lambda u, v: ((u - .5) * w, (v - .5) * d, 0 * u), (w, d), mat, 0); return place(o, (*at, z), (0, 0, turn))
def thicken(o, t=.008, triangles=0):
    if triangles: decimate(o, triangles)
    modify(o, 'SOLIDIFY', thickness=t, offset=1.); return soften(o, 70)
def pillow(size, at=(0, 0, 0), turn=(0, 0, 0), mat='Linen', dent=.25, name='pillow', n=10, seed=0):
    """Stuffed cloth with a seam and pulled corners."""
    a = np.linspace(-1, 1, n + 1); V = []; F = []; U = []; idx = {}
    for s in (1, -1):
        for j in range(n + 1):
            for i in range(n + 1):
                x, y = a[i], a[j]; rim = max(abs(x), abs(y)) > .999
                if rim and s < 0: idx[s, i, j] = idx[1, i, j]; continue
                h = ((1 - x ** 4) * (1 - y ** 4)) ** .45; pull = 1 - .07 * (1 - abs(x) ** 2) * (abs(y) > .999) - .07 * (1 - abs(y) ** 2) * (abs(x) > .999); h -= dent * math.exp(-(x * x + y * y) * 3) * (s > 0)
                idx[s, i, j] = len(V); V.append((x * size[0] / 2 * (1 - .06 * (1 - y * y)), y * size[1] / 2 * (1 - .06 * (1 - x * x)), s * h * size[2] / 2))
        for j in range(n):
            for i in range(n):
                q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]; q = q if s > 0 else q[::-1]; F.append([idx[(s, *k)] for k in q]); U += [((a[k[0]] + 1) * size[0] / 2 + .1, (a[k[1]] + 1) * size[1] / 2 + (0 if s > 0 else size[1])) for k in q]
    o = new(name, V, F, mat, U); c = co(o); m = min(size[0], size[1]); c[:, 2] += noise(c * 5 / m * .6 + seed * 3 + 5, 3) * size[2] * .1 * (np.abs(c[:, 2]) > .002); w = np.sin(np.arctan2(c[:, 1], c[:, 0]) * 14 + seed) * size[2] * .035 * smooth(np.hypot(c[:, 0] / size[0], c[:, 1] / size[1]), .25, .45) * (np.abs(c[:, 2]) > .002); c[:, 2] += w; put(o, c); return place(soften(o, 80), at, turn)

# ---------------------------------------------------------------- lumps and food
FOOD = ['apple', 'greenapple', 'pear', 'plum', 'crust', 'crumb', 'cheese', 'rind', 'meat', 'fat', 'carrot', 'cabbage', 'pumpkin', 'grape', 'egg', 'onion']
def blob(size, at=(0, 0, 0), turn=(0, 0, 0), mat='Clay', shape=None, lumps=.0, sub=2, name='blob', food=None):
    """A ball of this size; shape(c) changes the points of a ball of radius 1. food: a name out of FOOD, from the picture Furniture_Food."""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1); o = bpy.context.object; o.name = o.data.name = name; c = co(o)
    if shape: c = shape(c)
    if lumps: c = c * (1 + lumps * noise(c * 1.7 + rnd(0, 50), 4))[:, None]
    put(o, c * np.array(size) / 2); o.data.materials.append(globals()['mat']('Furniture_Food' if food else mat)); (food_uv(o, food) if food else grain_uv(o)); return place(soften(o, 60), at, turn)
def food_uv(o, name, only=None):
    """Lays all faces into one field of the picture of food."""
    i = FOOD.index(name); me = o.data; l = me.uv_layers.get('UVMap') or me.uv_layers.new(name='UVMap'); c = co(o); lo, hi = c.min(0), c.max(0); s = max(hi - lo) * 1.02
    for p in me.polygons:
        if only and not only(p): continue
        a = max(range(3), key=lambda q: abs(p.normal[q])); u, v = [q for q in range(3) if q != a]
        for li in p.loop_indices: q = c[me.loops[li].vertex_index]; l.data[li].uv = ((i % 4 + .5 + .9 * (q[u] - (lo[u] + hi[u]) / 2) / s) / 4, 1 - (i // 4 + .5 - .9 * (q[v] - (lo[v] + hi[v]) / 2) / s) / 4)
    if not me.materials: me.materials.append(mat('Furniture_Food'))
    return o
def as_food(o, name): o.data.materials.clear(); o.data.materials.append(mat('Furniture_Food')); return food_uv(o, name)
def apple(at, r=.04, food='apple', stem=True, sub=2):
    def f(c): d = np.hypot(c[:, 0], c[:, 1]); c = c.copy(); c[:, 2] = c[:, 2] * .92 - .38 * np.sign(c[:, 2]) * np.exp(-(d / .38) ** 2) ; c[:, :2] *= (1 + .08 * c[:, 2])[:, None]; return c
    t = (rnd(-35, 35), rnd(-35, 35), rnd(0, 360)); o = blob((2 * r,) * 3, at, t, shape=f, food=food, name='apple', sub=sub)
    if stem: place(tube([(0, 0, r * .5), (r * .08, 0, r * .85), (r * .25, 0, r * 1.25)], [r * .06, r * .05, r * .08], 4, 'WoodDark'), at, t)
    return o
def pear(at, r=.04, turn=None):
    def f(c): c = c.copy(); z = c[:, 2]; c[:, :2] *= (1 - .42 * smooth(z, -.1, .8))[:, None]; c[:, 2] = z * 1.3 + .15; return c
    t = turn or (rnd(60, 100), 0, rnd(0, 360)); blob((2 * r,) * 3, at, t, shape=f, food='pear', name='pear'); return place(tube([(0, 0, r * 1.35), (r * .1, 0, r * 1.75)], r * .07, 4, 'WoodDark'), at, t)
def bread(size, at=(0, 0, 0), turn=(0, 0, 0), cuts=3, long=True, sub=4):
    """A loaf with cuts in its crust, on z = 0."""
    def f(c):
        c = c.copy(); z = np.where(c[:, 2] < 0, c[:, 2] * .45, c[:, 2]); g = 0
        for i in range(cuts): x = (i - (cuts - 1) / 2) * (1.25 / max(cuts, 1)); q = (c[:, 0] - x - .22 * c[:, 1]) if long else (c[:, 0] * math.cos(i * math.pi / cuts) + c[:, 1] * math.sin(i * math.pi / cuts)); g = g + np.exp(-(q / .085) ** 2) * smooth(c[:, 2], .15, .6) * (np.abs(c[:, 1]) < .75)
        c[:, 2] = z; return c * (1 - .2 * np.minimum(g, 1))[:, None]
    o = blob(size, (0, 0, 0), shape=f, lumps=.05, sub=sub, food='crust', name='bread'); soften(food_uv(decimate(o, 1000 if max(size) > .2 else 340), 'crust'), 180); c = co(o); c[:, 2] -= c[:, 2].min(); put(o, c); return place(o, at, turn)
def egg(at, r=.024): return blob((2 * r, 2 * r, 2.6 * r), at, (rnd(70, 100), 0, rnd(0, 360)), food='egg', sub=2, name='egg')
def carrot(at, turn, l=.18, r=.018):
    o = as_food(lathe([(0, 0), (r * .3, l * .1), (r * .75, l * .5), (r, l * .9), (r * .7, l), (0, l * .98)], 7, wobble=.06), 'carrot'); place(o, at, turn)
    for i in range(4): place(tube(curve([(0, 0, l * .97), (rnd(-.02, .02), rnd(-.02, .02), l * 1.2), (rnd(-.06, .06), rnd(-.06, .06), l * 1.45)], 3), [.003] * 6 + [.007], 4, 'Moss'), at, turn)
def cabbage(at, r=.09):
    f = lambda c: c * (1 + .06 * np.sin(np.arctan2(c[:, 1], c[:, 0]) * 5 + c[:, 2] * 3) + .05 * np.abs(np.sin(np.arctan2(c[:, 1], c[:, 0]) * 2.5)))[:, None]; blob((2 * r, 2 * r, 1.7 * r), at, (rnd(-20, 20), rnd(-20, 20), rnd(0, 360)), shape=f, food='cabbage', sub=3)
def cheese(r, h, at=(0, 0, 0), turn=(0, 0, 0), slice=0.):
    """A wheel; slice: how much of it is cut out, 0 to 1."""
    n = 22; a = np.linspace(slice * math.tau, math.tau, n + 1 if slice else n, endpoint=bool(slice)); p = [(r * math.cos(q), r * math.sin(q)) for q in a] + ([(0, 0)] if slice else []); o = prism(p, h, bevel=h * .13, name='cheese', seg=2); place(o, turn=(90, 0, 0)); as_food(o, 'rind')
    if slice: me = o.data; food_uv(o, 'cheese', lambda f: abs(f.normal.z) < .5 and f.center.xy.length < r * .8)
    return place(place(o, (0, 0, h / 2)), at, turn)

# ---------------------------------------------------------------- things to put on tables and shelves
COVERS = ('Leather', 'LeatherDark', 'Cloth@main', 'LeatherPale@accent', 'Cloth@trim', 'LeatherPale@main', 'Leather')
def book(w, h, t, at=(0, 0, 0), turn=(0, 0, 0), cover=None, bands=0, clasp=None, detail=1):
    """detail: 0 a plain block, 1 for shelves, 2 to be looked at. Stands on its lower edge, spine to the front (-y), w deep to the back, h high, t thick."""
    b = since(); c = cover or pick(*COVERS); k = min(.004, t * .12) if detail else .003; r = t / 2
    if detail:
        n = 5; out = [(-r, w)] + [(-r * math.cos(a), -math.sin(a) * r * .38) for a in np.linspace(0, math.pi, n)] + [(r, w)]; inn = [(r - k, w)] + [((r - k) * math.cos(a), -math.sin(a) * r * .3 + k) for a in np.linspace(0, math.pi, n)] + [(-r + k, w)]
        o = prism(out + inn, h, mat=c, bevel=0); place(o, turn=(90, 0, 0)); put(o, co(o) * [1, -1, 1]); o.data.flip_normals(); grain_uv(o, 'z'); place(o, (0, 0, h / 2)); q = board((t - 2 * k, w * .93, h * .95), (0, w * .48, h / 2), mat='Paper', along='z', bevel=0, wear=0, cuts=0)
    else: board((t, w, h), (0, w / 2, h / 2), mat=c, along='z', bevel=.004 if t > .02 else 0, wear=0, cuts=0); 
    for i in range(bands): z = h * (.16 + .68 * i / max(1, bands - 1)); board((t * 1.04, .012, .012), (0, -r * .28, z), mat=c, bevel=.004 if detail > 1 else 0, wear=0, cuts=0)
    if clasp: board((t * 1.06, .012, .02), (0, w * .985, h * .3), mat=clasp, bevel=.002, wear=0, cuts=0); board((t * 1.06, .012, .02), (0, w * .985, h * .7), mat=clasp, bevel=.002, wear=0, cuts=0)
    o = join(added(b), 'book'); return place(o, at, turn)
def book_flat(w, h, t, at, turn=0., **k): o = book(w, h, t, **k); place(o, turn=(0, 90, 0)); place(o, (-h / 2, -w / 2, t / 2)); return place(o, at, (0, 0, turn))
def book_row(x0, x1, y, z, high=(.2, .32), detail=1, gap=.1, lean=True, deep=(.15, .2), cover=None):
    """A row of books from x0 to x1 whose spines are near y."""
    x = x0; prev = 0
    while True:
        t = rnd(.022, .06)
        if x + t > x1: break
        if rnd(0, 1) < gap: x += rnd(.04, .1); lean_now = lean and x + t * 3 < x1; prev = 0; 
        else: lean_now = False
        h = rnd(*high)
        if lean_now: a = rnd(8, 16); book(rnd(*deep), h, t, (x + t / 2 , y + rnd(0, .02), z + math.sin(math.radians(a)) * t / 2), (0, -a, 0), cover, detail=detail, bands=pick(0, 3) if detail else 0); x += t / math.cos(math.radians(a)) + .004
        else: book(rnd(*deep), h, t, (x + t / 2, y + rnd(0, .02), z), (0, 0, rnd(-1, 1)), cover, detail=detail, bands=pick(0, 3) if detail else 0); x += t + .0015
def open_book(w, h, at=(0, 0, 0), turn=(0, 0, 0), cover='Leather', page='page', thick=.022):
    """Lies open with its back on z = 0; w: of both sides together. The lower edge of the pages is at -y."""
    b = since(); n = 7; u = np.linspace(-1, 1, 2 * n + 1); hgt = lambda x: thick * (1 - .72 * np.exp(-(np.abs(x) / .13)) + .16 * np.sin(np.minimum(np.abs(x) * 3.4, math.pi)) - .35 * np.abs(x) ** 3)
    top = [(x * w / 2 * .96, hgt(x) + .004) for x in u]; o = prism(top + [(w / 2 * .96, .004), (-w / 2 * .96, .004)], h * .94, mat='Paper', bevel=0, along='y')
    drawn(lambda a, q: ((a - .5) * w * .955, (q - .5) * h * .93, hgt((a - .5) * 2) + .0052), page, 2 * n, 1); board((w, h, .005), (0, 0, .003), mat=cover, bevel=.002, wear=0, cuts=0)
    return place(join(added(b), 'book'), at, turn)
DRAWN = {'globe': (0, .5, 1, 1), 'map': (0, 0, .5, .5), 'page': (.5, .25, .75, .5), 'herbs': (.75, .25, 1, .5), 'stars': (.5, 0, .75, .25), 'clock': (.75, 0, 1, .25)}
def drawn(f, name, nx=1, ny=1, mat='Furniture_Drawn'):
    """A thin sheet with a field of the picture Furniture_Drawn: page, map, globe, stars, clock, herbs."""
    a, b, c, d = DRAWN[name]; o = sheet(nx, ny, f, (1, 1), mat, 0); l = o.data.uv_layers['UVMap'].data; q = np.empty(len(l) * 2, np.float32); l.foreach_get('uv', q); q = q.reshape(-1, 2); q -= q.min(0); q /= q.max(0); e = .004; q = np.array([a + e, b + e]) + q * [c - a - 2 * e, d - b - 2 * e]; l.foreach_set('uv', q.astype(np.float32).ravel()); return o
def scroll(l, r, at=(0, 0, 0), turn=(0, 0, 0), ribbon='Cloth@accent', rods=False, mat='Parchment', sides=9):
    """A rolled sheet along x, on z = 0."""
    b = since(); n = 16; p = [((r * (1 - .035 * i / n * 2)) * math.cos(i / n * math.tau * 1.4 + .9), (r * (1 - .035 * i / n * 2)) * math.sin(i / n * math.tau * 1.4 + .9)) for i in range(n + 1)]; k = r * .3
    o = tube([(-l / 2, 0, 0), (-l / 2 + .004, 0, 0), (0, 0, 0), (l / 2 - .004, 0, 0), (l / 2, 0, 0)], [r * .9, r, r * .97, r, r * .9], sides, mat)
    for s in (-1, 1): tube([(s * (l / 2 - .002), 0, 0), (s * (l / 2 + .0015), 0, 0)], [r * .62, r * .55], sides, 'WoodDark' if rods else 'Leather')
    if rods:
        for s in (-1, 1): place(lathe([(0, 0), (r * .35, 0), (r * .35, .012), (r * .7, .02), (r * .75, .03), (r * .35, .045), (0, .05)], 8, mat='WoodDark'), (s * l / 2, 0, 0), (0, s * 90, 0))
    if ribbon: tube([(x, 0, 0) for x in (-.007, .007)], r * 1.07, sides, ribbon); tube([(0, -r * .9, r * .55), (.012, -r * 1.3, r * .2), (.02, -r * 1.15, -r * .6)], [.004, .005, .003], 4, ribbon)
    for x in added(b): place(x, (0, 0, r))
    return place(join(added(b), 'scroll'), at, turn)
def candle(at, h=.12, r=.018, fire=None, drips=3, sides=10):
    """Wax with a soft rim, drops and a wick. fire: the name of the empty at its flame."""
    b = since(); lathe([(0, 0), (r * 1.12, 0), (r * 1.02, h * .12), (r, h * .9), (r * .93, h), (r * .7, h * .99), (r * .4, h - r * .3), (0, h - r * .35)], sides, mat='Wax', wobble=.05)
    for i in range(drips): a = rnd(0, 6.3); l = rnd(.2, .7) * h; x, y = math.cos(a) * r, math.sin(a) * r; tube([(x * .9, y * .9, h * .99), (x * 1.03, y * 1.03, h - l * .5), (x * 1.04, y * 1.04, h - l)], [r * .12, r * .13, r * .24], 5, 'Wax')
    tube([(0, 0, h - r * .4), (0, 0, h + r * .3), (r * .15, 0, h + r * .7)], r * .09, 4, 'Coal')
    for o in added(b): place(o, at)
    if fire: empty(fire, (at[0], at[1], at[2] + h + r * .8))
def pot(profile, thick=.012, at=(0, 0, 0), turn=(0, 0, 0), mat='Clay', sides=20, wobble=.012, name='pot', inside=None, floor=None):
    """A closed vessel with walls: outside profile from the foot (radius, height) up to the rim."""
    p = list(profile); z0 = p[0][1]; f = floor or thick * 1.3; q = [(max(r - thick, .003), max(z, z0 + f)) for r, z in reversed(p) if z > z0 + f * .5]; o = lathe([(0, z0)] + p + q + [(0, z0 + f)], sides, mat=mat, wobble=wobble, name=name, angle=50); return place(o, at, turn)
# Painting on pottery: lists of (material, outline) in (angle, height); the outlines are cut into the wall of the vessel, so it stays one closed piece. What comes later lies on top.
A = 'Glaze@accent'
def inside(x, y, o):
    r = False; j = len(o) - 1
    for i in range(len(o)):
        if (o[i][1] > y) != (o[j][1] > y) and x < (o[j][0] - o[i][0]) * (y - o[i][1]) / (o[j][1] - o[i][1]) + o[i][0]: r = not r
        j = i
    return r
def painted(profile, thick, m, paint, sides=26, wobble=.006, floor=None, by=1, name='pot'):
    """Like pot(), with a painting on its outside. by: which value of the profile the heights of the painting mean; 1 height, 0 radius (plates, seen from above)."""
    from mathutils.geometry import delaunay_2d_cdt
    p = [(float(r), float(z)) for r, z in profile]; h = [q[by] for q in p]
    for i in range(1, len(h)): h[i] = max(h[i], h[i - 1] + 1e-4)
    z0 = p[0][1]; f = floor or thick * 1.3; inner = [(max(r - thick, .003), max(z, z0 + f)) for r, z in reversed(p) if z > z0 + f * .5]
    big = max(r for r, _ in p); ph = rnd(0, 9); T = math.tau; k = big * .8; run = [0]
    for a, b in zip(p, p[1:]): run.append(run[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    names = [m] + [n for n in dict.fromkeys(q[0] for q in paint) if n != m]; V = []; F = []; U = []; M = []
    def at(a, r, z): q = r * (1 + wobble * math.sin(2 * a + ph + 1.3 * z / big)); return (q * math.cos(a), q * math.sin(a), z)
    def face(pts, uv, mi): F.append(tuple(range(len(V), len(V) + len(pts)))); V.extend(pts); U.extend(uv); M.append(mi)
    # the wall: rows and columns, cut by the outlines
    C = []; E = []; n = sides
    for y in h: C += [(T * i / n * k, y) for i in range(n + 1)]
    for i in range(len(h)): E += [(i * (n + 1) + j, i * (n + 1) + j + 1) for j in range(n)]
    for i in range(len(h) - 1): E += [(i * (n + 1) + j, (i + 1) * (n + 1) + j) for j in range(n + 1)]
    shapes = []
    for name_, o in paint:
        for s in (-T, 0, T):
            q = [(a + s, y) for a, y in o]
            if max(a for a, _ in q) > 1e-6 and min(a for a, _ in q) < T - 1e-6: shapes.append((names.index(name_), q)); b = len(C); C += [(a * k, y) for a, y in q]; E += [(b + i, b + (i + 1) % len(q)) for i in range(len(q))]
    P, _, G, *_ = delaunay_2d_cdt([Vector(c) for c in C], E, [], 0, 1e-6)
    for g in G:
        cx, cy = sum(P[i].x for i in g) / len(g) / k, sum(P[i].y for i in g) / len(g)
        if not (0 < cx < T and h[0] < cy < h[-1]): continue
        mi = 0
        for j, q in shapes:
            if inside(cx, cy, q): mi = j
        pts = []; uv = []
        for i in g: a = P[i].x / k; y = P[i].y; pts.append(at(a, float(np.interp(y, h, [q[0] for q in p])), float(np.interp(y, h, [q[1] for q in p])))); uv.append((a * big, float(np.interp(y, h, run))))
        face(pts, uv, mi)
    # foot, rim and inside
    for part, s0 in (([(0, z0), p[0]], -p[0][0]), ([p[-1]] + (inner + [(0, z0 + f)] if by else []), run[-1])):
        s = s0
        for (r0, y0), (r1, y1) in zip(part, part[1:]):
            e = s + math.hypot(r1 - r0, y1 - y0)
            for j in range(n):
                a, b = T * j / n, T * (j + 1) / n; q = ([(a, r0, y0, s), (b, r0, y0, s)] if r0 > 1e-6 else [((a + b) / 2, 0, y0, s)]) + ([(b, r1, y1, e), (a, r1, y1, e)] if r1 > 1e-6 else [((a + b) / 2, 0, y1, e)]); face([at(*c[:3]) for c in q], [(c[0] * big, c[3]) for c in q], 0)
            s = e
    o = new(name, V, F, m, U)
    for x in names[1:]: o.data.materials.append(mat(x))
    o.data.polygons.foreach_set('material_index', M); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-5); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bmesh.ops.reverse_faces(bm, faces=bm.faces) if by == 0 and sum(q.normal.z for q in bm.faces) < 0 else None; bm.to_mesh(o.data); bm.free(); return soften(o, 50)
def ring_(z0, z1, m=A): return [(m, [(0, z0), (math.tau, z0), (math.tau, z1), (0, z1)])]
def line_(f, w, k=60, m=A):
    """A line all around at the height f(angle), w wide."""
    a = [math.tau * i / k for i in range(k + 1)]; return [(m, [(q, f(q) - w / 2) for q in a] + [(q, f(q) + w / 2) for q in a[::-1]])]
def wave_(z, high, n, w, m=A, phase=0.): return line_(lambda a: z + high * math.sin(a * n + phase), w, n * 8, m)
def zigzag_(z, high, n, w, m=A): return line_(lambda a: z + high * (1 - 4 * abs((a * n / math.tau) % 1 - .5)), w, n * 2, m)
def motif_(o, a, z, r, scale=1., turn=0., m=A):
    """An outline in meters, laid on the wall where its radius is r."""
    return [(m, [(a + x / r, z + y) for x, y in fit(o, (0, 0), scale, turn)])]
def dots_(z, n, r, size, m=A, start=.5, k=9): return [q for i in range(n) for q in motif_(disc(size, k), (i + start) * math.tau / n, z, r, m=m)]
def meander_(z0, z1, n, r, w, m=A):
    """Battlements in one line, with a dot in each bay."""
    out = []; T = math.tau / n; e = w / r / 2; q = lambda a, b, y0, y1: out.append((m, [(a, y0), (b, y0), (b, y1), (a, y1)]))
    for i in range(n): a = i * T; q(a + T * .25 - e, a + T * .75 + e, z1 - w, z1); q(a + T * .75 - e, a + T * 1.25 + e, z0, z0 + w); q(a + T * .25 - e, a + T * .25 + e, z0 + w, z1 - w); q(a + T * .75 - e, a + T * .75 + e, z0 + w, z1 - w); s = w * .55; [q(c - s / r, c + s / r, y - s, y + s) for c, y in ((a + T * .5, (z0 + z1 - w) / 2), (a + T, (z0 + z1 + w) / 2))]
    return out
LEAF = [(0, 0), (.3, .22), (.62, .24), (1, 0), (.62, -.24), (.3, -.22)]
def tendril_(z, high, n, r, w, leaf, m=A):
    """A winding stem with a leaf in each bend."""
    out = wave_(z, high, n, w, m)
    for i in range(2 * n): a = (i + .5) * math.pi / n; s = 1 if i % 2 == 0 else -1; out += motif_(round_line(LEAF, 2), a - .1 * leaf / r, z + s * high * .85, r, leaf, -s * 118, m); out += motif_(round_line(LEAF, 2), a + .1 * leaf / r, z + s * high * .85, r, leaf * .8, -s * 52, m)
    return out
def fish_(z, n, r, long, m=A, ground='Glaze@main', start=.5):
    b = [(-.5, .0), (-.36, .15), (-.1, .2), (.12, .13), (.27, .035), (.46, .2), (.41, 0), (.46, -.2), (.27, -.035), (.12, -.13), (-.1, -.2), (-.36, -.15)]; out = []
    for i in range(n): a = (i + start) * math.tau / n; out += motif_(round_line(b, 2), a, z, r, long, 0, m); out += motif_(disc(.032, 6, (-.34, .035)), a, z, r, long, 0, ground); [out.extend(motif_(stroke([(x, .13), (x + .05, 0), (x, -.13)], .035, 2), a, z, r, long, 0, ground)) for x in (-.2, -.06)]
    return out
def birds_(z, n, r, long, m=A, ground='Glaze@main', start=.5):
    b = [(-.5, .2), (-.36, .3), (-.24, .26), (-.12, .1), (.2, .06), (.52, .2), (.42, .02), (.2, -.14), (-.05, -.18), (-.24, -.06), (-.33, .12)]; out = []
    for i in range(n): a = (i + start) * math.tau / n; out += motif_(round_line(b, 2), a, z, r, long, 0, m); out += motif_(round_line([(-.08, .02), (.1, .03), (.26, -.02), (.08, -.09)], 2), a, z, r, long, 0, ground); [out.extend(motif_([(x, -.15), (x + .03, -.15), (x + .01, -.36), (x - .07, -.38), (x - .07, -.35), (x - .02, -.34)], a, z, r, long, 0, m)) for x in (-.04, .08)]
    return out
def smooth_profile(points, steps=4): return round_line(points, steps, False)
def handle(points, r=.01, mat='Clay', sides=6, flat=1., steps=4): o = tube(curve(points, steps), r, sides, mat, 'handle'); return o
BOTTLES = {'round': [(.035, 0), (.05, .02), (.055, .05), (.045, .085), (.018, .11), (.015, .15), (.021, .155), (.021, .165)], 'tall': [(.034, 0), (.038, .01), (.038, .15), (.03, .18), (.014, .205), (.013, .27), (.018, .273), (.018, .285)], 'flask': [(.05, 0), (.062, .012), (.05, .06), (.022, .12), (.017, .17), (.024, .178), (.024, .186)],
           'squat': [(.05, 0), (.058, .015), (.058, .06), (.045, .085), (.028, .092), (.028, .11), (.034, .114), (.034, .122)], 'onion': [(.04, 0), (.07, .03), (.075, .06), (.055, .1), (.02, .14), (.016, .2), (.022, .205), (.022, .22)], 'vial': [(.012, 0), (.018, .006), (.018, .08), (.01, .095), (.01, .115), (.015, .118), (.015, .125)], 'square': [(.045, 0), (.05, .008), (.05, .11), (.04, .128), (.017, .14), (.016, .175), (.022, .178), (.022, .19)]}
def bottle(kind='round', at=(0, 0, 0), scale=1., mat='Glass@main', stopper='cork', fill=None, sides=12, wax=None, string=False, turn=(0, 0, 0), label=False):
    b = since(); p = BOTTLES[kind]; n = 4 if kind == 'square' else sides; s = p; top = p[-1]
    if kind == 'square': o = lathe([(0, 0)] + [(r * 1.25, z) for r, z in p[:4]] + [(0, p[3][1])], 4, mat=mat); place(o, turn=(0, 0, 45)); modify(o, 'BEVEL', width=.008, segments=2, limit_method='ANGLE', angle_limit=.9); soften(o, 40); lathe([(0, .11)] + p[3:] + [(top[0] * .6, top[1]), (top[0] * .5, top[1] - .02), (0, top[1] - .02)], sides, mat=mat)
    else: lathe([(0, .004), (p[0][0] * .7, 0)] + smooth_profile(p, 3 if sides > 9 else 1) + [(top[0] * .6, top[1]), (top[0] * .5, top[1] - .02), (0, top[1] - .02)], sides, mat=mat, angle=50)
    if fill: q = [(r * .86, z + .004) for r, z in p if z < p[-3][1] * .75]; lathe([(0, .005)] + q + [(0, q[-1][1])], sides, mat=fill)
    if stopper == 'cork': lathe([(0, top[1] - .015), (top[0] * .55, top[1] - .015), (top[0] * .68, top[1] + .012), (top[0] * .55, top[1] + .016), (0, top[1] + .016)], 7, mat='WoodPale')
    if stopper == 'glass': lathe([(0, top[1] - .01), (top[0] * .5, top[1] - .01), (top[0] * .5, top[1] + .004), (top[0] * .95, top[1] + .016), (top[0] * .7, top[1] + .034), (0, top[1] + .042)], 8, mat=mat)
    if wax: r, z = p[-2]; lathe([(0, z - .018), (top[0] * 1.02, z - .018), (top[0] * 1.12, z), (top[0] * 1.1, top[1] + .004), (top[0] * .75, top[1] + .02), (0, top[1] + .022)], 9, mat=wax, wobble=.05)
    if string: r, z = p[-3]; tube([(math.cos(a) * r * 1.12, math.sin(a) * r * 1.12, z + .012) for a in np.linspace(0, math.tau, 9)[:-1]], .0028, 4, 'Rope', closed=True)
    if label: r, z = max(p, key=lambda q: q[0]); z = p[2][1] * .55 if kind in ('tall',) else z; sheet(5, 1, lambda u, v: (r * 1.012 * np.sin((u - .5) * 1.7), -r * 1.012 * np.cos((u - .5) * 1.7), z + (v - .5) * r * .9), (.05, .04), 'Parchment', .0012)
    o = join(added(b), 'bottle'); return place(o, at, turn, scale)
def coins(n, r0, at=(0, 0, 0), r=.016, mats=('Gold', 'Gold', 'Gold', 'Silver', 'Copper'), high=.5, sides=9):
    """Loose coins on a round heap of radius r0; high: height of the heap by its radius."""
    for i in range(n):
        q = r0 * math.sqrt(rnd(0, 1)); a = rnd(0, 6.3); z = r0 * high * (1 - (q / r0) ** 1.6); o = coin(r, pick(*mats), sides); place(o, (at[0] + q * math.cos(a), at[1] + q * math.sin(a), at[2] + max(z, .001) + .001), (rnd(-28, 28) if q < r0 * .92 else rnd(-6, 6), rnd(-28, 28) if q < r0 * .92 else rnd(-6, 6), rnd(0, 360)))
def coin(r=.016, mat='Gold', sides=9): t = r * .16; return lathe([(0, t), (r * .8, t), (r * .85, t * 1.25), (r, t * 1.2), (r, 0), (0, 0)], sides, mat=mat, wobble=.02, angle=30)
def coal_heap(r, at, n=14, glow=.35, size=.07):
    lathe([(0, r * .3), (r * .5, r * .22), (r, 0)], 10, at, mat='Ember')
    for i in range(n): q = r * math.sqrt(i / n) * .95; a = i * 2.4; s = size * rnd(.7, 1.2); o = blob((s, s * rnd(.7, 1), s * .8), (at[0] + q * math.cos(a), at[1] + q * math.sin(a), at[2] + r * .3 * (1 - q / r) + s * .12), (rnd(0, 360),) * 3, 'Ember' if rnd(0, 1) < glow else 'Coal', lumps=.5, sub=1, name='coal'); soften(o, 20)

# ---------------------------------------------------------------- iron and wood
def strap(points, wide=.04, thick=.006, mat='Iron', nails=.09, side=(0, 1, 0), head=.008, ends=True, name='strap', closed=False):
    """An iron band along these points; its flat side looks away from `side` turned: one closed piece, the nails are raised out of it."""
    P = [Vector(p) for p in points]; n = len(P); s = Vector(side).normalized(); V = []; F = []; U = []; run = 0
    for i in range(n):
        t = ((P[(i + 1) % n] - P[i - 1]) if closed else (P[min(i + 1, n - 1)] - P[max(i - 1, 0)])).normalized(); o = t.cross(s).normalized(); run += (P[i] - P[i - 1]).length if i else 0
        for a, b in ((-1, 0), (1, 0), (1, 1), (-1, 1)): V.append(P[i] + s * a * wide / 2 + o * b * thick)
    for i in range(n if closed else n - 1):
        for j in range(4): k = (j + 1) % 4; m = (i + 1) % n; F.append((i * 4 + k, i * 4 + j, m * 4 + j, m * 4 + k))
    if not closed: F += [(0, 1, 2, 3), ((n - 1) * 4 + 3, (n - 1) * 4 + 2, (n - 1) * 4 + 1, (n - 1) * 4)]
    o = new(name, V, F, mat); act(o); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if nails: # little pyramids with a flat top
        for f in [f for f in bm.faces if len(f.verts) == 4]:
            i = min(v.index for v in f.verts) // 4
            if not all(v.index % 4 in (2, 3) for v in f.verts): continue
            L = max(e.calc_length() for e in f.edges); m = f.calc_center_median(); no = f.normal.copy(); e = max(f.edges, key=lambda q: q.calc_length()); d = (e.verts[1].co - e.verts[0].co).normalized(); c = no.cross(d); k = max(1, int(L / nails)); 
            r = bmesh.ops.inset_individual(bm, faces=[f], thickness=min(wide, L) * .5 - head, depth=0)
            g = f; loop = [v for v in g.verts]
            for v in loop: q = v.co - m; v.co = m + d * max(-head, min(head, q.dot(d))) + c * max(-head, min(head, q.dot(c)))
            x = bmesh.ops.inset_individual(bm, faces=[g], thickness=head * .4, depth=head * .55)
    bm.to_mesh(o.data); bm.free(); grain_uv(o, 'xyz'[max(range(3), key=lambda q: abs((P[-1] - P[0])[q]))]); return soften(o, 30)
def hoop(r, z, wide=.03, thick=.006, mat='Iron', sides=20, lean=0., at=(0, 0, 0), name='hoop'): return lathe([(r, z - wide / 2), (r + thick, z - wide / 2 - lean * 0), (r + thick + lean, z + wide / 2), (r + lean, z + wide / 2), (r, z - wide / 2)], sides, at, mat=mat, name=name, angle=30)
def ring_pull(at, r=.03, wire=.005, mat='Iron', plate=True, out=(0, -1, 0)):
    b = since(); tube([(r * math.sin(a), -.004 - wire, -r + r * math.cos(a)) for a in np.linspace(0, math.tau, 13)[:-1]], wire, 6, mat, closed=True)
    if plate: prism(disc(r * .55, 8), .006, mat=mat, bevel=.002, back=True)
    q = Vector((0, -1, 0)).rotation_difference(Vector(out)).to_matrix().to_4x4()
    for o in added(b): o.data.transform(Matrix.Translation(at) @ q)
def lock(at, w=.09, h=.11, mat='Iron', plain=False):
    p = [(-w * .5, h * .4), (-w * .3, h * .5), (w * .3, h * .5), (w * .5, h * .4), (w * .38, 0), (w * .42, -h * .3), (0, -h * .5), (-w * .42, -h * .3), (-w * .38, 0)]; o = prism(p, .008, at, mat=mat, bevel=.0025, back=True)
    prism([(-.006, .012), (.006, .012), (.0045, -.002), (.008, -.018), (-.008, -.018), (-.0045, -.002)], .004, (at[0], at[1] - .0055, at[2] - h * .05), mat='Coal', bevel=0, back=True); return o
def chain(points, link=.03, wire=.004, mat='Iron', sides=4):
    """Links along a soft line."""
    P = [Vector(p) for p in points]; seg = [0]
    for a, b in zip(P, P[1:]): seg.append(seg[-1] + (b - a).length)
    n = max(1, round(seg[-1] / (link * .72))); at = lambda s: next((P[i] + (P[i + 1] - P[i]) * ((s - seg[i]) / max(1e-9, seg[i + 1] - seg[i])) for i in range(len(P) - 1) if s <= seg[i + 1] + 1e-6), P[-1]); 
    for i in range(n):
        a, b = at(seg[-1] * i / n), at(seg[-1] * (i + 1) / n); t = (b - a).normalized(); u = t.orthogonal().normalized(); u = Quaternion(t, math.pi / 2 * (i % 2) + .3) @ u; m = (a + b) / 2; h = link * .5; w = link * .28
        tube([m + t * h, m + t * h * .55 + u * w, m - t * h * .55 + u * w, m - t * h, m - t * h * .55 - u * w, m + t * h * .55 - u * w], wire, sides, mat, closed=True)
def turned_leg(h, r=.035, at=(0, 0, 0), turn=(0, 0, 0), mat='WoodOak', style=0, sides=10):
    """Wood from the lathe."""
    P = [[(.75, 0), (.95, .03), (1., .07), (.6, .11), (.75, .16), (.95, .35), (1.05, .5), (.7, .62), (.55, .66), (1., .7), (.75, .74), (.8, 1)], [(.6, 0), (.8, .04), (.55, .1), (.6, .5), (.62, .8), (.95, .86), (.95, .9), (.65, .93), (.8, 1)], [(.9, 0), (1, .05), (.9, .1), (.6, .13), (1, .2), (1.05, .27), (.6, .34), (.6, .4), (1, .5), (.6, .6), (.6, .66), (1.05, .73), (1, .8), (.6, .87), (.9, .9), (.9, 1)]][style % 3]
    return lathe([(0, 0)] + [(q * r, z * h) for q, z in P] + [(0, h)], sides, at, turn, mat, .02, 'leg', 45)
def peg(at, r=.009, out=(0, -1, 0), mat='WoodDark'): return nail(at, out, r, mat)
def panel(w, h, at, frame=.07, thick=.03, mat='WoodOak', inner=None, raised=True, turn=(0, 0, 0)):
    """A door or side of a chest: a frame with a filling set back. at: the middle of its front."""
    b = since(); inner = inner or mat
    for s in (-1, 1): board((frame, thick, h), (s * (w - frame) / 2, thick / 2, 0), mat=mat, along='z', bevel=.005, wear=.0015); board((w - 2 * frame, thick * .92, frame), (0, thick / 2 + .001, s * (h - frame) / 2), mat=mat, bevel=.005, wear=.0015)
    if raised: a, c = (w - 2 * frame) / 2, (h - 2 * frame) / 2; e = min(.035, a * .4, c * .4); y0, y1 = thick * .62, thick * .22; V = [(x * q, y, z * r) for q, r, y in ((a + .004, c + .004, y0), (a - e, c - e, y1)) for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; o = new('fill', V, [(4, 5, 6, 7)] + [(i, (i + 1) % 4, (i + 1) % 4 + 4, i + 4) for i in range(4)], inner); grain_uv(o, 'z'); soften(o, 20)
    else: board((w - 2 * frame + .008, thick * .4, h - 2 * frame + .008), (0, thick * .7, 0), mat=inner, along='z', bevel=0, wear=0, cuts=0)
    for o in added(b): place(o, at, turn)
    return added(b)
def weave_basket(r0, r1, h, at=(0, 0, 0), rows=9, sides=20, mat='Wicker', rim=True, handle=None, oval=1., turn=0.):
    """A basket: rods in and out around upright sticks, with a wall that has an inside."""
    b = since(); V = []; F = []; U = []; n = sides; prof = []
    for i in range(rows * 2 + 1): t = i / (rows * 2); prof.append((r0 + (r1 - r0) * math.sin(t * 1.35) / math.sin(1.35) + (.0 if i % 2 == 0 else .0065), t * h))
    for i, (r, z) in enumerate(prof):
        for j in range(n): a = j / n * math.tau; w = .0045 * (1 if (i // 2 + j) % 2 else -1); V.append(((r + w) * math.cos(a), (r + w) * math.sin(a) * oval, z))
    for i in range(len(prof) - 1):
        for j in range(n): k = (j + 1) % n; F.append((i * n + j, i * n + k, i * n + n + k, i * n + n + j)); q = math.tau * r1 / n; e = h / (len(prof) - 1); U += [(j * q, i * e), (j * q + q, i * e), (j * q + q, i * e + e), (j * q, i * e + e)]
    o = new('basket', V, F, mat, U); soften(o, 70); lathe([(r1 - .012, h), (r1 - .014, h * .7), (r0 - .012, .012), (0, .012)], n, mat=mat).data.transform(Matrix.Diagonal((1, oval, 1, 1)))
    if rim:
        for s in (0, 1): tube([(math.cos(a) * r1 + math.cos(a) * .006 * math.sin(a * 9 + s * math.pi), math.sin(a) * r1 * oval, h + .006 * math.cos(a * 9 + s * math.pi)) for a in np.linspace(0, math.tau, 37)[:-1]], .0085, 5, mat, closed=True)
    if handle: 
        for s in (0, math.pi): tube([(math.cos(a) * r1 * .98, .008 * math.sin(a * 11 + s), h * .75 + math.sin(a) * handle + .008 * math.cos(a * 11 + s)) for a in np.linspace(0, math.pi, 27)], .0075, 5, mat)
    for o in added(b): place(o, at, (0, 0, turn))
    return added(b)
def sack(w, h, at=(0, 0, 0), turn=0., mat='Canvas', open=None, tie=True, sub=0, lean=(0, 0)):
    """A full sack that sags on the floor. open: what lies in it, a food or material."""
    n = 18; m = 13; V = []; F = []; U = []; ph = rnd(0, 6)
    Z = [(0, 0), (.62, 0), (.92, .03), (1.03, .12), (1.05, .25), (1., .42), (.93, .58), (.82, .7), (.6, .8), (.3, .87), (.2, .9), (.33, .95), (.45, 1)] if not open else [(0, 0), (.62, 0), (.92, .03), (1.03, .12), (1.05, .25), (1.02, .45), (.98, .62), (.95, .74), (1.03, .8), (1.08, .77), (1.07, .72), (1.07, .7), (1.07, .7)]
    for i, (r, z) in enumerate(Z):
        for j in range(n):
            a = j / n * math.tau; f = 1 + .055 * math.sin(a * 2 + ph) + (.03 * math.sin(a * 5 + ph + z * 3) if z < .7 else 0); tight = smooth(np.array(z), .55, .85) if not open else 0; f += (.13 * tight + .02) * math.sin(a * 9 + ph)
            V.append((r * f * w / 2 * math.cos(a) + lean[0] * z ** 2, r * f * w / 2 * .82 * math.sin(a) + lean[1] * z ** 2, z * h + .012 * math.sin(a * 3 + ph) * (z > .1)))
    for i in range(m - 1):
        for j in range(n): k = (j + 1) % n; F.append((i * n + j, i * n + k, i * n + n + k, i * n + n + j)); q = w * 3 / n; U += [(j * q, i * h / m), (j * q + q, i * h / m), (j * q + q, (i + 1) * h / m), (j * q, (i + 1) * h / m)]
    b = since(); o = new('sack', V, F, mat, U); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5); bm.to_mesh(o.data); bm.free(); modify(o, 'SOLIDIFY', thickness=.006, offset=1.) if not open else None; soften(o, 75)
    if tie and not open: tube([(.105 * w * 1.12 * math.cos(a) + lean[0] * .8, .105 * w * .95 * math.sin(a) + lean[1] * .8, .9 * h) for a in np.linspace(0, math.tau, 11)[:-1]], .009, 5, 'Rope', closed=True); tube(curve([(.1 * w + lean[0] * .8, -.05 * w, .9 * h), (.2 * w + lean[0] * .8, -.12 * w, .82 * h), (.24 * w + lean[0] * .8, -.2 * w, .72 * h)], 3), .006, 4, 'Rope')
    if open: q = lathe([(w * .48, h * .7), (w * .36, h * .76), (0, h * .8)], n, mat=open if open not in FOOD else 'Canvas', wobble=.04); q.data.transform(Matrix.Diagonal((1, .82, 1, 1))); food_uv(q, open) if open in FOOD and not q.data.materials.clear() else None
    for x in added(b): place(x, at, (0, 0, turn))
    return added(b)
def solid(o):
    """What breaks: is every connected part closed? Painted pottery has two materials on one surface."""
    bm = bmesh.new(); bm.from_mesh(o.data); r = all(len(e.link_faces) == 2 for e in bm.edges); bm.free(); return r
def union(o, *others):
    for x in others: modify(o, 'BOOLEAN', operation='UNION', object=x, solver='EXACT'); bpy.data.objects.remove(x)
    return o
def vary(o, f):
    """Changes a round thing by f(angle, height), a factor for its radius."""
    c = co(o); k = f(np.arctan2(c[:, 1], c[:, 0]), c[:, 2]); c[:, 0] *= k; c[:, 1] *= k; put(o, c); return soften(o, 45)
