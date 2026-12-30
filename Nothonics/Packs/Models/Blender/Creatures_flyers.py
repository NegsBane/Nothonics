"""The terror bird and bats (the other birds are sculpted after sheets: Creatures_crow.py and its like). Names as arguments make only those: bl.sh Creatures_flyers.py TerrorBird_1 Bat"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *
Body.counter = .15
from Creatures_serpents import leather_wing

def plumage(B, o, count, length, width, mask, material, C=1., lay=(0, -1, -.25), lift=.22, n=1, seed=3, apart=.0, skin=None, curl=-.35):
    H = B.heap(material); q = np.random.RandomState(seed); p, m = scatter(o, count, mask, seed, apart); lay = np.asarray(lay, float)
    for a, b in zip(p, m):
        d = lay - b * (lay @ b); d = unit(d + q.normal(size=3) * .13) + b * lift; L = length(a) if callable(length) else length; L *= q.uniform(.8, 1.15); w = width * L / (length if not callable(length) else .06); H.card(a - b * .004, d, b, L, w, n, skin, C=(C(a, b) if callable(C) else C) * q.uniform(.78, 1.08) * np.repeat(np.linspace(.62, 1.05, n + 1), 2), curl=curl * .5)
def bird(kind, n, heads=1):
    B = Body('bird' if heads == 1 else 'bird2', .0052, 70 + n + len(kind)); J = B.J; q = np.random.RandomState(7 * n + len(kind)); k = 0 if heads == 1 else 3; necks = [[1, 2, 3], [4, 5, 6]][:heads]; legs = [[4 + k, 5 + k, 6 + k], [7 + k, 8 + k, 9 + k]]; tl = [10 + k, 11 + k]; wings = [(12 + k, 13 + k), (14 + k, 15 + k)]
    terror, crow, vult, owl, phx, eagle, cock = [kind == x for x in ('TerrorBird', 'Crow', 'Vulture', 'Owl', 'Phoenix', 'Eagle', 'Cockatrice')]; v = n - 1
    big = {'TerrorBird': 1.75, 'Crow': .92, 'Vulture': .95, 'Owl': 1.38, 'Phoenix': .9, 'Eagle': 1.12, 'Cockatrice': 1.2}[kind] * (1 + .05 * v) * (.92 if heads > 1 else 1); fat = {'TerrorBird': 1.12, 'Crow': .92, 'Vulture': 1.12, 'Owl': 1.12, 'Phoenix': .95, 'Eagle': 1.05, 'Cockatrice': 1.}[kind] * (.94 if v == 2 else 1)
    fire = lambda t: np.stack([np.interp(t, [0, .5, 1], [.92, 1., 1.]), np.interp(t, [0, .35, .7, 1], [.05, .12, .27, .5]), np.interp(t, [0, .6, 1], [.015, .02, .07])], -1); C1, C2 = 'Feathers@coat', 'Feathers@light'; F1, F2 = 'Creatures_Feather@coat', 'Creatures_Feather@light'
    if phx: B.counter = 0.; F1, F2 = 'Creatures_FireFeather', 'Creatures_FireFeather'; plain = B.keep; B.keep = lambda o, rgb, W: plain(o, blaze(o, rgb), W)
    def blaze(o, rgb):
        """Red at the head and the back, orange at the breast, gold at the ends."""
        m = o.data.materials[0].name; c = co(o); rgb = np.asarray(rgb, float); rgb = np.repeat(rgb[:, None], 3, 1) if rgb.ndim == 1 else rgb
        if m not in (F1, C1, C2) : return rgb
        t = .3 + .6 * smooth(-c[:, 1], .15, .75) + .55 * smooth(np.abs(c[:, 0]), .25, .85) + .3 * smooth(.42 - c[:, 2], 0, .16) + .35 * smooth(c[:, 1], .02, .16) * smooth(.52 - c[:, 2], 0, .12) + .12 * noise(c * 14, 6) + .45 * (rgb[:, 0] - .8); return fire(np.clip(t, 0, 1)) * (1.15 if m == F1 else 1.) * np.clip(rgb * 1.25, .75, 1.25)
    B.egg((0, -.04, .425), (.128 * fat, .23, .128 * fat), (8, 0, 0), k=.03, skin=0).egg((0, .095, .425), (.118 * fat, .13, .135 * fat), k=.05, skin=0).egg((0, -.2, .43), (.075, .14, .06), k=.06, skin=(0, tl[0]))
    for s, l in zip((-1, 1), legs): h, kn, ft = J[l]; B.tube([h + A(-s * .02, .03, .07), h, mix(h, kn, .75), kn + (0, 0, .012)], np.array([.075, .072, .042, .022]) * (1.25 if terror else 1.05 if eagle or owl else .92), k=.03, skin={'chain': l, 'soft': .4}, steps=3)
    E = B.heap('Glaze@eyes'); Bk = B.heap('Horn'); heads_ = []
    for nk in necks:
        H = J[nk[2]]; P0 = J[nk[0]]; yaw = math.atan2(H[0], H[1]) if heads > 1 else 0; M = rot((0, 0, 1), -math.degrees(yaw)); g = lambda x, y, z, H=H, M=M: H + M @ (A(x, y, z) * big); sk = nk[2]; way = lambda x, y, z, M=M: M @ A(x, y, z); e = lambda *r: tuple(x * big for x in r)
        nw = {'Vulture': .036, 'TerrorBird': .062, 'Owl': .085, 'Crow': .058, 'Phoenix': .046, 'Eagle': .066, 'Cockatrice': .058}[kind] * (1 if heads == 1 else .85); B.tube([(0 if heads == 1 else P0[0] * .5, .1, .45), P0, J[nk[1]] + way(0, -.01 if not vult else .035, .0 if not vult else -.02), H], [.09, nw * 1.35, nw, nw * .95], k=.045, skin=tuple([0] + nk), steps=4)
        if owl: B.egg(g(0, .0, .015), e(.092, .078, .08), k=.03, skin=sk)
        elif terror: B.egg(g(0, .0, .01), e(.045, .075, .05), k=.02, skin=sk)
        else: B.egg(g(0, .005, .012), e(.05, .068, .048), k=.02, skin=sk).egg(g(0, .05, .0), e(.034, .045, .034), k=.02, skin=sk)
        ew, ey, ez, er = {'Owl': (.036, .07, .025, .021), 'TerrorBird': (.037, .035, .024, .0105), 'Crow': (.041, .042, .018, .0095), 'Vulture': (.04, .04, .02, .0098), 'Phoenix': (.041, .042, .018, .0105), 'Eagle': (.042, .04, .018, .0125), 'Cockatrice': (.042, .04, .018, .0125)}[kind]
        for s in (-1, 1):
            B.egg(g(s * ew * 1.05, ey, ez), er * 1.25 * big, k=.006, skin=sk, op='cut')
            if kind != 'Crow': B.tube([g(s * ew * .8, ey - .035, ez + er * 1.5), g(s * ew * 1.12, ey + .0, ez + er * 1.35), g(s * ew * .72, ey + .035, ez + er * .55)], e(.007, .011, .007), k=.008, skin=sk, steps=3)
            E.eye(g(s * ew * .86, ey, ez), er * big, way(s * (.35 if owl else 1), 1 if owl else .32, .02), sk, pupil=.62 if owl else .5, sides=10)
        # the beak: upper, lower, dark towards the point
        L, dp, hk, bw = {'Eagle': (.105, .036, .038, .024), 'Crow': (.13, .027, .008, .019), 'Vulture': (.115, .03, .034, .02), 'Owl': (.05, .026, .034, .017), 'TerrorBird': (.135, .036, .036, .017), 'Phoenix': (.085, .025, .02, .017), 'Cockatrice': (.085, .032, .034, .021)}[kind]; y0 = {'Owl': .068, 'TerrorBird': .045}.get(kind, .06); z0 = .0; x_ = (1, 1.15, 1.3)[v]; hue = np.array({'Crow': (.3, .29, .3), 'Owl': (.5, .42, .3), 'TerrorBird': (.95, .72, .42), 'Phoenix': (1., .8, .4), 'Vulture': (.8, .68, .5)}.get(kind, (1., .74, .28)))
        up = bend([g(0, y0 - .02, z0 + .004), g(0, y0 + L * .3, z0 + .01 + (.012 if terror else 0)), g(0, y0 + L * .72, z0 + .002), g(0, y0 + L * .98, z0 - hk * .45), g(0, y0 + L * .97, z0 - hk * 1.25)], 4); rr = big * np.interp(np.linspace(0, 1, 17), [0, .3, .6, .85, 1], [dp, dp * .92, dp * .72, dp * .4, .0015]) * x_; Bk.loft(up, rr, 9, sk, C=np.interp(np.linspace(0, 1, 17), [0, .22, .28, .7, 1], [1.05, 1.05, .8, .5, .22])[:, None] * hue, wide=bw / dp, up=M @ A(0, 0, 1), form=lambda a, i, t: 1 + .14 * np.cos(a) ** 8 - .16 * (np.cos(a) < -.2))
        lo_ = bend([g(0, y0 - .02, z0 - dp * .75), g(0, y0 + L * .35, z0 - dp * .85 - .012), g(0, y0 + L * .82, z0 - dp * .55 - .018)], 4); Bk.loft(lo_, big * np.linspace(dp * .62, .004, 9), 8, sk, C=np.linspace(.9, .4, 9)[:, None] * hue, wide=bw / dp * 1.35, up=M @ A(0, 0, 1)); B.heap('Creatures_Flesh').loft([g(0, y0, z0 - dp * .62 - .003), g(0, y0 + L * .7, z0 - dp * .5 - .012)], [.009 * big, .004 * big], 5, sk, wide=1.6, C=.7)
        heads_.append((g, way, sk, M, H))
    bare = lambda c: np.min([((c - g(0, .01, .0)) ** 2).sum(1) for g, *_ in heads_], 0)
    def shape(c, m):
        d = .004 * fbm(c * 16, 3, 2) + .0045 * smooth(cells(c * [26, 15, 22], 4)[1], 0, .35) * smooth(bare(c) ** .5, .05, .1)
        if vult: d += .004 * np.sin(c[:, 2] * 210 + 5 * noise(c * 20, 3)) * (c[:, 2] > .5) * smooth(bare(c) ** .5, .03, .06)
        return c + m * d[:, None]
    tone = lambda c, m: .42 + .4 * smooth(-m[:, 2], -.4, .8) + .1 * fbm(c * 9, 3, 1); split = [(C2, lambda c, m: -m[:, 2] - .35 + .3 * noise(c * 14, 3) - 9 * np.maximum(0, c[:, 2] - .47))]
    if vult: split.append(('SkinRough@light', lambda c, m: np.where((c[:, 1] > .13) & (c[:, 2] > .5), 1., -1.)))
    B.carve(2300, C1, shape, tone, split=split, scale=1., cavity=.4); o = B.last
    nohead = lambda c, m: smooth(np.sqrt(bare(c)), .062 * big, .1 * big); neckf = (c_ := None)
    ln = lambda a: .06 + .035 * float(smooth(np.array([-a[1]]), -.12, .15)[0]) * (1 if not terror else .9)
    plumage(B, o, 310 if not vult else 260, ln, .051, lambda c, m: nohead(c, m) * (m[:, 2] > -.35) * (c[:, 2] > .3) * np.where((c[:, 2] > .52) & (c[:, 1] > .14), 0. if vult else 1.6, 1), F1, C=lambda a, b: .62 + .34 * float(np.clip(.6 - b[2], 0, 1)) + .15 * math.sin(a[1] * 38 + a[0] * 9) * (n == 2))
    plumage(B, o, 155, .07, .053, lambda c, m: nohead(c, m) * (m[:, 2] < -.05) * np.where((c[:, 2] > .52) & vult, 0, 1), F2, C=lambda a, b: 1.1 - .3 * (math.sin(a[2] * 60 + a[1] * 60) > .5) * (eagle or owl), seed=4)
    plumage(B, o, 110, .05, .034, lambda c, m: (c[:, 2] < .37) * (np.abs(c[:, 0]) > .02) * 1., F1 if not eagle else F2, C=.8, lay=(0, -.4, -1), seed=6)
    if not vult: plumage(B, o, 190 * heads, .032 * big, .021 * big, lambda c, m: (np.sqrt(bare(c)) < .105 * big) * (np.sqrt(((c - np.array([g(0, .075, 0) for g, *_ in heads_])[np.argmin([((c - g(0, .075, 0)) ** 2).sum(1) for g, *_ in heads_], 0)]) ** 2).sum(1)) > .045 * big) * 1., F2 if eagle and v == 0 else F1, C=.95, lift=.12, seed=8, lay=(0, -1, -.35))
    # wings: folded they lie on the back, so the feathers rise a little towards their ends
    span = {'TerrorBird': .36, 'Crow': .72, 'Vulture': .85, 'Owl': .74, 'Phoenix': .78, 'Eagle': .82, 'Cockatrice': .7}[kind]; W3 = B.heap(F2); W1, W2 = B.heap(F1), B.heap(F1 if not phx else F2); arm = B.heap(C1)
    for s, (a, b) in zip((-1, 1), wings):
        if cock and v != 1: leather_wing(B, J[a], J[b], s, a, b, .9, .3, 'Creatures_Wing@coat', 'Scales@coat', fingers=4, thick=.026, fan=(-12, 72), droop=.3, bone='Scales@light'); continue
        Pa, Pb = J[a], J[b]; tip = Pb + A(s * .15, -.02, .0); arm.loft(bend([Pa - A(s * .03, 0, .01), mix(Pa, Pb, .45) + (0, .03, .01), Pb + (0, .02, 0), tip], 4), np.interp(np.linspace(0, 1, 13), [0, .3, .65, 1], [.05, .038, .027, .01]) * (1 if not terror else .85), 7, {'chain': (a, b), 'soft': .35}, C=.55, wide=1.2, up=(0, 0, 1)); scale_ = span / .8
        for row in range(3):  # the soft ones below the arm
            for i in range(13): t = i / 12; base = mix(tip, Pa, t) + A(0, .05 - .035 * row, -.034 + .006 * row); W3.card(base, A(s * (.5 * (1 - t) + .1), -1, -.02), A(0, .1, -1), .095 * scale_, .06 * scale_, 1, {'chain': (a, b), 'soft': .35}, C=q.uniform(.8, 1.) * np.repeat([.7, 1.], 2))
        m9 = 9
        for i in range(m9):  # the long ones of the hand
            t = i / (m9 - 1); base = mix(tip, Pb + A(-s * .01, 0, 0), t) + (0, .0, .004 * i); an = math.radians(4 + 62 * t ** .9); d = A(s * math.cos(an), -math.sin(an), .05 + .05 * t); L = scale_ * (.47 - .16 * t + .05 * math.sin(3.1 * t)) * (.8 if owl else 1); W1.card(base, d, A(0, -.15, 1), L, .078 * scale_ * (1.25 if owl or vult else 1.), 3, b, C=q.uniform(.8, .95) * np.repeat([.9, .95, .8, .5 if not phx else 1.1], 2), curl=-.25, side=-s * .22)
        for i in range(8):  # those of the arm
            t = i / 7; base = mix(Pb, Pa, t) + (0, -.005, .004); d = A(s * (.45 - .3 * t), -1, .22); W1.card(base, d, A(0, 0, 1), scale_ * (.27 - .05 * t), .085 * scale_, 2, {'chain': (a, b), 'soft': .35}, C=q.uniform(.78, .92) * np.repeat([.9, .95, .65], 2), curl=-.2)
        for row, (cnt, off, L, z, c) in enumerate(((15, .035, .15, .014, .88), (17, .055, .095, .022, 1.), (17, .07, .06, .03, .82))):
            for i in range(cnt):
                t = i / (cnt - 1); base = mix(tip, Pa, t) + A(0, off * (.55 + .45 * math.sin(3 * t)) - .03, z + .012 * math.sin(3 * t)); an = 1 - t; d = A(s * (.95 * an ** 1.5 + .12), -1 + .7 * an ** 2, .14); W2.card(base, d, A(0, .1, 1), L * scale_ * q.uniform(.9, 1.1), .052 * scale_, 1, {'chain': (a, b), 'soft': .35}, C=c * q.uniform(.85, 1.05) * np.repeat([.75, 1.], 2))
    # tail
    T = B.heap(F1); nt = 0 if cock else 9 if not phx else 7; long = {'Cockatrice': .3, 'TerrorBird': .2, 'Crow': .32, 'Vulture': .28, 'Owl': .25, 'Phoenix': .34, 'Eagle': .33}[kind]
    for i in range(nt): x = (i - (nt - 1) / 2) / ((nt - 1) / 2); T.card(J[tl[0]] + A(x * .03, .02, .012 - .012 * abs(x)), A(x * .55, -1, -.12 - .06 * abs(x)), A(x * .3, 0, 1), long * (1.05 - .12 * abs(x) * (1 if not crow else 2)), .078, 3, {'chain': tl, 'soft': 1.}, C=np.repeat([.8, .9, .9, .62], 2) * (1 if eagle and v else .9), curl=.12)
    if cock:  # a serpent's tail
        a_ = bend([(0, -.16, .43), J[tl[0]], mix(J[tl[0]], J[tl[1]], .5) + (.03, 0, -.03), J[tl[1]] + (0, 0, -.03), (-.05, -.62, .33), (.02, -.78, .36), (.06, -.86, .47)], 6); m_ = len(a_); rr = np.interp(np.linspace(0, 1, m_), [0, .25, .6, 1], [.07, .058, .036, .008]); tsk = {'chain': (0, *tl)}; f_ = lambda a, i, t: 1 + .1 * np.exp(-(((a + math.pi) % math.tau - math.pi) / .3) ** 2)
        B.heap('Scales@coat').loft(a_, rr, 12, tsk, C=np.linspace(.85, .55, m_), form=f_, scale=.6); [B.heap('Horn').spike([a_[i] + (0, 0, rr[i] * .9), a_[i] + (0, -.02, rr[i] * 1.5), a_[i] + (0, -.045, rr[i] * 1.8 + .006)], .3 * rr[i], 5, tsk, C=np.linspace(.8, .4, 9)) for i in range(3, m_ - 3, 3)]
        if v != 1: e_ = a_[-1]; [B.heap('Scales@light').leaf(e_ - (0, .0, .02), d_, (0, 1, .3), .12, .07, 3, tl[1], C=.9, shape=(.3, 1, .7, .05), both=True) for d_ in ((.7, -.2, 1), (-.7, -.2, 1), (0, -.3, 1))]
        for i in range(12): x = (i - 5.5) / 5.5; T.card((x * .05, -.17, .46), (x * .7, -1, .75 - .5 * abs(x)), (0, .5, 1), .3 - .06 * abs(x), .055, 5, (0, tl[0]), C=np.repeat([.6, .7, .8, .9, .8, .6], 2), curl=-1.6)
    plumage(B, o, 40, .11, .05, lambda c, m: (c[:, 1] < -.2) * 1., F1, C=.85, seed=11, lift=.05)
    # feet: scaly toes with claws
    S = B.heap('Scales@light'); tk = {'TerrorBird': .021, 'Crow': .0115, 'Vulture': .0135, 'Owl': .015, 'Phoenix': .012, 'Eagle': .0165, 'Cockatrice': .0165}[kind]
    for s, l in zip((-1, 1), legs):
        h, kn, ft = J[l]; S.loft(bend([mix(h, kn, .72), kn, mix(kn, ft, .5) + (0, .004, 0), ft + (0, 0, .018)], 4), tk * np.interp(np.linspace(0, 1, 13), [0, .3, .5, .9, 1], [1.1, 1.3, .95, .9, 1.25]), 8, {'chain': l, 'soft': .15}, C=.62, form=lambda a, i, t: 1 + .1 * (i % 2) * (np.cos(a) > .3))
        for i, a in enumerate((-.6, 0, .6, math.pi)):
            d = A(math.sin(a) * 1., math.cos(a), 0); L = (.095 if i != 3 else .06) * (1.35 if terror else 1.1 if eagle else 1); S.loft(bend([ft + (0, 0, .02), ft + d * L * .5 + (0, 0, .02), ft + d * L + (0, 0, .006)], 3), tk * np.array([1.05, .85, .98, .8, .9, .72, .7]), 7, l[2], C=.6); Bk.spike([ft + d * L * .93 + (0, 0, .01), ft + d * (L + .025) + (0, 0, .022), ft + d * (L + .05 * (1 + .4 * eagle)) - (0, 0, .012)], tk * .72, 6, l[2], C=np.linspace(.4, .15, 9))
        if phx or terror: Bk.spike([mix(kn, ft, .7), mix(kn, ft, .7) - (0, .035, -.01), mix(kn, ft, .7) - (0, .06, -.035)], tk * .6, 5, l[1], C=.4)
    # what each kind has besides
    for g, way, sk, M, H in heads_:
        U = M @ A(0, 0, 1); X = B.heap(F1); Rd = B.heap('Creatures_Flesh')
        if cock:  # comb, wattles, bare cheeks
            for i in range((6, 5, 7)[v]): t = i / (5, 4, 6)[v]; h_ = (.05, .036, .066)[v] * (.6 + math.sin(math.pi * (.15 + .75 * t))); b_ = g(0, .055 - .105 * t, .034 + .022 * math.sin(math.pi * t)); Rd.loft([b_ - U * .01, b_ + U * h_ * .55 * big + way(0, -.012, 0), b_ + U * h_ * big + way(0, -.03, 0)], np.array([.017, .013, .003]) * big, 7, sk, C=[.8, 1., 1.2], wide=.42, up=way(0, 1, 0))
            for m in (-1, 1): Rd.loft(bend([g(m * .016, .055, -.026), g(m * .022, .06, -.06), g(m * .02, .055, -.1 - .02 * v)], 3), np.array([.007, .012, .016, .019, .02, .015, .004]) * big, 7, sk, C=1., wide=.5)
            for i in range(26): a = i * 2.4; X.card(g(math.sin(a) * .04, -.02 + math.cos(a) * .02, -.05 - .002 * i), way(math.sin(a) * .5, math.cos(a) * .3 - .3, -1), way(math.sin(a), math.cos(a), .3), .1, .028, 2, (2, 3), C=np.repeat([.8, 1., 1.15], 2))
        if v == 2 and eagle: [X.card(g((i % 5 - 2) * .013, .0 - .006 * i, .044 - .003 * i), way((i % 5 - 2) * .16, -1, .75 - .07 * i), U, .15 * big, .026, 2, sk, C=.75, curl=-.3) for i in range(12)]; [B.heap('Hair').spike([g(q.uniform(-.012, .012), .055 + .003 * i, -.03), g(q.uniform(-.016, .016), .075, -.07 - .01 * (i % 3))], .004, 4, sk, C=.3) for i in range(12)]
        if v == 2 and crow: [X.card(g(q.uniform(-.036, .036), .03 - .1 * i / 30, -.045 - .03 * i / 30), way(q.uniform(-.3, .3), .25 - .4 * i / 30, -1), way(0, 1, 0), .115, .024, 2, sk if i < 15 else (2, 3), C=.85) for i in range(30)]; [X.card(g((i % 3 - 1) * .018, .02 - .01 * i, .045), way((i % 3 - 1) * .3, -.8, .8), U, .075, .02, 1, sk, C=.8) for i in range(9)]
        if v == 2 and owl: [X.card(g(m * (.05 + .008 * i), .04 - .012 * i, .055 - .01 * i), way(m * (1.1 - .1 * i), -.35, .55), way(0, 1, .2), (.13 - .013 * i) * big, .03 * big, 2, sk, C=.7, curl=-.3) for m in (-1, 1) for i in range(5)]
        if v == 2 and vult: Rd.loft(bend([g(0, .05, -.03), g(0, .045, -.075), g(0, .02, -.12)], 3), np.array([.01, .016, .02, .024, .025, .02, .006]) * big, 8, sk, C=.8, wide=.7)
        if v == 2 and terror:
            [X.card(g((i % 3 - 1) * .012, .03 - .012 * i, .05 + .004 * min(i, 4)), way((i % 3 - 1) * .2, -.75 - .05 * i, 1.1 - .13 * i), U, .15 * big * .8, .026, 2, sk, C=np.repeat([.6, .9, 1.2], 2), curl=-.4) for i in range(12)]
            for m in (-1, 1): [B.heap('Bone').spike([g(m * .021, .075 + .018 * i, -.043), g(m * .022, .079 + .018 * i, -.06)], .0055 * big, 4, sk, C=.8, steps=1) for i in range(6)]
        if eagle and v == 1: [X.card(g((i - 2) * .012, -.035, .045), way((i - 2) * .14, -1, .55 - .06 * abs(i - 2)), U, .13 * big, .028, 2, sk, C=.9, curl=-.4) for i in range(5)]
        if crow: [Bk.leaf(g(m * .012, .05, .02), way(m * .1, 1, -.12), U, .055, .012, 1, sk, C=.3) for m in (-1, 0, 1)]; [X.card(g(q.uniform(-.03, .03), .0 + .02 * i / 8, -.05), way(q.uniform(-.3, .3), .25, -1), way(0, 1, 0), .07, .02, 1, sk, C=.8) for i in range(9)]
        if owl:
            D = B.heap(F2)
            for m in (-1, 1):
                for i in range(15): a = i / 15 * math.tau; d = way(math.sin(a), .12, math.cos(a)); D.card(g(m * .037, .071, .022) + d * .02 * big, d, way(0, 1, 0), .042 * big, .021 * big, 1, sk, C=np.repeat([.6, 1.05], 2) * (1 if i % 2 else .85))
                for i in range(4): X.card(g(m * (.045 + .01 * i), .035 - .01 * i, .07), way(m * (.42 + .1 * i), -.25, 1), way(0, 1, 0), (.09 - .012 * i) * big, .026 * big, 1, sk, C=.75) if v == 0 else None
        if vult:
            for i in range(46 if v < 2 else 90): a = i * 2.4; r = .07 + .02 * (i / 46); p = A(math.sin(a) * r, .15 + math.cos(a) * r * .55, .52 + .1 * r * math.cos(a) - .012 * (i % 3)); B.heap(F2).card(p, unit(A(math.sin(a), math.cos(a) * .7 + .1, .55)), A(0, .3, 1), .08, .035, 1, (0, 1), C=np.repeat([.7, 1.05], 2))
            hr = scatter(o, 60, lambda c, m: (np.sqrt(bare(c)) < .1) * (c[:, 2] > .6) * 1., 5); B.heap('Hair').hairs(hr[0], hr[1], .02, .001, (0, -.4, 0), sk, C=.4)
            if v: B.heap('SkinRough@light').loft([g(0, .05, .03), g(0, .07, .05), g(0, .09, .045), g(0, .1, .02)], [.012, .014, .012, .004], 6, sk, C=.8, wide=.5)
        if terror:
            for i in range((13, 7, 0)[v]): t = i / 12; X.card(g((i % 3 - 1) * .014, -.02 - .03 * t, .05 - .02 * t), way((i % 3 - 1) * .25, -1, .85 - .9 * t), U, (.13 if v == 0 else .09) * big * .7, .03, 2, sk, C=.9, curl=-.5)
            if v == 1: Bk.loft(bend([g(0, -.01, .05), g(0, .03, .075), g(0, .08, .07), g(0, .12, .045)], 3), big * np.array([.008, .016, .02, .024, .024, .022, .018, .012, .006, .004]), 7, sk, C=(.7, .55, .35), wide=.45, up=U)
        if phx:
            for i in range(7): X = B.heap(F2 if i % 2 else F1); X.card(g(0, .0 - .008 * i, .045), way((i - 3) * .12, -1 + .1 * i, 1.1 - .12 * i), U, (.17 - .01 * i) * big, .026, 3, sk, C=np.repeat([.7, .9, 1, 1.15], 2), curl=-1., widths=(.3, .5, .8, 1.4))
    if phx:
        Em = B.heap('Ember'); [(lambda p, r, k_: Em.loft([p - (0, 0, r), p, p + (0, 0, r * 1.6)], [r * .4, r, r * .15], 4, k_))(A(q.uniform(-.5, .5), q.uniform(-1.15, .1), q.uniform(.45, .85)), q.uniform(.005, .011), 0) for _ in range(34)]
        for i in range(16): a = i * 2.4; B.blaze((math.sin(a) * .07, -.02 - .02 * i, .5 - .006 * i), (math.sin(a) * .5, -.9, .75), (math.cos(a), 0, .4), .2, .1, 0)
        for i in range(3 + 2 * v): x = (i - 1 - v) / (1 + v); L_ = 1. - .12 * abs(x); T.card(J[tl[0]] + A(x * .03, -.04, .02), A(x * .35, -1, .1), A(0, 0, 1), L_, .17, 8, {'chain': tl, 'soft': 1.}, C=np.repeat(np.linspace(.8, 1.1, 9), 2), curl=.5, side=.3 * x, widths=(.3, .35, .4, .45, .6, .8, 1.2, 1.7, 1.5)); B.blaze(J[tl[0]] + A(x * .33, -.86, .12), A(x * .35, -1, .25), A(0, 0, 1), .26, .15, tl[1])
        for i in range((7, 5, 9)[v]): x = (i - (3, 2, 4)[v]) * (1, 1, .8)[v]; T.card(J[tl[0]] + A(x * .012, -.02, .03), A(x * (.16, .16, .3)[v], -1, (.32, .32, .75)[v] - .05 * abs(x)), A(0, 0, 1), .62 - .05 * abs(x) + .1 * v, .07, 6, {'chain': tl, 'soft': 1.}, C=np.repeat(np.linspace(.75, 1.1, 7), 2), curl=-.9, side=.25 * x, widths=(.35, .35, .4, .5, .9, 1.3, 1.1)); B.blaze(J[tl[0]] + A(x * .06, -.42 - .02 * i, .05), A(x * .2, -1, -.25), A(0, 0, 1), .2, .09, {'chain': tl, 'soft': 1.})
        for s, (a, b) in zip((-1, 1), wings): [B.blaze(J[b] + A(s * (.3 + .04 * i), -.05 * i, .03), A(s, -.35 * i, .15), A(0, 0, 1), .22, .08, b) for i in range(4)]
    B.finish('Creatures/%s_%d' % (kind + ('TwoHeaded' if heads > 1 else ''), n), reach=.12, floor=.45 if not phx else .75)

def bat(n):
    B = Body('bat', .005, 90 + n); J = B.J; H = J[3] + (0, .005, 0 if n == 3 else -.065); wings = [(13, 14), (15, 16)]; legs = [[5, 6, 7], [8, 9, 10]]; ptero = n == 3; z = {1: 1.55, 2: 1.6, 3: 1.25}[n]; g = lambda x, y, z_: H + A(x, y, z_) * z; e = lambda *r: tuple(x * z for x in r); q = np.random.RandomState(n); jp = J[4] + (0, .005, 0 if n == 3 else -.065); d_ = lambda x, y, z_: jp + (A(x, y * .93 + z_ * .36, -y * .36 + z_ * .93)) * z
    if ptero: B.egg((0, .03, .43), (.125, .17, .13), (18, 0, 0), k=.03, skin=0).egg((0, -.13, .4), (.085, .15, .085), k=.06, skin=0).tube([(0, .1, .46), J[1], J[2], H], [.085, .055, .042, .04], k=.05, skin=(0, 1, 2, 3), steps=3)
    else:  # it crouches: high shoulders, the rump close to the ground, the hind legs drawn up under the fur
        fat = 1. if n == 1 else 1.1; B.egg((0, .05, .41), (.135 * fat, .14, .14 * fat), (25, 0, 0), k=.03, skin=0).tube([(0, .05, .4), (0, -.07, .3), (0, -.17, .19), (0, -.22, .13)], np.array([.13, .12, .092, .045]) * fat, k=.05, skin=0, steps=3).tube([(0, .1, .47), J[1] + (0, 0, -.015), mix(J[1], H, .6), H], [.12, .105, .085, .06], k=.05, skin=(0, 1, 2, 3), steps=3)
    for s in (-1, 1): B.egg((s * .085, .08, .48), (.06, .085, .065), k=.04, skin=0)
    for s, l in zip((-1, 1), legs):
        h, k_, f = J[l]
        if ptero: B.tube([h + (0, .02, .04), h, k_, mix(k_, f, .8)], [.055, .045, .022, .014], k=.03, skin={'chain': l, 'soft': .3}, steps=3)
        else: B.egg(k_ + (s * .012, .02, -.035), (.052, .085, .07), (-20, 0, 0), k=.05, skin={'chain': l, 'soft': .6}).tube([k_ + (s * .015, .03, -.06), mix(k_, f, .8) + (s * .01, .01, 0)], [.032, .019], k=.03, skin={'chain': l, 'soft': .3})
    if not ptero:
        ln = {1: .7, 2: 1.35}[n]; B.egg(g(0, .0, .015), e(.052, .058, .046), k=.02, skin=3).tube([g(0, .03, .005), g(0, .03 + .05 * ln, -.004), g(0, .03 + .078 * ln, -.006)], e(.036, .026, .02), k=.02, skin=3, steps=3).tube([d_(0, -.0, -.004), d_(0, .05 * ln, -.004), d_(0, .085 * ln, .0)], e(.024, .016, .011), k=.008, skin=4, steps=3, flat=((0, 0, 1), .7))
        for s in (-1, 1): B.tube([g(s * .012, .078, .03), g(s * .03, .05, .034), g(s * .044, .01, .03)], e(.008, .012, .01), k=.01, skin=3, steps=3).egg(g(s * .031, .052, .016), .0125 * z, k=.005, skin=3, op='cut')
        if n == 1:
            for s in (-1, 1): B.egg(g(s * .012, .088, .006), e(.013, .008, .012), k=.006, skin=3).egg(g(s * .01, .098, .005), e(.005, .008, .006), k=.003, skin=3, op='cut')
        if n == 2: B.egg(g(0, .137, .0), e(.012, .009, .01), k=.005, skin=3)
        B.egg(g(0, .05 * ln, -.021), e(.03, .055 * ln, .006), (-8, 0, 0), k=.004, skin=3, op='cut'); mouth = B.prims[-1]['d']
        T = B.heap('Bone')
        for s in (-1, 1):
            T.spike([g(s * .014, .075 * ln + .012, -.015), g(s * .015, .08 * ln + .013, -.035), g(s * .013, .075 * ln + .01, -.052)], .0055 * z, 6, 3, C=np.linspace(.8, 1.1, 9)); T.spike([d_(s * .011, .074 * ln, .003), d_(s * .012, .076 * ln, .026)], .004 * z, 5, 4, C=1.)
            for i in range(4): T.spike([g(s * (.016 + .003 * i), .065 * ln - .011 * i, -.016), g(s * (.016 + .003 * i), .065 * ln - .011 * i, -.028)], .0028 * z, 4, 3, C=.95, steps=1)
        ear = B.heap('SkinRough@light'); fur = 'FurLong@coat'
        for s in (-1, 1):  # large ears with folds
            L = {1: .1, 2: .062}[n] * z; w = {1: .078, 2: .046}[n] * z; b = g(s * .036, -.008, .034); d = unit(A(s * .75, -.15, 1)); sd = unit(np.cross(d, (0, 1, 0))) * -1; V = []; U = []; F = []; r = 9; cl = 6
            for i in range(r):
                t = i / (r - 1); hw = w * .5 * (math.sin(math.pi * (.16 + .8 * t)) ** .8); c = b + d * L * t + A(0, -.02 * t * t, 0)
                for j in range(cl + 1): x = -1 + 2 * j / cl; V.append(c + sd * hw * x + A(0, (.55 * x * x - .1 + .05 * math.cos(x * 9)) * hw * 1.2, 0)); U.append((x * hw, t * L))
            for i in range(r - 1):
                for j in range(cl): F.append((i * (cl + 1) + j, i * (cl + 1) + j + 1, (i + 1) * (cl + 1) + j + 1, (i + 1) * (cl + 1) + j))
            col = [.55 + .5 * abs(-1 + 2 * (k % (cl + 1)) / cl) for k in range(len(V))]; ear.put(V, F, U, col, 3, b); ear.put(np.array(V) - A(0, .004, 0), [f[::-1] for f in F], U, np.array(col) * .7, 3, b)
        eye = B.heap('Glaze@eyes'); [eye.eye(g(s * .029, .051, .015), .011 * z, (s * .7, 1, .1), 3, pupil=.45) for s in (-1, 1)]
    else:
        fur = 'SkinRough@coat'; B.egg(g(0, .0, .01), e(.04, .06, .04), k=.02, skin=3).tube([g(0, .03, .005), g(0, .12, -.004), g(0, .27, -.03)], e(.036, .024, .006), k=.02, skin=3, steps=4, flat=((1, 0, 0), .72)).tube([d_(0, -.0, .0), d_(0, .1, .0), d_(0, .22, .006)], e(.024, .017, .005), k=.008, skin=4, steps=3, flat=((1, 0, 0), .8)).tube([g(0, .01, .045), g(0, -.07, .075), g(0, -.17, .13)], e(.02, .022, .006), k=.02, skin=3, steps=3, flat=((1, 0, 0), .35))
        for s in (-1, 1): B.egg(g(s * .03, .035, .018), .012 * z, k=.004, skin=3, op='cut')
        mouth = lambda c: np.full(len(c), 1.); T = B.heap('Bone'); eye = B.heap('Glaze@eyes')
        for s in (-1, 1):
            eye.eye(g(s * .025, .035, .018), .012 * z, (s, .4, .1), 3, pupil=.55, slit=.35)
            for i in range(9): y = .065 + .021 * i; T.spike([g(s * (.021 - .0018 * i), y, -.014 - .0019 * i), g(s * (.022 - .0018 * i), y + .008, -.036 - .0019 * i)], .0045 * z, 4, 3, C=.95, steps=1); T.spike([d_(s * (.017 - .0015 * i), y - .02, .008), d_(s * (.019 - .0015 * i), y - .012, .028)], .004 * z, 4, 4, C=.95, steps=1)
    shape = lambda c, m: c + m * (.006 * fbm(c * [20, 12, 20], 3, 3) + (.004 * np.abs(noise(c * [40, 14, 40], 6)) if not ptero else .003 * smooth(cells(c * 34, 3)[1], 0, .3)))[:, None]
    B.carve(3400, fur, shape, lambda c, m: (.36 + .64 * smooth(-m[:, 2] + 2. * (c[:, 1] - .05), -.3, .9)) * np.where(mouth(c) < .004, .5, 1), split=[('SkinRough@light', lambda c, m: np.where((c[:, 1] > H[1] + .055 * z) & (not ptero), 1., -1.))] + ([('SkinRough@light', lambda c, m: -m[:, 2] - .4)] if ptero else []), scale=1.3); o = B.last
    if not ptero:
        h = B.heap('FurLong@coat'); p, m = scatter(o, 1700, lambda c, m: (((c - g(0, .06, 0)) ** 2).sum(1) > (.045 * z) ** 2) * np.where((c[:, 1] > .02) & (c[:, 2] > .4), 1.7, .7) * (c[:, 2] > .07), 4); h.hairs(p, m, np.where((p[:, 1] > .08) & (p[:, 2] < .6), .05 if n == 1 else .068, .034), .0062, (0, -.8, -.55), C=np.repeat(.5 + .6 * smooth(-m[:, 2] + 2. * (p[:, 1] - .05), -.3, .9), 4), wild=.22)
        h = B.heap('FurLong@light'); p, m = scatter(o, 420, lambda c, m: np.exp(-((c - (0, .17, .5)) ** 2).sum(1) / .012), 7); h.hairs(p, m, .07, .007, (0, -.3, -.4), C=1., wild=.25)
    for s, (a, b) in zip((-1, 1), wings):
        if ptero: leather_wing(B, J[a], J[b], s, a, b, 1.15, .3, 'Creatures_Wing@coat', fur, fingers=2, thick=.03, fan=(2, 80), droop=.3, bone='SkinRough@light')
        else: leather_wing(B, J[a], J[b], s, a, b, 1.05, .34, 'Creatures_Wing@%s' % ('coat' if n != 2 else 'light'), 'SkinRough@coat', fingers=5, thick=.032, fan=(-22, 78), droop=.55, bone='SkinRough@light', C=.8)
    N = B.heap('Horn'); K = B.heap('SkinRough@coat')
    for s, l in zip((-1, 1), legs):
        f = J[l[2]]; K.loft([mix(J[l[1]], f, .7) + (s * .01, .01, 0), f + (0, 0, .02), f + (0, .02, .012)], [.014, .015, .013], 6, l[2], C=.6)
        for i in range(4): a = (i - 1.5) * .4; d = A(math.sin(a), math.cos(a), 0); K.loft([f + (0, .01, .014), f + d * .055 + (0, 0, .013)], [.009, .0065], 5, l[2], C=.6); N.spike([f + d * .05 + (0, 0, .013), f + d * .075 + (0, 0, .02), f + d * .095 - (0, 0, .008)], .0065, 5, l[2], C=np.linspace(.5, .2, 9))
    M = B.heap('Creatures_Wing@coat'); t0, t1 = J[11], J[12]; lo_ = 0 if ptero else 1; M.put([J[5] + (0, -.02 - .12 * lo_, -.22 * lo_), t0 + (0, .05, -.26 * lo_), J[8] + (0, -.02 - .12 * lo_, -.22 * lo_), mix(J[6], t1, .45) + (0, .05 * lo_, -.24 * lo_), t1 + (0, .05 + .1 * lo_, -.03 - .3 * lo_), mix(J[9], t1, .45) + (0, .05 * lo_, -.24 * lo_)], [(0, 1, 4, 3), (1, 2, 5, 4)], [(0, 0), (.5, 0), (1, 0), (0, .8), (.5, .8), (1, .8)], [.8, .7, .8, 1, 1, 1], {'chain': (0, 11, 12)}); K.loft(bend([t0 + (0, .08, -.26 * lo_), t0 + (0, 0, -.27 * lo_), t1 + (0, .02 + .1 * lo_, -.02 - .3 * lo_)], 3), np.linspace(.02, .003, 7), 5, {'chain': (0, 11, 12)}, C=.7)
    B.finish('Creatures/Bat_%d' % n, reach=.15, floor=.4)

MAKE = {k: ((lambda n, k=k: bird(k, n)), 3) for k in ('TerrorBird',)}; MAKE.update({'Bat': (bat, 3)})  # the eagles: Creatures_eagle.py; the cockatrice: Creatures_cockatrice.py
if __name__ == '__main__':
    for k, (f, c) in MAKE.items():
        for i in range(1, c + 1):
            if not ARGS or k in ARGS or '%s_%d' % (k, i) in ARGS: f(i)
