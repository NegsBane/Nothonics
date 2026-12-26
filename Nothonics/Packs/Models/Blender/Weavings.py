"""Of cloth: rugs, tapestries, curtains, banners, mats, screens."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from homekit import *
def scale_to(o, s, at): return fit(o, at, s)
def star(r, n, k=.5, a=0.): return [((r if i % 2 == 0 else r * k) * math.sin(a + i * math.pi / n), (r if i % 2 == 0 else r * k) * math.cos(a + i * math.pi / n)) for i in range(2 * n)]
def fringe(f, a, b, n, l, mat='Wool@trim', out=(0, -1), z=.004):
    """Threads along a line from a to b (x, y), knotted in bundles."""
    for i in range(n): t = (i + .5) / n; x, y = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t; q = rnd(-.02, .02); p = [(x, y), (x + q * .4 + out[0] * l * .5, y + q * .4 + out[1] * l * .5), (x + q + out[0] * l * rnd(.85, 1.1), y + q + out[1] * l * rnd(.85, 1.1))]; tube([(u, v, z + .004 if k == 0 else z) for k, (u, v) in enumerate(p)], [.0055, .0065, .0045], 4, mat)
@kind('Furniture/Rug', 6, reach=.3)
def rug(v):
    R = 1.28; wave = lambda x, y: .013 + .007 * (noise(np.stack([np.asarray(x, float).ravel() * 1.3, np.asarray(y, float).ravel() * 1.3, 0 * np.asarray(x, float).ravel() + v], 1), 5).reshape(np.shape(x))) + .010 * np.exp(-((np.asarray(x) + .5 * np.asarray(y) - R * 1.25) / .13) ** 2)
    f = lambda x, y: (x, y, wave(x, y)); K = lambda o, slot, l=.004, c=.22, m='Carpet': patch(o, f, lift=l, mat=f'{m}@{slot}', cell=c)
    def base(w, h, slot='main', n=22, m='Carpet', edge=None): return sheet(n, int(n * h / w), lambda a, b: ((a - .5) * w + (0 if edge is None else edge(a, b)[0]), (b - .5) * h + (0 if edge is None else edge(a, b)[1]), wave((a - .5) * w, (b - .5) * h) - .001), (w, h), f'{m}@{slot}', .012)
    def border(w, h, width, slot, l=.004):
        a, b = w / 2, h / 2; i, j = a - width, b - width
        for q in ([(-a, -b), (a, -b), (i, -j), (-i, -j)], [(a, -b), (a, b), (i, j), (i, -j)], [(a, b), (-a, b), (-i, j), (i, j)], [(-a, b), (-a, -b), (-i, -j), (-i, j)]): K(q, slot, l)
    if v == 1: # square, fringed, a great star in the middle
        base(2.36, 2.36); border(2.2, 2.2, .26, 'trim'); border(2.02, 2.02, .1, 'main', .0065); border(1.6, 1.6, .035, 'accent'); K(star(.62, 8, .78), 'trim'); K(star(.5, 8, .7), 'accent', .0065); K(star(.36, 8, .45), 'main', .009); K(disc(.1, 12), 'trim', .0115)
        for x in (-1, 1):
            for y in (-1, 1): K([(x * .74, y * .74), (x * .74, y * .4), (x * .4, y * .74)], 'trim'); K([(x * .69, y * .69), (x * .69, y * .5), (x * .5, y * .69)], 'accent', .0065)
        for i in range(9):
            for q in range(4): K(fit([(0, .05), (.05, 0), (0, -.05), (-.05, 0)], fit([((i - 4) * .22, -.97)], turn=90 * q)[0]), 'accent', .009)
        for s in (-1, 1): fringe(f, (-1.17, s * 1.17), (1.17, s * 1.17), 46, .11, 'Linen', (0, s))
    elif v == 2: # round, with a sun of leaves and a rim of tassels
        n = 48; o = lathe([(0, .02), (.3, .019), (.6, .018), (.9, .018), (1.17, .016), (1.19, .008), (1.19, .001), (0, .001)][::-1], n, mat='Carpet@main', angle=60); c = co(o); c[:, 2] += (wave(c[:, 0], c[:, 1]) - .013) * (c[:, 2] > .01); put(o, c); uv = o.data.uv_layers['UVMap'].data; [setattr(uv[i], 'uv', o.data.vertices[l.vertex_index].co.xy) for i, l in enumerate(o.data.loops)]
        g = lambda x, y: (x, y, wave(x, y) + .006); P = lambda q, s, l=.002: patch(q, g, lift=l, mat=f'Carpet@{s}', cell=.25)
        def ringpart(r0, r1, slot, l=.002, k=24): [P([(r0 * math.cos(a), r0 * math.sin(a)), (r1 * math.cos(a), r1 * math.sin(a)), (r1 * math.cos(b), r1 * math.sin(b)), (r0 * math.cos(b), r0 * math.sin(b))], slot, l) for i in range(k) for a, b in [(i * math.tau / k, (i + 1) * math.tau / k)]]
        ringpart(.94, 1.12, 'trim'); ringpart(.5, .55, 'trim'); [P(fit(round_line([(0, .6), (.09, .72), (0, .9), (-.09, .72)], 3), turn=i * 22.5), 'accent' if i % 2 else 'trim') for i in range(16)]; [P(fit([(0, .98), (.05, 1.03), (0, 1.08), (-.05, 1.03)], turn=i * 15), 'main', .0045) for i in range(24)]; [P(fit(round_line([(0, .1), (.09, .26), (0, .45), (-.09, .26)], 3), turn=i * 45), 'trim' if i % 2 else 'accent') for i in range(8)]; P(disc(.11, 14), 'trim', .0045)
        for i in range(40): a = i * math.tau / 40; tube([(1.18 * math.cos(a), 1.18 * math.sin(a), .012), (1.23 * math.cos(a), 1.23 * math.sin(a), .007), (1.28 * math.cos(a + .012), 1.28 * math.sin(a + .012), .006)], [.007, .011, .008], 5, 'Wool@trim')
    elif v == 3: # long, with three medallions
        base(1.5, 2.44, 'accent'); a = 1.5; border(1.4, 2.34, .07, 'trim'); border(1.2, 2.14, .16, 'main')
        for j in (-1, 0, 1): c = (0, j * .62); K(fit(star(.27, 4, .72, math.pi / 4), c), 'trim'); K(fit(star(.22, 4, .7), c), 'main', .0065); K(fit(star(.12, 4, .5), c), 'trim', .009); [K(fit([(0, .07), (.05, 0), (0, -.07), (-.05, 0)], (x * .345, c[1] + .31)), 'trim') for x in (-1, 1)] if j < 1 else None
        [K(fit([(-.045, -.04), (.045, -.04), (0, .045)], (x * .52, -.99 + i * .165), 1, 0 if i % 2 else 180), 'trim', .0065) for x in (-1, 1) for i in range(13)]; [K(fit([(-.045, -.04), (.045, -.04), (0, .045)], (-.36 + i * .18, y * .99), 1, 90 + 180 * (i % 2)), 'trim', .0065) for y in (-1, 1) for i in range(5)]; [fringe(f, (-.74, s * 1.21), (.74, s * 1.21), 30, .09, 'Wool@trim', (0, s)) for s in (-1, 1)]
    elif v == 4: # worn: stripes, a corner turned up, patches, frayed ends
        def f4(x, y): x, y = np.asarray(x, float), np.asarray(y, float); q = smooth((x + y) - 1.72, 0, .75); return x - .30 * q ** 1.5, y - .30 * q ** 1.5, wave(x, y) + .17 * q ** 1.2 * (1 - .55 * q)
        w, h = 2.4, 2.3; e = lambda a, b: (.02 * np.sin(b * 23), .025 * np.sin(a * 19) * (np.abs(b - .5) > .4)); sheet(30, 28, lambda a, b: f4((a - .5) * w + e(a, b)[0], (b - .5) * h + e(a, b)[1]), (w, h), 'Carpet@main', .012)
        K4 = lambda o, s, l=.0085, m='Carpet': patch(o, f4, lift=l, mat=f'{m}@{s}' if s else m, cell=.16)
        for j, (y, d, s) in enumerate(((-1.0, .07, 'trim'), (-.86, .05, 'accent'), (-.5, .16, 'trim'), (-.38, .035, 'accent'), (0, .3, 'accent'), (-.0, .12, 'trim'), (.38, .035, 'accent'), (.5, .16, 'trim'), (.86, .05, 'accent'), (1.0, .07, 'trim'))): x0 = -1.16 if j != 5 else -.9; x1 = 1.16 if j not in (3, 5, 7) else .8; K4([(x0, y - d / 2), (x1, y - d / 2), (x1, y + d / 2), (x0, y + d / 2)], s, .0085 if j != 5 else .011)
        K4([(-.75, -.72), (-.4, -.68), (-.42, -.36), (-.72, -.4)], 'light', .0135, 'Linen'); K4([(.35, .12), (.62, .15), (.6, .42), (.33, .38)], None, .0135, 'Leather'); fringe(f, (-1.18, -1.14), (1.18, -1.14), 24, .08, 'Wool@trim')
    elif v == 5: # the hide of a great beast
        half = [(0, 1.2), (.1, 1.18), (.17, 1.05), (.16, .9), (.3, .82), (.55, .95), (.78, 1.05), (.92, .98), (.86, .82), (.66, .66), (.52, .5), (.5, .2), (.56, -.15), (.56, -.45), (.72, -.62), (.92, -.8), (1.02, -1.0), (.9, -1.12), (.72, -1.02), (.5, -.82), (.3, -.78), (.14, -.86), (.07, -1.1), (0, -1.24)]; out = round_line(half + [(-x, y) for x, y in half[-2:0:-1]], 3)
        g = lambda x, y: (x, y, .008 + .5 * wave(x, y) + .012 * np.exp(-(np.asarray(x) / .16) ** 2)); a = patch(out, g, lift=.028, mat='FurBrown', cell=.12); c = co(a); n = len(a.data.vertices); c[:, 2] += .008 * noise(c * 9, 4); bm = bmesh.new(); bm.from_mesh(a.data); rim = {v_.index for v_ in bm.verts if v_.is_boundary}; bm.free(); c[list(rim), 2] = .004; put(a, c); soften(a, 80); patch(fit([(x * .9, y * .9) for x, y in out], (0, 0)), g, lift=.031, mat='FurBrown', cell=.12).name = 'back'; b = bpy.data.objects['back']; c = co(b); c[:, 2] += .008 * noise(c * 9, 4) + .008 * noise(c * 14, 5); put(b, c)
        blob((.24, .3, .13), (0, 1.09, .06), mat='FurBrown', lumps=.15, sub=3); [blob((.07, .04, .07), (x * .1, 1.02, .12), (30, 0, 0), 'FurBrown', sub=2) for x in (-1, 1)]; blob((.06, .05, .04), (0, 1.24, .07), mat='LeatherDark', sub=1); [tube([(x * .92 + .03 * k, -1.09, .02), (x * .93 + .045 * k, -1.15, .025), (x * .93 + .05 * k, -1.18, .006)], [.011, .008, .002], 5, 'Horn@coat') for x in (-1, 1) for k in (-1, 0, 1)]
    else: # braided from rags, oval rings
        cols = ['Wool@main', 'Wool@trim', 'Wool@accent', 'Wool@light', 'Wool@main', 'Wool@trim']; r = .06; k = 0
        while r < 1.24:
            n = max(14, int(r * 34)); m = cols[(k // 2) % 6]; o = tube([(r * math.cos(a) * (1.0), r * math.sin(a), .015 + .005 * math.sin(a * n * .5) + float(wave(np.array(r * math.cos(a)), np.array(r * math.sin(a)))) - .013) for a in np.linspace(0, math.tau, n + 1)[:-1]], [.033 + .004 * math.cos(i * 1.57) for i in range(n)], 5, m, closed=True); place(o, scale=(1, 1, .55)); r += .057; k += 1
        lathe([(.05, .019), (0, .022)], 10, mat='Wool@main'); lathe([(1.2, .006), (0, .006)], 32, mat='Wool@main')
def rod(w, z, m='WoodDark', y=0., r=.02, knob=True):
    tube([(-w / 2, y, z), (w / 2, y, z)], r, 8, m)
    if knob: [lathe([(0, 0), (r * 1.1, 0), (r * 1.6, r), (r * 1.9, r * 2.2), (r * 1.2, r * 3.4), (0, r * 4)], 9, (x * w / 2, y, z), (0, x * 90, 0), m) for x in (-1, 1)]
@kind('Furniture/Tapestry', 5, ground=False)
def tapestry(v): # its lower edge is at z = 0, the wall at y = 0; 1.8 x 2.2
    W3, H = 1.62, 2.02; pic = ('tree', 'sun', 'river', 'stag', 'bird')[v - 1]; ph = v * 1.3
    fold = lambda x, y: -.055 - .022 * np.sin(x * (9 + v) + ph + .3 * np.sin(y * 2)) * (.35 + .65 * (1 - y / H)) - .008 * np.sin(x * 23 + y * 3); tail = {1: lambda x: 0 * x, 2: lambda x: .12 * np.abs(((x / W3 * 5) % 1) * 2 - 1), 3: lambda x: 0 * x, 4: lambda x: .16 * (np.abs(x / W3 * 2 - 1)) ** 1.5, 5: lambda x: 0 * x}[v]
    f = lambda x, y: (x - W3 / 2, fold(x, y), .06 + y + tail(x) * (1 - y / H) ** 1.0); sheet(34, 20, lambda a, b: f(a * W3, b * H), (W3, H), ('Cloth@main', 'Cloth@accent', 'Cloth@light', 'Velvet@main', 'Cloth@accent')[v - 1], .005)
    bg = ('main', 'accent', 'light', 'main', 'accent')[v - 1]; sw = {'main': 'main', 'accent': 'accent', 'trim': 'trim', 'light': 'light'}
    if v == 1: sw = {'trim': 'trim', 'main': 'accent', 'accent': 'light'}
    if v == 2: sw = {'trim': 'trim', 'main': 'main', 'accent': 'main'}
    if v == 4: sw = {'trim': 'trim', 'main': 'light', 'accent': 'light'}
    if v == 5: sw = {'trim': 'trim', 'main': 'main', 'accent': 'light'}
    P = lambda o, s, l=.006, c=.05, m='Cloth': patch(o, f, lift=l + .002, mat=f'{m}@{s}', cell=c, cuts='x')
    s, c = {1: (1.3, (.81, 1.05)), 2: (1.15, (.81, 1.12)), 3: (1.36, (.81, 1.12)), 4: (1.12, (.8, .86)), 5: (1.15, (.8, 1.2))}[v]
    if v == 3: P([(.12, .12), (W3 - .12, .12), (W3 - .12, .62), (.12, .62)], 'main', .012)
    if v == 5: P(stroke([(.2, .62), (.5, .86), (.9, .82), (1.4, .98)], [.09, .06, .05, .02]), 'trim'); [P(fit(round_line([(0, 0), (.05, .08), (0, .19), (-.05, .08)], 3), (.4 + .24 * i, .82 + .03 * i), 1, 160 + 20 * (i % 2) - i * 5), 'main', .008) for i in range(5)]
    if v == 4: P([(.12, .12), (W3 - .12, .12), (W3 - .12, .34), (.9, .4), (.12, .3)], 'accent', .005); [P(star(.045, 5, .4) if False else fit(star(.045, 5, .4), p), 'trim') for p in ((.35, 1.75), (.62, 1.62), (1.3, 1.72), (1.1, 1.82), (.25, 1.45), (1.42, 1.3))]
    for i, (slot, o) in enumerate(picture(pic)): P(fit(o, c, s), sw[slot], .007 + (.004 if slot == 'accent' else .008 if slot == 'main' else 0) + .0003 * (i % 6))
    if v != 2: edge_strip(f, W3, H, .035, .05, 'Cloth@trim', .006, 20); edge_strip(f, W3, H, .012, .1, f'Cloth@{"light" if bg != "light" else "accent"}', .006, 20)
    else: [P(fit([(0, .05), (.04, 0), (0, -.05), (-.04, 0)], (.1 + .158 * i, y)), 'trim') for i in range(10) for y in (1.88, .3)]; P([(0, 1.96), (W3, 1.96), (W3, 2.0), (0, 2.0)], 'trim'); P([(0, .2), (W3, .2), (W3, .225), (0, .225)], 'trim')
    rod(1.78, H + .1, 'WoodDark' if v != 4 else 'Brass', -.055); n = 9
    for i in range(n): x = (i / (n - 1) - .5) * (W3 - .08); sheet(1, 8, lambda a, b: (x + (a - .5) * .07, -.055 - .027 * np.sin(b * math.tau * .999), H + .095 + .029 * np.cos(b * math.tau)), (.07, .18), f'Cloth@{"trim" if v % 2 else bg}', .004); [sheet(1, 1, lambda a, b: (x + (a - .5) * .07, -.055 + s * .022, H + .02 + b * .08), (.07, .08), f'Cloth@{"trim" if v % 2 else bg}', .004) for s in (-1, 1)]
    [strap([(x * .84, -.002, H + .06), (x * .84, -.06, H + .06), (x * .84, -.09, H + .1)], .03, .008, 'Iron', 0, (1, 0, 0)) for x in (-1, 1)]
    if v in (2, 4): [tube([(x - W3 / 2, float(fold(x, 0)), .055 + float(tail(np.array(x)))), (x - W3 / 2, float(fold(x, 0)), float(tail(np.array(x))) - .05)], [.012, .018], 6, 'Wool@trim') for x in [W3 * (i + .5) / 11 for i in range(11)] ]
    if v in (1, 3): [tube(curve([(x * .87, -.055, H + .1), (x * .9, -.085, H - .1), (x * .885, -.08, H - .42)], 3), .007, 5, 'Rope') for x in (-1, 1)]; [lathe([(0, -.13), (.022, -.13), (.02, -.05), (.014, -.03), (.02, 0), (0, .01)], 8, (x * .885, -.08, H - .42), mat='Wool@trim') for x in (-1, 1)]
@kind('Furniture/Curtain', 3, ground=False)
def curtain(v): # 1.6 wide, 2.3 high, the wall at y = 0
    H = 2.28
    if v == 1: # both sides, tied back
        rod(1.7, H, 'WoodDark', -.09, .02)
        for s in (-1, 1):
            tie = lambda b: np.exp(-((b - .58) / .13) ** 2); f = lambda a, b: (s * (.8 - a * .62 * (1 - .74 * tie(b) - .28 * smooth(b, .6, .95))), -.09 + .038 * np.sin(a * 6.5 * math.tau) * (1 - .45 * tie(b)) - .02 * tie(b), H - .03 - b * (H - .04)); sheet(40, 22, f, (1.3, H), 'Velvet@main', .007); z = H - .03 - .58 * (H - .04); tube(curve([(s * .84, -.02, z + .06), (s * .83, -.13, z + .02), (s * .7, -.165, z - .01), (s * .6, -.1, z + .015), (s * .66, -.03, z + .04)], 3), .016, 6, 'Rope'); lathe([(0, -.17), (.03, -.17), (.026, -.05), (.016, -.03), (.024, 0), (0, .01)], 9, (s * .78, -.165, z), mat='Wool@trim')
            [tube([(s * (.79 - .1 * i), -.09 + .027 * math.sin(q), H + .027 * math.cos(q)) for q in np.linspace(0, math.tau, 9)[:-1]], .005, 5, 'Brass', closed=True) for i in range(7)]
        sheet(30, 4, lambda a, b: ((a - .5) * 1.62, -.13 + .012 * np.sin(a * 50), H + .03 - b * (.2 + .06 * np.abs(np.sin(a * 5 * math.pi)))), (1.7, .26), 'Velvet@trim', .008)
    elif v == 2: # one light sheet, half drawn, on a rope of rings
        rod(1.7, H, 'Iron', -.08, .012); f = lambda a, b: (-.8 + a * (1.12 + .16 * b), -.08 + .045 * np.sin(a * 9 * math.tau + .7 * np.sin(b * 3)) * (.75 + .3 * b), H - .035 - b * (H - .05)); sheet(54, 16, f, (2.1, H), 'Linen', .005); [tube([(-.8 + 1.12 * (i + .25) / 9, -.08 + .022 * math.sin(q), H - .01 + .025 * math.cos(q)) for q in np.linspace(0, math.tau, 9)[:-1]], .004, 5, 'Iron', closed=True) for i in range(9)]; g = lambda x, y: f(x / 2.1, y / H); [patch([(0, y), (2.1, y), (2.1, y + w), (0, y + w)][::-1], lambda x, y_: f(x / 2.1, y_ / H), lift=-.006, mat='Cloth@main', cell=.0389) for y, w in ((H - .24, .06), (H - .15, .025))]
    else: # a heavy door curtain, old, with a patch and a hem of leather
        rod(1.7, H, 'WoodOld', -.08, .024); f = lambda a, b: (-.78 + a * 1.56 + .03 * np.sin(b * 5), -.085 + .034 * np.sin(a * 7 * math.tau) * (.55 + .5 * b) + .012 * np.sin(a * 17 + b * 6), H - .04 - b * (H - .06) + .012 * np.sin(a * 31) * (b > .97)); sheet(48, 18, f, (1.8, H), 'Wool@main', .009); g = lambda x, y: f(x / 1.8, y / H); [patch(q, g, lift=-.0145, mat=m, cell=.025, cuts='x') for q, m in (([(0, 2.1), (1.8, 2.1), (1.8, 2.27), (0, 2.27)], 'Leather'), ([(.4, 1.2), (.68, 1.22), (.66, 1.5), (.38, 1.47)], 'Tartan@accent'), ([(1.2, .75), (1.4, .76), (1.41, .93), (1.21, .94)], 'Linen'))]
        for i in range(8): x = -.73 + i * .2086; sheet(1, 8, lambda a, b: (x + (a - .5) * .06, -.08 - .031 * np.sin(b * math.tau), H - .003 + .033 * np.cos(b * math.tau)), (.06, .2), 'Leather', .005); board((.06, .012, .06), (x, -.085, H - .055), mat='Leather', bevel=.003)
@kind('Furniture/Banner', 4)
def banner(v): # the pole stands at the origin, the cloth flies to +x: 0.94 x 3.1
    lathe([(0, 0), (.05, 0), (.052, .04), (.036, .07), (.036, .1), (0, .1)], 10, mat='Iron'); tube([(0, 0, .05), (0, 0, 1.5), (0, 0, 2.95)], [.028, .025, .021], 9, 'WoodDark' if v != 3 else 'WoodOld'); L = .84
    if v == 1: lathe([(0, 2.93), (.03, 2.93), (.022, 2.955), (.045, 2.99), (.05, 3.02), (.035, 3.06), (0, 3.09)], 12, mat='Gold')
    elif v == 2: lathe([(0, 2.93), (.03, 2.93), (.02, 2.96), (.02, 2.98), (0, 2.98)], 9, mat='Brass'); prism(fit(picture('moon')[0][1], (.0, 3.04), .13), .02, mat='Brass', bevel=.004)
    elif v == 3: lathe([(0, 2.93), (.03, 2.93), (.03, 2.96), (0, 3.02)], 8, mat='Iron'); [tube([(.027 * math.cos(a), .027 * math.sin(a), z) for a in np.linspace(0, math.tau, 9)[:-1]], .007, 5, 'Rope', closed=True) for z in (2.88, 2.2, 1.4, 1.415)]
    else: lathe([(0, 2.93), (.03, 2.93), (.02, 2.96), (0, 2.97)], 9, mat='Gold'); [prism(round_line([(0, 0), (.035, .05), (0, .13), (-.035, .05)], 3), .012, mat='Gold', bevel=.003).data.transform(Matrix.Translation((0, 0, 2.96)) @ Matrix.Rotation(a, 4, 'Z') @ Matrix.Rotation(b, 4, 'Y')) for a in (0, math.pi / 2) for b in (-.5, 0, .5)]
    h, z0 = {1: (.78, 2.08), 2: (1.0, 1.86), 3: (.8, 2.06), 4: (1.5, 1.36)}[v]
    wy = lambda x, y: .055 * np.sin(x * 8.5 + v + .8 * y) * smooth(np.asarray(x, float), 0, .35) + .02 * np.sin(x * 19 + y * 3) * smooth(np.asarray(x, float), 0, .5); drop = lambda x: .06 * np.asarray(x) ** 1.5
    f = lambda x, y: (.022 + x * .985, wy(x, y), z0 + y - drop(x)); cut_ = {1: lambda x, y: x, 2: lambda x, y: x, 3: lambda x, y: x, 4: lambda x, y: x}[v]
    if v == 1: g = lambda a, b: f(a * L * (1 - .22 * (1 - np.abs(b * 2 - 1))), b * h) # a swallow's tail
    elif v == 2: g = lambda a, b: f(a * L, h / 2 + (b - .5) * h * (1 - .97 * a ** 1.1)) # a long triangle
    elif v == 3: g = lambda a, b: f(a * L * (1 - .1 * (np.abs(np.sin(b * 11)) + .5 * np.abs(np.sin(b * 29 + 1)))), b * h) # torn
    else: g = lambda a, b: f(a * L, b * h - .28 * a * (1 - b)*0 + .3 * (1 - b) * (np.abs(a * 2 - 1)) ** 1.0) # hangs long
    sheet(26, 16, g, (L, h), 'Cloth@main', .003)
    for q in (-1, 1): # both sides
        P = lambda o, s, l=.0035: patch(o, f, lift=q * (l + .001), mat=f'Cloth@{s}', cell=.034, cuts='x')
        if v == 1: P([(0, 0), (.2, 0), (.2, h), (0, h)], 'trim'); [P(fit(o, (.44, h / 2), .44 if q > 0 else .44), {'trim': 'trim', 'accent': 'accent', 'main': 'accent'}[s], .005 + .003 * (s != 'trim')) for s, o in picture('sun')]
        elif v == 2: P([(0, h / 2 - .07), (.68, h / 2 - .035), (.68, h / 2 + .035), (0, h / 2 + .07)], 'trim'); [P(fit(star(.075, 8, .55), (.12 + .14 * i, h / 2 + k * (.27 - .07 * i))), 'accent') for i in range(3) for k in (-1, 1)]
        elif v == 3: [P([(0, h * i / 5), (.72, h * i / 5), (.72, h * (i + 1) / 5), (0, h * (i + 1) / 5)], 'accent') for i in (1, 3)]; P([(.3, .06), (.44, .08), (.43, .22), (.31, .2)], 'light', .008)
        else: P([(0, 1.36), (L, 1.36), (L, 1.44), (0, 1.44)], 'trim'); P([(0, .42), (.42, .12), (L, .42), (L, .5), (.42, .2), (0, .5)], 'trim'); [P(fit(o, (.42, .9), .66), {'trim': 'trim', 'accent': 'accent', 'main': 'light'}[s], .005 + .003 * (s != 'trim')) for s, o in picture('tree')]
    if v == 4: tube([(0, 0, 2.87), (.88, 0, 2.87)], .013, 7, 'WoodDark'); tube([(0, 0, 2.55), (.5, 0, 2.86)], .006, 5, 'Rope'); [tube([(.03 + .1 * i, .02 * math.sin(k), 2.865 + .022 * math.cos(k)) for k in np.linspace(0, math.tau, 8)[:-1]], .005, 4, 'Rope', closed=True) for i in range(9)]
    else: [tube([(.03 * math.cos(a), .03 * math.sin(a), z0 + h * k) for a in np.linspace(0, math.tau, 9)[:-1]], .006, 5, 'Rope', closed=True) for k in (.04, .5, .96)]
@kind('Furniture/Mat', 3, reach=.3)
def mat_(v): # small, for the floor before a hearth or a bed: 0.8 x 1.3
    f = lambda x, y: (x - .4, y - .65, .010 + .005 * np.sin(x * 6 + y * 4 + v))
    if v == 1: sheet(8, 14, lambda a, b: f(a * .8, b * 1.3), (.8, 1.3), 'Carpet@main', .01); edge_strip(f, .8, 1.3, .05, .04, 'Carpet@trim', .0075, 8); [patch(q, f, lift=.0075, mat=f'Carpet@{s}', cell=.2) for q, s in (([(.4, .25), (.62, .65), (.4, 1.05), (.18, .65)], 'accent'),)]; patch([(.4, .4), (.53, .65), (.4, .9), (.27, .65)], f, lift=.0095, mat='Carpet@trim', cell=.2); [fringe(None, (-.4, s * .65), (.4, s * .65), 20, .06, 'Linen', (0, s)) for s in (-1, 1)]
    elif v == 2: # plaited straw
        for i in range(13):
            y = -.6 + i * .1; o = sheet(16, 1, lambda a, b: ((a - .5) * .8, y + (b - .5) * .096, .012 + .006 * np.sin(a * 16 * math.pi / 2 + i * math.pi) ), (.8, .1), 'Straw', .007)
        [sheet(1, 26, lambda a, b: (-.35 + .1 * i + (a - .5) * .092, (b - .5) * 1.28, .012 - .006 * np.sin((.05 + .1 * i / .8 * 1.0) * 16 * math.pi / 2 + (b * 13 - .5) * math.pi)), (.1, 1.28), 'Wicker', .007) for i in range(8)]; [tube([(x * .4, -.65, .012), (x * .4, .65, .012)], .011, 5, 'Rope') for x in (-1, 1)]; [tube([(-.4, y * .65, .012), (.4, y * .65, .012)], .011, 5, 'Rope') for y in (-1, 1)]
    else: # a sheepskin
        half = [(0, .62), (.14, .6), (.24, .5), (.36, .54), (.4, .42), (.3, .3), (.29, 0), (.33, -.25), (.42, -.42), (.36, -.53), (.24, -.48), (.1, -.58), (0, -.65)]; out = round_line(half + [(-x, y) for x, y in half[-2:0:-1]], 3); g = lambda x, y: (x, y, .006 + 0 * x); a = patch(out, g, lift=.03, mat='FurPale@light', cell=.05); c = co(a); bm = bmesh.new(); bm.from_mesh(a.data); rim = [q.index for q in bm.verts if q.is_boundary]; bm.free(); c[:, 2] += .012 * noise(c * 22, 4) + .008 * noise(c * 45, 5); c[rim, 2] = .002; c[rim, :2] *= (1 + .03 * noise(c[rim] * 30, 6))[:, None]; put(a, c); soften(a, 80)
@kind('Furniture/ScreenDivider', 2)
def screen(v): # three wings, 1.8 wide, 1.75 high
    H = 1.75; w = .64
    for i, (x, y, a) in enumerate(((-.6, .06, 20), (0, 0, -20), (.6, .06, 20))):
        b = since(); m = 'WoodDark' if v == 1 else 'WoodPale'
        for s in (-1, 1): board((.045, .035, H - .06), (s * (w / 2 - .022), 0, H / 2), mat=m, along='z'); lathe([(0, 0), (.018, 0), (.01, .012), (.022, .03), (.012, .05), (0, .055)], 8, (s * (w / 2 - .022), 0, H - .035), mat='Brass' if v == 1 else m)
        [board((w - .09, .03, .05), (0, 0, z), mat=m) for z in (.12, H - .1)]
        if v == 1: # painted cloth: a tree goes over all three
            board((w - .09, .008, H - .25), (0, 0, H / 2 + .01), mat='Linen', wear=0, bevel=0); pic = ('bird', 'tree', 'moon')[i]; relief(pic, .46 if pic != 'tree' else .56, (0, -.004, 1.12), .004, {'trim': 'Cloth@trim', 'main': 'Cloth@main', 'accent': 'Cloth@accent'}); [prism(stroke([(0, 0), (.02 * k, .16), (.09 * k, .33)], [.02, .014, .004]), .003, (.06 * k + .02, -.006, .16), mat='Cloth@main', bevel=0) for k in (-2, -1, 1, 2)]; relief('flower', .12, (.12, -.004, .5), .004, {'trim': 'Cloth@accent', 'main': 'Cloth@trim', 'accent': 'Cloth@main'})
        else: # lattice of rods and cloth that hangs in folds
            board((w - .09, .03, .04), (0, 0, 1.2), mat=m); [tube([(-w / 2 + .05 + .108 * k, .006, 1.22), (-w / 2 + .05 + .108 * k, .006, H - .12)], .007, 5, m) for k in range(1, 5)]; [tube([(-w / 2 + .05, -.006, z), (w / 2 - .05, -.006, z)], .007, 5, m) for z in (1.32, 1.43, 1.54)]; tube([(-w / 2 + .04, 0, 1.165), (w / 2 - .04, 0, 1.165)], .007, 5, 'Brass'); sheet(30, 6, lambda p, q: ((p - .5) * (w - .11), .014 * np.sin(p * 7 * math.tau) * (.5 + .5 * q), 1.165 - q * 1.0), (.9, 1), 'Cloth@main', .005)
        for o in added(b): place(o, (x, y, 0), (0, 0, a))
run()
