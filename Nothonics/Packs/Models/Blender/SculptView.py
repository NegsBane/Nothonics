"""A sculpture beside its sheet, before it becomes a model of the game (see Sculpt.cjs and BEASTS.md).

    bash bl.sh SculptView.py horse <folder> out.png [views=right,left,front,back,top,bottom]      # whole: sheet | shape | red: only the sheet, blue: only the shape
    bash bl.sh SculptView.py horse <folder> out.png view=right box=1.0,.55,1.36,.92               # one place large (grid places, see BeastRef grid): head, feet
    … hide=saddle: parts that are left out; px=420: how large
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastShape import *
COLORS = dict(skin=(.42, .27, .17), claws=(.16, .14, .12), hooves=(.16, .14, .12), nose=(.03, .025, .025), eyes=(.02, .015, .01), horns=(.55, .47, .34), teeth=(.8, .75, .62))
def objects(folder, hide=()):
    out = []
    for name in json.load(open(os.path.join(folder, 'shape.json')))['parts']:
        f = os.path.join(folder, name + '.stl')
        if name in hide or not os.path.exists(f): continue
        V, F = read_stl(f); o = mesh(V * (-.001, -.001, .001), F, name); N = nrm(o); A = co(o)[F]
        m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value = (*COLORS.get(name, (.30, .24, .20)), 1); b.inputs['Roughness'].default_value = .8; o.data.materials.append(m); o.data.polygons.foreach_set('use_smooth', [True] * len(o.data.polygons)); out.append(o)
    return out
if __name__ == '__main__' and ARGS:
    reset(); opt = dict(a.split('=') for a in ARGS if '=' in a); kind, folder, out = [a for a in ARGS if '=' not in a][:3]; hide = opt.get('hide', '').split(','); px = int(opt.get('px', 420)); objs = objects(folder, hide)
    if 'box' in opt:
        name = opt.get('view', 'right'); u0, v0, u1, v1 = [float(q) for q in opt['box'].split(',')]; P = np.concatenate([co(o) for o in objs]); n = np.cumsum([0] + [len(o.data.vertices) for o in objs]); F = np.concatenate([np.array([tuple(q.vertices) for q in o.data.polygons]) + k for o, k in zip(objs, n)]); fit = R.Fit(kind, name, P, F); v = fit.v
        a, b = fit.back(u0, v0), fit.back(u1, v1); r, up = [np.array(q, float) for q in R.PLANE[name]]; d = np.abs(np.array(R.SIDE[name], float)); q0, q1 = r * a[0] + up * a[1], r * b[0] + up * b[1]; lo, hi = np.minimum(q0, q1), np.maximum(q0, q1); lo, hi = np.where(d > .5, P.min(0), lo), np.where(d > .5, P.max(0), hi); pic = R.pictures(objs, (name,), px, 12, box=(lo, hi))[name][0]
        w, h = abs(b[0] - a[0]), abs(b[1] - a[1]); s = max(w, h) * 1.08; k = px / s; x0, y0 = int(px / 2 - w * k / 2), int(px / 2 - h * k / 2); pic = pic[y0:y0 + int(h * k), x0:x0 + int(w * k)]
        y1, y2, x1, x2 = int(v.h - 1 - v1 * v.unit), int(v.h - 1 - v0 * v.unit), int(u0 * v.unit), int(u1 * v.unit); c = np.pad(v.rgb, ((300, 300), (300, 300), (0, 0)), constant_values=1.)[y1 + 300:y2 + 300, x1 + 300:x2 + 300]; c = R.resize(c.astype(np.float32), pic.shape[0], pic.shape[1]); R.write_image(out, np.concatenate([c, np.ones((pic.shape[0], 8, 3), np.float32), pic], 1)); print('## sheet | shape')
    else:
        R.load = lambda path, nodes=None: objs
        R.compare(kind, folder, out, opt.get('views', 'right,left,front,back,top,bottom').split(','), px)
        P = R.pictures(objs, ('three',), px * 2, 12)['three'][0]; R.write_image(out.replace('.png', '_three.png'), P)
