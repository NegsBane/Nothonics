"""Large rocks, sculpted in high detail; their detail is baked into textures of their own: Boulder, DesertRock, SnowRock.

    bash bl.sh Boulder.py Boulder_1 SnowRock_2
"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import kit

# ---------------------------------------------------------------- what they are made of
class Paint:
    """Short names for shader nodes. Colors are linear."""
    def __init__(s, name):
        s.m = bpy.data.materials.new(name); s.m.use_nodes = True; s.t = s.m.node_tree; s.t.nodes.clear(); s.link = s.t.links.new
        g = s.N('NewGeometry'); s.P = g.outputs['Position']; s.edge = g.outputs['Pointiness']
    def N(s, kind, **k):
        x = s.t.nodes.new('ShaderNode' + kind)
        for a, b in k.items():
            if a[0] == '_':
                q = x.inputs[a[1:].replace('_', ' ')]
                if hasattr(b, 'is_linked'): s.link(b, q)
                else: q.default_value = b
            else: setattr(x, a, b)
        return x
    def at(s, n): return s.N('Attribute', attribute_name=n).outputs['Fac']
    def noise(s, scale, detail=5, rough=.55, warp=0, stretch=None):
        p = s.N('Mapping', _Vector=s.P, _Scale=stretch).outputs[0] if stretch else s.P
        return s.N('TexNoise', _Vector=p, _Scale=scale, _Detail=detail, _Roughness=rough, _Distortion=warp).outputs[0]
    def span(s, v, a, b, lo=0, hi=1): return s.N('MapRange', _Value=v, _From_Min=a, _From_Max=b, _To_Min=lo, _To_Max=hi).outputs[0]
    def math(s, op, a, b):
        x = s.N('Math', operation=op)
        for i, q in enumerate((a, b)):
            if isinstance(q, (int, float)): x.inputs[i].default_value = q
            else: s.link(q, x.inputs[i])
        return x.outputs[0]
    def mix(s, f, a, b):
        x = s.N('Mix', data_type='RGBA'); e = [q for q in x.inputs if q.enabled]
        for q, v in zip(e, (f, a, b)):
            if isinstance(v, tuple): q.default_value = (*v, 1)
            elif isinstance(v, (int, float)): q.default_value = v
            else: s.link(v, q)
        return [q for q in x.outputs if q.enabled][0]
    def specks(s, scale, at, amount, col, c, ch=0):
        v = s.N('TexVoronoi', _Vector=s.P, _Scale=scale); return s.mix(s.math('MULTIPLY', s.span(s.N('SeparateColor', _Color=v.outputs['Color']).outputs[ch], at, at + .06), amount), col, c)
    def lichen(s, scale, least, col, c, shift):
        w = s.N('TexNoise', _Vector=s.P, _Scale=14, _Detail=4); k = s.N('VectorMath', operation='SCALE', _Scale=.1 + shift); s.link(w.outputs[1], k.inputs[0]); a = s.N('VectorMath', operation='ADD'); s.link(s.P, a.inputs[0]); s.link(k.outputs[0], a.inputs[1])
        v = s.N('TexVoronoi', _Vector=a.outputs[0], _Scale=scale); r = s.span(s.N('SeparateColor', _Color=v.outputs['Color']).outputs[2], least, 1, 0, .4)
        return s.mix(s.math('MULTIPLY', s.math('MULTIPLY', s.span(s.math('SUBTRACT', r, v.outputs['Distance']), 0, .05), s.span(s.noise(70, 4, .7), .36, .55)), .8), col, c)
    def done(s, col, rough, bump, strength=.55):
        b = s.N('Bump', _Strength=strength, _Distance=.006, _Height=bump); s.link(s.N('BsdfPrincipled', _Base_Color=col, _Roughness=rough, _Normal=b.outputs[0]).outputs[0], s.N('OutputMaterial').inputs[0]); return s.m

STONE = {  # dark, light, weathered, rain
    'gray': ((.125, .12, .112), (.255, .245, .23), (.235, .175, .115), (.052, .05, .046)),
    'pale': ((.20, .19, .17), (.36, .345, .31), (.33, .26, .18), (.09, .083, .072)),
    'slate': ((.075, .08, .085), (.165, .17, .17), (.17, .13, .09), (.035, .036, .037)),
    'brown': ((.13, .108, .088), (.27, .235, .195), (.27, .17, .095), (.055, .046, .038))}
def granite(kind, lichen=.6):
    s = Paint('Granite'); a, b, c, d = STONE[kind]
    col = s.mix(s.span(s.noise(1.6), .35, .65), a, b); col = s.mix(s.span(s.noise(4.5, 6, .65, .6), .45, .72), col, c); col = s.mix(s.span(s.noise(1.5, 5, .6, 0, (5.5, 5.5, .55)), .5, .7, 0, .62), col, d)
    if kind == 'slate': col = s.mix(s.span(s.noise(1.8, 5, .6, 0, (1, 1, 9)), .5, .66, 0, .5), col, tuple(q * 1.35 for q in b))
    col = s.specks(95, .62, .34, col, tuple(q * 1.5 for q in b)); col = s.specks(130, .76, .55, col, (.05, .048, .05), 1)
    col = s.mix(s.span(s.edge, .52, .6, 0, .6), col, tuple(q * 1.6 for q in b)); col = s.mix(s.span(s.edge, .485, .4, 0, .85), col, tuple(q * .55 for q in a)); col = s.mix(s.math('MULTIPLY', s.at('crack'), .85), col, (.035, .031, .027)); col = s.mix(s.math('MULTIPLY', s.at('damp'), .5), col, (.09, .078, .06))
    if lichen: col = s.lichen(5.2, lichen, col, (.47, .50, .40), 0); col = s.lichen(8.5, lichen + .14, col, (.50, .33, .07), .7)
    m = s.span(s.math('ADD', s.at('moss'), s.math('MULTIPLY', s.math('SUBTRACT', s.noise(85, 4, .7), .5), .9)), .38, .62)
    g = s.mix(s.span(s.noise(6), .35, .68), (.022, .040, .008), (.082, .105, .018)); g = s.mix(s.span(s.noise(120, 3, .7), .42, .72, 0, .7), g, (.15, .165, .035)); g = s.mix(s.span(s.noise(2.7, 4), .52, .7, 0, .75), g, (.115, .085, .028)); g = s.mix(s.span(s.edge, .5, .42, 0, .85), g, (.018, .028, .007)); col = s.mix(m, col, g)
    w = s.span(s.math('ADD', s.at('snow'), s.math('MULTIPLY', s.math('SUBTRACT', s.noise(60, 4, .7), .5), .5)), .4, .6)
    col = s.mix(w, col, s.mix(s.span(s.noise(3), .3, .7), (.72, .78, .87), (.84, .87, .92)))
    r = s.math('ADD', s.math('ADD', s.math('MULTIPLY', s.noise(40, 4), .22), .68), s.math('MULTIPLY', m, .15)); r = s.math('SUBTRACT', r, s.math('MULTIPLY', w, .2))
    dry = s.math('SUBTRACT', 1., s.math('MULTIPLY', w, .85)); return s.done(col, r, s.math('MULTIPLY', dry, s.math('ADD', s.math('MULTIPLY', s.noise(150, 5, .7), .45), s.math('MULTIPLY', s.math('MULTIPLY', s.noise(210, 3, .75), m), 1.6))))
def sandstone(tone):
    s = Paint('Sandstone'); a, b, c = tone
    l = s.noise(1.1, 6, .62, 0, (.35, .35, 5.5)); col = s.mix(s.span(l, .36, .5), a, b); col = s.mix(s.span(l, .54, .62), col, c); col = s.mix(s.span(s.noise(1.6, 5, .6, 0, (.6, .6, 17)), .53, .6, 0, .55), col, tuple(q * .62 for q in a))
    col = s.mix(s.span(s.noise(3.3, 6, .65), .5, .75, 0, .5), col, tuple(min(1, q * 1.25) for q in c)); col = s.mix(s.span(s.noise(1.3, 5, .65, 0, (4, 4, .4)), .54, .74, 0, .6), col, (.13, .06, .035))
    col = s.mix(s.span(s.edge, .515, .59, 0, .6), col, tuple(min(1, q * 1.4) for q in c)); col = s.mix(s.span(s.edge, .485, .4, 0, .8), col, tuple(q * .4 for q in a)); col = s.mix(s.math('MULTIPLY', s.at('crack'), .8), col, (.09, .04, .02)); col = s.mix(s.math('MULTIPLY', s.at('damp'), .55), col, (.56, .37, .2))
    return s.done(col, s.math('ADD', s.math('MULTIPLY', s.noise(40, 4), .15), .78), s.math('ADD', s.math('MULTIPLY', s.noise(190, 4, .7), .5), s.math('MULTIPLY', s.noise(30, 5, .6, 0, (1, 1, 6)), .8)))

# ---------------------------------------------------------------- shapes
def ball(scale, at=(0, 0, 0), turn=(0, 0, 0), sub=7):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1); return place(bpy.context.object, at, turn, scale)
def plane(c, n, d, soft):
    n = np.array(n, float); n /= np.linalg.norm(n); return c - n * (soft * np.logaddexp(0, (c @ n - d) / soft))[:, None] * .97
def block(size, seed, cuts=17, lo=.72, hi=.93, soft=.012, lump=.16, planes=(), foot=.16):
    """A lump of this half size that lost pieces along flat faces."""
    q = np.random.RandomState(seed); o = ball(1, sub=8); c = co(o); c *= 1 + lump * fbm(c * 1.1 + seed, 3, 1)[:, None]; c *= size
    for i in range(cuts):
        z = q.uniform(-.35, .95); f = i * 2.39996 + q.uniform(-.4, .4); r = math.sqrt(max(0, 1 - z * z)); n = np.array([r * math.cos(f), r * math.sin(f), z]); c = plane(c, n, np.max(c @ n) * q.uniform(lo, hi), soft)
    for n, d in planes: c = plane(c, n, d, .014)
    h = size[2]; c[:, :2] *= (1 + foot * smooth(-c[:, 2], .2 * h, .6 * h))[:, None]; c = plane(c, (0, 0, -1), h * .5, .02); return put(o, c)
def wide(o, seed, big=.13, small=.055, soft=.05):
    """Breaks that one sees from afar."""
    c, n = co(o), nrm(o); w = c + .16 * np.stack([fbm(c * 1.7 + k * 9, 3, 20 + k) for k in range(3)], 1); return put(o, c + n * (big * chips(w * 1.55 + 3 + seed, 40) + small * chips(w * 3.7 + 8 + seed, 60) + soft * fbm(c * 1.3 + seed, 3, 5))[:, None])
def ledges(o, seed, amp, freq, lean=(.0, .0, 1.), wob=.5):
    """Hard and soft layers, one above the other: the soft ones went back."""
    c, n = co(o), nrm(o); a = np.array(lean, float); a /= np.linalg.norm(a); l = c @ a * freq + wob * fbm(c * 1.1 + seed, 3, 11); i = np.floor(l); t = l - i
    hard = lambda k: _h1(k, seed); s = smooth(t, .0, .22); v = hard(i - 1) * (1 - s) + hard(i) * s; side = np.sqrt(np.clip(1 - (n @ a) ** 2, 0, 1)); fine = smooth(np.abs((l * 3.1) % 1 - .5), .3, .5)
    flat = n - a * (n @ a)[:, None]; return put(o, c + flat * (side * amp * (v - .55 - .12 * fine))[:, None])
def _h1(i, s): z = np.zeros(len(i)); return kit._h(i, z, z, s)

def fine(o, seed, cracks=5, bed=.011, bedrock=(.25, -.12, .96), beds=8.5, moss=.7, snow=0., rough=1., damp=True):
    """Small breaks, layers, cracks, pits; then moss or snow. Leaves masks for the paint."""
    q = np.random.RandomState(seed + 7); c, n = co(o), nrm(o); w = c + .05 * np.stack([fbm(c * 5 + k * 9, 3, 30 + k) for k in range(3)], 1); height = np.ptp(c[:, 2]); base = c[:, 2].min()
    d = rough * (.0125 * chips(w * 9 + 5, 80) * smooth(fbm(c * 1.6, 2, 9), -.35, .3) + .0042 * chips(w * 21 + 5, 100)); a = np.array(bedrock); a /= np.linalg.norm(a)
    l = c @ a * beds + 1.1 * fbm(c * 1.5, 3, 11); t = l - np.floor(l); d += bed * (smooth(t, 0, .72) - smooth(t, .74, 1)) * smooth(fbm(c * 1.1 + 4, 2, 12), -.15, .35); crack = np.zeros(len(c))
    for k in range(cracks):
        m = q.normal(size=3); m[2] *= .45; m /= np.linalg.norm(m); far = np.abs(c @ m - q.uniform(-.45, .45) + .17 * fbm(c * 1.4 + k * 5 + seed, 4, 50 + k) + .02 * fbm(c * 9, 3, 55 + k))
        crack = np.maximum(crack, np.exp(-(far / (.0035 + .011 * smooth(noise(c * 2.2 + k * 3, 60 + k), -.2, .8))) ** 2) * smooth(fbm(c * 1.2 + k * 11, 2, 65 + k), -.12, .1))
    d -= .034 * crack; d += rough * .007 * fbm(c * 13, 5, 14, .6); pit = smooth(noise(c * 34, 15), .42, .75) * smooth(fbm(c * 2.4, 2, 16), -.1, .3); d -= .0045 * pit; before = c; c = c + n * d[:, None]; put(o, c); n2 = nrm(o); up = n2[:, 2] * .55 + n[:, 2] * .45
    low = smooth(-(c[:, 2] - base) + .12 * fbm(c * 4, 3, 19), -.2, -.04) if damp else np.zeros(len(c)); green = np.zeros(len(c)); white = green.copy()
    if moss:
        x = up - .04 + .62 * fbm(c * 2.1 + 2 + seed, 4, 17) + .24 * fbm(c * 13, 3, 18) + .35 * crack + .12 * smooth(c[:, 2] - base, .3 * height, .9 * height); green = smooth(x, 1.4 - moss, 1.6 - moss); green = np.maximum(green, low * smooth(fbm(c * 3 + 7, 3, 21) + .35 * up, .68 - moss, .92 - moss))
        put(o, c + n * (green * (.006 + .034 * np.clip(.5 + .75 * fbm(c * 26, 4, 22, .7), 0, 1) ** 1.5))[:, None])
    if snow:
        put(o, before); x = copy(o); m = x.modifiers.new('s', 'SMOOTH'); m.factor = .6; m.iterations = 45; act(x); bpy.ops.object.modifier_apply(modifier='s'); soft, sn = co(x), nrm(x); bpy.data.objects.remove(x)
        k = sn[:, 2] + .3 * fbm(c * 2.3 + seed, 4, 23) + .08 * fbm(c * 9, 3, 24); white = smooth(k, .86 - snow, .93 - snow); thick = smooth(k, .86 - snow, 1.5 - snow)
        drift = np.maximum(low * smooth(fbm(c * 2 + 5, 3, 25) + .3 * up, -.05, .1), 0); white = np.maximum(white, drift)
        c2 = c * (1 - white)[:, None] + white[:, None] * (soft + n * .012 + np.array([0, 0, 1.]) * (.025 + .085 * thick + .012 * fbm(c * 5, 3, 26))[:, None]); put(o, c2)
    c = co(o); c[:, 2] -= c[:, 2].min() + .1; put(o, c)
    for k, v in (('moss', green), ('snow', white), ('crack', np.clip(crack + .5 * pit, 0, 1)), ('damp', low)): o.data.attributes.new(k, 'FLOAT', 'POINT').data.foreach_set('value', v.astype(np.float32))
    o.data.shade_smooth(); return o

# ---------------------------------------------------------------- the light copy and its textures
def bake(high, name, tris, px=1024, quality=86, vox=.016, rays=32):
    s = bpy.context.scene; low = copy(high); low.name = low.data.name = name; remesh(low, vox); decimate(low, tris); keep = co(low)
    m = low.modifiers.new('s', 'SMOOTH'); m.factor = .5; m.iterations = 30; act(low); bpy.ops.object.modifier_apply(modifier='s')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=.004, area_weight=.6); bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.pack_islands(margin=.004); bpy.ops.object.mode_set(mode='OBJECT')
    put(low, keep); low.data.shade_smooth(); low.data.materials.clear(); m = bpy.data.materials.new('Rocks_' + name); m.use_nodes = True; t = m.node_tree; low.data.materials.append(m); act(low); high.select_set(True); s.render.bake.margin = 10; pics = {}
    for kind, how, n, more in (('Color', 'DIFFUSE', 4, dict(pass_filter={'COLOR'})), ('Rough', 'ROUGHNESS', 2, {}), ('Normal', 'NORMAL', 4, {}), ('AO', 'AO', rays, {})):
        i = bpy.data.images.new(kind, px, px, alpha=False); i.colorspace_settings.name = 'sRGB' if kind == 'Color' else 'Non-Color'; x = t.nodes.new('ShaderNodeTexImage'); x.image = i; t.nodes.active = x; s.cycles.samples = n
        bpy.ops.object.bake(type=how, use_selected_to_active=True, cage_extrusion=.05, max_ray_distance=.14, **more); a = np.empty(px * px * 4, np.float32); i.pixels.foreach_get(a); pics[kind] = (i, a.reshape(-1, 4))
    orm = pics['Rough'][1].copy(); orm[:, 1] = orm[:, 0]; orm[:, 0] = pics['AO'][1][:, 0]; orm[:, 2] = 0; pics['ORM'] = (pics['Rough'][0], orm); d = os.path.join(ASSETS, 'Materials', 'Rocks_' + name); os.makedirs(d, exist_ok=True); size = 0
    for kind in ('Color', 'Normal', 'ORM'): i, a = pics[kind]; i.pixels.foreach_set(a.ravel()); i.file_format = 'JPEG'; f = os.path.join(d, kind + '.jpg'); i.save(filepath=f, quality=quality if kind != 'ORM' else 78); size += os.path.getsize(f)
    json.dump({'meters': 1}, open(os.path.join(d, 'material.json'), 'w')); t.nodes.clear(); print('## textures', round(size / 1024), 'KB'); bpy.data.objects.remove(high); return low

def boulder(n):
    seed = 20 + n; more = {}; paint = 'gray'; lich = .6
    if n == 1: o = block((1.15, 1.0, .98), 3, cuts=7, lo=.84, hi=.95, soft=.09, lump=.12); remesh(o, .02); wide(o, seed, .05, .03, .09); more = dict(moss=.72, cracks=3, bed=.004, rough=.7)
    if n == 2: o = block((1.15, 1.05, 1.15), 11, cuts=11, lo=.62, hi=.86, soft=.006, lump=.1, planes=(((.75, -.5, .45), .5), ((-.6, -.7, .1), .74), ((-.2, .5, .85), .72))); bit = block((.46, .34, .3), 5, cuts=9, lo=.6, hi=.85, soft=.005, lump=.1); place(bit, (1.0, -.78, -.42), (16, 22, 40)); o = join([o, bit]); remesh(o, .018); wide(o, seed, .055, .05, .02); paint = 'pale'; lich = .78; more = dict(moss=0, cracks=6, rough=1.3)
    if n == 3: o = block((1.3, 1.0, .95), 8, cuts=14, lo=.75, hi=.94, planes=(((.2, -.1, .97), .62),)); remesh(o, .018); wide(o, seed, .07, .04, .05); ledges(o, 5, .2, 6.5, (.22, -.1, .97)); remesh(o, .015); paint = 'slate'; more = dict(moss=.5, cracks=4, bed=.02, beds=17, bedrock=(.22, -.1, .97))
    if n == 4: o = block((.82, .7, 1.75), 14, cuts=12, lo=.66, hi=.9, soft=.008, lump=.1, planes=(((.5, .1, .85), 1.15), ((-.95, -.2, .15), .56), ((.3, -.95, .12), .5)), foot=.3); remesh(o, .018); wide(o, seed, .06, .05, .04); more = dict(moss=.42, cracks=5, bedrock=(.9, .1, .3))
    if n == 5: o = block((1.5, 1.1, .62), 23, cuts=12, lo=.74, hi=.93, soft=.03, planes=(((.08, -.12, .98), .36),)); remesh(o, .018); wide(o, seed, .08, .05, .06); paint = 'brown'; more = dict(moss=.86, cracks=4)
    if n == 6:
        o = block((1.3, 1.05, 1.05), 31, cuts=14, lo=.76, hi=.95, soft=.02); p = []
        for side in (-1, 1):
            h = copy(o); c = co(h); wave = .1 * fbm(np.stack([c[:, 1] * 1.4, c[:, 2] * 1.4, 0 * c[:, 0]], 1), 3, 2) + .16 * c[:, 2]; c[:, 0] -= wave; c = plane(c, (-side, 0, 0), -.03, .008); c[:, 0] += wave; p.append(place(put(h, c), (side * .1, side * -.06, 0), (0, side * 9, side * 5)))
        bpy.data.objects.remove(o); o = join(p); remesh(o, .018); wide(o, seed, .07, .045, .04); more = dict(moss=.62, cracks=2)
    remesh(o, .0085); fine(o, seed, **more); o.data.materials.clear(); o.data.materials.append(granite(paint, lich)); return o, 3200
def desert(n):
    tone = [((.36, .165, .08), (.48, .26, .135), (.60, .39, .22)), ((.40, .20, .10), (.52, .31, .17), (.64, .45, .27)), ((.31, .13, .07), (.44, .21, .11), (.57, .35, .2))][n - 1]
    if n == 1:  # a table on a thin foot
        o = block((1.25, 1.0, 1.0), 4, cuts=9, lo=.82, hi=.95, soft=.06, foot=0); remesh(o, .02); c = co(o); z = (c[:, 2] + .5) / 1.4; k = .52 + .5 * smooth(z, .35, .62) + .22 * smooth(-z, -.2, .05) - .12 * smooth(z, .85, 1.02); c[:, 0] *= k; c[:, 1] *= k; c[:, 0] += .12 * smooth(z, .3, .8); put(o, c * [1, 1, 1.25])
    if n == 2:  # a fin with a window
        o = block((1.45, .55, 1.15), 9, cuts=10, lo=.8, hi=.95, soft=.05, foot=.35); remesh(o, .02); hole = ball((.36, 1.5, .33), (-.25, 0, .0), (0, 18, 6), 5); cut(o, hole); remesh(o, .02); m = o.modifiers.new('s', 'SMOOTH'); m.iterations = 6; act(o); bpy.ops.object.modifier_apply(modifier='s')
    if n == 3:  # three stacked ones, worn round
        p = [ball((.95, .8, .5), (0, 0, -.1), (4, -3, 0)), ball((.74, .66, .42), (.1, .03, .5), (-5, 6, 30)), ball((.62, .5, .33), (-.03, -.02, 1.02), (3, -8, 70)), ball((.5, .42, .4), (0, 0, .7)), ball((.6, .55, .4), (0, 0, .2))]; o = join(p); remesh(o, .02); c = co(o); put(o, plane(c * (1 + .1 * fbm(c * 1.3, 3, 4)[:, None]), (0, 0, -1), .42, .03))
    wide(o, 60 + n, .05, .02, .08); ledges(o, 3 + n, .2, 7.5, (.05 * n, -.04, 1), .35); remesh(o, .0085); m = o.modifiers.new('s', 'SMOOTH'); m.iterations = 3; act(o); bpy.ops.object.modifier_apply(modifier='s'); fine(o, 70 + n, cracks=2, bed=.012, bedrock=(.05 * n, -.04, 1), beds=22, moss=0, rough=.45); o.data.materials.clear(); o.data.materials.append(sandstone(tone)); return o, 3200
def snowy(n):
    if n == 1: o = block((1.2, .98, .95), 41, cuts=16, lo=.7, hi=.92, planes=(((.15, .1, .97), .66),)); k = .32
    if n == 2: o = block((.95, .85, 1.5), 47, cuts=18, lo=.66, hi=.9, planes=(((-.4, .1, .9), 1.0),), foot=.25); k = .26
    if n == 3: o = join([block((.85, .8, .8), 52, cuts=13), place(block((.62, .6, .55), 53, cuts=12), (1.02, -.3, -.13), (0, 0, 50)), place(block((.4, .36, .32), 54, cuts=10), (-.7, -.68, -.24))]); k = .42
    remesh(o, .018); wide(o, 80 + n, .11, .055, .04); remesh(o, .0085); fine(o, 90 + n, cracks=5, moss=0, snow=k); o.data.materials.clear(); o.data.materials.append(granite(('slate', 'gray', 'slate')[n - 1], .8)); return o, 3200

KINDS = {'Boulder': (boulder, 6), 'DesertRock': (desert, 3), 'SnowRock': (snowy, 3)}
if __name__ == '__main__':
    for kind, (make, count) in KINDS.items():
        for n in range(1, count + 1):
            if ARGS and not any(f'{kind}_{n}'.startswith(a) for a in ARGS): continue
            reset(n); o, tris = make(n); print('##', len(o.data.vertices), 'points', [round(x, 2) for x in o.dimensions]); low = bake(o, f'{kind}{n}', tris); export(f'Rocks/{kind}_{n}', [low], reach=.5, floor=.62)
