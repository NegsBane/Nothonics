"""Shards of the pottery: bl.sh Shards.py [Vase_1 …] reads Breakables/<name>.glb and writes <name>_shards.glb, in which every node is one closed shard.
Cutting takes too long while a game loads. What else stands on the pot (a lid, a rope) stays one piece."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
from mathutils.kdtree import KDTree

COUNT = {'Vase': 18, 'Urn': 26, 'Jug': 10}
def cell(c, others, reach):
    """The space that is nearer to c than to all others, as a closed body."""
    b = bmesh.new(); bmesh.ops.create_cube(b, size=reach * 2, matrix=Matrix.Translation(c))
    for o in sorted(others, key=lambda q: (q - c).length):
        d = o - c
        if d.length > 2 * max((v.co - c).length for v in b.verts): break
        g = b.verts[:] + b.edges[:] + b.faces[:]; cutting = bmesh.ops.bisect_plane(b, geom=g, dist=1e-6, plane_co=(c + o) / 2, plane_no=d, clear_outer=True)
        rim = [e for e in cutting['geom_cut'] if isinstance(e, bmesh.types.BMEdge)]
        if rim: bmesh.ops.contextual_create(b, geom=rim)
    bmesh.ops.recalc_face_normals(b, faces=b.faces[:]); me = bpy.data.meshes.new('cell'); b.to_mesh(me); b.free()
    uv = me.uv_layers.new(name='UVMap')
    for f in me.polygons:
        x = f.normal.orthogonal().normalized(); y = f.normal.cross(x)
        for l in f.loop_indices: p = me.vertices[me.loops[l].vertex_index].co; uv.data[l].uv = (p.dot(x), p.dot(y))
    w = me.color_attributes.new('Color', 'FLOAT_COLOR', 'POINT')
    for q in w.data: q.color = (.75, .75, .75, 1)
    me.color_attributes.active_color = w; me.materials.append(mat('Terracotta')); o = bpy.data.objects.new('cell', me); bpy.context.scene.collection.objects.link(o); return o
def is_closed(o):
    b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.remove_doubles(b, verts=b.verts[:], dist=2e-6); r = all(len(e.link_faces) == 2 for e in b.edges) and b.calc_volume() > 0; b.free(); return r

def mend(o):
    """Closes what is left open by slivers: points closer than 0.05 mm become one, faces that hang on an edge as a third are dropped, holes are filled."""
    for size in (2e-5, 5e-5, 1e-4, 2e-4):
        if is_closed(o): return True
        b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.remove_doubles(b, verts=b.verts[:], dist=size); bmesh.ops.dissolve_degenerate(b, edges=b.edges[:], dist=size)
        seen = set(); twice = []
        for q in b.faces:
            k = frozenset(v.index for v in q.verts)
            if k in seen: twice.append(q)
            seen.add(k)
        bmesh.ops.delete(b, geom=twice, context='FACES')
        for _ in range(4):
            extra = {min(e.link_faces, key=lambda q: q.calc_area()) for e in b.edges if len(e.link_faces) > 2}
            if not extra: break
            bmesh.ops.delete(b, geom=list(extra), context='FACES')
        bmesh.ops.delete(b, geom=[e for e in b.edges if not e.link_faces], context='EDGES'); bmesh.ops.delete(b, geom=[v for v in b.verts if not v.link_faces], context='VERTS')
        bmesh.ops.holes_fill(b, edges=[e for e in b.edges if len(e.link_faces) == 1], sides=0); bmesh.ops.triangulate(b, faces=[q for q in b.faces if len(q.verts) > 3]); bmesh.ops.recalc_face_normals(b, faces=b.faces[:])
        if b.calc_volume() < 0: bmesh.ops.reverse_faces(b, faces=b.faces[:])
        b.to_mesh(o.data); b.free()
    return is_closed(o)

folder = os.path.join(ASSETS, 'Models', 'Breakables')
names = [a for a in sys.argv[sys.argv.index('--') + 1:]] or sorted(f[:-4] for f in os.listdir(folder) if f.split('_')[0] in COUNT and f.count('_') == 1 and f.endswith('.glb'))
for name in names:
    reset(sum(map(ord, name))); 
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    bpy.ops.import_scene.gltf(filepath=os.path.join(folder, name + '.glb')); rest = [o for o in bpy.data.objects if o.type == 'MESH']; act(*rest); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    pots = [o for o in rest if o.name.startswith('pot')] or [max(rest, key=lambda o: max(o.dimensions))]; out = [o for o in rest if o not in pots]
    for pot in pots:
        act(pot); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=2e-6); bpy.ops.mesh.customdata_custom_splitnormals_clear() if pot.data.has_custom_normals else None; bpy.ops.object.mode_set(mode='OBJECT')
        if not mend(pot): print('!!', name, 'is not closed itself', flush=True)
        P = [f.center.copy() for f in pot.data.polygons]; A_ = np.array([f.area for f in pot.data.polygons]); A_ /= A_.sum(); C = []; n = COUNT[name.split('_')[0]]
        while len(C) < n: # spread out, but not evenly
            t = [P[i] for i in rng.choice(len(P), 5, p=A_)]; C.append(max(t, key=lambda p: min([(p - c).length for c in C], default=0)) + Vector([rnd(-.004, .004) for _ in range(3)]))
        b = bmesh.new(); b.from_mesh(pot.data); whole = b.calc_volume(); b.free()
        for way in (dict(solver='EXACT', use_hole_tolerant=True), dict(solver='EXACT', use_self=True), dict(solver='EXACT', use_self=True, use_hole_tolerant=True), dict(solver='MANIFOLD')): # until nothing is lost
            k = len(out); total = 0; shards = []
            for i, c in enumerate(C):
                by = cell(c, C[:i] + C[i + 1:], 2.); o = pot.copy(); o.data = pot.data.copy(); bpy.context.scene.collection.objects.link(o)
                if not o.data.materials.get('Terracotta'): o.data.materials.append(mat('Terracotta'))
                modify(o, 'BOOLEAN', operation='INTERSECT', object=by, **way); bpy.data.objects.remove(by)
                if not o.data.polygons: bpy.data.objects.remove(o); continue
                act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=2e-5); bpy.ops.mesh.dissolve_degenerate(threshold=2e-5); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.mesh.separate(type='LOOSE'); bpy.ops.object.mode_set(mode='OBJECT')
                for q in list(bpy.context.selected_objects):
                    b = bmesh.new(); b.from_mesh(q.data); big = b.calc_volume(); b.free()
                    total += big
                    if abs(big) < 2e-8: bpy.data.objects.remove(q); continue
                    if not mend(q): print('!!', name, 'a shard is not closed', big, flush=True)
                    k += 1; soften(q, 50); q.name = q.data.name = f'shard{k}'; shards.append(q)
            if abs(total / whole - 1) < .01: break
            if way['solver'] != 'MANIFOLD':
                for q in shards: bpy.data.objects.remove(q)
        out += shards
        if abs(total / whole - 1) > .01: print('!!', name, 'loses clay when it is cut:', round(total / whole, 3), flush=True)
        bpy.data.objects.remove(pot)
    export(f'Breakables/{name}_shards', out, shaded=False)
